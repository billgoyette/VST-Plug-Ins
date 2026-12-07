# Harmony Prep

![Harmony Prep](../../docs/harmony-prep.png)

Makes a harmony that was made by pitch-shifting the lead in Melodyne sound
**sung** before you send it to ReSing (or another revoicing tool). It cleans
up the problems that pitch-shifting leaves behind:

- **Note changes:** removes the spikes and wobble at note changes. The lead's
  scoops and dips were sung for other notes; the harmony gets clean glides instead.
- **Pitch movement:** takes the lead's natural vibrato and scoops, moves them
  up or down to the harmony note, and reins in dips and onset or release falls.
  Each note sits a whole number of semitones from the lead and stays in the key.
- **Tone:** uses the lead's clean tone, with the vowel shape raised slightly
  for higher notes the way a real singer's is. Melodyne's processing artifacts
  are dropped. Where the harmony sings and the lead doesn't, it uses the
  harmony's own sound.
- **Feel:** adds slow timing offsets, slight pitch drift, reduced vibrato and
  tiny natural irregularities, so it no longer moves in exact sync with the lead.
- **Breaths:** turns breaths and long "s"/"sh" sounds down, because backing
  vocals sit back.

It assumes the harmony is already on the right notes. Harmony Prep cleans
those notes up; it doesn't choose them.

## How to use it

1. Put **Harmony Prep** on the harmony track.
2. Route the **lead vocal** to Harmony Prep's **sidechain** input. The
   **LEAD (SIDECHAIN)** light turns green when it is getting signal.
3. Click **CAPTURE** and play the song, or the part with this harmony. Click
   **STOP CAPTURE**.
4. Click **PROCESS**. Analysing a whole song takes a minute or two. After
   that, changing settings and processing again is faster, because the pitch
   analysis is reused.
5. Play the song. **PREPPED** plays the new harmony in time; **ORIGINAL** plays
   the original for A/B.
6. Click **EXPORT...** to write a WAV file that starts at the beginning of the
   song. Place it at bar 1 and send it to ReSing. You can also bounce the track.

Put a separate Harmony Prep on each harmony track, and click **NEW** for
**Variation** on each one so the parts don't move together.

If you change a setting after processing, *Settings changed: press PROCESS*
appears. **Output** and **Original / Prepped** take effect immediately,
without processing again.

The captured and prepped audio are saved with the session, in a cache folder
(`%APPDATA%\Harmony Prep\Cache` on Windows). **CLEAR** removes this plug-in's
copy.

## Controls

The defaults are the settings that were chosen by ear on real Melodyne harmonies.

| Section | Control | Default | What it does |
|---|---|---|---|
| Pitch | Transition | 70 ms | Glide time between harmony notes |
| | Vibrato | 70% | How much of the lead's vibrato is kept |
| | Drift | 3 ct | Slow random pitch wander |
| | Dip Control | 1.5 st | Dips deeper than this are reined in (0 = off) |
| | Note Snap | Key | Key: whole semitones from the lead, kept in the key. Semitone: whole semitones only. Off: as measured |
| Key | Key, Scale | Auto, Major | Auto detects the key from the lead (shown at the top right) |
| Timing | Looseness | 8 ms | How far the timing wanders (about ±15 ms at 8) |
| | Push / Lay Back | 6 ms late | Average offset; late sits behind the beat |
| | Variation | 1 | Random pattern for timing and drift. **NEW** picks another |
| Voice | Source | Lead | Lead: the lead's clean tone. Own: the harmony's own tone |
| | Formant Lift | 0.60%/st | Vowel-shape rise per semitone of interval |
| | Smoothing | 100% | Anti-swirl smoothing |
| | Air | 80% | Breathiness kept in the vowels; higher sounds less robotic |
| | Breath Level | -8 dB | Breaths and long unvoiced sounds |
| | Jitter | 6 ct | Tiny fast pitch irregularity |
| | Shimmer | 0.4 dB | Tiny fast level irregularity |
| | Orig Blend | 0% | Mixes in some of the original harmony, time-shifted to match |
| Output | Output | 0 dB | Level of the prepped harmony (playback and export) |

## Under the hood

Analysis and resynthesis use the [WORLD vocoder](https://github.com/mmorise/World)
by Masanori Morise (modified BSD licence, included in `ThirdParty/World`). The
song is split into chunks at silences and processed on up to three threads.
The processing core (`Source/PrepCore.*`) does not use JUCE.
`tests/prep_cli.cpp` runs it on WAV files from the command line:

```
g++ -std=c++17 -O2 -ISource -IThirdParty/World/src Source/PrepCore.cpp tests/prep_cli.cpp \
    ThirdParty/World/src/*.cpp -o prep_cli -pthread
./prep_cli lead.wav harmony.wav prepped.wav [variation] [key root 0-11, or -1 for auto] [scale 0-7]
```

Limits: up to 10 minutes per capture. The capture must stay at the session's
sample rate; if the rate changes, capture again.
