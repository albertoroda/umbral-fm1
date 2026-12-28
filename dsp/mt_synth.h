/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL synth voices: the Moog-style mono bass and the Oberheim-style poly (plucks, arps, stabs, pads). */
#pragma once
#include "mt_core.h"

/* =================================================================== BASS === */
/* After the Moog-style mono bass melodic techno is built on: a saw,
 * a second saw in unison or a fifth up (the "almost a chord" fullness), a triangle sub an octave down, a breath
 * of noise, into the D'Angelo-Valimaki ladder fairly closed with some resonance, run at twice the rate. Played
 * legato: a note over a held one glides and does not restart the envelopes. A slow LFO on the cutoff. Mono.
 *
 * Live, a sound (mt_bass_sound_t) has three controls: Character travels between its two patches, Fifth moves
 * saw 2 a fifth up from the next note on, Cutoff opens and closes the filter. */
typedef struct {
    float saw1, saw2, sub, noise;                /* oscillator levels */
    float osc2_semi, detune_cents;               /* saw 2 against saw 1: an interval and a few cents */
    int sub_tri;                                 /* the sub: 1 triangle, 0 square */
    float cutoff_hz, res, drive, keytrack;       /* keytrack 0..1: 1 follows the note exactly */
    float env_oct;                               /* filter envelope depth, octaves */
    float fa, fd, fs, fr;                        /* filter envelope, seconds / level */
    float aa, ad, as, ar;                        /* amp envelope */
    float glide_s;                               /* glide time constant, legato notes */
    float vel_filter;                            /* how much velocity opens the filter, 0..1 */
    float lfo_hz, lfo_oct;                       /* the slow movement of the cutoff */
    float post_drive;                            /* after the filter: 1 off, 1.5..3 bite */
    float vib_cents;                             /* 5 Hz vibrato that grows in on held notes */
    float gain_db;                               /* output trim, so the sounds sit at one level */
} mt_bass_patch_t;

typedef struct {
    const char *name;
    mt_bass_patch_t lo, hi;                      /* Character at 0 and at 1 */
    float fifth_level, fifth_cents;              /* saw 2 while it plays the fifth: at least this loud, this detune; < 0: this sound has none */
    float semi;                                  /* saw 2's own interval, semitones */
} mt_bass_sound_t;

#define MT_BASS_CTL 32                           /* samples between looks at the controls */
#define MT_BASS_CUT_OCT 2.5f                     /* the Cutoff knob's reach each way, octaves */

typedef struct {
    mt_bass_patch_t p;
    mt_osc_t o1, o2, sub, lfo;
    mt_ladder_t lad;
    mt_dec2_t dec;
    mt_env_t fenv, aenv;
    mt_drift_t d1, d2;
    mt_rng_t rng;
    mt_lp1_t dc;
    float note, target, glide_c, vel;
    float cut_oct;                               /* live: the cutoff macro, octaves */
    float res_add;                               /* live: more resonance */
    float bend;                                  /* live: semitones off the note */
    float e_a, e_d, e_s, e_r;                    /* live: the envelopes' times, as factors, and their sustain, -1..1 (0 as written) */
    float mix_norm, gain;
    const mt_bass_sound_t *snd;                  /* 0: a plain patch, no live controls */
    const mt_bass_sound_t *next;                 /* another one, chosen: it comes in with the next note */
    float last, splice;                          /* the last sample, and what is left of the step to the new sound */
    int swapped;
    float character, cutoff;                     /* the knobs: 0..1 and -1..1 */
    int fifth;                                   /* the button */
    float ch_now, cut_now, saw2_now;             /* what is sounding: the knobs, smoothed */
    int fifth_now;                               /* the button, as of the last note on */
    uint32_t ctl_n;
    float vib_in;                                /* how far the vibrato has grown */
    mt_osc_t vib;
    float cut_span;                              /* octaves from lo's cutoff to hi's */
    float g, g_to, dt1, dt1_to, dt2, dt2_to;     /* the ladder's coefficient and the oscillators' steps: now, and next */
    uint32_t slow;
    int fresh, run_i;
    float run[8];
} mt_bass_t;

static inline float mt_sus(float s, float k) { return k < 0.0f ? s * (1.0f + k) : s + (1.0f - s) * k; }
static inline void mt_bass_apply(mt_bass_t *b)   /* what the tick reads, from the patch */
{
    const mt_bass_patch_t *p = &b->p;
    b->mix_norm = 1.0f / fm_maxf(0.3f, p->saw1 + p->saw2 + p->sub + p->noise);
    b->gain = fm_db2lin(p->gain_db);
    mt_env_set(&b->fenv, fm_minf(1.5f, p->fa * b->e_a), p->fd * b->e_d, mt_sus(p->fs, b->e_s), p->fr * b->e_r, MT_SR);
    mt_env_set(&b->aenv, p->aa * b->e_a, p->ad * b->e_d, mt_sus(p->as, b->e_s), p->ar * b->e_r, MT_SR);
}

/* The patch at the controls' current place. Everything between lo and hi moves in a straight line except the
 * cutoff, in octaves. k is how far to go towards the knobs: 1 lands on them. The envelopes' times, eight
 * exponentials, are looked at one time in eight. */
static inline void mt_bass_control(mt_bass_t *b, float k)
{
    const mt_bass_patch_t *l = &b->snd->lo, *h = &b->snd->hi;
    mt_bass_patch_t *p = &b->p;
    float c, saw2;
    b->ch_now += (fm_clampf(b->character, 0.0f, 1.0f) - b->ch_now) * k;
    b->cut_now += (fm_clampf(b->cutoff, -1.0f, 1.0f) - b->cut_now) * k;
    c = b->ch_now;
#define MT_MIX(f) p->f = l->f + (h->f - l->f) * c
    MT_MIX(saw1); MT_MIX(sub); MT_MIX(noise); MT_MIX(detune_cents);
    MT_MIX(res); MT_MIX(drive); MT_MIX(keytrack); MT_MIX(env_oct);
    MT_MIX(vel_filter); MT_MIX(lfo_hz); MT_MIX(lfo_oct); MT_MIX(post_drive); MT_MIX(gain_db); MT_MIX(vib_cents);
    p->cutoff_hz = l->cutoff_hz * fm_exp2f(b->cut_span * c + MT_BASS_CUT_OCT * b->cut_now);
    saw2 = l->saw2 + (h->saw2 - l->saw2) * c;
    if (b->fifth_now && b->snd->fifth_level >= 0.0f) {
        saw2 = fm_maxf(saw2, b->snd->fifth_level);
        p->osc2_semi = 7.0f;
        p->detune_cents = b->snd->fifth_cents;
    } else
        p->osc2_semi = b->snd->semi;
    b->saw2_now += (saw2 - b->saw2_now) * fm_maxf(k, 0.15f);   /* ~5 ms: the fifth comes in with its note, no click */
    p->saw2 = b->saw2_now;
    if (k >= 1.0f || (b->slow++ & 7u) == 0) {
        MT_MIX(fa); MT_MIX(fd); MT_MIX(fs); MT_MIX(fr); MT_MIX(aa); MT_MIX(ad); MT_MIX(as); MT_MIX(ar); MT_MIX(glide_s);
        mt_bass_apply(b);
    } else {
        b->mix_norm = 1.0f / fm_maxf(0.3f, p->saw1 + p->saw2 + p->sub + p->noise);
        b->gain = fm_db2lin(p->gain_db);
    }
#undef MT_MIX
}

static inline void mt_bass_init(mt_bass_t *b, const mt_bass_patch_t *p)
{
    b->p = *p;
    b->e_a = b->e_d = b->e_r = 1.0f;
    mt_tanh_init();
    b->fresh = 1;
    b->glide_c = 1.0f;
    b->rng.s = 0x1234567u;
    b->d1.r.s = 0x9E3779B9u;
    b->d2.r.s = 0x7F4A7C15u;
    b->note = b->target = 45.0f;
    b->o2.ph = 0.37f;
    b->sub.ph = 0.25f;
    mt_lp1_hz(&b->dc, 18.0f, MT_SR);
    mt_bass_apply(b);
}

/* change the sound; the knobs stay where they are */
static inline void mt_bass_sound(mt_bass_t *b, const mt_bass_sound_t *snd)
{
    b->snd = snd;
    b->cut_span = fm_log2f(snd->hi.cutoff_hz / snd->lo.cutoff_hz);
    b->p.sub_tri = snd->lo.sub_tri;
    b->fifth_now = b->fifth;
    mt_bass_control(b, 1.0f);
}

/* legato: a note while one is held glides to it and keeps the envelopes going */
static inline void mt_bass_on(mt_bass_t *b, float note, float vel, int legato)
{
    int held = b->aenv.stage == 1 || b->aenv.stage == 2;
    if (b->next && b->next != b->snd) {
        mt_bass_sound(b, b->next);
        b->swapped = 1;
    }
    b->target = note;
    b->fifth_now = b->fifth;
    b->vib_in = 0.0f;
    if (!(legato && held)) {
        if (b->aenv.stage == 0) {
            b->note = note;
            b->fresh = 1;
        }
        b->glide_c = mt_coef(0.004f, MT_SR / 8.0f);   /* not legato: a fast settle, no audible slide */
        b->vel = vel;
        mt_env_gate(&b->fenv, 1);
        mt_env_gate(&b->aenv, 1);
    } else
        b->glide_c = mt_coef(b->p.glide_s, MT_SR / 8.0f);
}
static inline void mt_bass_off(mt_bass_t *b)
{
    mt_env_gate(&b->fenv, 0);
    mt_env_gate(&b->aenv, 0);
}

/* what moves slower than the sound, every MT_BASS_RUN samples: pitch (glide, vibrato, drift) and cutoff. The
 * oscillators and the filter go to each new place in a straight line. */
#define MT_BASS_RUN 8
#ifndef MT_BASS_LID
#define MT_BASS_LID 15000.0f                     /* wider open than this the ladder, a sample late in its own feedback, runs away */
#endif
static inline void mt_bass_aim(mt_bass_t *b, float fe)
{
    const mt_bass_patch_t *p = &b->p;
    float f, cut;
    b->note += (b->target - b->note) * b->glide_c;
    f = b->note + b->bend;
    if (p->vib_cents > 0.0f) {
        b->vib_in += (1.0f - b->vib_in) * (0.00004f * MT_BASS_RUN);   /* half in after 0.4 s */
        f += 0.01f * p->vib_cents * b->vib_in * b->vib_in * mt_sine(&b->vib, 5.1f * MT_BASS_RUN * MT_INV_SR);
    }
    f = mt_mtof(f) * (0.5f * MT_INV_SR);
    b->dt1_to = f * fm_exp2f(mt_drift8(&b->d1, 3.0f) * (1.0f / 1200.0f));
    b->dt2_to = f * fm_exp2f((p->osc2_semi * 100.0f + p->detune_cents + mt_drift8(&b->d2, 3.0f)) * (1.0f / 1200.0f));
    cut = p->cutoff_hz * fm_exp2f(p->env_oct * fe * (1.0f - p->vel_filter + p->vel_filter * b->vel) +
                                  p->keytrack * (b->note - 45.0f) * (1.0f / 12.0f) + b->cut_oct +
                                  p->lfo_oct * mt_sine(&b->lfo, p->lfo_hz * MT_BASS_RUN * MT_INV_SR));
    cut = fm_minf(cut, MT_BASS_LID);
    b->g_to = mt_ladder_g(cut, 2.0f * MT_SR) * (1.0f / (2.0f * MT_LADDER_VT));
    if (b->fresh) {                              /* a note from silence starts where it belongs */
        b->fresh = 0;
        b->dt1 = b->dt1_to;
        b->dt2 = b->dt2_to;
        b->g = b->g_to;
    }
}

/* n samples, a multiple of MT_BASS_RUN. The ladder is mt_ladder's, its states kept over the thermal voltage so each
 * stage's tanh reads them as they are. One part of the voice at a time over the run, so each loop's numbers fit in
 * the CPU's registers: a read or a write of memory costs the FM-1 more than a sum. */
static inline void mt_bass_render(mt_bass_t *b, float *out, int n)
{
    const mt_bass_patch_t *p = &b->p;
    int i, j;
    for (j = 0; j < n; j += MT_BASS_RUN, out += MT_BASS_RUN) {
        float x[2 * MT_BASS_RUN];
        float d1, dd1, d2, dd2, r, k_in, k_out, vel, post;
        if (b->aenv.stage == 0 && b->aenv.v == 0.0f) {
            for (i = 0; i < MT_BASS_RUN; i++)
                out[i] = 0.0f;
            b->last = b->splice = 0.0f;
            b->swapped = 0;
            continue;
        }
        if (b->snd && (b->ctl_n++ & (MT_BASS_CTL / MT_BASS_RUN - 1)) == 0)
            mt_bass_control(b, 0.03f);           /* the knobs glide, ~25 ms */
        mt_bass_aim(b, b->fenv.v);
        {
            mt_env_t e = b->fenv;
            for (i = 0; i < MT_BASS_RUN; i++)
                (void)mt_env(&e);
            b->fenv.v = e.v;
            b->fenv.stage = e.stage;
        }
        d1 = b->dt1; dd1 = (b->dt1_to - d1) * (1.0f / MT_BASS_RUN);
        d2 = b->dt2; dd2 = (b->dt2_to - d2) * (1.0f / MT_BASS_RUN);
        r = 4.0f * fm_clampf(p->res + b->res_add, 0.0f, 1.0f);
        k_in = 0.15f * p->drive * (1.0f / (2.0f * MT_LADDER_VT));
        k_out = -(1.0f + 0.5f * r) / k_in;       /* the first stage inverts: put it back */
        vel = (0.8f + 0.2f * b->vel) * b->gain;
        post = p->post_drive > 1.0f ? p->post_drive : 0.0f;
        if (post > 0.0f) {
            k_out *= post;
            vel /= post;
        }
        {                                        /* the oscillators, at twice the rate */
            const float s = p->saw1 * b->mix_norm * k_in;
            float ph = b->o1.ph, d = d1;
            for (i = 0; i < 2 * MT_BASS_RUN; i += 2) {
                d += dd1;
                x[i] = s * (2.0f * ph - 1.0f - mt_blep(ph, d));
                ph += d; if (ph >= 1.0f) ph -= 1.0f;
                x[i + 1] = s * (2.0f * ph - 1.0f - mt_blep(ph, d));
                ph += d; if (ph >= 1.0f) ph -= 1.0f;
            }
            b->o1.ph = ph;
        }
        {
            const float s = p->saw2 * b->mix_norm * k_in;
            float ph = b->o2.ph, d = d2;
            for (i = 0; i < 2 * MT_BASS_RUN; i += 2) {
                d += dd2;
                x[i] += s * (2.0f * ph - 1.0f - mt_blep(ph, d));
                ph += d; if (ph >= 1.0f) ph -= 1.0f;
                x[i + 1] += s * (2.0f * ph - 1.0f - mt_blep(ph, d));
                ph += d; if (ph >= 1.0f) ph -= 1.0f;
            }
            b->o2.ph = ph;
        }
        {
            const float s = p->sub * b->mix_norm * k_in;
            const int tri = p->sub_tri;
            float ph = b->sub.ph, d = d1;
            for (i = 0; i < 2 * MT_BASS_RUN; i++) {
                float y;
                if (!(i & 1))
                    d += dd1;
                if (tri)
                    y = 4.0f * fm_fabsf(ph - 0.5f) - 1.0f;
                else {
                    y = ph < 0.5f ? 1.0f : -1.0f;
                    y += mt_blep(ph, 0.5f * d) - mt_blep(ph < 0.5f ? ph + 0.5f : ph - 0.5f, 0.5f * d);
                }
                x[i] += s * y;
                ph += 0.5f * d; if (ph >= 1.0f) ph -= 1.0f;
            }
            b->sub.ph = ph;
        }
        {
            const float s = p->noise * b->mix_norm * k_in;
            mt_rng_t g = b->rng;
            for (i = 0; i < 2 * MT_BASS_RUN; i++)
                x[i] += s * mt_randf(&g);
            b->rng = g;
        }
        {                                        /* the ladder */
            const float dg = (b->g_to - b->g) * (1.0f / MT_BASS_RUN);
            float g = b->g;
            float v0 = b->lad.v[0], v1 = b->lad.v[1], v2 = b->lad.v[2], v3 = b->lad.v[3];
            float w0 = b->lad.dv[0], w1 = b->lad.dv[1], w2 = b->lad.dv[2], w3 = b->lad.dv[3];
            float t0 = b->lad.tv[0], t1 = b->lad.tv[1], t2 = b->lad.tv[2], t3 = b->lad.tv[3];
            for (i = 0; i < 2 * MT_BASS_RUN; i++) {
                float d;
                if (!(i & 1))
                    g += dg;
                d = -g * (mt_tanh(x[i] + r * v3) + t0);
                v0 += d + w0; w0 = d; t0 = mt_tanh(v0);
                d = g * (t0 - t1);
                v1 += d + w1; w1 = d; t1 = mt_tanh(v1);
                d = g * (t1 - t2);
                v2 += d + w2; w2 = d; t2 = mt_tanh(v2);
                d = g * (t2 - t3);
                v3 = fm_flush(v3 + d + w3); w3 = d; t3 = mt_tanh(v3);
                x[i] = v3 * k_out;
            }
            b->lad.v[0] = v0; b->lad.v[1] = v1; b->lad.v[2] = v2; b->lad.v[3] = v3;
            b->lad.dv[0] = w0; b->lad.dv[1] = w1; b->lad.dv[2] = w2; b->lad.dv[3] = w3;
            b->lad.tv[0] = t0; b->lad.tv[1] = t1; b->lad.tv[2] = t2; b->lad.tv[3] = t3;
        }
        if (post > 0.0f)                         /* at twice the rate, before the decimator: no fold-back */
            for (i = 0; i < 2 * MT_BASS_RUN; i++)
                x[i] = mt_tanh(x[i]);
        {                                        /* mt_dec2 */
            float *a = b->dec.a, *h = b->dec.b;
            float a0 = a[0], a1 = a[1], h0 = h[0], h1 = h[1], h2 = h[2], h3 = h[3], h4 = h[4], h5;
            h5 = h[5];
            for (i = 0; i < MT_BASS_RUN; i++) {
                float c = a1;
                a1 = a0;
                a0 = x[2 * i];
                h5 = h4; h4 = h3; h3 = h2; h2 = h1; h1 = h0; h0 = x[2 * i + 1];
                out[i] = 0.5f * c + 0.30245f * (h2 + h3) - 0.0617f * (h1 + h4) + 0.00925f * (h0 + h5);
            }
            a[0] = a0; a[1] = a1;
            h[0] = h0; h[1] = h1; h[2] = h2; h[3] = h3; h[4] = h4; h[5] = h5;
        }
        {
            mt_env_t e = b->aenv;
            const float a = b->dc.a;
            float z = b->dc.z;
            for (i = 0; i < MT_BASS_RUN; i++) {
                float y = out[i] * mt_env(&e) * vel;
                z += a * (y - z);
                out[i] = y - z;
            }
            b->dc.z = z;
            b->aenv.v = e.v;
            b->aenv.stage = e.stage;
        }
        b->g = b->g_to; b->dt1 = b->dt1_to; b->dt2 = b->dt2_to;
        if (b->swapped) {                        /* another sound under a note still ringing: its end runs into the new one, ~2 ms */
            b->swapped = 0;
            b->splice = b->last - out[0];
        }
        if (b->splice != 0.0f) {
            float y = b->splice;
            for (i = 0; i < MT_BASS_RUN; i++, y *= 0.965f)
                out[i] += y;
            b->splice = fm_fabsf(y) > 1e-5f ? y : 0.0f;
        }
        b->last = out[MT_BASS_RUN - 1];
    }
}
static inline float mt_bass_tick(mt_bass_t *b)   /* one at a time, for the offline programs */
{
    if (b->run_i == 0)
        mt_bass_render(b, b->run, MT_BASS_RUN);
    b->run_i = (b->run_i + 1) & (MT_BASS_RUN - 1);
    return b->run[(b->run_i + MT_BASS_RUN - 1) & (MT_BASS_RUN - 1)];
}

/* =================================================================== POLY === */
/* After the OB-Xa / OB-6 / SEM: two saws and a pulse per voice, a 12 dB state-variable filter that sings,
 * voices spread across the stereo field, analog drift. Plucks, arps, stabs and light pads. */
#define MT_POLY_VOICES 6

typedef struct {
    float saw1, saw2, pulse, pw, detune_cents;
    float cutoff_hz, res, keytrack, env_oct, vel_filter;
    float fa, fd, fs, fr;
    float aa, ad, as, ar;
    float spread;                                /* stereo width of the voices, 0..1 */
} mt_poly_patch_t;

typedef struct {
    mt_osc_t o1, o2, o3;
    mt_svf_t f;
    mt_env_t fenv, aenv;
    mt_drift_t d1, d2;
    float note, vel, pan;
    uint32_t age;
} mt_pvoice_t;

typedef struct {
    mt_poly_patch_t p;
    mt_pvoice_t v[MT_POLY_VOICES];
    uint32_t clock;
    float cut_oct;                               /* live: the cutoff macro, octaves */
} mt_poly_t;

static inline void mt_poly_init(mt_poly_t *s, const mt_poly_patch_t *p)
{
    int i;
    s->p = *p;
    for (i = 0; i < MT_POLY_VOICES; i++) {
        mt_pvoice_t *v = &s->v[i];
        v->d1.r.s = 0xA5A5u + 977u * (uint32_t)i;
        v->d2.r.s = 0x5A5Au + 613u * (uint32_t)i;
        v->o2.ph = 0.21f * (float)i;
        v->o3.ph = 0.53f;
        v->pan = ((float)(i % 3) - 1.0f) * ((i & 1) ? 1.0f : -1.0f) * 0.8f;
        mt_env_set(&v->fenv, p->fa, p->fd, p->fs, p->fr, MT_SR);
        mt_env_set(&v->aenv, p->aa, p->ad, p->as, p->ar, MT_SR);
    }
}

static inline void mt_poly_on(mt_poly_t *s, float note, float vel)
{
    int i, best = 0;
    uint32_t oldest = 0;
    for (i = 0; i < MT_POLY_VOICES; i++) {       /* a free voice, else the one released longest, else the oldest */
        mt_pvoice_t *v = &s->v[i];
        uint32_t a = s->clock - v->age + (v->aenv.stage == 0 ? 0x80000000u : v->aenv.stage == 3 ? 0x40000000u : 0u);
        if (a >= oldest) {
            oldest = a;
            best = i;
        }
    }
    s->v[best].note = note;
    s->v[best].vel = vel;
    s->v[best].age = s->clock;
    mt_env_gate(&s->v[best].fenv, 1);
    mt_env_gate(&s->v[best].aenv, 1);
}
static inline void mt_poly_off(mt_poly_t *s, float note)
{
    int i;
    for (i = 0; i < MT_POLY_VOICES; i++)
        if (s->v[i].note == note && s->v[i].aenv.stage && s->v[i].aenv.stage != 3) {
            mt_env_gate(&s->v[i].fenv, 0);
            mt_env_gate(&s->v[i].aenv, 0);
        }
}

static inline void mt_poly_tick(mt_poly_t *s, float *l, float *r)
{
    const mt_poly_patch_t *p = &s->p;
    float accl = 0.0f, accr = 0.0f;
    int i;
    s->clock++;
    for (i = 0; i < MT_POLY_VOICES; i++) {
        mt_pvoice_t *v = &s->v[i];
        float f, dt1, dt2, fe, ae, cut, x, y, pan;
        mt_svf_out_t o;
        if (v->aenv.stage == 0)
            continue;
        f = mt_mtof(v->note);
        dt1 = f * fm_exp2f(mt_drift(&v->d1, 5.0f) * (1.0f / 1200.0f)) * MT_INV_SR;
        dt2 = f * fm_exp2f((p->detune_cents + mt_drift(&v->d2, 5.0f)) * (1.0f / 1200.0f)) * MT_INV_SR;
        fe = mt_env(&v->fenv);
        ae = mt_env(&v->aenv);
        cut = p->cutoff_hz * fm_exp2f(p->env_oct * fe * (1.0f - p->vel_filter + p->vel_filter * v->vel) +
                                      p->keytrack * (v->note - 60.0f) * (1.0f / 12.0f) + s->cut_oct);
        x = p->saw1 * mt_saw(&v->o1, dt1) + p->saw2 * mt_saw(&v->o2, dt2) + p->pulse * mt_square(&v->o3, dt1, p->pw);
        o = mt_svf(&v->f, mt_sat(x * 0.7f) , mt_svf_g(cut, MT_SR), 2.0f - 2.0f * p->res);
        y = o.lp * ae * (0.6f + 0.4f * v->vel);
        pan = v->pan * p->spread;
        accl += y * (1.0f - pan) * 0.5f;
        accr += y * (1.0f + pan) * 0.5f;
    }
    *l = accl;
    *r = accr;
}
