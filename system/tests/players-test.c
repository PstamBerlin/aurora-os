/* Who plays as whom (ui/pause/players.h), in every order the devices can be found. */
#include <stdio.h>
#include "players.h"

static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("wrong: " __VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
	enum { OWN, KEYS, PAD1, PAD2, N };	/* the handheld's buttons, its volume keys, two pads */
	const au_seat kind[N] = { { true, true, 0 }, { false, false, 0 }, { true, false, 0 }, { true, false, 0 } };
	for (int o = 0; o < N * N * N * N; o++)
	{
		const int at[N] = { o % N, o / N % N, o / N / N % N, o / N / N / N };
		bool twice = false;
		for (int i = 0; i < N; i++) for (int k = 0; k < i; k++) twice |= at[i] == at[k];
		if (twice) continue;
		au_seat s[N];
		int own = 0, a = 0, b = 0;
		for (int i = 0; i < N; i++) { s[i] = kind[at[i]]; au_sit(s, i + 1); }
		for (int i = 0; i < N; i++) { if (at[i] == OWN) own = s[i].port; else if (at[i] == PAD1) a = s[i].port; else if (at[i] == PAD2) b = s[i].port; else CHECK(!s[i].port, "the volume keys left player 1"); }
		CHECK(own == 0, "order %d: the handheld is player %d", o, own + 1);
		CHECK((a == 1 && b == 2) || (a == 2 && b == 1), "order %d: the pads are players %d and %d", o, a + 1, b + 1);
	}
	/* six pads: 2, 3, 4, and the rest share the last place; one that left is the next one's place */
	au_seat s[8] = { { true, true, 0 } };
	au_sit(s, 1);
	const int want[6] = { 1, 2, 3, 3, 3, 3 };
	for (int i = 0; i < 6; i++) { s[i + 1] = (au_seat){ true, false, 0 }; au_sit(s, i + 2); CHECK(s[i + 1].port == want[i], "pad %d is player %d", i + 1, s[i + 1].port + 1); }
	s[1] = (au_seat){ true, false, 0 }; s[1].port = 2;	/* (player 2 left, and the list closed up: 1 own, players 3 and 4) */
	s[2].port = 3;
	s[3] = (au_seat){ true, false, 0 };
	au_sit(s, 4);
	CHECK(s[3].port == 1, "the free place 2 went to nobody: %d", s[3].port + 1);
	/* no buttons of a handheld anywhere (a PC): the first pad is player 1, the second player 2 */
	au_seat p[2] = { { true, false, 0 }, { true, false, 0 } };
	au_sit(p, 1); au_sit(p, 2);
	CHECK(p[0].port == 0 && p[1].port == 1, "on a PC: %d and %d", p[0].port + 1, p[1].port + 1);
	puts(bad ? "players: something is wrong" : "players: all good");
	return bad != 0;
}
