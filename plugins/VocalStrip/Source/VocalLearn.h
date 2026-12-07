// VocalLearn.h — Learn: listen to the take once, then fine-tune the setup.
//
// Capture (audio thread) records the raw mono input, gaps included, until it
// has heard 15 s of singing (or 40 s in total). analyse() (message thread)
// then works out, in this order:
//
//   1. Pitch        YIN pitch track -> median and lowest note; picks the Voice
//                   (male / female) if none was chosen.
//   2. Input trim   loudest peaks (99.5th percentile, not one stray pop) to -8 dBFS.
//   3. HPF          raised for low rumble, kept below the lowest sung note.
//   4. Gate         noise floor in the gaps vs the quietest phrases. Left off if
//                   there are no gaps, the floor is already very low, or the
//                   two are too close to separate without chopping words.
//   5. EQ           long-term spectrum (after mic correction and HPF) vs a natural
//                   vocal curve. Corrections are added ON TOP of the Style's EQ,
//                   so the style's flavour is kept. A persistent narrow resonance
//                   takes the Low-Mid (150-1000 Hz) or Mid (1-3.5 kHz) band.
//   6. Comp 1       threshold from the peak-to-average ratio.
//   7. De-esser     sibilant frames found by their share of top-end energy;
//                   Freq from where the sibilance peaks, Threshold between the
//                   vowels' top end and the sibilant peaks.
//   8. Comp 2       threshold from the phrase-to-phrase loudness range.
//   9. Output       the take is played through the whole learned strip (effects
//                   off) and Output brings its peaks to about -6 dBFS, so the
//                   compressors' automatic makeup can't leave the track too hot.
//
// Steps 6-8 run the take through the plug-in's own mic correction, HPF, gate,
// Comp 1 and EQ (with the learned settings), so each threshold is measured on
// the signal that module will actually see. Every learned value is kept
// inside limits around the Voice / Style setup.
//
// Framework-free so it can be tested on its own (tests/learn_test.cpp).
#pragma once

#include "VocalEngine.h"
#include "VocalSetup.h"
#include <complex>
#include <cstdio>
#include <string>
#include <vector>

namespace vsdsp::learn
{
//==============================================================================
// Audio-thread capture. Lock-free: the audio thread writes, the message thread
// reads [0, samplesCaptured()) once the state is Ready (or after cancel()).
class Capture
{
public:
    enum State { Idle = 0, Capturing = 1, Ready = 2 };
    static constexpr double kVoicedSeconds = 15.0, kMaxSeconds = 40.0;

    void prepare (double sampleRate)
    {
        state.store (Idle);
        written.store (0); voiced.store (0);
        fs = sampleRate;
        buf.assign ((size_t) (sampleRate * kMaxSeconds) + 64, 0.0f);
    }

    void start()  { written.store (0); voiced.store (0); state.store (Capturing, std::memory_order_release); }
    void cancel() { state.store (Idle, std::memory_order_release); }
    int  getState() const { return state.load (std::memory_order_acquire); }
    float progress() const { return (float) std::min (1.0, voiced.load (std::memory_order_relaxed) / (fs * kVoicedSeconds)); }
    double voicedSeconds() const { return voiced.load (std::memory_order_relaxed) / fs; }
    int  samplesCaptured() const { return written.load (std::memory_order_acquire); }
    const float* data() const { return buf.data(); }
    double sampleRate() const { return fs; }

    // audio thread: a block of the raw mono input
    void push (const float* x, int n) noexcept
    {
        if (state.load (std::memory_order_acquire) != Capturing || buf.empty()) return;
        double e = 0.0;
        for (int i = 0; i < n; ++i) e += (double) x[i] * x[i];
        if (e <= 0.0) return;                       // digital silence: transport stopped
        int w = written.load (std::memory_order_relaxed);
        const int room = std::min (n, (int) buf.size() - w);
        for (int i = 0; i < room; ++i) buf[(size_t) w + (size_t) i] = x[i];
        w += room;
        written.store (w, std::memory_order_release);
        if (e / std::max (1, n) > 1.0e-5)           // above about -50 dBFS RMS: singing
            voiced.fetch_add (room, std::memory_order_relaxed);
        if (voiced.load (std::memory_order_relaxed) >= (int) (fs * kVoicedSeconds) || w >= (int) buf.size())
            state.store (Ready, std::memory_order_release);
    }

private:
    std::vector<float> buf;
    std::atomic<int> state { Idle }, written { 0 }, voiced { 0 };
    double fs = 48000.0;
};

//==============================================================================
struct Result
{
    bool ok = false;
    std::string message;           // one line
    std::string detail;            // the report, one line per decision
    int voice = 0, style = 1;
    bool voiceGuessed = false;
    Values values;                 // every parameter Learn sets (setup + learned)
};

namespace detail
{
using cd = std::complex<double>;

inline void fft (std::vector<cd>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * kPi / (double) len;
        const cd wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            cd w (1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const cd u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

// Power spectra of Hann-windowed frames, plus each frame's RMS level.
struct Stft
{
    int n = 0, hop = 0; double fs = 48000;
    std::vector<std::vector<float>> frames;
    std::vector<double> frameDb;

    Stft (const std::vector<float>& x, double sampleRate, int fftSize, int hopSize)
        : n (fftSize), hop (hopSize), fs (sampleRate)
    {
        std::vector<double> win ((size_t) n);
        for (int i = 0; i < n; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / n);
        std::vector<cd> buf ((size_t) n);
        for (size_t start = 0; start + (size_t) n <= x.size(); start += (size_t) hop)
        {
            double e = 0;
            for (int i = 0; i < n; ++i)
            {
                const double v = x[start + (size_t) i];
                e += v * v;
                buf[(size_t) i] = cd (v * win[(size_t) i], 0.0);
            }
            fft (buf);
            std::vector<float> p ((size_t) n / 2 + 1);
            for (size_t k = 0; k < p.size(); ++k) p[k] = (float) std::norm (buf[k]);
            frames.push_back (std::move (p));
            frameDb.push_back (10.0 * std::log10 (e / n + 1e-20));
        }
    }

    int binOf (double hz) const { return std::clamp ((int) std::lround (hz * n / fs), 0, n / 2); }
};

template <typename V>
inline double bandPower (const V& p, const Stft& s, double lo, double hi)
{
    const int a = s.binOf (lo), b = std::max (a, s.binOf (hi));
    double sum = 0; for (int k = a; k <= b; ++k) sum += p[(size_t) k];
    return sum / (b - a + 1);
}

inline double toDb (double p) { return 10.0 * std::log10 (p + 1e-30); }

inline double smoothDb (const std::vector<double>& p, const Stft& s, double f, double octWidth)
{
    const double h = std::pow (2.0, octWidth / 2.0);
    return toDb (bandPower (p, s, f / h, f * h));
}

// sorts a copy
inline double percentile (std::vector<double> v, double q)
{
    if (v.empty()) return 0.0;
    std::sort (v.begin(), v.end());
    return v[(size_t) std::clamp ((double) (v.size() - 1) * q, 0.0, (double) (v.size() - 1))];
}

inline float roundTo (double v, double step) { return (float) (std::round (v / step) * step); }

inline double magDb (const Biquad& q, double f, double fs)
{
    const double w = 2.0 * kPi * f / fs;
    const cd z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
    const cd num = q.b0 + q.b1 * z1 + q.b2 * z2;
    const cd den = 1.0 + q.a1 * z1 + q.a2 * z2;
    return 20.0 * std::log10 (std::abs (num / den) + 1e-12);
}

// Natural long-term spectrum of a well-recorded sung vocal, shape only (dB).
// The female curve is the male one moved up by about a third of an octave
// below 1 kHz, where the fundamental and first formant sit.
inline double naturalDb (bool male, double f)
{
    static const double tab[][2] = { {60,-20},{90,-9},{130,-3},{200,0},{300,0},{450,-1},{700,-3},{1000,-5.5},
                                     {1500,-8},{2200,-10},{3000,-11},{4000,-12.5},{5500,-15},{7500,-18},
                                     {10000,-22},{14000,-28},{20000,-36} };
    constexpr int n = 17;
    if (! male && f < 1000.0)
        f /= std::pow (2.0, std::clamp (std::log2 (1000.0 / f) / 3.0, 0.0, 1.0) / 3.0); // full 1/3 octave at 125 Hz, none at 1 kHz
    if (f <= tab[0][0]) return tab[0][1];
    for (int i = 1; i < n; ++i)
        if (f <= tab[i][0])
        {
            const double a = std::log (tab[i - 1][0]), b = std::log (tab[i][0]);
            const double u = (std::log (f) - a) / (b - a);
            return tab[i - 1][1] + u * (tab[i][1] - tab[i - 1][1]);
        }
    return tab[n - 1][1];
}

struct Peak { double hz = 0, prominence = 0, persistence = 0, q = 4; };

// Most significant persistent narrow hump in [lo, hi] (same method as
// Acoustic Conditioner): prominence over the flanking 1/6-1/2 octave, and the
// share of singing frames in which it stands out. Sung harmonics move with
// the melody; a room or mic resonance stays put, so persistence separates them.
inline Peak findResonance (const Stft& s, const std::vector<double>& avg, const std::vector<size_t>& active,
                           double lo, double hi, double minProm)
{
    constexpr double step = 1.0 / 48.0, smoothOct = 1.0 / 6.0;
    const int pad = 48;
    std::vector<double> gf, sm;
    for (int i = -pad; ; ++i)
    {
        const double f = lo * std::pow (2.0, i * step);
        if (f > hi * 2.0 || f > 0.45 * s.fs) break;
        gf.push_back (f);
        sm.push_back (smoothDb (avg, s, f, smoothOct));
    }
    auto baseline = [&] (size_t i)
    {
        double sum = 0; int n = 0;
        for (int d = 8; d <= 24; ++d)
            for (int sgn : { -1, 1 })
            {
                const int j = (int) i + sgn * d;
                if (j >= 0 && j < (int) sm.size()) { sum += sm[(size_t) j]; ++n; }
            }
        return n > 0 ? sum / n : sm[i];
    };
    std::vector<double> prom (gf.size(), -100.0);
    for (size_t i = 0; i < gf.size(); ++i)
        if (gf[i] >= lo && gf[i] <= hi) prom[i] = sm[i] - baseline (i);

    Peak best;
    double bestScore = 0.0;
    for (size_t i = 3; i + 3 < gf.size(); ++i)
    {
        if (prom[i] < minProm) continue;
        bool isMax = true;
        for (int d = -3; d <= 3 && isMax; ++d)
            if (d != 0 && prom[(size_t) ((int) i + d)] > prom[i]) isMax = false;
        if (! isMax) continue;

        const double f = gf[i], h = std::pow (2.0, smoothOct / 2.0);
        int hits = 0;
        for (size_t fi : active)
        {
            const auto& fr = s.frames[fi];
            const double a  = toDb (bandPower (fr, s, f / h, f * h));
            const double bl = toDb (bandPower (fr, s, f / 1.4142, f / 1.1225));
            const double bh = toDb (bandPower (fr, s, f * 1.1225, f * 1.4142));
            if (a - 0.5 * (bl + bh) > 0.5 * minProm) ++hits;
        }
        const double pers = active.empty() ? 0.0 : (double) hits / (double) active.size();
        const double score = prom[i] * pers;
        if (score > bestScore)
        {
            size_t l = i, r = i;
            while (l > 0 && sm[l] > sm[i] - 3.0) --l;
            while (r + 1 < gf.size() && sm[r] > sm[i] - 3.0) ++r;
            bestScore = score;
            best = { f, prom[i], pers, std::clamp (f / std::max (1.0, gf[r] - gf[l]), 2.0, 8.0) };
        }
    }
    return best;
}

// YIN pitch track on a ~12 kHz decimated copy. Returns one f0 (Hz) per
// clearly pitched 40 ms frame.
inline std::vector<double> pitchTrack (const std::vector<float>& x, double fs)
{
    const int D = std::max (1, (int) std::lround (fs / 12000.0));
    const double fs2 = fs / D;
    Biquad a, b;
    a.setLowPass (fs, 0.38 * fs2, 0.54119610);
    b.setLowPass (fs, 0.38 * fs2, 1.30656296);
    std::vector<float> y;
    y.reserve (x.size() / (size_t) D + 1);
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double v = b.process (a.process (x[i]));
        if (i % (size_t) D == 0) y.push_back ((float) v);
    }

    const int W = (int) (0.040 * fs2), hop = (int) (0.020 * fs2);
    const int tauMin = (int) (fs2 / 1000.0), tauMax = (int) (fs2 / 60.0);
    double loud = -200;
    std::vector<double> lv;
    for (size_t s0 = 0; s0 + (size_t) (W + tauMax) < y.size(); s0 += (size_t) hop)
    {
        double e = 0; for (int i = 0; i < W; ++i) e += (double) y[s0 + (size_t) i] * y[s0 + (size_t) i];
        lv.push_back (10 * std::log10 (e / W + 1e-20));
        loud = std::max (loud, lv.back());
    }

    std::vector<double> f0s, d ((size_t) tauMax + 2);
    size_t fi = 0;
    for (size_t s0 = 0; s0 + (size_t) (W + tauMax) < y.size(); s0 += (size_t) hop, ++fi)
    {
        if (lv[fi] < loud - 30.0) continue;
        double run = 0;
        int found = -1;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double sum = 0;
            for (int i = 0; i < W; ++i) { const double v = (double) y[s0 + (size_t) i] - y[s0 + (size_t) i + (size_t) tau]; sum += v * v; }
            run += sum;
            d[(size_t) tau] = run > 0 ? sum * tau / run : 1.0;     // cumulative-mean normalised difference
        }
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (d[(size_t) tau] < 0.15)
            {
                while (tau + 1 < tauMax && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
                found = tau; break;
            }
        if (found < 0) continue;
        const double l = d[(size_t) found - 1], c = d[(size_t) found], r = d[(size_t) found + 1];
        const double den = l - 2 * c + r;
        const double t = found + (std::abs (den) > 1e-12 ? 0.5 * (l - r) / den : 0.0);
        f0s.push_back (fs2 / t);
    }
    return f0s;
}

// Peak and RMS (dB) of consecutive blocks.
struct Blocks { std::vector<double> peakDb, rmsDb; };
inline Blocks blockLevels (const std::vector<float>& x, int len)
{
    Blocks b;
    for (size_t s0 = 0; s0 + (size_t) len <= x.size(); s0 += (size_t) len)
    {
        double e = 0, pk = 0;
        for (int i = 0; i < len; ++i) { const double v = x[s0 + (size_t) i]; e += v * v; pk = std::max (pk, std::abs (v)); }
        if (e <= 0.0) continue;
        b.peakDb.push_back (gainToDb (pk));
        b.rmsDb.push_back (10 * std::log10 (e / len));
    }
    return b;
}

inline float getValue (const Values& v, const char* id, float fallback)
{
    for (auto& [k, val] : v) if (std::string (k) == id) return val;
    return fallback;
}
inline void setValue (Values& v, const char* id, float value)
{
    for (auto& kv : v) if (std::string (kv.first) == id) { kv.second = value; return; }
    v.push_back ({ id, value });
}

// Engine parameters from a set of values (missing ones keep the defaults).
inline Params paramsFrom (const Values& v, int mic, float micAmount)
{
    Params p;
    p.mic = mic; p.micAmount = micAmount;
    auto g = [&] (const char* id, float& field) { field = getValue (v, id, field); };
    g ("input", p.inputDb); g ("hpf", p.hpfHz);
    p.gateOn = getValue (v, "gateon", 0) > 0.5f; g ("gatethr", p.gateThrDb); g ("gaterange", p.gateRangeDb);
    g ("c1thr", p.c1ThrDb); g ("c1ratio", p.c1Ratio); g ("c1att", p.c1AtkMs); g ("c1rel", p.c1RelMs); g ("c1gain", p.c1GainDb); g ("c1mix", p.c1Mix);
    g ("body", p.bodyDb); g ("bodyfreq", p.bodyHz); g ("lmid", p.lmidDb); g ("lmidfreq", p.lmidHz); g ("lmidq", p.lmidQ);
    g ("mid", p.midDb); g ("midfreq", p.midHz); g ("midq", p.midQ); g ("pres", p.presDb); g ("presfreq", p.presHz); g ("presq", p.presQ);
    g ("air", p.airDb); g ("airfreq", p.airHz);
    g ("dsfreq", p.dsHz); g ("dsthr", p.dsThrDb); g ("dsrange", p.dsRangeDb);
    g ("c2thr", p.c2ThrDb); g ("c2ratio", p.c2Ratio); g ("c2att", p.c2AtkMs); g ("c2rel", p.c2RelMs); g ("c2gain", p.c2GainDb); g ("c2mix", p.c2Mix);
    g ("output", p.outputDb);
    return p;
}

} // namespace detail

//==============================================================================
// voice / style: -1 = not chosen (voice is then picked from the pitch, style
// defaults to Country). mic / micAmount: the current mic correction.
inline Result analyse (const float* raw, int len, double fs, int voice, int style, int mic, float micAmount)
{
    using namespace detail;
    Result r;
    char line[300];
    std::string d;

    if (len < (int) (fs * 4.0))
    {
        r.message = "Not enough audio heard - play the vocal and try again.";
        return r;
    }
    const std::vector<float> x (raw, raw + len);

    // ---- 1. Pitch / voice --------------------------------------------------------
    const auto f0s = pitchTrack (x, fs);
    const bool havePitch = f0s.size() >= 20;
    const double f0Med = havePitch ? percentile (f0s, 0.5) : 0.0, f0Low = havePitch ? percentile (f0s, 0.05) : 0.0;
    if (voice < 0)
    {
        r.voiceGuessed = true;
        voice = havePitch && f0Med >= 165.0 ? 1 : 0;
    }
    if (style < 0) style = 1;
    r.voice = voice; r.style = style;
    const bool male = voice == 0;
    const Values base = setupFor ((Voice) voice, (Style) style);
    Values v = base;
    auto baseOf = [&] (const char* id) { return getValue (base, id, 0.0f); };

    if (havePitch)
        std::snprintf (line, sizeof line, "Pitch: middle of the range %.0f Hz, lowest notes %.0f Hz%s\n", f0Med, f0Low,
                       r.voiceGuessed ? (male ? " -> Voice: Male" : " -> Voice: Female") : "");
    else
        std::snprintf (line, sizeof line, "Pitch: not enough clearly sung notes to measure%s\n",
                       r.voiceGuessed ? " -> Voice: Male (default)" : "");
    d += line;

    // ---- 2. Input trim -----------------------------------------------------------
    const int blk = std::max (16, (int) (0.010 * fs));
    {
        const Blocks rawB = blockLevels (x, blk);
        if (rawB.peakDb.size() < 200) { r.message = "Not enough audio heard - play the vocal and try again."; return r; }
        const double loud = percentile (rawB.peakDb, 0.995);
        if (loud < -60.0) { r.message = "The vocal is too quiet to analyse - check the track is playing into Vocal Strip."; return r; }
        const float inputDb = roundTo (std::clamp (-8.0 - loud, -18.0, 18.0), 0.5);
        setValue (v, "input", inputDb);
        std::snprintf (line, sizeof line, "Level: loudest peaks %.1f dBFS -> Input %+.1f dB (peaks near -8 dBFS)\n", loud, inputDb);
        d += line;
    }
    const double trim = dbToGain (getValue (v, "input", 0.0f));

    // ---- 3. High-pass ------------------------------------------------------------
    {
        // rumble: 25-60 Hz against the body of the voice, over the whole take
        Stft s (x, fs, 8192, 4096);
        std::vector<double> avg ((size_t) s.n / 2 + 1, 0.0);
        for (auto& fr : s.frames) for (size_t k = 0; k < avg.size(); ++k) avg[k] += fr[k];
        const double rumble = toDb (bandPower (avg, s, 25, 60)) - toDb (bandPower (avg, s, 150, 500));
        double hpf = baseOf ("hpf");
        if (rumble > -30.0) hpf += (rumble + 30.0) * 2.0;
        const double hpfFromRumble = hpf;
        if (havePitch)
        {
            hpf = std::max (hpf, std::min ((double) baseOf ("hpf") + 30.0, 0.7 * f0Low)); // high singer: clean a bit more
            hpf = std::min (hpf, 0.85 * f0Low);                                           // never into the lowest notes
        }
        hpf = roundTo (std::clamp (hpf, 40.0, 250.0), 5);
        setValue (v, "hpf", (float) hpf);
        std::snprintf (line, sizeof line, "High-pass: rumble below 60 Hz %.0f dB under the voice%s%s -> HPF %.0f Hz\n", -rumble,
                       hpfFromRumble > baseOf ("hpf") + 2 ? " (raised for rumble)" : "",
                       havePitch ? (", kept under the lowest notes (" + std::to_string ((int) std::lround (f0Low)) + " Hz)").c_str() : "",
                       hpf);
        d += line;
    }

    // y = trimmed input through mic correction and HPF (what the gate sees)
    std::vector<float> y (x.size());
    std::array<Biquad, 5> micEq;
    {
        const auto& curve = curveFor ((MicType) std::clamp (mic, 0, kNumMics - 1));
        for (size_t b = 0; b < 5; ++b)
        {
            const double g = curve[b].db * std::clamp ((double) micAmount, 0.0, 1.0);
            if (b == 0)      micEq[b].setLowShelf (fs, curve[b].hz, g);
            else if (b == 4) micEq[b].setHighShelf (fs, curve[b].hz, g);
            else             micEq[b].setPeak (fs, curve[b].hz, curve[b].q, g);
        }
        Biquad h1, h2;
        h1.setHighPass (fs, getValue (v, "hpf", 80), 0.54119610);
        h2.setHighPass (fs, getValue (v, "hpf", 80), 1.30656296);
        for (size_t i = 0; i < x.size(); ++i)
        {
            double s = x[i] * trim;
            for (auto& q : micEq) s = q.process (s);
            y[i] = (float) h2.process (h1.process (s));
        }
    }

    // ---- 4. Gate -------------------------------------------------------------------
    const Blocks yb = blockLevels (y, blk);
    const double noiseRms = percentile (yb.rmsDb, 0.10);
    std::vector<double> voicedRms, voicedPk, gapPk;
    for (size_t i = 0; i < yb.rmsDb.size(); ++i)
    {
        if (yb.rmsDb[i] > noiseRms + 12.0) { voicedRms.push_back (yb.rmsDb[i]); voicedPk.push_back (yb.peakDb[i]); }
        else if (yb.rmsDb[i] < noiseRms + 6.0) gapPk.push_back (yb.peakDb[i]);
    }
    if (voicedRms.size() < 100) { r.message = "Not enough singing heard - play the vocal and try again."; return r; }
    {
        const double gapShare = (double) gapPk.size() / (double) yb.rmsDb.size();
        const double noisePk = percentile (gapPk, 0.9), quietPk = percentile (voicedPk, 0.10);
        const double gap = quietPk - noisePk;
        bool on = false;
        std::string why;
        if (gapShare < 0.05)        why = "no gaps between phrases heard";
        else if (noisePk < -66.0)   why = "the gaps are already very quiet";
        else if (gap < 12.0)        why = "noise and quiet singing too close (a gate would chop words)";
        else on = true;

        if (on)
        {
            const float thr = roundTo (std::clamp (std::min (noisePk + std::clamp (0.35 * gap, 6.0, 15.0), quietPk - 6.0), -80.0, -10.0), 0.5);
            const float range = noisePk > -50.0 ? 24.0f : 18.0f;
            setValue (v, "gateon", 1); setValue (v, "gatethr", thr); setValue (v, "gaterange", range);
            std::snprintf (line, sizeof line, "Gate: noise in the gaps %.1f dB, quietest singing %.1f dB -> ON, threshold %.1f dB, range %.0f dB\n",
                           noisePk, quietPk, thr, range);
        }
        else
        {
            setValue (v, "gateon", 0);
            if (gapShare < 0.05) std::snprintf (line, sizeof line, "Gate: OFF - %s\n", why.c_str());
            else std::snprintf (line, sizeof line, "Gate: noise in the gaps %.1f dB, quietest singing %.1f dB -> OFF - %s\n",
                                noisePk, quietPk, why.c_str());
        }
        d += line;
    }

    // ---- 5. EQ -----------------------------------------------------------------------
    int eqMoves = 0;
    {
        Stft s (y, fs, 4096, 2048);
        const double loud = *std::max_element (s.frameDb.begin(), s.frameDb.end());
        std::vector<size_t> active;
        for (size_t i = 0; i < s.frames.size(); ++i) if (s.frameDb[i] > loud - 25.0) active.push_back (i);
        std::vector<double> avg ((size_t) s.n / 2 + 1, 0.0);
        for (size_t fi : active) for (size_t k = 0; k < avg.size(); ++k) avg[k] += s.frames[fi][k];

        const double hpf = getValue (v, "hpf", 80), fTop = std::min (14000.0, 0.45 * fs);
        std::vector<double> gHz, gD, gW;
        for (double f = 100.0; f <= fTop; f *= std::pow (2.0, 1.0 / 6.0))
        {
            gHz.push_back (f);
            gD.push_back (smoothDb (avg, s, f, 1.0 / 3.0));
            gW.push_back (f < hpf * 1.4 ? 0.0 : (f < 150.0 || f > 10000.0 ? 0.5 : 1.0));
        }
        double off = 0; int cnt = 0;
        for (size_t i = 0; i < gHz.size(); ++i) if (gHz[i] >= 200 && gHz[i] <= 4000) { off += gD[i] - naturalDb (male, gHz[i]); ++cnt; }
        off /= std::max (1, cnt);
        for (size_t i = 0; i < gHz.size(); ++i) gD[i] = naturalDb (male, gHz[i]) - (gD[i] - off); // + = needs boost

        // narrow resonances first
        enum { BODY, LMID, MID, PRES, AIR, NB };
        bool fixed[NB] = {};
        const Peak low = findResonance (s, avg, active, std::max (150.0, hpf * 1.5), 1000.0, 4.0);
        if (low.hz > 0 && low.persistence >= 0.5)
        {
            const float cut = roundTo (std::clamp (low.prominence, 2.0, 6.0), 0.5);
            setValue (v, "lmidfreq", roundTo (low.hz, 5)); setValue (v, "lmidq", roundTo (std::clamp (low.q, 2.0, 6.0), 0.1));
            setValue (v, "lmid", std::max (-12.0f, baseOf ("lmid") - cut));
            fixed[LMID] = true; ++eqMoves;
            std::snprintf (line, sizeof line, "Resonance at %.0f Hz (+%.1f dB, in %.0f%% of singing) -> Low-Mid %.1f dB there, Q %.1f\n",
                           low.hz, low.prominence, low.persistence * 100, getValue (v, "lmid", 0), getValue (v, "lmidq", 1));
            d += line;
        }
        const Peak hi = 0.45 * fs > 4000 ? findResonance (s, avg, active, 1000.0, 3500.0, 4.0) : Peak {};
        if (hi.hz > 0 && hi.persistence >= 0.5)
        {
            const float cut = roundTo (std::clamp (hi.prominence, 2.0, 6.0), 0.5);
            setValue (v, "midfreq", roundTo (hi.hz, 10)); setValue (v, "midq", roundTo (std::clamp (hi.q, 2.0, 6.0), 0.1));
            setValue (v, "mid", std::max (-12.0f, baseOf ("mid") - cut));
            fixed[MID] = true; ++eqMoves;
            std::snprintf (line, sizeof line, "Harsh / nasal peak at %.0f Hz (+%.1f dB, in %.0f%% of singing) -> Mid %.1f dB there, Q %.1f\n",
                           hi.hz, hi.prominence, hi.persistence * 100, getValue (v, "mid", 0), getValue (v, "midq", 1));
            d += line;
        }

        // broad tone: fit corrections at the style's band frequencies
        auto resp = [&] (int b, double g, std::vector<double>& out)
        {
            Biquad q;
            switch (b)
            {
                case BODY: q.setLowShelf (fs, getValue (v, "bodyfreq", 150), g); break;
                case LMID: q.setPeak (fs, getValue (v, "lmidfreq", 300), getValue (v, "lmidq", 1.2f), g); break;
                case MID:  q.setPeak (fs, getValue (v, "midfreq", 1000), getValue (v, "midq", 1.0f), g); break;
                case PRES: q.setPeak (fs, getValue (v, "presfreq", 3500), getValue (v, "presq", 1.0f), g); break;
                default:   q.setHighShelf (fs, getValue (v, "airfreq", 12000), g); break;
            }
            out.resize (gHz.size());
            for (size_t i = 0; i < gHz.size(); ++i) out[i] = magDb (q, gHz[i], fs);
        };
        // the resonance cuts are part of the model
        std::vector<double> fixedResp (gHz.size(), 0.0), tmp;
        for (int b : { LMID, MID })
            if (fixed[b])
            {
                const double g = getValue (v, b == LMID ? "lmid" : "mid", 0) - baseOf (b == LMID ? "lmid" : "mid");
                resp (b, g, tmp);
                for (size_t i = 0; i < gHz.size(); ++i) fixedResp[i] += tmp[i];
            }
        double gain[NB] = {};
        std::vector<std::vector<double>> rs (NB, std::vector<double> (gHz.size(), 0.0));
        double wsum = 0; for (double w : gW) wsum += w;
        const double lambda = 0.05 * wsum;
        for (int sweep = 0; sweep < 4; ++sweep)
            for (int b = 0; b < NB; ++b)
            {
                if (fixed[b]) continue;
                double bestG = 0, bestC = 1e300;
                for (double g = -4.0; g <= 4.0001; g += 0.25)
                {
                    resp (b, g, tmp);
                    double c = 0;
                    for (size_t i = 0; i < gHz.size(); ++i)
                    {
                        double m = tmp[i] + fixedResp[i];
                        for (int o = 0; o < NB; ++o) if (o != b) m += rs[(size_t) o][i];
                        const double e = gD[i] - m;
                        c += gW[i] * e * e;
                    }
                    for (int o = 0; o < NB; ++o) c += lambda * (o == b ? g * g : gain[o] * gain[o]);
                    if (c < bestC) { bestC = c; bestG = g; }
                }
                gain[b] = bestG;
                resp (b, bestG, rs[(size_t) b]);
            }

        const char* ids[NB] = { "body", "lmid", "mid", "pres", "air" };
        const char* names[NB] = { "Body", "Low-Mid", "Mid", "Presence", "Air" };
        std::string moves;
        for (int b = 0; b < NB; ++b)
        {
            if (fixed[b]) continue;
            const double g = 0.7 * gain[b];
            if (std::abs (g) < 0.75) continue;
            const float val = roundTo (std::clamp (baseOf (ids[b]) + g, -12.0, 12.0), 0.5);
            setValue (v, ids[b], val);
            ++eqMoves;
            std::snprintf (line, sizeof line, "%s%s %+.1f", moves.empty() ? "" : ", ", names[b], val - baseOf (ids[b]));
            moves += line;
        }
        d += moves.empty() ? "Tone: already close to a natural vocal balance -> style EQ kept as is\n"
                           : "Tone vs a natural vocal, added to the style's EQ: " + moves + "\n";
    }

    // ---- 6-8. Run the take through the chain to set the dynamics ---------------------
    // gate + comp 1 as learned so far
    Gate gate; gate.prepare (fs);
    gate.set (getValue (v, "gateon", 0) > 0.5f, getValue (v, "gatethr", -50), getValue (v, "gaterange", 18), 60, 150);

    // Comp 1: peak threshold from the crest (peak-to-average) of the singing
    {
        const double loud = percentile (voicedPk, 0.99), med = percentile (voicedRms, 0.5);
        const double crest = loud - med;
        const double catchDb = std::clamp (0.45 * crest, 5.0, 10.0);
        const float thr = roundTo (std::clamp (loud - catchDb, std::max (-50.0, baseOf ("c1thr") - 8.0), std::min (0.0, baseOf ("c1thr") + 8.0)), 0.5);
        setValue (v, "c1thr", thr);
        std::snprintf (line, sizeof line, "Comp 1: peaks %.1f dB, average %.1f dB (crest %.1f dB) -> threshold %.1f dB (catches the top %.0f dB)\n",
                       loud, med, crest, thr, loud - thr);
        d += line;
    }
    Compressor c1 (false); c1.prepare (fs);
    c1.set (getValue (v, "c1thr", -12), getValue (v, "c1ratio", 4), getValue (v, "c1att", 3), getValue (v, "c1rel", 70));
    const double c1mix = getValue (v, "c1mix", 1.0f);

    Biquad eq[5];
    eq[0].setLowShelf (fs, getValue (v, "bodyfreq", 150), getValue (v, "body", 0));
    eq[1].setPeak (fs, getValue (v, "lmidfreq", 300), getValue (v, "lmidq", 1.2f), getValue (v, "lmid", 0));
    eq[2].setPeak (fs, getValue (v, "midfreq", 1000), getValue (v, "midq", 1.0f), getValue (v, "mid", 0));
    eq[3].setPeak (fs, getValue (v, "presfreq", 3500), getValue (v, "presq", 1.0f), getValue (v, "pres", 0));
    eq[4].setHighShelf (fs, getValue (v, "airfreq", 12000), getValue (v, "air", 0));

    std::vector<float> z (y.size());   // what the de-esser hears
    for (size_t i = 0; i < y.size(); ++i)
    {
        double s = gate.process (y[i]);
        s = s + (c1.process (s) - s) * c1mix;
        for (auto& q : eq) s = q.process (s);
        z[i] = (float) s;
    }

    // De-esser
    {
        Stft s (z, fs, 512, 256);
        const double loud = *std::max_element (s.frameDb.begin(), s.frameDb.end());
        const double top = std::min (16000.0, 0.45 * fs);
        // sibilant = most of the frame's energy is above 4.5 kHz, at a level near
        // the singing (hiss in the gaps is also mostly top end, but far quieter)
        std::vector<size_t> sib, vowel;
        for (size_t i = 0; i < s.frames.size(); ++i)
        {
            if (s.frameDb[i] < loud - 30.0) continue;
            const auto& fr = s.frames[i];
            const double hiP = bandPower (fr, s, 4500, top) * (top - 4500), all = bandPower (fr, s, 100, top) * (top - 100);
            const double share = all > 0 ? hiP / all : 0.0;
            if (share > 0.5) sib.push_back (i);
            else if (share < 0.2 && s.frameDb[i] > loud - 25.0) vowel.push_back (i);
        }
        double sibShare = (double) sib.size() / std::max<size_t> (1, sib.size() + vowel.size());

        // where the sibilance peaks
        double peakHz = male ? 6500 : 8000;
        if (sib.size() >= 10)
        {
            std::vector<double> avg ((size_t) s.n / 2 + 1, 0.0);
            for (size_t fi : sib) for (size_t k = 0; k < avg.size(); ++k) avg[k] += s.frames[fi][k];
            double best = -1e9;
            for (double f = 3500; f <= std::min (11000.0, 0.42 * fs); f *= std::pow (2.0, 1.0 / 12.0))
            {
                const double lv = smoothDb (avg, s, f, 1.0 / 3.0);
                if (lv > best) { best = lv; peakHz = f; }
            }
        }
        const double baseHz = baseOf ("dsfreq");
        const float dsHz = roundTo (std::clamp (0.75 * peakHz, std::max (3000.0, baseHz * 0.7), std::min (12000.0, baseHz * 1.35)), 100);
        setValue (v, "dsfreq", dsHz);

        // the detector's level: peak of the band above Freq, per frame
        Biquad h1, h2;
        h1.setHighPass (fs, dsHz, 0.54119610); h2.setHighPass (fs, dsHz, 1.30656296);
        std::vector<float> band (z.size());
        for (size_t i = 0; i < z.size(); ++i) band[i] = (float) h2.process (h1.process (z[i]));
        auto framePeakDb = [&] (size_t fi)
        {
            double pk = 0;
            for (size_t i = fi * (size_t) s.hop; i < std::min (band.size(), fi * (size_t) s.hop + (size_t) s.n); ++i) pk = std::max (pk, (double) std::abs (band[i]));
            return gainToDb (pk);
        };
        std::vector<double> sibLv, vowLv;
        for (size_t fi : vowel) vowLv.push_back (framePeakDb (fi));
        const double vowTop = percentile (vowLv, 0.95);
        // only sibilants that rise above the vowels' own top end need the de-esser
        for (size_t fi : sib) if (const double lv = framePeakDb (fi); lv > vowTop) sibLv.push_back (lv);
        sibShare = (double) sibLv.size() / std::max<size_t> (1, sib.size() + vowel.size());

        float thr;
        if (sibLv.size() >= 10 && sibShare >= 0.005)
        {
            const double sibTop = percentile (sibLv, 0.9);
            thr = roundTo (std::clamp (std::max (vowTop + 3.0, sibTop - 9.0), -50.0, 0.0), 0.5);
            std::snprintf (line, sizeof line, "De-esser: sibilance %.1f%% of the singing, strongest around %.1f kHz, peaks %.1f dB "
                           "(vowels' top end %.1f dB) -> Freq %.1f kHz, threshold %.1f dB\n",
                           sibShare * 100, peakHz / 1000, sibTop, vowTop, dsHz / 1000.0, thr);
        }
        else
        {
            thr = roundTo (std::clamp (std::max ((double) baseOf ("dsthr"), vowTop + 6.0), -50.0, 0.0), 0.5);
            std::snprintf (line, sizeof line, "De-esser: very little sibilance heard -> threshold %.1f dB, above the vowels' top end (%.1f dB) so it stays out of the way\n",
                           thr, vowTop);
        }
        setValue (v, "dsthr", thr);
        d += line;
    }

    // Comp 2: phrase-to-phrase loudness, measured after the de-esser
    {
        DeEsser ds; ds.prepare (fs);
        ds.set (getValue (v, "dsfreq", 6500), getValue (v, "dsthr", -30), getValue (v, "dsrange", 8), false, false);
        for (auto& s : z) s = (float) ds.process (s);

        const int win = (int) (0.4 * fs);
        const Blocks pb = blockLevels (z, win);
        const double loudest = pb.rmsDb.empty() ? -100 : *std::max_element (pb.rmsDb.begin(), pb.rmsDb.end());
        std::vector<double> phr;
        for (double lv : pb.rmsDb) if (lv > loudest - 20.0) phr.push_back (lv);
        if (phr.size() >= 5)
        {
            const double med = percentile (phr, 0.5), range = percentile (phr, 0.9) - percentile (phr, 0.1);
            const double below = std::clamp (2.0 + 0.4 * range, 3.0, 8.0);
            const float thr = roundTo (std::clamp (med - below, std::max (-50.0, baseOf ("c2thr") - 8.0), std::min (0.0, baseOf ("c2thr") + 8.0)), 0.5);
            setValue (v, "c2thr", thr);
            std::snprintf (line, sizeof line, "Comp 2: phrases average %.1f dB, loud-to-quiet range %.1f dB -> threshold %.1f dB\n", med, range, thr);
        }
        else std::snprintf (line, sizeof line, "Comp 2: too few phrases to measure -> style threshold kept\n");
        d += line;
    }

    // ---- 9. Output: play the take through the learned strip ------------------------------
    {
        setValue (v, "output", 0.0f);
        Engine e;
        e.prepare (fs);
        e.setParams (paramsFrom (v, mic, micAmount));
        std::vector<float> L (x), R (x.size());
        for (size_t i = 0; i < L.size(); i += 512)
            e.process (L.data() + i, R.data() + i, (int) std::min<size_t> (512, L.size() - i));
        const Blocks ob = blockLevels (L, blk);
        const double outPk = percentile (ob.peakDb, 0.999);
        const float outDb = roundTo (std::clamp (-6.0 - outPk, -18.0, 18.0), 0.5);
        setValue (v, "output", outDb);
        std::snprintf (line, sizeof line, "Output: the learned strip peaks at %.1f dBFS -> Output %+.1f dB (peaks near -6 dBFS)\n", outPk, outDb);
        d += line;
    }

    r.values = v;
    r.detail = d;
    r.ok = true;
    std::snprintf (line, sizeof line, "Learned for %s / %s: Input %+.1f dB, HPF %.0f Hz, gate %s, %d EQ move%s, de-esser and compressors set.",
                   voiceName ((Voice) voice), styleName ((Style) style), getValue (v, "input", 0), getValue (v, "hpf", 80),
                   getValue (v, "gateon", 0) > 0.5f ? "on" : "off", eqMoves, eqMoves == 1 ? "" : "s");
    r.message = line;
    return r;
}

} // namespace vsdsp::learn
