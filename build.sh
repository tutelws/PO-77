#!/bin/sh
# Build PO-DRM: ./build.sh            the firmware: app/build/po-drm.fwsc
#              ./build.sh --host     the host simulator, then run the tests
# Needs JieLi's Linux toolchain (JIELI_TOOLCHAIN, default ~/.jieli/toolchain) and the AC79 SDK (AC79_SDK); see
# base/README.md and docs/design/status-dev-setup.md.
set -e
cd "$(dirname "$0")"
if [ "$1" = "--host" ]; then
    python3 base/tools/build.py --host app
    for t in app/tests/*.txt; do app/build/host/po-drm_host "$t" app/build/host; done
else
    AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}" JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}" \
        python3 base/tools/build.py --no-ble app "$@"
fi
