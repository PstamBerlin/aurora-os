#!/bin/sh
# sleep-mail, with stand-ins for the Wi-Fi hook, ip, pidof and aurora-near: when it is worth waking, that it waits for
# an address and for the end of the look, and that Wi-Fi is marked as on before the sleep whatever happens. As any user:
#   sh system/tests/sleep-mail-test.sh
cd "$(dirname "$0")/../.."
MAIL=$PWD/system/rootfs/usr/libexec/banana/sleep-mail
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
export SLEEP_MAIL_ROOT="$T" T
R=$T/run/banana
mkdir -p "$R/near" "$T/etc/banana/sleep.d" "$T/bin"
fail=0
check() { if [ "$1" = 0 ]; then echo "  ok: $2"; else echo "  FAIL: $2"; fail=1; fi; }
is() { [ "$1" = "$2" ]; check $? "$3"; [ "$1" = "$2" ] || echo "    '$1', not '$2'"; }
tab=$(printf '\t')

# the hook as it is: "post" takes the mark away, "pre" puts it back only when Wi-Fi was running
cat > "$T/etc/banana/sleep.d/10-wifi" <<'EOF'
#!/bin/sh
echo "$1" >> "$T/did"
case $1 in
post) rm -f "$T/run/banana/wifi-was-up"; [ -f "$T/no-network" ] || : > "$T/address" ;;
pre) rm -f "$T/address" ;;
esac
EOF
printf '#!/bin/sh\n[ -f "$T/address" ] && echo "    inet 192.0.2.7/24 scope global wlan0"\nexit 0\n' > "$T/bin/ip"
printf '#!/bin/sh\ncat "$T/near.pid" 2>/dev/null\n' > "$T/bin/pidof"
chmod +x "$T/bin/ip" "$T/bin/pidof" "$T/etc/banana/sleep.d/10-wifi"
# (the waiting made short: 40 half seconds are 40 hundredths)
printf '#!/bin/sh\nexec /bin/sleep 0.01\n' > "$T/bin/sleep"; chmod +x "$T/bin/sleep"
export PATH="$T/bin:$PATH"
# aurora-near: told to look, it has a new number a moment later
cat > "$T/near" <<'EOF'
#!/bin/sh
trap 'echo asked >> "$T/did"; [ -f "$T/no-mailbox" ] || { /bin/sleep 0.1; echo $(($(cat "$T/run/banana/near/looked" 2>/dev/null || echo 0) + 1)) > "$T/run/banana/near/looked"; }' USR1
while :; do /bin/sleep 0.02; done
EOF
sh "$T/near" & NEAR=$!; echo $NEAR > "$T/near.pid"
/bin/sleep 0.2

echo "is it worth waking for?"
state() { printf '%s\n' "$@" > "$R/near/state"; }
yes() { if sh "$MAIL" wanted; then check 0 "$1"; else check 1 "$1"; fi; }
no() { if sh "$MAIL" wanted; then check 1 "$1"; else check 0 "$1"; fi; }
: > "$R/wifi-was-up"
rm -f "$R/near/state"; no "Friends isn't running"
state "on${tab}1" "far${tab}1"; no "no friends"
state "on${tab}1" "far${tab}0" "friend${tab}ab${tab}Ada"; no "messages from far away are off"
state "on${tab}1" "far${tab}1" "friend${tab}ab${tab}Ada"; yes "a friend, and far away on"
state "on${tab}1" "far${tab}2" "friend${tab}ab${tab}Ada"; yes "the mailbox didn't answer last time"
rm "$R/wifi-was-up"; no "Wi-Fi was off before the sleep"
: > "$R/wifi-was-up"

echo "a look"
rm -f "$T/did"
sh "$MAIL" look; is $? 0 "it has looked"
is "$(tr '\n' ' ' < "$T/did")" "post asked pre " "Wi-Fi up, one look, Wi-Fi down"
[ -f "$R/wifi-was-up" ]; check $? "and Wi-Fi comes back when the lid opens"

echo "no network here"
rm -f "$T/did"; : > "$T/no-network"
sh "$MAIL" look; is $? 1 "it says so"
is "$(tr '\n' ' ' < "$T/did")" "post pre " "nobody was asked, and Wi-Fi is down again"
[ -f "$R/wifi-was-up" ]; check $? "still marked as on"
rm "$T/no-network"

echo "the mailbox doesn't answer"
rm -f "$T/did"; : > "$T/no-mailbox"
sh "$MAIL" look; is $? 1 "it gives up"
is "$(tr '\n' ' ' < "$T/did")" "post asked pre " "and Wi-Fi is down again"

echo "the lid opened meanwhile"
rm -f "$T/did"
sh "$MAIL" look & M=$!
for i in 1 2 3 4 5 6 7 8 9 10; do grep -q asked "$T/did" 2>/dev/null && break; /bin/sleep 0.05; done
kill $M; wait $M; is $? 1 "it leaves"
is "$(tr '\n' ' ' < "$T/did")" "post asked " "Wi-Fi is left as it is"
[ -f "$R/wifi-was-up" ]; check $? "for the wake's own hook to go on with"
kill $NEAR 2>/dev/null
exit $fail
