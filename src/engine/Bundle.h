// Where Plugxoloti keeps its files, and the library that is packed into the program.
#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <vector>

namespace Folders
{
    juce::File home();              // %APPDATA%/Plugxoloti; on a Mac ~/Library/Application Support/Plugxoloti, on Linux ~/.config/Plugxoloti. The environment variable PLUGXOLOTI_HOME replaces it (tests, portable use).
    juce::File library();           // home/library, or an existing folder named in home/library.txt
    // The path of f inside root, with "/", or nothing. Compares text only. JUCE's getRelativePathFrom, exists() and the like convert the text
    // inside the File object itself on Windows: two threads doing that with the same object, even a const one, corrupt the memory.
    inline juce::String below (const juce::File& root, const juce::File& f) { return f.isAChildOf (root) ? f.getFullPathName().substring (root.getFullPathName().length()).trimCharactersAtStart ("\\/").replaceCharacter ('\\', '/') : juce::String(); }
    inline juce::File modules() { return home().getChildFile ("modules"); }     // the user's own modules
    inline juce::File patches() { return home().getChildFile ("patches"); }     // the user's own patches
    inline juce::File sdCard()  { return home().getChildFile ("sdcard"); }
}

// All modules and patches that come with Plugxoloti: a ZIP inside the binary, its first entry lists the SHA-256 of every file.
class Bundle
{
public:
    static const Bundle& get();
    struct Entry { juce::String path, sha; juce::int64 size; };
    bool isEmpty() const { return files.empty(); }
    const std::vector<Entry>& entries() const { return files; }
    // True if this is exactly the content we ship for this place in the library. Only such code counts as verified.
    bool isOriginal (const juce::File& library, const juce::File&, const juce::MemoryBlock& content) const;

    // start:   first run unpacks everything. After an update of Plugxoloti: adds new files and renews those nobody touched.
    // repair:  also brings back missing files.   replace: also puts originals in place of changed files, which move to `backup`.
    // Files that are not ours are never touched, changed ones are only reported.
    enum class Mode { start, repair, replace };
    struct Report { int added = 0, updated = 0; juce::StringArray changed, failed; juce::File backup; bool ran = false; };
    Report unpack (const juce::File& library, Mode) const;
private:
    Bundle();
    const void* zip = nullptr; size_t zipSize = 0; juce::String version; juce::int64 packed = 0;
    std::vector<Entry> files; std::map<juce::String, size_t> byPath;
};
