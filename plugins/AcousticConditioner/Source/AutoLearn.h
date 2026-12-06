// AutoLearn.h — offline analysis of a captured acoustic guitar take.
//
// Runs on the message thread after LearnCapture has ~12 s of playing.
// Framework-free so it can be tested on its own.
//
// What it does:
//   1. Level & dynamics   -> input trim (nominal -18 dBFS RMS), matching output,
//                            compressor amount from dynamic range + transient crest.
//   2. Long-term spectrum -> compared with a "mix-ready" target curve:
//                            low cut, then a least-squares fit of the EQ bands.
//   3. Narrow resonances  -> a persistent ringing peak 60-500 Hz sets the Notch;
//                            a persistent harsh peak 2-6 kHz takes the Mid band.
//   4. Band "jumps"       -> how often each low / upper-mid band leaps above its
//                            own typical share sets Boom and Quack freq + amount.

#pragma once

#include "AcousticDSP.h"
#include <complex>
#include <string>
#include <vector>
#include <cstdio>

namespace acdsp::learn
{
enum class Target { BandMix = 0, Sparse = 1 };

struct Result
{
    bool ok = false;
    std::string message;   // short status / error
    std::string detail;    // multi-line report

    float inputDb = 0, outputDb = 0, lowCutHz = 40, hiCutHz = 20000;
    float notchHz = 120, notchDepthDb = 0, notchQ = 4;
    float boomHz = 180, boomAmt = 0, quackHz = 1200, quackAmt = 0;
    float bassDb = 0, lowMidDb = 0, midDb = 0, midHz = 800, midQ = 1, presenceDb = 0, trebleDb = 0, airDb = 0;
    float comp = 0;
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

// Power spectra of Hann-windowed frames.
struct Stft
{
    int n = 0; double fs = 48000;
    std::vector<std::vector<float>> frames; // power per bin (n/2+1)
    std::vector<double> frameDb;            // frame RMS level

    Stft (const float* x, int len, double sampleRate, int fftSize, int hop)
        : n (fftSize), fs (sampleRate)
    {
        std::vector<double> win ((size_t) n);
        for (int i = 0; i < n; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / n);
        std::vector<cd> buf ((size_t) n);
        for (int start = 0; start + n <= len; start += hop)
        {
            double e = 0;
            for (int i = 0; i < n; ++i)
            {
                const double v = x[start + i];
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

    double binHz (double k) const { return k * fs / n; }
    int binOf (double hz) const { return std::clamp ((int) std::lround (hz * n / fs), 0, n / 2); }
};

inline double bandPower (const std::vector<double>& p, const Stft& s, double lo, double hi)
{
    const int a = s.binOf (lo), b = std::max (a, s.binOf (hi));
    double sum = 0; for (int k = a; k <= b; ++k) sum += p[(size_t) k];
    return sum / (b - a + 1);
}
inline double bandPower (const std::vector<float>& p, const Stft& s, double lo, double hi)
{
    const int a = s.binOf (lo), b = std::max (a, s.binOf (hi));
    double sum = 0; for (int k = a; k <= b; ++k) sum += p[(size_t) k];
    return sum / (b - a + 1);
}

inline double toDb (double p) { return 10.0 * std::log10 (p + 1e-30); }

// fractional-octave smoothed level at f
inline double smoothDb (const std::vector<double>& p, const Stft& s, double f, double octWidth)
{
    const double h = std::pow (2.0, octWidth / 2.0);
    return toDb (bandPower (p, s, f / h, f * h));
}

// sorts v in place (callers pass scratch vectors)
inline double percentile (std::vector<double>& v, double q)
{
    if (v.empty()) return 0.0;
    std::sort (v.begin(), v.end());
    const size_t i = (size_t) std::clamp ((double) (v.size() - 1) * q, 0.0, (double) (v.size() - 1));
    return v[i];
}

// "Mix-ready" acoustic target, dB relative (shape only). Log-interpolated.
inline double targetDb (Target t, double f)
{
    static const double band[][2] = { {40,-24},{60,-15},{80,-8},{100,-4},{150,-1},{200,0},{300,-0.5},{500,-2},
                                      {800,-3.5},{1200,-5},{2000,-6.5},{3000,-7.5},{5000,-9.5},{8000,-12.5},
                                      {12000,-16},{16000,-21},{20000,-28} };
    static const double sparse[][2] = { {40,-16},{60,-9},{80,-4},{100,-1.5},{150,0},{200,0},{300,-0.5},{500,-2},
                                        {800,-3.5},{1200,-5},{2000,-6.5},{3000,-7.5},{5000,-9.5},{8000,-12},
                                        {12000,-15.5},{16000,-20},{20000,-27} };
    const auto* tab = t == Target::BandMix ? band : sparse;
    const int n = 17;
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

inline double magDb (const Biquad& q, double f, double fs)
{
    const double w = 2.0 * kPi * f / fs;
    const cd z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
    const cd num = q.b0 + q.b1 * z1 + q.b2 * z2;
    const cd den = 1.0 + q.a1 * z1 + q.a2 * z2;
    return 20.0 * std::log10 (std::abs (num / den) + 1e-12);
}

struct Peak { double hz = 0, prominence = 0, persistence = 0, q = 4; };

// Most significant persistent resonant hump in [lo, hi]. Works on a lightly
// smoothed spectrum (so individual harmonic lines of the notes being played
// don't count) and compares it with the flanking regions either side, in dB
// (a power average would be dominated by the hump itself). A real resonance
// lifts everything that falls inside it, in most frames.
inline Peak findResonance (const Stft& s, const std::vector<double>& avg, const std::vector<size_t>& active,
                           double lo, double hi, double minProm, double smoothOct)
{
    constexpr double step = 1.0 / 48.0;               // octaves per grid point
    const int pad = 48;                               // one octave each side for the baseline
    std::vector<double> gf, sm;
    for (int i = -pad; ; ++i)
    {
        const double f = lo * std::pow (2.0, i * step);
        if (f > hi * 2.0 || f > 0.45 * s.fs) break;
        gf.push_back (f);
        sm.push_back (smoothDb (avg, s, f, smoothOct));
    }

    // flanking baseline: mean dB from 1/6 to 1/2 octave away on both sides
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
    for (size_t i = 2; i + 2 < gf.size(); ++i)
    {
        if (prom[i] < minProm) continue;
        bool isMax = true;
        for (int d = -3; d <= 3 && isMax; ++d)
            if (d != 0 && prom[(size_t) ((int) i + d)] > prom[i]) isMax = false;
        if (! isMax) continue;

        const double f = gf[i];
        const double h = std::pow (2.0, smoothOct / 2.0);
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
            const double bw = std::max (1.0, gf[r] - gf[l]);
            bestScore = score;
            best = { f, prom[i], pers, std::clamp (f / bw, 2.0, 8.0) };
        }
    }
    return best;
}

struct JumpBand { double hz = 0, jumpDb = 0, staticDb = 0, score = -1e9; };

// For each 1/3-octave band, how far does its share of the total energy jump
// above its own median (90th percentile, dB)?
inline JumpBand findJumpiest (const Stft& s, const std::vector<size_t>& active,
                              std::initializer_list<double> centres, const std::vector<double>& diffDbAt,
                              const std::vector<double>& diffHz)
{
    JumpBand best;
    auto staticAt = [&] (double f)
    {
        // excess vs target (positive = too much) interpolated from the fit grid
        double bestD = 0, bestDist = 1e9;
        for (size_t i = 0; i < diffHz.size(); ++i)
        {
            const double d = std::abs (std::log (diffHz[i] / f));
            if (d < bestDist) { bestDist = d; bestD = -diffDbAt[i]; }
        }
        return bestD;
    };

    for (double c : centres)
    {
        if (c > 0.45 * s.fs) continue;
        std::vector<double> share;
        for (size_t fi : active)
        {
            const auto& fr = s.frames[fi];
            const double total = bandPower (fr, s, 50.0, std::min (16000.0, 0.45 * s.fs));
            if (total <= 0) continue;
            share.push_back (bandPower (fr, s, c / 1.122, c * 1.122) / total);
        }
        if (share.size() < 8) continue;
        const double med = std::max (1e-12, percentile (share, 0.5));
        std::vector<double> rel;
        for (double v : share) rel.push_back (10.0 * std::log10 (v / med + 1e-12));
        const double jump = percentile (rel, 0.9);
        const double stat = staticAt (c);
        const double score = stat + 0.5 * jump;
        if (score > best.score) best = { c, jump, stat, score };
    }
    return best;
}

// Quack is about the attack: compare each band's share of energy in onset
// frames with its share while notes sustain, then find the band whose attack
// boost stands out most from the other bands' (attacks are bright anyway).
struct AttackBand { double hz = 0, attackDb = 0, standoutDb = 0; };

inline AttackBand findAttackBand (const Stft& s, std::initializer_list<double> centres)
{
    std::vector<size_t> onset, sustain;
    for (size_t i = 1; i < s.frames.size(); ++i)
    {
        if (s.frameDb[i] < -60.0) continue;
        if (s.frameDb[i] - s.frameDb[i - 1] > 3.0) onset.push_back (i);
        else if (std::abs (s.frameDb[i] - s.frameDb[i - 1]) < 1.5) sustain.push_back (i);
    }
    AttackBand best;
    if (onset.size() < 6 || sustain.size() < 6) return best;

    const double top = std::min (16000.0, 0.45 * s.fs);
    auto meanShare = [&] (const std::vector<size_t>& idx, double c)
    {
        double sum = 0;
        for (size_t fi : idx)
        {
            const auto& fr = s.frames[fi];
            const double total = bandPower (fr, s, 50.0, top);
            if (total > 0) sum += bandPower (fr, s, c / 1.122, c * 1.122) / total;
        }
        return sum / (double) idx.size();
    };

    // reference: attack boost across a wide set of bands
    std::vector<double> all;
    for (double c : { 400.0, 630.0, 1000.0, 1600.0, 2500.0, 4000.0, 6300.0 })
        if (c < top) all.push_back (toDb (meanShare (onset, c)) - toDb (meanShare (sustain, c)));
    const double ref = percentile (all, 0.5);

    for (double c : centres)
    {
        if (c > top) continue;
        const double a = toDb (meanShare (onset, c)) - toDb (meanShare (sustain, c));
        if (a - ref > best.standoutDb || best.hz <= 0.0) best = { c, a, a - ref };
    }
    return best;
}

inline float roundTo (double v, double step) { return (float) (std::round (v / step) * step); }

} // namespace detail

//==============================================================================
inline Result analyse (const float* x, int len, double fs, Target target)
{
    using namespace detail;
    Result r;
    char line[256];

    if (len < (int) (fs * 3.0))
    {
        r.message = "Not enough audio heard - play the part and try again.";
        return r;
    }

    // ---- 1. Level & dynamics ------------------------------------------------
    const int win = (int) (fs * 0.05);
    std::vector<double> rmsDb, crestDb;
    for (int start = 0; start + win <= len; start += win)
    {
        double e = 0, pk = 0;
        for (int i = 0; i < win; ++i) { const double v = x[start + i]; e += v * v; pk = std::max (pk, std::abs (v)); }
        const double rms = std::sqrt (e / win);
        if (rms < 1.8e-3) continue; // below ~ -55 dBFS
        rmsDb.push_back (gainToDb (rms));
        crestDb.push_back (gainToDb (pk / rms));
    }
    if (rmsDb.size() < 40)
    {
        r.message = "Signal too quiet to analyse - raise the track level and retry.";
        return r;
    }
    const double medRms = percentile (rmsDb, 0.5);
    const double range  = percentile (rmsDb, 0.95) - percentile (rmsDb, 0.10);
    const double crest  = percentile (crestDb, 0.5);

    r.inputDb  = roundTo (std::clamp (-18.0 - medRms, -18.0, 18.0), 0.5);
    r.outputDb = -r.inputDb;
    r.comp     = roundTo (std::clamp (0.15 + (range - 6.0) / 20.0 + (crest - 12.0) / 25.0, 0.15, 0.6), 0.05);

    // ---- 2. Long-term spectrum -----------------------------------------------
    Stft big (x, len, fs, 8192, 4096);
    const double loudest = big.frameDb.empty() ? -120.0 : *std::max_element (big.frameDb.begin(), big.frameDb.end());
    std::vector<size_t> activeBig;
    for (size_t i = 0; i < big.frames.size(); ++i)
        if (big.frameDb[i] > std::max (-60.0, loudest - 30.0)) activeBig.push_back (i);
    if (activeBig.size() < 8)
    {
        r.message = "Not enough steady playing to analyse - try a longer passage.";
        return r;
    }
    std::vector<double> avg ((size_t) big.n / 2 + 1, 0.0);
    for (size_t fi : activeBig)
        for (size_t k = 0; k < avg.size(); ++k) avg[k] += big.frames[fi][k];
    for (auto& v : avg) v /= (double) activeBig.size();

    // fit grid, 1/6 octave
    const double fTop = std::min (16000.0, 0.45 * fs);
    std::vector<double> gHz, gS, gD, gW;
    for (double f = 40.0; f <= fTop; f *= std::pow (2.0, 1.0 / 6.0))
    {
        gHz.push_back (f);
        gS.push_back (smoothDb (avg, big, f, 1.0 / 3.0));
    }
    double off = 0; int cnt = 0;
    for (size_t i = 0; i < gHz.size(); ++i)
        if (gHz[i] >= 200 && gHz[i] <= 5000) { off += gS[i] - targetDb (target, gHz[i]); ++cnt; }
    off /= std::max (1, cnt);
    for (size_t i = 0; i < gHz.size(); ++i) gD.push_back (targetDb (target, gHz[i]) - (gS[i] - off));

    // ---- 2a. Low cut ---------------------------------------------------------
    double lowExcess = 0; cnt = 0;
    for (size_t i = 0; i < gHz.size(); ++i) if (gHz[i] >= 45 && gHz[i] <= 90) { lowExcess += -gD[i]; ++cnt; }
    lowExcess /= std::max (1, cnt);
    r.lowCutHz = target == Target::BandMix
                   ? roundTo (std::clamp (70.0 + std::max (0.0, lowExcess) * 5.0, 60.0, 150.0), 5)
                   : roundTo (std::clamp (40.0 + std::max (0.0, lowExcess) * 4.0, 30.0, 110.0), 5);

    // residual after the low cut
    Biquad lc1, lc2;
    lc1.setHighPass (fs, r.lowCutHz, 0.54119610);
    lc2.setHighPass (fs, r.lowCutHz, 1.30656296);
    std::vector<double> resid (gHz.size());
    for (size_t i = 0; i < gHz.size(); ++i)
    {
        resid[i] = gD[i] - (magDb (lc1, gHz[i], fs) + magDb (lc2, gHz[i], fs));
        const double f = gHz[i];
        gW.push_back (f < std::max (60.0, r.lowCutHz * 1.1) ? 0.0 : (f < 100 || f > 8000 ? 0.6 : 1.0));
    }

    // ---- 3. Resonances -------------------------------------------------------
    // search above the low cut: anything below it is already being removed,
    // and the guitar's lowest fundamentals live there
    const double notchLo = std::max (80.0, (double) r.lowCutHz * 1.25);
    const Peak ring = findResonance (big, avg, activeBig, notchLo, 500.0, 4.0, 1.0 / 6.0);
    if (ring.hz > 0 && ring.persistence >= 0.4)
    {
        r.notchHz      = roundTo (ring.hz, 1);
        r.notchDepthDb = roundTo (std::clamp (ring.prominence * 1.2, 3.0, 12.0), 0.5);
        r.notchQ       = roundTo (ring.q, 0.5);
    }
    const Peak harsh = 0.45 * fs > 6000 ? findResonance (big, avg, activeBig, 2000.0, 6000.0, 4.0, 1.0 / 6.0) : Peak {};
    const bool harshFound = harsh.hz > 0 && harsh.persistence >= 0.4;

    // ---- 2b. EQ fit (coordinate descent, regularised) ------------------------
    enum { B_BASS, B_LOWMID, B_MID, B_PRES, B_TREB, B_AIR, NB };
    double gain[NB] = {};
    double midHz = 800, midQ = 1.0;
    if (harshFound)
    {
        midHz = harsh.hz; midQ = std::clamp (harsh.q, 2.0, 4.0);
        gain[B_MID] = -std::clamp (harsh.prominence * 1.2, 2.0, 6.0);
    }

    auto bandResp = [&] (int b, double g, double hz, double q, std::vector<double>& out)
    {
        Biquad bq;
        switch (b)
        {
            case B_BASS:   bq.setLowShelf (fs, 100.0, g); break;
            case B_LOWMID: bq.setPeak (fs, 250.0, 1.0, g); break;
            case B_MID:    bq.setPeak (fs, hz, q, g); break;
            case B_PRES:   bq.setPeak (fs, 3500.0, 0.9, g); break;
            case B_TREB:   bq.setHighShelf (fs, 8000.0, g); break;
            default:       bq.setHighShelf (fs, 14000.0, g); break;
        }
        out.resize (gHz.size());
        for (size_t i = 0; i < gHz.size(); ++i) out[i] = magDb (bq, gHz[i], fs);
    };

    std::vector<std::vector<double>> resp (NB);
    for (int b = 0; b < NB; ++b) bandResp (b, gain[b], midHz, midQ, resp[(size_t) b]);

    double wsum = 0; for (double w : gW) wsum += w;
    const double lambda = 0.03 * wsum;

    auto cost = [&] (int skip, const std::vector<double>& cand, double g)
    {
        double c = 0;
        for (size_t i = 0; i < gHz.size(); ++i)
        {
            double model = cand[i];
            for (int b = 0; b < NB; ++b) if (b != skip) model += resp[(size_t) b][i];
            const double e = resid[i] - model;
            c += gW[i] * e * e;
        }
        double reg = g * g;
        for (int b = 0; b < NB; ++b) if (b != skip) reg += gain[b] * gain[b];
        return c + lambda * reg;
    };

    const std::vector<double> midCands { 300, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150 };
    std::vector<double> tmp, oneHz (1);
    for (int sweep = 0; sweep < 4; ++sweep)
        for (int b = 0; b < NB; ++b)
        {
            if (b == B_MID && harshFound) continue;
            double bestG = gain[b], bestHz = midHz, bestC = 1e300;
            const double gLo = b == B_AIR ? 0.0 : -6.0;
            oneHz[0] = midHz;
            const std::vector<double>& hzList = b == B_MID ? midCands : oneHz;
            for (double hz : hzList)
                for (double g = gLo; g <= 6.0001; g += 0.25)
                {
                    bandResp (b, g, hz, 1.0, tmp);
                    const double c = cost (b, tmp, g);
                    if (c < bestC) { bestC = c; bestG = g; bestHz = hz; }
                }
            gain[b] = bestG;
            if (b == B_MID) { midHz = bestHz; midQ = 1.0; }
            bandResp (b, gain[b], midHz, midQ, resp[(size_t) b]);
        }

    // nominal strength: apply most of the correction, leave room for taste
    auto finalise = [] (double g) { const double v = 0.8 * g; return std::abs (v) < 0.75 ? 0.0f : roundTo (v, 0.5); };
    r.bassDb     = finalise (gain[B_BASS]);
    r.lowMidDb   = finalise (gain[B_LOWMID]);
    r.midDb      = harshFound ? roundTo (gain[B_MID], 0.5) : finalise (gain[B_MID]);
    r.midHz      = roundTo (midHz, 10);
    r.midQ       = roundTo (midQ, 0.1);
    r.presenceDb = finalise (gain[B_PRES]);
    r.trebleDb   = finalise (gain[B_TREB]);
    r.airDb      = std::max (0.0f, finalise (gain[B_AIR]));

    // too much extreme top (zing/hiss) and no air wanted -> gentle hi cut
    double topExcess = 0; cnt = 0;
    for (size_t i = 0; i < gHz.size(); ++i) if (gHz[i] >= 12000) { topExcess += -gD[i]; ++cnt; }
    if (cnt > 0 && topExcess / cnt > 6.0 && r.airDb <= 0.0f) r.hiCutHz = 14000.0f;

    // ---- 4. Boom & quack -----------------------------------------------------
    Stft small (x, len, fs, 2048, 1024);
    const double loud2 = small.frameDb.empty() ? -120.0 : *std::max_element (small.frameDb.begin(), small.frameDb.end());
    std::vector<size_t> activeSmall;
    for (size_t i = 0; i < small.frames.size(); ++i)
        if (small.frameDb[i] > std::max (-60.0, loud2 - 35.0)) activeSmall.push_back (i);

    const JumpBand boom  = findJumpiest (small, activeSmall, { 80, 100, 125, 160, 200, 250, 315, 400 }, gD, gHz);
    Stft tiny (x, len, fs, 1024, 512);
    const AttackBand quack = findAttackBand (tiny, { 630, 800, 1000, 1250, 1600, 2000, 2500 });

    const double boomAmt  = std::clamp ((boom.staticDb - 1.0) / 12.0 + (boom.jumpDb - 5.0) / 10.0, 0.0, 0.6);
    const double quackAmt = std::clamp ((quack.standoutDb - 1.5) / 5.0, 0.0, 0.6);
    if (boomAmt >= 0.1)  { r.boomHz = (float) std::max (boom.hz, (double) r.lowCutHz * 1.2);  r.boomAmt = roundTo (boomAmt, 0.05); }
    if (quackAmt >= 0.1) { r.quackHz = (float) quack.hz; r.quackAmt = roundTo (quackAmt, 0.05); }
    r.boomHz  = roundTo (std::clamp ((double) r.boomHz, 80.0, 400.0), 5);
    r.quackHz = roundTo (std::clamp ((double) r.quackHz, 600.0, 3000.0), 10);

    // ---- Report ----------------------------------------------------------------
    std::string d;
    std::snprintf (line, sizeof line, "Level: median %.1f dBFS RMS -> input %+.1f dB (output %+.1f dB to keep loudness)\n",
                   medRms, r.inputDb, r.outputDb); d += line;
    std::snprintf (line, sizeof line, "Dynamics: range %.1f dB, transient crest %.1f dB -> compressor %d%%\n",
                   range, crest, (int) std::lround (r.comp * 100)); d += line;
    std::snprintf (line, sizeof line, "Low cut: %.0f Hz\n", r.lowCutHz); d += line;
    if (r.notchDepthDb > 0)
        std::snprintf (line, sizeof line, "Ringing resonance at %.0f Hz (+%.1f dB, in %.0f%% of frames) -> notch -%.1f dB, Q %.1f\n",
                       r.notchHz, ring.prominence, ring.persistence * 100, r.notchDepthDb, r.notchQ);
    else std::snprintf (line, sizeof line, "No persistent low ringing found -> notch off\n");
    d += line;
    if (harshFound)
    {
        std::snprintf (line, sizeof line, "Harsh peak at %.0f Hz (+%.1f dB) -> Mid %.1f dB, Q %.1f\n",
                       harsh.hz, harsh.prominence, r.midDb, r.midQ); d += line;
    }
    std::snprintf (line, sizeof line, "Boom: band %.0f Hz jumps %.1f dB, %+.1f dB vs target -> %s\n", boom.hz, boom.jumpDb, boom.staticDb,
                   r.boomAmt > 0 ? ("tamer " + std::to_string ((int) std::lround (r.boomAmt * 100)) + "% at "
                                    + std::to_string ((int) r.boomHz) + " Hz").c_str() : "off"); d += line;
    if (quack.hz <= 0) std::snprintf (line, sizeof line, "Quack/attack: not enough clear pick attacks to judge -> off\n");
    else std::snprintf (line, sizeof line, "Quack/attack: %.0f Hz rises %.1f dB on attacks (%+.1f dB more than other bands) -> %s\n", quack.hz, quack.attackDb, quack.standoutDb,
                   r.quackAmt > 0 ? ("tamer " + std::to_string ((int) std::lround (r.quackAmt * 100)) + "% at "
                                     + std::to_string ((int) r.quackHz) + " Hz").c_str() : "off"); d += line;
    std::snprintf (line, sizeof line, "EQ to target: Bass %+.1f, Low-Mid %+.1f, Mid %+.1f @ %.0f Hz, Presence %+.1f, Treble %+.1f, Air %+.1f\n",
                   r.bassDb, r.lowMidDb, r.midDb, r.midHz, r.presenceDb, r.trebleDb, r.airDb); d += line;
    if (r.hiCutHz < 19900) d += "Excess extreme top -> hi cut 14 kHz\n";
    r.detail = d;

    std::string m = "Learned: ";
    m += r.notchDepthDb > 0 ? "notch " + std::to_string ((int) r.notchHz) + " Hz, " : std::string();
    m += "boom " + (r.boomAmt > 0 ? std::to_string ((int) std::lround (r.boomAmt * 100)) + "%" : std::string ("off"));
    m += ", quack " + (r.quackAmt > 0 ? std::to_string ((int) std::lround (r.quackAmt * 100)) + "%" : std::string ("off"));
    m += ", comp " + std::to_string ((int) std::lround (r.comp * 100)) + "%, EQ matched";
    r.message = m;
    r.ok = true;
    return r;
}

} // namespace acdsp::learn
