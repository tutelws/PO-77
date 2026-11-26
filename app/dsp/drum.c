/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* OP-69's sound (an -O2 unit, fm1.toml o2): the MEMBRANE engine (kick, 808, tom), a filter and a drive on each
 * instrument, the mix. Single-precision floats only (the FM-1's FPU). */
#include "drum.h"
#include "fastmath.h"
#include "seq.h"

#define SR 44100.0f
#define CB 16u                         /* control block: envelopes are computed every CB samples, lines between */
#define TAIL_S 0.006f                  /* a retriggered hit fades out over this while the new one starts */

volatile uint8_t drum_param[NINST][NPARAM];
const uint8_t drum_engine[NINST] = {ENG_MEMBRANE, ENG_MEMBRANE, ENG_MEMBRANE, ENG_NONE, ENG_NONE, ENG_NONE,
                                    ENG_NONE, ENG_NONE, ENG_NONE, ENG_NONE, ENG_NONE};
volatile uint32_t drum_hits[NINST];
volatile uint16_t drum_lock_mask[NINST];
volatile uint8_t drum_lock_val[NINST][NPARAM];
volatile float drum_hit_vel[NINST];

static const uint8_t DEFAULTS[NINST][NPARAM] = {
    /* tune click body model | decay pamt ptime curve | filter reso drive vel */
    {40, 50, 20, 0, 55, 70, 40, 60, 64, 20, 30, 110},       /* 1 KICK */
    {80, 15, 10, 127, 85, 30, 50, 40, 64, 10, 45, 110},     /* 2 808 */
    {60, 40, 25, 64, 50, 35, 45, 40, 64, 20, 20, 100},      /* 3 TOM */
};

void drum_defaults(void)
{
    uint32_t i, j;
    for (i = 0; i < NINST; i++)
        for (j = 0; j < NPARAM; j++)
            drum_param[i][j] = i < 3u ? DEFAULTS[i][j] : (j == P_FILTER ? 64u : j == P_VEL ? 100u : 0u);
}

/* ------------------------------------------------------------------ hits --- */
/* a ring the main loop fills and the render empties (one writer, one reader) */
typedef struct { uint8_t inst; float vel, semis; } hit_t;
#define NHIT 32u
static hit_t hitq[NHIT];
static volatile uint32_t hit_w, hit_r;

void drum_hit(uint32_t inst, float vel, float semis)
{
    uint32_t w = hit_w;
    if (inst >= NINST || w - hit_r >= NHIT)
        return;
    hitq[w % NHIT].inst = (uint8_t)inst;
    hitq[w % NHIT].vel = fm_clampf(vel, 0.0f, 1.0f);
    hitq[w % NHIT].semis = semis;
    hit_w = w + 1u;
}

/* -------------------------------------------------------- the parameters --- */
static inline float pf(uint32_t inst, uint32_t p) { return (float)drum_eff(inst, p) * (1.0f / 127.0f); }

int model_of(uint32_t v) { return v / 43u > 2u ? 2 : (int)(v / 43u); }
int drum_model(uint32_t inst) { return model_of(drum_eff(inst, P_MODEL)); }

static float range_exp(float lo, float hi, float x) { return lo * fm_powf(hi / lo, x); }

float m_freq(int model, uint32_t tune)
{
    float t = (float)tune * (1.0f / 127.0f);
    switch (model) {
    case MODEL_TOM:
        return range_exp(60.0f, 400.0f, t);
    case MODEL_808: {                  /* C0 .. C2 in semitones */
        int note = 12 + (int)(t * 24.0f + 0.5f);
        return 440.0f * fm_exp2f((float)(note - 69) / 12.0f);
    }
    default:
        return range_exp(30.0f, 120.0f, t);
    }
}

float m_decay(int model, uint32_t v)
{
    float d = (float)v * (1.0f / 127.0f);
    switch (model) {
    case MODEL_TOM: return range_exp(0.06f, 2.0f, d);
    case MODEL_808: return range_exp(0.1f, 4.0f, d);
    default: return range_exp(0.04f, 1.5f, d);
    }
}

float m_ptime(uint32_t v) { return range_exp(0.002f, 0.25f, (float)v * (1.0f / 127.0f)); }
float m_glide(uint32_t v) { float g = (float)v * (1.0f / 127.0f); return 0.4f * g * g; }

float filt_hz(uint32_t v)
{
    if (v < 60u)                       /* left: low-pass, closing from 20 kHz to 60 Hz */
        return -range_exp(20000.0f, 60.0f, (float)(60u - v) / 60.0f);
    if (v > 67u)                       /* right: high-pass, opening from 20 Hz to 8 kHz */
        return range_exp(20.0f, 8000.0f, (float)(v - 67u) / 60.0f);
    return 0.0f;
}

float membrane_freq(uint32_t inst) { return m_freq(drum_model(inst), drum_eff(inst, P_TUNE)); }
float membrane_decay_s(uint32_t inst) { return m_decay(drum_model(inst), drum_eff(inst, P_DECAY)); }
float membrane_ptime_s(uint32_t inst) { return m_ptime(drum_eff(inst, P_PTIME)); }
float membrane_glide_s(uint32_t inst) { return m_glide(drum_eff(inst, P_CURVE)); }
float filter_hz(uint32_t inst) { return filt_hz(drum_eff(inst, P_FILTER)); }

/* ----------------------------------------------------------------- voice --- */
typedef struct {
    uint8_t on;
    uint32_t t;                        /* samples since the hit */
    float vel;
    float ph;                          /* body oscillator, in turns */
    float f_cur;                       /* the body's frequency before the pitch envelope (glides on the 808) */
    float amp, hz;                     /* at the start of the current control block */
    float c_imp, c_noise, c_ping, ping_ph, noise_prev;   /* the click */
    uint32_t rnd;
    float fade, fade_step;             /* 1, or fading out as a tail */
} voice_t;

typedef struct {
    voice_t v, tail;
    float f_tgt;                       /* the body's frequency, transposed */
    float ic1, ic2;                    /* filter state */
} inst_t;

static inst_t ins[NINST];

/* the per-instrument values a control block uses, decoded from the bytes once a block */
typedef struct {
    int model;
    float decay_s, k_shape, pamt_oct, ptime_s, glide_k;
    float click, w_imp, w_noise, w_ping, body;
    float fa1, fa2, fa3, fk;           /* filter coefficients */
    int fmode;                         /* 0 off, 1 low-pass, 2 high-pass */
    float drive, drive_g, drive_bias, drive_off;
} ctl_t;

static void decode(uint32_t i, ctl_t *c)
{
    float u, fc, g, curve = pf(i, P_CURVE), f = filter_hz(i);
    c->model = drum_model(i);
    c->decay_s = membrane_decay_s(i);
    c->k_shape = c->model == MODEL_808 ? 1.3f : 1.0f + 2.0f * curve;   /* higher: the body holds, then falls */
    c->pamt_oct = pf(i, P_PAMT) * (c->model == MODEL_KICK ? 6.0f : c->model == MODEL_TOM ? 2.5f : 4.0f);
    c->ptime_s = membrane_ptime_s(i);
    c->glide_k = 0.0f;
    if (c->model == MODEL_808) {       /* glide: a one-pole per control block toward the target */
        float gs = membrane_glide_s(i);
        c->glide_k = gs < 0.001f ? 1.0f : 1.0f - fm_expf(-(float)CB / (gs * SR));
    }
    c->click = pf(i, P_CLICK);
    u = c->click * 2.0f;               /* the click's type: impulse -> noise -> ping */
    c->w_imp = u < 1.0f ? 1.0f - u : 0.0f;
    c->w_noise = u < 1.0f ? u : 2.0f - u;
    c->w_ping = u > 1.0f ? u - 1.0f : 0.0f;
    c->body = pf(i, P_BODY);
    c->fmode = f < 0.0f ? 1 : f > 0.0f ? 2 : 0;
    fc = fm_clampf(fm_fabsf(f), 20.0f, 0.45f * SR);
    g = fm_tanf(3.14159265f * fc / SR);
    c->fk = 2.0f - 1.9f * pf(i, P_RESO);
    c->fa1 = 1.0f / (1.0f + g * (g + c->fk));
    c->fa2 = g * c->fa1;
    c->fa3 = g * c->fa2;
    c->drive = pf(i, P_DRIVE);
    c->drive_g = 1.0f + 24.0f * c->drive * c->drive;
    c->drive_bias = 0.25f * c->drive;  /* a little asymmetry: even harmonics, the analogue's warmth */
    c->drive_off = fm_tanhf(c->drive_bias);
}

static void hit_start(uint32_t i, float vel, float semis, const ctl_t *c)
{
    inst_t *s = &ins[i];
    voice_t *v = &s->v;
    int legato = c->model == MODEL_808 && v->on && c->glide_k < 1.0f;
    s->f_tgt = membrane_freq(i) * fm_exp2f(semis / 12.0f);
    if (v->on && !legato) {            /* the old hit fades out beside the new one */
        s->tail = *v;
        s->tail.fade = 1.0f;
        s->tail.fade_step = 1.0f / (TAIL_S * SR);
    }
    if (!legato) {
        v->ph = 0.0f;
        v->f_cur = s->f_tgt;
        v->amp = 0.0f;
        v->hz = s->f_tgt;
    }
    v->on = 1;
    v->t = 0;
    v->vel = vel;
    v->c_imp = v->c_noise = v->c_ping = 1.0f;
    v->ping_ph = 0.0f;
    v->noise_prev = 0.0f;
    v->rnd = v->rnd ? v->rnd : 0x1234567u + i * 977u;
    v->fade = 1.0f;
    v->fade_step = 0.0f;
    drum_hit_vel[i] = vel;
    drum_hits[i]++;
}

/* the body's level and frequency at time t (seconds after the hit) */
static void voice_at(const voice_t *v, const ctl_t *c, float t, float *amp, float *hz)
{
    float x = t / c->decay_s, pe, velb = 0.6f + 0.4f * v->vel;
    *amp = x > 1.6f ? 0.0f : fm_expf(-6.9f * (c->k_shape == 1.0f ? x : fm_powf(x, c->k_shape)));
    *amp *= v->vel * (0.3f + 0.7f * v->vel);
    pe = fm_expf(-t / c->ptime_s);
    *hz = v->f_cur * fm_exp2f(c->pamt_oct * velb * pe);
}

/* one voice into buf (adding), CB samples */
static void voice_block(voice_t *v, const ctl_t *c, float *buf)
{
    static const float K_IMP = 0.9433f, K_NOISE = 0.99548f, K_PING = 0.99717f;   /* 0.4, 5, 8 ms */
    float amp1, hz1, damp, dhz, amp = v->amp, hz = v->hz, cl = c->click * (0.4f + 0.6f * v->vel);
    float fold = 0.25f * (1.0f + 6.0f * c->body), ping_inc = 2400.0f / SR;
    uint32_t k;
    voice_at(v, c, (float)(v->t + CB) / SR, &amp1, &hz1);
    damp = (amp1 - amp) * (1.0f / CB);
    dhz = (hz1 - hz) * (1.0f / CB);
    for (k = 0; k < CB; k++) {
        float s, y, n, click, a = amp;
        uint32_t t = v->t + k;
        if (t < 13u)                   /* a 0.3 ms ramp: no click at the very start, but the body's punch stays */
            a *= (float)t * (1.0f / 13.0f);
        v->ph += hz / SR;
        v->ph -= (float)(int)v->ph;
        s = fm_sin_turns(v->ph);
        y = s + c->body * (fm_sin_turns(fold * s) - s);
        v->rnd = v->rnd * 1664525u + 1013904223u;
        n = (float)(int32_t)v->rnd * (1.0f / 2147483648.0f);
        click = c->w_imp * v->c_imp + c->w_noise * (n - v->noise_prev) * 0.7f * v->c_noise
              + c->w_ping * fm_sin_turns(v->ping_ph) * v->c_ping;
        v->noise_prev = n;
        v->ping_ph += ping_inc;
        v->ping_ph -= (float)(int)v->ping_ph;
        v->c_imp *= K_IMP;
        v->c_noise *= K_NOISE;
        v->c_ping *= K_PING;
        buf[k] += (y * a + click * cl * 0.8f) * v->fade;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
        amp += damp;
        hz += dhz;
    }
    v->t += CB;
    v->amp = amp1;
    v->hz = hz1;
    if (v->fade <= 0.0f || ((float)v->t > c->decay_s * 1.6f * SR && v->c_noise < 0.001f))
        v->on = 0;
}

/* ----------------------------------------------------------------- render --- */
static float gain_now;

void drum_silence(void)
{
    uint32_t i;
    for (i = 0; i < NINST; i++) {
        ins[i].v.on = 0;
        ins[i].tail.on = 0;
        ins[i].ic1 = ins[i].ic2 = 0.0f;
    }
}

static ctl_t ctl[NINST];

void drum_trigger(uint32_t inst, float vel, float semis)
{
    if (inst >= NINST)
        return;
    if (drum_engine[inst] == ENG_MEMBRANE) {
        decode(inst, &ctl[inst]);
        hit_start(inst, vel, semis, &ctl[inst]);
    } else {
        drum_hit_vel[inst] = vel;
        drum_hits[inst]++;
    }
}

void drum_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    float mix[CB], buf[CB];
    float gain = (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f;
    uint32_t i, k, done;
    for (done = 0; done < n; done += CB) {
        while (hit_r != hit_w) {       /* the keys' hits: the knobs' values, no locks */
            hit_t h = hitq[hit_r % NHIT];
            drum_lock_mask[h.inst] = 0;
            drum_trigger(h.inst, h.vel, h.semis);
            hit_r++;
        }
        seq_block(CB);                 /* the sequencer's hits in this block */
        for (k = 0; k < CB; k++)
            mix[k] = 0.0f;
        for (i = 0; i < NINST; i++) {
            inst_t *s = &ins[i];
            ctl_t *c = &ctl[i];
            if (!s->v.on && !s->tail.on)
                continue;
            if ((done & 63u) == 0u)    /* the knobs, read again every 64 samples */
                decode(i, c);
            for (k = 0; k < CB; k++)
                buf[k] = 0.0f;
            if (s->v.on) {
                if (c->model == MODEL_808)
                    s->v.f_cur += (s->f_tgt - s->v.f_cur) * c->glide_k;
                voice_block(&s->v, c, buf);
            }
            if (s->tail.on)
                voice_block(&s->tail, c, buf);
            for (k = 0; k < CB; k++) {
                float x = buf[k];
                if (c->fmode) {        /* the filter: a state-variable filter (trapezoidal) */
                    float v3 = x - s->ic2, v1 = c->fa1 * s->ic1 + c->fa2 * v3, v2 = s->ic2 + c->fa2 * s->ic1 + c->fa3 * v3;
                    s->ic1 = 2.0f * v1 - s->ic1;
                    s->ic2 = 2.0f * v2 - s->ic2;
                    x = c->fmode == 1 ? v2 : x - c->fk * v1 - v2;
                }
                if (c->drive > 0.0f) {  /* the drive: dry / wet into a biased tanh */
                    float w = fm_tanhf(c->drive_g * x + c->drive_bias) - c->drive_off;
                    x += c->drive * (0.75f * w - x);
                }
                mix[k] += x * 1.3f;
            }
            s->ic1 = fm_flush(s->ic1);
            s->ic2 = fm_flush(s->ic2);
        }
        for (k = 0; k < CB; k++) {
            float y;
            gain_now += (gain - gain_now) * 0.004f;   /* MASTER glides: no step at a block's edge */
            y = fm_tanhf(mix[k]) * gain_now;
            lr[2 * (done + k)] = (int32_t)y;
            lr[2 * (done + k) + 1] = (int32_t)y;
        }
    }
}
