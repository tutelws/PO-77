/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's sequencer: the project (16 patterns of 16 steps, a chain of them), played by the audio interrupt
 * (seq_block, from drum_render), edited by the main loop. */
#pragma once
#include <stdint.h>
#include "drum.h"

#define NSTEP 16
#define NPAT 16
#define NROW 5                         /* Performance FX rows: colour, filters, rolls, chaos, space (0.45) */
#define NLOCK 96                       /* parameter locks per pattern */
#define MICRO_MAX 99                   /* a step's OFFSET: -99 .. +99 % of a step (to the next one's edge) */

enum { N_ON = 1u, N_MUTE = 2u, N_TIE = 4u };   /* step_t.flags (N_MUTE: no longer set; N_TIE: the note before goes on) */
typedef struct {
    uint8_t flags;
    uint8_t vel;                       /* 0: the instrument's VEL knob; 1..127 its own */
    int8_t pitch;                      /* semitones from the instrument's tune */
    int8_t micro;                      /* OFFSET: % of a step, -99 .. +99 (version 4 and before: 24ths, -11 .. 11) */
    uint8_t roll;                      /* 0/1: one hit; 2..16: that many in the step */
} step_t;

#define FX_MUTE 0x80u                  /* fxstep_t.fx: the effect (1.. in its row, 0 none) | FX_MUTE */
typedef struct {
    uint8_t fx;
    uint8_t v[4];                      /* the effect's four knobs */
} fxstep_t;

typedef struct {
    uint8_t step, inst, param, val;
} lock_t;

typedef struct {                       /* the VELOCITY screen's settings of an instrument in a pattern (kept, shown again) */
    uint8_t on;                        /* applied at least once */
    uint8_t shape, lv[3];              /* the shape, its low / mid / high velocities */
    int8_t shift;                      /* RUSHING (< 0) OR DRAGGING (> 0), % of a step */
    uint8_t human;                     /* HUMANIZE: up to this % of a step either way */
    uint8_t rsv;
    uint16_t seed;                     /* HUMANIZE's draw */
} vgset_t;

typedef struct {
    step_t n[NSTEP][NINST];
    fxstep_t fx[NSTEP][NROW];
    uint8_t nlock;
    uint8_t fx_off;                    /* the Performance FX rows turned off in this pattern (bit: row) */
    uint16_t mute;                     /* the instruments muted in this pattern (SEQ + black keys) */
    lock_t lock[NLOCK];
    vgset_t vg[NINST];
} pattern_t;

/* an LFO on an instrument's parameter: on the whole instrument (step 0xFF), or on one step of one pattern (while
 * that step's hit sounds) */
#define NLFO 24
#define LFO_ALL 0xFFu
enum { SH_SINE, SH_TRI, SH_SAWUP, SH_SAWDN, SH_SQUARE, SH_SH, SH_ENV, NSHAPE };
typedef struct {
    uint8_t on, inst, param, pat, step;
    uint8_t rate;                      /* 0..63 synced to the tempo (4 bars .. 1/32), 64..127 free (0.05 .. 20 Hz) */
    uint8_t shape, depth;              /* depth 0..127: up to the parameter's whole range either way */
} lfo_t;

typedef struct {
    uint8_t bpm;                       /* 30 .. 250 */
    uint8_t swing;                     /* 50 .. 75 (% of a pair of steps given to the first) */
    uint8_t chain_len;                 /* 1 .. 16 */
    uint8_t chain[NPAT];
    /* REC SETUP (REC held: docs/design/block-0-controls.md 0.14), kept with the project */
    uint8_t rec_q;                     /* QUANTIZE 0 .. 100 % (100: on the grid) */
    uint8_t rec_w;                     /* WINDOW 0 .. 50 % of a step: hits within it written as played */
    uint8_t rec_cnt;                   /* COUNT-IN: 0 off, 1 or 2 bars */
    uint8_t rec_click;                 /* CLICK: 0 off, 1 .. 101 its level + 1 */
    uint8_t lfo_dir[NLFO];             /* each LFO's way (ALGORITHM on its page): 0 all down from the knob, 64 both
                                        * ways (the default), 127 all up; between, smoothly */
    lfo_t lfo[NLFO];
    pattern_t pat[NPAT];
} song_t;

extern song_t song;                    /* the project's patterns (in the platform's pool section) */

/* the play state, written by the audio interrupt, read by the main loop */
typedef struct {
    volatile uint8_t playing;
    volatile uint8_t step;             /* the step playing (0..15) */
    volatile uint8_t pat;              /* the pattern playing (or shown, stopped) */
    volatile uint8_t chain_i;          /* its place in the chain */
    volatile float frac;               /* how far into the step, 0..1 */
    volatile uint32_t pass;            /* counts every start of a pattern */
} play_t;
extern play_t play;

void seq_defaults(void);
/* the musical clock (any context): steps a sample now (the swung step playing, else straight); a pair's first step in
 * samples */
float seq_step_rate(void);
float seq_swing_first(void);
/* main loop */
void seq_start(void);
/* the tempo as it plays: a followed MIDI clock's (seq_ext_bpm > 0: the app sets it), else song.bpm */
extern volatile float seq_ext_bpm;
extern volatile uint32_t seq_steps_done;   /* steps since the start (a followed clock's phase) */
static inline float seq_tempo(void) { return seq_ext_bpm > 0.0f ? seq_ext_bpm : (float)song.bpm; }   /* (inline: the
                                        * render's RAM code reaches it) */
void seq_start_at(uint32_t steps);     /* the play from that many steps in (a MIDI Continue's Song Position) */
float seq_step_pos(void);              /* steps since the start, with the playing step's fraction */
void seq_stop(void);
void seq_set_chain(const uint8_t *pats, uint32_t n);   /* takes over at the end of the playing pattern */
int seq_pattern_empty(uint32_t p);
extern int8_t seq_edit;                /* the pattern chosen to edit (SEQ + SELECT), -1: the playing one */
uint32_t seq_shown(void);              /* the pattern the keys show and edit */
extern volatile uint16_t seq_audition;  /* (pattern << 4 | step) + 1: the step played once, all it holds (the UI's ask) */
/* live recording: where a hit now lands (pattern, step), rounded to the nearest step; 1 if it rounded forward (the
 * step's own hit is then skipped once: it has just sounded) */
void seq_quantize(uint32_t *pat, uint32_t *step, int *ahead);
/* the count-in: bars of clicks before the play starts (seq_start then); 0 stops it. Left: steps still to count */
/* EXPORT (GLO): the chain played out an instrument at a time (stems), a step's gap before each */
extern volatile uint8_t seq_exp_on, seq_exp_inst;   /* on; the one being played out (0xFF: the last gap) */
uint32_t seq_export_mask(void);        /* the instruments with hits in the chain */
void seq_export(uint32_t mask);
void seq_export_stop(void);
void seq_count_in(uint32_t bars);
void seq_pfx_pos(uint32_t *pat, uint32_t *step, int *ahead);   /* a Performance FX pressed now: its step */
extern volatile uint16_t seq_count_left;
/* the metronome: the click's level while the play runs (0 none; the UI sets it: REC on and CLICK set), and during
 * a count-in */
extern volatile uint8_t seq_click_lvl, seq_count_lvl;
void seq_skip_once(uint32_t inst, uint32_t pat, uint32_t step);
/* parameter locks of a pattern */
int seq_lock_get(const pattern_t *p, uint32_t step, uint32_t inst, uint32_t param);   /* -1 none */
int seq_lock_set(pattern_t *p, uint32_t step, uint32_t inst, uint32_t param, uint32_t val);   /* 0 ok, -1 full */
void seq_locks_clear(pattern_t *p, int step, int inst);   /* -1: any */
void seq_lock_del(pattern_t *p, uint32_t step, uint32_t inst, uint32_t param);

/* LFOs (dsp/lfo.c) */
void lfo_block(uint32_t frames);       /* audio interrupt: the modulations, into drum_mod */
float lfo_rate_hz(uint32_t rate);      /* the rate as Hz at the tempo */
float lfo_wave(uint32_t shape, float ph, uint32_t seed);   /* -1 .. 1 */
extern volatile uint16_t lfo_step_on[NINST];   /* (pattern << 4 | step) + 1 of the instrument's sounding step hit */

/* audio interrupt: advance CB samples; plays the hits through drum_trigger */
void seq_block(uint32_t frames);
