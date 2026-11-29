#!/usr/bin/env python3
"""Mock-ups of the PO-77 screens in a theme, at the FM-1's 240x240, before any of it goes into the firmware.

    python3 design/mock.py [THEME]          # cyber (default), cyber-lite; writes design/out/THEME_*.png, THEME_sheet.png

Cheap to change: the palette, the frames and the layouts are all here. The fonts are the sizes fm1-base's
tools/gen_font.py would make (Rajdhani: T 12, XS 14, S 17, B 17, M 26, L 35)."""
import random
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
FONTDIR = {True: HERE.parent / "app" / "fonts", False: HERE / "fonts"}   # Rajdhani: the firmware's own (app/fonts)
OUT = HERE / "out"
W = H = 240

FONTSETS = {                    # tools/gen_font.py's sets: Rajdhani, and Barlow (the one PO-77 has now)
    "rajdhani": {"T": ("Rajdhani-SemiBold.ttf", 12), "XS": ("Rajdhani-Bold.ttf", 14), "S": ("Rajdhani-SemiBold.ttf", 17),
                 "B": ("Rajdhani-Bold.ttf", 17), "M": ("Rajdhani-Bold.ttf", 26), "L": ("Rajdhani-Bold.ttf", 35)},
    "barlow": {"T": ("BarlowSemiCondensed-SemiBold.ttf", 10), "XS": ("BarlowSemiCondensed-SemiBold.ttf", 12),
               "S": ("BarlowSemiCondensed-Medium.ttf", 15), "B": ("BarlowSemiCondensed-Bold.ttf", 15),
               "M": ("BarlowSemiCondensed-SemiBold.ttf", 23), "L": ("BarlowSemiCondensed-Bold.ttf", 31)}}
# a theme: its font set, and how much decoration (1: small print, barcodes, brackets, scan lines; 0: the frames only)
THEMES = {"cyber": ("rajdhani", 1), "cyber-lite": ("rajdhani", 0), "cyber-lite-barlow": ("barlow", 0)}
FONT = {}
DETAIL = 1


def use(theme):
    global DETAIL
    fs, DETAIL = THEMES[theme]
    FONT.update({k: ImageFont.truetype(str(FONTDIR[f.startswith("Rajdhani")] / f), n) for k, (f, n) in FONTSETS[fs].items()})

# ---------------------------------------------------------------------------------------------- the palette ---
BG = (10, 4, 6)                 # near black, a red cast
PANEL = (30, 8, 11)             # a panel's fill
RED = (255, 78, 72)             # the text and the lines
RED_D = (122, 30, 30)           # dim lines, grids
RED_DD = (60, 15, 17)           # dimmer still
CYAN = (94, 246, 255)           # chosen, active
CYAN_D = (24, 92, 102)
YELLOW = (252, 238, 10)         # a hit, a warning, the running step
WHITE = (236, 228, 222)
KNOB = [CYAN, YELLOW, (255, 92, 140), (64, 255, 170)]   # K1..K4

INST = ["KICK", "808", "TOM", "CLAP", "SNARE", "C.HAT", "O.HAT", "CYMBAL", "LO-FI", "RISER", "BASS"]
CODE = ["BD", "8B", "7T", "CP", "SD", "CH", "OH", "CY", "LF", "RS", "BS"]
GROUP = [0, 0, 0, 1, 1, 2, 2, 2, 3, 3, 4]


# ------------------------------------------------------------------------------------------- the frames ---
def chamfer(d, x, y, w, h, cut=5, outline=RED_D, fill=None, corners="tr,bl"):
    """a box with 45-degree cuts on the corners named (tl, tr, br, bl)"""
    c = {k: (cut if k in corners else 0) for k in ("tl", "tr", "br", "bl")}
    pts = [(x + c["tl"], y), (x + w - 1 - c["tr"], y), (x + w - 1, y + c["tr"]), (x + w - 1, y + h - 1 - c["br"]),
           (x + w - 1 - c["br"], y + h - 1), (x + c["bl"], y + h - 1), (x, y + h - 1 - c["bl"]), (x, y + c["tl"])]
    d.polygon(pts, fill=fill, outline=outline)


def brackets(d, x, y, w, h, n=4, col=RED):
    """the corners only, as on the game's panels"""
    if not DETAIL:
        return
    for (cx, cy, sx, sy) in ((x, y, 1, 1), (x + w - 1, y, -1, 1), (x, y + h - 1, 1, -1), (x + w - 1, y + h - 1, -1, -1)):
        d.line([(cx, cy), (cx + sx * n, cy)], fill=col)
        d.line([(cx, cy), (cx, cy + sy * n)], fill=col)


def micro(d, x, y, w, col=RED_D, rows=1, seed=0):
    """unreadable small print: blocks two pixels high, as the game's serial numbers at this size"""
    if not DETAIL:
        return
    r = random.Random(seed)
    for row in range(rows):
        cx = x
        while cx < x + w - 2:
            n = r.randint(1, 4)
            d.rectangle([cx, y + row * 4, min(cx + n - 1, x + w - 1), y + row * 4 + 1], fill=col)
            cx += n + r.choice((1, 1, 2, 3))


def barcode(d, x, y, w, h, col=RED_D, seed=1):
    if not DETAIL:
        return
    r = random.Random(seed)
    cx = x
    while cx < x + w:
        n = r.choice((1, 1, 2))
        d.rectangle([cx, y, cx + n - 1, y + h - 1], fill=col)
        cx += n + r.choice((1, 2))


def hatch(d, x, y, w, h, col=RED_DD, step=4):
    for i in range(-h, w, step):
        d.line([(x + max(i, 0), y + h - 1 - max(-i, 0)), (x + min(i + h - 1, w - 1), y + h - 1 - min(h - 1, w - 1 - i))],
               fill=col)


def cells(d, x, y, n, on, w=10, h=8, gap=3, col=CYAN, off=CYAN_D, slant=3, hot=-1, hot_col=YELLOW):
    """a segmented meter (the game's RAM cells): cells slanted, the first `on` lit"""
    for i in range(n):
        cx = x + i * (w + gap)
        c = hot_col if i == hot else col if (on(i) if callable(on) else i < on) else None
        pts = [(cx + slant, y), (cx + w - 1, y), (cx + w - 1 - slant, y + h - 1), (cx, y + h - 1)]
        d.polygon(pts, fill=c, outline=c or off)


def text(d, x, y, s, f="XS", col=RED, anchor="la"):
    d.text((x, y), s, font=FONT[f], fill=col, anchor=anchor)
    return x + d.textlength(s, font=FONT[f])


def scanlines(img):
    """every other row a little darker (on the FM-1: two lines of the canvas's background)"""
    px = img.load()
    for yy in range(0, H, 2):
        for xx in range(W):
            r, g, b = px[xx, yy]
            px[xx, yy] = (r * 7 // 8, g * 7 // 8, b * 7 // 8)


# ---------------------------------------------------------------------------------------- the parts ---
def header(d, inst, title, title_col=CYAN, seed=0):
    tw = int(36 + d.textlength(INST[inst], font=FONT["B"])) + 8           # the tab: as wide as its name
    chamfer(d, 2, 2, tw, 20, cut=6, outline=CYAN, fill=(8, 40, 46), corners="br")
    d.rectangle([2, 2, 5, 21], fill=CYAN)
    text(d, 10, 3, f"{inst + 1:02d}", "B", CYAN_D)
    text(d, 30, 3, INST[inst], "B", CYAN)
    f = "B" if d.textlength(title, font=FONT["B"]) <= 120 else "XS"     # a long title: smaller, as the game's tags
    x = 236 - d.textlength(title, font=FONT[f])
    text(d, x, 3 if f == "B" else 6, title, f, title_col)
    if DETAIL:
        d.line([(tw + 6, 21), (x - 6, 21)], fill=RED_D)
    micro(d, tw + 8, 8, int(x - tw - 18), RED_DD, seed=seed)
    text(d, 4, 24, "PAT 1/2 // 120 BPM // SW 54%", "T", RED)
    micro(d, 160, 28, 76, RED_D, seed=seed + 7)


def memory(d, steps, play=-1, chosen=-1, y=218):
    """the chosen instrument's steps at the bottom of every screen, as the game's AVAILABLE MEMORY"""
    n = sum(steps)
    text(d, 4, y - 15, f"MEMORY [{n}/16]", "T", CYAN)
    micro(d, 90, y - 10, 100, CYAN_D, seed=3)
    for i in range(16):
        cx = 4 + i * 14 + (i // 4) * 2
        c = YELLOW if i == play else CYAN if steps[i] else None
        pts = [(cx + 4, y), (cx + 11, y), (cx + 7, y + 11), (cx, y + 11)]
        d.polygon(pts, fill=c, outline=c or CYAN_D)
        if i == chosen:
            d.rectangle([cx - 1, y + 14, cx + 11, y + 15], fill=WHITE)
    barcode(d, 4, 234, 60, 4, RED_DD)
    micro(d, 176, 235, 60, RED_DD, seed=9)


def hints(d, a, b, y=174):
    text(d, 4, y, a, "T", RED)
    text(d, 4, y + 12, b, "T", RED_D)


def knob_cols(d, names, vals, fill, y=46):
    for k in range(4):
        x = 4 + k * 59
        chamfer(d, x, y, 55, 46, cut=4, outline=RED_DD if DETAIL else PANEL, fill=PANEL, corners="tr")
        d.rectangle([x, y, x + 1, y + 10], fill=KNOB[k])
        text(d, x + 5, y + 1, names[k], "T", KNOB[k])
        text(d, x + 5, y + 17, vals[k], "B", WHITE)     # every value the one size (as the firmware's cards)
        cells(d, x + 5, y + 38, 6, round(fill[k] * 6), w=7, h=5, gap=1, col=KNOB[k], off=RED_DD, slant=2)


# -------------------------------------------------------------------------------------------- the screens ---
KICK_STEPS = [1, 0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 0, 1, 0, 1, 0]


def home(d):
    header(d, 0, "BREACHING BLACKWALL", RED, seed=11)
    # BUFFER: the last hits, the newest yellow (the game's breach buffer)
    text(d, 4, 44, "BUFFER", "XS", RED)
    micro(d, 56, 50, 60, RED_D, seed=4)
    buf = ["BD", "CH", "SD", "CH", "BD", "BD", "OH", ""]
    for i, c in enumerate(buf):
        x = 4 + i * 29
        if i == 6:
            d.rectangle([x, 62, x + 25, 80], fill=YELLOW)
            text(d, x + 13, 63, c, "B", BG, "ma")
        elif c:
            d.rectangle([x, 62, x + 25, 80], outline=YELLOW)
            text(d, x + 13, 63, c, "B", YELLOW, "ma")
        else:
            d.rectangle([x, 62, x + 25, 80], outline=RED_D)
    # CODE MATRIX: the eleven instruments as the black keys (3+2+3+2+1); a hit lit, the chosen cyan, a mute hatched
    chamfer(d, 2, 88, 236, 80, cut=8, outline=RED_D if DETAIL else PANEL, fill=PANEL, corners="tr,bl")
    d.rectangle([2, 88, 90, 99], fill=RED)
    text(d, 6, 87, "CODE MATRIX", "T", BG)
    micro(d, 96, 94, 136, RED_D, seed=5)
    x = 8
    for i in range(11):
        if i and GROUP[i] != GROUP[i - 1]:
            x += 5
        y0 = 112
        if i == 0:                                     # the chosen: cyan
            d.rectangle([x, y0, x + 16, y0 + 20], outline=CYAN)
            if DETAIL:
                d.rectangle([x - 2, y0 - 2, x + 18, y0 + 22], outline=CYAN_D)
            text(d, x + 9, y0 + 2, CODE[i], "XS", CYAN, "ma")
        elif i in (4,):                                # just hit: yellow
            d.rectangle([x, y0, x + 16, y0 + 20], fill=YELLOW)
            text(d, x + 9, y0 + 2, CODE[i], "XS", BG, "ma")
        elif i == 8:                                   # muted (SEQ + black): hatched
            d.rectangle([x, y0, x + 16, y0 + 20], outline=RED_DD)
            hatch(d, x + 1, y0 + 1, 15, 19, RED_D)
            text(d, x + 9, y0 + 2, CODE[i], "XS", RED_D, "ma")
        else:
            d.rectangle([x, y0, x + 16, y0 + 20], outline=RED_D)
            text(d, x + 9, y0 + 2, CODE[i], "XS", RED, "ma")
        lv = [0.9, 0, 0, 0, 0.7, 0.2, 0, 0, 0, 0, 0.4][i]   # what still sounds, under each
        cells(d, x + 1, y0 + 26, 1, 0, w=15, h=3, gap=0, col=YELLOW, off=RED_DD, slant=0)
        if lv:
            d.rectangle([x + 1, y0 + 26, x + 1 + int(14 * lv), y0 + 28], fill=YELLOW if i == 4 else RED)
        x += 18
    text(d, 8, 152, "> SD  EXECUTED", "T", YELLOW)
    text(d, 232, 152, "CPU 12%", "T", RED_D, "ra")
    hints(d, "BLACK: INSTRUMENTS   WHITE: LISTEN", "EDIT HELD: PERF FX   HOME+SELECT: THEME")
    memory(d, KICK_STEPS, play=4)


def env(d):
    """ENV: the hit's shape (the curves live here only; ENGINE has the engine's animation, design/anim.py)"""
    header(d, 0, "ENV", YELLOW, seed=21)
    knob_cols(d, ["DECAY", "PITCH", "P.TIME", "CURVE"], ["0.62S", "28%", "11MS", "31%"], [0.45, 0.28, 0.1, 0.31])
    chamfer(d, 2, 96, 236, 74, cut=8, outline=RED_D if DETAIL else PANEL, fill=PANEL, corners="tr,bl")
    for gx in range(12, 236, 16) if DETAIL else ():
        for gy in range(108, 168, 10):
            d.point((gx, gy), fill=RED_DD)
    text(d, 8, 100, "SIGNAL", "T", RED)
    text(d, 50, 100, "LEVEL", "T", CYAN)
    text(d, 84, 100, "PITCH", "T", YELLOW)
    lv = [(8 + i * 2, 116 + int(48 * (1 - (2.718 ** (-i / 22.0))))) for i in range(112)]
    pt = [(8 + i * 2, 116 + int(48 * (1 - (2.718 ** (-i / 6.0))))) for i in range(112)]
    d.line(pt, fill=YELLOW)
    d.line(lv, fill=CYAN)
    brackets(d, 6, 112, 228, 54, 5, RED)
    text(d, 230, 100, "DECAY 0.62S", "T", RED_D, "ra")       # (above the curves, clear of them)
    hints(d, "K1-K4: EDIT", "BLACK: PLAY   WHITE: LISTEN")
    memory(d, KICK_STEPS, play=4)


def seq(d):
    header(d, 0, "SEQ", YELLOW, seed=31)
    x0, y0, cw, rh = 30, 42, 13, 12      # (to y 174)
    grid = {0: KICK_STEPS, 1: [0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0], 4: [0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1],
            5: [1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0], 6: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0],
            10: [1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0]}
    play = 4
    d.rectangle([x0 + play * cw - 1, y0 - 2, x0 + play * cw + cw - 3, y0 + 11 * rh], outline=YELLOW)
    for r in range(11):
        y = y0 + r * rh
        text(d, 4, y - 2, CODE[r], "T", CYAN if r == 0 else RED_D)
        for s in range(16):
            x = x0 + s * cw
            on = grid.get(r, [0] * 16)[s]
            if on:
                d.rectangle([x, y, x + cw - 4, y + rh - 4], fill=CYAN if r == 0 else (YELLOW if s == play else RED))
            else:
                d.point((x + (cw - 4) // 2, y + (rh - 4) // 2), fill=RED_DD if s % 4 else RED_D)
    d.rectangle([x0 + 7 * cw - 2, y0 + 0 * rh - 2, x0 + 7 * cw + cw - 2, y0 + rh - 2], outline=WHITE)   # the step held
    hints(d, "HOLD + KNOBS: EDIT   REC: CHANGE STEPS", "SEQ+SELECT: PATTERN   WHITE+OCT-: CLEAR", y=178)
    memory(d, KICK_STEPS, play=4, chosen=7)


def glo(d):
    header(d, 4, "DELAY", YELLOW, seed=41)
    knob_cols(d, ["TIME", "FEEDBK", "TONE", "WOW"], ["3/16", "43%", "55%", "16%"], [0.4, 0.43, 0.55, 0.16])
    chamfer(d, 2, 96, 236, 74, cut=8, outline=RED_D if DETAIL else PANEL, fill=PANEL, corners="tr,bl")
    text(d, 8, 97, "SNARE SENDS 16%", "XS", YELLOW)
    sends = [0, 0, 0.1, 0, 0.16, 0.25, 0, 0, 0, 0.6, 0]
    for i in range(11):
        x = 8 + i * 21
        n = round(sends[i] * 8)
        for c in range(8):
            y = 150 - c * 5
            col = (YELLOW if i == 4 else RED) if c < n else None
            d.rectangle([x, y, x + 15, y + 2], fill=col, outline=col or RED_DD)
        if i == 4:
            d.rectangle([x - 2, 112, x + 17, 168], outline=CYAN)
        text(d, x + 8, 154, CODE[i], "T", CYAN if i == 4 else RED_D, "ma")
    hints(d, "SELECT: THE SEND   BLACK: INSTRUMENT", "GLO: NEXT PAGE   K1-K4: EDIT")
    memory(d, [0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1], play=4)


def dialog(d):
    env(d)
    d.rectangle([0, 40, 239, 199], fill=BG)
    # LIMITED ACCESS AREA: a cyan bar, the "!" box beside it
    d.rectangle([6, 70, 26, 92], outline=CYAN)
    text(d, 16, 70, "!", "B", CYAN, "ma")
    text(d, 4, 95, "PROTOCOL", "T", CYAN)
    d.rectangle([32, 70, 234, 92], fill=(10, 60, 70), outline=CYAN)
    d.rectangle([32, 70, 35, 92], fill=CYAN)
    text(d, 42, 71, "SAVE THE PROJECT?", "B", CYAN)
    micro(d, 150, 96, 84, CYAN_D, rows=2, seed=12)
    # the answers, as the game's dialogue choices
    d.rectangle([32, 118, 234, 138], fill=(10, 60, 70), outline=CYAN)
    d.rectangle([32, 118, 34, 138], fill=CYAN)
    text(d, 40, 119, "YES, INTO ITS SLOT", "S", CYAN)
    text(d, 230, 120, "OCT+", "XS", YELLOW, "ra")
    d.rectangle([32, 142, 34, 162], fill=RED)
    text(d, 40, 143, "NO", "S", RED)
    text(d, 230, 144, "OCT-", "XS", YELLOW, "ra")
    text(d, 8, 176, "PROJECT 3 // 4.2 KB // SLOT 2/13", "T", RED_D)


def browse(d):
    chamfer(d, 2, 2, 116, 22, cut=6, outline=CYAN, fill=(10, 50, 58), corners="br")
    text(d, 10, 4, "PROJECTS", "B", CYAN)
    text(d, 108, 4, "4", "B", CYAN, "ra")
    chamfer(d, 122, 2, 116, 22, cut=6, outline=RED_D, corners="br")
    text(d, 130, 4, "KITS", "B", RED)
    text(d, 228, 4, "16", "B", RED, "ra")
    d.line([(0, 26), (239, 26)], fill=CYAN_D)
    items = [("PROJECT 3", "WORKING ON"), ("PROJECT 1", "SAVED"), ("PROJECT 2", "SAVED"), ("PROJECT 7", "SAVED"),
             ("+ NEW PROJECT", "")]
    for i, (a, b) in enumerate(items):
        y = 34 + i * 28
        if i == 1:
            chamfer(d, 4, y, 232, 24, cut=5, outline=CYAN, fill=(10, 60, 70), corners="tr")
            text(d, 12, y + 3, a, "B", CYAN)
            text(d, 228, y + 5, b, "XS", CYAN, "ra")
        else:
            chamfer(d, 4, y, 232, 24, cut=5, outline=RED_DD, fill=PANEL, corners="tr")
            text(d, 12, y + 3, a, "B", RED if b else RED_D)
            text(d, 228, y + 5, b, "XS", YELLOW if b == "WORKING ON" else RED_D, "ra")
        micro(d, 110, y + 18, 60, RED_DD, seed=20 + i)
    text(d, 4, 176, "4/13 PROJECTS   16/16 KITS", "T", RED_D)
    hints(d, "SELECT: PROJECT   OCT+: LOAD   OCT-: DELETE", "SAVE: KEEP THIS ONE   HOME: BACK", y=194)
    barcode(d, 4, 226, 90, 8, RED_DD)
    micro(d, 120, 230, 116, RED_DD, seed=31)


SCREENS = [("home", home), ("env", env), ("seq", seq), ("glo", glo), ("dialog", dialog), ("browse", browse)]


def main():
    theme = sys.argv[1] if len(sys.argv) > 1 else "cyber"
    use(theme)
    OUT.mkdir(exist_ok=True)
    shots = []
    for name, fn in SCREENS:
        img = Image.new("RGB", (W, H), BG)
        fn(ImageDraw.Draw(img))
        if DETAIL:
            scanlines(img)
        img.save(OUT / f"{theme}_{name}.png")
        shots.append(img)
    z, pad = 2, 12                     # the sheet: twice the size, three across
    sheet = Image.new("RGB", (3 * (W * z + pad) + pad, 2 * (H * z + pad) + pad), (24, 24, 24))
    for i, img in enumerate(shots):
        sheet.paste(img.resize((W * z, H * z), Image.NEAREST), (pad + (i % 3) * (W * z + pad), pad + (i // 3) * (H * z + pad)))
    sheet.save(OUT / f"{theme}_sheet.png")
    print(OUT / f"{theme}_sheet.png")


if __name__ == "__main__":
    main()
