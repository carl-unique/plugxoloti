#include "AudioLink.h"
#include <juce_core/juce_core.h>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <random>
#include <semaphore>
#include <thread>
#ifdef _WIN32
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
#else
 #include <fcntl.h>
 #include <sys/mman.h>
 #include <unistd.h>
#endif

namespace
{
std::array<std::array<float, 16>, 1024> kernel;      // sample value between two samples: windowed sinc, one row per 1/1024 step
uint64_t randomId() { std::random_device d; return ((uint64_t) d() << 32 | d()) | 1; }
uint32_t processId()
{
   #ifdef _WIN32
    return GetCurrentProcessId();
   #else
    return (uint32_t) getpid();
   #endif
}
double bessel0 (double x) { double sum = 1, t = 1; for (int k = 1; t > sum * 1e-17; ++k) { t *= x * x / (4.0 * k * k); sum += t; } return sum; }      // I0, like std::cyl_bessel_i (0, x), which Macs do not have
constexpr int maxReserve = 4800;                     // 100 ms
constexpr int64_t slack = 24;
}

uint64_t LinkReader::now() { return (uint64_t) std::chrono::duration_cast<std::chrono::microseconds> (std::chrono::steady_clock::now().time_since_epoch()).count(); }
void LinkReader::prepare()
{
    static const bool done = []
    {
        for (int p = 0; p < phases; ++p)
        {
            double sum = 0; auto& row = kernel[(size_t) p];
            for (int k = 0; k < taps; ++k)
            {
                const double x = k - (taps / 2 - 1) - (double) p / phases, a = juce::MathConstants<double>::pi * x, u = x / (taps / 2);
                const double w = std::abs (u) >= 1.0 ? 0.0 : bessel0 (7.0 * std::sqrt (1.0 - u * u)) / bessel0 (7.0); const double v = (std::abs (x) < 1e-9 ? 1.0 : std::sin (a) / a) * w; row[(size_t) k] = (float) v; sum += v;
            }
            for (auto& v : row) v = (float) (v / sum);
        }
        return true;
    }(); juce::ignoreUnused (done);
}
void LinkReader::sample (const LinkRing& s, uint64_t at, int ph, int32_t* out) const
{
    if (ph == 0) { out[0] = s.at (at, 0); out[1] = s.at (at, 1); return; }
    float l = 0, r = 0; const auto& row = kernel[(size_t) ph]; for (int k = 0; k < taps; ++k) { const auto f = at - (taps / 2 - 1) + (uint64_t) k; l += row[(size_t) k] * (float) s.at (f, 0); r += row[(size_t) k] * (float) s.at (f, 1); }
    out[0] = (int32_t) juce::jlimit (-2.0e9f, 2.0e9f, l); out[1] = (int32_t) juce::jlimit (-2.0e9f, 2.0e9f, r);
}
void LinkReader::quiet (int32_t* l, int32_t* r) { for (int i = 0; i < block; ++i) { l[i] = (int32_t) ((int64_t) last[0] * (block - 1 - i) / block); r[i] = (int32_t) ((int64_t) last[1] * (block - 1 - i) / block); } last[0] = last[1] = 0; }

// Frames left after this callback of ours if the next callback of the sender came at the last moment
int64_t LinkReader::worst (const LinkRing& s, uint64_t time, int burst) const
{
    uint64_t t, at; if (! s.began (t, at)) return INT64_MIN; const auto since = time > t ? (int64_t) (time - t) * 48 / 1000 : 0;
    return (int64_t) (at - pos) + juce::jmin<int64_t> (since, s.burst.load (std::memory_order_relaxed)) - burst - look;
}
void LinkReader::plan (int64_t fill, bool ownClock)      // once per second: is the reserve still right?
{
    if (! ownClock || fill != INT64_MIN) { lowest = ! measured ? fill : juce::jmin (lowest, fill); measured = true; } if (++blocks < 3000) return;
    blocks = 0; if (! measured) return; measured = false; shown = lowest; calmLowest = calm == 0 ? lowest : juce::jmin (calmLowest, lowest); ++calm;
    if (lowest < margin - slack / 3) { pendingSlips = (int) juce::jmax<int64_t> (lowest - margin, -45); calm = 0; return; }      // running low: slow down a little
    if (calm < juce::jmin (60, 10 << juce::jmin (drops, 3))) return; if (calmLowest <= margin + slack) { calm = 0; return; }      // more than needed for quite a while: reduce the delay. More patience after dropouts
    const auto excess = calmLowest - margin - slack / 2; calm = 0;
    if (excess > 480 && fade == 0 && step == 0 && phase == 0) { oldPos = pos; pos += (uint64_t) excess; fade = fadeLength; pendingSlips = 0; } else pendingSlips = (int) juce::jmin<int64_t> (excess, 480);
}

void LinkReader::read (const LinkRing& s, int32_t* l, int32_t* r, int burstLeft, int reserve, bool ownClock, uint64_t time)
{
    const bool first = burstLeft > lastLeft || lastLeft <= block; lastLeft = burstLeft;      // a new callback of ours
    const auto who = s.owner.load (std::memory_order_acquire); const auto w = s.written.load (std::memory_order_acquire); const bool there = who != 0 && (int64_t) (time - s.beat.load (std::memory_order_relaxed)) < 300000;
    if (who != owner) { owner = who; active = false; late = false; drops = 0; shown = 0; }
    margin = reserve; if (! there) { active = false; late = false; quiet (l, r); return; }

    if (! active && late)      // after a dropout: go on exactly where it broke off, once the sound is back. That makes the delay as long as it has to be
    {
        if (w == seen || hold > 0) { if (w != seen) hold -= block; quiet (l, r); return; }
        late = false; if ((int64_t) (w - pos) < maxReserve * 2) { active = true; ramp = blocks = calm = 0; measured = false; }
    }
    if (! active)
    {
        auto want = (uint64_t) (juce::jmax (block, burstLeft) + margin + look);
        if (ownClock) { pos = w; const auto m = worst (s, time, burstLeft); if (! first || m == INT64_MIN) { quiet (l, r); return; } want = (uint64_t) juce::jmax<int64_t> (block + look, margin - m); }
        if (w - s.start.load (std::memory_order_relaxed) < want + taps) { quiet (l, r); return; }
        pos = w - want; phase = step = pendingSlips = fade = blocks = calm = ramp = 0; measured = false; active = true;
    }
    if (const auto have = (int64_t) (w - pos); have < block + look || have > (int64_t) LinkRing::size - 2048)
    {
        if (have < block + look) { ++drops; late = true; hold = margin; seen = w; }      // the sender is late; a reader that fell far behind just starts again
        active = false; quiet (l, r); return;
    }
    const auto left = ownClock && first ? worst (s, time, burstLeft) : INT64_MIN;
    for (int i = 0; i < block; ++i)
    {
        int32_t v[2]; sample (s, pos, phase, v);
        if (fade > 0) { int32_t o[2]; sample (s, oldPos++, 0, o); const float g = (float) fade-- / (float) fadeLength; for (int c = 0; c < 2; ++c) v[c] = (int32_t) ((float) o[c] * g + (float) v[c] * (1.0f - g)); }
        if (ramp < rampLength) { const float g = (float) ++ramp / (float) rampLength; for (auto& x : v) x = (int32_t) ((float) x * g); }
        l[i] = v[0]; r[i] = v[1]; ++pos;
        if (step == 0 && pendingSlips != 0 && fade == 0) { step = pendingSlips > 0 ? 1 : -1; pendingSlips -= step; if (step < 0) { --pos; phase = phases; } }
        if (step != 0) { phase += step; if (phase >= phases) { ++pos; phase = 0; ++slipped; step = 0; } else if (phase <= 0) { phase = 0; --slipped; step = 0; } }
    }
    last[0] = l[block - 1]; last[1] = r[block - 1]; plan (ownClock ? left : (int64_t) (w - pos) - look, ownClock);
}

AudioLink& AudioLink::get() { static AudioLink a; return a; }
AudioLink::AudioLink()
{
    constexpr size_t bytes = sizeof (LinkRing) * channels; LinkReader::prepare();
   #ifdef _WIN32
    if (HANDLE h = CreateFileMappingW (INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD) bytes, L"Local\\PlugxolotiAudio1")) data = static_cast<LinkRing*> (MapViewOfFile (h, FILE_MAP_ALL_ACCESS, 0, 0, bytes));      // kept for the life of the process
   #else
    if (int fd = shm_open ("/plugxoloti_audio1", O_CREAT | O_RDWR, 0600); fd >= 0) { if (ftruncate (fd, (off_t) bytes) == 0) if (void* p = mmap (nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); p != MAP_FAILED) data = static_cast<LinkRing*> (p); close (fd); }
   #endif
    if (! data) data = static_cast<LinkRing*> (std::calloc (1, bytes));
}

namespace
{
struct LocalSend : LinkPort
{
    LinkRing* ring; uint64_t me = randomId(); std::atomic<int> st { 0 }; int lastLeft = 0;
    explicit LocalSend (int c) : ring (AudioLink::get().channel (c)) {}
    ~LocalSend() override { if (ring) { auto o = me; ring->owner.compare_exchange_strong (o, 0); } }
    void send (const int32_t* l, const int32_t* r, int burstLeft) override
    {
        if (! ring) return; const auto t = LinkReader::now(); const bool first = burstLeft > lastLeft || lastLeft <= 16; lastLeft = burstLeft; auto o = ring->owner.load (std::memory_order_acquire);
        if (o != me)
        {
            if (o != 0 && (int64_t) (t - ring->beat.load (std::memory_order_relaxed)) < 300000) { st = 2; return; }      // one sender per channel
            ring->start.store (ring->written.load()); ring->process.store (processId()); ring->beat.store (t); if (! ring->owner.compare_exchange_strong (o, me)) { st = 2; return; }
        }
        const auto w = ring->written.load (std::memory_order_relaxed); if (first) ring->began (t, w, (uint32_t) burstLeft); for (int i = 0; i < 16; ++i) ring->put (w + (uint64_t) i, l[i], r[i]);
        ring->beat.store (t, std::memory_order_relaxed); ring->written.store (w + 16, std::memory_order_release); st = 1;
    }
    int state() const override { return st; }
};
struct Receive : LinkPort
{
    LinkRing* ring = nullptr; LinkReader reader; int reserve = 0, base = 96;
    void receive (int32_t* l, int32_t* r, int burstLeft) override { if (! ring) return LinkPort::receive (l, r, burstLeft); const bool mine = ring->process.load (std::memory_order_relaxed) == processId(); reader.read (*ring, l, r, burstLeft, juce::jmax (reserve, mine ? 32 : base), ! mine); }
    int state() const override { return reader.running() ? 1 : 0; }
    int dropouts() const override { return reader.dropouts(); }
    int reserveMs() const override { return (reader.reserveFrames() + 47) / 48; }
};

// ---- network. A packet: "PLX1", stream number (4), frame number (8), frames (1), 0 (1), bits (1), channels (1),
// size of the sender's callback (2), distance of this packet from the start of that callback (4), then 24-bit samples. Little endian, 48 kHz.
constexpr int headerSize = 26, frameSize = 6, maxFrames = 192;
void put32 (uint8_t* p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t) (v >> (8 * i)); }
uint32_t get32 (const uint8_t* p) { return (uint32_t) p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24; }
void put24 (uint8_t* p, int32_t q27) { const auto v = (int32_t) juce::jlimit<int64_t> (-8388608, 8388607, ((int64_t) q27 + 8) >> 4); p[0] = (uint8_t) v; p[1] = (uint8_t) (v >> 8); p[2] = (uint8_t) (v >> 16); }
int32_t get24 (const uint8_t* p) { return ((int32_t) ((uint32_t) p[0] << 8 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 24) >> 8) * 16; }

struct NetSend : LinkPort
{
    std::unique_ptr<LinkRing> ring { new LinkRing() }; juce::String host; int port; std::counting_semaphore<1 << 20> event { 0 }; std::atomic<bool> stop { false }; std::atomic<int> st { 0 }; int lastLeft = 0; std::thread th;
    NetSend (const char* h, int p) : host (juce::String::fromUTF8 (h).trim()), port (p) { if (host.isNotEmpty() && port > 0) th = std::thread ([this] { run(); }); }
    ~NetSend() override { stop = true; event.release(); if (th.joinable()) th.join(); }
    void send (const int32_t* l, const int32_t* r, int burstLeft) override
    {
        const auto w = ring->written.load (std::memory_order_relaxed); if (burstLeft > lastLeft || lastLeft <= 16) ring->began (1, w, (uint32_t) burstLeft); lastLeft = burstLeft; for (int i = 0; i < 16; ++i) ring->put (w + (uint64_t) i, l[i], r[i]);
        ring->written.store (w + 16, std::memory_order_release); if ((w + 16) % 64 == 0) event.release();
    }
    void run()
    {
        juce::DatagramSocket socket; const auto stream = (uint32_t) randomId(); uint64_t sent = 0; uint8_t b[headerSize + maxFrames * frameSize]; uint64_t retry = 0;
        while (! stop)
        {
            const bool got = event.try_acquire_for (std::chrono::milliseconds (100)); if (! got) { if (st == 1) st = 0; continue; } while (event.try_acquire()) {}
            for (auto w = ring->written.load (std::memory_order_acquire); w - sent >= 64 && ! stop;)
            {
                if (w - sent > 4096) sent = w - 64;      // was held up: skip what nobody needs any more
                const int n = (int) juce::jmin<uint64_t> (maxFrames, (w - sent) / 64 * 64); std::memcpy (b, "PLX1", 4); put32 (b + 4, stream); put32 (b + 8, (uint32_t) sent); put32 (b + 12, (uint32_t) (sent >> 32)); b[16] = (uint8_t) n; b[17] = 0; b[18] = 24; b[19] = 2; const auto size = juce::jmin (65535u, ring->burst.load()); b[20] = (uint8_t) size; b[21] = (uint8_t) (size >> 8); put32 (b + 22, (uint32_t) (sent - ring->tickPos.load()));
                for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) put24 (b + headerSize + i * frameSize + c * 3, ring->at (sent + (uint64_t) i, c));
                sent += (uint64_t) n; if (LinkReader::now() / 1000 < retry) continue;
                if (socket.write (host, port, b, headerSize + n * frameSize) > 0) st = 1; else { st = 2; retry = LinkReader::now() / 1000 + 2000; }      // unknown address or no network: try again later
            }
        }
    }
    int state() const override { return st; }
};
struct NetReceive : Receive
{
    std::unique_ptr<LinkRing> own { new LinkRing() }; int port; std::atomic<bool> stop { false }, taken { false }; std::thread th;
    NetReceive (int p, int ms) : port (p) { ring = own.get(); base = 240; reserve = ms * 48; if (port > 0) th = std::thread ([this] { run(); }); }
    ~NetReceive() override { stop = true; if (th.joinable()) th.join(); }
    void receive (int32_t* l, int32_t* r, int burstLeft) override { reader.read (*ring, l, r, burstLeft, juce::jmax (reserve, base), true); }
    int state() const override { return taken ? 2 : Receive::state(); }
    void run()
    {
        std::unique_ptr<juce::DatagramSocket> socket; uint8_t b[2048]; juce::String from; uint32_t stream = 0; uint64_t offset = 0, heard = 0, callback = 0; auto& s = *ring;
        while (! stop)
        {
            if (! socket) { socket = std::make_unique<juce::DatagramSocket>(); socket->setEnablePortReuse (false); /* else two receivers take each other's packets */ if (! (thisComputerOnly ? socket->bindToPort (port, "127.0.0.1") : socket->bindToPort (port))) { taken = true; socket = nullptr; for (int i = 0; i < 20 && ! stop; ++i) std::this_thread::sleep_for (std::chrono::milliseconds (25)); continue; } taken = false; }
            const int ready = socket->waitUntilReady (true, 50); if (ready < 0) { socket = nullptr; std::this_thread::sleep_for (std::chrono::milliseconds (50)); continue; } if (ready == 0) continue;
            juce::String ip; int p = 0; const int size = socket->read (b, (int) sizeof b, false, ip, p); if (size < headerSize || std::memcmp (b, "PLX1", 4) != 0) continue;
            const int n = b[16]; if (b[17] != 0 || b[18] != 24 || b[19] != 2 || n < 1 || n > maxFrames || size != headerSize + n * frameSize) continue;
            const auto id = get32 (b + 4); const auto frame = (uint64_t) get32 (b + 8) | (uint64_t) get32 (b + 12) << 32; const auto t = LinkReader::now(); auto w = s.written.load (std::memory_order_relaxed);
            const bool same = id == stream && ip == from; if (! same && (int64_t) (t - heard) < 500000 && heard != 0) continue;      // one sender at a time; others are ignored while it is there
            auto to = frame + offset; if (! same || (int64_t) (to - w) > 8192 || (int64_t) (w - to) > 8192) { stream = id; from = ip; offset = w - frame; to = w; s.start.store (w); s.owner.store (randomId(), std::memory_order_release); }
            if (to > w && w > s.start.load()) { const auto gap = to - w; for (int c = 0; c < 2; ++c) { const auto a = (double) s.at (w - 1, c), z = (double) get24 (b + headerSize + c * 3); for (uint64_t i = 0; i < gap; ++i) s.data[((w + i) % LinkRing::size) * 2 + (uint64_t) c].store ((int32_t) (a + (z - a) * (double) (i + 1) / (double) (gap + 1)), std::memory_order_relaxed); } }      // lost on the way: bridge it without a click
            const auto began = to - (uint64_t) (int64_t) (int32_t) get32 (b + 22); if (! same || (int64_t) (began - callback) > 0) { callback = began; if ((int64_t) (to + (uint64_t) n - began) > 0 && (int64_t) (to - began) < 65536) s.began (t, began, (uint32_t) b[20] | (uint32_t) b[21] << 8); }
            for (int i = 0; i < n; ++i) s.put (to + (uint64_t) i, get24 (b + headerSize + i * frameSize), get24 (b + headerSize + i * frameSize + 3));
            heard = t; s.beat.store (t, std::memory_order_relaxed); s.written.store (juce::jmax (w, to + (uint64_t) n), std::memory_order_release);
        }
    }
};
}
std::shared_ptr<LinkPort> LinkPort::localSend (int c) { return std::make_shared<LocalSend> (c); }
std::shared_ptr<LinkPort> LinkPort::localReceive (int c, int ms) { auto r = std::make_shared<Receive>(); r->ring = AudioLink::get().channel (c); r->reserve = juce::jlimit (0, 100, ms) * 48; return r; }
std::shared_ptr<LinkPort> LinkPort::netSend (const char* h, int p) { return std::make_shared<NetSend> (h, p); }
std::shared_ptr<LinkPort> LinkPort::netReceive (int p, int ms) { LinkReader::prepare(); return std::make_shared<NetReceive> (p, juce::jlimit (0, 100, ms)); }
