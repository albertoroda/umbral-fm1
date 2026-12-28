/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL: what is played. Everything is written as steps of the scale, never as notes, so nothing can leave the key:
 * the bass counts from the root of the chord sounding, the sequence and the lead from the key's. The scale is ctl.scale. New ones are put
 * together from rhythms and shapes that work, not note by note. No sound here, only the score. */
#pragma once
#include <stdint.h>
#include "engine.h"
#include "../dsp/mt_core.h"

/* the four scales, semitones above the root: each a minor with one step moved */
static const uint8_t SCALES[NSCALES][7] = {{0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 8, 11}};
/* the chord each scale makes diminished, or none: it is played as the major chord it is part of, over the same bass
 * (minor's own, on its second step, is as it was approved) */
static const int8_t TURNED[NSCALES] = {-1, 5, 4, -1};
/* step d of the scale over the chord ch, in semitones above the root. The harmonic's high seventh is for the chords
 * it leads somewhere: over the third, the sixth and the seventh it is minor's */
static inline int scale(int d, int ch)
{
    int o = d >= 0 ? d / 7 : -((6 - d) / 7), k = d - 7 * o, s = ctl.scale % NSCALES;
    if (s == SC_HARMONIC && k == 6 && (ch == 2 || ch >= 5))
        s = SC_MINOR;
    return 12 * o + SCALES[s][k];
}

/* the seven chords on A, open: root low, colour on top. Where a scale moves a note of minor's, its own */
static const uint8_t CH_PAD[NSCALES][7][5] = {
    {{45, 57, 64, 71, 72}, {47, 57, 62, 65, 69}, {48, 55, 64, 67, 71}, {38, 57, 65, 69, 76}, {40, 55, 62, 64, 71}, {41, 57, 64, 69, 72}, {43, 59, 62, 69, 74}},
    {{45, 57, 64, 71, 72}, {47, 57, 62, 66, 69}, {48, 55, 64, 67, 71}, {38, 57, 66, 69, 76}, {40, 55, 62, 64, 71}, {42, 57, 62, 66, 76}, {43, 59, 62, 69, 74}},
    {{45, 57, 64, 67, 72}, {46, 57, 62, 65, 69}, {48, 55, 64, 67, 74}, {38, 57, 65, 69, 76}, {40, 55, 60, 64, 74}, {41, 57, 64, 69, 72}, {43, 58, 62, 69, 74}},
    {{45, 57, 64, 71, 72}, {47, 57, 62, 65, 69}, {48, 55, 64, 67, 71}, {38, 57, 65, 69, 76}, {40, 56, 62, 64, 71}, {41, 57, 64, 69, 72}, {43, 59, 62, 69, 74}}};

static inline int bass_note(int ch, int d) { return (ch < 4 ? 45 : 33) + scale(ch + d, ch); }
static inline int seq_note(int d, int ch) { return 57 + scale(d, ch); }
static inline int lead_deg(int d, int ch) { return 69 + scale(d, ch); }

/* the chord's own three steps, from its root's */
static inline int triad(int ch, int k) { return ch + (k == 2 && TURNED[ctl.scale % NSCALES] == ch ? 5 : 2 * k); }
/* a step of the scale that would rub (a semitone above a note of the chord) leans down onto that note */
static inline int fit(int d, int ch)
{
    int pc = scale(d + 70, ch) % 12, k;
    for (k = 0; k < 3; k++)
        if ((scale(triad(ch, k), ch) + 1) % 12 == pc)
            return d - 1;
    return d;
}
/* the sequence's notes are short: the phrygian's second may rub against its first chord, that is its sound */
static inline int fit_seq(int d, int ch) { return ctl.scale == SC_PHRYGIAN && ch == 0 && (d + 70) % 7 == 1 ? d : fit(d, ch); }

#define C_(at, len, vel, deg, alt, f) [at] = {f, (uint8_t)((len) * 8.0f + 0.5f), vel, 0, deg, alt}
#define L_(at, off, len, vel, deg, alt) [at] = {CF_ON, (uint8_t)((len) * 8.0f + 0.5f), vel, off, deg, alt}
#define AB (CF_A | CF_B)
static const song_t SONG0 = {                    /* the one the sound was approved with */
    .bass = {C_(2, 1.1f, 95, 0, 0, AB), C_(3, .8f, 55, 0, 0, AB), C_(6, 1.1f, 90, 0, 0, AB), C_(7, .8f, 50, 0, 0, AB),
             C_(10, 1.1f, 95, 0, 4, AB), C_(11, .8f, 55, 0, 0, CF_A), C_(12, 1.6f, 90, 2, 2, CF_B | CF_SLIDE),
             C_(14, 1.2f, 90, 0, -1, AB), C_(15, .7f, 60, 0, 0, CF_A)},
    .seq = {C_(0, 1, 100, 0, 0, AB), C_(1, 1, 45, 0, 0, AB), C_(2, 1, 80, 4, 4, AB), C_(4, 1, 95, 2, 2, AB), C_(5, 1, 55, 1, 1, AB), C_(6, 1, 70, -3, -3, AB)},
    .lead = {L_(1, 0, 10.5f, 85, 4, 4), L_(3, 2, 4.5f, 70, 3, 3), L_(4, 2, 13, 80, 2, 2), L_(9, 2, 16.5f, 80, 1, 0), L_(13, 2, 7, 70, 2, 1)},
    .prog = {0, 0, 5, 5}, .n = 7, .tom = 0, .dr = {.lv = {100, 100, 100, 100, 100, 100, 100, 100}}};
#undef C_
#undef L_

/* ---------------------------------------------------------- the generator --- */
static mt_rng_t gen = {0xACE1u};
static uint32_t rnd(uint32_t n) { return (mt_rand(&gen) >> 8) % n; }
static uint32_t pick(uint32_t n, uint8_t *last)  /* one of n, never the one before */
{
    uint32_t v = rnd(n - 1u);
    if (v >= *last)
        v++;
    *last = (uint8_t)v;
    return v;
}
static uint8_t was_br, was_bc, was_sm, was_sc, was_lr = 0, was_lc, was_pr, was_tm;
static int bass_busy = 8;                        /* notes in the bass now: the sequence leaves it room */

/* bass rhythms: none on the kick; a letter's height is its strength: A strong, b medium, c a ghost, - a rest */
static const char *const B_RHY[12] = {"--A---A---A---A-", "--Ac--Ac--Ac--Ab", "--Ab--A---Ab--A-", "--A--b-A--A--b-b", "---A--A----A--A-",
                                      "--Ab-cAb-cAb-cAb", "--A---Ab--A---bA", "-bAc-bAc-bAc-bAc", "--Ac--A---Ac-bA-", "---b--A--cA--bA-",
                                      "--A----b--A--A-b", "--Ab---c--Ab--A-"};
/* bass shapes: {step, degree}: only the notes that move, for those the rhythm has */
static const int8_t B_SHAPE[12][8] = {{0}, {7, 7, 15, 7}, {14, -1, 15, -1}, {10, 4, 14, 2}, {6, 4, 11, 7}, {3, 7, 11, 7}, {10, 2, 14, -1}, {14, 4, 15, 2},
                                      {7, 2, 11, 4, 15, 2}, {5, 4, 13, 7, 14, 4}, {6, 2, 10, 4, 14, 2}, {13, -1, 14, 1, 15, -1}};
/* and the turn, every fourth bar: {step, degree}; -9 leaves the note out */
static const int8_t B_TURNS[6][8] = {{10, 4, 14, -1, 11, -9, 15, -9}, {14, 2, 15, 1}, {10, 7, 14, 4}, {13, -1, 14, -1, 15, 1}, {14, 4, 15, 6}, {10, 2, 14, 4}};

COLD static void new_bass(song_t *s)
{
    const char *r = B_RHY[pick(12, &was_br)];
    const int8_t *sh = B_SHAPE[pick(12, &was_bc)], *tu = B_TURNS[rnd(6)];
    int i, k;
    bass_busy = 0;
    for (i = 0; i < 16; i++) {
        cell_t c = {0};
        if (r[i] != '-') {
            int next = i + 1;
            while (next < 16 && r[next] == '-')
                next++;
            bass_busy++;
            c.f = AB;
            c.vel = (uint8_t)((r[i] == 'A' ? 92 : r[i] == 'b' ? 74 : 54) + rnd(5));
            c.len = next - i == 1 ? 7 : r[i] == 'A' && next - i > 2 && rnd(3) == 0 ? 18 : 10;   /* a held one now and then */
            for (k = 0; k < 8 && sh[k]; k += 2)
                if (sh[k] == i)
                    c.deg = sh[k + 1];
            c.alt = c.deg;
            for (k = 0; k < 8 && tu[k]; k += 2)
                if (tu[k] == i) {
                    if (tu[k + 1] == -9)
                        c.f = CF_A;
                    else
                        c.alt = tu[k + 1];
                }
        }
        s->bass[i] = c;
    }
}

/* the sequence: a pedal on the root, its accents drawing a shape over it. By length: which steps speak, which are held back */
static const struct { uint8_t n; const char *m; } S_MASK[12] = {{7, "Pp1-23p"}, {7, "P1p2-3p"}, {5, "P1-2p"}, {5, "Pp12-"}, {6, "P-1p23"}, {6, "P1p2-3"},
                                                                {9, "Pp1p2-3p-"}, {9, "P1-2p3p-p"}, {10, "Pp1-2pP3-p"}, {11, "Pp1-p2p-3p-"}, {8, "Pp1-2p3-"}, {8, "P1-2P-3p"}};
static const int8_t S_SHAPE[10][3] = {{4, 2, 1}, {2, 4, 1}, {4, 6, 4}, {7, 4, 2}, {2, 1, 4}, {4, 3, 2}, {6, 4, 2}, {1, 2, 4}, {4, 2, -3}, {7, 6, 4}};
COLD static void new_seq(song_t *s)
{
    uint32_t m = pick(12, &was_sm), i, sparse = bass_busy > 9;
    const int8_t *sh = S_SHAPE[pick(10, &was_sc)];
    s->n = S_MASK[m].n;
    for (i = 0; i < 16u; i++) {
        cell_t c = {0};
        char ch = i < s->n ? S_MASK[m].m[i] : '-';
        if (ch != '-') {
            c.f = AB;
            c.len = 8;
            c.vel = (uint8_t)(ch == 'P' ? 100 : ch == 'p' ? 48 : 72 + 7 * rnd(4));
            c.deg = (int8_t)(ch >= '1' && ch <= '3' ? sh[ch - '1'] : ch == 'p' && rnd(4) == 0 ? -3 : 0);
            if (sparse && ch == 'p' && rnd(2))   /* a full bass: air here */
                c.f = 0;
        }
        c.alt = c.deg;
        s->seq[i] = c;
    }
}

/* the lead: five long notes over four bars, by steps, that wait and then rest on a colour; the second time it ends
 * elsewhere. {sixteenth, length} and {five degrees, the other ending} */
static const struct { uint8_t at[5]; float len[5]; } L_RHY[8] = {
    {{4, 14, 18, 38, 54}, {10.5f, 4.5f, 13, 16.5f, 8}}, {{6, 12, 22, 38, 48}, {6.5f, 10.5f, 10, 10.5f, 12}}, {{2, 16, 24, 34, 54}, {14.5f, 8.5f, 8, 20.5f, 7}},
    {{0, 6, 12, 32, 44}, {6.5f, 6.5f, 14, 12.5f, 14}}, {{8, 14, 20, 40, 46}, {6.5f, 6.5f, 14, 6.5f, 14}}, {{4, 10, 16, 36, 52}, {6.5f, 6.5f, 16, 16.5f, 9}},
    {{0, 14, 20, 32, 46}, {13, 6.5f, 9, 14.5f, 14}}, {{6, 16, 30, 38, 48}, {10.5f, 12, 8.5f, 10.5f, 13}}};
static const int8_t L_SHAPE[12][7] = {{4, 3, 2, 1, 2, 0, 1}, {7, 6, 4, 3, 4, 2, 1}, {0, 2, 1, -1, 0, 4, 3}, {4, 6, 4, 2, 1, 2, 0}, {2, 1, 0, -1, 1, 0, 2}, {4, 2, 3, 1, 2, 4, 6},
                                      {1, 2, 4, 3, 2, 1, 0}, {7, 4, 6, 4, 2, 3, 1}, {2, 4, 3, 1, 0, 2, 1}, {4, 7, 6, 4, 3, 2, 4}, {0, 4, 3, 2, 1, 1, 2}, {6, 4, 3, 1, 2, 0, -1}};
COLD static void new_lead(song_t *s)
{
    uint32_t r = pick(8, &was_lr), i;
    const int8_t *sh = L_SHAPE[pick(12, &was_lc)];
    for (i = 0; i < 16u; i++)
        s->lead[i] = (cell_t){0};
    for (i = 0; i < 5u; i++) {
        cell_t *c = &s->lead[L_RHY[r].at[i] / 4u];
        c->f = AB;
        c->off = L_RHY[r].at[i] % 4u;
        c->len = (uint8_t)(L_RHY[r].len[i] * 8.0f);
        c->vel = (uint8_t)(70 + 5 * rnd(5));
        c->deg = sh[i];
        c->alt = i < 3u ? sh[i] : sh[i + 2u];
    }
}

/* four chords of two bars; any of them goes round */
static const uint8_t PROG[14][4] = {{0, 0, 5, 5}, {0, 0, 2, 6}, {0, 5, 2, 6}, {0, 0, 3, 5}, {5, 6, 0, 0}, {0, 0, 6, 5}, {0, 6, 5, 5},
                                    {0, 3, 5, 6}, {0, 0, 5, 6}, {5, 5, 0, 6}, {0, 4, 5, 5}, {5, 2, 6, 0}, {0, 2, 5, 3}, {3, 5, 0, 0}};
/* and those that show what each of the other scales has of its own: one time in two */
static const uint8_t PROG_OWN[NSCALES - 1][5][4] = {{{0, 0, 3, 3}, {0, 6, 3, 3}, {0, 0, 2, 3}, {0, 3, 0, 5}, {0, 0, 5, 3}},
                                                    {{0, 0, 1, 1}, {0, 0, 1, 6}, {0, 1, 0, 6}, {5, 6, 0, 1}, {0, 0, 6, 1}},
                                                    {{0, 0, 4, 4}, {0, 5, 3, 4}, {0, 0, 5, 4}, {0, 3, 4, 0}, {5, 5, 4, 0}}};
COLD static void new_prog(song_t *s)
{
    uint32_t p = pick(14, &was_pr), i, sc = ctl.scale % NSCALES;
    const uint8_t *g = sc && rnd(2) ? PROG_OWN[sc - 1u][rnd(5)] : PROG[p];
    for (i = 0; i < 4u; i++)
        s->prog[i] = g[i];
}

/* one drum's bar, asked for from its steps: the first is the one it comes with. A strong, b medium, c a ghost */
static const char *const DRUMS[NDRUMS][6] = {
    {"A---A---A---A---", "A---A---A---A--b", "A---A---A--bA---", "A---A--bA---A---", "A---A---A---A-b-", "A--bA---A--bA---"},
    {"----A-------A---", "-------c-b-----c", "---b--b----b--b-", "------------A---", "-------b--c-----", "---c---b---c--bb"},
    {"----A-------A---", "----A-------A--c", "----A--c----A---", "------------A---", "----A-----c-A---", "----A-------A-b-"},
    {"-b-A-b-A-b-A-b-A", "bbAbbbAbbbAbbbAb", "b-A-b-A-b-A-b-A-", "-bbA-bbA-bbA-bbA", "A-bA-bA-A-bA-bA-", "cbAccbAbcbAccbAb"},
    {"--A---A---A---A-", "--A---A---A--bA-", "------A-------A-", "--A--b----A--b--", "--A---A---A---Ab", "--A-------A-----"},
    {"---A-------A----", "---A--b----A--b-", "------b---A---A-", "-------b--A--b--", "---------------A", "---A--A----A--A-"},
    {"A-b-A-b-A-b-A-b-", "--A---A---A---A-", "A--b--A-A--b--A-", "A-bbA-bbA-bbA-bb", "A---A---A---A---", "--A--b----A--b--"},
    {"A---------------", "--------A-------", "------------A---", "A-------b-------", "------A---------", "--------------A-"}};
static uint8_t was_dr[NDRUMS];
COLD static void new_drum(song_t *s, uint32_t d)
{
    const char *p = DRUMS[d][pick(6, &was_dr[d])];
    int i;
    for (i = 0; i < 16; i++)
        s->dr.v[d][i] = p[i] == 'A' ? 100 : p[i] == 'b' ? 72 : p[i] == 'c' ? 45 : 0;
    s->dr.mine |= (uint8_t)(1u << d);
}

/* the toms' steps, even bars and odd */
static const uint16_t TOMS[8][2] = {{0x0808, 0x4808}, {0x0808, 0x0808}, {0x4400, 0x4440}, {0x2008, 0xA008}, {0x0480, 0x2480}, {0x8000, 0x8808}, {0x0248, 0x0248}, {0x2080, 0xA080}};
#include "tune_nova.h"
#include "tune_berlin.h"
#include "tune_dusk.h"
