# Cross Delay

![Cross Delay](../../docs/cross-delay.png)

Stereo dual delay with cross-feedback, tempo-synced. Two delay lines, A and B, each
regenerate themselves (**Feedback**) *and each other* (**Cross**), so the repeats morph
between the two times instead of decaying through one fixed rhythm.

Built from Bill's Moises Studio design.

## How it works

```
delayedA = read(bufA, timeA + modA)          delayedB = read(bufB, timeB + modB)
nodeA    = damping(sat(hp150(delayedA)))     nodeB    = damping(sat(hp150(delayedB)))
bufA[w]  = feedL + nodeA*fb + nodeB*cross    bufB[w]  = feedR + nodeB*fb + nodeA*cross
wetL     = nodeA*panL_A + nodeB*panL_B       wetR     = nodeA*panR_A + nodeB*panR_B
out      = in*dry + wet*wetGain              (clamped to ±1)
```

- In the loop: fixed 150 Hz one-pole high-pass → tanh saturation normalised to unity gain
  (Dirt adds harmonics, not level) → one-pole low-pass (Damping).
- **Stability clamp:** if Feedback + Cross exceeds 0.92, both are scaled down so the total
  loop gain is 0.92. Every block in the loop has gain ≤ 1, so the delay always dies away
  and can't run away into self-oscillation. The panel shows the loop gain and says
  **LIMITED** when the clamp is active.
- Linear interpolation; delay times are clamped to at least 4 samples.

## Controls

| Section | Control | Range | Default | Notes |
|---|---|---|---|---|
| Delay A / B | Tempo Sync | on/off | on | On: note division from host tempo. Off: Time in ms |
| | Division | 1/32 … 1/1 | A 1/4, B 1/8. | 1/32, 1/16, 1/16., 1/8, 1/8., 1/4, 1/4., 1/2, 1/2., 1/1 |
| | Time | 1–4000 ms | A 500, B 375 | Used when Sync is off |
| Feedback | Feedback | 0–0.9 | 0.35 | Each line regenerating itself |
| | Cross | 0–0.9 | 0.30 | Each line regenerating the other |
| Modulation | Depth | 0–100% | 25% | Up to ±2.5 ms; sine on A, cosine on B (90° apart) |
| | Rate | 0.1–5 Hz | 0.8 Hz | |
| Tone | Dirt | 0–100% | 25% | In-loop saturation (drive 1–4.5) |
| | Damping | 0–100% | 40% | In-loop low-pass, 18 kHz (0%) down to 1.1 kHz (100%) |
| Output | Width | 0–100% | 85% | Drives both input feed and output panning. 100% = full L/R separation; 0% = mono, centred |
| | Mix | 0–100% | 40% | Dry stays full up to 50%, wet stays full from 50% |

Delay time is read from the host tempo every block and glides (one-pole smoothing), so
tempo changes and division switches slide rather than click. Big jumps give a quick
tape-style pitch swoop. Each delay shows its actual current time under the division,
and the header shows the host tempo (120 BPM is used if the host doesn't send one).

Mono-in/stereo-out and mono/mono tracks are supported as well as stereo.

## Factory presets

Init - Morphing Quarter / Dotted Eighth · Dotted Wash · Ping-Pong Cross · Slapback Pair ·
Dark Dub · Shimmer Drift · Dotted Sixteenth Skitter · Long Ambient Swell · Gritty Tape Echo
