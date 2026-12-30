// Stereo audio between instances: through shared memory on one computer, through UDP between computers.
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>

// One stream. Lives in shared memory, or inside the process for streams from the network. One writer, any number of readers.
struct LinkRing
{
    static constexpr uint32_t size = 32768;          // frames, 0.68 s at 48 kHz
    // beat, tick: microseconds. tick, tickPos: when the current callback of the sender began, and at which frame
    std::atomic<uint64_t> owner, beat, written, start, tick, tickPos; std::atomic<uint32_t> process, burst, pad[6]; std::atomic<int32_t> data[size * 2];
    int32_t at (uint64_t frame, int ch) const { return data[(frame % size) * 2 + (uint64_t) ch].load (std::memory_order_relaxed); }
    void began (uint64_t time, uint64_t at, uint32_t frames) { tick.store (0); tickPos.store (at); burst.store (frames); tick.store (time); }
    bool began (uint64_t& time, uint64_t& at) const { time = tick.load(); at = tickPos.load(); return time != 0 && tick.load() == time; }      // false: just changing
    void put (uint64_t frame, int32_t l, int32_t r) { auto* d = data + (frame % size) * 2; d[0].store (l, std::memory_order_relaxed); d[1].store (r, std::memory_order_relaxed); }
    static_assert (std::atomic<uint64_t>::is_always_lock_free && std::atomic<int32_t>::is_always_lock_free);
};

// Reads a stream at the reader's own pace. While both ends share a clock (same DAW, same sound card) samples are copied
// unchanged. If the clocks drift apart, it moves by one sample at a time, spread over 1024 samples (0.1 % speed, inaudible).
// Between two programs or computers the callbacks slide past each other, so what counts there is not how much is in the
// buffer but how long until it would run dry in the worst case ("ownClock").
// It keeps as little in reserve as the timing of the two ends allows: more after a dropout, less again after a calm period.
class LinkReader
{
public:
    // burstLeft: frames the host still wants in this callback, this block included. reserve: the least to keep, in frames.
    void read (const LinkRing&, int32_t* l, int32_t* r, int burstLeft, int reserve, bool ownClock, uint64_t time = now());
    bool running() const { return active; }
    int dropouts() const { return drops; }
    int reserveFrames() const { return (int) (shown > 0 ? shown : margin); }      // the least there was in the last second
    int64_t slips() const { return slipped; }
    static uint64_t now();                           // microseconds, the same clock in all processes of this computer
    static void prepare();                           // builds the filter table; not for the audio thread
private:
    static constexpr int block = 16, taps = 16, phases = 1024, look = taps / 2 + 1, fadeLength = 128, rampLength = 64;
    void sample (const LinkRing&, uint64_t pos, int phase, int32_t* out) const; void quiet (int32_t* l, int32_t* r); void plan (int64_t fill, bool ownClock); int64_t worst (const LinkRing&, uint64_t time, int burst) const;
    uint64_t owner = 0, pos = 0, oldPos = 0; int phase = 0, step = 0, pendingSlips = 0, fade = 0, ramp = 0, margin = 0, hold = 0, blocks = 0, lastLeft = 0, calm = 0, drops = 0; int64_t lowest = 0, calmLowest = 0, shown = 0, slipped = 0; uint64_t seen = 0; bool active = false, late = false, measured = false; int32_t last[2] {};
};

class AudioLink     // the 32 channels of this computer
{
public:
    static constexpr int channels = 32;
    static AudioLink& get(); LinkRing* channel (int c) { return data && c >= 0 && c < channels ? data + c : nullptr; }
private:
    AudioLink(); LinkRing* data = nullptr;
};

// What the modules hold. All functions used on the audio thread are free of locks and memory allocation.
struct LinkPort
{
    virtual ~LinkPort() = default;
    virtual void send (const int32_t*, const int32_t*, int) {}
    virtual void receive (int32_t* l, int32_t* r, int) { for (int i = 0; i < 16; ++i) l[i] = r[i] = 0; }
    virtual int state() const = 0;                   // 0 nobody there, 1 connected, 2 problem: channel taken, port taken, or address unknown
    virtual int dropouts() const { return 0; }
    virtual int reserveMs() const { return 0; }
    static std::shared_ptr<LinkPort> localSend (int channel); static std::shared_ptr<LinkPort> localReceive (int channel, int reserveMs);
    static inline std::atomic<bool> thisComputerOnly { false };      // for tests: the port is not reachable from outside
    static std::shared_ptr<LinkPort> netSend (const char* host, int port); static std::shared_ptr<LinkPort> netReceive (int port, int reserveMs);
};
