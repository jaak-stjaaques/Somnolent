# SOMNOLENT operator manual

## The idea in one minute

<p align="center"><img src="screenshots/boot.png" width="320" alt="The boot screen: a crescent moon drawn as one green arc and its echoes, fainter and closer together as they slide away; SOMNOLENT in spaced capitals, and under it 202 &amp; 606"></p>

SOMNOLENT is a small **acid dub machine**: three little monosynths in the manner of the **Roland MC‑202**, a drum
machine in the manner of the **TR‑606**, and a **dub desk** with a tape echo and a reverb. Slow, hypnotic,
"somnolent acid", as the people who play three or four of these boxes at once call it.

- **Nobody programs a note.** Each track **makes up its own pattern** and plays it over and over, changing a step now
  and then. You shape the patterns with four knobs (how busy, how much they slide, accent, wander) and ask for a new
  one whenever you like.
- **Three voices, A, B and C**, one note at a time each: A a deep bass, B the squelchy acid line, C soft chords of
  pulse up high. **The 606** plays the drums.
- **Always in key**: the three voices play the notes of one **scale** in one **key** (GLO). Change either while they
  play: they follow at once.
- **Different lengths and speeds**: each track has its own **LENGTH** and **RATE**, so the loops drift apart and come
  back together, and the music never quite repeats.
- **FILL and THIN**: one knob (**PRESETS**) for all four tracks. To the right, **FILL**: ghost notes, octave jumps,
  rolls, a crash. To the left, **THIN**: notes taken out (never all of them). Back to the middle, the patterns are
  exactly as they were. Five clicks take it all the way.
- **The keys are a dub desk**: hold a key to **throw** a track into the echo or the reverb, the way dub engineers do,
  mute tracks and let their echoes ring, **FREEZE** the echo, let it **RUN AWAY**, **DIVE** the whole mix, sound the
  **SIREN**. **REC** records two bars of your moves and plays them back by itself, snapped to the beat: a second pair of
  hands on the desk.
- **SAVE keeps** the patterns you are hearing (in memory only); the key **D#4** brings them back after you have
  wandered off.
- **Nothing is saved.** Switch it on, it plays something new; switch it off, it is gone.

```
  GENERATE (each track: a seed and four knobs) ─► the pattern ─► FILL ─► LENGTH, RATE, SHIFT, SWING
       │                                                                        │
       ▼                                                                        ▼
  A, B, C: saw / pulse / noise + SUB ─► 4-pole filter (RESO, ENV MOD) ─► ADSR      606: 7 drums
       │                                                                        │
       └───────────────► THE DUB DESK: MUTE, SEND, THROW (echo, reverb), DROP ◄──┘
                              │                 │
                       TAPE ECHO ─────► REVERB   SIREN
                              └──► DIVE ─► LIMITER ─► out
```

## The first minute

1. Switch it on and press **PLAY**. The four tracks start, in A minor, at 116 BPM.
2. Hold the second white key from the left (**G3**): track **B** goes into the **echo** while you hold it. Let go: the
   echoes ring on and fade. That is a dub throw.
3. Turn **PRESETS** right: **FILL**, the tracks get busier near the end of their loops. Turn it left past the middle:
   **THIN**, they play less. Back to the middle: as they were.
4. Turn **SELECT** to choose a track, press **ARP**, and press **ARP** again: a **new pattern** for that track, from
   its next loop.
5. Press **GLO** and press a key on the keyboard: the whole machine moves to that **key**.
6. Press the third black key (**A#3**): **C** is muted, its echoes ring on. Press it again: it comes back.
7. Press **REC** and play some throws and mutes, as long as you like; press **REC** again. The machine plays your moves
   back every two bars. Hold **REC** to clear them.

## The buttons

| Button | What it does |
| --- | --- |
| **HOME** | The four tracks. CUTOFF A, CUTOFF B, CUTOFF C, the 606's DENSITY. **HOME again: LEVELS** of A, B, C, 606. |
| **EDIT** | **VOICE** (A, B, C): WAVE, PW, SUB, RESO. The 606: **LEVELS** of KICK, SNARE, TOMS, HATS. |
| **ENV** | **ENVELOPE**: ATTACK, DECAY, SUSTAIN, RELEASE. The 606: **DECAYS** of KICK, SNARE, OPEN HAT, CYMBAL. |
| **LFO** | **LFO**: RATE, DEPTH, TO, ENV MOD. The 606: **TUNING** of KICK, SNARE, TOMS, HATS. |
| **ARP** | **PATTERN** (the 606: **BEAT**): the generator. DENSITY, GLIDE, ACCENT, RANGE (the 606: DENSITY, OFFBEAT, ACCENT, VARY). **ARP again: a new pattern** for the track. **Hold ARP: new patterns for all four.** |
| **SEQ** | **LOOP**: LENGTH, RATE, MUTATE, SHIFT. |
| **FX** | **DUB FX**: TIME, FEEDBACK, TONE, REVERB. **FX again: SENDS** of A, B, C, 606. |
| **GLO** | **GLOBAL**: KEY, SCALE, TEMPO, SWING; on this page the keys choose the KEY. **GLO again: GLOBAL 2**: MIDI CH, SYNC, MIDI OUT, WIDTH. |
| **SEL** | **LATCH**: the throw keys stay on when you let go, and go off when pressed again. SEL again: back to holding. |
| **SAVE** | **Tap: KEEP** the four patterns as they are now (in memory: the key D#4 brings them back). **Hold: LOCK**, the patterns stop mutating (hold again: they mutate again). Nothing is ever saved in flash. |
| **PLAY** | Start, stop. **Hold PLAY**: every track back to its first step, together. |
| **REC** | **The dub loop**: your moves on the desk recorded into a two-bar loop for as long as REC is on; **REC again: off**. Played back every two bars. **Hold REC: clear it.** |
| **OCT− / OCT+** | The **selected** voice (A, B or C: SELECT) an octave down or up (−2 .. +2), each on its own. A voice moved shows its octave under its letter on HOME. |

| Encoder | |
| --- | --- |
| **SELECT** | The **track** the pages show: A, B, C or 606. |
| **PRESETS** | **FILL** (right) and **THIN** (left), for the four tracks at once; the middle is NORMAL. 10 % a click. |
| **ALGORITHM** | **SWEEP**: the three voices' filters opened or closed together, the classic acid move. |

Every page that belongs to one track says which in its header (VOICE B, BEAT 606...). Turn **SELECT** on any page to
look at another track.

## HOME

<p align="center">
  <img src="screenshots/home.png" width="320" alt="HOME: four lanes, A, B, C and 6, each a row of short bars, one bar a note, its height the pitch, the 606's lane two rows of dots; the step playing in each lane green; lane A in a box; CUTOFF A 187 HZ, CUTOFF B 133 HZ, CUTOFF C 335 HZ, DENSITY 53%">
  <img src="screenshots/home-fill.png" width="320" alt="HOME with FILL: the same four lanes, lane B in a box, the letter C green because C is thrown to the echo; the footer ECHO C">
</p>

The four tracks, one lane each. In a voice's lane each **note** is a short bar, as high as its pitch; an **accent** is
thicker and brighter, a **slide** a thin line into the note. In the 606's lane the hits are dots. The **step playing
now** is green in each lane, so you can watch the loops drift apart. The track **SELECT** shows has a box around it.
A track's letter turns **green** while it is **thrown** to the echo or the reverb, and grey while it is **muted**; a
voice moved by OCT− / OCT+ shows its octave under its letter.

- **CUTOFF A, B, C**: each voice's filter. Down: dark and round; up: bright and buzzy.
- **DENSITY**: how busy the 606 is (the same knob as on its BEAT page), from a kick alone to hats on every sixteenth.

### HOME again: levels

<p align="center"><img src="screenshots/levels.png" width="320" alt="LEVELS: four tall faders A, B, C, 606, each filled to its level with a white line at the top, a green meter rising in each as the track plays; A 80%, B 80%, C 80%, 606 80%"></p>

**HOME again** shows the **LEVELS**: a fader for each track, **A**, **B**, **C** and **606**, its green meter how loud
the track is now. 80 % is the level SOMNOLENT starts at; up to 100 % a little louder, 0 silent. A track's level
comes before its sends, as on a mixing desk: turned down, it goes less into the echo and the reverb too. HOME again
goes back to the tracks.

## EDIT: the voice

<p align="center">
  <img src="screenshots/voice.png" width="320" alt="VOICE B: one and a half cycles of a sawtooth on top; under it the filter's response, flat then falling, with a resonant peak and a green mark at the cutoff; WAVE SAW, PW 31% (dim), SUB OFF, RESO 80%">
  <img src="screenshots/levels.png" width="320" alt="LEVELS 606: four circles, KICK, SNARE, TOMS, HATS, each as large as its level; KICK 90%, SNARE 62%, TOMS 50%, HATS 56%">
</p>

The picture: the voice's **wave** on top, and under it the **filter**: flat, then falling away, the peak its resonance,
the green mark where the cutoff is now (it moves with the envelope, the LFO and the SWEEP).

- **WAVE**: from **SAW** (the bright buzzy one) through a mix to **PULSE** (hollow), and past it **PULSE + NOISE**.
- **PW**: the pulse's width, 50 % (square) down to 8 % (thin, nasal). The LFO can move it (**PWM**: the chorus‑like
  shimmer of C's chords).
- **SUB**: a square an octave below: weight under the bass.
- **RESO**: the filter's resonance. Up high it sings and squelches: that is acid. All the way it whistles on its own.

**The 606** (SELECT: 606): the **LEVELS** of the KICK, the SNARE, the two TOMS and the HATS (the closed hat, the open
hat and the cymbal together). The circles are as large as the levels.

## ENV: the envelope

<p align="center">
  <img src="screenshots/envelope.png" width="320" alt="ENVELOPE B: the shape of a note held a beat: a quick rise, a fall to a low sustain, a release after GATE OFF; a small dot on the right, the envelope now; ATTACK 1 MS, DECAY 163 MS, SUSTAIN 8%, RELEASE 65 MS">
  <img src="screenshots/decays.png" width="320" alt="DECAYS 606: four falling curves from different heights, KICK, SNARE, OPEN HAT, CYMBAL named top right in the same inks, 2.7 S at the end; KICK 502 MS, SNARE 220 MS, OPEN HAT 598 MS, CYMBAL 1.6 S">
</p>

One envelope a voice, for its loudness and its filter, as on the 202: **ATTACK** (1 ms .. 2.3 s), **DECAY**, **SUSTAIN**,
**RELEASE** (16 ms .. 6 s). The picture: a note held for a while (until GATE OFF) and let go; the dot on the right is the
envelope now. A short DECAY and a low SUSTAIN: plucky acid; a long ATTACK and RELEASE: swells.

**The 606**: how long the **KICK** (70 .. 870 ms), the **SNARE** (60 .. 460 ms), the **OPEN HAT** (70 ms .. 1.3 s) and
the **CYMBAL** (0.2 .. 2.6 s) ring.

## LFO

<p align="center">
  <img src="screenshots/lfo.png" width="320" alt="LFO C: TO PULSE WIDTH; two seconds of a sine wave across the picture, a green dot at its right edge, the LFO now; RATE 2.3 HZ, DEPTH 46%, TO PULSE WIDTH, ENV MOD 39%">
  <img src="screenshots/tuning.png" width="320" alt="TUNING 606: four short bars on a dotted centre line, KICK, SNARE, TOMS, HATS, all at the centre; KICK 0, SNARE 0, TOMS 0, HATS 0">
</p>

- **RATE**: 0.05 to 20 Hz.
- **DEPTH**: 0 is off.
- **TO**: **PITCH** (a vibrato, up to two semitones), **PULSE WIDTH** (PWM: the pulse wave shimmers) or **CUTOFF** (the
  filter opens and closes by itself: a wah).
- **ENV MOD**: how far the envelope opens the filter with each note, up to five octaves. With RESO up, this is the
  "squelch". An **accent** opens it further.

The picture: two seconds of the LFO, the green dot where it is now.

**The 606**: the **TUNING** of the KICK, the SNARE, the TOMS and the HATS, six semitones down or up.

## ARP: the pattern

<p align="center">
  <img src="screenshots/pattern.png" width="320" alt="PATTERN B: SEED 9557, MUTATIONS 0; the pattern large, short bars a note at their pitch, a rest a line at the bottom, the step playing green; DENSITY 66%, GLIDE 48%, ACCENT 48%, RANGE 8 NOTES">
  <img src="screenshots/beat.png" width="320" alt="BEAT 606: SEED 483; a grid of seven rows named CY OH CH HT LT SD BD, a bar a hit, the step playing green; DENSITY 53%, OFFBEAT 53%, ACCENT 46%, VARY 28%">
</p>

There is no arpeggiator: the **ARP** button is the **pattern generator**, the machine's own composer. Each track has a
**seed** (a number); from it and these four knobs comes its pattern. Turn a knob back and you find the same pattern
again.

A voice's pattern is made like an acid line: a **cell of eight steps** from a few notes of the scale (the root most of
all), then repeated with small changes.

- **DENSITY**: how many steps play.
- **GLIDE**: how many notes **slide** into the next, legato, without a new attack: the acid slide.
- **ACCENT**: how many notes are **accented**: louder, and the filter opens further.
- **RANGE**: how far the line wanders in the scale (3 .. 13 notes), and how often it jumps an octave.

**The 606's beat**: **DENSITY** (the kick on the beat, then four on the floor, the snare on two and four, the closed hat
on the eighths, then the sixteenths), **OFFBEAT** (open hats on the off‑beats: the dub skank), **ACCENT**, **VARY**
(extra kicks, toms near the end, a cymbal on the one).

- **ARP again** (on this page): a **new pattern** for the track. While playing it waits for the track's next loop, so it
  comes in on time (ARP glows while one waits).
- **Hold ARP**: new patterns for **all four** tracks.

**MUTATIONS** counts how many times the track changed a step by itself (LOOP: MUTATE). **LOCKED**: SAVE (held) is
holding them; **KEPT**: a tap on SAVE has kept a set of patterns; **BACK AT THE LOOP**: D#4 was pressed, the kept ones
are on their way.

## SEQ: the loop

<p align="center"><img src="screenshots/loop.png" width="320" alt="LOOP B: four rows, A, B, C, 6, two bars across; each row its steps as dashes, a tall mark where its loop starts again, C's marks falling in different places from the others; a green line, the playhead; LENGTH 16 STEPS, RATE 1/16, MUTATE 14%, SHIFT NONE"></p>

The picture: two bars, the four tracks under each other, a tall mark wherever a track's loop **starts again**, the
green line where the music is now. Give the tracks different lengths and rates and you see them drift apart.

- **LENGTH**: 1 to 32 steps. At power‑on A, B and the 606 have 16, C has 12: C comes round every three quarters of a
  bar.
- **RATE**: how long a step is: **1/4**, **1/8**, **1/8 T** (triplet), **1/16**, **1/16 T**, **1/32**. A track at 1/8
  plays its pattern at half speed.
- **MUTATE**: how likely the track changes a step or two at the end of each loop (a note, a slide, a rest; for the
  606, a hat, a snare, a kick). The patterns slowly evolve; **hold SAVE (LOCK)** stops it.
- **SHIFT**: starts the pattern later, 0 to 31 steps: the same pattern, a different groove against the others.

**Hold PLAY** to bring every track back to its first step, all together.

## FX: dub fx and the sends

<p align="center">
  <img src="screenshots/dubfx.png" width="320" alt="DUB FX: ECHO; a tall line and its repeats, shorter and shorter, evenly spaced; under it the reverb as a cloud of grains fading to the right, REVERB; A E R B E R C E R 606 E R, the R after A and the E after B green; at the bottom the dub loop, a green line across with ticks where moves were recorded and a green playhead; TIME 1/8 D, FEEDBACK 56%, TONE 1.5 KHZ, REVERB MEDIUM">
  <img src="screenshots/sends.png" width="320" alt="SENDS: ALWAYS TO THE ECHO; four tall boxes A, B, C, 606, each filled as far as its send; A OFF, B 22%, C 50%, 606 12%">
</p>

**The tape echo**: one sound and its **repeats**, each darker and thinner than the last, with a little tape wow.

- **TIME**: on the beat: **1/16**, **1/8 T**, **1/8**, **1/4 T**, **1/8 D** (dotted: the dub classic), **1/4**,
  **1/4 D**, **1/2**. Turn it while the echoes ring and they **bend in pitch** on their way to the new time, as on a
  real tape echo.
- **FEEDBACK**: how many repeats.
- **TONE**: how dark the **echo and the reverb** are: down, deep and muffled; up, bright and open.
- **REVERB**: the reverb's size, SHORT to LONG (the same reverb as REMANENCE, TELLURION and VERBATIM). It gets the
  **reverb throws**, the **reverb snare** and a little of the echo.

The picture: the repeats as lines, as far apart as TIME and as tall as FEEDBACK leaves them (green: the echo sounding
now), the reverb (a cloud as long as its size, green while it rings), and the desk: each track, **E** green while it
is thrown to the echo, **R** to the reverb, **MUTE**
under a muted one. At the bottom, once you have used REC, the **dub loop**: two bars, a tick for each recorded move,
the green playhead (the whole line green while it records).

**FX again: SENDS.** How much of each track **always** goes to the echo, without a throw. At power‑on: C half, B a
little, the 606 a touch, A (the bass) none: dub keeps the bass dry. The green in a box: a throw on top of it.

## GLO: global

<p align="center">
  <img src="screenshots/global.png" width="320" alt="GLOBAL: a large green A, MINOR, THE THREE VOICES IN IT; twelve keys in a row from A, A green, the notes of A minor white, the others outlined; KEY A, SCALE MINOR, TEMPO 116 BPM, SWING 54%">
  <img src="screenshots/global2.png" width="320" alt="GLOBAL 2: the same picture; MIDI CH OMNI, SYNC AUTO, MIDI OUT ON, WIDTH 50%">
</p>

- **KEY**: the root. **On this page the keys of the keyboard choose it**: press any key.
- **SCALE**: 48 scales, from MINOR and DORIAN (the dub favourites) to the pentatonics, the modes, Japanese, Indian,
  Arabic scales. The patterns are written in **degrees of the scale**, so every voice is always in the scale, and you
  can change it while they play.
- **TEMPO**: 40 to 240 BPM (or a MIDI clock's).
- **SWING**: the off sixteenths come late, 50 % (straight) to 75 %.

**GLO again: GLOBAL 2**: **MIDI CH** (OMNI or 1..16, what SOMNOLENT listens on), **SYNC** (AUTO: a MIDI clock leads
when there is one; INTERNAL: never), **MIDI OUT** (ON: the patterns go out over USB MIDI; OFF: nothing goes out) and
**WIDTH** (how far apart B and C sit, left and right: MONO to wide; A, the bass, and the 606 stay in the middle).

## The dub desk: the keys

Outside GLO the 27 keys don't play notes: they are the **desk**. They glow where they do something and light up while
it is on.

| Key | | Key | |
| --- | --- | --- | --- |
| **F3** | ECHO A | **F#3** | MUTE A |
| **G3** | ECHO B | **G#3** | MUTE B |
| **A3** | ECHO C | **A#3** | MUTE C |
| **B3** | ECHO 606 | **C#4** | MUTE 606 |
| **C4** | REVERB A | **D#4** | **BACK** to the kept patterns |
| | | **F#4** | NEW pattern A |
| **D4** | REVERB B | **G#4** | NEW pattern B |
| **E4** | REVERB C | **A#4** | NEW pattern C |
| **F4** | REVERB 606 | **C#5** | NEW beat 606 |
| **G4** | **SNARE**: a reverb snare | **A4** | **FREEZE** |
| **B4** | **RUNAWAY** | **C5** | **DIVE** |
| **D5** | **SIREN** | **E5** | **DROP** |
| **F5** | **HALF** speed | **G5** | **DOUBLE** speed |

- **ECHO, REVERB**: a **throw**. While you hold the key, that track goes **all the way** into the echo (or the reverb);
  let go and what went in **rings on** and fades. Short throws on single hits are the dub engineer's trick.
- **MUTE**: a press: off, a press: on. The track's dry sound goes, but its **echoes ring on**.
- **SNARE**: a snare hit (the 606's), all of it thrown into the reverb: the dub snare that blooms and fades, sitting
  just under the drums. Its tone and length follow the 606's SNARE settings, REVERB and TONE.
- **FREEZE**: the echo goes round and round with nothing new coming in. Let go and it fades.
- **RUNAWAY**: the echo feeds itself and grows into a roar (the limiter keeps it safe). Let go and it calms down.
- **DIVE**: a high‑pass rises on the whole mix, thinning it out; let go and the bass drops back in.
- **SIREN**: the dub siren, a square sweeping up and down, half of it into the echo. Let go and it fades out completely.
- **DROP**: everything but the kick, while held (their echoes go on).
- **HALF, DOUBLE**: the tape slows down or speeds up while held: the echoes drop an octave or rise one, and slide back.
- **NEW**: a new pattern for that track (at its next loop), without going to the ARP page.
- **BACK**: the patterns a tap on **SAVE** kept, all four, each at its next loop (at once if stopped). Wander with NEW
  and MUTATE as far as you like: BACK is the way home.

**SEL: LATCH.** With LATCH on (SEL lit), a throw key or an effect stays on when you let go, and goes off at the next
press: hands free for the knobs. SEL again: back to holding.

## SAVE: keep and lock

- **Tap SAVE: KEEP.** The four patterns as you hear them now, their seeds, their PATTERN knobs and every step they
  have mutated, are kept in memory (SAVE glows). Tap again to keep the new ones instead. **D#4** brings them back.
  Switched off, they are gone: SOMNOLENT still saves nothing.
- **Hold SAVE: LOCK.** The patterns stop mutating (SAVE lit). Hold again: they mutate again.

## REC: the dub loop

Press **REC** while it plays: **for as long as REC is on** (it blinks), your moves on the desk are recorded into a
loop of **two bars**: the **throws** to the echo
and the reverb, the **mutes**, **SNARE**, **FREEZE**, **RUNAWAY**, **DIVE**, the **SIREN**, **DROP**, **HALF** and
**DOUBLE**, and the **SWEEP** and **FILL / THIN** knob. **Press REC again** to stop recording. The loop **plays them
back every two bars** by itself (REC lit), while you play on top; it plays while you record too, so you hear what you
did two bars ago and can add to it, but a key under your hand is never overruled. NEW and BACK are not recorded.

- **Snapped to the beat.** What you switch on lands on the nearest 1/16 (on the swung grid, as the tracks play): a throw
  pressed a little late still catches the hit it was aimed at, every time round. Each move lasts at least a 1/16, so a
  quick stab still throws something. The SWEEP and the FILL are recorded as you turn them, smoothly.
- **REC again later**: more on top of what is there, again until REC.
- **Hold REC**: the loop is cleared, and what it had switched on goes off (not the mutes).
- PLAY must be running: the loop is two bars from the first beat, so it stays in time with the tracks.

## MIDI

- **Out** (USB): the patterns as they play: A, B and C on channels **1, 2, 3**, the 606 on **10** (General MIDI drums:
  kick 36, snare 38, toms 45 and 50, cymbal 49, open hat 46, closed hat 42). Play other synths with SOMNOLENT's lines.
- MIDI OUT (GLOBAL 2) turns it off.
- **In**: notes from F3 to G5 press the desk's keys. **CC 74**: the SWEEP. **CC 7**: the volume, as usual.
- **Clock**: SOMNOLENT follows a MIDI clock and START / STOP (GLOBAL 2: SYNC AUTO).

## Nothing saved

SOMNOLENT keeps **nothing**: no patterns, no sounds, no settings. At power‑on each track gets a **new seed** (thrown
again at the first PLAY, so no two sessions start alike) and its sound is **shaken a little** around its default: A deep
bass, B the squelch, C pulse chords, the 606. Enjoy it while it plays.

## Safe for your ears

A limiter sits at the end. In normal playing it never works (the tracks peak well under it); RUNAWAY, the SIREN and
every throw at once reach it, and it turns them down smoothly. The FM‑1's own volume knob is the master level.
