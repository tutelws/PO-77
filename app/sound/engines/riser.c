/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* RISER: two saws (or noise) climbing from START to END over LENGTH steps through an opening filter, then a tail
 * (docs/design/block-2-engines.md 2.6). */

typedef struct {
    float src, f_start, f_end, sweep, len_s, curve, tail_s, att;
} riser_ctl_t;
ENG_CTL_FITS(riser_ctl_t);

static uint32_t riser_steps(uint32_t v) { return 1u + (v * 15u + 63u) / 127u; }

static void riser_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p];
    (void)inst;
    if (p == 1 || p == 2) { o->kind = K_HZ; o->val = rexp(50.0f, 2000.0f, u7(v)); }
    else if (p == 4) { o->kind = K_STEPS; o->val = (float)riser_steps(v); }
    else if (p == 6) { o->kind = K_TIME; o->val = 0.02f + 2.0f * u7(v) * u7(v); }
}

static void riser_decode(uint32_t i, ctl_t *cc)
{
    riser_ctl_t *c = ENG_CTL(riser_ctl_t, cc);
    c->src = PF(0);
    c->f_start = rexp(50.0f, 2000.0f, PF(1));
    c->f_end = rexp(50.0f, 2000.0f, PF(2));
    c->sweep = PF(3);
    c->len_s = (float)riser_steps(PV(4)) * step_s();
    c->curve = 0.5f + 3.0f * PF(5);
    c->tail_s = 0.02f + 2.0f * PF(6) * PF(6);
    c->att = PF(7);
}

static void riser_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const riser_ctl_t *c = ENG_CTL(const riser_ctl_t, cc);
    float t1 = (float)(v->t + CB) / SR, x = t1 / c->len_s, lvl, hz, cut, a1, a2, a3, bp, e1, de, e = v->amp;
    uint32_t k;
    if (x < 1.0f) {
        float pr = fm_powf(x, c->curve);
        e1 = c->att + (1.0f - c->att) * pr;
        hz = c->f_start * fm_powf(c->f_end / c->f_start, pr);
        cut = 200.0f * (1.0f + c->sweep * 60.0f * pr * pr);
    } else {
        e1 = fm_expf(-6.9f * (t1 - c->len_s) / c->tail_s);
        hz = c->f_end;
        cut = 200.0f * (1.0f + c->sweep * 60.0f);
    }
    lvl = v->vel * (0.4f + 0.6f * v->vel);
    svf_coef(cut, 1.2f, &a1, &a2, &a3);
    de = (e1 - e) * (1.0f / CB);
    for (k = 0; k < CB; k++) {
        float saw, y, n = noise(v);
        v->ph[0] += hz / SR;
        v->ph[0] -= (float)(int)v->ph[0];
        v->ph[1] += hz * 1.007f / SR;  /* two saws, a little apart */
        v->ph[1] -= (float)(int)v->ph[1];
        saw = (v->ph[0] + v->ph[1]) - 1.0f;
        y = saw * (1.0f - c->src) + n * c->src;
        y = svf(y, &v->z1, &v->z2, a1, a2, a3, &bp);
        buf[k] += y * e * lvl * 0.8f * v->fade;
        e += de;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    v->amp = e1;
    if (v->fade <= 0.0f || (x >= 1.0f && e1 < 0.001f))
        v->on = 0;
}

static float riser_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float len = (float)riser_steps(pv[4]) * step_s(), tl = 0.02f + 2.0f * u7(pv[6]) * u7(pv[6]);
    float cv = 0.5f + 3.0f * u7(pv[5]), at = u7(pv[7]);
    (void)inst;
    *span = len + tl;
    if (t < len) {
        float pr = fm_powf(t / len, cv);
        *pitch = pr;
        return at + (1.0f - at) * pr;
    }
    *pitch = 1.0f;
    return fm_expf(-6.9f * (t - len) / tl);
}

#define LOOK_RISER ENG_RISER
ENGINE_DEF ENGINE_RISER = {
    "RISER", ENG_RISER, 0, P_DRIVE,
    {"SOURCE", "START", "END", "SWEEP", "LENGTH", "CURVE", "TAIL", "ATTACK", "FILTER", "RESO", "DRIVE", "CHORUS"},
    riser_pinfo, riser_decode, 0, 0, riser_block, riser_shape,
};
