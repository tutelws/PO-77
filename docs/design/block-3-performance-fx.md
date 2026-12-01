# FM-1 Drum Firmware spec — Block 3: Performance FX

Status: agreed 2026-11-26.

## 3.1 Controls
- While playing: hold EDIT + a white key — the effect sounds while the key is held.
- While an effect is held, the 4 right knobs set its parameters; the values are recorded onto the step with the effect.
- Quantized to the steps (as on the PO-12; 0.42.9 for what sounds): playing, an effect goes to the nearest step (0.42.11): pressed in a step's first half it is that step's and sounds at once, in its second half the next step's and sounds from its start; a tap at least a step; let go, it goes on to the end of that step. Recorded on the step it starts on. Its knobs act at once. Stopped: at once.
- Effects from different rows work together; an effect from the same row replaces the previous one.
- All effects act on the whole mix (the master). There are no per-instrument effects.

## 3.2 Recording, mute, overwrite
- EDIT + REC: effects are recorded onto the steps. Recording over a step replaces the block's effect there entirely.
- Without REC — a pure jam, nothing is saved or changed.
- Tap EDIT — the "PERFORMANCE FX SEQ" screen: the four blocks (COLOR, FILTER, ROLL, CHAOS). SELECT chooses a block; it opens (in a moment, the others closing to a lane each) into a lane for each of its four effects, by name, its steps lit where that effect is. A closed block shows its effects in one lane, each its own shade.
- One effect a block a step: recording another in the block replaces it. With REC on, a white key deletes the chosen block's effect from the step as it is let go (UNDO brings it back; quick taps that overlap each count, 0.42.3). Without REC (0.42.7), a white key opens the step's effect of the chosen block: its name and four knobs, K1–K4 change them (a stroke one UNDO); the same step or OCT+ closes it, another block too. A live effect held on this screen opens nothing over it (the header names it). A step held and EDIT tapped there, or EDIT held and a step tapped, never opens STEP EDIT and does not leave the screen (0.43); EDIT tapped alone goes back. ALGORITHM mutes the whole block in this pattern (grey; nothing of it plays), or unmutes it. The white keys' lights show the chosen block's steps.
- No per-step mute any more (0.18): a step's effect is there or deleted; a whole block is muted or not. A step muted in an earlier version is dropped when the project loads (it was silent).

## 3.3 Effects (white keys) — the 0.43 set
Taken from the PO-12, the SP-404's MFX and the MPC's pad FX: the best of each. K1 is always the main amount; at the knobs' defaults every effect is musical as it is; all are about as loud as the dry mix and start and end without a click.

| # | Row | Effect | Knobs (while held) |
|---|---|---|---|
| 1 | Colour | LO-FI | amount (sample rate and bits down together), tone (a low-pass after it) |
| 2 | Colour | DRIVE | depth, tone (as loud as it went in, a little lopsided, TONE a low-pass after it) |
| 3 | Colour | ISOLATOR | band (LOW / MID / HIGH, default LOW), depth (the middle: that band gone) — a DJ mixer's kill |
| 4 | Colour | TAPE | wow (a slow and a fast sway), age (darker, saturated, with hiss) |
| 5 | Filters | LP | cutoff, resonance |
| 6 | Filters | HP | cutoff, resonance |
| 7 | Filters | SWEEP | speed (a cycle of 2 bars … 1/8, locked to the bar), mode (LP CLOSE, LP OPEN, HP RISE, HP FALL; default LP CLOSE) |
| 8 | Filters | RESONATOR | note (C2 … C6), decay — the mix rings a tuned comb |
| 9 | Rolls | ROLL | rate (1/16–1/64), velocity ramp, pitch ramp, accel |
| 10 | Rolls | ROLL 3 | the same, in triplets |
| 11 | Rolls | STUTTER | length (1/8 … 1/64, default 1/16): catches that much from where it starts, then loops it |
| 12 | Rolls | REVERSE | length (1/16, 1/8, 1/4): what just played, backwards, again and again |
| 13 | Chaos | SHUFFLE | amount |
| 14 | Chaos | SCATTER | size (1/16, 1/32, 1/64), amount: slices swapped for others of the last beat, one in four backwards |
| 15 | Chaos | TAPE STOP | stopping time (1 bar … 1/16, in time) |
| 16 | Chaos | ECHO | time (1/32, 1/16, 1/8, 1/4; default 1/8), decay — the PO-12's delay: the moment just before it starts is repeated at once, again and again on top, each repeat quieter, darker, more driven and fewer bits; on after it is let go until it has died away |

Projects from before 0.43 load with their recorded effects moved to the nearest new one: LO-RATE and CRUSH to LO-FI, LP / HP SWEEP to SWEEP (LP CLOSE / HP RISE), REPEAT 8 to STUTTER (1/8), FEEDBACK to ECHO; THROW, ROLL's ECHO and WARBLE to CHAOS's ECHO and COLOR's TAPE where that row is free on the step. Projects saved by 0.43 carry an 'F','X',2 mark.

## 3.3b Sound
- Every effect fades in and out over ~5 ms (the last one kept to fade out with): none starts or ends with a click.
- The filters' cutoff glides (a sweep's saw jump is no click); a resonant peak is rounded, never a shriek; RESONATOR's ring is soft-clipped.
- STUTTER, REVERSE, SCATTER and ECHO fade at their slices' ends; TAPE reads its line between samples (no zipper); TAPE STOP grows duller as it slows.
- While an effect that bends time or tone is on (the filters, STUTTER, REVERSE, SCATTER, TAPE STOP, LO-FI, TAPE) the side folds to the middle.

## 3.3a In time, and swung (0.33)
- Every effect with a length or a rate follows the tempo **and the swing**: the sweep and TAPE STOP run on the song's steps (a swung step is longer or shorter, and they with it); ROLL fits its hits into the (swung) step; STUTTER, REVERSE, SCATTER and ECHO take their lengths from the tempo; the synced LFOs take their phase from the song's steps (swung too).
- The DELAY (GLO): an odd number of steps (1/16, 3/16) is swung: its first echo lands where the swing puts that step, the next on the straight two steps, and so on along the swung grid (two taps on one line; with no swing, the plain delay). 3/16 swung needs 3/8 of a beat of line: below ~121 BPM it is a plain 3/16.
- Nothing is rendered ahead: a step's effect is stored as which effect and its four knobs, and sounds at playback — change the tempo or the swing and every recorded effect follows at once.
- Left free on purpose: the tape-like wobbles (DELAY's and LO-FI's WOW), the envelopes (COMP, SIDECHAIN release), the LFOs set to a free rate.

## 3.4 Rolls (CyDrums Dash style)
- ROLL synthesizes the hits again (it does not repeat audio), so level and pitch change within the roll.
- It retriggers the instruments that hit on the current step (on an empty step, those of the last step with hits — 0.42.3: before, every instrument that had hit since the start, so a long roll rolled them all, long cymbals included).
- The ramps (velocity, pitch) are bounded (±1, ±24 semitones) and a recorded roll's start again with each pass of the pattern (0.42.3: a roll recorded on every step ran them away, pass after pass).
- Held across several steps, the ramps carry on across them.
- The roll in STEP EDIT (0–16) is the same set by hand; a roll recorded live is edited in STEP EDIT.
- STUTTER, REVERSE and SCATTER share a 0.6 s audio buffer in RAM; ECHO keeps its own copy of its moment at half the rate.
