-- Friends' mailbox: the server's side (docs/MAILBOX.md says how it is set up). For a Supabase project, or any PostgreSQL
-- with PostgREST before it. Run it once in the SQL editor; running it again changes nothing that is there.
--
-- A letter lies in a mailbox until the friend's console has it, and is deleted then, or after 30 days. The server can't
-- open letters, and a mailbox's address is 32 characters that only the two friends' consoles can work out. Nobody can
-- list the table or its addresses: the three functions below are all that can be asked, and who doesn't know an address
-- gets nothing from them.

create table if not exists public.letters (
	id bigint generated always as identity primary key,
	box text not null,
	letter text not null,
	at timestamptz not null default now()
);
create index if not exists letters_box on public.letters (box, id);
create index if not exists letters_at on public.letters (at);
alter table public.letters enable row level security;	-- (and no policy: closed)
revoke all on public.letters from public, anon, authenticated;

create or replace function public.letters_old() returns void language sql security definer set search_path = '' as $$
	delete from public.letters where at < now() - interval '30 days';
$$;

-- "ok", "full" (that mailbox has 200 letters, or all together 4000: with the longest letters that is 360 MB, and a free
-- project has 500), or "no" (not a letter of ours)
create or replace function public.letter_put(to_box text, what text) returns text
language plpgsql security definer set search_path = '' as $$
begin
	if to_box is null or what is null or length(what) > 90000 or to_box !~ '^[0-9a-f]{32}$' or what !~ '^[A-Za-z0-9+/]+=*$' then
		return 'no';
	end if;
	perform public.letters_old();
	if (select count(*) from public.letters l where l.box = to_box) >= 200 or (select count(*) from public.letters) >= 4000 then
		return 'full';
	end if;
	insert into public.letters (box, letter) values (to_box, what);
	return 'ok';
end $$;

-- the oldest ten letters of these mailboxes (addresses with commas between them): "number address letter;..."
create or replace function public.letters_take(boxes text) returns text
language plpgsql security definer set search_path = '' as $$
begin
	perform public.letters_old();
	return (select coalesce(string_agg(l.id || ' ' || l.box || ' ' || l.letter, ';' order by l.id), '')
		from (select * from public.letters t where t.box = any(string_to_array(left(boxes, 2000), ',')) order by t.id limit 10) l);
end $$;

-- these are read: "number address;..." (the address too, or anyone could delete everything by counting)
create or replace function public.letters_done(which text) returns text
language sql security definer set search_path = '' as $$
	delete from public.letters l using (
		select case when w ~ '^[0-9]{1,18} [0-9a-f]{32}$' then split_part(w, ' ', 1)::bigint end as id, split_part(w, ' ', 2) as box
		from unnest(string_to_array(left(which, 20000), ';')) w) d
	where l.id = d.id and l.box = d.box;
	select 'ok'::text;
$$;

revoke all on function public.letters_old(), public.letter_put(text, text), public.letters_take(text), public.letters_done(text) from public, anon, authenticated;
grant execute on function public.letter_put(text, text), public.letters_take(text), public.letters_done(text) to anon;
