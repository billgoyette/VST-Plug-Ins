# Four Line Delay

![Four Line Delay](../../docs/four-line-delay.png)

Two series delay paths, left and right, with a cross-feed between the first stages.
Every delay time is a note division locked to the host tempo.

```
In L ─► L1 ──┬────────────► L2 ─► out L
             └─ cross ─┐
                       ╳
             ┌─ cross ─┘
In R ─► R1 ──┴────────────► R2 ─► out R
```

Example: left 1/4 then 1/8., right 1/8. then 1/4. At 120 BPM the left echoes come at
500 ms and 875 ms and the right at 375 ms and 875 ms, so the two sides interlock and then
land together.

## Controls

**Left path / Right path:** two delays each, in series.
- **Time:** note division, from 1/32 to 1/1 including dotted (.) and triplet (T) values,
  synced to host tempo. The actual ms is shown underneath. Changes glide rather than click.
- **Feedback:** 0–95 %, how much that delay repeats itself.
- **Level:** how much of that delay you hear on its side.

**Cross Feed:** after the first delay on each side, bleeds that echo into the *other* side's
second delay (L1 → R2 and R1 → L2). 0 % = two independent paths; 100 % = each second delay
gets an even blend of both sides. Cross-feed is feed-forward (no loop between the sides), so it
can't make the delay run away.

**Type:** the character of every repeat. It's applied inside each feedback loop, so it builds
up with each regeneration.
- **Analog:** bucket-brigade style. Each repeat is darker (≈3 kHz low-pass) and softly
  saturated, with a slight clock wobble.
- **Digital:** clean, full-range repeats.
- **Tape:** softer top (≈6.5 kHz), warm asymmetric saturation, wow & flutter with slow drift,
  and a small low-end "head bump" on the output.

**Modulation:** Depth (up to ±3 ms) and Rate (0.1–5 Hz) on all four delays, each at a
different phase. Depth 0 = off. Analog and Tape have a little built-in movement even at 0.

**Mix:** dry stays full up to 50 %, wet stays full from 50 % (100 % = wet only).

The display at the top draws the echo pattern (left above, right below) over a beat grid
from the host tempo. Mono-in/stereo-out, mono/mono and stereo tracks are supported.

## Factory presets

Init - L 1/4 > 1/8. | R 1/8. > 1/4 · Tape Echo Stack · Digital Ping Ladder · Analog Dotted Wash ·
Triplet Spread · Slap + Long Tape · Sixteenth Shimmer · Lead Space · Dub Tape Spiral
