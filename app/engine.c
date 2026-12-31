/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL: see engine.h. One block at a time: the sequencer writes the block's events (on a 32-sample grid, 0.7 ms), the
 * second core renders two of the synths from them while the first renders the rest and the drums, then the first mixes, adds the space
 * and masters. The voices are ../dsp's; this file is who plays them. */
#include "plat.h"
#include "engine.h"
/* what runs once a block or once a note, not once a sample: kept small instead of fast (the flash is nearly full) */
#if defined(__clang__) && !defined(FM1_HOST)
#define COLD __attribute__((noinline, minsize))
#else
#define COLD
#endif
#include "tune.h"
#include "../dsp/mt_sounds.h"
#include "../dsp/mt_space.h"
#include "hats_data.h"

#define BLK 256
#define CHUNK 32
#define POOL __attribute__((section(".pool")))
#ifdef PLAT_HOST
#undef POOL
#define POOL
#endif

volatile eng_ctl_t ctl;
volatile eng_state_t eng;
static int bk, nv, be, du, sm;                   /* the bank sounding; it is NOVA; BERLIN; DUSK; either of those two: small voices, no rumble */
#include "fx.h"

/* ------------------------------------------------------------- the rack --- */
static mt_bass_t bass, seq, lead;
static mt_pad_t pad, halo;
static mt_kick_t kick;
static mt_clap_t clap;
static mt_hat_t hat, ride;
static mt_tom_t tom;
/* the roll's snare: a breath of noise through one filter, over a tuned skin. Written for its cost: it plays on top of
 * everything else */
static struct { float en, eb, ep, ph, f, vel, vn; mt_svf_t s; mt_svfc_t c; mt_rng_t r; } sn = {.r = {48611u}};
COLD static void sn_hit(float tone, float vel)
{
    sn.c = mt_svf_c(1700.0f * fm_exp2f(2.0f * (tone - 0.5f)), 0.8f);
    sn.f = mt_mtof(55.0f + 24.0f * (tone - 0.5f)) * MT_INV_SR;
    sn.vn = vel;
    sn.en = sn.eb = sn.ep = 1.0f;
    sn.ph = 0.0f;
}
static int sn_render(float *o, int n)            /* 0: silent, o untouched */
{
    float en = sn.en, eb = sn.eb, ep = sn.ep, ph = sn.ph, v = sn.vel, s1 = sn.s.ic1, s2 = sn.s.ic2;
    const float a1 = sn.c.a1, a2 = sn.c.a2, a3 = sn.c.a3;
    int i;
    if (en < 1e-4f)
        return 0;
    for (i = 0; i < n; i++) {
        float x = mt_randf(&sn.r), v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3, y;
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;
        v += (sn.vn - v) * 0.03f;
        y = 1.35f * v1 * en + 0.6f * fm_sin_turns(ph) * eb;
        ph += sn.f * (1.0f + 0.9f * ep);
        if (ph >= 1.0f)
            ph -= 1.0f;
        en *= 0.999588f;                         /* 55 ms, 45 ms, 10 ms */
        eb *= 0.999496f;
        ep *= 0.997735f;
        o[i] = v * y;
    }
    sn.en = en; sn.eb = eb; sn.ep = ep; sn.ph = ph; sn.vel = v; sn.s.ic1 = fm_flush(s1); sn.s.ic2 = fm_flush(s2);
    return 1;
}
static mt_rumble_t rum;
static mt_reverb_t rev;
static mt_widen_t wid_s, wid_l;
static mt_duck_t duck;
static mt_riser_t rise_l, rise_r;
#include "nova.h"
#include "berlin.h"
#include "dusk.h"
static mt_master_t master;
static mt_svf_t cr_l, cr_r, fl_l[2], fl_r[2];
static mt_dec_t cr_e;
static mt_rng_t hum = {0xD00Du}, crn[2] = {{74573u}, {624491u}};
static float rev_mem[MT_REV_FLOATS] POOL, rum_mem[MT_RUM_FLOATS] POOL, wid_mem[2][MT_WID_LEN] POOL;

/* the echo, as mt_delay but 16-bit: half the RAM, its noise at -84 dB under the repeats */
#define DLY_LEN 18000u                           /* 0.408 s a side: a dotted eighth down to 111 BPM */
static int16_t dly_mem[2][DLY_LEN] POOL;
static struct { uint32_t w; float time, target, fb; mt_lp1_t lp[2], hp[2]; } dly;
static float dly_get(int s)
{
    uint32_t d = (uint32_t)dly.time, i = dly.w + DLY_LEN - d, j;
    float f = dly.time - (float)d;
    i = i >= DLY_LEN ? i - DLY_LEN : i;
    j = i ? i - 1u : DLY_LEN - 1u;
    return ((float)dly_mem[s][i] * (1.0f - f) + (float)dly_mem[s][j] * f) * (1.0f / 16000.0f);
}
/* The space of a block, before the sound that goes into it: both the reverb's pre-delay and the shortest echo are
 * longer than a block, so what they play now was put in before. The second core plays it beside the rest; the desk
 * (dly_put, mt_reverb_feed) puts this block's sound in afterwards */
static float b_rev[2][BLK], b_dly[2][BLK], dly_back[2][BLK];
static void space_ahead(void)
{
    const float fb = dly.fb;
    uint32_t w = dly.w;
    int i;
    for (i = 0; i < BLK; i++) {
        float a, b;
        dly.time += (dly.target - dly.time) * 0.0002f;
        a = dly_get(0);
        b = dly_get(1);
        dly_back[0][i] = fb * mt_sat(mt_lp1(&dly.lp[0], mt_hp1(&dly.hp[0], b)));
        dly_back[1][i] = fb * mt_sat(mt_lp1(&dly.lp[1], mt_hp1(&dly.hp[1], a)));
        b_dly[0][i] = a;
        b_dly[1][i] = b;
        if (++dly.w >= DLY_LEN)
            dly.w = 0;
    }
    dly.w = w;
    mt_reverb_run(&rev, b_rev[0], b_rev[1], BLK);
}
static void dly_put(float in, int i)
{
    dly_mem[0][dly.w] = (int16_t)fm_clampf((in + dly_back[0][i]) * 16000.0f, -32000.0f, 32000.0f);
    dly_mem[1][dly.w] = (int16_t)fm_clampf(dly_back[1][i] * 16000.0f, -32000.0f, 32000.0f);
    if (++dly.w >= DLY_LEN)
        dly.w = 0;
}

/* ------------------------------------------------------------ the music --- */
song_t song;                                     /* playing; the next one waits for its bar */
static song_t song_next, hist[8] POOL;
static uint8_t hist_bank[8];
static uint32_t nhist, hist_n;                  /* written so far, and how many can still be gone back to */
static volatile uint8_t song_new;
static volatile uint32_t lands;                  /* songs that have come in while it plays: what the main loop was copying of it is read again */
static volatile uint8_t loop_go;                 /* it is the player's chords: with it the song's eight bars start again */

COLD void eng_keep(void)
{
    if (song_new) {                              /* one still waiting for its bar: it lands now, to be worked on */
        song = song_next;
        song_new = 0;
        if (loop_go) {
            loop_go = 0;
            ctl.chord = -1;
        }
    }
    hist_bank[nhist % 8u] = (uint8_t)bk;
    hist[nhist++ % 8u] = song;
    if (hist_n < 8u)
        hist_n++;
}
static void hand_over(const song_t *s)           /* (the render may come in between: it sees no flag, or all of it) */
{
    song_new = 0;
    plat_cpu2_sync();
    song_next = *s;
    plat_cpu2_sync();
    song_new = 1;
}
/* ---- the banks: what each has when it is not the one sounding */
static song_t song_of[NBANKS] POOL, work POOL;   /* (work: the main loop's, for one being put together: too big for its stack) */
static tones_t panel_of[NBANKS] POOL;
static uint8_t verb_of[NBANKS][NDRUMS];          /* (beside the panel: the size of that is in what is saved) */
static volatile uint8_t bank_busy;               /* the main loop is writing in one of them: it cannot come in now */
static const song_t *const FIRST[NBANKS] = {&SONG0, &SONG_NOVA, &SONG_BERLIN, &SONG_DUSK};
static const struct { uint8_t bpm, swing, scale; int8_t key; } OWN[NBANKS] = {{122, 7, SC_MINOR, -2}, {125, 0, SC_HARMONIC, -2}, {126, 6, SC_MINOR, -3}, {120, 0, SC_HARMONIC, -4}};
COLD static void write_parts(song_t *s, int parts, int b)
{
    static void (*const BY[NBANKS][4])(song_t *) = {{new_prog, new_bass, new_seq, new_lead}, {nova_prog, nova_bass, nova_seq, nova_tune}, {berlin_prog, berlin_bass, berlin_seq, berlin_tune}, {dusk_prog, dusk_bass, dusk_seq, dusk_tune}};
    if (parts & PT_PROG) BY[b][0](s);
    if (parts & PT_BASS) BY[b][1](s);
    if (parts & PT_SEQ) BY[b][2](s);
    if (parts & PT_LEAD) {
        s->ped &= 1u;                            /* (UMBRAL's: four bars again) */
        BY[b][3](s);
    }
    if ((parts & PT_TOM) && (parts == PT_TOM || !(s->dr.mine >> DR_TOM & 1u))) {     /* (written ones go only if it is them that are asked) */
        s->tom = (uint8_t)pick(8, &was_tm);
        s->dr.mine &= (uint8_t)~(1u << DR_TOM);
    }
    if (parts & PT_DRUM) new_drum(s, (uint32_t)parts >> 8 & 7u);
}
COLD void eng_new(int parts)
{
    eng_idea(0);                                 /* (asked for since: this, and not that) */
    bank_busy = 1;
    plat_cpu2_sync();
    if (ctl.bank != bk) {                        /* the bank that is about to come in: it comes with it */
        gen.s ^= plat_ms() * 2654435761u;
        if (!gen.s)
            gen.s = 0xACE1u;
        write_parts(&song_of[ctl.bank % NBANKS], parts, ctl.bank % NBANKS);
        plat_cpu2_sync();
        bank_busy = 0;
        return;
    }
    bank_busy = 0;
    work = song_new ? song_next : song;          /* pressed again before the bar: the last one counts */
    if (!song_new)
        eng_keep();                              /* (one that never sounded is not kept) */
    gen.s ^= plat_ms() * 2654435761u;            /* when a hand comes down is the best dice there is */
    if (!gen.s)
        gen.s = 0xACE1u;
    write_parts(&work, parts, bk);
    hand_over(&work);
}
COLD int eng_back(void)
{
    while (hist_n) {
        hist_n--;
        nhist--;
        if (hist_bank[nhist % 8u] == bk) {       /* (the other bank's are of no use here) */
            hand_over(&hist[nhist % 8u]);
            return 1;
        }
    }
    return 0;
}
/* four chords the player has just played: in at the next bar, that is the first of the eight again (loop_go); what was held is let go then */
COLD void eng_prog(const uint8_t *p)
{
    int i, b = ctl.bank % NBANKS, here;
    bank_busy = 1;
    plat_cpu2_sync();
    here = b == bk;
    for (i = 0; i < 4 && !here; i++)
        song_of[b].prog[i] = (uint8_t)(p[i] % 7u);
    plat_cpu2_sync();
    bank_busy = 0;
    if (!here) {                                 /* (another style is on its way in: they are its own) */
        ctl.chord = -1;
        return;
    }
    work = song_new ? song_next : song;
    if (!song_new)
        eng_keep();
    for (i = 0; i < 4; i++)
        work.prog[i] = (uint8_t)(p[i] % 7u);
    loop_go = 1;
    hand_over(&work);
}
int eng_new_waiting(void) { return song_new; }
static int bass_at(int ch, int d) { return du ? dusk_bass_note(ch, d) : bass_note(ch, d); }
COLD int eng_note_of(int part, int d)
{
    if (be && part != PT_BASS)
        return ctl.key + (part == PT_SEQ ? berlin_metal(d, eng.chord) : berlin_note(d, eng.chord));
    if (nv && part != PT_BASS)
        return ctl.key + (part == PT_SEQ ? bass_note(eng.chord, d) : tune_note(d, eng.chord));
    return ctl.key + (part == PT_BASS ? bass_at(eng.chord, d) : part == PT_SEQ ? seq_note(d, eng.chord) : lead_deg(d, eng.chord));
}
int eng_lead_of(int d) { return lead_deg(d, eng.chord); }
COLD int eng_chord_of(int ch, int *root, int *low)
{
    int at = ch + (TURNED[ctl.scale % NSCALES] == ch ? 5 : 0), r = scale(at, ch);
    *root = r;
    *low = scale(ch, ch);
    return scale(at + 4, ch) - r < 7 ? 2 : scale(at + 2, ch) - r < 4;
}
/* the drums: from which density each one plays, and how loud its hardest step is */
static const float DR_ATS[NBANKS][NDRUMS] = {{-1.0f, 0.19f, 0.4f, 0.3f, 0.1f, 0.6f, 0.85f, 0.19f}, {-1.0f, 0.19f, 0.4f, 0.3f, 0.1f, 0.9f, 0.85f, 0.19f}, {-1.0f, 0.19f, 0.4f, 0.45f, 0.1f, 0.9f, 0.85f, 0.19f},
    {-1.0f, 0.19f, 0.4f, 0.55f, 0.55f, 0.3f, 0.9f, 0.19f}};
static const float DR_FULLS[NBANKS][NDRUMS] = {{1.0f, 0.8f, 0.9f, 0.42f, 0.75f, 1.0f, 0.42f, 0.8f}, {1.0f, 0.8f, 0.72f, 0.42f, 0.42f, 0.7f, 0.42f, 0.8f}, {1.0f, 0.7f, 0.9f, 0.42f, 0.75f, 0.7f, 0.30f, 0.7f},
    {1.0f, 0.7f, 0.9f, 0.50f, 0.80f, 0.8f, 0.12f, 0.7f}};
#define DR_AT DR_ATS[bk]
#define DR_FULL DR_FULLS[bk]
/* BERLIN's shaker: two hands, all the time; the seventh and the fifteenth are thrown harder (hundredths of its hardest) */
static const uint8_t B_SHK[16] = {52, 78, 50, 80, 54, 80, 48, 100, 52, 78, 50, 82, 54, 80, 48, 100};
static float dr_at(int d) { return song.dr.mine >> d & 1u ? fm_minf(DR_AT[d], 0.19f) : DR_AT[d]; }
COLD int eng_drum_needs(int d) { return (int)(100.0f * dr_at(d) + 0.5f) / 5 * 5 + 5; }     /* the density it comes in at, to be told */
int eng_drum_on(int d) { return ctl.p[L_DRUMS][P_VAR] > dr_at(d); }
COLD int eng_drum_usual(int d, int st)
{
    if (nv && d == DR_CH && N_SHK[song.tom][st])
        return (N_SHK[song.tom][st] * 100 + 21) / 42;
    if (be && d == DR_CH)
        return B_SHK[st];
    return (d == DR_CH && st % 4 == 1) || (d == DR_RIDE && st % 4 != 0) ? 72 : 100;
}
COLD static int dr_made(int d, uint32_t st, uint32_t bar)
{
    uint32_t b4 = st % 4u;
    if (nv && (d == DR_CH || d == DR_RIDE))
        return d == DR_CH ? N_SHK[song.tom][st] != 0 : b4 == 0;
    if (be && (d == DR_CH || d == DR_RIDE))
        return d == DR_CH ? B_SHK[st] != 0 : b4 == 0;
    if (du && (d == DR_TOM || d == DR_RIDE))
        return d == DR_TOM ? dusk_perc(song.tom, st, bar) != 0 : b4 == 0;
    return d == DR_KICK ? b4 == 0 : d == DR_CLAP ? st == 4 || st == 12 : d == DR_CH ? (b4 & 1u) != 0 : d == DR_OH ? b4 == 2 : d == DR_RIDE ? st % 2u == 0
         : d == DR_TOM ? TOMS[song.tom][bar & 1u] >> st & 1u : 0;
}
int eng_drum_vel(int d, int st) { return song.dr.mine >> d & 1u ? song.dr.v[d][st] : dr_made(d, (uint32_t)st, eng.bar) ? eng_drum_usual(d, st) : 0; }
COLD void eng_drum_set(int d, int st, int v)
{
    int i;
    if (!(song.dr.mine >> d & 1u)) {             /* it starts from what was sounding */
        for (i = 0; i < 16; i++)
            song.dr.v[d][i] = (uint8_t)eng_drum_vel(d, i);
        plat_cpu2_sync();
        song.dr.mine |= (uint8_t)(1u << d);
    }
    song.dr.v[d][st] = (uint8_t)v;
}
COLD void eng_song_fix(song_t *s)
{
    cell_t *c = s->bass;
    int i;
    for (i = 0; i < NDRUMS * 16; i++)
        s->dr.v[i / 16][i % 16] &= 127u;
    for (i = 0; i < NDRUMS; i++)
        s->dr.lv[i] &= 127u;
    for (i = 0; i < 48; i++) {                   /* (bass, seq and lead lie together) */
        c = i < 16 ? &s->bass[i] : i < 32 ? &s->seq[i - 16] : &s->lead[i - 32];
        c->f &= 15u;
        c->vel = c->vel > 127u ? 127u : c->vel;
        c->off &= 3u;
        c->len = c->len || !(c->f & CF_ON) ? c->len : 8u;
        c->deg = (int8_t)(c->deg < -7 ? -7 : c->deg > 14 ? 14 : c->deg);
        c->alt = (int8_t)(c->alt < -7 ? -7 : c->alt > 14 ? 14 : c->alt);
    }
    for (i = 0; i < 8 * 16; i++) {
        c = &s->tune[i / 16][i % 16];
        c->f &= 127u;
        c->vel = c->vel > 127u ? 127u : c->vel;
        c->off = c->f & CF_HAND ? c->off % 7u : c->off & 1u;
        c->len = c->len || !(c->f & CF_ON) ? c->len : 8u;
        c->deg = (int8_t)clamp_i(c->deg, c->f & CF_HAND ? -14 : -7, c->f & CF_HAND ? 28 : 14);
        c->alt = (int8_t)clamp_i(c->alt, c->f & CF_HAND ? -14 : -7, c->f & CF_HAND ? 28 : 14);
    }
    s->ped &= 3u;
    for (i = 0; i < 4; i++)
        s->prog[i] %= 7u;
    s->n = s->n < 3u ? 3u : s->n > 16u ? 16u : s->n;
    s->tom &= 7u;
}

/* ---------------------------------------------------------- the events --- */
enum { E_BASS, E_BASS_OFF, E_SEQ, E_SEQ_OFF, E_LEAD, E_LEAD_OFF, E_HIT, E_HIT_OFF, E_CHORD,                /* the second core's */
       E_KICK, E_CLAP, E_HAT, E_RIDE, E_TOM, E_CRASH, E_SNARE, E_BOOM, E_NONE };                          /* the first's */
typedef struct { uint8_t at, kind, leg; float a, b, c; } bev_t;
#define EV_MAX 48
static bev_t evs[EV_MAX];
static int nev;
COLD static void ev(float at, int kind, float a, float b, float c, int leg)
{
    bev_t *e = &evs[nev];
    if (nev >= EV_MAX)
        return;
    nev++;
    e->at = (uint8_t)(fm_clampf(at, 0.0f, (float)(BLK - 1)) * (1.0f / CHUNK));
    e->kind = (uint8_t)kind;
    e->a = a; e->b = b; e->c = c;
    e->leg = (uint8_t)leg;
}

/* a note begins: an end already written later in this block was the last note's, not its */
COLD static void ev_note(float at, int kind, float note, float vel, int leg)
{
    int i;
    for (i = 0; i < nev; i++)
        if (evs[i].kind == kind + 1 && (float)(evs[i].at * CHUNK + CHUNK) > at)
            evs[i].kind = E_NONE;
    ev(at, kind, note, vel, 0, leg);
}

static volatile int8_t pv_deg;
static volatile uint8_t pv_part;
void eng_preview(int part, int d) { pv_deg = (int8_t)d; plat_cpu2_sync(); pv_part = (uint8_t)part; }

/* the player's notes: a ring from the main loop */
#define NQ 16u
static volatile struct { int8_t note, vel; } nq[NQ];
static volatile uint32_t nq_w, nq_r;
static int8_t held[8];
static int nheld;
static uint32_t hands_on;                        /* steps until the motif may come back */
COLD void eng_note(int note, int vel)
{
    if (nq_w - nq_r >= NQ)
        return;
    nq[nq_w % NQ].note = (int8_t)note;
    nq[nq_w % NQ].vel = (int8_t)vel;
    plat_cpu2_sync();
    nq_w++;
}

/* the tune as it is played: what is being recorded */
static struct { uint32_t at, bar; float dur; uint8_t on, open, skip; } rc;
static volatile uint8_t rc_want;
void eng_rec(int on) { rc_want = (uint8_t)on; }
static int a_tune(void) { return bk != BK_UMBRAL || song.ped & 2u; }
COLD int eng_hand(int bar)
{
    int i, n = 0;
    for (i = 0; i < 16 && a_tune(); i++)
        n |= song.tune[bar & 7][i].f & CF_HAND;
    return n != 0;
}
/* the step to sing over the chord ch: the player's word; what was played, as it was over its own chord */
static int hand_deg(const cell_t *c, int d, int ch) { return c->f & CF_MINE || ((c->f & CF_HAND) && c->off == ch) ? d : fit(d, ch); }

/* ------------------------------------------------------- the sequencer --- */
static struct {
    float to_base;                               /* samples from this block's start to the next step, unswung */
    uint32_t s;                                  /* the next step, since the start or the drop */
    float off_bass, off_seq, off_lead, off_hit;  /* samples to each note's end; < 0 none */
    float off_pv;                                /* and to a chord's heard while stopped; 0 none */
    int chord, running, key, scale;              /* (the chord the pads hold, and its key and scale) */
    int brk;                                     /* eng.brk */
    uint32_t drop_at, climb;                     /* the step the drop lands on; the steps the climb to it has */
    int boom;                                    /* the break has not had its first bar line yet */
    int hit;                                     /* steps left of the first kick's bar, 16..1: it has room, and the boom under it */
    int drop, late, fill;                        /* DT_, for the one coming; steps still without the kick; a snare of the drop's on its way */
    float p;
    float lift;                                  /* 1 at a drop, back to 0 over 32 bars: everything there, a little more */
    int scene;
    uint32_t seq_s;
    float roll_at, roll_n, roll_v, roll_p;       /* the thirty-second to come; how far the roll has grown */
} sq;
/* the boom: a sine that falls onto the chord's root in the first beat of a drop and rings for one or two, from under the kick */
static struct { int on; float ph, hz, fall, up, down; } bm;
static volatile int8_t scene_next = -1;
static volatile uint8_t scene_clean;             /* it brings every track's own sound as well */

static const struct { uint8_t mute[4]; float var_drums, tension; uint8_t autolead; } SCENES[NBANKS][NSCENES] = {{
    {{0, 0, 1, 0}, .15f, .2f, 0}, {{0, 0, 0, 0}, .5f, .4f, 0}, {{0, 0, 0, 0}, .7f, .5f, 1}, {{0, 0, 0, 0}, 1.0f, .65f, 1}, {{1, 1, 0, 0}, .5f, .35f, 1}},
    {{{0, 0, 1, 0}, .15f, .2f, 0}, {{0, 0, 0, 0}, .5f, .4f, 0}, {{0, 0, 0, 0}, .7f, .5f, 1}, {{0, 0, 0, 0}, 1.0f, .65f, 1}, {{1, 0, 0, 0}, .5f, .5f, 1}},      /* (its break stands on one long low note) */
    {{{0, 1, 1, 0}, .15f, .3f, 0}, {{0, 0, 1, 0}, .5f, .4f, 1}, {{0, 0, 0, 0}, .7f, .5f, 1}, {{0, 0, 0, 0}, .85f, .6f, 1}, {{1, 1, 0, 0}, .5f, .5f, 1}},
    {{{0, 1, 1, 0}, .15f, .4f, 0}, {{0, 0, 1, 0}, .5f, .45f, 1}, {{0, 0, 0, 0}, .7f, .5f, 1}, {{0, 0, 0, 0}, .92f, .6f, 1}, {{1, 1, 0, 0}, .5f, .45f, 1}}};      /* (the first eight bars of its drop have no hat and no tune) */
#define SCENE SCENES[bk]
static void scene_lands(int sc);
void eng_scene(int s)                            /* (stopped, there is no bar to wait for) */
{
    scene_clean = 0;
    scene_next = (int8_t)s;
    if (!sq.running)
        scene_lands(s);
}
static void track_as_new(int l)                  /* its knobs, sound, envelope and movement */
{
    static const float P[NLAYERS][NPARAMS] = {{.15f, .5f, .5f, .75f}, {.2f, .5f, .6f, .75f}, {.45f, .5f, .4f, .75f}, {.2f, .5f, .6f, .75f}};
    int k;
    for (k = 0; k < NPARAMS; k++)
        ctl.p[l][k] = P[l][k];
    for (k = 0; k < NENV; k++)
        ctl.env[l][k] = l == L_PADS && k == EN_S ? 1.0f : 0.5f;
    ctl.sound[l] = 0;
    for (k = 0; k < NSUBS; k++)
        if (SUB_OF(k) == l)
            ctl.sub[k] = 0.75f;
    ctl.lfo[l].depth = 0.0f;
    ctl.lfo[l].rate = 2;
    ctl.lfo[l].shape = LS_SINE;
    ctl.lfo[l].dest = LD_CUT;
    for (int i = 0; i < NDRUMS && l == L_DRUMS; i++)
        ctl.verb[i] = i == DR_KICK ? 0 : VERB_MADE;
}
COLD static void scene_lands(int sc)
{
    int i;
    if (scene_clean) {
        for (i = 0; i < NLAYERS; i++)
            track_as_new(i);
        for (i = 0; i < NSLOTS; i++)
            ctl.fx_on[i] = 0;
        ctl.space = 0.5f;
        ctl.chord = -1;
    }
    for (i = 0; i < NLAYERS; i++)
        ctl.mute[i] = SCENE[sc].mute[i];
    for (i = 0; i < NSUBS; i++)                  /* (a scene says who plays: nobody stays out unseen) */
        ctl.smute[i] = 0;
    ctl.p[L_DRUMS][P_VAR] = SCENE[sc].var_drums;
    ctl.tension = SCENE[sc].tension;
    ctl.autolead = SCENE[sc].autolead;
    ctl.scene = (int8_t)sc;
    scene_next = -1;
}
/* another style comes in: the scene stays, as that style has it; what the player has changed in it since stays too */
COLD static void scene_follows(int old)
{
    int i;
    if (ctl.scene < 0 || old == bk)
        return;
#define FOLLOW(v, m) do { if ((v) == SCENES[old][ctl.scene].m) (v) = SCENE[ctl.scene].m; } while (0)
    for (i = 0; i < NLAYERS; i++)
        FOLLOW(ctl.mute[i], mute[i]);
    FOLLOW(ctl.p[L_DRUMS][P_VAR], var_drums);
    FOLLOW(ctl.tension, tension);
    FOLLOW(ctl.autolead, autolead);
#undef FOLLOW
}
int eng_scene_waiting(void) { return scene_next; }
#ifdef PLAT_HOST
int eng_drop_kind(void) { return sq.drop; }
#endif

/* the slot an effect is on in now, or -1 */
COLD static int fx_at(int type)
{
    int i;
    for (i = 0; i < NSLOTS; i++)
        if (ctl.fx_on[i] && ctl.fx[i].type == type)
            return i;
    return -1;
}

/* ------------------------------------------------------- the movements --- */
const uint8_t LFO_STEPS[NLRATE] = {64, 32, 16, 8, 4, 3, 2, 1};
static float lfo_v[NLAYERS][BLK / CHUNK + 1];    /* depth included; [0] is where the last block ended */
float eng_lfo_wave(int shape, float ph, uint32_t turn)
{
    switch (shape) {
    case LS_SINE: return fm_sin_turns(ph);
    case LS_TRI: return ph < 0.25f ? 4.0f * ph : ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f;
    case LS_DOWN: return 1.0f - 2.0f * ph;
    case LS_UP: return 2.0f * ph - 1.0f;
    case LS_SQUARE: return ph < 0.5f ? 1.0f : -1.0f;
    default: {
        mt_rng_t r = {(turn + 1u) * 2654435761u};
        mt_rand(&r);
        return mt_randf(&r);
    }
    }
}
COLD static void lfos(void)
{
    int l, c;
    for (l = 0; l < NLAYERS; l++) {
        float d = ctl.lfo[l].depth, per = (float)LFO_STEPS[ctl.lfo[l].rate % NLRATE], v = lfo_v[l][BLK / CHUNK], x = 0.0f;
        lfo_v[l][0] = v;
        for (c = 1; c <= BLK / CHUNK; c++) {
            if (d > 0.0f || v != 0.0f) {
                x = (gpos + gstep * (float)(c * CHUNK)) / per;
                v += (d * eng_lfo_wave(ctl.lfo[l].shape, x - (float)(int)x, (uint32_t)x) - v) * 0.22f;     /* 3 ms: no corner clicks */
                if (d <= 0.0f && fm_fabsf(v) < 1e-4f)
                    v = 0.0f;
            }
            lfo_v[l][c] = v;
        }
        x = gpos / per;
        eng.lfo_ph[l] = x - (float)(int)x;
    }
}
static float lfo_to(int l, int dest, int c) { return ctl.lfo[l].dest == dest ? lfo_v[l][c] : 0.0f; }
static float bi(float v) { return 2.0f * v - 1.0f; }              /* 0..1 -> -1..1 */
static float bend_of(float v) { return 2.0f * v * fm_fabsf(v); }  /* semitones: fine at first, two at the end */

static float tail_g = 1.0f;                      /* the echo and the reverb, just after a drop */
static int tops_on(void) { return !eng.mute[L_DRUMS] && !eng.smute[SB_TOPS]; }
static float layer_on(int l) { return eng.mute[l] ? 0.0f : 1.0f; }
COLD static void bfx_rest(void)
{
    ctl.bfx[BF_FILTER] = 0.5f;
    ctl.bfx[BF_NOISE] = ctl.bfx[BF_VERB] = ctl.bfx[BF_ECHO] = 0.0f;
}
static void mutes_land(void)                     /* at once; but once the break is let go, with the drop */
{
    int i;
    for (i = 0; i < NLAYERS && sq.brk < 2; i++)
        eng.mute[i] = ctl.mute[i];
    for (i = 0; i < NSUBS && sq.brk < 2; i++)
        eng.smute[i] = ctl.smute[i];
}

/* the player's roll: a snare in eighths, sixteenths or thirty-seconds that grows for a bar as it is held. It sounds
 * whatever is muted, and stopped too: it is the hand's */
COLD static void roll(float at, uint32_t st, int slot, float len)
{
    float a = ctl.fx[slot].a, v = ctl.fx[slot].amt * (1.0f / 0.6f) * (0.6f + 0.4f * sq.roll_p);
    sq.roll_p = fm_minf(1.0f, sq.roll_p + 1.0f / 16.0f);
    if (a >= 0.33f || st % 2u == 0)
        ev(at, E_SNARE, ctl.fx[slot].b, v * (st % 4u == 0 ? 1.0f : 0.78f), 0, 0);
    if (a > 0.66f) {
        sq.roll_at = at + 0.5f * len;
        sq.roll_n = ctl.fx[slot].b;
        sq.roll_v = 0.66f * v;
    }
}

/* how hard a drum comes on this step: as the player wrote it, or as it is made */
COLD static float dr_hit(int d, uint32_t st, float dens, float made)
{
    if (song.dr.mine >> d & 1u)
        made = (float)song.dr.v[d][st] * 0.01f * DR_FULL[d];
    return dens > dr_at(d) ? made * ((float)song.dr.lv[d] * 0.01f) : 0.0f;
}
#include "midi.h"
COLD static void dr_ev(float at, int d, float a, uint32_t st, float hats, float tune)      /* (a: with its bit of chance already; hats: their length, or how far the toms have wandered) */
{
    static const uint8_t T[4] = {45, 52, 57, 48};
    const float cut = ctl.p[L_DRUMS][P_CUT], vol = ctl.p[L_DRUMS][P_VOL];
    if (a <= 0.0f)
        return;
    if (d != DR_SNARE && d != DR_CRASH)          /* (those two, from their events: they come from elsewhere too) */
        mi_drum(d, a / DR_FULL[d]);
    if (nv && (d == DR_CH || d == DR_OH || d == DR_RIDE)) {       /* NOVA's: a shaker of two hands, an open one behind the kick */
        const float l = (0.4f + 1.2f * cut) * hats;
        if (d == DR_CH)
            ev(at, E_HAT, 0.75f * a, 0.022f * (1.0f + 0.6f * a) * l, st & 1u ? 0.22f : -0.12f, 0);
        else
            ev(at, E_RIDE, d == DR_OH ? a : 0.6f * a, d == DR_OH ? 0.10f * l : 0.14f * hats, d == DR_OH ? 0.1f : -0.15f, 0);
        return;
    }
    if (be && (d == DR_CH || d == DR_OH || d == DR_RIDE)) {       /* BERLIN's: a shaker; the open one, short; a ride far away */
        const float l = (0.4f + 1.2f * cut) * hats;
        if (d == DR_CH)
            ev(at, E_HAT, a, l, st & 1u ? 1.0f : 0.0f, 0);
        else
            ev(at, E_RIDE, a, d == DR_OH ? 0.26f * l : 0.16f * hats, d == DR_OH ? 0.0f : -0.2f, 0);
        return;
    }
    if (du && d >= DR_CH && d <= DR_RIDE) {      /* DUSK's: a tick, the hat between the beats, wood and skins */
        const float l = (0.4f + 1.2f * cut) * hats;
        const int what = d != DR_TOM ? 0 : song.dr.mine >> DR_TOM & 1u ? 1 + (int)(st & 1u) : dusk_perc(song.tom, st, (uint32_t)hats);
        if (d == DR_CH)
            ev(at, E_HAT, a, 0.40f * l, st & 2u ? 1.0f : 0.0f, 0);
        else if (d != DR_TOM)
            ev(at, E_RIDE, a, d == DR_OH ? 0.060f * l : 0.16f * hats, d == DR_OH ? 0.0f : -0.2f, 0);
        else if (what == 2)
            ev(at, E_TOM, (st & 2u ? 41.0f : 44.0f) + tune, 7.0f * a, 0, 0);
        else
            ev(at, E_CLAP, a, tune, (float)what, 0);
        return;
    }
    switch (d) {
    case DR_KICK: ev(at, E_KICK, fm_minf(a, 1.2f), 0, 0, 0); break;
    case DR_SNARE: ev(at, E_SNARE, 0.5f + tune * (1.0f / 24.0f), a, 0, 0); break;
    case DR_CLAP: ev(at, E_CLAP, a, 0, 0, 0); break;
    case DR_CH: ev(at, E_HAT, a, (0.018f + 0.028f * cut) * hats, -0.12f, 0); break;
    case DR_OH: ev(at, E_HAT, a, (0.07f + 0.12f * cut) * hats, 0.08f, 0); break;
    case DR_TOM: ev(at, E_TOM, (float)T[(st + (uint32_t)hats) & 3u] + tune, a, (st & 2u) ? 0.4f : -0.4f, 0); break;
    case DR_RIDE: ev(at, E_RIDE, a, 0.2f * hats, st % 4u == 0 ? 0.25f : -0.25f, 0); break;
    default: ev(at, E_CRASH, a * vol * (1.0f / 0.75f) * (ctl.sub[SB_TOPS] * (1.0f / 0.75f)), 0.75f, 0, 0); break;           /* (it sounds past the drums' level: with it, then) */
    }
}

/* ---- NOVA: where the song stands, and its tune */
static int nv_wide;                              /* the break, held or as a scene: the tune is sung long and high */
static int nv_land;                              /* blocks left of a drop's landing: what rang before it goes at once */
static uint32_t nv_age;                          /* steps since that changed, or since the drop: what grows by itself grows with it */
COLD static void nova_say(float at, int note, float vel, int how, float n, float len)
{
    ev_note(at, E_LEAD, (float)note, vel, how);
    sq.off_lead = at + n * len;
}
COLD static void nova_lead(float at, uint32_t st, uint32_t bar, uint32_t tb, int ch, float len)
{
    const int wide = nv_wide && !eng_hand((int)(tb & 6u)) && !eng_hand((int)(tb | 1u));      /* (recorded, it is sung as it was played) */
    const float var = ctl.p[L_MELODY][P_VAR];
    const cell_t *row = song.tune[wide ? tb & 6u : tb], *c = &row[st];
    if (wide) {                                  /* the call's notes, each once: home, up, and the third one stays */
        static const uint8_t AT[4][4] = {{0}, {0, 8}, {0, 6, 8}, {0, 6, 8, 28}};
        const uint32_t s2 = (tb & 1u) * 16u + st, p = tb / 2u;
        int d[4] = {0}, own[4] = {0}, n = 0, i;
        for (i = 0; i < 16; i++) {
            c = &row[i];
            if (!(c->f & CF_A) || (c->f & (CF_STAB | CF_CHOP)) || (n && d[n < 4 ? n - 1 : 3] == c->deg))
                continue;
            if (n < 4)
                n++;
            d[n - 1] = c->deg;                   /* (too many: the last one takes the fourth's place) */
            own[n - 1] = c->f & CF_MINE;
        }
        for (i = 0; i < n; i++) {
            uint32_t a = n == 4 && i == 3 && p == 3u ? 18u : AT[n - 1][i], b = i + 1 < n ? n == 4 && i == 2 && p == 3u ? 18u : AT[n - 1][i + 1] : a >= 28u ? 32u : a >= 18u ? 30u : 26u;
            if (a != s2)
                continue;
            if (b - a > 18u)
                b = a + 18u;                     /* a breath */
            nova_say(at, tune_note(own[i] || b - a < 4u ? d[i] : fit(d[i], ch), ch) + 12, (p ? 0.85f : 0.75f) + 0.04f * (float)(p + (uint32_t)i), i ? 4 : 0, (float)(b - a) + 0.1f, len);
        }
        return;
    }
    {
        const int later = (bar / 8u) & 1u, stab = c->f & CF_STAB, chop = c->f & CF_CHOP;         /* every other eight bars it goes its other way */
        int d = later ? c->alt : c->deg;
        if (!(c->f & (var > 0.6f ? CF_ON : later ? CF_B : CF_A)) || ((stab || chop) && var < 0.25f))      /* Variation: the call alone .. as written .. all of it */
            return;
        if (c->f & CF_HAND || c->len > 24u)
            d = hand_deg(c, d, ch);                      /* (a quick one may pass) */
        nova_say(at, tune_note(d, ch), (float)c->vel * 0.01f, stab ? 8 : chop ? c->off ? 6 : 7 : c->f & CF_SLIDE ? 4 : 0, (float)c->len * 0.125f, len);
    }
}

/* ---- BERLIN: the tune, two bars of it at a time, each note with its way into the echo: shut on the highest, that starts the phrase, open on
 * the others. The chord: struck where its rhythm says, the hits that say so into the echo */
COLD static void berlin_lead(float at, uint32_t st, uint32_t bar, uint32_t tb, int ch, float len)
{
    const float var = ctl.p[L_MELODY][P_VAR];
    const cell_t *row = song.tune[tb], *c = &row[st];
    const int later = (bar / 8u) & 1u;
    int d = later ? c->alt : c->deg, top = -99, i, n = nev;
    if (!(c->f & (var > 0.6f ? CF_ON : later ? CF_B : CF_A)) || (var < 0.25f && c->vel < 82u && !(c->f & (CF_MINE | CF_HAND))))
        return;
    for (i = 0; i < 16; i++)
        if ((row[i].f & CF_ON) && row[i].deg > top)
            top = row[i].deg;
    if (var > 0.75f && !(c->f & (CF_MINE | CF_HAND)) && (st * 5u + bar) % 7u == 3u)
        d += 7;                                  /* (Variation, all the way: a note now and then an octave up) */
    ev_note(at, E_LEAD, (float)berlin_note(c->f & CF_HAND || c->len > 24u ? hand_deg(c, d, ch) : d, ch), (float)c->vel * 0.01f * (1.0f + 0.05f * mt_randf(&hum)), 0);
    if (nev > n)
        evs[nev - 1].c = c->deg == top && c->vel >= 90u ? 0.0f : 0.9f;
    sq.off_lead = at + (float)c->len * 0.125f * len;
}
COLD static void berlin_hit(float at, uint32_t st, uint32_t bar, float len)
{
    const uint32_t s2 = (bar & 1u) * 16u + st;
    const cell_t *c = &song.lead[s2 / 2u];
    const int n = nev;
    if (!(c->f & CF_ON) || c->off != (s2 & 1u))
        return;
    ev_note(at, E_HIT, (float)sq.chord, (float)c->vel * 0.01f, 0);
    if (nev > n)
        evs[nev - 1].c = 0.1f * (float)c->deg;
    sq.off_hit = at + (float)c->len * 0.125f * len;
}

/* ---- DUSK: the line, as it is written; the first eight bars one way, the next the other */
COLD static void dusk_lead(float at, uint32_t st, uint32_t bar, uint32_t tb, int ch, float len)
{
    const float var = ctl.p[L_MELODY][P_VAR];
    const cell_t *c = &song.tune[tb][st];
    const int later = (bar / 8u) & 1u, d = later ? c->alt : c->deg;
    if (!(c->f & (var > 0.6f ? CF_ON : later ? CF_B : CF_A)))
        return;
    ev_note(at, E_LEAD, (float)lead_deg(c->f & (CF_HAND | CF_MINE) || c->len > 24u ? hand_deg(c, d, ch) : d, ch), (float)c->vel * 0.01f, 0);
    sq.off_lead = at + (float)c->len * 0.125f * len;
}
/* its arpeggio's step: the note of the chord it stands for, the odd bars their own. WATER fills what is empty, an octave under, and doubles */
COLD static void dusk_arp(float at, uint32_t st, uint32_t bar, const cell_t *c, int ch, float len)
{
    static const uint8_t W[16] = {0, 7, 4, 9, 0, 4, 7, 9, 0, 9, 4, 7, 0, 7, 9, 4};
    const float var = ctl.p[L_MELODY][P_VAR];
    const int odd = bar & 1u, mine = c->f & CF_MINE, water = D_SYN[ctl.sound[L_MELODY] % NS_SYNTH].arp == 1 + SV_WATER;
    int on = (c->f & (odd ? CF_B : CF_A)) && (var >= 0.25f || c->vel >= 80u || mine), d = odd ? c->alt : c->deg;
    float v = (float)c->vel * 0.01f + 0.05f * mt_randf(&hum);
    if (water && on && !mine)
        d -= 7;
    if (water && !on && var >= 0.25f) {
        on = 1;
        d = W[st];
        v = 0.55f + 0.05f * mt_randf(&hum);
    }
    if (!on)
        return;
    d = mine ? d : dusk_snap(d, ch);
    if (var > 0.6f && !mine && (st * 7u + bar) % 5u == 1u)
        d += 7;
    ev_note(at, E_SEQ, (float)seq_note(d, ch), v, 0);
    sq.off_seq = at + 0.09f * (float)c->len * len;
    if (water && (st % 4u == 2u || st % 8u == 5u) && var > 0.3f)
        ev(at, E_SEQ, (float)seq_note(dusk_snap(W[(st + 6u) & 15u], ch) + 7, ch), 0.6f * v, 0, 0);
}

COLD static void step(float at)
{
    uint32_t s = sq.s, bar = s / 16u, st = s % 16u, b4 = st % 4u;
    float len = 44100.0f * 15.0f / (float)ctl.bpm, dens = ctl.p[L_DRUMS][P_VAR], dens0, v = 1.0f + 0.08f * mt_randf(&hum);
    uint32_t breath, left, cbar;
    int boom = 0;
    int i, ch, root, kicks, sung, gap = 0, drums, tops, hole = 0, ko = fx_at(FX_KICK), ro = fx_at(FX_ROLL);
    float hats = fm_exp2f(3.2f * (ctl.env[L_DRUMS][EN_S] - 0.5f) + 2.0f * lfo_to(L_DRUMS, LD_CUT, 0)), tune = bend_of(lfo_to(L_DRUMS, LD_PITCH, 0));
    float kv = ko < 0 ? 1.0f : 1.0f - ctl.fx[ko].amt;

    /* the break: the kick and the bass leave on the beat, and it climbs for as long as it is held. Let go, the bar
     * under way ends as it was and whole bars climb by themselves to the drop, over the chords that lead back to the
     * first. Let go up to an eighth late, the bar just begun is the first of them */
    mutes_land();
    drums = !eng.mute[L_DRUMS];
    tops = tops_on();
    if ((ctl.brk || ctl.brk_hit) && sq.brk != 1 && (sq.brk || b4 < 2u)) {
        ctl.brk_hit = 0;
        if (!sq.brk) {
            sq.boom = 1;
            fl_l[0] = fl_l[1] = fl_r[0] = fl_r[1] = (mt_svf_t){0};
            sq.p = 0.0f;
        }
        sq.brk = 1;
        sq.late = 0;
    } else if (sq.brk == 1 && !ctl.brk) {
        ctl.brk_hit = 0;                         /* (REC again within the same step: it is the same break) */
        sq.brk = 2;
        sq.climb = 16u * BUILD_BARS(ctl.build);
        sq.drop_at = (s / 16u + (st > 2u)) * 16u + sq.climb;
        sq.drop = ctl.drop % NDROPS;
    } else if (sq.brk == 2 && s + DROP_SET < sq.drop_at)
        sq.drop = ctl.drop % NDROPS;             /* (on its way, it can still be another) */
    if (sq.hit > 0)
        sq.hit--;
    breath = sq.drop == DT_ROLL ? 2u : sq.drop == DT_STRAIGHT ? 0u : 4u;
    if (sq.brk >= 2 && s >= sq.drop_at) {        /* the drop: the song starts again from here, with everything */
        sq.brk = 0;
        tail_g = 1.0f - fm_maxf(0.6f, 0.85f * fm_maxf(ctl.bfx[BF_VERB], ctl.bfx[BF_ECHO]));     /* what was ringing steps back for the kick */
        bfx_rest();
        sq.s = s = 0;
        sq.seq_s = 0;
        bar = st = b4 = 0;
        nv_age = 256;                            /* (a drop comes in whole: it does not grow) */
        nv_land = 70;
        sq.p = 0.0f;
        sq.lift = 1.0f;
        sq.late = sq.drop == DT_LATE ? 16 : 0;
        boom = !sq.late;
        eng.drops++;
        ev(at, E_CRASH, nv ? 1.3f : 0.8f, nv ? 1.1f : 0.75f, 0, 0);
    } else if (sq.brk >= 2 && sq.drop_at - s <= breath)
        sq.brk = 3;
    gap = sq.brk == 3 && sq.drop != DT_TAPE;     /* (the tape has to have something on it) */
    left = sq.brk >= 2 ? sq.drop_at - s : 0;
    if (sq.brk == 1 || (sq.brk == 2 && left > sq.climb))
        sq.p += (0.85f - sq.p) * (1.0f / 44.0f); /* held, it climbs: three quarters of the way in four bars; the rest is the drop's */
    else if (sq.brk == 2)
        sq.p += (1.0f - sq.p) / (float)(sq.drop_at - s - breath);          /* in a straight line, all the way */
    eng.brk = (uint8_t)sq.brk;
    eng.to_drop = (uint8_t)left;
    eng.build = (uint8_t)(sq.climb / 16u);
    cbar = left && left <= sq.climb ? 8u - (left + 15u) / 16u : bar;           /* the climb is the end of the song's eight bars */
    if (sq.boom && sq.brk && st == 0) {
        sq.boom = 0;
        ev(at, E_CRASH, 0.8f, 0.4f, 0, 0);       /* the break's own first bar line */
    }
    eng.progress = sq.p;

    if (st == 0) {
        int sc = scene_next;
        if (sc >= 0 && sq.brk < 2) {            /* (let go: what is chosen now comes in with the drop) */
            scene_lands(sc);
            dens = ctl.p[L_DRUMS][P_VAR];
        }
        mutes_land();
        drums = !eng.mute[L_DRUMS];
        tops = tops_on();
        if (song_new && sq.brk < 2) {
            song = song_next;
            song_new = 0;
            lands++;
            sq.seq_s = 0;
            if (loop_go) {
                loop_go = 0;
                ctl.chord = -1;
                if (!sq.brk)
                    sq.s = s = bar = cbar = 0;
                rc.bar = rc.skip ? 0u : ~0u;     /* (a hair early, the first note is in already) */
            }
        }
        if (sq.lift > 0.0f && s > 0)                       /* (the first bar whole: the desk opens at once) */
            sq.lift = fm_maxf(0.0f, sq.lift - 1.0f / 32.0f);
    }
    dens0 = dens;
    dens = fm_clampf(dens + (sq.lift > 0.5f ? 0.4f : 0.0f), 0.0f, 1.0f);   /* a drop brings its ride for 16 bars */
    if (nv && (st == 0 || sq.brk)) {
        const int w = sq.brk || (ctl.scene == SC_VOID && eng.mute[L_DRUMS]);
        if (w != nv_wide && !nv_land)
            nv_age = 0;
        nv_wide = w;
    }
    nv_age++;

    ch = ctl.chord >= 0 ? ctl.chord : song.prog[(be ? cbar : cbar / 2u) & 3u];        /* (BERLIN's go by a bar each) */
    if (ch != sq.chord || ctl.key != sq.key || ctl.scale != sq.scale) {      /* (a new key or scale: the pads go there too, now) */
        sq.chord = ch;
        sq.key = ctl.key;
        sq.scale = ctl.scale;
        ev(at, E_CHORD, (float)ch, (float)(sq.scale % NSCALES), 0, 0);
    }
    kicks = drums && !eng.smute[SB_KICK] && sq.brk == 0 && kv > 0.03f;
    if (sq.late > 0) {                           /* the late kick: a bar without it, four snares, and there it is */
        kicks = 0;
        if (tops && sq.late <= 4 && ro < 0)
            ev(at, E_SNARE, 0.45f + 0.1f * (float)(4 - sq.late), 1.5f - 0.18f * (float)(sq.late - 1), 0, 0);
        if (--sq.late == 0)
            sq.late = -1;
    } else if (sq.late < 0) {
        sq.late = 0;
        boom = 1;
        ev(at, E_CRASH, 0.8f, 0.75f, 0, 0);
    }

    if (boom && kicks) {                         /* the first kick back: alone in its beat, but for the boom */
        int low;
        (void)eng_chord_of(sq.chord, &root, &low);
        if (nv)                                  /* the bass's own note, whatever the chord is over it */
            root = (song.ped & 1u) && ctl.chord < 0 && ctl.autolead && !eng.mute[L_MELODY] ? 0 : low;
        sq.hit = 16;
        ev(at, E_BOOM, 55.0f * fm_exp2f((float)((root + ctl.key + 126) % 12 - 6) * (1.0f / 12.0f)), 0, 0, 0);       /* 39..73 Hz */
    }
    if (kicks)
        dr_ev(at, DR_KICK, dr_hit(DR_KICK, st, dens, b4 == 0 ? 1.0f : 0.0f) * (s < 1u && sq.lift > 0.9f ? nv ? 1.25f : 1.12f : 1.0f) * kv, st, hats, tune);
    if (tops && sq.brk == 0) {
        float t = dr_hit(DR_TOM, st, bk ? dens0 : dens, dr_made(DR_TOM, st, bar) || (!du && bar % 8u == 7u && st >= 12) ? DR_FULL[DR_TOM] : 0.0f);
        dr_ev(at, DR_SNARE, dr_hit(DR_SNARE, st, dens, 0.0f), st, hats, tune);
        dr_ev(at, DR_CLAP, dr_hit(DR_CLAP, st, dens, st == 4 || st == 12 ? DR_FULL[DR_CLAP] : 0.0f), st, hats, tune);
        dr_ev(at, DR_CH, dr_hit(DR_CH, st, dens, nv ? (float)N_SHK[song.tom][st] * 0.01f : be ? (float)B_SHK[st] * 0.0042f : du ? (b4 == 1 ? 0.37f : b4 == 3 ? 0.50f : 0.0f) : b4 == 1 ? 0.3f : b4 == 3 ? 0.42f : 0.0f) * v, st, hats, tune);
        dr_ev(at, DR_OH, dr_hit(DR_OH, st, dens, b4 == 2 ? DR_FULL[DR_OH] : 0.0f) * v, st, hats, tune);        /* (after the closed one: together, it wins) */
        dr_ev(at, DR_RIDE, dr_hit(DR_RIDE, st, dens, b4 == 0 ? DR_FULL[DR_RIDE] : b4 == 2 && !bk ? 0.3f : 0.0f), st, hats, tune);
        if (t > 0.0f)                            /* (the made ones wander from bar to bar; the written ones stay) */
            dr_ev(at, DR_TOM, t * (0.55f + (du ? 0.05f : 0.15f) * mt_randf(&hum)), st, song.dr.mine >> DR_TOM & 1u ? 0.0f : (float)(bar & 3u), tune);
        dr_ev(at, DR_CRASH, dr_hit(DR_CRASH, st, dens, 0.0f), st, hats, tune);
    }
    if (!gap && sq.brk >= 2 && (tops || !drums) && ro < 0 && left <= sq.climb && (sq.drop == DT_ROLL || (sq.drop == DT_STRAIGHT && left <= 4u))) {
        /* the snares, with the drums out too (as the player's roll): four to the bar for half of the way, eight, and in the last bar sixteen and thirty-two, each a little
         * higher and harder; or the last four, straight in */
        int one = sq.climb == 16u || sq.drop == DT_STRAIGHT;
        uint32_t k = 16u - left, k0 = sq.climb - left;
        float x = one ? (float)k * (1.0f / 15.0f) : (float)k0 / (float)(sq.climb - 1u), n = 0.3f + 0.55f * x, a = (one ? 0.9f + 1.1f * x : 0.6f + 1.4f * x) * (b4 == 0 ? 1.0f : 0.82f);
        if (one ? k >= 8u || (k >= 4u ? k % 2u == 0 : k == 0) : left <= 16u || (left <= sq.climb / 2u ? st % 2u == 0 : b4 == 0))
            ev(at, E_SNARE, n, a, 0, 0);
        if (sq.drop == DT_ROLL && left <= (one ? 4u : 8u)) {
            sq.fill = 1;
            sq.roll_at = at + 0.5f * len;
            sq.roll_n = n + 0.02f;
            sq.roll_v = 0.8f * a;
        }
    }
    if (!bk && !gap && sq.brk && tops && sq.p > 0.5f && (sq.p > 0.8f || st % 2u == 0) && (sq.brk == 1 || sq.drop != DT_ROLL))      /* the climb */
        ev(at, E_TOM, sq.p > 0.9f ? 69.0f : sq.p > 0.8f ? 64.0f : 57.0f, 0.2f + 0.2f * sq.p + (b4 == 0 ? 0.12f : 0.0f), 0, 0);
    if (ro >= 0 && !gap)
        roll(at, st, ro, len);

    /* NOVA's drop: the bass stays on the home note while the chords move over it, and goes with them in the last two bars of eight */
    root = nv && (song.ped & 1u) && ctl.chord < 0 && ctl.autolead && !eng.mute[L_MELODY] && !nv_wide && cbar % 8u < 6u ? 0 : ch;
    if (nv && nv_wide) {                         /* and its break has one long low one, until it climbs */
        if (sq.brk < 2 && ((st == 0 && cbar % 2u == 0) || nv_age == 1u)) {
            ev_note(at, E_BASS, (float)bass_note(ch, 0), 0.7f, 0);
            sq.off_bass = at + ((cbar & 1u ? 15.0f : 31.0f) - (float)st) * len;
        }
    } else if (sq.brk == 0) {                    /* the bass. Variation: the root and its strong notes .. as written .. its turns .. leaps */
        const cell_t *c = &song.bass[st];
        float var = ctl.p[L_BASS][P_VAR];
        int turn = var >= 0.5f && (bk ? bar % 2u == 1u : bar % 4u == 3u), mine = c->f & CF_MINE, d = turn ? c->alt : c->deg;
        if ((c->f & (turn ? CF_B : CF_A)) && (var >= 0.25f || c->vel >= 80u || mine)) {
            if (var < 0.25f && !mine)
                d = 0;
            if (var > 0.75f && !mine && d <= 2 && (st * 5u + bar) % 7u == 3u)
                d += 7;
            ev_note(at, E_BASS, (float)bass_at(root, d), (float)c->vel * 0.01f, c->f & CF_SLIDE);
            sq.off_bass = at + (float)c->len * 0.125f * len * (du && ctl.sound[L_BASS] < DB_OWN ? D_BLEN[ctl.sound[L_BASS]] : 1.0f);
        } else if (du && ctl.sound[L_BASS] == DB_ROLL && !(c->f & CF_ON) && st % 4u) {       /* ROLL: every note has a lighter one behind it */
            c = &song.bass[st - 1u];
            if ((c->f & (turn ? CF_B : CF_A)) && c->vel >= 80u) {
                d = var < 0.25f ? 0 : turn ? c->alt : c->deg;
                ev_note(at, E_BASS, (float)bass_at(root, d + (st == 15u && (bar & 1u) ? 7 : 0)), st % 8u == 7u ? 0.75f : 0.5f, 0);
                sq.off_bass = at + 0.55f * len;
            }
        }
    }
    {
        uint32_t k = sq.seq_s % song.n;
        const cell_t *c = &song.seq[k];
        float var = ctl.p[L_MELODY][P_VAR];
        int mine = c->f & CF_MINE;
        eng.seq_at = (uint8_t)k;
        sq.seq_s = s % 128u == 127u ? 0 : sq.seq_s + 1u;   /* comes home every eight bars */
        hole = !(c->f & CF_A) || (var < 0.25f && c->vel < 60u && !mine);  /* Variation: thinner .. leaping */
        if (!hole && !gap && nv) {               /* (its break has none; the climb brings it back) */
            int up = var > 0.6f && (k * 7u + bar) % 5u == 1u ? 12 : 0;
            if (!nv_wide || sq.brk >= 2) {
                ev_note(at, E_SEQ, (float)(bass_note(root, c->deg) + up), (float)c->vel * 0.01f * (1.0f + 0.1f * mt_randf(&hum)), 0);
                sq.off_seq = at + (0.48f + 0.35f * var) * (float)c->len * 0.125f * len;
            }
        } else if (du) {
            if (!gap)
                dusk_arp(at, st, bar, c, ch, len);
        } else if (!hole && !gap && be) {
            ev_note(at, E_SEQ, (float)(berlin_metal(mine ? c->deg : fit_seq(c->deg, ch), ch) + (var > 0.6f && (k * 7u + bar) % 5u == 1u ? 12 : 0)), (float)c->vel * 0.01f, 0);
        } else if (!hole && !gap) {
            int up = var > 0.6f && (k * 7u + bar) % 5u == 1u ? 12 : 0;
            ev_note(at, E_SEQ, (float)(seq_note(mine ? c->deg : fit_seq(c->deg, ch), ch) + up), (float)c->vel * 0.01f * (1.0f + 0.12f * mt_randf(&hum)), 0);
            sq.off_seq = at + (0.45f + 0.35f * var) * (float)c->len * 0.125f * len;
        }
        k = (cbar % 4u) * 4u + st / 4u;
        c = &song.lead[k];
        eng.lead_at = (uint8_t)k;
        eng.prog_at = (uint8_t)((be ? cbar : cbar / 2u) & 3u);
        if (hands_on)
            hands_on--;
        {
            const cell_t *t = &song.tune[cbar % 8u][st];
            sung = ctl.autolead && !nheld && !gap && !rc.skip && (!hands_on || (rc.on && t->f & CF_HAND));     /* (recording, what has been played already comes round) */
            rc.skip = 0;
            if (bk == BK_UMBRAL && a_tune()) {
                eng.lead_at = (uint8_t)st;
                eng.lead_bar = (uint8_t)(cbar % 8u);
                if (sung && t->f & CF_A) {
                    ev_note(at, E_LEAD, (float)lead_deg(hand_deg(t, t->deg, ch), ch), (float)t->vel * 0.01f, !(t->f & CF_HAND) || t->f & CF_SLIDE);
                    sq.off_lead = at + (float)t->len * 0.125f * len;
                }
                sung = 0;
            }
        }
        if (nv) {
            eng.lead_at = (uint8_t)st;
            eng.lead_bar = (uint8_t)(cbar % 8u);
            if (sung)
                nova_lead(at, st, bar, cbar % 8u, ch, len);
        } else if (be) {
            eng.lead_at = (uint8_t)st;
            eng.lead_bar = (uint8_t)(cbar % 8u);
            if (sung)
                berlin_lead(at, st, bar, cbar % 8u, ch, len);
            if (!gap)
                berlin_hit(at, st, cbar, len);
        } else if (du) {
            eng.lead_at = (uint8_t)st;
            eng.lead_bar = (uint8_t)(cbar % 8u);
            if (sung)
                dusk_lead(at, st, bar, cbar % 8u, ch, len);
            if (!gap && ctl.sound[L_MELODY] == SV_BREATH + 1)
                berlin_hit(at, st, cbar, len);
        } else if (sung && (c->f & CF_A) && c->off == b4) {
            int d = (cbar / 4u) & 1u ? c->alt : c->deg;
            /* (always "legato": it only glides if the note before is still down) */
            ev_note(at, E_LEAD, (float)lead_deg(c->f & CF_MINE ? d : fit(d, ch), ch), (float)c->vel * 0.01f, 1);
            sq.off_lead = at + (float)c->len * 0.125f * len;
        }
    }
    eng.step = (uint8_t)st;
    eng.bar = bar;
    eng.chord = (uint8_t)ch;
    sq.s++;
}

/* ---- a bank comes in: at a bar line or with a drop; stopped, at once. The block before it the tracks go down, and the voices start
 * again from nothing, so nothing jumps; what rings in the room rings on */
static int bank_go;                              /* 1: this block is the last of the old one; 2: an idea of the same */
static struct { eng_ctl_t c; song_t s; int what; } undo POOL;    /* how it was before the last reset */
COLD static void bank_panel(tones_t *p, int in)
{
    int l, k;
#define SWAP_(a, b) do { if (in) (b) = (a); else (a) = (b); } while (0)
    for (l = 0; l < NLAYERS; l++) {
        for (k = 0; k < P_VOL; k++)
            if (l != L_DRUMS || k != P_VAR)      /* (the density is the scene's) */
                SWAP_(p->p[l][k], ctl.p[l][k]);
        for (k = 0; k < NENV; k++)
            SWAP_(p->env[l][k], ctl.env[l][k]);
        SWAP_(p->sound[l], ctl.sound[l]);
        SWAP_(p->lfo[l].depth, ctl.lfo[l].depth); SWAP_(p->lfo[l].rate, ctl.lfo[l].rate);
        SWAP_(p->lfo[l].shape, ctl.lfo[l].shape); SWAP_(p->lfo[l].dest, ctl.lfo[l].dest);
    }
}
COLD void eng_verb_get(int b, uint8_t *v)
{
    for (int i = 0; i < NDRUMS; i++)
        v[i] = b == bk ? ctl.verb[i] : verb_of[b][i];
}
COLD void eng_verb_put(int b, const uint8_t *v)
{
    for (int i = 0; i < NDRUMS; i++)
        *(b == bk ? &ctl.verb[i] : (volatile uint8_t *)&verb_of[b][i]) = v[i] <= 100u ? v[i] : i ? VERB_MADE : 0;
}
static void bank_is(int b) { bk = b; nv = b == BK_NOVA; be = b == BK_BERLIN; du = b == BK_DUSK; sm = be || du; }
COLD static void bank_lands(int b)
{
    const int old = bk;
    int i;
    if (b == old)
        return;
    bank_panel(&panel_of[old], 0);
    eng_verb_get(old, verb_of[old]);
    song_of[old] = song_new ? song_next : song;
    song_new = 0;
    bank_is(b);
    song = song_of[b];
    bank_panel(&panel_of[b], 1);
    for (i = 0; i < NDRUMS; i++)
        ctl.verb[i] = verb_of[b][i];
    if (ctl.bpm == OWN[old].bpm) ctl.bpm = OWN[b].bpm;           /* (its own, unless the player has chosen) */
    if (ctl.swing == OWN[old].swing) ctl.swing = OWN[b].swing;
    if (ctl.scale == OWN[old].scale) ctl.scale = OWN[b].scale;
    if (ctl.key == OWN[old].key) ctl.key = OWN[b].key;
    sq.off_bass = sq.off_seq = sq.off_lead = sq.off_hit = -1.0f;
    sq.seq_s = 0;
    sq.chord = -1;
    if (old >= BK_BERLIN || b >= BK_BERLIN)      /* (the rumble's memory is BERLIN's strings', and neither has one) */
        for (i = 0; i < MT_RUM_FLOATS; i++)
            rum_mem[i] = 0.0f;
    nv_age = 0;
    nv_wide = 0;
    undo.what = 0;
    eng.bank = (uint8_t)b;
}
void eng_bank_now(int b) { ctl.bank = (uint8_t)b; bank_lands(b); }
COLD void eng_bank_get(int b, song_t *s, tones_t *p)
{
    if (b == bk) {
        *s = song_new ? song_next : song;
        bank_panel(p, 0);
        p->p[L_DRUMS][P_VAR] = ctl.p[L_DRUMS][P_VAR];
    } else {
        *s = song_of[b];
        *p = panel_of[b];
    }
}
COLD void eng_bank_put(int b, const song_t *s, const tones_t *p)
{
    tones_t q;
    if (s) *(b == bk ? &song : &song_of[b]) = *s;
    if (p && b != bk) panel_of[b] = *p;
    else if (p) {
        q = *p;
        bank_panel(&q, 1);
    }
}

/* ---- the ideas */
static const idea_t *volatile idea_in;           /* the one that waits for its bar */
const idea_t *eng_idea_waiting(void) { return idea_in; }
COLD int eng_idea_get(idea_t *d, int b)
{
    uint32_t i, was;
    if (b != bk)
        return 0;
    do {
        was = lands;
        plat_cpu2_sync();
        for (i = 0; i < sizeof *d; i++)
            ((uint8_t *)d)[i] = 0;
        bank_panel(&d->tones, 0);
        eng_verb_get(bk, d->verb);
        d->song = song;
        d->bank = (uint8_t)bk;
        d->bpm = ctl.bpm;
        d->swing = ctl.swing;
        d->scale = ctl.scale;
        d->key = ctl.key;
        plat_cpu2_sync();
    } while (lands != was);
    return d->bank == b;
}
COLD void eng_idea(const idea_t *d)
{
    if (idea_in && ctl.bank == idea_in->bank)    /* (nor the style that it brought) */
        ctl.bank = (uint8_t)bk;
    idea_in = 0;
    if (!d)
        return;
    bank_busy = 1;
    plat_cpu2_sync();
    if (d->bank == bk) {                         /* what that style had can be gone back to */
        if (!song_new)
            eng_keep();
    } else {
        hist_bank[nhist % 8u] = d->bank;
        hist[nhist++ % 8u] = song_of[d->bank];
        if (hist_n < 8u)
            hist_n++;
    }
    ctl.bank = d->bank;
    idea_in = d;
    plat_cpu2_sync();
    bank_busy = 0;
}
COLD static void idea_lands(const idea_t *d)
{
    const int b = d->bank;
    if (b != bk) {
        song_of[b] = d->song;
        panel_of[b] = d->tones;
        eng_verb_put(b, d->verb);
        bank_lands(b);
    } else {
        song = d->song;
        song_new = 0;
        bank_panel((tones_t *)&d->tones, 1);     /* (that way it only reads it) */
        eng_verb_put(b, d->verb);
        sq.seq_s = 0;
        sq.chord = -1;
        undo.what = 0;
    }
    if (loop_go) {
        loop_go = 0;
        ctl.chord = -1;
    }
    if (!eng_synced())
        ctl.bpm = d->bpm;
    ctl.swing = d->swing;
    ctl.scale = d->scale;
    ctl.key = d->key;
    if (!sq.brk)                                 /* from its first bar */
        sq.s = 0;
}

/* UMBRAL's lead, four bars of a cell a beat that answer themselves, as a tune of eight */
COLD static void tune_open(song_t *s)
{
    int i;
    for (i = 0; i < 8 * 16; i++)
        s->tune[i / 16][i % 16] = (cell_t){0};
    for (i = 0; i < 32; i++) {
        const cell_t *c = &s->lead[i % 16];
        cell_t *t = &s->tune[i / 4][i % 4 * 4 + (c->off & 3)];
        if (!(c->f & CF_ON))
            continue;
        *t = *c;
        t->off = 0;
        t->deg = t->alt = i / 16 ? c->alt : c->deg;
    }
    s->ped |= 2u;
}
/* a note's end: how long it was; and what lay under it, in the bars after, goes */
COLD static void rc_close(void)
{
    const int n = clamp_i((int)(rc.dur * (float)ctl.bpm * (8.0f / (44100.0f * 15.0f)) + 0.5f), 3, 255);
    int i, k;
    if (!rc.open)
        return;
    rc.open = 0;
    for (k = 0; k <= song_new; k++) {
        song_t *s = k ? &song_next : &song;
        cell_t *c = &s->tune[rc.at / 16u % 8u][rc.at % 16u];
        if (c->f & CF_HAND)
            c->len = (uint8_t)n;
        for (i = 1; 8 * i + 4 < n; i++)
            s->tune[(rc.at + (uint32_t)i) / 16u % 8u][(rc.at + (uint32_t)i) % 16u] = (cell_t){0};
    }
}
/* a note's start: the nearest sixteenth to where it was heard */
#define RC_LATE 512.0f                           /* what is heard was made two blocks ago */
COLD static void rc_open(int n, int v, int leg, int again)
{
    const float len = 44100.0f * 15.0f / (float)ctl.bpm, sw = (float)ctl.swing * 0.01f * len;
    const float next = sq.to_base + (sq.s & 1u ? sw : 0.0f) + RC_LATE, last = sq.to_base - len + (sq.s & 1u ? 0.0f : sw) + RC_LATE;
    const int early = !sq.s || next < -last;
    uint32_t at = sq.s - !early, bar;
    int d, i, k, ch, all;
    if (!rc.on || !sq.running || sq.brk)
        return;
    if (loop_go) {                               /* (the chords are about to go round from the first: only what is for them) */
        if (!early || sq.s % 16u)
            return;
        at = 0;
        rc.bar = ~0u;
    }
    if (again && at == rc.at)
        return;
    bar = at / 16u;
    ch = ctl.chord >= 0 && !loop_go ? ctl.chord : (song_new ? song_next : song).prog[(bk == BK_BERLIN ? bar : bar / 2u) & 3u];
    for (d = -14; d < 21 && lead_deg(d, eng.chord) < n; d++) {}
    d += bk == BK_NOVA ? 7 : 0;                  /* (its tune is written an octave down) */
    for (all = !ctl.autolead, i = 0; i < 8; i++)
        all &= !eng_hand(i);                     /* (it was silent: what is not played stays so) */
    for (k = 0; k <= song_new; k++) {
        song_t *s = k ? &song_next : &song;
        if (bk == BK_UMBRAL && !(s->ped & 2u))
            tune_open(s);
        for (i = 0; i < 8 * 16; i++)
            if (all || (rc.bar != bar && (uint32_t)i / 16u == bar % 8u))
                s->tune[i / 16][i % 16] = (cell_t){0};
        s->tune[bar % 8u][at % 16u] = (cell_t){(uint8_t)(CF_ON | CF_HAND | (leg ? CF_SLIDE : 0)), 8, (uint8_t)clamp_i(v * 100 / 127, 20, 100), (uint8_t)ch, (int8_t)d, (int8_t)d};
    }
    ctl.autolead = 1;
    rc.at = at;
    rc.bar = bar;
    rc.dur = 0.0f;
    rc.open = 1;
    rc.skip = (uint8_t)early;
}

COLD static void sequence(void)                       /* this block's events */
{
    int i;
    nev = 0;
    if (rc.open)
        rc.dur += (float)BLK;
    if (rc.on != rc_want) {
        rc_close();
        rc.on = rc_want;
        rc.bar = ~0u;
        if (!rc.on)
            hands_on = 0;                        /* (it goes on with what there is, at once) */
    }
    if (bank_go) {
        rc_close();
        bank_go = 0;
        i = bk;
        if (idea_in && idea_in->bank == ctl.bank)        /* (another style asked for since: that one, and no idea) */
            idea_lands(idea_in);
        else
            bank_lands(ctl.bank % NBANKS);
        idea_in = 0;
        lands++;
        scene_follows(i);
    }
    while (nq_r != nq_w) {                       /* the player first: at once */
        int n = nq[nq_r % NQ].note, v = nq[nq_r % NQ].vel;
        nq_r++;
        for (i = 0; i < nheld; i++)
            if (held[i] == n) {
                for (nheld--; i < nheld; i++)
                    held[i] = held[i + 1];
                break;
            }
        if (v > 0) {
            if (nheld == 8) {
                for (i = 0; i < 7; i++) held[i] = held[i + 1];
                nheld = 7;
            }
            ev(0, E_LEAD, (float)n, (float)v * (1.0f / 127.0f), 0.6f, nheld > 0);
            rc_close();
            rc_open(n, v, nheld > 0, 0);
            held[nheld++] = (int8_t)n;
            sq.off_lead = -1.0f;
        } else if (nheld) {
            ev(0, E_LEAD, (float)held[nheld - 1], 0.8f, 0.6f, 1);            /* back to the one still down */
            rc_close();
            rc_open(held[nheld - 1], 100, 1, 1);
        } else {
            ev(0, E_LEAD_OFF, 0, 0, 0, 0);
            rc_close();
        }
        hands_on = rc.on ? 17 : 32;
    }
    if (!sq.running && song_new) {
        song = song_next;
        song_new = 0;
        lands++;
        if (loop_go) {
            loop_go = 0;
            ctl.chord = -1;
        }
    }
    if (pv_part) {                               /* stopped: a note heard as it is edited */
        int part = pv_part, d = pv_deg;
        pv_part = 0;
        if (part == PT_DRUM) {
            if (!sq.running && !ctl.play)
                dr_ev(0, d, DR_FULL[d] * (d == DR_TOM ? 0.55f : 1.0f) * (float)song.dr.lv[d] * 0.01f, 0, d == DR_TOM ? 0.0f : fm_exp2f(3.2f * (ctl.env[L_DRUMS][EN_S] - 0.5f)), 0);
        } else if (part == PT_PROG) {
            if (!sq.running && !ctl.play) {      /* a chord, for most of a second */
                ev(0, E_CHORD, (float)d, (float)(ctl.scale % NSCALES), 0, 0);
                if (be)
                    ev_note(0, E_HIT, (float)d, 0.8f, 0);
                sq.off_pv = 36000.0f;
            }
        } else if (!sq.running && !ctl.play) {
            ev_note(0, part == PT_BASS ? E_BASS : part == PT_SEQ ? E_SEQ : E_LEAD, (float)(eng_note_of(part, d) - ctl.key), 0.85f, 0);
            *(part == PT_BASS ? &sq.off_bass : part == PT_SEQ ? &sq.off_seq : &sq.off_lead) = 11025.0f;
        }
    }
    if (sq.off_pv > 0.0f && !sq.running && (sq.off_pv -= BLK) <= 0.0f) {
        ev(0, E_HIT_OFF, 0, 0, 0, 0);
        ev(0, E_CHORD, -1.0f, 0, 0, 0);
    }
    if (mi.run == 2)                             /* a computer's Start: from here, playing or not */
        sq.running = 0;
    if (ctl.play != sq.running) {
        sq.running = ctl.play;
        sq.off_pv = 0.0f;
        if (sq.running) {
            sq.to_base = 0.0f;
            sq.s = sq.seq_s = mi.run == 2 ? mi.spp & 127u : 0;
            mi.run = mi.run != 0;
            nv_age = 0;
            sq.brk = 0;
            sq.p = 0.0f;
            sq.chord = -1;
        } else {
            ev(0, E_BASS_OFF, 0, 0, 0, 0);
            ev(0, E_SEQ_OFF, 0, 0, 0, 0);
            if (!nheld)
                ev(0, E_LEAD_OFF, 0, 0, 0, 0);
            ev(0, E_HIT_OFF, 0, 0, 0, 0);
            ev(0, E_CHORD, -1.0f, 0, 0, 0);
            sq.off_bass = sq.off_seq = sq.off_lead = sq.off_hit = sq.roll_at = -1.0f;
            sq.brk = eng.brk = 0;
            sq.late = sq.fill = sq.boom = sq.hit = 0;
            bfx_rest();
            ctl.brk_hit = 0;
            sq.p = eng.progress = 0.0f;
        }
    }
    if (fx_at(FX_ROLL) < 0) {
        sq.roll_p = 0.0f;
        if (!sq.fill)
            sq.roll_at = -1.0f;
    }
#define OFF(t, k) if ((t) >= 0.0f) { if ((t) < BLK) { ev(t, k, 0, 0, 0, 0); (t) = -1.0f; } else (t) -= BLK; }
    OFF(sq.off_bass, E_BASS_OFF)
    OFF(sq.off_seq, E_SEQ_OFF)
    OFF(sq.off_lead, E_LEAD_OFF)
    OFF(sq.off_hit, E_HIT_OFF)
    if (sq.roll_at >= 0.0f) {
        if (sq.roll_at < BLK) {
            ev(sq.roll_at, E_SNARE, sq.roll_n, sq.roll_v, 0, 0);
            sq.roll_at = -1.0f;
            sq.fill = 0;
        } else
            sq.roll_at -= BLK;
    }
    if (sq.running) {
        float len = 44100.0f * 15.0f / (float)ctl.bpm, sw = (float)ctl.swing * 0.01f * len, at;
        sq.to_base += mi_pull(len);
        while ((at = sq.to_base + ((sq.s & 1u) ? sw : 0.0f)) < (float)BLK) {
            float b = sq.off_bass, q = sq.off_seq, l = sq.off_lead, o = sq.roll_at, h = sq.off_hit;
            step(at);
            /* a note's end set in this block is counted from the block's start: the next blocks count it down */
            if (sq.off_bass != b) sq.off_bass = fm_maxf(0.0f, sq.off_bass - BLK);
            if (sq.off_seq != q) sq.off_seq = fm_maxf(0.0f, sq.off_seq - BLK);
            if (sq.off_lead != l) sq.off_lead = fm_maxf(0.0f, sq.off_lead - BLK);
            if (sq.off_hit != h) sq.off_hit = fm_maxf(0.0f, sq.off_hit - BLK);
            if (sq.roll_at != o) sq.roll_at = fm_maxf(0.0f, sq.roll_at - BLK);
            sq.to_base += len;
        }
        sq.to_base -= (float)BLK;
        gstep = 1.0f / len;
        gpos = (float)(sq.s & 255u) - (sq.to_base + (float)BLK) * gstep;
        if (gpos < 0.0f)
            gpos += 256.0f;
    } else {                                     /* stopped, the movements go on */
        float was = gpos;
        int ro = fx_at(FX_ROLL);
        gstep = (float)ctl.bpm * (1.0f / (44100.0f * 15.0f));
        gpos += gstep * (float)BLK;
        if (ro >= 0 && (int)gpos != (int)was)
            roll(((float)(int)gpos - was) / gstep, (uint32_t)(int)gpos & 15u, ro, 1.0f / gstep);
        if (gpos >= 256.0f)
            gpos -= 256.0f;
    }
    if ((ctl.bank % NBANKS != bk || idea_in) && !bank_busy && (!sq.running || (sq.s % 16u == 0 && sq.to_base < (float)BLK && (sq.brk < 2 || sq.s >= sq.drop_at))))
        bank_go = ctl.bank % NBANKS != bk ? 1 : 2;
}

/* ------------------------------------------------------- the synths' half --- */
#if UMBRAL_TIMES
volatile uint32_t eng_tm[NTM], eng_tm_max;
static uint32_t tm_sum[NTM], tm_c1, tm_c2, tm_n;
#define TM(k, t) do { uint32_t t_ = plat_ticks24(); tm_sum[k] += t_ - (t); (t) = t_; } while (0)
#define TM_START(t) uint32_t t = plat_ticks24()
#else
#define TM(k, t) do { } while (0)
#define TM_START(t) do { } while (0)
#endif
static float dk[BLK], b_bass[BLK], b_seq[BLK], b_leads[2][BLK], b_pads[2][2][BLK], b_halos[2][2][BLK];
static int b_new;                                /* NOVA, DUSK: the half its second shift fills while the desk plays the other; the others have only the first */
#define b_lead b_leads[0]
#define b_pad b_pads[0]
#define b_halo b_halos[0]
static float b_kick[BLK], b_rum[BLK], b_clap[BLK], b_hat[2][BLK], b_tom[BLK], b_sn[BLK];
static uint8_t sn_on[BLK / CHUNK];
static int key_now;
static float halo_cut, pad_cut;
static float nv_open = -1.2f, nv_wall = 1.6f, nv_wet = 0.15f, nv_lv = 0.3f, bus = 1.0f;         /* NOVA: how open the pads and the wall are, the wall's room, the pads' level; the bus */
static uint32_t bus_age;                         /* samples since a kick was heard */
static int nv_big = 1;                           /* its lead is the wall; 0: one of the other presets, a ladder and its halo */

/* shared out so the two cores finish together: the bass, the sequence and the space (what the reverb and the echo
 * play now) on the second, the lead, its halo and the pads on the first, beside the drums */
static void synths_a(uint32_t arg)
{
    int c, i;
    TM_START(t0);
    (void)arg;
    for (c = 0; c < BLK / CHUNK; c++) {
        for (i = 0; i < nev; i++) {
            const bev_t *e = &evs[i];
            if (e->at != c)
                continue;
            switch (e->kind) {
            case E_BASS: mt_bass_on(&bass, e->a + (float)key_now, e->b, e->leg); break;
            case E_BASS_OFF: mt_bass_off(&bass); break;
            case E_SEQ: mt_bass_on(&seq, e->a + (float)key_now, e->b, 0); break;
            case E_SEQ_OFF: mt_bass_off(&seq); break;
            default: break;
            }
        }
        bass.cut_oct = 2.0f * lfo_to(L_BASS, LD_CUT, c + 1);
        bass.bend = bend_of(lfo_to(L_BASS, LD_PITCH, c + 1));
        seq.cut_oct = 2.0f * lfo_to(L_MELODY, LD_CUT, c + 1);
        seq.bend = bend_of(lfo_to(L_MELODY, LD_PITCH, c + 1));
        mt_bass_render(&bass, b_bass + c * CHUNK, CHUNK);
        mt_bass_render(&seq, b_seq + c * CHUNK, CHUNK);
    }
    space_ahead();
#if UMBRAL_TIMES
    tm_c1 = plat_ticks24() - t0;
#endif
}
/* NOVA's layout: the wall costs more than any other voice, so the second core works twice a block: first the bass and the space, while
 * this one plays the drums and the pedal; then the pads and the wall, while this one is at the desk with the ones it made in the
 * last block (5.8 ms later than the rest: a wall is not a drum) */
static void nova_a(uint32_t arg)
{
    int c, i;
    TM_START(t0);
    (void)arg;
    for (c = 0; c < BLK / CHUNK; c++) {
        for (i = 0; i < nev; i++)
            if (evs[i].at == c && evs[i].kind == E_BASS)
                mt_bass_on(&bass, evs[i].a + (float)key_now, evs[i].b, evs[i].leg);
            else if (evs[i].at == c && evs[i].kind == E_BASS_OFF)
                mt_bass_off(&bass);
        bass.cut_oct = 2.0f * lfo_to(L_BASS, LD_CUT, c + 1);
        bass.bend = bend_of(lfo_to(L_BASS, LD_PITCH, c + 1));
        mt_bass_render(&bass, b_bass + c * CHUNK, CHUNK);
    }
    space_ahead();
#if UMBRAL_TIMES
    tm_c1 = plat_ticks24() - t0;
#endif
}
static void nova_pedal(void)
{
    int c, i;
    for (c = 0; c < BLK / CHUNK; c++) {
        for (i = 0; i < nev; i++)
            if (evs[i].at == c && evs[i].kind == E_SEQ)
                mt_bass_on(&seq, evs[i].a + (float)key_now, evs[i].b, 0);
            else if (evs[i].at == c && evs[i].kind == E_SEQ_OFF)
                mt_bass_off(&seq);
        seq.cut_oct = 2.0f * lfo_to(L_MELODY, LD_CUT, c + 1);
        seq.bend = bend_of(lfo_to(L_MELODY, LD_PITCH, c + 1));
        mt_bass_render(&seq, b_seq + c * CHUNK, CHUNK);
    }
}
/* BERLIN's: every voice is small. The second core has the bass, the metal, the chord and what lies under it, and the space; the first, the
 * tune, beside the drums. In place of the other layouts' halves: b_leads the metal's two sides, b_halos[0] the tune's; b_halos[1][0] and
 * b_pads[1][0] what the tune and the chord send to the echo */
static float be_far = 1.0f;                      /* the chord and the tune come forward when the kick and the bass are gone */
static float be_open = 420.0f, be_hand;          /* the chord's door, Hz, and how far the hand has it, octaves */
static int be_long(void) { return ctl.sound[L_PADS] % NS_PADS >= BP_HAZE; }      /* pads that are held, not struck */
static void berlin_a(uint32_t arg)
{
    const int ladder = ctl.sound[L_BASS] % NS_BASS >= BB_OWN, own = ctl.sound[L_PADS] % NS_PADS < BP_OWN, under = ctl.sound[L_PADS] % NS_PADS == BP_SAWS;
    int c, i, j, chord[5];
    TM_START(t0);
    (void)arg;
    for (c = 0; c < BLK / CHUNK; c++) {
        i = c * CHUNK;
        for (j = 0; j < nev; j++) {
            const bev_t *e = &evs[j];
            int q;
            if (e->at != c)
                continue;
            switch (e->kind) {
            case E_BASS:
                if (ladder) { bb.on = 0; mt_bass_on(&bass, e->a + (float)key_now, e->b, e->leg); }
                else { mt_bass_off(&bass); bb_on(e->a + (float)key_now, e->b, e->leg); }
                break;
            case E_BASS_OFF: bb.on = 0; mt_bass_off(&bass); break;
            case E_SEQ: bz_on(e->a + (float)key_now, e->b, e->b > 0.85f, 0.9f * fm_sin_turns(0.207f * (float)((int)e->a % 12) + 0.31f * e->b)); break;
            case E_HIT:
            case E_CHORD:
                if (e->a < 0.0f) {
                    bp_off();
                    mt_pad_chord(&pad, 0, 0);
                    break;
                }
                for (q = 0; q < 4; q++)
                    chord[q] = berlin_chord((int)e->a, q) + key_now;
                if (own && (e->kind == E_HIT) != be_long())
                    bp_on(chord, e->kind == E_HIT ? e->b : 1.0f, e->kind == E_HIT ? e->c : 0.25f);
                if (e->kind == E_CHORD) {
                    chord[4] = chord[0] - 12;
                    mt_pad_chord(&pad, chord, own && !under ? 0 : under ? 4 : 5);
                }
                break;
            case E_HIT_OFF:
                if (!be_long())
                    bp_off();
                break;
            default: break;
            }
        }
        if (own && bp.on && bp.next != bp.kind && be_long() && sq.chord >= 0) {      /* another held one is chosen: it takes the chord over */
            for (j = 0; j < 4; j++)
                chord[j] = berlin_chord(sq.chord, j) + key_now;
            bp_on(chord, 1.0f, 0.25f);
        }
        bass.cut_oct = 2.0f * lfo_to(L_BASS, LD_CUT, c + 1);
        bass.bend = bend_of(lfo_to(L_BASS, LD_PITCH, c + 1));
        bb_run(b_bass + i, CHUNK, bass.bend, bass.cut_oct);
        if (bass.aenv.stage || bass.aenv.v > 0.0f) {
            float x[CHUNK];
            mt_bass_render(&bass, x, CHUNK);
            for (j = 0; j < CHUNK; j++)
                b_bass[i + j] += 2.5f * x[j];
        }
        bz_run(b_leads[0] + i, b_leads[1] + i, CHUNK, fm_exp2f(2.0f * bi(ctl.env[L_MELODY][EN_D])), 0.24f + 0.5f * ctl.p[L_MELODY][P_CHAR]);
        bp_run(b_pads[0][0] + i, b_pads[0][1] + i, b_pads[1][0] + i, CHUNK, bend_of(lfo_to(L_PADS, LD_PITCH, c + 1)), be_open * fm_exp2f(2.0f * lfo_to(L_PADS, LD_CUT, c + 1)));
        pad.cut_oct = pad_cut + 2.0f * lfo_to(L_PADS, LD_CUT, c + 1);
        pad.bend = bend_of(lfo_to(L_PADS, LD_PITCH, c + 1));
        {
            static float x[2][CHUNK];
            const float g = under ? 0.16f : ctl.sound[L_PADS] % NS_PADS == BP_OWN ? 1.2f : 1.0f;
            mt_pad_render(&pad, x[0], x[1], CHUNK);
            for (j = 0; j < CHUNK; j++) {
                b_pads[0][0][i + j] += g * x[0][j];
                b_pads[0][1][i + j] += g * x[1][j];
            }
        }
    }
    space_ahead();
#if UMBRAL_TIMES
    tm_c1 = plat_ticks24() - t0;
#endif
}
static void berlin_b(void)
{
    int c, i, j;
    TM_START(t);
    for (c = 0; c < BLK / CHUNK; c++) {
        for (j = 0; j < nev; j++)
            if (evs[j].at == c && evs[j].kind == E_LEAD)
                bl_on(evs[j].a + (float)key_now, evs[j].b, evs[j].c);
            else if (evs[j].at == c && evs[j].kind == E_LEAD_OFF)
                bl_off();
        i = c * CHUNK;
        for (j = 0; j < CHUNK; j++)
            b_halos[0][0][i + j] = b_halos[0][1][i + j] = b_halos[1][0][i + j] = 0.0f;
        bl_run(b_halos[0][0] + i, b_halos[0][1] + i, b_halos[1][0] + i, CHUNK, bend_of(lfo_to(L_MELODY, LD_PITCH, c + 1)), 2.0f * lfo_to(L_MELODY, LD_CUT, c + 1));
    }
    TM(TM_LEAD, t);
}
/* DUSK's: the second core has the bass, the chord and the space; the first, the synth, beside the drums. The same buffers: b_leads the
 * arpeggio's two sides, b_halos[0] the line's */
static float du_beat(int c) { const float x = 0.25f * (gpos + gstep * (float)(c * CHUNK)); return x - (float)(int)x; }     /* where in the beat, 0..1 */
static float smooth(float a, float b, float x) { x = fm_clampf((x - a) / (b - a), 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
static int held_ch = -1;                         /* the chord DUSK's pads hold */
/* the second core beside the drums: the bass and the space */
static void dusk_a(uint32_t arg)
{
    const int own = ctl.sound[L_BASS] % NS_BASS < DB_OWN;
    int c, i, j;
    TM_START(t0);
    (void)arg;
    for (c = 0; c < BLK / CHUNK; c++) {
        float x[CHUNK];
        i = c * CHUNK;
        for (j = 0; j < nev; j++) {
            const bev_t *e = &evs[j];
            if (e->at != c)
                continue;
            if (e->kind == E_BASS) {
                if (own) { bb.on = 0; mt_bass_on(&bass, e->a + (float)key_now, e->b, e->leg); }
                else { mt_bass_off(&bass); bb_on(e->a + (float)key_now, e->b, e->leg); }
            } else if (e->kind == E_BASS_OFF) {
                bb.on = 0;
                mt_bass_off(&bass);
            }
        }
        bass.cut_oct = 2.0f * lfo_to(L_BASS, LD_CUT, c + 1);
        bass.bend = bend_of(lfo_to(L_BASS, LD_PITCH, c + 1));
        bb_run(b_bass + i, CHUNK, bass.bend, bass.cut_oct);
        if (bass.aenv.stage || bass.aenv.v > 0.0f) {
            mt_bass_render(&bass, x, CHUNK);
            if (bass.snd == &D_BASS[DB_WARM]) {  /* (its wave: the second partial the strongest) */
                static mt_lp1_t z, z2;
                if (z.a == 0.0f) {
                    mt_lp1_hz(&z, 88.0f, MT_SR);
                    mt_lp1_hz(&z2, 88.0f, MT_SR);
                }
                for (j = 0; j < CHUNK; j++)
                    x[j] = 2.0f * mt_hp1(&z2, mt_hp1(&z, x[j]));
            }
            for (j = 0; j < CHUNK; j++)
                b_bass[i + j] += x[j];
        }
    }
    space_ahead();
#if UMBRAL_TIMES
    tm_c1 = plat_ticks24() - t0;
#endif
}
/* and beside the desk: the pads, for the next block (as NOVA's) */
static void dusk_c(uint32_t arg)
{
    static int snd = -1, rest;
    const int pads = ctl.sound[L_PADS] % NS_PADS;
    float *l = b_pads[b_new][0], *r = b_pads[b_new][1];
    int c, i, j, again, chord[5];
    TM_START(t0);
    (void)arg;
    for (c = 0; c < BLK / CHUNK; c++) {
        float x[2][CHUNK], b = bend_of(lfo_to(L_PADS, LD_PITCH, c + 1)), o = 2.0f * lfo_to(L_PADS, LD_CUT, c + 1);
        const float at = du_beat(c);
        i = c * CHUNK;
        again = snd != pads;
        snd = pads;
        for (j = 0; j < nev; j++)
            if (evs[j].at == c && evs[j].kind == E_CHORD) {
                held_ch = (int)evs[j].a;
                again = 1;
            }
        if (held_ch < 0) {
            if (again) {
                bp_off();
                mt_pad_chord(&pad, 0, 0);
            }
        } else if (again || (bp.kind != bp.next && bp.a <= 2e-3f)) {
            for (j = 0; j < 4; j++)
                chord[j] = dusk_chord(D_CH, held_ch, j) + key_now;
            chord[4] = chord[0] - 12;
            mt_pad_chord(&pad, chord, pads >= BP_OWN ? 5 : 0);
            if (pads >= BP_OWN)
                bp_off();
            else if (bp.kind == bp.next || bp.a <= 2e-3f)
                bp_on(chord, 1.0f, 0.0f);
        }
        if (bp.kind != bp.next)                  /* (another one: the old one goes in five milliseconds) */
            bp.n_hit = 1;
        if (bp.kind == BP_LOW)
            o += 2.0f * smooth(0.30f, 0.56f, at) * (1.0f - smooth(0.75f, 1.0f, at)) - 0.5f;
        else if (bp.kind == BP_SWELL)            /* each swell sags a little */
            b += 0.14f * (1.0f - at) - 0.26f * at * at;
        bp_run(l + i, r + i, x[0], CHUNK, b, be_open * fm_exp2f(o));
        for (j = 0; j < MT_PAD_NOTES; j++)
            if (pad.n[j].on > 0.0f || pad.n[j].amp >= 1e-4f)
                rest = 0;
        if (rest > 200)                          /* (its chorus costs the same with nothing in it: a seventh of a second after the last note, no more of it) */
            continue;
        rest++;
        pad.cut_oct = pad_cut + 2.0f * lfo_to(L_PADS, LD_CUT, c + 1);
        pad.bend = b;
        mt_pad_render(&pad, x[0], x[1], CHUNK);
        for (j = 0; j < CHUNK; j++) {
            l[i + j] += x[0][j];
            r[i + j] += x[1][j];
        }
    }
#if UMBRAL_TIMES
    tm_c2 = plat_ticks24() - t0;
#endif
}
static void dusk_b(void)
{
    static mt_svf_t du_hp[4];
    static mt_svfc_t hc[2];
    static uint32_t side;
    const int s = ctl.sound[L_MELODY] % NS_SYNTH, arp = D_SYN[s].arp, line = D_SYN[s].lead;
    int c, i, j, q;
    TM_START(t);
    if (hc[0].a1 == 0.0f) {
        hc[0] = mt_svf_c(175.0f, 1.4f);
        hc[1] = mt_svf_c(800.0f, 1.4f);
    }
    for (i = 0; i < BLK; i++)
        b_leads[0][i] = b_leads[1][i] = b_halos[0][0][i] = b_halos[0][1][i] = 0.0f;
    for (c = 0; c < BLK / CHUNK; c++) {
        const float bend = bend_of(lfo_to(L_MELODY, LD_PITCH, c + 1)), cut = 2.0f * lfo_to(L_MELODY, LD_CUT, c + 1);
        float *o[4];
        i = c * CHUNK;
        o[0] = b_leads[0] + i; o[1] = b_leads[1] + i; o[2] = b_halos[0][0] + i; o[3] = b_halos[0][1] + i;
        for (j = 0; j < nev; j++) {
            const bev_t *e = &evs[j];
            const float note = e->a + (float)key_now;
            if (e->at != c)
                continue;
            switch (e->kind) {
            case E_SEQ:
                if (arp == 1 + SV_WATER)
                    sv_on(1 + (int)(sv_at++ & 3u), SV_WATER, note, e->b);
                else
                    dp_on(note, arp ? 0.4f * e->b : e->b, side++ & 1u ? 0.3f : -0.3f, 0);
                break;
            case E_SEQ_OFF:
                if (arp == 1 + SV_WATER)
                    sv_off(1, SV_N);
                break;
            case E_LEAD:
                if (!line)
                    dp_on(note, e->b, 0.0f, 1);
                else if (line <= 4)
                    sv_on(0, line - 1, line - 1 == SV_SLIDE ? note - 12.0f : note, e->b);
                else {
                    static const uint8_t K[4] = {BL_FLUTE, BL_PIANO, BL_VIBES, BL_MARIMBA};
                    bl.kind = K[s - 5];
                    bl_on(note, e->b, 0.0f);
                }
                break;
            case E_LEAD_OFF: sv[0].on = 0; bl_off(); break;
            case E_HIT:
                for (q = 0; q < 4 && arp == 1 + SV_BREATH; q++)
                    sv_on(1 + q, SV_BREATH, (float)(dusk_chord(D_HIT, (int)e->a, q) + key_now), e->b);
                break;
            case E_HIT_OFF: sv_off(1, SV_N); break;
            default: break;
            }
        }
        dp_run(o, CHUNK, bend, cut);
        for (q = 0; q < SV_N; q++)
            if (sv[q].on || sv[q].e >= 1e-4f) {
                sv_air();
                break;
            }
        for (q = 0; q < SV_N; q++)
            sv_run(&sv[q], o[q ? 0 : 2], o[q ? 1 : 3], CHUNK, bend, cut);
        for (q = 0; q < 4; q++)                  /* nothing of it down where the chord and the bass are; HAZE's line, only what is over it */
            if (o[q][0] != 0.0f || o[q][CHUNK - 1] != 0.0f || du_hp[q].ic1 != 0.0f || du_hp[q].ic2 != 0.0f)      /* (silent, there is nothing to do) */
                mt_svf_run_hp(&du_hp[q], &hc[q > 1 && line == 1 + SV_HAZE], o[q], CHUNK);
        if (bv[0].e + bv[1].e > 0.0f)
            bl_run(o[2], o[3], b_halos[1][0] + i, CHUNK, bend, cut);
    }
    TM(TM_LEAD, t);
}
COLD static void lead_quiet(void)
{
    mt_bass_off(&lead);
    lead.aenv.v = 0.0f;
    lead.aenv.stage = 0;
    ss.on = 0;
    ss.amp = 0.0f;
    mt_pad_chord(&halo, 0, 0);
}
static void nova_b(uint32_t arg)
{
    const int turn = nv_big != (ctl.sound[L_MELODY] % NS_SYNTH == 0);        /* another preset: this block is the old voice's last */
    float *l = b_leads[b_new], (*w)[BLK] = b_halos[b_new];
    int c, i, j, note, chord[5];
    TM_START(t0);
    (void)arg;
    for (c = 0; c < BLK / CHUNK; c++) {
        for (i = 0; i < nev; i++) {
            const bev_t *e = &evs[i];
            if (e->at != c)
                continue;
            switch (e->kind) {
            case E_LEAD:
                note = (int)e->a + key_now;
                if (nv_big)
                    ss_on((float)note, e->b, e->leg == 1 ? 4 : e->leg, fifth_in((int)e->a));
                else {
                    mt_bass_on(&lead, (float)note, e->b, e->leg == 1 || e->leg == 4);
                    mt_pad_chord(&halo, &note, 1);
                }
                break;
            case E_LEAD_OFF: ss.on = 0; mt_bass_off(&lead); mt_pad_chord(&halo, 0, 0); break;
            case E_CHORD:
                if (e->a < 0.0f) {
                    mt_pad_chord(&pad, 0, 0);
                    break;
                }
                for (j = 0; j < 5; j++)
                    chord[j] = nova_chord((int)e->a, j) + key_now;
                mt_pad_chord(&pad, chord, 5);
                break;
            default: break;
            }
        }
        i = c * CHUNK;
        ss.cut_oct = lead.cut_oct = 2.0f * lfo_to(L_MELODY, LD_CUT, c + 1);
        ss.bend = lead.bend = halo.bend = bend_of(lfo_to(L_MELODY, LD_PITCH, c + 1));
        halo.cut_oct = halo_cut + 0.6f * lead.cut_oct;
        pad.cut_oct = pad_cut + 2.0f * lfo_to(L_PADS, LD_CUT, c + 1);
        pad.bend = bend_of(lfo_to(L_PADS, LD_PITCH, c + 1));
        mt_pad_render(&pad, b_pads[b_new][0] + i, b_pads[b_new][1] + i, CHUNK);
        if (nv_big) {
            ss_render(w[0] + i, w[1] + i, CHUNK);
            for (j = 0; j < CHUNK; j++)
                l[i + j] = 0.0f;
        } else {
            mt_bass_render(&lead, l + i, CHUNK);
            mt_pad_render(&halo, w[0] + i, w[1] + i, CHUNK);
        }
    }
    /* the wall is brought here to what the desk gives the other ones' halo, so a change of preset needs nothing of it */
    if (nv_big)
        for (i = 0; i < BLK; i++) {
            w[0][i] *= 1.4727f;
            w[1][i] *= 1.4727f;
        }
    if (turn) {
        for (i = 0; i < BLK; i++) {
            const float g = 1.0f - (float)(i + 1) * (1.0f / BLK);
            l[i] *= g;
            w[0][i] *= g;
            w[1][i] *= g;
        }
        lead_quiet();
        for (i = 0; i < MT_PAD_NOTES; i++)
            halo.n[i].amp = 0.0f;
        nv_big = !nv_big;
    }
#if UMBRAL_TIMES
    tm_c2 = plat_ticks24() - t0;
#endif
}
static void synths_b(void)
{
    int c, i, j, note, chord[5];
    TM_START(t);
    for (c = 0; c < BLK / CHUNK; c++) {
        for (i = 0; i < nev; i++) {
            const bev_t *e = &evs[i];
            if (e->at != c)
                continue;
            switch (e->kind) {
            case E_LEAD:
                note = (int)e->a + key_now;
                mt_bass_on(&lead, (float)note, e->b, e->leg);
                mt_pad_chord(&halo, &note, 1);
                break;
            case E_LEAD_OFF: mt_bass_off(&lead); mt_pad_chord(&halo, 0, 0); break;
            case E_CHORD:
                if (e->a < 0.0f) {
                    mt_pad_chord(&pad, 0, 0);
                    break;
                }
                for (j = 0; j < 5; j++)
                    chord[j] = CH_PAD[(int)e->b][(int)e->a][j] + key_now;
                mt_pad_chord(&pad, chord, 5);
                break;
            default: break;
            }
        }
        i = c * CHUNK;
        lead.cut_oct = 2.0f * lfo_to(L_MELODY, LD_CUT, c + 1);
        lead.bend = halo.bend = bend_of(lfo_to(L_MELODY, LD_PITCH, c + 1));
        halo.cut_oct = halo_cut + 0.6f * lead.cut_oct;
        pad.cut_oct = pad_cut + 2.0f * lfo_to(L_PADS, LD_CUT, c + 1);
        pad.bend = bend_of(lfo_to(L_PADS, LD_PITCH, c + 1));
        mt_bass_render(&lead, b_lead + i, CHUNK);
        TM(TM_LEAD, t);
        mt_pad_render(&pad, b_pad[0] + i, b_pad[1] + i, CHUNK);
        mt_pad_render(&halo, b_halo[0] + i, b_halo[1] + i, CHUNK);
        TM(TM_PADS, t);
    }
}

/* ---------------------------------------------------------- the desk --- */
/* layer levels, dB, as approved in the arrangement */
#define DB(x) fm_db2lin(x)
#define SHK_G 0.27f
#define BE_WET 0.16f                             /* BERLIN's tune, into the room; into the echo; its chord, into the echo */
#define BE_ECHO 0.40f
#define BE_DUB 0.45f
#define G_SN 0.9f
#define G_NZ 0.7f
#define G_BOOM 1.05f
#define N_BOOM 1.25f
#define DU_WIDE 0.25f                             /* DUSK's synth, how much of it is spread */
#define NOKICK 0.42f                             /* NOVA's bus with no kick, where the arrangement has none */
#define HANDKICK 0.92f                           /* and where the player took it out: the rest stays as loud as it was */
static float G_KICK, G_CLAP, G_HAT, G_TOM, G_RUM, G_BASS, G_SEQ, G_LEAD, G_PAD, G_RISE, G_DLY, G_WID;
typedef struct { float lay[NLAYERS], sub[NSUBS], space, dly, rev, band, gate, width, rise, fg, floor, hold, hold_g, dry, xd[NLAYERS], xr[NLAYERS]; } desk_t;
static desk_t now, was;                          /* this block's targets, and where each glides from */

static const mt_kit_t *kit_now(void) { int n = ctl.sound[L_DRUMS] % NS_DRUMS; return nv && !n ? &NV_KIT : &MT_KITS[n]; }
static const be_kit_t *be_kit(void) { int n = ctl.sound[L_DRUMS] % NS_DRUMS; return du && !n ? &DU_KIT : &BE_KITS[n]; }
static const mt_pad_sound_t *pads_now(void) { int n = ctl.sound[L_PADS] % NS_PADS; if (sm) n = n < BP_OWN ? 2 : n == BP_OWN ? 3 : 0; return nv && !n ? &NV_PAD : &MT_PADS[n]; }

/* the first core's half, while the second plays the synths */
static int be_oh;                                /* runs until BERLIN's open hat is shut */
static void drums(void)
{
    int c, i, k, c2;
    for (c = 0; c < BLK / CHUNK; c++) {
        for (k = 0; k < nev; k++) {
            const bev_t *e = &evs[k];
            if (e->at != c)
                continue;
            switch (e->kind) {
            case E_KICK:
                if (!eng.mute[L_DRUMS] && !eng.smute[SB_KICK])
                    bus_age = 0;
                mt_kick_hit(&kick, e->a * (sm ? be_kit()->kick_g : kit_now()->kick));
                break;
            case E_CLAP:
                if (e->c > 2.0f) {               /* DUSK's iron, its wood */
                    bz_on(62.0f + (float)key_now, e->a, 1, 0.0f);
                    break;
                }
                if (e->c > 0.0f) {
                    bcl_hit(BC_WOOD, 3.4f * e->a, 1.0f, 0.04f + 1.2f * lfo_to(L_DRUMS, LD_PITCH, 0));
                    break;
                }
                if (sm) {
                    bcl_hit(be_kit()->clap, e->a * be_kit()->level, clap.tail_s * (1.0f / 0.11f), 1.2f * lfo_to(L_DRUMS, LD_PITCH, 0));
                    break;
                }
                mt_clap_hit(&clap, e->a * kit_now()->clap); break;
            case E_HAT:
                if (be && be_kit()->shut == MT_HAT_SOFT)
                    shk_hit(e->a, e->c > 0.5f, e->b);
                else if (sm)
                    mt_hat_hit(&hat, e->a * be_kit()->hats, 0.026f * e->b, e->c > 0.5f ? 0.15f : -0.12f);
                else
                    mt_hat_hit(&hat, e->a, e->b, e->c);
                break;
            case E_RIDE:
                mt_hat_hit(&ride, sm ? e->a * be_kit()->hats : e->a, e->b, e->c);
                be_oh = be && e->c == 0.0f ? 1 + (int)(e->b * (0.23f * MT_SR / CHUNK)) : 0;
                break;
            case E_TOM:
                if (du)                          /* (loud and low: from the start of its wave) */
                    tom.o.ph = 0.0f;
                mt_tom_hit(&tom, e->a + (float)key_now, e->b);
                break;
            case E_BOOM:
                bm.on = 1;
                bm.ph = bm.up = 0.0f;
                bm.hz = e->a;
                bm.fall = bm.down = 1.0f;
                break;
            case E_CRASH: mt_dec_hit(&cr_e, e->a, e->b, MT_SR); break;
            case E_SNARE: sn_hit(e->a, e->b); break;
            default: break;
            }
        }
        for (i = c * CHUNK; i < (c + 1) * CHUNK; i++) {
            b_clap[i] = sm ? 0.0f : mt_clap_tick(&clap);
            b_tom[i] = tom.ae.v >= 1e-4f ? mt_tom_tick(&tom) : 0.0f;
            b_hat[0][i] = b_hat[1][i] = 0.0f;
        }
        i = c * CHUNK;
        mt_kick_run(&kick, b_kick + i, CHUNK);
        if (!sm)
            mt_rumble_run(&rum, b_kick + i, 0.6f, b_rum + i, CHUNK);
        mt_hat_run(&hat, b_hat[0] + i, b_hat[1] + i, 1.0f, CHUNK);
        mt_hat_run(&ride, b_hat[0] + i, b_hat[1] + i, 0.8f, CHUNK);
        if (du && bz.e >= 1e-4f) {               /* (the iron, far away: into the toms) */
            float x[2][CHUNK];
            bz_run(x[0], x[1], CHUNK, 3.0f, 0.35f);
            for (k = 0; k < CHUNK; k++)
                b_tom[i + k] += x[0][k];
        }
        if (sm) {                                /* (no rumble; the hats rounder, and nothing of them down where the chord is) */
            static mt_svf_t top[2], low[2];
            static mt_lp1_t round[2];
            const mt_svfc_t ct = mt_svf_c(be_kit()->lid, 1.2f), cb = mt_svf_c(1500.0f, 1.3f);
            const float ra = 1.0f - fm_expf(-FM_TWO_PI * 1.1f * be_kit()->lid * MT_INV_SR);
            for (k = 0; k < CHUNK; k++)
                b_rum[i + k] = 0.0f;
            bcl_run(b_clap + i, CHUNK);
            shk_run(b_hat[0] + i, b_hat[1] + i, SHK_G * be_kit()->hats, CHUNK);
            for (k = 0; k < 2; k++) {
                mt_svf_run_lp(&top[k], &ct, b_hat[k] + i, CHUNK);
                mt_svf_run_hp(&low[k], &cb, b_hat[k] + i, CHUNK);
                round[k].a = ra;
                for (c2 = 0; c2 < CHUNK; c2++)
                    b_hat[k][i + c2] = mt_lp1(&round[k], b_hat[k][i + c2]);
            }
            if (be_oh > 0 && --be_oh == 0)       /* the foot comes down */
                ride.v[ride.cur].k *= dcy(0.016f);
        }
        sn_on[c] = (uint8_t)sn_render(b_sn + c * CHUNK, CHUNK);
    }
}

#define DUCK(d, depth) (1.0f - (depth) * (d))
static mt_svfc_t crash_c, floor1, floor2, lid;
static mt_svf_t lid_l, lid_r;                    /* the break's filter, closing: how far */
static float lid_p;

static fxs_t dtape;                              /* the drop's own tape, over the whole mix */
static struct { int n; fxs_t *s[NSLOTS + 1]; } ins[NLAYERS + 1];     /* what is in each layer's way now, and in everything's */
static float nv_rel = 1.0f;                      /* how fast the wall is let go */
static int ech_of;
static float rev_a = 0.5f, rev_b = 0.5f, ech_b = 0.5f, env_was[NLAYERS][NENV];

COLD static void envelopes(void)                      /* only when a knob has moved */
{
    static int pad_was;
    int l, k, same = 1, sound = ctl.sound[L_PADS] % NS_PADS + 100 * bk;
    float x[NENV];
    for (l = L_BASS; l < NLAYERS; l++) {
        for (k = 0, same = 1; k < NENV; k++) {
            same &= env_was[l][k] == ctl.env[l][k];
            env_was[l][k] = ctl.env[l][k];
            x[k] = bi(env_was[l][k]);
        }
        if (l == L_PADS && sound != pad_was) {
            pad_was = sound;
            same = 0;
        }
        if (same)
            continue;
        x[EN_S] = l == L_PADS ? env_was[l][EN_S] : x[EN_S];
        x[EN_A] = fm_exp2f((x[EN_A] > 0.0f ? l == L_PADS ? 2.5f : 7.0f : 3.0f) * x[EN_A]);
        x[EN_D] = fm_exp2f(3.0f * x[EN_D]);
        x[EN_R] = fm_exp2f((l == L_PADS ? 2.0f : 3.5f) * x[EN_R]);
        if (l == L_PADS) {
            const mt_pad_sound_t *ps = pads_now();
            pad.att = mt_coef(ps->att * x[EN_A], MT_SR);
            pad.rel = mt_coef(ps->rel * x[EN_R], MT_SR);
            pad.dec = mt_coef(ps->dec * x[EN_D], MT_SR);
            pad.sus = ctl.env[l][EN_S] * ps->sus;        /* (all the way up: it stays) */
            bp.e_a = x[EN_A]; bp.e_d = x[EN_D]; bp.e_s = x[EN_S]; bp.e_r = x[EN_R];
        } else {
            mt_bass_t *b = l == L_BASS ? &bass : &seq;
            for (k = 0; k < (l == L_BASS ? 1 : 2); k++, b = &lead) {
                b->e_a = x[EN_A]; b->e_d = x[EN_D]; b->e_s = x[EN_S]; b->e_r = x[EN_R];
            }
            if (l == L_BASS) {
                bb.e_a = x[EN_A]; bb.e_d = x[EN_D]; bb.e_s = x[EN_S]; bb.e_r = x[EN_R];
            }
            if (l == L_MELODY) {
                bl.e_a = x[EN_A]; bl.e_d = x[EN_D]; bl.e_s = x[EN_S]; bl.e_r = x[EN_R];
                svs.e_a = x[EN_A]; svs.e_d = x[EN_D]; svs.e_s = x[EN_S]; svs.e_r = x[EN_R];
                dps.len = x[EN_S] == 0.0f ? 0.10f : 0.10f * fm_exp2f(2.5f * x[EN_S]);
                dps.up = mt_coef(0.004f * fm_minf(8.0f, x[EN_A]), MT_SR);
                dps.e = fm_expf(-(float)CHUNK / (0.052f * x[EN_D] * MT_SR));
                dps.t = fm_expf(-(float)CHUNK / (0.26f * x[EN_R] * MT_SR));
                halo.att = mt_coef(0.09f * x[EN_A], MT_SR);
                halo.rel = mt_coef(0.22f * x[EN_R], MT_SR);
                ss.k_att = fm_minf(1.0f, 0.28f / x[EN_A]);
                ss.k_fd = 0.30f * x[EN_D];
                ss.k_dec = 0.5f * x[EN_D];
                ss.k_sus = fm_minf(1.0f, 2.0f * ctl.env[l][EN_S]);
                ss.k_ring = 0.0034f / x[EN_R];
                nv_rel = 1.0f / x[EN_R];
            }
        }
    }
}

/* NOVA's break ends on the chord that leads home, and it must not ring over home: in the breath before the drop, that nobody hears,
 * the room empties; with a drop that has none, in its first beat */
static const float ROOM[NBANKS][3] = {{4.6f, 4600.0f, 0.038f}, {5.2f, 7000.0f, 0.030f}, {3.4f, 5000.0f, 0.026f}, {3.6f, 3400.0f, 0.030f}};     /* seconds, how bright, how far */
static int draining(void) { return nv && ((sq.brk == 3 && (sq.drop == DT_CLASSIC || sq.drop == DT_ROLL || sq.drop == DT_LATE)) || nv_land > 0); }
COLD static void effects(void)                        /* the slots -> the desk */
{
    static int was_wash, was_drain;
    const int drain = draining();
    int i, l, e = fx_at(FX_ECHO), v = fx_at(FX_VERB), z = fx_at(FX_FREEZE), wash;
    float a, b, t, x;
    fxs_block();
    for (l = 0; l <= NLAYERS; l++)
        ins[l].n = 0;
    for (i = 0; i < NSLOTS; i++)
        if ((fxs[i].m0 > 0.0f || fxs[i].m1 > 0.0f) && fx_insert(fxs[i].type)) {
            l = fxs[i].where;
            ins[l].s[ins[l].n++] = &fxs[i];
        }
    dtape.m0 = dtape.m1;
    if (sq.brk == 3 && sq.drop == DT_TAPE) {
        if (!dtape.on) {
            fxs_t t0 = {.type = FX_TAPE, .where = NLAYERS, .on = 1, .g = 1.0f, .sp = 1.0f, .a = 0.35f};
            t0.amt = (0.9f * 60.0f / (float)ctl.bpm - 0.15f) * (1.0f / 0.75f);       /* at rest just before the beat is over */
            dtape = t0;
        }
        for (i = 0; i < NSLOTS; i++)             /* (there is one tape: a slot's own goes first, and this one is silence) */
            if (fxs[i].type == FX_TAPE && fxs[i].m1 > 0.0f)
                dtape.on = 2;
        dtape.m1 = dtape.on == 1 ? 1.0f : 0.0f;
    } else {
        dtape.on = 0;
        dtape.m1 = 0.0f;
    }
    if (dtape.m0 > 0.0f || dtape.m1 > 0.0f)
        ins[NLAYERS].s[ins[NLAYERS].n++] = &dtape;
    /* the echo: more of it, for longer, at its own time and tone */
    a = e < 0 ? 0.0f : ctl.fx[e].amt;
    t = e < 0 ? 3.0f : ctl.fx[e].a < 0.33f ? 1.0f : ctl.fx[e].a < 0.66f ? 2.0f : 3.0f;
    b = e < 0 ? 0.5f : ctl.fx[e].b;
    dly.target = fm_clampf(44100.0f * 15.0f * t / (float)ctl.bpm, 2.0f, (float)DLY_LEN - 4.0f);
    dly.fb = e < 0 ? (be ? 0.48f : 0.38f) + 0.14f * ctl.space : 0.6f + 0.3f * a;
    if (b != ech_b || ech_of != be) {
        ech_of = be;
        ech_b = b;
        for (i = 0; i < 2; i++)
            mt_lp1_hz(&dly.lp[i], (be ? 2500.0f : 3600.0f) * fm_exp2f(3.0f * (b - 0.5f)), MT_SR);
    }
    now.dly += ((e >= 0 && ctl.fx[e].where == FX_ALL ? 1.0f + a * (3.2f / 0.6f) : 1.0f) - now.dly) * 0.35f;
    for (l = 0; l < NLAYERS; l++) {
        now.xd[l] += ((e >= 0 && ctl.fx[e].where == l ? 1.5f * a : 0.0f) - now.xd[l]) * 0.35f;
        if (now.xd[l] < 1e-4f) now.xd[l] = 0.0f;
    }
    x = sq.brk ? ctl.bfx[BF_ECHO] : 0.0f;        /* (the break's knobs, on top) */
    dly.fb = fm_maxf(dly.fb, x > 0.0f ? 0.38f + 0.48f * x : 0.0f);
    now.dly += 4.0f * x * 0.35f;
    /* the reverb: the same, its length and its tone */
    a = v < 0 ? 0.0f : ctl.fx[v].amt;
    now.rev += ((v >= 0 && ctl.fx[v].where == FX_ALL ? 1.0f + a * (2.5f / 0.6f) : 1.0f) + (sq.brk == 2 && sq.drop == DT_WASH ? 2.2f * sq.p : 0.0f) + (sq.brk ? 3.5f * ctl.bfx[BF_VERB] : 0.0f) - now.rev) * 0.35f;
    for (l = 0; l < NLAYERS; l++) {
        now.xr[l] += ((v >= 0 && ctl.fx[v].where == l ? 1.3f * a : 0.0f) - now.xr[l]) * 0.35f;
        if (now.xr[l] < 1e-4f) now.xr[l] = 0.0f;
    }
    a = v < 0 ? 0.5f : ctl.fx[v].a;
    b = v < 0 ? 0.5f : ctl.fx[v].b;
    if (a != rev_a || b != rev_b || drain != was_drain) {
        was_drain = drain;
        rev_a = a;
        rev_b = b;
        mt_reverb_set(&rev, drain ? 0.35f : ROOM[bk][0] * fm_exp2f(2.6f * (a - 0.5f)), ROOM[bk][1] * fm_exp2f(2.4f * (b - 0.5f)), ROOM[bk][2]);
    }
    /* frozen: what the reverb holds goes round for ever, louder, the rest further back */
    now.hold += ((z >= 0 ? 1.0f : 0.0f) - now.hold) * 0.4f;
    if (now.hold < 1e-3f) now.hold = 0.0f;
    if (now.hold > 0.999f) now.hold = 1.0f;
    rev.hold = now.hold;
    /* the wash: its beat is the reverb's alone, and the drop cuts it clean */
    wash = sq.brk == 3 && sq.drop == DT_WASH ? 1 : was_wash ? 2 : 0;
    was_wash = wash == 1;
    now.hold_g += ((z >= 0 ? 0.6f + 2.4f * ctl.fx[z].amt : 1.0f) * (wash == 1 ? 1.9f : 1.0f) - now.hold_g) * (wash == 2 ? 1.0f : 0.1f);
    now.dry += ((wash == 1 ? 0.0f : z >= 0 ? 1.0f - ctl.fx[z].a : 1.0f) - now.dry) * (wash == 2 ? 1.0f : wash ? 0.4f : 0.1f);
    if (drain) {
        dly.fb = 0.0f;
        if (sq.brk == 3)                         /* (nothing more goes in) */
            now.dly = now.rev = 0.0f;
        else if (nv_land == 70)
            now.dly = now.rev = was.dly = was.rev = 1.0f;
    }
    /* the build's own riser */
    now.rise = sq.brk == 0 || (sq.brk == 3 && sq.drop != DT_TAPE) || sq.p < 0.4f ? 0.0f : (sq.p - 0.4f) * (1.0f / 0.6f) * ((sq.brk == 1 ? ctl.drop : sq.drop) == DT_ROLL ? 0.6f : 1.0f);
}

static float m_l[CHUNK], m_r[CHUNK], m_sr[CHUNK], m_sd[CHUNK], m_xr[CHUNK];
/* the noise, by hand: white, under a filter that opens as the knob does, and louder as it opens, with its own way into
 * the reverb. It follows the hand and nothing else: no clock, no bar, stopped or not */
static struct { mt_rng_t r[2]; mt_svf_t f[2]; float hp[2], p, on, g; } nz = {.r = {{0x2F6E2B1u}, {0x51A7C3Du}}};
static float n_wet, n_dry = 1.0f, n_tone = 0.5f;
static void noise(const float *d)
{
    int i, n = fx_at(FX_NOISE);
    static int was_brk;
    float to = n < 0 ? 0.0f : ctl.fx[n].amt, g = nz.g, dg, k, w;
    mt_svfc_t c;
    if (sq.brk && ctl.bfx[BF_NOISE] > to) {      /* the break's knob: the same noise */
        to = ctl.bfx[BF_NOISE];
        if (n < 0) {
            n_wet = 0.7f;
            n_dry = 0.8f;
            n_tone = 0.5f;
        }
    } else if (!sq.brk && was_brk && n < 0)
        nz.on = 0.0f;                            /* the drop: gone at once */
    was_brk = sq.brk;
    if (to > 0.0f && nz.on <= 0.0f)
        nz.p = to;                               /* it comes in where the knob is, */
    else if (to > 0.0f)
        nz.p += (to - nz.p) * 0.018f;            /* and then glides after it: 40 ms, no steps */
    nz.on = fm_clampf(nz.on + (to > 0.0f ? 0.05f : -0.05f), 0.0f, 1.0f);
    if (nz.on <= 0.0f && g <= 0.0f)
        return;
    if (n >= 0) {
        n_wet = 1.4f * ctl.fx[n].a;
        n_dry = 1.0f - 0.4f * ctl.fx[n].a;
        n_tone = ctl.fx[n].b;
    }
    k = fm_minf(17000.0f, 220.0f * fm_exp2f(6.0f * nz.p + (n_tone - 0.5f) * 2.0f));
    c = mt_svf_c(k, 0.75f);
    w = k * (0.12f * 6.2831853f / 44100.0f);
    w = w / (1.0f + w);                          /* what lies far below goes too, or it would only get wider */
    dg = (G_NZ * nz.on * nz.p * (1.2f - 0.2f * nz.p) - g) * (1.0f / CHUNK);
    for (i = 0; i < CHUNK; i++) {
        float u, x = mt_svfx(&nz.f[0], mt_randf(&nz.r[0]), &c).lp, y = mt_svfx(&nz.f[1], mt_randf(&nz.r[1]), &c).lp;
        g += dg;
        nz.hp[0] += (x - nz.hp[0]) * w;
        nz.hp[1] += (y - nz.hp[1]) * w;
        u = g * DUCK(d[i], 0.3f);
        x = (x - nz.hp[0]) * u;
        y = (y - nz.hp[1]) * u;
        m_l[i] += n_dry * x;
        m_r[i] += n_dry * y;
        m_sr[i] += n_wet * (x + y);
    }
    nz.g = nz.on <= 0.0f ? 0.0f : g;
}

/* what each drum sends to the reverb: as it was made (UMBRAL, NOVA), and all of it */
static const float DV_MADE[NBANKS][NDRUMS] = {{0, 0.25f, 0.45f, 0.05f, 0, 0.7f, 0, 0.7f}, {0, 0.25f, 0.35f, 0.03f, 0, 0.7f, 0, 0.7f}, {0, 0.25f, 0.30f, 0.16f, 0, 0.7f, 0, 0.7f}, {0, 0.25f, 0.34f, 0.10f, 0, 0.7f, 0, 0.7f}};
static const float DV_MAX[NDRUMS] = {0.7f, 1.5f, 1.8f, 0.6f, 0, 1.8f, 0, 1.8f};
static float dv_was[NDRUMS], dv_now[NDRUMS];
COLD static float dv_of(int d)
{
    const float v = 0.01f * (float)ctl.verb[d], m = DV_MADE[bk][d], u = 2.0f * v - 1.0f;
    return d == DR_KICK ? DV_MAX[d] * v * v : ctl.verb[d] <= VERB_MADE ? m * (2.0f * v) : m + (DV_MAX[d] - m) * u * u;
}
static int desk_of = -1, desk_new;               /* the bank the desk is set for; it has just been set */
COLD static void desk_gains(void)
{
    G_KICK = DB(1.0f); G_CLAP = DB(nv ? -3.0f : -2.0f); G_HAT = DB(nv ? 8.5f : 7.0f); G_TOM = DB(-9.0f); G_RUM = DB(-13.0f); G_BASS = DB(nv ? 8.0f : 5.3f);
    G_SEQ = DB(nv ? -3.3f : -1.0f); G_LEAD = DB(nv ? -3.5f : -1.5f); G_PAD = DB(1.0f); G_RISE = DB(-5.0f); G_DLY = DB(-2.0f); G_WID = DB(-9.0f);
    if (be) {
        G_KICK = DB(-0.8f); G_CLAP = DB(-6.0f); G_HAT = DB(9.5f); G_TOM = DB(-9.0f); G_BASS = DB(-6.5f);
        G_SEQ = DB(-28.0f); G_LEAD = DB(-9.0f); G_PAD = DB(-6.0f); G_RISE = DB(-7.0f); G_DLY = DB(-2.0f); G_WID = DB(-9.0f);
    }
    if (du) {
        G_KICK = DB(-4.0f); G_CLAP = DB(-2.0f); G_HAT = DB(22.5f); G_TOM = DB(-9.0f); G_BASS = DB(1.7f);
        G_SEQ = DB(0.4f); G_LEAD = DB(0.4f); G_PAD = DB(-9.0f); G_RISE = DB(-6.0f); G_DLY = DB(-2.0f); G_WID = DB(-9.0f);
    }
    duck.rel = mt_coef(du ? 0.24f : 0.16f, MT_SR);       /* (DUSK's kick holds the rest down for longer) */
    desk_of = bk;
}
COLD static void desk_turns(void)                     /* the other bank: its levels, its room, and every voice from nothing */
{
    int i;
    desk_gains();
    desk_new = 1;
    held_ch = -1;
    rev_a = -1.0f;                               /* (effects() sets the reverb again) */
    kick.ae.v = 0.0f;
    kick.hold = 0;
    clap.t = 0xFFFFFFu;
    tom.ae.v = 0.0f;
    for (i = 0; i < 2; i++)
        hat.v[i].at = ride.v[i].at = MT_HAT_LEN;
    berlin_quiet();
    dusk_quiet();
    mt_bass_off(&bass); mt_bass_off(&seq);
    bass.aenv.v = seq.aenv.v = 0.0f;
    bass.aenv.stage = seq.aenv.stage = 0;
    lead_quiet();
    mt_pad_chord(&pad, 0, 0);
    for (i = 0; i < MT_PAD_NOTES; i++)
        pad.n[i].amp = halo.n[i].amp = 0.0f;
    for (i = 0; i < BLK; i++)
        b_leads[0][i] = b_leads[1][i] = b_pads[0][0][i] = b_pads[0][1][i] = b_pads[1][0][i] = b_pads[1][1][i] = b_halos[0][0][i] = b_halos[0][1][i]
            = b_halos[1][0][i] = b_halos[1][1][i] = 0.0f;
    b_new = 0;
    nv_big = ctl.sound[L_MELODY] % NS_SYNTH == 0;
    bus = 1.0f;
}
/* NOVA's arrangement: what an arranger's hand would do, by how long the part has lasted */
COLD static void nova_controls(float t, float p, const mt_pad_sound_t *ps)
{
    const int sung = ctl.autolead && !eng.mute[L_MELODY];
    const float x = fm_minf(1.0f, (float)nv_age * (1.0f / 256.0f)), b = sq.brk ? fm_maxf(fm_minf(1.0f, (float)nv_age * (1.0f / 192.0f)), p) : fm_minf(1.0f, (float)nv_age * (1.0f / 192.0f));
    const int snap = desk_new || nv_land == 70;
    const float ch = ctl.p[L_MELODY][P_CHAR], k = snap ? 1.0f : 0.004f, big = nv_wide ? 0.0f : fm_minf(1.0f, 2.0f * sq.lift);    /* (big: the sixteen bars after a drop, and out over the next) */
    nv_open += ((nv_wide ? b - 0.5f : sung ? 1.3f * x - 1.2f : 0.4f * x - 1.4f) - nv_open) * k;
    nv_lv += ((nv_wide ? 0.9f + 0.2f * b : sung ? 0.18f + 0.3f * x : 0.3f + 0.1f * x) - nv_lv) * (snap ? 1.0f : nv_wide ? 0.05f : 0.02f);
    nv_wall += ((nv_wide ? 1.5f * b - 0.4f : 1.6f + 0.6f * x) - nv_wall) * (snap ? 1.0f : 0.006f);
    if (ps == &NV_PAD)
        pad_cut += sq.off_pv > 0.0f ? -0.3f : nv_open;
    if (sq.off_pv > 0.0f)                        /* (stopped, a chord being chosen: there is no wall to stand behind) */
        nv_lv += (0.9f - nv_lv) * 0.4f;
    seq.cutoff += 0.25f * nv_open;
    ss.open = nv_wall + 2.4f * bi(ctl.p[L_MELODY][P_CUT]) + 0.9f * t + 1.2f * p + 0.5f * big;
    ss.oct_up = nv_wide ? 0.3f : 0.35f + 0.25f * big;
    ss.hi = 0.19f * (1.0f + 0.3f * big);
    ss.oct_dn = nv_wide ? 0.5f : 1.0f;
    ss.det = 13.0f * (0.4f + 1.3333f * ch);
    ss.drive = 0.34f * (0.5f + 1.1111f * ch);
    ss.rel = fm_minf(0.5f, (nv_wide ? 0.0030f : 0.0050f) * nv_rel);
    ss.hp = nv_wide ? 260.0f : 165.0f;
    ss.roof = nv_wide ? 7000.0f : 9500.0f;
    ss.gstep = (ss.mode == 6 ? 2.0f : 1.0f) * (float)ctl.bpm * (1.0f / (44100.0f * 15.0f));
    if (nv_land > 62) {                          /* the old chord and the old note: gone in a few milliseconds */
        pad.rel = mt_coef(0.004f, MT_SR);
        ss.rel = 0.5f;
        nv_wet = 0.15f;
    } else if (nv_land == 62)
        env_was[L_PADS][EN_R] = -1.0f;           /* (and the pads' release as it was: envelopes()) */
    if (nv_land > 0)
        nv_land--;
    nv_wet += ((ss.mode == 8 ? 0.24f : nv_wide ? 0.42f : 0.15f) - nv_wet) * 0.12f;
}

/* BERLIN's: the hand on the chord's filter. It opens for minutes, a little with every bar; the break takes it all the way and the drop leaves
 * it half open; Tension and Cutoff push it from wherever it is */
COLD static void berlin_controls(float t, float p, float up)
{
    static float age;
    static int was_far, was_drops;
    const int far = sq.brk || (ctl.scene == SC_VOID && eng.mute[L_DRUMS]), nb = ctl.sound[L_BASS] % NS_BASS;
    float x, to;
    if (desk_new || !sq.running || far != was_far)
        age = 0.0f;
    if (eng.drops != was_drops)
        age = 12.0f;
    was_far = far;
    be_far += ((sq.brk ? 1.9f + 0.5f * p : far ? 1.6f : 1.0f) - be_far) * (desk_new ? 1.0f : far ? 0.02f : 0.3f);
    was_drops = eng.drops;
    age += (float)BLK * MT_INV_SR;
    x = fm_minf(1.0f, age * (far ? 1.0f / 15.0f : 1.0f / 45.0f));
    to = 1.6f * t + (far ? 0.9f * x : 1.25f * x) + 2.3f * p + 0.6f * fm_minf(1.0f, 2.0f * sq.lift);
    be_hand += (to - be_hand) * (desk_new ? 1.0f : 0.012f);
    be_open = fm_clampf(640.0f * fm_exp2f(be_hand + 2.6f * bi(ctl.p[L_PADS][P_CUT])), 90.0f, 13000.0f);
    bp.next = ctl.sound[L_PADS] % NS_PADS < BP_OWN ? ctl.sound[L_PADS] % NS_PADS : BP_SAWS;
    bp.nudge = 0.8f;
    bp.det = ctl.p[L_PADS][P_CHAR] + 0.2f;
    bp.res = 0.4f * ctl.p[L_PADS][P_CHAR];
    bp.z += ((eng.mute[L_BASS] || sq.brk ? 120.0f : 190.0f) - bp.z) * 0.05f;
    pad_cut = fm_log2f(be_open * (1.0f / 1000.0f)) + (bp.next || ctl.sound[L_PADS] ? 0.9f : 0.2f);
    bl.kind = ctl.sound[L_MELODY] % NS_SYNTH;
    bl.ch = fm_clampf(ctl.p[L_MELODY][P_CHAR] + 0.25f * up, 0.0f, 1.0f);
    bl.cut = 1.6f * bi(ctl.p[L_MELODY][P_CUT]) + 0.7f * t + 0.5f * p;
    bb.next = nb < BB_OWN ? nb : BB_ROUND;
    bb.ch = fm_clampf(ctl.p[L_BASS][P_CHAR] + 0.35f * up, 0.0f, 1.0f);
    bb.cut = 1.6f * bi(ctl.p[L_BASS][P_CUT]) + 0.8f * t;
    if (nb >= BB_OWN)
        bass.next = nb == BB_OWN ? &MT_BASS_MOOG : nb == BB_OWN + 1 ? &MT_BASS_MORE[2] : &MT_BASS_MORE[3];
    bass.fifth = 0;
}

/* DUSK's: everything opens with the minutes, and little; the break begins shut, with nothing over the middle, and opens for as long as it climbs */
static float du_bus = 1.0f;                      /* DUSK's bus where the arrangement has no kick: every preset as loud there, and less than the drop */
COLD static void dusk_controls(float t, float p, float up)
{
    static const uint8_t PADS[NS_PADS] = {BP_NIGHT, BP_LOW, BP_SWELL, BP_ORGAN, BP_HAZE, BP_NIGHT, BP_NIGHT};
    static const uint8_t BUS[NS_SYNTH] = {68, 100, 125, 108, 95, 80, 68, 68, 82};
    static float age, hand, syn;
    static int was_far, was_drops, was_snd;
    const int far = sq.brk || (ctl.scene == SC_VOID && eng.mute[L_DRUMS]), n = ctl.sound[L_BASS] % NS_BASS, s = ctl.sound[L_MELODY] % NS_SYNTH;
    float x, k = desk_new ? 1.0f : 0.012f;
    if (desk_new || !sq.running || far != was_far || eng.drops != was_drops)
        age = 0.0f;
    if (eng.drops != was_drops)
        k = 1.0f;                                /* (a drop shuts it at once) */
    was_far = far;
    du_bus = far ? 0.01f * (float)BUS[s] : 1.0f;
    was_drops = eng.drops;
    age += (float)BLK * MT_INV_SR;
    x = fm_minf(1.0f, age * (far ? 1.0f / 16.0f : 1.0f / 45.0f));
    hand += ((far ? -1.5f + 0.5f * x + 2.6f * p : -0.25f + 1.0f * x) + 0.8f * t - hand) * k;
    syn += ((far ? -1.2f + 0.6f * x + 1.6f * p : 0.5f * x) + 0.6f * t - syn) * k;
    be_far += ((far ? 1.25f : 1.0f) - be_far) * (desk_new ? 1.0f : 0.02f);
    be_open = fm_clampf(DU_OPEN[PADS[ctl.sound[L_PADS] % NS_PADS] - BP_ORGAN] * fm_exp2f(hand + 2.6f * bi(ctl.p[L_PADS][P_CUT])), 60.0f, 13000.0f);
    bp.next = ctl.sound[L_PADS] % NS_PADS < BP_OWN ? PADS[ctl.sound[L_PADS] % NS_PADS] : bp.kind;
    bp.det = ctl.p[L_PADS][P_CHAR] + 0.2f;
    bp.res = 0.4f * ctl.p[L_PADS][P_CHAR];
    bp.nudge = 0.3f;
    bp.z += (150.0f - bp.z) * 0.05f;
    pad_cut = hand + 2.4f * bi(ctl.p[L_PADS][P_CUT]) + 0.2f;
    svs.cut = syn + 2.4f * bi(ctl.p[L_MELODY][P_CUT]);
    svs.ch = fm_clampf(ctl.p[L_MELODY][P_CHAR] + 0.25f * up, 0.0f, 1.0f);
    dps.tone = 0.07f * fm_exp2f(5.0f * (svs.ch - 0.45f) + 2.0f * bi(ctl.p[L_MELODY][P_CUT]));
    bl.ch = svs.ch;
    bl.cut = 0.6f * syn + 1.6f * bi(ctl.p[L_MELODY][P_CUT]);
    bb.next = n < DB_OWN ? BB_SUB : BB_SUB + n - DB_OWN;
    bb.ch = fm_clampf(ctl.p[L_BASS][P_CHAR] + 0.2f * up, 0.0f, 1.0f);
    bb.cut = 1.6f * bi(ctl.p[L_BASS][P_CUT]) + 0.3f * t;
    if (n < DB_OWN)
        bass.next = &D_BASS[n];
    bass.fifth = 0;
    bass.cutoff = 0.6f * bi(ctl.p[L_BASS][P_CUT]) + 0.12f * t;
    bass.character = fm_clampf(ctl.p[L_BASS][P_CHAR] + 0.2f * up, 0.0f, 1.0f);
    if (s != was_snd) {                          /* another preset: what the old one still holds is let go at once */
        for (int i = 0; i < SV_N; i++)
            sv[i].cut = 1;
        bl_off();
    }
    was_snd = s;
}

COLD static void controls(void)                       /* once a block: knobs, tension, the break -> the rack */
{
    float t = bi(ctl.tension), p = sq.brk ? sq.p : 0.0f, up = fm_maxf(0.0f, t), sp = fm_exp2f(1.6f * bi(ctl.space));
    float x;
    int l, n, ko = fx_at(FX_KICK);
    const mt_pad_sound_t *ps = pads_now();
    const mt_kit_t *kit = kit_now();
#define KNOB(l, k) ctl.p[l][k]
    if (desk_of != bk)
        desk_turns();
    mutes_land();
    key_now = ctl.key;
    bass.cutoff = 0.06f + 0.6f * bi(KNOB(L_BASS, P_CUT)) + 0.5f * t;
    bass.character = fm_clampf(KNOB(L_BASS, P_CHAR) + 0.35f * up, 0.0f, 1.0f);
    bass.fifth = ctl.sound[L_BASS] == 1 || sq.lift > 0.5f;
    n = ctl.sound[L_BASS] % NS_BASS;
    bass.next = nv && !n ? &NV_BASS : n < 2 ? &MT_BASS_MOOG : &MT_BASS_MORE[n - 2];
    n = ctl.sound[L_MELODY] % NS_SYNTH;
    seq.next = nv && !n ? &NV_SEQ : n < 3 ? &MT_SEQ_PULSE : &MT_SEQ_MORE[n - 3];
    lead.next = n < 3 ? &MT_LEAD_SOLO : &MT_LEAD_MORE[n - 3];
    seq.cutoff = 0.15f + 0.6f * bi(KNOB(L_MELODY, P_CUT)) + 0.65f * t + 0.45f * p;
    seq.character = fm_clampf(KNOB(L_MELODY, P_CHAR) + 0.4f * up + 0.4f * p, 0.0f, 1.0f);
    seq.fifth = ctl.sound[L_MELODY] == 1;
    lead.cutoff = 0.15f + 0.6f * bi(KNOB(L_MELODY, P_CUT)) + 0.45f * t + 0.2f * p;
    lead.character = fm_clampf(KNOB(L_MELODY, P_CHAR) + 0.1f + 0.4f * up, 0.0f, 1.0f);
    lead.fifth = ctl.sound[L_MELODY] == 2;
    halo_cut = 1.2f * lead.cut_now + 0.5f * lead.ch_now - 0.3f;
    pad_cut = 2.4f * bi(KNOB(L_PADS, P_CUT)) + 1.5f * t + 1.8f * p + ps->oct;
    pad.detune = ps->detune + 8.0f * KNOB(L_PADS, P_CHAR);
    pad.res = 0.05f + 0.45f * KNOB(L_PADS, P_CHAR) + ps->res;
    pad.phase = KNOB(L_PADS, P_VAR);             /* the wide one: as it was made with the knob where it starts, 0.6 */
    pad.phase = ctl.sound[L_PADS] == 1 ? pad.phase * (0.925926f * pad.phase * pad.phase) : fm_minf(1.0f, pad.phase * ps->phase_k + ps->phase);
    if (nv)
        nova_controls(t, p, ps);
    if (be)
        berlin_controls(t, p, up);
    if (du)
        dusk_controls(t, p, up);
    pad.hp_hz += (fm_maxf(sq.brk || eng.mute[L_BASS] ? 85.0f : 170.0f, ps->hp) - pad.hp_hz) * 0.05f;
    mt_kick_punch(&kick, sm ? &be_kit()->kick[0] : kit->lo, sm ? &be_kit()->kick[1] : kit->hi, fm_clampf(KNOB(L_DRUMS, P_CHAR) + (sq.lift > 0.5f ? 0.2f : 0.0f), 0.0f, 1.0f));
    hat.tab = HAT_TAB[sm ? be_kit()->shut : kit->hat];
    ride.tab = HAT_TAB[sm ? be_kit()->open : kit->hat];
    kick.p.hold_s *= fm_exp2f(2.0f * bi(ctl.env[L_DRUMS][EN_A]));
    kick.p.decay_s *= fm_exp2f(2.0f * bi(ctl.env[L_DRUMS][EN_A]));
    clap.tone_hz = kit->clap_hz * fm_exp2f(1.2f * lfo_to(L_DRUMS, LD_PITCH, 0));
    clap.tail_s = (sm ? 0.11f : kit->clap_s) * fm_exp2f(2.0f * bi(ctl.env[L_DRUMS][EN_D]));
    tom.decay_s = (be ? 0.14f : du ? 0.085f : kit->tom_s) * fm_exp2f(2.0f * bi(ctl.env[L_DRUMS][EN_R]));
    envelopes();
    was = now;
    for (l = 0; l < NLAYERS; l++) {
        float v = KNOB(l, P_VOL) * (1.0f / 0.75f), on = layer_on(l);
        if (l == L_BASS && sq.brk && !(nv && sq.brk == 1))
            on = 0.0f;
        else if (l == L_BASS && ko >= 0)
            on *= 1.0f - ctl.fx[ko].a;           /* the bass may leave with the kick */
        if (l == L_PADS)
            on *= nv ? ps->gain * nv_lv : sm ? ps->gain * be_far : ps->gain;
        if (be && l == L_MELODY)
            on *= 0.6f + 0.4f * be_far;
        if (sq.hit > 12 && l == L_BASS)          /* the drop's first beat is the kick's, and its bar has quieter pads */
            on = 0.0f;
        else if (sq.hit > 12 && l == L_MELODY)
            on *= nv ? 0.7f : 0.6f;
        else if (sq.hit > 0 && l == L_PADS)
            on *= 0.5f;
        now.lay[l] += (v * v * on - now.lay[l]) * 0.35f;
        if (desk_new)
            was.lay[l] = now.lay[l] = v * v * on;
        else if (bank_go == 1)                   /* the other bank comes in with the next block */
            now.lay[l] = 0.0f;
    }
    for (l = 0; l < NSUBS; l++) {
        float v = ctl.sub[l] * (1.0f / 0.75f);
        now.sub[l] += (eng.smute[l] ? -now.sub[l] : v * v - now.sub[l]) * 0.35f;
    }
    for (l = 0; l < NDRUMS; l++) {
        dv_was[l] = dv_now[l];
        dv_now[l] += (dv_of(l) - dv_now[l]) * 0.35f;
        if (desk_new)
            dv_was[l] = dv_now[l] = dv_of(l);
        else if (fm_fabsf(dv_of(l) - dv_now[l]) < 1e-4f)
            dv_now[l] = dv_of(l);
    }
    desk_new = 0;
    now.space += (sp * (1.0f + 0.4f * p) - now.space) * 0.2f;
    effects();
    now.band += ((sq.brk ? 0.6f - 0.18f * p - 0.19f * p * p : 0.84f + 0.16f * fm_minf(1.0f, 2.0f * sq.lift)) - now.band) * (sq.lift > 0.99f ? 1.0f : 0.05f);
    tail_g = tail_g > 0.999f ? 1.0f : tail_g + (1.0f - tail_g) * 0.01f;      /* (a second, and it is all back) */
    now.gate = sq.brk == 3 && sq.drop != DT_WASH && !(sq.drop == DT_TAPE && dtape.on == 1) ? 0.03f : 1.0f;
    now.width += ((sq.brk ? 1.0f - 0.9f * fm_clampf(2.5f * p - 1.5f, 0.0f, 1.0f) : 1.0f + 0.25f * fm_minf(1.0f, 2.0f * sq.lift)) - now.width) * 0.2f;
    x = sq.brk ? bi(ctl.bfx[BF_FILTER]) : 0.0f;
    now.floor += ((sq.brk ? (be ? 2.6f : 4.4f) * p + 3.6f * fm_maxf(0.0f, x) : 0.0f) - now.floor) * (sq.brk ? 0.1f : 1.0f);
    lid_p += (fm_maxf(0.0f, -x) - lid_p) * (sq.brk ? 0.1f : 1.0f);
    if (lid_p < 1e-3f) {
        lid_p = 0.0f;
        lid_l = lid_r = (mt_svf_t){0};
    } else
        lid = mt_svf_c(16000.0f * fm_exp2f(-6.4f * lid_p), 0.8f);
    now.fg = sq.brk ? 1.0f : 0.0f;
    if (sq.brk) {
        floor1 = mt_svf_c(30.0f * fm_exp2f(now.floor), 1.85f);
        floor2 = mt_svf_c(30.0f * fm_exp2f(now.floor), 0.77f);
    }
}

/* a layer, ready but for its movement across, its effects and the slots' own sends: into the mix */
#if PLAT_USB_CH >= 2 * NLAYERS
/* a track by itself, to the computer: its two channels of the USB audio, after its volume, its pan and its own effects, before
 * what all share (the echo, the reverb, the break's filters, the master). At one level whatever the MASTER wheel says.
 * It adds (the platform clears each block): the crash and the drop's boom, made after the tracks, join the drums */
#define STEM_G 9000.0f
static void stem_out(int k, int c, const float *l, const float *r)
{
    uint32_t run, i = 0, j;
    while (i < CHUNK) {
        int16_t *p = plat_usb_ch((uint32_t)(c * CHUNK) + i, &run);
        if (!p)                                  /* (nobody records) */
            return;
        p += 2 * k;
        if (run > CHUNK - i)
            run = CHUNK - i;
        for (j = 0; j < run; j++, i++, p += PLAT_USB_CH_STRIDE) {
            p[0] = (int16_t)fm_maxf(-32767.0f, fm_minf(32767.0f, (float)p[0] + STEM_G * l[i]));
            p[1] = (int16_t)fm_maxf(-32767.0f, fm_minf(32767.0f, (float)p[1] + STEM_G * r[i]));
        }
    }
}
#else
#define stem_out(k, c, l, r) ((void)0)
#endif

static void layer_out(int k, int c, float *l, float *r, float *s1, float *s2, float p, float dp, float *met)
{
    float m = met[k], x, y, dx, dy, f = (float)(c * CHUNK) * (1.0f / BLK);
    int i;
    if (p != 0.0f || dp != 0.0f)
        for (i = 0; i < CHUNK; i++, p += dp) {
            l[i] *= 1.0f - p;
            r[i] *= 1.0f + p;
        }
    for (i = 0; i < ins[k].n; i++)
        fxs_run(ins[k].s[i], l, r, s1, s2, c);
    if (was.xd[k] + now.xd[k] + was.xr[k] + now.xr[k] > 0.0f) {
        dx = 0.5f * (now.xd[k] - was.xd[k]); x = 0.5f * was.xd[k] + dx * f; dx *= 1.0f / BLK;
        dy = 0.5f * (now.xr[k] - was.xr[k]); y = 0.5f * was.xr[k] + dy * f; dy *= 1.0f / BLK;
        for (i = 0; i < CHUNK; i++, x += dx, y += dy) {
            m_sd[i] += (l[i] + r[i]) * x;
            m_xr[i] += (l[i] + r[i]) * y;
        }
    }
    stem_out(k, c, l, r);
    for (i = 0; i < CHUNK; i++) {
        m = fm_maxf(m, fm_fabsf(l[i]));
        m_l[i] += l[i];
        m_r[i] += r[i];
    }
    met[k] = m;
    if (s1)
        for (i = 0; i < CHUNK; i++) {
            m_sr[i] += s1[i];
            m_sd[i] += s2[i];
        }
}

void eng_render(int32_t *lr, uint32_t n, float gain)
{
    static float gain_now;
    int c, i, k, on2;
    float met[NLAYERS] = {0}, smet[NSUBS] = {0};
    TM_START(t);
    TM_START(t0);
    if (n != BLK)
        return;
    sequence();
    midi_notes();
    lfos();
    controls();
    for (c = 0; c < BLK / CHUNK; c++) {          /* the sidechain first: both halves read it */
        for (i = 0; i < nev; i++)
            if (evs[i].at == c && evs[i].kind == E_KICK)
                mt_duck_hit(&duck);
        for (i = 0; i < CHUNK; i++) {
            float d = mt_duck_tick(&duck);
            dk[c * CHUNK + i] = d * d * (3.0f - 2.0f * d);          /* (mt_duck_gain's curve, once for everyone) */
        }
    }
    on2 = plat_cpu2_on() && plat_cpu2_run(nv ? nova_a : be ? berlin_a : du ? dusk_a : synths_a, 0);
    TM(TM_HEAD, t);
    drums();
    TM(TM_DRUMS, t);
    if (nv) {
        nova_pedal();
        TM(TM_LEAD, t);
    } else if (be)
        berlin_b();
    else if (du)
        dusk_b();
    else
        synths_b();
#if UMBRAL_TIMES
    t = plat_ticks24();
#endif
    if (!on2 || plat_cpu2_wait() != 0)
        (nv ? nova_a : be ? berlin_a : du ? dusk_a : synths_a)(0);
    TM(TM_WAIT, t);
    bus_age += BLK;
    if (nv || du)                                /* its second shift */
        on2 = plat_cpu2_on() && plat_cpu2_run(nv ? nova_b : dusk_c, 0);
    for (c = 0; c < BLK / CHUNK; c++) {
        float lay[NLAYERS], dlay[NLAYERS], pan[NLAYERS], dpan[NLAYERS], top = 1.0f, dtop = 0.0f, sb[NSUBS], dsb[NSUBS];
        for (k = 0; k < NSUBS; k++) {
            sb[k] = was.sub[k] + (now.sub[k] - was.sub[k]) * (float)c * (1.0f * CHUNK / BLK);
            dsb[k] = (now.sub[k] - was.sub[k]) * (1.0f / BLK);
        }
        for (k = 0; k < NLAYERS; k++) {          /* the layers' levels, and what their movements do to them */
            float g = 0.5f * ctl.lfo[k].depth, p0 = lfo_to(k, LD_PAN, c), p1 = lfo_to(k, LD_PAN, c + 1), w = k == L_BASS ? 0.5f : 0.9f;
            float v0 = 1.0f, v1 = 1.0f;
            lay[k] = was.lay[k] + (now.lay[k] - was.lay[k]) * (float)c * (1.0f * CHUNK / BLK);
            dlay[k] = (now.lay[k] - was.lay[k]) * (1.0f / BLK);
            if (ctl.lfo[k].dest == LD_VOL) {
                v0 = 1.0f - g + 0.5f * lfo_v[k][c];
                v1 = 1.0f - g + 0.5f * lfo_v[k][c + 1];
            }
            if (k == L_DRUMS) {                  /* (the kick stays where it is) */
                top = v0;
                dtop = (v1 - v0) * (1.0f / CHUNK);
            } else if (v0 != 1.0f || v1 != 1.0f) {
                float e = (lay[k] + dlay[k] * CHUNK) * v1;
                lay[k] *= v0;
                dlay[k] = (e - lay[k]) * (1.0f / CHUNK);
            }
            pan[k] = w * p0;
            dpan[k] = w * (p1 - p0) * (1.0f / CHUNK);
        }
        for (k = 0; k < NSLOTS; k++)
            if (fxs[k].m0 > 0.0f || fxs[k].m1 > 0.0f)
                fxs_aim(&fxs[k]);
        if (dtape.m0 > 0.0f || dtape.m1 > 0.0f)
            fxs_aim(&dtape);
        {
            static float l[CHUNK], r[CHUNK], s1[CHUNK], s2[CHUNK], w_in[2][CHUNK], w_out[4][CHUNK];
            const int o = c * CHUNK;
            const float *d = dk + o, f0 = (float)o * (1.0f / BLK), df = 1.0f / BLK;
            float x, y, z, a, b, g = lay[L_DRUMS], dg = dlay[L_DRUMS], sp0 = was.space + (now.space - was.space) * f0, dsp = (now.space - was.space) * df, sp;
            float ka = sb[SB_KICK], ta = sb[SB_TOPS], qa = sb[SB_SEQ], la = sb[SB_LEAD];
            const float dka = dsb[SB_KICK], dta = dsb[SB_TOPS], dqa = dsb[SB_SEQ], dla = dsb[SB_LEAD], tv = ctl.sub[SB_TOPS] * (1.0f / 0.75f);
            const float snv = ctl.p[L_DRUMS][P_VOL] * ctl.p[L_DRUMS][P_VOL] * (1.0f / 0.5625f) * (tv * tv);
            float f = f0;
#define DV0(d) (dv_was[d] + (dv_now[d] - dv_was[d]) * f0)
#define DV1(d) ((dv_now[d] - dv_was[d]) * df)
            float vk = DV0(DR_KICK), vc = DV0(DR_CLAP), vh = DV0(DR_CH), vt = DV0(DR_TOM), vs = DV0(DR_SNARE);
            const float dvk = DV1(DR_KICK), dvc = DV1(DR_CLAP), dvh = DV1(DR_CH), dvt = DV1(DR_TOM), dvs = DV1(DR_SNARE);
            for (i = 0; i < CHUNK; i++)
                m_xr[i] = 0.0f;
            /* drums: the kick, and the rest, that may move */
            a = pan[L_DRUMS];
            for (i = 0; i < CHUNK; i++, g += dg, top += dtop, a += dpan[L_DRUMS], ka += dka, ta += dta, vc += dvc, vh += dvh, vt += dvt) {
                float p, q, u = g * top * ta;
                x = (G_KICK * b_kick[o + i] + G_RUM * b_rum[o + i] * DUCK(d[i], 0.97f)) * g * ka;
                z = G_CLAP * b_clap[o + i];
                p = G_HAT * b_hat[0][o + i];
                q = G_HAT * b_hat[1][o + i];
                y = G_TOM * b_tom[o + i];
                s1[i] = (vc * z + vh * (p + q) + vt * y) * u;
                s2[i] = 0.35f * y * u;
                smet[SB_KICK] = fm_maxf(smet[SB_KICK], fm_fabsf(x));
                smet[SB_TOPS] = fm_maxf(smet[SB_TOPS], fm_fabsf((z + p + y) * u));
                l[i] = x + (z + p + y) * u * (1.0f - a);
                r[i] = x + (z + q + y) * u * (1.0f + a);
                m_l[i] = m_r[i] = m_sr[i] = m_sd[i] = 0.0f;
            }
            if (vk + dvk * CHUNK > 0.0f || vk > 0.0f)    /* the kick, only if it is asked for: its hit, not its rumble */
                for (i = 0, x = lay[L_DRUMS], y = sb[SB_KICK]; i < CHUNK; i++, vk += dvk, x += dg, y += dka)
                    s1[i] += vk * G_KICK * b_kick[o + i] * x * y;
            if (sn_on[c])                        /* the roll: at the drums' volume, muted or not */
                for (i = 0; i < CHUNK; i++, vs += dvs) {
                    x = G_SN * snv * b_sn[o + i];
                    l[i] += x;
                    r[i] += x;
                    s1[i] += vs * x;
                }
            layer_out(L_DRUMS, c, l, r, s1, s2, 0, 0, met);
            /* bass */
            g = lay[L_BASS]; dg = dlay[L_BASS];
            if (nv) {                            /* the low end clean, and over it its own harmonics, so a small speaker hears the line too */
                static mt_lp1_t h1, h2, h3;
                static mt_svf_t bb;
                static mt_svfc_t bc;
                if (h1.a == 0.0f) {
                    bc = mt_svf_c(104.0f, 0.55f);
                    mt_lp1_hz(&h1, 330.0f, MT_SR);
                    mt_lp1_hz(&h2, 330.0f, MT_SR);
                    mt_lp1_hz(&h3, 1300.0f, MT_SR);
                    for (i = 0, y = mt_sat(0.7f); i < 8820; i++) {   /* (at rest already, or choosing NOVA knocks) */
                        (void)mt_svfx(&bb, y, &bc);
                        (void)mt_lp1(&h3, mt_hp1(&h2, mt_hp1(&h1, y)));
                    }
                }
                for (i = 0; i < CHUNK; i++, g += dg) {
                    x = b_bass[o + i];
                    y = mt_sat(4.0f * x + 0.7f);
                    x += 0.11f * mt_svfx(&bb, y, &bc).bp;
                    y = mt_lp1(&h3, mt_hp1(&h2, mt_hp1(&h1, y)));
                    l[i] = r[i] = G_BASS * (x * DUCK(d[i], 0.88f) + 0.95f * y * DUCK(d[i], 0.7f)) * g;
                }
            } else
            for (i = 0; i < CHUNK; i++, g += dg)
                l[i] = r[i] = G_BASS * b_bass[o + i] * DUCK(d[i], be ? 0.75f : du ? 0.12f : 0.88f) * g;
            layer_out(L_BASS, c, l, r, 0, 0, pan[L_BASS], dpan[L_BASS], met);
            /* melody: the sequence and the lead, their bodies in the middle, their width beside */
            g = lay[L_MELODY]; dg = dlay[L_MELODY]; sp = sp0;
            if (nv) {                            /* the pedal with no lows, right out of the kick's way; the lead is the last block's, the wall already wide */
                static mt_lp1_t q1, q2;
                const float *ld = b_leads[!b_new] + o, *w0 = b_halos[!b_new][0] + o, *w1 = b_halos[!b_new][1] + o;
                if (q1.a == 0.0f) {
                    mt_lp1_hz(&q1, 230.0f, MT_SR);
                    mt_lp1_hz(&q2, 230.0f, MT_SR);
                }
                for (i = 0, a = g; i < CHUNK; i++, a += dg, qa += dqa, la += dla) {
                    w_in[0][i] = G_SEQ * mt_hp1(&q2, mt_hp1(&q1, b_seq[o + i])) * DUCK(d[i], 0.75f) * a * qa;
                    w_in[1][i] = G_LEAD * ld[i] * DUCK(d[i], 0.45f) * a * la;
                }
                mt_widen_run(&wid_s, w_in[0], w_out[0], w_out[1], CHUNK);
                mt_widen_run(&wid_l, w_in[1], w_out[2], w_out[3], CHUNK);
                for (i = 0, la = sb[SB_LEAD]; i < CHUNK; i++, g += dg, sp += dsp, la += dla) {
                    y = w_in[0][i];
                    x = w_in[1][i];
                    z = (nv_wide ? 1.1f * 0.926f : 1.1f) * G_LEAD * DUCK(d[i], 0.8f) * g * la;
                    a = w0[i] * z;
                    b = w1[i] * z;
                    smet[SB_SEQ] = fm_maxf(smet[SB_SEQ], fm_fabsf(y));
                    smet[SB_LEAD] = fm_maxf(smet[SB_LEAD], fm_fabsf(x + a));
                    l[i] = y + x + a + G_WID * (0.8f * w_out[0][i] + 1.4f * w_out[2][i]);
                    r[i] = y + x + b + G_WID * (0.8f * w_out[1][i] + 1.4f * w_out[3][i]);
                    s1[i] = sp * (0.06f * y + 0.42f * x + nv_wet * (a + b));
                    s2[i] = sp * (0.05f * y + 0.5f * x + 0.8f * nv_wet * (a + b));
                }
            } else if (be) {                     /* the metal and the tune, both with two sides of their own; the echo, note by note */
                const float *m0 = b_leads[0] + o, *m1 = b_leads[1] + o, *t0 = b_halos[0][0] + o, *t1 = b_halos[0][1] + o, *te = b_halos[1][0] + o;
                for (i = 0; i < CHUNK; i++, g += dg, sp += dsp, qa += dqa, la += dla) {
                    y = G_SEQ * DUCK(d[i], 0.2f) * g * qa;
                    z = G_LEAD * DUCK(d[i], 0.15f) * g * la;
                    a = t0[i] * z;
                    b = t1[i] * z;
                    smet[SB_SEQ] = fm_maxf(smet[SB_SEQ], fm_fabsf(m0[i] + m1[i]) * y);
                    smet[SB_LEAD] = fm_maxf(smet[SB_LEAD], fm_fabsf(a));
                    l[i] = m0[i] * y + a;
                    r[i] = m1[i] * y + b;
                    s1[i] = sp * (0.6f * y * (m0[i] + m1[i]) + BE_WET * (a + b));
                    s2[i] = sp * BE_ECHO * te[i] * z;
                }
            } else if (du) {                     /* the arpeggio and the line, each as its preset has it (D_SYN); spread a little together */
                static float v[8] = {1, 1};
                const float *to = &D_SYN[ctl.sound[L_MELODY] % NS_SYNTH].ga, *m0 = b_leads[0] + o, *m1 = b_leads[1] + o, *t0 = b_halos[0][0] + o, *t1 = b_halos[0][1] + o;
                float v0 = v[0], v1 = v[1];
                for (i = 0; i < 8; i++)
                    v[i] += (to[i] - v[i]) * 0.15f;
                const float dv0 = (v[0] - v0) * (1.0f / CHUNK), dv1 = (v[1] - v1) * (1.0f / CHUNK);
                for (i = 0; i < CHUNK; i++, g += dg, sp += dsp, qa += dqa, la += dla, v0 += dv0, v1 += dv1) {
                    y = G_SEQ * v0 * DUCK(d[i], v[6]) * g * qa;
                    z = G_LEAD * v1 * DUCK(d[i], v[7]) * g * la;
                    l[i] = m0[i] * y; r[i] = m1[i] * y;
                    a = t0[i] * z; b = t1[i] * z;
                    x = l[i] + r[i];
                    smet[SB_SEQ] = fm_maxf(smet[SB_SEQ], fm_fabsf(x));
                    smet[SB_LEAD] = fm_maxf(smet[SB_LEAD], fm_fabsf(a + b));
                    s1[i] = 0.85f * sp * (v[2] * x + v[3] * (a + b));
                    s2[i] = sp * (v[4] * x + v[5] * (a + b));
                    l[i] += a; r[i] += b;
                    w_in[1][i] = 0.5f * (l[i] + r[i]);
                }
                mt_widen_run(&wid_l, w_in[1], w_out[2], w_out[3], CHUNK);
                for (i = 0; i < CHUNK; i++) {
                    l[i] += DU_WIDE * w_out[2][i];
                    r[i] += DU_WIDE * w_out[3][i];
                }
            } else {
                for (i = 0, a = g; i < CHUNK; i++, a += dg, qa += dqa, la += dla) {
                    w_in[0][i] = G_SEQ * b_seq[o + i] * DUCK(d[i], 0.35f) * a * qa;
                    w_in[1][i] = G_LEAD * b_lead[o + i] * DUCK(d[i], 0.25f) * a * la;
                }
                mt_widen_run(&wid_s, w_in[0], w_out[0], w_out[1], CHUNK);
                mt_widen_run(&wid_l, w_in[1], w_out[2], w_out[3], CHUNK);
                for (i = 0, la = sb[SB_LEAD]; i < CHUNK; i++, g += dg, sp += dsp, la += dla) {
                    float p = w_out[0][i], q = w_out[1][i], u = w_out[2][i], v = w_out[3][i];
                    y = w_in[0][i];
                    x = w_in[1][i];
                    z = 1.1f * G_LEAD * DUCK(d[i], 0.4f) * g * la;
                    smet[SB_SEQ] = fm_maxf(smet[SB_SEQ], fm_fabsf(y));
                    smet[SB_LEAD] = fm_maxf(smet[SB_LEAD], fm_fabsf(x));
                    a = b_halo[0][o + i] * z;
                    b = b_halo[1][o + i] * z;
                    l[i] = y + x + a + G_WID * (2.0f * p + 1.4f * u);
                    r[i] = y + x + b + G_WID * (2.0f * q + 1.4f * v);
                    s1[i] = sp * (0.22f * y + 0.42f * x + 0.35f * (a + b));
                    s2[i] = sp * (0.38f * y + 0.5f * x);
                }
            }
            layer_out(L_MELODY, c, l, r, s1, s2, pan[L_MELODY], dpan[L_MELODY], met);
            /* pads, breathing with the kick */
            g = 0.8f * G_PAD * lay[L_PADS]; dg = 0.8f * G_PAD * dlay[L_PADS];
            const float *pl = b_pads[nv || du ? !b_new : 0][0] + o, *pr = b_pads[nv || du ? !b_new : 0][1] + o;
            if (be) {                            /* the chord leans back while the tune sounds, and hardly breathes with the kick */
                static float lean = 1.0f;
                const float to = 1.0f - fm_minf(0.30f, 0.9f * bl_level * lay[L_MELODY] * sb[SB_LEAD]), dl = (to - lean) * (0.3f / CHUNK), *pe = b_pads[1][0] + o;
                for (i = 0, sp = sp0; i < CHUNK; i++, g += dg, lean += dl, sp += dsp) {
                    z = g * DUCK(d[i], 0.22f) * lean;
                    l[i] = pl[i] * z;
                    r[i] = pr[i] * z;
                    m_sd[i] += sp * BE_DUB * pe[i] * z;
                }
            } else
            for (i = 0, a = du ? DU_DUCK[ctl.sound[L_PADS] % NS_PADS] : 0.75f; i < CHUNK; i++, g += dg) {
                z = g * DUCK(d[i], a);
                l[i] = pl[i] * z;
                r[i] = pr[i] * z;
            }
            layer_out(L_PADS, c, l, r, 0, 0, pan[L_PADS], dpan[L_PADS], met);
            for (i = 0, sp = 0.25f * sp0; i < CHUNK; i++, sp += 0.25f * dsp)
                m_sr[i] += sp * (l[i] + r[i]);
            noise(d);
            TM(TM_DESK, t);
            /* the riser and the crash; then the space, ducked, so the hits stay in front */
            float hit[2][CHUNK];                 /* the crash and the boom, for the drums' own channels */
            const int hits = cr_e.v > 1e-4f || bm.on;
            if (hits)
                for (i = 0; i < CHUNK; i++)
                    hit[0][i] = hit[1][i] = 0.0f;
            for (i = 0, f = f0; i < CHUNK; i++, f += df) {
                float L = m_l[i], R = m_r[i], sr = m_sr[i], sd = m_sd[i], p, q;
                z = was.rise + (now.rise - was.rise) * f;
                if (z > 0.0f) {
                    x = G_RISE * mt_riser_tick(&rise_l, z);
                    y = G_RISE * mt_riser_tick(&rise_r, z);
                    L += x; R += y; sr += 0.6f * (x + y);
                }
                y = mt_dec(&cr_e);
                if (y > 1e-4f) {
                    y *= y * 0.32f;
                    x = y * mt_svfx(&cr_l, mt_randf(&crn[0]), &crash_c).hp;
                    y *= mt_svfx(&cr_r, mt_randf(&crn[1]), &crash_c).hp;
                    if (hits) { hit[0][i] = x; hit[1][i] = y; }
                    L += x; R += y; sr += (dv_was[DR_CRASH] + (dv_now[DR_CRASH] - dv_was[DR_CRASH]) * f) * (x + y);
                }
                sd *= was.dly + (now.dly - was.dly) * f;
                p = b_dly[0][o + i];
                q = b_dly[1][o + i];
                dly_put(sd, o + i);
                sr = sr * (was.rev + (now.rev - was.rev) * f) + 0.25f * (p + q) + m_xr[i];
                sr *= 1.0f - (was.hold + (now.hold - was.hold) * f);
                mt_reverb_feed(&rev, sr);
                a = b_rev[0][o + i];
                b = b_rev[1][o + i];
                x = G_DLY * DUCK(d[i], 0.35f) * tail_g;
                y = DUCK(d[i], 0.55f) * tail_g * (was.hold_g + (now.hold_g - was.hold_g) * f);
                z = was.dry + (now.dry - was.dry) * f;
                m_l[i] = (L + x * p) * z + y * a;
                m_r[i] = (R + x * q) * z + y * b;
            }
            TM(TM_SPACE, t);
            if (bm.on) {                         /* the boom: its shape in straight lines of a chunk */
                const float u1 = bm.up + (1.0f - bm.up) * (40.0f * CHUNK / 44100.0f), n1 = bm.down * (1.0f - 1.8f * CHUNK / 44100.0f);
                const float gd = ctl.p[L_DRUMS][P_VOL] * ctl.p[L_DRUMS][P_VOL] * (nv ? N_BOOM / 0.5625f : G_BOOM / 0.5625f) * now.sub[SB_KICK], w = bm.hz * (1.0f + 1.5f * bm.fall) * (1.0f / 44100.0f);
                float ph = bm.ph, e = gd * bm.up * bm.down, de = (gd * u1 * n1 - e) * (1.0f / CHUNK);
                for (i = 0; i < CHUNK; i++, e += de) {
                    ph += w;
                    if (ph >= 1.0f)
                        ph -= 1.0f;
                    x = e * DUCK(d[i], 0.85f) * fm_tanhf(1.5f * fm_sin_turns(ph));
                    m_l[i] += x;
                    m_r[i] += x;
                    hit[0][i] += x;
                    hit[1][i] += x;
                }
                bm.ph = ph;
                bm.up = u1;
                bm.down = n1;
                bm.fall *= 1.0f - 11.0f * CHUNK / 44100.0f;
                bm.on = n1 > 0.004f && !sq.brk && ctl.play && !eng.mute[L_DRUMS] && !eng.smute[SB_KICK];
            }
            if (hits)
                stem_out(L_DRUMS, c, hit[0], hit[1]);
            for (k = 0; k < ins[NLAYERS].n; k++)
                fxs_run(ins[NLAYERS].s[k], m_l, m_r, 0, 0, c);
            /* NOVA: with no kick to hold the limiter down everything else would swell to fill the hole, and the kick's return would push it
             * back: so the bus comes down by as much a beat after the last kick, and the next one opens it at once */
            const float bus_to = (nv || du) && ctl.play && (float)bus_age > 1.03f * 60.0f * 44100.0f / (float)ctl.bpm ? du ? du_bus : sq.brk ? 1.4f * NOKICK : nv_wide ? NOKICK : HANDKICK : 1.0f;
            /* the break takes the floor, then the sides, then everything */
            for (i = 0, f = f0; i < CHUNK; i++, f += df) {
                float L = m_l[i], R = m_r[i];
                if (now.fg > 0.0f) {
                    L = mt_svfx(&fl_l[0], L, &floor1).hp; L = mt_svfx(&fl_l[1], L, &floor2).hp;
                    R = mt_svfx(&fl_r[0], R, &floor1).hp; R = mt_svfx(&fl_r[1], R, &floor2).hp;
                    if (lid_p > 0.0f) {
                        y = fm_minf(1.0f, 20.0f * lid_p);        /* (it comes in from nothing) */
                        L += (mt_svfx(&lid_l, L, &lid).lp - L) * y;
                        R += (mt_svfx(&lid_r, R, &lid).lp - R) * y;
                    }
                }
                x = 0.5f * (L + R);
                y = 0.5f * (L - R) * (was.width + (now.width - was.width) * f);
                z = 0.5f * (was.gate + (now.gate - was.gate) * f) * (was.band + (now.band - was.band) * f) * (be ? 1.12f : 1.0f);
                L = (x + y) * z; R = (x - y) * z;
                if (nv || du) {
                    bus += (bus_to - bus) * (bus_to > bus ? 0.02f : 0.0007f);
                    L *= bus; R *= bus;
                }
                mt_master_tick(&master, &L, &R);
                gain_now += (gain - gain_now) * 0.004f;
                lr[2 * (o + i)] = (int32_t)(L * gain_now);
                lr[2 * (o + i) + 1] = (int32_t)(R * gain_now);
            }
            TM(TM_OUT, t);
        }
    }
    if (nv || du) {
        if (!on2 || plat_cpu2_wait() != 0)
            (nv ? nova_b : dusk_c)(0);
        TM(TM_WAIT, t);
        b_new = !b_new;
    }
    for (k = 0; k < NLAYERS; k++)
        eng.meter[k] = fm_maxf(met[k], eng.meter[k] * 0.93f);
    for (k = 0; k < NSUBS; k++)
        eng.smeter[k] = fm_maxf(smet[k], eng.smeter[k] * 0.93f);
#if UMBRAL_TIMES
    t0 = plat_ticks24() - t0;
    tm_sum[TM_ALL] += t0;
    tm_sum[TM_C1] += tm_c1;
    if (nv || du)
        tm_sum[TM_PADS] += tm_c2;
    if (t0 > eng_tm_max)
        eng_tm_max = t0;
    if (++tm_n == 64u)
        for (tm_n = 0, i = 0; i < NTM; i++) {
            eng_tm[i] = tm_sum[i];
            tm_sum[i] = 0;
        }
#endif
    if (du && D_SYN[ctl.sound[L_MELODY] % NS_SYNTH].lead < 9)
        eng.lead_note = sv[0].on ? 69.0f + 12.0f * fm_log2f(fm_maxf(sv[0].to * MT_SR, 20.0f) * (1.0f / 440.0f)) : 0.0f;
    else
    eng.lead_note = sm ? (bv[bl.cur].on ? 69.0f + 12.0f * fm_log2f(fm_maxf(bv[bl.cur].f_hz, 20.0f) * (1.0f / 440.0f)) : 0.0f) : nv && nv_big ? (ss.on ? ss.target : 0.0f) : lead.aenv.stage ? lead.target : 0.0f;
    eng.seq_len = song.n;
}

COLD void eng_silence(void)
{
    ctl.play = 0;
    mi.bank = NBANKS;                            /* (and what it had sent) */
    for (int i = 0; i < NSLOTS; i++)
        ctl.fx_on[i] = 0;
    sq.running = 0;
    nheld = 0;
    rc.open = rc.skip = 0;
    kick.ae.v = 0.0f;
    kick.hold = 0;
    mt_bass_off(&bass); mt_bass_off(&seq); mt_bass_off(&lead);
    bass.aenv.v = seq.aenv.v = lead.aenv.v = 0.0f;
    bass.aenv.stage = seq.aenv.stage = lead.aenv.stage = 0;
    mt_pad_chord(&pad, 0, 0);
    mt_pad_chord(&halo, 0, 0);
    ss.on = 0;
    ss.amp = 0.0f;
    berlin_quiet();
    dusk_quiet();
}

/* ------------------------------------------------------------ the slots --- */
int eng_fx_where(int t) { return fx_insert(t) || t == FX_ECHO || t == FX_VERB; }
COLD void eng_fx_init(fx_t *x, int type)
{
    static const float AS[NFX][3] = {{1, 0, .5f}, {.6f, .5f, .5f}, {.6f, .9f, .5f}, {.6f, .5f, .5f}, {.6f, .3f, .5f}, {.6f, .8f, .4f},
                                     {1, .5f, .5f}, {.8f, .35f, .5f}, {.5f, .4f, .8f}, {.75f, .45f, .5f}, {.6f, .5f, .5f}};
    x->type = (uint8_t)type;
    x->where = FX_ALL;
    x->amt = AS[type][0]; x->a = AS[type][1]; x->b = AS[type][2];
}
COLD int eng_fx_free(int slot, int type)
{
    int i;
    for (i = 0; i < NSLOTS; i++)
        if (i != slot && ctl.fx[i].type == type && (!fx_insert(type) || type == FX_TAPE))
            return 0;
    return 1;
}
static fx_t fx_before[NSLOTS];
static int fx_kept;
static void fx_swap(fx_t *to)                    /* these four in, the ones there into to */
{
    int i;
    for (i = 0; i < NSLOTS; i++) {
        fx_t x = ctl.fx[i];
        ctl.fx_on[i] = 0;
        ctl.fx[i] = to[i];
        to[i] = x;
    }
    fx_kept = 1;
}
COLD void eng_fx_back(void)
{
    if (fx_kept)
        fx_swap(fx_before);
}
/* one that breaks the rhythm, one that bends the sound, one that marks a change, one that fills the room: whatever
 * comes out is a set to play with */
COLD void eng_fx_new(void)
{
    static const uint8_t KIND[NSLOTS][4] = {{FX_KICK, FX_ROLL, FX_GATE, FX_GATE}, {FX_FILTER, FX_PHASER, FX_CRUSH, FX_FILTER},
                                            {FX_NOISE, FX_TAPE, FX_ECHO, FX_ROLL}, {FX_VERB, FX_FREEZE, FX_ECHO, FX_VERB}};
    fx_t n[NSLOTS];
    int i, j, again;
    gen.s ^= plat_ms() * 2654435761u;
    if (!gen.s)
        gen.s = 0xACE1u;
    for (i = 0; i < NSLOTS; i++) {
        do {
            eng_fx_init(&n[i], KIND[i][rnd(4)]);
            for (j = again = 0; j < i; j++)
                again |= n[j].type == n[i].type;
        } while (again);
        switch (n[i].type) {
        case FX_GATE: n[i].where = (uint8_t)(rnd(3) ? L_MELODY + rnd(2) : FX_ALL); n[i].a = 0.1f + 0.2f * (float)rnd(5); n[i].b = 0.3f + 0.1f * (float)rnd(4); break;
        case FX_FILTER: n[i].where = (uint8_t)(rnd(2) ? FX_ALL : L_DRUMS + rnd(3)); n[i].a = rnd(3) ? 0.8f : 0.2f; n[i].b = 0.2f + 0.1f * (float)rnd(5); n[i].amt = 0.5f + 0.05f * (float)rnd(5); break;
        case FX_PHASER: n[i].where = (uint8_t)(rnd(2) ? FX_ALL : L_MELODY + rnd(2)); n[i].a = 0.1f + 0.1f * (float)rnd(6); break;
        case FX_CRUSH: n[i].where = (uint8_t)(rnd(2) ? L_DRUMS : L_MELODY); n[i].amt = 0.3f + 0.1f * (float)rnd(4); break;
        case FX_ROLL: n[i].a = rnd(2) ? 0.5f : 0.9f; n[i].b = 0.5f + (float)rnd(3) * (2.0f / 14.0f); break;
        case FX_ECHO: n[i].where = (uint8_t)(rnd(2) ? FX_ALL : L_MELODY); n[i].a = rnd(3) ? 0.9f : 0.5f; n[i].b = 0.3f + 0.1f * (float)rnd(5); break;
        case FX_VERB: n[i].a = 0.4f + 0.1f * (float)rnd(5); break;
        case FX_NOISE: n[i].a = 0.3f + 0.1f * (float)rnd(6); n[i].b = 0.3f + 0.1f * (float)rnd(5); break;
        case FX_TAPE: n[i].amt = 0.4f + 0.1f * (float)rnd(6); break;
        default: break;
        }
    }
    fx_swap(n);
    for (i = 0; i < NSLOTS; i++)
        fx_before[i] = n[i];
}

static void slot_as_new(int i)                   /* as the four keys always were */
{
    fx_t x;
    eng_fx_init(&x, FX_KICK + i);
    ctl.fx_on[i] = 0;
    ctl.fx[i] = x;
}
static void panel_as_new(void)                   /* all but what plays */
{
    int l;
    for (l = 0; l < NLAYERS; l++) {
        track_as_new(l);
        ctl.mute[l] = 0;
    }
    for (l = 0; l < NSUBS; l++)
        ctl.smute[l] = 0;
    for (l = 0; l < NSLOTS; l++)
        slot_as_new(l);
    ctl.tension = ctl.space = 0.5f;
    ctl.autolead = 1;
    ctl.chord = -1;
    ctl.key = OWN[bk].key;
    ctl.scale = OWN[bk].scale;
    ctl.drop = DT_CLASSIC;
    ctl.build = 0;
    ctl.scene = -1;
    bfx_rest();
    ctl.bpm = OWN[bk].bpm;
    ctl.swing = OWN[bk].swing;
}
COLD void eng_defaults(void)
{
    int i;
    ctl.play = ctl.brk = 0;
    ctl.bank = eng.bank = 0;
    idea_in = 0;
    bank_is(0);
    undo.what = 0;
    panel_as_new();
    song = SONG0;
    for (i = 1; i < NBANKS; i++) {               /* (as they come: every bank's panel starts the same) */
        song_of[i] = *FIRST[i];
        bank_panel(&panel_of[i], 0);
        eng_verb_get(0, verb_of[i]);
    }
}

/* ----------------------------------------------------------- the resets --- */
static void notes_from(song_t *to, const song_t *s, int l)       /* one track's */
{
    int i;
    if (l == L_DRUMS) {
        to->dr = s->dr;
        to->tom = s->tom;
    }
    for (i = 0; i < 16; i++) {
        if (l == L_BASS)
            to->bass[i] = s->bass[i];
        if (l == L_MELODY) {
            to->seq[i] = s->seq[i];
            if (!be)
                to->lead[i] = s->lead[i];
            to->n = s->n;
        }
        if (l == L_PADS) {
            to->prog[i & 3] = s->prog[i & 3];
            if (be)                              /* (its chord's rhythm lives there) */
                to->lead[i] = s->lead[i];
        }
    }
    if (l == L_BASS)
        to->ped = (uint8_t)((to->ped & 2u) | (s->ped & 1u));
    if (l == L_MELODY)
        to->ped = (uint8_t)((to->ped & 1u) | (s->ped & 2u));
    for (i = 0; i < 8 * 16 && l == L_MELODY; i++)
        to->tune[i / 16][i % 16] = s->tune[i / 16][i % 16];
}
COLD static void sound_from(const eng_ctl_t *c, int l)
{
    int k;
    for (k = 0; k < NPARAMS; k++)
        ctl.p[l][k] = c->p[l][k];
    for (k = 0; k < NENV; k++)
        ctl.env[l][k] = c->env[l][k];
    ctl.sound[l] = c->sound[l];
    ctl.lfo[l] = c->lfo[l];
    for (k = 0; k < NDRUMS && l == L_DRUMS; k++)
        ctl.verb[k] = c->verb[k];
    for (k = 0; k < NSUBS; k++)
        if (SUB_OF(k) == l)
            ctl.sub[k] = c->sub[k];
}
static void levels_from(const song_t *s)         /* the drums', one by one: they live with the steps */
{
    int i;
    for (i = 0; i < NDRUMS; i++)
        song.dr.lv[i] = song_next.dr.lv[i] = s->dr.lv[i];
}
COLD void eng_reset(int what)
{
    int w = what >> 8, i;
    work = song_new ? song_next : song;
    undo.c = *(const eng_ctl_t *)&ctl;
    undo.s = work;
    undo.what = what;
    switch (what & 255) {
    case RS_SOUND:
        track_as_new(w);
        if (w == L_DRUMS)
            levels_from(FIRST[bk]);
        break;
    case RS_NOTES:
        notes_from(&work, FIRST[bk], w);
        hand_over(&work);
        break;
    case RS_SCENE:
        scene_next = -1;
        plat_cpu2_sync();
        scene_clean = 1;
        plat_cpu2_sync();
        scene_next = (int8_t)w;
        if (!sq.running)
            scene_lands(w);
        break;
    case RS_FX: slot_as_new(w); break;
    default:
        scene_next = -1;
        for (i = 0; i < NSLOTS; i++)
            ctl.fx_on[i] = 0;
        panel_as_new();
        work = *FIRST[bk];
        hand_over(&work);
        break;
    }
}
int eng_unreset_can(void) { return undo.what != 0; }
COLD int eng_unreset(void)
{
    const eng_ctl_t *c = &undo.c;
    int k = undo.what & 255, w = undo.what >> 8, i;
    if (!k)
        return 0;
    work = song_new ? song_next : song;
    undo.what = 0;
    if (k == RS_SOUND) {
        sound_from(c, w);
        if (w == L_DRUMS)
            levels_from(&undo.s);
    } else if (k == RS_NOTES) {
        notes_from(&work, &undo.s, w);
        hand_over(&work);
    } else if (k == RS_FX)
        ctl.fx[w] = c->fx[w];
    else {                                       /* a scene; or all */
        scene_next = -1;
        for (i = 0; i < NLAYERS; i++) {
            sound_from(c, i);
            ctl.mute[i] = c->mute[i];
        }
        for (i = 0; i < NSUBS; i++)
            ctl.smute[i] = c->smute[i];
        ctl.tension = c->tension;
        ctl.space = c->space;
        ctl.autolead = c->autolead;
        ctl.scene = c->scene;
        ctl.chord = c->chord;
        if (k == RS_ALL) {
            for (i = 0; i < NSLOTS; i++)
                ctl.fx[i] = c->fx[i];
            ctl.key = c->key;
            ctl.scale = c->scale;
            ctl.drop = c->drop;
            ctl.build = c->build;
            ctl.bpm = c->bpm;
            ctl.swing = c->swing;
            hand_over(&undo.s);
        }
    }
    return 1;
}

COLD void eng_init(void)
{
    int i;
    desk_gains();
    crash_c = mt_svf_c(5200.0f, 1.2f);
    mt_bass_init(&bass, &MT_BASS_MOOG.lo); mt_bass_sound(&bass, &MT_BASS_MOOG);
    mt_bass_init(&seq, &MT_SEQ_PULSE.lo); mt_bass_sound(&seq, &MT_SEQ_PULSE);
    mt_bass_init(&lead, &MT_LEAD_SOLO.lo); mt_bass_sound(&lead, &MT_LEAD_SOLO);
    lead.d1.r.s ^= 0x1111u; lead.d2.r.s ^= 0x2222u; seq.d1.r.s ^= 0x3333u;
    mt_pad_init(&pad, 0.6f, 0.9f, 1000.0f, 0.12f, 12.0f);
    mt_pad_init(&halo, 0.09f, 0.22f, 1500.0f, 0.05f, 13.0f);
    halo.hp_hz = 300.0f;
    kick.p = MT_KICK_ROUND;
    hat.tab = ride.tab = HAT_TAB[0];
    for (i = 0; i < 2; i++)
        hat.v[i].at = ride.v[i].at = MT_HAT_LEN;
    clap.tone_hz = 1150.0f; clap.tail_s = 0.11f; clap.t = 0xFFFFFFu;
    tom.decay_s = 0.10f;
    rise_r.r.s = 0x7777u;
    mt_rumble_init(&rum, rum_mem, 2.2f, 100.0f, 2.0f);
    mt_reverb_init(&rev, rev_mem, ROOM[bk][0], ROOM[bk][1], ROOM[bk][2]);
    ss_init();
    ks_mem = (float (*)[KS_LEN])rum_mem;
    berlin_init();
    berlin_quiet();
    dusk_init();
    nv_big = ctl.sound[L_MELODY] % NS_SYNTH == 0;
    for (i = 0; i < 2; i++) {
        mt_lp1_hz(&dly.lp[i], 3600.0f, MT_SR);
        mt_lp1_hz(&dly.hp[i], 350.0f, MT_SR);
        mt_widen_init(i ? &wid_l : &wid_s, wid_mem[i]);
    }
    dly.time = dly.target = 44100.0f * 45.0f / (float)ctl.bpm;
    mt_duck_init(&duck, 0.16f);
    mt_master_init(&master, -17.0f, 1.5f, 4.2f, 0.6f, -1.6f);
    for (i = 0; i < NSUBS; i++)
        now.sub[i] = 1.0f;
    now.band = 0.84f; now.width = now.gate = now.space = now.dly = now.rev = now.hold_g = now.dry = 1.0f;
    sq.roll_at = -1.0f;
    for (i = 0; i < NSLOTS; i++)
        fxs[i].type = -1;
    sq.off_bass = sq.off_seq = sq.off_lead = sq.off_hit = -1.0f;
    sq.chord = -1;
}
