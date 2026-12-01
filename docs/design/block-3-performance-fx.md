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
- One effect a block a step: recording another in the block replaces it. With REC on, a white key deletes the chosen block's effect from the step as it is let go (UNDO brings it back; quick taps that overlap each count, 0.42.3). Without REC (0.42.7), a white key opens the step's effect of the chosen block: its name and four knobs, K1–K4 change them (a stroke one UNDO); the same step or OCT+ closes it, another block too. A live effect held on this screen opens nothing over it (the header names it). ALGORITHM mutes the whole block in this pattern (grey; nothing of it plays), or unmutes it. The white keys' lights show the chosen block's steps.
- No per-step mute any more (0.18): a step's effect is there or deleted; a whole block is muted or not. A step muted in an earlier version is dropped when the project loads (it was silent).

## 3.3 Effects (white keys)
| # | Row | Effect | Knobs (while held) |
|---|---|---|---|
| 1 | Colour | LO-RATE | depth |
| 2 | Colour | DRIVE | depth, tone (0.42: as loud as it went in, a little lopsided, TONE a low-pass after it) |
| 3 | Colour | CRUSH | depth (11 bits down to 3) |
| 4 | Colour | DELAY THROW | time, feedback |
| 5 | Filters | LP | cutoff, resonance |
| 6 | Filters | LP SWEEP | speed (a cycle of 2 bars … 1/8), direction (CLOSE / BOTH / OPEN) — 0.42: an LFO locked to the bar, the same on every pass |
| 7 | Filters | HP | cutoff, resonance |
| 8 | Filters | HP SWEEP | as LP SWEEP |
| 9 | Rolls | ROLL | Rate (1/16–1/64), Velocity Ramp, Pitch Ramp, Accel |
| 10 | Rolls | ROLL TRIPLET | the same |
| 11 | Rolls | REPEAT 8 | length (1/8 … 1/64; audio buffer) |
| 12 | Rolls | ECHO (0.42, was REPEAT 6) | time (1/16, 1/8, 3/16, 1/4), decay — PO-12's delay of one moment: it catches that much as it is pressed and plays it again and again on top, each repeat quieter, darker and dirtier, on after it is let go until it has died away |
| 13 | Chaos | SHUFFLE | randomness |
| 14 | Chaos | FEEDBACK | depth, tone |
| 15 | Chaos | TAPE STOP | stopping time (1 bar … 1/16, in time) |
| 16 | Chaos | WARBLE | rate (a sway a 1/2 … 1/16, in time), depth |

## 3.3b Sound (0.42, after the PO-12's)
- Every effect fades in and out over ~5 ms (the last one kept to fade out with): none starts or ends with a click.
- The filters' cutoff glides (a sweep's saw jump is no click); a resonant peak is rounded, never a shriek.
- REPEAT and ECHO fade at their loop's ends; WARBLE reads its line between samples (no zipper), from what just sounded; TAPE STOP grows duller as it slows; FEEDBACK held just under self-oscillation.

## 3.3a In time, and swung (0.33)
- Every effect with a length or a rate follows the tempo **and the swing**: the sweeps, TAPE STOP and WARBLE run on the song's steps (a swung step is longer or shorter, and they with it); ROLL fits its hits into the (swung) step; REPEAT 8 / 6 are an 1/8 and a 1/8 triplet (the swing works within 1/8s, so these land on the beat anyway); the synced LFOs take their phase from the song's steps (swung too).
- The DELAY (GLO and THROW): an odd number of steps (1/16, 3/16) is swung: its first echo lands where the swing puts that step, the next on the straight two steps, and so on along the swung grid (two taps on one line; with no swing, the plain delay). 3/16 swung needs 3/8 of a beat of line: below ~121 BPM it is a plain 3/16.
- Nothing is rendered ahead: a step's effect is stored as which effect and its four knobs, and sounds at playback — change the tempo or the swing and every recorded effect follows at once.
- Left free on purpose: the tape-like wobbles (DELAY's and LO-FI's WOW), the envelopes (COMP, SIDECHAIN release), the LFOs set to a free rate.

## 3.4 Rolls (CyDrums Dash style)
- ROLL synthesizes the hits again (it does not repeat audio), so level and pitch change within the roll.
- It retriggers the instruments that hit on the current step (on an empty step, those of the last step with hits — 0.42.3: before, every instrument that had hit since the start, so a long roll rolled them all, long cymbals included).
- The ramps (velocity, pitch) are bounded (±1, ±24 semitones) and a recorded roll's start again with each pass of the pattern (0.42.3: a roll recorded on every step ran them away, pass after pass).
- Held across several steps, the ramps carry on across them.
- The roll in STEP EDIT (0–16) is the same set by hand; a roll recorded live is edited in STEP EDIT.
- REPEAT 8/6 use an audio buffer in RAM (~22 KB for 1/8 at 120 BPM).
