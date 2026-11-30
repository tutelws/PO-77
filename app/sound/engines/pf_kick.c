/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PF KICK: the PERFACE pack's KICK, a bass drum after its reference's voice 1 (docs/design/sound-packs.md).
 * Three algorithms of three modes each, one knob (ALGO, also on the ALGORITHM and SELECT encoders):
 *   FOLD  a sine through a wavefolder (PARAM 2: FOLD; a little bias: the even harmonics the samples show)
 *         MODE: no transient, a noise one, a pulse one
 *   WAVE  a shaped wave whose shape PARAM 2 (SURF) sweeps: 1 sine > saw (phase distortion), 2 sine > square,
 *         3 a formant that climbs (a windowed sync)
 *   RES   a clean sine (the resonant drum), phase-modulated by a sine at 1.5x (PARAM 2: FM), the index falling
 *         with the pitch; MODE: the transients as FOLD's
 * All of them: the pitch falls from P.ENV octaves over TUNE to TUNE, exponentially in hertz over P.TIME (as the
 * samples fit: f = end + (start - end) e^(-t / 20 ms), from 250 .. 900 Hz to 15 .. 40 Hz: a few big cycles, the
 * thud), the decay in CURVE's shape.
 * The reference's own: TUNE, DECAY, PARAM 1 (P.ENV), PARAM 2, ALGO, MODE; ours on top: P.TIME, CURVE, CLICK. */

typedef struct {
    int algo, mode;
    float decay_s, k_shape, penv_mul, ptime_s, p2, click;
    float fold_g, bias;                /* FOLD */
} pf_kick_ctl_t;
ENG_CTL_FITS(pf_kick_ctl_t);

enum { PF_FOLD, PF_WAVE, PF_RES };
static const char *const PF_KICK_ALGO[9] = {"FOLD 1", "FOLD 2", "FOLD 3", "WAVE 1", "WAVE 2", "WAVE 3",
                                            "RES 1", "RES 2", "RES 3"};   /* (K4's card: the mode's name is the panel's) */
static const char *const PF_KICK_P2[3] = {"FOLD", "SURF", "FM"};

static float pf_tune(uint32_t v) { return rexp(20.0f, 250.0f, u7(v)); }
static float pf_decay(uint32_t v) { return rexp(0.03f, 8.0f, u7(v)); }
static float pf_ptime(uint32_t v) { return rexp(0.003f, 0.15f, u7(v)); }

static void pf_kick_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p], idx = algo_index(pv[P_ALGO]);
    (void)inst;
    if (p == 0) { o->kind = K_HZ; o->val = pf_tune(v); }
    else if (p == 2) { o->name = PF_KICK_P2[idx / 3u]; }
    else if (p == P_ALGO) { o->kind = K_ALGO; o->val = (float)idx; o->text = PF_KICK_ALGO[idx]; }
    else if (p == 4) { o->kind = K_TIME; o->val = pf_decay(v); }
    else if (p == 5) { o->kind = K_TIME; o->val = pf_ptime(v); }
}

static void pf_kick_decode(uint32_t i, ctl_t *cc)
{
    pf_kick_ctl_t *c = ENG_CTL(pf_kick_ctl_t, cc);
    uint32_t idx = algo_index(PV(P_ALGO));
    c->algo = (int)(idx / 3u);
    c->mode = (int)(idx % 3u);
    c->penv_mul = fm_exp2f(PF(1) * 6.0f) - 1.0f;   /* (up to 6 octaves over TUNE at the hit) */
    c->p2 = PF(2);
    c->decay_s = pf_decay(PV(4));
    c->ptime_s = pf_ptime(PV(5));
    c->k_shape = 1.0f + 2.0f * PF(6);
    c->click = PF(7);
    c->fold_g = 0.25f * (1.0f + 4.0f * c->p2 * c->p2 + 1.0f * c->p2);   /* (in turns: 0.25 a sine's own
                                        * quarter, no fold; the first third of the knob gentle, the rest folds) */
    c->bias = 0.2f * c->p2;
}

static float pf_kick_freq(uint32_t i, const ctl_t *cc)
{
    (void)cc;
    return pf_tune(drum_eff(i, 0));
}

/* the level and the pitch at t seconds */
static void pf_kick_at(const voice_t *v, const pf_kick_ctl_t *c, float t, float *amp, float *hz)
{
    float x = t / c->decay_s;
    *amp = x > 1.6f ? 0.0f : fm_expf(-6.9f * (c->k_shape == 1.0f ? x : fm_powf(x, c->k_shape)));
    *amp *= v->vel * (0.3f + 0.7f * v->vel);
    *hz = v->f_cur * (1.0f + c->penv_mul * (0.6f + 0.4f * v->vel) * fm_expf(-t / c->ptime_s));
}

static void pf_kick_block(voice_t *v, const ctl_t *cc, float *buf)
{
    static const float K_NZ = 0.9955f, K_PLS = 0.97f;   /* the transients' fall: 5 ms, 0.75 ms */
    const pf_kick_ctl_t *c = ENG_CTL(const pf_kick_ctl_t, cc);
    float amp1, hz1, damp, dhz, amp = v->amp, hz = v->hz, cl = c->click * (0.4f + 0.6f * v->vel);
    float t0 = (float)v->t / SR, fm_i = 0.0f, d = 0.0f;
    int tr = c->algo == PF_WAVE ? 2 : c->mode;   /* (WAVE: its mode is the wave; a pulse is its click) */
    uint32_t k;
    pf_kick_at(v, c, (float)(v->t + CB) / SR, &amp1, &hz1);
    damp = (amp1 - amp) * (1.0f / CB);
    dhz = (hz1 - hz) * (1.0f / CB);
    if (c->algo == PF_RES)             /* the index falls as the pitch does, a little slower */
        fm_i = c->p2 * 1.6f * fm_expf(-t0 / (c->ptime_s * 3.0f));
    else if (c->algo == PF_WAVE && c->mode == 0)
        d = 0.5f - 0.47f * c->p2;      /* (phase distortion: where the bend is) */
    for (k = 0; k < CB; k++) {
        float y, s, a = amp, p, x = 0.0f;
        uint32_t t = v->t + k;
        if (t < 13u)                   /* a 0.3 ms ramp: no click at the very start, the punch stays */
            a *= (float)t * (1.0f / 13.0f);
        v->ph[0] += hz / SR;
        v->ph[0] -= (float)(int)v->ph[0];
        p = v->ph[0];
        switch (c->algo) {
        case PF_FOLD:
            s = fm_sin_turns(p);
            y = fm_sin_turns(c->fold_g * (s + c->bias));
            v->z3 += 0.0015f * (y - v->z3);   /* (the bias's DC out: a high-pass at ~10 Hz) */
            y -= v->z3;
            break;
        case PF_WAVE:
            if (c->mode == 0) {        /* sine > saw: the phase bent */
                float q = p < d ? p * 0.5f / d : 0.5f + (p - d) * 0.5f / (1.0f - d);
                y = fm_sin_turns(q);
            } else if (c->mode == 1) { /* sine > square: driven */
                float g = 1.0f + 14.0f * c->p2;
                y = fm_tanhf(g * fm_sin_turns(p)) / fm_tanhf(g);
            } else {                   /* a formant: a faster sine, windowed by the cycle, its ratio climbing */
                float r = 1.0f + 7.0f * c->p2;
                y = fm_sin_turns(p * r) * (1.0f - p);
            }
            break;
        default:                       /* RES */
            v->ph[1] += hz * 1.5f / SR;
            v->ph[1] -= (float)(int)v->ph[1];
            y = fm_sin_turns(p + fm_i * fm_sin_turns(v->ph[1]));
            break;
        }
        if (tr == 1) {                 /* a noise transient: high-passed noise, 3 ms */
            float n = noise(v);
            x = (n - v->noise_prev) * 0.7f * v->c_noise;
            v->noise_prev = n;
            v->c_noise *= K_NZ;
        } else if (tr == 2) {          /* a pulse transient: up then down, 0.5 ms each, falling */
            x = (t < 22u ? 1.0f : t < 44u ? -1.0f : 0.0f) * v->c_imp;
            v->c_imp *= K_PLS;
        }
        buf[k] += (y * a + x * cl * 1.6f) * v->fade;
        amp += damp;
        hz += dhz;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    v->amp = amp1;
    v->hz = hz1;
    if (v->fade <= 0.0f || (float)v->t > c->decay_s * 1.6f * SR)
        v->on = 0;
}

static float pf_kick_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float k = 1.0f + 2.0f * u7(pv[6]), d = pf_decay(pv[4]), x = t / d;
    (void)inst;
    *span = d * 1.2f;
    *pitch = u7(pv[1]) * fm_expf(-t / pf_ptime(pv[5]));
    return x > 1.6f ? 0.0f : fm_expf(-6.9f * fm_powf(x, k));
}

#define LOOK_PF_KICK ENG_MEMBRANE
ENGINE_DEF ENGINE_PF_KICK = {
    "PF KICK", LOOK_PF_KICK, ENGF_ALGO, P_DRIVE,
    {"TUNE", "P.ENV", "FOLD", "ALGO", "DECAY", "P.TIME", "CURVE", "CLICK", "FILTER", "RESO", "DRIVE", "CHORUS"},
    pf_kick_pinfo, pf_kick_decode, pf_kick_freq, 0, pf_kick_block, pf_kick_shape,
    {"FOLD", "WAVE", "RES"},
    {"CLEAN", "NOISE", "PULSE", "SAW", "SQUARE", "FORMANT", "CLEAN", "NOISE", "PULSE"},
};
