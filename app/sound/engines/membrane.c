/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* MEMBRANE: KICK, TOM, 808 (the MODEL knob): a sine with a pitch envelope, folded by BODY, a click before it that
 * morphs impulse -> noise -> FM ping (docs/design/block-2-engines.md 2.1). */

typedef struct {
    int model;
    float decay_s, k_shape, pamt_oct, ptime_s;
    float click, w_imp, w_noise, w_ping, body;
} membrane_ctl_t;
ENG_CTL_FITS(membrane_ctl_t);

int model_of(uint32_t v) { return v / 43u > 2u ? 2 : (int)(v / 43u); }

static float m_freq(int model, uint32_t tune)
{
    float t = u7(tune);
    if (model == MODEL_TOM)
        return rexp(60.0f, 400.0f, t);
    if (model == MODEL_808)            /* C0 .. C2 in semitones */
        return 440.0f * fm_exp2f((float)(12 + (int)(t * 24.0f + 0.5f) - 69) / 12.0f);
    return rexp(30.0f, 120.0f, t);
}

static float m_decay(int model, uint32_t v)
{
    float d = u7(v);
    return model == MODEL_TOM ? rexp(0.06f, 2.0f, d) : model == MODEL_808 ? rexp(0.1f, 4.0f, d) : rexp(0.04f, 1.5f, d);
}

static float m_ptime(uint32_t v) { return rexp(0.002f, 0.25f, u7(v)); }
static float m_glide(uint32_t v) { float g = u7(v); return 0.4f * g * g; }

static void membrane_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p];
    int model = model_of(pv[P_MODEL]);
    (void)inst;
    if (p == P_CLICK && model == MODEL_TOM)
        o->name = "STICK";
    if (p == P_TUNE) {
        o->kind = model == MODEL_808 ? K_NOTE : K_HZ;
        o->val = model == MODEL_808 ? (float)(12 + (int)((v * 24u + 63u) / 127u)) : m_freq(model, v);
    } else if (p == P_MODEL) {
        o->kind = K_MODEL;
        o->val = (float)model_of(v);
    } else if (p == P_DECAY) {
        o->kind = K_TIME;
        o->val = m_decay(model, v);
    } else if (p == P_PTIME) {
        o->kind = K_TIME;
        o->val = m_ptime(v);
    } else if (p == P_CURVE && model == MODEL_808) {
        o->name = "GLIDE";
        o->kind = K_TIME;
        o->val = m_glide(v);
    }
}

static void membrane_decode(uint32_t i, ctl_t *cc)
{
    membrane_ctl_t *c = ENG_CTL(membrane_ctl_t, cc);
    float u;
    c->model = model_of(PV(P_MODEL));
    c->decay_s = m_decay(c->model, PV(P_DECAY));
    c->k_shape = c->model == MODEL_808 ? 1.3f : 1.0f + 2.0f * PF(P_CURVE);
    c->pamt_oct = PF(P_PAMT) * (c->model == MODEL_KICK ? 6.0f : c->model == MODEL_TOM ? 2.5f : 4.0f);
    c->ptime_s = m_ptime(PV(P_PTIME));
    if (c->model == MODEL_808) {
        float gs = m_glide(PV(P_CURVE));
        cc->glide = gs < 0.001f ? 1.0f : 1.0f - fm_expf(-(float)CB / (gs * SR));
    }
    c->click = PF(P_CLICK);
    u = c->click * 2.0f;               /* the click's type: impulse -> noise -> ping */
    c->w_imp = u < 1.0f ? 1.0f - u : 0.0f;
    c->w_noise = u < 1.0f ? u : 2.0f - u;
    c->w_ping = u > 1.0f ? u - 1.0f : 0.0f;
    c->body = PF(P_BODY);
}

static float membrane_freq(uint32_t i, const ctl_t *cc)
{
    return m_freq(ENG_CTL(const membrane_ctl_t, cc)->model, drum_eff(i, P_TUNE));
}

static void membrane_at(const voice_t *v, const membrane_ctl_t *c, float t, float *amp, float *hz)
{
    float x = t / c->decay_s, velb = 0.6f + 0.4f * v->vel;
    *amp = x > 1.6f ? 0.0f : fm_expf(-6.9f * (c->k_shape == 1.0f ? x : fm_powf(x, c->k_shape)));
    *amp *= v->vel * (0.3f + 0.7f * v->vel);
    *hz = v->f_cur * fm_exp2f(c->pamt_oct * velb * fm_expf(-t / c->ptime_s));
}

/* the per-sample part, from RAM (PLAT_RAM_CODE, out of the XIP cache's way: KICK, 808, TOM, the device showed them
 * heavy too); it calls nothing */
typedef struct {
    float amp, damp, hz, dhz, cl, fold, body, w_imp, w_noise, w_ping;
} membrane_run_t;

PLAT_RAM_CODE static void membrane_run(voice_t *v, const membrane_run_t *r, float *buf)
{
    static const float K_IMP = 0.9449f, K_NOISE = 0.99548f, K_PING = 0.99717f;   /* 0.4, 5, 8 ms */
    float amp = r->amp, hz = r->hz, ph = v->ph[0], pp = v->ping_ph, ci = v->c_imp, cn = v->c_noise, cp = v->c_ping;
    float prev = v->noise_prev, fade = v->fade, fs = v->fade_step, ping_inc = 2400.0f / SR;
    uint32_t k, rnd = v->rnd, t0 = v->t;
    for (k = 0; k < CB; k++) {
        float s, y, n, click, a = amp;
        uint32_t t = t0 + k;
        if (t < 13u)                   /* a 0.3 ms ramp: no click at the very start, the punch stays */
            a *= (float)t * (1.0f / 13.0f);
        ph += hz / SR;
        ph -= (float)(int)ph;
        s = eng_sin_turns(ph);
        y = s + r->body * (eng_sin_turns(r->fold * s) - s);
        rnd = rnd * 1664525u + 1013904223u;    /* (noise(), inline) */
        n = (float)(int32_t)rnd * (1.0f / 2147483648.0f);
        click = r->w_imp * ci + r->w_noise * (n - prev) * 0.7f * cn + r->w_ping * eng_sin_turns(pp) * cp;
        prev = n;
        pp += ping_inc;
        pp -= (float)(int)pp;
        ci *= K_IMP;
        cn *= K_NOISE;
        cp *= K_PING;
        buf[k] += (y * a + click * r->cl * 0.8f) * fade;
        amp += r->damp;
        hz += r->dhz;
        fade -= fs;
        if (fade < 0.0f)
            fade = 0.0f;
    }
    v->ph[0] = ph;
    v->ping_ph = pp;
    v->c_imp = ci;
    v->c_noise = cn;
    v->c_ping = cp;
    v->noise_prev = prev;
    v->fade = fade;
    v->rnd = rnd;
}

static void membrane_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const membrane_ctl_t *c = ENG_CTL(const membrane_ctl_t, cc);
    float amp1, hz1;
    membrane_run_t r;
    r.amp = v->amp;
    r.hz = v->hz;
    r.cl = c->click * (0.4f + 0.6f * v->vel);
    r.fold = 0.25f * (1.0f + 6.0f * c->body);
    r.body = c->body;
    r.w_imp = c->w_imp;
    r.w_noise = c->w_noise;
    r.w_ping = c->w_ping;
    if (c->model == MODEL_808)
        v->f_cur += (v->f_tgt - v->f_cur) * cc->glide;
    membrane_at(v, c, (float)(v->t + CB) / SR, &amp1, &hz1);
    r.damp = (amp1 - r.amp) * (1.0f / CB);
    r.dhz = (hz1 - r.hz) * (1.0f / CB);
    PLAT_FAR(membrane_run)(v, &r, buf);
    v->t += CB;
    v->amp = amp1;
    v->hz = hz1;
    if (v->fade <= 0.0f || ((float)v->t > c->decay_s * 1.6f * SR && v->c_noise < 0.001f))
        v->on = 0;
}

static float membrane_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    int model = model_of(pv[P_MODEL]);
    float k = model == MODEL_808 ? 1.3f : 1.0f + 2.0f * u7(pv[P_CURVE]), x, d;
    (void)inst;
    d = m_decay(model, pv[P_DECAY]);
    *span = d * 1.2f;
    x = t / d;
    *pitch = u7(pv[P_PAMT]) * fm_expf(-t / m_ptime(pv[P_PTIME]));
    return x > 1.6f ? 0.0f : fm_expf(-6.9f * fm_powf(x, k));
}

#define LOOK_MEMBRANE ENG_MEMBRANE
ENGINE_DEF ENGINE_MEMBRANE = {
    "MEMBRANE", ENG_MEMBRANE, 0, P_DRIVE,
    {"TUNE", "CLICK", "BODY", "MODEL", "DECAY", "PITCH", "P.TIME", "CURVE", "FILTER", "RESO", "DRIVE", "CHORUS"},
    membrane_pinfo, membrane_decode, membrane_freq, 0, membrane_block, membrane_shape,
};
