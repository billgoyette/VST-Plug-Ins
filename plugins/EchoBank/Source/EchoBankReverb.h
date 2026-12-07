// EchoBankReverb.h — 15 reverb types built on one 8-line feedback delay network.
//
// Each type sets size, damping, diffusion, modulation and a few specials:
//   shimmer (pitch-shifted feedback), spring dispersion, ducking, particle
//   (granular amplitude break-up). Decay sets RT60; Tweak is per type.
#pragma once

#include "EchoBankCommon.h"

namespace ebk
{
enum ReverbType { RevOff = 0, Room, Searchlight, Particle, DoubleTank, Octo, Tile, DuckingVerb, PitchPlate,
                  Cave, Plate, ModPlate, Chamber, Spring, Hall, Glitz, kNumReverbs };

inline const char* reverbName (int t)
{
    static const char* n[kNumReverbs] = { "Off", "Room", "Searchlight", "Particle", "Double Tank", "Octo",
                                          "Tile", "Ducking", "Pitch Plate", "Cave", "Plate", "Mod Plate",
                                          "Chamber", "Spring", "Hall", "Glitz" };
    return n[std::clamp (t, 0, kNumReverbs - 1)];
}
inline const char* reverbTweakName (int t)
{
    switch (t)
    {
        case Searchlight: return "MOD AMOUNT";
        case Particle:    return "CONDITION";
        case DoubleTank: case ModPlate: case Glitz: return "MOD DEPTH";
        case Octo:        return "INTENSITY";
        case PitchPlate:  return "PITCH PAIR";
        case Spring:      return "SPRINGS";
        case RevOff:      return "-";
        default:          return "PREDELAY";
    }
}

constexpr int kPitchPairs = 8;
inline std::pair<int, int> pitchPair (int i)
{
    static const int p[kPitchPairs][2] = { { -12, 12 }, { -5, 7 }, { 7, 12 }, { -12, 7 }, { 5, 12 }, { 12, 19 }, { -24, -12 }, { 3, 7 } };
    const int k = std::clamp (i, 0, kPitchPairs - 1);
    return { p[k][0], p[k][1] };
}
inline const char* pitchPairName (int i)
{
    static const char* n[kPitchPairs] = { "-12/+12", "-5/+7", "+7/+12", "-12/+7", "+5/+12", "+12/+19", "-24/-12", "+3/+7" };
    return n[std::clamp (i, 0, kPitchPairs - 1)];
}

class Reverb
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const double scale = fs / 48000.0;
        for (int i = 0; i < 8; ++i) lines[(size_t) i].prepare ((int) (kBase[i] * 3.2 * scale) + 400);
        pre.prepare ((int) (0.5 * fs) + 16);
        static const int apLen[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) { diff[i].prepare ((int) (apLen[i] * scale)); }
        for (int s = 0; s < 3; ++s)
            for (int i = 0; i < 6; ++i) springAp[s][i].prepare ((int) ((7 + 3 * i + s * 2) * scale));
        shimA.prepare (fs, 0.08); shimB.prepare (fs, 0.08);
        reset();
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        pre.clear();
        for (auto& d : diff) d.clear();
        for (auto& s : springAp) for (auto& a : s) a.clear();
        for (auto& d : damp) d.reset();
        shimA.reset(); shimB.reset();
        env = 0; duck = 1; grain = 1; shimFb = 0;
        for (auto& p : modPh) p = 0;
    }

    // type, decay 0..1, tweak 0..1
    void set (int t, double decay, double tweak)
    {
        type = std::clamp (t, 0, kNumReverbs - 1);
        tw = std::clamp (tweak, 0.0, 1.0);
        double size = 1.0, dampHz = 7000, diffG = 0.62, mod = 0.0, rtMax = 8.0, preMs = tw * 200.0;
        shimMix = 0.0; springs = 0; ducking = false; particle = 0.0;
        switch (type)
        {
            case Room:        size = 0.45; dampHz = 6000; rtMax = 3.0; break;
            case Searchlight: size = 1.2;  dampHz = 7000; rtMax = 12.0; mod = 0.4 + 0.6 * tw; shimMix = 0.25 * tw; shift1 = 12; shift2 = 12; preMs = 20; break;
            case Particle:    size = 1.0;  dampHz = 8000; rtMax = 10.0; particle = 0.2 + 0.8 * tw; preMs = 10; break;
            case DoubleTank:  size = 1.4;  dampHz = 6500; rtMax = 14.0; mod = 0.3 + 1.2 * tw; preMs = 25; break;
            case Octo:        size = 1.1;  dampHz = 8000; rtMax = 12.0; shimMix = 0.15 + 0.5 * tw; shift1 = 12; shift2 = -12; preMs = 20; break;
            case Tile:        size = 0.35; dampHz = 11000; rtMax = 2.5; diffG = 0.55; break;
            case DuckingVerb: size = 1.0;  dampHz = 6500; rtMax = 8.0; ducking = true; break;
            case PitchPlate:
            {
                size = 0.9; dampHz = 9000; rtMax = 10.0; shimMix = 0.4;
                const auto pp = pitchPair ((int) (tw * kPitchPairs));
                shift1 = pp.first; shift2 = pp.second; preMs = 15; break;
            }
            case Cave:        size = 2.6;  dampHz = 3500; rtMax = 16.0; preMs = 40 + tw * 300.0; break;
            case Plate:       size = 0.8;  dampHz = 9500; rtMax = 8.0; diffG = 0.72; break;
            case ModPlate:    size = 0.85; dampHz = 8500; rtMax = 9.0; diffG = 0.72; mod = 0.3 + 1.5 * tw; preMs = 10; break;
            case Chamber:     size = 0.7;  dampHz = 7500; rtMax = 5.0; break;
            case Spring:      size = 0.5;  dampHz = 5000; rtMax = 5.0; springs = 1 + (int) (tw * 2.999); preMs = 0; break;
            case Hall:        size = 1.6;  dampHz = 6000; rtMax = 10.0; break;
            case Glitz:       size = 1.3;  dampHz = 12000; rtMax = 12.0; mod = 0.4 + 1.2 * tw; shimMix = 0.12; shift1 = 12; shift2 = 24; preMs = 15; break;
            default: break;
        }
        const double rt = 0.25 + (rtMax - 0.25) * std::pow (std::clamp (decay, 0.0, 1.0), 1.6);
        preSamples = std::max (1.0, preMs * fs / 1000.0);
        modDepth = mod * 0.0012 * fs;
        for (int a = 0; a < 4; ++a) diff[a].g = diffG;
        const double scale = fs / 48000.0;
        for (int i = 0; i < 8; ++i)
        {
            len[i] = kBase[i] * size * scale;
            // with shimmer, part of each pass goes through the pitch shifter instead,
            // so the two paths together never exceed the decay's loop gain
            gain[i] = std::pow (10.0, -3.0 * len[i] / (fs * rt)) * (1.0 - kShimShare * shimMix);
            damp[i].set (fs, dampHz);
        }
        r1 = std::pow (2.0, shift1 / 12.0);
        r2 = std::pow (2.0, shift2 / 12.0);
    }

    bool active() const { return type != RevOff; }

    // stereo in -> stereo wet out (no dry)
    inline void process (double inL, double inR, double& outL, double& outR) noexcept
    {
        if (type == RevOff) { outL = outR = 0.0; return; }
        double x = 0.5 * (inL + inR);

        if (ducking)
        {
            const double a = std::abs (x);
            env = a > env ? a : env * 0.9997;
            const double target = 1.0 - 0.9 * std::clamp ((env - 0.01) * 12.0, 0.0, 1.0);
            duck += (target - duck) * (target < duck ? 0.01 : 0.0004);
        }

        if (springs > 0)
        {
            double s = 0;
            for (int k = 0; k < springs; ++k)
            {
                double v = x;
                for (auto& ap : springAp[k]) { ap.g = 0.72; v = ap.process (v); }
                s += v;
            }
            x = s / springs;
        }

        pre.write ((float) (x + shimFb));
        double v = pre.read (preSamples);
        for (auto& d : diff) v = d.process (v);

        // read lines (with slow modulation on four of them)
        double o[8];
        for (int i = 0; i < 8; ++i)
        {
            double d = len[i];
            if (modDepth > 0.0 && (i & 1) == 0)
            {
                modPh[i] += (0.3 + 0.17 * i) / fs; if (modPh[i] >= 1.0) modPh[i] -= 1.0;
                d += std::sin (2 * kPi * modPh[i]) * modDepth;
            }
            o[i] = damp[i].lp (lines[(size_t) i].read (d)) * gain[i];
        }
        // Hadamard 8x8 mix (fast Walsh-Hadamard), normalised
        double h[8];
        for (int i = 0; i < 8; ++i) h[i] = o[i];
        for (int step = 1; step < 8; step <<= 1)
            for (int i = 0; i < 8; i += step << 1)
                for (int j = i; j < i + step; ++j) { const double a = h[j], b = h[j + step]; h[j] = a + b; h[j + step] = a - b; }
        const double norm = 1.0 / std::sqrt (8.0);
        for (int i = 0; i < 8; ++i)
            lines[(size_t) i].write ((float) (h[i] * norm + (i < 4 ? v : (i & 1 ? v : -v)) * 0.5));

        double l = (o[0] + o[2] + o[4] + o[6]) * 0.5, r = (o[1] + o[3] + o[5] + o[7]) * 0.5;

        if (shimMix > 0.0)
        {
            // mean of the lines (gain <= one line's), shifted, scaled by the same decay
            double m = 0.0;
            for (int i = 0; i < 8; ++i) m += o[i];
            m *= 1.0 / std::sqrt (8.0);                      // energy-preserving sum of the lines
            shimFb = (shimA.process (m, r1) + shimB.process (m, r2)) * 0.5 * shimMix * kShimGain;
        }
        else shimFb = 0.0;

        if (particle > 0.0)
        {
            // break the tail into grains of random level
            if (--grainCount <= 0)
            {
                grainCount = (int) ((0.015 + 0.06 * rng.next()) * fs);
                grainTarget = rng.next() < 0.25 + 0.5 * (1.0 - particle) ? 1.0 : rng.next() * (1.0 - particle);
            }
            grain += (grainTarget - grain) * 0.003;
            l *= grain; r *= grain * (0.8 + 0.4 * rng.next());
        }

        outL = l * duck; outR = r * duck;
    }

private:
    static constexpr double kShimShare = 0.4, kShimGain = 0.85; // tuned: decays at every setting (1.2 runs away)
    static constexpr double kBase[8] = { 1201, 1453, 1693, 1931, 2203, 2441, 2711, 2963 };
    double fs = 48000.0;
    int type = RevOff;
    double tw = 0.0;
    std::array<Line, 8> lines;
    Line pre;
    Allpass diff[4];
    Allpass springAp[3][6];
    OnePole damp[8];
    PitchShifter shimA, shimB;
    double len[8] {}, gain[8] {}, modPh[8] {};
    double preSamples = 1, modDepth = 0, shimMix = 0, r1 = 2, r2 = 0.5, shimFb = 0;
    int shift1 = 12, shift2 = -12, springs = 0;
    bool ducking = false;
    double particle = 0.0, grain = 1.0, grainTarget = 1.0;
    int grainCount = 0;
    double env = 0, duck = 1;
    Rng rng;
};

} // namespace ebk
