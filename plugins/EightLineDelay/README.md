# Eight Line Delay

![Eight Line Delay](../../docs/eight-line-delay.png)

An eight-band multi-tap delay modelled on the *structure* of the Yamaha UD-Stomp, the
pedal Allan Holdsworth co-designed and later moved onto the Magicstomp. It isn't a copy
of Yamaha's code, but its controls work the way the UD-Stomp manual describes, so patches
from its patch list can be entered directly.

## How it works

There are eight **bands**. Each band either runs its **own line** (a delay with its own time,
loop filters and feedback) or is a **tap on another band's line**.

- **Line (group):** "Own line", or "Line N" to make this band a tap on band N's line. The head
  band owns the line's *time, input, low/high cut and feedback*. Every band on the line reads it
  at **Tap** % of that time, with its own modulation, phase, pan and level. Feedback is taken
  from the end (100 %) of the line, so a grouped line repeats its whole pattern.
  Example: one 2-second line with eight taps at different percentages is a rhythmic sequence.
- **Input (connect):** "IN" takes the plug-in input; "Band N" feeds the line from band N's
  output instead, so bands can run in **series** (chains, cascades, even loops).
- **Low Cut / High Cut:** in the loop, so they shape the first echo and every repeat.
  0 = off, 10 = 1 kHz (the manual's scale).
- **Feedback:** 0–100. 100 repeats (nearly) forever.
- **Phase:** Reverse flips that band's polarity.
- **Speed / Depth / Mod Wave:** per-band delay-time modulation (sine, triangle, saw up/down).
  The manual doesn't give units for these: here Speed 0–10 maps to roughly 0.05–9 Hz
  (exponential) and Depth 0–10 to ±0–4 ms.
- **Pan:** L10 … C … R10. **Level:** 0–100 (100 = as loud as the input).

**Pattern & Levels**
- **Tempo Sync** + **Pattern Length:** every time in the patch is scaled so the longest line
  equals the chosen note length (1/32 … 4 bars) at the host tempo. Tap percentages and ratios
  stay the same, so the rhythm locks to your song. Changes glide (about 50 ms).
- **Effect Level:** how much input goes into the lines (0–10). **Direct Level:** dry signal (0–10).

The **rhythm display** at the top draws the echo pattern of the current settings (left channel
above the line, right below) over a beat grid from the host tempo. The band tabs summarise
each band.

Mono-in/stereo-out, mono/mono and stereo tracks are supported. Lines are fed the mono sum,
which is how the original worked.

## Factory presets

**Transcribed from the UD-Stomp patch list** (Yamaha owner's manual). Feedback and level are
printed there on a 0–10 scale and are entered here ×10.
- Rhythm Delay 1: an 800 ms line with a tap at 25.4 % on the left plus a centre 800 ms line, both regenerating
- Rhythm Delay 2: one 1800 ms line, 8 taps spreading out (the rhythm slows), fading
- Rhythm Delay 3: one 1600 ms line, 8 taps bunching up (the rhythm speeds up), fading
- Rhythm Delay 4: a series cascade, IN → 10 ms chorus → 270 ms → 100/121/150/211/234 ms bands, panned L/R
- Ritardando: a short filtered line with 6 widening taps, regenerating
- AH Chorus 1 · AH Stereo Enhanced Lead Solo 1 · AH Vintage Echo 1: patches by Allan Holdsworth

The rhythmic patches have Tempo Sync on, with a length chosen so they sit near their original
timing at 120 BPM. Turn Sync off to hear the exact printed times. The patch list's tables were
read with an automated PDF reader that matches each table to its name by position, so a
transcription could be off. Check the manual if one sounds wrong.

**New designs in the same style:** Init - Single Echo · Dotted Eighth + Quarter · Ping-Pong
Multi-Tap · Triplet Stairs · Wide Lead + Rhythmic Tail.

Rhythm Delay 5, the dotted-8th sequence, and the multi-tap/ping-pong patches from the original
list aren't included yet, because their tables couldn't be read reliably. If you have their
values they're quick to add in `Source/EightLinePresets.h`.
