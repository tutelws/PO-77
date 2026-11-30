/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's effects (an -O2 unit): the sends (DELAY, REVERB, LO-FI), the master (COMP / DRIVE), the kick's SIDECHAIN,
 * and the Performance FX. The long buffers live in the platform's pool section. */
#include "fx.h"
#include "seq.h"
#include "fastmath.h"

#define SR 44100.0f
#define POOL __attribute__((section(".pool")))

volatile uint8_t glo_param[NGLO][4];
volatile uint8_t drum_send[NINST][NSEND];
volatile uint8_t drum_duck[NINST];
volatile uint8_t drum_level[NINST];
volatile uint8_t drum_pan[NINST];
volatile pfx_t pfx_live[NPROW];
volatile pfx_t pfx_step[NPROW];

void fx_defaults(void)
{
    static const uint8_t G[NGLO][4] = {
        {48, 55, 70, 20},              /* DELAY: time, feedback, tone, wow */
        {60, 60, 50, 10},              /* REVERB: size, decay, damp, pre-delay */
        {60, 50, 40, 20},              /* LO-FI: bits, rate, wow, hiss */
        {40, 50, 30, 100},             /* COMP / DRIVE: amount, release, drive, output */
        {0, 50, 64, 0},                /* SIDECHAIN: amount, release, shape, TRIGGER (an instrument: 0 the kick) */
        {0, 0, 0, 64},                 /* MIX: (level, pan, chorus are the instrument's), WIDTH */
        {70, 70, 0, 70},               /* DRIVE: amount, tone, -, level (its send's return) */
    };
    static const uint8_t PAN[NINST] = {64, 64, 54, 70, 64, 56, 74, 80, 48, 64, 64};
    /* each instrument: delay, reverb, lo-fi, drive sends */
    static const uint8_t S[NINST][NSEND] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {10, 20, 0, 0}, {0, 35, 0, 0}, {0, 25, 0, 0},
                                            {0, 0, 0, 0}, {15, 10, 0, 0}, {0, 40, 0, 0}, {0, 0, 60, 0}, {40, 50, 0, 0},
                                            {0, 0, 0, 0}};
    static const uint8_t D[NINST] = {0, 80, 0, 0, 0, 30, 30, 0, 0, 0, 100};
    uint32_t i, j;
    for (i = 0; i < NGLO; i++)
        for (j = 0; j < 4u; j++)
            glo_param[i][j] = G[i][j];
    for (i = 0; i < NINST; i++) {
        for (j = 0; j < NSEND; j++)
            drum_send[i][j] = S[i][j];
        drum_duck[i] = D[i];
        drum_level[i] = 100;
        drum_pan[i] = PAN[i];
    }
}

static inline float u7(uint32_t v) { return (float)v * (1.0f / 127.0f); }
static float rexp(float lo, float hi, float x) { return lo * fm_powf(hi / lo, x); }
static float beat_s(void) { return 60.0f / (float)song.bpm; }

/* ------------------------------------------------------------------ buffers --- */
#define DLY_N 33075u                   /* 0.75 s */
#define REP_N 26460u                   /* 0.6 s: REPEAT, TAPE STOP */
#define PRE_N 4410u                    /* 0.1 s of pre-delay */
#define WOW_N 1024u
static int16_t dly[DLY_N] POOL;
static int16_t rep[REP_N] POOL;
static int16_t pre[PRE_N] POOL;
static float lofi_wow[WOW_N] POOL, warble[WOW_N] POOL;
static const uint16_t COMB_N[4] = {1116, 1188, 1277, 1356}, AP_N[2] = {556, 441};
static float comb[4][1356] POOL, ap[2][556] POOL;
static uint32_t dly_w, rep_w, pre_w, wow_w, comb_i[4], ap_i[2];
static float comb_lp[4];

static float bus[NSEND][16];           /* the sends of this block */
static float sc_ph = 1.0f, sc_peak;    /* SIDECHAIN: how far through its RELEASE since the trigger's hit (1: done), how
                                        * deep that hit made it */
static float sc_g[NINST];              /* each instrument's ducking gain as it was last block (ramped from) */
static float dly_lp1, dly_lp, dly_wow_ph, wow_ph, warble_ph, lofi_hold, lofi_cnt, comp_env, comp_gain = 1.0f;
static float pf_s1, pf_s2, pf_lorate_hold, pf_lorate_cnt;
static uint32_t rnd = 0x2468ACEu;
static uint32_t pf_since[NPROW];       /* samples the row's effect has been on */
static float pf_steps[NPROW];          /* ... in steps of the song (swung): the sweeps, TAPE STOP, WARBLE follow it */
static uint8_t pf_was[NPROW];
static uint32_t rep_len, rep_pos, rep_start;      /* REPEAT: the loop's length and where it plays */
static float tape_pos, tape_speed;

static inline float noise(void)
{
    rnd = rnd * 1664525u + 1013904223u;
    return (float)(int32_t)rnd * (1.0f / 2147483648.0f);
}
static inline int16_t to16(float x) { x = fm_clampf(x, -1.99f, 1.99f); return (int16_t)(x * 16384.0f); }
static inline float from16(int16_t s) { return (float)s * (1.0f / 16384.0f); }

void fx_silence(void)
{
    uint32_t i, j;
    for (i = 0; i < DLY_N; i++)
        dly[i] = 0;
    for (i = 0; i < REP_N; i++)
        rep[i] = 0;
    for (i = 0; i < PRE_N; i++)
        pre[i] = 0;
    for (i = 0; i < WOW_N; i++)
        lofi_wow[i] = warble[i] = 0.0f;
    for (i = 0; i < 4u; i++)
        for (j = 0; j < COMB_N[i]; j++)
            comb[i][j] = 0.0f;
    for (i = 0; i < 2u; i++)
        for (j = 0; j < AP_N[i]; j++)
            ap[i][j] = 0.0f;
    sc_ph = 1.0f;
    for (i = 0; i < NINST; i++)
        sc_g[i] = 1.0f;
}

static uint32_t sc_trigger(void)       /* SIDECHAIN's TRIGGER (K4): the instrument whose hits duck the others */
{
    uint32_t t = glo_param[G_SC][3];
    return t < NINST ? t : I_KICK;
}

void fx_hit(uint32_t inst, float vel)
{
    if (inst == sc_trigger())
    {
        sc_ph = 0.0f;
        sc_peak = 0.5f + 0.5f * vel;
    }
}

void fx_bus_clear(void)
{
    uint32_t i, k;
    for (i = 0; i < NSEND; i++)
        for (k = 0; k < 16u; k++)
            bus[i][k] = 0.0f;
}

/* the sidechain's gain on an instrument this block */
static float duck_gain(uint32_t inst)
{
    float amt = u7(glo_param[G_SC][0]) * u7(drum_duck[inst]), sh;
    if (amt <= 0.0f || inst == sc_trigger())
        return 1.0f;
    if (sc_ph >= 1.0f)
        return 1.0f;
    sh = 0.4f + 2.6f * u7(glo_param[G_SC][2]);     /* SHAPE: how soon it comes back (over the RELEASE) */
    return 1.0f - amt * sc_peak * fm_powf(1.0f - sc_ph, sh);
}

/* CHORUS: each instrument's short line, read twice by a slow wobble a half-turn apart, left and right */
#define CH_N 512u                      /* 11.6 ms */
static int16_t chl[NINST][CH_N] POOL;
static uint16_t ch_w[NINST], ch_ring[NINST];   /* where it writes; samples it still sounds after its input stops */
static float ch_ph[NINST], ch_amt[NINST];
static const float CH_RATE[NINST] = {0.31f, 0.27f, 0.43f, 0.71f, 0.53f, 0.83f, 0.67f, 0.37f, 0.91f, 0.23f, 0.29f};

int fx_inst_ringing(uint32_t inst) { return ch_ring[inst] != 0u; }

static inline float ch_read(const int16_t *b, float pos)   /* (CH_N a power of two: masks, not divisions) */
{
    int32_t i0;
    float fr;
    if (pos < 0.0f)
        pos += (float)CH_N;
    i0 = (int32_t)pos;
    fr = pos - (float)i0;
    return from16(b[(uint32_t)i0 & (CH_N - 1u)]) * (1.0f - fr) + from16(b[(uint32_t)(i0 + 1) & (CH_N - 1u)]) * fr;
}

void fx_inst(uint32_t inst, const float *x, float *mid, float *side, uint32_t n)
{
    float g1 = duck_gain(inst), g0 = sc_g[inst], dg, s[NSEND], lv = u7(drum_level[inst]) * 1.27f, p, gl, gr, c;
    int16_t *b = chl[inst];
    uint32_t k, j, w = ch_w[inst], live = 0;
    lv *= lv;                          /* (a level's knob: by ear, not by number) */
    p = (float)drum_pan[inst] * (1.0f / 127.0f) * 1.5707963f;   /* constant power, 1 / 1 in the middle */
    if (g1 < g0 - 0.12f)               /* (ducked over ~2 ms, never a step: no click on what is held) */
        g1 = g0 - 0.12f;
    sc_g[inst] = g1;
    dg = (g1 - g0) / (float)n;
    gl = fm_cosf(p) * 1.4142136f * lv;
    gr = fm_sinf(p) * 1.4142136f * lv;
    c = u7(drum_eff(inst, P_CHORUS));
    ch_amt[inst] += (c - ch_amt[inst]) * 0.2f;
    c = ch_amt[inst];
    for (j = 0; j < NSEND; j++)        /* the send: the hit's lock (its step's), else the instrument's */
        s[j] = u7((drum_lock_mask[inst] >> (P_SEND0 + j) & 1u) ? drum_lock_val[inst][P_SEND0 + j] : drum_send[inst][j]) * lv;
    float m0 = fm_sin_turns(ch_ph[inst]), m1, dm;   /* the sway: once a block, straight lines between */
    ch_ph[inst] += CH_RATE[inst] * (float)n / SR;
    ch_ph[inst] -= (float)(int)ch_ph[inst];
    m1 = fm_sin_turns(ch_ph[inst]);
    dm = (m1 - m0) / (float)n;
    for (k = 0; k < n; k++) {
        float y = x[k] * (g0 + dg * (float)k), l = y, r = y;
        if (y != 0.0f)
            live = 1;
        if (c > 0.002f) {              /* two copies 5..9 ms late, swaying apart: wide, not doubled */
            float m = m0 + dm * (float)k, d0 = 300.0f + 90.0f * m, d1 = 300.0f - 90.0f * m;
            float wl, wr;
            b[w] = to16(y);
            wl = ch_read(b, (float)w - d0);
            wr = ch_read(b, (float)w - d1);
            w = (w + 1u) & (CH_N - 1u);
            l = y * (1.0f - 0.45f * c) + wl * 0.9f * c;
            r = y * (1.0f - 0.45f * c) + wr * 0.9f * c;
        }
        l *= gl;
        r *= gr;
        mid[k] += 0.5f * (l + r);
        side[k] += 0.5f * (l - r);
        for (j = 0; j < NSEND; j++)
            bus[j][k] += y * s[j];
    }
    ch_w[inst] = (uint16_t)w;
    ch_ring[inst] = (uint16_t)(c > 0.002f ? (live ? CH_N : (ch_ring[inst] > n ? ch_ring[inst] - n : 0u)) : 0u);
}

/* ------------------------------------------------------------------ master --- */
/* the delay's time in samples, swung: 1/16, 1/8, 3/16, 1/4, 3/8, 1/2 (that many steps), an odd number of steps landing
 * where the swing puts the step (its first echo; *t2: two of it, the line's loop, 0 when it does not fit: then one
 * plain line) */
static float delay_time(uint32_t v, float *t2)
{
    static const uint8_t STEPS[6] = {1, 2, 3, 4, 6, 8};
    uint32_t st = STEPS[v * 6u / 128u];
    float pair = 2.0f * SR * beat_s() * 0.25f, lim = (float)(DLY_N - 64u);
    float t = (float)(st / 2u) * pair + ((st & 1u) ? seq_swing_first() : 0.0f);
    *t2 = (st & 1u) && (float)st * pair <= lim ? (float)st * pair : 0.0f;
    return fm_minf(t, lim);
}

static float dly_read(float dt)        /* the delay line dt samples back */
{
    float pos = (float)dly_w - dt, fr, a, b;
    int32_t i0;
    while (pos < 0.0f)
        pos += (float)DLY_N;
    i0 = (int32_t)pos;
    fr = pos - (float)i0;
    a = from16(dly[(uint32_t)i0 % DLY_N]);
    b = from16(dly[(uint32_t)(i0 + 1) % DLY_N]);
    return a + fr * (b - a);
}

void fx_master(float *mix, float *side, uint32_t n)
{
    const volatile pfx_t *pc = pfx_active(ROW_COLOR), *pf = pfx_active(ROW_FILTER), *pr = pfx_active(ROW_ROLL),
                         *ph = pfx_active(ROW_CHAOS);
    /* the global effects' values */
    float d_t2, d_time = delay_time(glo_param[G_DELAY][0], &d_t2), d_fb = 0.9f * u7(glo_param[G_DELAY][1]);
    float d_tone = 0.05f + 0.6f * u7(glo_param[G_DELAY][2]), d_wow = 40.0f * u7(glo_param[G_DELAY][3]);
    float r_fb = 0.7f + 0.28f * u7(glo_param[G_REVERB][1]) * (0.6f + 0.4f * u7(glo_param[G_REVERB][0]));
    float r_damp = 0.1f + 0.8f * u7(glo_param[G_REVERB][2]);
    uint32_t r_pre = (uint32_t)(u7(glo_param[G_REVERB][3]) * (float)(PRE_N - 1u));
    float l_q = fm_exp2f(16.0f - 13.0f * u7(glo_param[G_LOFI][0])) * 0.5f, l_rate = 1.0f + 15.0f * u7(glo_param[G_LOFI][1]);
    float l_wow = 300.0f * u7(glo_param[G_LOFI][2]), l_hiss = 0.03f * u7(glo_param[G_LOFI][3]);
    float c_amt = u7(glo_param[G_COMP][0]), c_rel = fm_expf(-1.0f / (rexp(0.03f, 0.6f, u7(glo_param[G_COMP][1])) * SR));
    float c_drive = u7(glo_param[G_COMP][2]), c_out = 1.4f * u7(glo_param[G_COMP][3]);
    float throw_amt = 0.0f, fb_extra = 0.0f;
    float dr_g = 1.0f + 20.0f * u7(glo_param[G_DRIVE][0]) * u7(glo_param[G_DRIVE][0]), dr_off = fm_tanhf(0.3f);
    float dr_tone = 0.08f + 0.9f * u7(glo_param[G_DRIVE][1]), dr_lvl = 1.2f * u7(glo_param[G_DRIVE][3]);
    static float dr_lp;
    float s_want = 2.0f * u7(glo_param[G_MIX][3]);   /* WIDTH */
    static float s_gain = 1.0f;
    uint32_t k, row;
    float mrate = seq_step_rate();     /* steps a sample (the tempo, and the swing of the step playing) */
    /* the performance effects: how long each has been on */
    const volatile pfx_t *rows[NPROW] = {pc, pf, pr, ph};
    for (row = 0; row < NPROW; row++) {
        if (rows[row]->fx != pf_was[row]) {
            pf_was[row] = rows[row]->fx;
            pf_since[row] = 0;
            pf_steps[row] = 0.0f;
            if (row == ROW_ROLL && (rows[row]->fx == PF_REPEAT8 || rows[row]->fx == PF_REPEAT6)) {
                float len = beat_s() * (rows[row]->fx == PF_REPEAT8 ? 0.5f : 1.0f / 3.0f);
                uint32_t div = 1u + rows[row]->v[0] * 3u / 128u;   /* LENGTH: 1, 1/2, 1/4, 1/8 of that */
                len /= (float)(1u << (div - 1u));
                rep_len = (uint32_t)fm_minf(len * SR, (float)(REP_N - 1u));
                if (rep_len < 64u)
                    rep_len = 64u;
                rep_pos = 0;
                rep_start = rep_w;
            }
            if (row == ROW_CHAOS && rows[row]->fx == PF_TAPESTOP) {
                tape_pos = 0.0f;
                tape_speed = 1.0f;
            }
        } else {
            pf_since[row] += n;
            pf_steps[row] += (float)n * mrate;
        }
    }
    if (pf->fx || pr->fx >= PF_REPEAT8 || ph->fx == PF_TAPESTOP || ph->fx == PF_WARBLE || pc->fx == PF_LORATE ||
        pc->fx == PF_CRUSH)
        s_want = 0.0f;                 /* an effect on the mid alone: the side folds in (mono while it is on) */
    if (pc->fx == PF_THROW) {          /* the whole mix into the delay while held */
        throw_amt = 1.0f;
        d_time = delay_time(pc->v[0], &d_t2);
        d_fb = 0.5f + 0.45f * u7(pc->v[1]);
    }
    if (ph->fx == PF_FEEDBACK) {       /* the delay on the edge of feeding back */
        throw_amt = fm_maxf(throw_amt, 0.6f);
        fb_extra = 0.25f + 0.2f * u7(ph->v[0]);
        d_tone = 0.05f + 0.5f * u7(ph->v[1]);
    }
    for (k = 0; k < n; k++) {
        float x = mix[k], y, rv, w, rv_side = 0.0f;
        uint32_t j;
        /* DELAY: a darkened, wobbling (BBD-like) line. Swung (an odd number of steps): two taps, the first echo where
         * the swing puts it and the second on the straight two, the loop on the second: the echoes walk the swung
         * grid (with no swing, one plain line) */
        {
            float wob = d_wow * fm_sin_turns(dly_wow_ph), f = fm_minf(d_fb + fb_extra, 1.02f);
            dly_wow_ph += 0.6f / SR;
            dly_wow_ph -= (float)(int)dly_wow_ph;
            y = dly_read(d_time + wob);
            if (d_t2 > 0.0f) {
                dly_lp1 += d_tone * (y - dly_lp1);
                dly_lp += d_tone * (dly_read(d_t2 + wob) - dly_lp);
                dly[dly_w] = to16(fm_tanhf(bus[S_DELAY][k] + x * throw_amt + dly_lp * f * f));
                x += (dly_lp1 + dly_lp * f) * 0.8f;
            } else {
                dly_lp += d_tone * (y - dly_lp);
                dly[dly_w] = to16(fm_tanhf(bus[S_DELAY][k] + x * throw_amt + dly_lp * f));
                x += dly_lp * 0.8f;
            }
            dly_w = (dly_w + 1u) % DLY_N;
        }
        /* REVERB: four combs and two all-passes, after a pre-delay */
        {
            float in, out = 0.0f;
            pre[pre_w] = to16(bus[S_REVERB][k]);
            in = from16(pre[(pre_w + PRE_N - r_pre) % PRE_N]) * 0.3f;
            pre_w = (pre_w + 1u) % PRE_N;
            for (j = 0; j < 4u; j++) {
                float c = comb[j][comb_i[j]];
                comb_lp[j] = c + r_damp * (comb_lp[j] - c);
                comb[j][comb_i[j]] = in + comb_lp[j] * r_fb;
                comb_i[j] = (comb_i[j] + 1u) % COMB_N[j];
                out += c;
                rv_side += j & 1u ? -c : c;    /* (the combs' difference: the room's width) */
            }
            for (j = 0; j < 2u; j++) {
                float b = ap[j][ap_i[j]];
                ap[j][ap_i[j]] = out + b * 0.5f;
                out = b - out;
                ap_i[j] = (ap_i[j] + 1u) % AP_N[j];
            }
            rv = fm_flush(out);
            x += rv * 0.6f;
            side[k] += fm_flush(rv_side) * 0.35f;
        }
        /* LO-FI: fewer bits, a lower rate, a wobble, hiss */
        {
            float l = bus[S_LOFI][k], wl;
            uint32_t rd;
            if ((lofi_cnt += 1.0f) >= l_rate) {
                lofi_cnt = 0.0f;
                lofi_hold = (float)(int)(l * l_q) / l_q;
            }
            lofi_wow[wow_w] = lofi_hold;
            rd = (wow_w + WOW_N - 2u - (uint32_t)(l_wow * (0.5f + 0.5f * fm_sin_turns(wow_ph)))) % WOW_N;
            wow_ph += 0.9f / SR;
            wow_ph -= (float)(int)wow_ph;
            wl = lofi_wow[rd] + l_hiss * noise() * (fm_fabsf(l) > 1e-4f ? 1.0f : 0.0f);
            x += wl;
        }
        /* DRIVE: its send through a biased tanh, a tone (a low-pass) after it */
        {
            float dv = bus[S_DRIVE][k];
            if (dv != 0.0f || dr_lp > 1e-6f || dr_lp < -1e-6f) {
                dr_lp += dr_tone * (fm_tanhf(dv * dr_g + 0.3f) - dr_off - dr_lp);
                dr_lp = fm_flush(dr_lp);
                x += dr_lp * dr_lvl;
            }
        }
        /* Performance FX: the filter row */
        if (pf->fx) {
            float cut, res = 0.2f, a1, a2, a3, bp, lp;
            if (pf->fx == PF_LP || pf->fx == PF_HP) {
                cut = pf->fx == PF_LP ? rexp(18000.0f, 80.0f, u7(pf->v[0])) : rexp(30.0f, 8000.0f, u7(pf->v[0]));
                res = u7(pf->v[1]);
            } else {                   /* the sweeps: over 2 bars .. 1/8, in time (steps), closing or opening */
                float dur = (float)(32u >> (pf->v[0] * 5u / 128u));
                float x01 = fm_minf((pf_steps[ROW_FILTER] + (float)k * mrate) / dur, 1.0f);
                if (pf->v[1] < 64u)
                    x01 = 1.0f - x01;
                cut = pf->fx == PF_LPSWEEP ? rexp(80.0f, 18000.0f, x01) : rexp(8000.0f, 30.0f, x01);
                res = 0.4f;
            }
            {
                float g = fm_tanf(3.14159265f * fm_clampf(cut, 20.0f, 0.45f * SR) / SR), kq = 2.0f - 1.9f * res;
                a1 = 1.0f / (1.0f + g * (g + kq));
                a2 = g * a1;
                a3 = g * a2;
                {
                    float v3 = x - pf_s2, v1 = a1 * pf_s1 + a2 * v3, v2 = pf_s2 + a2 * pf_s1 + a3 * v3;
                    pf_s1 = 2.0f * v1 - pf_s1;
                    pf_s2 = 2.0f * v2 - pf_s2;
                    bp = v1;
                    lp = v2;
                }
                x = (pf->fx == PF_LP || pf->fx == PF_LPSWEEP) ? lp : x - kq * bp - lp;
            }
        }
        /* the colour row */
        if (pc->fx == PF_LORATE) {
            float div = 1.0f + 30.0f * u7(pc->v[0]);
            if ((pf_lorate_cnt += 1.0f) >= div) {
                pf_lorate_cnt = 0.0f;
                pf_lorate_hold = x;
            }
            x = pf_lorate_hold;
        } else if (pc->fx == PF_DRIVE) {
            float g = 1.0f + 20.0f * u7(pc->v[0]);
            x = fm_tanhf(x * g) * (0.7f + 0.3f * u7(pc->v[1]));
        } else if (pc->fx == PF_CRUSH) {
            float q = fm_exp2f(12.0f - 10.0f * u7(pc->v[0])) * 0.5f;
            x = (float)(int)(x * q) / q;
        }
        /* the master's buffer: REPEAT loops what it caught (and stops writing), TAPE STOP reads it back */
        if ((pr->fx == PF_REPEAT8 || pr->fx == PF_REPEAT6) && pf_since[ROW_ROLL] + k >= rep_len) {
            x = from16(rep[(rep_start + rep_pos % rep_len) % REP_N]);
            rep_pos++;
        } else {
            rep[rep_w] = to16(x);
            rep_w = (rep_w + 1u) % REP_N;
        }
        /* the chaos row */
        if (ph->fx == PF_TAPESTOP) {
            float stop = (float)(16u >> (ph->v[0] * 5u / 128u));   /* 1 bar .. 1/16, in time */
            tape_speed = fm_maxf(0.0f, 1.0f - (pf_steps[ROW_CHAOS] + (float)k * mrate) / stop);
            tape_pos += 1.0f - tape_speed;     /* falls behind the live signal as it slows */
            if (tape_pos > (float)(REP_N - 4u))
                tape_pos = (float)(REP_N - 4u);
            {
                float p = (float)rep_w - 2.0f - tape_pos;
                int32_t i0;
                float fr;
                while (p < 0.0f)
                    p += (float)REP_N;
                i0 = (int32_t)p;
                fr = p - (float)i0;
                x = from16(rep[(uint32_t)i0 % REP_N]) * (1.0f - fr) + from16(rep[(uint32_t)(i0 + 1) % REP_N]) * fr;
                x *= fm_minf(1.0f, tape_speed * 3.0f);
            }
        } else if (ph->fx == PF_WARBLE) {
            float cyc = (float)(8u >> (ph->v[0] * 4u / 128u)), depth = 4.0f + 120.0f * u7(ph->v[1]), p;
            uint32_t i0;                /* a sway a 1/2 .. 1/16, in time (swung) */
            warble[wow_w] = x;
            warble_ph = (pf_steps[ROW_CHAOS] + (float)k * mrate) / cyc;
            warble_ph -= (float)(int)warble_ph;
            p = depth * (0.5f + 0.5f * fm_sin_turns(warble_ph)) + 2.0f;
            i0 = (wow_w + WOW_N - (uint32_t)p) % WOW_N;
            x = warble[i0];
        }
        wow_w = (wow_w + 1u) % WOW_N;
        /* COMP / DRIVE on the master */
        if (c_amt > 0.0f) {
            float lv = fm_fabsf(x), thr = 1.0f - 0.85f * c_amt, target;
            comp_env = lv > comp_env ? lv : comp_env * c_rel + lv * (1.0f - c_rel);
            target = comp_env > thr ? fm_powf(thr / comp_env, 0.4f + 0.5f * c_amt) : 1.0f;
            comp_gain += (target - comp_gain) * (target < comp_gain ? 0.02f : 1.0f - c_rel);
            x *= comp_gain * (1.0f + c_amt);   /* the make-up */
        }
        if (c_drive > 0.0f) {
            float g = 1.0f + 8.0f * c_drive * c_drive;
            w = fm_tanhf(x * g + 0.1f * c_drive) - fm_tanhf(0.1f * c_drive);
            x += c_drive * (w - x);
        }
        mix[k] = x * c_out;
        side[k] *= s_gain * (c_amt > 0.0f ? comp_gain * (1.0f + c_amt) : 1.0f) * c_out;   /* the side: as wide as
                                                                                       * asked, as loud as the mid */
        s_gain += (s_want - s_gain) * 0.002f;
    }
    if (sc_ph < 1.0f)                   /* RELEASE: 60 ms .. 1.5 s back to full */
        sc_ph = fm_minf(1.0f, sc_ph + (float)n / (rexp(0.06f, 1.5f, u7(glo_param[G_SC][1])) * SR));
    pf_s1 = fm_flush(pf_s1);
    pf_s2 = fm_flush(pf_s2);
    dly_lp = fm_flush(dly_lp);
    dly_lp1 = fm_flush(dly_lp1);
    for (k = 0; k < 4u; k++)
        comb_lp[k] = fm_flush(comb_lp[k]);
}
