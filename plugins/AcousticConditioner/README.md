# Acoustic Conditioner

![Acoustic Conditioner](../../docs/acoustic-conditioner.png)

A channel-strip for recorded acoustic guitar (piezo DI, mic, or both), modelled on the
*workflow* of high-end acoustic DI preamps: clean up the low end, notch the problem
frequency, shape with a musical 5-band EQ, even out with a one-knob compressor.
It adds two dynamic "tamers" aimed at the classic problems that make acoustics hard to mix.
It is an original design; it does not copy any product's circuit or sound.

Mono or stereo. Stereo channels are processed identically with linked dynamics,
so an XY pair keeps its image.

## Signal flow

Input → Polarity → Source Voicing → Low Cut → Notch → Boom Tamer → Quack Tamer → EQ → Saturation → Exciter → Hi Cut → Compressor → Blend → Output

## Controls

**Source** (top strip). Pick what you recorded, and a corrective voicing is applied
before everything else, so the rest of the controls start from a fixed-up sound.
- **Neutral**: no correction (the default, so older sessions sound unchanged).
- **Piezo DI** (under-saddle): adds body around 110–220 Hz, softens quack (~1.2 kHz) and zing (~6 kHz).
- **Magnetic DI** (soundhole pickup): trims boom (~100 Hz) and honk (~500 Hz),
  restores attack (~3.5 kHz) and sparkle (9 kHz+).
- **Condenser Mic** (about 12" off the 12th fret): clears room/proximity rumble and low-mid mud
  (~220 Hz), eases condenser edge (~2.8 kHz), adds a touch of clarity and air.
- **Voicing**: how strongly the correction applies (0–100%). Double-click for 100%.

The voicings are typical-case starting points; every guitar, pickup, mic and room differs.
Switching source during playback glides smoothly (no clicks).

**Input & Clean-up**
- **Input**: trim (±18 dB). Sets how hard the compressor works.
- **Polarity**: flips the phase. Use when blending with a mic track that sounds thin together.
- **Low Cut**: 24 dB/oct high-pass, 20–400 Hz. In a full band mix, 80–150 Hz is typical.
- **Hi Cut**: 12 dB/oct low-pass. Fully right = off. Takes the zing off piezo pickups.
- **Notch / Depth / Width**: a narrow cut for one stubborn ringing or feedback frequency (50–500 Hz).
  Sweep with Depth up to find it, then back the depth off.

**Tamers** (dynamic, they only act when needed; meters show the cut)
- **Boom Tamer**: catches individual low notes that bloom off the body resonance and pulls them back.
  **Boom Freq** sets where (80–400 Hz).
- **Quack Tamer**: softens the honky, plasticky pick attack of under-saddle pickups.
  **Quack Freq** sets where (600 Hz–3 kHz).

  They listen for a note that jumps above that band's own running average, so they react
  to the problem notes and leave steady tone to the EQ. Start around 30–50%.

**EQ**: Bass (shelf 100 Hz), Low-Mid (250 Hz), Mid (sweepable 200 Hz–5 kHz with Q),
Presence (3.5 kHz), Treble (shelf 8 kHz), Air (shelf 14 kHz, boost only). ±12 dB.

**Saturation**
- **Drive**: adds harmonic colour and density. Output level is compensated, so it stays
  roughly level as you turn it up. 15–30% is subtle glue; past 50% is obvious grit.
- **Character**
  - *Tape*: symmetric (odd-harmonic) saturation with a small low "head bump" and soft top.
  - *Tube*: asymmetric saturation that adds the warm 2nd harmonic, with a slightly smoother top.

**Exciter** (like the exciter block on multi-effects units)
- **Tune**: where the treble excitement starts (1.5–10 kHz). Lower = more presence/bite,
  higher = more shimmer and air.
- **Treble**: generates new upper harmonics above Tune and gently lifts that range.
  Makes a dull or piezo-flat guitar crisp without the harshness of a big treble EQ boost.
- **Bass**: creates harmonics from the lows (below ~110 Hz) so the guitar sounds full on small
  speakers without adding real low-end mud to the mix.

Both stages use anti-aliased waveshaping and add no latency.

**Dynamics & Output**
- **Comp**: one-knob compressor. Turning up lowers the threshold and raises the ratio
  (1.5:1 to 4:1) with automatic makeup gain.
- **Blend**: dry/wet for parallel processing.
- **Output**: ±18 dB.

Double-click any knob to reset it.

## Factory presets

Init (Flat) · Piezo DI - Mix Ready · Strummed Rhythm Bed · Fingerpicked Feature ·
Mic'd Dreadnought - Tame Boom · Singer-Songwriter Upfront · Live - Feedback Fighter ·
Lap Steel / Resonator Smooth · Vintage Tube Warmth · Studio Sheen (Tape + Exciter) ·
Condenser 12in @ 12th - Natural · Condenser - Strummed in Dense Mix ·
Condenser - Fingerstyle Intimate · Magnetic Soundhole - Acoustic Tone

Presets made for a particular source also set the Source mode.

## Blending a DI and a mic

Put one instance on the DI track (Piezo or Magnetic) and one on the mic track
(Condenser Mic). Check the blend in mono; if the low end gets thinner when both are up,
flip **Polarity** on one of them.

They are starting points. Every guitar and pickup is different, so adjust Boom/Quack Freq by ear.

## Quick recipe for a busy mix

1. Low Cut up until the guitar stops muddying the bass (often 100–140 Hz for strummed parts).
2. Low-Mid down 2–4 dB.
3. Boom Tamer ~40%, sweep Boom Freq to where the boomy notes live.
4. If it's a piezo: Quack Tamer ~50%, Hi Cut ~12–14 kHz.
5. Presence +2, Air +2–3, or Exciter Treble 30–50% (Tune ~4–5 kHz) for sparkle that cuts through.
6. A little Saturation (Tape ~20%) to glue it together.
7. Comp ~40–50% for an even strum.
