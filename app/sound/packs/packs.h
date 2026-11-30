/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* The sound packs: which engine plays in each of the eleven slots, and how they are set up at first. A firmware has
 * one (build.sh PO77_SOUND, the installer's choice: app/site/install_app.js); it knows every pack's slots, so a
 * project saved under another pack loads with the slots that changed engine set to this pack's defaults (store.c).
 *
 * To add a pack: a header here with its PACK_<NAME>(S) list (as classic.h), a line below (its number: the next,
 * never reused), its name in build.sh's and tools/release.py's lists, its card in app/site/install_app.js. */
#pragma once
#include "classic.h"
#include "perkons.h"

/* P(NAME, number kept in the saves, the name on the screen) */
#define SOUND_PACKS(P) \
    P(CLASSIC, 0, "CLASSIC") \
    P(PERKONS, 1, "PERKONS")
