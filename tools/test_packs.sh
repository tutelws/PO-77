#!/bin/sh
# The sound packs' saves across firmwares: a project made under CLASSIC, opened under PERK, back under CLASSIC
# and PERK again, nothing of it lost (app/tests/packs/: each step's flash the next one's); and 0.42.1's saves (one
# pack per firmware then: legacy_0421.bin.gz). Builds the host simulator twice (it is left built for PERK:
# ./build.sh --host after it, for CLASSIC's).
set -e
cd "$(dirname "$0")/.."
mkdir -p app/build/packs
gunzip -c app/tests/packs/legacy_0421.bin.gz > app/build/packs/legacy_0421.bin
for pack in classic perk; do
    PO77_SOUND=$pack ./build.sh --host > /dev/null 2>&1
    cp app/build/host/po-77_host app/build/packs/host_$pack
done
for t in app/tests/packs/*.txt; do
    case "$t" in *classic*) h=app/build/packs/host_classic ;; *) h=app/build/packs/host_perk ;; esac
    echo "== $t"
    "$h" "$t" app/build/packs > app/build/packs/log.txt 2>&1 || { grep FAIL app/build/packs/log.txt; exit 1; }
done
echo "sound packs: the saves go across"
