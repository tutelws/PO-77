/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* OP-69's sequencer (an -O2 unit): the clock, swing, micro-timing, rolls, the chain of patterns. seq_block runs in
 * the audio interrupt, once per control block, before the voices. */
#include "seq.h"
#include "fastmath.h"

#define SR 44100.0f

song_t song __attribute__((section(".pool")));
play_t play;

static float spos;                     /* samples into the playing step */
static uint8_t pend_chain[NPAT], pend_len;
static volatile uint8_t pend;          /* a new chain waits for the end of the playing pattern */
static int8_t skip_pat[NINST], skip_step[NINST];

typedef struct {
    uint8_t left;                      /* hits still to come */
    float wait;                        /* samples to the next */
    float every, vel, semis;
} roll_t;
static roll_t rolls[NINST];

void seq_defaults(void)
{
    uint32_t i;
    for (i = 0; i < sizeof song; i++)
        ((uint8_t *)&song)[i] = 0;
    song.bpm = 120;
    song.swing = 50;
    song.chain_len = 1;
    song.chain[0] = 0;
    play.pat = 0;
    for (i = 0; i < NINST; i++)
        skip_pat[i] = -1;
}

/* --------------------------------------------------------------- locks --- */
int seq_lock_get(const pattern_t *p, uint32_t step, uint32_t inst, uint32_t param)
{
    uint32_t i;
    for (i = 0; i < p->nlock; i++)
        if (p->lock[i].step == step && p->lock[i].inst == inst && p->lock[i].param == param)
            return p->lock[i].val;
    return -1;
}

int seq_lock_set(pattern_t *p, uint32_t step, uint32_t inst, uint32_t param, uint32_t val)
{
    uint32_t i;
    for (i = 0; i < p->nlock; i++)
        if (p->lock[i].step == step && p->lock[i].inst == inst && p->lock[i].param == param) {
            p->lock[i].val = (uint8_t)val;
            return 0;
        }
    if (p->nlock >= NLOCK)
        return -1;
    p->lock[p->nlock].step = (uint8_t)step;
    p->lock[p->nlock].inst = (uint8_t)inst;
    p->lock[p->nlock].param = (uint8_t)param;
    p->lock[p->nlock].val = (uint8_t)val;
    p->nlock++;
    return 0;
}

void seq_locks_clear(pattern_t *p, int step, int inst)
{
    uint32_t i, j = 0;
    for (i = 0; i < p->nlock; i++)
        if (!((step < 0 || p->lock[i].step == step) && (inst < 0 || p->lock[i].inst == inst)))
            p->lock[j++] = p->lock[i];
    p->nlock = (uint8_t)j;
}

/* ---------------------------------------------------------- main loop --- */
int seq_pattern_empty(uint32_t p)
{
    const pattern_t *q = &song.pat[p];
    uint32_t s, i;
    for (s = 0; s < NSTEP; s++) {
        for (i = 0; i < NINST; i++)
            if (q->n[s][i].flags & N_ON)
                return 0;
        for (i = 0; i < NROW; i++)
            if (q->fx[s][i].fx & 0x7Fu)
                return 0;
    }
    return q->nlock == 0;
}

uint32_t seq_shown(void) { return play.pat; }

void seq_start(void)
{
    uint32_t i;
    if (pend) {                        /* a chain chosen while stopped is already in place; one waiting starts now */
        for (i = 0; i < pend_len; i++)
            song.chain[i] = pend_chain[i];
        song.chain_len = pend_len;
        pend = 0;
    }
    for (i = 0; i < NINST; i++) {
        rolls[i].left = 0;
        skip_pat[i] = -1;
    }
    spos = 0.0f;
    play.step = 0;
    play.chain_i = 0;
    play.pat = song.chain[0];
    play.frac = 0.0f;
    play.pass++;
    play.playing = 1;
}

void seq_stop(void)
{
    uint32_t i;
    play.playing = 0;
    for (i = 0; i < NINST; i++)
        rolls[i].left = 0;
    play.step = 0;
    play.chain_i = 0;
    play.pat = song.chain[0];
    play.frac = 0.0f;
}

void seq_set_chain(const uint8_t *pats, uint32_t n)
{
    uint32_t i;
    if (!n)
        return;
    if (n > NPAT)
        n = NPAT;
    if (!play.playing) {
        for (i = 0; i < n; i++)
            song.chain[i] = pats[i];
        song.chain_len = (uint8_t)n;
        play.chain_i = 0;
        play.pat = song.chain[0];
        return;
    }
    for (i = 0; i < n; i++)
        pend_chain[i] = pats[i];
    pend_len = (uint8_t)n;
    pend = 1;
}

/* the pattern after the playing one */
static uint32_t next_pat(void)
{
    if (pend)
        return pend_chain[0];
    return song.chain[(play.chain_i + 1u) % song.chain_len];
}

void seq_quantize(uint32_t *pat, uint32_t *step, int *ahead)
{
    uint32_t s = play.step, p = play.pat;
    *ahead = 0;
    if (play.frac >= 0.5f) {
        *ahead = 1;
        if (++s >= NSTEP) {
            s = 0;
            p = next_pat();
        }
    }
    *pat = p;
    *step = s;
}

void seq_skip_once(uint32_t inst, uint32_t pat, uint32_t step)
{
    skip_pat[inst] = (int8_t)pat;
    skip_step[inst] = (int8_t)step;
}

/* ------------------------------------------------------ audio interrupt --- */
static float step_len(uint32_t step)   /* swing: the first of each pair longer, the second shorter */
{
    float pair = 2.0f * SR * 60.0f / ((float)song.bpm * 4.0f);
    float first = pair * (float)song.swing * 0.01f;
    return (step & 1u) ? pair - first : first;
}

static void fire(uint32_t pat, uint32_t step, uint32_t inst, float len)
{
    const step_t *n = &song.pat[pat].n[step][inst];
    float vel;
    uint32_t i, mask = 0;
    if (!(n->flags & N_ON) || (n->flags & N_MUTE) || (song.mute >> inst & 1u))
        return;
    if (skip_pat[inst] == (int)pat && skip_step[inst] == (int)step) {   /* just played live: not twice */
        skip_pat[inst] = -1;
        return;
    }
    vel = (float)(n->vel ? n->vel : drum_param[inst][P_VEL]) * (1.0f / 127.0f);
    {                                  /* the step's parameter locks, until the instrument's next hit */
        const pattern_t *p = &song.pat[pat];
        for (i = 0; i < p->nlock; i++)
            if (p->lock[i].step == step && p->lock[i].inst == inst && p->lock[i].param < NPARAM) {
                mask |= 1u << p->lock[i].param;
                drum_lock_val[inst][p->lock[i].param] = p->lock[i].val;
            }
        drum_lock_mask[inst] = (uint16_t)mask;
    }
    drum_trigger(inst, vel, (float)n->pitch);
    if (n->roll > 1u) {
        rolls[inst].left = (uint8_t)(n->roll - 1u);
        rolls[inst].every = len / (float)n->roll;
        rolls[inst].wait = rolls[inst].every;
        rolls[inst].vel = vel;
        rolls[inst].semis = (float)n->pitch;
    } else {
        rolls[inst].left = 0;
    }
}

/* the hits whose time falls in [from, from + n) of the playing step: the step's own (micro >= 0) and the next
 * step's early ones (micro < 0) */
static void fire_window(float from, float n, float len)
{
    uint32_t s = play.step, p = play.pat, i, ns = s + 1u, np = p;
    float nlen;
    if (ns >= NSTEP) {
        ns = 0;
        np = next_pat();
    }
    nlen = step_len(ns);
    for (i = 0; i < NINST; i++) {
        const step_t *a = &song.pat[p].n[s][i], *b = &song.pat[np].n[ns][i];
        if ((a->flags & N_ON) && a->micro >= 0) {
            float t = (float)a->micro * len * (1.0f / 24.0f);
            if (t >= from && t < from + n)
                fire(p, s, i, len);
        }
        if ((b->flags & N_ON) && b->micro < 0) {
            float t = len + (float)b->micro * nlen * (1.0f / 24.0f);
            if (t >= from && t < from + n)
                fire(np, ns, i, nlen);
        }
    }
}

static void next_step(void)
{
    uint32_t i;
    play.step++;
    if (play.step < NSTEP)
        return;
    play.step = 0;
    if (pend) {                        /* the new chain from its start */
        for (i = 0; i < pend_len; i++)
            song.chain[i] = pend_chain[i];
        song.chain_len = pend_len;
        pend = 0;
        play.chain_i = 0;
    } else if (++play.chain_i >= song.chain_len) {
        play.chain_i = 0;
    }
    play.pat = song.chain[play.chain_i];
    play.pass++;
}

void seq_block(uint32_t frames)
{
    float left = (float)frames;
    uint32_t i;
    for (i = 0; i < NINST; i++) {      /* rolls: the hits still due */
        roll_t *r = &rolls[i];
        if (!r->left)
            continue;
        r->wait -= left;
        if (r->wait <= 0.0f) {
            drum_trigger(i, r->vel, r->semis);
            r->left--;
            r->wait += r->every;
        }
    }
    if (!play.playing)
        return;
    while (left > 0.0f) {
        float len = step_len(play.step), n = len - spos;
        if (n > left)
            n = left;
        fire_window(spos, n, len);
        spos += n;
        left -= n;
        if (spos >= len - 0.001f) {
            spos -= len;
            if (spos < 0.0f)
                spos = 0.0f;
            next_step();
        }
    }
    play.frac = spos / step_len(play.step);
}
