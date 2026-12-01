/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's sound: eleven instruments, each with twelve parameters on three pages of four knobs (ENGINE, ENV, FX).
 * The UI writes the parameters and queues hits; the audio interrupt (drum_render) plays them
 * (docs/design/block-2-engines.md). Which engine plays in each slot is the build's sound pack (sound/packs/,
 * docs/design/sound-packs.md); the interface only asks (drum_engine: how it looks, drum_pinfo: its knobs). */
#pragma once
#include <stdint.h>

#define NINST 11
#define NPAGE 3                        /* ENGINE, ENV, FX */
#define NPARAM (NPAGE * 4)

enum { PG_ENGINE, PG_ENV, PG_FX };
/* the parameters, page by page: [page * 4 + knob]. The names are MEMBRANE's; every engine has its own (drum_pinfo),
 * but FILTER, RESO, DRIVE and CHORUS keep their places on FX (TRASH: RING for DRIVE; BASS: SLIDE DRIVE SUB CHORUS,
 * its ENV page a real ADSR: B_*).
 * CHORUS (the instrument in stereo: two moving copies, left and right) took VEL's place: a step's velocity is its
 * own (STEP EDIT, VELOCITY), else the instrument's drum_def_vel; how loud it sits is GLO's MIX (drum_level) */
enum {
    P_TUNE, P_CLICK, P_BODY, P_MODEL,      /* ENGINE */
    P_DECAY, P_PAMT, P_PTIME, P_CURVE,     /* ENV */
    P_FILTER, P_RESO, P_DRIVE, P_CHORUS    /* FX */
};
/* BASS's own: a melodic instrument, its note held as long as its key (or its step and the ties after it) */
enum {
    B_WAVE, B_CUTOFF, B_RESO, B_ACCENT,     /* ENGINE: the wave morphs SINE > SAW > SQUARE > NOISE */
    B_ATTACK, B_DECAY, B_SUSTAIN, B_RELEASE, /* ENV */
    B_SLIDE, B_DRIVE, B_SUB, B_CHORUS        /* FX */
};
enum { MODEL_KICK, MODEL_TOM, MODEL_808 };
/* how an instrument looks (the themes' pictures, the ENV page's pitch line): its engine's kind. ENG_BASS: a held,
 * melodic note too (the interface keeps its key's note until let go) */
enum { ENG_MEMBRANE, ENG_CLAP, ENG_SNARE, ENG_METAL, ENG_TRASH, ENG_RISER, ENG_BASS, ENG_NONE };
enum { I_KICK, I_808, I_TOM, I_CLAP, I_SNARE, I_CH, I_OH, I_CYM, I_TRASH, I_RISER, I_BASS };

/* the parameters, 0..127 each: the UI writes, the render reads (a byte is read whole) */
extern volatile uint8_t drum_param[NINST][NPARAM];
extern const uint8_t drum_engine[NINST];    /* each slot's look (ENG_*) */
extern const char *const drum_inst_name[NINST];   /* each slot's name ("KICK") */
extern const uint8_t drum_def_vel[NINST];   /* the input velocities' defaults */
const char *drum_engine_name(uint32_t inst);   /* the engine's ("MEMBRANE") */
int drum_same_engine(uint32_t a, uint32_t b);  /* the same engine in both slots (their knobs mean the same) */
/* the sound pack in this firmware: its number (kept in the saves) and name; whether a slot has the same engine
 * under another pack (a project saved under it: the slots that differ load this pack's defaults) */
extern const uint8_t drum_pack_id;
const char *drum_pack_name(void);
int drum_pack_same(uint32_t pack_id, uint32_t inst);
void drum_pack_adopt(uint32_t from, uint8_t (*param)[NPARAM], uint8_t *sp, uint8_t (*st)[NPARAM]);
extern volatile uint8_t drum_in_vel[NINST];  /* IN VEL (K4 on HOME / SEQ): a key's velocity, baked into what is entered;
                                              * a step with none (0) plays at it */
#define NSENDP 4u                      /* a step can lock the instrument's sends too: DELAY, REVERB, LO-FI, DRIVE */
#define P_SEND0 NPARAM                 /* (their lock numbers: P_SEND0 + S_DELAY ..) */
#define NLOCKP (NPARAM + NSENDP)

void drum_defaults(void);
void drum_default_inst(uint32_t inst);
/* main loop: queue a hit (vel 0..1, semis: transposition from the instrument's tune) */
void drum_hit(uint32_t inst, float vel, float semis);
/* ... a key's: its note held (BASS) until drum_release */
void drum_hit_held(uint32_t inst, float vel, float semis);
void drum_release(uint32_t inst);
/* the next sequencer hit's gate, seconds (BASS: its step and the ties after it), then 0: one step */
extern float drum_gate[NINST];
/* the BASS wave's name at v: the two it is between ("SAW>SQR"), or one */
void drum_wave_name(uint32_t v, char *out);
#define BASS_SHOWN_GATE 0.6f            /* the ENV page draws BASS's note held this long, then let go */
/* audio interrupt: n stereo frames, 24-bit, MASTER's gain in Q12 */
void drum_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void drum_silence(void);
/* audio interrupt (the sequencer): a hit now, with the locks in drum_lock_* applying until the next */
void drum_trigger(uint32_t inst, float vel, float semis);
extern volatile uint16_t drum_lock_mask[NINST];          /* bit p: parameter p locked for the sounding hit */
extern volatile uint8_t drum_lock_val[NINST][NLOCKP];
extern volatile int16_t drum_mod[NINST][NPARAM];         /* the LFOs' offsets, -127 .. 127 */
/* a parameter as the sound uses it now: the lock, else the knob, and the LFOs on it */
static inline uint32_t drum_eff(uint32_t inst, uint32_t p)
{
    int32_t v = (drum_lock_mask[inst] >> p & 1u) ? drum_lock_val[inst][p] : drum_param[inst][p];
    v += drum_mod[inst][p];
    return (uint32_t)(v < 0 ? 0 : v > 127 ? 127 : v);
}

/* for the screen: the hits played so far by each instrument (counts up), and the velocity of the latest */
extern volatile uint32_t drum_hits[NINST];
extern volatile float drum_hit_vel[NINST];

/* a parameter's name and value for the screen, from the twelve bytes pv the knobs show */
enum { K_PCT, K_HZ, K_TIME, K_MODEL, K_FILTER, K_NUM, K_NOTE, K_STEPS, K_BITS, K_X, K_ONOFF, K_WAVE, K_SEMI,
       K_ALGO };                       /* K_ALGO: one of nine (val), named by text */
typedef struct {
    const char *name;
    uint8_t kind;
    float val;                         /* Hz, seconds, a count, a note: as kind says */
    const char *text;                  /* K_ALGO: its name ("FOLD 2") */
} pinfo_t;
void drum_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *out);
/* the shape of a hit for the screen: its level at t seconds (and its pitch, 0..1), from the bytes pv; span: the
 * seconds worth drawing */
float drum_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span);
int model_of(uint32_t v);

/* ALGO: an engine of three algorithms of three modes each (the PERK pack's) keeps them in one parameter, K4 of
 * its ENGINE page, lockable as any: nine choices, (algorithm * 3 + mode). The ALGORITHM encoder steps the algorithm,
 * SELECT the mode (on the ENGINE page) */
#define P_ALGO 3u
static inline uint32_t algo_index(uint32_t v) { return v * 9u / 128u; }
static inline uint32_t algo_value(uint32_t idx) { return (idx * 128u + 64u) / 9u; }
int drum_has_algo(uint32_t inst);

/* an LFO's target past the twelve: the velocity (every hit of the instrument, the keys' and the steps'); the LFOs'
 * sum on it, -127 .. 127 (lfo.c), added to each hit's velocity as it starts */
#define P_VELMOD NPARAM

/* the metronome's click (seq.c), straight to the output after MASTER: no send, no effect, never recorded */
void drum_click(int accent, float level);
extern volatile int16_t drum_vmod[NINST];
/* its names for the ENGINE page, at ALGO's value v: the three algorithms, and the three modes of v's (0: none) */
int drum_algo_names(uint32_t inst, uint32_t v, const char *const **algos, const char *const **modes);
float filt_hz(uint32_t v);
