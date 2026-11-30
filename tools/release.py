#!/usr/bin/env python3
"""Build a release of PO-77 in every set of themes the installer offers:

    python3 tools/release.py X.Y               # then: python3 tools/site.py X.Y

app/build/po-77-X.Y.fwsc has every theme; po-77-X.Y-constellation.fwsc, po-77-X.Y-constellation-lamplight.fwsc ... each set of them
(build.sh PO77_THEMES). The installer's theme boxes (app/site/install_app.js) pick one of these files."""
import itertools
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
THEMES = ["constellation", "lamplight", "cyber"]

if len(sys.argv) != 2:
    sys.exit(__doc__)
version = sys.argv[1]
out = ROOT / "app" / "build"
for n in range(len(THEMES) - 1, 0, -1):    # the smaller sets first, every theme last (po-77-X.Y.fwsc stays it)
    for subset in itertools.combinations(THEMES, n):
        env = {**os.environ, "PO77_THEMES": ",".join(subset)}
        subprocess.run([str(ROOT / "build.sh"), "--release", version], env=env, check=True, capture_output=True)
        dst = out / f"po-77-{version}-{'-'.join(subset)}.fwsc"
        shutil.copy(out / f"po-77-{version}.fwsc", dst)
        print(f"{dst.name}  {dst.stat().st_size} B")
env = {**os.environ, "PO77_THEMES": ",".join(THEMES)}
subprocess.run([str(ROOT / "build.sh"), "--release", version], env=env, check=True, capture_output=True)
full = out / f"po-77-{version}.fwsc"
print(f"{full.name}  {full.stat().st_size} B  (every theme)")
