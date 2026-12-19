/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's screens (docs/design/block-4-ui-screens.md): HOME, the pages of the knobs, STEP EDIT, the SEQ grid, GLO,
 * the Performance FX, LFO, VELOCITY, the dialogs and the browser: what is on each and where. How it looks is the
 * theme's (view/theme.h). Included by view/views.c. */

static const char *const PAGE_NAME[NPAGE + 1] = {"ENGINE", "ENV", "FX", "STEP EDIT"};
static const char *const PFX_KNOB[16][4] = {   /* (the keys in order, 0.45) */
    {"AMOUNT", "TONE", "", ""}, {"GAIN", "TONE", "LEVEL", ""}, {"MODE", "AMOUNT", "", ""},
    {"CUTOFF", "RESO", "", ""}, {"CUTOFF", "RESO", "", ""}, {"SPEED", "MODE", "RESO", ""}, {"NOTE", "DECAY", "", ""},
    {"RATE", "VEL RMP", "PITCH", "ACCEL"}, {"RATE", "VEL RMP", "PITCH", "ACCEL"}, {"MODE", "AMOUNT", "", ""},
    {"LENGTH", "", "", ""},
    {"LENGTH", "", "", ""}, {"SIZE", "AMOUNT", "", ""}, {"SPEED", "", "", ""},
    {"AMOUNT", "DECAY", "", ""}, {"TIME", "DECAY", "", ""}};
static const char *const GLO_NAME[NGLO] = {"DELAY", "REVERB", "LO-FI", "COMP / DRIVE", "SIDECHAIN", "MIX", "DRIVE"};
static const char *const GLO_KNOB[NGLO][4] = {{"TIME", "FEEDBK", "TONE", "WOW"}, {"SIZE", "DECAY", "DAMP", "PRE"},
                                              {"BITS", "RATE", "WOW", "HISS"}, {"AMOUNT", "RELEASE", "DRIVE", "OUTPUT"},
                                              {"AMOUNT", "RELEASE", "SHAPE", "TRIGGER"}, {"LEVEL", "PAN", "WIDTH", "OUT"},
                                              {"AMOUNT", "TONE", "", "LEVEL"}};

/* ------------------------------------------------------------- pieces --- */
/* A button held that does more while held (SEQ, HOME, EDIT, LFO, GLO): after a moment, and until it is used, a hint
 * over the screen one is on, under the header: what it does held, and what letting it go does */
#define HINT_AFTER 300u
typedef struct { const char *name, *l1, *l2; uint16_t c; uint32_t id; } hint_t;

static int hold_hint(hint_t *h)
{
    uint32_t now = plat_ms(), b = ui.btn;
    if (dlg.id || (b & (b - 1u)))      /* (one button alone) */
        return 0;
    h->l2 = 0;
    if ((b >> B_SEQ & 1u) && !ui.seq_used && !ui.pend_n) {
        h->name = "SEQ";
        h->l1 = "WHITE: PATTERN ORDER   BLACK: MUTE";
        h->l2 = "SELECT: PATTERN  OCT+/-: COPY/CLEAR";
        h->c = KNOB_RGB[0];
        h->id = 1;
    } else if ((b >> B_HOME & 1u) && !ui.home_used) {
        h->name = "HOME";
        h->l1 = ui.arp ? "SELECT: THEME   OCT-/OCT+: UNDO/REDO" : "SELECT: THE LOOK (THEME)";
        h->l2 = "LET GO: THE MAIN SCREEN";
        h->c = KNOB_RGB[3];
        h->id = 2;
    } else if ((b >> B_EDIT & 1u) && !ui.edit_used) {
        h->name = "EDIT";
        h->l1 = "WHITE: PERF FX   OCT-: CLEAR ALL FX";
        h->l2 = ui.sel_step >= 0 ? "LET GO: STEP EDIT" : ui.screen == SCR_PFX ? "LET GO: BACK" : "LET GO: THE FX STEPS";
        h->c = KNOB_RGB[1];
        h->id = 3;
    } else if ((b >> B_LFO & 1u) && !ui.lfo_used && lfo_vel_ok()) {
        h->name = "LFO";
        h->l1 = lfo_ok() ? "A KNOB: AN LFO ON IT   SELECT: ON VELOCITY" : "SELECT: AN LFO ON THE VELOCITY";
        h->l2 = "LET GO: THE LFO PAGE";
        h->c = KNOB_RGB[1];
        h->id = 4;
    } else if ((b >> B_GLO & 1u) && ui.screen != SCR_BROWSE) {
        int long_ = now - ui.glo_at >= 600u;
        h->name = "GLO";
        h->l1 = long_ ? "LET GO: THE PROJECTS" : "LET GO: THE GLOBAL PAGES";
        h->l2 = long_ ? 0 : "KEEP HOLDING: THE PROJECTS";
        h->c = KNOB_RGB[2];
        h->id = long_ ? 6 : 5;
    } else {
        return 0;
    }
    {
        uint32_t k = 0;
        while (!(b >> k & 1u))
            k++;
        return now - ui.btn_at[k] >= HINT_AFTER;
    }
}

static int rec_panel_on(void)          /* REC held: REC SETUP over the screen (after a moment, or once used) */
{
    return ui.rec_down && !dlg.id && (ui.rec_used || plat_ms() - ui.rec_at >= HINT_AFTER);
}

static uint32_t hint_id(void)
{
    hint_t h;
    if (rec_panel_on())
        return 7;
    return hold_hint(&h) ? h.id : 0;
}

/* REC SETUP (REC held): over the screen one is on, under the header, its four knobs as bars in their colours, WINDOW
 * as a bracket around a step (inside left alone, outside pulled by QUANTIZE); let go, REC is on */
static void draw_rec_setup(void)
{
    static const char *const CNT[3] = {"OFF", "1 BAR", "2 BARS"};
    char v[4][12];
    const char *lab[4] = {"QUANT", "WINDOW", "COUNT", "CLICK"};
    int32_t bar[4], k, hh = 96, red = (int32_t)RGB(255, 70, 70);
    int_text(song.rec_q, v[0]);
    text_cat(v[0], "%");
    int_text(song.rec_w, v[1]);
    text_cat(v[1], song.rec_w >= 50u ? "% ALL" : "%");
    v[2][0] = 0;
    text_cat(v[2], CNT[song.rec_cnt > 2u ? 2u : song.rec_cnt]);
    if (song.rec_click) {
        int_text(song.rec_click - 1, v[3]);
        text_cat(v[3], "%");
    } else {
        v[3][0] = 0;
        text_cat(v[3], "OFF");
    }
    bar[0] = song.rec_q * 127 / 100;
    bar[1] = song.rec_w * 127 / 50;
    bar[2] = song.rec_cnt * 127 / 2;
    bar[3] = song.rec_click ? (song.rec_click - 1) * 127 / 100 : 0;
    cv_begin(240, (uint32_t)hh, C_BG);
    cv_rect(0, 0, 240, hh, mix_rgb((uint16_t)red, C_BG, 0.12f));
    cv_rect(0, 0, 4, hh, (uint16_t)red);
    cv_text(12, 2, &FONT_B, "REC SETUP", (uint16_t)red);
    for (k = 0; k < 4; k++) {
        int32_t x = 12 + k * 57;
        cv_text(x, 23, &FONT_T, lab[k], KNOB_RGB[k]);
        cv_text(x, 34, &FONT_B, v[k], C_FG);
        cv_rect(x, 52, 50, 3, C_LINE);
        cv_rect(x, 52, bar[k] * 50 / 127, 3, KNOB_RGB[k]);
    }
    {                                  /* WINDOW: a step and its bracket (left alone inside, pulled outside) */
        int32_t cx = 120, half = 40, w = (int32_t)song.rec_w * half / 50;
        cv_rect(cx - half, 66, 2 * half, 1, C_LINE);
        cv_rect(cx - 1, 61, 2, 11, C_FG);
        cv_rect(cx - w, 62, 1, 9, KNOB_RGB[1]);
        cv_rect(cx + w, 62, 1, 9, KNOB_RGB[1]);
        cv_rect(cx - w, 62, 2 * w + 1, 1, KNOB_RGB[1]);
    }
    cv_text(12, 80, &FONT_XS, play.playing ? "KEYS RECORD   LET GO: REC ON" :
            ui.arp ? "ANY KEY: START   LET GO: REC ON" : "BLACK KEY: START   LET GO: REC ON",
            mix_rgb(C_FG, C_DIM, 0.3f));
    cv_rect(0, hh - 1, 240, 1, (uint16_t)red);
    cv_blit(0, 30);
}

static void draw_hint(void)            /* over whatever screen it is, under the header */
{
    hint_t h;
    int32_t hh;
    if (!hold_hint(&h))
        return;
    hh = h.l2 ? 46 : 34;
    cv_begin(240, (uint32_t)hh, C_BG);
    cv_rect(0, 0, 240, hh, mix_rgb(h.c, C_BG, 0.16f));
    cv_rect(0, 0, 4, hh, h.c);
    cv_text(12, 2, &FONT_B, h.name, h.c);
    cv_text(12, 18, &FONT_XS, h.l1, C_FG);
    if (h.l2)
        cv_text(12, 30, &FONT_XS, h.l2, mix_rgb(C_FG, C_DIM, 0.45f));
    cv_rect(0, hh - 1, 240, 1, h.c);
    cv_blit(0, 30);
}

/* HOME / SEQ: the send being turned, over the whole screen (Ableton's automation lane): the screen under it dimmed
 * (the steps as dark blocks, the beats as faint lines), one dashed line in steps on top, until it lapses */
static void lane_strip(int32_t y0, int32_t h)
{
    const pattern_t *p = shown();
    uint32_t s, j = ui.lane, i;
    int32_t prev = -1, k;
    const int32_t top = 40, bot = 196, cw = 15;
    uint16_t lc = KNOB_RGB[ui.lane & 3u], bg = mix_rgb(lc, C_BG, 0.04f);
    cv_at(y0, h, bg);
    for (s = 4; s < NSTEP; s += 4)    /* the beats */
        cv_rect((int32_t)s * cw, 32, 1, 208, mix_rgb(lc, C_BG, 0.14f));
    if (play.playing)                  /* where it plays */
        cv_rect((int32_t)play.step * cw, 32, cw, 208, mix_rgb(lc, C_BG, 0.1f));
    for (s = 0; s < NSTEP; s++)        /* the steps, dim: the chosen instrument's lighter, the others below it */
        for (i = 0; i < NINST; i++)
            if (p->n[s][i].flags & N_ON)
                cv_rect((int32_t)s * cw + 2, i == ui.inst ? 206 : 238 - 2 * (int32_t)i, cw - 4, i == ui.inst ? 8 : 1,
                        mix_rgb(i == ui.inst ? GROUP_RGB[i] : C_DIM, C_BG, i == ui.inst ? 0.35f : 0.5f));
    for (s = 0; s < NSTEP; s++) {      /* the line: a level a step, risers between, dashed */
        int32_t v = send_heard(p, s, ui.inst, j), x = (int32_t)s * cw, y = bot - v * (bot - top) / 127;
        uint16_t c = (int)s == ui.hold_step ? C_FG : lc;
        if (prev >= 0 && prev != y)
            for (k = prev < y ? prev : y; k < (prev < y ? y : prev); k += 5)
                cv_rect(x, k, 2, 3, lc);
        for (k = 0; k < cw; k += 5)
            cv_rect(x + k, y, 3, 2, c);
        prev = y;
    }
    cv_blit(0, (uint32_t)y0);
}

static void draw_lane(void)
{
    lane_strip(32, 104);
    lane_strip(136, 104);
}

static uint32_t fx_sig(void)           /* the effects sounding (each row's), and EDIT held: a change redraws the header */
{
    uint32_t r, s = ((ui.btn >> B_EDIT & 1u) ? 1u : 0u) | hint_id() << 1;
    for (r = 0; r < NPROW; r++)
        s = s << 5 | pfx_active(r)->fx;
    return s;
}

static const char *head_right;         /* (the header last drawn: drawn again for a blinking message) */
static uint16_t head_c;

static int fx_any_on(void)
{
    uint32_t r;
    for (r = 0; r < NPROW; r++)
        if (pfx_active(r)->fx)
            return 1;
    return 0;
}

static uint32_t fxbar_n;               /* (the effects' band: its lines drawn last time, 0 none) */

static void fx_band(int both)          /* the effects sounding, over the header on any screen (0.46.1): "LP + ROLL";
                                        * running over, the next line over what is under the header, a band of its
                                        * own (drawn again over the screen each frame) */
{
    char l[2][40];
    fxbar_n = fx_lines(l, 220);
    if (fxbar_n && both)
        TH_DO(fxbar, 0, 30, l[0], 1);
    if (fxbar_n > 1u)
        TH_DO(fxbar, 30, 24, l[1], 0);
}

static int fx_band_here(void)          /* (0.47.2: the effects' band only on HOME, SEQ and PERF FX SEQ: the play's
                                        * screens; elsewhere the page's own header) */
{
    return !dlg.id && (ui.screen == SCR_HOME || ui.screen == SCR_SEQ || ui.screen == SCR_PFX);
}

static void header(const char *right, uint16_t right_c)
{
    head_right = right;
    head_c = right_c;
    head_noinst = (ui.screen == SCR_GLO || ui.screen == SCR_MIDI) && !dlg.id;   /* (GLO: the page, no instrument: 0.47.2) */
    if (fx_any_on() && fx_band_here()) {   /* the effects sounding: their band over the header */
        fx_band(1);
        return;
    }
    if (ui.btn >> B_EDIT & 1u) {
        right = "FX: WHITE KEYS";
        right_c = KNOB_RGB[1];
    }
    TH_DO(header, right, right_c);
}

static void status_line(int32_t y)
{
    cv_at(y, 20, C_BG);
    TH_DO(status, y);
    cv_blit(0, (uint32_t)y);
}

static void step_dots(int32_t y)
{
    cv_at(y, 14, C_BG);
    TH_DO(dots, y);
    cv_blit(0, (uint32_t)y);
}

static void card(int32_t k, const char *name, const char *value, uint32_t bar, int locked)
{
    if (name[0])
        TH_DO(card, k, name, value, bar, locked);
}

static void foot(int32_t y, const char *a, const char *b) { TH_DO(foot, y, a, b); }

/* the eleven as their codes, spaced as the black keys are (3 + 2 + 3 + 2 + 1), at y in the canvas.
 * STEP: a step chosen: those on it grey, the chosen in their colour, underlined; the others faint.
 * else (HOME): lit as they hit, the current one in the "chosen" colour, a muted one faint */
static void inst_codes(int32_t y, int step)
{
    const pattern_t *p = shown();
    uint32_t i;
    int32_t x = 8;
    for (i = 0; i < NINST; i++) {
        uint16_t c;
        int32_t cx;
        if (i == 3u || i == 5u || i == 8u || i == 10u)
            x += 6;
        cx = x + 8 - text_w(&FONT_T, INST_CODE(i)) / 2;
        if (step) {
            int on = ui.sel_step >= 0 && (p->n[ui.sel_step][i].flags & N_ON), ch = on && (ui.sel_mask >> i & 1u);
            c = ch ? GROUP_RGB[i] : on ? C_GRAY : C_LINE;
            if (ch)
                cv_rect(x, y + 13, 17, 2, GROUP_RGB[i]);
        } else {
            float e = loud(i, 0.12f);
            c = (shown()->mute >> i & 1u) ? C_LINE : e > 0.15f ? mix_rgb(GROUP_RGB[i], C_DIM, fm_minf(1.0f, e * 1.4f)) :
                i == ui.inst ? C_ON : C_DIM;
        }
        cv_text(cx, y, &FONT_T, INST_CODE(i), c);
        x += 19;
    }
}

/* a knob's value as it sounds now (0.42.5): playing, its automation (a lock from the step) and its LFOs on top of
 * the knob; stopped, the knob and its LFOs. Sends: P_SEND0 + j (no LFOs there) */
static uint32_t live_val(uint32_t inst, uint32_t p);
static uint32_t live_sig(uint32_t inst, uint32_t p0, uint32_t n)   /* (a change in n of them: a redraw) */
{
    uint32_t h = inst * 131u, k;
    for (k = 0; k < n; k++)
        h = h * 131u + live_val(inst, p0 + k);
    return h;
}

static uint32_t live_val(uint32_t inst, uint32_t p)
{
    int32_t v;
    if (play.playing && (drum_lock_mask[inst] >> p & 1u))
        v = drum_lock_val[inst][p];
    else
        v = p >= P_SEND0 ? drum_send[inst][p - P_SEND0] : drum_param[inst][p];
    if (p < NPARAM)
        v += drum_mod[inst][p];
    return (uint32_t)(v < 0 ? 0 : v > 127 ? 127 : v);
}

/* HOME / SEQ: the four knobs as small bars, in their colours: the sends of the chosen instrument (of the step held,
 * when one is), as they sound now */
static void knob_minis(int32_t y)
{
    static const char *const L[NSEND + 1] = {"VEL", "DLY", "REV", "LOF", "DRV"};
    uint32_t j;
    for (j = 0; j <= NSEND; j++) {     /* SELECT's velocity, then the four sends (K1-K4): the step's when one is held */
        int32_t x = 6 + (int32_t)j * 47, v;
        uint16_t c = j ? KNOB_RGB[j - 1u] : C_FG;
        if (!j) {
            const step_t *n = ui.sel_step >= 0 ? &shown()->n[ui.sel_step][ui.inst] : 0;
            v = n && (n->flags & N_ON) && n->vel ? n->vel : drum_in_vel[ui.inst];
        } else {
            v = ui.sel_step >= 0 ? send_at(shown(), (uint32_t)ui.sel_step, ui.inst, j - 1u)
                                 : (int32_t)live_val(ui.inst, P_SEND0 + j - 1u);
        }
        {
            int32_t lx = cv_text(x, y, &FONT_T, L[j], c) + 3, w = x + 42 - lx;
            cv_rect(lx, y + 6, w, 3, C_LINE);
            cv_rect(lx, y + 6, w * v / 127, 3, c);
        }
    }
}

/* -------------------------------------------------------------- HOME --- */
static void draw_home(void)
{
    look_t l;
    uint32_t now = plat_ms(), band;
    look_now(&l, now);
    if (l.freeze)
        return;
    for (band = 0; band < 2u; band++) {   /* the stage, rows 30..206, in two bands */
        int32_t y0 = 30 + (int32_t)band * 88;
        cv_at(y0, 88, C_BG);
        TH->home(&l, now);
        look_post(&l, y0, 88, now);
        cv_blit(0, (uint32_t)y0);
    }
}

static void home_foot(void)
{
    char t[24];
    cv_at(206, 34, C_BG);
    if (play.playing && !ui.arp && !ui.rec) {   /* playing: what the CPU goes on, the two heaviest and the master */
        uint32_t a = NINST, b = NINST, i;
        char u[8];
        for (i = 0; i < NINST; i++)
            if (a == NINST || drum_prof[i] > drum_prof[a]) {
                b = a;
                a = i;
            } else if (b == NINST || drum_prof[i] > drum_prof[b]) {
                b = i;
            }
        t[0] = 0;
        text_cat(t, INST_CODE(a));
        text_cat(t, " ");
        int_text(drum_prof[a], u);
        text_cat(t, u);
        text_cat(t, "  ");
        text_cat(t, INST_CODE(b));
        text_cat(t, " ");
        int_text(drum_prof[b], u);
        text_cat(t, u);
        text_cat(t, "  FX ");
        int_text(drum_prof[NINST], u);
        text_cat(t, u);
        cv_text(10, 208, &FONT_XS, t, C_GRAY);
    } else
    cv_text(10, 208, &FONT_XS, arp_entry() ? "NOTES TO THE CURSOR  SELECT / ALGO" :
                               ui.arp ? (ui.rec ? "ARP: NOTES RECORDED LIVE" : "ARP: KEYS PLAY NOTES") :
                               ui.rec ? (play.playing ? "BLACK KEYS: RECORDED LIVE" : "WHITE KEYS: STEPS") :
                               "BLACK KEYS: INSTRUMENTS", C_GRAY);
    int_text((int32_t)plat_cpu_pct(), t);
    text_cat(t, "% CPU");
    cv_text(230 - text_w(&FONT_XS, t), 208, &FONT_XS, t, C_DIM);
    knob_minis(225);                   /* (K1-K4: the sends) */
    cv_blit(0, 206);
}

/* -------------------------------------------------------------- pages --- */
/* ENV: the envelopes, the sound's whole length across the panel (the window follows DECAY / LENGTH: the shape is
 * read as a share of it, the length itself is the card's and the corner's number). LEVEL a filled shape; PITCH (the
 * engines that bend it) a dashed line on the same time; BASS: where the note is let go. Quarters marked. */
static float u7v(uint32_t v) { return (float)v * (1.0f / 127.0f); }

static void draw_curves(uint32_t inst, const uint8_t *pv, int32_t y0, int32_t h)
{
    float span = 1.0f, pitch, sp;
    int32_t x, k, px = -1, py = 0, yb = y0 + h, eng = drum_engine[inst];
    int has_pitch = eng == ENG_MEMBRANE || eng == ENG_SNARE || eng == ENG_TRASH || eng == ENG_RISER;
    char t[16];
    (void)drum_shape(inst, pv, 0.0f, &pitch, &span);
    span /= 1.2f;                      /* (drum_shape's span has a fifth of tail after the decay: the window ends at it) */
    if (eng == ENG_RISER || eng == ENG_BASS || eng == ENG_METAL || eng == ENG_CLAP)
        span *= 1.2f;
    for (k = 1; k < 4; k++)            /* the quarters */
        cv_rect(10 + 55 * k, y0, 1, h, C_LINE);
    cv_rect(10, yb, 221, 1, C_DIM);
    for (x = 0; x <= 220; x += 2) {    /* LEVEL: filled, then its edge */
        float a = fm_clampf(drum_shape(inst, pv, span * (float)x / 220.0f, &pitch, &sp), 0.0f, 1.0f);
        int32_t ay = yb - (int32_t)(a * (float)(h - 4));
        cv_rect(10 + x, ay, 2, yb - ay, mix_rgb(C_FG, C_BG, 0.14f));
        if (px >= 0)
            cv_line(px, py, 10 + x, ay, C_FG);
        px = 10 + x;
        py = ay;
    }
    if (has_pitch) {                   /* PITCH: dashed */
        int32_t ly = -1;
        for (x = 0; x <= 220; x += 3) {
            int32_t qy;
            (void)drum_shape(inst, pv, span * (float)x / 220.0f, &pitch, &sp);
            qy = yb - (int32_t)(fm_clampf(pitch, 0.0f, 1.0f) * (float)(h - 4));
            if ((x / 3) % 3 != 2 && ly >= 0)
                cv_line(10 + x - 3, ly, 10 + x, qy, KNOB_RGB[1]);
            ly = qy;
        }
    }
    if (eng == ENG_BASS) {             /* where the note is let go */
        int32_t gx = 10 + (int32_t)(220.0f * BASS_SHOWN_GATE / span);
        for (k = y0; k < yb; k += 4)
            cv_rect(gx, k, 1, 2, KNOB_RGB[2]);
        cv_text(gx > 180 ? gx - 3 - text_w(&FONT_T, "KEY UP") : gx + 3, y0, &FONT_T, "KEY UP", KNOB_RGB[2]);
    }
    cv_text(10, yb + 2, &FONT_T, "0", C_DIM);
    time_text(span * 0.5f, t);
    cv_text(120 - text_w(&FONT_T, t) / 2, yb + 2, &FONT_T, t, C_DIM);
    time_text(span, t);
    cv_text(230 - text_w(&FONT_T, t), yb + 2, &FONT_T, t, C_DIM);
    cv_text(10, y0 - 14, &FONT_XS, "LEVEL", C_FG);
    if (has_pitch)
        cv_text(60, y0 - 14, &FONT_XS, eng == ENG_RISER ? "- - RISE" : "- - PITCH", KNOB_RGB[1]);
}

/* FX: the chain drawn under its knobs, a picture a card's width: the filter's response (FILTER and RESO, under both),
 * the drive's curve with a wave going through it, the chorus as two voices swaying left and right; TRASH's RING a
 * wave times a wave; BASS: SLIDE a glide between two notes, DRIVE, SUB the octave under. The moving ones move. */
static void fx_box(int32_t k, int32_t span, int32_t *x, int32_t *w)
{
    *x = 4 + k * 59 + 2;
    *w = span * 59 - 8;
}

static void fx_filter(int32_t x, int32_t y, int32_t w, int32_t h, float fhz, float reso, uint16_t c)
{
    float kq = 2.0f - 1.9f * reso;
    int32_t i, py = 0, mid = y + h / 3;
    cv_rect(x, mid, w, 1, C_LINE);     /* (0 dB) */
    for (i = 0; i <= w; i++) {
        float f = 20.0f * fm_powf(1000.0f, (float)i / (float)w), m = 1.0f, r, dd, db;
        int32_t yy;
        if (fhz != 0.0f) {
            r = f / fm_fabsf(fhz);
            dd = (1.0f - r * r) * (1.0f - r * r) + (kq * r) * (kq * r);
            m = 1.0f / fm_sqrtf(dd);
            if (fhz > 0.0f)
                m *= r * r;
        }
        db = 6.0206f * fm_log2f(fm_maxf(m, 1e-4f));
        yy = mid - (int32_t)(fm_clampf(db, -30.0f, 18.0f) * (float)h / 48.0f);
        cv_rect(x + i, yy, 1, y + h - yy, mix_rgb(c, C_BG, 0.16f));
        if (i)
            cv_line(x + i - 1, py, x + i, yy, c);
        py = yy;
    }
    cv_text(x, y + h + 1, &FONT_T, fhz < 0.0f ? "LOW-PASS" : fhz > 0.0f ? "HIGH-PASS" : "OPEN", C_DIM);
}

static void fx_drive(int32_t x, int32_t y, int32_t w, int32_t h, float d, uint16_t c, uint32_t now)
{
    float g = 1.0f + 24.0f * d * d, b = 0.25f * d, off = fm_tanhf(b), ph = (float)(now % 100000u) * 0.004f;
    int32_t i, px = 0, py = 0, cx = x + w / 2, cy = y + h / 2;
    cv_line(x, y + h, x + w, y, C_LINE);   /* (clean: straight) */
    for (i = 0; i <= w; i++) {
        float in = 2.0f * (float)i / (float)w - 1.0f;
        float out = in + d * (0.75f * (fm_tanhf(g * in + b) - off) - in);
        int32_t yy = cy - (int32_t)(fm_clampf(out, -1.0f, 1.0f) * (float)(h / 2));
        if (i)
            cv_line(px, py, x + i, yy, c);
        px = x + i;
        py = yy;
    }
    {                                  /* a wave going through: the dot on the curve */
        float in = fm_sinf(ph), out = in + d * (0.75f * (fm_tanhf(g * in + b) - off) - in);
        disc(cx + (int32_t)(in * (float)(w / 2)), cy - (int32_t)(fm_clampf(out, -1.0f, 1.0f) * (float)(h / 2)), 2, C_FG);
    }
    cv_text(x, y + h + 1, &FONT_T, d < 0.02f ? "CLEAN" : d < 0.5f ? "WARM" : "HOT", C_DIM);
}

static void fx_chorus(int32_t x, int32_t y, int32_t w, int32_t h, float a, uint16_t c, uint32_t now)
{
    float ph = (float)(now % 100000u) * 0.0021f;
    int32_t cx = x + w / 2, k;
    cv_rect(cx, y, 1, h, C_LINE);
    cv_text(x, y, &FONT_T, "L", C_DIM);
    cv_text(x + w - 6, y, &FONT_T, "R", C_DIM);
    for (k = 0; k < 2; k++) {          /* the two copies: left and right, swaying half a turn apart */
        float sw = fm_sinf(ph + (float)k * 3.14159f);
        int32_t dx = (int32_t)(a * (float)(w / 2 - 6) * (k ? 1.0f : -1.0f) * (0.6f + 0.4f * sw));
        int32_t yy;
        for (yy = y + 12; yy < y + h; yy += 3) {
            int32_t wob = (int32_t)(a * 3.0f * fm_sinf(ph * 2.0f + (float)yy * 0.3f + (float)k));
            cv_pset(cx + dx + wob, yy, k ? c : mix_rgb(c, C_BG, 0.6f));
        }
        disc(cx + dx, y + h / 2 + 6, 2 + (int32_t)(2.0f * a), c);
    }
    disc(cx, y + h / 2 + 6, 2, C_FG);  /* (the dry one, in the middle) */
}

static void fx_ring(int32_t x, int32_t y, int32_t w, int32_t h, float a, uint16_t c, uint32_t now)
{
    float ph = (float)(now % 100000u) * 0.003f;
    int32_t i, py = 0, cy = y + h / 2;
    for (i = 0; i <= w; i++) {
        float t = (float)i / (float)w * 12.566f, s = fm_sinf(t * 1.5f + ph);
        float v = s * (1.0f - a + a * fm_sinf(t * 5.3f));
        int32_t yy = cy - (int32_t)(v * (float)(h / 2 - 2));
        if (i)
            cv_line(x + i - 1, py, x + i, yy, c);
        py = yy;
    }
}

static void fx_slide(int32_t x, int32_t y, int32_t w, int32_t h, float sl, uint16_t c)
{
    int32_t i, py = 0, lo = y + h - 6, hi = y + 6, mid = x + w / 3;
    float tau = 0.02f + 0.6f * sl * sl;
    for (i = 0; i <= w; i++) {         /* one note, then the next: the pitch goes there over SLIDE's time */
        int32_t yy = i < mid ? lo : hi + (int32_t)((float)(lo - hi) * fm_expf(-(float)(i - mid) / ((float)w * tau)));
        if (i)
            cv_line(x + i - 1, py, x + i, yy, c);
        py = yy;
    }
    cv_text(x, y + h + 1, &FONT_T, sl < 0.02f ? "JUMP" : "GLIDE", C_DIM);
}

static void fx_sub(int32_t x, int32_t y, int32_t w, int32_t h, float a, uint16_t c)
{
    int32_t i, p1 = 0, p2 = 0, cy = y + h / 2;
    for (i = 0; i <= w; i++) {
        float t = (float)i / (float)w * 12.566f;
        int32_t y1 = cy - (int32_t)(fm_sinf(t) * (float)(h / 4)), y2 = cy - (int32_t)(a * fm_sinf(t * 0.5f) * (float)(h / 2 - 2));
        if (i) {
            cv_line(x + i - 1, p1, x + i, y1, C_DIM);
            cv_line(x + i - 1, p2, x + i, y2, c);
        }
        p1 = y1;
        p2 = y2;
    }
    cv_text(x, y + h + 1, &FONT_T, "-1 OCT", C_DIM);
}

static void draw_fx_chain(uint32_t inst, const uint8_t *pv)
{
    uint32_t now = plat_ms();
    int32_t x, w, y = 66, h = 58;
    if (drum_engine[inst] == ENG_BASS) {
        fx_box(0, 1, &x, &w);
        fx_slide(x, y, w, h, u7v(pv[B_SLIDE]), KNOB_RGB[0]);
        fx_box(1, 1, &x, &w);
        fx_drive(x, y, w, h, u7v(pv[B_DRIVE]), KNOB_RGB[1], now);
        fx_box(2, 1, &x, &w);
        fx_sub(x, y, w, h, u7v(pv[B_SUB]), KNOB_RGB[2]);
    } else {
        fx_box(0, 2, &x, &w);
        fx_filter(x, y, w, h, filt_hz(pv[P_FILTER]), u7v(pv[P_RESO]), KNOB_RGB[0]);
        fx_box(2, 1, &x, &w);
        if (drum_engine[inst] == ENG_TRASH)
            fx_ring(x, y, w, h, u7v(pv[P_DRIVE]), KNOB_RGB[2], now);
        else
            fx_drive(x, y, w, h, u7v(pv[P_DRIVE]), KNOB_RGB[2], now);
    }
    fx_box(3, 1, &x, &w);
    fx_chorus(x, y, w, h, u7v(pv[P_CHORUS]), KNOB_RGB[3], now);
}

static int page_anim(void)             /* the ENGINE page: the engine's animation; FX: its chain, moving */
{
    return ui.screen == SCR_PAGE && (ui.page == PG_ENGINE || ui.page == PG_FX) && !(ui.sel_step >= 0) &&
           TH->engine;
}


static void draw_engine(uint32_t inst, const uint8_t *pv)
{
    anim_t a;
    uint32_t now = plat_ms();
    a.inst = inst;
    a.eng = drum_engine[inst];
    a.now = now;
    a.pv = pv;
    a.t = ui.hit_ms[inst] ? (float)(now - ui.hit_ms[inst]) * 0.001f : 9.0f;
    if (a.t > 9.0f)
        a.t = 9.0f;
    a.v = ui.hit_v[inst];
    a.x = 2;
    a.y = 62;
    a.w = 236;
    a.h = 80;
    TH_DO(panel, a.x, a.y, a.w, a.h, drum_engine_name(inst));
    if (a.eng < ENG_NONE)
        TH->engine(&a);
    if (a.eng < ENG_NONE && a.eng != ENG_BASS)   /* (BASS: its picture is its sound, FX in it already) */
        anim_fx_post(a.x, a.y + 12, a.w, a.h - 12, pv, a.eng, now);
    if (ui.page == PG_ENGINE) {        /* ALGO's choices, over the picture (ALGORITHM and SELECT step them) */
        const char *const *al, *const *mo;
        if (drum_algo_names(inst, pv[P_ALGO], &al, &mo))
            TH_DO(algo, a.x, a.y, a.w, a.h, al, algo_index(pv[P_ALGO]) / 3u, mo, algo_index(pv[P_ALGO]) % 3u);
    }
}

static void draw_step_edit(void)
{
    static const char *const N[4] = {"OFFSET", "ROLL", "PITCH", "VEL"};
    const pattern_t *p = shown();
    uint32_t lead = lead_inst();
    const step_t *n = &p->n[ui.sel_step < 0 ? 0 : ui.sel_step][lead];
    char t[16], u[8];
    int32_t k;
    for (k = 0; k < 4; k++) {
        uint32_t bar = 0;
        t[0] = 0;
        switch (k) {
        case 0:
            if (n->micro > 0)
                text_cat(t, "+");
            int_text(n->micro, u);
            text_cat(t, u);
            text_cat(t, "%");
            bar = (uint32_t)((n->micro + MICRO_MAX) * 127 / (2 * MICRO_MAX));
            break;
        case 1:
            if (n->roll > 1u) {
                text_cat(t, "X");
                int_text(n->roll, u);
                text_cat(t, u);
            } else {
                text_cat(t, "OFF");
            }
            bar = (uint32_t)(n->roll > 1u ? n->roll * 127u / 16u : 0u);
            break;
        case 2:
            if (n->pitch > 0)
                text_cat(t, "+");
            int_text(n->pitch, u);
            text_cat(t, u);
            text_cat(t, " ST");
            bar = (uint32_t)((n->pitch + 24) * 127 / 48);
            break;
        default:
            if (n->vel)
                int_text(n->vel, t);
            else
                text_cat(t, "KIT");
            bar = n->vel ? n->vel : drum_in_vel[lead];
        }
        card(k, N[k], t, bar, 0);
    }
}

static void draw_page(void)
{
    char t[24];
    uint32_t k, inst = lead_inst();
    uint8_t pv[NPARAM];
    int locks = ui.sel_step >= 0;
    uint32_t moved_by = 0;             /* (the knobs whose sound is moved now: automation, an LFO) */
    for (k = 0; k < NPARAM; k++) {
        pv[k] = (uint8_t)param_now(inst, k);
        if (!locks) {                  /* no step chosen: as they sound now, the knobs and pictures moving with it */
            uint32_t v = live_val(inst, k);
            if (v != pv[k])
                moved_by |= 1u << k;
            pv[k] = (uint8_t)v;
        }
    }
    cv_begin(240, 144, C_BG);
    if (ui.page == PG_STEP) {
        draw_step_edit();
        if (!step_has_hit()) {         /* nothing to edit: the knobs greyed, and why */
            uint32_t q;
            for (q = 0; q < 58u * 240u; q++)
                cv_px[q] = swap16(mix_rgb(swap16(cv_px[q]), C_BG, 0.25f));
            cv_text(10, 78, &FONT_B, ui.sel_step < 0 ? "NO STEP CHOSEN" : "NOTHING ON THIS STEP", C_GRAY);
            cv_text(10, 104, &FONT_XS, "TAP A STEP WITH A HIT", C_DIM);
            cv_text(10, 120, &FONT_XS, "OR REC + TAP TO PUT ONE THERE", C_DIM);
        }
    } else {
        for (k = 0; k < 4u; k++) {
            uint32_t p = ui.page * 4u + k;
            pinfo_t pi;
            drum_pinfo(inst, p, pv, &pi);
            pinfo_text(&pi, pv[p], t);
            card((int32_t)k, pi.name, t, pv[p], (locks && seq_lock_get(shown(), (uint32_t)ui.sel_step, inst, p) >= 0) ||
                                                (moved_by >> p & 1u));
        }
        if (ui.page == PG_FX) {
            TH_DO(panel, 2, 62, 236, 80, "");
            draw_fx_chain(inst, pv);
        } else if (page_anim()) {
            draw_engine(inst, pv);
        } else {
            TH_DO(panel, 2, 62, 236, 80, "");
            draw_curves(inst, pv, 78, 50);
        }
    }
    cv_blit(0, 34);
    cv_begin(240, 28, C_BG);
    cv_rect(0, 0, 240, 1, C_LINE);
    if (locks || ui.page == PG_STEP) { /* the step, what is on it, the chosen lit (black keys choose) */
        inst_codes(6, 1);
    } else {
        cv_text(10, 8, &FONT_XS, ui.page == PG_STEP ? "SELECT / K1: OFFSET   K2-K4: EDIT" :
                ui.page == PG_ENGINE && drum_has_algo(inst) ? "K4: ALGO + MODE  ALGORITHM: INST" :
                "K1-K4: EDIT   ALGORITHM: INSTRUMENT", C_DIM);
    }
    cv_blit(0, 178);
}

/* -------------------------------------------------------------- SEQ --- */
static void draw_seq(void)
{
    const pattern_t *p = shown();
    uint32_t band, i, s;
    const int32_t x0 = 30, cw = 13, rh = 13;
    for (band = 0; band < 2u; band++) {
        uint32_t r0 = band ? 6u : 0u, r1 = band ? NINST : 6u;
        cv_begin(240, (uint32_t)((r1 - r0) * (uint32_t)rh), C_BG);
        for (i = r0; i < r1; i++) {
            int32_t y = (int32_t)(i - r0) * rh;
            int muted = shown()->mute >> i & 1u;   /* (a muted instrument's row dark, chosen or not) */
            uint16_t lc = muted ? C_LINE : i == ui.inst ? C_ON : C_GRAY;
            cv_text(4, y, &FONT_T, INST_SHORT[i], lc);
            for (s = 0; s < NSTEP; s++) {
                int32_t x = x0 + (int32_t)s * cw;
                uint32_t f = p->n[s][i].flags;
                uint16_t gc = muted ? C_LINE : i == ui.inst && TH->cell_chosen ? C_ON : GROUP_RGB[i];
                TH_DO(cell, x, y, cw, rh, (f & N_TIE) ? CELL_TIE : (f & N_ON) ? CELL_ON : s % 4u ? CELL_OFF : CELL_OFF_BEAT,
                      gc);
                if ((f & N_ON) && p->n[s][i].roll > 1u)
                    cv_rect(x + 1, y + rh - 3, cw - 3, 1, C_FG);
                if ((int)s == ui.sel_step && (ui.sel_mask >> i & 1u))
                    frame(x, y + 1, cw - 1, rh - 2, C_ON);
            }
            if (play.playing && seq_shown() == play.pat)
                cv_rect(x0 + (int32_t)play.step * cw, (int32_t)(i - r0) * rh, cw - 1, 1, C_HIT);
            if (arp_entry() && i == ui.inst)   /* ARP entry: the cursor, on the instrument's row */
                frame(x0 + (int32_t)ui.cur * cw, (int32_t)(i - r0) * rh, cw - 1, rh, KNOB_RGB[0]);
        }
        cv_blit(0, (uint32_t)(52 + (int32_t)r0 * rh));
    }
    if (arp_entry())
        foot(198, "NOTE: TO THE CURSOR   SAME: OFF", "SELECT: CURSOR   ALGO: ERASER");
    else if (ui.sel_step < 0) {
        foot(198, ui.rec ? "WHITE: PUT / TAKE OFF   HOLD + KNOB: LOCK" : "HOLD A STEP + KNOB: LOCK IT", "");
        cv_at(214, 26, C_BG);          /* (K1-K4: the sends) */
        knob_minis(218);
        cv_blit(0, 214);
    }
    else {
        foot(198, "", "");
        cv_at(200, 40, C_BG);          /* (the step's instruments; its sends) */
        inst_codes(200, 1);
        knob_minis(220);
        cv_blit(0, 200);
    }
}

/* -------------------------------------------------------------- GLO --- */
static void pan_text(uint32_t v, char *b)   /* L 40, C, R 12 */
{
    int32_t d = (int32_t)v - 64;
    char n[6];
    b[0] = 0;
    if (!d) {
        text_cat(b, "C");
        return;
    }
    text_cat(b, d < 0 ? "L " : "R ");
    int_text(d < 0 ? -d : d, n);
    text_cat(b, n);
}

static void inst_meters(int32_t y, const uint8_t *v, int pans)   /* the eleven, a bar each, the code under it */
{
    uint32_t i;
    for (i = 0; i < NINST; i++) {
        int32_t x = 8 + (int32_t)i * 21;
        TH_DO(meter, x, y, 16, 50, v[i], GROUP_RGB[i], i == ui.inst, (int)(plat_keys() >> BLACK[i] & 1u));
        if (pans) {
            cv_rect(x, y + 54, 16, 1, C_LINE);
            cv_rect(x + (int32_t)(drum_pan[i] * 15u / 127u), y + 52, 2, 5, i == ui.inst ? C_ON : C_GRAY);
        }
        cv_text(x + 8 - text_w(&FONT_T, INST_CODE(i)) / 2, y + (pans ? 60 : 50), &FONT_T, INST_CODE(i),
                i == ui.inst ? C_ON : C_DIM);
    }
}

static void draw_mix(void)             /* MIX: the chosen instrument's level and pan; WIDTH; all eleven below */
{
    char t[48];
    uint8_t v[NINST];
    uint32_t i;
    cv_begin(240, 144, C_BG);
    int_text(drum_level[ui.inst], t); /* (100: as it is) */
    text_cat(t, "%");
    card(0, "LEVEL", t, drum_level[ui.inst], 0);
    pan_text(drum_pan[ui.inst], t);
    card(1, "PAN", t, drum_pan[ui.inst], 0);
    pct_text(glo_param[G_MIX][3], t);
    card(2, "WIDTH", t, glo_param[G_MIX][3], 0);
    card(3, "OUT", fx_mono ? "MONO" : "STEREO", fx_mono ? 0u : 127u, 0);
    for (i = 0; i < NINST; i++)
        v[i] = drum_level[i];
    inst_meters(68, v, 1);
    cv_blit(0, 34);
    {                                  /* the tempo and the swing (SELECT, ALGORITHM), as on HOME */
        char n[8];
        status_text(t);
        text_cat(t, "   ");
        int_text((int32_t)(seq_tempo() + 0.5f), n);
        text_cat(t, n);
        text_cat(t, " BPM   ");
        int_text(song.swing, n);
        text_cat(t, n);
        text_cat(t, "% SW");
    }
    foot(186, t, "K1: LEVEL  K2: PAN  K3: WIDTH  K4: OUT");
}

static void draw_glo(void)
{
    char t[24];
    uint32_t k, i, g = ui.glo_page;
    if (g == G_MIX) {
        draw_mix();
        return;
    }
    cv_begin(240, 144, C_BG);
    for (k = 0; k < 4u; k++) {
        uint32_t v = glo_param[g][k];
        if (!GLO_KNOB[g][k][0])
            continue;
        if (g == G_SC && k == 3u) {    /* TRIGGER: an instrument */
            uint32_t ti = v < NINST ? v : 0u;
            t[0] = 0;
            text_cat(t, INST_NAME[ti]);
            card((int32_t)k, GLO_KNOB[g][k], t, ti * 127u / (NINST - 1u), 0);
            continue;
        }
        if (g == G_DELAY && k == 0u) {
            static const char *const T[6] = {"1/16", "1/8", "3/16", "1/4", "3/8", "1/2"};
            t[0] = 0;
            text_cat(t, T[v * 6u / 128u]);
        } else {
            pct_text(v, t);
        }
        card((int32_t)k, GLO_KNOB[g][k], t, v, 0);
    }
    if (g != G_COMP) {                 /* the instruments' sends to it (the sidechain: how much each ducks) */
        uint8_t v[NINST];
        char n[8];
        t[0] = 0;                      /* the chosen instrument's, in numbers */
        text_cat(t, INST_NAME[ui.inst]);
        if (g == G_SC && ui.inst == (glo_param[G_SC][3] < NINST ? glo_param[G_SC][3] : 0u)) {
            text_cat(t, ": THE TRIGGER");
        } else {
            text_cat(t, g == G_SC ? " DUCKS " : " SENDS ");
            pct_text(g == G_SC ? drum_duck[ui.inst] : drum_send[ui.inst][glo_send(g)], n);
            text_cat(t, n);
        }
        cv_text(8, 62, &FONT_XS, t, GROUP_RGB[ui.inst]);
        if (g == G_SC) {               /* SIDECHAIN: how far each is turned down on the trigger's hit (AMOUNT x its
                                        * own), as a level pushed down from the top: all the way down, silent; its own
                                        * setting a line (heard once AMOUNT is up) */
            uint32_t tr = glo_param[G_SC][3] < NINST ? glo_param[G_SC][3] : 0u;
            for (i = 0; i < NINST; i++) {
                int32_t x = 8 + (int32_t)i * 21, y = 82, h = 50;
                uint32_t dep = (uint32_t)glo_param[G_SC][0] * drum_duck[i] / 127u;
                int32_t fh = (int32_t)(dep * (uint32_t)h / 127u), mh = (int32_t)(drum_duck[i] * (uint32_t)h / 127u);
                frame(x, y, 16, h, i == ui.inst ? C_ON : C_LINE);
                if (i == tr) {
                    cv_text(x + 8 - text_w(&FONT_T, "T") / 2, y + h / 2 - 6, &FONT_T, "T", GROUP_RGB[i]);
                } else {
                    if (fh > 0)
                        cv_rect(x + 1, y + 1, 14, fh > h - 2 ? h - 2 : fh, GROUP_RGB[i]);
                    if (mh > 0)
                        cv_rect(x + 1, y + (mh >= h ? h - 2 : mh), 14, 1, i == ui.inst ? C_FG : C_GRAY);
                }
                cv_text(x + 8 - text_w(&FONT_T, INST_CODE(i)) / 2, y + h, &FONT_T, INST_CODE(i),
                        i == ui.inst ? C_ON : C_DIM);
            }
            cv_blit(0, 34);
            foot(186, "GLO: NEXT PAGE   K1-K4: EDIT", "SELECT: HOW MUCH IT DUCKS");
            return;
        }
        for (i = 0; i < NINST; i++)
            v[i] = (uint8_t)(g == G_SC ? (i == (glo_param[G_SC][3] < NINST ? glo_param[G_SC][3] : 0u) ? 0u :
                                          drum_duck[i]) : drum_send[i][glo_send(g)]);   /* (the trigger: never ducked) */
        inst_meters(82, v, 0);
    }
    cv_blit(0, 34);
    foot(186, "GLO: NEXT PAGE   K1-K4: EDIT", g == G_COMP ? "ON THE WHOLE MIX" : g == G_SC ? "SELECT: HOW MUCH IT DUCKS" : "SELECT: THE SEND   BLACK: INSTRUMENT");
}

/* --------------------------------------------------- Performance FX --- */
#define PFX_SHUT 14.0f                 /* PERF FX SEQ: a closed block's height; an open one 14 + 13 a lane */
static float pfx_h[NROW] = {53.0f, PFX_SHUT, PFX_SHUT, PFX_SHUT, PFX_SHUT};   /* (each easing to its target) */
/* a row's colour: the knobs' four; SPACE between the first and the last */
#define ROW_RGB(r) ((r) < 4u ? KNOB_RGB[r] : mix_rgb(KNOB_RGB[0], KNOB_RGB[3], 0.5f))

static int pfx_ease(void)              /* one step towards the chosen block open; 1 while still moving */
{
    uint32_t r;
    int moving = 0;
    for (r = 0; r < NROW; r++) {
        float want = r == ui.pfx_row ? 14.0f + 13.0f * (float)PFX_N[r] : PFX_SHUT, d = want - pfx_h[r];
        if (d > 0.5f || d < -0.5f) {
            pfx_h[r] += d * 0.45f;
            moving = 1;
        } else {
            pfx_h[r] = want;
        }
    }
    return moving;
}

/* (0.49) a punch-in effect's knobs over the bottom of the screen: its name and WHAT (the step's, its defaults, live)
 * in a strip, the four cards under it; PERF FX SEQ stays above (the step, or the effect's name, marked) */
static int pfx_panel_on;              /* (PERF FX SEQ: a step's or an effect's knobs open over the bottom) */

static void pfx_panel(uint32_t key, const uint8_t *vv, const char *what)
{
    char t[16];
    uint32_t k;
    const uint32_t K_COLOR = pfx_key(ROW_COLOR, PK_COLOR), K_SWEEP = pfx_key(ROW_FILTER, PK_SWEEP),
                   K_RESO = pfx_key(ROW_FILTER, PK_RESO), K_ROLL3 = pfx_key(ROW_ROLL, PK_ROLL3),
                   K_ROLL = pfx_key(ROW_ROLL, PK_ROLL), K_SHUF = pfx_key(ROW_ROLL, PK_SHUFFLE),
                   K_STUT = pfx_key(ROW_ROLL, PK_STUTTER), K_REV = pfx_key(ROW_CHAOS, PK_REVERSE),
                   K_SCAT = pfx_key(ROW_CHAOS, PK_SCATTER), K_TSTOP = pfx_key(ROW_CHAOS, PK_TAPESTOP),
                   K_ECHO = pfx_key(ROW_SPACE, PK_ECHO);
    cv_begin(240, 16, C_BG);
    cv_rect(0, 0, 240, 1, ROW_RGB(pfx_key_row(key)));
    cv_text(8, 3, &FONT_XS, PFX_NAME[key], C_FG);
    cv_text(232 - text_w(&FONT_XS, what), 3, &FONT_XS, what, C_DIM);
    cv_blit(0, 174);
    cv_begin(240, 50, C_BG);
    for (k = 0; k < 4u; k++) {
        uint32_t m = pfx_kmap(key, k), v = vv[m];   /* (the card in K's place shows what K turns) */
        static const char *const NOTE[6] = {"2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16"};
        const char *note = 0;
        if (m == 0u && key == K_SWEEP)                    /* SWEEP's SPEED: 2 bars .. 1/8, in time */
            note = NOTE[v * 5u / 128u];
        else if (m == 1u && key == K_SWEEP) {             /* its MODE */
            static const char *const MD[4] = {"LP CLOSE", "LP OPEN", "HP RISE", "HP FALL"};
            note = MD[v >> 5];
        } else if (m == 0u && key == K_COLOR) {           /* COLOR's MODE */
            static const char *const CM[NCOLOR_MODE] = {"TAPE", "FLUTTER", "TUBE", "VINYL", "RADIO"};
            note = CM[v * NCOLOR_MODE / 128u];
        } else if (m == 0u && key == K_ROLL) {            /* ROLL's RATE */
            static const char *const RR[5] = {"1/32", "1/48", "1/64", "1/96", "1/128"};
            note = RR[v * 5u / 128u];
        } else if (m == 0u && key == K_SHUF) {            /* SHUFFLE's MODE */
            static const char *const SM[NSHUF_MODE] = {"RANDOM", "BACK", "HALF", "DOUBLE", "STUMBLE"};
            note = SM[v * NSHUF_MODE / 128u];
        } else if (m == 0u && key == K_ROLL3) {           /* ROLL 3's RATE */
            static const char *const R3[3] = {"1/8T", "1/16T", "1/32T"};
            note = R3[v * 3u / 128u];
        } else if (m == 0u && key == K_RESO) {            /* RESONATOR's NOTE: C2 .. C6 */
            static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            uint32_t nn = v * 49u / 128u;
            t[0] = 0;
            text_cat(t, NN[nn % 12u]);
            int_text((int32_t)(2u + nn / 12u), t + 8);
            text_cat(t, t + 8);
            card((int32_t)k, PFX_KNOB[key][m], t, v, 0);
            continue;
        } else if (m == 0u && key == K_TSTOP)             /* TAPE STOP: 1 bar .. 1/16 */
            note = NOTE[1u + v * 5u / 128u];
        else if (m == 0u && key == K_STUT) {              /* STUTTER's LENGTH: 1/8 .. 1/256 (0.48) */
            static const char *const R8[6] = {"1/8", "1/16", "1/32", "1/64", "1/128", "1/256"};
            note = R8[v * 6u / 128u];
        } else if (m == 0u && key == K_REV) {             /* REVERSE's LENGTH */
            static const char *const RV[3] = {"1/16", "1/8", "1/4"};
            note = RV[v * 3u / 128u];
        } else if (m == 0u && key == K_SCAT) {            /* SCATTER's SIZE */
            static const char *const SC[3] = {"1/16", "1/32", "1/64"};
            note = SC[v * 3u / 128u];
        } else if (m == 0u && key == K_ECHO) {            /* ECHO's TIME */
            static const char *const ET[4] = {"1/32", "1/16", "1/8", "1/4"};
            note = ET[v * 4u / 128u];
        }
        if (note) {
            t[0] = 0;
            text_cat(t, note);
        } else {
            pct_text(v, t);
        }
        card((int32_t)k, PFX_KNOB[key][m], t, v, 0);
    }
    cv_blit(0, 190);
}

static void draw_pfx(void)
{
    const pattern_t *p = shown();
    uint32_t r, s;
    const fxstep_t *ed = ui.pfx_edit >= 0 ? &p->fx[ui.pfx_edit][ui.pfx_row] : 0;   /* (0.50: the cursor's step) */
    int cur = ed && ui.pfx_key < 0 && !(ui.btn >> B_EDIT & 1u), held = cur && (ed->fx & 0x7Fu);   /* (0.42.7: a step's effect opened, its knobs; a live one held: the blocks
                                        * stay, the header names it) */
    int def = ui.pfx_def >= 0 && !(ui.btn >> B_EDIT & 1u);   /* (0.46: a key's effect's defaults opened) */
    cv_begin(240, 144, C_BG);
    {                                  /* PERFORMANCE FX SEQ: the recorded effects on the steps */
        int32_t y = 2;                 /* the four blocks: the chosen one opened (a lane for each of its four effects,
                                        * by name), the others a lane each; a muted block grey */
        for (r = 0; r < NROW; r++) {
            int32_t hh = (int32_t)(pfx_h[r] + 0.5f), lanes = (hh - 14) / 13, sel = r == ui.pfx_row, off = p->fx_off >> r & 1u;
            uint16_t bc = off ? C_DIM : ROW_RGB(r);
            if (sel)
                cv_rect(0, y, 240, hh, mix_rgb(ROW_RGB(r), C_BG, off ? 0.04f : 0.1f));
            cv_rect(0, y, 3, hh, sel ? bc : mix_rgb(bc, C_BG, 0.5f));
            if (lanes >= 1) {          /* opened: its name, then a lane an effect */
                uint32_t e;
                cv_text(7, y + 1, &FONT_T, PFX_ROW[r], off ? C_DIM : C_FG);
                if (off)
                    cv_text(7 + text_w(&FONT_T, PFX_ROW[r]) + 6, y + 1, &FONT_T, "MUTED", C_DIM);
                for (e = 0; e < PFX_N[r] && (int32_t)e < lanes; e++) {
                    int32_t ly = y + 14 + (int32_t)e * 13;
                    uint32_t used = 0;
                    for (s = 0; s < NSTEP; s++)
                        used |= (p->fx[s][r].fx & 0x7Fu) == e + 1u;
                    if (def && pfx_key(r, e + 1u) == (uint32_t)ui.pfx_def) {   /* (0.49: its defaults open: marked) */
                        cv_rect(5, ly - 1, 49, 13, ROW_RGB(r));
                        cv_text(7, ly, &FONT_T, PFX_NAME[pfx_key(r, e + 1u)], C_BG);
                    } else
                        cv_text(7, ly, &FONT_T, PFX_NAME[pfx_key(r, e + 1u)], used ? (off ? C_DIM : C_FG) : C_DIM);
                    for (s = 0; s < NSTEP; s++) {
                        int32_t x = 56 + (int32_t)s * 11 + (int32_t)(s / 4u);
                        if ((p->fx[s][r].fx & 0x7Fu) == e + 1u) {
                            if (p->fx[s][r].fx & FX_MUTE)   /* (muted: its outline only) */
                                frame(x, ly + 1, 9, 10, mix_rgb(bc, C_BG, 0.6f));
                            else
                                cv_rect(x, ly + 1, 9, 10, bc);
                        } else
                            cv_rect(x + 4, ly + 5, 1, 1, s % 4u ? C_LINE : C_DIM);
                        if (ed && sel && (int)s == ui.pfx_edit && e == 0u)   /* (0.50: the cursor, over the group) */
                            frame(x - 2, y + 12, 13, hh - 14, ui.rec ? RGB(255, 60, 52) : C_HIT);
                    }
                }
            } else {                   /* closed: its name, its effects in one lane (each its own shade) */
                cv_text(7, y + (hh - 12) / 2, &FONT_T, PFX_ROW[r], off ? C_DIM : C_GRAY);   /* (FONT_T: 12 high) */
                for (s = 0; s < NSTEP; s++) {
                    uint32_t e = p->fx[s][r].fx & 0x7Fu;
                    int32_t x = 56 + (int32_t)s * 11 + (int32_t)(s / 4u), cy = y + hh / 2;
                    if (e && (p->fx[s][r].fx & FX_MUTE))
                        frame(x, cy - 3, 9, 6, mix_rgb(bc, C_BG, 0.5f));
                    else if (e)
                        cv_rect(x, cy - 3, 9, 6, mix_rgb(bc, C_BG, 1.0f - 0.18f * (float)(e - 1u)));
                    else
                        cv_rect(x + 4, cy, 1, 1, s % 4u ? C_LINE : C_DIM);
                }
            }
            if (play.playing)
                cv_rect(56 + (int32_t)play.step * 11 + (int32_t)(play.step / 4u), y + hh - 2, 9, 2, C_HIT);
            y += hh + 3;
        }
    }
    cv_blit(0, 34);
    pfx_panel_on = def || cur || ui.pfx_key >= 0;
    if (ui.pfx_key >= 0)               /* (an effect held: its defaults, drawn last over everything: frame()) */
        ;
    else if (def)
        pfx_panel((uint32_t)ui.pfx_def, ui.pfx_mem[ui.pfx_def], "DEFAULTS");
    else if (cur && !held) {           /* (the cursor on a step with nothing in the group) */
        char st[12], sn[4];
        st[0] = 0;
        text_cat(st, "STEP ");
        int_text(ui.pfx_edit + 1, sn);
        text_cat(st, sn);
        cv_begin(240, 16, C_BG);
        cv_rect(0, 0, 240, 1, ROW_RGB(ui.pfx_row));
        cv_text(8, 3, &FONT_XS, PFX_ROW[ui.pfx_row], C_FG);
        cv_text(232 - text_w(&FONT_XS, st), 3, &FONT_XS, st, C_DIM);
        cv_blit(0, 174);
        cv_begin(240, 50, C_BG);
        cv_text(8, 8, &FONT_XS, ui.rec ? "REC: ALGORITHM ERASES WHAT IT PASSES" : "NO EFFECT HERE", C_DIM);
        cv_text(8, 26, &FONT_XS, "WHITE KEY HELD: PLAY AN EFFECT", C_DIM);
        cv_blit(0, 190);
    } else if (held) {
        char st[12], sn[4];
        st[0] = 0;
        text_cat(st, (ed->fx & FX_MUTE) ? "MUTED " : "STEP ");
        int_text(ui.pfx_edit + 1, sn);
        text_cat(st, sn);
        pfx_panel(pfx_key(ui.pfx_row, ed->fx & 0x7Fu), ed->v, st);
    } else
        foot(186, ui.rec ? "WHITE: PLAY FX   ALGO: ERASE" : "WHITE: PLAY FX   ALGO: STEP",
             "PRESETS: MUTE   OCT- HELD: CLEAR");
}

/* ------------------------------------------------ folders (LFO, AUTOMATION) --- */
/* As PERF FX SEQ's blocks: a list of folders, the chosen one opened (easing open while the others close to a line
 * each), scrolled so that it is in sight however many there are */
#define ACC_N 16
#define ACC_SHUT 15.0f
#define ACC_OPEN 80.0f
typedef struct { float h[ACC_N]; } acc_t;
static acc_t lfo_acc, auto_acc;

static int acc_ease(acc_t *a, int n, int sel)   /* one step towards the chosen open; 1 while still moving */
{
    int r, moving = 0;
    for (r = 0; r < n && r < ACC_N; r++) {
        float want = r == sel ? ACC_OPEN : ACC_SHUT, d = want - a->h[r];
        if (a->h[r] < 1.0f)
            a->h[r] = ACC_SHUT;        /* (new: shut at first) */
        if (d > 0.5f || d < -0.5f) {
            a->h[r] += d * 0.45f;
            moving = 1;
        } else {
            a->h[r] = want;
        }
    }
    for (; r < ACC_N; r++)
        a->h[r] = 0.0f;
    return moving;
}

static int32_t acc_top(const acc_t *a, int n, int sel)   /* the scroll: the chosen (and the one before) in sight */
{
    int32_t total = 0, ys = 0, r, off;
    for (r = 0; r < n && r < ACC_N; r++) {
        if (r == sel)
            ys = total;
        total += (int32_t)(a->h[r] + 0.5f) + 3;
    }
    if (total <= 142)
        return 0;
    off = ys - (sel > 0 ? 18 : 0);
    if (off > total - 142)
        off = total - 142;
    return off < 0 ? 0 : off;
}

static void acc_row(int32_t y, int32_t hh, int sel, uint16_t c)   /* a folder's frame: tinted when chosen */
{
    if (sel)
        cv_rect(0, y, 240, hh, mix_rgb(c, C_BG, 0.1f));
    cv_rect(0, y, 3, hh, sel ? c : mix_rgb(c, C_BG, 0.5f));
}

/* -------------------------------------------------------------- LFO --- */
static void lfo_rate_text(uint32_t r, char *b)
{
    static const char *const SYNC[8] = {"4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/32"};
    b[0] = 0;
    if (r < 64u) {
        text_cat(b, SYNC[r / 8u]);
    } else {
        float hz = lfo_rate_hz(r);
        int32_t c = (int32_t)(hz * 100.0f + 0.5f);
        char t[8];
        int_text(c / 100, b);
        text_cat(b, ".");
        int_text(c % 100 / 10, t);
        text_cat(b, t);
        text_cat(b, "HZ");
    }
}

static void draw_lfo(void)
{
    static const char *const SHAPE[NSHAPE] = {"SINE", "TRI", "SAW UP", "SAW DN", "SQUARE", "S&H", "ENV"};
    int idx[NLFO], n = lfo_list(idx), i, sel = ui.lfo_sel < n ? ui.lfo_sel : n - 1;
    char t[24], u[8];
    cv_begin(240, 144, C_BG);
    if (!n) {
        cv_text(10, 40, &FONT_B, "NO LFO HERE YET", C_GRAY);
        cv_text(10, 70, &FONT_XS, "HOLD LFO AND TURN A KNOB", C_DIM);
        cv_text(10, 86, &FONT_XS, "ON ENGINE / ENV / FX: ITS PARAMETER", C_DIM);
        cv_text(10, 102, &FONT_XS, "GETS AN LFO; SELECT: THE VELOCITY'S", C_DIM);
    } else {
        uint8_t pv[NPARAM];
        int32_t y;
        for (i = 0; i < NPARAM; i++)
            pv[i] = drum_param[ui.inst][i];
        y = 2 - acc_top(&lfo_acc, n, sel);
        for (i = 0; i < n && i < ACC_N; i++) {   /* a folder an LFO: its target and reach; opened, its wave and four */
            const lfo_t *l = &song.lfo[idx[i]];
            int32_t hh = (int32_t)(lfo_acc.h[i] + 0.5f), x, py = 0;
            pinfo_t pi;
            if (y + hh > 0 && y < 144) {
                acc_row(y, hh, i == sel, KNOB_RGB[1]);
                drum_pinfo(ui.inst, l->param, pv, &pi);
                t[0] = 0;
                text_cat(t, l->param == P_VELMOD ? "VELOCITY" : pi.name);
                if (y >= 0 && y < 132)
                    cv_text(9, y + 1, &FONT_T, t, i == sel ? C_FG : C_GRAY);
                t[0] = 0;
                if (l->step == LFO_ALL) {
                    text_cat(t, "ALL STEPS");
                } else {
                    text_cat(t, "STEP ");
                    int_text(l->step + 1, u);
                    text_cat(t, u);
                }
                if (y >= 0 && y < 132)
                    cv_text(96, y + 1, &FONT_T, t, i == sel ? KNOB_RGB[2] : C_DIM);
                if (hh < 60) {         /* shut: its shape and rate on its line */
                    t[0] = 0;
                    text_cat(t, SHAPE[l->shape]);
                    text_cat(t, " ");
                    lfo_rate_text(l->rate, u);
                    text_cat(t, u);
                    if (y >= 0 && y < 132)
                        cv_text(236 - text_w(&FONT_T, t), y + 1, &FONT_T, t, C_DIM);
                } else {               /* open: the wave, and RATE SHAPE DEPTH TARGET in the knobs' colours */
                    int32_t mid = y + 44, amp = (int32_t)(4 + l->depth * 18u / 127u);
                    static const char *const LBL[4] = {"RATE", "SHAPE", "DEPTH", "TARGET"};
                    uint32_t dir = song.lfo_dir[idx[i]];
                    float b = l->shape == SH_ENV ? 0.0f : ((float)dir - 64.0f) * (1.0f / 63.0f);
                    b = b > 1.0f ? 1.0f : b < -1.0f ? -1.0f : b;
                    cv_rect(10, mid, 116, 1, C_LINE);   /* (the knob's value: the line; the wave around it, its way) */
                    t[0] = 0;
                    if (dir == 64u)
                        text_cat(t, "BOTH WAYS");
                    else {
                        text_cat(t, dir < 64u ? "DOWN " : "UP ");
                        int_text((int32_t)((dir < 64u ? 64u - dir : dir - 64u) * 100u / 63u), u);
                        if ((dir < 64u ? 64u - dir : dir - 64u) >= 63u)
                            u[0] = 0, text_cat(t, "ONLY");
                        else
                            text_cat(t, u), text_cat(t, "%");
                    }
                    cv_text(10, y + 66, &FONT_T, t, KNOB_RGB[1]);
                    for (x = 0; x <= 116; x++) {
                        float w = lfo_wave(l->shape, (float)x / 58.0f - (float)(x / 58), (uint32_t)x / 14u);
                        w = w * (1.0f - 0.5f * (b < 0.0f ? -b : b)) + 0.5f * b;
                        int32_t wy = mid - (int32_t)(w * (float)amp);
                        if (x && wy > y + 14 && py > y + 14)
                            cv_line(10 + x - 1, py, 10 + x, wy, KNOB_RGB[1]);
                        py = wy;
                    }
                    for (x = 0; x < 4; x++) {
                        int32_t ly = y + 17 + x * 15;
                        t[0] = 0;
                        if (x == 0)
                            lfo_rate_text(l->rate, t);
                        else if (x == 1)
                            text_cat(t, SHAPE[l->shape]);
                        else if (x == 2)
                            pct_text(l->depth, t);
                        else
                            text_cat(t, l->param == P_VELMOD ? "VEL" : pi.name);
                        cv_text(138, ly, &FONT_T, LBL[x], KNOB_RGB[x]);
                        cv_text(186, ly, &FONT_T, t, C_FG);
                    }
                }
            }
            y += hh + 3;
        }
    }
    cv_blit(0, 34);
    foot(186, "SELECT: LFO  K1-K4: EDIT  ALGO: WAY", "OCT-: DELETE   OCT+: BACK");
}

/* ------------------------------------------------------- AUTOMATION --- */
static const char *auto_name(uint32_t prm)   /* a lane's name: the knob's, or the send's */
{
    uint8_t pv[NPARAM];
    pinfo_t pi;
    uint32_t i;
    if (prm >= P_SEND0)
        return SEND_NAME[(prm - P_SEND0) % NSEND];
    for (i = 0; i < NPARAM; i++)
        pv[i] = drum_param[ui.inst][i];
    drum_pinfo(ui.inst, prm, pv, &pi);
    return pi.name;
}

static void draw_auto(void)
{
    const pattern_t *p = shown();
    uint8_t prm[NLOCKP];
    int n = auto_list(prm), sel = ui.auto_sel < n ? ui.auto_sel : n - 1, i;
    char t[24], u[8];
    cv_begin(240, 144, C_BG);
    if (!n) {
        cv_text(10, 34, &FONT_B, "NO AUTOMATION YET", C_GRAY);
        cv_text(10, 64, &FONT_XS, "REC + PLAY: TURN ANY KNOB OF THE", C_DIM);
        cv_text(10, 80, &FONT_XS, "INSTRUMENT (ENGINE / ENV / FX, SENDS):", C_DIM);
        cv_text(10, 96, &FONT_XS, "IT IS WRITTEN ON THE STEPS AS THEY PLAY", C_DIM);
    } else {
        uint32_t st = ui.auto_step % NSTEP, s;
        int32_t y = 2 - acc_top(&auto_acc, n, sel);
        for (i = 0; i < n && i < ACC_N; i++) {   /* a folder a lane: its name and steps; opened, its values */
            uint32_t a = prm[i], base = (uint32_t)auto_base(a);
            uint16_t c = a >= P_SEND0 ? KNOB_RGB[(a - P_SEND0) & 3u] : KNOB_RGB[(a / 4u) & 3u];
            int32_t hh = (int32_t)(auto_acc.h[i] + 0.5f), cnt = 0;
            for (s = 0; s < NSTEP; s++)
                cnt += seq_lock_get(p, s, ui.inst, a) >= 0;
            if (y + hh > 0 && y < 144) {
                acc_row(y, hh, i == sel, c);
                if (y >= 0 && y < 132) {
                    cv_text(9, y + 1, &FONT_T, auto_name(a), i == sel ? C_FG : C_GRAY);
                    t[0] = 0;
                    int_text(cnt, u);
                    text_cat(t, u);
                    text_cat(t, cnt == 1 ? " STEP" : " STEPS");
                    cv_text(236 - text_w(&FONT_T, t), y + 1, &FONT_T, t, i == sel ? c : C_DIM);
                }
                if (hh < 60) {         /* shut: its steps as small marks on its line */
                    for (s = 0; s < NSTEP && y >= 0 && y < 132; s++)
                        if (seq_lock_get(p, s, ui.inst, a) >= 0)
                            cv_rect(96 + (int32_t)s * 5, y + 5, 3, 4, mix_rgb(c, C_BG, 0.6f));
                } else {               /* open: the chosen step and its value, the lane as bars, the kit's a line */
                    int32_t v = seq_lock_get(p, st, ui.inst, a), by = y + 72 - (int32_t)(base * 40u / 127u);
                    uint32_t w = v >= 0 ? (uint32_t)v : base;
                    t[0] = 0;
                    text_cat(t, "STEP ");
                    int_text((int32_t)st + 1, u);
                    text_cat(t, u);
                    cv_text(9, y + 16, &FONT_T, t, C_FG);
                    t[0] = 0;
                    if (a < NPARAM) {
                        uint8_t pv[NPARAM];
                        pinfo_t pi;
                        uint32_t j;
                        for (j = 0; j < NPARAM; j++)
                            pv[j] = drum_param[ui.inst][j];
                        pv[a] = (uint8_t)w;
                        drum_pinfo(ui.inst, a, pv, &pi);
                        pinfo_text(&pi, w, t);
                    } else {
                        pct_text(w, t);
                    }
                    if (v < 0)
                        text_cat(t, " (KIT)");
                    cv_text(60, y + 16, &FONT_T, "VALUE", KNOB_RGB[0]);
                    cv_text(100, y + 16, &FONT_T, t, C_FG);
                    for (s = 0; s < NSTEP; s++) {
                        int32_t x = 8 + (int32_t)s * 14, q = seq_lock_get(p, s, ui.inst, a);
                        if (q >= 0) {
                            int32_t h = 2 + q * 38 / 127;
                            cv_rect(x, y + 72 - h, 11, h, s == st ? C_FG : c);
                        } else {
                            cv_rect(x, by, 11, 1, s == st ? C_FG : s % 4u ? C_LINE : C_DIM);
                        }
                        if (s == st)
                            cv_rect(x, y + 74, 11, 2, C_FG);
                        if (play.playing && s == play.step)
                            cv_rect(x, y + 77, 11, 2, C_HIT);
                    }
                }
            }
            y += hh + 3;
        }
    }
    cv_blit(0, 34);
    foot(186, "WHITE: STEP  K1: VALUE  K2: TARGET", "SELECT: LANE  OCT-: DEL  OCT+: BACK");
}

/* ----------------------------------------------------------- EXPORT --- */
static void draw_export(void)          /* the chain played out an instrument at a time, for recording stems */
{
    uint32_t m = seq_export_mask(), i, n = 0, k = 0, steps = (uint32_t)song.chain_len * NSTEP + 1u;
    char t[32], u[8];
    int32_t x, y;
    cv_begin(240, 144, C_BG);
    for (i = 0; i < NINST; i++)
        n += m >> i & 1u;
    if (seq_exp_on) {                  /* playing out: which one, how far */
        uint32_t cur = seq_exp_inst;
        for (i = 0; i < NINST && i <= cur; i++)
            k += m >> i & 1u;
        cv_text(10, 6, &FONT_XS, "PLAYING OUT", C_DIM);
        cv_text(10, 22, &FONT_B, cur < NINST ? INST_NAME[cur] : "THE LAST TAIL", cur < NINST ? KNOB_RGB[0] : C_GRAY);
        t[0] = 0;
        text_cat(t, "TRACK ");
        int_text((int32_t)(cur < NINST ? k : n), u);
        text_cat(t, u);
        text_cat(t, " OF ");
        int_text((int32_t)n, u);
        text_cat(t, u);
        cv_text(10, 52, &FONT_T, t, C_FG);
        {                              /* the chain's progress */
            uint32_t at = play.playing ? (uint32_t)play.chain_i * NSTEP + play.step + 1u : 0u;
            cv_rect(10, 72, 220, 6, C_LINE);
            cv_rect(10, 72, (int32_t)(220u * at / steps), 6, KNOB_RGB[0]);
        }
        cv_text(10, 92, &FONT_XS, "KEEP RECORDING UNTIL IT STOPS", C_DIM);
    } else {
        uint32_t ms = (uint32_t)(60000.0f / ((float)song.bpm * 4.0f) * (float)(steps * n + 1u));
        cv_text(10, 4, &FONT_T, "EACH TRACK ALONE, ONE AFTER ANOTHER", C_FG);
        x = 10;
        y = 22;
        for (i = 0; i < NINST; i++) {  /* the ones that will play, in order */
            const char *nm = INST_NAME[i];
            int32_t w = text_w(&FONT_T, nm) + 8;
            if (x + w > 232) {
                x = 10;
                y += 13;
            }
            cv_text(x, y, &FONT_T, nm, (m >> i & 1u) ? KNOB_RGB[0] : C_DIM);
            x += w;
        }
        y += 18;
        t[0] = 0;
        text_cat(t, "CHAIN");
        for (i = 0; i < song.chain_len && i < 8u; i++) {
            text_cat(t, " ");
            int_text(song.chain[i] + 1, u);
            text_cat(t, u);
        }
        if (song.chain_len > 8u)
            text_cat(t, " ...");
        cv_text(10, y, &FONT_T, t, C_FG);
        t[0] = 0;
        int_text((int32_t)n, u);
        text_cat(t, u);
        text_cat(t, n == 1 ? " TRACK, " : " TRACKS, ");
        int_text((int32_t)(ms / 60000u), u);
        text_cat(t, u);
        text_cat(t, ":");
        if (ms / 1000u % 60u < 10u)
            text_cat(t, "0");
        int_text((int32_t)(ms / 1000u % 60u), u);
        text_cat(t, u);
        cv_text(10, y + 14, &FONT_T, t, C_FG);
        cv_text(10, y + 32, &FONT_XS, "CLICK, 1 STEP OF SILENCE, THE CHAIN", C_DIM);
        t[0] = 0;
        text_cat(t, "NEW TRACK EVERY ");
        int_text((int32_t)steps, u);
        text_cat(t, u);
        text_cat(t, " STEPS");
        cv_text(10, y + 46, &FONT_XS, t, C_DIM);
    }
    cv_blit(0, 34);
    foot(186, seq_exp_on ? "OCT- OR PLAY: STOP" : "RECORD THE OUTPUT, THEN OCT+: START",
         seq_exp_on ? "" : "GLO: NEXT PAGE");
}

/* -------------------------------------------------------------- MIDI --- */
static void draw_midi(void)            /* MIDI (0.52): how the clock coming in is followed; the device's setting */
{
    char t[32], n[8];
    cv_begin(240, 144, C_BG);
    card(0, "SYNC", ui.midi_sync ? "CLOCK" : "FULL", ui.midi_sync ? 127u : 0u, 0);
    card(1, "START ON", ui.midi_bar ? "BAR" : "BEAT", ui.midi_bar ? 127u : 0u, 0);
    t[0] = 0;
    if (ui.midi_ofs > 0)
        text_cat(t, "+");
    int_text(ui.midi_ofs, n);
    text_cat(t, n);
    text_cat(t, " MS");
    card(3, "OFFSET", t, (uint32_t)((ui.midi_ofs + 30) * 127 / 60), 0);
    t[0] = 0;
    if (mc.have) {
        text_cat(t, "CLOCK IN: ");
        int_text((int32_t)(mc.bpm + 0.5f), n);
        text_cat(t, n);
        text_cat(t, " BPM");
    } else
        text_cat(t, "NO CLOCK COMING IN");
    cv_text(10, 70, &FONT_T, t, mc.have ? KNOB_RGB[0] : C_DIM);
    if (ui.midi_sync) {
        cv_text(10, 90, &FONT_XS, "CLOCK ONLY: ITS TEMPO", C_FG);
        cv_text(10, 104, &FONT_XS, ui.midi_bar ? "PLAY: ON ITS NEXT BAR" : "PLAY: ON ITS NEXT BEAT", C_FG);
        cv_text(10, 118, &FONT_XS, "ITS START / STOP: WHERE THE BEAT IS", C_DIM);
        if (ui.midi_armed)
            cv_text(10, 132, &FONT_XS, "WAITING FOR IT...", KNOB_RGB[2]);
    } else {
        cv_text(10, 90, &FONT_XS, "FULL: ITS TEMPO, START, STOP", C_FG);
        cv_text(10, 104, &FONT_XS, "IT PLAYS AND STOPS THE SEQUENCE", C_DIM);
    }
    cv_blit(0, 34);
    foot(186, "K1: SYNC  K2: START ON  K4: OFFSET", "GLO: NEXT PAGE");
}

/* ---------------------------------------------------------- VELOCITY --- */
static void draw_vel(void)
{
    static const char *const LV[3] = {"LOW", "MID", "HIGH"};
    char t[24], u[8];
    int32_t k, s;
    cv_begin(240, 144, C_BG);
    int_text(vg.shape + 1, t);
    text_cat(t, "/");
    int_text(NSHAPE_V, u);
    text_cat(t, u);
    card(0, "SHAPE", t, vg.shape * 127u / (NSHAPE_V - 1u), 0);
    for (k = 1; k < 4; k++) {
        int_text(vg.lv[3 - k], t);
        card(k, LV[3 - k], t, vg.lv[3 - k], 0);
    }
    cv_text(8, 60, &FONT_S, VSHAPE_NAME[vg.shape], KNOB_RGB[0]);
    for (s = 0; s < (int32_t)NSTEP; s++) {     /* the shape as dots (OP-1 Field style): a hit that has the shape's
                                                 * velocity and timing filled, one changed elsewhere since a ring; under
                                                 * each hit, where it now plays (its OFFSET, a step 14 px) */
        const step_t *n = &song.pat[vg.pat].n[s][vg.inst];
        int32_t cx = 16 + s * 14, lv = VSHAPE[vg.shape][s] - '0';
        int hit = n->flags & N_ON, follows = vg_follows((uint32_t)s);
        uint16_t c = hit ? KNOB_RGB[3 - lv] : C_LINE;
        disc(cx, 92, 2 + lv * 2, c);
        if (!follows)
            disc(cx, 92, lv * 2, C_BG);
        if (hit) {
            cv_rect(cx, 104, 1, 3, C_LINE);
            cv_rect(cx + n->micro * 7 / 50 - 1, 103, 3, 5, n->micro ? C_FG : C_GRAY);
        }
        if (play.playing && play.pat == vg.pat && (uint32_t)s == play.step)
            cv_rect(cx - 5, 110, 10, 2, C_HIT);
    }
    t[0] = 0;                          /* RUSHING OR DRAGGING?! */
    if (!vg.shift) {
        text_cat(t, "ON TIME");
    } else {
        text_cat(t, vg.shift < 0 ? "RUSHING " : "DRAGGING ");
        if (vg.shift > 0)
            text_cat(t, "+");
        int_text(vg.shift, u);
        text_cat(t, u);
        text_cat(t, "%");
    }
    cv_text(8, 120, &FONT_XS, t, vg.shift ? C_FG : C_GRAY);
    cv_rect(150, 126, 80, 1, C_LINE);
    cv_rect(190, 122, 1, 9, C_DIM);
    if (vg.human)                      /* RANDOM: the spread around it */
        cv_rect(190 + (vg.shift - vg.human) * 3 / 4, 125, vg.human * 3 / 2 + 1, 3, mix_rgb(KNOB_RGB[2], C_BG, 0.6f));
    cv_rect(190 + vg.shift * 3 / 4 - 1, 121, 3, 11, vg.shift < 0 ? KNOB_RGB[1] : vg.shift > 0 ? KNOB_RGB[3] : C_GRAY);
    t[0] = 0;                          /* RANDOM, under it */
    text_cat(t, "RANDOM ");
    if (vg.human) {
        text_cat(t, "+/-");
        int_text(vg.human, u);
        text_cat(t, u);
        text_cat(t, "%");
    } else {
        text_cat(t, "OFF");
    }
    cv_text(8, 132, &FONT_XS, t, vg.human ? KNOB_RGB[2] : C_GRAY);
    cv_rect(150, 138, 80, 1, C_LINE);  /* (0 .. 48 %, from the left) */
    cv_rect(150, 137, vg.human * 80 / 48, 3, KNOB_RGB[2]);
    cv_blit(0, 34);
    foot(186, "SELECT: RUSH / DRAG   ALGO: RANDOM", "OCT+: APPLY   OCT-: CANCEL   K1: SHAPE");
}

/* ----------------------------------------------------------- dialogs --- */
static void draw_browse(void)
{
    uint8_t ids[NSLOT + 1];
    int np = br_projects(ids), i, used = 0, first = ui.br_proj > 5 ? ui.br_proj - 5 : 0;
    char t[40], n[8];
    cv_begin(240, 144, C_BG);
    cv_text(8, 4, &FONT_XS, "PROJECTS", KNOB_RGB[0]);
    for (i = first; i <= np && i < first + 6; i++) {   /* the projects, then NEW PROJECT */
        int32_t y = 22 + (i - first) * 18;
        int working = i < np && ids[i] == proj_id;
        t[0] = 0;
        if (i == np) {
            text_cat(t, "+ NEW PROJECT");
        } else {
            text_cat(t, "PROJECT ");
            int_text(ids[i] + 1, n);
            text_cat(t, n);
        }
        TH_DO(row, y, i == ui.br_proj, t,
              i < np ? (working ? (slot_of(proj_id) < 0 ? "NEW, WORKING ON" : "WORKING ON") : "SAVED") : 0,
              working ? KNOB_RGB[2] : C_DIM);
    }
    for (i = 0; i < (int)NSLOT; i++)
        used += slot_head[i].kind != SK_NONE;
    t[0] = 0;
    int_text(used, t);
    text_cat(t, "/13 PROJECTS   ");
    int_text(kit_count(), n);
    text_cat(t, n);
    text_cat(t, "/16 KITS");
    cv_text(8, 130, &FONT_T, t, C_DIM);
    cv_blit(0, 34);
    foot(186, "SELECT: PROJECT (EACH SAVES ITSELF)", "OCT+: LOAD   OCT-: DELETE   HOME: BACK");
}

/* PRESET turned: the kits, over the screen one was on: this kit, then the library's (each heard as it is reached);
 * left of the first: a new kit. Any key or button: the one reached is kept, the list goes */
static void draw_kits(void)
{
    int n = kit_count(), first = ui.kit_pos > 5 ? ui.kit_pos - 5 : 0, i;
    char t[24], u[8];
    cv_begin(240, 144, C_BG);
    cv_text(8, 4, &FONT_XS, "KITS", KNOB_RGB[0]);
    for (i = first; i <= n && i < first + 6; i++) {
        int32_t y = 22 + (i - first) * 18;
        int k = i ? kit_nth(i - 1) : -1;
        t[0] = 0;
        if (!i) {
            text_cat(t, "THIS KIT");
        } else {
            text_cat(t, "KIT ");
            int_text(k + 1, u);
            text_cat(t, u);
        }
        TH_DO(row, y, i == ui.kit_pos, t,
              !i ? (kit_now_crc() != ui.kit_crc ? "CHANGED" : "AS IT IS") : k == ui.kit_src ? "IT CAME FROM HERE" : 0,
              !i && kit_now_crc() != ui.kit_crc ? KNOB_RGB[2] : C_DIM);
    }
    if (!n) {                          /* (none saved yet: how one is) */
        cv_text(8, 50, &FONT_XS, "NO KIT SAVED YET", C_GRAY);
        cv_text(8, 68, &FONT_XS, "TURN PRESET LEFT: A NEW KIT", C_DIM);
        cv_text(8, 84, &FONT_XS, "(IT ASKS TO SAVE THIS ONE FIRST)", C_DIM);
    }
    cv_blit(0, 34);
    foot(186, "PRESET: A KIT (HEARD)   LEFT END: NEW", "ANY KEY: KEEP IT");
}

static void bottom_dots(void)           /* every screen's last rows: the chosen instrument's steps, as on HOME */
{
    cv_begin(240, 24, C_BG);
    cv_blit(0, 216);
    step_dots(222);
}

/* ------------------------------------------------------------ the frame --- */
int app_stats_quiet(void) { return !play.playing; }

void app_ui_init(void)
{
    plat_stats_enable(1);              /* the debug stats every 5 minutes (tools/fm1_remote.py stats): late halves etc. */
    theme_use(ui.theme);
    lcd_fill(0, 0, 240, 240, C_BG);
    ui.redraw = 1;
}

void app_frame(void)
{
    static uint32_t shown_screen = 0xFFu, msg_was, last_step = 0xFFu, last_pat = 0xFFu, last_play, last_fx,
                    shown_theme = 0xFFu;
    uint32_t now = plat_ms(), i, ps, scr;
    int anim = 0, moved;
    input();
    if (!TH || TH->id != ui.theme)
        theme_use(ui.theme);
    for (i = 0; i < NINST; i++) {
        uint32_t h = drum_hits[i];
        if (h != ui.hits_seen[i]) {
            ui.hits_seen[i] = h;
            ui.glow[i] = 0.35f + 0.65f * drum_hit_vel[i];
            ui.hit_ms[i] = now ? now : 1u;
            ui.hit_v[i] = drum_hit_vel[i];
        }
        if (ui.glow[i] > 0.0f)
            anim = 1;
    }
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (ui.msg_until != msg_was) {
        msg_was = ui.msg_until;
        ui.redraw = 1;
    }
    if (plat_buttons() || plat_keys())
        ui.saved_at = now;             /* (nothing is saved under the fingers) */
    if (!play.playing && !dlg.id && now - ui.saved_at > 3000u) {   /* the work kept, while nothing plays or is touched */
        ui.saved_at = now;
        st_save_work(0);
    }
    if (ui.lane_until && now >= ui.lane_until) {   /* the send's lane lapsed: the screen without it */
        ui.lane_until = 0;
        lcd_fill(0, 0, 240, 240, C_BG);
        ui.redraw = 1;
    }
    {                                  /* REC held: REC SETUP alone, the screen under it left as it was (redrawn,
                                        * it flickered under the panel as the knobs turned); the panel again only when
                                        * a value changes, the header for the messages */
        static int panel_was;
        static uint32_t panel_sig;
        if (!dlg.id && rec_panel_on()) {
            uint32_t sg = (uint32_t)song.rec_q | (uint32_t)song.rec_w << 7 | (uint32_t)song.rec_cnt << 14 |
                          (uint32_t)song.rec_click << 16 | (uint32_t)play.playing << 24 | (uint32_t)ui.arp << 25;
            if (!panel_was || ui.redraw)
                header("REC SETUP", RGB(255, 70, 70));
            if (!panel_was || sg != panel_sig)
                draw_rec_setup();
            panel_sig = sg;
            panel_was = 1;
            ui.redraw = ui.redraw_page = 0;
            return;
        }
        if (panel_was) {               /* (gone: the screen again, whole) */
            panel_was = 0;
            lcd_fill(0, 0, 240, 240, C_BG);
            ui.redraw = 1;
        }
    }
    scr = ui.screen;                   /* (EDIT held: the effects on the screen one is on; the header names them) */
    if (dlg.id)
        scr = 0x80u;
    if (fx_sig() != last_fx) {
        last_fx = fx_sig();
        ui.redraw = 1;
    }
    if (scr != shown_screen || TH->id != shown_theme) {
        shown_screen = scr;
        shown_theme = TH->id;
        lcd_fill(0, 0, 240, 240, C_BG);
        ui.redraw = 1;
    }
    ps = play.step;
    moved = ps != last_step || play.pat != last_pat || play.playing != last_play;
    last_step = ps;
    last_pat = play.pat;
    last_play = play.playing;
    if (scr == 0x80u) {                /* a question */
        if (ui.redraw) {
            header("?", KNOB_RGB[2]);
            TH_DO(dialog);
        }
    } else if (scr == SCR_KITS) {
        if (ui.redraw)
            header("KITS", KNOB_RGB[0]);
        if (ui.redraw || ui.redraw_page)
            draw_kits();
    } else if (scr == SCR_BROWSE) {
        if (ui.redraw)
            header("PROJECTS", KNOB_RGB[0]);
        if (ui.redraw || ui.redraw_page)
            draw_browse();
    } else if (now < ui.lane_until && (scr == SCR_HOME || scr == SCR_SEQ)) {   /* a send turned: its lane over all */
        if (ui.redraw)
            header(SEND_NAME[ui.lane], KNOB_RGB[ui.lane]);
        if (ui.redraw || ui.redraw_page || moved)
            draw_lane();
    } else if (scr == SCR_HOME) {
        uint32_t ms = play.playing ? TH->home_ms : TH->idle_ms;
        if (ui.redraw)
            header(ui.arp ? "ARP" : "HOME", ui.arp ? KNOB_RGB[2] : C_GRAY);
        if (TH->idle_ms && !play.playing)
            anim = 1;                  /* (the sleeping room still moves now and then) */
        for (i = 0; i < NPROW; i++)
            if (pfx_active(i)->fx)
                anim = 1;
        if (ui.redraw || ui.redraw_page || moved || (anim && now - ui.anim_at >= (ms ? ms : 33u))) {
            ui.anim_at = now;
            draw_home();
            for (i = 0; i < NINST; i++)    /* (TAPE STOP: the lights fade slower) */
                ui.glow[i] = ui.glow[i] < 0.02f ? 0.0f :
                             ui.glow[i] * (pfx_active(ROW_CHAOS)->fx == PK_TAPESTOP ? 0.95f : TH->fade);
        }
        {                              /* the sends as they sound now (automation): the small bars follow */
            static uint32_t sig;
            uint32_t sg = live_sig(ui.inst, P_SEND0, NSEND) + (play.playing ? now / 500u : 0u);   /* (and the CPU's
                                        * figures, twice a second) */
            if (ui.redraw || sg != sig)
                home_foot();
            sig = sg;
        }
    } else if (scr == SCR_SEQ) {
        if (ui.redraw)
            header("SEQ", KNOB_RGB[0]);
        if (ui.redraw || moved)
            status_line(30);
        if (ui.redraw || ui.redraw_page || moved)
            draw_seq();
    } else if (scr == SCR_GLO) {
        if (ui.redraw)
            header(GLO_NAME[ui.glo_page], KNOB_RGB[2]);
        if (ui.redraw || ui.redraw_page)
            draw_glo();
        if (ui.redraw || ui.redraw_page || moved)
            bottom_dots();
    } else if (scr == SCR_VEL) {
        if (ui.redraw)
            header("HUMANIZE", KNOB_RGB[3]);
        if (ui.redraw || ui.redraw_page || moved)
            draw_vel();
        if (ui.redraw || ui.redraw_page || moved)
            bottom_dots();
    } else if (scr == SCR_MIDI) {
        if (ui.redraw)
            header("MIDI IN", KNOB_RGB[2]);
        if (ui.redraw || ui.redraw_page)
            draw_midi();
    } else if (scr == SCR_EXPORT) {
        if (ui.redraw)
            header("EXPORT", KNOB_RGB[0]);
        if (ui.redraw || ui.redraw_page || moved)
            draw_export();
    } else if (scr == SCR_AUTO) {
        uint8_t prm[NLOCKP];
        int opening = 0, n = auto_list(prm);
        if (ui.redraw)
            header("AUTOMATION", KNOB_RGB[0]);
        if (now - ui.anim_at >= 33u) { /* (a folder opening: a frame every 33 ms until it is open) */
            opening = acc_ease(&auto_acc, n, ui.auto_sel < n ? ui.auto_sel : n - 1);
            if (opening || ui.redraw_page)
                ui.anim_at = now;
        }
        if (ui.redraw || ui.redraw_page || moved || opening)
            draw_auto();
        if (ui.redraw || ui.redraw_page || moved)
            bottom_dots();
    } else if (scr == SCR_LFO) {
        int idx[NLFO], opening = 0, n = lfo_list(idx);
        if (ui.redraw)
            header("LFO", KNOB_RGB[1]);
        if (now - ui.anim_at >= 33u) {
            opening = acc_ease(&lfo_acc, n, ui.lfo_sel < n ? ui.lfo_sel : n - 1);
            if (opening || ui.redraw_page)
                ui.anim_at = now;
        }
        if (ui.redraw || ui.redraw_page || opening)
            draw_lfo();
        if (ui.redraw || ui.redraw_page || moved)
            bottom_dots();
    } else if (scr == SCR_PFX) {
        int opening = 0;
        if (ui.redraw)
            header("PERF FX SEQ", KNOB_RGB[3]);
        if (now - ui.anim_at >= 33u) { /* (a block opening: a frame every 33 ms until it is open) */
            opening = pfx_ease();
            if (opening || ui.redraw_page)
                ui.anim_at = now;
        }
        if (ui.redraw || ui.redraw_page || moved || opening)
            draw_pfx();
        if ((ui.redraw || ui.redraw_page || moved) && !pfx_panel_on)   /* (not over an effect's knobs, 0.49) */
            bottom_dots();
    } else {
        static uint32_t sig;
        uint32_t sg = ui.page < PG_STEP && ui.sel_step < 0 ? live_sig(lead_inst(), 0, NPARAM) : 0u;
        int tick = page_anim() && now - ui.anim_at >= 40u &&
                   (ui.page == PG_FX || now - ui.hit_ms[lead_inst()] < 4000u || TH->idle_ms);
        if (sg != sig && now - ui.anim_at >= 40u) {   /* (automation, an LFO: the knobs follow) */
            tick = 1;
            sig = sg;
        }
        if (ui.redraw) {
            char t[24];
            t[0] = 0;
            if (ui.sel_step >= 0) {
                char n[4];
                text_cat(t, ui.page == PG_STEP ? "STEP EDIT " : "STEP ");
                int_text(ui.sel_step + 1, n);
                text_cat(t, n);
            } else {
                text_cat(t, PAGE_NAME[ui.page]);
            }
            header(t, KNOB_RGB[ui.page & 3u]);
        }
        if (ui.redraw || ui.redraw_page || tick) {
            ui.anim_at = now;
            draw_page();
        }
        if (ui.redraw || moved)
            step_dots(214);
    }

    {                                  /* the velocity beside the name: the header again when it changes */
        static uint8_t last_vel, last_vi = 0xFFu;
        if ((drum_in_vel[ui.inst] != last_vel || ui.inst != last_vi) && scr != 0x80u && head_right &&
            !ui.redraw && now >= ui.msg_until)
            header(head_right, head_c);
        last_vel = drum_in_vel[ui.inst];
        last_vi = (uint8_t)ui.inst;
    }
    if (ui.msg_blink && now < ui.msg_until && !ui.redraw) {   /* a locked knob's message: blinking */
        static uint32_t ph;
        if (now / 160u != ph) {
            ph = now / 160u;
            header(head_right ? head_right : "", head_c);
        }
    }
    if (fxbar_n > 1u && fx_any_on() && fx_band_here() && scr != 0x80u)   /* (the effects' second line: over the screen, again) */
        fx_band(0);
    {                                  /* (0.49) an effect held, a knob of it turned: its knobs over the bottom, live */
        static int live_was;
        int live = ui.pfx_key >= 0 && ((ui.btn >> B_EDIT & 1u) || ui.screen == SCR_PFX) && scr != 0x80u && !dlg.id;
        /* (0.50: while it is held, always: its defaults, which its knobs change) */
        if (live)
            pfx_panel((uint32_t)ui.pfx_key, (const uint8_t *)pfx_live[pfx_key_row((uint32_t)ui.pfx_key)].v,
                      ui.rec && play.playing ? "DEFAULTS  REC" : "DEFAULTS");
        if (scr != 0x80u)              /* a held button's hint (drawn last: on top) */
            draw_hint();
        ui.redraw = ui.redraw_page = 0;
        if (live_was && !live)
            ui.redraw = 1;             /* (gone: the screen under it again) */
        live_was = live;
    }
}
