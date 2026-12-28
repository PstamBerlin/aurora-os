// How Starlight comes and goes: a game card drops into the slot on the lower screen, clicks in, and the name flies in
// above, letter by letter; turning off, the card pops out again and the screens go dark. Drawn like the rest, in the
// look chosen in Settings, so it needs no video file and runs on any PC.
#pragma once
#include "draw.h"
#include "sprite.h"

namespace aurora {

const float START_SECONDS = 2.2f, STOP_SECONDS = 1.1f;

// the game card with its top left corner at y, and the edge of the console it goes into (lit: a card is in)
inline void drawCard(Art& art, Canvas& c, float y, bool lit)
{
	const float x = 210, slot = 300;	// what of the card is below this line is inside
	const uint32_t body = mix(ACCENT, 0xff1a1030, .25f), edge = mix(ACCENT, 0xffffffff, .3f);
	Pen p(c);
	p.box(x, y, 220, 250, 24, body, 4, edge);
	p.box(x + 20, y + 62, 180, 116, 16, PAPER);
	p.box(x + 44, y + 90, 60, 60, 30, ACCENT);
	p.box(x + 116, y + 90, 60, 60, 16, mix(PAPER, ACCENT, .4f));
	art.text(c, art.heavy, "STARLIGHT", W / 2, y + 22, 25, ON_ACCENT, 1);	// (high up: still read with the card in)
	for (int i = 0; i < 7; i++) p.box(x + 30 + i * 24, y + 200, 14, 40, 4, 0xffe0b65a);
	p.box(0, slot, W, H - slot, 0, TAB);	// the console covers what went in
	p.box(180, slot - 9, 280, 18, 9, mix(TAB, 0xff000000, .75f));
	p.box(180, slot + 13, 280, 4, 2, lit ? ACCENT : EDGE);
}

// the name, each letter flying up to its place a little after the one before; t: since the first one left
inline void drawName(Art& art, Canvas& c, float t)
{
	const std::string name = "Starlight";
	const float size = 60, s = c.w / W;
	auto wide = [&](size_t n) { return art.width(art.heavy, name.substr(0, n), (int)(size * s + .5f)) / s; };
	const float left = (W - wide(name.size())) / 2;
	for (size_t i = 0; i < name.size(); i++)
	{
		const float u = (t - i * .04f) / .6f;
		if (u > 0 && name[i] != ' ') art.text(c, art.heavy, name.substr(i, 1), left + wide(i), 176 + 260 * (1 - spring(u)), size, faded(INK, u / .2f));
	}
	art.text(c, art.bold, "PETER STAM", W / 2, 262, 20, faded(SUB, (t - .45f) / .3f), 1);
}

inline void drawStart(Art& art, Canvas& top, Canvas& bottom, float t)
{
	art.background(top, art.topBg);
	art.background(bottom, art.bottomBg);
	// the card falls ever faster, stops on the slot's lip, then is pushed home
	const float fall = std::min(1.f, t / .9f), push = std::min(1.f, std::max(0.f, (t - 1.05f) / .15f));
	drawCard(art, bottom, -270 + 390 * fall * fall + 46 * push, push >= 1);
	drawName(art, top, t - 1.1f);
}

inline void drawStop(Art& art, Canvas& top, Canvas& bottom, float t)
{
	art.background(top, art.topBg);
	art.background(bottom, art.bottomBg);
	const float up = std::max(0.f, t - .12f) / .6f;
	drawCard(art, bottom, 166 - 8 * std::min(1.f, t / .12f) * (up <= 0) - 460 * up * up, false);
	art.text(top, art.heavy, "See you soon", W / 2, 190, 48, INK, 1);
	const uint32_t dark = (uint32_t)(255 * std::min(1.f, std::max(0.f, (t - .65f) / .4f))) << 24;
	Pen(top).box(0, 0, W, H, 0, dark);
	Pen(bottom).box(0, 0, W, H, 0, dark);
}

}
