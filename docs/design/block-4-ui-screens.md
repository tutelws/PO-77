# FM-1 Drum Firmware spec — Block 4: UI and screens

Status: draft 2026-11-26.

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

### Two themes (easter egg)
Switched by holding HOME and turning SELECT. The choice is a device setting, not a project's. More themes can be added.

**Theme 1 — "Constellation" (TE, the default).** Playful bright shapes on black:
kick — a shock-wave ring; 808 — a vibrating wave; toms — drops; clap — flying shards; snare — a click; hats — sparks; cymbals — shimmering dust; lo-fi cymbal — a glitch; riser — a line going up; bass — a sine wave at the bottom.

**Theme 2 — "UMAMI" (after the mood of Justin Tomchuk's Interface).** A dark empty space, scan lines, light as the main instrument:
kick — a flash lighting the whole space; 808 — a trembling fading hum; toms — lamps in turn; clap/snare — a switch clicking; hats — a faulty lamp flickering; cymbals — settling dust; lo-fi cymbal — an object falling apart into pixels; riser — light approaching from the depth; bass — a swaying "floor".
When stopped the scene "falls asleep", with short cryptic phrases now and then. A deliberately low frame rate (12–15 fps) as part of the look.
We take the mood and the techniques, not the author's characters.

### Reacting to Performance FX (both themes)
CRUSH / LO-RATE — pixelation; TAPE STOP — slowing and sagging; ROLL / REPEAT — repeated frames; LP / HP — darkening, blur, outline; WARBLE — a wave; SHUFFLE — objects swap places.

## 4.3 Limits
- Sound always comes first: under load the animation lowers its frame rate.
- Only the parts of the screen that changed are redrawn.
- Target: 25–30 fps for theme 1, 12–15 fps for theme 2.

## Open
- UMAMI: how eerie (cosy-strange ↔ really unsettling).
- UMAMI: abstract objects (spheres, lamps) or "living" ones (eyes, silhouettes, creatures of simple shapes).
- Mock-ups of three HOME states per theme: a kick hit, a roll, CRUSH.
