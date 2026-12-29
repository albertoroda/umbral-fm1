/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL: the four effect slots' audio: what is put in the path of a layer or of the whole mix. (Those that only play the
 * desk that is there, the echo, the reverb, the kick's absence, the roll, the noise, live in engine.c.) A slot costs
 * nothing until it is on, comes in and leaves in 17 ms, and never touches a sample while it is off. */
#pragma once
#include "engine.h"
#include "../dsp/mt_core.h"

#define TAPE_N 20000u
static int16_t tape_mem[TAPE_N][2] POOL;

typedef struct {
    int type, where, on;
    float m0, m1;                                /* how much of it: at the block's start, at its end */
    float amt, a, b;
    mt_svf_t f[6];                               /* filter: two in a row a side, one for each send */
    mt_svfc_t c1, c2;
    int hp;
    float pos;                                   /* filter: how far it has closed; phaser: where its sweep is */
    float ap[2][6], ac[2], fb[2];
    float hold[4], hn;                           /* crusher */
    float g;                                     /* gate */
    float t, rp, sp, dsp;                        /* tape: samples since it was stopped, the reading place, its speed */
    uint32_t w;
} fxs_t;
static fxs_t fxs[NSLOTS];
static float gpos, gstep;                        /* the song's place in sixteenths at this block's start, and a sample's worth */

static const uint16_t GATES[5] = {0x5555, 0xFFFF, 0xB6B6, 0x4949, 0xCCCC};      /* 1/8, 1/16, trance, three-three-two, off the beat */

static int fx_insert(int t) { return t == FX_FILTER || t == FX_GATE || t == FX_PHASER || t == FX_CRUSH || t == FX_TAPE; }

/* every 32 samples: what moves slower than the sound */
static void fxs_aim(fxs_t *s)
{
    float x, hz;
    int i;
    switch (s->type) {
    case FX_FILTER:
        s->pos += (s->amt - s->pos) * 0.009f;    /* it closes, it does not jump: 80 ms */
        hz = s->hp ? 20.0f * fm_exp2f(7.0f * s->pos) : 18000.0f * fm_exp2f(-6.8f * s->pos);
        s->c1 = mt_svf_c(hz, 1.85f);
        s->c2 = mt_svf_c(hz, 0.77f - 0.52f * s->b);
        break;
    case FX_PHASER:
        s->pos += 32.0f * MT_INV_SR * 0.05f * fm_exp2f(5.6f * s->a);
        if (s->pos >= 1.0f) s->pos -= 1.0f;
        for (i = 0; i < 2; i++) {
            x = mt_svf_g(900.0f * fm_exp2f(1.9f * fm_sin_turns(s->pos + (i ? 0.25f : 0.0f))), MT_SR);
            s->ac[i] = (1.0f - x) / (1.0f + x);
        }
        break;
    case FX_TAPE: {
        float c = 0.6f + 1.8f * s->a, len = fm_minf((0.15f + 0.75f * s->amt) * MT_SR, (float)(TAPE_N - 64u) * (c + 1.0f) / c), to;
        s->t += 32.0f;
        x = s->t / len;
        to = x >= 1.0f ? 0.0f : 1.0f - fm_exp2f(c * fm_log2f(x));
        s->dsp = (to - s->sp) * (1.0f / 32.0f);
        break; }
    default: break;
    }
}

/* 32 samples, both sides and (a layer's) two sends, in place; c the chunk in the block. Each effect works its own loop
 * with what it remembers at hand; how much of it (m) moves in a straight line across the block. */
#define EACH for (i = 0; i < 32; i++, m += dm)
#define MIX(o, v) o += ((v) - o) * m
static inline void svf_run(mt_svf_t *f, const mt_svfc_t *q, const float *in, float *out, int hp)
{
    float s1 = f->ic1, s2 = f->ic2, a1 = q->a1, a2 = q->a2, a3 = q->a3, k = q->k;
    int i;
    for (i = 0; i < 32; i++) {
        float x = in[i], v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;
        out[i] = hp ? x - k * v1 - v2 : v2;
    }
    f->ic1 = fm_flush(s1);
    f->ic2 = fm_flush(s2);
}
static void fxs_run(fxs_t *s, float *l, float *r, float *sr, float *sd, int c)
{
    static float t[32];
    float *ch[4] = {l, r, sr, sd}, dm = (s->m1 - s->m0) * (1.0f / 256.0f), m0 = s->m0 + dm * (float)(32 * c), m = m0, k, q;
    int i, j, n, nch = sr ? 4 : 2;
    switch (s->type) {
    case FX_FILTER:
        for (n = 0; n < nch; n++) {
            float *o = ch[n];
            svf_run(&s->f[n < 2 ? 2 * n : n + 2], &s->c1, o, t, s->hp);
            if (n < 2)
                svf_run(&s->f[2 * n + 1], &s->c2, t, t, s->hp);
            m = m0;
            EACH MIX(o[i], t[i]);
        }
        break;
    case FX_GATE: {
        float g = s->g, at = gpos + gstep * (float)(32 * c), len = 0.2f + 0.8f * s->b, lo = 1.0f - s->amt;
        uint32_t pat = GATES[(int)(s->a * 4.99f)];
        EACH {
            n = (int)at;
            g += (((pat >> (n & 15) & 1u) && at - (float)n < len ? 1.0f : lo) - g) * 0.012f;        /* 2 ms: an edge, not a click */
            at += gstep;
            q = 1.0f + (g - 1.0f) * m;
            l[i] *= q;
            r[i] *= q;
            if (nch == 4) {
                sr[i] *= q;
                sd[i] *= q;
            }
        }
        s->g = g;
        break; }
    case FX_PHASER:
        for (n = 0; n < 2; n++) {
            float *o = ch[n], *ap = s->ap[n], fb = s->fb[n], kf = 0.7f * s->b, dry = -0.45f * s->amt, wet = 0.55f * s->amt;
            k = s->ac[n];
            m = m0;
            EACH {
                float z = o[i] + kf * fb;
                for (j = 0; j < 6; j++) {
                    q = ap[j] - k * z;
                    ap[j] = z + k * q;
                    z = q;
                }
                fb = z;
                o[i] += (o[i] * dry + z * wet) * m;
            }
            for (j = 0; j < 6; j++)
                ap[j] = fm_flush(ap[j]);
            s->fb[n] = fm_flush(fb);
        }
        break;
    case FX_CRUSH: {
        float per = 1.0f + 23.0f * s->amt * s->amt, iq;
        q = fm_exp2f(12.0f - 8.0f * s->a - 2.0f * fm_maxf(0.0f, s->a - 0.4f) * (1.0f / 0.6f));      /* (from twelve bits to two) */
        iq = 1.0f / q;
        for (n = 0; n < nch; n++) {
            float *o = ch[n], h = s->hold[n], hn = s->hn;
            m = m0 * (0.25f + 0.75f * s->b);
            k = dm * (0.25f + 0.75f * s->b);
            for (i = 0; i < 32; i++, m += k) {
                if ((hn -= 1.0f) <= 0.0f) {
                    float x = fm_clampf(o[i], -8.0f, 8.0f) * q;
                    hn += per;
                    h = (float)(int32_t)(x + (x < 0.0f ? -0.5f : 0.5f)) * iq;
                }
                MIX(o[i], h);
            }
            s->hold[n] = h;
            if (n == nch - 1)
                s->hn = hn;
        }
        break; }
    case FX_TAPE:
        EACH {
            uint32_t p = (uint32_t)s->rp, p1;
            if (s->w < TAPE_N) {
                tape_mem[s->w][0] = (int16_t)fm_clampf(l[i] * 8000.0f, -32000.0f, 32000.0f);
                tape_mem[s->w][1] = (int16_t)fm_clampf(r[i] * 8000.0f, -32000.0f, 32000.0f);
                s->w++;
            }
            p = p < s->w ? p : s->w - 1u;
            p1 = p + 1u < s->w ? p + 1u : p;
            k = s->rp - (float)p;
            q = fm_minf(1.0f, 6.0f * s->sp) * (1.0f / 8000.0f);    /* the last turns fade: a head at rest is silent */
            MIX(l[i], ((float)tape_mem[p][0] * (1.0f - k) + (float)tape_mem[p1][0] * k) * q);
            MIX(r[i], ((float)tape_mem[p][1] * (1.0f - k) + (float)tape_mem[p1][1] * k) * q);
            if (nch == 4) {
                MIX(sr[i], sr[i] * s->sp);
                MIX(sd[i], sd[i] * s->sp);
            }
            s->sp = fm_maxf(0.0f, s->sp + s->dsp);
            s->rp = fm_minf(s->rp + s->sp, (float)(TAPE_N - 1u));
        }
        break;
    default: break;
    }
}
#undef EACH
#undef MIX

/* once a block: who is on, who comes and goes */
static void fxs_block(void)
{
    int i;
    for (i = 0; i < NSLOTS; i++) {
        fxs_t *s = &fxs[i];
        int want = ctl.fx_on[i], type = ctl.fx[i].type, where = ctl.fx[i].where;
        s->m0 = s->m1;
        if (s->type != type || s->where != where) {     /* another one: the old leaves first */
            if (s->m1 > 0.0f)
                want = 0;
            else {
                s->type = type;
                s->where = where;
                s->on = 0;
            }
        }
        if (want && !s->on && s->m1 > 0.0f && s->type == FX_TAPE)
            want = 0;                            /* (let it leave before it starts again) */
        if (want && !s->on && s->m1 <= 0.0f) {
            fxs_t z = {.type = s->type, .where = s->where, .g = 1.0f, .sp = 1.0f};
            *s = z;
        }
        s->on = want;
        s->m1 = fm_clampf(s->m1 + (want ? 0.34f : -0.34f), 0.0f, 1.0f);
        if (s->type == type) {
            s->amt = ctl.fx[i].amt;
            s->a = ctl.fx[i].a;
            s->b = ctl.fx[i].b;
            if (s->type == FX_FILTER && s->hp != (s->a >= 0.5f)) {
                s->hp = s->a >= 0.5f;
                s->pos = 0.0f;
            }
        }
    }
}
