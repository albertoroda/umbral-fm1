/* SPDX-License-Identifier: MPL-2.0 */
/* NOVA: what it plays (tune.h's helpers, its own taste). One idea sung two ways: in the drop a low riff of a bar, threes against the
 * four, that four phrases bend to four chords, with stabs that answer in the bars it leaves; in the break the same notes, long, an
 * octave up (engine.c stretches them). The bass and the pedal roll off the beat and count from the chord's root. */
#pragma once

/* its chords, as steps of the scale from the home A: the root low, then plain triads, so the wall stays a chord when it opens */
static const int8_t N_CH[7][5] = {{-7, 0, 2, 4, 7}, {-6, 0, 3, 5, 7}, {-5, -1, 4, 6, 9}, {-11, 0, 3, 5, 7}, {-10, -1, 1, 4, 8}, {-9, 0, 2, 5, 7}, {-8, 1, 3, 6, 10}};
static inline int nova_chord(int ch, int j)
{
    int d = N_CH[ch][j];
    if (TURNED[ctl.scale % NSCALES] == ch && (d - ch + 24) % 7 == 0)         /* its fifth would be a tritone: the sixth */
        d++;
    return 57 + scale(d, ch);
}
static inline int tune_note(int d, int ch) { return 57 + scale(d, ch); }
/* is the fifth over this note (from A, the key apart) in the scale? (the harmonic's leading note is a visitor: minor's count) */
static inline int fifth_in(int n)
{
    int s = ctl.scale % NSCALES, k, pc = (n - 57 + 127) % 12;
    if (s == SC_HARMONIC)
        s = SC_MINOR;
    for (k = 0; k < 7; k++)
        if (SCALES[s][k] == pc)
            return 1;
    return 0;
}

static inline int clamp_i(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

#define AB (CF_A | CF_B)
#define N_(at, l, v, d, e, fl) [at] = {fl, (uint8_t)((l) * 8.0f + 0.5f), v, 0, d, e}
#define NC(at, l, v, d, e, fl, fast) [at] = {(fl) | CF_CHOP, (uint8_t)((l) * 8.0f + 0.5f), v, fast, d, e}
static const song_t SONG_NOVA = {
    .bass = {N_(1, .75f, 60, 0, 0, AB), N_(2, .8f, 95, 0, 0, AB), N_(3, .75f, 70, 0, 0, AB), N_(5, .75f, 60, 0, 0, AB), N_(6, .8f, 95, 0, 0, AB), N_(7, .75f, 70, 0, 0, AB),
             N_(9, .75f, 60, 0, 0, AB), N_(10, .8f, 95, 0, 0, AB), N_(11, .75f, 70, 0, 0, AB), N_(13, .75f, 65, 0, 7, AB), N_(14, .8f, 95, 0, 4, AB), N_(15, .75f, 70, 0, 0, AB)},
    .seq = {N_(1, 1, 50, 0, 0, AB), N_(2, 1, 70, 0, 0, AB), N_(3, 1, 50, 0, 0, AB), N_(5, 1, 50, 0, 0, AB), N_(6, 1, 70, 0, 0, AB), N_(7, 1, 55, 7, 7, AB),
            N_(9, 1, 50, 0, 0, AB), N_(10, 1, 70, 0, 0, AB), N_(11, 1, 90, 0, 0, AB), N_(13, 1, 50, 0, 0, AB), N_(14, 1, 95, 7, 7, AB), N_(15, 1, 70, 0, 0, AB)},
    .prog = {0, 5, 3, 4}, .n = 16, .tom = 0, .dr = {.lv = {100, 100, 100, 100, 100, 100, 100, 100}}, .ped = 1,
    .tune = {{N_(0, 2.3f, 100, 0, 0, AB), N_(3, 2.3f, 85, 0, 0, AB), N_(6, 2.1f, 95, 2, 2, AB), N_(8, 5.1f, 100, 1, 1, AB | CF_SLIDE), N_(13, 3, 90, 0, 0, AB | CF_SLIDE)},
             {N_(2, 2.6f, 95, 11, 11, AB | CF_STAB), N_(5, 2.6f, 85, 9, 9, AB | CF_STAB), N_(8, 5, 100, 8, 8, AB | CF_STAB), N_(13, 2.8f, 90, -1, -1, CF_B)},
             {N_(0, 2.3f, 100, 0, 0, AB), N_(3, 2.3f, 85, 0, 0, AB), N_(6, 2.1f, 95, 2, 2, AB), N_(8, 5.1f, 100, 3, 3, AB | CF_SLIDE), N_(13, 3, 90, 2, 2, AB | CF_SLIDE)},
             {N_(2, 2.6f, 95, 12, 12, AB | CF_STAB), N_(5, 2.6f, 85, 11, 11, AB | CF_STAB), N_(8, 3.6f, 100, 9, 9, AB | CF_STAB), NC(12, 3.6f, 90, 0, 2, AB, 0)},
             {N_(0, 2.3f, 100, 3, 3, AB), N_(3, 2.3f, 85, 3, 3, AB), N_(6, 2.1f, 95, 4, 4, AB), N_(8, 5.1f, 100, 5, 5, AB | CF_SLIDE), N_(13, 3, 90, 4, 4, AB | CF_SLIDE)},
             {N_(2, 2.6f, 95, 12, 12, AB | CF_STAB), N_(5, 2.6f, 85, 11, 11, AB | CF_STAB), N_(8, 5, 100, 10, 10, AB | CF_STAB), N_(13, 2.8f, 90, 2, 2, CF_B | CF_SLIDE)},
             {N_(0, 2.3f, 100, 1, 1, AB), N_(3, 2.3f, 85, 1, 1, AB), N_(6, 2.1f, 95, 2, 2, AB), N_(8, 5.1f, 100, 1, 1, AB | CF_SLIDE), N_(13, 5, 100, -1, -1, AB | CF_SLIDE)},
             {N_(3, 2.6f, 100, 8, 8, AB | CF_STAB), NC(6, 2, 85, -3, -3, CF_A, 0), NC(8, 4, 100, -3, -3, CF_A, 1), NC(12, 2, 100, -1, -1, CF_B, 1)}}};
#undef N_
#undef NC

/* ---------------------------------------------------------- the generator --- */
static uint8_t was_nr, was_ns, was_na, was_nb, was_nq, was_nh = 0, was_np;

static const uint8_t N_PROG[12][4] = {{0, 5, 3, 4}, {0, 5, 2, 6}, {0, 3, 5, 4}, {5, 6, 0, 0}, {5, 3, 0, 4}, {0, 2, 5, 4}, {3, 5, 0, 4}, {0, 0, 5, 6}, {5, 6, 0, 2}, {0, 6, 5, 4}, {0, 5, 0, 4}, {3, 0, 5, 4}};
COLD static void nova_prog(song_t *s)
{
    uint32_t p = pick(12, &was_np), i, sc = ctl.scale % NSCALES;
    const uint8_t *g = (sc == SC_DORIAN || sc == SC_PHRYGIAN) && rnd(2) ? PROG_OWN[sc - 1u][rnd(5)] : N_PROG[p];
    for (sc = 0; sc < 3u && g[sc]; sc++) { }     /* home first: it is where the drop lands */
    for (i = 0; i < 4u; i++)
        s->prog[i] = g[(sc + i) & 3u];
}

/* the bass: the beat is the kick's, always. A strong, b around it, c a ghost */
static const char *const N_BRHY[10] = {"-bAb-bAb-bAb-bAb", "--Ab--Ab--Ab--Ab", "-bAb--Ab-bAb--Ab", "--A---A---A---A-", "-bAb-bA--bAb-bA-",
                                       "--Ab-bA---Ab-bAb", "-bA--bA--bA--bAb", "-cAc-cAc-cAc-cAb", "--A--bA---A--bAb", "-bAb-bAb-bAb-A-A"};
static const int8_t N_BSHAPE[6][4] = {{0}, {0}, {14, 4}, {7, 7}, {15, -1}, {11, 7, 15, 4}};
static const int8_t N_BTURN[7][6] = {{13, 7, 14, 4}, {15, -1}, {14, 4, 15, 2}, {14, 7}, {10, 4, 14, 7}, {13, -1, 14, -1, 15, 1}, {11, 7, 14, 4, 15, 2}};
COLD static void nova_bass(song_t *s)
{
    const char *r = N_BRHY[pick(10, &was_nb)];
    const int8_t *sh = N_BSHAPE[rnd(6)], *tu = N_BTURN[rnd(7)];
    int i, k;
    for (i = 0; i < 16; i++) {
        cell_t c = {0};
        if (r[i] != '-') {
            int alone = i < 15 && r[i + 1] == '-';
            c.f = AB;
            c.vel = (uint8_t)(r[i] == 'A' ? 95 : r[i] == 'c' ? 45 : i % 4 == 1 ? 60 : 70);
            c.len = (uint8_t)(r[i] == 'A' && alone ? 10 : 6);
            for (k = 0; k < 4 && sh[k]; k += 2)
                if (sh[k] == i)
                    c.deg = sh[k + 1];
            c.alt = c.deg;
            for (k = 0; k < 6 && tu[k]; k += 2)
                if (tu[k] == i)
                    c.alt = tu[k + 1];
        }
        s->bass[i] = c;
    }
    s->ped = rnd(3) != 0;                        /* the drop's chords over one low note */
}

/* the pedal: r m R the root, soft to strong; o O its octave; f F the fifth; t the third */
static const char *const N_SEQ[10] = {"-rmr-rmo-rmR-rOm", "-rmo-rmo-rmf-rmO", "--Rm--Rf--Rm--Ot", "-rmr-Omr-rmr-Fmr", "-mRm-Rmo-mRm-Rof",
                                      "-rO--rm--rRo-fRo", "--R---O---R--fO-", "-rmO-rmO-rmO-tmO", "-rRo-fRo-rRo-tRo", "-Rmr-Rmr-Omr-Fmr"};
COLD static void nova_seq(song_t *s)
{
    const char *m = N_SEQ[pick(10, &was_nq)];
    int i;
    s->n = 16;
    for (i = 0; i < 16; i++) {
        cell_t c = {0};
        char x = m[i];
        if (x != '-') {
            c.f = AB;
            c.len = 8;
            c.vel = (uint8_t)(x == 'r' ? 50 : x == 'm' || x == 'f' ? 70 : x == 'o' ? 55 : x == 't' ? 65 : 92);
            c.deg = c.alt = (int8_t)(x == 'o' || x == 'O' ? 7 : x == 'f' || x == 'F' ? 4 : x == 't' ? 2 : 0);
        }
        s->seq[i] = c;
    }
}

/* the hats' two hands, by eighth: hundredths (the third of every four is the open one's) */
static const uint8_t N_SHK[8][16] = {
    {16, 24, 0, 34, 16, 24, 0, 34, 16, 24, 0, 34, 16, 28, 0, 40}, {22, 14, 0, 38, 22, 14, 0, 30, 22, 14, 0, 38, 22, 26, 0, 30}, {0, 30, 0, 20, 0, 30, 0, 38, 0, 30, 0, 20, 0, 30, 14, 38},
    {14, 14, 0, 40, 14, 32, 0, 16, 14, 14, 0, 40, 14, 32, 0, 24}, {0, 0, 0, 38, 0, 16, 0, 38, 0, 0, 0, 38, 0, 26, 0, 40}, {28, 18, 0, 28, 28, 18, 0, 38, 28, 18, 0, 28, 28, 34, 0, 38},
    {12, 34, 0, 18, 12, 34, 0, 26, 12, 34, 0, 18, 12, 24, 0, 40}, {18, 0, 0, 40, 18, 0, 0, 34, 18, 26, 0, 40, 18, 0, 0, 40}};

/* a step of the chord close to d: the closest; at or under it; at or over it */
COLD static int tone_near(int d, int ch, int way)
{
    int k, o, t, e, b = 99;
    for (o = -14; o <= 14; o += 7)
        for (k = 0; k < 3; k++) {
            t = triad(ch, k) + o;
            e = t < d ? d - t : t - d;
            if ((way < 0 && t > d) || (way > 0 && t < d))
                continue;
            if (b == 99 || e < (b < d ? d - b : b - d))
                b = t;
        }
    return b == 99 ? d : b;
}

/* the harmonic's leading note is for the chord that leads: over the others it goes home */
COLD static int homely(int d, int ch) { return ctl.scale % NSCALES == SC_HARMONIC && (d + 70) % 7 == 6 && (ch < 2 || ch == 3) ? d + 1 : d; }

/* the riff's bar; its shape, steps from where each phrase stands (a head of four, a tail of two); how the tail goes in each phrase (0 as
 * it is, 1 it asks: up, 2 turned over, 3 it falls to rest); where the four phrases stand */
static const struct { uint8_t n, at[6]; } N_RHY[12] = {{5, {0, 3, 6, 8, 13}}, {4, {0, 3, 6, 10}}, {5, {0, 3, 6, 9, 12}}, {4, {0, 6, 8, 12}}, {5, {0, 2, 6, 8, 12}}, {4, {0, 4, 7, 10}},
                                                       {5, {2, 5, 8, 11, 14}}, {6, {0, 3, 6, 8, 11, 14}}, {4, {2, 6, 8, 14}}, {5, {0, 3, 8, 11, 14}}, {4, {0, 3, 8, 13}}, {3, {0, 6, 12}}};
static const int8_t N_SHAPE[12][6] = {{0, 0, 2, 2, 1, 0}, {0, 0, 2, 3, 4, 2}, {2, 2, 1, 0, 1, -1}, {4, 4, 2, 3, 1, 2}, {0, 4, 2, 3, 2, 1}, {0, -1, 0, 2, 1, 0},
                                      {4, 3, 2, 4, 1, 0}, {0, 2, 4, 2, 3, 1}, {2, 0, 2, 4, 3, 2}, {0, 0, -1, 0, 2, 1}, {0, 1, 2, 4, 3, 2}, {4, 2, 0, 2, 1, 0}};
static const uint8_t N_FORM[6][4] = {{0, 1, 2, 3}, {0, 0, 1, 3}, {0, 1, 0, 3}, {0, 3, 1, 2}, {0, 0, 2, 3}, {0, 2, 1, 3}};
static const int8_t N_STAND[7][4] = {{0, 0, 3, 1}, {0, 2, 3, 1}, {0, -1, 1, 2}, {2, 0, 3, 1}, {0, 0, -1, 1}, {0, 1, 3, 4}, {2, 2, 0, 1}};
/* the answers' bar: the steps, how long the last one stays (sixteenths) */
static const struct { uint8_t n, at[4], last; } N_ANS[8] = {{3, {2, 5, 8}, 5}, {2, {2, 8}, 5}, {4, {2, 5, 8, 11}, 3}, {3, {4, 7, 10}, 4}, {2, {6, 9}, 4}, {3, {2, 8, 11}, 3}, {2, {3, 6}, 5}, {1, {4}, 6}};

COLD static void nova_tune(song_t *s)
{
    uint32_t r = pick(12, &was_nr), i, p, n = N_RHY[r].n, a0 = pick(8, &was_na), a1 = rnd(3) ? a0 : rnd(8), chop = rnd(5), form = rnd(6), up = rnd(3) == 0;
    const int8_t *sh = N_SHAPE[pick(12, &was_ns)], *st = N_STAND[pick(7, &was_nh)];
    int ends[4], stand[4];
    if (chop > 2u)                               /* two in five: 1 a stutter that doubles, 2 only its last beat */
        chop = 0;
    for (i = 0; i < 8u * 16u; i++)
        s->tune[i / 16u][i % 16u] = (cell_t){0};
    for (p = 0; p < 4u; p++) {                   /* the call */
        const int ch = s->prog[p] % 7u, home = tone_near(st[p], ch, 0), f = N_FORM[form][p];
        int was = 99;
        stand[p] = home;
        for (i = 0; i < n; i++) {
            const uint32_t at = N_RHY[r].at[i], next = i + 1u < n ? N_RHY[r].at[i + 1u] : 16u + rnd(2);
            const int tail = i + 2u >= n, last = i + 1u == n;
            cell_t *c = &s->tune[2u * p][at];
            int d = sh[tail ? 6u - n + i : i];
            if (tail)
                d = f == 1 ? d + 2 : f == 2 ? 2 * sh[n > 2u ? n - 3u : 0u] - d : d;
            d += home;
            if (last)
                d = f == 3 ? tone_near(home - 1, ch, -1) : tone_near(d, ch, 0);
            d = d > 8 ? tone_near(8, ch, -1) : d < -5 ? tone_near(-5, ch, 1) : d;
            d = homely(d, ch);
            if (next - at > 3u)
                d = fit(d, ch);                  /* (as it will sound) */
            c->f = AB;
            if (tail && d != was) {              /* it slides there: the one before holds on for it */
                c->f |= CF_SLIDE;
                if (i)
                    s->tune[2u * p][N_RHY[r].at[i - 1u]].len = (uint8_t)(8u * (at - N_RHY[r].at[i - 1u]) + 1u);
            }
            c->len = (uint8_t)clamp_i((int)(8u * (next - at)) - 6, 10, 44);
            c->vel = (uint8_t)(at % 4u == 0 ? 100 : i == 1u ? 85 : 88 + 2 * rnd(4));
            c->deg = c->alt = (int8_t)d;
            was = d;
        }
        ends[p] = was;
    }
    if (rnd(2)) {                                /* the second time it ends elsewhere */
        const int e = tone_near(ends[3] + 2, s->prog[3] % 7u, 1);
        s->tune[6][N_RHY[r].at[n - 1u]].alt = (int8_t)(e > 8 ? ends[3] : e);
    }
    for (p = 0; p < 4u; p++) {                   /* what answers: from high up, down by the chord; or the other way */
        const int ch = s->prog[p] % 7u;
        const uint32_t a = p == 3u ? (chop ? 6u + rnd(2) : a0) : p == 1u ? a1 : a0, m = p == 3u && chop ? 1u : N_ANS[a].n;
        int d[4], q;
        d[0] = tone_near(12, ch, -1);
        d[1] = rnd(2) ? tone_near(d[0] - 1, ch, -1) : d[0] - 1;
        d[2] = rnd(2) ? tone_near(d[1] - 1, ch, -1) : d[1] - 1;
        d[3] = tone_near(d[2] + 1, ch, 1);
        for (i = 0; i < m; i++) {
            const uint32_t at = N_ANS[a].at[i], gap = i + 1u < m ? N_ANS[a].at[i + 1u] - at : N_ANS[a].last;
            cell_t *c = &s->tune[2u * p + 1u][at];
            q = up && m < 4u ? d[m - 1u - i] : d[i];
            if (i + 1u == m && gap > 3u)         /* the one that stays belongs to the chord, or is its ninth */
                q = tone_near(q - 1, ch, 0) == q - 1 ? q : tone_near(q, ch, 0);
            q = homely(q, ch);
            c->f = AB | CF_STAB;
            c->len = (uint8_t)(i + 1u < m ? gap > 3u ? 28u : 21u : 8u * gap);
            c->vel = (uint8_t)(i + 1u == m ? 100 : i ? 85 : 95);
            c->deg = c->alt = (int8_t)(q > 14 ? q - 7 : q);
        }
    }
    /* cuts, now and then: at the end of the eight bars, and sometimes half way */
    if (chop) {
        const int d = tone_near(-2, s->prog[3] % 7u, 0);
        if (chop == 1u)
            s->tune[7][10] = (cell_t){CF_A | CF_CHOP, 16, 85, 0, (int8_t)d, (int8_t)d};
        s->tune[7][12] = (cell_t){AB | CF_CHOP, 32, 100, 1, (int8_t)d, (int8_t)tone_near(d + 1, s->prog[3] % 7u, 1)};
    }
    if (rnd(4) == 0 && N_ANS[a1].at[N_ANS[a1].n - 1u] < 9u)
        s->tune[3][12] = (cell_t){AB | CF_CHOP, 29, 90, 0, (int8_t)stand[1], (int8_t)ends[1]};
    for (p = 0; p < 3u; p += 2u)                 /* the second time, a step into the next phrase */
        if (rnd(3) && N_ANS[a0].at[N_ANS[a0].n - 1u] < 9u)
            s->tune[2u * p + 1u][13] = (cell_t){CF_B | (rnd(2) ? CF_SLIDE : 0), 22, 90, 0, (int8_t)(stand[p + 1u] - 1), (int8_t)(stand[p + 1u] - 1)};
}
#undef AB
