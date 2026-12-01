/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PK SNARE: the PERK pack's SNARE, after its reference's voice 3 (docs/design/sound-packs.md). Three algorithms
 * of three modes each, one knob (ALGO; ALGORITHM and SELECT on the ENGINE page):
 *   RES SNARE  a resonant head (TUNE, its pitch dropping by PITCH) and noise through a filter at N.TONE, decaying
 *              over N.DECAY. MODE: the noise WHITE (high-passed), BAND (band-passed), METAL (rung by the head)
 *   SLAP       bursts of filtered noise (TONE) over the head, retriggered as the one-shots show (MODE):
 *              TRIPLE (3 hits 28, 24 ms apart, falling 1 .28 .17), CLAP (8 .. 13 ms apart, each 0.85 of the last),
 *              ROLL (every 23 ms all through the decay); RATE stretches or squeezes the spacing; N.DECAY the tail
 *   RES TOM    a resonant tom: a sine whose pitch falls, phase-modulated at 1.5x (FM), TONE folding it a little;
 *              MODE the transient: none, noise, pulse (SNAP its level)
 * ENV: DECAY (the head) · PITCH (its drop) · SNAP (the noise's / the transient's level) · RATE (SLAP) or P.TIME */

typedef struct {
    int algo, mode;
    float decay_s, pmul, ptau, snap, rate, p1, p2;
    float nk, nd_s;                    /* the noise's filter coefficients' input, its decay */
    float a1, a2, a3, fk;              /* the noise filter */
} pk_snare_ctl_t;
ENG_CTL_FITS(pk_snare_ctl_t);

enum { PS_RES, PS_SLAP, PS_TOM };
static const char *const PK_SNARE_ALGO[9] = {"SNARE 1", "SNARE 2", "SNARE 3", "SLAP 1", "SLAP 2", "SLAP 3",
                                             "TOM 1", "TOM 2", "TOM 3"};
/* the bursts, ms from the hit and their levels (measured: the one-shots' retriggers) */
static const float SLAP_T[2][8] = {{0.0f, 28.0f, 52.0f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f},
                                   {0.0f, 8.0f, 18.0f, 27.0f, 39.0f, 47.0f, 56.0f, 66.0f}};
static const float SLAP_L[2][8] = {{1.0f, 0.28f, 0.17f, 0, 0, 0, 0, 0},
                                   {1.0f, 0.85f, 0.72f, 0.61f, 0.52f, 0.44f, 0.38f, 0.32f}};

static float ps_tune(uint32_t v) { return rexp(80.0f, 800.0f, u7(v)); }
static float ps_ntone(uint32_t v) { return rexp(500.0f, 10000.0f, u7(v)); }
static float ps_ndecay(uint32_t v) { return rexp(0.02f, 1.0f, u7(v)); }
static float ps_decay(uint32_t v) { return rexp(0.03f, 2.0f, u7(v)); }
static float ps_rate(uint32_t v) { return rexp(0.5f, 2.0f, u7(v)); }

static void pk_snare_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p], idx = algo_index(pv[P_ALGO]), a = idx / 3u;
    (void)inst;
    if (p == 0) { o->kind = K_HZ; o->val = ps_tune(v); }
    else if (p == 1) {
        if (a == PS_TOM) o->name = "FM";
        else { o->name = a == PS_SLAP ? "TONE" : "N.TONE"; o->kind = K_HZ; o->val = ps_ntone(v); }
    } else if (p == 2) {
        if (a == PS_TOM) o->name = "TONE";
        else { o->kind = K_TIME; o->val = ps_ndecay(v); }
    }
    else if (p == P_ALGO) { o->kind = K_ALGO; o->val = (float)idx; o->text = PK_SNARE_ALGO[idx]; }
    else if (p == 4) { o->kind = K_TIME; o->val = ps_decay(v); }
    else if (p == 7) {
        if (a == PS_SLAP) o->name = "RATE";   /* (as a percentage: 0.5x .. 2x the measured spacing) */
        else { o->name = "P.TIME"; o->kind = K_TIME; o->val = rexp(0.003f, 0.1f, u7(v)); }
    }
}

static void pk_snare_decode(uint32_t i, ctl_t *cc)
{
    pk_snare_ctl_t *c = ENG_CTL(pk_snare_ctl_t, cc);
    uint32_t idx = algo_index(PV(P_ALGO));
    c->algo = (int)(idx / 3u);
    c->mode = (int)(idx % 3u);
    c->p1 = PF(1);
    c->p2 = PF(2);
    c->decay_s = ps_decay(PV(4));
    c->pmul = fm_exp2f(PF(5) * 3.0f) - 1.0f;   /* (up to 3 octaves) */
    c->snap = PF(6);
    c->rate = ps_rate(PV(7));
    c->ptau = rexp(0.003f, 0.1f, PF(7));
    c->nd_s = ps_ndecay(PV(2));
    c->fk = c->mode == 1 ? 0.7f : 1.4f;  /* (BAND narrower) */
    svf_coef(ps_ntone(PV(1)), c->fk, &c->a1, &c->a2, &c->a3);
}

static float pk_snare_freq(uint32_t i, const ctl_t *cc) { (void)cc; return ps_tune(drum_eff(i, 0)); }

/* SLAP's bursts at t ms: the sum of each started one, as 1 at its start falling over ~2.5 ms */
static float slap_bursts(const pk_snare_ctl_t *c, float tms)
{
    float e = 0.0f, r = c->rate;
    uint32_t j;
    if (c->mode == 2) {                /* ROLL: every 23 ms (RATE), as long as the decay lasts */
        float per = 23.0f * r, ph = tms - per * (float)(int)(tms / per);
        return fm_expf(-ph / 2.5f) * (0.9f + 0.1f * fm_expf(-tms / 200.0f));
    }
    for (j = 0; j < 8u; j++) {
        float s = SLAP_T[c->mode][j] * r;
        if (tms >= s)
            e += SLAP_L[c->mode][j] * fm_expf(-(tms - s) / 2.5f);
    }
    return e;
}

PLAT_RAM_CODE __attribute__((flatten)) static void pk_snare_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const pk_snare_ctl_t *c = ENG_CTL(const pk_snare_ctl_t, cc);
    float t1 = (float)(v->t + CB) / SR, lvl = v->vel * (0.3f + 0.7f * v->vel), bright = 0.6f + 0.4f * v->vel;
    float body1 = pk_env(t1, 0.0f, c->decay_s, 1.0f) * lvl;
    float hz1 = pk_pitch(v->f_cur, c->pmul, v->vel, t1, c->algo == PS_TOM ? c->ptau : 0.012f);
    float n1, tail_from = 0.0f, fm_i = 0.0f;
    float body = v->amp, hz = v->hz, nz = v->amp2, dbody, dhz, dn;
    int tr = c->algo == PS_TOM ? c->mode : 0;
    uint32_t k;
    if (c->algo == PS_SLAP) {          /* the bursts, then a tail of N.DECAY after the last */
        float tms = t1 * 1000.0f, last = c->mode == 2 ? c->decay_s * 1000.0f : SLAP_T[c->mode][c->mode ? 7 : 2] * c->rate;
        n1 = slap_bursts(c, tms);
        tail_from = last;
        if (tms > last)
            n1 += 0.3f * fm_expf(-6.9f * (tms - last) / (c->nd_s * 1000.0f));
        if (c->mode == 2)
            n1 *= pk_env(t1, 0.0f, c->decay_s, 1.0f);
        n1 *= lvl;
    } else if (c->algo == PS_RES) {
        n1 = pk_env(t1, 0.0f, c->nd_s, 1.0f) * lvl;
    } else {
        n1 = 0.0f;
        fm_i = c->p1 * 1.5f * fm_expf(-t1 / (c->decay_s * 0.5f));
    }
    (void)tail_from;
    dbody = (body1 - body) * (1.0f / CB);
    dhz = (hz1 - hz) * (1.0f / CB);
    dn = (n1 - nz) * (1.0f / CB);
    for (k = 0; k < CB; k++) {
        float y, b, n, bp, lp, a = (v->t + k) < 13u ? (float)(v->t + k) * (1.0f / 13.0f) : 1.0f;
        uint32_t t = v->t + k;
        v->ph[0] += hz / SR;
        v->ph[0] -= (float)(int)v->ph[0];
        if (c->algo == PS_TOM) {
            v->ph[1] += hz * 1.5f / SR;
            v->ph[1] -= (float)(int)v->ph[1];
            b = fm_sin_turns(v->ph[0] + fm_i * fm_sin_turns(v->ph[1]));
            b = pk_fold(b, 0.25f + 0.35f * c->p2);
            y = b * body + pk_transient(v, tr, t) * c->snap * 1.2f;
        } else {
            b = fm_sin_turns(v->ph[0]);
            n = noise(v);
            if (c->algo == PS_RES && c->mode == 2)   /* METAL: the noise rung by the head */
                n *= 0.4f + 0.6f * fm_sin_turns(v->ph[0] * 3.0f);
            lp = svf(n, &v->z1, &v->z2, c->a1, c->a2, c->a3, &bp);
            n = c->algo == PS_RES && c->mode == 0 ? n - c->fk * bp - lp : bp * (c->mode == 1 ? 1.6f : 1.0f);
            y = b * body * (1.0f - 0.5f * c->snap) * 0.8f + n * nz * c->snap * 1.6f * bright;
        }
        buf[k] += y * a * v->fade;
        body += dbody;
        hz += dhz;
        nz += dn;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    v->amp = body1;
    v->hz = hz1;
    v->amp2 = n1;
    if (v->fade <= 0.0f || (body1 < 0.0005f && n1 < 0.0005f && t1 > 0.08f &&
                            (c->algo != PS_SLAP || t1 * 1000.0f > SLAP_T[1][7] * c->rate)))
        v->on = 0;
}

static float pk_snare_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float d = ps_decay(pv[4]), nd = ps_ndecay(pv[2]);
    uint32_t a = algo_index(pv[P_ALGO]) / 3u;
    (void)inst;
    *span = fm_maxf(d, a == PS_TOM ? 0.0f : nd) * 1.2f + (a == PS_SLAP ? 0.07f : 0.0f);
    *pitch = u7(pv[5]) * fm_expf(-t / 0.012f);
    return fm_maxf(pk_env(t, 0.0f, d, 1.0f), a == PS_TOM ? 0.0f : u7(pv[6]) * pk_env(t, 0.0f, nd, 1.0f));
}

#define LOOK_PK_SNARE ENG_SNARE
ENGINE_DEF ENGINE_PK_SNARE = {
    "PK SNARE", LOOK_PK_SNARE, ENGF_ALGO, P_DRIVE,
    {"TUNE", "N.TONE", "N.DECAY", "ALGO", "DECAY", "PITCH", "SNAP", "RATE", "FILTER", "RESO", "DRIVE", "CHORUS"},
    pk_snare_pinfo, pk_snare_decode, pk_snare_freq, 0, pk_snare_block, pk_snare_shape,
    {"SNARE", "SLAP", "TOM"},
    {"WHITE", "BAND", "METAL", "TRIPLE", "CLAP", "ROLL", "CLEAN", "NOISE", "PULSE"},
};
