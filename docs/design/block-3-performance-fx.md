# FM-1 Drum Firmware spec — Block 3: Performance FX

Status: agreed 2026-11-26.

## 3.1 Controls
- While playing: hold EDIT + a white key — the effect sounds while the key is held.
- While an effect is held, the 4 right knobs set its parameters; the values are recorded onto the step with the effect.
- Quantized to the nearest step (as on the PO-12).
- Effects from different rows work together; an effect from the same row replaces the previous one.
- All effects act on the whole mix (the master). There are no per-instrument effects.

## 3.2 Recording, mute, overwrite
- EDIT + REC: effects are recorded onto the steps. Recording over a step replaces its effect entirely and clears its MUTE.
- Without REC — a pure jam, nothing is saved or changed.
- Tap EDIT — the "PERFORMANCE FX SEQ" screen: a row of steps per effect row (COLOR, FILTER, ROLL, CHAOS). SELECT chooses the row; a white key mutes / unmutes that row's effect on the step (the other rows' stay; muted: an empty box); ALGORITHM turns the whole row off in this pattern (nothing of it plays; "OFF" under its name), or on again. The white keys' lights show the chosen row.
- No separate erase of effects: mute + overwrite.

## 3.3 Effects (white keys)
| # | Row | Effect | Knobs (while held) |
|---|---|---|---|
| 1 | Colour | LO-RATE | depth |
| 2 | Colour | DRIVE | depth, tone |
| 3 | Colour | CRUSH | depth |
| 4 | Colour | DELAY THROW | time, feedback |
| 5 | Filters | LP | cutoff, resonance |
| 6 | Filters | LP SWEEP | speed, direction |
| 7 | Filters | HP | cutoff, resonance |
| 8 | Filters | HP SWEEP | speed, direction |
| 9 | Rolls | ROLL | Rate (1/16–1/64), Velocity Ramp, Pitch Ramp, Accel |
| 10 | Rolls | ROLL TRIPLET | the same |
| 11 | Rolls | REPEAT 8 | length (audio buffer) |
| 12 | Rolls | REPEAT 6 | length (audio buffer) |
| 13 | Chaos | SHUFFLE | randomness |
| 14 | Chaos | FEEDBACK | depth, tone |
| 15 | Chaos | TAPE STOP | stopping speed |
| 16 | Chaos | WARBLE | speed, depth |

## 3.4 Rolls (CyDrums Dash style)
- ROLL synthesizes the hits again (it does not repeat audio), so level and pitch change within the roll.
- It retriggers the instruments that hit on the current step (on an empty step, the last ones that sounded).
- Held across several steps, the ramps carry on across them.
- The roll in STEP EDIT (0–16) is the same set by hand; a roll recorded live is edited in STEP EDIT.
- REPEAT 8/6 use an audio buffer in RAM (~22 KB for 1/8 at 120 BPM).
