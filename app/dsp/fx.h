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
/* the master's stereo WIDTH: glo_param[G_MIX][3] (64 = as it is, 0 mono, 127 twice as wide) */
void fx_defaults(void);

/* Performance FX: four rows of four, one active per row; the player's held one wins over the step's */
enum { ROW_COLOR, ROW_FILTER, ROW_ROLL, ROW_CHAOS, NPROW };
/* the sixteen (0.44, after the PO-12's, the SP-404's MFX and the MPC Sample's pad FX; block 3): what each row's 1..4 is */
enum { PK_LOFI = 1, PK_DRIVE, PK_COLOR, PK_SPRING };       /* ROW_COLOR */
enum { PK_LP = 1, PK_HP, PK_SWEEP, PK_RESO };             /* ROW_FILTER */
enum { PK_ROLL = 1, PK_ROLL3, PK_SOFTROLL, PK_STUTTER };  /* ROW_ROLL */
enum { PK_REVERSE = 1, PK_SCATTER, PK_TAPESTOP, PK_ECHO }; /* ROW_CHAOS */
enum { CM_CASSETTE, CM_FLUTTER, CM_TUBE, CM_VINYL, CM_RADIO, NCOLOR_MODE };   /* COLOR's MODE (K1) */
typedef struct {
    uint8_t fx;                        /* 0 none, 1..4 */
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
