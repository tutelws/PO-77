/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* BASS: a melodic instrument, its note held as long as its key (or its step and the ties after it): a wave that
 * morphs SINE > SAW > SQUARE > NOISE through its own resonant filter, an ADSR, ACCENT, a sub an octave down, SLIDE
 * (docs/design/block-2-engines.md 2.7). Its look is ENG_BASS: the interface holds its notes. */

typedef struct {
    float wave, cut, reso, accent, sub, sus, att_s, decay_s, rel_s;
} bass_ctl_t;
ENG_CTL_FITS(bass_ctl_t);

static float b_attack(uint32_t v) { float a = u7(v); return 0.001f + 1.5f * a * a; }
static float b_decay(uint32_t v) { return rexp(0.03f, 3.0f, u7(v)); }
static float b_release(uint32_t v) { return rexp(0.01f, 3.0f, u7(v)); }

static void bass_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    uint32_t v = pv[p];
    (void)inst;
    if (p == B_WAVE) { o->kind = K_WAVE; }
    else if (p == B_CUTOFF) { o->kind = K_HZ; o->val = rexp(40.0f, 16000.0f, u7(v)); }
    else if (p == B_ATTACK) { o->kind = K_TIME; o->val = b_attack(v); }
    else if (p == B_DECAY) { o->kind = K_TIME; o->val = b_decay(v); }
    else if (p == B_RELEASE) { o->kind = K_TIME; o->val = b_release(v); }
    else if (p == B_SLIDE) { o->kind = K_TIME; o->val = 0.25f * u7(v) * u7(v); }
}

static void bass_decode(uint32_t i, ctl_t *cc)
{
    bass_ctl_t *c = ENG_CTL(bass_ctl_t, cc);
    float gs;
    c->wave = PF(B_WAVE);
    c->cut = rexp(40.0f, 16000.0f, PF(B_CUTOFF));
    c->reso = PF(B_RESO);
    c->accent = PF(B_ACCENT);
    c->att_s = b_attack(PV(B_ATTACK));
    c->decay_s = b_decay(PV(B_DECAY));
    c->sus = PF(B_SUSTAIN);
    c->rel_s = b_release(PV(B_RELEASE));
    gs = 0.25f * PF(B_SLIDE) * PF(B_SLIDE);
    cc->glide = gs < 0.001f ? 1.0f : 1.0f - fm_expf(-(float)CB / (gs * SR));
    c->sub = PF(B_SUB);
}

static float bass_freq(uint32_t i, const ctl_t *c)
{
    (void)i;
    (void)c;
    return 65.406f;                    /* C2: ARP and the steps transpose it */
}

static inline float polyblep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

/* the envelope at t seconds: ATTACK, DECAY to SUSTAIN while the note is held, then RELEASE from where it was */
static float b_env(float gate_s, const bass_ctl_t *c, float t)
{
    float g = gate_s, e;
    float held = t < g ? t : g;
    e = held < c->att_s ? held / c->att_s :
        c->sus + (1.0f - c->sus) * fm_expf(-6.9f * (held - c->att_s) / c->decay_s);
    if (t > g)
        e *= fm_expf(-6.9f * (t - g) / c->rel_s);
    return e;
}

static void bass_block(voice_t *v, const ctl_t *cc, float *buf)
{
    const bass_ctl_t *c = ENG_CTL(const bass_ctl_t, cc);
    float t1 = (float)(v->t + CB) / SR, e1, de, e = v->amp, a1, a2, a3, bp, dt, cut;
    /* ACCENT: the loud steps (velocity over ~70 %) brighter and louder, the more the higher; the quiet ones none */
    float acc = c->accent * fm_clampf((v->vel - 0.6f) * 3.0f, 0.0f, 1.0f);
    float lvl = v->vel * (0.5f + 0.5f * v->vel) * (1.0f + 0.5f * acc);
    uint32_t k;
    v->f_cur += (v->f_tgt - v->f_cur) * cc->glide;
    e1 = b_env(v->gate_s, c, t1);
    cut = c->cut * fm_exp2f(acc * 4.0f * fm_expf(-t1 / 0.2f));   /* (the accent's sweep: up to 4 octaves, 0.2 s) */
    svf_coef(cut, 2.0f - 1.9f * c->reso, &a1, &a2, &a3);
    de = (e1 - e) * (1.0f / CB);
    dt = v->f_cur / SR;
    for (k = 0; k < CB; k++) {
        float p = v->ph[0], saw, sq, sine, y, w = c->wave, m;
        v->ph[0] += dt;
        v->ph[0] -= (float)(int)v->ph[0];
        v->ph[1] += dt * 0.5f;         /* the sub, an octave down */
        v->ph[1] -= (float)(int)v->ph[1];
        sine = fm_sin_turns(p);
        saw = 2.0f * p - 1.0f - polyblep(p, dt);
        {
            float q = p + 0.5f;
            q -= (float)(int)q;
            sq = (p < 0.5f ? 1.0f : -1.0f) + polyblep(p, dt) - polyblep(q, dt);
        }
        if (w < 0.333f) {              /* SUB (sine) -> saw -> square -> NOISE */
            m = w * 3.0f;
            y = sine + m * (saw - sine);
        } else if (w < 0.667f) {
            m = (w - 0.333f) * 3.0f;
            y = saw + m * (sq - saw);
        } else {
            m = (w - 0.667f) * 3.0f;
            y = sq + m * (noise(v) - sq);
        }
        y = svf(y, &v->z1, &v->z2, a1, a2, a3, &bp);
        y += c->sub * fm_sin_turns(v->ph[1]) * 0.8f;
        buf[k] += y * e * lvl * 0.7f * v->fade;
        e += de;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    v->amp = e1;
    if (v->fade <= 0.0f || (e1 < 0.001f && t1 > c->att_s + 0.002f && (t1 > v->gate_s || c->sus < 0.001f)))
        v->on = 0;
}

static float bass_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    bass_ctl_t c;                      /* (a note held BASS_SHOWN_GATE seconds, then let go) */
    (void)inst;
    (void)pitch;
    c.att_s = b_attack(pv[B_ATTACK]);
    c.decay_s = b_decay(pv[B_DECAY]);
    c.sus = u7(pv[B_SUSTAIN]);
    c.rel_s = b_release(pv[B_RELEASE]);
    *span = BASS_SHOWN_GATE + c.rel_s;
    return b_env(BASS_SHOWN_GATE, &c, t);
}

#define LOOK_BASS ENG_BASS
ENGINE_DEF ENGINE_BASS = {
    "BASS", ENG_BASS, ENGF_OWN_FILTER, B_DRIVE,
    {"WAVE", "CUTOFF", "RESO", "ACCENT", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "SLIDE", "DRIVE", "SUB", "CHORUS"},
    bass_pinfo, bass_decode, bass_freq, 0, bass_block, bass_shape,
};
