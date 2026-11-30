/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* The PERFACE engines' shared pieces (pf_drum.c, pf_snare.c, pf_hat.c; docs/design/sound-packs.md): the amplitude
 * envelope in CURVE's shape, the pitch drop (exponential in hertz, as the reference's one-shots fit), the
 * transients, the oscillator shapes, a cheap one-pole. */

/* the level at t seconds: an attack (linear, att_s), then exp(-6.9 x^k), x = t / decay (0 past 1.6) */
static float pf_env(float t, float att_s, float decay_s, float k)
{
    float x;
    if (att_s > 0.0005f && t < att_s)
        return t / att_s;
    x = (t - att_s) / decay_s;
    if (x > 1.6f)
        return 0.0f;
    return fm_expf(-6.9f * (k == 1.0f ? x : fm_powf(x, k)));
}

/* the pitch at t: from (1 + mul) x base down to base, exponentially in hertz over tau (vel deepens it) */
static inline float pf_pitch(float base, float mul, float vel, float t, float tau)
{
    return base * (1.0f + mul * (0.6f + 0.4f * vel) * fm_expf(-t / tau));
}

/* a transient's sample at sample t: 1 noise (high-passed, ~5 ms), 2 a pulse (up then down, 0.5 ms each) */
static inline float pf_transient(voice_t *v, int kind, uint32_t t)
{
    float x = 0.0f;
    if (kind == 1) {
        float n = noise(v);
        x = (n - v->noise_prev) * 0.7f * v->c_noise;
        v->noise_prev = n;
        v->c_noise *= 0.9955f;
    } else if (kind == 2) {
        x = (t < 22u ? 1.0f : t < 44u ? -1.0f : 0.0f) * v->c_imp;
        v->c_imp *= 0.97f;
    }
    return x;
}

/* a symmetric wavefolder over a sine: g in turns (0.25: the sine itself); odd harmonics only, as the reference's */
static inline float pf_fold(float s, float g) { return fm_sin_turns(g * s); }

/* the three wave shapes, at phase p (turns), shape amount a (0..1), dt the phase step (for the edges):
 * 0 soft (sine > saw, the phase bent: 1/k^2 harmonics, even and odd), 1 square (sine driven: odd only),
 * 2 a formant (a faster sine windowed by the cycle: a band of harmonics that climbs) */
static inline float pf_wave(int w, float p, float a)
{
    if (w == 0) {
        float d = 0.5f - 0.47f * a;
        return fm_sin_turns(p < d ? p * 0.5f / d : 0.5f + (p - d) * 0.5f / (1.0f - d));
    }
    if (w == 1) {
        float g = 1.0f + 14.0f * a;
        return fm_tanhf(g * fm_sin_turns(p)) / fm_tanhf(g);
    }
    return fm_sin_turns(p * (1.0f + 7.0f * a)) * (1.0f - p);
}

static inline float pf_lp1(float *z, float x, float k)   /* a one-pole low-pass, k = 1 - e^(-2 pi fc / SR) */
{
    *z += k * (x - *z);
    return *z;
}

static inline float pf_k1(float hz) { return 1.0f - fm_expf(-TWO_PI * fm_clampf(hz, 10.0f, 20000.0f) / SR); }

static inline float pf_blep(float t, float dt)  /* a band-limited step's correction (polyBLEP) */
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

/* a saw (w 0) morphing to a square (w 1), band-limited: the PULSE stack's tone */
static inline float pf_sawsq(float p, float dt, float w)
{
    float saw = 2.0f * p - 1.0f - pf_blep(p, dt), q = p + 0.5f, sq;
    q -= (float)(int)q;
    sq = (p < 0.5f ? 1.0f : -1.0f) + pf_blep(p, dt) - pf_blep(q, dt);
    return saw + w * (sq - saw);
}
