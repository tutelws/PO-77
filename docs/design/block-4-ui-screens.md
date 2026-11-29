# FM-1 Drum Firmware spec — Block 4: UI and screens

Status: draft 2026-11-26, themes 2026-11-30.

## 4.1 General style
- Menus (ENGINE, ENV, FX, LFO, STEP EDIT, GLO, the browser): the clean TE / OP-XY style — black background, few bright colours, a small neat font, lots of air.
- Each of the 4 right knobs has its own colour; its parameter is labelled on the screen in the same colour.
- A screen's title is our menu name; hints use the real button names from the case.

## 4.2 HOME
Layout, 240×240:
- Top: a thin status line — the kit's name, BPM, PAT n/N, the REC indicator.
- Centre: a full-screen animation.
- Bottom: 16 step dots with the running step.

The animation takes its data straight from the sequencer and the engines (which instrument hit, velocity, envelope) — no audio analysis. The 11 objects stand in groups of 3+2+3+2+1, like the black keys; the chosen instrument is highlighted.

### Three themes: the whole look
Switched by holding HOME and turning SELECT (CYBER → CONSTELLATION → UMAMI, the ones in the build). The choice is a device setting, not a project's; the default is CYBER. A theme is the whole interface, not only HOME: its colours, its pieces (the header, a knob's card, a step's cell, the panels, the level bars, the dialogs, the browser's rows), HOME's stage and the ENGINE / FX pages' animation of the engine (7 each). The envelope's curves are on ENV only.

Code: `app/view/` knows what is on each screen and where (`screens.c`) and draws with a theme's pieces (`theme.h`: `theme_t`; a piece left NULL is the plain one in `base.c`). Each theme is one file, `app/themes/NAME.c`, and knows nothing of the others. A build has the themes named in `PO77_THEMES` (build.sh; unset: all); a theme kept on the device but missing from the build falls back to the build's first.

**CYBER (after Cyberpunk 2077's interface, design/mock.py "cyber-lite").** Near black with a red cast; red text and lines, cyan for what is chosen, yellow for a hit and the running step; chamfered panels, cards with a colour tick and slanted segments, the steps as slanted memory cells, the instruments' codes lit as they hit; the header a tab ("05 SNARE"), HOME titled "BREACHING BLACKWALL". HOME (design/home.py) is one stage where all eleven play off one another: kick — the core and its rings, the others duck with it; 808 — a slow red swell; toms — drops falling to the floor; clap — bars across everything; snare — wires over everything; hats and cymbal — sparks riding the kick's ring; lo-fi — the frame torn (slices shifted); riser — a curtain of noise climbing from the floor; bass — an X-Y figure as the floor, opened by the kick. Sizes and brightness follow how loud each is. Engines (design/anim.py): MEMBRANE a drum head and its rings, CLAP the hands as bars, SNARE a head and its wires, METAL six spokes, TRASH a block picture breaking up, RISER a band of dots climbing, BASS the waves list + an X-Y scope + RESO.

**CONSTELLATION (TE, the plain one).** Playful bright shapes on black, the instruments' colours; the steps as small stars. HOME: a sky, the instruments as stars in their groups joined into figures, rings at their hits, faint stars twinkling behind. Engines as small sky maps: MEMBRANE a planet and its rings, CLAP the hands as stars lit in turn, SNARE a star and its dust, METAL a turning hexagon of stars, TRASH stars on a coarse grid, RISER stars streaking upwards, BASS an orbit.

**UMAMI (after the mood of Justin Tomchuk's Interface).** A dark room, warm light, scan lines; the steps as small lamps, a lamp at the end of each knob's bar, level bars as lamps on cords. HOME: kick — a flash lighting the room; 808 — a fainter one; toms — lamps; clap/snare — a switch, the room's frame flashing; hats — a faulty tube flickering; cymbals — settling dust; lo-fi — dust breaking into pixels; riser — light approaching from the depth; bass — a swaying floor. Stopped, the scene falls asleep, with short cryptic phrases now and then; a deliberately low frame rate (14 fps playing, 2 asleep). Engines as the room's things: MEMBRANE a swinging lamp, CLAP switches by the door, SNARE a tube catching, METAL a chandelier, TRASH an old set's snow, RISER a light coming closer, BASS the floorboards moving. We take the mood and the techniques, not the author's characters.

### Reacting to Performance FX (every theme)
Done to HOME's finished picture a band at a time, as it is sent (no second frame): LO-RATE — bigger pixels; CRUSH — two bits a colour; DRIVE — pushed into red and yellow; THROW — echoes to the right; LP / LP SWEEP — darker, every other row darker still (deeper as the sweep goes); HP / HP SWEEP — the outlines only, in the theme's "chosen" colour; ROLL — the stage's middle band repeated above and below; REPEAT — the frame held; SHUFFLE — four columns of tiles swapped each step; FEEDBACK — the picture a little bigger under itself; TAPE STOP — sagging and darkening; WARBLE — the rows swayed by a wave.

## 4.3 Limits
- Sound always comes first: under load the animation lowers its frame rate.
- Only the parts of the screen that changed are redrawn.
- Target: 25–30 fps for CYBER and CONSTELLATION, 12–15 fps for UMAMI. In the emulator CYBER's HOME keeps ~27 changes a second on a full beat.
- Cost (0.15): the three themes together ~17 KB of the 581 KB app slot; each alone 4–10 KB. RAM: none of their own (the one canvas).

## 4.4 Themes in the installer
The web installer has a box for each theme (app/site/install_app.js); the ones ticked are built in. `tools/release.py X.Y` builds the package in all 7 sets (po-77-X.Y.fwsc every theme, po-77-X.Y-cyber-umami.fwsc …), `tools/site.py X.Y` puts them beside it; a box changed loads that package before Install. At least one stays ticked. The package's file size is the same (the app slot); what changes is the code in it.

## Open
- UMAMI: how eerie (cosy-strange ↔ really unsettling).
