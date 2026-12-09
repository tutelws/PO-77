/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* CYBER (design/mock.py "cyber-lite", after Cyberpunk 2077's interface): near black with a red cast, red text and
 * lines, cyan for what is chosen, yellow for a hit and the running step; chamfered panels, the steps as slanted
 * memory cells. HOME (design/home.py): every instrument on one stage, playing off one another: the kick the core
 * (the rest duck with it), the hats sparks on its ring, the bass the floor, the 808 a swell, the toms drops, the
 * clap bars and the snare wires over all, the riser a curtain climbing, LO-FI tearing the frame. The engines:
 * design/anim.py. */

#define CY_PANEL RGB(15, 4, 6)       /* (0.42.7: half as bright, for contrast) */
#define CY_RED RGB(255, 78, 72)
#define CY_RED_D RGB(122, 30, 30)
#define CY_RED_DD RGB(60, 15, 17)
#define CY_CYAN RGB(94, 246, 255)
#define CY_CYAN_D RGB(24, 92, 102)
#define CY_YELLOW RGB(252, 238, 10)
#define CY_WHITE RGB(236, 228, 222)

/* a slanted cell (the memory's): w wide, h high, leaning right by h / 3 */
static void cy_slant(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fill, uint16_t line)
{
    int32_t r;
    for (r = 0; r < h; r++) {
        int32_t sx = x + (h - 1 - r) / 3;
        if (fill)
            cv_rect(sx, y + r, w, 1, fill);
        else if (r == 0 || r == h - 1)
            cv_rect(sx, y + r, w, 1, line);
        else {
            cv_pset(sx, y + r, line);
            cv_pset(sx + w - 1, y + r, line);
        }
    }
}

/* ------------------------------------------------------------- the pieces --- */
static int fx_any(void)                /* (the header names the effects then: the title steps aside) */
{
    uint32_t r;
    for (r = 0; r < NPROW; r++)
        if (pfx_active(r)->fx)
            return 1;
    return 0;
}

static void cy_fxbar(int32_t y, int32_t h, const char *text, int first)   /* the effects: a yellow tab */
{
    cv_begin(240, (uint32_t)h, C_BG);
    chamfer(2, first ? 3 : 1, 236, h - (first ? 6 : 3), 6, mix_rgb(CY_YELLOW, C_BG, 0.1f), CY_YELLOW);
    cv_text(10, (h - 18) / 2, &FONT_B, text, CY_YELLOW);
    cv_blit(0, (uint32_t)y);
}

static void cy_header(const char *right, uint16_t rc)
{
    char t[24];
    cv_begin(240, 30, C_BG);
    if (plat_ms() < ui.msg_until) {
        int32_t x;
        chamfer(2, 3, 236, 24, 6, CY_PANEL, CY_RED_D);
        int dim = ui.msg_blink && ((plat_ms() / 160u) & 1u);   /* (blinking) */
        x = cv_text(10, 6, &FONT_B, ui.msg[0], dim ? CY_RED_D : CY_RED);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], dim ? CY_RED_D : CY_YELLOW);
    } else if (head_noinst) {          /* (GLO: the page's name alone, in its tab) */
        int32_t w = text_w(&FONT_B, right);
        chamfer(2, 3, w + 20, 24, 6, mix_rgb(CY_CYAN, C_BG, 0.06f), CY_CYAN);
        cv_text(10, 6, &FONT_B, right, CY_CYAN);
    } else {
        int32_t x, w, end;
        int muted = shown()->mute >> ui.inst & 1u, muted_word = 1, home = right[0] == 'H' && right[1] == 'O' && right[2] == 'M' &&
                                                         right[3] == 'E' && !right[4];
        t[0] = '0';                    /* "05" */
        int_text(ui.inst + 1, ui.inst < 9u ? t + 1 : t);
        {
            char v[8];
            int_text(drum_in_vel[ui.inst], v);
            w = 18 + text_w(&FONT_B, t) + text_w(&FONT_B, INST_NAME[ui.inst]) + 8 + text_w(&FONT_XS, "VELOCITY") + 3 +
                text_w(&FONT_XS, v);
            if (muted && w + 8 + text_w(&FONT_T, "MUTED") + 14 <= 238)
                w += 8 + text_w(&FONT_T, "MUTED");
            else
                muted_word = 0;        /* (no room: the name red says it) */
        }
        chamfer(2, 3, w + 12, 24, 6, mix_rgb(CY_CYAN, C_BG, 0.06f), muted ? CY_RED_D : CY_CYAN);
        x = cv_text(9, 6, &FONT_B, t, CY_CYAN_D);
        x = cv_text(x + 4, 6, &FONT_B, INST_NAME[ui.inst], muted ? CY_RED_D : CY_CYAN);
        x = head_vel(x + 8, 9, CY_CYAN_D, CY_YELLOW);   /* (the velocity, in the tab after the name) */
        if (muted && muted_word)       /* (inside the tab, after the name) */
            cv_text(x + 8, 10, &FONT_T, "MUTED", CY_YELLOW);
        end = w + 14 + 8;
        rc = rc == C_GRAY ? CY_RED : rc;
        if (home) {                    /* HOME: BREACHING BLACKWALL, top right */
            if (236 - text_w(&FONT_T, "BREACHING BLACKWALL") > end)
                cv_text(236 - text_w(&FONT_T, "BREACHING BLACKWALL"), 4, &FONT_T, "BREACHING BLACKWALL", CY_RED);
        } else if (236 - text_w(&FONT_B, right) > end)
            cv_text(236 - text_w(&FONT_B, right), 6, &FONT_B, right, rc);
        else if (236 - text_w(&FONT_XS, right) > end)
            cv_text(236 - text_w(&FONT_XS, right), 9, &FONT_XS, right, rc);
    }
    cv_blit(0, 0);
}

static void cy_status(int32_t y)
{
    char t[72], n[16];                 /* (0.50: 40 ran over with a chain and EDIT n: a crash) */
    status_text(t);
    if (seq_shown() != play.pat) {
        text_cat(t, " // ");
        text_cpy_edit(n, seq_shown());
        text_cat(t, n);
    }
    text_cat(t, " // ");
    int_text((int32_t)(seq_tempo() + 0.5f), n);
    text_cat(t, n);
    text_cat(t, " BPM");
    text_cat(t, " // SW ");            /* (the swing always) */
    int_text(song.swing, n);
    text_cat(t, n);
    text_cat(t, "%");
    cv_text(8, y + 3, &FONT_XS, t, play.playing ? CY_RED : CY_RED_D);
    if (ui.rec) {
        cv_rect(198, y + 3, 36, 14, CY_YELLOW);
        cv_text(203, y + 3, &FONT_XS, "REC", C_BG);
    }
}

static void cy_dots(int32_t y)
{
    const pattern_t *p = shown();
    uint32_t s;
    for (s = 0; s < NSTEP; s++) {
        int32_t x = 6 + (int32_t)s * 14 + (int32_t)(s / 4u) * 2;
        uint32_t f = p->n[s][ui.inst].flags;
        int playing = play.playing && s == play.step;
        if (playing)
            cy_slant(x, y + 2, 10, 10, CY_YELLOW, 0);
        else if (f & N_ON)
            cy_slant(x, y + 2, 10, 10, CY_CYAN, 0);
        else
            cy_slant(x, y + 2, 10, 10, 0, CY_CYAN_D);
        if ((int)s == ui.sel_step || (arp_entry() && s == ui.cur))   /* (the step chosen; ARP entry: the cursor) */
            cv_rect(x, y + 13, 10, 1, CY_WHITE);
    }
}

static void cy_card(int32_t k, const char *name, const char *value, uint32_t bar, int locked)
{
    int32_t x = 3 + k * 59, w = 56, i, n = (int32_t)((bar * 6u + 63u) / 127u);
    uint16_t kc = KNOB_RGB[k];
    chamfer(x, 2, w, 52, 6, CY_PANEL, CY_PANEL);
    cv_rect(x, 4, 2, 15, kc);
    cv_text(x + 5, 3, &FONT_XS, name, kc);
    card_value(x + 5, 22, w - 6, value, locked ? kc : CY_WHITE);
    for (i = 0; i < 6; i++)            /* the segments */
        cy_slant(x + 5 + i * 8, 44, 6, 5, i < n ? kc : 0, mix_rgb(kc, C_BG, 0.3f));
    if (locked)
        cv_text(x + w - 14, 40, &FONT_T, "L", kc);
}

static void cy_foot(int32_t y, const char *a, const char *b)
{
    cv_begin(240, (uint32_t)(240 - y < 30 ? 240 - y : 30), C_BG);
    cv_text(8, 3, &FONT_XS, a, CY_RED);
    if (b)
        cv_text(8, 17, &FONT_XS, b, CY_RED_D);
    cv_blit(0, (uint32_t)y);
}

static void cy_cell(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t kind, uint16_t c)
{
    if (kind == CELL_TIE)
        cv_rect(x - 2, y + 4, w, h - 8, c);
    else if (kind == CELL_ON)
        cv_rect(x + 1, y + 1, w - 3, h - 3, c);
    else
        cv_rect(x + 5, y + 5, 1, 1, kind == CELL_OFF_BEAT ? CY_RED_D : CY_RED_DD);
}

static void cy_panel(int32_t x, int32_t y, int32_t w, int32_t h, const char *label)
{
    chamfer(x, y, w, h, 8, CY_PANEL, CY_PANEL);
    if (label && label[0])
        cv_text(x + 6, y + 2, &FONT_T, label, CY_RED);
}

/* ALGO as tabs: the three algorithms in slanted tabs, the chosen filled cyan, its name dark on it; the modes three
 * slanted segments, the chosen yellow, its name in yellow */
static void cy_algo(int32_t x, int32_t y, int32_t w, int32_t h, const char *const *algos, uint32_t a,
                    const char *const *modes, uint32_t m)
{
    int32_t k, tx = x + w - 8, sx[3], tw[3], by = y + h - 14;
    for (k = 2; k >= 0; k--) {
        tw[k] = text_w(&FONT_T, algos[k]) + 10;
        tx -= tw[k];
        sx[k] = tx;
        tx -= 3;
    }
    for (k = 0; k < 3; k++) {
        int on = (uint32_t)k == a;
        cy_slant(sx[k], y + 2, tw[k], 12, on ? CY_CYAN : CY_PANEL, on ? 0 : CY_CYAN_D);
        cv_text(sx[k] + 5, y + 2, &FONT_T, algos[k], on ? C_BG : CY_CYAN_D);
    }
    for (k = 0; k < 3; k++)
        cy_slant(x + 8 + k * 10, by + 3, 8, 7, (uint32_t)k == m ? CY_YELLOW : 0, CY_RED_D);
    cv_text(x + 42, by, &FONT_T, modes[m], CY_YELLOW);
}

static void cy_meter(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t v, uint16_t c, int sel, int lit)
{
    int32_t n = h / 5, on = (int32_t)(v * (uint32_t)n / 127u), i;
    (void)c;
    for (i = 0; i < n; i++)
        cv_rect(x, y + h - 3 - i * 5, w, 3, i < on ? (lit ? CY_WHITE : sel ? CY_YELLOW : CY_RED) : CY_RED_DD);
    if (sel)
        frame(x - 2, y - 2, w + 4, h + 4, CY_CYAN);
}

static void cy_dialog(void)
{
    cv_begin(240, 144, C_BG);
    frame(8, 4, 22, 26, CY_CYAN);
    cv_text(16, 6, &FONT_B, "!", CY_CYAN);
    chamfer(36, 4, 198, 26, 6, mix_rgb(CY_CYAN, C_BG, 0.06f), CY_CYAN);
    cv_text(44, 7, &FONT_B, dlg.l1, CY_CYAN);
    cv_text(8, 36, &FONT_T, "PROTOCOL", CY_CYAN_D);
    cv_text(8, 52, &FONT_XS, dlg.l2, CY_RED_D);
    chamfer(36, 78, 198, 24, 6, mix_rgb(CY_CYAN, C_BG, 0.06f), CY_CYAN);
    cv_text(44, 81, &FONT_B, "YES", CY_CYAN);
    cv_text(226 - text_w(&FONT_XS, "OCT+"), 84, &FONT_XS, "OCT+", CY_YELLOW);
    cv_rect(36, 110, 3, 22, CY_RED);
    cv_text(46, 112, &FONT_B, "NO", CY_RED);
    cv_text(226 - text_w(&FONT_XS, "OCT-"), 115, &FONT_XS, "OCT-", CY_YELLOW);
    cv_blit(0, 48);
}

static void cy_row(int32_t y, int sel, const char *a, const char *b, uint16_t bc)
{
    chamfer(4, y - 2, 232, 17, 5, sel ? mix_rgb(CY_CYAN, C_BG, 0.06f) : CY_PANEL, sel ? CY_CYAN : CY_PANEL);
    cv_text(10, y, &FONT_XS, a, sel ? CY_CYAN : CY_RED);
    if (b)
        cv_text(228 - text_w(&FONT_XS, b), y, &FONT_XS, b, bc == C_DIM ? CY_RED_D : CY_YELLOW);
}

/* ------------------------------------------------------------------ HOME --- */
#define CY_CX 120
#define CY_CY 112

static void cy_codes(int32_t y)         /* the instruments' codes, lit as they hit */
{
    uint32_t i;
    int32_t x = 8;
    for (i = 0; i < NINST; i++) {
        float e = loud(i, 0.12f);
        if (i == 3u || i == 5u || i == 8u || i == 10u)
            x += 6;
        if (e > 0.4f) {
            cv_rect(x - 1, y, 17, 13, CY_YELLOW);
            cv_text(x + 8 - text_w(&FONT_T, INST_CODE(i)) / 2, y, &FONT_T, INST_CODE(i), C_BG);
        } else {
            uint16_t c = (shown()->mute >> i & 1u) ? CY_RED_DD : e > 0.12f ? CY_RED : i == ui.inst ? CY_CYAN : CY_RED_D;
            cv_text(x + 8 - text_w(&FONT_T, INST_CODE(i)) / 2, y, &FONT_T, INST_CODE(i), c);
        }
        x += 19;
    }
}

static void cy_home(const look_t *l, uint32_t now)
{
    float kl = loud(I_KICK, 0.16f), duck = 1.0f - 0.3f * kl, e, n, v;
    uint32_t k, seed;
    int32_t ring0 = 40;
    (void)l;
    cy_status(30);
    e = loud(I_808, 0.6f);                     /* 808: a slow red swell */
    if (e > 0.03f) {
        int32_t r = (int32_t)((50.0f + 40.0f * e) * duck);
        ellipse(CY_CX, CY_CY, r * 3 / 2, r * 3 / 4, mix_rgb(CY_RED, C_BG, 0.3f + 0.7f * e));
        if (e > 0.4f)
            ellipse(CY_CX, CY_CY, r * 3 / 2 + 1, r * 3 / 4 + 1, mix_rgb(CY_RED, C_BG, e));
    }
    n = since_s(I_RISER);                      /* RISER: the curtain from the floor, more as it climbs */
    {
        float len = 0.2f + (float)drum_param[I_RISER][P_DECAY] * 0.03f, t = n / len;
        if (t < 1.0f) {
            int32_t top = 196 - (int32_t)(150.0f * t), y;
            seed = now / 40u;
            for (k = 0; k < (uint32_t)(60.0f + 200.0f * t); k++) {
                int32_t x = (int32_t)(rnd_next(&seed) % 240u);
                y = top + (int32_t)(rnd_next(&seed) % (uint32_t)(197 - top));
                cv_pset(x, y, mix_rgb(y < top + 6 ? CY_YELLOW : CY_RED, C_BG, 0.25f + 0.75f * t));
            }
            cv_rect(0, top, 240, 1, mix_rgb(CY_CYAN, C_BG, 0.3f + 0.7f * t));
        }
    }
    e = loud(I_BASS, 0.4f);                    /* BASS: the floor, opened by the kick */
    {
        int32_t nh = 1 + (int32_t)(4.0f * fm_maxf(e, kl)), i, j, px = 0, py = 0;
        float amp = (0.3f + 0.8f * e) * duck, f = (float)(now % 100000u) * 0.0035f;
        uint16_t c = mix_rgb(CY_CYAN, C_BG, 0.35f + 0.65f * e);
        for (i = 0; i <= 80; i++) {
            float ph = (float)i * 0.0785398f, sx = 0.0f, sy = 0.0f;
            int32_t x, y;
            for (j = 1; j <= nh; j++) {
                sx += fm_sinf((float)j * ph) / (float)j;
                sy += fm_sinf((float)j * (2.0f * ph + f)) / (float)j;
            }
            x = CY_CX + (int32_t)(sx * 0.6f * 70.0f * amp);
            y = 160 + (int32_t)(sy * 0.6f * 24.0f * amp);
            if (i)
                cv_line(px, py, x, y, c);
            px = x;
            py = y;
        }
    }
    n = since_s(I_TOM);                        /* TOM: drops falling to the floor */
    v = ui.hit_v[I_TOM];
    if (n < 0.6f) {
        int32_t x;
        for (x = 60; x <= 180; x += 120) {
            int32_t y = 50 + (int32_t)(n * 190.0f);
            uint16_t c = mix_rgb(n < 0.08f ? CY_YELLOW : CY_RED, C_BG, v * env_of(n, 0.4f) + 0.2f);
            cv_rect(x, y - 4 - (int32_t)(8.0f * v), 1 + (int32_t)(2.0f * v), 4 + (int32_t)(8.0f * v), c);
            if (y > 150) {
                int32_t w = (int32_t)((float)(y - 150) * (0.5f + v));
                ellipse(x, 161, w, 3, c);
            }
        }
    }
    {                                          /* KICK: the core and its rings */
        int32_t r0 = 9 + (int32_t)(18.0f * kl);
        float t = since_s(I_KICK), kv = ui.hit_v[I_KICK];
        ring(CY_CX, CY_CY, r0, CY_CYAN);
        if (kl > 0.3f)
            ring(CY_CX, CY_CY, r0 + 1, CY_CYAN);
        disc(CY_CX, CY_CY, 3, kl > 0.5f ? CY_YELLOW : CY_CYAN);
        for (k = 0; k < 3u; k++) {
            float rr = (t - 0.05f * (float)k) * 216.0f * (0.6f + 0.5f * kv);
            if (rr > 0.0f && rr < 170.0f) {
                ellipse(CY_CX, CY_CY, (int32_t)rr, (int32_t)(rr * 0.6f),
                        mix_rgb(rr < 40.0f ? CY_YELLOW : CY_RED, C_BG, fm_maxf(0.15f, 1.0f - rr / 170.0f)));
                if (k == 0u)
                    ring0 = (int32_t)rr;
            }
        }
    }
    {                                          /* the hats: sparks riding the kick's ring */
        static const uint8_t COUNT[3] = {3, 6, 10};
        static const float TAU[3] = {0.08f, 0.3f, 0.5f};
        static const uint16_t COL[3] = {CY_YELLOW, CY_CYAN, CY_WHITE};
        for (k = 0; k < 3u; k++) {
            uint32_t s;
            float he = loud(I_CH + k, TAU[k]), rr = (float)ring0 * duck;
            int32_t sz = 1 + (int32_t)(4.0f * he);
            uint16_t c = mix_rgb(COL[k], C_BG, 0.3f + 0.7f * he);
            if (he < 0.06f)
                continue;
            for (s = 0; s < COUNT[k]; s++) {
                float an = (float)s * 6.2831853f / (float)COUNT[k] + (float)(now % 100000u) * 0.003f * (float)(1u + k);
                int32_t x = CY_CX + (int32_t)(rr * fm_cosf(an)), y = CY_CY + (int32_t)(rr * 0.6f * fm_sinf(an));
                cv_rect(x - sz, y, 2 * sz + 1, 1, c);
                cv_rect(x, y - sz, 1, 2 * sz + 1, c);
            }
        }
    }
    n = since_s(I_CLAP);                       /* CLAP: bars across, over everything */
    v = ui.hit_v[I_CLAP];
    if (n < 0.2f) {
        for (k = 0; k < 4u; k++) {
            float d = n - 0.025f * (float)k;
            int32_t x = 20 + (int32_t)k * 58, h;
            if (d < 0.0f)
                continue;
            h = (int32_t)(176.0f * v * env_of(d, 0.07f));
            frame(x, 118 - h / 2, 3 + (int32_t)(6.0f * v), h, mix_rgb(d < 0.05f ? CY_YELLOW : CY_RED, C_BG, v));
        }
    }
    n = since_s(I_SNARE);                      /* SNARE: the wires, over everything */
    v = ui.hit_v[I_SNARE];
    e = v * env_of(n, 0.1f);
    if (e > 0.06f) {
        int32_t ln = 2 + (int32_t)(8.0f * v);
        seed = (uint32_t)(n * 24.0f) + 31u;
        for (k = 0; k < (uint32_t)(90.0f * e); k++) {
            int32_t x = (int32_t)(rnd_next(&seed) % 236u), y = 30 + (int32_t)(rnd_next(&seed) % 176u);
            cv_line(x, y, x + ln, y - ln / 3, mix_rgb(n < 0.05f ? CY_YELLOW : CY_RED, C_BG, 0.25f + 0.75f * e));
        }
    }
    cy_codes(176);
    cy_dots(192);
    if (since_s(I_TRASH) < 0.08f) {            /* LO-FI: the frame torn, slices of it shifted */
        uint32_t w = cv_w, h = (uint32_t)(cv_y1 - cv_y0), y;
        seed = now / 40u * 7u;
        for (k = 0; k < 3u + (uint32_t)(4.0f * ui.hit_v[I_TRASH]); k++) {
            int32_t sy = (int32_t)(rnd_next(&seed) % 176u) + 30 + cv_oy, sh = 3 + (int32_t)(rnd_next(&seed) % 12u);
            int32_t dx = (int32_t)(6u + rnd_next(&seed) % 24u) * ((rnd_next(&seed) & 1u) ? 1 : -1);
            for (y = (uint32_t)(sy < 0 ? 0 : sy); y < (uint32_t)(sy + sh) && y < h; y++) {
                static uint16_t row[240];
                uint16_t *p = &cv_px[y * w];
                uint32_t x;
                memcpy(row, p, w * 2u);
                for (x = 0; x < w; x++) {
                    int32_t sx = (int32_t)x - dx;
                    p[x] = sx >= 0 && sx < (int32_t)w ? row[sx] : swap16(C_BG);
                }
            }
        }
    }
}

/* --------------------------------------------------------------- the engines --- */
static void cy_engine(const anim_t *a)
{
    int32_t cx = a->x + a->w / 2, cy = a->y + a->h / 2 + 4, k, y0 = a->y, ph_ = a->h;
    float e = a->v * env_of(a->t, decay_s(a->pv, a->eng)), f = a->t * 20.0f;   /* (f: the mock's frames, 50 ms each) */
    uint32_t seed;
    char t[12];
    switch (a->eng) {
    case ENG_MEMBRANE: {                /* the drum head from above: rings leaving it, the head shrinking as it falls */
        int32_t r = 10 + (int32_t)(16.0f * e);
        ring(cx, cy, r, CY_CYAN);
        ring(cx, cy, r + 1, CY_CYAN);
        disc(cx, cy, 3, a->t < 0.15f ? CY_YELLOW : CY_CYAN);
        for (k = 0; k < 3; k++) {
            float rr = (f - (float)k * 3.0f) * 6.0f;
            if (rr > 0.0f && rr < 110.0f)
                ellipse(cx, cy, (int32_t)rr, (int32_t)(rr * 0.55f), rr < 30.0f ? CY_YELLOW : rr < 70.0f ? CY_RED : CY_RED_D);
        }
        int_text(46 + (int32_t)(80.0f * e), t);
        text_cat(t, "HZ");
        cv_text(a->x + a->w - 6 - text_w(&FONT_T, t), y0 + 2, &FONT_T, t, CY_YELLOW);
        break;
    }
    case ENG_CLAP: {                    /* the hands, a bar each, flashing in turn, then the room's dust */
        int32_t n = 2 + a->pv[1] * 6 / 127, spread = 1 + a->pv[2] / 40;
        for (k = 0; k < n; k++) {
            int32_t x = cx - n * 14 + k * 28, hgt;
            float lit = f - (float)(k * spread);
            hgt = lit >= 0.0f && lit < 2.0f ? 34 : (int32_t)(34.0f * env_of(fm_maxf(lit, 0.0f) / 20.0f, 0.12f));
            if (lit < 0.0f || a->t >= 9.0f)
                hgt = 0;
            if (hgt)
                cv_rect(x, cy + 20 - hgt, 15, hgt, lit < 2.0f ? CY_YELLOW : CY_RED);
            frame(x, cy - 14, 15, 35, CY_RED_D);
        }
        seed = (uint32_t)f;
        for (k = 0; k < (int32_t)(40.0f * env_of(a->t, 0.4f)); k++)
            cv_pset(a->x + 8 + (int32_t)(rnd_next(&seed) % (uint32_t)(a->w - 16)),
                    y0 + 14 + (int32_t)(rnd_next(&seed) % (uint32_t)(ph_ - 20)), CY_RED);
        break;
    }
    case ENG_SNARE: {                   /* the head, a tone that falls, and the wires: strokes that scatter and die */
        float n = env_of(a->t, 0.05f + (float)a->pv[5] * 0.004f);
        ellipse(cx, cy, 40, 12 + (int32_t)(6.0f * e), CY_CYAN);
        ellipse(cx, cy, 41, 13 + (int32_t)(6.0f * e), CY_CYAN);
        seed = 7u;
        for (k = 0; k < 26; k++) {
            int32_t x = cx - 90 + (int32_t)(rnd_next(&seed) % 180u), y = y0 + 16 + (int32_t)(rnd_next(&seed) % (uint32_t)(ph_ - 24));
            int32_t jit = (int32_t)(6.0f * n * fm_sinf(f * 1.7f + (float)k));
            if ((float)(rnd_next(&seed) % 100u) < (n * a->v + 0.05f) * 100.0f)
                cv_line(x + jit, y, x + jit + 6, y - 2, a->t < 0.2f ? CY_YELLOW : CY_RED);
        }
        break;
    }
    case ENG_METAL: {                   /* six oscillators as six spokes that shimmer, fading with the decay */
        int32_t px[6], py[6];
        for (k = 0; k < 6; k++) {
            float an = (float)k * 1.0472f + f * (0.25f + 0.07f * (float)k) * (0.5f + (float)a->pv[1] / 127.0f);
            float ln = 20.0f + 30.0f * e * (0.6f + 0.4f * fm_sinf(f * 1.3f + (float)k * 2.1f));
            int32_t x2 = cx + (int32_t)(ln * fm_cosf(an)), y2 = cy + (int32_t)(ln * 0.6f * fm_sinf(an));
            cv_line(cx, cy, x2, y2, k & 1 ? CY_CYAN : CY_YELLOW);
            disc(x2, y2, 2, e > 0.5f ? CY_WHITE : CY_CYAN_D);
            px[k] = cx + (int32_t)(38.0f * e * fm_cosf((float)k * 1.0472f + 0.3f));
            py[k] = cy + (int32_t)(23.0f * e * fm_sinf((float)k * 1.0472f + 0.3f));
        }
        if (e > 0.1f)
            for (k = 0; k < 6; k++)
                cv_line(px[k], py[k], px[(k + 1) % 6], py[(k + 1) % 6], CY_RED);
        break;
    }
    case ENG_TRASH: {                   /* the bits and the rate as a block picture that breaks up, the stutter holding it */
        int32_t x, bw = 8, step = 2 + (127 - a->pv[1]) / 16;
        uint32_t fr = (uint32_t)f;
        seed = (fr % 4u < 2u) ? fr / 2u : 99u;
        for (x = a->x + 8; x < a->x + a->w - 8; x += bw) {
            int32_t h = (int32_t)(fm_fabsf(fm_sinf((float)x * 0.07f + f * 0.6f)) * 40.0f * e);
            h -= h % step;
            if (h > 0)
                cv_rect(x, cy + 20 - h, bw - 2, h, (rnd_next(&seed) % 100u) < 15u ? CY_YELLOW : CY_RED);
        }
        if (e > 0.2f)
            for (k = 0; k < 3; k++) {
                int32_t y = y0 + 14 + (int32_t)(rnd_next(&seed) % (uint32_t)(ph_ - 24)), x0 = a->x + 8 + (int32_t)(rnd_next(&seed) % 140u);
                cv_rect(x0, y, 60 + (int32_t)(rnd_next(&seed) % 70u), 2, CY_CYAN);
            }
        break;
    }
    case ENG_RISER: {                   /* the noise climbing: a column of dots rising, the filter's band a line with it */
        float len = 0.2f + (float)a->pv[4] * 0.03f, p = fm_clampf(a->t / len, 0.0f, 1.0f);
        int32_t band = y0 + ph_ - 8 - (int32_t)((float)(ph_ - 24) * p), lv;
        seed = (uint32_t)f;
        for (k = 0; k < 90; k++) {
            int32_t x = a->x + 18 + (int32_t)(rnd_next(&seed) % (uint32_t)(a->w - 36));
            int32_t y = band + (int32_t)(rnd_next(&seed) % 40u) - 20 + (int32_t)(rnd_next(&seed) % 9u) - 4;
            if (y > y0 + 14 && y < y0 + ph_ - 4)
                cv_pset(x, y, (y - band < 4 && band - y < 4) ? CY_YELLOW : p > 0.4f ? CY_RED : CY_RED_D);
        }
        cv_rect(a->x + 12, band, a->w - 24, 1, CY_CYAN);
        lv = (int32_t)((float)(ph_ - 22) * fm_minf(1.0f, p * 1.4f));
        frame(a->x + a->w - 10, y0 + 16, 5, ph_ - 22, CY_RED_D);
        cv_rect(a->x + a->w - 10, y0 + ph_ - 6 - lv, 5, lv, CY_YELLOW);
        break;
    }
    default: {                          /* BASS: the wave the morph makes, its four on a line; RESO a bar */
        int32_t h = (int32_t)((uint32_t)(ph_ - 14) * a->pv[B_RESO] / 127u);
        bass_scope(a->x + 10, y0 + 14, a->w - 46, 38, a->pv, e > 0.3f ? CY_YELLOW : CY_CYAN, CY_CYAN_D, a->now, 1);
        cv_rect(a->x + a->w - 22, y0 + ph_ - 4 - h, 18, h, CY_RED);
        cv_text(a->x + a->w - 4 - text_w(&FONT_T, "RES"), y0 + 2, &FONT_T, "RES", CY_RED);
    }
    }
}

static const theme_t THEME_CYBER = {
    .id = TH_CYBER,
    .name = "CYBER",
    .bg = RGB(5, 2, 3), .fg = CY_WHITE, .line = CY_RED_DD, .dim = CY_RED_D, .gray = CY_RED, .hi = CY_CYAN,
    .hit = CY_YELLOW, .rec = CY_YELLOW,
    .knob = {CY_CYAN, CY_YELLOW, RGB(255, 92, 140), RGB(64, 255, 170)},
    .group = {CY_RED, CY_RED, CY_RED, CY_RED, CY_RED, CY_RED, CY_RED, CY_RED, CY_RED, CY_RED, CY_RED},
    .header = cy_header,
    .fxbar = cy_fxbar,
    .status = cy_status,
    .dots = cy_dots,
    .card = cy_card,
    .foot = cy_foot,
    .cell = cy_cell,
    .panel = cy_panel,
    .meter = cy_meter,
    .dialog = cy_dialog,
    .row = cy_row,
    .home = cy_home,
    .engine = cy_engine,
    .algo = cy_algo,
    .cell_chosen = 1,
    .home_ms = 40, .idle_ms = 0,
    .fade = 0.8f,
};
