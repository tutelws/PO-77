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
Switched by holding HOME and turning SELECT (CYBER → CONSTELLATION → LAMPLIGHT, the ones in the build). The choice is a device setting, not a project's; the default is CYBER (0.49.1; CONSTELLATION before: a device that has kept a choice keeps it). A theme is the whole interface, not only HOME: its colours, its pieces (the header, a knob's card, a step's cell, the panels, the level bars, the dialogs, the browser's rows), HOME's stage and the ENGINE page's animation of the engine (7 each).

### The instruments' codes (every theme)
On HOME (above the steps) and on a chosen step's bottom line: the eleven as BD 8B 7T  CP SD  CH OH CY  LF RS  BS, spaced as the black keys are. HOME: lit as they hit, the current one in the theme's "chosen" colour, a muted one faint. A step: those on it grey, the chosen in their colours, underlined.

### The pages' pictures (every theme, in its colours)
- **ENGINE**: the theme's animation of the engine, bent by the instrument's FX knobs (0.19): FILTER low-pass blurs and darkens it, high-pass leaves its edges; RESO rings beside what is lit; DRIVE heats and thickens it (TRASH's RING stripes it); CHORUS doubles it, two copies swaying left and right. BASS's picture is its sound: the wave the morph makes through its CUTOFF and RESO, SUB under it, DRIVE on it, CHORUS a second swaying copy.
- **ENV**: the sound's whole length across the panel: the window follows DECAY (LENGTH, the release), so the shape reads as a share of it and keeps the panel's width however short the hit; the times are on the cards and under the axis (0, half, the end). LEVEL is a filled white shape, PITCH (MEMBRANE, SNARE, TRASH; RISE for RISER) a dashed line on the same time; BASS's ADSR shows a held note and "KEY UP".
- **FX**: the chain under its knobs: FILTER + RESO the filter's response (low- / high-pass, the resonance's peak), DRIVE its curve with a wave running along it (TRASH: RING a wave times a wave), CHORUS the two voices swaying left and right of the dry one; BASS: SLIDE a glide between two notes, DRIVE, SUB the octave under.

Code: `app/view/` knows what is on each screen and where (`screens.c`) and draws with a theme's pieces (`theme.h`: `theme_t`; a piece left NULL is the plain one in `base.c`). Each theme is one file, `app/themes/NAME.c`, and knows nothing of the others. A build has the themes named in `PO77_THEMES` (build.sh; unset: all); a theme kept on the device but missing from the build falls back to the build's first.

**CYBER (after Cyberpunk 2077's interface, design/mock.py "cyber-lite").** Near black with a red cast; red text and lines, cyan for what is chosen, yellow for a hit and the running step; chamfered panels, cards with a colour tick and slanted segments, the steps as slanted memory cells, the instruments' codes lit as they hit; the header a tab ("05 SNARE", MUTED inside it), HOME titled "BREACHING BLACKWALL" at the top right of the header (0.37; small, beside the tab), whatever the instrument (when an effect sounds, its name takes that place). HOME (design/home.py) is one stage where all eleven play off one another: kick — the core and its rings, the others duck with it; 808 — a slow red swell; toms — drops falling to the floor; clap — bars across everything; snare — wires over everything; hats and cymbal — sparks riding the kick's ring; lo-fi — the frame torn (slices shifted); riser — a curtain of noise climbing from the floor; bass — an X-Y figure as the floor, opened by the kick. Sizes and brightness follow how loud each is. Engines (design/anim.py): MEMBRANE a drum head and its rings, CLAP the hands as bars, SNARE a head and its wires, METAL six spokes, TRASH a block picture breaking up, RISER a band of dots climbing, BASS the wave the morph makes with its four on a line, RESO a bar.

**CONSTELLATION (TE, the plain one; the default until 0.49.1).** Playful bright shapes on black, the instruments' colours; the steps as small stars. HOME: a sky, the instruments as stars in their groups joined into figures, rings at their hits, faint stars twinkling behind. Engines as small sky maps: MEMBRANE a planet and its rings, CLAP the hands as stars lit in turn, SNARE a star and its dust, METAL a turning hexagon of stars, TRASH stars on a coarse grid, RISER stars streaking upwards, BASS the wave the morph makes, a star riding it.

**LAMPLIGHT.** A dark room, warm light, scan lines; the steps as small lamps, a lamp at the end of each knob's bar, level bars as lamps on cords. HOME: kick — a flash lighting the room; 808 — a fainter one; toms — lamps; clap/snare — a switch, the room's frame flashing; hats — a faulty tube flickering; cymbals — settling dust; lo-fi — dust breaking into pixels; riser — light approaching from the depth; bass — a swaying floor. Stopped, the scene falls asleep, with short cryptic phrases now and then; a deliberately low frame rate (14 fps playing, 2 asleep). Engines as the room's things: MEMBRANE a swinging lamp, CLAP switches by the door, SNARE a tube catching, METAL a chandelier, TRASH an old set's snow, RISER a light coming closer, BASS its wave in warm light.

### Reacting to Performance FX (every theme)
GLO's pages (0.47.2): the header names the page alone, no instrument (number, name, velocity, MUTED).

The effects sounding (0.46.1; 0.47.2: on HOME, SEQ and PERF FX SEQ only, the other screens keep their own header), in every theme: a band over the header, over the instrument's name and all — "LP + ROLL + ECHO" — in the theme's look (CONSTELLATION green, LAMPLIGHT warm, CYBER a yellow tab); running over, the rest on a second line over what is under the header, a band of its own, drawn again over the screen each frame until they stop.

Done to HOME's finished picture a band at a time, as it is sent (no second frame): LO-FI — bigger pixels, two bits a colour; DRIVE and COLOR's TUBE — pushed into red and yellow; COLOR and SPRING — the rows swayed by a wave (SPRING smeared to the right too); LP (and SWEEP's LP modes) — darker, every other row darker still (deeper as the sweep goes); HP (and SWEEP's HP modes) — the outlines only, in the theme's "chosen" colour; RESONATOR — the picture a little bigger under itself; ECHO (0.46) — a hot trail to the left, each copy from the one before, hotter, fainter, in coarser blocks, rows jittering; a generation further gone (a tap into its tail), the copies further apart, the blocks coarser, rows dropping out; the rolls — the stage's middle band repeated above and below; STUTTER — the frame held; REVERSE and SPRING — echoes to the right; SCATTER and SHUFFLE — four columns of tiles swapped each step; TAPE STOP — sagging and darkening.

## 4.3 Limits
- Sound always comes first: under load the animation lowers its frame rate.
- Only the parts of the screen that changed are redrawn.
- Target: 25–30 fps for CYBER and CONSTELLATION, 12–15 fps for LAMPLIGHT. In the emulator CYBER's HOME keeps ~27 changes a second on a full beat.
- Cost (0.15): the three themes together ~17 KB of the 581 KB app slot; each alone 4–10 KB. RAM: none of their own (the one canvas).

## 4.4 The site (0.49.2)
- Every firmware has every theme; the installer has no choice (`tools/release.py X.Y` builds the one package; build.sh PO77_THEMES still builds fewer by hand).
- The front page is the manual, in plain words: a section a job (the panel, play, a beat step by step, live, the sound, the sends, one step, patterns, effects, the effects' steps, notes, LFO, humanize, mix, projects and kits, undo and delete, MIDI), each with the screen it happens on (the theme's picture, app/site/img/<theme>/) and the FM-1 drawn beside it (fm1-base's web/fm1panel.js) with the controls it uses lit and marked in order (1 HOLD, 2 TAP, TURN ...; po77.js data-marks). The installer only installs.
- The bar at the top switches the whole site between CYBER (the default), CONSTELLATION and LAMPLIGHT (po77.css: the theme's colours, its header — CYBER's instrument tab, CONSTELLATION's stars, LAMPLIGHT's lamp —, its corners, the pictures), kept in the browser.
- The pictures come from the host build: a script plays a beat and visits each screen once a theme (HOME + SELECT first), shots into app/site/img/<theme>/ (palette PNGs).
- The site's icon (tools/site.py icon77): "77" in Rajdhani Bold, CYBER's yellow, on a chip cut as CYBER's instrument tab (its dark cyan fill, a cyan edge).

## Open
- LAMPLIGHT: how eerie (cosy-strange ↔ really unsettling).
