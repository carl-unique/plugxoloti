#include "Engine.h"
#include "HostOS.h"
#include <cstring>
using juce::String;
extern "C" {
#include "axoloti_math.h"
}
#undef MTOF
#undef SINE2TINTERP

ParamCurve curveOf (const ParamDef& p)
{
    if (! p.isFrac()) return ParamCurve::Integer; auto& t = p.type;
    if (t.endsWith ("kdecaytime.exp")) return ParamCurve::Decay; if (t.endsWith ("klineartime.exp2")) return ParamCurve::Linear;
    if (t.endsWith (".gain16")) return ParamCurve::Gain16; if (t.endsWith (".squaregain")) return ParamCurve::SquareGain; if (t.endsWith (".gain")) return ParamCurve::Gain;
    return p.isSigned() ? ParamCurve::Signed : ParamCurve::Unsigned;
}
// firmware/parameter_functions.h
int paramCurveIndex (const ParamDef& p) { return (int) curveOf (p); }
static int32_t toRaw (ParamCurve c, double value) { return c == ParamCurve::Integer ? (int32_t) (int64_t) value : (int32_t) juce::jlimit (-134217728.0, 134217727.0, value * (1 << 21)); }
int32_t applyCurve (ParamCurve c, double value) { return applyCurveRaw ((int) c, toRaw (c, value)); }
void Instance::set (size_t i, ParamCurve c, double v)
{
    const auto r = toRaw (c, v); AtomicRef<int32_t> (raw[i]).store (r, std::memory_order_relaxed); AtomicRef<int32_t> (params[i]).store (applyCurveRaw ((int) c, r), std::memory_order_relaxed);
}
int32_t applyCurveRaw (int curve, int32_t raw)
{
    const auto c = (ParamCurve) curve; if (c == ParamCurve::Integer) return raw;
    auto shl = [] (int32_t v, int n) { return (int32_t) ((uint32_t) v << n); };
    switch (c)
    {
        case ParamCurve::Decay:      return 0x7FFFFFFF - (int32_t) (mtof48k_q31 (-raw) >> 2);
        case ParamCurve::Linear:     return (int32_t) (mtof48k_q31 (-raw) >> 2);
        case ParamCurve::Gain16:     return shl (__SSAT (raw, 28), 4);
        case ParamCurve::SquareGain: { auto s = shl (__SSAT (raw, 28), 4); auto q = ___SMMUL (s, s); return shl (s > 0 ? q : -q, 1); }
        case ParamCurve::Gain:       return shl (__USAT (raw, 27), 4);
        case ParamCurve::Unsigned:   return __USAT (raw, 27);
        default:                     return __SSAT (raw, 28);
    }
}

Instance::~Instance()
{
    if (dispose) { auto saved = HostContext::current; HostContext::current.sdram = &sdram; HostContext::current.retired = retired; dispose(); HostContext::current = saved; }
    bool ended = true; for (auto& t : threads) t->stop = true;
    for (auto& t : threads) ended &= t->finish (500);
    if (! ended) { new auto (std::move (threads)); new auto (std::move (owned)); new auto (jit); new auto (keep); new auto (sdramMem); new auto (std::move (displayMemory)); }     // a thread ignores us: leaking its code is the only safe option
}

static void convert (PortType from, PortType to, const void* s, int32_t* d)
{
    const int32_t v = from == PortType::Bool ? (int32_t) *(const uint8_t*) s : *(const int32_t*) s;
    if (to == PortType::Buffer)
    {
        const int32_t f = from == PortType::Bool ? (v ? (1 << 27) - 1 : 0) : from == PortType::Int ? (int32_t) ((uint32_t) v << 21) : v;
        for (int i = 0; i < 16; ++i) d[i] = f; return;
    }
    switch (from)
    {
        case PortType::Bool: *d = to == PortType::Frac ? (v ? (1 << 27) - 1 : 0) : (v ? 1 : 0); break;
        case PortType::Int:  *d = to == PortType::Frac ? (int32_t) ((uint32_t) v << 21) : to == PortType::Bool ? v > 0 : v; break;
        default:             *d = to == PortType::Int ? v >> 21 : to == PortType::Bool ? v > 0 : v; break;
    }
}
static void copyPort (PortType t, const void* s, void* d)
{
    if (t == PortType::Buffer) std::memcpy (d, s, 64); else if (t == PortType::String) std::memcpy (d, s, sizeof (void*));
    else if (t == PortType::Bool) *(uint8_t*) d = *(const uint8_t*) s; else *(int32_t*) d = *(const int32_t*) s;
}

void Plan::process()
{
    for (auto& s : steps)
    {
        for (auto& c : s.convs) convert (c.from, c.to, c.src, c.dst->v);
        if (s.inst) { s.inst->dsp (s.ports.data(), s.inst->params.data(), s.inst->displayPtrs.data()); continue; }
        const size_t ni = s.in.size();
        for (size_t o = 0; o < s.out.size(); ++o) if (s.out[o].type != PortType::String) std::memset (s.ports[ni + o], 0, 64);
        for (size_t v = 0; v < s.voices.size(); ++v)
        {
            for (size_t i = 0; i < ni; ++i) if (auto* d = s.in[i].perVoice[v]) copyPort (s.in[i].type, s.ports[i], d);
            s.voices[v]->process();
            for (size_t o = 0; o < s.out.size(); ++o)
                if (auto* src = s.out[o].perVoice[v])
                {
                    auto* d = (int32_t*) s.ports[ni + o];
                    switch (s.out[o].type)
                    {
                        case PortType::Buffer: for (int k = 0; k < 16; ++k) d[k] = (int32_t) ((uint32_t) d[k] + (uint32_t) ((int32_t*) src)[k]); break;
                        case PortType::String: *(void**) d = *(void**) src; break;
                        case PortType::Bool:   *(uint8_t*) d |= *(uint8_t*) src; break;
                        default:               *d = (int32_t) ((uint32_t) *d + (uint32_t) *(int32_t*) src);
                    }
                }
        }
    }
}

void Plan::midi (int dev, int port, uint8_t st, uint8_t d1, uint8_t d2)
{
    for (auto& s : steps)
    {
        if (s.inst) { if (s.inst->midi) s.inst->midi (dev == 2 && s.inst->midiDevice ? s.inst->midiDevice : dev, port, st, d1, d2); continue; }     // 2 = from outside: the DAW, a keyboard or the screen
        if (! s.poly) { for (auto& v : s.voices) v->midi (dev, port, st, d1, d2); continue; }
        auto& p = *s.poly; const int n = (int) s.voices.size(); const int type = st & 0xf0, ch = st & 15;
        const bool perChannel = s.mode != "polyphonic";       // MPE style: one channel per note
        if (st >= 0xf0 || (! perChannel && ch != s.channel)) { for (auto& v : s.voices) v->midi (dev, port, st, d1, d2); continue; }
        const auto fwd = (uint8_t) (type | s.channel);
        if (type == 0x90 && d2)
        {
            int best = 0; for (int i = 1; i < n; ++i) if (p.prio[i] < p.prio[best]) best = i;
            p.prio[best] = 100000 + p.counter++; p.note[best] = d1; p.pressed[best] = 1; p.chan[best] = (uint8_t) ch;
            s.voices[(size_t) best]->midi (dev, port, fwd, d1, d2);
        }
        else if (type == 0x80 || type == 0x90)
        {
            for (int i = 0; i < n; ++i) if (p.note[i] == d1 && p.pressed[i] && (! perChannel || p.chan[i] == ch))
            { p.prio[i] = p.counter++; p.pressed[i] = 0; if (! p.sustain) s.voices[(size_t) i]->midi (dev, port, fwd, d1, d2); }
        }
        else
        {
            for (int i = 0; i < n; ++i) if (! perChannel || ch == s.channel || p.chan[i] == ch) s.voices[(size_t) i]->midi (dev, port, fwd, d1, d2);
            if (type == 0xb0 && d1 == 64)
            {
                if (d2 > 0) p.sustain = true;
                else if (p.sustain) { p.sustain = false; for (int i = 0; i < n; ++i) if (! p.pressed[i]) s.voices[(size_t) i]->midi (dev, port, (uint8_t) (0x90 | s.channel), p.note[i], 0); }
            }
        }
    }
}

// ------------------------------------------------------------------------------------------------
struct Engine::Ctx { const PatchDoc& doc; Ctx* parent; String path; int voice = 0, poly = 1; std::set<String> active; const NodeDoc* self = nullptr; std::map<String, ModuleDef::Ptr> resolved; bool trusted = false; /* inside a sub-patch from the installed library */ };

Engine::Engine (std::shared_ptr<Library> l) : library (std::move (l)) { initRuntimeTables(); symbols = runtimeSymbols (io); midiOut.reserve (256); }
Engine::~Engine() { delete current; delete pending.exchange (nullptr); delete retired.exchange (nullptr); }

static std::vector<PortDef> subPorts (const PatchDoc& d, bool inlets)
{
    std::vector<PortDef> r; const String pre = inlets ? "patch/inlet " : "patch/outlet ";
    for (auto& n : d.nodes) if (n.type.startsWith (pre))
    {
        const auto k = n.type.substring (pre.length());
        r.push_back ({ n.name, k == "a" ? PortType::Buffer : k == "b" ? PortType::Bool : k == "i" ? PortType::Int : k == "string" ? PortType::String : PortType::Frac });
    }
    return r;
}
std::shared_ptr<PatchDoc> Engine::subPatchOf (const NodeDoc& n, const PatchDoc& owner)
{
    if (n.sub) return n.sub;
    if (n.kind != NodeDoc::Module) return nullptr;
    if (auto it = subDocs.find (&n); it != subDocs.end()) return it->second;
    auto f = owner.localSubPatch (n.type); bool verified = false;
    if (! f.existsAsFile()) { f = library->find (n.type, n.uuid, n.sha) ? juce::File() : library->subPatch (n.type); verified = library->subPatchVerified (n.type); }
    auto doc = f.existsAsFile() ? PatchDoc::load (f) : nullptr; if (doc && verified && Library::isOriginal (f)) verifiedDocs.insert (doc.get());
    return subDocs[&n] = doc;
}

std::shared_ptr<CodeReview> Engine::notApproved (const Ctx& c, const NodeDoc& n, const ModuleDef& def) const
{
    if ((c.trusted && (n.embedded || CodeReview::isShipped (def))) || ! CodeReview::needsApproval (def, n.attribs) || (codeApproved && codeApproved (CodeReview::hashOf (def, n.attribs)))) return {};
    return std::make_shared<CodeReview> (CodeReview::make (def, n.attribs, c.path + n.name));
}
CodeGen::Result Engine::codeFor (Ctx& c, const NodeDoc& n, const ModuleDef& def, const std::map<String, CodeGen::Ref>& refs, const String& key)
{
    const std::map<String, String> builtins { { "attr_midichannel", String (c.doc.midiChannel - 1) }, { "attr_mididevice", "0" }, { "attr_midiport", "0" }, { "attr_poly", "1" },
                                              { "CGENATTR_instancename", charEscape (n.name) }, { "CGENATTR_legalname", charEscape (n.name) } };
    // The one gate every module passes on its way to the compiler.
    if (notApproved (c, n, def)) { CodeGen::Result r; r.error = CodeReview::blockedText (def); return r; }
    return CodeGen::generate (def, n.attribs, refs, builtins, (unsigned) key.hashCode() * 2654435761u, c.trusted);   // reproducible noise, different per instance
}

void Engine::collectJobs (Ctx& c)
{
    for (auto& n : c.doc.nodes)
    {
        if (n.kind == NodeDoc::Comment) continue;
        if (auto sub = subPatchOf (n, c.doc))
        {
            const bool isPoly = sub->mode.startsWith ("poly"); const int voices = isPoly ? juce::jlimit (1, 16, n.attribs.count ("poly") ? n.attribs.at ("poly").getIntValue() : 1) : 1;
            for (int v = 0; v < voices; ++v) { Ctx k { *sub, &c, c.path + n.name + "/", isPoly ? c.voice * 16 + v : c.voice, voices }; k.self = &n; k.trusted = c.trusted || verifiedDocs.count (sub.get()) > 0; collectJobs (k); }
            continue;
        }
        auto def = resolve (c, n);
        if (! def || std::any_of (def->attribs.begin(), def->attribs.end(), [] (auto& a) { return a.kind == "objref"; })) continue;   // references need their target first
        const auto key = c.path + n.name + "#" + String (c.voice);
        auto g = codeFor (c, n, *def, {}, key);
        if (! g.error.empty()) continue;
        if (auto it = cache.find (key); it != cache.end() && it->second->source == g.source) continue;
        auto inst = std::make_shared<Instance>(); inst->polyIndex = c.voice;
        jobs[key] = { inst, n.name, std::move (g.source), {} };
    }
}

void Engine::compileJobs()
{
    struct Pool : juce::Thread
    {
        std::function<void()> fn; Pool (std::function<void()> f) : Thread ("module compiler", 16 << 20), fn (std::move (f)) { startThread (juce::Thread::Priority::low); }
        void run() override { fn(); }  ~Pool() override { stopThread (-1); }
    };
    if (jobs.empty()) return;
    std::vector<Job*> list; for (auto& [k, j] : jobs) list.push_back (&j);
    std::atomic<size_t> next { 0 };
    auto work = [&] { for (size_t i; (i = next++) < list.size();) { auto& j = *list[i]; auto syms = symbols; syms["plx_polyIndex"] = &j.inst->polyIndex; j.inst->jit = JitModule::compile (j.source, j.name.toStdString(), syms, j.error); } };
    std::vector<std::unique_ptr<Pool>> pool;
    const int helpers = juce::jmin ((int) list.size() / 4, juce::jmax (0, juce::SystemStats::getNumPhysicalCpus() / 2 - 1));  // leave cores for the audio
    for (int i = 0; i < helpers; ++i) pool.push_back (std::make_unique<Pool> (work));
    work();
}

ModuleDef::Ptr Engine::resolve (Ctx& c, const NodeDoc& n)
{
    if (n.kind == NodeDoc::Embedded) return n.embedded;
    if (auto it = c.resolved.find (n.name); it != c.resolved.end()) return it->second;
    auto def = library->find (n.type, n.uuid, n.sha);
    c.resolved[n.name] = def;                                       // breaks feedback loops while looking upstream
    if (! def) return def;
    auto vars = library->variants (def->id);
    if (vars.size() < 2) return def;
    // Same id, different port types: follow the audio-rate cables like the Axoloti patcher does.
    std::map<String, PortType> src;
    for (auto& w : c.doc.wires) if (w.dstNode == n.name)
        if (auto* s = c.doc.find (w.srcNode))
        {
            if (auto sd = subPatchOf (*s, c.doc)) { for (auto& p : subPorts (*sd, false)) if (p.name == w.outlet) src[w.inlet] = p.type; }
            else if (auto d = resolve (c, *s)) if (int o = d->findOutlet (w.outlet); o >= 0) src[w.inlet] = d->outlets[(size_t) o].type;
        }
    auto score = [&] (const ModuleDef& d) { int s = 0; for (auto& [in, t] : src) { int i = d.findInlet (in); if (i < 0) { s -= 100; continue; } auto it = d.inlets[(size_t) i].type;
                        s += it == t ? 10 : (it == PortType::Buffer) != (t == PortType::Buffer) ? -5 : 0; } return s; };
    int best = score (*def); auto pick = def; for (auto& v : vars) if (int s = score (*v); s > best) { best = s; pick = v; }
    return c.resolved[n.name] = pick;
}

std::shared_ptr<Instance> Engine::instantiate (Ctx& c, const NodeDoc& n)
{
    const auto key = c.path + n.name + "#" + String (c.voice);
    if (auto it = building.find (key); it != building.end()) return it->second;
    auto fail = [&] (const String& e) { report.errors.emplace (c.path + n.name, e); return std::shared_ptr<Instance>(); };
    auto def = resolve (c, n);
    if (! def) return fail ("unknown module '" + n.type + "'");
    // Checked before anything else, so that the user is asked about all modules at once and not one layer after the other.
    if (auto b = notApproved (c, n, *def))
    {
        auto it = std::find_if (report.blocked.begin(), report.blocked.end(), [&] (auto& q) { return q.hash == b->hash; });
        if (it == report.blocked.end()) report.blocked.push_back (*b); else it->paths.addIfNotAlreadyThere (b->paths[0]);
        return fail (CodeReview::blockedText (*def));
    }
    if (! c.active.insert (n.name).second) return fail ("circular object reference");

    std::map<String, CodeGen::Ref> refs; std::map<String, std::shared_ptr<Instance>> targets;
    for (auto& a : def->attribs) if (a.kind == "objref")
    {
        auto v = n.attribs.count (a.name) ? n.attribs.at (a.name) : String();
        Ctx* at = &c; while (v.startsWith ("../") && at->parent) { v = v.substring (3); at = at->parent; }
        auto* t = at->doc.find (v);
        if (! t) { c.active.erase (n.name); return fail ("'" + a.name + "' refers to missing object '" + v + "'"); }
        auto ti = instantiate (*at, *t);
        if (! ti) { c.active.erase (n.name); return fail ("referenced object '" + v + "' did not load"); }
        refs[a.name] = { ti->def.get(), t->attribs }; targets[a.name] = ti;
    }
    c.active.erase (n.name);

    auto g = codeFor (c, n, *def, refs, key);
    if (! g.error.empty()) return fail (g.error);

    std::vector<Instance*> refPtrs; for (auto& [a, t] : targets) refPtrs.push_back (t.get());
    std::shared_ptr<Instance> inst;
    if (auto it = cache.find (key); it != cache.end() && it->second->source == g.source && it->second->refs == refPtrs) { inst = it->second; ++report.reused; }
    else
    {
        std::string err;
        if (auto j = jobs.find (key); j != jobs.end() && j->second.source == g.source) { inst = j->second.inst; if (! inst->jit) return fail (j->second.error); }
        else inst = std::make_shared<Instance>();
        inst->def = def; inst->refs = refPtrs; inst->io = &io; inst->polyIndex = c.voice;
        if (! inst->jit)
        {
            auto syms = symbols; syms["plx_polyIndex"] = &inst->polyIndex;
            for (auto& [sym, target] : g.externs) if (auto* p = targets[target.first]->jit->symbol (target.second)) syms[sym] = p;
            inst->jit = JitModule::compile (g.source, n.name.toStdString(), syms, err);
            if (! inst->jit) return fail (err);
        }
        inst->source = std::move (g.source); ++report.compiled;
        inst->dsp  = reinterpret_cast<decltype (inst->dsp)>  (inst->jit->symbol ("plx_dsp"));
        inst->midi = reinterpret_cast<decltype (inst->midi)> (inst->jit->symbol ("plx_midi"));
        auto init  = reinterpret_cast<void (*) (void**)>     (inst->jit->symbol ("plx_init"));
        if (! inst->dsp || ! init) return fail ("module produced no code");
        inst->outlets.reset (new Instance::Slot[def->outlets.size() + 8]);
        static const char* noText = ""; for (size_t i = 0; i < def->outlets.size(); ++i) if (def->outlets[i].type == PortType::String) std::memcpy (inst->outlets[i].v, &noText, sizeof (void*));     // a module further up reads it before this one has run
        size_t words = 256; for (auto& d : def->displays) { inst->displaySizes.push_back (juce::jmax (4, d.length)); words += (size_t) inst->displaySizes.back(); }
        inst->displayMemory.resize (words + 256); words = 256; for (auto n : inst->displaySizes) { inst->displayPtrs.push_back (inst->displayMemory.data() + words); words += (size_t) n; }
        inst->params.resize (def->params.size() + 16); inst->raw.resize (inst->params.size()); inst->dirty.resize (inst->params.size());
        if (auto bind = reinterpret_cast<void (*) (int32_t*, int32_t*, int32_t*)> (inst->jit->symbol ("plx_bind"))) bind (inst->params.data(), inst->raw.data(), inst->dirty.data());
        for (size_t i = 0; i < def->params.size(); ++i) inst->set (i, curveOf (def->params[i]), n.params.count (def->params[i].name) ? n.params.at (def->params[i].name) : def->params[i].defaultValue);
        auto saved = HostContext::current; HostContext::current = {}; HostContext::current.sdram = &inst->sdram; HostContext::current.threads = &inst->threads; HostContext::current.retired = inst->retired; HostContext::current.cycles = cycles; HostContext::current.live = inst->live; HostContext::current.owned = &inst->owned; HostContext::current.pins = &inst->pins;
        init (inst->displayPtrs.data());
        HostContext::current = saved;
        for (size_t at = 0; (at = inst->source.find ("adcvalues[", at)) != std::string::npos;) { at += 10; while (at < inst->source.size() && (inst->source[at] == '(' || inst->source[at] == ' ')) ++at; if (std::isdigit ((unsigned char) inst->source[at])) if (const int ch = std::atoi (inst->source.c_str() + at); ch < 16) inst->pins.push_back ({ adcToPin (ch), 3 }); }
        for (auto& [a, t] : targets) { inst->keep.push_back (t->jit); inst->keep.push_back (t->sdramMem); if (! t->threads.empty()) { t->keep.push_back (inst->jit); t->keep.push_back (inst->sdramMem); } }
        {
            const auto code = def->declaration + def->init + def->krate + def->srate; if (code.contains ("SW1_PIN")) inst->pins.push_back ({ 16 + 5, 0 }); if (code.contains ("SW2_PIN")) inst->pins.push_back ({ 10, 0 });
            auto m = def->midi; for (auto& a : def->attribs) if (a.kind == "combo" && m.contains ("attr_" + a.name)) { const int i = a.menu.indexOf (n.attribs.count (a.name) ? n.attribs.at (a.name) : a.defaultValue); m << a.cvalues[juce::jmax (0, i)]; }
            if (! m.contains ("MIDI_DEVICE_USB_DEVICE") && ! m.contains ("MIDI_DEVICE_OMNI")) inst->midiDevice = m.contains ("MIDI_DEVICE_USB_HOST") ? 3 : m.contains ("MIDI_DEVICE_DIN") ? 1 : 0;
        }
        for (auto& [pin, mode] : inst->pins) AtomicRef<uint8_t> (io.pinMode[pin]).store ((uint8_t) mode, std::memory_order_relaxed);
        inst->dispose = reinterpret_cast<void (*)()> (inst->jit->symbol ("plx_dispose"));
    }
    // knob values, with overrides coming from "show on parent" controls
    for (size_t i = 0; i < def->params.size(); ++i)
    {
        auto& p = def->params[i]; double v = n.params.count (p.name) ? n.params.at (p.name) : p.defaultValue; String nm = p.name; const NodeDoc* cur = &n; size_t count = def->params.size();
        for (Ctx* at = &c; at && at->self && cur->onParent.count (nm); at = at->parent)
        {
            const auto up = count == 1 ? cur->name : cur->name + ":" + nm;
            if (auto it = at->self->params.find (up); it != at->self->params.end()) v = it->second;
            cur = at->self; nm = up; count = 2;
        }
        inst->set (i, curveOf (p), v);
    }
    return building[key] = inst;
}

std::unique_ptr<Plan> Engine::buildPlan (Ctx& c)
{
    alignas (16) static int32_t zeros[16] {}; static const char* emptyString[2] { "", "" };
    auto plan = std::make_unique<Plan>();
    std::vector<const NodeDoc*> order; for (auto& n : c.doc.nodes) if (n.kind != NodeDoc::Comment) order.push_back (&n);
    std::stable_sort (order.begin(), order.end(), [] (auto* a, auto* b) { return a->y != b->y ? a->y < b->y : a->x < b->x; });   // Axoloti executes top to bottom

    struct Built { std::vector<PortDef> in, out; std::vector<void*> outPtr; size_t step; };
    std::map<String, Built> built;
    for (auto* n : order)
    {
        Step s; Built b;
        if (auto sub = subPatchOf (*n, c.doc))
        {
            b.in = subPorts (*sub, true); b.out = subPorts (*sub, false); s.mode = sub->mode; s.channel = sub->midiChannel - 1;
            const bool isPoly = sub->mode.startsWith ("poly"); int voices = 1;
            if (isPoly) { voices = juce::jlimit (1, 16, n->attribs.count ("poly") ? n->attribs.at ("poly").getIntValue() : 1);
                          auto& st = polyBuilding[c.path + n->name]; if (auto it = polyCache.find (c.path + n->name); it != polyCache.end()) st = it->second; else st = std::make_shared<PolyState>(); s.poly = st; }
            for (auto& p : b.in)  s.in.push_back  ({ p.type, {} });
            for (auto& p : b.out) s.out.push_back ({ p.type, {} });
            for (int v = 0; v < voices; ++v)
            {
                Ctx k { *sub, &c, c.path + n->name + "/", isPoly ? c.voice * 16 + v : c.voice, voices }; k.self = n; k.trusted = c.trusted || verifiedDocs.count (sub.get()) > 0;
                s.voices.push_back (buildPlan (k));
                auto addr = [&] (const String& name, const char* var) -> void* { auto it = building.find (k.path + name + "#" + String (k.voice)); return it == building.end() ? nullptr : it->second->jit->symbol (var); };
                for (size_t i = 0; i < b.in.size();  ++i) s.in[i].perVoice.push_back  (addr (b.in[i].name,  "_inlet"));
                for (size_t i = 0; i < b.out.size(); ++i) s.out[i].perVoice.push_back (addr (b.out[i].name, "_outlet"));
            }
            plan->storage.emplace_back (new Instance::Slot[b.out.size() + 8]);
            for (size_t i = 0; i < b.out.size(); ++i) if (b.out[i].type == PortType::String) std::memcpy (plan->storage.back()[i].v, emptyString, sizeof (void*));
            for (size_t i = 0; i < b.out.size(); ++i) b.outPtr.push_back (plan->storage.back()[i].v);
        }
        else if (auto inst = instantiate (c, *n))
        {
            s.inst = inst; b.in = inst->def->inlets; b.out = inst->def->outlets;
            for (size_t i = 0; i < b.out.size(); ++i) b.outPtr.push_back (inst->outlets[i].v);
        }
        else continue;
        for (auto& p : b.in) s.ports.push_back (p.type == PortType::String ? (void*) emptyString : (void*) zeros);
        s.ports.insert (s.ports.end(), b.outPtr.begin(), b.outPtr.end());
        b.step = plan->steps.size(); plan->steps.push_back (std::move (s)); built[n->name] = std::move (b);
    }
    auto index = [] (const std::vector<PortDef>& v, const String& n) { for (size_t i = 0; i < v.size(); ++i) if (v[i].name == n) return (int) i; return -1; };
    for (auto& w : c.doc.wires)
    {
        auto a = built.find (w.srcNode), b = built.find (w.dstNode); if (a == built.end() || b == built.end()) continue;   // the broken module already has an error
        const int o = index (a->second.out, w.outlet), i = index (b->second.in, w.inlet);
        if (o < 0 || i < 0) { report.errors.emplace (c.path + w.dstNode, "cable " + w.srcNode + ":" + w.outlet + " -> " + w.dstNode + ":" + w.inlet + " has no matching port"); continue; }
        auto from = a->second.out[(size_t) o].type, to = b->second.in[(size_t) i].type; auto* src = a->second.outPtr[(size_t) o]; auto& step = plan->steps[b->second.step];
        if (from == to || (from == PortType::Buffer && to == PortType::Frac)) { step.ports[(size_t) i] = src; continue; }
        if (from == PortType::String || to == PortType::String) { report.errors.emplace (c.path + w.dstNode, "cannot connect text and numeric ports"); continue; }
        plan->storage.emplace_back (new Instance::Slot[1]); auto* slot = plan->storage.back().get();
        step.convs.push_back ({ from, to, src, slot }); step.ports[(size_t) i] = slot->v;
    }
    return plan;
}

Engine::Report Engine::build (std::shared_ptr<const PatchDoc> doc)
{
    const auto t = juce::Time::getMillisecondCounterHiRes();
    report = {}; building.clear(); polyBuilding.clear();
    Ctx root { *doc, nullptr, {} };
    jobs.clear(); subDocs.clear(); verifiedDocs.clear();
    { Ctx scan { *doc, nullptr, {} }; collectJobs (scan); }
    compileJobs();
    auto plan = buildPlan (root);
    jobs.clear(); subDocs.clear(); verifiedDocs.clear();
    { const juce::ScopedLock sl (liveLock); cache.swap (building); polyCache.swap (polyBuilding); }
    for (auto& [k, i] : building) if (auto it = cache.find (k); it == cache.end() || it->second != i) i->retired->store (true);
    if (! usesDisplay()) for (auto& o : io.oled) if (o.isOn()) o.reset();
    for (auto& [k, i] : cache) if (! *i->live) plan->starts.push_back (i->live);
    delete pending.exchange (plan.release());        // a plan the audio thread never picked up
    building.clear(); polyBuilding.clear();
    report.ms = juce::Time::getMillisecondCounterHiRes() - t;
    return report;
}

void Engine::collectGarbage() { delete retired.exchange (nullptr); }

void Engine::adoptPending()
{
    if (retired.load (std::memory_order_acquire) != nullptr) return;   // wait until the old one is collected: never free here
    if (auto* p = pending.exchange (nullptr)) { retired.store (current, std::memory_order_release); current = p; for (auto& l : p->starts) l->store (true, std::memory_order_release); }
}

void Engine::setParam (const String& path, const String& param, double value)
{
    const juce::ScopedLock sl (liveLock);
    for (auto it = cache.lower_bound (path + "#"); it != cache.end() && it->first.startsWith (path + "#"); ++it)
    {
        auto& ps = it->second->def->params;
        for (size_t i = 0; i < ps.size(); ++i) if (ps[i].name == param) it->second->set (i, curveOf (ps[i]), value);
    }
}

std::vector<Engine::Change> Engine::takeChanges()
{
    const juce::ScopedLock sl (liveLock); std::vector<Change> r; String done;
    for (auto& [key, inst] : cache)
    {
        const auto n = inst->def->params.size(); if (inst->dirty.empty() || AtomicRef<int32_t> (inst->dirty[n]).exchange (0) == 0) continue;
        for (size_t i = 0; i < n; ++i) if (AtomicRef<int32_t> (inst->dirty[i]).exchange (0)) { auto& p = inst->def->params[i]; const auto v = AtomicRef<int32_t> (inst->raw[i]).load(); r.push_back ({ key.upToLastOccurrenceOf ("#", false, false), p.name, curveOf (p) == ParamCurve::Integer ? (double) v : v / 2097152.0 }); }
    }
    return r;
}
std::map<int, PinRole> Engine::usedPins() const { const juce::ScopedLock sl (liveLock); std::map<int, PinRole> r; for (auto& [k, i] : cache) for (auto& [pin, mode] : i->pins) if (auto role = pinRole (mode); role != PinRole::None) r.emplace (pin, role); return r; }

bool Engine::usesDisplay() const { const juce::ScopedLock sl (liveLock); for (auto& [k, i] : cache) if (i->source.find ("i2cMasterTransmit", i->source.find ("#line 1 \"declaration\"")) != std::string::npos) return true; return false; }
bool Engine::usesHostPort() const { const juce::ScopedLock sl (liveLock); for (auto& [k, i] : cache) if (i->midiDevice == 3) return true; return false; }

std::vector<std::shared_ptr<Instance>> Engine::instancesAt (const String& path) const
{
    const juce::ScopedLock sl (liveLock); std::vector<std::shared_ptr<Instance>> r;
    for (auto it = cache.lower_bound (path + "#"); it != cache.end() && it->first.startsWith (path + "#"); ++it) r.push_back (it->second);
    return r;
}

bool Engine::readDisplay (const String& path, int d, int32_t* dest, int words) const
{
    const juce::ScopedLock sl (liveLock);
    auto it = cache.find (path + "#0"); if (it == cache.end() || d >= (int) it->second->displayPtrs.size()) return false;
    std::memcpy (dest, it->second->displayPtrs[(size_t) d], sizeof (int32_t) * (size_t) juce::jmin (words, it->second->displaySizes[(size_t) d])); return true;
}

struct Engine::ContextScope
{
    HostContext saved = HostContext::current;
    ContextScope (Engine& e) { HostContext c; c.cycles = e.cycles; c.midiOut = &e.midiOut; c.internalMidiTarget = &e; c.internalMidi = [] (void* t, int d, int p, int a, int b, int c) { auto* en = static_cast<Engine*> (t); static thread_local int depth = 0;
                                   if (en->current && depth < 4) { ++depth; en->current->midi (d, p, (uint8_t) a, (uint8_t) b, (uint8_t) c); --depth; } }; HostContext::current = c; }
    ~ContextScope() { HostContext::current = saved; }
};

void Engine::midiIn (uint8_t a, uint8_t b, uint8_t c) { adoptPending(); if (current) { ContextScope s (*this); current->midi (2, 1, a, b, c); } }

void Engine::processBlock (const float* inL, const float* inR, float* outL, float* outR, const float (*cvIn)[blockSize], float (*cvOut)[blockSize])
{
    adoptPending();
    constexpr float fs = 134217728.0f;    // Q27
    for (int i = 0; i < blockSize; ++i)
    {
        io.inL[i] = inL ? (int32_t) (juce::jlimit (-1.0f, 0.99999f, inL[i]) * fs) : 0; io.inR[i] = inR ? (int32_t) (juce::jlimit (-1.0f, 0.99999f, inR[i]) * fs) : 0;
        io.outL[i] = io.outR[i] = 0;
    }
    std::memset (io.cvOut, 0, sizeof io.cvOut);
    if (cvIn) for (int c = 0; c < 8; ++c) for (int i = 0; i < blockSize; ++i) io.cvIn[c * blockSize + i] = (int32_t) (juce::jlimit (-1.0f, 0.99999f, cvIn[c][i]) * fs);
    if (current) { ContextScope s (*this); current->process(); }
    cycles->fetch_add (1, std::memory_order_release); io.burst = juce::jmax (blockSize, io.burst - blockSize);
    if (cvOut) for (int c = 0; c < 8; ++c) for (int i = 0; i < blockSize; ++i) cvOut[c][i] = (float) __SSAT (io.cvOut[c * blockSize + i], 28) / fs;
    for (int i = 0; i < blockSize; ++i) { outL[i] = (float) __SSAT (io.outL[i], 28) / fs; outR[i] = (float) __SSAT (io.outR[i], 28) / fs; }
}
