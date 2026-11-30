/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's sound (an -O2 unit, fm1.toml o2): the seven engines (MEMBRANE, CLAP, SNARE, METAL, TRASH, RISER, BASS),
 * a filter and a drive on each instrument, the mix. Single-precision floats only (the FM-1's FPU). */
#include "drum.h"
#include "fastmath.h"
#include "seq.h"
#include "fx.h"

#define SR 44100.0f
#define CB 16u                         /* control block: envelopes every CB samples, lines between */
#define TAIL_S 0.006f                  /* a retriggered hit fades out over this while the new one starts */
#define TWO_PI 6.2831853f

volatile uint8_t drum_param[NINST][NPARAM];
const uint8_t drum_engine[NINST] = {ENG_MEMBRANE, ENG_MEMBRANE, ENG_MEMBRANE, ENG_CLAP, ENG_SNARE, ENG_METAL,
                                    ENG_METAL, ENG_METAL, ENG_TRASH, ENG_RISER, ENG_BASS};
volatile uint32_t drum_hits[NINST];
volatile float drum_hit_vel[NINST];
volatile uint16_t drum_lock_mask[NINST];
volatile uint8_t drum_lock_val[NINST][NLOCKP];
volatile uint8_t drum_in_vel[NINST];
volatile int16_t drum_mod[NINST][NPARAM];

static const uint8_t DEFAULTS[NINST][NPARAM] = {
    {40, 50, 20, 0, 55, 70, 40, 60, 64, 20, 30, 0},       /* KICK: tune click body model | decay pitch ptime curve */
    {80, 15, 10, 127, 85, 30, 50, 40, 64, 10, 45, 0},     /* 808 */
    {60, 40, 25, 64, 50, 35, 45, 40, 64, 20, 20, 15},      /* TOM */
    {70, 64, 50, 50, 50, 70, 30, 0, 64, 10, 20, 30},       /* CLAP: tone hands spread room | decay snap curve attack */
    {60, 50, 75, 70, 45, 55, 40, 40, 64, 10, 25, 10},      /* SNARE: tune body noise snappy | bdec ndec pitch ptime */
    {64, 50, 80, 30, 45, 0, 0, 127, 64, 10, 10, 20},        /* C.HAT: tune metal color noise | decay att hold choke */
    {64, 50, 75, 35, 60, 0, 10, 127, 64, 10, 10, 25},       /* O.HAT */
    {50, 80, 60, 50, 60, 5, 10, 0, 64, 10, 15, 40},         /* CYMBAL */
    {70, 70, 50, 60, 50, 40, 50, 0, 64, 20, 40, 0},        /* LO-FI: tune bits rate chaos | decay drop stutter gate */
    {50, 20, 90, 80, 64, 70, 40, 0, 64, 10, 20, 35},       /* RISER: source start end sweep | length curve tail att */
    {40, 60, 70, 40, 0, 60, 0, 40, 30, 40, 40, 0},        /* BASS: wave cutoff reso accent | att dec sus rel |
                                                             * slide drive sub chorus */
};
const uint8_t drum_def_vel[NINST] = {110, 110, 100, 105, 105, 95, 95, 90, 95, 100, 105};

void drum_default_inst(uint32_t inst)
{
    uint32_t j;
    for (j = 0; j < NPARAM; j++)
        drum_param[inst][j] = DEFAULTS[inst][j];
    drum_in_vel[inst] = drum_def_vel[inst];
}

void drum_defaults(void)
{
    uint32_t i;
    for (i = 0; i < NINST; i++)
        drum_default_inst(i);
}

/* ------------------------------------------------------------------ hits --- */
typedef struct { uint8_t inst, held; float vel, semis; } hit_t;
#define NHIT 32u
static hit_t hitq[NHIT];
static volatile uint32_t hit_w, hit_r;
static volatile uint32_t rel_req[NINST];   /* a key let go: counts up (the main loop), seen by the render */
static uint32_t rel_seen[NINST];

static void hit_q(uint32_t inst, float vel, float semis, int held)
{
    uint32_t w = hit_w;
    if (inst >= NINST || w - hit_r >= NHIT)
        return;
    hitq[w % NHIT].inst = (uint8_t)inst;
    hitq[w % NHIT].held = (uint8_t)held;
    hitq[w % NHIT].vel = fm_clampf(vel, 0.0f, 1.0f);
    hitq[w % NHIT].semis = semis;
    hit_w = w + 1u;
}

void drum_hit(uint32_t inst, float vel, float semis) { hit_q(inst, vel, semis, 0); }
void drum_hit_held(uint32_t inst, float vel, float semis) { hit_q(inst, vel, semis, 1); }
void drum_release(uint32_t inst)
{
    if (inst < NINST)
        rel_req[inst]++;
}

static void cat(char *d, const char *s)
{
    while (*d)
        d++;
    while ((*d++ = *s++) != 0)
        ;
}

void drum_wave_name(uint32_t v, char *out)
{
    static const char *const W[4] = {"SINE", "SAW", "SQR", "NOISE"}, *const S[4] = {"SN", "SW", "SQ", "NZ"};
    uint32_t seg = v * 3u / 127u, at = v * 3u % 127u;   /* (where in the segment, 0..126) */
    const char *a = W[seg > 3u ? 3u : seg], *b = W[seg + 1u > 3u ? 3u : seg + 1u];
    out[0] = 0;
    if (seg >= 3u || at < 13u) {       /* (near a wave: its name) */
        cat(out, a);
    } else if (at > 114u) {
        cat(out, b);
    } else {                           /* (between: short, to fit a card) */
        cat(out, S[seg]);
        cat(out, ">");
        cat(out, S[seg + 1u > 3u ? 3u : seg + 1u]);
    }
}

/* ------------------------------------------------------- parameter maps --- */
static inline float u7(uint32_t v) { return (float)v * (1.0f / 127.0f); }
static float rexp(float lo, float hi, float x) { return lo * fm_powf(hi / lo, x); }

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

float filt_hz(uint32_t v)
{
    if (v < 60u)                       /* left: low-pass, closing from 20 kHz to 60 Hz */
        return -rexp(20000.0f, 60.0f, (float)(60u - v) / 60.0f);
    if (v > 67u)                       /* right: high-pass, opening from 20 Hz to 8 kHz */
        return rexp(20.0f, 8000.0f, (float)(v - 67u) / 60.0f);
    return 0.0f;
}

static float metal_decay(uint32_t inst, uint32_t v)
{
    float d = u7(v);
    return inst == I_CH ? rexp(0.02f, 0.5f, d) : inst == I_OH ? rexp(0.1f, 2.0f, d) : rexp(0.3f, 4.8f, d);
}

static float step_s(void) { return 60.0f / ((float)song.bpm * 4.0f); }
/* CLAP's CURVE: the room's tail as exp(-6.9 x^k): k under 1 a long soft tail, over 1 held then cut (gated) */
static float clap_curve(uint32_t v) { return 0.4f + 3.6f * u7(v) * u7(v); }
static float b_attack(uint32_t v) { float a = u7(v); return 0.001f + 1.5f * a * a; }
static float b_decay(uint32_t v) { return rexp(0.03f, 3.0f, u7(v)); }
static float b_release(uint32_t v) { return rexp(0.01f, 3.0f, u7(v)); }
static uint32_t riser_steps(uint32_t v) { return 1u + (v * 15u + 63u) / 127u; }

void drum_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    static const char *const NAMES[ENG_NONE][NPARAM] = {
        {"TUNE", "CLICK", "BODY", "MODEL", "DECAY", "PITCH", "P.TIME", "CURVE", "FILTER", "RESO", "DRIVE", "CHORUS"},
        {"TONE", "HANDS", "SPREAD", "ROOM", "DECAY", "SNAP", "CURVE", "ATTACK", "FILTER", "RESO", "DRIVE", "CHORUS"},
        {"TUNE", "BODY", "NOISE", "SNAPPY", "B.DECAY", "N.DECAY", "PITCH", "P.TIME", "FILTER", "RESO", "DRIVE", "CHORUS"},
        {"TUNE", "METAL", "COLOR", "NOISE", "DECAY", "ATTACK", "HOLD", "CHOKE", "FILTER", "RESO", "DRIVE", "CHORUS"},
        {"TUNE", "BITS", "RATE", "CHAOS", "DECAY", "DROP", "STUTTER", "GATE", "FILTER", "RESO", "RING", "CHORUS"},
        {"SOURCE", "START", "END", "SWEEP", "LENGTH", "CURVE", "TAIL", "ATTACK", "FILTER", "RESO", "DRIVE", "CHORUS"},
        {"WAVE", "CUTOFF", "RESO", "ACCENT", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "SLIDE", "DRIVE", "SUB", "CHORUS"},
    };
    uint32_t e = drum_engine[inst], v = pv[p];
    int model = model_of(pv[P_MODEL]);
    o->name = NAMES[e][p];
    o->kind = K_PCT;
    o->val = (float)v;
    if (p == P_FILTER && e != ENG_BASS) {
        o->kind = K_FILTER;
        o->val = filt_hz(v);
        return;
    }
    switch (e) {
    case ENG_MEMBRANE:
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
        break;
    case ENG_CLAP:
        if (p == 0) { o->kind = K_HZ; o->val = rexp(600.0f, 3000.0f, u7(v)); }
        else if (p == 1) { o->kind = K_NUM; o->val = (float)(1u + v * 5u / 127u); }
        else if (p == 2) { o->kind = K_TIME; o->val = 0.004f + 0.022f * u7(v); }
        else if (p == 4) { o->kind = K_TIME; o->val = rexp(0.05f, 0.8f, u7(v)); }
        else if (p == 5) { o->kind = K_TIME; o->val = 0.010f * (1.0f - 0.85f * u7(v)); }
        else if (p == 7) { o->kind = K_TIME; o->val = 0.01f * u7(v); }
        break;
    case ENG_SNARE:
        if (p == 0) { o->kind = K_HZ; o->val = rexp(120.0f, 300.0f, u7(v)); }
        else if (p == 3) { o->kind = K_HZ; o->val = rexp(400.0f, 8000.0f, u7(v)); }
        else if (p == 4) { o->kind = K_TIME; o->val = rexp(0.04f, 0.6f, u7(v)); }
        else if (p == 5) { o->kind = K_TIME; o->val = rexp(0.05f, 0.9f, u7(v)); }
        else if (p == 7) { o->kind = K_TIME; o->val = rexp(0.002f, 0.08f, u7(v)); }
        break;
    case ENG_METAL:
        if (p == 0) { o->kind = K_HZ; o->val = 205.3f * rexp(0.5f, 2.0f, u7(v)); }
        else if (p == 2) { o->kind = K_HZ; o->val = rexp(3000.0f, 12000.0f, u7(v)); }
        else if (p == 4) { o->kind = K_TIME; o->val = metal_decay(inst, v); }
        else if (p == 5) { o->kind = K_TIME; o->val = 0.02f * u7(v); }
        else if (p == 6) { o->kind = K_TIME; o->val = 0.2f * u7(v); }
        else if (p == 7) { o->kind = K_ONOFF; o->val = v >= 64u ? 1.0f : 0.0f; }
        break;
    case ENG_TRASH:
        if (p == 0) { o->kind = K_HZ; o->val = 205.3f * rexp(0.5f, 2.0f, u7(v)); }
        else if (p == 1) { o->kind = K_BITS; o->val = (float)(16 - (int)(14.0f * u7(v) + 0.5f)); }
        else if (p == 2) { o->kind = K_X; o->val = (float)(1 + (int)(31.0f * u7(v) * u7(v))); }
        else if (p == 4) { o->kind = K_TIME; o->val = rexp(0.05f, 3.0f, u7(v)); }
        else if (p == 7) { o->kind = v ? K_TIME : K_ONOFF; o->val = v ? 0.02f + 2.0f * (1.0f - u7(v)) : 0.0f; }
        break;
    case ENG_RISER:
        if (p == 1 || p == 2) { o->kind = K_HZ; o->val = rexp(50.0f, 2000.0f, u7(v)); }
        else if (p == 4) { o->kind = K_STEPS; o->val = (float)riser_steps(v); }
        else if (p == 6) { o->kind = K_TIME; o->val = 0.02f + 2.0f * u7(v) * u7(v); }
        break;
    case ENG_BASS:
        if (p == B_WAVE) { o->kind = K_WAVE; }
        else if (p == B_CUTOFF) { o->kind = K_HZ; o->val = rexp(40.0f, 16000.0f, u7(v)); }
        else if (p == B_ATTACK) { o->kind = K_TIME; o->val = b_attack(v); }
        else if (p == B_DECAY) { o->kind = K_TIME; o->val = b_decay(v); }
        else if (p == B_RELEASE) { o->kind = K_TIME; o->val = b_release(v); }
        else if (p == B_SLIDE) { o->kind = K_TIME; o->val = 0.25f * u7(v) * u7(v); }
        break;
    }
}

/* ------------------------------------------------------------------ voices --- */
typedef struct {
    uint8_t on;
    uint32_t t;                        /* samples since the hit */
    float vel;
    float ph[6];                       /* oscillators, in turns */
    float f_cur, f_tgt;                /* the pitch before its envelope (glides) */
    float amp, hz, amp2;               /* at the start of the control block */
    float c_imp, c_noise, c_ping, ping_ph, noise_prev;
    uint32_t rnd;
    float fade, fade_step;
    float z1, z2, z3, z4;              /* filter states */
    float burst[6], tail;              /* CLAP: each hand's envelope, the room's */
    float jit[6];                      /* CLAP: when each hand starts (samples) */
    float hold;                        /* TRASH / BASS crush: the held sample */
    uint32_t cnt;
    float chaos_f, chaos_r;            /* TRASH: this hit's random pitch and ring */
    uint8_t alt;                       /* TRASH: this hit is the other sound */
    float gate_s;                      /* BASS: the note held for this long (seconds; 1e9: until its key is let go) */
} voice_t;
float drum_gate[NINST];                /* the next hit's gate (the sequencer's step and ties; -1 a key's), then 0 */

typedef struct {
    int eng, model;
    /* the instrument's chain: the filter, the drive */
    int fmode;                         /* 0 off, 1 low-pass, 2 high-pass */
    float fa1, fa2, fa3, fk;
    float drive, drive_g, drive_bias, drive_off;
    /* the engines' values */
    float decay_s, k_shape, pamt_oct, ptime_s, glide_k;
    float click, w_imp, w_noise, w_ping, body;           /* MEMBRANE */
    float bp1, bp2, bp3, bpk;                            /* a band-pass: CLAP's tone, METAL's colour */
    float hands, spread, room, snap_k, curve_k, att_n;   /* CLAP */
    float f0, ratio, body_mix, noise_mix, hp_a, bdec, ndec;     /* SNARE */
    float scale, metal, noise, hold_n, choke;            /* METAL */
    float bits_q, rate_n, chaos, drop, stutter, gate_s, ring;  /* TRASH */
    float src, f_start, f_end, sweep, len_s, curve, tail_s, att;   /* RISER */
    float wave, cut, reso, accent, slide_k, sub, sus, att_s, rel_s;  /* BASS */
} ctl_t;

typedef struct {
    voice_t v, tail;
    float ic1, ic2;                    /* the chain's filter */
} inst_t;

static inst_t ins[NINST];
static ctl_t ctl[NINST];

static inline float noise(voice_t *v)
{
    v->rnd = v->rnd * 1664525u + 1013904223u;
    return (float)(int32_t)v->rnd * (1.0f / 2147483648.0f);
}

static void svf_coef(float fc, float k, float *a1, float *a2, float *a3)
{
    float g = fm_tanf(3.14159265f * fm_clampf(fc, 20.0f, 0.45f * SR) / SR);
    *a1 = 1.0f / (1.0f + g * (g + k));
    *a2 = g * *a1;
    *a3 = g * *a2;
}

/* one sample through a state-variable filter (trapezoidal): returns low-pass, band-pass in *bp */
static inline float svf(float x, float *s1, float *s2, float a1, float a2, float a3, float *bp)
{
    float v3 = x - *s2, v1 = a1 * *s1 + a2 * v3, v2 = *s2 + a2 * *s1 + a3 * v3;
    *s1 = 2.0f * v1 - *s1;
    *s2 = 2.0f * v2 - *s2;
    *bp = v1;
    return v2;
}

/* the parameters a control block uses, decoded from the bytes */
static void decode(uint32_t i, ctl_t *c)
{
#define PV(p) drum_eff(i, (p))
#define PF(p) u7(drum_eff(i, (p)))
    float f;
    c->eng = drum_engine[i];
    c->model = model_of(PV(P_MODEL));
    /* the chain: the filter and the drive (BASS: drive, crush, sub on FX; its filter is its own) */
    c->fmode = 0;
    c->drive = 0.0f;
    if (c->eng != ENG_BASS) {
        f = filt_hz(PV(P_FILTER));
        c->fmode = f < 0.0f ? 1 : f > 0.0f ? 2 : 0;
        c->fk = 2.0f - 1.9f * PF(P_RESO);
        if (c->fmode)
            svf_coef(fm_fabsf(f), c->fk, &c->fa1, &c->fa2, &c->fa3);
        if (c->eng != ENG_TRASH)
            c->drive = PF(P_DRIVE);
    } else {
        c->drive = PF(B_DRIVE);
    }
    c->drive_g = 1.0f + 24.0f * c->drive * c->drive;
    c->drive_bias = 0.25f * c->drive;  /* a little asymmetry: even harmonics, the analogue's warmth */
    c->drive_off = fm_tanhf(c->drive_bias);
    switch (c->eng) {
    case ENG_MEMBRANE: {
        float u;
        c->decay_s = m_decay(c->model, PV(P_DECAY));
        c->k_shape = c->model == MODEL_808 ? 1.3f : 1.0f + 2.0f * PF(P_CURVE);
        c->pamt_oct = PF(P_PAMT) * (c->model == MODEL_KICK ? 6.0f : c->model == MODEL_TOM ? 2.5f : 4.0f);
        c->ptime_s = m_ptime(PV(P_PTIME));
        c->glide_k = 1.0f;
        if (c->model == MODEL_808) {
            float gs = m_glide(PV(P_CURVE));
            c->glide_k = gs < 0.001f ? 1.0f : 1.0f - fm_expf(-(float)CB / (gs * SR));
        }
        c->click = PF(P_CLICK);
        u = c->click * 2.0f;           /* the click's type: impulse -> noise -> ping */
        c->w_imp = u < 1.0f ? 1.0f - u : 0.0f;
        c->w_noise = u < 1.0f ? u : 2.0f - u;
        c->w_ping = u > 1.0f ? u - 1.0f : 0.0f;
        c->body = PF(P_BODY);
        break;
    }
    case ENG_CLAP:
        svf_coef(rexp(600.0f, 3000.0f, PF(0)), 1.2f, &c->bp1, &c->bp2, &c->bp3);
        c->hands = (float)(1u + PV(1) * 5u / 127u);
        c->spread = (0.004f + 0.022f * PF(2)) * SR;
        c->room = 0.6f * PF(3);
        c->decay_s = rexp(0.05f, 0.8f, PF(4));
        c->snap_k = fm_expf(-1.0f / (0.010f * (1.0f - 0.85f * PF(5)) * SR / 2.3f));
        c->curve_k = clap_curve(PV(6));
        c->att_n = 0.01f * PF(7) * SR;
        break;
    case ENG_SNARE:
        c->f0 = rexp(120.0f, 300.0f, PF(0));
        c->ratio = 1.5f + 0.8f * PF(1);
        c->body_mix = 0.3f + 0.5f * PF(1);
        c->noise_mix = PF(2);
        c->hp_a = 1.0f / (1.0f + TWO_PI * rexp(400.0f, 8000.0f, PF(3)) / SR);
        c->bdec = rexp(0.04f, 0.6f, PF(4));
        c->ndec = rexp(0.05f, 0.9f, PF(5));
        c->pamt_oct = PF(6);
        c->ptime_s = rexp(0.002f, 0.08f, PF(7));
        break;
    case ENG_METAL:
    case ENG_TRASH:
        c->scale = rexp(0.5f, 2.0f, PF(0));
        if (c->eng == ENG_METAL) {
            c->metal = PF(1);
            svf_coef(rexp(3000.0f, 12000.0f, PF(2)), 1.0f, &c->bp1, &c->bp2, &c->bp3);
            c->noise = PF(3);
            c->decay_s = metal_decay(i, PV(4));
            c->att_n = 0.02f * PF(5) * SR;
            c->hold_n = 0.2f * PF(6) * SR;
            c->choke = PV(7) >= 64u ? 1.0f : 0.0f;
        } else {
            c->metal = 0.5f;
            svf_coef(6000.0f, 1.2f, &c->bp1, &c->bp2, &c->bp3);
            c->noise = 0.3f;
            c->bits_q = fm_exp2f(16.0f - 14.0f * PF(1)) * 0.5f;
            c->rate_n = 1.0f + 31.0f * PF(2) * PF(2);
            c->chaos = PF(3);
            c->decay_s = rexp(0.05f, 3.0f, PF(4));
            c->drop = PF(5);
            c->stutter = PF(6);
            c->gate_s = PV(7) ? 0.02f + 2.0f * (1.0f - PF(7)) : 0.0f;
            c->ring = PF(P_DRIVE);
            c->att_n = 0.0f;
            c->hold_n = 0.0f;
        }
        break;
    case ENG_RISER:
        c->src = PF(0);
        c->f_start = rexp(50.0f, 2000.0f, PF(1));
        c->f_end = rexp(50.0f, 2000.0f, PF(2));
        c->sweep = PF(3);
        c->len_s = (float)riser_steps(PV(4)) * step_s();
        c->curve = 0.5f + 3.0f * PF(5);
        c->tail_s = 0.02f + 2.0f * PF(6) * PF(6);
        c->att = PF(7);
        break;
    case ENG_BASS:
        c->wave = PF(B_WAVE);
        c->cut = rexp(40.0f, 16000.0f, PF(B_CUTOFF));
        c->reso = PF(B_RESO);
        c->accent = PF(B_ACCENT);
        c->att_s = b_attack(PV(B_ATTACK));
        c->decay_s = b_decay(PV(B_DECAY));
        c->sus = PF(B_SUSTAIN);
        c->rel_s = b_release(PV(B_RELEASE));
        {
            float gs = 0.25f * PF(B_SLIDE) * PF(B_SLIDE);
            c->slide_k = gs < 0.001f ? 1.0f : 1.0f - fm_expf(-(float)CB / (gs * SR));
        }
        c->sub = PF(B_SUB);
        break;
    }
#undef PV
#undef PF
}

/* ---------------------------------------------------------- the hit starts --- */
static float base_freq(uint32_t i, const ctl_t *c)
{
    switch (c->eng) {
    case ENG_MEMBRANE: return m_freq(c->model, drum_eff(i, P_TUNE));
    case ENG_SNARE: return c->f0;
    case ENG_BASS: return 65.406f;     /* C2: ARP and the steps transpose it */
    default: return 1.0f;
    }
}

static void hit_start(uint32_t i, float vel, float semis, const ctl_t *c)
{
    inst_t *s = &ins[i];
    voice_t *v = &s->v;
    uint32_t k;
    float tgt = base_freq(i, c) * fm_exp2f(semis / 12.0f);
    int glides = (c->eng == ENG_MEMBRANE && c->model == MODEL_808 && c->glide_k < 1.0f) ||
                 (c->eng == ENG_BASS && c->slide_k < 1.0f);
    int legato = v->on && glides;
    float from = v->f_cur;             /* glides go from the last pitch, however long ago it was played */
    if (v->on && !legato) {            /* the old hit fades out beside the new one */
        s->tail = *v;
        s->tail.fade = 1.0f;
        s->tail.fade_step = 1.0f / (TAIL_S * SR);
    }
    if (!legato) {
        for (k = 0; k < 6u; k++)
            v->ph[k] = 0.0f;
        v->f_cur = glides && from > 0.0f ? from : tgt;
        v->amp = v->amp2 = 0.0f;
        v->hz = tgt;
        v->z1 = v->z2 = v->z3 = v->z4 = 0.0f;
    }
    v->f_tgt = tgt;
    v->on = 1;
    v->t = 0;
    v->gate_s = drum_gate[i] < 0.0f ? 1e9f : drum_gate[i] > 0.0f ? drum_gate[i] : step_s();
    drum_gate[i] = 0.0f;
    v->vel = vel;
    v->c_imp = v->c_noise = v->c_ping = 1.0f;
    v->ping_ph = 0.0f;
    v->noise_prev = 0.0f;
    v->rnd = v->rnd ? v->rnd : 0x1234567u + i * 977u;
    v->fade = 1.0f;
    v->fade_step = 0.0f;
    v->cnt = 0;
    v->hold = 0.0f;
    if (c->eng == ENG_CLAP) {          /* the hands: when each starts, a little loose (as hands are) */
        for (k = 0; k < 6u; k++) {
            v->burst[k] = 0.0f;
            v->jit[k] = (float)k * c->spread * (1.0f + 0.15f * noise(v));
        }
        v->tail = 0.0f;
    }
    if (c->eng == ENG_TRASH) {         /* chaos: every hit a little (or a lot) different */
        v->chaos_f = 1.0f + c->chaos * (noise(v) * 0.6f);
        v->chaos_r = 300.0f + 2000.0f * c->chaos * (0.5f + 0.5f * noise(v));
        v->alt = noise(v) < c->chaos * 0.6f - 0.3f;
    }
    if (i == I_CH && c->choke > 0.0f && ctl[I_OH].choke > 0.0f && ins[I_OH].v.on) {   /* the closed hat chokes the open */
        ins[I_OH].v.fade_step = 1.0f / (0.004f * SR);
    }
    drum_hit_vel[i] = vel;
    drum_hits[i]++;
}

/* ---------------------------------------------------------------- MEMBRANE --- */
static void membrane_at(const voice_t *v, const ctl_t *c, float t, float *amp, float *hz)
{
    float x = t / c->decay_s, velb = 0.6f + 0.4f * v->vel;
    *amp = x > 1.6f ? 0.0f : fm_expf(-6.9f * (c->k_shape == 1.0f ? x : fm_powf(x, c->k_shape)));
    *amp *= v->vel * (0.3f + 0.7f * v->vel);
    *hz = v->f_cur * fm_exp2f(c->pamt_oct * velb * fm_expf(-t / c->ptime_s));
}

static void membrane_block(voice_t *v, const ctl_t *c, float *buf)
{
    static const float K_IMP = 0.9449f, K_NOISE = 0.99548f, K_PING = 0.99717f;   /* 0.4, 5, 8 ms */
    float amp1, hz1, damp, dhz, amp = v->amp, hz = v->hz, cl = c->click * (0.4f + 0.6f * v->vel);
    float fold = 0.25f * (1.0f + 6.0f * c->body), ping_inc = 2400.0f / SR;
    uint32_t k;
    if (c->model == MODEL_808)
        v->f_cur += (v->f_tgt - v->f_cur) * c->glide_k;
    membrane_at(v, c, (float)(v->t + CB) / SR, &amp1, &hz1);
    damp = (amp1 - amp) * (1.0f / CB);
    dhz = (hz1 - hz) * (1.0f / CB);
    for (k = 0; k < CB; k++) {
        float s, y, n, click, a = amp;
        uint32_t t = v->t + k;
        if (t < 13u)                   /* a 0.3 ms ramp: no click at the very start, the punch stays */
            a *= (float)t * (1.0f / 13.0f);
        v->ph[0] += hz / SR;
        v->ph[0] -= (float)(int)v->ph[0];
        s = fm_sin_turns(v->ph[0]);
        y = s + c->body * (fm_sin_turns(fold * s) - s);
        n = noise(v);
        click = c->w_imp * v->c_imp + c->w_noise * (n - v->noise_prev) * 0.7f * v->c_noise
              + c->w_ping * fm_sin_turns(v->ping_ph) * v->c_ping;
        v->noise_prev = n;
        v->ping_ph += ping_inc;
        v->ping_ph -= (float)(int)v->ping_ph;
        v->c_imp *= K_IMP;
        v->c_noise *= K_NOISE;
        v->c_ping *= K_PING;
        buf[k] += (y * a + click * cl * 0.8f) * v->fade;
        amp += damp;
        hz += dhz;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    v->amp = amp1;
    v->hz = hz1;
    if (v->fade <= 0.0f || ((float)v->t > c->decay_s * 1.6f * SR && v->c_noise < 0.001f))
        v->on = 0;
}

/* -------------------------------------------------------------------- CLAP --- */
static void clap_block(voice_t *v, const ctl_t *c, float *buf)
{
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

/* ------------------------------------------------------------------- SNARE --- */
static void snare_block(voice_t *v, const ctl_t *c, float *buf)
{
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

/* ------------------------------------------------------------ METAL, TRASH --- */
static const float METAL_HZ[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};   /* the 808's six squares */

static float metal_env(const voice_t *v, const ctl_t *c, float t)
{
    float n = t * SR, x;
    if (c->att_n > 1.0f && n < c->att_n)
        return n / c->att_n;
    n -= c->att_n;
    if (n < c->hold_n)
        return 1.0f;
    x = (n - c->hold_n) / SR / c->decay_s;
    (void)v;
    return x > 1.6f ? 0.0f : fm_expf(-6.9f * x);
}

static void metal_block(voice_t *v, const ctl_t *c, float *buf)
{
    float t1 = (float)(v->t + CB) / SR, e1, de, e = v->amp, lvl = v->vel * (0.3f + 0.7f * v->vel), inc[6], bp, pitch = 1.0f;
    float n_mix = c->noise, ring_inc = 0.0f;
    uint32_t k, j;
    int trash = c->eng == ENG_TRASH;
    e1 = metal_env(v, c, t1);
    if (trash) {
        pitch = v->chaos_f * fm_exp2f(-c->drop * 3.0f * (1.0f - fm_expf(-t1 / 0.2f)));
        if (v->alt)
            n_mix = 0.9f;
        if (c->stutter > 0.0f && t1 > 0.03f) {   /* chopped into a stutter */
            float period = 0.09f * (1.0f - c->stutter) + 0.012f;
            if (((uint32_t)(t1 / period)) & 1u)
                e1 = 0.0f;
        }
        if (c->gate_s > 0.0f && t1 > c->gate_s)
            e1 = 0.0f;
        ring_inc = v->chaos_r / SR;
    }
    de = (e1 - e) * (1.0f / CB);
    for (j = 0; j < 6u; j++)           /* METAL spreads the ratios apart, toward a bell */
        inc[j] = METAL_HZ[j] * c->scale * pitch * (1.0f + c->metal * 0.5f * (float)j / 5.0f * (float)j / 5.0f) / SR;
    for (k = 0; k < CB; k++) {
        float sq = 0.0f, y, n = noise(v);
        for (j = 0; j < 6u; j++) {
            v->ph[j] += inc[j];
            v->ph[j] -= (float)(int)v->ph[j];
            sq += v->ph[j] < 0.5f ? 1.0f : -1.0f;
        }
        y = sq * (1.0f / 6.0f) * (1.0f - n_mix) + n * n_mix;
        (void)svf(y, &v->z1, &v->z2, c->bp1, c->bp2, c->bp3, &bp);
        y = bp - v->z3;                /* and a high-pass under it */
        v->z3 += 0.08f * (bp - v->z3);
        if (trash) {
            if (++v->cnt >= (uint32_t)c->rate_n) {   /* the rate: a sample held for so many */
                v->cnt = 0;
                v->hold = (float)(int)(y * c->bits_q) / c->bits_q;
            }
            y = v->hold;
            v->ping_ph += ring_inc;
            v->ping_ph -= (float)(int)v->ping_ph;
            y *= 1.0f - c->ring + c->ring * fm_sin_turns(v->ping_ph);
        }
        buf[k] += y * 2.5f * e * lvl * v->fade;
        e += de;
        v->fade -= v->fade_step;
        if (v->fade < 0.0f)
            v->fade = 0.0f;
    }
    v->t += CB;
    v->amp = e1;
    if (v->fade <= 0.0f || ((float)v->t > c->att_n + c->hold_n + c->decay_s * 1.6f * SR) ||
        (trash && c->gate_s > 0.0f && t1 > c->gate_s))
        v->on = 0;
}

/* ------------------------------------------------------------------- RISER --- */
static void riser_block(voice_t *v, const ctl_t *c, float *buf)
{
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

/* -------------------------------------------------------------------- BASS --- */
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

/* BASS's envelope at t seconds: ATTACK, DECAY to SUSTAIN while the note is held, then RELEASE from where it was */
static float b_env(const voice_t *v, const ctl_t *c, float t)
{
    float g = v->gate_s, e;
    float held = t < g ? t : g;
    e = held < c->att_s ? held / c->att_s :
        c->sus + (1.0f - c->sus) * fm_expf(-6.9f * (held - c->att_s) / c->decay_s);
    if (t > g)
        e *= fm_expf(-6.9f * (t - g) / c->rel_s);
    return e;
}

static void bass_block(voice_t *v, const ctl_t *c, float *buf)
{
    float t1 = (float)(v->t + CB) / SR, e1, de, e = v->amp, a1, a2, a3, bp, dt, cut;
    /* ACCENT: the loud steps (velocity over ~70 %) brighter and louder, the more the higher; the quiet ones none */
    float acc = c->accent * fm_clampf((v->vel - 0.6f) * 3.0f, 0.0f, 1.0f);
    float lvl = v->vel * (0.5f + 0.5f * v->vel) * (1.0f + 0.5f * acc);
    uint32_t k;
    v->f_cur += (v->f_tgt - v->f_cur) * c->slide_k;
    e1 = b_env(v, c, t1);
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

static void voice_block(voice_t *v, const ctl_t *c, float *buf)
{
    switch (c->eng) {
    case ENG_MEMBRANE: membrane_block(v, c, buf); break;
    case ENG_CLAP: clap_block(v, c, buf); break;
    case ENG_SNARE: snare_block(v, c, buf); break;
    case ENG_METAL:
    case ENG_TRASH: metal_block(v, c, buf); break;
    case ENG_RISER: riser_block(v, c, buf); break;
    case ENG_BASS: bass_block(v, c, buf); break;
    default: v->on = 0;
    }
}

/* -------------------------------------------------------- the screen's shape --- */
float drum_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    float d, a;
    int model = model_of(pv[P_MODEL]);
    *pitch = 0.0f;
    switch (drum_engine[inst]) {
    case ENG_MEMBRANE: {
        float k = model == MODEL_808 ? 1.3f : 1.0f + 2.0f * u7(pv[P_CURVE]), x;
        d = m_decay(model, pv[P_DECAY]);
        *span = d * 1.2f;
        x = t / d;
        *pitch = u7(pv[P_PAMT]) * fm_expf(-t / m_ptime(pv[P_PTIME]));
        return x > 1.6f ? 0.0f : fm_expf(-6.9f * fm_powf(x, k));
    }
    case ENG_CLAP: {
        float sp = 0.004f + 0.022f * u7(pv[2]), sn = 0.010f * (1.0f - 0.85f * u7(pv[5]));
        uint32_t h = 1u + pv[1] * 5u / 127u, j;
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
    case ENG_SNARE: {
        float bd = rexp(0.04f, 0.6f, u7(pv[4])), nd = rexp(0.05f, 0.9f, u7(pv[5]));
        *span = fm_maxf(bd, nd) * 1.2f;
        *pitch = u7(pv[6]) * fm_expf(-t / rexp(0.002f, 0.08f, u7(pv[7])));
        return fm_maxf(fm_expf(-6.9f * t / bd), u7(pv[2]) * fm_expf(-6.9f * t / nd));
    }
    case ENG_METAL: {
        float at = 0.02f * u7(pv[5]), ho = 0.2f * u7(pv[6]);
        d = metal_decay(inst, pv[4]);
        *span = at + ho + d * 1.2f;
        if (t < at)
            return t / at;
        if (t < at + ho)
            return 1.0f;
        return fm_expf(-6.9f * (t - at - ho) / d);
    }
    case ENG_TRASH:
        d = rexp(0.05f, 3.0f, u7(pv[4]));
        *span = d * 1.2f;
        *pitch = u7(pv[5]) * (1.0f - fm_expf(-t / 0.2f));
        a = fm_expf(-6.9f * t / d);
        if (pv[6] && t > 0.03f) {
            float period = 0.09f * (1.0f - u7(pv[6])) + 0.012f;
            if (((uint32_t)(t / period)) & 1u)
                a = 0.0f;
        }
        if (pv[7] && t > 0.02f + 2.0f * (1.0f - u7(pv[7])))
            a = 0.0f;
        return a;
    case ENG_RISER: {
        float len = (float)riser_steps(pv[4]) * step_s(), tl = 0.02f + 2.0f * u7(pv[6]) * u7(pv[6]);
        float cv = 0.5f + 3.0f * u7(pv[5]), at = u7(pv[7]);
        *span = len + tl;
        if (t < len) {
            float pr = fm_powf(t / len, cv);
            *pitch = pr;
            return at + (1.0f - at) * pr;
        }
        *pitch = 1.0f;
        return fm_expf(-6.9f * (t - len) / tl);
    }
    case ENG_BASS: {                   /* (a note held BASS_SHOWN_GATE seconds, then let go) */
        voice_t v;
        ctl_t c;
        c.att_s = b_attack(pv[B_ATTACK]);
        c.decay_s = b_decay(pv[B_DECAY]);
        c.sus = u7(pv[B_SUSTAIN]);
        c.rel_s = b_release(pv[B_RELEASE]);
        v.gate_s = BASS_SHOWN_GATE;
        *span = BASS_SHOWN_GATE + c.rel_s;
        return b_env(&v, &c, t);
    }
    }
    *span = 1.0f;
    return 0.0f;
}

/* ------------------------------------------------------------------ render --- */
static float gain_now;

void drum_silence(void)
{
    uint32_t i;
    for (i = 0; i < NINST; i++) {
        ins[i].v.on = 0;
        ins[i].tail.on = 0;
        ins[i].ic1 = ins[i].ic2 = 0.0f;
    }
    fx_silence();
}

void drum_trigger(uint32_t inst, float vel, float semis)
{
    if (inst >= NINST || drum_engine[inst] == ENG_NONE)
        return;
    decode(inst, &ctl[inst]);
    hit_start(inst, vel, semis, &ctl[inst]);
    fx_hit(inst, vel);
}

void drum_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    float buf[CB], dry[CB], side[CB];
    float gain = (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f;
    uint32_t i, k, done;
    for (done = 0; done < n; done += CB) {
        while (hit_r != hit_w) {       /* the keys' hits: the knobs' values, no locks */
            hit_t h = hitq[hit_r % NHIT];
            drum_lock_mask[h.inst] = 0;
            lfo_step_on[h.inst] = 0;
            if (h.held)
                drum_gate[h.inst] = -1.0f;
            drum_trigger(h.inst, h.vel, h.semis);
            hit_r++;
        }
        for (i = 0; i < NINST; i++)    /* a key let go: its held note goes to its release */
            if (rel_req[i] != rel_seen[i]) {
                rel_seen[i] = rel_req[i];
                if (ins[i].v.on && ins[i].v.gate_s > 1e8f)
                    ins[i].v.gate_s = (float)ins[i].v.t / SR;
            }
        seq_block(CB);                 /* the sequencer's hits in this block */
        if ((done & 63u) == 0u)
            lfo_block(64);             /* the LFOs move every 64 samples */
        fx_bus_clear();
        for (k = 0; k < CB; k++)
            dry[k] = side[k] = 0.0f;
        for (i = 0; i < NINST; i++) {
            inst_t *s = &ins[i];
            ctl_t *c = &ctl[i];
            if (!s->v.on && !s->tail.on) {
                if (fx_inst_ringing(i)) {      /* its chorus still sounding: silence through it */
                    for (k = 0; k < CB; k++)
                        buf[k] = 0.0f;
                    fx_inst(i, buf, dry, side, CB);
                }
                continue;
            }
            if ((done & 63u) == 0u)    /* the knobs, read again every 64 samples */
                decode(i, c);
            for (k = 0; k < CB; k++)
                buf[k] = 0.0f;
            if (s->v.on)
                voice_block(&s->v, c, buf);
            if (s->tail.on)
                voice_block(&s->tail, c, buf);
            for (k = 0; k < CB; k++) {
                float x = buf[k], bp;
                if (c->fmode) {        /* the filter */
                    float lp = svf(x, &s->ic1, &s->ic2, c->fa1, c->fa2, c->fa3, &bp);
                    x = c->fmode == 1 ? lp : x - c->fk * bp - lp;
                }
                if (c->drive > 0.0f) { /* the drive: dry / wet into a biased tanh */
                    float w = fm_tanhf(c->drive_g * x + c->drive_bias) - c->drive_off;
                    x += c->drive * (0.75f * w - x);
                }
                buf[k] = x * 1.3f;
            }
            s->ic1 = fm_flush(s->ic1);
            s->ic2 = fm_flush(s->ic2);
            fx_inst(i, buf, dry, side, CB);   /* to the mix (in stereo), the sends and the sidechain */
        }
        fx_master(dry, side, CB);      /* the global effects, the performance effects */
        for (k = 0; k < CB; k++) {
            gain_now += (gain - gain_now) * 0.004f;   /* MASTER glides: no step at a block's edge */
            lr[2 * (done + k)] = (int32_t)(fm_tanhf(dry[k] + side[k]) * gain_now);
            lr[2 * (done + k) + 1] = (int32_t)(fm_tanhf(dry[k] - side[k]) * gain_now);
        }
    }
}
