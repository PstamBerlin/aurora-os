#!/bin/sh
# banana-ui-session: our menu starts, and when BananaOS's is there instead.
S=$(cd "$(dirname "$0")/.." && pwd)/rootfs/usr/bin/banana-ui-session
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
fail=0
mkdir -p "$T/usr/bin" "$T/data/banana" "$T/run/banana"
printf '#!/bin/sh\necho old >> %s/ran\n' "$T" > "$T/usr/bin/banana-ui"
menu() { printf '#!/bin/sh\necho new >> %s/ran\nexit %s\n' "$T" "$1" > "$T/usr/bin/aurora-menu"; chmod +x "$T/usr/bin/"*; }
run() { rm -f "$T/ran"; AURORA_ROOT=$T sh -c 'LOG=/dev/null; . /dev/stdin' <<END
$(sed -n '/^R=\$AURORA_ROOT/,$p' "$S")
END
}
check() { got=$(tr '\n' ' ' < "$T/ran" 2>/dev/null); [ "$got" = "$2" ] || { echo "FAIL $1: ran '$got', not '$2'"; fail=1; }; }

G=$T/data/banana/menu.running
menu 0;  run; check "the usual" "new "
rm -f "$G"; menu 1; run; check "ours fails twice" "new new old "
[ -e "$G" ] && { echo "FAIL the next boot doesn't try ours afresh"; fail=1; }
menu 0;  run; check "the next boot" "new "
[ "$(cat "$G")" = 1 ] || { echo "FAIL one start is counted"; fail=1; }
run; check "turned off without a press, once" "new "
run; check "and twice" "old "
run; check "ours again after that" "new "
: > "$T/data/banana/old-menu"; run; check "the card asks for the old one" "old "
rm "$T/data/banana/old-menu"
rm -f "$G"; : > "$G"; run; check "an empty count (the power went while it was written)" "new "
echo x > "$G"; run; check "nonsense in the count" "new "
[ $fail = 0 ] && echo "aurora session: all checks passed"
exit $fail
