#include "Bundle.h"
#include <juce_cryptography/juce_cryptography.h>
#include <atomic>
#include <mutex>
#include <thread>
#if JUCE_WINDOWS
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
#else
 #include <cerrno>
 #include <fcntl.h>
 #include <sys/file.h>
 #include <unistd.h>
#endif
#if ! JUCE_WINDOWS && ! PLUGXOLOTI_NO_LIBRARY
extern "C" const unsigned char plugxoloti_library_zip[], plugxoloti_library_zip_end[];     // tools/library_zip.c
#endif
using juce::File; using juce::String;

File Folders::home()
{
    if (const auto s = juce::SystemStats::getEnvironmentVariable ("PLUGXOLOTI_HOME", {}); File::isAbsolutePath (s)) return File (s);
   #if JUCE_MAC
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Application Support/Plugxoloti");
   #else
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Plugxoloti");
   #endif
}
File Folders::library()
{
    if (const auto f = home().getChildFile ("library.txt"); f.existsAsFile()) if (const auto s = f.loadFileAsString().trim(); File::isAbsolutePath (s) && File (s).isDirectory()) return File (s);
    return home().getChildFile ("library");
}

const Bundle& Bundle::get() { static const Bundle b; return b; }
Bundle::Bundle()
{
   #if JUCE_WINDOWS
    const auto m = (HMODULE) juce::Process::getCurrentModuleInstanceHandle();
    if (auto r = FindResourceW (m, L"PLUGXOLOTI_LIBRARY", (LPCWSTR) RT_RCDATA)) if (auto h = LoadResource (m, r)) { zip = LockResource (h); zipSize = SizeofResource (m, r); }
   #elif ! PLUGXOLOTI_NO_LIBRARY
    zip = plugxoloti_library_zip; zipSize = (size_t) (plugxoloti_library_zip_end - plugxoloti_library_zip);
   #endif
    if (! zip) return;
    juce::MemoryInputStream in (zip, zipSize, false); juce::ZipFile z (in); const std::unique_ptr<juce::InputStream> s (z.getNumEntries() ? z.createStreamForEntry (0) : nullptr); if (! s) return;
    const auto list = s->readEntireStreamAsString(); version = juce::SHA256 (list.toUTF8()).toHexString();
    for (auto& l : juce::StringArray::fromLines (list))         // "packed <ms>", then "<sha>\t<size>\t<path>" in the order of the ZIP entries
    {
        if (l.startsWith ("packed ")) { packed = l.substring (7).getLargeIntValue(); continue; }
        if (const auto c = juce::StringArray::fromTokens (l, "\t", ""); c.size() == 3) { byPath[c[2]] = files.size(); files.push_back ({ c[2], c[0], c[1].getLargeIntValue() }); }
    }
    if ((int) files.size() + 1 != z.getNumEntries()) files.clear();
}

bool Bundle::isOriginal (const File& root, const File& f, const juce::MemoryBlock& data) const
{
    const auto it = byPath.find (Folders::below (root, f));      // called by several threads with the same root
    return it != byPath.end() && files[it->second].size == (juce::int64) data.getSize() && files[it->second].sha == juce::SHA256 (data).toHexString();
}

static bool makeFolder (const File& f) { return f.createDirectory().wasOk() || f.isDirectory(); }     // fails if another thread creates it at the same moment, so look again
static void inParallel (size_t n, const std::function<void (std::atomic<size_t>&)>& work)
{
    std::atomic<size_t> next { 0 }; std::vector<std::thread> t; const auto count = std::min<size_t> (n, (size_t) juce::jlimit (1, 8, juce::SystemStats::getNumCpus()));
    for (size_t i = 0; i < count; ++i) t.emplace_back ([&] { work (next); });
    for (auto& x : t) x.join();
}

// Only one plugin at a time unpacks into a folder.
struct FolderLock
{
    explicit FolderLock (const String& folder)
        #if JUCE_WINDOWS
         : lock ("Plugxoloti library " + String::toHexString (folder.hashCode64())) { lock.enter(); }
    ~FolderLock() { lock.exit(); }
    juce::InterProcessLock lock;
        #else   // JUCE's lock has no effect between plugins in the same program here, flock has
         : file (::open (File::getSpecialLocation (File::tempDirectory).getChildFile ("plugxoloti-library-" + String::toHexString (folder.hashCode64()) + ".lock").getFullPathName().toRawUTF8(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600)) { if (file >= 0) while (::flock (file, LOCK_EX) != 0 && errno == EINTR) {} }
    ~FolderLock() { if (file >= 0) ::close (file); }
    const int file;
        #endif
};

Bundle::Report Bundle::unpack (const File& root, Mode mode) const
{
    Report rep; if (isEmpty()) return rep;
    const FolderLock lock (root.getFullPathName());     // several plugins may start at once
    const auto marker = root.getChildFile (".bundled"); std::map<String, String> installed; String had; juce::int64 hadPacked = 0;       // what we put there, to tell the user's changes from old versions
    for (auto& l : juce::StringArray::fromLines (marker.loadFileAsString()))
        if (l.startsWith ("version ")) had = l.substring (8); else if (l.startsWith ("packed ")) hadPacked = l.substring (7).getLargeIntValue(); else if (l.containsChar ('\t')) installed[l.fromFirstOccurrenceOf ("\t", false, false)] = l.upToFirstOccurrenceOf ("\t", false, false);
    if (mode == Mode::start && had.isNotEmpty() && (had == version || hadPacked > packed)) return rep;     // up to date, or a newer Plugxoloti was here
    rep.ran = true; std::mutex m; std::atomic<int> added { 0 }, updated { 0 };

    // The first time everything goes to a second folder that is renamed at the end: an interrupted start leaves no half-filled library.
    const bool fresh = ! root.exists(); const auto temp = root.getSiblingFile (root.getFileName() + ".unpacking"); auto target = root;
    if (fresh) { temp.deleteRecursively(); target = temp; if (const auto r = temp.createDirectory(); r.failed()) { rep.failed.add (r.getErrorMessage()); return rep; } }
    if (mode == Mode::replace) rep.backup = root.getSiblingFile (root.getFileName() + "-changed").getChildFile (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S"));
    { juce::StringArray dirs; for (auto& e : files) if (e.path.containsChar ('/')) dirs.add (e.path.upToLastOccurrenceOf ("/", false, false)); dirs.removeDuplicates (false); if (fresh) for (auto& d : dirs) target.getChildFile (d).createDirectory(); }

    inParallel (files.size(), [&] (std::atomic<size_t>& next)
    {
        juce::MemoryInputStream in (zip, zipSize, false); juce::ZipFile z (in);
        for (size_t i; (i = next++) < files.size();)
        {
            auto& e = files[i]; const auto f = target.getChildFile (e.path); bool there = false;
            auto fail = [&] { const std::lock_guard g (m); rep.failed.add (e.path); };
            if (! fresh)
            {
                const auto old = installed.find (e.path); there = f.exists();
                if (! there && mode == Mode::start && old != installed.end()) continue;        // deleted on purpose: only a repair brings it back
                if (there)
                {
                    juce::MemoryBlock now; if (! f.existsAsFile() || ! f.loadFileAsData (now)) { fail(); continue; }
                    const auto sha = juce::SHA256 (now).toHexString(); if (sha == e.sha) continue;
                    if (old == installed.end() || old->second != sha)          // changed by the user
                    {
                        { const std::lock_guard g (m); rep.changed.add (e.path); } if (mode != Mode::replace) continue;
                        const auto keep = rep.backup.getChildFile (e.path); if (! makeFolder (keep.getParentDirectory()) || ! f.copyFileTo (keep)) { fail(); continue; }
                    }
                }
            }
            juce::MemoryBlock data; { const std::unique_ptr<juce::InputStream> s (z.createStreamForEntry ((int) i + 1)); if (s) s->readIntoMemoryBlock (data); }
            if (z.getEntry ((int) i + 1)->filename != e.path || (juce::int64) data.getSize() != e.size) { fail(); continue; }
            bool ok; if (fresh) { juce::FileOutputStream o (f, 16); ok = o.openedOk() && o.write (data.getData(), data.getSize()); }      // no buffer, and no flush(): that waits for the disk every time
            else ok = makeFolder (f.getParentDirectory()) && (data.isEmpty() ? f.create().wasOk() && f.replaceWithText ({}) : f.replaceWithData (data.getData(), data.getSize()));      // replaced in one step
            if (! ok) fail(); else if (there) ++updated; else ++added;
        }
    });
    rep.added = added; rep.updated = updated; rep.changed.sort (true); rep.failed.sort (true);
    if (rep.failed.isEmpty())          // otherwise the next start tries again
    {
        juce::MemoryOutputStream o; o << "Written by Plugxoloti: the bundled files and their original SHA-256. It is needed to notice your changes.\nversion " << version << "\npacked " << String (packed) << "\n";
        for (auto& e : files) o << e.sha << "\t" << e.path << "\n"; target.getChildFile (".bundled").replaceWithData (o.getData(), o.getDataSize());
    }
    if (fresh)      // a virus scanner may still be reading the new files
    {
        bool ok = false; for (int i = 0; i < 100 && ! (ok = temp.moveFileTo (root)); ++i) juce::Thread::sleep (50);
        if (! ok) { if (! temp.copyDirectoryTo (root)) rep.failed.add (root.getFullPathName()); temp.deleteRecursively(); }
    }
    return rep;
}
