/* SPDX-License-Identifier: MPL-2.0 */
/* UMBRAL sounds: the presets, as data. A bass sound is two patches the Character knob travels between. */
#pragma once
#include "mt_synth.h"
#include "mt_drums.h"

/* The written note is the main saw (A2 = 110 Hz) and the triangle an octave down is the bottom (55 Hz): an octave
 * lower the sub is under 40 Hz, where it only eats headroom, and the saw and its fifth are a chord in the mud.
 * Short filter envelopes: every note has a front. */
static const mt_bass_sound_t MT_BASS_MOOG = {
    .name = "MOOG",
    .lo = {   /* round: two saws in unison, direct */
        .saw1 = 0.6f, .saw2 = 0.35f, .sub = 0.6f, .noise = 0.004f, .detune_cents = 5.0f, .sub_tri = 1,
        .cutoff_hz = 180.0f, .res = 0.35f, .drive = 1.2f, .keytrack = 0.6f, .env_oct = 2.8f,
        .fa = 0.001f, .fd = 0.26f, .fs = 0.18f, .fr = 0.12f, .aa = 0.002f, .ad = 0.2f, .as = 1.0f, .ar = 0.07f,
        .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.11f, .lfo_oct = 0.2f, .post_drive = 1.0f},
    .hi = {   /* singing: one saw, resonance, a longer envelope, more drive */
        .saw1 = 0.8f, .saw2 = 0.0f, .sub = 0.6f, .noise = 0.004f, .detune_cents = 5.0f, .sub_tri = 1,
        .cutoff_hz = 200.0f, .res = 0.6f, .drive = 1.5f, .keytrack = 0.6f, .env_oct = 2.6f,
        .fa = 0.004f, .fd = 0.42f, .fs = 0.25f, .fr = 0.15f, .aa = 0.002f, .ad = 0.2f, .as = 1.0f, .ar = 0.07f,
        .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.11f, .lfo_oct = 0.2f, .post_drive = 1.0f, .gain_db = -1.0f},
    .fifth_level = 0.35f, .fifth_cents = 2.0f,
};

/* The kick, by Punch. Round: a long body held at full weight, a knock instead of a click, the top rounded off.
 * Hard: the first one, all attack. */
static const mt_kick_patch_t MT_KICK_ROUND = {.f_end = 49.0f, .f_start = 150.0f, .sweep_s = 0.024f, .decay_s = 0.088f,
                                              .snap_hz = 260.0f, .click = 0.05f, .drive = 1.7f, .hold_s = 0.075f,
                                              .knock = 0.38f, .knock_hz = 420.0f, .lp_hz = 3800.0f};
static const mt_kick_patch_t MT_KICK_HARD = {.f_end = 49.0f, .f_start = 190.0f, .sweep_s = 0.028f, .decay_s = 0.16f,
                                             .snap_hz = 900.0f, .click = 0.5f, .drive = 2.2f, .hold_s = 0.02f,
                                             .knock = 0.30f, .knock_hz = 700.0f, .lp_hz = 9000.0f};

/* The lead: two saws beating slowly, a square an octave down for weight, the ladder half closed; notes slide into
 * each other and the held ones start to sing. Mono and centred: its width is the echoes'. */
static const mt_bass_sound_t MT_LEAD_SOLO = {
    .name = "SOLO",
    .lo = {
        .saw1 = 0.6f, .saw2 = 0.5f, .sub = 0.2f, .noise = 0.004f, .detune_cents = 7.0f,
        .cutoff_hz = 420.0f, .res = 0.22f, .drive = 1.3f, .keytrack = 0.5f, .env_oct = 1.5f,
        .fa = 0.05f, .fd = 0.9f, .fs = 0.4f, .fr = 0.6f, .aa = 0.012f, .ad = 0.5f, .as = 0.9f, .ar = 0.35f,
        .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.0f, .vib_cents = 9.0f},
    .hi = {
        .saw1 = 0.6f, .saw2 = 0.55f, .sub = 0.18f, .noise = 0.012f, .detune_cents = 9.0f,
        .cutoff_hz = 1000.0f, .res = 0.32f, .drive = 1.8f, .keytrack = 0.5f, .env_oct = 1.9f,
        .fa = 0.015f, .fd = 0.8f, .fs = 0.4f, .fr = 0.5f, .aa = 0.005f, .ad = 0.5f, .as = 0.9f, .ar = 0.3f,
        .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.35f, .post_drive = 1.6f, .vib_cents = 11.0f},
    .fifth_level = 0.45f, .fifth_cents = 3.0f,
};
/* The sequence: short, dry-edged, all in the filter's snap and the accents. Character: from a tick to a bark. */
static const mt_bass_sound_t MT_SEQ_PULSE = {
    .name = "PULSE",
    .lo = {
        .saw1 = 0.7f, .saw2 = 0.25f, .sub = 0.35f, .noise = 0.004f, .detune_cents = 4.0f,
        .cutoff_hz = 260.0f, .res = 0.35f, .drive = 1.6f, .keytrack = 0.5f, .env_oct = 2.0f,
        .fa = 0.001f, .fd = 0.075f, .fs = 0.0f, .fr = 0.08f, .aa = 0.0015f, .ad = 0.16f, .as = 0.0f, .ar = 0.06f,
        .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.0f},
    .hi = {
        .saw1 = 0.7f, .saw2 = 0.4f, .sub = 0.3f, .noise = 0.01f, .detune_cents = 7.0f,
        .cutoff_hz = 420.0f, .res = 0.55f, .drive = 2.6f, .keytrack = 0.5f, .env_oct = 3.4f,
        .fa = 0.001f, .fd = 0.13f, .fs = 0.05f, .fr = 0.12f, .aa = 0.0015f, .ad = 0.26f, .as = 0.0f, .ar = 0.1f,
        .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.4f},
    .fifth_level = 0.4f, .fifth_cents = 3.0f,
};

/* ------------------------------------------------ the other sounds, by PRESET: the same voices, set otherwise ---- */
/* sub: the bottom alone; acid: one saw and the resonance; reese: two saws beating; pluck: all front; grit: overdriven */
static const mt_bass_sound_t MT_BASS_MORE[5] = {
    {.name = "SUB",
     .lo = {.noise = 0.004f, .detune_cents = 5.0f, .keytrack = 0.6f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.11f, .lfo_oct = 0.2f, .post_drive = 1.0f, .sub_tri = 1, .saw1 = 0.18f, .saw2 = 0.0f, .sub = 1.0f, .cutoff_hz = 240.0f, .res = 0.1f, .drive = 0.9f, .env_oct = 1.2f, .fa = 0.002f, .fd = 0.2f, .fs = 0.3f, .fr = 0.1f, .aa = 0.003f, .ad = 0.2f, .as = 1.0f, .ar = 0.07f, .gain_db = -0.9f},
     .hi = {.noise = 0.004f, .detune_cents = 5.0f, .keytrack = 0.6f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.11f, .lfo_oct = 0.2f, .post_drive = 1.6f, .sub_tri = 1, .saw1 = 0.45f, .saw2 = 0.0f, .sub = 0.9f, .cutoff_hz = 300.0f, .res = 0.1f, .drive = 2.0f, .env_oct = 1.9f, .fa = 0.002f, .fd = 0.2f, .fs = 0.3f, .fr = 0.1f, .aa = 0.003f, .ad = 0.2f, .as = 1.0f, .ar = 0.07f, .gain_db = -0.9f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "ACID",
     .lo = {.noise = 0.004f, .detune_cents = 5.0f, .keytrack = 0.4f, .glide_s = 0.05f, .vel_filter = 0.7f, .lfo_hz = 0.11f, .lfo_oct = 0.2f, .post_drive = 1.0f, .sub_tri = 1, .saw1 = 1.0f, .saw2 = 0.0f, .sub = 0.3f, .cutoff_hz = 160.0f, .res = 0.7f, .drive = 1.4f, .env_oct = 3.3f, .fa = 0.001f, .fd = 0.16f, .fs = 0.05f, .fr = 0.08f, .aa = 0.0015f, .ad = 0.35f, .as = 0.6f, .ar = 0.05f, .gain_db = -4.0f},
     .hi = {.noise = 0.004f, .detune_cents = 5.0f, .keytrack = 0.4f, .glide_s = 0.05f, .vel_filter = 0.7f, .lfo_hz = 0.11f, .lfo_oct = 0.2f, .post_drive = 1.7f, .sub_tri = 1, .saw1 = 1.0f, .saw2 = 0.0f, .sub = 0.2f, .cutoff_hz = 160.0f, .res = 0.84f, .drive = 2.3f, .env_oct = 4.1f, .fa = 0.001f, .fd = 0.24f, .fs = 0.05f, .fr = 0.08f, .aa = 0.0015f, .ad = 0.35f, .as = 0.6f, .ar = 0.05f, .gain_db = -4.0f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "REESE",
     .lo = {.noise = 0.004f, .detune_cents = 16.0f, .keytrack = 0.6f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.17f, .lfo_oct = 0.6f, .post_drive = 1.0f, .sub_tri = 1, .saw1 = 0.7f, .saw2 = 0.7f, .sub = 0.5f, .cutoff_hz = 260.0f, .res = 0.15f, .drive = 1.3f, .env_oct = 1.3f, .fa = 0.008f, .fd = 0.5f, .fs = 0.5f, .fr = 0.12f, .aa = 0.003f, .ad = 0.3f, .as = 1.0f, .ar = 0.08f, .gain_db = -0.8f},
     .hi = {.noise = 0.004f, .detune_cents = 28.0f, .keytrack = 0.6f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.35f, .lfo_oct = 1.0f, .post_drive = 1.5f, .sub_tri = 1, .saw1 = 0.7f, .saw2 = 0.7f, .sub = 0.5f, .cutoff_hz = 430.0f, .res = 0.3f, .drive = 2.0f, .env_oct = 1.3f, .fa = 0.008f, .fd = 0.5f, .fs = 0.5f, .fr = 0.12f, .aa = 0.003f, .ad = 0.3f, .as = 1.0f, .ar = 0.08f, .gain_db = -0.8f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "PLUCK",
     .lo = {.noise = 0.004f, .detune_cents = 6.0f, .keytrack = 0.6f, .glide_s = 0.05f, .vel_filter = 0.6f, .lfo_hz = 0.11f, .lfo_oct = 0.2f, .post_drive = 1.0f, .sub_tri = 1, .saw1 = 0.8f, .saw2 = 0.3f, .sub = 0.5f, .cutoff_hz = 150.0f, .res = 0.3f, .drive = 1.3f, .env_oct = 4.0f, .fa = 0.001f, .fd = 0.07f, .fs = 0.0f, .fr = 0.06f, .aa = 0.0015f, .ad = 0.19f, .as = 0.0f, .ar = 0.05f, .gain_db = 1.2f},
     .hi = {.noise = 0.004f, .detune_cents = 6.0f, .keytrack = 0.6f, .glide_s = 0.05f, .vel_filter = 0.6f, .lfo_hz = 0.11f, .lfo_oct = 0.2f, .post_drive = 1.0f, .sub_tri = 1, .saw1 = 0.8f, .saw2 = 0.3f, .sub = 0.5f, .cutoff_hz = 180.0f, .res = 0.45f, .drive = 1.8f, .env_oct = 4.5f, .fa = 0.001f, .fd = 0.13f, .fs = 0.0f, .fr = 0.06f, .aa = 0.0015f, .ad = 0.32f, .as = 0.0f, .ar = 0.05f, .gain_db = 1.2f},
     .fifth_level = 0.35f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "GRIT",
     .lo = {.noise = 0.004f, .detune_cents = 10.0f, .keytrack = 0.6f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.4f, .lfo_oct = 0.4f, .post_drive = 1.8f, .sub_tri = 0, .saw1 = 0.8f, .saw2 = 0.5f, .sub = 0.5f, .cutoff_hz = 240.0f, .res = 0.38f, .drive = 2.4f, .env_oct = 2.4f, .fa = 0.002f, .fd = 0.3f, .fs = 0.3f, .fr = 0.12f, .aa = 0.002f, .ad = 0.2f, .as = 1.0f, .ar = 0.07f, .gain_db = -0.3f},
     .hi = {.noise = 0.02f, .detune_cents = 10.0f, .keytrack = 0.6f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 1.9f, .lfo_oct = 0.7f, .post_drive = 2.8f, .sub_tri = 0, .saw1 = 0.8f, .saw2 = 0.5f, .sub = 0.5f, .cutoff_hz = 240.0f, .res = 0.52f, .drive = 3.6f, .env_oct = 2.4f, .fa = 0.002f, .fd = 0.3f, .fs = 0.3f, .fr = 0.12f, .aa = 0.002f, .ad = 0.2f, .as = 1.0f, .ar = 0.07f, .gain_db = -0.3f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
};
/* the synth's come in pairs, the sequence's here and the lead's below */
static const mt_bass_sound_t MT_SEQ_MORE[6] = {
    {.name = "PLUCK",
     .lo = {.noise = 0.004f, .detune_cents = 9.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.0f, .saw1 = 0.6f, .saw2 = 0.5f, .sub = 0.15f, .cutoff_hz = 320.0f, .res = 0.2f, .drive = 1.3f, .env_oct = 4.0f, .fa = 0.001f, .fd = 0.055f, .fs = 0.0f, .fr = 0.08f, .aa = 0.0015f, .ad = 0.14f, .as = 0.0f, .ar = 0.08f, .gain_db = -0.9f},
     .hi = {.noise = 0.004f, .detune_cents = 9.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.0f, .saw1 = 0.6f, .saw2 = 0.5f, .sub = 0.15f, .cutoff_hz = 480.0f, .res = 0.32f, .drive = 1.3f, .env_oct = 4.3f, .fa = 0.001f, .fd = 0.1f, .fs = 0.0f, .fr = 0.08f, .aa = 0.0015f, .ad = 0.25f, .as = 0.0f, .ar = 0.08f, .gain_db = -0.9f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "ACID",
     .lo = {.noise = 0.004f, .detune_cents = 5.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.0f, .saw1 = 1.0f, .saw2 = 0.0f, .sub = 0.1f, .cutoff_hz = 220.0f, .res = 0.62f, .drive = 1.5f, .env_oct = 2.5f, .fa = 0.001f, .fd = 0.11f, .fs = 0.03f, .fr = 0.08f, .aa = 0.0015f, .ad = 0.24f, .as = 0.25f, .ar = 0.05f, .gain_db = -4.3f},
     .hi = {.noise = 0.004f, .detune_cents = 5.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.7f, .saw1 = 1.0f, .saw2 = 0.0f, .sub = 0.1f, .cutoff_hz = 240.0f, .res = 0.76f, .drive = 2.4f, .env_oct = 3.2f, .fa = 0.001f, .fd = 0.17f, .fs = 0.03f, .fr = 0.08f, .aa = 0.0015f, .ad = 0.24f, .as = 0.25f, .ar = 0.05f, .gain_db = -4.3f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "OCTAVE",
     .lo = {.noise = 0.004f, .detune_cents = 4.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.0f, .saw1 = 0.6f, .saw2 = 0.45f, .sub = 0.25f, .cutoff_hz = 300.0f, .res = 0.33f, .drive = 1.5f, .env_oct = 2.4f, .fa = 0.001f, .fd = 0.08f, .fs = 0.0f, .fr = 0.08f, .aa = 0.0015f, .ad = 0.17f, .as = 0.0f, .ar = 0.06f, .gain_db = -0.4f},
     .hi = {.noise = 0.004f, .detune_cents = 4.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.3f, .saw1 = 0.6f, .saw2 = 0.6f, .sub = 0.25f, .cutoff_hz = 460.0f, .res = 0.5f, .drive = 2.2f, .env_oct = 3.4f, .fa = 0.001f, .fd = 0.13f, .fs = 0.0f, .fr = 0.08f, .aa = 0.0015f, .ad = 0.27f, .as = 0.0f, .ar = 0.06f, .gain_db = -0.4f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 12.0f},
    {.name = "BRASS",
     .lo = {.noise = 0.004f, .detune_cents = 8.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.0f, .saw1 = 0.6f, .saw2 = 0.6f, .sub = 0.2f, .cutoff_hz = 300.0f, .res = 0.15f, .drive = 1.5f, .env_oct = 2.7f, .fa = 0.022f, .fd = 0.12f, .fs = 0.15f, .fr = 0.1f, .aa = 0.006f, .ad = 0.2f, .as = 0.25f, .ar = 0.08f, .gain_db = -0.8f},
     .hi = {.noise = 0.004f, .detune_cents = 8.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.4f, .saw1 = 0.6f, .saw2 = 0.6f, .sub = 0.2f, .cutoff_hz = 420.0f, .res = 0.15f, .drive = 2.2f, .env_oct = 3.2f, .fa = 0.022f, .fd = 0.2f, .fs = 0.15f, .fr = 0.1f, .aa = 0.006f, .ad = 0.3f, .as = 0.25f, .ar = 0.08f, .gain_db = -0.8f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "GLASS",
     .lo = {.noise = 0.004f, .detune_cents = 2.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.0f, .saw1 = 0.35f, .saw2 = 0.6f, .sub = 0.0f, .cutoff_hz = 520.0f, .res = 0.3f, .drive = 0.8f, .env_oct = 1.5f, .fa = 0.001f, .fd = 0.12f, .fs = 0.0f, .fr = 0.2f, .aa = 0.001f, .ad = 0.26f, .as = 0.0f, .ar = 0.2f, .gain_db = -6.1f},
     .hi = {.noise = 0.004f, .detune_cents = 2.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 1.0f, .saw1 = 0.35f, .saw2 = 0.6f, .sub = 0.0f, .cutoff_hz = 850.0f, .res = 0.45f, .drive = 0.8f, .env_oct = 2.1f, .fa = 0.001f, .fd = 0.2f, .fs = 0.0f, .fr = 0.2f, .aa = 0.001f, .ad = 0.4f, .as = 0.0f, .ar = 0.2f, .gain_db = -6.1f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 19.0f},
    {.name = "DRIVE",
     .lo = {.noise = 0.004f, .detune_cents = 11.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 2.0f, .saw1 = 0.7f, .saw2 = 0.6f, .sub = 0.4f, .cutoff_hz = 300.0f, .res = 0.38f, .drive = 3.0f, .env_oct = 2.6f, .fa = 0.001f, .fd = 0.1f, .fs = 0.05f, .fr = 0.1f, .aa = 0.0015f, .ad = 0.22f, .as = 0.15f, .ar = 0.07f, .gain_db = 2.1f},
     .hi = {.noise = 0.02f, .detune_cents = 11.0f, .keytrack = 0.5f, .glide_s = 0.02f, .vel_filter = 0.75f, .lfo_hz = 0.09f, .lfo_oct = 0.5f, .post_drive = 3.0f, .saw1 = 0.7f, .saw2 = 0.6f, .sub = 0.4f, .cutoff_hz = 300.0f, .res = 0.52f, .drive = 4.2f, .env_oct = 3.4f, .fa = 0.001f, .fd = 0.16f, .fs = 0.05f, .fr = 0.1f, .aa = 0.0015f, .ad = 0.22f, .as = 0.15f, .ar = 0.07f, .gain_db = 2.1f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
};
static const mt_bass_sound_t MT_LEAD_MORE[6] = {
    {.name = "PLUCK",
     .lo = {.noise = 0.004f, .detune_cents = 9.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.0f, .saw1 = 0.6f, .saw2 = 0.5f, .sub = 0.15f, .cutoff_hz = 420.0f, .res = 0.2f, .drive = 1.3f, .env_oct = 3.0f, .vib_cents = 4.0f, .fa = 0.002f, .fd = 0.28f, .fs = 0.15f, .fr = 0.4f, .aa = 0.003f, .ad = 0.7f, .as = 0.45f, .ar = 0.35f, .gain_db = 2.1f},
     .hi = {.noise = 0.004f, .detune_cents = 9.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.0f, .saw1 = 0.6f, .saw2 = 0.5f, .sub = 0.15f, .cutoff_hz = 700.0f, .res = 0.3f, .drive = 1.3f, .env_oct = 3.3f, .vib_cents = 4.0f, .fa = 0.002f, .fd = 0.45f, .fs = 0.15f, .fr = 0.4f, .aa = 0.003f, .ad = 0.7f, .as = 0.45f, .ar = 0.35f, .gain_db = 2.1f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "ACID",
     .lo = {.noise = 0.004f, .detune_cents = 5.0f, .keytrack = 0.5f, .glide_s = 0.09f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.0f, .saw1 = 1.0f, .saw2 = 0.0f, .sub = 0.1f, .cutoff_hz = 260.0f, .res = 0.56f, .drive = 1.5f, .env_oct = 2.0f, .vib_cents = 4.0f, .fa = 0.003f, .fd = 0.4f, .fs = 0.2f, .fr = 0.3f, .aa = 0.004f, .ad = 0.5f, .as = 0.85f, .ar = 0.25f, .gain_db = -3.4f},
     .hi = {.noise = 0.004f, .detune_cents = 5.0f, .keytrack = 0.5f, .glide_s = 0.09f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.7f, .saw1 = 1.0f, .saw2 = 0.0f, .sub = 0.1f, .cutoff_hz = 400.0f, .res = 0.72f, .drive = 2.4f, .env_oct = 2.6f, .vib_cents = 4.0f, .fa = 0.003f, .fd = 0.4f, .fs = 0.2f, .fr = 0.3f, .aa = 0.004f, .ad = 0.5f, .as = 0.85f, .ar = 0.25f, .gain_db = -3.4f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "OCTAVE",
     .lo = {.noise = 0.004f, .detune_cents = 4.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.0f, .saw1 = 0.6f, .saw2 = 0.4f, .sub = 0.2f, .cutoff_hz = 520.0f, .res = 0.2f, .drive = 1.4f, .env_oct = 1.8f, .vib_cents = 8.0f, .fa = 0.03f, .fd = 0.8f, .fs = 0.4f, .fr = 0.5f, .aa = 0.008f, .ad = 0.5f, .as = 0.9f, .ar = 0.35f, .gain_db = -0.7f},
     .hi = {.noise = 0.004f, .detune_cents = 4.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.4f, .saw1 = 0.6f, .saw2 = 0.55f, .sub = 0.2f, .cutoff_hz = 1100.0f, .res = 0.32f, .drive = 1.9f, .env_oct = 1.8f, .vib_cents = 8.0f, .fa = 0.03f, .fd = 0.8f, .fs = 0.4f, .fr = 0.5f, .aa = 0.008f, .ad = 0.5f, .as = 0.9f, .ar = 0.35f, .gain_db = -0.7f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 12.0f},
    {.name = "BRASS",
     .lo = {.noise = 0.004f, .detune_cents = 8.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.0f, .saw1 = 0.6f, .saw2 = 0.6f, .sub = 0.2f, .cutoff_hz = 360.0f, .res = 0.12f, .drive = 1.5f, .env_oct = 2.5f, .vib_cents = 9.0f, .fa = 0.09f, .fd = 0.6f, .fs = 0.55f, .fr = 0.4f, .aa = 0.03f, .ad = 0.5f, .as = 0.9f, .ar = 0.3f, .gain_db = -0.2f},
     .hi = {.noise = 0.004f, .detune_cents = 8.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.4f, .saw1 = 0.6f, .saw2 = 0.6f, .sub = 0.2f, .cutoff_hz = 560.0f, .res = 0.12f, .drive = 2.2f, .env_oct = 2.8f, .vib_cents = 9.0f, .fa = 0.05f, .fd = 0.6f, .fs = 0.55f, .fr = 0.4f, .aa = 0.03f, .ad = 0.5f, .as = 0.9f, .ar = 0.3f, .gain_db = -0.2f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
    {.name = "GLASS",
     .lo = {.noise = 0.004f, .detune_cents = 2.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.0f, .saw1 = 0.5f, .saw2 = 0.4f, .sub = 0.0f, .cutoff_hz = 520.0f, .res = 0.25f, .drive = 0.8f, .env_oct = 1.2f, .vib_cents = 6.0f, .fa = 0.004f, .fd = 0.7f, .fs = 0.25f, .fr = 0.7f, .aa = 0.006f, .ad = 0.9f, .as = 0.6f, .ar = 0.6f, .gain_db = -2.0f},
     .hi = {.noise = 0.004f, .detune_cents = 2.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 1.0f, .saw1 = 0.5f, .saw2 = 0.45f, .sub = 0.0f, .cutoff_hz = 900.0f, .res = 0.38f, .drive = 0.8f, .env_oct = 1.6f, .vib_cents = 6.0f, .fa = 0.004f, .fd = 0.7f, .fs = 0.25f, .fr = 0.7f, .aa = 0.006f, .ad = 0.9f, .as = 0.6f, .ar = 0.6f, .gain_db = -2.0f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 19.0f},
    {.name = "DRIVE",
     .lo = {.noise = 0.004f, .detune_cents = 11.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 2.0f, .saw1 = 0.65f, .saw2 = 0.6f, .sub = 0.35f, .cutoff_hz = 480.0f, .res = 0.3f, .drive = 3.0f, .env_oct = 1.8f, .vib_cents = 10.0f, .fa = 0.02f, .fd = 0.8f, .fs = 0.45f, .fr = 0.5f, .aa = 0.006f, .ad = 0.5f, .as = 0.95f, .ar = 0.3f, .gain_db = 0.8f},
     .hi = {.noise = 0.02f, .detune_cents = 11.0f, .keytrack = 0.5f, .glide_s = 0.05f, .vel_filter = 0.4f, .lfo_hz = 0.13f, .lfo_oct = 0.3f, .post_drive = 3.0f, .saw1 = 0.65f, .saw2 = 0.6f, .sub = 0.35f, .cutoff_hz = 950.0f, .res = 0.42f, .drive = 4.2f, .env_oct = 1.8f, .vib_cents = 10.0f, .fa = 0.02f, .fd = 0.8f, .fs = 0.45f, .fr = 0.5f, .aa = 0.006f, .ad = 0.5f, .as = 0.95f, .ar = 0.3f, .gain_db = 0.8f},
     .fifth_level = -1.0f, .fifth_cents = 3.0f, .semi = 0.0f},
};
/* the pads: how long they take to come and to go, what a held chord falls to and how fast, the filter against where it
 * was (octaves) and its resonance, the floor, how far the saws are apart, the phaser (of the knob, and always), the level */
typedef struct { float att, rel, dec, sus, oct, res, hp, detune, phase_k, phase, gain; } mt_pad_sound_t;
static const mt_pad_sound_t MT_PADS[] = {
    {0.6f, 0.9f, 0.9f, 1.0f, 0.0f, 0.0f, 0.0f, 9.0f, 0.9f, 0.0f, 1.0f},          /* warm */
    {0.6f, 0.9f, 0.9f, 1.0f, 0.0f, 0.0f, 0.0f, 20.0f, 0.0f, 0.0f, 1.0f},         /* wide (its phaser: engine.c) */
    {0.9f, 1.4f, 0.9f, 1.0f, -1.3f, 0.08f, 0.0f, 13.0f, 0.5f, 0.0f, 1.23f},       /* dark */
    {0.35f, 0.8f, 0.9f, 1.0f, 1.1f, 0.0f, 210.0f, 15.0f, 0.3f, 0.0f, 1.02f},      /* strings */
    {0.8f, 1.6f, 0.9f, 1.0f, 2.2f, 0.05f, 480.0f, 18.0f, 0.6f, 0.0f, 1.12f},      /* air */
    {0.004f, 0.5f, 0.45f, 0.3f, 0.9f, 0.12f, 0.0f, 10.0f, 0.4f, 0.0f, 2.24f},     /* pluck */
    {0.5f, 1.0f, 0.9f, 1.0f, 0.7f, 0.2f, 0.0f, 12.0f, 0.4f, 0.6f, 0.70f},         /* sweep */
};
/* the kits: the kick by Punch, whose cymbals, the clap's tone, tail and level, the toms' length, the kick's level */
typedef struct { const mt_kick_patch_t *lo, *hi; int hat; float clap_hz, clap_s, clap, tom_s, kick; } mt_kit_t;
static const mt_kick_patch_t MT_KICK_MORE[4][2] = {
    /* deep: longer, slower, hardly a click */
    {{49.0f, 115.0f, 0.032f, 0.15f, 120.0f, 0.02f, 1.4f, 0.095f, 0.22f, 300.0f, 2600.0f},
     {49.0f, 140.0f, 0.034f, 0.20f, 260.0f, 0.10f, 2.0f, 0.080f, 0.30f, 380.0f, 4200.0f}},
    /* tight: short and forward */
    {{49.0f, 185.0f, 0.017f, 0.060f, 420.0f, 0.12f, 1.7f, 0.045f, 0.45f, 560.0f, 5600.0f},
     {49.0f, 230.0f, 0.019f, 0.075f, 1000.0f, 0.40f, 2.3f, 0.030f, 0.45f, 820.0f, 9000.0f}},
    /* 808: a sine that rings */
    {{49.0f, 95.0f, 0.018f, 0.24f, 90.0f, 0.04f, 1.05f, 0.050f, 0.12f, 320.0f, 3400.0f},
     {49.0f, 125.0f, 0.022f, 0.32f, 300.0f, 0.15f, 1.6f, 0.060f, 0.25f, 480.0f, 6000.0f}},
    /* raw: driven */
    {{49.0f, 175.0f, 0.027f, 0.11f, 480.0f, 0.18f, 2.8f, 0.065f, 0.40f, 520.0f, 5200.0f},
     {49.0f, 210.0f, 0.030f, 0.17f, 1000.0f, 0.50f, 4.2f, 0.050f, 0.40f, 760.0f, 9000.0f}}};
static const mt_kit_t MT_KITS[] = {
    {&MT_KICK_ROUND, &MT_KICK_HARD, MT_HAT_DENSE, 1150.0f, 0.11f, 1.0f, 0.10f, 1.0f},
    {&MT_KICK_ROUND, &MT_KICK_HARD, MT_HAT_METAL, 1150.0f, 0.11f, 1.0f, 0.10f, 1.0f},
    {&MT_KICK_ROUND, &MT_KICK_HARD, MT_HAT_SOFT, 1150.0f, 0.11f, 1.0f, 0.10f, 1.0f},
    {&MT_KICK_MORE[0][0], &MT_KICK_MORE[0][1], MT_HAT_SOFT, 900.0f, 0.17f, 1.0f, 0.15f, 1.0f},
    {&MT_KICK_MORE[1][0], &MT_KICK_MORE[1][1], MT_HAT_DENSE, 1500.0f, 0.06f, 1.0f, 0.07f, 1.0f},
    {&MT_KICK_MORE[2][0], &MT_KICK_MORE[2][1], MT_HAT_METAL, 1000.0f, 0.14f, 1.0f, 0.18f, 1.0f},
    {&MT_KICK_MORE[3][0], &MT_KICK_MORE[3][1], MT_HAT_METAL, 1350.0f, 0.13f, 1.0f, 0.11f, 0.86f},
};
