// Host services visible to JIT-compiled modules.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <atomic>
#include <string>
#include <unordered_map>
#include <vector>
#include "Oled.h"

struct AudioIO { alignas (16) int32_t inL[16] {}, inR[16] {}, outL[16] {}, outR[16] {}; int32_t macro[64] {}; int32_t cvIn[8 * 16] {}, cvOut[8 * 16] {}; int32_t polyIndex = 0, burst = 16; /* frames the host still wants in this callback */ static constexpr int numPins = 9 * 16; float pinIn[numPins] {}; uint8_t pinOut[numPins] {}, pinMode[numPins] {}; uint16_t adc[16] {}; /* knobs/CV inputs, 12 bit */ VirtualOled oled[2]; /* on the I2C bus at 0x3c and 0x3d */ };
struct MidiOutEvent { uint8_t bytes[3]; int size; };

// Memory handed out by sdram_malloc; owned by the module instance that asked for it.
struct SdramPool
{
    static constexpr size_t limit = 64u << 20;   // 8x the hardware's 8 MB
    struct Free { void operator() (char* p) const { std::free (p); } };
    std::vector<std::unique_ptr<char, Free>> blocks; size_t used = 0;
    void* alloc (size_t);
};

struct HostThread;
enum class PinRole { None, Analog, Button, Lamp };
inline PinRole pinRole (int mode) { switch (mode & 3) { case 3: return PinRole::Analog; case 0: return PinRole::Button; case 1: return PinRole::Lamp; default: return PinRole::None; } }
inline int adcToPin (int ch) { return ch < 8 ? ch : ch < 10 ? 16 + ch - 8 : 32 + ch - 10; }     // PA0-7, PB0-1, PC0-5
int32_t applyCurveRaw (int curve, int32_t raw);
struct HostContext   // set per thread around calls into module code
{
    SdramPool* sdram = nullptr;
    std::vector<std::shared_ptr<HostThread>>* threads = nullptr;   // set while a module initialises: threads it starts belong to it
    std::vector<std::shared_ptr<void>>* owned = nullptr;               // set while a module initialises: things that live as long as it does
    std::vector<std::pair<int, int>>* pins = nullptr;                  // set while a module initialises: pin, mode
    std::shared_ptr<std::atomic<bool>> retired;                        // true once the module is out of the patch: its last words to the display are ignored
    std::shared_ptr<std::atomic<uint64_t>> cycles;                     // audio blocks done so far (3000 per second): the clock of the simulated board
    std::shared_ptr<std::atomic<bool>> live;                           // the module has joined the running patch
    std::vector<MidiOutEvent>* midiOut = nullptr;   // capacity is reserved up front, never grows on the audio thread
    void (*internalMidi) (void*, int, int, int, int, int) = nullptr; void* internalMidiTarget = nullptr;
    static thread_local HostContext current;
};

void initRuntimeTables();
std::unordered_map<std::string, void*> runtimeSymbols (AudioIO&);
