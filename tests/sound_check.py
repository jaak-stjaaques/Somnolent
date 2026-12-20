#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""SOMNOLENT's sound check: the firmware on the computer (the host build), driven through the FM-1's panel.

  python3 tests/sound_check.py

  SILENCE   before PLAY nothing sounds
  PLAY      the four tracks play: LEVEL (RMS), PEAK, DC; each track alone is heard
  IN KEY    the notes the voices play (MIDI out, channels 1-3) are all in the scale: A MINOR, then C MAJOR PENT and
            D DORIAN set on the GLO page while they play
  FILL      PRESETS right (FILL) changes what is played; back to the middle (LOCK on, no mutation), the same notes as
            before; left all the way (THIN), fewer notes but never none, the kick stays
  KEEP      SAVE keeps the patterns; new patterns for all four (hold ARP) play something else; BACK (D#4) brings the
            kept ones back, the same notes as before
  DUB LOOP  REC records a mute (A off for a bar, then on); every two bars after, the loop does it again by itself
  ECHO      a voice thrown to the echo rings on after STOP; not thrown, it stops; FREEZE holds the echo
  MUTE      a muted track's echoes ring on, then die away
  OCTAVES   OCT+ with A selected: A an octave up, B and C as they were
  SNARE     the REVERB SNARE key: a snare, and the reverb ringing after it
  TONE      the reverb snare's tail with TONE all the way down is darker than with TONE all the way up
  SIREN     the siren held, then let go: it fades away completely (silence a few seconds later)
  WORST     every throw, FILL 100, RUNAWAY, the SIREN, SNARE, HALF, all at once: under the limiter's ceiling
  QUIET     everything stopped: the echo and the reverb ring down to silence
A scenario FAILS when PEAK > 27000 (the soft ceiling: 26000 and a little), the DC > 300, a note is out of the scale,
something is silent that should sound, or something above does not happen. The WAVs: build/host/check/."""
import array
import math
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build/host/check"
BIN = OUT / "dinghy"
FS = 44100

OCT_DN, OCT_UP, FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC = range(14)
E_SEL, E_ALG, K1, K2, K3, K4, E_PRE = range(7)
# the desk's keys (bits)
ECHO = [0, 2, 4, 6]
REVERB = [7, 9, 11, 12]
MUTE = [1, 3, 5, 8]
SNARE, FREEZE, RUNAWAY, DIVE, SIREN, DROP, HALF, DOUBLE = 14, 16, 18, 19, 21, 23, 24, 26
BACK = 10
fails = []


def build():
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cc", "-O2", "-Wall", "-Wno-unused-function", "-DDINGHY_HOST", '-DAPP_VER="check"',
                    "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen", "-o", str(BIN), "firmware/src/dinghy.c"],
                   cwd=ROOT, check=True)


def run(name, lines, end):
    script = OUT / f"{name}.txt"
    script.write_text("\n".join(lines + [f"{end} end"]) + "\n")
    r = subprocess.run([str(BIN), str(OUT / name), str(script)], cwd=ROOT, check=True, capture_output=True, text=True)
    with wave.open(str(OUT / f"{name}.wav")) as w:
        a = array.array("h", w.readframes(w.getnframes()))
    midi = []
    for line in r.stdout.splitlines():
        if "MIDI out" in line:
            p = line.split()
            midi.append((int(p[0]), int(p[4], 16), int(p[5]), int(p[6])))
    return a, midi


def mono(a):
    return a[0::2]


def rms(x):
    return math.sqrt(sum(v * v for v in x) / len(x)) if x else 0.0


def db(v):
    return 20 * math.log10(v / 32768 + 1e-12)


def seg(a, t0, t1):
    return a[int(t0 * FS) * 2:int(t1 * FS) * 2]


def check(ok, what):
    print(("  ok    " if ok else "  FAIL  ") + what)
    if not ok:
        fails.append(what)


def measure(what, a, t0, t1, quiet_ok=False):
    s = seg(a, t0, t1)
    l, r = s[0::2], s[1::2]
    pk = max(abs(v) for v in s) if s else 0
    dc = max(abs(sum(l) / max(1, len(l))), abs(sum(r) / max(1, len(r))))
    lv = rms(s)
    print(f"        {what}: LEVEL {db(lv):6.1f} dB  PEAK {db(pk):6.1f} dB  DC {dc:5.0f}")
    check(pk <= 27000, f"{what}: peak {pk} under the ceiling")
    check(dc <= 300, f"{what}: no DC ({dc:.0f})")
    if not quiet_ok:
        check(db(lv) > -45, f"{what}: heard ({db(lv):.1f} dB)")
    return lv


def keys(*bits):
    m = 0
    for b in bits:
        m |= 1 << b
    return hex(m)


def mute_all_but(t):
    return keys(*[MUTE[i] for i in range(4) if i != t])


def silence_and_play():
    print("SILENCE, PLAY")
    a, _ = run("play", ["1000 btn 12"], 9000)
    check(db(rms(seg(a, 0.0, 0.9))) < -90, "before PLAY: silence")
    measure("the four tracks", a, 2, 9)
    for t, name in enumerate(["A", "B", "C", "606"]):
        a, _ = run(f"alone_{name}", ["1000 btn 12", f"1100 keys {mute_all_but(t)}", "1200 keys 0"], 7000)
        measure(f"{name} alone", a, 2.5, 7)


SCALES = {"A MINOR": (9, [0, 2, 3, 5, 7, 8, 10]), "C MAJOR PENT": (0, [0, 2, 4, 7, 9]), "D DORIAN": (2, [0, 2, 3, 5, 7, 9, 10])}


def in_key():
    print("IN KEY")
    # A MINOR at power-on; then on GLO: KEY C (knob 1 -9), SCALE MAJOR PENT (knob 2 +1); then D, DORIAN (+5 scales on)
    lines = ["1000 btn 12", "9000 btn 7", f"9050 enc {K1} -9", f"9100 enc {K2} 1", "9150 btn 8",
             "17000 btn 7", f"17050 enc {K1} 2", f"17100 enc {K2} 5", "17150 btn 8"]
    _, midi = run("inkey", lines, 25000)
    spans = [("A MINOR", 1000, 9000), ("C MAJOR PENT", 9300, 17000), ("D DORIAN", 17300, 25000)]
    for name, t0, t1 in spans:
        root, steps = SCALES[name]
        notes = [m[2] for m in midi if t0 <= m[0] < t1 and m[1] in (0x90, 0x91, 0x92) and m[3] > 0]
        bad = [n for n in notes if (n - root) % 12 not in steps]
        check(len(notes) > 20 and not bad, f"{name}: {len(notes)} notes of A, B, C, every one in the scale" +
              (f" (out: {sorted(set(bad))[:6]})" if bad else ""))


def fill():
    print("FILL")
    # LOCK (hold SAVE) so nothing mutates; 2 bars of A as they are, FILL 100 for 4 bars, back to 0
    bar = 60000 / 116 * 4
    t_fill, t_back = 1000 + int(4 * bar), 1000 + int(8 * bar)
    lines = ["100 btndown 9", "900 btnup 9", "1000 btn 12", f"{t_fill} enc {E_PRE} 5", f"{t_back} enc {E_PRE} -5",
             f"{t_back + int(4 * bar)} enc {E_PRE} -5"]
    _, midi = run("fill", lines, t_back + int(8 * bar))

    def notes(t0, t1, ch):                      # each note with the next one and the steps to it (a loop's shape,
        on = [m for m in midi if t0 <= m[0] < t1 and m[1] == 0x90 + ch and m[3] > 0]   # wherever the window starts)
        return sorted({(a[2], b[2], round((b[0] - a[0]) / (bar / 32))) for a, b in zip(on, on[1:])})

    for ch, name in enumerate(["A", "B", "C"]):
        before = notes(1000 + 2 * bar, 1000 + 4 * bar, ch)
        filled = notes(t_fill + 2 * bar, t_fill + 4 * bar, ch)
        after = notes(t_back + 2 * bar, t_back + 4 * bar, ch)
        check(before == after and len(before) > 0, f"{name}: back to 0, the same notes ({len(before)}) as before the FILL")
        check(filled != before, f"{name}: FILL 100 plays something else ({len(filled)} notes)")
    drums = lambda t0, t1: sum(1 for m in midi if t0 <= m[0] < t1 and m[1] == 0x99)
    check(drums(t_fill + 2 * bar, t_fill + 4 * bar) > drums(1000 + 2 * bar, 1000 + 4 * bar), "606: FILL 100 plays more hits")
    # THIN all the way (PRESETS turned left): fewer notes, never silence
    t_thin = t_back + int(4 * bar)
    for ch, name in enumerate(["A", "B", "C"]):
        normal = sum(1 for m in midi if 1000 + 2 * bar <= m[0] < 1000 + 4 * bar and m[1] == 0x90 + ch and m[3] > 0)
        thin = sum(1 for m in midi if t_thin + 2 * bar <= m[0] < t_thin + 4 * bar and m[1] == 0x90 + ch and m[3] > 0)
        check(0 < thin < normal, f"{name}: THIN all the way, {thin} notes of {normal}, never none")
    kicks = sum(1 for m in midi if t_thin + 2 * bar <= m[0] < t_thin + 4 * bar and m[1] == 0x99 and m[2] == 36)
    check(drums(t_thin + 2 * bar, t_thin + 4 * bar) < drums(1000 + 2 * bar, 1000 + 4 * bar) and kicks > 0,
          f"606: THIN all the way, fewer hits, the kick stays ({kicks})")


def shape(midi, t0, t1, ch, bar):              # a track's notes, each with the next one and the steps to it
    on = [m for m in midi if t0 <= m[0] < t1 and m[1] == 0x90 + ch and m[3] > 0]
    return sorted({(a[2], b[2], round((b[0] - a[0]) / (bar / 32))) for a, b in zip(on, on[1:])})


def keep():
    print("KEEP")
    bar = 60000 / 116 * 4
    t_keep, t_new, t_back = 1000 + int(4 * bar), 1000 + int(5 * bar), 1000 + int(10 * bar)
    lines = ["900 btndown 9", "1700 btnup 9", "1800 btn 12", f"{t_keep} btn 9", f"{t_new} btndown 10",
             f"{t_new + 900} btnup 10", f"{t_back} keys {keys(BACK)}", f"{t_back + 100} keys 0"]
    _, midi = run("keep", lines, t_back + int(5 * bar))
    for ch, name in enumerate(["A", "B", "C"]):
        before = shape(midi, 1800 + 2 * bar, 1800 + 4 * bar, ch, bar)
        new = shape(midi, t_new + 2 * bar, t_new + 4 * bar, ch, bar)
        after = shape(midi, t_back + 2 * bar, t_back + 4 * bar, ch, bar)
        check(new != before, f"{name}: new patterns play something else")
        check(after == before and len(before) > 0, f"{name}: BACK, the kept notes again ({len(before)})")


def dub_loop():
    print("DUB LOOP")
    bar = 60000 / 116 * 4
    solo = mute_all_but(0)
    t_rec = 1000 + int(2 * bar)
    base = ["1000 btn 12", f"1100 keys {solo}", "1200 keys 0"]
    # REC, then A muted for a bar and back: the loop mutes it there again every two bars
    moves = [f"{t_rec + 200} keys {keys(MUTE[0])}", f"{t_rec + 260} keys 0",
             f"{t_rec + 200 + int(bar)} keys {keys(MUTE[0])}", f"{t_rec + 260 + int(bar)} keys 0",
             f"{t_rec + 700 + int(4 * bar)} btn 13"]   # (REC stays on 4 bars, then off)
    looped, _ = run("dubloop", base + [f"{t_rec} btn 13"] + moves, t_rec + int(9 * bar))
    for k in (2, 4, 6):
        t0 = (t_rec + 500 + k * bar) / 1000
        muted, playing = db(rms(seg(looped, t0, t0 + 0.6 * bar / 1000))), db(rms(seg(looped, t0 + bar / 1000, t0 + 1.6 * bar / 1000)))
        print(f"        {k} bars on: the muted bar {muted:.1f} dB, the next {playing:.1f} dB")
        check(muted < playing - 25, f"the loop mutes A again, {k} bars after")


def echo():
    print("ECHO")
    solo = mute_all_but(0)
    # A alone (its SEND is 0): thrown to the echo for 3 s, then STOP: the echoes ring on
    thrown, _ = run("echo_thrown", ["1000 btn 12", f"1100 keys {solo}", "1200 keys 0", f"2000 keys {keys(ECHO[0])}",
                                    "5000 btn 12", "5100 keys 0"], 8000)
    plain, _ = run("echo_plain", ["1000 btn 12", f"1100 keys {solo}", "1200 keys 0", "5000 btn 12"], 8000)
    lt, lp = db(rms(seg(thrown, 5.4, 6.4))), db(rms(seg(plain, 5.4, 6.4)))
    print(f"        after STOP: thrown {lt:.1f} dB, not thrown {lp:.1f} dB")
    check(lt > -50 and lt > lp + 20, "a throw: the echoes ring on after STOP")
    frozen, _ = run("freeze", ["1000 btn 12", f"1100 keys {solo}", "1200 keys 0", f"2000 keys {keys(ECHO[0])}",
                               f"4000 keys {keys(ECHO[0], FREEZE)}", "4100 btn 12", f"4200 keys {keys(FREEZE)}",
                               "12000 keys 0"], 13000)
    l1, l2 = db(rms(seg(frozen, 5, 7))), db(rms(seg(frozen, 10, 12)))
    print(f"        FREEZE held: {l1:.1f} dB at 5 s, {l2:.1f} dB at 10 s")
    check(l2 > -45 and abs(l1 - l2) < 4, "FREEZE: the echo goes round and round, as loud")


def mute():
    print("MUTE")
    # B alone (its SEND 22 %): muted while it plays: its echoes ring on a moment, then die away
    solo = mute_all_but(1)
    a, _ = run("mute", ["1000 btn 12", f"1100 keys {solo}", "1200 keys 0", f"5000 keys {keys(MUTE[1])}", "5100 keys 0"], 14000)
    l0, l1, l2 = db(rms(seg(a, 3, 5))), db(rms(seg(a, 5.05, 5.6))), db(rms(seg(a, 12, 14)))
    print(f"        playing {l0:.1f} dB, just muted {l1:.1f} dB, 7 s later {l2:.1f} dB")
    check(l1 > -60 and l1 < l0, "muted: the echoes ring on")
    check(l2 < -75, "muted: then silence")


def worst():
    print("WORST")
    lines = ["1000 btn 12", f"1100 enc {E_PRE} 5", "1200 btn 2", f"1300 enc {K2} 50", f"1400 enc {K4} 50",
             f"2000 keys {keys(*ECHO, *REVERB)}", f"4000 keys {keys(*ECHO, *REVERB, RUNAWAY, SIREN)}",
             f"6000 keys {keys(*ECHO, *REVERB, RUNAWAY, SIREN, HALF, SNARE)}", f"7000 keys {keys(*ECHO, *REVERB, RUNAWAY, DIVE)}",
             f"9000 keys {keys(DROP, DOUBLE)}", "10000 keys 0"]
    a, _ = run("worst", lines, 12000)
    measure("everything at once", a, 1, 12)


def octaves():
    print("OCTAVES")
    lines = ["900 btndown 9", "950 btnup 9", "1000 btn 12", "6000 btn 1"]   # (LOCK, then A: OCT+ at 6 s)
    _, midi = run("octaves", lines, 11000)
    for ch, name, d in ((0, "A", 12), (1, "B", 0), (2, "C", 0)):
        a = sorted({m[2] for m in midi if 1500 <= m[0] < 5500 and m[1] == 0x90 + ch and m[3] > 0})
        b = sorted({m[2] for m in midi if 6500 <= m[0] < 10500 and m[1] == 0x90 + ch and m[3] > 0})
        check(a and [n + d for n in a] == b, f"{name}: {'an octave up' if d else 'as it was'}")


def snare_siren():
    print("SNARE, SIREN")
    a, _ = run("snare", [f"1000 keys {keys(SNARE)}", "1050 keys 0"], 4000)
    l = db(rms(seg(a, 1.6, 2.6)))
    print(f"        the reverb 0.6 .. 1.6 s after the snare: {l:.1f} dB")
    check(l > -60, "REVERB SNARE: the reverb rings after the snare")
    def bright(a, t0, t1):                      # the share of the treble: the slope's level against the level
        x, hp, z1, z2 = mono(seg(a, t0, t1)), [], 0.0, 0.0
        for v in x:                             # (two one-pole high-passes at about 2.5 kHz: the treble)
            z1 += (v - z1) * 0.3; h = v - z1
            z2 += (h - z2) * 0.3; hp.append(h - z2)
        return db(rms(hp)) - db(rms(x))
    dark, _ = run("tone_dark", ["500 btn 2", f"600 enc {K3} -50", f"1000 keys {keys(SNARE)}", "1050 keys 0"], 3000)
    light, _ = run("tone_bright", ["500 btn 2", f"600 enc {K3} 50", f"1000 keys {keys(SNARE)}", "1050 keys 0"], 3000)
    bd, bl = bright(dark, 1.15, 1.9), bright(light, 1.15, 1.9)
    print(f"        the reverb's tail: TONE 0 treble {bd:.1f} dB, TONE 100 treble {bl:.1f} dB")
    check(bl > bd + 6, "TONE: the reverb darker down, brighter up")
    a, _ = run("siren", [f"1000 keys {keys(SIREN)}", f"3000 keys 0"], 16000)
    l0, l1 = db(rms(seg(a, 1.5, 2.5))), db(rms(seg(a, 13, 16)))
    print(f"        the siren held {l0:.1f} dB, 10 s after it was let go {l1:.1f} dB")
    check(l0 > -40 and l1 < -90, "SIREN: let go, it fades away completely")


def quiet():
    print("QUIET")
    lines = ["1000 btn 12", f"2000 keys {keys(*ECHO, *REVERB)}", "4000 btn 12", f"4100 keys {keys(SNARE)}", "4200 keys 0"]
    a, _ = run("quiet", lines, 20000)
    l = db(rms(seg(a, 18, 20)))
    print(f"        14 s after STOP: {l:.1f} dB")
    check(l < -80, "stopped: the echo and the reverb ring down to silence")


build()
silence_and_play()
in_key()
fill()
keep()
dub_loop()
echo()
mute()
octaves()
snare_siren()
worst()
quiet()
print("\n" + ("ALL PASSED" if not fails else f"{len(fails)} FAILED"))
sys.exit(1 if fails else 0)
