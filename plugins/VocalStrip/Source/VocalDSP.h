// VocalDSP.h — framework-free DSP core for Vocal Strip (stage 1).
//
// Signal flow (mono; the processor folds a stereo input to mono first and
// copies the result to every output channel):
//   Input trim
//   -> Mic correction (5-band fixed curve per mic, scaled by Correction)
//   -> High-pass (12 or 24 dB/oct Butterworth)
//   -> Gate (hysteresis, hold, range)
//   -> Comp 1: peak detector, fast, parallel mix
//   -> EQ: Body shelf, Low-Mid, Mid, Presence, Air shelf
//   -> De-esser: split band (dynamic high band) or wideband, with Listen
//   -> Comp 2: RMS detector, slow, parallel mix
//   -> Output trim
//
// Kept free of JUCE so it can be tested on its own (see tests/).

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace vsdsp
{
constexpr double kPi = 3.14159265358979323846;
constexpr int kSubBlock = 32; // parameter glide / coefficient update interval

inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
inline double gainToDb (double g)  { return 20.0 * std::log10 (std::max (g, 1.0e-12)); }
inline double coefFor (double seconds, double fs) { return std::exp (-1.0 / (std::max (seconds, 1.0e-6) * fs)); }

//==============================================================================
// Single-channel biquad, Transposed Direct Form II. RBJ cookbook designs.
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0.0; }
    void setIdentity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }

    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        const double inv = 1.0 / na0;
        b0 = nb0 * inv; b1 = nb1 * inv; b2 = nb2 * inv;
        a1 = na1 * inv; a2 = na2 * inv;
    }

    static double clampFreq (double hz, double fs) { return std::clamp (hz, 10.0, 0.45 * fs); }

    void setHighPass (double fs, double hz, double q)
    {
        const double w = 2.0 * kPi * clampFreq (hz, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void setPeak (double fs, double hz, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0);
        const double w = 2.0 * kPi * clampFreq (hz, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }

    void setLowShelf (double fs, double hz, double db)
    {
        const double A = std::pow (10.0, db / 40.0);
        const double w = 2.0 * kPi * clampFreq (hz, fs) / fs, c = std::cos (w), s = std::sin (w);
        const double sA = 2.0 * std::sqrt (A) * (s / 2.0 * std::sqrt (2.0)); // slope S = 1
        set (A * ((A + 1) - (A - 1) * c + sA), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sA),
             (A + 1) + (A - 1) * c + sA, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sA);
    }

    void setHighShelf (double fs, double hz, double db)
    {
        const double A = std::pow (10.0, db / 40.0);
        const double w = 2.0 * kPi * clampFreq (hz, fs) / fs, c = std::cos (w), s = std::sin (w);
        const double sA = 2.0 * std::sqrt (A) * (s / 2.0 * std::sqrt (2.0));
        set (A * ((A + 1) + (A - 1) * c + sA), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sA),
             (A + 1) - (A - 1) * c + sA, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sA);
    }
};

//==============================================================================
// Mic correction curves: low shelf, three peaks, high shelf.
enum class MicType { Neutral = 0, SM58, SM7, MediumCondenser, LargeCondenser };
constexpr int kNumMics = 5;

struct CurveBand { double hz, q, db; };
using MicCurve = std::array<CurveBand, 5>;

inline const MicCurve& curveFor (MicType m)
{
    static const MicCurve neutral {{ { 100, 0.7, 0.0 }, { 300, 1.0, 0.0 }, { 2500, 1.0, 0.0 }, { 5000, 1.0, 0.0 }, { 10000, 0.7, 0.0 } }};
    // SM58: proximity bass, presence bump around 5 kHz, little air.
    static const MicCurve sm58    {{ { 120, 0.7, -1.5 }, { 300, 1.0, -1.0 }, { 2500, 1.0, 0.0 }, { 5000, 1.2, -1.5 }, { 10000, 0.7, 3.0 } }};
    // SM7: smooth and dark; open the presence and top.
    static const MicCurve sm7     {{ { 100, 0.7, -1.0 }, { 250, 1.0, -1.0 }, { 3500, 0.9, 2.5 }, { 6500, 1.5, 1.0 }, { 10000, 0.7, 3.5 } }};
    // Medium condenser: a little edge and sibilance.
    static const MicCurve medCond {{ { 100, 0.7, -1.0 }, { 250, 1.0, -0.5 }, { 3000, 1.5, -1.0 }, { 7000, 2.0, -1.0 }, { 12000, 0.7, 1.0 } }};
    // Large diaphragm condenser: proximity boom, low-mid mud, sibilance peak.
    static const MicCurve ldc     {{ { 100, 0.7, -2.0 }, { 300, 1.0, -2.0 }, { 3000, 2.0, -1.0 }, { 7500, 2.0, -1.5 }, { 12000, 0.7, 0.5 } }};

    switch (m)
    {
        case MicType::SM58:            return sm58;
        case MicType::SM7:             return sm7;
        case MicType::MediumCondenser: return medCond;
        case MicType::LargeCondenser:  return ldc;
        case MicType::Neutral:         return neutral;
    }
    return neutral;
}

//==============================================================================
// Noise gate. Opens when the (fast peak) level crosses Threshold, closes once it
// falls 4 dB below it and Hold has run out. Closed = Range dB down, not silence.
class Gate
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        envAtk = coefFor (0.0005, fs);
        envRel = coefFor (0.020, fs);
        openCoef = coefFor (0.001, fs);
        reset();
    }

    void reset() { env = 0.0; gainDb = 0.0; open = true; holdLeft = 0; }

    void set (bool enabled, double thresholdDb, double rangeDb, double holdMs, double releaseMs)
    {
        on = enabled;
        thrDb = thresholdDb;
        range = std::max (0.0, rangeDb);
        holdSamples = (int) (holdMs * 0.001 * fs);
        closeCoef = coefFor (releaseMs * 0.001, fs);
    }

    inline double process (double x) noexcept
    {
        const double a = std::abs (x);
        env = (a > env ? envAtk : envRel) * (env - a) + a;

        double target = 0.0;
        if (on)
        {
            const double lvl = gainToDb (env);
            if (lvl > thrDb)                { open = true; holdLeft = holdSamples; }
            else if (lvl < thrDb - kHyst)   { if (holdLeft > 0) --holdLeft; else open = false; }
            target = open ? 0.0 : -range;
        }
        gainDb = target + (gainDb - target) * (target > gainDb ? openCoef : closeCoef);
        return gainDb > -0.001 ? x : x * dbToGain (gainDb);
    }

    double reductionDb() const { return -gainDb; }

private:
    static constexpr double kHyst = 4.0;
    double fs = 48000.0, envAtk = 0, envRel = 0, openCoef = 0, closeCoef = 0;
    double env = 0.0, gainDb = 0.0, thrDb = -50.0, range = 18.0;
    bool on = false, open = true;
    int holdSamples = 0, holdLeft = 0;
};

//==============================================================================
// Feed-forward compressor, log-domain, 6 dB soft knee. The gain reduction is
// smoothed with separate attack / release (so it isn't tied to the detector).
// Peak or RMS (10 ms) detection. Automatic makeup matches the gain lost by a
// signal at -12 dBFS, so turning Threshold down doesn't just make it quieter.
// Mix blends the compressed signal with the uncompressed one (parallel).
class Compressor
{
public:
    explicit Compressor (bool rmsDetect) : rms (rmsDetect) {}

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        rmsCoef = coefFor (0.010, fs);
        reset();
    }

    void reset() { ms = 0.0; reduceDb = 0.0; }

    void set (double thresholdDb, double ratio_, double attackMs, double releaseMs)
    {
        thr = thresholdDb;
        ratio = std::max (1.0, ratio_);
        atk = coefFor (attackMs * 0.001, fs);
        rel = coefFor (releaseMs * 0.001, fs);
        makeupDb = staticReduction (-12.0);
    }

    double staticReduction (double inDb) const
    {
        const double over = inDb - thr, slope = 1.0 - 1.0 / ratio;
        if (over <= -kKnee / 2) return 0.0;
        if (over >= kKnee / 2)  return over * slope;
        return slope * (over + kKnee / 2) * (over + kKnee / 2) / (2.0 * kKnee);
    }

    // Returns the compressed (wet) sample including makeup.
    inline double process (double x) noexcept
    {
        double lvlDb;
        if (rms)
        {
            ms = rmsCoef * (ms - x * x) + x * x;
            lvlDb = 10.0 * std::log10 (ms + 1.0e-24);
        }
        else lvlDb = gainToDb (std::abs (x));

        const double want = staticReduction (lvlDb);
        reduceDb = want + (reduceDb - want) * (want > reduceDb ? atk : rel);
        return x * dbToGain (makeupDb - reduceDb);
    }

    double reductionDb() const { return reduceDb; }

private:
    static constexpr double kKnee = 6.0;
    const bool rms;
    double fs = 48000.0, rmsCoef = 0, atk = 0, rel = 0;
    double thr = -20.0, ratio = 2.0, makeupDb = 0.0;
    double ms = 0.0, reduceDb = 0.0;
};

//==============================================================================
// De-esser. The detector listens to the band above Freq (4th-order high-pass).
// When that band's level goes over Threshold it is turned down (ratio 5:1,
// at most Range dB).
//   Split: a dynamic high shelf at Freq cuts only the top. A shelf (rather
//          than adding back a phase-shifted band) is minimum phase and exactly
//          transparent when it isn't cutting. Its gain is updated every 8 samples.
//   Wide:  the whole signal is turned down.
//   Listen: outputs the band the detector hears.
class DeEsser
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        envAtk = coefFor (0.0005, fs);
        envRel = coefFor (0.060, fs);
        gAtk = coefFor (0.0008, fs);
        gRel = coefFor (0.040, fs);
        reset();
    }

    void reset() { hp1.reset(); hp2.reset(); shelf.reset(); shelf.setHighShelf (fs, freq, 0.0); shelfDb = 0.0; env = 0.0; reduceDb = 0.0; counter = 0; }

    void set (double hz, double thresholdDb, double rangeDb, bool wideband, bool listenOn)
    {
        hp1.setHighPass (fs, hz, 0.54119610);
        hp2.setHighPass (fs, hz, 1.30656296);
        if (std::abs (hz - freq) > 0.5) { freq = hz; shelfDb = 1.0e9; } // force a shelf refresh
        thr = thresholdDb; range = std::max (0.0, rangeDb); wide = wideband; listen = listenOn;
    }

    inline double process (double x) noexcept
    {
        const double band = hp2.process (hp1.process (x));
        const double a = std::abs (band);
        env = (a > env ? envAtk : envRel) * (env - a) + a;

        const double want = std::clamp ((gainToDb (env) - thr) * 0.8, 0.0, range);
        reduceDb = want + (reduceDb - want) * (want > reduceDb ? gAtk : gRel);

        if (listen) return band;
        if (wide) return reduceDb < 0.001 ? x : x * dbToGain (-reduceDb);

        if (++counter >= 8)
        {
            counter = 0;
            const double target = reduceDb < 0.01 ? 0.0 : -reduceDb;
            if (std::abs (target - shelfDb) > 0.02)
            {
                shelfDb = target;
                shelf.setHighShelf (fs, freq, target); // 0 dB gives exactly H(z) = 1
            }
        }
        return shelf.process (x);
    }

    double reductionDb() const { return reduceDb; }

private:
    double fs = 48000.0, envAtk = 0, envRel = 0, gAtk = 0, gRel = 0;
    double thr = -30.0, range = 8.0, env = 0.0, reduceDb = 0.0, freq = 6500.0, shelfDb = 0.0;
    bool wide = false, listen = false;
    int counter = 0;
    Biquad hp1, hp2, shelf;
};

//==============================================================================
struct Params
{
    float inputDb   = 0.0f;
    int   mic       = 0;        // MicType
    float micAmount = 1.0f;     // 0..1
    float hpfHz     = 80.0f;    // 20..300
    int   hpfSlope  = 1;        // 0 = 12 dB/oct, 1 = 24 dB/oct

    bool  gateOn    = false;
    float gateThrDb = -50.0f, gateRangeDb = 18.0f, gateHoldMs = 60.0f, gateRelMs = 150.0f;

    float c1ThrDb = -12.0f, c1Ratio = 4.0f, c1AtkMs = 3.0f, c1RelMs = 70.0f, c1GainDb = 0.0f, c1Mix = 1.0f;

    float bodyDb = 0.0f, bodyHz = 150.0f;
    float lmidDb = 0.0f, lmidHz = 300.0f, lmidQ = 1.2f;
    float midDb  = 0.0f, midHz  = 1000.0f, midQ = 1.0f;
    float presDb = 0.0f, presHz = 4000.0f, presQ = 1.0f;
    float airDb  = 0.0f, airHz  = 12000.0f;

    float dsHz = 6500.0f, dsThrDb = -30.0f, dsRangeDb = 8.0f;
    bool  dsWide = false, dsListen = false;

    float c2ThrDb = -20.0f, c2Ratio = 2.5f, c2AtkMs = 20.0f, c2RelMs = 200.0f, c2GainDb = 0.0f, c2Mix = 1.0f;

    float outputDb = 0.0f;
};

//==============================================================================
class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        gate.prepare (fs);
        comp1.prepare (fs);
        comp2.prepare (fs);
        deEss.prepare (fs);
        glide = std::exp (-(double) kSubBlock / (0.030 * fs)); // ~30 ms parameter glide
        first = true;
        reset();
    }

    void reset()
    {
        for (auto& b : micEq) b.reset();
        for (auto* b : { &hpf1, &hpf2, &body, &lmid, &mid, &pres, &air }) b->reset();
        gate.reset(); comp1.reset(); comp2.reset(); deEss.reset();
    }

    void setParams (const Params& p) { target = p; }

    // Meter readouts (dB of reduction), safe to read from the message thread.
    std::atomic<float> gateGrDb { 0.0f }, comp1GrDb { 0.0f }, deEssGrDb { 0.0f }, comp2GrDb { 0.0f };

    // In-place, mono.
    void process (float* x, int numSamples)
    {
        double gMax = 0, c1Max = 0, dsMax = 0, c2Max = 0;

        for (int start = 0; start < numSamples; start += kSubBlock)
        {
            const int n = std::min (kSubBlock, numSamples - start);
            update();

            const double inGain = dbToGain (cur.inputDb), outGain = dbToGain (cur.outputDb);
            const double g1 = dbToGain (cur.c1GainDb), g2 = dbToGain (cur.c2GainDb);
            const double m1 = cur.c1Mix, m2 = cur.c2Mix;

            for (int i = start; i < start + n; ++i)
            {
                double s = x[i] * inGain;
                for (auto& b : micEq) s = b.process (s);
                s = hpf2.process (hpf1.process (s));
                s = gate.process (s);

                s = (s + (comp1.process (s) - s) * m1) * g1;

                s = air.process (pres.process (mid.process (lmid.process (body.process (s)))));

                s = deEss.process (s);

                s = (s + (comp2.process (s) - s) * m2) * g2;

                x[i] = (float) (s * outGain);
            }

            gMax  = std::max (gMax,  gate.reductionDb());
            c1Max = std::max (c1Max, comp1.reductionDb());
            dsMax = std::max (dsMax, deEss.reductionDb());
            c2Max = std::max (c2Max, comp2.reductionDb());
        }

        gateGrDb.store ((float) gMax);
        comp1GrDb.store ((float) c1Max);
        deEssGrDb.store ((float) dsMax);
        comp2GrDb.store ((float) c2Max);
    }

private:
    // Float fields that glide linearly, and ones that glide in the log domain
    // (frequencies, Q, times) so sweeps sound even.
    using Field = float Params::*;
    static constexpr std::array<Field, 19> linearFields {
        &Params::inputDb, &Params::micAmount, &Params::gateRangeDb,
        &Params::c1ThrDb, &Params::c1Ratio, &Params::c1GainDb, &Params::c1Mix,
        &Params::bodyDb, &Params::lmidDb, &Params::midDb, &Params::presDb, &Params::airDb,
        &Params::dsThrDb, &Params::dsRangeDb,
        &Params::c2ThrDb, &Params::c2Ratio, &Params::c2GainDb, &Params::c2Mix, &Params::outputDb };
    static constexpr std::array<Field, 14> logFields {
        &Params::hpfHz, &Params::c1AtkMs, &Params::c1RelMs, &Params::bodyHz, &Params::lmidHz, &Params::lmidQ,
        &Params::midHz, &Params::midQ, &Params::presHz, &Params::presQ, &Params::airHz, &Params::dsHz,
        &Params::c2AtkMs, &Params::c2RelMs };

    void update()
    {
        if (first) { cur = target; micCur = curveFor ((MicType) std::clamp (target.mic, 0, kNumMics - 1)); }
        else
        {
            const double k = glide;
            for (auto f : linearFields)
                cur.*f = (float) (target.*f + (cur.*f - target.*f) * k);
            for (auto f : logFields)
            {
                const double t = std::max (1.0e-3, (double) (target.*f)), c = std::max (1.0e-3, (double) (cur.*f));
                cur.*f = (float) std::exp (std::log (t) + (std::log (c) - std::log (t)) * k);
            }
            // switches and settings that take effect immediately
            cur.mic = target.mic; cur.hpfSlope = target.hpfSlope;
            cur.gateOn = target.gateOn; cur.gateThrDb = target.gateThrDb;
            cur.gateHoldMs = target.gateHoldMs; cur.gateRelMs = target.gateRelMs;
            cur.dsWide = target.dsWide; cur.dsListen = target.dsListen;
        }

        // Mic curve glides toward the selected mic (scaled by amount) so switching is click-free
        const auto& want = curveFor ((MicType) std::clamp (target.mic, 0, kNumMics - 1));
        const double amt = std::clamp ((double) cur.micAmount, 0.0, 1.0);
        for (size_t b = 0; b < 5; ++b)
        {
            auto& c = micCur[b];
            const CurveBand t { want[b].hz, want[b].q, want[b].db * amt };
            if (first) c = t;
            else
            {
                c.hz = std::exp (std::log (t.hz) + (std::log (c.hz) - std::log (t.hz)) * glide);
                c.q  = t.q  + (c.q  - t.q)  * glide;
                c.db = t.db + (c.db - t.db) * glide;
            }
            if (b == 0)      micEq[b].setLowShelf  (fs, c.hz, c.db);
            else if (b == 4) micEq[b].setHighShelf (fs, c.hz, c.db);
            else             micEq[b].setPeak      (fs, c.hz, c.q, c.db);
        }
        first = false;

        if (cur.hpfSlope == 0)
        {
            hpf1.setHighPass (fs, cur.hpfHz, 0.70710678);
            hpf2.setIdentity();
        }
        else
        {
            hpf1.setHighPass (fs, cur.hpfHz, 0.54119610);
            hpf2.setHighPass (fs, cur.hpfHz, 1.30656296);
        }

        gate.set (cur.gateOn, cur.gateThrDb, cur.gateRangeDb, cur.gateHoldMs, cur.gateRelMs);
        comp1.set (cur.c1ThrDb, cur.c1Ratio, cur.c1AtkMs, cur.c1RelMs);
        body.setLowShelf (fs, cur.bodyHz, cur.bodyDb);
        lmid.setPeak (fs, cur.lmidHz, cur.lmidQ, cur.lmidDb);
        mid.setPeak  (fs, cur.midHz,  cur.midQ,  cur.midDb);
        pres.setPeak (fs, cur.presHz, cur.presQ, cur.presDb);
        air.setHighShelf (fs, cur.airHz, cur.airDb);
        deEss.set (cur.dsHz, cur.dsThrDb, cur.dsRangeDb, cur.dsWide, cur.dsListen);
        comp2.set (cur.c2ThrDb, cur.c2Ratio, cur.c2AtkMs, cur.c2RelMs);
    }

    double fs = 48000.0, glide = 0.0;
    bool first = true;
    Params target, cur;

    std::array<Biquad, 5> micEq;
    std::array<CurveBand, 5> micCur {};
    Biquad hpf1, hpf2, body, lmid, mid, pres, air;
    Gate gate;
    Compressor comp1 { false }, comp2 { true };
    DeEsser deEss;
};

} // namespace vsdsp
