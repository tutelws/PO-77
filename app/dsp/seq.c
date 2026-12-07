/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's sequencer (an -O2 unit): the clock, swing, micro-timing, rolls, the chain of patterns. seq_block runs in
 * the audio interrupt, once per control block, before the voices. */
#include "seq.h"
#include "fastmath.h"
#include "fx.h"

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
    float vel_step, semis_step, accel; /* the Performance roll's ramps (CyDrums Dash) */
    float vmul, loose;                 /* SOFT ROLL: each hit this much of the one before; its hits this loose */
    uint8_t cyc;                       /* steps its cycle still runs over (a roll slower than the step: 1/8, 1/8T,
                                        * 1/16T: it is not started again on them) */
} roll_t;
static roll_t rolls[NINST];
static uint16_t last_mask;             /* the instruments that hit last (on the last step with hits): a roll on an
                                        * empty step rolls them */
static uint16_t last_key = 0xFFFFu;    /* (that step: pattern << 4 | step) */
static uint32_t rnd = 0x13579BDu;
static float ramp_vel, ramp_semis;     /* the roll's ramps, from the moment it is held */
static uint8_t shuf_s, shuf_from, shuf_was;   /* SHUFFLE: the step whose hits play now; where it was pressed */
static float soft_g = 1.0f;            /* SOFT ROLL: its cycles' first hits (the first one full, then settled) */
static uint8_t roll_was;
static void load_step_fx(void);

void seq_defaults(void)
{
    uint32_t i;
    for (i = 0; i < sizeof song; i++)
        ((uint8_t *)&song)[i] = 0;
    song.bpm = 120;
    song.swing = 50;
    song.rec_q = 100;
    song.rec_w = 0;
    song.rec_cnt = 0;
    song.rec_click = 61;
    for (uint32_t li = 0; li < NLFO; li++)
        song.lfo_dir[li] = 64;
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

void seq_lock_del(pattern_t *p, uint32_t step, uint32_t inst, uint32_t param)
{
    uint32_t i, j = 0;
    for (i = 0; i < p->nlock; i++)
        if (!(p->lock[i].step == step && p->lock[i].inst == inst && p->lock[i].param == param))
            p->lock[j++] = p->lock[i];
    p->nlock = (uint8_t)j;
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

int8_t seq_edit = -1;
volatile uint16_t seq_audition;
uint32_t seq_shown(void) { return seq_edit >= 0 ? (uint32_t)seq_edit : play.pat; }

volatile uint16_t seq_count_left;
volatile uint8_t seq_click_lvl, seq_count_lvl;
static float cpos;                     /* the count-in's place in its step (samples) */

static void click_at(uint32_t step, uint32_t lvl)   /* the metronome on the quarters, the bar's first higher */
{
    if (lvl && (step & 3u) == 0u)
        drum_click(step == 0u, (float)lvl * 0.01f);
}

void seq_count_in(uint32_t bars)
{
    seq_count_left = (uint16_t)(bars * NSTEP);
    cpos = 0.0f;
    if (bars)
        click_at(0, seq_count_lvl);
}

/* EXPORT (GLO): the chain played out an instrument at a time, for recording stems. Each instrument with hits in the
 * chain, in the slots' order: a gap of one (straight) step, then the whole chain with only it heard (the others
 * still play, unheard: the sidechain and the chokes as in the mix; the master's effects and the recorded
 * Performance FX as always). At each gap's end everything is silenced (the last one's tails ring through the gap,
 * then go). It starts with a click (time zero). So in a DAW, at the same tempo, instrument k's (from 0) part
 * starts exactly k * (chain + 1) + 1 steps after the click */
volatile uint8_t seq_exp_on, seq_exp_inst = 0xFFu;
static uint16_t exp_left;              /* the instruments still to play out */
static float exp_gap;                  /* the gap's samples still to go (0: playing) */

static float straight_step(void) { return SR * 60.0f / ((float)song.bpm * 4.0f); }

uint32_t seq_export_mask(void)         /* the instruments with a hit in the chain (not muted there) */
{
    uint32_t c, s, i, m = 0;
    for (c = 0; c < song.chain_len; c++) {
        const pattern_t *p = &song.pat[song.chain[c]];
        for (s = 0; s < NSTEP; s++)
            for (i = 0; i < NINST; i++)
                if ((p->n[s][i].flags & N_ON) && !(p->n[s][i].flags & N_TIE) && !(p->mute >> i & 1u))
                    m |= 1u << i;
    }
    return m;
}

static void exp_next(void)             /* the next instrument's gap (or the end, after one more gap) */
{
    uint32_t i;
    play.playing = 0;
    for (i = 0; i < NINST; i++)
        rolls[i].left = 0;
    for (i = 0; i < NROW; i++)
        pfx_step[i].fx = 0;
    exp_gap = straight_step();
    for (i = 0; i < NINST && !(exp_left >> i & 1u); i++)
        ;
    seq_exp_inst = (uint8_t)(i < NINST ? i : 0xFFu);
    if (i < NINST)
        exp_left &= (uint16_t)~(1u << i);
}

void seq_export(uint32_t mask)
{
    seq_stop();
    seq_count_left = 0;
    if (pend) {                        /* (an order waiting: now) */
        uint32_t i;
        for (i = 0; i < pend_len; i++)
            song.chain[i] = pend_chain[i];
        song.chain_len = pend_len;
        pend = 0;
    }
    exp_left = (uint16_t)mask;
    seq_exp_on = mask ? 1u : 0u;
    if (seq_exp_on) {
        drum_click(1, 0.6f);           /* (time zero: the first gap starts with a click, to line the take up) */
        exp_next();
    }
}

void seq_export_stop(void)
{
    seq_exp_on = 0;
    seq_exp_inst = 0xFFu;
    exp_gap = 0.0f;
    drum_solo = 0;
    seq_stop();
}

static void exp_block(float *left)     /* a gap: its samples; at its end, silence, then the next one played out */
{
    uint32_t i;
    if (*left < exp_gap) {
        exp_gap -= *left;
        *left = 0.0f;
        return;
    }
    *left -= exp_gap;
    exp_gap = 0.0f;
    drum_silence();
    if (seq_exp_inst == 0xFFu) {       /* (the end) */
        seq_exp_on = 0;
        drum_solo = 0;
        seq_stop();
        *left = 0.0f;
        return;
    }
    drum_solo = (uint16_t)(1u << seq_exp_inst);
    for (i = 0; i < NINST; i++)
        skip_pat[i] = -1;
    spos = 0.0f;
    play.step = 0;
    play.chain_i = 0;
    play.pat = song.chain[0];
    play.frac = 0.0f;
    play.pass++;
    load_step_fx();
    play.playing = 1;
}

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
    load_step_fx();
    play.playing = 1;
    seq_count_left = 0;
    click_at(0, seq_click_lvl);
}

void seq_stop(void)
{
    uint32_t i;
    play.playing = 0;
    for (i = 0; i < NROW; i++)
        pfx_step[i].fx = 0;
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
    seq_edit = -1;                     /* a new order: the keys follow it again */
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
    if (pats[0] != play.pat)           /* playing: the new order from the pattern's end, its first shown and edited
                                        * at once (on every screen); then the keys follow the play again */
        seq_edit = (int8_t)pats[0];
}

/* the pattern after the playing one */
static uint32_t next_pat(void)
{
    if (pend)
        return pend_chain[0];
    return song.chain[(play.chain_i + 1u) % song.chain_len];
}

/* the Performance FX held, quantized to the steps (0.42.9): playing, one pressed in a step's first half is that
 * step's (it sounds at once), in its second half the next one's (it sounds from its start): the nearest step
 * (0.42.11). Let go, it goes on to the end of its step.
 * Its knobs follow at once. Stopped, at once */
#define PFX_GRACE 0.5f
volatile pfx_t pfx_tap[NPROW];          /* (a press not yet sounding: it sounds a step at least, even let go before) */

static void pfx_sync(int step_start)
{
    uint32_t r, j;
    for (r = 0; r < NPROW; r++) {
        const volatile pfx_t *w = pfx_live[r].fx || !pfx_tap[r].fx ? &pfx_live[r] : &pfx_tap[r];
        if (!play.playing || step_start || (pfx_on[r].fx != w->fx && play.frac < PFX_GRACE)) {
            for (j = 0; j < 4u; j++)
                pfx_on[r].v[j] = w->v[j];
            pfx_on[r].fx = w->fx;
            pfx_tap[r].fx = 0;
        } else if (pfx_on[r].fx == pfx_live[r].fx) {
            for (j = 0; j < 4u; j++)
                pfx_on[r].v[j] = pfx_live[r].v[j];
        }
    }
}

void seq_pfx_pos(uint32_t *pat, uint32_t *step, int *ahead)   /* where an effect pressed now starts (and is written) */
{
    uint32_t s = play.step, p = play.pat;
    *ahead = 0;
    if (play.frac >= PFX_GRACE) {
        *ahead = 1;
        if (++s >= NSTEP) {
            s = 0;
            p = next_pat();
        }
    }
    *pat = p;
    *step = s;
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

float seq_step_rate(void)              /* steps a sample now: the playing step's (swung) length, else straight */
{
    return play.playing ? 1.0f / step_len(play.step) : (float)song.bpm * 4.0f / (60.0f * SR);
}

float seq_swing_first(void)            /* the first step of a pair, in samples (swing) */
{
    return step_len(0);
}

static void fire(uint32_t pat, uint32_t step, uint32_t inst, float len)
{
    const step_t *n = &song.pat[pat].n[step][inst];
    float vel;
    uint32_t i, mask = 0;
    if (!(n->flags & N_ON) || (n->flags & (N_MUTE | N_TIE)) || (song.pat[pat].mute >> inst & 1u))
        return;                        /* (a tie: the note before is still held) */
    {                                  /* the gate: its step and the ties after it, on into the next pattern of the
                                        * chain (then BASS's release) */
        uint32_t j = step + 1u, q = pat, nt = 0;
        float g = len;
        for (;;) {
            if (j >= NSTEP) {
                if (q != play.pat || nt >= NSTEP)
                    break;
                q = next_pat();
                j = 0;
            }
            if (!(song.pat[q].n[j][inst].flags & N_TIE))
                break;
            g += step_len(j);
            nt++;
            j++;
        }
        drum_gate[inst] = g * (1.0f / 44100.0f);
    }
    if (skip_pat[inst] == (int)pat && skip_step[inst] == (int)step) {   /* just played live: not twice */
        skip_pat[inst] = -1;
        return;
    }
    vel = (float)(n->vel ? n->vel : drum_in_vel[inst]) * (1.0f / 127.0f);
    {                                  /* the step's parameter locks, until the instrument's next hit */
        const pattern_t *p = &song.pat[pat];
        for (i = 0; i < p->nlock; i++)
            if (p->lock[i].step == step && p->lock[i].inst == inst && p->lock[i].param < NLOCKP) {
                mask |= 1u << p->lock[i].param;
                drum_lock_val[inst][p->lock[i].param] = p->lock[i].val;
            }
        drum_lock_mask[inst] = (uint16_t)mask;
    }
    lfo_step_on[inst] = (uint16_t)((pat << 4 | step) + 1u);
    drum_trigger(inst, vel, (float)n->pitch);
    if ((uint16_t)(pat << 4 | step) != last_key) {   /* (a new step's hits: those of the one before go) */
        last_key = (uint16_t)(pat << 4 | step);
        last_mask = 0;
    }
    last_mask |= (uint16_t)(1u << inst);
    if (n->roll > 1u) {
        rolls[inst].left = (uint8_t)(n->roll - 1u);
        rolls[inst].every = len / (float)n->roll;
        rolls[inst].wait = rolls[inst].every;
        rolls[inst].vel = vel;
        rolls[inst].semis = (float)n->pitch;
        rolls[inst].vel_step = rolls[inst].semis_step = 0.0f;
        rolls[inst].accel = 1.0f;
        rolls[inst].vmul = 1.0f;
        rolls[inst].loose = 0.0f;
    } else {
        rolls[inst].left = 0;
    }
}

/* the Performance roll on an instrument from the step's start. SOFT ROLL (the chilled one): 1/8, 1/8T, 1/16, 1/16T,
 * each hit of a cycle softer than the one before (DECAY), a PITCH drift, the hits LOOSE; ROLL: 1/32 .. 1/128 (RATE), the
 * ramps (VELOCITY, PITCH, ACCEL) carry on while held. Returns the steps its cycle covers (a slower roll is started
 * again only when its cycle is done) */
static uint32_t perf_roll(uint32_t inst, float vel, float semis, float len)
{
    const volatile pfx_t *r = pfx_active(ROW_ROLL);
    static const uint8_t RATE[5] = {2, 3, 4, 6, 8};                  /* hits a step: 1/32, 1/48, 1/64, 1/96, 1/128 */
    static const uint8_t RSN[4] = {1, 3, 1, 3}, RSC[4] = {2, 4, 1, 2};   /* SOFT: 1/8, 1/8T, 1/16, 1/16T */
    uint32_t cnt, cyc = 1;
    roll_t *q = &rolls[inst];
    if (r->fx == PK_SOFTROLL) {
        uint32_t i = r->v[0] * 4u / 128u;
        cnt = RSN[i];
        cyc = RSC[i];
    } else {
        cnt = RATE[r->v[0] * 5u / 128u];
    }
    q->left = (uint8_t)(cnt - 1u);
    q->every = len * (float)cyc / (float)cnt;
    q->wait = q->every;
    q->cyc = (uint8_t)(cyc - 1u);
    if (r->fx == PK_SOFTROLL) {        /* DECAY: each hit 0.93 .. 0.5 of the one before; PITCH: down .. up a hit
                                        * (the middle: none); LOOSE: up to a fifth of the gap early or late */
        float d = 0.93f - 0.43f * (float)r->v[1] / 127.0f;
        q->vmul = d;
        q->vel_step = 0.0f;
        q->semis_step = ((float)r->v[2] - 64.0f) * (0.35f / 64.0f);
        q->accel = 1.0f;
        q->loose = (float)r->v[3] / 127.0f * 0.2f;
        q->vel = vel * soft_g;
        q->semis = semis + ramp_semis;
        ramp_semis = fm_clampf(ramp_semis + q->semis_step * (float)cnt, -12.0f, 12.0f);
        return cyc;
    }
    q->vmul = 1.0f;
    q->loose = 0.0f;
    q->vel_step = ((float)r->v[1] - 64.0f) * (0.12f / 64.0f);     /* VELOCITY RAMP: fading in or out */
    q->semis_step = ((float)r->v[2] - 64.0f) * (0.5f / 64.0f);     /* PITCH RAMP: falling or rising */
    q->accel = 1.0f + ((float)r->v[3] - 64.0f) * (0.08f / 64.0f);  /* ACCEL: hits closing up or opening */
    q->vel = vel + ramp_vel;
    q->semis = semis + ramp_semis;
    ramp_vel = fm_clampf(ramp_vel + q->vel_step * (float)cnt, -1.0f, 1.0f);   /* (bounded: a long hold, or a roll */
    ramp_semis = fm_clampf(ramp_semis + q->semis_step * (float)cnt, -24.0f, 24.0f);   /* recorded on every step) */
    return cyc;
}

static void load_step_fx(void)         /* the playing step's recorded Performance FX */
{
    const pattern_t *p = &song.pat[play.pat];
    uint32_t r, j;
    for (r = 0; r < NROW; r++) {
        const fxstep_t *f = &p->fx[play.step][r];
        if ((f->fx & 0x7Fu) && !(f->fx & FX_MUTE) && !(p->fx_off >> r & 1u)) {   /* (a row off: none of it) */
            for (j = 0; j < 4u; j++)
                pfx_step[r].v[j] = f->v[j];
            pfx_step[r].fx = f->fx & 0x7Fu;
        } else {
            pfx_step[r].fx = 0;
        }
    }
}

/* the hits whose time falls in [from, from + n) of the playing step: the step's own (micro >= 0) and the next
 * step's early ones (micro < 0) */
static void fire_window(float from, float n, float len)
{
    uint32_t s = play.step, p = play.pat, i, ns = play.step + 1u, np = p, rolling;
    float nlen;
    const volatile pfx_t *r = pfx_active(ROW_ROLL);
    if (ns >= NSTEP) {
        ns = 0;
        np = next_pat();
    }
    nlen = step_len(ns);
    if (from == 0.0f) {                /* a lock on a step with no hit of its instrument (automation: a knob recorded
                                        * live, or set there by hand): from here, on what still sounds, until the
                                        * instrument's next hit (its own step's locks then; a knob recorded while it
                                        * hit has its value there too) */
        const pattern_t *q = &song.pat[p];
        for (i = 0; i < q->nlock; i++) {
            const lock_t *l = &q->lock[i];
            if (l->step == play.step && l->param < NLOCKP && l->inst < NINST &&
                !(q->n[l->step][l->inst].flags & N_ON)) {
                drum_lock_val[l->inst][l->param] = l->val;
                drum_lock_mask[l->inst] |= (uint16_t)(1u << l->param);
            }
        }
    }
    rolling = r->fx == PK_ROLL || r->fx == PK_SOFTROLL;
    if (r->fx == PK_SHUFFLE)           /* SHUFFLE: another step's hits (shuf_s, set at the step's start) */
        s = shuf_s;
    if (from == 0.0f && play.step == 0u && !pfx_on[ROW_ROLL].fx)
        roll_was = 0;                  /* (a recorded roll's ramps start again with each pass: they never run away) */
    if (rolling != roll_was) {
        roll_was = (uint8_t)rolling;
        ramp_vel = ramp_semis = 0.0f;
        soft_g = 1.0f;
        for (i = 0; i < NINST; i++)
            rolls[i].cyc = 0;
    }
    if (from == 0.0f && rolling) {     /* the step's start: the rolled ones */
        uint16_t m = 0;
        for (i = 0; i < NINST; i++)
            if ((song.pat[p].n[s][i].flags & N_ON) && !(song.pat[p].n[s][i].flags & N_MUTE))
                m |= (uint16_t)(1u << i);
        if (!m)
            m = last_mask;
        m &= (uint16_t)~song.pat[p].mute;
        {
            uint16_t busy = 0;         /* (a slow roll's cycle still running: not started again) */
            int soft = r->fx == PK_SOFTROLL, any = 0;
            for (i = 0; i < NINST; i++)
                if (rolls[i].cyc) {
                    busy |= (uint16_t)(1u << i);
                    rolls[i].cyc--;
                }
            for (i = 0; i < NINST; i++)
                if ((m >> i & 1u) && !(busy >> i & 1u)) {
                    const step_t *a = &song.pat[p].n[s][i];
                    float vel = (float)((a->flags & N_ON) && a->vel ? a->vel : drum_in_vel[i]) * (1.0f / 127.0f);
                    float semis = (a->flags & N_ON) ? (float)a->pitch : 0.0f;
                    float v0 = soft ? vel * soft_g : vel + ramp_vel;
                    drum_lock_mask[i] = 0;
                    drum_trigger(i, fm_clampf(v0, 0.05f, 1.0f), semis + ramp_semis);
                    perf_roll(i, vel, semis, len);
                    any = 1;
                }
            if (soft && any)           /* (from the second cycle on, a little softer: the roll settles back) */
                soft_g = 0.8f;
        }
        return;
    }
    for (i = 0; i < NINST; i++) {
        const step_t *a = &song.pat[p].n[s][i], *b = &song.pat[np].n[ns][i];
        if ((a->flags & N_ON) && (a->micro >= 0 || s != play.step)) {
            float t = s != play.step ? 0.0f : (float)a->micro * len * (1.0f / 100.0f);   /* (another step's: on the beat) */
            if (t >= from && t < from + n)
                fire(p, s, i, len);
        }
        if ((b->flags & N_ON) && b->micro < 0 && !rolling && r->fx != PK_SHUFFLE) {
            float t = len + (float)b->micro * nlen * (1.0f / 100.0f);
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
        seq_edit = -1;
    } else if (++play.chain_i >= song.chain_len) {
        play.chain_i = 0;
        if (seq_exp_on) {              /* EXPORT: the chain played out: the next one's gap */
            play.pat = song.chain[0];
            exp_next();
            return;
        }
    }
    play.pat = song.chain[play.chain_i];
    play.pass++;
}

/* SHUFFLE (0.45, for fills): which step's hits play now. MODE: SCRAMBLE (any step of the pattern that has hits),
 * BACKWARDS (the bar from its end), HALF (half time from where it was pressed), DOUBLE (twice as fast from there),
 * STUMBLE (a step early, late or again); AMOUNT: the chance a step is moved (the middle: most of them) */
static void shuffle_step(void)
{
    const volatile pfx_t *r = pfx_active(ROW_ROLL);
    uint32_t st = play.step, d, mode, i, k;
    if (r->fx != PK_SHUFFLE) {
        shuf_was = 0;
        shuf_s = (uint8_t)st;
        return;
    }
    if (!shuf_was) {
        shuf_was = 1;
        shuf_from = (uint8_t)st;
    }
    shuf_s = (uint8_t)st;
    rnd = rnd * 1664525u + 1013904223u;
    if ((rnd >> 25) >= 30u + r->v[1])  /* (AMOUNT 0: ~1 in 4 moved; the middle ~3 in 4; full: every one) */
        return;
    mode = r->v[0] * NSHUF_MODE / 128u;
    d = (st + NSTEP - shuf_from) % NSTEP;
    if (mode == SH_SCRAMBLE) {
        for (k = 0; k < 6u; k++) {     /* (a step with hits, if one turns up) */
            uint32_t c;
            rnd = rnd * 1664525u + 1013904223u;
            c = (rnd >> 16) % NSTEP;
            for (i = 0; i < NINST; i++)
                if ((song.pat[play.pat].n[c][i].flags & N_ON) && !(song.pat[play.pat].n[c][i].flags & N_MUTE))
                    break;
            shuf_s = (uint8_t)c;
            if (i < NINST)
                break;
        }
    } else if (mode == SH_BACKWARDS) {
        shuf_s = (uint8_t)(NSTEP - 1u - st);
    } else if (mode == SH_HALF) {
        shuf_s = (uint8_t)((shuf_from + d / 2u) % NSTEP);
    } else if (mode == SH_DOUBLE) {
        shuf_s = (uint8_t)((shuf_from + 2u * d) % NSTEP);
    } else {
        static const int8_t OFS[4] = {-1, 0, 1, -2};
        rnd = rnd * 1664525u + 1013904223u;
        shuf_s = (uint8_t)(((int32_t)st + OFS[rnd >> 30] + (int32_t)NSTEP) % (int32_t)NSTEP);
    }
}

static void step_begins(void)
{
    pfx_sync(1);
    load_step_fx();
    shuffle_step();
    click_at(play.step, seq_click_lvl);
}

void seq_block(uint32_t frames)
{
    float left = (float)frames;
    uint32_t i, a = seq_audition;
    pfx_sync(0);
    if (a) {                           /* a step listened to: its hits as the sequence plays them (locks, pitch, rolls) */
        seq_audition = 0;
        for (i = 0; i < NINST; i++)
            fire((a - 1u) >> 4, (a - 1u) & 15u, i, step_len((a - 1u) & 15u));
    }
    for (i = 0; i < NINST; i++) {      /* rolls: the hits still due */
        roll_t *r = &rolls[i];
        if (!r->left)
            continue;
        r->wait -= left;
        if (r->wait <= 0.0f) {
            r->vel = r->vel * r->vmul + r->vel_step;
            r->semis += r->semis_step;
            drum_trigger(i, fm_clampf(r->vel, 0.05f, 1.0f), r->semis);
            r->left--;
            r->every *= r->accel;
            r->wait += r->every;
            if (r->loose > 0.0f) {     /* (SOFT ROLL: the next a little early or late) */
                rnd = rnd * 1664525u + 1013904223u;
                r->wait += r->every * r->loose * ((float)(int32_t)rnd * (1.0f / 2147483648.0f));
            }
        }
    }
    if (seq_count_left && !play.playing) {   /* the count-in: its clicks, then the play from the start */
        float len = SR * 60.0f / ((float)song.bpm * 4.0f);
        cpos += left;
        while (cpos >= len && seq_count_left) {
            cpos -= len;
            if (--seq_count_left == 0u) {
                seq_start();
                spos = cpos;
                left = 0.0f;
            } else {
                click_at((NSTEP - seq_count_left % NSTEP) % NSTEP, seq_count_lvl);
            }
        }
    }
    if (seq_exp_on && !play.playing) {   /* EXPORT: a gap */
        exp_block(&left);
        if (!play.playing)
            return;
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
            if (!play.playing) {       /* (EXPORT: the chain played out) */
                if (left > 0.0f)
                    exp_block(&left);
                if (!play.playing)
                    break;
                continue;
            }
            step_begins();
        }
    }
    play.frac = spos / step_len(play.step);
}
