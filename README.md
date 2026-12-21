# SOMNOLENT

<p align="center">
  <img src="docs/screenshots/boot.png" width="320" alt="SOMNOLENT boot screen: a crescent moon drawn as one green arc and its echoes, fainter and closer together as they slide away; SOMNOLENT, and under it 202 &amp; 606">
  <img src="docs/screenshots/home.png" width="320" alt="HOME: four lanes A, B, C and the 606, each a row of short bars at the pitch of their notes, the steps playing green, lane A in a box; CUTOFF A, CUTOFF B, CUTOFF C, DENSITY">
</p>
<p align="center">
  <img src="docs/screenshots/pattern.png" width="320" alt="PATTERN B: the generated acid line, short bars at their pitch, the step playing green; DENSITY, GLIDE, ACCENT, RANGE">
  <img src="docs/screenshots/dubfx.png" width="320" alt="DUB FX: an echo and its repeats, the reverb as a cloud of grains, the desk showing which tracks are thrown to the echo and the reverb, the dub loop; TIME 1/8 D, FEEDBACK, TONE, REVERB">
</p>

> [!WARNING]
> Tested on a real FM-1, but use at your own risk.

SOMNOLENT is an **acid dub machine** for the **M‑VAVE FM‑1**: three monosynths in the manner of the **MC‑202**, a
drum machine in the manner of the **TR‑606**, and a **dub desk** with a tape echo and a reverb. Slow, hypnotic,
somnolent acid. Nobody programs a note: the machine plays itself, and you play the machine.

- **Patterns that write themselves**: each track makes up its own pattern from a seed and four knobs (DENSITY, GLIDE,
  ACCENT, RANGE; for the drums DENSITY, OFFBEAT, ACCENT, VARY). **ARP** again: a new one, on the next loop. **MUTATE**
  changes a step now and then; hold **SAVE** to lock them.
- **Three voices, A, B, C**, one note at a time each: saw, pulse and noise, a SUB, a resonant 4‑pole filter, an ADSR,
  an LFO, slides and accents. A deep bass, a squelchy acid line, soft PWM chords.
- **Always in key**: 48 scales, the key on the GLO page (press a key). Change them while it plays.
- **Every track its own LENGTH, RATE and SHIFT**: the loops drift apart and come back. SWING.
- **FILL and THIN** on one knob: right, ghost notes, octave jumps, slides, ratchets, snare rolls, tom runs, a crash;
  left, fewer notes (never none). The middle: the patterns exactly as they were.
- **A level for each track** (HOME again).
- **The keys are a dub desk**: throw any track into the **tape echo** or the **reverb** while a key is held, mute
  tracks and let their echoes ring, **FREEZE**, **RUNAWAY**, **DIVE**, **DROP**, the **SIREN**, the tape at **HALF** or
  **DOUBLE** speed, a **reverb snare**. **LATCH** on SEL. **REC** records your moves into a two-bar loop, snapped to
  the beat, for as long as you like, and plays them back by itself.
- **SAVE keeps** the patterns you like (in memory); **BACK** brings them back after you have wandered off.
- **Nothing is saved**: every session starts somewhere new.
- **MIDI out**: A, B, C on channels 1, 2, 3, the drums on 10. **Dinghy inside**: MIDI clock sync, USB audio, FM‑1
  Mirror.

[Read the operator manual](docs/OPERATOR-MANUAL.md) · [Credits and licenses](LICENSING.md) · [Changelog](CHANGELOG.md)

**Version 0.0.6** builds as `somnolent_0.0.6.fwsc` (on the `build` branch; a tagged release: `somnolent-0.0.6.fwsc`).
The host tests and the sound check pass.

## Build

SOMNOLENT builds like [Dinghy](https://github.com/zvenson/dinghy), the platform it is written on: Python 3 with
Pillow, the JieLi toolchain (`tools/get_toolchain.sh`) and three files of the JieLi AC79 SDK, then `sh build.sh`
(macOS: through Docker). `sh tests/run_host.sh` runs SOMNOLENT on your computer: the screens as PNG, the sound as WAV;
`python3 tests/sound_check.py` checks that it plays, that every note is in the scale, that FILL comes back to the same
patterns, KEEP and BACK, the dub loop, the throws, FREEZE, the mutes, the octaves, the reverb snare, the siren fading
out, the worst case and the silence after. Every push to `main` builds the package
on GitHub and leaves it on the `build` branch. A release is a pull request that raises the version and adds to the
changelog: merging it tags it and publishes the release.

## Credits

SOMNOLENT is written on [Dinghy](https://github.com/zvenson/dinghy) by zvenson (its platform, MIDI clock sync, MIDI,
mirror and backup kit), which carries the [Felucca](https://github.com/hugelton/Felucca) and
[SLOOP](https://github.com/isod89/sloop-fm1) platform work. Its look, scales and limiter come from
[PALME](https://github.com/jaak-stjaaques/Palme) and [SCANLINE](https://github.com/jaak-stjaaques/Scanline), its reverb from
[REMANENCE](https://github.com/jaak-stjaaques/Remanence). The screen
type is [Inter](https://github.com/rsms/inter). The MC‑202 and the TR‑606 are Roland's; SOMNOLENT copies none of their
circuits or recordings, and is not made or endorsed by Roland.

The firmware is distributed under [GPL-3.0-only](LICENSE). The [full credits](LICENSING.md) keep the upstream notices
and list the separately licensed assets.
