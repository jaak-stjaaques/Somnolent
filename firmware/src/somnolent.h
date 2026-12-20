/* SPDX-License-Identifier: GPL-3.0-only */
/* SOMNOLENT's sound: three small monosynths in the manner of the MC-202's voice, a drum machine in the manner of the
 * TR-606, a tape echo, a reverb, and the dub desk that throws them into it. Everything here runs in the audio
 * interrupt (or is set up for it by the main loop).
 *
 *   THE TRACKS     A, B, C: one voice each, monophonic, never stealing from the others. Each plays its own pattern
 *                  (made by the generators in dinghy.c: nobody programs a note), at its own LENGTH, RATE and SHIFT.
 *                  The 606 track: seven drums (kick, snare, low tom, high tom, cymbal, open hat, closed hat).
 *   A VOICE        saw and pulse (band-limited, polyBLEP), mixed by WAVE, noise past the pulse; a square SUB an octave
 *                  down; a 4-pole ladder low-pass that can sing (RESO); one ADSR for the amp and the filter (ENV MOD);
 *                  an LFO to the pitch, the pulse width or the cutoff; ACCENT (louder, brighter) and GLIDE (the note
 *                  slides from the one before, legato, no new attack), as the generators decide step by step.
 *   FILL           one knob for the four tracks (PRESETS): ghost notes, octave jumps, glides and accents, ratchets;
 *                  on the 606 hats, snare rolls, tom runs and a cymbal at the top. Never written into a pattern: back
 *                  to 0, the patterns are as they were; the same position always gives the same fill. Fills gather
 *                  at the end of each track's loop.
 *   THE DUB DESK   each track's dry level (MUTE: the dry goes, the echoes already sent ring on), a send to the echo
 *                  (SEND, plus THROW while a key is held) and a throw to the reverb. The echo: a tape echo, its time
 *                  on the beat, the repeats darker and thinner each time, a little wow; turn TIME and the repeats bend
 *                  in pitch on their way. FREEZE (the loop goes round with nothing new), RUNAWAY (it feeds itself),
 *                  HALF and DOUBLE (the tape slows or speeds while held). The reverb (the one of REMANENCE, TELLURION,
 *                  VERBATIM): SNARE sends a snare into it, all the way. A siren.
 *                  DIVE: a high-pass rising on the whole mix while held. DROP: everything but the kick, dry.
 *   THE LIMITER    last: a DC blocker, a peak limiter, a soft ceiling (from PALME).
 *
 * Every number is an integer (no FPU): pitches in 1/256 semitone (Q8), levels Q15 (32768 = 1.0). The control rate is a
 * block of 16 frames; the voices, the drums and the effects run at the full 44.1 kHz. */
#include "somnolent_tables.h"

static int32_t bend_q12(void);                  /* (MIDI pitch bend: kit_midi.h) */
#define SUB 16u
#define Q15 32767
#define QUARTER_TURN 0x40000000u

#ifdef DINGHY_HOST
#define POOL
#else
#define POOL __attribute__((section(".pool")))
#endif

static inline int32_t sinq(uint32_t ph)         /* 2^32 a cycle -> -32767..32767 */
{
    uint32_t i = ph >> 22, f = (ph >> 6) & 0xFFFFu;
    int32_t a = sine1k[i], b = sine1k[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 16);
}
static inline int32_t cosq(uint32_t ph) { return sinq(ph + QUARTER_TURN); }
static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int32_t mul15(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }
static inline int32_t mul15r(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b + 16384) >> 15); }
static inline int32_t softq(int32_t v)          /* tanh-like, Q15 in (+-4.0 = +-131072) -> Q15 out (+-32767) */
{
    v = clampi(v, -131072, 131071) + 131072;
    uint32_t i = (uint32_t)v >> 8, f = (uint32_t)v & 255u;
    int32_t a = soft_tab[i], b = soft_tab[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 8);
}
static uint32_t rnd_next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 16; }   /* 0..65535 */
static inline int32_t iabs(int32_t v) { return v < 0 ? -v : v; }

static uint32_t pitch_inc(int32_t p)            /* a pitch (Q8 semitones) -> the phase step a 44.1 kHz frame */
{
    p = clampi(p, 0, 135 * 256);
    uint32_t oct = (uint32_t)p / 3072u, r = (uint32_t)p - oct * 3072u, i = r >> 2, f = r & 3u;
    uint32_t a = exp2_q30[i], ratio = a + (((exp2_q30[i + 1u] - a) * f) >> 2);
    return (uint32_t)(((uint64_t)INC_NOTE0 * ratio) >> 30) << oct;
}
static uint32_t pitch_hz_q8(int32_t p)          /* a pitch -> Hz (Q8) */
{
    p = clampi(p, 0, 127 * 256 + 255);
    uint32_t n = (uint32_t)p >> 8, f = (uint32_t)p & 255u;
    return (uint32_t)(((uint64_t)hz_q8[n] * exp2_q30[f >> 2]) >> 30);
}
static uint32_t lpk_of(int32_t p)               /* a one-pole low-pass's coefficient (Q16) for a cutoff pitch (Q8) */
{
    int32_t q = clampi(p, 0, 135 * 256) >> 6;   /* (quarter semitones) */
    return lp_k[q > 544 ? 544 : q];
}

/* ======================================================================================== the tracks' data */
#define NSYN 3u                                 /* A, B, C */
#define NTRK 4u                                 /* and the 606 */
#define T606 3u
#define STEPS 32u
enum { SF_ON = 1, SF_ACC = 2, SF_GLIDE = 4 };
typedef struct { int8_t deg, oct; uint8_t f, pad; } step_t;   /* a step of a voice: a scale degree, an octave, flags */
static step_t pat_syn[NSYN][STEPS];            /* (the main loop's generators write; the ISR reads) */
enum { D_BD, D_SD, D_LT, D_HT, D_CY, D_OH, D_CH, NDRUM };
#define D_ACC 0x80u
static uint8_t pat_drum[STEPS];                 /* a bit a drum, D_ACC: the 606's accent */

static const uint8_t rate_ticks[] = {24, 12, 8, 6, 4, 3};     /* RATE: ticks of 24 a quarter */
static const char *const rate_names[] = {"1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32"};
#define RATES (sizeof rate_ticks)
#define RATE_16 3u
static volatile uint8_t trk_len[NTRK] = {16, 16, 12, 16}, trk_rate[NTRK] = {RATE_16, RATE_16, RATE_16, RATE_16};
static volatile uint8_t trk_shift[NTRK];
static volatile int32_t trk_reg[NSYN] = {-12, 0, 12};   /* each voice's register (semitones): A low, C high */
static volatile int32_t trk_oct[NSYN];         /* OCT- / OCT+: each voice's own octave (-2 .. +2) */
static volatile uint32_t fill_q8;               /* FILL (PRESETS turned right): 0..256 */
static volatile uint32_t thin_q8;               /* THIN (PRESETS turned left): 0..256, notes taken out (never all) */
static volatile int32_t vol_q15[NTRK] = {Q15, Q15, Q15, Q15};   /* HOME 2: each track's level */
static volatile int32_t width_q15 = 16384;      /* GLO 2 WIDTH: how far B and C sit apart, left and right */
static volatile uint8_t midi_out_on = 1;        /* GLO 2 MIDI OUT */
static volatile uint32_t fill_seed = 0x5EEDF111u;
static volatile uint32_t swing_pct = 50;        /* GLO SWING: 50 (straight) .. 75 */
static volatile uint32_t fx_bpm = 120;
static int32_t seq_pitch_of(int32_t deg);       /* (the scale: dinghy.c) */

/* ============================================================================ the main loop's settings (published) */
enum { LT_PITCH, LT_PWM, LT_CUTOFF, LFO_TARGETS };
static const char *const lfo_target_names[LFO_TARGETS] = {"PITCH", "PULSE WIDTH", "CUTOFF"};
typedef struct {
    int32_t saw_q15, pulse_q15, noise_q15;      /* WAVE: saw .. pulse .. pulse and noise */
    uint32_t pw;                                /* PW: the second saw's phase offset (2^31: a square) */
    int32_t sub_q15;                            /* SUB: a square an octave down */
    int32_t cut_q8;                             /* CUTOFF (HOME), with the ALGORITHM sweep: a pitch */
    int32_t k_q15;                              /* RESO: the ladder's feedback, 0 .. ~3.9 (Q15) */
    int32_t envmod_q8;                          /* ENV MOD: semitones the envelope opens the filter */
    uint32_t att_step;                          /* ATTACK: Q15 a block */
    int32_t dec_fall, rel_fall, sus_q15;        /* DECAY, RELEASE: a block's fall (Q24); SUSTAIN */
    uint32_t lfo_inc;                           /* LFO RATE: the phase a block */
    int32_t lfo_q15;                            /* LFO DEPTH */
    uint32_t lfo_target;
} vpar_t;
static vpar_t vpar[NSYN];
typedef struct {
    int32_t lev_q15[NDRUM];
    uint32_t bd_fall, sd_fall, oh_fall, cy_fall, tom_fall, ch_fall;   /* a frame's fall (Q30) */
    int32_t tune_q8[4];                         /* kick, snare, toms, hats/cymbal */
} dpar_t;
static dpar_t dpar;

static volatile int32_t send_q15[NTRK];         /* FX 2: each track's constant send to the echo */
static volatile uint32_t echo_len_q8 = 22050u << 8;   /* TIME: the echo's length (Q8 frames), from the tempo */
static volatile int32_t echo_fb_q15 = 18000;    /* FEEDBACK */
static volatile uint32_t echo_tone_k = 20000;   /* TONE: the low-pass in the echo's loop and on the reverb (Q16) */
static volatile int32_t rev_size_q15 = 16000;   /* REVERB: its size */
/* the desk (the keys): bit t = track t */
static volatile uint32_t desk_echo, desk_rev, desk_mute;
static volatile uint32_t desk_freeze, desk_run, desk_half, desk_double, desk_dive, desk_siren, desk_drop;
static volatile uint32_t rev_snares;            /* counts SNARE presses (a snare into the reverb) */
static volatile int32_t level_q15 = 22000;

/* for the screen */
static volatile int32_t step_pub[NTRK] = {-1, -1, -1, -1};
static volatile uint32_t loop_pub[NTRK];        /* each track's loops so far (the main loop mutates on a new one) */
static volatile uint32_t trig_pub[NTRK];        /* counts the notes each track played */
static volatile int32_t env_pub[NTRK];          /* how loud each track is now (Q15) */
static volatile int32_t fill_pub[NTRK];         /* 1: the step just played was a fill's */
static volatile int32_t cut_pub[NSYN];          /* each filter's cutoff now (a pitch) */
static volatile int32_t lfo_pub[NSYN];
static volatile int32_t echo_pub, rev_pub, echo_len_pub, lim_pub = Q15;
static volatile int32_t send_pub[NTRK];         /* each track's send to the echo now (Q15, with the throws) */

/* MIDI out: the notes the tracks play (A, B, C on channels 1, 2, 3; the 606 on 10), queued here, sent by the main loop */
#define MO 128u
static uint8_t mo[MO][3];
static volatile uint32_t mo_w, mo_r;
static void mo_put(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (!midi_out_on && (st & 0xF0u) == 0x90u) return;   /* (the note-offs still go: nothing left hanging) */
    if (mo_w - mo_r >= MO) return;
    uint8_t *m = mo[mo_w % MO];
    m[0] = (uint8_t)st; m[1] = (uint8_t)(d1 & 127u); m[2] = (uint8_t)(d2 & 127u);
    mo_w++;
}
static const uint8_t gm_drum[7] = {36, 38, 45, 50, 49, 46, 42};   /* (General MIDI: the 606's seven) */

/* ============================================================================================== a voice */
enum { ST_IDLE, ST_ATT, ST_DEC, ST_REL };
typedef struct {
    uint32_t ph, ph2, phs, lfo_ph;
    int32_t cur_q16, tgt_q8;                    /* the pitch, sliding to the target */
    uint8_t gate, stage, acc, slide;
    uint32_t gate_left;
    int32_t env, amp_prev;
    int32_t y1, y2, y3, y4;
    int32_t vel_q15;
    uint32_t ratchet_at;                        /* frames until a ratchet's second note (0: none) */
    int32_t r_pitch;
    uint32_t r_gate;
    uint8_t mnote;                              /* the MIDI note out now (0: none) */
} voice_t;
static voice_t vo[NSYN];
static const int32_t syn_gain[NSYN] = {17000, 40000, 34000};   /* (the bass deep but not too loud; the lines over it) */
static uint32_t noise_s = 0x13579BDu;

static void voice_note(uint32_t t, int32_t pitch, uint8_t acc, uint8_t glide, int32_t vel_q15, uint32_t gate_frames)
{
    voice_t *v = &vo[t];
    uint32_t mn = (uint32_t)clampi((pitch + 128) >> 8, 1, 127);
    mo_put(0x90u | t, mn, (uint32_t)(acc ? 120 : vel_q15 < 20000 ? 50 : 90));
    if (v->mnote && v->mnote != mn) mo_put(0x80u | t, v->mnote, 0);
    v->mnote = (uint8_t)mn;
    v->tgt_q8 = pitch;
    v->gate_left = gate_frames;
    if (glide && v->gate) { v->slide = 1; return; }   /* legato: the pitch slides, no new attack */
    v->slide = 0;
    v->cur_q16 = pitch << 8;
    v->gate = 1;
    v->stage = ST_ATT;
    v->acc = acc;
    v->vel_q15 = vel_q15;
}

/* polyBLEP: a saw's step softened over one frame either side (x: how far, Q15) */
static inline int32_t q15_of(uint32_t a, uint32_t inc)
{
    uint32_t d = inc >> 12;
    return d ? (int32_t)(((a >> 12) << 15) / d) : 0;
}
static inline int32_t saw_blep(uint32_t ph, uint32_t inc)
{
    int32_t s = (int32_t)(ph >> 16) - 32768;
    if (ph < inc) { int32_t x = q15_of(ph, inc); s -= 2 * x - ((x * x) >> 15) - 32768; }
    else if (ph > (uint32_t)(0u - inc)) { int32_t y = 32768 - q15_of(0u - ph, inc); s -= (y * y) >> 15; }
    return s;
}

/* ============================================================================================== the drums */
typedef struct { int32_t env, pe; uint32_t ph, ph2; int32_t vel; } drum_t;
static drum_t dr[NDRUM];
static int32_t hat_hp1, hat_hp2, sn_hp, cy_bp;
static uint32_t cy_ph[3];
static uint32_t ratchet606_at;
static uint8_t ratchet606_mask;

static void drum_hit(uint32_t d, int32_t vel_q15)
{
    dr[d].env = vel_q15;
    dr[d].vel = vel_q15;
    dr[d].pe = Q15;
    if (d == D_BD) dr[d].ph = 0;
    if (d == D_CH) dr[D_OH].env >>= 4;          /* (the closed hat chokes the open one) */
}

/* ============================================================================================== the sequencer */
static uint32_t last_abs[NTRK] = {~0u, ~0u, ~0u, ~0u};
static uint32_t pend_frames[NTRK];
static int32_t pend_step[NTRK] = {-1, -1, -1, -1};

static uint32_t step_frames_of(uint32_t t)      /* one step of track t, in frames */
{
    uint32_t bpm = fx_bpm ? fx_bpm : 120u;
    return 110250u * rate_ticks[trk_rate[t] % RATES] / bpm;
}
static uint32_t fill_hash(uint32_t t, uint32_t i)
{
    uint32_t h = fill_seed ^ (t * 0x9E3779B1u) ^ (i * 0x85EBCA77u);
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h;
}
static uint32_t fill_thr(uint32_t s, uint32_t len)   /* how likely a fill is on step s (0..256): more near the end */
{
    uint32_t f = fill_q8;
    if (!f) return 0;
    uint32_t w = 48u + 208u * (s + 1u) * (s + 1u) / (len * len);
    return f * w >> 8;
}

static void fire_syn(uint32_t t, uint32_t s, uint32_t sf)
{
    uint32_t len = trk_len[t] ? trk_len[t] : 1u, i = (s + trk_shift[t]) % len;
    step_t st = pat_syn[t][i];
    uint32_t h = fill_hash(t, i), thr = fill_thr(s, len);
    uint8_t on = st.f & SF_ON, acc = (st.f & SF_ACC) != 0, glide = (st.f & SF_GLIDE) != 0, ghost = 0;
    int32_t deg = st.deg, oct = st.oct;
    fill_pub[t] = 0;
    if (thr) {
        if (!on && (h & 255u) < thr * 3u / 4u) {        /* a ghost: the step before's note, quieter */
            for (uint32_t k = 1; k < len; k++) {
                step_t p = pat_syn[t][(i + len - k) % len];
                if (p.f & SF_ON) { deg = p.deg; oct = p.oct; break; }
            }
            on = 1; ghost = 1; acc = 0; fill_pub[t] = 1;
        }
        if (on && (h >> 8 & 255u) < thr / 2u && oct < 1) { oct++; fill_pub[t] = 1; }
        if (on && (h >> 16 & 255u) < thr / 2u) { glide = 1; fill_pub[t] = 1; }
        if (on && (h >> 4 & 255u) < thr / 3u) { acc = 1; fill_pub[t] = 1; }
    }
    if (on && thin_q8) {                        /* THIN: notes out, never the first of the loop, never all */
        uint32_t first = 0;
        while (first < len && !(pat_syn[t][first].f & SF_ON)) first++;
        if (i != first && ((h >> 12) & 255u) < thin_q8 * 15u / 16u) { fill_pub[t] = 1; return; }
    }
    if (!on) return;
    int32_t pitch = seq_pitch_of(deg) + (oct * 12 + trk_reg[t] + trk_oct[t] * 12) * 256;
    pitch = clampi(pitch, 24 * 256, 108 * 256);
    /* the gate: half the step, or the whole of it when the next step slides from this one (legato) */
    step_t nx = pat_syn[t][(i + 1u) % len];
    uint32_t gate = (nx.f & SF_ON) && (nx.f & SF_GLIDE) ? sf + sf / 4u : sf * 11u / 20u;
    voice_note(t, pitch, acc, glide, ghost ? 15000 : Q15, gate);
    trig_pub[t]++;
    if (thr > 140u && (h >> 24 & 255u) < (thr - 140u) * 2u) {   /* a ratchet: the note again half a step later */
        vo[t].ratchet_at = sf / 2u; vo[t].r_pitch = pitch; vo[t].r_gate = sf / 5u;
        vo[t].gate_left = sf / 4u;
        fill_pub[t] = 1;
    }
}

static void fire_drums(uint32_t s, uint32_t sf)
{
    uint32_t len = trk_len[T606] ? trk_len[T606] : 1u, i = (s + trk_shift[T606]) % len;
    uint32_t m = pat_drum[i], h = fill_hash(T606, i), thr = fill_thr(s, len);
    uint32_t ghost = 0;
    fill_pub[T606] = 0;
    if (thr) {
        if (!(m & (1u << D_CH)) && (h & 255u) < thr) { m |= 1u << D_CH; ghost |= 1u << D_CH; }
        if (s * 4u >= len * 3u && !(m & (1u << D_SD)) && (h >> 8 & 255u) < thr * 3u / 4u) { m |= 1u << D_SD; ghost |= 1u << D_SD; }
        if (thr > 128u && s + 4u >= len && (h >> 16 & 255u) < (thr - 128u) * 2u) {
            uint32_t d = s & 1u ? D_LT : D_HT;
            m |= 1u << d; ghost |= 1u << d;
        }
        if (fill_q8 > 215u && s == 0u) m |= 1u << D_CY | D_ACC;   /* (all the way up: a crash on the one) */
        if (thr > 150u && s + 3u >= len && (h >> 24 & 255u) < (thr - 150u) * 2u) {   /* a roll: the snare again */
            ratchet606_at = sf / 2u; ratchet606_mask = 1u << D_SD;
        }
        if (ghost) fill_pub[T606] = 1;
    }
    if (thin_q8) {                              /* THIN: the hats go first, then the rest; the kick and the one stay */
        uint32_t keep = 1u << D_BD | D_ACC;
        for (uint32_t d = 0; d < NDRUM; d++) {
            if (keep >> d & 1u || s == 0u) continue;
            uint32_t pr = d == D_CH || d == D_OH ? thin_q8 : thin_q8 * 3u / 4u;
            if ((fill_hash(T606 + 1u + d, i) & 255u) < pr) m &= ~(1u << d);
        }
    }
    int32_t vel = m & D_ACC ? Q15 : 23000;
    for (uint32_t d = 0; d < NDRUM; d++)
        if (m >> d & 1u) {
            int32_t dv = ghost >> d & 1u ? vel * 9 / 16 : vel;
            drum_hit(d, dv);
            mo_put(0x99u, gm_drum[d], (uint32_t)(dv >> 8));
            mo_put(0x89u, gm_drum[d], 0);
        }
    if (m & 0x7Fu) trig_pub[T606]++;
}

static void seq_block(uint32_t n)
{
    for (uint32_t t = 0; t < NTRK; t++) {
        uint32_t sf = step_frames_of(t);
        if (clk_run) {
            uint32_t per = rate_ticks[trk_rate[t] % RATES], abs = clk_tick / per;
            if (abs != last_abs[t]) {
                uint32_t len = trk_len[t] ? trk_len[t] : 1u, s = abs % len;
                if (last_abs[t] != ~0u && s == 0u) loop_pub[t]++;
                last_abs[t] = abs;
                step_pub[t] = (int32_t)s;
                /* SWING: the off 16ths (and faster) come late, up to half a step */
                uint32_t late = per <= 6u && (abs & 1u) ? sf * (swing_pct - 50u) / 50u : 0u;
                pend_step[t] = (int32_t)s;
                pend_frames[t] = late;
            }
        } else {
            last_abs[t] = ~0u;
            step_pub[t] = -1;
            pend_step[t] = -1;
        }
        if (pend_step[t] >= 0) {
            if (pend_frames[t] > n) pend_frames[t] -= n;
            else {
                if (t == T606) fire_drums((uint32_t)pend_step[t], sf); else fire_syn(t, (uint32_t)pend_step[t], sf);
                pend_step[t] = -1;
            }
        }
    }
    /* the gates, the ratchets */
    for (uint32_t t = 0; t < NSYN; t++) {
        voice_t *v = &vo[t];
        if (!clk_run && v->gate) { v->gate = 0; v->gate_left = 0; v->ratchet_at = 0; }
        if (v->gate) { if (v->gate_left > n) v->gate_left -= n; else { v->gate_left = 0; v->gate = 0; } }
        if (!v->gate && v->mnote) { mo_put(0x80u | t, v->mnote, 0); v->mnote = 0; }
        if (v->ratchet_at) {
            if (v->ratchet_at > n) v->ratchet_at -= n;
            else { v->ratchet_at = 0; v->gate = 0; voice_note(t, v->r_pitch, 0, 0, 24000, v->r_gate); }
        }
    }
    if (ratchet606_at) {
        if (ratchet606_at > n) ratchet606_at -= n;
        else { ratchet606_at = 0; for (uint32_t d = 0; d < NDRUM; d++) if (ratchet606_mask >> d & 1u) drum_hit(d, 17000); }
    }
}

/* ============================================================================================== the effects */
/* the echo: one tape, two heads a little apart (left, right) */
#define ECHO_N 65536u
static int16_t echo_buf[ECHO_N] POOL;
static uint32_t echo_w;
static int32_t echo_d_q8 = 22050 << 8;          /* the head's distance now (Q8 frames): it moves to TIME slowly */
static int32_t echo_lp, echo_hp, echo_fb_now, wow_ph, echo_env;
/* the reverb (REMANENCE's, TELLURION's, VERBATIM's): four long combs, each with a low-pass in its loop, then two
 * allpasses for each side; REVERB sets its size */
#define RV_C 4u
#define RV_A 4u
static const uint16_t rv_comb_len[RV_C] = {3203, 3407, 2957, 3613};
static const uint16_t rv_ap_len[RV_A] = {556, 441, 579, 337};
static int16_t rv_comb[RV_C][4096] POOL;
static int16_t rv_ap[RV_A][1024] POOL;
static uint32_t rv_w;
static int32_t rv_lp[RV_C];
static uint32_t rv_quiet;
static int32_t rv_tone[2];                      /* TONE on the reverb: a low-pass each side */
static inline int32_t allpass(uint32_t i, int32_t x)
{
    uint32_t L = rv_ap_len[i];
    int32_t d = rv_ap[i][(rv_w - L) & 1023u];
    int32_t v = x + (d >> 1);
    rv_ap[i][rv_w & 1023u] = (int16_t)clampi(v, -32767, 32767);
    return d - (v >> 1);
}
static inline void ease(int32_t *v, int32_t to, int32_t div)   /* a step of 1/div of the way, all the way there */
{
    int32_t d = (to - *v) / div;
    if (!d && to != *v) d = to > *v ? 1 : -1;
    *v += d;
}
static uint32_t snares_seen;
static int32_t snare_rev;                       /* SNARE: the snare that goes to the reverb, all the way (Q15) */
static uint32_t siren_ph, siren_lfo;
static int32_t siren_amp;
static int32_t dive_k, dive_z1[2], dive_z2[2];  /* DIVE: the high-pass's coefficient now (Q16), its two stages */
static int32_t g_dry[NTRK], g_send[NTRK], g_spr[NTRK], g_drop;   /* the desk's gains now (Q15), eased */
static int32_t out_dc[2], lim_env, lim_gain = Q15, lim_at;
#define LIM_TH 24000
#define KNEE 26000

/* ================================================================================================ the block */
static void somnolent_block(int32_t *out, uint32_t frames)
{
    int32_t bend = bend_q12() >> 4;
    for (uint32_t b = 0; b < frames; b += SUB) {
        uint32_t n = frames - b < SUB ? frames - b : SUB;
        seq_block(n);

        /* ---- the voices' control: envelope, glide, LFO, the filter's cutoff */
        int32_t amp0[NSYN], ampd[NSYN], kq[NSYN], comp[NSYN];
        uint32_t inc[NSYN], incs[NSYN], gk[NSYN], pw[NSYN];
        int32_t vs[NSYN], vp_[NSYN], vn[NSYN], vsub[NSYN];
        for (uint32_t t = 0; t < NSYN; t++) {
            voice_t *v = &vo[t];
            const vpar_t *p = &vpar[t];
            /* the envelope: ADSR (a new note attacks from where it is) */
            switch (v->stage) {
            case ST_ATT: v->env += (int32_t)p->att_step; if (v->env >= Q15) { v->env = Q15; v->stage = ST_DEC; } break;
            case ST_DEC: v->env = p->sus_q15 + (int32_t)(((int64_t)(v->env - p->sus_q15) * p->dec_fall) >> 24); break;
            case ST_REL: v->env = (int32_t)(((int64_t)v->env * p->rel_fall) >> 24); if (v->env < 8) { v->env = 0; v->stage = ST_IDLE; } break;
            default: v->env = 0; break;
            }
            if (!v->gate && (v->stage == ST_ATT || v->stage == ST_DEC)) v->stage = ST_REL;
            /* the glide: about 60 ms, as the 202's portamento at its usual setting */
            int32_t tgt16 = v->tgt_q8 << 8;
            v->cur_q16 += (int32_t)(((int64_t)(tgt16 - v->cur_q16) * (v->slide ? 1000 : 65536)) >> 16);
            /* the LFO */
            v->lfo_ph += p->lfo_inc;
            int32_t lfo = mul15(sinq(v->lfo_ph), p->lfo_q15);
            lfo_pub[t] = lfo;
            int32_t pitch = (v->cur_q16 >> 8) + bend;
            if (p->lfo_target == LT_PITCH) pitch += mul15(lfo, 512);   /* (up to 2 semitones either way) */
            inc[t] = pitch_inc(pitch);
            incs[t] = inc[t] >> 1;
            uint32_t pwv = p->pw;
            if (p->lfo_target == LT_PWM) pwv = (uint32_t)clampi((int32_t)(pwv >> 16) + mul15(lfo, 26000), 3000, 62535) << 16;
            pw[t] = pwv;
            /* the cutoff: CUTOFF, the envelope (and ACCENT), half the key, the LFO */
            int32_t e = v->env + (v->acc ? v->env >> 1 : 0);
            int32_t cut = p->cut_q8 + mul15(e, p->envmod_q8) + ((pitch - 48 * 256) >> 1);
            if (p->lfo_target == LT_CUTOFF) cut += mul15(lfo, 36 * 256);
            cut = clampi(cut, 20 * 256, 124 * 256);
            cut_pub[t] = cut;
            gk[t] = lpk_of(cut);
            /* the ladder's feedback, a little less where the filter is open wide (stable) */
            int32_t k = p->k_q15;
            k = (int32_t)(((int64_t)k * (65536 - (int32_t)(gk[t] >> 1))) >> 16);
            kq[t] = k;
            comp[t] = Q15 + (k >> 2);           /* (more resonance: a little more level, the bass kept) */
            int32_t amp = mul15(v->env, v->vel_q15);
            if (v->acc) amp = mul15(amp, 42000);
            amp0[t] = v->amp_prev;
            ampd[t] = (amp - v->amp_prev) / (int32_t)SUB;
            v->amp_prev = amp;
            env_pub[t] = amp;
            vs[t] = p->saw_q15; vp_[t] = p->pulse_q15; vn[t] = p->noise_q15; vsub[t] = p->sub_q15;
        }

        /* ---- the drums' control (a block) */
        uint32_t kinc = pitch_inc(31 * 256 + dpar.tune_q8[0] + mul15(dr[D_BD].pe, 30 * 256));
        dr[D_BD].pe = mul15(dr[D_BD].pe, 31000);
        uint32_t sinc1 = pitch_inc(54 * 256 + dpar.tune_q8[1]), sinc2 = pitch_inc(64 * 256 + dpar.tune_q8[1]);
        uint32_t ltinc = pitch_inc(45 * 256 + dpar.tune_q8[2] + mul15(dr[D_LT].pe, 4 * 256));
        uint32_t htinc = pitch_inc(52 * 256 + dpar.tune_q8[2] + mul15(dr[D_HT].pe, 4 * 256));
        dr[D_LT].pe = mul15(dr[D_LT].pe, 32200); dr[D_HT].pe = mul15(dr[D_HT].pe, 32200);
        uint32_t cyi[3] = {pitch_inc(78 * 256 + dpar.tune_q8[3]), pitch_inc(83 * 256 + 60 + dpar.tune_q8[3]),
                           pitch_inc(87 * 256 + 140 + dpar.tune_q8[3])};
        int32_t dl[NDRUM];
        for (uint32_t d = 0; d < NDRUM; d++) dl[d] = dpar.lev_q15[d];
        uint32_t fall[NDRUM] = {dpar.bd_fall, dpar.sd_fall, dpar.tom_fall, dpar.tom_fall, dpar.cy_fall, dpar.oh_fall, dpar.ch_fall};
        uint8_t drums_live = 0;
        for (uint32_t d = 0; d < NDRUM; d++) if (dr[d].env > 4) drums_live = 1;

        /* ---- the desk: gains eased to their targets (a block), then in straight lines over the frames */
        int32_t gd0[NTRK], gdd[NTRK], gs0[NTRK], gsd[NTRK], gr0[NTRK], grd[NTRK];
        for (uint32_t t = 0; t < NTRK; t++) {
            int32_t td = desk_mute >> t & 1u ? 0 : Q15, ts = send_q15[t], tr = desk_rev >> t & 1u ? Q15 : 0;
            if (desk_echo >> t & 1u) ts = Q15;
            gd0[t] = g_dry[t]; ease(&g_dry[t], td, 8); gdd[t] = (g_dry[t] - gd0[t]) / (int32_t)SUB;
            gs0[t] = g_send[t]; ease(&g_send[t], ts, 8); gsd[t] = (g_send[t] - gs0[t]) / (int32_t)SUB;
            gr0[t] = g_spr[t]; ease(&g_spr[t], tr, 8); grd[t] = (g_spr[t] - gr0[t]) / (int32_t)SUB;
            send_pub[t] = g_send[t];
        }
        int32_t gdr0 = g_drop;
        ease(&g_drop, desk_drop ? 0 : Q15, 8);
        int32_t gdrd = (g_drop - gdr0) / (int32_t)SUB;

        /* ---- the echo: where the head goes (TIME; HALF, DOUBLE), the feedback (RUNAWAY, FREEZE) */
        int32_t d_tgt = (int32_t)echo_len_q8;
        if (desk_half) d_tgt *= 2;
        if (desk_double) d_tgt /= 2;
        d_tgt = clampi(d_tgt, 64 << 8, (int32_t)(ECHO_N - 2400u) << 8);
        int32_t fb_tgt = desk_run ? 37000 : echo_fb_q15;
        ease(&echo_fb_now, fb_tgt, desk_run ? 400 : 24);
        uint8_t freeze = desk_freeze != 0;
        uint32_t tone = echo_tone_k;
        wow_ph += 1100;                         /* (the tape's wow: 0.7 Hz, a few hundredths of a ms) */
        int32_t wow = mul15(sinq((uint32_t)wow_ph << 10), 6 << 8);
        /* the siren, the dive */
        ease(&siren_amp, desk_siren ? 9000 : 0, 64);   /* (then off: all the way to 0, silent) */
        siren_lfo += 1300000u;
        int32_t siren_pitch = 78 * 256 + mul15(sinq(siren_lfo), 9 * 256);
        uint32_t sinc = pitch_inc(siren_pitch);
        int32_t dk_tgt = desk_dive ? (int32_t)lp_k[4 * 84] : (int32_t)lp_k[4 * 16];
        ease(&dive_k, dk_tgt, desk_dive ? 600 : 60);
        if (snares_seen != rev_snares) { snares_seen = rev_snares; drum_hit(D_SD, 22000); snare_rev = Q15; }
        /* the reverb's numbers */
        int32_t rsize = rev_size_q15;
        int32_t rfb = 23500 + (int32_t)(((int64_t)rsize * 8600) >> 15);
        int32_t rdamp = 7000 + (int32_t)(((int64_t)(Q15 - rsize) * 12000) >> 15);
        uint32_t rlen[RV_C];
        for (uint32_t c = 0; c < RV_C; c++) rlen[c] = 900u + (((uint32_t)rv_comb_len[c] - 900u) * ((uint32_t)rsize >> 3) >> 12);
        int32_t epk = 0, rpk = 0, rraw = 0, lvl = level_q15;
        uint8_t r_run = rv_quiet <= 2000u;

        for (uint32_t s = 0; s < n; s++) {
            /* ---- the three voices */
            int32_t sy[NSYN];
            for (uint32_t t = 0; t < NSYN; t++) {
                voice_t *v = &vo[t];
                int32_t a = amp0[t] + ampd[t] * (int32_t)s;
                if (!a && !v->amp_prev && v->stage == ST_IDLE) { sy[t] = 0; continue; }
                v->ph += inc[t];
                v->phs += incs[t];
                int32_t x = 0;
                int32_t s1 = saw_blep(v->ph, inc[t]);
                if (vs[t]) x += mul15(s1, vs[t]);
                if (vp_[t]) {
                    int32_t s2 = saw_blep(v->ph + pw[t], inc[t]);
                    x += mul15((s1 - s2) >> 1, vp_[t]);
                }
                if (vsub[t]) x += mul15(v->phs < 0x80000000u ? 24000 : -24000, vsub[t]);
                if (vn[t]) x += mul15((int32_t)rnd_next(&noise_s) - 32768, vn[t]);
                /* the ladder: four one-poles, the fourth fed back (softly clipped) */
                int32_t in = softq(x - mul15(v->y4, kq[t]));
                int32_t g = (int32_t)gk[t];
                v->y1 += (int32_t)(((int64_t)(in - v->y1) * g) >> 16);
                v->y2 += (int32_t)(((int64_t)(v->y1 - v->y2) * g) >> 16);
                v->y3 += (int32_t)(((int64_t)(v->y2 - v->y3) * g) >> 16);
                v->y4 += (int32_t)(((int64_t)(v->y3 - v->y4) * g) >> 16);
                sy[t] = mul15(mul15(mul15(v->y4, comp[t]), a), syn_gain[t]);
            }
            /* ---- the drums */
            int32_t kick = 0, kit = 0, sn = 0;
            if (drums_live) {
                for (uint32_t d = 0; d < NDRUM; d++) dr[d].env = (int32_t)(((int64_t)dr[d].env * fall[d]) >> 30);
                int32_t nz = (int32_t)rnd_next(&noise_s) - 32768;
                if (dr[D_BD].env > 4) {
                    dr[D_BD].ph += kinc;
                    int32_t k = sinq(dr[D_BD].ph) + (dr[D_BD].pe > 28000 ? mul15(nz, 6000) : 0);
                    kick = mul15(mul15(softq(k + (k >> 1)), dr[D_BD].env), dl[D_BD]);
                }
                /* the snare: two tones and a burst of noise, brighter */
                if (dr[D_SD].env > 4) {
                    dr[D_SD].ph += sinc1; dr[D_SD].ph2 += sinc2;
                    int32_t tone = (sinq(dr[D_SD].ph) + sinq(dr[D_SD].ph2)) >> 1;
                    sn_hp += (nz - sn_hp) >> 2;
                    int32_t nb = nz - sn_hp;
                    int32_t te = mul15(dr[D_SD].env, dr[D_SD].env);   /* (the tone fades sooner than the snares) */
                    sn = mul15(tone, te) + mul15(nb, dr[D_SD].env);
                    sn = mul15(sn, dl[D_SD]);
                }
                int32_t tm = 0;
                if (dr[D_LT].env > 4) { dr[D_LT].ph += ltinc; tm += mul15(sinq(dr[D_LT].ph), dr[D_LT].env); }
                if (dr[D_HT].env > 4) { dr[D_HT].ph += htinc; tm += mul15(sinq(dr[D_HT].ph), dr[D_HT].env); }
                tm = mul15(tm, dl[D_LT]);
                /* the metal: hats from noise high-passed twice; the cymbal three squares and the noise */
                int32_t ht = 0;
                if (dr[D_CH].env > 4 || dr[D_OH].env > 4 || dr[D_CY].env > 4) {
                    hat_hp1 += (nz - hat_hp1) >> 1;
                    int32_t h1 = nz - hat_hp1;
                    hat_hp2 += (h1 - hat_hp2) >> 1;
                    int32_t h2 = h1 - hat_hp2;
                    ht = mul15(h2, mul15(dr[D_CH].env, dl[D_CH])) + mul15(h2, mul15(dr[D_OH].env, dl[D_OH]));
                    if (dr[D_CY].env > 4) {
                        int32_t sq = 0;
                        for (uint32_t c = 0; c < 3u; c++) { cy_ph[c] += cyi[c]; sq += cy_ph[c] < 0x80000000u ? 8000 : -8000; }
                        cy_bp += ((sq + (h2 >> 1)) - cy_bp) >> 2;
                        int32_t cyv = (sq + (h2 >> 1)) - cy_bp;
                        ht += mul15(cyv, mul15(dr[D_CY].env, dl[D_CY]));
                    }
                }
                kit = sn + tm + ht;
            }
            /* ---- the desk: dry, and what goes to the echo and the reverb */
            int32_t gd[NTRK], gsn[NTRK], grn[NTRK];
            for (uint32_t t = 0; t < NTRK; t++) {
                gd[t] = gd0[t] + gdd[t] * (int32_t)s;
                gsn[t] = gs0[t] + gsd[t] * (int32_t)s;
                grn[t] = gr0[t] + grd[t] * (int32_t)s;
            }
            int32_t gdrop = gdr0 + gdrd * (int32_t)s;
            int32_t ch[NTRK];
            for (uint32_t t = 0; t < NSYN; t++) ch[t] = mul15(mul15(mul15(sy[t], gd[t]), gdrop), vol_q15[t]);
            ch[T606] = mul15(mul15(kick + mul15(kit, gdrop), gd[T606]), vol_q15[T606]);
            /* B a little left, C a little right, as far apart as WIDTH (A and the 606 in the middle) */
            int32_t b1 = mul15(ch[1], width_q15) >> 1, c1 = mul15(ch[2], width_q15) >> 1;
            int32_t L = ch[0] + (ch[1] >> 1) + b1 + (ch[2] >> 1) - c1 + ch[T606];
            int32_t R = ch[0] + (ch[1] >> 1) - b1 + (ch[2] >> 1) + c1 + ch[T606];
            int32_t esend = 0, rsend = 0;
            for (uint32_t t = 0; t < NTRK; t++) { esend += mul15(ch[t], gsn[t]); rsend += mul15(ch[t], grn[t]); }
            /* the siren: a square sweeping, half to the echo */
            if (siren_amp > 8) {
                siren_ph += sinc;
                int32_t sv = mul15(siren_ph < 0x80000000u ? 20000 : -20000, siren_amp);
                L += sv >> 2; R += sv >> 2;
                esend += sv;
            }

            /* ---- the echo */
            int32_t dq = echo_d_q8 + wow;
            echo_d_q8 += (d_tgt - echo_d_q8) >> 11;
            uint32_t di = (uint32_t)dq >> 8, fr = (uint32_t)dq & 255u;
            int32_t a0 = echo_buf[(echo_w - di) & (ECHO_N - 1u)], a1 = echo_buf[(echo_w - di - 1u) & (ECHO_N - 1u)];
            int32_t ey = a0 + (((a1 - a0) * (int32_t)fr) >> 8);
            uint32_t dj = di + 330u;
            int32_t ey2 = echo_buf[(echo_w - dj) & (ECHO_N - 1u)];
            int32_t w;
            if (freeze) w = ey;
            else {
                echo_lp += (int32_t)(((int64_t)(ey - echo_lp) * (int32_t)tone) >> 16);
                echo_hp += (echo_lp - echo_hp) >> 6;   /* (the thinning: ~110 Hz) */
                int32_t fbv = mul15(echo_lp - echo_hp, echo_fb_now);
                w = softq((esend >> 1) + fbv);
            }
            echo_buf[echo_w & (ECHO_N - 1u)] = (int16_t)clampi(w, -32767, 32767);
            echo_w++;
            int32_t ae = iabs(ey);
            if (ae > epk) epk = ae;
            L += ey;
            R += ey2;

            /* ---- the reverb: the throws, a little of the echo, SNARE */
            int32_t rl = 0, rr = 0;
            int32_t rin = (rsend >> 1) + (ey >> 3);
            if (snare_rev) {
                rin += mul15(sn, snare_rev) * 4;   /* (all of it into the reverb) */
                snare_rev = dr[D_SD].env > 30 ? snare_rev : 0;
            }
            if (rin) r_run = 1;
            if (r_run) {
                rin >>= 2;
                int32_t racc = 0;
                for (uint32_t c = 0; c < RV_C; c++) {
                    int32_t d = rv_comb[c][(rv_w - rlen[c]) & 4095u];
                    rv_lp[c] += (int32_t)(((int64_t)(d - rv_lp[c]) * (Q15 - rdamp)) >> 15);
                    rv_comb[c][rv_w & 4095u] = (int16_t)clampi(rin + mul15(rv_lp[c], rfb), -32767, 32767);
                    racc += d;
                }
                racc >>= 1;
                int32_t ra = iabs(racc);
                if (ra > rraw) rraw = ra;
                rl = allpass(1, allpass(0, racc)) * 2;
                rr = allpass(3, allpass(2, racc)) * 2;
                rv_tone[0] += (int32_t)(((int64_t)(rl - rv_tone[0]) * (int32_t)tone) >> 16);   /* TONE: darker, brighter */
                rv_tone[1] += (int32_t)(((int64_t)(rr - rv_tone[1]) * (int32_t)tone) >> 16);
                rl = rv_tone[0];
                rr = rv_tone[1];
                rv_w++;
                int32_t ar = iabs(rl);
                if (ar > rpk) rpk = ar;
            }
            L += rl;
            R += rr;

            /* ---- DIVE: two high-passes on everything */
            int32_t o[2] = {L, R}, pk = 0;
            if (dive_k > (int32_t)lp_k[4 * 16] + 4) {
                for (uint32_t c = 0; c < 2u; c++) {
                    dive_z1[c] += (int32_t)(((int64_t)(o[c] - dive_z1[c]) * dive_k) >> 16);
                    int32_t h1 = o[c] - dive_z1[c];
                    dive_z2[c] += (int32_t)(((int64_t)(h1 - dive_z2[c]) * dive_k) >> 16);
                    o[c] = h1 - dive_z2[c];
                }
            }
            /* ---- the limiter (PALME's): a safety, not a sound */
            for (uint32_t c = 0; c < 2u; c++) {
                o[c] = mul15(o[c], lvl);
                out_dc[c] += o[c] - (out_dc[c] >> 10);
                o[c] -= out_dc[c] >> 10;
                int32_t a = iabs(o[c]);
                if (a > pk) pk = a;
            }
            if (pk > lim_env) lim_env = pk; else lim_env -= (lim_env >> 15) + 1;
            if (lim_env < 0) lim_env = 0;
            if (lim_env > LIM_TH) { if (lim_env != lim_at) { lim_at = lim_env; lim_gain = (int32_t)((uint32_t)LIM_TH * 32768u / (uint32_t)lim_env); } }
            else lim_gain = Q15;
            for (uint32_t c = 0; c < 2u; c++) {
                int32_t v = mul15(o[c], lim_gain), av = iabs(v);
                if (av > KNEE) { av = KNEE + (av - KNEE) * 6000 / (av - KNEE + 6000); v = v < 0 ? -av : av; }
                out[2u * (b + s) + c] += v;
            }
        }
        /* the reverb, near silent with nothing coming in for a while, rests (its last trace cleared) */
        if (r_run && rraw < 4) { if (++rv_quiet > 2000u) { memset(rv_comb, 0, sizeof rv_comb); memset(rv_ap, 0, sizeof rv_ap); for (uint32_t c = 0; c < RV_C; c++) rv_lp[c] = 0; } }
        else rv_quiet = 0;
        echo_env += epk > echo_env ? (epk - echo_env) >> 2 : (epk - echo_env) >> 6;
        echo_pub = echo_env;
        rev_pub += rpk > rev_pub ? (rpk - rev_pub) >> 2 : (rpk - rev_pub) >> 6;
        echo_len_pub = echo_d_q8 >> 8;
        int32_t dsum = 0;
        for (uint32_t d = 0; d < NDRUM; d++) dsum += mul15(dr[d].env, dpar.lev_q15[d]);
        env_pub[T606] = dsum;
        static uint32_t win;
        win += n;
        if (win >= 2048u) { win = 0; lim_pub = lim_gain; }
    }
}
