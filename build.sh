#!/bin/sh
# Build PO-77: ./build.sh            the firmware: app/build/po-77.fwsc
#              ./build.sh --host     the host simulator, then run the tests
# Needs JieLi's Linux toolchain (JIELI_TOOLCHAIN, default ~/.jieli/toolchain) and the AC79 SDK (AC79_SDK); see
# base/README.md and docs/design/status-dev-setup.md.
set -e
cd "$(dirname "$0")"
# the screen's font: Rajdhani (app/fonts, SIL OFL), fm1-base's "rajdhani" set (base/tools/gen_font.py)
export X0X_FONTSET=rajdhani X0X_FONT_DIRS="$PWD/app/fonts"
if [ "$1" = "--host" ]; then
    python3 base/tools/build.py --host app
    for t in app/tests/*.txt; do
        case "$t" in *accel*) PO77_ACCEL=1 app/build/host/po-77_host "$t" app/build/host ;;
                     *) app/build/host/po-77_host "$t" app/build/host ;; esac
    done
else
    AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}" JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}" \
        python3 base/tools/build.py --no-ble app "$@"
fi
