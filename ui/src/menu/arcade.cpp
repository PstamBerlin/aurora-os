#include "arcade.h"
#include <algorithm>
#include "giants.h"
#include "knights.h"
#include "lamps.h"
#include "marbles.h"
#include "playkit.h"
#include "sparks.h"
#include "treehouse.h"

namespace menu {

using namespace aurora;
using namespace playkit;

namespace {

const float TOP = 58, HIGH = 156, WIDE = 300, GAP = 8, ART = 178, SMALL = .7f;	// (the pictures are drawn on a smaller sheet)
const char* const NAME[] = { "Lamp Lighters", "Big Treehouse", "Marble Race", "Wooden Knights" };
const char* const ABOUT[][2] = { { "Mix coloured light", "with your visitors" }, { "Fit all their rooms", "into a giant tree" }, { "Build the track,", "then race them" }, { "Dodge and strike", "grumpy giants" } };
const Quarter TWO[] = { { 16, 300 }, { 324, 300 } };
float left(int i) { return 16 + i % 2 * (WIDE + GAP); }
float above(int i) { return TOP + i / 2 * (HIGH + GAP); }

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

void giant(Canvas& c, float x, float y)
{
	Pen p(c);
	p.box(x - ART / 2, y - 70, ART, 140, 22, 0xffbfe6a8);
	p.box(x - ART / 2, y + 36, ART, 34, 17, 0xff7ecb74);
	Stand s;
	s.x = x + 30; s.y = y + 58; s.size = 104; s.lid = 1; s.lidY = giantPlace(1);
	drawGiant(c, giantOf(4), s);
	const float k = c.w / W;
	buddies::Brush b(c);
	b.place((x - 52) * k, (y + 40) * k, k, k, .5f);
	b.move(0, 14).line(0, -6).stroke(8, 0xff8a5a34);
	b.move(0, -10).line(0, -70).stroke(14, 0xffc48b4c);
	b.move(0, -10).line(0, -70).stroke(9, 0xffe6b777);
	b.move(-16, -8).line(16, -8).stroke(8, 0xffe2455b);
}

}

Arcade::Arcade(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)) {}
Arcade::~Arcade() = default;

void Arcade::open()
{
	far[Lamps] = menu::Lamps::saved(sys);
	far[Treehouse] = menu::Treehouse::saved(sys);
	far[Marbles] = menu::Marbles::saved(sys);
	far[Knights] = menu::Knights::saved(sys);
	fresh = go = false;
}

bool Arcade::key(Key k)
{
	fresh = false;
	if (k == Key::B) return false;
	if (k == Key::Left || k == Key::L) pick = std::max(0, pick - 1);
	if (k == Key::Right || k == Key::R) pick = std::min(GAMES - 1, pick + 1);
	if (k == Key::Up && pick > 1) pick -= 2;
	if (k == Key::Down && pick + 2 < GAMES) pick += 2;
	if (k == Key::A) go = true;
	return true;
}

bool Arcade::tap(float x, float y)
{
	if (const int b = hit(TWO, 2, x, y); b >= 0) return key(b ? Key::B : Key::A);
	for (int i = 0; i < GAMES; i++) if (x >= left(i) && x < left(i) + WIDE && y >= above(i) && y < above(i) + HIGH) { fresh = false; go = i == pick; pick = i; }
	return true;
}

void Arcade::draw(Canvas& c)
{
	if (fresh) return;
	fresh = true;
	art->background(c, art->bottomBg);
	Pen p(c);
	art->text(c, art->heavy, "Play with your visitors", W / 2, 14, 26, INK, 1);
	for (int i = 0; i < GAMES; i++)
	{
		const float x = left(i), y = above(i), k = c.w / W, room = ART * SMALL + 24, mid = x + room + (WIDE - room - 6) / 2;
		p.box(x, y, WIDE, HIGH, 26, i == pick ? PICK : CARD, i == pick ? 4 : 2, i == pick ? ACCENT : EDGE);
		Canvas small((int)(c.w * SMALL), (int)(c.h * SMALL));
		std::fill(small.px.begin(), small.px.end(), c.px[(size_t)((y + HIGH / 2) * k) * c.w + (size_t)((x + 10) * k)]);
		const float mx = ART / 2 + 8, my = 78;
		if (i == Lamps) lamp(small, mx, my); else if (i == Treehouse) house(small, mx, my); else if (i == Marbles) run(small, mx, my); else giant(small, mx, my);
		const float q = small.w / W;
		const int w = (int)(ART * q), h = (int)(140 * q), fx = (int)(8 * q), fy = (int)(8 * q), tx = (int)((x + 14) * k), ty = (int)((y + HIGH / 2) * k) - h / 2;
		for (int v = 0; v < h; v++) std::copy_n(&small.px[(size_t)(fy + v) * small.w + fx], w, &c.px[(size_t)(ty + v) * c.w + tx]);
		art->text(c, art->heavy, NAME[i], mid, y + 24, 17, INK, 1);
		for (int l = 0; l < 2; l++) art->text(c, art->bold, ABOUT[i][l], mid, y + 56 + l * 20, 15, SUB, 1);
		art->text(c, art->heavy, far[i], mid, y + 110, 17, ACCENT, 1);
	}
	button(*art, c, TWO[0].x, TWO[0].w, "A", RED, "Play");
	button(*art, c, TWO[1].x, TWO[1].w, "B", AMBER, "Back");
}

}
