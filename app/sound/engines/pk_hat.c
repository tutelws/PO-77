/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PK HAT: the PERK pack's C.HAT and O.HAT, after its reference's voice 4 (docs/design/sound-packs.md). Three
 * algorithms of three modes each, one knob (ALGO; ALGORITHM and SELECT on the ENGINE page):
 *   NOISE   WHITE: white noise (the one-shots: flat from 1 to 16 kHz), TONE tilting it dark to bright around TUNE;
 *           PULSE: a pulse stack at TUNE's pitch (measured: a saw's harmonics exactly, a square's at half width),
 *           TONE from saw to square; ROOM: noise through two drifting resonances, a diffuse, roomy wash
 *   METAL   six square oscillators in three tunings (MODE: 808, BELL, CLANG) scaled by TUNE, through a band-pass at
 *           COLOR and a high-pass
 *   BRIGHT  the sampled hats' kind (measured: a band from 6 to 13 kHz, its middle near 9 kHz): metal and noise
 *           over 6 kHz, MODE: AIRY (more noise), SHIMMER (more metal), RING (a narrow band); START skips into it
 *           (the hit begins later in its decay, the edge gone), as a sample's start point does
 * All: ATTACK (PARAM 2: a swell, 0 .. 300 ms, as the one-shots' slow ones), DECAY (C.HAT's range shorter), HOLD,
 * CURVE, CHOKE (C.HAT cuts O.HAT while both have it on). */

typedef struct {
    int algo, mode;
    float tune, p1, att_s, decay_s, hold_s, k_shape, start_s;
    float a1, a2, a3, k;               /* the band-pass (NOISE's tilt, METAL's COLOR, BRIGHT's band) */
    float hp_k;                        /* the high-pass under it */
} pk_hat_ctl_t;
ENG_CTL_FITS(pk_hat_ctl_t);

enum { PH_NOISE, PH_METAL, PH_BRIGHT };
static const char *const PK_HAT_ALGO[9] = {"NOISE 1", "NOISE 2", "NOISE 3", "METAL 1", "METAL 2", "METAL 3",
                                           "BRIGHT 1", "BRIGHT 2", "BRIGHT 3"};
static const float PH_RATIO[3][6] = {
    {1.0f, 1.483f, 1.800f, 2.546f, 2.630f, 3.897f},   /* 808: its six squares */
    {1.0f, 2.756f, 5.404f, 1.594f, 3.152f, 4.330f},   /* BELL: a bar's modes */
    {1.0f, 1.059f, 1.414f, 1.498f, 2.020f, 2.121f}};  /* CLANG: close pairs, beating */

static float ph_decay(uint32_t inst, uint32_t v)
{
    float d = u7(v);
    return slot_role[inst] == R_CH ? rexp(0.02f, 0.6f, d) : rexp(0.1f, 2.5f, d);
}
static float ph_attack(uint32_t v) { float a = u7(v); return 0.3f * a * a; }

static void pk_hat_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p], idx = algo_index(pv[P_ALGO]), a = idx / 3u;
    if (p == 0) {
        o->kind = K_HZ;
        o->val = a == PH_NOISE && idx % 3u == 1u ? rexp(100.0f, 2000.0f, u7(v)) :
                 a == PH_NOISE ? rexp(1000.0f, 14000.0f, u7(v)) : 205.3f * rexp(0.5f, 4.0f, u7(v));
    } else if (p == 1) {
        o->name = a == PH_NOISE ? "TONE" : a == PH_METAL ? "COLOR" : "START";
        if (a == PH_METAL) { o->kind = K_HZ; o->val = rexp(3000.0f, 14000.0f, u7(v)); }
    }
    else if (p == 2) { o->kind = K_TIME; o->val = ph_attack(v); }
    else if (p == P_ALGO) { o->kind = K_ALGO; o->val = (float)idx; o->text = PK_HAT_ALGO[idx]; }
    else if (p == 4) { o->kind = K_TIME; o->val = ph_decay(inst, v); }
    else if (p == 5) { o->kind = K_TIME; o->val = 0.2f * u7(v); }
    else if (p == 7) { o->kind = K_ONOFF; o->val = v >= 64u ? 1.0f : 0.0f; }
}

static void pk_hat_decode(uint32_t i, ctl_t *cc)
{
    pk_hat_ctl_t *c = ENG_CTL(pk_hat_ctl_t, cc);
    uint32_t idx = algo_index(PV(P_ALGO));
    float fc;
    c->algo = (int)(idx / 3u);
    c->mode = (int)(idx % 3u);
    c->p1 = PF(1);
    c->att_s = ph_attack(PV(2));
    c->decay_s = ph_decay(i, PV(4));
    c->hold_s = 0.2f * PF(5);
    c->k_shape = 1.0f + 2.0f * PF(6);
    cc->choke = PV(7) >= 64u ? 1.0f : 0.0f;
    c->start_s = 0.0f;
    if (c->algo == PH_NOISE) {
        c->tune = c->mode == 1 ? rexp(100.0f, 2000.0f, PF(0)) : rexp(1000.0f, 14000.0f, PF(0));
        fc = c->mode == 2 ? c->tune * 0.5f : c->tune;
        c->k = c->mode == 2 ? 0.25f : 1.2f;
        c->hp_k = pk_k1(c->mode == 1 ? 60.0f : 300.0f);
    } else if (c->algo == PH_METAL) {
        c->tune = rexp(0.5f, 4.0f, PF(0));
        fc = rexp(3000.0f, 14000.0f, c->p1);
        c->k = 1.0f;
        c->hp_k = pk_k1(2000.0f);
    } else {
        c->tune = rexp(0.5f, 4.0f, PF(0));
        fc = c->mode == 2 ? 7300.0f : 9000.0f;
        c->k = c->mode == 2 ? 0.3f : 1.4f;
        c->hp_k = pk_k1(6000.0f);
        c->start_s = c->p1 * 0.5f * c->decay_s;
    }
    svf_coef(fc, c->k, &c->a1, &c->a2, &c->a3);
}

static float pk_hat_freq(uint32_t i, const ctl_t *cc)
{
    const pk_hat_ctl_t *c = ENG_CTL(const pk_hat_ctl_t, cc);
    (void)i;
    return c->algo == PH_NOISE ? (c->mode == 1 ? c->tune : 1.0f) : 205.3f * c->tune;
}

PLAT_RAM_CODE __attribute__((flatten)) static void pk_hat_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const pk_hat_ctl_t *c = ENG_CTL(const pk_hat_ctl_t, cc);
    float t1 = (float)(v->t + CB) / SR + c->start_s, lvl = v->vel * (0.3f + 0.7f * v->vel), e1, de, e = v->amp;
    float inc[6], b1 = 0.0f, b2 = 0.0f, b3 = 0.0f, r1 = 0.0f, r2 = 0.0f, r3 = 0.0f;
    uint32_t k, j;
    float th = t1 - c->att_s;          /* (HOLD: the top kept a while after the attack) */
    e1 = th > 0.0f && th < c->hold_s ? 1.0f :
         pk_env(th > c->hold_s ? t1 - c->hold_s : t1, c->att_s, c->decay_s, c->k_shape);
    e1 *= lvl;
    if (v->t == 0u && c->start_s > 0.0f)
        e = e1;                        /* (START: no rise from nothing) */
    de = (e1 - e) * (1.0f / CB);
    if (c->algo != PH_NOISE)
        for (j = 0; j < 6u; j++)
            inc[j] = v->f_cur * PH_RATIO[c->algo == PH_METAL ? c->mode : c->mode == 1 ? 0 : 2][j] / SR;
    if (c->algo == PH_NOISE && c->mode == 2) {   /* ROOM: two wide resonances, the second 1.6x up, drifting
                                                 * slowly apart and back (a wander, per block) */
        float drift;
        v->ph[5] += 0.0004f;
        v->ph[5] -= (float)(int)v->ph[5];
        drift = 1.0f + 0.03f * fm_sin_turns(v->ph[5]);
        svf_coef(c->tune * 0.5f * drift, 0.5f, &b1, &b2, &b3);
        svf_coef(c->tune * 0.8f / drift, 0.5f, &r1, &r2, &r3);
    }
    for (k = 0; k < CB; k++) {
        float y, n = noise(v), bp, lp;
        if (c->algo == PH_NOISE) {
            if (c->mode == 1) {        /* PULSE: the stack's tone */
                float dt = v->f_cur / SR;
                v->ph[0] += dt;
                v->ph[0] -= (float)(int)v->ph[0];
                y = pk_sawsq(v->ph[0], dt, c->p1) * 0.6f;
                y -= pk_lp1(&v->z3, y, c->hp_k);
            } else if (c->mode == 2) { /* ROOM */
                lp = svf(n, &v->z1, &v->z2, b1, b2, b3, &bp);
                y = bp * 0.9f;
                (void)svf(n, &v->s[0], &v->s[1], r1, r2, r3, &bp);
                y += bp * 0.7f;
                (void)lp;
            } else {                   /* WHITE: tilted, dark (TONE left) to bright (right) */
                lp = svf(n, &v->z1, &v->z2, c->a1, c->a2, c->a3, &bp);
                y = c->p1 < 0.5f ? lp + (bp - lp) * c->p1 * 2.0f : bp + (n - lp - bp - bp) * (c->p1 - 0.5f) * 2.0f;
                y -= pk_lp1(&v->z3, y, c->hp_k);
            }
        } else {                       /* METAL, BRIGHT: the squares */
            float sq = 0.0f;
            for (j = 0; j < 6u; j++) {
                v->ph[j] += inc[j];
                v->ph[j] -= (float)(int)v->ph[j];
                sq += v->ph[j] < 0.5f ? 1.0f : -1.0f;
            }
            sq *= 1.0f / 6.0f;
            if (c->algo == PH_BRIGHT)
                sq = c->mode == 0 ? 0.6f * sq + 0.4f * n : c->mode == 1 ? 0.9f * sq + 0.1f * n : 0.75f * sq + 0.25f * n;
            (void)svf(sq, &v->z1, &v->z2, c->a1, c->a2, c->a3, &bp);
            y = bp - pk_lp1(&v->z3, bp, c->hp_k);
            y *= c->algo == PH_BRIGHT ? 9.0f : 2.2f;   /* (BRIGHT: most of it is under its 6 kHz) */
        }
        buf[k] += y * e * v->fade;
        e += de;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    v->amp = e1;
    if (v->fade <= 0.0f || (t1 > c->att_s + c->hold_s + 0.01f && e1 < 0.0003f))
        v->on = 0;
}

static float pk_hat_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float at = ph_attack(pv[2]), ho = 0.2f * u7(pv[5]), d = ph_decay(inst, pv[4]);
    (void)pitch;
    *span = at + ho + d * 1.2f;
    if (t > at && t < at + ho)
        return 1.0f;
    return pk_env(t > at + ho ? t - ho : t, at, d, 1.0f + 2.0f * u7(pv[6]));
}

#define LOOK_PK_HAT ENG_METAL
ENGINE_DEF ENGINE_PK_HAT = {
    "PK HAT", LOOK_PK_HAT, ENGF_ALGO, P_DRIVE,
    {"TUNE", "TONE", "ATTACK", "ALGO", "DECAY", "HOLD", "CURVE", "CHOKE", "FILTER", "RESO", "DRIVE", "CHORUS"},
    pk_hat_pinfo, pk_hat_decode, pk_hat_freq, 0, pk_hat_block, pk_hat_shape,
    {"NOISE", "METAL", "BRIGHT"},
    {"WHITE", "PULSE", "ROOM", "808", "BELL", "CLANG", "AIRY", "SHIMMER", "RING"},
};
