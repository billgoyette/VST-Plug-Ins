# Echo Bank

![Echo Bank](../../docs/echo-bank.png)

30 delay models in two banks of 15, plus 15 reverbs, following the layout of the
Line 6 DL4 MkII. Not affiliated with Line 6. The model names here are descriptive, and the
algorithms are original approximations of each model's character, close but not copies.
The Tweak/Tweez assignments follow the DL4 MkII owner's manual.

## Controls

**Delay:** Time (20 ms–4 s) or **Sync** to a subdivision (1/8T … 1/2.), **Repeats**
(the top of the knob runs away into self-oscillation, bounded), **Tweak**, **Tweez**
(their jobs change per model; the labels and read-outs update) and **Mix**.

**Second delay time:** on Criss-Cross, Dual Delay and Stereo, Tweak sets the second delay.
With **Sync** on it selects a note value too (1/16, 1/16., 1/8T, 1/8, 1/8., 1/4T, 1/4, 1/4.,
1/2T, 1/2, 1/2.), shown with its time in ms. Example: left 1/4 and right 1/8. for the classic
interlocking stereo echo.

**Reverb:** type (15 + Off), **Decay**, a per-type **Tweak** (predelay, mod depth, pitch
pair, springs, intensity or condition), **Reverb Mix**, and **Routing**: reverb before the
delay, parallel, or delay before the reverb.

## MkII bank

| Echo Bank | DL4 MkII model | Tweak | Tweez |
|---|---|---|---|
| Vintage Digital | Vintage Digital | bit depth & sample rate | mod depth |
| Criss-Cross | Crisscross | delay B time (note value when synced) | crossfeed |
| Euclidean | Euclidean | step fill (1–8) | rotate |
| Dual Delay | Dual Delay | right time (note value when synced) | right repeats |
| Pitch Echo | Pitch Echo | interval (−13…+13) | cents |
| ADT | ADT | saturation | mod depth (Repeats = wow & flutter; Time spans 0–200 ms) |
| Ducked | Ducked | threshold | attack/release speed |
| Harmony | Harmony | key (A…G#) | interval mode |
| Reverb Echo | Heliosphere | reverb mix & decay | mod depth |
| Transistor Tape | Transistor | headroom | treble |
| Space Tape | Cosmos | head combination | wow/flutter & darker tone |
| Multi Pass | Multi Pass | tap pattern (8) | Delay / Echo |
| Modded Analog | Adriatic | mod rate | mod depth (up to 1.8 s) |
| Big Analog | Elephant Man | mod depth | Chorus / Vibrato (up to 500 ms) |
| Glitch | Glitch | octaves | slice feedback / drift / shuffle |

## Legacy bank

| Echo Bank | DL4 Legacy model | Tweak | Tweez |
|---|---|---|---|
| Digital | Digital | bass | treble |
| Digital Mod | Digital w/ Mod | mod rate | mod depth |
| Drum Echo | Echo Platter | wow & flutter | drive |
| Stereo | Stereo | right time (% of left; note value when synced) | right repeats |
| Ping Pong | Ping Pong | time offset | spread |
| Reverse | Reverse | mod rate | mod depth |
| Dynamic | Dynamic | threshold | ducking |
| Auto-Vol | Auto-Vol | mod depth | swell time |
| Tube Echo | Tube Echo | wow & flutter | drive |
| Tape Echo | Tape Echo | bass | treble |
| Multi-Head | Multi-Head | heads 1/2 | heads 3/4 |
| Sweep | Sweep | sweep rate | sweep depth |
| Analog | Analog | bass | treble |
| Analog Mod | Analog w/ Mod | mod rate | mod depth |
| Lo Res | Lo Res Delay | tone | resolution |

## Reverbs

| Echo Bank | DL4 MkII reverb | Tweak |
|---|---|---|
| Room | Room | predelay |
| Searchlight | Searchlights | mod amount (with an octave shimmer) |
| Particle | Particle Verb | condition (how broken-up the tail is) |
| Double Tank | Double Tank | mod depth |
| Octo | Octo | intensity (octave up/down shimmer) |
| Tile | Tile | predelay |
| Ducking | Ducking | predelay |
| Pitch Plate | Plateaux | pitch pair (8 semitone pairs) |
| Cave | Cave | predelay |
| Plate | Plate | predelay |
| Mod Plate | Ganymede | mod depth |
| Chamber | Chamber | predelay |
| Spring | Hot Springs | number of springs (1–3) |
| Hall | Hall | predelay |
| Glitz | Glitz | mod depth |

The shimmer reverbs (Searchlight, Octo, Pitch Plate, Glitz) are tuned so they always decay;
their tails are shorter than the plain ones.

Notes: Harmony follows the pitch you play (it detects the note, then harmonises in the
chosen key), so it works best on single notes. The looper isn't included.
Mono-in/stereo-out, mono/mono and stereo tracks are supported.

## Factory presets

26 presets covering every MkII model, the main Legacy models, and reverb combinations
(e.g. *Drum Echo + Spring*, *Octo Shimmer Pad*, *Searchlight Swell*).
