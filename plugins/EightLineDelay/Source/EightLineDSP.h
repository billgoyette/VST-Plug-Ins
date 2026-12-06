// EightLineDSP.h — framework-free DSP for the Eight Line Delay.
//
// Modelled on the structure of the Yamaha UD-Stomp (co-designed with Allan
// Holdsworth): eight "bands", each a delay with its own time, loop filters,
// feedback, modulation, pan and level.
//
//  - GROUP: a band can be a TAP on another band's line. The head band owns the
//    line (time, low/high cut, feedback); every band on the line reads it at
//    TAP % of the head's time with its own modulation, phase, pan and level.
//    Feedback is taken from the end (100 %) of the line.
//  - CONNECT: a line's input is either the plug-in input (IN) or the output of
//    another band (series, taken before that band's level control). Series links use the other band's previous-sample
//    output, so any routing (even loops) is well defined.
//  - Loop filters sit on the line's write, so they shape the first echo and
//    every repeat, as on the original.
//  - SYNC (global): scales every time so the longest line equals a note length
//    at host tempo; tap percentages keep the rhythm pattern intact.
//
// Parameter scales follow the UD-Stomp manual where it gives them
// (feedback/level 0-100, tap %, filters 0-10 with 10 = 1 kHz, pan L10..R10).
// Speed and depth units aren't documented; the mappings below are our choice.

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace eld
{
constexpr double kPi = 3.14159265358979323846;
constexpr int kBands = 8;
constexpr double kMaxLineMs = 8000.0;

enum Wave { Sine = 0, Triangle, SawUp, SawDown };

struct BandParams
{
    bool  on     = false;
    int   input  = 0;       // 0 = plug-in input, 1..8 = output of that band (series)
    bool  rev    = false;   // reverse phase
    int   head   = -1;      // -1 = own line, 0..7 = tap on that band's line
    int   wave   = Sine;
    float timeMs = 300.0f;  // 1..6000 (head bands only)
    float lcf    = 0.0f;    // 0 = off .. 10 = 1 kHz
    float hcf    = 0.0f;    // 0 = off .. 10 = 1 kHz
    float fb     = 0.0f;    // 0..100
    float tap    = 100.0f;  // % of the line's time
    float speed  = 0.0f;    // 0..10
    float depth  = 0.0f;    // 0..10
    float pan    = 0.0f;    // -10 (L) .. +10 (R)
    float level  = 100.0f;  // 0..100
};

constexpr int kNumLengths = 11;
inline const char* lengthName (int i)
{
    static const char* n[kNumLengths] = { "1/32", "1/16", "1/8", "1/8.", "1/4", "1/4.", "1/2", "1/2.",
                                          "1 bar", "2 bars", "4 bars" };
    return n[std::clamp (i, 0, kNumLengths - 1)];
}
inline double lengthBeats (int i)
{
    static const double b[kNumLengths] = { 0.125, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0, 8.0, 16.0 };
    return b[std::clamp (i, 0, kNumLengths - 1)];
}

struct Params
{
    std::array<BandParams, kBands> b;
    float effectLevel = 8.5f;  // 0..10, send into the lines
    float directLevel = 10.0f; // 0..10
    bool  sync = false;
    int   length = 4;          // index into lengthBeats
};

// --- documented / chosen mappings ---------------------------------------
inline double lcfHz (double v) { return 40.0 * std::pow (25.0, v / 10.0); }          // 10 -> 1 kHz
inline double hcfHz (double v) { return 16000.0 * std::pow (1.0 / 16.0, v / 10.0); } // 10 -> 1 kHz
inline double speedHz (double s) { return s <= 0.0 ? 0.0 : 0.05 * std::pow (2.0, 0.75 * s); }
inline double depthMs (double d) { return d * 0.4; }                                  // 10 -> +-4 ms

inline double lfo (int wave, double ph) // ph in [0,1)
{
    switch (wave)
    {
        case Triangle: return ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph;
        case SawUp:    return 2.0 * ph - 1.0;
        case SawDown:  return 1.0 - 2.0 * ph;
        default:       return std::sin (2.0 * kPi * ph);
    }
}

inline float softClip (double x)
{
    const double a = std::abs (x);
    if (a <= 0.6) return (float) x;
    const double y = 0.6 + 0.4 * std::tanh ((a - 0.6) / 0.4);
    return (float) (x < 0 ? -y : y);
}

//==============================================================================
class Line
{
public:
    void prepare (int maxSamples) { buf.assign ((size_t) maxSamples + 8, 0.0f); w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }

    inline float read (double delay) const noexcept
    {
        const int size = (int) buf.size();
        delay = std::clamp (delay, 1.0, (double) size - 4.0);
        double rp = (double) w - delay;
        if (rp < 0.0) rp += size;
        const int i0 = (int) rp;
        const int i1 = i0 + 1 < size ? i0 + 1 : 0;
        const float f = (float) (rp - i0);
        return buf[(size_t) i0] + (buf[(size_t) i1] - buf[(size_t) i0]) * f;
    }

    inline void write (float x) noexcept
    {
        buf[(size_t) w] = x;
        if (++w >= (int) buf.size()) w = 0;
    }

private:
    std::vector<float> buf;
    int w = 0;
};

//==============================================================================
class EightLineDelay
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int maxSamples = (int) std::ceil (fs * (kMaxLineMs + 20.0) / 1000.0);
        for (auto& l : lines) l.prepare (maxSamples);
        glide = 1.0 - std::exp (-1.0 / (0.05 * fs)); // ~50 ms time glide
        reset();
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        lpState.fill (0.0); hpState.fill (0.0); hpPrev.fill (0.0);
        prevOut.fill (0.0); phase.fill (0.0);
        for (int i = 0; i < kBands; ++i) phase[(size_t) i] = (double) i / kBands; // spread LFOs
        primed = false;
    }

    void setParams (const Params& p) { params = p; }
    void setBpm (double bpm) { hostBpm = (bpm > 1.0 && bpm < 1000.0) ? bpm : 120.0; }

    // ms of the longest line before / after sync scaling (for the UI)
    std::atomic<float> patternMs { 0.0f };

    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const Params& p = params;

        // which lines are active and what they're configured as
        std::array<bool, kBands> lineActive {};
        std::array<int, kBands> headOf {};
        for (int b = 0; b < kBands; ++b)
        {
            const auto& bp = p.b[(size_t) b];
            int h = bp.head < 0 ? b : std::clamp (bp.head, 0, kBands - 1);
            headOf[(size_t) b] = h;
            if (bp.on) lineActive[(size_t) h] = true;
        }

        // sync scaling: longest active line -> chosen note length
        double longest = 0.0;
        for (int h = 0; h < kBands; ++h)
            if (lineActive[(size_t) h]) longest = std::max (longest, (double) p.b[(size_t) h].timeMs);
        double scale = 1.0;
        if (p.sync && longest > 0.0)
            scale = lengthBeats (p.length) * 60000.0 / hostBpm / longest;
        patternMs.store ((float) std::min (kMaxLineMs, longest * scale));

        std::array<double, kBands> tgt {}, fbGain {}, lpC {}, hpA {}, modAmp {}, phInc {}, gainL {}, gainR {};
        for (int h = 0; h < kBands; ++h)
        {
            const auto& hp = p.b[(size_t) h];
            const double ms = std::clamp ((double) hp.timeMs * scale, 0.05, kMaxLineMs);
            tgt[(size_t) h] = ms * fs / 1000.0;
            fbGain[(size_t) h] = std::clamp ((double) hp.fb, 0.0, 100.0) / 100.0;
            lpC[(size_t) h] = hp.hcf > 0.01f ? 1.0 - std::exp (-2.0 * kPi * std::min (hcfHz (hp.hcf), 0.45 * fs) / fs) : 1.0;
            if (hp.lcf > 0.01f)
            {
                const double rc = 1.0 / (2.0 * kPi * lcfHz (hp.lcf));
                hpA[(size_t) h] = rc / (rc + 1.0 / fs);
            }
            else hpA[(size_t) h] = 1.0;
        }
        for (int b = 0; b < kBands; ++b)
        {
            const auto& bp = p.b[(size_t) b];
            modAmp[(size_t) b] = depthMs (bp.depth) * fs / 1000.0;
            phInc[(size_t) b]  = speedHz (bp.speed) / fs;
            const double th = (std::clamp ((double) bp.pan, -10.0, 10.0) + 10.0) / 20.0 * kPi / 2.0;
            const double lv = std::clamp ((double) bp.level, 0.0, 100.0) / 100.0 * (bp.rev ? -1.0 : 1.0);
            gainL[(size_t) b] = std::cos (th) * lv;
            gainR[(size_t) b] = std::sin (th) * lv;
        }
        if (! primed) { cur = tgt; primed = true; }

        const double send = std::clamp ((double) p.effectLevel, 0.0, 10.0) / 10.0;
        const double direct = std::clamp ((double) p.directLevel, 0.0, 10.0) / 10.0;

        for (int i = 0; i < n; ++i)
        {
            const double mono = 0.5 * ((double) inL[i] + (double) inR[i]) * send;

            std::array<double, kBands> mod {};
            for (int b = 0; b < kBands; ++b)
            {
                if (! p.b[(size_t) b].on || modAmp[(size_t) b] <= 0.0) continue;
                mod[(size_t) b] = lfo (p.b[(size_t) b].wave, phase[(size_t) b]) * modAmp[(size_t) b];
                phase[(size_t) b] += phInc[(size_t) b];
                if (phase[(size_t) b] >= 1.0) phase[(size_t) b] -= 1.0;
            }

            // write every active line: input (+ feedback from its end), through the loop filters
            for (int h = 0; h < kBands; ++h)
            {
                if (! lineActive[(size_t) h]) continue;
                cur[(size_t) h] += (tgt[(size_t) h] - cur[(size_t) h]) * glide;

                const int src = p.b[(size_t) h].input;
                const double in = src <= 0 ? mono : prevOut[(size_t) std::clamp (src - 1, 0, kBands - 1)];
                const double fbSig = fbGain[(size_t) h] > 0.0
                                       ? lines[(size_t) h].read (cur[(size_t) h] + mod[(size_t) h]) : 0.0;
                double x = in + fbGain[(size_t) h] * fbSig;

                // low cut (one-pole HP) then high cut (one-pole LP)
                if (hpA[(size_t) h] < 1.0)
                {
                    const double y = hpA[(size_t) h] * (hpState[(size_t) h] + x - hpPrev[(size_t) h]);
                    hpPrev[(size_t) h] = x; hpState[(size_t) h] = y; x = y;
                }
                lpState[(size_t) h] += (x - lpState[(size_t) h]) * lpC[(size_t) h];
                lines[(size_t) h].write (softClip (lpState[(size_t) h]));
            }

            // read every band's tap
            double wl = 0.0, wr = 0.0;
            std::array<double, kBands> outNow {};
            for (int b = 0; b < kBands; ++b)
            {
                const auto& bp = p.b[(size_t) b];
                if (! bp.on) continue;
                const int h = headOf[(size_t) b];
                const double d = cur[(size_t) h] * std::clamp ((double) bp.tap, 0.0, 100.0) / 100.0 + mod[(size_t) b];
                const double s = lines[(size_t) h].read (std::max (1.0, d));
                outNow[(size_t) b] = bp.rev ? -s : s; // series feed: pre-level (level only sets its own mix)
                wl += s * gainL[(size_t) b];
                wr += s * gainR[(size_t) b];
            }
            prevOut = outNow;

            outL[i] = (float) std::clamp ((double) inL[i] * direct + wl, -1.0, 1.0);
            outR[i] = (float) std::clamp ((double) inR[i] * direct + wr, -1.0, 1.0);
        }
    }

private:
    double fs = 48000.0, hostBpm = 120.0, glide = 0.0005;
    bool primed = false;
    Params params;
    std::array<Line, kBands> lines;
    std::array<double, kBands> cur {}, lpState {}, hpState {}, hpPrev {}, prevOut {}, phase {};
};

} // namespace eld
