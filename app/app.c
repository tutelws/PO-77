/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* OP-69, milestone 0: the eleven instruments on the black keys, the three MEMBRANE ones playing (KICK, 808, TOM);
 * their sound on three pages of the four knobs (SEL: ENGINE, ENV, FX); ARP plays the chosen instrument on every key;
 * HOME shows the instruments as lights that answer the hits. Part of the unity build (device/unity.c,
 * host/plat_host.c), after the platform: gfx.c and announce.c are in scope. The sound is dsp/drum.c. */
#include "fastmath.h"
#include "dsp/drum.h"

static const char *const INST_NAME[NINST] = {"KICK", "808", "TOM", "CLAP", "SNARE", "C.HAT", "O.HAT", "CYMBAL",
                                             "LO-FI", "RISER", "BASS"};
static const char *const PAGE_NAME[NPAGE] = {"ENGINE", "ENV", "FX"};
static const uint8_t BLACK[NINST] = PLAT_BLACK_KEYS;
#define KEY_C4 7                       /* key 7 is C4: ARP's untransposed note */

/* the knobs' colours: each knob's parameter is drawn in its colour */
static const uint16_t KNOB_RGB[4] = {RGB(64, 150, 255), RGB(40, 215, 120), RGB(255, 186, 0), RGB(255, 84, 120)};

/* ----------------------------------------------------------------- state --- */
enum { SCR_HOME, SCR_PAGE };
static struct {
    uint8_t inst;                      /* the instrument chosen (lit on its black key) */
    uint8_t screen, page;              /* HOME, or a page of the knobs */
    uint8_t arp;                       /* ARP: the instrument chromatic on every key */
    int8_t octave;                     /* ARP's octave, -2 .. +2 */
    int8_t semis[NINST];               /* each instrument's last note in ARP, from its tune (kept with the kit) */
    int8_t arp_key;                    /* the key ARP played last (-1 none) */
    uint32_t keys, btn;                /* held at the last input */
    char msg[2][24];
    uint32_t msg_until;
    uint8_t redraw, redraw_page;
    uint32_t hits_seen[NINST];
    float glow[NINST];                 /* HOME: each instrument's light, 1 at a hit, fading */
    uint32_t anim_at;
} ui;

static inline float vel_of(uint32_t inst) { return (float)drum_param[inst][P_VEL] * (1.0f / 127.0f); }

/* ------------------------------------------------------------------ sound --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { drum_render(lr, n, master_q12); }
void app_panic(void) { drum_silence(); }
void app_init(void)
{
    uint32_t i;
    drum_defaults();
    for (i = 0; i < NINST; i++)
        ui.semis[i] = 0;
    ui.arp_key = -1;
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

static void note_name(int32_t note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[12];
    b[0] = 0;
    text_cat(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}

static void pct_text(uint32_t v, char *b)       /* 0..127 as 0..100 % */
{
    int_text((int32_t)((v * 100u + 63u) / 127u), b);
    text_cat(b, "%");
}

static void time_text(float s, char *b)          /* "450MS", "1.2S" */
{
    if (s < 1.0f) {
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

static void hz_text(float hz, char *b)          /* "300", "1.2K" */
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

/* a parameter's name and its value as the screen shows them */
static const char *param_name(uint32_t inst, uint32_t p)
{
    static const char *const N[NPARAM] = {"TUNE", "CLICK", "BODY", "MODEL", "DECAY", "PITCH", "P.TIME", "CURVE",
                                          "FILTER", "RESO", "DRIVE", "VEL"};
    if (drum_engine[inst] == ENG_MEMBRANE) {
        if (p == P_CLICK && drum_model(inst) == MODEL_TOM)
            return "STICK";
        if (p == P_CURVE && drum_model(inst) == MODEL_808)
            return "GLIDE";
    }
    return N[p];
}

static void param_value(uint32_t inst, uint32_t p, char *b)
{
    static const char *const MODEL[3] = {"KICK", "TOM", "808"};
    uint32_t v = drum_param[inst][p];
    b[0] = 0;
    if (drum_engine[inst] != ENG_MEMBRANE) {
        int_text((int32_t)v, b);
        return;
    }
    switch (p) {
    case P_TUNE:
        if (drum_model(inst) == MODEL_808) {
            note_name(12 + (int32_t)((v * 24u + 63u) / 127u), b);
        } else {
            hz_text(membrane_freq(inst), b);
            text_cat(b, "HZ");
        }
        break;
    case P_MODEL: text_cat(b, MODEL[drum_model(inst)]); break;
    case P_DECAY: time_text(membrane_decay_s(inst), b); break;
    case P_PTIME: time_text(membrane_ptime_s(inst), b); break;
    case P_CURVE:
        if (drum_model(inst) == MODEL_808)
            time_text(membrane_glide_s(inst), b);
        else
            pct_text(v, b);
        break;
    case P_FILTER: {
        float f = filter_hz(inst);
        if (f == 0.0f)
            text_cat(b, "OFF");
        else {
            char t[12];
            text_cat(b, f < 0.0f ? "LP " : "HP ");
            hz_text(fm_fabsf(f), t);
            text_cat(b, t);
        }
        break;
    }
    case P_VEL: int_text((int32_t)v, b); break;
    default: pct_text(v, b); break;
    }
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
    ui.redraw = 1;
}

/* ------------------------------------------------------------------ input --- */
static void knob_turn(uint32_t k, int32_t d)
{
    uint32_t p = ui.page * 4u + k, inst = ui.inst;
    int32_t v = drum_param[inst][p];
    if (drum_engine[inst] == ENG_MEMBRANE && p == P_MODEL) {   /* three models: a detent each */
        int32_t m = clamp(drum_model(inst) + (d > 0 ? 1 : -1), 0, 2);
        v = m == 0 ? 0 : m == 1 ? 64 : 127;
    } else {
        v = clamp(v + d, 0, 127);
    }
    drum_param[inst][p] = (uint8_t)v;
    ui.redraw_page = 1;
}

static void show_page(uint32_t page)
{
    ui.screen = SCR_PAGE;
    ui.page = (uint8_t)page;
    ui.redraw = 1;
}

static void lights(void)
{
    uint32_t bright_b = 0, bright_k = 0, dim_k = 0, mid_k = 0, i;
    static const uint8_t PAGE_BTN[NPAGE] = {B_SEL, B_ENV, B_FX};
    if (ui.screen == SCR_HOME)
        bright_b |= 1u << B_HOME;
    else
        bright_b |= 1u << PAGE_BTN[ui.page];
    if (ui.arp)
        bright_b |= 1u << B_ARP;
    for (i = 0; i < NINST; i++)        /* the instruments that play: dim; the chosen one: bright */
        if (drum_engine[i] != ENG_NONE)
            dim_k |= 1u << BLACK[i];
    bright_k |= 1u << BLACK[ui.inst];
    if (ui.arp && ui.arp_key >= 0)
        mid_k |= 1u << ui.arp_key;
    bright_b |= ui.btn;                /* a held button lights while held */
    plat_lights(bright_b, bright_k | (ui.keys & ~mid_k), 0, dim_k, 1);
    plat_lights_mid(0, mid_k);
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), press = btn & ~ui.btn, down = keys & ~ui.keys, k, i;
    if (press & (1u << B_HOME)) {
        ui.screen = SCR_HOME;
        ui.arp = 0;
        ui.redraw = 1;
    }
    if (press & (1u << B_SEL))
        show_page(PG_ENGINE);
    if (press & (1u << B_ENV))
        show_page(PG_ENV);
    if (press & (1u << B_FX))
        show_page(PG_FX);
    if (press & (1u << B_ARP)) {
        ui.arp = (uint8_t)!ui.arp;
        app_say("ARP", ui.arp ? "ON" : "OFF");
    }
    if (ui.arp && (press & (1u << B_OCTDN | 1u << B_OCTUP))) {
        int32_t o = clamp(ui.octave + ((press >> B_OCTUP & 1u) ? 1 : -1), -2, 2);
        char t[4] = {o < 0 ? '-' : '+', (char)('0' + (o < 0 ? -o : o)), 0};
        ui.octave = (int8_t)o;
        app_say("OCTAVE", t);
    }
    for (k = 0; k < NKEYS; k++) {
        if (!(down >> k & 1u))
            continue;
        if (ui.arp) {                   /* the chosen instrument, chromatic from C4 */
            int32_t s = (int32_t)k - KEY_C4 + 12 * ui.octave;
            ui.semis[ui.inst] = (int8_t)s;
            ui.arp_key = (int8_t)k;
            drum_hit(ui.inst, vel_of(ui.inst), (float)s);
        } else {
            for (i = 0; i < NINST; i++)
                if (BLACK[i] == k) {    /* a black key: that instrument, chosen and played */
                    if (ui.inst != i) {
                        ui.inst = (uint8_t)i;
                        ui.redraw = 1;
                    }
                    drum_hit(i, vel_of(i), (float)ui.semis[i]);
                }
        }
    }
    for (k = 0; k < 4u; k++) {
        int32_t d = plat_enc(EN_K1 + (int)k);
        if (!d)
            continue;
        if (ui.screen == SCR_HOME)     /* a knob turned on HOME: back to the last page */
            show_page(ui.page);
        knob_turn(k, d);
    }
    ui.keys = keys;
    ui.btn = btn;
    lights();
}

void app_input_only(void) { input(); }

/* ------------------------------------------------------------------ draw --- */
static void disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)   /* a filled circle, row by row */
{
    int32_t y;
    for (y = -r; y <= r; y++) {
        int32_t w = (int32_t)fm_sqrtf((float)(r * r - y * y) + 0.5f);
        cv_rect(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}

static void ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)   /* a circle's outline (midpoint) */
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

static uint16_t scale_rgb(uint16_t c, float k)  /* a colour dimmed to k (0..1) */
{
    uint32_t r = (uint32_t)((float)(c >> 11) * k), g = (uint32_t)((float)((c >> 5) & 63u) * k),
             b = (uint32_t)((float)(c & 31u) * k);
    return (uint16_t)(r << 11 | g << 5 | b);
}

static void header(const char *right, uint16_t right_c)
{
    char t[24];
    uint32_t now = plat_ms();
    cv_begin(240, 30, C_BLACK);
    if (now < ui.msg_until) {
        int32_t x = cv_text(10, 7, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 7, &FONT_B, ui.msg[1], KNOB_RGB[2]);
    } else {
        int32_t x;
        int_text(ui.inst + 1, t);
        x = cv_text(10, 7, &FONT_B, t, C_GRAY);
        cv_text(x + 6, 7, &FONT_B, INST_NAME[ui.inst], C_WHITE);
        cv_text(230 - text_w(&FONT_B, right), 7, &FONT_B, right, right_c);
    }
    cv_rect(0, 29, 240, 1, C_LINE);
    cv_blit(0, 0);
}

/* the instruments' lights, grouped as the black keys are (3 + 2 + 3 + 2 + 1), over the white keys' positions */
static int32_t node_x(uint32_t i)
{
    static const uint8_t AFTER[NINST] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};   /* the white key each follows */
    return 15 * (int32_t)AFTER[i] + 22;
}

static void draw_home(void)
{
    char t[24];
    uint32_t i, band;
    const int32_t top = 30, h = 84, cy = 84;   /* two bands of 84 rows: rows 30 .. 198 */
    for (band = 0; band < 2u; band++) {
        cv_begin(240, (uint32_t)h, C_BLACK);
        for (i = 0; i < NINST; i++) {
            float g = ui.glow[i];
            int32_t x = node_x(i), y = cy - (int32_t)band * h;
            uint16_t c = i == ui.inst ? C_WHITE : drum_engine[i] == ENG_NONE ? C_LINE : C_GRAY;
            if (g > 0.02f) {
                uint16_t hc = KNOB_RGB[i % 4u];
                ring(x, y, 8 + (int32_t)((1.0f - g) * 34.0f), scale_rgb(hc, g));
                ring(x, y, 7 + (int32_t)((1.0f - g) * 20.0f), scale_rgb(hc, g * 0.6f));
                disc(x, y, 4 + (int32_t)(g * 5.0f), scale_rgb(C_WHITE, 0.4f + 0.6f * g));
            } else {
                disc(x, y, 4, c);
            }
            if (i == ui.inst)
                ring(x, y, 9, C_DIM);
        }
        cv_blit(0, (uint32_t)(top + (int32_t)band * h));
    }
    /* the foot: what the knobs and keys do here */
    cv_begin(240, 42, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    cv_text(10, 8, &FONT_XS, ui.arp ? "ARP: KEYS PLAY" : "BLACK KEYS: INSTRUMENTS", C_GRAY);
    if (ui.arp) {
        t[0] = 0;
        text_cat(t, INST_NAME[ui.inst]);
        cv_text(10 + text_w(&FONT_XS, "ARP: KEYS PLAY "), 8, &FONT_XS, t, C_WHITE);
    }
    cv_text(10, 24, &FONT_XS, "SEL / ENV / FX: SOUND", C_DIM);
    int_text((int32_t)plat_cpu_pct(), t);
    text_cat(t, "% CPU");
    cv_text(230 - text_w(&FONT_XS, t), 24, &FONT_XS, t, C_DIM);
    cv_blit(0, 198);
}

/* MEMBRANE's shape below the knobs: the body's level (white) and its pitch (the page's colour) over the decay */
static void draw_curves(uint32_t inst, int32_t y0, int32_t h)
{
    float dec = membrane_decay_s(inst), span = dec * 1.2f, pt = membrane_ptime_s(inst);
    float k = drum_model(inst) == MODEL_808 ? 1.3f : 1.0f + 2.0f * (float)drum_param[inst][P_CURVE] / 127.0f;
    float pa = (float)drum_param[inst][P_PAMT] / 127.0f;
    int32_t x, pax = 0, pay = 0, ppx = 0, ppy = 0;
    cv_rect(8, y0 + h, 224, 1, C_LINE);
    for (x = 0; x <= 224; x += 2) {
        float t = span * (float)x / 224.0f, xr = t / dec;
        float a = xr > 1.6f ? 0.0f : fm_expf(-6.9f * fm_powf(xr, k));
        float p = pa * fm_expf(-t / pt);
        int32_t ay = y0 + h - (int32_t)(a * (float)(h - 2)), py = y0 + h - (int32_t)(p * (float)(h - 2));
        if (x) {
            cv_line(ppx, ppy, x + 8, py, KNOB_RGB[1]);
            cv_line(pax, pay, x + 8, ay, C_WHITE);
        }
        pax = x + 8;
        pay = ay;
        ppx = x + 8;
        ppy = py;
    }
    cv_text(8, y0 - 14, &FONT_XS, "LEVEL", C_WHITE);
    cv_text(60, y0 - 14, &FONT_XS, "PITCH", KNOB_RGB[1]);
}

static void draw_page(void)
{
    char t[24];
    uint32_t k, inst = ui.inst;
    cv_begin(240, 144, C_BLACK);
    for (k = 0; k < 4u; k++) {         /* four cards: the name in the knob's colour, the value, a bar */
        uint32_t p = ui.page * 4u + k, v = drum_param[inst][p];
        int32_t x = 4 + (int32_t)k * 59, w = 55;
        cv_text(x + 2, 6, &FONT_XS, param_name(inst, p), KNOB_RGB[k]);
        param_value(inst, p, t);
        cv_text(x + 2, 24, &FONT_B, t, C_WHITE);
        cv_rect(x + 2, 46, w - 4, 3, C_LINE);
        cv_rect(x + 2, 46, (int32_t)((uint32_t)(w - 4) * v / 127u), 3, KNOB_RGB[k]);
    }
    if (drum_engine[inst] == ENG_MEMBRANE)
        draw_curves(inst, 82, 58);
    else
        cv_text(70, 90, &FONT_B, "COMING SOON", C_DIM);
    cv_blit(0, 34);
    cv_begin(240, 62, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    cv_text(10, 8, &FONT_XS, "K1-K4: EDIT   BLACK KEYS: PLAY", C_DIM);
    cv_text(10, 24, &FONT_XS, ui.arp ? "ARP ON: OCT- / OCT+ SHIFT" : "ARP: PLAY IT ON ALL KEYS", C_DIM);
    cv_blit(0, 178);
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    uint32_t now = plat_ms(), i;
    static uint32_t shown_screen = 0xFFu, msg_was;
    int anim = 0;
    input();
    for (i = 0; i < NINST; i++) {      /* the hits since the last frame light their instrument */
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
    if (ui.screen != shown_screen) {
        shown_screen = ui.screen;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        ui.redraw = 1;
    }
    if (ui.screen == SCR_HOME) {
        if (ui.redraw)
            header(ui.arp ? "ARP" : "HOME", ui.arp ? KNOB_RGB[2] : C_GRAY);
        if (ui.redraw || (anim && now - ui.anim_at >= 33u)) {   /* the lights at 30 frames a second */
            ui.anim_at = now;
            draw_home();
            for (i = 0; i < NINST; i++)
                ui.glow[i] = ui.glow[i] < 0.02f ? 0.0f : ui.glow[i] * 0.86f;
        }
    } else if (ui.redraw || ui.redraw_page) {
        if (ui.redraw)
            header(PAGE_NAME[ui.page], KNOB_RGB[ui.page]);
        draw_page();
    }
    ui.redraw = ui.redraw_page = 0;
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "inst"))
        *got = ui.inst;
    else if (!strcmp(what, "screen"))
        *got = ui.screen;
    else if (!strcmp(what, "page"))
        *got = ui.page;
    else if (!strcmp(what, "arp"))
        *got = ui.arp;
    else if (!strcmp(what, "octave"))
        *got = ui.octave;
    else if (!strncmp(what, "param", 5))        /* paramN: the chosen instrument's parameter N */
        *got = drum_param[ui.inst][atoi(what + 5) % NPARAM];
    else if (!strncmp(what, "hits", 4))         /* hitsN: instrument N's hits */
        *got = (int)drum_hits[atoi(what + 4) % NINST];
    else
        return 0;
    return 1;
}
#endif
