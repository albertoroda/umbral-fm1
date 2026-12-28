/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL: a melodic techno groovebox for the FM-1.
 * mt_core.h: the shared DSP parts (oscillators, filters, envelopes, saturation).
 *
 * Device rules kept here: single precision only (float literals, no double), no libm (fastmath.h),
 * no allocation. The same code runs in the host renderer and on the FM-1. */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define MT_SR 44100.0f
#define MT_INV_SR (1.0f / 44100.0f)

/* ------------------------------------------------------------------ random --- */
typedef struct { uint32_t s; } mt_rng_t;
static inline uint32_t mt_rand(mt_rng_t *r)
{
    r->s ^= r->s << 13;
    r->s ^= r->s >> 17;
    r->s ^= r->s << 5;
    return r->s;
}
static inline float mt_randf(mt_rng_t *r) { return (float)(int32_t)mt_rand(r) * (1.0f / 2147483648.0f); }   /* -1..1 */

/* ------------------------------------------------------------------- utils --- */
static inline float mt_mtof(float note) { return 440.0f * fm_exp2f((note - 69.0f) * (1.0f / 12.0f)); }
static inline float mt_lerp(float a, float b, float t) { return a + (b - a) * t; }

/* smooth saturation, tanh-shaped (Pade), 1 at |x| >= 3: the cheap clipper */
static inline float mt_sat(float x)
{
    x = fm_clampf(x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
/* tape-like: soft, slightly asymmetric (even harmonics), unity gain for small signals */
static inline float mt_tape(float x, float drive)
{
    float y = mt_sat(x * drive + 0.06f) - mt_sat(0.06f);
    return y / drive;
}

/* exponential coefficient for a time constant of t seconds at rate sr */
static inline float mt_coef(float t, float sr) { return t <= 0.0f ? 1.0f : 1.0f - fm_expf(-1.0f / (t * sr)); }

/* --------------------------------------------------------------- polyBLEP --- */
static inline float mt_blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

typedef struct { float ph; } mt_osc_t;
static inline float mt_saw(mt_osc_t *o, float dt)
{
    float t = o->ph, y = 2.0f * t - 1.0f - mt_blep(t, dt);
    o->ph += dt;
    if (o->ph >= 1.0f)
        o->ph -= 1.0f;
    return y;
}
static inline float mt_square(mt_osc_t *o, float dt, float pw)
{
    float t = o->ph, t2 = t + 1.0f - pw, y = t < pw ? 1.0f : -1.0f;
    if (t2 >= 1.0f)
        t2 -= 1.0f;
    y += mt_blep(t, dt) - mt_blep(t2, dt);
    o->ph += dt;
    if (o->ph >= 1.0f)
        o->ph -= 1.0f;
    return y;
}
static inline float mt_sine(mt_osc_t *o, float dt)
{
    float y = fm_sin_turns(o->ph);
    o->ph += dt;
    if (o->ph >= 1.0f)
        o->ph -= 1.0f;
    return y;
}

/* ----------------------------------------------------------- one-pole --- */
typedef struct { float z, a; } mt_lp1_t;
static inline void mt_lp1_hz(mt_lp1_t *f, float hz, float sr) { f->a = 1.0f - fm_expf(-FM_TWO_PI * hz / sr); }
static inline float mt_lp1(mt_lp1_t *f, float x) { return f->z += f->a * (x - f->z); }
static inline float mt_hp1(mt_lp1_t *f, float x) { return x - mt_lp1(f, x); }

/* ------------------------------------------ state-variable filter (TPT) --- */
/* 12 dB: Oberheim SEM / OB style. g from mt_svf_g, k = 2 - 2 * res (res 0..~0.98) */
typedef struct { float ic1, ic2; } mt_svf_t;
typedef struct { float lp, bp, hp; } mt_svf_out_t;
static inline float mt_svf_g(float hz, float sr) { return fm_tanf(FM_PI * fm_clampf(hz, 10.0f, 0.45f * sr) / sr); }
static inline mt_svf_out_t mt_svf(mt_svf_t *s, float x, float g, float k)
{
    mt_svf_out_t o;
    float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    float v3 = x - s->ic2, v1 = a1 * s->ic1 + a2 * v3, v2 = s->ic2 + a2 * s->ic1 + a3 * v3;
    s->ic1 = fm_flush(2.0f * v1 - s->ic1);
    s->ic2 = fm_flush(2.0f * v2 - s->ic2);
    o.lp = v2;
    o.bp = v1;
    o.hp = x - k * v1 - v2;
    return o;
}

/* the same filter with its coefficients worked out beforehand: for a cutoff that holds still or moves at a
 * control rate (a tangent and a divide a sample are most of the plain one's cost) */
typedef struct { float a1, a2, a3, k; } mt_svfc_t;
static inline mt_svfc_t mt_svf_c(float hz, float k)
{
    float g = mt_svf_g(hz, MT_SR);
    mt_svfc_t c;
    c.a1 = 1.0f / (1.0f + g * (g + k));
    c.a2 = g * c.a1;
    c.a3 = g * c.a2;
    c.k = k;
    return c;
}
static inline mt_svf_out_t mt_svfx(mt_svf_t *s, float x, const mt_svfc_t *c)
{
    mt_svf_out_t o;
    float v3 = x - s->ic2, v1 = c->a1 * s->ic1 + c->a2 * v3, v2 = s->ic2 + c->a2 * s->ic1 + c->a3 * v3;
    s->ic1 = fm_flush(2.0f * v1 - s->ic1);
    s->ic2 = fm_flush(2.0f * v2 - s->ic2);
    o.lp = v2;
    o.bp = v1;
    o.hp = x - c->k * v1 - v2;
    return o;
}

/* the same over a run, in place, its states in registers: a load and a store a sample instead of five */
static inline void mt_svf_run_lp(mt_svf_t *s, const mt_svfc_t *c, float *x, int n)
{
    float z1 = s->ic1, z2 = s->ic2;
    const float a1 = c->a1, a2 = c->a2, a3 = c->a3;
    int i;
    for (i = 0; i < n; i++) {
        float v3 = x[i] - z2, v1 = a1 * z1 + a2 * v3, v2 = z2 + a2 * z1 + a3 * v3;
        z1 = fm_flush(2.0f * v1 - z1);
        z2 = fm_flush(2.0f * v2 - z2);
        x[i] = v2;
    }
    s->ic1 = z1; s->ic2 = z2;
}
static inline void mt_svf_run_hp(mt_svf_t *s, const mt_svfc_t *c, float *x, int n)
{
    float z1 = s->ic1, z2 = s->ic2;
    const float a1 = c->a1, a2 = c->a2, a3 = c->a3, k = c->k;
    int i;
    for (i = 0; i < n; i++) {
        float in = x[i], v3 = in - z2, v1 = a1 * z1 + a2 * v3, v2 = z2 + a2 * z1 + a3 * v3;
        z1 = fm_flush(2.0f * v1 - z1);
        z2 = fm_flush(2.0f * v2 - z2);
        x[i] = in - k * v1 - v2;
    }
    s->ic1 = z1; s->ic2 = z2;
}

/* tanh read from a table with straight lines between: within 0.00003 of the real one (-90 dB), at a fraction of
 * its cost. mt_tanh_init before the first use. */
#define MT_TANH_N 1024
static float mt_tanh_tab[MT_TANH_N + 2];
static inline void mt_tanh_init(void)
{
    int i;
    for (i = 0; i < MT_TANH_N + 2; i++)
        mt_tanh_tab[i] = fm_tanhf((float)(i - MT_TANH_N / 2) * (1.0f / 64.0f));
}
static inline float mt_tanh(float x)             /* -8..8 */
{
    float a = fm_clampf(x, -7.99f, 7.99f) * 64.0f + (float)(MT_TANH_N / 2), y;
    int32_t i = (int32_t)a;
    y = mt_tanh_tab[i];
    return y + (mt_tanh_tab[i + 1] - y) * (a - (float)i);
}

/* ------------------------------------------------- Moog-style ladder --- */
/* The "improved" virtual analog Moog ladder of Stefano D'Angelo and Vesa Valimaki ("An Improved Virtual Analog
 * Model of the Moog Ladder Filter", ICASSP 2013), after D'Angelo's reference implementation (ISC licence, below),
 * in single precision. Four transistor stages, each with its tanh, integrated with the trapezoid rule; it keeps
 * the real filter's self-oscillation. Run at twice the rate by the caller.
 *
 * The signal (about +-1) goes in at a realistic level against the transistors' thermal voltage (0.15 * drive):
 * drive 1 is clean and round, 2..3 the warmth of a Moog pushed, never a hard clip. The bass the resonance takes
 * away is given back at the output, not the input, so resonance never drives the filter harder. res 0..1.
 *
 *   Copyright 2012 Stefano D'Angelo <zanga.mail@gmail.com>
 *   Permission to use, copy, modify, and/or distribute this software for any purpose with or without fee is
 *   hereby granted, provided that the above copyright notice and this permission notice appear in all copies.
 *   THIS SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE
 *   INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 *   ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE,
 *   DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
 *   CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE. */
#define MT_LADDER_VT 0.312f                      /* the thermal voltage, as in the paper */
typedef struct { float v[4], dv[4], tv[4]; } mt_ladder_t;
static inline float mt_ladder_g(float hz, float sr)   /* the coefficient, with the trapezoid's 1 / (2 sr) */
{
    float c = fm_clampf(hz, 15.0f, 0.42f * sr), x = FM_PI * c / sr;
    return 4.0f * FM_PI * MT_LADDER_VT * c * (1.0f - x) / (1.0f + x) / (2.0f * sr);
}
static inline float mt_ladder(mt_ladder_t *f, float in, float g, float res, float drive)
{
    const float k = 1.0f / (2.0f * MT_LADDER_VT);
    float r = 4.0f * res, lvl = 0.15f * drive, d;
    in *= lvl;
    d = -g * (fm_tanhf((in + r * f->v[3]) * k) + f->tv[0]);
    f->v[0] += d + f->dv[0];
    f->dv[0] = d;
    f->tv[0] = fm_tanhf(f->v[0] * k);
    d = g * (f->tv[0] - f->tv[1]);
    f->v[1] += d + f->dv[1];
    f->dv[1] = d;
    f->tv[1] = fm_tanhf(f->v[1] * k);
    d = g * (f->tv[1] - f->tv[2]);
    f->v[2] += d + f->dv[2];
    f->dv[2] = d;
    f->tv[2] = fm_tanhf(f->v[2] * k);
    d = g * (f->tv[2] - f->tv[3]);
    f->v[3] += d + f->dv[3];
    f->dv[3] = d;
    f->tv[3] = fm_tanhf(f->v[3] * k);
    f->v[3] = fm_flush(f->v[3]);
    return -f->v[3] * (1.0f + 0.5f * r) / lvl;    /* the first stage inverts: put it back */
}

/* ------------------------------------------- 2x halfband decimator --- */
/* 11 taps, symmetric; the centre 0.5 and every other tap 0 */
typedef struct { float a[2], b[6]; } mt_dec2_t;     /* the first of each pair meets only the centre tap, the second all the others */
static inline float mt_dec2(mt_dec2_t *d, float a, float b)
{
    float *h = d->b, c = d->a[1];
    d->a[1] = d->a[0];
    d->a[0] = a;
    h[5] = h[4]; h[4] = h[3]; h[3] = h[2]; h[2] = h[1]; h[1] = h[0]; h[0] = b;
    return 0.5f * c + 0.30245f * (h[2] + h[3]) - 0.0617f * (h[1] + h[4]) + 0.00925f * (h[0] + h[5]);
}

/* ----------------------------------------------------- analog ADSR --- */
typedef struct {
    float v;
    uint8_t stage;                               /* 0 off, 1 attack, 2 decay/sustain, 3 release */
    float ca, cd, cr, s;
} mt_env_t;
static inline void mt_env_set(mt_env_t *e, float a, float d, float s, float r, float sr)
{
    e->ca = mt_coef(a * 0.6f, sr);                /* aiming at 1.4, as an RC charging past the top */
    e->cd = mt_coef(d, sr);
    e->cr = mt_coef(r, sr);
    e->s = s;
}
static inline void mt_env_gate(mt_env_t *e, int on) { e->stage = on ? 1u : (e->stage ? 3u : 0u); }
static inline float mt_env(mt_env_t *e)
{
    switch (e->stage) {
    case 1:
        e->v += (1.4f - e->v) * e->ca;
        if (e->v >= 1.0f) {
            e->v = 1.0f;
            e->stage = 2;
        }
        break;
    case 2: e->v += (e->s - e->v) * e->cd; break;
    case 3:
        e->v += (0.0f - e->v) * e->cr;
        if (e->v < 1e-5f) {
            e->v = 0.0f;
            e->stage = 0;
        }
        break;
    default: break;
    }
    return e->v;
}

/* a simple decaying envelope (drums): v *= k each sample */
typedef struct { float v, k; } mt_dec_t;
static inline void mt_dec_hit(mt_dec_t *e, float level, float t, float sr) { e->v = level; e->k = fm_expf(-1.0f / (t * sr)); }
static inline float mt_dec(mt_dec_t *e) { float v = e->v; e->v = fm_flush(e->v * e->k); return v; }

/* the same walk taken eight samples at a time */
typedef struct { float v, t; mt_rng_t r; } mt_drift_t;
static inline float mt_drift8(mt_drift_t *d, float cents)
{
    d->t += 0.0283f * mt_randf(&d->r);
    d->t = fm_clampf(d->t, -1.0f, 1.0f) * 0.9992f;
    d->v += 0.004f * (d->t - d->v);
    return d->v * cents;
}
/* slow analog drift: a random walk, low-passed, in cents */
static inline float mt_drift(mt_drift_t *d, float cents)
{
    d->t += 0.01f * mt_randf(&d->r);             /* a leaky random walk: wanders over a fraction of a second */
    d->t = fm_clampf(d->t, -1.0f, 1.0f) * 0.9999f;
    d->v += 0.0005f * (d->t - d->v);             /* then smoothed: no audible steps */
    return d->v * cents;
}
