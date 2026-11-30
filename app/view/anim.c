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

/* two cycles of BASS's sound in x..x+w, the height ±h/2, scrolling with time: the wave the morph makes, through its
 * filter (CUTOFF, RESO), with SUB under it and DRIVE on it, as the DSP does; CHORUS a second, swaying copy; the morph's
 * four names under it, the place lit */
static void bass_scope(int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t *pv, uint16_t c, uint16_t dim,
                       uint32_t now, int names)
{
    static const char *const N[4] = {"SINE", "SAW", "SQR", "NOISE"};
    static float buf[240];
    float wf = (float)pv[B_WAVE] / 127.0f, sh = (float)(now % 4000u) / 4000.0f;
    float sr = 110.0f * (float)w * 0.5f, fc = 40.0f * fm_powf(400.0f, (float)pv[B_CUTOFF] / 127.0f);
    float k = 2.0f - 1.9f * (float)pv[B_RESO] / 127.0f, g, a1, a2, a3, s1 = 0.0f, s2 = 0.0f, peak = 0.05f;
    float sub = (float)pv[B_SUB] / 127.0f, drv = (float)pv[B_DRIVE] / 127.0f, ch = (float)pv[P_CHORUS] / 127.0f;
    uint32_t seed = now / 60u + 1u, kk;
    int32_t i, n = w > 239 ? 239 : w, pass, py = 0, cy = y + h / 2;
    if (fc > 0.45f * sr)
        fc = 0.45f * sr;
    g = fm_tanf(3.14159265f * fc / sr);
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
    for (pass = 0; pass < 2; pass++)   /* (a pass to settle the filter, then the one drawn) */
        for (i = 0; i <= n; i++) {
            float ph = (float)i / (float)n * 2.0f + sh, p1 = ph - (float)(int32_t)ph, xin, v1, v2, v3, yv;
            float ph2 = ph * 0.5f;
            xin = bass_wave_at(wf, p1, &seed);
            v3 = xin - s2;
            v1 = a1 * s1 + a2 * v3;
            v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2.0f * v1 - s1;
            s2 = 2.0f * v2 - s2;
            yv = v2 + sub * 0.8f * fm_sinf((ph2 - (float)(int32_t)ph2) * 6.2831853f);
            if (drv > 0.01f)
                yv = fm_tanhf(yv * (1.0f + 6.0f * drv)) / fm_tanhf(1.0f + 6.0f * drv) * (1.0f + drv * 0.3f);
            buf[i] = yv;
            if (pass && fm_fabsf(yv) > peak)
                peak = fm_fabsf(yv);
        }
    if (ch > 0.02f) {                  /* CHORUS: the copy, a little late and swaying */
        int32_t off = (int32_t)(ch * 10.0f * (0.6f + 0.4f * fm_sinf((float)(now % 100000u) * 0.0021f))) + 1, qy = 0;
        for (i = 0; i <= n; i++) {
            int32_t j = (i + off) % (n + 1), yy = cy - (int32_t)(buf[j] / peak * (float)(h / 2 - 1));
            if (i)
                cv_line(x + i - 1, qy, x + i, yy, mix_rgb(c, C_BG, 0.25f + 0.35f * ch));
            qy = yy;
        }
    }
    for (i = 0; i <= n; i++) {
        int32_t yy = cy - (int32_t)(buf[i] / peak * (float)(h / 2 - 1));
        if (i)
            cv_line(x + i - 1, py, x + i, yy, c);
        if (drv > 0.4f && i)           /* (driven: a thicker line) */
            cv_line(x + i - 1, py + 1, x + i, yy + 1, c);
        py = yy;
    }
    if (!names)
        return;
    for (kk = 0; kk < 4u; kk++) {      /* the morph's line: its four waves, where it is */
        int32_t nx = x + (int32_t)kk * (w - 24) / 3;
        cv_text(nx, y + h + 2, &FONT_T, N[kk], C_DIM);
    }
    cv_rect(x, y + h + 15, w, 1, dim);
    disc(x + (int32_t)(wf * (float)(w - 4)) + 2, y + h + 15, 3, c);
}

/* the ENGINE page's animation, bent by the instrument's FX knobs (every engine but BASS, whose picture is its sound):
 * done to the panel's pixels, a row at a time. FILTER low-pass blurs and darkens it, high-pass leaves the edges;
 * RESO rings (a faint echo beside what is lit); DRIVE brightens and thickens it (TRASH's RING stripes it); CHORUS
 * doubles it, two copies swaying left and right */
static int lit(uint16_t c)              /* a pixel drawn, not the panel behind (dark fills, scan lines) */
{
    return (c >> 11) + ((c >> 5) & 63u) / 2u + (c & 31u) > 14u;
}

static void anim_fx_post(int32_t px0, int32_t py0, int32_t pw, int32_t ph, const uint8_t *pv, uint32_t eng, uint32_t now)
{
    static uint16_t row[240], out[240];
    float fhz = filt_hz(pv[P_FILTER]), reso = (float)pv[P_RESO] / 127.0f, drv = (float)pv[P_DRIVE] / 127.0f;
    float ch = (float)pv[P_CHORUS] / 127.0f, lp = 0.0f, hp = 0.0f;
    uint16_t bg = C_BG;
    int32_t y, x, r, cd;
    uint32_t w = cv_w;
    if (fhz < 0.0f)                    /* (how closed: 0 at 20 kHz .. 1 at 60 Hz) */
        lp = fm_clampf(fm_log2f(20000.0f / -fhz) / 8.4f, 0.0f, 1.0f);
    else if (fhz > 0.0f)
        hp = fm_clampf(fm_log2f(fhz / 20.0f) / 8.6f, 0.0f, 1.0f);
    r = (int32_t)(lp * 3.0f + 0.5f);
    cd = (int32_t)(ch * 9.0f * (0.6f + 0.4f * fm_sinf((float)(now % 100000u) * 0.0021f)) + 0.5f);
    if (lp < 0.05f && hp < 0.05f && reso < 0.2f && drv < 0.05f && ch < 0.03f)
        return;
    for (y = py0; y < py0 + ph && y < (int32_t)(cv_y1); y++) {
        uint16_t *p = &cv_px[(uint32_t)y * w];
        for (x = 0; x < (int32_t)w; x++)
            row[x] = swap16(p[x]);
        for (x = px0; x < px0 + pw; x++) {
            uint16_t c = row[x];
            if (r > 0) {               /* LP: the neighbours' brightest, fainter (a soft blur) */
                int32_t j;
                float best = 0.0f;
                uint16_t bc = c;
                for (j = -r; j <= r; j++) {
                    uint16_t q = row[(x + j) < 0 ? 0 : (x + j) > 239 ? 239 : (x + j)];
                    float l = (float)((q >> 11) + ((q >> 5) & 63u) / 2u + (q & 31u));
                    if (lit(q) && l > best) {
                        best = l;
                        bc = q;
                    }
                }
                c = !lit(c) && lit(bc) ? mix_rgb(bc, bg, 0.45f - 0.1f * (float)r) : c;
                c = mix_rgb(c, bg, 1.0f - 0.45f * lp);
            }
            if (hp > 0.05f && lit(c) && x > 0 && lit(row[x - 1]) && x + 1 < (int32_t)w && lit(row[x + 1]))
                c = mix_rgb(c, bg, 1.0f - 0.85f * hp);   /* HP: the insides fade, the edges stay */
            if (reso > 0.2f && !lit(c) && x >= 3 && lit(row[x - 3]))
                c = mix_rgb(row[x - 3], bg, (reso - 0.2f) * 0.5f);   /* RESO: a ring beside it */
            if (eng == ENG_TRASH) {    /* RING: stripes */
                if (drv > 0.05f && lit(c) && ((x / 3) & 1))
                    c = mix_rgb(c, bg, 1.0f - 0.7f * drv);
            } else if (drv > 0.05f) {  /* DRIVE: hotter, and spread a pixel */
                if (lit(c)) {
                    uint32_t rr = (uint32_t)(c >> 11) + (uint32_t)(drv * 10.0f), gg = ((uint32_t)(c >> 5) & 63u) + (uint32_t)(drv * 12.0f);
                    c = (uint16_t)((rr > 31u ? 31u : rr) << 11 | (gg > 63u ? 63u : gg) << 5 | (c & 31u));
                } else if (drv > 0.35f && x > 0 && lit(row[x - 1])) {
                    c = mix_rgb(row[x - 1], bg, drv * 0.6f);
                }
            }
            if (cd > 0 && !lit(c)) {   /* CHORUS: a copy left and right */
                uint16_t lq = x - cd >= 0 ? row[x - cd] : bg, rq = x + cd < 240 ? row[x + cd] : bg;
                if (lit(lq))
                    c = mix_rgb(lq, bg, 0.2f + 0.3f * ch);
                else if (lit(rq))
                    c = mix_rgb(rq, bg, 0.2f + 0.3f * ch);
            }
            out[x] = c;
        }
        for (x = px0; x < px0 + pw; x++)
            p[x] = swap16(out[x]);
    }
}

/* HOME's frame for the themes that keep it: the status at 30, the codes at 176, the chosen instrument's steps at 190 */
static void inst_codes(int32_t y, int step);

static void home_chrome(void)          /* the status, the instruments' codes (spaced as the black keys), the steps */
{
    TH_DO(status, 30);
    inst_codes(176, 0);
    TH_DO(dots, 190);
}
