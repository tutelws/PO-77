#!/usr/bin/env python3
"""HOME in the cyber theme: every instrument's animation on one stage, at once, playing off one another, and over the
interface (the header, the strip of codes, the memory cells) rather than boxed in. Two bars of a beat at 120 BPM:

    python3 design/home.py [THEME]          # cyber-lite (default); design/out/home_beat.gif (2x), home_frames.png

What plays with what:
- KICK is the core: rings from the centre, and every other layer ducks with it (shrinks, dims), as the SIDECHAIN does.
- the hats (C.HAT, O.HAT, CYMBAL) are sparks that ride the kick's ring;
- BASS is the floor: its X-Y figure under the core, opened by the kick's hit;
- 808 a slow red swell around everything; TOM drops falling to the floor;
- CLAP bars and SNARE wires over the whole screen, the header and the cells too;
- RISER a curtain of noise climbing from the floor, its top a cyan line;
- LO-FI tears the finished frame: slices of it, the interface with them, shifted for a moment."""
import math
import random
import sys

from PIL import Image, ImageDraw

import mock
from mock import BG, CYAN, CYAN_D, RED, RED_D, RED_DD, WHITE, YELLOW, CODE, GROUP, header, memory, text

STEP_F = 3                      # frames a sixteenth (3 x 42 ms = 125 ms: 120 BPM)
STEPS = 32                      # two bars
CX, CY = 120, 112               # the core
PAT = {                         # instrument: steps (of 32)
    0: [0, 4, 8, 12, 16, 20, 24, 27, 28],
    1: [8, 30],
    2: [11, 13, 29],
    3: [12, 28],
    4: [4, 12, 20, 28, 31],
    5: [0, 2, 4, 6, 8, 10, 12, 16, 18, 20, 22, 24, 26],
    6: [14, 30],
    7: [0, 16],
    8: [15, 23],
    9: [16],                    # the riser: from step 16 to the end
    10: [0, 3, 6, 10, 13, 16, 19, 22, 26, 29],
}


def since(inst, f):
    """frames since the instrument's last hit (a large number: none yet)"""
    s = [h * STEP_F for h in PAT[inst] if h * STEP_F <= f]
    return f - max(s) if s else 999


def env(n, frames):
    return math.exp(-n / frames) if n < 999 else 0.0


def draw_frame(f):
    img = Image.new("RGB", (mock.W, mock.H), BG)
    d = ImageDraw.Draw(img)
    # ------------------------------------------------------------------- the interface, under the stage
    header(d, 0, "BREACHING BLACKWALL", RED, seed=11)
    play = (f // STEP_F) % 16
    memory(d, mock.KICK_STEPS, play=play)
    kick = env(since(0, f), 4)
    duck = 1 - 0.25 * kick                             # the others shrink with the kick
    # ------------------------------------------------------------------- 808: a slow red swell
    e = env(since(1, f), 14)
    if e > 0.03:
        r = 70 + 20 * (1 - e)
        d.ellipse([CX - r * 1.4, CY - r * 0.7, CX + r * 1.4, CY + r * 0.7], outline=RED_D if e < 0.5 else RED, width=2)
    # ------------------------------------------------------------------- RISER: the curtain from the floor
    if f >= 16 * STEP_F:
        t = (f - 16 * STEP_F) / (16 * STEP_F)
        top = 200 - 150 * t
        r = random.Random(f)
        for _ in range(int(60 + 200 * t)):
            y = r.uniform(top, 200)
            x = r.randint(0, 239)
            d.point((x, int(y)), fill=YELLOW if y < top + 6 else RED_D if r.random() < 0.6 else RED)
        d.line([(0, int(top)), (239, int(top))], fill=CYAN)
    # ------------------------------------------------------------------- BASS: the floor, opened by the kick
    e = env(since(10, f), 8)
    nh = 1 + int(4 * max(e, kick))
    amp = (0.35 + 0.65 * e) * duck

    def saw(ph):
        return sum(math.sin(k * ph) / k for k in range(1, nh + 1)) * 0.6

    pts = [(CX + saw(i / 160 * 2 * math.pi) * 70 * amp, 160 + saw(2 * i / 160 * 2 * math.pi + f * 0.15) * 22 * amp)
           for i in range(161)]
    d.line(pts, fill=CYAN if e > 0.2 else CYAN_D)
    # ------------------------------------------------------------------- TOM: drops falling to the floor
    n = since(2, f)
    if n < 14:
        for k, x in enumerate((60, 180)):
            y = 50 + n * 8
            d.line([(x, y - 8), (x, y)], fill=YELLOW if n < 3 else RED)
            if y > 150:
                d.ellipse([x - (y - 150), 158, x + (y - 150), 164], outline=RED_D)
    # ------------------------------------------------------------------- KICK: the core and its rings
    r0 = (10 + 14 * kick)
    d.ellipse([CX - r0, CY - r0, CX + r0, CY + r0], outline=CYAN, width=2)
    d.ellipse([CX - 3, CY - 3, CX + 3, CY + 3], fill=YELLOW if kick > 0.6 else CYAN)
    n = since(0, f)
    ring = []
    for k in range(3):
        rr = (n - k * 2) * 9
        if 0 < rr < 170:
            c = YELLOW if rr < 40 else RED if rr < 100 else RED_D
            d.ellipse([CX - rr, CY - rr * 0.6, CX + rr, CY + rr * 0.6], outline=c)
            ring.append(rr)
    # ------------------------------------------------------------------- the hats: sparks riding the kick's ring
    for inst, count, col in ((5, 3, YELLOW), (6, 6, CYAN), (7, 10, WHITE)):
        e = env(since(inst, f), 3 if inst == 5 else 10)
        if e < 0.08:
            continue
        rr = (ring[0] if ring else 40) * duck
        for k in range(count):
            a = k * 2 * math.pi / count + f * 0.12 * (1 + inst - 5)
            x, y = CX + rr * math.cos(a), CY + rr * 0.6 * math.sin(a)
            s = 1 + int(2 * e)
            d.line([(x - s, y), (x + s, y)], fill=col)
            d.line([(x, y - s), (x, y + s)], fill=col)
    # ------------------------------------------------------------------- CLAP: bars across, over everything
    n = since(3, f)
    if n < 8:
        for k in range(4):
            if n >= k:
                x = 20 + k * 58
                h = int(200 * env(n - k, 3))
                d.rectangle([x, 120 - h // 2, x + 6, 120 + h // 2], outline=YELLOW if n - k < 2 else RED)
    # ------------------------------------------------------------------- SNARE: the wires, header and cells too
    n = since(4, f)
    e = env(n, 4)
    if e > 0.1:
        r = random.Random(n + 31)
        for _ in range(int(60 * e)):
            x, y = r.randint(0, 236), r.randint(0, 236)
            d.line([(x, y), (x + 5, y - 2)], fill=YELLOW if n < 2 else RED)
    # ------------------------------------------------------------------- the codes, lit as they hit
    x = 8
    for i in range(11):
        if i and GROUP[i] != GROUP[i - 1]:
            x += 6
        e = env(since(i, f), 3)
        c = YELLOW if e > 0.5 else RED if e > 0.15 else (CYAN if i == 0 else RED_DD)
        if e > 0.5:
            d.rectangle([x - 1, 184, x + 15, 196], fill=YELLOW)
            text(d, x + 7, 183, CODE[i], "T", BG, "ma")
        else:
            text(d, x + 7, 183, CODE[i], "T", c, "ma")
        x += 19
    # ------------------------------------------------------------------- LO-FI: the frame torn
    n = since(8, f)
    if n < 3:
        r = random.Random(f * 7)
        for _ in range(5):
            y0 = r.randint(0, 220)
            h = r.randint(3, 14)
            dx = r.choice((-1, 1)) * r.randint(6, 30)
            band = img.crop((0, y0, 240, y0 + h))
            img.paste(band, (dx, y0))
            if r.random() < 0.5:
                ImageDraw.Draw(img).rectangle([0, y0, 239, y0], fill=CYAN)
    return img


def main():
    mock.use(sys.argv[1] if len(sys.argv) > 1 else "cyber-lite")
    mock.OUT.mkdir(exist_ok=True)
    frames = [draw_frame(f) for f in range(STEPS * STEP_F)]
    big = [im.resize((480, 480), Image.NEAREST) for im in frames]
    big[0].save(mock.OUT / "home_beat.gif", save_all=True, append_images=big[1:], duration=42, loop=0)
    pick = [0, 13, 36, 45, 50, 60, 72, 92]             # a still sheet of moments
    s = Image.new("RGB", (4 * 248 + 8, 2 * 248 + 8), (24, 24, 24))
    for i, k in enumerate(pick):
        s.paste(frames[k], (8 + (i % 4) * 248, 8 + (i // 4) * 248))
    s.save(mock.OUT / "home_frames.png")
    print(mock.OUT / "home_beat.gif")


if __name__ == "__main__":
    main()
