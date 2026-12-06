// CrossDelayDSP.h — framework-free DSP for the Cross Delay.
//
// Two circular delay lines A and B. Each read passes through a fixed 150 Hz
// one-pole high-pass, a unity-normalised tanh saturator ("Dirt") and a one-pole
// low-pass ("Damping"). Each line regenerates itself (Feedback) AND the other
// line (Cross), so the repeats morph between the two times rather than decaying
// through one fixed rhythm.
//
//   delayedA = read(bufA, timeA + modA)         delayedB = read(bufB, timeB + modB)
//   nodeA    = damp(sat(hp(delayedA)))          nodeB    = damp(sat(hp(delayedB)))
//   bufA[w]  = feedL + nodeA*fb + nodeB*cross   bufB[w]  = feedR + nodeB*fb + nodeA*cross
//   wetL     = nodeA*panL_A + nodeB*panL_B      wetR     = nodeA*panR_A + nodeB*panR_B
//   out      = in*dry + wet*wetGain  (clamped to +-1)
//
// Stability: feedback + cross is scaled so the total loop gain never exceeds
// 0.92. Every block in the loop has gain <= 1 (HP, LP, tanh(x*d)/d), so the
// recirculating energy always decays.

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace xdelay
{
constexpr double kPi = 3.14159265358979323846;

// Division table, in beats.
constexpr int kNumDivisions = 10;
inline const char* divisionName (int i)
{
    static const char* names[kNumDivisions] = { "1/32", "1/16", "1/16.", "1/8", "1/8.",
                                                "1/4", "1/4.", "1/2", "1/2.", "1/1" };
    return names[std::clamp (i, 0, kNumDivisions - 1)];
}
inline double divisionBeats (int i)
{
    static const double beats[kNumDivisions] = { 0.125, 0.25, 0.375, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0 };
    return beats[std::clamp (i, 0, kNumDivisions - 1)];
}

struct Params
{
    bool  syncA = true,  syncB = true;
    int   divA  = 5,     divB  = 4;        // 1/4 and 1/8.
    float msA   = 500.0f, msB  = 375.0f;   // used when not synced
    float feedback = 0.35f;                // 0..0.9
    float cross    = 0.30f;                // 0..0.9
    float modDepth = 0.25f;                // 0..1 (x 2.5 ms)
    float modRate  = 0.8f;                 // 0.1..5 Hz
    float dirt     = 0.25f;                // 0..1
    float damping  = 0.40f;                // 0..1
    float width    = 0.85f;                // 0..1
    float mix      = 0.40f;                // 0..1
};

//==============================================================================
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        buf.assign ((size_t) maxSamples + 8, 0.0f);
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }

    // Linear-interpolated read `delay` samples behind the write head.
    inline float read (double delay) const noexcept
    {
        const int size = (int) buf.size();
        delay = std::clamp (delay, 4.0, (double) size - 4.0);
        double rp = (double) w - delay;
        while (rp < 0.0) rp += size;
        const int i0 = (int) rp;
        const int i1 = (i0 + 1) % size;
        const float frac = (float) (rp - i0);
        return buf[(size_t) i0] + (buf[(size_t) i1] - buf[(size_t) i0]) * frac;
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
// Fixed 150 Hz one-pole HP -> unity-normalised tanh -> one-pole LP (damping).
struct LoopFilter
{
    double hpState = 0, xPrev = 0, lpState = 0;
    void reset() { hpState = xPrev = lpState = 0; }

    inline double process (double x, double hpAlpha, double drive, double lpCoef) noexcept
    {
        const double hp = hpAlpha * (hpState + x - xPrev);
        hpState = hp; xPrev = x;
        const double sat = std::tanh (hp * drive) / drive;
        lpState += (sat - lpState) * lpCoef;
        return lpState;
    }
};

//==============================================================================
class CrossDelay
{
public:
    static constexpr double kMaxDelaySeconds = 8.0; // 1/1 at 30 BPM; 4000 ms absolute

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int maxSamples = (int) std::ceil (fs * kMaxDelaySeconds + 0.0025 * fs + 16);
        lineA.prepare (maxSamples);
        lineB.prepare (maxSamples);
        const double rc = 1.0 / (2.0 * kPi * 150.0);
        hpAlpha = rc / (rc + 1.0 / fs);
        reset();
    }

    void reset()
    {
        lineA.clear(); lineB.clear();
        filtA.reset(); filtB.reset();
        phase = 0.0;
        timeA = targetSamples (true);
        timeB = targetSamples (false);
        primed = false;
    }

    void setParams (const Params& p) { params = p; }
    void setBpm (double bpm) { hostBpm = (bpm > 1.0 && bpm < 1000.0) ? bpm : 120.0; }

    // Readouts for the UI (ms of the current, smoothed delay times).
    std::atomic<float> currentMsA { 0.0f }, currentMsB { 0.0f }, loopGain { 0.0f };
    std::atomic<bool>  loopLimited { false };

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
    {
        const Params& p = params;

        if (! primed) { timeA = targetSamples (true); timeB = targetSamples (false); primed = true; }
        const double tgtA = targetSamples (true);
        const double tgtB = targetSamples (false);

        // ---- stability clamp ----
        double fb = std::clamp ((double) p.feedback, 0.0, 0.9);
        double cr = std::clamp ((double) p.cross, 0.0, 0.9);
        const double sum = fb + cr;
        const double scale = sum > 0.92 ? 0.92 / sum : 1.0;
        fb *= scale; cr *= scale;
        loopGain.store ((float) (fb + cr));
        loopLimited.store (scale < 1.0);

        const double drive  = 1.0 + std::clamp ((double) p.dirt, 0.0, 1.0) * 3.5;
        const double cutoff = 18000.0 * std::pow (1100.0 / 18000.0, std::clamp ((double) p.damping, 0.0, 1.0));
        const double lpCoef = 1.0 - std::exp (-2.0 * kPi * std::min (cutoff, 0.49 * fs) / fs);
        const double modAmp = std::clamp ((double) p.modDepth, 0.0, 1.0) * 0.0025 * fs;
        const double phInc  = 2.0 * kPi * std::clamp ((double) p.modRate, 0.05, 10.0) / fs;

        const double width = std::clamp ((double) p.width, 0.0, 1.0);
        const double ang   = (0.5 - 0.5 * width) * kPi / 2.0;
        const double panLA = std::cos (ang), panRA = std::sin (ang);
        const double panLB = std::sin (ang), panRB = std::cos (ang);

        const double mix = std::clamp ((double) p.mix, 0.0, 1.0);
        const double dry = mix <= 0.5 ? 1.0 : 2.0 * (1.0 - mix);
        const double wet = mix >= 0.5 ? 1.0 : 2.0 * mix;

        for (int i = 0; i < numSamples; ++i)
        {
            // glide toward tempo / division / ms changes
            timeA += (tgtA - timeA) * 0.001;
            timeB += (tgtB - timeB) * 0.001;

            const double s = std::sin (phase), c = std::cos (phase);
            phase += phInc;
            if (phase > 2.0 * kPi) phase -= 2.0 * kPi;

            const double delayedA = lineA.read (std::max (4.0, timeA + s * modAmp));
            const double delayedB = lineB.read (std::max (4.0, timeB + c * modAmp));

            const double nodeA = filtA.process (delayedA, hpAlpha, drive, lpCoef);
            const double nodeB = filtB.process (delayedB, hpAlpha, drive, lpCoef);

            const double l = inL[i], r = inR[i];
            const double mono  = 0.5 * (l + r);
            const double feedL = mono * (1.0 - width) + l * width;
            const double feedR = mono * (1.0 - width) + r * width;

            lineA.write ((float) (feedL + nodeA * fb + nodeB * cr));
            lineB.write ((float) (feedR + nodeB * fb + nodeA * cr));

            const double wetL = nodeA * panLA + nodeB * panLB;
            const double wetR = nodeA * panRA + nodeB * panRB;

            outL[i] = (float) std::clamp (l * dry + wetL * wet, -1.0, 1.0);
            outR[i] = (float) std::clamp (r * dry + wetR * wet, -1.0, 1.0);
        }

        currentMsA.store ((float) (timeA * 1000.0 / fs));
        currentMsB.store ((float) (timeB * 1000.0 / fs));
    }

    double targetMs (bool a) const { return targetSamples (a) * 1000.0 / fs; }

private:
    double targetSamples (bool a) const
    {
        const bool sync = a ? params.syncA : params.syncB;
        double secs = sync ? divisionBeats (a ? params.divA : params.divB) * (60.0 / hostBpm)
                           : (a ? params.msA : params.msB) / 1000.0;
        secs = std::min (secs, kMaxDelaySeconds);
        return std::max (4.0, secs * fs);
    }

    double fs = 48000.0, hostBpm = 120.0, hpAlpha = 0.98, phase = 0.0;
    double timeA = 24000.0, timeB = 18000.0;
    bool primed = false;
    Params params;
    DelayLine lineA, lineB;
    LoopFilter filtA, filtB;
};

} // namespace xdelay
