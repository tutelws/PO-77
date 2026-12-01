/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* The instruments a slot can hold (docs/design/sound-packs.md): every pack's, in every firmware. Any slot takes any
 * of them, and the same one in several (ALGORITHM on the instrument's pages; the names then numbered: C.HAT 1,
 * C.HAT 2). A pack (sound/packs/) is only which one each slot starts with.
 *
 * T(ID, its name, its two letters (the slots' row), its engine (the <NAME> of sound/engines/'s ENGINE_<NAME>), its role, the velocity its keys play
 * by default, its twelve knobs' defaults). The order is their number, kept in the saves: never reorder, add at the
 * end. Roles: R_CH a closed hat (METAL's and PK HAT's short decay; it chokes the open ones), R_OH an open hat (long,
 * choked), R_NONE the rest (METAL's long cymbal decay). */
#define R_NONE 0
#define R_CH 1
#define R_OH 2
#define SOUND_TYPES(T) \
    T(KICK,     "KICK",     "BD", MEMBRANE, R_NONE, 110,  40,  50,  20,   0,  55,  70,  40,  60,  64,  20,  30,   0) \
    T(808,      "808",      "8B", MEMBRANE, R_NONE, 110,  80,  15,  10, 127,  85,  30,  50,  40,  64,  10,  45,   0) \
    T(TOM,      "TOM",      "7T", MEMBRANE, R_NONE, 100,  60,  40,  25,  64,  50,  35,  45,  40,  64,  20,  20,  15) \
    T(CLAP,     "CLAP",     "CP", CLAP,     R_NONE, 105,  70,  64,  50,  50,  50,  70,  30,   0,  64,  10,  20,  30) \
    T(SNARE,    "SNARE",    "SD", SNARE,    R_NONE, 105,  60,  50,  75,  70,  45,  55,  40,  40,  64,  10,  25,  10) \
    T(CH,       "C.HAT",    "CH", METAL,    R_CH,   95,  64,  50,  80,  30,  45,   0,   0, 127,  64,  10,  10,  20) \
    T(OH,       "O.HAT",    "OH", METAL,    R_OH,   95,  64,  50,  75,  35,  60,   0,  10, 127,  64,  10,  10,  25) \
    T(CYM,      "CYMBAL",   "CY", METAL,    R_NONE, 90,  50,  80,  60,  50,  60,   5,  10,   0,  64,  10,  15,  40) \
    T(LOFI,     "LO-FI",    "LF", TRASH,    R_NONE, 95,  70,  70,  50,  60,  50,  40,  50,   0,  64,  20,  40,   0) \
    T(RISER,    "RISER",    "RS", RISER,    R_NONE, 100,  50,  20,  90,  80,  64,  70,  40,   0,  64,  10,  20,  35) \
    T(BASS,     "BASS",     "BS", BASS,     R_NONE, 105,  40,  60,  70,  40,   0,  60,   0,  40,  30,  40,  40,   0) \
    T(PK_KICK,  "PK KICK",  "KD", PK_KICK,  R_NONE, 110,  40,  70,  40,  35,  52,  62,  40,  50,  64,  20,  35,   0) \
    T(PK_TOM,   "PK TOM",   "KT", PK_DRUM,  R_NONE, 100,  19,  55,  30,   7,  48,  65,  30,  40,  64,  20,  25,  10) \
    T(PK_SNARE, "PK SNARE", "KS", PK_SNARE, R_NONE, 105,  29,  59,  60,  21,  52,  35,  55,  64,  64,  10,  30,  10) \
    T(PK_CH,    "PK C.HAT", "KC", PK_HAT,   R_CH,   95,  86,  72,   0,   7,  52,   0,  20, 127,  64,  10,  10,  20) \
    T(PK_OH,    "PK O.HAT", "KO", PK_HAT,   R_OH,   95,  86,  72,   0,   7,  64,   0,  20, 127,  64,  10,  10,  25)

#define TY_ENUM(id, ...) TY_##id,
enum { SOUND_TYPES(TY_ENUM) NTYPE };
