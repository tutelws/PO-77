/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's LFOs (an -O2 unit): each moves one parameter of one instrument, on the whole instrument or on one step's
 * hit. Synced rates follow the tempo, and while the sequencer plays their phase follows the song's position. */
#include "seq.h"
#include "fastmath.h"

#define SR 44100.0f

volatile uint16_t lfo_step_on[NINST];
static float phase[NLFO];
static uint32_t seen_hits[NLFO], hold_seed[NLFO];
static float hold_v[NLFO];

float lfo_rate_hz(uint32_t rate)
{
    /* synced: 4 bars, 2 bars, 1 bar, 1/2, 1/4, 1/8, 1/16, 1/32 (a cycle each) */
    static const float BEATS[8] = {16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f};
    if (rate < 64u)
        return (float)song.bpm / 60.0f / BEATS[rate / 8u];
    return 0.05f * fm_powf(400.0f, (float)(rate - 64u) / 63.0f);
}

float lfo_wave(uint32_t shape, float ph, uint32_t seed)
{
    switch (shape) {
    case SH_TRI: return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    case SH_SAWUP: return 2.0f * ph - 1.0f;
    case SH_SAWDN: return 1.0f - 2.0f * ph;
    case SH_SQUARE: return ph < 0.5f ? 1.0f : -1.0f;
    case SH_SH: return (float)(int32_t)(seed * 2654435761u) * (1.0f / 2147483648.0f);
    case SH_ENV: return ph < 1.0f ? 1.0f - ph : 0.0f;
    default: return fm_sin_turns(ph);
    }
}

void lfo_block(uint32_t frames)
{
    float acc[NINST][NPARAM], vacc[NINST];
    uint32_t i, j;
    for (i = 0; i < NINST; i++) {
        vacc[i] = 0.0f;
        for (j = 0; j < NPARAM; j++)
            acc[i][j] = 0.0f;
    }
    for (i = 0; i < NLFO; i++) {
        const lfo_t *l = &song.lfo[i];
        float hz, w;
        if (!l->on || l->inst >= NINST || l->param > P_VELMOD)
            continue;
        hz = lfo_rate_hz(l->rate);
        if (l->step != LFO_ALL || l->shape == SH_ENV) {   /* from the hit: a step's LFO, or the envelope shape */
            if (drum_hits[l->inst] != seen_hits[i]) {
                seen_hits[i] = drum_hits[l->inst];
                phase[i] = 0.0f;
                hold_seed[i]++;
            }
        }
        if (l->step != LFO_ALL && lfo_step_on[l->inst] != (uint16_t)((l->pat << 4 | l->step) + 1u))
            continue;                  /* not that step's hit sounding */
        if (l->shape == SH_ENV) {
            if (phase[i] < 1.0f)
                phase[i] += hz * (float)frames / SR;
        } else {
            float before = phase[i];
            if (l->step == LFO_ALL && l->rate < 64u && play.playing) {   /* synced: from the song's position */
                float beats = (float)(play.step + play.frac) * 0.25f;
                static const float CYC[8] = {16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f};
                float c = CYC[l->rate / 8u], pos = (float)play.pass * 4.0f + beats;
                phase[i] = pos / c;
                phase[i] -= (float)(int)phase[i];
            } else {
                phase[i] += hz * (float)frames / SR;
                phase[i] -= (float)(int)phase[i];
            }
            if (phase[i] < before)     /* a new cycle: a new random value */
                hold_seed[i]++;
        }
        w = l->shape == SH_SH ? lfo_wave(SH_SH, 0.0f, hold_seed[i] + i * 7919u) : lfo_wave(l->shape, phase[i], 0);
        if (l->shape != SH_ENV && song.lfo_dir[i] != 64u) {   /* its way: down, both, up (smoothly) */
            float b = ((float)song.lfo_dir[i] - 64.0f) * (1.0f / 63.0f);
            b = b > 1.0f ? 1.0f : b < -1.0f ? -1.0f : b;
            w = w * (1.0f - 0.5f * (b < 0.0f ? -b : b)) + 0.5f * b;
        }
        hold_v[i] = w;
        if (l->param == P_VELMOD)
            vacc[l->inst] += w * (float)l->depth;
        else
            acc[l->inst][l->param] += w * (float)l->depth;
    }
    for (i = 0; i < NINST; i++)
        drum_vmod[i] = (int16_t)(vacc[i] > 127.0f ? 127 : vacc[i] < -127.0f ? -127 : (int32_t)vacc[i]);
    for (i = 0; i < NINST; i++)
        for (j = 0; j < NPARAM; j++) {
            float a = acc[i][j];
            drum_mod[i][j] = (int16_t)(a > 127.0f ? 127 : a < -127.0f ? -127 : (int32_t)a);
        }
}
