/* HUMANIZE (the screen once called VELOCITY): the chosen instrument's hits in one pattern get their velocity from a shape of three levels, and
 * all of them can lean ahead of the beat or behind it (RUSHING OR DRAGGING?!), RANDOM scattering them around it. Shown as HUMANIZE.
 * Opened with SAVE. Its settings are kept with the instrument in the pattern and shown again; a hit changed elsewhere
 * since no longer follows it (shown as a ring). Turned, it takes every hit over again by its rules, from the same
 * velocity and no OFFSET of their own, so it can always be brought back to on time. The
 * pattern changes as the knobs turn, so it is heard at once; leaving asks to keep it, OCT+ / OCT- keep it or
 * put it back without asking. Included by ui.c (after the dialogs). */

#define NSHAPE_V 13u
static const char *const VSHAPE_NAME[NSHAPE_V] = {
    "ACCENT 4", "OFFBEAT", "BACKBEAT", "EIGHTHS", "GHOSTS", "HALF TIME", "3-3-2",
    "GALLOP", "CRESCENDO", "FADE", "SWELL", "SCATTER", "FLAT"};
/* a level a step: 0 low, 1 mid, 2 high */
static const char VSHAPE[NSHAPE_V][NSTEP + 1] = {
    "2010201020102010", "1020102010201020", "1000200010002000", "2020202020202020", "0000200000002000",
    "2000000010000000", "2002002020020020", "2012201220122012", "0000011111122222", "2222211111100000",
    "0011122222211100", "1211021210122101", "1111111111111111"};

static struct {
    uint8_t on, dirty, pat, inst, from;    /* open; changed; on what; the screen it was opened from */
    uint8_t shape, lv[3];                  /* the shape, the low / mid / high velocities */
    int8_t shift;                          /* % of a step: < 0 rushing, > 0 dragging */
    uint8_t human;                         /* RANDOM (ALGORITHM): each hit off by up to this % of a step, either way */
    uint16_t seed;                         /* (each hit's draw: kept with the settings, turning scales it) */
    step_t was[NSTEP];                     /* the instrument's steps as they were (put back if not applied) */
} vg = {0, 0, 0, 0, 0, 0, {45, 85, 127}, 0, 0, 0, {{0}}};

static int32_t vg_rand(uint32_t seed, uint32_t s)   /* step s's draw, -100 .. 100 */
{
    uint32_t h = (s + 1u) * 2654435761u ^ (seed * 747796405u + 2891336453u);
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return (int32_t)(h % 201u) - 100;
}

/* what the screen adds to a hit's OFFSET. RUSHING / DRAGGING is a feel, not a shift of everything: as drummers push
 * or lay back the strong beats (the backbeat) while the small notes stay near the grid, a hit on a beat takes it
 * whole, an eighth between beats 60 %, a sixteenth 25 %. RANDOM scatters each around that */
static int32_t vg_off(int32_t shift, uint32_t human, uint32_t seed, uint32_t s)
{
    static const uint8_t W[4] = {100, 25, 60, 25};
    return shift * (int32_t)W[s & 3u] / 100 + vg_rand(seed, s) * (int32_t)human / 100;
}

static int32_t vg_micro(uint32_t s)    /* a hit's OFFSET as the screen puts it (from 0) */
{
    return clamp(vg_off(vg.shift, vg.human, vg.seed, s), -MICRO_MAX, MICRO_MAX);
}

static int vg_follows(uint32_t s)      /* the hit on step s is as the screen puts it (not changed elsewhere since) */
{
    const step_t *n = &song.pat[vg.pat].n[s][vg.inst];
    return (n->flags & N_ON) && n->vel == vg.lv[VSHAPE[vg.shape][s] - '0'] && n->micro == vg_micro(s);
}

static void vg_put(void)               /* the screen takes the hits over: every one as its rules say, as if each had the
                                        * same velocity and no OFFSET of its own */
{
    pattern_t *p = &song.pat[vg.pat];
    uint32_t s;
    for (s = 0; s < NSTEP; s++) {
        step_t *n = &p->n[s][vg.inst];
        *n = vg.was[s];
        if (!(n->flags & N_ON))
            continue;
        n->vel = vg.lv[VSHAPE[vg.shape][s] - '0'];
        n->micro = (int8_t)vg_micro(s);
    }
}

static void vg_back(void)              /* the steps as they were */
{
    uint32_t s;
    for (s = 0; s < NSTEP; s++)
        song.pat[vg.pat].n[s][vg.inst] = vg.was[s];
}

static void vg_enter(void)             /* the instrument's settings in this pattern as they were kept */
{
    pattern_t *p;
    const vgset_t *g;
    uint32_t s;
    vg.on = 1;
    vg.dirty = 0;
    vg.pat = (uint8_t)seq_shown();
    vg.inst = ui.inst;
    p = &song.pat[vg.pat];
    g = &p->vg[vg.inst];
    if (g->on) {
        vg.shape = g->shape;
        vg.lv[0] = g->lv[0];
        vg.lv[1] = g->lv[1];
        vg.lv[2] = g->lv[2];
        vg.shift = g->shift;
        vg.human = g->human;
        vg.seed = g->seed;
    } else {
        vg.shift = 0;
        vg.human = 0;
        vg.seed = (uint16_t)(plat_ms() * 40503u + 1u);
    }
    if (vg.shape >= NSHAPE_V)
        vg.shape = 0;
    if (ui.screen != SCR_VEL)          /* (another instrument chosen there keeps where it came from) */
        vg.from = ui.screen;
    for (s = 0; s < NSTEP; s++)
        vg.was[s] = p->n[s][vg.inst];
    ui.screen = SCR_VEL;
    ui.redraw = 1;
}

static void vg_close(int keep)         /* kept (one UNDO takes it back) or put back. Kept (OCT+), the screen is written
                                        * into every hit of the instrument, turned or not (0.42.6): a pattern whose
                                        * hits were set by hand, here and there, put in order at once; what is changed
                                        * in the steps after that is theirs (the last change counts) */
{
    if (vg.dirty || keep) {
        if (keep) {
            vgset_t *g;
            vg_back();
            undo_push(vg.pat);
            vg_put();
            g = &song.pat[vg.pat].vg[vg.inst];
            g->on = 1;
            g->shape = vg.shape;
            g->lv[0] = vg.lv[0];
            g->lv[1] = vg.lv[1];
            g->lv[2] = vg.lv[2];
            g->shift = vg.shift;
            g->human = vg.human;
            g->seed = vg.seed;
            app_say("HUMANIZE", "APPLIED");
        } else {
            vg_back();
            app_say("HUMANIZE", "AS IT WAS");
        }
    }
    vg.on = vg.dirty = 0;
    ui.redraw = 1;
}

static void vg_changed(void)
{
    vg.dirty = 1;
    vg_put();
    ui.redraw_page = 1;
}

static void vg_knob(uint32_t k, int32_t d)     /* K1 the shape, K2..K4 high / mid / low */
{
    if (k == 0)
        vg.shape = (uint8_t)clamp(vg.shape + d, 0, NSHAPE_V - 1);
    else
        vg.lv[3u - k] = (uint8_t)clamp(vg.lv[3u - k] + d, 1, 127);
    vg_changed();
}

static void vg_select(int32_t d)       /* SELECT: RUSHING OR DRAGGING?! */
{
    vg.shift = (int8_t)clamp(vg.shift + 4 * d, -48, 48);   /* (4 % a detent) */
    vg_changed();
}

static void vg_algo(int32_t d)         /* ALGORITHM: RANDOM, 2 % a detent */
{
    vg.human = (uint8_t)clamp(vg.human + 2 * d, 0, 48);
    vg_changed();
}

/* called at the end of input(): the screen left (or another instrument chosen) with changes: keep them? */
static void vg_follow(void)
{
    if (!vg.on || (ui.screen == SCR_VEL && ui.inst == vg.inst))
        return;
    if (!vg.dirty) {
        vg.on = 0;
        if (ui.screen == SCR_VEL)      /* another instrument: its velocities */
            vg_enter();
        return;
    }
    dialog(DLG_VEL, "APPLY HUMANIZE?", "NO: AS IT WAS", ui.screen);
    ui.screen = SCR_VEL;               /* (shown under the question) */
}

static void vg_answer(int yes, int to)
{
    vg_close(yes);
    ui.screen = (uint8_t)to;
    if (to == SCR_VEL)                 /* another instrument chosen there: its velocities */
        vg_enter();
}
