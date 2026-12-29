/* SPDX-License-Identifier: MPL-2.0 */
/* DUSK's voices: dark house. A bass of one saw behind a low ladder (mt_bass, D_BASS), clean; drops of nearly pure sine; and a voice of up to
 * seven saws that is a far line, a slow one that slides, a pluck or a breath. The chord is BERLIN's (bp: its last three kinds), its clap and
 * its chimes too. Nothing here is a solo voice in the middle: every one of those was turned down. */
#pragma once

/* ------------------------------------------------------------------ bass --- */
/* one saw, no dirt, its partials fitted to 0 -5 -10 -11 -17 dB and then nothing much, gone before the next kick. DEEP darker and longer, WARM
 * opens faster and shuts, ROLL shorter: the engine gives it a second, lighter note. The four were approved as they are at TIMBRE 0.2 */
#define D_B(nm, cut, env, d_, s_, r_, fd_, fs_, kt, rs, db) {.name = nm, \
    .lo = {.saw1 = 1.0f, .cutoff_hz = (cut) * 0.90f, .res = rs, .drive = 0.48f, .keytrack = kt, .env_oct = (env) - 0.1f, .fa = 0.004f, .fd = fd_, .fs = fs_, .fr = r_, \
           .aa = 0.004f, .ad = d_, .as = s_, .ar = r_, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.1f, .post_drive = 1.0f, .gain_db = db}, \
    .hi = {.saw1 = 1.0f, .cutoff_hz = (cut) * 1.55f, .res = (rs) + 0.15f, .drive = 0.9f, .keytrack = kt, .env_oct = (env) + 0.5f, .fa = 0.004f, .fd = (fd_) * 1.4f, .fs = fs_, .fr = r_, \
           .aa = 0.004f, .ad = d_, .as = s_, .ar = r_, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.1f, .post_drive = 1.0f, .gain_db = (db) - 1.0f}, \
    .fifth_level = 0.0f}
enum { DB_ROUND, DB_DEEP, DB_WARM, DB_ROLL, DB_OWN };
static const mt_bass_sound_t D_BASS[DB_OWN] = {
    D_B("ROUND", 176.0f, 1.5f, 0.12f, 0.45f, 0.035f, 0.10f, 0.30f, 0.0f, 0.15f, 0.2f), D_B("DEEP", 107.0f, 1.5f, 0.16f, 0.60f, 0.045f, 0.12f, 0.40f, 0.0f, 0.20f, -1.0f),
    D_B("WARM", 150.0f, 1.8f, 0.12f, 0.45f, 0.040f, 0.055f, 0.25f, 0.0f, 0.12f, -0.1f), D_B("ROLL", 176.0f, 1.5f, 0.11f, 0.40f, 0.035f, 0.09f, 0.30f, 0.0f, 0.15f, -0.5f)};
static const float D_BLEN[DB_OWN] = {1.0f, 1.185f, 1.0f, 0.593f};         /* how long each holds what is written */

/* ----------------------------------------------------------------- drops --- */
/* a sine, a little higher on the right than on the left, and next to nothing else; gone in a tenth of a second, but for a thread */
#define DP_N 7
static struct { float a, b, wa, wb, up, e, t, v, l, r, fall; int lead; } dp[DP_N];
static uint32_t dp_at;
static struct { float up, e, t, len, tone; } dps = {.len = 0.10f};         /* a run's steps: the player's envelope; len, how much of it is the thread */
COLD static void dp_on(float note, float v, float pan, int lead)
{
    const float w = mt_mtof(note) * MT_INV_SR;
    int i = (int)(dp_at++ % DP_N);
    dp[i].wa = 0.9982f * w;
    dp[i].wb = 1.0018f * w;
    dp[i].a = dp[i].b = dp[i].up = 0.0f;
    dp[i].e = 1.0f - dps.len;
    dp[i].t = dps.len;
    dp[i].fall = 0.0045f;
    dp[i].v = v;
    dp[i].l = 1.0f - pan;
    dp[i].r = 1.0f + pan;
    dp[i].lead = lead;
}
/* added: to o[0], o[1] the arpeggio's, to o[2], o[3] the lead's */
static void dp_run(float *const *o, int n, float bend, float cut)
{
    const float pb = fm_exp2f(bend * (1.0f / 12.0f)), tone = cut == 0.0f ? dps.tone : fm_minf(1.9f, dps.tone * fm_exp2f(2.0f * cut)), ku = dps.up;
    int k, i;
    for (k = 0; k < DP_N; k++) {
        float *l = o[dp[k].lead ? 2 : 0], *r = o[dp[k].lead ? 3 : 1];
        const float wa = dp[k].wa * pb * (1.0f + dp[k].fall), wb = dp[k].wb * pb * (1.0f + dp[k].fall), g0 = dp[k].e + dp[k].t, h = tone * dp[k].v;
        const float gl = dp[k].v * dp[k].l, gr = dp[k].v * dp[k].r;
        float a = dp[k].a, b = dp[k].b, up = dp[k].up, g = g0, dg;
        if (g0 < 1e-4f)
            continue;
        dp[k].e *= dps.e;
        dp[k].t *= dps.t;
        dp[k].fall *= 0.9644f;
        dg = (dp[k].e + dp[k].t - g0) * (1.0f / CHUNK);
        for (i = 0; i < n; i++, g += dg) {
            float x = fm_sin_turns(a), y = fm_sin_turns(b), e;
            up += (1.0f - up) * ku;
            e = g * up * up;
            l[i] += gl * e * (x + h * (0.5f - x * x));          /* (its second: a square, cheaper than a sine) */
            r[i] += gr * e * (y + h * (0.5f - y * y));
            a += wa; if (a >= 1.0f) a -= 1.0f;
            b += wb; if (b >= 1.0f) b -= 1.0f;
        }
        dp[k].a = a; dp[k].b = b; dp[k].up = up;
    }
}

/* ------------------------------------------------------------------ saws --- */
/* HAZE seven far apart that wander, and air: a line that smears. SLIDE four, that go from note to note. WATER a pluck. BREATH two saws and a
 * breath that come in slowly and go, their pitch leaning on a slow triangle */
enum { SV_HAZE, SV_SLIDE, SV_WATER, SV_BREATH };
static const struct { uint8_t n; float det, wid, sub, air, a, d, s, r, fd, fs, cut, env, key, k1, wander, vib, vib_hz, glide, g; } SV[4] = {
    {7, 32.0f, 1.0f, 0.0f, 0.50f, 0.70f, 1.0f, 0.90f, 1.20f, 1.0f, 1.0f, 3000.0f, 0.0f, 0.20f, 1.8f, 60.0f, 14.0f, 2.3f, 0.015f, 0.378f},
    {4, 7.0f, 0.7f, 0.10f, 0.05f, 0.12f, 1.0f, 0.95f, 0.50f, 1.0f, 0.90f, 1000.0f, 0.5f, 0.40f, 1.8f, 10.0f, 13.0f, 0.6f, 0.13f, 0.50f},
    {3, 9.0f, 0.8f, 0.20f, 0.03f, 0.004f, 0.13f, 0.08f, 0.12f, 0.11f, 0.04f, 520.0f, 2.2f, 0.40f, 1.7f, 9.0f, 0.0f, 1.0f, 0.0f, 0.577f},
    {2, 9.0f, 0.8f, 0.15f, 0.10f, 0.055f, 0.55f, 0.0f, 0.60f, 0.45f, 0.0f, 620.0f, 1.7f, 0.35f, 1.8f, 9.0f, 16.0f, 0.75f, 0.0f, 0.707f}};
#define SV_N 5                                   /* the first the lead's; the others the arpeggio's, or a chord's */
typedef struct { float ph[7], w[7], wt[7], sb[2], hz, to, e, fe, v, vib, in; int kind, on, st, cut; mt_svf_t f[4]; } sv_t;
static sv_t sv[SV_N];
static struct { float e_a, e_d, e_s, e_r, cut, ch; } svs = {1, 1, 0, 1, 0, 0.45f};
static mt_rng_t d_rng = {0xD05Cu};
static uint32_t sv_at;
COLD static void sv_on(int i, int kind, float note, float v)
{
    sv_t *s = &sv[i];
    if (s->kind != kind || s->e < 1e-3f) {
        s->kind = kind;
        s->hz = 0.0f;
        s->e = s->fe = 0.0f;
    }
    s->to = mt_mtof(note) * MT_INV_SR;
    if (s->hz <= 0.0f || SV[kind].glide <= 0.0f)
        s->hz = s->to;
    s->v = v;
    s->on = s->st = 1;
    s->cut = 0;
    s->vib = s->in = 0.0f;
}
/* the air, once a run for them all: each voice reads it its own way (turned over, from the end), so they do not add up as one */
static float sv_nz[2][CHUNK];
static void sv_air(void)
{
    static float z0, z1;
    int i;
    for (i = 0; i < CHUNK; i++) {
        sv_nz[0][i] = z0 += (mt_randf(&d_rng) - z0) * 0.3f;
        sv_nz[1][i] = z1 += (mt_randf(&d_rng) - z1) * 0.3f;
    }
}
/* a run of one voice, added to l and r */
static void sv_run(sv_t *s, float *l, float *r, int n, float bend, float cut_oct)
{
    static mt_ramp_t rl, rr;
    float x[CHUNK], y[CHUNK], e0 = s->e, ka, q, w, fc, g, dg, air;
    const int m = SV[s->kind].n;
    mt_svfc_t c1, c2;
    int i, j;
    if (!s->on && s->e < 1e-4f) {
        s->e = 0.0f;
        return;
    }
    if (s->on) {
        ka = fm_minf(1.0f, (float)n * MT_INV_SR / (0.4f * SV[s->kind].a * svs.e_a));
        if (s->st == 1) {
            s->e += (1.25f - s->e) * ka;
            s->fe += (s->v - s->fe) * fm_minf(1.0f, 1.5f * ka);
            if (s->e >= 1.0f) {
                s->e = 1.0f;
                s->st = 2;
            }
        } else {
            s->e += (fm_clampf(SV[s->kind].s + 0.5f * svs.e_s, 0.0f, 1.0f) - s->e) * fm_minf(1.0f, (float)n * MT_INV_SR / (SV[s->kind].d * svs.e_d));
            s->fe += (SV[s->kind].fs * s->v - s->fe) * fm_minf(1.0f, (float)n * MT_INV_SR / (SV[s->kind].fd * svs.e_d));
        }
    } else {
        ka = fm_minf(0.5f, (float)n * MT_INV_SR / (SV[s->kind].r * svs.e_r));
        s->e -= s->e * ka;
        s->fe -= s->fe * ka;
    }
    if (s->cut) {                                /* (another preset has come: gone in a block) */
        s->e *= 0.4f;
        s->on = 0;
        s->cut = s->e > 1e-3f;
    }
    if (SV[s->kind].glide > 0.0f)
        s->hz += (s->to - s->hz) * fm_minf(1.0f, (float)n * MT_INV_SR / SV[s->kind].glide);
    s->vib += SV[s->kind].vib_hz * (float)n * MT_INV_SR;
    if (s->vib >= 1.0f)
        s->vib -= 1.0f;
    s->in = fm_minf(1.0f, s->in + 3.0f * (float)n * MT_INV_SR);
    q = s->vib < 0.25f ? 4.0f * s->vib : s->vib < 0.75f ? 2.0f - 4.0f * s->vib : 4.0f * s->vib - 4.0f;
    w = s->hz * fm_exp2f(bend * (1.0f / 12.0f)) * (1.0f + 0.000578f * SV[s->kind].vib * q * s->in);
    for (j = 0; j < m; j++) {
        const float at = (2.0f * (float)j / (float)(m - 1) - 1.0f), p = SV[s->kind].wid * (j & 1 ? at : -at);
        if (mt_randf(&d_rng) > 0.976f)
            s->wt[j] = mt_randf(&d_rng);
        s->w[j] += (s->wt[j] - s->w[j]) * 0.0044f;
        mt_pad_saw(&rl, &rr, &s->ph[j], w * (1.0f + 0.000578f * (at * SV[s->kind].det * (0.4f + 1.3333f * svs.ch) + SV[s->kind].wander * s->w[j])), SV[s->kind].g, 0.0f, 1.0f - p, 1.0f + p);
    }
    if (SV[s->kind].sub > 0.0f) {
        mt_pad_saw(&rl, &rr, &s->sb[0], 0.5f * w, SV[s->kind].sub, 0.0f, 1.0f, 1.0f);
        mt_pad_saw(&rl, &rr, &s->sb[1], 0.5f * w, SV[s->kind].sub, 0.0f, -1.0f, -1.0f);
    }
    mt_ramp_out(&rl, x);
    mt_ramp_out(&rr, y);
    air = SV[s->kind].air;
    {
        const int k = (int)(s - sv), d = k == 2 || k == 3 ? -1 : 1;
        const float *p = sv_nz[k & 1] + (d < 0 ? n - 1 : 0), *q2 = sv_nz[!(k & 1)] + (d < 0 ? n - 1 : 0), ar = k & 1 || k == 4 ? -air : air;
        for (i = 0; i < n; i++, p += d, q2 += d) {
            x[i] += air * *p;
            y[i] += ar * *q2;
        }
    }
    fc = SV[s->kind].cut * fm_exp2f(SV[s->kind].key * fm_log2f(s->hz * (MT_SR / 261.6f)) + SV[s->kind].env * s->fe + svs.cut + cut_oct + 0.8f * (svs.ch - 0.45f));
    c1 = mt_svf_c(fm_clampf(fc, 40.0f, 14000.0f), SV[s->kind].k1);
    c2 = mt_svf_c(fm_clampf(fc, 40.0f, 14000.0f), 2.0f);
    mt_svf_run_lp(&s->f[0], &c1, x, n); mt_svf_run_lp(&s->f[1], &c2, x, n);
    mt_svf_run_lp(&s->f[2], &c1, y, n); mt_svf_run_lp(&s->f[3], &c2, y, n);
    g = 0.45f + 0.55f * s->v;
    dg = (s->e - e0) * g * (1.0f / (float)n);
    for (i = 0, g *= e0; i < n; i++, g += dg) {
        l[i] += g * x[i];
        r[i] += g * y[i];
    }
}
static void sv_off(int from, int to) { while (from < to) sv[from++].on = 0; }

/* the pads: where each one's door is, Hz (from BP_ORGAN on); and how far the kick pushes each preset down */
static const float DU_OPEN[6] = {900.0f, 900.0f, 900.0f, 640.0f, 330.0f, 900.0f}, DU_DUCK[NS_PADS] = {0.85f, 0.75f, 0.93f, 0.75f, 0.60f, 0.80f, 0.80f};

/* what the synth's presets are: each part's voice and level, what goes to the hall and to the echo, how far the kick pushes it. The first five
 * lead with what they were liked for: BLOOM and WATER the arpeggio, HAZE and SWELL the line, BREATH its chords; the other part, behind */
static const struct { uint8_t arp, lead; float ga, gl, ha, hl, ea, el, da, dl; } D_SYN[NS_SYNTH] = {
    {0, 0, 1.00f, 0.70f, 0.58f, 0.70f, 0.40f, 0.45f, 0.25f, 0.25f}, {0, 1 + SV_HAZE, 0.28f, 0.225f, 0.75f, 1.30f, 0.45f, 0.50f, 0.25f, 0.20f},
    {0, 1 + SV_SLIDE, 0.28f, 0.16f, 0.75f, 0.60f, 0.45f, 0.25f, 0.25f, 0.50f}, {1 + SV_WATER, 1 + SV_WATER, 0.58f, 0.60f, 0.32f, 0.45f, 0.40f, 0.40f, 0.45f, 0.35f},
    {1 + SV_BREATH, 1 + SV_BREATH, 0.33f, 0.36f, 0.50f, 0.60f, 0.45f, 0.45f, 0.40f, 0.30f}, {0, 9, 0.5f, 1.0f, 0.75f, 0.50f, 0.45f, 0.40f, 0.25f, 0.25f},
    {0, 9, 0.5f, 1.0f, 0.75f, 0.50f, 0.45f, 0.40f, 0.25f, 0.25f}, {0, 9, 0.5f, 1.0f, 0.75f, 0.60f, 0.45f, 0.45f, 0.25f, 0.25f}, {0, 9, 0.5f, 1.0f, 0.75f, 0.50f, 0.45f, 0.50f, 0.25f, 0.25f}};

COLD static void dusk_quiet(void)
{
    int i;
    for (i = 0; i < DP_N; i++)
        dp[i].e = dp[i].t = 0.0f;
    for (i = 0; i < SV_N; i++) {
        sv[i].e = sv[i].fe = 0.0f;
        sv[i].on = 0;
    }
}
COLD static void dusk_init(void)
{
    int i, j;
    for (i = 0; i < SV_N; i++) {
        for (j = 0; j < 7; j++)
            sv[i].ph[j] = 0.5f + 0.5f * mt_randf(&d_rng);
        sv[i].sb[1] = 0.5f;
    }
    dusk_quiet();
}
