// VocalSetup.h — the starting setups that the Voice and Style buttons load,
// and the factory presets built from them. See the tables in README.md.

#pragma once

#include <string>
#include <utility>
#include <vector>

namespace vsdsp
{
enum class Voice { Male = 0, Female };
enum class Style { Rock = 0, Country, Folk };

using Values = std::vector<std::pair<const char*, float>>;

// Parameter IDs (must match the processor's layout) -> values.
inline Values setupFor (Voice v, Style s)
{
    const bool male = v == Voice::Male;

    // Voice: frequencies
    const float hpf = male ? 90.0f : 120.0f;
    const float bodyHz = male ? 150.0f : 220.0f;
    const float lmidHz = male ? 300.0f : 400.0f, lmidVoice = male ? -2.0f : -1.5f;
    const float midHz = male ? 1000.0f : 1300.0f;
    const float presHz = male ? 3500.0f : 4500.0f;
    const float airHz = male ? 12000.0f : 14000.0f;
    const float dsHz = male ? 6000.0f : 7500.0f;

    // Style: gains and dynamics
    struct S { float body, lmid, mid, pres, air;
               float c1t, c1r, c1a, c1rel, c1m;
               float c2t, c2r, c2a, c2rel, c2m;
               float dst, dsr; };
    static const S rock    { 0, -1, -1, 3.0f, 2, -14, 6, 1.5f, 50, 1.0f, -22, 3.0f, 10, 150, 1.0f, -30, 8 };
    static const S country { 0,  0,  0, 2.5f, 3, -12, 4, 3.0f, 70, 1.0f, -20, 2.5f, 20, 200, 1.0f, -28, 8 };
    static const S folk    { 1,  0,  0, 1.5f, 2, -10, 3, 5.0f, 80, 0.7f, -18, 2.0f, 25, 250, 1.0f, -26, 6 };
    const S& t = s == Style::Rock ? rock : s == Style::Country ? country : folk;

    return {
        { "hpf", hpf },
        { "body", t.body }, { "bodyfreq", bodyHz },
        { "lmid", lmidVoice + t.lmid }, { "lmidfreq", lmidHz }, { "lmidq", 1.2f },
        { "mid", t.mid }, { "midfreq", midHz }, { "midq", 1.0f },
        { "pres", t.pres }, { "presfreq", presHz }, { "presq", 1.0f },
        { "air", t.air }, { "airfreq", airHz },
        { "c1thr", t.c1t }, { "c1ratio", t.c1r }, { "c1att", t.c1a }, { "c1rel", t.c1rel }, { "c1mix", t.c1m }, { "c1gain", 0.0f },
        { "c2thr", t.c2t }, { "c2ratio", t.c2r }, { "c2att", t.c2a }, { "c2rel", t.c2rel }, { "c2mix", t.c2m }, { "c2gain", 0.0f },
        { "dsfreq", dsHz }, { "dsthr", t.dst }, { "dsrange", t.dsr },
    };
}

// Effects for the factory presets only (the Voice / Style buttons never touch
// the effects, so a delay or reverb you have dialled in is kept).
inline Values fxFor (Style s)
{
    switch (s)
    {
        case Style::Rock:    // tight slap + short plate
            return { { "slapon", 1 }, { "slaptime", 95 }, { "slaplevel", 0.18f },
                     { "revon", 1 }, { "revtype", 0 }, { "revdecay", 1.2f }, { "revpre", 20 }, { "revtone", 6000 }, { "revlevel", 0.14f } };
        case Style::Country: // classic slap, quarter-note delay, plate, a little ducking
            return { { "slapon", 1 }, { "slaptime", 120 }, { "slaplevel", 0.22f },
                     { "dlyon", 1 }, { "dlynote", 3 }, { "dlyfb", 0.25f }, { "dlyhicut", 4000 }, { "dlylevel", 0.15f },
                     { "revon", 1 }, { "revtype", 0 }, { "revdecay", 1.6f }, { "revpre", 30 }, { "revtone", 6500 }, { "revlevel", 0.15f },
                     { "duck", 4 } };
        case Style::Folk:    // natural room
            return { { "revon", 1 }, { "revtype", 1 }, { "revdecay", 1.4f }, { "revpre", 15 }, { "revtone", 7000 }, { "revlevel", 0.2f } };
    }
    return {};
}

inline const char* voiceName (Voice v) { return v == Voice::Male ? "Male" : "Female"; }
inline const char* styleName (Style s) { return s == Style::Rock ? "Rock" : s == Style::Country ? "Country" : "Folk"; }

} // namespace vsdsp
