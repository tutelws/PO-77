/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* CLASSIC: PO-77's own eleven (docs/design/block-2-engines.md): the sound every version up to 0.42 had. A project
 * saved without a pack is this one's.
 *
 * A pack is its slots, in the order of drum.h's I_* (the black keys): each slot's name, its engine (the <NAME> of
 * sound/engines/'s ENGINE_<NAME>), the velocity its keys play by default, its twelve knobs' defaults. */
#define PACK_CLASSIC(S) \
    S("KICK",   MEMBRANE, 110,  40,  50,  20,   0,  55,  70,  40,  60,  64,  20,  30,   0) \
    S("808",    MEMBRANE, 110,  80,  15,  10, 127,  85,  30,  50,  40,  64,  10,  45,   0) \
    S("TOM",    MEMBRANE, 100,  60,  40,  25,  64,  50,  35,  45,  40,  64,  20,  20,  15) \
    S("CLAP",   CLAP,     105,  70,  64,  50,  50,  50,  70,  30,   0,  64,  10,  20,  30) \
    S("SNARE",  SNARE,    105,  60,  50,  75,  70,  45,  55,  40,  40,  64,  10,  25,  10) \
    S("C.HAT",  METAL,     95,  64,  50,  80,  30,  45,   0,   0, 127,  64,  10,  10,  20) \
    S("O.HAT",  METAL,     95,  64,  50,  75,  35,  60,   0,  10, 127,  64,  10,  10,  25) \
    S("CYMBAL", METAL,     90,  50,  80,  60,  50,  60,   5,  10,   0,  64,  10,  15,  40) \
    S("LO-FI",  TRASH,     95,  70,  70,  50,  60,  50,  40,  50,   0,  64,  20,  40,   0) \
    S("RISER",  RISER,    100,  50,  20,  90,  80,  64,  70,  40,   0,  64,  10,  20,  35) \
    S("BASS",   BASS,     105,  40,  60,  70,  40,   0,  60,   0,  40,  30,  40,  40,   0)
