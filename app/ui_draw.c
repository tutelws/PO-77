/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's screens (docs/design/block-4-ui-screens.md): HOME, the pages of the knobs, STEP EDIT, the SEQ grid, GLO,
 * the Performance FX. Included by ui.c. */

static const char *const PAGE_NAME[NPAGE + 1] = {"ENGINE", "ENV", "FX", "STEP EDIT"};
static const char *const INST_CODE[NINST] = {"BD", "8B", "7T", "CP", "SD", "CH", "OH", "CY", "LF", "RS", "BS"};
static const char *const INST_SHORT[NINST] = {"KCK", "808", "TOM", "CLP", "SNR", "CH", "OH", "CYM", "LOF", "RSR",
                                              "BAS"};
static const uint16_t GROUP_RGB[NINST] = {RGB(255, 96, 32), RGB(255, 96, 32), RGB(255, 96, 32),
                                          RGB(255, 186, 0), RGB(255, 186, 0),
                                          RGB(64, 150, 255), RGB(64, 150, 255), RGB(64, 150, 255),
                                          RGB(40, 215, 120), RGB(40, 215, 120), RGB(255, 84, 120)};
static const char *const PFX_NAME[16] = {"LO-RATE", "DRIVE", "CRUSH", "THROW", "LP", "LP SWEEP", "HP", "HP SWEEP",
                                         "ROLL", "ROLL 3", "REPEAT 8", "REPEAT 6", "SHUFFLE", "FEEDBACK", "TAPE STOP",
                                         "WARBLE"};
static const char *const PFX_KNOB[16][4] = {
    {"DEPTH", "", "", ""}, {"DEPTH", "TONE", "", ""}, {"DEPTH", "", "", ""}, {"TIME", "FEEDBK", "", ""},
    {"CUTOFF", "RESO", "", ""}, {"SPEED", "DIR", "", ""}, {"CUTOFF", "RESO", "", ""}, {"SPEED", "DIR", "", ""},
    {"RATE", "VEL RMP", "PITCH RMP", "ACCEL"}, {"RATE", "VEL RMP", "PITCH RMP", "ACCEL"}, {"LENGTH", "", "", ""},
    {"LENGTH", "", "", ""}, {"AMOUNT", "", "", ""}, {"DEPTH", "TONE", "", ""}, {"SPEED", "", "", ""},
    {"RATE", "DEPTH", "", ""}};
static const char *const GLO_NAME[NGLO] = {"DELAY", "REVERB", "LO-FI", "COMP / DRIVE", "SIDECHAIN", "MIX"};
static const char *const GLO_KNOB[NGLO][4] = {{"TIME", "FEEDBK", "TONE", "WOW"}, {"SIZE", "DECAY", "DAMP", "PRE"},
                                              {"BITS", "RATE", "WOW", "HISS"}, {"AMOUNT", "RELEASE", "DRIVE", "OUTPUT"},
                                              {"AMOUNT", "RELEASE", "SHAPE", ""}, {"LEVEL", "PAN", "", "WIDTH"}};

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
    case K_WAVE: text_cat(b, v < 16u ? "SUB" : v < 48u ? "SB-SAW" : v < 70u ? "SAW" : v < 100u ? "SQUARE" :
                             v < 120u ? "SQR-NZ" : "NOISE"); break;   /* (each fits a knob's column in FONT_B) */
    default: pct_text(v, b);
    }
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

static uint16_t scale_rgb(uint16_t c, float k)
{
    uint32_t r = (uint32_t)((float)(c >> 11) * k), g = (uint32_t)((float)((c >> 5) & 63u) * k),
             b = (uint32_t)((float)(c & 31u) * k);
    return (uint16_t)(r << 11 | g << 5 | b);
}

/* ------------------------------------------------------------- pieces --- */
static int lfo_hint(void)              /* LFO held, no knob turned yet: the hint over the screen */
{
    return (ui.btn >> B_LFO & 1u) && !ui.lfo_used && !dlg.id;
}

static void draw_lfo_hint(void)        /* over whatever screen it is, under the header */
{
    cv_begin(240, 34, C_BLACK);
    cv_rect(0, 0, 240, 34, RGB(40, 34, 0));
    cv_rect(0, 0, 4, 34, KNOB_RGB[1]);
    cv_text(12, 2, &FONT_B, "LFO", KNOB_RGB[1]);
    cv_text(12, 18, &FONT_XS, "TURN A KNOB TO ADD AN LFO TO IT", C_WHITE);
    cv_rect(0, 33, 240, 1, KNOB_RGB[1]);
    cv_blit(0, 30);
}

/* HOME / SEQ: the send being turned, over the whole screen (Ableton's automation lane): the screen under it dimmed
 * (the steps as dark blocks, the beats as faint lines), one dashed line in steps on top, until it lapses */
static void lane_strip(int32_t y0, int32_t h)   /* (in screen rows y0..y0+h: the canvas holds 144 at most) */
{
    const pattern_t *p = shown();
    uint32_t s, j = ui.lane, i;
    int32_t prev = -1, k;
    const int32_t top = 40, bot = 196, cw = 15;
    cv_begin(240, (uint32_t)h, RGB(12, 6, 8));
    for (s = 4; s < NSTEP; s += 4)    /* the beats */
        cv_rect((int32_t)s * cw, 32 - y0, 1, 208, RGB(40, 18, 20));
    if (play.playing)                  /* where it plays */
        cv_rect((int32_t)play.step * cw, 32 - y0, cw, 208, RGB(34, 16, 18));
    for (s = 0; s < NSTEP; s++)        /* the steps, dim: the chosen instrument's lighter, the others below it */
        for (i = 0; i < NINST; i++)
            if (p->n[s][i].flags & N_ON) {
                int32_t y = i == ui.inst ? 206 : 238 - 2 * (int32_t)i;
                cv_rect((int32_t)s * cw + 2, y - y0, cw - 4, i == ui.inst ? 8 : 1,
                        i == ui.inst ? RGB(90, 30, 30) : RGB(60, 24, 26));
            }
    for (s = 0; s < NSTEP; s++) {      /* the line: a level a step, risers between, dashed */
        int32_t v = send_at(p, s, ui.inst, j), x = (int32_t)s * cw, y = bot - v * (bot - top) / 127;
        uint16_t c = (int)s == ui.hold_step ? C_WHITE : RGB(255, 70, 70);
        if (prev >= 0 && prev != y)
            for (k = prev < y ? prev : y; k < (prev < y ? y : prev); k += 5)
                cv_rect(x, k - y0, 2, 3, RGB(255, 70, 70));
        for (k = 0; k < cw; k += 5)
            cv_rect(x + k, y - y0, 3, 2, c);
        prev = y;
    }
    cv_blit(0, y0);
}

/* HOME / SEQ: the send being turned, over the whole screen (Ableton's automation lane): the screen under it dimmed
 * (the steps as dark blocks, the beats as faint lines), one dashed line in steps on top, until it lapses */
static void draw_lane(void)
{
    lane_strip(32, 104);
    lane_strip(136, 104);
}

static uint32_t fx_sig(void)           /* the effects sounding (each row's), and EDIT held: a change redraws the header */
{
    uint32_t r, s = ((ui.btn >> B_EDIT & 1u) ? 1u : 0u) | (lfo_hint() ? 2u : 0u);
    for (r = 0; r < NPROW; r++)
        s = s << 5 | pfx_active(r)->fx;
    return s;
}

static void header(const char *right, uint16_t right_c)
{
    char t[24], fx[32];
    uint32_t now = plat_ms(), r, n = 0;
    fx[0] = 0;                         /* the effects sounding, on any screen, in the title's place */
    for (r = 0; r < NPROW; r++)
        if (pfx_active(r)->fx) {
            const char *nm = PFX_NAME[r * 4u + pfx_active(r)->fx - 1u];
            if (n++ && text_w(&FONT_B, fx) + text_w(&FONT_B, nm) > 120) {
                text_cat(fx, "+");
                break;
            }
            if (n > 1)
                text_cat(fx, " ");
            text_cat(fx, nm);
        }
    if (fx[0]) {
        right = fx;
        right_c = KNOB_RGB[1];
    } else if (ui.btn >> B_EDIT & 1u) {
        right = "FX: WHITE KEYS";
        right_c = KNOB_RGB[1];
    }
    cv_begin(240, 30, C_BLACK);
    if (now < ui.msg_until) {
        int32_t x = cv_text(10, 7, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 7, &FONT_B, ui.msg[1], KNOB_RGB[2]);
    } else {
        int32_t x;
        int_text(ui.inst + 1, t);
        x = cv_text(10, 7, &FONT_B, t, C_GRAY);
        x = cv_text(x + 6, 7, &FONT_B, INST_NAME[ui.inst], (song.mute >> ui.inst & 1u) ? C_DIM : C_WHITE);
        if (song.mute >> ui.inst & 1u)
            cv_text(x + 6, 10, &FONT_XS, "MUTED", KNOB_RGB[3]);
        cv_text(230 - text_w(&FONT_B, right), 7, &FONT_B, right, right_c);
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

static void status_line(int32_t y)
{
    char t[24], n[8];
    int32_t x;
    cv_begin(240, 20, C_BLACK);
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
    x = cv_text(10, 3, &FONT_XS, t, play.playing ? C_WHITE : C_GRAY);
    if (seq_shown() != play.pat) {     /* another pattern chosen to edit (SEQ + SELECT) */
        text_cpy_edit(t, seq_shown());
        x = cv_text(x + 10, 3, &FONT_XS, t, KNOB_RGB[3]);
    }
    int_text(song.bpm, t);
    text_cat(t, " BPM");
    x = cv_text(x + 14, 3, &FONT_XS, t, C_GRAY);
    if (song.swing != 50u && seq_shown() == play.pat) {
        int_text(song.swing, t);
        text_cat(t, "% SW");
        cv_text(x + 10, 3, &FONT_XS, t, C_DIM);
    }
    if (ui.rec) {
        disc(196, 10, 4, RGB(255, 40, 40));
        cv_text(204, 3, &FONT_XS, "REC", RGB(255, 40, 40));
    }
    cv_blit(0, (uint32_t)y);
}

static void step_dots(int32_t y)
{
    const pattern_t *p = shown();
    uint32_t s;
    cv_begin(240, 14, C_BLACK);
    for (s = 0; s < NSTEP; s++) {
        int32_t x = 12 + (int32_t)s * 14 + (int32_t)(s / 4u) * 2;
        uint32_t f = p->n[s][ui.inst].flags;
        uint16_t c = (f & N_ON) ? GROUP_RGB[ui.inst] : C_LINE;
        cv_rect(x, 4, 10, 6, c);
        if (play.playing && s == play.step)
            cv_rect(x, 11, 10, 2, C_WHITE);
        if ((int)s == ui.sel_step)
            frame(x - 2, 2, 14, 10, C_WHITE);
    }
    cv_blit(0, (uint32_t)y);
}

static void card(int32_t k, const char *name, const char *value, uint32_t bar, int locked)
{
    int32_t x = 4 + k * 59, w = 55;
    if (!name[0])
        return;
    cv_text(x + 2, 6, &FONT_XS, name, KNOB_RGB[k]);
    cv_text(x + 2, 24, &FONT_B, value, locked ? KNOB_RGB[k] : C_WHITE);   /* every value the one size */
    cv_rect(x + 2, 46, w - 4, 3, C_LINE);
    cv_rect(x + 2, 46, (int32_t)((uint32_t)(w - 4) * bar / 127u), 3, KNOB_RGB[k]);
    if (locked)
        cv_rect(x + 2, 51, 6, 2, KNOB_RGB[k]);
}

static void foot(int32_t y, const char *a, const char *b)   /* two lines of hints (the steps' dots go under them) */
{
    cv_begin(240, (uint32_t)(240 - y < 30 ? 240 - y : 30), C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    cv_text(10, 4, &FONT_XS, a, C_DIM);
    if (b)
        cv_text(10, 18, &FONT_XS, b, C_DIM);
    cv_blit(0, (uint32_t)y);
}

/* -------------------------------------------------------------- HOME --- */
static int32_t node_x(uint32_t i)
{
    static const uint8_t AFTER[NINST] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};
    return 15 * (int32_t)AFTER[i] + 22;
}

/* how the Performance FX bend the picture (both themes) */
typedef struct {
    int pix, dark, outline, freeze, shuffle;
    float sag, wob;
} look_t;

static void look_now(look_t *l, uint32_t now)
{
    const volatile pfx_t *c = pfx_active(ROW_COLOR), *f = pfx_active(ROW_FILTER), *r = pfx_active(ROW_ROLL),
                         *h = pfx_active(ROW_CHAOS);
    static uint32_t tape_from;
    memset(l, 0, sizeof *l);
    l->pix = c->fx == PF_CRUSH || c->fx == PF_LORATE ? 6 : 0;             /* CRUSH / LO-RATE: pixels */
    l->dark = f->fx == PF_LP || f->fx == PF_LPSWEEP;                       /* LP: darker */
    l->outline = f->fx == PF_HP || f->fx == PF_HPSWEEP;                    /* HP: outlines */
    l->freeze = (r->fx >= PF_ROLL) && ((now / 66u) & 1u);                 /* ROLL / REPEAT: the frame sticks */
    l->shuffle = h->fx == PF_SHUFFLE;                                      /* SHUFFLE: places swapped */
    if (h->fx == PF_TAPESTOP) {                                            /* TAPE STOP: it sags */
        if (!tape_from)
            tape_from = now;
        l->sag = fm_minf((float)(now - tape_from) * 0.03f, 40.0f);
    } else {
        tape_from = 0;
    }
    l->wob = h->fx == PF_WARBLE ? 6.0f : 0.0f;                             /* WARBLE: a wave */
}

static uint16_t look_rgb(const look_t *l, uint16_t c) { return l->dark ? scale_rgb(c, 0.45f) : c; }

static void look_xy(const look_t *l, int32_t *x, int32_t *y, uint32_t now)
{
    if (l->wob != 0.0f)
        *x += (int32_t)(l->wob * fm_sinf((float)*y * 0.12f + (float)now * 0.008f));
    *y += (int32_t)l->sag;
    if (l->pix) {
        *x = *x / l->pix * l->pix;
        *y = *y / l->pix * l->pix;
    }
}

static void blob_draw(const look_t *l, int32_t x, int32_t y, int32_t r, uint16_t c)
{
    if (l->pix) {
        cv_rect(x - r, y - r, 2 * r, 2 * r, c);
    } else if (l->outline) {
        ring(x, y, r, c);
    } else {
        disc(x, y, r, c);
    }
}

/* theme 1: CONSTELLATION, the instruments as lights in their groups, rings at their hits */
static void home_constellation(const look_t *l, uint32_t now)
{
    uint32_t i, band;
    const int32_t top = 50, h = 70, cy = 70;
    for (band = 0; band < 2u; band++) {
        cv_begin(240, (uint32_t)h, C_BLACK);
        for (i = 0; i < NINST; i++) {
            uint32_t at = l->shuffle ? (i + now / 180u) % NINST : i;
            float g = ui.glow[i];
            int32_t x = node_x(at), y = cy - (int32_t)band * h;
            uint16_t c = (song.mute >> i & 1u) ? C_LINE : i == ui.inst ? C_WHITE : C_GRAY;
            look_xy(l, &x, &y, now);
            if (g > 0.02f) {
                uint16_t hc = look_rgb(l, GROUP_RGB[i]);
                ring(x, y, 8 + (int32_t)((1.0f - g) * 34.0f), scale_rgb(hc, g));
                ring(x, y, 7 + (int32_t)((1.0f - g) * 20.0f), scale_rgb(hc, g * 0.6f));
                blob_draw(l, x, y, 4 + (int32_t)(g * 5.0f), look_rgb(l, scale_rgb(C_WHITE, 0.4f + 0.6f * g)));
            } else {
                blob_draw(l, x, y, 4, look_rgb(l, c));
            }
            if (i == ui.inst)
                ring(x, y, 9, C_DIM);
        }
        cv_blit(0, (uint32_t)(top + (int32_t)band * h));
    }
}

/* theme 2: UMAMI, after the mood of Justin Tomchuk's Interface: a dark room where the light is the instrument.
 * The kick lights the room, the toms are lamps, the hats a failing tube, the cymbals settling dust, the clap and the
 * snare a switch, the riser a light coming closer, the bass the floor; stopped, the room sleeps and sometimes says
 * something */
static void home_umami(const look_t *l, uint32_t now)
{
    static const char *const SAY[6] = {"ARE YOU STILL THERE", "THE ROOM IS LISTENING", "NOTHING IS PLAYING. YET.",
                                       "IT HUMS WHEN YOU LEAVE", "KEEP THE LIGHTS ON", "WHO TURNED IT DOWN"};
    uint32_t band, i, seed = now / 70u;
    const int32_t top = 50, h = 70;
    float room = ui.glow[I_KICK] * 0.55f + ui.glow[I_808] * 0.25f, sw = fm_maxf(ui.glow[I_CLAP], ui.glow[I_SNARE]);
    int idle = !play.playing;
    for (i = 0; i < NINST; i++)
        idle &= ui.glow[i] < 0.02f;
    for (band = 0; band < 2u; band++) {
        int32_t y0 = (int32_t)band * h, y;
        uint16_t bg = look_rgb(l, scale_rgb(RGB(70, 90, 120), room));
        cv_begin(240, (uint32_t)h, bg);
        for (y = 0; y < h; y += 3)     /* the scan lines */
            cv_rect(0, y, 240, 1, scale_rgb(RGB(40, 44, 52), idle ? 0.35f : 0.7f));
        if (sw > 0.05f) {              /* a switch: the frame of the room flashes */
            uint16_t c = look_rgb(l, scale_rgb(C_WHITE, sw));
            cv_rect(0, band ? h - 3 : 0, 240, 3, c);
            cv_rect(0, 0, 3, h, c);
            cv_rect(237, 0, 3, h, c);
        }
        for (i = 0; i < 3u; i++) {     /* the toms (and the kick and 808): three lamps hanging in the dark */
            float g = i == 2u ? ui.glow[I_TOM] : i == 0u ? ui.glow[I_KICK] * 0.6f : ui.glow[I_808] * 0.6f;
            int32_t x = 60 + (int32_t)i * 60, ly = 26 - y0;
            look_xy(l, &x, &ly, now);
            cv_line(x, -y0, x, ly - 6, C_LINE);
            blob_draw(l, x, ly, 5, look_rgb(l, scale_rgb(RGB(255, 210, 140), 0.15f + 0.85f * g)));
            if (g > 0.05f)
                ring(x, ly, 8 + (int32_t)(g * 10.0f), look_rgb(l, scale_rgb(RGB(255, 180, 90), g * 0.6f)));
        }
        {                              /* the hats: a tube that flickers */
            float g = fm_maxf(ui.glow[I_CH], ui.glow[I_OH]);
            uint32_t flick = (seed * 2654435761u) >> 30;
            uint16_t c = look_rgb(l, scale_rgb(RGB(200, 230, 255), (g > 0.05f && flick) ? g : 0.06f));
            int32_t x = 70, ty = 8 - y0;
            look_xy(l, &x, &ty, now);
            cv_rect(x, ty, 100, 3, c);
        }
        {                              /* the cymbals and the lo-fi one: dust settling, or breaking into pixels */
            float g = fm_maxf(ui.glow[I_CYM], ui.glow[I_TRASH]);
            uint32_t n = (uint32_t)(g * 40.0f), r = 0x9E3779B9u;
            for (i = 0; i < n; i++) {
                int32_t x, py;
                r = r * 1664525u + 1013904223u;
                x = (int32_t)(r >> 24) % 240;
                py = (int32_t)((r >> 16 & 0xFFu) * 140u / 255u) + (int32_t)((1.0f - g) * 30.0f) - y0;
                look_xy(l, &x, &py, now);
                if (ui.glow[I_TRASH] > ui.glow[I_CYM])
                    cv_rect(x / 6 * 6, py / 6 * 6, 5, 5, look_rgb(l, scale_rgb(RGB(40, 215, 120), g)));
                else
                    cv_pset(x, py, look_rgb(l, scale_rgb(C_WHITE, g)));
            }
        }
        {                              /* the riser: a light coming out of the depth */
            float g = ui.glow[I_RISER];
            if (g > 0.02f) {
                int32_t x = 120, ry = 70 - y0;
                look_xy(l, &x, &ry, now);
                blob_draw(l, x, ry, 2 + (int32_t)((1.0f - g) * 30.0f), look_rgb(l, scale_rgb(RGB(255, 84, 120), g * 0.7f)));
            }
        }
        {                              /* the bass: the floor moves */
            float g = ui.glow[I_BASS];
            int32_t x, py = 0;
            for (x = 0; x < 240; x += 4) {
                int32_t fy = 130 - y0 + (int32_t)(g * 6.0f * fm_sinf((float)x * 0.06f + (float)now * 0.01f));
                int32_t xx = x;
                look_xy(l, &xx, &fy, now);
                if (x)
                    cv_line(xx - 4, py, xx, fy, look_rgb(l, scale_rgb(RGB(120, 110, 160), 0.2f + 0.8f * g)));
                py = fy;
            }
        }
        if (idle && ((now / 9000u) & 1u) && band == 1u) {   /* the room, asleep, says something */
            const char *s = SAY[(now / 18000u) % 6u];
            cv_text(120 - text_w(&FONT_T, s) / 2, 40, &FONT_T, s, C_DIM);
        }
        cv_blit(0, (uint32_t)(top + y0));
    }
}

static void draw_home(void)
{
    look_t l;
    uint32_t now = plat_ms();
    look_now(&l, now);
    if (l.freeze)
        return;
    if (ui.theme)
        home_umami(&l, now);
    else
        home_constellation(&l, now);
}

static void home_foot(void)
{
    char t[24];
    cv_begin(240, 34, C_BLACK);
    cv_text(10, 2, &FONT_XS, ui.arp ? "ARP: KEYS PLAY THE INSTRUMENT" :
                             ui.rec ? "WHITE KEYS: STEPS   BLACK: LIVE" : "BLACK KEYS: INSTRUMENTS", C_GRAY);
    cv_text(10, 18, &FONT_XS, "K1-K3: SENDS   K4: IN VEL", C_DIM);
    int_text((int32_t)plat_cpu_pct(), t);
    text_cat(t, "% CPU");
    cv_text(230 - text_w(&FONT_XS, t), 18, &FONT_XS, t, C_DIM);
    cv_blit(0, 206);
}

/* -------------------------------------------------------------- pages --- */
static void draw_curves(uint32_t inst, const uint8_t *pv, int32_t y0, int32_t h)
{
    float span = 1.0f, pitch;
    int32_t x, pax = 0, pay = 0, ppx = 0, ppy = 0;
    (void)drum_shape(inst, pv, 0.0f, &pitch, &span);
    cv_rect(8, y0 + h, 224, 1, C_LINE);
    for (x = 0; x <= 224; x += 2) {
        float t = span * (float)x / 224.0f, sp;
        float a = drum_shape(inst, pv, t, &pitch, &sp);
        int32_t ay = y0 + h - (int32_t)(fm_clampf(a, 0.0f, 1.0f) * (float)(h - 2));
        int32_t py = y0 + h - (int32_t)(fm_clampf(pitch, 0.0f, 1.0f) * (float)(h - 2));
        if (x) {
            cv_line(ppx, ppy, x + 8, py, KNOB_RGB[1]);
            cv_line(pax, pay, x + 8, ay, C_WHITE);
        }
        pax = ppx = x + 8;
        pay = ay;
        ppy = py;
    }
    cv_text(8, y0 - 14, &FONT_XS, "LEVEL", C_WHITE);
    cv_text(60, y0 - 14, &FONT_XS, drum_engine[inst] == ENG_RISER ? "RISE" : drum_engine[inst] == ENG_BASS ? "FILTER" : "PITCH",
            KNOB_RGB[1]);
}

static void draw_step_edit(void)
{
    static const char *const N[4] = {"MICRO", "ROLL", "PITCH", "VEL"};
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
            text_cat(t, "/24");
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
    int locks = ui.seq_mode && ui.sel_step >= 0;
    for (k = 0; k < NPARAM; k++)
        pv[k] = (uint8_t)param_now(inst, k);
    cv_begin(240, 144, C_BLACK);
    if (ui.page == PG_STEP) {
        draw_step_edit();
    } else {
        for (k = 0; k < 4u; k++) {
            uint32_t p = ui.page * 4u + k;
            pinfo_t pi;
            drum_pinfo(inst, p, pv, &pi);
            pinfo_text(&pi, pv[p], t);
            card((int32_t)k, pi.name, t, pv[p], locks && seq_lock_get(shown(), (uint32_t)ui.sel_step, inst, p) >= 0);
        }
        draw_curves(inst, pv, 82, 58);
    }
    cv_blit(0, 34);
    if (locks) {
        uint32_t i, n = 0;
        for (i = 0; i < NINST; i++)
            n += ui.sel_mask >> i & 1u;
        cv_begin(240, 28, C_BLACK);
        cv_rect(0, 0, 240, 1, C_LINE);
        cv_text(10, 8, &FONT_XS, n > 1u ? "LOCKS ON THE SELECTED" : "LOCK ON THIS STEP", KNOB_RGB[2]);
        cv_blit(0, 178);
    } else {
        cv_begin(240, 28, C_BLACK);
        cv_rect(0, 0, 240, 1, C_LINE);
        cv_text(10, 8, &FONT_XS, ui.page == PG_STEP ? "SELECT / K1: MICRO   K2-K4: EDIT" : "K1-K4: EDIT   BLACK KEYS: PLAY",
                C_DIM);
        cv_blit(0, 178);
    }
}

/* -------------------------------------------------------------- SEQ --- */
static void draw_seq(void)
{
    const pattern_t *p = shown();
    uint32_t band, i, s;
    const int32_t x0 = 30, cw = 13, rh = 13;
    for (band = 0; band < 2u; band++) {
        uint32_t r0 = band ? 6u : 0u, r1 = band ? NINST : 6u;
        cv_begin(240, (uint32_t)((r1 - r0) * (uint32_t)rh), C_BLACK);
        for (i = r0; i < r1; i++) {
            int32_t y = (int32_t)(i - r0) * rh;
            uint16_t lc = i == ui.inst ? C_WHITE : (song.mute >> i & 1u) ? C_LINE : C_GRAY;
            cv_text(4, y, &FONT_T, INST_SHORT[i], lc);
            for (s = 0; s < NSTEP; s++) {
                int32_t x = x0 + (int32_t)s * cw;
                uint32_t f = p->n[s][i].flags;
                if (f & N_TIE)         /* a tie: a bar joined to the note before */
                    cv_rect(x - 2, y + 4, cw, rh - 8, GROUP_RGB[i]);
                else if (f & N_ON)
                    cv_rect(x + 1, y + 2, cw - 3, rh - 4, GROUP_RGB[i]);
                else
                    cv_rect(x + 5, y + 5, 2, 2, s % 4u ? C_LINE : C_GRAY);
                if ((f & N_ON) && p->n[s][i].roll > 1u)
                    cv_rect(x + 1, y + rh - 3, cw - 3, 1, C_WHITE);
                if ((int)s == ui.sel_step && (ui.sel_mask >> i & 1u))
                    frame(x, y + 1, cw - 1, rh - 2, C_WHITE);
            }
            if (play.playing && seq_shown() == play.pat)
                cv_rect(x0 + (int32_t)play.step * cw, (int32_t)(i - r0) * rh, cw - 1, 1, C_WHITE);
            if (ui.arp && i == ui.inst) {   /* ARP: the cursor, on the instrument's row */
                frame(x0 + (int32_t)ui.cur * cw, (int32_t)(i - r0) * rh, cw - 1, rh, KNOB_RGB[0]);
            }
        }
        cv_blit(0, (uint32_t)(52 + (int32_t)r0 * rh));
    }
    if (ui.arp)
        foot(198, ui.rec ? "NOTE: TO THE CURSOR   SAME: OFF" : "KEYS: NOTES   REC: INTO STEPS",
             "SELECT: CURSOR   ALGO: ERASER");
    else
    foot(198, ui.sel_step < 0 ? (ui.rec ? "REC + TAP: PUT / TAKE OFF   HOLD: EDIT" : "HOLD: EDIT   REC: CHANGE STEPS")
                              : "BLACK: SELECT   EDIT: STEP EDIT",
         "K1-K3: SENDS (STEP HELD: ITS)   K4: IN VEL");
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

static void draw_mix(void)             /* MIX: the chosen instrument's level and pan; WIDTH; all eleven below */
{
    char t[24];
    uint32_t i;
    cv_begin(240, 144, C_BLACK);
    int_text(drum_level[ui.inst], t); /* (100: as it is) */
    text_cat(t, "%");
    card(0, "LEVEL", t, drum_level[ui.inst], 0);
    pan_text(drum_pan[ui.inst], t);
    card(1, "PAN", t, drum_pan[ui.inst], 0);
    pct_text(glo_param[G_MIX][3], t);
    card(3, "WIDTH", t, glo_param[G_MIX][3], 0);
    for (i = 0; i < NINST; i++) {      /* a level bar each, its place under it, the chorus as a halo */
        int32_t x = 8 + (int32_t)i * 21, h = (int32_t)(drum_level[i] * 50u / 127u);
        int32_t px = x + (int32_t)(drum_pan[i] * 15u / 127u);
        cv_rect(x, 118 - 50, 16, 50, i == ui.inst ? C_DIM : C_LINE);
        cv_rect(x, 118 - h, 16, h, (plat_keys() >> BLACK[i] & 1u) ? C_WHITE : GROUP_RGB[i]);
        cv_rect(x, 122, 16, 1, C_LINE);
        cv_rect(px, 120, 2, 5, i == ui.inst ? C_WHITE : C_GRAY);
        cv_text(x + 8 - text_w(&FONT_T, INST_CODE[i]) / 2, 128, &FONT_T, INST_CODE[i], i == ui.inst ? C_WHITE : C_DIM);
    }
    cv_blit(0, 34);
    foot(186, "K1 / SELECT: LEVEL   K2: PAN   K4: WIDTH", "BLACK: INSTRUMENT   GLO: NEXT PAGE");
}

static void draw_glo(void)
{
    char t[24];
    uint32_t k, i, g = ui.glo_page;
    if (g == G_MIX) {
        draw_mix();
        return;
    }
    cv_begin(240, 144, C_BLACK);
    for (k = 0; k < 4u; k++) {
        uint32_t v = glo_param[g][k];
        if (!GLO_KNOB[g][k][0])
            continue;
        if (g == G_DELAY && k == 0u) {
            static const char *const T[6] = {"1/16", "1/8", "3/16", "1/4", "3/8", "1/2"};
            t[0] = 0;
            text_cat(t, T[v * 6u / 128u]);
        } else {
            pct_text(v, t);
        }
        card((int32_t)k, GLO_KNOB[g][k], t, v, 0);
    }
    /* the instruments' sends to it (the sidechain: how much each ducks) */
    if (g != G_COMP) {
        t[0] = 0;                      /* the chosen instrument's, in numbers */
        text_cat(t, INST_NAME[ui.inst]);
        text_cat(t, g == G_SC ? " DUCKS " : " SENDS ");
        {
            char n[8];
            pct_text(g == G_SC ? drum_duck[ui.inst] : drum_send[ui.inst][g], n);
            text_cat(t, n);
        }
        cv_text(8, 62, &FONT_XS, t, GROUP_RGB[ui.inst]);
        for (i = 0; i < NINST; i++) {
            uint32_t v = g == G_SC ? drum_duck[i] : drum_send[i][g];
            int32_t x = 8 + (int32_t)i * 21, h = (int32_t)(v * 50u / 127u);
            cv_rect(x, 132 - 50, 16, 50, i == ui.inst ? C_DIM : C_LINE);
            cv_rect(x, 132 - h, 16, h, (plat_keys() >> BLACK[i] & 1u) ? C_WHITE : GROUP_RGB[i]);
            cv_text(x + 8 - text_w(&FONT_T, INST_CODE[i]) / 2, 132, &FONT_T, INST_CODE[i], i == ui.inst ? C_WHITE : C_DIM);
        }
    }
    cv_blit(0, 34);
    foot(186, "GLO: NEXT PAGE   K1-K4: EDIT", g == G_COMP ? "ON THE WHOLE MIX" : "SELECT: THE SEND   BLACK: INSTRUMENT");
}

/* --------------------------------------------------- Performance FX --- */
static void draw_pfx(void)
{
    const pattern_t *p = shown();
    char t[16];
    uint32_t r, s;
    int held = (ui.btn >> B_EDIT & 1u) && ui.pfx_key >= 0;
    cv_begin(240, 144, C_BLACK);
    if (held) {                        /* an effect held: its name and knobs */
        uint32_t key = (uint32_t)ui.pfx_key, row = key / 4u, k;
        cv_text(10, 64, &FONT_M, PFX_NAME[key], C_WHITE);
        for (k = 0; k < 4u; k++) {
            uint32_t v = pfx_live[row].v[k];
            pct_text(v, t);
            card((int32_t)k, PFX_KNOB[key][k], t, v, 0);
        }
        if (ui.rec && play.playing)
            cv_text(10, 100, &FONT_XS, "RECORDING ONTO THE STEPS", RGB(255, 40, 40));
    } else if (ui.btn >> B_EDIT & 1u) {   /* EDIT held: the sixteen, as the keys */
        for (s = 0; s < 16u; s++) {
            int32_t x = 6 + (int32_t)(s % 4u) * 58, y = 8 + (int32_t)(s / 4u) * 32;
            const volatile pfx_t *a = pfx_active(s / 4u);
            uint16_t c = a->fx == s % 4u + 1u ? C_WHITE : C_GRAY;
            frame(x, y, 54, 26, a->fx == s % 4u + 1u ? KNOB_RGB[s / 4u] : C_LINE);
            cv_text(x + 4, y + 6, &FONT_XS, PFX_NAME[s], c);
        }
    } else {                           /* PERFORMANCE FX SEQ: the recorded effects on the steps */
        static const char *const ROW[NROW] = {"COLOR", "FILTER", "ROLL", "CHAOS"};
        for (r = 0; r < NROW; r++) {
            int32_t y = 10 + (int32_t)r * 26;
            cv_text(4, y + 2, &FONT_T, ROW[r], C_GRAY);
            for (s = 0; s < NSTEP; s++) {
                uint32_t f = p->fx[s][r].fx;
                int32_t x = 46 + (int32_t)s * 12;
                if (f & 0x7Fu) {
                    uint16_t c = (f & FX_MUTE) ? C_DIM : KNOB_RGB[r];
                    cv_rect(x, y, 10, 14, c);
                    t[0] = (char)('0' + (f & 0x7Fu));
                    t[1] = 0;
                    cv_text(x + 2, y + 1, &FONT_T, t, C_BLACK);
                } else {
                    cv_rect(x + 4, y + 6, 2, 2, s % 4u ? C_LINE : C_GRAY);
                }
            }
            if (play.playing)
                cv_rect(46 + (int32_t)play.step * 12, y + 16, 10, 2, C_WHITE);
        }
    }
    cv_blit(0, 34);
    foot(186, held ? "K1-K4: THE EFFECT'S KNOBS" : "EDIT HELD + WHITE KEY: PLAY AN FX",
         held ? (ui.rec ? "REC: WRITTEN ON THE STEPS" : "REC ON TO RECORD") : "WHITE: MUTE A STEP'S FX");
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
    int idx[NLFO], n = lfo_list(idx), i, sel = ui.lfo_sel < n ? ui.lfo_sel : n - 1, first;
    char t[24], u[8];
    cv_begin(240, 144, C_BLACK);
    if (!n) {
        cv_text(10, 40, &FONT_B, "NO LFO HERE YET", C_GRAY);
        cv_text(10, 70, &FONT_XS, "HOLD LFO AND TURN A KNOB", C_DIM);
        cv_text(10, 86, &FONT_XS, "ON ENGINE / ENV / FX: ITS PARAMETER", C_DIM);
        cv_text(10, 102, &FONT_XS, "GETS AN LFO. IN SEQ: ON THE STEP", C_DIM);
    } else {
        const lfo_t *l = &song.lfo[idx[sel]];
        uint8_t pv[NPARAM];
        pinfo_t pi;
        int32_t x, py = 0;
        for (i = 0; i < NPARAM; i++)
            pv[i] = drum_param[ui.inst][i];
        drum_pinfo(ui.inst, l->param, pv, &pi);
        lfo_rate_text(l->rate, t);
        card(0, "RATE", t, l->rate, 0);
        card(1, "SHAPE", SHAPE[l->shape], (uint32_t)l->shape * 127u / (NSHAPE - 1u), 0);
        pct_text(l->depth, t);
        card(2, "DEPTH", t, l->depth, 0);
        card(3, "TARGET", pi.name, (uint32_t)l->param * 127u / 11u, 0);
        for (x = 0; x <= 110; x++) {   /* the shape */
            float w = lfo_wave(l->shape, (float)x / 110.0f, (uint32_t)x / 14u);
            int32_t y = 80 - (int32_t)(w * 16.0f);
            if (x)
                cv_line(8 + x - 1, py, 8 + x, y, KNOB_RGB[1]);
            py = y;
        }
        first = sel > 3 ? sel - 3 : 0;  /* the list */
        for (i = first; i < n && i < first + 4; i++) {
            const lfo_t *q = &song.lfo[idx[i]];
            int32_t y = 60 + (i - first) * 20;
            drum_pinfo(ui.inst, q->param, pv, &pi);
            t[0] = 0;
            text_cat(t, pi.name);
            cv_text(130, y, &FONT_XS, t, i == sel ? C_WHITE : C_GRAY);
            t[0] = 0;
            if (q->step == LFO_ALL)
                text_cat(t, "ALL");
            else {
                text_cat(t, "S");
                int_text(q->step + 1, u);
                text_cat(t, u);
            }
            cv_text(200, y, &FONT_XS, t, i == sel ? KNOB_RGB[2] : C_DIM);
            if (i == sel)
                cv_rect(124, y + 2, 3, 10, C_WHITE);
        }
    }
    cv_blit(0, 34);
    foot(186, "SELECT: CHOOSE   K1-K4: EDIT", "OCT-: DELETE   LFO HELD + KNOB: ADD");
}

/* ---------------------------------------------------------- VELOCITY --- */
static void draw_vel(void)
{
    static const char *const LV[3] = {"LOW", "MID", "HIGH"};
    char t[24], u[8];
    int32_t k, s;
    cv_begin(240, 144, C_BLACK);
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
    for (s = 0; s < (int32_t)NSTEP; s++) {     /* the shape as dots (OP-1 Field style); the hits lit */
        int32_t cx = 16 + s * 14, lv = VSHAPE[vg.shape][s] - '0';
        int hit = vg.was[s].flags & N_ON;
        uint16_t c = hit ? KNOB_RGB[3 - lv] : C_LINE;
        disc(cx, 96, 2 + lv * 2, c);
        if (!hit)
            disc(cx, 96, lv * 2, C_BLACK);
        if (play.playing && play.pat == vg.pat && (uint32_t)s == play.step)
            cv_rect(cx - 5, 107, 10, 2, C_WHITE);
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
        text_cat(t, "/24");
    }
    cv_text(8, 120, &FONT_XS, t, vg.shift ? C_WHITE : C_GRAY);
    cv_rect(150, 126, 80, 1, C_LINE);
    cv_rect(190, 122, 1, 9, C_DIM);
    cv_rect(190 + vg.shift * 3 - 1, 121, 3, 11, vg.shift < 0 ? KNOB_RGB[1] : vg.shift > 0 ? KNOB_RGB[3] : C_GRAY);
    cv_blit(0, 34);
    foot(186, "SELECT: RUSHING OR DRAGGING?!", "OCT+: APPLY   OCT-: CANCEL   K1: SHAPE");
}

/* ----------------------------------------------------------- dialogs --- */
static void draw_dialog(void)
{
    cv_begin(240, 144, C_BLACK);
    frame(6, 10, 228, 124, KNOB_RGB[2]);
    cv_text(18, 30, &FONT_B, dlg.l1, C_WHITE);
    cv_text(18, 56, &FONT_XS, dlg.l2, C_GRAY);
    cv_rect(18, 92, 96, 26, C_LINE);
    cv_text(26, 98, &FONT_XS, "OCT-  NO", C_WHITE);
    cv_rect(126, 92, 96, 26, KNOB_RGB[1]);
    cv_text(134, 98, &FONT_XS, "OCT+  YES", C_BLACK);
    cv_blit(0, 48);
}

static void draw_browse(void)
{
    uint8_t ids[NSLOT + 1];
    int np = br_projects(ids), i, used = 0, first = ui.br_proj > 5 ? ui.br_proj - 5 : 0;
    char t[40], n[8];
    cv_begin(240, 144, C_BLACK);
    cv_text(8, 4, &FONT_XS, "PROJECTS", KNOB_RGB[0]);
    for (i = first; i <= np && i < first + 6; i++) {   /* the projects, then NEW PROJECT */
        int32_t y = 22 + (i - first) * 18;
        int sel = i == ui.br_proj;
        t[0] = 0;
        if (i == np) {
            text_cat(t, "+ NEW PROJECT");
        } else {
            text_cat(t, "PROJECT ");
            int_text(ids[i] + 1, n);
            text_cat(t, n);
        }
        if (sel)
            cv_rect(6, y - 1, 228, 17, C_LINE);
        cv_text(10, y, &FONT_XS, t, sel ? C_WHITE : C_GRAY);
        if (i < np)
            cv_text(150, y, &FONT_XS, ids[i] == proj_id ? "WORKING ON" : "SAVED",
                    ids[i] == proj_id ? KNOB_RGB[2] : C_DIM);
        if (i < np && ids[i] == proj_id && slot_of(proj_id) < 0)
            cv_text(214, y, &FONT_XS, "NEW", KNOB_RGB[3]);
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
    foot(186, "SELECT: PROJECT   SAVE: KEEP THIS ONE", "OCT+: LOAD   OCT-: DELETE   HOME: BACK");
}

static void bottom_dots(void)           /* every screen's last rows: the chosen instrument's steps, as on HOME */
{
    cv_begin(240, 24, C_BLACK);
    cv_blit(0, 216);
    step_dots(222);
}

/* ------------------------------------------------------------ the frame --- */
int app_stats_quiet(void) { return !play.playing; }

void app_ui_init(void)
{
    plat_stats_enable(1);              /* the debug stats every 5 minutes (tools/fm1_remote.py stats): late halves etc. */
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    static uint32_t shown_screen = 0xFFu, msg_was, last_step = 0xFFu, last_pat = 0xFFu, last_play, last_fx;
    uint32_t now = plat_ms(), i, ps, scr;
    int anim = 0, moved;
    input();
    for (i = 0; i < NINST; i++) {
        uint32_t h = drum_hits[i];
        if (h != ui.hits_seen[i]) {
            ui.hits_seen[i] = h;
            ui.glow[i] = 0.35f + 0.65f * drum_hit_vel[i];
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
        lcd_fill(0, 0, 240, 240, C_BLACK);
        ui.redraw = 1;
    }
    scr = ui.screen;                   /* (EDIT held: the effects on the screen one is on; the header names them) */
    if (dlg.id)
        scr = 0x80u;
    if (fx_sig() != last_fx) {
        last_fx = fx_sig();
        ui.redraw = 1;
    }
    if (scr != shown_screen) {
        shown_screen = scr;
        lcd_fill(0, 0, 240, 240, C_BLACK);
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
            draw_dialog();
        }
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
        if (ui.redraw)
            header(ui.arp ? "ARP" : "HOME", ui.arp ? KNOB_RGB[2] : C_GRAY);
        if (ui.redraw || moved)
            status_line(30);
        if (ui.theme && !play.playing)
            anim = 1;                  /* (the sleeping room still moves now and then) */
        for (i = 0; i < NPROW; i++)
            if (pfx_active(i)->fx)
                anim = 1;
        if (ui.redraw || (anim && now - ui.anim_at >= (ui.theme ? (play.playing ? 70u : 500u) : 33u))) {
            ui.anim_at = now;
            draw_home();
            for (i = 0; i < NINST; i++)    /* (TAPE STOP: the lights fade slower) */
                ui.glow[i] = ui.glow[i] < 0.02f ? 0.0f :
                             ui.glow[i] * (pfx_active(ROW_CHAOS)->fx == PF_TAPESTOP ? 0.95f : ui.theme ? 0.75f : 0.86f);
        }
        if (ui.redraw || ui.redraw_page || moved)
            step_dots(190);
        if (ui.redraw)
            home_foot();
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
            header("VELOCITY", KNOB_RGB[3]);
        if (ui.redraw || ui.redraw_page || moved)
            draw_vel();
        if (ui.redraw || ui.redraw_page || moved)
            bottom_dots();
    } else if (scr == SCR_LFO) {
        if (ui.redraw)
            header("LFO", KNOB_RGB[1]);
        if (ui.redraw || ui.redraw_page)
            draw_lfo();
        if (ui.redraw || ui.redraw_page || moved)
            bottom_dots();
    } else if (scr == SCR_PFX) {
        if (ui.redraw)
            header("PERF FX SEQ", KNOB_RGB[3]);
        if (ui.redraw || ui.redraw_page || moved)
            draw_pfx();
        if (ui.redraw || ui.redraw_page || moved)
            bottom_dots();
    } else if (ui.redraw || ui.redraw_page) {
        if (ui.redraw) {
            char t[24];
            t[0] = 0;
            if (ui.seq_mode && ui.sel_step >= 0) {
                char n[4];
                text_cat(t, ui.page == PG_STEP ? "STEP EDIT " : "STEP ");
                int_text(ui.sel_step + 1, n);
                text_cat(t, n);
            } else {
                text_cat(t, PAGE_NAME[ui.page]);
            }
            header(t, KNOB_RGB[ui.page & 3u]);
        }
        draw_page();
        if (ui.redraw)
            step_dots(214);
    } else if (moved) {
        step_dots(214);
    }

    if (lfo_hint() && scr != 0x80u)    /* (drawn last: on top) */
        draw_lfo_hint();
    ui.redraw = ui.redraw_page = 0;
}
