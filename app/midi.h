/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL's notes over USB, and a computer's clock (engine.c's: it reads the block's events, as the voices do).
 *
 * Out: what is heard goes to a channel each: 1 the bass, 2 the sequence, 3 the lead, 4 the chords, 10 the drums (General MIDI's
 * notes). A muted track sends none. Every note that starts is ended: by its own end, by the next one, or when the style changes.
 * In: Start, Continue (from where the song position says) and Stop run it, and its steps keep to the clock's. */
#pragma once

enum { MI_BASS, MI_SEQ, MI_LEAD, MI_CHORD, NMI };
static struct {
    uint8_t on[NMI][5];                          /* what sounds, 0 none */
    int8_t ch, held;                             /* the chord the pads are asked for, and the one sent; -1 none */
    uint8_t bank, seq_t, dr, dr_t;               /* blocks left of a struck note without an end; the drums down, and theirs */
    /* the clock */
    volatile uint8_t go, run;                    /* Start came: the next tick is the first; it runs */
    uint16_t spp;                                /* sixteenths into the song */
    uint32_t tick, since, blk, n0;               /* ticks since Start; blocks since the last; blocks, and the tick, since the tempo was measured */
} mi = {.ch = -1, .held = -1};

static void mi_put(uint32_t st, uint32_t note, uint32_t vel) { plat_midi_out(st >> 4 | st << 8 | note << 16 | vel << 24); }
static uint32_t mi_vel(float v) { return (uint32_t)clamp_i((int)(100.0f * v), 1, 127); }
COLD static void mi_off(int t)
{
    int j;
    for (j = 0; j < 5; j++)
        if (mi.on[t][j]) {
            mi_put(0x80u | (uint32_t)t, mi.on[t][j], 0);
            mi.on[t][j] = 0;
        }
}
COLD static void mi_on(int t, int note, float v)
{
    const int l = t < MI_LEAD ? t + 1 : t;       /* (the sequence and the lead are both the synth's) */
    int j;
    note += ctl.key;
    if (eng.mute[l] || (l == L_MELODY && eng.smute[t + 1]) || note < 1 || note > 127)
        return;
    for (j = 0; j < 5 && mi.on[t][j] != note; j++)
        if (!mi.on[t][j]) {
            mi.on[t][j] = (uint8_t)note;
            mi_put(0x90u | (uint32_t)t, (uint32_t)note, mi_vel(v));
            return;
        }
}
COLD static void mi_chord(int t, int ch, float v)
{
    int j;
    for (j = 0; j < (sm ? 4 : 5); j++)
        mi_on(t, nv ? nova_chord(ch, j) : be ? berlin_chord(ch, j) : du ? dusk_chord(t == MI_SEQ ? D_HIT : D_CH, ch, j) : CH_PAD[ctl.scale % NSCALES][ch][j], v);
}
static const uint8_t MI_DR[NDRUMS] = {36, 38, 39, 42, 46, 45, 51, 49};
COLD static void mi_drums_off(uint32_t m)
{
    int d;
    for (d = 0; d < NDRUMS; d++)
        if (mi.dr & m & 1u << d)
            mi_put(0x89u, MI_DR[d], 0);
    mi.dr &= (uint8_t)~m;
}
COLD static void mi_drum(int d, float v)
{
    mi_drums_off(1u << d);
    mi.dr |= (uint8_t)(1u << d);
    mi.dr_t = 7;
    mi_put(0x99u, MI_DR[d], mi_vel(v));
}
static int be_long(void);
COLD static void midi_notes(void)                /* once a block, after sequence() */
{
    int i, t, again = 0;
    if (mi.bank != bk) {
        for (t = 0; t < NMI; t++)
            mi_off(t);
        mi.ch = mi.held = -1;
        mi.bank = (uint8_t)bk;
    }
    if (mi.seq_t && !--mi.seq_t)
        mi_off(MI_SEQ);
    if (mi.dr_t && !--mi.dr_t)
        mi_drums_off(255u);
    for (i = 0; i < nev; i++) {
        const bev_t *e = &evs[i];
        const int k = e->kind;
        if (k <= E_LEAD_OFF) {
            t = k / 2;
            if (!(k == E_SEQ && i && evs[i - 1].kind == E_SEQ))          /* (WATER's second goes with the first) */
                mi_off(t);
            if (!(k & 1))
                mi_on(t, (int)e->a, e->b);
            if (k == E_SEQ)
                mi.seq_t = be ? 16 : 0;          /* (BERLIN's metal rings by itself: it has no end) */
        } else if (k == E_HIT || k == E_HIT_OFF) {
            t = du ? MI_SEQ : MI_CHORD;
            if (du || !be_long()) {
                mi_off(t);
                if (k == E_HIT)
                    mi_chord(t, (int)e->a, e->b);
            }
        } else if (k == E_CHORD) {
            mi.ch = (int8_t)e->a;
            again = 1;
        } else if (k == E_SNARE)
            mi_drum(DR_SNARE, 0.7f * e->b);
        else if (k == E_CRASH)
            mi_drum(DR_CRASH, e->a);
    }
    if (!be || be_long()) {                      /* the held chord: also when its track comes back, or goes */
        const int want = eng.mute[L_PADS] ? -1 : mi.ch;
        if (want != mi.held || again) {
            mi_off(MI_CHORD);
            if (want >= 0)
                mi_chord(MI_CHORD, want, 0.8f);
        }
        mi.held = (int8_t)want;
    } else
        mi.held = -1;
}

/* ---- the clock: 24 ticks a beat, six a step */
int eng_synced(void) { return mi.run && mi.since <= 40u; }
COLD void eng_midi_in(uint32_t p)                /* the render's */
{
    const uint32_t st = p >> 8 & 255u;
    if (st == 0xF2u)
        mi.spp = (uint16_t)((p >> 16 & 127u) | (p >> 24 & 127u) << 7);
    else if (st == 0xFAu || st == 0xFBu) {
        if (st == 0xFAu)
            mi.spp = 0;
        mi.go = 1;
    } else if (st == 0xFCu) {
        mi.go = mi.run = 0;
        ctl.play = 0;
    } else if (st == 0xF8u) {
        if (mi.go) {
            mi.go = 0;
            mi.run = 2;                          /* (sequence() starts it over) */
            mi.tick = mi.n0 = mi.blk = 0;
            ctl.play = 1;
        } else
            mi.tick++;
        if (mi.since > 40u) {                    /* it had gone: what passed meanwhile is no tempo */
            mi.blk = 0;
            mi.n0 = mi.tick;
        }
        mi.since = 0;
        if (mi.run && mi.tick - mi.n0 >= (mi.n0 ? 96u : 24u)) {  /* the tempo: over a beat first, then over whole bars */
            const float q = 2.5f * 44100.0f / BLK * (float)(mi.tick - mi.n0) / (float)mi.blk;    /* 60 / 24 */
            if (fm_fabsf(q - (float)ctl.bpm) > 0.6f)
                ctl.bpm = (uint8_t)clamp_i((int)(q + 0.5f), 80, 180);
            mi.blk = 0;
            mi.n0 = mi.tick;
        }
    }
}
/* how far the next step is moved, this block: a little of what it is off by */
COLD static float mi_pull(float len)
{
    float x;
    mi.blk++;
    if (!mi.run || ++mi.since > 40u)             /* (a quarter of a second without one: it has gone) */
        return 0.0f;
    x = (float)(mi.tick % 6u) * (1.0f / 6.0f) + ((float)mi.since - 1.0f) * (float)BLK / len + sq.to_base / len;       /* where the clock will be when the step falls */
    x -= (float)(int)(x + 0.5f);                 /* -0.5..0.5 of a step: ahead of it, the step comes sooner */
    return -0.05f * x * len;
}
