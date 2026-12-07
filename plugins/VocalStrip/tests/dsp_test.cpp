// Offline checks for the Vocal Strip DSP (no JUCE needed). Not part of the plug-in build.
//   g++ -std=c++17 -O2 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test
#include "VocalEngine.h"
#include "VocalSetup.h"
#include <chrono>
#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace vsdsp;
static int failures = 0;
static const double fs = 48000.0;

static void check (bool ok, const char* what, double got)
{
    std::printf ("%s  %-58s %8.2f\n", ok ? "PASS" : "FAIL", what, got);
    if (! ok) ++failures;
}

static std::vector<float> sine (double hz, double dbfs, double secs)
{
    std::vector<float> v ((size_t) (secs * fs));
    const double a = dbToGain (dbfs);
    for (size_t i = 0; i < v.size(); ++i) v[i] = (float) (a * std::sin (2 * kPi * hz * (double) i / fs));
    return v;
}

// RMS in dB over the last `secs` of the buffer
static double tailRmsDb (const std::vector<float>& v, double secs)
{
    const size_t n = (size_t) (secs * fs), start = v.size() - n;
    double e = 0; for (size_t i = start; i < v.size(); ++i) e += (double) v[i] * v[i];
    return 10 * std::log10 (e / (double) n + 1e-30);
}

// "Neutral" params: every module transparent
static Params flat()
{
    Params p;
    p.hpfHz = 20; p.hpfSlope = 0;
    p.c1Ratio = 1; p.c2Ratio = 1;
    p.dsRangeDb = 0;
    return p;
}

// Runs the engine; returns the left output (and the right one in `right`).
static std::vector<float> run (const Params& p, std::vector<float> x, std::vector<float>* right = nullptr)
{
    Engine e; e.prepare (fs); e.setParams (p);
    std::vector<float> r (x.size());
    for (size_t i = 0; i < x.size(); i += 512)
        e.process (x.data() + i, r.data() + i, (int) std::min<size_t> (512, x.size() - i));
    if (right) *right = r;
    return x;
}

static std::vector<float> impulse (double secs, float amp = 0.5f)
{
    std::vector<float> v ((size_t) (secs * fs), 0.0f);
    v[0] = amp;
    return v;
}

// index of the largest |sample| in [from, to) seconds
static double peakTime (const std::vector<float>& v, double from, double to)
{
    size_t best = (size_t) (from * fs); float mx = -1;
    for (size_t i = (size_t) (from * fs); i < std::min (v.size(), (size_t) (to * fs)); ++i)
        if (std::abs (v[i]) > mx) { mx = std::abs (v[i]); best = i; }
    return (double) best / fs;
}

static double peakIn (const std::vector<float>& v, double from, double to)
{
    double mx = 0;
    for (size_t i = (size_t) (from * fs); i < std::min (v.size(), (size_t) (to * fs)); ++i) mx = std::max (mx, (double) std::abs (v[i]));
    return mx;
}

static double rmsDbIn (const std::vector<float>& v, double from, double to)
{
    double e = 0; size_t n = 0;
    for (size_t i = (size_t) (from * fs); i < std::min (v.size(), (size_t) (to * fs)); ++i, ++n) e += (double) v[i] * v[i];
    return 10 * std::log10 (e / (double) std::max<size_t> (1, n) + 1e-30);
}

static double gainDb (const Params& p, double hz, double inDb = -20.0)
{
    const auto in = sine (hz, inDb, 1.0);
    return tailRmsDb (run (p, in), 0.25) - tailRmsDb (in, 0.25);
}

int main()
{
    // ---- Transparency ----------------------------------------------------------
    check (std::abs (gainDb (flat(), 1000)) < 0.1, "flat params: 1 kHz unity (dB)", gainDb (flat(), 1000));
    {
        std::vector<float> z ((size_t) fs, 0.0f);
        auto out = run (Params {}, z);
        bool finite = true; double mx = 0;
        for (float s : out) { finite &= std::isfinite (s); mx = std::max (mx, (double) std::abs (s)); }
        check (finite && mx < 1e-6, "defaults: silence in -> silence out (peak)", mx);
    }

    // ---- HPF ---------------------------------------------------------------------------
    { auto p = flat(); p.hpfHz = 80; p.hpfSlope = 1;
      check (gainDb (p, 40) < -20, "HPF 80 Hz 24 dB/oct: 40 Hz cut (dB)", gainDb (p, 40));
      check (gainDb (p, 300) > -0.5, "HPF 80 Hz 24 dB/oct: 300 Hz passes (dB)", gainDb (p, 300)); }

    // ---- Mic correction -----------------------------------------------------------------
    { auto p = flat(); p.mic = (int) MicType::SM7;
      check (gainDb (p, 12000) > 2.5, "SM7 correction: lifts 12 kHz (dB)", gainDb (p, 12000));
      p.micAmount = 0;
      check (std::abs (gainDb (p, 12000)) < 0.1, "SM7 correction at 0%: transparent (dB)", gainDb (p, 12000)); }

    // ---- Gate ----------------------------------------------------------------------------
    { auto p = flat(); p.gateOn = true; p.gateThrDb = -50; p.gateRangeDb = 18;
      check (std::abs (gainDb (p, 1000, -70) + 18) < 0.5, "gate: -70 dB tone held down by range (dB)", gainDb (p, 1000, -70));
      check (std::abs (gainDb (p, 1000, -20)) < 0.1, "gate: -20 dB tone passes (dB)", gainDb (p, 1000, -20));
      // hysteresis: a level between close (-54) and open (-50) after opening stays open
      auto x = sine (1000, -20, 0.5); auto y = sine (1000, -52, 1.0);
      x.insert (x.end(), y.begin(), y.end());
      const auto out = run (p, x);
      check (std::abs (tailRmsDb (out, 0.25) - tailRmsDb (x, 0.25)) < 0.5, "gate: stays open inside hysteresis (dB)",
             tailRmsDb (out, 0.25) - tailRmsDb (x, 0.25)); }

    // ---- Comp 1 (peak) ---------------------------------------------------------------------
    { auto p = flat(); p.c1ThrDb = -20; p.c1Ratio = 4; p.c1AtkMs = 1; p.c1RelMs = 50;
      // peak -6 dBFS: 14 dB over -> 10.5 dB reduction; makeup = reduction at -12 dBFS = 6 dB
      const double g = gainDb (p, 1000, -6);
      check (std::abs (g - (-10.5 + 6.0)) < 1.0, "comp 1 4:1 @-20: -6 dBFS peak -> -4.5 dB net", g);
      p.c1Mix = 0;
      check (std::abs (gainDb (p, 1000, -6)) < 0.05, "comp 1 mix 0%: dry (dB)", gainDb (p, 1000, -6));
      p.c1Mix = 0.5;
      const double half = gainDb (p, 1000, -6);
      check (half < -0.5 && half > g, "comp 1 mix 50%: between dry and wet (dB)", half); }

    // ---- Comp 2 (RMS) --------------------------------------------------------------------------
    { auto p = flat(); p.c2ThrDb = -30; p.c2Ratio = 3; p.c2AtkMs = 10; p.c2RelMs = 200;
      // sine at -10 dBFS peak = -13 dBFS RMS: 17 dB over -> 11.3 dB reduction; makeup at -12 = 12 over -> 8 dB
      const double g = gainDb (p, 1000, -10);
      // makeup = reduction at -12 dBFS = 18 dB over * 2/3 = 12 dB -> net +0.7 dB
      check (std::abs (g - (-11.33 + 12.0)) < 1.0, "comp 2 3:1 @-30 RMS: -13 dB RMS -> +0.7 dB net", g); }

    // ---- De-esser ------------------------------------------------------------------------------
    { auto p = flat(); p.dsHz = 6000; p.dsThrDb = -30; p.dsRangeDb = 8;
      const double cut = gainDb (p, 9000, -10);
      check (cut < -5.0 && cut > -8.5, "de-ess split: loud 9 kHz cut, at most range (dB)", cut);
      check (std::abs (gainDb (p, 500, -10)) < 0.2, "de-ess split: 500 Hz untouched (dB)", gainDb (p, 500, -10));
      check (std::abs (gainDb (p, 9000, -40)) < 0.2, "de-ess: quiet 9 kHz below threshold untouched (dB)", gainDb (p, 9000, -40));
      // wide mode: a mix of loud 9 kHz + 500 Hz turns the 500 Hz down too
      auto a = sine (500, -12, 1.0), b = sine (9000, -10, 1.0);
      for (size_t i = 0; i < a.size(); ++i) a[i] += b[i];
      p.dsWide = true;
      auto outW = run (p, a);
      p.dsWide = false;
      auto outS = run (p, a);
      check (tailRmsDb (outW, 0.25) < tailRmsDb (outS, 0.25) - 1.0, "de-ess wide reduces more than split (dB diff)",
             tailRmsDb (outS, 0.25) - tailRmsDb (outW, 0.25));
      p.dsListen = true;
      check (gainDb (p, 500, -10) < -30, "de-ess listen: 500 Hz mostly removed (dB)", gainDb (p, 500, -10)); }

    // ---- EQ ---------------------------------------------------------------------------------------
    { auto p = flat(); p.presDb = 6; p.presHz = 4000;
      check (std::abs (gainDb (p, 4000) - 6) < 0.3, "presence +6 @ 4 kHz (dB)", gainDb (p, 4000));
      p = flat(); p.airDb = 4; p.airHz = 12000;
      check (std::abs (gainDb (p, 18000) - 4) < 0.6, "air shelf +4 (dB at 18 kHz)", gainDb (p, 18000)); }

    // ---- Setup tables stay inside the parameter ranges --------------------------------------------
    {
        const std::map<std::string, std::pair<float, float>> ranges {
            { "hpf", { 20, 300 } }, { "body", { -12, 12 } }, { "bodyfreq", { 60, 400 } }, { "lmid", { -12, 12 } },
            { "lmidfreq", { 150, 1000 } }, { "lmidq", { 0.4f, 6 } }, { "mid", { -12, 12 } }, { "midfreq", { 400, 3000 } },
            { "midq", { 0.4f, 6 } }, { "pres", { -12, 12 } }, { "presfreq", { 1500, 8000 } }, { "presq", { 0.4f, 6 } },
            { "air", { -12, 12 } }, { "airfreq", { 6000, 16000 } },
            { "c1thr", { -50, 0 } }, { "c1ratio", { 1, 20 } }, { "c1att", { 0.1f, 50 } }, { "c1rel", { 10, 1000 } },
            { "c1mix", { 0, 1 } }, { "c1gain", { -12, 12 } },
            { "c2thr", { -50, 0 } }, { "c2ratio", { 1, 20 } }, { "c2att", { 0.1f, 100 } }, { "c2rel", { 10, 2000 } },
            { "c2mix", { 0, 1 } }, { "c2gain", { -12, 12 } },
            { "dsfreq", { 3000, 12000 } }, { "dsthr", { -50, 0 } }, { "dsrange", { 0, 20 } },
            // effects in the factory presets
            { "slapon", { 0, 1 } }, { "slaptime", { 40, 200 } }, { "slaplevel", { 0, 1 } },
            { "dlyon", { 0, 1 } }, { "dlynote", { 0, kNumDelayNotes - 1 } }, { "dlyfb", { 0, 0.95f } },
            { "dlyhicut", { 1000, 16000 } }, { "dlylevel", { 0, 1 } },
            { "revon", { 0, 1 } }, { "revtype", { 0, kNumReverbTypes - 1 } }, { "revdecay", { 0.2f, 6 } },
            { "revpre", { 0, 150 } }, { "revtone", { 2000, 12000 } }, { "revlevel", { 0, 1 } }, { "duck", { 0, 18 } } };
        int bad = 0;
        for (int v = 0; v < 2; ++v)
            for (int s = 0; s < 3; ++s)
                for (auto& [id, val] : [&] { auto a = setupFor ((Voice) v, (Style) s); auto b = fxFor ((Style) s);
                                             a.insert (a.end(), b.begin(), b.end()); return a; }())
                {
                    auto it = ranges.find (id);
                    if (it == ranges.end() || val < it->second.first || val > it->second.second)
                    { std::printf ("     out of range / unknown: %s = %g\n", id, val); ++bad; }
                }
        check (bad == 0, "setup + preset FX tables: all IDs known and in range (bad)", bad);
    }


    // ==== Stage 3-5 effects ========================================================================
    // FX off: stereo out is identical L / R
    { std::vector<float> r; auto l = run (flat(), sine (1000, -20, 0.5), &r);
      double d = 0; for (size_t i = 0; i < l.size(); ++i) d = std::max (d, (double) std::abs (l[i] - r[i]));
      check (d < 1e-7, "effects off: left == right (max diff)", d); }

    // Tempo sync
    check (std::abs (delayTimeMs (3, 120, 0) - 500) < 0.01, "sync 1/4 @ 120 BPM = 500 ms", delayTimeMs (3, 120, 0));
    check (std::abs (delayTimeMs (5, 120, 0) - 375) < 0.01, "sync 1/8 dot @ 120 BPM = 375 ms", delayTimeMs (5, 120, 0));
    check (std::abs (delayTimeMs (4, 90, 0) - 444.44) < 0.1, "sync 1/4 trip @ 90 BPM = 444 ms", delayTimeMs (4, 90, 0));
    check (std::abs (delayTimeMs (0, 120, 333) - 333) < 0.01, "free time passes through (ms)", delayTimeMs (0, 120, 333));

    // Delay: first echo at the set time
    { auto p = flat(); p.dlyOn = true; p.dlyMs = 250; p.dlyFb = 0.4f; p.dlyMod = 0; p.dlyLoCutHz = 20; p.dlyHiCutHz = 18000; p.dlyLevel = 1;
      std::vector<float> r; auto l = run (p, impulse (1.0), &r);
      check (std::abs (peakTime (l, 0.1, 0.4) - 0.25) < 0.002, "delay 250 ms: first echo at (s)", peakTime (l, 0.1, 0.4));
      check (std::abs (peakTime (l, 0.4, 0.6) - 0.50) < 0.002, "delay: second echo at (s)", peakTime (l, 0.4, 0.6));
      const double ratio = peakIn (l, 0.4, 0.6) / peakIn (l, 0.1, 0.4);
      check (std::abs (ratio - 0.4) < 0.1, "delay feedback 40%: 2nd/1st echo ratio", ratio);
      // ping-pong: 1st echo left only, 2nd right only
      p.dlyPing = true;
      l = run (p, impulse (1.0), &r);
      check (peakIn (l, 0.2, 0.3) > 0.2 && peakIn (r, 0.2, 0.3) < 1e-3, "ping-pong: 1st echo left only (L peak)", peakIn (l, 0.2, 0.3));
      check (peakIn (r, 0.45, 0.55) > 0.1 && peakIn (l, 0.45, 0.55) < 1e-3, "ping-pong: 2nd echo right only (R peak)", peakIn (r, 0.45, 0.55)); }

    // Delay at max feedback on loud noise stays bounded
    { auto p = flat(); p.dlyOn = true; p.dlyMs = 120; p.dlyFb = 0.95f; p.dlyMod = 1; p.dlyLevel = 1; p.dlyLoCutHz = 20; p.dlyHiCutHz = 18000;
      std::mt19937 rng (2); std::normal_distribution<float> nd (0.0f, 0.3f);
      std::vector<float> x ((size_t) (10 * fs)); for (auto& s : x) s = nd (rng);
      auto out = run (p, x);
      double mx = 0; bool fin = true; for (float s : out) { fin &= std::isfinite (s); mx = std::max (mx, (double) std::abs (s)); }
      check (fin && mx < 6.0, "delay 95% feedback, 10 s loud noise: bounded (peak)", mx); }

    // Switching the delay off fades the echoes out
    { auto p = flat(); p.dlyOn = true; p.dlyMs = 200; p.dlyFb = 0.8f; p.dlyLevel = 1;
      Engine e; e.prepare (fs); e.setParams (p);
      auto x = sine (1000, -10, 0.5); std::vector<float> r (x.size());
      e.process (x.data(), r.data(), (int) x.size());
      p.dlyOn = false; e.setParams (p);
      std::vector<float> z ((size_t) fs, 0.0f), zr (z.size());
      for (size_t i = 0; i < z.size(); i += 512) e.process (z.data() + i, zr.data() + i, (int) std::min<size_t> (512, z.size() - i));
      check (peakIn (z, 0.3, 1.0) < 1e-4, "delay switched off: echoes gone after 300 ms (peak)", peakIn (z, 0.3, 1.0)); }

    // Slapback
    { auto p = flat(); p.slapOn = true; p.slapMs = 110; p.slapLevel = 1;
      auto l = run (p, impulse (0.5));
      check (std::abs (peakTime (l, 0.05, 0.3) - 0.110) < 0.002, "slapback 110 ms: echo at (s)", peakTime (l, 0.05, 0.3));
      check (peakIn (l, 0.2, 0.5) < 1e-3, "slapback: a single echo, no repeats (peak)", peakIn (l, 0.2, 0.5)); }

    // Reverb: tail present, decays roughly at RT60
    for (int t = 0; t < kNumReverbTypes; ++t)
    { auto p = flat(); p.revOn = true; p.revType = t; p.revDecayS = 1.0f; p.revPreMs = 0; p.revLevel = 1; p.revToneHz = 8000;
      auto x = sine (800, -10, 0.3); x.resize ((size_t) (2.5 * fs), 0.0f);
      auto l = run (p, x);
      const double early = rmsDbIn (l, 0.35, 0.45), late = rmsDbIn (l, 1.25, 1.35);
      const char* names[] = { "plate", "room", "hall" };
      char what[96]; std::snprintf (what, sizeof what, "reverb %s RT60 1 s: drop over 0.9 s (dB, ~-54)", names[t]);
      check (early > -45 && early - late > 38 && early - late < 75, what, late - early); }

    // Doubler: decorrelates L / R, nothing below 150 Hz added
    { auto p = flat(); p.dblOn = true; p.dblMix = 1; p.dblWidth = 1; p.dblCents = 10; p.dblMs = 20;
      std::mt19937 rng (3); std::normal_distribution<float> nd (0.0f, 0.1f);
      std::vector<float> x ((size_t) (2 * fs)); for (auto& s : x) s = nd (rng);
      std::vector<float> r; auto l = run (p, x, &r);
      double sl = 0, sr = 0, slr = 0;
      for (size_t i = (size_t) fs; i < l.size(); ++i) { sl += (double) l[i] * l[i]; sr += (double) r[i] * r[i]; slr += (double) l[i] * r[i]; }
      const double corr = slr / std::sqrt (sl * sr);
      check (corr < 0.9, "doubler width 100%: L/R correlation (dry centre included)", corr);
      check (std::abs (10 * std::log10 (sl / sr)) < 1.0, "doubler: L and R balanced (dB)", 10 * std::log10 (sl / sr));
      p.monoCheck = true;
      l = run (p, x, &r);
      double d = 0; for (size_t i = 0; i < l.size(); ++i) d = std::max (d, (double) std::abs (l[i] - r[i]));
      check (d < 1e-7, "mono check: left == right (max diff)", d);
      p.monoCheck = false; p.dblWidth = 1;
      check (std::abs (gainDb (p, 60, -20)) < 1.0, "doubler: 60 Hz within 1 dB (dB)", gainDb (p, 60, -20)); }

    // Exciter
    { auto p = flat(); p.excOn = true; p.excHz = 5000; p.excAmt = 0;
      check (std::abs (gainDb (p, 3000)) < 0.01, "exciter amount 0: transparent (dB)", gainDb (p, 3000));
      p.excAmt = 1;
      check (std::abs (gainDb (p, 500)) < 0.2, "exciter: 500 Hz untouched (dB)", gainDb (p, 500));
      // a 4 kHz tone (just below Tune): second harmonic at 8 kHz appears
      auto in = sine (4000, -10, 1.0);
      auto out = run (p, in);
      // measure 8 kHz content with a simple DFT bin
      auto bin = [] (const std::vector<float>& v, double hz) { double re = 0, im = 0; size_t n0 = v.size() / 2;
          for (size_t i = n0; i < v.size(); ++i) { re += v[i] * std::cos (2 * kPi * hz * i / fs); im += v[i] * std::sin (2 * kPi * hz * i / fs); }
          return 20 * std::log10 (std::sqrt (re * re + im * im) / (double) (v.size() - n0) * 2 + 1e-12); };
      check (bin (out, 8000) - bin (in, 8000) > 30, "exciter: adds 2nd harmonic of 4 kHz (dB rise at 8k)", bin (out, 8000) - bin (in, 8000)); }

    // Ducking: loud vocal turns the FX down by about the Duck amount
    { Ducker d; d.prepare (fs);
      double g = 1; auto x = sine (1000, -10, 0.5);
      for (float s : x) g = d.process (s, 12.0);
      check (std::abs (gainToDb (g) + 12) < 0.5, "ducker: -10 dBFS vocal ducks FX by 12 dB (dB)", gainToDb (g));
      auto q = sine (1000, -60, 2.0); for (float s : q) g = d.process (s, 12.0);
      check (gainToDb (g) > -0.1, "ducker: quiet vocal leaves FX alone (dB)", gainToDb (g)); }

    // Series routing: reverb with blend 100% hears only the echoes
    { auto p = flat(); p.revOn = true; p.revLevel = 1; p.revDecayS = 0.5f; p.revPreMs = 0; p.fxSeries = true; p.fxBlend = 1;
      auto l = run (p, impulse (1.0)), dry = run (flat(), impulse (1.0));
      double d = 0; for (size_t i = 0; i < l.size(); ++i) d = std::max (d, (double) std::abs (l[i] - dry[i]));
      check (d < 1e-6, "series 100%, no delays: reverb silent (diff from dry)", d);
      p.slapOn = true; p.slapLevel = 1; p.slapMs = 100;
      l = run (p, impulse (1.0));
      check (rmsDbIn (l, 0.15, 0.25) > -90, "series 100% + slap: reverb on the echo (dB)", rmsDbIn (l, 0.15, 0.25)); }

    // De-ess Listen mutes the effects
    { auto p = flat(); p.dsListen = true; p.dlyOn = true; p.dlyMs = 100; p.dlyLevel = 1; p.revOn = true; p.revLevel = 1;
      auto x = impulse (0.5);
      auto l = run (p, x);
      check (peakIn (l, 0.05, 0.5) < 1e-4, "listen: effects muted (peak after 50 ms)", peakIn (l, 0.05, 0.5)); }

    // Defaults with all effects on: silence in -> silence out
    { auto p = Params {}; p.excOn = p.dblOn = p.dlyOn = p.slapOn = p.revOn = true;
      std::vector<float> z ((size_t) fs, 0.0f); std::vector<float> r;
      auto out = run (p, z, &r);
      double mx = 0; for (size_t i = 0; i < out.size(); ++i) mx = std::max ({ mx, (double) std::abs (out[i]), (double) std::abs (r[i]) });
      check (mx < 1e-6, "all effects on: silence in -> silence out (peak)", mx); }

    // ---- A realistic chain on noise: finite, and CPU cost --------------------------------------------
    {
        auto p = Params {};
        p.mic = (int) MicType::LargeCondenser; p.gateOn = true;
        p.presDb = 3; p.airDb = 2; p.lmidDb = -3;
        p.excOn = p.dblOn = p.dlyOn = p.slapOn = p.revOn = true; p.duckDb = 6; p.dlyPing = true;
        std::mt19937 rng (1); std::normal_distribution<float> nd (0.0f, 0.1f);
        std::vector<float> x ((size_t) (60 * fs));
        for (auto& s : x) s = nd (rng);
        const auto t0 = std::chrono::steady_clock::now();
        auto out = run (p, x);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        bool finite = true; for (float s : out) finite &= std::isfinite (s);
        check (finite, "60 s of noise, full chain + all effects: finite", 1);
        check (ms < 2000, "60 s of audio processed in (ms)", ms);
    }

    std::printf (failures == 0 ? "\nALL DSP CHECKS PASSED\n" : "\n%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
