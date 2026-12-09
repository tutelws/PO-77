# Development status and environment

Updated: 2026-11-28.

## Where we are
- Spec: blocks 0 (controls) and 3 (Performance FX) agreed; 4 (UI) a draft; block 2 (engines) — MEMBRANE agreed, the other engines a draft. Block 1 (patterns and sequencing) has not been worked through on its own; the main decisions are in block 0.
- The environment is ready: the firmware build and the emulator run in Claude's cloud sandbox (checked on Felucca).
- The code lives in this repository (github.com/tutelws/PO-77). The repository is in English throughout.
- **First full version** (2026-11-26): everything in blocks 0, 2, 3, 4 — 11 instruments, the sequencer, UNDO, Performance FX, GLO, LFO, storage, HOME themes. ~31 % CPU in the emulator on a full beat. Tests: `./build.sh --host` (app/tests/*.txt).
- Changes since: snapshots removed (13 project slots of 16 KB instead); mutes: SEQ + black key mutes the instrument, no step mute (REC is the one switch for changing steps; in SEQ mode a tap with REC puts / takes off, holding a step edits it); SEQ + white keys — always the pattern order; SEQ + SELECT — the pattern to edit; the VELOCITY screen (SEQ + EDIT); new LED levels (block 0, 0.11).

- Web installer (2026-11-29): `python3 tools/release.py X.Y && python3 tools/site.py X.Y` (since 0.15 the package in all 7 sets of themes, picked by boxes on the page) → app/build/site (fm1-base's installer with the m-bootloader option, the front page); tried locally over `python -m http.server` until GitHub Pages (the repository is private). No browser emulator in the site yet (needs Emscripten).

- On the FM-1 (2026-11-29, 0.1): runs. Seen: now and then every LED blinks at once with a crackle, also when only hammering one key. Not reproduced in the emulator; 0.2 erases flash in slices, saves only after 3 s untouched, renders aside (audio_aside) and keeps the debug stats (late halves, longest render): `tools/fm1_remote.py stats`. If late halves show, the render goes to RAM (PLAT_RAM_CODE, ~24 KB of the 32 KiB).

- Renamed OP-69 → PO-DRM → PO-77 (2026-11-29). The screen font is Rajdhani for every theme (app/fonts, `X0X_FONTSET=rajdhani` in build.sh). A cyber theme (after Cyberpunk 2077) is mocked up in design/ ("cyber-lite": less decoration).
- Themes (0.15, 2026-11-30): the screens split into app/view/ (what and where) and app/themes/ (how it looks, a file each); CONSTELLATION (the default since 0.16), LAMPLIGHT, CYBER each restyle every screen and have their own HOME stage and engine animations; the Performance FX bend HOME's picture in every theme. Build flag PO77_THEMES.

- Sound packs (0.42.1): the engines split from the core into `app/sound/` (engines, instruments, packs); the installer's Sound choice (`PO77_SOUND`) picks the kit a firmware starts with. CLASSIC is 0.42's sound, byte for byte; PERK has KICK, TOM, SNARE and the hats (PK KICK, PK TOM, PK SNARE, PK C.HAT, PK O.HAT, after a reference drum synth's four voices, from its one-shots). sound-packs.md.
- 0.42.2 (2026-12-01): every firmware has every instrument and ALGORITHM puts any in any slot (duplicates numbered; the one left kept aside with its knobs; saves keep the slots' instruments, 0.42.1's stash read); SELECT the velocity everywhere, shown in the header; an LFO on the velocity; REC held: REC SETUP (QUANTIZE, WINDOW, COUNT-IN, CLICK), the quick start, the metronome. block-0 0.5 and 0.14.
- 0.42.3 (2026-12-01): AUTOMATION (REC + PLAY records any knob of the instrument; black key + EDIT: its page, SELECT / OCT−); ROLL on an empty step rolls only the last step's instruments, its ramps bounded (a long recorded roll rolled everything, the device lagged); PERF FX SEQ deletes on overlapping taps; SEQ + white keys: the new pattern shown at once on any screen; METAL / TRASH a little lighter (same sound).
- 0.42.4 (2026-12-01): automation written on every step the play passes, a hit there or not (acts on what sounds); on LFO and AUTOMATION OCT+ brings back what OCT− deleted.
- 0.42.5 (2026-12-01): EXPORT (GLO, after SIDECHAIN): the chain played out an instrument at a time for stems, a click then a step's gap before each, in tempo. The knobs, pictures and send bars show the values as they sound (automation, LFOs). VELOCITY written out in the header. METAL / TRASH's sample loop runs from RAM (PLAT_RAM_CODE; the device showed CYMBAL taking ~60 % of the CPU: 39 % muted, 98 % playing), same sound.
- 0.42.6 (2026-12-01): HUMANIZE's OCT+ writes the screen into every hit, turned or not. The CPU: HOME, playing, shows the two heaviest instruments and the master (FX) in % of real time (drum_prof, measured per 16-sample block with plat_ticks24); MEMBRANE's sample loop (KICK, 808, TOM) also from RAM, same sound. Next, by what the device shows: the rest of the render to RAM.
- 0.42.7 (2026-12-01): the audio path out of the XIP cache's way: fx_master and fx_inst (flattened, 15 KB) and the PK engines' and CLAP's blocks (flattened) run from RAM, RAMTEXT now ~31.9 of 32 KB (no room left: the next step would be a bigger control block, CB). SIDECHAIN's bars top-down (ducking depth); the header gives the page's name room (VELOCITY, then VEL, then none); LFO way on ALGORITHM; PRESET: the working kit the middle, no stale save target (the kits-copied bug); STEP EDIT one instrument, REC off; REC's take-off on release; REC SETUP without flicker; PERF FX SEQ: REC deletes, without REC a step opens its effect; CYBER darker; the site without the sound pack choice.
- 0.42.8 (2026-12-01): CONSTELLATION's HOME has a stage of figures, as CYBER's (the kick a star bursting in rings, the 808 a halo, toms falling stars, the clap glints, the snare streaks, the hats on the kick's ring, the cymbal a comet, LO-FI squares, the riser climbing stars, the bass a wave of stars); LAMPLIGHT's figures bolder (lamps throw light, the tube lights the wall, the riser's light, the floor).
- 0.42.9 (2026-12-01): Performance FX quantized to the steps (pfx_on: the sounding one, set at a step's start; a tap a step at least); voices under -70 dB end (drum.c voice_quiet; the only change in the recorded sounds: the noise's random values at a retrigger, the cut voice's generator no longer running); black keys silent on first press off HOME.
- 0.42.10 (2026-12-01): ARP + REC step entry (the cursor, ties, the eraser) on the SEQ screen only.
- 0.42.11 (2026-12-01): Performance FX to the nearest step (first half: that step, at once; second half: the next).
- 0.42.12 (2026-12-01): EDIT tapped on STEP EDIT opens PERF FX SEQ; on PERF FX SEQ a step held + EDIT opens no STEP EDIT.
- 0.43.0 (2026-12-01): new Performance FX set (after the PO-12, SP-404 MFX, MPC pad FX): COLOR LO-FI, DRIVE, ISOLATOR, TAPE; FILTER LP, HP, SWEEP (4 modes), RESONATOR; ROLL ROLL, ROLL 3, STUTTER, REVERSE; CHAOS SHUFFLE, SCATTER, TAPE STOP, ECHO (the PO-12 delay: the last moment repeated at once, degrading). Older projects' recorded effects move to the nearest. PERF FX SEQ: EDIT with a step down never opens STEP EDIT or leaves the screen. Packed SRAM layout (29 KB free).
- 0.44.0 (2026-12-07): the Performance FX tuned against a recording of the PO-12's punch-ins: DRIVE the PO-12's (the tails hauled up into a wall); COLOR (CASSETTE, FLUTTER, TUBE, VINYL, RADIO, after the MPC Sample) in TAPE's place; SPRING (a spring tank, ringing on) in SHUFFLE's; SOFT ROLL (1/8 .. 1/16T, falling away, loose) in ISOLATOR's; REVERSE to CHAOS; the filters' resonance up (SWEEP gets RESO); ROLL from 1/32, ROLL 3 1/8T .. 1/64T; ECHO dirtier (fewer bits, a lower rate, louder as it goes) and a tap into its tail takes the tail in, a generation further gone. 0.43's projects moved over ('F','X',3). SRAM 15.6 KB free (8 KB spare kept).
- 0.45.0 (2026-12-07): the Performance FX in five rows on the keys in order — COLOR (LO-FI, DRIVE, COLOR), FILTER (LP, HP, SWEEP, RESONATOR), ROLL (SOFT ROLL, ROLL, SHUFFLE, STUTTER), CHAOS (REVERSE, SCATTER, TAPE STOP), SPACE (SPRING, ECHO) on the last two keys; ROLL 3 gone; SHUFFLE (SCRAMBLE, BACKWARDS, HALF, DOUBLE, STUMBLE: the beat rearranged for fills) in its place; PERF FX SEQ shows five blocks. 0.44's projects moved over ('F','X',4). SRAM 12 KB free (8 KB spare kept).
- 0.46.0 (2026-12-07): ROLL row ROLL, ROLL 3 (triplets, slower: 1/8T, 1/16T, 1/32T), SHUFFLE, STUTTER (SOFT ROLL gone); ECHO heard only while held (cut when let go, as the PO-12's; its tail runs on unheard for the next tap); HOME: SPRING sways as COLOR and smears, ECHO a hot degrading trail; PERF FX SEQ: REC + a step mutes its effect (kept, an outline; again: back), a white key held without REC opens DEFAULT PUNCH-IN FX SETTINGS of that key's effect (kept on the device); a knob card's long word in the small font; COLOR's CASSETTE shown as TAPE, SHUFFLE's SCRAMBLE / BACKWARDS as RANDOM / BACK. ('F','X',5)
- 0.46.1 (2026-12-07): COLOR much stronger: deeper wow and flutter, TAPE darker and saturated with louder hiss, TUBE driven harder, VINYL thinner with more crackle; its AMOUNT starts at 70 %.
- 0.46.2 (2026-12-07): the effects sounding as a band over the header in every theme ("LP + ROLL"), a second line over the screen when they run over.
- 0.46.3 (2026-12-07): SPACE (SPRING, ECHO) not quantized: on as pressed, off as let go; with REC, a SPACE effect played again mutes the SPACE effects on the rest of that pass (test space_rec).
- 0.47.0 (2026-12-07): MIDI in (block 0, 0.16): a clock on any port followed with no menu (Start, Stop, Continue from the Song Position, its tempo from the stamped times, the phase kept by a nudge of the tempo; gone: on at its tempo), notes played (General MIDI drums onto the slots, C4 up the bass, ARP: the chosen instrument), recorded with REC; both on one cable. seq_tempo() (inline: the RAM code) everywhere song.bpm was; test midi_in. SRAM 11 KB free.
- 0.47.1 (2026-12-07): DRIVE: K1 GAIN heard all the way (the output kept level as it grows), a third softer at the middle, K3 LEVEL (−12 … +12 dB).
- 0.47.2 (2026-12-07): the effects' band over the header only on HOME, SEQ and PERF FX SEQ; GLO's header without the instrument; a held punch-in let go in the first half of a step leaves that step as it was (not its first step).
- 0.47.3 (2026-12-07): DRIVE as the PO-12's, compared with the recording: done to each instrument on its own (drum.c pdrv, fed by fx_master's fx_pdrv_wet / fx_pdrv_v), its tail held up by a gain that follows it, a rounded clip; the voices no longer run into one another.
- 0.47.4 (2026-12-08): DRIVE heard: each instrument driven hard into its clip (×4 at the middle, the hits too), not only its tail hauled up; ~+4 dB louder, the peaks as without it.
- 0.48.0 (2026-12-09): EDIT + OCT− clears every effect of the pattern (any screen), OCT− held on PERF FX SEQ the chosen block; no grid of the effects while EDIT is held; ROLL, ROLL 3 and STUTTER have their rate on K4 (pfx_kmap: the stored parameters unmoved), STUTTER to 1/256 and its length turned as it loops; COLOR a third of its drive. Tests pfx_clear, pfx_k4rate.
- 0.49.0 (2026-12-09): PERF FX SEQ: a step's effect and an effect's defaults open over the bottom of the screen (pfx_panel), the blocks staying, the step or the effect's name marked; an effect held and a knob turned shows its knobs, LIVE, on any screen (the LFO page too).
- 0.49.1 (2026-12-09): CYBER the default theme and the first (HOME + SELECT, the installer, the site's front page with CYBER's pictures); the site's icon, a CYBER chip with a yellow 77.
- 0.49.2 (2026-12-09): the site is the manual (block 4, 4.4): plain sections with the screen in the chosen theme and the FM-1 drawn beside it, the controls marked; the whole site switches theme; the installer has no theme boxes (one package, every theme). ROLL's PITCH RMP card named PITCH (it ran into ACCEL).
- 0.50.0 (2026-12-09): PERF FX SEQ: the white keys play the effects without EDIT (their knobs their kept defaults, always shown while held), ALGORITHM a cursor over the steps (the step's effect under it; with REC the eraser), PRESETS mutes the group, no mute of a step alone, no long press; CYBER's status line ran over its buffer with a chain and EDIT n (a crash, cy_status); the site's screens square (240 px, 1:1) and the manual rewritten to what matters.
- The device build checked in the cloud sandbox again (2026-12-01): the toolchain's tarball unpacks to `~/.jieli/jieli-linux-toolchains-20260730.1` (link it as `~/.jieli/toolchain`); `git submodule update --init --recursive` for base/bsp.

### Decided without the user (change if wanted)
- LAMPLIGHT: abstract lamps, "cosy-strange"; projects have no names (PROJECT n); 16 kits.
- SEQ mode: a tap on an empty step puts the instrument there; a tap is under 400 ms with no knob turned; a new pattern order clears the "EDIT n" choice.
- VELOCITY: entered with SEQ + EDIT; 13 shapes; default levels 127/85/45; OCT± applies/cancels and goes back to the previous screen; the white keys do not touch steps on that screen; in STEP EDIT micro-timing is also on SELECT.

## Base — decided
- fm1-base (github.com/charlesvestal/fm1-base, MPL-2.0, submodule `base/`) on felucca-bsp: the community platform (screen, fonts, keys, LEDs with 3 levels, sound, MIDI, storage), a simulator on the computer, the build. X0X, FoMni, CTL-1 and others run on it.
- Our code is `app/` (GPL-3.0-only). Build: `./build.sh` (firmware), `./build.sh --host` (simulator + the tests in `app/tests/`).
- FM1 Open is a reference only (pinout, API).

## Build (checked)
- Toolchain: `~/.jieli/toolchain` (jieli-linux-toolchains-20260730.1; `curl -fL https://pkgman.jieliapp.com/s/linux-toolchain | tar -xJ`).
- AC79 SDK: `git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK`.
- Felucca builds in ~14 s: `AC79_SDK=~/fw-AC79_AIoT_SDK JIELI_TOOLCHAIN=~/.jieli/toolchain ./build.sh` → build/felucca.fwsc. Needs Python with Pillow + fontTools.

## Development and test loop
- The main loop runs in the cloud sandbox: build the .fwsc → a headless run in fm1-live (JIT) → a picture of the whole panel (screen + LED on-fractions) + sound.
- fm1-live is built from source (github.com/joakimeriksson/fm1-emu) with an ALSA stub: `PKG_CONFIG_PATH=<dir with alsa.pc> cargo build --release -p fm1-live` (alsa.pc → the system's libasound.so.2).
- A run: `FM1_BENCH_KEYS='2500:C4,...' fm1-live --fwsc X.fwsc --shot 4000 --midi none` → work/panel.ppm (1280×820), LED on-fractions, the sound's peak. `--record DIR` — frames every 16 ms + audio; `--lcd-only`. 4 s of emulation in ~2 s.
- Input: `T:PLAY`, `T:PLAY^` (release), `T:C4@100` (note, velocity), `T:e0:+3` (encoder), `T:pot:512` (MASTER), `T:mHEX` (MIDI); `@FILE` — a script from a file.
- fm1-emu (CLI, interpreter, ~85× slower) — for debugging only.
- The user plays and listens in fm1-live on their own computer (Windows).

## Claude's environment (cloud sandbox)
- Settings → Capabilities → Allowed websites: `pkgman.jieliapp.com`, `jl-update.oss-cn-shenzhen.aliyuncs.com`, `gitee.com`, `*.gitee.com` + the standard sites (crates.io, github.com).
- Running downloaded binaries is blocked — everything is built from source.

## Reference (from FM1 Open)
- LEDs are on/off in hardware (brightness is PWM in the scan interrupt); buttons: OCT_DOWN, OCT_UP, FX, SCL(=SEL), ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC; encoders: 0 SELECT, 1 ALGORITHM, 2–5 KNOB1–4, 6 PRESETS; MASTER is an ADC; keys 0..26 = F3..G5 (black: 1,3,5,8,10,13,15,17,20,22,25); audio 44.1 kHz, blocks of 128 frames.
