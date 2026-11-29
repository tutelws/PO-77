# Design mock-ups

Screens drawn at the FM-1's 240×240 before they go into the firmware: cheap to try and change.

```
python3 design/mock.py [cyber|cyber-lite]   # design/out/THEME_*.png and THEME_sheet.png (twice the size, six screens)
```

- `mock.py` — the palette, the frames (chamfered panels, brackets, small print, barcodes, slanted cells) and the
  screens: HOME, ENGINE, SEQ, GLO, a dialog, the browser.
- `fonts/` — Rajdhani and Barlow Semi Condensed (SIL Open Font License: `OFL-Rajdhani.txt`, `Barlow-OFL.txt`), at the sizes fm1-base's `tools/gen_font.py` makes
  for its "rajdhani" and "barlow" sets.

Theme "cyber" (after Cyberpunk 2077's interface): near-black with a red cast, red text and lines, cyan for what is
chosen, yellow for a hit and the running step; the steps as the game's memory cells, the instruments as a code matrix.

Theme "cyber-lite": the same with Barlow (the font PO-77 has now) and without the small print, barcodes, brackets,
scan lines and panel outlines.
