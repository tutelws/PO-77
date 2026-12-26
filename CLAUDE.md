# PO-77: notes for Claude

A drum-machine firmware for the M-VAVE FM-1 on fm1-base (submodule `base/`). Our code is `app/` (GPL-3.0-only).
The owner writes in Russian: answer in Russian; code, comments, commits and the spec in English.

## First thing in a new chat
Run `tools/cloud_setup.sh` (in the background while you read): submodules, JieLi's toolchain, the AC79 SDK, the
host build and its tests. Then:
- `./build.sh --host`: the simulator and every test in `app/tests/` (each line `ok what == n`; a failure stops it).
- `./build.sh`: the device package `app/build/po-77.fwsc` (send it to the owner). Its last lines check the RAM code
  and SRAM; the audio path's RAM code is tight, keep fx_master / fx_inst lean.
- One test: `app/build/host/po-77_host app/tests/mix.txt app/build/host` (pictures and .wav land there).

## Where things are
- `app/dsp/fx.c`: the global effects (GLO pages) and the Performance FX; `fx_master` is the master chain, the
  last thing before the output (`app/dsp/drum.c` `drum_render`: L = mid + side, R = mid - side, then MASTER).
- `app/dsp/fx.h`: `glo_param[page][knob]` (pages `G_DELAY, G_REVERB, G_LOFI, G_COMP, G_SC, G_MIX, G_DRIVE`;
  the shown order is `ORDER` in ui.c), the Performance FX rows and keys.
- `app/dsp/drum.c` + `app/sound/engines/`: the instruments; `app/sound/packs/`: the sound packs (CLASSIC, PERK);
  `app/sound/kits.h`: the factory kits (their levels: `tools/kit_levels.py --set`).
- `app/dsp/seq.c`: the sequencer; `app/dsp/lfo.c`: LFOs.
- `app/ui.c`: input (knobs: the `if (ui.screen == SCR_GLO)` block and the ones around it; buttons), the device's
  settings (`settings_save` / the load in the init: theme, OUT MONO, the effects' defaults), `app_expect` (what
  tests can `expect`; add a key there for anything new).
- `app/view/screens.c`: every screen (`draw_mix`, `draw_glo`, the header per screen); `app/view/base.c`: shared
  pieces (status line); `app/themes/*.c`: CYBER (default), CONSTELLATION, LAMPLIGHT.
- `app/store.c`: projects and kits on flash; `OP_VER` and the loaders for older versions. Changing what a project
  holds means a new version and a loader for the old one.
- Tests: `app/tests/*.txt` (`tap`, `tapkey`, `turn K1 n ms`, `wait`, `expect`, `shot x.png`, `wav` / `wavstop`).

## The spec and the log
- The spec lives twice: the claude.ai Project's docs `tz/*.md` and `docs/design/*.md` here. Change both alike.
- Every release adds a line to `docs/design/status-dev-setup.md` (and the Project's `tz/status-dev-setup.md`):
  `- X.Y.Z (date): what changed`. Commit message `X.Y.Z: ...`.
- Comments say what a thing is and since which version, in the same terse style as the code around them.
