/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PERFACE: four voices after a reference drum synth's (docs/design/sound-packs.md), each in the slot it takes
 * over: voice 1 (bass drums) KICK, voice 2 (drums, toms, percussion) TOM, voice 3 (snares, slaps, resonant toms)
 * SNARE, voice 4 (noise, metal and bright hats) C.HAT and O.HAT. 808, CLAP, CYMBAL, LO-FI, RISER, BASS stay
 * CLASSIC's. (The list's columns: classic.h; ALGO's values: algo_value, drum.h: 7 the first of the nine, 35 the
 * third, 49 the fourth.) KICK: FOLD with a pulse transient; TOM: FOLD clean; SNARE: SNARE, band noise (ALGO 21); the hats:
 * white NOISE. */
#define PACK_PERFACE(S) \
    S("KICK",   PF_KICK,  110,  40,  70,  40,  35,  52,  62,  40,  50,  64,  20,  35,   0) \
    S("808",    MEMBRANE, 110,  80,  15,  10, 127,  85,  30,  50,  40,  64,  10,  45,   0) \
    S("TOM",    PF_DRUM,  100,  19,  55,  30,   7,  48,  65,  30,  40,  64,  20,  25,  10) \
    S("CLAP",   CLAP,     105,  70,  64,  50,  50,  50,  70,  30,   0,  64,  10,  20,  30) \
    S("SNARE",  PF_SNARE, 105,  29,  59,  60,  21,  52,  35,  55,  64,  64,  10,  30,  10) \
    S("C.HAT",  PF_HAT,    95,  86,  72,   0,   7,  52,   0,  20, 127,  64,  10,  10,  20) \
    S("O.HAT",  PF_HAT,    95,  86,  72,   0,   7,  64,   0,  20, 127,  64,  10,  10,  25) \
    S("CYMBAL", METAL,     90,  50,  80,  60,  50,  60,   5,  10,   0,  64,  10,  15,  40) \
    S("LO-FI",  TRASH,     95,  70,  70,  50,  60,  50,  40,  50,   0,  64,  20,  40,   0) \
    S("RISER",  RISER,    100,  50,  20,  90,  80,  64,  70,  40,   0,  64,  10,  20,  35) \
    S("BASS",   BASS,     105,  40,  60,  70,  40,   0,  60,   0,  40,  30,  40,  40,   0)
