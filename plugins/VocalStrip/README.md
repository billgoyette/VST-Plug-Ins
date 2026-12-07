# Vocal Strip

![Vocal Strip](../../docs/vocal-strip.png)

An all-in-one vocal channel for a lead or backing vocal that has already been
edited and pitch-corrected (in Melodyne, for example). Vocal Strip does not do
any pitch correction.

Choose the **mic**, the **voice** and the **style** to get a starting setup, then
press **Learn** and play the vocal: it listens to the take and fine-tunes that setup.
Adjust by ear from there.

The plug-in is being built in stages. Each stage gives you a plug-in you can use.

| Stage | Contents | Status |
|---|---|---|
| 1 | Input, mic correction, HPF, gate, Comp 1 (peak), EQ, de-esser, Comp 2 (level), output; Mic / Voice / Style setup; presets | Done (1.0) |
| 2 | Learn: play the take once; it sets Input, HPF, gate, EQ moves, de-esser, both compressor thresholds and Output | **Done (1.2)** |
| 3 | Delay (tempo sync, ping-pong, modulation), slapback, series / parallel FX routing, ducking | **Done (1.1)** |
| 4 | Reverb (plate / room / hall) | **Done (1.1)** |
| 5 | Exciter and doubler (mono to stereo), mono check | **Done (1.1)** |

### What's new in 1.2
- **Learn** (see below): press LEARN, play about 15 seconds of the vocal, and it fits
  the setup to your take. **WHY?** shows what it measured and why it chose each setting.
  **UNDO** puts everything back.

### What's new in 1.1
- **Compact layout.** Smaller knobs; the whole strip is now 1180 x 564 (was 1040 x 908).
  **Drag the corner** to make the window bigger or smaller (60-160%). The size is saved
  with the session.
- **Exciter, Doubler, Delay, Slapback, Reverb** and **FX Routing** (series / parallel, ducking).
- Each effect section has an **ON** switch in its title bar. Its controls stay adjustable
  while it's off and are shown faded. The gate's ON switch moved to its title bar too.
- **Mono** button in Output, to check the doubler and effects in mono.
- The factory presets now include a starting slapback / delay / reverb for each style.
  The Voice and Style buttons still only change the processing, never the effects.

## Signal flow

```
Input (mono, or a stereo track folded to mono)
  -> Input trim -> Mic correction -> High-pass filter -> Gate
  -> Comp 1 (fast, catches peaks, parallel mix)
  -> EQ (Body shelf, Low-Mid, Mid, Presence, Air shelf)
  -> De-esser (split band or wideband, with Listen)
  -> Comp 2 (slow, levels phrases, parallel mix)
  -> Exciter
  -> dry:  vocal in the centre + Doubler (two drifting copies, panned by Width)
  -> FX:   Delay + Slapback + Reverb, fed from the vocal
           Parallel: each effect hears the vocal
           Series:   the reverb hears the vocal and the echoes (DLY>REV sets the blend)
           Ducking turns the FX return down while you sing
  -> (dry + FX) -> Output trim -> Mono check -> stereo out
```

**Mono and stereo.** The plug-in works on a mono track or on a stereo track. On a
stereo track, both sides are summed to mono at the input, so it behaves the same
either way. The output is stereo; with the doubler and effects off, left and right
are identical. On a mono-out track the stereo result is folded to mono.

**De-ess Listen** plays only the de-esser's band, so the doubler and effects are muted
while it's on.

## Setup: Mic, Voice, Style

### Mic (a correction curve, always active)
The mic choice applies a fixed corrective EQ curve before the high-pass filter,
in the same way as the Source setting in Acoustic Conditioner. The **Correction**
slider sets how much of the curve is used (0-100%). The mic choice does not
change any knobs.

| Mic | Low shelf | Peak 1 | Peak 2 | Peak 3 | High shelf | Why |
|---|---|---|---|---|---|---|
| Neutral | - | - | - | - | - | Flat |
| SM58 (dynamic) | 120 Hz -1.5 dB | 300 Hz Q1.0 -1.0 | 2.5 kHz Q1.0 0 | 5 kHz Q1.2 -1.5 | 10 kHz +3.0 | Tames proximity bass and the presence bump; adds the air it lacks |
| SM7 (large dynamic) | 100 Hz -1.0 | 250 Hz Q1.0 -1.0 | 3.5 kHz Q0.9 +2.5 | 6.5 kHz Q1.5 +1.0 | 10 kHz +3.5 | A dark mic: opens up presence and top |
| Medium condenser | 100 Hz -1.0 | 250 Hz Q1.0 -0.5 | 3 kHz Q1.5 -1.0 | 7 kHz Q2.0 -1.0 | 12 kHz +1.0 | Small edge and sibilance trim |
| Large-diaphragm condenser | 100 Hz -2.0 | 300 Hz Q1.0 -2.0 | 3 kHz Q2.0 -1.0 | 7.5 kHz Q2.0 -1.5 | 12 kHz +0.5 | Cuts proximity boom and mud; softens the typical LDC sibilance peak |

### Voice and Style (load a starting setup when clicked)
Clicking a **Voice** or **Style** button loads starting values into the HPF, EQ,
de-esser and both compressors. Your current settings are kept for **Undo**.
These buttons change the knobs only when you click them. Host automation and
reloading a session do not change your settings.

Voice sets the frequencies:

| | Male | Female |
|---|---|---|
| HPF | 90 Hz | 120 Hz |
| Body shelf | 150 Hz | 220 Hz |
| Low-Mid (mud) | 300 Hz, -2 dB | 400 Hz, -1.5 dB |
| Mid (nasal) | 1.0 kHz | 1.3 kHz |
| Presence | 3.5 kHz | 4.5 kHz |
| Air shelf | 12 kHz | 14 kHz |
| De-esser | 6.0 kHz | 7.5 kHz |

Style sets the gains and the dynamics:

| | Rock | Country | Folk |
|---|---|---|---|
| Body | 0 | 0 | +1 dB |
| Low-Mid (added to voice) | -1 dB | 0 | 0 |
| Mid | -1 dB | 0 | 0 |
| Presence | +3 dB | +2.5 dB | +1.5 dB |
| Air | +2 dB | +3 dB | +2 dB |
| Comp 1 thr / ratio / attack / release / mix | -14 dB / 6:1 / 1.5 ms / 50 ms / 100% | -12 / 4:1 / 3 / 70 / 100% | -10 / 3:1 / 5 / 80 / 70% |
| Comp 2 thr / ratio / attack / release / mix | -22 dB / 3:1 / 10 ms / 150 ms / 100% | -20 / 2.5:1 / 20 / 200 / 100% | -18 / 2:1 / 25 / 250 / 100% |
| De-esser threshold / range | -30 dB / 8 dB | -28 / 8 | -26 / 6 |

The compressor thresholds assume a vocal that peaks around -10 to -6 dBFS. If
your take is much quieter or louder, adjust **Input** first. Learn (stage 2)
will do this automatically.

The factory presets are the six Voice x Style combinations, plus Init. Each preset also
loads a starting set of effects for its style:

| | Rock | Country | Folk |
|---|---|---|---|
| Slapback | 95 ms, 18% | 120 ms, 22% | off |
| Delay | off | 1/4, 25% feedback, Hi Cut 4 kHz, 15% | off |
| Reverb | Plate 1.2 s, 20 ms pre-delay, 14% | Plate 1.6 s, 30 ms, 15% | Room 1.4 s, 15 ms, 20% |
| Duck | 0 | 4 dB | 0 |

## Modules and parameters

| Module | Controls | Notes |
|---|---|---|
| Input | Input (+/-18 dB) | |
| Mic | Mic (5 choices), Correction (0-100%) | See the table above |
| HPF | Freq (20-300 Hz), Slope (12 / 24 dB/oct) | Butterworth |
| Gate | On, Threshold (-80 to -10 dB), Range (0-60 dB), Hold (0-500 ms), Release (10-1000 ms) | Comes after the HPF, so rumble doesn't hold it open. Opens 4 dB above where it closes, so it doesn't flutter. Attack is 1 ms. Default range is 18 dB, not full mute |
| Comp 1 (peak) | Threshold, Ratio, Attack, Release, Gain, Mix | Peak detector, 6 dB soft knee, automatic makeup gain. Mix blends compressed and uncompressed signal (parallel compression) |
| EQ | Body (low shelf 60-400 Hz), Low-Mid (peak 150-1000 Hz, Q), Mid (peak 400-3000 Hz, Q), Presence (peak 1.5-8 kHz, Q), Air (high shelf 6-16 kHz) | All +/-12 dB |
| De-esser | Freq (3-12 kHz), Threshold, Range (0-20 dB), Mode (Split / Wide), Listen | Split mode turns down only the band above Freq. Wide turns down the whole signal. Listen plays only what the de-esser is reacting to |
| Comp 2 (level) | Threshold, Ratio, Attack, Release, Gain, Mix | RMS detector (smoother, for evening out phrases), soft knee, automatic makeup gain, parallel Mix |
| Exciter | ON, Tune (2-10 kHz), Amount | Drives the band above Tune to create new upper harmonics and adds only those back (anti-aliased waveshaper), plus a small shelf. Amount 0 is transparent |
| Doubler | ON, Time (5-40 ms), Detune (0-25 cents), Width, Level | Two copies of the vocal at Time and Time x 1.37, each drifting slowly in pitch and timing (two slow sines per side, depth set so the peak drift equals Detune). Band-limited 150 Hz-8 kHz so they sit behind the lead. Width pans them from the centre to hard left / right |
| Output | Output (+/-18 dB), Mono | Mono folds the output to mono, to check the doubler and effects |
| Delay | ON, Sync, Time, Feedback, Ping-pong, Mod, Lo Cut, Hi Cut, Level | Sync: Free, 1/2, 1/4 dot, 1/4, 1/4 trip, 1/8 dot, 1/8, 1/8 trip, 1/16 at the host tempo (120 BPM if the host doesn't send one). Time is used when Sync is Free (20-2000 ms). The title bar shows the tempo and the delay time. Lo / Hi Cut are in the feedback loop, so each repeat gets thinner and darker. Ping-pong bounces the repeats L, R, L... Mod is a slow tape-like wobble. Feedback up to 95% with a soft limiter in the loop |
| Slapback | ON, Time (40-200 ms), Level | A single echo, band-limited 120 Hz-6.5 kHz |
| Reverb | ON, Type (Plate / Room / Hall), Decay (0.2-6 s), Pre-delay (0-150 ms), Tone, Level | 8-line feedback delay network adapted from Echo Bank. Input high-passed at 180 Hz so the tail doesn't muddy the vocal. Tone is the damping (lower is darker) |
| FX Routing | Routing (Parallel / Series), DLY>REV, Duck | Series: DLY>REV is how much of what the reverb hears is the echoes (100% = only the echoes). Duck (0-18 dB) turns the delay, slap and reverb down while the vocal is above about -45 dBFS (full amount from -20 dBFS); 5 ms attack, 250 ms release, so the effects come up in the gaps |

The effect levels are returns added to the full dry vocal, so the plug-in is used as an
insert on the vocal track.

There are gain-reduction meters for the Gate, Comp 1, De-esser, Comp 2 and Ducking.

Switching an effect off fades it out (its tail is cut); switching it back on starts clean.

All processing has zero latency. The effects add about 1-1.5% of one CPU core at 48 kHz.

## Testing the DSP without a DAW

`tests/dsp_test.cpp` checks each module offline (filter gains, gate range and
hysteresis, compressor gain, parallel mix, de-esser split/wide/listen, setup and
preset values in range, delay timing / feedback / ping-pong / tempo sync, slapback,
reverb decay times, doubler width and low end, exciter harmonics, ducking, series
routing, mono check, CPU cost). It is not part of the plug-in build:

```
cd plugins/VocalStrip/tests
g++ -std=c++17 -O2 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test
```

## Learn

Press **LEARN**, then play the vocal track through Vocal Strip. Learn listens until it has
heard **15 seconds of singing** (gaps between phrases are recorded too, and help; a stopped
transport is ignored). The progress bar shows how far it has got; press **STOP** to cancel.
If it can't get 15 seconds within 90 seconds, it uses what it has if that's at least
6 seconds of singing. The analysis runs in the background and takes about a second.

Learn starts from the **Voice / Style setup** and only adjusts within limits around it. If
no Voice has been chosen, it picks Male or Female from the pitch; if no Style has been chosen,
it uses Country. The mic correction is taken into account but not changed, and **the effects
are never touched**.

| Step | What it measures | What it sets |
|---|---|---|
| Pitch | YIN pitch track: middle of the range and the lowest notes (5th percentile) | Voice, if not chosen (165 Hz and up = Female) |
| Level | Loudest peaks (99.5th percentile, so one stray pop doesn't count) | **Input**, so peaks sit near -8 dBFS |
| High-pass | Rumble below 60 Hz against the body of the voice | **HPF** raised for rumble, but always under 0.85 x the lowest note |
| Gate | Noise in the gaps vs the quietest singing | **Gate** on with a threshold between them (range 18 dB, or 24 dB for noisy gaps). Left **off** if there are no gaps, the gaps are already very quiet, or noise and singing are within 12 dB of each other (a gate would chop words) |
| Resonances | Narrow peaks that stay put in at least half the singing frames (sung notes move, a room or mic resonance doesn't) | 150-1000 Hz: **Low-Mid** cut there (2-6 dB, narrow Q). 1-3.5 kHz: **Mid** cut |
| Tone | Long-term spectrum vs a natural vocal curve for the voice | Corrections to **Body, Low-Mid, Mid, Presence, Air**, up to about +/-3 dB, **added on top of the Style's EQ** so the style's character is kept |
| Comp 1 | Peak-to-average ratio of the singing | **Threshold** so it catches the top 5-10 dB of the peaks |
| De-esser | Frames whose energy is mostly above 4.5 kHz and whose top end rises above the vowels' | **Freq** a little under where the sibilance peaks, **Threshold** between the vowels' top end and the sibilant peaks. With little sibilance, the threshold stays above the vowels |
| Comp 2 | Loudness of 0.4 s windows: average and loud-to-quiet range | **Threshold** 3-8 dB under the average, more for a wider range |
| Output | The take played through the whole learned strip | **Output**, so peaks sit near -6 dBFS |

The compressor and de-esser thresholds are measured on the signal those modules will really
see: Learn runs the take through the plug-in's own mic correction, HPF, gate, Comp 1 and EQ
with the learned settings first.

**WHY?** opens the report from the last Learn (it's saved with the session). **UNDO** puts
every setting back to how it was before the last Learn or Voice / Style click.

`tests/learn_test.cpp` checks Learn offline on synthetic vocal takes (male and female,
noisy and clean, with and without gaps, sibilance and a room resonance):

```
cd plugins/VocalStrip/tests
g++ -std=c++17 -O2 -I../Source learn_test.cpp -o learn_test && ./learn_test
```
