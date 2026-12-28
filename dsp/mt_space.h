/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL width and finish: the string-machine pad, the dimension widener, and the master chain. */
#pragma once
#include "mt_fx.h"

/* ==================================================================== PAD === */
/* Paraphonic, as the string machines were: up to four notes of four saws each, two leaning left and two right,
 * every one adrift, into one stereo pair of 12 dB filters. Chords melt into each other: each note has its own slow
 * fade, and one that stays through a change is left alone. Sixteen saws and two filters: cheap for how big it is. */
#define MT_PAD_NOTES 8                           /* four sounding, four fading */
typedef struct { float note, amp, on; float ph[4]; int full; } mt_pad_note_t;
typedef struct {
    mt_pad_note_t n[MT_PAD_NOTES];
    mt_svf_t fl, fr, hl, hr;
    mt_osc_t l1, l2;
    float att, rel, cutoff_hz, res, detune, cut_oct;
    float hp_hz;                                 /* the floor: 170 under a kick, lower when the pad is alone */
    float phase;                                 /* the phaser's depth, 0..1 */
    float sus, dec, bend;                        /* the level a held note falls to (1 stays), how fast; semitones off the note */
    float ap[2][4], fb[2];
    mt_osc_t l3;
    int run_i;
    float run[2][32];
} mt_pad_t;

static inline void mt_pad_init(mt_pad_t *p, float attack_s, float release_s, float cutoff_hz, float res, float detune_cents)
{
    int i, k;
    mt_rng_t r = {0xBEEF1u};
    p->att = mt_coef(attack_s, MT_SR);
    p->rel = mt_coef(release_s, MT_SR);
    p->cutoff_hz = cutoff_hz;
    p->res = res;
    p->detune = detune_cents;
    p->hp_hz = 170.0f;
    p->sus = 1.0f;
    for (i = 0; i < MT_PAD_NOTES; i++)
        for (k = 0; k < 4; k++)
            p->n[i].ph[k] = 0.5f + 0.5f * mt_randf(&r);
}
static inline void mt_pad_chord(mt_pad_t *p, const int *notes, int count)
{
    int i, j;
    for (i = 0; i < MT_PAD_NOTES; i++) {
        int keep = 0;
        for (j = 0; j < count; j++)
            keep |= p->n[i].note == (float)notes[j];
        p->n[i].on = keep && p->n[i].on > 0.0f ? 1.0f : 0.0f;
    }
    for (j = 0; j < count; j++) {
        int have = 0, best = 0;
        for (i = 0; i < MT_PAD_NOTES; i++)
            have |= p->n[i].on > 0.0f && p->n[i].note == (float)notes[j];
        if (have)
            continue;
        for (i = 1; i < MT_PAD_NOTES; i++)       /* the quietest one not in use */
            if (p->n[i].amp + 10.0f * p->n[i].on < p->n[best].amp + 10.0f * p->n[best].on)
                best = i;
        p->n[best].note = (float)notes[j];
        p->n[best].on = 1.0f;
        p->n[best].full = 0;
    }
}
/* n samples, a multiple of MT_PAD_RUN. Pitches, fades and filters are looked at once a run and the fades go in
 * straight lines.
 *
 * The saws are added up a run at a time, not a sample at a time. Between its jumps a saw is a straight line, and a
 * sum of straight lines is one (times a fade: a parabola), so each saw adds to a value, a slope and a curve, and
 * only its jumps, one in hundreds of samples, are placed one by one: the step in v[], what the fade does to the step
 * in s[], and mt_blep's rounding on the sample before and the one after. The same sound as sixteen mt_saw, to float's
 * rounding, at a tenth of the time. */
#define MT_PAD_RUN 32
typedef struct { float c0, c1, c2, v[MT_PAD_RUN + 2], s[MT_PAD_RUN + 2]; } mt_ramp_t;
static inline void mt_pad_saw(mt_ramp_t *l, mt_ramp_t *r, float *phase, float dt, float a, float b, float gl, float gr)
{                                                /* a + b q: the level at sample q */
    float ph = *phase, A = 2.0f * ph - 1.0f, B = 2.0f * dt, x = 1.0f - ph, w = 0.0f, c0 = a * A, c1 = a * B + b * A, c2 = b * B;
    l->c0 += gl * c0; l->c1 += gl * c1; l->c2 += gl * c2;
    r->c0 += gr * c0; r->c1 += gr * c1; r->c2 += gr * c2;
    if (ph < dt || x <= dt * (float)MT_PAD_RUN) {
        float inv = 1.0f / dt, u, y;
        if (ph < dt) {                           /* the run starts just after a jump */
            u = 1.0f - ph * inv;
            y = a * u * u;
            l->v[0] += gl * y; l->v[1] -= gl * y;
            r->v[0] += gr * y; r->v[1] -= gr * y;
        }
        while (x <= dt * (float)MT_PAD_RUN) {
            int k = (int)(x * inv);
            float t, j, z;
            if (k < 1 || (float)k * dt < x)
                k++;
            t = (float)k * dt - x;               /* how far past the jump sample k is */
            if (k > MT_PAD_RUN)
                break;
            u = fm_clampf(t * inv, 0.0f, 1.0f);
            z = -(a + b * (float)(k - 1)) * u * u;           /* the sample before */
            y = a + b * (float)k;
            j = -2.0f * y;                       /* the step */
            y *= (1.0f - u) * (1.0f - u);        /* the sample after */
            l->v[k - 1] += gl * z; l->v[k] += gl * (j + y - z); l->v[k + 1] -= gl * y; l->s[k] -= gl * 2.0f * b;
            r->v[k - 1] += gr * z; r->v[k] += gr * (j + y - z); r->v[k + 1] -= gr * y; r->s[k] -= gr * 2.0f * b;
            x += 1.0f;
            w += 1.0f;
        }
    }
    ph += dt * (float)MT_PAD_RUN - w;
    *phase = ph < 0.0f ? 0.0f : ph >= 1.0f ? ph - 1.0f : ph;
}
static inline void mt_ramp_out(mt_ramp_t *p, float *o)
{
    float v = p->c0, s = p->c1 + p->c2, ss = 2.0f * p->c2;
    int q;
    for (q = 0; q < MT_PAD_RUN; q++) {
        v += p->v[q];
        s += p->s[q];
        o[q] = v;
        v += s;
        s += ss;
        p->v[q] = p->s[q] = 0.0f;
    }
    p->v[MT_PAD_RUN] = p->v[MT_PAD_RUN + 1] = p->s[MT_PAD_RUN] = 0.0f;
    p->c0 = p->c1 = p->c2 = 0.0f;
}
static inline void mt_pad_render(mt_pad_t *p, float *l, float *r, int n)
{
    static const float DET[4] = {-1.0f, -0.35f, 0.4f, 1.0f}, TO_L[4] = {1.0f, 0.2f, 0.55f, 0.0f}, TO_R[4] = {0.0f, 0.55f, 0.2f, 1.0f};
    static mt_ramp_t sl, sr;                     /* (empty between runs; one core renders the pads) */
    int i, j, q, at;
    for (at = 0; at < n; at += MT_PAD_RUN, l += MT_PAD_RUN, r += MT_PAD_RUN) {
        float m1 = mt_sine(&p->l1, 0.071f * MT_PAD_RUN * MT_INV_SR), m2 = mt_sine(&p->l2, 0.113f * MT_PAD_RUN * MT_INV_SR), c, k, t[2] = {0.0f, 0.0f};
        float att = fm_minf(1.0f, p->att * MT_PAD_RUN), rel = fm_minf(1.0f, p->rel * MT_PAD_RUN), de[4];
        mt_svfc_t cl, cr, ch;
        for (j = 0; j < 4; j++)
            de[j] = 1.0f + (DET[j] * p->detune + ((j & 1) ? 2.0f * m1 : -2.0f * m2)) * 0.000578f;
        for (i = 0; i < MT_PAD_NOTES; i++) {
            mt_pad_note_t *v = &p->n[i];
            float f, a0 = v->amp, da;
            if (a0 > 0.95f)
                v->full = 1;
            if (v->full && v->on > 0.0f && p->sus < 0.99f)
                v->amp += (p->sus - a0) * fm_minf(1.0f, p->dec * MT_PAD_RUN);
            else
                v->amp += (v->on - a0) * (v->on > a0 ? att : rel);
            if (v->amp < 1e-4f)
                continue;
            da = (v->amp - a0) * (1.0f / MT_PAD_RUN);
            f = mt_mtof(v->note + p->bend) * MT_INV_SR;
            for (j = 0; j < 4; j++)
                mt_pad_saw(&sl, &sr, &v->ph[j], f * de[j], 0.2f * a0, 0.2f * da, TO_L[j], TO_R[j]);
        }
        mt_ramp_out(&sl, l);
        mt_ramp_out(&sr, r);
        c = p->cutoff_hz * fm_exp2f(p->cut_oct + 0.25f * m1);
        k = 2.0f - 2.0f * p->res;
        cl = mt_svf_c(c, k);
        cr = mt_svf_c(c * 1.06f, k);
        ch = mt_svf_c(p->hp_hz, 1.4f);           /* the bottom belongs to the kick and the bass */
        if (p->phase > 0.0f) {                   /* four stages, the two sides a quarter turn apart: strings through a pedal */
            float sw = mt_sine(&p->l3, 0.047f * MT_PAD_RUN * MT_INV_SR);
            for (i = 0; i < 2; i++) {
                float g = mt_svf_g(650.0f * fm_exp2f(1.3f * (i ? -sw : sw)), MT_SR);
                t[i] = (1.0f - g) / (1.0f + g);
            }
        }
        for (i = 0; i < 2; i++) {
            float *o = i ? r : l, ph = p->phase, g = t[i], fb = p->fb[i];
            mt_svf_run_lp(i ? &p->fr : &p->fl, i ? &cr : &cl, o, MT_PAD_RUN);
            if (ph > 0.0f)
                for (q = 0; q < MT_PAD_RUN; q++) {
                    float y = o[q], x = y - 0.25f * fb;
                    for (j = 0; j < 4; j++) {
                        float z = p->ap[i][j] - g * x;
                        p->ap[i][j] = fm_flush(x + g * z);
                        x = z;
                    }
                    fb = x;
                    o[q] = y + ph * x;
                }
            mt_svf_run_hp(i ? &p->hr : &p->hl, &ch, o, MT_PAD_RUN);
            p->fb[i] = fb;
        }
    }
}
static inline void mt_pad_tick(mt_pad_t *p, float *l, float *r)   /* one at a time, for the offline programs */
{
    if (p->run_i == 0)
        mt_pad_render(p, p->run[0], p->run[1], MT_PAD_RUN);
    *l = p->run[0][p->run_i];
    *r = p->run[1][p->run_i];
    p->run_i = (p->run_i + 1) % MT_PAD_RUN;
}

/* ================================================================== WIDEN === */
/* After the Roland Dimension: two short delays swept in opposite ways, a little of each on its side. A mono synth
 * gets a body in the room, and the middle stays where it was. */
#define MT_WID_LEN 1024u
typedef struct { mt_line_t l; float ph, m, dm; uint32_t n; mt_lp1_t hp; } mt_widen_t;
static inline void mt_widen_init(mt_widen_t *w, float *mem) { w->l.b = mem; w->l.n = MT_WID_LEN; mt_lp1_hz(&w->hp, 250.0f, MT_SR); }
static inline void mt_widen_tick(mt_widen_t *w, float in, float *l, float *r)
{
    float m;
    mt_line_put(&w->l, mt_hp1(&w->hp, in));
    if ((w->n++ & 63u) == 0) {                   /* the sweep, in straight lines of 64 */
        w->ph += 0.37f * 64.0f * MT_INV_SR;
        if (w->ph >= 1.0f)
            w->ph -= 1.0f;
        w->dm = (fm_sin_turns(w->ph) - w->m) * (1.0f / 64.0f);
    }
    m = w->m += w->dm;
    *l = mt_line_getf(&w->l, 380.0f + 75.0f * m);
    *r = mt_line_getf(&w->l, 520.0f - 75.0f * m);
}

/* the same, n samples (at most 64, and 64 a multiple of it: the sweep turns at a run's start) */
static inline void mt_widen_run(mt_widen_t *w, const float *in, float *l, float *r, int n)
{
    float *b = w->l.b, z = w->hp.z, m, dm;
    const float a = w->hp.a;
    uint32_t at = w->l.w;
    int i;
    for (i = 0; i < n; i++) {
        z += a * (in[i] - z);
        b[at] = in[i] - z;
        at = (at + 1u) & (MT_WID_LEN - 1u);
    }
    w->hp.z = z;
    if ((w->n & 63u) == 0) {
        w->ph += 0.37f * 64.0f * MT_INV_SR;
        if (w->ph >= 1.0f)
            w->ph -= 1.0f;
        w->dm = (fm_sin_turns(w->ph) - w->m) * (1.0f / 64.0f);
    }
    w->n += (uint32_t)n;
    dm = w->dm;
    for (i = 0, m = w->m, at = w->l.w + 1u; i < n; i++, at++) {
        float d, f;
        uint32_t k;
        m += dm;
        d = 380.0f + 75.0f * m; k = (uint32_t)d; f = d - (float)k; k = at - k;
        d = b[k & (MT_WID_LEN - 1u)];
        l[i] = d + (b[(k - 1u) & (MT_WID_LEN - 1u)] - d) * f;
    }
    for (i = 0, m = w->m, at = w->l.w + 1u; i < n; i++, at++) {
        float d, f;
        uint32_t k;
        m += dm;
        d = 520.0f - 75.0f * m; k = (uint32_t)d; f = d - (float)k; k = at - k;
        d = b[k & (MT_WID_LEN - 1u)];
        r[i] = d + (b[(k - 1u) & (MT_WID_LEN - 1u)] - d) * f;
    }
    w->m = m;
    w->l.w = (w->l.w + (uint32_t)n) & (MT_WID_LEN - 1u);
}

/* ================================================================= MASTER === */
/* Subsonics out, the sides thinned under 150 Hz so the low end is one solid thing, a slow glue compressor, a touch
 * of air, then a limiter that sees the peak 2 ms before it comes, so it turns down instead of flattening. */
#define MT_LIM_LOOK 88u
typedef struct {
    mt_svf_t hpl, hpr, sid;
    mt_svfc_t c26, c150;
    float want;
    uint32_t n;
    mt_lp1_t airl, airr;
    float env, glue, thr, ratio, drive, air;
    float dl[MT_LIM_LOOK], dr[MT_LIM_LOOK], gb[MT_LIM_LOOK];
    float hold, sum, ceil, rel;
    uint32_t w, cnt;
    float gr_min;                                /* for the meters: the most the limiter took */
} mt_master_t;

static inline void mt_master_init(mt_master_t *m, float thr_db, float ratio, float drive_db, float air, float ceil_db)
{
    uint32_t i;
    m->c26 = mt_svf_c(26.0f, 1.4f);
    m->c150 = mt_svf_c(150.0f, 1.4f);
    m->want = 1.0f;
    m->thr = fm_db2lin(thr_db);
    m->ratio = ratio;
    m->drive = fm_db2lin(drive_db);
    m->air = air;
    m->ceil = fm_db2lin(ceil_db);
    m->glue = m->hold = m->gr_min = 1.0f;
    m->rel = mt_coef(0.09f, MT_SR);
    for (i = 0; i < MT_LIM_LOOK; i++)
        m->gb[i] = 1.0f;
    m->sum = (float)MT_LIM_LOOK;
    mt_lp1_hz(&m->airl, 7000.0f, MT_SR);
    mt_lp1_hz(&m->airr, 7000.0f, MT_SR);
}
static inline void mt_master_tick(mt_master_t *m, float *l, float *r)
{
    float a = mt_svfx(&m->hpl, *l, &m->c26).hp, b = mt_svfx(&m->hpr, *r, &m->c26).hp;
    float mid = 0.5f * (a + b), sd = mt_svfx(&m->sid, 0.5f * (a - b), &m->c150).hp, e, want, g;
    a = mid + sd;
    b = mid - sd;
    a += m->air * mt_hp1(&m->airl, a);
    b += m->air * mt_hp1(&m->airr, b);
    e = 0.5f * (a * a + b * b);                  /* RMS glue, slow in, slower out: moves with the bar, not the hit */
    m->env += (e - m->env) * (e > m->env ? 0.0008f : 0.00012f);
    if ((m->n++ & 15u) == 0)                     /* (the envelope moves over 1200 samples: a look every 16 is plenty) */
        m->want = m->env > m->thr * m->thr ? fm_powf(m->thr * m->thr / m->env, 0.5f * (1.0f - 1.0f / m->ratio)) : 1.0f;
    m->glue += (m->want - m->glue) * 0.002f;
    g = m->glue * m->drive;
    a *= g;
    b *= g;
    want = fm_maxf(fm_fabsf(a), fm_fabsf(b));
    want = want > m->ceil ? m->ceil / want : 1.0f;
    if (want <= m->hold) {
        m->hold = want;
        m->cnt = MT_LIM_LOOK;
    } else if (m->cnt)
        m->cnt--;
    else
        m->hold += (fm_minf(want, 1.0f) - m->hold) * m->rel;
    m->sum += m->hold - m->gb[m->w];
    m->gb[m->w] = m->hold;
    g = m->sum * (1.0f / (float)MT_LIM_LOOK);
    *l = fm_clampf(m->dl[m->w] * g, -m->ceil, m->ceil);
    *r = fm_clampf(m->dr[m->w] * g, -m->ceil, m->ceil);
    m->dl[m->w] = a;
    m->dr[m->w] = b;
    if (++m->w >= MT_LIM_LOOK)
        m->w = 0;
    if (g < m->gr_min)
        m->gr_min = g;
}
