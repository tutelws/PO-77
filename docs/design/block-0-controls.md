# FM-1 Drum Firmware spec — Block 0: base, hardware, controls

Status: agreed 2026-11-26 (rev. 8), updated 2026-11-28.

## 0.1 Base and development tools
- Hardware: M-VAVE FM-1. JieLi AC791N chip (pi32v2 CPU), 1 MiB of flash for firmware and data, 240×240 screen, 44.1 kHz audio. 7 encoders + the analog MASTER pot, 14 buttons (on the case: FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC + 2 octave buttons; FM1 Open's code calls SEL "SCL"), 27 keys (16 white, 11 black in groups of 3+2+3+2+1). LEDs on all 41 buttons/keys.
- The lowest layer is felucca-bsp (MPL-2.0), the hardware layer of the community firmwares (Felucca, Hortator and others). The official FM1 Open is a reference only. The interface, sequencer, engines and data are written from scratch.
- Build: JieLi's Linux toolchain (clang 4.0.1 for pi32v2) + three files of the JieLi AC79 SDK. Details: `status-dev-setup.md`.
- Development and tests: the community emulator fm1-emu / fm1-live (headless: a script of presses, a picture of the panel and LEDs, recorded sound).
- Flashing the hardware only after the MVP. Rollback: M-VAVE updater, M-Flasher (not yet tried on the FM-1), FM-1 Transporter. A full backup before the first flash.

## 0.2 Data
- **Project (SEQ)**: up to 16 patterns of 16 steps + a copy of the kit. No snapshots: a project is one saved version.
- **Pattern**: 16 steps; any combination of instruments on a step; no polyphony within an instrument. A long sound rings past its step; a new hit of the same instrument quickly fades the previous one (5–10 ms) — for all, the riser included.
- **Kit**: 11 instruments + each one's last pitch. A project keeps a copy of its kit; the kit library holds the presets.
- **Storage**: 13 project slots of 16 KB (instead of snapshots), 16 kits; the current work is saved by itself. A project that does not fit a slot: "TOO BIG TO SAVE".
- Limits follow the free flash. When full: "Delete at least one KIT/SEQ pls :3".
- UNDO/REDO lives in RAM.

## 0.3 Instruments (black keys)
| # | Group | Instrument | Engine |
|---|---|---|---|
| 1 | A | Kick | MEMBRANE (KICK) |
| 2 | A | 808 | MEMBRANE (808) |
| 3 | A | Tom | MEMBRANE (TOM) |
| 4 | B | Clap | CLAP |
| 5 | B | Snare | SNARE |
| 6 | C | Closed Hat | METAL |
| 7 | C | Open Hat | METAL |
| 8 | C | Cymbal | METAL |
| 9 | D | Lo-fi cymbal | TRASH |
| 10 | D | Riser | RISER |
| 11 | E | Bass | BASS |

The black keys choose and play an instrument from any menu but ARP.

## 0.4 Encoders
- **MASTER** — volume, always (dialogs included).
- **SELECT** — **the velocity** (0.35; everywhere since 0.42.2): on HOME, SEQ and the instrument's pages (ENGINE, ENV, FX), the velocity the chosen instrument's keys and new steps are played with (the black keys held: theirs); the header shows it right after the instrument's name ("KICK VELOCITY 110", written out since 0.42.5), in every theme. A step held (or STEP EDIT's): that step's own, for the instruments chosen on it. With LFO held: an LFO on the velocity (see LFO). Its other jobs: on the LFO page the LFO (0.42.3), on AUTOMATION the page (0.55); on GLO's MIX the BPM; on a GLO page with sends, the chosen instrument's send (or those held); with ARP + REC, stopped, the cursor; on PERF FX SEQ the block; on HUMANIZE the RUSHING OR DRAGGING; in the browser, the projects; with SEQ held the pattern to edit; with HOME held the theme. On COMP / DRIVE it does nothing. HOME and SEQ draw it as the first of the small bars under the screen (VEL, then the four sends).
- **ALGORITHM** — **the instrument** (0.42.2): on HOME and the instrument's pages (ENGINE, ENV, FX; not STEP EDIT), which instrument the chosen slot holds — any of the sixteen (CLASSIC's and PERK's, sound-packs.md), the same in several slots if wished (their names then numbered: C.HAT 1, C.HAT 2). The one left, its knobs turned, is kept aside and comes back as it was. Its other jobs: the swing on GLO's MIX (the tempo and the swing are never recorded, REC or not); **a step held (or STEP EDIT's): the locks' eraser** (0.54, 0.8); with ARP + REC, stopped: the eraser; on PERF FX SEQ, the cursor over the steps (with REC the eraser; 0.50); on HUMANIZE, RANDOM. On AUTOMATION, the row lit (0.55.1). Elsewhere (SEQ, LFO) it does nothing (turned, the header says "SWING ON GLO MIX", blinking). HOME, SEQ and MIX show the BPM and the swing (always, 50 % too).
- **PRESET** — kits (0.27; 0.42.7); on PERF FX SEQ instead the open group muted (0.50, block 3). The working kit is the knob's middle. Turning right opens the KITS list and goes through the library, each kit heard at once as it is reached (nothing asked); back to the middle, the working kit as it was. Anything else done on a library kit (a button, a key, a knob) keeps it: it is the working kit now (a save goes back to it), and the working kit left, if it had changes not kept, goes into the library as a new kit ("CHANGES KEPT: KIT n"; nothing lost, never copied over another). Turning left of the middle asks "NEW KIT?"; yes asks "SAVE THIS KIT FIRST?" (into the library, or over the kit it came from), then starts a fresh kit. **After the library, the twelve factory kits** (0.54, sound-packs.md), by name: they take none of the library's 16 places and are never written over (a changed one is saved as a new kit). A new kit starts with its own sends, levels and pan too. A kit changed and not saved before the FM-1 was switched off is still kept, into the library, when it is left.
- **The 4 right knobs** — the current page's parameters. On HOME and SEQ they never take one off the screen:
  - **K1 / K2 / K3 / K4 — the chosen instrument's sends** (DELAY, REVERB, LO-FI, DRIVE), shown while turned as a lane over the whole screen (after Ableton's automation): the screen under it dimmed to the steps' hits as dark blocks and the beats as faint lines, the lane a dashed red line in steps (one level a step, risers between; the held step's white), gone 1.5 s after the last turn. Turned alone, the whole lane moves: the instrument's send and every step's own with it, each stopped at 0 / 127 like a clipper (where a step's meets the instrument's it is gone: turned to the end, the lane is flat; not given back on the way down). On HOME with a step held, or in SEQ mode with a step chosen (no holding needed): that step's own send (a lock: from its hit to the instrument's next) — in SEQ mode for every instrument chosen on it; locks are written without REC (with REC a key press has already put / taken off the hit); **with REC + PLAY (no step held) a send turned is recorded** (0.31), as the instruments are: its value goes onto the step playing as a lock, and onto every step the play passes while the knob is still being turned (within 0.3 s of a detent), heard at once; a lock on a step with no hit holds from there on what is still sounding, until the instrument's next hit (the lane draws the send as heard); a stroke is one UNDO; in ARP only the whole lane.
  - **K4 — the DRIVE send** (0.23; the velocity keys play at is SELECT's since 0.35). The four are drawn under HOME and SEQ as small bars in the knobs' colours (DLY REV LOF DRV): the instrument's sends, or the held step's.
- **A knob with no job on the screen one is on does nothing** (0.34): it never takes one to ENGINE or any other page. LFO tapped on its page goes back to the screen it was opened from.
- **Turned fast, a knob goes further** (ranges: parameters, BPM, sends, levels): a detent a step when slow, ×2 / ×4 / ×8 as the detents come faster (under 45 / 25 / 12 ms each). Lists (types, shapes, patterns, kits, projects) keep a detent a step.

## 0.5 Buttons
- **HOME**: tap — the main screen, leaves ARP. Hold + an octave button — UNDO/REDO in ARP. Hold + turn SELECT — the theme of the whole interface (CONSTELLATION, LAMPLIGHT, CYBER: those in the build; block 4).
- **ARP**: toggles the chosen instrument's chromatic mode (every key a note of it); the octave buttons change octave. The screen stays.
  - ARP + REC, stopped — step entry (after the OP-1's endless sequencer), on the SEQ screen only (0.42.10; elsewhere ARP + REC stopped just plays the notes): a cursor on the instrument's steps (on HOME on its step dots, on SEQ on its row); SELECT moves it. Each note played goes to the cursor's step and the cursor moves on; the note already there, played again, comes off (the cursor stays). A long note: keep its key held and turn SELECT — the steps the cursor passes become ties (the note held through them, no new hit; BASS holds at its SUSTAIN, then releases). An instrument plays one note at a time. ALGORITHM is the eraser: from the cursor, turned, it takes the instrument's notes off as the cursor passes and drags the cursor with it (a note's ties go with it; a stroke is one UNDO). UNDO: HOME + OCT−. ARP + REC + PLAY: the notes recorded live.
- **SEQ**: tap — the SEQ screen: every instrument's steps as a grid. HOME and SEQ differ only in what they show (one instrument's steps and the theme's picture, or the whole grid): every key and combination works the same on both (0.24). The SEQ button is lit only on its screen.
  - Hold SEQ + white keys (in any mode, on any screen) — the pattern order, while SEQ is held: one tap each, repeats allowed, up to 16; the patterns pressed light at once. Let go: "PATTERN 2 4" (stopped) or "NEXT PATTERN 2 4" (playing: the order starts when the playing pattern ends); playing, the first of the new order is shown and edited at once on every screen (0.42.3), then the screens follow the play again.
  - Hold SEQ + black keys — mute / unmute each instrument pressed (any number at once, from any screen; 0.29, again: muting has to be instant). A mute belongs to the pattern (0.30): each pattern has its own, copied with it, gone when it is cleared; a chain plays each pattern's own.
  - Hold SEQ + SELECT — the pattern to edit ("EDIT n" on the screen); the order is kept. A new order brings the keys back to the playing pattern.
  - Hold SEQ + OCT+ — copy the pattern; hold SEQ + OCT− — clear the pattern.
- **A step held** (HOME or SEQ): a step is chosen only while its white key is down (none at rest): it and every instrument on it are chosen (black keys take some off, or put them back), every knob turned writes that step — the pages' parameters and the four sends become its locks — and EDIT pressed meanwhile opens its STEP EDIT. The bottom line shows the instruments' codes, those on the step grey, the chosen in their colours.
- **A white key held, then EDIT: that step's STEP EDIT, from any screen** (0.39: HOME, SEQ, the pages, GLO, LFO, HUMANIZE; not PERF FX SEQ since 0.42.12, where a step is the effects'), REC or not. EDIT first, then a white key: Performance FX.
- **STEP EDIT** keeps the step it edits after the key is let go; a tap on another white key chooses that one (with REC it also puts / takes off the current instrument). With no step chosen, or nothing chosen on it, the knobs are greyed and a hint says to tap a step with a hit (or REC + tap to put one there). The bottom line shows the instruments' codes, spaced as the black keys are: those on the step grey, the chosen in their colours, underlined.
- **White keys without REC** (HOME, SEQ mode, HUMANIZE, the pages): play the step — every instrument on it, with its locks, pitch, velocity and roll — and change nothing.
- **REC** (0.42.2): **tap** — toggle; **held** — REC SETUP (0.14) over any screen, the knobs its four; **let go after a hold** — REC is on (a hold never turns recording off), back to the screen one was on. REC is the one switch for changing the sequence (without it nothing is written or taken off; there is no step mute). The modes, on HOME and SEQ alike:
  - REC, stopped: white keys put the current instrument on a step as the key goes down (0.30), heard at once; take it off as the key is let go (0.42.7), unless the key was used meanwhile (EDIT: its STEP EDIT, which turns REC off; a knob: a lock). Parameter locks are a job for holding a step without REC.
  - REC + PLAY: black keys record live, by REC SETUP's QUANTIZE and WINDOW (0.14); white keys still put / take off. **Any knob of the chosen instrument turned** (ENGINE, ENV, FX, the sends; no step held) **is recorded: automation** (0.15).
  - ARP + REC, stopped: the notes step by step at the cursor, with the eraser (see ARP).
  - ARP + REC + PLAY: the notes recorded live; a BASS note held is recorded long (0.40): each step the play reaches while the key is down becomes a tie (written half a step early, so it is never heard as a new hit), on into the chain's next pattern; an older note's ties left after the new hit go. Played back, the note is held through all its ties, across the pattern change, then released (the same for BASS's black key held outside ARP).
  - **Quick start**: stopped, REC held, then outside ARP a black key, in ARP any key — the play starts at that very moment (from the chain's first pattern) and recording with it; that first hit is on step 1, exactly on the grid. No count-in. Let go of REC, it stays on.
  - The tempo and the swing are set only without REC. Toggling REC never changes the screen.
- **EDIT**: held — Performance FX on the white keys (block 3), on whatever screen one is on: the screen stays (HOME keeps its animation, SEQ its grid), the header names the effects sounding. Tapped (pressed and let go with no effect played meanwhile) — from any screen, STEP EDIT too (0.42.12), "PERFORMANCE FX SEQ" (the effects' steps: SELECT opens a block, a white key tapped deletes its effect from a step as it is let go, ALGORITHM mutes the block), tapped again back where one was; with a step held in SEQ mode, "STEP EDIT" (OFFSET, roll 0–16, pitch, velocity; OFFSET on K1, 1 % a detent (2 when turned fast) (SELECT is the step's velocity): −99 … +99 % of a step, ±100 % being the next / the previous step; +50 % exactly halfway to the next). Held and an effect played: let go, nothing opens.
- **FX / SEL (the ENGINE page) / ENV / LFO** — pages of the right knobs.
- **LFO**: hold LFO + turn a parameter — an LFO is created, only on the instrument's pages (ENGINE, ENV, FX; a step held: on that step). Hold LFO + turn SELECT (0.42.2) — an LFO on the instrument's **velocity** (every hit's, the keys' and the steps'), on HOME, SEQ, the pages and the LFO page itself; its target reads VEL. Elsewhere holding LFO does nothing: the knobs do what they always do there. Its page (0.42.3): the LFOs as folders, as PERF FX SEQ's blocks — SELECT chooses one and it opens (its wave drawn, RATE, SHAPE, DEPTH, TARGET in the knobs' colours), the others shut to a line each (target, steps, shape and rate), scrolled into sight however many there are; Rate (part of the travel synced, part free, as on the OP-1 Field), Shape, Depth, Target (the instrument's parameters, then VEL). OCT− deletes. From SEQ — an LFO on the step.
- **GLO**: tap — the global pages in turn, MIX first (from another screen GLO always opens on MIX), then DELAY, REVERB, LO-FI, COMP / DRIVE, SIDECHAIN, then EXPORT (0.42.5: the chain played out a track at a time for stems, block 2, 2.8), then MIDI IN (0.52: SYNC, 0.16). Hold — the project browser (one list: SELECT — a project, OCT+ — load / new, OCT− — delete; a project left is saved into its slot).
- **SAVE** (0.27): the HUMANIZE screen (0.13) for the current instrument. The project saves itself (the work state, and its slot when another project is opened in the browser); kits are saved from PRESET.
- **PLAY** — start/stop. Each start begins the pattern chain from the first.
- **Octave buttons**: alone, outside ARP and dialogs — UNDO (down) / REDO (up); on release, if nothing else was pressed meanwhile. In a chord with a key/button held: OCT− deletes, OCT+ copies.

## 0.5a Hold hints (0.29)
- A button that does more while held (SEQ, HOME, EDIT, LFO, GLO), held alone for 0.3 s and not yet used, puts a hint over the screen one is on, under the header (as LFO's): what it does held, and what letting it go does. It goes as soon as the button is used or let go; a tap never shows it.
  - SEQ: WHITE: PATTERN ORDER, BLACK: MUTE / SELECT: PATTERN, OCT+/-: COPY/CLEAR.
  - HOME: SELECT: THE LOOK (THEME) (in ARP also OCT-/OCT+: UNDO/REDO) / LET GO: THE MAIN SCREEN.
  - REC (0.42.2): not a hint line but the REC SETUP panel (0.14).
  - EDIT: WHITE: PERF FX, OCT-: CLEAR ALL FX (0.48) / LET GO: THE FX STEPS (STEP EDIT with a step chosen, BACK from the FX steps).
  - LFO (only on ENGINE / ENV / FX): TURN A KNOB TO ADD AN LFO TO IT / LET GO: THE LFO PAGE.
  - GLO: LET GO: THE GLOBAL PAGES / KEEP HOLDING: THE PROJECTS, and from 0.6 s LET GO: THE PROJECTS.

## 0.6 UNDO/REDO
- Step entry (REC + white keys): undone one step at a time.
- Live recording (REC on HOME or in ARP): each pass of the pattern is a take; UNDO erases the last pass. In a pattern chain — per pattern.
- Copies and all deletions are undone with UNDO.
- No UNDO in dialogs.

## 0.7 Recording over a pattern chain
- Live recording runs over the whole chain; each pattern gets its part of the take.
- The white keys show the playing pattern; "PAT n/N" on the screen.

## 0.8 Deleting (all on OCT−, as a chord)
- Works only when both are held at once (like Ctrl+Shift), with no time threshold and in any order.
- A whole step: white key + OCT−.
- A parameter's lock (0.54): a step held (HOME, SEQ, ENGINE, ENV, FX; or STEP EDIT's) + ALGORITHM turned left — a detent, a lock: the chosen instrument's come off that step one at a time, the header naming each and how many are left ("DELAY OFF LOCKS: 3"). The knob last turned on the step goes first (so one is aimed at by touching its knob), then the four of the page shown (HOME, SEQ: the sends), then the rest in the knobs' order. Right: those taken off while the step is held come back. The hit, its velocity, pitch and roll, and the other instruments' locks stay. A stroke is one UNDO. A whole lane, or one lane's step: AUTOMATION (0.15).
- An instrument in the current pattern: black key + OCT− (outside ARP). A black key alone plays its sound as usual.
- A pattern: SEQ + OCT−.
- Every Performance FX of the pattern (0.48): EDIT + OCT−, from any screen (gone, not muted; UNDO brings them back). On PERF FX SEQ, OCT− held (0.5 s) clears the chosen block; tapped, UNDO as ever.
- An LFO: OCT− on the LFO page.
- A project: OCT− in the browser (confirmed).
- Steps and patterns go without a dialog (UNDO is the safety net).

## 0.9 Multi-select (STEP EDIT only)
- On a step, tap instruments in turn to select them; those not on the step stay dark.
- Parameters move proportionally.

## 0.10 Dialogs
- Modal: until answered, only the octave buttons (down "no", up "yes") and MASTER work.

## 0.11 Lights and hints
- Every screen but the SEQ grid and the browser shows the chosen instrument's steps as dots at the bottom, as HOME does.
- A screen's title is our menu name; hints use the real button names from the case.
- 3 brightness levels + blinking (software PWM; the LEDs are on/off in hardware).

| Brightness | What it shows |
|---|---|
| Bright | The running step (only while playing); the step being edited (as a cursor); in ARP, the last note played; the current instrument (all selected ones; in ARP too) — the other black keys dark; the buttons of the current menu and its whole path (e.g. EDIT + the step key; SEQ only on its screen) |
| Mid | Steps with the current instrument (none while it is muted); the pattern order (SEQ held) |
| Dim | Steps with any other instrument not muted; patterns with data (SEQ held) |
| Blinking | The playing pattern (SEQ held) |

## 0.12 Pattern copy
- SEQ + OCT+ — the current pattern copied into the first free slot; "COPIED 3 → 7" on the screen.
- No free slot — nothing happens.

## 0.13 HUMANIZE (SAVE; called VELOCITY until 0.38)
- Works on the current instrument in the pattern being edited; goes through all its hits. Its settings (shape, levels, RUSHING OR DRAGGING, RANDOM) are kept with that instrument in that pattern (0.37, saved) and the screen opens on them, as applied.
- Turned, it takes every hit of the instrument over by its rules, as if each had the same velocity and no OFFSET of its own (0.38): the velocity from the shape, the OFFSET from 0 plus RUSHING / DRAGGING and RANDOM; so nothing piles on top of an earlier OFFSET, and it can always be brought back to on time. A hit changed elsewhere since (its velocity or OFFSET, e.g. in STEP EDIT or with SELECT) no longer follows the screen: its dot is a ring; turning anything here takes it back.
- K1 — the shape (a pattern of levels): ACCENT 4, OFFBEAT, BACKBEAT, EIGHTHS, GHOSTS, HALF TIME, 3-3-2, GALLOP, CRESCENDO, FADE, SWELL, SCATTER, FLAT. Shown as dots, as in the OP-1 Field's sequencer: size = level, coloured where there is a hit; filled where the hit is as the screen puts it, a ring where it was changed elsewhere since. Under each hit a tick shows where it now plays (its OFFSET).
- K2 / K3 / K4 — the velocity of the HIGH / MID / LOW levels (127 / 85 / 45 by default, remembered between visits).
- SELECT — "RUSHING OR DRAGGING?!": the instrument played ahead of the beat or laid back, −48 … +48 %, 4 % a detent (from 0). A feel, not a shift of everything: drummers push or lay back the strong beats (the backbeat) while the small notes stay near the grid, so a hit on a beat takes it whole, an eighth between beats 60 %, a sixteenth 25 %.
- ALGORITHM — RANDOM (0.36; named HUMANIZE until 0.38), under RUSHING OR DRAGGING, with its own bar from 0: each hit moved by a random amount, up to ±0 … 48 % of a step (2 % a detent), around where RUSHING / DRAGGING put it (on top of its own OFFSET). Each hit's draw is kept while the screen is open (turning scales it); applying writes it into the hits' OFFSET, so it can be edited after.
- Changes are heard at once. OCT+ applies — writes the screen into every hit of the instrument in the pattern, its velocity and OFFSET, turned or not (0.42.6: a pattern set by hand here and there put in order at once; whatever is changed in the steps afterwards is theirs, the last change counts) —, OCT− cancels, with no dialog, back to the previous screen. Leaving with another button or choosing another instrument asks "APPLY HUMANIZE?" (when something was turned).
- What was applied is undone with one UNDO.

## 0.14 REC SETUP (0.42.2)
- REC held (from any screen, any mode, playing or not): a panel over the screen, under the header, "REC SETUP", the four knobs as bars with their values; it goes when REC is let go (then REC is on). Kept with the project. Its last line: BLACK KEY: START / LET GO: REC ON.
- **K1 — QUANTIZE**, 0 … 100 %, 5 % a detent (100 by default). A live hit goes onto the nearest step; how far it was off (−50 … +50 % of a step) times (100 % − QUANTIZE) becomes its own OFFSET. 100 % — on the grid; 0 % — exactly as played.
- **K2 — WINDOW**, 0 … 50 % of a step, 5 % a detent (0 by default). A hit within ±WINDOW of its step is written as played (the groove); only a hit further off is pulled by QUANTIZE. Drawn as a bracket around a step.
- **K3 — COUNT-IN**: OFF / 1 BAR / 2 BARS (OFF by default). With REC on, PLAY from stop first counts in: the click, "COUNT-IN n" on the screen, REC blinking; then the chain starts and recording with it. PLAY during a count-in cancels it. A quick start skips it.
- **K4 — CLICK**: OFF, then 0 … 100 % (60 by default). The metronome sounds while REC is on and the play runs, and during a count-in (at 60 % if CLICK is OFF): quarter notes, the bar's first higher and louder (G6 / C6, 15 ms). Straight to the output, through no send or effect, never recorded.

## 0.15 AUTOMATION (0.42.3)
- REC + PLAY, no step held: a knob of the chosen instrument turned — on the ENGINE, ENV or FX page, or a send — is written as the play passes, a hit on the step or not (0.42.3: the knob exists without a note): onto the step playing and every step the play reaches while the knob is still being turned (within 0.3 s of a detent), heard at once. A value on a step with no hit acts on what is sounding from there, until the instrument's next hit (which plays with its own step's values: a knob turned through it has written there too). A stroke is one UNDO. These are the same locks a held step's knobs set.
- **A black key held + EDIT** (the key first): that instrument's AUTOMATION, for the pattern shown (0.55: pages of knobs; a list of the lanes before). **SELECT** goes through four pages, named along the top: ENGINE, ENV, FX (the instrument's own pages) and SENDS (HOME's knobs); the open one is underlined, those with values have a dot. **K1–K4 are the very knobs they are on that page**: under the names, four lanes, each marked K1 … K4 in its knob's colour with the knob's name, its value on the chosen step (as the knob reads it; "(KIT)" while the step has none of its own) and its values as bars over the sixteen steps (a thin line where a step has none, at the kit's value). **A white key** chooses the step (named at the top right, marked in every lane; it stays chosen till another is pressed; the first as the page opens, playing or not); **a knob turned** sets its value there, starting from the kit's if the step had none. The knob last turned is lit, and **ALGORITHM** moves the light over the four with nothing changed (0.55.1). For the lit one: **OCT− tapped** takes its value off the chosen step, **held** (0.5 s) off every step, **OCT+** brings either back (here OCT+ is UNDO); white + OCT−: off that step. The header says which ("DECAY OFF STEP 5"). The white keys light the lit lane's steps. A page opens with its first knob that has values lit. It opens on the page one was on (ENGINE, ENV, FX), from elsewhere on the first with values. One knob's edits within 0.6 s are one UNDO. Black key + EDIT again: back where it was opened. The LFO page's settings have no lanes: a step does not keep them (an LFO on one step: a step held + LFO + a knob).
- Not recorded (yet): the LFO page's settings, GLO, the Performance FX knobs (those are recorded with their effect, block 3).
- **The knobs as they sound** (0.42.5): with no step chosen, the pages' cards (value and bar), the pictures (ENGINE, ENV curves, FX chain) and HOME / SEQ's small send bars show each knob as it sounds now: playing, its automation (the step's value) and its LFOs on top of the knob; stopped, the knob and its LFOs. A card moved away from its knob that way is marked as a locked one is. Turning the knob still sets the knob (with REC + PLAY: the automation).
- **What the CPU goes on** (0.42.6): on HOME, playing (no REC, no ARP), the hint line shows the two heaviest instruments and the master's effects, each in % of real time ("CY 22  BD 9  FX 10"), beside the total.
- **STEP EDIT, one instrument** (0.42.7): it edits one instrument of the step at a time (each has its own OFFSET, roll, pitch, velocity): the chosen one, or the step's first; a black key of one on the step chooses it. Entering it turns REC off.
- **LFO's way** (0.42.7): on the LFO page ALGORITHM sets the chosen LFO's way, smoothly: all down from the knob's value, both ways (the default, a stop there), all up. Kept with the project.
- **Black keys** (0.42.9): on HOME (the play mode) a black key plays its instrument at once (and chooses it). Elsewhere a black key of another instrument only chooses it, silently; pressed again, chosen, it plays.

## 0.16 MIDI in (0.47)
- Whatever comes in, on either port — the TRS jack or USB (Bluetooth MIDI is not in the build: its stack would take RAM it does not have) — is sorted by what it is, with no menu: a clock is followed, notes are played. Both can come on one cable (merged).
- The clock: Start plays from the top at the next clock, Stop stops, Continue plays from the Song Position (in 16ths: the steps) at the next clock. The tempo is the clock's, from its own times (the TRS jack's and USB's stamped as they land: fm1.toml midi_stamp), smoothed over about a beat; the play is kept on the clock's phase (6 clocks a step) by playing a little faster or slower (at most 8 %), never by jumping, unless it is more than 4 steps off (a missed Start: it is put where the clock is). The BPM shown is the clock's. Gone for 0.6 s, the play goes on at its last tempo, kept as the song's.
- Notes, any channel: C2 … B3 the General MIDI drums onto the slots by their place — 36 BD, 35 8B, 38 / 40 SD, 39 CP, 41 / 43 / 45 / 47 / 48 / 50 the toms (each its pitch), 42 / 44 CH, 46 OH, 49 / 51 / 52 / 53 / 55 / 57 / 59 CY, 37 LF, 54 / 56 / 58 RS; C4 up the BS slot's notes (60 its pitch as set). With ARP on, every note the chosen instrument's (60 its pitch). The velocity is the note's; a note held holds BASS. With REC while it plays, recorded as the black keys are, with the note's velocity and pitch.
- **SYNC** (0.52; GLO's last page, MIDI IN, after EXPORT; the device's setting, not the project's): K1 SYNC — FULL (as above: the clock's tempo, Start, Stop, Continue) or CLOCK (its tempo alone). With CLOCK the clock's Start / Continue / Stop never play or stop: they only say where its beat (and bar) is, counted from the next clock (with no Start ever, from the first clock). PLAY, a clock coming in, starts on its next beat, or bar with K2 START ON = BAR; pressed up to 2 clocks after one (a late press), at once, the play caught up to it by the phase's nudge. Waiting, PLAY blinks; PLAY again cancels. The play is then kept on the clock's phase from the beat it started on (as with FULL). PLAY stops at once. The clock gone while waiting: it starts at once. No clock: PLAY as ever (COUNT-IN too; with a clock and CLOCK the wait is the count). Test midi_sync.
- **OFFSET** (0.53; MIDI IN's K4, the device's): −30 … +30 ms, the play kept that far ahead of the clock (+) or behind it (−), for the delays of the cables, thru boxes and the sender's own output. A tempo change (each of the clock's nudges, the BPM knob) keeps the step's fraction played, not its samples (0.53: before, every nudge moved the next hit a little; with a clock coming in unevenly, as through a thru box, the hits wandered ~8 ms; now ~3).
- The FM-1 has no MIDI out jack: it is the last on a cable (a thru box or another device's MIDI THRU before it).
