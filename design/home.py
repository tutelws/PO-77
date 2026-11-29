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
STEPS = 48                      # three bars
CX, CY = 120, 112               # the core
def bars(steps, n=3):           # a two-bar part repeated over three bars
    return [x + 32 * k for k in range(2) for x in steps if x + 32 * k < 16 * n]


# instrument: {step: velocity 0..1}: the size and the opacity of what it draws go with how loud it is
PAT = {
    0: {s: (1.0 if s % 8 == 0 else 0.7 if s % 4 == 0 else 0.45) for s in bars([0, 4, 8, 12, 16, 20, 24, 27, 28])},
    1: {s: 0.9 for s in bars([8, 30])},
    2: {s: v for s, v in zip(bars([11, 13, 29]), [0.6, 1.0, 0.8] * 3)},
    3: {s: 0.9 for s in bars([12, 28])},
    4: {s: (1.0 if s % 8 == 4 else 0.35) for s in bars([4, 12, 20, 28, 31, 7, 23])},   # with ghost notes
    5: {s: (0.9 if s % 4 == 0 else 0.4) for s in bars([0, 2, 4, 6, 8, 10, 12, 16, 18, 20, 22, 24, 26])},
    6: {s: 0.8 for s in bars([14, 30])},
    7: {s: 1.0 for s in bars([0, 16])},
    8: {s: 0.8 for s in bars([15, 23])},
    9: {16: 1.0},               # the riser: from step 16 to 32
    10: {s: (1.0 if s % 8 == 0 else 0.6) for s in bars([0, 3, 6, 10, 13, 16, 19, 22, 26, 29])},
}
# the Performance FX on the steps (as recorded with EDIT + REC): name, from step, to step
FX = [("LP SWEEP", 4, 8), ("WARBLE", 10, 14), ("ROLL", 14, 16), ("LO-RATE", 18, 22), ("SHUFFLE", 22, 24),
      ("DELAY THROW", 24, 28), ("TAPE STOP", 28, 32), ("HP", 34, 38), ("CRUSH", 38, 40), ("FEEDBACK", 40, 44),
      ("REPEAT 8", 44, 46), ("DRIVE", 46, 48)]


def since(inst, f):
    """frames since the instrument's last hit (a large number: none yet)"""
    s = [h * STEP_F for h in PAT[inst] if h * STEP_F <= f]
    return f - max(s) if s else 999


def vel(inst, f):
    """the last hit's velocity"""
    s = [h for h in PAT[inst] if h * STEP_F <= f]
    return PAT[inst][max(s)] if s else 0.0


def loud(inst, f, frames):
    """how loud the instrument is now: its velocity under its envelope; sizes and opacities go by it"""
    return vel(inst, f) * env(since(inst, f), frames)


def env(n, frames):
    return math.exp(-n / frames) if n < 999 else 0.0


def layer():
    im = Image.new("RGBA", (mock.W, mock.H), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def put(img, lay, alpha):
    """a layer over the picture at an opacity (0..1): on the FM-1 a blend of the colour into the background as it is
    drawn (the canvas knows what is under it), not a second frame"""
    a = lay.getchannel("A").point(lambda v: int(v * max(0.0, min(1.0, alpha))))
    lay.putalpha(a)
    img.alpha_composite(lay)


def col(c, a):
    return c + (255,) if a > 0 else (0, 0, 0, 0)


def draw_frame(f):
    img = Image.new("RGBA", (mock.W, mock.H), BG + (255,))
    d = ImageDraw.Draw(img)
    # ------------------------------------------------------------------- the interface, under the stage
    header(d, 0, "BREACHING BLACKWALL", RED, seed=11)
    play = (f // STEP_F) % 16
    memory(d, mock.KICK_STEPS, play=play)
    k_loud = loud(0, f, 4)
    duck = 1 - 0.3 * k_loud                            # the others shrink with the kick (the sidechain)
    # ------------------------------------------------------------------- 808: a slow red swell
    e = loud(1, f, 14)
    if e > 0.03:
        lay, ld = layer()
        r = (50 + 40 * e) * duck
        ld.ellipse([CX - r * 1.5, CY - r * 0.75, CX + r * 1.5, CY + r * 0.75], outline=RED + (255,), width=1 + int(3 * e))
        put(img, lay, 0.3 + 0.7 * e)
    # ------------------------------------------------------------------- RISER: the curtain from the floor
    s16 = f / STEP_F % 32
    if 16 <= s16:
        t = (s16 - 16) / 16
        top = 200 - 150 * t
        lay, ld = layer()
        r = random.Random(f)
        for _ in range(int(60 + 260 * t)):
            y = r.uniform(top, 200)
            ld.point((r.randint(0, 239), int(y)), fill=(YELLOW if y < top + 6 else RED) + (255,))
        ld.line([(0, int(top)), (239, int(top))], fill=CYAN + (255,))
        put(img, lay, 0.25 + 0.75 * t)                 # louder as it climbs: more opaque
    # ------------------------------------------------------------------- BASS: the floor, opened by the kick
    e = loud(10, f, 8)
    nh = 1 + int(4 * max(e, k_loud))
    amp = (0.3 + 0.8 * e) * duck

    def saw(ph):
        return sum(math.sin(k * ph) / k for k in range(1, nh + 1)) * 0.6

    lay, ld = layer()
    pts = [(CX + saw(i / 160 * 2 * math.pi) * 70 * amp, 160 + saw(2 * i / 160 * 2 * math.pi + f * 0.15) * 24 * amp)
           for i in range(161)]
    ld.line(pts, fill=CYAN + (255,), width=1 if e < 0.6 else 2)
    put(img, lay, 0.35 + 0.65 * e)
    # ------------------------------------------------------------------- TOM: drops falling to the floor
    n, e = since(2, f), vel(2, f)
    if n < 14:
        lay, ld = layer()
        for x in (60, 180):
            y = 50 + n * 8
            ld.line([(x, y - 4 - 8 * e), (x, y)], fill=(YELLOW if n < 3 else RED) + (255,), width=1 + int(2 * e))
            if y > 150:
                w = (y - 150) * (0.5 + e)
                ld.ellipse([x - w, 158, x + w, 164], outline=RED + (255,))
        put(img, lay, e * env(n, 10) + 0.2)
    # ------------------------------------------------------------------- KICK: the core and its rings
    lay, ld = layer()
    r0 = 9 + 18 * k_loud
    ld.ellipse([CX - r0, CY - r0, CX + r0, CY + r0], outline=CYAN + (255,), width=1 + int(2 * k_loud))
    ld.ellipse([CX - 3, CY - 3, CX + 3, CY + 3], fill=(YELLOW if k_loud > 0.5 else CYAN) + (255,))
    n, v = since(0, f), vel(0, f)
    ring = []
    for k in range(3):
        rr = (n - k * 2) * 9 * (0.6 + 0.5 * v)         # a louder kick: its rings go further
        if 0 < rr < 170:
            c = YELLOW if rr < 40 else RED
            ld.ellipse([CX - rr, CY - rr * 0.6, CX + rr, CY + rr * 0.6], outline=c + (int(255 * max(0.15, 1 - rr / 170)),))
            ring.append(rr)
    put(img, lay, 0.5 + 0.5 * v)
    # ------------------------------------------------------------------- the hats: sparks riding the kick's ring
    for inst, count, c in ((5, 3, YELLOW), (6, 6, CYAN), (7, 10, WHITE)):
        e = loud(inst, f, 3 if inst == 5 else 10)
        if e < 0.06:
            continue
        lay, ld = layer()
        rr = (ring[0] if ring else 40) * duck
        for k in range(count):
            a = k * 2 * math.pi / count + f * 0.12 * (1 + inst - 5)
            x, y = CX + rr * math.cos(a), CY + rr * 0.6 * math.sin(a)
            sz = 1 + int(4 * e)                          # louder: bigger sparks
            ld.line([(x - sz, y), (x + sz, y)], fill=c + (255,))
            ld.line([(x, y - sz), (x, y + sz)], fill=c + (255,))
        put(img, lay, 0.3 + 0.7 * e)
    # ------------------------------------------------------------------- CLAP: bars across, over everything
    n, v = since(3, f), vel(3, f)
    if n < 8:
        lay, ld = layer()
        for k in range(4):
            if n >= k:
                x = 20 + k * 58
                h = int(220 * v * env(n - k, 3))
                ld.rectangle([x, 120 - h // 2, x + 2 + int(6 * v), 120 + h // 2],
                             outline=(YELLOW if n - k < 2 else RED) + (255,))
        put(img, lay, v)
    # ------------------------------------------------------------------- SNARE: the wires, header and cells too
    n, v = since(4, f), vel(4, f)
    e = v * env(n, 4)
    if e > 0.06:
        lay, ld = layer()
        r = random.Random(n + 31)
        for _ in range(int(90 * e)):
            x, y = r.randint(0, 236), r.randint(0, 236)
            ln = 2 + int(8 * v)                          # a ghost note: short strokes, a hit: long ones
            ld.line([(x, y), (x + ln, y - ln // 3)], fill=(YELLOW if n < 2 else RED) + (255,))
        put(img, lay, 0.25 + 0.75 * e)
    # ------------------------------------------------------------------- the codes, lit as they hit
    x = 8
    for i in range(11):
        if i and GROUP[i] != GROUP[i - 1]:
            x += 6
        e = loud(i, f, 3)
        if e > 0.4:
            d.rectangle([x - 1, 184, x + 15, 196], fill=YELLOW)
            text(d, x + 7, 183, CODE[i], "T", BG, "ma")
        else:
            text(d, x + 7, 183, CODE[i], "T", RED if e > 0.12 else (CYAN if i == 0 else RED_DD), "ma")
        x += 19
    # ------------------------------------------------------------------- LO-FI: the frame torn
    n = since(8, f)
    if n < 3:
        r = random.Random(f * 7)
        for _ in range(int(3 + 4 * vel(8, f))):
            y0 = r.randint(0, 220)
            h = r.randint(3, 14)
            band = img.crop((0, y0, 240, y0 + h))
            img.paste(band, (r.choice((-1, 1)) * r.randint(6, 30), y0))
    return img.convert("RGB")


# ---------------------------------------------------------------------- the Performance FX on the whole picture ---
# Each is one the FM-1 can do without a second frame in RAM: rows or tiles moved as they are sent to the screen,
# the geometry bent before it is drawn, or a colour rule. (On the mock-up they are done to the finished picture.)
def fx_at(f):
    s = f / STEP_F
    for name, a, b in FX:
        if a <= s < b:
            return name, (s - a) / (b - a)
    return None, 0.0


def apply_fx(img, name, t, f, past):
    w, h = img.size
    if name == "LO-RATE":                              # fewer, bigger pixels
        k = 4
        return img.resize((w // k, h // k), Image.NEAREST).resize((w, h), Image.NEAREST)
    if name == "CRUSH":                                # fewer colours: 2 bits a channel
        return img.point(lambda v: (v >> 6) * 85)
    if name == "DRIVE":                                # pushed and clipped towards red and yellow
        r, g, b = img.split()
        return Image.merge("RGB", (r.point(lambda v: min(255, v * 2)), g.point(lambda v: min(255, int(v * 1.4))),
                                   b.point(lambda v: v // 2)))
    if name in ("LP SWEEP", "LP"):                     # darker and softer as the filter closes (every other row dark)
        k = 0.85 - 0.6 * t if name == "LP SWEEP" else 0.5
        out = img.point(lambda v: int(v * k))
        px = out.load()
        for y in range(0, h, 2):
            for x in range(w):
                c = px[x, y]
                px[x, y] = (c[0] // 2, c[1] // 2, c[2] // 2)
        return out
    if name in ("HP", "HP SWEEP"):                     # the outlines only: a pixel lit where its neighbour is not
        src = img.load()
        out = Image.new("RGB", (w, h), BG)
        px = out.load()
        for y in range(1, h):
            for x in range(1, w):
                a, b, c = src[x, y], src[x - 1, y], src[x, y - 1]
                if abs(sum(a) - sum(b)) + abs(sum(a) - sum(c)) > 160:
                    px[x, y] = CYAN
        return out
    if name == "WARBLE":                               # the rows swayed by a slow wave
        out = Image.new("RGB", (w, h), BG)
        for y in range(h):
            dx = int(7 * math.sin(y * 0.07 + f * 0.6))
            out.paste(img.crop((0, y, w, y + 1)), (dx, y))
        return out
    if name in ("ROLL", "ROLL TRIPLET"):               # the stage's middle band repeated down it, the newest on top
        band = img.crop((0, 90, w, 120))
        out = img.copy()
        for k, y in enumerate((40, 70, 120, 150)):
            if (f + k) % 2:
                out.paste(band, (0, y))
        return out
    if name in ("REPEAT 8", "REPEAT 6"):               # the frames of an eighth held and played again
        return past[-((f % 6) + 1)] if len(past) > 6 else img
    if name == "SHUFFLE":                              # 4 x 4 tiles swapped, a new order each step
        r = random.Random(f // STEP_F)
        tiles = [(x, y) for y in range(0, h, 60) for x in range(0, w, 60)]
        order = tiles[:]
        r.shuffle(order)
        out = img.copy()
        for (sx, sy), (dx, dy) in zip(tiles, order):
            out.paste(img.crop((sx, sy, sx + 60, sy + 60)), (dx, dy))
        return out
    if name == "DELAY THROW":                          # echoes: the frames before, to the right and fainter
        out = img.copy()
        for k, (lag, a) in enumerate(((6, 0.45), (12, 0.25))):
            if len(past) > lag:
                ghost = Image.blend(Image.new("RGB", (w, h), BG), past[-lag], a)
                g = Image.new("RGB", (w, h), BG)
                g.paste(ghost, (8 * (k + 1), 0))
                out = Image.composite(out, g, out.convert("L").point(lambda v: 255 if v > 30 else 0))
        return out
    if name == "FEEDBACK":                             # the last frame, a little bigger, under this one
        if past:
            big = past[-1].resize((int(w * 1.08), int(h * 1.08))).crop((10, 10, 10 + w, 10 + h))
            big = Image.blend(Image.new("RGB", (w, h), BG), big, 0.7)
            return Image.composite(img, big, img.convert("L").point(lambda v: 255 if v > 30 else 0))
        return img
    if name == "TAPE STOP":                            # the picture sags and darkens as the tape slows
        out = Image.new("RGB", (w, h), BG)
        for y in range(h):
            sy = int(y - t * t * 60 * (y / h))
            if 0 <= sy < h:
                out.paste(img.crop((0, sy, w, sy + 1)), (0, y))
        return out.point(lambda v: int(v * (1 - 0.7 * t)))
    return img


def fx_tag(img, name):
    d = ImageDraw.Draw(img)
    tw = d.textlength(name, font=mock.FONT["T"])
    d.rectangle([236 - tw - 8, 26, 236, 38], fill=YELLOW)
    text(d, 232, 25, name, "T", BG, "ra")
    return img


def main():
    mock.use(sys.argv[1] if len(sys.argv) > 1 else "cyber-lite")
    mock.OUT.mkdir(exist_ok=True)
    frames, past = [], []
    for f in range(STEPS * STEP_F):
        name, t = fx_at(f)
        if name == "TAPE STOP":                        # the tape slowing: time itself slows
            raw = draw_frame(int((28 * STEP_F) + (f - 28 * STEP_F) * (1 - 0.6 * t)))
        else:
            raw = draw_frame(f)
        out = apply_fx(raw, name, t, f, past) if name else raw
        past.append(out if name in ("REPEAT 8", "REPEAT 6") else raw)
        frames.append(fx_tag(out.copy(), name) if name else out)
    big = [im.resize((480, 480), Image.NEAREST) for im in frames]
    big[0].save(mock.OUT / "home_beat.gif", save_all=True, append_images=big[1:], duration=42, loop=0)
    pick = [12, 28, 42, 54, 63, 78, 88, 105, 115, 124, 134, 140]
    s = Image.new("RGB", (4 * 248 + 8, 3 * 248 + 8), (24, 24, 24))
    for i, k in enumerate(pick):
        s.paste(frames[k], (8 + (i % 4) * 248, 8 + (i // 4) * 248))
    s.save(mock.OUT / "home_frames.png")
    print(mock.OUT / "home_beat.gif")


if __name__ == "__main__":
    main()
