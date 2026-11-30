/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PERFACE: four voices after a reference drum synth's (docs/design/sound-packs.md), each in the slot it takes over, the rest
 * CLASSIC's. Voice 1 (bass drums) is KICK. To come, each replacing its slot's engine as it is made:
 * voice 2 (drums, toms, percussion) TOM; voice 3 (snares, slaps, resonant toms) SNARE; voice 4 (noise and metal
 * hats) C.HAT and O.HAT. 808, CLAP, CYMBAL, LO-FI, RISER, BASS stay CLASSIC's.
 * (The list's columns: classic.h.) KICK's ALGO 35: FOLD with a pulse transient. */
#define PACK_PERFACE(S) \
    S("KICK",   PF_KICK,  110,  40,  70,  40,  35,  52,  62,  40,  50,  64,  20,  35,   0) \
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
