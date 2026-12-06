// EightLinePresets.h — factory patches.
//
// "Transcribed" patches are entered exactly as printed in the Yamaha UD-Stomp
// patch list (owner's manual), whose rows read:
//   band, switch, connect(IN / band), phase(NOR/REV), group(head band), wave,
//   time ms, LCF, HCF, feedback, tap %, speed, depth, pan, level
// The printed list shows feedback and level on a 0-10 scale (the panel shows
// 0-100), so they are multiplied by 10 here. Rows marked "↑" in the manual
// inherit time/filters/feedback from their group head; those values are
// unused here because the head band owns the line.
// Patches marked "(new)" are original designs in the same style.

#pragma once
#include "EightLineDSP.h"
#include <string>
#include <vector>

namespace eld
{
struct Row
{
    bool on; int input; bool rev; int group; int wave;
    float time, lcf, hcf, fb, tap, speed, depth, pan, level;
};

struct Preset
{
    const char* name;
    float effectLevel, directLevel;
    bool sync; int length;
    std::array<Row, kBands> rows;
};

// helpers to keep the tables readable: band n -> 1-based numbers as printed
constexpr int IN = 0;
constexpr bool NOR = false, REV = true;
constexpr float L (float v) { return -v; }
constexpr float R (float v) { return v; }
constexpr float C = 0.0f;
constexpr Row OFFROW { false, 0, false, 0, Sine, 300, 0, 0, 0, 100, 0, 0, 0, 0 };

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list {
        { "Init - Single Echo", 8.5f, 10.0f, true, 3,
          {{ { true, IN, NOR, 1, Sine, 375, 0, 3, 3.5f, 100, 0, 0, C, 7 },
             OFFROW, OFFROW, OFFROW, OFFROW, OFFROW, OFFROW, OFFROW }} },

        // ---- transcribed rhythmic patches (UD-Stomp patch list, 7xx bank) ----
        // 800 ms line, tap at 25.4 % panned left + an 800 ms line centre; both regenerate.
        { "Rhythm Delay 1", 10.0f, 10.0f, true, 4,
          {{ { true,  IN, NOR, 1, Sine, 800, 0, 0, 5, 25.4f, 0, 0, L(10), 10 },
             OFFROW,
             { true,  IN, NOR, 3, Sine, 800, 0, 0, 5, 100, 0, 0, C, 10 },
             OFFROW, OFFROW, OFFROW, OFFROW, OFFROW }} },
        // one 1800 ms line, 8 taps spreading out (slowing), fading
        { "Rhythm Delay 2", 6.5f, 10.0f, true, 8,
          {{ { true, IN, NOR, 1, Sine, 1800, 0, 0, 0, 6.25f, 0, 0, C, 10 },
             { true, IN, NOR, 1, Sine, 1800, 0, 0, 0, 13.7f, 0, 0, C, 9.5f },
             { true, IN, NOR, 1, Sine, 1800, 0, 0, 0, 22.3f, 0, 0, C, 9 },
             { true, IN, NOR, 1, Sine, 1800, 0, 0, 0, 32.4f, 0, 0, C, 8.5f },
             { true, IN, NOR, 1, Sine, 1800, 0, 0, 0, 45.3f, 0, 0, C, 8 },
             { true, IN, NOR, 1, Sine, 1800, 0, 0, 0, 60.2f, 0, 0, C, 7.5f },
             { true, IN, NOR, 1, Sine, 1800, 0, 0, 0, 78.1f, 0, 0, C, 7 },
             { true, IN, NOR, 1, Sine, 1800, 0, 0, 0, 100,   0, 0, C, 6.5f } }} },
        // one 1600 ms line, 8 taps bunching up (speeding up), fading
        { "Rhythm Delay 3", 6.5f, 10.0f, true, 8,
          {{ { true, IN, NOR, 1, Sine, 1600, 0, 0, 0, 21.9f, 0, 0, C, 10 },
             { true, IN, NOR, 1, Sine, 1600, 0, 0, 0, 39.8f, 0, 0, C, 9.2f },
             { true, IN, NOR, 1, Sine, 1600, 0, 0, 0, 54.7f, 0, 0, C, 8.4f },
             { true, IN, NOR, 1, Sine, 1600, 0, 0, 0, 67.6f, 0, 0, C, 7.6f },
             { true, IN, NOR, 1, Sine, 1600, 0, 0, 0, 77.7f, 0, 0, C, 6.8f },
             { true, IN, NOR, 1, Sine, 1600, 0, 0, 0, 86.3f, 0, 0, C, 6 },
             { true, IN, NOR, 1, Sine, 1600, 0, 0, 0, 93.8f, 0, 0, C, 5.2f },
             { true, IN, NOR, 1, Sine, 1600, 0, 0, 0, 100,   0, 0, C, 4.4f } }} },
        // series chain: IN -> 6 (10 ms chorus) -> 7 (270 ms) -> 1 -> 2 -> 3 -> 4 -> 5
        { "Rhythm Delay 4", 8.0f, 10.0f, true, 2,
          {{ { true, 7,  NOR, 1, Sine, 100, 0, 4,   6.5f, 50,  1, 5, L(10), 6 },
             { true, 1,  NOR, 2, Sine, 121, 0, 4,   6.1f, 50,  2, 4, R(10), 6 },
             { true, 2,  NOR, 3, Sine, 150, 0, 4,   5.6f, 50,  3, 3, L(5),  6 },
             { true, 3,  NOR, 4, Sine, 211, 0, 4,   5.3f, 34,  4, 2, R(5),  6 },
             { true, 4,  NOR, 5, Sine, 234, 0, 4,   4.7f, 50,  5, 1, C,     6 },
             { true, IN, NOR, 6, Sine, 10,  0, 0,   0,    100, 4, 6, C,     7.2f },
             { true, 6,  NOR, 7, Sine, 270, 0, 3.8f, 5,   100, 0, 0, C,     6 },
             OFFROW }} },
        // 92.1 ms line, 6 taps spreading out, filtered, regenerating
        { "Ritardando", 8.5f, 10.0f, false, 4,
          {{ { true, IN, NOR, 1, Sine, 92.1f, 1.6f, 4.3f, 5.6f, 11.3f, 0, 0, C, 9.4f },
             { true, IN, NOR, 1, Sine, 92.1f, 1.6f, 4.3f, 5.6f, 21.1f, 0, 0, C, 8.7f },
             { true, IN, NOR, 1, Sine, 92.1f, 1.6f, 4.3f, 5.6f, 36.7f, 0, 0, C, 8.5f },
             { true, IN, NOR, 1, Sine, 92.1f, 1.6f, 4.3f, 5.6f, 52,    0, 0, C, 6.9f },
             { true, IN, NOR, 1, Sine, 92.1f, 1.6f, 4.3f, 5.6f, 83.6f, 0, 0, C, 7 },
             { true, IN, NOR, 1, Sine, 92.1f, 1.6f, 4.3f, 5.6f, 100,   0, 0, C, 6.8f },
             OFFROW, OFFROW }} },

        // ---- transcribed Allan Holdsworth patches ----
        { "AH Chorus 1", 8.5f, 5.0f, false, 4,
          {{ { true, IN, NOR, 1, Sine, 23.6f, 0, 0, 0,   100, 3.5f, 2.5f, L(10), 10 },
             { true, IN, NOR, 2, Sine, 30,    0, 0, 0,   100, 4,    2.5f, R(10), 10 },
             { true, IN, NOR, 3, Sine, 38.1f, 0, 0, 0,   100, 4.2f, 2.5f, R(10), 10 },
             { true, IN, NOR, 4, Sine, 47.6f, 0, 0, 0,   100, 3.7f, 2.5f, L(10), 10 },
             { true, IN, NOR, 5, Sine, 300,   0, 0, 4.5f, 100, 3.5f, 2.5f, L(10), 6.5f },
             { true, IN, NOR, 6, Sine, 400,   0, 0, 3.5f, 100, 3.8f, 2.5f, R(10), 6.5f },
             { true, IN, NOR, 7, Sine, 341,   0, 0, 4.3f, 100, 4.7f, 2.5f, L(10), 6.5f },
             { true, IN, NOR, 8, Sine, 450,   0, 0, 3.4f, 100, 3.3f, 2.5f, R(10), 6.5f } }} },
        { "AH Stereo Enhanced Lead Solo 1", 8.5f, 8.5f, false, 4,
          {{ { true, IN, NOR, 1, Sine, 36.1f, 0, 0, 0,    100, 0, 0, L(10), 10 },
             { true, IN, NOR, 2, Sine, 45,    0, 0, 0,    100, 0, 0, R(10), 10 },
             { true, IN, NOR, 3, Sine, 134,   0, 0, 0,    100, 0, 0, C,     5 },
             OFFROW,
             { true, IN, NOR, 5, Sine, 300,   0, 0, 2.5f, 100, 0, 0, L(10), 4 },
             { true, IN, NOR, 6, Sine, 400,   0, 0, 2,    100, 0, 0, R(10), 4 },
             { true, IN, NOR, 7, Sine, 355,   0, 0, 1.7f, 100, 0, 0, L(10), 4 },
             { true, IN, NOR, 8, Sine, 455,   0, 0, 1,    100, 0, 0, R(10), 4 } }} },
        { "AH Vintage Echo 1", 8.5f, 8.5f, false, 4,
          {{ OFFROW, OFFROW, OFFROW, OFFROW,
             { true, IN, NOR, 5, Sine, 321, 0, 0, 4.7f, 100, 3.7f, 2.3f, L(10), 5.5f },
             { true, IN, NOR, 6, Sine, 429, 0, 0, 4,    100, 4.1f, 2.3f, R(10), 5.5f },
             { true, IN, NOR, 7, Sine, 360, 0, 0, 3.5f, 100, 4.6f, 2.3f, C,     5 },
             OFFROW }} },

        // ---- new rhythmic designs in the same style ----
        // 1/8. left + 1/4 right, each regenerating: the classic interlocking echo
        { "Dotted Eighth + Quarter (new)", 8.5f, 10.0f, true, 4,
          {{ { true, IN, NOR, 1, Sine, 375, 0, 3.0f, 4.5f, 100, 2, 1, L(8), 7 },
             { true, IN, NOR, 2, Sine, 500, 0, 3.0f, 3.5f, 100, 2.5f, 1, R(8), 6 },
             OFFROW, OFFROW, OFFROW, OFFROW, OFFROW, OFFROW }} },
        // half-note line, four taps on the 8ths walking L-R-L-R, line regenerates
        { "Ping-Pong Multi-Tap (new)", 8.5f, 10.0f, true, 6,
          {{ { true, IN, NOR, 1, Sine, 1000, 0.5f, 3.0f, 4,  25,  0, 0, L(10), 9 },
             { true, IN, NOR, 1, Sine, 1000, 0, 0, 0,        50,  0, 0, R(10), 7.5f },
             { true, IN, NOR, 1, Sine, 1000, 0, 0, 0,        75,  0, 0, L(10), 6 },
             { true, IN, NOR, 1, Sine, 1000, 0, 0, 0,        100, 0, 0, R(10), 5 },
             OFFROW, OFFROW, OFFROW, OFFROW }} },
        // eight taps on the triplet-8th grid across 3 beats, alternating sides
        { "Triplet Stairs (new)", 7.5f, 10.0f, true, 7,
          {{ { true, IN, NOR, 1, Sine, 1500, 0, 2.5f, 3, 11.1f, 0, 0, L(8), 10 },
             { true, IN, NOR, 1, Sine, 1500, 0, 0, 0,    22.2f, 0, 0, R(8), 9 },
             { true, IN, NOR, 1, Sine, 1500, 0, 0, 0,    33.3f, 0, 0, L(6), 8 },
             { true, IN, NOR, 1, Sine, 1500, 0, 0, 0,    44.4f, 0, 0, R(6), 7 },
             { true, IN, NOR, 1, Sine, 1500, 0, 0, 0,    55.6f, 0, 0, L(4), 6 },
             { true, IN, NOR, 1, Sine, 1500, 0, 0, 0,    66.7f, 0, 0, R(4), 5 },
             { true, IN, NOR, 1, Sine, 1500, 0, 0, 0,    77.8f, 0, 0, L(2), 4 },
             { true, IN, NOR, 1, Sine, 1500, 0, 0, 0,    88.9f, 0, 0, R(2), 3 } }} },
        // Holdsworth-style lead: two short wide doublers + a slow 1/4 and 1/4. pair behind
        { "Wide Lead + Rhythmic Tail (new)", 8.5f, 8.5f, true, 5,
          {{ { true, IN, NOR, 1, Sine, 22,  0, 0, 0,  100, 3.5f, 2,   L(10), 8 },
             { true, IN, NOR, 2, Sine, 31,  0, 0, 0,  100, 4.0f, 2,   R(10), 8 },
             OFFROW, OFFROW,
             { true, IN, NOR, 5, Sine, 500, 0, 3.5f, 4, 100, 3.6f, 2, L(10), 5 },
             { true, IN, NOR, 6, Sine, 750, 0, 3.5f, 3.5f, 100, 4.2f, 2, R(10), 5 },
             OFFROW, OFFROW }} },
    };
    return list;
}

// Convert a printed row to engine parameters (feedback/level x10, group head 0-based).
inline BandParams toBand (const Row& r, int bandIndex)
{
    BandParams b;
    b.on = r.on;
    b.input = r.input;
    b.rev = r.rev;
    b.head = (r.group <= 0 || r.group - 1 == bandIndex) ? -1 : r.group - 1;
    b.wave = r.wave;
    b.timeMs = r.time; b.lcf = r.lcf; b.hcf = r.hcf;
    b.fb = r.fb * 10.0f; b.tap = r.tap;
    b.speed = r.speed; b.depth = r.depth;
    b.pan = r.pan; b.level = r.level * 10.0f;
    return b;
}

inline Params toParams (const Preset& pr)
{
    Params p;
    for (int i = 0; i < kBands; ++i) p.b[(size_t) i] = toBand (pr.rows[(size_t) i], i);
    p.effectLevel = pr.effectLevel; p.directLevel = pr.directLevel;
    p.sync = pr.sync; p.length = pr.length;
    return p;
}
} // namespace eld
