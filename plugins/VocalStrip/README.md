# Vocal Strip

![Vocal Strip](../../docs/vocal-strip.png)

An all-in-one vocal channel for a lead or backing vocal that has already been
edited and pitch-corrected (in Melodyne, for example). Vocal Strip does not do
any pitch correction.

Choose the **mic**, the **voice** and the **style** to get a starting setup,
then adjust it by ear. In a later stage, **Learn** will listen to the take and
fine-tune that setup.

The plug-in is being built in stages. Each stage gives you a plug-in you can use.

| Stage | Contents | Status |
|---|---|---|
| 1 | Input, mic correction, HPF, gate, Comp 1 (peak), EQ, de-esser, Comp 2 (level), output; Mic / Voice / Style setup; presets | **This version** |
| 2 | Learn: play the take once; it sets gate threshold, HPF, EQ moves, de-esser threshold and both compressor thresholds | Planned |
| 3 | Delay (tempo sync, ping-pong, modulation), slapback, series / parallel FX routing, ducking | Planned |
| 4 | Reverb (plate / room) | Planned |
| 5 | Exciter and doubler (mono to stereo) | Planned |

## Signal flow

```
Input (mono, or a stereo track folded to mono)
  -> Input trim -> Mic correction -> High-pass filter -> Gate
  -> Comp 1 (fast, catches peaks, parallel mix)
  -> EQ (Body shelf, Low-Mid, Mid, Presence, Air shelf)
  -> De-esser (split band or wideband, with Listen)
  -> Comp 2 (slow, levels phrases, parallel mix)
  -> Output trim -> stereo out (identical L/R until the stage 5 doubler)
  [stage 5]  -> Exciter -> Doubler (mono -> stereo)
  [stage 3/4] -> FX: Delay + Slapback + Reverb, series or parallel, ducked by the dry vocal
```

**Mono and stereo.** The plug-in works on a mono track or on a stereo track. On a
stereo track, both sides are summed to mono at the input, so it behaves the same
either way. The output is stereo. Until the doubler and effects are added, the
left and right outputs are identical.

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

The factory presets are the six Voice x Style combinations, plus Init.

## Modules and parameters (stage 1)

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
| Output | Output (+/-18 dB) | |

There are gain-reduction meters for the Gate, Comp 1, De-esser and Comp 2.

All processing has zero latency.

## Testing the DSP without a DAW

`tests/dsp_test.cpp` checks each module offline (filter gains, gate range and
hysteresis, compressor gain, parallel mix, de-esser split/wide/listen, setup values
in range, CPU cost). It is not part of the plug-in build:

```
cd plugins/VocalStrip/tests
g++ -std=c++17 -O2 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test
```

## Plans for later stages

**Stage 2: Learn.** Press Learn and play about 15 seconds of the vocal. Learn uses
the Mic / Voice / Style setup as its starting point and only adjusts within
limits around it:
- Input trim, so the take sits at a nominal level
- Gate threshold, set between the noise floor in the gaps and the quietest phrases
- HPF frequency, from the energy below the voice's fundamental
- Two or three EQ moves, from the long-term spectrum compared with a target curve for the chosen voice and style, plus narrow resonance cuts
- De-esser threshold, from how often and how high the sibilant band spikes
- Comp 1 threshold from the peak-to-average ratio; Comp 2 threshold from the phrase-to-phrase loudness range

Undo restores the previous settings. A detail panel explains each decision (the
same approach as Acoustic Conditioner).

**Stage 3: Delay and routing.** Main delay with host tempo sync (straight, dotted
and triplet), ping-pong, modulation, feedback and filters. A separate slapback
delay (80-140 ms, no feedback) can run at the same time. A **Series / Parallel**
switch and a **Delay to Reverb** blend in series mode. **Ducking**, where the dry
vocal turns the effects down, works in both modes. The delay code comes from the
Echo Bank and Cross Delay work in this repo.

**Stage 4: Reverb.** A plate and a room suited to vocals, with pre-delay and
damping, starting from Echo Bank's reverb code.

**Stage 5: Exciter and doubler.** A harmonic exciter (the Acoustic Conditioner
design, retuned for vocals). A doubler that turns the mono signal into stereo
using two short modulated delays with slight pitch and timing drift, plus Width
and a mono-compatibility check.
