/* VELOCITY: the chosen instrument's hits in one pattern get their velocity from a shape of three levels, and
 * all of them can lean ahead of the beat or behind it (RUSHING OR DRAGGING?!). Opened with SEQ + EDIT. The
 * pattern changes as the knobs turn, so it is heard at once; leaving asks to keep it, OCT+ / OCT- keep it or
 * put it back without asking. Included by ui.c (after the dialogs). */

#define NSHAPE_V 13u
static const char *const VSHAPE_NAME[NSHAPE_V] = {
    "ACCENT 4", "OFFBEAT", "BACKBEAT", "EIGHTHS", "GHOSTS", "HALF TIME", "3-3-2",
    "GALLOP", "CRESCENDO", "FADE", "SWELL", "HUMANIZE", "FLAT"};
/* a level a step: 0 low, 1 mid, 2 high */
static const char VSHAPE[NSHAPE_V][NSTEP + 1] = {
    "2010201020102010", "1020102010201020", "1000200010002000", "2020202020202020", "0000200000002000",
    "2000000010000000", "2002002020020020", "2012201220122012", "0000011111122222", "2222211111100000",
    "0011122222211100", "1211021210122101", "1111111111111111"};

static struct {
    uint8_t on, dirty, pat, inst, from;    /* open; changed; on what; the screen it was opened from */
    uint8_t shape, lv[3];                  /* the shape, the low / mid / high velocities */
    int8_t shift;                          /* % of a step: < 0 rushing, > 0 dragging */
    uint8_t human;                         /* HUMANIZE (ALGORITHM): each hit off by up to this % of a step, either way */
    uint32_t seed;                         /* (each hit's draw, kept while the screen is open: turning scales it) */
    step_t was[NSTEP];                     /* the instrument's steps as they were */
} vg = {0, 0, 0, 0, 0, 0, {45, 85, 127}, 0, 0, 0, {{0}}};

static int32_t vg_rand(uint32_t s)     /* step s's draw, -100 .. 100 */
{
    uint32_t h = (s + 1u) * 2654435761u ^ vg.seed;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return (int32_t)(h % 201u) - 100;
}

static void vg_put(void)               /* the steps as the knobs say */
{
    pattern_t *p = &song.pat[vg.pat];
    uint32_t s;
    for (s = 0; s < NSTEP; s++) {
        step_t *n = &p->n[s][vg.inst];
        *n = vg.was[s];
        if (!(n->flags & N_ON))
            continue;
        n->vel = vg.lv[VSHAPE[vg.shape][s] - '0'];
        n->micro = (int8_t)clamp(n->micro + vg.shift + vg_rand(s) * vg.human / 100, -MICRO_MAX, MICRO_MAX);   /* (around
                                        * where RUSHING / DRAGGING put it) */
    }
}

static void vg_back(void)              /* the steps as they were */
{
    uint32_t s;
    for (s = 0; s < NSTEP; s++)
        song.pat[vg.pat].n[s][vg.inst] = vg.was[s];
}

static void vg_enter(void)
{
    uint32_t s;
    vg.on = 1;
    vg.dirty = 0;
    vg.shift = 0;
    vg.human = 0;
    vg.seed = plat_ms() * 747796405u + 2891336453u;
    vg.pat = (uint8_t)seq_shown();
    vg.inst = ui.inst;
    if (ui.screen != SCR_VEL)          /* (another instrument chosen there keeps where it came from) */
        vg.from = ui.screen;
    for (s = 0; s < NSTEP; s++)
        vg.was[s] = song.pat[vg.pat].n[s][vg.inst];
    ui.screen = SCR_VEL;
    ui.redraw = 1;
}

static void vg_close(int keep)         /* kept (one UNDO takes it back) or put back */
{
    if (vg.dirty) {
        if (keep) {
            vg_back();
            undo_push(vg.pat);
            vg_put();
            app_say("VELOCITY", "APPLIED");
        } else {
            vg_back();
            app_say("VELOCITY", "AS IT WAS");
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

static void vg_algo(int32_t d)         /* ALGORITHM: HUMANIZE, 2 % a detent */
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
    dialog(DLG_VEL, "APPLY VELOCITY?", "NO: AS IT WAS", ui.screen);
    ui.screen = SCR_VEL;               /* (shown under the question) */
}

static void vg_answer(int yes, int to)
{
    vg_close(yes);
    ui.screen = (uint8_t)to;
    if (to == SCR_VEL)                 /* another instrument chosen there: its velocities */
        vg_enter();
}
