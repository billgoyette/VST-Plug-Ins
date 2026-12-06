// MachineDSP.h — framework-free DSP for the Twelve Machine Delay.
//
// Twelve delay "machines" sharing one set of controls, in the style of the
// big multi-machine delay pedals:
//   Time, Repeats, Mix, Filter, Grit, Mod Speed, Mod Depth + two machine
//   parameters (P1, P2) whose job depends on the machine.
//
// These are original approximations of each machine's character, not copies.
//
//   Digital  clean delay. P1 Smear (diffusion in the loop), P2 Low Cut.
//   Dual     two delays A and B. P1 B time (25-200 % of A), P2 Series/Parallel.
//   Pattern  multi-tap rhythm patterns on a beat of Time. P1 Pattern, P2 Spread.
//   Reverse  backwards repeats. P1 Smoothness, P2 Spread.
//   Ice      pitch-shifted repeats. P1 Interval, P2 Ice Blend.
//   Duck     repeats duck while you play. P1 Sensitivity, P2 Release.
//   Swell    volume swells on each note. P1 Rise Time, P2 Swell on Dry.
//   Trem     tremolo on the repeats. P1 Trem Speed, P2 Trem Depth.
//   Filter   LFO-swept resonant filter on the repeats (Filter = centre,
//            Speed/Depth = LFO). P1 Resonance, P2 LFO Wave.
//   Lo-Fi    sample-rate/bit crush + radio band-limit. P1 Crush, P2 Vinyl.
//   Tape     tape echo (Filter = Tape Age, Grit = Bias, Speed/Depth = wow and
//            flutter). P1 Tape Speed (normal / fast), P2 Low End.
//   Bucket   bucket-brigade analog (Filter = Cutoff, Grit = Bucket Loss).
//            P1 Range (single 40-400 ms / double 80-800 ms), P2 Low End.

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tmd
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kMaxTimeSec = 2.5;

enum Machine { Digital = 0, Dual, Pattern, Reverse, Ice, Duck, Swell, Trem, Filter, LoFi, Tape, Bucket, kNumMachines };

inline const char* machineName (int m)
{
    static const char* n[kNumMachines] = { "Digital", "Dual", "Pattern", "Reverse", "Ice", "Duck",
                                           "Swell", "Trem", "Filter", "Lo-Fi", "Tape", "Bucket" };
    return n[std::clamp (m, 0, kNumMachines - 1)];
}

// Labels for the knobs whose job depends on the machine.
struct Labels { const char *filter, *grit, *speed, *depth, *p1, *p2; };
inline Labels labelsFor (int m)
{
    switch (m)
    {
        case Dual:    return { "FILTER", "GRIT", "SPEED", "DEPTH", "B TIME", "ROUTING" };
        case Pattern: return { "FILTER", "GRIT", "SPEED", "DEPTH", "PATTERN", "SPREAD" };
        case Reverse: return { "FILTER", "GRIT", "SPEED", "DEPTH", "SMOOTH", "SPREAD" };
        case Ice:     return { "FILTER", "GRIT", "SPEED", "DEPTH", "INTERVAL", "ICE BLEND" };
        case Duck:    return { "FILTER", "GRIT", "SPEED", "DEPTH", "SENSITIVITY", "RELEASE" };
        case Swell:   return { "FILTER", "GRIT", "SPEED", "DEPTH", "RISE TIME", "DRY SWELL" };
        case Trem:    return { "FILTER", "GRIT", "SPEED", "DEPTH", "TREM SPEED", "TREM DEPTH" };
        case Filter:  return { "CENTER", "GRIT", "LFO SPEED", "LFO DEPTH", "RESONANCE", "LFO WAVE" };
        case LoFi:    return { "FILTER", "GRIT", "SPEED", "DEPTH", "CRUSH", "VINYL" };
        case Tape:    return { "TAPE AGE", "BIAS", "WOW RATE", "WOW/FLUTTER", "TAPE SPEED", "LOW END" };
        case Bucket:  return { "CUTOFF", "BUCKET LOSS", "SPEED", "DEPTH", "RANGE", "LOW END" };
        default:      return { "FILTER", "GRIT", "SPEED", "DEPTH", "SMEAR", "LOW CUT" };
    }
}

// Patterns: taps as fractions of Time (the last one, 1.0, also feeds back).
struct Tap { float pos, level, pan; };
constexpr int kNumPatterns = 8;
inline const char* patternName (int i)
{
    static const char* n[kNumPatterns] = { "16th + beat", "Dotted 8th", "Triplets", "Gallop",
                                           "Swing", "Four 16ths", "Speed-up", "Slow-down" };
    return n[std::clamp (i, 0, kNumPatterns - 1)];
}
inline const std::vector<Tap>& patternTaps (int i)
{
    static const std::vector<Tap> p[kNumPatterns] = {
        { { 0.25f, 0.55f, -1 }, { 1.0f, 1.0f, 1 } },
        { { 0.75f, 0.8f, -1 }, { 1.0f, 1.0f, 1 } },
        { { 1 / 3.0f, 0.7f, -1 }, { 2 / 3.0f, 0.6f, 1 }, { 1.0f, 1.0f, 0 } },
        { { 0.25f, 0.5f, -1 }, { 0.5f, 0.7f, 1 }, { 1.0f, 1.0f, 0 } },
        { { 2 / 3.0f, 0.75f, -1 }, { 1.0f, 1.0f, 1 } },
        { { 0.25f, 0.8f, -1 }, { 0.5f, 0.65f, 1 }, { 0.75f, 0.5f, -1 }, { 1.0f, 0.9f, 1 } },
        { { 0.4f, 0.7f, -1 }, { 0.7f, 0.65f, 1 }, { 0.88f, 0.6f, -1 }, { 1.0f, 1.0f, 1 } },
        { { 0.12f, 0.9f, -1 }, { 0.3f, 0.75f, 1 }, { 0.6f, 0.65f, -1 }, { 1.0f, 1.0f, 1 } },
    };
    return p[std::clamp (i, 0, kNumPatterns - 1)];
}

constexpr int kNumIntervals = 7;
inline int iceInterval (int i) { static const int s[kNumIntervals] = { -12, -5, 5, 7, 12, 19, 24 }; return s[std::clamp (i, 0, kNumIntervals - 1)]; }

constexpr int kNumDivisions = 14;
inline const char* divisionName (int i)
{
    static const char* n[kNumDivisions] = { "1/32", "1/16T", "1/16", "1/16.", "1/8T", "1/8", "1/8.",
                                            "1/4T", "1/4", "1/4.", "1/2T", "1/2", "1/2.", "1/1" };
    return n[std::clamp (i, 0, kNumDivisions - 1)];
}
inline double divisionBeats (int i)
{
    static const double b[kNumDivisions] = { 0.125, 1 / 6.0, 0.25, 0.375, 1 / 3.0, 0.5, 0.75,
                                             2 / 3.0, 1.0, 1.5, 4 / 3.0, 2.0, 3.0, 4.0 };
    return b[std::clamp (i, 0, kNumDivisions - 1)];
}

struct Params
{
    int   machine  = Digital;
    float timeMs   = 450.0f;   // 2..2500
    bool  sync     = false;
    int   division = 8;        // 1/4
    float repeats  = 0.35f;    // 0..1
    float mix      = 0.35f;    // 0..1
    float filter   = 0.0f;     // 0..1
    float grit     = 0.0f;
    float speed    = 0.3f;
    float depth    = 0.0f;
    float p1       = 0.0f;
    float p2       = 0.5f;
};

//==============================================================================
struct OnePole // TPT one-pole: lp() and hp() outputs
{
    double g = 1.0, s = 0.0;
    void set (double fs, double hz) { const double w = std::tan (kPi * std::min (hz, 0.45 * fs) / fs); g = w / (1.0 + w); }
    void reset() { s = 0; }
    inline double lp (double x) noexcept { const double v = (x - s) * g; const double y = v + s; s = y + v; return y; }
    inline double hp (double x) noexcept { return x - lp (x); }
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline double process (double x) noexcept { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    { b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0; }
    void lowShelf (double fs, double hz, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * hz / fs, c = std::cos (w), sn = std::sin (w);
        const double sA = 2 * std::sqrt (A) * (sn / 2 * std::sqrt (2.0));
        set (A * ((A + 1) - (A - 1) * c + sA), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sA),
             (A + 1) + (A - 1) * c + sA, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sA);
    }
    void bandPass (double fs, double hz, double q)
    {
        const double w = 2 * kPi * std::min (hz, 0.45 * fs) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
};

// Chamberlin-style TPT state-variable filter (resonant low-pass for the Filter machine)
struct Svf
{
    double ic1 = 0, ic2 = 0, g = 0.1, k = 1.4;
    void reset() { ic1 = ic2 = 0; }
    void set (double fs, double hz, double res01)
    {
        g = std::tan (kPi * std::clamp (hz, 20.0, 0.45 * fs) / fs);
        k = 2.0 - 1.9 * std::clamp (res01, 0.0, 1.0); // 2 = no resonance, 0.1 = very resonant
    }
    inline double lowpass (double x) noexcept
    {
        const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        return v2;
    }
};

class Line
{
public:
    void prepare (int n) { buf.assign ((size_t) n + 8, 0.0f); w = 0; }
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
    inline void write (float x) noexcept { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
private:
    std::vector<float> buf;
    int w = 0;
};

// Two-grain pitch shifter (for Ice): reads a short buffer with sliding taps.
class PitchShifter
{
public:
    void prepare (double fs)
    {
        window = std::round (0.06 * fs);
        line.prepare ((int) (window * 2 + 16));
        reset();
    }
    void reset() { line.clear(); phase = 0.0; }
    inline double process (double x, double ratio) noexcept
    {
        line.write ((float) x);
        // delay sweeps from window to 0 (ratio > 1) or 0 to window (ratio < 1)
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
        double out = 0.0;
        for (int k = 0; k < 2; ++k)
        {
            double ph = phase + 0.5 * k;
            ph -= std::floor (ph);
            const double win = std::sin (kPi * ph);
            out += line.read (2.0 + ph * window) * win * win;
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

//==============================================================================
class MachineDelay
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int n = (int) std::ceil (fs * (2.0 * kMaxTimeSec + 0.1));
        for (auto& l : main) l.prepare (n);
        for (auto& l : second) l.prepare (n);
        for (auto& p : shifter) p.prepare (fs);
        for (auto& d : diff) { d[0].prepare ((int) (0.0071 * fs)); d[1].prepare ((int) (0.0213 * fs)); }
        timeGlide = 1.0 - std::exp (-1.0 / (0.08 * fs));
        envAtk = std::exp (-1.0 / (0.003 * fs));
        envRel = std::exp (-1.0 / (0.04 * fs));
        reset();
    }

    void reset()
    {
        for (auto& l : main) l.clear();
        for (auto& l : second) l.clear();
        for (auto& p : shifter) p.reset();
        for (int c = 0; c < 2; ++c)
        {
            lp[c].reset(); hp[c].reset(); lp2[c].reset(); radioHp[c].reset(); radioLp[c].reset();
            bump[c].reset(); svf[c].reset(); hold[c] = 0; holdCount[c] = 0;
            for (auto& d : diff[c]) d.clear();
        }
        modPh = tremPh = filtPh = wowPh = flutPh = revPh = 0.0;
        env = slowEnv = 0.0; swellGain = 1.0; duckGain = 1.0;
        primed = false;
        lastMachine = -1;
        crackle = 0.0;
    }

    void setParams (const Params& p) { params = p; }
    void setBpm (double b) { bpm = (b > 1.0 && b < 1000.0) ? b : 120.0; }

    std::atomic<float> currentMs { 0.0f };

    // ms the Time knob actually gives for this machine (ranges differ per machine)
    double effectiveMs (const Params& p) const
    {
        double ms = p.sync ? divisionBeats (p.division) * 60000.0 / bpm : (double) p.timeMs;
        if (p.machine == Bucket)
        {
            const bool dbl = p.p1 >= 0.5f;
            ms = std::clamp (ms, dbl ? 80.0 : 40.0, dbl ? 800.0 : 400.0);
        }
        else if (p.machine == LoFi) ms = std::clamp (ms, 2.0, kMaxTimeSec * 1000.0);
        else ms = std::clamp (ms, 60.0, kMaxTimeSec * 1000.0);
        return ms;
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const Params& p = params;
        const int m = std::clamp (p.machine, 0, kNumMachines - 1);
        if (m != lastMachine)
        {
            for (auto& l : main) l.clear();
            for (auto& l : second) l.clear();
            for (auto& s : shifter) s.reset();
            lastMachine = m;
        }

        const double tgt = effectiveMs (p) * fs / 1000.0;
        if (! primed) { tSamp = tgt; primed = true; }

        const double rep = std::clamp ((double) p.repeats, 0.0, 1.0) * 0.98;
        const double mix = std::clamp ((double) p.mix, 0.0, 1.0);
        double dry = mix <= 0.5 ? 1.0 : 2.0 * (1.0 - mix);
        const double wet = mix >= 0.5 ? 1.0 : 2.0 * mix;
        const double filt = std::clamp ((double) p.filter, 0.0, 1.0);
        const double grit = std::clamp ((double) p.grit, 0.0, 1.0);
        const double speedHz = 0.1 * std::pow (80.0, std::clamp ((double) p.speed, 0.0, 1.0)); // 0.1..8 Hz
        const double depth = std::clamp ((double) p.depth, 0.0, 1.0);
        const double p1 = std::clamp ((double) p.p1, 0.0, 1.0), p2 = std::clamp ((double) p.p2, 0.0, 1.0);

        // ---- per-machine colour of the repeats ----
        double lpHz = 20000.0, hpHz = 20.0, drive = 1.0 + grit * 5.0, modMs = depth * 4.0;
        double lp2Hz = 20000.0, bumpDb = 0.0, loss = 0.0;
        switch (m)
        {
            case Tape:
                lpHz = 9500.0 * std::pow (2500.0 / 9500.0, filt);           // Tape Age
                hpHz = 50.0 + 90.0 * filt;
                lp2Hz = p1 >= 0.5 ? 20000.0 : 12000.0;                       // fast speed = brighter
                drive = 1.2 + grit * 4.0;                                    // Bias
                bumpDb = 4.0 * p2;
                modMs = 0.0;                                                 // own wow/flutter below
                break;
            case Bucket:
            {
                const bool dbl = p1 >= 0.5;
                lpHz = (dbl ? 3500.0 : 6000.0) * std::pow (0.25, filt);      // Cutoff
                lp2Hz = lpHz * 1.4;
                hpHz = 60.0;
                drive = 1.3 + grit * 2.0;
                loss = grit;                                                 // Bucket Loss
                bumpDb = 3.0 * p2;
                break;
            }
            case Filter:
                break; // Filter knob is the LFO filter centre; repeats stay full range
            default:
                // Filter: 0 = flat; up to ~0.6 progressively darker; beyond, thinner too
                lpHz = 20000.0 * std::pow (1.0 / 14.0, std::min (filt, 0.6) / 0.6);
                hpHz = filt > 0.6 ? 40.0 * std::pow (20.0, (filt - 0.6) / 0.4) : 20.0;
                if (filt > 0.6) lpHz *= 1.0 + 2.5 * (filt - 0.6);
                if (m == Digital) hpHz = std::max (hpHz, 20.0 * std::pow (30.0, p2)); // Low Cut
                break;
        }
        for (int c = 0; c < 2; ++c)
        {
            lp[c].set (fs, lpHz); lp2[c].set (fs, lp2Hz); hp[c].set (fs, hpHz);
            bump[c].lowShelf (fs, 110.0, bumpDb);
        }
        const double driveNorm = 1.0 / drive;

        // machine extras
        const double smear = m == Digital ? p1 * 0.7 : 0.0;
        const double bRatio = 0.25 + 1.75 * p1;               // Dual: B = 25..200 % of A
        const bool series = p2 < 0.5;
        const int pattern = std::clamp ((int) (p1 * kNumPatterns), 0, kNumPatterns - 1);
        const double spread = p2;
        const double iceRatio = std::pow (2.0, iceInterval (std::clamp ((int) (p1 * kNumIntervals), 0, kNumIntervals - 1)) / 12.0);
        const double duckThr = -20.0 - 40.0 * p1;              // Sensitivity: higher = ducks at lower levels
        const double duckRel = std::exp (-1.0 / ((0.05 + 1.2 * p2) * fs));
        const double riseSec = 0.04 + 2.0 * p1 * p1;
        const double tremHz = 0.5 * std::pow (24.0, p1);       // 0.5..12 Hz
        const double tremDepth = p2;
        const double crush = m == LoFi ? p1 : 0.0;
        const double vinyl = m == LoFi ? p2 : 0.0;
        const int holdN = std::max (1, (int) std::round (1.0 + crush * crush * 11.0)); // up to /12 sample rate
        const double bits = 16.0 - crush * 10.0;
        const double q = std::pow (2.0, bits - 1.0);
        if (m == LoFi)
            for (int c = 0; c < 2; ++c) { radioHp[c].set (fs, 250.0 + 400.0 * crush); radioLp[c].set (fs, 5000.0 - 2500.0 * crush); }
        if (m == Filter)
            for (int c = 0; c < 2; ++c) svf[c].set (fs, 800.0, p1); // updated per sample below

        const double modInc = speedHz / fs;
        const double modAmp = modMs * fs / 1000.0;
        const double wowAmp = m == Tape ? depth * 0.0025 * fs : 0.0;  // up to +-2.5 ms
        const double wowInc = (0.2 + 2.8 * std::clamp ((double) p.speed, 0.0, 1.0)) / fs;
        const double flutAmp = m == Tape ? depth * 0.00025 * fs : 0.0;
        const double flutInc = 7.0 / fs;
        const double bucketWobble = m == Bucket ? (0.00005 + depth * 0.002) * fs : 0.0;

        for (int i = 0; i < n; ++i)
        {
            tSamp += (tgt - tSamp) * timeGlide;

            const double l = inL[i], r = inR[i];
            const double monoIn = 0.5 * (l + r);

            // envelope (Duck / Swell)
            const double a = std::abs (monoIn);
            env = a > env ? envAtk * (env - a) + a : envRel * env;   // fast follower: sees notes end
            slowEnv += (env - slowEnv) * (1.0 / (0.15 * fs));

            double feedGain = 1.0, dryGain = 1.0;
            if (m == Swell)
            {
                // new note: envelope jumps well above its recent level -> restart the swell
                if (env > 0.003 && env > slowEnv * 2.5 && swellGain > 0.6) swellGain = 0.0;
                swellGain = std::min (1.0, swellGain + 1.0 / (riseSec * fs));
                const double sg = 0.5 - 0.5 * std::cos (kPi * swellGain);
                feedGain = sg;
                dryGain = 1.0 - p2 * (1.0 - sg);
            }

            // modulation (delay time)
            modPh += modInc; if (modPh >= 1.0) modPh -= 1.0;
            double mod = modAmp > 0.0 ? std::sin (2 * kPi * modPh) * modAmp : 0.0;
            if (m == Tape)
            {
                wowPh += wowInc;   if (wowPh >= 1.0) wowPh -= 1.0;
                flutPh += flutInc; if (flutPh >= 1.0) flutPh -= 1.0;
                mod += std::sin (2 * kPi * wowPh) * wowAmp + std::sin (2 * kPi * flutPh) * flutAmp;
            }
            if (m == Bucket) mod += std::sin (2 * kPi * modPh) * bucketWobble;
            const double d = std::max (2.0, tSamp + mod);

            double wl = 0.0, wr = 0.0;

            if (m == Dual)
            {
                const double dB = std::max (2.0, tSamp * bRatio + mod);
                const double inA = monoIn * feedGain;
                const double a0 = colour (main[0].read (d), 0, driveNorm, drive, loss, 0.0);
                const double b0 = colour (second[0].read (dB), 1, driveNorm, drive, loss, 0.0);
                main[0].write (softClip (inA + rep * a0));
                second[0].write (softClip ((series ? a0 : inA) + rep * b0));
                wl = a0; wr = b0;
                if (series) { wl = 0.6 * a0 + 0.4 * b0; wr = 0.4 * a0 + 0.6 * b0; }
            }
            else if (m == Pattern)
            {
                const auto& taps = patternTaps (pattern);
                for (int c = 0; c < 2; ++c)
                {
                    const double x = (c == 0 ? l : r) * feedGain;
                    const double last = colour (main[(size_t) c].read (d), c, driveNorm, drive, loss, 0.0);
                    main[(size_t) c].write (softClip (x + rep * last));
                    double sum = 0.0;
                    for (const auto& t : taps)
                    {
                        const double v = t.pos >= 0.999f ? last : main[(size_t) c].read (std::max (2.0, d * t.pos));
                        const double pan = t.pan * spread;          // -1..1
                        const double g = c == 0 ? std::sqrt (0.5 * (1.0 - pan)) : std::sqrt (0.5 * (1.0 + pan));
                        sum += v * t.level * g * 1.4142;
                    }
                    (c == 0 ? wl : wr) = sum;
                }
            }
            else if (m == Reverse)
            {
                // two overlapping grains read the line backwards over 2 x Time
                revPh += 1.0 / std::max (64.0, tSamp);
                if (revPh >= 1.0) revPh -= 1.0;
                const double shape = 0.5 + 1.5 * p1; // window: 0.5 = sharper, 2 = very smooth
                for (int c = 0; c < 2; ++c)
                {
                    const double x = (c == 0 ? l : r) * feedGain;
                    double out = 0.0;
                    for (int k = 0; k < 2; ++k)
                    {
                        double ph = revPh + 0.5 * k; ph -= std::floor (ph);
                        const double w = std::pow (std::sin (kPi * ph), shape);
                        out += main[(size_t) c].read (2.0 + 2.0 * tSamp * ph) * w;
                    }
                    out = colour (out * (shape >= 1.0 ? 1.0 : 0.85), c, driveNorm, drive, loss, 0.0);
                    main[(size_t) c].write (softClip (x + rep * out));
                    (c == 0 ? wl : wr) = out;
                }
                const double s = spread * 0.5; // cross-blend for width
                const double nl = wl * (1 - s) + wr * s, nr = wr * (1 - s) + wl * s;
                wl = nl; wr = nr;
            }
            else
            {
                for (int c = 0; c < 2; ++c)
                {
                    const double x = (c == 0 ? l : r) * feedGain;
                    double v = main[(size_t) c].read (d);
                    if (m == Ice) v = (1.0 - p2) * v + p2 * shifter[(size_t) c].process (v, iceRatio) * 1.1;
                    v = colour (v, c, driveNorm, drive, loss, smear);
                    main[(size_t) c].write (softClip (x + rep * v));
                    (c == 0 ? wl : wr) = v;
                }
            }

            // ---- wet-path processing after the line ----
            if (m == Duck)
            {
                const double envDb = 20.0 * std::log10 (env + 1e-9);
                const double target = 1.0 - 0.95 * std::clamp ((envDb - duckThr) / 12.0, 0.0, 1.0);
                // duck down quickly; come back up over the Release time
                duckGain += (target - duckGain) * (target < duckGain ? 0.005 : 1.0 - duckRel);
                wl *= duckGain; wr *= duckGain;
            }
            if (m == Trem)
            {
                tremPh += tremHz / fs; if (tremPh >= 1.0) tremPh -= 1.0;
                const double g = 1.0 - tremDepth * (0.5 + 0.5 * std::sin (2 * kPi * tremPh));
                const double g2 = 1.0 - tremDepth * (0.5 + 0.5 * std::sin (2 * kPi * (tremPh + 0.5 * spread)));
                wl *= g; wr *= g2;
            }
            if (m == Filter)
            {
                filtPh += speedHz / fs; if (filtPh >= 1.0) filtPh -= 1.0;
                const double lfo = lfoWave (std::clamp ((int) (p2 * 4.0), 0, 3), filtPh); // -1..1
                const double centre = 150.0 * std::pow (60.0, filt);                       // 150 Hz..9 kHz
                const double hz = centre * std::pow (2.0, lfo * depth * 2.5);               // +-2.5 octaves
                for (int c = 0; c < 2; ++c) svf[c].set (fs, hz, p1);
                wl = svf[0].lowpass (wl) * (1.0 + 0.3 * p1);
                wr = svf[1].lowpass (wr) * (1.0 + 0.3 * p1);
            }
            if (m == LoFi)
            {
                double* w2[2] = { &wl, &wr };
                for (int c = 0; c < 2; ++c)
                {
                    double v = *w2[c];
                    v = radioLp[c].lp (radioHp[c].hp (v));
                    if (++holdCount[c] >= holdN) { holdCount[c] = 0; hold[c] = std::round (v * q) / q; }
                    *w2[c] = hold[c];
                }
                if (vinyl > 0.0)
                {
                    rng = rng * 1664525u + 1013904223u;
                    const double u = (double) (rng >> 8) / 16777216.0;
                    const double hiss = (u - 0.5) * 0.006 * vinyl;
                    if (u > 1.0 - 0.0004 * vinyl) crackle = (u > 0.99995 ? 0.25 : 0.08) * vinyl;
                    crackle *= 0.93;
                    wl += hiss + crackle; wr += hiss - crackle * 0.7;
                }
            }
            if (m == Tape || m == Bucket) { wl = bump[0].process (wl); wr = bump[1].process (wr); }

            outL[i] = (float) std::clamp (l * dry * dryGain + wl * wet, -1.0, 1.0);
            outR[i] = (float) std::clamp (r * dry * dryGain + wr * wet, -1.0, 1.0);
        }
        currentMs.store ((float) (tSamp * 1000.0 / fs));
    }

private:
    static double lfoWave (int w, double ph)
    {
        switch (w)
        {
            case 1: return ph < 0.5 ? 4 * ph - 1 : 3 - 4 * ph;   // triangle
            case 2: return ph < 0.5 ? 1.0 : -1.0;                // square
            case 3: return 2 * ph - 1;                           // ramp
            default: return std::sin (2 * kPi * ph);
        }
    }

    // Shape one repeat: high/low-pass, saturation (Grit), bucket loss, smear.
    inline double colour (double x, int c, double driveNorm, double drive, double loss, double smear) noexcept
    {
        x = lp2[c].lp (lp[c].lp (hp[c].hp (x)));
        if (smear > 0.0)
        {
            // two allpass diffusers (smear), unity gain
            for (int k = 0; k < 2; ++k)
            {
                auto& line = diff[c][(size_t) k];
                const double delayed = line.read (line.size() - 12);
                const double y = -smear * x + delayed;
                line.write ((float) (x + smear * y));
                x = y;
            }
        }
        if (drive > 1.0001) x = std::tanh (x * drive) * driveNorm;
        if (loss > 0.0)
        {
            rng = rng * 1664525u + 1013904223u;
            x = x * (1.0 - 0.12 * loss) + ((double) (rng >> 8) / 16777216.0 - 0.5) * 0.002 * loss;
        }
        return x;
    }

    double fs = 48000.0, bpm = 120.0, timeGlide = 0.0003, envAtk = 0.99, envRel = 0.9995, tSamp = 0.0;
    double modPh = 0, tremPh = 0, filtPh = 0, wowPh = 0, flutPh = 0, revPh = 0;
    double env = 0, slowEnv = 0, swellGain = 1, duckGain = 1, crackle = 0;
    double hold[2] {};
    int holdCount[2] {};
    uint32_t rng = 22222u;
    bool primed = false;
    int lastMachine = -1;
    Params params;
    std::array<Line, 2> main, second;
    std::array<PitchShifter, 2> shifter;
    OnePole lp[2], lp2[2], hp[2], radioHp[2], radioLp[2];
    Biquad bump[2];
    Svf svf[2];
    std::array<Line, 2> diff[2];
};

} // namespace tmd
