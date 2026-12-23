#!/bin/sh
# banana-ui-session's trial of aurora-menu: when it starts, and when the old menu comes back.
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

menu 0;  run; check "no try file" "old "
: > "$T/data/banana/try-aurora"
run; check "a trial, then power off" "new "
menu 10; run; check "Old menu" "new old "
menu 0;  run; check "the old menu stays until the next boot" "old "
rm "$T/run/banana/old-menu"; : > "$T/data/banana/try-aurora.running"
run; check "nothing reached it last time" "old "
[ -e "$T/data/banana/try-aurora" ] && { echo "FAIL the trial is still on"; fail=1; }
[ $fail = 0 ] && echo "aurora session: all checks passed"
exit $fail
