/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* What every theme draws with: values as text, shapes, colours, the canvas a band of the screen at a time, the plain
 * pieces (a theme's NULL ones), and the Performance FX on HOME's picture. Included by view/views.c. */

#define INST_CODE(i) drum_inst_code(i)   /* each slot's two letters: its instrument's (sound/types.h) */
static const char *const INST_SHORT[NINST] = {"KCK", "808", "TOM", "CLP", "SNR", "CH", "OH", "CYM", "LOF", "RSR",
                                              "BAS"};
static const char *const PFX_NAME[16] = {"LO-FI", "DRIVE", "COLOR", "LP", "HP", "SWEEP", "RESONATOR",
                                         "ROLL", "ROLL 3", "SHUFFLE", "STUTTER", "REVERSE", "SCATTER", "TAPE STOP",
                                         "SPRING", "ECHO"};   /* (the keys in order, 0.45) */

/* ------------------------------------------------------------- values --- */
static void note_name(int32_t note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[12];
    b[0] = 0;
    text_cat(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}

static void pct_text(uint32_t v, char *b)
{
    int_text((int32_t)((v * 100u + 63u) / 127u), b);
    text_cat(b, "%");
}

static void time_text(float s, char *b)
{
    if (s < 0.0095f) {
        int32_t d = (int32_t)(s * 10000.0f + 0.5f);
        char t[8];
        int_text(d / 10, b);
        text_cat(b, ".");
        int_text(d % 10, t);
        text_cat(b, t);
        text_cat(b, "MS");
    } else if (s < 1.0f) {
        int_text((int32_t)(s * 1000.0f + 0.5f), b);
        text_cat(b, "MS");
    } else {
        int32_t d = (int32_t)(s * 10.0f + 0.5f);
        char t[8];
        int_text(d / 10, b);
        text_cat(b, ".");
        int_text(d % 10, t);
        text_cat(b, t);
        text_cat(b, "S");
    }
}

static void hz_text(float hz, char *b)
{
    if (hz < 1000.0f) {
        int_text((int32_t)(hz + 0.5f), b);
    } else {
        int32_t d = (int32_t)(hz / 100.0f + 0.5f);
        char t[8];
        int_text(d / 10, b);
        if (d < 100) {
            text_cat(b, ".");
            int_text(d % 10, t);
            text_cat(b, t);
        }
        text_cat(b, "K");
    }
}

static void pinfo_text(const pinfo_t *pi, uint32_t v, char *b)
{
    static const char *const MODEL[3] = {"KICK", "TOM", "808"};
    char t[12];
    b[0] = 0;
    switch (pi->kind) {
    case K_HZ: hz_text(pi->val, b); text_cat(b, "HZ"); break;
    case K_TIME: time_text(pi->val, b); break;
    case K_MODEL: text_cat(b, MODEL[(int)pi->val]); break;
    case K_FILTER:
        if (pi->val == 0.0f)
            text_cat(b, "OFF");
        else {
            text_cat(b, pi->val < 0.0f ? "LP " : "HP ");
            hz_text(fm_fabsf(pi->val), t);
            text_cat(b, t);
        }
        break;
    case K_NUM: int_text((int32_t)pi->val, b); break;
    case K_NOTE: note_name((int32_t)pi->val, b); break;
    case K_STEPS: int_text((int32_t)pi->val, b); text_cat(b, " STP"); break;
    case K_BITS: int_text((int32_t)pi->val, b); text_cat(b, " BIT"); break;
    case K_X: text_cat(b, "/"); int_text((int32_t)pi->val, t); text_cat(b, t); break;
    case K_ONOFF: text_cat(b, pi->val > 0.0f ? "ON" : "OFF"); break;
    case K_WAVE: drum_wave_name(v, b); break;   /* (the morph: "SAW>SQR" between two) */
    case K_ALGO: text_cat(b, pi->text ? pi->text : "?"); break;
    default: pct_text(v, b);
    }
}

/* ------------------------------------------------------------- colours --- */
static uint16_t scale_rgb(uint16_t c, float k)
{
    uint32_t r, g, b;
    if (k <= 0.0f)
        return 0;
    if (k > 1.0f)
        k = 1.0f;
    r = (uint32_t)((float)(c >> 11) * k);
    g = (uint32_t)((float)((c >> 5) & 63u) * k);
    b = (uint32_t)((float)(c & 31u) * k);
    return (uint16_t)(r << 11 | g << 5 | b);
}

static uint16_t mix_rgb(uint16_t a, uint16_t b, float k)   /* a at k over b: an opacity, without a second frame */
{
    int32_t r0 = a >> 11, g0 = (a >> 5) & 63, b0 = a & 31, r1 = b >> 11, g1 = (b >> 5) & 63, b1 = b & 31;
    if (k <= 0.0f)
        return b;
    if (k >= 1.0f)
        return a;
    return (uint16_t)((r1 + (int32_t)((float)(r0 - r1) * k)) << 11 | (g1 + (int32_t)((float)(g0 - g1) * k)) << 5 |
                      (b1 + (int32_t)((float)(b0 - b1) * k)));
}

static uint16_t fade_rgb(uint16_t c, float k) { return mix_rgb(c, C_BG, k); }   /* towards the background */

static uint32_t rnd_next(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return *s >> 8;
}

/* ------------------------------------------------------------- shapes --- */
static void disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t y;
    for (y = -r; y <= r; y++) {
        int32_t w = (int32_t)fm_sqrtf((float)(r * r - y * y) + 0.5f);
        cv_rect(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}

static void ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)   /* (rx, ry < 400) */
{
    int32_t n = (rx > ry ? rx : ry) / 2 + 12, i, px = cx + rx, py = cy;
    if (rx <= 0 || ry <= 0)
        return;
    if (n > 120)
        n = 120;
    for (i = 1; i <= n; i++) {
        float a = 6.2831853f * (float)i / (float)n;
        int32_t x = cx + (int32_t)((float)rx * fm_cosf(a)), y = cy + (int32_t)((float)ry * fm_sinf(a));
        cv_line(px, py, x, y, c);
        px = x;
        py = y;
    }
}

static void ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t x = r, y = 0, e = 1 - r;
    while (x >= y) {
        cv_pset(cx + x, cy + y, c);
        cv_pset(cx - x, cy + y, c);
        cv_pset(cx + x, cy - y, c);
        cv_pset(cx - x, cy - y, c);
        cv_pset(cx + y, cy + x, c);
        cv_pset(cx - y, cy + x, c);
        cv_pset(cx + y, cy - x, c);
        cv_pset(cx - y, cy - x, c);
        y++;
        if (e < 0)
            e += 2 * y + 1;
        else {
            x--;
            e += 2 * (y - x) + 1;
        }
    }
}

static void frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c);
    cv_rect(x, y + h - 1, w, 1, c);
    cv_rect(x, y, 1, h, c);
    cv_rect(x + w - 1, y, 1, h, c);
}

/* a box with 45-degree cuts: the top-right and bottom-left corners (cyber's panels) */
static void chamfer(int32_t x, int32_t y, int32_t w, int32_t h, int32_t cut, uint16_t fill, uint16_t line)
{
    int32_t i;
    if (fill)
        for (i = 0; i < h; i++) {
            int32_t l = i > h - 1 - cut ? cut - (h - 1 - i) : 0, r = i < cut ? cut - i : 0;
            cv_rect(x + l, y + i, w - l - r, 1, fill);
        }
    if (line != fill) {
        cv_line(x, y, x + w - 1 - cut, y, line);
        cv_line(x + w - 1 - cut, y, x + w - 1, y + cut, line);
        cv_line(x + w - 1, y + cut, x + w - 1, y + h - 1, line);
        cv_line(x + w - 1, y + h - 1, x + cut, y + h - 1, line);
        cv_line(x + cut, y + h - 1, x, y + h - 1 - cut, line);
        cv_line(x, y + h - 1 - cut, x, y, line);
    }
}

/* the canvas as rows y0 .. y0+h-1 of the screen: drawn at the screen's own y (a picture taller than the canvas,
 * 144 rows, drawn a band at a time), then cv_blit(0, y0) */
static void cv_at(int32_t y0, int32_t h, uint16_t bg)
{
    cv_begin(240, (uint32_t)h, bg);
    cv_oy = -y0;
    cv_y0 = 0;
    cv_y1 = h;
}

/* --------------------------------------------------------- the plain pieces --- */
/* the effects sounding as lines of at most w wide, "LP + ROLL + ECHO", an effect never split; returns the lines */
static uint32_t fx_lines(char lines[2][40], int32_t w)
{
    uint32_t r, n = 0;
    lines[0][0] = lines[1][0] = 0;
    for (r = 0; r < NPROW; r++)
        if (pfx_active(r)->fx) {
            const char *nm = PFX_NAME[pfx_key(r, pfx_active(r)->fx)];
            if (!n) {
                text_cat(lines[0], nm);
                n = 1;
            } else if (text_w(&FONT_B, lines[n - 1u]) + text_w(&FONT_B, " + ") + text_w(&FONT_B, nm) <= w) {
                text_cat(lines[n - 1u], " + ");
                text_cat(lines[n - 1u], nm);
            } else if (n < 2u) {       /* (on the next line: "+ ECHO") */
                text_cat(lines[1], "+ ");
                text_cat(lines[1], nm);
                n = 2;
            } else {
                text_cat(lines[1], " +");
                break;
            }
        }
    return n;
}

static void def_fxbar(int32_t y, int32_t h, const char *text, int first)
{
    cv_begin(240, (uint32_t)h, C_BG);
    cv_rect(0, 0, 240, h, mix_rgb(KNOB_RGB[1], C_BG, 0.12f));
    cv_rect(0, 0, 4, h, KNOB_RGB[1]);
    cv_text(10, (h - 18) / 2 + (first ? 0 : -1), &FONT_B, text, KNOB_RGB[1]);
    cv_rect(0, h - 1, 240, 1, first ? C_LINE : KNOB_RGB[1]);
    cv_blit(0, (uint32_t)y);
}

/* the chosen instrument's velocity (SELECT's, the black keys held: the first's), small: "V 112"; returns x after */
static int32_t head_vel(int32_t x, int32_t y, uint16_t lc, uint16_t vc)
{
    char t[8];
    int_text(drum_in_vel[ui.inst], t);
    x = cv_text(x, y, &FONT_XS, "VELOCITY", lc);   /* (written out: "V 71" read as a version) */
    return cv_text(x + 3, y, &FONT_XS, t, vc);
}

static int head_noinst;                /* (the header with no instrument in it: GLO's pages, 0.47.2) */

static void def_header(const char *right, uint16_t right_c)
{
    char t[24];
    cv_begin(240, 30, C_BG);
    if (head_noinst && plat_ms() >= ui.msg_until) {   /* (GLO: the page's name alone) */
        cv_text(10, 7, &FONT_B, right, right_c == C_GRAY ? C_FG : right_c);
    } else if (plat_ms() < ui.msg_until) {
        int dim = ui.msg_blink && ((plat_ms() / 160u) & 1u);   /* (blinking) */
        int32_t x = cv_text(10, 7, &FONT_B, ui.msg[0], dim ? C_DIM : C_FG);
        cv_text(x + 8, 7, &FONT_B, ui.msg[1], dim ? C_DIM : KNOB_RGB[2]);
    } else {
        int32_t x;
        int_text(ui.inst + 1, t);
        x = cv_text(10, 7, &FONT_B, t, C_GRAY);
        x = cv_text(x + 6, 7, &FONT_B, INST_NAME[ui.inst], (shown()->mute >> ui.inst & 1u) ? C_DIM : C_FG);
        {                              /* (SELECT's: the velocity, beside the name; "VEL" if the title would not fit,
                                        * none if it still would not: the page's name comes first) */
            char v[8];
            int muted = shown()->mute >> ui.inst & 1u;
            int32_t vw, mw = muted ? 6 + text_w(&FONT_XS, "MUTED") : 0, tw = text_w(&FONT_XS, right);
            const char *lbl = "VELOCITY";
            int_text(drum_in_vel[ui.inst], v);
            vw = 7 + text_w(&FONT_XS, lbl) + 3 + text_w(&FONT_XS, v);
            if (x + vw + mw + 8 > 230 - tw) {
                lbl = "VEL";
                vw = 7 + text_w(&FONT_XS, lbl) + 3 + text_w(&FONT_XS, v);
            }
            if (x + vw + mw + 8 <= 230 - tw || !right[0]) {
                x = cv_text(x + 7, 10, &FONT_XS, lbl, C_DIM);
                x = cv_text(x + 3, 10, &FONT_XS, v, C_FG);
            }
            if (muted)
                x = cv_text(x + 6, 10, &FONT_XS, "MUTED", KNOB_RGB[3]);
        }
        if (230 - text_w(&FONT_B, right) > x + 8)  /* (the title where it fits beside the name) */
            cv_text(230 - text_w(&FONT_B, right), 7, &FONT_B, right, right_c);
        else if (230 - text_w(&FONT_XS, right) > x + 8)
            cv_text(230 - text_w(&FONT_XS, right), 10, &FONT_XS, right, right_c);
    }
    cv_rect(0, 29, 240, 1, C_LINE);
    cv_blit(0, 0);
}

static void text_cpy_edit(char *t, uint32_t pat)
{
    char n[8];
    t[0] = 0;
    text_cat(t, "EDIT ");
    int_text((int32_t)pat + 1, n);
    text_cat(t, n);
}

static void status_text(char *t)        /* "PAT 1  2/3" */
{
    char n[8];
    t[0] = 0;
    text_cat(t, "PAT ");
    int_text((int32_t)play.pat + 1, n);
    text_cat(t, n);
    if (song.chain_len > 1u) {
        text_cat(t, "  ");
        int_text((int32_t)play.chain_i + 1, n);
        text_cat(t, n);
        text_cat(t, "/");
        int_text(song.chain_len, n);
        text_cat(t, n);
    }
    if (fx_mono)                       /* (0.51: OUT MONO, MIX's K4: never forgotten on a stereo desk) */
        text_cat(t, "  MONO");
}

static void def_status(int32_t y)
{
    char t[24];
    int32_t x;
    status_text(t);
    x = cv_text(10, y + 3, &FONT_XS, t, play.playing ? C_FG : C_GRAY);
    if (seq_shown() != play.pat) {     /* another pattern chosen to edit (SEQ + SELECT) */
        text_cpy_edit(t, seq_shown());
        x = cv_text(x + 10, y + 3, &FONT_XS, t, KNOB_RGB[3]);
    }
    int_text((int32_t)(seq_tempo() + 0.5f), t);
    text_cat(t, " BPM");
    x = cv_text(x + 14, y + 3, &FONT_XS, t, C_GRAY);
    int_text(song.swing, t);           /* (the swing always, beside the tempo) */
    text_cat(t, "% SW");
    cv_text(x + 10, y + 3, &FONT_XS, t, C_GRAY);
    if (ui.rec) {
        disc(196, y + 10, 4, TH->rec);
        cv_text(204, y + 3, &FONT_XS, "REC", TH->rec);
    }
}

static void def_dots(int32_t y)
{
    const pattern_t *p = shown();
    uint32_t s;
    for (s = 0; s < NSTEP; s++) {
        int32_t x = 12 + (int32_t)s * 14 + (int32_t)(s / 4u) * 2;
        uint32_t f = p->n[s][ui.inst].flags;
        uint16_t c = (f & N_ON) ? GROUP_RGB[ui.inst] : C_LINE;
        cv_rect(x, y + 4, 10, 6, c);
        if (play.playing && s == play.step)
            cv_rect(x, y + 11, 10, 2, C_FG);
        if ((int)s == ui.sel_step || (arp_entry() && s == ui.cur))   /* (the step chosen; ARP entry: the cursor) */
            frame(x - 2, y + 2, 14, 10, C_FG);
    }
}

/* a knob card's value: the one size, unless it is a word too wide for its card (CASSETTE, SCRAMBLE): smaller */
static void card_value(int32_t x, int32_t y, int32_t w, const char *value, uint16_t c)
{
    if (text_w(&FONT_B, value) <= w)
        cv_text(x, y, &FONT_B, value, c);
    else
        cv_text(x, y + 4, &FONT_XS, value, c);
}

static void def_card(int32_t k, const char *name, const char *value, uint32_t bar, int locked)
{
    int32_t x = 4 + k * 59, w = 55;
    cv_text(x + 2, 6, &FONT_XS, name, KNOB_RGB[k]);
    card_value(x + 2, 24, w - 2, value, locked ? KNOB_RGB[k] : C_FG);
    cv_rect(x + 2, 46, w - 4, 3, C_LINE);
    cv_rect(x + 2, 46, (int32_t)((uint32_t)(w - 4) * bar / 127u), 3, KNOB_RGB[k]);
    if (locked)
        cv_rect(x + 2, 51, 6, 2, KNOB_RGB[k]);
}

static void def_foot(int32_t y, const char *a, const char *b)
{
    cv_begin(240, (uint32_t)(240 - y < 30 ? 240 - y : 30), C_BG);
    cv_rect(0, 0, 240, 1, C_LINE);
    cv_text(10, 4, &FONT_XS, a, C_DIM);
    if (b)
        cv_text(10, 18, &FONT_XS, b, C_DIM);
    cv_blit(0, (uint32_t)y);
}

static void def_cell(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t kind, uint16_t c)
{
    if (kind == CELL_TIE)              /* a tie: a bar joined to the note before */
        cv_rect(x - 2, y + 4, w, h - 8, c);
    else if (kind == CELL_ON)
        cv_rect(x + 1, y + 2, w - 3, h - 4, c);
    else
        cv_rect(x + 5, y + 5, 2, 2, kind == CELL_OFF_BEAT ? C_GRAY : C_LINE);
}

static void def_panel(int32_t x, int32_t y, int32_t w, int32_t h, const char *label)
{
    (void)x, (void)y, (void)w, (void)h, (void)label;
}

/* ALGO's choices, plainly: the names, the chosen one bright and underlined in K4's colour (ALGO is K4's knob too);
 * the modes as three boxes, the chosen filled, its name after them. Each row starts with the encoder that steps it */
static void def_algo(int32_t x, int32_t y, int32_t w, int32_t h, const char *const *algos, uint32_t a,
                     const char *const *modes, uint32_t m)
{
    int32_t k, tx = x + w - 6, by = y + h - 13;
    uint16_t kc = KNOB_RGB[3];
    for (k = 2; k >= 0; k--)           /* (from the right: the label's place stays the panel's) */
        tx -= text_w(&FONT_T, algos[k]) + (k < 2 ? 8 : 0);
    tx = cv_text(tx - text_w(&FONT_T, "ALGO ") - 2, y + 2, &FONT_T, "ALGO ", C_DIM) + 2;
    for (k = 0; k < 3; k++) {
        int32_t x1 = cv_text(tx, y + 2, &FONT_T, algos[k], (uint32_t)k == a ? C_FG : C_DIM);
        if ((uint32_t)k == a)
            cv_rect(tx, y + 13, x1 - tx, 1, kc);
        tx = x1 + 8;
    }
    tx = cv_text(x + 6, by, &FONT_T, "MODE ", C_DIM) + 2;
    for (k = 0; k < 3; k++) {
        if ((uint32_t)k == m)
            cv_rect(tx + k * 9, by + 3, 6, 6, kc);
        else
            frame(tx + k * 9, by + 3, 6, 6, C_DIM);
    }
    cv_text(tx + 30, by, &FONT_T, modes[m], C_FG);
}

static void def_meter(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t v, uint16_t c, int sel, int lit)
{
    int32_t f = (int32_t)(v * (uint32_t)h / 127u);
    cv_rect(x, y, w, h, sel ? C_DIM : C_LINE);
    cv_rect(x, y + h - f, w, f, lit ? C_FG : c);
}

static void def_dialog(void)
{
    cv_begin(240, 144, C_BG);
    frame(6, 10, 228, 124, KNOB_RGB[2]);
    cv_text(18, 30, &FONT_B, dlg.l1, C_FG);
    cv_text(18, 56, &FONT_XS, dlg.l2, C_GRAY);
    cv_rect(18, 92, 96, 26, C_LINE);
    cv_text(26, 98, &FONT_XS, "OCT-  NO", C_FG);
    cv_rect(126, 92, 96, 26, KNOB_RGB[1]);
    cv_text(134, 98, &FONT_XS, "OCT+  YES", C_BG);
    cv_blit(0, 48);
}

static void def_row(int32_t y, int sel, const char *a, const char *b, uint16_t bc)
{
    if (sel)
        cv_rect(6, y - 1, 228, 17, C_LINE);
    cv_text(10, y, &FONT_XS, a, sel ? C_FG : C_GRAY);
    if (b)
        cv_text(228 - text_w(&FONT_XS, b), y, &FONT_XS, b, bc);
}

/* the theme's piece, or the plain one */
#define TH_DO(piece, ...) ((TH->piece ? TH->piece : def_##piece)(__VA_ARGS__))

/* ------------------------------------------------- the Performance FX on HOME --- */
static void look_now(look_t *l, uint32_t now)
{
    const volatile pfx_t *c = pfx_active(ROW_COLOR), *f = pfx_active(ROW_FILTER), *r = pfx_active(ROW_ROLL),
                         *h = pfx_active(ROW_CHAOS), *sp = pfx_active(ROW_SPACE);
    static uint32_t tape_from, sweep_from;
    memset(l, 0, sizeof *l);
    l->pix = c->fx == PK_LOFI ? 4 : 0;                                     /* LO-FI: fewer, bigger pixels, colours */
    l->crush = c->fx == PK_LOFI;
    l->drive = c->fx == PK_DRIVE || (c->fx == PK_COLOR && c->v[0] * NCOLOR_MODE / 128u == CM_TUBE);   /* DRIVE, TUBE:
                                                                                  * the hot colours */
    l->throw_ = h->fx == PK_REVERSE || sp->fx == PK_SPRING;                 /* REVERSE, SPRING: echoes sideways */
    l->dark = f->fx == PK_LP || (f->fx == PK_SWEEP && f->v[1] < 64u);      /* LP: darker, every other row */
    l->outline = f->fx == PK_HP || (f->fx == PK_SWEEP && f->v[1] >= 64u);  /* HP: the outlines only */
    if (f->fx == PK_SWEEP) {
        if (!sweep_from)
            sweep_from = now;
        l->sweep = fm_minf((float)(now - sweep_from) * 0.0008f, 1.0f);
    } else {
        sweep_from = 0;
    }
    l->freeze = (r->fx == PK_STUTTER) && ((now / 66u) & 1u);             /* STUTTER: the frame sticks */
    l->roll = r->fx == PK_ROLL || r->fx == PK_ROLL3;                       /* the rolls: the middle band repeated */
    l->shuffle = h->fx == PK_SCATTER || r->fx == PK_SHUFFLE;               /* SCATTER, SHUFFLE: tiles swapped */
    l->feedback = f->fx == PK_RESO;                                        /* RESONATOR: the picture under itself */
    if (sp->fx == PK_ECHO) {                                               /* ECHO: a hot trail, coarser as it goes */
        uint32_t g = fx_echo_gen();
        l->degrade = g ? (int)g : 1;
    }
    if (h->fx == PK_TAPESTOP) {                                            /* TAPE STOP: it sags and darkens */
        if (!tape_from)
            tape_from = now;
        l->sag = fm_minf((float)(now - tape_from) * 0.0012f, 1.0f);
    } else {
        tape_from = 0;
    }
    l->wob = c->fx == PK_COLOR || sp->fx == PK_SPRING ? 5.0f : 0.0f;       /* COLOR, SPRING: the rows swayed (SPRING
                                                                            * smeared sideways too: throw_) */
}

/* the FX on the band just drawn (the canvas: rows y0 .. y0+h-1 of the screen), before it is sent: each one the FM-1
 * can do in place, a row or a tile at a time (no second frame) */
static uint16_t px_get(uint32_t i) { return swap16(cv_px[i]); }
static void px_put(uint32_t i, uint16_t c) { cv_px[i] = swap16(c); }

static void look_post(const look_t *l, int32_t y0, int32_t h, uint32_t now)
{
    uint32_t w = cv_w, x, y;
    uint16_t bg = C_BG;
    static uint16_t row[240];
    if (l->wob != 0.0f || l->sag > 0.0f) {                 /* rows moved: WARBLE sideways, TAPE STOP down */
        for (y = (uint32_t)h; y-- > 0;) {
            int32_t sy = (int32_t)y, dx = 0;
            if (l->sag > 0.0f)
                sy = (int32_t)y - (int32_t)(l->sag * l->sag * 60.0f * (float)(y0 + (int32_t)y) / 240.0f);
            if (l->wob != 0.0f)
                dx = (int32_t)(l->wob * fm_sinf((float)(y0 + (int32_t)y) * 0.07f + (float)now * 0.012f));
            for (x = 0; x < w; x++) {
                int32_t sx = (int32_t)x - dx;
                row[x] = sy >= 0 && sx >= 0 && sx < (int32_t)w ? px_get((uint32_t)sy * w + (uint32_t)sx) : bg;
            }
            for (x = 0; x < w; x++)
                px_put(y * w + x, l->sag > 0.0f ? mix_rgb(row[x], bg, 1.0f - 0.7f * l->sag) : row[x]);
        }
    }
    if (l->roll && y0 <= 120 && y0 + h > 120) {            /* ROLL: the stage's middle band, again above and below */
        uint32_t src = (uint32_t)(112 - y0), n = 16, k;
        for (k = 0; k < 4u; k++) {
            int32_t dy = (int32_t)src + (k < 2u ? -(int32_t)(k + 1u) * 22 : (int32_t)(k - 1u) * 22);
            if (((now / 60u) + k) & 1u)
                continue;
            for (y = 0; y < n; y++)
                if (dy + (int32_t)y >= 0 && dy + (int32_t)y < h && src + y < (uint32_t)h)
                    memcpy(&cv_px[(uint32_t)(dy + (int32_t)y) * w], &cv_px[(src + y) * w], w * 2u);
        }
    }
    if (l->shuffle) {                                      /* SCATTER: four columns of tiles, swapped, a new order a step */
        uint32_t seed = play.step * 2654435761u + 7u, ord[4] = {0, 1, 2, 3}, k;
        for (k = 3; k > 0; k--) {
            uint32_t j = rnd_next(&seed) % (k + 1u), t = ord[k];
            ord[k] = ord[j];
            ord[j] = t;
        }
        for (y = 0; y < (uint32_t)h; y++) {
            uint32_t band = (uint32_t)(y0 + (int32_t)y) / 60u;
            for (x = 0; x < w; x++)
                row[x] = px_get(y * w + x);
            for (k = 0; k < 4u; k++) {
                uint32_t from = ord[(k + band) & 3u];
                for (x = 0; x < 60u; x++)
                    px_put(y * w + k * 60u + x, row[from * 60u + x]);
            }
        }
    }
    if (l->degrade) {                                      /* ECHO: the picture thrown to the left again and again (each
                                                            * copy from the one before: right to left), each one hotter,
                                                            * fainter, in coarser blocks, the rows jittering; a
                                                            * generation further gone: further apart, coarser still,
                                                            * rows dropping out */
        uint32_t g = (uint32_t)l->degrade, blk = 1u + g;
        float keep = 0.42f + 0.05f * (float)g;   /* (how much of a copy is left in the next: longer trails as it goes) */
        for (y = 0; y < (uint32_t)h; y++) {
            uint32_t yy = (uint32_t)(y0 + (int32_t)y), off = 9u + 2u * g + (yy * 7u + now / 45u) % (1u + g);
            if (g >= 3u && (yy + now / 90u) % (12u - g) == 0u)   /* (a row gone: the tape's dropouts) */
                continue;
            for (x = w - off; x-- > 0;) {
                uint32_t i = y * w + x, xs = x + off;
                uint16_t c = px_get(i), e;
                if (c != bg)
                    continue;
                xs -= xs % blk;
                e = px_get(y * w + xs);
                if (e != bg && (e >> 11) + ((e >> 6) & 31u) + (e & 31u) > 24u) {   /* (the bright only: the faint stays) */
                    uint32_t r = (uint32_t)(e >> 11) * 2u + 2u, gg = ((uint32_t)(e >> 5) & 63u) * 5u / 4u,
                             b = (e & 31u) / 3u;
                    e = (uint16_t)((r > 31u ? 31u : r) << 11 | (gg > 63u ? 63u : gg) << 5 | b);
                    px_put(i, mix_rgb(e, bg, keep));
                }
            }
        }
    }
    for (y = 0; y < (uint32_t)h; y++) {                    /* the colour rules, a pixel at a time */
        uint16_t *p = &cv_px[y * w];
        int dark_row = l->dark && ((y0 + (int32_t)y) & 1);
        float lp = l->dark ? 0.85f - 0.55f * l->sweep : 1.0f;
        if (l->pix && ((y0 + (int32_t)y) % l->pix)) {        /* LO-RATE: a row of blocks: the one above it again */
            if (y)
                memcpy(p, p - w, w * 2u);
            continue;
        }
        for (x = 0; x < w; x++) {
            uint16_t c = swap16(p[x]);
            if (l->pix && (x % (uint32_t)l->pix))
                c = swap16(p[x - x % (uint32_t)l->pix]);
            if (l->throw_ && c == bg && x >= 12u) {        /* THROW: what is 12 and 24 to the left, fainter */
                uint16_t e = swap16(p[x - 12u]);
                if (e != bg)
                    c = mix_rgb(e, bg, 0.45f);
                else if (x >= 24u && (e = swap16(p[x - 24u])) != bg)
                    c = mix_rgb(e, bg, 0.22f);
            }
            if (l->feedback && c == bg) {                  /* FEEDBACK: the picture a little bigger, under itself */
                int32_t sx = 120 + ((int32_t)x - 120) * 12 / 13;
                uint16_t e = swap16(p[sx]);
                if (e != bg)
                    c = mix_rgb(e, bg, 0.6f);
            }
            if (l->crush)                                  /* CRUSH: two bits a colour */
                c = (uint16_t)((c & 0xC000u) | (c & 0x0600u) | (c & 0x0018u) | ((c & 0xC000u) ? 0x3800u : 0u) |
                               ((c & 0x0600u) ? 0x01E0u : 0u) | ((c & 0x0018u) ? 0x0007u : 0u));
            if (l->drive) {                                /* DRIVE: red up, green a little, blue down */
                uint32_t r = (uint32_t)(c >> 11) * 2u, g = ((uint32_t)(c >> 5) & 63u) * 3u / 2u, b = (c & 31u) / 2u;
                c = (uint16_t)((r > 31u ? 31u : r) << 11 | (g > 63u ? 63u : g) << 5 | b);
            }
            if (l->dark)
                c = mix_rgb(c, 0, dark_row ? lp * 0.5f : lp);
            p[x] = swap16(c);
        }
    }
    if (l->outline) {                                      /* HP: a pixel lit where its neighbours differ */
        float k = 1.0f - 0.6f * l->sweep;
        uint16_t on = TH->hi;
        for (y = (uint32_t)h; y-- > 1;)
            for (x = w; x-- > 1;) {
                uint16_t a = px_get(y * w + x), b = px_get(y * w + x - 1), c = px_get((y - 1) * w + x);
                px_put(y * w + x, (a != b || a != c) && a != bg ? (k < 1.0f ? mix_rgb(on, bg, k) : on) : bg);
            }
        for (x = 0; x < w; x++)
            px_put(x, bg);
    }
}
