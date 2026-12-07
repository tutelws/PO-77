/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's looks (docs/design/block-4-ui-screens.md, "Themes"). The screens (view/screens.c) know what is on them
 * and where; a theme knows how it looks: its colours, its pieces (the header, a knob's card, a step's cell, a
 * panel...), HOME's stage and the ENGINE page's animation. A piece a theme leaves NULL is the plain one
 * (view/base.c). Which themes a build has: build.sh PO77_THEMES (app/build/po77_themes.h); none named: all. */
#pragma once

/* a theme's id: kept on the device (the settings), the same in every build */
enum { TH_CONSTELLATION, TH_LAMPLIGHT, TH_CYBER, NTHEME_ID };

/* how the Performance FX sounding bend HOME's picture */
typedef struct {
    int pix, crush, drive, throw_, dark, outline, freeze, shuffle, feedback, roll;
    int degrade;                       /* ECHO: 0 off, 1 + its generation (how far gone: the trail coarser, hotter) */
    float sag, wob, sweep;              /* (sweep: an LP / HP sweep's travel, 0..1) */
} look_t;

/* what an ENGINE page's animation is drawn from: the instrument, its parameters, its last hit */
typedef struct {
    uint32_t inst, eng, now;
    const uint8_t *pv;                  /* its parameters now (0..127) */
    float t, v;                         /* seconds since its last hit (9: none for long), and that hit's velocity */
    int32_t x, y, w, h;                 /* the panel, in the canvas */
} anim_t;

/* a step's cell (the SEQ grid): what it holds */
enum { CELL_OFF, CELL_OFF_BEAT, CELL_ON, CELL_TIE };

typedef struct {
    uint8_t id;
    const char *name;
    /* the colours: the background, the text, rules / dim / labels (gfx.c's C_LINE, C_DIM, C_GRAY), what is chosen,
     * a hit (and the running step), REC; each knob's; each instrument's */
    uint16_t bg, fg, line, dim, gray, hi, hit, rec;
    uint16_t knob[4];
    uint16_t group[11];
    /* the pieces (NULL: the plain one) */
    void (*header)(const char *right, uint16_t rc);
    void (*status)(int32_t y);          /* PAT / BPM / swing / REC, into the canvas at y */
    void (*dots)(int32_t y);            /* the chosen instrument's steps, into the canvas at y */
    void (*card)(int32_t k, const char *name, const char *value, uint32_t bar, int locked);
    void (*foot)(int32_t y, const char *a, const char *b);
    void (*cell)(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t kind, uint16_t c);
    void (*panel)(int32_t x, int32_t y, int32_t w, int32_t h, const char *label);
    void (*meter)(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t v, uint16_t c, int sel, int lit);
    void (*dialog)(void);
    void (*row)(int32_t y, int sel, const char *a, const char *b, uint16_t bc);
    /* the effects sounding, over the header (and the line under it, when they run over: 0.46.1): one line of the
     * band, at screen row y, h high; first: the header's own line */
    void (*fxbar)(int32_t y, int32_t h, const char *text, int first);
    /* HOME: the stage, rows 30..206 (the status and the steps drawn on it by the theme); called a band at a time */
    void (*home)(const look_t *l, uint32_t now);
    void (*engine)(const anim_t *a);    /* the ENGINE / FX pages' animation, in the panel */
    /* an engine with ALGO (the PERK pack's): in the ENGINE panel, the three algorithms along its top (a chosen,
     * the ALGORITHM encoder's) and the three modes along its bottom (m chosen, SELECT's) */
    void (*algo)(int32_t x, int32_t y, int32_t w, int32_t h, const char *const *algos, uint32_t a,
                 const char *const *modes, uint32_t m);
    uint8_t cell_chosen;                /* the SEQ grid: the chosen instrument's hits in its "chosen" colour */
    uint16_t home_ms, idle_ms;          /* HOME's frame time playing / stopped (0: stopped, only on a hit) */
    float fade;                         /* the lights' fade a frame */
} theme_t;

static const theme_t *TH;               /* the theme on the screen */

/* the colours the screens use: the theme's */
#define C_BG (TH->bg)
#define C_FG (TH->fg)
#define C_ON (TH->hi)
#define C_HIT (TH->hit)
#define KNOB_RGB (TH->knob)
#define GROUP_RGB (TH->group)
