# FM-1 Drum Firmware spec — Block 3: Performance FX

Status: agreed 2026-11-26; the 0.44 set agreed 2026-12-07, its rows (0.45), the rolls, ECHO cut when let go, DEFAULT PUNCH-IN FX SETTINGS and the steps' mute (0.46) the same day.

## 3.1 Controls
- While playing: hold EDIT + a white key — the effect sounds while the key is held.
- While an effect is held, the 4 right knobs set its parameters (any of them, on any screen, the LFO page too; 0.49: turned, its four knobs show over the bottom of the screen, LIVE, for 2 s); the values are recorded onto the step with the effect (REC, playing: the step's effect replaced by it, with those values).
- Quantized to the steps (as on the PO-12; 0.42.9 for what sounds): playing, an effect goes to the nearest step (0.42.11): pressed in a step's first half it is that step's and sounds at once, in its second half the next step's and sounds from its start; a tap at least a step; let go, it goes on to the end of that step. Recorded on the step it starts on, and on each step it is held into; let go in the first half of a step it had just been written on (not its first), that step gets back what it had (0.47.2: also the first step of the next pass, the hold running over the end). Its knobs act at once. Stopped: at once. SPACE (SPRING, ECHO; 0.46.3) is not quantized: it sounds the moment it is pressed and stops the moment it is let go, as the PO-12's delay (still written on the nearest step).
- Effects from different rows work together; an effect from the same row replaces the previous one.
- All effects act on the whole mix (the master); DRIVE (0.47.3) on every instrument, each on its own, as the PO-12's.

## 3.2 Recording, mute, overwrite
- EDIT + REC: effects are recorded onto the steps. Recording over a step replaces the block's effect there entirely.
- SPACE (0.46.3): a SPACE effect played again with REC mutes the SPACE effects recorded on the rest of that pass of the pattern (kept, muted: its knobs turned under PERF FX SEQ's cursor bring one back, 0.50), so a new take is never mixed with the old one.
- Without REC — a pure jam, nothing is saved or changed.
- Tap EDIT — the "PERFORMANCE FX SEQ" screen: the five blocks (COLOR, FILTER, ROLL, CHAOS, SPACE). SELECT chooses a block; it opens (in a moment, the others closing to a lane each) into a lane for each of its effects, by name, its steps lit where that effect is. A closed block shows its effects in one lane, each its own shade.
- One effect a block a step: recording another in the block replaces it, muted or not.
- On PERF FX SEQ (0.50) the white keys are the effects, with no EDIT held: held, the key's effect plays (with REC and playing, written, as with EDIT), its four knobs show over the bottom ("DEFAULTS") and K1–K4 change them. A step's knobs are the step's and never touch these. EDIT tapped there goes back.
- **ALGORITHM — the cursor** (0.50): a frame over the steps of the open group (from where the play is, or step 1); its step's effect in the group shows over the bottom, K1–K4 change that step's knobs (a stroke one UNDO; a muted one, turned, is heard again); an empty step says so. **With REC it is the eraser**: every step it steps on loses its effect in the open group (a stroke one UNDO). SELECT changes the group, the cursor staying on its step; OCT+ puts the cursor away.
- **PRESETS — the open group muted** in this pattern (right; left: on). PRESETS does not go through the kits there. A step can no longer be muted alone (the REC + key mute of 0.46 is gone; a step muted before stays muted until its knobs are turned or the cursor erases it).
- The defaults (0.50): whatever an effect's knobs were last turned to while it was held (on any screen) is what it starts with next time; kept on the device when it is let go. 0.46's long press on a key (DEFAULT PUNCH-IN FX SETTINGS) is gone: a key held is the effect itself, with its knobs.
- An effect held, on any screen (EDIT + key) or on PERF FX SEQ: its knobs always show over the bottom while it is held (0.50; 0.49: only for 2 s after a turn).
- Clearing (0.48): EDIT + OCT− — every effect of the pattern, from any screen; on PERF FX SEQ, OCT− held (0.5 s) — the chosen block's (its mute too). Gone, not muted; UNDO brings them back. EDIT held shows no grid of the sixteen (0.48): the screen stays as it is.
- A step's effect muted (0.46; FX_MUTE, as before 0.18) or a whole block muted (PRESETS on PERF FX SEQ, 0.50; ALGORITHM before): both silent, both kept. A step muted in a version before 0.18 is kept now, muted (it was silent).

## 3.3 Effects (white keys) — the 0.46 set
Taken from the PO-12, the SP-404's MFX and the MPC Sample's pad FX: the best of each, tuned against a recording of the PO-12's punch-ins (2026-12-05). Five rows on the sixteen keys, in order: COLOR 3, FILTER 4, ROLL 4, CHAOS 3, SPACE 2 (the reverb and the echo on the last two). K1 is always the main amount; at the knobs' defaults every effect is plainly heard on any beat; they start and end without a click.

| Key | Row | Effect | Knobs (while held) |
|---|---|---|---|
| 1 | Color | LO-FI | amount (sample rate and bits down together), tone (a low-pass after it) |
| 2 | Color | DRIVE | gain (how far the quiet is hauled up, +8 … +40 dB, the middle +24, and how hard into the clip, ×1.5 … ×6.5, the middle ×4), tone (a low-pass, the middle ~6 kHz, the top open), level (out, −12 … +12 dB). The PO-12's (0.47.3): done to each instrument on its own, not to the mix, so the voices never run into one another (no mush where a hat meets the kick's tail): each one's level followed (at once up, ~40 ms down) and brought to one level, its tail held up into a wall while its hit keeps its edge, then driven hard into a clip, the hits too (0.47.4: 0.47.3's was too clean to hear) |
| 3 | Color | COLOR | mode (TAPE, FLUTTER, TUBE, VINYL, RADIO; default TAPE: a cassette), amount (default 70 %; 0.46.1: every mode plainly heard) — old gear, after the MPC Sample's COLOR. (0.48: a third of the drive it had: TAPE, FLUTTER, TUBE and RADIO color, not distort) TAPE: sways, duller, a bump in the lows, saturated, hiss; FLUTTER: a quick uneven wobble of the pitch; TUBE: lopsided warmth, fat lows; VINYL: thin lows, soft highs, crackle and pops, rumble; RADIO: a small speaker, a narrow band, driven |
| 4 | Filter | LP | cutoff, resonance (0.44: the middle already rings) |
| 5 | Filter | HP | cutoff, resonance |
| 6 | Filter | SWEEP | speed (a cycle of 2 bars … 1/8, locked to the bar), mode (LP CLOSE, LP OPEN, HP RISE, HP FALL; default LP CLOSE), resonance (the middle rings plainly) |
| 7 | Filter | RESONATOR | note (C2 … C6), decay — the mix rings a tuned comb |
| 8 | Roll | ROLL | K1 velocity ramp, K2 pitch ramp, K3 accel, K4 rate (1/32, 1/48, 1/64, 1/96, 1/128; default 1/32; 0.48: on K4, within reach while EDIT and the key are held, turned as it plays and written to the step) |
| 9 | Roll | ROLL 3 | the same in triplets, slower than ROLL: K4 rate 1/8T, 1/16T, 1/32T (default 1/16T) |
| 10 | Roll | SHUFFLE | mode (RANDOM, BACK, HALF, DOUBLE, STUMBLE; default RANDOM), amount (the chance a step is moved; default nearly every one) — the beat itself rearranged, for fills: each step plays another step's hits (on the beat, their micro-timing dropped). RANDOM: any step of the pattern that has hits; BACK: the bar from its end; HALF: half time from where it was pressed; DOUBLE: twice as fast from there; STUMBLE: a step early, late or again |
| 11 | Roll | STUTTER | K4 length (1/8 … 1/256, default 1/16; 0.48: on K4, down to 1/256, and turned while it loops: the loop from the same start, that long): catches that much from where it starts, then loops it |
| 12 | Chaos | REVERSE | length (1/16, 1/8, 1/4): what just played, backwards, again and again |
| 13 | Chaos | SCATTER | size (1/16, 1/32, 1/64), amount: slices swapped for others of the last beat, one in four backwards |
| 14 | Chaos | TAPE STOP | stopping time (1 bar … 1/16, in time) |
| 15 | Space | SPRING | amount, decay — a spring tank (two springs, crossed; the chirp of a spring: the highs back first, the lows drip after them), after everything else. Rings on after it is let go until it has died away |
| 16 | Space | ECHO | time (1/32, 1/16, 1/8, 1/4; default 1/8), decay — the PO-12's delay, to be tapped: the moment just before it starts is repeated at once (the first repeat as loud as the moment), again and again on top, each repeat quieter, darker, more driven, fewer bits and a lower rate (it whistles). Heard only while held, as the PO-12's (0.46): let go, it is cut at once (~5 ms; 0.46.3: the moment it is let go, not at the end of a step); it goes on unheard, so tapped again while its tail would still sound, the new moment takes the tail in as it sounds then, and every repeat from there starts a generation further gone (up to 6; back to clean once the tail has died). What COLOR, FILTER and ROLL did is in the moment it catches, so its tail carries the effect of the step before |

A slower roll (ROLL 3 at 1/8T, 1/16T) runs over more than one step: it is started again only when its cycle is done.

Projects from 0.45 load with ROLL first and SOFT ROLL as ROLL 3. From 0.44: SPRING and ECHO to SPACE (ECHO first where both were on a step); ROLL 3 to ROLL. From 0.43: TAPE to COLOR (CASSETTE, its AGE the amount); REVERSE to CHAOS where that row is free on the step (else it goes); ISOLATOR and the old SHUFFLE go. Projects from before 0.43 are first brought to the 0.43 set (LO-RATE and CRUSH to LO-FI, LP / HP SWEEP to SWEEP, REPEAT 8 to STUTTER (1/8), FEEDBACK to ECHO; THROW, ROLL's ECHO and WARBLE to ECHO and COLOR where the row is free). Projects saved by 0.46 carry an 'F','X',5 mark.

## 3.3b Sound
- Every effect fades in and out over ~5 ms (the last one kept to fade out with): none starts or ends with a click.
- The filters' cutoff glides (a sweep's saw jump is no click); a resonant peak is rounded, never a shriek; RESONATOR's ring is soft-clipped.
- STUTTER, REVERSE, SCATTER and ECHO fade at their slices' ends; COLOR reads its line between samples (no zipper); TAPE STOP grows duller as it slows.
- While an effect that bends time or tone is on (the filters, STUTTER, REVERSE, SCATTER, TAPE STOP, LO-FI, COLOR) the side folds to the middle.

## 3.3a In time, and swung (0.33)
- Every effect with a length or a rate follows the tempo **and the swing**: the sweep and TAPE STOP run on the song's steps (a swung step is longer or shorter, and they with it); ROLL fits its hits into the (swung) step; STUTTER, REVERSE, SCATTER and ECHO take their lengths from the tempo; the synced LFOs take their phase from the song's steps (swung too).
- The DELAY (GLO): an odd number of steps (1/16, 3/16) is swung: its first echo lands where the swing puts that step, the next on the straight two steps, and so on along the swung grid (two taps on one line; with no swing, the plain delay). 3/16 swung needs 3/8 of a beat of line: below ~121 BPM it is a plain 3/16.
- Nothing is rendered ahead: a step's effect is stored as which effect and its four knobs, and sounds at playback — change the tempo or the swing and every recorded effect follows at once.
- Left free on purpose: the tape-like wobbles (DELAY's and LO-FI's WOW), the envelopes (COMP, SIDECHAIN release), the LFOs set to a free rate.

## 3.4 Rolls (CyDrums Dash style)
- ROLL and ROLL 3 synthesize the hits again (it does not repeat audio), so level and pitch change within the roll.
- It retriggers the instruments that hit on the current step (on an empty step, those of the last step with hits — 0.42.3: before, every instrument that had hit since the start, so a long roll rolled them all, long cymbals included).
- The ramps (velocity, pitch) are bounded (±1, ±24 semitones) and a recorded roll's start again with each pass of the pattern (0.42.3: a roll recorded on every step ran them away, pass after pass).
- Held across several steps, the ramps carry on across them.
- The roll in STEP EDIT (0–16) is the same set by hand; a roll recorded live is edited in STEP EDIT.
- STUTTER, REVERSE and SCATTER share a 0.6 s audio buffer in RAM; ECHO keeps its own copy of its moment at half the rate; SPRING has two lines of ~44 and ~53 ms and two short diffusers (~10 KB).
