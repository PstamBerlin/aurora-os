// The start-up animation of Aurora OS's own menu: a game card drops into the slot on the lower screen, clicks in, and
// the name comes up above. Drawn like the rest, so it needs no video file and runs on any PC.
#pragma once
#include "draw.h"

namespace aurora {

const float START_SECONDS = 2.2f;

inline uint32_t faded(uint32_t col, float a) { return (col & 0x00ffffffu) | (uint32_t)((col >> 24) * std::min(1.f, std::max(0.f, a))) << 24; }

inline void drawStart(Art& art, Canvas& top, Canvas& bottom, float t)
{
	art.background(top, art.topBg);
	art.background(bottom, art.bottomBg);
	// the card: falls ever faster, stops on the slot's lip, then is pushed home
	const float fall = std::min(1.f, t / .9f), push = std::min(1.f, std::max(0.f, (t - 1.05f) / .15f));
	const float x = 210, y = -270 + 390 * fall * fall + 46 * push;
	const float slot = 300;		// what of the card is below this line is inside
	Pen p(bottom);
	p.box(x, y, 220, 250, 22, 0xff2a2150, 3, 0xff6d5bb8);
	p.box(x + 20, y + 22, 180, 130, 14, 0xff6a45d9);
	p.box(x + 36, y + 66, 56, 56, 28, ACCENT);
	p.box(x + 110, y + 72, 70, 70, 35, 0xff62e6c4);
	art.text(bottom, art.heavy, "AURORA", W / 2, y + 28, 24, INK, 1);	// (high up: still read with the card in)
	for (int i = 0; i < 7; i++) p.box(x + 30 + i * 24, y + 196, 14, 40, 4, 0xffd9b24a);
	// the console below the slot covers what went in
	p.box(0, slot, W, H - slot, 0, 0xff151030);
	p.box(180, slot - 9, 280, 18, 9, 0xff05030c);
	p.box(180, slot + 9, 280, 3, 1, push >= 1 ? ACCENT : 0x40ffffff);
	art.text(top, art.heavy, "Aurora OS", W / 2, 180, 58, faded(INK, (t - 1.15f) / .4f), 1);
	art.text(top, art.bold, "PETER STAM", W / 2, 262, 20, faded(SUB, (t - 1.4f) / .4f), 1);
}

}
