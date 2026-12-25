#!/bin/sh
# The packed Chalkboard mini in a Debian that has no WebKit and none of its libraries: what the folder brings is
# all there is, as on the handheld. The same script as the build's check.
#   sh browser/packed-test.sh <the pack> <folder for what it makes>      (from the repository's top)
set -e
PACK=$1
OUT=$2
mkdir -p "$OUT/run" "$OUT/data" "$OUT/shots"
sed "s|PAGE|$PWD/browser/tests|" browser/tests/script.txt > "$OUT/script.txt"
export CHALKBOARD_ASSETS="$PWD/system/rootfs/usr/share/banana/themes/aurora" CHALKBOARD_DATA="$OUT/data" CHALKBOARD_CACHE="$OUT/run"
export CHALKBOARD_LOG="$OUT/log.txt"
sh "$PACK/Chalkboard mini.sh" --script "$OUT/script.txt" --out "$OUT/shots/" | tee "$OUT/check.txt" || { cat "$OUT/log.txt"; exit 1; }
grep -q 'all checks passed' "$OUT/check.txt" || { tail -40 "$OUT/log.txt"; echo "FAIL: the packed Chalkboard mini's check"; exit 1; }
echo "ok: the pack runs with nothing but itself"
