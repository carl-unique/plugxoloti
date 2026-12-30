// The switches with which third_party/mutable_instruments is compiled, see CMakeLists.txt.
#define TEST
#define _USE_MATH_DEFINES
#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>
#include <vector>
#include "Mutable.h"
#include "axoloti_memory.h"
#include "mutable_resources.h"
#include "stmlib/dsp/cosine_oscillator.h"
#include "stmlib/dsp/dsp.h"
#include "elements/dsp/part.h"
#include "elements/dsp/tube.h"
#include "elements/dsp/fx/diffuser.h"
#include "clouds/dsp/granular_processor.h"
#include "warps/dsp/modulator.h"
#include "warps/dsp/vocoder.h"
#include "streams/processor.h"

// Headers that travel with modules in library/. Two authors changed the one of Rings in different ways.
namespace mutable_rings { using mutable_resources::lut_sine;
#include "../../library/factory/fx/rngs/rings_fx.h"
}
namespace mutable_rings_sss { using mutable_resources::lut_sine;
#include "../../library/contrib/sss/MI/FX/rings_fx.h"
}
namespace mutable_clouds { using mutable_resources::lut_sine;
#include "../../library/factory/fx/clds/clouds_fx.h"
}
// This one asks the board for memory when it starts; here the memory lies behind the object.
namespace mutable_warps { static thread_local void* room = nullptr; static void* sdram_malloc (size_t) { return room; }
#include "../../library/factory/fx/wrps/warps_vocoder.h"
}

namespace
{
// ---- the built-in side: an object lives in the memory of the module; before Init, or if Init got no memory, its functions do nothing ----
constexpr uint64_t ready = 0x506c78204d757421ull;
template <class T> T* object (void* m) { return *(uint64_t*) m == ready ? std::launder (reinterpret_cast<T*> ((uint64_t*) m + 1)) : nullptr; }
template <class T, class... A> void start (void* m, A... a) { auto* t = new ((uint64_t*) m + 1) T; t->Init (a...); *(uint64_t*) m = ready; }
template <class T> void startIn (void* m, uint16_t* buffer) { if (buffer != nullptr) start<T> (m, buffer); }

struct Vocoder { mutable_warps::warps_deriv::Vocoder v; float delay[mutable_warps::warps_deriv::kDelayLineSize]; void Init (float rate) { std::fill (std::begin (delay), std::end (delay), 0.0f); mutable_warps::room = delay; v.Init (rate); } };

struct Method { const char* returns; const char* name; const char* params; const char* args; void* call; };
struct Class { const char* space; const char* name; size_t bytes; const char* types; std::vector<Method> methods; };
#define CALL(T, params, body) (void*) +[] params -> void { if (auto* t = object<T> (m)) { body; } }
#define SETTER(T, f) { "void", #f, "float v", ", v", CALL (T, (void* m, float v), t->f (v)) }
#define STEREO(T) { "void", "Process", "float* l, float* r, size_t n", ", l, r, n", CALL (T, (void* m, float* l, float* r, size_t n), t->Process (l, r, n)) }
#define START(T) { "void", "Init", "uint16_t* b", ", b", (void*) startIn<T> }
#define CLEAR(T) { "void", "Clear", "", "", CALL (T, (void* m), t->Clear()) }

using RingsReverb = mutable_rings::rings_fx::Reverb; using RingsChorus = mutable_rings::rings_fx::Chorus; using RingsEnsemble = mutable_rings::rings_fx::Ensemble; using SssReverb = mutable_rings_sss::rings_fx::Reverb;
using Pitch = mutable_clouds::clouds_deriv::PitchShifter; using CloudsReverb = mutable_clouds::clouds_deriv::Reverb; using CloudsDiffuser = mutable_clouds::clouds_deriv::Diffuser; using Frame = mutable_clouds::clouds_deriv::FloatFrame;
using Granular = clouds::GranularProcessor; using Warps = warps::Modulator; using Streams = streams::Processor; using ElementsReverb = elements::Reverb; using ElementsDiffuser = elements::Diffuser; using ElementsString = elements::String; using Tube = elements::Tube; using Part = elements::Part;

// What an object hands out before Init.
template <class T> T* spare() { static T t; return &t; }

const std::vector<Class>& classes()
{
    static const std::vector<Class> all = {
        { "rings_fx", "Reverb", sizeof (SssReverb), "", { START (SssReverb), STEREO (SssReverb), SETTER (SssReverb, set_amount), SETTER (SssReverb, set_input_gain), SETTER (SssReverb, set_time), SETTER (SssReverb, set_diffusion), SETTER (SssReverb, set_lp), SETTER (SssReverb, set_hp), SETTER (SssReverb, set_modwidth), SETTER (SssReverb, set_addmod), CLEAR (SssReverb) } },
        { "rings_fx", "Reverb", sizeof (RingsReverb), "", { START (RingsReverb), STEREO (RingsReverb), SETTER (RingsReverb, set_amount), SETTER (RingsReverb, set_input_gain), SETTER (RingsReverb, set_time), SETTER (RingsReverb, set_diffusion), SETTER (RingsReverb, set_lp), CLEAR (RingsReverb) } },
        { "rings_fx", "Chorus", sizeof (RingsChorus), "", { START (RingsChorus), STEREO (RingsChorus), SETTER (RingsChorus, set_amount), SETTER (RingsChorus, set_depth) } },
        { "rings_fx", "Ensemble", sizeof (RingsEnsemble), "", { START (RingsEnsemble), STEREO (RingsEnsemble), SETTER (RingsEnsemble, set_amount), SETTER (RingsEnsemble, set_depth) } },
        { "clouds_deriv", "PitchShifter", sizeof (Pitch), "typedef struct { float l; float r; } FloatFrame;", { START (Pitch), { "void", "Process", "FloatFrame* f, size_t n", ", f, n", CALL (Pitch, (void* m, Frame* f, size_t n), t->Process (f, n)) }, SETTER (Pitch, set_ratio), SETTER (Pitch, set_size), CLEAR (Pitch) } },
        { "clouds_deriv", "Reverb", sizeof (CloudsReverb), "typedef struct { float l; float r; } FloatFrame;", { START (CloudsReverb), { "void", "Process", "FloatFrame* f, size_t n", ", f, n", CALL (CloudsReverb, (void* m, Frame* f, size_t n), t->Process (f, n)) }, SETTER (CloudsReverb, set_amount), SETTER (CloudsReverb, set_input_gain), SETTER (CloudsReverb, set_time), SETTER (CloudsReverb, set_diffusion), SETTER (CloudsReverb, set_lp) } },
        { "elements", "Reverb", sizeof (ElementsReverb), "", { START (ElementsReverb), STEREO (ElementsReverb), SETTER (ElementsReverb, set_amount), SETTER (ElementsReverb, set_input_gain), SETTER (ElementsReverb, set_time), SETTER (ElementsReverb, set_diffusion), SETTER (ElementsReverb, set_lp) } },
        { "elements", "Diffuser", sizeof (ElementsDiffuser), "", { { "void", "Init", "float* b", ", b", (void*) +[] (void* m, float* b) { if (b != nullptr) start<ElementsDiffuser> (m, b); } }, { "void", "Process", "float* b, size_t n", ", b, n", CALL (ElementsDiffuser, (void* m, float* b, size_t n), t->Process (b, n)) } } },
        { "elements", "String", sizeof (ElementsString), "", { { "void", "Init", "int dispersion", ", dispersion", (void*) +[] (void* m, int d) { start<ElementsString> (m, d != 0); } }, { "void", "Process", "float* in, float* out, float* aux, size_t n", ", in, out, aux, n", CALL (ElementsString, (void* m, float* in, float* out, float* aux, size_t n), std::fill (out, out + n, 0.0f); std::fill (aux, aux + n, 0.0f); t->Process (in, out, aux, n)) /* it adds to what is there, and the module fx/lmnts/string never clears it */ },
            SETTER (ElementsString, set_frequency), SETTER (ElementsString, set_brightness), SETTER (ElementsString, set_damping), SETTER (ElementsString, set_position), SETTER (ElementsString, set_dispersion) } },
        { "elements", "Tube", sizeof (Tube), "", { { "void", "Init", "", "", (void*) +[] (void* m) { start<Tube> (m); } }, { "void", "Process", "float frequency, float envelope, float damping, float timbre, float* b, float gain, size_t n", ", frequency, envelope, damping, timbre, b, gain, n", CALL (Tube, (void* m, float f, float e, float d, float c, float* b, float g, size_t n), t->Process (f, e, d, c, b, g, n)) } } },
        { "elements", "Part", sizeof (Part), "typedef struct { bool gate; float note; float modulation; float strength; } PerformanceState;\n#define ResonatorModel(x) (x)\nstatic inline bool loadElementsData(int n, const char* file, int16_t* to, size_t size) { return true; }\n"
            "typedef struct { float exciter_envelope_shape, exciter_bow_level, exciter_bow_timbre, exciter_blow_level, exciter_blow_meta, exciter_blow_timbre, exciter_strike_level, exciter_strike_meta, exciter_strike_timbre, exciter_signature, resonator_geometry, resonator_brightness, resonator_damping, resonator_position, resonator_modulation_frequency, resonator_modulation_offset, reverb_diffusion, reverb_lp, space, modulation_frequency; } Patch;",
            { START (Part), { "Patch*", "mutable_patch", "", "", (void*) +[] (void* m) { auto* t = object<Part> (m); return t != nullptr ? t->mutable_patch() : spare<elements::Patch>(); } }, { "void", "Seed", "uint32_t* seed, size_t n", ", seed, n", CALL (Part, (void* m, uint32_t* s, size_t n), t->Seed (s, n)) },
              { "void", "set_resonator_model", "int r", ", r", CALL (Part, (void* m, int r), t->set_resonator_model ((elements::ResonatorModel) r)) }, { "void", "set_bypass", "int b", ", b", CALL (Part, (void* m, int b), t->set_bypass (b != 0)) }, { "void", "set_easter_egg", "int b", ", b", CALL (Part, (void* m, int b), t->set_easter_egg (b != 0)) },
              { "void", "Process", "PerformanceState s, float* blow, float* strike, float* l, float* r, size_t n", ", &s, blow, strike, l, r, n", CALL (Part, (void* m, elements::PerformanceState* s, float* blow, float* strike, float* l, float* r, size_t n), t->Process (*s, blow, strike, l, r, n)) } } },
        { "clouds", "GranularProcessor", sizeof (Granular), "typedef struct { short l; short r; } ShortFrame; typedef int PlaybackMode; enum { PLAYBACK_MODE_GRANULAR, PLAYBACK_MODE_STRETCH, PLAYBACK_MODE_LOOPING_DELAY, PLAYBACK_MODE_SPECTRAL };\n"
            "typedef struct { float overlap, window_shape, stereo_spread; bool use_deterministic_seed; } ParametersGranular; typedef struct { float quantization, refresh_rate, phase_randomization, warp; } ParametersSpectral;\n"
            "typedef struct { float position, size, pitch, density, texture, dry_wet, stereo_spread, feedback, reverb; bool freeze, trigger, gate; ParametersGranular granular; ParametersSpectral spectral; } Parameters;",
            { { "void", "Init", "uint8_t* large, size_t largeBytes, uint8_t* small, size_t smallBytes", ", large, largeBytes, small, smallBytes", (void*) +[] (void* m, void* l, size_t ln, void* s, size_t sn) { if (l != nullptr && s != nullptr && sn >= 65536 && ln >= sn + 49152) start<Granular> (m, l, ln, s, sn); } },
              { "Parameters*", "mutable_parameters", "", "", (void*) +[] (void* m) { auto* t = object<Granular> (m); return t != nullptr ? t->mutable_parameters() : spare<clouds::Parameters>(); } },
              { "void", "set_playback_mode", "int v", ", v", CALL (Granular, (void* m, int v), t->set_playback_mode ((clouds::PlaybackMode) v)) }, { "void", "set_bypass", "int v", ", v", CALL (Granular, (void* m, int v), t->set_bypass (v != 0)) }, { "void", "set_silence", "int v", ", v", CALL (Granular, (void* m, int v), t->set_silence (v != 0)) },
              { "void", "set_num_channels", "int v", ", v", CALL (Granular, (void* m, int v), t->set_num_channels (v)) }, { "void", "set_low_fidelity", "int v", ", v", CALL (Granular, (void* m, int v), t->set_low_fidelity (v != 0)) }, { "void", "Prepare", "", "", CALL (Granular, (void* m), t->Prepare()) },
              { "void", "Process", "ShortFrame* in, ShortFrame* out, size_t n", ", in, out, n", CALL (Granular, (void* m, clouds::ShortFrame* in, clouds::ShortFrame* out, size_t n), t->Process (in, out, n)) } } },
        { "warps", "Modulator", sizeof (Warps), "typedef struct { short l; short r; } ShortFrame; typedef struct { float channel_drive[2]; float modulation_algorithm, modulation_parameter, frequency_shift_pot, frequency_shift_cv, phase_shift, note; int32_t carrier_shape; } Parameters;",
            { { "void", "Init", "float rate", ", rate", (void*) +[] (void* m, float r) { start<Warps> (m, r); } }, { "Parameters*", "mutable_parameters", "", "", (void*) +[] (void* m) { auto* t = object<Warps> (m); return t != nullptr ? t->mutable_parameters() : spare<warps::Parameters>(); } },
              { "void", "set_bypass", "int v", ", v", CALL (Warps, (void* m, int v), t->set_bypass (v != 0)) }, { "void", "set_easter_egg", "int v", ", v", CALL (Warps, (void* m, int v), t->set_easter_egg (v != 0)) }, { "void", "Process", "ShortFrame* in, ShortFrame* out, size_t n", ", in, out, n", CALL (Warps, (void* m, warps::ShortFrame* in, warps::ShortFrame* out, size_t n), t->Process (in, out, n)) } } },
        { "warps_deriv", "Vocoder", sizeof (Vocoder), "", { { "void", "Init", "float rate", ", rate", (void*) +[] (void* m, float r) { start<Vocoder> (m, r); } }, { "void", "set_release_time", "float v", ", v", CALL (Vocoder, (void* m, float v), t->v.set_release_time (v)) }, { "void", "set_formant_shift", "float v", ", v", CALL (Vocoder, (void* m, float v), t->v.set_formant_shift (v)) },
              { "void", "Process", "float* modulator, float* carrier, float* out, size_t n", ", modulator, carrier, out, n", CALL (Vocoder, (void* m, float* a, float* b, float* out, size_t n), t->v.Process (a, b, out, n)) } } },
        { "streams", "Processor", sizeof (Streams), "", { { "void", "Init", "int index", ", index", (void*) +[] (void* m, int i) { start<Streams> (m, (uint8_t) i); } }, { "void", "Configure", "", "", CALL (Streams, (void* m), t->Configure()) }, { "void", "set_parameter", "int i, int v", ", i, v", CALL (Streams, (void* m, int i, int v), if (i >= 0 && i < 2) t->set_parameter ((uint16_t) i, (uint16_t) v)) },
              { "void", "Process", "int16_t audio, int16_t excite, uint16_t* gain, uint16_t* frequency", ", audio, excite, gain, frequency", CALL (Streams, (void* m, int16_t a, int16_t e, uint16_t* g, uint16_t* f), t->Process (a, e, g, f)) } } },
    };
    return all;
}
bool changedBySss (const std::string& code) { for (auto* w : { "set_hp", "set_modwidth", "set_addmod" }) if (code.find (w) != std::string::npos) return true; return false; }
std::string symbol (size_t k, const Method& m) { return "plx_mutable" + std::to_string (k) + "_" + m.name; }
} // namespace

void Mutable::withoutTemplates (std::string& s)
{
    for (auto* name : { "namespace rings_fx", "namespace clouds_deriv", "namespace warps_deriv" }) if (const auto at = s.find (name); at != std::string::npos)
    { size_t i = s.find ('{', at); int depth = 0; while (i < s.size()) { if (s[i] == '{') ++depth; else if (s[i] == '}' && --depth == 0) break; ++i; } if (i < s.size()) s.erase (at, i + 1 - at); }
}
void Mutable::plainNames (std::string& s)
{
    auto word = [&s] (size_t i) { return i < s.size() && (std::isalnum ((unsigned char) s[i]) || s[i] == '_'); };
    // Names of their own for the classes: a module may have a function "Chorus" next to rings_fx::Chorus.
    for (auto& c : classes()) { const auto name = std::string (c.space) + "::" + c.name; for (size_t at = 0; (at = s.find (name, at)) != std::string::npos;) if (word (at + name.size()) || (at > 0 && word (at - 1))) at += name.size(); else s.replace (at, name.size(), std::string ("Mutable") + c.name); }
    for (auto& c : classes()) { const auto space = std::string (c.space) + "::"; for (size_t at = 0; (at = s.find (space, at)) != std::string::npos;) if (at > 0 && word (at - 1)) ++at; else s.erase (at, space.size()); }
}
bool Mutable::isUsed (const std::string& code) { for (auto& c : classes()) if (code.find (std::string (c.space) + "::" + c.name) != std::string::npos) return true; return false; }
std::string Mutable::classesFor (const std::string& code)
{
    std::string protos, o; const bool sss = changedBySss (code); size_t k = 0; std::string types;
    for (auto& c : classes())
    {
        const auto number = k++; if (code.find (std::string (c.space) + "::" + c.name) == std::string::npos || (number < 2 && (number == 0) != sss)) continue;
        if (*c.types && types != c.types) { types = c.types; o += types + "\n"; }
        std::string body; for (auto& m : c.methods)
        {
            const auto fn = symbol (number, m); std::string params = m.params; std::string native = params; if (const std::string s = "PerformanceState s"; native.compare (0, s.size(), s) == 0) native = "PerformanceState* s" + native.substr (s.size());
            protos = std::string (m.returns) + " " + fn + "(void* m" + (native.empty() ? "" : ", " + native) + ");\n"; o += protos; body += std::string (m.returns) + " " + m.name + "(" + params + ") { " + (std::strcmp (m.returns, "void") == 0 ? "" : "return ") + fn + "(memory" + m.args + "); }\n";
        }
        o += "class Mutable" + std::string (c.name) + " { uint64_t memory[" + std::to_string (2 + c.bytes / 8) + "]; public:\n" + body + "};\n";
    }
    return o;
}
void Mutable::addSymbols (std::unordered_map<std::string, void*>& m) { size_t k = 0; for (auto& c : classes()) { for (auto& f : c.methods) m[symbol (k, f)] = f.call; ++k; } }
