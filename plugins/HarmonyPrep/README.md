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
6. Get the prepped harmony onto a track for ReSing:
   - **DRAG TO TRACK:** drag from the tile onto an empty track and drop it at
     the very start of the song (bar 1). The file starts at the song start, so
     it lines up. Then open **ReSing in ARA mode** on that clip.
   - **EXPORT...:** writes the same WAV to a place you choose.

   ReSing has to be on its own clip like this. In ARA mode, ReSing reads the
   clip on the track directly, not the output of plug-ins before it. So
   putting ReSing after Harmony Prep on the same track would revoice the
   original harmony.

   Dragged files are kept in `Documents\Harmony Prep\Exports`, so CLEAR never
   breaks a clip that uses one. Delete old ones there when you're done with a song.

Put a separate Harmony Prep on each harmony track, and click **NEW** for
**Variation** on each one so the parts don't move together.

If you change a setting after processing, *Settings changed: press PROCESS*
appears. **Output** and **Original / Prepped** take effect immediately,
without processing again.

The captured and prepped audio are saved with the session, in a cache folder
(`%APPDATA%\Harmony Prep\Cache` on Windows). **CLEAR** removes this plug-in's
copy.

## Presets

The **PRESET** menu has harmony styles to try quickly. If audio has been
captured, picking a preset processes again straight away, so you can step
through them and listen. Every preset starts from the defaults and changes only
what makes it different. Presets leave **Key**, **Scale**, **Note Snap** and
**Variation** alone, because those belong to the song and the track.

| Preset | What it's for |
|---|---|
| Natural Backing (default) | The settings chosen by ear: about ±15 ms, slightly late, 70% vibrato |
| Tight - Double-Track Stack | Stacks and doubles that should almost lock: ±5 ms, little drift, less vibrato, quicker glides |
| Tight - Pop Harmony | Polished pop harmony: tight, slightly behind |
| Tight - Locked to Lead | As close to the lead as possible while still sounding sung |
| Loose - Relaxed Backing | A bit freer than the default |
| Loose - Live Band | Like singers around a mic: ±25 ms, more drift and jitter |
| Loose - Gang Vocal | Very loose and wide: big drift, full vibrato, more air |
| Feel - Laid-Back Country | Clearly behind the beat (+14 ms), gentle glides |
| Feel - Pushed Rock | Slightly ahead of the beat, tighter vibrato, quieter breaths |
| Feel - Smooth Ballad | Long legato glides, more vibrato, extra smoothing |
| Tone - Straight Tone (little vibrato) | Steady, choir-like notes (25% vibrato) |
| Tone - Breathy & Soft | More air in the vowels, breaths only slightly down |
| Tone - Extra Human (least robotic) | Most air, jitter and shimmer, plus 20% of the original blended in |
| Tone - Keep Harmony's Own Voice | Uses the harmony's own tone (Source: Own) |
| Part - High Harmony (above lead) | More formant lift and air for parts well above the lead |
| Part - Low Harmony (below lead) | Less formant lift, less vibrato, quieter breaths for parts below the lead |
| Fix - Problem Track (max cleanup) | Strongest dip control and smoothing, for tracks with bad artifacts |
| Subtle - Light Touch | Minimal change: tight timing, the lead's full vibrato, gentle cleanup |

**Trying ideas in bulk:** put the same preset on each harmony track, but give
each track its own **Variation** (click **NEW**). Then the random timing and
drift differ between the parts. If a part sounds too close to another one,
pick a new Variation; if the style is wrong, change the preset.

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
