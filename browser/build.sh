#!/bin/sh
# Chalkboard mini built, checked and packed inside Debian (the release whose WebKit it uses), for the handheld's kind
# of chip: the GitHub build runs this in a debian:trixie-slim container on an arm64 machine, from the repository's top.
#   sh browser/build.sh <folder for what it makes>
set -e
OUT=${1:-/tmp/chalkboard-mini}
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends build-essential cmake pkg-config libwpewebkit-2.0-dev libwpebackend-fdo-1.0-dev \
    libwayland-dev libdrm-dev libfreetype-dev libegl1 libgles2 libegl-mesa0 libgl1-mesa-dri glib-networking shared-mime-info xkb-data fonts-dejavu-core ca-certificates zip >/dev/null
cmake -S browser -B "$OUT/build" >/dev/null
# (what the compiler says is kept: the workflow shows its errors on the run's page)
cmake --build "$OUT/build" -j"$(nproc)" > "$OUT/build.log" 2>&1 || { cat "$OUT/build.log"; exit 1; }
tail -3 "$OUT/build.log"

# the check: a script presses the buttons and touches the bottom screen, the screens are kept as pictures. A container
# has no user namespaces for WebKit's sandbox, and nothing to protect in it either
mkdir -p "$OUT/run" "$OUT/data" "$OUT/shots"
sed "s|PAGE|$PWD/browser/tests|" browser/tests/script.txt > "$OUT/script.txt"
export XDG_RUNTIME_DIR="$OUT/run" WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1
export CHALKBOARD_ASSETS="$PWD/system/rootfs/usr/share/banana/themes/aurora" CHALKBOARD_DATA="$OUT/data" CHALKBOARD_CACHE="$OUT/run"
"$OUT/build/chalkboard-mini" --script "$OUT/script.txt" --out "$OUT/shots/" > "$OUT/check.txt" 2>&1 || echo "chalkboard-mini ended with $?" >> "$OUT/check.txt"
cat "$OUT/check.txt"
grep -q 'all checks passed' "$OUT/check.txt" || { echo "FAIL: Chalkboard mini's check"; exit 1; }

sh browser/package.sh "$OUT/build/chalkboard-mini" "$OUT/pack"
( cd "$OUT/pack" && zip -q -r "$OUT/Chalkboard-mini.zip" . )
ls -la "$OUT/Chalkboard-mini.zip"
