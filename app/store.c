/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PO-77's flash: the working state (kept as it changes, two copies so a power cut leaves the last one), the kit
 * library, and thirteen slots for projects (plat_data's area, 0x97000 ..). Main loop only.
 * Included by ui.c. */

#define OP_MAGIC 0x3936504Fu           /* "OP69" (the name it had: kept, so its saves still load) */
#define OP_VER 8u                     /* 2: CHORUS in VEL's place, MIX (level, pan, WIDTH); 3: IN VEL; 4: BASS's ADSR,
                                        * the FX rows off; 5: OFFSET in % (was 24ths); 6: the DRIVE send and its GLO page; 7: mutes per pattern; 8: the VELOCITY screen's settings per instrument and pattern;
                                        * 1..5 load */
#define SECT 4096u
#define WORK_A 0x97000u                /* 6 sectors each */
#define WORK_B 0x9D000u
#define BLOB_MAX (6u * SECT)
#define KITS_A 0xA3000u                /* 2 sectors each */
#define KITS_B 0xA5000u
#define SLOT0 0xA7000u                /* 13 slots of 4 sectors, to 0xDB000 (the panel's pair is at 0xDC000) */
#define SLOT_SECT 4u
#define SLOT_SZ (SLOT_SECT * SECT)
#define NSLOT 13u
#define NKIT 16u

enum { SK_NONE, SK_WORK, SK_PROJ };    /* a slot: a project saved */
typedef struct {
    uint32_t magic;
    uint8_t ver, kind, proj;
    uint8_t pack;                      /* the sound pack it was saved under (dsp/drum.h drum_pack_id; was spare: 0,
                                        * CLASSIC, in every save before the packs) */
    uint32_t seq, len, crc;
} st_head_t;

typedef struct {                       /* a kit: the eleven instruments' sound */
    uint8_t used, rsv[3];
    uint8_t param[NINST][NPARAM];
    uint8_t send[NINST][NSEND];
    uint8_t duck[NINST];
    int8_t semis[NINST];
    uint8_t level[NINST], pan[NINST];  /* (version 2) */
    uint8_t in_vel[NINST];             /* (version 3) */
    /* (the flash keeps the above as it is, KIT_STORED bytes a kit (rsv[0]: the pack it was saved under); the
     * slots' instruments after all of them: what is below) */
    uint8_t types[NINST];              /* its slots' instruments (dsp/drum.h drum_type) */
    keep_t keep[NKEEP];                /* the ones ALGORITHM kept aside, with their knobs (drum_keep) */
} kit_t;
#define KIT_STORED __builtin_offsetof(kit_t, types)
#define PK_TAG0 'P'                    /* the stash's mark after a project or the kits (0.42.1: other packs' knobs */
#define PK_TAG1 'K'                    /* for the slots whose engine differed; read, never written now) */
#define TY_TAG0 'T'                    /* the instruments' mark after a project or the kits: an older firmware */
#define TY_TAG1 'Y'                    /* reads to its own end and never sees it */
#define OSEND 3u                       /* the sends before version 6 (no DRIVE) */
typedef struct {                       /* a kit as versions 3..5 kept it */
    uint8_t used, rsv[3];
    uint8_t param[NINST][NPARAM];
    uint8_t send[NINST][OSEND];
    uint8_t duck[NINST];
    int8_t semis[NINST];
    uint8_t level[NINST], pan[NINST];
    uint8_t in_vel[NINST];
} kit5_t;
typedef struct {                       /* a kit as version 2 kept it */
    uint8_t used, rsv[3];
    uint8_t param[NINST][NPARAM];
    uint8_t send[NINST][OSEND];
    uint8_t duck[NINST];
    int8_t semis[NINST];
    uint8_t level[NINST], pan[NINST];
} kit2_t;
typedef struct {                       /* a kit as version 1 kept it */
    uint8_t used, rsv[3];
    uint8_t param[NINST][NPARAM];
    uint8_t send[NINST][OSEND];
    uint8_t duck[NINST];
    int8_t semis[NINST];
} kit1_t;

/* version 1's VEL (where CHORUS is now) as a MIX level, the chorus off: an old project sounds as it did */
static void from_v1(uint8_t (*param)[NPARAM], uint8_t *level, uint8_t *pan)
{
    uint32_t i, v;
    for (i = 0; i < NINST; i++) {
        v = (uint32_t)param[i][P_CHORUS] * 100u / drum_def_vel[i];
        level[i] = (uint8_t)(v > 127u ? 127u : v);
        pan[i] = 64;
        param[i][P_CHORUS] = 0;
    }
}

/* versions 1..3's BASS: WAVE CUTOFF RESO ENVMOD | DECAY ACCENT SLIDE ATTACK | DRIVE CRUSH SUB CHORUS. Its parameter
 * p where it is now (B_*), or 0xFF: gone (ENV MOD, CRUSH) */
static const uint8_t BASS_V3[NPARAM] = {B_WAVE, B_CUTOFF, B_RESO, 0xFFu, B_DECAY, B_ACCENT, B_SLIDE, B_ATTACK,
                                        B_DRIVE, 0xFFu, B_SUB, B_CHORUS};

static void bass_v4(uint8_t *param)    /* a kit's BASS row, made over: an old one sounds near as it did */
{
    uint8_t o[NPARAM];
    uint32_t p;
    memcpy(o, param, NPARAM);
    for (p = 0; p < NPARAM; p++)
        if (BASS_V3[p] != 0xFFu)
            param[BASS_V3[p]] = o[p];
    param[B_ATTACK] = (uint8_t)(o[7] / 5u);   /* (ATTACK was up to 50 ms, now up to 1.5 s) */
    param[B_SUSTAIN] = 0;                      /* (no sustain then: the note decayed, held or not) */
    param[B_RELEASE] = o[4];                   /* (the release as long as the decay: it went on decaying) */
}

static uint8_t blob[BLOB_MAX] __attribute__((section(".pool")));
static kit_t kits[NKIT];
static st_head_t slot_head[NSLOT];
static uint32_t work_seq, work_crc, kits_seq, work_writes;   /* (work_writes: the saves since boot, for the tests) */
static uint8_t proj_id;                /* the project being worked on */


static uint32_t crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8u; k++)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

static int st_read_head(uint32_t at, st_head_t *h)
{
    const uint8_t *p = plat_data(at);
    if (!p)
        return 0;
    memcpy(h, p, sizeof *h);
    if (h->magic != OP_MAGIC || h->ver < 1u || h->ver > OP_VER || h->len > BLOB_MAX - sizeof *h)
        return 0;
    return crc32(p + sizeof *h, h->len) == h->crc;
}

static int st_write(uint32_t at, uint32_t nsect, st_head_t *h, const uint8_t *body, uint32_t len)
{
    uint32_t s, need = (len + sizeof *h + SECT - 1u) / SECT;
    if (need > nsect)
        return -1;
    h->magic = OP_MAGIC;
    h->ver = OP_VER;
    h->pack = drum_pack_id;
    h->len = len;
    h->crc = crc32(body, len);
    for (s = 0; s < need; s++)
        if (plat_data_erase(at + s * SECT))
            return -2;
    if (plat_data_write(at + sizeof *h, body, len))   /* the body first, the head last: a cut leaves no valid head */
        return -3;
    return plat_data_write(at, h, sizeof *h) ? -4 : 0;
}

/* -------------------------------------------------------------- the blob --- */
static uint32_t put(uint32_t n, const void *src, uint32_t len)
{
    if (n + len <= BLOB_MAX - sizeof(st_head_t))
        memcpy(blob + sizeof(st_head_t) + n, src, len);
    return n + len;
}

static uint32_t ser_project(void)      /* the project into blob (after the head's room): its length */
{
    uint32_t n = 0, p, s, i, r;
    uint8_t b = 0;
    n = put(n, &proj_id, 1);
    n = put(n, &song.bpm, 1);
    n = put(n, &song.swing, 1);
    n = put(n, &song.chain_len, 1);
    n = put(n, song.chain, NPAT);
    n = put(n, (const void *)drum_param, sizeof drum_param);
    n = put(n, (const void *)drum_send, sizeof drum_send);
    n = put(n, (const void *)drum_duck, sizeof drum_duck);
    n = put(n, (const void *)drum_level, sizeof drum_level);
    n = put(n, (const void *)drum_pan, sizeof drum_pan);
    n = put(n, (const void *)drum_in_vel, sizeof drum_in_vel);
    n = put(n, ui.semis, sizeof ui.semis);
    n = put(n, (const void *)glo_param, sizeof glo_param);
    n = put(n, song.lfo, sizeof song.lfo);
    for (p = 0; p < NPAT; p++) {       /* the patterns, sparse: their notes, effects and locks */
        const pattern_t *q = &song.pat[p];
        uint32_t cnt = 0, at = n;
        n = put(n, &b, 1);             /* (the count, filled in below) */
        for (s = 0; s < NSTEP; s++)
            for (i = 0; i < NINST; i++)
                if (q->n[s][i].flags & N_ON) {
                    uint8_t e[7] = {(uint8_t)s, (uint8_t)i, q->n[s][i].flags, q->n[s][i].vel, (uint8_t)q->n[s][i].pitch,
                                    (uint8_t)q->n[s][i].micro, q->n[s][i].roll};
                    n = put(n, e, 7);
                    cnt++;
                }
        b = (uint8_t)cnt;
        put(at, &b, 1);
        cnt = 0;
        at = n;
        n = put(n, &b, 1);
        for (s = 0; s < NSTEP; s++)
            for (r = 0; r < NROW; r++)
                if (q->fx[s][r].fx & 0x7Fu) {
                    uint8_t e[7] = {(uint8_t)s, (uint8_t)r, q->fx[s][r].fx, q->fx[s][r].v[0], q->fx[s][r].v[1],
                                    q->fx[s][r].v[2], q->fx[s][r].v[3]};
                    n = put(n, e, 7);
                    cnt++;
                }
        b = (uint8_t)cnt;
        put(at, &b, 1);
        n = put(n, &q->nlock, 1);
        n = put(n, q->lock, (uint32_t)q->nlock * sizeof(lock_t));
        n = put(n, &q->fx_off, 1);
        n = put(n, &q->mute, 2);
        cnt = 0;                       /* the VELOCITY screen's settings, those applied */
        at = n;
        n = put(n, &b, 1);
        for (i = 0; i < NINST; i++)
            if (q->vg[i].on) {
                const vgset_t *g = &q->vg[i];
                uint8_t e[9] = {(uint8_t)i, g->shape, g->lv[0], g->lv[1], g->lv[2], (uint8_t)g->shift, g->human,
                                (uint8_t)g->seed, (uint8_t)(g->seed >> 8)};
                n = put(n, e, 9);
                cnt++;
            }
        b = (uint8_t)cnt;
        put(at, &b, 1);
    }
    {                                  /* REC SETUP (an older firmware reads to before here) */
        static const uint8_t tag[2] = {'R', 'S'};
        uint8_t r[4];
        r[0] = song.rec_q;
        r[1] = song.rec_w;
        r[2] = song.rec_cnt;
        r[3] = song.rec_click;
        n = put(n, tag, 2);
        n = put(n, r, 4);
    }
    {                                  /* the slots' instruments, and those ALGORITHM kept aside */
        static const uint8_t tag[2] = {TY_TAG0, TY_TAG1};
        n = put(n, tag, 2);
        n = put(n, drum_type, sizeof drum_type);
        n = put(n, drum_keep, sizeof drum_keep);
    }
    {                                  /* the LFOs' ways (0.42.7) */
        static const uint8_t tag[2] = {'L', 'D'};
        n = put(n, tag, 2);
        n = put(n, song.lfo_dir, sizeof song.lfo_dir);
    }
    {                                  /* the Performance FX set its steps are of (0.43: 2, 0.44: 3, 0.45: 4, 0.46: 5) */
        static const uint8_t tag[3] = {'F', 'X', 5};
        n = put(n, tag, 3);
    }
    return n;
}

/* a project from before 0.43: its recorded Performance FX to the nearest of the new sixteen. LO-RATE, CRUSH: LO-FI;
 * LP / HP SWEEP: SWEEP (its LP and HP way); REPEAT 8: STUTTER (1/8); FEEDBACK: ECHO; THROW and ROLL's ECHO: CHAOS's
 * ECHO, WARBLE: COLOR's TAPE, where that row is free on the step (else they go) */
static void pfx_old_set(void)
{
    uint32_t p, s;
    for (p = 0; p < NPAT; p++)
        for (s = 0; s < NSTEP; s++) {
            fxstep_t *c = &song.pat[p].fx[s][ROW_COLOR], *f = &song.pat[p].fx[s][ROW_FILTER];
            fxstep_t *r = &song.pat[p].fx[s][ROW_ROLL], *h = &song.pat[p].fx[s][ROW_CHAOS];
            uint8_t cm = c->fx & FX_MUTE, ce = c->fx & 0x7Fu, fm = f->fx & FX_MUTE, fe = f->fx & 0x7Fu;
            uint8_t rm = r->fx & FX_MUTE, re = r->fx & 0x7Fu, hm = h->fx & FX_MUTE, he = h->fx & 0x7Fu;
            static const uint8_t MID[4] = {64, 64, 64, 64};
            uint32_t j;
            /* CHAOS: SHUFFLE, FEEDBACK, TAPE STOP, WARBLE */
            if (he == 2u)
                h->fx = (uint8_t)(4u | hm);
            else if (he == 4u) {
                if (!ce) {
                    *c = *h;
                    c->fx = (uint8_t)(4u | hm);
                    ce = 4u;
                    cm = hm;
                }
                h->fx = 0;
                he = 0;
            }
            /* COLOR: LO-RATE, DRIVE, CRUSH, THROW */
            if (ce == 3u)
                c->fx = (uint8_t)(1u | cm);
            else if (ce == 4u) {
                if (!he) {
                    h->fx = (uint8_t)(4u | cm);
                    for (j = 0; j < 4u; j++)
                        h->v[j] = MID[j];
                    he = 4u;
                }
                c->fx = 0;
            }
            /* FILTER: LP, LP SWEEP, HP, HP SWEEP */
            if (fe == 2u || fe == 4u) {
                f->fx = (uint8_t)(3u | fm);
                f->v[1] = fe == 2u ? 0u : 64u;   /* (MODE: LP CLOSE, HP RISE) */
            } else if (fe == 3u)
                f->fx = (uint8_t)(2u | fm);
            /* ROLL: ROLL, ROLL 3, REPEAT 8, ECHO */
            if (re == 3u) {
                r->fx = (uint8_t)(3u | rm);   /* (0.43's STUTTER) */
                r->v[0] = 0;                     /* (1/8) */
            } else if (re == 4u) {
                if (!he) {
                    h->fx = (uint8_t)(4u | rm);
                    for (j = 0; j < 4u; j++)
                        h->v[j] = MID[j];
                }
                r->fx = 0;
            }
        }
}

/* (the numbers here are the sets' own then, not today's PK_ names) */
/* a project from 0.43 (or brought up to it): its recorded Performance FX to the 0.44 set. COLOR: TAPE to COLOR
 * (CASSETTE, its AGE the AMOUNT), ISOLATOR gone; ROLL: STUTTER to its new place, REVERSE to CHAOS where that row is
 * free on the step (else it goes); CHAOS: SHUFFLE gone */
static void pfx_43_set(void)
{
    uint32_t p, s;
    for (p = 0; p < NPAT; p++)
        for (s = 0; s < NSTEP; s++) {
            fxstep_t *c = &song.pat[p].fx[s][ROW_COLOR], *r = &song.pat[p].fx[s][ROW_ROLL];
            fxstep_t *h = &song.pat[p].fx[s][ROW_CHAOS];
            uint8_t ce = c->fx & 0x7Fu, re = r->fx & 0x7Fu, he = h->fx & 0x7Fu;
            if (ce == 3u)              /* ISOLATOR */
                c->fx = 0;
            else if (ce == 4u) {       /* TAPE */
                c->fx = (uint8_t)(3u | (c->fx & FX_MUTE));
                c->v[0] = 10;          /* (CASSETTE) */
            }
            if (he == 1u) {            /* SHUFFLE */
                h->fx = 0;
                he = 0;
            }
            if (re == 3u)              /* STUTTER */
                r->fx = (uint8_t)(4u | (r->fx & FX_MUTE));
            else if (re == 4u) {       /* REVERSE */
                if (!he) {
                    *h = *r;
                    h->fx = (uint8_t)(1u | (r->fx & FX_MUTE));
                }
                r->fx = 0;
            }
        }
}

/* a project from 0.44 (or brought up to it): to the 0.45 set, five rows. COLOR's SPRING and CHAOS's ECHO to SPACE
 * (ECHO first where both are on a step); ROLL: SOFT ROLL, ROLL, SHUFFLE, STUTTER now (ROLL 3 to ROLL) */
static void pfx_44_set(void)
{
    uint32_t p, s;
    for (p = 0; p < NPAT; p++)
        for (s = 0; s < NSTEP; s++) {
            fxstep_t *c = &song.pat[p].fx[s][ROW_COLOR], *r = &song.pat[p].fx[s][ROW_ROLL];
            fxstep_t *h = &song.pat[p].fx[s][ROW_CHAOS], *sp = &song.pat[p].fx[s][ROW_SPACE];
            uint8_t ce = c->fx & 0x7Fu, re = r->fx & 0x7Fu, he = h->fx & 0x7Fu;
            sp->fx = 0;
            if (he == 4u) {            /* ECHO */
                *sp = *h;
                sp->fx = (uint8_t)(2u | (h->fx & FX_MUTE));   /* (0.45's ECHO) */
                h->fx = 0;
            }
            if (ce == 4u) {            /* SPRING */
                if (!sp->fx) {
                    *sp = *c;
                    sp->fx = (uint8_t)(1u | (c->fx & FX_MUTE));   /* (0.45's SPRING) */
                }
                c->fx = 0;
            }
            if (re == 1u || re == 2u)  /* ROLL, ROLL 3 */
                r->fx = (uint8_t)(2u | (r->fx & FX_MUTE));    /* (0.45's ROLL) */
            else if (re == 3u)         /* SOFT ROLL */
                r->fx = (uint8_t)(1u | (r->fx & FX_MUTE));    /* (0.45's SOFT ROLL) */
        }
}

/* a project from 0.45 (or brought up to it): ROLL first, SOFT ROLL gone (to ROLL 3, the slower triplet one) */
static void pfx_45_set(void)
{
    uint32_t p, s;
    for (p = 0; p < NPAT; p++)
        for (s = 0; s < NSTEP; s++) {
            fxstep_t *r = &song.pat[p].fx[s][ROW_ROLL];
            uint8_t re = r->fx & 0x7Fu;
            if (re == 1u)              /* SOFT ROLL */
                r->fx = (uint8_t)(PK_ROLL3 | (r->fx & FX_MUTE));
            else if (re == 2u)         /* ROLL */
                r->fx = (uint8_t)(PK_ROLL | (r->fx & FX_MUTE));
        }
}

static int de_project(const uint8_t *d, uint32_t len, uint32_t ver, uint32_t pack)   /* a blob's body into the
                                        * project; pack: the sound pack it was saved under */
{
    uint32_t n = 0, p, i, cnt;
    uint16_t old_mute = 0;
    uint8_t sp[NINST], st[NINST][NPARAM];   /* (an older save's stash) */
#define GET(dst, l) do { if (n + (l) > len) return -1; memcpy((void *)(dst), d + n, (l)); n += (l); } while (0)
    seq_stop();
    drum_silence();
    seq_defaults();
    drum_set_types(drum_pack_types(pack));   /* (a save without its instruments: its pack's) */
    drum_keep_clear(drum_keep);
    memset(sp, 0xFF, sizeof sp);
    GET(&proj_id, 1);
    GET(&song.bpm, 1);
    GET(&song.swing, 1);
    GET(&song.chain_len, 1);
    GET(song.chain, NPAT);
    if (ver < 7u)                      /* (before 7: one mute for the whole song, now each pattern's) */
        GET(&old_mute, 2);
    GET(drum_param, sizeof drum_param);
    if (ver >= 6u) {
        GET(drum_send, sizeof drum_send);
    } else {                           /* (before 6: three sends, no DRIVE) */
        uint8_t o[NINST][OSEND];
        GET(o, sizeof o);
        for (i = 0; i < NINST; i++) {
            memcpy((void *)drum_send[i], o[i], OSEND);
            drum_send[i][S_DRIVE] = 0;
        }
    }
    GET(drum_duck, sizeof drum_duck);
    if (ver < 4u)
        bass_v4((uint8_t *)drum_param[I_BASS]);
    if (ver >= 2u) {
        GET(drum_level, sizeof drum_level);
        GET(drum_pan, sizeof drum_pan);
    } else {
        from_v1((uint8_t (*)[NPARAM])drum_param, (uint8_t *)drum_level, (uint8_t *)drum_pan);
    }
    if (ver >= 3u)
        GET(drum_in_vel, sizeof drum_in_vel);
    else
        memcpy((void *)drum_in_vel, drum_def_vel, sizeof drum_in_vel);
    GET(ui.semis, sizeof ui.semis);
    GET(glo_param, ver >= 6u ? sizeof glo_param : ver >= 2u ? (uint32_t)NGLO_V5 * 4u : (uint32_t)G_MIX * 4u);
    if (ver < 6u) {                    /* (version 1: no MIX page; before 6: no DRIVE page) */
        static const uint8_t DRV[4] = {70, 70, 0, 70};
        memcpy((void *)glo_param[G_DRIVE], DRV, 4);
    }
    GET(song.lfo, sizeof song.lfo);
    for (p = 0; p < NPAT; p++) {
        pattern_t *q = &song.pat[p];
        uint8_t c, e[7];
        GET(&c, 1);
        for (cnt = 0; cnt < c; cnt++) {
            GET(e, 7);
            if (e[0] < NSTEP && e[1] < NINST) {
                step_t *s = &q->n[e[0]][e[1]];
                s->flags = (uint8_t)(e[2] & (N_ON | N_TIE));   /* (a step mute of earlier versions dropped) */
                s->vel = e[3];
                s->pitch = (int8_t)e[4];
                s->micro = ver >= 5u ? (int8_t)e[5] : (int8_t)((int32_t)(int8_t)e[5] * 100 / 24);   /* (24ths before) */
                s->roll = e[6];
            }
        }
        GET(&c, 1);
        for (cnt = 0; cnt < c; cnt++) {
            GET(e, 7);
            if (e[0] < NSTEP && e[1] < NROW) {   /* (muted ones kept, silent: 0.46, as they were silent before) */
                fxstep_t *f = &q->fx[e[0]][e[1]];
                f->fx = e[2];
                for (i = 0; i < 4u; i++)
                    f->v[i] = e[3 + i];
            }
        }
        GET(&q->nlock, 1);
        if (q->nlock > NLOCK)
            return -1;
        GET(q->lock, (uint32_t)q->nlock * sizeof(lock_t));
        q->mute = old_mute;
        if (ver >= 4u) {
            GET(&q->fx_off, 1);
        } else {                       /* BASS's locks where its parameters are now; ENV MOD's, CRUSH's dropped */
            uint32_t j, w = 0;
            for (j = 0; j < q->nlock; j++) {
                lock_t l = q->lock[j];
                if (l.inst == I_BASS && l.param < NPARAM) {
                    if (BASS_V3[l.param] == 0xFFu)
                        continue;
                    l.param = BASS_V3[l.param];
                }
                q->lock[w++] = l;
            }
            q->nlock = (uint8_t)w;
        }
        if (ver >= 7u)
            GET(&q->mute, 2);
        if (ver >= 8u) {
            GET(&c, 1);
            for (cnt = 0; cnt < c; cnt++) {
                uint8_t g[9];
                GET(g, 9);
                if (g[0] < NINST) {
                    vgset_t *v = &q->vg[g[0]];
                    v->on = 1;
                    v->shape = g[1];
                    v->lv[0] = g[2];
                    v->lv[1] = g[3];
                    v->lv[2] = g[4];
                    v->shift = (int8_t)g[5];
                    v->human = g[6];
                    v->seed = (uint16_t)(g[7] | g[8] << 8);
                }
            }
        }
    }
    if (n + 2u + sizeof sp + sizeof st <= len && d[n] == PK_TAG0 && d[n + 1u] == PK_TAG1) {
        n += 2u;
        GET(sp, sizeof sp);
        GET(st, sizeof st);
    }
    if (n + 6u <= len && d[n] == 'R' && d[n + 1u] == 'S') {   /* REC SETUP (else seq_defaults': 100 %, 0, OFF, 60 %) */
        uint8_t r[4];
        n += 2u;
        GET(r, 4);
        song.rec_q = (uint8_t)(r[0] > 100u ? 100u : r[0]);
        song.rec_w = (uint8_t)(r[1] > 50u ? 50u : r[1]);
        song.rec_cnt = (uint8_t)(r[2] > 2u ? 2u : r[2]);
        song.rec_click = (uint8_t)(r[3] > 101u ? 101u : r[3]);
    }
    if (n + 2u + NINST + sizeof drum_keep <= len && d[n] == TY_TAG0 && d[n + 1u] == TY_TAG1) {
        uint8_t t[NINST];
        n += 2u;
        GET(t, sizeof t);
        drum_set_types(t);
        GET(drum_keep, sizeof drum_keep);
    } else {                           /* (0.42.1's: the stash kept aside) */
        drum_old_stash(drum_type, sp, (const uint8_t (*)[NPARAM])st, drum_keep);
    }
    if (n + 2u + sizeof song.lfo_dir <= len && d[n] == 'L' && d[n + 1u] == 'D') {   /* (else seq_defaults': both) */
        n += 2u;
        GET(song.lfo_dir, sizeof song.lfo_dir);
    }
    {
        uint32_t set = n + 3u <= len && d[n] == 'F' && d[n + 1u] == 'X' ? d[n + 2u] : 1u;
        if (set < 2u)
            pfx_old_set();             /* (before 0.43: its recorded effects to the 0.43 set's nearest) */
        if (set < 3u)
            pfx_43_set();              /* (before 0.44: on to the 0.44 set) */
        if (set < 4u)
            pfx_44_set();              /* (before 0.45: five rows) */
        if (set < 5u)
            pfx_45_set();              /* (before 0.46: ROLL, ROLL 3) */
    }
#undef GET
    if (ver < 4u)                      /* ... and its LFOs */
        for (i = 0; i < NLFO; i++)
            if (song.lfo[i].on && song.lfo[i].inst == I_BASS && song.lfo[i].param < NPARAM) {
                if (BASS_V3[song.lfo[i].param] == 0xFFu)
                    song.lfo[i].on = 0;
                else
                    song.lfo[i].param = BASS_V3[song.lfo[i].param];
            }
    if (song.chain_len < 1u || song.chain_len > NPAT || song.bpm < 30u || song.bpm > 250u)
        return -1;
    play.pat = song.chain[0];
    seq_edit = -1;
    return 0;
}

/* ------------------------------------------------------------ the work --- */
static void st_load_work(void)
{
    st_head_t a, b;
    int va = st_read_head(WORK_A, &a), vb = st_read_head(WORK_B, &b);
    uint32_t at;
    if (!va && !vb)
        return;
    at = va && (!vb || a.seq >= b.seq) ? WORK_A : WORK_B;
    {
        st_head_t *h = at == WORK_A ? &a : &b;
        if (de_project(plat_data(at) + sizeof *h, h->len, h->ver, h->pack) == 0) {
            work_seq = h->seq;
            work_crc = h->crc;
        } else {                       /* a bad one: start afresh */
            drum_defaults();
            seq_defaults();
            fx_defaults();
        }
    }
}

static void st_save_work(int force)
{
    uint32_t len = ser_project(), crc;
    st_head_t h;
    if (len > BLOB_MAX - sizeof h)
        return;
    crc = crc32(blob + sizeof h, len);
    if (crc == work_crc && !force)
        return;
    memset(&h, 0, sizeof h);
    h.kind = SK_WORK;
    h.proj = proj_id;
    h.seq = ++work_seq;
    work_writes++;
    if (st_write(work_seq & 1u ? WORK_B : WORK_A, 6, &h, blob + sizeof h, len) == 0)
        work_crc = crc;
}

/* ------------------------------------------------------------ the kits --- */
static void st_load_kits(void)
{
    uint32_t i0;
    st_head_t a, b;
    int va = st_read_head(KITS_A, &a), vb = st_read_head(KITS_B, &b);
    uint32_t at;
    memset(kits, 0, sizeof kits);
    for (i0 = 0; i0 < NKIT; i0++)
        drum_keep_clear(kits[i0].keep);
    if (!va && !vb)
        return;
    at = va && (!vb || a.seq >= b.seq) ? KITS_A : KITS_B;
    kits_seq = at == KITS_A ? a.seq : b.seq;
    if ((at == KITS_A ? a.ver : b.ver) >= 6u) {
        const uint8_t *base = plat_data(at) + sizeof(st_head_t);
        uint32_t len = at == KITS_A ? a.len : b.len, n = NKIT * KIT_STORED;
        for (i0 = 0; i0 < NKIT; i0++) {
            memcpy(&kits[i0], base + i0 * KIT_STORED, KIT_STORED);
            memcpy(kits[i0].types, drum_pack_types(kits[i0].rsv[0]), NINST);   /* (without theirs: the pack's) */
        }
        if (n + 2u + NKIT * (NINST + NINST * NPARAM) <= len && base[n] == PK_TAG0 && base[n + 1u] == PK_TAG1) {
            for (i0 = 0, n += 2u; i0 < NKIT; i0++) {   /* (0.42.1's stash after them) */
                drum_old_stash(kits[i0].types, base + n, (const uint8_t (*)[NPARAM])(base + n + NINST),
                               kits[i0].keep);
                n += NINST + NINST * NPARAM;
            }
        }
        if (n + 2u + NKIT * (sizeof kits[0].types + sizeof kits[0].keep) <= len &&
            base[n] == TY_TAG0 && base[n + 1u] == TY_TAG1)   /* (their instruments after them) */
            for (i0 = 0, n += 2u; i0 < NKIT; i0++) {   /* (one this firmware does not know: drum_set_types) */
                memcpy(kits[i0].types, base + n, sizeof kits[i0].types);
                n += sizeof kits[i0].types;
                memcpy(kits[i0].keep, base + n, sizeof kits[i0].keep);
                n += sizeof kits[i0].keep;
            }
    } else {                           /* versions 1..5's kits, made over field by field (three sends then) */
        uint32_t i, j, ver = at == KITS_A ? a.ver : b.ver;
        const uint8_t *base = plat_data(at) + sizeof(st_head_t);
        for (i = 0; i < NKIT; i++) {
            kit5_t o;
            memset(&o, 0, sizeof o);
            if (ver >= 3u) {
                memcpy(&o, base + i * sizeof(kit5_t), sizeof(kit5_t));
            } else if (ver == 2u) {
                memcpy(&o, base + i * sizeof(kit2_t), sizeof(kit2_t));
                memcpy(o.in_vel, drum_def_vel, sizeof o.in_vel);
            } else {
                memcpy(&o, base + i * sizeof(kit1_t), sizeof(kit1_t));
                from_v1(o.param, o.level, o.pan);
                memcpy(o.in_vel, drum_def_vel, sizeof o.in_vel);
            }
            kits[i].used = o.used;
            memcpy(kits[i].types, drum_pack_types(0), NINST);   /* (all CLASSIC's then) */
            memcpy(kits[i].param, o.param, sizeof o.param);
            for (j = 0; j < NINST; j++) {
                memcpy(kits[i].send[j], o.send[j], OSEND);
                kits[i].send[j][S_DRIVE] = 0;
            }
            memcpy(kits[i].duck, o.duck, sizeof o.duck);
            memcpy(kits[i].semis, o.semis, sizeof o.semis);
            memcpy(kits[i].level, o.level, sizeof o.level);
            memcpy(kits[i].pan, o.pan, sizeof o.pan);
            memcpy(kits[i].in_vel, o.in_vel, sizeof o.in_vel);
        }
    }
    if ((at == KITS_A ? a.ver : b.ver) < 4u) {   /* versions 1..3: BASS made over */
        uint32_t i;
        for (i = 0; i < NKIT; i++)
            if (kits[i].used)
                bass_v4(kits[i].param[I_BASS]);
    }
}

static int st_save_kits(void)          /* (through the blob: each kit as it always was, then the instruments) */
{
    static const uint8_t tag[2] = {TY_TAG0, TY_TAG1};
    st_head_t h;
    uint32_t i, n = 0;
    for (i = 0; i < NKIT; i++)
        n = put(n, &kits[i], KIT_STORED);
    n = put(n, tag, 2);
    for (i = 0; i < NKIT; i++) {
        n = put(n, kits[i].types, sizeof kits[i].types);
        n = put(n, kits[i].keep, sizeof kits[i].keep);
    }
    memset(&h, 0, sizeof h);
    h.seq = ++kits_seq;
    return st_write(kits_seq & 1u ? KITS_B : KITS_A, 2, &h, blob + sizeof h, n);
}

static void kit_from_now(kit_t *k)
{
    k->used = 1;
    memcpy(k->param, (const void *)drum_param, sizeof k->param);
    memcpy(k->send, (const void *)drum_send, sizeof k->send);
    memcpy(k->duck, (const void *)drum_duck, sizeof k->duck);
    memcpy(k->semis, ui.semis, sizeof k->semis);
    memcpy(k->level, (const void *)drum_level, sizeof k->level);
    memcpy(k->pan, (const void *)drum_pan, sizeof k->pan);
    memcpy(k->in_vel, (const void *)drum_in_vel, sizeof k->in_vel);
    k->rsv[0] = drum_pack_id;
    memcpy(k->types, drum_type, sizeof k->types);
    memcpy(k->keep, drum_keep, sizeof k->keep);
}

static void kit_to_now(const kit_t *k)
{
    drum_set_types(k->types);
    memcpy((void *)drum_param, k->param, sizeof k->param);
    memcpy((void *)drum_send, k->send, sizeof k->send);
    memcpy((void *)drum_duck, k->duck, sizeof k->duck);
    memcpy(ui.semis, k->semis, sizeof k->semis);
    memcpy((void *)drum_level, k->level, sizeof k->level);
    memcpy((void *)drum_pan, k->pan, sizeof k->pan);
    memcpy((void *)drum_in_vel, k->in_vel, sizeof k->in_vel);
    memcpy(drum_keep, k->keep, sizeof drum_keep);
}

#include "sound/kits.h"

static void kit_factory(int f, kit_t *k)   /* a factory kit (sound/kits.h, 0.54) as a library's: at the same pitch, nothing
                                        * kept aside */
{
    uint32_t i;
    memset(k, 0, sizeof *k);
    k->used = 1;
    k->rsv[0] = drum_pack_id;
    for (i = 0; i < NINST; i++) {
        const fslot_t *s = &FKIT[f].s[i];
        k->types[i] = s->type;
        memcpy(k->param[i], s->param, NPARAM);
        memcpy(k->send[i], s->send, NSEND);
        k->duck[i] = s->duck;
        k->level[i] = s->level;
        k->pan[i] = s->pan;
        k->in_vel[i] = s->in_vel;
    }
    drum_keep_clear(k->keep);
}

static int kit_count(void)             /* the library's (the factory's after them: NFKIT) */
{
    int i, n = 0;
    for (i = 0; i < (int)NKIT; i++)
        n += kits[i].used;
    return n;
}

static int kit_nth(int n)              /* the n-th kit in use (0 ..), its index; -1 none */
{
    int i;
    for (i = 0; i < (int)NKIT; i++)
        if (kits[i].used && n-- == 0)
            return i;
    return -1;
}

/* ------------------------------------------------------------ the slots --- */
static void st_scan_slots(void)
{
    uint32_t i;
    for (i = 0; i < NSLOT; i++)
        if (!st_read_head(SLOT0 + i * SLOT_SZ, &slot_head[i]) || slot_head[i].kind != SK_PROJ)
            slot_head[i].kind = SK_NONE;
}

static int slot_of(uint32_t proj)      /* the slot a project is saved in, -1 none */
{
    uint32_t i;
    for (i = 0; i < NSLOT; i++)
        if (slot_head[i].kind == SK_PROJ && slot_head[i].proj == proj)
            return (int)i;
    return -1;
}

static int st_save_slot(void)          /* the project now into its slot: 0 ok, -1 none free, -2 too big, -3 flash */
{
    int i = slot_of(proj_id);
    uint32_t len, k;
    st_head_t h;
    if (i < 0)
        for (k = 0; k < NSLOT && i < 0; k++)
            if (slot_head[k].kind == SK_NONE)
                i = (int)k;
    if (i < 0)
        return -1;
    len = ser_project();
    if (len + sizeof h > SLOT_SZ)
        return -2;
    memset(&h, 0, sizeof h);
    h.kind = SK_PROJ;
    h.proj = proj_id;
    h.seq = ++work_seq;
    if (st_write(SLOT0 + (uint32_t)i * SLOT_SZ, SLOT_SECT, &h, blob + sizeof h, len))
        return -3;
    slot_head[i] = h;
    return 0;
}

static int st_load_slot(int i)
{
    const st_head_t *h = &slot_head[i];
    if (h->kind == SK_NONE)
        return -1;
    return de_project(plat_data(SLOT0 + (uint32_t)i * SLOT_SZ) + sizeof *h, h->len, h->ver, h->pack);
}

static void st_delete_slot(int i)
{
    uint32_t s;
    for (s = 0; s < SLOT_SECT; s++)
        plat_data_erase(SLOT0 + (uint32_t)i * SLOT_SZ + s * SECT);
    slot_head[i].kind = SK_NONE;
}

static void st_init(void)
{
    st_load_kits();
    st_scan_slots();
    st_load_work();
}
