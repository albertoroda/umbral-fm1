/* SPDX-License-Identifier: MPL-2.0 */
/* DUSK: what it plays (tune.h's helpers, its own taste). Dark comes from the harmony, not from dullness: chords that are hardly more than a
 * fifth and hardly move, over a bass that does, one note of it between the kicks; far above, few things and slow. Chords of two bars. */
#pragma once

/* the pads' chords as steps of the scale from the home A: a fifth, its octave, and one note that says which chord it is */
static const int8_t D_CH[7][4] = {{0, 4, 7, 11}, {1, 5, 8, 10}, {0, 4, 6, 11}, {0, 3, 7, 12}, {-1, 4, 6, 11}, {0, 5, 7, 11}, {-1, 3, 6, 10}},
/* and those that are struck (BREATH) */
                    D_HIT[7][4] = {{0, 4, 6, 9}, {1, 3, 5, 8}, {0, 4, 6, 9}, {0, 3, 5, 7}, {-1, 3, 4, 8}, {0, 2, 5, 7}, {-1, 3, 6, 8}};
static inline int dusk_chord(const int8_t (*t)[4], int ch, int j)
{
    int d = t[ch][j];
    if (TURNED[ctl.scale % NSCALES] == ch && (d - ch + 28) % 7 == 0)         /* (as nova_chord) */
        d++;
    return 57 + scale(d, ch);
}
static inline int dusk_bass_note(int ch, int d) { return 33 + scale(ch + d, ch); }
/* the arpeggio only has notes of the chord: a step that is not one goes to the nearest */
static int dusk_snap(int d, int ch)
{
    static const int8_t BY[3] = {0, 1, -1};
    int i, k;
    for (i = 0; i < 3; i++)
        for (k = 0; k < 3; k++)
            if ((d + BY[i] - triad(ch, k) + 28) % 7 == 0)
                return d + BY[i];
    return d;
}
/* the small drums, two bars, by the pattern chosen: w wood, s a low skin; and a struck iron every four bars */
static const char *const D_PERC[8] = {"------w----w----" "------w----w-s-s", "------w----w----" "------w----w----", "---w------w-----" "---w------w--s-s", "-------w--w-----" "-------w--w-s--s",
                                      "---w--w----w----" "---w--w----w-ss-", "------w------w--" "------w------wss", "-----------w----" "---w-------w-s-s", "------w--w-w----" "------w--w-w-s-s"};
static int dusk_perc(uint32_t which, uint32_t st, uint32_t bar)          /* 0 nothing, 1 wood, 2 skin, 3 iron */
{
    const char c = D_PERC[which & 7u][(bar & 1u) * 16u + st];
    return c == 'w' ? 1 : c == 's' ? 2 : (bar & 3u) == 1u && st == 10u ? 3 : 0;
}

#define AB (CF_A | CF_B)
#define N_(at, l, v, d, e, fl) [at] = {fl, (uint8_t)((l) * 8.0f + 0.5f), v, 0, d, e}
#define H_(at, l, v) [(at) / 2] = {AB, (uint8_t)((l) * 6.4f + 0.5f), v, (at) & 1, 5, 5}
static const song_t SONG_DUSK = {
    .bass = {N_(2, 1.35f, 100, 0, 0, AB), N_(6, 1.35f, 100, 0, 0, AB), N_(10, 1.35f, 100, 0, 0, AB), N_(14, 1.35f, 100, 0, 0, AB)},
    .seq = {N_(0, 1, 95, 4, 4, AB), N_(2, 1, 65, 9, 11, AB), N_(4, 1, 65, 7, 7, AB), N_(5, 1, 45, 2, 2, CF_B), N_(6, 1, 95, 11, 9, AB), N_(8, 1, 65, 4, 4, AB),
            N_(10, 1, 65, 7, 14, AB), N_(11, 1, 45, 4, 4, AB), N_(12, 1, 95, 14, 7, AB), N_(14, 1, 65, 9, 11, AB)},
    .lead = {H_(2, 5, 100), H_(9, 3, 60), H_(14, 6, 90), H_(22, 3, 65), H_(27, 4, 80)},
    .prog = {0, 0, 3, 4}, .n = 16, .tom = 0, .dr = {.lv = {100, 100, 100, 100, 100, 100, 100, 100}},
    .tune = {{N_(4, 18, 80, 4, 4, AB)}, {N_(8, 7, 90, 6, 6, AB)}, {N_(0, 26, 80, 4, 4, AB)}, {{0}}, {N_(0, 20, 90, 5, 5, AB)}, {N_(6, 9, 80, 3, 3, AB)}, {N_(0, 28, 80, 1, 1, AB)}, {{0}}}};
#undef N_
#undef H_

/* ---------------------------------------------------------- the generator --- */
static uint8_t was_dp, was_db, was_dt, was_da, was_dv, was_dl, was_dn;

/* the fourth and the fifth minor pull it down; or it falls by steps */
static const uint8_t D_PROG[14][4] = {{0, 0, 3, 4}, {0, 0, 5, 4}, {0, 2, 6, 5}, {0, 0, 0, 5}, {0, 5, 3, 4}, {0, 0, 6, 5}, {0, 6, 5, 4}, {0, 0, 3, 3}, {0, 3, 0, 4}, {0, 0, 5, 3}, {0, 2, 5, 4},
                                      {0, 5, 0, 4}, {0, 0, 2, 3}, {0, 3, 5, 4}};
COLD static void dusk_prog(song_t *s)
{
    const uint32_t p = pick(14, &was_dp), sc = ctl.scale % NSCALES;
    const uint8_t *g = sc && sc != SC_HARMONIC && rnd(2) ? PROG_OWN[sc - 1u][rnd(5)] : D_PROG[p];
    uint32_t i, k;
    for (k = 0; k < 3u && g[k]; k++) { }         /* home first */
    for (i = 0; i < 4u; i++)
        s->prog[i] = g[(k + i) & 3u];
}

/* the bass: between the kicks. The first six are one note a beat, as it was liked, with a turn at the end of every two bars; the others,
 * PULSE, a line in sixteenths on one note that bites the step over it and the fifth, held under the kick by being soft there; and FALL, that
 * comes down to the root. Strength in the letters, the steps in digits (a: an octave, b: a step under the root) */
static const char *const D_BRHY[12] = {"--A---A---A---A-", "--A---A---A---A-", "--A---A---A---A-", "--A---A---Ac--A-", "--A---A--bA---A-", "--A---A---A--bA-",
                                       "bcAbbcAbbcAbbcAb", "-cAb-cAb-cAb-cAb", "bcAb--Ab-cAb--Ab", "--A--bA---A--bA-", "--Ab--Ab--Ab--Ab", "---A--A----A--A-"},
                      *const D_BSTEP[12] = {"0000000000000000", "00000000000000a0", "0000000000000020", "0000000000000000", "0000000000200000", "0000000000000400",
                                            "00a0010400a02010", "0000004000000050", "00a0000400000021", "0000024000000200", "0007000500030002", "0004000200010000"},
                      *const D_BTURN[8] = {"--------------b-", "--------------4-", "--------------7-", "----------a---4-", "--------------2-", "----------4---2-", "------a-------b-", "----------3---4-"};
static int dusk_digit(char c) { return c == 'a' ? 7 : c == 'b' ? -1 : c - '0'; }
COLD static void dusk_bass(song_t *s)
{
    const uint32_t k = pick(12, &was_db);
    const char *r = D_BRHY[k], *t = D_BTURN[pick(8, &was_dt)];
    int i;
    for (i = 0; i < 16; i++) {
        cell_t c = {0};
        if (r[i] != '-') {
            c.f = AB;
            c.vel = (uint8_t)(r[i] == 'A' ? 100 : r[i] == 'b' ? 72 : 55);
            c.len = (uint8_t)(i < 15 && r[i + 1] != '-' ? 5 : 11);
            c.deg = c.alt = (int8_t)dusk_digit(D_BSTEP[k][i]);
            if (t[i] != '-')
                c.alt = (int8_t)dusk_digit(t[i]);
        }
        s->bass[i] = c;
    }
    s->ped = 0;
}

/* the arpeggio: eighths up and down the chord, two bars that differ in their second half, a sixteenth here and there; and BREATH's rhythm */
static const char *const D_ARP[10] = {"1324125314231524", "1234512343215432", "1413241314152413", "2143215421432154", "1213141512131415", "3231323135313231",
                                      "1-3-2-413-1-2-53", "15-24-13-15-24-1", "4321432154325432", "1352135213521354"},
                      *const D_BR[5] = {"--A------b----A-------b----A----", "--A-----A-----A-------b---A-----", "------A----b----------A----b----", "--A--b--------A---A--b--------A-", "--A-----------b---A-------b-----"};
COLD static void dusk_seq(song_t *s)
{
    static const int8_t D[6] = {0, 4, 7, 9, 11, 14};
    const char *p = D_ARP[pick(10, &was_da)], *h = D_BR[pick(5, &was_dn)];
    const uint32_t acc = 3u + rnd(2), extra = 1u + 2u * rnd(8), more = 1u + 2u * rnd(8);
    uint32_t i;
    s->n = 16;
    for (i = 0; i < 16u; i++) {
        const char a = p[i / 2u], b = p[8u + i / 2u];
        cell_t c = {0}, *l = &s->lead[i];
        if (i % 2u == 0) {
            if (a != '-') { c.f |= CF_A; c.deg = D[a - '0']; }
            if (b != '-') { c.f |= CF_B; c.alt = D[b - '0']; }
            c.vel = (uint8_t)((i / 2u) % acc == 0 ? 95 : 62 + 3 * rnd(4));
        } else if (i == extra || i == more) {
            c.f = i == extra ? AB : CF_B;
            c.vel = 45;
            c.deg = c.alt = D[1u + rnd(3)];
        }
        c.len = 8;
        s->seq[i] = c.f ? c : (cell_t){0};
        *l = (cell_t){0};
        if (h[2u * i] != '-' || h[2u * i + 1u] != '-') {
            l->off = h[2u * i] == '-';
            l->f = AB;
            l->vel = h[2u * i + l->off] == 'A' ? 100 : 68;
            l->len = l->vel == 100 ? 32 : 19;
            l->deg = l->alt = 5;
        }
    }
}

/* the line: five to seven notes in eight bars, long, by steps and downwards; the second half answers lower */
static const uint8_t D_AT[6][7] = {{4, 24, 32, 64, 86, 96, 255}, {0, 22, 32, 56, 64, 96, 118}, {8, 32, 54, 64, 96, 255, 255}, {0, 28, 34, 64, 92, 98, 255}, {4, 20, 36, 68, 84, 100, 255}, {0, 32, 48, 64, 80, 96, 255}};
static const int8_t D_LINE[10][7] = {{4, 6, 4, 5, 3, 1, 0}, {4, 3, 4, 2, 5, 4, 1}, {4, 2, 0, 3, 1, 0, 0}, {7, 6, 4, 5, 4, 1, 2}, {4, 5, 4, 7, 5, 4, 3}, {2, 4, 2, 3, 0, 1, 0}, {0, 2, 4, 3, 5, 4, 1}, {6, 4, 2, 5, 3, 1, 0}, {4, 4, 6, 5, 7, 4, 3},
                                     {7, 4, 6, 3, 5, 1, 4}};
COLD static void dusk_tune(song_t *s)
{
    const uint8_t *at = D_AT[pick(6, &was_dv)];
    const int8_t *d = D_LINE[pick(10, &was_dl)];
    uint32_t i;
    for (i = 0; i < 8u * 16u; i++)
        s->tune[i / 16u][i % 16u] = (cell_t){0};
    for (i = 0; i < 7u && at[i] < 128u; i++) {
        const uint32_t next = i < 6u && at[i + 1u] < 128u ? at[i + 1u] : 128u;
        cell_t *c = &s->tune[at[i] / 16u][at[i] % 16u];
        c->f = AB;
        c->len = (uint8_t)(8 * clamp_i((int)(next - at[i]) - 2, 4, 28));
        c->vel = (uint8_t)(75 + 5 * rnd(5));
        c->deg = c->alt = d[i];
        if (i > 3u && rnd(2))                    /* (the other eight bars it ends another way) */
            c->alt = (int8_t)(d[i] + (rnd(2) ? 1 : -1));
    }
}
#undef AB
