#include "Processor.h"
#include "../engine/HostOS.h"
#include "Editor.h"
using juce::String;

// First start: creates %APPDATA%/Plugxoloti and unpacks the library there.
SharedLibrary::SharedLibrary()
{
    const auto home = Folders::home();
    for (auto& f : { home, Folders::modules(), Folders::patches(), Folders::sdCard() }) if (const auto r = f.createDirectory(); r.failed() && problem.isEmpty()) problem = r.getErrorMessage();
    const auto library = Folders::library(); if (library == home.getChildFile ("library")) if (const auto r = Bundle::get().unpack (library, Bundle::Mode::start); ! r.failed.isEmpty()) problem = String (r.failed.size()) + " files of the module library could not be written to " + library.getFullPathName() + ", for example " + r.failed[0];
    HostOS::setSdCard (Folders::sdCard()); CodeGen::libraryRoot = library; if (! Bundle::get().isEmpty()) Library::original = [library] (const juce::File& f, const juce::MemoryBlock& b) { return Bundle::get().isOriginal (library, f, b); };
    lib = load();
}
std::shared_ptr<Library> SharedLibrary::load()
{
    auto l = std::make_shared<Library>(); const auto root = Folders::library(); for (auto* n : { "plugxoloti", "factory", "ksoloti", "contrib" }) l->addFolder (root.getChildFile (n), true);
    l->addFolder (root.getChildFile ("community"), false); l->addFolder (Folders::modules(), false); l->hideUnusable (root.getChildFile ("unsupported.txt")); return l;
}
void SharedLibrary::use (std::shared_ptr<Library> l, bool tell) { { const juce::ScopedLock sl (lock); lib = std::move (l); } if (tell) sendChangeMessage(); }
SharedLibrary::~SharedLibrary() { if (worker.joinable()) worker.join(); cancelPendingUpdate(); }
bool SharedLibrary::refresh (Refresh what, Done done)
{
    if (busy) return false; if (worker.joinable()) worker.join(); busy = true; whenDone = std::move (done);
    worker = std::thread ([this, what]
    {
        report = {}; if (what != Refresh::modulesOnly) report = Bundle::get().unpack (Folders::library(), what == Refresh::repair ? Bundle::Mode::repair : Bundle::Mode::replace);
        loaded = what == Refresh::modulesOnly || report.added + report.updated > 0 ? load() : nullptr; triggerAsyncUpdate();
    });
    return true;
}
void SharedLibrary::handleAsyncUpdate() { worker.join(); busy = false; if (loaded) use (std::move (loaded)); if (auto d = std::move (whenDone)) d (report); }

static std::shared_ptr<PatchDoc> defaultPatch()
{
   #if JucePlugin_IsSynth
    const char* xml = R"(<patch-1.0><obj type="midi/in/keyb" name="keyb_1" x="28" y="42"/><obj type="osc/saw" name="saw_1" x="210" y="42"/>
      <obj type="env/adsr" name="adsr_1" x="210" y="196"><params><frac32.s.map name="a" value="-20"/><frac32.s.map name="d" value="10"/><frac32.u.map name="s" value="40"/><frac32.s.map name="r" value="4"/></params></obj>
      <obj type="filter/lp m" name="lp_1" x="420" y="250"><params><frac32.s.map name="pitch" value="22"/><frac32.u.map name="reso" value="24"/></params></obj>
      <obj type="gain/vca" name="vca_1" x="590" y="280"/><obj type="audio/out stereo" name="out_1" x="740" y="310"/><nets>
      <net><source obj="keyb_1" outlet="note"/><dest obj="saw_1" inlet="pitch"/></net><net><source obj="keyb_1" outlet="gate"/><dest obj="adsr_1" inlet="gate"/></net>
      <net><source obj="saw_1" outlet="wave"/><dest obj="lp_1" inlet="in"/></net><net><source obj="lp_1" outlet="out"/><dest obj="vca_1" inlet="a"/></net>
      <net><source obj="adsr_1" outlet="env"/><dest obj="vca_1" inlet="v"/></net><net><source obj="vca_1" outlet="o"/><dest obj="out_1" inlet="left"/><dest obj="out_1" inlet="right"/></net></nets></patch-1.0>)";
   #else
    const char* xml = R"(<patch-1.0><obj type="audio/in stereo" name="in_1" x="28" y="42"/><obj type="filter/lp m" name="lpL" x="220" y="70"><params><frac32.s.map name="pitch" value="30"/><frac32.u.map name="reso" value="20"/></params></obj>
      <obj type="filter/lp m" name="lpR" x="220" y="250"><params><frac32.s.map name="pitch" value="30"/><frac32.u.map name="reso" value="20"/></params></obj><obj type="audio/out stereo" name="out_1" x="420" y="310"/><nets>
      <net><source obj="in_1" outlet="left"/><dest obj="lpL" inlet="in"/></net><net><source obj="in_1" outlet="right"/><dest obj="lpR" inlet="in"/></net>
      <net><source obj="lpL" outlet="out"/><dest obj="out_1" inlet="left"/></net><net><source obj="lpR" outlet="out"/><dest obj="out_1" inlet="right"/></net></nets></patch-1.0>)";
   #endif
    return PatchDoc::fromXml (*juce::parseXML (String (xml)), {});
}

#ifndef PLUGXOLOTI_APP
 #define PLUGXOLOTI_APP 0
#endif
juce::AudioProcessor::BusesProperties PlugxolotiProcessor::buses()
{
    const auto st = juce::AudioChannelSet::stereo();
    auto b = BusesProperties().withInput ("Input", st, PLUGXOLOTI_APP || ! JucePlugin_IsSynth).withOutput ("Output", st, true);
    for (int i = 0; i < 4; ++i)     // stereo pairs: every DAW can route those. The "CV" prefix sets VST3's control-voltage flag.
    {
        const auto n = String (2 * i + 1) + "/" + String (2 * i + 2);
        if (! PLUGXOLOTI_APP) { b = b.withInput ("CV In " + n, st, false).withOutput ("CV Out " + n, st, false); }
    }
    return b;
}

PlugxolotiProcessor::PlugxolotiProcessor()
    : AudioProcessor (buses()),
      Thread ("patch builder", 16 << 20), engine (shared->lib)
{
    for (int i = 0; i < numMacros; ++i) addParameter (macros[i] = new MacroParam (i));
    engine.codeApproved = [t = &shared->trust] (const String& hash) { return t->approved (hash); };
    collector.reset (48000.0); doc = defaultPatch(); shared->addChangeListener (this); startThread(); changed(); startTimerHz (60);
}
PlugxolotiProcessor::~PlugxolotiProcessor()
{
    shared->removeChangeListener (this); stopTimer(); openMidiInput ({}); openMidiOutput ({}); signalThreadShouldExit(); notify(); stopThread (-1);
    delete ctlNow; delete ctlNext.exchange (nullptr); delete ctlOld.exchange (nullptr);
}

void PlugxolotiProcessor::beginEdit() { undoStack.push_back (doc->clone()); if (undoStack.size() > 100) undoStack.erase (undoStack.begin()); redoStack.clear(); }
void PlugxolotiProcessor::changed() { if (stopped) return; /* Start builds the patch as it is then */ { const juce::ScopedLock sl (queueLock); queued = doc->clone(); } notify(); }
bool PlugxolotiProcessor::undo() { if (undoStack.empty()) return false; redoStack.push_back (doc); doc = undoStack.back(); undoStack.pop_back(); changed(); documentChanged.sendChangeMessage(); return true; }
bool PlugxolotiProcessor::redo() { if (redoStack.empty()) return false; undoStack.push_back (doc); doc = redoStack.back(); redoStack.pop_back(); changed(); documentChanged.sendChangeMessage(); return true; }
void PlugxolotiProcessor::setDocument (std::shared_ptr<PatchDoc> d, const juce::File& f) { beginEdit(); doc = std::move (d); file = f; controls.clear(); if (auto x = juce::parseXML (f.getSiblingFile (f.getFileName() + ".controls"))) loadControls (*x); changed(); controlsChanged(); documentChanged.sendChangeMessage(); }

void PlugxolotiProcessor::setStopped (bool on)
{
    if (stopped.exchange (on) == on) return;
    if (on) { keyboard.reset(); { const juce::ScopedLock sl (queueLock); queued = std::make_shared<PatchDoc>(); } notify(); } else changed();
    buildFinished.sendChangeMessage();
}

bool PlugxolotiProcessor::allowed (const NodeDoc& n) const { auto d = defOf (n, *shared->lib); return ! d || ! CodeReview::needsApproval (*d, n.attribs) || shared->trust.approved (CodeReview::hashOf (*d, n.attribs)); }
void PlugxolotiProcessor::approveOwn (const NodeDoc& n)
{
    std::vector<ModuleDef::Ptr> defs; if (n.embedded) defs.push_back (n.embedded); else if (auto d = defOf (n, *shared->lib)) { for (auto& v : shared->lib->variants (d->id)) if (v == d || CodeReview::isShipped (*v)) defs.push_back (v); }     // which variant runs depends on the cables
    for (auto& d : defs) if (CodeReview::needsApproval (*d, n.attribs)) shared->trust.approve (CodeReview::hashOf (*d, n.attribs), "my own: " + n.name);
}
bool PlugxolotiProcessor::isVerifiedSub (const NodeDoc& n, const PatchDoc& owner) const { return ! n.sub && n.kind == NodeDoc::Module && owner.localSubPatch (n.type) == juce::File() && ! defOf (n, *shared->lib) && shared->lib->subPatchVerified (n.type); }
void PlugxolotiProcessor::approveAllIn (const PatchDoc& d) { for (auto& n : d.nodes) { if (n.sub) approveAllIn (*n.sub); else if (n.embedded) approveOwn (n); else if (auto m = defOf (n, *shared->lib); m && CodeReview::isShipped (*m)) approveOwn (n); } }
void PlugxolotiProcessor::setAttrib (NodeDoc& n, const AttribDef& a, const String& v)
{
    const bool own = allowed (n); n.attribs[a.name] = v; n.attribs["__akind_" + a.name] = a.kind; if (own) approveOwn (n);
}

NodeDoc* PlugxolotiProcessor::findPath (const String& path)
{
    auto parts = juce::StringArray::fromTokens (path, "/", ""); auto* p = doc.get(); NodeDoc* n = nullptr;
    for (auto& s : parts) { if (! p) return nullptr; n = p->find (s); if (! n) return nullptr; p = n->sub.get(); }
    return n;
}
ModuleDef::Ptr PlugxolotiProcessor::defOf (const NodeDoc& n, const Library& l) { return n.embedded ? n.embedded : l.find (n.type, n.uuid, n.sha); }

void PlugxolotiProcessor::run()
{
    while (! threadShouldExit())
    {
        std::shared_ptr<const PatchDoc> d; { const juce::ScopedLock sl (queueLock); d = std::move (queued); queued = nullptr; building = d != nullptr; }
        if (! d) { wait (-1); continue; }
        engine.library = shared->current(); auto r = engine.build (d);
        { const juce::ScopedLock sl (queueLock); threadReport = std::move (r); } ++builds; building = false;
    }
}

void PlugxolotiProcessor::timerCallback()
{
    engine.collectGarbage();
    if (int b = builds.load(); b != seenBuilds)
    {
        seenBuilds = b; if (! stopped) { { const juce::ScopedLock sl (queueLock); lastReport = threadReport; } pins = engine.usedPins(); hasDisplay = engine.usesDisplay(); hasHostPort = engine.usesHostPort(); } controlsChanged();  // module instances may have been replaced
        buildFinished.sendChangeMessage();
    }
    delete ctlOld.exchange (nullptr);
    for (auto& c : engine.takeChanges()) if (auto* n = findPath (c.path)) n->params[c.param] = c.value;      // knobs moved by a module (radio buttons, presets, recorders)

    // incoming MIDI: activity light and MIDI learn
    int a, n1, b, n2; learnFifo.prepareToRead (learnFifo.getNumReady(), a, n1, b, n2);
    for (int k = 0; k < n1 + n2; ++k)
    {
        const auto& d = learnData[(size_t) (k < n1 ? a + k : b + k - n1)]; midiActivity = 8; if (learning < 0) continue;
        MidiBinding m; m.channel = (d[0] & 15) + 1; m.number = d[1];
        switch (d[0] & 0xf0) { case 0xb0: m.type = MidiBinding::CC; break; case 0x90: if (d[2]) m.type = MidiBinding::Note; break; case 0xe0: m.type = MidiBinding::PitchBend; m.number = 0; break; case 0xd0: m.type = MidiBinding::Pressure; m.number = 0; break; default: break; }
        if (m.type == MidiBinding::None) continue;
        if (auto it = controls.find (learning); it != controls.end()) { it->second.midi = m; if (m.type == MidiBinding::Note && it->second.kind < Control::Button) it->second.kind = Control::Button; }
        learning = -1; controlsChanged();
    }
    learnFifo.finishedRead (n1 + n2);

    // values moved by MIDI become parameter changes the DAW can record
    const auto t = touched.exchange (0);
    for (int i = 0; i < numMacros; ++i) if (t >> i & 1) macros[i]->setValueNotifyingHost (live[i].load());
    for (auto& [i, c] : controls)
    {
        const float v = macros[i]->get(); if (v == shownMacro[i]) continue; shownMacro[i] = v;
        for (auto& tg : c.targets) for (auto& [p, q] : resolveTarget (tg.path, tg.param)) if (auto* n = findPath (p)) n->params[q] = tg.lo + v * (tg.hi - tg.lo);   // so a rebuild starts from the current value
        for (auto& tg : c.targets) if (auto* n = findPath (tg.path)) n->params[tg.param] = tg.lo + v * (tg.hi - tg.lo);
        if (c.feedback && ! (t >> i & 1) && c.midi.type != MidiBinding::None && c.midi.type != MidiBinding::PitchBend)
        {
            const auto x = (uint8_t) juce::roundToInt (v * 127.0f); const auto ch = (uint8_t) (c.midi.channel - 1); std::array<uint8_t, 3> d { (uint8_t) ((c.midi.type == MidiBinding::CC ? 0xb0 : c.midi.type == MidiBinding::Note ? 0x90 : 0xd0) | ch), c.midi.type == MidiBinding::Pressure ? x : (uint8_t) c.midi.number, x };
            int s1, c1, s2, c2; feedbackFifo.prepareToWrite (1, s1, c1, s2, c2); if (c1 + c2 > 0) { feedbackData[(size_t) (c1 ? s1 : s2)] = d; feedbackFifo.finishedWrite (1); }
        }
    }
}

// ---- controls -------------------------------------------------------------------------------------
int PlugxolotiProcessor::createControl (Control::Kind k, const String& name)
{
    for (int i = 0; i < numMacros; ++i) if (! controls.count (i)) { auto& c = controls[i]; c.kind = k; c.name = name.isEmpty() ? "Control " + String (i + 1) : name; controlsChanged(); return i; }
    return -1;
}
std::shared_ptr<PatchDoc> PlugxolotiProcessor::subDocOf (const NodeDoc& n, const PatchDoc& owner) const
{
    if (n.sub) return n.sub; if (n.kind != NodeDoc::Module) return {};
    auto f = owner.localSubPatch (n.type);
    if (! f.existsAsFile()) f = shared->lib->find (n.type, n.uuid, n.sha) ? juce::File() : shared->lib->subPatch (n.type);
    return f.existsAsFile() ? PatchDoc::load (f) : nullptr;
}
// A knob shown on a sub-patch belongs to a module inside it: follow it down.
std::vector<std::pair<String, String>> PlugxolotiProcessor::resolveTarget (const String& path, const String& param)
{
    std::vector<std::pair<String, String>> r; auto* n = findPath (path); if (! n) return r;
    if (! n->sub) { r.push_back ({ path, param }); return r; }
    for (auto& s : n->sub->nodes) for (auto& p : s.onParent)
    {
        auto d = s.sub ? nullptr : defOf (s, *shared->lib); const bool single = d && d->params.size() == 1;
        if (param == (single ? s.name : s.name + ":" + p)) for (auto& x : resolveTarget (path + "/" + s.name, p)) r.push_back (x);
    }
    return r;
}
const ParamDef* PlugxolotiProcessor::findParam (const String& path, const String& param, ModuleDef::Ptr& keep)
{
    for (auto& [p, q] : resolveTarget (path, param)) if (auto* n = findPath (p)) if ((keep = defOf (*n, *shared->lib))) for (auto& d : keep->params) if (d.name == q) return &d;
    return nullptr;
}
int PlugxolotiProcessor::controlFor (const String& path, const String& param) const { for (auto& [i, c] : controls) for (auto& t : c.targets) if (t.path == path && t.param == param) return i; return -1; }
void PlugxolotiProcessor::removeTarget (const String& path, const String& param) { for (auto& [i, c] : controls) std::erase_if (c.targets, [&] (auto& t) { return t.path == path && t.param == param; }); controlsChanged(); }
float PlugxolotiProcessor::pinValue (int p) const { return std::atomic_ref<float> (const_cast<Engine&> (engine).hardware().pinIn[p]).load (std::memory_order_relaxed); }
void PlugxolotiProcessor::setPin (int p, float v) { std::atomic_ref<float> (engine.hardware().pinIn[p]).store (juce::jlimit (0.0f, 1.0f, v), std::memory_order_relaxed); }
bool PlugxolotiProcessor::lamp (int p) const { return std::atomic_ref<uint8_t> (const_cast<Engine&> (engine).hardware().pinOut[p]).load (std::memory_order_relaxed) != 0; }
void PlugxolotiProcessor::addTarget (int m, const String& path, const String& param)
{
    if (path == "pin")
    {
        auto it = controls.find (m); if (it == controls.end()) return; for (auto& [i, c] : controls) std::erase_if (c.targets, [&] (auto& t) { return t.path == path && t.param == param; });
        if (it->second.targets.empty()) { macros[m]->setValueNotifyingHost (pinValue (pinNumber (param))); live[m] = macros[m]->get(); } it->second.targets.push_back ({ path, param, 0.0, 1.0 }); controlsChanged(); return;
    }
    auto it = controls.find (m); if (it == controls.end()) return; ModuleDef::Ptr keep; auto* d = findParam (path, param, keep); if (! d) return;
    for (auto& [i, c] : controls) std::erase_if (c.targets, [&] (auto& t) { return t.path == path && t.param == param; });
    ControlTarget t { path, param, d->isFrac() ? (d->isSigned() ? -64.0 : 0.0) : (double) d->minValue, d->isFrac() ? 64.0 : d->type.startsWith ("bool") ? 1.0 : d->maxValue > d->minValue ? (double) d->maxValue : 127.0 };
    if (it->second.targets.empty())   // the first target sets the control's position, so nothing jumps
    { auto* n = findPath (path); const double v = n && n->params.count (param) ? n->params[param] : d->defaultValue; macros[m]->setValueNotifyingHost ((float) juce::jlimit (0.0, 1.0, (v - t.lo) / (t.hi - t.lo))); live[m] = macros[m]->get(); }
    it->second.targets.push_back (t); controlsChanged();
}
void PlugxolotiProcessor::setControl (int m, float v, bool gesture) { if (m < 0 || m >= numMacros) return; if (gesture) macros[m]->beginChangeGesture(); macros[m]->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v)); if (gesture) macros[m]->endChangeGesture(); }
void PlugxolotiProcessor::renamePath (const String& a, const String& b) { for (auto& [i, c] : controls) for (auto& t : c.targets) if (t.path == a) t.path = b; else if (t.path.startsWith (a + "/")) t.path = b + t.path.substring (a.length()); controlsChanged(); }
void PlugxolotiProcessor::controlsChanged()
{
    auto plan = std::make_unique<ControlPlan>();
    for (auto& [i, c] : controls)
    {
        if (c.midi.type != MidiBinding::None) plan->binds.push_back ({ i, c.midi, c.kind });
        for (auto& t : c.targets) if (t.path == "pin") plan->targets.push_back ({ i, nullptr, pinNumber (t.param), ParamCurve::Integer, false, t.lo, t.hi });
        for (auto& t : c.targets) for (auto& [p, q] : resolveTarget (t.path, t.param)) for (auto& inst : engine.instancesAt (p))
            for (size_t k = 0; k < inst->def->params.size(); ++k) if (auto& d = inst->def->params[k]; d.name == q) plan->targets.push_back ({ i, inst, (int) k, curveOf (d), ! d.isFrac(), t.lo, t.hi });
    }
    delete ctlOld.exchange (nullptr); delete ctlNext.exchange (plan.release());
    bool renamed = false; for (int i = 0; i < numMacros; ++i) renamed |= macros[i]->setLabel (controls.count (i) ? controls[i].name : String());
    if (renamed) updateHostDisplay (ChangeDetails().withParameterInfoChanged (true));
    controlsBroadcast.sendChangeMessage();
}
bool PlugxolotiProcessor::controlMidi (const uint8_t* d, int n)     // audio thread; true if the message was used up
{
    int s1, c1, s2, c2; learnFifo.prepareToWrite (1, s1, c1, s2, c2);
    if (c1 + c2 > 0) { learnData[(size_t) (c1 ? s1 : s2)] = { d[0], n > 1 ? d[1] : (uint8_t) 0, n > 2 ? d[2] : (uint8_t) 0 }; learnFifo.finishedWrite (1); }
    if (! ctlNow) return false; bool used = false; const int ty = d[0] & 0xf0, ch = (d[0] & 15) + 1;
    for (auto& b : ctlNow->binds)
    {
        if (b.midi.channel != ch) continue; float v = -1;
        if      (b.midi.type == MidiBinding::CC && ty == 0xb0 && n > 2 && d[1] == b.midi.number) v = d[2] / 127.0f;
        else if (b.midi.type == MidiBinding::PitchBend && ty == 0xe0 && n > 2) v = (float) (d[1] | d[2] << 7) / 16383.0f;
        else if (b.midi.type == MidiBinding::Pressure && ty == 0xd0 && n > 1) v = d[1] / 127.0f;
        else if (b.midi.type == MidiBinding::Note && (ty == 0x90 || ty == 0x80) && n > 2 && d[1] == b.midi.number)
        {
            used = true; const bool on = ty == 0x90 && d[2] > 0;
            if (b.kind == Control::Toggle) { if (! on) continue; v = live[b.macro].load() > 0.5f ? 0.0f : 1.0f; } else v = on ? 1.0f : 0.0f;
        }
        if (v >= 0) { live[b.macro].store (v); touched.fetch_or (1ull << b.macro); }
    }
    return used;
}
void PlugxolotiProcessor::saveControls (juce::XmlElement& x) const
{
    for (auto& [p, role] : pins) if (role == PinRole::Analog || role == PinRole::Button) if (const float v = pinValue (p); v > 0) { auto* e = x.createNewChildElement ("PIN"); e->setAttribute ("name", pinName (p)); e->setAttribute ("value", v); }
    for (auto& [i, c] : controls)
    {
        auto* e = x.createNewChildElement ("CONTROL"); e->setAttribute ("index", i); e->setAttribute ("kind", (int) c.kind); e->setAttribute ("name", c.name); e->setAttribute ("value", macros[i]->get()); e->setAttribute ("feedback", c.feedback);
        if (c.midi.type != MidiBinding::None) { e->setAttribute ("midiType", (int) c.midi.type); e->setAttribute ("midiChannel", c.midi.channel); e->setAttribute ("midiNumber", c.midi.number); }
        for (auto& t : c.targets) { auto* q = e->createNewChildElement ("TARGET"); q->setAttribute ("path", t.path); q->setAttribute ("param", t.param); q->setAttribute ("lo", t.lo); q->setAttribute ("hi", t.hi); }
    }
}
void PlugxolotiProcessor::loadControls (const juce::XmlElement& x)
{
    controls.clear(); for (auto* e : x.getChildWithTagNameIterator ("PIN")) if (const int p = pinNumber (e->getStringAttribute ("name")); p >= 0) setPin (p, (float) e->getDoubleAttribute ("value"));
    for (auto* e : x.getChildWithTagNameIterator ("CONTROL"))
    {
        const int i = e->getIntAttribute ("index", -1); if (i < 0 || i >= numMacros) continue; auto& c = controls[i];
        c.kind = (Control::Kind) juce::jlimit (0, 3, e->getIntAttribute ("kind")); c.name = e->getStringAttribute ("name"); c.feedback = e->getBoolAttribute ("feedback", true);
        c.midi = { (MidiBinding::Type) juce::jlimit (0, 4, e->getIntAttribute ("midiType")), juce::jlimit (1, 16, e->getIntAttribute ("midiChannel", 1)), juce::jlimit (0, 127, e->getIntAttribute ("midiNumber")) };
        for (auto* q : e->getChildWithTagNameIterator ("TARGET")) c.targets.push_back ({ q->getStringAttribute ("path"), q->getStringAttribute ("param"), q->getDoubleAttribute ("lo"), q->getDoubleAttribute ("hi", 64.0) });
        macros[i]->setValueNotifyingHost ((float) juce::jlimit (0.0, 1.0, e->getDoubleAttribute ("value")));
    }
}
// Axoloti's own editor rejects unknown data in .axp files, so controls live in a file next to the patch.
void PlugxolotiProcessor::saveControlsBeside (const juce::File& f) const
{
    auto side = f.getSiblingFile (f.getFileName() + ".controls"); if (controls.empty() && ! side.existsAsFile()) return;
    juce::XmlElement x ("CONTROLS"); saveControls (x); x.writeTo (side);
}
String PlugxolotiProcessor::openMidiInput (const String& id)
{
    collecting = false; if (midiInDev) midiInDev->stop(); midiInDev = nullptr; midiInId = {}; if (id.isEmpty()) return {};
    collector.reset (getSampleRate() > 0 ? getSampleRate() : 48000.0); midiInDev = juce::MidiInput::openDevice (id, &collector);
    if (! midiInDev) return "Could not open this MIDI input. Your DAW or another program may be using it.";
    midiInDev->start(); midiInId = id; collecting = true; return {};
}
String PlugxolotiProcessor::openMidiOutput (const String& id)
{
    std::unique_ptr<juce::MidiOutput> d; if (id.isNotEmpty()) d = juce::MidiOutput::openDevice (id);
    { const juce::SpinLock::ScopedLockType sl (midiOutLock); midiOutDev.swap (d); } midiOutId = midiOutDev ? id : String();
    return id.isNotEmpty() && ! midiOutDev ? "Could not open this MIDI output. Another program may be using it." : String();
}

bool PlugxolotiProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto ok = [] (const juce::AudioChannelSet& s) { return s == juce::AudioChannelSet::stereo() || s == juce::AudioChannelSet::mono(); };
    for (auto* bs : { &l.inputBuses, &l.outputBuses }) for (int i = 1; i < bs->size(); ++i) if (! (*bs)[i].isDisabled() && ! ok ((*bs)[i])) return false;   // CV pairs
    return ok (l.getMainOutputChannelSet()) && (l.getMainInputChannelSet().isDisabled() || ok (l.getMainInputChannelSet()));
}

void PlugxolotiProcessor::prepareToPlay (double sr, int block)
{
    hostRate = sr; const bool native = std::abs (sr - Engine::sampleRate) < 0.5;
    activeCh = 2; for (bool in : { true, false }) for (int i = 1; i < getBusCount (in); ++i) if (getBus (in, i)->isEnabled()) activeCh = numCh;
    up.channels = down.channels = activeCh; juce::zeromem (inBlock, sizeof inBlock);
    up.prepare (sr, Engine::sampleRate); down.prepare (Engine::sampleRate, sr);
    const double ratio = sr / Engine::sampleRate; prime = native ? 16 : (int) std::ceil (17.0 * ratio) + 3;
    const auto size = (size_t) juce::nextPowerOfTwo (juce::jmax (4096, block * 4)); for (auto& f : fifo) f.assign (size, 0.0f);
    collector.reset (sr); extraMidi.ensureSize (4096);
    fifoMask = size - 1; primeOutput();
    setLatencySamples (native ? prime : prime + (int) std::lround (Resampler::latencyInInputSamples * (1.0 + ratio)));
}

void PlugxolotiProcessor::primeOutput()     // forget all sound that is still on its way out
{
    for (auto& f : fifo) std::fill (f.begin(), f.end(), 0.0f); up.clear(); down.clear(); fifoRead = 0; fifoWrite = (size_t) prime; fill = 0; juce::zeromem (inBlock, sizeof inBlock); juce::zeromem (outBlock, sizeof outBlock);
}

void PlugxolotiProcessor::runBlock()
{
    const bool cv = activeCh > 2;
    auto& hw = engine.hardware();
    for (int i = 0; i < numMacros; ++i) hw.macro[i] = (int32_t) (live[i].load (std::memory_order_relaxed) * 134217727.0);
    if (ctlNow) for (auto& t : ctlNow->targets)
    {
        const double v = t.lo + live[t.macro].load (std::memory_order_relaxed) * (t.hi - t.lo);
        if (t.inst) t.inst->set ((size_t) t.index, t.curve, t.stepped ? std::floor (v + 0.5) : v); else setPin (t.index, (float) v);
    }
    for (int i = 0; i < 16; ++i) hw.adc[i] = (uint16_t) (pinValue (adcToPin (i)) * 4095.0f);
    engine.processBlock (inBlock[0], inBlock[1], outBlock[0], outBlock[1], cv ? inBlock + 2 : nullptr, cv ? outBlock + 2 : nullptr); fill = 0;
    auto emit = [this] (const float* f) { for (int c = 0; c < activeCh; ++c) fifo[c][fifoWrite & fifoMask] = f[c]; ++fifoWrite; };
    for (int i = 0; i < 16; ++i)
    {
        float f[numCh]; for (int c = 0; c < activeCh; ++c) f[c] = outBlock[c][i];
        if (std::abs (hostRate - Engine::sampleRate) < 0.5) emit (f); else down.push (f, emit);
    }
}

void PlugxolotiProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd; const auto t0 = juce::Time::getHighResolutionTicks(); const int n = buf.getNumSamples(); if (fifo[0].empty()) return;
    if (collecting) { extraMidi.clear(); collector.removeNextBlockOfMessages (extraMidi, n); midi.addEvents (extraMidi, 0, n, 0); }
    if (ctlOld.load (std::memory_order_acquire) == nullptr) if (auto* p = ctlNext.exchange (nullptr)) { ctlOld.store (ctlNow, std::memory_order_release); ctlNow = p; }   // before this buffer's MIDI
    if (stopped.load (std::memory_order_acquire))
    {
        buf.clear(); midi.clear(); engine.midiOut.clear(); engine.adoptPending(); wasPlaying = false; cpu.store (0);      // no module runs; taking over the empty patch lets the old one be unloaded
        if (! silenced)
        {
            silenced = true; primeOutput(); for (int ch = 1; ch <= 16; ++ch) { midi.addEvent (juce::MidiMessage::allNotesOff (ch), 0); midi.addEvent (juce::MidiMessage::allSoundOff (ch), 0); }
            const juce::SpinLock::ScopedTryLockType tl (midiOutLock); if (tl.isLocked() && midiOutDev) midiOutDev->sendBlockOfMessagesNow (midi);
        }
        return;
    }
    silenced = false; keyboard.processNextMidiBuffer (midi, 0, n, true);
    for (int i = 0; i < numMacros; ++i) if (const float v = macros[i]->get(); v != lastParam[i]) { lastParam[i] = v; live[i].store (v); }    // host automation
    engine.hardware().burst = (int) std::ceil (n * Engine::sampleRate / hostRate) + 16;
    const int ins = getMainBusNumInputChannels(), outs = getMainBusNumOutputChannels();
    // DAW transport -> MIDI clock, so sequencer modules follow the host
    double ppq = 0, perSample = 0; bool playing = false;
    if (auto* ph = getPlayHead()) if (auto p = ph->getPosition()) { playing = p->getIsPlaying(); ppq = p->getPpqPosition().orFallback (0.0); perSample = p->getBpm().orFallback (120.0) / 60.0 / hostRate * 24.0; }
    if (playing != wasPlaying) { engine.midiIn (playing ? (ppq > 0.01 ? 0xfb : 0xfa) : 0xfc, 0, 0); if (playing) nextClock = std::ceil (ppq * 24.0); wasPlaying = playing; }
    double tick = ppq * 24.0; if (playing && std::abs (nextClock - tick) > 4.0) nextClock = std::ceil (tick);    // loop or locate

    const bool native = std::abs (hostRate - Engine::sampleRate) < 0.5; auto it = midi.cbegin(); engine.midiOut.clear();
    const float* inp[2] { ins > 0 ? buf.getReadPointer (0) : nullptr, ins > 1 ? buf.getReadPointer (1) : ins > 0 ? buf.getReadPointer (0) : nullptr };
    auto feed = [this] (const float* f) { for (int c = 0; c < activeCh; ++c) inBlock[c][fill] = f[c]; if (++fill == 16) runBlock(); };
    const float* cvI[8] {}; float* cvO[8] {};
    for (int b = 1; b <= 4; ++b)
    {
        if (b < getBusCount (true))  { auto x = getBusBuffer (buf, true, b);  for (int c = 0; c < juce::jmin (2, x.getNumChannels()); ++c) cvI[2 * (b - 1) + c] = x.getReadPointer (c); }
        if (b < getBusCount (false)) { auto x = getBusBuffer (buf, false, b); for (int c = 0; c < juce::jmin (2, x.getNumChannels()); ++c) cvO[2 * (b - 1) + c] = x.getWritePointer (c); }
    }
    for (int i = 0; i < n; ++i)
    {
        for (; it != midi.cend() && (*it).samplePosition <= i; ++it) { auto m = *it; if (m.numBytes >= 1 && m.numBytes <= 3 && m.data[0] >= 0x80 && m.data[0] != 0xf0 && ! (m.data[0] < 0xf0 && controlMidi (m.data, m.numBytes))) engine.midiIn (m.data[0], m.numBytes > 1 ? m.data[1] : 0, m.numBytes > 2 ? m.data[2] : 0); }
        if (playing) { if (tick >= nextClock) { engine.midiIn (0xf8, 0, 0); nextClock += 1.0; } tick += perSample; }
        float f[numCh] { inp[0] ? inp[0][i] : 0.0f, inp[1] ? inp[1][i] : 0.0f }; for (int c = 2; c < activeCh; ++c) f[c] = cvI[c - 2] ? cvI[c - 2][i] : 0.0f;
        if (native) feed (f); else up.push (f, feed);      // all inputs are read before outputs are written: hosts may share the buffers
        float o[numCh] {}; if (fifoRead < fifoWrite) { for (int c = 0; c < activeCh; ++c) o[c] = fifo[c][fifoRead & fifoMask]; ++fifoRead; }
        const float ol = o[0], orr = o[1]; for (int c = 2; c < activeCh; ++c) if (cvO[c - 2]) cvO[c - 2][i] = o[c];
        if (outs > 1) { buf.setSample (0, i, ol); buf.setSample (1, i, orr); } else if (outs == 1) buf.setSample (0, i, 0.5f * (ol + orr));
    }
    midi.clear(); for (auto& e : engine.midiOut) midi.addEvent (e.bytes, e.size, 0);
    { int a, n1, b, n2; feedbackFifo.prepareToRead (feedbackFifo.getNumReady(), a, n1, b, n2); for (int k = 0; k < n1 + n2; ++k) { auto& d = feedbackData[(size_t) (k < n1 ? a + k : b + k - n1)]; midi.addEvent (d.data(), (d[0] & 0xf0) == 0xd0 ? 2 : 3, 0); } feedbackFifo.finishedRead (n1 + n2); }
    if (! midi.isEmpty()) { const juce::SpinLock::ScopedTryLockType tl (midiOutLock); if (tl.isLocked() && midiOutDev) midiOutDev->sendBlockOfMessagesNow (midi); }
    const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) * hostRate / juce::jmax (1, n);
    cpu.store (cpu.load() * 0.95f + 0.05f * (float) used);
}

void PlugxolotiProcessor::getStateInformation (juce::MemoryBlock& mb)
{
    juce::XmlElement x ("PLUGXOLOTI"); x.setAttribute ("file", file.getFullPathName()); x.setAttribute ("folder", doc->folder.getFullPathName());
    for (int i = 0; i < 2; ++i) { auto& s = screens[i]; x.setAttribute ("screen" + String (i), String (s.x) + " " + String (s.y) + " " + String (s.scale) + " " + String (s.colour) + " " + String ((int) s.hidden)); }
    saveControls (x); x.setAttribute ("midiIn", midiInId); x.setAttribute ("midiOut", midiOutId);
    x.addChildElement (doc->toXml().release()); copyXmlToBinary (x, mb);
}
void PlugxolotiProcessor::setStateInformation (const void* d, int size)
{
    auto x = std::shared_ptr<juce::XmlElement> (getXmlFromBinary (d, size)); if (! x) return;
    auto* p = x->getChildByName ("patch-1.0"); if (! p) return;
    auto path = [] (const String& s) { return juce::File::isAbsolutePath (s) && ! s.startsWith ("\\\\") && ! s.startsWith ("//") ? juce::File (s) : juce::File(); };     // a project must not make us contact another computer
    auto nd = PatchDoc::fromXml (*p, path (x->getStringAttribute ("folder")));
    auto apply = [this, nd, x, f = path (x->getStringAttribute ("file")).hasFileExtension ("axp;axh;axs") ? path (x->getStringAttribute ("file")) : juce::File()] { doc = nd; for (int i = 0; i < 2; ++i) { const auto t = juce::StringArray::fromTokens (x->getStringAttribute ("screen" + String (i)), " ", {}); if (t.size() == 5) screens[i] = { t[0].getIntValue(), t[1].getIntValue(), juce::jlimit (1, 10, t[2].getIntValue()), juce::jlimit (0, 4, t[3].getIntValue()), t[4] == "1" }; } loadControls (*x); file = f; undoStack.clear(); redoStack.clear(); if (auto i = x->getStringAttribute ("midiIn"); i.isNotEmpty()) openMidiInput (i); if (auto o = x->getStringAttribute ("midiOut"); o.isNotEmpty()) openMidiOutput (o); changed(); controlsChanged(); documentChanged.sendChangeMessage(); };
    if (juce::MessageManager::existsAndIsCurrentThread()) apply();
    else juce::MessageManager::callAsync ([w = juce::WeakReference<PlugxolotiProcessor> (this), apply] { if (w) apply(); });
}
juce::AudioProcessorEditor* PlugxolotiProcessor::createEditor() { return new PlugxolotiEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PlugxolotiProcessor(); }
