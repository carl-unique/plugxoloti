// Streaming windowed-sinc sample-rate converter (audio + CV channels). Push input frames, pop output frames.
#pragma once
#include <array>
#include <cmath>
#include <vector>
class Resampler
{
public:
    static constexpr int taps = 32, phases = 256, maxChannels = 10; int channels = 2;
    void prepare (double inRate, double outRate)
    {
        step = inRate / outRate; pos = 0; head = 0; for (auto& h : hist) h.fill (0.0f);
        const double cut = std::min (1.0, outRate / inRate) * 0.95, pi = 3.14159265358979323846;
        table.resize ((phases + 1) * taps);
        for (int p = 0; p <= phases; ++p)
        {
            double sum = 0;
            for (int t = 0; t < taps; ++t)
            {
                const double x = t - (taps / 2 - 1) - (double) p / phases, w = 0.42 + 0.5 * std::cos (2 * pi * x / taps) + 0.08 * std::cos (4 * pi * x / taps);
                const double v = (std::abs (x) < 1e-9 ? cut : std::sin (pi * cut * x) / (pi * x)) * (std::abs (x) <= taps / 2 ? w : 0.0);
                table[(size_t) (p * taps + t)] = (float) v; sum += v;
            }
            for (int t = 0; t < taps; ++t) table[(size_t) (p * taps + t)] /= (float) sum;
        }
    }
    void clear() { pos = 0; head = 0; for (auto& h : hist) h.fill (0.0f); }
    template <typename Fn> void push (const float* in, Fn&& emit)
    {
        for (int c = 0; c < channels; ++c) hist[(size_t) c][(size_t) head] = hist[(size_t) c][(size_t) (head + taps)] = in[c];
        head = (head + 1) % taps;
        while (pos < 1.0)
        {
            const double fp = pos * phases; const int p = (int) fp; const float f = (float) (fp - p); const float* a = &table[(size_t) (p * taps)]; const float* b = a + taps;
            float k[taps], out[maxChannels] {}; for (int t = 0; t < taps; ++t) k[t] = a[t] + f * (b[t] - a[t]);
            for (int c = 0; c < channels; ++c) { const float* h = &hist[(size_t) c][(size_t) head]; float s = 0; for (int t = 0; t < taps; ++t) s += k[t] * h[t]; out[c] = s; }
            emit (out); pos += step;
        }
        pos -= 1.0;
    }
    static constexpr double latencyInInputSamples = taps / 2;
private:
    double step = 1, pos = 0; int head = 0; std::array<std::array<float, taps * 2>, maxChannels> hist {}; std::vector<float> table;
};
