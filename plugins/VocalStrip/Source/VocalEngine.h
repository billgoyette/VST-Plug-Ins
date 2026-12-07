// VocalEngine.h — the complete Vocal Strip chain (framework-free).
//
// Mono part (a stereo input is folded to mono by the processor):
//   Input trim -> Mic correction -> High-pass -> Gate -> Comp 1 (peak, parallel)
//   -> EQ (Body, Low-Mid, Mid, Presence, Air) -> De-esser -> Comp 2 (level, parallel)
//   -> Exciter
// Stereo part:
//   dry = vocal (centre) + Doubler (two drifting taps panned by Width)
//   FX  = Delay + Slapback + Reverb, fed from the mono vocal
//         Parallel: every effect hears the vocal.
//         Series:   the reverb hears a blend of the vocal and the echoes
//                   (DLY > REV = 100% means only the echoes).
//         Ducking turns the whole FX return down while the vocal is singing.
//   out = (dry + FX) x Output trim, optionally folded to mono (Mono check)
//
// De-ess Listen plays only the de-esser's band: doubler and FX are muted.
#pragma once

#include "VocalDSP.h"
#include "VocalFX.h"

namespace vsdsp
{
// Tempo-sync note values for the delay. Index 0 = free time in ms.
constexpr int kNumDelayNotes = 9;
inline const char* delayNoteName (int i)
{
    static const char* n[kNumDelayNotes] = { "Free", "1/2", "1/4 dot", "1/4", "1/4 trip", "1/8 dot", "1/8", "1/8 trip", "1/16" };
    return n[std::clamp (i, 0, kNumDelayNotes - 1)];
}
inline double delayNoteBeats (int i)
{
    static const double b[kNumDelayNotes] = { 0.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.25 };
    return b[std::clamp (i, 0, kNumDelayNotes - 1)];
}
// Delay time in ms for a note value at a tempo; note 0 returns freeMs.
inline double delayTimeMs (int note, double bpm, double freeMs)
{
    if (note <= 0 || bpm <= 0.0) return std::clamp (freeMs, 1.0, StereoDelay::kMaxMs);
    return std::clamp (delayNoteBeats (note) * 60000.0 / bpm, 1.0, StereoDelay::kMaxMs);
}

//==============================================================================
struct Params
{
    float inputDb   = 0.0f;
    int   mic       = 0;        // MicType
    float micAmount = 1.0f;     // 0..1
    float hpfHz     = 80.0f;    // 20..300
    int   hpfSlope  = 1;        // 0 = 12 dB/oct, 1 = 24 dB/oct

    bool  gateOn    = false;
    float gateThrDb = -50.0f, gateRangeDb = 18.0f, gateHoldMs = 60.0f, gateRelMs = 150.0f;

    float c1ThrDb = -12.0f, c1Ratio = 4.0f, c1AtkMs = 3.0f, c1RelMs = 70.0f, c1GainDb = 0.0f, c1Mix = 1.0f;

    float bodyDb = 0.0f, bodyHz = 150.0f;
    float lmidDb = 0.0f, lmidHz = 300.0f, lmidQ = 1.2f;
    float midDb  = 0.0f, midHz  = 1000.0f, midQ = 1.0f;
    float presDb = 0.0f, presHz = 4000.0f, presQ = 1.0f;
    float airDb  = 0.0f, airHz  = 12000.0f;

    float dsHz = 6500.0f, dsThrDb = -30.0f, dsRangeDb = 8.0f;
    bool  dsWide = false, dsListen = false;

    float c2ThrDb = -20.0f, c2Ratio = 2.5f, c2AtkMs = 20.0f, c2RelMs = 200.0f, c2GainDb = 0.0f, c2Mix = 1.0f;

    // ---- stage 5: exciter, doubler
    bool  excOn = false;
    float excHz = 5000.0f, excAmt = 0.3f;              // 0..1
    bool  dblOn = false;
    float dblMs = 18.0f, dblCents = 8.0f, dblWidth = 0.8f, dblMix = 0.5f;

    // ---- stage 3: delay, slapback, routing, ducking
    bool  dlyOn = false;
    float dlyMs = 500.0f;                              // already tempo-resolved
    float dlyFb = 0.3f, dlyMod = 0.2f, dlyLoCutHz = 200.0f, dlyHiCutHz = 5000.0f, dlyLevel = 0.25f;
    bool  dlyPing = false;
    bool  slapOn = false;
    float slapMs = 110.0f, slapLevel = 0.2f;
    bool  fxSeries = false;
    float fxBlend = 0.5f, duckDb = 0.0f;

    // ---- stage 4: reverb
    bool  revOn = false;
    int   revType = 0;                                 // ReverbType
    float revDecayS = 1.6f, revPreMs = 30.0f, revToneHz = 6000.0f, revLevel = 0.2f;

    float outputDb = 0.0f;
    bool  monoCheck = false;
};

//==============================================================================
class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        gate.prepare (fs);
        comp1.prepare (fs);
        comp2.prepare (fs);
        deEss.prepare (fs);
        exciter.prepare (fs);
        doubler.prepare (fs);
        delay.prepare (fs);
        slap.prepare (fs);
        reverb.prepare (fs);
        ducker.prepare (fs);
        glide = std::exp (-(double) kSubBlock / (0.030 * fs)); // ~30 ms parameter glide
        first = true;
        reset();
    }

    void reset()
    {
        for (auto& b : micEq) b.reset();
        for (auto* b : { &hpf1, &hpf2, &body, &lmid, &mid, &pres, &air }) b->reset();
        gate.reset(); comp1.reset(); comp2.reset(); deEss.reset();
        exciter.reset(); doubler.reset(); delay.reset(); slap.reset(); reverb.reset(); ducker.reset();
        dblActive = dlyActive = slapActive = revActive = false;
    }

    // Effect switches fold into their level, so switching glides instead of clicking.
    void setParams (const Params& p)
    {
        target = p;
        if (! p.excOn)  target.excAmt = 0.0f;
        if (! p.dblOn)  target.dblMix = 0.0f;
        if (! p.dlyOn)  target.dlyLevel = 0.0f;
        if (! p.slapOn) target.slapLevel = 0.0f;
        if (! p.revOn)  target.revLevel = 0.0f;
        if (! p.fxSeries) target.fxBlend = 0.0f;
    }

    // Meter readouts (dB of reduction), safe to read from the message thread.
    std::atomic<float> gateGrDb { 0.0f }, comp1GrDb { 0.0f }, deEssGrDb { 0.0f }, comp2GrDb { 0.0f }, duckGrDb { 0.0f };
    std::atomic<float> delayMs { 0.0f };

    // left holds the mono input; the stereo result is written to left / right.
    void process (float* left, float* right, int numSamples)
    {
        double gMax = 0, c1Max = 0, dsMax = 0, c2Max = 0, dkMax = 0;

        for (int start = 0; start < numSamples; start += kSubBlock)
        {
            const int n = std::min (kSubBlock, numSamples - start);
            update();

            const double inGain = dbToGain (cur.inputDb), outGain = dbToGain (cur.outputDb);
            const double g1 = dbToGain (cur.c1GainDb), g2 = dbToGain (cur.c2GainDb);
            const double m1 = cur.c1Mix, m2 = cur.c2Mix;
            const bool listen = cur.dsListen;
            const double dblG = cur.dblMix * 0.8;
            const double dlyG = cur.dlyLevel, slapG = cur.slapLevel, revG = cur.revLevel;
            const double blend = cur.fxBlend;

            for (int i = start; i < start + n; ++i)
            {
                double s = left[i] * inGain;
                for (auto& b : micEq) s = b.process (s);
                s = hpf2.process (hpf1.process (s));
                s = gate.process (s);

                s = (s + (comp1.process (s) - s) * m1) * g1;

                s = air.process (pres.process (mid.process (lmid.process (body.process (s)))));

                s = deEss.process (s);

                s = (s + (comp2.process (s) - s) * m2) * g2;

                s = exciter.process (s);

                double l = s, r = s;
                if (! listen)
                {
                    if (dblActive)
                    {
                        double a, b;
                        doubler.process (s, a, b);
                        l += a * dblG; r += b * dblG;
                    }

                    double wl = 0.0, wr = 0.0, echo = 0.0;
                    if (dlyActive)
                    {
                        double a, b;
                        delay.process (s, a, b);
                        wl += a * dlyG; wr += b * dlyG;
                        echo += 0.5 * (a + b) * dlyG;
                    }
                    if (slapActive)
                    {
                        const double a = slap.process (s) * slapG;
                        wl += a; wr += a; echo += a;
                    }
                    if (revActive)
                    {
                        double a, b;
                        reverb.process (s * (1.0 - blend) + echo * blend, a, b);
                        wl += a * revG; wr += b * revG;
                    }

                    const double duck = ducker.process (s, cur.duckDb);
                    l += wl * duck; r += wr * duck;
                }

                l *= outGain; r *= outGain;
                if (cur.monoCheck) { const double m = 0.5 * (l + r); l = r = m; }
                left[i] = (float) l; right[i] = (float) r;
            }

            gMax  = std::max (gMax,  gate.reductionDb());
            c1Max = std::max (c1Max, comp1.reductionDb());
            dsMax = std::max (dsMax, deEss.reductionDb());
            c2Max = std::max (c2Max, comp2.reductionDb());
            dkMax = std::max (dkMax, ducker.reductionDb());
        }

        gateGrDb.store ((float) gMax);
        comp1GrDb.store ((float) c1Max);
        deEssGrDb.store ((float) dsMax);
        comp2GrDb.store ((float) c2Max);
        duckGrDb.store ((float) dkMax);
        delayMs.store ((float) delay.currentMs());
    }

private:
    // Float fields that glide linearly, and ones that glide in the log domain
    // (frequencies, Q, times) so sweeps sound even.
    using Field = float Params::*;
    static constexpr std::array<Field, 31> linearFields {
        &Params::inputDb, &Params::micAmount, &Params::gateRangeDb,
        &Params::c1ThrDb, &Params::c1Ratio, &Params::c1GainDb, &Params::c1Mix,
        &Params::bodyDb, &Params::lmidDb, &Params::midDb, &Params::presDb, &Params::airDb,
        &Params::dsThrDb, &Params::dsRangeDb,
        &Params::c2ThrDb, &Params::c2Ratio, &Params::c2GainDb, &Params::c2Mix, &Params::outputDb,
        &Params::excAmt, &Params::dblCents, &Params::dblWidth, &Params::dblMix,
        &Params::dlyFb, &Params::dlyMod, &Params::dlyLevel, &Params::slapLevel,
        &Params::fxBlend, &Params::duckDb, &Params::revPreMs, &Params::revLevel };
    static constexpr std::array<Field, 21> logFields {
        &Params::hpfHz, &Params::c1AtkMs, &Params::c1RelMs, &Params::bodyHz, &Params::lmidHz, &Params::lmidQ,
        &Params::midHz, &Params::midQ, &Params::presHz, &Params::presQ, &Params::airHz, &Params::dsHz,
        &Params::c2AtkMs, &Params::c2RelMs,
        &Params::excHz, &Params::dblMs, &Params::dlyLoCutHz, &Params::dlyHiCutHz, &Params::slapMs,
        &Params::revDecayS, &Params::revToneHz };

    // An effect runs while it's switched on or its level is still gliding out.
    // It is cleared when it starts again, so stale echoes never come back.
    template <typename FX>
    static void track (bool& active, bool on, float level, FX& fx)
    {
        const bool want = on || level > 1.0e-4f;
        if (want && ! active) fx.reset();
        active = want;
    }

    void update()
    {
        if (first) { cur = target; micCur = curveFor ((MicType) std::clamp (target.mic, 0, kNumMics - 1)); }
        else
        {
            const double k = glide;
            for (auto f : linearFields)
                cur.*f = (float) (target.*f + (cur.*f - target.*f) * k);
            for (auto f : logFields)
            {
                const double t = std::max (1.0e-3, (double) (target.*f)), c = std::max (1.0e-3, (double) (cur.*f));
                cur.*f = (float) std::exp (std::log (t) + (std::log (c) - std::log (t)) * k);
            }
            cur.dlyMs = target.dlyMs; // the delay glides its own time
            // switches and settings that take effect immediately
            cur.mic = target.mic; cur.hpfSlope = target.hpfSlope;
            cur.gateOn = target.gateOn; cur.gateThrDb = target.gateThrDb;
            cur.gateHoldMs = target.gateHoldMs; cur.gateRelMs = target.gateRelMs;
            cur.dsWide = target.dsWide; cur.dsListen = target.dsListen;
            cur.excOn = target.excOn; cur.dblOn = target.dblOn; cur.dlyOn = target.dlyOn;
            cur.slapOn = target.slapOn; cur.revOn = target.revOn; cur.fxSeries = target.fxSeries;
            cur.dlyPing = target.dlyPing; cur.revType = target.revType; cur.monoCheck = target.monoCheck;
        }

        // Mic curve glides toward the selected mic (scaled by amount) so switching is click-free
        const auto& want = curveFor ((MicType) std::clamp (target.mic, 0, kNumMics - 1));
        const double amt = std::clamp ((double) cur.micAmount, 0.0, 1.0);
        for (size_t b = 0; b < 5; ++b)
        {
            auto& c = micCur[b];
            const CurveBand t { want[b].hz, want[b].q, want[b].db * amt };
            if (first) c = t;
            else
            {
                c.hz = std::exp (std::log (t.hz) + (std::log (c.hz) - std::log (t.hz)) * glide);
                c.q  = t.q  + (c.q  - t.q)  * glide;
                c.db = t.db + (c.db - t.db) * glide;
            }
            if (b == 0)      micEq[b].setLowShelf  (fs, c.hz, c.db);
            else if (b == 4) micEq[b].setHighShelf (fs, c.hz, c.db);
            else             micEq[b].setPeak      (fs, c.hz, c.q, c.db);
        }
        first = false;

        if (cur.hpfSlope == 0)
        {
            hpf1.setHighPass (fs, cur.hpfHz, 0.70710678);
            hpf2.setIdentity();
        }
        else
        {
            hpf1.setHighPass (fs, cur.hpfHz, 0.54119610);
            hpf2.setHighPass (fs, cur.hpfHz, 1.30656296);
        }

        gate.set (cur.gateOn, cur.gateThrDb, cur.gateRangeDb, cur.gateHoldMs, cur.gateRelMs);
        comp1.set (cur.c1ThrDb, cur.c1Ratio, cur.c1AtkMs, cur.c1RelMs);
        body.setLowShelf (fs, cur.bodyHz, cur.bodyDb);
        lmid.setPeak (fs, cur.lmidHz, cur.lmidQ, cur.lmidDb);
        mid.setPeak  (fs, cur.midHz,  cur.midQ,  cur.midDb);
        pres.setPeak (fs, cur.presHz, cur.presQ, cur.presDb);
        air.setHighShelf (fs, cur.airHz, cur.airDb);
        deEss.set (cur.dsHz, cur.dsThrDb, cur.dsRangeDb, cur.dsWide, cur.dsListen);
        comp2.set (cur.c2ThrDb, cur.c2Ratio, cur.c2AtkMs, cur.c2RelMs);

        exciter.set (cur.excHz, cur.excAmt);

        track (dblActive, cur.dblOn, cur.dblMix, doubler);
        track (dlyActive, cur.dlyOn, cur.dlyLevel, delay);
        track (slapActive, cur.slapOn, cur.slapLevel, slap);
        track (revActive, cur.revOn, cur.revLevel, reverb);
        if (dblActive)  doubler.set (cur.dblMs, cur.dblCents, cur.dblWidth);
        if (dlyActive)  delay.set (cur.dlyMs, cur.dlyFb, cur.dlyPing, cur.dlyMod, cur.dlyLoCutHz, cur.dlyHiCutHz);
        if (slapActive) slap.set (cur.slapMs);
        if (revActive)  reverb.set (cur.revType, cur.revDecayS, cur.revPreMs, cur.revToneHz);
    }

    double fs = 48000.0, glide = 0.0;
    bool first = true;
    Params target, cur;

    std::array<Biquad, 5> micEq;
    std::array<CurveBand, 5> micCur {};
    Biquad hpf1, hpf2, body, lmid, mid, pres, air;
    Gate gate;
    Compressor comp1 { false }, comp2 { true };
    DeEsser deEss;

    Exciter exciter;
    Doubler doubler;
    StereoDelay delay;
    Slapback slap;
    VocalReverb reverb;
    Ducker ducker;
    bool dblActive = false, dlyActive = false, slapActive = false, revActive = false;
};

} // namespace vsdsp
