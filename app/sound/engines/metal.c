/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* METAL (C.HAT, O.HAT, CYMBAL) and TRASH (LO-FI): the 808's six squares, spread toward a bell, with noise, through a
 * band-pass and a high-pass. TRASH crushes them, rings them, drops their pitch, stutters and gates them
 * (docs/design/block-2-engines.md 2.4, 2.5). */

typedef struct {
    int trash;
    float scale, metal, noise, decay_s, att_n, hold_n;
    float bp1, bp2, bp3;               /* COLOR: a band-pass */
    float bits_q, rate_n, chaos, drop, stutter, gate_s, ring;   /* TRASH */
} metal_ctl_t;
ENG_CTL_FITS(metal_ctl_t);

static const float METAL_HZ[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};   /* the 808's six squares */

/* METAL's decay: its range by the slot it plays in */
static float metal_decay(uint32_t inst, uint32_t v)
{
    float d = u7(v);
    return slot_role[inst] == R_CH ? rexp(0.02f, 0.5f, d) : slot_role[inst] == R_OH ? rexp(0.1f, 2.0f, d) : rexp(0.3f, 4.8f, d);
}

static void metal_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p];
    if (p == 0) { o->kind = K_HZ; o->val = 205.3f * rexp(0.5f, 2.0f, u7(v)); }
    else if (p == 2) { o->kind = K_HZ; o->val = rexp(3000.0f, 12000.0f, u7(v)); }
    else if (p == 4) { o->kind = K_TIME; o->val = metal_decay(inst, v); }
    else if (p == 5) { o->kind = K_TIME; o->val = 0.02f * u7(v); }
    else if (p == 6) { o->kind = K_TIME; o->val = 0.2f * u7(v); }
    else if (p == 7) { o->kind = K_ONOFF; o->val = v >= 64u ? 1.0f : 0.0f; }
}

static void trash_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p];
    (void)inst;
    if (p == 0) { o->kind = K_HZ; o->val = 205.3f * rexp(0.5f, 2.0f, u7(v)); }
    else if (p == 1) { o->kind = K_BITS; o->val = (float)(16 - (int)(14.0f * u7(v) + 0.5f)); }
    else if (p == 2) { o->kind = K_X; o->val = (float)(1 + (int)(31.0f * u7(v) * u7(v))); }
    else if (p == 4) { o->kind = K_TIME; o->val = rexp(0.05f, 3.0f, u7(v)); }
    else if (p == 7) { o->kind = v ? K_TIME : K_ONOFF; o->val = v ? 0.02f + 2.0f * (1.0f - u7(v)) : 0.0f; }
}

static void metal_decode(uint32_t i, ctl_t *cc)
{
    metal_ctl_t *c = ENG_CTL(metal_ctl_t, cc);
    c->trash = 0;
    c->scale = rexp(0.5f, 2.0f, PF(0));
    c->metal = PF(1);
    svf_coef(rexp(3000.0f, 12000.0f, PF(2)), 1.0f, &c->bp1, &c->bp2, &c->bp3);
    c->noise = PF(3);
    c->decay_s = metal_decay(i, PV(4));
    c->att_n = 0.02f * PF(5) * SR;
    c->hold_n = 0.2f * PF(6) * SR;
    cc->choke = PV(7) >= 64u ? 1.0f : 0.0f;
}

static void trash_decode(uint32_t i, ctl_t *cc)
{
    metal_ctl_t *c = ENG_CTL(metal_ctl_t, cc);
    c->trash = 1;
    c->scale = rexp(0.5f, 2.0f, PF(0));
    c->metal = 0.5f;
    svf_coef(6000.0f, 1.2f, &c->bp1, &c->bp2, &c->bp3);
    c->noise = 0.3f;
    c->bits_q = fm_exp2f(16.0f - 14.0f * PF(1)) * 0.5f;
    c->rate_n = 1.0f + 31.0f * PF(2) * PF(2);
    c->chaos = PF(3);
    c->decay_s = rexp(0.05f, 3.0f, PF(4));
    c->drop = PF(5);
    c->stutter = PF(6);
    c->gate_s = PV(7) ? 0.02f + 2.0f * (1.0f - PF(7)) : 0.0f;
    c->ring = PF(P_DRIVE);
    c->att_n = 0.0f;
    c->hold_n = 0.0f;
}

static void trash_start(voice_t *v, const ctl_t *cc)
{
    const metal_ctl_t *c = ENG_CTL(const metal_ctl_t, cc);
    v->chaos_f = 1.0f + c->chaos * (noise(v) * 0.6f);   /* chaos: every hit a little (or a lot) different */
    v->chaos_r = 300.0f + 2000.0f * c->chaos * (0.5f + 0.5f * noise(v));
    v->alt = noise(v) < c->chaos * 0.6f - 0.3f;
}

static float metal_env(const voice_t *v, const metal_ctl_t *c, float t)
{
    float n = t * SR, x;
    if (c->att_n > 1.0f && n < c->att_n)
        return n / c->att_n;
    n -= c->att_n;
    if (n < c->hold_n)
        return 1.0f;
    x = (n - c->hold_n) / SR / c->decay_s;
    (void)v;
    return x > 1.6f ? 0.0f : fm_expf(-6.9f * x);
}

static void metal_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const metal_ctl_t *c = ENG_CTL(const metal_ctl_t, cc);
    float t1 = (float)(v->t + CB) / SR, e1, de, e = v->amp, lvl = v->vel * (0.3f + 0.7f * v->vel), inc[6], bp, pitch = 1.0f;
    float n_mix = c->noise, ring_inc = 0.0f;
    uint32_t k, j;
    int trash = c->trash;
    e1 = metal_env(v, c, t1);
    if (trash) {
        pitch = v->chaos_f * fm_exp2f(-c->drop * 3.0f * (1.0f - fm_expf(-t1 / 0.2f)));
        if (v->alt)
            n_mix = 0.9f;
        if (c->stutter > 0.0f && t1 > 0.03f) {   /* chopped into a stutter */
            float period = 0.09f * (1.0f - c->stutter) + 0.012f;
            if (((uint32_t)(t1 / period)) & 1u)
                e1 = 0.0f;
        }
        if (c->gate_s > 0.0f && t1 > c->gate_s)
            e1 = 0.0f;
        ring_inc = v->chaos_r / SR;
    }
    de = (e1 - e) * (1.0f / CB);
    for (j = 0; j < 6u; j++)           /* METAL spreads the ratios apart, toward a bell */
        inc[j] = METAL_HZ[j] * c->scale * pitch * (1.0f + c->metal * 0.5f * (float)j / 5.0f * (float)j / 5.0f) / SR;
    for (k = 0; k < CB; k++) {
        float sq = 0.0f, y, n = noise(v);
        for (j = 0; j < 6u; j++) {
            v->ph[j] += inc[j];        /* (inc < 1: one subtraction wraps it, no conversion) */
            if (v->ph[j] >= 1.0f)
                v->ph[j] -= 1.0f;
            sq += v->ph[j] < 0.5f ? 1.0f : -1.0f;
        }
        y = sq * (1.0f / 6.0f) * (1.0f - n_mix) + n * n_mix;
        (void)svf(y, &v->z1, &v->z2, c->bp1, c->bp2, c->bp3, &bp);
        y = bp - v->z3;                /* and a high-pass under it */
        v->z3 += 0.08f * (bp - v->z3);
        if (trash) {
            if (++v->cnt >= (uint32_t)c->rate_n) {   /* the rate: a sample held for so many */
                v->cnt = 0;
                v->hold = (float)(int)(y * c->bits_q) / c->bits_q;
            }
            y = v->hold;
            if (c->ring > 0.0f) {      /* (RING off: no sine) */
                v->ping_ph += ring_inc;
                if (v->ping_ph >= 1.0f)
                    v->ping_ph -= 1.0f;
                y *= 1.0f - c->ring + c->ring * fm_sin_turns(v->ping_ph);
            }
        }
        buf[k] += y * 2.5f * e * lvl * v->fade;
        e += de;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    v->amp = e1;
    if (v->fade <= 0.0f || ((float)v->t > c->att_n + c->hold_n + c->decay_s * 1.6f * SR) ||
        (trash && c->gate_s > 0.0f && t1 > c->gate_s))
        v->on = 0;
}

static float metal_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float at = 0.02f * u7(pv[5]), ho = 0.2f * u7(pv[6]), d;
    (void)pitch;
    d = metal_decay(inst, pv[4]);
    *span = at + ho + d * 1.2f;
    if (t < at)
        return t / at;
    if (t < at + ho)
        return 1.0f;
    return fm_expf(-6.9f * (t - at - ho) / d);
}

static float trash_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float d = rexp(0.05f, 3.0f, u7(pv[4])), a;
    (void)inst;
    *span = d * 1.2f;
    *pitch = u7(pv[5]) * (1.0f - fm_expf(-t / 0.2f));
    a = fm_expf(-6.9f * t / d);
    if (pv[6] && t > 0.03f) {
        float period = 0.09f * (1.0f - u7(pv[6])) + 0.012f;
        if (((uint32_t)(t / period)) & 1u)
            a = 0.0f;
    }
    if (pv[7] && t > 0.02f + 2.0f * (1.0f - u7(pv[7])))
        a = 0.0f;
    return a;
}

#define LOOK_METAL ENG_METAL
ENGINE_DEF ENGINE_METAL = {
    "METAL", ENG_METAL, 0, P_DRIVE,
    {"TUNE", "METAL", "COLOR", "NOISE", "DECAY", "ATTACK", "HOLD", "CHOKE", "FILTER", "RESO", "DRIVE", "CHORUS"},
    metal_pinfo, metal_decode, 0, 0, metal_block, metal_shape,
};

#define LOOK_TRASH ENG_TRASH
ENGINE_DEF ENGINE_TRASH = {   /* (its DRIVE's place is RING: no chain drive) */
    "TRASH", ENG_TRASH, 0, NO_PARAM,
    {"TUNE", "BITS", "RATE", "CHAOS", "DECAY", "DROP", "STUTTER", "GATE", "FILTER", "RESO", "RING", "CHORUS"},
    trash_pinfo, trash_decode, 0, trash_start, metal_block, trash_shape,
};
