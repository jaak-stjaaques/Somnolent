/* SPDX-License-Identifier: GPL-3.0-only */
/* SOMNOLENT: an FM-1 firmware on Dinghy, the third of the classic series (after SCANLINE and PALME), in its look.
 * Three monosynths in the manner of the MC-202's voice and a drum machine in the manner of the TR-606, each playing
 * a pattern nobody programs, at its own length and speed, in key with the others; and a dub desk on the keys:
 * throws to a tape echo and a reverb, mutes, freeze, runaway, a siren, a dive. Nothing is saved: switch it off and the
 * music is gone.
 *
 *   SELECT    the track the pages show: A, B, C (the voices), 606 (the drums)
 *   PRESETS   FILL, for the four tracks: ghost notes, octave jumps, rolls... back to 0, the patterns as they were
 *   ALGORITHM SWEEP: the three voices' cutoffs together
 *   HOME      the four tracks; CUTOFF A, B, C, 606 DENSITY
 *   EDIT      the voice: WAVE (saw, pulse, noise), PW, SUB, RESO. 606: KICK, SNARE, TOMS, HATS (levels)
 *   ENV       ATTACK, DECAY, SUSTAIN, RELEASE. 606: the decays (KICK, SNARE, OPEN HAT, CYMBAL)
 *   LFO       RATE, DEPTH, TO (PITCH, PULSE WIDTH, CUTOFF), ENV MOD. 606: the tunings
 *   ARP       GENERATE: DENSITY, GLIDE, ACCENT, RANGE (606: DENSITY, OFFBEAT, ACCENT, VARY). ARP again: a new pattern
 *             at the next bar; hold ARP: new patterns for all four
 *   SEQ       LENGTH, RATE, MUTATE, SHIFT
 *   FX        the echo and the reverb: TIME, FEEDBACK, TONE, REVERB. FX again: SENDS A, B, C, 606
 *   GLO       KEY (also the keys, on this page), SCALE, TEMPO, SWING. GLO again: MIDI CH, SYNC
 *   SEL       LATCH: the throw keys stay on until pressed again
 *   SAVE      LOCK: the patterns stop mutating (nothing is ever saved)
 *   PLAY      start, stop. Hold PLAY: every track back to its first step
 *   OCT- OCT+ the selected voice (A, B or C) an octave down, up
 *   the keys  the dub desk (outside GLO): see desk_action()
 *
 * The files: somnolent.h (the voices, the drums, the sequencer, the effects; the audio interrupt), look.h (the classic
 * series' screen), scale.h (the scales), this file (the generators, the desk, the pages). platform.c and the kit_*.h
 * are Dinghy's. */
#include <stdint.h>
#define APP_NAME "SOMNOLENT"
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive: kit_clock.h */
#define LCD_MIRROR 1                            /* FM-1 Mirror: kit_mirror.h */
#define CV_MAX (240u * 150u)
#define BACKUP_TAG0 'S'
#define BACKUP_TAG1 'O'
#define STORE_MAGIC 0x4E4D4F53u                 /* "SOMN": SOMNOLENT's own (it stores nothing) */
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif

#include "kit_clock.h"
#include "somnolent.h"
#include "scale.h"

static void live_note(uint32_t on, uint32_t note, uint32_t vel);
static void live_panic(void);
static void midi_cc(uint32_t n, uint32_t v);
#define MIDI_NOTE(on, note, vel) live_note(on, note, vel)
#define MIDI_PANIC() live_panic()
#define MIDI_CC(n, v) midi_cc(n, v)
#include "kit_midi.h"

static void app_audio(int32_t *out, uint32_t frames)
{
    clock_audio(frames);
    somnolent_block(out, frames);
    int32_t vol = midi_vol_q15();
    for (uint32_t i = 0; i < 2u * frames; i++) out[i] = (out[i] * (vol >> 2)) >> 13;
}

#include "kit_mirror.h"
#define BACKUP_STOP() (live_panic(), clock_stop())
#include "kit_backup.h"

#define LONG_MS 700u

static char *put_num(char *p, int32_t v, int sign)
{
    char tmp[12];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) *p++ = '-';
    else if (sign && v > 0) *p++ = '+';
    do { tmp[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *p++ = tmp[--n];
    *p = 0;
    return p;
}
static char *put_str(char *p, const char *s)
{
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}

static const char *const pc_names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const trk_names[NTRK] = {"A", "B", "C", "606"};

/* ---------------------------------------------------------------------------------------------- the settings
 * Every setting is one byte in pv[]: each track has the same NK settings (the 606 reads them its own way), then the
 * global ones. Nothing is saved: at power-on they start from the defaults, a little shaken (boot_sounds). */
enum {
    K_CUT, K_WAVE, K_PW, K_SUB, K_RESO,         /* (606: -, KICK, SNARE, TOMS, HATS: levels) */
    K_ATT, K_DEC, K_SUS, K_REL,                 /* (606: KICK, SNARE, OPEN HAT, CYMBAL: decays) */
    K_LRATE, K_LDEPTH, K_LTGT, K_EMOD,          /* (606: KICK, SNARE, TOMS, HATS: tunings) */
    K_DENS, K_GLIDE, K_ACC, K_RANGE,            /* (606: DENSITY, OFFBEAT, ACCENT, VARY) */
    K_LEN, K_RATE, K_MUT, K_SHIFT, K_SEND, K_VOL,
    NK
};
enum { G_TIME = NTRK * NK, G_FB, G_TONE, G_REVERB, G_KEY, G_SCALE, G_TEMPO, G_SWING, G_CH, G_SYNC, G_MIDIOUT, G_WIDTH,
       G_SWEEP, G_FILL, NP };
static uint8_t pv[NP];
typedef struct { uint8_t lo, hi, step; } pdef_t;
static pdef_t pdef[NP];
#define PV(t, k) pv[(t) * NK + (k)]
#define PID(t, k) ((uint8_t)((t) * NK + (k)))

static const uint8_t echo_ticks[] = {6, 8, 12, 16, 18, 24, 36, 48};
static const char *const echo_names[] = {"1/16", "1/8 T", "1/8", "1/4 T", "1/8 D", "1/4", "1/4 D", "1/2"};
#define ECHO_DIVS (sizeof echo_ticks)

static void pdef_init(void)
{
    for (uint32_t i = 0; i < NP; i++) { pdef[i].lo = 0; pdef[i].hi = 100; pdef[i].step = 2; }
    for (uint32_t t = 0; t < NTRK; t++) {
        pdef[PID(t, K_LTGT)].hi = t == T606 ? 100 : LFO_TARGETS - 1; pdef[PID(t, K_LTGT)].step = t == T606 ? 2 : 1;
        pdef[PID(t, K_LEN)].lo = 1; pdef[PID(t, K_LEN)].hi = STEPS; pdef[PID(t, K_LEN)].step = 1;
        pdef[PID(t, K_RATE)].hi = RATES - 1; pdef[PID(t, K_RATE)].step = 1;
        pdef[PID(t, K_SHIFT)].hi = STEPS - 1; pdef[PID(t, K_SHIFT)].step = 1;
    }
    pdef[G_TIME].hi = ECHO_DIVS - 1; pdef[G_TIME].step = 1;
    pdef[G_KEY].hi = 11; pdef[G_KEY].step = 1;
    pdef[G_SCALE].hi = (uint8_t)(SCALE_COUNT - 1u); pdef[G_SCALE].step = 1;
    pdef[G_TEMPO].lo = 40; pdef[G_TEMPO].hi = 240; pdef[G_TEMPO].step = 1;
    pdef[G_SWING].lo = 50; pdef[G_SWING].hi = 75; pdef[G_SWING].step = 1;
    pdef[G_CH].hi = 16; pdef[G_CH].step = 1;
    pdef[G_SYNC].hi = 1; pdef[G_SYNC].step = 1;
    pdef[G_MIDIOUT].hi = 1; pdef[G_MIDIOUT].step = 1;
    pdef[G_FILL].hi = 200; pdef[G_FILL].step = 10;   /* (100: the patterns as they are; up: FILL, down: THIN) */
}
static uint8_t param_discrete(uint8_t id) { return pdef[id].hi - pdef[id].lo < 25u; }

/* the defaults: A a deep bass (pulse and SUB), B the squelch (a saw, much RESO), C soft chords of PWM, high, and
 * the 606 (CUT WAVE PW SUB RESO, ATT DEC SUS REL, LRATE LDEPTH LTGT EMOD, DENS GLIDE ACC RANGE, LEN RATE MUT SHIFT SEND
 * VOL) */
static const uint8_t trk_default[NTRK][NK] = {
    {30, 72, 18, 60, 22, 0, 34, 30, 18, 30, 0, LT_PWM, 42, 56, 20, 30, 24, 16, RATE_16, 10, 0, 0, 80},
    {26, 0, 50, 0, 74, 0, 40, 8, 24, 22, 0, LT_CUTOFF, 70, 60, 42, 46, 46, 16, RATE_16, 14, 0, 22, 80},
    {46, 92, 40, 0, 30, 6, 46, 40, 52, 34, 46, LT_PWM, 34, 30, 10, 20, 36, 12, RATE_16, 20, 0, 50, 80},
    {0, 90, 62, 50, 56, 54, 40, 44, 60, 50, 50, 50, 50, 50, 50, 40, 26, 16, RATE_16, 10, 0, 12, 80},
};
static void defaults_into(void)
{
    for (uint32_t t = 0; t < NTRK; t++) for (uint32_t k = 0; k < NK; k++) PV(t, k) = trk_default[t][k];
    pv[G_TIME] = 4; pv[G_FB] = 56; pv[G_TONE] = 46; pv[G_REVERB] = 50;
    pv[G_KEY] = 9; pv[G_SCALE] = 2; pv[G_TEMPO] = 116; pv[G_SWING] = 54; pv[G_CH] = 0; pv[G_SYNC] = 0;
    pv[G_SWEEP] = 50; pv[G_FILL] = 100; pv[G_MIDIOUT] = 1; pv[G_WIDTH] = 50;
}

/* ---------------------------------------------------------------------------------------------- the patterns
 * Nobody programs a note. Each track has a seed; its pattern is worked out from the seed and the GENERATE knobs, so a
 * knob turned back finds the same pattern again. A voice's pattern: a cell of eight steps drawn from a few notes of
 * the scale (the root most of all), then repeated with small changes, as an acid line is; slides between notes
 * (GLIDE), accents (ACCENT), how far it wanders (RANGE). The 606's: the kick on the beat, hats on the eighths (more
 * with DENSITY), open hats on the off-beats (OFFBEAT), the snare on two and four, toms and a cymbal by VARY. MUTATE
 * changes a step or two now and then, at the end of a loop (SAVE: LOCK stops it). */
static uint32_t seed[NTRK], seed_next[NTRK];
static uint8_t seed_pending;                    /* bit t: a new pattern waits for the track's next loop */
static uint8_t back_pending;                    /* bit t: BACK (the kept pattern) waits for the track's next loop */
static void back_one(uint32_t t);
static uint32_t gen_hash[NTRK] = {~0u, ~0u, ~0u, ~0u};
static uint32_t rnd_s = 0x1234567u;
static uint8_t lock_on, latch_on;
static uint32_t pool_of[NSYN][6], pool_n[NSYN];

#ifdef DINGHY_HOST
static uint32_t entropy_now(void) { return fm1_ms * 2654435761u; }   /* (the host: the same every run) */
#else
static uint32_t entropy_now(void) { return fm1_ticks(); }
#endif
static uint32_t rr(uint32_t *r, uint32_t n) { return n ? rnd_next(r) % n : 0u; }   /* 0 .. n-1 */
static uint32_t pct(uint32_t *r) { return rnd_next(r) % 100u; }

static void gen_syn(uint32_t t)
{
    uint32_t r = seed[t] ^ 0xA5A5A5A5u;
    for (int i = 0; i < 3; i++) rnd_next(&r);
    uint32_t dens = PV(t, K_DENS), glide = PV(t, K_GLIDE), acc = PV(t, K_ACC), range = PV(t, K_RANGE);
    uint32_t p_on = 14u + dens * 80u / 100u;
    if (t == 2u) p_on = p_on * 3u / 4u;         /* (C, high: sparser) */
    int32_t span = 2 + (int32_t)(range * 10u / 100u);   /* scale degrees it may reach, above the root */
    /* the few notes the line is made of: the root, and some of the scale around it */
    uint32_t np = 3u + rr(&r, 3);
    pool_of[t][0] = 0;
    for (uint32_t i = 1; i < np; i++) {
        int32_t d = (int32_t)rr(&r, (uint32_t)(span + 3)) - 2;
        if (t == 0u && d > 4) d -= 3;
        pool_of[t][i] = (uint32_t)d;
    }
    pool_n[t] = np;
    step_t cell[8];
    for (uint32_t i = 0; i < 8u; i++) {
        step_t s = {0, 0, 0, 0};
        uint8_t on = pct(&r) < p_on || (t == 0u && i == 0u);
        if (on) {
            uint32_t w = pct(&r);
            int32_t deg = (int32_t)pool_of[t][(t == 0u && w < 45u) || w < 25u ? 0u : 1u + rr(&r, np - 1u)];
            s.deg = (int8_t)deg;
            if (pct(&r) < range / 3u) s.oct = t == 0u && pct(&r) < 50u ? -1 : 1;
            s.f = SF_ON;
            if (pct(&r) < acc * 3u / 4u) s.f |= SF_ACC;
        }
        cell[i] = s;
    }
    for (uint32_t i = 0; i < STEPS; i++) {
        step_t s = cell[i % 8u];
        uint32_t change = i < 8u ? 0u : i < 16u ? 22u : 30u;
        if (pct(&r) < change) {
            if (s.f & SF_ON && pct(&r) < 35u) s.f = 0;
            else {
                s.f = SF_ON | (pct(&r) < acc * 3u / 4u ? SF_ACC : 0);
                s.deg = (int8_t)pool_of[t][rr(&r, np)];
                s.oct = pct(&r) < range / 3u ? 1 : 0;
            }
        }
        if (i >= 16u) { step_t e = pat_syn[t][i - 16u]; if (pct(&r) < 80u) s = e; }
        s.f &= (uint8_t)~SF_GLIDE;
        pat_syn[t][i] = s;
    }
    /* the slides: into a note from a note */
    for (uint32_t i = 0; i < STEPS; i++) {
        step_t *s = &pat_syn[t][i], *p = &pat_syn[t][(i + STEPS - 1u) % STEPS];
        if ((s->f & SF_ON) && (p->f & SF_ON) && pct(&r) < glide * 3u / 5u) s->f |= SF_GLIDE;
    }
}

static void gen_drums(void)
{
    uint32_t r = seed[T606] ^ 0x5A5A5A5Au;
    for (int i = 0; i < 3; i++) rnd_next(&r);
    uint32_t dens = PV(T606, K_DENS), off = PV(T606, K_GLIDE), acc = PV(T606, K_ACC), vary = PV(T606, K_RANGE);
    for (uint32_t i = 0; i < 16u; i++) {
        uint32_t m = 0;
        if (dens >= 4u && i % 8u == 0u) m |= 1u << D_BD;
        if (dens > 34u && i % 4u == 0u) m |= 1u << D_BD;
        if (vary && (i == 3u || i == 6u || i == 10u || i == 11u || i == 14u) && pct(&r) < vary / 4u) m |= 1u << D_BD;
        if (dens > 18u && (i == 4u || i == 12u)) m |= 1u << D_SD;
        if (dens > 70u && (i == 7u || i == 15u) && pct(&r) < 30u) m |= 1u << D_SD;
        if (dens > 12u && i % 2u == 0u) m |= 1u << D_CH;
        if (dens > 56u && i % 2u == 1u && pct(&r) < (dens - 40u)) m |= 1u << D_CH;
        if (i % 4u == 2u && pct(&r) < off) { m |= 1u << D_OH; m &= ~(1u << D_CH); }
        if (i >= 12u && pct(&r) < vary / 5u) m |= 1u << (pct(&r) < 50u ? D_LT : D_HT);
        if (i == 0u && pct(&r) < vary / 3u) m |= 1u << D_CY;
        if (m && pct(&r) < (i % 4u == 0u ? acc : acc / 4u)) m |= D_ACC;
        pat_drum[i] = (uint8_t)m;
    }
    for (uint32_t i = 16; i < STEPS; i++) {
        uint8_t m = pat_drum[i - 16u];
        if (pct(&r) < vary / 3u) m ^= (uint8_t)(1u << (pct(&r) < 50u ? D_CH : D_OH));
        pat_drum[i] = m;
    }
}

static uint32_t gen_key(uint32_t t)
{
    return seed[t] * 31u ^ (uint32_t)PV(t, K_DENS) << 4 ^ (uint32_t)PV(t, K_GLIDE) << 11 ^ (uint32_t)PV(t, K_ACC) << 18 ^
           (uint32_t)PV(t, K_RANGE) << 25;
}
static void gen_poll(void)
{
    for (uint32_t t = 0; t < NTRK; t++) {
        uint32_t k = gen_key(t);
        if (k == gen_hash[t]) continue;
        gen_hash[t] = k;
        if (t == T606) gen_drums(); else gen_syn(t);
    }
}

/* MUTATE: at the end of a track's loop, now and then a step changes (one, or two past 60) */
static uint32_t loops_seen[NTRK];
static uint32_t mutations[NTRK];
static void mutate_one(uint32_t t)
{
    uint32_t len = PV(t, K_LEN), i = rr(&rnd_s, len);
    if (t == T606) {
        static const uint8_t pick[] = {D_CH, D_OH, D_SD, D_BD, D_CH, D_LT};
        uint32_t d = pick[rr(&rnd_s, sizeof pick)];
        if (d == D_BD && i % 4u == 0u) d = D_CH;
        pat_drum[i] ^= (uint8_t)(1u << d);
    } else {
        step_t *s = &pat_syn[t][i];
        uint32_t w = pct(&rnd_s);
        if (w < 30u && i) s->f ^= SF_ON;
        else if (w < 75u) { s->deg = (int8_t)pool_of[t][rr(&rnd_s, pool_n[t] ? pool_n[t] : 1u)]; s->f |= SF_ON; }
        else s->f ^= SF_GLIDE;
    }
    mutations[t]++;
}
static void loops_poll(void)
{
    for (uint32_t t = 0; t < NTRK; t++) {
        uint32_t l = loop_pub[t];
        if (l == loops_seen[t]) continue;
        loops_seen[t] = l;
        if (back_pending >> t & 1u) {           /* BACK: the kept pattern, with the loop */
            back_pending &= (uint8_t)~(1u << t);
            back_one(t);
            continue;
        }
        if (seed_pending >> t & 1u) {           /* ARP again: the new pattern starts with the loop */
            seed_pending &= (uint8_t)~(1u << t);
            seed[t] = seed_next[t];
            gen_hash[t] = ~0u;
            continue;
        }
        if (lock_on) continue;
        uint32_t m = PV(t, K_MUT);
        if (pct(&rnd_s) < m) { mutate_one(t); if (m > 60u && pct(&rnd_s) < m - 40u) mutate_one(t); }
    }
}
static void new_pattern(uint32_t t)
{
    seed_next[t] = rnd_next(&rnd_s) << 16 ^ rnd_next(&rnd_s) ^ fm1_ms * 2654435761u;
    if (clk_run) seed_pending |= (uint8_t)(1u << t);
    else { seed[t] = seed_next[t]; gen_hash[t] = ~0u; }
}

/* SAVE (a tap): KEEP. The four patterns as they are now (their seeds, their knobs, the steps with their mutations)
 * held in memory, never in flash: BACK (the key D#4) brings them back, each track at its next loop. */
static struct {
    uint8_t ok;
    uint32_t seed[NTRK];
    uint8_t gp[NTRK][4];
    step_t syn[NSYN][STEPS];
    uint8_t drum[STEPS];
    uint32_t pool[NSYN][6], pool_n[NSYN];
} kept;
static const uint8_t gen_k[4] = {K_DENS, K_GLIDE, K_ACC, K_RANGE};
static void keep_now(void)
{
    for (uint32_t t = 0; t < NTRK; t++) {
        kept.seed[t] = seed[t];
        for (uint32_t i = 0; i < 4u; i++) kept.gp[t][i] = PV(t, gen_k[i]);
    }
    for (uint32_t t = 0; t < NSYN; t++) {
        for (uint32_t i = 0; i < STEPS; i++) kept.syn[t][i] = pat_syn[t][i];
        for (uint32_t i = 0; i < 6u; i++) kept.pool[t][i] = pool_of[t][i];
        kept.pool_n[t] = pool_n[t];
    }
    for (uint32_t i = 0; i < STEPS; i++) kept.drum[i] = pat_drum[i];
    kept.ok = 1;
}
static void back_one(uint32_t t)
{
    seed[t] = kept.seed[t];
    for (uint32_t i = 0; i < 4u; i++) PV(t, gen_k[i]) = kept.gp[t][i];
    if (t == T606) for (uint32_t i = 0; i < STEPS; i++) pat_drum[i] = kept.drum[i];
    else {
        for (uint32_t i = 0; i < STEPS; i++) pat_syn[t][i] = kept.syn[t][i];
        for (uint32_t i = 0; i < 6u; i++) pool_of[t][i] = kept.pool[t][i];
        pool_n[t] = kept.pool_n[t];
    }
    gen_hash[t] = gen_key(t);                   /* (as they are: not made again from the seed, the mutations kept) */
    seed_pending &= (uint8_t)~(1u << t);
}

/* the scale: a degree (0 = the root) -> a pitch (the key in GLO) */
static int32_t seq_pitch_of(int32_t deg) { return scale_step_pitch(deg); }
static void scale_apply(void)
{
    scale_select(pv[G_SCALE]);
    scale_now.transpose = (int8_t)pv[G_KEY];
}

/* power-on: new seeds, the sounds a little shaken */
static void boot_sounds(uint32_t entropy)
{
    rnd_s ^= entropy;
    for (uint32_t t = 0; t < NTRK; t++) {
        seed[t] = rnd_next(&rnd_s) << 16 ^ rnd_next(&rnd_s) ^ entropy * (t + 1u);
        static const uint8_t shake[] = {K_CUT, K_WAVE, K_PW, K_RESO, K_DEC, K_EMOD, K_DENS, K_GLIDE, K_ACC, K_RANGE};
        for (uint32_t i = 0; i < sizeof shake; i++) {
            uint8_t k = shake[i];
            if (t == T606 && (k == K_CUT || k == K_WAVE || k == K_PW || k == K_RESO)) continue;
            int32_t v = PV(t, k) + (int32_t)rr(&rnd_s, 13) - 6;
            PV(t, k) = (uint8_t)clampi(v, pdef[PID(t, k)].lo, pdef[PID(t, k)].hi);
        }
        gen_hash[t] = ~0u;
    }
}

/* ------------------------------------------------------------------------------------- the derived settings */
static uint32_t blocks_of(uint32_t ms) { uint32_t b = ms * 2756u / 1000u; return b ? b : 1u; }
static uint32_t bpm_now(void) { uint32_t b = (clock_bpm10() + 5u) / 10u; return b < 30u ? 30u : b > 300u ? 300u : b; }
static uint32_t ms_index(uint32_t ms)           /* the time_ms entry nearest a time */
{
    uint32_t i = 0;
    while (i < 100u && time_ms[i + 1u] <= ms) i++;
    return i;
}
static uint32_t att_ms(uint32_t t) { uint32_t v = PV(t, K_ATT); return v ? time_ms[v * 74u / 100u] : 1u; }   /* .. 3 s */
static uint32_t dec_index(uint32_t t, uint32_t k) { return 14u + PV(t, k) * 72u / 100u; }   /* 30 ms .. 9 s */
static uint32_t lfo_mhz(uint32_t t) { uint32_t v = PV(t, K_LRATE); return 50u + v * v * 2u; }   /* 0.05 .. 20 Hz */
static uint32_t drum_ms(uint32_t k, uint32_t v)
{
    switch (k) {
    case K_ATT: return 70u + v * 8u;            /* KICK: 70 .. 870 ms */
    case K_DEC: return 60u + v * 4u;            /* SNARE: 60 .. 460 ms */
    case K_SUS: return 70u + v * 12u;           /* OPEN HAT: 70 .. 1270 ms */
    default: return 200u + v * 24u;             /* CYMBAL: 0.2 .. 2.6 s */
    }
}
static int32_t cut_pitch(uint32_t t)            /* CUTOFF, with the SWEEP: a pitch (Q8) */
{
    return (24 * 256 + PV(t, K_CUT) * 215 + ((int32_t)pv[G_SWEEP] - 50) * 205);
}
static uint32_t echo_frames(void)
{
    uint32_t f = 110250u * echo_ticks[pv[G_TIME] % ECHO_DIVS] / bpm_now();
    return f > ECHO_N - 2400u ? ECHO_N - 2400u : f;
}

static void sound_publish(void)
{
    for (uint32_t t = 0; t < NSYN; t++) {
        vpar_t p;
        uint32_t w = PV(t, K_WAVE);
        p.saw_q15 = w < 50u ? (int32_t)(50u - w) * 655 : 0;
        p.pulse_q15 = w < 50u ? (int32_t)w * 655 : Q15;
        p.noise_q15 = w > 85u ? (int32_t)(w - 85u) * 1300 : 0;
        p.pw = (uint32_t)(32768u - PV(t, K_PW) * 276u) << 16;   /* 50 % .. 8 % */
        p.sub_q15 = PV(t, K_SUB) * 327;
        p.cut_q8 = cut_pitch(t);
        p.k_q15 = PV(t, K_RESO) * 1290;
        p.envmod_q8 = PV(t, K_EMOD) * 154;      /* .. 60 semitones */
        p.att_step = (uint32_t)Q15 / blocks_of(att_ms(t));
        p.dec_fall = (int32_t)fall_q24[dec_index(t, K_DEC)];
        p.rel_fall = (int32_t)fall_q24[dec_index(t, K_REL)];
        p.sus_q15 = PV(t, K_SUS) * 327;
        p.lfo_inc = lfo_mhz(t) * 1558u;
        p.lfo_q15 = PV(t, K_LDEPTH) * 327;
        p.lfo_target = PV(t, K_LTGT) % LFO_TARGETS;
        vpar[t] = p;
        trk_reg[t] = t == 0u ? -12 : t == 1u ? 0 : 12;
    }
    dpar_t d;
    for (uint32_t i = 0; i < NDRUM; i++) d.lev_q15[i] = 0;
    d.lev_q15[D_BD] = PV(T606, K_WAVE) * 150;
    d.lev_q15[D_SD] = PV(T606, K_PW) * 120;
    d.lev_q15[D_LT] = d.lev_q15[D_HT] = PV(T606, K_SUB) * 240;
    d.lev_q15[D_CH] = PV(T606, K_RESO) * 420;
    d.lev_q15[D_OH] = PV(T606, K_RESO) * 320;
    d.lev_q15[D_CY] = PV(T606, K_RESO) * 110;
    d.bd_fall = fall1_q30[ms_index(drum_ms(K_ATT, PV(T606, K_ATT)))];
    d.sd_fall = fall1_q30[ms_index(drum_ms(K_DEC, PV(T606, K_DEC)))];
    d.oh_fall = fall1_q30[ms_index(drum_ms(K_SUS, PV(T606, K_SUS)))];
    d.cy_fall = fall1_q30[ms_index(drum_ms(K_REL, PV(T606, K_REL)))];
    d.tom_fall = fall1_q30[ms_index(320)];
    d.ch_fall = fall1_q30[ms_index(55)];
    static const uint8_t tk[4] = {K_LRATE, K_LDEPTH, K_LTGT, K_EMOD};
    for (uint32_t i = 0; i < 4u; i++) d.tune_q8[i] = ((int32_t)PV(T606, tk[i]) - 50) * 1536 / 50;   /* +-6 semitones */
    dpar = d;
    for (uint32_t t = 0; t < NTRK; t++) {
        trk_len[t] = PV(t, K_LEN);
        trk_rate[t] = PV(t, K_RATE);
        trk_shift[t] = PV(t, K_SHIFT);
        send_q15[t] = PV(t, K_SEND) * 327;
    }
    fx_bpm = bpm_now();
    echo_len_q8 = echo_frames() << 8;
    echo_fb_q15 = pv[G_FB] * 330;
    echo_tone_k = lpk_of(60 * 256 + pv[G_TONE] * 170);
    rev_size_q15 = pv[G_REVERB] * 327;
    swing_pct = pv[G_SWING];
    fill_q8 = pv[G_FILL] > 100u ? (pv[G_FILL] - 100u) * 256u / 100u : 0u;
    thin_q8 = pv[G_FILL] < 100u ? (100u - pv[G_FILL]) * 256u / 100u : 0u;
    for (uint32_t t = 0; t < NTRK; t++) vol_q15[t] = PV(t, K_VOL) * 410;   /* (80: as it was; 100: a little louder) */
    width_q15 = pv[G_WIDTH] * 327;
    midi_out_on = pv[G_MIDIOUT];
    clk_tempo = pv[G_TEMPO];
    midi_ch = pv[G_CH];
    level_q15 = 17000;
}

/* ---------------------------------------------------------------------------------------------- the dub desk
 * The 27 keys (outside GLO). White keys, left: ECHO throws A B C 606, then REVERB throws A B C 606. The black keys
 * among them: MUTE A B C 606 (a press: on, a press: off; the dry goes, the echoes ring on). Then SNARE (a snare hit,
 * all of it into the reverb), FREEZE, RUNAWAY, DIVE, SIREN, DROP, HALF, DOUBLE; the black keys there: NEW pattern A B C 606 (at the
 * next loop). The throws and the effects last as long as the key is held; with SEL's LATCH, until pressed again. */
enum { A_NONE, A_ECHO, A_REVERB, A_MUTE, A_SNARE, A_FREEZE, A_RUN, A_DIVE, A_SIREN, A_DROP, A_HALF, A_DOUBLE, A_NEW,
       A_BACK };
static const struct { uint8_t act, trk; } keymap[27] = {
    {A_ECHO, 0}, {A_MUTE, 0}, {A_ECHO, 1}, {A_MUTE, 1}, {A_ECHO, 2}, {A_MUTE, 2}, {A_ECHO, 3},      /* F3 .. B3 */
    {A_REVERB, 0}, {A_MUTE, 3}, {A_REVERB, 1}, {A_BACK, 0}, {A_REVERB, 2}, {A_REVERB, 3},         /* C4 .. F4 */
    {A_NEW, 0}, {A_SNARE, 0}, {A_NEW, 1}, {A_FREEZE, 0}, {A_NEW, 2}, {A_RUN, 0},                    /* F#4 .. B4 */
    {A_DIVE, 0}, {A_NEW, 3}, {A_SIREN, 0}, {A_NONE, 0}, {A_DROP, 0}, {A_HALF, 0}, {A_NONE, 0},     /* C5 .. F#5 */
    {A_DOUBLE, 0},                                                                                  /* G5 */
};
static const char *const act_names[] = {"", "ECHO", "REVERB", "MUTE", "REVERB SNARE", "FREEZE", "RUNAWAY", "DIVE",
                                        "SIREN", "DROP", "HALF SPEED", "DOUBLE SPEED", "NEW PATTERN", "BACK TO THE KEPT"};
static uint32_t desk_lit;                       /* the keys whose action is on (their LEDs) */
static const char *message;
static uint32_t message_at;
static void say(const char *text) { message = text; message_at = fm1_ms; }
static char amsg[40];

static volatile uint32_t *act_var(uint8_t act)
{
    switch (act) {
    case A_ECHO: return &desk_echo;
    case A_REVERB: return &desk_rev;
    case A_MUTE: return &desk_mute;
    case A_FREEZE: return &desk_freeze;
    case A_RUN: return &desk_run;
    case A_DIVE: return &desk_dive;
    case A_SIREN: return &desk_siren;
    case A_DROP: return &desk_drop;
    case A_HALF: return &desk_half;
    case A_DOUBLE: return &desk_double;
    default: return 0;
    }
}
static void desk_set(uint32_t k, uint8_t on)
{
    uint8_t act = keymap[k].act, t = keymap[k].trk;
    volatile uint32_t *v = act_var(act);
    if (!v) return;
    uint32_t bit = act == A_ECHO || act == A_REVERB || act == A_MUTE ? 1u << t : 1u;
    if (on) *v |= bit; else *v &= ~bit;
    if (on) desk_lit |= 1u << k; else desk_lit &= ~(1u << k);
}
/* ---------------------------------------------------------------------------------------------- the dub loop
 * REC: your moves on the desk are recorded into a loop of two bars, for as long as REC stays on (REC again: off); the
 * loop plays them back every two bars, while recording too (a key under your hand is never overruled), and after.
 * REC again later: more on top. Hold REC: the loop cleared. The throws, mutes and effects snap to the nearest 1/16 (on the
 * swung grid, as the tracks play), so a press a little late still catches the hit it was aimed at, every time; each
 * lasts at least a 1/16. SWEEP and FILL are knob moves: recorded as they are turned. NEW and BACK are not recorded. */
#define DUB_TICKS 192u                          /* two bars of 24 ticks a quarter */
#define DUB_N 256u
enum { DK_SET, DK_SNARE, DK_SWEEP, DK_FILL };
static struct { uint8_t tick, kind, a, b; } dub[DUB_N];
static uint32_t dub_n, dub_last;
static uint8_t dub_rec, dub_auto;
static uint32_t dub_on_at[27];                  /* where a recorded key went on (unwrapped, quantized); ~0: not on */
static uint32_t dub_q16(uint32_t abs)           /* the nearest 1/16 of the swung grid, unwrapped ticks */
{
    uint32_t late = (pv[G_SWING] - 50u) * 6u / 50u, g = abs / 6u, best = abs, bd = ~0u;
    for (uint32_t k = g ? g - 1u : 0u; k <= g + 1u; k++) {
        uint32_t p = k * 6u + (k & 1u ? late : 0u), d = p > abs ? p - abs : abs - p;
        if (d < bd) { bd = d; best = p; }
    }
    return best;
}
static void dub_put(uint32_t abs, uint8_t kind, uint8_t a, uint8_t b)
{
    uint8_t tk = (uint8_t)(abs % DUB_TICKS);
    if (kind == DK_SWEEP || kind == DK_FILL)    /* (a knob turned fast: one value a tick) */
        for (uint32_t i = dub_n; i-- > 0;) if (dub[i].tick == tk && dub[i].kind == kind) { dub[i].b = b; return; }
    if (dub_n >= DUB_N) return;
    dub[dub_n].tick = tk; dub[dub_n].kind = kind; dub[dub_n].a = a; dub[dub_n].b = b;
    dub_n++;
}
static void dub_note(uint8_t kind, uint8_t a, uint8_t b)   /* a move by hand: into the loop while REC records */
{
    if (!dub_rec || dub_auto || !clk_run) return;
    uint32_t now = clk_tick;
    if (kind == DK_SET) {
        if (b) { uint32_t q = dub_q16(now); dub_on_at[a] = q; dub_put(q, DK_SET, a, 1); }
        else {
            uint32_t on = dub_on_at[a], off = now;
            if (on != ~0u && off < on + 6u) off = on + 6u;   /* (at least a 1/16) */
            dub_on_at[a] = ~0u;
            dub_put(off, DK_SET, a, 0);
        }
    } else if (kind == DK_SNARE) dub_put(dub_q16(now), kind, a, b);
    else dub_put(now, kind, a, b);
}
static void dub_rec_done(void)                  /* the pass is over: what is still held ends where it was let go */
{
    for (uint32_t k = 0; k < 27u; k++)
        if (dub_on_at[k] != ~0u) { uint32_t e = clk_tick; dub_put(e > dub_on_at[k] + 6u ? e : dub_on_at[k] + 6u, DK_SET, (uint8_t)k, 0); dub_on_at[k] = ~0u; }
    dub_rec = 0;
}
static void desk_set(uint32_t k, uint8_t on);
static void dub_play(uint32_t keys_down)        /* each pass of the main loop: the moves of the ticks gone by */
{
    static uint8_t seen;
    if (!clk_run) { seen = 0; if (dub_rec) dub_rec_done(); return; }
    uint32_t now = clk_tick;
    uint32_t from = seen && now >= dub_last ? dub_last + 1u : now;   /* (a new start: from where the clock is) */
    if (now >= from && now - from > DUB_TICKS) from = now - DUB_TICKS;
    seen = 1;
    dub_auto = 1;
    for (uint32_t t = from; t <= now; t++) {
        uint8_t tk = (uint8_t)(t % DUB_TICKS);
        for (uint32_t i = 0; i < dub_n; i++) {
            if (dub[i].tick != tk) continue;
            switch (dub[i].kind) {
            case DK_SET: if (!(keys_down >> dub[i].a & 1u)) desk_set(dub[i].a, dub[i].b); break;   /* (not under your hand) */
            case DK_SNARE: rev_snares++; break;
            case DK_SWEEP: pv[G_SWEEP] = dub[i].b; break;
            default: pv[G_FILL] = dub[i].b; break;
            }
        }
    }
    dub_auto = 0;
    dub_last = now;
}
static void dub_clear(uint32_t keys_down)
{
    dub_n = 0;
    if (dub_rec) { dub_rec = 0; }
    for (uint32_t k = 0; k < 27u; k++) {
        dub_on_at[k] = ~0u;
        if ((desk_lit >> k & 1u) && keymap[k].act != A_MUTE && !(keys_down >> k & 1u) && !latch_on) desk_set(k, 0);
    }
}

static void desk_action(uint32_t k, uint8_t down)
{
    if (k >= 27u) return;
    uint8_t act = keymap[k].act, t = keymap[k].trk;
    if (act == A_NONE) return;
    if (down) {
        char *p = put_str(amsg, act_names[act]);
        if (act == A_ECHO || act == A_REVERB || act == A_MUTE || act == A_NEW) put_str(put_str(p, " "), trk_names[t]);
        say(amsg);
    }
    if (act == A_SNARE) { if (down) { rev_snares++; dub_note(DK_SNARE, 0, 0); } return; }
    if (act == A_NEW) { if (down) new_pattern(t); return; }
    if (act == A_BACK) {
        if (!down) return;
        if (!kept.ok) { say("NOTHING KEPT: TAP SAVE FIRST"); return; }
        if (clk_run) { back_pending = 0x0F; say("BACK TO THE KEPT, AT EACH LOOP"); }
        else { for (uint32_t i = 0; i < NTRK; i++) back_one(i); say("BACK TO THE KEPT"); }
        return;
    }
    uint8_t is_on = desk_lit >> k & 1u;
    if (act == A_MUTE || latch_on) {            /* a toggle */
        if (down) { desk_set(k, (uint8_t)!is_on); dub_note(DK_SET, (uint8_t)k, (uint8_t)!is_on); }
        return;
    }
    desk_set(k, down);                          /* held */
    dub_note(DK_SET, (uint8_t)k, down);
}
static void latch_off(uint32_t keys_down)
{
    for (uint32_t k = 0; k < 27u; k++)
        if ((desk_lit >> k & 1u) && keymap[k].act != A_MUTE && !(keys_down >> k & 1u)) desk_set(k, 0);
}

/* ---------------------------------------------------------------------------------------------- MIDI in
 * A note from F3 to G5 is the key of the desk it falls on; CC 74 the SWEEP, CC 1 (the mod wheel) the FILL */
static void live_note(uint32_t on, uint32_t note, uint32_t vel)
{
    (void)vel;
    if (note >= 53u && note < 80u) desk_action(note - 53u, (uint8_t)on);
}
static void live_panic(void)
{
    for (uint32_t k = 0; k < 27u; k++) if (keymap[k].act != A_MUTE) desk_set(k, 0);
}
static void midi_cc(uint32_t n, uint32_t v)
{
    if (n == 74u) { pv[G_SWEEP] = (uint8_t)(v * 100u / 127u); dub_note(DK_SWEEP, 0, pv[G_SWEEP]); }
}

/* -------------------------------------------------------------------------------------------- the screen
 * The classic look (look.h): black, a grid of dots, small capitals, thin lines, one colour: SOMNOLENT's is a green,
 * the green of an old scope at night. The pictures: the four tracks as steps; the pattern; the loops drifting apart;
 * the voice's wave and filter; the envelope; the LFO; the echo's repeats and the reverb; the notes of the scale. */
#define LK_SIGNAL RGB(96, 214, 140)
#include "look.h"
#include "somnolent_boot_logo.h"
#define BOOT_LOGO_MS 1800u
#define LK_GREY RGB(168, 168, 162)

enum { P_HOME, P_FX, P_EDIT, P_ENV, P_LFO, P_ARP, P_SEQ, P_GLO };
static uint8_t sel_trk, fx_page2, glo_page2, home_page2;

#if !BOARD_SMK37
static uint8_t read_battery_level(uint32_t now)
{
    static uint32_t last_read;
    static int32_t average;
    static uint8_t level = UINT8_MAX;
    if (now - last_read >= 250u) {
        last_read = now;
        int32_t raw = fm1_adc_read(FM1_ADC_BATT);
        if (raw > 0) {
            average = average ? average + (raw * 16 - average) / 4 : raw * 16;
            level = average >= 591 * 16 ? 3 : average >= 561 * 16 ? 2 : average >= 531 * 16 ? 1 : 0;
        }
    }
    return level;
}
#endif

static void draw_boot_logo(void)
{
    lcd_fill(0, 0, 240, 240, LK_BG);
    uint32_t run = 0, remaining = 0;
    uint16_t color = 0;
    for (uint32_t y = 0; y < BOOT_LOGO_HEIGHT; y += cv_h) {
        cv_begin(BOOT_LOGO_WIDTH, BOOT_LOGO_HEIGHT - y, LK_BG);
        uint16_t *pixel = cv_px;
        uint32_t pixels = cv_w * cv_h;
        while (pixels) {
            if (!remaining) {
                remaining = boot_logo_runs[run++];
                color = swap16(boot_logo_runs[run++]);
            }
            uint32_t count = remaining < pixels ? remaining : pixels;
            remaining -= count;
            pixels -= count;
            while (count--) *pixel++ = color;
        }
        cv_blit(BOOT_LOGO_X, BOOT_LOGO_Y + y);
    }
    lk_footer("V" APP_VER, LK_DIM);
}

static void fmt(char *b, int32_t v, const char *unit) { put_str(put_num(b, v, 0), unit); }
static void fmt_ms(char *b, uint32_t ms)
{
    if (ms < 1000u) { fmt(b, (int32_t)ms, " MS"); return; }
    char *p = put_num(b, (int32_t)(ms / 1000u), 0);
    if (ms < 10000u && ms % 1000u) { *p++ = '.'; *p++ = (char)('0' + ms % 1000u / 100u); }
    put_str(p, " S");
}
static void fmt_mhz(char *b, uint32_t mhz)
{
    char *p = put_num(b, (int32_t)(mhz / 1000u), 0);
    *p++ = '.'; *p++ = (char)('0' + mhz % 1000u / 100u);
    if (mhz < 1000u) *p++ = (char)('0' + mhz % 100u / 10u);
    put_str(p, " HZ");
}
static void fmt_hz(char *b, int32_t pitch)
{
    uint32_t hz = pitch_hz_q8(pitch) >> 8;
    if (hz < 1000u) { fmt(b, (int32_t)hz, " HZ"); return; }
    char *p = put_num(b, (int32_t)(hz / 1000u), 0);
    if (hz < 10000u) { *p++ = '.'; *p++ = (char)('0' + hz % 1000u / 100u); }
    put_str(p, " KHZ");
}

/* --- a setting's name and its value as words */
static const char *param_label(uint8_t id)
{
    if (id >= G_TIME) {
        static const char *const g[] = {"TIME", "FEEDBACK", "TONE", "REVERB", "KEY", "SCALE", "TEMPO", "SWING",
                                        "MIDI CH", "SYNC", "MIDI OUT", "WIDTH", "SWEEP", "FILL"};
        return g[id - G_TIME];
    }
    uint32_t t = id / NK, k = id % NK;
    if (t == T606) {
        static const char *const d[NK] = {"-", "KICK", "SNARE", "TOMS", "HATS", "KICK", "SNARE", "OPEN HAT", "CYMBAL",
                                          "KICK", "SNARE", "TOMS", "HATS", "DENSITY", "OFFBEAT", "ACCENT", "VARY",
                                          "LENGTH", "RATE", "MUTATE", "SHIFT", "606", "606"};
        return d[k];
    }
    static const char *const s[NK] = {"CUTOFF", "WAVE", "PW", "SUB", "RESO", "ATTACK", "DECAY", "SUSTAIN", "RELEASE",
                                      "RATE", "DEPTH", "TO", "ENV MOD", "DENSITY", "GLIDE", "ACCENT", "RANGE",
                                      "LENGTH", "RATE", "MUTATE", "SHIFT", "A", "A"};
    if (k == K_CUT) { static char c[12]; put_str(put_str(c, "CUTOFF "), trk_names[t]); return c; }
    if (k == K_SEND || k == K_VOL) return trk_names[t];
    return s[k];
}
static void fmt_param(char *b, uint8_t id)
{
    uint8_t v = pv[id];
    if (id >= G_TIME) {
        switch (id) {
        case G_TIME: put_str(b, echo_names[v % ECHO_DIVS]); return;
        case G_KEY: put_str(b, pc_names[v % 12u]); return;
        case G_SCALE: put_str(b, scales[v % SCALE_COUNT].name); return;
        case G_TEMPO: fmt(b, (int32_t)bpm_now(), clk_ext() ? " MIDI" : " BPM"); return;
        case G_SWING: if (v == 50u) put_str(b, "STRAIGHT"); else fmt(b, v, "%"); return;
        case G_CH: if (v) fmt(b, v, ""); else put_str(b, "OMNI"); return;
        case G_SYNC: put_str(b, v ? "INTERNAL" : "AUTO"); return;
        case G_TONE: fmt_hz(b, 60 * 256 + v * 170); return;
        case G_REVERB: put_str(b, v < 34u ? "SHORT" : v < 67u ? "MEDIUM" : "LONG"); return;
        case G_SWEEP: if (v == 50u) put_str(b, "0"); else put_num(b, (int32_t)v - 50, 1); return;
        case G_MIDIOUT: put_str(b, v ? "ON" : "OFF"); return;
        case G_WIDTH: if (!v) put_str(b, "MONO"); else fmt(b, v, "%"); return;
        case G_FILL: if (v == 100u) put_str(b, "NORMAL"); else put_str(put_num(put_str(b, v > 100u ? "FILL " : "THIN "), v > 100u ? v - 100 : 100 - v, 0), "%"); return;
        default: if (!v) put_str(b, "OFF"); else fmt(b, v, "%"); return;
        }
    }
    uint32_t t = id / NK, k = id % NK;
    if (k == K_LEN) { fmt(b, v, v == 1u ? " STEP" : " STEPS"); return; }
    if (k == K_RATE) { put_str(b, rate_names[v % RATES]); return; }
    if (k == K_SHIFT) { if (!v) put_str(b, "NONE"); else fmt(b, v, v == 1u ? " STEP" : " STEPS"); return; }
    if (t == T606) {
        if (k >= K_ATT && k <= K_REL) { fmt_ms(b, drum_ms(k, v)); return; }
        if (k >= K_LRATE && k <= K_EMOD) { int32_t c = ((int32_t)v - 50) * 6 / 50; if (!c) put_str(b, "0"); else put_str(put_num(b, c, 1), " ST"); return; }
        if (!v) put_str(b, "OFF"); else fmt(b, v, "%");
        return;
    }
    switch (k) {
    case K_CUT: fmt_hz(b, cut_pitch(t)); return;
    case K_WAVE:
        if (v == 0u) put_str(b, "SAW");
        else if (v < 50u) put_str(put_num(b, (int32_t)v * 2, 0), "% PULSE");
        else if (v <= 85u) put_str(b, "PULSE");
        else put_str(put_num(put_str(b, "PULSE+NOISE "), (int32_t)(v - 85u) * 100 / 15, 0), "%");
        return;
    case K_PW: fmt(b, 50 - (int32_t)v * 42 / 100, "%"); return;
    case K_ATT: fmt_ms(b, att_ms(t)); return;
    case K_DEC: case K_REL: fmt_ms(b, time_ms[dec_index(t, k)]); return;
    case K_LRATE: fmt_mhz(b, lfo_mhz(t)); return;
    case K_LTGT: put_str(b, lfo_target_names[v % LFO_TARGETS]); return;
    case K_RANGE: fmt(b, 3 + v * 10 / 100, " NOTES"); return;
    default: if (!v) put_str(b, "OFF"); else fmt(b, v, "%"); return;
    }
}
static uint8_t param_off(uint8_t id)
{
    uint32_t t = id / NK, k = id % NK;
    if (id >= G_TIME) return (id == G_FB && !pv[id]) || (id == G_MIDIOUT && !pv[id]);
    if (id % NK == K_VOL) return !pv[id];
    if (t != T606 && (k == K_SUB || k == K_LDEPTH || k == K_EMOD || k == K_MUT || k == K_SEND)) return !pv[id];
    if (t != T606 && k == K_PW) return PV(t, K_WAVE) == 0u;
    if (t != T606 && (k == K_LRATE || k == K_LTGT)) return !PV(t, K_LDEPTH);
    if (t == T606 && (k == K_WAVE || k == K_PW || k == K_SUB || k == K_RESO || k == K_MUT || k == K_SEND)) return !pv[id];
    return 0;
}
static void param_cell(uint32_t k, uint8_t id, uint8_t hot)
{
    char v[28];
    fmt_param(v, id);
    const pdef_t *d = &pdef[id];
    int32_t bar = param_discrete(id) ? -1 : (pv[id] - d->lo) * 256 / (d->hi - d->lo);
    lk_cell(k, param_label(id), v, bar, hot, param_off(id));
}

static void lk_circle(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t x = r, y = 0, e = 1 - r;
    while (x >= y) {
        cv_pset(cx + x, cy + y, c); cv_pset(cx - x, cy + y, c); cv_pset(cx + x, cy - y, c); cv_pset(cx - x, cy - y, c);
        cv_pset(cx + y, cy + x, c); cv_pset(cx - y, cy + x, c); cv_pset(cx + y, cy - x, c); cv_pset(cx - y, cy - x, c);
        y++;
        if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
    }
}
static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c); cv_rect(x, y + h - 1, w, 1, c); cv_rect(x, y, 1, h, c); cv_rect(x + w - 1, y, 1, h, c);
}

/* a voice's pattern in a box: a short bar a note, its height the pitch; a slide a line into it; an accent brighter */
static void draw_syn_steps(uint32_t t, int32_t x0, int32_t y0, int32_t w, int32_t h, uint8_t dim)
{
    uint32_t len = PV(t, K_LEN);
    int32_t lo = 999, hi = -999, n = scale_now.size ? scale_now.size : 7;
    for (uint32_t i = 0; i < len; i++) {
        step_t s = pat_syn[t][(i + PV(t, K_SHIFT)) % len];
        if (!(s.f & SF_ON)) continue;
        int32_t p = s.deg + s.oct * n;
        if (p < lo) lo = p;
        if (p > hi) hi = p;
    }
    if (lo > hi) { lo = 0; hi = 1; }
    if (hi - lo < 4) { hi = lo + 4; }
    int32_t cw = w / (int32_t)len, px = -1, py = 0, cur = step_pub[t];
    if (cw < 2) cw = 2;
    for (uint32_t i = 0; i < len; i++) {
        step_t s = pat_syn[t][(i + PV(t, K_SHIFT)) % len];
        int32_t x = x0 + (int32_t)i * cw;
        uint8_t now = cur == (int32_t)i;
        if (!(s.f & SF_ON)) { cv_rect(x + 1, y0 + h - 1, cw - 2 > 0 ? cw - 2 : 1, 1, now ? LK_SIGNAL : LK_FAINT); px = -1; continue; }
        int32_t p = s.deg + s.oct * n, y = y0 + h - 3 - (p - lo) * (h - 4) / (hi - lo);
        uint16_t c = now ? LK_SIGNAL : dim ? LK_FAINT : s.f & SF_ACC ? LK_INK : LK_GREY;
        if ((s.f & SF_GLIDE) && px >= 0) cv_line(px, py, x + 1, y, dim ? LK_FAINT : LK_DIM);
        cv_rect(x + 1, y, cw - 2 > 0 ? cw - 2 : 1, s.f & SF_ACC ? 3 : 2, c);
        px = x + cw - 2; py = y;
    }
}
/* the 606's pattern: a row a drum, a dot a hit */
static void draw_drum_steps(int32_t x0, int32_t y0, int32_t w, int32_t h, uint8_t dim, uint8_t names)
{
    uint32_t len = PV(T606, K_LEN);
    static const uint8_t order[NDRUM] = {D_CY, D_OH, D_CH, D_HT, D_LT, D_SD, D_BD};
    static const char *const dn[NDRUM] = {"BD", "SD", "LT", "HT", "CY", "OH", "CH"};
    int32_t rh = h / (int32_t)NDRUM, cw = w / (int32_t)len, cur = step_pub[T606];
    if (cw < 2) cw = 2;
    for (uint32_t r = 0; r < NDRUM; r++) {
        uint32_t d = order[r];
        int32_t y = y0 + (int32_t)r * rh;
        if (names) lk_label(x0 - 18, y + rh / 2 - 4, dn[d], LK_DIM);
        for (uint32_t i = 0; i < len; i++) {
            uint8_t m = pat_drum[(i + PV(T606, K_SHIFT)) % len];
            int32_t x = x0 + (int32_t)i * cw;
            uint8_t now = cur == (int32_t)i;
            if (m >> d & 1u) {
                uint16_t c = now ? LK_SIGNAL : dim ? LK_FAINT : m & D_ACC ? LK_INK : LK_GREY;
                cv_rect(x + 1, y + (rh > 4 ? rh / 2 - 1 : 0), cw - 2 > 0 ? cw - 2 : 1, rh > 4 ? 3 : 2, c);
            }
        }
    }
}

/* --- HOME: the four tracks, one lane each: the letter (green while thrown to the echo), the steps, the step
 * playing green. The track SELECT shows has a box. A muted track grey. */
static void draw_levels_pic(void)            /* HOME 2: four faders, each with its track's level now */
{
    lk_pic_begin();
    int32_t W = (int32_t)LK_W;
    for (uint32_t t = 0; t < NTRK; t++) {
        int32_t x = (int32_t)t * (W / 4) + 8, w = W / 4 - 16, v = PV(t, K_VOL), h = v * 96 / 100;
        int32_t now = clampi(mul15(env_pub[t] > Q15 ? Q15 : env_pub[t], vol_q15[t]) * 96 / 32768, 0, h);
        uint8_t muted = desk_mute >> t & 1u;
        box(x, 108 - 96, w, 97, LK_FAINT);
        if (h) cv_rect(x + 2, 108 - h, w - 4, h, lk_blend(LK_BG, LK_INK, 60));
        if (now > 1 && !muted) cv_rect(x + 2, 108 - now, w - 4, now, LK_SIGNAL);
        cv_rect(x - 2, 108 - h, w + 4, 2, v ? LK_INK : LK_DIM);
        lk_label(x + w / 2 - text_w(&LK_TINY, trk_names[t]) / 2, 114, trk_names[t], muted ? LK_FAINT : v ? LK_INK : LK_DIM);
    }
    lk_pic_end();
}
static void draw_home_pic(void)
{
    if (home_page2) { draw_levels_pic(); return; }
    lk_pic_begin();
    for (uint32_t t = 0; t < NTRK; t++) {
        int32_t y = (int32_t)t * 32, lx = 0;
        uint8_t muted = desk_mute >> t & 1u, thrown = (desk_echo | desk_rev) >> t & 1u;
        if (t == sel_trk) box(16, y, (int32_t)LK_W - 16, 30, LK_DIM);
        lk_label(lx, y + 10, t == T606 ? "6" : trk_names[t], thrown ? LK_SIGNAL : muted ? LK_FAINT : t == sel_trk ? LK_INK : LK_DIM);
        if (t < NSYN && trk_oct[t]) {           /* (its octave, when moved) */
            char o[4];
            put_num(o, trk_oct[t], 1);
            lk_label(lx, y + 20, o, LK_SIGNAL);
        }
        if (t == T606) draw_drum_steps(18, y + 2, (int32_t)LK_W - 20, 28, muted, 0);
        else draw_syn_steps(t, 18, y + 3, (int32_t)LK_W - 20, 25, muted);
    }
    lk_pic_end();
}

/* --- ARP (GENERATE): the selected track's pattern, large */
static void draw_gen_pic(void)
{
    lk_pic_begin();
    uint32_t t = sel_trk;
    char b[32];
    put_str(put_num(put_str(b, "SEED "), (int32_t)(seed[t] % 10000u), 0), seed_pending >> t & 1u ? "  NEW AT THE LOOP" : "");
    lk_label(0, 0, b, seed_pending >> t & 1u ? LK_SIGNAL : LK_DIM);
    if (lock_on) lk_label_right((int32_t)LK_W, 0, kept.ok ? "KEPT  LOCKED" : "LOCKED", LK_SIGNAL);
    else if (kept.ok && back_pending) lk_label_right((int32_t)LK_W, 0, "BACK AT THE LOOP", LK_SIGNAL);
    else { put_num(put_str(b, "MUTATIONS "), (int32_t)mutations[t], 0); lk_label_right((int32_t)LK_W, 0, b, LK_FAINT); }
    if (t == T606) draw_drum_steps(20, 14, (int32_t)LK_W - 20, 112, 0, 1);
    else draw_syn_steps(t, 0, 16, (int32_t)LK_W, 108, 0);
    lk_pic_end();
}

/* --- SEQ: the loops drifting apart. Two bars across; each track's loop drawn as cells as long as its steps, a mark
 * where it starts again; the playhead (the transport), the green the track's step now */
static void draw_seq_pic(void)
{
    lk_pic_begin();
    int32_t W = (int32_t)LK_W - 18;
    uint32_t span = 192u;                       /* two bars of ticks */
    for (uint32_t t = 0; t < NTRK; t++) {
        int32_t y = 6 + (int32_t)t * 30;
        uint32_t per = rate_ticks[PV(t, K_RATE) % RATES], len = PV(t, K_LEN), loop = per * len;
        lk_label(0, y + 4, t == T606 ? "6" : trk_names[t], t == sel_trk ? LK_INK : LK_DIM);
        for (uint32_t tk = 0; tk < span; tk += per) {
            int32_t x = 18 + (int32_t)(tk * (uint32_t)W / span), x2 = 18 + (int32_t)((tk + per) * (uint32_t)W / span);
            if (x2 > 18 + W) x2 = 18 + W;
            uint32_t s = tk / per % len;
            uint8_t start = s == 0u;
            uint16_t c = t == sel_trk ? LK_GREY : LK_FAINT;
            cv_rect(x, y + 14, x2 - x - 1 > 0 ? x2 - x - 1 : 1, 2, c);
            if (start) cv_rect(x, y + 2, 1, 16, t == sel_trk ? LK_INK : LK_DIM);
        }
        (void)loop;
    }
    if (clk_run) {
        int32_t x = 18 + (int32_t)(clk_tick % span * (uint32_t)W / span);
        cv_rect(x, 0, 1, (int32_t)LK_PIC_H, LK_SIGNAL);
    } else lk_label(18, (int32_t)LK_PIC_H - 10, "PLAY: THE LOOPS GO ROUND", LK_DIM);
    lk_pic_end();
}

/* --- EDIT: a voice's wave (one cycle and a half: saw, pulse, the SUB under them) and its filter's curve; the 606's
 * four levels as the drums */
static void draw_edit_pic(void)
{
    lk_pic_begin();
    int32_t W = (int32_t)LK_W;
    uint32_t t = sel_trk;
    if (t == T606) {
        static const char *const nm[4] = {"KICK", "SNARE", "TOMS", "HATS"};
        static const uint8_t kk[4] = {K_WAVE, K_PW, K_SUB, K_RESO};
        for (uint32_t i = 0; i < 4u; i++) {
            int32_t cx = (int32_t)i * (W / 4) + W / 8, v = PV(T606, kk[i]);
            uint16_t c = v ? LK_INK : LK_FAINT;
            int32_t r = 6 + v * 20 / 100;
            lk_circle(cx, 56, r, c);
            if (i == 1u) for (int32_t k = -r + 3; k < r - 2; k += 3) cv_rect(cx + k, 56 + r - 3, 1, 3, c);
            if (i == 3u) { cv_rect(cx - r, 56, 2 * r + 1, 1, c); }
            lk_circle(cx, 56, 2, env_pub[T606] > 600 && v ? LK_SIGNAL : c);
            lk_label(cx - text_w(&LK_TINY, nm[i]) / 2, 96, nm[i], v ? LK_DIM : LK_FAINT);
        }
        lk_pic_end();
        return;
    }
    vpar_t p = vpar[t];
    int32_t mid = 32, prev = mid;
    for (int32_t x = 0; x < W; x++) {
        uint32_t ph = (uint32_t)x * (0xFFFFFFFFu / (uint32_t)W) * 2u, phs = (uint32_t)x * (0xFFFFFFFFu / (uint32_t)W);
        int32_t s1 = (int32_t)(ph >> 16) - 32768, s2 = (int32_t)((ph + p.pw) >> 16) - 32768;
        int32_t v = mul15(s1, p.saw_q15) + mul15((s1 - s2) >> 1, p.pulse_q15) + mul15(phs < 0x80000000u ? 24000 : -24000, p.sub_q15);
        if (p.noise_q15) v += mul15((int32_t)((uint32_t)x * 2654435761u >> 17) - 16384, p.noise_q15);
        int32_t y = mid - clampi(v, -60000, 60000) * 22 / 50000;
        if (x) cv_line(x - 1, prev, x, y, LK_INK);
        prev = y;
    }
    /* the filter: its response, the cutoff marked, the resonance a peak */
    int32_t base = 120, cut = cut_pub[t], prevy = base;
    lk_hline_dotted(0, W - 1, base, LK_FAINT);
    for (int32_t x = 0; x < W; x++) {
        int32_t f = 24 * 256 + x * 100 * 256 / W;    /* 24 .. 124 semitones */
        int32_t d = (f - cut) / 64;                  /* quarter semitones from the cutoff */
        int32_t g = d <= 0 ? 40 : 40 - d * d / 60;   /* (flat, then falling 24 dB an octave: drawn, not computed) */
        if (d > 0) g = 40 - d * 2 / 3;
        int32_t pk = PV(t, K_RESO), bump = d > -40 && d < 30 ? pk * (40 - (d < 0 ? -d : d)) / 140 : 0;
        int32_t y = base - clampi(g + bump, 0, 70) ;
        if (x) cv_line(x - 1, prevy, x, y, LK_GREY);
        prevy = y;
    }
    int32_t cx = (cut - 24 * 256) * W / (100 * 256);
    if (cx >= 0 && cx < W) cv_rect(cx, base - 76, 1, 4, LK_SIGNAL);
    lk_pic_end();
}

/* --- ENV: the ADSR of a note held a beat (or the 606's four decays); a dot: the envelope now */
static void draw_env_pic(void)
{
    lk_pic_begin();
    int32_t W = (int32_t)LK_W, base = 116, H = 96;
    uint32_t t = sel_trk;
    lk_hline_dotted(0, W - 1, base, LK_FAINT);
    if (t == T606) {
        static const uint8_t kk[4] = {K_ATT, K_DEC, K_SUS, K_REL};
        static const char *const nm[4] = {"KICK", "SNARE", "OPEN HAT", "CYMBAL"};
        static const uint16_t ink[4] = {LK_INK, LK_GREY, LK_DIM, RGB(84, 84, 82)};
        for (uint32_t i = 0; i < 4u; i++) {     /* (each fall from its own height; the names, top right, the same ink) */
            uint32_t ms = drum_ms(kk[i], PV(T606, kk[i]));
            int32_t len = (int32_t)(ms * (uint32_t)W / 2700u), y0 = base - H + 24 + (int32_t)i * 14, prev = y0;
            for (int32_t x = 0; x < len && x < W; x++) {
                int32_t y = base - (base - y0) * (len - x) * (len - x) / (len * len);
                if (x) cv_line(x - 1, prev, x, y, ink[i]);
                prev = y;
            }
            cv_rect(W - 82, 6 + (int32_t)i * 12, 8, 1, ink[i]);
            lk_label(W - 70, 2 + (int32_t)i * 12, nm[i], ink[i]);
        }
        lk_label_right(W, base + 2, "2.7 S", LK_FAINT);
        lk_pic_end();
        return;
    }
    uint32_t total = 3000u, held = 1200u, a = att_ms(t);
    int32_t prev = base, e = 0, sus = PV(t, K_SUS) * 327;
    int32_t fd = (int32_t)(fall_q24[dec_index(t, K_DEC)] >> 9), fr = (int32_t)(fall_q24[dec_index(t, K_REL)] >> 9);
    uint32_t bl = total * 2756u / 1000u / (uint32_t)W, step = (uint32_t)Q15 / blocks_of(a);
    uint8_t st = 0;
    for (int32_t x = 0; x < W; x++) {
        uint32_t ms = (uint32_t)x * total / (uint32_t)W;
        for (uint32_t k = 0; k < bl; k++) {
            if (ms < held) {
                if (st == 0) { e += (int32_t)step; if (e >= Q15) { e = Q15; st = 1; } }
                else e = sus + (int32_t)(((int64_t)(e - sus) * fd) >> 15);
            } else e = (int32_t)(((int64_t)e * fr) >> 15);
        }
        int32_t y = base - e * H / 32768;
        if (x) cv_line(x - 1, prev, x, y, LK_INK);
        prev = y;
    }
    int32_t hx = (int32_t)(held * (uint32_t)W / total);
    for (int32_t yy = base - H; yy < base; yy += 3) cv_pset(hx, yy, LK_FAINT);
    lk_label(hx + 4, 2, "GATE OFF", LK_FAINT);
    int32_t now = env_pub[t];
    cv_rect(W - 4, clampi(base - now * H / 32768, 2, base) - 2, 4, 4, now > 300 ? LK_SIGNAL : LK_FAINT);
    lk_pic_end();
}

/* --- LFO: two seconds of it, the target named; the 606: its four tunings */
static void draw_lfo_pic(void)
{
    lk_pic_begin();
    int32_t W = (int32_t)LK_W, mid = 60;
    uint32_t t = sel_trk;
    if (t == T606) {
        static const uint8_t kk[4] = {K_LRATE, K_LDEPTH, K_LTGT, K_EMOD};
        static const char *const nm[4] = {"KICK", "SNARE", "TOMS", "HATS"};
        lk_hline_dotted(0, W - 1, mid, LK_FAINT);
        for (uint32_t i = 0; i < 4u; i++) {
            int32_t cx = (int32_t)i * (W / 4) + W / 8, d = ((int32_t)PV(T606, kk[i]) - 50) * 40 / 50;
            cv_rect(cx - 8, mid - d, 17, 2, LK_INK);
            cv_rect(cx, d > 0 ? mid - d : mid, 1, d > 0 ? d : -d, LK_DIM);
            lk_label(cx - text_w(&LK_TINY, nm[i]) / 2, 112, nm[i], LK_DIM);
        }
        lk_label(0, 0, "TUNING", LK_DIM);
        lk_pic_end();
        return;
    }
    int32_t depth = PV(t, K_LDEPTH), prev = mid;
    uint32_t mhz = lfo_mhz(t);
    lk_hline_dotted(0, W - 1, mid, LK_FAINT);
    uint32_t px_inc = mhz * (8589935u / (uint32_t)W);   /* (2 s across: a pixel's phase, 2^33 / 1000 / W a mHz) */
    for (int32_t x = 0; x < W; x++) {
        uint32_t ph = (uint32_t)x * px_inc;
        int32_t y = mid - sinq(ph) * (6 + depth * 44 / 100) / 32768;
        if (x) cv_line(x - 1, prev, x, y, depth ? LK_INK : LK_DIM);
        prev = y;
    }
    char b[32];
    put_str(put_str(b, "TO "), lfo_target_names[PV(t, K_LTGT) % LFO_TARGETS]);
    lk_label(0, 0, depth ? b : "DEPTH 0: OFF", depth ? LK_DIM : LK_FAINT);
    lk_label_right(W, 116, "2 S", LK_FAINT);
    if (depth) cv_rect(W - 4, clampi(mid - lfo_pub[t] * 50 / 32768, 4, 120) - 2, 4, 4, LK_SIGNAL);
    lk_pic_end();
}

/* --- FX: the echo's repeats (one sound, then its echoes as long as TIME apart, each as loud as FEEDBACK leaves it,
 * darker with TONE), the reverb under them (a cloud as long as its size); which tracks are thrown, which muted.
 * FX 2: the sends */
static void reverb_cloud(int32_t x0, int32_t x1, int32_t y, int32_t size, uint16_t c)
{
    uint32_t r = 0x2545F491u;                   /* (the same grains every time) */
    int32_t len = (x1 - x0) * (30 + size * 70 / 100) / 100;
    for (int32_t i = 0; i < 260; i++) {
        r = r * 1664525u + 1013904223u;
        int32_t x = (int32_t)(r >> 16) % (x1 - x0), yy = (int32_t)(r >> 8 & 15u) - 7;
        if (x > len || (int32_t)(r & 255u) * len < x * 256) continue;   /* (thinner to the right, as a tail fades) */
        cv_pset(x0 + x, y + yy, x < len / 4 ? c : lk_blend(LK_BG, c, 256 - x * 200 / (len + 1)));
    }
}
static void draw_fx_pic(void)
{
    lk_pic_begin();
    int32_t W = (int32_t)LK_W;
    if (fx_page2) {
        for (uint32_t t = 0; t < NTRK; t++) {
            int32_t x = (int32_t)t * (W / 4) + 8, w = W / 4 - 16, v = PV(t, K_SEND), now = send_pub[t];
            int32_t h = v * 80 / 100, hn = now * 80 / 32768;
            box(x, 104 - 80, w, 81, LK_FAINT);
            if (h) cv_rect(x + 2, 104 - h, w - 4, h, lk_blend(LK_BG, LK_INK, 70));
            if (hn > h) cv_rect(x + 2, 104 - hn, w - 4, hn - h, LK_SIGNAL);
            lk_label(x + w / 2 - text_w(&LK_TINY, trk_names[t]) / 2, 110, trk_names[t], v || now > 300 ? LK_INK : LK_DIM);
        }
        lk_label(0, 0, "ALWAYS TO THE ECHO", LK_DIM);
        lk_pic_end();
        return;
    }
    /* the repeats */
    int32_t base = 62, fb = desk_run ? 110 : pv[G_FB], gap = (int32_t)(echo_frames() * 70u / 44100u);
    if (desk_half) gap *= 2;
    if (desk_double) gap /= 2;
    if (gap < 3) gap = 3;
    int32_t h = 52, x = 2, k = 0;
    while (x < W && h > 1 && k < 40) {
        uint16_t c = k == 0 ? LK_INK : lk_blend(LK_DIM, LK_INK, 256 - k * 40);
        if (k && pv[G_TONE] < 50u) c = lk_blend(c, LK_BG, (50 - (int32_t)pv[G_TONE]) * 2);
        cv_rect(x, base - h, k == 0 ? 2 : 1, h, c);
        x += gap; k++;
        h = h * (fb > 100 ? 100 : fb) / 100;
        if (desk_freeze) h = h < 2 ? 2 : h;
    }
    int32_t el = echo_pub * 52 / 32768;
    if (el > 0) cv_rect(0, base - clampi(el, 0, 52), 1, clampi(el, 0, 52), LK_SIGNAL);
    lk_label(0, 0, desk_freeze ? "FREEZE" : desk_run ? "RUNAWAY" : desk_half ? "HALF SPEED" : desk_double ? "DOUBLE SPEED" : "ECHO",
             desk_freeze || desk_run || desk_half || desk_double ? LK_SIGNAL : LK_DIM);
    /* the reverb */
    reverb_cloud(0, W - 60, 82, pv[G_REVERB], rev_pub > 400 ? lk_blend(LK_GREY, LK_SIGNAL, clampi(rev_pub / 40, 0, 256)) : LK_GREY);
    lk_label(W - 52, 78, "REVERB", LK_DIM);
    /* the desk */
    for (uint32_t t = 0; t < NTRK; t++) {
        int32_t cx = (int32_t)t * (W / 4);
        uint8_t e = desk_echo >> t & 1u, s = desk_rev >> t & 1u, m = desk_mute >> t & 1u;
        lk_label(cx, 96, trk_names[t], m ? LK_FAINT : LK_INK);
        int32_t ex = cx + text_w(&LK_TINY, trk_names[t]) + 6;
        lk_label(ex, 96, "E", e ? LK_SIGNAL : LK_FAINT);
        lk_label(ex + 10, 96, "R", s ? LK_SIGNAL : LK_FAINT);
        if (m) lk_label(cx, 106, "MUTE", LK_DIM);
    }
    /* the dub loop: two bars, a tick where a move goes on, the playhead */
    if (dub_n || dub_rec) {
        int32_t y = 124;
        cv_rect(0, y, W, 1, dub_rec ? lk_blend(LK_BG, LK_SIGNAL, 120) : LK_FAINT);
        for (uint32_t q = 0; q <= 8u; q++) cv_rect((int32_t)q * (W - 1) / 8, y - (q % 4u ? 1 : 2), 1, q % 4u ? 1 : 2, LK_DIM);
        for (uint32_t i = 0; i < dub_n; i++) {
            if (dub[i].kind == DK_SET && !dub[i].b) continue;
            int32_t x = (int32_t)dub[i].tick * (W - 1) / (int32_t)DUB_TICKS;
            cv_rect(x, y - 3, 1, dub[i].kind == DK_SET || dub[i].kind == DK_SNARE ? 3 : 1, LK_INK);
        }
        if (clk_run) cv_rect((int32_t)(clk_tick % DUB_TICKS) * (W - 1) / (int32_t)DUB_TICKS, y - 4, 1, 5, LK_SIGNAL);
    }
    lk_pic_end();
}

/* --- GLO: the twelve notes from the key, the key green, the scale's notes white; the tempo, the swing */
static void draw_glo_pic(void)
{
    lk_pic_begin();
    cv_text(0, 6, &LK_BIG, pc_names[pv[G_KEY] % 12u], LK_SIGNAL, LK_BG);
    lk_label(48, 10, scales[scale_now.scale].name, LK_INK);
    lk_label(48, 22, "THE THREE VOICES IN IT", LK_DIM);
    int32_t cw = (int32_t)LK_W / 12, y = 56, h = 36;
    for (uint32_t i = 0; i < 12u; i++) {
        uint32_t pc = (pv[G_KEY] + i) % 12u;
        int32_t x = (int32_t)i * cw;
        uint8_t in = (uint8_t)scale_contains((uint8_t)pc), root = i == 0;
        uint16_t c = root ? LK_SIGNAL : in ? LK_INK : LK_FAINT;
        if (in || root) cv_rect(x + 2, y, cw - 4, h, c);
        else box(x + 2, y, cw - 4, h, c);
        lk_label(x + 2, y + h + 4, pc_names[pc], root ? LK_SIGNAL : in ? LK_INK : LK_DIM);
    }
    lk_pic_end();
}

/* ------------------------------------------------------------------------------------- knobs and pages */
static int32_t knob_param(uint8_t page, uint32_t k)
{
    uint32_t t = sel_trk;
    static const uint8_t ed[4] = {K_WAVE, K_PW, K_SUB, K_RESO};
    static const uint8_t en[4] = {K_ATT, K_DEC, K_SUS, K_REL};
    static const uint8_t lf[4] = {K_LRATE, K_LDEPTH, K_LTGT, K_EMOD};
    static const uint8_t ge[4] = {K_DENS, K_GLIDE, K_ACC, K_RANGE};
    static const uint8_t sq[4] = {K_LEN, K_RATE, K_MUT, K_SHIFT};
    switch (page) {
    case P_HOME: return home_page2 ? PID(k, K_VOL) : k < 3u ? PID(k, K_CUT) : PID(T606, K_DENS);
    case P_EDIT: return PID(t, ed[k & 3u]);
    case P_ENV: return PID(t, en[k & 3u]);
    case P_LFO: return PID(t, lf[k & 3u]);
    case P_ARP: return PID(t, ge[k & 3u]);
    case P_SEQ: return PID(t, sq[k & 3u]);
    case P_FX: return fx_page2 ? PID(k, K_SEND) : (int32_t)(G_TIME + k);
    case P_GLO: return glo_page2 ? (int32_t)(G_CH + k) : k == 0u ? G_KEY : k == 1u ? G_SCALE : k == 2u ? G_TEMPO : G_SWING;
    default: return -1;
    }
}
static int32_t step_clamp(int32_t v, int32_t d, int32_t lo, int32_t hi)
{
    v += d;
    return v < lo ? lo : v > hi ? hi : v;
}
static void param_turn(uint8_t id, int32_t d)
{
    if (!d || id >= NP) return;
    if (id == G_KEY || id == G_SCALE) {         /* (they go round) */
        int32_t n = pdef[id].hi + 1;
        pv[id] = (uint8_t)((pv[id] + n * 8 + d) % n);
        scale_apply();
        return;
    }
    pv[id] = (uint8_t)step_clamp(pv[id], d * pdef[id].step, pdef[id].lo, pdef[id].hi);
    if (id == G_SYNC) clock_set_sync(pv[id]);
    if (id % NK == K_LEN && id < G_TIME && PV(id / NK, K_SHIFT) >= pv[id]) PV(id / NK, K_SHIFT) = 0;
}
static void edit_page(uint8_t page, const int32_t s[4])
{
    for (uint32_t k = 0; k < 4u; k++) {
        if (!s[k]) continue;
        int32_t id = knob_param(page, k);
        if (id >= 0) param_turn((uint8_t)id, s[k]);
    }
}

static uint8_t button_page(uint32_t button)
{
    switch (button) {
    case BTN_HOME: return P_HOME;
    case BTN_FX: return P_FX;
    case BTN_EDIT: return P_EDIT;
    case BTN_ENV: return P_ENV;
    case BTN_LFO: return P_LFO;
    case BTN_ARP: return P_ARP;
    case BTN_SEQ: return P_SEQ;
    case BTN_GLO: return P_GLO;
    default: return 0xFF;
    }
}
static uint32_t page_number(uint8_t page)
{
    switch (page) {
    case P_HOME: return 1;
    case P_EDIT: return 2;
    case P_ENV: return 3;
    case P_LFO: return 4;
    case P_ARP: return 5;
    case P_SEQ: return 6;
    case P_FX: return 7u + fx_page2;
    default: return 9u + glo_page2;
    }
}
static const char *page_name(uint8_t page)
{
    static char b[24];
    const char *t = trk_names[sel_trk];
    switch (page) {
    case P_HOME: return home_page2 ? "LEVELS" : "HOME";
    case P_EDIT: put_str(put_str(b, sel_trk == T606 ? "LEVELS " : "VOICE "), t); return b;
    case P_ENV: put_str(put_str(b, sel_trk == T606 ? "DECAYS " : "ENVELOPE "), t); return b;
    case P_LFO: put_str(put_str(b, sel_trk == T606 ? "TUNING " : "LFO "), t); return b;
    case P_ARP: put_str(put_str(b, sel_trk == T606 ? "BEAT " : "PATTERN "), t); return b;
    case P_SEQ: put_str(put_str(b, "LOOP "), t); return b;
    case P_FX: return fx_page2 ? "SENDS" : "DUB FX";
    default: return glo_page2 ? "GLOBAL 2" : "GLOBAL";
    }
}

static void draw_hint(uint8_t page)
{
    static char b[48];
    if (dub_rec && (page == P_HOME || page == P_FX)) { lk_footer("REC ON  REC AGAIN: STOP", LK_SIGNAL); return; }
    if (latch_on && page == P_HOME) { lk_footer("LATCH: THE THROWS STAY ON", LK_SIGNAL); return; }
    switch (page) {
    case P_HOME:
        if (pv[G_FILL] != 100u) { fmt_param(b, G_FILL); lk_footer(b, LK_SIGNAL); return; }
        if (home_page2) { lk_footer("HOME: THE TRACKS", LK_DIM); return; }
        lk_footer(!clk_run ? "PLAY: THE MACHINE PLAYS ITSELF" : dub_n ? "THE DUB LOOP PLAYS  HOLD REC: CLEAR" : "KEYS: THE DUB DESK", LK_DIM);
        return;
    case P_ARP: lk_footer(lock_on ? "HOLD SAVE: UNLOCK" : "ARP AGAIN: A NEW PATTERN", LK_DIM); return;
    case P_SEQ: lk_footer("SELECT KNOB: THE TRACK", LK_DIM); return;
    case P_FX: lk_footer(fx_page2 ? "FX: THE ECHO AND THE REVERB" : "FX AGAIN: THE SENDS", LK_DIM); return;
    case P_GLO: lk_footer(glo_page2 ? "GLO: KEY AND SCALE" : "KEYS: THE KEY   GLO: PAGE 2", LK_DIM); return;
    default: lk_footer("SELECT KNOB: THE TRACK", LK_DIM); return;
    }
}

#define MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
static uint32_t page_state(uint8_t page)
{
    uint32_t h = 2166136261u;
    MIX(sel_trk); MIX(fx_page2); MIX(glo_page2); MIX(home_page2); MIX(scale_now.scale); MIX(pv[G_KEY]); MIX(lock_on);
    for (uint32_t i = 0; i < NP; i++) MIX(pv[i]);
    for (uint32_t t = 0; t < NTRK; t++) { MIX(step_pub[t]); MIX(gen_hash[t]); }
    MIX(seed_pending); MIX(desk_echo); MIX(desk_rev); MIX(desk_mute);
    for (uint32_t t = 0; t < NSYN; t++) MIX(trk_oct[t]);
    switch (page) {
    case P_HOME: if (home_page2) for (uint32_t t = 0; t < NTRK; t++) MIX(env_pub[t] >> 11); break;
    case P_ARP: for (uint32_t t = 0; t < NTRK; t++) MIX(mutations[t]); break;
    case P_SEQ: MIX(clk_run ? clk_tick : ~0u); break;
    case P_EDIT: MIX(cut_pub[sel_trk % NSYN] >> 6); MIX(env_pub[T606] > 600); break;
    case P_ENV: MIX(env_pub[sel_trk] >> 10); break;
    case P_LFO: MIX(lfo_pub[sel_trk % NSYN] >> 10); break;
    case P_FX: MIX(dub_n); MIX(dub_rec); if (dub_n || dub_rec) MIX(clk_tick / 2u); MIX(echo_pub >> 10); MIX(rev_pub >> 10); MIX(desk_freeze); MIX(desk_run); MIX(desk_half); MIX(desk_double);
        for (uint32_t t = 0; t < NTRK; t++) MIX(send_pub[t] >> 10);
        break;
    default: break;
    }
    return h;
}
static uint32_t row_state(uint8_t page)
{
    uint32_t h = 2166136261u;
    MIX(page); MIX(sel_trk); MIX(fx_page2); MIX(glo_page2); MIX(home_page2); MIX(clk_ext()); MIX(bpm_now());
    for (uint32_t k = 0; k < 4u; k++) { int32_t id = knob_param(page, k); MIX(id); if (id >= 0) MIX(pv[id]); }
    if (page == P_EDIT || page == P_LFO) for (uint32_t k = 0; k < NK; k++) MIX(PV(sel_trk, k));
    if (page == P_HOME) { MIX(pv[G_SWEEP]); for (uint32_t t = 0; t < NTRK; t++) MIX(PV(t, K_VOL)); }
    return h;
}
#undef MIX

static void draw_page(uint8_t page, uint8_t whole)
{
    switch (page) {
    case P_HOME: draw_home_pic(); break;
    case P_FX: draw_fx_pic(); break;
    case P_EDIT: draw_edit_pic(); break;
    case P_ENV: draw_env_pic(); break;
    case P_LFO: draw_lfo_pic(); break;
    case P_ARP: draw_gen_pic(); break;
    case P_SEQ: draw_seq_pic(); break;
    default: draw_glo_pic(); break;
    }
    if (!whole) return;
    for (uint32_t k = 0; k < 4u; k++) {
        int32_t id = knob_param(page, k);
        if (id >= 0) param_cell(k, (uint8_t)id, 0);
        else lk_cell(k, "", "", -1, 0, 1);
    }
}

static uint32_t idle_ok;
static void app_idle(void) { if (idle_ok) midi_poll(1); }

/* ----------------------------------------------------------------------------------------------- the loop */
#define NBTN 18u
static void app_main(void)
{
    uint32_t held_since[NBTN] = {0};
    uint32_t long_done = 0, was_on_page = 0;
    uint8_t page = P_HOME, drawn_page = 0xFF;
    uint32_t prev_keys = 0, drawn_state = 0, drawn_rows = 0, drawn_footer = ~0u, title_state = ~0u;
    static char msg[48];
    uint8_t played = 0;
#if !BOARD_SMK37
    uint8_t battery_drawn = UINT8_MAX;
#endif

    pdef_init();
    defaults_into();
    clock_set_sync(0);
    scale_apply();
    boot_sounds(entropy_now() ^ 0x5011E47u);
    gen_poll();
    sound_publish();

    draw_boot_logo();
    uint32_t boot_started = fm1_ms;
    for (;;) {
        if (mirror_poll()) drawn_page = 0xFF;
        if (backup_poll()) { platform_poll(); continue; }
        platform_poll();
        clock_poll();
        uint32_t now = fm1_ms, rel;
        uint32_t b = fm1_input_edges(&rel);
        uint32_t held_b = fm1_in.buttons;
        uint32_t keys = fm1_in.notes;

        /* ---- buttons: pages on press; holds; taps on release */
        for (uint32_t i = 0; i < NBTN; i++) {
            uint32_t bit = 1u << i;
            if (b & bit) {
                held_since[i] = now;
                long_done &= ~bit;
                uint8_t to = button_page(i);
                if (to != 0xFF) {
                    if (page == to) was_on_page |= bit; else was_on_page &= ~bit;
                    page = to;
                }
                if (i == BTN_OCT_DOWN || i == BTN_OCT_UP) {
                    if (sel_trk == T606) say("OCTAVES: A, B AND C (SELECT ONE)");
                    else {
                        trk_oct[sel_trk] = step_clamp(trk_oct[sel_trk], i == BTN_OCT_UP ? 1 : -1, -2, 2);
                        char *p = put_str(put_str(put_str(msg, trk_names[sel_trk]), ": OCTAVE "), "");
                        if (trk_oct[sel_trk]) put_num(p, trk_oct[sel_trk], 1); else put_str(p, "0");
                        say(msg);
                    }
                }
            }
            if ((held_b & bit) && !(long_done & bit) && now - held_since[i] >= LONG_MS && !(b & bit)) {
                if (i == BTN_ARP) {
                    long_done |= bit;
                    for (uint32_t t = 0; t < NTRK; t++) new_pattern(t);
                    say(clk_run ? "NEW PATTERNS AT THE LOOP" : "NEW PATTERNS");
                }
                if (i == BTN_SAVE) {
                    long_done |= bit;
                    lock_on = !lock_on;
                    say(lock_on ? "LOCKED: THE PATTERNS STAY" : "UNLOCKED: THEY MUTATE AGAIN");
                }
                if (i == BTN_REC) {
                    long_done |= bit;
                    dub_clear(fm1_in.notes);
                    say("DUB LOOP CLEARED");
                }
                if (i == BTN_PLAY) {
                    long_done |= bit;
                    if (clk_run) { clock_stop(); clock_start(); }
                    say("FROM THE FIRST STEP");
                }
            }
            if ((rel & bit) && !(long_done & bit)) {
                if (i == BTN_FX && (was_on_page & bit)) fx_page2 = !fx_page2;
                if (i == BTN_HOME && (was_on_page & bit)) home_page2 = !home_page2;
                if (i == BTN_GLO && (was_on_page & bit)) glo_page2 = !glo_page2;
                if (i == BTN_ARP && (was_on_page & bit)) {
                    new_pattern(sel_trk);
                    put_str(put_str(msg, "NEW PATTERN "), trk_names[sel_trk]);
                    say(msg);
                }
                if (i == BTN_PLAY) {
                    if (!played) {                  /* (the first PLAY: the dice thrown again, the moment is random) */
                        played = 1;
                        uint32_t e = entropy_now() ^ now * 2654435761u;
                        for (uint32_t t = 0; t < NTRK; t++) { seed[t] ^= e * (t * 2u + 1u); gen_hash[t] = ~0u; }
                    }
                    clock_toggle();
                }
                if (i == BTN_REC) {
                    if (!clk_run) say("REC: PLAY FIRST, THEN REC");
                    else if (dub_rec) { dub_rec_done(); say("DUB LOOP: IT PLAYS BACK"); }
                    else {
                        dub_rec = 1;
                        for (uint32_t k = 0; k < 27u; k++) dub_on_at[k] = ~0u;
                        say(dub_n ? "REC: ON TOP, UNTIL REC AGAIN" : "REC: YOUR MOVES, UNTIL REC AGAIN");
                    }
                }
                if (i == BTN_SAVE) { keep_now(); say("KEPT: D#4 BRINGS THEM BACK"); }
                if (i == BTN_SEL) {
                    latch_on = !latch_on;
                    if (!latch_on) latch_off(keys);
                    say(latch_on ? "LATCH: A KEY ON, A KEY OFF" : "LATCH OFF: HOLD TO THROW");
                }
            }
        }

        /* ---- encoders: SELECT the track; ALGORITHM the sweep; PRESETS the fill */
        int32_t e = fm1_enc_take(ENC_SELECT);
        if (e) {
            sel_trk = (uint8_t)((sel_trk + 4 * 4 + e) % 4);
            put_str(put_str(msg, "TRACK "), trk_names[sel_trk]);
            say(msg);
        }
        e = fm1_enc_take(ENC_ALGORITHM);
        if (e) {
            pv[G_SWEEP] = (uint8_t)step_clamp(pv[G_SWEEP], e * 2, 0, 100);
            dub_note(DK_SWEEP, 0, pv[G_SWEEP]);
            char *p = put_str(msg, "SWEEP ");
            if (pv[G_SWEEP] == 50u) put_str(p, "0"); else put_num(p, (int32_t)pv[G_SWEEP] - 50, 1);
            say(msg);
        }
        e = fm1_enc_take(ENC_PRESETS);
        if (e) {
            pv[G_FILL] = (uint8_t)step_clamp(pv[G_FILL], e * 10, 0, 200);   /* (a click: 10 %; five to all the way) */
            dub_note(DK_FILL, 0, pv[G_FILL]);
            if (pv[G_FILL] == 100u) put_str(msg, "NORMAL: THE PATTERNS AS THEY ARE");
            else { char v[16]; fmt_param(v, G_FILL); put_str(msg, v); }
            say(msg);
        }
        int32_t steps[4];
        for (uint32_t k = 0; k < 4; k++) steps[k] = fm1_enc_take(ENC_KNOB1 + k);
        if (steps[0] || steps[1] || steps[2] || steps[3]) edit_page(page, steps);

        /* ---- the keys: GLO the key, elsewhere the desk */
        uint32_t down = keys & ~prev_keys, up = prev_keys & ~keys;
        prev_keys = keys;
        for (uint32_t k = 0; k < 27u; k++) {
            if (down >> k & 1u) {
                if (page == P_GLO) {
                    pv[G_KEY] = (uint8_t)((53u + k) % 12u);
                    scale_apply();
                    put_str(put_str(msg, "KEY "), pc_names[pv[G_KEY]]);
                    say(msg);
                } else desk_action(k, 1);
            }
            if (up >> k & 1u) desk_action(k, 0);
        }

        midi_poll(0);
        while (mo_r != mo_w) { uint8_t *m = mo[mo_r % MO]; midi_send(m[0], m[1], m[2]); mo_r++; }   /* (MIDI out) */
        dub_play(keys);
        gen_poll();
        loops_poll();
        sound_publish();
        if (message && now - message_at > 1500u) message = 0;

        /* ---- LEDs: the desk's keys glow, lit while on; on GLO the scale */
        for (uint32_t k = 0; k < 27u; k++) {
            uint32_t pc = (53u + k) % 12u;
            if (page == P_GLO) {
                fm1_led_key(KEY_LED(k), pc == pv[G_KEY] % 12u);
                fm1_led_key_glow(KEY_LED(k), scale_contains((uint8_t)pc));
            } else {
                fm1_led_key(KEY_LED(k), desk_lit >> k & 1u || (keys >> k & 1u && keymap[k].act != A_NONE));
                fm1_led_key_glow(KEY_LED(k), keymap[k].act != A_NONE);
            }
        }
        static uint32_t beat_seen, beat_t;
        if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = now; }
        fm1_led_key(BTN_FX, page == P_FX);
        fm1_led_key_glow(BTN_FX, desk_echo || desk_rev || echo_pub > 300);
        fm1_led_key(BTN_SEL, latch_on);
        fm1_led_key(BTN_OCT_UP, sel_trk < NSYN && trk_oct[sel_trk] > 0);
        fm1_led_key(BTN_OCT_DOWN, sel_trk < NSYN && trk_oct[sel_trk] < 0);
        fm1_led_key(BTN_PLAY, clk_run && now - beat_t > 90u);
        fm1_led_key(BTN_REC, dub_rec ? (now / 250u) % 2u == 0 : dub_n != 0);
        fm1_led_key(BTN_HOME, page == P_HOME || lim_pub < 26000);
        fm1_led_key(BTN_SEQ, page == P_SEQ);
        fm1_led_key(BTN_EDIT, page == P_EDIT);
        fm1_led_key(BTN_ENV, page == P_ENV);
        fm1_led_key(BTN_LFO, page == P_LFO);
        fm1_led_key(BTN_ARP, page == P_ARP);
        fm1_led_key_glow(BTN_ARP, seed_pending != 0);
        fm1_led_key(BTN_GLO, page == P_GLO);
        fm1_led_key(BTN_SAVE, lock_on);
        fm1_led_key_glow(BTN_SAVE, kept.ok);

        /* ---- the screen */
        if (drawn_page == 0xFF && now - boot_started < BOOT_LOGO_MS && !b && !keys) continue;
        idle_ok = 1;
        uint8_t whole = page != drawn_page;
        if (whole) {
            lk_frame();
            drawn_page = page;
            drawn_footer = title_state = ~0u;
#if !BOARD_SMK37
            battery_drawn = UINT8_MAX - 1u;
#endif
        }
        uint32_t ts = page_number(page) * 2654435761u;
        for (const char *c = page_name(page); *c; c++) ts = (ts ^ (uint8_t)*c) * 16777619u;
        if (ts != title_state) {
            lk_header(page_number(page), page_name(page), 0);
            title_state = ts;
        }
        uint32_t ps = page_state(page), rs = row_state(page);
        if (whole || ps != drawn_state || rs != drawn_rows) {
            draw_page(page, whole || rs != drawn_rows);
            drawn_state = ps;
            drawn_rows = rs;
        }
        uint32_t fs = (uint32_t)(uintptr_t)message ^ message_at * 31u ^ (uint32_t)page << 3 ^ (uint32_t)latch_on << 9 ^
                      (uint32_t)lock_on << 10 ^ (uint32_t)fx_page2 << 11 ^ (uint32_t)glo_page2 << 12 ^
                      (uint32_t)clk_run << 13 ^ (uint32_t)pv[G_FILL] << 14 ^ (uint32_t)dub_rec << 22 ^ (uint32_t)(dub_n != 0) << 23;
        if (fs != drawn_footer) {
            if (message) lk_footer(message, LK_INK); else draw_hint(page);
            drawn_footer = fs;
        }
#if !BOARD_SMK37
        uint8_t battery_level = read_battery_level(now);
        if (battery_drawn != battery_level) { lk_battery(battery_level); battery_drawn = battery_level; }
#endif
        idle_ok = 0;
    }
}
