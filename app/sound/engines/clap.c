/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* CLAP: band-passed noise in bursts (the hands, a little loose), then the room's tail in CURVE's shape
 * (docs/design/block-2-engines.md 2.2). */

typedef struct {
    float bp1, bp2, bp3;               /* TONE: a band-pass */
    float hands, spread, room, snap_k, curve_k, att_n, decay_s;
} clap_ctl_t;
ENG_CTL_FITS(clap_ctl_t);

/* CURVE: the room's tail as exp(-6.9 x^k): k under 1 a long soft tail, over 1 held then cut (gated) */
static float clap_curve(uint32_t v) { return 0.4f + 3.6f * u7(v) * u7(v); }

static void clap_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p];
    (void)inst;
    if (p == 0) { o->kind = K_HZ; o->val = rexp(600.0f, 3000.0f, u7(v)); }
    else if (p == 1) { o->kind = K_NUM; o->val = (float)(1u + v * 5u / 127u); }
    else if (p == 2) { o->kind = K_TIME; o->val = 0.004f + 0.022f * u7(v); }
    else if (p == 4) { o->kind = K_TIME; o->val = rexp(0.05f, 0.8f, u7(v)); }
    else if (p == 5) { o->kind = K_TIME; o->val = 0.010f * (1.0f - 0.85f * u7(v)); }
    else if (p == 7) { o->kind = K_TIME; o->val = 0.01f * u7(v); }
}

static void clap_decode(uint32_t i, ctl_t *cc)
{
    clap_ctl_t *c = ENG_CTL(clap_ctl_t, cc);
    svf_coef(rexp(600.0f, 3000.0f, PF(0)), 1.2f, &c->bp1, &c->bp2, &c->bp3);
    c->hands = (float)(1u + PV(1) * 5u / 127u);
    c->spread = (0.004f + 0.022f * PF(2)) * SR;
    c->room = 0.6f * PF(3);
    c->decay_s = rexp(0.05f, 0.8f, PF(4));
    c->snap_k = fm_expf(-1.0f / (0.010f * (1.0f - 0.85f * PF(5)) * SR / 2.3f));
    c->curve_k = clap_curve(PV(6));
    c->att_n = 0.01f * PF(7) * SR;
}

static void clap_start(voice_t *v, const ctl_t *cc)
{
    const clap_ctl_t *c = ENG_CTL(const clap_ctl_t, cc);
    uint32_t k;
    for (k = 0; k < 6u; k++) {         /* the hands: when each starts, a little loose (as hands are) */
        v->burst[k] = 0.0f;
        v->jit[k] = (float)k * c->spread * (1.0f + 0.15f * noise(v));
    }
    v->tail = 0.0f;
}

PLAT_RAM_CODE __attribute__((flatten)) static void clap_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const clap_ctl_t *c = ENG_CTL(const clap_ctl_t, cc);
    uint32_t k, h, hands = (uint32_t)c->hands;
    float lvl = v->vel * (0.3f + 0.7f * v->vel), last = v->jit[hands - 1u], bp;
    for (k = 0; k < CB; k++) {
        float t = (float)(v->t + k), env = 0.0f, n = noise(v), y;
        for (h = 0; h < hands; h++) {
            if (t >= v->jit[h] && t < v->jit[h] + 1.0f)
                v->burst[h] = 1.0f;
            env += v->burst[h];
            v->burst[h] *= c->snap_k;
        }
        if (t >= last) {               /* the room: its tail in CURVE's shape */
            float x = (t - last) / (c->decay_s * SR);
            if ((k & 15u) == 0u)       /* (the shape every 16 samples, straight between) */
                v->tail = x < 1.6f ? c->room * fm_expf(-6.9f * fm_powf(x, c->curve_k)) : 0.0f;
            env += v->tail;
        }
        if (c->att_n > 1.0f && t < c->att_n)
            env *= t / c->att_n;
        (void)svf(n, &v->z1, &v->z2, c->bp1, c->bp2, c->bp3, &bp);
        y = bp * 2.2f * env * lvl;
        buf[k] += y * v->fade;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    if (v->fade <= 0.0f || ((float)v->t > last + c->decay_s * 1.6f * SR && v->burst[hands - 1u] < 0.001f))
        v->on = 0;
}

static float clap_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float sp = 0.004f + 0.022f * u7(pv[2]), sn = 0.010f * (1.0f - 0.85f * u7(pv[5])), d, a;
    uint32_t h = 1u + pv[1] * 5u / 127u, j;
    (void)inst;
    (void)pitch;
    d = rexp(0.05f, 0.8f, u7(pv[4]));
    *span = sp * (float)h + d;
    a = 0.0f;
    for (j = 0; j < h; j++)
        if (t >= sp * (float)j)
            a += fm_expf(-(t - sp * (float)j) / (sn / 2.3f));
    if (t >= sp * (float)(h - 1u)) {
        float x = (t - sp * (float)(h - 1u)) / d;
        a += x < 1.6f ? 0.6f * u7(pv[3]) * fm_expf(-6.9f * fm_powf(x, clap_curve(pv[6]))) : 0.0f;
    }
    return fm_minf(a, 1.0f);
}

#define LOOK_CLAP ENG_CLAP
ENGINE_DEF ENGINE_CLAP = {
    "CLAP", ENG_CLAP, 0, P_DRIVE,
    {"TONE", "HANDS", "SPREAD", "ROOM", "DECAY", "SNAP", "CURVE", "ATTACK", "FILTER", "RESO", "DRIVE", "CHORUS"},
    clap_pinfo, clap_decode, 0, clap_start, clap_block, clap_shape,
};
