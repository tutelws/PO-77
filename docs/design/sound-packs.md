# Sound packs

Status: 2026-12-01, branch `sound-packs`. The first pack beside CLASSIC: PERFACE, its four voices made (KICK, TOM, SNARE, the hats).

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
After a reference drum synth's four voices (the Pērkons HD-01: its one-shot pack, 804 of them, 159 measured), each in the slot it takes over; the rest stay CLASSIC's:

| reference | slot | engine | algorithms (× 3 modes) |
|---|---|---|---|
| voice 1 (bass drums) | KICK | **PF KICK** | FOLD, WAVE, RES |
| voice 2 (drums, toms, percussion) | TOM | **PF DRUM** | FOLD, WAVE, COMPLEX |
| voice 3 (snares, slaps, resonant toms) | SNARE | **PF SNARE** | SNARE, SLAP, TOM |
| voice 4 (noise, metal and sampled hats) | C.HAT, O.HAT | **PF HAT** | NOISE, METAL, BRIGHT |

808, CLAP, CYMBAL, LO-FI, RISER, BASS stay CLASSIC's. The code: `app/sound/engines/pf_*.c` (shared pieces: `pf_common.c`).

### ALGO and MODE
Each reference voice has 3 algorithms × 3 modes. Ours keep the pair in one knob, **ALGO** (K4 of the ENGINE page; nine choices, a detent each, lockable on a step like any knob). On that page the **ALGORITHM** encoder steps the algorithm (the mode kept) and **SELECT** the mode (within it); a step held: they lock it, as K4 does. Everywhere else SELECT is the velocity, as before; only on this page (of an engine with ALGO) it is the mode, and the velocity is set from any other screen (HOME, the ENV or FX page).

The ENGINE panel shows the choice in every theme (a theme piece, `algo`): the three algorithms along its top (the chosen lit: CONSTELLATION's stars on a line, LAMPLIGHT's warm word with a glow, CYBER's slanted tabs), the three modes along its bottom (stars / bulbs / segments) with the mode's name; the foot says ALGORITHM: ALGO, SELECT: MODE. K4's card shows the short name (FOLD 1 … RES 3).

### Every PF engine
- ENGINE: **TUNE** · **PARAM 1** · **PARAM 2** · **ALGO** (the reference's own controls, PARAM 1 and 2 named by the algorithm)
- ENV: **DECAY** and three of ours on top (per engine)
- FX: the basic page (FILTER · RESO · DRIVE · CHORUS)
- Velocity: level, the pitch drop's depth, the transient's level.

### What the one-shots showed, and how each engine follows
**Voice 1 → PF KICK.** The pitch falls exponentially in hertz, `f = end + (start − end)·e^(−t/τ)`, from 250 … 900 Hz to 15 … 40 Hz, τ ≈ 20 ms in most (60 … 170 ms in the long, bright ones): a few big cycles, the thud. Folding gives odd harmonics only (#61, #91: H2, H4 at −40 dB, H3 −4 … −14), so our folder is symmetric; the even harmonics many show come from the analogue drive after it (our DRIVE). Some are near-pure sines (#26, #71, #181: the resonant ones), some long bright sweeps (the wavetable ones); transients none, noise, a pulse.
- TUNE (the pitch it falls to, 20 … 250 Hz) · P.ENV (up to 6 octaves over TUNE) · FOLD / SURF / FM · ALGO
- FOLD: CLEAN / NOISE / PULSE (the transient). WAVE: SOFT (sine → saw, the phase bent: 1/k² harmonics), SQUARE (sine driven: odd only), FORMANT (a band climbing); a pulse click. RES: a clean sine phase-modulated at 1.5× (FM), the index falling with the pitch; CLEAN / NOISE / PULSE.
- ENV: DECAY (30 ms … 8 s) · P.TIME (the drop's τ, 3 … 150 ms) · CURVE · CLICK.
- Defaults: 44 Hz, P.ENV 55 %, FOLD 31 %, FOLD 3 (pulse), ~0.3 s, τ 20 ms.

**Voice 2 → PF DRUM (TOM).** Three families: falling-pitch drums like the kick's (#1 … #17: 410 → 41 Hz, τ ≈ 22 ms; −20 dB at 66 … 86 ms); held, harmonic tones of three spectra (a soft saw, #49 #65 #69 #73 #77 #97: H2 −11, H3 −19, H4 −24, H5 −28 dB; odd-only, square-like, #29 #33 #57 #89 #93 #149 #153; rich, pulse-like, #25 #37 #53 #61); and complex ones, modulated by a second oscillator (amplitude pulsing at 20 … 130 Hz, sidebands ~100 Hz apart: #33 #49 #57 #77 #93 #97 #149).
- The kick's engine with TUNE 40 … 1000 Hz, its third algorithm COMPLEX: a carrier (SINE / TRI / SQUARE) frequency- and amplitude-modulated by an oscillator at MOD (PARAM 2: 1 Hz … 2 kHz: slow it pulses, fast it rings), MOD AMT on ENV's fourth knob.
- Defaults: 65 Hz, P.ENV 43 %, τ 22 ms, FOLD 1.

**Voice 3 → PF SNARE.** A resonant head (129 … 393 Hz) under noise; the noise of the band-passed ones centred near 1.2 … 1.5 kHz (spectral flatness 0.03 … 0.04); and retriggers, the "retrig modes": 2 … 3 hits 28 and 24 ms apart falling 1, 0.28, 0.17 (#101, #129); a clap's 7 … 13 ms apart, each ~0.85 of the last (#5, #13, #25, #117); and an even 23 ms rattle all through the decay (#161). Resonant toms: held tones with harmonics (#45, #61, #165).
- TUNE (the head, 80 … 800 Hz) · N.TONE or TONE (500 Hz … 10 kHz) · N.DECAY (20 ms … 1 s) · ALGO
- SNARE: the noise WHITE (high-passed) / BAND / METAL (rung by the head). SLAP: TRIPLE / CLAP / ROLL, as measured; RATE (ENV) 0.5 … 2× the spacing. TOM: a falling sine phase-modulated (FM) and a little folded (TONE); CLEAN / NOISE / PULSE.
- ENV: DECAY (the head, 30 ms … 2 s) · PITCH (its drop, up to 3 octaves) · SNAP (the noise's / transient's level) · RATE (SLAP) or P.TIME.
- Defaults: 135 Hz head, BAND noise at 2 kHz, N.DECAY ~0.13 s, SNARE 2.

**Voice 4 → PF HAT (C.HAT, O.HAT).** White-noise hats flat from 1 to 16 kHz (median ~5.3 kHz, flatness 0.3 … 0.6), some swelling in over up to ~250 ms (#91, #111, #141); a pulse stack whose harmonics are exactly a saw's (0, −6, −10, −12, −14 … dB: #6 … #126), a square's at half width (#161); long diffuse "reverb" ones (#61, #66, #76); and the sampled hats, a band from 6 to 13 kHz, median ~8.7 kHz, flatness 0.05 … 0.1 (#186 … #216).
- TUNE · TONE / COLOR / START · ATTACK (0 … 300 ms) · ALGO
- NOISE: WHITE (tilted dark → bright around TUNE, 1 … 14 kHz) / PULSE (a saw → square stack at TUNE, 100 Hz … 2 kHz) / ROOM (two wide drifting resonances). METAL: six squares in 808 / BELL / CLANG tunings through a band-pass at COLOR. BRIGHT: metal and noise over 6 kHz, AIRY / SHIMMER / RING; START skips into the hit as a sample's start point does.
- ENV: DECAY (C.HAT 20 … 600 ms, O.HAT 0.1 … 2.5 s) · HOLD · CURVE · CHOKE (C.HAT cuts O.HAT, as METAL's).
- Defaults: NOISE WHITE around 4.7 kHz.

### Checked
- Every engine's nine recorded (`app/tests/perface/pf_all.txt`) and measured as the one-shots were (envelope times, spectral centroid and flatness, the pitch track): the kick's drop (420 → 44 Hz, τ 20 ms), the tom's, the band snare (centroid ~0.6 kHz body + noise, flatness 0.04), SLAP CLAP (centroid ~4.8 kHz), BRIGHT (8 … 10 kHz) sit where the samples do.
- Not yet: heard on the FM-1, and the CPU in the emulator (the PF engines cost about what CLASSIC's do: one to six oscillators and a filter a voice).

The reference's differences not taken (yet): its VCF has BP too (ours LP / off / HP); DECAY at its top is a drone there (ours 8 s); its FX SEND and LEVEL are our sends and MIX; its hats' samples are synthesized here.
