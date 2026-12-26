/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's effects: the global ones on GLO (DELAY, REVERB, LO-FI, DRIVE on sends; COMP / DRIVE and SIDECHAIN on the master)
 * and the Performance FX on the white keys (docs/design/block-3-performance-fx.md). Audio interrupt, except the
 * parameters the main loop writes. */
#pragma once
#include <stdint.h>
#include "drum.h"

enum { G_DELAY, G_REVERB, G_LOFI, G_COMP, G_SC, G_MIX, G_DRIVE, NGLO };   /* (MIX shown first: glo_order) */
enum { S_DELAY, S_REVERB, S_LOFI, S_DRIVE, NSEND };
#define NGLO_V5 6                      /* (the pages saved by version 5 and before: no DRIVE) */
/* a GLO page's send (DELAY, REVERB, LO-FI, DRIVE), or -1 */
static inline int glo_send(uint32_t g) { return g <= G_LOFI ? (int)g : g == G_DRIVE ? (int)S_DRIVE : -1; }
extern volatile uint8_t glo_param[NGLO][4];
extern volatile uint8_t drum_send[NINST][NSEND];   /* each instrument's sends, 0..127 */
extern volatile uint8_t drum_duck[NINST];          /* how much the kick's sidechain ducks each, 0..127 */
extern volatile uint8_t drum_level[NINST];         /* MIX: each instrument's level (100 = as it is), 0..127 */
extern volatile uint8_t drum_pan[NINST];           /* MIX: each one's place, 0 left .. 64 middle .. 127 right */
/* the master's stereo WIDTH: glo_param[G_MIX][3] (64 = as it is, 0 mono, 127 twice as wide; on MIX's K3) */
/* OUT (MIX's K4, 0.51): 1 mono, both outputs the mid, (L + R) / 2, after everything: for a mono cable in the
 * stereo jack (it takes the left alone). The device's setting, not the project's (ui.c settings_save) */
extern volatile uint8_t fx_mono;
void fx_defaults(void);
void fx_inst_defaults(void);            /* the instruments' sends, DUCK, level, pan alone */
uint32_t fx_echo_gen(void);            /* ECHO for the screen: 0 off, else 1 + its generation (0..6) */

/* Performance FX: five rows (0.45: 3 + 4 + 4 + 3 + 2 on the sixteen white keys, in order), one active per row; the
 * player's held one wins over the step's */
enum { ROW_COLOR, ROW_FILTER, ROW_ROLL, ROW_CHAOS, ROW_SPACE, NPROW };
/* the sixteen (0.46, after the PO-12's, the SP-404's MFX and the MPC Sample's pad FX; block 3): what each row's 1.. is */
enum { PK_LOFI = 1, PK_DRIVE, PK_COLOR };                    /* ROW_COLOR */
enum { PK_LP = 1, PK_HP, PK_SWEEP, PK_RESO };               /* ROW_FILTER */
enum { PK_ROLL = 1, PK_ROLL3, PK_SHUFFLE, PK_STUTTER };     /* ROW_ROLL (0.46: ROLL, then the slower triplet one) */
enum { PK_REVERSE = 1, PK_SCATTER, PK_TAPESTOP };           /* ROW_CHAOS */
enum { PK_SPRING = 1, PK_ECHO };                            /* ROW_SPACE */
enum { CM_CASSETTE, CM_FLUTTER, CM_TUBE, CM_VINYL, CM_RADIO, NCOLOR_MODE };   /* COLOR's MODE (K1) */
enum { SH_SCRAMBLE, SH_BACKWARDS, SH_HALF, SH_DOUBLE, SH_STUMBLE, NSHUF_MODE };   /* SHUFFLE's MODE (K1) */
/* the keys: row r's effects are white keys PFX_FIRST[r] .. PFX_FIRST[r] + PFX_N[r] - 1 */
static const uint8_t PFX_FIRST[NPROW] = {0, 3, 7, 11, 14}, PFX_N[NPROW] = {3, 4, 4, 3, 2};
static inline uint32_t pfx_key_row(uint32_t k)
{
    uint32_t r = NPROW - 1u;
    while (r && k < PFX_FIRST[r])
        r--;
    return r;
}
static inline uint32_t pfx_key_fx(uint32_t k) { return k - PFX_FIRST[pfx_key_row(k)] + 1u; }   /* 1.. in its row */
static inline uint32_t pfx_key(uint32_t row, uint32_t fx) { return PFX_FIRST[row] + fx - 1u; }
/* (0.48: the knob K1..K4 (k) a key's effect turns its parameter by: ROLL, ROLL 3 and STUTTER have their rate on K4, the
 * finger's reach while EDIT and the key are held; the parameters stay where they were stored) */
static inline uint32_t pfx_kmap(uint32_t key, uint32_t k)
{
    return (key == pfx_key(ROW_ROLL, PK_ROLL) || key == pfx_key(ROW_ROLL, PK_ROLL3) ||
            key == pfx_key(ROW_ROLL, PK_STUTTER)) ? (k + 1u) & 3u : k;
}
typedef struct {
    uint8_t fx;                        /* 0 none, 1.. in its row */
    uint8_t v[4];
} pfx_t;
extern volatile pfx_t pfx_live[NPROW];   /* the main loop: what the player holds */
extern volatile pfx_t pfx_step[NPROW];   /* the sequencer: the playing step's, recorded */
extern volatile pfx_t pfx_tap[NPROW];    /* (the main loop: a press, kept until it has sounded: seq.c) */
extern volatile pfx_t pfx_on[NPROW];     /* the audio: the held one as it sounds, on the steps (0.42.9: playing, an
                                          * effect starts and stops on a step's start, as the PO-12's; its knobs
                                          * at once) */
static inline const volatile pfx_t *pfx_active(uint32_t row)
{
    return pfx_on[row].fx ? &pfx_on[row] : &pfx_step[row];
}

extern float fx_pdrv_wet, fx_pdrv_v[3];   /* (fx_master's, for the render: the Performance DRIVE, done to each
                                        * instrument: how much, GAIN, TONE (0..1), LEVEL (a gain)) */
extern float fx_rate, fx_swing1;     /* (set by the render before fx_master: seq_step_rate, seq_swing_first) */
void fx_silence(void);
void fx_hit(uint32_t inst, float vel);                 /* a hit: the kick starts the sidechain */
void fx_bus_clear(void);
/* an instrument into the mix (mid and side: L = mid + side, R = mid - side) and the sends, through its CHORUS and
 * its MIX level and pan */
void fx_inst(uint32_t inst, const float *x, float *mid, float *side, uint32_t n);
int fx_inst_ringing(uint32_t inst);    /* its chorus still has sound in it: run fx_inst on silence */
/* the returns, the master, the performance effects: on the mid; the side follows the master's gain and folds to
 * the middle while an effect that bends time or tone is on */
void fx_master(float *mid, float *side, uint32_t n);
