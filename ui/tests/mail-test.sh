#!/bin/sh
# Aurora OS's Mail: aurora-mail against a pretend mail server on this machine (mail-server.py): logging in with a
# wrong and a right password, the inbox, a mail with a picture, an HTML mail, sending, and that the password is never
# written as it is.
#   mail-test.sh <aurora-mail> [work dir]
M=$1
T=${2:-$(mktemp -d)}
HERE=$(cd "$(dirname "$0")" && pwd)
fail=0
check() { if [ "$1" = "$2" ]; then echo "  ok: $3"; else echo "  FAIL: $3 (got '$1', want '$2')"; fail=1; fi; }
[ -x "$M" ] || { echo "mail-test.sh: no aurora-mail at $M"; exit 2; }
rm -rf "$T"; mkdir -p "$T/srv" "$T/card" "$T/out"
python3 -I "$HERE/mail-server.py" "$T/srv" &
SRV=$!
trap 'kill $SRV 2>/dev/null' EXIT
for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do [ -s "$T/srv/ports" ] && break; sleep 0.2; done
read -r IMAP SMTP < "$T/srv/ports" || { echo "FAIL: the pretend server didn't start"; exit 1; }
printf 'serial-for-the-test' > "$T/serial"
export AURORA_MAIL_DIR="$T/card" AURORA_MAIL_SERIAL="$T/serial"
export AURORA_MAIL_IMAP="imap://127.0.0.1:$IMAP" AURORA_MAIL_SMTP="smtp://127.0.0.1:$SMTP"

check "$("$M" status)" "account=" "no account at first"
check "$("$M" list)" "error: No mail account yet" "the inbox without an account says so"
check "$(printf 'test@example.com\nwrong\n' | "$M" login)" "error: The address or the app password wasn't accepted" "a wrong password is refused"
check "$([ -e "$T/card/mail.conf" ] && echo kept || echo none)" "none" "and nothing is kept of it"
check "$(printf 'not an address\nabcdefgh\n' | "$M" login)" "error: That isn't a mail address" "what isn't an address is refused"
# (an app password is typed as it is shown, in groups with blanks)
check "$(printf 'test@example.com\nabcd efgh\n' | "$M" login)" "ok" "the right password logs in"
check "$("$M" status)" "account=test@example.com" "the account is kept"
check "$(grep -c 'abcd' "$T/card/mail.conf" "$T/card/mail.key" 2>/dev/null | grep -vc ':0$')" "0" "the password is not in the card's files as it is"
check "$(grep -c '^password = v2:' "$T/card/mail.conf")" "1" "it is kept sealed"

"$M" list > "$T/out/list.txt"
check "$(wc -l < "$T/out/list.txt" | tr -d ' ')" "3" "the inbox has its three mails"
check "$(head -n 1 "$T/out/list.txt")" "$(printf '103\t0\t25 Dec 10:00\tshop@example.org\tAngebot \342\202\2545')" "newest first: new, its date, who, the subject read"
check "$(tail -n 1 "$T/out/list.txt")" "$(printf '101\t1\t24 Dec 18:30\tOma\tFrohe Weihnachten')" "the oldest last, already read"
check "$("$M" list 2 | wc -l | tr -d ' ')" "2" "only as many as asked for"

"$M" read 102 "$T/out/m102" > "$T/out/read.txt"
check "$(cat "$T/out/read.txt")" "" "a mail is read without a word"
check "$(sed -n 1p "$T/out/m102/mail.txt")" "$(printf 'from: J\303\274rgen <j@example.com>')" "who it is from"
check "$(grep -c '^Look at this\.$' "$T/out/m102/mail.txt")" "1" "its text"
check "$(grep '^file: ' "$T/out/m102/mail.txt" | cut -f 2,4)" "$(printf 'image/png\tdot.png')" "its picture is listed"
check "$(od -An -c -N 4 "$T/out/m102/2.png" | tr -d ' ')" '211PNG' "and saved under our name for it"
"$M" read 103 "$T/out/m103" >/dev/null
check "$(tail -n 3 "$T/out/m103/mail.txt" | tr '\n' '|')" "$(printf 'Nur heute||Alles f\303\274r \342\202\2545|')" "an HTML mail as text"
check "$("$M" read 999 "$T/out/none")" "error: That mail isn't there any more" "a mail that isn't there"
check "$("$M" read '1;x' "$T/out/none")" "error: Not a mail's number" "what isn't a number never reaches the server"

check "$(printf 'to: Oma <oma@example.com>\nsubject: Danke\nreply: <one@example.com>\n\nVielen Dank!\nHans\n' | "$M" send)" "ok" "a reply is sent"
check "$(grep -c '^X-Rcpt: <oma@example.com>' "$T/srv/sent-1.eml")" "1" "to the one it was for"
check "$(grep -c '^In-Reply-To: <one@example.com>' "$T/srv/sent-1.eml")" "1" "as an answer to that mail"
check "$(grep -c '^From: <test@example.com>' "$T/srv/sent-1.eml")" "1" "from the account"
check "$(printf 'to: nobody\nsubject: x\n\nx\n' | "$M" send)" "error: That isn't a mail address" "no address, nothing sent"
check "$(ls "$T/srv" | grep -c '^sent-')" "1" "one mail arrived in all"

# the card in another handheld (another serial number): the password doesn't open
printf 'another' > "$T/serial"
check "$("$M" list)" "error: The password doesn't open on this handheld: log in again" "the card in another handheld asks for the login again"
printf 'serial-for-the-test' > "$T/serial"
# an account whose server has no TLS is never spoken to
sed -i.bak 's|^imap = .*|imap = imap://mail.example.com|' "$T/card/mail.conf"
check "$("$M" list)" "error: The mail server's address has no TLS" "a server without TLS is refused"
check "$("$M" logout)" "ok" "logging out"
check "$("$M" status)" "account=" "forgets the account"
[ $fail = 0 ] && echo "mail-test.sh: all passed" || echo "mail-test.sh: FAILED"
exit $fail
