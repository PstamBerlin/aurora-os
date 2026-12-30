#include "arcade.h"
#include <algorithm>
#include "lamps.h"
#include "marbles.h"
#include "playkit.h"
#include "sparks.h"
#include "treehouse.h"

namespace menu {

using namespace aurora;
using namespace playkit;

namespace {

const float TOP = 64, HIGH = 306, WIDE = 197, GAP = 8.5f, ART = 178;
const char* const NAME[] = { "Lamp Lighters", "Big Treehouse", "Marble Race" };
const char* const ABOUT[][2] = { { "Mix coloured light", "with your visitors" }, { "Fit all their rooms", "into a giant tree" }, { "Build the track,", "then race them" } };
const Quarter TWO[] = { { 16, 300 }, { 324, 300 } };
float left(int i) { return 16 + i * (WIDE + GAP); }

void lamp(Canvas& c, float x, float y)
{
	const float k = c.w / W;
	Pen p(c);
	p.box(x - ART / 2, y - 70, ART, 140, 22, 0xff1c1746);
	for (int i = 0; i < 18; i++) ringOf(p, x - 80 + 160 * chance(i, 80), y - 60 + 90 * chance(i, 81), 1 + chance(i, 82), 0x90ffffff, 0, 0);
	static const uint32_t LIGHT[] = { 0xffff5a6e, 0xffffd23f, 0xff4aa8ff };
	for (int i = 0; i < 3; i++)
	{
		const float lx = x + (i - 1) * 50;
		for (int r = 4; r; r--) ringOf(p, lx, y - 6, 20 + r * 6, faded(LIGHT[i], .1f), 0, 0);
		p.box(lx - 3, y + 14, 6, 56, 2, 0xff5a5290);
		ringOf(p, lx, y - 6, 20, LIGHT[i], 4, 0xffffffff);
	}
	buddies::Brush b(c);
	b.move((x - 80) * k, (y + 60) * k).bend(x * k, (y + 40) * k, (x + 80) * k, (y + 60) * k).stroke(5 * k, 0xff5a5290);
}

void house(Canvas& c, float x, float y)
{
	const float k = c.w / W;
	Pen p(c);
	buddies::Brush b(c);
	p.box(x - ART / 2, y - 70, ART, 140, 22, 0xff8fd0f2);
	b.move((x - 13) * k, (y + 70) * k).line((x - 9) * k, (y - 20) * k).line((x + 9) * k, (y - 20) * k).line((x + 13) * k, (y + 70) * k).fill(0xff7a4b32);
	static const float LEAF[][3] = { { -58, 6, 34 }, { 58, 4, 34 }, { -26, -24, 36 }, { 28, -26, 36 }, { 0, 2, 34 } };
	for (int i = 0; i < 5; i++) ringOf(p, x + LEAF[i][0], y + LEAF[i][1], LEAF[i][2], i & 1 ? 0xff62bf74 : 0xff3fa463, 0, 0);
	static const int ROOM[][5] = { { -66, -12, 60, 30, 0 }, { 6, -12, 60, 30, 1 }, { -36, -44, 30, 30, 2 }, { -4, -44, 44, 30, 3 } };
	static const uint32_t WALL[] = { 0xffffb3c7, 0xffffdf85, 0xffa5d5ff, 0xffc9b8ff };
	for (const auto& r : ROOM)
	{
		p.box(x + r[0], y + r[1], r[2], r[3], 4, WALL[r[4]], 2, 0xff553124);
		for (int w = 0; w < r[2] / 30; w++) p.box(x + r[0] + 9 + w * 28, y + r[1] + 9, 13, 13, 3, 0xfffff6c8, 1.5f, 0xff553124);
	}
	p.box(x - 78, y + 20, 156, 7, 3, 0xff7a4b32);
}

void run(Canvas& c, float x, float y)
{
	const float k = c.w / W;
	Pen p(c);
	buddies::Brush b(c);
	p.box(x - ART / 2, y - 70, ART, 140, 22, 0xffffd9c0);
	b.place(x * k, y * k, k, k);
	for (int s = 0; s < 2; s++) b.move(-74, -26).line(10, -14).curve(66, -6, 66, 26, 10, 30).line(-70, 40).stroke(s ? 7 : 12, s ? 0xffff8a3d : 0xff9a4a2a);
	for (int s = 0; s < 2; s++) b.oval(-26, 14, 21, 21).stroke(s ? 5 : 9, s ? 0xffff9fbd : 0xffa63a62);
	static const float BALLS[][2] = { { -54, -34 }, { -20, -30 }, { 42, 0 } };
	for (int i = 0; i < 3; i++) { ringOf(p, x + BALLS[i][0], y + BALLS[i][1], 11, FEAST[i * 2 % 6 + (i == 1)], 2.5f, 0xffffffff); ringOf(p, x + BALLS[i][0] - 3.5f, y + BALLS[i][1] - 4, 2.6f, 0xc0ffffff, 0, 0); }
}

}

Arcade::Arcade(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)) {}
Arcade::~Arcade() = default;

void Arcade::open()
{
	far[Lamps] = menu::Lamps::saved(sys);
	far[Treehouse] = menu::Treehouse::saved(sys);
	far[Marbles] = menu::Marbles::saved(sys);
	fresh = go = false;
}

bool Arcade::key(Key k)
{
	fresh = false;
	if (k == Key::B) return false;
	if (k == Key::Left || k == Key::Up || k == Key::L) pick = std::max(0, pick - 1);
	if (k == Key::Right || k == Key::Down || k == Key::R) pick = std::min(GAMES - 1, pick + 1);
	if (k == Key::A) go = true;
	return true;
}

bool Arcade::tap(float x, float y)
{
	if (const int b = hit(TWO, 2, x, y); b >= 0) return key(b ? Key::B : Key::A);
	for (int i = 0; i < GAMES; i++) if (x >= left(i) && x < left(i) + WIDE && y >= TOP && y < TOP + HIGH) { fresh = false; go = i == pick; pick = i; }
	return true;
}

void Arcade::draw(Canvas& c)
{
	if (fresh) return;
	fresh = true;
	art->background(c, art->bottomBg);
	Pen p(c);
	art->text(c, art->heavy, "Play with your visitors", W / 2, 16, 26, INK, 1);
	for (int i = 0; i < GAMES; i++)
	{
		const float x = left(i), mid = x + WIDE / 2;
		p.box(x, TOP, WIDE, HIGH, 30, i == pick ? PICK : CARD, i == pick ? 4 : 2, i == pick ? ACCENT : EDGE);
		if (i == Lamps) lamp(c, mid, TOP + 92); else if (i == Treehouse) house(c, mid, TOP + 92); else run(c, mid, TOP + 92);
		art->text(c, art->heavy, NAME[i], mid, TOP + 174, 21, INK, 1);
		for (int l = 0; l < 2; l++) art->text(c, art->bold, ABOUT[i][l], mid, TOP + 206 + l * 22, 16, SUB, 1);
		art->text(c, art->heavy, far[i], mid, TOP + 264, 18, INK, 1);
	}
	button(*art, c, TWO[0].x, TWO[0].w, "A", RED, "Play");
	button(*art, c, TWO[1].x, TWO[1].w, "B", AMBER, "Back");
}

}
