# Changelog

## 0.0.6

- The boot page says what SOMNOLENT is, under its name: **202 & 606**, like the other classic-series firmwares.
- New screenshots and Firmware Hub card.

## 0.0.5

- **HOME again: LEVELS**, a fader for each track (A, B, C, 606) with its meter; before the sends, as on a desk.
- **PRESETS: FILL and THIN.** From the middle (NORMAL), right adds fills, left takes notes out (THIN), never all of
  them: each voice keeps the first note of its loop, the 606 its kick and its one. Back to the middle: the patterns as
  they were. 10 % a click: five clicks all the way.
- **REC stays on** until REC is pressed again (it stopped by itself after two bars). The loop plays while recording;
  a key under your hand is never overruled by it.
- **GLOBAL 2**: **MIDI OUT** (on, off) and **WIDTH** (how far apart B and C sit) in place of SWEEP and FILL, which
  have their own encoders.
- HOME: no "STOPPED" in the header; the little lines beside the track letters gone.
- BEAT 606: no extra dots behind the grid.
- The **cymbal** quieter (about 7 dB).
- The sound check: THIN all the way (fewer notes, never none, the kick stays); FILL back to the middle.

## 0.0.4

- **TONE** (DUB FX) now shapes the **reverb** as well as the echo: down, both deep and muffled; up, both bright.
- **REVERB SNARE** much quieter (about 14 dB): it now sits just under the drums instead of over everything.
- The sound check: TONE darkens the reverb's tail.

## 0.0.3

- **The reverb** of REMANENCE, TELLURION and VERBATIM in place of the spring: the REVERB throws (C4 .. F4), the REVERB
  knob (its size) on DUB FX, a cloud of grains in the picture, **R** for a reverb throw on the desk.
- **REVERB SNARE** (G4) in place of SPRING KICK: a 606 snare thrown all the way into the reverb, the dub snare that
  blooms and fades. It can be recorded in the dub loop.
- **The SIREN fades out completely** once let go (it went on playing, very quietly, after the first use). The same fix
  for every fade on the desk (mutes, sends, DROP, RUNAWAY, DIVE): each now goes all the way.
- **OCT− / OCT+: each voice on its own**: they move the selected voice (A, B or C) an octave down or up; HOME shows a
  moved voice's octave under its letter.
- The boot screen: only the moon, the name and the version (no line under the name), on GitHub too.
- The sound check: the octaves, the reverb snare, the siren fading to silence.

## 0.0.2

SAVE and REC get real jobs.

- **SAVE, a tap: KEEP.** The four patterns as they are (seeds, PATTERN knobs, mutations) kept in memory; the key **D#4**
  (**BACK**) brings them back, each track at its next loop. **Hold SAVE: LOCK** (it was a tap).
- **REC: the dub loop.** Two bars of your moves on the desk (throws, mutes, KICK, FREEZE, RUNAWAY, DIVE, SIREN, DROP,
  HALF, DOUBLE, the SWEEP and the FILL) recorded, then played back every two bars while you play on top. The moves you
  switch on snap to the nearest 1/16 of the swung grid, each at least a 1/16 long; the knobs are recorded as turned.
  REC again: two more bars on top; hold REC: clear. On the DUB FX page, the loop and its playhead.
- The sound check: KEEP and BACK, and the dub loop repeating a recorded move.

## 0.0.1

The first SOMNOLENT, on Dinghy (taken from PALME 0.0.2's platform and look): an acid dub machine. See
[the operator manual](docs/OPERATOR-MANUAL.md).

- **Three voices, A, B, C** in the manner of the MC‑202: band‑limited saw and pulse, noise, a SUB an octave down, a
  resonant 4‑pole filter, one ADSR for the amp and the filter (ENV MOD), an LFO to the pitch, the pulse width or the
  cutoff; slides and accents. Monophonic each, never stealing from the others.
- **The 606** in the manner of the TR‑606: kick, snare, two toms, cymbal, open and closed hat (the closed one chokes
  the open one), its levels, decays and tunings.
- **Pattern generators** (ARP): from a seed and DENSITY, GLIDE, ACCENT, RANGE (the drums: DENSITY, OFFBEAT, ACCENT,
  VARY); ARP again: a new pattern on the next loop, hold ARP: all four. **MUTATE**; **SAVE: LOCK**.
- **LENGTH** (1–32), **RATE** (1/4 to 1/32, triplets), **SHIFT** for each track; **SWING**; 48 **scales** and the KEY
  (the keys on GLO), changed while it plays.
- **FILL** on PRESETS: fills gathered at the end of each loop, never written into the patterns.
- **SWEEP** on ALGORITHM: the three filters together.
- **The dub desk** on the keys: echo and spring throws for each track, mutes that keep their echoes, KICK the spring,
  FREEZE, RUNAWAY, DIVE, SIREN, DROP, HALF and DOUBLE speed, NEW patterns; **LATCH** on SEL.
- **The tape echo** (TIME on the beat, bending in pitch as it changes; FEEDBACK, TONE; a little wow) and **the
  spring**; SENDS for each track.
- **MIDI out**: A, B, C on channels 1–3, the drums on 10.
- Nothing is saved: new patterns and lightly shaken sounds at every power‑on.
- The classic look, a green of its own; the moon of echoes at boot; the operator manual; the Firmware Hub card.
- The sound check: silence before PLAY, every track heard, every note in the scale (three scales), FILL and back, the
  echo after STOP, FREEZE, MUTE, the worst case under the ceiling, the silence after.
