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

Input → Polarity → Low Cut → Notch → Boom Tamer → Quack Tamer → EQ → Hi Cut → Compressor → Blend → Output

## Controls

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

**Dynamics & Output**
- **Comp**: one-knob compressor. Turning up lowers the threshold and raises the ratio
  (1.5:1 to 4:1) with automatic makeup gain.
- **Blend**: dry/wet for parallel processing.
- **Output**: ±18 dB.

Double-click any knob to reset it.

## Factory presets

Init (Flat) · Piezo DI - Mix Ready · Strummed Rhythm Bed · Fingerpicked Feature ·
Mic'd Dreadnought - Tame Boom · Singer-Songwriter Upfront · Live - Feedback Fighter ·
Lap Steel / Resonator Smooth

They are starting points. Every guitar and pickup is different, so adjust Boom/Quack Freq by ear.

## Quick recipe for a busy mix

1. Low Cut up until the guitar stops muddying the bass (often 100–140 Hz for strummed parts).
2. Low-Mid down 2–4 dB.
3. Boom Tamer ~40%, sweep Boom Freq to where the boomy notes live.
4. If it's a piezo: Quack Tamer ~50%, Hi Cut ~12–14 kHz.
5. Presence +2, Air +2–3 for sparkle that cuts through.
6. Comp ~40–50% for an even strum.
