#!/bin/sh
# One command for a fresh cloud sandbox (a new chat): the submodules, JieLi's toolchain, the AC79 SDK, Python's
# modules, then the host build and its tests. Safe to run again: whatever is there is kept.
#   tools/cloud_setup.sh            all of it (~2-4 min the first time)
#   tools/cloud_setup.sh --no-test  without the host build and tests
set -e
cd "$(dirname "$0")/.."
git submodule update --init --recursive --depth 1
if [ ! -d "$HOME/.jieli/toolchain/pi32" ]; then
    mkdir -p "$HOME/.jieli"
    curl -fsSL https://pkgman.jieliapp.com/s/linux-toolchain | tar -xJ -C "$HOME/.jieli"
    ln -sfn "$HOME/.jieli/$(ls "$HOME/.jieli" | grep '^jieli-linux-toolchains' | sort | tail -1)" "$HOME/.jieli/toolchain"
fi
[ -d "$HOME/fw-AC79_AIoT_SDK/.git" ] ||
    git clone -q --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git \
        "$HOME/fw-AC79_AIoT_SDK"
python3 -c 'import PIL, fontTools' 2>/dev/null || pip install -q --break-system-packages pillow fonttools
if [ "$1" != "--no-test" ]; then
    ./build.sh --host > /tmp/po77_host.log 2>&1 || { tail -30 /tmp/po77_host.log; exit 1; }
    echo "host: $(grep -c '^  ok' /tmp/po77_host.log) checks ok (log: /tmp/po77_host.log)"
fi
echo "ready: ./build.sh (device) / ./build.sh --host (simulator + tests)"
