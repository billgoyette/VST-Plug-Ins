// EchoBankDSP.h — 30 delay models (15 "MkII" + 15 "Legacy") with Tweak/Tweez
// assignments that follow the DL4 MkII owner's manual, plus the 15-type reverb
// and pre / parallel / post routing. Original approximations, not copies.
#pragma once

#include "EchoBankReverb.h"
#include <cstdio>
#include <string>

namespace ebk
{
enum Model
{
    // MkII bank
    VintageDigital = 0, CrissCross, Euclidean, DualDelay, PitchEcho, ADT, Ducked, Harmony, ReverbEcho,
    TransistorTape, SpaceTape, MultiPass, ModdedAnalog, BigAnalog, Glitch,
    // Legacy bank
    Digital, DigitalMod, DrumEcho, Stereo, PingPong, Reverse, Dynamic, AutoVol, TubeEcho, TapeEcho,
    MultiHead, Sweep, Analog, AnalogMod, LoRes, kNumModels
};

struct ModelInfo { const char* name; const char* tweak; const char* tweez; const char* about; };
inline const ModelInfo& modelInfo (int m)
{
    static const ModelInfo info[kNumModels] = {
        { "Vintage Digital", "BITS / RATE", "MOD DEPTH", "Early rack digital: lower Tweak for fewer bits and a lower sample rate." },
        { "Criss-Cross",     "B TIME",      "CROSSFEED", "Two delays (Time = A, Tweak = B) that feed each other's repeats." },
        { "Euclidean",       "FILL",        "ROTATE",    "8-step Euclidean rhythm; Time sets the step. Fill = hits, Rotate shifts them." },
        { "Dual Delay",      "RIGHT TIME",  "RIGHT REPEATS", "Independent left (Time/Repeats) and right (Tweak/Tweez) delays." },
        { "Pitch Echo",      "INTERVAL",    "CENTS",     "Each repeat is pitch shifted again: climbing or falling echoes." },
        { "ADT",             "SATURATION",  "MOD DEPTH", "Automatic double tracking: a second tape deck 0-200 ms behind. Repeats = wow & flutter." },
        { "Ducked",          "THRESHOLD",   "SPEED",     "Studio ducking delay: repeats drop while you play, return when you stop." },
        { "Harmony",         "KEY",         "MODE",      "Repeats harmonised in key: Tweak picks the key, Tweez the interval." },
        { "Reverb Echo",     "REVERB",      "MOD DEPTH", "Delay feeding a lush reverb inside the loop; ambient wash." },
        { "Transistor Tape", "HEADROOM",    "TREBLE",    "Solid-state tape echo with rich tape saturation." },
        { "Space Tape",      "HEADS",       "WOW / TONE", "Three-head tape echo: pick head combos; Tweez adds wobble and darkens." },
        { "Multi Pass",      "PATTERN",     "DELAY/ECHO", "Eight multi-tap patterns; Echo mode is darker and saturated." },
        { "Modded Analog",   "MOD RATE",    "MOD DEPTH", "Modded bucket-brigade delay, up to 1.8 s." },
        { "Big Analog",      "MOD DEPTH",   "CHORUS/VIB", "Big-box analog delay with chorus or vibrato, up to 500 ms." },
        { "Glitch",          "OCTAVES",     "CHAOS",     "Sliced repeats that stutter, reverse, shuffle and jump octaves." },
        { "Digital",         "BASS",        "TREBLE",    "Clean digital delay with bass and treble." },
        { "Digital Mod",     "MOD RATE",    "MOD DEPTH", "Digital delay with chorus-like modulation." },
        { "Drum Echo",       "WOW/FLUTTER", "DRIVE",     "Magnetic drum echo: warm, wobbly, driven." },
        { "Stereo",          "RIGHT TIME %", "RIGHT REPEATS", "Two delays; the right time is a percentage of the left." },
        { "Ping Pong",       "TIME OFFSET", "SPREAD",    "Repeats bounce left and right." },
        { "Reverse",         "MOD RATE",    "MOD DEPTH", "Backwards repeats." },
        { "Dynamic",         "THRESHOLD",   "DUCKING",   "Repeats duck under your playing." },
        { "Auto-Vol",        "MOD DEPTH",   "SWELL TIME", "Volume swells into a modulated echo." },
        { "Tube Echo",       "WOW/FLUTTER", "DRIVE",     "Tube tape echo: warm saturation and wobble." },
        { "Tape Echo",       "BASS",        "TREBLE",    "Solid-state tape echo with bass and treble." },
        { "Multi-Head",      "HEADS 1/2",   "HEADS 3/4", "Four-head tape echo; each knob brings in a pair of heads." },
        { "Sweep",           "SWEEP RATE",  "SWEEP DEPTH", "Repeats through a sweeping band-pass filter." },
        { "Analog",          "BASS",        "TREBLE",    "Bucket-brigade analog delay." },
        { "Analog Mod",      "MOD RATE",    "MOD DEPTH", "Analog delay with chorus modulation." },
        { "Lo Res",          "TONE",        "RESOLUTION", "Low bit-depth digital delay." },
    };
    return info[std::clamp (m, 0, kNumModels - 1)];
}

constexpr int kNumSubdivs = 9;
inline const char* subdivName (int i)
{
    static const char* n[kNumSubdivs] = { "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4.", "1/2T", "1/2", "1/2." };
    return n[std::clamp (i, 0, kNumSubdivs - 1)];
}
inline double subdivBeats (int i)
{
    static const double b[kNumSubdivs] = { 1 / 3.0, 0.5, 0.75, 2 / 3.0, 1.0, 1.5, 4 / 3.0, 2.0, 3.0 };
    return b[std::clamp (i, 0, kNumSubdivs - 1)];
}

// Second delay time (Criss-Cross B, Dual Delay right, Stereo right) when synced
constexpr int kNumSecondDivs = 11;
inline const char* secondDivName (int i)
{
    static const char* n[kNumSecondDivs] = { "1/16", "1/16.", "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4.", "1/2T", "1/2", "1/2." };
    return n[std::clamp (i, 0, kNumSecondDivs - 1)];
}
inline double secondDivBeats (int i)
{
    static const double b[kNumSecondDivs] = { 0.25, 0.375, 1 / 3.0, 0.5, 0.75, 2 / 3.0, 1.0, 1.5, 4 / 3.0, 2.0, 3.0 };
    return b[std::clamp (i, 0, kNumSecondDivs - 1)];
}
inline int secondDivIndex (double tweak) { return std::clamp ((int) (tweak * kNumSecondDivs), 0, kNumSecondDivs - 1); }
inline bool hasSecondTime (int m);

enum Routing { RevPre = 0, RevParallel = 1, RevPost = 2 };

struct Params
{
    int model = VintageDigital;
    float timeMs = 500.0f;     // 20..4000
    bool sync = false;
    int subdiv = 4;            // 1/4
    float repeats = 0.35f, tweak = 0.5f, tweez = 0.3f, mix = 0.35f;
    int reverb = RevOff;
    float revDecay = 0.4f, revTweak = 0.3f, revMix = 0.25f;
    int routing = RevPost;
};

// Euclidean rhythm (Bjorklund-style via bucket method)
inline std::array<bool, 8> euclid (int hits, int rotate)
{
    std::array<bool, 8> s {};
    hits = std::clamp (hits, 1, 8);
    int bucket = 0;
    for (int i = 0; i < 8; ++i)
    {
        bucket += hits;
        if (bucket >= 8) { bucket -= 8; s[(size_t) i] = true; }
    }
    std::array<bool, 8> r {};
    for (int i = 0; i < 8; ++i) r[(size_t) ((i + rotate) % 8)] = s[(size_t) i];
    return r;
}

struct Pat { float pos, level, pan; };
constexpr int kNumPasses = 8;
inline const std::vector<Pat>& passPattern (int i)
{
    static const std::vector<Pat> p[kNumPasses] = {
        { { 0.25f, 0.5f, -1 }, { 1.0f, 1.0f, 1 } },
        { { 0.75f, 0.8f, -1 }, { 1.0f, 1.0f, 1 } },
        { { 1 / 3.0f, 0.7f, -1 }, { 2 / 3.0f, 0.6f, 1 }, { 1.0f, 1.0f, 0 } },
        { { 0.25f, 0.5f, -1 }, { 0.5f, 0.7f, 1 }, { 1.0f, 1.0f, 0 } },
        { { 2 / 3.0f, 0.75f, -1 }, { 1.0f, 1.0f, 1 } },
        { { 0.25f, 0.8f, -1 }, { 0.5f, 0.65f, 1 }, { 0.75f, 0.5f, -1 }, { 1.0f, 0.9f, 1 } },
        { { 0.4f, 0.7f, -1 }, { 0.7f, 0.65f, 1 }, { 0.88f, 0.6f, -1 }, { 1.0f, 1.0f, 1 } },
        { { 0.12f, 0.9f, -1 }, { 0.3f, 0.75f, 1 }, { 0.6f, 0.65f, -1 }, { 1.0f, 1.0f, 1 } },
    };
    return p[std::clamp (i, 0, kNumPasses - 1)];
}

inline const char* keyName (int k)
{
    static const char* n[12] = { "A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#" };
    return n[std::clamp (k, 0, 11)];
}
constexpr int kNumHarmModes = 8;
inline const char* harmModeName (int i)
{
    static const char* n[kNumHarmModes] = { "3rd up", "4th up", "5th up", "6th up", "Octave up", "3rd down", "5th down", "Octave down" };
    return n[std::clamp (i, 0, kNumHarmModes - 1)];
}

//==============================================================================
class EchoBank
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : main) l.prepare ((int) (fs * 8.6));
        for (auto& l : aux) l.prepare ((int) (fs * 4.6));
        for (auto& p : shifter) p.prepare (fs);
        reverb.prepare (fs);
        loopVerb.prepare (fs);
        detector.prepare (fs);
        glide = 1.0 - std::exp (-1.0 / (0.07 * fs));
        envAtk = 1.0 - std::exp (-1.0 / (0.002 * fs));
        envRel = std::exp (-1.0 / (0.05 * fs));
        reset();
    }

    void reset()
    {
        for (auto& l : main) l.clear();
        for (auto& l : aux) l.clear();
        for (auto& p : shifter) p.reset();
        reverb.reset(); loopVerb.reset();
        for (int c = 0; c < 2; ++c) { lp[c].reset(); hp[c].reset(); bass[c].reset(); treb[c].reset(); svf[c].reset(); hold[c] = 0; holdN[c] = 0; }
        modPh = wowPh = flutPh = sweepPh = revPh = 0; env = 0; slowEnv = 0; duck = 1; swell = 1;
        glitchLeft = 0; glitchRate = 0; glitchOff = 0; glitchPos = 0;
        harmRatio = 1.0; primed = false; lastModel = -1;
    }

    void setParams (const Params& p) { params = p; }
    void setBpm (double b) { bpm = (b > 1 && b < 1000) ? b : 120.0; }

    std::atomic<float> currentMs { 0.0f };

    // Second delay time (ms) for Criss-Cross / Dual Delay / Stereo.
    // With Sync on, Tweak selects a note value; otherwise ms (or % of Time for Stereo).
    double secondMs (const Params& p) const
    {
        const double tw = std::clamp ((double) p.tweak, 0.0, 1.0);
        double ms;
        if (p.sync) ms = secondDivBeats (secondDivIndex (tw)) * 60000.0 / bpm;
        else if (p.model == Stereo) ms = effectiveMs (p) * (0.05 + 1.95 * tw);
        else ms = 20.0 + tw * 1980.0;
        return std::clamp (ms, 20.0, 4400.0);
    }

    // Time actually used (ms) for the current model.
    double effectiveMs (const Params& p) const
    {
        double ms = p.sync ? subdivBeats (p.subdiv) * 60000.0 / bpm : (double) p.timeMs;
        switch (p.model)
        {
            case ADT:          return std::clamp (ms * 0.05, 0.0, 200.0);      // Time knob spans 0-200 ms
            case ModdedAnalog: return std::clamp (ms, 20.0, 1800.0);
            case BigAnalog:    return std::clamp (ms, 20.0, 500.0);
            case Euclidean:    return std::clamp (ms * 0.25, 20.0, 500.0);     // step = 1/4 of Time (a 16th at 1/4)
            case Analog: case AnalogMod: return std::clamp (ms, 20.0, 2000.0);
            default:           return std::clamp (ms, 20.0, 4000.0);
        }
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const Params& p = params;
        const int m = std::clamp (p.model, 0, kNumModels - 1);
        if (m != lastModel)
        {
            for (auto& l : main) l.clear();
            for (auto& l : aux) l.clear();
            for (auto& s : shifter) s.reset();
            loopVerb.reset();
            lastModel = m;
        }

        const double tMs = effectiveMs (p);
        const double tgt = std::max (2.0, tMs * fs / 1000.0);
        if (! primed) { tSamp = tgt; primed = true; }

        const double tw = std::clamp ((double) p.tweak, 0.0, 1.0), tz = std::clamp ((double) p.tweez, 0.0, 1.0);
        const double rep = std::clamp ((double) p.repeats, 0.0, 1.0);
        double fb = std::min (1.02, rep * 1.02);               // top of the knob runs away (bounded)
        const double mix = std::clamp ((double) p.mix, 0.0, 1.0);
        const double dry = mix <= 0.5 ? 1.0 : 2.0 * (1.0 - mix), wet = mix >= 0.5 ? 1.0 : 2.0 * mix;

        // ---- colour of each model's repeats ----
        double lpHz = 18000, hpHz = 30, bassDb = 0, trebDb = 0, drive = 1.0, bits = 0, holdFactor = 1;
        double modHz = 0.5, modMs = 0, wowMs = 0, wowHz = 0.6, flutMs = 0;
        switch (m)
        {
            case VintageDigital: lpHz = 6000 + 14000 * tw; bits = 6 + 18 * tw; holdFactor = fs / (8000 + 40000 * tw); modMs = tz * 3; modHz = 0.6; break;
            case CrissCross: case DualDelay: case Digital: case Stereo: case PingPong: case MultiPass: case Euclidean: break;
            case PitchEcho:   lpHz = 9000; break;
            case ADT:         lpHz = 12000; drive = 1 + tw * 5; modMs = tz * 2.0; modHz = 1.2; wowMs = rep * 1.5; flutMs = rep * 0.15; fb = 0.0; break;
            case Ducked:      lpHz = 12000; break;
            case Harmony:     lpHz = 10000; break;
            case ReverbEcho:  lpHz = 8000; modMs = tz * 3.0; modHz = 0.4; break;
            case TransistorTape: lpHz = 7000; hpHz = 70; drive = dbToGain (-15.2 + 24.0 * tw) * 2.0; trebDb = -15.2 + 24.0 * tz; wowMs = 0.25; flutMs = 0.04; break;
            case SpaceTape:   lpHz = 7500 - 4500 * tz; hpHz = 60; drive = 1.6; wowMs = 0.15 + 1.6 * tz; flutMs = 0.03 + 0.15 * tz; break;
            case ModdedAnalog: lpHz = 3200; hpHz = 60; drive = 1.3; modHz = 0.1 + 6.0 * tw * tw; modMs = tz * 4.0; break;
            case BigAnalog:   lpHz = 3800; hpHz = 50; drive = 1.4; modHz = tz >= 0.5 ? 4.5 : 0.7; modMs = tw * (tz >= 0.5 ? 1.5 : 4.0); break;
            case Glitch:      lpHz = 14000; break;
            case DigitalMod:  modHz = 0.1 + 6.0 * tw * tw; modMs = tz * 4.0; break;
            case DrumEcho:    lpHz = 5500; hpHz = 90; drive = 1.2 + 4 * tz; wowMs = 0.1 + 1.5 * tw; flutMs = 0.02 + 0.1 * tw; wowHz = 1.1; break;
            case Reverse:     modHz = 0.1 + 6.0 * tw * tw; modMs = tz * 3.0; break;
            case Dynamic:     break;
            case AutoVol:     modMs = tw * 3.0; modHz = 0.6; break;
            case TubeEcho:    lpHz = 6000; hpHz = 70; drive = 1.3 + 4 * tz; wowMs = 0.1 + 1.6 * tw; flutMs = 0.02 + 0.12 * tw; break;
            case TapeEcho:    lpHz = 8000; hpHz = 60; drive = 1.5; bassDb = -12 + 24 * tw; trebDb = -12 + 24 * tz; wowMs = 0.2; flutMs = 0.03; break;
            case MultiHead:   lpHz = 6500; hpHz = 70; drive = 1.6; wowMs = 0.3; flutMs = 0.05; break;
            case Sweep:       break;
            case Analog:      lpHz = 3500; hpHz = 50; drive = 1.4; bassDb = -12 + 24 * tw; trebDb = -12 + 24 * tz; break;
            case AnalogMod:   lpHz = 3800; hpHz = 50; drive = 1.4; modHz = 0.1 + 6.0 * tw * tw; modMs = tz * 4.0; break;
            case LoRes:       lpHz = 1500 + 15000 * tw; bits = 4 + 12 * tz; break;
            default: break;
        }
        if (m == Digital) { bassDb = -12 + 24 * tw; trebDb = -12 + 24 * tz; }
        for (int c = 0; c < 2; ++c)
        {
            lp[c].set (fs, lpHz); hp[c].set (fs, hpHz);
            bass[c].lowShelf (fs, 200.0, bassDb); treb[c].highShelf (fs, 3000.0, trebDb);
        }
        bitsQ = bits > 0 ? std::pow (2.0, bits - 1.0) : 0.0;
        holdLen = std::max (1, (int) std::round (holdFactor));
        driveNow = drive;

        // model specifics
        const double tB = std::max (2.0, (hasSecondTime (m) ? secondMs (p) : tMs) * fs / 1000.0);
        const double fbR = (m == DualDelay || m == Stereo) ? std::min (1.02, tz * 1.02) : fb;
        const double cross = m == CrissCross ? tz : 0.0;
        const double pingOff = m == PingPong ? (tw - 0.5) * 0.5 : 0.0;     // +-25 % time offset on the right
        const double spread = m == PingPong ? tz : 1.0;
        const double pitchRatio = std::pow (2.0, ((int) std::round (-13 + 26 * tw) + (-50 + 100 * tz) / 100.0) / 12.0);
        const double duckThr = m == Ducked ? 0.002 + 0.3 * tw * tw : 0.002 + 0.3 * tw * tw;
        const double duckAmt = m == Dynamic ? tz : 0.95;
        const double duckRel = m == Ducked ? std::exp (-1.0 / ((0.04 + 1.0 * (1.0 - tz)) * fs)) : std::exp (-1.0 / (0.35 * fs));
        const double swellSec = 0.05 + 2.0 * tz * tz;
        const double sweepHz = 0.1 + 4.0 * tw * tw, sweepDepth = tz;
        if (m == ReverbEcho) loopVerb.set (Hall, 0.3 + 0.6 * tw, 0.2);
        const double loopVerbMix = 0.15 + 0.55 * tw;

        // heads / taps
        std::array<float, 8> tapPos {}, tapLvl {}, tapPan {};
        int nTaps = 0;
        double fbTap = 1.0;
        if (m == Euclidean)
        {
            const auto e = euclid (1 + (int) (tw * 7.999), (int) (tz * 7.999));
            for (int i = 0; i < 8; ++i)
                if (e[(size_t) i]) { tapPos[(size_t) nTaps] = (float) (i + 1); tapLvl[(size_t) nTaps] = 0.9f; tapPan[(size_t) nTaps] = (nTaps % 2) ? 0.7f : -0.7f; ++nTaps; }
            fbTap = 8.0;
        }
        else if (m == MultiPass)
        {
            for (const auto& t : passPattern ((int) (tw * kNumPasses)))
            { tapPos[(size_t) nTaps] = t.pos; tapLvl[(size_t) nTaps] = t.level; tapPan[(size_t) nTaps] = t.pan; ++nTaps; }
            if (tz >= 0.5) { for (int c = 0; c < 2; ++c) lp[c].set (fs, 4500.0); driveNow = 1.8; }
        }
        else if (m == SpaceTape)
        {
            static const int combos[6][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 1 }, { 0, 1, 1 }, { 1, 1, 1 } };
            const int c = std::clamp ((int) (tw * 6), 0, 5);
            for (int h = 0; h < 3; ++h)
                if (combos[c][h]) { tapPos[(size_t) nTaps] = (float) (h + 1) / 3.0f; tapLvl[(size_t) nTaps] = 0.85f; tapPan[(size_t) nTaps] = (float) (h - 1) * 0.5f; ++nTaps; fbTap = (h + 1) / 3.0; }
        }
        else if (m == MultiHead)
        {
            // Tweak brings in heads 1/2, Tweez heads 3/4 (low = first head, middle = second, high = both)
            auto add = [&] (int head) { tapPos[(size_t) nTaps] = (float) head / 4.0f; tapLvl[(size_t) nTaps] = 0.8f; tapPan[(size_t) nTaps] = (head % 2) ? -0.5f : 0.5f; ++nTaps; fbTap = std::max (fbTap, head / 4.0); };
            fbTap = 0.0;
            if (tw > 0.05) { if (tw < 0.4) add (1); else if (tw < 0.7) add (2); else { add (1); add (2); } }
            if (tz > 0.05) { if (tz < 0.4) add (3); else if (tz < 0.7) add (4); else { add (3); add (4); } }
            if (nTaps == 0) add (4);
        }

        const double modAmp = modMs * fs / 1000.0, wowAmp = wowMs * fs / 1000.0, flutAmp = flutMs * fs / 1000.0;
        const double modInc = modHz / fs, wowInc = wowHz / fs, flutInc = 6.5 / fs;

        // harmony: key + mode -> diatonic shift from the detected note
        const int key = std::clamp ((int) (tw * 12), 0, 11);
        const int mode = std::clamp ((int) (tz * kNumHarmModes), 0, kNumHarmModes - 1);

        // reverb setup
        const int rType = std::clamp (p.reverb, 0, kNumReverbs - 1);
        reverb.set (rType, p.revDecay, p.revTweak);
        const double rMix = std::clamp ((double) p.revMix, 0.0, 1.0);
        const double rDry = rMix <= 0.5 ? 1.0 : 2.0 * (1.0 - rMix), rWet = rMix >= 0.5 ? 1.0 : 2.0 * rMix;

        for (int i = 0; i < n; ++i)
        {
            tSamp += (tgt - tSamp) * glide;
            double l = inL[i], r = inR[i];

            // reverb before the delay
            if (reverb.active() && p.routing == RevPre)
            {
                double vl, vr; reverb.process (l, r, vl, vr);
                l = l * rDry + vl * rWet; r = r * rDry + vr * rWet;
            }

            double wl = 0, wr = 0;
            delaySample (m, l, r, wl, wr, fb, fbR, tB, cross, pingOff, spread, pitchRatio, duckThr, duckAmt, duckRel,
                         swellSec, sweepHz, sweepDepth, loopVerbMix, tapPos, tapLvl, tapPan, nTaps, fbTap,
                         modAmp, modInc, wowAmp, wowInc, flutAmp, flutInc, key, mode, tz, tw);

            double oL = l * dry * dryGain + wl * wet, oR = r * dry * dryGain + wr * wet;

            if (reverb.active())
            {
                if (p.routing == RevPost)
                {
                    double vl, vr; reverb.process (oL, oR, vl, vr);
                    oL = oL * rDry + vl * rWet; oR = oR * rDry + vr * rWet;
                }
                else if (p.routing == RevParallel)
                {
                    double vl, vr; reverb.process (inL[i], inR[i], vl, vr);
                    oL += vl * rWet; oR += vr * rWet;
                }
            }
            outL[i] = (float) std::clamp (oL, -1.0, 1.0);
            outR[i] = (float) std::clamp (oR, -1.0, 1.0);
        }
        currentMs.store ((float) (tSamp * 1000.0 / fs));
    }

private:
    // colour applied to every repeat of the "classic" structures
    inline double colour (double x, int c) noexcept
    {
        x = treb[c].process (bass[c].process (lp[c].lp (hp[c].hp (x))));
        x = sat (x, driveNow);
        if (bitsQ > 0.0)
        {
            if (++holdN[c] >= holdLen) { holdN[c] = 0; hold[c] = std::round (x * bitsQ) / bitsQ; }
            x = hold[c];
        }
        return x;
    }

    void delaySample (int m, double l, double r, double& wl, double& wr, double fb, double fbR, double tB,
                      double cross, double pingOff, double spread, double pitchRatio, double duckThr, double duckAmt,
                      double duckRel, double swellSec, double sweepHz, double sweepDepth, double loopVerbMix,
                      const std::array<float, 8>& tapPos, const std::array<float, 8>& tapLvl, const std::array<float, 8>& tapPan,
                      int nTaps, double fbTap, double modAmp, double modInc, double wowAmp, double wowInc,
                      double flutAmp, double flutInc, int key, int mode, double tz, double tw) noexcept
    {
        const double mono = 0.5 * (l + r);

        // envelope for dynamics models
        const double a = std::abs (mono);
        env = a > env ? env + (a - env) * envAtk : env * envRel;
        slowEnv += (env - slowEnv) * (1.0 / (0.15 * fs));

        // modulation
        modPh += modInc; if (modPh >= 1) modPh -= 1;
        wowPh += wowInc; if (wowPh >= 1) wowPh -= 1;
        flutPh += flutInc; if (flutPh >= 1) flutPh -= 1;
        const double sMod = std::sin (2 * kPi * modPh);
        const double modL = sMod * modAmp, modR = std::sin (2 * kPi * (modPh + 0.25)) * modAmp;
        const double tape = std::sin (2 * kPi * wowPh) * wowAmp + std::sin (2 * kPi * flutPh) * flutAmp;

        dryGain = 1.0;
        double inGain = 1.0;
        if (m == AutoVol)
        {
            if (env > 0.003 && env > slowEnv * 2.5 && swell > 0.6) swell = 0.0;
            swell = std::min (1.0, swell + 1.0 / (swellSec * fs));
            const double g = 0.5 - 0.5 * std::cos (kPi * swell);
            inGain = g; dryGain = g;
        }
        const double xl = l * inGain, xr = r * inGain;
        const double d = std::max (2.0, tSamp);

        switch (m)
        {
            case CrissCross: case DualDelay: case Stereo: case PingPong:
            {
                const double dA = d + modL, dBv = (m == PingPong ? d * (1.0 + pingOff) : tB) + modR;
                const double a0 = colour (main[0].read (dA), 0);
                const double b0 = colour (aux[0].read (std::max (2.0, dBv)), 1);
                if (m == PingPong)
                {
                    main[0].write (softClip (mono + fb * b0));
                    aux[0].write (softClip (fb * a0));
                    const double s = 0.5 + 0.5 * spread;
                    wl = a0 * s + b0 * (1 - s); wr = b0 * s + a0 * (1 - s);
                }
                else
                {
                    main[0].write (softClip (xl + fb * a0 + cross * b0));
                    aux[0].write (softClip (xr + fbR * b0 + cross * a0));
                    wl = a0; wr = b0;
                }
                break;
            }

            case Euclidean: case MultiPass: case SpaceTape: case MultiHead:
            {
                for (int c = 0; c < 2; ++c)
                {
                    const double x = c == 0 ? xl : xr;
                    const double base = d + tape;
                    const double fbv = colour (main[(size_t) c].read (std::max (2.0, base * fbTap)), c);
                    double sum = 0;
                    for (int k = 0; k < nTaps; ++k)
                    {
                        const double v = std::abs (tapPos[(size_t) k] - fbTap) < 1e-4 ? fbv
                                         : colour (main[(size_t) c].read (std::max (2.0, base * tapPos[(size_t) k])), c);
                        const double pan = tapPan[(size_t) k];
                        sum += v * tapLvl[(size_t) k] * (c == 0 ? std::sqrt (0.5 * (1 - pan)) : std::sqrt (0.5 * (1 + pan))) * 1.414;
                    }
                    main[(size_t) c].write (softClip (x + fb * fbv * (m == SpaceTape || m == MultiHead ? 0.85 : 1.0)));
                    (c == 0 ? wl : wr) = sum;
                }
                break;
            }

            case ADT:
            {
                // second deck slightly behind, with wow/flutter and saturation; no regeneration
                for (int c = 0; c < 2; ++c)
                {
                    const double x = c == 0 ? xl : xr;
                    main[(size_t) c].write ((float) x);
                    const double dd = std::max (2.0, d + tape * (c == 0 ? 1.0 : -1.0) + (c == 0 ? modL : modR) + 0.0005 * fs);
                    (c == 0 ? wl : wr) = colour (main[(size_t) c].read (dd), c);
                }
                break;
            }

            case Reverse:
            {
                revPh += 1.0 / std::max (64.0, tSamp);
                if (revPh >= 1.0) revPh -= 1.0;
                for (int c = 0; c < 2; ++c)
                {
                    const double x = c == 0 ? xl : xr;
                    double out = 0;
                    for (int k = 0; k < 2; ++k)
                    {
                        double ph = revPh + 0.5 * k; ph -= std::floor (ph);
                        const double w = std::sin (kPi * ph);
                        out += main[(size_t) c].read (2.0 + 2.0 * tSamp * ph + (c == 0 ? modL : modR)) * w * w;
                    }
                    out = colour (out, c);
                    main[(size_t) c].write (softClip (x + fb * out));
                    (c == 0 ? wl : wr) = out;
                }
                break;
            }

            case Glitch:
            {
                // slice the repeats: each slice plays normally, reversed, an octave up, or a shuffled earlier slice
                const double slice = std::max (0.03 * fs, tSamp * 0.25);
                if (glitchLeft <= 0)
                {
                    glitchLeft = (int) slice; glitchPos = 0;
                    const double u = rng.next();
                    glitchOff = 0; glitchRate = 0;
                    if (u < tw * 0.6) { glitchRate = -1.0; glitchOff = slice; }               // octave up
                    else if (u < tw * 0.6 + tz * 0.3) { glitchRate = 2.0; }                     // reverse
                    if (rng.next() < tz * 0.6) glitchOff += std::floor (rng.next() * 3.0) * slice; // shuffle / drift
                }
                const double env01 = std::min (1.0, std::min ((double) glitchPos, (double) glitchLeft) / (0.003 * fs));
                const double dd = std::max (2.0, d + glitchOff + glitchRate * glitchPos);
                ++glitchPos; --glitchLeft;
                for (int c = 0; c < 2; ++c)
                {
                    const double x = c == 0 ? xl : xr;
                    const double v = colour (main[(size_t) c].read (dd), c) * env01;
                    main[(size_t) c].write (softClip (x + fb * (0.6 + 0.4 * tz) * v));
                    (c == 0 ? wl : wr) = v;
                }
                break;
            }

            default:
            {
                double rl = 0, rr = 0;
                for (int c = 0; c < 2; ++c)
                {
                    const double x = c == 0 ? xl : xr;
                    double v = main[(size_t) c].read (std::max (2.0, d + (c == 0 ? modL : modR) + tape));
                    if (m == PitchEcho) v = shifter[(size_t) c].process (v, pitchRatio);
                    v = colour (v, c);
                    (c == 0 ? rl : rr) = v;
                    (c == 0 ? wl : wr) = v;
                    if (m != ReverbEcho) main[(size_t) c].write (softClip (x + fb * v));
                }
                if (m == ReverbEcho)
                {
                    double vl, vr; loopVerb.process (rl, rr, vl, vr);
                    const double ml = rl * (1 - loopVerbMix) + vl * loopVerbMix, mr = rr * (1 - loopVerbMix) + vr * loopVerbMix;
                    main[0].write (softClip (xl + fb * ml));
                    main[1].write (softClip (xr + fb * mr));
                    wl = ml; wr = mr;
                }
                break;
            }
        }

        // ---- post-processing of the repeats ----
        if (m == Ducked || m == Dynamic)
        {
            const double over = std::clamp ((env - duckThr) / (duckThr * 3.0 + 0.01), 0.0, 1.0);
            const double target = 1.0 - duckAmt * over;
            duck += (target - duck) * (target < duck ? 0.004 : 1.0 - duckRel);
            wl *= duck; wr *= duck;
        }
        if (m == Sweep)
        {
            sweepPh += sweepHz / fs; if (sweepPh >= 1) sweepPh -= 1;
            const double hz = 900.0 * std::pow (2.0, std::sin (2 * kPi * sweepPh) * 2.2 * sweepDepth);
            for (int c = 0; c < 2; ++c) { svf[c].set (fs, hz, 2.5); svf[c].process (c == 0 ? wl : wr); (c == 0 ? wl : wr) = svf[c].bp * 1.6; }
        }
        if (m == BigAnalog && tz >= 0.5)
            dryGain = 0.0; // vibrato mode: only the modulated signal is heard
        if (m == Harmony)
        {
            detector.push (mono);
            const double hz = detector.currentHz();
            if (hz > 0)
            {
                const double note = 12.0 * std::log2 (hz / 440.0);                   // relative to A
                int semi = (int) std::lround (note) - key;
                semi = ((semi % 12) + 12) % 12;
                static const int scale[7] = { 0, 2, 4, 5, 7, 9, 11 };
                int deg = 0, bestDist = 99;
                for (int k = 0; k < 7; ++k) { const int dd = std::abs (scale[k] - semi); if (dd < bestDist) { bestDist = dd; deg = k; } }
                static const int steps[kNumHarmModes] = { 2, 3, 4, 5, 7, -2, -4, -7 };
                const int target = deg + steps[mode];
                const int oct = (int) std::floor (target / 7.0);
                const int shift = scale[((target % 7) + 7) % 7] + 12 * oct - scale[deg];
                const double ratio = std::pow (2.0, shift / 12.0);
                harmRatio += (ratio - harmRatio) * 0.002;
            }
            wl = shifter[0].process (wl, harmRatio);
            wr = shifter[1].process (wr, harmRatio);
        }
    }

    double fs = 48000.0, bpm = 120.0, glide = 0.0003, tSamp = 0, envAtk = 0.01, envRel = 0.9995;
    double modPh = 0, wowPh = 0, flutPh = 0, sweepPh = 0, revPh = 0, env = 0, slowEnv = 0, duck = 1, swell = 1;
    double dryGain = 1.0, driveNow = 1.0, bitsQ = 0.0, hold[2] {}, harmRatio = 1.0;
    int holdLen = 1, holdN[2] {};
    int glitchLeft = 0, glitchPos = 0; double glitchRate = 0, glitchOff = 0;
    bool primed = false;
    int lastModel = -1;
    Params params;
    std::array<Line, 2> main, aux;
    std::array<PitchShifter, 2> shifter;
    OnePole lp[2], hp[2];
    Biquad bass[2], treb[2];
    Svf svf[2];
    Reverb reverb, loopVerb;
    PitchDetector detector;
    Rng rng;
};

} // namespace ebk

namespace ebk
{
inline bool hasSecondTime (int m) { return m == CrissCross || m == DualDelay || m == Stereo; }

// Read-outs for the Tweak / Tweez knobs, per model (used by the editor).
// secondMs: the second delay's actual time when it is synced (0 = not synced).
inline std::string tweakText (int m, bool isTweak, double v, double secondMsSynced)
{
    char b[64];
    auto pct = [&] { std::snprintf (b, sizeof b, "%d%%", (int) std::lround (v * 100)); return std::string (b); };
    auto hz  = [&] { std::snprintf (b, sizeof b, "%.2f Hz", 0.1 + 6.0 * v * v); return std::string (b); };
    auto db12 = [&] { std::snprintf (b, sizeof b, "%+.1f dB", -12 + 24 * v); return std::string (b); };
    auto ms = [&] (double x) { std::snprintf (b, sizeof b, x >= 1000 ? "%.2f s" : "%.0f ms", x >= 1000 ? x / 1000 : x); return std::string (b); };
    if (isTweak && hasSecondTime (m) && secondMsSynced > 0.0)
        return std::string (secondDivName (secondDivIndex (v))) + "  (" + ms (secondMsSynced) + ")";
    if (isTweak)
        switch (m)
        {
            case VintageDigital: std::snprintf (b, sizeof b, "%d-bit %.0fk", (int) std::lround (6 + 18 * v), 8 + 40 * v); return b;
            case CrissCross: case DualDelay: return ms (20 + v * 1980);
            case Euclidean: std::snprintf (b, sizeof b, "%d of 8", 1 + (int) (v * 7.999)); return b;
            case PitchEcho: std::snprintf (b, sizeof b, "%+d semis", (int) std::lround (-13 + 26 * v)); return b;
            case Harmony: return std::string ("Key ") + keyName ((int) std::clamp (v * 12, 0.0, 11.0));
            case TransistorTape: std::snprintf (b, sizeof b, "%+.1f dB", -15.2 + 24 * v); return b;
            case SpaceTape: { static const char* h[6] = { "Head 1", "Head 2", "Head 3", "Heads 1+3", "Heads 2+3", "Heads 1+2+3" }; return h[std::clamp ((int) (v * 6), 0, 5)]; }
            case MultiPass: std::snprintf (b, sizeof b, "Pattern %d", 1 + std::clamp ((int) (v * kNumPasses), 0, kNumPasses - 1)); return b;
            case ModdedAnalog: case DigitalMod: case Reverse: case AnalogMod: return hz();
            case Digital: case TapeEcho: case Analog: return db12();
            case Stereo: std::snprintf (b, sizeof b, "R = %d%% L", (int) std::lround ((0.05 + 1.95 * v) * 100)); return b;
            case PingPong: std::snprintf (b, sizeof b, "%+d%%", (int) std::lround ((v - 0.5) * 50)); return b;
            case MultiHead: return v <= 0.05 ? "Off" : v < 0.4 ? "Head 1" : v < 0.7 ? "Head 2" : "Heads 1+2";
            case Sweep: std::snprintf (b, sizeof b, "%.2f Hz", 0.1 + 4.0 * v * v); return b;
            default: return pct();
        }
    switch (m)
    {
        case Euclidean: std::snprintf (b, sizeof b, "Rotate %d", (int) (v * 7.999)); return b;
        case PitchEcho: std::snprintf (b, sizeof b, "%+d cents", (int) std::lround (-50 + 100 * v)); return b;
        case Harmony: return harmModeName (std::clamp ((int) (v * kNumHarmModes), 0, kNumHarmModes - 1));
        case TransistorTape: std::snprintf (b, sizeof b, "%+.1f dB", -15.2 + 24 * v); return b;
        case MultiPass: return v >= 0.5 ? "Echo" : "Delay";
        case BigAnalog: return v >= 0.5 ? "Vibrato" : "Chorus";
        case Digital: case TapeEcho: case Analog: return db12();
        case AutoVol: std::snprintf (b, sizeof b, "%.2f s", 0.05 + 2.0 * v * v); return b;
        case MultiHead: return v <= 0.05 ? "Off" : v < 0.4 ? "Head 3" : v < 0.7 ? "Head 4" : "Heads 3+4";
        case LoRes: std::snprintf (b, sizeof b, "%d-bit", (int) std::lround (4 + 12 * v)); return b;
        default: return pct();
    }
}

inline std::string reverbTweakText (int t, double v)
{
    char b[48];
    switch (t)
    {
        case PitchPlate: return pitchPairName ((int) (v * kPitchPairs));
        case Spring: std::snprintf (b, sizeof b, "%d spring%s", 1 + (int) (v * 2.999), v < 0.333 ? "" : "s"); return b;
        case Cave: std::snprintf (b, sizeof b, "%.0f ms", 40 + v * 300); return b;
        case Room: case Tile: case DuckingVerb: case Plate: case Chamber: case Hall:
            std::snprintf (b, sizeof b, "%.0f ms", v * 200); return b;
        case RevOff: return "-";
        default: std::snprintf (b, sizeof b, "%d%%", (int) std::lround (v * 100)); return b;
    }
}
} // namespace ebk
