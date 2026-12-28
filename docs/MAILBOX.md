# Friends' mailbox: messages far away

On the same Wi-Fi, friends' consoles talk straight to each other. For a friend on another Wi-Fi, a message has to wait
somewhere until their console is on. That is the mailbox: one small table in a database on the internet.

An image without a mailbox has no far-away messages, and the Friends page doesn't mention them.

## What the server sees

- **Letters it can't open.** Two consoles make a secret when they become friends, side by side. Every letter is locked
  with a key from it (AES-256-GCM). The server never gets the secret.
- **Addresses that say nothing.** A mailbox's address is 32 characters made from the same secret, a different one for
  each direction. There are no names and no accounts.
- **When a letter came, about how long it is** (rounded up to 512 bytes), and, like every server, the internet address
  it came from.

A letter is deleted as soon as the friend's console has it on its card. One that nobody takes is deleted after 30 days
(when the next console asks for anything). Calls never go through the mailbox.

It is off until somebody turns it on in Friends, which says all this first. Both friends have to turn it on.

## Setting it up (a grown-up's job: it needs an account)

1. Make a project of its own at [Supabase](https://supabase.com), not one that has something else in it: a full mailbox
   would then stop that, too. A free one is enough, but it is
   [paused after a week without use](https://supabase.com/docs/guides/platform/free-project-pausing).
2. Open the SQL editor, put in all of [`ui/src/near/mailbox.sql`](../ui/src/near/mailbox.sql), and run it.
3. Write a file of two lines, both from the project's **Connect** button: the project's address (`https://....supabase.co`), and its **publishable** key
   (`sb_publishable_...`). Never the secret key: this one is meant to be public, and can only do the three things in the
   SQL file.
4. `tools/mailbox-check.sh FILE` says whether it works: it sends a letter, takes it out and deletes it again.
5. Put the file on the card as `banana/aurora-friends/mailbox`, on both friends' cards. (In the image,
   `/etc/banana/friends-mailbox` does the same for everybody.)

## Its limits

- 200 letters wait for one friend, and 4000 altogether.
- The key is public, so somebody who wants to be a nuisance could fill the mailbox with rubbish. They could read nothing
  and delete nothing of others', but new messages would wait on the consoles until there is room again.

`ui/tests/near-test` sends letters through a stand-in on the same computer, and `ui/tests/mailbox-test.sh` tries the SQL
file in a real PostgreSQL.
