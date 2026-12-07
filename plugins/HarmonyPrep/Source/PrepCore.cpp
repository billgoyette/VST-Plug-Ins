// PrepCore.cpp -- see PrepCore.h. A port of the Python prototype that was
// tuned by ear on real Melodyne harmonies ("v6b" settings are the defaults).

#include "PrepCore.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>
#include <numeric>
#include <random>
#include <thread>

#include "world/cheaptrick.h"
#include "world/d4c.h"
#include "world/harvest.h"
#include "world/stonemask.h"
#include "world/synthesis.h"

namespace hprep
{
namespace
{
constexpr double kFrameMs = 5.0;
constexpr double kF0Floor = 70.0, kF0Ceil = 1000.0;
const double NaN = std::numeric_limits<double>::quiet_NaN();
using Vec = std::vector<double>;
using Mask = std::vector<char>;

// ---------------------------------------------------------------------------
// Small numeric helpers (mirroring numpy / scipy behaviour used in the prototype)

Vec toSt (const Vec& f0)
{
    Vec o (f0.size(), NaN);
    for (size_t i = 0; i < f0.size(); ++i)
        if (f0[i] > 0) o[i] = 69.0 + 12.0 * std::log2 (f0[i] / 440.0);
    return o;
}

double stToHz (double s) { return 440.0 * std::pow (2.0, (s - 69.0) / 12.0); }

// Linear interpolation across NaN gaps, constant beyond the ends. False if all NaN.
bool interpFill (const Vec& in, Vec& out)
{
    const int n = (int) in.size();
    out.assign (n, 0.0);
    int prev = -1;
    for (int i = 0; i < n; ++i)
    {
        if (std::isnan (in[i])) continue;
        if (prev < 0) for (int k = 0; k < i; ++k) out[k] = in[i];
        else for (int k = prev + 1; k < i; ++k)
            out[k] = in[prev] + (in[i] - in[prev]) * (double) (k - prev) / (double) (i - prev);
        out[i] = in[i];
        prev = i;
    }
    if (prev < 0) return false;
    for (int k = prev + 1; k < n; ++k) out[k] = in[prev];
    return true;
}

inline int reflectIdx (int i, int n)
{
    if (n == 1) return 0;
    while (i < 0 || i >= n)
    {
        if (i < 0) i = -i - 1;
        if (i >= n) i = 2 * n - i - 1;
    }
    return i;
}

int oddSize (double ms, int minSize = 3)
{
    int s = (int) (ms / kFrameMs);
    s |= 1;
    return std::max (minSize, s);
}

Vec medianFilter (const Vec& x, int size)
{
    const int n = (int) x.size(), h = size / 2;
    Vec out (n), w (size);
    for (int i = 0; i < n; ++i)
    {
        for (int k = -h; k <= h; ++k) w[k + h] = x[reflectIdx (i + k, n)];
        std::nth_element (w.begin(), w.begin() + h, w.end());
        out[i] = w[h];
    }
    return out;
}

double medianOf (std::vector<double>& v)
{
    if (v.empty()) return NaN;
    const size_t m = v.size() / 2;
    std::nth_element (v.begin(), v.begin() + m, v.end());
    double hi = v[m];
    if (v.size() % 2) return hi;
    const double lo = *std::max_element (v.begin(), v.begin() + m);
    return 0.5 * (lo + hi);
}

Vec nanRunningMedian (const Vec& x, int win)
{
    const int n = (int) x.size(), h = win / 2;
    Vec out (n, NaN);
    std::vector<double> w; w.reserve (win);
    for (int i = 0; i < n; ++i)
    {
        w.clear();
        for (int k = std::max (0, i - h); k <= std::min (n - 1, i + h); ++k)
            if (! std::isnan (x[k])) w.push_back (x[k]);
        if (! w.empty()) out[i] = medianOf (w);
    }
    return out;
}

Vec gaussian1d (const Vec& x, double sigma)
{
    const int n = (int) x.size();
    if (sigma <= 0 || n == 0) return x;
    const int r = (int) (4.0 * sigma + 0.5);
    Vec k (2 * r + 1);
    double sum = 0;
    for (int i = -r; i <= r; ++i) { k[i + r] = std::exp (-0.5 * i * i / (sigma * sigma)); sum += k[i + r]; }
    for (auto& v : k) v /= sum;
    Vec out (n, 0.0);
    for (int i = 0; i < n; ++i)
    {
        double acc = 0;
        for (int j = -r; j <= r; ++j) acc += k[j + r] * x[reflectIdx (i + j, n)];
        out[i] = acc;
    }
    return out;
}

// Gaussian smoothing along time of a frames x bins matrix, in place.
void gaussianRows (std::vector<double>& m, int frames, int bins, double sigma)
{
    if (sigma <= 0 || frames < 2) return;
    const int r = (int) (4.0 * sigma + 0.5);
    Vec k (2 * r + 1);
    double sum = 0;
    for (int i = -r; i <= r; ++i) { k[i + r] = std::exp (-0.5 * i * i / (sigma * sigma)); sum += k[i + r]; }
    for (auto& v : k) v /= sum;
    std::vector<double> col (frames), res (frames);
    for (int b = 0; b < bins; ++b)
    {
        for (int f = 0; f < frames; ++f) col[f] = m[(size_t) f * bins + b];
        for (int f = 0; f < frames; ++f)
        {
            double acc = 0;
            for (int j = -r; j <= r; ++j) acc += k[j + r] * col[reflectIdx (f + j, frames)];
            res[f] = acc;
        }
        for (int f = 0; f < frames; ++f) m[(size_t) f * bins + b] = res[f];
    }
}

Vec gradient (const Vec& x)
{
    const int n = (int) x.size();
    Vec g (n, 0.0);
    if (n < 2) return g;
    g[0] = x[1] - x[0];
    g[n - 1] = x[n - 1] - x[n - 2];
    for (int i = 1; i < n - 1; ++i) g[i] = 0.5 * (x[i + 1] - x[i - 1]);
    return g;
}

// 2nd-order Butterworth sections (bilinear, pre-warped) and zero-phase filtering.
struct BQ { double b0, b1, b2, a1, a2; };

BQ butterLP (double wn) // wn: cutoff / Nyquist
{
    const double w = std::tan (3.14159265358979323846 * wn / 2.0), q = std::sqrt (2.0), w2 = w * w;
    const double a0 = 1 + q * w + w2;
    return { w2 / a0, 2 * w2 / a0, w2 / a0, 2 * (w2 - 1) / a0, (1 - q * w + w2) / a0 };
}

BQ butterHP (double wn)
{
    const double w = std::tan (3.14159265358979323846 * wn / 2.0), q = std::sqrt (2.0), w2 = w * w;
    const double a0 = 1 + q * w + w2;
    return { 1 / a0, -2 / a0, 1 / a0, 2 * (w2 - 1) / a0, (1 - q * w + w2) / a0 };
}

void runBQ (const BQ& c, Vec& x)
{
    // steady-state start for the first sample (like lfilter_zi)
    const double dc = x.empty() ? 0.0 : x[0];
    const double gain = (c.b0 + c.b1 + c.b2) / (1 + c.a1 + c.a2);
    const double y0 = dc * gain;
    double z2 = c.b2 * dc - c.a2 * y0;
    double z1 = c.b1 * dc - c.a1 * y0 + z2;
    for (auto& v : x)
    {
        const double in = v, y = c.b0 * in + z1;
        z1 = c.b1 * in - c.a1 * y + z2;
        z2 = c.b2 * in - c.a2 * y;
        v = y;
    }
}

Vec filtfilt (const std::vector<BQ>& sections, const Vec& x, int padlen)
{
    const int n = (int) x.size();
    if (n == 0) return x;
    padlen = std::min (padlen, n - 1);
    Vec e;
    e.reserve (n + 2 * padlen);
    for (int i = padlen; i >= 1; --i) e.push_back (2 * x[0] - x[i]);
    e.insert (e.end(), x.begin(), x.end());
    for (int i = n - 2; i >= n - 1 - padlen; --i) e.push_back (2 * x[n - 1] - x[i]);
    for (auto& s : sections) runBQ (s, e);
    std::reverse (e.begin(), e.end());
    for (auto& s : sections) runBQ (s, e);
    std::reverse (e.begin(), e.end());
    return Vec (e.begin() + padlen, e.begin() + padlen + n);
}

Vec smoothNoise (int n, double cutoffHz, std::mt19937& rng)
{
    const double fsFrames = 1000.0 / kFrameMs;
    std::normal_distribution<double> nd (0.0, 1.0);
    Vec x (n + 400);
    for (auto& v : x) v = nd (rng);
    auto y = filtfilt ({ butterLP (cutoffHz / (fsFrames / 2)) }, x, 9);
    Vec out (y.begin() + 200, y.begin() + 200 + n);
    double mean = 0; for (double v : out) mean += v; mean /= std::max (1, n);
    double var = 0; for (double v : out) var += (v - mean) * (v - mean); var /= std::max (1, n);
    const double sd = std::sqrt (var) + 1e-12;
    for (auto& v : out) v /= sd;
    return out;
}

// Steady (vibrato OK; glides, dips and onsets not) frames of a pitch track.
Mask stableMask (const Vec& s, double maxStPerS = 50.0, double edgeMs = 30.0)
{
    const int n = (int) s.size();
    Vec sm (n);
    Mask v (n), ok (n);
    for (int i = 0; i < n; ++i) { v[i] = ! std::isnan (s[i]); sm[i] = v[i] ? s[i] : 0.0; }
    auto g = gradient (medianFilter (sm, 5));
    for (int i = 0; i < n; ++i) ok[i] = v[i] && std::abs (g[i]) * (1000.0 / kFrameMs) < maxStPerS;
    const int e = (int) (edgeMs / kFrameMs);
    for (int k = 0; k + 1 < n; ++k)
        if (v[k] != v[k + 1])
            for (int j = std::max (0, k - e); j <= std::min (n - 1, k + e); ++j) ok[j] = 0;
    return ok;
}

// ---------------------------------------------------------------------------
// Note-by-note interval fit
struct KeyInfo { SnapMode snap; int root; Scale scale; const Vec* leadSt; };

Vec fitSteps (const Vec& I, double glideMs, const KeyInfo& key)
{
    const int n = (int) I.size();
    std::vector<int> valid;
    for (int i = 0; i < n; ++i) if (! std::isnan (I[i])) valid.push_back (i);
    if (valid.empty()) return Vec (n, 0.0);

    const auto sm = nanRunningMedian (I, oddSize (100.0));
    const int nv = (int) valid.size();
    std::vector<double> vs (nv);
    for (int i = 0; i < nv; ++i) vs[i] = sm[valid[i]];

    struct G { int a, b; };
    std::vector<G> groups;
    {
        int start = 0;
        std::vector<double> tmp;
        for (int i = 1; i < nv; ++i)
        {
            tmp.assign (vs.begin() + start, vs.begin() + i);
            if (std::abs (vs[i] - medianOf (tmp)) > 0.4) { groups.push_back ({ start, i }); start = i; }
        }
        groups.push_back ({ start, nv });
    }

    auto value = [&] (const G& g)
    {
        std::vector<double> t;
        for (int i = g.a; i < g.b; ++i) t.push_back (I[valid[i]]);
        double v = medianOf (t);
        if (key.snap == SnapMode::Off) return v;
        double snapped = std::abs (v - std::round (v)) < 0.35 ? std::round (v) : v;
        if (key.snap == SnapMode::Key && key.leadSt != nullptr && key.root >= 0 && key.scale != Scale::Chromatic)
        {
            // where would this note land? keep it in the scale if a near
            // neighbour is in the scale and the note itself is not
            std::vector<double> l;
            for (int i = g.a; i < g.b; ++i) { const double x = (*key.leadSt)[valid[i]]; if (! std::isnan (x)) l.push_back (x); }
            if (! l.empty())
            {
                const double leadNote = medianOf (l);
                auto pcOf = [] (double s) { return ((int) std::lround (s) % 12 + 12) % 12; };
                if (! inScale (pcOf (leadNote + snapped), key.root, key.scale))
                    for (double alt : { std::round (v) - 1.0, std::round (v) + 1.0 })
                        if (std::abs (v - alt) < 0.6 && inScale (pcOf (leadNote + alt), key.root, key.scale))
                        { snapped = alt; break; }
            }
        }
        return snapped;
    };
    auto dur = [] (const G& g) { return (g.b - g.a) * kFrameMs; };

    // merge short groups (transition leftovers) into the closer neighbour
    for (bool changed = true; changed && groups.size() > 1;)
    {
        changed = false;
        for (size_t k = 0; k < groups.size(); ++k)
        {
            if (dur (groups[k]) >= 60.0) continue;
            const double v = value (groups[k]);
            const double left  = k > 0 ? std::abs (value (groups[k - 1]) - v) : 1e9;
            const double right = k + 1 < groups.size() ? std::abs (value (groups[k + 1]) - v) : 1e9;
            if (left <= right) groups[k - 1].b = groups[k].b; else groups[k + 1].a = groups[k].a;
            groups.erase (groups.begin() + (long) k);
            changed = true;
            break;
        }
    }
    // merge neighbours on the same note
    for (size_t k = 1; k < groups.size();)
    {
        if (std::abs (value (groups[k]) - value (groups[k - 1])) < 0.25)
        { groups[k - 1].b = groups[k].b; groups.erase (groups.begin() + (long) k); }
        else ++k;
    }
    // flip-flops A-B-A (vibrato beating against the lead's) -> one note
    for (bool changed = true; changed && groups.size() > 2;)
    {
        changed = false;
        for (size_t k = 1; k + 1 < groups.size(); ++k)
        {
            const auto &a = groups[k - 1], &b = groups[k], &c = groups[k + 1];
            if (std::abs (value (a) - value (c)) < 0.4 && dur (b) < 160.0
                && std::abs (value (b) - value (a)) < 1.0 && std::min (dur (a), dur (c)) > dur (b))
            {
                groups[k - 1].b = c.b;
                groups.erase (groups.begin() + (long) k, groups.begin() + (long) k + 2);
                changed = true;
                break;
            }
        }
    }

    Vec steps (n, 0.0);
    std::vector<int> bounds { 0 };
    for (size_t k = 1; k < groups.size(); ++k)
    {
        const int a = valid[groups[k - 1].b - 1], b = valid[groups[k].a];
        bounds.push_back ((a + b + 1) / 2);
    }
    bounds.push_back (n);
    for (size_t k = 0; k < groups.size(); ++k)
    {
        const double v = value (groups[k]);
        for (int i = bounds[k]; i < bounds[k + 1]; ++i) steps[i] = v;
    }
    return gaussian1d (steps, (glideMs / kFrameMs) / 2.5);
}

// Soft-limit short deep dips, and onset scoops / release falls near voicing edges.
Vec limitDips (const Vec& sFilled, const Mask& voiced, double depthSt, double edgeFallSt = 4.0)
{
    const int n = (int) sFilled.size();
    const auto base = medianFilter (sFilled, oddSize (150.0));
    Vec out = sFilled;
    for (int i = 0; i < n; ++i)
    {
        const double dev = sFilled[i] - base[i];
        if (dev < -depthSt) out[i] = base[i] - depthSt - 0.25 * (-dev - depthSt);
    }
    const int w = (int) (150.0 / kFrameMs);
    Vec vals (n);
    for (int i = 0; i < n; ++i) vals[i] = voiced[i] ? out[i] : NaN;
    Mask nearEdge (n, 0);
    for (int k = 0; k + 1 < n; ++k)
        if (voiced[k] != voiced[k + 1])
            for (int j = std::max (0, k - w); j <= std::min (n - 1, k + w); ++j) nearEdge[j] = 1;
    std::vector<double> win;
    for (int i = 0; i < n; ++i)
    {
        if (! (nearEdge[i] && voiced[i])) continue;
        win.clear();
        for (int k = std::max (0, i - w); k <= std::min (n - 1, i + w); ++k) if (! std::isnan (vals[k])) win.push_back (vals[k]);
        if (win.empty()) continue;
        const double nearby = medianOf (win), floor = nearby - edgeFallSt, ceil = nearby + 3.0;
        if (out[i] < floor) out[i] = floor - 0.15 * (floor - out[i]);
        else if (out[i] > ceil) out[i] = ceil + 0.15 * (out[i] - ceil);
    }
    return out;
}

// Marks runs of `mask` at least minFrames long (optionally widened by pad).
void markRuns (const Mask& mask, int minFrames, int pad, Vec& target, double value)
{
    const int n = (int) mask.size();
    for (int k = 0; k < n;)
    {
        if (! mask[k]) { ++k; continue; }
        int j = k;
        while (j < n && mask[j]) ++j;
        if (j - k >= minFrames)
            for (int i = std::max (0, k - pad); i < std::min (n, j + pad); ++i) target[i] = value;
        k = j;
    }
}

// ---------------------------------------------------------------------------
// WORLD helpers

struct Spectra
{
    int frames = 0, bins = 0, fft = 0;
    std::vector<double> sp, ap; // frames x bins, row-major
    double* spRow (int f) { return sp.data() + (size_t) f * bins; }
    double* apRow (int f) { return ap.data() + (size_t) f * bins; }
};

std::vector<double*> rowPtrs (std::vector<double>& m, int frames, int bins)
{
    std::vector<double*> p (frames);
    for (int f = 0; f < frames; ++f) p[f] = m.data() + (size_t) f * bins;
    return p;
}

void analyseSpectra (const double* x, int n, int fs, const Vec& f0, Spectra& s)
{
    const int frames = (int) f0.size();
    Vec t (frames);
    for (int i = 0; i < frames; ++i) t[i] = i * kFrameMs / 1000.0;
    CheapTrickOption co;
    InitializeCheapTrickOption (fs, &co);
    co.f0_floor = kF0Floor;
    co.fft_size = GetFFTSizeForCheapTrick (fs, &co);
    s.fft = co.fft_size; s.bins = s.fft / 2 + 1; s.frames = frames;
    s.sp.assign ((size_t) frames * s.bins, 0.0);
    s.ap.assign ((size_t) frames * s.bins, 0.0);
    auto spP = rowPtrs (s.sp, frames, s.bins);
    auto apP = rowPtrs (s.ap, frames, s.bins);
    CheapTrick (x, n, fs, t.data(), f0.data(), frames, &co, spP.data());
    D4COption dopt;
    InitializeD4COption (&dopt);
    D4C (x, n, fs, t.data(), f0.data(), frames, s.fft, &dopt, apP.data());
}

void warpEnvelope (double* row, int bins, double fs, int fft, double alpha, std::vector<double>& tmp)
{
    if (std::abs (alpha - 1.0) < 1e-6) return;
    tmp.assign (row, row + bins);
    for (auto& v : tmp) v = std::log (v + 1e-30);
    const double binHz = fs / fft;
    for (int b = 0; b < bins; ++b)
    {
        const double srcBin = (b * binHz / alpha) / binHz;
        const int i0 = std::min (bins - 1, (int) srcBin);
        const int i1 = std::min (bins - 1, i0 + 1);
        const double w = std::min (1.0, srcBin - i0);
        row[b] = std::exp (tmp[i0] * (1 - w) + tmp[i1] * w);
    }
}

double framePos (const Vec& src, int i, int n) { return std::clamp (src[i], 0.0, (double) (n - 1)); }

// ---------------------------------------------------------------------------
// One chunk: the prototype's process(), plus original blend.
struct ChunkOut { std::vector<float> y; };

ChunkOut processChunk (const double* lx, const double* hx, int n, int fs,
                       Vec lf0, Vec hf0, const Settings& S, uint32_t seed, int keyRoot, Scale scale)
{
    ChunkOut res;
    res.y.assign (n, 0.0f);
    const int N = (int) std::min (lf0.size(), hf0.size());
    lf0.resize (N); hf0.resize (N);
    if (N < 4) return res;

    // clean lead glitches (octave jumps, spikes)
    {
        auto s = toSt (lf0);
        Vec fill;
        if (interpFill (s, fill))
        {
            const auto med = medianFilter (fill, oddSize (35.0));
            for (int i = 0; i < N; ++i)
                if (! std::isnan (s[i]) && std::abs (fill[i] - med[i]) > 3.0) lf0[i] = stToHz (med[i]);
        }
    }
    Mask lv (N), hv (N);
    for (int i = 0; i < N; ++i) { lv[i] = lf0[i] > 0; hv[i] = hf0[i] > 0; }
    bool anyLead = false, anyHarm = false;
    for (int i = 0; i < N; ++i) { anyLead |= (bool) lv[i]; anyHarm |= (bool) hv[i]; }
    if (! anyHarm) return res; // nothing sung here: stay silent

    const auto lstRaw = toSt (lf0), hstRaw = toSt (hf0);

    // 1. clean intervals
    auto devib = [&] (const Vec& sRaw)
    {
        Vec f;
        if (! interpFill (sRaw, f)) return sRaw;
        auto g = gaussian1d (f, 60.0 / kFrameMs);
        Vec o (N, NaN);
        for (int i = 0; i < N; ++i) if (! std::isnan (sRaw[i])) o[i] = g[i];
        return o;
    };
    const auto lDev = devib (lstRaw), hDev = devib (hstRaw);
    const auto tl = stableMask (lstRaw), th = stableMask (hstRaw);
    Vec I (N, NaN);
    for (int i = 0; i < N; ++i) if (tl[i] && th[i]) I[i] = hDev[i] - lDev[i];
    const KeyInfo key { S.snap, keyRoot, scale, &lDev };
    const auto Iclean = anyLead ? fitSteps (I, S.transitionMs, key) : Vec (N, 0.0);

    // 2. harmony pitch from the lead
    std::mt19937 rng (seed);
    Vec lfill;
    if (! interpFill (lstRaw, lfill)) lfill.assign (N, 60.0);
    const double fsf = 1000.0 / kFrameMs;
    const auto vib = filtfilt ({ butterHP (3.5 / (fsf / 2)), butterLP (9.0 / (fsf / 2)) }, lfill, 15);
    auto drift = smoothNoise (N, 1.2, rng);
    for (auto& d : drift) d *= S.driftCents / 100.0;
    if (S.dipSt > 0) lfill = limitDips (lfill, lv, S.dipSt);
    Vec hst (N);
    for (int i = 0; i < N; ++i) hst[i] = lfill[i] - vib[i] * (1.0 - S.vibratoKeep) + Iclean[i] + drift[i];

    // safety net: follow the harmony's own pitch where it clearly differs
    Vec hfill;
    if (! interpFill (hstRaw, hfill)) hfill = lfill;
    auto hmed = medianFilter (hfill, oddSize (40.0));
    if (S.dipSt > 0) hmed = limitDips (hmed, hv, S.dipSt);
    const auto steadyH = stableMask (hstRaw, 80.0, 20.0);
    Mask offNote (N), far (N);
    for (int i = 0; i < N; ++i)
    {
        const double d = std::abs (hst[i] - hmed[i]);
        offNote[i] = lv[i] && steadyH[i] && d > 1.0;
        far[i] = lv[i] && hv[i] && d > 2.5;
    }
    Vec useOwn (N, 0.0);
    markRuns (offNote, (int) (40 / kFrameMs), 3, useOwn, 1.0);
    markRuns (far, (int) (50 / kFrameMs), 3, useOwn, 1.0);
    for (int i = 0; i < N; ++i) if (hv[i] && ! lv[i]) useOwn[i] = 1.0;
    auto wOwn = gaussian1d (useOwn, 3.0);
    for (int i = 0; i < N; ++i)
    {
        wOwn[i] = std::clamp (wOwn[i], 0.0, 1.0);
        if (hv[i] && ! lv[i]) wOwn[i] = 1.0;
        hst[i] = hst[i] * (1 - wOwn[i]) + (hmed[i] + drift[i]) * wOwn[i];
    }

    // when it sings: the lead's voicing, except where the harmony's rhythm
    // clearly differs for 60 ms or more
    Mask voiced = lv, differ (N);
    for (int i = 0; i < N; ++i) differ[i] = lv[i] != hv[i];
    for (int k = 0; k < N;)
    {
        if (! differ[k]) { ++k; continue; }
        int j = k;
        while (j < N && differ[j]) ++j;
        if (j - k >= (int) (60 / kFrameMs)) for (int i = k; i < j; ++i) voiced[i] = hv[i];
        k = j;
    }

    // 3. voice
    Spectra L, H;
    analyseSpectra (hx, n, fs, hf0, H);
    const int bins = H.bins;
    Spectra out;
    out.frames = N; out.bins = bins; out.fft = H.fft;
    if (S.leadVoice && anyLead)
    {
        analyseSpectra (lx, n, fs, lf0, L);
        std::vector<double> tmp;
        for (int f = 0; f < N; ++f)
        {
            const double alpha = 1.0 + S.formantPerSt * std::clamp (Iclean[f], -12.0, 24.0);
            warpEnvelope (L.spRow (f), bins, fs, L.fft, alpha, tmp);
            for (int b = 0; b < bins; ++b) L.apRow (f)[b] = std::max (L.apRow (f)[b], 1e-6);
            warpEnvelope (L.apRow (f), bins, fs, L.fft, alpha, tmp);
            for (int b = 0; b < bins; ++b) L.apRow (f)[b] = std::clamp (L.apRow (f)[b], 1e-6, 1.0);
        }
        Vec ownOnly (N);
        for (int i = 0; i < N; ++i) ownOnly[i] = (voiced[i] && ! lv[i]) ? 1.0 : 0.0;
        auto wLead = gaussian1d (ownOnly, 8.0);
        for (auto& w : wLead) w = 1.0 - std::clamp (w, 0.0, 1.0);

        // level gate: where the harmony is quieter (rests, breaths), the lead follows it down
        const double binHz = (double) fs / L.fft;
        const int b0 = (int) std::ceil (100.0 / binHz), b1 = std::min (bins - 1, (int) (5000.0 / binHz));
        Vec el (N), eh (N);
        for (int f = 0; f < N; ++f)
        {
            double sl = 0, sh = 0;
            for (int b = b0; b <= b1; ++b) { sl += L.spRow (f)[b]; sh += H.spRow (f)[b]; }
            el[f] = std::log (sl / (b1 - b0 + 1) + 1e-30);
            eh[f] = std::log (sh / (b1 - b0 + 1) + 1e-30);
        }
        el = gaussian1d (el, 10.0); eh = gaussian1d (eh, 10.0);
        Vec gate (N);
        for (int f = 0; f < N; ++f)
            gate[f] = std::min (0.0, eh[f] - el[f] + (voiced[f] ? std::log (std::pow (10.0, 1.2)) : 0.0));
        gate = gaussian1d (gate, 6.0);

        out.sp.resize ((size_t) N * bins);
        out.ap.resize ((size_t) N * bins);
        for (int f = 0; f < N; ++f)
        {
            const double w = wLead[f], g = std::exp (gate[f]);
            double* o = out.spRow (f); double* oa = out.apRow (f);
            const double* l = L.spRow (f); const double* h = H.spRow (f);
            const double* la = L.apRow (f); const double* ha = H.apRow (f);
            for (int b = 0; b < bins; ++b)
            {
                o[b] = std::exp (std::log (l[b] * g + 1e-30) * w + std::log (h[b] + 1e-30) * (1 - w));
                oa[b] = la[b] * w + ha[b] * (1 - w);
            }
        }
        L = Spectra(); // free
    }
    else
    {
        out.sp = H.sp; out.ap = H.ap;
    }

    // 3b. anti-swirl smoothing
    if (S.smoothing > 0)
    {
        for (auto& v : out.sp) v = std::log (v + 1e-30);
        gaussianRows (out.sp, N, bins, 2.0 * S.smoothing);
        for (auto& v : out.sp) v = std::exp (v);
        gaussianRows (out.ap, N, bins, 3.0 * S.smoothing);
    }
    // breath level: unvoiced stretches of 150 ms or more
    if (S.breathDb < 0)
    {
        Mask uv (N);
        for (int i = 0; i < N; ++i) uv[i] = ! voiced[i];
        Vec gdb (N, 0.0);
        markRuns (uv, (int) (150 / kFrameMs), 0, gdb, S.breathDb);
        gdb = gaussian1d (gdb, 4.0);
        for (int f = 0; f < N; ++f)
        {
            const double g = std::pow (10.0, gdb[f] / 10.0);
            if (g < 0.9999) for (int b = 0; b < bins; ++b) out.spRow (f)[b] *= g;
        }
    }
    // air: breathiness kept in sung vowels
    if (std::abs (S.air - 1.0) > 1e-6)
    {
        const double e = 1.0 / std::max (S.air, 0.05);
        for (int f = 0; f < N; ++f)
            if (voiced[f]) for (int b = 0; b < bins; ++b) out.apRow (f)[b] = std::pow (std::clamp (out.apRow (f)[b], 1e-6, 1.0), e);
    }

    // 4. timing: slow offset, at most 4 % stretch
    auto off = smoothNoise (N, 0.6, rng);
    for (auto& o : off) o = o * S.loosenessMs + S.lateMs;
    const double maxSlope = 0.04 * kFrameMs;
    for (int i = 1; i < N; ++i) off[i] = std::clamp (off[i], off[i - 1] - maxSlope, off[i - 1] + maxSlope);
    Vec src (N);
    for (int i = 0; i < N; ++i) src[i] = i - off[i] / kFrameMs;

    Vec hv2 (N, NaN);
    for (int i = 0; i < N; ++i) if (voiced[i]) hv2[i] = hst[i];
    Vec hstFilled;
    if (! interpFill (hv2, hstFilled)) hstFilled = hst;
    auto jit = S.jitterCents > 0 ? smoothNoise (N, 25.0, rng) : Vec (N, 0.0);
    auto shim = S.shimmerDb > 0 ? smoothNoise (N, 25.0, rng) : Vec (N, 0.0);

    Vec f0w (N, 0.0);
    std::vector<double> spw ((size_t) N * bins), apw ((size_t) N * bins);
    for (int i = 0; i < N; ++i)
    {
        const double p = framePos (src, i, N);
        const int i0 = (int) p, i1 = std::min (N - 1, i0 + 1);
        const double w = p - i0;
        const double vw = (voiced[i0] ? 1.0 : 0.0) * (1 - w) + (voiced[i1] ? 1.0 : 0.0) * w;
        if (vw > 0.5)
            f0w[i] = stToHz (hstFilled[i0] * (1 - w) + hstFilled[i1] * w + jit[i] * S.jitterCents / 100.0);
        const double shimG = std::pow (10.0, shim[i] * S.shimmerDb / 10.0);
        const double* s0 = out.spRow (i0); const double* s1 = out.spRow (i1);
        const double* a0 = out.apRow (i0); const double* a1 = out.apRow (i1);
        double* sd = spw.data() + (size_t) i * bins; double* ad = apw.data() + (size_t) i * bins;
        for (int b = 0; b < bins; ++b)
        {
            sd[b] = std::exp (std::log (s0[b] + 1e-30) * (1 - w) + std::log (s1[b] + 1e-30) * w) * shimG;
            ad[b] = a0[b] * (1 - w) + a1[b] * w;
        }
    }
    out = Spectra();
    H = Spectra();

    std::vector<double> y (n, 0.0);
    {
        auto sP = rowPtrs (spw, N, bins);
        auto aP = rowPtrs (apw, N, bins);
        Synthesis (f0w.data(), N, sP.data(), aP.data(), (bins - 1) * 2, kFrameMs, fs, n, y.data());
    }

    // match the harmony's level
    double eIn = 0, eOut = 0;
    for (int i = 0; i < n; ++i) { eIn += hx[i] * hx[i]; eOut += y[i] * y[i]; }
    const double g = eOut > 1e-20 ? std::sqrt (eIn / eOut) : 0.0;

    // original blend: the original harmony, time-shifted the same way
    const double blend = std::clamp (S.originalBlend, 0.0, 1.0);
    const double framesPerSample = 1000.0 / (kFrameMs * fs);
    for (int i = 0; i < n; ++i)
    {
        double v = y[i] * g;
        if (blend > 0)
        {
            const double fp = std::min ((double) N - 1, i * framesPerSample);
            const int f0i = (int) fp, f1i = std::min (N - 1, f0i + 1);
            const double offMs = off[f0i] + (off[f1i] - off[f0i]) * (fp - f0i);
            const double sp = i - offMs * fs / 1000.0;
            double o = 0;
            if (sp >= 1 && sp < n - 2)
            {
                const int k = (int) sp; const double t = sp - k;
                const double xm1 = hx[k - 1], x0 = hx[k], x1 = hx[k + 1], x2 = hx[k + 2];
                o = x0 + 0.5 * t * (x1 - xm1 + t * (2 * xm1 - 5 * x0 + 4 * x1 - x2 + t * (3 * (x0 - x1) + x2 - xm1)));
            }
            v = v * (1 - blend) + o * blend;
        }
        res.y[i] = (float) v;
    }
    return res;
}

// Choose chunk boundaries at shared silences, on 100 ms grid points.
std::vector<int64_t> chooseCuts (const float* lead, const float* harm, int64_t n, int fs)
{
    const int hop = fs / 100;                // 10 ms
    const int64_t nf = n / hop;
    std::vector<double> lvl (nf);
    for (int64_t f = 0; f < nf; ++f)
    {
        double el = 0, eh = 0;
        for (int i = 0; i < hop; ++i) { const double a = lead[f * hop + i], b = harm[f * hop + i]; el += a * a; eh += b * b; }
        lvl[f] = std::sqrt (std::max (el, eh) / hop + 1e-20);
    }
    const double quiet = std::pow (10.0, -50.0 / 20.0);
    const int64_t grid = fs / 10;            // 100 ms: whole frames
    auto snapGrid = [&] (int64_t s) { return std::clamp ((s / grid) * grid, (int64_t) 0, n); };

    std::vector<int64_t> cands;
    for (int64_t k = 0; k < nf;)
    {
        if (lvl[k] >= quiet) { ++k; continue; }
        int64_t j = k;
        while (j < nf && lvl[j] < quiet) ++j;
        if (j - k >= 15) cands.push_back (snapGrid ((k + j) / 2 * hop));
        k = j;
    }
    std::vector<int64_t> cuts { 0 };
    const int64_t minLen = (int64_t) 8 * fs, maxLen = (int64_t) 20 * fs;
    size_t ci = 0;
    while (n - cuts.back() > maxLen)
    {
        const int64_t last = cuts.back();
        int64_t best = -1;
        for (; ci < cands.size() && cands[ci] <= last + maxLen; ++ci)
            if (cands[ci] >= last + minLen) best = cands[ci];
        if (best < 0)
        {
            // no silence: cut at the quietest 100 ms grid point in the window
            double lo = 1e9; int64_t at = last + maxLen;
            for (int64_t s = last + minLen; s <= last + maxLen; s += grid)
            {
                const int64_t f = s / hop;
                if (f < nf && lvl[f] < lo) { lo = lvl[f]; at = s; }
            }
            best = snapGrid (at);
        }
        cuts.push_back (best);
    }
    cuts.push_back (n);
    return cuts;
}

} // namespace

// ---------------------------------------------------------------------------
const char* scaleName (Scale s)
{
    static const char* names[] = { "Major", "Minor", "Dorian", "Mixolydian", "Major Pentatonic", "Minor Pentatonic", "Blues", "Chromatic" };
    return names[std::clamp ((int) s, 0, kNumScales - 1)];
}

const char* noteName (int pc)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((pc % 12) + 12) % 12];
}

bool inScale (int pc, int root, Scale s)
{
    static const std::vector<std::vector<int>> steps {
        { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 4, 5, 7, 9, 10 },
        { 0, 2, 4, 7, 9 }, { 0, 3, 5, 7, 10 }, { 0, 3, 5, 6, 7, 10 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } };
    const int d = ((pc - root) % 12 + 12) % 12;
    const auto& v = steps[(size_t) std::clamp ((int) s, 0, kNumScales - 1)];
    return std::find (v.begin(), v.end(), d) != v.end();
}

bool analysePitch (const float* x, int64_t n, int fs, PitchTrack& track, const Progress& progress, int threads)
{
    track = PitchTrack();
    if (n <= 0 || fs <= 0) return false;
    const int framesTotal = GetSamplesForHarvest (fs, (int) n, kFrameMs);
    track.f0.assign (framesTotal, 0.0);
    track.fs = fs; track.numSamples = n;

    // 30 s pieces on whole seconds, analysed with 1 s of context each side
    const int64_t piece = (int64_t) 30 * fs, ctx = fs;
    const int numPieces = (int) ((n + piece - 1) / piece);
    std::atomic<int> next { 0 }, done { 0 };
    std::mutex m;
    auto worker = [&]
    {
        for (int p; (p = next++) < numPieces;)
        {
            if (progress.cancelled()) return;
            const int64_t a = p * piece, b = std::min (n, a + piece);
            const int64_t ca = std::max<int64_t> (0, a - ctx), cb = std::min (n, b + ctx);
            const int len = (int) (cb - ca);
            std::vector<double> xd (x + ca, x + cb);
            HarvestOption ho;
            InitializeHarvestOption (&ho);
            ho.f0_floor = kF0Floor; ho.f0_ceil = kF0Ceil; ho.frame_period = kFrameMs;
            const int nf = GetSamplesForHarvest (fs, len, kFrameMs);
            std::vector<double> t (nf), f0 (nf), f0r (nf);
            Harvest (xd.data(), len, fs, &ho, t.data(), f0.data());
            StoneMask (xd.data(), len, fs, t.data(), f0.data(), nf, f0r.data());
            const int frameOff = (int) (ca * 200 / fs); // ca is a whole second
            const int fa = (int) (a * 200 / fs), fb = std::min (framesTotal, (int) (b * 200 / fs) + (b == n ? 1 : 0));
            for (int f = fa; f < fb; ++f)
            {
                const int lf = f - frameOff;
                if (lf >= 0 && lf < nf) track.f0[f] = f0r[lf];
            }
            const int d = ++done;
            std::lock_guard<std::mutex> lock (m);
            progress ((double) d / numPieces, "Analysing pitch");
        }
    };
    std::vector<std::thread> pool;
    for (int i = 0; i < std::max (1, threads); ++i) pool.emplace_back (worker);
    for (auto& th : pool) th.join();
    return ! progress.cancelled();
}

void detectKey (const PitchTrack& lead, int& root, Scale& scale, double& confidence)
{
    double pc[12] = {};
    for (double f : lead.f0)
        if (f > 0) pc[((int) std::lround (69 + 12 * std::log2 (f / 440.0)) % 12 + 12) % 12] += 1.0;
    static const double major[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double minor[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    auto corr = [&] (const double* prof, int r)
    {
        double mx = 0, my = 0;
        for (int i = 0; i < 12; ++i) { mx += pc[i]; my += prof[((i - r) % 12 + 12) % 12]; }
        mx /= 12; my /= 12;
        double sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i)
        {
            const double a = pc[i] - mx, b = prof[((i - r) % 12 + 12) % 12] - my;
            sxy += a * b; sxx += a * a; syy += b * b;
        }
        return sxx > 0 ? sxy / std::sqrt (sxx * syy) : 0.0;
    };
    double best = -2; root = 0; scale = Scale::Major;
    for (int r = 0; r < 12; ++r)
    {
        const double cM = corr (major, r), cm = corr (minor, r);
        if (cM > best) { best = cM; root = r; scale = Scale::Major; }
        if (cm > best) { best = cm; root = r; scale = Scale::Minor; }
    }
    confidence = best;
}

Result render (const float* lead, const float* harm, int64_t n, int fs,
               const PitchTrack& leadPitch, const PitchTrack& harmPitch,
               const Settings& S, const Progress& progress, int threads)
{
    Result r;
    if (n <= 0 || fs <= 0 || ! leadPitch.valid() || ! harmPitch.valid()) { r.message = "Nothing to process."; return r; }

    r.keyRoot = S.keyRoot; r.scale = S.scale;
    if (S.keyRoot < 0)
    {
        double conf = 0;
        detectKey (leadPitch, r.keyRoot, r.scale, conf);
        r.keyWasDetected = true;
    }

    const auto cuts = chooseCuts (lead, harm, n, fs);
    const int numChunks = (int) cuts.size() - 1;
    r.audio.assign ((size_t) n, 0.0f);
    std::atomic<int> next { 0 }, done { 0 };
    std::mutex m;
    const bool exactFrames = fs % 10 == 0;

    auto worker = [&]
    {
        for (int c; (c = next++) < numChunks;)
        {
            if (progress.cancelled()) return;
            const int64_t a = cuts[(size_t) c], b = cuts[(size_t) c + 1];
            const int len = (int) (b - a);
            if (len < fs / 10) { ++done; continue; }
            std::vector<double> lx (lead + a, lead + b), hx (harm + a, harm + b);
            const int nf = GetSamplesForHarvest (fs, len, kFrameMs);
            Vec lf0 (nf, 0.0), hf0 (nf, 0.0);
            if (exactFrames)
            {
                const int64_t fa = a * 200 / fs;
                for (int f = 0; f < nf; ++f)
                {
                    const int64_t g = fa + f;
                    if (g < (int64_t) leadPitch.f0.size()) lf0[f] = leadPitch.f0[(size_t) g];
                    if (g < (int64_t) harmPitch.f0.size()) hf0[f] = harmPitch.f0[(size_t) g];
                }
            }
            else
            {
                // unusual sample rate: re-track this chunk
                HarvestOption ho; InitializeHarvestOption (&ho);
                ho.f0_floor = kF0Floor; ho.f0_ceil = kF0Ceil; ho.frame_period = kFrameMs;
                std::vector<double> t (nf), tmp (nf);
                Harvest (lx.data(), len, fs, &ho, t.data(), tmp.data()); StoneMask (lx.data(), len, fs, t.data(), tmp.data(), nf, lf0.data());
                Harvest (hx.data(), len, fs, &ho, t.data(), tmp.data()); StoneMask (hx.data(), len, fs, t.data(), tmp.data(), nf, hf0.data());
            }
            auto out = processChunk (lx.data(), hx.data(), len, fs, std::move (lf0), std::move (hf0),
                                     S, S.variation * 1000u + (uint32_t) c * 7919u + 17u, r.keyRoot, r.scale);
            // 10 ms fades at the cut points (they sit in silence)
            const int fade = std::min (fs / 100, len / 2);
            for (int i = 0; i < fade; ++i)
            {
                const float g = (float) i / fade;
                if (a > 0) out.y[(size_t) i] *= g;
                if (b < n) out.y[(size_t) (len - 1 - i)] *= g;
            }
            const float og = (float) std::pow (10.0, S.outputDb / 20.0);
            for (int i = 0; i < len; ++i) r.audio[(size_t) (a + i)] = out.y[(size_t) i] * og;
            const int d = ++done;
            std::lock_guard<std::mutex> lock (m);
            progress ((double) d / numChunks, "Rebuilding harmony");
        }
    };
    std::vector<std::thread> pool;
    for (int i = 0; i < std::max (1, threads); ++i) pool.emplace_back (worker);
    for (auto& th : pool) th.join();

    if (progress.cancelled()) { r.audio.clear(); r.message = "Cancelled."; return r; }
    r.ok = true;
    r.message = std::string ("Done. Key: ") + noteName (r.keyRoot) + " " + scaleName (r.scale)
              + (r.keyWasDetected ? " (detected)" : "");
    return r;
}

} // namespace hprep
