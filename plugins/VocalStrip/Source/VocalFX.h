// VocalFX.h — the effects for Vocal Strip (stages 3-5), framework-free:
//   Exciter      upper harmonics above Tune (vocal retune of Acoustic Conditioner's)
//   Doubler      mono -> stereo: two short modulated taps with slow pitch/timing drift
//   StereoDelay  tempo-synced main delay, ping-pong, modulation, filtered feedback
//   Slapback     single short echo, no feedback
//   VocalReverb  plate / room / hall on an 8-line feedback delay network
//   Ducker       envelope of the dry vocal -> gain for the effects return
#pragma once

#include "VocalDSP.h"
#include <vector>

namespace vsdsp
{
//==============================================================================
// Delay buffer with 4-point Hermite (modulated reads) or integer reads.
class DelayLine
{
public:
    void prepare (int maxSamples) { buf.assign ((size_t) std::max (16, maxSamples) + 8, 0.0f); w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }

    inline void write (float x) noexcept { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }

    // d = samples back from the most recent write (>= 2 for the interpolator)
    inline float read (double d) const noexcept
    {
        const int n = (int) buf.size();
        d = std::clamp (d, 2.0, (double) n - 4.0);
        const int di = (int) d;
        const float f = (float) (d - di);
        auto at = [&] (int k) { int i = w - k; if (i < 0) i += n; return buf[(size_t) i]; };
        // samples at delays di-1 (newest of the four), di, di+1, di+2
        const float xm1 = at (di - 1), x0 = at (di), x1 = at (di + 1), x2 = at (di + 2);
        const float c = (x1 - xm1) * 0.5f, v = x0 - x1, ww = c + v, a = ww + v + (x2 - x0) * 0.5f, bn = ww + a;
        return (((a * f) - bn) * f + c) * f + x0;
    }

    inline float readInt (int d) const noexcept
    {
        const int n = (int) buf.size();
        int i = w - std::clamp (d, 1, n - 1);
        if (i < 0) i += n;
        return buf[(size_t) i];
    }

private:
    std::vector<float> buf;
    int w = 0;
};

// TPT one-pole low-pass / high-pass
struct OnePole
{
    double g = 1.0, s = 0.0;
    void set (double fs, double hz) { const double w = std::tan (kPi * std::clamp (hz, 5.0, 0.45 * fs) / fs); g = w / (1.0 + w); }
    void reset() { s = 0.0; }
    inline double lp (double x) noexcept { const double v = (x - s) * g; const double y = v + s; s = y + v; return y; }
    inline double hp (double x) noexcept { return x - lp (x); }
};

//==============================================================================
// tanh waveshaper with first-order antiderivative anti-aliasing (ADAA) and a
// bias for even harmonics. Same design as Acoustic Conditioner's.
class AdaaShaper
{
public:
    void reset() { xPrev = 0.0; fPrev = F (0.0); }
    void setBias (double b) { bias = b; tb = std::tanh (b); fPrev = F (xPrev); }

    inline double process (double x) noexcept
    {
        const double Fx = F (x), dx = x - xPrev;
        const double y = std::abs (dx) > 1.0e-5 ? (Fx - fPrev) / dx : f (0.5 * (x + xPrev));
        xPrev = x; fPrev = Fx;
        return y;
    }

private:
    static double logCosh (double v) { const double a = std::abs (v); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531; }
    double f (double x) const { return std::tanh (x + bias) - tb; }
    double F (double x) const { return logCosh (x + bias) - x * tb; }
    double bias = 0.0, tb = 0.0, xPrev = 0.0, fPrev = 0.0;
};

//==============================================================================
// Exciter: the band above Tune is driven through the shaper and only the new
// harmonics are added back (high-passed again so nothing lands below Tune),
// plus a small minimum-phase shelf. Amount 0 is exactly transparent.
class Exciter
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { for (auto* b : { &in1, &in2, &out1, &shelf }) b->reset(); shaper.reset(); shaper.setBias (0.3); }

    void set (double tuneHz, double amount01)
    {
        amt = std::clamp (amount01, 0.0, 1.0);
        in1.setHighPass (fs, tuneHz, 0.70710678);
        in2.setHighPass (fs, tuneHz, 0.70710678);
        out1.setHighPass (fs, tuneHz, 0.70710678);
        shelf.setHighShelf (fs, tuneHz * 1.5, 2.0 * amt);
    }

    inline double process (double x) noexcept
    {
        if (amt < 1.0e-4) { in2.process (in1.process (x)); return x; } // keep the filters warm
        const double band = in2.process (in1.process (x));
        constexpr double k = 8.0;
        const double harm = shaper.process (band * k) / k - band; // distortion products only
        return shelf.process (x) + out1.process (harm * amt * 2.5);
    }

private:
    double fs = 48000.0, amt = 0.0;
    Biquad in1, in2, out1, shelf;
    AdaaShaper shaper;
};

//==============================================================================
// Doubler: two taps on one delay line, at Time and Time x 1.37 so the two
// sides never line up. Each tap drifts with two slow sines whose depths are
// set so the peak pitch deviation equals Detune (cents); the drift also moves
// the timing a few ms. The taps are band-limited (150 Hz - 8 kHz) so they sit
// behind the lead, then panned left / right by Width (equal power).
class Doubler
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare ((int) (0.12 * fs) + 64);
        hpL.setHighPass (fs, 150.0, 0.70710678); hpR.setHighPass (fs, 150.0, 0.70710678);
        lpL.set (fs, 8000.0); lpR.set (fs, 8000.0);
        reset();
    }

    void reset() { line.clear(); hpL.reset(); hpR.reset(); lpL.reset(); lpR.reset(); ph = { 0.0, 0.27, 0.51, 0.83 }; }

    void set (double timeMs, double detuneCents, double width01)
    {
        baseL = std::max (1.0, timeMs * 0.001 * fs);
        baseR = baseL * 1.37;
        // a sine of frequency f and depth A seconds bends pitch by 2*pi*f*A
        const double ratioDev = std::max (0.0, detuneCents) * 0.69314718 / 1200.0;
        for (int k = 0; k < 4; ++k)
            depth[(size_t) k] = 0.5 * ratioDev / (2.0 * kPi * kRates[k]) * fs;
        const double theta = (1.0 - std::clamp (width01, 0.0, 1.0)) * kPi * 0.25; // pi/4 = centre
        gNear = std::cos (theta); gFar = std::sin (theta);
    }

    inline void process (double x, double& outL, double& outR) noexcept
    {
        line.write ((float) x);
        double m[4];
        for (int k = 0; k < 4; ++k)
        {
            ph[(size_t) k] += kRates[k] / fs;
            if (ph[(size_t) k] >= 1.0) ph[(size_t) k] -= 1.0;
            m[k] = std::sin (2.0 * kPi * ph[(size_t) k]) * depth[(size_t) k];
        }
        const double a = lpL.lp (hpL.process (line.read (baseL + m[0] + m[1])));
        const double b = lpR.lp (hpR.process (line.read (baseR + m[2] + m[3])));
        outL = a * gNear + b * gFar;
        outR = b * gNear + a * gFar;
    }

private:
    static constexpr double kRates[4] = { 0.31, 0.57, 0.43, 0.69 }; // Hz, L pair then R pair
    double fs = 48000.0, baseL = 600, baseR = 800, gNear = 1.0, gFar = 0.0;
    std::array<double, 4> depth {}, ph {};
    DelayLine line;
    Biquad hpL, hpR;
    OnePole lpL, lpR;
};

//==============================================================================
// Main delay. Two lines (L, R). Normal: both lines hear the input and feed back
// into themselves. Ping-pong: the input goes into L only and each line feeds
// the other, so the repeats bounce L, R, L... Low cut / high cut sit in the
// loop (every repeat gets darker and thinner) and a soft clip keeps high
// feedback from running away. Modulation is a slow sine, opposite on L and R.
// The delay time glides (~60 ms) so tempo changes and knob moves don't click.
class StereoDelay
{
public:
    static constexpr double kMaxMs = 2000.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int n = (int) ((kMaxMs + 20.0) * 0.001 * fs) + 64;
        lineL.prepare (n); lineR.prepare (n);
        smooth = coefFor (0.060, fs);
        reset();
    }

    void reset()
    {
        lineL.clear(); lineR.clear();
        for (auto* b : { &loL, &loR, &hiL, &hiR }) b->reset();
        ph = 0.0; dCur = -1.0;
    }

    void set (double timeMs, double feedback01, bool pingPong, double mod01, double lowCutHz, double highCutHz)
    {
        dTarget = std::clamp (timeMs, 1.0, kMaxMs) * 0.001 * fs;
        fb = std::clamp (feedback01, 0.0, 0.95);
        ping = pingPong;
        modDepth = std::clamp (mod01, 0.0, 1.0) * 0.0025 * fs; // up to 2.5 ms at 0.45 Hz (~25 cents)
        loL.setHighPass (fs, lowCutHz, 0.70710678);  loR.setHighPass (fs, lowCutHz, 0.70710678);
        hiL.setLowPass (fs, highCutHz, 0.70710678);  hiR.setLowPass (fs, highCutHz, 0.70710678);
    }

    inline void process (double x, double& outL, double& outR) noexcept
    {
        if (dCur < 0.0) dCur = dTarget;
        dCur = dTarget + (dCur - dTarget) * smooth;

        ph += 0.45 / fs; if (ph >= 1.0) ph -= 1.0;
        const double m = std::sin (2.0 * kPi * ph) * modDepth;

        const double yl = hiL.process (loL.process (lineL.read (dCur + modDepth + m)));
        const double yr = hiR.process (loR.process (lineR.read (dCur + modDepth - m)));

        const double fL = soft (fb * yl), fR = soft (fb * yr);
        if (ping) { lineL.write ((float) (x + fR)); lineR.write ((float) fL); }
        else      { lineL.write ((float) (x + fL)); lineR.write ((float) (x + fR)); }

        outL = yl; outR = yr;
    }

    double currentMs() const { return (dCur < 0.0 ? dTarget : dCur) * 1000.0 / fs; }

private:
    static inline double soft (double v) noexcept { return std::abs (v) < 0.5 ? v : std::tanh (v); }
    double fs = 48000.0, smooth = 0.0, dTarget = 24000, dCur = -1.0, fb = 0.3, modDepth = 0.0, ph = 0.0;
    bool ping = false;
    DelayLine lineL, lineR;
    Biquad loL, loR, hiL, hiR;
};

//==============================================================================
// Slapback: one echo (no feedback), band-limited like an old tape slap.
class Slapback
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare ((int) (0.25 * fs) + 64);
        lp.setLowPass (fs, 6500.0, 0.70710678);
        hp.setHighPass (fs, 120.0, 0.70710678);
        smooth = coefFor (0.040, fs);
        reset();
    }
    void reset() { line.clear(); lp.reset(); hp.reset(); dCur = -1.0; }
    void set (double timeMs) { dTarget = std::clamp (timeMs, 20.0, 240.0) * 0.001 * fs; }

    inline double process (double x) noexcept
    {
        if (dCur < 0.0) dCur = dTarget;
        dCur = dTarget + (dCur - dTarget) * smooth;
        const double y = lp.process (hp.process (line.read (dCur)));
        line.write ((float) x);
        return y;
    }

private:
    double fs = 48000.0, smooth = 0.0, dTarget = 5000, dCur = -1.0;
    DelayLine line;
    Biquad lp, hp;
};

//==============================================================================
// Vocal reverb on an 8-line FDN (Hadamard mixing), adapted from Echo Bank.
// The input is high-passed at 180 Hz so the tail doesn't muddy the vocal.
// Decay is the RT60 in seconds; Tone is the damping frequency in the loop.
enum class ReverbType { Plate = 0, Room, Hall };
constexpr int kNumReverbTypes = 3;

class VocalReverb
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const double scale = fs / 48000.0;
        for (int i = 0; i < 8; ++i) lines[(size_t) i].prepare ((int) (kBase[i] * 1.8 * scale) + 400);
        pre.prepare ((int) (0.25 * fs) + 16);
        static const int apLen[4] = { 142, 107, 379, 277 };
        for (size_t i = 0; i < 4; ++i) { diffLen[i] = std::max (2, (int) (apLen[i] * scale)); diff[i].prepare (diffLen[i] + 4); }
        inHp.setHighPass (fs, 180.0, 0.70710678);
        reset();
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        pre.clear();
        for (auto& d : diff) d.clear();
        for (auto& d : damp) d.reset();
        inHp.reset();
        for (auto& p : modPh) p = 0.0;
        lastType = -1;
    }

    void set (int type, double decaySec, double preDelayMs, double toneHz)
    {
        auto same = [] (double a, double b) { return std::abs (a - b) < 1.0e-9; };
        if (type == lastType && same (decaySec, lastDecay) && same (preDelayMs, lastPre) && same (toneHz, lastTone)) return;
        lastType = type; lastDecay = decaySec; lastPre = preDelayMs; lastTone = toneHz;
        double size = 0.8, mod = 0.0;
        switch ((ReverbType) std::clamp (type, 0, kNumReverbTypes - 1))
        {
            case ReverbType::Plate: size = 0.80; diffG = 0.72; mod = 0.25; break;
            case ReverbType::Room:  size = 0.42; diffG = 0.60; mod = 0.0;  break;
            case ReverbType::Hall:  size = 1.50; diffG = 0.65; mod = 0.35; break;
        }
        const double rt = std::clamp (decaySec, 0.2, 10.0);
        preSamples = std::max (1.0, preDelayMs * 0.001 * fs);
        modDepth = mod * 0.0010 * fs;
        const double scale = fs / 48000.0;
        for (int i = 0; i < 8; ++i)
        {
            len[i] = kBase[i] * size * scale;
            gain[i] = std::pow (10.0, -3.0 * len[i] / (fs * rt));
            damp[i].set (fs, toneHz);
        }
    }

    // mono in -> stereo wet out
    inline void process (double x, double& outL, double& outR) noexcept
    {
        pre.write ((float) inHp.process (x));
        double v = pre.read (preSamples);
        for (size_t a = 0; a < 4; ++a)
        {
            const double d = diff[a].readInt (diffLen[a]);
            const double y = -diffG * v + d;
            diff[a].write ((float) (v + diffG * y));
            v = y;
        }

        double o[8];
        for (int i = 0; i < 8; ++i)
        {
            double d = len[i];
            if (modDepth > 0.0 && (i & 1) == 0)
            {
                modPh[i] += (0.3 + 0.17 * i) / fs; if (modPh[i] >= 1.0) modPh[i] -= 1.0;
                d += (1.0 + std::sin (2.0 * kPi * modPh[i])) * modDepth;
            }
            o[i] = damp[i].lp (lines[(size_t) i].read (d)) * gain[i];
        }
        double h[8];
        for (int i = 0; i < 8; ++i) h[i] = o[i];
        for (int step = 1; step < 8; step <<= 1)
            for (int i = 0; i < 8; i += step << 1)
                for (int j = i; j < i + step; ++j) { const double a = h[j], b = h[j + step]; h[j] = a + b; h[j + step] = a - b; }
        const double norm = 1.0 / std::sqrt (8.0);
        for (int i = 0; i < 8; ++i)
            lines[(size_t) i].write ((float) (h[i] * norm + (i < 4 ? v : (i & 1 ? v : -v)) * 0.5));

        outL = (o[0] + o[2] + o[4] + o[6]) * 0.5;
        outR = (o[1] + o[3] + o[5] + o[7]) * 0.5;
    }

private:
    static constexpr double kBase[8] = { 1201, 1453, 1693, 1931, 2203, 2441, 2711, 2963 };
    double fs = 48000.0, diffG = 0.7, preSamples = 1, modDepth = 0;
    std::array<DelayLine, 8> lines;
    DelayLine pre;
    std::array<DelayLine, 4> diff;
    std::array<int, 4> diffLen {};
    OnePole damp[8];
    Biquad inHp;
    double len[8] {}, gain[8] {}, modPh[8] {};
    int lastType = -1;
    double lastDecay = 0, lastPre = 0, lastTone = 0;
};

//==============================================================================
// Ducker: follows the dry vocal (5 ms attack, 250 ms release). Above about
// -45 dBFS it starts turning the effects down, reaching the full Duck amount
// at -20 dBFS, so the echoes and tail come up in the gaps.
class Ducker
{
public:
    void prepare (double sampleRate) { atk = coefFor (0.005, sampleRate); rel = coefFor (0.250, sampleRate); reset(); }
    void reset() { env = 0.0; }

    // returns the gain for the effects return
    inline double process (double x, double duckDb) noexcept
    {
        const double a = std::abs (x);
        env = (a > env ? atk : rel) * (env - a) + a;
        if (duckDb < 0.01) { reduce = 0.0; return 1.0; }
        reduce = duckDb * std::clamp ((gainToDb (env) + 45.0) / 25.0, 0.0, 1.0);
        return dbToGain (-reduce);
    }

    double reductionDb() const { return reduce; }

private:
    double atk = 0, rel = 0, env = 0, reduce = 0;
};

} // namespace vsdsp
