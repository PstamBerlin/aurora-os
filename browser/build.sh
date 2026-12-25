#!/bin/sh
# Chalkboard mini built and checked inside Debian (the release whose WebKit it uses), for the handheld's kind of
# chip: the GitHub build runs this in a debian:trixie-slim container on an arm64 machine, from the repository's top.
#   sh browser/build.sh <folder for what it makes>
set -e
OUT=${1:-/tmp/chalkboard-mini}
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends build-essential cmake pkg-config libwpewebkit-2.0-dev libwpebackend-fdo-1.0-dev \
    libwayland-dev fonts-dejavu-core ca-certificates >/dev/null
cmake -S browser -B "$OUT/build" >/dev/null
cmake --build "$OUT/build" -j"$(nproc)"
# the check: the test page drawn to a picture. A container has no user namespaces for WebKit's sandbox, and nothing
# to protect in it either
mkdir -p "$OUT/run"
export XDG_RUNTIME_DIR="$OUT/run" WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1
"$OUT/build/chalkboard-mini" --shot "file://$PWD/browser/tests/page.html" "$OUT/page.png" 640 480 | tee "$OUT/shot.txt"
# a page that was drawn has many colours (the bar's blend alone): a blank one has one
colours=$(sed -n 's/.* colours \([0-9]*\)$/\1/p' "$OUT/shot.txt")
[ "${colours:-0}" -ge 50 ] || { echo "FAIL: the page's picture has ${colours:-no} colours"; exit 1; }
echo "ok: the test page was drawn ($colours colours)"
