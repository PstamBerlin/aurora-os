#!/bin/sh
# Friends' mailbox (src/near/mailbox.sql) in a real PostgreSQL, asked as a console would be: as the role "anon", which
# is all that Supabase's public key is. mailbox-test.sh DATABASE: an empty one, that psql reaches as its owner.
set -eu
db=$1 here=$(dirname "$0") bad=0
sql() { psql -X -q -t -A -v ON_ERROR_STOP=1 -d "$db" -c "$1"; }
anon() { psql -X -q -t -A -v ON_ERROR_STOP=1 -d "$db" -c "set role anon" -c "$1" 2>&1 || :; }
is() { if [ "$1" != "$2" ]; then echo "FAILED: $3: '$1', not '$2'"; bad=1; fi; }
refused() { case $1 in *"permission denied"*) ;; *) echo "FAILED: $2: '$1'"; bad=1 ;; esac; }

sql "do \$\$ begin create role anon nologin; exception when duplicate_object then null; end \$\$"
sql "do \$\$ begin create role authenticated nologin; exception when duplicate_object then null; end \$\$"
# (twice: running it again must do no harm)
for i in 1 2; do psql -X -q -v ON_ERROR_STOP=1 -d "$db" -f "$here/../src/near/mailbox.sql" 2>/dev/null; done

a=0123456789abcdef0123456789abcdef b=ffffffffffffffffffffffffffffffff
is "$(anon "select letter_put('$a', 'AAAA')")" ok "a letter is taken"
is "$(anon "select letter_put('$b', 'BBB=')")" ok "another mailbox's, too"
is "$(anon "select letter_put('$a', 'CC==')")" ok "and a second one"
one=$(sql "select min(id) from letters") two=$(sql "select max(id) from letters where box = '$b'") three=$(sql "select max(id) from letters")
is "$(anon "select letters_take('$a')")" "$one $a AAAA;$three $a CC==" "only this mailbox's letters, the oldest first"
is "$(anon "select letters_take('$b,$a')")" "$one $a AAAA;$two $b BBB=;$three $a CC==" "several mailboxes at once"
is "$(anon "select letters_take('')")$(anon "select letters_take('%')")$(anon "select letters_take(null)")" "" "no address, no letters"
for wrong in "'$a', 'has a space'" "'short', 'AAAA'" "'$a', ''" "null, null" "'$a', repeat('A', 90001)" "'$a', 'A;1 $b x'"; do
	is "$(anon "select letter_put($wrong)")" no "not a letter: $wrong"
done
refused "$(anon "select * from letters")" "the table can't be read"
refused "$(anon "insert into letters (box, letter) values ('$a', 'x')")" "or written to"
refused "$(anon "delete from letters")" "or emptied"
refused "$(anon "select letters_old()")" "or tidied from outside"

anon "select letters_done('$one $b;$two $a;;rubbish;99999999999999999999 $a')" >/dev/null
is "$(sql "select count(*) from letters")" 3 "a number with the wrong address deletes nothing"
anon "select letters_done('$one $a;$two $b')" >/dev/null
is "$(sql "select letter from letters")" "CC==" "what was read is deleted, and nothing else"
sql "update letters set at = now() - interval '29 days'"
is "$(anon "select letters_take('$a')")" "$three $a CC==" "after 29 days it is still there"
sql "update letters set at = now() - interval '31 days'"
is "$(anon "select letters_take('$b')")$(sql "select count(*) from letters")" 0 "after 31 it is gone, whoever asks for what"

sql "insert into letters (box, letter) select '$a', 'AAAA' from generate_series(1, 200)"
is "$(anon "select letter_put('$a', 'AAAA')")$(anon "select letter_put('$b', 'AAAA')")" fullok "a full mailbox takes no more, others do"
is "$(anon "select length(letters_take('$a')) - length(replace(letters_take('$a'), ';', ''))")" 9 "ten letters at once"
sql "insert into letters (box, letter) select md5(n::text), 'AAAA' from generate_series(1, 4000) n"
is "$(anon "select letter_put('$b', 'AAAA')")" full "and there is an end to all of them together"
[ $bad = 0 ] && echo "mailbox-test: all checks passed"
exit $bad
