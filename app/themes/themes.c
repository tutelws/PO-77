/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* The themes in this build (build.sh PO77_THEMES writes app/build/po77_themes.h; without it, all), in the order
 * HOME + SELECT goes through them. Included by view/views.c. */
#if __has_include("../build/po77_themes.h")
#include "../build/po77_themes.h"
#else
#define PO77_THEME_CYBER 1
#define PO77_THEME_CONSTELLATION 1
#define PO77_THEME_LAMPLIGHT 1
#endif

#if PO77_THEME_CONSTELLATION
#include "constellation.c"
#endif
#if PO77_THEME_LAMPLIGHT
#include "lamplight.c"
#endif
#if PO77_THEME_CYBER
#include "cyber.c"
#endif

static const theme_t *const THEMES[] = {   /* (0.49: CYBER first, the default) */
#if PO77_THEME_CYBER
    &THEME_CYBER,
#endif
#if PO77_THEME_CONSTELLATION
    &THEME_CONSTELLATION,
#endif
#if PO77_THEME_LAMPLIGHT
    &THEME_LAMPLIGHT,
#endif
};
#define NTHEMES (sizeof THEMES / sizeof THEMES[0])
_Static_assert(NTHEMES > 0, "PO77_THEMES: at least one theme");

static uint32_t theme_index(uint32_t id)
{
    uint32_t i;
    for (i = 0; i < NTHEMES; i++)
        if (THEMES[i]->id == id)
            return i;
    return 0;                          /* (a theme kept on the device that this build leaves out: the first) */
}

static void theme_use(uint32_t id)     /* the theme, and gfx.c's three greys from it */
{
    TH = THEMES[theme_index(id)];
    ui.theme = TH->id;
    pal[0] = TH->line;
    pal[1] = TH->dim;
    pal[2] = TH->gray;
}

static uint32_t theme_step(uint32_t id, int d)   /* the next (d > 0) or the one before, in this build */
{
    uint32_t i = theme_index(id);
    return THEMES[(i + (d > 0 ? 1u : NTHEMES - 1u)) % NTHEMES]->id;
}

static const char *theme_name(uint32_t id) { return THEMES[theme_index(id)]->name; }
