#!/bin/sh
# The sound packs' saves across firmwares: a project made under CLASSIC, opened under PERFACE, back under CLASSIC
# and PERFACE again, nothing of it lost (app/tests/packs/: each step's flash the next one's). Builds the host
# simulator twice (it is left built for PERFACE: ./build.sh --host after it, for CLASSIC's).
set -e
cd "$(dirname "$0")/.."
mkdir -p app/build/packs
for pack in classic perface; do
    PO77_SOUND=$pack ./build.sh --host > /dev/null 2>&1
    cp app/build/host/po-77_host app/build/packs/host_$pack
done
for t in app/tests/packs/*.txt; do
    case "$t" in *classic*) h=app/build/packs/host_classic ;; *) h=app/build/packs/host_perface ;; esac
    echo "== $t"
    "$h" "$t" app/build/packs > app/build/packs/log.txt 2>&1 || { grep FAIL app/build/packs/log.txt; exit 1; }
done
echo "sound packs: the saves go across"
