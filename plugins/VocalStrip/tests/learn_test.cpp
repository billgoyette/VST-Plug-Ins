// Offline checks for Learn (VocalLearn.h) on synthetic vocal takes. No JUCE needed.
//   g++ -std=c++17 -O2 -I../Source learn_test.cpp -o learn_test && ./learn_test
#include "VocalLearn.h"
#include <chrono>
#include <cstdio>
#include <map>
#include <random>
#include <string>

using namespace vsdsp;
static int failures = 0;
static const double fs = 48000.0;

static void check (bool ok, const char* what, double got)
{
    std::printf ("%s  %-62s %8.2f\n", ok ? "PASS" : "FAIL", what, got);
    if (! ok) ++failures;
}

struct TakeSpec
{
    bool female = false;
    double peakDb = -20.0;          // where the loudest vowel peaks land
    double noiseDb = -62.0;         // white noise floor (RMS); <= -200 for none
    double humDb = -50.0;           // 40 Hz rumble
    double resonanceHz = 0.0;       // a fixed room / mic resonance (+8 dB, Q 6)
    bool sibilants = true;
    bool gaps = true;
    double seconds = 22.0;
    unsigned seed = 1;
};

// A sung-ish take: phrases of notes (harmonic source with vibrato through
// moving vowel formants), quiet gaps, "s" bursts at phrase ends.
static std::vector<float> makeTake (const TakeSpec& t)
{
    std::mt19937 rng (t.seed);
    std::uniform_real_distribution<double> U (0.0, 1.0);
    std::normal_distribution<double> N (0.0, 1.0);
    const size_t len = (size_t) (t.seconds * fs);
    std::vector<double> voc (len, 0.0), sib (len, 0.0);

    const double lowF0 = t.female ? 220.0 : 110.0;
    const int scale[] = { 0, 2, 4, 5, 7, 9, 12 };
    const double vowels[][3] = { { 700, 1200, 2600 }, { 400, 2000, 2800 }, { 300, 900, 2300 }, { 550, 1700, 2500 } };

    size_t pos = (size_t) (0.5 * fs);
    double phase[40] = {};
    while (pos < len - (size_t) fs)
    {
        const double phraseGain = dbToGain ((U (rng) - 0.5) * 8.0);   // phrases vary +/-4 dB
        const int notes = 3 + (int) (U (rng) * 3);
        for (int nI = 0; nI < notes && pos < len - (size_t) fs; ++nI)
        {
            const double f0 = lowF0 * std::pow (2.0, scale[(int) (U (rng) * 7)] / 12.0);
            const auto& vw = vowels[(int) (U (rng) * 4)];
            Biquad f1, f2, f3;
            f1.setPeak (fs, vw[0] * (t.female ? 1.15 : 1.0), 4, 14); f2.setPeak (fs, vw[1] * (t.female ? 1.15 : 1.0), 5, 12);
            f3.setPeak (fs, vw[2] * (t.female ? 1.1 : 1.0), 6, 10);
            const size_t nlen = (size_t) ((0.35 + 0.25 * U (rng)) * fs);
            for (size_t i = 0; i < nlen && pos + i < len; ++i)
            {
                const double tt = (double) i / fs;
                const double env = std::min ({ 1.0, tt / 0.03, ((double) nlen / fs - tt) / 0.06 });
                const double f = f0 * (1.0 + 0.012 * std::sin (2 * kPi * 5.5 * tt));
                double s = 0;
                for (int k = 1; k < 40 && f * k < 9000; ++k)
                {
                    phase[k] += 2 * kPi * f * k / fs;
                    s += std::sin (phase[k]) / k;
                }
                voc[pos + i] = f3.process (f2.process (f1.process (s))) * env * phraseGain;
            }
            pos += nlen;
        }
        if (t.sibilants)
        {
            const size_t slen = (size_t) (0.12 * fs);
            for (size_t i = 0; i < slen && pos + i < len; ++i)
            {
                const double tt = (double) i / fs;
                sib[pos + i] = N (rng) * std::min ({ 1.0, tt / 0.02, (0.12 - tt) / 0.03 }) * phraseGain;
            }
            pos += slen;
        }
        pos += (size_t) ((t.gaps ? 0.5 + 0.4 * U (rng) : 0.0) * fs);
    }

    // shape the "s": band above ~5 kHz, peaking near 7 kHz
    Biquad h1, h2, pk;
    h1.setHighPass (fs, 5000, 0.54119610); h2.setHighPass (fs, 5000, 1.30656296); pk.setPeak (fs, 7000, 1.5, 6);
    for (auto& s : sib) s = pk.process (h2.process (h1.process (s)));

    Biquad res;
    if (t.resonanceHz > 0) res.setPeak (fs, t.resonanceHz, 6, 8);

    // scale: loudest vowel peak -> peakDb; sibilant peaks 4 dB under that
    double vpk = 0, spk = 0;
    for (size_t i = 0; i < len; ++i) { voc[i] = res.process (voc[i]); vpk = std::max (vpk, std::abs (voc[i])); spk = std::max (spk, std::abs (sib[i])); }
    const double gv = dbToGain (t.peakDb) / vpk, gs = spk > 0 ? dbToGain (t.peakDb - 4.0) / spk : 0.0;
    const double gn = t.noiseDb > -200 ? dbToGain (t.noiseDb) : 0.0, gh = t.humDb > -200 ? dbToGain (t.humDb) : 0.0;

    std::vector<float> out (len);
    for (size_t i = 0; i < len; ++i)
        out[i] = (float) (voc[i] * gv + sib[i] * gs + N (rng) * gn + gh * std::sin (2 * kPi * 40.0 * (double) i / fs));
    return out;
}

static learn::Result run (const std::vector<float>& x, int voice = -1, int style = 1, int mic = 0)
{
    return learn::analyse (x.data(), (int) x.size(), fs, voice, style, mic, 1.0f);
}

static float val (const learn::Result& r, const char* id) { return learn::detail::getValue (r.values, id, -999.0f); }

int main()
{
    const std::map<std::string, std::pair<float, float>> ranges {
        { "input", { -18, 18 } }, { "hpf", { 20, 300 } }, { "gateon", { 0, 1 } }, { "gatethr", { -80, -10 } }, { "gaterange", { 0, 60 } },
        { "body", { -12, 12 } }, { "bodyfreq", { 60, 400 } }, { "lmid", { -12, 12 } }, { "lmidfreq", { 150, 1000 } }, { "lmidq", { 0.4f, 6 } },
        { "mid", { -12, 12 } }, { "midfreq", { 400, 3000 } }, { "midq", { 0.4f, 6 } }, { "pres", { -12, 12 } }, { "presfreq", { 1500, 8000 } },
        { "presq", { 0.4f, 6 } }, { "air", { -12, 12 } }, { "airfreq", { 6000, 16000 } },
        { "c1thr", { -50, 0 } }, { "c1ratio", { 1, 20 } }, { "c1att", { 0.1f, 50 } }, { "c1rel", { 10, 1000 } }, { "c1mix", { 0, 1 } }, { "c1gain", { -12, 12 } },
        { "c2thr", { -50, 0 } }, { "c2ratio", { 1, 20 } }, { "c2att", { 0.1f, 100 } }, { "c2rel", { 10, 2000 } }, { "c2mix", { 0, 1 } }, { "c2gain", { -12, 12 } },
        { "dsfreq", { 3000, 12000 } }, { "dsthr", { -50, 0 } }, { "dsrange", { 0, 20 } }, { "output", { -18, 18 } } };
    auto inRange = [&] (const learn::Result& r)
    {
        int bad = 0;
        for (auto& [id, v] : r.values)
        {
            auto it = ranges.find (id);
            if (it == ranges.end() || v < it->second.first || v > it->second.second) { std::printf ("     out of range: %s = %g\n", id, v); ++bad; }
        }
        return bad;
    };

    // ---- Male take with noise, rumble and a 420 Hz room resonance ------------------------------
    {
        TakeSpec t; t.resonanceHz = 420;
        const auto x = makeTake (t);
        const auto t0 = std::chrono::steady_clock::now();
        const auto r = run (x);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("---- male take report ----\n%s%s\n--------------------------\n", r.detail.c_str(), r.message.c_str());
        check (r.ok, "male: analysis succeeds", r.ok);
        check (r.voice == 0 && r.voiceGuessed, "male: voice detected as Male", r.voice);
        check (std::abs (val (r, "input") - 12.0f) <= 1.5f, "male: input trim brings -20 dBFS peaks to about -8 (dB)", val (r, "input"));
        check (val (r, "hpf") <= 0.85f * 110.0f + 2.5f && val (r, "hpf") >= 60.0f, "male: HPF below the lowest note (110 Hz) and above rumble (Hz)", val (r, "hpf"));
        // noise -62 dBFS RMS + 12 dB trim -> about -46 RMS, peaks ~ -36; quiet singing well above
        check (val (r, "gateon") > 0.5f, "male: gate switched on (noisy gaps)", val (r, "gateon"));
        check (val (r, "gatethr") > -45.0f && val (r, "gatethr") < -18.0f, "male: gate threshold between noise and singing (dB)", val (r, "gatethr"));
        check (std::abs (val (r, "lmidfreq") - 420.0f) < 45.0f && val (r, "lmid") < -2.0f, "male: 420 Hz resonance found, Low-Mid cut there (Hz)", val (r, "lmidfreq"));
        check (val (r, "dsfreq") >= 4000 && val (r, "dsfreq") <= 7000, "male: de-ess Freq under the 7 kHz sibilance (Hz)", val (r, "dsfreq"));
        check (val (r, "c1thr") < -10.0f && val (r, "c1thr") > -24.0f, "male: comp 1 threshold under the peaks (dB)", val (r, "c1thr"));
        check (val (r, "c2thr") < val (r, "c1thr"), "male: comp 2 threshold below comp 1 (dB)", val (r, "c2thr"));
        check (inRange (r) == 0, "male: every learned value inside its parameter range", 0);
        {   // play the take through the learned strip: peaks should land near -6 dBFS
            Engine e; e.prepare (fs); e.setParams (learn::detail::paramsFrom (r.values, 0, 1.0f));
            std::vector<float> L (x), R (x.size());
            for (size_t i = 0; i < L.size(); i += 512) e.process (L.data() + i, R.data() + i, (int) std::min<size_t> (512, L.size() - i));
            double pk = 0; for (float s : L) pk = std::max (pk, (double) std::abs (s));
            check (gainToDb (pk) < -3.0 && gainToDb (pk) > -9.0, "male: learned strip output peaks near -6 dBFS (dBFS)", gainToDb (pk));
        }
        check (ms < 3000, "male: 22 s take analysed in (ms)", ms);
    }

    // ---- Female take, clean, no resonance -----------------------------------------------------
    {
        TakeSpec t; t.female = true; t.peakDb = -6; t.noiseDb = -80; t.humDb = -300; t.seed = 7;
        const auto r = run (makeTake (t));
        std::printf ("---- female take report ----\n%s%s\n----------------------------\n", r.detail.c_str(), r.message.c_str());
        check (r.ok && r.voice == 1, "female: voice detected as Female", r.voice);
        check (std::abs (val (r, "input") + 2.0f) <= 1.5f, "female: hot take turned down (dB)", val (r, "input"));
        check (val (r, "hpf") <= 0.85f * 220.0f + 2.5f && val (r, "hpf") >= 100.0f, "female: HPF follows the higher voice (Hz)", val (r, "hpf"));
        check (val (r, "gateon") < 0.5f, "female: gate left off (gaps already very quiet)", val (r, "gateon"));
        check (inRange (r) == 0, "female: every learned value inside its parameter range", 0);
    }

    // ---- Voice chosen by the user is kept; no gaps -> gate off -----------------------------------
    {
        TakeSpec t; t.gaps = false; t.seed = 3;
        const auto r = run (makeTake (t), 1, 0);
        check (r.ok && r.voice == 1 && ! r.voiceGuessed, "chosen voice (Female) kept, not guessed", r.voice);
        check (r.style == 0, "chosen style (Rock) kept", r.style);
        check (val (r, "gateon") < 0.5f, "continuous singing, no gaps: gate off", val (r, "gateon"));
    }

    // ---- No sibilants: de-esser stays out of the way ------------------------------------------------
    {
        TakeSpec t; t.sibilants = false; t.seed = 5;
        const auto r = run (makeTake (t));
        std::printf ("     %s", r.detail.substr (r.detail.find ("De-esser")).substr (0, r.detail.substr (r.detail.find ("De-esser")).find ('\n') + 1).c_str());
        check (r.ok && r.detail.find ("very little sibilance") != std::string::npos, "no sibilants: reported, threshold kept high", val (r, "dsthr"));
    }

    // ---- Failure cases ----------------------------------------------------------------------------
    {
        std::vector<float> shortTake ((size_t) (2 * fs), 0.1f);
        check (! run (shortTake).ok, "2 s of audio: refused with a message", 0);
        TakeSpec t; t.peakDb = -75; t.noiseDb = -300; t.humDb = -300;
        check (! run (makeTake (t)).ok, "far too quiet take: refused with a message", 0);
    }

    // ---- Capture ------------------------------------------------------------------------------------
    {
        learn::Capture c; c.prepare (fs);
        std::vector<float> blockVoiced (512, 0.1f), blockSilent (512, 0.0f), blockQuiet (512, 1e-4f);
        c.start();
        for (int i = 0; i < 200; ++i) c.push (blockSilent.data(), 512);
        check (c.samplesCaptured() == 0, "capture: digital silence (transport stopped) not recorded", c.samplesCaptured());
        for (int i = 0; i < 200; ++i) c.push (blockQuiet.data(), 512);
        check (c.samplesCaptured() == 200 * 512 && c.progress() == 0.0f, "capture: quiet gaps recorded but not counted as singing", c.progress());
        int blocks = 0;
        while (c.getState() == learn::Capture::Capturing && blocks < 10000) { c.push (blockVoiced.data(), 512); ++blocks; }
        check (c.getState() == learn::Capture::Ready && std::abs (blocks * 512 / fs - 15.0) < 0.05,
               "capture: ready after 15 s of singing (s)", blocks * 512 / fs);
        c.push (blockVoiced.data(), 512);
        check (c.samplesCaptured() == (200 + blocks) * 512, "capture: stops writing once ready", c.samplesCaptured());
    }

    std::printf (failures == 0 ? "\nALL LEARN CHECKS PASSED\n" : "\n%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
