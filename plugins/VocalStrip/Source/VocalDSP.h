// VocalDSP.h — framework-free DSP modules for Vocal Strip
// (filters, gate, compressors, de-esser). The effects are in VocalFX.h and the
// whole chain is assembled in VocalEngine.h.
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

    void setLowPass (double fs, double hz, double q)
    {
        const double w = 2.0 * kPi * clampFreq (hz, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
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

} // namespace vsdsp
