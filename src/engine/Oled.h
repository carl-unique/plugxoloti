// A small monochrome OLED (SSD1306, SH1106), emulated at chip level: it gets the same bytes as the real display on the I2C bus,
// so every module that drives one works unchanged. It knows nothing about the bus itself.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>

class VirtualOled
{
public:
    struct Frame { int width = 128, height = 64; bool on = false, inverted = false, allOn = false; uint8_t contrast = 127; uint8_t rows[16][128] {}; };   // rows: 8 pixels per byte, lowest bit on top
    void receive (const uint8_t* d, int n)          // one bus message: control byte(s), then commands or pixels
    {
        const Lock l (busy); if (! d) return;
        for (int i = 0; i < n;)
        {
            const uint8_t c = d[i++]; const bool data = c & 0x40, single = c & 0x80; const int end = single ? (i + 1 < n ? i + 1 : n) : n;
            for (; i < end; ++i) if (data) pixels (d[i]); else command (d[i]);
        }
        serial.fetch_add (1, std::memory_order_release);
    }
    void reset() { const Lock l (busy); s = {}; on.store (false, std::memory_order_relaxed); std::memset (ram, 0, sizeof ram); serial.fetch_add (1, std::memory_order_release); }
    uint32_t version() const { return serial.load (std::memory_order_acquire); }
    bool isOn() const { return on.load (std::memory_order_relaxed); }
    void read (Frame& f) const
    {
        const Lock l (busy); f.on = s.on; f.inverted = s.inverted; f.allOn = s.allOn; f.contrast = s.contrast; f.height = s.rows <= 32 ? 32 : 64;
        const int shift = s.wide ? 2 : 0;           // the SH1106 has 132 columns, 128 of them visible
        for (int y = 0; y < f.height; ++y) { const int r = (y + s.startLine) & 63; for (int x = 0; x < 128; ++x) { auto& b = f.rows[y >> 3][x]; const uint8_t m = (uint8_t) (1u << (y & 7)); if (ram[r >> 3][x + shift] >> (r & 7) & 1) b |= m; else b &= (uint8_t) ~m; } }
    }
private:
    struct Lock { std::atomic_flag& f; explicit Lock (std::atomic_flag& x) : f (x) { while (f.test_and_set (std::memory_order_acquire)) {} } ~Lock() { f.clear (std::memory_order_release); } };
    struct State { bool on = false, inverted = false, allOn = false, wide = false; uint8_t contrast = 127, rows = 64, startLine = 0, mode = 2, page = 0, col = 0, col0 = 0, col1 = 127, page0 = 0, page1 = 7, cmd = 0, need = 0, got = 0, arg[8] {}; } s;
    uint8_t ram[8][132] {}; mutable std::atomic_flag busy = ATOMIC_FLAG_INIT; std::atomic<uint32_t> serial { 0 }; std::atomic<bool> on { false };

    void pixels (uint8_t v)
    {
        if (s.mode == 2) { if (s.col >= 128) s.wide = true; if (s.col < 132) ram[s.page & 7][s.col++] = v; return; }      // page mode: only an SH1106 is written beyond column 127
        ram[s.page & 7][s.col & 127] = v;
        if (s.mode == 0) { if (s.col++ >= s.col1) { s.col = s.col0; if (s.page++ >= s.page1) s.page = s.page0; } }
        else if (s.page++ >= s.page1) { s.page = s.page0; if (s.col++ >= s.col1) s.col = s.col0; }
    }
    static int arguments (uint8_t c) { switch (c) { case 0x20: case 0x81: case 0x8d: case 0xa8: case 0xad: case 0xd3: case 0xd5: case 0xd8: case 0xd9: case 0xda: case 0xdb: return 1; case 0x21: case 0x22: case 0xa3: return 2; case 0x29: case 0x2a: return 5; case 0x26: case 0x27: return 6; default: return 0; } }
    void command (uint8_t c)
    {
        if (s.need > s.got) { s.arg[s.got++] = c; if (s.got == s.need) { s.need = s.got = 0; finish(); } return; }
        s.cmd = c; s.got = 0; s.need = (uint8_t) arguments (c); if (s.need) return;
        if (c < 0x10) s.col = (uint8_t) ((s.col & 0xf0) | c); else if (c < 0x20) s.col = (uint8_t) ((s.col & 0x0f) | (c & 0x0f) << 4); else if (c >= 0x40 && c < 0x80) s.startLine = c & 63; else if (c >= 0xb0 && c < 0xc0) s.page = c & 7;
        else if ((c & 0xfe) == 0xae) { s.on = c & 1; on.store (s.on, std::memory_order_relaxed); } else if ((c & 0xfe) == 0xa6) s.inverted = c & 1; else if ((c & 0xfe) == 0xa4) s.allOn = c & 1;
        // a0/a1 and c0/c8 mirror the glass to suit how it is mounted: the picture is always shown the right way up
    }
    void finish()
    {
        switch (s.cmd)
        {
            case 0x20: s.mode = s.arg[0] & 3; if (s.mode == 3) s.mode = 2; break; case 0x81: s.contrast = s.arg[0]; break; case 0xa8: s.rows = (uint8_t) ((s.arg[0] & 63) + 1); break;
            case 0x21: s.col0 = s.col = s.arg[0] & 127; s.col1 = s.arg[1] & 127; break; case 0x22: s.page0 = s.page = s.arg[0] & 7; s.page1 = s.arg[1] & 7; break; default: break;
        }
    }
};
