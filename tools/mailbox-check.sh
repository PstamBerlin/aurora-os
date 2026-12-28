#!/bin/sh
# Does a mailbox for Friends work (docs/MAILBOX.md)? mailbox-check.sh FILE: the file of two lines that goes on the card,
# the project's address and its publishable key. Puts a letter of its own into a mailbox made up for this, takes it out
# and deletes it. The key is neither shown nor given to curl on the command line, where other programs could see it.
set -u
file=${1:?mailbox-check.sh FILE}
[ -r "$file" ] || { echo "There is no file $file"; exit 1; }
url=$(sed -n 1p "$file" | tr -d '\r') key=$(sed -n 2p "$file" | tr -d '\r')
case $url in
	https://*.supabase.co | http://127.0.0.1:*) ;;
	*) echo "The first line has to be the project's address, https://....supabase.co, with nothing after it"; exit 1 ;;
esac
case $key in
	sb_secret_*) echo "STOP: that is the secret key. Take the publishable one (sb_publishable_...), and delete this file"; exit 1 ;;
	sb_publishable_*) ;;
	*) echo "The second line has to be the publishable key, sb_publishable_..."; exit 1 ;;
esac
case $key in *[!A-Za-z0-9_-]*) echo "There is something in the key that doesn't belong there"; exit 1 ;; esac

ask() { printf 'header = "apikey: %s"\n' "$key" | curl -sS -m 20 -K - -H 'Content-Type: application/json' -d "$2" "$url/rest/v1/rpc/$1" 2>&1; }
box=$(od -An -N16 -tx1 /dev/urandom | tr -d ' \n')
said=$(ask letter_put "{\"to_box\":\"$box\",\"what\":\"dGVzdA==\"}")
if [ "$said" != '"ok"' ]; then
	case $said in
		*PGRST202*) echo "The project answers, but the SQL file hasn't been run in it yet" ;;
		*"API key"*) echo "The project answers, but doesn't know this key" ;;
		'"full"') echo "The mailbox works, but is full" ;;
		*) echo "It doesn't work: $said" ;;
	esac
	exit 1
fi
said=$(ask letters_take "{\"boxes\":\"$box\"}")
id=$(printf %s "$said" | sed -n "s/^\"\([0-9][0-9]*\) $box dGVzdA==\"\$/\1/p")
[ -n "$id" ] || { echo "The letter went in, but didn't come out: $said"; exit 1; }
ask letters_done "{\"which\":\"$id $box\"}" >/dev/null
said=$(ask letters_take "{\"boxes\":\"$box\"}")
[ "$said" = '""' ] || { echo "The letter came out, but wasn't deleted: $said"; exit 1; }
# (and nobody can look at the table itself)
said=$(printf 'header = "apikey: %s"\n' "$key" | curl -sS -m 20 -K - -o /dev/null -w '%{http_code}' "$url/rest/v1/letters?select=id")
[ "$said" != 200 ] || { echo "STOP: everybody can read the table of letters. Run the SQL file again"; exit 1; }
echo "The mailbox works: a letter went in, came out and is deleted again"
