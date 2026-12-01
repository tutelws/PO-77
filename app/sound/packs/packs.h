/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* The sound packs: the instrument (sound/types.h) each of the eleven slots starts with. A firmware has one (build.sh
 * PO77_SOUND, the installer's choice: app/site/install_app.js), and every instrument: any slot can hold any of them
 * (ALGORITHM), and a save keeps its slots' (store.c), so it opens the same under any pack. A save older than that
 * keeps only its pack: its slots get that pack's instruments.
 *
 * To add a pack: a header here with its PACK_<NAME> list (as classic.h; new instruments at the end of
 * sound/types.h), a line below (its number: the next, never reused), its name in build.sh's and tools/release.py's
 * lists, its card in app/site/install_app.js. */
#pragma once
#include "classic.h"
#include "perk.h"

/* P(NAME, number kept in the saves, the name on the screen) */
#define SOUND_PACKS(P) \
    P(CLASSIC, 0, "CLASSIC") \
    P(PERK, 1, "PERK")
