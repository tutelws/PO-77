/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* What the themes' animations are drawn from: how loud an instrument is now (its last hit under its decay), an
 * engine's envelope, and HOME's frame of the status and the steps. Included by view/views.c. */

static float since_s(uint32_t i)        /* seconds since the instrument's last hit (9: none for long) */
{
    uint32_t now = plat_ms();
    float t;
    if (!ui.hit_ms[i])
        return 9.0f;
    t = (float)(now - ui.hit_ms[i]) * 0.001f;
    return t > 9.0f ? 9.0f : t;
}

static float env_of(float t, float tau) { return t >= 9.0f ? 0.0f : fm_expf(-t / tau); }

static float loud(uint32_t i, float tau)   /* how loud it is: its last hit's velocity under a fall of tau seconds */
{
    return ui.hit_v[i] * env_of(since_s(i), tau);
}

static float decay_s(const uint8_t *pv)  /* an engine's DECAY (every engine's 5th parameter) as seconds, roughly */
{
    return 0.06f + (float)pv[P_DECAY] * (float)pv[P_DECAY] * 0.00009f;
}

/* HOME's frame for the themes that keep it: the status at 30, the chosen instrument's steps at 190 */
static void home_chrome(void)
{
    TH_DO(status, 30);
    TH_DO(dots, 190);
}
