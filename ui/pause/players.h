// Who a controller plays for in BananaFront: the handheld's own buttons are player 1, always; every other pad (USB,
// Bluetooth) is the first free player after that, 2 to 4. Whichever is found first: a pad that was connected before the
// game started is often read before the handheld's own, and played as player 1 too then. Copied beside its input.c,
// which our patch 0002 has ask here; no Linux in it, so system/tests/players-test.sh runs anywhere.
#pragma once
#include <stdbool.h>

#define AU_PLAYERS 4
typedef struct { bool pad, own; int port; } au_seat;    // pad: a controller, not a keyboard or the volume keys; own: the handheld's

// the first player nobody has yet, of 'from' and up (all taken: the last one, shared)
static inline int au_free_player(const au_seat* s, int n, int skip, int from)
{
	for (int p = from; p < AU_PLAYERS; p++)
	{
		bool taken = false;
		for (int i = 0; i < n; i++) if (i != skip && s[i].pad && s[i].port == p) taken = true;
		if (!taken) return p;
	}
	return AU_PLAYERS - 1;
}

// the last of n just came: its place, and with the handheld's own a new one for the pad that sat on player 1
static inline void au_sit(au_seat* s, int n)
{
	au_seat* now = &s[n - 1];
	now->port = 0;
	if (!now->pad) return;
	if (now->own)
	{
		for (int i = 0; i < n - 1; i++) if (s[i].pad && !s[i].own && !s[i].port) s[i].port = au_free_player(s, n - 1, i, 1);
		return;
	}
	bool own = false;
	for (int i = 0; i < n - 1; i++) if (s[i].pad && s[i].own) own = true;
	now->port = au_free_player(s, n - 1, -1, own ? 1 : 0);    // (nothing of the handheld's yet, as on a PC: player 1)
}
