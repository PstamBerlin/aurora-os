#!/bin/sh
# Starlight's menu inside a game, in each emulator's own menu.c with our patch on it (what the image build compiles).
# Usage: sh system/tests/pause-menu-test.sh <folder with superdrastic/, bananads/ and bananafront/> [folder for pictures]
# Each of the three holds that emulator's src with the menu.c, lang.h (and menu.h, ra.h), and stb_truetype.h's folder.
set -eu
HERE=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
ROOT=$HERE/../..
SRC=${1:?pass the folder with the patched sources}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
export AURORA_PAUSE="$ROOT/system/rootfs/usr/share/banana/themes/aurora/pause"
FONTS=$ROOT/system/rootfs/usr/share/banana/themes/aurora/fonts
one() {
    m=$1
    "${CC:-cc}" -std=gnu11 -O2 -Wall -Wno-unused-function ${SAN:-} -DMENU="\"$SRC/$m/src/menu.c\"" -I"$ROOT/ui/pause" -I"$SRC/$m/src" \
        -I"$ROOT/ui/third_party" "$HERE/pause-menu-test.c" -o "$T/$m" -lm -lpthread
    pic=
    [ -z "${2:-}" ] || { mkdir -p "$2/$m"; pic=$2/$m; }
    # the fonts of this checkout: a console's own path isn't there
    BANANA_SETTINGS="$T/$m.conf" DSFLIP_MENU_FONT=$FONTS/Manrope-ExtraBold.ttf BANANADS_MENU_FONT=$FONTS/Manrope-ExtraBold.ttf \
        BANANAFRONT_MENU_FONT=$FONTS/Manrope-ExtraBold.ttf BANANAFRONT_MENU_FONT_REG=$FONTS/Manrope-Bold.ttf "$T/$m" $pic
}
# (all three at once: each says how it went in its own file, and is waited for)
all="superdrastic bananads bananafront"
for m in $all; do ( one "$m" "${2:-}" && : > "$T/$m.ok" ) > "$T/$m.log" 2>&1 & done
wait
bad=0
for m in $all; do printf '%s: ' "$m"; cat "$T/$m.log"; [ -f "$T/$m.ok" ] || bad=1; done
exit $bad
