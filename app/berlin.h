/* SPDX-License-Identifier: MPL-2.0 */
/* BERLIN: the third bank's sounds. An afternoon by the river: a round kick, a round bass, a chord whose filter a hand opens for minutes,
 * and a tune on tuned drums. Nothing recorded: every instrument is made here. What it plays: tune_berlin.h; how it is mixed: engine.c.
 *
 * Every track has a list of its own (SELECT). The voices are small and share their shape: a hit sets exponentials, a run of 32 samples
 * reads the knobs, and the run is made in one loop a voice. */
#pragma once
static inline float tsin(float x) { return fm_sin_turns(x - fm_floorf(x)); }     /* (a phase with another added may lie anywhere) */
static inline float up1(float *ph, float d) { *ph += d; if (*ph >= 1.0f) *ph -= 1.0f; return *ph; }
static inline float dcy(float s) { return fm_expf(-1.0f / (s * MT_SR)); }          /* a sample's worth of an exponential of s seconds */
static mt_rng_t b_rng = {0xBE211u};

/* ================================================================== drums === */
static const mt_kick_patch_t BE_KICK[2] = {
    {.f_end = 46.25f, .f_start = 158.0f, .sweep_s = 0.030f, .decay_s = 0.105f, .snap_hz = 150.0f, .click = 0.05f, .drive = 0.55f, .hold_s = 0.030f, .knock = 0.16f, .knock_hz = 210.0f, .lp_hz = 3000.0f},
    {.f_end = 46.25f, .f_start = 185.0f, .sweep_s = 0.030f, .decay_s = 0.125f, .snap_hz = 420.0f, .click = 0.16f, .drive = 1.25f, .hold_s = 0.034f, .knock = 0.30f, .knock_hz = 340.0f, .lp_hz = 5200.0f}};
static const mt_kick_patch_t BE_909[2] = {
    {.f_end = 48.0f, .f_start = 205.0f, .sweep_s = 0.021f, .decay_s = 0.092f, .snap_hz = 520.0f, .click = 0.20f, .drive = 1.3f, .hold_s = 0.022f, .knock = 0.30f, .knock_hz = 430.0f, .lp_hz = 6200.0f},
    {.f_end = 48.0f, .f_start = 240.0f, .sweep_s = 0.023f, .decay_s = 0.120f, .snap_hz = 900.0f, .click = 0.38f, .drive = 2.0f, .hold_s = 0.024f, .knock = 0.38f, .knock_hz = 620.0f, .lp_hz = 8800.0f}};
/* what is struck on two and four: hands (bursts, then a room that stays and goes), fingers, a stick on the rim, a brush, a snare */
enum { BC_HANDS, BC_808, BC_RIM, BC_SNAP, BC_SNARE, BC_BRUSH, BC_NIGHT, BC_WOOD };     /* (the last two DUSK's) */
typedef struct { const mt_kick_patch_t *kick; uint8_t clap, open, shut; float level, hats, kick_g, lid; } be_kit_t;
static const be_kit_t BE_KITS[NS_DRUMS] = {
    {BE_KICK, BC_HANDS, MT_HAT_DENSE, MT_HAT_SOFT, 0.75f, 1.0f, 1.0f, 6600.0f},
    {MT_KICK_MORE[2], BC_808, MT_HAT_METAL, MT_HAT_SOFT, 1.0f, 0.55f, 0.76f, 8600.0f},
    {BE_909, BC_SNARE, MT_HAT_DENSE, MT_HAT_DENSE, 0.75f, 0.5f, 0.95f, 11000.0f},
    {MT_KICK_MORE[1], BC_RIM, MT_HAT_SOFT, MT_HAT_SOFT, 0.7f, 0.6f, 0.95f, 9000.0f},
    {MT_KICK_MORE[0], BC_SNAP, MT_HAT_DENSE, MT_HAT_SOFT, 0.6f, 0.75f, 0.80f, 7000.0f},
    {BE_KICK, BC_BRUSH, MT_HAT_SOFT, MT_HAT_SOFT, 0.9f, 0.75f, 0.95f, 6400.0f},
    {MT_KICK_MORE[3], BC_HANDS, MT_HAT_METAL, MT_HAT_DENSE, 0.75f, 0.45f, 0.64f, 11000.0f}};
/* DUSK's own: the kick on its F, held for longer, a dry clap, the hat closed over the top */
static const mt_kick_patch_t DU_KICK[2] = {
    {.f_end = 43.7f, .f_start = 150.0f, .sweep_s = 0.042f, .decay_s = 0.145f, .snap_hz = 420.0f, .click = 0.08f, .drive = 1.2f, .hold_s = 0.072f, .knock = 0.28f, .knock_hz = 420.0f, .lp_hz = 5200.0f},
    {.f_end = 43.7f, .f_start = 170.0f, .sweep_s = 0.042f, .decay_s = 0.180f, .snap_hz = 520.0f, .click = 0.22f, .drive = 2.2f, .hold_s = 0.090f, .knock = 0.42f, .knock_hz = 520.0f, .lp_hz = 5200.0f}};
static const be_kit_t DU_KIT = {DU_KICK, BC_NIGHT, MT_HAT_DENSE, MT_HAT_DENSE, 1.0f, 1.1f, 1.0f, 6400.0f};
static struct { uint32_t t; int kind; float v, e, k, b, bk, e2, k2, ph, ph2, w, w2, len; mt_svf_t h, l, m; mt_svfc_t ch, cl, cm; mt_rng_t r; } bcl = {.t = 0xFFFFFFu, .r = {0xC1A9u}};
COLD static void bcl_hit(int kind, float v, float len, float tune)     /* len: the tail's length, 1 as made; tune: octaves */
{
    static const struct { float hp, lp, bp, bk, tail, body, f1, f2; } K[8] = {
        {620.0f, 2500.0f, 1100.0f, 0.110f, 0.110f, 0, 0, 0}, {800.0f, 2600.0f, 1050.0f, 0.050f, 0.075f, 0, 0, 0},
        {420.0f, 3600.0f, 1750.0f, 0.004f, 0.006f, 0.024f, 455.0f, 1667.0f}, {1300.0f, 3000.0f, 2250.0f, 0.012f, 0.020f, 0, 0, 0},
        {700.0f, 5200.0f, 1900.0f, 0.060f, 0.075f, 0.055f, 186.0f, 331.0f}, {900.0f, 4200.0f, 2100.0f, 0.045f, 0.090f, 0.020f, 210.0f, 350.0f},
        {950.0f, 9000.0f, 1500.0f, 0.040f, 0.055f, 0, 0, 0}, {420.0f, 3600.0f, 1750.0f, 0.004f, 0.006f, 0.016f, 470.0f, 1120.0f}};
    const float o = fm_exp2f(tune);
    bcl.kind = kind;
    bcl.t = 0;
    bcl.v = v;
    bcl.len = len;
    bcl.ch = mt_svf_c(K[kind].hp * o, 1.2f);
    bcl.cl = mt_svf_c(K[kind].lp * o, kind == BC_HANDS ? 1.0f : 1.4f);
    bcl.cm = mt_svf_c(kind == BC_HANDS ? 7600.0f : K[kind].bp * o, kind == BC_HANDS ? 1.4f : kind == BC_RIM || kind == BC_WOOD ? 0.25f : kind == BC_SNAP ? 0.42f : 0.8f);
    bcl.e = kind == BC_BRUSH ? 0.0f : 1.0f;
    bcl.k = dcy(kind == BC_HANDS ? 0.0055f : kind == BC_808 || kind == BC_NIGHT ? 0.0032f : kind == BC_SNAP ? 0.003f : K[kind].tail * len);
    bcl.k2 = dcy(K[kind].tail * len);
    bcl.b = K[kind].body > 0.0f ? 1.0f : 0.0f;
    bcl.bk = K[kind].body > 0.0f ? dcy(K[kind].body * len) : 0.0f;
    bcl.ph = bcl.ph2 = 0.0f;
    bcl.w = K[kind].f1 * o * MT_INV_SR;
    bcl.w2 = K[kind].f2 * o * MT_INV_SR;
}
static void bcl_run(float *o, int n)
{
    static const float G[8] = {1.9f, 1.75f, 1.0f, 1.75f, 1.15f, 1.35f, 1.5f, 1.0f};
    const float g = bcl.v * G[bcl.kind];
    float e = bcl.e, b = bcl.b;
    int i;
    if (bcl.t > 66150u || (bcl.t > 8820u && e < 1e-4f && b < 1e-4f)) {
        bcl.t = 0xFFFFFFu;
        for (i = 0; i < n; i++)
            o[i] = 0.0f;
        return;
    }
    switch (bcl.kind) {                          /* what happens after the first hand (on the grid of a run) */
    case BC_HANDS:                               /* a second pair 25 ms on, and the room, that stays a tenth of a second */
        if (bcl.t == 1088u) { e = 1.0f; bcl.k = dcy(0.016f); }
        else if (bcl.t == 1408u) { e = 0.66f; bcl.k = dcy(0.26f * bcl.len); }
        else if (bcl.t == 4608u) bcl.k = bcl.k2;
        break;
    case BC_808:
    case BC_NIGHT:
        if (bcl.t == 448u || bcl.t == 896u) e = 0.9f;
        else if (bcl.t == 1344u) { e = 0.85f; bcl.k = bcl.k2; }
        break;
    case BC_SNAP:
        if (bcl.t == 576u) { e = 1.0f; bcl.k = bcl.k2; }
        break;
    case BC_BRUSH:                               /* it sweeps in, and goes */
        if (bcl.t < 1024u) e = (float)(bcl.t + 32u) * (1.0f / 1024.0f);
        break;
    default: break;
    }
    for (i = 0; i < n; i++) {
        float x = mt_randf(&bcl.r), y;
        x = mt_svfx(&bcl.h, x, &bcl.ch).hp;
        x = mt_svfx(&bcl.l, x, &bcl.cl).lp;
        y = bcl.kind == BC_HANDS ? mt_svfx(&bcl.m, x, &bcl.cm).lp : 0.45f * x + mt_svfx(&bcl.m, x, &bcl.cm).bp;
        y *= e;
        e *= bcl.k;
        if (b > 1e-5f) {
            y = (bcl.kind == BC_RIM || bcl.kind == BC_WOOD ? 0.5f : bcl.kind == BC_BRUSH ? 0.5f : 0.8f) * y + b * (0.55f * fm_sin_turns(up1(&bcl.ph, bcl.w * (1.0f + 0.35f * b * b))) + 0.35f * fm_sin_turns(up1(&bcl.ph2, bcl.w2)));
            b *= bcl.bk;
        }
        o[i] = g * y;
    }
    bcl.e = fm_flush(e);
    bcl.b = fm_flush(b);
    bcl.t += (uint32_t)n;
}
/* the shaker: two hands, one that throws and one that brings it back. Sand: noise in a narrow band, that swells and stops */
static struct { float e, up, k, v, pan, hold; mt_svf_t f; mt_svfc_t c; mt_rng_t r; } shk = {.r = {0x5A4Du}};
COLD static void shk_hit(float v, int throws, float len)
{
    shk.v = v;
    shk.up = throws ? 1.0f / 1300.0f : 1.0f / 480.0f;
    shk.k = dcy((throws ? 0.0125f : 0.0055f) * len);
    shk.hold = 1.0f;
    shk.pan = throws ? 0.16f : -0.12f;
    shk.c = mt_svf_c(throws ? 6200.0f : 7400.0f, 1.1f);
}
static void shk_run(float *l, float *r, float g, int n)
{
    int i;
    if (shk.e < 1e-4f && shk.hold <= 0.0f)
        return;
    for (i = 0; i < n; i++) {
        float y;
        if (shk.hold > 0.0f) {
            shk.e += shk.up;
            if (shk.e >= 1.0f) {
                shk.e = 1.0f;
                shk.hold = 0.0f;
            }
        } else
            shk.e *= shk.k;
        y = g * shk.v * shk.e * shk.e * mt_svfx(&shk.f, mt_randf(&shk.r), &shk.c).bp;
        l[i] += y * (1.0f - shk.pan);
        r[i] += y * (1.0f + shk.pan);
    }
    shk.e = fm_flush(shk.e);
}

/* =================================================================== bass === */
/* ROUND a sine that falls into its note, a little of its second and third, and over it the same line in rags; SUB the sine alone, long;
 * FM a string struck by another; ORGAN three pipes and a click. The last three of the list are the ladder's (engine.c) */
enum { BB_ROUND, BB_SUB, BB_FM, BB_ORGAN, BB_OWN };
static struct {
    float ph, p2, p3, pm, hz, to, bend, a, ka, e, ke, kr, fe, kf, m, km, v, gl, cut, ch, e_a, e_d, e_s, e_r, last;
    int on, kind, next;
    mt_svf_t s1, s2, h, t;
} bb = {.e_a = 1, .e_d = 1, .e_r = 1};
COLD static void bb_on(float note, float v, int leg)
{
    static const float DEC[BB_OWN] = {0.76f, 1.6f, 0.42f, 6.0f}, REL[BB_OWN] = {0.0197f, 0.030f, 0.030f, 0.012f}, ATT[BB_OWN] = {0.0035f, 0.006f, 0.0018f, 0.003f};
    bb.kind = bb.next;
    bb.to = mt_mtof(note) * MT_INV_SR;
    if (leg && bb.on)
        bb.gl = 1.0f - fm_expf(-1.0f / (0.035f * MT_SR));
    else {
        bb.hz = bb.to;
        bb.gl = 1.0f;
        bb.bend = v > 0.8f ? 1.0f : 0.0f;
        bb.a = 0.0f;
        bb.e = bb.fe = bb.m = 1.0f;
    }
    bb.v = v;
    bb.on = 1;
    bb.ka = mt_coef(ATT[bb.kind] * bb.e_a, MT_SR);
    bb.ke = dcy(DEC[bb.kind] * bb.e_d * fm_exp2f(2.0f * bb.e_s));
    bb.kr = dcy(REL[bb.kind] * bb.e_r);
    bb.kf = dcy(0.081f * bb.e_d);
    bb.km = dcy(0.11f * bb.e_d);
}
static void bb_run(float *o, int n, float bend, float cut_oct)
{
    static const mt_svfc_t *hp;
    static mt_svfc_t c105;
    const float pb = fm_exp2f(bend * (1.0f / 12.0f)), rags = 0.10f + 0.42f * bb.ch;
    const mt_svfc_t c1 = mt_svf_c(fm_clampf((170.0f + 620.0f * bb.fe * bb.fe * bb.v) * fm_exp2f(bb.cut + cut_oct + 1.1f * bb.ch), 60.0f, 9000.0f), 1.0f);
    const mt_svfc_t lid_c = mt_svf_c(fm_clampf(1900.0f * fm_exp2f(1.2f * (bb.cut + cut_oct) + 1.4f * bb.ch), 160.0f, 12000.0f), 1.4f);
    const float ke = bb.on ? bb.ke : bb.kr;
    int i;
    if (!hp) {
        c105 = mt_svf_c(105.0f, 1.4f);
        hp = &c105;
    }
    if (!bb.on && bb.e < 1e-4f) {
        for (i = 0; i < n; i++)
            o[i] = 0.0f;
        bb.last = 0.0f;
        return;
    }
    for (i = 0; i < n; i++) {
        float f, y, g;
        bb.hz += (bb.to - bb.hz) * bb.gl;
        bb.bend *= 0.99860f;
        f = bb.hz * pb * (1.0f + 0.0718f * bb.bend);
        bb.a += (1.0f - bb.a) * bb.ka;
        bb.e *= ke;
        bb.fe *= bb.kf;
        g = bb.v * bb.a * bb.e;
        up1(&bb.ph, f);
        switch (bb.kind) {
        case BB_ROUND: {
            float s, q, d2 = 1.003f * f, d3 = 2.007f * f;
            y = fm_sin_turns(bb.ph) + 0.16f * tsin(2.0f * bb.ph + 0.0637f) + 0.05f * tsin(3.0f * bb.ph);
            s = 2.0f * bb.p2 - 1.0f - mt_blep(bb.p2, d2);
            q = 2.0f * bb.p3 - 1.0f - mt_blep(bb.p3, d3);
            up1(&bb.p2, d2);
            up1(&bb.p3, d3);
            s = mt_svfx(&bb.s1, 0.7f * s + 0.3f * q, &c1).lp;
            s = mt_svfx(&bb.s2, s, &c1).lp;
            s = mt_svfx(&bb.h, s, hp).hp;
            y += rags * mt_sat(1.6f * s);
            break;
        }
        case BB_SUB: y = fm_sin_turns(bb.ph) + (0.05f + 0.25f * bb.ch) * tsin(2.0f * bb.ph); break;
        case BB_FM:                              /* the hammer goes in a tenth of a second, the string stays */
            up1(&bb.pm, 2.0f * f);
            bb.m *= bb.km;
            y = 0.78f * tsin(bb.ph + (0.05f + (0.16f + 0.42f * bb.ch) * bb.v * bb.m) * fm_sin_turns(bb.pm)) + 0.27f * fm_sin_turns(bb.ph);
            break;
        default:
            y = 0.8f * fm_sin_turns(bb.ph) + 0.42f * tsin(2.0f * bb.ph) + (0.10f + 0.35f * bb.ch) * tsin(3.0f * bb.ph) + 0.30f * bb.fe * bb.fe * bb.fe * tsin(6.0f * bb.ph);
            break;
        }
        o[i] = mt_svfx(&bb.t, g * y, &lid_c).lp;
    }
    if (!bb.on && bb.e < 1e-4f)
        bb.e = 0.0f;
}

/* =================================================================== tune === */
/* nine instruments, two of whichever it is taking turns, so a note rings under the next */
enum { BL_TOM, BL_SAW, BL_FLUTE, BL_MARIMBA, BL_PIANO, BL_VIBES, BL_ORGAN, BL_HARP, BL_BRASS };
#define KS_LEN 1024
static float (*ks_mem)[KS_LEN];                   /* the rumble's memory: BERLIN has none (bank_lands leaves it empty) */
typedef struct {
    int kind, on;
    float ph[6], w, v, a, ka, e, ke, kr, m, km, u, ku, x, kx, ns, cs, gain, dc, send;
    float f_hz;
    uint32_t at, n;
    mt_svf_t f[4], t[2];
} bv_t;
static bv_t bv[2];
static struct { int cur, kind; float cut, ch, e_a, e_d, e_s, e_r, bend; } bl = {.e_a = 1, .e_d = 1, .e_r = 1};
static float bl_level;                           /* how loud the tune is now: the chord leans back while it sounds */
COLD static void bl_on(float note, float v, float send)
{
    /* attack, decay, the hammer's (or the drop's), the second hammer's; released; level */
    static const struct { float a, d, m, u, x, r, g; } K[NS_SYNTH] = {
        {0.0012f, 0.17f, 0.011f, 0.060f, 0.022f, 0.0f, 0.50f}, {0.0015f, 0.19f, 0.045f, 0.20f, 0.0f, 0.0f, 0.92f}, {0.007f, 0.13f, 0.085f, 0.0f, 0.0f, 0.0f, 0.85f},
        {0.0012f, 0.20f, 0.060f, 0.30f, 0.0f, 0.0f, 0.73f}, {0.0015f, 0.90f, 0.50f, 0.065f, 0.0f, 0.12f, 0.55f}, {0.0010f, 0.75f, 0.16f, 0.012f, 0.0f, 0.22f, 0.72f},
        {0.0025f, 9.0f, 0.090f, 0.006f, 0.0f, 0.035f, 0.38f}, {0.0010f, 0.9f, 0.0f, 0.0f, 0.0f, 0.10f, 1.0f}, {0.012f, 1.2f, 0.055f, 0.30f, 0.0f, 0.09f, 0.46f}};
    bv_t *b = &bv[bl.cur ^= 1];
    int i;
    bv[bl.cur ^ 1].on = 0;                       /* (the one before is let go; those that are struck do not hear it) */
    b->kind = bl.kind;
    b->on = 1;
    b->w = mt_mtof(note) * MT_INV_SR;
    b->f_hz = mt_mtof(note);
    b->v = v;
    b->a = 0.0f;
    b->ka = mt_coef(K[b->kind].a * bl.e_a, MT_SR);
    b->e = b->m = b->u = b->x = 1.0f;
    b->ke = dcy(K[b->kind].d * bl.e_d * fm_exp2f(2.0f * bl.e_s) * (b->kind == BL_PIANO || b->kind == BL_VIBES ? fm_exp2f((66.0f - note) * (1.0f / 24.0f)) : 1.0f));
    b->km = K[b->kind].m > 0.0f ? dcy(K[b->kind].m * (b->kind == BL_TOM ? 1.0f : bl.e_d)) : 0.0f;
    b->ku = K[b->kind].u > 0.0f ? dcy(K[b->kind].u * bl.e_d) : 0.0f;
    b->kx = K[b->kind].x > 0.0f ? dcy(K[b->kind].x) : 0.0f;
    b->kr = K[b->kind].r > 0.0f ? dcy(K[b->kind].r * bl.e_r) : 0.0f;
    b->gain = K[b->kind].g;
    b->cs = 0.0f;
    b->send = send;
    b->at = 0;
    if (b->kind == BL_TOM || b->kind == BL_MARIMBA || b->kind == BL_VIBES)
        for (i = 0; i < 6; i++)
            b->ph[i] = 0.0f;
    if (b->kind == BL_HARP) {                    /* a string: its length of noise, plucked at a fifth, rounder when soft */
        float *s = ks_mem[b == &bv[1]], z = 0.0f, m = 0.0f, a = 0.10f + 0.28f * v * (0.4f + bl.ch);
        int n = (int)(1.0f / b->w), p;
        n = n > KS_LEN - 2 ? KS_LEN - 2 : n < 8 ? 8 : n;
        b->n = (uint32_t)n;
        for (i = 0; i < n; i++) {
            z += fm_minf(1.0f, a) * (mt_randf(&b_rng) - z);
            s[i] = z;
            m += z;
        }
        m /= (float)n;
        p = n / 5;
        for (i = n - 1; i >= p; i--)
            s[i] = s[i] - 0.8f * s[i - p];
        for (i = 0; i < n; i++)
            s[i] -= 0.4f * m;
        b->ns = b->dc = 0.0f;
        b->ph[0] = 0.0f;
    }
}
static void bl_off(void) { bv[0].on = bv[1].on = 0; }
static float bl_saw(float *p, float d) { const float y = 2.0f * *p - 1.0f - mt_blep(*p, d); up1(p, d); return y; }
/* n samples added to l and r, and to the echo's way in, as much as each note says */
static void bl_run(float *l, float *r, float *snd, int n, float bend, float cut_oct)
{
    static const float LID[NS_SYNTH] = {3600.0f, 9000.0f, 6500.0f, 7000.0f, 5200.0f, 8000.0f, 4600.0f, 6500.0f, 5200.0f};
    static float vib;
    const float pb = fm_exp2f(bend * (1.0f / 12.0f)), cut = bl.cut + cut_oct, ch = bl.ch;
    float peak = 0.0f, trem;
    int k, i;
    vib += 5.1f * (float)n * MT_INV_SR;
    if (vib >= 1.0f)
        vib -= 1.0f;
    trem = fm_sin_turns(vib);
    for (k = 0; k < 2; k++) {
        bv_t *b = &bv[k];
        const float w = b->w * pb * (b->kind == BL_FLUTE || b->kind == BL_BRASS ? 1.0f + 0.0012f * trem : 1.0f), v = b->v, g = b->gain * v;
        const float ke = !b->on && b->kr > 0.0f ? b->kr : b->ke;
        const float wide = b->kind == BL_TOM ? 0.24f : b->kind == BL_ORGAN ? 0.20f : 0.0f;       /* (two voices apart: brought back in this much) */
        float x[CHUNK], y[CHUNK];
        mt_svfc_t c, t;
        if (b->e * b->a < 1e-4f && b->at)
            continue;
        t = mt_svf_c(fm_clampf(LID[b->kind] * fm_exp2f(1.4f * cut), 150.0f, 15000.0f), 1.4f);
        switch (b->kind) {
        case BL_TOM: {                           /* a tuned drum: it drops into its note, a puff; pushed until its tail holds, and held */
            const float d = 2.3f * fm_exp2f(1.6f * (ch - 0.45f)), z0 = mt_tanh(0.28f);
            float gc;
            for (i = 0; i < n; i++) {
                float q, s, f = w * (1.0f + 0.16f * v * b->m);
                b->a += (1.0f - b->a) * b->ka;
                b->e *= ke; b->m *= b->km; b->u *= b->ku; b->x *= b->kx;
                b->ns += (mt_randf(&b_rng) - b->ns) * 0.30f;
                up1(&b->ph[0], f * 0.9984f); up1(&b->ph[1], f * 1.0016f); up1(&b->ph[2], 1.51f * f);
                q = 0.20f * b->a * b->u * fm_sin_turns(b->ph[2]) + 0.45f * v * b->ns * b->x;
                s = b->a * b->e;
                x[i] = v * d * (s * fm_sin_turns(b->ph[0]) + q);
                y[i] = v * d * (s * fm_sin_turns(b->ph[1]) + q);
                x[i] = mt_tanh(x[i] + 0.28f) - z0;
                y[i] = mt_tanh(y[i] + 0.28f) - z0;
            }
            for (i = 0, gc = 0.0f; i < n; i++)
                gc = fm_maxf(gc, fm_fabsf(x[i]));
            b->cs = fm_maxf(gc, b->cs * 0.9950f);           /* a compressor, looked at once a run: the front down, the tail up */
            gc = fm_powf(fm_maxf(b->cs, 0.05f), -0.45f);
            if (b->at == 0)
                b->dc = gc;
            for (i = 0; i < n; i++) {
                b->dc += (gc - b->dc) * 0.004f;
                x[i] *= b->gain * b->dc;
                y[i] *= b->gain * b->dc;
            }
            break;
        }
        case BL_SAW:                             /* two saws and a square under them, through a door that shuts at once */
        case BL_BRASS: {                         /* the same, through one that opens and leans back */
            const int br = b->kind == BL_BRASS;
            const float fc = br ? b->f_hz * 1.3f + (900.0f + 2300.0f * v) * (1.0f - b->m) * (0.45f + 0.55f * b->u) : 1.15f * b->f_hz + 4200.0f * v * b->m + 900.0f * b->u;
            c = mt_svf_c(fm_clampf(fc * fm_exp2f(cut + 1.2f * (ch - 0.45f)), 80.0f, 12000.0f), br ? 1.1f : 0.9f);
            t = c;
            t.k = 1.4f;
            t = mt_svf_c(fm_clampf(fc * fm_exp2f(cut + 1.2f * (ch - 0.45f)), 80.0f, 12000.0f), 1.4f);
            for (i = 0; i < n; i++) {
                float s0, s1, q;
                b->a += (1.0f - b->a) * b->ka;
                b->e *= ke; b->m *= b->km; b->u *= b->ku;
                s0 = bl_saw(&b->ph[0], w * 1.0034f);
                s1 = bl_saw(&b->ph[1], w * 0.9966f);
                q = b->ph[2] + 0.5f;
                if (q >= 1.0f) q -= 1.0f;
                q = br ? 0.8f * bl_saw(&b->ph[2], w * 1.0002f) : 0.35f * (bl_saw(&b->ph[2], 0.5f * w) - (2.0f * q - 1.0f - mt_blep(q, 0.5f * w)));
                x[i] = 0.7f * s0 + 0.35f * s1 + q;
                y[i] = 0.35f * s0 + 0.7f * s1 + q;
                s0 = b->a * b->e * g;
                x[i] = mt_svfx(&b->f[2], mt_svfx(&b->f[0], x[i], &c).lp, &t).lp * s0;
                y[i] = mt_svfx(&b->f[3], mt_svfx(&b->f[1], y[i], &c).lp, &t).lp * s0;
                x[i] += 0.30f * mt_sat(1.6f * x[i]);            /* (a little of itself, pushed) */
                y[i] += 0.30f * mt_sat(1.6f * y[i]);
            }
            t = mt_svf_c(11000.0f, 1.4f);
            break;
        }
        case BL_FLUTE:                           /* a sine with a slow edge, a thin shape two octaves up, a breath */
            c = mt_svf_c(2.0f * b->f_hz, 0.5f);
            for (i = 0; i < n; i++) {
                float e, h, q;
                b->a += (1.0f - b->a) * b->ka;
                b->e *= ke; b->m *= b->km;
                up1(&b->ph[0], w); up1(&b->ph[1], 4.004f * w > 0.45f ? 0.0f : 4.004f * w);
                e = b->a * b->e;
                h = b->a * b->m;
                q = (0.16f + 0.40f * ch) * v * h * (fm_sin_turns(b->ph[1]) + 0.45f * tsin(3.0f * b->ph[0]));
                e = e * (fm_sin_turns(b->ph[0]) + 0.16f * tsin(2.0f * b->ph[0]) + 0.24f * tsin(3.0f * b->ph[0])) + 0.22f * h * mt_svfx(&b->f[0], mt_randf(&b_rng), &c).bp;
                e = e + 0.25f * mt_sat(2.2f * e);
                x[i] = g * (e + 1.3f * q);
                y[i] = g * (e + 0.7f * q);
            }
            break;
        case BL_MARIMBA: {                       /* wood: two sines that bend each other for a twentieth of a second */
            for (i = 0; i < n; i++) {
                float ix, p, q, s;
                b->a += (1.0f - b->a) * b->ka;
                b->e *= ke; b->m *= b->km; b->u *= b->ku;
                ix = (1.0f / 6.2832f) * ((1.2f + 2.4f * ch) * v * b->m + 0.75f * b->u);
                up1(&b->ph[0], w * 0.9972f); up1(&b->ph[1], w * 1.0028f); up1(&b->ph[2], 2.0f * w); up1(&b->ph[3], 0.5f * w);
                s = fm_sin_turns(b->ph[2]);
                p = tsin(b->ph[0] + ix * s);
                q = tsin(b->ph[1] + ix * s);
                s = 0.22f * fm_sin_turns(b->ph[3]);
                ix = b->a * b->e * g;
                x[i] = ix * (0.62f * p + 0.38f * q + s);
                y[i] = ix * (0.38f * p + 0.62f * q + s);
                x[i] += 0.25f * mt_sat(2.0f * x[i]);
                y[i] += 0.25f * mt_sat(2.0f * y[i]);
            }
            break;
        }
        case BL_PIANO: {                         /* a tine that barks and goes, over a bar that stays; it leans from side to side */
            const float tr = 0.16f * trem, tn = 14.0f * w < 0.4f ? 0.14f * v * (0.4f + 1.4f * ch) : 0.0f;
            for (i = 0; i < n; i++) {
                float s;
                b->a += (1.0f - b->a) * b->ka;
                b->e *= ke; b->m *= b->km; b->u *= b->ku;
                up1(&b->ph[0], w); up1(&b->ph[1], 1.0007f * w); up1(&b->ph[2], tn > 0.0f ? 14.0f * w : 0.0f);
                s = tsin(b->ph[0] + (1.0f / 6.2832f) * ((0.25f + (0.5f + 1.4f * ch) * v * b->m) * fm_sin_turns(b->ph[1]) + tn * b->u * fm_sin_turns(b->ph[2])));
                s = b->a * b->e * g * s;
                s += 0.25f * mt_sat(1.8f * s);
                x[i] = s * (0.9f + tr);
                y[i] = s * (0.9f - tr);
            }
            break;
        }
        case BL_VIBES: {                         /* metal bars: the note, two octaves over it, a tap; a fan turning */
            const float tr = 0.80f + 0.20f * trem, q4 = 3.98f * w < 0.45f ? 0.30f + 0.4f * ch : 0.0f, q9 = 9.4f * w < 0.45f ? 0.35f : 0.0f;
            for (i = 0; i < n; i++) {
                float s, h;
                b->a += (1.0f - b->a) * b->ka;
                b->e *= ke; b->m *= b->km; b->u *= b->ku;
                up1(&b->ph[0], w); up1(&b->ph[1], q4 > 0.0f ? 3.98f * w : 0.0f); up1(&b->ph[2], q9 > 0.0f ? 9.4f * w - (9.4f * w >= 1.0f ? 1.0f : 0.0f) : 0.0f);
                h = q4 * b->m * fm_sin_turns(b->ph[1]) + q9 * v * b->u * fm_sin_turns(b->ph[2]);
                s = g * b->a * b->e;
                x[i] = s * (tr * fm_sin_turns(b->ph[0]) + 1.2f * h + 0.10f * tsin(2.0f * b->ph[0]));
                y[i] = s * ((1.6f - tr) * fm_sin_turns(b->ph[0]) + 0.8f * h + 0.10f * tsin(2.0f * b->ph[0]));
            }
            break;
        }
        case BL_ORGAN:                           /* drawbars, the third one struck; it stays while it is held */
            for (i = 0; i < n; i++) {
                float s, h;
                b->a += (1.0f - b->a) * b->ka;
                b->e *= ke; b->m *= b->km; b->u *= b->ku;
                up1(&b->ph[0], w); up1(&b->ph[1], 0.5f * w); up1(&b->ph[2], 1.0009f * w);
                h = tsin(3.0f * b->ph[2]);
                s = g * b->a * b->e;
                h = (0.12f + 0.4f * ch) * h + 0.75f * b->m * h + 0.4f * v * b->u * mt_randf(&b_rng);
                x[i] = s * (fm_sin_turns(b->ph[0]) + 0.55f * fm_sin_turns(b->ph[1]) + 0.55f * tsin(2.0f * b->ph[0]) + h);
                y[i] = s * (fm_sin_turns(b->ph[2]) + 0.55f * fm_sin_turns(b->ph[1]) + 0.55f * tsin(2.0f * b->ph[2]) + h);
            }
            break;
        default: {                               /* a string, after Karplus and Strong */
            float *s = ks_mem[k];
            const float damp = 0.32f + 0.45f * ch, loss = b->on ? 0.988f : 0.94f, per = 1.0f / w - (1.0f / damp - 1.0f);
            uint32_t at = b->n;
            for (i = 0; i < n; i++) {
                float p = (float)at - fm_clampf(per, 4.0f, (float)(KS_LEN - 4)), z, q;
                uint32_t j;
                p = p < 0.0f ? p + (float)KS_LEN : p;
                j = (uint32_t)p;
                p -= (float)j;
                z = s[j & (KS_LEN - 1)];
                q = s[(j + 1u) & (KS_LEN - 1)];
                z += (q - z) * p;
                b->ns += damp * (z - b->ns);
                s[at & (KS_LEN - 1)] = loss * b->ns;
                at = (at + 1u) & (KS_LEN - 1);
                b->e *= ke;
                b->a = 1.0f;
                q = 1.2f * mt_sat(4.0f * g * z);
                x[i] = q;
                y[i] = q;
            }
            b->n = at;
            break;
        }
        }
        mt_svf_run_lp(&b->t[0], &t, x, n);
        mt_svf_run_lp(&b->t[1], &t, y, n);
        b->at++;
        for (i = 0; i < n; i++) {
            const float side = wide * (x[i] - y[i]);
            l[i] += x[i] - side;
            r[i] += y[i] + side;
            snd[i] += b->send * (x[i] + y[i]);
            peak = fm_maxf(peak, fm_fabsf(x[i]));
        }
        if (b->e < 1e-4f)
            b->e = 0.0f;
    }
    bl_level += (peak - bl_level) * (peak > bl_level ? 0.18f : 0.0070f);
}

/* ==================================================================== seq === */
/* small metal, far off centre: a click, or a bell where the step says so */
static struct { float a, b, w, w2, e, k, pan; } bz;
COLD static void bz_on(float note, float v, int bell, float pan)
{
    bz.w = mt_mtof(note) * MT_INV_SR;
    bz.w2 = 1.414f * bz.w;
    bz.a = bz.b = 0.0f;
    bz.e = 0.8f * v;
    bz.k = dcy(bell ? 0.142f : 0.0065f);
    bz.pan = pan;
}
static void bz_run(float *l, float *r, int n, float len, float bright)
{
    const float k = len == 1.0f ? bz.k : fm_powf(bz.k, 1.0f / len);
    int i;
    for (i = 0; i < n; i++) {
        float y;
        if (bz.e < 1e-4f) {
            l[i] = r[i] = 0.0f;
            continue;
        }
        y = bz.e * tsin(bz.a + bright * bz.e * fm_sin_turns(bz.b));
        up1(&bz.a, bz.w);
        up1(&bz.b, bz.w2);
        bz.e *= k;
        l[i] = y * (1.0f - bz.pan);
        r[i] = y * (1.0f + bz.pan);
    }
}

/* ================================================================== chord === */
/* four notes struck together. SAWS four saws and a narrow square under each, one door for them all: the hand's; DUB the same, shorter
 * and rounder, for the echo; ORGAN; PIANO; HAZE never sits still: each note two sines bending one another by amounts that drift for bars */
enum { BP_SAWS, BP_DUB, BP_ORGAN, BP_PIANO, BP_HAZE, BP_OWN, BP_NIGHT = BP_OWN, BP_LOW, BP_SWELL, BP_ALL };     /* the last three DUSK's, held: two that stay, one of six saws */
static struct {
    float ph[4][6], w[4], a, e, ke, kr, m, km, v, z, hit, cut, det, res, lfo[4], e_a, e_d, e_s, e_r, send, nudge;
    int on, kind, next, n_hit, note[4], fresh;
    mt_svf_t f[4], h[2];
} bp = {.e_a = 1, .e_d = 1, .e_s = 1, .e_r = 1};
COLD static void bp_on(const int *note, float v, float send)
{
    int i;
    bp.n_hit = bp.a > 0.02f && bp.kind < BP_OWN ? 3 : 0;             /* struck again: a breath of two milliseconds before it */
    if (bp.kind != bp.next) {
        bp.kind = bp.next;
        bp.a = 0.0f;
        bp.n_hit = 0;
    }
    for (i = 0; i < 4; i++)
        bp.note[i] = note[i];
    bp.v = v;
    bp.on = bp.fresh = 1;
    bp.send = send;
}
static void bp_off(void) { bp.on = 0; }
/* open: the door, Hz */
static void bp_run(float *l, float *r, float *snd, int n, float bend, float open)
{
    static const float DT[4] = {-0.07f, 0.06f, -0.13f, 0.12f}, PN[4] = {0.38f, 0.62f, 0.75f, 0.25f};
    static const struct { float a, d, m, r, g; } K[BP_ALL] = {{0.0040f, 30.0f, 0.32f, 0.090f, 0.22f}, {0.0025f, 0.16f, 0.09f, 0.060f, 0.34f}, {0.0050f, 30.0f, 0.10f, 0.060f, 0.24f},
                                                             {0.0020f, 0.80f, 0.35f, 0.110f, 0.34f}, {1.1f, 60.0f, 1.0f, 0.55f, 0.22f},
                                                             {0.25f, 60.0f, 0.4f, 0.80f, 0.25f}, {0.03f, 60.0f, 0.3f, 0.25f, 0.53f}, {0.10f, 60.0f, 0.4f, 0.50f, 0.43f}};
    static mt_ramp_t sl, sr;
    float a1, pb = fm_exp2f(bend * (1.0f / 12.0f)), a0 = bp.a, da;
    int i, j, q;
    if (bp.n_hit > 0) {
        bp.n_hit--;
        a1 = a0 * 0.35f;
    } else {
        if (bp.fresh) {
            bp.fresh = 0;
            for (i = 0; i < 4; i++)
                bp.w[i] = mt_mtof((float)bp.note[i]) * MT_INV_SR;
            bp.e = bp.m = 1.0f;
        }
        bp.e *= fm_powf(dcy(bp.e_s > 0.99f ? K[bp.kind].d * bp.e_d : fm_minf(K[bp.kind].d, 0.06f * fm_exp2f(6.0f * bp.e_s)) * bp.e_d), (float)n);
        bp.m *= fm_powf(dcy(K[bp.kind].m * bp.e_d), (float)n);
        if (bp.on) {
            const float to = bp.e * bp.v, k = 1.0f - fm_powf(1.0f - mt_coef(K[bp.kind].a * bp.e_a, MT_SR), (float)n);
            a1 = a0 + (to - a0) * k;
        } else
            a1 = a0 * fm_powf(dcy(K[bp.kind].r * bp.e_r), (float)n);
    }
    if (a1 < 1e-4f)
        a1 = 0.0f;
    bp.a = a1;
    if (a0 <= 0.0f && a1 <= 0.0f) {
        for (i = 0; i < n; i++)
            l[i] = r[i] = 0.0f;
        return;
    }
    da = (a1 - a0) * (1.0f / (float)n);
    if (bp.kind <= BP_DUB || bp.kind >= BP_OWN) {
        const float sq = bp.kind < BP_OWN ? 0.8f : bp.kind == BP_LOW ? 0.3f : 0.2f;
        const float g = K[bp.kind].g, d2 = 0.4f + 1.5f * bp.det, hz = fm_clampf(open * (1.0f + bp.nudge * bp.v * bp.m) * (bp.kind == BP_DUB ? 0.85f : 1.0f), 60.0f, 14000.0f);
        const mt_svfc_t c = mt_svf_c(hz, 0.62f - 0.4f * bp.res), c2 = mt_svf_c(hz, 1.5f);
        for (j = 0; j < 4; j++) {
            const float w = bp.w[j] * pb;
            for (q = 0; q < 4; q++)
                mt_pad_saw(&sl, &sr, &bp.ph[j][q], w * (1.0f + 0.05777f * DT[q] * d2), g, 0.0f, 1.0f - PN[q], PN[q]);
            if (bp.kind == BP_SWELL) {
                mt_pad_saw(&sl, &sr, &bp.ph[j][4], 1.0033f * w, g, 0.0f, 0.9f, 0.1f);
                mt_pad_saw(&sl, &sr, &bp.ph[j][5], 0.9968f * w, g, 0.0f, 0.1f, 0.9f);
                continue;
            }
            mt_pad_saw(&sl, &sr, &bp.ph[j][4], 0.5f * w, g, 0.0f, sq, sq);                    /* (the square: two saws, one upside down) */
            mt_pad_saw(&sl, &sr, &bp.ph[j][5], 0.5f * w, g, 0.0f, -sq, -sq);
        }
        mt_ramp_out(&sl, l);
        mt_ramp_out(&sr, r);
        mt_svf_run_lp(&bp.f[0], &c, l, n); mt_svf_run_lp(&bp.f[1], &c2, l, n);
        mt_svf_run_lp(&bp.f[2], &c, r, n); mt_svf_run_lp(&bp.f[3], &c2, r, n);
    } else {
        const mt_svfc_t c = mt_svf_c(fm_clampf(open * (bp.kind == BP_HAZE ? 2.2f : 2.8f), 200.0f, 12000.0f), 1.3f);
        const float g = K[bp.kind].g;
        for (i = 0; i < n; i++)
            l[i] = r[i] = 0.0f;
        for (j = 0; j < 4; j++) {
            const float w = bp.w[j] * pb;
            float *p = bp.ph[j], x, y;
            if (bp.kind == BP_ORGAN)
                for (i = 0; i < n; i++) {
                    up1(&p[0], w * 1.0012f); up1(&p[1], w * 0.9988f);
                    x = fm_sin_turns(p[0]) + 0.5f * tsin(2.0f * p[0]);
                    y = fm_sin_turns(p[1]) + 0.5f * tsin(2.0f * p[1]);
                    x += (0.12f + 0.5f * bp.m) * tsin(3.0f * p[1]);
                    l[i] += g * (x + 0.3f * y);
                    r[i] += g * (y + 0.3f * x);
                }
            else if (bp.kind == BP_PIANO)
                for (i = 0; i < n; i++) {
                    up1(&p[0], w); up1(&p[1], 1.0007f * w);
                    x = g * tsin(p[0] + (0.04f + (0.10f + 0.10f * bp.det) * bp.v * bp.m) * fm_sin_turns(p[1]));
                    l[i] += x * (0.7f + 0.2f * (float)j);
                    r[i] += x * (1.3f - 0.2f * (float)j);
                }
            else {
                const float t = up1(&bp.lfo[j], (0.037f + 0.011f * (float)j) * (float)n * MT_INV_SR), ix = 0.16f + 0.13f * fm_sin_turns(t), pan = 0.5f + 0.4f * tsin(1.3f + t + 0.25f * (float)j);
                for (i = 0; i < n; i++) {
                    up1(&p[0], w); up1(&p[1], ((j & 1) ? 1.0f : 2.0f) * w * 1.001f);
                    x = g * tsin(p[0] + ix * fm_sin_turns(p[1]));
                    l[i] += x * (1.6f - 1.2f * pan);
                    r[i] += x * (0.4f + 1.2f * pan);
                }
            }
        }
        mt_svf_run_lp(&bp.f[0], &c, l, n);
        mt_svf_run_lp(&bp.f[2], &c, r, n);
    }
    for (i = 0; i < n; i++, a0 += da) {
        l[i] *= a0;
        r[i] *= a0;
    }
    {
        const mt_svfc_t ch = mt_svf_c(bp.z, 1.4f);
        mt_svf_run_hp(&bp.h[0], &ch, l, n);
        mt_svf_run_hp(&bp.h[1], &ch, r, n);
    }
    for (i = 0; i < n; i++)
        snd[i] = bp.send * (l[i] + r[i]);
}
COLD static void berlin_init(void)
{
    int i, j;
    for (j = 0; j < 4; j++) {
        for (i = 0; i < 5; i++)
            bp.ph[j][i] = 0.5f + 0.5f * mt_randf(&b_rng);
        bp.ph[j][5] = bp.ph[j][4] + 0.46f;
        if (bp.ph[j][5] >= 1.0f)
            bp.ph[j][5] -= 1.0f;
        bp.lfo[j] = 0.25f * (float)j;
    }
    bp.z = 150.0f;
    bp.nudge = 0.8f;
}
COLD static void berlin_quiet(void)                   /* every voice from nothing */
{
    int i;
    for (i = 0; i < 2; i++) {
        bv[i].e = bv[i].a = 0.0f;
        bv[i].at = 1;
        bv[i].on = 0;
    }
    bb.on = bp.on = 0;
    bb.e = bp.a = bz.e = bl_level = 0.0f;
    bcl.t = 0xFFFFFFu;
    shk.e = shk.hold = 0.0f;
}
