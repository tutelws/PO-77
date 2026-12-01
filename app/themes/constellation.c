/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* CONSTELLATION: the plain look, black and the instruments' colours; HOME a sky where the instruments are stars in
 * their groups, joined as constellations, rings at their hits; the engines as small sky maps. */

static int32_t cn_node_x(uint32_t i)
{
    static const uint8_t AFTER[NINST] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};
    return 15 * (int32_t)AFTER[i] + 22;
}

static int32_t cn_node_y(uint32_t i)    /* the groups as figures: up and down a little */
{
    static const int8_t DY[NINST] = {6, -10, 10, -6, 8, -12, 2, 12, -4, 8, 0};
    return 118 + DY[i];
}

static void cn_sky(uint32_t now, float bright)   /* the background: stars that twinkle slowly */
{
    uint32_t seed = 0x51u, k;
    for (k = 0; k < 46u; k++) {
        int32_t x = (int32_t)(rnd_next(&seed) % 240u), y = 52 + (int32_t)(rnd_next(&seed) % 134u);
        uint32_t ph = rnd_next(&seed);
        float tw = 0.35f + 0.3f * fm_sinf((float)((now + ph) % 60000u) * 0.0021f);
        cv_pset(x, y, scale_rgb(C_GRAY, tw * bright));
    }
}

static void cn_star(const look_t *l, int32_t x, int32_t y, int32_t r, uint16_t c)
{
    if (l->pix)
        cv_rect(x - r, y - r, 2 * r, 2 * r, c);
    else if (l->outline)
        ring(x, y, r, c);
    else {
        disc(x, y, r, c);
        cv_rect(x - r - 3, y, 2 * r + 7, 1, scale_rgb(c, 0.5f));   /* the glint */
        cv_rect(x, y - r - 3, 1, 2 * r + 7, scale_rgb(c, 0.5f));
    }
}

/* the stage (0.42.7): every instrument a figure in the sky as it plays, as CYBER's stage is in its look. The kick a
 * star bursting in rings, the 808 a slow halo, the toms falling stars, the clap glints in a row, the snare a scatter
 * of streaks, the hats stars riding the kick's ring, the cymbal a comet, LO-FI stars breaking into squares, the
 * riser stars climbing, the bass a wave of stars along the floor */
#define CN_CX 120
#define CN_CY 112
static void cn_stage(uint32_t now)
{
    float e, n, v, kl = loud(I_KICK, 0.16f);
    uint32_t k, seed;
    int32_t ring0 = 30;
    e = loud(I_808, 0.6f);                     /* 808: a slow halo */
    if (e > 0.03f) {
        int32_t r = (int32_t)(46.0f + 40.0f * e);
        ellipse(CN_CX, CN_CY, r * 3 / 2, r * 2 / 3, mix_rgb(GROUP_RGB[I_808], C_BG, 0.2f + 0.6f * e));
    }
    {                                          /* KICK: a star bursting in rings */
        float t = since_s(I_KICK), kv = ui.hit_v[I_KICK];
        for (k = 0; k < 3u; k++) {
            float rr = (t - 0.05f * (float)k) * 200.0f * (0.6f + 0.5f * kv);
            if (rr > 2.0f && rr < 150.0f) {
                ellipse(CN_CX, CN_CY, (int32_t)rr, (int32_t)(rr * 0.55f),
                        mix_rgb(GROUP_RGB[I_KICK], C_BG, fm_maxf(0.1f, 1.0f - rr / 150.0f)));
                if (k == 0u)
                    ring0 = (int32_t)rr;
            }
        }
        if (kl > 0.05f) {
            int32_t g = 2 + (int32_t)(10.0f * kl);
            disc(CN_CX, CN_CY, 1 + (int32_t)(3.0f * kl), mix_rgb(C_FG, C_BG, 0.4f + 0.6f * kl));
            cv_rect(CN_CX - g, CN_CY, 2 * g + 1, 1, mix_rgb(C_FG, C_BG, kl));
            cv_rect(CN_CX, CN_CY - g, 1, 2 * g + 1, mix_rgb(C_FG, C_BG, kl));
        }
    }
    for (k = 0; k < 2u; k++) {                 /* the hats: stars riding the kick's ring */
        float he = loud(I_CH + k, k ? 0.3f : 0.08f), rr = (float)ring0;
        uint32_t s, cnt = k ? 7u : 4u;
        if (he < 0.06f)
            continue;
        for (s = 0; s < cnt; s++) {
            float an = (float)s * 6.2831853f / (float)cnt + (float)(now % 100000u) * 0.002f * (float)(1u + k);
            int32_t x = CN_CX + (int32_t)(rr * fm_cosf(an)), y = CN_CY + (int32_t)(rr * 0.55f * fm_sinf(an));
            disc(x, y, 1 + (int32_t)(2.0f * he), mix_rgb(GROUP_RGB[I_CH + k], C_BG, 0.3f + 0.7f * he));
        }
    }
    n = since_s(I_TOM);                        /* TOM: falling stars with trails */
    v = ui.hit_v[I_TOM];
    if (n < 0.7f) {
        for (k = 0; k < 2u; k++) {
            int32_t x = 70 + (int32_t)k * 100 - (int32_t)(n * 40.0f), y = 52 + (int32_t)(n * 170.0f);
            uint16_t c = mix_rgb(GROUP_RGB[I_TOM], C_BG, v * env_of(n, 0.4f) + 0.15f);
            cv_line(x, y, x + 10, y - 26, c);
            disc(x, y, 1 + (int32_t)(2.0f * v), c);
        }
    }
    n = since_s(I_CYM);                        /* CYMBAL: a comet across */
    if (n < 1.6f) {
        float vv = ui.hit_v[I_CYM] * env_of(n, 0.8f);
        int32_t x = 10 + (int32_t)(n * 140.0f), y = 70 + (int32_t)(n * 20.0f);
        uint16_t c = mix_rgb(GROUP_RGB[I_CYM], C_BG, 0.15f + 0.85f * vv);
        cv_line(x - 46, y - 8, x, y, c);
        cv_line(x - 30, y - 2, x, y, c);
        disc(x, y, 2, mix_rgb(C_FG, C_BG, 0.2f + 0.8f * vv));
    }
    n = since_s(I_RISER);                      /* RISER: stars climbing, more as it rises */
    {
        float len = 0.2f + (float)drum_param[I_RISER][P_DECAY] * 0.03f, t = n / len;
        if (t < 1.0f) {
            seed = 0x77u;
            for (k = 0; k < (uint32_t)(10.0f + 30.0f * t); k++) {
                int32_t x = (int32_t)(rnd_next(&seed) % 240u), y0 = 176 - (int32_t)(rnd_next(&seed) % 60u);
                int32_t y = y0 - (int32_t)(120.0f * t * (0.5f + (float)(k % 5u) * 0.15f));
                if (y > 50)
                    cv_pset(x, y, mix_rgb(GROUP_RGB[I_RISER], C_BG, 0.3f + 0.7f * t));
            }
        }
    }
    e = loud(I_BASS, 0.4f);                    /* BASS: a wave of stars along the floor */
    if (e > 0.03f) {
        int32_t x, px = 0, py = 0;
        float f = (float)(now % 100000u) * 0.004f;
        for (x = 0; x <= 240; x += 12) {
            int32_t y = 168 + (int32_t)(e * 10.0f * fm_sinf((float)x * 0.05f + f));
            uint16_t c = mix_rgb(GROUP_RGB[I_BASS], C_BG, 0.2f + 0.8f * e);
            if (x)
                cv_line(px, py, x, y, mix_rgb(GROUP_RGB[I_BASS], C_BG, 0.1f + 0.4f * e));
            disc(x, y, 1, c);
            px = x;
            py = y;
        }
    }
    n = since_s(I_CLAP);                       /* CLAP: glints in a row */
    v = ui.hit_v[I_CLAP];
    if (n < 0.25f) {
        for (k = 0; k < 4u; k++) {
            float d = n - 0.025f * (float)k, g;
            int32_t x = 36 + (int32_t)k * 56, y = 70 + (int32_t)((k * 37u) % 3u) * 6, r;
            if (d < 0.0f)
                continue;
            g = v * env_of(d, 0.07f);
            r = 2 + (int32_t)(12.0f * g);
            cv_rect(x - r, y, 2 * r + 1, 1, mix_rgb(GROUP_RGB[I_CLAP], C_BG, g));
            cv_rect(x, y - r, 1, 2 * r + 1, mix_rgb(GROUP_RGB[I_CLAP], C_BG, g));
        }
    }
    n = since_s(I_SNARE);                      /* SNARE: a scatter of streaks */
    v = ui.hit_v[I_SNARE];
    e = v * env_of(n, 0.1f);
    if (e > 0.06f) {
        seed = (uint32_t)(n * 24.0f) + 13u;
        for (k = 0; k < (uint32_t)(50.0f * e); k++) {
            int32_t x = (int32_t)(rnd_next(&seed) % 232u), y = 52 + (int32_t)(rnd_next(&seed) % 120u);
            cv_line(x, y, x + 4, y + 2, mix_rgb(GROUP_RGB[I_SNARE], C_BG, 0.25f + 0.75f * e));
        }
    }
    e = loud(I_TRASH, 0.15f);                  /* LO-FI: stars breaking into squares */
    if (e > 0.05f) {
        seed = now / 60u * 3u;
        for (k = 0; k < (uint32_t)(24.0f * e); k++) {
            int32_t x = (int32_t)(rnd_next(&seed) % 240u) / 6 * 6, y = 52 + (int32_t)(rnd_next(&seed) % 120u) / 6 * 6;
            cv_rect(x, y, 4, 4, mix_rgb(GROUP_RGB[I_TRASH], C_BG, 0.3f + 0.7f * e));
        }
    }
}

static void cn_home(const look_t *l, uint32_t now)
{
    uint32_t i;
    float kick = loud(I_KICK, 0.25f);
    home_chrome();
    cn_sky(now, 1.0f - 0.5f * kick);
    cn_stage(now);
    for (i = 0; i + 1u < NINST; i++)    /* the figures: a line between the stars of a group */
        if (GROUP_RGB[i] == GROUP_RGB[i + 1u]) {
            uint32_t a = l->shuffle ? (i + now / 180u) % NINST : i, b = l->shuffle ? (i + 1u + now / 180u) % NINST : i + 1u;
            float g = fm_maxf(ui.glow[i], ui.glow[i + 1u]);
            cv_line(cn_node_x(a), cn_node_y(a), cn_node_x(b), cn_node_y(b), mix_rgb(GROUP_RGB[i], C_BG, 0.18f + 0.6f * g));
        }
    for (i = 0; i < NINST; i++) {
        uint32_t at = l->shuffle ? (i + now / 180u) % NINST : i;
        float g = ui.glow[i];
        int32_t x = cn_node_x(at), y = cn_node_y(at);
        uint16_t c = (shown()->mute >> i & 1u) ? C_LINE : i == ui.inst ? C_FG : C_GRAY;
        if (g > 0.02f) {
            uint16_t hc = GROUP_RGB[i];
            ring(x, y, 8 + (int32_t)((1.0f - g) * 44.0f), scale_rgb(hc, g));
            ring(x, y, 7 + (int32_t)((1.0f - g) * 24.0f), scale_rgb(hc, g * 0.6f));
            cn_star(l, x, y, 3 + (int32_t)(g * 4.0f), mix_rgb(C_FG, C_BG, 0.4f + 0.6f * g));
        } else {
            cn_star(l, x, y, 2, c);
        }
        if (i == ui.inst)
            ring(x, y, 10, C_DIM);
    }
}

/* the plain theme's own pieces: the steps as small stars */
static void cn_dots(int32_t y)
{
    const pattern_t *p = shown();
    uint32_t s;
    for (s = 0; s < NSTEP; s++) {
        int32_t x = 17 + (int32_t)s * 14 + (int32_t)(s / 4u) * 2;
        uint32_t f = p->n[s][ui.inst].flags;
        if (f & N_ON)
            disc(x, y + 7, 3, GROUP_RGB[ui.inst]);
        else
            cv_rect(x, y + 7, 1, 1, s % 4u ? C_DIM : C_GRAY);
        if (play.playing && s == play.step)
            ring(x, y + 7, 5, C_FG);
        if ((int)s == ui.sel_step || (arp_entry() && s == ui.cur))   /* (the step chosen; ARP entry: the cursor) */
            frame(x - 6, y + 1, 13, 13, C_FG);
    }
}

static void cn_panel(int32_t x, int32_t y, int32_t w, int32_t h, const char *label)
{
    uint32_t seed = 7u, k;
    for (k = 0; k < 12u; k++)          /* a few fixed stars behind */
        cv_pset(x + (int32_t)(rnd_next(&seed) % (uint32_t)w), y + (int32_t)(rnd_next(&seed) % (uint32_t)h), C_LINE);
    if (label && label[0])
        cv_text(x + 6, y + 2, &FONT_T, label, C_DIM);
}

/* ALGO as a small constellation: the three algorithms stars on a line, the chosen one bright in K4's colour, its
 * name lit; the modes three stars below, joined, the chosen ringed */
static void cn_algo(int32_t x, int32_t y, int32_t w, int32_t h, const char *const *algos, uint32_t a,
                    const char *const *modes, uint32_t m)
{
    int32_t k, tx = x + w - 6, sx[3], by = y + h - 13;
    uint16_t kc = KNOB_RGB[3];
    for (k = 2; k >= 0; k--) {
        tx -= text_w(&FONT_T, algos[k]);
        sx[k] = tx;
        tx -= 12;
    }
    cv_rect(sx[0] - 6, y + 8, sx[2] + text_w(&FONT_T, algos[2]) - sx[0] + 6, 1, C_LINE);   /* the line they hang on */
    for (k = 0; k < 3; k++) {
        int on = (uint32_t)k == a;
        cv_rect(sx[k] - 2, y + 2, text_w(&FONT_T, algos[k]) + 4, 12, C_BG);
        disc(sx[k] - 6, y + 8, on ? 2 : 1, on ? kc : C_GRAY);
        cv_text(sx[k], y + 2, &FONT_T, algos[k], on ? C_FG : C_DIM);
    }
    cv_rect(x + 10, by + 6, 24, 1, C_LINE);
    for (k = 0; k < 3; k++) {
        disc(x + 10 + k * 12, by + 6, (uint32_t)k == m ? 2 : 1, (uint32_t)k == m ? C_FG : C_GRAY);
        if ((uint32_t)k == m)
            ring(x + 10 + k * 12, by + 6, 4, kc);
    }
    cv_text(x + 44, by, &FONT_T, modes[m], C_FG);
}

/* ------------------------------------------------- the engines as sky maps --- */
static void cn_engine(const anim_t *a)
{
    int32_t cx = a->x + a->w / 2, cy = a->y + a->h / 2 + 4, k;
    float e = a->v * env_of(a->t, decay_s(a->pv, a->eng)), ph = (float)(a->now % 100000u) * 0.001f;
    uint16_t gc = GROUP_RGB[a->inst];
    switch (a->eng) {
    case ENG_MEMBRANE:                  /* a planet, its rings leaving it, smaller as the pitch falls */
        disc(cx, cy, 4 + (int32_t)(8.0f * e), mix_rgb(C_FG, C_BG, 0.4f + 0.6f * e));
        for (k = 0; k < 3; k++) {
            float r = (a->t - 0.05f * (float)k) * 260.0f;
            if (r > 4.0f && r < 130.0f)
                ellipse(cx, cy, (int32_t)r, (int32_t)(r * 0.38f), mix_rgb(gc, C_BG, 1.0f - r / 130.0f));
        }
        ellipse(cx, cy, 26, 9, C_LINE);
        break;
    case ENG_CLAP: {                    /* the hands as stars in a row, lit in turn, joined */
        int32_t n = 2 + a->pv[1] * 6 / 127, gap = 6 + a->pv[2] / 8;
        for (k = 0; k < n; k++) {
            int32_t x = cx - (n - 1) * 14 + k * 28, y = cy + (k & 1 ? -10 : 8);
            float dt = a->t * 1000.0f - (float)(k * gap), lit = dt < 0.0f ? 0.0f : fm_expf(-dt / 70.0f) * a->v;
            if (k)
                cv_line(x - 28, cy + ((k - 1) & 1 ? -10 : 8), x, y, C_LINE);
            disc(x, y, 2 + (int32_t)(4.0f * lit), mix_rgb(gc, C_DIM, lit));
            if (lit > 0.3f)
                ring(x, y, 9 - (int32_t)(4.0f * lit), mix_rgb(C_FG, C_BG, lit));
        }
        break;
    }
    case ENG_SNARE: {                   /* a cluster: the body a bright star, the wires the dust around it */
        uint32_t seed = 3u;
        float n = a->v * env_of(a->t, 0.05f + (float)a->pv[5] * 0.004f);
        disc(cx, cy, 3 + (int32_t)(6.0f * e), mix_rgb(C_FG, C_BG, 0.3f + 0.7f * e));
        for (k = 0; k < 60; k++) {
            int32_t x = cx + (int32_t)(rnd_next(&seed) % 200u) - 100, y = a->y + 8 + (int32_t)(rnd_next(&seed) % (uint32_t)(a->h - 12));
            if ((float)(rnd_next(&seed) % 100u) < n * 100.0f + 3.0f)
                cv_pset(x, y, mix_rgb(gc, C_BG, n + 0.15f));
        }
        break;
    }
    case ENG_METAL: {                   /* six stars on a turning hexagon, the lines between them shimmering */
        int32_t px = 0, py = 0, fx = 0, fy = 0;
        float sp = 0.6f + (float)a->pv[1] * 0.03f, r = 18.0f + 26.0f * e;
        for (k = 0; k <= 6; k++) {
            float an = (float)k * 1.0472f + ph * sp;
            int32_t x = cx + (int32_t)(r * fm_cosf(an)), y = cy + (int32_t)(r * 0.55f * fm_sinf(an));
            if (k) {
                cv_line(px, py, x, y, mix_rgb(gc, C_BG, 0.2f + 0.8f * e * (0.5f + 0.5f * fm_sinf(ph * 9.0f + (float)k))));
            } else {
                fx = x;
                fy = y;
            }
            if (k < 6)
                disc(x, y, 1 + (int32_t)(2.0f * e), C_FG);
            px = x;
            py = y;
        }
        (void)fx, (void)fy;
        disc(cx, cy, 1, C_GRAY);
        break;
    }
    case ENG_TRASH: {                   /* stars on a coarse grid (the bits), blinking in held frames (the stutter) */
        int32_t g = 4 + (127 - a->pv[1]) / 16;
        uint32_t seed = (a->now / (40u + a->pv[6])) * 2654435761u;
        for (k = 0; k < 40; k++) {
            int32_t x = a->x + 4 + (int32_t)(rnd_next(&seed) % (uint32_t)(a->w - 8)), y = a->y + 4 + (int32_t)(rnd_next(&seed) % (uint32_t)(a->h - 8));
            if ((float)(rnd_next(&seed) % 100u) < e * 100.0f + 4.0f)
                cv_rect(x / g * g, y / g * g, g - 1, g - 1, mix_rgb(gc, C_BG, 0.25f + 0.75f * e));
        }
        break;
    }
    case ENG_RISER: {                   /* the stars streaking upwards, faster as it climbs */
        float len = 0.2f + (float)a->pv[4] * 0.03f, p = fm_clampf(a->t / len, 0.0f, 1.0f);
        uint32_t seed = 11u;
        for (k = 0; k < 34; k++) {
            int32_t x = a->x + 6 + (int32_t)(rnd_next(&seed) % (uint32_t)(a->w - 12));
            int32_t sp = 10 + (int32_t)(rnd_next(&seed) % 30u), y0 = (int32_t)(rnd_next(&seed) % (uint32_t)a->h);
            int32_t y = a->y + a->h - 2 - (y0 + (int32_t)((float)a->now * 0.001f * (float)sp * (1.0f + 6.0f * p))) % (a->h - 4);
            int32_t tail = 1 + (int32_t)(10.0f * p);
            cv_rect(x, y, 1, tail, mix_rgb(gc, C_BG, a->t < len + 0.4f ? 0.3f + 0.7f * p : 0.2f));
        }
        break;
    }
    default: {                          /* BASS: its wave as the morph makes it, a star riding the cycle */
        int32_t sx = a->x + 30 + (int32_t)((float)(a->w - 60) * (float)((a->now / 8u) % 1000u) / 1000.0f);
        bass_scope(a->x + 30, a->y + 10, a->w - 60, 40, a->pv, mix_rgb(gc, C_BG, 0.45f + 0.55f * e), C_LINE,
                   a->now, 1);
        disc(sx, a->y + 30, 1 + (int32_t)(3.0f * e), C_FG);
    }
    }
}

static const theme_t THEME_CONSTELLATION = {
    .id = TH_CONSTELLATION,
    .name = "CONSTELLATION",
    .bg = RGB(0, 0, 0), .fg = RGB(255, 255, 255), .line = RGB(34, 34, 40), .dim = RGB(74, 74, 82),
    .gray = RGB(150, 150, 158), .hi = RGB(255, 255, 255), .hit = RGB(255, 255, 255), .rec = RGB(255, 40, 40),
    .knob = {RGB(64, 150, 255), RGB(40, 215, 120), RGB(255, 186, 0), RGB(255, 84, 120)},
    .group = {RGB(255, 96, 32), RGB(255, 96, 32), RGB(255, 96, 32), RGB(255, 186, 0), RGB(255, 186, 0),
              RGB(64, 150, 255), RGB(64, 150, 255), RGB(64, 150, 255), RGB(40, 215, 120), RGB(40, 215, 120),
              RGB(255, 84, 120)},
    .dots = cn_dots,
    .panel = cn_panel,
    .home = cn_home,
    .engine = cn_engine,
    .algo = cn_algo,
    .home_ms = 33, .idle_ms = 90,
    .fade = 0.86f,
};
