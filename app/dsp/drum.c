/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's sound's core (an -O2 unit, fm1.toml o2): the hits, the instrument's chain (a filter and a drive after its
 * engine), the mix. The engines are sound/engines/ (the contract: sound/engine.h), which plays in which slot is the
 * sound pack's (sound/packs/; build.sh PO77_SOUND picks one). Single-precision floats only (the FM-1's FPU). */
#include "drum.h"
#include "plat.h"
#include "fastmath.h"
#include "seq.h"
#include "fx.h"
#include "../sound/engine.h"
#include "../sound/types.h"

static uint8_t slot_role[NINST];       /* each slot's instrument's role (R_CH, R_OH, R_NONE: sound/types.h) */

#include "../sound/engines/membrane.c"
#include "../sound/engines/clap.c"
#include "../sound/engines/snare.c"
#include "../sound/engines/metal.c"
#include "../sound/engines/riser.c"
#include "../sound/engines/bass.c"
#include "../sound/engines/pk_common.c"
#include "../sound/engines/pk_drum.c"
#include "../sound/engines/pk_snare.c"
#include "../sound/engines/pk_hat.c"

/* the pack in this build (build.sh PO77_SOUND writes app/build/po77_sound.h; without it, CLASSIC) */
#include "../sound/packs/packs.h"
#if __has_include("../build/po77_sound.h")
#include "../build/po77_sound.h"
#endif
#ifndef PO77_SOUND
#define PO77_SOUND CLASSIC
#endif
#define PACK_CAT_(a, b) a##b
#define PACK_CAT(a, b) PACK_CAT_(a, b)

#define TAIL_S 0.006f                  /* a retriggered hit fades out over this while the new one starts */

/* the instruments (sound/types.h), unrolled */
#define T_ENG(id, nm, cd, eng, role, vel, ...) &ENGINE_##eng,
#define T_LOOK(id, nm, cd, eng, role, vel, ...) LOOK_##eng,
#define T_NAME(id, nm, cd, eng, role, vel, ...) nm,
#define T_ROLE(id, nm, cd, eng, role, vel, ...) role,
#define T_CODE(id, nm, cd, eng, role, vel, ...) cd,
#define T_VEL(id, nm, cd, eng, role, vel, ...) vel,
#define T_DEF(id, nm, cd, eng, role, vel, ...) {__VA_ARGS__},
static const engine_t *const TY_ENG[NTYPE] = {SOUND_TYPES(T_ENG)};
static const uint8_t TY_LOOK[NTYPE] = {SOUND_TYPES(T_LOOK)};
static const char *const TY_NAME[NTYPE] = {SOUND_TYPES(T_NAME)};
static const char *const TY_CODE[NTYPE] = {SOUND_TYPES(T_CODE)};
static const uint8_t TY_ROLE[NTYPE] = {SOUND_TYPES(T_ROLE)};
static const uint8_t TY_VEL[NTYPE] = {SOUND_TYPES(T_VEL)};
static const uint8_t TY_DEF[NTYPE][NPARAM] = {SOUND_TYPES(T_DEF)};

/* every pack: its number, its name, the instruments its slots start with */
#define P_ID(n, id, label) id,
#define P_LABEL(n, id, label) label,
#define P_TYPES(n, id, label) PACK_##n,
#define P_PID(n, id, label) PID_##n = id,
#define SP_ENUM(n, id, label) SP_##n,
enum { SOUND_PACKS(P_PID) PID_END_ };
enum { SOUND_PACKS(SP_ENUM) SP_N };
static const uint8_t PACK_ID[SP_N] = {SOUND_PACKS(P_ID)};
static const char *const PACK_LABEL[SP_N] = {SOUND_PACKS(P_LABEL)};
static const uint8_t PACK_TYPES[SP_N][NINST] = {SOUND_PACKS(P_TYPES)};
#define THIS_PACK PACK_CAT(SP_, PO77_SOUND)
const uint8_t drum_pack_id = PACK_CAT(PID_, PO77_SOUND);
const char *drum_pack_name(void) { return PACK_LABEL[THIS_PACK]; }

/* the slots: the instrument each holds, and what follows from it */
static const engine_t *ENG[NINST];
uint8_t drum_type[NINST];
uint8_t drum_engine[NINST];
uint8_t drum_def_vel[NINST];
static char inst_names[NINST][12];
const char *drum_inst_name[NINST] = {inst_names[0], inst_names[1], inst_names[2], inst_names[3], inst_names[4],
                                     inst_names[5], inst_names[6], inst_names[7], inst_names[8], inst_names[9],
                                     inst_names[10]};
_Static_assert(NINST == 11, "drum_inst_name's list");
keep_t drum_keep[NKEEP];

const uint8_t *drum_pack_types(uint32_t pack_id)
{
    uint32_t k;
    for (k = 0; k < SP_N; k++)
        if (PACK_ID[k] == pack_id)
            return PACK_TYPES[k];
    return PACK_TYPES[THIS_PACK];      /* (a pack this firmware does not know: its own) */
}

const char *drum_type_name(uint32_t t) { return t < NTYPE ? TY_NAME[t] : ""; }
const char *drum_inst_code(uint32_t inst) { return inst < NINST ? TY_CODE[drum_type[inst]] : ""; }

static void names(void)                /* "C.HAT", or "C.HAT 1", "C.HAT 2" when more than one slot holds it */
{
    uint32_t i, j, cnt, nth;
    for (i = 0; i < NINST; i++) {
        char *o = inst_names[i];
        const char *s = TY_NAME[drum_type[i]];
        for (cnt = nth = 0, j = 0; j < NINST; j++)
            if (drum_type[j] == drum_type[i]) {
                cnt++;
                if (j < i)
                    nth++;
            }
        for (j = 0; s[j] && j < 9u; j++)
            o[j] = s[j];
        if (cnt > 1u) {
            o[j++] = ' ';
            if (nth + 1u >= 10u)
                o[j++] = (char)('0' + (nth + 1u) / 10u);
            o[j++] = (char)('0' + (nth + 1u) % 10u);
        }
        o[j] = 0;
    }
}

static void slot_silence(uint32_t inst);

void drum_set_type(uint32_t inst, uint32_t t)
{
    if (inst >= NINST || t >= NTYPE)
        return;
    if (ENG[inst] && ENG[inst] != TY_ENG[t])
        slot_silence(inst);      /* (another engine: its voice's state means nothing to the new one) */
    drum_type[inst] = (uint8_t)t;
    drum_engine[inst] = TY_LOOK[t];
    drum_def_vel[inst] = TY_VEL[t];
    slot_role[inst] = TY_ROLE[t];
    ENG[inst] = TY_ENG[t];
    names();
}

void drum_set_types(const uint8_t *types)
{
    uint32_t i;
    for (i = 0; i < NINST; i++)
        drum_set_type(i, types[i] < NTYPE ? types[i] : PACK_TYPES[THIS_PACK][i]);
}

/* ALGORITHM: the slot holds another instrument. The one it leaves, if its knobs were turned, is kept aside
 * (drum_keep: the NKEEP last ones, any slots', the newest first, saved with the project and the kits) and comes
 * back as it was when the slot holds it again; else the new one's defaults */
static int keep_find(uint32_t slot, uint32_t t)
{
    uint32_t k;
    for (k = 0; k < NKEEP; k++)
        if (drum_keep[k].slot == slot && drum_keep[k].type == t)
            return (int)k;
    return -1;
}

static void keep_drop(uint32_t k)      /* (the ones after it move up) */
{
    for (; k + 1u < NKEEP; k++)
        drum_keep[k] = drum_keep[k + 1u];
    drum_keep[NKEEP - 1u].slot = 0xFFu;
}

void drum_keep_push(keep_t *pool, uint32_t slot, uint32_t t, const uint8_t *p)
{
    uint32_t k, j, at = NKEEP - 1u;    /* (the oldest goes, if none is free and none is this one's) */
    for (k = 0; k < NKEEP; k++)
        if (pool[k].slot == 0xFFu || (pool[k].slot == slot && pool[k].type == t)) {
            at = k;
            break;
        }
    for (k = at; k > 0u; k--)
        pool[k] = pool[k - 1u];
    pool[0].slot = (uint8_t)slot;
    pool[0].type = (uint8_t)t;
    for (j = 0; j < NPARAM; j++)
        pool[0].p[j] = p[j];
}

void drum_keep_clear(keep_t *pool)
{
    uint32_t k;
    for (k = 0; k < NKEEP; k++)
        pool[k].slot = 0xFFu;
}

int drum_kept(uint32_t slot)
{
    uint32_t k;
    for (k = 0; k < NKEEP; k++)
        if (drum_keep[k].slot == slot)
            return drum_keep[k].type;
    return -1;
}

void drum_switch_type(uint32_t inst, uint32_t t)
{
    uint32_t j, a;
    int k, fresh = 1;
    uint8_t cur[NPARAM];
    if (inst >= NINST || t >= NTYPE || t == drum_type[inst])
        return;
    a = drum_type[inst];
    for (j = 0; j < NPARAM; j++) {
        cur[j] = drum_param[inst][j];
        if (cur[j] != TY_DEF[a][j])
            fresh = 0;
    }
    k = keep_find(inst, t);
    for (j = 0; j < NPARAM; j++)       /* the new one: as it was kept, or as it starts */
        drum_param[inst][j] = k >= 0 ? drum_keep[k].p[j] : TY_DEF[t][j];
    if (k >= 0)
        keep_drop((uint32_t)k);
    if (!fresh)
        drum_keep_push(drum_keep, inst, a, cur);
    drum_set_type(inst, t);
}

/* an older save's stash (sp: the pack each slot's knobs st were for, 0xFF none; before every firmware had every
 * instrument, a slot another pack's engine had kept them there): each whose instrument differs from the slot's
 * (types), kept aside as ALGORITHM's (in pool) */
void drum_old_stash(const uint8_t *types, const uint8_t *sp, const uint8_t (*st)[NPARAM], keep_t *pool)
{
    uint32_t i, k;
    for (i = 0; i < NINST; i++)
        for (k = 0; k < SP_N; k++)
            if (sp[i] == PACK_ID[k] && PACK_TYPES[k][i] != types[i])
                drum_keep_push(pool, i, PACK_TYPES[k][i], st[i]);
}

const char *drum_engine_name(uint32_t inst) { return inst < NINST && ENG[inst] ? ENG[inst]->name : ""; }
int drum_same_engine(uint32_t a, uint32_t b) { return a < NINST && b < NINST && ENG[a] == ENG[b]; }
int drum_has_algo(uint32_t inst) { return inst < NINST && ENG[inst] && (ENG[inst]->flags & ENGF_ALGO); }

int drum_algo_names(uint32_t inst, uint32_t v, const char *const **algos, const char *const **modes)
{
    if (!drum_has_algo(inst))
        return 0;
    *algos = ENG[inst]->algos;
    *modes = &ENG[inst]->modes[algo_index(v) / 3u * 3u];
    return 1;
}

volatile uint8_t drum_param[NINST][NPARAM];
volatile uint32_t drum_hits[NINST];
volatile float drum_hit_vel[NINST];
volatile uint16_t drum_lock_mask[NINST];
volatile uint8_t drum_lock_val[NINST][NLOCKP];
volatile uint8_t drum_in_vel[NINST];
volatile int16_t drum_mod[NINST][NPARAM];
volatile int16_t drum_vmod[NINST];
volatile uint16_t drum_solo;
volatile uint8_t drum_prof[NINST + 1];   /* the render's time, % of real time: each instrument's, then the rest */
static uint32_t prof_acc[NINST + 1], prof_n;

void drum_default_inst(uint32_t inst)  /* the knobs of the instrument the slot holds */
{
    uint32_t j;
    for (j = 0; j < NPARAM; j++)
        drum_param[inst][j] = TY_DEF[drum_type[inst]][j];
    drum_in_vel[inst] = drum_def_vel[inst];
}

void drum_defaults(void)               /* the pack's kit: its instruments, as they start */
{
    uint32_t i;
    drum_set_types(PACK_TYPES[THIS_PACK]);
    for (i = 0; i < NINST; i++)
        drum_default_inst(i);
    drum_keep_clear(drum_keep);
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
float filt_hz(uint32_t v)
{
    if (v < 60u)                       /* left: low-pass, closing from 20 kHz to 60 Hz */
        return -rexp(20000.0f, 60.0f, (float)(60u - v) / 60.0f);
    if (v > 67u)                       /* right: high-pass, opening from 20 Hz to 8 kHz */
        return rexp(20.0f, 8000.0f, (float)(v - 67u) / 60.0f);
    return 0.0f;
}

void drum_pinfo(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o)
{
    const engine_t *e = ENG[inst];
    if (p >= NPARAM) {                 /* (P_VELMOD: an LFO's target) */
        o->name = "VELOCITY";
        o->kind = K_PCT;
        o->val = 0.0f;
        o->text = 0;
        return;
    }
    o->name = e->names[p];
    o->kind = K_PCT;
    o->val = (float)pv[p];
    o->text = 0;
    if (p == P_FILTER && !(e->flags & ENGF_OWN_FILTER)) {
        o->kind = K_FILTER;
        o->val = filt_hz(pv[p]);
        return;
    }
    if (e->pinfo)
        e->pinfo(inst, p, pv, o);
}

float drum_shape(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span)
{
    *pitch = 0.0f;
    if (ENG[inst] && ENG[inst]->shape)
        return ENG[inst]->shape(inst, pv, t, pitch, span);
    *span = 1.0f;
    return 0.0f;
}

/* ------------------------------------------------------------------ voices --- */
float drum_gate[NINST];                /* the next hit's gate (the sequencer's step and ties; -1 a key's), then 0 */

typedef struct {
    voice_t v, tail;
    float ic1, ic2;                    /* the chain's filter */
} inst_t;

static inst_t ins[NINST];
static ctl_t ctl[NINST];

/* the parameters a control block uses, decoded from the bytes: the chain's, then the engine's */
static void decode(uint32_t i, ctl_t *c)
{
    const engine_t *e = ENG[i];
    float f;
    c->e = e;
    c->fmode = 0;
    c->drive = 0.0f;
    c->glide = 1.0f;
    c->choke = 0.0f;
    if (!(e->flags & ENGF_OWN_FILTER)) {
        f = filt_hz(PV(P_FILTER));
        c->fmode = f < 0.0f ? 1 : f > 0.0f ? 2 : 0;
        c->fk = 2.0f - 1.9f * PF(P_RESO);
        if (c->fmode)
            svf_coef(fm_fabsf(f), c->fk, &c->fa1, &c->fa2, &c->fa3);
    }
    if (e->drive_p != NO_PARAM)
        c->drive = PF(e->drive_p);
    c->drive_g = 1.0f + 24.0f * c->drive * c->drive;
    c->drive_bias = 0.25f * c->drive;  /* a little asymmetry: even harmonics, the analogue's warmth */
    c->drive_off = fm_tanhf(c->drive_bias);
    e->decode(i, c);
}

/* ---------------------------------------------------------- the hit starts --- */
static void hit_start(uint32_t i, float vel, float semis, const ctl_t *c)
{
    inst_t *s = &ins[i];
    voice_t *v = &s->v;
    uint32_t k;
    float tgt = (c->e->freq ? c->e->freq(i, c) : 1.0f) * fm_exp2f(semis / 12.0f);
    int glides = c->glide < 1.0f;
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
        for (k = 0; k < 8u; k++)
            v->s[k] = 0.0f;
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
    v->quiet = 0;
    v->cnt = 0;
    v->hold = 0.0f;
    if (c->e->start)
        c->e->start(v, c);
    if (slot_role[i] == R_CH && c->choke > 0.0f) {   /* a closed hat chokes the open ones */
        uint32_t o;
        for (o = 0; o < NINST; o++)
            if (slot_role[o] == R_OH && ctl[o].choke > 0.0f && ins[o].v.on)
                ins[o].v.fade_step = 1.0f / (0.004f * SR);
    }
    drum_hit_vel[i] = vel;
    drum_hits[i]++;
}

/* a voice heard no more ends (0.42.9): after 0.1 s, once it has stayed under -70 dB (of full scale) for 120 ms, it
 * fades out over 3 ms (no step: no click, and at -70 dB nothing to hear anyway) instead of being computed down to
 * -96 dB, a long cymbal's or 808's seconds. (120 ms: longer than a stutter's gap or a low note's half-wave) */
#define QUIET_LVL 0.0003f
#define QUIET_N (uint32_t)(0.12f * SR)
static void voice_quiet(voice_t *v, const float *b, const ctl_t *c)
{
    float pk = 0.0f;
    uint32_t k;
    if (!v->on || v->t < (uint32_t)(0.1f * SR) || c->glide < 1.0f)
        return;                        /* (a gliding one, the 808: its next note goes on from it, legato) */
    for (k = 0; k < CB; k++) {
        float a = b[k] < 0.0f ? -b[k] : b[k];
        if (a > pk)
            pk = a;
    }
    if (pk >= QUIET_LVL) {
        v->quiet = 0;
        return;
    }
    v->quiet += CB;
    if (v->quiet >= QUIET_N && v->fade_step == 0.0f)
        v->fade_step = 1.0f / (0.003f * SR);
}

static void voice_block(voice_t *v, const ctl_t *c, float *buf)
{
    if (c->e && c->e->block)
        c->e->block(v, c, buf);
    else
        v->on = 0;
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

static void slot_silence(uint32_t inst)
{
    ins[inst].v.on = 0;
    ins[inst].tail.on = 0;
    __asm__ volatile("" ::: "memory");   /* (stopped before the engine changes under it) */
}

void drum_trigger(uint32_t inst, float vel, float semis)
{
    if (inst >= NINST || !ENG[inst])
        return;
    if (drum_vmod[inst])               /* an LFO on the velocity */
        vel = fm_clampf(vel + (float)drum_vmod[inst] * (1.0f / 127.0f), 0.02f, 1.0f);
    decode(inst, &ctl[inst]);
    hit_start(inst, vel, semis, &ctl[inst]);
    fx_hit(inst, vel);
}

static float click_ph, click_inc, click_amp;
void drum_click(int accent, float level)
{
    click_ph = 0.0f;
    click_inc = (accent ? 1568.0f : 1047.0f) / SR;   /* G6 the bar's first, C6 the others */
    click_amp = 0.45f * fm_clampf(level, 0.0f, 1.0f) * (accent ? 1.0f : 0.7f);
}

/* The Performance DRIVE (0.47.3), the PO-12's: done to each instrument on its own, so they never run into one
 * another (no mush where they meet). Each one's level is followed (at once up, ~40 ms down) and its gain set to bring
 * it to one level: the tails and the quiet hauled up into a wall (GAIN: how far, +8 .. +40 dB, the middle +24) while
 * the hits keep their edge; then into a clip (0.47.4: driven hard, the hits too: x1.5 .. x6.5, the middle x4), TONE a
 * low-pass (the middle ~6 kHz, the top open), LEVEL out (the middle: the peaks as without it, ~+4 dB louder) */
#define PD_T 0.3f                      /* (the level each is brought to, inside) */
#define PD_OUT 0.6f                    /* (... and out) */
static float pd_env[NINST], pd_lp[NINST], pd_w, pd_w1;

static void pdrv(uint32_t i, float *b, uint32_t n)
{
    float a = fx_pdrv_v[0], gmax = fm_exp2f((8.0f + 32.0f * a) * 0.16609640f), k = 1.5f + 5.0f * a;
    float tc = 0.15f + 0.85f * fx_pdrv_v[1], out = fx_pdrv_v[2] * PD_OUT / fm_tanhf(k), e = pd_env[i], l = pd_lp[i];
    float w = pd_w, dw = (pd_w1 - pd_w) / (float)n;
    uint32_t j;
    for (j = 0; j < n; j++, w += dw) {
        float x = b[j], ax = fm_fabsf(x), g, y;
        e = ax > e ? ax : e * 0.99943f;
        g = PD_T / fm_maxf(e, 1e-6f);
        g = g < gmax ? g : gmax;
        y = fm_tanhf(k * x * g * (1.0f / PD_T)) * out;
        l += tc * (y - l);
        b[j] = x + w * (l - x);
    }
    pd_env[i] = fm_flush(e);
    pd_lp[i] = fm_flush(l);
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
        pd_w1 = fx_pdrv_wet;
        if ((done & 63u) == 0u)
            lfo_block(64);             /* the LFOs move every 64 samples */
        fx_bus_clear();
        for (k = 0; k < CB; k++)
            dry[k] = side[k] = 0.0f;
        for (i = 0; i < NINST; i++) {
            inst_t *s = &ins[i];
            ctl_t *c = &ctl[i];
            uint32_t pt0 = plat_ticks24();
            if (!s->v.on && !s->tail.on) {
                if (fx_inst_ringing(i)) {      /* its chorus still sounding: silence through it */
                    for (k = 0; k < CB; k++)
                        buf[k] = 0.0f;
                    PLAT_FAR(fx_inst)(i, buf, dry, side, CB);
                }
                continue;
            }
            if ((done & 63u) == 0u)    /* the knobs, read again every 64 samples */
                decode(i, c);
            for (k = 0; k < CB; k++)
                buf[k] = 0.0f;
            if (s->v.on) {
                voice_block(&s->v, c, buf);
                voice_quiet(&s->v, buf, c);
            }
            if (s->tail.on) {          /* (on its own, to be heard alone; then into the instrument's) */
                float tb[CB];
                for (k = 0; k < CB; k++)
                    tb[k] = 0.0f;
                voice_block(&s->tail, c, tb);
                voice_quiet(&s->tail, tb, c);
                for (k = 0; k < CB; k++)
                    buf[k] += tb[k];
            }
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
            if (pd_w > 0.0f || fx_pdrv_wet > 0.0f)
                pdrv(i, buf, CB);
            s->ic1 = fm_flush(s->ic1);
            s->ic2 = fm_flush(s->ic2);
            if (!(s->ic1 == s->ic1 && s->ic2 == s->ic2 && s->ic1 < 1e6f && s->ic1 > -1e6f))
                s->ic1 = s->ic2 = 0.0f;   /* (an engine gone wrong: its filter not held there for good) */
            if (drum_solo && !(drum_solo >> i & 1u))
                for (k = 0; k < CB; k++)   /* (EXPORT: only the one being played out is heard; the others still
                                            * play, so the sidechain and the chokes are as in the mix) */
                    buf[k] = 0.0f;
            PLAT_FAR(fx_inst)(i, buf, dry, side, CB);   /* to the mix (in stereo), the sends and the sidechain */
            prof_acc[i] += plat_ticks24() - pt0;
        }
        {
            uint32_t pt0 = plat_ticks24();
            pd_w = pd_w1;
            fx_rate = seq_step_rate();
            fx_swing1 = seq_swing_first();
            PLAT_FAR(fx_master)(dry, side, CB);  /* the global effects, the performance effects */
            prof_acc[NINST] += plat_ticks24() - pt0;
        }
        if ((prof_n += CB) >= 22050u) {   /* (every half second: the shares, % of the time it covered) */
            uint32_t q, wall = prof_n * (1000000u / 44100u) * PLAT_TICKS_PER_US / 100u;
            for (q = 0; q <= NINST; q++) {
                uint32_t pc = prof_acc[q] / (wall ? wall : 1u);
                drum_prof[q] = (uint8_t)(pc > 255u ? 255u : pc);
                prof_acc[q] = 0;
            }
            prof_n = 0;
        }
        for (k = 0; k < CB; k++) {
            gain_now += (gain - gain_now) * 0.004f;   /* MASTER glides: no step at a block's edge */
            float c = 0.0f;
            if (click_amp > 0.0005f) { /* the click: after MASTER's effects, at MASTER's level */
                click_ph += click_inc;
                click_ph -= (float)(int)click_ph;
                c = fm_sin_turns(click_ph) * click_amp;
                click_amp *= 0.99849f; /* (15 ms) */
            }
            lr[2 * (done + k)] = (int32_t)(fm_tanhf(dry[k] + side[k] + c) * gain_now);
            lr[2 * (done + k) + 1] = (int32_t)(fm_tanhf(dry[k] - side[k] + c) * gain_now);
        }
    }
}
