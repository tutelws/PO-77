/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* LAMPLIGHT: a dark room where the light is the instrument. Warm light on
 * near black, scan lines, lamps for dots. HOME: the kick lights the room, the toms are lamps, the hats a failing
 * tube, the cymbals settling dust, the clap and the snare a switch, the riser a light coming closer, the bass the
 * floor; stopped, the room sleeps and sometimes says something. The engines: the same room's things, one each. */

#define LL_WARM RGB(255, 200, 130)
#define LL_TUBE RGB(200, 230, 255)

static void ll_scan(int32_t y0, int32_t y1, float k)   /* the scan lines */
{
    int32_t y;
    for (y = y0 - y0 % 3; y < y1; y += 3)
        cv_rect(0, y, 240, 1, scale_rgb(RGB(40, 38, 36), k));
}

static void ll_home(const look_t *l, uint32_t now)
{
    static const char *const SAY[6] = {"ARE YOU STILL THERE", "THE ROOM IS LISTENING", "NOTHING IS PLAYING. YET.",
                                       "IT HUMS WHEN YOU LEAVE", "KEEP THE LIGHTS ON", "WHO TURNED IT DOWN"};
    uint32_t i, seed = now / 70u, t = now % 100000u;
    float room = ui.glow[I_KICK] * 0.8f + ui.glow[I_808] * 0.4f, sw = fm_maxf(ui.glow[I_CLAP], ui.glow[I_SNARE]);
    int idle = !play.playing;
    for (i = 0; i < NINST; i++)
        idle &= ui.glow[i] < 0.02f;
    (void)l;
    cv_rect(0, 50, 240, 140, scale_rgb(RGB(70, 90, 120), room));   /* the room, lit by the kick */
    ll_scan(50, 190, idle ? 0.35f : 0.7f);
    home_chrome();
    if (sw > 0.05f) {                  /* a switch: the frame of the room flashes */
        uint16_t c = scale_rgb(RGB(255, 245, 230), sw);
        cv_rect(0, 50, 240, 3, c);
        cv_rect(0, 187, 240, 3, c);
        cv_rect(0, 50, 3, 140, c);
        cv_rect(237, 50, 3, 140, c);
    }
    for (i = 0; i < 3u; i++) {         /* the toms (and the kick and 808): three lamps hanging in the dark */
        float g = i == 2u ? ui.glow[I_TOM] : i == 0u ? ui.glow[I_KICK] * 0.6f : ui.glow[I_808] * 0.6f;
        int32_t x = 60 + (int32_t)i * 60, ly = 76 + (int32_t)(3.0f * g * fm_sinf((float)t * 0.01f + (float)i));
        cv_line(x, 50, x, ly - 6, C_LINE);
        disc(x, ly, 5 + (int32_t)(3.0f * g), scale_rgb(LL_WARM, 0.15f + 0.85f * g));
        if (g > 0.05f) {               /* (0.42.7: the light thrown down from it, a cone, and its glow) */
            int32_t k2;
            ring(x, ly, 8 + (int32_t)(g * 14.0f), scale_rgb(RGB(255, 180, 90), g * 0.7f));
            ring(x, ly, 14 + (int32_t)(g * 22.0f), scale_rgb(RGB(255, 180, 90), g * 0.35f));
            for (k2 = -2; k2 <= 2; k2++)
                cv_line(x, ly + 6, x + k2 * (10 + (int32_t)(g * 14.0f)), 186, scale_rgb(LL_WARM, g * 0.25f));
        }
    }
    {                                  /* the hats: a tube that flickers */
        float g = fm_maxf(ui.glow[I_CH], ui.glow[I_OH]);
        uint32_t flick = (seed * 2654435761u) >> 30;
        cv_rect(70, 58, 100, 3, scale_rgb(LL_TUBE, (g > 0.05f && flick) ? g : 0.06f));
        if (g > 0.05f && flick)        /* (its light on the wall under it) */
            cv_rect(60, 62, 120, 10, scale_rgb(LL_TUBE, g * 0.12f));
    }
    {                                  /* the cymbals and the lo-fi one: dust settling, or breaking into pixels */
        float g = fm_maxf(ui.glow[I_CYM], ui.glow[I_TRASH]);
        uint32_t n = (uint32_t)(g * 40.0f), r = 0x9E3779B9u;
        for (i = 0; i < n; i++) {
            int32_t x, py;
            r = r * 1664525u + 1013904223u;
            x = (int32_t)(r >> 24) % 240;
            py = 50 + (int32_t)((r >> 16 & 0xFFu) * 140u / 255u) + (int32_t)((1.0f - g) * 30.0f);
            if (ui.glow[I_TRASH] > ui.glow[I_CYM])
                cv_rect(x / 6 * 6, py / 6 * 6, 5, 5, scale_rgb(RGB(140, 200, 190), g));
            else
                cv_pset(x, py, scale_rgb(RGB(255, 245, 230), g));
        }
    }
    {                                  /* the riser: a light coming out of the depth */
        float g = ui.glow[I_RISER];
        if (g > 0.02f) {
            int32_t r = 2 + (int32_t)((1.0f - g) * 36.0f);
            disc(120, 120, r, scale_rgb(RGB(255, 120, 150), g * 0.7f));
            ring(120, 120, r + 6, scale_rgb(RGB(255, 120, 150), g * 0.35f));
        }
    }
    {                                  /* the bass: the floor moves */
        float g = ui.glow[I_BASS];
        int32_t x, py = 0;
        for (x = 0; x < 240; x += 4) {
            int32_t fy = 164 + (int32_t)(g * 12.0f * fm_sinf((float)x * 0.06f + (float)t * 0.01f));
            if (x)
                cv_line(x - 4, py, x, fy, scale_rgb(RGB(170, 150, 220), 0.2f + 0.8f * g));
            py = fy;
        }
    }
    if (idle && ((now / 9000u) & 1u)) {   /* the room, asleep, says something */
        const char *s = SAY[(now / 18000u) % 6u];
        cv_text(120 - text_w(&FONT_T, s) / 2, 160, &FONT_T, s, C_DIM);
    }
}

/* the room's pieces: warm, a glow under the header, the steps as small lamps */
static void ll_header(const char *right, uint16_t rc)
{
    def_header(right, rc);
    cv_begin(240, 2, C_BG);
    cv_rect(0, 0, 240, 1, scale_rgb(LL_WARM, 0.35f));
    cv_rect(60, 1, 120, 1, scale_rgb(LL_WARM, 0.12f));
    cv_blit(0, 29);
}

static void ll_fxbar(int32_t y, int32_t h, const char *text, int first)   /* the effects: in warm light */
{
    cv_begin(240, (uint32_t)h, C_BG);
    cv_rect(0, 0, 240, h, scale_rgb(LL_WARM, 0.14f));
    cv_text(10, (h - 18) / 2, &FONT_B, text, LL_WARM);
    cv_rect(0, h - 1, 240, 1, scale_rgb(LL_WARM, first ? 0.35f : 0.6f));
    cv_blit(0, (uint32_t)y);
}

static void ll_dots(int32_t y)
{
    const pattern_t *p = shown();
    uint32_t s;
    for (s = 0; s < NSTEP; s++) {
        int32_t x = 17 + (int32_t)s * 14 + (int32_t)(s / 4u) * 2;
        uint32_t f = p->n[s][ui.inst].flags;
        int now_on = play.playing && s == play.step;
        if (f & N_ON) {
            if (now_on)
                disc(x, y + 7, 5, scale_rgb(LL_WARM, 0.3f));
            disc(x, y + 7, 3, now_on ? RGB(255, 245, 230) : GROUP_RGB[ui.inst]);
        } else {
            disc(x, y + 7, 2, now_on ? LL_WARM : C_LINE);
        }
        if ((int)s == ui.sel_step || (arp_entry() && s == ui.cur))   /* (the step chosen; ARP entry: the cursor) */
            ring(x, y + 7, 6, C_FG);
    }
}

static void ll_card(int32_t k, const char *name, const char *value, uint32_t bar, int locked)
{
    int32_t x = 4 + k * 59, w = 51, f = (int32_t)((uint32_t)w * bar / 127u);
    cv_text(x + 2, 6, &FONT_XS, name, KNOB_RGB[k]);
    card_value(x + 2, 24, 53, value, locked ? KNOB_RGB[k] : C_FG);
    cv_rect(x + 2, 47, w, 1, C_LINE);
    cv_rect(x + 2, 47, f, 1, scale_rgb(KNOB_RGB[k], 0.8f));
    disc(x + 2 + f, 47, 2, KNOB_RGB[k]);   /* a lamp at the end of the bar */
    if (locked)
        ring(x + 2 + f, 47, 4, KNOB_RGB[k]);
}

static void ll_panel(int32_t x, int32_t y, int32_t w, int32_t h, const char *label)
{
    int32_t yy;
    for (yy = y; yy < y + h; yy += 3)
        cv_rect(x, yy, w, 1, RGB(16, 15, 14));
    if (label && label[0])
        cv_text(x + 6, y + 2, &FONT_T, label, C_DIM);
}

/* ALGO as switches on a wall: the three algorithms' names, the chosen one warm with a glow under it; the modes
 * three small bulbs, the chosen lit (and its name), the others cold */
static void ll_algo(int32_t x, int32_t y, int32_t w, int32_t h, const char *const *algos, uint32_t a,
                    const char *const *modes, uint32_t m)
{
    int32_t k, tx = x + w - 6, sx[3], by = y + h - 13;
    for (k = 2; k >= 0; k--) {
        tx -= text_w(&FONT_T, algos[k]);
        sx[k] = tx;
        tx -= 10;
    }
    for (k = 0; k < 3; k++) {
        int on = (uint32_t)k == a;
        int32_t tw = text_w(&FONT_T, algos[k]);
        if (on)
            cv_rect(sx[k] - 2, y + 13, tw + 4, 1, scale_rgb(LL_WARM, 0.6f));
        cv_text(sx[k], y + 2, &FONT_T, algos[k], on ? LL_WARM : C_DIM);
    }
    for (k = 0; k < 3; k++) {
        int32_t cx = x + 11 + k * 11;
        if ((uint32_t)k == m) {
            disc(cx, by + 6, 4, scale_rgb(LL_WARM, 0.3f));
            disc(cx, by + 6, 2, RGB(255, 245, 230));
        } else {
            disc(cx, by + 6, 2, C_LINE);
        }
    }
    cv_text(x + 44, by, &FONT_T, modes[m], LL_WARM);
}

static void ll_meter(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t v, uint16_t c, int sel, int lit)
{
    int32_t f = (int32_t)(v * (uint32_t)h / 127u);
    cv_rect(x + w / 2, y, 1, h, sel ? C_DIM : C_LINE);           /* a cord, the lamp at its level */
    cv_rect(x + w / 2 - 1, y + h - f, 3, f, scale_rgb(c, 0.5f));
    disc(x + w / 2, y + h - f, lit ? 5 : 3, lit ? RGB(255, 245, 230) : c);
}

/* ------------------------------------------------------- the engines as the room's things --- */
static void ll_engine(const anim_t *a)
{
    int32_t cx = a->x + a->w / 2, cy = a->y + a->h / 2 + 4, k;
    float e = a->v * env_of(a->t, decay_s(a->pv, a->eng)), ph = (float)(a->now % 100000u) * 0.001f;
    uint16_t gc = GROUP_RGB[a->inst];
    switch (a->eng) {
    case ENG_MEMBRANE: {                /* a lamp on its cord, swinging from the hit; its light on the floor */
        float sw = e * 0.6f * fm_sinf(a->t * 9.0f);
        int32_t lx = cx + (int32_t)(50.0f * sw), ly = a->y + 30;
        cv_line(cx, a->y + 2, lx, ly - 5, C_DIM);
        disc(lx, ly, 6, scale_rgb(LL_WARM, 0.2f + 0.8f * e));
        if (e > 0.05f)
            ring(lx, ly, 9 + (int32_t)(14.0f * e), scale_rgb(LL_WARM, e * 0.5f));
        ellipse(lx, a->y + a->h - 8, 20 + (int32_t)(40.0f * e), 4, scale_rgb(LL_WARM, 0.1f + 0.5f * e));
        break;
    }
    case ENG_CLAP: {                    /* the switches by the door: slits of light, flashing in turn */
        int32_t n = 2 + a->pv[1] * 6 / 127, gap = 6 + a->pv[2] / 8;
        for (k = 0; k < n; k++) {
            float dt = a->t * 1000.0f - (float)(k * gap), lit = dt < 0.0f ? 0.0f : fm_expf(-dt / 60.0f) * a->v;
            int32_t x = cx - n * 9 + k * 18;
            cv_rect(x, a->y + 14, 8, a->h - 24, scale_rgb(RGB(255, 245, 230), 0.05f + 0.95f * lit));
            frame(x - 2, a->y + 12, 12, a->h - 20, C_LINE);
        }
        break;
    }
    case ENG_SNARE: {                   /* a tube that catches, the dust it lights */
        uint32_t seed = (a->now / 50u) * 2246822519u;
        float n = a->v * env_of(a->t, 0.05f + (float)a->pv[5] * 0.004f);
        int on = (rnd_next(&seed) & 3u) != 0u;
        cv_rect(cx - 70, a->y + 16, 140, 3, scale_rgb(LL_TUBE, on ? 0.08f + 0.92f * e : 0.06f));
        seed = 5u;
        for (k = 0; k < 50; k++) {
            int32_t x = cx - 80 + (int32_t)(rnd_next(&seed) % 160u), y = a->y + 22 + (int32_t)(rnd_next(&seed) % (uint32_t)(a->h - 26));
            y += (int32_t)(a->t * 12.0f);
            if ((float)(rnd_next(&seed) % 100u) < n * 100.0f)
                cv_pset(x, y, scale_rgb(LL_TUBE, n));
        }
        break;
    }
    case ENG_METAL: {                   /* a chandelier: six small bulbs, shimmering as it turns */
        for (k = 0; k < 6; k++) {
            float an = (float)k * 1.0472f + ph * (0.3f + (float)a->pv[1] * 0.01f);
            int32_t x = cx + (int32_t)(44.0f * fm_cosf(an)), y = cy - 6 + (int32_t)(12.0f * fm_sinf(an));
            float s = e * (0.6f + 0.4f * fm_sinf(ph * 23.0f + (float)k * 2.1f));
            cv_line(cx, a->y + 4, x, y, C_LINE);
            disc(x, y, 2 + (int32_t)(2.0f * s), scale_rgb(LL_TUBE, 0.12f + 0.88f * s));
        }
        break;
    }
    case ENG_TRASH: {                   /* an old set in the corner: its snow in blocks, held by the stutter */
        int32_t g = 3 + (127 - a->pv[1]) / 20, x, y;
        uint32_t seed = (a->now / (40u + a->pv[6])) * 2654435761u;
        frame(cx - 60, a->y + 6, 120, a->h - 12, C_DIM);
        for (y = a->y + 8; y < a->y + a->h - 8; y += g)
            for (x = cx - 58; x < cx + 58; x += g)
                if ((rnd_next(&seed) % 100u) < (uint32_t)(10.0f + 70.0f * e))
                    cv_rect(x, y, g - 1, g - 1, scale_rgb(RGB(140, 200, 190), 0.15f + 0.85f * e *
                                                  (float)(rnd_next(&seed) % 100u) * 0.01f));
        break;
    }
    case ENG_RISER: {                   /* a light coming closer out of the dark: bigger, brighter, its beams */
        float len = 0.2f + (float)a->pv[4] * 0.03f, p = fm_clampf(a->t / len, 0.0f, 1.0f);
        float g = a->t < len + 0.3f ? p : fm_maxf(0.0f, 1.0f - (a->t - len) * 2.0f);
        disc(cx, cy, 2 + (int32_t)(26.0f * g), scale_rgb(RGB(255, 120, 150), 0.1f + 0.6f * g));
        for (k = 0; k < 8; k++) {
            float an = (float)k * 0.7854f;
            cv_line(cx, cy, cx + (int32_t)((30.0f + 60.0f * g) * fm_cosf(an)), cy + (int32_t)((14.0f + 26.0f * g) * fm_sinf(an)),
                    scale_rgb(RGB(255, 120, 150), 0.15f * g));
        }
        break;
    }
    default: {                          /* BASS: its wave, warm, and a glow under it as it sounds */
        int32_t x;
        for (x = a->x + 30; x < a->x + a->w - 30; x += 6)
            cv_rect(x, a->y + 54, 3, 1, scale_rgb(LL_WARM, 0.1f + 0.4f * e));
        bass_scope(a->x + 30, a->y + 10, a->w - 60, 40, a->pv, scale_rgb(gc, 0.35f + 0.65f * e), C_LINE,
                   a->now, 1);
    }
    }
}

static const theme_t THEME_LAMPLIGHT = {
    .id = TH_LAMPLIGHT,
    .name = "LAMPLIGHT",
    .bg = RGB(6, 6, 8), .fg = RGB(236, 226, 208), .line = RGB(34, 32, 30), .dim = RGB(84, 78, 70),
    .gray = RGB(164, 154, 140), .hi = RGB(255, 210, 140), .hit = RGB(255, 236, 190), .rec = RGB(255, 90, 70),
    .knob = {RGB(255, 180, 90), RGB(140, 205, 190), RGB(235, 150, 110), RGB(190, 170, 235)},
    .group = {RGB(255, 190, 120), RGB(255, 190, 120), RGB(255, 190, 120), RGB(235, 140, 110), RGB(235, 140, 110),
              RGB(200, 230, 255), RGB(200, 230, 255), RGB(200, 230, 255), RGB(140, 205, 190), RGB(255, 120, 150),
              RGB(170, 150, 220)},
    .header = ll_header,
    .fxbar = ll_fxbar,
    .dots = ll_dots,
    .card = ll_card,
    .panel = ll_panel,
    .meter = ll_meter,
    .home = ll_home,
    .engine = ll_engine,
    .algo = ll_algo,
    .home_ms = 70, .idle_ms = 500,
    .fade = 0.75f,
};
