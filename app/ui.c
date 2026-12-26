/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's interface: the keys, buttons, knobs and lights (docs/design/block-0-controls.md). In the unity build
 * through app.c, after the platform: gfx.c and announce.c are in scope. The sound is dsp/drum.c, the sequencer
 * dsp/seq.c; the screens are view/ (how they look: themes/), included at the end. */
#include "fastmath.h"
#include "dsp/drum.h"
#include "dsp/seq.h"
#include "dsp/fx.h"
#include "sound/types.h"

#define INST_NAME drum_inst_name        /* the slots' names: the sound pack's (dsp/drum.h) */
static const uint8_t BLACK[NINST] = PLAT_BLACK_KEYS;
static const uint8_t WHITE[NSTEP] = PLAT_WHITE_KEYS;
#define KEY_C4 7                       /* key 7 is C4: ARP's untransposed note */
#define PG_STEP NPAGE                  /* the pages: ENGINE, ENV, FX, then STEP EDIT */

#include "view/theme.h"
static void theme_use(uint32_t id);
static uint32_t theme_step(uint32_t id, int d);
static void settings_save(void);
static const char *theme_name(uint32_t id);

/* ----------------------------------------------------------------- state --- */
enum { SCR_HOME, SCR_PAGE, SCR_SEQ, SCR_GLO, SCR_PFX, SCR_LFO, SCR_BROWSE, SCR_VEL, SCR_KITS, SCR_AUTO, SCR_EXPORT,
       SCR_MIDI };
static struct {
    uint8_t inst;                      /* the instrument chosen (lit on its black key) */
    uint8_t screen, page;
    uint8_t arp, rec, seq_mode;
    uint8_t rec_down, rec_was, rec_used;   /* REC held: since when, REC before it, turned a knob or played */
    uint32_t rec_at;
    uint8_t count_shown;               /* the count-in's beat last said */
    int8_t octave;                     /* ARP's octave, -2 .. +2 */
    int8_t semis[NINST];               /* each instrument's last note in ARP: step entry uses it */
    int8_t arp_key;                    /* the key ARP played last (-1 none) */
    int8_t sel_step;                   /* SEQ: the step being edited (-1 none) */
    int8_t hold_step;                  /* SEQ: the step key held now (-1 none), since when, and if it edited */
    uint32_t hold_at;
    uint8_t step_used;
    int8_t lk_step;                    /* a step held + ALGORITHM, the locks' eraser (0.54): the step its state is of, */
    uint8_t lk_inst, lk_prm, lk_n;     /* the instrument; the knob last turned on it (0xFF none); the locks taken off */
    uint8_t lk_off[NLOCKP][2];         /* ... while it is held (parameter, value: turned right they come back) */
    uint8_t pfx_from;                  /* the screen PERF FX SEQ was opened from */
    uint8_t lane;                      /* HOME / SEQ: the send whose lane is shown, until when */
    uint8_t rec_prm, rec_inst, rec_val, rec_pat, rec_step;   /* REC + PLAY: a knob being recorded (automation: its
                                        * lock number, P_SEND0 + j a send's; its instrument, its value, where last
                                        * written) */
    uint8_t auto_page, auto_sel, auto_from;   /* AUTOMATION: the page (AP_*); its lit lane, 0..3 (what OCT-
                                        * takes); the screen it was opened from */
    uint8_t auto_step;                 /* AUTOMATION: the step being edited (white keys choose it) */
    int8_t rec_off_step;               /* REC: the step whose hit goes as its key is let go (-1 none) */
    int8_t pfx_edit;                   /* PERF FX SEQ, no REC: the step whose effect (the chosen block's) is open */
    int8_t pfx_def;                    /* PERF FX SEQ, no REC: the effect (its key) whose DEFAULT PUNCH-IN FX SETTINGS
                                        * are open (a white key held: 0.46), -1 none */
    int8_t pfx_kdown;                  /* (... the white key down: a tap opens the step's, held its key's defaults) */
    uint8_t pfx_klong, pfx_def_dirty; /* (... the defaults changed: kept on the device as they close) */
    uint32_t pfx_kms;
    uint32_t pfx_touch;                /* (its knobs: a stroke within 600 ms is one UNDO) */
    uint32_t auto_touch;               /* AUTOMATION: the last edit (a stroke within 600 ms is one UNDO) */
    uint32_t rec_until;
    uint32_t lane_until;
    uint8_t pfx_row;                   /* PERF FX SEQ: the row SELECT chose (its steps muted on the white keys) */
    uint8_t cur;                       /* ARP in SEQ: the step a note goes to (SELECT moves it, ALGORITHM erases) */
    int8_t ent_step;                   /* ... the step the last note went to (SELECT with its key held: ties) */
    uint32_t erase_at;
    uint32_t lk_at;
    int8_t prev_sel;
    uint16_t sel_mask;                 /* SEQ: the instruments of that step being edited */
    uint32_t keys, btn;                /* held at the last input */
    uint8_t home_used, seq_used, octdn_used, octup_used, edit_used;   /* something else happened while held */
    uint32_t octdn_at;                 /* (when OCT- went down: held on PERF FX SEQ clears the block) */
    uint32_t pfx_kturn;                /* (when a held effect's knob was last turned: its knobs shown, 0.49) */
    int8_t pfx_key;                    /* EDIT held: the effect's key pressed last (-1 none) */
    uint8_t pfx_mem[16][4];            /* each effect's knobs as last set */
    uint8_t pfx_rec_pat[NPROW], pfx_rec_step[NPROW];   /* where each row last recorded */
    uint8_t pfx_rec_n[NPROW];          /* (steps written by the hold so far) */
    fxstep_t pfx_prev[NPROW];          /* (what the last one written had: back if let go in its first half) */
    uint8_t glo_page;
    uint8_t lfo_used, lfo_sel;          /* LFO held: turned a knob; the LFO page's chosen one */
    uint32_t glo_at, save_at;          /* GLO, SAVE went down */
    int8_t kit_pos;                    /* PRESET: 0 the kit as it is, 1.. the library's */
    int8_t tie_inst, tie_key;          /* REC + PLAY: a BASS note held, being recorded (its key), and where its hit
                                        * and its last tie are */
    uint8_t tie_hp, tie_hs, tie_pat, tie_step;
    uint16_t pfx_del;                  /* PERF FX SEQ: the steps whose effect goes as their key is let go (any number
                                        * at once: taps overlap when played quickly) */
    uint8_t kit_from, lfo_from;        /* (the screens under the kits' list and the LFO page) */
    uint32_t btn_at[32];               /* when each button was pressed (the hold hints) */                  /* PRESET: the screen under the kits' list */
    int8_t kit_src;                    /* the library kit the current one came from (-1 none) */
    uint32_t kit_crc;                  /* the current kit as last saved or loaded */
    uint8_t br_proj;                   /* the browser: the project chosen */
    uint32_t saved_at;
    uint8_t theme;                     /* the look: TH_CONSTELLATION, TH_LAMPLIGHT, TH_CYBER (HOME held + SELECT) */
    uint8_t pend[NPAT], pend_n;        /* SEQ held: the patterns pressed, in order */
    uint8_t prop_on, prop_p;           /* proportional editing of several instruments: where each started */
    int16_t prop_lead0;
    uint8_t prop_v0[NINST];
    char msg[2][24];
    uint32_t msg_until;
    uint8_t msg_blink;                 /* the message blinks (a knob locked: "BPM LOCKED") */
    uint8_t midi_sync;                 /* MIDI SYNC (0.52, the device's): 0 START / STOP (the clock's Start, Stop,
                                        * Continue play and stop), 1 CLOCK ONLY (its tempo alone: PLAY starts on the
                                        * clock's next beat or bar, Start / Stop only set where the beat is) */
    uint8_t midi_bar;                  /* CLOCK ONLY: PLAY waits for 0 the beat, 1 the bar */
    uint8_t midi_armed;                /* CLOCK ONLY: PLAY pressed, waiting for that beat (PLAY blinks) */
    int8_t midi_ofs;                   /* MIDI IN K4 OFFSET (0.53, the device's): ms the play runs ahead of the clock
                                        * (+) or behind it (-), -30 .. +30: for the cables' and boxes' delays */
    uint8_t redraw, redraw_page;
    uint32_t hits_seen[NINST];
    float glow[NINST];
    uint32_t hit_ms[NINST];            /* each instrument's last hit (0: none yet), and its velocity */
    float hit_v[NINST];
    uint32_t anim_at;
} ui;

static inline float vel_of(uint32_t inst) { return (float)drum_in_vel[inst] * (1.0f / 127.0f); }
static inline pattern_t *shown(void) { return &song.pat[seq_shown()]; }

/* ------------------------------------------------------------------ sound --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { drum_render(lr, n, master_q12); }
void app_panic(void) { drum_silence(); }
static void st_init(void);
static uint32_t kit_now_crc(void);
static void kit_boot_clean(void);

void app_init(void)
{
    drum_defaults();
    seq_defaults();
    fx_defaults();
    for (uint32_t i = 0; i < 16u; i++)
        for (uint32_t j = 0; j < 4u; j++)
            ui.pfx_mem[i][j] = 64;
    ui.pfx_mem[pfx_key(ROW_COLOR, PK_COLOR)][0] = 10;      /* (COLOR: TAPE) */
    ui.pfx_mem[pfx_key(ROW_COLOR, PK_COLOR)][1] = 90;      /* (... strong) */
    ui.pfx_mem[pfx_key(ROW_FILTER, PK_SWEEP)][1] = 16;     /* (SWEEP: LP CLOSE) */
    ui.pfx_mem[pfx_key(ROW_ROLL, PK_ROLL)][0] = 20;        /* (ROLL: 1/32) */
    ui.pfx_mem[pfx_key(ROW_ROLL, PK_SHUFFLE)][0] = 10;     /* (SHUFFLE: SCRAMBLE) */
    ui.pfx_mem[pfx_key(ROW_ROLL, PK_SHUFFLE)][1] = 100;    /* (... nearly every step moved) */
    ui.pfx_mem[pfx_key(ROW_ROLL, PK_STUTTER)][0] = 40;     /* (STUTTER: 1/16) */
    ui.pfx_key = -1;
    ui.kit_src = -1;
    ui.kit_crc = kit_now_crc();
    st_init();
    kit_boot_clean();
    ui.theme = TH_CYBER;               /* (0.49: the default; a build without it: its first, theme_use) */
    {                                  /* the device's settings: the theme; since 0.46 the effects' DEFAULT PUNCH-IN FX
                                        * SETTINGS after it ('F', 'D', then 16 x 4) */
        uint8_t set[4 + 2 + sizeof ui.pfx_mem];
        int n = plat_store_load(OBJ_SETTINGS, set, sizeof set);
        if (n >= 4 && set[0] == 0x69u && set[1] < NTHEME_ID)
            ui.theme = set[1];
        if (n >= 4 && set[0] == 0x69u) {   /* (0.51: OUT MONO in its third byte; 0.52: MIDI SYNC in its fourth;
                                            * before, 0: stereo, START / STOP) */
            fx_mono = set[2] & 1u;
            ui.midi_sync = set[3] & 1u;
            ui.midi_bar = set[3] >> 1 & 1u;
            ui.midi_ofs = (int8_t)(set[4] <= 60u ? (int)set[4] - 30 : 0);   /* (0.53; before, 0: 30) */
        }
        if (n == (int)sizeof set && set[0] == 0x69u && set[4] == 'F' && set[5] == 'D')
            memcpy(ui.pfx_mem, &set[6], sizeof ui.pfx_mem);
    }
    ui.arp_key = -1;
    ui.sel_step = -1;
    ui.hold_step = -1;
    ui.pfx_del = 0;
    ui.rec_off_step = -1;
    ui.pfx_edit = -1;
    ui.pfx_def = ui.pfx_kdown = -1;
    ui.tie_inst = -1;
    ui.ent_step = -1;
}

/* ------------------------------------------------------------------- text --- */
static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.msg_blink = 0;
    ui.redraw = 1;
}

static void say_int(const char *a, int32_t v, const char *unit)
{
    char t[16];
    int_text(v, t);
    if (unit)
        text_cat(t, unit);
    app_say(a, t);
}

/* ------------------------------------------------------------------- undo --- */
/* a pattern as it was before an edit: OCT- (alone) brings it back, OCT+ (alone) goes forward again */
#define NUNDO 12
typedef struct {
    uint8_t pat;
    pattern_t was;
} snap_t;
static snap_t undo_s[NUNDO] __attribute__((section(".pool"))), redo_s[NUNDO] __attribute__((section(".pool")));
static uint32_t undo_n, redo_n, undo_top;   /* undo_s is a ring: undo_top the next free */
static uint32_t take_key = 0xFFFFFFFFu;     /* the live take being recorded: a new pass of a pattern is a new take */

static void undo_push(uint32_t pat)
{
    snap_t *s = &undo_s[undo_top];
    s->pat = (uint8_t)pat;
    s->was = song.pat[pat];
    undo_top = (undo_top + 1u) % NUNDO;
    if (undo_n < NUNDO)
        undo_n++;
    redo_n = 0;
}

static void undo_do(int redo)
{
    snap_t *from, *to;
    uint32_t p;
    if (redo) {
        if (!redo_n)
            return;
        from = &redo_s[--redo_n];
        p = from->pat;
        to = &undo_s[undo_top];        /* what it is now goes back on the undo side */
        undo_top = (undo_top + 1u) % NUNDO;
        if (undo_n < NUNDO)
            undo_n++;
    } else {
        if (!undo_n)
            return;
        undo_top = (undo_top + NUNDO - 1u) % NUNDO;
        undo_n--;
        from = &undo_s[undo_top];
        p = from->pat;
        to = &redo_s[redo_n < NUNDO ? redo_n++ : NUNDO - 1u];
    }
    to->pat = (uint8_t)p;
    to->was = song.pat[p];
    song.pat[p] = from->was;
    take_key = 0xFFFFFFFFu;
    say_int(redo ? "REDO PAT" : "UNDO PAT", (int32_t)p + 1, 0);
}

#include "store.c"

/* ------------------------------------------------------------------ edits --- */
static void step_set(pattern_t *p, uint32_t s, uint32_t inst, int on)
{
    step_t *n = &p->n[s][inst];
    if (on) {
        n->flags = N_ON;
        n->vel = drum_in_vel[inst];    /* (IN VEL, baked)*/
        n->pitch = ui.semis[inst];
        n->micro = 0;
        n->roll = 0;
    } else {
        uint32_t j;
        n->flags = 0;
        seq_locks_clear(p, (int)s, (int)inst);
        for (j = s + 1u; j < NSTEP && (p->n[j][inst].flags & N_TIE); j++)   /* its ties go with it */
            p->n[j][inst].flags = 0;
    }
}

static void clear_step(uint32_t s)    /* white + OCT-: the whole step */
{
    pattern_t *p = shown();
    uint32_t i;
    undo_push(seq_shown());
    for (i = 0; i < NINST; i++)
        p->n[s][i].flags = 0;
    for (i = 0; i < NROW; i++)
        p->fx[s][i].fx = 0;
    seq_locks_clear(p, (int)s, -1);
    say_int("CLEAR STEP", (int32_t)s + 1, 0);
}

static void clear_inst(uint32_t inst)  /* black + OCT-: the instrument in this pattern */
{
    pattern_t *p = shown();
    uint32_t s;
    undo_push(seq_shown());
    for (s = 0; s < NSTEP; s++)
        p->n[s][inst].flags = 0;
    seq_locks_clear(p, -1, (int)inst);
    app_say("CLEAR", INST_NAME[inst]);
}

static const char *const PFX_ROW[NROW];

static void clear_fx(int row)          /* (0.48) EDIT + OCT-: every effect of the pattern (row < 0); OCT- held on PERF FX
                                        * SEQ: the chosen block's. Gone, not muted (UNDO brings them back) */
{
    uint32_t p = seq_shown(), s, r;
    pattern_t *pt = &song.pat[p];
    undo_push(p);
    for (s = 0; s < NSTEP; s++)
        for (r = 0; r < NPROW; r++)
            if (row < 0 || r == (uint32_t)row) {
                pt->fx[s][r].fx = 0;
                pt->fx[s][r].v[0] = pt->fx[s][r].v[1] = pt->fx[s][r].v[2] = pt->fx[s][r].v[3] = 0;
            }
    if (row < 0) {
        pt->fx_off = 0;
        say_int("CLEAR ALL FX", (int32_t)p + 1, 0);
    } else {
        pt->fx_off &= (uint8_t)~(1u << row);
        app_say(PFX_ROW[row], "CLEARED");
    }
}

static void clear_pattern(void)        /* SEQ + OCT- */
{
    uint32_t p = seq_shown(), i;
    undo_push(p);
    for (i = 0; i < sizeof(pattern_t); i++)
        ((uint8_t *)&song.pat[p])[i] = 0;
    say_int("CLEAR PAT", (int32_t)p + 1, 0);
}

static void copy_pattern(void)         /* SEQ + OCT+: into the first empty one, and there */
{
    uint32_t from = seq_shown(), to;
    char t[16], n[4];
    uint8_t c;
    for (to = 0; to < NPAT; to++)
        if (to != from && seq_pattern_empty(to))
            break;
    if (to >= NPAT)
        return;
    undo_push(to);
    song.pat[to] = song.pat[from];
    c = (uint8_t)to;
    seq_set_chain(&c, 1);
    int_text((int32_t)from + 1, t);
    text_cat(t, " > ");
    int_text((int32_t)to + 1, n);
    text_cat(t, n);
    app_say("COPIED", t);
}

/* REC SETUP: how far off the step a live hit was (-50 .. +50 % of a step), kept as played within WINDOW, else
 * pulled toward the grid by QUANTIZE (100 %: onto it) */
static int32_t rec_offset(int ahead)
{
    int32_t dv = (int32_t)((ahead ? play.frac - 1.0f : play.frac) * 100.0f + (ahead ? -0.5f : 0.5f));
    dv = clamp(dv, -50, 50);
    if (dv <= (int32_t)song.rec_w && dv >= -(int32_t)song.rec_w)
        return dv;
    return dv * (100 - (int32_t)song.rec_q) / 100;
}

static const char *const REC_CNT_NAME[3] = {"OFF", "1 BAR", "2 BARS"};

static void rec_setup_knob(uint32_t k, int32_t d, int32_t f)   /* REC held: K1 QUANTIZE, K2 WINDOW, K3 COUNT-IN,
                                                                * K4 CLICK (OFF, then its level) */
{
    ui.rec_used = 1;
    switch (k) {
    case 0:
        song.rec_q = (uint8_t)clamp(((int32_t)song.rec_q / 5 + f) * 5, 0, 100);
        say_int("QUANTIZE", song.rec_q, "%");
        break;
    case 1:
        song.rec_w = (uint8_t)clamp(((int32_t)song.rec_w / 5 + f) * 5, 0, 50);
        if (song.rec_w >= 50u)
            app_say("WINDOW", "50% ALL");
        else
            say_int("WINDOW", song.rec_w, "%");
        break;
    case 2:
        song.rec_cnt = (uint8_t)clamp((int32_t)song.rec_cnt + (d > 0 ? 1 : -1), 0, 2);
        app_say("COUNT-IN", REC_CNT_NAME[song.rec_cnt]);
        break;
    default:
        song.rec_click = (uint8_t)(song.rec_click == 0u ? (f > 0 ? 1 : 0) :   /* (OFF, then 0 .. 100 %) */
                                   clamp(((int32_t)song.rec_click - 1) / 5 * 5 + 5 * f + 1, 0, 101));
        if (song.rec_click)
            say_int("CLICK", song.rec_click - 1, "%");
        else
            app_say("CLICK", "OFF");
        break;
    }
    ui.redraw = 1;
}

static int is_black(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < NINST; i++)
        if (BLACK[i] == k)
            return 1;
    return 0;
}

/* a hit played live while REC records: onto the nearest step (a new pass of a pattern is a new take) */
static void take_mark(uint32_t pat, int next_pass)   /* the first write of a take keeps the pattern for UNDO */
{
    uint32_t key = pat << 24 | ((play.pass + (next_pass ? 1u : 0u)) & 0xFFFFFFu);
    if (key != take_key) {
        undo_push(pat);
        take_key = key;
    }
}

static void live_record_v(uint32_t inst, uint32_t vel, int32_t semis);
static void live_record(uint32_t inst) { live_record_v(inst, drum_in_vel[inst], ui.semis[inst]); }

static void live_record_v(uint32_t inst, uint32_t vel, int32_t semis)   /* (a MIDI note: its own velocity, pitch) */
{
    uint32_t pat, step;
    int ahead;
    step_t *n;
    seq_quantize(&pat, &step, &ahead);
    take_mark(pat, ahead && step == 0u);
    n = &song.pat[pat].n[step][inst];
    n->flags = N_ON;
    n->vel = (uint8_t)vel;             /* (IN VEL, baked) */
    n->pitch = (int8_t)semis;
    n->micro = (int8_t)rec_offset(ahead);
    n->roll = 0;
    if (ahead)
        seq_skip_once(inst, pat, step);
    if (drum_engine[inst] == ENG_BASS) {   /* a note: held, its ties follow it (live_ties); an older note's ties
                                        * left after it go */
        uint32_t j;
        for (j = step + 1u; j < NSTEP && (song.pat[pat].n[j][inst].flags & N_TIE); j++)
            song.pat[pat].n[j][inst].flags = 0;
        ui.tie_inst = (int8_t)inst;
        ui.tie_key = (int8_t)(ui.arp ? ui.arp_key : (int)BLACK[inst]);
        ui.tie_hp = ui.tie_pat = (uint8_t)pat;
        ui.tie_hs = ui.tie_step = (uint8_t)step;
    }
}

/* REC + PLAY, a BASS note still held: each step the play comes to (rounded, so before it sounds) becomes a tie, on
 * into the next pattern of the chain; let go, it ends. Never over its own hit (one pass of a pattern at most) */
static void live_ties(uint32_t keys)
{
    uint32_t pat, step, guard = 0;
    int ahead;
    if (ui.tie_inst < 0)
        return;
    if (!ui.rec || !play.playing || ui.tie_key < 0 || !(keys >> ui.tie_key & 1u)) {
        ui.tie_inst = -1;
        return;
    }
    seq_quantize(&pat, &step, &ahead);
    while ((ui.tie_pat != pat || ui.tie_step != step) && guard++ < 4u) {
        step_t *n;
        uint32_t tp = ui.tie_pat, ts = ui.tie_step + 1u;
        if (ts >= NSTEP) {
            ts = 0;
            tp = pat;
        }
        if (tp == ui.tie_hp && ts == ui.tie_hs) {   /* (round to its own hit: it ends there) */
            ui.tie_inst = -1;
            return;
        }
        take_mark(tp, 0);
        n = &song.pat[tp].n[ts][ui.tie_inst];
        n->flags = N_ON | N_TIE;
        n->vel = drum_in_vel[ui.tie_inst];
        n->pitch = ui.semis[ui.tie_inst];
        n->micro = 0;
        n->roll = 0;
        ui.tie_pat = (uint8_t)tp;
        ui.tie_step = (uint8_t)ts;
        ui.redraw_page = 1;
    }
}

/* ARP in SEQ with REC: step entry. A note goes to the cursor's step and the cursor moves on; the note already there,
 * played again, comes off (the cursor stays). SELECT turned while the key is still held ties the note over the steps
 * it passes (one note, held: arp_tie) */
static void arp_enter(void)
{
    pattern_t *p = shown();
    uint32_t c = ui.cur;
    step_t *n = &p->n[c][ui.inst];
    undo_push(seq_shown());            /* (its ties, if any, go back with this UNDO) */
    if ((n->flags & N_ON) && !(n->flags & N_TIE) && n->pitch == ui.semis[ui.inst]) {
        step_set(p, c, ui.inst, 0);
        ui.ent_step = -1;
        app_say("NOTE", "TAKEN OFF");
    } else {
        step_set(p, c, ui.inst, 1);
        ui.ent_step = (int8_t)c;
        ui.cur = (uint8_t)((c + 1u) % NSTEP);
    }
    ui.redraw_page = 1;
}

static int arp_entry(void)             /* ARP + REC, stopped: step entry; on the SEQ screen only (0.42.10: elsewhere
                                        * the controls it needs are not there; ARP plays notes) */
{
    return ui.arp && ui.rec && !play.playing && ui.screen == SCR_SEQ;
}

static void say_where(const char *what)    /* the tempo / the swing turned elsewhere: where they are, blinking */
{
    app_say(what, "ON GLO MIX");
    ui.msg_blink = 1;
}

static int arp_tie(int32_t d)          /* SELECT with the note's key held: its ties; 0 when it is not that */
{
    pattern_t *p = shown();
    if (!ui.rec || ui.ent_step < 0 || ui.arp_key < 0 || !(plat_keys() >> ui.arp_key & 1u))
        return 0;
    for (; d; d += d > 0 ? -1 : 1) {
        if (d > 0) {                   /* on: the cursor's step a tie (not past the pattern's end) */
            step_t *n;
            if (ui.cur == 0u || ui.cur <= (uint8_t)ui.ent_step)
                break;
            n = &p->n[ui.cur][ui.inst];
            n->flags = N_ON | N_TIE;
            n->pitch = p->n[ui.ent_step][ui.inst].pitch;
            n->vel = 0;
            n->micro = n->roll = 0;
            ui.cur = (uint8_t)((ui.cur + 1u) % NSTEP);
        } else {                       /* back: the last tie off */
            uint32_t b = (ui.cur + NSTEP - 1u) % NSTEP;
            if (!(p->n[b][ui.inst].flags & N_TIE))
                break;
            p->n[b][ui.inst].flags = 0;
            ui.cur = (uint8_t)b;
        }
    }
    ui.redraw_page = 1;
    return 1;
}

static void arp_erase(int32_t d)       /* ALGORITHM in ARP + SEQ: the eraser, the instrument's notes as it passes */
{
    pattern_t *p = shown();
    uint32_t now = plat_ms();
    if (now - ui.erase_at > 500u)      /* a new stroke: one UNDO takes it back */
        undo_push(seq_shown());
    ui.erase_at = now;
    for (; d; d += d > 0 ? -1 : 1) {
        if (d < 0)
            ui.cur = (uint8_t)((ui.cur + NSTEP - 1u) % NSTEP);
        if (p->n[ui.cur][ui.inst].flags & N_ON)
            step_set(p, ui.cur, ui.inst, 0);
        if (d > 0)
            ui.cur = (uint8_t)((ui.cur + 1u) % NSTEP);
    }
    ui.ent_step = -1;
    ui.redraw_page = 1;
}

static void play_inst(uint32_t inst)   /* a black key (or ARP's key): heard now (BASS: held while the key is),
                                        * recorded when REC records */
{
    drum_hit_held(inst, vel_of(inst), (float)ui.semis[inst]);
    if (ui.rec && play.playing)        /* REC + PLAY: live, on HOME and SEQ alike */
        live_record(inst);
}

/* --------------------------------------------------------- Performance FX --- */
/* EDIT held: the white keys are the sixteen effects, four rows of four; one per row at a time. With REC while it
 * plays, the steps passed while one is held get it (from the nearest step), replacing what they had */
static void pfx_write(uint32_t row, uint32_t pat, uint32_t step)
{
    fxstep_t *f = &song.pat[pat].fx[step][row];
    uint32_t j;
    ui.pfx_prev[row] = *f;
    if (ui.pfx_rec_n[row] < 255u)
        ui.pfx_rec_n[row]++;
    for (j = 0; j < 4u; j++)
        f->v[j] = pfx_live[row].v[j];
    f->fx = pfx_live[row].fx;          /* (FX_MUTE off: a new take unmutes) */
    ui.pfx_rec_pat[row] = (uint8_t)pat;
    ui.pfx_rec_step[row] = (uint8_t)step;
}

static void pfx_press(uint32_t k)
{
    uint32_t row = pfx_key_row(k), j;
    ui.edit_used = 1;
    ui.pfx_key = (int8_t)k;
    for (j = 0; j < 4u; j++)
        pfx_live[row].v[j] = ui.pfx_mem[k][j];
    pfx_live[row].fx = (uint8_t)pfx_key_fx(k);
    if (row != ROW_SPACE) {            /* (a tap sounds a step at least, on the steps; SPACE: as long as it is held) */
        for (j = 0; j < 4u; j++)
            pfx_tap[row].v[j] = pfx_live[row].v[j];
        pfx_tap[row].fx = pfx_live[row].fx;
    }
    if (ui.rec && play.playing) {      /* (written on the step it starts on: seq_pfx_pos) */
        uint32_t pat, step;
        int ahead;
        seq_pfx_pos(&pat, &step, &ahead);
        take_mark(pat, ahead && step == 0u);
        ui.pfx_rec_n[row] = 0;
        pfx_write(row, pat, step);
        if (row == ROW_SPACE) {        /* SPACE (0.46.3): played again over the take, the SPACE effects still to come
                                        * on this pass are muted (kept: REC + the step on PERF FX SEQ brings one
                                        * back), so the new take is not mixed with the old; held on, they are written
                                        * over anyway */
            uint32_t s2;
            for (s2 = step + 1u; s2 < NSTEP; s2++)
                if (song.pat[pat].fx[s2][ROW_SPACE].fx & 0x7Fu)
                    song.pat[pat].fx[s2][ROW_SPACE].fx |= FX_MUTE;
        }
    }
    ui.redraw = 1;
}

static void pfx_release(uint32_t k)
{
    uint32_t row = pfx_key_row(k);
    if (pfx_live[row].fx == pfx_key_fx(k) && ui.rec && play.playing && ui.pfx_rec_n[row] > 1u &&
        play.pat == ui.pfx_rec_pat[row] && play.step == ui.pfx_rec_step[row] && play.frac < 0.5f) {
        /* (0.47.2: let go in the first half of a step the hold had just reached, that step was not meant: it gets
         * back what it had; the first step of a hold stays, as a tap's) */
        song.pat[play.pat].fx[play.step][row] = ui.pfx_prev[row];
    }
    if (pfx_live[row].fx == pfx_key_fx(k))
        pfx_live[row].fx = 0;
    if (ui.pfx_key == (int)k)
        ui.pfx_key = -1;
    if (ui.pfx_def_dirty && ui.pfx_key < 0) {   /* (0.50: its knobs turned while held: its defaults, kept) */
        ui.pfx_def_dirty = 0;
        settings_save();
    }
    ui.redraw = 1;
}

static void pfx_all_off(void)
{
    uint32_t r;
    for (r = 0; r < NPROW; r++)
        pfx_live[r].fx = 0;
    ui.pfx_key = -1;
}

static void pfx_follow(void)           /* recording: each new step while held */
{
    uint32_t r;
    if (!(ui.rec && play.playing))
        return;
    for (r = 0; r < NPROW; r++)
        if (pfx_live[r].fx && (play.pat != ui.pfx_rec_pat[r] || play.step != ui.pfx_rec_step[r])) {
            take_mark(play.pat, 0);
            pfx_write(r, play.pat, play.step);
        }
}

static void pfx_knob(uint32_t k, int32_t d)
{
    uint32_t key = (uint32_t)ui.pfx_key, row = pfx_key_row(key);
    int32_t v;
    k = pfx_kmap(key, k);
    v = clamp(pfx_live[row].v[k] + d, 0, 127);
    pfx_live[row].v[k] = (uint8_t)v;
    ui.pfx_mem[key][k] = (uint8_t)v;  /* (its defaults: what it starts with next time, 0.50; a step's own knobs are
                                        * the step's, they never touch these) */
    ui.pfx_def_dirty = 1;
    ui.pfx_kturn = plat_ms();
    if (ui.rec && play.playing && pfx_live[row].fx)
        pfx_write(row, play.pat, play.step);
    ui.redraw_page = 1;
}

static const char *const PFX_ROW[NROW] = {"COLOR", "FILTER", "ROLL", "CHAOS", "SPACE"};
static const char *const PFX_NAME[16];  /* (view/base.c) */

static void pfx_step_mute(uint32_t s)  /* PERFORMANCE FX SEQ, REC: a step tapped mutes the chosen block's effect on it,
                                        * or brings it back (0.46: kept, only silent; a new take over it replaces it,
                                        * muted or not; the other blocks' stay) */
{
    fxstep_t *f = &shown()->fx[s][ui.pfx_row];
    uint32_t e = f->fx & 0x7Fu;
    if (!e)
        return;
    undo_push(seq_shown());
    f->fx ^= FX_MUTE;
    say_int(PFX_NAME[pfx_key(ui.pfx_row, e)], (int32_t)s + 1, (f->fx & FX_MUTE) ? " MUTED" : " ON");
    ui.redraw_page = 1;
}

static void pfx_step_tap(uint32_t s)   /* PERFORMANCE FX SEQ, no REC: a step tapped opens its effect (the chosen block's),
                                        * or closes it again */
{
    ui.pfx_def = -1;
    if (ui.pfx_edit == (int8_t)s)
        ui.pfx_edit = -1;
    else if (shown()->fx[s][ui.pfx_row].fx & 0x7Fu)
        ui.pfx_edit = (int8_t)s;
    else
        app_say(PFX_ROW[ui.pfx_row], "NOTHING ON THIS STEP");
    ui.redraw_page = 1;
}

static void settings_save(void)        /* the device's settings: the theme, the effects' defaults */
{
    uint8_t set[4 + 2 + sizeof ui.pfx_mem] = {0x69u, 0, 0, 0, 'F', 'D'};
    set[1] = ui.theme;
    set[2] = fx_mono;
    set[3] = (uint8_t)(ui.midi_sync | ui.midi_bar << 1);
    set[4] = (uint8_t)(ui.midi_ofs + 30);
    memcpy(&set[6], ui.pfx_mem, sizeof ui.pfx_mem);
    plat_store_save(OBJ_SETTINGS, set, sizeof set);
}

static void pfx_key_long(void)         /* PERFORMANCE FX SEQ, no REC: a white key held (0.5 s): DEFAULT PUNCH-IN FX
                                        * SETTINGS of the effect on that key (what it starts with when played live);
                                        * held again: closed */
{
    if (ui.screen != SCR_PFX || ui.pfx_kdown < 0 || ui.pfx_klong || ui.rec || (ui.btn >> B_EDIT & 1u) ||
        plat_ms() - ui.pfx_kms < 500u)
        return;
    ui.pfx_klong = 1;
    ui.pfx_edit = -1;
    ui.pfx_def = ui.pfx_def == ui.pfx_kdown ? -1 : ui.pfx_kdown;
    if (ui.pfx_def >= 0)               /* (0.49: its block opened, its name marked) */
        ui.pfx_row = (uint8_t)pfx_key_row((uint32_t)ui.pfx_def);
    ui.redraw_page = 1;
}

static void pfx_row_mute(int off)       /* PERF FX SEQ, PRESETS (0.50): the chosen group muted in this pattern, or on */
{
    pattern_t *p = shown();
    if ((uint32_t)(p->fx_off >> ui.pfx_row & 1u) == (uint32_t)(off != 0))
        return;
    undo_push(seq_shown());
    p->fx_off ^= (uint8_t)(1u << ui.pfx_row);
    app_say(PFX_ROW[ui.pfx_row], off ? "MUTED" : "ON");
    ui.redraw_page = 1;
}

static void pfx_cursor(int32_t d)      /* PERF FX SEQ, ALGORITHM (0.50): the cursor over the steps (its step's effect in
                                        * the chosen group open under it); with REC, the eraser: what it steps on in
                                        * the group is gone (a stroke one UNDO) */
{
    pattern_t *p = shown();
    int32_t s = ui.pfx_edit, n = d > 0 ? d : -d;
    uint32_t now = plat_ms();
    if (s < 0) {                       /* (first turned: where the play is, or step 1) */
        s = play.playing ? (int32_t)play.step : 0;
        n--;
        if (ui.rec && (p->fx[s][ui.pfx_row].fx & 0x7Fu)) {
            undo_push(seq_shown());
            ui.pfx_touch = now;
            p->fx[s][ui.pfx_row].fx = 0;
        }
    }
    while (n-- > 0) {
        s = (s + (d > 0 ? 1 : NSTEP - 1)) % NSTEP;
        if (ui.rec && (p->fx[s][ui.pfx_row].fx & 0x7Fu)) {
            if (now - ui.pfx_touch >= 600u)
                undo_push(seq_shown());
            ui.pfx_touch = now;
            p->fx[s][ui.pfx_row].fx = 0;
        }
    }
    ui.pfx_edit = (int8_t)s;
    ui.redraw_page = 1;
}

/* -------------------------------------------------------------------- LFO --- */
/* LFO held + a knob turned: an LFO on that parameter (on the step being edited in SEQ, else on the instrument);
 * the turn sets its depth. The LFO page lists the chosen instrument's: SELECT picks, K1-K4 rate, shape, depth,
 * target; OCT- deletes */
static int lfo_list(int *idx)          /* the chosen instrument's LFOs (the shown pattern's steps among them) */
{
    int n = 0, i;
    for (i = 0; i < NLFO; i++) {
        const lfo_t *l = &song.lfo[i];
        if (l->on && l->inst == ui.inst && (l->step == LFO_ALL || l->pat == seq_shown()))
            idx[n++] = i;
    }
    return n;
}

static void lfo_turn(uint32_t param, int32_t d)
{
    int i, free_i = -1;
    uint8_t step = ui.sel_step >= 0 ? (uint8_t)ui.sel_step : LFO_ALL;
    lfo_t *l = 0;
    for (i = 0; i < NLFO; i++) {
        lfo_t *q = &song.lfo[i];
        if (q->on && q->inst == ui.inst && q->param == param && q->step == step &&
            (step == LFO_ALL || q->pat == seq_shown()))
            l = q;
        else if (!q->on && free_i < 0)
            free_i = i;
    }
    if (!l) {
        if (free_i < 0) {
            app_say("LFO", "ALL USED");
            return;
        }
        l = &song.lfo[free_i];
        l->inst = ui.inst;
        l->param = (uint8_t)param;
        l->step = step;
        l->pat = (uint8_t)seq_shown();
        l->rate = 32;                  /* a cycle a beat */
        l->shape = SH_SINE;
        l->depth = 0;
        song.lfo_dir[free_i] = 64;     /* (both ways) */
        l->on = 1;
    }
    l->depth = (uint8_t)clamp(l->depth + d * 3, 0, 127);   /* (right: more, left: less; to 0: the LFO gone) */
    if (!l->depth) {
        l->on = 0;
        app_say("LFO", "OFF");
        ui.redraw_page = 1;
        return;
    }
    {
        uint8_t pv[NPARAM];
        pinfo_t pi;
        uint32_t j;
        for (j = 0; j < NPARAM; j++)
            pv[j] = drum_param[ui.inst][j];
        drum_pinfo(ui.inst, param, pv, &pi);
        say_int(pi.name, l->depth * 100 / 127, "% LFO");
        ui.lfo_used = 1;
    }
    ui.redraw_page = 1;
}

static void lfo_knob(uint32_t k, int32_t d, int32_t f)   /* (f: d at the knob's pace, for the depth) */
{
    int idx[NLFO], n = lfo_list(idx);
    lfo_t *l;
    if (!n)
        return;
    if (ui.lfo_sel >= n)
        ui.lfo_sel = (uint8_t)(n - 1);
    l = &song.lfo[idx[ui.lfo_sel]];
    switch (k) {
    case 0: l->rate = (uint8_t)clamp(l->rate + (l->rate < 64u ? d * 8 : d), 0, 127);
        if (l->rate < 64u)
            l->rate = (uint8_t)(l->rate / 8u * 8u);
        break;
    case 1: l->shape = (uint8_t)clamp(l->shape + (d > 0 ? 1 : -1), 0, NSHAPE - 1); break;
    case 2: l->depth = (uint8_t)clamp(l->depth + f, 0, 127); break;
    default:                           /* the target: the parameters to DRIVE, then the velocity */
        l->param = (uint8_t)(l->param == P_VELMOD ? (d > 0 ? P_VELMOD : P_FILTER + 2) :
                             d > 0 && l->param >= P_FILTER + 2 ? P_VELMOD :
                             clamp(l->param + (d > 0 ? 1 : -1), 0, P_FILTER + 2));
        break;
    }
    ui.redraw_page = 1;
}

static lfo_t lfo_gone[NLFO];            /* LFO: the ones deleted, the last on top (OCT+ brings them back) */
static uint8_t lfo_gone_dir[NLFO], lfo_gone_n;

static void lfo_delete(void)
{
    int idx[NLFO], n = lfo_list(idx);
    if (!n)
        return;
    if (ui.lfo_sel >= n)
        ui.lfo_sel = (uint8_t)(n - 1);
    if (lfo_gone_n >= NLFO) {          /* (full: the oldest forgotten) */
        uint32_t j;
        for (j = 0; j + 1u < NLFO; j++) {
            lfo_gone[j] = lfo_gone[j + 1u];
            lfo_gone_dir[j] = lfo_gone_dir[j + 1u];
        }
        lfo_gone_n--;
    }
    lfo_gone_dir[lfo_gone_n] = song.lfo_dir[idx[ui.lfo_sel]];
    lfo_gone[lfo_gone_n++] = song.lfo[idx[ui.lfo_sel]];
    song.lfo[idx[ui.lfo_sel]].on = 0;
    if (ui.lfo_sel)
        ui.lfo_sel--;
    app_say("LFO", "DELETED");
}

static void lfo_restore(void)          /* LFO page, OCT+: the last deleted back (its instrument's, chosen) */
{
    int i, idx[NLFO], n;
    if (!lfo_gone_n)
        return;
    for (i = 0; i < NLFO && song.lfo[i].on; i++)
        ;
    if (i >= NLFO) {
        app_say("LFO", "ALL USED");
        return;
    }
    song.lfo[i] = lfo_gone[--lfo_gone_n];
    song.lfo_dir[i] = lfo_gone_dir[lfo_gone_n];
    song.lfo[i].on = 1;
    ui.inst = song.lfo[i].inst;
    n = lfo_list(idx);
    while (n--)
        if (idx[n] == i)
            ui.lfo_sel = (uint8_t)n;
    app_say("LFO", "BACK");
    ui.redraw = 1;
}

/* ------------------------------------------------------------ AUTOMATION --- */
static const char *const SEND_NAME[NSEND] = {"DELAY", "REVERB", "LO-FI", "DRIVE"};

/* A black key held + EDIT: the instrument's automation in the pattern shown (recorded with REC + PLAY, or set on a held
 * step: the same locks), a page of knobs at a time (0.55): SELECT goes through ENGINE, ENV, FX, SENDS; K1-K4 are the
 * very knobs they are on that page (HOME's, for the sends), each a lane of its values on the steps. A white key
 * chooses the step (the first as it opens), a knob sets its value there. OCT- is for the lit lane (the knob last
 * turned, or ALGORITHM's: 0.55.1): tapped its value off that step, held the whole lane (UNDO, here OCT+, brings either back) */
enum { AP_ENGINE, AP_ENV, AP_FX, AP_SENDS, NAP };   /* (a page's first parameter: 4 x its number; P_SEND0 is 12) */
_Static_assert(P_SEND0 == 4 * AP_SENDS, "AUTOMATION's pages");

static int auto_list(uint8_t *prm)     /* the instrument's parameters with steps of their own, in the knobs' order */
{
    const pattern_t *p = shown();
    uint32_t used = 0, i;
    int n = 0;
    for (i = 0; i < p->nlock; i++)
        if (p->lock[i].inst == ui.inst && p->lock[i].param < NLOCKP)
            used |= 1u << p->lock[i].param;
    for (i = 0; i < NLOCKP; i++)
        if (used >> i & 1u)
            prm[n++] = (uint8_t)i;
    return n;
}

static int auto_cnt(uint32_t prm)      /* how many steps a parameter has values on */
{
    const pattern_t *p = shown();
    uint32_t i;
    int n = 0;
    for (i = 0; i < p->nlock; i++)
        n += p->lock[i].inst == ui.inst && p->lock[i].param == prm;
    return n;
}

static uint32_t auto_prm(void) { return ui.auto_page * 4u + ui.auto_sel; }   /* the lit lane's parameter */

static void auto_to_page(uint32_t pg)  /* a page: its first knob with values lit (none: K1) */
{
    uint32_t k;
    ui.auto_page = (uint8_t)pg;
    ui.auto_sel = 0;
    for (k = 0; k < 4u; k++)
        if (auto_cnt(pg * 4u + k)) {
            ui.auto_sel = (uint8_t)k;
            break;
        }
}

static void auto_open(void)
{
    if (ui.screen == SCR_AUTO) {       /* (again: back where it was opened) */
        ui.screen = ui.auto_from;
    } else {                           /* on the page it is opened from; else the first with values */
        uint8_t prm[NLOCKP];
        int n = auto_list(prm);
        auto_to_page(ui.screen == SCR_PAGE && ui.page < 3u ? ui.page : n ? prm[0] / 4u : AP_ENGINE);
        ui.auto_from = ui.screen == SCR_PAGE && ui.page == PG_STEP ? SCR_HOME : ui.screen;
        ui.screen = SCR_AUTO;
        ui.auto_step = 0;              /* (the first, playing or not: 0.54.1) */
    }
    ui.redraw = 1;
}

static int auto_base(uint32_t prm)     /* a lane's value where a step has none: the kit's */
{
    return prm >= P_SEND0 ? drum_send[ui.inst][prm - P_SEND0] : drum_param[ui.inst][prm];
}

static void auto_undo_once(void)       /* (a stroke of edits: one UNDO) */
{
    uint32_t now = plat_ms();
    if (now - ui.auto_touch >= 600u)
        undo_push(seq_shown());
    ui.auto_touch = now;
}

static int auto_val(uint32_t s, uint32_t prm)   /* a parameter on a step: its own value there, else the kit's */
{
    int v = seq_lock_get(shown(), s, ui.inst, prm);
    return v >= 0 ? v : auto_base(prm);
}

static void auto_info(uint32_t prm, pinfo_t *pi)   /* a knob's name and reading on the chosen step (what the others are
                                        * there counts: MODEL, ALGO); not the sends' */
{
    uint8_t pv[NPARAM];
    uint32_t i;
    for (i = 0; i < NPARAM; i++)
        pv[i] = (uint8_t)auto_val(ui.auto_step, i);
    drum_pinfo(ui.inst, prm, pv, pi);
}

static const char *auto_name(uint32_t prm)
{
    pinfo_t pi;
    if (prm >= P_SEND0)
        return SEND_NAME[(prm - P_SEND0) % NSEND];
    auto_info(prm, &pi);
    return pi.name;
}

static int32_t kind_turn(uint32_t kind, int32_t v, int32_t d)   /* a knob's value turned: a choice a detent each */
{
    if (kind == K_ALGO)
        return (int32_t)algo_value((uint32_t)clamp((int32_t)algo_index((uint32_t)v) + (d > 0 ? 1 : -1), 0, 8));
    if (kind == K_MODEL)
        return (int32_t[3]){0, 64, 127}[clamp(model_of((uint32_t)v) + (d > 0 ? 1 : -1), 0, 2)];
    if (kind == K_ONOFF)
        return d > 0 ? 127 : 0;
    return clamp(v + d, 0, 127);
}

static void auto_knob(uint32_t k, int32_t f)   /* K1-K4: the page's knob on the chosen step (one with no value of its
                                        * own gets one, from the kit's) */
{
    uint32_t a;
    pinfo_t pi;
    if (ui.auto_sel != k)
        ui.auto_touch = 0;             /* (another knob: an UNDO of its own) */
    ui.auto_sel = (uint8_t)k;
    a = auto_prm();
    pi.kind = K_PCT;
    if (a < P_SEND0)
        auto_info(a, &pi);
    auto_undo_once();
    if (seq_lock_set(shown(), ui.auto_step, ui.inst, a, (uint32_t)kind_turn(pi.kind, auto_val(ui.auto_step, a), f)))
        app_say("LOCKS", "FULL");
    ui.redraw_page = 1;
}

static void auto_step_del(uint32_t s)  /* OCT- tapped (the chosen step), white + OCT- (that one): the lit lane's value
                                        * off it */
{
    uint32_t a = auto_prm();
    char t[24] = "NOTHING ON STEP ", n[4];
    ui.auto_step = (uint8_t)s;
    ui.redraw_page = 1;
    int_text((int32_t)s + 1, n);
    if (seq_lock_get(shown(), s, ui.inst, a) >= 0) {
        undo_push(seq_shown());
        seq_lock_del(shown(), s, ui.inst, a);
        ui.auto_touch = 0;             /* (a turn after it: an UNDO of its own) */
        t[0] = 0;
        text_cat(t, "OFF STEP ");
    }
    text_cat(t, n);
    app_say(auto_name(a), t);
}

static void auto_delete(void)          /* OCT- held: the lit lane, every step of it */
{
    uint32_t a = auto_prm(), s;
    if (!auto_cnt(a)) {
        app_say(auto_name(a), "NO AUTOMATION");
        return;
    }
    undo_push(seq_shown());
    for (s = 0; s < NSTEP; s++)
        seq_lock_del(shown(), s, ui.inst, a);
    ui.auto_touch = 0;
    app_say(auto_name(a), "OFF ALL STEPS");
    ui.redraw_page = 1;
}

/* --------------------------------------------------- parameters on knobs --- */
static int param_now(uint32_t inst, uint32_t p)   /* the value a knob shows: the step's lock, else the kit's */
{
    if (ui.sel_step >= 0) {
        int v = seq_lock_get(shown(), (uint32_t)ui.sel_step, inst, p);
        if (v >= 0)
            return v;
    }
    return drum_param[inst][p];
}

static void lk_touch(uint32_t prm)     /* a knob turned on a held step: the first the eraser takes */
{
    if (ui.lk_step != ui.sel_step || ui.lk_inst != ui.inst) {
        ui.lk_step = ui.sel_step;
        ui.lk_inst = ui.inst;
        ui.lk_n = 0;
    }
    ui.lk_prm = (uint8_t)prm;
}

static void param_put(uint32_t inst, uint32_t p, int32_t v)
{
    v = clamp(v, 0, 127);
    if (ui.sel_step >= 0) {
        lk_touch(p);
        ui.step_used = 1;
        if (seq_lock_set(shown(), (uint32_t)ui.sel_step, inst, p, (uint32_t)v) < 0)
            app_say("LOCKS", "FULL");
    } else {
        drum_param[inst][p] = (uint8_t)v;
    }
}

/* the instruments a knob edits: the chosen one, or the step's selected ones in SEQ */
static uint32_t edit_mask(void)
{
    if (ui.sel_step >= 0 && ui.sel_mask)
        return ui.sel_mask;
    return 1u << ui.inst;
}

static uint32_t lead_inst(void)
{
    uint32_t m = edit_mask(), i;
    if (m >> ui.inst & 1u)
        return ui.inst;
    for (i = 0; i < NINST; i++)
        if (m >> i & 1u)
            return i;
    return ui.inst;
}

/* a knob turned fast goes further: the detents' pace (ms each) sets how far each one goes, for ranges (0..127, BPM,
 * sends); lists (models, shapes, patterns, kits) keep a detent each. The host's tests turn at their own pace: off
 * there unless PO77_ACCEL is set */
static int32_t fast(int role, int32_t d)
{
    static uint32_t at[NE];
    uint32_t now = plat_ms(), dt = now - at[role], per;
    int32_t n = d < 0 ? -d : d;
#ifdef PLAT_HOST
    static int on = -1;
    if (on < 0)
        on = getenv("PO77_ACCEL") != 0;
    if (!on)
        return d;
#endif
    at[role] = now;
    if (!n || dt > 150u)               /* the first detent after a rest: one step */
        return d;
    per = dt / (uint32_t)n;
    return d * (per <= 12u ? 8 : per <= 25u ? 4 : per <= 45u ? 2 : 1);
}

/* HOME / SEQ: K1-K3 the chosen instrument's sends (DELAY, REVERB, LO-FI) as a lane over the steps. Turned alone it
 * moves the whole lane: the instrument's send and every step's lock with it, each stopped at 0 / 127 (where a step's
 * meets the instrument's, the lock goes: turned to the end, the lane is flat). With a step held (not in ARP): that
 * step's own (a lock), the step kept on release. REC or not. */

static int send_at(const pattern_t *p, uint32_t s, uint32_t inst, uint32_t j)   /* a step's send: its lock, else */
{
    int v = seq_lock_get(p, s, inst, P_SEND0 + j);
    return v >= 0 ? v : drum_send[inst][j];
}

static int send_heard(const pattern_t *p, uint32_t s, uint32_t inst, uint32_t j)   /* a send as it sounds on step s: the
                                        * step's lock, else its hit's (none: the instrument's), else the last before */
{
    uint32_t k, t;
    for (k = 0; k < NSTEP; k++) {
        int v;
        t = (s + NSTEP - k) % NSTEP;
        if ((v = seq_lock_get(p, t, inst, P_SEND0 + j)) >= 0)
            return v;
        if (p->n[t][inst].flags & N_ON)
            return drum_send[inst][j];
    }
    return drum_send[inst][j];
}

#define REC_TOUCH 300u                 /* REC + PLAY: a knob turned this recently is still being recorded */
static void rec_send_write(void)       /* the knob being recorded onto the step playing (and heard now), a hit there
                                        * or not: on a step with no hit it acts on what is sounding, from there on */
{
    pattern_t *p = &song.pat[play.pat];
    uint32_t prm = ui.rec_prm, inst = ui.rec_inst;
    if (seq_lock_set(p, play.step, inst, prm, ui.rec_val))
        app_say("LOCKS", "FULL");
    drum_lock_val[inst][prm] = ui.rec_val;
    drum_lock_mask[inst] |= (uint16_t)(1u << prm);
    ui.rec_pat = play.pat;
    ui.rec_step = play.step;
}

/* REC + PLAY, no step chosen: a knob turned is recorded (automation), onto the steps the play passes while it is
 * turned; a stroke is one UNDO. v0: the value heard when the stroke starts */
static int auto_rec(void) { return ui.rec && play.playing && !ui.arp && ui.sel_step < 0; }
static int rec_stroke(uint32_t inst, uint32_t prm, int32_t v0)
{
    uint32_t now = plat_ms();
    int fresh = now >= ui.rec_until || ui.rec_prm != prm || ui.rec_inst != inst;
    if (fresh) {
        undo_push(play.pat);
        ui.rec_prm = (uint8_t)prm;
        ui.rec_inst = (uint8_t)inst;
        ui.rec_val = (uint8_t)clamp(v0, 0, 127);
    }
    ui.rec_until = now + REC_TOUCH;
    return fresh;
}

static void send_turn(uint32_t j, int32_t d)
{
    pattern_t *p = shown();
    uint32_t inst = ui.inst, s, base;
    int h = ui.hold_step;
    if (!ui.lane_until || ui.lane != j)
        ui.redraw = 1;                 /* (the lane comes over the whole screen) */
    ui.redraw_page = 1;
    ui.lane = (uint8_t)j;
    ui.lane_until = plat_ms() + 1500u;
    if (ui.sel_step >= 0 && !ui.arp)   /* SEQ: the chosen step's, held or not */
        h = ui.sel_step;
    else if (!(h >= 0 && !ui.arp && (plat_keys() >> WHITE[h] & 1u)))
        h = -1;                        /* (HOME: a step held) */
    if (h >= 0) {                      /* the step's own, for each instrument chosen on it */
        uint32_t i, mask = ui.sel_mask ? ui.sel_mask : 1u << inst, any = 0;
        int v = 0;
        ui.step_used = 1;
        lk_touch(P_SEND0 + j);
        for (i = 0; i < NINST; i++) {
            int w;
            if (!(mask >> i & 1u) || !(p->n[h][i].flags & N_ON))
                continue;
            w = clamp(send_at(p, (uint32_t)h, i, j) + d, 0, 127);
            if (w == drum_send[i][j])
                seq_lock_del(p, (uint32_t)h, i, P_SEND0 + j);
            else if (seq_lock_set(p, (uint32_t)h, i, P_SEND0 + j, (uint32_t)w))
                app_say("LOCKS", "FULL");
            if (i == inst || !any)
                v = w;
            any = 1;
        }
        if (!any) {
            app_say(SEND_NAME[j], "NO HIT ON THIS STEP");
            return;
        }
        say_int(SEND_NAME[j], v * 100 / 127, "% STEP");
        ui.redraw_page = 1;
        return;
    }
    if (ui.rec && play.playing && !ui.arp) {   /* REC + PLAY: recorded where it is turned (automation), step by step */
        rec_stroke(inst, P_SEND0 + j, send_heard(&song.pat[play.pat], play.step, inst, j));
        ui.rec_val = (uint8_t)clamp(ui.rec_val + d, 0, 127);
        rec_send_write();
        say_int(SEND_NAME[j], ui.rec_val * 100 / 127, "% REC");
        ui.redraw_page = 1;
        return;
    }
    base = (uint32_t)clamp(drum_send[inst][j] + d, 0, 127);   /* the whole lane */
    drum_send[inst][j] = (uint8_t)base;
    for (s = 0; s < NSTEP; s++) {
        int v = seq_lock_get(p, s, inst, P_SEND0 + j);
        if (v < 0)
            continue;
        v = clamp(v + d, 0, 127);
        if ((uint32_t)v == base)
            seq_lock_del(p, s, inst, P_SEND0 + j);
        else
            seq_lock_set(p, s, inst, P_SEND0 + j, (uint32_t)v);
    }
    say_int(SEND_NAME[j], (int32_t)(base * 100u / 127u), "%");
    ui.redraw_page = 1;
}

static void knob_param(uint32_t p, int32_t d)
{
    uint32_t m = edit_mask(), lead = lead_inst(), i;
    int32_t l0, l1;
    {                                  /* a choice, not a range: a detent each */
        uint8_t pv[NPARAM];
        pinfo_t pi;
        for (i = 0; i < NPARAM; i++)
            pv[i] = (uint8_t)param_now(lead, i);
        drum_pinfo(lead, p, pv, &pi);
        if (auto_rec()) {              /* REC + PLAY: recorded (automation), the chosen instrument's */
            uint32_t inst = ui.inst;
            int32_t v;
            rec_stroke(inst, p, (drum_lock_mask[inst] >> p & 1u) ? drum_lock_val[inst][p] : drum_param[inst][p]);
            v = ui.rec_val;
            ui.rec_val = (uint8_t)kind_turn(pi.kind, v, d);
            rec_send_write();
            say_int(pi.name, ui.rec_val * 100 / 127, "% REC");
            ui.redraw_page = 1;
            return;
        }
        if (pi.kind == K_MODEL || pi.kind == K_ONOFF || pi.kind == K_ALGO) {
            for (i = 0; i < NINST; i++)
                if ((m >> i & 1u) && drum_same_engine(i, lead)) {
                    int32_t v;
                    if (pi.kind == K_ALGO) {   /* ALGO: the next of the nine */
                        v = (int32_t)algo_value((uint32_t)clamp((int32_t)algo_index((uint32_t)param_now(i, p)) +
                                                                (d > 0 ? 1 : -1), 0, 8));
                    } else if (pi.kind == K_MODEL) {
                        int32_t mo = clamp(model_of((uint32_t)param_now(i, p)) + (d > 0 ? 1 : -1), 0, 2);
                        v = mo == 0 ? 0 : mo == 1 ? 64 : 127;
                    } else {
                        v = d > 0 ? 127 : 0;
                    }
                    param_put(i, p, v);
                }
            ui.redraw_page = 1;
            return;
        }
    }
    if (!ui.prop_on || ui.prop_p != p) {   /* a new gesture: where everyone starts */
        ui.prop_on = 1;
        ui.prop_p = (uint8_t)p;
        ui.prop_lead0 = (int16_t)param_now(lead, p);
        for (i = 0; i < NINST; i++)
            ui.prop_v0[i] = (uint8_t)param_now(i, p);
    }
    l0 = ui.prop_lead0;
    l1 = clamp(param_now(lead, p) + d, 0, 127);
    param_put(lead, p, l1);
    for (i = 0; i < NINST; i++) {      /* the others: the same share of what is left of their range */
        int32_t v0 = ui.prop_v0[i], v;
        if (!(m >> i & 1u) || i == lead)
            continue;
        if (l1 >= l0)
            v = l0 >= 127 ? v0 : v0 + (127 - v0) * (l1 - l0) / (127 - l0);
        else
            v = l0 <= 0 ? v0 : v0 - v0 * (l0 - l1) / l0;
        param_put(i, p, v);
    }
    ui.redraw_page = 1;
}

static int step_has_hit(void)          /* STEP EDIT: the chosen step holds one of the chosen instruments */
{
    uint32_t i;
    if (ui.sel_step < 0)
        return 0;
    for (i = 0; i < NINST; i++)
        if ((ui.sel_mask >> i & 1u) && (shown()->n[ui.sel_step][i].flags & N_ON))
            return 1;
    return 0;
}

static void knob_step(uint32_t k, int32_t d)   /* STEP EDIT: micro, roll, pitch, velocity of the selected */
{
    uint32_t m = edit_mask(), i;
    pattern_t *p = shown();
    if (ui.sel_step < 0 || !step_has_hit()) {
        app_say("STEP EDIT", "TAP A STEP WITH A HIT");
        return;
    }
    for (i = 0; i < NINST; i++) {
        step_t *n = &p->n[ui.sel_step][i];
        if (!(m >> i & 1u) || !(n->flags & N_ON))
            continue;
        switch (k) {
        case 0: n->micro = (int8_t)clamp(n->micro + d, -MICRO_MAX, MICRO_MAX); break;   /* (OFFSET, %) */
        case 1: n->roll = (uint8_t)clamp((n->roll ? n->roll : 1) + d, 1, 16); break;
        case 2: n->pitch = (int8_t)clamp(n->pitch + d, -24, 24); break;
        default: {
            int32_t v = n->vel ? n->vel : drum_in_vel[i];
            n->vel = (uint8_t)clamp(v + d, 1, 127);
        }
        }
    }
    ui.redraw_page = 1;
}

static void show_page(uint32_t page)
{
    if (page == PG_STEP) {             /* STEP EDIT (0.42.7): one instrument at a time (each has its own OFFSET, roll,
                                        * pitch, velocity: the chosen one's, or the step's first); REC goes off */
        uint32_t m = ui.sel_mask, i;
        if (!(m >> ui.inst & 1u))
            for (i = 0; i < NINST; i++)
                if (m >> i & 1u) {
                    ui.inst = (uint8_t)i;
                    break;
                }
        ui.sel_mask = (uint16_t)(1u << ui.inst);
        if (ui.rec) {
            ui.rec = 0;
            app_say("REC", "OFF: STEP EDIT");
        }
    }
    ui.screen = SCR_PAGE;
    ui.page = (uint8_t)page;
    ui.prop_on = 0;
    ui.redraw = 1;
}

/* ------------------------------------------------------------------ lights --- */
static void lights(void)
{
    static const uint8_t PAGE_BTN[NPAGE] = {B_SEL, B_ENV, B_FX};
    uint32_t bb = 0, bk = 0, dk = 0, mk = 0, i, now = plat_ms(), blink = (now / 200u) & 1u;
    const pattern_t *p = shown();
    if (ui.screen == SCR_HOME)
        bb |= 1u << B_HOME;
    else if (ui.screen == SCR_PAGE)
        bb |= ui.page == PG_STEP ? 1u << B_EDIT : 1u << PAGE_BTN[ui.page];
    else if (ui.screen == SCR_VEL)
        bb |= 1u << B_SEQ | 1u << B_EDIT | 1u << B_OCTDN | 1u << B_OCTUP;
    if (ui.arp)
        bb |= 1u << B_ARP;
    if (ui.rec && !(seq_count_left && blink))   /* (blinking while counting in) */
        bb |= 1u << B_REC;
    if (ui.screen == SCR_SEQ)          /* (SEQ lit on its screen only) */
        bb |= 1u << B_SEQ;
    if (play.playing || (ui.midi_armed && blink))   /* (blinking: waiting for the clock's beat) */
        bb |= 1u << B_PLAY | LED_PLAY_GREEN;
    bb |= ui.btn;
    if (ui.screen == SCR_PFX)
        bb |= 1u << B_EDIT;
    if (ui.screen == SCR_GLO || ui.screen == SCR_EXPORT || ui.screen == SCR_MIDI)
        bb |= 1u << B_GLO;
    if (ui.screen == SCR_LFO)
        bb |= 1u << B_LFO;
    if (ui.screen == SCR_AUTO)
        bb |= 1u << B_EDIT;
    if ((ui.btn >> B_EDIT & 1u) || ui.screen == SCR_PFX) {   /* EDIT held, PERF FX SEQ: the effects; the held bright */
        for (i = 0; i < NSTEP; i++) {
            const volatile pfx_t *a = pfx_active(pfx_key_row(i));
            if (pfx_live[pfx_key_row(i)].fx == pfx_key_fx(i))
                bk |= 1u << WHITE[i];
            else if (a->fx == pfx_key_fx(i))
                mk |= 1u << WHITE[i];
            else
                dk |= 1u << WHITE[i];
        }
        bk |= 1u << BLACK[ui.inst];
    } else if (ui.screen == SCR_AUTO) {   /* AUTOMATION: the lit lane's steps */
        for (i = 0; i < NSTEP; i++)
            if (seq_lock_get(p, i, ui.inst, auto_prm()) >= 0)
                mk |= 1u << WHITE[i];
        bk |= 1u << WHITE[ui.auto_step];
        if (play.playing && blink)
            bk |= 1u << WHITE[play.step];
        bk |= 1u << BLACK[ui.inst];
    } else if (ui.screen == SCR_PFX) { /* the chosen block's effects' steps: mid (dim when it is muted) */
        for (i = 0; i < NSTEP; i++) {
            if (!(p->fx[i][ui.pfx_row].fx & 0x7Fu))
                continue;
            if (p->fx_off >> ui.pfx_row & 1u)
                dk |= 1u << WHITE[i];
            else
                mk |= 1u << WHITE[i];
        }
        if (play.playing)
            bk |= 1u << WHITE[play.step];
        bk |= 1u << BLACK[ui.inst];
    } else if (ui.btn >> B_SEQ & 1u) {  /* SEQ held: the white keys are the patterns */
        for (i = 0; i < NPAT; i++) {
            uint32_t k = 1u << WHITE[i], j, in = 0;
            for (j = 0; j < ui.pend_n; j++)
                in |= ui.pend[j] == i;
            if (!ui.pend_n)
                for (j = 0; j < song.chain_len; j++)
                    in |= song.chain[j] == i;
            if (ui.pend_n && in)       /* the order being pressed: lit at once */
                bk |= k;
            else if (i == play.pat && (!play.playing || blink))
                bk |= k;
            else if (i == seq_shown())
                bk |= k;
            else if (in)
                mk |= k;
            else if (!seq_pattern_empty(i))
                dk |= k;
        }
    } else if (ui.arp) {               /* ARP: every key a note; the instrument stays lit */
        bk |= 1u << BLACK[ui.inst];
        if (ui.arp_key >= 0)           /* the last note: the instrument's pitch, bright */
            bk |= 1u << ui.arp_key;
    } else {
        int stepsel = ui.sel_step >= 0 && ui.screen != SCR_VEL;   /* (VELOCITY: no step chosen) */
        for (i = 0; i < NINST; i++) {  /* the instruments */
            if (stepsel) {             /* the step's: dim, the selected bright */
                if (p->n[ui.sel_step][i].flags & N_ON) {
                    if (ui.sel_mask >> i & 1u)
                        bk |= 1u << BLACK[i];
                    else
                        dk |= 1u << BLACK[i];
                }
            }                          /* (the others dark: only the chosen one is lit) */
        }
        if (!stepsel)
            bk |= 1u << BLACK[ui.inst];
        for (i = 0; i < NSTEP; i++) {   /* the chosen instrument's steps mid, any other filled step dim (a muted
                                         * instrument's: none) */
            uint32_t j;
            if ((p->n[i][ui.inst].flags & N_ON) && !(shown()->mute >> ui.inst & 1u))
                mk |= 1u << WHITE[i];
            else
                for (j = 0; j < NINST; j++)
                    if ((p->n[i][j].flags & N_ON) && !(shown()->mute >> j & 1u))
                        dk |= 1u << WHITE[i];
        }
        if (stepsel)                   /* the step being edited: bright, as the running step */
            bk |= 1u << WHITE[ui.sel_step];
        if (play.playing && seq_shown() == play.pat)
            bk |= 1u << WHITE[play.step];
    }
    bk |= ui.keys & ~mk;
    plat_lights(bb, bk, 0, dk & ~bk & ~mk, 1);
    plat_lights_mid(0, mk & ~bk);
}

/* ---------------------------------------------------------------- dialogs --- */
/* a question on the screen: OCT+ yes, OCT- no; nothing else works until it is answered (MASTER does) */
enum { DLG_NONE, DLG_SAVE, DLG_KIT_SAVE, DLG_KIT_OVER, DLG_KIT_NEW, DLG_KIT_LEAVE, DLG_KIT_LEAVE_OVER, DLG_LOAD,
       DLG_DELETE, DLG_NEW_PROJ, DLG_KIT_DEL, DLG_VEL, DLG_KIT_NEW_SAVE };
static struct {
    uint8_t id;
    int8_t arg;
    char l1[24], l2[24];
} dlg;

static void dialog(uint32_t id, const char *l1, const char *l2, int arg)
{
    dlg.id = (uint8_t)id;
    dlg.arg = (int8_t)arg;
    dlg.l1[0] = dlg.l2[0] = 0;
    text_cat(dlg.l1, l1);
    if (l2)
        text_cat(dlg.l2, l2);
    ui.redraw = 1;
}

static uint32_t kit_now_crc(void)
{
    kit_t k;
    memset(&k, 0, sizeof k);
    kit_from_now(&k);
    return crc32((const uint8_t *)&k, sizeof k);
}

static void kit_boot_clean(void)       /* (0.54) switched on: the kit of the last time is one with nothing to keep only if
                                        * it is the pack's own (ui.kit_crc as it comes), the library's or the factory's;
                                        * else its changes are still to be kept when it is left (kit_commit) */
{
    uint32_t now = kit_now_crc();
    int i;
    for (i = 0; i < (int)NKIT; i++)
        if (kits[i].used && crc32((const uint8_t *)&kits[i], sizeof kits[i]) == now) {
            ui.kit_src = (int8_t)i;
            ui.kit_crc = now;
            return;
        }
    for (i = 0; i < NFKIT; i++) {
        kit_t k;
        kit_factory(i, &k);
        if (crc32((const uint8_t *)&k, sizeof k) == now) {
            ui.kit_crc = now;
            return;
        }
    }
}

static void full_say(void) { app_say("FULL", "DELETE AT LEAST ONE KIT/SEQ PLS :3"); }

static int save_project(void)          /* into its slot; says what went wrong */
{
    int r = st_save_slot();
    if (r == -1)
        full_say();
    else if (r == -2)
        app_say("PROJECT", "TOO BIG TO SAVE");
    else if (r)
        app_say("PROJECT", "NOT SAVED");
    return r;
}

static int kit_save_new(void)
{
    int i;
    for (i = 0; i < (int)NKIT; i++)
        if (!kits[i].used) {
            kit_from_now(&kits[i]);
            if (st_save_kits()) {
                kits[i].used = 0;
                app_say("KIT", "NOT SAVED");
                return -1;
            }
            ui.kit_src = (int8_t)i;
            ui.kit_crc = kit_now_crc();
            say_int("SAVED KIT", i + 1, 0);
            return i;
        }
    full_say();
    return -1;
}

static void kit_overwrite(int i)
{
    kit_from_now(&kits[i]);
    st_save_kits();
    ui.kit_src = (int8_t)i;
    ui.kit_crc = kit_now_crc();
    say_int("SAVED KIT", i + 1, 0);
}

/* PRESET (0.42.7): the kit being worked on is the knob's middle. Right: the library, each kit heard as it is reached
 * (at once, nothing asked); back to the middle: the working kit as it was. Left of the middle: a new kit (this one
 * kept first, if wished). Anything else done on a library kit (a button, a key, a knob) keeps it: it is the working
 * kit now, and the one left, if it had changes not kept, goes into the library as a new kit (nothing lost) */
static kit_t kit_before;
static int8_t kit_before_src;
static uint32_t kit_before_crc;

static void kit_go(int pos)            /* PRESET: the kit at pos (0: the working kit, as it was before browsing) */
{
    char t[16];
    if (ui.kit_pos == 0 && pos != 0) { /* (leaving the middle: the working kit kept aside, and what it came from) */
        memset(&kit_before, 0, sizeof kit_before);
        kit_from_now(&kit_before);
        kit_before_src = ui.kit_src;
        kit_before_crc = ui.kit_crc;
    }
    if (pos == 0) {
        kit_to_now(&kit_before);
        ui.kit_src = kit_before_src;
        ui.kit_crc = kit_before_crc;
        app_say("KIT", "AS IT WAS");
    } else {
        int i = kit_nth(pos - 1), f = pos - 1 - kit_count();
        if (i < 0 && f < NFKIT) {      /* past the library: the factory's (0.54): a save of it is a new kit */
            kit_t k;
            kit_factory(f, &k);
            kit_to_now(&k);
            ui.kit_src = -1;
            ui.kit_crc = kit_now_crc();
            app_say("KIT", FKIT[f].name);
            ui.kit_pos = (int8_t)pos;
            ui.redraw_page = 1;
            return;
        }
        if (i < 0)
            return;
        kit_to_now(&kits[i]);
        ui.kit_src = (int8_t)i;        /* (from now on that kit is the one a save would go back to) */
        ui.kit_crc = kit_now_crc();
        t[0] = 0;
        int_text(i + 1, t);
        app_say("KIT", t);
    }
    ui.kit_pos = (int8_t)pos;
    ui.redraw_page = 1;
}

static void kit_commit(void)           /* browsing ends where it is: that kit is the working one now; the list goes */
{
    if (ui.screen == SCR_KITS) {
        ui.screen = ui.kit_from;
        ui.redraw = 1;
    }
    if (!ui.kit_pos)
        return;
    ui.kit_pos = 0;
    if (crc32((const uint8_t *)&kit_before, sizeof kit_before) != kit_before_crc) {   /* the working kit left:
                                        * its changes not kept yet, into the library */
        int i;
        for (i = 0; i < (int)NKIT && kits[i].used; i++)
            ;
        if (i < (int)NKIT) {
            kits[i] = kit_before;
            if (!st_save_kits())
                say_int("CHANGES KEPT: KIT", i + 1, 0);
            else
                kits[i].used = 0;
        } else {
            app_say("LIBRARY FULL", "THE CHANGES ARE GONE");
        }
    }
}

static void preset_turn(int32_t d)     /* PRESET: the kits' list over the screen: right the library (each heard as it
                                        * is reached), left of the middle: a new kit */
{
    int32_t pos = clamp(ui.kit_pos + d, -1, kit_count() + NFKIT);
    if (ui.screen != SCR_KITS) {
        ui.kit_from = ui.screen;
        ui.screen = SCR_KITS;
        ui.redraw = 1;
    }
    ui.redraw_page = 1;
    if (ui.kit_pos == 0 && pos < 0) {
        dialog(DLG_KIT_NEW, "NEW KIT?", "AN EMPTY KIT", 0);
        return;
    }
    if (pos < 0)
        pos = 0;
    if (pos != ui.kit_pos)
        kit_go((int)pos);
}

static void new_project(void)
{
    uint32_t i;
    uint8_t top = proj_id;
    if (save_project())                /* the project left is kept first */
        return;
    for (i = 0; i < NSLOT; i++)
        if (slot_head[i].kind != SK_NONE && slot_head[i].proj > top)
            top = slot_head[i].proj;
    proj_id = (uint8_t)(top + 1u);
    seq_stop();
    {                                  /* a new project keeps the sound, not the patterns */
        uint8_t keep[NINST][NPARAM];
        memcpy(keep, (const void *)drum_param, sizeof keep);
        seq_defaults();
        memcpy((void *)drum_param, keep, sizeof keep);
    }
    say_int("NEW PROJECT", proj_id + 1, 0);
}

#include "vel.c"

static void dialog_answer(int yes)
{
    uint32_t id = dlg.id;
    int arg = dlg.arg;
    dlg.id = DLG_NONE;
    ui.redraw = 1;
    switch (id) {
    case DLG_VEL:
        vg_answer(yes, arg);
        break;
    case DLG_SAVE:
        if (yes && save_project() == 0)
            say_int("SAVED PROJECT", proj_id + 1, 0);
        break;
    case DLG_KIT_SAVE:
        if (yes) {
            if (ui.kit_src >= 0) {
                char t[24] = "OVERWRITE KIT ", n[4];
                int_text(ui.kit_src + 1, n);
                text_cat(t, n);
                text_cat(t, "?");
                dialog(DLG_KIT_OVER, t, "NO: SAVE A NEW ONE", 0);
            } else {
                kit_save_new();
            }
        }
        break;
    case DLG_KIT_OVER:
        if (yes)
            kit_overwrite(ui.kit_src);
        else
            kit_save_new();
        break;
    case DLG_KIT_NEW:                  /* a new kit: this one kept first? */
        if (yes) {
            char t[24] = "TO THE LIBRARY", n[4];
            if (ui.kit_src >= 0) {
                t[0] = 0;
                text_cat(t, "OVER KIT ");
                int_text(ui.kit_src + 1, n);
                text_cat(t, n);
            }
            dialog(DLG_KIT_NEW_SAVE, "SAVE THIS KIT FIRST?", t, 0);
            return;
        }
        break;
    case DLG_KIT_NEW_SAVE:
        if (yes) {
            if (ui.kit_src >= 0)
                kit_overwrite(ui.kit_src);
            else if (kit_save_new() < 0)
                break;                 /* (the library full: no new kit, nothing lost) */
        }
        drum_defaults();
        fx_inst_defaults();            /* (0.54: its sends, level and pan too, not the last kit's) */
        ui.kit_src = -1;
        ui.kit_crc = kit_now_crc();
        app_say("NEW KIT", "");
        break;
    case DLG_KIT_LEAVE:
        if (yes) {
            if (ui.kit_src >= 0) {
                char t[24] = "OVERWRITE KIT ", n[4];
                int_text(ui.kit_src + 1, n);
                text_cat(t, n);
                text_cat(t, "?");
                dialog(DLG_KIT_LEAVE_OVER, t, "NO: SAVE A NEW ONE", arg);
                return;
            }
            if (kit_save_new() < 0)
                return;
        }
        ui.kit_crc = kit_now_crc();
        kit_go(arg);
        break;
    case DLG_KIT_LEAVE_OVER:
        if (yes)
            kit_overwrite(ui.kit_src);
        else if (kit_save_new() < 0)
            return;
        kit_go(arg);
        break;
    case DLG_LOAD:
        if (yes) {
            if (save_project())        /* the project left is kept first */
                break;
            if (st_load_slot(arg) == 0) {
                ui.kit_src = -1;
                ui.kit_crc = kit_now_crc();
                say_int("LOADED PROJECT", proj_id + 1, 0);
                ui.screen = SCR_HOME;
            } else {
                app_say("LOAD", "FAILED");
            }
        }
        break;
    case DLG_DELETE:
        if (yes) {
            st_delete_slot(arg);
            app_say("DELETED", "");
        }
        break;
    case DLG_NEW_PROJ:
        if (yes) {
            new_project();
            ui.screen = SCR_HOME;
        }
        break;
    case DLG_KIT_DEL:
        if (yes && arg >= 0) {
            kits[arg].used = 0;
            st_save_kits();
            app_say("KIT", "DELETED");
        }
        break;
    }
}

/* ---------------------------------------------------------------- browser --- */
/* GLO held: the projects (SELECT); OCT+ loads one (or starts a new one), OCT- deletes one */
static int br_projects(uint8_t *ids)   /* the one worked on, then the saved ones */
{
    int n = 0, i;
    ids[n++] = proj_id;
    for (i = 0; i < (int)NSLOT; i++)
        if (slot_head[i].kind == SK_PROJ && slot_head[i].proj != proj_id)
            ids[n++] = slot_head[i].proj;
    return n;                          /* (then NEW PROJECT) */
}

static void browse_oct(int up)
{
    uint8_t ids[NSLOT + 1];
    int np = br_projects(ids), sl;
    char t[24], n[4];
    if (ui.br_proj >= np) {            /* NEW PROJECT */
        if (up)
            dialog(DLG_NEW_PROJ, "NEW PROJECT?", "THIS ONE IS SAVED FIRST", 0);
        return;
    }
    if (up && ids[ui.br_proj] == proj_id) {   /* the one worked on: nothing to load */
        app_say("PROJECT", "ALREADY HERE");
        return;
    }
    sl = slot_of(ids[ui.br_proj]);
    if (sl < 0) {
        app_say("PROJECT", "NOT SAVED YET");
        return;
    }
    t[0] = 0;
    text_cat(t, up ? "LOAD PROJECT " : "DELETE PROJECT ");
    int_text(ids[ui.br_proj] + 1, n);
    text_cat(t, n);
    text_cat(t, "?");
    dialog(up ? DLG_LOAD : DLG_DELETE, t, up ? "THIS ONE IS SAVED FIRST" : "IT CANNOT BE UNDONE", sl);
}

/* ------------------------------------------------------------------ input --- */
static void step_pick_all(uint32_t s)  /* SEQ: the step's instruments, all chosen (black keys take some off) */
{
    const pattern_t *p = shown();
    uint32_t i, m = 0;
    for (i = 0; i < NINST; i++)
        if (p->n[s][i].flags & N_ON)
            m |= 1u << i;
    ui.sel_mask = (uint16_t)(m ? m : 1u << ui.inst);
}

static int on_step_edit(void) { return ui.screen == SCR_PAGE && ui.page == PG_STEP; }

/* ALGORITHM on HOME and the instrument's pages (not STEP EDIT): which instrument the chosen slot holds, any of
 * them (sound/types.h), the same in several if wished (the names then numbered). The one it leaves, if its knobs
 * were turned, comes back as it was when the slot goes back to it (drum_switch_type) */
static int on_inst_pick(void) { return ui.screen == SCR_HOME || (ui.screen == SCR_PAGE && ui.page != PG_STEP); }
static void inst_turn(int32_t d)
{
    uint32_t i = ui.inst;
    int32_t t = clamp((int32_t)drum_type[i] + d, 0, (int32_t)NTYPE - 1);
    if ((uint32_t)t == drum_type[i])
        return;
    drum_switch_type(i, (uint32_t)t);
    app_say("INSTRUMENT", INST_NAME[i]);
    ui.redraw = 1;
}

/* A step held (or STEP EDIT's) + ALGORITHM: the locks' eraser (0.54), as it is the eraser in ARP and on PERF FX SEQ.
 * Left, a detent: a lock of the chosen instrument's comes off that step (it plays its knob again there): the knob last
 * turned on the step first, then the shown page's four (HOME, SEQ: the sends), then the rest in the knobs' order; the
 * hit, its velocity, pitch and roll stay. Right: what was taken off while the step is held comes back. A stroke is one
 * UNDO */
static void lock_say(uint32_t prm, const char *what)
{
    char t[24], n[4];
    const pattern_t *p = shown();
    uint32_t i, c = 0;
    pinfo_t pi;
    for (i = 0; i < p->nlock; i++)
        c += p->lock[i].step == (uint8_t)ui.sel_step && p->lock[i].inst == ui.inst;
    t[0] = 0;
    text_cat(t, what);
    text_cat(t, "   LOCKS: ");
    int_text((int32_t)c, n);
    text_cat(t, n);
    if (prm < NPARAM)
        drum_pinfo(ui.inst, prm, (const uint8_t *)drum_param[ui.inst], &pi);
    app_say(prm < NPARAM ? pi.name : SEND_NAME[prm - P_SEND0], t);
}

static int lock_next(void)             /* the lock the eraser takes now, -1 none */
{
    const pattern_t *p = shown();
    uint32_t s = (uint32_t)ui.sel_step, k, a;
    if (ui.lk_prm < NLOCKP && seq_lock_get(p, s, ui.inst, ui.lk_prm) >= 0)
        return ui.lk_prm;
    a = ui.screen == SCR_PAGE && ui.page < 3u ? ui.page * 4u : P_SEND0;
    for (k = 0; k < 4u; k++)
        if (seq_lock_get(p, s, ui.inst, a + k) >= 0)
            return (int)(a + k);
    for (k = 0; k < NLOCKP; k++)
        if (seq_lock_get(p, s, ui.inst, k) >= 0)
            return (int)k;
    return -1;
}

static void lock_erase(int32_t d)
{
    pattern_t *p = shown();
    uint32_t s = (uint32_t)ui.sel_step, now = plat_ms();
    int prm;
    ui.step_used = 1;
    if (ui.lk_step != ui.sel_step || ui.lk_inst != ui.inst) {
        ui.lk_step = ui.sel_step;
        ui.lk_inst = ui.inst;
        ui.lk_prm = 0xFFu;
        ui.lk_n = 0;
    }
    prm = d < 0 ? lock_next() : ui.lk_n ? ui.lk_off[ui.lk_n - 1u][0] : -1;
    if (prm < 0) {
        if (d < 0 && now - ui.lk_at >= 600u)   /* (not over the last one's name, the knob still turning) */
            app_say(INST_NAME[ui.inst], "NO LOCKS ON THIS STEP");
        return;
    }
    if (now - ui.lk_at >= 600u)
        undo_push(seq_shown());
    ui.lk_at = now;
    for (; d < 0 && (prm = lock_next()) >= 0; d++) {
        if (ui.lk_n < NLOCKP) {
            ui.lk_off[ui.lk_n][0] = (uint8_t)prm;
            ui.lk_off[ui.lk_n++][1] = (uint8_t)seq_lock_get(p, s, ui.inst, (uint32_t)prm);
        }
        seq_lock_del(p, s, ui.inst, (uint32_t)prm);
        lock_say((uint32_t)prm, "OFF");
    }
    for (; d > 0 && ui.lk_n; d--) {
        ui.lk_n--;
        prm = ui.lk_off[ui.lk_n][0];
        if (seq_lock_get(p, s, ui.inst, (uint32_t)prm) < 0)   /* (one set anew meanwhile stays) */
            seq_lock_set(p, s, ui.inst, (uint32_t)prm, ui.lk_off[ui.lk_n][1]);
        lock_say((uint32_t)prm, "BACK");
    }
    ui.prop_on = 0;
    ui.redraw_page = 1;
}

/* SELECT and ALGORITHM are the tempo and the swing unless either has another job here: then neither is (they go
 * together). With REC, never */

static void seq_unpick(void)           /* SEQ tapped in SEQ mode: no step chosen, no instruments: knobs on the whole */
{
    ui.sel_step = ui.hold_step = -1;
    ui.sel_mask = 0;
    if (ui.page == PG_STEP)
        ui.page = PG_ENGINE;
    if (ui.screen == SCR_PAGE && ui.page == PG_ENGINE)
        ui.screen = SCR_SEQ;
    ui.redraw = 1;
}

static void black_key(uint32_t i)
{
    if (ui.btn >> B_SEQ & 1u) {        /* SEQ + black (each held, any number): mute / unmute the instrument */
        shown()->mute ^= (uint16_t)(1u << i);
        ui.seq_used = 1;
        app_say(INST_NAME[i], (shown()->mute >> i & 1u) ? "MUTED" : "ON");
        return;
    }
    if (ui.btn >> B_OCTDN & 1u) {      /* black + OCT-: clear it from the pattern (it still sounds) */
        drum_hit(i, vel_of(i), (float)ui.semis[i]);
        clear_inst(i);
        ui.octdn_used = 1;
        return;
    }
    if (ui.sel_step >= 0 && on_step_edit()) {   /* STEP EDIT: the instrument edited, one at a time (one not on the
                                                 * step: nothing chosen) */
        ui.step_used = 1;
        if (shown()->n[ui.sel_step][i].flags & N_ON) {
            ui.sel_mask = (uint16_t)(1u << i);
            ui.inst = (uint8_t)i;
            ui.redraw = 1;
        }
        return;
    }
    if (ui.sel_step >= 0) {            /* a step chosen (held): its instruments, tapped in turn */
        ui.step_used = 1;
        if (shown()->n[ui.sel_step][i].flags & N_ON) {
            ui.sel_mask ^= (uint16_t)(1u << i);
            if (!ui.sel_mask)
                ui.sel_mask = (uint16_t)(1u << i);
            ui.prop_on = 0;
            ui.redraw = 1;
        }
        return;
    }
    if (ui.inst != i) {                /* another instrument: chosen, silently (0.42.9); played from its second press.
                                        * HOME (the play mode): played at once */
        ui.inst = (uint8_t)i;
        ui.prop_on = 0;
        ui.redraw = 1;
        if (ui.screen != SCR_HOME)
            return;
    }
    play_inst(i);
}

static int lfo_ok(void)                /* LFO held + a knob: an LFO on it (only on a page of the instrument's parameters) */
{
    return ui.screen == SCR_PAGE && ui.page != PG_STEP;
}

static int lfo_vel_ok(void)            /* LFO held + SELECT: an LFO on the velocity (wherever SELECT is the velocity) */
{
    return lfo_ok() || ui.screen == SCR_HOME || ui.screen == SCR_SEQ || ui.screen == SCR_LFO;
}

static void listen_step(uint32_t pat, uint32_t s)   /* a white key without REC: the step heard, nothing changed */
{
    seq_audition = (uint16_t)((pat << 4 | s) + 1u);
}

static void white_key(uint32_t s)
{
    if ((ui.btn >> B_EDIT & 1u) ||     /* EDIT held: an effect; PERF FX SEQ (0.50): the white keys are the effects */
        (ui.screen == SCR_PFX && !(ui.btn >> B_SEQ & 1u) && !(ui.btn >> B_OCTDN & 1u))) {
        pfx_press(s);
        return;
    }
    if (ui.screen == SCR_AUTO && !(ui.btn >> B_SEQ & 1u)) {   /* AUTOMATION: the step to edit; with OCT- its value off */
        if (ui.btn >> B_OCTDN & 1u) {
            auto_step_del(s);
            ui.octdn_used = 1;
        } else {
            ui.auto_step = (uint8_t)s;
            ui.redraw_page = 1;
        }
        return;
    }
    if (ui.screen == SCR_VEL && !(ui.btn >> B_OCTDN & 1u) && !(ui.btn >> B_SEQ & 1u)) {
        ui.step_used = 0;              /* HUMANIZE: the step heard as it now is (held + EDIT: its STEP EDIT); PERF FX
                                        * SEQ: the step's effect, opened or deleted (no STEP EDIT from there: 0.42.12) */
        if (ui.screen == SCR_VEL) {
            ui.hold_step = (int8_t)s;
            ui.sel_step = (int8_t)s;
            step_pick_all(s);
        }
        if (ui.screen == SCR_VEL)
            listen_step(vg.pat, s);
        else if (ui.rec)               /* PERF FX SEQ: with REC its effect muted or back (as the key is let go) */
            ui.pfx_del |= (uint16_t)(1u << s);
        else {                         /* without: as it is let go, a tap opens the step's effect; held, the key's
                                        * effect's defaults (pfx_key_long) */
            ui.pfx_kdown = (int8_t)s;
            ui.pfx_kms = plat_ms();
            ui.pfx_klong = 0;
        }
        ui.redraw_page = 1;
        return;
    }
    if (ui.btn >> B_SEQ & 1u) {        /* SEQ held: the chain */
        if (ui.pend_n < NPAT)
            ui.pend[ui.pend_n++] = (uint8_t)s;
        ui.seq_used = 1;
        return;
    }
    if (ui.btn >> B_OCTDN & 1u) {      /* white + OCT-: clear the step */
        clear_step(s);
        ui.octdn_used = 1;
        return;
    }
    ui.hold_step = (int8_t)s;          /* held: chosen, with its instruments (the knobs lock it, EDIT opens its STEP
                                        * EDIT); with REC, first the current instrument put there or taken off, at once */
    ui.hold_at = plat_ms();
    ui.step_used = 0;
    ui.sel_step = (int8_t)s;
    ui.lk_step = -1;                   /* (the eraser: afresh) */
    if (ui.rec) {                      /* put there at once (heard); taken off as the key is let go, unless it was used
                                        * meanwhile (EDIT: its STEP EDIT; a knob: a lock) (0.42.7: it was gone at once) */
        pattern_t *p = shown();
        int on = !(p->n[s][ui.inst].flags & N_ON);
        if (on) {
            undo_push(seq_shown());
            step_set(p, s, ui.inst, 1);
            drum_hit(ui.inst, vel_of(ui.inst), (float)ui.semis[ui.inst]);
        } else {
            ui.rec_off_step = (int8_t)s;
        }
    }
    step_pick_all(s);
    ui.redraw = 1;
    if (!ui.rec)
        listen_step(seq_shown(), s);
}

static void home_step_up(uint32_t s)   /* a step let go (HOME and SEQ alike): no longer chosen (STEP EDIT keeps
                                        * it); REC's change was made as it was pressed */
{
    if (ui.pfx_del >> s & 1u) {        /* (PERF FX SEQ: tapped, no EDIT meanwhile; another key down meanwhile too) */
        ui.pfx_del &= (uint16_t)~(1u << s);
        if (!ui.step_used && ui.screen == SCR_PFX)
            pfx_step_mute(s);
    }
    if (ui.pfx_kdown == (int8_t)s) {   /* (PERF FX SEQ, no REC: tapped, not held) */
        ui.pfx_kdown = -1;
        if (!ui.pfx_klong && !ui.step_used && ui.screen == SCR_PFX && !(ui.btn >> B_EDIT & 1u))
            pfx_step_tap(s);
    }
    if (ui.rec_off_step == (int8_t)s) {   /* (REC: the hit off, now, if the key was only tapped) */
        ui.rec_off_step = -1;
        if (!ui.step_used && ui.rec && (shown()->n[s][ui.inst].flags & N_ON)) {
            undo_push(seq_shown());
            step_set(shown(), s, ui.inst, 0);
            ui.redraw = 1;
        }
    }
    if (ui.hold_step != (int8_t)s)
        return;
    ui.hold_step = -1;
    if (!on_step_edit()) {
        ui.sel_step = -1;
        ui.sel_mask = 0;
    }
    ui.redraw = 1;
}

/* ---------------------------------------------------------- MIDI in (0.47) --- */
/* Whatever comes in, on any port (the TRS jack, USB), sorted by what it is, no menu: a clock is followed
 * (its tempo, Start, Stop, Continue from the Song Position), notes are played (a keyboard or pads). The two can come
 * together on one cable (merged). The clock: its tempo from the clocks' own times (plat_midi_in_t24, smoothed over
 * ~a beat), the play kept on its phase (6 clocks a step: a little faster or slower, never a jump); gone for 0.6 s,
 * the play goes on at its last tempo (kept as the song's). Notes: C2 .. B3 the General MIDI drums onto the slots
 * (36 BD, 35 8B, 38 / 40 SD, 39 CP, 41 .. 50 the toms, their pitches, 42 / 44 CH, 46 OH, 49 .. 59 CY, 37 LF,
 * 54 / 56 / 58 RS), C4 up the slot BS's notes (60: its pitch as set); ARP on: every note the chosen instrument's,
 * 60 its pitch. With REC while it plays, recorded as the black keys are (their velocity, their pitch) */
static struct {
    uint32_t t, ms;                    /* the last clock: its time (ticks24), plat_ms */
    float iv;                          /* the clocks' interval, smoothed (ticks24) */
    uint32_t n;                        /* clocks since the Start (the phase) */
    uint16_t spp;                      /* the Song Position (steps) */
    float bpm;                         /* the clock's own tempo (without the phase's nudge) */
    uint8_t have, run, start_due;
    uint8_t zero_due;                  /* CLOCK ONLY: a Start / Continue: the beat counted from the next clock */
    uint8_t own;                       /* CLOCK ONLY: the play started on the clock's beat (kept on its phase) */
    uint32_t tick, tick0;              /* every clock counted; the one the play started on */
    uint8_t note[128];                 /* a note held: its slot + 1 (released as it goes) */
} mc;

static int midi_drum(uint32_t note, int32_t *semis)   /* a General MIDI drum note: the slot (-1: none) */
{
    static const int8_t TOM[10] = {-5, 0, -3, 0, 0, 0, 2, 4, 0, 7};   /* 41 .. 50: the toms' pitches */
    *semis = 0;
    if (note == 36u) return 0;
    if (note == 35u) return 1;
    if (note == 41u || note == 43u || note == 45u || note == 47u || note == 48u || note == 50u) {
        *semis = TOM[note - 41u];
        return 2;
    }
    if (note == 39u) return 3;
    if (note == 38u || note == 40u) return 4;
    if (note == 42u || note == 44u) return 5;
    if (note == 46u) return 6;
    if (note == 49u || note == 51u || note == 52u || note == 53u || note == 55u || note == 57u || note == 59u)
        return 7;
    if (note == 37u) return 8;
    if (note == 54u || note == 56u || note == 58u) return 9;
    return -1;
}

static void midi_note(uint32_t note, uint32_t vel)   /* vel 0: off */
{
    int32_t semis = 0;
    int inst;
    note &= 127u;
    if (!vel) {
        if (mc.note[note]) {
            drum_release(mc.note[note] - 1u);
            mc.note[note] = 0;
        }
        return;
    }
    if (ui.arp) {                      /* ARP: the chosen instrument, chromatic */
        inst = (int)ui.inst;
        semis = (int32_t)note - 60;
    } else if (note >= 60u) {          /* C4 up: BASS's notes */
        inst = 10;
        semis = (int32_t)note - 60;
    } else {
        inst = midi_drum(note, &semis);
        if (inst < 0)
            return;
    }
    semis += ui.semis[inst];
    semis = semis < -48 ? -48 : semis > 48 ? 48 : semis;
    mc.note[note] = (uint8_t)(inst + 1);
    drum_hit_held((uint32_t)inst, (float)vel * (1.0f / 127.0f), (float)semis);
    if (ui.rec && play.playing)
        live_record_v((uint32_t)inst, vel, semis);
}

#ifdef PLAT_HOST                        /* (the host's ticks are the computer's; its scripts run on plat_ms) */
#define MIDI_NOW24() (plat_ms() * 24000u)
#define MIDI_IN24() (plat_ms() * 24000u)
#else
#define MIDI_NOW24() plat_ticks24()
#define MIDI_IN24() plat_midi_in_t24()
#endif

static void midi_clock(uint32_t t)
{
    uint32_t now = MIDI_NOW24();
    float bpm, err, pos, want;
    if (mc.have) {
        float dt = (float)(t - mc.t);
        if (dt > 2000.0f && dt < 24.0e6f * 0.4f)   /* (a clock 0.08 .. 400 ms after the last: 6 .. 30000 bpm) */
            mc.iv = mc.iv > 0.0f && fm_fabsf(dt - mc.iv) < mc.iv * 0.5f ? mc.iv + (dt - mc.iv) * 0.06f
                                                                       : (mc.iv > 0.0f ? mc.iv + (dt - mc.iv) * 0.3f : dt);
    }
    mc.t = t;
    mc.ms = plat_ms();
    if (!mc.have && ui.screen == SCR_MIDI)
        ui.redraw_page = 1;            /* (MIDI's page: the clock come) */
    mc.have = 1;
    mc.tick++;
    if (mc.start_due) {                /* (a Start: the play from this clock, the first of its first step) */
        mc.start_due = 0;
        seq_start_at(mc.spp);
        mc.n = 0;
    } else if (mc.zero_due) {          /* (CLOCK ONLY: a Start's beat, the play left alone) */
        mc.zero_due = 0;
        mc.n = 0;
    } else {
        mc.n++;
    }
    if (ui.midi_armed) {                    /* CLOCK ONLY: PLAY waiting: on the beat (or the bar) the clock counts */
        uint32_t q = ui.midi_bar ? 96u : 24u;
        if ((mc.n + (uint32_t)mc.spp * 6u) % q == 0u) {
            ui.midi_armed = 0;
            mc.own = 1;
            mc.tick0 = mc.tick;
            seq_start();
            ui.redraw = 1;
        }
    }
    if (mc.iv <= 0.0f)
        return;
    bpm = mc.bpm = 6.0e7f / mc.iv;     /* (24 a beat, 24e6 ticks a second) */
    if (play.playing && (mc.run || mc.own)) {   /* the phase: where the clock says the play is, against where it is */
        float late = (float)(now - t) / mc.iv    /* (clocks since this one came in; OFFSET's ms in clocks) */
                     + (float)ui.midi_ofs * 24000.0f / mc.iv;
        want = mc.own ? ((float)(mc.tick - mc.tick0) + late) / 6.0f   /* (CLOCK ONLY: from the beat it started on) */
                      : ((float)mc.n + late) / 6.0f + (float)mc.spp;
        pos = seq_step_pos();
        err = want - pos;
        if (err > 4.0f || err < -4.0f) {   /* (far off, a missed Start: the play put where the clock is) */
            seq_start_at((uint32_t)(want + 0.5f));
            err = 0.0f;
        }
        bpm *= 1.0f + fm_clampf(err * 0.25f, -0.08f, 0.08f);
    }
    seq_ext_bpm = fm_clampf(bpm, 20.0f, 400.0f);
}

static void midi_poll(void)
{
    uint32_t pkt;
    int port, n = 0;
    while (n++ < 64 && plat_midi_in(&pkt, &port)) {
        uint32_t st = pkt >> 8 & 0xFFu, d1 = pkt >> 16 & 0x7Fu, d2 = pkt >> 24 & 0x7Fu;
        (void)port;
        if (st == 0xF8u)
            midi_clock(MIDI_IN24());
        else if (st == 0xFAu && ui.midi_sync) {   /* CLOCK ONLY: a Start only says where the beat is */
            mc.spp = 0;
            mc.zero_due = 1;
        } else if (st == 0xFBu && ui.midi_sync) {   /* (a Continue: the beat from its Song Position) */
            mc.zero_due = 1;
        } else if (st == 0xFCu && ui.midi_sync) {   /* (a Stop: the play left alone) */
        } else if (st == 0xFAu) {      /* Start: from the top, at the next clock */
            mc.spp = 0;
            mc.run = 1;
            mc.start_due = 1;
            if (!mc.have) {            /* (a Start with no clock yet: now) */
                seq_start();
                mc.start_due = 0;
                mc.n = 0xFFFFFFFFu;    /* (the first clock to come: the 0th) */
            }
        } else if (st == 0xFBu) {      /* Continue: from the Song Position, at the next clock */
            mc.run = 1;
            mc.start_due = 1;
        } else if (st == 0xFCu) {      /* Stop */
            mc.run = 0;
            mc.start_due = 0;
            if (play.playing)
                seq_stop();
            ui.redraw = 1;
        } else if (st == 0xF2u) {      /* Song Position: in 16ths, the steps */
            mc.spp = (uint16_t)(d1 | d2 << 7);
        } else if ((st & 0xF0u) == 0x90u)
            midi_note(d1, d2);
        else if ((st & 0xF0u) == 0x80u)
            midi_note(d1, 0);
    }
    if (mc.have && plat_ms() - mc.ms > 600u) {   /* the clock gone: on at its tempo, as the song's */
        mc.have = 0;
        mc.iv = 0.0f;
        mc.own = 0;
        if (ui.midi_armed) {                /* (PLAY was waiting for its beat: now) */
            ui.midi_armed = 0;
            seq_start();
        }
        if (seq_ext_bpm > 0.0f) {
            song.bpm = (uint8_t)fm_clampf(mc.bpm + 0.5f, 30.0f, 250.0f);
            seq_ext_bpm = 0.0f;
        }
        ui.redraw = 1;
    }
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), press = btn & ~ui.btn, rel = ui.btn & ~btn;
    uint32_t down = keys & ~ui.keys, k, i;
    int32_t d;
    midi_poll();
    if (dlg.id) {                      /* a question up: only its answer */
        if (press >> B_OCTUP & 1u)
            dialog_answer(1);
        else if (press >> B_OCTDN & 1u)
            dialog_answer(0);
        for (k = 0; k < NE; k++)
            (void)plat_enc((int)k);
        ui.btn = btn;
        ui.keys = keys;
        ui.octdn_used = ui.octup_used = 1;
        plat_lights(1u << B_OCTDN | 1u << B_OCTUP, 0, 0, 0, 0);
        plat_lights_mid(0, 0);
        return;
    }
    for (k = 0; k < 32u; k++)
        if (press >> k & 1u)
            ui.btn_at[k] = plat_ms();
    if (ui.rec && play.playing && plat_ms() < ui.rec_until && (play.step != ui.rec_step || play.pat != ui.rec_pat))
        rec_send_write();              /* (a knob still being turned: carried onto the steps the play passes) */
    if ((ui.kit_pos || ui.screen == SCR_KITS) && (press || down))   /* browsing kits ends with anything else */
        kit_commit();
    ui.btn = btn;                      /* (the handlers see the buttons held now) */
    if (press >> B_HOME & 1u)
        ui.home_used = 0;
    if (press >> B_SEQ & 1u) {
        ui.seq_used = 0;
        ui.pend_n = 0;
    }
    if (ui.screen == SCR_VEL && (press & (1u << B_OCTDN | 1u << B_OCTUP))) {   /* keep it / put it back */
        vg_close(press >> B_OCTUP & 1u);
        ui.screen = vg.from;
        ui.octdn_used = ui.octup_used = 1;
        press &= ~(1u << B_OCTDN | 1u << B_OCTUP);
    }
    if (ui.screen == SCR_PFX && (ui.pfx_edit >= 0 || ui.pfx_def >= 0) && (press >> B_OCTUP & 1u)) {   /* (PERF FX
                                        * SEQ: the step, or the defaults, closed) */
        ui.pfx_edit = ui.pfx_def = -1;
        ui.octup_used = 1;
        press &= ~(1u << B_OCTUP);
        ui.redraw_page = 1;
    }
    if (ui.screen != SCR_PFX)
        ui.pfx_edit = ui.pfx_def = ui.pfx_kdown = -1;
    pfx_key_long();
    if (ui.pfx_def < 0 && ui.pfx_def_dirty) {   /* (the defaults closed, changed: kept) */
        ui.pfx_def_dirty = 0;
        settings_save();
    }
    if (ui.screen == SCR_EXPORT && (press & (1u << B_OCTDN | 1u << B_OCTUP))) {   /* EXPORT: OCT+ starts, OCT- stops */
        if ((press >> B_OCTUP & 1u) && !seq_exp_on) {
            uint32_t m = seq_export_mask();
            if (!m) {
                app_say("EXPORT", "NOTHING IN THE CHAIN");
            } else {
                ui.rec = 0;            /* (played out, never recorded into) */
                seq_export(m);
                app_say("EXPORT", "PLAYING OUT");
            }
        } else if ((press >> B_OCTDN & 1u) && seq_exp_on) {
            seq_export_stop();
            app_say("EXPORT", "STOPPED");
        }
        ui.octdn_used = ui.octup_used = 1;
        press &= ~(1u << B_OCTDN | 1u << B_OCTUP);
        ui.redraw = 1;
    }
    if (ui.screen == SCR_BROWSE && (press & (1u << B_OCTDN | 1u << B_OCTUP))) {
        browse_oct(press >> B_OCTUP & 1u);
        ui.octdn_used = ui.octup_used = 1;
        press &= ~(1u << B_OCTDN | 1u << B_OCTUP);
    }
    if (press >> B_OCTDN & 1u) {
        ui.octdn_used = 0;
        if (ui.arp && !(btn >> B_HOME & 1u)) {
            ui.octave = (int8_t)clamp(ui.octave - 1, -2, 2);
            ui.octdn_used = 1;
            say_int("OCTAVE", ui.octave, 0);
        } else if (btn >> B_SEQ & 1u) {
            clear_pattern();
            ui.octdn_used = ui.seq_used = 1;
        } else if ((btn >> B_EDIT & 1u) && ui.pfx_key < 0) {   /* EDIT + OCT-: every effect */
            clear_fx(-1);
            ui.octdn_used = ui.edit_used = 1;
        } else if (!ui.arp) {          /* a key already held + OCT-: clear it */
            for (k = 0; k < NSTEP; k++)
                if (keys >> WHITE[k] & 1u) {
                    clear_step(k);
                    ui.octdn_used = ui.step_used = 1;
                }
            for (k = 0; k < NINST; k++)
                if (keys >> BLACK[k] & 1u) {
                    clear_inst(k);
                    ui.octdn_used = 1;
                }
        }
    }
    if (press >> B_OCTUP & 1u) {
        ui.octup_used = 0;
        if (ui.arp && !(btn >> B_HOME & 1u)) {
            ui.octave = (int8_t)clamp(ui.octave + 1, -2, 2);
            ui.octup_used = 1;
            say_int("OCTAVE", ui.octave, 0);
        } else if (btn >> B_SEQ & 1u) {
            copy_pattern();
            ui.octup_used = ui.seq_used = 1;
        }
    }
    if (press >> B_OCTDN & 1u)
        ui.octdn_at = plat_ms();
    if ((btn >> B_OCTDN & 1u) && !ui.octdn_used && ui.screen == SCR_PFX && !(btn & ~(1u << B_OCTDN)) &&
        plat_ms() - ui.octdn_at >= 500u) {   /* (0.48) PERF FX SEQ, OCT- held: the chosen block cleared */
        clear_fx((int)ui.pfx_row);
        ui.octdn_used = 1;
    }
    if ((btn >> B_OCTDN & 1u) && !ui.octdn_used && ui.screen == SCR_AUTO && !(btn & ~(1u << B_OCTDN)) &&
        plat_ms() - ui.octdn_at >= 500u) {   /* (0.54.1) AUTOMATION, OCT- held: the whole lane */
        auto_delete();
        ui.octdn_used = 1;
    }
    /* the octave buttons alone: UNDO / REDO when let go (in ARP with HOME held) */
    if (rel >> B_OCTDN & 1u) {
        if (!ui.octdn_used && ui.screen == SCR_LFO)
            lfo_delete();
        else if (!ui.octdn_used && ui.screen == SCR_AUTO)
            auto_step_del(ui.auto_step);   /* (tapped: the chosen step's value; held: the lane, above) */
        else if (!ui.octdn_used && (!ui.arp || (btn >> B_HOME & 1u)))
            undo_do(0);
        if (btn >> B_HOME & 1u)
            ui.home_used = 1;
    }
    if (rel >> B_OCTUP & 1u) {
        if (!ui.octup_used && ui.screen == SCR_LFO)
            lfo_restore();             /* (LFO, AUTOMATION: OCT- deletes the chosen folder, OCT+ brings it back) */
        else if (!ui.octup_used && ui.screen == SCR_AUTO)
            undo_do(0);
        else if (!ui.octup_used && (!ui.arp || (btn >> B_HOME & 1u)))
            undo_do(1);
        if (btn >> B_HOME & 1u)
            ui.home_used = 1;
    }
    if (press >> B_PLAY & 1u) {
        if (seq_exp_on) {              /* (EXPORT: PLAY stops it) */
            seq_export_stop();
            app_say("EXPORT", "STOPPED");
        } else if (play.playing) {
            seq_stop();
            mc.own = 0;
        } else if (ui.midi_armed)           /* (CLOCK ONLY, waiting for the beat: PLAY again, not) */
            ui.midi_armed = 0;
        else if (ui.midi_sync && mc.have) {   /* CLOCK ONLY, a clock coming in: from the nearest beat (or bar): pressed
                                        * up to 2 clocks after it, now, the play caught up with it; else the next */
            uint32_t q = ui.midi_bar ? 96u : 24u, r = (mc.n + (uint32_t)mc.spp * 6u) % q;
            if (r <= 2u) {
                mc.own = 1;
                mc.tick0 = mc.tick - r;
                seq_start();
            } else
                ui.midi_armed = 1;
        } else if (seq_count_left)     /* (counting in: PLAY again stops it) */
            seq_count_in(0);
        else if (ui.rec && song.rec_cnt)   /* REC on, COUNT-IN set: the count first */
            seq_count_in(song.rec_cnt);
        else
            seq_start();
        take_key = 0xFFFFFFFFu;
        ui.redraw = 1;
    }
    if (press >> B_REC & 1u) {         /* REC down: recording while it is held (a tap toggles, as it is let go;
                                        * held, REC SETUP on the knobs and REC on after: block 0, 0.14) */
        ui.rec_down = 1;
        ui.rec_was = ui.rec;
        ui.rec_used = 0;
        ui.rec_at = plat_ms();
        ui.rec = 1;                    /* (the screen stays: REC only says the sequence may change) */
        take_key = 0xFFFFFFFFu;
        ui.redraw = 1;
    }
    if (rel >> B_REC & 1u) {
        ui.rec_down = 0;
        if (!ui.rec_used && plat_ms() - ui.rec_at < 300u)
            ui.rec = (uint8_t)!ui.rec_was;   /* tapped: toggled */
        else
            ui.rec = 1;                /* held: on (a hold never turns recording off) */
        ui.redraw = 1;
    }
    if (press >> B_ARP & 1u) {
        ui.arp = (uint8_t)!ui.arp;     /* (the screen stays: in SEQ the grid is still shown, the keys play notes) */
        app_say("ARP", ui.arp ? "ON" : "OFF");
        ui.redraw = 1;
    }
    if (press >> B_SEL & 1u)
        show_page(PG_ENGINE);
    if (press >> B_ENV & 1u)
        show_page(PG_ENV);
    if (press >> B_FX & 1u)
        show_page(PG_FX);
    if (press >> B_EDIT & 1u) {
        ui.edit_used = 0;
        ui.step_used = 1;
        if (ui.screen == SCR_PFX)      /* PERF FX SEQ: EDIT with a step down is no tap (no STEP EDIT, no leaving) */
            for (i = 0; i < NSTEP; i++)
                if (keys >> WHITE[i] & 1u)
                    ui.edit_used = 1;
        if (ui.hold_step >= 0 && (keys >> WHITE[ui.hold_step] & 1u) && !(btn >> B_SEQ & 1u)) {
            ui.edit_used = 1;          /* a step down + EDIT (HOME or SEQ): its STEP EDIT, at once */
            show_page(PG_STEP);
        } else if (!(btn >> B_SEQ & 1u)) {   /* a black key down + EDIT: its AUTOMATION (again: back) */
            for (i = 0; i < NINST; i++)
                if (keys >> BLACK[i] & 1u) {
                    if (!(keys >> BLACK[ui.inst] & 1u))
                        ui.inst = (uint8_t)i;
                    ui.edit_used = 1;
                    auto_open();
                    break;
                }
        }
    }
    if (press >> B_LFO & 1u)
        ui.lfo_used = 0;
    if (press >> B_GLO & 1u)
        ui.glo_at = plat_ms();
    if (press >> B_SAVE & 1u)
        ui.save_at = plat_ms();
    if (press >> B_SAVE & 1u) {        /* SAVE: the HUMANIZE screen (the project saves itself; kits: PRESET) */
        if (ui.screen != SCR_VEL)
            vg_enter();
        return;
    }
    for (k = 0; k < NKEYS; k++) {      /* the keys */
        if (!(down >> k & 1u))
            continue;
        if (btn >> B_OCTDN & 1u)
            ui.octdn_used = 1;
        if (ui.rec_down && !play.playing && (ui.arp || is_black(k)) && !(btn >> B_SEQ & 1u) &&
            !(btn >> B_EDIT & 1u)) {   /* quick start: REC held, stopped, a key played: the play and the recording
                                        * from that moment, the hit on step 1, exactly on the grid (no count-in) */
            if (seq_count_left)
                seq_count_in(0);
            seq_start();
            ui.rec_used = 1;
            take_key = 0xFFFFFFFFu;
            ui.redraw = 1;
        }
        if (ui.arp && !(btn >> B_SEQ & 1u) && !(btn >> B_EDIT & 1u)) {   /* ARP: chromatic from C4 */
            ui.semis[ui.inst] = (int8_t)((int32_t)k - KEY_C4 + 12 * ui.octave);
            ui.arp_key = (int8_t)k;
            play_inst(ui.inst);
            if (arp_entry())           /* REC, stopped, on SEQ: to the cursor's step (step entry) */
                arp_enter();
            continue;
        }
        for (i = 0; i < NINST; i++)
            if (BLACK[i] == k)
                black_key(i);
        for (i = 0; i < NSTEP; i++)
            if (WHITE[i] == k)
                white_key(i);
    }
    live_ties(keys);
    for (k = 0; k < NKEYS; k++)        /* a played key let go: its note (BASS) to its release */
        if ((ui.keys & ~keys) >> k & 1u) {
            if (ui.arp && (int)k == ui.arp_key)
                drum_release(ui.inst);
            for (i = 0; i < NINST; i++)
                if (BLACK[i] == k && !ui.arp)
                    drum_release(i);
        }
    if (ui.screen == SCR_PFX && (btn >> B_EDIT & 1u))   /* (a step tapped while EDIT is down there: no tap either) */
        for (k = 0; k < NSTEP; k++)
            if ((keys & ~ui.keys) >> WHITE[k] & 1u)
                ui.edit_used = 1;
    for (k = 0; k < NSTEP; k++)        /* an effect's key let go; in SEQ, a step */
        if ((ui.keys & ~keys) >> WHITE[k] & 1u) {
            pfx_release(k);
            home_step_up(k);
        }
    if (rel >> B_EDIT & 1u) {          /* EDIT let go: the effects stop; tapped: STEP EDIT or the effects' steps */
        pfx_all_off();
        if (!ui.edit_used) {           /* tapped, no effect played: with a step held, STEP EDIT; else, from anywhere,
                                        * the effects' steps (PERF FX SEQ), and from there back where one was */
            if (ui.sel_step >= 0 && !on_step_edit())
                show_page(PG_STEP);    /* (on STEP EDIT itself: the effects' steps, as from anywhere else) */
            else if (ui.screen == SCR_PFX) {
                ui.screen = ui.pfx_from;
                ui.redraw = 1;
            } else {
                ui.pfx_from = ui.screen;
                ui.screen = SCR_PFX;
                ui.redraw = 1;
            }
        }
    }
    if (rel >> B_GLO & 1u) {           /* GLO tapped: the global effects, a page a tap */
        if (plat_ms() - ui.glo_at < 600u) {
            static const uint8_t ORDER[NGLO] = {G_MIX, G_DELAY, G_REVERB, G_LOFI, G_DRIVE, G_COMP, G_SC};
            uint32_t o = 0;
            while (o < NGLO && ORDER[o] != ui.glo_page)
                o++;
            if (ui.screen == SCR_GLO && o + 1u >= NGLO) {   /* (after the last: EXPORT, MIDI, then MIX again) */
                ui.screen = SCR_EXPORT;
            } else if (ui.screen == SCR_EXPORT) {
                ui.screen = SCR_MIDI;
            } else {
                ui.glo_page = ui.screen == SCR_GLO ? ORDER[(o + 1u) % NGLO] : G_MIX;   /* (in: MIX first) */
                ui.screen = SCR_GLO;
            }
        } else {                       /* GLO held: the projects */
            st_scan_slots();
            ui.br_proj = 0;
            ui.screen = SCR_BROWSE;
        }
        ui.redraw = 1;
    }
    if ((rel >> B_LFO & 1u) && !ui.lfo_used) {   /* LFO tapped: its page; tapped there, back where one was */
        if (ui.screen == SCR_LFO) {
            ui.screen = ui.lfo_from;
        } else {
            ui.lfo_from = ui.screen;
            ui.screen = SCR_LFO;
        }
        ui.redraw = 1;
    }
    pfx_follow();
    if (rel >> B_SEQ & 1u) {           /* SEQ let go: the chain pressed, or SEQ tapped: step editing on / off */
        if (ui.pend_n) {
            char t[3 * NPAT + 8];
            uint32_t j, w = 0;
            seq_set_chain(ui.pend, ui.pend_n);
            for (j = 0; j < ui.pend_n && w + 4u < sizeof t; j++) {   /* "2 4 1": the order, from any screen */
                if (j)
                    t[w++] = ' ';
                if (ui.pend[j] + 1u >= 10u)
                    t[w++] = (char)('0' + (ui.pend[j] + 1u) / 10u);
                t[w++] = (char)('0' + (ui.pend[j] + 1u) % 10u);
            }
            t[w] = 0;
            app_say(play.playing ? "NEXT PATTERN" : "PATTERN", t);
        } else if (!ui.seq_used) {       /* (in SEQ mode: the step chosen let go; HOME leaves SEQ mode) */
            if (ui.seq_mode) {         /* (in SEQ mode: back to its grid; HOME leaves it) */
                seq_unpick();
                ui.screen = SCR_SEQ;
            } else {
                ui.seq_mode = 1;
                ui.sel_step = -1;
                ui.sel_mask = 0;
                ui.arp = 0;
                ui.screen = SCR_SEQ;
            }
        }
        ui.pend_n = 0;
        ui.redraw = 1;
    }
    if ((rel >> B_HOME & 1u) && !ui.home_used) {   /* HOME tapped: the main screen */
        ui.screen = SCR_HOME;          /* (and out of SEQ mode) */
        ui.seq_mode = 0;
        ui.arp = 0;
        ui.sel_step = ui.hold_step = -1;
        ui.sel_mask = 0;
        if (ui.page == PG_STEP)
            ui.page = PG_ENGINE;
        ui.redraw = 1;
    }
    if ((d = plat_enc(EN_SELECT)) != 0) {
        int32_t f = fast(EN_SELECT, d);     /* SELECT: the velocity; MIX: the tempo; GLO sends */
        uint32_t held = 0;
        for (i = 0; i < NINST; i++)
            if (keys >> BLACK[i] & 1u)
                held |= 1u << i;
        if (ui.screen == SCR_PFX && !(btn >> B_EDIT & 1u) && !(btn >> B_SEQ & 1u)) {   /* PERF FX SEQ: the row */
            ui.pfx_row = (uint8_t)clamp((int32_t)ui.pfx_row + d, 0, NROW - 1);
            ui.pfx_def = -1;           /* (the cursor stays on its step, 0.50) */
            ui.redraw_page = 1;
        } else if (ui.screen == SCR_LFO && !(btn >> B_LFO & 1u) && !(btn >> B_SEQ & 1u) && !(btn >> B_HOME & 1u)) {
            int idx[NLFO], n = lfo_list(idx);   /* LFO: which LFO (its folder opens) */
            ui.lfo_sel = (uint8_t)clamp(ui.lfo_sel + d, 0, n > 0 ? n - 1 : 0);
            ui.redraw_page = 1;
        } else if (ui.screen == SCR_AUTO && !(btn >> B_SEQ & 1u) && !(btn >> B_HOME & 1u)) {   /* AUTOMATION: the page */
            uint32_t pg = (uint32_t)clamp((int32_t)ui.auto_page + d, 0, NAP - 1);
            if (pg != ui.auto_page)
                auto_to_page(pg);
            ui.redraw_page = 1;
        } else if (arp_entry()) {     /* ARP + REC, stopped: the cursor */
            if (!arp_tie(d)) {
                ui.cur = (uint8_t)(((int32_t)ui.cur + d % (int32_t)NSTEP + (int32_t)NSTEP) % (int32_t)NSTEP);
                ui.ent_step = -1;
                ui.redraw_page = 1;
            }
        } else if (ui.screen == SCR_VEL) {    /* VELOCITY: RUSHING OR DRAGGING?! */
            vg_select(d);
        } else if (btn >> B_SEQ & 1u) {       /* SEQ held + SELECT: the pattern edited (the order stays) */
            seq_edit = (int8_t)clamp((int32_t)seq_shown() + d, 0, NPAT - 1);
            ui.seq_used = 1;
            ui.sel_step = ui.hold_step = -1;
            if (ui.seq_mode)
                ui.screen = SCR_SEQ;   /* the new pattern's grid */
            if (ui.page == PG_STEP)
                ui.page = PG_ENGINE;
            say_int("EDIT PATTERN", seq_edit + 1, 0);
            ui.redraw = 1;
        } else if (btn >> B_HOME & 1u) {      /* HOME held + SELECT: the theme, the whole look (kept on the device) */
            ui.theme = (uint8_t)theme_step(ui.theme, d);
            theme_use(ui.theme);
            settings_save();
            ui.home_used = 1;
            ui.screen = SCR_HOME;
            app_say("THEME", theme_name(ui.theme));
        } else if (ui.screen == SCR_BROWSE) {
            uint8_t ids[NSLOT + 1];
            ui.br_proj = (uint8_t)clamp(ui.br_proj + d, 0, br_projects(ids));
            ui.redraw_page = 1;
        } else if ((btn >> B_LFO & 1u) && lfo_vel_ok() && !ui.arp) {   /* LFO held + SELECT: an LFO on the
                                         * velocity (the instrument's, or the step held's) */
            ui.lfo_used = 1;
            lfo_turn(P_VELMOD, f);
            if (ui.screen == SCR_LFO) {    /* (its page: the new one chosen) */
                int idx[NLFO], n = lfo_list(idx), j;
                for (j = 0; j < n; j++)
                    if (song.lfo[idx[j]].param == P_VELMOD && song.lfo[idx[j]].inst == ui.inst)
                        ui.lfo_sel = (uint8_t)j;
            }
        } else if (ui.screen == SCR_GLO && ui.glo_page != G_COMP && ui.glo_page != G_MIX) {   /* the send: the
                                                                         * chosen instrument's, or those held */
            if (!held)
                held = 1u << ui.inst;
            for (i = 0; i < NINST; i++)
                if (held >> i & 1u) {
                    volatile uint8_t *v = ui.glo_page == G_SC ? &drum_duck[i] : &drum_send[i][glo_send(ui.glo_page)];
                    *v = (uint8_t)clamp(*v + f, 0, 127);
                }
            ui.redraw_page = 1;
        } else if (ui.screen == SCR_GLO && ui.glo_page == G_MIX) {   /* MIX: the tempo (never recorded) */
            song.bpm = (uint8_t)clamp(song.bpm + f, 30, 250);
            say_int("BPM", song.bpm, 0);
        } else if (ui.screen == SCR_GLO) {    /* (COMP / DRIVE: none) */
        } else if (ui.sel_step >= 0 && !ui.arp) {   /* a step held (or STEP EDIT's): its velocity, the chosen on it */
            knob_step(3, f);
            ui.step_used = 1;
            if (step_has_hit()) {
                const step_t *n = &shown()->n[ui.sel_step][ui.inst];
                say_int("VELOCITY", n->vel ? n->vel : drum_in_vel[ui.inst], " STEP");
            }
        } else {                       /* anywhere else (HOME, SEQ, the instrument's pages, LFO): the velocity
                                        * keys and new steps are played with (the chosen instrument's, or the
                                        * black keys held); the header shows it beside the name */
            if (!held)
                held = 1u << ui.inst;
            for (i = 0; i < NINST; i++)
                if (held >> i & 1u)
                    drum_in_vel[i] = (uint8_t)clamp(drum_in_vel[i] + f, 1, 127);
            say_int("VELOCITY", drum_in_vel[ui.inst], 0);
            ui.redraw_page = 1;
        }
    }
    if ((d = plat_enc(EN_ALGO)) != 0) {       /* ALGORITHM: the instrument in the slot; in ARP + SEQ, the eraser;
                                               * PERF FX SEQ: the row on / off; MIX: the swing */
        if (ui.screen == SCR_PFX && !(btn >> B_EDIT & 1u)) {
            pfx_cursor(d);
        } else if (arp_entry()) {     /* ARP + REC, stopped: the eraser */
            arp_erase(d);
        } else if (ui.screen == SCR_VEL) {    /* HUMANIZE: RANDOM */
            vg_algo(d);
        } else if (ui.screen == SCR_GLO && ui.glo_page == G_MIX) {   /* MIX: the swing (never recorded) */
            song.swing = (uint8_t)clamp(song.swing + d, 50, 75);
            say_int("SWING", song.swing, "%");
        } else if (ui.sel_step >= 0 && !ui.arp && (ui.screen == SCR_HOME || ui.screen == SCR_SEQ ||
                                                   ui.screen == SCR_PAGE)) {   /* a step held: its locks' eraser */
            lock_erase(d);
        } else if (on_inst_pick()) {  /* HOME, the instrument's pages: which instrument the slot holds */
            inst_turn(d);
        } else if (ui.screen == SCR_LFO) {   /* LFO: the chosen one's way, from all down through both to all up */
            int idx[NLFO], n = lfo_list(idx);
            if (n) {
                uint8_t *w = &song.lfo_dir[idx[ui.lfo_sel < n ? ui.lfo_sel : n - 1]];
                int32_t nv = clamp(*w + d * 4, 0, 127);
                if ((*w < 64 && nv > 64) || (*w > 64 && nv < 64))
                    nv = 64;           /* (a stop at both ways) */
                *w = (uint8_t)nv;
                ui.redraw_page = 1;
            }
        } else if (ui.screen == SCR_AUTO) {   /* AUTOMATION (0.55.1): the lit lane, nothing changed on it */
            ui.auto_sel = (uint8_t)clamp((int32_t)ui.auto_sel + d, 0, 3);
            ui.auto_touch = 0;         /* (a turn after it: an UNDO of its own) */
            ui.redraw_page = 1;
        } else if (ui.screen != SCR_GLO) {
            say_where("SWING");
        }
    }
    if ((d = plat_enc(EN_PRESET)) != 0) {     /* PRESET: the kits; PERF FX SEQ (0.50): the group muted (right) or on */
        if (ui.screen == SCR_PFX)
            pfx_row_mute(d > 0);
        else
            preset_turn(d);
    }
    for (k = 0; k < 4u; k++) {
        int32_t f;
        d = plat_enc(EN_K1 + (int)k);
        if (!d)
            continue;
        if (ui.kit_pos)                /* (a library kit being heard, a knob turned: it is the working kit now) */
            kit_commit();
        f = fast(EN_K1 + (int)k, d);   /* (a range goes by f, a list by d) */
        if (btn >> B_HOME & 1u)
            ui.home_used = 1;
        if (ui.rec_down) {             /* REC held: REC SETUP's (any screen) */
            rec_setup_knob(k, d, f);
            continue;
        }
        if (btn >> B_LFO & 1u) {       /* LFO held: an LFO on the parameter (elsewhere the knob as usual) */
            ui.lfo_used = 1;
            if (lfo_ok()) {
                lfo_turn(ui.page * 4u + k, f);
                continue;
            }
        }
        if (((btn >> B_EDIT & 1u) || ui.screen == SCR_PFX) && ui.pfx_key >= 0) {   /* an effect held: its knobs */
            pfx_knob(k, f);
            continue;
        }
        if (ui.screen == SCR_LFO) {
            lfo_knob(k, d, f);
            continue;
        }
        if (ui.screen == SCR_VEL) {
            vg_knob(k, k ? f : d);
            continue;
        }
        if (ui.screen == SCR_EXPORT)   /* (EXPORT: no knobs) */
            continue;
        if (ui.screen == SCR_MIDI) {   /* MIDI (0.52): K1 SYNC, K2 START ON (CLOCK ONLY's), K4 OFFSET (0.53, ms);
                                        * the device's */
            if (k == 3u && d) {
                int v = clamp(ui.midi_ofs + d, -30, 30);
                if (v != ui.midi_ofs) {
                    ui.midi_ofs = (int8_t)v;
                    settings_save();
                }
                ui.redraw_page = 1;
            } else if (k <= 1u && d) {
                uint8_t *v = k ? &ui.midi_bar : &ui.midi_sync, m = d > 0 ? 1u : 0u;
                if (*v != m) {
                    *v = m;
                    ui.midi_armed = 0;
                    mc.own = 0;
                    settings_save();
                }
                ui.redraw_page = 1;
            }
            continue;
        }
        if (ui.screen == SCR_PFX && ui.pfx_def >= 0 && !(btn >> B_EDIT & 1u)) {   /* an effect's defaults open */
            uint32_t m = pfx_kmap((uint32_t)ui.pfx_def, k);
            ui.pfx_mem[ui.pfx_def][m] = (uint8_t)clamp(ui.pfx_mem[ui.pfx_def][m] + f, 0, 127);
            ui.pfx_def_dirty = 1;
            ui.redraw_page = 1;
            continue;
        }
        if (ui.screen == SCR_PFX && ui.pfx_edit >= 0 && !(btn >> B_EDIT & 1u)) {   /* a step's effect open */
            fxstep_t *e = &shown()->fx[ui.pfx_edit][ui.pfx_row];
            if (e->fx & 0x7Fu) {
                uint32_t now = plat_ms();
                if (now - ui.pfx_touch >= 600u)
                    undo_push(seq_shown());
                ui.pfx_touch = now;
                k = pfx_kmap(pfx_key(ui.pfx_row, e->fx & 0x7Fu), k);
                e->v[k] = (uint8_t)clamp(e->v[k] + f, 0, 127);
                e->fx &= (uint8_t)~FX_MUTE;   /* (a muted one, turned: heard again) */
                ui.redraw_page = 1;
            }
            continue;
        }
        if (ui.screen == SCR_AUTO) {   /* AUTOMATION: the page's four */
            auto_knob(k, f);
            continue;
        }
        if (ui.screen == SCR_GLO) {
            if (ui.glo_page == G_MIX && k == 2u) {   /* MIX's K3: the master's WIDTH (stored as the page's 4th) */
                glo_param[G_MIX][3] = (uint8_t)clamp(glo_param[G_MIX][3] + f, 0, 127);
            } else if (ui.glo_page == G_MIX && k == 3u) {   /* MIX's K4 (0.51): OUT, right MONO, left STEREO; the
                                                             * device's */
                uint8_t m = d > 0 ? 1u : 0u;
                if (m != fx_mono) {
                    fx_mono = m;
                    settings_save();
                }
                app_say("OUT", m ? "MONO: L = R" : "STEREO");
            } else if (ui.glo_page == G_MIX && k < 2u) {   /* MIX: the chosen instrument's level, pan; the
                                                      * black keys held: theirs */
                uint32_t held = 0, j;
                for (j = 0; j < NINST; j++)
                    if (keys >> BLACK[j] & 1u)
                        held |= 1u << j;
                if (!held)
                    held = 1u << ui.inst;
                for (j = 0; j < NINST; j++)
                    if (held >> j & 1u) {
                        volatile uint8_t *v = k == 0u ? &drum_level[j] : &drum_pan[j];
                        *v = (uint8_t)clamp(*v + f, 0, 127);
                    }
            } else if (ui.glo_page == G_SC && k == 3u) {   /* SIDECHAIN's TRIGGER: an instrument a detent */
                glo_param[G_SC][3] = (uint8_t)clamp((glo_param[G_SC][3] < NINST ? glo_param[G_SC][3] : 0) + d, 0,
                                                    NINST - 1);
            } else {
                glo_param[ui.glo_page][k] = (uint8_t)clamp(glo_param[ui.glo_page][k] + f, 0, 127);
            }
            ui.redraw_page = 1;
            continue;
        }
        if (ui.screen == SCR_HOME || ui.screen == SCR_SEQ) {   /* HOME / SEQ: the four sends, never away */
            send_turn(k, f);
            continue;
        }
        if (ui.screen != SCR_PAGE)     /* a knob with no job on this screen: nothing (it never takes one away) */
            continue;
        if (ui.page == PG_STEP)
            knob_step(k, k == 3u ? f : k == 0u ? clamp(f, -2, 2) : d);   /* (velocity a range; OFFSET 1 % a
                                        * detent, 2 when fast: it is fine work; roll, pitch a detent each) */
        else
            knob_param(ui.page * 4u + k, f);
    }
    vg_follow();
    if (ui.sel_step >= 0 && !on_step_edit() && !(keys >> WHITE[ui.sel_step] & 1u)) {   /* (a step is chosen only
                                        * while held, or on STEP EDIT: left, it goes) */
        ui.sel_step = ui.hold_step = -1;
        ui.sel_mask = 0;
        ui.redraw = 1;
    }
    if (ui.keys != keys)
        ui.redraw_page = 1;
    ui.keys = keys;
    seq_click_lvl = (uint8_t)(ui.rec && song.rec_click ? song.rec_click - 1u : 0u);   /* the metronome: REC on */
    seq_count_lvl = (uint8_t)(song.rec_click ? song.rec_click - 1u : 60u);   /* (counting in: heard even OFF) */
    if (seq_count_left) {              /* counting in: the beats left, counted down on the screen */
        uint8_t beats = (uint8_t)((seq_count_left + 3u) / 4u);
        if (beats != ui.count_shown) {
            ui.count_shown = beats;
            say_int("COUNT-IN", beats, 0);
        }
    } else {
        ui.count_shown = 0;
    }
    lights();
}

void app_input_only(void) { input(); }

#include "view/views.c"

#ifdef PLAT_HOST
static int arg2(const char *s, int which)    /* "S.I.P": the which-th number */
{
    int v = atoi(s);
    while (which-- > 0) {
        s = strchr(s, '.');
        if (!s)
            return 0;
        v = atoi(++s);
    }
    return v;
}

int app_expect(const char *what, int *got)
{
    const pattern_t *p = shown();
    if (!strcmp(what, "inst")) *got = ui.inst;
    else if (!strcmp(what, "screen")) *got = ui.screen;
    else if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "arp")) *got = ui.arp;
    else if (!strcmp(what, "glopage")) *got = ui.glo_page;
    else if (!strcmp(what, "mono")) *got = fx_mono;
    else if (!strcmp(what, "midisync")) *got = ui.midi_sync;
    else if (!strcmp(what, "midibar")) *got = ui.midi_bar;
    else if (!strcmp(what, "armed")) *got = ui.midi_armed;
    else if (!strcmp(what, "midiofs")) *got = ui.midi_ofs;
    else if (!strncmp(what, "level", 5)) *got = drum_level[atoi(what + 5) % NINST];
    else if (!strncmp(what, "pan", 3)) *got = drum_pan[atoi(what + 3) % NINST];
    else if (!strncmp(what, "invel", 5)) *got = drum_in_vel[atoi(what + 5) % NINST];
    else if (!strncmp(what, "send", 4) && what[4] >= '0' && what[4] <= '9')   /* sendS.I.J: step S's send J */
        *got = send_at(p, (uint32_t)arg2(what + 4, 0) % NSTEP, (uint32_t)arg2(what + 4, 1) % NINST,
                       (uint32_t)arg2(what + 4, 2) % NSEND);
    else if (!strcmp(what, "cur")) *got = ui.cur;
    else if (!strcmp(what, "pfxrow")) *got = ui.pfx_row;
    else if (!strcmp(what, "fxoff")) *got = p->fx_off;
    else if (!strncmp(what, "glo", 3) && what[3] >= '0' && what[3] <= '9')   /* gloG.K: a GLO page's knob */
        *got = glo_param[arg2(what + 3, 0) % NGLO][arg2(what + 3, 1) % 4];
    else if (!strncmp(what, "fxmute", 6))     /* fxmuteS.R: the row's effect on step S muted */
        *got = (p->fx[arg2(what + 6, 0) % NSTEP][arg2(what + 6, 1) % NROW].fx & FX_MUTE) ? 1 : 0;
    else if (!strncmp(what, "bparam", 6)) *got = drum_param[I_BASS][atoi(what + 6) % NPARAM];
    else if (!strncmp(what, "pitch", 5)) *got = p->n[arg2(what + 5, 0) % NSTEP][arg2(what + 5, 1) % NINST].pitch;
    else if (!strcmp(what, "autosel")) *got = ui.auto_sel;
    else if (!strcmp(what, "autopage")) *got = ui.auto_page;
    else if (!strcmp(what, "pfxedit")) *got = ui.pfx_edit;
    else if (!strcmp(what, "pfxdef")) *got = ui.pfx_def;
    else if (!strncmp(what, "pfxmem", 6)) *got = ui.pfx_mem[arg2(what + 6, 0) % 16][arg2(what + 6, 1) % 4];   /* pfxmemK.J */
    else if (!strncmp(what, "pfxon", 5)) *got = pfx_on[atoi(what + 5) % NPROW].fx;   /* pfxonR: row R's sounding */
    else if (!strcmp(what, "stepnow")) *got = play.step;
    else if (!strncmp(what, "pfxlive", 7)) *got = pfx_live[atoi(what + 7) % NPROW].fx;
    else if (!strncmp(what, "fxsteps", 7)) {   /* fxsteps: any effect on the pattern; fxstepsR: in row R */
        uint32_t s, r;
        *got = 0;
        for (s = 0; s < NSTEP; s++)
            for (r = 0; r < NROW; r++)
                if ((p->fx[s][r].fx & 0x7Fu) && (!what[7] || r == (uint32_t)atoi(what + 7)))
                    *got = 1;
    } else if (!strncmp(what, "fxat", 4))   /* fxatS.R.J: step S's effect in row R (J 0: which, 1..4: its knobs) */
        *got = arg2(what + 4, 2) ? p->fx[arg2(what + 4, 0) % NSTEP][arg2(what + 4, 1) % NROW].v[(arg2(what + 4, 2) - 1) % 4]
                                 : p->fx[arg2(what + 4, 0) % NSTEP][arg2(what + 4, 1) % NROW].fx & 0x7F;
    else if (!strcmp(what, "exporting")) *got = seq_exp_on;
    else if (!strcmp(what, "expinst")) *got = seq_exp_inst;
    else if (!strcmp(what, "lfosel")) *got = ui.lfo_sel;
    else if (!strcmp(what, "lfodir")) {
        int idx[NLFO], n = lfo_list(idx);
        *got = n ? song.lfo_dir[idx[ui.lfo_sel < n ? ui.lfo_sel : 0]] : -1;
    }
    else if (!strcmp(what, "autostep")) *got = ui.auto_step;
    else if (!strncmp(what, "lock", 4) && what[4] >= '0' && what[4] <= '9')   /* lockS.I.P: a lock's value (-1 none) */
        *got = seq_lock_get(p, (uint32_t)arg2(what + 4, 0) % NSTEP, (uint32_t)arg2(what + 4, 1) % NINST,
                            (uint32_t)arg2(what + 4, 2) % NLOCKP);
    else if (!strcmp(what, "autolanes")) {
        uint8_t prm[NLOCKP];
        *got = auto_list(prm);
    }
    else if (!strncmp(what, "type", 4)) *got = drum_type[atoi(what + 4) % NINST];
    else if (!strncmp(what, "xtype", 5)) {   /* xtypeI: slot I's newest kept aside (255: none) */
        int t = drum_kept((uint32_t)atoi(what + 5) % NINST);
        *got = t < 0 ? 255 : t;
    }
    else if (!strncmp(what, "namenum", 7)) {  /* namenumI: the number after slot I's name (0: none) */
        const char *nm = INST_NAME[atoi(what + 7) % NINST], *sp = strrchr(nm, ' ');
        *got = sp && sp[1] >= '0' && sp[1] <= '9' ? atoi(sp + 1) : 0;
    }
    else if (!strcmp(what, "rec")) *got = ui.rec;
    else if (!strcmp(what, "recq")) *got = song.rec_q;
    else if (!strcmp(what, "recw")) *got = song.rec_w;
    else if (!strcmp(what, "reccnt")) *got = song.rec_cnt;
    else if (!strcmp(what, "recclick")) *got = song.rec_click;
    else if (!strcmp(what, "counting")) *got = seq_count_left;
    else if (!strncmp(what, "micro", 5)) *got = p->n[arg2(what + 5, 0) % NSTEP][arg2(what + 5, 1) % NINST].micro;
    else if (!strncmp(what, "stepon", 6)) *got = (p->n[arg2(what + 6, 0) % NSTEP][arg2(what + 6, 1) % NINST].flags & N_ON) ? 1 : 0;
    else if (!strcmp(what, "seqmode")) *got = ui.seq_mode;
    else if (!strcmp(what, "selstep")) *got = ui.sel_step;
    else if (!strcmp(what, "selmask")) *got = ui.sel_mask;
    else if (!strcmp(what, "octave")) *got = ui.octave;
    else if (!strcmp(what, "playing")) *got = play.playing;
    else if (!strcmp(what, "pat")) *got = (int)play.pat;
    else if (!strcmp(what, "editpat")) *got = (int)seq_shown();
    else if (!strcmp(what, "chainlen")) *got = song.chain_len;
    else if (!strcmp(what, "bpm")) *got = song.bpm;
    else if (!strcmp(what, "tempo")) *got = (int)(seq_tempo() + 0.5f);   /* (as it plays: a followed clock's) */
    else if (!strcmp(what, "seqext")) *got = seq_ext_bpm > 0.0f;   /* (a clock followed) */
    else if (!strcmp(what, "swing")) *got = song.swing;
    else if (!strcmp(what, "human")) *got = vg.human;
    else if (!strcmp(what, "vshift")) *got = vg.shift;
    else if (!strcmp(what, "mute")) *got = shown()->mute;
    else if (!strcmp(what, "undo")) *got = (int)undo_n;
    else if (!strcmp(what, "nlock")) *got = p->nlock;
    else if (!strcmp(what, "dialog")) *got = dlg.id;
    else if (!strcmp(what, "theme")) *got = ui.theme;
    else if (!strcmp(what, "saves")) *got = (int)work_writes;
    else if (!strcmp(what, "kits")) *got = kit_count();
    else if (!strcmp(what, "kitpos")) *got = ui.kit_pos;
    else if (!strcmp(what, "proj")) *got = proj_id;
    else if (!strcmp(what, "slots")) {
        int n = 0;
        for (uint32_t i = 0; i < NSLOT; i++)
            n += slot_head[i].kind != SK_NONE;
        *got = n;
    }
    else if (!strcmp(what, "nlfo")) {
        int idx[NLFO];
        *got = lfo_list(idx);
    } else if (!strcmp(what, "lfodepth")) {
        int idx[NLFO], n = lfo_list(idx);
        *got = n ? song.lfo[idx[ui.lfo_sel < n ? ui.lfo_sel : 0]].depth : -1;
    } else if (!strcmp(what, "mod0")) *got = drum_mod[ui.inst][0];
    else if (!strncmp(what, "vel", 3) && what[3] >= '0' && what[3] <= '9')
        *got = p->n[arg2(what + 3, 0) % NSTEP][arg2(what + 3, 1) % NINST].vel;
    else if (!strncmp(what, "flags", 5)) *got = p->n[arg2(what + 5, 0) % NSTEP][arg2(what + 5, 1) % NINST].flags;
    else if (!strncmp(what, "micro", 5)) *got = p->n[arg2(what + 5, 0) % NSTEP][arg2(what + 5, 1) % NINST].micro;
    else if (!strncmp(what, "roll", 4)) *got = p->n[arg2(what + 4, 0) % NSTEP][arg2(what + 4, 1) % NINST].roll;
    else if (!strncmp(what, "steps", 5)) {     /* stepsI: instrument I's steps in the shown pattern */
        int c = 0, s;
        for (s = 0; s < NSTEP; s++)
            c += p->n[s][atoi(what + 5) % NINST].flags & N_ON;
        *got = c;
    } else if (!strncmp(what, "param", 5)) *got = drum_param[ui.inst][atoi(what + 5) % NPARAM];
    else if (!strncmp(what, "lockv", 5))
        *got = seq_lock_get(p, (uint32_t)arg2(what + 5, 0), (uint32_t)arg2(what + 5, 1), (uint32_t)arg2(what + 5, 2));
    else if (!strncmp(what, "hits", 4)) *got = (int)drum_hits[atoi(what + 4) % NINST];
    else
        return 0;
    return 1;
}
#endif
