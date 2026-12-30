#include "Trust.h"
#include "Bundle.h"
#include <juce_cryptography/juce_cryptography.h>
#include <regex>
#if JUCE_WINDOWS
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
#else
 #include <sys/stat.h>
#endif
using juce::String;

// Another number whenever the file was saved. The time alone is too coarse to notice that another program withdrew an approval just now, but each save makes a new file with a number of its own.
static juce::int64 stampOf (const juce::File& f)
{
   #if JUCE_WINDOWS
    const auto h = CreateFileW (f.getFullPathName().toWideCharPointer(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr); if (h == INVALID_HANDLE_VALUE) return 0;
    BY_HANDLE_FILE_INFORMATION i {}; const bool ok = GetFileInformationByHandle (h, &i) != 0; CloseHandle (h); if (! ok) return 0;
    auto join = [] (DWORD high, DWORD low) { return (juce::uint64) high << 32 | low; }; const juce::uint64 mix = 0x9e3779b97f4a7c15u;
    return (juce::int64) ((join (i.ftLastWriteTime.dwHighDateTime, i.ftLastWriteTime.dwLowDateTime) * mix + join (i.nFileIndexHigh, i.nFileIndexLow)) * mix + i.nFileSizeLow);
   #else
    struct stat s; if (::stat (f.getFullPathName().toRawUTF8(), &s) != 0) return 0;
    #if JUCE_MAC
     const auto& t = s.st_mtimespec;
    #else
     const auto& t = s.st_mtim;
    #endif
    return (juce::int64) t.tv_sec * 1000000000 + t.tv_nsec + (juce::int64) s.st_ino;
   #endif
}

juce::File TrustStore::testFile;
juce::File TrustStore::defaultFile() { return testFile != juce::File() ? testFile : Folders::home().getChildFile ("approved-code.txt"); }
void TrustStore::load()
{
    loaded = true; stamp = stampOf (file); entries.clear();
    for (auto& l : juce::StringArray::fromLines (file.loadFileAsString())) if (const auto h = l.upToFirstOccurrenceOf ("\t", false, false).trim(); h.length() == 64 && h.containsOnly ("0123456789abcdef")) entries[h] = l.fromFirstOccurrenceOf ("\t", false, false);
}
void TrustStore::save()
{
    String t ("# Code from patches that you approved in Plugxoloti. One SHA-256 per line. Delete a line to be asked again.\n"); for (auto& [h, n] : entries) t << h << "\t" << n << "\n";
    file.getParentDirectory().createDirectory(); file.replaceWithText (t, false, false, "\n"); stamp = stampOf (file);
}
bool TrustStore::approved (const String& h) { const juce::ScopedLock sl (lock); if (! loaded || stampOf (file) != stamp) load(); return entries.count (h) > 0; }
void TrustStore::approve (const String& h, const String& title) { const juce::ScopedLock sl (lock); load(); if (h.length() != 64 || entries.count (h)) return; entries[h] = title.removeCharacters ("\r\n\t").substring (0, 80) + "\t" + juce::Time::getCurrentTime().toISO8601 (true); save(); }
void TrustStore::withdraw (const String& h) { const juce::ScopedLock sl (lock); load(); if (entries.erase (h)) save(); }

namespace
{
bool plainData (const String& s) { return s.containsOnly ("0123456789+-., \t\r\n"); }     // a list of numbers cannot do anything
struct Section { String name, code; };
std::vector<Section> sections (const ModuleDef& d, const CodeReview::Attribs& at)
{
    std::vector<Section> r;
    for (auto& a : d.attribs) if (a.code) { auto it = at.find (a.name); const auto v = it != at.end() ? it->second : a.defaultValue; if (v.trim().isNotEmpty()) r.push_back ({ "Text entered in the field '" + a.name + "', inserted into the code", v }); }
    for (auto& a : d.attribs) if (a.kind == "combo" && ! std::all_of (a.cvalues.begin(), a.cvalues.end(), plainData)) { String s; for (int i = 0; i < a.cvalues.size(); ++i) s << "/* " << a.menu[i].replace ("*/", "* /").replaceCharacters ("\r\n", "  ") << " */  " << a.cvalues[i] << "\n"; r.push_back ({ "Code inserted by the menu '" + a.name + "'", s }); }
    const auto inc = CodeGen::includesOf (d, d.verified); if (! inc.text.empty()) r.push_back ({ "Included files: " + inc.names.joinIntoString (", "), String::fromUTF8 (inc.text.c_str()) });
    if (inc.missing.isNotEmpty()) r.push_back ({ "Included file that could not be read: " + inc.missing, {} });
    const std::pair<const char*, const String*> code[] { { "State and functions", &d.declaration }, { "Init: runs once when loaded", &d.init }, { "Block (k-rate): runs 3000 times a second", &d.krate }, { "Sample (s-rate): runs 48000 times a second", &d.srate }, { "MIDI: runs for each MIDI message", &d.midi }, { "Dispose: runs when unloaded", &d.dispose } };
    for (auto& [n, c] : code) if (c->trim().isNotEmpty()) r.push_back ({ n, *c });
    return r;
}
// Characters that change how text looks without being visible are written out.
String visible (const String& s, bool& found)
{
    String o; o.preallocateBytes (s.getNumBytesAsUTF8() + 16);
    for (auto p = s.getCharPointer(); ! p.isEmpty();) { const auto c = p.getAndAdvance(); if (c == '\r') continue; if ((c < 32 && c != '\n' && c != '\t') || c == 127 || (c >= 0x200b && c <= 0x200f) || (c >= 0x2028 && c <= 0x202e) || (c >= 0x2060 && c <= 0x206f) || c == 0xfeff || (c >= 0xe0000 && c <= 0xe007f)) { o << "<U+" << String::toHexString ((int) c).toUpperCase() << ">"; found = true; } else o << String::charToString (c); }
    return o;
}
struct Rule { std::regex re; bool serious; const char* what; };
const std::vector<Rule>& rules()
{
    static const std::vector<Rule> r = [] { std::vector<Rule> v; auto add = [&v] (const char* re, bool s, const char* w) { v.push_back ({ std::regex (re), s, w }); };
        add (R"(\*\s*\)\s*\(?\s*0x[0-9A-Fa-f]{4,})", true, "Uses a fixed memory address");
        add (R"(\*\s*\)\s*\(\s*(u?int(32|64)?(_t)?|long|unsigned|uintptr_t|size_t)\s*\))", true, "Turns a number into a memory address");
        add (R"(\(\s*\*\s*\w*\s*\)\s*\()", true, "Calls or declares a function through an address");
        add (R"(\b(__asm__|__asm|asm|__ASM)\b)", true, "Contains machine code instructions");
        add (R"(\bf_(write|rename|unlink|mkdir|truncate)\b|\bFA_(WRITE|CREATE\w*)\b)", false, "Writes files in the SD-card folder");
        add (R"(\bf_(open|opendir)\b)", false, "Opens files in the SD-card folder");
        add (R"(\bchThdCreate\w*)", false, "Starts a background thread");
        add (R"(\bwhile\s*\(\s*(1|true)\s*\)|\bfor\s*\(\s*;\s*;\s*\))", false, "Endless loop: can freeze the audio if it never exits");
        add (R"(^\s*#\s*define\s+(if|else|while|for|return|int|float|sizeof|switch|case)\b)", true, "Redefines a word of the C language");
        add (R"(##)", false, "Builds names with macros: harder to search for");
        add (R"(\S[ \t]{60,}\S)", true, "Code pushed far to the right, easy to overlook");
        return v; }();
    return r;
}
}

static String attribOf (const ModuleDef& d, const CodeReview::Attribs& at, const char* kind) { for (auto& a : d.attribs) if (a.kind == kind) { auto it = at.find (a.name); return (it != at.end() ? it->second : a.defaultValue).trim(); } return {}; }
static bool hasHost (const ModuleDef& d) { return std::any_of (d.attribs.begin(), d.attribs.end(), [] (auto& a) { return a.kind == "host"; }); }
bool CodeReview::usesNetwork (const ModuleDef& d) { return (d.declaration + d.init + d.krate + d.srate + d.midi + d.dispose).contains ("plx_net_"); }
const char* CodeReview::blockedText (const ModuleDef& d) { return d.verified && usesNetwork (d) ? "Not running: this patch wants to use the network and you have not allowed it" : d.root != juce::File() ? "Not running: this module is not verified (community, your own, or changed) and you have not approved it" : "Not running: this code came with the patch and you have not approved it"; }
bool CodeReview::isShipped (const ModuleDef& d) { return d.verified && (d.includes.isEmpty() || ! CodeGen::includesOf (d, true).altered); }
bool CodeReview::needsApproval (const ModuleDef& d, const Attribs& at)
{
    if (! isShipped (d)) return true;
    if (usesNetwork (d)) { if (! hasHost (d)) return true; const auto h = attribOf (d, at, "host").toLowerCase(); if (h.isNotEmpty() && h != "localhost" && h != "127.0.0.1") return true; }     // a patch must not send your sound away or open a port without asking
    for (auto& a : d.attribs) if (a.code) if (auto it = at.find (a.name); it != at.end() && it->second != a.defaultValue && ! plainData (it->second)) return true;
    return false;
}
String CodeReview::hashOf (const ModuleDef& d, const Attribs& at)
{
    juce::MemoryOutputStream o; auto add = [&o] (const char* tag, const String& raw) { const auto v = raw.removeCharacters ("\r"); o << tag << ":" << (int) v.getNumBytesAsUTF8() << ":" << v << "\n"; };     // lengths keep fields from running into each other
    for (auto& p : d.inlets) { add ("in", p.name); add ("t", String ((int) p.type)); } for (auto& p : d.outlets) { add ("out", p.name); add ("t", String ((int) p.type)); }
    for (auto& p : d.params) { add ("param", p.name); add ("t", p.type); } for (auto& p : d.displays) { add ("disp", p.name); add ("t", p.type); }
    for (auto& a : d.attribs)
    {
        add ("attr", a.name); add ("t", a.kind); for (auto& m : a.menu) add ("menu", m); for (auto& c : a.cvalues) add ("c", c);
        if (a.code || (d.verified && usesNetwork (d))) { auto it = at.find (a.name); add ("text", it != at.end() ? it->second : a.defaultValue); }
    }
    for (auto& i : d.includes) add ("include", i); const auto inc = CodeGen::includesOf (d, d.verified); add ("included", String::fromUTF8 (inc.text.c_str()));
    add ("declaration", d.declaration); add ("init", d.init); add ("krate", d.krate); add ("srate", d.srate); add ("midi", d.midi); add ("dispose", d.dispose);
    return juce::SHA256 (o.getMemoryBlock()).toHexString();
}
CodeReview CodeReview::make (const ModuleDef& d, const Attribs& at, const String& path)
{
    CodeReview r; r.paths.add (path); r.title = path.fromLastOccurrenceOf ("/", false, false) + "  (" + d.id + ")"; r.verified = ! needsApproval (d, at); r.network = d.verified && usesNetwork (d); r.hash = hashOf (d, at);
    static const char* types[] { "bool", "int", "frac", "audio", "string" }; bool odd = false; String head; head << "Module " << d.id << "\n"; if (d.author.isNotEmpty()) head << "Author (as stated in the file): " << d.author.trim() << "\n"; if (d.description.trim().isNotEmpty()) head << "Description: " << d.description.trim() << "\n";
    auto ports = [&head] (const char* n, auto& list, auto&& type) { if (list.empty()) return; head << n; for (auto& p : list) head << "  " << p.name << " [" << type (p) << "]"; head << "\n"; };
    ports ("Inputs:  ", d.inlets, [] (auto& p) { return String (types[(int) p.type]); }); ports ("Outputs: ", d.outlets, [] (auto& p) { return String (types[(int) p.type]); }); ports ("Knobs:   ", d.params, [] (auto& p) { return p.type; });
    int netLine = 0; if (usesNetwork (d)) { head << "Network: " << (hasHost (d) ? "sends sound to " + (attribOf (d, at, "host").isEmpty() ? String ("(no address yet)") : attribOf (d, at, "host")) : String ("receives sound")) << ", UDP port " << attribOf (d, at, "spinner") << "\n"; netLine = juce::StringArray::fromLines (head.trimEnd()).size(); }
    head = visible (head, odd); for (auto& l : juce::StringArray::fromLines (head.trimEnd())) r.text << "// " << l << "\n"; r.bare = String::repeatedString ("\n", r.text.length() - r.text.removeCharacters ("\n").length());
    int line = juce::StringArray::fromLines (r.text).size() - 1;
    if (netLine) r.findings.push_back ({ netLine, true, hasHost (d) ? "Sends sound to another computer: check the address" : "Opens a network port on this computer" });
    for (auto& s : sections (d, at))
    {
        bool hid = false; const auto title = visible (s.name, hid).replaceCharacters ("\n", " "), code = visible (s.code, hid).trimEnd() + "\n"; const auto h = "\n//======== " + title + " ========\n"; r.text << h; r.bare << h; line += 2;
        if (hid) r.findings.push_back ({ line, true, "Contains invisible characters, shown as <U+...>" });
        r.text << code; const auto bare = String::fromUTF8 (CodeGen::withoutComments (code.toStdString()).c_str()); r.bare << bare; if (! bare.endsWithChar ('\n')) r.bare << "\n";
        auto lines = juce::StringArray::fromLines (bare); const int count = juce::StringArray::fromLines (code).size() - 1; std::map<const char*, int> seen;
        for (int i = 0; i < lines.size() && r.findings.size() < 200; ++i)
        {
            if (lines[i].length() > 400) { if (seen["long"]++ < 3) r.findings.push_back ({ line + i + 1, false, "Very long line: scroll right to see all of it" }); }
            if (lines[i].containsOnly ("0123456789abcdefABCDEFxX,.+-{}; \t")) continue;      // tables of numbers
            const auto u = lines[i].toStdString(); for (size_t at0 = 0; at0 < u.size(); at0 += 900) { const auto part = u.substr (at0, 1000); try { for (auto& q : rules()) if (std::regex_search (part, q.re) && seen[q.what]++ < 5) r.findings.push_back ({ line + i + 1, q.serious, q.what }); } catch (const std::exception&) { r.findings.push_back ({ line + i + 1, true, "This line could not be checked" }); } }
        }
        line += count;
    }
    std::stable_sort (r.findings.begin(), r.findings.end(), [] (auto& a, auto& b) { return a.serious > b.serious; }); return r;
}
