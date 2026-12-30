// packlib <library folder> <output.zip>: packs the modules and patches that go into the binaries. Leaves the output alone if nothing changed.
#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include <iostream>

int main (int argc, char** argv)
{
    if (argc != 3) { std::cout << "packlib <library folder> <output.zip>\n"; return 1; }
    const auto cwd = juce::File::getCurrentWorkingDirectory(), lib = cwd.getChildFile (argv[1]), out = cwd.getChildFile (argv[2]);
    juce::StringArray paths { "LICENSE", "SOURCES.txt", "EXCLUDED.txt", "unsupported.txt" };       // axoloti_sampler and anything else in the folder is not packed
    for (auto* d : { "plugxoloti", "factory", "ksoloti", "contrib", "community", "patches" })
        for (auto& f : juce::RangedDirectoryIterator (lib.getChildFile (d), true, "*", juce::File::findFiles)) if (! f.getFile().getFileName().endsWithChar ('~') && ! f.getFile().getFileName().startsWithChar ('.')) paths.add (f.getFile().getRelativePathFrom (lib).replaceCharacter ('\\', '/'));
    paths.sort (true); juce::String list; std::vector<juce::MemoryBlock> data ((size_t) paths.size()); size_t total = 0;
    for (int i = 0; i < paths.size(); ++i)
    {
        auto& b = data[(size_t) i]; if (! lib.getChildFile (paths[i]).loadFileAsData (b)) { std::cout << "cannot read " << paths[i] << "\n"; return 1; }
        if (paths[i].containsAnyOf ("\t\r\n")) { std::cout << "bad name " << paths[i] << "\n"; return 1; }
        list << juce::SHA256 (b).toHexString() << "\t" << (juce::int64) b.getSize() << "\t" << paths[i] << "\n"; total += b.getSize();
    }
    if (out.existsAsFile()) { juce::ZipFile z (out); if (z.getNumEntries()) if (std::unique_ptr<juce::InputStream> s (z.createStreamForEntry (0)); s && s->readEntireStreamAsString().fromFirstOccurrenceOf ("\n", false, false) == list) { std::cout << "library unchanged, " << paths.size() << " files\n"; return 0; } }
    const auto now = juce::Time::getCurrentTime(); list = "packed " + juce::String (now.toMilliseconds()) + "\n" + list; juce::ZipFile::Builder zip;
    zip.addEntry (new juce::MemoryInputStream (list.toRawUTF8(), list.getNumBytesAsUTF8(), true), 9, "SHA256.txt", now);
    for (int i = 0; i < paths.size(); ++i) zip.addEntry (new juce::MemoryInputStream (data[(size_t) i], false), 9, paths[i], now);
    out.getParentDirectory().createDirectory(); juce::TemporaryFile t (out); { juce::FileOutputStream o (t.getFile()); double p = 0; if (! o.openedOk() || ! zip.writeToStream (o, &p)) { std::cout << "cannot write " << out.getFullPathName() << "\n"; return 1; } }
    if (! t.overwriteTargetFileWithTemporary()) { std::cout << "cannot replace " << out.getFullPathName() << "\n"; return 1; }
    std::cout << "packed " << paths.size() << " files, " << total / 1000000 << " MB, as " << out.getSize() / 1000000 << " MB\n"; return 0;
}
