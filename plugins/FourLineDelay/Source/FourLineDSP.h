// FourLineDSP.h — framework-free DSP for the Four Line Delay.
//
// Two series delay paths with a cross-feed between the first stages:
//
//   In L -> L1 --+--------------> L2 -> out L
//                |   cross    ^
//                +---feed--+  |  (each side's first echo bleeds into the
//                |         |  |   other side's second delay)
//   In R -> R1 --+--------------> R2 -> out R
//
//   L2 input = L1 out * (1 - x) + R1 out * x      (x = cross * 0.5)
//   R2 input = R1 out * (1 - x) + L1 out * x
//   out L    = in L * dry + (L1 * level1 + L2 * level2) * wet
//
// Each delay regenerates only itself (its own Feedback), so the cross-feed is
// feed-forward and can never make the paths run away. Every delay is a note
// division synced to the host tempo.
//
// Type sets the character of every repeat (applied inside each loop, so it
// builds up with each regeneration):
//   Digital: clean.
//   Analog:  bucket-brigade style - dark 2-pole low-pass, low cut, soft
//            saturation, a slight clock wobble.
//   Tape:    softer top, low cut, warm asymmetric saturation, wow & flutter,
//            and a small low "head bump" on the output.

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace fld
{
constexpr double kPi = 3.14159265358979323846;
constexpr int kDelays = 4;                     // 0 = L1, 1 = L2, 2 = R1, 3 = R2
constexpr double kMaxDelaySeconds = 6.5;

constexpr int kNumDivisions = 14;
inline const char* divisionName (int i)
{
    static const char* n[kNumDivisions] = { "1/32", "1/16T", "1/16", "1/16.", "1/8T", "1/8", "1/8.",
                                            "1/4T", "1/4", "1/4.", "1/2T", "1/2", "1/2.", "1/1" };
    return n[std::clamp (i, 0, kNumDivisions - 1)];
}
inline double divisionBeats (int i)
{
    static const double b[kNumDivisions] = { 0.125, 1.0 / 6.0, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75,
                                             2.0 / 3.0, 1.0, 1.5, 4.0 / 3.0, 2.0, 3.0, 4.0 };
    return b[std::clamp (i, 0, kNumDivisions - 1)];
}

enum Type { Analog = 0, Digital = 1, Tape = 2 };

struct DelayParams
{
    int   division = 8;    // 1/4
    float feedback = 0.3f; // 0..0.95
    float level    = 0.8f; // 0..1
};

struct Params
{
    std::array<DelayParams, kDelays> d;
    float cross    = 0.3f;  // 0..1
    int   type     = Analog;
    float modDepth = 0.0f;  // 0..1  (x 3 ms)
    float modRate  = 0.6f;  // 0.1..5 Hz
    float mix      = 0.35f; // 0..1
};

//==============================================================================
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
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }
    void identity() { set (1, 0, 0, 1, 0, 0); }
    void lowPass (double fs, double hz, double q)
    {
        const double w = 2 * kPi * std::min (hz, 0.45 * fs) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highPass (double fs, double hz, double q)
    {
        const double w = 2 * kPi * std::min (hz, 0.45 * fs) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void lowShelf (double fs, double hz, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * hz / fs, c = std::cos (w), s = std::sin (w);
        const double sA = 2 * std::sqrt (A) * (s / 2 * std::sqrt (2.0));
        set (A * ((A + 1) - (A - 1) * c + sA), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sA),
             (A + 1) + (A - 1) * c + sA, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sA);
    }
};

//==============================================================================
class DelayLine
{
public:
    void prepare (int maxSamples) { buf.assign ((size_t) maxSamples + 8, 0.0f); w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline float read (double delay) const noexcept
    {
        const int size = (int) buf.size();
        delay = std::clamp (delay, 2.0, (double) size - 4.0);
        double rp = (double) w - delay;
        if (rp < 0.0) rp += size;
        const int i0 = (int) rp, i1 = i0 + 1 < size ? i0 + 1 : 0;
        const float f = (float) (rp - i0);
        return buf[(size_t) i0] + (buf[(size_t) i1] - buf[(size_t) i0]) * f;
    }
    inline void write (float x) noexcept { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
private:
    std::vector<float> buf;
    int w = 0;
};

//==============================================================================
// Per-delay character, applied to what's read from the line ("the repeat").
// Small-signal gain is <= 1 at every frequency, so a loop with feedback < 1
// always decays.
class Character
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { lp1.reset(); hp.reset(); }

    void setType (int t)
    {
        type = t;
        switch (t)
        {
            case Analog: lp1.lowPass (fs, 3200.0, 0.707); hp.highPass (fs, 70.0, 0.707); break;
            case Tape:   lp1.lowPass (fs, 6500.0, 0.6);   hp.highPass (fs, 45.0, 0.707); break;
            default:     lp1.identity();                  hp.identity(); break;
        }
    }

    inline double process (double x) noexcept
    {
        if (type == Digital) return x;
        x = hp.process (lp1.process (x));
        if (type == Analog)
            return std::tanh (x * 1.4) / 1.4;
        // tape: gentle asymmetric curve (adds some 2nd harmonic), unity small-signal gain
        constexpr double k = 1.6, b = 0.15;
        const double tb = std::tanh (b), slope = k * (1.0 - tb * tb);
        return (std::tanh (k * x + b) - tb) / slope;
    }

private:
    double fs = 48000.0;
    int type = Digital;
    Biquad lp1, hp;
};

//==============================================================================
class FourLineDelay
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int maxSamples = (int) std::ceil (fs * kMaxDelaySeconds + 0.01 * fs);
        for (auto& l : lines) l.prepare (maxSamples);
        for (auto& c : character) c.prepare (fs);
        glide = 1.0 - std::exp (-1.0 / (0.06 * fs));
        reset();
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        for (auto& c : character) c.reset();
        bumpL.reset(); bumpR.reset();
        modPhase = wowPhase = flutterPhase = 0.0;
        drift.fill (0.0);
        primed = false;
        lastType = -1;
    }

    void setParams (const Params& p) { params = p; }
    void setBpm (double bpm) { hostBpm = (bpm > 1.0 && bpm < 1000.0) ? bpm : 120.0; }

    std::array<std::atomic<float>, kDelays> currentMs {};

    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const Params& p = params;
        if (p.type != lastType)
        {
            for (auto& c : character) c.setType (p.type);
            if (p.type == Tape) { bumpL.lowShelf (fs, 110.0, 1.5); bumpR.lowShelf (fs, 110.0, 1.5); }
            else { bumpL.identity(); bumpR.identity(); }
            lastType = p.type;
        }

        std::array<double, kDelays> tgt {}, fb {}, lvl {};
        for (int i = 0; i < kDelays; ++i)
        {
            const auto& d = p.d[(size_t) i];
            tgt[(size_t) i] = std::clamp (divisionBeats (d.division) * 60.0 / hostBpm, 0.001, kMaxDelaySeconds) * fs;
            fb[(size_t) i]  = std::clamp ((double) d.feedback, 0.0, 0.95);
            lvl[(size_t) i] = std::clamp ((double) d.level, 0.0, 1.0);
        }
        if (! primed) { cur = tgt; primed = true; }

        const double x      = std::clamp ((double) p.cross, 0.0, 1.0) * 0.5;
        const double modAmp = std::clamp ((double) p.modDepth, 0.0, 1.0) * 0.003 * fs;
        const double modInc = std::clamp ((double) p.modRate, 0.05, 10.0) / fs;
        const double mix    = std::clamp ((double) p.mix, 0.0, 1.0);
        const double dry    = mix <= 0.5 ? 1.0 : 2.0 * (1.0 - mix);
        const double wet    = mix >= 0.5 ? 1.0 : 2.0 * mix;

        // built-in movement of the analog and tape types (in samples)
        const double wowAmp     = p.type == Tape ? 0.00025 * fs : (p.type == Analog ? 0.00008 * fs : 0.0);
        const double flutterAmp = p.type == Tape ? 0.00004 * fs : 0.0;
        const double wowInc = (p.type == Tape ? 0.55 : 0.9) / fs, flutterInc = 6.5 / fs;

        static constexpr double phaseOffset[kDelays] = { 0.0, 0.5, 0.25, 0.75 };

        for (int i = 0; i < n; ++i)
        {
            std::array<double, kDelays> dl {};
            for (int k = 0; k < kDelays; ++k)
            {
                cur[(size_t) k] += (tgt[(size_t) k] - cur[(size_t) k]) * glide;
                double m = 0.0;
                if (modAmp > 0.0) m += std::sin (2 * kPi * (modPhase + phaseOffset[k])) * modAmp;
                if (wowAmp > 0.0)
                {
                    m += std::sin (2 * kPi * (wowPhase + 0.3 * k)) * wowAmp + drift[(size_t) k];
                    if (flutterAmp > 0.0) m += std::sin (2 * kPi * (flutterPhase + 0.17 * k)) * flutterAmp;
                }
                dl[(size_t) k] = cur[(size_t) k] + m;   // modulation swings around the set time
            }
            modPhase += modInc;         if (modPhase >= 1.0) modPhase -= 1.0;
            wowPhase += wowInc;         if (wowPhase >= 1.0) wowPhase -= 1.0;
            flutterPhase += flutterInc; if (flutterPhase >= 1.0) flutterPhase -= 1.0;
            if (wowAmp > 0.0 && (i & 63) == 0) // slow random drift, tape only adds noticeable amount
                for (auto& dr : drift)
                {
                    rng = rng * 1664525u + 1013904223u;
                    const double r = ((double) (rng >> 8) / 16777216.0 - 0.5) * wowAmp * 0.6;
                    dr += (r - dr) * 0.02;
                }

            const double l = inL[i], r = inR[i];

            // first stage
            const double l1 = character[0].process (lines[0].read (dl[0]));
            const double r1 = character[2].process (lines[2].read (dl[2]));
            lines[0].write ((float) (l + fb[0] * l1));
            lines[2].write ((float) (r + fb[2] * r1));

            // second stage, fed by the first with the cross-feed
            const double l2 = character[1].process (lines[1].read (dl[1]));
            const double r2 = character[3].process (lines[3].read (dl[3]));
            lines[1].write ((float) (l1 * (1.0 - x) + r1 * x + fb[1] * l2));
            lines[3].write ((float) (r1 * (1.0 - x) + l1 * x + fb[3] * r2));

            const double wl = bumpL.process (l1 * lvl[0] + l2 * lvl[1]);
            const double wr = bumpR.process (r1 * lvl[2] + r2 * lvl[3]);

            outL[i] = (float) std::clamp (l * dry + wl * wet, -1.0, 1.0);
            outR[i] = (float) std::clamp (r * dry + wr * wet, -1.0, 1.0);
        }

        for (int k = 0; k < kDelays; ++k) currentMs[(size_t) k].store ((float) (cur[(size_t) k] * 1000.0 / fs));
    }

private:
    double fs = 48000.0, hostBpm = 120.0, glide = 0.0003;
    double modPhase = 0.0, wowPhase = 0.0, flutterPhase = 0.0;
    std::array<double, kDelays> cur {}, drift {};
    unsigned rng = 12345u;
    bool primed = false;
    int lastType = -1;
    Params params;
    std::array<DelayLine, kDelays> lines;
    std::array<Character, kDelays> character;
    Biquad bumpL, bumpR;
};

} // namespace fld
