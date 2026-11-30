#!/bin/sh
# Build PO-77: ./build.sh            the firmware: app/build/po-77.fwsc
#              ./build.sh --host     the host simulator, then run the tests (those for the build's sound pack:
#                                    app/tests/*.txt, and app/tests/<pack>/*.txt)
# Needs JieLi's Linux toolchain (JIELI_TOOLCHAIN, default ~/.jieli/toolchain) and the AC79 SDK (AC79_SDK); see
# base/README.md and docs/design/status-dev-setup.md.
set -e
cd "$(dirname "$0")"
# the screen's font: Rajdhani (app/fonts, SIL OFL), fm1-base's "rajdhani" set (base/tools/gen_font.py)
export X0X_FONTSET=rajdhani X0X_FONT_DIRS="$PWD/app/fonts"
# the themes in the build: PO77_THEMES="constellation,lamplight,cyber" (any of them; unset: all), into
# app/build/po77_themes.h (app/themes/themes.c)
mkdir -p app/build
python3 - "${PO77_THEMES:-constellation,lamplight,cyber}" > app/build/po77_themes.h.new <<'PY'
import sys
want = [t.strip() for t in sys.argv[1].split(",") if t.strip()]
known = ["constellation", "lamplight", "cyber"]
bad = [t for t in want if t not in known]
if bad or not want:
    sys.exit(f"PO77_THEMES: {', '.join(bad) or 'none'}? (any of {', '.join(known)})")
print("/* written by build.sh from PO77_THEMES */")
for t in known:
    print(f"#define PO77_THEME_{t.upper()} {int(t in want)}")
PY
cmp -s app/build/po77_themes.h.new app/build/po77_themes.h 2>/dev/null && rm app/build/po77_themes.h.new ||
    mv app/build/po77_themes.h.new app/build/po77_themes.h
# the sound pack in the build: PO77_SOUND="classic" (the default) or "perface" (one of them: app/sound/packs/), into
# app/build/po77_sound.h (app/dsp/drum.c)
python3 - "${PO77_SOUND:-classic}" > app/build/po77_sound.h.new <<'PY'
import sys
known = ["classic", "perface"]
want = sys.argv[1].strip().lower()
if want not in known:
    sys.exit(f"PO77_SOUND: {want or 'none'}? (one of {', '.join(known)})")
print("/* written by build.sh from PO77_SOUND */")
print(f"#define PO77_SOUND {want.upper()}")
PY
cmp -s app/build/po77_sound.h.new app/build/po77_sound.h 2>/dev/null && rm app/build/po77_sound.h.new ||
    mv app/build/po77_sound.h.new app/build/po77_sound.h
if [ "$1" = "--host" ]; then
    python3 base/tools/build.py --host app
    for t in app/tests/*.txt app/tests/"${PO77_SOUND:-classic}"/*.txt; do
        [ -f "$t" ] || continue
        case "$t" in *accel*) PO77_ACCEL=1 app/build/host/po-77_host "$t" app/build/host ;;
                     *) app/build/host/po-77_host "$t" app/build/host ;; esac
    done
else
    AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}" JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}" \
        python3 base/tools/build.py --no-ble app "$@"
fi
