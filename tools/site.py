#!/usr/bin/env python3
"""Make PO-77's site (the front page, the web installer with m-bootloader, the package) from a release build:

    python3 tools/release.py X.Y               # the package in every set of themes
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
shutil.copy(app / "site" / "START-INSTALLER.bat", out)   # Windows: serves the site on localhost, opens the installer
variants = sorted((app / "build").glob(f"po-77-{version}-*.fwsc"))   # the other sets of themes (tools/release.py)
for v in variants:
    shutil.copy(v, out / "firmware" / v.name)
if len(variants) != 6:
    print(f"warning: {len(variants)} of the 6 theme sets beside the full package: run tools/release.py {version} first")
if stand_in:
    shutil.rmtree(out / "emu")
    print("(no emu/: the browser emulator is not built)")
