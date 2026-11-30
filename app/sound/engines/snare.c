/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* SNARE: two sines with a pitch drop (the head), high-passed noise (the wires), each with its own decay
 * (docs/design/block-2-engines.md 2.3). */

typedef struct {
    float f0, ratio, body_mix, noise_mix, hp_a, bdec, ndec, pamt_oct, ptime_s;
} snare_ctl_t;
ENG_CTL_FITS(snare_ctl_t);

static void snare_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p];
    (void)inst;
    if (p == 0) { o->kind = K_HZ; o->val = rexp(120.0f, 300.0f, u7(v)); }
    else if (p == 3) { o->kind = K_HZ; o->val = rexp(400.0f, 8000.0f, u7(v)); }
    else if (p == 4) { o->kind = K_TIME; o->val = rexp(0.04f, 0.6f, u7(v)); }
    else if (p == 5) { o->kind = K_TIME; o->val = rexp(0.05f, 0.9f, u7(v)); }
    else if (p == 7) { o->kind = K_TIME; o->val = rexp(0.002f, 0.08f, u7(v)); }
}

static void snare_decode(uint32_t i, ctl_t *cc)
{
    snare_ctl_t *c = ENG_CTL(snare_ctl_t, cc);
    c->f0 = rexp(120.0f, 300.0f, PF(0));
    c->ratio = 1.5f + 0.8f * PF(1);
    c->body_mix = 0.3f + 0.5f * PF(1);
    c->noise_mix = PF(2);
    c->hp_a = 1.0f / (1.0f + TWO_PI * rexp(400.0f, 8000.0f, PF(3)) / SR);
    c->bdec = rexp(0.04f, 0.6f, PF(4));
    c->ndec = rexp(0.05f, 0.9f, PF(5));
    c->pamt_oct = PF(6);
    c->ptime_s = rexp(0.002f, 0.08f, PF(7));
}

static float snare_freq(uint32_t i, const ctl_t *cc)
{
    (void)i;
    return ENG_CTL(const snare_ctl_t, cc)->f0;
}

static void snare_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const snare_ctl_t *c = ENG_CTL(const snare_ctl_t, cc);
    float t1 = (float)(v->t + CB) / SR, ab1, an1, hz1, lvl = v->vel * (0.3f + 0.7f * v->vel);
    float dab, dan, dhz, ab = v->amp, an = v->amp2, hz = v->hz, bright = 0.5f + 0.5f * v->vel;
    uint32_t k;
    ab1 = fm_expf(-6.9f * t1 / c->bdec);
    an1 = fm_expf(-6.9f * t1 / c->ndec);
    hz1 = v->f_cur * fm_exp2f(c->pamt_oct * (0.6f + 0.4f * v->vel) * fm_expf(-t1 / c->ptime_s));
    dab = (ab1 - ab) * (1.0f / CB);
    dan = (an1 - an) * (1.0f / CB);
    dhz = (hz1 - hz) * (1.0f / CB);
    for (k = 0; k < CB; k++) {
        float n = noise(v), hp, body, y, a = (v->t + k) < 13u ? (float)(v->t + k) * (1.0f / 13.0f) : 1.0f;
        v->ph[0] += hz / SR;
        v->ph[0] -= (float)(int)v->ph[0];
        v->ph[1] += hz * c->ratio / SR;
        v->ph[1] -= (float)(int)v->ph[1];
        body = fm_sin_turns(v->ph[0]) + c->body_mix * fm_sin_turns(v->ph[1]);
        hp = c->hp_a * (v->z1 + n - v->noise_prev);   /* the wires: high-passed noise */
        v->z1 = hp;
        v->noise_prev = n;
        v->z2 += 0.55f * (hp - v->z2);                /* a gentle top cut */
        y = body * ab * (1.0f - 0.5f * c->noise_mix) * 0.7f + v->z2 * an * c->noise_mix * (0.8f + 0.6f * bright);
        buf[k] += y * lvl * a * v->fade;
        ab += dab;
        an += dan;
        hz += dhz;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    v->amp = ab1;
    v->amp2 = an1;
    v->hz = hz1;
    if (v->fade <= 0.0f || (ab1 < 0.001f && an1 < 0.001f))
        v->on = 0;
}

static float snare_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float bd = rexp(0.04f, 0.6f, u7(pv[4])), nd = rexp(0.05f, 0.9f, u7(pv[5]));
    (void)inst;
    *span = fm_maxf(bd, nd) * 1.2f;
    *pitch = u7(pv[6]) * fm_expf(-t / rexp(0.002f, 0.08f, u7(pv[7])));
    return fm_maxf(fm_expf(-6.9f * t / bd), u7(pv[2]) * fm_expf(-6.9f * t / nd));
}

#define LOOK_SNARE ENG_SNARE
ENGINE_DEF ENGINE_SNARE = {
    "SNARE", ENG_SNARE, 0, P_DRIVE,
    {"TUNE", "BODY", "NOISE", "SNAPPY", "B.DECAY", "N.DECAY", "PITCH", "P.TIME", "FILTER", "RESO", "DRIVE", "CHORUS"},
    snare_pinfo, snare_decode, snare_freq, 0, snare_block, snare_shape,
};
