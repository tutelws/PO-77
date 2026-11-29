/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-DRM's effects (an -O2 unit): the sends (DELAY, REVERB, LO-FI), the master (COMP / DRIVE), the kick's SIDECHAIN,
 * and the Performance FX. The long buffers live in the platform's pool section. */
#include "fx.h"
#include "seq.h"
#include "fastmath.h"

#define SR 44100.0f
#define POOL __attribute__((section(".pool")))

volatile uint8_t glo_param[NGLO][4];
volatile uint8_t drum_send[NINST][NSEND];
volatile uint8_t drum_duck[NINST];
volatile pfx_t pfx_live[NPROW];
volatile pfx_t pfx_step[NPROW];

void fx_defaults(void)
{
    static const uint8_t G[NGLO][4] = {
        {48, 55, 70, 20},              /* DELAY: time, feedback, tone, wow */
        {60, 60, 50, 10},              /* REVERB: size, decay, damp, pre-delay */
        {60, 50, 40, 20},              /* LO-FI: bits, rate, wow, hiss */
        {40, 50, 30, 100},             /* COMP / DRIVE: amount, release, drive, output */
        {0, 50, 64, 0},                /* SIDECHAIN: amount, release, shape */
    };
    /* each instrument: delay, reverb, lo-fi sends */
    static const uint8_t S[NINST][NSEND] = {{0, 0, 0}, {0, 0, 0}, {10, 20, 0}, {0, 35, 0}, {0, 25, 0}, {0, 0, 0},
                                            {15, 10, 0}, {0, 40, 0}, {0, 0, 60}, {40, 50, 0}, {0, 0, 0}};
    static const uint8_t D[NINST] = {0, 80, 0, 0, 0, 30, 30, 0, 0, 0, 100};
    uint32_t i, j;
    for (i = 0; i < NGLO; i++)
        for (j = 0; j < 4u; j++)
            glo_param[i][j] = G[i][j];
    for (i = 0; i < NINST; i++) {
        for (j = 0; j < NSEND; j++)
            drum_send[i][j] = S[i][j];
        drum_duck[i] = D[i];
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
static float sc_env;                   /* the kick's sidechain, 1 at a hit, falling */
static float dly_lp, dly_wow_ph, wow_ph, warble_ph, lofi_hold, lofi_cnt, comp_env, comp_gain = 1.0f;
static float pf_s1, pf_s2, pf_lorate_hold, pf_lorate_cnt;
static uint32_t rnd = 0x2468ACEu;
static uint32_t pf_since[NPROW];       /* samples the row's effect has been on (sweeps, tape stop) */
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
    sc_env = 0.0f;
}

void fx_hit(uint32_t inst, float vel)
{
    if (inst == I_KICK)
        sc_env = 0.5f + 0.5f * vel;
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
    if (amt <= 0.0f || inst == I_KICK)
        return 1.0f;
    sh = 0.5f + 2.5f * u7(glo_param[G_SC][2]);     /* SHAPE: how soon it comes back */
    return 1.0f - amt * fm_powf(sc_env, sh);
}

void fx_inst(uint32_t inst, const float *x, float *dry, uint32_t n)
{
    float g = duck_gain(inst), s[NSEND];
    uint32_t k, j;
    for (j = 0; j < NSEND; j++)
        s[j] = u7(drum_send[inst][j]);
    for (k = 0; k < n; k++) {
        float y = x[k] * g;
        dry[k] += y;
        for (j = 0; j < NSEND; j++)
            bus[j][k] += y * s[j];
    }
}

/* ------------------------------------------------------------------ master --- */
static float delay_time_s(uint32_t v)  /* 1/16, 1/8, 3/16, 1/4, 3/8, 1/2 of a beat x 4 ... in beats */
{
    static const float BEATS[6] = {0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
    float t = BEATS[v * 6u / 128u] * beat_s();
    return fm_minf(t, (float)(DLY_N - 64u) / SR);
}

void fx_master(float *mix, uint32_t n)
{
    const volatile pfx_t *pc = pfx_active(ROW_COLOR), *pf = pfx_active(ROW_FILTER), *pr = pfx_active(ROW_ROLL),
                         *ph = pfx_active(ROW_CHAOS);
    /* the global effects' values */
    float d_time = delay_time_s(glo_param[G_DELAY][0]) * SR, d_fb = 0.9f * u7(glo_param[G_DELAY][1]);
    float d_tone = 0.05f + 0.6f * u7(glo_param[G_DELAY][2]), d_wow = 40.0f * u7(glo_param[G_DELAY][3]);
    float r_fb = 0.7f + 0.28f * u7(glo_param[G_REVERB][1]) * (0.6f + 0.4f * u7(glo_param[G_REVERB][0]));
    float r_damp = 0.1f + 0.8f * u7(glo_param[G_REVERB][2]);
    uint32_t r_pre = (uint32_t)(u7(glo_param[G_REVERB][3]) * (float)(PRE_N - 1u));
    float l_q = fm_exp2f(16.0f - 13.0f * u7(glo_param[G_LOFI][0])) * 0.5f, l_rate = 1.0f + 15.0f * u7(glo_param[G_LOFI][1]);
    float l_wow = 300.0f * u7(glo_param[G_LOFI][2]), l_hiss = 0.03f * u7(glo_param[G_LOFI][3]);
    float c_amt = u7(glo_param[G_COMP][0]), c_rel = fm_expf(-1.0f / (rexp(0.03f, 0.6f, u7(glo_param[G_COMP][1])) * SR));
    float c_drive = u7(glo_param[G_COMP][2]), c_out = 1.4f * u7(glo_param[G_COMP][3]);
    float sc_k = fm_expf(-1.0f / (rexp(0.05f, 0.8f, u7(glo_param[G_SC][1])) * SR / 4.0f));
    float throw_amt = 0.0f, fb_extra = 0.0f;
    uint32_t k, row;
    /* the performance effects: how long each has been on */
    const volatile pfx_t *rows[NPROW] = {pc, pf, pr, ph};
    for (row = 0; row < NPROW; row++) {
        if (rows[row]->fx != pf_was[row]) {
            pf_was[row] = rows[row]->fx;
            pf_since[row] = 0;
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
        }
    }
    if (pc->fx == PF_THROW) {          /* the whole mix into the delay while held */
        throw_amt = 1.0f;
        d_time = delay_time_s(pc->v[0]) * SR;
        d_fb = 0.5f + 0.45f * u7(pc->v[1]);
    }
    if (ph->fx == PF_FEEDBACK) {       /* the delay on the edge of feeding back */
        throw_amt = fm_maxf(throw_amt, 0.6f);
        fb_extra = 0.25f + 0.2f * u7(ph->v[0]);
        d_tone = 0.05f + 0.5f * u7(ph->v[1]);
    }
    for (k = 0; k < n; k++) {
        float x = mix[k], y, rv, w;
        uint32_t j;
        /* DELAY: a darkened, wobbling (BBD-like) line */
        {
            float dt = d_time + d_wow * fm_sin_turns(dly_wow_ph), pos = (float)dly_w - dt;
            int32_t i0;
            float fr, a, b;
            dly_wow_ph += 0.6f / SR;
            dly_wow_ph -= (float)(int)dly_wow_ph;
            while (pos < 0.0f)
                pos += (float)DLY_N;
            i0 = (int32_t)pos;
            fr = pos - (float)i0;
            a = from16(dly[(uint32_t)i0 % DLY_N]);
            b = from16(dly[(uint32_t)(i0 + 1) % DLY_N]);
            y = a + fr * (b - a);
            dly_lp += d_tone * (y - dly_lp);
            dly[dly_w] = to16(fm_tanhf(bus[S_DELAY][k] + x * throw_amt + dly_lp * fm_minf(d_fb + fb_extra, 1.02f)));
            dly_w = (dly_w + 1u) % DLY_N;
            x += dly_lp * 0.8f;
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
            }
            for (j = 0; j < 2u; j++) {
                float b = ap[j][ap_i[j]];
                ap[j][ap_i[j]] = out + b * 0.5f;
                out = b - out;
                ap_i[j] = (ap_i[j] + 1u) % AP_N[j];
            }
            rv = fm_flush(out);
            x += rv * 0.6f;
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
        /* Performance FX: the filter row */
        if (pf->fx) {
            float cut, res = 0.2f, a1, a2, a3, bp, lp;
            float t = (float)(pf_since[ROW_FILTER] + k) / SR;
            if (pf->fx == PF_LP || pf->fx == PF_HP) {
                cut = pf->fx == PF_LP ? rexp(18000.0f, 80.0f, u7(pf->v[0])) : rexp(30.0f, 8000.0f, u7(pf->v[0]));
                res = u7(pf->v[1]);
            } else {                   /* the sweeps: over 0.25 .. 4 s, closing or opening */
                float dur = rexp(4.0f, 0.25f, u7(pf->v[0])), x01 = fm_minf(t / dur, 1.0f);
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
            float stop_s = rexp(2.0f, 0.15f, u7(ph->v[0]));
            tape_speed = fm_maxf(0.0f, 1.0f - (float)(pf_since[ROW_CHAOS] + k) / (stop_s * SR));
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
            float rate = 0.5f + 7.5f * u7(ph->v[0]), depth = 4.0f + 120.0f * u7(ph->v[1]), p;
            uint32_t i0;
            warble[wow_w] = x;
            warble_ph += rate / SR;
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
        sc_env *= sc_k;
    }
    sc_env = fm_flush(sc_env);
    pf_s1 = fm_flush(pf_s1);
    pf_s2 = fm_flush(pf_s2);
    dly_lp = fm_flush(dly_lp);
    for (k = 0; k < 4u; k++)
        comb_lp[k] = fm_flush(comb_lp[k]);
}
