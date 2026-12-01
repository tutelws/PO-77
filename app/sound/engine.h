/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's sound engines: the contract between the sound's core (dsp/drum.c: the hits, the instrument's chain, the
 * render) and an engine (sound/engines/: how one kind of instrument makes its sound and names its knobs).
 *
 * An engine is a table (engine_t) of a few functions. It owns:
 *   - its twelve parameters' names and how they read on the screen (pinfo),
 *   - how the knobs' bytes become the numbers its sound uses (decode, into its own part of ctl_t),
 *   - the hit: its pitch (freq) and what else a new hit sets up (start),
 *   - the sound itself, CB samples at a time (block),
 *   - the shape the ENV page draws (shape).
 * The core owns the rest: the queue of hits, the fade of a retriggered hit, the filter and the drive after the
 * engine (unless the engine says otherwise: ENGF_OWN_FILTER, drive_p), the chorus and the sends (fx.c), the mix.
 *
 * Engines know nothing of the slots they sit in, but for the few that were made for one (METAL's decay ranges by
 * C.HAT, O.HAT, CYMBAL). Which engine plays in which slot is a sound pack's choice (sound/packs/).
 *
 * Included by dsp/drum.c only (one -O2 unit: the engines' helpers inline into their loops). */
#pragma once
#include <stdint.h>
#include "fastmath.h"
#include "../dsp/drum.h"
#include "../dsp/seq.h"

#define SR 44100.0f
#define CB 16u                         /* control block: envelopes every CB samples, lines between */
#define TWO_PI 6.2831853f

/* the engines, every pack's (a pack's slots are numbers from this list, so a project saved with one pack knows,
 * loaded under another, which slots changed engine: store.c). Never renumber; add at the end. */
enum {
    EID_MEMBRANE, EID_CLAP, EID_SNARE, EID_METAL, EID_TRASH, EID_RISER, EID_BASS,
    EID_PK_KICK,                       /* PERK's KICK (its reference's voice 1) */
    EID_PK_DRUM,                       /* PERK's TOM (voice 2) */
    EID_PK_SNARE,                      /* PERK's SNARE (voice 3) */
    EID_PK_HAT,                        /* PERK's C.HAT and O.HAT (voice 4) */
    EID_COUNT
};

/* a voice: one hit sounding. The fields are the engines' to use as they like (each says what it keeps where);
 * the core sets on, t, vel, f_cur, f_tgt, gate_s, fade and clears the rest on a new hit (hit_start) */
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
    float s[8];                        /* scratch for newer engines */
    uint32_t quiet;                    /* (the core: samples it has stayed under -70 dB: drum.c voice_quiet) */
} voice_t;

struct engine;
/* what a control block uses, decoded from the bytes: the chain's part (the core's) and the engine's own (e) */
typedef struct {
    const struct engine *e;
    /* the instrument's chain: the filter, the drive */
    int fmode;                         /* 0 off, 1 low-pass, 2 high-pass */
    float fa1, fa2, fa3, fk;
    float drive, drive_g, drive_bias, drive_off;
    float glide;                       /* a new hit glides from the last pitch: the per-CB step (1: no glide) */
    float choke;                       /* C.HAT chokes O.HAT while both have this on (METAL) */
    union {                            /* the engine's own numbers: its struct, cast (ENG_CTL) */
        float f[40];
        uint32_t u[40];
    } x;
} ctl_t;
#define ENG_CTL(type, c) ((type *)(void *)(c)->x.f)
#define ENG_CTL_FITS(type) _Static_assert(sizeof(type) <= sizeof(((ctl_t *)0)->x), #type " too big for ctl_t")

#define ENGF_OWN_FILTER 1u             /* no chain filter: FILTER's place is the engine's (BASS) */
#define ENGF_ALGO 2u                   /* P_ALGO is its ALGO (nine: three algorithms of three modes, drum.h) */
#define NO_PARAM 0xFFu

typedef struct engine {
    const char *name;                  /* on the ENGINE page's panel */
    uint8_t look;                      /* how the themes draw it: an ENG_* (drum.h); ENG_BASS also means a held note */
    uint8_t flags;
    uint8_t drive_p;                   /* the parameter the chain's drive reads (NO_PARAM: none) */
    const char *names[NPARAM];
    /* a parameter for the screen (FILTER's is the core's unless ENGF_OWN_FILTER) */
    void (*pinfo)(uint32_t inst, uint32_t p, const uint8_t *pv, pinfo_t *o);
    void (*decode)(uint32_t inst, ctl_t *c);          /* after the core's chain; c->glide is 1, c->choke 0 */
    float (*freq)(uint32_t inst, const ctl_t *c);      /* the hit's pitch before transposition (0: none, 1.0) */
    void (*start)(voice_t *v, const ctl_t *c);        /* a new hit, after the core's (none: nothing more) */
    void (*block)(voice_t *v, const ctl_t *c, float *buf);   /* CB samples added into buf; v->on = 0 when done */
    float (*shape)(uint32_t inst, const uint8_t *pv, float t, float *pitch, float *span);
    /* ENGF_ALGO: the names the ENGINE page shows, the three algorithms and each one's three modes (ALGORITHM and
     * SELECT step them) */
    const char *algos[3];
    const char *modes[9];
} engine_t;

/* an engine's table (a build has every engine; its pack uses some). Each engine file also says how the themes
 * draw it: #define LOOK_<NAME> ENG_<one of drum.h's> (the packs' slot lists name engines by <NAME>) */
#define ENGINE_DEF static const engine_t __attribute__((unused))

/* ---------------------------------------------------------- the helpers --- */
static inline float u7(uint32_t v) { return (float)v * (1.0f / 127.0f); }
static float rexp(float lo, float hi, float x) { return lo * fm_powf(hi / lo, x); }
static float step_s(void) { return 60.0f / ((float)song.bpm * 4.0f); }

/* fm_sin_turns for RAM code (PLAT_RAM_CODE: no calls out of RAM), the same numbers */
static inline __attribute__((always_inline)) float eng_sin_turns(float ph)
{
    float y = ph + 0.5f, f = (float)(int32_t)y;
    if (f > y)
        f -= 1.0f;
    return fm_sin_pi((ph - f) * FM_TWO_PI);
}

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

/* the fade every engine applies to its output (a retriggered hit fading out): one sample */
static inline void fade_on(voice_t *v)
{
    v->fade -= v->fade_step;
    if (v->fade < 0.0f)
        v->fade = 0.0f;
}

#define PV(p) drum_eff(i, (p))
#define PF(p) u7(drum_eff(i, (p)))
