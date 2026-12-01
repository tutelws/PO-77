/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PK KICK and PK DRUM: the PERK pack's KICK and TOM, after its reference's voices 1 and 2 (docs/design/
 * sound-packs.md: what the one-shots measured). One engine, two set-ups (their ranges, their third algorithm).
 * Three algorithms of three modes each, in one knob (ALGO; ALGORITHM and SELECT step them on the ENGINE page):
 *   FOLD  a sine through a symmetric wavefolder (PARAM 2: FOLD; odd harmonics, the even ones are the DRIVE's)
 *         MODE: no transient, a noise one, a pulse one
 *   WAVE  a wave whose shape PARAM 2 (SURF) sweeps: SOFT (sine > saw, the phase bent), SQUARE (sine driven),
 *         FORMANT (a band climbing); a pulse click (CLICK)
 *   KICK's third, RES: a clean sine (the resonant drum), phase-modulated at 1.5x (PARAM 2: FM), the index falling
 *         with the pitch; MODE: the transients as FOLD's
 *   DRUM's third, COMPLEX: a carrier (MODE: sine, triangle, square) frequency- and amplitude-modulated by a second
 *         oscillator at PARAM 2's frequency (MOD, 1 Hz .. 2 kHz: slow it pulses, fast it rings), MOD AMT on ENV
 * All: the pitch falls from P.ENV octaves over TUNE to TUNE, exponentially in hertz over P.TIME; the decay in
 * CURVE's shape. The reference's own: TUNE, DECAY, PARAM 1 (P.ENV), PARAM 2, ALGO, MODE; ours: P.TIME, CURVE,
 * CLICK (or MOD AMT). */

typedef struct {
    float tune_lo, tune_hi;            /* TUNE's range, Hz */
    int third;                         /* the third algorithm: 0 RES, 1 COMPLEX */
} pk_drum_cfg_t;
static const pk_drum_cfg_t PK_KICK_CFG = {20.0f, 250.0f, 0};
static const pk_drum_cfg_t PK_DRUM_CFG = {40.0f, 1000.0f, 1};

typedef struct {
    const pk_drum_cfg_t *cfg;
    int algo, mode;
    float decay_s, k_shape, penv_mul, ptime_s, p2, click;
    float fold_g, mod_hz;
} pk_drum_ctl_t;
ENG_CTL_FITS(pk_drum_ctl_t);

enum { PK_FOLD, PK_WAVE, PK_THIRD };
static const char *const PK_KICK_ALGO[9] = {"FOLD 1", "FOLD 2", "FOLD 3", "WAVE 1", "WAVE 2", "WAVE 3",
                                            "RES 1", "RES 2", "RES 3"};   /* (K4's card: the mode's name is the panel's) */
static const char *const PK_DRUM_ALGO[9] = {"FOLD 1", "FOLD 2", "FOLD 3", "WAVE 1", "WAVE 2", "WAVE 3",
                                            "CPLX 1", "CPLX 2", "CPLX 3"};

static float pk_decay(uint32_t v) { return rexp(0.03f, 8.0f, u7(v)); }
static float pk_ptime(uint32_t v) { return rexp(0.003f, 0.15f, u7(v)); }
static float pk_mod_hz(uint32_t v) { return rexp(1.0f, 2000.0f, u7(v)); }

static void pk_drum_pinfo_cfg(const pk_drum_cfg_t *cfg, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p], idx = algo_index(pv[P_ALGO]), a = idx / 3u;
    if (p == 0) { o->kind = K_HZ; o->val = rexp(cfg->tune_lo, cfg->tune_hi, u7(v)); }
    else if (p == 2) {
        o->name = a == PK_FOLD ? "FOLD" : a == PK_WAVE ? "SURF" : cfg->third ? "MOD" : "FM";
        if (a == PK_THIRD && cfg->third) { o->kind = K_HZ; o->val = pk_mod_hz(v); }
    }
    else if (p == P_ALGO) { o->kind = K_ALGO; o->val = (float)idx; o->text = (cfg->third ? PK_DRUM_ALGO : PK_KICK_ALGO)[idx]; }
    else if (p == 4) { o->kind = K_TIME; o->val = pk_decay(v); }
    else if (p == 5) { o->kind = K_TIME; o->val = pk_ptime(v); }
    else if (p == 7 && a == PK_THIRD && cfg->third) { o->name = "MOD AMT"; }
}
static void pk_kick_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o) { (void)inst; pk_drum_pinfo_cfg(&PK_KICK_CFG, p, pv, o); }
static void pk_tom_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o) { (void)inst; pk_drum_pinfo_cfg(&PK_DRUM_CFG, p, pv, o); }

static void pk_drum_decode_cfg(uint32_t i, ctl_t *cc, const pk_drum_cfg_t *cfg)
{
    pk_drum_ctl_t *c = ENG_CTL(pk_drum_ctl_t, cc);
    uint32_t idx = algo_index(PV(P_ALGO));
    c->cfg = cfg;
    c->algo = (int)(idx / 3u);
    c->mode = (int)(idx % 3u);
    c->penv_mul = fm_exp2f(PF(1) * 6.0f) - 1.0f;   /* (up to 6 octaves over TUNE at the hit) */
    c->p2 = PF(2);
    c->decay_s = pk_decay(PV(4));
    c->ptime_s = pk_ptime(PV(5));
    c->k_shape = 1.0f + 2.0f * PF(6);
    c->click = PF(7);
    c->fold_g = 0.25f * (1.0f + c->p2 + 4.0f * c->p2 * c->p2);   /* (in turns: 0.25 a sine's own quarter, no
                                        * fold; the first third of the knob gentle, the rest folds) */
    c->mod_hz = pk_mod_hz(PV(2));
}
static void pk_kick_decode(uint32_t i, ctl_t *cc) { pk_drum_decode_cfg(i, cc, &PK_KICK_CFG); }
static void pk_tom_decode(uint32_t i, ctl_t *cc) { pk_drum_decode_cfg(i, cc, &PK_DRUM_CFG); }

static float pk_drum_freq(uint32_t i, const ctl_t *cc)
{
    const pk_drum_cfg_t *cfg = ENG_CTL(const pk_drum_ctl_t, cc)->cfg;
    return rexp(cfg->tune_lo, cfg->tune_hi, u7(drum_eff(i, 0)));
}

PLAT_RAM_CODE __attribute__((flatten)) static void pk_drum_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const pk_drum_ctl_t *c = ENG_CTL(const pk_drum_ctl_t, cc);
    float t0 = (float)v->t / SR, t1 = (float)(v->t + CB) / SR, lvl = v->vel * (0.3f + 0.7f * v->vel);
    float amp1 = pk_env(t1, 0.0f, c->decay_s, c->k_shape) * lvl, hz1 = pk_pitch(v->f_cur, c->penv_mul, v->vel, t1, c->ptime_s);
    float amp = v->amp, hz = v->hz, damp = (amp1 - amp) * (1.0f / CB), dhz = (hz1 - hz) * (1.0f / CB);
    float cl = c->click * (0.4f + 0.6f * v->vel), fm_i = 0.0f, am = 0.0f, mod_inc = c->mod_hz / SR;
    int cplx = c->algo == PK_THIRD && c->cfg->third;
    int tr = c->algo == PK_WAVE ? 2 : cplx ? 0 : c->mode;   /* (WAVE: its mode is the wave; a pulse its click) */
    uint32_t k;
    if (c->algo == PK_THIRD && !cplx)  /* RES: the index falls as the pitch does, a little slower */
        fm_i = c->p2 * 1.6f * fm_expf(-t0 / (c->ptime_s * 3.0f));
    if (cplx) {
        fm_i = c->click * 2.5f;
        am = c->click * 0.8f;
    }
    for (k = 0; k < CB; k++) {
        float y, a = amp, p;
        uint32_t t = v->t + k;
        if (t < 13u)                   /* a 0.3 ms ramp: no click at the very start, the punch stays */
            a *= (float)t * (1.0f / 13.0f);
        v->ph[0] += hz / SR;
        v->ph[0] -= (float)(int)v->ph[0];
        p = v->ph[0];
        if (c->algo == PK_FOLD) {
            y = pk_fold(fm_sin_turns(p), c->fold_g);
        } else if (c->algo == PK_WAVE) {
            y = pk_wave(c->mode, p, c->p2);
        } else if (!cplx) {            /* RES */
            v->ph[1] += hz * 1.5f / SR;
            v->ph[1] -= (float)(int)v->ph[1];
            y = fm_sin_turns(p + fm_i * fm_sin_turns(v->ph[1]));
        } else {                       /* COMPLEX: the carrier's shape is the mode */
            float m, q;
            v->ph[1] += mod_inc;
            v->ph[1] -= (float)(int)v->ph[1];
            m = fm_sin_turns(v->ph[1]);
            q = p + fm_i * 0.25f * m;
            q -= (float)(int)(q + 4.0f) - 4.0f;
            y = c->mode == 0 ? fm_sin_turns(q) : c->mode == 1 ? pk_fold(fm_sin_turns(q), 0.5f) :
                fm_tanhf(6.0f * fm_sin_turns(q)) * 1.002f;
            y *= 1.0f - am * (0.5f - 0.5f * m);
        }
        buf[k] += (y * a + pk_transient(v, tr, t) * cl * 1.6f) * v->fade;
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

static float pk_drum_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float d = pk_decay(pv[4]);
    (void)inst;
    *span = d * 1.2f;
    *pitch = u7(pv[1]) * fm_expf(-t / pk_ptime(pv[5]));
    return pk_env(t, 0.0f, d, 1.0f + 2.0f * u7(pv[6]));
}

#define LOOK_PK_KICK ENG_MEMBRANE
ENGINE_DEF ENGINE_PK_KICK = {
    "PK KICK", LOOK_PK_KICK, ENGF_ALGO, P_DRIVE,
    {"TUNE", "P.ENV", "FOLD", "ALGO", "DECAY", "P.TIME", "CURVE", "CLICK", "FILTER", "RESO", "DRIVE", "CHORUS"},
    pk_kick_pinfo, pk_kick_decode, pk_drum_freq, 0, pk_drum_block, pk_drum_shape,
    {"FOLD", "WAVE", "RES"},
    {"CLEAN", "NOISE", "PULSE", "SOFT", "SQUARE", "FORMANT", "CLEAN", "NOISE", "PULSE"},
};

#define LOOK_PK_DRUM ENG_MEMBRANE
ENGINE_DEF ENGINE_PK_DRUM = {
    "PK DRUM", LOOK_PK_DRUM, ENGF_ALGO, P_DRIVE,
    {"TUNE", "P.ENV", "FOLD", "ALGO", "DECAY", "P.TIME", "CURVE", "CLICK", "FILTER", "RESO", "DRIVE", "CHORUS"},
    pk_tom_pinfo, pk_tom_decode, pk_drum_freq, 0, pk_drum_block, pk_drum_shape,
    {"FOLD", "WAVE", "CPLX"},
    {"CLEAN", "NOISE", "PULSE", "SOFT", "SQUARE", "FORMANT", "SINE", "TRI", "SQUARE"},
};
