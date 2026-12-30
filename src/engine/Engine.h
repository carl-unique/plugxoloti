// Runs a patch. Modules are compiled once each; cables are pointers, so rewiring never compiles.
#pragma once
#include "Jit.h"
#include "Patch.h"
#include "Runtime.h"
#include "Trust.h"
#include <atomic>
#include <functional>

// std::atomic_ref, also where the standard library does not have it yet (libc++ of the Mac before version 19)
#ifdef __cpp_lib_atomic_ref
template <typename T> using AtomicRef = std::atomic_ref<T>;
#else
template <typename T> struct AtomicRef
{
    T& v; explicit AtomicRef (T& value) : v (value) {}
    T load (std::memory_order = std::memory_order_seq_cst) const { T r; __atomic_load (&v, &r, __ATOMIC_SEQ_CST); return r; }
    void store (T x, std::memory_order = std::memory_order_seq_cst) const { __atomic_store (&v, &x, __ATOMIC_SEQ_CST); }
    T exchange (T x) const { T r; __atomic_exchange (&v, &x, &r, __ATOMIC_SEQ_CST); return r; }
};
#endif

enum class ParamCurve { Integer, Signed, Unsigned, Decay, Linear, Gain16, SquareGain, Gain };
struct Instance   // one compiled module (one per voice inside polyphonic sub-patches)
{
    ~Instance();
    ModuleDef::Ptr def; std::string source; std::vector<Instance*> refs;
    AudioIO* io = nullptr; int32_t polyIndex = 0; std::shared_ptr<SdramPool> sdramMem = std::make_shared<SdramPool>(); SdramPool& sdram = *sdramMem;
    std::vector<std::shared_ptr<void>> owned;        // connections to other instances
    std::vector<std::shared_ptr<void>> keep;         // memory of modules this one points into, or whose functions its threads call. Destroyed last
    std::shared_ptr<std::atomic<bool>> retired = std::make_shared<std::atomic<bool>> (false);
    std::shared_ptr<std::atomic<bool>> live = std::make_shared<std::atomic<bool>> (false);      // set when the audio thread takes it over; its threads wait for that
    int midiDevice = 0;                              // the MIDI port this module listens to, if it insists on one
    std::shared_ptr<JitModule> jit; std::vector<std::shared_ptr<HostThread>> threads;
    void (*dsp) (void**, const int32_t*, void**) = nullptr; void (*midi) (int, int, uint8_t, uint8_t, uint8_t) = nullptr; void (*dispose)() = nullptr;
    std::vector<int32_t> raw, dirty; std::vector<std::pair<int, int>> pins;   // value before the knob curve; "the module moved this knob" flags; pins it uses
    void set (size_t param, ParamCurve, double value);                        // real-time safe
    std::vector<int32_t> params;                     // final values, written by the message thread
    struct alignas (16) Slot { int32_t v[16] {}; };
    std::unique_ptr<Slot[]> outlets;
    std::vector<int32_t> displayMemory; std::vector<int> displaySizes; std::vector<void*> displayPtrs;      // side by side in one block with space around it, as on the board: some modules write past the end of one
};

struct Plan;
struct PolyState { uint8_t note[16] {}, pressed[16] {}, chan[16] {}; uint32_t prio[16] {}, counter = 0; bool sustain = false; };
struct Step
{
    struct Conv { PortType from, to; const void* src; Instance::Slot* dst; };
    std::shared_ptr<Instance> inst; std::vector<void*> ports; std::vector<Conv> convs;
    // sub-patch
    std::vector<std::unique_ptr<Plan>> voices; std::shared_ptr<PolyState> poly; juce::String mode; int channel = 0;
    struct Bind { PortType type; std::vector<void*> perVoice; }; std::vector<Bind> in, out;
};
struct Plan { std::vector<std::shared_ptr<std::atomic<bool>>> starts; std::vector<Step> steps; std::vector<std::unique_ptr<Instance::Slot[]>> storage; void process(); void midi (int dev, int port, uint8_t, uint8_t, uint8_t); };

ParamCurve curveOf (const ParamDef&);
int32_t applyCurve (ParamCurve, double value);     // real-time safe
inline int32_t paramToFinal (const ParamDef& p, double v) { return applyCurve (curveOf (p), v); }

class Engine
{
public:
    static constexpr int blockSize = 16; static constexpr double sampleRate = 48000.0;
    struct Report { std::map<juce::String, juce::String> errors; int compiled = 0, reused = 0; double ms = 0; std::vector<CodeReview> blocked; };   // errors by node path

    Engine (std::shared_ptr<Library>);
    ~Engine();
    // Builds off the audio thread, then swaps in atomically. Needs a large stack: call from BuildThread.
    Report build (std::shared_ptr<const PatchDoc>);
    std::function<bool (const juce::String& hash)> codeApproved;            // set before the first build. Without it no code from a patch ever runs
    void adoptPending();                                                    // audio thread: switch to the newest plan (processBlock does this too)
    void setParam (const juce::String& path, const juce::String& param, double value);
    std::vector<std::shared_ptr<Instance>> instancesAt (const juce::String& path) const;    // one per voice
    struct Change { juce::String path, param; double value; };
    std::vector<Change> takeChanges();                                      // knobs moved by the modules themselves
    std::map<int, PinRole> usedPins() const; bool usesDisplay() const, usesHostPort() const;   // I2C display / the MIDI port for USB controllers
    bool readDisplay (const juce::String& path, int display, int32_t* dest, int words) const;
    void collectGarbage();     // message thread: frees plans the audio thread has finished with

    // audio thread, 48 kHz, exactly blockSize frames; full scale is +-1.0
    void processBlock (const float* inL, const float* inR, float* outL, float* outR, const float (*cvIn)[blockSize] = nullptr, float (*cvOut)[blockSize] = nullptr);
    AudioIO& hardware() { return io; }
    void midiIn (uint8_t, uint8_t, uint8_t);
    std::vector<MidiOutEvent> midiOut;
    std::shared_ptr<Library> library;
private:
    struct Ctx; std::shared_ptr<CodeReview> notApproved (const Ctx&, const NodeDoc&, const ModuleDef&) const;
    std::unique_ptr<Plan> buildPlan (Ctx&);
    std::shared_ptr<Instance> instantiate (Ctx&, const NodeDoc&);
    void collectJobs (Ctx&);                         // finds everything that needs compiling...
    void compileJobs();                              // ...and compiles it on several cores
    struct Job { std::shared_ptr<Instance> inst; juce::String name; std::string source, error; };
    std::map<juce::String, Job> jobs; std::map<const void*, std::shared_ptr<PatchDoc>> subDocs;
    std::shared_ptr<PatchDoc> subPatchOf (const NodeDoc&, const PatchDoc&); std::set<const PatchDoc*> verifiedDocs;
    CodeGen::Result codeFor (Ctx&, const NodeDoc&, const ModuleDef&, const std::map<juce::String, CodeGen::Ref>&, const juce::String& key);
    ModuleDef::Ptr resolve (Ctx&, const NodeDoc&);
    std::shared_ptr<std::atomic<uint64_t>> cycles = std::make_shared<std::atomic<uint64_t>> (0); AudioIO io; std::unordered_map<std::string, void*> symbols;
    using Cache = std::map<juce::String, std::shared_ptr<Instance>>;
    Cache cache, building; std::map<juce::String, std::shared_ptr<PolyState>> polyCache, polyBuilding;
    mutable juce::CriticalSection liveLock;    // guards cache for message-thread access; never taken by the audio thread
    Plan* current = nullptr; std::atomic<Plan*> pending { nullptr }, retired { nullptr }; Report report; unsigned seedCounter = 1;
    struct ContextScope;
};
