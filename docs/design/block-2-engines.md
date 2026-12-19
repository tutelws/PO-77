# FM-1 Drum Firmware spec — Block 2: engines and effects

Status: draft 2026-11-26 (rev. 3). MEMBRANE agreed.

Any slot holds any instrument (ALGORITHM, 0.42.2: sixteen, CLASSIC's eleven and PERK's five, sound-packs.md); the firmware's **sound pack** is the kit it starts with. What follows is CLASSIC's eleven, the default kit. PERK's (PK KICK, PK TOM, PK SNARE, PK C.HAT, PK O.HAT; engines PK KICK, PK DRUM, PK SNARE, PK HAT) take the KICK, TOM, SNARE and hats' slots in its kit.

## 2.0 General
Each instrument has three pages of 4 knobs: ENGINE (the SEL button), ENV, FX + LFO. Pages may differ between engines and change with the model (a knob's label changes with the model).
The basic FX page: Filter (left LP / right HP / centre off) · Reso · Drive (saturation after the filter, analog "fat", dry/wet as on the Pērkons) · Chorus (the instrument in stereo: two copies 5–9 ms late, swaying apart, left and right; it took Velocity's place in version 2; the velocity a hit is entered with is IN VEL, K4 on HOME / SEQ; how loud the instrument sits is GLO's MIX).
Long sounds keep ringing after their step. A voice heard no more ends (0.42.9): after 0.1 s, under -70 dB of full scale for 120 ms, it fades out in 3 ms (no click) instead of being computed down to -96 dB; a gliding one (808 with GLIDE, BASS's slide) is let ring, its next note goes on from it. No overlap: a new hit of the same instrument fades the previous one in 5–10 ms.
Velocity "as on a real drum": it changes level and brightness (click, pitch depth, noise/brightness of the attack). Required for MEMBRANE, SNARE and the hats; for all where possible.
Pitch: the Tune knob sets the base; ARP and a step's pitch transpose from it.

## 2.1 MEMBRANE — 1 Kick, 2 808, 3 Tom (agreed)
- ENGINE: Tune · Click · Body · Model (KICK / TOM / 808)
  - Click — morphs the attack type along the knob: impulse click → noise "thud" → FM "ping"; the level grows with it. With TOM the label is "Stick".
  - Body — wavefold: the sine grows overtones and "growls" (Pērkons character).
- ENV: Decay · Pitch Amt · Pitch Time · Curve. With Model = 808, Curve becomes Glide (required).
- FX: the basic page (Drive — analog saturation, the Pērkons as the reference).
- Ranges: KICK Tune 30–120 Hz, Decay up to ~1.5 s; 808 by notes C0–C2, Decay up to ~4 s; TOM 60–400 Hz, Decay up to ~2 s.
- By default 1 = KICK, 2 = 808, 3 = TOM.

## 2.2 CLAP — 4
- ENGINE: Tone · Hands (1–6) · Spread · Room
- ENV: Decay · Snap · Curve (the room's tail: a long soft fade ↔ held, then cut) · Attack. (Humanize was dropped in 0.17: the hands keep a fixed small looseness.)
- FX: the basic page

## 2.3 SNARE — 5
- ENGINE: Tune · Body · Noise · Snappy
- ENV: Body Decay · Noise Decay · Pitch Amt · Pitch Time
- FX: the basic page

## 2.4 METAL — 6 CH, 7 OH, 8 Cymbal
- ENGINE: Tune · Metal · Color · Noise
- ENV: Decay · Attack · Hold · Choke (6/7)
- FX: the basic page
- CH and OH are not linked in timbre; CH chokes OH.

## 2.5 TRASH — 9
- ENGINE: Tune · Bits · Rate · Chaos
- ENV: Decay · Pitch Drop · Stutter · Gate
- FX: Filter · Reso · Ring · Chorus

## 2.6 RISER — 10
- ENGINE: Source (noise ↔ tone) · Start Pitch · End Pitch · Sweep
- ENV: Length (1–16 steps, synced) · Curve · Tail · Attack
- FX: the basic page
- May ring longer than its step; a new hit restarts it.

## 2.7 BASS — 11
- A melodic instrument: its note is held as long as its key (live, ARP), or its step and the ties after it (the sequencer), then released.
- Wave morphs continuously SINE > SAW > SQUARE > NOISE: between two the card shows both ("SW>SQ"), the ENGINE page draws the wave it makes.
- ENGINE: Wave · Cutoff · Reso · Accent. ACCENT acts only on loud steps (velocity over ~60 %, fully at ~93 %): up to 4 octaves of filter sweep falling in 0.2 s and +50 % level; at 0, or on quiet steps, none.
- ENV: Attack (to 1.5 s) · Decay (to 3 s) · Sustain · Release (to 3 s) — an ADSR; the ENV page draws a note held 0.6 s, "KEY UP" where it is let go.
- FX: Slide · Drive · Sub · Chorus.
- 0.17 (save version 4): ENV MOD and CRUSH dropped (the LO-FI send crushes); older projects and kits load with BASS's knobs, locks and LFOs moved to their new places, sustain 0 and the release as long as the decay (they sound near as they did).

## 2.8 GLO
Pages in turn with GLO taps (GLO from elsewhere opens on MIX):
0. MIX: the chosen instrument's Level (100 % = as it is; the black keys held: theirs) · Pan · Width (K3; the master's stereo width, 0 mono; the project's) · **Out** (K4, 0.51: right MONO, left STEREO; the device's, not the project's). Below, all eleven: a level bar each, its place; under them the pattern, BPM and swing, as on HOME (SELECT and ALGORITHM are the tempo and the swing here, and only here). (The chorus is the instrument's, on its FX page, lockable per step.)
1. DELAY (BBD style): Time (1/16 … 1/2; swung on an odd number of steps, block 3) · Feedback · Tone · Wow — send
2. REVERB: Size · Decay · Damp · Pre-delay — send
3. LO-FI (TE style): Bits · Rate · Wow/Flutter · Hiss — send
4. COMP / DRIVE (master, after DRIVE): Amount · Release · Drive · Output
5. DRIVE (0.23): Amount · Tone · (none) · Level — a send: each instrument's DRIVE send (K4 on HOME / SEQ, lockable per step) through a biased tanh, a low-pass after it, returned at Level. Shown after LO-FI.
6. SIDECHAIN: Amount (how deep, for all) · Release (0.41: 60 ms … 1.5 s back to full, the duck reaching full depth in ~2 ms with no click; before 0.41 it came back in some 40 ms, too short to hear) · Shape · **Trigger** (K4, 0.32: the instrument whose hits duck the others, one a detent; the Kick by default; never ducked itself). SELECT — how much the chosen instrument (or the black keys held) "pumps": AMOUNT × its own DUCK. The bars (0.42.7) show how far each is turned down on the trigger's hit, AMOUNT × its own, filled from the top down like a level pushed down (filled to the bottom: silent), its own setting a line (heard once AMOUNT is up); the trigger's column a T.
7. EXPORT (0.42.5; after SIDECHAIN, not a page of knobs): the chain played out an instrument at a time, for recording stems into a DAW. It lists the instruments with hits in the chain (in the slots' order; the others, and those muted in the patterns, are skipped), the chain, how many and how long. OCT+ starts (REC goes off), OCT− or PLAY stops. A click marks time zero; then for each: one straight step of silence, the whole chain (from its first pattern, in its order) with only that instrument heard — the others still play unheard, so the sidechain and the chokes are as in the mix; the master's effects and the recorded Performance FX as always. At each gap's end everything is silenced (the last one's tails ring through the gap). All in tempo, sample-exact: at the same BPM in the DAW, instrument k's (from 0) part starts k × (chain steps + 1) + 1 steps after the click.
Sends: on an effect's page, SELECT (the chosen instrument's, or the black keys held); on HOME / SEQ, K1–K3 as a lane over the steps, lockable per step (block 0).

## Stereo (version 2)
The instruments are mono at their source; each one's CHORUS and pan put it in stereo, the REVERB's return is stereo (its combs' difference), DELAY and LO-FI stay mono. The master works mid / side: the Performance FX and COMP act on the mid, the side follows the master's gain and folds to the middle while an effect that bends time or tone is on (filters, STUTTER, REVERSE, SCATTER, TAPE STOP, LO-FI, TAPE). Version 1's projects and kits load: their Velocity becomes the MIX level, the chorus off, in the middle (they sound as they did).

**Mono out (0.51; MIX K4).** For a desk with no stereo pair: a mono (TS) cable in the stereo jack takes the left alone and grounds the right, it does not sum. OUT = MONO takes the side away (gliding, ~10 ms) at the very end of fx_master, so both outputs carry the mid, (L+R)/2: the send returns, COMP and MASTER all in it; any cable, left or right, carries everything. Kept in the device's settings (their third byte), not in projects or kits; Width stays the project's and is untouched. The status line shows MONO after the pattern (every theme) while it is on. Check by ear on a desk: the chorus and the reverb's width may comb or dip when folded.

## CPU load (watch)
Reverb, METAL×3 + TRASH, rolls up to 16.
