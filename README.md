# FM1 PO-77

Custom drum-machine firmware for the M-VAVE FM-1 inspired by PO-12 and Elektron: 11 synthesized instruments, a 16-step pattern sequencer with 16 pattern chains, and a Performance Mode where the effects you play are recorded onto the steps.

**Install it from the browser:** [tutelws.github.io/PO-77](https://tutelws.github.io/PO-77/) (Chrome or Edge, the FM-1 on USB).

Licence: GPL-3.0-only. Built on [fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp) (MPL-2.0).

## Status: everything in the spec is implemented (first version), tested in the simulator and the emulator

- **11 instruments** on the black keys, 7 engines: MEMBRANE (KICK / 808 / TOM), CLAP, SNARE, METAL (C.HAT / O.HAT / CYMBAL, the closed hat chokes the open one), TRASH (LO-FI), RISER, BASS. Pages **SEL / ENV / FX** on KNOB1–4; each engine has its own parameters and a drawing of its hit.
- **Sequencer**: 16 patterns × 16 steps, chains (SEQ + white keys), BPM (SELECT), swing (ALGORITHM). **REC**: white keys enter steps, black keys record live, quantized. Per-step micro-timing, rolls, pitch, velocity (STEP EDIT), parameter locks, multi-select with proportional knobs.
- **UNDO/REDO** on the octave buttons (a take = one pass of a pattern), deleting with OCT− chords, pattern copy with SEQ + OCT+, instrument mute with SEQ + black keys (several at once), hints for every button held, REC as the one switch for changing steps (in SEQ mode a tap with REC puts / takes off, holding a step edits it), SEQ + SELECT picks the pattern to edit, SAVE opens the HUMANIZE screen (accent shapes, 3 levels, RUSHING OR DRAGGING?!, RANDOM).
- **Performance FX**: EDIT + white keys, 16 effects in 4 rows, knobs while held, recorded onto steps with REC, the PERF FX SEQ screen with mutes. Rolls with velocity and pitch ramps and acceleration.
- **GLO**: DELAY, REVERB, LO-FI on sends (black keys + SELECT), COMP / DRIVE and SIDECHAIN from the kick on the master.
- **LFO**: hold LFO and turn a parameter; per instrument or per step; the LFO page (SELECT chooses, OCT− deletes).
- **Storage**: the work is saved by itself; SAVE saves the project into its slot (13 slots), SAVE held saves the kit to the library, PRESET browses kits, GLO held opens the projects. Dialogs answer on the octave buttons.
- **Themes** of the whole interface (HOME + SELECT): CONSTELLATION (the default), LAMPLIGHT and a third, each with its own HOME screen, a picture of every engine and the Performance FX bending the picture; the web installer builds in the ones ticked.
- Load in the emulator: ~31 % CPU on a full beat with reverb and delay.

## The look

CONSTELLATION, the default: black, the instruments' colours, HOME a sky where every instrument is a star and its hit a ring.

![HOME: the instruments as stars](docs/img/home.png) ![ENGINE: the kick as a planet and its rings](docs/img/engine.png) ![ENGINE: the hats as a turning figure of stars](docs/img/metal.png)

![SEQ: the step grid](docs/img/seq.png) ![VELOCITY: accent shapes](docs/img/velocity.png) ![MIX: levels and pan](docs/img/mix.png)

LAMPLIGHT: a dark room, lit only by what you play.

![LAMPLIGHT: HOME](docs/img/lamplight-home.png) ![LAMPLIGHT: ENGINE](docs/img/lamplight-engine.png)

## Building

```
git clone --recursive https://github.com/tutelws/PO-77
./build.sh            # firmware: app/build/po-77.fwsc
./build.sh --host     # simulator on the computer + tests (app/tests/*.txt)
PO77_THEMES=constellation,lamplight ./build.sh   # only these themes (unset: all)
python3 tools/release.py 0.1 && python3 tools/site.py 0.1   # the site with the web installer: app/build/site
```

Needs JieLi's Linux toolchain and three files of the JieLi AC79 SDK: see [base/README.md](base/README.md) and the [development status](docs/design/status-dev-setup.md). To try it as hardware, use the [fm1-live](https://github.com/joakimeriksson/fm1-emu) emulator: `fm1-live --fwsc app/build/po-77.fwsc`.

## Layout

| Path | What |
|---|---|
| `app/ui.c` | the interface: keys, buttons, knobs, lights |
| `app/view/` | the screens: what is on each and where; the pieces every theme draws with; the FX on HOME's picture |
| `app/themes/` | the themes, a file each (constellation, lamplight, cyber) |
| `app/vel.c` | the HUMANIZE screen (SAVE) |
| `app/store.c` | flash: the work, kits, projects |
| `app/dsp/drum.c` | sound: 7 engines, per-instrument filter and drive, the mix |
| `app/dsp/seq.c`, `fx.c`, `lfo.c` | the sequencer, effects (GLO and Performance FX), LFOs |
| `app/tests/` | simulator scripts (presses, screenshots, sound) |
| `base/` | fm1-base (submodule) |
| `docs/design/` | the spec |

## Documentation

- [Block 0 — base, hardware, controls](docs/design/block-0-controls.md)
- [Block 2 — engines and effects](docs/design/block-2-engines.md)
- [Block 3 — Performance FX](docs/design/block-3-performance-fx.md)
- [Block 4 — UI and screens](docs/design/block-4-ui-screens.md)
- [Development status and environment](docs/design/status-dev-setup.md)
