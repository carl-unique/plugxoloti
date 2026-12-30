#include "ModuleDef.h"
#include "Bundle.h"
#include "Prelude.h"
#include <atomic>
#include <cstring>
#include <functional>
#include <regex>
#include <set>
#include <thread>

using juce::String;

String charEscape (const String& s)
{
    static const std::map<juce::juce_wchar, const char*> m { {'_',"__"},{' ',"_space_"},{'*',"_star_"},{'/',"_slash_"},{'-',"_dash_"},{'+',"_plus_"},
        {'~',"_tilde_"},{'%',"_pct_"},{'@',"_at_"},{'!',"_excl_"},{'#',"_hash_"},{'$',"_dollar_"},{'&',"_amp_"},{'(',"_bo_"},{')',"_bc_"},{'>',"_gt_"},
        {'<',"_lt_"},{'=',"_eq_"},{':',"_colon_"},{'.',"_dot_"},{',',"_comma_"},{'?',"_questn_"},{';',"_semicln_"},{'\'',"_squot_"},{'"',"_dquot_"} };
    String r;
    for (auto p = s.getCharPointer(); ! p.isEmpty(); ++p)
        if (auto it = m.find (*p); it != m.end()) r << it->second; else if (*p < 128 && ! juce::CharacterFunctions::isLetterOrDigit (*p)) r << "_u" << String::toHexString ((int) *p) << "_"; else r << String::charToString (*p);     // the result is pasted into code: names only
    return r;
}

bool isPlainRelativePath (const String& p) { return p.isNotEmpty() && ! p.startsWithChar ('/') && ! p.startsWithChar ('\\') && ! p.startsWithChar ('~') && ! p.containsChar (':'); }

static PortType portType (const String& tag)
{
    if (tag.startsWith ("frac32buffer")) return PortType::Buffer;
    if (tag.startsWith ("bool32"))       return PortType::Bool;
    if (tag.startsWith ("int32"))        return PortType::Int;
    if (tag.startsWith ("charptr32"))    return PortType::String;
    return PortType::Frac;
}

ModuleDef::Ptr ModuleDef::parse (const juce::XmlElement& x, const String& prefix, const juce::File& file)
{
    auto d = std::make_shared<ModuleDef>();
    d->id = prefix + x.getStringAttribute ("id");
    d->uuid = x.getStringAttribute ("uuid"); d->sha = x.getStringAttribute ("sha"); d->file = file;
    auto text = [&x] (const char* n) { auto* c = x.getChildByName (n); return c ? c->getAllSubText() : String(); };
    d->description = text ("sDescription"); d->author = text ("author");
    for (auto* e : x.getChildWithTagNameIterator ("upgradeSha")) d->upgradeShas.add (e->getAllSubText().trim());
    auto each = [&x] (const char* n, auto&& f) { if (auto* c = x.getChildByName (n)) for (auto* e : c->getChildIterator()) if (! e->isTextElement()) f (*e); };
    each ("inlets",  [&] (auto& e) { d->inlets.push_back  ({ e.getStringAttribute ("name"), portType (e.getTagName()) }); });
    each ("outlets", [&] (auto& e) { d->outlets.push_back ({ e.getStringAttribute ("name"), portType (e.getTagName()) }); });
    each ("includes", [&] (auto& e) { d->includes.add (e.getAllSubText().trim()); });
    each ("params", [&] (auto& e)
    {
        ParamDef p { e.getStringAttribute ("name"), e.getTagName() };
        const auto cls = e.getStringAttribute ("class");   // older files put the curve in a Java class name
        if (cls.contains ("KDTimeExp")) p.type = "frac32.s.map.kdecaytime.exp";
        else if (cls.contains ("KLineTimeExp2")) p.type = "frac32.s.map.klineartime.exp2";
        else if (cls.contains ("GainSquare")) p.type = "frac32.u.map.squaregain";
        else if (cls.contains ("Gain16")) p.type = "frac32.u.map.gain16";
        else if (cls.contains ("Gain")) p.type = "frac32.u.map.gain";
        if (auto* v = e.getChildByName ("DefaultValue")) p.defaultValue = v->getDoubleAttribute ("v");
        if (auto* v = e.getChildByName ("MinValue")) p.minValue = v->getIntAttribute ("i");
        if (auto* v = e.getChildByName ("MaxValue")) p.maxValue = v->getIntAttribute ("i");
        d->params.push_back (p);
    });
    each ("attribs", [&] (auto& e)
    {
        AttribDef a { e.getStringAttribute ("name"), e.getTagName() };
        if (auto* m = e.getChildByName ("MenuEntries")) for (auto* s : m->getChildIterator()) a.menu.add (s->getAllSubText());
        if (auto* m = e.getChildByName ("CEntries"))    for (auto* s : m->getChildIterator()) a.cvalues.add (s->getAllSubText());
        a.defaultValue = a.kind == "combo" ? a.menu[0] : a.kind == "spinner" ? e.getStringAttribute ("DefaultValue", e.getStringAttribute ("MinValue", "0")) : String();
        d->attribs.push_back (a);
    });
    each ("displays", [&] (auto& e)
    {
        DisplayDef p { e.getStringAttribute ("name"), e.getTagName() };
        p.length = p.type == "vscale" ? 0 : p.type == "int8array128.xy" ? 64 : p.type.contains ("128") ? 32 : 1;
        p.label = ! e.getBoolAttribute ("noLabel"); d->displays.push_back (p);
    });
    d->declaration = text ("code.declaration"); d->init = text ("code.init"); d->krate = text ("code.krate");
    d->srate = text ("code.srate"); d->dispose = text ("code.dispose"); d->midi = text ("code.midihandler");
    return d;
}

std::vector<ModuleDef::Ptr> ModuleDef::parseFile (const juce::File& f, const juce::MemoryBlock& content, const String& prefix, const juce::File& root, bool verified)
{
    std::vector<Ptr> r;
    if (auto x = juce::parseXML (String::createStringFromData (content.getData(), (int) content.getSize())))
        for (auto* e : x->getChildWithTagNameIterator ("obj.normal")) { auto d = std::const_pointer_cast<ModuleDef> (parse (*e, prefix, f)); d->root = root; d->verified = verified; r.push_back (d); }
    return r;
}

int ModuleDef::findInlet  (const String& n) const { for (size_t i = 0; i < inlets.size();  ++i) if (inlets[i].name  == n) return (int) i; return -1; }
int ModuleDef::findOutlet (const String& n) const { for (size_t i = 0; i < outlets.size(); ++i) if (outlets[i].name == n) return (int) i; return -1; }

std::function<bool (const juce::File&, const juce::MemoryBlock&)> Library::original;
bool Library::isOriginal (const juce::File& f) { if (! original) return true; juce::MemoryBlock b; return f.loadFileAsData (b) && original (f, b); }
void Library::addFolder (const juce::File& root, bool verified)
{
    std::vector<juce::File> files; for (auto& entry : juce::RangedDirectoryIterator (root, true, "*.axo")) files.push_back (entry.getFile());
    std::vector<std::vector<ModuleDef::Ptr>> read (files.size()); std::atomic<size_t> next { 0 }; std::vector<std::thread> threads;
    auto work = [&] { for (size_t i; (i = next++) < files.size();)
    {
        auto f = files[i];
        const auto dir = Folders::below (root, f).upToLastOccurrenceOf ("/", true, false), prefix = dir.endsWithChar ('/') ? dir : String();
        juce::MemoryBlock content; if (! f.loadFileAsData (content)) continue;
        for (auto& d : ModuleDef::parseFile (f, content, prefix, root, verified && (! original || original (f, content))))
            read[i].push_back (d);
    } };
    for (int i = 0; i < juce::jlimit (0, 7, juce::SystemStats::getNumCpus() - 1) && files.size() > 50; ++i) threads.emplace_back (work); work(); for (auto& t : threads) t.join();
    for (auto& list : read)             // in the order of the files, so the first of two modules with the same name is always the same one
        for (auto& d : list)
        {
            byId.emplace (d->id, d);
            if (d->uuid.isNotEmpty()) byHash.emplace (d->uuid, d);
            if (d->sha.isNotEmpty())  byHash.emplace (d->sha, d);
        }
    for (auto& entry : juce::RangedDirectoryIterator (root, true, "*.axs"))
    {
        const auto id = Folders::below (root, entry.getFile()).dropLastCharacters (4); if (subPatches.emplace (id, entry.getFile()).second && verified && isOriginal (entry.getFile())) verifiedSubs.insert (id);
    }
    for (auto& [id, d] : byId) for (auto& s : d->upgradeShas) byHash.emplace (s, d);
}

bool ModuleDef::needsHardware() const
{
    const auto all = declaration + init + krate + srate; const bool display = all.contains ("i2cMasterTransmit") && (all.containsIgnoreCase ("SSD1306") || all.containsIgnoreCase ("SH1106"));
    for (auto* t : { &declaration, &init, &krate, &srate }) for (auto* w : { display ? "SPID" : "I2CD", "SPID", "PWMD", "DAC->", "DMA2D", "&SD1", "&SD2", "&SD3", "USART", "ADAU1961" }) if (t->contains (w)) return true;
    return id.startsWith ("gpio/i2c") || id.startsWith ("gpio/spi") || id.startsWith ("gpio/serial") || id.startsWith ("gpio/out/pwm") || id.startsWith ("gpio/out/analog");
}
void Library::hideUnusable (const juce::File& list)
{
    hiddenIds.clear(); for (auto& l : juce::StringArray::fromLines (list.loadFileAsString())) if (l.isNotEmpty() && ! l.startsWithChar ('#')) hiddenIds.insert (l.upToFirstOccurrenceOf ("\t", false, false));
    for (auto& [id, d] : byId) if (d->needsHardware()) hiddenIds.insert (id);
}

ModuleDef::Ptr Library::find (const String& id, const String& uuid, const String& sha) const
{
    for (auto& h : { uuid, sha }) if (h.isNotEmpty()) if (auto it = byHash.find (h); it != byHash.end()) return it->second;
    auto it = byId.find (id);
    return it == byId.end() ? nullptr : it->second;
}

std::vector<ModuleDef::Ptr> Library::variants (const String& id) const
{
    std::vector<ModuleDef::Ptr> r;
    for (auto [a, b] = byId.equal_range (id); a != b; ++a) r.push_back (a->second);
    return r;
}

void Library::replace (ModuleDef::Ptr d)
{
    bool done = false;
    for (auto [a, b] = byId.equal_range (d->id); a != b; ++a)
        if (a->second->uuid == d->uuid) { a->second = d; done = true; }
    if (! done) byId.emplace (d->id, d);
    if (d->uuid.isNotEmpty()) byHash[d->uuid] = d;
    if (d->sha.isNotEmpty())  byHash[d->sha] = d;
}

// ---------------------------------------------------------------------------------------------
// Axoloti code tabs are written as members of a C++ class. Each instance gets its own compiled
// unit, so members simply become file-scope variables and functions of plain C.
namespace
{
std::string stripComments (const std::string& s)
{
    std::string o; o.reserve (s.size());
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] == '"' || s[i] == '\'') { char q = s[i]; o += s[i++]; while (i < s.size() && s[i] != q) { if (s[i] == '\\') o += s[i++]; if (i < s.size()) o += s[i++]; } o += q; }
        else if (s.compare (i, 2, "//") == 0) { while (i < s.size() && s[i] != '\n') ++i; o += '\n'; }
        else if (s.compare (i, 2, "/*") == 0) { i += 2; while (i < s.size() && s.compare (i, 2, "*/") != 0) { if (s[i] == '\n') o += '\n'; ++i; } ++i; o += ' '; }
        else if (s[i] != '\r') o += s[i];
    }
    return o;
}
bool isId (char c) { return std::isalnum ((unsigned char) c) || c == '_'; }

// "=" outside of brackets: an initialiser, not a default argument
bool assigns (const std::string& s) { int d = 0; for (char c : s) { if (c == '(') ++d; else if (c == ')') --d; else if (c == '=' && d == 0) return true; } return false; }
// Split class-body text into top-level statements (";"-terminated, or function bodies).
std::vector<std::string> statements (const std::string& s)
{
    std::vector<std::string> r; std::string cur; int depth = 0;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const char c = s[i];
        if (c == '#' && cur.find_first_not_of (" \t\n") == std::string::npos)
        {   // preprocessor line, with continuations
            std::string l; while (i < s.size() && ! (s[i] == '\n' && (l.empty() || l.back() != '\\'))) l += s[i++];
            r.push_back (l + "\n"); cur.clear(); continue;
        }
        cur += c;
        if (c == '"' || c == '\'') { while (++i < s.size() && s[i] != c) { cur += s[i]; if (s[i] == '\\' && i + 1 < s.size()) cur += s[++i]; } cur += c; continue; }
        if (c == '{' || c == '(' || c == '[') ++depth;
        if (c == '}' || c == ')' || c == ']') --depth;
        if (depth == 0 && c == ';') { r.push_back (cur); cur.clear(); }
        else if (depth == 0 && c == '}')
        {
            const auto brace = cur.find ('{'); const auto head = cur.substr (0, brace);
            if (head.find ('(') != std::string::npos && ! assigns (head)) { r.push_back (cur); cur.clear(); }
        }
    }
    if (cur.find_first_not_of (" \t\n;") != std::string::npos) r.push_back (cur + ";");
    return r;
}
bool isFunction (const std::string& st)
{
    const auto b = st.find ('{'); if (b == std::string::npos || st[st.find_first_not_of (" \t\n")] == '#') return false;
    const auto h = st.substr (0, b); return h.find ('(') != std::string::npos && ! assigns (h);
}
bool startsWithWord (const std::string& s, const char* w)
{
    const auto i = s.find_first_not_of (" \t\n"); const auto n = std::strlen (w);
    return i != std::string::npos && s.compare (i, n, w) == 0 && (i + n >= s.size() || ! isId (s[i + n]));
}

// "#define COLD(n) __attribute__((...))" in front of functions only says where the board should put the code.
std::string withoutAttributeMacros (std::string s)
{
    static const std::regex def (R"((^|\n)[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*)(\([^)\n]*\))[ \t]+__attribute__[^\n]*)"); std::smatch m;
    while (std::regex_search (s, m, def))
    {
        const auto name = m[2].str(); s = m.prefix().str() + "\n" + m.suffix().str();
        for (size_t at = 0; (at = s.find (name, at)) != std::string::npos;)
        {
            size_t e = at + name.size(); if ((at && isId (s[at - 1])) || (e < s.size() && isId (s[e]))) { at = e; continue; }
            { while (e < s.size() && s[e] == ' ') ++e; if (e >= s.size() || s[e] != '(') { at = e; continue; } int dep = 0; do { if (s[e] == '(') ++dep; if (s[e] == ')') --dep; ++e; } while (dep && e < s.size()); }
            s.erase (at, e - at);
        }
    }
    return s;
}

// Default arguments and reference parameters: C has neither, so calls get the missing values and "&".
struct Signature { std::vector<std::string> defaults; std::vector<bool> byRef; std::set<size_t> overloads; };
struct Signatures : std::map<std::string, Signature> { std::map<std::string, std::vector<std::string>> methods; };     // methods: function name -> structs that have it
std::string trimmed (const std::string& s) { const auto a = s.find_first_not_of (" \t\n"); return a == std::string::npos ? std::string() : s.substr (a, s.find_last_not_of (" \t\n") - a + 1); }
size_t closing (const std::string& s, size_t open)      // position of the matching bracket
{
    int dep = 0; for (size_t i = open; i < s.size(); ++i) { if (s[i] == '"' || s[i] == '\'') { const char q = s[i++]; while (i < s.size() && s[i] != q) i += s[i] == '\\' ? 2 : 1; continue; } if (s[i] == '(' || s[i] == '[' || s[i] == '{') ++dep; else if ((s[i] == ')' || s[i] == ']' || s[i] == '}') && --dep == 0) return i; } return std::string::npos;
}
std::vector<std::string> arguments (const std::string& s)
{
    std::vector<std::string> r; if (trimmed (s).empty()) return r; size_t from = 0; for (size_t i = 0; i < s.size(); ++i) { if (s[i] == '"' || s[i] == '\'') { const char q = s[i++]; while (i < s.size() && s[i] != q) i += s[i] == '\\' ? 2 : 1; } else if (s[i] == '(' || s[i] == '[' || s[i] == '{') { i = closing (s, i); if (i == std::string::npos) break; } else if (s[i] == ',') { r.push_back (s.substr (from, i - from)); from = i + 1; } } r.push_back (s.substr (from)); return r;
}
// Address of an object expression. C++ allows (c ? a : b).f(), C needs the choice made between addresses.
std::string addressOf (std::string s)
{
    s = trimmed (s); while (! s.empty() && s[0] == '(' && closing (s, 0) == s.size() - 1) s = trimmed (s.substr (1, s.size() - 2)); int d = 0, q = 0; size_t mark = std::string::npos;
    for (size_t i = 0; i < s.size(); ++i) { if (s[i] == '(' || s[i] == '[') ++d; else if (s[i] == ')' || s[i] == ']') --d; else if (d == 0 && s[i] == '?') { if (q++ == 0) mark = i; } else if (d == 0 && s[i] == ':' && q > 0 && --q == 0) return "(" + s.substr (0, mark) + "?" + addressOf (s.substr (mark + 1, i - mark - 1)) + ":" + addressOf (s.substr (i + 1)) + ")"; }
    return "&(" + s + ")";
}
// "a.b[i].feed(x)" -> "Type__feed(&(a.b[i]),x)"
std::string methodCalls (const std::string& s, const Signatures& sigs)
{
    if (sigs.methods.empty()) return s; std::string o;
    for (size_t i = 0; i < s.size();)
    {
        if (s[i] == '"' || s[i] == '\'') { const char q = s[i]; size_t e = i + 1; while (e < s.size() && s[e] != q) e += s[e] == '\\' ? 2 : 1; e = std::min (s.size(), e + 1); o += s.substr (i, e - i); i = e; continue; }
        const bool arrow = s[i] == '-' && i + 1 < s.size() && s[i + 1] == '>'; if (s[i] != '.' && ! arrow) { o += s[i++]; continue; }
        size_t b = i + (arrow ? 2 : 1), e = b; while (e < s.size() && isId (s[e])) ++e; auto m = sigs.methods.find (s.substr (b, e - b)); size_t p = e; while (p < s.size() && s[p] == ' ') ++p;
        if (m == sigs.methods.end() || p >= s.size() || s[p] != '(') { o += s.substr (i, b - i); i = b; continue; }
        const auto end = closing (s, p); size_t t = o.size(); if (end == std::string::npos) { o += s[i++]; continue; }
        if (t && o[t - 1] == ')') { int d = 0; while (t) { --t; if (o[t] == ')') ++d; else if (o[t] == '(' && --d == 0) break; } } else
        for (;;) { if (t && o[t - 1] == ']') { int d = 0; while (t) { --t; if (o[t] == ']') ++d; else if (o[t] == '[' && --d == 0) break; } continue; } if (t && isId (o[t - 1])) { while (t && isId (o[t - 1])) --t; if (t && o[t - 1] == '.') { --t; continue; } if (t > 1 && o[t - 1] == '>' && o[t - 2] == '-') { t -= 2; continue; } } break; }
        const auto object = o.substr (t); const auto pre = object.compare (0, 6, "plxref") == 0 ? object.substr (0, object.find ('_') + 1) : std::string(); auto type = m->second.front(); for (auto& c : m->second) if (pre.empty() ? c.substr (0, 6) != "plxref" : c.substr (0, pre.size()) == pre) type = c;
        const auto args = methodCalls (s.substr (p + 1, end - p - 1), sigs); o.resize (t); o += type + "__" + m->first + "(" + (arrow ? object : addressOf (object)) + (trimmed (args).empty() ? "" : "," + args) + ")"; i = end + 1;
    }
    return o;
}
std::string completeCalls (const std::string& text, const Signatures& sigs)
{
    const auto s = methodCalls (text, sigs); if (sigs.empty()) return s; std::string o;
    for (size_t i = 0; i < s.size();)
    {
        if (s[i] == '"' || s[i] == '\'') { const char q = s[i]; size_t e = i + 1; while (e < s.size() && s[e] != q) e += s[e] == '\\' ? 2 : 1; e = std::min (s.size(), e + 1); o += s.substr (i, e - i); i = e; continue; }
        if (! isId (s[i])) { o += s[i++]; continue; }
        size_t e = i; while (e < s.size() && isId (s[e])) ++e; const auto w = s.substr (i, e - i); i = e; o += w; const auto it = sigs.find (w); while (e < s.size() && s[e] == ' ') ++e; if (it == sigs.end() || e >= s.size() || s[e] != '(') continue;
        const auto end = closing (s, e); if (end == std::string::npos) continue; auto args = arguments (s.substr (e + 1, end - e - 1)); auto& g = it->second; if (g.overloads.count (args.size())) o += "__" + std::to_string (args.size());
        for (size_t k = args.size(); k < g.defaults.size() && ! g.defaults[k].empty(); ++k) args.push_back (g.defaults[k]);
        o += "("; for (size_t k = 0; k < args.size(); ++k) o += (k ? "," : "") + (k < g.byRef.size() && g.byRef[k] ? addressOf (completeCalls (args[k], sigs)) : completeCalls (args[k], sigs)); o += ")"; i = end + 1;
    }
    return o;
}
// "T &r = x;" inside a function -> "T *r = &(x);", and r -> (*r) up to the end of the block
std::string localReferences (std::string s)
{
    static const std::regex decl (R"(([;{}]\s*|^\s*)((?:const\s+)?[A-Za-z_]\w*)\s*&\s*([A-Za-z_]\w*)\s*=\s*([^;=][^;]*);)");
    for (int guard = 0; guard < 200 && s.find ('&') != std::string::npos; ++guard)
    {
        std::smatch m; if (! std::regex_search (s, m, decl)) break; const auto at = (size_t) m.position (0), after = at + (size_t) m.length (0); const auto name = m[3].str(), text = m[1].str() + m[2].str() + " *" + name + " = " + addressOf (m[4].str()) + ";";
        size_t end = after; for (int d = 0; end < s.size(); ++end) { if (s[end] == '{') ++d; else if (s[end] == '}' && --d < 0) break; }
        std::string o; for (size_t i = after; i < end;) { if (! isId (s[i])) { o += s[i++]; continue; } size_t e = i; while (e < end && isId (s[e])) ++e; const auto w = s.substr (i, e - i); const bool member = s[i - 1] == '.' || (s[i - 1] == '>' && s[i - 2] == '-'); o += w == name && ! member ? "(*" + w + ")" : w; i = e; }
        s = s.substr (0, at) + text + o + s.substr (end);
    }
    return s;
}
bool isFunction (const std::string&);
void plainParameters (std::string& st, Signatures& sigs)      // rewrites one function definition
{
    if (! isFunction (st)) return; const auto open = st.find ('('); if (open == std::string::npos) return; const auto end = closing (st, open); if (end == std::string::npos) return; const auto list = st.substr (open + 1, end - open - 1); if (list.find ('=') == std::string::npos && list.find ('&') == std::string::npos) return;
    auto nameEnd = open; while (nameEnd && st[nameEnd - 1] == ' ') --nameEnd; auto b = nameEnd; while (b && isId (st[b - 1])) --b; Signature g; std::string params; std::set<std::string> refs;
    for (auto a : arguments (list))
    {
        std::string def; if (const auto q = a.find ('='); q != std::string::npos) { def = trimmed (a.substr (q + 1)); a = a.substr (0, q); }
        const auto amp = a.find ('&'); g.byRef.push_back (amp != std::string::npos); g.defaults.push_back (def); if (amp != std::string::npos) { refs.insert (trimmed (a.substr (amp + 1))); a[amp] = '*'; } params += (params.empty() ? "" : ",") + a;
    }
    std::string body = st.substr (end + 1), o; for (size_t i = 0; i < body.size();) { if (! isId (body[i])) { o += body[i++]; continue; } size_t e = i; while (e < body.size() && isId (body[e])) ++e; const auto w = body.substr (i, e - i); const bool member = i && (body[i - 1] == '.' || (i > 1 && body[i - 1] == '>' && body[i - 2] == '-')); o += refs.count (w) && ! member ? "(*" + w + ")" : w; i = e; }
    sigs[st.substr (b, nameEnd - b)] = g; st = st.substr (0, open + 1) + params + ")" + o;
}

std::vector<std::string> statements (const std::string&);
void declaredNames (const std::string& st, std::set<std::string>& names);
// struct T { int a; int get() { return a; } };  ->  struct T { int a; };  int T__get(T* plx_self) { return plx_self->a; }
void methodsToFunctions (std::vector<std::string>& list, Signatures& sigs)
{
    static const std::regex tag (R"(^\s*struct\s+([A-Za-z_]\w*)\s*\{)"); std::vector<std::string> out;
    for (auto& st : list)
    {
        std::smatch m; const auto head = st.substr (0, 200); const auto open = st.find ('{'); const auto end = open == std::string::npos ? open : closing (st, open);
        if (end == std::string::npos || ! std::regex_search (head, m, tag)) { out.push_back (st); continue; }
        const auto type = m[1].str(); auto parts = statements (st.substr (open + 1, end - open - 1)); if (std::none_of (parts.begin(), parts.end(), isFunction)) { out.push_back (st); continue; }
        std::set<std::string> data, fns; std::string kept; for (auto& p : parts) { if (isFunction (p)) declaredNames (p, fns); else { declaredNames (p, data); kept += p; } }
        out.push_back (st.substr (0, open + 1) + kept + st.substr (end));
        for (auto& f : fns) sigs.methods[f].push_back (type);
        for (auto& p : parts) if (isFunction (p))
        {
            const auto a = p.find ('('), z = closing (p, a); auto e = a; while (e && p[e - 1] == ' ') --e; auto b = e; while (b && isId (p[b - 1])) --b; const auto params = trimmed (p.substr (a + 1, z - a - 1)); std::set<std::string> own; for (auto& q : arguments (params)) { auto t = trimmed (q.substr (0, q.find ('='))); auto k = t.size(); while (k && ! isId (t[k - 1])) --k; auto j = k; while (j && isId (t[j - 1])) --j; own.insert (t.substr (j, k - j)); }
            const auto body = p.substr (z + 1); std::string o; for (size_t i = 0; i < body.size();) { if (! isId (body[i])) { o += body[i++]; continue; } size_t k = i; while (k < body.size() && isId (body[k])) ++k; const auto w = body.substr (i, k - i); const bool member = i && (body[i - 1] == '.' || (i > 1 && body[i - 1] == '>' && body[i - 2] == '-')); size_t n = k; while (n < body.size() && body[n] == ' ') ++n;
                if (! member && ! own.count (w) && data.count (w)) o += "plx_self->" + w; else if (! member && fns.count (w) && n < body.size() && body[n] == '(') { size_t c = n + 1; while (c < body.size() && body[c] == ' ') ++c; o += type + "__" + w + "(plx_self" + (c < body.size() && body[c] == ')' ? "" : ","); k = n + 1; } else o += w; i = k; }
            auto ret = p.substr (0, b); if (const auto s = ret.find ("static "); s != std::string::npos) ret.erase (s, 7); out.push_back (ret + type + "__" + p.substr (b, e - b) + "(" + type + "* plx_self" + (params.empty() || params == "void" ? "" : "," + params) + ")" + o);
        }
    }
    list = std::move (out);
}

// Functions with the same name but a different number of parameters: C needs distinct names.
void separateOverloads (std::vector<std::string>& list, Signatures& sigs)
{
    struct Fn { std::string* st; size_t at, n; }; std::map<std::string, std::vector<Fn>> all;
    for (auto& st : list) if (isFunction (st)) { const auto open = st.find ('('), end = closing (st, open); if (end == std::string::npos) continue; auto e = open; while (e && st[e - 1] == ' ') --e; auto b = e; while (b && isId (st[b - 1])) --b; const auto ps = st.substr (open + 1, end - open - 1); all[st.substr (b, e - b)].push_back ({ &st, e, trimmed (ps) == "void" ? 0 : arguments (ps).size() }); }
    for (auto& [name, fns] : all) { std::set<size_t> n; for (auto& f : fns) n.insert (f.n); if (n.size() < 2 || n.size() != fns.size()) continue; sigs[name].overloads = n; for (auto& f : fns) f.st->insert (f.at, "__" + std::to_string (f.n)); }
}
// In a C++ class a function may use what is declared further down. If that happens, put data first, then prototypes, then functions.
void declareFirst (std::vector<std::string>& list)
{
    std::vector<std::string> chunks; int cond = 0;        // #if ... #endif stays together
    auto directive = [] (const std::string& st, const char* w) { auto i = st.find_first_not_of (" \t\n"); if (i == std::string::npos || st[i] != '#') return false; i = st.find_first_not_of (" \t", i + 1); return i != std::string::npos && st.compare (i, std::strlen (w), w) == 0; };
    for (auto& st : list) { const bool open = directive (st, "if"); if (cond) chunks.back() += st + "\n"; else chunks.push_back (st); if (open) ++cond; else if (cond && directive (st, "endif")) --cond; }
    if (cond) return;
    std::map<std::string, size_t> where; for (size_t i = 0; i < chunks.size(); ++i) { std::set<std::string> n; declaredNames (chunks[i], n); for (auto& x : n) where.emplace (x, i); }
    bool needed = false; for (size_t i = 0; i < chunks.size() && ! needed; ++i) if (isFunction (chunks[i])) { auto& c = chunks[i]; for (size_t k = c.find ('{'); k < c.size() && ! needed;) { if (! isId (c[k])) { ++k; continue; } size_t e = k; while (e < c.size() && isId (c[e])) ++e; if (auto w = where.find (c.substr (k, e - k)); w != where.end() && w->second > i) needed = true; k = e; } }
    if (! needed) return;
    std::vector<std::string> data, protos, code; std::set<std::string> fnNames; for (auto& c : chunks) { const bool block = directive (c, "if"); if (isFunction (c)) { protos.push_back (c.substr (0, c.find ('{')) + ";\n"); declaredNames (c, fnNames); code.push_back (c); } else if (block && c.find ("){") != std::string::npos) code.push_back (c); else if (block && c.find (") {") != std::string::npos) code.push_back (c); else data.push_back (c); }
    list.clear(); bool placed = false; for (auto& d : data) { if (! placed && d.find ('=') != std::string::npos) for (size_t k = d.find ('='); k < d.size() && ! placed;) { if (! isId (d[k])) { ++k; continue; } size_t e = k; while (e < d.size() && isId (d[e])) ++e; if (fnNames.count (d.substr (k, e - k))) { list.insert (list.end(), protos.begin(), protos.end()); placed = true; } k = e; } list.push_back (d); }
    if (! placed) list.insert (list.end(), protos.begin(), protos.end()); list.insert (list.end(), code.begin(), code.end());
}

std::string toC (std::string s)
{
    static const std::regex thisPtr (R"(\bthis\s*->\s*)"), accessLabel (R"(\b(public|private|protected)\s*:)"),
                            funcCast (R"((^|[^\w.>])(u?int(?:8|16|32|64)_t|int|float|double)\s*\((?!\s*\*|\s*\)))");
    s = std::regex_replace (s, thisPtr, "");
    static const std::regex armSpace (R"(\barm\s*::\s*(?=[A-Za-z_]))"); s = std::regex_replace (s, armSpace, "plx_arm_");      // arm::float_to_q and friends, see Prelude.h
    // every voice has its own compiled unit, so per-voice storage is always element 0
    s = std::regex_replace (s, std::regex (R"(\[\s*parent\s*->\s*polyIndex\s*\])"), "[0]");
    s = std::regex_replace (s, std::regex (R"(\bparent\s*->\s*polyIndex\b)"), "plx_polyIndex");
    s = std::regex_replace (s, accessLabel, "");
    static const std::regex caseLabel (R"(\b(case\s+-?\w+|default)\s*:(?!:))"), boolCast (R"((^|[^\w.>])bool\s*\((?!\s*\*|\s*\)))"); s = std::regex_replace (s, caseLabel, "$1:;"); s = std::regex_replace (s, boolCast, "$1(bool)(");
    // addresses are 64 bit here: drop the DMA alias trick, and call "member functions" directly from thread entry points
    static const std::regex dmaAlias (R"(0x20000000\s*\|\s*\(\s*int\s*\)\s*(?=&))"), argSelf (R"(\(\s*\(\s*(?:attr_parent|attr_name|\w*instance\w*|root[\w:]*)\s*\*\s*\)\s*\w+\s*\)\s*->\s*)"), voidThis (R"((?:\(\s*void\s*\*\s*\)\s*)?\bthis\b)");
    static const std::regex workArea (R"(\b(?:THD_)?WORKING_AREA\s*\(\s*(\w+)\s*,[^;]*\)\s*;)"); s = std::regex_replace (s, workArea, "char $1[8];");      // threads get their stack from the host
    static const std::regex pexch (R"(\bparent\s*->\s*PExch\s*\[)"); s = std::regex_replace (s, pexch, "PlxEx[");
    s = std::regex_replace (s, dmaAlias, ""); s = std::regex_replace (s, argSelf, ""); s = std::regex_replace (s, voidThis, "(void*)0");
    return s;
}

// There is no modulation table here. Keyboard modules that also feed it keep working through their outlets.
std::string withoutModulation (std::string s)
{
    static const std::string call = "PExModulationSourceChange";
    for (size_t at = 0; (at = s.find (call, at)) != std::string::npos;) { const auto open = s.find_first_not_of (" \t\n", at + call.size()), end = open == std::string::npos || s[open] != '(' ? std::string::npos : closing (s, open); if (end == std::string::npos) { at += call.size(); continue; } s.erase (at, end + 1 - at); }
    return s;
}

// Class-body declarations -> file-scope C declarations.
std::vector<std::string> convertDeclarations (const std::string& text, Signatures* found = nullptr, const Signatures& known = {})
{
    static const std::regex constInt (R"(^\s*(?:(?:static|const)\s+)*(?:static\s+const|const\s+static|const)\s+(?:unsigned\s+)?(?:u?int(?:8|16|32)_t|int|uint|unsigned|char|short|bool)\s+([^\[\*&\(]*?=[^{]*);\s*$)");
    static const std::regex tag (R"(^\s*(struct|enum|union)\s+([A-Za-z_]\w*)\s*\{)");
    std::vector<std::string> out; auto list = statements (toC (text.find ("__attribute__") == std::string::npos ? text : withoutAttributeMacros (text)));
    auto sigs = known; methodsToFunctions (list, sigs); for (auto& st : list) plainParameters (st, sigs); separateOverloads (list, sigs); if (found) *found = sigs; for (auto& st : list) if (isFunction (st)) { const auto b = st.find ('{'); st = st.substr (0, b) + completeCalls (localReferences (st.substr (b)), sigs); }
    declareFirst (list);
    for (auto st : list)
    {
        std::smatch m;
        if (st.size() < 4000 && std::regex_match (st, m, constInt)) { out.push_back ("enum { " + m[1].str() + " };\n"); continue; }
        const auto head = st.substr (0, 300); if (std::regex_search (head, m, tag))
            out.push_back (m[1] == "enum" ? "typedef int " + m[2].str() + ";\n" : "typedef " + m[1].str() + " " + m[2].str() + " " + m[2].str() + ";\n");
        if (startsWithWord (st, "static")) st.erase (st.find ("static"), 6);
        if (startsWithWord (st, "inline")) st.erase (st.find ("inline"), 6);
        out.push_back (st + "\n");
    }
    return out;
}

void replaceAll (std::string& s, const std::string& a, const std::string& b)
{
    if (a.empty()) return;
    for (size_t p = 0; (p = s.find (a, p)) != std::string::npos; p += b.size()) s.replace (p, a.size(), b);
}

// Names a declaration introduces at file scope.
void declaredNames (const std::string& st, std::set<std::string>& names)
{
    int depth = 0; const bool isEnum = startsWithWord (st, "enum"), isTypedef = startsWithWord (st, "typedef"); bool afterAssign = false;
    if (st[st.find_first_not_of (" \t\n")] == '#') return;
    static const std::regex pointer (R"(^[^{=;]*?\(\s*\*\s*(?:volatile\s+)?([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)?\)\s*\()"); std::smatch fp; if (const auto head = st.substr (0, 300); ! isFunction (st) && std::regex_search (head, fp, pointer)) { names.insert (fp[1].str()); return; }     // void (*name)(int)
    for (size_t i = 0; i < st.size(); ++i)
    {
        const char c = st[i];
        if (c == '{') { if (isFunction (st)) return; ++depth; }
        else if (c == '(' || c == '[') ++depth;
        else if (c == '}' || c == ')' || c == ']') --depth;
        else if (c == '=') afterAssign = true;
        else if (c == ',' || c == ';') afterAssign = false;
        else if (isId (c) && ! std::isdigit ((unsigned char) c))
        {
            size_t e = i; while (e < st.size() && isId (st[e])) ++e;
            size_t n = st.find_first_not_of (" \t\n", e); const char nx = n == std::string::npos ? ';' : st[n];
            const bool level = isEnum ? depth <= 1 : depth == 0;
            if (level && ! afterAssign && (nx == '=' || nx == ',' || nx == ';' || nx == '[' || nx == '(' || (isEnum && nx == '}') || (isTypedef && nx == '{')))
                names.insert (st.substr (i, e - i));
            i = e - 1;
        }
        else if (std::isdigit ((unsigned char) c)) { while (i + 1 < st.size() && isId (st[i + 1])) ++i; }
    }
}

std::string renameIds (const std::string& s, const std::set<std::string>& names, const std::string& prefix)
{
    std::string o;
    for (size_t i = 0; i < s.size();)
        if (isId (s[i])) { size_t e = i; while (e < s.size() && isId (s[e])) ++e; auto w = s.substr (i, e - i); o += names.count (w) ? prefix + w : w; i = e; }
        else o += s[i++];
    return o;
}

using Attribs = std::map<String, String>;
// True if the placeholder is only used inside string literals, e.g. strcpy(c, "attr_fn")
bool onlyInStrings (const std::string& code, const std::string& key)
{
    bool in = false; for (size_t i = 0; i < code.size(); ++i) { if (in && code[i] == '\\') { ++i; continue; } if (code[i] == '"') in = ! in; else if (code[i] == '\n') in = false; else if (! in && code.compare (i, key.size(), key) == 0) return false; } return true;
}
String safeValue (const AttribDef& a, const String& v, const std::string& code, const std::string& key)
{
    if (a.kind == "text") return v; if (a.kind == "objref") return {}; if (a.kind == "host") return v.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-").substring (0, 253);
    if (a.kind == "spinner") { auto num = [] (const String& t) { const auto d = t.startsWithChar ('-') ? t.substring (1) : t; return d.isNotEmpty() && d.length() < 11 && d.containsOnly ("0123456789"); }; return num (v.trim()) ? v.trim() : num (a.defaultValue.trim()) ? a.defaultValue.trim() : String ("0"); }
    const bool quoted = onlyInStrings (code, key); String o; for (auto p = v.substring (0, 256).getCharPointer(); ! p.isEmpty();) { const auto c = p.getAndAdvance(); const bool plain = c >= 128 || juce::CharacterFunctions::isLetterOrDigit (c) || c == '_' || c == '-' || c == '.' || c == '/' || c == ' ' || c == '+'; o << (c == '\\' ? String ("/") : plain || (quoted && c > 32 && c < 127 && c != '"' && c != '?') ? String::charToString (c) : String ("_")); }
    return o;      // file names
}
std::string substitute (String text, const ModuleDef& d, const Attribs& values, const Attribs& builtins, const std::map<String, std::string>& refNames)
{
    auto s = stripComments (text.toStdString());
    std::vector<std::pair<std::string, std::string>> subs;
    for (auto& a : d.attribs)
    {
        auto it = values.find (a.name); String v = it != values.end() ? it->second : a.defaultValue;
        if (a.kind == "combo") { int i = a.menu.indexOf (v); if (i < 0) i = a.menu.indexOf (v.trim(), true); v = a.cvalues[juce::jmax (0, i)]; }
        const auto key = ("attr_" + charEscape (a.name)).toStdString(); if (a.kind != "combo") v = safeValue (a, v, s, key);
        std::string c = v.toStdString();
        if (auto r = refNames.find (a.name); r != refNames.end()) c = r->second;
        else if (a.kind == "text") c = stripComments (c);
        subs.push_back ({ key, c });
    }
    for (auto& [k, v] : builtins) if (std::none_of (subs.begin(), subs.end(), [&] (auto& p) { return p.first == k.toStdString(); })) subs.push_back ({ k.toStdString(), v.toStdString() });
    std::stable_sort (subs.begin(), subs.end(), [] (auto& a, auto& b) { return a.first.size() > b.first.size(); });
    for (int pass = 0; pass < 2; ++pass) for (auto& [k, v] : subs) replaceAll (s, k, v);   // attribute text may itself use attributes
    return s;
}
} // namespace

// std::regex gives up on very long text by throwing; the module then gets an error like any other.
CodeGen::Result CodeGen::generate (const ModuleDef& d, const Attribs& values, const std::map<String, Ref>& refs, const Attribs& builtins, unsigned seed, bool trusted)
{
    try { return generateUnsafe (d, values, refs, builtins, seed, trusted); }
    catch (const std::exception& e) { Result r; r.error = std::string ("could not translate this module: ") + e.what(); return r; }
}
std::string CodeGen::withoutComments (const std::string& s) { return stripComments (s); }
juce::File CodeGen::libraryRoot;
void CodeGen::makePortable (ModuleDef& d)
{
    if (libraryRoot == juce::File() || ! d.file.isAChildOf (libraryRoot)) return;
    for (auto& i : d.includes) if (const auto p = i.unquoted().trim(); isPlainRelativePath (p)) if (const auto f = d.file.getParentDirectory().getChildFile (p); f.isAChildOf (libraryRoot) && f.existsAsFile()) i = "lib:" + Folders::below (libraryRoot, f);
}
CodeGen::Includes CodeGen::includesOf (const ModuleDef& d, bool trusted)
{
    // Headers next to the module are pulled in as text; headers of the board's OS are replaced by kPreludeOS.
    Includes out; auto& inc = out.text; auto& needsOS = out.needsOS; auto& missing = out.missing; std::set<juce::String> seen;
    auto isSystem = [] (const juce::String& i) { const auto n = i.fromLastOccurrenceOf ("/", false, false); return n == "ff.h" || n == "ch.h" || n == "hal.h" || n == "sdcard.h" || n == "axoloti.h" || n == "patch.h" || n == "axoloti_defines.h" || n == "axoloti_math.h" || n == "exceptions.h" || n == "string.h" || n == "stdint.h" || n == "math.h" || n == "stdlib.h" || n == "stdio.h" || n == "arm_math.h"; };
    std::function<void (juce::File, juce::String, int)> pull = [&] (juce::File from, juce::String i, int depth)
    {
        i = i.unquoted().trim(); const auto fw = i; const bool fromLibrary = libraryRoot != juce::File() && ((depth == 0 && i.startsWith ("lib:")) || (depth > 0 && from.isAChildOf (libraryRoot))); const auto root = fromLibrary ? libraryRoot : d.root; const auto rel = fromLibrary && depth == 0 ? i.substring (4) : i;
        const bool allowed = trusted ? ! i.startsWith ("lib:") || fromLibrary : isPlainRelativePath (rel) && root != juce::File() && (fromLibrary || from != juce::File()); const auto f = ! allowed ? juce::File() : fromLibrary && depth == 0 ? root.getChildFile (rel) : from.getParentDirectory().getChildFile (rel);
        if (isSystem (fw) && ! (fw.startsWith (".") && f.existsAsFile())) { needsOS |= fw.endsWith ("ff.h") || fw.endsWith ("ch.h") || fw.endsWith ("sdcard.h"); return; }
        if (! allowed || ((! trusted || fromLibrary) && ! f.isAChildOf (root)) || ! f.existsAsFile() || depth > 8 || f.getSize() > (8 << 20) || ! f.hasFileExtension ("h;c;inc;hpp;cpp;cc;axh;txt")) { if (missing.isEmpty()) missing = i; return; }
        if (! seen.insert (f.getFullPathName()).second) return;
        out.names.add (i); if (trusted && ! Library::isOriginal (f)) out.altered = true;
        for (auto& line : juce::StringArray::fromLines (stripComments (f.loadFileAsString().toStdString())))
        {
            auto t = line.trimStart(); if (t.startsWithChar ('#') && (t = t.substring (1).trimStart()).startsWith ("include")) pull (f, t.substring (7).trim().removeCharacters ("<>\""), depth + 1);
            else inc += line.toStdString() + "\n";
        }
    };
    for (auto& i : d.includes) pull (d.file, i, 0);
    return out;
}
CodeGen::Result CodeGen::generateUnsafe (const ModuleDef& d, const Attribs& values, const std::map<String, Ref>& refs, const Attribs& builtins, unsigned seed, bool trusted)
{
    Result r;
    std::map<String, std::string> refNames;
    std::string refDecls; Signatures calls;
    int n = 0;
    for (auto& [attr, ref] : refs)
    {
        const auto prefix = "plxref" + std::to_string (n++) + "_";
        refNames[attr] = prefix;
        if (ref.def == nullptr) { r.error = ("reference '" + attr + "' does not point to an object").toStdString(); return r; }
        Signatures own0; auto decl = convertDeclarations (substitute (ref.def->declaration, *ref.def, ref.attribs, builtins, {}), &own0); for (auto& [fn, g] : own0) calls[prefix + fn] = g; for (auto& [f, types] : own0.methods) for (auto& t : types) calls.methods[f].push_back (prefix + t);
        std::set<std::string> names; for (auto& st : decl) declaredNames (st, names);
        for (auto st : decl)
        {
            if (startsWithWord (st, "enum") || startsWithWord (st, "typedef") || startsWithWord (st, "struct") || startsWithWord (st, "union")) { refDecls += renameIds (st, names, prefix); 
                if (! startsWithWord (st, "struct") && ! startsWithWord (st, "union")) continue; else continue; }
            if (st[st.find_first_not_of (" \t\n")] == '#') { refDecls += st; continue; }
            std::set<std::string> own; declaredNames (st, own);
            for (auto& o : own) r.externs[prefix + o] = { attr, o };
            if (isFunction (st)) { st = st.substr (0, st.find ('{')) + ";\n"; auto h = st.substr (0, st.find ('(')); auto e = h.find_last_not_of (" \t\n"); auto b = e; while (b > 0 && isId (h[b - 1])) --b; auto fn = h.substr (b, e - b + 1); names.insert (fn); r.externs[prefix + fn] = { attr, fn }; }
            else if (auto eq = st.find ('='); eq != std::string::npos)
            {
                if (st.find (',') < eq || st.find (',', st.rfind ('}') == std::string::npos ? eq : st.rfind ('}')) != std::string::npos) {} // multiple declarators: initialisers dropped below
                std::string o; int dep = 0; bool skip = false;
                for (char c : st) { if (c == '{' || c == '(' || c == '[') ++dep; if (c == '}' || c == ')' || c == ']') --dep; if (dep == 0 && c == '=') skip = true; if (dep == 0 && (c == ',' || c == ';')) skip = false; if (! skip) o += c; }
                st = o;
            }
            refDecls += "extern " + renameIds (st, names, prefix);
        }
    }
    auto sub = [&] (const String& t) { auto s = toC (substitute (t, d, values, builtins, refNames)); for (auto& [a, p] : refNames) { replaceAll (s, p + ".", p); replaceAll (s, "(" + p + ")->", p); } return d.outlets.empty() ? s : withoutModulation (s); }; auto body = [&] (const String& t) { return completeCalls (localReferences (sub (t)), calls); };

    auto included = includesOf (d, trusted || d.verified); auto& inc = included.text; bool needsOS = included.needsOS; const auto missing = included.missing;
    if (missing.isNotEmpty()) { r.error = ("needs native library '" + missing + "'").toStdString(); return r; }
    const auto allCode = (d.declaration + d.init + d.krate + d.srate + d.dispose).toStdString() + inc;
    for (auto* w : { "f_open", "f_opendir", "f_stat", "FRESULT", "chThd", "chEvt", "chSys", "WORKING_AREA", "msg_t", "systime_t", "chVT", "fs_ready", "sdcard_", "FATFS", "chTime" }) needsOS |= allCode.find (w) != std::string::npos;
    for (auto* w : { "FRESULT", "FILINFO", "FIL ", "DIR ", "msg_t", "Thread ", "Thread*", "systime_t", "FATFS" }) needsOS |= refDecls.find (w) != std::string::npos;      // types of referenced modules
    if (needsOS && allCode.find ("fbuff") != std::string::npos && allCode.find ("_t fbuff[") == std::string::npos && allCode.find ("char fbuff[") == std::string::npos) inc = "static uint32_t fbuff[256];\n" + inc;

    std::string s = "#define PLX_SEED " + std::to_string (seed | 1u) + "u\n";
    s += kPrelude; if (needsOS) s += kPreludeOS;
    static const char* const boardWords[] = { "GPIO", "palSet", "palRead", "palWrite", "palClear", "palToggle", "PWM", "I2C", "i2c", "SPI", "spi", "DAC", "RCC", "LED1_", "LED2_", "SW1_", "SW2_", "SD1", "SD2", "SD3", "SerialConfig", "attr_pad" };
    if (std::any_of (std::begin (boardWords), std::end (boardWords), [&] (auto* w) { return allCode.find (w) != std::string::npos; })) s += kPreludeBoard;
    const bool ownKnobs = allCode.find ("PExch") != std::string::npos || (d.midi.contains ("PExch"));
    if (ownKnobs)
    {
        s += "#define PLX_NPARAMS " + std::to_string (d.params.size()) + "\nstatic const uint8_t PlxCurves[]={"; for (auto& q : d.params) s += std::to_string (paramCurveIndex (q)) + ","; s += "0};\n"; s += kPreludeParams;
        for (size_t i = 0; i < d.params.size(); ++i) s += "#define PARAM_INDEX_attr_legal_name_" + charEscape (d.params[i].name).toStdString() + " " + std::to_string (i) + "\n#define PARAM_INDEX_" + charEscape (d.params[i].name).toStdString() + " " + std::to_string (i) + "\n";
    }
    // a module may call its own variable or function "sin"; that hides the maths function from it, as on the board
    for (auto* fn : { "sin", "cos", "tan", "exp", "log", "pow", "round", "floor", "ceil", "sqrt" })
        for (size_t at = 0; (at = allCode.find (fn, at)) != std::string::npos; ++at)
        {
            const auto n = std::strlen (fn); if ((at && isId (allCode[at - 1])) || (at + n < allCode.size() && isId (allCode[at + n]))) continue;
            size_t b = at; while (b && allCode[b - 1] == ' ') --b; size_t e = at + n; while (e < allCode.size() && allCode[e] == ' ') ++e; if (b == at || e >= allCode.size() || (allCode[e] != ';' && allCode[e] != ',' && allCode[e] != '=' && allCode[e] != '[' && allCode[e] != '(')) continue;
            size_t w = b; while (w && isId (allCode[w - 1])) --w; const auto type = allCode.substr (w, b - w);
            if (type == "int32_t" || type == "int" || type == "float" || type == "int16_t" || type == "uint32_t" || type == "uint16_t" || type == "double" || type == "int64_t") { s += "#define " + std::string (fn) + " plx_own_" + fn + "\n"; break; }
        }
    s += refDecls; s += inc;
    s += "#line 1 \"declaration\"\n";
    for (auto& st : convertDeclarations (sub (d.declaration), &calls, Signatures (calls))) s += st;

    std::string disp, ports, undefs; int p = 0;
    for (size_t i = 0; i < d.displays.size(); ++i)
    {
        auto nm = "disp_" + charEscape (d.displays[i].name).toStdString(); auto& t = d.displays[i].type;
        if (d.displays[i].length == 0) continue;
        const char* ct = t.startsWith ("uint8") || t.startsWith ("frac4ubyte") ? "uint8_t" : t.startsWith ("int8array") || t.startsWith ("frac4byte") ? "int8_t" : nullptr;
        disp += "#define " + nm + (ct ? " ((" + std::string (ct) + "*)plxD[" : std::string (" (*(int32_t*)plxD[")) + std::to_string (i) + "])\n";
    }
    for (auto& i : d.inlets)
    {
        auto nm = "inlet_" + charEscape (i.name).toStdString(); auto at = "plxP[" + std::to_string (p++) + "]";
        ports += i.type == PortType::Buffer ? "const int32_t* const " + nm + "=(const int32_t*)" + at + ";\n"
               : i.type == PortType::String ? "char* const " + nm + "=*(char**)" + at + ";\n"
               : "const int32_t " + nm + "=*(int32_t*)" + at + ";\n";
    }
    std::string outs;
    for (auto& o : d.outlets)
    {
        auto nm = "outlet_" + charEscape (o.name).toStdString(); auto at = "plxP[" + std::to_string (p++) + "]";
        outs += "#define " + nm + (o.type == PortType::Buffer ? " ((int32_t*)" : o.type == PortType::String ? " (*(char**)" : o.type == PortType::Bool ? " (*(bool*)" : " (*(int32_t*)") + at + ")\n";
    }
    for (size_t i = 0; i < d.params.size(); ++i) ports += "int32_t param_" + charEscape (d.params[i].name).toStdString() + "=plxV[" + std::to_string (i) + "];\n";

    auto section = [] (const char* n, const std::string& c) { return "\n#line 1 \"" + std::string (n) + "\"\n" + c + "\n"; };
    s += disp;
    s += "void plx_init(void** plxD){" + section ("init", body (d.init)) + "}\n";
    s += "void plx_dispose(void){" + section ("dispose", body (d.dispose)) + "}\n";
    if (d.midi.isNotEmpty()) s += "void plx_midi(int dev,int port,uint8_t status,uint8_t data1,uint8_t data2){" + std::string (ownKnobs ? "PlxSync();\n" : "") + section ("midi", body (d.midi)) + "}\n";
    s += outs + "void plx_dsp(void** plxP,const int32_t* plxV,void** plxD){\n" + (ownKnobs ? "PlxSync();\n" : "") + ports + section ("krate", body (d.krate));
    if (d.srate.trim().isNotEmpty())
    {
        auto c = body (d.srate); std::set<std::string> bufs;
        for (auto& i : d.inlets)  if (i.type == PortType::Buffer) bufs.insert ("inlet_" + charEscape (i.name).toStdString());
        for (auto& o : d.outlets) if (o.type == PortType::Buffer) bufs.insert ("outlet_" + charEscape (o.name).toStdString());
        std::string ix;
        for (size_t i = 0; i < c.size();)
            if (isId (c[i])) { size_t e = i; while (e < c.size() && isId (c[e])) ++e; auto w = c.substr (i, e - i); ix += w; if (bufs.count (w)) ix += "[buffer_index]"; i = e; }
            else ix += c[i++];
        s += "uint32_t buffer_index; for(buffer_index=0;buffer_index<BUFSIZE;buffer_index++){" + section ("srate", ix) + "}\n";
    }
    s += "}\n";
    r.source = std::move (s);
    return r;
}
