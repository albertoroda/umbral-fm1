/* SPDX-License-Identifier: MPL-2.0 */
/* NOVA: the second bank's sounds. The big room after midnight: a kick with a knock, a bass that rolls under it, a wall of saws that
 * sings low in the drop and high and long in the break, and stabs that answer it. What it plays: tune.h; how it is mixed: engine.c. */
#pragma once
static const mt_kick_patch_t NV_KICK[2] = {
    {.f_end = 49.0f, .f_start = 165.0f, .sweep_s = 0.024f, .decay_s = 0.062f, .snap_hz = 360.0f, .click = 0.34f, .drive = 2.1f, .hold_s = 0.034f, .knock = 0.40f, .knock_hz = 460.0f, .lp_hz = 7800.0f},
    {.f_end = 49.0f, .f_start = 190.0f, .sweep_s = 0.028f, .decay_s = 0.085f, .snap_hz = 700.0f, .click = 0.30f, .drive = 2.2f, .hold_s = 0.028f, .knock = 0.40f, .knock_hz = 600.0f, .lp_hz = 7500.0f}};
static const mt_kit_t NV_KIT = {&NV_KICK[0], &NV_KICK[1], MT_HAT_DENSE, 1200.0f, 0.13f, 1.0f, 0.10f, 1.0f};
/* it rolls: short, low, the same every time */
static const mt_bass_sound_t NV_BASS = {.name = "ROLLER",
    .lo = {.noise = 0.003f, .post_drive = 1.4f, .saw1 = 0.40f, .saw2 = 0.0f, .sub = 1.0f, .sub_tri = 1, .detune_cents = 5.0f, .keytrack = 0.6f, .cutoff_hz = 170.0f, .res = 0.12f, .drive = 1.8f, .env_oct = 1.1f,
           .fa = 0.001f, .fd = 0.09f, .fs = 0.2f, .fr = 0.05f, .aa = 0.002f, .ad = 0.2f, .as = 0.85f, .ar = 0.035f, .glide_s = 0.03f, .vel_filter = 0.5f, .lfo_hz = 0.11f, .lfo_oct = 0.15f},
    .hi = {.noise = 0.003f, .post_drive = 1.8f, .saw1 = 0.50f, .saw2 = 0.0f, .sub = 1.0f, .sub_tri = 1, .detune_cents = 5.0f, .keytrack = 0.6f, .cutoff_hz = 215.0f, .res = 0.14f, .drive = 2.3f, .env_oct = 1.3f,
           .fa = 0.001f, .fd = 0.09f, .fs = 0.2f, .fr = 0.05f, .aa = 0.002f, .ad = 0.2f, .as = 0.85f, .ar = 0.035f, .glide_s = 0.03f, .vel_filter = 0.5f, .lfo_hz = 0.11f, .lfo_oct = 0.15f},
    .fifth_level = -1.0f, .fifth_cents = 3.0f};
/* the pedal over it: low, driven, all front */
static const mt_bass_sound_t NV_SEQ = {.name = "SUPERSAW",
    .lo = {.noise = 0.004f, .post_drive = 2.0f, .saw1 = 0.8f, .saw2 = 0.55f, .sub = 0.6f, .detune_cents = 11.0f, .keytrack = 0.4f, .cutoff_hz = 230.0f, .res = 0.30f, .drive = 2.6f, .env_oct = 3.0f,
           .fa = 0.001f, .fd = 0.13f, .fs = 0.0f, .fr = 0.06f, .aa = 0.0015f, .ad = 0.3f, .as = 0.35f, .ar = 0.045f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.06f, .lfo_oct = 0.5f},
    .hi = {.noise = 0.004f, .post_drive = 2.6f, .saw1 = 0.8f, .saw2 = 0.65f, .sub = 0.6f, .detune_cents = 14.0f, .keytrack = 0.4f, .cutoff_hz = 290.0f, .res = 0.38f, .drive = 3.2f, .env_oct = 3.5f,
           .fa = 0.001f, .fd = 0.16f, .fs = 0.0f, .fr = 0.06f, .aa = 0.0015f, .ad = 0.3f, .as = 0.35f, .ar = 0.045f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.06f, .lfo_oct = 0.5f},
    .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f};
/* the pads: a wide wall behind everything (its level and how open it is follow the song: engine.c) */
static const mt_pad_sound_t NV_PAD = {0.35f, 0.9f, 0.9f, 1.0f, 0.5f, 0.0f, 0.0f, 22.4f, 0.25f, 0.05f, 1.0f};
/* ---- the lead: one note on fourteen saws (six on it, four an octave up, four an octave down), made and bent at twice the rate so
 * the edge it gets is harmonics and not hash: two filters that open with the note and go on opening while it is held, a soft drive for
 * the body, a hard one for what lies above 650 Hz, air that follows it, and two bands brought to a level */
#define SS_N 14
typedef struct { mt_svf_t f[2], h, t; mt_lp1_t split, top, top2, air, air2, lv; mt_dec2_t d; mt_rng_t r; } ss_ch_t;
static struct {
    float ph[SS_N], note, target, glide, amp, rel, fe, age, vel, lfo, vib, gph, env_h, env_l, gh, gl_, g_was, edge;
    int on, mode, hit, fif;
    ss_ch_t c[2];
    float hp, roof, open, oct_up, oct_dn, det, gstep;     /* how it stands: the engine sets these once a block */
    float k_att, k_ring, k_fd, k_sus, k_dec, drive;       /* its envelope: up (of a run), an answer's ring, the filter's fall (s), the level it falls to, how fast (s); the edge */
    float hi;                                    /* the level its top is brought to */
    float cut_oct, bend, lvl;                    /* the movements'; where the fall is */
} ss;
COLD static void ss_init(void)
{
    mt_rng_t r = {0xA57E1u};
    int i;
    for (i = 0; i < SS_N; i++)
        ss.ph[i] = 0.5f + 0.5f * mt_randf(&r);
    ss.gh = ss.gl_ = ss.g_was = 1.0f;
    ss.hp = 150.0f;
    ss.roof = 9000.0f;
    ss.k_att = 0.28f; ss.k_ring = 0.0034f; ss.k_fd = 0.30f; ss.k_sus = ss.lvl = 1.0f; ss.k_dec = 0.5f; ss.drive = 0.34f; ss.hi = 0.19f;
    ss.rel = 0.005f; ss.det = 13.0f; ss.oct_up = 0.35f; ss.oct_dn = 1.0f;
    for (i = 0; i < 2; i++) {
        ss.c[i].r = (mt_rng_t){0x5EED1u + 7919u * (uint32_t)i};
        mt_lp1_hz(&ss.c[i].split, 650.0f, 2.0f * MT_SR);
        mt_lp1_hz(&ss.c[i].top, 9000.0f, 2.0f * MT_SR);
        mt_lp1_hz(&ss.c[i].top2, 11000.0f, 2.0f * MT_SR);
        mt_lp1_hz(&ss.c[i].air2, 5500.0f, MT_SR);
        mt_lp1_hz(&ss.c[i].air, 3800.0f, MT_SR);
        mt_lp1_hz(&ss.c[i].lv, 2300.0f, MT_SR);
    }
}
/* how: 0 struck, 4 slides there from the last, 6 and 7 chopped, at thirty-seconds and sixteenths, 8 the answer: a stab of root,
 * fifth and octave over the octave below, that closes slowly and rings; fif: its fifth is in the key */
COLD static void ss_on(float note, float vel, int how, int fif)
{
    if (ss.amp < 0.02f && how != 4)
        ss.note = note;
    ss.target = note;
    ss.glide = how == 4 ? 0.075f : 0.006f;
    ss.on = 1;
    ss.mode = how >= 6 ? how : 0;
    ss.fif = how == 8 && fif;
    ss.vel = vel;
    if (how != 4) {
        ss.fe = ss.lvl = 1.0f;
        ss.age = ss.gph = 0.0f;
        ss.hit = 3;
        ss.edge = how == 8 ? 1.0f : 0.0f;    /* (the answer's bite) */
    } else
        ss.fe = fm_maxf(ss.fe, 0.45f);
}
static void ss_render(float *l, float *r, int n)
{
    static const float DET[6] = {-1.0f, -0.55f, -0.17f, 0.21f, 0.60f, 1.0f}, PAN[6] = {-0.85f, 0.6f, 0.0f, 0.0f, -0.6f, 0.85f};
    static mt_ramp_t sl, sr;
    int at, i, q, c, h;
    for (at = 0; at < n; at += MT_PAD_RUN, l += MT_PAD_RUN, r += MT_PAD_RUN) {
        static float x[2][2 * MT_PAD_RUN];
        const float dt = MT_PAD_RUN * MT_INV_SR;
        float a0 = ss.amp, a1, f, cut;
        mt_svfc_t ch = mt_svf_c(ss.hp, 1.4f);
        if (ss.hit) {                            /* struck again: a breath of two milliseconds before it */
            ss.hit--;
            a1 = a0 * 0.35f;
        } else
            a1 = a0 + (ss.on ? (ss.lvl - a0) * ss.k_att : -a0 * (ss.mode == 8 ? ss.k_ring : ss.rel));
        ss.amp = a1;
        if (a0 < 1e-4f && a1 < 1e-4f) {
            for (q = 0; q < MT_PAD_RUN; q++) l[q] = r[q] = 0.0f;
            continue;
        }
        ss.note += (ss.target - ss.note) * fm_minf(1.0f, dt / ss.glide);
        ss.fe *= 1.0f - dt / ss.k_fd;
        ss.lvl += (ss.k_sus - ss.lvl) * fm_minf(1.0f, dt / ss.k_dec);
        ss.edge *= 1.0f - dt / 0.045f;
        ss.age += dt;
        ss.lfo += 0.23f * dt; if (ss.lfo >= 1.0f) ss.lfo -= 1.0f;
        ss.vib += 5.1f * dt; if (ss.vib >= 1.0f) ss.vib -= 1.0f;
        f = mt_mtof(ss.note + ss.bend + 0.09f * fm_clampf(2.0f * (ss.age - 0.35f), 0.0f, 1.0f) * fm_sin_turns(ss.vib)) * MT_INV_SR * 0.5f;
        for (h = 0; h < 2; h++) {
            float p0 = h ? 0.5f * (a0 + a1) : a0, dp = 0.5f * (a1 - a0) * (1.0f / MT_PAD_RUN);
            for (i = 0; i < SS_N; i++) {
                int k = i < 6 ? i : i < 10 ? 1 + (i - 6) : 1 + (i - 10);
                float lv = 0.2f * (i < 6 ? 1.0f : i < 10 ? (ss.mode == 8 ? 0.8f : ss.oct_up) : ss.oct_dn), pan = (i < 10 ? 1.0f : 0.0f) * PAN[k] * (i >= 6 && i < 10 ? -1.0f : 1.0f);
                float d = (i < 6 ? f : i < 10 ? (ss.fif && (i & 1) == 0 ? 1.4983f : 2.0f) * f : 0.5f * f) * (1.0f + DET[k] * ss.det * (i < 10 ? 1.0f : 0.6f) * 0.000578f);
                mt_pad_saw(&sl, &sr, &ss.ph[i], d, lv * p0, lv * dp, 1.0f - pan, 1.0f + pan);
            }
            mt_ramp_out(&sl, x[0] + h * MT_PAD_RUN);
            mt_ramp_out(&sr, x[1] + h * MT_PAD_RUN);
        }
        for (c = 0; c < 2; c++) {
            ss_ch_t *s = &ss.c[c];
            float *o = c ? r : l;
            mt_svfc_t c1, c2;
            cut = 620.0f * fm_exp2f(ss.open + ss.cut_oct + ss.edge + (ss.mode == 8 ? -0.75f : 0.0f) + (ss.mode == 8 ? 2.3f : 2.0f) * ss.fe * ss.vel + (ss.mode == 8 ? 0.0f : 0.9f) * fm_minf(1.0f, 0.7f * ss.age) + 0.35f * fm_sin_turns(ss.lfo + 0.25f * (float)c < 1.0f ? ss.lfo + 0.25f * (float)c : ss.lfo - 0.75f)
                                    + 0.5f * (ss.note - 60.0f) * (1.0f / 12.0f));
            cut = 0.5f * fm_minf(15000.0f, cut);
            c1 = mt_svf_c(cut, 1.7f);
            c2 = mt_svf_c(cut, 0.72f);
            mt_svf_run_lp(&s->f[0], &c1, x[c], 2 * MT_PAD_RUN);
            mt_svf_run_lp(&s->f[1], &c2, x[c], 2 * MT_PAD_RUN);
            for (q = 0; q < MT_PAD_RUN; q++) {
                float y[2], z;
                for (h = 0; h < 2; h++) {
                    float v = x[c][2 * q + h], lo = mt_lp1(&s->split, v), hi = v - lo;
                    y[h] = mt_lp1(&s->top2, mt_lp1(&s->top, 0.62f * mt_sat(1.7f * lo) + ss.drive * mt_sat(5.5f * hi)));
                }
                z = mt_dec2(&s->d, y[0], y[1]);
                o[q] = z + 0.5f * fm_fabsf(z) * mt_lp1(&s->air2, mt_hp1(&s->air, mt_randf(&s->r)));
            }
            mt_svf_run_hp(&s->h, &ch, o, MT_PAD_RUN);
        }
        {                                        /* the two bands */
            static float hi[2][MT_PAD_RUN];
            float ph = 0.0f, pl = 0.0f, h0 = ss.gh, l0 = ss.gl_, dh, dl, gh, gl;
            for (c = 0; c < 2; c++) {
                float *o = c ? r : l;
                for (q = 0; q < MT_PAD_RUN; q++) {
                    float z = mt_lp1(&ss.c[c].lv, o[q]);
                    hi[c][q] = o[q] - z;
                    o[q] = z;
                    ph += hi[c][q] * hi[c][q];
                    pl += z * z;
                }
            }
            ph *= 1.0f / (2 * MT_PAD_RUN); pl *= 1.0f / (2 * MT_PAD_RUN);
            ss.env_h += (ph - ss.env_h) * (ph > ss.env_h ? 0.2f : 0.02f);
            ss.env_l += (pl - ss.env_l) * (pl > ss.env_l ? 0.2f : 0.02f);
            gh = fm_clampf(ss.hi / fm_sqrtf(ss.env_h + 1e-5f), 0.5f, 2.2f);
            gl = fm_clampf(0.26f / fm_sqrtf(ss.env_l + 1e-5f), 0.6f, 1.4f);
            ss.gh += (gh - ss.gh) * 0.08f; ss.gl_ += (gl - ss.gl_) * 0.08f;
            dh = (ss.gh - h0) * (1.0f / MT_PAD_RUN); dl = (ss.gl_ - l0) * (1.0f / MT_PAD_RUN);
            for (q = 0; q < MT_PAD_RUN; q++, h0 += dh, l0 += dl) {
                l[q] = l[q] * l0 + hi[0][q] * h0;
                r[q] = r[q] * l0 + hi[1][q] * h0;
            }
        }
        {
            const mt_svfc_t ct = mt_svf_c(ss.roof, 1.2f);
            mt_svf_run_lp(&ss.c[0].t, &ct, l, MT_PAD_RUN);
            mt_svf_run_lp(&ss.c[1].t, &ct, r, MT_PAD_RUN);
        }
        for (q = 0; q < MT_PAD_RUN; q++) {
            float m = (ss.mode == 6 || ss.mode == 7) && ss.gph >= 0.6f ? 0.10f : 1.0f;
            ss.gph += ss.gstep;
            if (ss.gph >= 1.0f) ss.gph -= 1.0f;
            ss.g_was += (m - ss.g_was) * 0.018f;
            m = ss.g_was * (0.7f + 0.3f * ss.vel) * (ss.mode == 8 ? 0.82f : 1.0f);
            l[q] *= m;
            r[q] *= m;
        }
    }
}
