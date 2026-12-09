#!/usr/bin/env python3
"""Make PO-77's site (the front page, the web installer with m-bootloader, the package) from a release build:

    python3 tools/release.py X.Y               # the package in every sound pack and set of themes
    python3 tools/site.py X.Y [OUT_DIR]        # default app/build/site

fm1-base's tools/make_site.py, without the browser emulator when it is not built (tools/build.py app --web needs
Emscripten). Try it locally: python3 -m http.server -d app/build/site 8000, then http://localhost:8000/install/
(Web MIDI needs https or localhost)."""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "base" / "tools"))
import make_site  # noqa: E402

if len(sys.argv) < 2:
    sys.exit(__doc__)
version = sys.argv[1]
out = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "app" / "build" / "site"
app = ROOT / "app"
emu = app / "build" / "emu"
stand_in = not (emu / "app.wasm").exists()
if stand_in:                           # make_site wants the emulator; without it, a stand-in taken out again
    emu.mkdir(parents=True, exist_ok=True)
    (emu / "app.wasm").write_bytes(b"")
try:
    make_site.main(app, app / "build" / f"po-77-{version}.fwsc", version, out)
finally:
    if stand_in:
        shutil.rmtree(emu)
# PO-77's look over fm1-base's pages: its own front page (the manual), the installer restyled (app/site/po77.css,
# po77.js: the theme switch and the panel drawn beside the screens, with fm1-base's web/fm1panel.js)
site = app / "site"
(out / "index.html").write_text((site / "index.html").read_text(encoding="utf-8").replace("{{VERSION}}", version)
                                .replace("{{PKG}}", f"po-77-{version}.fwsc"), encoding="utf-8")
for f in ("po77.css", "po77.js"):
    shutil.copy(site / f, out / f)
shutil.copy(ROOT / "base" / "web" / "fm1panel.js", out / "fm1panel.js")
for f in (site / "fonts").iterdir():
    shutil.copy(f, out / "fonts" / f.name)
# the browser's icon (0.49): "77" in Rajdhani Bold on a chip, as CYBER's instrument tab: its dark cyan fill, a cyan
# edge, the top-right and bottom-left corners cut (app/themes/cyber.c cy_header); round it the page shows through
from PIL import Image, ImageDraw, ImageFont

CY_CYAN, CY_FILL, CY_YELLOW = (94, 246, 255), (17, 33, 36), (252, 238, 10)


def icon77(n):
    s = n * 4                          # (drawn 4x, then scaled down: smooth edges)
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    m, cut, edge = s * 0.03, s * 0.22, max(4, s // 20)
    chip = [(m, m), (s - m - cut, m), (s - m, m + cut), (s - m, s - m), (m + cut, s - m), (m, s - m - cut)]
    d.polygon(chip, fill=CY_FILL, outline=CY_CYAN, width=edge)
    size = s
    while True:                        # the largest that fits inside the edge
        f = ImageFont.truetype(str(app / "fonts" / "Rajdhani-Bold.ttf"), size)
        l, t, r, b = d.textbbox((0, 0), "77", font=f)
        if r - l <= s * 0.70 and b - t <= s * 0.62:
            break
        size -= max(1, s // 64)
    d.text(((s - (r - l)) / 2 - l, (s - (b - t)) / 2 - t), "77", font=f, fill=CY_YELLOW)
    return im.resize((n, n), Image.LANCZOS)


icon77(48).save(out / "favicon.ico", sizes=[(16, 16), (32, 32), (48, 48)])
icon77(32).save(out / "favicon-32.png")
icon77(180).save(out / "apple-touch-icon.png")
icon77(512).save(out / "icon-512.png")
inst = out / "install" / "index.html"
html = inst.read_text(encoding="utf-8")
HEAD = ('<script>try { var t = localStorage.getItem("po77-theme"); if (t) document.documentElement.dataset.theme = t; }'
        ' catch (e) {}</script>\n')
for mark, new in (('<html lang="en">', '<html lang="en" data-theme="cyber" data-base="../">'),
                  ("</head>", HEAD + '<link rel="icon" href="../favicon.ico" sizes="any">\n'
                              '<link rel="icon" type="image/png" href="../favicon-32.png">\n'
                              '<link rel="apple-touch-icon" href="../apple-touch-icon.png">\n'
                              '<link rel="stylesheet" href="../fonts/fonts.css">\n<link rel="stylesheet" href="../po77.css">\n'
                              '<script type="module" src="../po77.js"></script>\n</head>'),
                  ("<body>\n<main>", '<body class="po77 inst">\n<header class="bar"><a class="logo" href="../">PO-77 '
                   '<span class="stars" aria-hidden="true"><b class="k"></b><b class="c"></b><b class="h"></b><b class="l">'
                   '</b><b class="s"></b></span></a><div class="themepick" role="group" aria-label="The look of this site">'
                   '</div><nav aria-label="Site"><a href="../">Manual</a><a href="./" aria-current="page">'
                   'Install</a><a href="https://github.com/tutelws/PO-77">Source</a></nav></header>\n<main>')):
    if html.count(mark) != 1:
        raise SystemExit(f"install/index.html: {mark!r} is not there once (fm1-base's installer changed?)")
    html = html.replace(mark, new)
inst.write_text(html, encoding="utf-8")
shutil.copy(app / "site" / "START-INSTALLER.bat", out)   # Windows: serves the site on localhost, opens the installer

if stand_in:
    shutil.rmtree(out / "emu")
    print("(no emu/: the browser emulator is not built)")
