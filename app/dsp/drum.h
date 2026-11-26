/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* OP-69's sound: eleven instruments, each with twelve parameters on three pages of four knobs (ENGINE, ENV, FX).
 * The UI writes the parameters and queues hits; the audio interrupt (drum_render) plays them. */
#pragma once
#include <stdint.h>

#define NINST 11
#define NPAGE 3                        /* ENGINE, ENV, FX */
#define NPARAM (NPAGE * 4)

enum { PG_ENGINE, PG_ENV, PG_FX };
/* the parameters, page by page: [page * 4 + knob]. MEMBRANE's meanings; other engines name them their own way */
enum {
    P_TUNE, P_CLICK, P_BODY, P_MODEL,      /* ENGINE */
    P_DECAY, P_PAMT, P_PTIME, P_CURVE,     /* ENV (P_CURVE is GLIDE for the 808 model) */
    P_FILTER, P_RESO, P_DRIVE, P_VEL       /* FX */
};
enum { MODEL_KICK, MODEL_TOM, MODEL_808 };
enum { ENG_MEMBRANE, ENG_NONE };       /* the engine of each instrument (the others come later) */

/* the parameters, 0..127 each: the UI writes, the render reads (a byte is read whole) */
extern volatile uint8_t drum_param[NINST][NPARAM];
extern const uint8_t drum_engine[NINST];

void drum_defaults(void);
/* main loop: queue a hit (vel 0..1, semis: transposition from the instrument's tune) */
void drum_hit(uint32_t inst, float vel, float semis);
/* audio interrupt: n stereo frames, 24-bit, MASTER's gain in Q12 */
void drum_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void drum_silence(void);

/* for the screen: the hits played so far by each instrument (counts up), and the velocity of the latest */
extern volatile uint32_t drum_hits[NINST];
extern volatile float drum_hit_vel[NINST];

/* MEMBRANE's values as the sound uses them (for the screen's numbers) */
int drum_model(uint32_t inst);
float membrane_freq(uint32_t inst);     /* Hz at the instrument's own tune */
float membrane_decay_s(uint32_t inst);
float membrane_ptime_s(uint32_t inst);
float membrane_glide_s(uint32_t inst);
float filter_hz(uint32_t inst);          /* 0: off; < 0: low-pass at -value Hz; > 0: high-pass at value Hz */
