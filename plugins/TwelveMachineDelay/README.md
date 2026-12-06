# Twelve Machine Delay

![Twelve Machine Delay](../../docs/twelve-machine-delay.png)

Twelve delay machines behind one generic set of controls, inspired by the layout of
twelve-machine delay pedals such as the Strymon TimeLine. Not affiliated with Strymon. The
algorithms are original approximations of each machine's character, close but not exact.

## Controls

| Knob | Normally | Changes to |
|---|---|---|
| **Time** | 60–2500 ms (Lo-Fi from 2 ms) | Bucket: 40–400 ms (single) / 80–800 ms (double) |
| **Sync** + division | Locks Time to the host tempo (1/32 … 1/1, dotted, triplets) | |
| **Repeats** | Feedback amount | |
| **Mix** | Dry stays full to 50 %, wet stays full from 50 % | |
| **Filter** | 0 = flat; turning up darkens repeats; past ~60 % also thins the lows | Tape: **Tape Age** · Bucket: **Cutoff** · Filter: LFO filter **Center** |
| **Grit** | Saturation that builds with each repeat | Tape: **Bias** · Bucket: **Bucket Loss** |
| **Speed / Depth** | Delay-time modulation (0.1–8 Hz, up to ±4 ms) | Tape: **Wow Rate / Wow & Flutter** · Filter: **LFO Speed / Depth** |
| **Param 1 / Param 2** | Machine-specific (labels change on the panel) | see below |

## Machines

| Machine | What it does | Param 1 | Param 2 |
|---|---|---|---|
| Digital | Clean studio delay | Smear (diffusion) | Low Cut |
| Dual | Delay A (left) and B (right) | B Time (25–200 % of A) | Routing: series / parallel |
| Pattern | Rhythmic multi-tap patterns on a beat of Time | Pattern (8 choices) | Spread |
| Reverse | Backwards repeats | Smooth | Spread |
| Ice | Pitch-shifted repeats that climb with each pass | Interval (−12 … +24 semitones) | Ice Blend |
| Duck | Repeats duck while you play, bloom when you stop | Sensitivity | Release |
| Swell | Auto volume swell on every note feeding the delay | Rise Time | Dry Swell (swell the dry too) |
| Trem | Tremolo on the repeats | Trem Speed | Trem Depth |
| Filter | LFO-swept resonant filter on the repeats | Resonance | LFO Wave |
| Lo-Fi | Sample-rate/bit crush + radio band-limit | Crush | Vinyl (hiss and crackle) |
| Tape | Tape echo with age, bias, wow and flutter | Tape Speed (normal / fast) | Low End (head bump) |
| Bucket | Bucket-brigade analog | Range (single / double) | Low End |

The screen shows the machine, the actual delay time (and note value when synced), and a
one-line description. Switching machine clears the delay memory so old repeats don't jump
between machines. Mono-in/stereo-out, mono/mono and stereo tracks are supported.

## Factory presets

One per machine, plus *Tape - Dub Spiral* and *Bucket - Long Double Range*.
