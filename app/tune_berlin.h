/* SPDX-License-Identifier: MPL-2.0 */
/* BERLIN: what it plays (tune.h's helpers, its own taste). A tune of two bars that hangs from the fifth and comes down to the root, over
 * and over, while a chord a bar goes by under it; the chord is struck in threes against the four; the bass keeps off the beat. The
 * chord's rhythm, two bars, lives in the cells the first bank's lead has (a cell every two steps, off 1 the second of them; deg: how much
 * of the hit goes to the echo, tenths); the tune in the tune's. */
#pragma once

/* its chords, as steps of the scale from the home A: close to the first one, so the hand hardly moves */
static const int8_t B_CH[7][4] = {{0, 2, 4, 7}, {1, 3, 5, 8}, {-1, 2, 4, 6}, {0, 3, 5, 7}, {-1, 1, 4, 6}, {0, 2, 5, 7}, {-1, 1, 3, 6}};
static inline int berlin_chord(int ch, int j)
{
    int d = B_CH[ch][j];
    if (TURNED[ctl.scale % NSCALES] == ch && (d - ch + 24) % 7 == 0)         /* (as nova_chord) */
        d++;
    return 57 + scale(d, ch);
}
static inline int berlin_note(int d, int ch) { return 69 + scale(d, ch); }
static inline int berlin_metal(int d, int ch) { return 93 + scale(d, ch); }

#define AB (CF_A | CF_B)
#define N_(at, l, v, d, e, fl) [at] = {fl, (uint8_t)((l) * 8.0f + 0.5f), v, 0, d, e}
#define H_(at, l, v, snd) [(at) / 2] = {AB, (uint8_t)((l) * 6.4f + 0.5f), v, (at) & 1, snd, snd}
#define T0 {N_(0, 3, 100, 4, 4, AB), N_(4, 1.7f, 80, 2, 2, AB), N_(6, 3, 90, 1, 1, AB), N_(10, 4.5f, 85, 0, 0, AB)}
#define T1 {N_(0, 3, 95, 4, 4, AB), N_(4, 1.7f, 80, 2, 2, AB), N_(6, 4, 90, -1, -1, AB), N_(11, 2.4f, 80, 1, 1, AB), N_(14, 1.8f, 55, 0, 0, AB)}
static const song_t SONG_BERLIN = {
    .bass = {N_(2, 1.65f, 100, 0, 0, AB), N_(6, 1.65f, 95, 0, 0, AB), N_(9, .8f, 50, 0, 7, CF_B), N_(10, 1.65f, 100, 0, 0, AB), N_(13, .8f, 60, 0, 0, CF_A),
             N_(14, 1.65f, 100, 0, 0, AB), N_(15, .8f, 50, 0, 4, CF_B)},
    .seq = {N_(1, 1, 55, 4, 4, AB), N_(5, 1, 70, 7, 7, AB), N_(8, 1, 95, 2, 2, AB)},
    .lead = {H_(0, 2, 85, 0), H_(3, 1, 60, 0), H_(6, 3, 100, 10), H_(11, 1, 55, 0), H_(14, 2, 80, 6), H_(16, 2, 80, 0), H_(19, 1, 60, 0), H_(22, 3, 100, 10),
             H_(27, 1, 50, 0), H_(30, 1, 75, 10)},
    .prog = {0, 0, 5, 4}, .n = 11, .tom = 0, .dr = {.lv = {100, 100, 100, 100, 100, 100, 100, 100}},
    .tune = {T0, T1, T0, T1, T0, T1, T0, T1}};
#undef N_
#undef H_
#undef T0
#undef T1

/* ---------------------------------------------------------- the generator --- */
static uint8_t was_br_, was_bs, was_bt, was_bu, was_bh = 0, was_bp, was_bm;

/* four chords of a bar: home twice more often than not, then down */
static const uint8_t B_PROG[14][4] = {{0, 0, 5, 4}, {0, 0, 5, 6}, {0, 5, 2, 6}, {0, 3, 5, 4}, {0, 0, 3, 4}, {0, 6, 5, 4}, {0, 5, 3, 4}, {0, 0, 2, 6}, {0, 2, 5, 4}, {0, 4, 5, 3},
                                      {0, 0, 5, 3}, {0, 6, 3, 5}, {0, 5, 0, 4}, {0, 3, 0, 5}};
/* the chord's two bars: A long and into the echo, b shorter, c a touch; one to every two steps at the most */
static const char *const B_HIT[10] = {"b--c--A----c--b-b--c--A----c--b-", "--b---A---b---A---b---A---b---A-", "A--b--A--b--c---A--b--A--b----b-", "b-----A-------b-b-----A----c--A-",
                                      "--A--c--A-----b---A--c--A----c--", "A-------b--A------c--A----b-----", "b--b--A--b--b---b--b--A---c---A-", "---A--b---A--b-----A--b---A-----",
                                      "A-----c---A---b-------A---c---b-", "--A-----b-A-------A-----b-A--c--"};
COLD static void berlin_prog(song_t *s)
{
    const uint32_t p = pick(14, &was_bp), sc = ctl.scale % NSCALES;
    const uint8_t *g = sc && rnd(2) ? PROG_OWN[sc - 1u][rnd(5)] : B_PROG[p];
    const char *h = B_HIT[pick(10, &was_bh)];
    uint32_t i, k;
    for (k = 0; k < 3u && g[k]; k++) { }         /* home first */
    for (i = 0; i < 4u; i++)
        s->prog[i] = g[(k + i) & 3u];
    for (i = 0; i < 16u; i++)
        s->lead[i] = (cell_t){0};
    for (i = 0; i < 32u; i++)
        if (h[i] != '-') {
            cell_t *c = &s->lead[i / 2u];
            c->f = AB;
            c->off = i & 1u;
            c->len = h[i] == 'A' ? 19 : h[i] == 'b' ? 13 : 6;
            c->vel = (uint8_t)(h[i] == 'A' ? 100 : h[i] == 'b' ? 80 : 55);
            c->deg = c->alt = (int8_t)(h[i] == 'A' ? 10 : h[i] == 'b' && i % 16u ? 5 : 0);
        }
}

/* the bass: A round, b lighter, c a touch; the second of every two bars has a turn */
static const char *const B_BRHY[10] = {"--A---A---A--cA-", "--A---A--cA---A-", "--Ab--A---Ab--A-", "--A--b--A-A---A-", "--A---A-c-A--bA-",
                                       "---A--A---A--bA-", "--A--cA--cA--cA-", "--A---b---A---b-", "--Ac--Ac--Ac--A-", "--A---A----A--A-"};
static const int8_t B_BTURN[8][6] = {{9, 7, 15, 4}, {15, 4}, {13, 7, 15, 4}, {14, 4, 15, 2}, {11, 7}, {14, -1}, {10, 2, 14, 4}, {13, 2, 15, -1}};
COLD static void berlin_bass(song_t *s)
{
    const char *r = B_BRHY[pick(10, &was_br_)];
    const int8_t *t = B_BTURN[pick(8, &was_bt)];
    int i, k;
    for (i = 0; i < 16; i++) {
        cell_t c = {0};
        if (r[i] != '-') {
            c.f = AB;
            c.vel = (uint8_t)(r[i] == 'A' ? 95 + rnd(6) : r[i] == 'b' ? 72 : 55);
            c.len = (uint8_t)((r[i] == 'A' && (i == 15 || r[i + 1] == '-')) ? 13 : 6);
        }
        for (k = 0; k < 6 && t[k]; k += 2)
            if (t[k] == i) {
                if (!c.f)
                    c = (cell_t){CF_B, 6, 52, 0, 0, 0};
                c.alt = t[k + 1];
            }
        s->bass[i] = c;
    }
    s->ped = 0;
}

/* the metal: a few steps of an odd length, so it never falls in the same place; one of them rings */
COLD static void berlin_seq(song_t *s)
{
    static const uint8_t LEN[6] = {11, 7, 13, 9, 11, 15}, AT[6][4] = {{1, 5, 8, 8}, {2, 5, 5, 5}, {1, 4, 9, 11}, {3, 7, 7, 7}, {2, 6, 9, 9}, {1, 6, 10, 13}};
    static const int8_t D[4] = {0, 2, 4, 7};
    const uint32_t m = pick(6, &was_bm), ring = rnd(4);
    uint32_t i;
    s->n = LEN[m];
    for (i = 0; i < 16u; i++)
        s->seq[i] = (cell_t){0};
    for (i = 0; i < 4u; i++) {
        cell_t *c = &s->seq[AT[m][i]];
        c->f = AB;
        c->len = 8;
        c->vel = (uint8_t)(i == ring ? 95 : 50 + 5 * rnd(6));
        c->deg = c->alt = D[rnd(4)];
    }
}

/* the tune: a bar that comes down, and the same one that comes down further and climbs back to rest. Low, few notes, hardly a leap */
static const struct { uint8_t n, at[5]; } B_RHY1[10] = {{4, {0, 4, 6, 10}}, {4, {0, 3, 6, 11}}, {4, {0, 6, 8, 12}}, {3, {0, 6, 12}}, {5, {0, 3, 6, 8, 12}}, {4, {2, 6, 8, 12}},
                                                          {4, {0, 4, 7, 12}}, {5, {0, 2, 6, 10, 12}}, {4, {3, 6, 10, 14}}, {4, {0, 6, 10, 13}}},
                                         B_RHY2[8] = {{5, {0, 4, 6, 11, 14}}, {4, {0, 6, 8, 12}}, {4, {0, 3, 6, 12}}, {5, {0, 3, 6, 10, 14}}, {3, {0, 6, 10}}, {4, {2, 6, 8, 14}}, {5, {0, 4, 7, 10, 12}}, {4, {0, 4, 8, 14}}};
static const int8_t B_DOWN[12][5] = {{4, 2, 1, 0, 0}, {4, 3, 2, 0, 1}, {2, 1, 0, -1, 0}, {4, 4, 2, 1, 0}, {4, 2, 3, 1, 0}, {6, 4, 3, 2, 1}, {2, 4, 2, 1, 0}, {4, 5, 4, 2, 1}, {0, 2, 1, 0, -1}, {4, 1, 2, 0, 0},
                                      {2, 2, 1, 0, 0}, {5, 4, 2, 2, 1}},
                    B_REST[8][5] = {{4, 2, -1, 1, 0}, {4, 2, 0, -1, 0}, {2, 1, -1, 0, 0}, {4, 1, 0, -1, -1}, {2, 0, -1, 1, 0}, {4, 3, 1, -1, 0}, {0, -1, -3, -1, 0}, {4, 2, 1, -1, 0}};
COLD static void berlin_tune(song_t *s)
{
    const uint32_t a = pick(10, &was_bs), b = rnd(8), moves = rnd(3) == 0;
    const int8_t *d = B_DOWN[pick(12, &was_bu)], *e = B_REST[rnd(8)];
    uint32_t p, i;
    for (i = 0; i < 8u * 16u; i++)
        s->tune[i / 16u][i % 16u] = (cell_t){0};
    for (p = 0; p < 8u; p++) {
        const int second = p & 1u, n = second ? B_RHY2[b].n : B_RHY1[a].n, low = moves && (p & 2u) ? -1 : 0;
        const uint8_t *at = second ? B_RHY2[b].at : B_RHY1[a].at;
        for (i = 0; i < (uint32_t)n; i++) {
            cell_t *c = &s->tune[p][at[i]];
            const uint32_t gap = (i + 1u < (uint32_t)n ? at[i + 1u] : 16u) - at[i];
            int q = second ? i < 2u && rnd(4) ? d[i] : e[i + 5u - (uint32_t)n] : d[i];
            if (p >= 2u) {                       /* (the same every time, or a step lower where the chord has gone down) */
                *c = s->tune[p & 1u][at[i]];
                if (low && i)
                    c->deg = c->alt = (int8_t)(c->deg > -3 ? c->deg + low : c->deg);
                if (p == 7u && i + 1u == (uint32_t)n)
                    c->alt = (int8_t)(c->deg + (rnd(2) ? 2 : 1));
                continue;
            }
            if (second && i + 1u == (uint32_t)n)
                q = q > 1 ? 0 : q;
            c->f = AB;
            c->len = (uint8_t)clamp_i((int)(8u * gap) - 6, 10, 40);
            c->vel = (uint8_t)(i == 0 ? 100 - 5 * second : second && i + 1u == (uint32_t)n ? 60 : 80 + 5 * rnd(3));
            c->deg = c->alt = (int8_t)q;
        }
    }
}
#undef AB
