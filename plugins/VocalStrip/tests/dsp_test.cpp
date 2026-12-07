// Offline checks for VocalDSP.h (no JUCE needed). Not part of the plug-in build.
//   g++ -std=c++17 -O2 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test
#include "VocalDSP.h"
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

static std::vector<float> run (const Params& p, std::vector<float> x)
{
    Engine e; e.prepare (fs); e.setParams (p);
    for (size_t i = 0; i < x.size(); i += 512)
        e.process (x.data() + i, (int) std::min<size_t> (512, x.size() - i));
    return x;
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
            { "dsfreq", { 3000, 12000 } }, { "dsthr", { -50, 0 } }, { "dsrange", { 0, 20 } } };
        int bad = 0;
        for (int v = 0; v < 2; ++v)
            for (int s = 0; s < 3; ++s)
                for (auto& [id, val] : setupFor ((Voice) v, (Style) s))
                {
                    auto it = ranges.find (id);
                    if (it == ranges.end() || val < it->second.first || val > it->second.second)
                    { std::printf ("     out of range / unknown: %s = %g\n", id, val); ++bad; }
                }
        check (bad == 0, "setup tables: all IDs known and in range (bad count)", bad);
    }

    // ---- A realistic chain on noise: finite, and CPU cost --------------------------------------------
    {
        auto p = Params {};
        p.mic = (int) MicType::LargeCondenser; p.gateOn = true;
        p.presDb = 3; p.airDb = 2; p.lmidDb = -3;
        std::mt19937 rng (1); std::normal_distribution<float> nd (0.0f, 0.1f);
        std::vector<float> x ((size_t) (60 * fs));
        for (auto& s : x) s = nd (rng);
        const auto t0 = std::chrono::steady_clock::now();
        auto out = run (p, x);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        bool finite = true; for (float s : out) finite &= std::isfinite (s);
        check (finite, "60 s of noise through full chain: finite", 1);
        check (ms < 2000, "60 s of audio processed in (ms)", ms);
    }

    std::printf (failures == 0 ? "\nALL DSP CHECKS PASSED\n" : "\n%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
