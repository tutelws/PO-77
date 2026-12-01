/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 tutelws */
/* PERK: four voices after a reference drum synth's (docs/design/sound-packs.md), each in the slot it takes over:
 * voice 1 (bass drums) KICK, voice 2 (drums, toms, percussion) TOM, voice 3 (snares, slaps, resonant toms) SNARE,
 * voice 4 (noise, metal and bright hats) C.HAT and O.HAT; 808, CLAP, CYMBAL, LO-FI, RISER, BASS CLASSIC's. The
 * instruments the slots start with (sound/types.h), in the order of drum.h's I_*. */
#define PACK_PERK {TY_PK_KICK, TY_808, TY_PK_TOM, TY_CLAP, TY_PK_SNARE, TY_PK_CH, TY_PK_OH, TY_CYM, TY_LOFI, TY_RISER, \
                   TY_BASS}
