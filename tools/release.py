#!/usr/bin/env python3
"""Build a release of PO-77 in every sound pack and every set of themes the installer offers:

    python3 tools/release.py X.Y               # then: python3 tools/site.py X.Y

app/build/po-77-X.Y.fwsc is CLASSIC with every theme; po-77-X.Y-constellation.fwsc, po-77-X.Y-constellation-lamplight.fwsc
... each set of them (build.sh PO77_THEMES); po-77-X.Y-perk.fwsc, po-77-X.Y-perk-constellation.fwsc ... the same
with the PERK pack (build.sh PO77_SOUND; app/sound/packs/). The installer (app/site/install_app.js) picks one of
these files: a sound pack (one) and the themes (any)."""
import itertools
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
THEMES = ["cyber", "constellation", "lamplight"]   # (the order of the names, as the installer joins them; CYBER the default)
SOUNDS = ["classic"]                # (0.42.7: one; every firmware has every instrument. The first: no word for it
                                    # in the names; build.sh PO77_SOUND=perk still builds PERK's starting kit)

if len(sys.argv) != 2:
    sys.exit(__doc__)
version = sys.argv[1]
out = ROOT / "app" / "build"


def name(sound, themes):
    parts = ([] if sound == SOUNDS[0] else [sound]) + ([] if len(themes) == len(THEMES) else list(themes))
    return f"po-77-{version}{''.join('-' + p for p in parts)}.fwsc"


def build(sound, themes):
    env = {**os.environ, "PO77_THEMES": ",".join(themes), "PO77_SOUND": sound}
    subprocess.run([str(ROOT / "build.sh"), "--release", version], env=env, check=True, capture_output=True)
    dst = out / name(sound, themes)
    if dst.name != f"po-77-{version}.fwsc":
        shutil.copy(out / f"po-77-{version}.fwsc", dst)
    print(f"{dst.name}  {dst.stat().st_size} B")


sets = [s for n in range(len(THEMES) - 1, 0, -1) for s in itertools.combinations(THEMES, n)] + [tuple(THEMES)]
for sound in reversed(SOUNDS):         # (CLASSIC with every theme last: po-77-X.Y.fwsc stays it)
    for themes in sets:
        build(sound, themes)
