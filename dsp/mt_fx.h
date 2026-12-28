/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL effects: a dark stereo reverb (8-line FDN), a ping-pong delay, the kick rumble, the sidechain, a noise
 * riser and the master bus (glue compressor, tape, limiter).
 * Buffers are float here; on the FM-1 the long ones become int16 in the pool (half the RAM). */
#pragma once
#include "mt_core.h"

/* ------------------------------------------------------- delay line --- */
typedef struct { float *b; uint32_t n, w; } mt_line_t;
static inline void mt_line_put(mt_line_t *l, float x)
{
    l->b[l->w] = x;
    if (++l->w >= l->n)
        l->w = 0;
}
static inline float mt_line_get(const mt_line_t *l, uint32_t d)   /* d samples ago, 1..n */
{
    uint32_t i = l->w + l->n - d;
    return l->b[i >= l->n ? i - l->n : i];
}
static inline float mt_line_getf(const mt_line_t *l, float d)     /* fractional, linear */
{
    uint32_t di = (uint32_t)d;
    float fr = d - (float)di;
    return mt_lerp(mt_line_get(l, di), mt_line_get(l, di + 1u), fr);
}

/* ------------------------------------------------------- allpass --- */
typedef struct { mt_line_t l; float g; } mt_ap_t;
static inline float mt_ap(mt_ap_t *a, float x)
{
    float d = mt_line_get(&a->l, a->l.n), v = x + a->g * d;
    mt_line_put(&a->l, v);
    return d - a->g * v;
}

/* ================================================================ REVERB === */
#define MT_REV_LINES 8
static const uint32_t MT_REV_LEN[MT_REV_LINES] = {1153, 1327, 1559, 1801, 2039, 2287, 2539, 2803};
static const uint32_t MT_REV_AP[4] = {142, 107, 379, 277};
#define MT_REV_PRE 1764u                         /* up to 40 ms of pre-delay */
#define MT_REV_FLOATS (2803u + 2539u + 2287u + 2039u + 1801u + 1559u + 1327u + 1153u + 16u * 8u + 142u + 107u + 379u + 277u + MT_REV_PRE)

typedef struct {
    mt_line_t line[MT_REV_LINES];
    mt_lp1_t damp[MT_REV_LINES];
    mt_ap_t ap[4];
    mt_line_t pre;
    mt_lp1_t in_hp, in_lp;
    float gain[MT_REV_LINES];
    float lfo1, lfo2, m1, m2, d1, d2;
    uint32_t n;
    float decay_s, damp_hz, pre_s;
    float hold;                                  /* 1: what is in it stays (stop feeding it) */
} mt_reverb_t;

static inline void mt_reverb_set(mt_reverb_t *r, float decay_s, float damp_hz, float pre_s)
{
    int i;
    r->decay_s = decay_s;
    r->damp_hz = damp_hz;
    r->pre_s = pre_s;
    for (i = 0; i < MT_REV_LINES; i++) {         /* -60 dB after decay_s, each line by its length */
        r->gain[i] = fm_exp2f(-3.0f * 3.321928f * (float)MT_REV_LEN[i] / (decay_s * MT_SR));
        mt_lp1_hz(&r->damp[i], damp_hz, MT_SR);
    }
    mt_lp1_hz(&r->in_hp, 220.0f, MT_SR);         /* the low end stays dry: a clean mix */
    mt_lp1_hz(&r->in_lp, 7000.0f, MT_SR);
}
static inline void mt_reverb_init(mt_reverb_t *r, float *mem, float decay_s, float damp_hz, float pre_s)
{
    int i;
    for (i = 0; i < MT_REV_LINES; i++) {
        r->line[i].b = mem;
        r->line[i].n = MT_REV_LEN[i] + 16u;
        mem += r->line[i].n;
    }
    for (i = 0; i < 4; i++) {
        r->ap[i].l.b = mem;
        r->ap[i].l.n = MT_REV_AP[i];
        r->ap[i].g = 0.62f;
        mem += MT_REV_AP[i];
    }
    r->pre.b = mem;
    r->pre.n = MT_REV_PRE;
    mt_reverb_set(r, decay_s, damp_hz, pre_s);
}
static inline void mt_reverb_tick(mt_reverb_t *r, float in, float *l, float *rr)
{
    float y[MT_REV_LINES], s = 0.0f, x;
    int i;
    mt_line_put(&r->pre, in);
    x = mt_line_get(&r->pre, (uint32_t)(r->pre_s * MT_SR) + 1u);
    x = mt_lp1(&r->in_lp, mt_hp1(&r->in_hp, x));
    for (i = 0; i < 4; i++)
        x = mt_ap(&r->ap[i], x);
    if ((r->n++ & 63u) == 0) {                   /* two lines move a little: no metal ringing (in straight lines of 64) */
        r->lfo1 += 0.61f * 64.0f * MT_INV_SR;
        r->lfo2 += 0.83f * 64.0f * MT_INV_SR;
        if (r->lfo1 >= 1.0f) r->lfo1 -= 1.0f;
        if (r->lfo2 >= 1.0f) r->lfo2 -= 1.0f;
        r->d1 = (7.0f * fm_sin_turns(r->lfo1) - r->m1) * (1.0f / 64.0f);
        r->d2 = (7.0f * fm_sin_turns(r->lfo2) - r->m2) * (1.0f / 64.0f);
    }
    r->m1 += r->d1;
    r->m2 += r->d2;
    for (i = 0; i < MT_REV_LINES; i++) {
        float d = i == 0 ? mt_line_getf(&r->line[0], (float)MT_REV_LEN[0] + r->m1) :
                  i == 5 ? mt_line_getf(&r->line[5], (float)MT_REV_LEN[5] + r->m2) : mt_line_get(&r->line[i], MT_REV_LEN[i]);
        y[i] = mt_lp1(&r->damp[i], d) * r->gain[i];
        if (r->hold > 0.0f)
            y[i] += r->hold * (d - y[i]);
        s += y[i];
    }
    s *= 2.0f / (float)MT_REV_LINES;             /* Householder: lossless mixing of the lines */
    for (i = 0; i < MT_REV_LINES; i++)
        mt_line_put(&r->line[i], fm_flush(y[i] - s + ((i & 1) ? -x : x)));
    *l = 0.4f * (y[0] - y[2] + y[4] - y[6]);
    *rr = 0.4f * (y[1] - y[3] + y[5] - y[7]);
}

/* mt_reverb_tick a run at a time, in two parts, bit for bit the same sound. Its pre-delay is longer than an audio
 * block, so what comes out of a block was all put in before it: mt_reverb_run (n a multiple of MT_REV_RUN, at most
 * pre_s) can play a block's tail before, or beside, the sound that will feed it; mt_reverb_feed puts that in, after.
 * Every line is longer than a run as well: each is read for the whole run, then the next. */
#define MT_REV_RUN 32
static inline void mt_reverb_feed(mt_reverb_t *r, float in) { mt_line_put(&r->pre, in); }
static inline void mt_reverb_run(mt_reverb_t *r, float *l, float *rr, int n)
{
    static float y[MT_REV_LINES][MT_REV_RUN], x[MT_REV_RUN], s[MT_REV_RUN];
    uint32_t at = r->pre.w + r->pre.n - (uint32_t)(r->pre_s * MT_SR);        /* (the put comes later here) */
    int i, j, q;
    if (at >= r->pre.n)
        at -= r->pre.n;
    for (j = 0; j < n; j += MT_REV_RUN, l += MT_REV_RUN, rr += MT_REV_RUN) {
        for (q = 0; q < MT_REV_RUN; q++) {
            x[q] = mt_lp1(&r->in_lp, mt_hp1(&r->in_hp, r->pre.b[at]));
            if (++at >= r->pre.n)
                at = 0;
            s[q] = 0.0f;
        }
        for (i = 0; i < 4; i++) {
            float *b = r->ap[i].l.b;
            const float g = r->ap[i].g;
            uint32_t w = r->ap[i].l.w, len = r->ap[i].l.n;
            for (q = 0; q < MT_REV_RUN; q++) {
                float d = b[w], v = x[q] + g * d;
                b[w] = v;
                if (++w >= len)
                    w = 0;
                x[q] = d - g * v;
            }
            r->ap[i].l.w = w;
        }
        if ((r->n & 63u) == 0) {
            r->lfo1 += 0.61f * 64.0f * MT_INV_SR;
            r->lfo2 += 0.83f * 64.0f * MT_INV_SR;
            if (r->lfo1 >= 1.0f) r->lfo1 -= 1.0f;
            if (r->lfo2 >= 1.0f) r->lfo2 -= 1.0f;
            r->d1 = (7.0f * fm_sin_turns(r->lfo1) - r->m1) * (1.0f / 64.0f);
            r->d2 = (7.0f * fm_sin_turns(r->lfo2) - r->m2) * (1.0f / 64.0f);
        }
        r->n += MT_REV_RUN;
        for (i = 0; i < MT_REV_LINES; i++) {
            mt_line_t t = r->line[i];
            const float a = r->damp[i].a, g = r->gain[i], hold = r->hold;
            float z = r->damp[i].z, *o = y[i];
            if (i == 0 || i == 5) {
                float m = i ? r->m2 : r->m1;
                const float dm = i ? r->d2 : r->d1;
                for (q = 0; q < MT_REV_RUN; q++) {
                    m += dm;
                    o[q] = mt_line_getf(&t, (float)MT_REV_LEN[i] + m);
                    if (++t.w >= t.n)
                        t.w = 0;
                }
                if (i) r->m2 = m; else r->m1 = m;
            } else {
                uint32_t w = t.w + t.n - MT_REV_LEN[i];
                if (w >= t.n)
                    w -= t.n;
                for (q = 0; q < MT_REV_RUN; q++) {
                    o[q] = t.b[w];
                    if (++w >= t.n)
                        w = 0;
                }
            }
            if (hold > 0.0f)
                for (q = 0; q < MT_REV_RUN; q++) {
                    float d = o[q], v;
                    z += a * (d - z);
                    v = z * g;
                    v += hold * (d - v);
                    o[q] = v;
                    s[q] += v;
                }
            else
                for (q = 0; q < MT_REV_RUN; q++) {
                    float v;
                    z += a * (o[q] - z);
                    v = z * g;
                    o[q] = v;
                    s[q] += v;
                }
            r->damp[i].z = z;
        }
        for (q = 0; q < MT_REV_RUN; q++)
            s[q] *= 2.0f / (float)MT_REV_LINES;
        for (i = 0; i < MT_REV_LINES; i++) {
            float *b = r->line[i].b, *o = y[i];
            uint32_t w = r->line[i].w, len = r->line[i].n;
            for (q = 0; q < MT_REV_RUN; q++) {
                b[w] = fm_flush(o[q] - s[q] + ((i & 1) ? -x[q] : x[q]));
                if (++w >= len)
                    w = 0;
            }
            r->line[i].w = w;
        }
        for (q = 0; q < MT_REV_RUN; q++) {
            l[q] = 0.4f * (y[0][q] - y[2][q] + y[4][q] - y[6][q]);
            rr[q] = 0.4f * (y[1][q] - y[3][q] + y[5][q] - y[7][q]);
        }
    }
}

/* ============================================================= PING-PONG === */
#define MT_DLY_MAX 22050u                        /* 0.5 s a side */
typedef struct {
    mt_line_t l, r;
    mt_lp1_t lp_l, lp_r, hp_l, hp_r;
    float time, feedback;                        /* time in samples (smoothed) */
    float target;
} mt_delay_t;

static inline void mt_delay_init(mt_delay_t *d, float *mem, float time_s, float feedback, float lp_hz, float hp_hz)
{
    d->l.b = mem;
    d->l.n = MT_DLY_MAX;
    d->r.b = mem + MT_DLY_MAX;
    d->r.n = MT_DLY_MAX;
    d->time = d->target = fm_clampf(time_s * MT_SR, 2.0f, (float)MT_DLY_MAX - 2.0f);
    d->feedback = feedback;
    mt_lp1_hz(&d->lp_l, lp_hz, MT_SR);
    mt_lp1_hz(&d->lp_r, lp_hz, MT_SR);
    mt_lp1_hz(&d->hp_l, hp_hz, MT_SR);
    mt_lp1_hz(&d->hp_r, hp_hz, MT_SR);
}
static inline void mt_delay_tick(mt_delay_t *d, float in, float *ol, float *or_)
{
    float dl, dr;
    d->time += (d->target - d->time) * 0.0002f;
    dl = mt_line_getf(&d->l, d->time);
    dr = mt_line_getf(&d->r, d->time);
    /* the repeats darken, thin and saturate a little, as a tape echo's do */
    mt_line_put(&d->l, fm_flush(in + d->feedback * mt_sat(mt_lp1(&d->lp_l, mt_hp1(&d->hp_l, dr)))));
    mt_line_put(&d->r, fm_flush(d->feedback * mt_sat(mt_lp1(&d->lp_r, mt_hp1(&d->hp_r, dl)))));
    *ol = dl;
    *or_ = dr;
}

/* ================================================================ RUMBLE === */
/* The melodic techno low end: the kick into a dark reverb of its own, driven, low-passed, and ducked hard by
 * the next kick, so it rolls between the hits. Mono. */
#define MT_RUM_FLOATS (557u + 743u + 1031u + 1291u)
static const uint32_t MT_RUM_LEN[4] = {557, 743, 1031, 1291};
typedef struct {
    mt_line_t line[4];
    mt_lp1_t damp[4];
    float gain[4];
    mt_svf_t lp, lp2, hp;
    mt_svfc_t c1, c2, c3;
    float drive, tone_hz;
} mt_rumble_t;

static inline void mt_rumble_init(mt_rumble_t *r, float *mem, float decay_s, float tone_hz, float drive)
{
    int i;
    for (i = 0; i < 4; i++) {
        r->line[i].b = mem;
        r->line[i].n = MT_RUM_LEN[i];
        mem += MT_RUM_LEN[i];
        r->gain[i] = fm_exp2f(-3.0f * 3.321928f * (float)MT_RUM_LEN[i] / (decay_s * MT_SR));
        mt_lp1_hz(&r->damp[i], 900.0f, MT_SR);
    }
    r->tone_hz = tone_hz;
    r->c1 = mt_svf_c(tone_hz, 1.1f);
    r->c2 = mt_svf_c(tone_hz, 1.4f);
    r->c3 = mt_svf_c(32.0f, 1.4f);
    r->drive = drive;
}
static inline float mt_rumble_tick(mt_rumble_t *r, float in)
{
    float y[4], s;
    int i;
    for (i = 0; i < 4; i++)
        y[i] = mt_lp1(&r->damp[i], mt_line_get(&r->line[i], r->line[i].n)) * r->gain[i];
    s = 0.5f * (y[0] + y[1] + y[2] + y[3]);
    for (i = 0; i < 4; i++)
        mt_line_put(&r->line[i], fm_flush(y[i] - s + in));
    s = mt_sat(r->drive * (y[0] + y[1] + y[2] + y[3])) / r->drive;
    s = mt_svfx(&r->lp, s, &r->c1).lp;
    s = mt_svfx(&r->lp2, s, &r->c2).lp;   /* 24 dB in all: only the boom is left */
    return mt_svfx(&r->hp, s, &r->c3).hp;
}

/* the same, n samples (at most MT_REV_RUN) at a time: the lines are far longer than that. k scales what goes in */
static inline void mt_rumble_run(mt_rumble_t *r, const float *in, float k, float *out, int n)
{
    static float y[4][MT_REV_RUN];
    float sum;
    int i, q;
    for (i = 0; i < 4; i++) {
        const float *b = r->line[i].b, a = r->damp[i].a, g = r->gain[i];
        uint32_t w = r->line[i].w, len = r->line[i].n;
        float z = r->damp[i].z;
        for (q = 0; q < n; q++) {
            z += a * (b[w] - z);
            y[i][q] = z * g;
            if (++w >= len)
                w = 0;
        }
        r->damp[i].z = z;
    }
    for (q = 0; q < n; q++) {
        sum = y[0][q] + y[1][q] + y[2][q] + y[3][q];
        out[q] = 0.5f * sum;
    }
    for (i = 0; i < 4; i++) {
        float *b = r->line[i].b;
        uint32_t w = r->line[i].w, len = r->line[i].n;
        for (q = 0; q < n; q++) {
            b[w] = fm_flush(y[i][q] - out[q] + in[q] * k);
            if (++w >= len)
                w = 0;
        }
        r->line[i].w = w;
    }
    for (q = 0; q < n; q++) {
        sum = y[0][q] + y[1][q] + y[2][q] + y[3][q];
        out[q] = mt_sat(r->drive * sum) / r->drive;
    }
    mt_svf_run_lp(&r->lp, &r->c1, out, n);
    mt_svf_run_lp(&r->lp2, &r->c2, out, n);      /* 24 dB in all: only the boom is left */
    mt_svf_run_hp(&r->hp, &r->c3, out, n);
}

/* ============================================================= SIDECHAIN === */
/* One envelope every layer reads: the kick sets it, it falls back over release_s with an analog curve */
typedef struct { float e, s, rel, att; } mt_duck_t;
static inline void mt_duck_init(mt_duck_t *d, float release_s) { d->rel = mt_coef(release_s, MT_SR); d->att = mt_coef(0.0015f, MT_SR); }
static inline void mt_duck_hit(mt_duck_t *d) { d->e = 1.0f; }
static inline float mt_duck_tick(mt_duck_t *d)   /* 0 no ducking .. 1 full */
{
    d->e += (0.0f - d->e) * d->rel;
    d->s += (d->e - d->s) * d->att;             /* no click when it starts */
    return d->s;
}
static inline float mt_duck_gain(float duck, float depth) { return 1.0f - depth * duck * duck * (3.0f - 2.0f * duck); }

/* ================================================================= RISER === */
typedef struct { mt_svf_t f; mt_rng_t r; mt_svfc_t c; uint32_t n; } mt_riser_t;
static inline float mt_riser_tick(mt_riser_t *z, float pos)   /* pos 0..1 through the build, 0 silent */
{
    if (!z->r.s)
        z->r.s = 0x515Eu;
    if (pos <= 0.0f)
        return 0.0f;
    if ((z->n++ & 31u) == 0)
        z->c = mt_svf_c(250.0f * fm_exp2f(5.2f * pos), 0.5f);
    return mt_svfx(&z->f, mt_randf(&z->r), &z->c).bp * pos * pos * 0.9f;
}

/* ============================================================ MASTER BUS === */
typedef struct {
    float env, gain;
    float thr, ratio, att, rel, makeup, tape;
    mt_lp1_t dc_l, dc_r;                         /* the tape's asymmetry makes a little DC: taken out */
} mt_bus_t;
static inline void mt_bus_init(mt_bus_t *b, float thr_db, float ratio, float makeup_db, float tape)
{
    b->thr = fm_db2lin(thr_db);
    b->ratio = ratio;
    b->att = mt_coef(0.010f, MT_SR);
    b->rel = mt_coef(0.150f, MT_SR);
    b->makeup = fm_db2lin(makeup_db);
    b->tape = tape;
    b->gain = 1.0f;
    mt_lp1_hz(&b->dc_l, 8.0f, MT_SR);
    mt_lp1_hz(&b->dc_r, 8.0f, MT_SR);
}
static inline void mt_bus_tick(mt_bus_t *b, float *l, float *r)
{
    float pk = fm_maxf(fm_fabsf(*l), fm_fabsf(*r)), want;
    b->env += (pk - b->env) * (pk > b->env ? b->att : b->rel);
    want = b->env > b->thr ? fm_powf(b->thr / b->env, 1.0f - 1.0f / b->ratio) : 1.0f;
    b->gain += (want - b->gain) * 0.01f;
    *l = mt_hp1(&b->dc_l, mt_tape(*l * b->gain * b->makeup, b->tape));
    *r = mt_hp1(&b->dc_r, mt_tape(*r * b->gain * b->makeup, b->tape));
    *l = 0.97f * mt_sat(*l * (1.0f / 0.97f));     /* the ceiling: soft, never past -0.3 dB */
    *r = 0.97f * mt_sat(*r * (1.0f / 0.97f));
}
