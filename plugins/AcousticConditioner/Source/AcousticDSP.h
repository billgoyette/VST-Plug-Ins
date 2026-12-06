// AcousticDSP.h — framework-free DSP core for the Acoustic Conditioner.
//
// Signal flow (per channel, stereo-linked dynamics):
//   Input trim / polarity
//   -> Low Cut (24 dB/oct Butterworth)
//   -> Notch (feedback / boom notch, variable depth + width)
//   -> Boom Tamer   (dynamic low-mid cut, level-independent detection)
//   -> Quack Tamer  (dynamic upper-mid cut for piezo "quack")
//   -> 5-band EQ (Bass shelf, Low-Mid, sweepable Mid, Presence, Treble shelf) + Air shelf
//   -> Hi Cut (12 dB/oct)
//   -> One-knob Compressor (soft knee, auto makeup)
//   -> Blend (dry/wet) -> Output
//
// Kept free of JUCE so it can be unit-tested on its own.

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace acdsp
{
constexpr double kPi = 3.14159265358979323846;
constexpr int kMaxChannels = 2;
constexpr int kSubBlock = 32; // coefficient update interval in samples

inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
inline double gainToDb (double g)  { return 20.0 * std::log10 (std::max (g, 1.0e-12)); }

//==============================================================================
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::array<double, kMaxChannels> z1 {}, z2 {};

    void reset() { z1.fill (0.0); z2.fill (0.0); }

    inline double process (double x, int ch) noexcept
    {
        // Transposed Direct Form II
        const double y = b0 * x + z1[(size_t) ch];
        z1[(size_t) ch] = b1 * x - a1 * y + z2[(size_t) ch];
        z2[(size_t) ch] = b2 * x - a2 * y;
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

    void setLowPass (double fs, double hz, double q)
    {
        const double w = 2.0 * kPi * clampFreq (hz, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void setBandPass (double fs, double hz, double q) // 0 dB peak gain
    {
        const double w = 2.0 * kPi * clampFreq (hz, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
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
        const double al = s / 2.0 * std::sqrt (2.0); // shelf slope S = 1
        const double sA = 2.0 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + sA),
             2 * A * ((A - 1) - (A + 1) * c),
             A * ((A + 1) - (A - 1) * c - sA),
             (A + 1) + (A - 1) * c + sA,
             -2 * ((A - 1) + (A + 1) * c),
             (A + 1) + (A - 1) * c - sA);
    }

    void setHighShelf (double fs, double hz, double db)
    {
        const double A = std::pow (10.0, db / 40.0);
        const double w = 2.0 * kPi * clampFreq (hz, fs) / fs, c = std::cos (w), s = std::sin (w);
        const double al = s / 2.0 * std::sqrt (2.0);
        const double sA = 2.0 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + sA),
             -2 * A * ((A - 1) + (A + 1) * c),
             A * ((A + 1) + (A - 1) * c - sA),
             (A + 1) - (A - 1) * c + sA,
             2 * ((A - 1) - (A + 1) * c),
             (A + 1) - (A - 1) * c - sA);
    }
};

//==============================================================================
struct Params
{
    float inputDb      = 0.0f;
    bool  invert       = false;
    float lowCutHz     = 40.0f;    // 20..400
    float notchHz      = 120.0f;   // 50..500
    float notchDepthDb = 0.0f;     // 0..18 (cut)
    float notchQ       = 4.0f;     // 1..12
    float boomHz       = 180.0f;   // 80..400
    float boomAmt      = 0.0f;     // 0..1
    float quackHz      = 1200.0f;  // 600..3000
    float quackAmt     = 0.0f;     // 0..1
    float bassDb       = 0.0f;     // +-12, shelf 100 Hz
    float lowMidDb     = 0.0f;     // +-12, peak 250 Hz
    float midDb        = 0.0f;     // +-12, sweepable
    float midHz        = 800.0f;   // 200..5000
    float midQ         = 1.0f;     // 0.4..4
    float presenceDb   = 0.0f;     // +-12, peak 3.5 kHz
    float trebleDb     = 0.0f;     // +-12, shelf 8 kHz
    float airDb        = 0.0f;     // 0..+9, shelf 14 kHz
    float hiCutHz      = 20000.0f; // 3000..20000
    float comp         = 0.0f;     // 0..1
    float blend        = 1.0f;     // 0..1
    float outputDb     = 0.0f;     // +-18
};

//==============================================================================
// Dynamic band cut ("tamer"). It listens to how much of the signal's energy sits
// in the band, keeps a ~2 s running average of that share, and cuts only when a
// note or attack pushes the band above its own average: the low note that blooms
// off the body resonance, or the pick attack that quacks on a piezo. Steady
// overall tone is left to the EQ, so the tamer doesn't just act as a fixed cut.
class DynamicBand
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        setTimes (200.0);
        slowCoef = std::exp (-(double) kSubBlock / (2.0 * fs));
        reset();
    }

    void reset()
    {
        detector.reset(); cutFilter.reset();
        bandEnv = fullEnv = 0.0; cutDb = 0.0; slowRel = 0.0; haveSlow = false;
    }

    // Called once per sub-block before processing it.
    void update (double hz, double amount)
    {
        if (std::abs (hz - freq) > 0.5) setTimes (hz);
        freq = hz; amt = std::clamp (amount, 0.0, 1.0);
        detector.setBandPass (fs, freq, 1.4);

        double target = 0.0;
        if (fullEnv > 1.0e-7) // ~ -70 dBFS gate: ignore silence and tails
        {
            // band share of total energy, averaged linearly (a dB average would
            // sit low on fluctuating material and bias toward cutting)
            const double share = (bandEnv + 1.0e-12) / fullEnv;
            if (! haveSlow) { slowRel = share; haveSlow = true; }
            slowRel = share + (slowRel - share) * slowCoef;

            if (amt > 0.0005)
            {
                const double excess = 10.0 * std::log10 (share / slowRel);
                const double thr    = 3.0 - 2.0 * amt;      // more amount = more sensitive
                const double slope  = 1.0 + 2.0 * amt;
                target = std::clamp ((excess - thr) * slope, 0.0, 12.0 * amt);
            }
        }
        cutDb += (target - cutDb) * 0.35; // light smoothing between sub-blocks
        cutFilter.setPeak (fs, freq, 1.2, -cutDb);
    }

    // Feed the detector with one (mono-summed) sample.
    inline void detect (double monoIn) noexcept
    {
        const double b  = detector.process (monoIn, 0);
        const double b2 = b * b, f2 = monoIn * monoIn;
        bandEnv = (b2 > bandEnv ? atk : rel) * (bandEnv - b2) + b2;
        fullEnv = (f2 > fullEnv ? atk : rel) * (fullEnv - f2) + f2;
    }

    inline double process (double x, int ch) noexcept { return cutFilter.process (x, ch); }

    double currentCutDb() const { return cutDb; }

private:
    // Detector timing follows the band: several cycles of attack so waveform
    // ripple isn't mistaken for a level jump (a 110 Hz cycle is ~9 ms).
    void setTimes (double hz)
    {
        const double attackSec  = std::max (0.015, 8.0 / hz);
        const double releaseSec = std::max (0.150, 24.0 / hz);
        atk = std::exp (-1.0 / (attackSec * fs));
        rel = std::exp (-1.0 / (releaseSec * fs));
    }

    double fs = 48000.0, atk = 0.0, rel = 0.0, slowCoef = 0.0, freq = -1.0, amt = 0.0;
    double bandEnv = 0.0, fullEnv = 0.0, cutDb = 0.0, slowRel = 0.0;
    bool haveSlow = false;
    Biquad detector, cutFilter;
};

//==============================================================================
// One-knob compressor in the spirit of acoustic DI preamp comps:
// as the knob goes up, threshold drops and ratio rises, with auto makeup.
class OneKnobComp
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        atk = std::exp (-1.0 / (0.008 * fs));
        rel = std::exp (-1.0 / (0.140 * fs));
        reset();
    }

    void reset() { envDb = -120.0; grDb = 0.0; }

    void setAmount (double a)
    {
        amount    = std::clamp (a, 0.0, 1.0);
        threshDb  = -6.0 - 18.0 * amount;
        ratio     = 1.5 + 2.5 * amount;
        makeupDb  = amount > 0.0005 ? -threshDb * (1.0 - 1.0 / ratio) * 0.5 : 0.0;
    }

    // Returns the linear gain to apply for a sample whose linked peak is `peak`.
    inline double computeGain (double peak) noexcept
    {
        if (amount <= 0.0005) { grDb = 0.0; return 1.0; }

        const double inDb = gainToDb (peak);
        envDb = (inDb > envDb ? atk : rel) * (envDb - inDb) + inDb;

        const double knee = 6.0, over = envDb - threshDb;
        double reduce;
        if (over <= -knee / 2)      reduce = 0.0;
        else if (over >= knee / 2)  reduce = over * (1.0 - 1.0 / ratio);
        else                        reduce = (1.0 - 1.0 / ratio) * (over + knee / 2) * (over + knee / 2) / (2.0 * knee);

        grDb = reduce;
        return dbToGain (makeupDb - reduce);
    }

    double currentGrDb() const { return grDb; }

private:
    double fs = 48000.0, atk = 0.0, rel = 0.0;
    double amount = 0.0, threshDb = -6.0, ratio = 1.5, makeupDb = 0.0;
    double envDb = -120.0, grDb = 0.0;
};

//==============================================================================
class Conditioner
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        boom.prepare (fs);
        quack.prepare (fs);
        comp.prepare (fs);
        smoothCoef = std::exp (-(double) kSubBlock / (0.030 * fs)); // ~30 ms parameter glide
        firstBlock = true;
        reset();
    }

    void reset()
    {
        for (auto* f : allFilters()) f->reset();
        boom.reset(); quack.reset(); comp.reset();
    }

    void setParams (const Params& p) { target = p; }

    // Meter readouts (dB of reduction), safe to read from another thread.
    std::atomic<float> boomCutDb { 0.0f }, quackCutDb { 0.0f }, compGrDb { 0.0f };

    void process (float* const* channels, int numChannels, int numSamples)
    {
        numChannels = std::min (numChannels, kMaxChannels);
        if (numChannels <= 0) return;

        double maxComp = 0.0, maxBoom = 0.0, maxQuack = 0.0;

        for (int start = 0; start < numSamples; start += kSubBlock)
        {
            const int n = std::min (kSubBlock, numSamples - start);
            updateSmoothedAndCoefficients();

            const double inGain  = dbToGain (cur.inputDb) * (target.invert ? -1.0 : 1.0);
            const double outGain = dbToGain (cur.outputDb);
            const double wet = cur.blend, dry = 1.0 - cur.blend;

            for (int i = start; i < start + n; ++i)
            {
                double x[kMaxChannels] {}, d[kMaxChannels] {};
                double mono = 0.0;

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    double s = channels[ch][i] * inGain;
                    d[ch] = s;
                    s = lowCut1.process (s, ch);
                    s = lowCut2.process (s, ch);
                    s = notch.process (s, ch);
                    x[ch] = s;
                    mono += s;
                }
                mono /= numChannels;
                boom.detect (mono);
                quack.detect (mono);

                double peak = 0.0;
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    double s = x[ch];
                    s = boom.process (s, ch);
                    s = quack.process (s, ch);
                    s = bass.process (s, ch);
                    s = lowMid.process (s, ch);
                    s = mid.process (s, ch);
                    s = presence.process (s, ch);
                    s = treble.process (s, ch);
                    s = air.process (s, ch);
                    s = hiCut.process (s, ch);
                    x[ch] = s;
                    peak = std::max (peak, std::abs (s));
                }

                const double g = comp.computeGain (peak);
                maxComp = std::max (maxComp, comp.currentGrDb());

                for (int ch = 0; ch < numChannels; ++ch)
                    channels[ch][i] = (float) ((x[ch] * g * wet + d[ch] * dry) * outGain);
            }

            maxBoom  = std::max (maxBoom,  boom.currentCutDb());
            maxQuack = std::max (maxQuack, quack.currentCutDb());
        }

        boomCutDb.store ((float) maxBoom);
        quackCutDb.store ((float) maxQuack);
        compGrDb.store ((float) maxComp);
    }

private:
    struct Smoothed
    {
        double inputDb, lowCutHz, notchHz, notchDepthDb, notchQ, boomHz, boomAmt, quackHz, quackAmt,
               bassDb, lowMidDb, midDb, midHz, midQ, presenceDb, trebleDb, airDb, hiCutHz, comp, blend, outputDb;
    };

    static Smoothed fromParams (const Params& p)
    {
        return { p.inputDb, p.lowCutHz, p.notchHz, p.notchDepthDb, p.notchQ, p.boomHz, p.boomAmt, p.quackHz,
                 p.quackAmt, p.bassDb, p.lowMidDb, p.midDb, p.midHz, p.midQ, p.presenceDb, p.trebleDb, p.airDb,
                 p.hiCutHz, p.comp, p.blend, p.outputDb };
    }

    void updateSmoothedAndCoefficients()
    {
        const Smoothed t = fromParams (target);
        if (firstBlock) { cur = t; firstBlock = false; }
        else
        {
            const double k = smoothCoef;
            auto glide = [k] (double& c, double tv) { c = tv + (c - tv) * k; };
            // Frequencies glide in the log domain so sweeps sound even.
            auto glideLog = [k] (double& c, double tv) { c = std::exp (std::log (tv) + (std::log (c) - std::log (tv)) * k); };

            glide (cur.inputDb, t.inputDb);       glideLog (cur.lowCutHz, t.lowCutHz);
            glideLog (cur.notchHz, t.notchHz);    glide (cur.notchDepthDb, t.notchDepthDb);
            glideLog (cur.notchQ, t.notchQ);      glideLog (cur.boomHz, t.boomHz);
            glide (cur.boomAmt, t.boomAmt);       glideLog (cur.quackHz, t.quackHz);
            glide (cur.quackAmt, t.quackAmt);     glide (cur.bassDb, t.bassDb);
            glide (cur.lowMidDb, t.lowMidDb);     glide (cur.midDb, t.midDb);
            glideLog (cur.midHz, t.midHz);        glideLog (cur.midQ, t.midQ);
            glide (cur.presenceDb, t.presenceDb); glide (cur.trebleDb, t.trebleDb);
            glide (cur.airDb, t.airDb);           glideLog (cur.hiCutHz, t.hiCutHz);
            glide (cur.comp, t.comp);             glide (cur.blend, t.blend);
            glide (cur.outputDb, t.outputDb);
        }

        // 4th-order Butterworth high-pass = two 2nd-order sections
        lowCut1.setHighPass (fs, cur.lowCutHz, 0.54119610);
        lowCut2.setHighPass (fs, cur.lowCutHz, 1.30656296);
        notch.setPeak (fs, cur.notchHz, cur.notchQ, -cur.notchDepthDb);
        boom.update (cur.boomHz, cur.boomAmt);
        quack.update (cur.quackHz, cur.quackAmt);
        bass.setLowShelf (fs, 100.0, cur.bassDb);
        lowMid.setPeak (fs, 250.0, 1.0, cur.lowMidDb);
        mid.setPeak (fs, cur.midHz, cur.midQ, cur.midDb);
        presence.setPeak (fs, 3500.0, 0.9, cur.presenceDb);
        treble.setHighShelf (fs, 8000.0, cur.trebleDb);
        air.setHighShelf (fs, 14000.0, cur.airDb);
        if (cur.hiCutHz >= 19900.0) hiCut.set (1, 0, 0, 1, 0, 0); // fully open = transparent
        else                        hiCut.setLowPass (fs, cur.hiCutHz, 0.70710678);
        comp.setAmount (cur.comp);
    }

    std::array<Biquad*, 10> allFilters()
    {
        return { &lowCut1, &lowCut2, &notch, &bass, &lowMid, &mid, &presence, &treble, &air, &hiCut };
    }

    double fs = 48000.0, smoothCoef = 0.0;
    bool firstBlock = true;
    Params target;
    Smoothed cur {};

    Biquad lowCut1, lowCut2, notch, bass, lowMid, mid, presence, treble, air, hiCut;
    DynamicBand boom, quack;
    OneKnobComp comp;
};

} // namespace acdsp
