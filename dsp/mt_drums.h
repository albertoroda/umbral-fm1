/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL drums, all synthesized: a tuned 909-style kick, a clap, modal hats, DR-2-style tonal toms. */
#pragma once
#include "mt_core.h"

/* =================================================================== KICK === */
typedef struct {
    float f_end;                                 /* the body's pitch, Hz: tune it to the key (A = 55, G = 49) */
    float f_start;                               /* where the sweep starts, Hz */
    float sweep_s;                               /* the sweep's time constant */
    float decay_s;                               /* the body's decay */
    float snap_hz;                               /* a 4 ms drop on top of the sweep: the knock of the attack */
    float click;                                 /* the attack's noise */
    float drive;                                 /* saturation: 1 clean, 2-4 warm */
    float hold_s;                                /* the body stays at full level this long, then decays: weight */
    float knock, knock_hz;                       /* a 9 ms sine falling to knock_hz: presence without noise */
    float lp_hz;                                 /* rounds the top off after the drive; 0 off */
} mt_kick_patch_t;

typedef struct {
    mt_kick_patch_t p;
    mt_osc_t o;
    mt_dec_t pe, pf, ae, ce, ke;
    mt_osc_t ko;
    uint32_t hold;
    mt_svf_t cf, lp;
    mt_svfc_t cc, cl;                            /* worked out at the hit */
    float level;
    mt_rng_t r;
    float vel;
} mt_kick_t;

/* Punch, 0..1: between a round kick and a hard one. Heard from the next hit. */
static inline void mt_kick_punch(mt_kick_t *k, const mt_kick_patch_t *lo, const mt_kick_patch_t *hi, float x)
{
    k->p.f_end = mt_lerp(lo->f_end, hi->f_end, x);
    k->p.f_start = mt_lerp(lo->f_start, hi->f_start, x);
    k->p.sweep_s = mt_lerp(lo->sweep_s, hi->sweep_s, x);
    k->p.decay_s = mt_lerp(lo->decay_s, hi->decay_s, x);
    k->p.snap_hz = mt_lerp(lo->snap_hz, hi->snap_hz, x);
    k->p.click = mt_lerp(lo->click, hi->click, x);
    k->p.drive = mt_lerp(lo->drive, hi->drive, x);
    k->p.hold_s = mt_lerp(lo->hold_s, hi->hold_s, x);
    k->p.knock = mt_lerp(lo->knock, hi->knock, x);
    k->p.knock_hz = mt_lerp(lo->knock_hz, hi->knock_hz, x);
    k->p.lp_hz = mt_lerp(lo->lp_hz, hi->lp_hz, x);
}

static inline void mt_kick_hit(mt_kick_t *k, float vel)
{
    k->o.ph = 0.0f;
    k->vel = vel;
    mt_dec_hit(&k->pe, 1.0f, k->p.sweep_s, MT_SR);
    mt_dec_hit(&k->pf, 1.0f, 0.004f, MT_SR);
    mt_dec_hit(&k->ae, 1.0f, k->p.decay_s, MT_SR);
    mt_dec_hit(&k->ce, 1.0f, 0.0018f, MT_SR);
    mt_dec_hit(&k->ke, 1.0f, 0.009f, MT_SR);
    k->ko.ph = 0.0f;
    k->hold = (uint32_t)(k->p.hold_s * MT_SR);
    k->cc = mt_svf_c(3200.0f, 1.2f);
    k->cl = mt_svf_c(k->p.lp_hz, 1.4f);
    k->level = 1.0f / mt_sat(k->p.drive);
    if (!k->r.s)
        k->r.s = 0xC0FFEEu;
}
static inline float mt_kick_tick(mt_kick_t *k)
{
    const mt_kick_patch_t *p = &k->p;
    float pe = mt_dec(&k->pe), pf = mt_dec(&k->pf), ae = k->hold ? 1.0f : mt_dec(&k->ae), ce = mt_dec(&k->ce), f, body, click;
    if (k->hold)
        k->hold--;
    if (ae < 1e-4f)
        return 0.0f;
    f = p->f_end + (p->f_start - p->f_end) * pe + p->snap_hz * pf;
    body = mt_sine(&k->o, f * MT_INV_SR);
    body *= ae * (2.0f - ae);                    /* a fuller shoulder than a bare exponential */
    click = ce > 1e-5f ? mt_svfx(&k->cf, mt_randf(&k->r), &k->cc).bp * ce * p->click : 0.0f;
    if (p->knock > 0.0f) {
        float ke = mt_dec(&k->ke);
        click += p->knock * ke * mt_sine(&k->ko, p->knock_hz * (1.0f + 2.0f * ke) * MT_INV_SR);
    }
    body = mt_sat(p->drive * (body + click)) * k->level;
    if (p->lp_hz > 0.0f)
        body = mt_svfx(&k->lp, body, &k->cl).lp;
    return k->vel * body;
}

/* mt_kick_tick over a run (n at most MT_KICK_RUN), a part at a time */
#define MT_KICK_RUN 32
static inline void mt_kick_run(mt_kick_t *k, float *out, int n)
{
    static float e[MT_KICK_RUN], ck[MT_KICK_RUN];
    const mt_kick_patch_t *p = &k->p;
    int i, m;
    {                                            /* the envelopes: the pitch, then the level */
        const float f0 = p->f_end, f1 = p->f_start - p->f_end, f2 = p->snap_hz, ka = k->pe.k, kb = k->pf.k, kc = k->ae.k;
        float a = k->pe.v, b = k->pf.v, c = k->ae.v;
        uint32_t hold = k->hold;
        for (m = 0; m < n; m++) {
            float ae = 1.0f;
            if (hold)
                hold--;
            else {
                ae = c;
                c = fm_flush(c * kc);
            }
            if (ae < 1e-4f)
                break;
            out[m] = (f0 + f1 * a + f2 * b) * MT_INV_SR;
            e[m] = ae * (2.0f - ae);             /* a fuller shoulder than a bare exponential */
            a = fm_flush(a * ka);
            b = fm_flush(b * kb);
        }
        k->pe.v = a; k->pf.v = b; k->ae.v = c; k->hold = hold;
    }
    for (i = m; i < n; i++)
        out[i] = 0.0f;
    if (!m)
        return;
    {
        mt_osc_t o = k->o;
        for (i = 0; i < m; i++)
            out[i] = mt_sine(&o, out[i]) * e[i];
        k->o = o;
    }
    {                                            /* the attack */
        const float kc = k->ce.k, lv = p->click;
        float c = k->ce.v;
        for (i = 0; i < m; i++) {
            ck[i] = c > 1e-5f ? mt_svfx(&k->cf, mt_randf(&k->r), &k->cc).bp * c * lv : 0.0f;
            c = fm_flush(c * kc);
        }
        k->ce.v = c;
    }
    if (p->knock > 0.0f && k->ke.v > 0.0f) {
        const float kk = k->ke.k, lv = p->knock, hz = p->knock_hz;
        mt_osc_t o = k->ko;
        float c = k->ke.v;
        for (i = 0; i < m; i++) {
            ck[i] += lv * c * mt_sine(&o, hz * (1.0f + 2.0f * c) * MT_INV_SR);
            c = fm_flush(c * kk);
        }
        k->ko = o;
        k->ke.v = c;
    }
    {
        const float d = p->drive, lv = k->level;
        for (i = 0; i < m; i++)
            out[i] = mt_sat(d * (out[i] + ck[i])) * lv;
    }
    if (p->lp_hz > 0.0f)
        mt_svf_run_lp(&k->lp, &k->cl, out, m);
    for (i = 0; i < m; i++)
        out[i] = k->vel * out[i];
}

/* =================================================================== CLAP === */
typedef struct {
    mt_dec_t e;
    mt_svf_t bp, hp;
    mt_svfc_t cb, ch;
    mt_rng_t r;
    uint32_t t;
    float vel, tone_hz, tail_s;
} mt_clap_t;

static inline void mt_clap_hit(mt_clap_t *c, float vel)
{
    c->t = 0;
    c->vel = vel;
    c->cb = mt_svf_c(c->tone_hz, 0.7f);
    c->ch = mt_svf_c(500.0f, 1.4f);
    if (!c->r.s)
        c->r.s = 0xBADC0DEu;
    mt_dec_hit(&c->e, 1.0f, 0.0028f, MT_SR);
}
static inline float mt_clap_tick(mt_clap_t *c)
{
    float n;
    if (c->t > (uint32_t)(MT_SR * 1.2f))
        return 0.0f;
    if (c->t == 373u || c->t == 746u)            /* the hands: three bursts 8.5 ms apart, then the room */
        mt_dec_hit(&c->e, 0.85f, 0.0028f, MT_SR);
    else if (c->t == 1120u)
        mt_dec_hit(&c->e, 0.75f, c->tail_s, MT_SR);
    c->t++;
    n = mt_randf(&c->r);
    n = mt_svfx(&c->bp, n, &c->cb).bp;
    n = mt_svfx(&c->hp, n, &c->ch).hp;
    return c->vel * 1.6f * n * mt_dec(&c->e);
}

/* =================================================================== HATS === */
/* Three cymbals, each struck once at start into a table and read back, so every hit is the same strike and a
 * pattern is even (raw noise differs from hit to hit and crackles). Sums of decaying resonances, no aliasing:
 *   DENSE   hundreds of close modes: so many they are a hiss with a body, bright, tight: the 909's family
 *   METAL   the six square oscillators of the 808, as their harmonics: a hard, cold ring
 *   SOFT    the dense one, darker, with a slow front: a shaker, sand
 * Closed and open are the same cymbal, damped or left to ring. Playing it costs a table read. */
#define MT_HAT_LEN 24000                         /* 0.54 s */
#define MT_HAT_MODES 640
enum { MT_HAT_DENSE, MT_HAT_METAL, MT_HAT_SOFT, MT_HAT_STYLES };
typedef struct { float dec, k, l, r; uint32_t at; mt_lp1_t fl, fr; } mt_hat_voice_t;
typedef struct {
    const int16_t *tab;                          /* MT_HAT_LEN frames, stereo */
    mt_hat_voice_t v[2];
    uint32_t cur;
} mt_hat_t;

static inline void mt_hat_init(mt_hat_t *h, int16_t *tab, int style)
{
    static struct { float c, s, rc, rs, l, r; } m[MT_HAT_MODES];
    static const float SQ[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
    static const struct { float lo, hi, tone, below, above, ring, att_s, stick; } K[MT_HAT_STYLES] = {
        /* the band, where it is loudest, how fast it falls either side (dB/oct), its ring, front and stick */
        {4200.0f, 17500.0f, 9500.0f, 20.0f, 7.0f, 0.24f, 0.0008f, 0.3f},
        {5200.0f, 17000.0f, 8000.0f, 24.0f, 9.0f, 0.30f, 0.0008f, 0.2f},
        {3800.0f, 15000.0f, 7200.0f, 14.0f, 10.0f, 0.16f, 0.0070f, 0.0f}};
    mt_rng_t rng = {0x5EED5u};
    uint32_t i, n, count = 0, sq = 0, har = 1;
    float sum = 0.0f, stick = 1.0f, stick_k = fm_expf(-1.0f / (0.0035f * MT_SR));
    h->tab = tab;
    h->v[0].at = h->v[1].at = MT_HAT_LEN;
    for (i = 0; i < MT_HAT_MODES; i++) {
        float hz, oct, w, a, t, ph, pan;
        if (style == MT_HAT_METAL) {             /* the next harmonic inside the band, of the six in turn */
            while (sq < 6u && SQ[sq] * (float)har > K[style].hi) {
                sq++;
                har = 1;
            }
            if (sq >= 6u)
                break;
            hz = SQ[sq] * (float)har;
            a = 6000.0f / (SQ[sq] * (float)har) * (0.8f + 0.2f * mt_randf(&rng));
            har += 2u;
            if (hz < K[style].lo)
                continue;
        } else {
            hz = K[style].lo + (K[style].hi - K[style].lo) * ((float)i + 0.5f + 0.5f * mt_randf(&rng)) / MT_HAT_MODES;
            a = 1.0f + 0.7f * mt_randf(&rng);
        }
        oct = fm_log2f(hz / K[style].tone);
        a *= fm_db2lin(oct < 0.0f ? K[style].below * oct : -K[style].above * oct);
        t = K[style].ring * fm_exp2f(-0.7f * oct + (style == MT_HAT_METAL ? 0.1f : 0.35f) * mt_randf(&rng));
        ph = FM_PI * mt_randf(&rng);
        pan = 0.45f * mt_randf(&rng);
        w = 2.0f * FM_PI * hz / MT_SR;
        t = fm_expf(-1.0f / (t * MT_SR));
        m[count].c = a * fm_sinf(ph + 0.5f * FM_PI);
        m[count].s = a * fm_sinf(ph);
        m[count].rc = t * fm_sinf(w + 0.5f * FM_PI);
        m[count].rs = t * fm_sinf(w);
        m[count].l = 1.0f - pan;
        m[count].r = 1.0f + pan;
        count++;
        sum += a * a;
    }
    sum = 0.14f / fm_sqrtf(0.5f * sum);          /* RMS at the strike: peaks stay inside */
    for (n = 0; n < MT_HAT_LEN; n++) {
        float l = 0.0f, r = 0.0f, g = sum * 32767.0f * (1.0f + K[style].stick * stick), at = (float)n / (K[style].att_s * MT_SR);
        stick *= stick_k;                        /* the stick: the first ms louder, of the same metal */
        for (i = 0; i < count; i++) {
            float c = m[i].c * m[i].rc - m[i].s * m[i].rs;
            m[i].s = m[i].c * m[i].rs + m[i].s * m[i].rc;
            m[i].c = c;
            l += m[i].s * m[i].l;
            r += m[i].s * m[i].r;
        }
        if (at < 1.0f)
            g *= at * at * (3.0f - 2.0f * at);
        if (n > MT_HAT_LEN - 2000)
            g *= (float)(MT_HAT_LEN - n) / 2000.0f;
        tab[2 * n] = (int16_t)fm_clampf(l * g, -32767.0f, 32767.0f);
        tab[2 * n + 1] = (int16_t)fm_clampf(r * g, -32767.0f, 32767.0f);
    }
}
/* decay_s: 0.03 closed .. 0.3 open. pan -1..1. A soft hit is darker, not only quieter. The hit before is damped
 * in a few ms, as the pedal does, never cut. */
static inline void mt_hat_hit(mt_hat_t *h, float vel, float decay_s, float pan)
{
    mt_hat_voice_t *o = &h->v[h->cur], *v = &h->v[h->cur ^= 1u];
    float hz = 11000.0f + 9000.0f * vel;
    o->k *= fm_expf(-1.0f / (0.006f * MT_SR));
    v->dec = 1.0f;
    v->k = fm_expf(-1.0f / (decay_s * MT_SR));
    v->l = vel * (1.0f - pan);
    v->r = vel * (1.0f + pan);
    v->at = 0;
    mt_lp1_hz(&v->fl, hz, MT_SR);
    mt_lp1_hz(&v->fr, hz, MT_SR);
}
static inline void mt_hat_tick(mt_hat_t *h, float *l, float *r)
{
    uint32_t i;
    *l = *r = 0.0f;
    for (i = 0; i < 2; i++) {
        mt_hat_voice_t *v = &h->v[i];
        const int16_t *t;
        if (v->at >= MT_HAT_LEN)
            continue;
        t = &h->tab[2 * v->at++];
        *l += mt_lp1(&v->fl, (float)t[0] * (1.0f / 32768.0f)) * v->dec * v->l;
        *r += mt_lp1(&v->fr, (float)t[1] * (1.0f / 32768.0f)) * v->dec * v->r;
        v->dec *= v->k;
        if (v->dec < 1e-4f)
            v->at = MT_HAT_LEN;
    }
}

/* n samples added to l and r, times k */
static inline void mt_hat_run(mt_hat_t *h, float *l, float *r, float k, int n)
{
    uint32_t i;
    int q;
    for (i = 0; i < 2; i++) {
        mt_hat_voice_t *v = &h->v[i];
        const int16_t *t;
        float zl = v->fl.z, zr = v->fr.z, dec = v->dec;
        const float al = v->fl.a, ar = v->fr.a, vl = v->l, vr = v->r, vk = v->k;
        int m = v->at >= MT_HAT_LEN ? 0 : (int)(MT_HAT_LEN - v->at);
        if (m > n)
            m = n;
        t = &h->tab[2 * v->at];
        for (q = 0; q < m; q++, t += 2) {
            zl += al * ((float)t[0] * (1.0f / 32768.0f) - zl);
            zr += ar * ((float)t[1] * (1.0f / 32768.0f) - zr);
            l[q] += k * (zl * dec * vl);
            r[q] += k * (zr * dec * vr);
            dec *= vk;
            if (dec < 1e-4f)
                break;
        }
        v->at = q < m ? MT_HAT_LEN : v->at + (uint32_t)m;
        v->fl.z = zl; v->fr.z = zr; v->dec = dec;
    }
}

/* ============================================================ TONAL TOM === */
/* After the Modor DR-2's tuned 16th toms: a sine with a short pitch drop, a breath of noise, played on scale notes */
typedef struct {
    mt_osc_t o;
    mt_dec_t pe, ae, ne;
    mt_svf_t nf;
    mt_svfc_t nc;
    mt_rng_t r;
    float f, vel, decay_s;
} mt_tom_t;

static inline void mt_tom_hit(mt_tom_t *t, float note, float vel)
{
    t->f = mt_mtof(note);
    t->vel = vel;
    t->nc = mt_svf_c(t->f * 6.0f, 1.0f);
    if (!t->r.s)
        t->r.s = 0x7031u;
    mt_dec_hit(&t->pe, 1.0f, 0.012f, MT_SR);
    mt_dec_hit(&t->ae, 1.0f, t->decay_s, MT_SR);
    mt_dec_hit(&t->ne, 1.0f, 0.006f, MT_SR);
}
static inline float mt_tom_tick(mt_tom_t *t)
{
    float pe = mt_dec(&t->pe), ae = mt_dec(&t->ae), ne = mt_dec(&t->ne), y;
    if (ae < 1e-4f)
        return 0.0f;
    y = mt_sine(&t->o, t->f * (1.0f + 0.6f * pe) * MT_INV_SR) * ae;
    y += 0.25f * ne * mt_svfx(&t->nf, mt_randf(&t->r), &t->nc).bp;
    return t->vel * mt_sat(1.5f * y) * 0.75f;
}
