/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* What the themes' animations are drawn from: how loud an instrument is now (its last hit under its decay), an
 * engine's envelope, and HOME's frame of the status and the steps. Included by view/views.c. */

static float since_s(uint32_t i)        /* seconds since the instrument's last hit (9: none for long) */
{
    uint32_t now = plat_ms();
    float t;
    if (!ui.hit_ms[i])
        return 9.0f;
    t = (float)(now - ui.hit_ms[i]) * 0.001f;
    return t > 9.0f ? 9.0f : t;
}

static float env_of(float t, float tau) { return t >= 9.0f ? 0.0f : fm_expf(-t / tau); }

static float loud(uint32_t i, float tau)   /* how loud it is: its last hit's velocity under a fall of tau seconds */
{
    return ui.hit_v[i] * env_of(since_s(i), tau);
}

static float decay_s(const uint8_t *pv, uint32_t eng)   /* an engine's DECAY as seconds, roughly */
{
    uint32_t d = pv[eng == ENG_BASS ? B_DECAY : P_DECAY];
    return 0.06f + (float)d * (float)d * 0.00009f;
}

/* BASS's wave as the morph makes it: SINE > SAW > SQUARE > NOISE, w 0..1 (as the DSP crossfades them) */
static float bass_wave_at(float w, float p, uint32_t *seed)
{
    float sine = fm_sinf(p * 6.2831853f), saw = 2.0f * p - 1.0f, sq = p < 0.5f ? 1.0f : -1.0f, m;
    if (w < 0.333f) {
        m = w * 3.0f;
        return sine + m * (saw - sine);
    }
    if (w < 0.667f) {
        m = (w - 0.333f) * 3.0f;
        return saw + m * (sq - saw);
    }
    m = (w - 0.667f) * 3.0f;
    return sq + m * ((float)(int32_t)(rnd_next(seed) & 0xFFFFu) / 32768.0f - 1.0f - sq);
}

/* two cycles of it in x..x+w, the height ±h/2, scrolling with time; the morph's four names under it, the place lit */
static void bass_scope(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t wv, uint16_t c, uint16_t dim, uint32_t now,
                       int names)
{
    static const char *const N[4] = {"SINE", "SAW", "SQR", "NOISE"};
    float wf = (float)wv / 127.0f, sh = (float)(now % 4000u) / 4000.0f;
    uint32_t seed = now / 60u + 1u, k;
    int32_t i, py = 0, cy = y + h / 2;
    for (i = 0; i <= w; i++) {
        float p = (float)i / (float)w * 2.0f + sh;
        int32_t yy;
        p -= (float)(int32_t)p;
        yy = cy - (int32_t)(fm_clampf(bass_wave_at(wf, p, &seed), -1.0f, 1.0f) * (float)(h / 2 - 1));
        if (i)
            cv_line(x + i - 1, py, x + i, yy, c);
        py = yy;
    }
    if (!names)
        return;
    for (k = 0; k < 4u; k++) {         /* the morph's line: its four waves, where it is */
        int32_t nx = x + (int32_t)k * (w - 24) / 3;
        cv_text(nx, y + h + 2, &FONT_T, N[k], C_DIM);
    }
    cv_rect(x, y + h + 15, w, 1, dim);
    disc(x + (int32_t)(wf * (float)(w - 4)) + 2, y + h + 15, 3, c);
}

/* HOME's frame for the themes that keep it: the status at 30, the chosen instrument's steps at 190 */
static void home_chrome(void)
{
    TH_DO(status, 30);
    TH_DO(dots, 190);
}
