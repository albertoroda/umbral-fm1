/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL's panel: what the hands do, and what the eyes see. The instrument is engine.c; this file only writes ctl and the
 * song and posts notes. Part of the unity build, after the platform.
 *
 *   PRESET tension   ALGO space   SELECT the layer's sound   K1..K4 the mix, or what the open page shows
 *   HOME             the mix; again, its second layer and back: 1 the four tracks, 2 what two of them are made of, KICK TOPS
 *                    SEQ LEAD, each with its level and its mute
 *   SEL              the open layer; again, the next one. Held: white keys 1-4 open a layer, 5-8 take out and in the four
 *                    that the mix shows (on another page, the tracks)
 *   ENV  LFO         the open layer's envelope, and its movement
 *   FX               the four effect slots; EDIT there chooses what each one is
 *   SEQ              something new for the open layer (from HOME, for all; from FX, other effects); held: the one before
 *   EDIT             the open layer's notes on the sixteen white keys (the melody has two pages; the pads, four chords);
 *                    the drums, a step sequencer: black keys 1-8 choose the drum, the white ones are its steps
 *   REC held         the break, climbing. Let go, whole bars finish the climb by themselves to the drop, counted on the screen;
 *                    mutes, scenes and patterns chosen meanwhile come in with it. K1-K4 the break's own filter, noise, reverb
 *                    and echo, until the drop; SELECT is the kind of drop, up to the last beat, and with REC held OCT- OCT+ the climb's bars
 *   PLAY  ARP the melody plays by itself  GLO key, tempo, swing, scale; SELECT there the style: other sounds, other phrases, each
 *                    with its own song  SAVE  OCT-+ the lead's octave (NOVA: EDIT's lead is a tune of eight bars, and they go through them)
 *   GLO held         the resets. White keys 1-4 a track's sound, 5-8 what it plays, 16 everything; black keys 1-5 a scene
 *                    with every track's own sound, 6-9 an effect slot; OCT- takes the last one back
 *   white keys       seven chords (a tap holds it, the same again gives it back), nine notes of the scale
 *   black keys       five scenes; the four slots (held: while held; a tap: until the next); tension and space back to
 *                    the middle; the open layer out and in */
#include <stddef.h>
#include "fastmath.h"
#include "engine.h"

enum { PG_MIX, PG_LAYER, PG_GLOBAL, PG_EDIT, PG_ENV, PG_LFO, PG_FX, PG_FXEDIT };
static const char *const LNAME[NLAYERS] = {"DRUMS", "BASS", "SYNTH", "PADS"};
static const char *const SNAME[NSUBS] = {"KICK", "TOPS", "SEQ", "LEAD"};
static const char *const PNAME[NLAYERS][NPARAMS] = {{"PUNCH", "HAT DECAY", "DENSITY", "LEVEL"}, {"TIMBRE", "CUTOFF", "VARIATION", "LEVEL"},
                                                    {"TIMBRE", "CUTOFF", "VARIATION", "LEVEL"}, {"DETUNE", "CUTOFF", "PHASER", "LEVEL"}};
static const char *const SOUND[NLAYERS][NS_SYNTH] = {{"DENSE", "METAL", "SOFT", "DEEP", "TIGHT", "808", "RAW"},
                                                      {"MOOG", "5TH", "SUB", "ACID", "REESE", "PLUCK", "GRIT"},
                                                      {"MONO", "SEQ 5TH", "LEAD 5TH", "PLUCK", "ACID", "OCTAVE", "BRASS", "GLASS", "DRIVE"},
                                                      {"WARM", "WIDE", "DARK", "STRINGS", "AIR", "PLUCK", "SWEEP"}};
static const char *const BANK[NBANKS] = {APP_NAME, "NOVA", "BERLIN", "DUSK"};
static const char *const NOVA_SOUND[NLAYERS] = {"ARENA", "ROLLER", "SUPERSAW", "ANTHEM"};          /* each track's first one: the others are UMBRAL's */
static const char *const BERLIN_SOUND[NLAYERS][NS_SYNTH] = {{"ROUND", "808", "909", "RIMSHOT", "SNAP", "BRUSH", "RAW"},
                                                             {"ROUND", "SUB", "FM BASS", "ORGAN", "MOOG", "REESE", "PLUCK"},
                                                             {"TOM 808", "SAW PLUCK", "FLUTE", "MARIMBA", "E-PIANO", "VIBES", "ORGAN", "HARP", "BRASS"},
                                                             {"CHORD", "DUB CHORD", "ORGAN", "E-PIANO", "HAZE", "STRINGS", "WARM"}};
static const char *const DUSK_SOUND[NLAYERS][NS_SYNTH] = {{"NIGHT", "808", "909", "RIMSHOT", "SNAP", "BRUSH", "RAW"},
                                                           {"ROUND", "DEEP", "WARM", "ROLL", "SUB", "FM BASS", "ORGAN"},
                                                           {"BLOOM", "HAZE", "SWELL", "WATER", "BREATH", "FLUTE", "E-PIANO", "VIBES", "MARIMBA"},
                                                           {"NIGHT", "HAZE", "SWELL", "ORGAN", "DRIFT", "STRINGS", "WARM"}};
static const char *sound_name(int l)
{
    const int n = ctl.sound[l];
    return eng.bank == BK_DUSK ? DUSK_SOUND[l][n] : eng.bank == BK_BERLIN ? BERLIN_SOUND[l][n] : eng.bank == BK_NOVA && !n ? NOVA_SOUND[l] : SOUND[l][n];
}
static const uint8_t NSOUND[NLAYERS] = {NS_DRUMS, NS_BASS, NS_SYNTH, NS_PADS};
static const char *const SCNAME[NSCENES] = {"INTRO", "GROOVE", "MELODIC", "PEAK", "BREAKDOWN"};
static const char *const NOTE[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
static const char *const DROP[NDROPS] = {"CLASSIC", "SNARE ROLL", "NO GAP", "TAPE STOP", "REVERB WASH", "LATE KICK"};
static const char *const SCALE[NSCALES] = {"MINOR", "DORIAN", "PHRYGIAN", "HARMONIC"};
static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
static const char *const ENAME[2][NENV] = {{"KICK", "CLAP", "HATS", "TOMS"}, {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"}};
static const char *const RATE[NLRATE] = {"4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "3/16", "1/8", "1/16"};
static const char *const SHAPE[NLS] = {"SINE", "TRI", "SAW DN", "SAW UP", "SQUARE", "S&H"};
static const char *const DEST[2][NLD] = {{"HATS", "LEVEL", "PITCH", "PAN"}, {"CUTOFF", "LEVEL", "PITCH", "PAN"}};
/* the effects: the name, and what the three controls are called */
static const char *const FXN[NFX][4] = {
    {"KICK CUT", "AMOUNT", "BASS CUT", 0}, {"ROLL", "LEVEL", "RATE", "PITCH"}, {"DELAY", "AMOUNT", "TIME", "TONE"},
    {"REVERB", "AMOUNT", "DECAY", "TONE"}, {"FREEZE", "LEVEL", "DRY CUT", 0}, {"FILTER", "AMOUNT", "TYPE", "RESO"},
    {"GATE", "DEPTH", "PATTERN", "LENGTH"}, {"PHASER", "DEPTH", "RATE", "FEEDBACK"}, {"CRUSH", "AMOUNT", "BITS", "MIX"},
    {"TAPE STOP", "TIME", "CURVE", 0}, {"NOISE", "SWEEP", "REVERB", "TONE"}};
static const char *const DNAME[NDRUMS] = {"KICK", "SNARE", "CLAP", "CL HAT", "OP HAT", "TOM", "RIDE", "CRASH"};
static const int8_t DLEN[NDRUMS] = {EN_A, -1, EN_D, EN_S, EN_S, EN_R, EN_S, -1};      /* the envelope knob that is its length */
#define FXRGB RGB(120, 230, 140)
#define LRGB(l) (l == 0 ? RGB(255, 92, 60) : l == 1 ? RGB(255, 184, 60) : l == 2 ? RGB(90, 200, 255) : RGB(170, 130, 255))
#define SRGB(i) (i == 0 ? RGB(255, 92, 60) : i == 1 ? RGB(255, 150, 120) : i == 2 ? RGB(90, 200, 255) : RGB(160, 232, 255))
#define C_HOT RGB(255, 60, 50)

/* ------------------------------------------------------------ settings --- */
#define SET_MAGIC 0x4D545837u            /* "MTX7": the name it was saved under first; it stays, or what is saved is lost */
#define SET_MAGIC6 0x4D545836u           /* "MTX6": the same up to the banks, that were two */
#define SET_MAGIC5 0x4D545835u           /* "MTX5": the same up to the drums' reverb */
#define SET_MAGIC4 0x4D545834u           /* "MTX4": the same up to the banks */
#define SET_MAGIC3 0x4D545833u           /* "MTX3": the same up to the drums */
#define SET_MAGIC2 0x4D545832u           /* "MTX2": the same up to the song */
#define NB_SET 3                         /* the banks in it */
typedef struct {
    uint32_t magic;
    float p[NLAYERS][NPARAMS], tension, space;
    uint8_t mute[NLAYERS], sound[NLAYERS];       /* (mute: bit 0; 1-6 the level of the mix's second layer in fortieths + 1, 0 none saved; 7 its mute) */
    int8_t key;
    uint8_t bpm, swing, autolead;                /* (autolead: bit 0; above it the scene + 1, 0 none) */
    uint8_t song[offsetof(song_t, dr)];
    float env[NLAYERS][NENV];                    /* from here on, MTX3 */
    lfo_t lfo[NLAYERS];
    fx_t fx[NSLOTS];
    drums_t dr;                                  /* MTX4 */
    uint8_t scale, drop, build;                  /* (in what was MTX4's padding, always written 0: the minor, the drop it was; build + 4, less is one bar) */
    uint32_t bank;                               /* MTX5: the one sounding; and the others, each with its song and its panel. What is above is */
    song_t songs[NB_SET - 1];                    /* the first bank's song, and the panel as it was, whichever bank it was */
    tones_t panels[NB_SET];
    uint8_t verb[NB_SET][NDRUMS];                /* MTX6; and a third bank, MTX7. The fourth has an object of its own (OBJ_DUSK) */
} settings_t;
typedef struct { uint32_t bank; song_t songs[1]; tones_t panels[2]; uint8_t verb[2][NDRUMS]; } banks6_t;           /* as the banks were while they were two */
#define BANKS_AT offsetof(settings_t, bank)
_Static_assert(offsetof(settings_t, bank) == ((offsetof(settings_t, dr) + sizeof(drums_t) + 3u) & ~3u), "MTX4's size");
_Static_assert(sizeof(settings_t) == 3556 && sizeof(settings_t) <= PLAT_STORE_MAX, "it fits, and it is as 3.31 and 3.32 saved it");
_Static_assert((int)NSUBS == (int)NLAYERS, "a byte each");
static settings_t set;
static song_t one;                               /* one being loaded or saved */
#define TUNE_MAGIC 0x4E555455u                   /* "UTUN" */
typedef struct { cell_t tune[8][16]; uint32_t magic; } tune_t;              /* OBJ_TUNE: there was no room left for it in the other */
static void tune_load(void)
{
    tune_t *t = (tune_t *)&set;                  /* (free by then) */
    eng_bank_get(0, &one, &set.panels[0]);
    if (plat_store_load(OBJ_TUNE, t, sizeof *t) != (int)sizeof *t || t->magic != TUNE_MAGIC)
        return;
    memcpy(one.tune, t->tune, sizeof one.tune);
    one.ped |= 2u;
    eng_song_fix(&one);
    eng_bank_put(0, &one, 0);
}
static int tune_save(void)                       /* one's; only if it is another: each time stops the sound for a moment */
{
    tune_t *t = (tune_t *)&set, *was = t + 1;
    const int had = plat_store_load(OBJ_TUNE, was, sizeof *was) == (int)sizeof *was && was->magic == TUNE_MAGIC, has = one.ped >> 1 & 1;
    if (!has && !had)
        return 0;
    memcpy(t->tune, one.tune, sizeof t->tune);
    t->magic = has ? TUNE_MAGIC : 0u;
    if (has && had && !memcmp(t, was, sizeof *t))
        return 0;
    return plat_store_save(OBJ_TUNE, t, sizeof *t);
}
_Static_assert(2 * sizeof(tune_t) <= offsetof(settings_t, panels) + sizeof(((settings_t *)0)->panels), "they fit there");
/* DUSK, whole: written only when it is another than what is there. A firmware from before it leaves it where it is */
#define DUSK_MAGIC 0x4B535544u                   /* "DUSK" */
typedef struct { uint32_t magic; song_t song; tones_t panel; uint8_t verb[NDRUMS]; } dusk_t;
_Static_assert(2 * sizeof(dusk_t) <= sizeof(settings_t), "they fit there");
static uint32_t dusk_made;                       /* what it adds up to as it comes, if there is none saved: nobody has touched it, nothing to write */
static uint32_t dusk_now(dusk_t *d)
{
    uint32_t i, h = 1u;
    memset(d, 0, sizeof *d);
    d->magic = DUSK_MAGIC;
    eng_bank_get(BK_DUSK, &one, &d->panel);
    memcpy(&d->song, &one, sizeof one);
    eng_verb_get(BK_DUSK, d->verb);
    for (i = 0; i < sizeof *d; i++)
        h = (h ^ ((const uint8_t *)d)[i]) * 16777619u;
    return h | 1u;
}
static int dusk_save(void)
{
    dusk_t *d = (dusk_t *)&set, *was = d + 1;
    const uint32_t h = dusk_now(d);
    if (plat_store_load(OBJ_DUSK, was, sizeof *was) == (int)sizeof *was && was->magic == DUSK_MAGIC ? !memcmp(d, was, sizeof *d) : h == dusk_made)
        return 0;
    return plat_store_save(OBJ_DUSK, d, sizeof *d);
}

static float unit(float v) { return v >= 0.0f && v <= 1.0f ? v : 0.5f; }   /* (a NaN too) */

static void panel_fix(tones_t *p)
{
    uint32_t j, k;
    for (j = 0; j < NLAYERS; j++) {
        for (k = 0; k < P_VOL; k++)
            p->p[j][k] = unit(p->p[j][k]);
        for (k = 0; k < NENV; k++)
            p->env[j][k] = unit(p->env[j][k]);
        p->lfo[j].depth = unit(p->lfo[j].depth);
        p->lfo[j].rate %= NLRATE;
        p->lfo[j].shape %= NLS;
        p->lfo[j].dest %= NLD;
        p->sound[j] %= NSOUND[j];
    }
}
static void dusk_load(void)                      /* (set is free by then) */
{
    dusk_t *d = (dusk_t *)&set;
    if (plat_store_load(OBJ_DUSK, d, sizeof *d) != (int)sizeof *d || d->magic != DUSK_MAGIC) {
        dusk_made = dusk_now(d);
        return;
    }
    panel_fix(&d->panel);
    one = d->song;
    eng_song_fix(&one);
    eng_bank_put(BK_DUSK, &one, &d->panel);
    eng_verb_put(BK_DUSK, d->verb);
}
/* ---- the ideas: eight of each style. In the flash two by two, a pair a sector, written once it is stopped: the pair that changes goes to
 * the sector that has gone longest without use, and the one it was in stays as it is until its turn comes. Until then, in the RAM */
#define NIDEAS 8
#define NPAIRS (NBANKS * NIDEAS / 2)
#define NSECT ((PLAT_XDATA1_HI - PLAT_XDATA1_LO) / 0x1000u)
#define IDEA_MAGIC 0x31454449u                   /* "IDE1": another when idea_t is another */
typedef struct { uint32_t magic, sum, turn, pair; idea_t d[2]; } ideas_t;            /* (one whose bank is none: empty) */
_Static_assert(sizeof(ideas_t) <= 0xF00u && NPAIRS < NSECT, "clear of the bytes the update's loader looks at, and a sector to spare");
_Static_assert(sizeof(ideas_t) <= sizeof(settings_t), "it is put together there");
#define NWAIT 8                                  /* those that can wait to be written: as many as can be stored without a stop */
#ifndef PLAT_HOST
__attribute__((section(".pool")))
#endif
static idea_t idea_wait[NWAIT], idea_next;       /* (the last: a copy of the one coming in) */
static uint8_t wait_of[NWAIT], sect_of[NPAIRS];  /* whose each is + 1, 0 free; and where each pair is + 1, 0 nowhere */
static uint32_t idea_turn;
static const ideas_t *sector(uint32_t i) { return (const ideas_t *)plat_data(PLAT_XDATA1_LO + 0x1000u * i); }
static uint32_t ideas_sum(const ideas_t *r)
{
    uint32_t i, h = 2166136261u;
    for (i = offsetof(ideas_t, turn); i < sizeof *r; i++)
        h = (h ^ ((const uint8_t *)r)[i]) * 16777619u;
    return h;
}
static int ideas_good(const ideas_t *r) { return r && r->magic == IDEA_MAGIC && r->pair < NPAIRS && r->sum == ideas_sum(r); }
static void ideas_load(void)
{
    uint32_t i;
    memset(wait_of, 0, sizeof wait_of);
    memset(sect_of, 0, sizeof sect_of);
    for (idea_turn = i = 0; i < NSECT; i++) {
        const ideas_t *r = sector(i);
        if (!ideas_good(r))
            continue;
        if (!sect_of[r->pair] || (int32_t)(r->turn - sector(sect_of[r->pair] - 1u)->turn) > 0)
            sect_of[r->pair] = (uint8_t)(i + 1u);
        if (r->turn > idea_turn)
            idea_turn = r->turn;
    }
}
static int waiting_at(int n)                     /* where idea n waits; or -1 */
{
    int i;
    for (i = 0; i < NWAIT; i++)
        if (wait_of[i] == n + 1)
            return i;
    return -1;
}
static const idea_t *idea_at(int n)              /* bank * NIDEAS + which; 0: empty */
{
    const int w = waiting_at(n);
    const idea_t *d = w >= 0 ? &idea_wait[w] : sect_of[n / 2] ? &sector(sect_of[n / 2] - 1u)->d[n & 1] : 0;
    return d && d->bank == n / NIDEAS ? d : 0;
}
static int ideas_waiting(void)
{
    int i, n = 0;
    for (i = 0; i < NWAIT; i++)
        n += wait_of[i] != 0;
    return n;
}
static int ideas_save(void)                      /* a pair of those that wait; it stops the sound for a moment. 0 done */
{
    ideas_t *r = (ideas_t *)&set;                /* (free but while the settings are loaded or saved) */
    uint32_t i, k, p, at = 0, least = ~0u;
    for (i = 0; i < NWAIT && !wait_of[i]; i++) {}
    if (i == NWAIT)
        return 0;
    p = (wait_of[i] - 1u) / 2u;
    for (i = 0; i < NSECT; i++) {
        const ideas_t *was = sector(i);
        const uint32_t turn = was && was->magic == IDEA_MAGIC ? was->turn : 0;
        for (k = 0; k < NPAIRS && sect_of[k] != i + 1u; k++) {}
        if (k == NPAIRS && turn < least) {
            least = turn;
            at = i;
        }
    }
    memset(r, 0, sizeof *r);
    r->magic = IDEA_MAGIC;
    r->turn = ++idea_turn;
    r->pair = p;
    for (k = 0; k < 2u; k++) {
        const idea_t *d = idea_at((int)(2u * p + k));
        if (d)
            r->d[k] = *d;
        else
            r->d[k].bank = NBANKS;
    }
    r->sum = ideas_sum(r);
    for (i = 0; i < NWAIT; i++)                  /* (one that cannot be written is not tried for ever) */
        if (wait_of[i] && (wait_of[i] - 1u) / 2u == p)
            wait_of[i] = 0;
    i = PLAT_XDATA1_LO + 0x1000u * at;
    if (plat_data_erase(i) || plat_data_write(i, r, sizeof *r) || !ideas_good(sector(at)))
        return -1;
    sect_of[p] = (uint8_t)(at + 1u);
    return 0;
}
static void panel_fix(tones_t *p);
static void idea_go(int n)                       /* in at the next bar */
{
    idea_t *d = &idea_next;
    eng_idea(0);
    *d = *idea_at(n);
    eng_song_fix(&d->song);
    panel_fix(&d->tones);
    d->bpm = (uint8_t)(d->bpm < 80 ? 80 : d->bpm > 180 ? 180 : d->bpm);
    d->swing %= 100u;
    d->scale %= NSCALES;
    d->key = (int8_t)(d->key < -11 ? -11 : d->key > 11 ? 11 : d->key);
    eng_idea(d);
}

static void settings_load(void)
{
    uint32_t l, k;
    int n = plat_store_load(OBJ_SETTINGS, &set, sizeof set), old = n == (int)offsetof(settings_t, env) && set.magic == SET_MAGIC2,
        old3 = n == (int)offsetof(settings_t, dr) && set.magic == SET_MAGIC3, old4 = n == (int)offsetof(settings_t, bank) && set.magic == SET_MAGIC4,
        old5 = n == (int)(BANKS_AT + offsetof(banks6_t, verb)) && set.magic == SET_MAGIC5, old6 = n >= (int)(BANKS_AT + offsetof(banks6_t, verb) + 2 * NDRUMS)
            && n <= (int)(BANKS_AT + sizeof(banks6_t)) && set.magic == SET_MAGIC6;
    const uint32_t nb = old5 || old6 ? 2 : NB_SET;
    eng_defaults();
    if (!old && !old3 && !old4 && !old5 && !old6 && (n != (int)sizeof set || set.magic != SET_MAGIC)) {
        dusk_load();
        eng_bank_now(BK_NOVA);                   /* nothing saved: it opens with this one */
        return;
    }
    for (l = 0; l < NLAYERS; l++) {
        for (k = 0; k < NPARAMS; k++)
            ctl.p[l][k] = unit(set.p[l][k]);
        ctl.mute[l] = set.mute[l] & 1u;
        k = set.mute[l] >> 1 & 63u;
        ctl.sub[l] = k ? unit((float)(k - 1u) / 40.0f) : 0.75f;
        ctl.smute[l] = k ? set.mute[l] >> 7 : 0;
        ctl.sound[l] = set.sound[l] % NSOUND[l];
    }
    ctl.tension = unit(set.tension);
    ctl.space = unit(set.space);
    ctl.key = (int8_t)clamp(set.key, -6, 5);
    ctl.scale = old || old3 || set.scale >= NSCALES ? SC_MINOR : set.scale;
    ctl.drop = old || old3 || set.drop >= NDROPS ? DT_CLASSIC : set.drop;
    ctl.build = old || old3 || set.build < 4u || set.build >= 4u + NBUILD ? 0 : set.build - 4u;
    ctl.scene = set.autolead >> 1 > NSCENES ? -1 : (int8_t)((set.autolead >> 1) - 1);
    ctl.bpm = (uint8_t)clamp(set.bpm, 112, 132);
    ctl.swing = (uint8_t)clamp(set.swing, 0, 30);
    ctl.autolead = set.autolead & 1u;
    one = song;                                    /* (its drums, if there are none saved) */
    for (l = 0; l < sizeof set.song; l++)
        ((uint8_t *)&one)[l] = set.song[l];
    if (!old && !old3)
        one.dr = set.dr;
    eng_song_fix(&one);
    song = one;
    if (old)
        return;
    for (l = 0; l < NLAYERS; l++) {
        for (k = 0; k < NENV; k++)
            ctl.env[l][k] = unit(set.env[l][k]);
        ctl.lfo[l].depth = unit(set.lfo[l].depth);
        ctl.lfo[l].rate = set.lfo[l].rate % NLRATE;
        ctl.lfo[l].shape = set.lfo[l].shape % NLS;
        ctl.lfo[l].dest = set.lfo[l].dest % NLD;
    }
    for (l = 0; l < NSLOTS; l++) {
        fx_t x = set.fx[l];
        x.type %= NFX;
        x.where = (uint8_t)(x.where > FX_ALL || !eng_fx_where(x.type) ? FX_ALL : x.where);
        x.amt = unit(x.amt); x.a = unit(x.a); x.b = unit(x.b);
        ctl.fx[l] = x;
    }
    if (old3 || old4)
        return;
    if (nb == 2) {                               /* what was behind one song goes behind two: from the last byte back */
        uint8_t *b = (uint8_t *)&set + BANKS_AT;
        for (l = sizeof set.verb[0] * 2; l-- > 0; )
            b[offsetof(settings_t, verb) - BANKS_AT + l] = b[offsetof(banks6_t, verb) + l];
        for (l = sizeof set.panels[0] * 2; l-- > 0; )
            b[offsetof(settings_t, panels) - BANKS_AT + l] = b[offsetof(banks6_t, panels) + l];
    }
    {                                            /* the banks: what is set above belongs to the one that was sounding */
        const int bank = set.bank < (nb == 2 ? 2u : (uint32_t)NBANKS) ? (int)set.bank : 0;
        const uint8_t bpm = ctl.bpm, swing = ctl.swing, scale = ctl.scale;
        const int8_t key = ctl.key;
        for (l = 0; l < nb; l++) {
            tones_t p = set.panels[l];
            panel_fix(&p);
            if (l) {
                one = set.songs[l - 1u];
                eng_song_fix(&one);
            }
            eng_bank_put((int)l, l ? &one : 0, &p);
        }
        for (l = 0; l < nb && !old5; l++)
            eng_verb_put((int)l, set.verb[l]);
        dusk_load();
        eng_bank_now(bank);
        ctl.bpm = bpm;
        ctl.swing = swing;
        ctl.scale = scale;
        ctl.key = key;
    }
    tune_load();
}

static int settings_save(void)
{
    uint32_t l, k;
    set.magic = SET_MAGIC;
    for (l = 0; l < NLAYERS; l++) {
        for (k = 0; k < NPARAMS; k++)
            set.p[l][k] = ctl.p[l][k];
        set.mute[l] = (uint8_t)(ctl.mute[l] | ((uint32_t)(ctl.sub[l] * 40.0f + 0.5f) + 1u) << 1 | (uint32_t)ctl.smute[l] << 7);
        set.sound[l] = ctl.sound[l];
    }
    set.tension = ctl.tension;
    set.space = ctl.space;
    set.key = ctl.key;
    set.scale = ctl.scale;
    set.drop = ctl.drop;
    set.build = ctl.build + 4u;
    set.bpm = ctl.bpm;
    set.swing = ctl.swing;
    set.autolead = (uint8_t)((ctl.autolead & 1u) | (uint32_t)(ctl.scene + 1) << 1);
    {
        set.bank = eng.bank;
        for (l = 0; l < NB_SET; l++) {
            eng_bank_get((int)l, l ? &set.songs[l - 1u] : &one, &set.panels[l]);
            eng_verb_get((int)l, set.verb[l]);
            if (!l) {
                for (k = 0; k < sizeof set.song; k++)
                    set.song[k] = ((const uint8_t *)&one)[k];
                set.dr = one.dr;
            }
        }
    }
    for (l = 0; l < NLAYERS; l++) {
        for (k = 0; k < NENV; k++)
            set.env[l][k] = ctl.env[l][k];
        set.lfo[l] = ctl.lfo[l];
    }
    for (l = 0; l < NSLOTS; l++)
        set.fx[l] = ctl.fx[l];
#if UMBRAL_TIMES
    return 0;                                    /* (a measuring build leaves the player's settings alone) */
#endif
    k = (uint32_t)plat_store_save(OBJ_SETTINGS, &set, sizeof set);
    k = k ? k : (uint32_t)tune_save();
    return k ? (int)k : dusk_save();
}

/* --------------------------------------------------------------- audio --- */
void app_init(void)
{
    settings_load();
    ideas_load();
    eng_init();
    plat_cpu2_set(1);
}
/* what went down since the hands were last read, seen from the sound's interrupt: drawing a strip takes longer than a quick
 * tap, and a tap must not be lost under it. The interrupt writes seen, the main loop only says it has taken them */
static struct { volatile uint32_t keys, btn; volatile uint8_t taken; } seen;
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t b = plat_buttons(), kk = plat_keys();
    if (seen.taken) {
        seen.keys = seen.btn = 0;
        seen.taken = 0;
    }
    seen.keys |= kk;
    seen.btn |= b;
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port))
        eng_midi_in(pkt);
    eng_render(lr, n, (float)master_q12 * (8300000.0f / 4096.0f));
}
void app_panic(void) { eng_silence(); }
int app_file_busy(void) { return ctl.play; }
void app_file_changed(uint32_t obj) { if (obj == OBJ_SETTINGS) settings_load(); }

/* ---------------------------------------------------------------- hands --- */
static struct {
    uint32_t keys, btn, sensed, down_t[NKEYS];   /* held; of them, those that come as events; when each went down */
    uint8_t page, layer, dirty, all;
    uint8_t part, sel, mine, was_on, turned, kept;     /* editing: PT_*, the step chosen, by the player or on opening, whether
                                          * it was already, a knob moved since */
    uint8_t inst, slot_dn;               /* the drum being written; the slots whose key is down */
    uint16_t tog;                        /* its steps held that were already on: let go, they go */
    uint8_t slot, back, sel_used, was_latched;   /* FX: the slot chosen, the page to go back to; SEL: it did something */
    uint32_t sel_t, slot_t[NSLOTS];
    uint8_t peek;                        /* the drop is coming, and a page has been opened over its count */
    uint8_t sub;                         /* the mix shows its second layer */
    uint8_t bar;                         /* the tune's bar being edited, 0..7 */
    uint32_t save_t, idea_t, rest_t;     /* when SAVE, and an idea's key, went down (0: up); when it last played */
    uint8_t save_used, idea_k;           /* it was for the ideas; that key + 1, 0 none */
    uint8_t idea_b, idea_n;              /* the style whose ideas are shown; the last one asked for */
    uint32_t glo_t;                      /* when GLO went down (0: up) */
    uint8_t glo_used;                    /* it has reset something */
    uint32_t step_t, seq_t;              /* when its key, and SEQ, went down (0: up) */
    uint8_t seq_used;                    /* held: 1 the ideas have been shown, 2 something done */
    int8_t oct, lead[NKEYS];             /* the note each key is holding, 0 none */
    char msg[2][20];
    uint32_t msg_until;
    uint8_t rec, rec_n, rec_ch[4];       /* the chords being recorded: 1 one after another, 2 they go round, and one played
                                          * takes the place of the one sounding; how many, which */
    uint8_t rec_c, rec_m;                /* chords have been, the lead has been */
    uint8_t rec_dn, rec_keys;            /* REC is down for that, not for the break; the chord keys that are */
    uint32_t btn_now, sig[5];
} ui;

static uint32_t went_down(void) { const uint32_t t = plat_ms(); return t ? t : 1u; }        /* (0: up. Never ahead of the clock: it would have been held for ever) */
static void cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)) { } }
static void num(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}
static void copy20(char *d, const char *s) { uint32_t i; for (i = 0; i < 19u && s && s[i]; i++) d[i] = s[i]; d[i] = 0; }
static int32_t pc(float v) { return (int32_t)(v * 100.0f + 0.5f); }

void app_say(const char *a, const char *b)
{
    copy20(ui.msg[0], a);
    copy20(ui.msg[1], b);
    ui.msg_until = plat_ms() + 1100u;
    if (ann_on()) {
        char t[48];
        t[0] = 0;
        cat(t, ui.msg[0]);
        if (ui.msg[1][0]) { cat(t, " "); cat(t, ui.msg[1]); }
        ann_say(t, 0, ANN_NOW);
    }
}
static void say_num(const char *a, int32_t v) { char t[12]; num(v, t); app_say(a, t); }

static const char *chord_name(int d, char *t)
{
    int root, low, q = eng_chord_of(d, &root, &low);
    t[0] = 0;
    cat(t, NOTE[(9 + root + ctl.key + 24) % 12]);
    cat(t, q == 2 ? "dim" : q ? "m" : "");
    if (low % 12 != root % 12) {                 /* over another bass */
        cat(t, "/");
        cat(t, NOTE[(9 + low + ctl.key + 24) % 12]);
    }
    return t;
}

static float turn(volatile float *v, int32_t e) { return *v = fm_clampf(*v + 0.025f * (float)e, 0.0f, 1.0f); }

static int lead_note(int i) { return eng_lead_of(i + 7 * ui.oct); }      /* the i-th of the nine: the scale up from the root, on A */

/* ---- the editor: the sixteen white keys are the steps. A tap writes one or chooses it, a tap on the chosen one takes
 * it out; the knobs change the chosen one, held or not. */
static int tuning(void) { return ui.part == PT_LEAD && (eng.bank != BK_UMBRAL || song.ped & 2u); }      /* its lead is a tune: eight bars, OCT- OCT+ go through them */
static cell_t *cells(void) { return ui.part == PT_BASS ? song.bass : ui.part == PT_SEQ ? song.seq : tuning() ? song.tune[ui.bar] : song.lead; }
static int steps(void) { return ui.part == PT_SEQ ? song.n : 16; }

static void edit_open(int part)
{
    static const char *const T[5] = {"", "BASS", "SEQUENCE", 0, "LEAD"};
    int i, n;
    if (ui.page != PG_EDIT)
        ui.kept = 0;
    ui.page = PG_EDIT;
    ui.part = (uint8_t)part;
    if (part == PT_LEAD)
        ctl.autolead = 1;
    ui.sel = ui.mine = 0;
    ui.tog = 0;
    if (part == PT_DRUM) {
        app_say("EDIT", "DRUMS");
        return;
    }
    if (part != PT_PROG)
        for (i = 0, n = steps(); i < n; i++)
            if (cells()[i].f & CF_ON) {
                ui.sel = (uint8_t)i;
                break;
            }
    app_say("EDIT", part == PT_PROG ? "CHORDS" : T[part]);
}
static void tune_bar(int by)
{
    ui.bar = (uint8_t)((ui.bar + 8 + by) % 8);
    ui.sel = ui.mine = 0;
    say_num("BAR", ui.bar + 1);
}
static void changing(void)                       /* before the first change of a visit: SEQ held undoes them all */
{
    if (!ui.kept || eng_new_waiting())
        eng_keep();
    ui.kept = ui.dirty = 1;
}
static int part_of(int l) { return l == L_DRUMS ? PT_DRUM : l == L_BASS ? PT_BASS : l == L_MELODY ? PT_SEQ : PT_PROG; }
static int drumming(void) { return ui.page == PG_EDIT && ui.part == PT_DRUM; }
static void edit_button(void)
{
    if (ui.page == PG_EDIT) {
        if (ui.part == PT_SEQ)
            edit_open(PT_LEAD);
        else
            ui.page = PG_LAYER;
        return;
    }
    edit_open(part_of(ui.layer));
}

/* the drums: a tap puts a step in or takes it out; held, the first knob is how hard it is */
static void drum_awake(void)                     /* what a hand writes is to be heard */
{
    if (ctl.p[L_DRUMS][P_VAR] < 0.2f && ui.inst != DR_KICK && ui.inst != DR_OH)
        ctl.p[L_DRUMS][P_VAR] = 0.2f;
}
static void drum_needs(const char *who, int d)    /* there is none to hear now: say how */
{
    char t[20], n[8];
    copy20(t, "DENSITY ");
    num(eng_drum_needs(d), n);
    cat(t, n);
    cat(t, "+");
    app_say(who, t);
}
static void drum_pick(int d)
{
    char t[20];
    ui.inst = (uint8_t)d;
    ui.tog = 0;
    if (!eng_drum_on(d) && !(song.dr.mine >> d & 1u) && d != DR_SNARE && d != DR_CRASH) {
        t[0] = 0;
        cat(t, DNAME[d]);
        cat(t, " NEEDS");
        drum_needs(t, d);
    }
    if (!ctl.play)
        eng_preview(PT_DRUM, d);
}
static void drum_step(int i, uint32_t k, int down)
{
    uint16_t bit = (uint16_t)(1u << i);
    if (down) {
        ui.sel = (uint8_t)i;
        if (eng_drum_vel(ui.inst, i))
            ui.tog |= bit;
        else {
            ui.tog &= (uint16_t)~bit;
            changing();
            drum_awake();
            eng_drum_set(ui.inst, i, eng_drum_usual(ui.inst, i));
        }
        if (!ctl.play)
            eng_preview(PT_DRUM, ui.inst);
    } else if (ui.tog & bit) {
        ui.tog &= (uint16_t)~bit;
        if (plat_ms() - ui.down_t[k] < 350u) {
            changing();
            eng_drum_set(ui.inst, i, 0);
        }
    }
}
static void drum_knob(int k, int32_t e)
{
    int i, v, any = 0;
    if (k == 0) {
        ui.tog = 0;                              /* they are held to be turned, not to go */
        for (i = 0; i < 17; i++) {               /* every step held; with none, the last one touched */
            int st = i < 16 ? i : ui.sel;
            if ((i < 16 ? !(ui.keys >> WK[i] & 1u) : any) || (v = eng_drum_vel(ui.inst, st)) == 0)
                continue;
            any = 1;
            changing();
            drum_awake();
            eng_drum_set(ui.inst, st, clamp(v + 4 * e, 8, 127));
        }
    } else if (k == 1) {
        changing();
        song.dr.lv[ui.inst] = (uint8_t)clamp((int32_t)song.dr.lv[ui.inst] + 4 * e, 0, 127);
    } else if (k == 3)
        ctl.verb[VERB_OF(ui.inst)] = (uint8_t)clamp(ctl.verb[VERB_OF(ui.inst)] + 2 * e, 0, 100);
    else if (DLEN[ui.inst] >= 0)
        turn(&ctl.env[L_DRUMS][DLEN[ui.inst]], e);
}
static void step_key(int i, int down, uint32_t vel)
{
    cell_t *c = cells() + i;
    int j;
    if (i >= steps())
        return;
    if (down) {
        ui.was_on = (c->f & CF_ON) && ui.sel == i && ui.mine;
        ui.mine = 1;
        ui.turned = 0;
        ui.step_t = went_down();
        ui.sel = (uint8_t)i;
        if (!(c->f & CF_ON)) {                   /* a new one: the note of the step before it, so it always belongs */
            changing();
            c->deg = c->alt = 0;
            for (j = i - 1; j >= 0; j--)
                if (cells()[j].f & CF_ON) {
                    c->deg = c->alt = cells()[j].deg;
                    break;
                }
            c->off = 0;
            c->len = tuning() ? 16 : ui.part == PT_LEAD ? 32 : 8;
            c->vel = (uint8_t)clamp((int32_t)vel, 50, 100);
            c->f = CF_ON;
        }
        if (!ctl.play)
            eng_preview(ui.part, c->deg);
    } else if (ui.sel == i) {
        if (ui.was_on && !ui.turned && ui.step_t && plat_ms() - ui.step_t < 350u) {
            changing();
            c->f = 0;
        }
        ui.step_t = 0;
    }
}
static void step_knob(int k, int32_t e)
{
    cell_t *c = cells() + ui.sel;
    ui.turned = 1;
    if (k == 3) {
        if (ui.part == PT_SEQ) {
            changing();
            song.n = (uint8_t)clamp((int32_t)song.n + e, 3, 16);
            if (ui.sel >= song.n)
                ui.sel = (uint8_t)(song.n - 1u);
        } else
            turn(&ctl.p[ui.layer][P_VOL], e);
        return;
    }
    if (!(c->f & CF_ON))
        return;
    changing();
    if (k == 0) {
        c->deg = (int8_t)clamp(c->deg + e, ui.part == PT_BASS ? -2 : c->f & CF_HAND ? -14 : -5, ui.part == PT_BASS ? 9 : c->f & CF_HAND ? 28 : tuning() ? 14 : 10);
        c->alt = c->deg;                         /* the player's word: the same every time, never bent to the chord */
        c->f |= CF_MINE | CF_ON;
        if (!ctl.play)
            eng_preview(ui.part, c->deg);
    } else if (k == 1)
        c->len = (uint8_t)clamp((int32_t)c->len + e * (ui.part == PT_LEAD ? 8 : 2), 4, c->f & CF_HAND ? 252 : ui.part == PT_LEAD ? 128 : 48);
    else
        c->vel = (uint8_t)clamp((int32_t)c->vel + 4 * e, 20, 110);
}

/* ---- the layers: SEL */
static int subs(void) { return ui.sub && ui.page == PG_MIX; }      /* what four things the mix, and SEL held, are showing */
static const char *four_name(int i) { return subs() ? SNAME[i] : LNAME[i]; }
static uint16_t four_rgb(int i) { return subs() ? SRGB(i) : LRGB(i); }
static int four_mute(int i) { return subs() ? ctl.smute[i] : ctl.mute[i]; }
static int four_out(int i) { return subs() ? eng.smute[i] : eng.mute[i]; }       /* as it sounds */
static uint32_t four_mutes(void)
{
    uint32_t i, m = 0;
    for (i = 0; i < NLAYERS; i++)
        m |= (uint32_t)ctl.mute[i] << i | (uint32_t)eng.mute[i] << (i + 4u) | (uint32_t)ctl.smute[i] << (i + 8u) | (uint32_t)eng.smute[i] << (i + 12u);
    return m | (uint32_t)subs() << 16;
}
static int hidden_mute(int layer)                /* something is out in a layer of the mix: its number says so from the other */
{
    int i, m = 0;
    for (i = 0; i < NLAYERS; i++)
        m |= layer ? ctl.smute[i] : ctl.mute[i];
    return m;
}
static void mute(int l, int part)                /* heard as the finger lands; or, a drop on its way, when it does */
{
    volatile uint8_t *m = part ? &ctl.smute[l] : &ctl.mute[l];
    *m ^= 1u;
    ui.dirty = 1;
    if (eng.brk >= 2)
        app_say(part ? SNAME[l] : LNAME[l], *m ? "OFF AT DROP" : "ON AT DROP");
    else
        app_say(part ? SNAME[l] : LNAME[l], *m ? "MUTED" : "ON");
}
static void open_layer(int l)
{
    ui.peek = 1;
    ui.layer = (uint8_t)l;
    if (ui.page == PG_EDIT)                      /* the same page, of another layer */
        edit_open(part_of(l));
    else if (ui.page != PG_ENV && ui.page != PG_LFO)
        ui.page = PG_LAYER;
}
static int layer_page(void) { return ui.page == PG_LAYER || ui.page == PG_EDIT || ui.page == PG_ENV || ui.page == PG_LFO; }
static int glo_held(void) { return ui.glo_t && (ui.glo_used || plat_ms() - ui.glo_t > 180u); }
static int sel_held(void) { return ui.sel_t && (ui.sel_used || plat_ms() - ui.sel_t > 180u); }
static void sel_button(uint32_t btn)             /* let go */
{
    if (!ui.sel_t || (btn >> B_SEL & 1u))
        return;
    if (!ui.sel_used && plat_ms() - ui.sel_t < 500u)
        open_layer(layer_page() ? (ui.layer + 1) % NLAYERS : ui.layer);
    ui.sel_t = 0;
}

static int save_held(void) { return ui.save_t && (ui.save_used || plat_ms() - ui.save_t > 180u); }
#define SEQ_HOLD 700u                            /* (a slow click is still a click) */
static int seq_held(void) { return ui.seq_t && (ui.seq_used || plat_ms() - ui.seq_t > SEQ_HOLD); }
static int ideas_held(void) { return save_held() || seq_held(); }
static void idea_say(int i, const char *what)
{
    char t[12];
    t[0] = 0;
    cat(t, "IDEA ");
    num(i + 1, t + 5);
    app_say(t, what);
}
static void idea_keep(int i, const char *what)
{
    const int n = ui.idea_b * NIDEAS + i;
    int w = waiting_at(n);
    ui.idea_k = 0;
    if (w < 0)
        for (w = 0; w < NWAIT && wait_of[w]; w++) {}
    if (w == NWAIT) {
        app_say("STOP FIRST", "TO STORE MORE");
        return;
    }
    wait_of[w] = eng_idea_get(&idea_wait[w], ui.idea_b) ? (uint8_t)(n + 1) : 0;
    if (wait_of[w])
        idea_say(i, what);
}
static void rec_stop(void);
static void idea_key(int i, int down)            /* SAVE held: an empty one keeps what sounds; a full one, only if it is held .. */
{
    if (!down) {
        ui.idea_k = 0;
        app_say("HOLD", "TO REPLACE");
        return;
    }
    ui.save_used = 1;
    ui.idea_k = 0;
    if (i >= NIDEAS)
        return;
    if (ui.idea_b != eng.bank)
        app_say(BANK[ui.idea_b], "IS NOT ON");
    else if (idea_at(ui.idea_b * NIDEAS + i)) {
        ui.idea_k = (uint8_t)(i + 1);
        ui.idea_t = plat_ms();
    } else
        idea_keep(i, "STORED");
}
static void idea_play(int i)                     /* SEQ held: that one comes in */
{
    const int n = ui.idea_b * NIDEAS + i;
    ui.seq_used = 2;
    if (i >= NIDEAS)
        return;
    if (!idea_at(n)) {
        idea_say(i, "EMPTY");
        return;
    }
    if (ui.rec)
        rec_stop();
    ui.idea_n = (uint8_t)n;
    idea_go(n);
    ui.kept = 0;
    ui.dirty = 1;
    idea_say(i, ctl.play ? "COMING IN" : BANK[ui.idea_b]);
}
#define IDEA_HOLD 800u
static void ideas_tick(uint32_t now)             /* .. and then it is what sounds that is kept there. And the flash, once it is quiet */
{
    if (ui.idea_k && ui.idea_b == eng.bank && now - ui.idea_t >= IDEA_HOLD)
        idea_keep(ui.idea_k - 1, "REPLACED");
    if (ctl.play || ui.keys || ui.save_t)
        ui.rest_t = now;
    else if (ideas_waiting() && now - ui.rest_t > 700u && ideas_save())
        app_say("IDEAS", "NOT SAVED");
}
static void save_button(uint32_t btn)            /* let go: it saves; unless it was held, for the ideas */
{
    if (!ui.save_t || (btn >> B_SAVE & 1u))
        return;
    if (!ui.save_used && plat_ms() - ui.save_t < 500u) {
        if (ctl.play)
            app_say("STOP FIRST", "TO SAVE");    /* the flash holds the sound while it writes */
        else if (settings_save() == 0) {
            ui.dirty = 0;
            app_say("SAVED", "");
        } else
            app_say("SAVE", "FAILED");
    }
    ui.save_t = 0;
}

static void glo_button(uint32_t btn)             /* let go: its page; unless it was held, for the resets */
{
    if (!ui.glo_t || (btn >> B_GLO & 1u))
        return;
    if (!ui.glo_used && plat_ms() - ui.glo_t < 500u) {
        ui.peek = 1;
        ui.page = ui.page == PG_GLOBAL ? PG_MIX : PG_GLOBAL;
    }
    ui.glo_t = 0;
}

/* ---- the slots */
static void slot_key(int i, int down)
{
    const char *n = FXN[ctl.fx[i].type][0];
    if (!down && !(ui.slot_dn >> i & 1u))        /* (it went down as something else) */
        return;
    ui.slot_dn = (uint8_t)((ui.slot_dn & ~(1u << i)) | (uint32_t)(down != 0) << i);
    if (down) {
        ui.was_latched = (uint8_t)((ui.was_latched & ~(1u << i)) | (uint32_t)ctl.fx_on[i] << i);
        if (ui.page == PG_FXEDIT && ui.slot != i && ctl.fx_on[i])
            ui.was_latched &= (uint8_t)~(1u << i);        /* already on, and only being chosen */
        ui.slot = (uint8_t)i;
        ui.slot_t[i] = plat_ms();
        ctl.fx_on[i] = 1;
        app_say("FX", n);
    } else if (ui.was_latched >> i & 1u) {
        ctl.fx_on[i] = 0;
        app_say(n, "OFF");
    } else if (plat_ms() - ui.slot_t[i] >= 300u)
        ctl.fx_on[i] = 0;
    else
        app_say(n, "ON");
}
static void slot_amt(int i, int32_t e)           /* how much of it; the noise is its knob: opening it brings it in, from the
                                                  * bottom, and closing it takes it out */
{
    int hand = ctl.fx[i].type == FX_NOISE;
    if (hand && !ctl.fx_on[i])
        ctl.fx[i].amt = 0.0f;
    turn(&ctl.fx[i].amt, e);
    if (hand)
        ctl.fx_on[i] = ctl.fx[i].amt > 0.0f;
}
/* what an effect's first control goes through one by one, a click each: the echo's times, the roll's rates, the filter's two, the gate's
 * patterns; 0, it is a knob like any other */
static int fx_choices(int type) { return type == FX_ECHO || type == FX_ROLL ? 3 : type == FX_FILTER ? 2 : type == FX_GATE ? 5 : 0; }
static void slot_a(volatile fx_t *x, int32_t e)
{
    const int n = fx_choices(x->type);
    int32_t at;
    if (!n) {
        turn(&x->a, e);
        return;
    }
    at = n == 2 ? x->a >= 0.5f : (int32_t)(x->a * ((float)n - 0.01f));
    x->a = ((float)clamp(at + e, 0, n - 1) + 0.5f) / (float)n;
}
static void slot_type(int e)                     /* the next effect this slot may have */
{
    int t = ctl.fx[ui.slot].type, w = ctl.fx[ui.slot].where, i;
    fx_t x;
    for (i = 0; i < NFX; i++) {
        t = (t + (e > 0 ? 1 : NFX - 1)) % NFX;
        if (eng_fx_free(ui.slot, t))
            break;
    }
    eng_fx_init(&x, t);
    if (eng_fx_where(t))
        x.where = (uint8_t)w;
    ctl.fx_on[ui.slot] = 0;
    ctl.fx[ui.slot] = x;
}

/* GLO held: back to how it came. Nothing is lost for good: OCT- takes the last one back, and what SAVE wrote stays */
static void reset(int what, const char *a, const char *b)
{
    char t[20];
    ui.glo_used = 1;
    ui.dirty = 1;
    ui.sel = 0;
    eng_reset(what);
    t[0] = 0;
    cat(t, a);
    if (b) { cat(t, " "); cat(t, b); }
    app_say("RESET", t);
}
static void reset_key(int white, int i)
{
    static const char *const PLAYS[NLAYERS] = {"PATTERN", "NOTES", "NOTES", "CHORDS"};
    if (white && i < NLAYERS)
        reset(RS_SOUND | i << 8, LNAME[i], "SOUND");
    else if (white && i < 2 * NLAYERS)
        reset(RS_NOTES | (i - NLAYERS) << 8, LNAME[i - NLAYERS], PLAYS[i - NLAYERS]);
    else if (white && i == 15)
        reset(RS_ALL, "ALL", 0);
    else if (!white && i < NSCENES)
        reset(RS_SCENE | i << 8, SCNAME[i], 0);
    else if (!white && i < NSCENES + NSLOTS) {
        char t[8] = "FX ", n[4];
        num(i - NSCENES + 1, n);
        cat(t, n);
        reset(RS_FX | (i - NSCENES) << 8, t, 0);
    }
}

/* ---- recording chords: SEL and REC, and they are played one after another, as long as it takes; the fourth, or REC, and they go
 * round from the next bar. With four, it goes on: one played takes the place of the one sounding, until REC */
static void rec_done(void)                       /* what there is, made four: a b a b; a b c c; a a a a */
{
    static const uint8_t AS[3][4] = {{0, 0, 0, 0}, {0, 1, 0, 1}, {0, 1, 2, 2}};
    uint8_t p[4];
    int i;
    for (i = 0; i < 4; i++)
        p[i] = ui.rec_ch[ui.rec_n < 4u ? AS[ui.rec_n - 1u][i] : i];
    eng_prog(p);
    ui.dirty = 1;
}
static void rec_start(void)
{
    if (eng.brk) {
        app_say("REC", "AFTER DROP");
        return;
    }
    ui.rec = 1;
    ui.rec_n = ui.rec_c = ui.rec_m = 0;
    ui.kept = 0;
    ui.msg_until = 0;
    if (ann_on())
        ann_say("REC", 0, ANN_NOW);
}
static void rec_stop(void)
{
    if (ui.rec == 1 && ui.rec_n)
        rec_done();
    eng_rec(0);
    ui.rec = 0;
    ui.kept = 0;
    app_say(ui.rec_c && ui.rec_m ? "CHORDS + LEAD" : ui.rec_c ? "CHORDS" : ui.rec_m ? "LEAD" : "REC", ui.rec_c || ui.rec_m ? "RECORDED" : "CANCELLED");
}
static void rec_lead(void)                       /* one of the lead's is about to sound: written, if there is a time to write it in */
{
    if (!ctl.play || (ui.rec == 1 && ui.rec_n))
        return;
    if (ui.rec == 1) {                           /* nothing but the lead: over the chords there are */
        ui.rec = 2;
        ctl.chord = -1;
    }
    if (!eng_new_waiting())
        changing();
    ui.rec_m = ui.dirty = 1;
    eng_rec(1);
}
static void rec_chord(int i)
{
    if (ui.rec == 1 || !eng_new_waiting())
        ui.rec_c = 1;
    if (ui.rec == 1) {
        ui.rec_ch[ui.rec_n++] = (uint8_t)i;
        if (ctl.play)
            ctl.chord = (int8_t)i;               /* (heard as it is played, until they go round) */
        else if (ui.rec_n < 4u)
            eng_preview(PT_PROG, i);
        if (ui.rec_n == 4u) {
            rec_done();
            ui.rec = 2;
            ctl.play = 1;
        }
    } else if (!eng_new_waiting()) {             /* (a hair early is for the next one) */
        const uint32_t each = eng.bank == BK_BERLIN ? 1u : 2u, at = eng.prog_at + (eng.step >= 14u && (eng.bar + 1u) % each == 0u);
        changing();
        ui.rec_ch[at & 3u] = song.prog[at & 3u] = (uint8_t)i;
    }
}

static void white(int i, uint32_t k, int down, uint32_t vel)
{
    if (down ? ui.save_t != 0 : ui.idea_k == i + 1) {
        idea_key(i, down);
        return;
    }
    if (ui.seq_t && down) {
        idea_play(i);
        return;
    }
    if (ui.glo_t && down) {
        reset_key(1, i);
        return;
    }
    if (ui.sel_t && down) {                      /* SEL held: the layers */
        ui.sel_used = 1;
        if (i < NLAYERS)
            open_layer(i);
        else if (i < 2 * NLAYERS)
            mute(i - NLAYERS, subs());
        return;
    }
    if (i < 7 && (down ? ui.rec != 0 : ui.rec_keys >> i & 1u)) {
        ui.rec_keys = (uint8_t)((ui.rec_keys & ~(1u << i)) | (uint32_t)(down != 0) << i);
        if (down)
            rec_chord(i);
        return;
    }
    if (ui.rec && down) {
        rec_lead();
        ui.lead[k] = (int8_t)lead_note(i - 7);
        eng_note(ui.lead[k], (int)vel);
        return;
    }
    if (drumming() && !(ui.lead[k] && !down)) {
        drum_step(i, k, down);
        return;
    }
    if (ui.page == PG_EDIT && ui.part != PT_PROG && !(ui.lead[k] && !down)) {
        step_key(i, down, vel);
        return;
    }
    if (ui.page == PG_EDIT && i < 7) {           /* the chords, one after another into the four places */
        char t[8];
        if (!down)
            return;
        ctl.chord = -1;
        changing();
        song.prog[ui.sel & 3u] = (uint8_t)i;
        ui.sel = (uint8_t)((ui.sel + 1u) & 3u);
        ui.dirty = 1;
        app_say("CHORD", chord_name(i, t));
        return;
    }
    if (i < 7) {
        char t[8];
        if (!down)
            return;
        ctl.chord = (int8_t)(ctl.chord == i ? -1 : i);
        app_say("CHORD", ctl.chord < 0 ? "AUTO" : chord_name(i, t));
    } else if (down) {
        ui.lead[k] = (int8_t)lead_note(i - 7);
        eng_note(ui.lead[k], (int)vel);
    } else if (ui.lead[k]) {
        eng_note(ui.lead[k], 0);
        ui.lead[k] = 0;
    }
}

static void black(int i, int down)
{
    if (ui.glo_t && down) {
        reset_key(0, i);
        return;
    }
    if (drumming() && i < NSCENES + NSLOTS && (down || i < NSCENES)) {      /* (a slot let go still has to know) */
        if (down && i < NDRUMS)
            drum_pick(i);
        return;
    }
    if (i < NSCENES) {
        if (down) {
            eng_scene(i);
            app_say("SCENE", SCNAME[i]);
        }
        return;
    }
    if (i < NSCENES + NSLOTS)
        slot_key(i - NSCENES, down);
    else if (down && i == 9) {
        ctl.tension = ctl.space = 0.5f;
        app_say("TENSION / SPACE", "RESET");
    } else if (down)
        mute(ui.layer, 0);
}

static void the_one_before(void)                 /* SEQ held, OCT-: as many times as there are */
{
    ui.seq_used = 2;
    if (eng_idea_waiting()) {
        eng_idea(0);
        app_say("UNDO", "IDEA");
        return;
    }
    if (ui.page == PG_FX || ui.page == PG_FXEDIT) {
        eng_fx_back();
        app_say("UNDO", "FX SET");
    } else if (eng_back())
        app_say("UNDO", "PATTERN");
    else
        app_say("NOTHING", "TO UNDO");
    ui.dirty = 1;
}

static int rec_held(void) { return !ui.rec_dn && (ui.btn >> B_REC & 1u); }
static int counting(void) { return ctl.play && (rec_held() || ctl.brk_hit || (eng.brk && !ui.peek)); }    /* the break's screen, and its knobs */
/* SELECT is which drop it is: with REC held, and after, until the last beat (but on GLO's page, where it is the style) */
static int drop_open(void) { return rec_held() || (counting() && eng.brk < 3 && eng.to_drop > DROP_SET && ui.page != PG_GLOBAL); }
static void climb(int d)                         /* REC held, OCT- OCT+: how long the climb is */
{
    char t[12];
    ctl.build = (uint8_t)fm_clampf((float)(ctl.build + d), 0.0f, (float)(NBUILD - 1));
    ui.dirty = 1;
    num(BUILD_BARS(ctl.build), t);
    cat(t, ctl.build ? " BARS" : " BAR");
    app_say("DROP IN", t);
}
static void button(uint32_t k)
{
    if (k == B_EDIT || k == B_ENV || k == B_LFO || k == B_FX)
        ui.peek = 1;
    switch (k) {
    case B_HOME:
        if (ui.page == PG_MIX && (ui.sel_t || !counting())) {      /* already there: its other layer (unless the break covers it) */
            ui.sub ^= 1u;
            app_say(ui.sub ? "LAYER 2" : "LAYER 1", ui.sub ? "PARTS" : "TRACKS");
        } else if (ui.page != PG_MIX)
            ui.sub = 0;
        ui.page = PG_MIX;
        ui.peek = 0;
        ui.sel_used = 1;
        break;
    case B_GLO:                                  /* its page, when it comes up */
        ui.glo_t = went_down();
        ui.glo_used = 0;
        break;
    case B_PLAY:
        if (ui.rec)                              /* (stopped: they start; playing: it stops with them kept) */
            rec_stop();
        ctl.play ^= 1u;
        break;
    case B_REC:
        if (ui.rec || ui.btn_now >> B_SEL & 1u) {
            ui.rec_dn = ui.sel_used = 1;
            if (!ui.rec)
                rec_start();
            else {
                rec_stop();
                if (ui.rec_n)                    /* (stopped: what has been recorded is heard) */
                    ctl.play = 1;
            }
            break;
        }
        ui.peek = 0;
        if (ctl.play)
            ctl.brk_hit = 1;
        else
            app_say("DROP", DROP[ctl.drop]);
        break;
    case B_SEQ:                                  /* answered when it comes up */
        ui.seq_t = went_down();
        ui.seq_used = 0;
        ui.idea_b = eng.bank;
        break;
    case B_EDIT:
        if (ui.page == PG_FX || ui.page == PG_FXEDIT)
            ui.page = ui.page == PG_FX ? PG_FXEDIT : PG_FX;
        else
            edit_button();
        break;
    case B_SEL:
        ui.sel_t = went_down();
        ui.sel_used = 0;
        break;
    case B_ENV: ui.page = ui.page == PG_ENV ? PG_LAYER : PG_ENV; break;
    case B_LFO: ui.page = ui.page == PG_LFO ? PG_LAYER : PG_LFO; break;
    case B_FX:
        if (ui.page == PG_FX || ui.page == PG_FXEDIT)
            ui.page = ui.back;
        else {
            ui.back = ui.page == PG_EDIT ? PG_LAYER : ui.page;
            ui.page = PG_FX;
        }
        break;
    case B_ARP: ctl.autolead ^= 1u; app_say("LEAD", ctl.autolead ? "AUTO" : "MANUAL"); break;
    case B_SAVE:
        ui.save_t = went_down();
        ui.save_used = ui.idea_k = 0;
        ui.idea_b = eng.bank;
        break;
    case B_OCTDN:
        if (!ui.glo_t && !ui.seq_t && !rec_held() && ui.page == PG_EDIT && tuning()) {
            tune_bar(-1);
            break;
        }
        if (ui.glo_t) {
            ui.glo_used = 1;
            ui.dirty = 1;
            if (eng_unreset())
                app_say("UNDO", "RESET");
            else
                app_say("NOTHING", "TO UNDO");
            break;
        }
        if (ui.seq_t) {
            the_one_before();
            break;
        }
        if (rec_held()) {
            climb(-1);
            break;
        }
        if (ui.oct > -2) ui.oct--; say_num("OCTAVE", ui.oct); break;
    case B_OCTUP:
        if (!rec_held() && ui.page == PG_EDIT && tuning()) {
            tune_bar(1);
            break;
        }
        if (rec_held()) {
            climb(1);
            break;
        }
        if (ui.oct < 1) ui.oct++; say_num("OCTAVE", ui.oct); break;
    default: break;
    }
}

static void something_new(void)
{
    static const char *const SAY[5][2] = {{"NEW", "DRUM PATTERN"}, {"NEW", "BASSLINE"}, {"NEW", "SYNTH PATTERN"}, {"NEW", "CHORDS"}, {"NEW", "PATTERN"}};
    static const uint8_t PARTS[5] = {PT_TOM, PT_BASS, PT_SEQ | PT_LEAD, PT_PROG, PT_BASS | PT_SEQ | PT_LEAD | PT_PROG | PT_TOM};
    int w = layer_page() ? ui.layer : 4;
    if (ui.page == PG_FX || ui.page == PG_FXEDIT) {
        eng_fx_new();
        ui.dirty = 1;
        app_say("NEW", "FX SET");
        return;
    }
    if (drumming()) {
        char t[20];
        eng_new(PT_DRUM | ui.inst << 8);
        drum_awake();
        ui.dirty = 1;
        t[0] = 0;
        cat(t, DNAME[ui.inst]);
        cat(t, " PATTERN");
        app_say("NEW", t);
        return;
    }
    eng_new(ui.page == PG_EDIT ? ui.part : PARTS[w]);
    if ((PARTS[w] & PT_PROG) && ctl.chord >= 0)  /* new chords are to be heard */
        ctl.chord = -1;
    ui.dirty = 1;
    app_say(SAY[w][0], SAY[w][1]);
}
static void seq_button(uint32_t btn)             /* let go: something new; unless it was held, for the ideas or OCT-, the one before */
{
    if (!ui.seq_t)
        return;
    if (seq_held() && !ui.seq_used)
        ui.seq_used = 1;
    if (!(btn >> B_SEQ & 1u)) {
        ui.seq_t = 0;
        if (!ui.seq_used)
            something_new();
    }
}

/* tension and space side by side, as the screen has them: the lower two of the big knobs. What chooses is out of their way */
enum { KN_TENSION = EN_PRESET, KN_SPACE = EN_ALGO, KN_SOUND = EN_SELECT };
static void encoder(int r, int32_t e)
{
    int l = ui.layer, k = r - EN_K1;
    char t[8];
    if ((ui.save_t || ui.seq_t) && r == KN_SOUND) {      /* SAVE or SEQ held: the ideas of another style */
        *(ui.save_t ? &ui.save_used : &ui.seq_used) = 2;
        ui.idea_k = 0;
        ui.idea_b = (uint8_t)((ui.idea_b + (e > 0 ? 1 : NBANKS - 1)) % NBANKS);
        return;
    }
    ui.dirty = 1;
    if (r == KN_TENSION)
        say_num("TENSION", pc(turn(&ctl.tension, e)));
    else if (r == KN_SPACE)
        say_num("SPACE", pc(turn(&ctl.space, e)));
    else if (k >= 0 && k < NBFX && counting()) {
        turn(&ctl.bfx[k], e);
        if (k == BF_FILTER && fm_fabsf(ctl.bfx[k] - 0.5f) < 0.004f)
            ctl.bfx[k] = 0.5f;
    } else if (r == KN_SOUND && (rec_held() || (counting() && ui.page != PG_GLOBAL))) {
        if (!drop_open())
            return;
        ctl.drop = (uint8_t)((ctl.drop + (e > 0 ? 1 : NDROPS - 1)) % NDROPS);
        app_say("DROP", DROP[ctl.drop]);
    } else if (r == KN_SOUND && (ui.page == PG_FX || ui.page == PG_FXEDIT)) {
        slot_type(e);
        app_say("FX", FXN[ctl.fx[ui.slot].type][0]);
    } else if (r == KN_SOUND && ui.page == PG_GLOBAL) {         /* a whole style: at the next bar, or with the drop */
        if (ui.rec)
            rec_stop();                          /* (it was for the one that goes) */
        ctl.bank = (uint8_t)((ctl.bank + (e > 0 ? 1 : NBANKS - 1)) % NBANKS);
        app_say("STYLE", BANK[ctl.bank]);
    } else if (r == KN_SOUND) {
        ctl.sound[l] = (uint8_t)(((int32_t)ctl.sound[l] + (e > 0 ? 1 : NSOUND[l] - 1)) % NSOUND[l]);
        app_say(LNAME[l], sound_name(l));
    } else if (drumming())
        drum_knob(k, e);
    else if (ui.page == PG_EDIT && ui.part != PT_PROG)
        step_knob(k, e);
    else if (ui.page == PG_EDIT) {               /* the chords: K1 the place, K2 its chord */
        if (k == 0)
            ui.sel = (uint8_t)((ui.sel + (uint32_t)(e + 400)) & 3u);
        else if (k == 1) {
            changing();
            song.prog[ui.sel & 3u] = (uint8_t)((song.prog[ui.sel & 3u] + e + 700) % 7);
        }
        else if (k == 3)
            turn(&ctl.p[l][P_VOL], e);
    } else if (ui.page == PG_ENV) {
        turn(&ctl.env[l][k], e);
        if (l == L_DRUMS && k == EN_R && !eng_drum_on(DR_TOM))
            drum_needs("TOMS NEED", DR_TOM);
    } else if (ui.page == PG_LFO) {                /* rhythm, depth, shape, what it moves */
        volatile lfo_t *f = &ctl.lfo[l];
        if (k == 0)
            f->rate = (uint8_t)clamp((int32_t)f->rate + e, 0, NLRATE - 1);
        else if (k == 1)
            turn(&f->depth, e);
        else if (k == 2)
            f->shape = (uint8_t)clamp((int32_t)f->shape + e, 0, NLS - 1);
        else
            f->dest = (uint8_t)clamp((int32_t)f->dest + e, 0, NLD - 1);
        if (k != 1 && f->depth <= 0.0f)
            f->depth = 0.4f;                     /* a hand that shapes it wants to hear it */
    } else if (ui.page == PG_FX) {
        ui.slot = (uint8_t)k;
        slot_amt(k, e);
    } else if (ui.page == PG_FXEDIT) {
        volatile fx_t *x = &ctl.fx[ui.slot];
        if (k == 0)
            slot_type(e);
        else if (k == 1 && x->type == FX_NOISE)
            slot_amt(ui.slot, e);
        else if (k == 1 && eng_fx_where(x->type))
            x->where = (uint8_t)clamp((int32_t)x->where + e, 0, FX_ALL);
        else if (k == 2 && FXN[x->type][k])
            slot_a(x, e);
        else if (k == 3 && FXN[x->type][k])
            turn(&x->b, e);
    } else if (ui.page == PG_LAYER)
        turn(&ctl.p[l][k], e);
    else if (ui.page == PG_MIX)
        turn(ui.sub ? &ctl.sub[k] : &ctl.p[k][P_VOL], e);
    else if (k == 0) {
        ctl.key = (int8_t)clamp(ctl.key + e, -6, 5);
        app_say("KEY", chord_name(0, t));
    } else if (k == 1)
        ctl.bpm = (uint8_t)clamp((int32_t)ctl.bpm + e, 112, 132);
    else if (k == 2)
        ctl.swing = (uint8_t)clamp((int32_t)ctl.swing + e, 0, 30);
    else {
        ctl.scale = (uint8_t)clamp((int32_t)ctl.scale + e, 0, NSCALES - 1);
        app_say("SCALE", SCALE[ctl.scale]);
    }
}

static void lights(void)
{
    uint32_t b = 0, db = 0, k = 0, dk = 0, now = plat_ms(), i, blink = (now / 120u) & 1u;
    int w = eng_scene_waiting(), ln = (int)eng.lead_note;
    int fxp = ui.page == PG_FX || ui.page == PG_FXEDIT;
    for (i = 0; i < NSLOTS; i++) {
        fxp |= ctl.fx_on[i] && blink;            /* one left on: FX winks */
        if (!drumming())
            *(ctl.fx_on[i] ? &k : &dk) |= 1u << BK[NSCENES + i];
    }
    b |= (uint32_t)fxp << B_FX | (uint32_t)(layer_page() || ui.sel_t) << B_SEL | (uint32_t)(ui.page == PG_ENV) << B_ENV | (uint32_t)(ui.page == PG_LFO) << B_LFO;
    db |= 1u << B_FX | 1u << B_SEL | 1u << B_ENV | 1u << B_LFO;
    b |= (uint32_t)(ui.page == PG_MIX && !(ui.sub && (now / 400u) & 1u)) << B_HOME | (ui.page == PG_GLOBAL) << B_GLO | (uint32_t)ctl.autolead << B_ARP;
    b |= (uint32_t)(eng_new_waiting() && blink) << B_SEQ | (uint32_t)(ui.save_t || (ideas_waiting() ? (now / 400u) & 1u : ui.dirty && !ctl.play)) << B_SAVE;
    b |= (uint32_t)(eng.brk == 1 || (ctl.play && rec_held()) || (eng.brk > 1 && (eng.to_drop > 16u ? eng.step % 4u < 2u : eng.step % 2u == 0))) << B_REC | (uint32_t)(ui.page == PG_EDIT || ui.page == PG_FXEDIT) << B_EDIT;
    if (ui.rec)                                  /* recording: two short ones a second, as nothing else winks */
        b = (b & ~(1u << B_REC)) | (uint32_t)(now % 1000u < 90u || (now % 1000u >= 200u && now % 1000u < 290u)) << B_REC;
    if (ctl.play)                                /* PLAY beats time */
        *(eng.step % 4u < 2u ? &b : &db) |= LED_PLAY_GREEN;
    db |= 1u << B_HOME | 1u << B_GLO | 1u << B_ARP | 1u << B_SEQ | 1u << B_EDIT | 1u << B_REC | 1u << B_PLAY | 1u << B_SAVE | 1u << B_OCTDN | 1u << B_OCTUP;
    if (ideas_held()) {                           /* the ideas there are; the one coming in winks */
        for (i = 0, k = dk = 0; i < NIDEAS; i++)
            *(idea_at((int)(ui.idea_b * NIDEAS + i)) && (!eng_idea_waiting() || ui.idea_n != ui.idea_b * NIDEAS + i || blink) ? &k : &dk) |= 1u << WK[i];
        plat_lights(b, k, db & ~b, dk & ~k, 2);
        return;
    }
    if (ui.glo_t) {                              /* what can be reset; and whether it can be taken back */
        for (i = 0, k = dk = 0; i < 16u; i++)
            *(i < 2u * NLAYERS || i == 15u ? &k : &dk) |= 1u << WK[i];
        for (i = 0; i < 11u; i++)
            *(i < NSCENES + NSLOTS ? &k : &dk) |= 1u << BK[i];
        b |= (uint32_t)eng_unreset_can() << B_OCTDN;
        plat_lights(b, k | ui.keys, db & ~b, dk & ~k, 2);
        return;
    }
    if (ui.sel_t) {                              /* the layers: the open one; which ones sound */
        for (i = 0; i < 2u * NLAYERS; i++)
            *((i < NLAYERS ? ui.layer == i : !four_mute((int)i - NLAYERS)) ? &k : &dk) |= 1u << WK[i];
    } else if (drumming()) {
        for (i = 0; i < 16u; i++)
            *((eng_drum_vel(ui.inst, (int)i) != 0) != (ctl.play && eng.step == i) ? &k : &dk) |= 1u << WK[i];
    } else if (ui.page == PG_EDIT && ui.part != PT_PROG) {       /* the steps: lit where there is a note, winking as it goes by */
        uint32_t at = ui.part == PT_BASS ? eng.step : ui.part == PT_SEQ ? eng.seq_at : eng.lead_at;
        for (i = 0; i < (uint32_t)steps(); i++)
            *(((cells()[i].f & CF_ON) != 0) != (ctl.play && at == i) ? &k : &dk) |= 1u << WK[i];
    } else for (i = 0; i < 16u; i++) {
        int on = i < 7u ? (ctl.chord >= 0 || ctl.play) && eng.chord == i : ln && lead_note((int)i - 7) + ctl.key == ln;
        *(on ? &k : &dk) |= 1u << WK[i];
    }
    for (i = 0; i < 16u && ui.rec && !ui.sel_t; i++) {     /* recording: the chords' keys breathe, the one sounding against them; the lead's are the lead's */
        const int on = i > 6u ? ln && lead_note((int)i - 7) + ctl.key == ln : ((now / 400u) & 1u) != (uint32_t)((ctl.play || ctl.chord >= 0) && eng.chord == i);
        k &= ~(1u << WK[i]);
        dk &= ~(1u << WK[i]);
        *(on ? &k : &dk) |= 1u << WK[i];
    }
    for (i = 0; i < NDRUMS && drumming(); i++)   /* the drum being written */
        *(ui.inst == i ? &k : &dk) |= 1u << BK[i];
    for (i = 0; i < NSCENES && !drumming(); i++)
        *(((int)i == w ? (int)blink : (int)i == ctl.scene) ? &k : &dk) |= 1u << BK[i];       /* lit: the one that is on; winking: the one to come */
    dk |= 1u << BK[9];
    *(ctl.mute[ui.layer] ? &dk : &k) |= 1u << BK[10];        /* lit: the open layer sounds */
    plat_lights(b, k | ui.keys, db & ~b, dk & ~k, 2);
}

static void key(uint32_t k, int down, uint32_t vel)
{
    int i;
    for (i = 0; i < 16; i++)
        if (WK[i] == k)
            white(i, k, down, vel);
    for (i = 0; i < 11; i++)
        if (BK[i] == k)
            black(i, down);
}
static void input(void)
{
    uint32_t keys, btn = plat_buttons(), i, up, dn, off = 0, again = 0, now = plat_ms();
    uint8_t vel[NKEYS];
    int32_t e;
    touch_ev_t t;
    keys = touch_keys();                         /* (the top row and the remote's; the rest come one by one) */
    if (!seen.taken) {
        for (i = 0, dn = seen.keys; i < NKEYS; i++)
            if (dn >> i & 1u && !(touch_is_on() && touch_sensed(i)))
                keys |= ~ui.keys & 1u << i;
        btn |= seen.btn & ~ui.btn;
        seen.taken = 1;
    }
    for (i = 0; i < NKEYS; i++)
        vel[i] = 0;
    while (touch_take(&t)) {
        i = 1u << t.key;
        if (t.type == TOUCH_PRESS) {
            again |= off & i;                    /* up and down again since the last time */
            keys |= i;
            ui.sensed |= i;
            vel[t.key] = t.vel;
        } else {
            off |= ui.keys & i;
            ui.sensed &= ~i;
        }
    }
    keys |= ui.sensed;
    dn = keys & ~ui.keys;
    up = ui.keys & ~keys;
    for (i = 0; i < NKEYS; i++) {
        if (up >> i & 1u && now - ui.down_t[i] < 12u) {        /* long enough for the sound to have seen it */
            keys |= 1u << i;
            continue;
        }
        if ((up | again) >> i & 1u)
            key(i, 0, 0);
        if ((dn | again) >> i & 1u) {
            ui.down_t[i] = now;
            key(i, 1, vel[i] ? vel[i] : touch_vel(i));
        }
    }
    ui.btn_now = btn;
    for (i = 0; i < NB; i++)
        if ((btn & ~ui.btn) >> i & 1u)
            button(i);
    seq_button(btn);
    sel_button(btn);
    glo_button(btn);
    save_button(btn);
    ideas_tick(now);
    if (!(btn >> B_REC & 1u))
        ui.rec_dn = 0;
    ctl.brk = (uint8_t)(btn >> B_REC & 1u && ctl.play && !ui.rec_dn);
    for (i = 0; i < NE; i++)
        if ((e = plat_enc((int)i)) != 0)
            encoder((int)i, e);
    ui.keys = keys;
    ui.btn = btn;
    lights();
}
void app_input_only(void) { input(); }

/* ----------------------------------------------------------------- eyes --- */
/* five strips, each drawn only when what it shows has changed, one a frame: the sound never waits for the screen */
static uint32_t mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static void centre(int32_t x, int32_t w, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x + (w - text_w(f, s)) / 2, y, f, s, c); }

/* everything stands on four columns, one over each knob: 54 wide, 6 apart, 3 from the edges */
#define COL(i) (60 * (i) + 3)
#define COLW 54
static uint16_t blend(uint16_t c, uint16_t o, uint32_t a)       /* a sixteenths of c over o */
{
    uint32_t b = 16u - a;
    return (uint16_t)((((c >> 11) * a + (o >> 11) * b) >> 4) << 11 | (((c >> 5 & 63u) * a + (o >> 5 & 63u) * b) >> 4) << 5 | ((c & 31u) * a + (o & 31u) * b) >> 4);
}
static uint16_t tone(uint16_t c, uint32_t a) { return blend(c, C_BLACK, a); }
static void soft(int32_t x, int32_t y, uint16_t c)
{
    if ((uint32_t)x < cv_w && (uint32_t)y < cv_h)
        cv_pset(x, y, blend(c, swap16(cv_px[(uint32_t)y * cv_w + (uint32_t)x]), 9));
}
static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)      /* a rectangle, its corners taken off */
{
    if (w < 5 || h < 5) {
        cv_rect(x, y, w, h, c);
        return;
    }
    cv_rect(x + 2, y, w - 4, 1, c);
    cv_rect(x, y + 2, w, h - 4, c);
    cv_rect(x + 1, y + 1, w - 2, 1, c);
    cv_rect(x + 1, y + h - 2, w - 2, 1, c);
    cv_rect(x + 2, y + h - 1, w - 4, 1, c);
    soft(x + 1, y, c); soft(x, y + 1, c); soft(x + w - 2, y, c); soft(x + w - 1, y + 1, c);
    soft(x + 1, y + h - 1, c); soft(x, y + h - 2, c); soft(x + w - 2, y + h - 1, c); soft(x + w - 1, y + h - 2, c);
}
static void bar_h(int32_t x, int32_t y, int32_t w, int32_t h, int32_t f, uint16_t c)
{
    box(x, y, w, h, C_LINE);
    if (f > 0)
        box(x, y, f, h, c);
}

static const char *title(void)
{
    if (glo_held())
        return "RESET";
    if (ideas_held())
        return "IDEAS";
    if (ui.page == PG_EDIT)
        return ui.part == PT_DRUM ? "DRUM STEPS" : ui.part == PT_BASS ? "BASS NOTES" : ui.part == PT_SEQ ? "SEQUENCE NOTES" : ui.part == PT_LEAD ? "LEAD NOTES" : "CHORDS";
    if (ui.page == PG_FX || ui.page == PG_FXEDIT)
        return ui.page == PG_FX ? "FX" : "FX EDIT";
    if (ui.page == PG_ENV)
        return "ENVELOPE";
    if (ui.page == PG_LFO)
        return "LFO";
    return ui.page == PG_LAYER ? LNAME[ui.layer] : ui.page == PG_GLOBAL ? "GLOBAL" : ctl.scene >= 0 ? SCNAME[ctl.scene] : BANK[eng.bank];      /* the mix: the scene it is */
}

static const char *count(char *t)                /* bars to the drop; in the last one, beats */
{
    uint32_t n = eng.to_drop;
    if (n > 16u) {
        n = (n + 15u) / 16u;
        if (n > eng.build)
            n = eng.build;
        num((int32_t)n, t);
        cat(t, n > 1u ? " BARS" : " BAR");
    } else
        num((int32_t)((n + 3u) / 4u), t);
    return t;
}
/* the battery: three bars green, two yellow, one red, none a red outline; a bolt on green while a USB host powers it */
static int32_t battery(void)                     /* in the corner; where what is beside it ends */
{
    const int32_t b = plat_battery(), x = 216;
    const uint16_t c = b > 2 ? FXRGB : b > 1 ? RGB(255, 214, 10) : RGB(255, 59, 48);
    int32_t i;
    if (b < 0)
        return 236;
    box(x, 8, 18, 11, c);
    cv_rect(x + 18, 11, 2, 5, c);
    if (b > 3) {
        for (i = 0; i < 7; i++)
            cv_rect(x + (i < 4 ? 10 - i : 14 - i), 10 + i, i == 3 ? 5 : 2, 1, C_BLACK);
        return 208;
    }
    cv_rect(x + 1, 9, 16, 9, C_BLACK);
    for (i = 0; i < b; i++)
        cv_rect(x + 2 + 5 * i, 10, 4, 7, c);
    return 208;
}
static uint16_t idea_rgb(void)
{
    static const uint16_t C[NBANKS] = {RGB(255, 184, 60), RGB(90, 200, 255), RGB(255, 92, 60), RGB(170, 130, 255)};
    return C[ui.idea_b % NBANKS];
}
static void s_head(void)                         /* 0..27: the name or a message; key and tempo */
{
    char t[24], n[12];
    int i;
    cv_begin(240, 28, C_BLACK);
    if (ui.rec) {                                /* the four places: what is in them, the next one or the one sounding */
        box(3, 3, 236, 22, C_HOT);
        cv_text(9, 5, &FONT_B, "REC", C_BLACK);
        for (i = 0; i < 4; i++) {
            const int has = ui.rec == 2 || i < ui.rec_n, me = ui.rec == 2 ? !eng_new_waiting() && eng.prog_at == i : i == ui.rec_n;
            box(43 + 49 * i, 5, 46, 18, me ? C_WHITE : C_BLACK);
            t[0] = 0;
            if (has)
                chord_name(ui.rec == 2 ? song.prog[i] : ui.rec_ch[i], t);
            centre(43 + 49 * i, 46, 7, &FONT_XS, has ? t : me ? "?" : "-", me ? C_BLACK : C_WHITE);
        }
        cv_blit(0, 0);
        return;
    }
    if (ui.msg_until) {
        int32_t x = cv_text(4, 5, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 5, &FONT_B, ui.msg[1], RGB(255, 184, 60));
    } else {
        const char *sub = 0;                     /* beside the name: whose page it is, the sound, the bar, the render's share of its time */
        int32_t x = 8 + cv_text(4, 5, &FONT_B, title(), layer_page() ? LRGB(ui.layer) : ui.page == PG_FX || ui.page == PG_FXEDIT ? FXRGB : C_WHITE);
        if (ui.page == PG_ENV || ui.page == PG_LFO)
            sub = LNAME[ui.layer];
        if (ui.page == PG_LAYER)
            sub = sound_name(ui.layer);
        if (drumming())
            sub = DNAME[ui.inst];
        if (ideas_held())
            sub = BANK[ui.idea_b];
        if (ui.page == PG_GLOBAL || (ui.page == PG_EDIT && tuning() && !glo_held() && !ideas_held())) {
            copy20(t, ui.page == PG_GLOBAL ? "CPU " : "BAR ");
            num(ui.page == PG_GLOBAL ? (int32_t)plat_cpu_pct() : ui.bar + 1, n);
            cat(t, n);
            sub = t;
        }
        if (sub)
            x = 8 + cv_text(x, 6, &FONT_XS, sub, ideas_held() ? idea_rgb() : ui.page == PG_EDIT ? C_WHITE : C_GRAY);
        if (ui.page == PG_MIX && !glo_held() && !ideas_held()) {  /* which layer of the mix; the other one's number is red if something is out in it */
            for (i = 0; i < 2; i++, x += 18) {
                int me = ui.sub == i;
                box(x, 6, 16, 16, me ? C_WHITE : hidden_mute(i) ? C_HOT : C_LINE);
                centre(x, 16, 6, &FONT_XS, i ? "2" : "1", me ? C_BLACK : hidden_mute(i) ? C_WHITE : C_GRAY);
            }
        }
        i = eng_scene_waiting();
        if (ui.page == PG_MIX && !glo_held() && !ideas_held() && i >= 0) {        /* the scene the next bar brings; or key and tempo */
            copy20(t, "> ");
            cat(t, SCNAME[i]);
        } else if (ui.page == PG_GLOBAL) {       /* (both are below; what turns the styles is not) */
            i = -1;
            copy20(t, "SELECT: STYLE");
        } else {
            i = -1;
            chord_name(0, t);
            cat(t, "  ");
            num(ctl.bpm, n);
            if (eng_synced() && x + text_w(&FONT_XS, t) + text_w(&FONT_XS, "SYNC ") + text_w(&FONT_XS, n) <= battery())
                cat(t, "SYNC ");                 /* (a computer's clock sets it; where there is room to say so) */
            cat(t, n);
        }
        if (eng.brk < 2)
            cv_text(battery() - text_w(&FONT_XS, t), 6, &FONT_XS, t, i < 0 ? C_GRAY : RGB(255, 184, 60));
    }
    if (eng.brk >= 2) {                          /* wherever the player is: when it comes */
        int32_t w = text_w(&FONT_B, count(t));
        cv_rect(219 - w, 0, 21 + w, 28, C_BLACK);
        box(225 - w, 3, 12 + w, 22, C_HOT);
        cv_text(231 - w, 5, &FONT_B, t, C_BLACK);
    }
    cv_blit(0, 0);
}

static void bar_v(int32_t x, float v, uint16_t c, int32_t y0, int32_t h)
{
    int32_t f = (int32_t)(v * (float)h + 0.5f);
    box(x, y0, 12, h, C_LINE);
    box(x, y0 + h - f, 12, f, c);
    cv_rect(x, clamp(y0 + h - f - 1, y0, y0 + h - 3), 12, 3, C_WHITE);       /* its cap */
}

static void knob_text(int i, const char *v, const char *n, int on)
{
    centre(60 * i, 60, 84, &FONT_B, v, on ? C_WHITE : C_DIM);
    centre(60 * i, 60, 102, &FONT_XS, n, C_GRAY);
}
static void s_drum(void)                         /* the eight drums, a row each; the one being written, bright */
{
    int32_t d, i, y;
    char t[12];
    cv_begin(240, 120, C_BLACK);
    for (d = 0; d < NDRUMS; d++) {
        int me = ui.inst == d, on = eng_drum_on((int)d);
        y = 10 * d;
        if (me)
            cv_rect(0, y, 240, 10, RGB(44, 44, 54));
        cv_text(3, y - 2, &FONT_XS, DNAME[d], me ? C_WHITE : on ? C_GRAY : C_DIM);
        for (i = 0; i < 16; i++) {
            int32_t v = eng_drum_vel((int)d, (int)i), soft = v < 86, now = ctl.play && eng.step == i;
            uint16_t c = !v ? (now ? C_DIM : i & 4 ? RGB(18, 18, 22) : RGB(32, 32, 40)) : !on ? RGB(70, 70, 78) : now ? C_WHITE
                       : me ? (soft ? RGB(176, 62, 40) : RGB(255, 92, 60)) : soft ? RGB(92, 38, 28) : RGB(150, 58, 40);
            cv_rect(46 + 12 * i, y + 1, 11, 8, c);
        }
        if (me)                                  /* the step the first knob turns */
            cv_rect(46 + 12 * ui.sel, y + 9, 11, 1, C_WHITE);
    }
    i = eng_drum_vel(ui.inst, ui.sel);
    num(i, t);
    knob_text(0, i ? t : "-", "VELOCITY", i != 0);
    num(song.dr.lv[ui.inst], t);
    knob_text(1, t, "INST LEVEL", 1);
    if (DLEN[ui.inst] >= 0)
        num(pc(ctl.env[L_DRUMS][DLEN[ui.inst]]), t);
    knob_text(2, DLEN[ui.inst] >= 0 ? t : "-", "DECAY", DLEN[ui.inst] >= 0);
    num(ctl.verb[VERB_OF(ui.inst)], t);
    knob_text(3, t, "REVERB", 1);
    cv_blit(0, 28);
}
static void s_edit(void)                         /* the notes: a column a step, higher is higher; the chosen one white */
{
    int32_t i, n = steps(), at = ui.part == PT_BASS ? eng.step : ui.part == PT_SEQ ? eng.seq_at : tuning() && eng.lead_bar != ui.bar ? 99 : eng.lead_at;
    const cell_t *c = cells();
    char t[12];
    cv_begin(240, 120, C_BLACK);
    if (ui.part == PT_PROG) {
        for (i = 0; i < 4; i++) {
            int on = ui.sel == i, now = ctl.play && ctl.chord < 0 && eng.prog_at == i;
            box(COL(i), 10, COLW, 44, on ? C_WHITE : now ? LRGB(3) : C_LINE);
            if (on && now)
                box(COL(i) + 4, 45, COLW - 8, 5, LRGB(3));
            centre(COL(i), COLW, 23, &FONT_B, chord_name(song.prog[i], t), on || now ? C_BLACK : C_WHITE);
        }
        centre(0, 240, 62, &FONT_XS, "WHITE KEYS 1-7: ENTER CHORDS", C_GRAY);
        num(ui.sel + 1, t);
        knob_text(0, t, "STEP", 1);
        knob_text(1, chord_name(song.prog[ui.sel & 3u], t), "CHORD", 1);
        num(pc(ctl.p[ui.layer][P_VOL]), t);
        knob_text(3, t, "LEVEL", 1);
        cv_blit(0, 28);
        return;
    }
    for (i = 0; i < 16; i++) {                   /* beats, the end of a short sequence, and where it is now */
        uint16_t bg = i >= n ? C_BLACK : ctl.play && at == i ? C_DIM : i & 4 ? RGB(16, 16, 20) : RGB(26, 26, 32);
        cv_rect(15 * i, 2, 14, 76, bg);
    }
    cv_rect(0, tuning() ? 2 + 7 * 14 / 2 + 2 : 2 + 4 * 11 + 1, 15 * n, 1, C_DIM);         /* the root */
    for (i = 0; i < n; i++) {
        int32_t d = c[i].deg, x = 15 * i, w;
        if (!(c[i].f & CF_ON))
            continue;
        if (tuning()) {                          /* (answers and cuts, dimmer) */
            w = clamp((15 * c[i].len) / 8, 4, 240 - x);
            cv_rect(x, 2 + 7 * (14 - clamp(d, -7, 14)) / 2, w - 1, 4, ui.sel == i ? C_WHITE : c[i].f & (CF_STAB | CF_CHOP) ? LRGB(3) : LRGB(ui.layer));
            continue;
        }
        if (ui.part == PT_LEAD) {
            x += (15 * c[i].off) / 4;
            w = (15 * c[i].len) / 32;
        } else
            w = (15 * c[i].len) / 8;
        w = clamp(w, 4, 240 - x);
        cv_rect(x, 2 + 4 * (11 - clamp(d, -7, 11)) - 1, w - 1, 5, ui.sel == i ? C_WHITE : LRGB(ui.layer));
    }
    if (ui.sel < n)
        cv_rect(15 * ui.sel, 78, 14, 3, C_WHITE);
    c += ui.sel;
    i = (c->f & CF_ON) != 0;
    knob_text(0, i ? NOTE[(eng_note_of(ui.part, c->deg) + 120) % 12] : "-", "NOTE", 1);
    num((c->len + 4) / 8, t);
    if (c->len < 8)
        copy20(t, "1/2");
    knob_text(1, i ? t : "-", "LENGTH", 1);
    num(c->vel, t);
    knob_text(2, i ? t : "-", "VELOCITY", 1);
    num(ui.part == PT_SEQ ? song.n : pc(ctl.p[ui.layer][P_VOL]), t);
    knob_text(3, t, ui.part == PT_SEQ ? "STEPS" : "LEVEL", 1);
    cv_blit(0, 28);
}

static void s_env(void)                          /* the shape the four knobs make; the drums, four lengths */
{
    const volatile float *e = ctl.env[ui.layer];
    int32_t i, x, y, y0 = 0, a = 6 + (int32_t)(e[EN_A] * 50.0f), d = 8 + (int32_t)(e[EN_D] * 50.0f), r = 8 + (int32_t)(e[EN_R] * 60.0f), s = (int32_t)(e[EN_S] * 66.0f);
    char t[12];
    cv_begin(240, 120, C_BLACK);
    for (i = 0; i < 4; i++) {
        if (ui.layer == L_DRUMS) {
            bar_v(60 * i + 24, e[i], LRGB(0), 6, 76);
            cv_rect(60 * i + 19, 6 + 38, 3, 1, C_GRAY);          /* as it was made */
        }
        num(pc(e[i]), t);
        knob_text(i, t, ENAME[ui.layer != L_DRUMS][i], 1);
    }
    if (ui.layer != L_DRUMS)
        for (x = 0; x < 228; x++) {
            int32_t hold = 228 - r;
            y = x < a ? 72 * x / a : x < a + d ? 72 - (72 - s) * (x - a) / d : x < hold ? s : s * (228 - x) / r;
            y = 78 - y;                          /* its line, and a shade of it below */
            if (!x)
                y0 = y;
            cv_rect(6 + x, y, 1, 80 - y, tone(LRGB(ui.layer), 5));
            cv_rect(6 + x, y < y0 ? y : y0, 1, (y < y0 ? y0 - y : y - y0) + 3, LRGB(ui.layer));
            y0 = y;
        }
    cv_blit(0, 28);
}

static void s_lfo(void)                          /* two turns of it, as deep as it goes, and where it is */
{
    volatile lfo_t *f = &ctl.lfo[ui.layer];
    int32_t x, y, y0 = 40, at = (int32_t)(eng.lfo_ph[ui.layer] * 114.0f);
    char t[12];
    cv_begin(240, 120, C_BLACK);
    cv_rect(6, 40, 228, 1, C_LINE);
    for (x = 0; x < 228; x++) {
        float v = eng_lfo_wave(f->shape, (float)(x % 114) * (1.0f / 114.0f), 4u + (uint32_t)(x / 114) * 3u);
        y = 40 - (int32_t)(v * (4.0f + 32.0f * f->depth));
        if (!x)
            y0 = y;
        cv_rect(6 + x, y < 40 ? y : 40, 1, y < 40 ? 41 - y : y - 39, f->depth > 0.0f ? tone(LRGB(ui.layer), 4) : C_BLACK);
        cv_rect(6 + x, y < y0 ? y : y0, 1, (y < y0 ? y0 - y : y - y0) + 3, f->depth > 0.0f ? LRGB(ui.layer) : C_DIM);
        y0 = y;
    }
    if (f->depth > 0.0f)
        cv_rect(6 + at, 2, 2, 78, C_WHITE);
    num(pc(f->depth), t);
    knob_text(0, RATE[f->rate], "RATE", 1);
    knob_text(1, t, "DEPTH", 1);
    knob_text(2, SHAPE[f->shape], "SHAPE", 1);
    knob_text(3, DEST[ui.layer != L_DRUMS][f->dest], "DEST", 1);
    cv_blit(0, 28);
}

static const char *fx_text(const volatile fx_t *x, int k, char *t)       /* what a control says: 0 amt, 1 a, 2 b */
{
    static const char *const TR[5] = {"1/8", "1/16", "TRANCE", "3-3-2", "OFFBEAT"};
    float v = k == 0 ? x->amt : k == 1 ? x->a : x->b;
    if (k == 1 && x->type == FX_ROLL) return v < 0.33f ? "1/8" : v <= 0.66f ? "1/16" : "1/32";
    if (k == 1 && x->type == FX_ECHO) return v < 0.33f ? "1/16" : v < 0.66f ? "1/8" : "3/16";
    if (k == 1 && x->type == FX_FILTER) return v < 0.5f ? "LPF" : "HPF";
    if (k == 1 && x->type == FX_GATE) return TR[(int)(v * 4.99f)];
    num(pc(v), t);
    return t;
}
static void s_fx(void)                           /* the four slots, as their keys lie; below, the knobs */
{
    int32_t i;
    char t[12];
    cv_begin(240, 120, C_BLACK);
    for (i = 0; i < NSLOTS; i++) {
        volatile fx_t *x = &ctl.fx[i];
        int on = ctl.fx_on[i], mine = ui.page == PG_FXEDIT && ui.slot == i, w = eng_fx_where(x->type);
        uint16_t c = on ? FXRGB : C_LINE;
        box(COL(i) - 1, 3, COLW + 2, 44, mine ? C_WHITE : c);
        if (mine)
            box(COL(i) + 1, 5, COLW - 2, 40, on ? FXRGB : C_BLACK);
        centre(60 * i, 60, 11, &FONT_XS, FXN[x->type][0], on ? C_BLACK : C_WHITE);
        centre(60 * i, 60, 28, &FONT_XS, !w ? "-" : x->where == FX_ALL ? "ALL" : LNAME[x->where], on ? C_BLACK : !w ? C_GRAY : x->where == FX_ALL ? C_GRAY : LRGB(x->where));
        if (ui.page == PG_FX) {
            bar_h(COL(i) - 1, 52, COLW + 2, 6, (int32_t)((float)(COLW + 2) * x->amt + 0.5f), FXRGB);
            knob_text(i, fx_text(x, 0, t), FXN[x->type][1], 1);
        }
    }
    if (ui.page == PG_FXEDIT) {
        volatile fx_t *x = &ctl.fx[ui.slot];
        int w = eng_fx_where(x->type);
        num(x->type + 1, t);
        knob_text(0, t, "FX TYPE", 1);
        if (x->type == FX_NOISE)
            knob_text(1, fx_text(x, 0, t), FXN[FX_NOISE][1], 1);
        else
            knob_text(1, !w ? "-" : x->where == FX_ALL ? "ALL" : LNAME[x->where], "TRACK", w);
        for (i = 2; i < 4; i++)
            knob_text(i, FXN[x->type][i] ? fx_text(x, i - 1, t) : "-", FXN[x->type][i] ? FXN[x->type][i] : "", FXN[x->type][i] != 0);
    }
    centre(0, 240, 64, &FONT_XS, ui.page == PG_FX ? "BLACK KEYS 6-9: TAP OR HOLD" : "BLACK KEYS 6-9: SELECT SLOT", C_GRAY);
    cv_blit(0, 28);
}

static void s_sel(void)                          /* SEL held: the layers, over their keys */
{
    int32_t i;
    cv_begin(240, 120, C_BLACK);
    centre(0, 240, 2, &FONT_XS, "WHITE KEYS 1-4: SELECT TRACK", C_GRAY);
    centre(0, 240, 64, &FONT_XS, subs() ? "WHITE KEYS 5-8: MUTE, LAYER 2" : "WHITE KEYS 5-8: MUTE", C_GRAY);
    for (i = 0; i < NLAYERS; i++) {
        int off = four_mute(i), me = ui.layer == i;
        box(COL(i), 20, COLW, 34, me ? LRGB(i) : C_LINE);
        centre(60 * i, 60, 29, &FONT_B, LNAME[i], me ? C_BLACK : LRGB(i));
        box(COL(i), 82, COLW, 34, off ? C_LINE : four_rgb(i));
        centre(60 * i, 60, off ? 83 : 91, &FONT_B, four_name(i), off ? C_GRAY : C_BLACK);      /* lit, it sounds */
        if (off)
            centre(60 * i, 60, 101, &FONT_XS, off == four_out(i) ? "MUTE" : "AT DROP", C_HOT);
        else if (four_out(i))                    /* it waits for the drop */
            centre(60 * i, 60, 103, &FONT_XS, "AT DROP", C_BLACK);
    }
    cv_blit(0, 28);
}

static void s_reset(void)                        /* GLO held: what each key puts back */
{
    static const char *const PLAYS[NLAYERS] = {"PATTERN", "NOTES", "NOTES", "CHORDS"};
    int32_t i;
    cv_begin(240, 120, C_BLACK);
    centre(0, 240, 0, &FONT_XS, "WHITE KEYS 1-4: TRACK SOUND", C_GRAY);
    centre(0, 240, 41, &FONT_XS, "WHITE KEYS 5-8: TRACK NOTES", C_GRAY);
    for (i = 0; i < NLAYERS; i++) {
        box(COL(i), 17, COLW, 20, C_LINE);
        centre(60 * i, 60, 19, &FONT_B, LNAME[i], LRGB(i));
        box(COL(i), 58, COLW, 20, C_LINE);
        centre(60 * i, 60, 61, &FONT_XS, PLAYS[i], LRGB(i));
    }
    centre(0, 240, 84, &FONT_XS, "BLACK 1-5: SCENE   6-9: FX SLOT", C_GRAY);
    centre(0, 120, 101, &FONT_XS, "WHITE 16: ALL", C_HOT);
    centre(120, 120, 101, &FONT_XS, "OCT-: UNDO", eng_unreset_can() ? C_WHITE : C_DIM);
    cv_blit(0, 28);
}

static void s_ideas(void)                        /* SAVE or SEQ held: a style's eight, by their key and their time */
{
    const int own = ui.idea_b == eng.bank, save = save_held();
    int32_t i, x, y;
    char t[12], n[12];
    cv_begin(240, 120, C_BLACK);
    centre(0, 240, 0, &FONT_XS, !save ? "WHITE KEYS 1-8: PLAY" : own ? "WHITE KEYS 1-8: STORE" : "NOT THE STYLE THAT IS ON", C_GRAY);
    for (i = 0; i < NIDEAS; i++) {
        const idea_t *d = idea_at((int)(ui.idea_b * NIDEAS + i));
        x = COL(i & 3);
        y = i < 4 ? 17 : 61;
        box(x, y, COLW, 40, !d ? C_LINE : eng_idea_waiting() && ui.idea_n == ui.idea_b * NIDEAS + i ? C_WHITE : idea_rgb());
        num(i + 1, t);
        centre(x, COLW, y + 3, &FONT_B, t, d ? C_BLACK : C_GRAY);
        if (d) {
            t[0] = 0;
            cat(t, NOTE[(d->key + 33) % 12]);
            cat(t, "m ");
            num(d->bpm, n);
            cat(t, n);
        }
        centre(x, COLW, y + 19, &FONT_XS, d ? t : "EMPTY", d ? C_BLACK : C_DIM);
        if (own && ui.idea_k == i + 1)           /* held: how far it is from being another */
            cv_rect(x + 4, y + 35, clamp((int32_t)((plat_ms() - ui.idea_t) * 46u / IDEA_HOLD), 0, 46), 3, C_BLACK);
    }
    centre(0, 240, 104, &FONT_XS, !save ? "OCT-: UNDO   SELECT: STYLE" : own ? "HOLD: REPLACE   SELECT: STYLE" : "SELECT: STYLE", C_GRAY);
    cv_blit(0, 28);
}

static void s_break(void)                        /* the break: how long, its four knobs, who comes in with the drop, and what else */
{
    static const char *const BF[NBFX] = {"FILTER", "NOISE", "REVERB", "ECHO"};
    int32_t i, n = eng.brk >= 2 ? eng.build : BUILD_BARS(ctl.build), w = 236 / n, left = eng.to_drop, x, f;
    char t[40], b[8];
    cv_begin(240, 120, C_BLACK);
    centre(0, 240, 0, &FONT_L, eng.brk < 2 ? "BREAK" : count(t), eng.brk < 2 ? C_WHITE : C_HOT);
    for (i = 0; i < n; i++) {                    /* the climb, a box a bar */
        f = eng.brk < 2 ? 0 : (int32_t)fm_clampf((float)(16 * (n - i) - left) * (1.0f / 16.0f) * (float)(w - 2), 0.0f, (float)(w - 2));
        bar_h(3 + w * i, 36, w - 2, 7, f, C_HOT);
    }
    if (eng.brk < 2) {                           /* held: how far it has climbed */
        cv_rect(0, 36, 240, 7, C_BLACK);
        bar_h(3, 36, 234, 7, (int32_t)(eng.progress * 234.0f), C_HOT);
    }
    for (i = 0; i < NBFX; i++) {
        float v = ctl.bfx[i];
        x = 60 * i;
        centre(x, 60, 46, &FONT_XS, BF[i], C_GRAY);
        box(x + 5, 63, 50, 6, C_LINE);
        if (i == BF_FILTER) {
            f = (int32_t)((v - 0.5f) * 50.0f);
            cv_rect(x + 30 + (f < 0 ? f : 0), 63, f < 0 ? -f : f, 6, C_WHITE);
            cv_rect(x + 29, 61, 2, 10, C_GRAY);
        } else
            bar_h(x + 5, 63, 50, 6, (int32_t)(v * 50.0f), C_WHITE);
    }
    for (i = 0; i < NLAYERS; i++) {              /* lit: it will sound */
        box(COL(i), 77, COLW, 20, four_mute(i) ? C_LINE : four_rgb(i));
        centre(60 * i, 60, 79, &FONT_B, four_name(i), four_mute(i) ? C_GRAY : C_BLACK);
    }
    t[0] = 0;
    if (eng_scene_waiting() >= 0) {
        cat(t, "SCENE ");
        cat(t, SCNAME[eng_scene_waiting()]);
    }
    if (eng_new_waiting())
        cat(t, t[0] ? " + NEW PATTERN" : "NEW PATTERN");
    if (!t[0]) {
        if (drop_open())
            cat(t, "SELECT: ");
        cat(t, DROP[ctl.drop]);
        if (eng.brk < 2) {
            cat(t, "   OCT: ");
            num(n, b);
            cat(t, b);
            cat(t, n > 1 ? " BARS" : " BAR");
        }
    }
    centre(0, 240, 102, &FONT_XS, t, RGB(255, 184, 60));
    cv_blit(0, 28);
}

static void s_main(void)                         /* 28..147: the mix, a layer's knobs, global; or the break */
{
    int32_t i, x;
    char t[24];
    if (glo_held()) {
        s_reset();
        return;
    }
    if (ideas_held()) {
        s_ideas();
        return;
    }
    if (sel_held()) {
        s_sel();
        return;
    }
    if (counting()) {
        s_break();
        return;
    }
    if (ui.page >= PG_EDIT) {
        (drumming() ? s_drum : ui.page == PG_EDIT ? s_edit : ui.page == PG_ENV ? s_env : ui.page == PG_LFO ? s_lfo : s_fx)();
        return;
    }
    cv_begin(240, 120, C_BLACK);
    for (i = 0; i < 4; i++) {
        int layer = subs() ? SUB_OF(i) : ui.page == PG_MIX ? (int)i : ui.layer, own = subs() && ctl.smute[i];
        int off = ui.page != PG_GLOBAL && (ctl.mute[layer] || own);          /* (a part is silent with its track) */
        uint16_t c = ui.page == PG_GLOBAL ? C_WHITE : off ? C_DIM : subs() ? SRGB(i) : LRGB(layer);
        float v = 0.0f;
        x = 60 * i;
        if (ui.page == PG_GLOBAL) {
            static const char *const G[4] = {"KEY", "TEMPO", "SWING", "SCALE"};
            if (i == 0) chord_name(0, t); else if (i < 3) num(i == 1 ? ctl.bpm : ctl.swing, t);
            box(COL(i), 18, COLW, 44, C_LINE);
            if (i == 3)
                centre(x, 60, 33, &FONT_XS, SCALE[ctl.scale], C_WHITE);
            else
                centre(x, 60, 31, &FONT_B, t, C_WHITE);
            centre(x, 60, 72, &FONT_XS, i == 1 && eng_synced() ? "SYNC" : G[i], C_GRAY);
            continue;
        }
        v = subs() ? ctl.sub[i] : ui.page == PG_MIX ? ctl.p[i][P_VOL] : ctl.p[ui.layer][i];
        if (ui.page == PG_MIX) {                 /* the fader, and beside it the layer's level now */
            float m = fm_clampf((subs() ? eng.smeter[i] : eng.meter[i]) * 1.1f, 0.0f, 1.0f);
            int32_t k, lit = off ? 0 : (int32_t)(m * 19.0f + 0.5f);
            bar_v(x + 18, v, c, 6, 76);
            for (k = 0; k < 19; k++)
                cv_rect(x + 35, 79 - 4 * k, 6, 3, k >= lit ? C_LINE : k >= 17 ? C_WHITE : blend(c, C_WHITE, 9));
            cv_rect(x + 13, 6 + 19, 3, 1, C_GRAY);
        } else
            bar_v(x + 24, v, c, 6, 76);
        num(pc(v), t);
        centre(x, 60, 84, &FONT_B, (subs() ? own : off && ui.page == PG_MIX) ? "MUTE" : t, off ? C_DIM : C_WHITE);
        centre(x, 60, 102, &FONT_XS, ui.page == PG_MIX ? four_name(i) : PNAME[ui.layer][i], off ? C_DIM : C_GRAY);
    }
    if (ui.page == PG_GLOBAL) {                  /* the styles, SELECT's: the one sounding filled, the one to come outlined */
        for (i = 0; i < NBANKS; i++) {
            const int on = eng.bank == i, next = ctl.bank == i && !on;
            x = 1 + 60 * i;
            box(x, 94, 58, 24, on ? C_WHITE : next ? RGB(255, 184, 60) : C_LINE);
            if (next)
                box(x + 2, 96, 54, 20, C_BLACK);
            centre(x, 58, 99, &FONT_B, BANK[i], on ? C_BLACK : next ? RGB(255, 184, 60) : C_GRAY);
        }
    }
    cv_blit(0, 28);
}

static void macro(int32_t x, const char *n, float v, uint16_t c)       /* from the middle out */
{
    int32_t p = (int32_t)(v * 114.0f + 0.5f), a = p < 57 ? p : 57, b = p < 57 ? 57 : p;
    char t[8];
    cv_text(x, 2, &FONT_XS, n, C_GRAY);
    num(pc(v), t);
    cv_text(x + 114 - text_w(&FONT_XS, t), 2, &FONT_XS, t, C_WHITE);
    box(x, 20, 114, 12, C_LINE);
    cv_rect(x + a, 20, b - a, 12, c);
    cv_rect(x + 57, 20, 1, 12, C_GRAY);
    cv_rect(x + clamp(p - 1, 0, 111), 17, 3, 18, C_WHITE);
}
static void s_macro(void)                        /* 150..189 */
{
    cv_begin(240, 40, C_BLACK);
    macro(3, "TENSION", ctl.tension, C_HOT);
    macro(123, "SPACE", ctl.space, RGB(90, 200, 255));
    cv_blit(0, 150);
}

static void s_chord(void)                        /* 192..213: the seven chords, the one sounding lit */
{
    int32_t i;
    char t[8];
    cv_begin(240, 22, C_BLACK);
    for (i = 0; i < 7; i++) {
        int on = (ctl.play || ctl.chord >= 0) && eng.chord == i, held = ctl.chord == i;
        int32_t x = 3 + 236 * i / 7, w = 3 + 236 * (i + 1) / 7 - 2 - x;
        box(x, 0, w, 20, on ? LRGB(3) : held ? C_DIM : C_LINE);
        chord_name((int)i, t);
        centre(x, w, 3, &FONT_XS, t, on ? C_BLACK : C_GRAY);
    }
    cv_blit(0, 192);
}

static void s_time(void)                         /* 216..239: where we are: the sixteen steps, the bar of eight */
{
    int32_t i;
    char t[8];
    cv_begin(240, 24, C_BLACK);
    if (!ctl.play) {
        centre(0, 240, 3, &FONT_B, drumming() ? "BLACK = DRUM, WHITE = STEP" : ui.page == PG_EDIT && ui.part != PT_PROG ? "KEYS = STEPS, KNOB 1 = NOTE" : "PRESS PLAY", (plat_ms() / 500u) & 1u ? C_GRAY : C_WHITE);
        cv_blit(0, 216);
        return;
    }
    for (i = 0; i < 8 && ui.rec; i++) {          /* recording: the tune's eight bars, the player's in the lead's colour; and where it is */
        const int me = (eng.bar & 7u) == (uint32_t)i;
        box(3 + 25 * i, 4, 22, 10, eng_hand(i) ? SRGB(3) : me ? C_DIM : C_LINE);
        if (me)
            cv_rect(3 + 25 * i + (eng.step * 20) / 16, 2, 3, 14, C_WHITE);
    }
    for (i = 0; i < 16 && !ui.rec; i++)
        box(3 + 12 * i + 4 * (i / 4), 4, 10, 10, ctl.play && eng.step == i ? C_WHITE : i % 4 ? C_LINE : C_DIM);
    num(ctl.play ? (int32_t)eng.bar + 1 : 0, t);
    cv_text(237 - text_w(&FONT_B, t), 1, &FONT_B, t, C_WHITE);
    cv_blit(0, 216);
}

static uint32_t sig(int s)
{
    uint32_t h = 2166136261u, i, k;
    if (s == 0) {
        h = mix(mix(mix(h, ui.page | (uint32_t)ui.part << 4), ui.layer), ctl.sound[ui.layer]);
        h = mix(h, ui.inst | (uint32_t)(glo_held() || ideas_held()) << 8 | (uint32_t)ui.idea_b << 12 | (uint32_t)ui.sub << 9 | (uint32_t)hidden_mute(0) << 10 | (uint32_t)hidden_mute(1) << 11 | (uint32_t)(ctl.scene + 1) << 16 | (uint32_t)(eng_scene_waiting() + 1) << 24);
        h = mix(h, eng.bank | (uint32_t)ui.bar << 4 | (uint32_t)plat_battery() << 8);
        if (ui.rec) {
            h = mix(h, ui.rec | (uint32_t)ui.rec_n << 2 | (uint32_t)eng.prog_at << 8 | (uint32_t)eng_new_waiting() << 16);
            for (i = 0; i < 4u; i++)
                h = mix(h, song.prog[i] | (uint32_t)ui.rec_ch[i] << 8);
        }
        h = mix(h, eng.brk < 2 ? 0u : eng.to_drop > 16u ? 100u + (eng.to_drop + 15u) / 16u : (eng.to_drop + 3u) / 4u);
        h = mix(mix(mix(h, ((uint32_t)ctl.key & 255u) | (uint32_t)ctl.scale << 8), ctl.bpm | (uint32_t)eng_synced() << 8), ui.msg_until != 0u);
        if (ui.page == PG_GLOBAL)
            h = mix(h, plat_cpu_pct());
        for (i = 0; i < 20u && ui.msg_until; i++)
            h = mix(h, (uint32_t)(uint8_t)ui.msg[0][i] << 8 | (uint8_t)ui.msg[1][i]);
    } else if (s == 1) {
        if (glo_held())
            return mix(mix(h, 778u), (uint32_t)eng_unreset_can());
        if (ideas_held()) {
            h = mix(h, 776u + ui.idea_b + ((uint32_t)save_held() << 11) + ((uint32_t)eng.bank << 12) + ((uint32_t)(eng_idea_waiting() ? ui.idea_n + 1 : 0) << 16));
            for (i = 0; i < NIDEAS; i++) {
                const idea_t *d = idea_at((int)(ui.idea_b * NIDEAS + i));
                h = mix(h, d ? 1u | (uint32_t)d->bpm << 8 | ((uint32_t)d->key & 255u) << 16 : 0u);
            }
            return mix(h, ui.idea_k ? 1u + (plat_ms() - ui.idea_t) / 40u : 0u);
        }
        if (sel_held())
            return mix(mix(mix(h, 777u), ui.layer), four_mutes());
        if (counting()) {
            h = mix(mix(h, 779u + eng.brk + ((uint32_t)(eng.progress * 224.0f) << 12)), eng.to_drop | (uint32_t)ctl.drop << 8 | (uint32_t)ctl.build << 16);
            for (i = 0; i < NLAYERS; i++)
                h = mix(mix(h, four_mutes()), (uint32_t)pc(ctl.bfx[i]));
            return mix(h, (uint32_t)(eng_scene_waiting() + 1) << 1 | (uint32_t)eng_new_waiting());
        }
        h = mix(mix(mix(h, ui.page), ui.layer), (uint32_t)(ctl.key & 255) << 16 | (uint32_t)ctl.bpm << 8 | ctl.swing | (uint32_t)ctl.scale << 24);
        h = mix(h, eng.bank | (uint32_t)ctl.bank << 4 | (uint32_t)eng_synced() << 7 | (uint32_t)ui.bar << 8);
        if (ui.page == PG_EDIT) {
            const uint8_t *b = (const uint8_t *)&song;
            for (i = 0; i < sizeof song; i++)
                h = mix(h, b[i]);
            h = mix(mix(h, ui.sel), ui.part | (uint32_t)eng.chord << 8);
            h = mix(h, ctl.play ? ui.part == PT_BASS || ui.part == PT_DRUM ? eng.step : ui.part == PT_SEQ ? eng.seq_at : ui.part == PT_LEAD ? eng.lead_at | (uint32_t)eng.lead_bar << 4 : eng.prog_at : 99u);
        }
        if (drumming()) {
            h = mix(mix(h, ui.inst), eng.bar & 1u);        /* (the toms have two bars) */
            for (i = 0; i < NENV; i++)
                h = mix(h, (uint32_t)pc(ctl.env[L_DRUMS][i]));
            h = mix(h, ctl.verb[VERB_OF(ui.inst)]);
        }
        if (ui.page == PG_ENV || ui.page == PG_LFO) {
            volatile lfo_t *f = &ctl.lfo[ui.layer];
            for (i = 0; i < NENV; i++)
                h = mix(h, (uint32_t)pc(ctl.env[ui.layer][i]));
            h = mix(mix(h, (uint32_t)pc(f->depth)), f->rate | (uint32_t)f->shape << 8 | (uint32_t)f->dest << 16);
            if (ui.page == PG_LFO && f->depth > 0.0f)
                h = mix(h, (uint32_t)(eng.lfo_ph[ui.layer] * 57.0f));
            return h;
        }
        if (ui.page == PG_FX || ui.page == PG_FXEDIT) {
            for (i = 0; i < NSLOTS; i++) {
                volatile fx_t *x = &ctl.fx[i];
                h = mix(mix(h, x->type | (uint32_t)x->where << 8 | (uint32_t)ctl.fx_on[i] << 16), (uint32_t)pc(x->amt));
                h = mix(mix(h, (uint32_t)pc(x->a)), (uint32_t)pc(x->b));
            }
            return mix(h, ui.slot);
        }
        for (i = 0; i < NLAYERS; i++) {
            h = mix(mix(h, four_mutes()), (uint32_t)pc(ctl.sub[i]));
            for (k = 0; k < NPARAMS; k++)
                h = mix(h, (uint32_t)pc(ctl.p[i][k]));
            if (ui.page == PG_MIX)
                h = mix(h, (uint32_t)((subs() ? eng.smeter[i] : eng.meter[i]) * 24.0f));
        }
    } else if (s == 2)
        h = mix(mix(h, (uint32_t)pc(ctl.tension)), (uint32_t)pc(ctl.space));
    else if (s == 3)
        h = mix(mix(mix(mix(h, eng.chord), (uint32_t)ctl.chord & 255u), ctl.play), ((uint32_t)ctl.key & 255u) | (uint32_t)ctl.scale << 8);
    else if (ui.rec && ctl.play) {
        for (h = mix(h, eng.step | (uint32_t)eng.bar << 8), i = 0; i < 8u; i++)
            h = mix(h, (uint32_t)eng_hand((int)i));
    } else
        h = ctl.play ? mix(mix(h, eng.step), eng.bar) : mix(mix(h, 99u + ((plat_ms() / 500u) & 1u)), ui.page == PG_EDIT ? ui.part : 0u);
    return h;
}

#include "splash.h"

void app_ui_init(void)
{
    touch_on(1);                                 /* (the screen is the splash's still: app_frame) */
    ui.all = 31u;
}

void app_frame(void)
{
    static void (*const DRAW[5])(void) = {s_head, s_main, s_macro, s_chord, s_time};
    static uint32_t at, main_t;
    static uint8_t splash_up = 1;
    uint32_t i, now = plat_ms();
    input();
    if (ann_on() && ann_where()) {
#if UMBRAL_TIMES
        static int asked;
        if (++asked == 6) {                      /* everything at once, in RAM only (this build saves nothing) */
            static const uint8_t T[NSLOTS] = {FX_PHASER, FX_FILTER, FX_CRUSH, FX_NOISE};
            for (i = 0; i < NSLOTS; i++) {
                fx_t x;
                eng_fx_init(&x, T[i]);
                x.where = FX_ALL;
                x.amt = 0.7f;
                ctl.fx[i] = x;
                ctl.fx_on[i] = 1;
            }
            ctl.sound[L_PADS] = 1;
            ctl.p[L_PADS][2] = 1.0f;
            for (i = 0; i < NLAYERS; i++)
                ctl.lfo[i].depth = 0.5f;
        }
        static const char *const N[NTM] = {"head ", " drums ", " lead ", " pads ", " wait ", " desk ", " space ", " out ", " c1 ", " all "};
        char t[230], n[12];
        t[0] = 0;
        for (i = 0; i < NTM; i++) {              /* microseconds a block (5805 is all there is) */
            cat(t, N[i]);
            num((int32_t)(eng_tm[i] / (64u * PLAT_TICKS_PER_US)), n);
            cat(t, n);
        }
        cat(t, " max "); num((int32_t)(eng_tm_max / PLAT_TICKS_PER_US), n); cat(t, n);
        cat(t, " cpu "); num((int32_t)plat_cpu_pct(), n); cat(t, n);
        cat(t, " late "); num((int32_t)plat_xruns(), n); cat(t, n);
        cat(t, " stack "); num((int32_t)plat_cpu2_stack(), n); cat(t, n);
        cat(t, " bar "); num((int32_t)eng.bar, n); cat(t, n);
        eng_tm_max = 0;
        ann_say(t, 0, ANN_NOW);
#else
        app_say(title(), ctl.play ? "PLAYING" : "STOPPED");
#endif
    }
    ann_tick(now);
    if (ui.msg_until && now >= ui.msg_until)
        ui.msg_until = 0;
    if (splash_up) {                             /* the first screen stays 2.2 s, or until a hand changes anything; all plays under it */
        static uint32_t was;
        uint32_t h = 0;
        for (i = 0; i < 4u; i++)                 /* (not the last strip: its PRESS PLAY blinks) */
            h = mix(h, sig((int)i));
        if (splash_up == 1) {
            splash_up = 2;
            was = h;
        }
        if (h == was && !ui.keys && !ui.btn && now < 2200u)
            return;
        splash_up = 0;
        ui.all = 31u;
        lcd_fill(0, 0, 240, 240, C_BLACK);
    }
    for (i = 0; i < 5u; i++) {                   /* the next strip that has changed, in turn */
        uint32_t s = (at + i) % 5u, h;
        if (s == 1u && now - main_t < 60u && !(ui.all & 2u))      /* the big one: 16 times a second at most */
            continue;
        h = sig((int)s);
        if (h == ui.sig[s] && !(ui.all >> s & 1u))
            continue;
        ui.sig[s] = h;
        ui.all &= (uint8_t)~(1u << s);
        if (s == 1u)
            main_t = now;
        DRAW[s]();
        at = s + 1u;
        break;
    }
}

#ifdef PLAT_HOST
int app_expect(const char *w, int *got)
{
    if (!strcmp(w, "play")) *got = ctl.play;
    else if (!strcmp(w, "page")) *got = ui.page;
    else if (!strcmp(w, "layer")) *got = ui.layer;
    else if (!strncmp(w, "mute", 4)) *got = ctl.mute[atoi(w + 4) % NLAYERS];
    else if (!strncmp(w, "sound", 5)) *got = ctl.sound[atoi(w + 5) % NLAYERS];
    else if (!strncmp(w, "vol", 3)) *got = pc(ctl.p[atoi(w + 3) % NLAYERS][P_VOL]);
    else if (!strncmp(w, "knob", 4)) *got = pc(ctl.p[ui.layer][atoi(w + 4) % NPARAMS]);
    else if (!strcmp(w, "tension")) *got = pc(ctl.tension);
    else if (!strcmp(w, "space")) *got = pc(ctl.space);
    else if (!strcmp(w, "chord")) *got = eng.chord;
    else if (!strcmp(w, "held_chord")) *got = ctl.chord;
    else if (!strcmp(w, "brk")) *got = eng.brk;
    else if (!strcmp(w, "drops")) *got = eng.drops;
    else if (!strcmp(w, "to_drop")) *got = eng.to_drop;
    else if (!strcmp(w, "drop_type")) *got = ctl.drop;
    else if (!strcmp(w, "drop_kind")) *got = eng_drop_kind();          /* the one coming, or that came */
    else if (!strncmp(w, "fxa", 3) && w[3] >= '0' && w[3] <= '3') *got = pc(ctl.fx[w[3] - '0'].a);
    else if (!strcmp(w, "scene")) *got = ctl.scene;
    else if (!strcmp(w, "mixlayer")) *got = subs() + 1;
    else if (!strncmp(w, "pvol", 4)) *got = pc(ctl.sub[atoi(w + 4) % NSUBS]);
    else if (!strncmp(w, "pmute", 5)) *got = ctl.smute[atoi(w + 5) % NSUBS];
    else if (!strncmp(w, "pheard", 6)) *got = !eng.smute[atoi(w + 6) % NSUBS];
    else if (!strcmp(w, "build")) *got = BUILD_BARS(ctl.build);
    else if (!strncmp(w, "bfx", 3)) *got = pc(ctl.bfx[atoi(w + 3) % NBFX]);
    else if (!strncmp(w, "heard", 5)) *got = !eng.mute[atoi(w + 5) % NLAYERS];
    else if (!strcmp(w, "counting")) *got = counting();
    else if (!strcmp(w, "progress")) *got = pc(eng.progress);
    else if (!strcmp(w, "drop_on_bar")) *got = eng.brk >= 2 && (eng.to_drop + eng.step) % 16 == 0;
    else if (!strcmp(w, "bar")) *got = (int)eng.bar;
    else if (!strcmp(w, "lead")) *got = (int)eng.lead_note;
    else if (!strcmp(w, "seq_len")) *got = eng.seq_len;
    else if (!strcmp(w, "autolead")) *got = ctl.autolead;
    else if (!strcmp(w, "bpm")) *got = ctl.bpm;
    else if (!strcmp(w, "key")) *got = ctl.key;
    else if (!strcmp(w, "scale")) *got = ctl.scale;
    else if (!strncmp(w, "leadkey", 7)) *got = lead_note(atoi(w + 7)) + ctl.key;
    else if (!strncmp(w, "env", 3)) *got = pc(ctl.env[ui.layer][atoi(w + 3) % NENV]);
    else if (!strcmp(w, "lfo_rate")) *got = ctl.lfo[ui.layer].rate;
    else if (!strcmp(w, "lfo_depth")) *got = pc(ctl.lfo[ui.layer].depth);
    else if (!strcmp(w, "lfo_dest")) *got = ctl.lfo[ui.layer].dest;
    else if (!strncmp(w, "fxon", 4)) *got = ctl.fx_on[atoi(w + 4) % NSLOTS];
    else if (!strncmp(w, "fxwhere", 7)) *got = ctl.fx[atoi(w + 7) % NSLOTS].where;
    else if (!strncmp(w, "fxamt", 5)) *got = pc(ctl.fx[atoi(w + 5) % NSLOTS].amt);
    else if (!strncmp(w, "fxtype", 6)) *got = ctl.fx[atoi(w + 6) % NSLOTS].type;
    else if (!strcmp(w, "slot")) *got = ui.slot;
    else if (!strcmp(w, "part")) *got = ui.part;
    else if (!strcmp(w, "sel")) *got = ui.sel;
    else if (!strcmp(w, "inst")) *got = ui.inst;
    else if (!strcmp(w, "dmine")) *got = song.dr.mine;
    else if (!strcmp(w, "verb")) *got = ctl.verb[VERB_OF(ui.inst)];
    else if (!strcmp(w, "dlv")) *got = song.dr.lv[ui.inst];
    else if (!strcmp(w, "density")) *got = pc(ctl.p[L_DRUMS][P_VAR]);
    else if (!strncmp(w, "dv", 2)) *got = eng_drum_vel(ui.inst, atoi(w + 2) & 15);
    else if (!strcmp(w, "dbits")) { int i; for (*got = i = 0; i < 16; i++) *got |= (eng_drum_vel(ui.inst, i) != 0) << i; }
    else if (!strcmp(w, "on")) *got = (cells()[ui.sel].f & CF_ON) != 0;
    else if (!strcmp(w, "deg")) *got = cells()[ui.sel].deg;
    else if (!strcmp(w, "len")) *got = cells()[ui.sel].len;
    else if (!strncmp(w, "prog", 4)) *got = song.prog[atoi(w + 4) & 3];
    else if (!strcmp(w, "swing")) *got = ctl.swing;
    else if (!strcmp(w, "bank")) *got = eng.bank;
    else if (!strcmp(w, "bank_next")) *got = ctl.bank;
    else if (!strcmp(w, "tune_bar")) *got = ui.bar;
    else if (!strcmp(w, "ped")) *got = song.ped;
    else if (!strcmp(w, "rec")) *got = ui.rec;
    else if (!strcmp(w, "rec_n")) *got = ui.rec_n;
    else if (w[0] == 'h' && w[1] == '_') {       /* what is recorded: h_bars, h_n; the k-th's step, degree, length, velocity: h_s0.. h_d0.. */
        int i, n = 0, k = w[2] ? w[3] - '0' : 0;
        *got = -1;
        if (!strcmp(w, "h_bars"))
            for (*got = 0, i = 0; i < 8; i++) *got |= eng_hand(i) << i;
        else for (i = 0; i < 128; i++) {
            const cell_t *c = &song.tune[i / 16][i % 16];
            if (c->f & CF_HAND && eng_hand(i / 16) && n++ == k)
                *got = w[2] == 's' ? i : w[2] == 'd' ? c->deg : w[2] == 'l' ? c->len : c->vel;
        }
        if (!strcmp(w, "h_n")) *got = n;
    }
    else if (!strcmp(w, "cells")) { int i; for (*got = i = 0; i < 128; i++) *got += (song.tune[i / 16][i % 16].f & CF_ON) != 0; }
    else if (!strcmp(w, "rec_at")) *got = eng.prog_at;
    else if (!strcmp(w, "ideas_new")) *got = ideas_waiting();
    else if (!strcmp(w, "ideas_shown")) *got = ideas_held();
    else if (!strcmp(w, "button_held")) *got = glo_held() || sel_held() || save_held();
    else if (!strcmp(w, "ideas_of")) *got = ui.idea_b;
    else if (!strncmp(w, "ideas", 5)) { int i; for (*got = i = 0; i < NIDEAS; i++) *got |= (idea_at(atoi(w + 5) % NBANKS * NIDEAS + i) != 0) << i; }
    else if (!strcmp(w, "idea_in")) *got = eng_idea_waiting() != 0;
    else if (!strcmp(w, "waiting")) *got = eng_new_waiting();
    else if (!strcmp(w, "songsum")) { uint32_t h = 1, i; for (i = 0; i < sizeof song; i++) h = mix(h, ((const uint8_t *)&song)[i]); *got = (int)(h & 0xFFFFu); }
    else if (!strcmp(w, "cuts")) *got = (int)cv_cuts;
    else return 0;
    return 1;
}
#endif
