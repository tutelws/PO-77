/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* OP-69's screens (docs/design/block-4-ui-screens.md): HOME, the pages of the knobs, STEP EDIT, the SEQ grid.
 * Included by ui.c. */

static const char *const PAGE_NAME[NPAGE + 1] = {"ENGINE", "ENV", "FX", "STEP EDIT"};
static const char *const INST_SHORT[NINST] = {"KCK", "808", "TOM", "CLP", "SNR", "CH", "OH", "CYM", "LOF", "RSR",
                                              "BAS"};
/* each group of black keys its colour */
static const uint16_t GROUP_RGB[NINST] = {RGB(255, 96, 32), RGB(255, 96, 32), RGB(255, 96, 32),
                                          RGB(255, 186, 0), RGB(255, 186, 0),
                                          RGB(64, 150, 255), RGB(64, 150, 255), RGB(64, 150, 255),
                                          RGB(40, 215, 120), RGB(40, 215, 120), RGB(255, 84, 120)};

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

static const char *param_name(uint32_t inst, uint32_t p, int model)
{
    static const char *const N[NPARAM] = {"TUNE", "CLICK", "BODY", "MODEL", "DECAY", "PITCH", "P.TIME", "CURVE",
                                          "FILTER", "RESO", "DRIVE", "VEL"};
    if (drum_engine[inst] == ENG_MEMBRANE) {
        if (p == P_CLICK && model == MODEL_TOM)
            return "STICK";
        if (p == P_CURVE && model == MODEL_808)
            return "GLIDE";
    }
    return N[p];
}

static void param_value(uint32_t inst, uint32_t p, uint32_t v, int model, char *b)
{
    static const char *const MODEL[3] = {"KICK", "TOM", "808"};
    b[0] = 0;
    if (drum_engine[inst] != ENG_MEMBRANE) {
        int_text((int32_t)v, b);
        return;
    }
    switch (p) {
    case P_TUNE:
        if (model == MODEL_808) {
            note_name(12 + (int32_t)((v * 24u + 63u) / 127u), b);
        } else {
            hz_text(m_freq(model, v), b);
            text_cat(b, "HZ");
        }
        break;
    case P_MODEL: text_cat(b, MODEL[model_of(v)]); break;
    case P_DECAY: time_text(m_decay(model, v), b); break;
    case P_PTIME: time_text(m_ptime(v), b); break;
    case P_CURVE:
        if (model == MODEL_808)
            time_text(m_glide(v), b);
        else
            pct_text(v, b);
        break;
    case P_FILTER: {
        float f = filt_hz(v);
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
        x = cv_text(x + 6, 7, &FONT_B, INST_NAME[ui.inst], (song.mute >> ui.inst & 1u) ? C_DIM : C_WHITE);
        if (song.mute >> ui.inst & 1u)
            cv_text(x + 6, 10, &FONT_XS, "MUTED", KNOB_RGB[3]);
        cv_text(230 - text_w(&FONT_B, right), 7, &FONT_B, right, right_c);
    }
    cv_rect(0, 29, 240, 1, C_LINE);
    cv_blit(0, 0);
}

/* the play line: the pattern and the chain, the tempo, REC */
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
    int_text(song.bpm, t);
    text_cat(t, " BPM");
    x = cv_text(x + 14, 3, &FONT_XS, t, C_GRAY);
    if (song.swing != 50u) {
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

/* sixteen dots: the chosen instrument's steps, the playing one, the one being edited */
static void step_dots(int32_t y)
{
    const pattern_t *p = shown();
    uint32_t s;
    cv_begin(240, 14, C_BLACK);
    for (s = 0; s < NSTEP; s++) {
        int32_t x = 12 + (int32_t)s * 14 + (int32_t)(s / 4u) * 2;
        uint32_t f = p->n[s][ui.inst].flags;
        uint16_t c = (f & N_ON) ? ((f & N_MUTE) ? C_DIM : GROUP_RGB[ui.inst]) : C_LINE;
        cv_rect(x, 4, 10, 6, c);
        if (play.playing && s == play.step)
            cv_rect(x, 11, 10, 2, C_WHITE);
        if ((int)s == ui.sel_step)
            frame(x - 2, 2, 14, 10, C_WHITE);
    }
    cv_blit(0, (uint32_t)y);
}

/* -------------------------------------------------------------- HOME --- */
static int32_t node_x(uint32_t i)
{
    static const uint8_t AFTER[NINST] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};
    return 15 * (int32_t)AFTER[i] + 22;
}

static void draw_home(void)
{
    uint32_t i, band;
    const int32_t top = 50, h = 70, cy = 70;   /* rows 50 .. 190 in two bands */
    for (band = 0; band < 2u; band++) {
        cv_begin(240, (uint32_t)h, C_BLACK);
        for (i = 0; i < NINST; i++) {
            float g = ui.glow[i];
            int32_t x = node_x(i), y = cy - (int32_t)band * h;
            uint16_t c = (song.mute >> i & 1u) ? C_LINE : i == ui.inst ? C_WHITE : drum_engine[i] == ENG_NONE ? C_LINE
                                                                                                             : C_GRAY;
            if (g > 0.02f) {
                uint16_t hc = GROUP_RGB[i];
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
}

static void home_foot(void)
{
    char t[24];
    cv_begin(240, 34, C_BLACK);
    cv_text(10, 2, &FONT_XS, ui.arp ? "ARP: KEYS PLAY THE INSTRUMENT" :
                             ui.rec ? "WHITE KEYS: STEPS   BLACK: LIVE" : "BLACK KEYS: INSTRUMENTS", C_GRAY);
    cv_text(10, 18, &FONT_XS, "SEL / ENV / FX: SOUND", C_DIM);
    int_text((int32_t)plat_cpu_pct(), t);
    text_cat(t, "% CPU");
    cv_text(230 - text_w(&FONT_XS, t), 18, &FONT_XS, t, C_DIM);
    cv_blit(0, 206);
}

/* -------------------------------------------------------------- pages --- */
static void draw_curves(uint32_t inst, int32_t y0, int32_t h)
{
    int model = model_of((uint32_t)param_now(inst, P_MODEL));
    float dec = m_decay(model, (uint32_t)param_now(inst, P_DECAY)), span = dec * 1.2f;
    float pt = m_ptime((uint32_t)param_now(inst, P_PTIME));
    float k = model == MODEL_808 ? 1.3f : 1.0f + 2.0f * (float)param_now(inst, P_CURVE) / 127.0f;
    float pa = (float)param_now(inst, P_PAMT) / 127.0f;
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
        pax = ppx = x + 8;
        pay = ay;
        ppy = py;
    }
    cv_text(8, y0 - 14, &FONT_XS, "LEVEL", C_WHITE);
    cv_text(60, y0 - 14, &FONT_XS, "PITCH", KNOB_RGB[1]);
}

static void card(int32_t k, const char *name, const char *value, uint32_t bar, int locked)
{
    int32_t x = 4 + k * 59, w = 55;
    cv_text(x + 2, 6, &FONT_XS, name, KNOB_RGB[k]);
    cv_text(x + 2, 24, &FONT_B, value, locked ? KNOB_RGB[k] : C_WHITE);
    cv_rect(x + 2, 46, w - 4, 3, C_LINE);
    cv_rect(x + 2, 46, (int32_t)((uint32_t)(w - 4) * bar / 127u), 3, KNOB_RGB[k]);
    if (locked)
        cv_rect(x + 2, 51, 6, 2, KNOB_RGB[k]);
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
            bar = n->vel ? n->vel : drum_param[lead][P_VEL];
        }
        card(k, N[k], t, bar, 0);
    }
}

static void draw_page(void)
{
    char t[24];
    uint32_t k, inst = lead_inst();
    int locks = ui.seq_mode && ui.sel_step >= 0;
    int model = model_of((uint32_t)param_now(inst, P_MODEL));
    cv_begin(240, 144, C_BLACK);
    if (ui.page == PG_STEP) {
        draw_step_edit();
    } else {
        for (k = 0; k < 4u; k++) {
            uint32_t p = ui.page * 4u + k, v = (uint32_t)param_now(inst, p);
            param_value(inst, p, v, model, t);
            card((int32_t)k, param_name(inst, p, model), t, v,
                 locks && seq_lock_get(shown(), (uint32_t)ui.sel_step, inst, p) >= 0);
        }
    }
    if (ui.page != PG_STEP && drum_engine[inst] == ENG_MEMBRANE)
        draw_curves(inst, 82, 58);
    else if (drum_engine[inst] == ENG_NONE)
        cv_text(70, 90, &FONT_B, "COMING SOON", C_DIM);
    cv_blit(0, 34);
    cv_begin(240, 28, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    if (locks) {
        uint32_t i, n = 0;
        t[0] = 0;
        for (i = 0; i < NINST; i++)
            n += ui.sel_mask >> i & 1u;
        text_cat(t, n > 1u ? "LOCKS ON THE SELECTED" : "LOCK ON THIS STEP");
        cv_text(10, 8, &FONT_XS, t, KNOB_RGB[2]);
    } else {
        cv_text(10, 8, &FONT_XS, "K1-K4: EDIT   BLACK KEYS: PLAY", C_DIM);
    }
    cv_blit(0, 178);
}

/* -------------------------------------------------------------- SEQ --- */
static void draw_seq(void)
{
    const pattern_t *p = shown();
    uint32_t band, i, s;
    const int32_t x0 = 30, cw = 13, rh = 13;
    for (band = 0; band < 2u; band++) {     /* 11 rows, two bands */
        uint32_t r0 = band ? 6u : 0u, r1 = band ? NINST : 6u;
        cv_begin(240, (uint32_t)((r1 - r0) * (uint32_t)rh), C_BLACK);
        for (i = r0; i < r1; i++) {
            int32_t y = (int32_t)(i - r0) * rh;
            uint16_t lc = i == ui.inst ? C_WHITE : (song.mute >> i & 1u) ? C_LINE : C_GRAY;
            cv_text(4, y, &FONT_T, INST_SHORT[i], lc);
            for (s = 0; s < NSTEP; s++) {
                int32_t x = x0 + (int32_t)s * cw;
                uint32_t f = p->n[s][i].flags;
                uint16_t c = (f & N_ON) ? ((f & N_MUTE) ? C_DIM : GROUP_RGB[i]) : (s % 4u ? C_BLACK : C_LINE);
                if (f & N_ON)
                    cv_rect(x + 1, y + 2, cw - 3, rh - 4, c);
                else
                    cv_rect(x + 5, y + 5, 2, 2, c == C_BLACK ? C_LINE : C_GRAY);
                if ((f & N_ON) && p->n[s][i].roll > 1u)
                    cv_rect(x + 1, y + rh - 3, cw - 3, 1, C_WHITE);
                if ((int)s == ui.sel_step && (ui.sel_mask >> i & 1u))
                    frame(x, y + 1, cw - 1, rh - 2, C_WHITE);
            }
            if (play.playing)
                cv_rect(x0 + (int32_t)play.step * cw, (int32_t)(i - r0) * rh, cw - 1, 1, C_WHITE);
        }
        cv_blit(0, (uint32_t)(52 + (int32_t)r0 * rh));
    }
    cv_begin(240, 30, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    cv_text(10, 4, &FONT_XS, ui.sel_step < 0 ? "WHITE: CHOOSE A STEP" : "BLACK: SELECT   EDIT: STEP EDIT", C_DIM);
    cv_text(10, 16, &FONT_XS, "TAP TWICE: MUTE   +OCT-: CLEAR", C_DIM);
    cv_blit(0, 198);
}

/* ------------------------------------------------------------ the frame --- */
void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    static uint32_t shown_screen = 0xFFu, msg_was, last_step = 0xFFu, last_pat = 0xFFu, last_play;
    uint32_t now = plat_ms(), i, ps;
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
    if (ui.screen != shown_screen) {
        shown_screen = ui.screen;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        ui.redraw = 1;
    }
    ps = play.step;
    moved = ps != last_step || play.pat != last_pat || play.playing != last_play;
    last_step = ps;
    last_pat = play.pat;
    last_play = play.playing;
    if (ui.screen == SCR_HOME) {
        if (ui.redraw)
            header(ui.arp ? "ARP" : "HOME", ui.arp ? KNOB_RGB[2] : C_GRAY);
        if (ui.redraw || moved)
            status_line(30);
        if (ui.redraw || (anim && now - ui.anim_at >= 33u)) {   /* the lights at 30 frames a second */
            ui.anim_at = now;
            draw_home();
            for (i = 0; i < NINST; i++)
                ui.glow[i] = ui.glow[i] < 0.02f ? 0.0f : ui.glow[i] * 0.86f;
        }
        if (ui.redraw || ui.redraw_page || moved)
            step_dots(190);
        if (ui.redraw)
            home_foot();
    } else if (ui.screen == SCR_SEQ) {
        if (ui.redraw)
            header("SEQ", KNOB_RGB[0]);
        if (ui.redraw || moved)
            status_line(30);
        if (ui.redraw || ui.redraw_page || moved)
            draw_seq();
    } else if (ui.redraw || ui.redraw_page) {
        if (ui.redraw) {
            char t[24];
            if (ui.seq_mode && ui.sel_step >= 0) {
                char n[4];
                t[0] = 0;
                text_cat(t, ui.page == PG_STEP ? "STEP EDIT " : "STEP ");
                int_text(ui.sel_step + 1, n);
                text_cat(t, n);
            } else {
                t[0] = 0;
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
    ui.redraw = ui.redraw_page = 0;
}
