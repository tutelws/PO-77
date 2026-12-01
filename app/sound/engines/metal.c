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

/* the per-sample part: from RAM (PLAT_RAM_CODE), out of the way of the XIP cache's misses: on the FM-1 the CYMBAL and
 * LO-FI cost most of the CPU here otherwise (0.42.5, seen on the device: 39 % muted, 98 % playing). It calls
 * nothing (the ring's sine written out) */
typedef struct {
    float inc[6], n_mix, e, de, lvl, ring_inc, ring, bits_q, bp1, bp2, bp3;
    uint32_t rate;
    int trash;
} metal_run_t;

static inline __attribute__((always_inline)) float metal_sin(float ph)   /* fm_sin_turns, inline for RAM code */
{
    float x = ph - (float)(int32_t)(ph + 0.5f);   /* (ph >= 0: [-0.5, 0.5), as fm_sin_turns) */
    return fm_sin_pi(x * FM_TWO_PI);
}

PLAT_RAM_CODE static void metal_run(voice_t *v, const metal_run_t *r, float *buf)
{
    float ph[6], z1 = v->z1, z2 = v->z2, z3 = v->z3, fade = v->fade, fs = v->fade_step, e = r->e, hold = v->hold;
    float ping = v->ping_ph;
    uint32_t k, j, rnd = v->rnd, cnt = v->cnt;
    for (j = 0; j < 6u; j++)
        ph[j] = v->ph[j];
    for (k = 0; k < CB; k++) {
        float sq = 0.0f, y, n, v3, v1, v2, bp;
        rnd = rnd * 1664525u + 1013904223u;    /* (noise(), inline) */
        n = (float)(int32_t)rnd * (1.0f / 2147483648.0f);
        for (j = 0; j < 6u; j++) {
            ph[j] += r->inc[j];        /* (inc < 1: one subtraction wraps it) */
            if (ph[j] >= 1.0f)
                ph[j] -= 1.0f;
            sq += ph[j] < 0.5f ? 1.0f : -1.0f;
        }
        y = sq * (1.0f / 6.0f) * (1.0f - r->n_mix) + n * r->n_mix;
        v3 = y - z2;                   /* (svf(), inline: COLOR's band-pass) */
        v1 = r->bp1 * z1 + r->bp2 * v3;
        v2 = z2 + r->bp2 * z1 + r->bp3 * v3;
        z1 = 2.0f * v1 - z1;
        z2 = 2.0f * v2 - z2;
        bp = v1;
        y = bp - z3;                   /* and a high-pass under it */
        z3 += 0.08f * (bp - z3);
        if (r->trash) {
            if (++cnt >= r->rate) {    /* the rate: a sample held for so many */
                cnt = 0;
                hold = (float)(int)(y * r->bits_q) / r->bits_q;
            }
            y = hold;
            if (r->ring > 0.0f) {      /* (RING off: no sine) */
                ping += r->ring_inc;
                if (ping >= 1.0f)
                    ping -= 1.0f;
                y *= 1.0f - r->ring + r->ring * metal_sin(ping);
            }
        }
        buf[k] += y * 2.5f * e * r->lvl * fade;
        e += r->de;
        fade -= fs;
        if (fade < 0.0f)
            fade = 0.0f;
    }
    for (j = 0; j < 6u; j++)
        v->ph[j] = ph[j];
    v->z1 = z1;
    v->z2 = z2;
    v->z3 = z3;
    v->fade = fade;
    v->hold = hold;
    v->ping_ph = ping;
    v->rnd = rnd;
    v->cnt = cnt;
}

static void metal_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const metal_ctl_t *c = ENG_CTL(const metal_ctl_t, cc);
    float t1 = (float)(v->t + CB) / SR, e1, pitch = 1.0f;
    metal_run_t r;
    uint32_t j;
    int trash = c->trash;
    r.e = v->amp;
    r.lvl = v->vel * (0.3f + 0.7f * v->vel);
    r.n_mix = c->noise;
    r.ring_inc = 0.0f;
    e1 = metal_env(v, c, t1);
    if (trash) {
        pitch = v->chaos_f * fm_exp2f(-c->drop * 3.0f * (1.0f - fm_expf(-t1 / 0.2f)));
        if (v->alt)
            r.n_mix = 0.9f;
        if (c->stutter > 0.0f && t1 > 0.03f) {   /* chopped into a stutter */
            float period = 0.09f * (1.0f - c->stutter) + 0.012f;
            if (((uint32_t)(t1 / period)) & 1u)
                e1 = 0.0f;
        }
        if (c->gate_s > 0.0f && t1 > c->gate_s)
            e1 = 0.0f;
        r.ring_inc = v->chaos_r / SR;
    }
    r.de = (e1 - r.e) * (1.0f / CB);
    for (j = 0; j < 6u; j++)           /* METAL spreads the ratios apart, toward a bell */
        r.inc[j] = METAL_HZ[j] * c->scale * pitch * (1.0f + c->metal * 0.5f * (float)j / 5.0f * (float)j / 5.0f) / SR;
    r.trash = trash;
    r.ring = trash ? c->ring : 0.0f;
    r.bits_q = c->bits_q;
    r.rate = trash ? (uint32_t)c->rate_n : 1u;
    r.bp1 = c->bp1;
    r.bp2 = c->bp2;
    r.bp3 = c->bp3;
    PLAT_FAR(metal_run)(v, &r, buf);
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
