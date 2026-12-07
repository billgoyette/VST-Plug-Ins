// EchoBankCommon.h — small DSP building blocks shared by the Echo Bank delay and reverb.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ebk
{
constexpr double kPi = 3.14159265358979323846;

inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

struct Rng
{
    uint32_t s = 0x12345u;
    inline double next() noexcept { s = s * 1664525u + 1013904223u; return (double) (s >> 8) / 16777216.0; } // 0..1
};

// TPT one-pole: lp() / hp()
struct OnePole
{
    double g = 1.0, s = 0.0;
    void set (double fs, double hz) { const double w = std::tan (kPi * std::clamp (hz, 5.0, 0.45 * fs) / fs); g = w / (1.0 + w); }
    void reset() { s = 0.0; }
    inline double lp (double x) noexcept { const double v = (x - s) * g; const double y = v + s; s = y + v; return y; }
    inline double hp (double x) noexcept { return x - lp (x); }
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    { b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0; }
    void identity() { set (1, 0, 0, 1, 0, 0); }
    void lowShelf (double fs, double hz, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * hz / fs, c = std::cos (w), sn = std::sin (w);
        const double sA = 2 * std::sqrt (A) * (sn / 2 * std::sqrt (2.0));
        set (A * ((A + 1) - (A - 1) * c + sA), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sA),
             (A + 1) + (A - 1) * c + sA, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sA);
    }
    void highShelf (double fs, double hz, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * std::min (hz, 0.45 * fs) / fs, c = std::cos (w), sn = std::sin (w);
        const double sA = 2 * std::sqrt (A) * (sn / 2 * std::sqrt (2.0));
        set (A * ((A + 1) + (A - 1) * c + sA), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sA),
             (A + 1) - (A - 1) * c + sA, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sA);
    }
};

// TPT state-variable filter: low-pass and band-pass outputs
struct Svf
{
    double ic1 = 0, ic2 = 0, g = 0.1, k = 1.4, bp = 0, lp = 0;
    void reset() { ic1 = ic2 = 0; }
    void set (double fs, double hz, double q)
    {
        g = std::tan (kPi * std::clamp (hz, 20.0, 0.45 * fs) / fs);
        k = 1.0 / std::max (0.3, q);
    }
    inline void process (double x) noexcept
    {
        const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        bp = v1; lp = v2;
    }
};

class Line
{
public:
    void prepare (int n) { buf.assign ((size_t) std::max (16, n) + 8, 0.0f); w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    int size() const { return (int) buf.size(); }
    inline float read (double d) const noexcept
    {
        const int n = (int) buf.size();
        d = std::clamp (d, 1.0, (double) n - 4.0);
        double rp = (double) w - d;
        if (rp < 0) rp += n;
        const int i0 = (int) rp, i1 = i0 + 1 < n ? i0 + 1 : 0;
        const float f = (float) (rp - i0);
        return buf[(size_t) i0] + (buf[(size_t) i1] - buf[(size_t) i0]) * f;
    }
    inline float readInt (int d) const noexcept
    {
        const int n = (int) buf.size();
        int i = w - std::clamp (d, 1, n - 1);
        if (i < 0) i += n;
        return buf[(size_t) i];
    }
    inline void write (float x) noexcept { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
private:
    std::vector<float> buf;
    int w = 0;
};

// Schroeder allpass on its own line
struct Allpass
{
    Line line; int len = 100; double g = 0.6;
    void prepare (int n) { len = std::max (2, n); line.prepare (len + 2); }
    void clear() { line.clear(); }
    inline double process (double x) noexcept
    {
        const double d = line.readInt (len);
        const double y = -g * x + d;
        line.write ((float) (x + g * y));
        return y;
    }
};

// Two-grain pitch shifter
class PitchShifter
{
public:
    void prepare (double fs, double windowSec = 0.06)
    {
        window = std::round (windowSec * fs);
        line.prepare ((int) (window * 2 + 16));
        reset();
    }
    void reset() { line.clear(); phase = 0.0; }
    inline double process (double x, double ratio) noexcept
    {
        line.write ((float) x);
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
        double out = 0.0;
        for (int k = 0; k < 2; ++k)
        {
            double ph = phase + 0.5 * k;
            ph -= std::floor (ph);
            const double w = std::sin (kPi * ph);
            out += line.read (2.0 + ph * window) * w * w;
        }
        return out;
    }
private:
    Line line;
    double window = 2880, phase = 0.0;
};

inline float softClip (double x)
{
    const double a = std::abs (x);
    if (a <= 0.9) return (float) x;
    const double y = 0.9 + 0.1 * std::tanh ((a - 0.9) / 0.1);
    return (float) (x < 0 ? -y : y);
}

// unity small-signal saturation
inline double sat (double x, double drive) { return drive <= 1.0001 ? x : std::tanh (x * drive) / drive; }

// Simple pitch detector: autocorrelation on a 4x-decimated signal. Returns Hz (0 = none).
class PitchDetector
{
public:
    void prepare (double fs)
    {
        rate = fs / 4.0;
        buf.assign (1024, 0.0f);
        pos = 0; decim = 0; acc = 0; counter = 0; hz = 0.0;
        lp.set (fs, 1200.0);
    }
    inline void push (double x) noexcept
    {
        const double v = lp.lp (x);
        acc += v;
        if (++decim < 4) return;
        buf[(size_t) pos] = (float) (acc * 0.25);
        acc = 0; decim = 0;
        pos = (pos + 1) & 1023;
        if (++counter >= 128) { counter = 0; analyse(); }
    }
    double currentHz() const { return hz; }
private:
    void analyse()
    {
        const int W = 512;
        const int minLag = std::max (2, (int) (rate / 1000.0)), maxLag = std::min (480, (int) (rate / 70.0));
        double e0 = 0;
        for (int i = 0; i < W; ++i) { const double s = at (i); e0 += s * s; }
        if (e0 < 1e-5) { hz = 0.0; return; }
        double best = 0, bestLag = 0, prev = 0;
        std::array<double, 482> r {};
        for (int lag = minLag; lag <= maxLag; ++lag)
        {
            double c = 0, e1 = 0;
            for (int i = 0; i < W - lag; ++i) { const double a = at (i), b = at (i + lag); c += a * b; e1 += b * b; }
            r[(size_t) lag] = c / std::sqrt (e0 * e1 + 1e-12);
        }
        // first strong peak (avoids octave errors from later peaks)
        for (int lag = minLag + 1; lag < maxLag; ++lag)
        {
            const double v = r[(size_t) lag];
            if (v > 0.6 && v >= r[(size_t) lag - 1] && v >= r[(size_t) lag + 1]) { best = v; bestLag = lag; break; }
            prev = v;
        }
        (void) prev;
        hz = best > 0 ? rate / bestLag : 0.0;
    }
    inline double at (int i) const { return buf[(size_t) ((pos - 1 - 512 - 480 + i + 4096) & 1023)]; }
    std::vector<float> buf;
    int pos = 0, decim = 0, counter = 0;
    double acc = 0, rate = 12000, hz = 0;
    OnePole lp;
};

} // namespace ebk
