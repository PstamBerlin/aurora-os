#!/bin/sh
# aurora-colours: the themes for RetroArch's and PPSSPP's menus have the home screen's colours (ui/src/aurora/look.h).
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
fail=0
bad() { echo "FAIL $*"; fail=1; }
n=0
for look in "" -cozy -night -clear; do
    echo "aurora_look = $look" > "$T/s"
    for k in retroarch ppsspp; do AURORA_SETTINGS=$T/s sh "$R/system/rootfs/usr/libexec/banana/aurora-colours" $k "$T/$k" || bad "$k in look '$look'"; done
    # value, paper, dot, tab, card, line, ink, soft, accent, onAccent
    set -- $(grep "^	{\"$look\", 0x" "$R/ui/src/aurora/look.h" | sed 's/0xff//g; s/[{},]/ /g; s/""/none/')
    [ $# -ge 11 ] || { bad "look.h has no look '$look'"; continue; }
    has() { grep -qx "$2" "$T/$1" || bad "$1 in look '$look': $2"; n=$((n + 1)); }
    has retroarch "rgui_bg_dark_color = \"0xE0$2\""
    has retroarch "rgui_entry_normal_color = \"0xFF$7\""
    has retroarch "rgui_entry_hover_color = \"0xFF$9\""
    has retroarch "rgui_border_light_color = \"0xE0$6\""
    has ppsspp "BackgroundColor = \"#$2FF\""
    has ppsspp "ItemStyleBg = \"#$5D0\""
    has ppsspp "ItemStyleFg = \"#$7FF\""
    has ppsspp "ItemDisabledStyleFg = \"#$8A0\""
    has ppsspp "ItemFocusedStyleFg = \"#${10}FF\""
done
touch -t 202001010000 "$T/ppsspp"; AURORA_SETTINGS=$T/s sh "$R/system/rootfs/usr/libexec/banana/aurora-colours" ppsspp "$T/ppsspp"
[ -n "$(find "$T/ppsspp" -newer "$R/README.md")" ] && bad "a theme that didn't change is written again"
[ $n = 36 ] || bad "only $n colours were compared"
[ $fail = 0 ] && echo "aurora colours: all checks passed"
exit $fail
