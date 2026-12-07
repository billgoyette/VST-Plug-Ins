// PrepCore.h -- Harmony Prep processing core (framework-free, offline).
//
// Takes a lead vocal and a harmony made from it by pitch-shifting in Melodyne
// (already on the right notes), and rebuilds the harmony so it sounds sung,
// ready for revoicing in ReSing:
//   * clean note-by-note intervals (no spikes or wobble at note changes),
//   * pitch movement taken from the lead (natural scoops and vibrato),
//     tamed dips, smooth glides,
//   * the lead's tone (formants lifted slightly with the interval), with the
//     harmony's own sound only where it sings and the lead doesn't,
//   * humanized: slow timing offsets, pitch drift, reduced vibrato,
//     natural jitter / shimmer,
//   * breaths turned down.
// Analysis and synthesis use the WORLD vocoder (M. Morise, modified BSD).
//
// Kept free of JUCE so it can be tested from the command line (tests/).

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace hprep
{
enum class Scale { Major = 0, Minor, Dorian, Mixolydian, MajorPentatonic, MinorPentatonic, Blues, Chromatic };
constexpr int kNumScales = 8;
const char* scaleName (Scale s);
const char* noteName (int pitchClass);
bool inScale (int pitchClass, int root, Scale s);

enum class SnapMode { Off = 0, Semitone, Key };

struct Settings
{
    // Pitch
    double transitionMs  = 70.0;   // glide time between harmony notes
    double vibratoKeep   = 0.7;    // share of the lead's vibrato kept (0..1.5)
    double driftCents    = 3.0;    // slow random pitch wander (std, cents)
    double dipSt         = 1.5;    // dips deeper than this are reined in (0 = off)
    SnapMode snap        = SnapMode::Key;

    // Key (root -1 = detect from the lead)
    int   keyRoot        = -1;
    Scale scale          = Scale::Major;

    // Timing
    double loosenessMs   = 8.0;    // std of the slow timing offset
    double lateMs        = 6.0;    // average offset (+ = behind the beat)
    uint32_t variation   = 1;      // random pattern; use a different one per harmony track

    // Voice
    bool   leadVoice     = true;   // false = keep the harmony's own tone everywhere
    double formantPerSt  = 0.006;  // vowel-shape lift per semitone of interval
    double smoothing     = 1.0;    // anti-swirl smoothing amount (0..2)
    double air           = 0.8;    // breathiness kept in the vowels (0.3..1.2)
    double breathDb      = -8.0;   // level change for breaths / long unvoiced sounds
    double jitterCents   = 6.0;    // natural fast pitch irregularity
    double shimmerDb     = 0.4;    // natural fast level irregularity
    double originalBlend = 0.0;    // 0..1: mix of the original harmony (time-aligned)

    double outputDb      = 0.0;
};

// Cached pitch analysis of one track (the slow part), reusable when only the
// settings change.
struct PitchTrack
{
    std::vector<double> f0;   // Hz per 5 ms frame, 0 = unvoiced
    int fs = 0;
    int64_t numSamples = 0;
    bool valid() const { return fs > 0 && ! f0.empty(); }
};

struct Progress
{
    std::function<void (double, const std::string&)> report; // 0..1, stage
    const std::atomic<bool>* cancel = nullptr;
    bool cancelled() const { return cancel != nullptr && cancel->load(); }
    void operator() (double p, const std::string& what) const { if (report) report (p, what); }
};

struct Result
{
    std::vector<float> audio;     // same length as the input
    int keyRoot = -1;             // key used
    Scale scale = Scale::Major;
    bool keyWasDetected = false;
    bool ok = false;
    std::string message;
};

// Pitch analysis (Harvest + StoneMask), split into chunks across threads.
// Fills `track`. Returns false if cancelled.
bool analysePitch (const float* x, int64_t n, int fs, PitchTrack& track, const Progress& progress, int threads);

// Key detection from a pitch track (Krumhansl-Schmuckler, major / minor).
void detectKey (const PitchTrack& lead, int& root, Scale& scale, double& confidence);

// Full render. leadPitch / harmPitch must come from analysePitch on the same audio.
Result render (const float* lead, const float* harm, int64_t n, int fs,
               const PitchTrack& leadPitch, const PitchTrack& harmPitch,
               const Settings& settings, const Progress& progress, int threads);

} // namespace hprep
