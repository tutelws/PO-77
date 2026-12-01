/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's effects (an -O2 unit): the sends (DELAY, REVERB, LO-FI), the master (COMP / DRIVE), the kick's SIDECHAIN,
 * and the Performance FX. The long buffers live in the platform's pool section. */
#include "fx.h"
#include "plat.h"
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
volatile pfx_t pfx_on[NPROW];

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
float fx_rate, fx_swing1;             /* (the sequencer's step rate and swung first step, set before fx_master: it
                                        * runs from RAM and calls nothing outside) */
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
static float dly_lp1, dly_lp, dly_wow_ph, wow_ph, lofi_hold, lofi_cnt, comp_env, comp_gain = 1.0f;
static float pk_s1, pk_s2;
static uint32_t rnd = 0x2468ACEu;
static uint32_t pk_since[NPROW];       /* samples the row's effect has been on */
static float pk_steps[NPROW];          /* ... in steps of the song (swung): the sweeps, TAPE STOP, WARBLE follow it */
static uint8_t pk_was[NPROW], rep_started;   /* (the buffer's use: STUTTER or REVERSE, 0 none) */
static uint32_t rep_rec;               /* samples caught so far */
static float pk_fg = 0.07f, pk_fk = 1.6f, pk_wet[NPROW], pk_lc = 6.9f, pk_drv_lp, pk_drv_dc, pk_tape_lp;
static pfx_t ef[NPROW];                /* each row's effect as last held (it fades out with it) */
static uint32_t rep_len, rep_pos, rep_start;      /* STUTTER, REVERSE: the loop's length and where it plays */
static float tape_pos, tape_speed;
/* 0.43's: ECHO's own buffer (the moment before it was pressed, repeated), RESONATOR's line, ISOLATOR's crossovers,
 * TAPE's sways, SCATTER's slice */
static int16_t ech[REP_N / 2u] POOL;   /* (ECHO's moment, at half the rate: its repeats are darkened anyway) */
#define RES_N 1024u
static float res_line[RES_N] POOL;
static uint32_t ech_len, ech_pos, res_w;
static uint8_t ech_on, ech_rk = 0xFFu;
static float ech_lp, ech_g, ech_a, ech_dr, ech_q, ech_fb;
static float iso_a, iso_b, tp_ph1, tp_ph2, tp_lp, lf_hold, lf_cnt, lf_lp, res_lp;
static uint32_t sc_left, sc_src, sc_len, sc_pos;
static uint8_t sc_on, sc_rev;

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
    for (i = 0; i < RES_N; i++)
        res_line[i] = 0.0f;
    ech_on = 0;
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

PLAT_RAM_CODE __attribute__((flatten)) void fx_inst(uint32_t inst, const float *x, float *mid, float *side, uint32_t n)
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
    float t = (float)(st / 2u) * pair + ((st & 1u) ? fx_swing1 : 0.0f);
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

PLAT_RAM_CODE __attribute__((flatten)) void fx_master(float *mix, float *side, uint32_t n)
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
    const float throw_amt = 0.0f, fb_extra = 0.0f;   /* (0.43: no THROW, no FEEDBACK any more) */
    float dr_g = 1.0f + 20.0f * u7(glo_param[G_DRIVE][0]) * u7(glo_param[G_DRIVE][0]), dr_off = fm_tanhf(0.3f);
    float dr_tone = 0.08f + 0.9f * u7(glo_param[G_DRIVE][1]), dr_lvl = 1.2f * u7(glo_param[G_DRIVE][3]);
    static float dr_lp;
    float s_want = 2.0f * u7(glo_param[G_MIX][3]);   /* WIDTH */
    static float s_gain = 1.0f;
    uint32_t k, row;
    float mrate = fx_rate;             /* steps a sample (the tempo, and the swing of the step playing) */
    /* the performance effects: how long each has been on */
    const volatile pfx_t *rows[NPROW] = {pc, pf, pr, ph};
    for (row = 0; row < NPROW; row++) {
        if (rows[row]->fx) {               /* (the effect kept, to fade out with when it is let go) */
            uint32_t q;
            ef[row].fx = rows[row]->fx;
            for (q = 0; q < 4u; q++)
                ef[row].v[q] = rows[row]->v[q];
        }
        if (rows[row]->fx != pk_was[row]) {
            pk_was[row] = rows[row]->fx;
            pk_since[row] = 0;
            pk_steps[row] = 0.0f;
            if (row == ROW_ROLL && rows[row]->fx == PK_STUTTER) {   /* it catches LENGTH from now, then loops it */
                uint32_t div = 1u + rows[row]->v[0] * 4u / 128u;   /* LENGTH: 1/8, 1/16, 1/32, 1/64 */
                float len = beat_s() * 0.5f / (float)(1u << (div - 1u));
                rep_started = PK_STUTTER;
                rep_rec = 0;
                rep_len = (uint32_t)fm_minf(len * SR, (float)(REP_N - 1u));
                if (rep_len < 64u)
                    rep_len = 64u;
                rep_pos = 0;
                rep_start = rep_w;
            }
            if (row == ROW_ROLL && rows[row]->fx == PK_REVERSE) {   /* what just played, LENGTH back, played backwards */
                static const float LEN[3] = {0.25f, 0.5f, 1.0f};        /* 1/16, 1/8, 1/4 */
                float len = beat_s() * LEN[rows[row]->v[0] * 3u / 128u];
                rep_started = PK_REVERSE;
                rep_len = (uint32_t)fm_minf(len * SR, (float)(REP_N - 1u));
                if (rep_len < 64u)
                    rep_len = 64u;
                rep_rec = rep_len;     /* (nothing to catch: it is already there) */
                rep_pos = 0;
                rep_start = (rep_w + REP_N - rep_len) % REP_N;
            }
            if (row == ROW_CHAOS && rows[row]->fx == PK_ECHO) {   /* the moment just before (TIME back), repeated from
                                        * now on, each time quieter, darker and dirtier: the PO-12's delay */
                uint32_t j0, from;
                ech_len = (uint32_t)fm_minf(beat_s() * 0.125f * (float)(1u << (rows[row]->v[0] * 4u / 128u)) * SR,
                                            (float)(REP_N - 1u));
                ech_len &= ~1u;
                if (ech_len < 64u)
                    ech_len = 64u;
                from = (rep_w + REP_N - ech_len) % REP_N;
                for (j0 = 0; j0 < ech_len / 2u; j0++)
                    ech[j0] = (int16_t)(((int32_t)rep[(from + 2u * j0) % REP_N] + rep[(from + 2u * j0 + 1u) % REP_N]) / 2);
                ech_on = 1;
                ech_pos = 0;
                ech_rk = 0xFFu;
                ech_lp = 0.0f;
                ech_fb = 0.5f + 0.45f * u7(rows[row]->v[1]);
            }
            if (row == ROW_CHAOS && rows[row]->fx == PK_TAPESTOP) {
                tape_pos = 0.0f;
                tape_speed = 1.0f;
            }
            if (row == ROW_CHAOS && rows[row]->fx == PK_SCATTER)
                sc_left = 0;
        } else {
            pk_since[row] += n;
            pk_steps[row] += (float)n * mrate;
        }
    }
    if (rep_started && rows[ROW_ROLL]->fx != rep_started && pk_wet[ROW_ROLL] <= 0.0f)
        rep_started = 0;               /* (STUTTER / REVERSE let go and faded: the buffer back to the history) */
    if (pf->fx || pr->fx == PK_STUTTER || pr->fx == PK_REVERSE || ph->fx == PK_TAPESTOP || ph->fx == PK_SCATTER ||
        pc->fx == PK_LOFI || pc->fx == PK_TAPE)
        s_want = 0.0f;                 /* an effect on the mid alone: the side folds in (mono while it is on) */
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
        /* Performance FX. Each row fades in and out over ~5 ms (wet), the last effect kept to fade out with: none
         * starts or ends with a click */
        for (row = 0; row < NPROW; row++) {
            float t = rows[row]->fx ? 1.0f : 0.0f;
            pk_wet[row] += fm_clampf(t - pk_wet[row], -1.0f / 220.0f, 1.0f / 220.0f);
        }
        /* COLOR: LO-FI (fewer samples and bits, one knob; TONE smooths it), DRIVE, ISOLATOR (a DJ's kill: the lows,
         * the mids or the highs out), TAPE (a worn tape: it sways, dulls, hisses and saturates) */
        warble[wow_w] = x;             /* (TAPE's line, always written: it starts with what just was) */
        if (pk_wet[ROW_COLOR] > 0.0f && ef[ROW_COLOR].fx) {
            const pfx_t *e = &ef[ROW_COLOR];
            float y = x;
            if (e->fx == PK_LOFI) {
                float a = u7(e->v[0]), div = 1.0f + 30.0f * a * a, q = fm_exp2f(12.0f - 8.0f * a);
                if ((lf_cnt += 1.0f) >= div) {
                    lf_cnt -= div;
                    lf_hold = fm_floorf(x * q + 0.5f) / q;
                }
                lf_lp += (lf_hold - lf_lp) * (0.12f + 0.88f * u7(e->v[1]));
                y = lf_lp;
            } else if (e->fx == PK_DRIVE) {    /* DEPTH: how hard; as loud as it went in (a level of 0.3 stays 0.3),
                                                 * a little lopsided (warmer), TONE a low-pass after it */
                float pre = 1.0f + 40.0f * u7(e->v[0]) * u7(e->v[0]), comp = 0.3f / fm_tanhf(0.3f * pre);
                float d = (fm_tanhf(x * pre + 0.2f) - fm_tanhf(0.2f)) * comp;
                pk_drv_dc += (d - pk_drv_dc) * 0.0005f;
                d -= pk_drv_dc;
                pk_drv_lp += (d - pk_drv_lp) * (0.1f + 0.9f * u7(e->v[1]));
                y = pk_drv_lp;
            } else if (e->fx == PK_ISO) {      /* BAND: LOW / MID / HIGH (crossovers ~250 Hz, ~2.5 kHz); DEPTH: how far
                                                 * down (from the middle of the knob on: all of it) */
                float lo, hi, band, kill = fm_minf(1.0f, 2.0f * u7(e->v[1]));
                iso_a += (x - iso_a) * 0.035f;
                iso_b += (x - iso_b) * 0.30f;
                lo = iso_a;
                hi = x - iso_b;
                band = e->v[0] < 43u ? lo : e->v[0] < 86u ? iso_b - iso_a : hi;
                y = x - kill * band;
            } else if (e->fx == PK_TAPE) {     /* WOW: how far it sways (a slow drift and a quick flutter); AGE: how dull,
                                                 * saturated and hissy */
                float wd = 6.0f + 170.0f * u7(e->v[0]), age = u7(e->v[1]), p, fr, r;
                uint32_t i0;
                tp_ph1 += 0.55f / SR;
                tp_ph1 -= (float)(int)tp_ph1;
                tp_ph2 += 6.3f / SR;
                tp_ph2 -= (float)(int)tp_ph2;
                p = 4.0f + wd * (0.5f + 0.42f * fm_sin_turns(tp_ph1) + 0.08f * fm_sin_turns(tp_ph2));
                i0 = (uint32_t)p;
                fr = p - (float)i0;
                r = warble[(wow_w + WOW_N - i0) % WOW_N] * (1.0f - fr) + warble[(wow_w + WOW_N - i0 - 1u) % WOW_N] * fr;
                tp_lp += (r - tp_lp) * (0.9f - 0.75f * age);
                r = fm_tanhf(tp_lp * (1.0f + 1.5f * age)) / (1.0f + 0.6f * age);
                y = r + 0.006f * age * noise();
            }
            x += pk_wet[ROW_COLOR] * (y - x);
        }
        /* FILTER: LP / HP a cutoff and resonance; SWEEP an LFO in time with the bar (the same on every pass: phase
         * from the song's position), MODE: LP closing, LP opening, HP rising, HP falling; RESONATOR: the mix rings at
         * a note (C2 .. C6), DECAY how long */
        if (pk_wet[ROW_FILTER] > 0.0f && ef[ROW_FILTER].fx == PK_RESO) {
            const pfx_t *e = &ef[ROW_FILTER];
            float f0 = 65.406f * fm_exp2f((float)(e->v[0] * 49u / 128u) / 12.0f), d = SR / f0, fr, r, fb;
            uint32_t i0 = (uint32_t)d;
            fb = 0.72f + 0.26f * u7(e->v[1]);
            fr = d - (float)i0;
            r = res_line[(res_w + RES_N - i0) % RES_N] * (1.0f - fr) + res_line[(res_w + RES_N - i0 - 1u) % RES_N] * fr;
            res_lp += (r - res_lp) * 0.6f;     /* (a little darker each time round: a string, not a whistle) */
            res_line[res_w] = fm_tanhf(x * 0.5f + res_lp * fb);
            res_w = (res_w + 1u) % RES_N;
            x += pk_wet[ROW_FILTER] * (0.45f * x + 0.9f * res_lp - x);
        } else if (pk_wet[ROW_FILTER] > 0.0f && ef[ROW_FILTER].fx) {
            const pfx_t *e = &ef[ROW_FILTER];
            float cut, res, lc, y, bp, lp;
            int hp;
            if (e->fx == PK_LP || e->fx == PK_HP) {
                hp = e->fx == PK_HP;
                cut = hp ? rexp(25.0f, 6000.0f, u7(e->v[0])) : rexp(16000.0f, 90.0f, u7(e->v[0]));
                res = 0.85f * u7(e->v[1]);
            } else {                   /* SWEEP: SPEED a cycle of 2 bars .. 1/8, MODE */
                float per = (float)(32u >> (e->v[0] * 5u / 128u)), pos, ph;
                uint32_t mode = e->v[1] >> 5;  /* 0 LP closing, 1 LP opening, 2 HP rising, 3 HP falling */
                pos = play.playing ? (float)(play.pass & 1u) * 16.0f + (float)play.step + play.frac + (float)k * mrate
                                   : pk_steps[ROW_FILTER] + (float)k * mrate;
                ph = pos / per;
                ph -= (float)(int)ph;
                hp = mode >= 2u;
                if (mode == 0u || mode == 3u)
                    ph = 1.0f - ph;
                cut = hp ? rexp(25.0f, 4500.0f, ph) : rexp(150.0f, 12000.0f, ph);
                res = 0.55f;
            }
            if (!(k & 3u)) {           /* (every 4th sample: the cutoff glides, so a saw's jump is no click) */
                lc = fm_logf(fm_clampf(cut, 20.0f, 0.45f * SR));
                pk_lc += (lc - pk_lc) * 0.024f;
                pk_fg = fm_tanf(3.14159265f * fm_expf(pk_lc) / SR);
                pk_fk = 2.0f - 1.9f * res;
            }
            {
                float g = pk_fg, kq = pk_fk;
                float a1 = 1.0f / (1.0f + g * (g + kq)), a2 = g * a1, a3 = g * a2;
                float v3 = x - pk_s2, v1 = a1 * pk_s1 + a2 * v3, v2 = pk_s2 + a2 * pk_s1 + a3 * v3;
                pk_s1 = 2.0f * v1 - pk_s1;
                pk_s2 = 2.0f * v2 - pk_s2;
                bp = v1;
                lp = v2;
                y = hp ? x - kq * bp - lp : lp;
                y = fm_tanhf(y * 0.9f) / 0.9f; /* (a resonant peak rounded, never a shriek) */
            }
            x += pk_wet[ROW_FILTER] * (y - x);
        } else if (pk_wet[ROW_FILTER] <= 0.0f) {
            pk_s1 = pk_s2 = 0.0f;
            pk_lc = fm_logf(1000.0f);
        }
        /* ROLL's buffer: STUTTER loops what it caught from its start (LENGTH); REVERSE plays what just was (LENGTH)
         * backwards, again and again. Both stop writing while they loop, and fade at the loop's ends (no click) */
        {
            int looping = 0;
            if (rep_started) {
                if (rep_rec < rep_len)
                    rep_rec++;         /* (still catching) */
                else
                    looping = 1;
            }
            if (looping) {
                uint32_t pos = rep_pos % rep_len, at = rep_started == PK_REVERSE ? rep_len - 1u - pos : pos;
                float edge = fm_minf(1.0f, fm_minf((float)pos, (float)(rep_len - pos)) / 96.0f);
                float l = from16(rep[(rep_start + at) % REP_N]) * edge;
                rep_pos++;
                x += pk_wet[ROW_ROLL] * (l - x);
            } else {
                rep[rep_w] = to16(x);
                rep_w = (rep_w + 1u) % REP_N;
            }
        }
        /* CHAOS: SCATTER (the beat cut into SIZE slices, AMOUNT of them swapped for others of the last beat, some
         * backwards), TAPE STOP, ECHO (on top, on after it is let go until it has died away) */
        if (pk_wet[ROW_CHAOS] > 0.0f && ef[ROW_CHAOS].fx == PK_SCATTER) {
            const pfx_t *e = &ef[ROW_CHAOS];
            float y = x;
            if (!sc_left) {            /* a new slice: kept, or another one */
                static const float SZ[3] = {0.25f, 0.125f, 0.0625f};   /* 1/16, 1/32, 1/64 */
                sc_len = (uint32_t)(beat_s() * SZ[e->v[0] * 3u / 128u] * SR);
                if (sc_len < 64u)
                    sc_len = 64u;
                sc_left = sc_len;
                sc_pos = 0;
                rnd = rnd * 1664525u + 1013904223u;
                sc_on = (rnd >> 24) < (uint32_t)e->v[1] * 2u;   /* (AMOUNT: of 256; the middle, half of them) */
                if (sc_on) {
                    uint32_t back = (uint32_t)(beat_s() * SR), span = back > REP_N - sc_len - 2u ? REP_N - sc_len - 2u : back;
                    rnd = rnd * 1664525u + 1013904223u;
                    sc_src = (rep_w + REP_N - sc_len - 1u - (rnd >> 8) % (span ? span : 1u)) % REP_N;
                    sc_rev = (rnd & 3u) == 0u;
                }
            }
            if (sc_on) {
                uint32_t at = sc_rev ? sc_len - 1u - sc_pos : sc_pos;
                float edge = fm_minf(1.0f, fm_minf((float)sc_pos, (float)(sc_len - sc_pos)) / 48.0f);
                y = from16(rep[(sc_src + at) % REP_N]) * edge + x * (1.0f - edge);
            }
            sc_pos++;
            sc_left--;
            x += pk_wet[ROW_CHAOS] * (y - x);
        } else if (pk_wet[ROW_CHAOS] > 0.0f && ef[ROW_CHAOS].fx == PK_TAPESTOP) {
            const pfx_t *e = &ef[ROW_CHAOS];
            float y, stop = (float)(16u >> (e->v[0] * 5u / 128u));   /* 1 bar .. 1/16, in time */
            if (rows[ROW_CHAOS]->fx == PK_TAPESTOP) {
                tape_speed = fm_maxf(0.0f, 1.0f - (pk_steps[ROW_CHAOS] + (float)k * mrate) / stop);
                tape_pos += 1.0f - tape_speed; /* falls behind the live signal as it slows */
                if (tape_pos > (float)(REP_N - 4u))
                    tape_pos = (float)(REP_N - 4u);
            }
            {
                float p = (float)rep_w - 2.0f - tape_pos, fr;
                int32_t i0;
                while (p < 0.0f)
                    p += (float)REP_N;
                i0 = (int32_t)p;
                fr = p - (float)i0;
                y = from16(rep[(uint32_t)i0 % REP_N]) * (1.0f - fr) + from16(rep[(uint32_t)(i0 + 1) % REP_N]) * fr;
                pk_tape_lp += (y - pk_tape_lp) * (0.05f + 0.95f * tape_speed);   /* (duller as it slows) */
                y = pk_tape_lp * fm_minf(1.0f, tape_speed * 3.0f);
            }
            x += pk_wet[ROW_CHAOS] * (y - x);
        }
        if (ech_on) {                  /* ECHO: the caught moment, repeat after repeat, each quieter (DECAY), darker,
                                        * more driven and coarser; on until it has died away */
            uint32_t pos = ech_pos % ech_len, rk = ech_pos / ech_len;
            if (rk != ech_rk) {        /* (a new repeat: its colour) */
                ech_rk = (uint8_t)(rk > 250u ? 250u : rk);
                ech_g = fm_powf(ech_fb, (float)(rk + 1u));
                ech_a = 0.12f + 0.8f * fm_powf(0.8f, (float)(rk + 1u));
                ech_dr = 1.0f + 0.9f * (float)rk;
                ech_q = fm_exp2f(fm_maxf(5.0f, 12.0f - 0.8f * (float)rk));
            }
            if (ech_g > 0.003f) {
                float edge = fm_minf(1.0f, fm_minf((float)pos, (float)(ech_len - pos)) / 96.0f);
                uint32_t h0 = pos >> 1, h1 = h0 + 1u < ech_len / 2u ? h0 + 1u : 0u;
                float l = (pos & 1u ? 0.5f * (from16(ech[h0]) + from16(ech[h1])) : from16(ech[h0])) * edge, c = fm_tanhf(l * ech_dr) / ech_dr;
                c = fm_floorf(c * ech_q + 0.5f) / ech_q;
                ech_lp += (c - ech_lp) * ech_a;
                x += ech_g * ech_lp;
                ech_pos++;
            } else {
                ech_on = 0;
            }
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
    pk_s1 = fm_flush(pk_s1);
    pk_s2 = fm_flush(pk_s2);
    dly_lp = fm_flush(dly_lp);
    dly_lp1 = fm_flush(dly_lp1);
    for (k = 0; k < 4u; k++)
        comb_lp[k] = fm_flush(comb_lp[k]);
}
