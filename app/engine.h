/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL: the instrument's engine. Four layers that play themselves, in key and in time; the player steers.
 * The UI writes ctl (plain values, one writer) and posts notes; the render reads them once a block. */
#pragma once
#include <stdint.h>

enum { L_DRUMS, L_BASS, L_MELODY, L_PADS, NLAYERS };
enum { P_CHAR, P_CUT, P_VAR, P_VOL, NPARAMS };
/* the mix has a second layer: what the drums and the synth are made of, each with a level and a mute of its own, under its track's */
enum { SB_KICK, SB_TOPS, SB_SEQ, SB_LEAD, NSUBS };
#define SUB_OF(i) ((i) < SB_SEQ ? L_DRUMS : L_MELODY)
enum { SC_INTRO, SC_GROOVE, SC_MELODY, SC_FULL, SC_VOID, NSCENES };

/* the envelopes: 0..1, 0.5 the sound as it was made. The drums' four are lengths: kick, clap, hats, toms */
enum { EN_A, EN_D, EN_S, EN_R, NENV };
/* a slow (or not) movement of each layer, on the song's time */
enum { LF_RATE, LF_DEPTH, LF_SHAPE, LF_DEST, NLF };
enum { LS_SINE, LS_TRI, LS_DOWN, LS_UP, LS_SQUARE, LS_RANDOM, NLS };
enum { LD_CUT, LD_VOL, LD_PITCH, LD_PAN, NLD };          /* the drums: the hats' length, all but the kick, the clap's and the toms' pitch, all but the kick */
#define NLRATE 8
typedef struct { float depth; uint8_t rate, shape, dest; } lfo_t;
extern const uint8_t LFO_STEPS[NLRATE];  /* sixteenths a turn */
float eng_lfo_wave(int shape, float ph, uint32_t turn);  /* -1..1 */

/* four effect slots, each an effect, where it acts and three controls */
enum { FX_KICK, FX_ROLL, FX_ECHO, FX_VERB, FX_FREEZE, FX_FILTER, FX_GATE, FX_PHASER, FX_CRUSH, FX_TAPE, FX_NOISE, NFX };
#define NSLOTS 4
enum { BF_FILTER, BF_NOISE, BF_VERB, BF_ECHO, NBFX };           /* (the filter rests at 0.5: down it closes, up it thins) */
/* the sounds each track has (SELECT): the first ones as they always were */
enum { NS_DRUMS = 7, NS_BASS = 7, NS_SYNTH = 9, NS_PADS = 7 };
#define NBUILD 8                         /* climbs of one bar to eight */
#define BUILD_BARS(b) ((b) % NBUILD + 1)
#define FX_ALL NLAYERS                   /* where: a layer, or everything */
typedef struct { uint8_t type, where; float amt, a, b; } fx_t;

/* the score: sixteen cells for the bass (a bar), for the sequence (its first n go round) and for the lead (four bars,
 * a cell a beat), and four chords of two bars */
enum { CF_A = 1, CF_B = 2, CF_ON = 3, CF_SLIDE = 4, CF_MINE = 8, CF_STAB = 16, CF_CHOP = 32, CF_HAND = 64 };   /* sounds the first times / the last; glides; the player's own: never bent to the chord. The tune's: an answer, a stab; cut in
                                          * sixteenths (off 1: thirty-seconds). Played by hand as it was recorded, over the chord in off: over
                                          * another one it bends as the rest do */
typedef struct {
    uint8_t f, len, vel, off;            /* len in eighths of a sixteenth; off: sixteenths after the beat (the lead's) */
    int8_t deg, alt;                     /* steps of the scale: the note, and the one the variation plays */
} cell_t;
/* the drums: what is made for them, by density, until the player writes one: then it plays what is written, whatever the
 * density (but under 20 %, where only the kick and the open hat are left) */
enum { DR_KICK, DR_SNARE, DR_CLAP, DR_CH, DR_OH, DR_TOM, DR_RIDE, DR_CRASH, NDRUMS };
typedef struct { uint8_t v[NDRUMS][16], lv[NDRUMS], mine; } drums_t;      /* velocities, 0 none; levels, 100 as made; a bit each */
/* (up to dr as it was always saved; after it, NOVA's: a tune of eight bars, sixteen steps each, in place of the lead's cells; the bass
 * stays on the home note under the drop's chords) */
typedef struct { cell_t bass[16], seq[16], lead[16]; uint8_t prog[4], n, tom; drums_t dr; cell_t tune[8][16]; uint8_t ped; } song_t;      /* (ped: bit 0, that; bit 1, UMBRAL's lead is a tune too, since one was recorded) */
extern song_t song;                      /* the one playing: the editor writes in it */
enum { PT_BASS = 1, PT_SEQ = 2, PT_LEAD = 4, PT_PROG = 8, PT_TOM = 16, PT_DRUM = 32 };     /* PT_DRUM | which << 8: one drum */

/* the drops: the climb and a beat of silence; a snare roll that doubles; no silence, straight in; the whole mix stopped as
 * a tape is; the reverb alone over the last beat; and one that lands without its kick, which comes a bar later */
enum { DT_CLASSIC, DT_ROLL, DT_STRAIGHT, DT_TAPE, DT_WASH, DT_LATE, NDROPS };
#define DROP_SET 4u                      /* steps before it, when its kind is settled */
enum { SC_MINOR, SC_DORIAN, SC_PHRYGIAN, SC_HARMONIC, NSCALES };
/* the banks: whole styles. Each has its own sounds (every track's first preset), its own way of writing, its mix; and remembers its own
 * song and how its tracks are set. The levels, the mutes, the scene and the effects are the player's and stay */
enum { BK_UMBRAL, BK_NOVA, BK_BERLIN, BK_DUSK, NBANKS };
typedef struct { float p[NLAYERS][P_VOL], env[NLAYERS][NENV]; lfo_t lfo[NLAYERS]; uint8_t sound[NLAYERS]; } tones_t;
typedef struct {
    float p[NLAYERS][NPARAMS];           /* 0..1; Cutoff and Volume rest at 0.5 and 0.75 */
    uint8_t mute[NLAYERS];
    uint8_t sound[NLAYERS];
    float tension, space;                /* 0..1, 0.5 at rest */
    uint8_t play;
    uint8_t autolead;                    /* the lead's motif plays by itself */
    uint8_t brk, brk_hit;                /* held: the break; it went down (the engine clears it: a tap is never missed) */
    float env[NLAYERS][NENV];
    lfo_t lfo[NLAYERS];
    fx_t fx[NSLOTS];
    uint8_t fx_on[NSLOTS];
    int8_t chord;                        /* 0..6 a held degree, -1 the progression */
    int8_t key;                          /* semitones from A: -2 = G */
    uint8_t scale;                       /* SC_: what the seven steps are */
    float bfx[NBFX];                     /* BF_: the break's own effects, by hand over what it does by itself; the drop clears them */
    uint8_t build;                       /* the climb once it is let go: BUILD_BARS */
    uint8_t drop;                        /* DT_: how the bar before a drop goes, and how it lands */
    uint8_t bpm;
    uint8_t swing;                       /* %, of a 16th */
    int8_t scene;                        /* the last one that came in, or -1: none yet */
    float sub[NSUBS];                    /* 0..1, 0.75 at rest */
    uint8_t smute[NSUBS];
    uint8_t bank;                        /* BK_: the one asked for; it comes in at the next bar, or with the drop */
    uint8_t verb[NDRUMS];                /* how much of each drum goes to the reverb: 0 dry, VERB_MADE as it was made, 100 drowned (the kick
                                          * comes with none). The hats and the ride are one, DR_CH's, as their length is */
} eng_ctl_t;
#define VERB_MADE 50
#define VERB_OF(d) ((d) == DR_OH || (d) == DR_RIDE ? DR_CH : (d))
extern volatile eng_ctl_t ctl;

typedef struct {                         /* what the engine is doing, for the screen */
    uint32_t bar;                        /* bars since the start or the last drop */
    uint8_t step;                        /* 0..15 */
    uint8_t chord;                       /* the degree sounding */
    uint8_t brk;                         /* 0 no, 1 held, 2 let go: the drop is coming, 3 the silence */
    uint8_t to_drop;                     /* steps left to it (2, 3) */
    uint8_t build;                       /* and how many bars its climb has */
    uint8_t mute[NLAYERS];               /* as they sound: while the drop is coming, ctl's wait for it */
    uint8_t drops;                       /* how many so far */
    float progress;                      /* the break's, 0..1 */
    float meter[NLAYERS], smeter[NSUBS];
    uint8_t smute[NSUBS];                /* as mute, above */
    float lead_note;
    uint8_t seq_len;
    uint8_t seq_at, lead_at, prog_at;    /* the cell sounding, of each */
    float lfo_ph[NLAYERS];               /* where each turn is, 0..1 */
    uint8_t bank;                        /* the one sounding */
    uint8_t lead_bar;                    /* all but UMBRAL: the tune's bar, 0..7 (lead_at: its step) */
} eng_state_t;
extern volatile eng_state_t eng;
int eng_lead_of(int d);                  /* the lead's note, d steps of the scale up from its root, over the chord sounding (key apart) */
/* a chord by its step, for its name: semitones from A of what names it and of its bass; 0 major, 1 minor, 2 diminished */
int eng_chord_of(int ch, int *root, int *low);

/* where the render's time goes, in ticks of plat_ticks24, for a measuring build (UMBRAL_TIMES 1): told over USB when the
 * reader asks where it is (tools/fm1_remote.py screen) */
#ifndef UMBRAL_TIMES
#define UMBRAL_TIMES 0
#endif
#if UMBRAL_TIMES
enum { TM_HEAD, TM_DRUMS, TM_LEAD, TM_PADS, TM_WAIT, TM_DESK, TM_SPACE, TM_OUT, TM_C1, TM_ALL, NTM };
extern volatile uint32_t eng_tm[NTM], eng_tm_max;       /* sums over 64 blocks; the longest block since it was last read */
#endif

void eng_init(void);
void eng_defaults(void);                 /* ctl at rest */
void eng_render(int32_t *lr, uint32_t n, float gain);    /* n = 256; gain full scale */
void eng_silence(void);
void eng_midi_in(uint32_t pkt);           /* a USB-MIDI packet: the clock, Start, Stop (the render's) */
int eng_synced(void);                    /* a computer's clock sets the tempo now */
void eng_note(int note, int vel);        /* the player's lead: vel 0 lets the note go (main loop) */
void eng_new(int parts);                 /* other ones, in key, for PT_* (main loop); they come in at the next bar */
int eng_back(void);                      /* the ones before; 0: there are none */
void eng_keep(void);                     /* remember how it is now, before editing */
void eng_rec(int on);                    /* the lead's notes are written in the tune as they are played: a bar's first one clears it */
int eng_hand(int bar);                   /* that bar of the tune has some */
void eng_prog(const uint8_t *p);         /* these four chords, from the next bar on, that is the first again (main loop) */
int eng_new_waiting(void);
void eng_preview(int part, int deg);     /* stopped: hear a step's note */
int eng_note_of(int part, int deg);      /* its MIDI note now, key and chord counted */
int eng_drum_vel(int d, int st);         /* what a drum has on a step: 0 nothing, .. 127 */
int eng_drum_usual(int d, int st);       /* how hard that step usually is */
void eng_verb_get(int b, uint8_t *v), eng_verb_put(int b, const uint8_t *v);      /* a bank's drums' reverb, NDRUMS of them */
int eng_drum_on(int d);                  /* 0: the density keeps it out */
int eng_drum_needs(int d);                       /* the density it comes in at, % */
void eng_drum_set(int d, int st, int v); /* the player's: from here on the drum plays what is written */
void eng_song_fix(song_t *s);            /* a saved one, every value within its limits */
void eng_bank_get(int b, song_t *s, tones_t *p);         /* a bank's song and settings, sounding or not (main loop) */
void eng_bank_put(int b, const song_t *s, const tones_t *p);     /* and back, stopped; either may be 0 */
#ifdef PLAT_HOST
int eng_drop_kind(void);
#endif
void eng_bank_now(int b);                /* stopped: this one, at once */
/* an idea: a style with all that its tracks play and how they sound, its key and its time. Not the levels, the mutes or the effects */
typedef struct { song_t song; tones_t tones; uint8_t verb[NDRUMS], bank, bpm, swing, scale; int8_t key; } idea_t;
int eng_idea_get(idea_t *d, int b);      /* the one sounding, if it is of bank b: 1 (main loop) */
void eng_idea(const idea_t *d);          /* this one, from the next bar or with the drop; stopped, at once. It is read when it comes in: it stays as it is until then. 0: none */
const idea_t *eng_idea_waiting(void);
void eng_scene(int s);                   /* at the next bar */
int eng_scene_waiting(void);             /* the scene to come, or -1 */
/* back to how it came (main loop); every one can be taken back, the last one. | which << 8: the track, the scene, the slot */
enum { RS_SOUND = 1, RS_NOTES, RS_SCENE, RS_FX, RS_ALL };     /* a track's knobs, envelope and movement; what it plays; a scene with
                                          * every track's sound (at the next bar); an effect slot; everything */
void eng_reset(int what);
int eng_unreset(void);                   /* 0: nothing to take back */
int eng_unreset_can(void);
void eng_fx_init(fx_t *x, int type);     /* an effect as it comes */
int eng_fx_where(int type);              /* 1: it can act on one layer */
int eng_fx_free(int slot, int type);     /* 1: this slot may have it (there is one echo, one tape..) */
void eng_fx_new(void);                   /* another four */
void eng_fx_back(void);                  /* and the ones before */
