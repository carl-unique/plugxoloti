#include "Cxx.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <regex>

namespace
{
bool idChar (char c) { return std::isalnum ((unsigned char) c) || c == '_'; }
std::string trim (const std::string& s) { const auto a = s.find_first_not_of (" \t\n"); return a == std::string::npos ? std::string() : s.substr (a, s.find_last_not_of (" \t\n") - a + 1); }
}

bool Cxx::neededFor (const std::string& s)
{
    static const std::regex signs (R"(\bclass\s+[A-Za-z_]\w*\s*[:{\n]|\bnamespace\b|\bstruct\s+\w+\s*:\s*(public\s+)?[A-Za-z_]|\b(static|reinterpret|const)_cast\s*<|\bstruct\s*\w*\s*\{\s*\w+\s+\w+\s*=)");
    return std::regex_search (s, signs);
}

Cxx::Toks Cxx::scan (const std::string& s)
{
    Toks r; bool lineStart = true;
    for (size_t i = 0; i < s.size();)
    {
        const char c = s[i]; size_t e = i;
        if (std::isspace ((unsigned char) c)) { while (e < s.size() && std::isspace ((unsigned char) s[e])) { if (s[e] == '\n') lineStart = true; ++e; } r.push_back ({ Tok::Space, s.substr (i, e - i) }); i = e; continue; }
        if (c == '#' && lineStart) { while (e < s.size() && ! (s[e] == '\n' && s[e - 1] != '\\')) ++e; r.push_back ({ Tok::Directive, s.substr (i, e - i) + "\n" }); i = e; continue; }
        lineStart = false;
        if (c == '"' || c == '\'') { ++e; while (e < s.size() && s[e] != c) e += s[e] == '\\' ? 2 : 1; e = std::min (s.size(), e + 1); r.push_back ({ Tok::Str, s.substr (i, e - i) }); }
        else if (std::isdigit ((unsigned char) c) || (c == '.' && i + 1 < s.size() && std::isdigit ((unsigned char) s[i + 1]))) { while (e < s.size() && (idChar (s[e]) || s[e] == '.' || ((s[e] == '-' || s[e] == '+') && (s[e - 1] == 'e' || s[e - 1] == 'E') && s.compare (i, 2, "0x") != 0))) ++e; r.push_back ({ Tok::Num, s.substr (i, e - i) }); }
        else if (idChar (c)) { while (e < s.size() && idChar (s[e])) ++e; r.push_back ({ Tok::Id, s.substr (i, e - i) }); }
        else
        {
            e = i + 1; for (auto* o : { "<<=", ">>=", "...", "::", "->", "&&", "||", "<<", ">>", "==", "!=", "<=", ">=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "++", "--" }) if (s.compare (i, std::strlen (o), o) == 0) { e = i + std::strlen (o); break; }
            r.push_back ({ Tok::Op, s.substr (i, e - i) });
        }
        i = e;
    }
    return r;
}
std::string Cxx::text (const Toks& t, size_t from, size_t to) { std::string r; for (size_t i = from; i < std::min (to, t.size()); ++i) r += (t[i].kind == Tok::Directive ? "\n" : "") + t[i].s; return r; }
size_t Cxx::next (const Toks& t, size_t i) { while (i < t.size() && (t[i].kind == Tok::Space || t[i].kind == Tok::Directive)) ++i; return i; }
size_t Cxx::match (const Toks& t, size_t i)
{
    int d = 0; for (; i < t.size(); ++i) if (t[i].kind == Tok::Op) { const auto& s = t[i].s; if (s == "(" || s == "[" || s == "{") ++d; else if ((s == ")" || s == "]" || s == "}") && --d == 0) return i; }
    return t.size();
}

// Namespaces, casts and words that mean nothing in C
Cxx::Toks Cxx::clean (Toks in)
{
    for (size_t i = 0; i < in.size(); ++i) if (in[i].s == "namespace") if (const auto n = next (in, i + 1); n < in.size() && in[n].kind == Tok::Id) spaces.insert (in[n].s);
    Toks r; std::vector<size_t> drop;
    for (size_t i = 0; i < in.size(); ++i)
    {
        if (! drop.empty() && std::find (drop.begin(), drop.end(), i) != drop.end()) continue;
        const auto& t = in[i]; const auto n = next (in, i + 1); const auto following = n < in.size() ? in[n].s : std::string();
        if (t.kind == Tok::Id)
        {
            if (t.s == "using") { while (i < in.size() && in[i].s != ";") ++i; continue; }
            if (t.s == "namespace") { size_t b = i; while (b < in.size() && in[b].s != "{") ++b; drop.push_back (match (in, b)); i = b; continue; }
            if (spaces.count (t.s) && following == "::") { const auto m = next (in, n + 1); if (t.s == "std" && m < in.size() && (in[m].s == "min" || in[m].s == "max" || in[m].s == "fill" || in[m].s == "copy" || in[m].s == "swap" || in[m].s == "abs")) { in[m].s = "plx_" + in[m].s; if (const auto a = next (in, m + 1); a < in.size() && in[a].s == "<") { auto z = a; while (z < in.size() && in[z].s != ">" && in[z].s != ";") ++z; if (z < in.size() && in[z].s == ">") for (auto k = a; k <= z; ++k) in[k] = { Tok::Space, " " }; } }      // std::min<float>
                i = n; continue; }
            if (t.s == "int32buffer" && following == "&") { r.push_back (t); r.push_back ({ Tok::Space, " " }); i = n; continue; }      // an array is passed by its address anyway
            if (t.s == "__attribute__" && following == "(") { i = match (in, n); continue; }
            if (t.s == "virtual" || t.s == "explicit" || t.s == "override" || t.s == "mutable" || t.s == "typename" || t.s == "noexcept" || t.s == "final") continue;
            if (t.s == "constexpr") { r.push_back ({ Tok::Id, "const" }); continue; }
            if (t.s == "nullptr") { r.push_back ({ Tok::Num, "0" }); continue; }
            if (t.s.size() > 5 && t.s.compare (t.s.size() - 5, 5, "_cast") == 0 && following == "<")
            {
                int d = 0; size_t e = n; for (; e < in.size(); ++e) { if (in[e].s == "<") ++d; else if (in[e].s == ">" && --d == 0) break; }
                r.push_back ({ Tok::Op, "(" }); for (size_t k = n + 1; k < e; ++k) r.push_back (in[k]); r.push_back ({ Tok::Op, ")" }); i = e; continue;
            }
            if (t.s == "const") { size_t p = r.size(); while (p && r[p - 1].kind == Tok::Space) --p; if (p && r[p - 1].s == ")" && (following == "{" || following == ";" || following == "override")) continue; }
        }
        if (t.s == "::") { size_t p = r.size(); while (p && r[p - 1].kind == Tok::Space) --p; if (p == 0 || r[p - 1].kind != Tok::Id) continue; }      // ::name
        r.push_back (t);
    }
    return r;
}

void Cxx::addField (Class& c, const Toks& st)
{
    // type words, then declarators separated by commas
    size_t i = next (st, 0); std::string type; std::vector<size_t> ids; int d = 0; size_t firstEnd = st.size();
    for (size_t k = i; k < st.size(); ++k) { const auto& s = st[k].s; if (s == "(" || s == "[" || s == "{") { if (d++ == 0) { firstEnd = k; break; } } else if (s == ")" || s == "]" || s == "}") --d; else if (d == 0 && (s == "," || s == ";" || s == "=" || s == ":")) { firstEnd = k; break; } if (st[k].kind == Tok::Id) ids.push_back (k); }
    if (ids.empty()) { c.fieldText += text (st) + "\n"; return; }
    const auto nameAt = ids.back(); size_t typeEnd = ids.size() > 1 ? ids[ids.size() - 2] + 1 : nameAt; for (size_t k = i; k < typeEnd; ++k) if (st[k].kind == Tok::Id && st[k].s != "const" && st[k].s != "struct" && st[k].s != "volatile" && st[k].s != "unsigned") type = st[k].s;
    if (firstEnd < st.size() && st[firstEnd].s == "(") { Field f; f.pointer = true; for (size_t k = firstEnd; k < st.size(); ++k) if (st[k].kind == Tok::Id) { f.name = st[k].s; break; } c.fields.push_back (f); c.fieldText += text (st) + "\n"; return; }     // pointer to a function
    c.fieldText += text (st, i, typeEnd); size_t k = typeEnd; bool first = true;
    while (k < st.size() && st[k].s != ";")
    {
        Field f; f.type = type; std::string decl; size_t e = k; int depth = 0; for (; e < st.size(); ++e) { const auto& s = st[e].s; if (depth == 0 && (s == "," || s == ";")) break; if (s == "(" || s == "[" || s == "{") ++depth; if (s == ")" || s == "]" || s == "}") --depth; }
        size_t q = k; for (; q < e; ++q) { const auto& s = st[q].s; if (s == "=" || s == "{") break; if (s == "*") f.pointer = true; if (st[q].kind == Tok::Id && f.name.empty() && s != "const") f.name = s; if (s == "[") { const auto z = match (st, q); f.array += text (st, q, z + 1); decl += text (st, q, z + 1); q = z; continue; } decl += s; }
        if (q < e) { size_t from = st[q].s == "=" ? q + 1 : q; f.init.assign (st.begin() + (long) from, st.begin() + (long) e); }
        c.fieldText += (first ? " " : ",") + decl; first = false; if (! f.name.empty()) c.fields.push_back (f); k = e; if (k < st.size() && st[k].s == ",") ++k;
    }
    c.fieldText += ";\n";
}

void Cxx::parseClass (const std::string& name, const std::string& base, const Toks& given, Class& c)
{
    auto b = given; for (size_t i = 0; i < b.size(); ++i) if (b[i].s == "struct" || b[i].s == "class") if (const auto n = next (b, i + 1); n < b.size() && b[n].kind == Tok::Id && classes.count (b[n].s)) if (const auto o = next (b, n + 1); o < b.size() && (b[o].s == "{" || b[o].s == ":")) { const auto old = b[n].s; for (auto& t : b) if (t.kind == Tok::Id && t.s == old) t.s = name + "__" + old; }      // two classes may each have an inner "State"
    c.name = name; c.base = base; c.all = b; for (auto& k : b) if (k.kind == Tok::Directive && k.s.find ("define") != std::string::npos) c.before += "\n" + k.s;
    for (size_t i = next (b, 0); i < b.size(); i = next (b, i))
    {
        const auto n = next (b, i + 1);
        if ((b[i].s == "public" || b[i].s == "private" || b[i].s == "protected") && n < b.size() && b[n].s == ":") { i = n + 1; continue; }
        if (b[i].s == ";") { ++i; continue; }
        size_t e = i, paren = 0, brace = 0, assign = 0; int d = 0;     // one member: up to ";" or the end of a function body
        for (; e < b.size(); ++e)
        {
            const auto& s = b[e].s; if (b[e].kind != Tok::Op) continue;
            if (d == 0 && s == ";") break; if (d == 0 && s == "=" && ! paren) assign = e;
            if (s == "(" && d == 0 && ! paren && ! assign && ! brace) paren = e;
            if (s == "{" && d == 0) { brace = e; e = match (b, e); if (paren) break; continue; }
            if (s == "(" || s == "[") ++d; if (s == ")" || s == "]") --d;
        }
        Toks st (b.begin() + (long) i, b.begin() + (long) std::min (e + 1, b.size())); const auto first = b[i].s; const auto rest = i; i = std::min (e + 1, b.size());
        if (first == "friend" || first == "template") { if (first == "template") c.before += text (st) + "\n"; continue; }
        if (first == "enum" || first == "typedef") { c.before += text (st) + "\n"; continue; }
        if ((first == "struct" || first == "class") && brace && ! paren)
        {
            const auto nm = next (b, rest + 1); const auto tag = b[nm].kind == Tok::Id ? b[nm].s : name + "__part"; Class inner; std::string innerBase; for (size_t k = nm; k < brace; ++k) if (b[k].s == ":") for (size_t m = k; m < brace; ++m) if (b[m].kind == Tok::Id && b[m].s != "public") innerBase = b[m].s;
            const auto close = match (b, brace); parseClass (tag, innerBase, Toks (b.begin() + (long) brace + 1, b.begin() + (long) close), inner); classes[tag] = inner; order.push_back (tag);
            const auto after = next (b, close + 1); if (after < b.size() && b[after].s != ";") { Toks v { { Tok::Id, tag }, { Tok::Space, " " } }; v.insert (v.end(), b.begin() + (long) close + 1, b.begin() + (long) i); addField (c, v); }
            continue;
        }
        const bool isMethod = paren && b[next (b, paren + 1)].s != "*";
        bool isStatic = false, isConst = false; for (size_t k = 0; k < st.size() && st[k].s != "(" && st[k].s != "="; ++k) { if (st[k].s == "static") isStatic = true; if (st[k].s == "const") isConst = true; }
        if (! isMethod)
        {
            if (isConst && (assign || brace) && (isStatic || std::none_of (st.begin(), st.end(), [] (auto& t) { return t.s == "*"; })))
            {
                Toks out = st; std::string nm; for (size_t k = 0; k < out.size(); ++k) { if (out[k].s == "=" || out[k].s == "[" || out[k].s == "{") break; if (out[k].kind == Tok::Id) nm = out[k].s; }
                for (auto& t : out) if (t.kind == Tok::Id) { if (t.s == nm) t.s = name + "__" + nm; else if (c.constants.count (t.s)) t.s = c.constants[t.s]; }
                c.constants[nm] = name + "__" + nm; c.before += text (out) + "\n"; continue;
            }
            if (isStatic) st.erase (std::remove_if (st.begin(), st.end(), [] (auto& t) { return t.s == "static"; }), st.end());
            addField (c, st); continue;
        }
        Method m; m.isStatic = isStatic; size_t at = paren; while (at > rest && b[at - 1].kind == Tok::Space) --at; --at; m.name = b[at].s;
        const bool destructor = at > rest && b[at - 1].s == "~"; if (destructor) continue;
        for (size_t k = rest; k < at; ++k) if (b[k].s != "static" && b[k].s != "inline") m.result += b[k].s;
        const auto close = match (b, paren); m.params.assign (b.begin() + (long) paren + 1, b.begin() + (long) close); m.defined = brace != 0;
        if (brace) { for (size_t k = close + 1; k < brace; ++k) if (b[k].s == ":") { m.inits.assign (b.begin() + (long) k + 1, b.begin() + (long) brace); break; } m.code.assign (b.begin() + (long) brace, b.begin() + (long) std::min (e + 1, b.size())); }
        if (m.name == name && trim (m.result).empty()) m.name = "plx_new";
        c.methods.push_back (std::move (m));
    }
}

const Cxx::Method* Cxx::findMethod (const Class* c, const std::string& n, const Class*& owner) const { for (int guard = 0; c && guard < 12; c = find (c->base), ++guard) for (auto& m : c->methods) if (m.name == n) { owner = c; return &m; } return nullptr; }
const Cxx::Field* Cxx::findField (const Class* c, const std::string& n) const { for (int guard = 0; c && guard < 12; c = find (c->base), ++guard) for (auto& f : c->fields) if (f.name == n) return &f; return nullptr; }
std::string Cxx::constant (const Class* c, const std::string& n) const { for (int guard = 0; c && guard < 12; c = find (c->base), ++guard) if (auto it = c->constants.find (n); it != c->constants.end()) return it->second; return {}; }
bool Cxx::needsConstructor (const Class& c) const
{
    for (auto& m : c.methods) if (m.name == "plx_new") return true;
    for (auto& f : c.fields) { if (! f.init.empty()) return true; if (! f.pointer && f.type != c.name) if (auto* t = find (f.type); t && needsConstructor (*t)) return true; }
    if (auto* b = find (c.base)) return needsConstructor (*b);
    return false;
}
bool Cxx::hasEmptyConstructor (const Class& c) const
{
    bool any = false; for (auto& m : c.methods) if (m.name == "plx_new") { any = true; int d = 0; bool needsValue = false, given = false, something = false; for (auto& t : m.params) { if (t.s == "(") ++d; if (t.s == ")") --d; if (t.kind != Tok::Space && t.s != "void") something = true; if (t.s == "=") given = true; if (d == 0 && t.s == ",") { needsValue |= ! given; given = false; } } if (! something || (! needsValue && given)) return true; }
    return ! any;
}
std::string Cxx::construct (const Class& c, const std::string& address, const std::string& args) const { return c.name + "__plx_new(" + address + (trim (args).empty() ? "" : "," + args) + ");"; }

void Cxx::addParams (const Toks& p, Scope& s) const
{
    for (size_t i = 0; i < p.size();)
    {
        size_t e = i; int d = 0; for (; e < p.size() && (d || p[e].s != ","); ++e) { if (p[e].s == "(" || p[e].s == "[") ++d; if (p[e].s == ")" || p[e].s == "]") --d; }
        std::string type, name; for (size_t k = i; k < e && p[k].s != "=" && p[k].s != "["; ++k) if (p[k].kind == Tok::Id && p[k].s != "const") { if (! name.empty()) type = name; name = p[k].s; }
        if (! name.empty()) { s.names.insert (name); if (classes.count (type)) s.types[name] = type; else s.types.erase (name); }
        i = e + 1;
    }
}

// "Type a, b(1), c[3];" for a class with a constructor. start: where the constructor calls go, or null to put them behind the declaration
std::string Cxx::objects (const Toks& t, size_t& i, Scope& s, std::string* start)
{
    const auto cls = t[i].s; const auto& c = classes.at (cls); std::string decl = cls, calls; size_t k = i + 1; bool first = true;
    for (;;)
    {
        k = next (t, k); if (k >= t.size() || t[k].kind != Tok::Id) return {};
        const auto name = t[k].s; auto e = next (t, k + 1); std::string dims; while (e < t.size() && t[e].s == "[") { const auto z = match (t, e); dims += text (t, e, z + 1); e = next (t, z + 1); }
        s.names.insert (name); s.types[name] = cls; if (! s.self && start) globals[name] = cls; decl += (first ? " " : ",") + name + dims; first = false; std::string args; bool copied = false;
        if (e < t.size() && (t[e].s == "(" || t[e].s == "{")) { const auto z = match (t, e); args = code (Toks (t.begin() + (long) e + 1, t.begin() + (long) z), s); e = next (t, z + 1); }
        else if (e < t.size() && t[e].s == "=")
        {
            auto v = next (t, e + 1); if (v < t.size() && t[v].s == cls && next (t, v + 1) < t.size() && t[next (t, v + 1)].s == "(") { const auto o = next (t, v + 1), z = match (t, o); args = code (Toks (t.begin() + (long) o + 1, t.begin() + (long) z), s); e = next (t, z + 1); }
            else { size_t z = e; int d = 0; for (; z < t.size() && (d || (t[z].s != "," && t[z].s != ";")); ++z) { if (t[z].s == "(" || t[z].s == "{" || t[z].s == "[") ++d; if (t[z].s == ")" || t[z].s == "}" || t[z].s == "]") --d; } decl += code (Toks (t.begin() + (long) e, t.begin() + (long) z), s); copied = true; e = z; }
        }
        if (! copied && needsConstructor (c)) calls += dims.empty() ? construct (c, "&" + name, args) : "{int plx_k;for(plx_k=0;plx_k<(int)(sizeof(" + name + ")/sizeof(" + cls + "));++plx_k)" + construct (c, "(" + cls + "*)" + name + "+plx_k", args) + "}";
        if (e < t.size() && t[e].s == ",") { k = e + 1; continue; }
        if (e < t.size() && t[e].s == ";") { i = e + 1; if (start) { *start += calls; return decl + ";"; } return decl + ";" + calls; }
        return {};
    }
}

// One operand with everything behind it: a.b[i].f(x)->c
std::string Cxx::expression (const Toks& t, size_t& i, Scope& s)
{
    std::string o, type; const auto w = t[i].s; auto n = next (t, i + 1); auto following = n < t.size() ? t[n].s : std::string(); const Class* owner = nullptr; bool member = false; size_t at = i;
    auto args = [&] (size_t open) { const auto z = match (t, open); auto a = code (Toks (t.begin() + (long) open + 1, t.begin() + (long) std::min (z, t.size())), s); i = z + 1; return a; };
    auto call = [&] (const Class* c, const Method& m, const std::string& object, size_t open) { const auto a = args (open); const auto self = m.isStatic ? std::string() : "(" + c->name + "*)(" + object + ")"; type.clear(); for (auto& x : scan (m.result)) if (classes.count (x.s)) type = x.s; return c->name + "__" + m.name + "(" + self + (! self.empty() && ! trim (a).empty() ? "," : "") + a + ")"; };
    if (w == "this") { if (following == "->") { at = next (t, n + 1); member = true; } else { i = i + 1; o = "plx_self"; type = s.self ? s.self->name : ""; } }
    else if (classes.count (w) && following == "::")
    {
        const auto m = next (t, n + 1), p = next (t, m + 1); auto* c = find (w); if (m >= t.size()) { ++i; return w; }
        if (p < t.size() && t[p].s == "(") if (auto* f = findMethod (c, t[m].s, owner)) o = call (owner, *f, "plx_self", p);
        if (o.empty()) { const auto k = constant (c, t[m].s); o = k.empty() ? t[m].s : k; i = m + 1; }
    }
    if (o.empty() && at < t.size())
    {
        const auto& name = t[at].s; const auto after = next (t, at + 1); const bool isCall = after < t.size() && t[after].s == "("; const bool shadowed = ! member && s.names.count (name);
        if (s.self && ! shadowed)
        {
            if (isCall) if (auto* m = findMethod (s.self, name, owner)) o = call (owner, *m, "plx_self", after);
            if (o.empty()) if (auto* f = findField (s.self, name)) { o = "plx_self->" + name; type = f->type; i = at + 1; }
            if (o.empty()) if (const auto k = constant (s.self, name); ! k.empty()) { o = k; i = at + 1; }
        }
        if (o.empty()) { o = name; i = at + 1; if (auto it = s.types.find (name); it != s.types.end()) type = it->second; else if (! shadowed) if (auto g = globals.find (name); g != globals.end()) type = g->second; }
    }
    for (;;)
    {
        n = next (t, i); if (n >= t.size()) break; const auto& p = t[n].s;
        if (p == "[") { const auto z = match (t, n); o += "[" + code (Toks (t.begin() + (long) n + 1, t.begin() + (long) std::min (z, t.size())), s) + "]"; i = z + 1; continue; }
        if (p == "(") { if (n != i && t[n - 1].s.find ('\n') != std::string::npos) break; o += "("; o += args (n) + ")"; type.clear(); continue; }
        if (p == "." || p == "->")
        {
            const auto m = next (t, n + 1); if (m >= t.size() || t[m].kind != Tok::Id) break; const auto q = next (t, m + 1); auto* c = find (type);
            if (c && q < t.size() && t[q].s == "(") if (auto* f = findMethod (c, t[m].s, owner)) { o = call (owner, *f, p == "." ? "&" + o : o, q); continue; }
            o += p + t[m].s; i = m + 1; auto* f = findField (c, t[m].s); type = f ? f->type : std::string(); continue;
        }
        break;
    }
    return o;
}

std::string Cxx::code (const Toks& t, Scope& s)
{
    // names declared here hide members of the class
    static const std::set<std::string> notTypes { "return", "else", "case", "goto", "do", "sizeof", "new", "delete", "in" };
    for (size_t i = next (t, 0); i < t.size(); i = next (t, i + 1))
        if (t[i].kind == Tok::Id && ! notTypes.count (t[i].s) && ! statementMacros.count (t[i].s))
        {
            auto n = next (t, i + 1); bool pointer = false; while (n < t.size() && (t[n].s == "*" || t[n].s == "&" || t[n].s == "const")) { pointer = true; n = next (t, n + 1); } if (n >= t.size() || t[n].kind != Tok::Id || notTypes.count (t[n].s)) continue;
            size_t p = i; while (p && (t[p - 1].kind == Tok::Space || t[p - 1].kind == Tok::Directive)) --p; if (p && pointer) { const auto& b = t[p - 1].s; if (b != ";" && b != "{" && b != "}" && b != "(" && b != ":" && b != "const" && b != "static" && b != "unsigned" && b != ")") continue; static const std::regex typeName (R"(\w+_t|int|float|char|short|double|bool|unsigned|void|long|int32buffer|[A-Z]\w*)"); if ((b == "(" || b == ")") && ! classes.count (t[i].s) && ! std::regex_match (t[i].s, typeName)) continue; }
            if (p && (t[p - 1].s == "." || t[p - 1].s == "->")) continue;
            const auto e = next (t, n + 1); if (e >= t.size()) continue; const auto& f = t[e].s; if (f != "=" && f != ";" && f != "," && f != "[" && f != "(" && f != "{" && f != ":" && f != ")") continue;
            s.names.insert (t[n].s); if (classes.count (t[i].s)) s.types[t[n].s] = t[i].s; else s.types.erase (t[n].s);
            size_t k = e; int d = 0; for (; k < t.size() && t[k].s != ";" && d >= 0; ++k) { if (t[k].s == "(" || t[k].s == "[" || t[k].s == "{") ++d; if (t[k].s == ")" || t[k].s == "]" || t[k].s == "}") --d; if (d == 0 && t[k].s == ",") { auto x = next (t, k + 1); while (x < t.size() && t[x].s == "*") x = next (t, x + 1); if (x < t.size() && t[x].kind == Tok::Id) if (const auto y = next (t, x + 1); y < t.size() && (t[y].s == "," || t[y].s == ";" || t[y].s == "=" || t[y].s == "[")) s.names.insert (t[x].s); } }
        }
    std::string o; bool statement = true;
    for (size_t i = 0; i < t.size();)
    {
        const auto& k = t[i]; if (k.kind == Tok::Space) { o += k.s; ++i; continue; } if (k.kind == Tok::Directive) { o += "\n" + k.s; ++i; continue; }
        if (k.kind != Tok::Id) { statement = k.s == ";" || k.s == "{" || k.s == "}"; o += k.s; ++i; continue; }
        if (statement && classes.count (k.s)) { const auto n = next (t, i + 1); if (n < t.size() && t[n].kind == Tok::Id) if (const auto r = objects (t, i, s, nullptr); ! r.empty()) { o += r; continue; } }
        statement = false; static const std::set<std::string> words { "if", "while", "for", "switch", "return", "sizeof", "else", "do", "case", "default", "break", "continue", "goto", "struct", "const", "static", "unsigned", "signed", "int", "float", "double", "char", "void", "short", "long", "bool" };
        if (words.count (k.s) || (classes.count (k.s) && ! (next (t, i + 1) < t.size() && t[next (t, i + 1)].s == "::"))) { if (k.s == "else" || k.s == "do") statement = true; o += k.s; ++i; continue; }
        o += expression (t, i, s);
    }
    return o;
}

// A macro that names members of the class in whose methods it is used
std::string Cxx::macro (const std::string& directive)
{
    static const std::regex form (R"(^\s*#\s*define\s+(\w+)(\([^)]*\))?([\s\S]*)$)"); std::smatch m; if (! std::regex_match (directive, m, form)) return directive; const auto name = m[1].str(); std::set<std::string> own, members;
    for (auto& t : scan (m[2].str())) own.insert (t.s);
    for (auto& [n, c] : classes) if (std::any_of (c.all.begin(), c.all.end(), [&] (auto& t) { return t.kind == Tok::Id && t.s == name; })) for (const Class* k = &c; k; k = find (k->base)) for (auto& f : k->fields) if (! own.count (f.name)) members.insert (f.name);
    if (members.empty()) return directive; std::string o = "#define " + name + m[2].str(), last; for (auto& t : scan (m[3].str())) { o += t.kind == Tok::Id && members.count (t.s) && last != "." && last != "->" ? "plx_self->" + t.s : t.s; if (t.kind != Tok::Space) last = t.s; } return o;
}

std::string Cxx::classToC (const Class& c)
{
    std::string o = c.before, protos, code_; std::string fields; std::vector<const Class*> chain; for (auto* b = &c; b && chain.size() < 12; b = find (b->base)) chain.insert (chain.begin(), b); for (auto* b : chain) fields += b->fieldText;
    if (! c.constants.empty()) { auto t = scan (fields); fields.clear(); for (auto& x : t) { const auto k = x.kind == Tok::Id ? constant (&c, x.s) : std::string(); fields += k.empty() ? x.s : k; } }
    if (trim (fields).empty()) fields = "char plx_none;\n"; o += "struct " + c.name + " {\n" + fields + "};\n";
    auto methods = c.methods; if (needsConstructor (c) && std::none_of (methods.begin(), methods.end(), [] (auto& m) { return m.name == "plx_new"; })) { Method m; m.name = "plx_new"; m.defined = true; m.code = scan ("{}"); methods.push_back (m); }
    for (auto& m : methods)
    {
        Scope s; s.self = &c; addParams (m.params, s); auto p = trim (text (m.params)); if (p == "void") p.clear(); { auto x = scan (p); p.clear(); for (auto& y : x) { const auto k = y.kind == Tok::Id ? constant (&c, y.s) : std::string(); p += k.empty() ? y.s : k; } }
        const bool ctor = m.name == "plx_new"; const auto head = (ctor ? std::string ("void ") : trim (m.result) + " ") + c.name + "__" + m.name + "(" + (m.isStatic ? "" : c.name + "* plx_self" + (p.empty() ? "" : ", ")) + p + ")"; if (! m.defined) continue;
        auto b = code (m.code, s);
        if (ctor)
        {
            std::map<std::string, std::string> given; for (size_t i = next (m.inits, 0); i < m.inits.size();) { const auto n = m.inits[i].s; const auto open = next (m.inits, i + 1); if (open >= m.inits.size()) break; const auto z = match (m.inits, open); Scope q = s; given[n] = code (Toks (m.inits.begin() + (long) open + 1, m.inits.begin() + (long) std::min (z, m.inits.size())), q); if (given[n].empty()) given[n] = " "; i = next (m.inits, z + 1); if (i < m.inits.size() && m.inits[i].s == ",") i = next (m.inits, i + 1); }
            std::string pre; if (auto* base = find (c.base); base && needsConstructor (*base)) pre += construct (*base, "(" + base->name + "*)plx_self", given.count (base->name) ? given[base->name] : "");
            for (auto& f : c.fields)
            {
                auto* t = f.pointer ? nullptr : find (f.type); const auto me = "plx_self->" + f.name; const auto it = given.find (f.name);
                if (t && needsConstructor (*t)) { if (f.array.empty()) { if (it != given.end() || hasEmptyConstructor (*t)) pre += construct (*t, "&" + me, it != given.end() ? it->second : ""); } else pre += "{int plx_k;for(plx_k=0;plx_k<(int)(sizeof(" + me + ")/sizeof(" + t->name + "));++plx_k)" + construct (*t, "(" + t->name + "*)" + me + "+plx_k", "") + "}"; continue; }
                if (it != given.end()) { pre += f.array.empty() ? me + "=" + (trim (it->second).empty() ? "0" : it->second) + ";" : "memset(" + me + ",0,sizeof(" + me + "));"; continue; }
                if (! f.init.empty()) { Scope q; q.self = &c; auto v = trim (code (f.init, q)); if (! f.array.empty() || v[0] == '{') { if (v[0] != '{') v = "{" + v + "}"; pre += v == "{0}" || v == "{}" ? "memset(&" + me + ",0,sizeof(" + me + "));" : "{const " + f.type + " plx_v" + f.array + "=" + v + ";memcpy(&" + me + ",&plx_v,sizeof(plx_v));}"; } else pre += me + "=" + v + ";"; }
            }
            const auto open = b.find ('{'); b = b.substr (0, open + 1) + pre + b.substr (open + 1);
        }
        code_ += head + b + "\n";
    }
    return o + code_;
}

std::string Cxx::declarations (const std::string& source, const std::string& usedBy)
{
    const auto t = clean (scan (source)); struct Part { std::string cls, plain; }; std::vector<Part> parts; 
    std::vector<Toks> rest; { static const std::regex form (R"(^\s*#\s*define\s+(\w+)[\s\S]*;)"); std::smatch m; for (auto& k : t) if (k.kind == Tok::Directive && std::regex_search (k.s, m, form)) statementMacros.insert (m[1].str()); }
    for (size_t i = 0; i < t.size();)
    {
        if (t[i].kind == Tok::Space) { ++i; continue; } if (t[i].kind == Tok::Directive) { parts.push_back ({ {}, "\n" + t[i].s }); rest.push_back ({}); ++i; continue; }
        size_t head = i; if (t[head].s == "typedef" || t[head].s == "static") { const auto n = next (t, head + 1); if (n < t.size() && (t[n].s == "struct" || t[n].s == "class")) head = n; }
        if (t[head].s == "class" || t[head].s == "struct")
        {
            auto n = next (t, head + 1); std::string name, base; if (n < t.size() && t[n].kind == Tok::Id) { name = t[n].s; n = next (t, n + 1); }
            if (n < t.size() && t[n].s == ";" && t[head].s == "class") { parts.push_back ({ {}, "typedef struct " + name + " " + name + ";\n" }); rest.push_back ({}); i = n + 1; continue; }
            if (n < t.size() && t[n].s == ":") { while (n < t.size() && t[n].s != "{") { if (t[n].kind == Tok::Id && t[n].s != "public" && t[n].s != "private") base = t[n].s; ++n; } }
            if (n < t.size() && t[n].s == "{")
            {
                const auto z = match (t, n); auto e = next (t, z + 1); Toks tail; while (e < t.size() && t[e].s != ";") tail.push_back (t[e++]); const bool isTypedef = head != i && t[i].s == "typedef"; if (isTypedef && tail.size() == 1) { name = tail[0].s; tail.clear(); }
                bool plain = true; for (size_t k = n; k < z; ++k) if (t[k].s == "(" || t[k].s == "=" || t[k].s == "{") if (k != n) plain = false;
                if (! name.empty() && ! (plain && base.empty() && t[head].s == "struct" && (isTypedef || ! tail.empty())))
                {
                    const auto had = order.size(); Class c; parseClass (name, base, Toks (t.begin() + (long) n + 1, t.begin() + (long) z), c); std::vector<std::string> inner (order.begin() + (long) had, order.end()); order.resize (had);
                    for (auto& x : inner) { order.push_back (x); parts.push_back ({ x, {} }); rest.push_back ({}); }
                    classes[name] = c; order.push_back (name); parts.push_back ({ name, {} }); rest.push_back ({}); i = e + 1;
                    if (! tail.empty()) { Toks v { { Tok::Id, name }, { Tok::Space, " " } }; v.insert (v.end(), tail.begin(), tail.end()); v.push_back ({ Tok::Op, ";" }); parts.push_back ({}); rest.push_back (v); } continue;
                }
                if (! name.empty() && plain) { Class c; parseClass (name, {}, Toks (t.begin() + (long) n + 1, t.begin() + (long) z), c); classes[name] = c; }      // a plain C struct: only its types matter
            }
        }
        size_t e = i, paren = 0; int d = 0; bool assign = false; for (; e < t.size(); ++e) { const auto& s = t[e].s; if (t[e].kind == Tok::Directive && d == 0 && e > i) break; if (t[e].kind != Tok::Op) continue; if (d == 0 && s == ";") break; if (d == 0 && s == "=") assign = true; if (d == 0 && s == "(" && ! assign) paren = e; if (d == 0 && s == "{") { e = match (t, e); if (paren && ! assign) break; continue; } if (s == "(" || s == "[") ++d; if (s == ")" || s == "]") --d; }
        const auto stop = std::min (e + 1, t.size()); Toks st (t.begin() + (long) i, t.begin() + (long) (e < t.size() && t[e].kind == Tok::Directive ? e : stop)); i = e < t.size() && t[e].kind == Tok::Directive ? e : stop;
        // Ret Class::method (...) { ... }
        size_t scope = 0; for (size_t k = 0; k + 1 < st.size() && st[k].s != "(" && st[k].s != "=" && st[k].s != "{"; ++k) if (st[k].kind == Tok::Id && classes.count (st[k].s)) if (const auto n = next (st, k + 1); n < st.size() && st[n].s == "::") scope = k + 1;
        if (scope)
        {
            const auto cls = st[scope - 1].s; auto nm = next (st, next (st, scope) + 1); if (nm < st.size() && st[nm].s == "~") continue; const auto open = nm < st.size() ? next (st, nm + 1) : nm;
            if (open < st.size() && st[open].s == "(")
            {
                Method m; m.name = st[nm].s == cls ? "plx_new" : st[nm].s; for (size_t k = 0; k + 1 < scope; ++k) if (st[k].s != "inline" && st[k].s != "static") m.result += st[k].s; const auto close = match (st, open); m.params.assign (st.begin() + (long) open + 1, st.begin() + (long) close); size_t brace = close; while (brace < st.size() && st[brace].s != "{") ++brace; for (size_t k = close + 1; k < brace; ++k) if (st[k].s == ":") { m.inits.assign (st.begin() + (long) k + 1, st.begin() + (long) brace); break; }
                m.code.assign (st.begin() + (long) brace, st.end()); m.defined = true; auto& c = classes[cls]; bool placed = false; auto count = [] (const Toks& p) { int n = 0; for (auto& x : p) if (x.s == ",") ++n; return n; };
                for (auto& x : c.methods) if (x.name == m.name && ! x.defined && count (x.params) == count (m.params)) { m.isStatic = x.isStatic; m.params = x.params.size() > m.params.size() && text (x.params).find ('=') != std::string::npos ? x.params : m.params; x = m; placed = true; break; } if (! placed) c.methods.push_back (m); c.all.insert (c.all.end(), m.code.begin(), m.code.end()); continue;
            }
        }
        parts.push_back ({}); rest.push_back (st);
    }
    // Only classes that something uses: some headers hold dozens
    std::set<std::string> used; std::vector<std::string> todo; auto use = [&] (const Toks& x) { for (auto& k : x) if (k.kind == Tok::Id && classes.count (k.s) && used.insert (k.s).second) todo.push_back (k.s); };
    for (auto& r : rest) use (r); for (auto& p : parts) if (! p.plain.empty()) use (scan (p.plain)); use (scan (usedBy));
    while (! todo.empty()) { const auto n = todo.back(); todo.pop_back(); auto& c = classes[n]; use (c.all); if (classes.count (c.base) && used.insert (c.base).second) todo.push_back (c.base); }
    std::string o;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        if (! parts[i].cls.empty()) { if (used.count (parts[i].cls)) o += classToC (classes[parts[i].cls]); continue; } if (! parts[i].plain.empty()) { o += parts[i].plain.find ("define") != std::string::npos ? "\n" + macro (parts[i].plain) : parts[i].plain; continue; }
        auto& st = rest[i]; size_t k = next (st, 0); while (k < st.size() && (st[k].s == "static" || st[k].s == "extern")) k = next (st, k + 1); Scope s;
        if (k < st.size() && classes.count (st[k].s) && next (st, k + 1) < st.size() && st[next (st, k + 1)].kind == Tok::Id) { const auto a = next (st, next (st, k + 1) + 1); const bool fn = a < st.size() && st[a].s == "(" && text (st).find ('{') != std::string::npos; if (! fn) if (const auto r = objects (st, k, s, &onStart); ! r.empty()) { o += r + "\n"; continue; } }
        size_t brace = 0, paren = 0; for (size_t q = 0; q < st.size(); ++q) { if (st[q].s == "=" && ! paren) break; if (st[q].s == "(" && ! paren) paren = q; if (st[q].s == "{") { brace = q; break; } }
        if (brace && paren) { addParams (Toks (st.begin() + (long) paren + 1, st.begin() + (long) match (st, paren)), s); o += text (st, 0, brace) + code (Toks (st.begin() + (long) brace, st.end()), s) + "\n"; }
        else { std::string type; for (size_t q = 0; q < st.size() && st[q].s != "=" && st[q].s != "{" && st[q].s != "("; ++q) if (st[q].kind == Tok::Id) { if (classes.count (st[q].s)) type = st[q].s; else if (! type.empty()) globals[st[q].s] = type; } Scope g; g.names.insert (""); auto tk = st; std::string x; for (size_t q = 0; q < tk.size();) { if (tk[q].kind == Tok::Id && classes.count (tk[q].s) && next (tk, q + 1) < tk.size() && tk[next (tk, q + 1)].s == "::") x += expression (tk, q, g); else x += tk[q++].s; } o += x + "\n"; }
    }
    return o;
}

std::string Cxx::body (const std::string& c) { Scope s; return code (clean (scan (c)), s); }
