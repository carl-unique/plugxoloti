#include "Braids.h"
#include "Mutable.h"
#include "Runtime.h"
#include <cstdarg>
#include <cstdio>
#include "CvBus.h"
#include "AudioLink.h"
#include "HostOS.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <string>
#include <cstdlib>
#include <cstring>
#include <mutex>
extern "C" {
#include "axoloti_math.h"
#include "axoloti_oscs.h"
typedef struct { int32_t s[4]; } PlxBq; typedef struct { int32_t c[5]; } PlxBqC;
void plx_biquad_clearstate (PlxBq*); void plx_biquad_dsp (PlxBq*, PlxBqC*, const int32_t*, int32_t*);
void plx_biquad_lp_coefs (PlxBqC*, uint32_t, uint32_t); void plx_biquad_bp_coefs (PlxBqC*, uint32_t, uint32_t); void plx_biquad_hp_coefs (PlxBqC*, uint32_t, uint32_t);
void init_filter_biquad_A (PlxBq*); void f_filter_biquad_A (PlxBq*, const int32_t*, int32_t*, uint32_t, uint32_t);
}
#undef SINE2TINTERP
#undef MTOF

thread_local HostContext HostContext::current;

void* SdramPool::alloc (size_t n)
{
    n = (n + 15) & ~size_t (15);
    if (used + n > limit) return nullptr;
    // The board has one big memory: reading or writing beyond a block does no harm there. Untouched pages of a big block cost only addresses.
    const bool large = blocks.size() < 8; const size_t before = large ? 256 << 10 : 4096, after = large ? 2 << 20 : 65536;
    auto* p = static_cast<char*> (std::calloc (1, before + n + after)); if (! p) return nullptr;
    blocks.emplace_back (p); used += n;
    return p + before;
}

namespace
{
SdramPool& pool() { static SdramPool fallback; return HostContext::current.sdram ? *HostContext::current.sdram : fallback; }
void* sdramMalloc (uint64_t n) { return pool().alloc ((size_t) n); }
void  sdramFree (void*) {}
int32_t sdramGetFree() { return (int32_t) (SdramPool::limit - pool().used); }
void logText (const char*, ...) {}
void midiPush (uint8_t a, uint8_t b, uint8_t c, int n)
{
    if (auto* q = HostContext::current.midiOut; q && q->size() < q->capacity()) q->push_back ({ { a, b, c }, n });
}
void midiInternal (int d, int p, int a, int b, int c) { auto& h = HostContext::current; if (h.internalMidi) h.internalMidi (h.internalMidiTarget, d, p, a, b, c); }
void midi1 (int, int, int a) { midiPush ((uint8_t) a, 0, 0, 1); }
void midi2 (int, int, int a, int b) { midiPush ((uint8_t) a, (uint8_t) b, 0, 2); }
void midi3 (int, int, int a, int b, int c) { midiPush ((uint8_t) a, (uint8_t) b, (uint8_t) c, 3); }
}

void initRuntimeTables() { static std::once_flag f; std::call_once (f, axoloti_math_init); }

static int printText (char* b, size_t n, const char* f, ...) { va_list a; va_start (a, f); const int r = std::vsnprintf (b, n, f, a); va_end (a); return r; }
// Text functions that accept an unconnected or missing text, like the board, where address 0 can be read.
static char* copyText (uint64_t room, char* d, const char* s) { if (! d || room == 0) return d; if (! s) s = ""; const auto n = std::min<size_t> (std::strlen (s), (size_t) room - 1); std::memmove (d, s, n); d[n] = 0; return d; }
static char* addText (uint64_t room, char* d, const char* s) { if (! d || room == 0) return d; const auto used = std::min<size_t> (strnlen (d, (size_t) room), (size_t) room - 1); copyText (room - used, d + used, s == d ? std::string (s).c_str() : s); return d; }
std::unordered_map<std::string, void*> runtimeSymbols (AudioIO& io)
{
    using F1 = float (*) (float); using F2 = float (*) (float, float); using D1 = double (*) (double); using D2 = double (*) (double, double);
    std::unordered_map<std::string, void*> m;
   #define F(n) m[#n] = (void*) static_cast<F1> (::n);
   #define G(n) m[#n] = (void*) static_cast<F2> (::n);
   #define D(n) m[#n] = (void*) static_cast<D1> (std::n);
   #define S(n) m[#n] = (void*) n;
    F(sinf) F(cosf) F(tanf) F(tanhf) F(expf) F(exp2f) F(logf) F(log2f) F(log10f) F(sqrtf) F(floorf) F(ceilf) F(roundf) F(atanf) F(asinf) F(acosf)
    m["fabsf"] = (void*) +[] (float x) { return std::fabs (x); };
    G(powf) G(fmodf) G(atan2f) G(fminf) G(fmaxf)
    D(sin) D(cos) D(tan) D(tanh) D(exp) D(log) D(log2) D(sqrt) D(fabs) D(floor) D(ceil) D(round) D(atan)
    m["pow"] = (void*) static_cast<D2> (std::pow); m["fmod"] = (void*) static_cast<D2> (std::fmod);
    S(sine2t) S(windowt) S(pitcht) S(expt) S(logt) S(blept) S(arm_sin_q31) S(arm_cos_q31) S(init_filter_biquad_A) S(f_filter_biquad_A)
    S(memset) S(memcpy) S(memmove) S(memcmp)
   #undef F
   #undef G
   #undef D
   #undef S
    m["biquad_clearstate"] = (void*) plx_biquad_clearstate; m["biquad_dsp"] = (void*) plx_biquad_dsp; m["biquad_lp_coefs"] = (void*) plx_biquad_lp_coefs;
    m["biquad_bp_coefs"] = (void*) plx_biquad_bp_coefs; m["biquad_hp_coefs"] = (void*) plx_biquad_hp_coefs;
    m["sdram_malloc"] = (void*) sdramMalloc; m["sdram_free"] = (void*) sdramFree; m["sdram_get_free"] = (void*) sdramGetFree;
    m["LogTextMessage"] = (void*) logText; m["MidiSend1"] = (void*) midi1; m["MidiSend2"] = (void*) midi2; m["MidiSend3"] = (void*) midi3;
    m["AudioInputLeft"] = io.inL; m["AudioInputRight"] = io.inR; m["AudioOutputLeft"] = io.outL; m["AudioOutputRight"] = io.outR;
    m["PatchMidiInHandler"] = (void*) midiInternal; m["plx_polyIndex"] = &io.polyIndex; m["adcvalues"] = io.adc; m["PlxMacro"] = io.macro; m["CvInput"] = io.cvIn; m["CvOutput"] = io.cvOut;
    m["plx_strcpy"] = (void*) copyText; m["plx_strcat"] = (void*) addText; m["strcpy"] = (void*) +[] (char* d, const char* s) { return copyText (SIZE_MAX, d, s); }; m["strcat"] = (void*) +[] (char* d, const char* s) { return d ? (copyText (SIZE_MAX, d + std::strlen (d), s == d ? std::string (s).c_str() : s), d) : d; };
    m["strlen"] = (void*) +[] (const char* s) { return (uint64_t) (s ? std::strlen (s) : 0); }; m["strcmp"] = (void*) +[] (const char* a, const char* b) { return std::strcmp (a ? a : "", b ? b : ""); };
    m["plx_cycles"] = (void*) +[] { return (uint32_t) (uint64_t) (std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count() * 168.0e6); };       // the board runs at 168 MHz
    m["CalcCRC32"] = (void*) +[] (const uint8_t* d, uint32_t n) { uint32_t crc = 0xffffffffu; for (uint32_t i = 0; d && i < n; ++i) { crc ^= d[i]; for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u))); } return ~crc; };
    alignas (16) static char silence[65536] {}; m["plx_silence"] = silence; static const auto shortSine = [] { std::array<int16_t, 1025> t {}; for (size_t i = 0; i < t.size(); ++i) t[i] = (int16_t) (sine2t[i * 4] >> 16); return t; }(); m["sinet"] = (void*) shortSine.data();      // the smaller table of the first firmware
    Braids::addSymbols (m); Mutable::addSymbols (m); HostOS::addSymbols (m); m["PlxI2cBus"] = io.oled;
    m["plx_i2c_send"] = (void*) +[] (VirtualOled* bus, int addr, const uint8_t* d, uint64_t n) { if ((addr & 0x7e) != 0x3c || ! d || n > 4096) return -1; if (auto& r = HostContext::current.retired; r && r->load()) return 0; bus[addr & 1].receive (d, (int) n); return 0; };    // no other device answers
    m["chsnprintf"] = (void*) printText;
    m["PlxPinIn"] = io.pinIn; m["PlxPinOut"] = io.pinOut; m["PlxPinMode"] = io.pinMode; m["plx_curve"] = (void*) applyCurveRaw;
    m["plx_pin_mode"] = (void*) +[] (int pin, int mode) { auto* p = HostContext::current.pins; if (p && pin >= 0 && pin < AudioIO::numPins && p->size() < 256) p->push_back ({ pin, mode }); };    // the engine applies it, see Engine::instantiate
    m["strncpy"] = (void*) std::strncpy; m["strncmp"] = (void*) std::strncmp; m["strncat"] = (void*) std::strncat; m["atoi"] = (void*) std::atoi; m["strchr"] = (void*) static_cast<const char* (*) (const char*, int)> (std::strchr); m["strrchr"] = (void*) static_cast<const char* (*) (const char*, int)> (std::strrchr); m["strstr"] = (void*) static_cast<const char* (*) (const char*, const char*)> (std::strstr);
    m["LoadPatch"] = (void*) +[] (const char*) { return 0; }; m["LoadPatchIndexed"] = (void*) +[] (uint32_t) { return 0; }; m["LoadPatchStartSD"] = (void*) +[] { return 0; }; m["codec_clearbuffer"] = (void*) +[] {}; m["MidiSendSysEx"] = (void*) +[] (int, int, const uint8_t*, uint8_t) {};
    AudioLink::get(); m["PlxBurst"] = &io.burst;
    static const auto keep = [] (std::shared_ptr<LinkPort> p) -> LinkPort* { auto* l = HostContext::current.owned; if (! l || l->size() >= 8) return nullptr; l->push_back (p); return p.get(); };      // only while a module initialises
    m["plx_link_send_open"] = (void*) +[] (int c) { return keep (LinkPort::localSend (c)); }; m["plx_link_receive_open"] = (void*) +[] (int c, int ms) { return keep (LinkPort::localReceive (c, ms)); };
    m["plx_net_send_open"] = (void*) +[] (const char* h, int p) { return keep (LinkPort::netSend (h, p)); }; m["plx_net_receive_open"] = (void*) +[] (int p, int ms) { return keep (LinkPort::netReceive (p, ms)); };
    m["plx_link_send"] = (void*) +[] (LinkPort* p, const int32_t* l, const int32_t* r, int burst) { if (p) p->send (l, r, burst); }; m["plx_link_receive"] = (void*) +[] (LinkPort* p, int32_t* l, int32_t* r, int burst) { if (p) p->receive (l, r, burst); else for (int i = 0; i < 16; ++i) l[i] = r[i] = 0; };
    m["plx_link_state"] = (void*) +[] (LinkPort* p) { return p ? p->state() : 2; }; m["plx_link_dropouts"] = (void*) +[] (LinkPort* p) { return p ? p->dropouts() : 0; }; m["plx_link_reserve"] = (void*) +[] (LinkPort* p) { return p ? p->reserveMs() : 0; };
    CvBus::get();   // map the shared memory now, not on the audio thread
    m["plx_cv_send"] = (void*) +[] (int c, const int32_t* b) { CvBus::get().send (c, b); }; m["plx_cv_receive"] = (void*) +[] (int64_t* s, int c, int32_t* b) { CvBus::get().receive (s, c, b); };
    return m;
}
