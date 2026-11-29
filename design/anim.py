#!/usr/bin/env python3
"""The ENGINE page's animations, one for each engine, as GIFs: a hit at frame 0, then what it does as it sounds.

    python3 design/anim.py [THEME]          # cyber-lite (default); design/out/anim_ENGINE.gif (2x), anim_sheet.gif

Each is drawn from what the engine plays (its parameters and envelope), not from the audio: on the FM-1 the
same few lines, circles and blocks a frame, in the panel between the knobs and the hints (y 96..170)."""
import math
import random
import sys

from PIL import Image, ImageDraw

import mock
from mock import (BG, CYAN, CYAN_D, PANEL, RED, RED_D, RED_DD, WHITE, YELLOW, chamfer, header, hints, knob_cols,
                  memory, text)

FRAMES = 20                     # 20 frames at 50 ms: one second
PX, PY, PW, PH = 2, 96, 236, 74  # the panel
CX, CY = 120, 133


def panel(d, label):
    chamfer(d, PX, PY, PW, PH, cut=8, outline=PANEL, fill=PANEL, corners="tr,bl")
    text(d, 8, PY + 2, label, "T", RED)


def env(t, decay=0.45):         # 1 at the hit, falling
    return math.exp(-t / decay)


# ------------------------------------------------------------------------------- one function an engine ---
def membrane(d, f):
    """KICK / 808 / TOM: the drum head seen from above: rings that leave it, the head shrinking as the pitch drops"""
    t = f / FRAMES
    panel(d, "MEMBRANE // KICK")
    a = env(t, 0.35)
    r = 10 + 16 * a                                   # the head
    d.ellipse([CX - r, CY - r, CX + r, CY + r], outline=CYAN, width=2)
    d.ellipse([CX - 3, CY - 3, CX + 3, CY + 3], fill=YELLOW if f < 3 else CYAN)
    for k in range(3):                                 # the shock rings
        rr = (f - k * 3) * 6
        if 0 < rr < 110:
            c = YELLOW if rr < 30 else RED if rr < 70 else RED_D
            d.ellipse([CX - rr, CY - rr * 0.55, CX + rr, CY + rr * 0.55], outline=c)
    text(d, 232, PY + 2, f"{int(46 + 80 * a)}HZ", "T", YELLOW, "ra")   # the pitch falling


def clap(d, f):
    """CLAP: the hands, a bar each, flashing in turn (Hands, Spread), then the room's dust"""
    panel(d, "CLAP // 4 HANDS")
    hands, spread = 4, 2
    for h in range(hands):
        x = 70 + h * 28
        lit = f - h * spread
        hgt = 34 if 0 <= lit < 2 else max(0, int(34 * env(max(lit, 0) / FRAMES, 0.12)))
        d.rectangle([x, CY + 20 - hgt, x + 14, CY + 20], fill=YELLOW if 0 <= lit < 2 else RED if hgt else None,
                    outline=RED_D)
    r = random.Random(f)
    for _ in range(int(40 * env(f / FRAMES, 0.4))):     # the room
        x, y = r.randint(10, 230), r.randint(PY + 14, PY + PH - 6)
        d.point((x, y), fill=RED)


def snare(d, f):
    """SNARE: the head (a tone that falls) and the wires: noise as short strokes that scatter and die"""
    t = f / FRAMES
    panel(d, "SNARE // BODY + WIRES")
    a = env(t, 0.2)
    d.ellipse([CX - 40, CY - 12 - 6 * a, CX + 40, CY + 12 + 6 * a], outline=CYAN, width=2)
    r = random.Random(7)
    n = env(t, 0.35)
    for i in range(26):                                # the wires
        x = r.randint(CX - 90, CX + 90)
        y = r.randint(PY + 16, PY + PH - 8)
        jit = int(6 * n * math.sin(f * 1.7 + i))
        if r.random() < n + 0.05:
            d.line([(x + jit, y), (x + jit + 6, y - 2)], fill=YELLOW if f < 4 else RED)


def metal(d, f):
    """C.HAT / O.HAT / CYMBAL: six oscillators as six spokes that shimmer (Metal, Color), fading with the decay"""
    t = f / FRAMES
    panel(d, "METAL // 6 OSC")
    a = env(t, 0.5)
    for k in range(6):
        ang = k * math.pi / 3 + f * (0.25 + 0.07 * k)
        ln = 20 + 30 * a * (0.6 + 0.4 * math.sin(f * 1.3 + k * 2.1))
        x2, y2 = CX + ln * math.cos(ang), CY + ln * 0.6 * math.sin(ang)
        d.line([(CX, CY), (x2, y2)], fill=CYAN if k % 2 else YELLOW, width=1)
        d.ellipse([x2 - 2, y2 - 2, x2 + 2, y2 + 2], fill=WHITE if a > 0.5 else CYAN_D)
    pts = [(CX + 38 * a * math.cos(k * math.pi / 3 + 0.3), CY + 23 * a * math.sin(k * math.pi / 3 + 0.3))
           for k in range(6)]
    if a > 0.1:
        d.polygon(pts, outline=RED)


def trash(d, f):
    """LO-FI: the bits and the rate as a block picture that breaks up (Bits, Rate, Chaos), a stutter repeating it"""
    panel(d, "TRASH // 6 BIT // 8 KHZ")
    t = f / FRAMES
    a = env(t, 0.4)
    r = random.Random(f // 2 if f % 4 < 2 else 99)      # the stutter: frames held
    bw = 8
    for x in range(10, 230, bw):
        h = int(abs(math.sin(x * 0.07 + f * 0.6)) * 40 * a)
        h -= h % 6                                     # the bits: steps
        if h:
            c = YELLOW if r.random() < 0.15 else RED
            d.rectangle([x, CY + 20 - h, x + bw - 2, CY + 20], fill=c)
    if a > 0.2:
        for _ in range(3):                             # the glitch
            y = r.randint(PY + 14, PY + PH - 10)
            d.rectangle([r.randint(10, 150), y, r.randint(160, 230), y + 1], fill=CYAN)


def riser(d, f):
    """RISER: the noise climbing (Start, End, Sweep): a column of dots rising, the filter's band a bracket with it"""
    panel(d, "RISER // 8 STEPS")
    t = f / FRAMES
    lvl = min(1.0, t * 1.4)
    band = PY + PH - 8 - (PH - 24) * t                 # the band rising
    r = random.Random(f)
    for _ in range(90):
        y = r.gauss(band, 8 + 10 * (1 - t))
        x = r.randint(20, 220)
        if PY + 14 < y < PY + PH - 4:
            d.point((x, int(y)), fill=YELLOW if abs(y - band) < 4 else RED if lvl > 0.4 else RED_D)
    d.line([(14, band), (226, band)], fill=CYAN)
    d.rectangle([228, PY + 16, 232, PY + PH - 6], outline=RED_D)
    d.rectangle([228, int(PY + PH - 6 - (PH - 22) * lvl), 232, PY + PH - 6], fill=YELLOW)


WAVES = ["NOISE", "SQUARE", "SAW", "SB-SAW", "SUB"]


def wave_icon(d, x, y, kind, col):
    """the reference's wave pictures, 26 x 9"""
    if kind == "SQUARE":
        d.line([(x, y + 8), (x + 6, y + 8), (x + 6, y), (x + 13, y), (x + 13, y + 8), (x + 19, y + 8), (x + 19, y),
                (x + 26, y)], fill=col)
    elif kind == "SAW":
        d.line([(x, y + 8), (x + 13, y), (x + 13, y + 8), (x + 26, y), (x + 26, y + 8)], fill=col)
    elif kind == "SB-SAW":
        d.line([(x, y + 8), (x + 10, y), (x + 10, y + 8)], fill=col)
        d.rounded_rectangle([x + 13, y, x + 26, y + 8], 3, outline=col)
    elif kind == "SUB":
        d.line([(x + i, y + 4 - 4 * math.sin(i / 26 * 2 * math.pi)) for i in range(27)], fill=col)
    else:
        r = random.Random(3)
        d.line([(x + i * 2, y + r.randint(0, 8)) for i in range(14)], fill=col)


def bass(d, f):
    """BASS (after the reference): the waves listed, the chosen one lit; the scope as an X-Y figure of the wave against
    itself a little later (the shape the filter leaves); RESO a red bar"""
    panel(d, "")
    chosen = 2                                         # SAW
    for i, w in enumerate(WAVES):                      # the list, with a tick each, as the reference's
        y = PY + 5 + i * 13
        if i == chosen:
            d.rectangle([6, y - 2, 42, y + 10], fill=CYAN)
            wave_icon(d, 11, y, w, BG)
        else:
            wave_icon(d, 11, y, w, CYAN_D)
        d.line([(46, y + 4), (50, y + 4)], fill=CYAN_D)
    d.line([(50, PY + 7), (50, PY + 63)], fill=CYAN_D)
    a = env(f / FRAMES, 0.6)
    nh = 1 + int(5 * a)                                # Env Mod: the filter opens on the hit, more harmonics

    def saw(ph):                                       # the saw the filter leaves: its first nh harmonics
        return sum(math.sin(k * ph) / k for k in range(1, nh + 1)) * 0.6

    pts = []
    for i in range(200):                               # the figure: x the wave, y the wave at twice the rate, drifting
        ph = i / 200 * 2 * math.pi
        pts.append((CX + 6 + saw(ph) * 52, CY - 4 + saw(2 * ph + f * 0.25) * 24))
    d.line(pts, fill=CYAN)
    for gx, lab in ((70, "-1"), (126, "0"), (182, "1")):
        d.line([(gx, PY + 6), (gx, PY + PH - 12)], fill=RED_DD)
        text(d, gx, PY + PH - 13, lab, "T", RED_D, "ma")
    reso = 0.63                                        # RESO: the red bar, as the reference's
    h = int((PH - 14) * reso)
    d.polygon([(214, PY + PH - 4), (234, PY + PH - 4), (234, PY + PH - 4 - h + 6), (224, PY + PH - 4 - h),
               (214, PY + PH - 4 - h + 6)], fill=RED)
    text(d, 236, PY + 2, "RES", "T", RED, "ra")


ENGINES = [("membrane", 0, membrane, ["TUNE", "CLICK", "BODY", "TYPE"], ["46HZ", "39%", "16%", "KICK"]),
           ("clap", 3, clap, ["TONE", "HANDS", "SPREAD", "ROOM"], ["52%", "4", "30%", "20%"]),
           ("snare", 4, snare, ["TUNE", "BODY", "NOISE", "SNAPPY"], ["180HZ", "45%", "60%", "70%"]),
           ("metal", 5, metal, ["TUNE", "METAL", "COLOR", "NOISE"], ["62%", "40%", "55%", "20%"]),
           ("trash", 8, trash, ["TUNE", "BITS", "RATE", "CHAOS"], ["50%", "6", "8KHZ", "35%"]),
           ("riser", 9, riser, ["SOURCE", "START", "END", "SWEEP"], ["NOISE", "200HZ", "8KHZ", "60%"]),
           ("bass", 10, bass, ["WAVE", "CUTOFF", "RESO", "ENV MOD"], ["SAW", "423HZ", "63%", "55%"])]


def frame(inst, fn, names, vals, f):
    img = Image.new("RGB", (mock.W, mock.H), BG)
    d = ImageDraw.Draw(img)
    header(d, inst, "ENGINE", CYAN, seed=21)
    knob_cols(d, names, vals, [0.4, 0.4, 0.4, 0.4])
    fn(d, f)
    hints(d, "K1-K4: EDIT   ALGO: TYPE", "BLACK: PLAY   WHITE: LISTEN")
    memory(d, mock.KICK_STEPS, play=4 if f < 6 else 5)
    return img


def main():
    mock.use(sys.argv[1] if len(sys.argv) > 1 else "cyber-lite")
    mock.OUT.mkdir(exist_ok=True)
    sheets = []
    for name, inst, fn, names, vals in ENGINES:
        frames = [frame(inst, fn, names, vals, f) for f in range(FRAMES)]
        big = [im.resize((480, 480), Image.NEAREST) for im in frames]
        big[0].save(mock.OUT / f"anim_{name}.gif", save_all=True, append_images=big[1:], duration=50, loop=0)
        sheets.append(frames)
    cols, pad = 4, 8                                   # all seven side by side, 1x
    sw, sh = cols * (mock.W + pad) + pad, 2 * (mock.H + pad) + pad
    out = []
    for f in range(FRAMES):
        s = Image.new("RGB", (sw, sh), (24, 24, 24))
        for i, fr in enumerate(sheets):
            s.paste(fr[f], (pad + (i % cols) * (mock.W + pad), pad + (i // cols) * (mock.H + pad)))
        out.append(s)
    out[0].save(mock.OUT / "anim_sheet.gif", save_all=True, append_images=out[1:], duration=50, loop=0)
    print(mock.OUT / "anim_sheet.gif")


if __name__ == "__main__":
    main()
