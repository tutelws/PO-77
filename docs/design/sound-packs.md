# Sound packs

Status: 2026-12-01, branch `sound-packs`. The first pack beside CLASSIC: PERFACE, with its KICK made (voice 1).

## What a pack is
The sound is split the way the screens were split into `view/` and `themes/`:

- **The core** (`app/dsp/drum.c`): the queue of hits, a retriggered hit's fade, the instrument's chain (FILTER, RESO, DRIVE after the engine), the chorus and sends (`fx.c`), the mix, the locks and LFOs (`drum_eff`). It knows no engine.
- **Engines** (`app/sound/engines/*.c`, the contract `app/sound/engine.h`): each one a table (`engine_t`) of its knobs' names and readings (`pinfo`), the bytes made into numbers (`decode`), the hit's pitch and set-up (`freq`, `start`), the sound itself (`block`), the shape the ENV page draws (`shape`), and how the themes draw it (`look`: one of the existing pictures, `ENG_*`). An engine keeps its own numbers in its part of `ctl_t` (`ENG_CTL`).
- **Packs** (`app/sound/packs/*.h`): which engine plays in each of the eleven slots (the black keys), with the slot's name, its keys' default velocity and its twelve knobs' defaults: one line a slot.

The interface (`ui.c`, `view/`, `themes/`) only asks: a slot's name (`drum_inst_name`), its engine's name and look, whether two slots share an engine, a knob's name and reading. Nothing else changed for it.

**CLASSIC** is PO-77's eleven as they were up to 0.42. Checked: every sound the tests record is byte for byte what 0.42 made.

## One pack per firmware
`build.sh` takes `PO77_SOUND=classic|perface` (default classic). `tools/release.py X.Y` builds every pack with every set of themes (14 packages: CLASSIC with all themes keeps the plain name `po-77-X.Y.fwsc`, PERFACE's add `-perface`). The installer has a **Sound** choice (radio: one pack) above the theme boxes (any).

## Saves across packs: nothing lost
- Every save (the work, the kits, the projects) records the pack it was made under (the header's spare byte, so every save before the packs reads as CLASSIC).
- Opened under another pack, each slot whose engine differs gets this pack's defaults; its own knobs are kept aside in a **stash** saved with the project or kit. Opened again under its own pack, they come back (and the other pack's go aside in turn). Slots with the same engine in both are untouched.
- Locks and LFOs stay as they are (the packs' engines keep TUNE, DECAY and the FX page where CLASSIC has them, so most read alike).
- The stash is written after everything an older firmware reads, and the format's version is unchanged: 0.42 still opens these saves (a PERFACE KICK then reads as a MEMBRANE, and 0.42 drops the stash on its next save).
- Checked by `tools/test_packs.sh`: a project and a kit made under CLASSIC, opened under PERFACE, back under CLASSIC and PERFACE again (`app/tests/packs/`).

## Tests
`./build.sh --host` runs `app/tests/*.txt` (any pack) and `app/tests/<pack>/*.txt` (that pack's: what depends on a slot's engine). `PO77_SOUND=perface ./build.sh --host` for PERFACE's. `tools/test_packs.sh` for the saves across packs.

## PERFACE
After the Pērkons HD-01's four voices, each in the slot it takes over; the rest stay CLASSIC's:

| Pērkons | algorithms | slot | status |
|---|---|---|---|
| voice 1 | FOLD DRUM, WAVETABLE DRUM, RESONANT BASSDRUM | KICK | **PF KICK**, first version |
| voice 2 | FOLD DRUM, WAVETABLE DRUM, COMPLEX DRUM (percussion, toms) | TOM | to come |
| voice 3 | RESONANT SNARE, SLAP, RESONANT BD (tom) | SNARE | to come |
| voice 4 | NOISE HAT, (metal), SAMPLE HATS | C.HAT, O.HAT | to come |

808, CLAP, CYMBAL, LO-FI, RISER, BASS stay CLASSIC's.

### ALGO and MODE
Each Pērkons voice has 3 algorithms × 3 modes. Ours keep the pair in one knob, **ALGO** (K4 of the ENGINE page; nine choices, a detent each, lockable on a step like any knob). On that page the **ALGORITHM** encoder steps the algorithm (the mode kept) and **SELECT** the mode (within it); a step held: they lock it, as K4 does. Everywhere else SELECT is the velocity, as before; only on this page (of an engine with ALGO) it is the mode, and the velocity is set from any other screen (HOME, the ENV or FX page).

### PF KICK (KICK; `app/sound/engines/pf_kick.c`)
From 27 of the pack's 234 voice-1 one-shots (48 kHz, 24-bit), measured: the pitch falls exponentially in hertz, `f = end + (start − end)·e^(−t/τ)`, from 250 … 900 Hz to 15 … 40 Hz with τ ≈ 20 ms in most (60 … 170 ms in the long, bright ones): a few big cycles, the thud. The harmonics come from folding (H2 often −3 … −9 dB: asymmetric, even harmonics), some are near-pure sines (the resonant ones), some long bright sweeps (the wavetable ones); transients: none, noise, a pulse.

- ENGINE: **TUNE** (the pitch it falls to, 20 … 250 Hz) · **P.ENV** (PARAM 1: how far over TUNE it starts, up to 6 octaves) · **PARAM 2** (FOLD / SURF / FM, by algorithm) · **ALGO**
  - FOLD (+NZ, +PLS): a sine through a wavefolder, a little bias for the even harmonics; MODE the transient: none, noise, pulse.
  - WAVE 1 / 2 / 3: SURF sweeps the shape: 1 sine → saw (phase distortion), 2 sine → square (driven), 3 a formant climbing (windowed sync). A pulse click (CLICK).
  - RES (+NZ, +PLS): a clean sine, phase-modulated at 1.5× (FM), the index falling with the pitch; MODE the transient.
- ENV: **DECAY** (30 ms … 8 s) · **P.TIME** (the pitch drop's τ, 3 … 150 ms; 20 ms by default) · **CURVE** · **CLICK** (the transient's level). P.TIME, CURVE and CLICK are ours on top of the Pērkons's controls.
- FX: the basic page (FILTER · RESO · DRIVE · CHORUS).
- Velocity: level, the pitch drop's depth, the transient's level.
- Defaults: TUNE 44 Hz, P.ENV 55 %, FOLD 31 %, ALGO FOLD 3 (pulse), DECAY ~0.3 s, P.TIME 20 ms.

The Pērkons's own differences not taken (yet): its VCF has BP too (ours LP / off / HP); DECAY at its top is a drone there (ours 8 s); its FX SEND and LEVEL are our sends and MIX.
