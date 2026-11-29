# Design mock-ups

Screens drawn at the FM-1's 240×240 before they go into the firmware: cheap to try and change.

```
python3 design/mock.py [cyber|cyber-lite|cyber-lite-barlow]   # design/out/THEME_*.png and THEME_sheet.png (twice the size, six screens)
```

- `mock.py` — the palette, the frames (chamfered panels, brackets, small print, barcodes, slanted cells) and the
  screens: HOME, ENGINE, SEQ, GLO, a dialog, the browser.
- Fonts: Rajdhani, the firmware's own (`app/fonts`, SIL Open Font License), and Barlow Semi Condensed (`fonts/`, the
  one it had before, for comparison), at the sizes fm1-base's `tools/gen_font.py` makes for its sets.

Theme "cyber" (after Cyberpunk 2077's interface): near-black with a red cast, red text and lines, cyan for what is
chosen, yellow for a hit and the running step; the steps as the game's memory cells, the instruments as a code matrix.

Theme "cyber-lite" (the one chosen): the same without the small print, barcodes, brackets,
scan lines and panel outlines.
