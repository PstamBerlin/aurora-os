#include "giants.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "../buddies/face.h"
#include "solids.h"
#include "sparks.h"

namespace menu {

using namespace aurora;

Giant giantOf(int n)
{
	static const char* const NAME[] = {
		"Grumbo", "Mossy Mo", "Big Bertil", "Puddle Pit", "Thistle Tom", "Humpf", "Old Oakum", "King Clover",
		"Snorbert", "Cellar Sam", "Rusty Rolf", "Candle Cora", "Dusty Duke", "Twig Tilda", "Boomer Bo", "Queen Quarry",
		"Drizzle Dan", "Fluffo", "Windy Wim", "Nightcap Ned", "Hail Hetty", "Moon Mona", "Rumble Rik", "Emperor Puff" };
	static const uint32_t COLOR[] = { 0xff7cc46a, 0xff5fae7f, 0xfff0a25a, 0xff5fa8dc, 0xffb07ad6, 0xffe88a6a, 0xffa9805e, 0xff4fb07a,
		0xff9a8fc0, 0xff7d8fa8, 0xffd98a5a, 0xffe58aa8, 0xffc9b083, 0xff8fb35a, 0xffe07060, 0xff8a7fd0,
		0xff6fb6e6, 0xffd6c6f2, 0xff7fd0c4, 0xff6f7fd6, 0xffa8d2ea, 0xffe6cf8a, 0xff7a6fc0, 0xffc58ae6 };
	static const int EYES[] = { 2, 2, 1, 2, 2, 3, 2, 2, 2, 1, 2, 2, 2, 3, 1, 2, 2, 2, 3, 2, 2, 1, 2, 2 };
	n = std::max(0, std::min(23, n));
	Giant g;
	g.name = NAME[n]; g.color = COLOR[n];
	g.pale = mix(g.color, 0xfffff4dc, .62f);
	g.extra = FEAST[(n * 5 + 1) % 6];
	g.shape = (n + n / 8) % 3; g.eyes = EYES[n]; g.crown = n % 8 == 7; g.top = g.crown ? 5 : (n * 3 + n / 5) % 5; g.tool = (n + n / 6) % 5; g.belly = (n * 3 + n / 4) % 4;
	return g;
}

float giantPlace(int place) { return place == 0 ? -.8f : place == 1 ? -.43f : -.1f; }

namespace {

using namespace glow;
using buddies::piece;

// What he swings: at: his hand; to: which way it points; side: across it
void tool(Parts& on, int kind, V at, V to)
{
	const uint32_t wood = 0xa8713f, dark = 0x7c4f2a;
	const V side = unit(cross(to, V{ .3f, .2f, 1 })), other = cross(to, side);
	const auto p = [&](float along, float x = 0, float z = 0) { return at + to * along + side * x + other * z; };
	switch (kind)
	{
	case 0:	// a pillow on a stick
	{
		tube(piece(on, dark), p(-40), p(50), p(120), 9, 9, 4, 10);
		Mesh& m = piece(on, 0xfbf4ff, .15f);
		const int rows = 11, cols = 28;
		std::vector<Corner> g;
		for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++)
		{
			const float a = PI * j / (rows - 1), b = 2 * PI * i / cols, cx = std::sin(b), cy = std::cos(b), square = 1 / std::pow(std::pow(std::fabs(cx), 5.f) + std::pow(std::fabs(cy), 5.f), .2f);
			Corner c;
			c.p = p(185 - 88 * square * cy * std::sin(a), 88 * square * cx * std::sin(a), 40 * std::cos(a));
			g.push_back(c);
		}
		surface(m, std::move(g), rows, cols, true);
		Mesh& line = piece(on, 0xff9fbd);
		for (float x : { -40.f, 0.f, 40.f }) for (float s : { -1.f, 1.f }) bow(line, p(125, x, 26 * s), p(185, x, 40 * s - std::fabs(x) * .05f * s), p(245, x, 26 * s), 5);
		break;
	}
	case 1:	// a broom
	{
		tube(piece(on, wood), p(-50), p(60), p(170), 9, 9, 4, 10);
		tube(piece(on, 0xe8c15a), p(165), p(215), p(265), [](float t) { return 26 + 40 * t; }, 6, 16);
		tube(piece(on, 0xe2455b, .3f), p(168), p(175), p(182), 34, 36, 2, 16);
		Mesh& straw = piece(on, 0xb98e2e);
		for (int i = 0; i < 9; i++) { const float a = i * 2 * PI / 9; tube(straw, p(190, 34 * std::cos(a), 34 * std::sin(a)), p(235, 54 * std::cos(a), 54 * std::sin(a)), p(285, 62 * std::cos(a), 62 * std::sin(a)), 6, 5, 3, 6); }
		break;
	}
	case 2:	// a rattle
		tube(piece(on, wood), p(-50), p(60), p(180), 10, 10, 4, 10);
		ball(piece(on, 0x3fb6e8, .6f), p(222), { 60, 60, 60 }, 14, 22);
		hoop(piece(on, 0xffd54d, .5f), p(222), side, other, 58, 9);
		hoop(piece(on, 0xfffaf0, .4f), p(186), side, other, 46, 7); hoop(piece(on, 0xfffaf0, .4f), p(258), side, other, 46, 7);
		break;
	case 3:	// a carrot
	{
		tube(piece(on, 0xff8a3d, .3f), p(-8), p(110), p(268), [](float t) { return 48 * (1 - t) + 7 * t; }, 10, 18);
		Mesh& leaf = piece(on, 0x4fae5a);
		for (float x : { -34.f, 0.f, 34.f }) tube(leaf, p(-30), p(-60, x * .4f), p(-104, x * 1.4f, x * .5f), 12, 5, 5, 8);
		Mesh& ring = piece(on, 0xd9661f);
		for (int i = 0; i < 4; i++) { const float t = 40 + i * 45.f, r = 43 - i * 8.f; bow(ring, p(t, -r * .75f, r * .6f), p(t + 3, 0, r + 1), p(t, r * .3f, r * .92f), 2.5f, 5); bow(ring, p(t + 14, r * .75f, -r * .6f), p(t + 17, 0, -r - 1), p(t + 14, -r * .3f, -r * .92f), 2.5f, 5); }
		break;
	}
	default:	// a big soft drumstick
		tube(piece(on, wood), p(-50), p(60), p(180), 11, 11, 4, 10);
		ball(piece(on, 0xef6a78, .45f), p(218), { 66, 66, 66 }, 14, 22);
		break;
	}
}

struct Body { float hip, brow, face; std::vector<V> rows; };	// (rows: how wide, how high)
Body bodyOf(int shape)
{
	Body b;
	b.hip = shape == 0 ? 172 : shape == 1 ? 140 : 186; b.brow = shape == 0 ? 132 : shape == 1 ? 132 : 160; b.face = shape == 2 ? -350 : -380;
	const float h = b.hip, w = b.brow;
	const V raw[] = { { 0, -486 }, { w * .4f, -486 }, { w * .78f, -462 }, { w * .98f, -418 }, { w * 1.03f, -365 }, { w * 1.02f, -318 }, { (w + h) * .52f, -262 }, { h, -205 }, { h * .99f, -150 }, { h * .82f, -98 }, { h * .5f, -72 }, { 0, -66 } };
	const int n = (int)(sizeof raw / sizeof *raw);
	b.rows.push_back(raw[0]);
	for (int i = 0; i + 1 < n; i++) for (float t : { .25f, .75f }) b.rows.push_back(raw[i] + (raw[i + 1] - raw[i]) * t);
	b.rows.push_back(raw[n - 1]);
	return b;
}

}

glow::Picture giantPicture(const Giant& g, const Stand& s, float k0)
{
	const float k = k0 * s.size / 500, high = 1 - s.squash * .4f, wide = 1 + s.squash * .35f, DEEP = .9f;
	const float hop = s.hop * 500 / s.size, down = s.sits ? 60 : 0;
	const uint32_t skin = g.color & 0xffffff, dark = blended(skin, 0x1b1350, 78), deep = blended(skin, 0x1b1350, 30), pale = g.pale & 0xffffff, ink = 0x2a2030, extra = g.extra & 0xffffff;
	const Body b = bodyOf(g.shape);
	Parts on;
	const auto width = [&](float y) { for (size_t i = 1; i < b.rows.size(); i++) if (y <= b.rows[i].y) { const V &p = b.rows[i - 1], &q = b.rows[i]; return p.x + (q.x - p.x) * clamp((y - p.y) / std::max(1.f, q.y - p.y), 0, 1); } return 0.f; };
	const auto front = [&](float x, float y, float more = 0) { const float r = width(y); return V{ x, y, DEEP * std::sqrt(std::max(0.f, r * r - x * x)) + more }; };
	{
		const int cols = 34;
		std::vector<Corner> m;
		for (const V& r : b.rows) for (int c = 0; c < cols; c++) { const float a = 2 * PI * c / cols; Corner q; q.p = { r.x * std::sin(a), r.y, r.x * DEEP * std::cos(a) }; m.push_back(q); }
		surface(piece(on, skin, .28f), std::move(m), (int)b.rows.size(), cols, true);
	}
	// his belly: an egg that looks out of him a little
	// (a patch lies on him like cloth: wide and high from its middle, its edge goes into the skin. square: 2 round, 5 nearly a square)
	const auto patch = [&](Mesh& m, float x, float y, float w, float h, float square, float over)
	{
		static const float RINGS[] = { 0, .25f, .5f, .75f, .92f, 1, 1.03f };
		const int cols = 32;
		std::vector<Corner> g;
		for (int j = 0; j < 7; j++) for (int i = 0; i < cols; i++)
		{
			const float a = -2 * PI * i / cols, cx = std::cos(a), cy = std::sin(a), r = RINGS[j] / std::pow(std::pow(std::fabs(cx), square) + std::pow(std::fabs(cy), square), 1 / square);
			const float v = y + r * cy * h, R = std::max(20.f, width(v)), turn = std::asin(clamp(x / std::max(20.f, width(y)), -1, 1)) + r * cx * w / std::max(20.f, width(y));
			const float out = j < 6 ? over : -9;
			Corner q;
			q.p = { (R + out) * std::sin(turn), v, (R + out) * DEEP * std::cos(turn) };
			g.push_back(q);
		}
		surface(m, std::move(g), 7, cols, true);
	};
	{
		const float y = -182;
		patch(piece(on, pale, .15f), 0, y, b.hip * .74f, 96, 2, 4);
		const auto over = [&](float x, float v, float more) { return front(x, v, 4 + more); };
		if (g.belly == 1) for (int i = -1; i < 2; i++) { const float w = b.hip * (.44f - .08f * std::abs(i)), v = y + 6 + i * 40; bow(piece(on, blended(pale, skin, 170)), over(-w, v - 6, 0), over(0, v + 6, 1), over(w, v - 6, 0), 7, 10); }
		if (g.belly == 3)
		{
			patch(piece(on, extra), 4, y, 44, 36, 5, 9);
			Mesh& thread = piece(on, 0xffffff);
			for (int i = 0; i < 4; i++) { const float x = 4 + (i & 1 ? 1 : -1) * 41.f, v = y + (i / 2 ? 13 : -13); tube(thread, over(x - 9, v, 5), over(x, v, 9), over(x + 9, v, 5), 3, 3, 2, 6); }
		}
		else ball(piece(on, blended(pale, dark, 150)), over(0, y + 34, -3), { 7, 5, 5 }, 6, 10);
		if (g.belly == 2)
		{
			Mesh& spots = piece(on, blended(skin, dark, 130), .2f);
			for (int i = 0; i < 9; i++)
			{
				const float a = -1.9f + 3.8f * chance(i, 91), v = -110 - 190 * chance(i, 92), r = width(v), size = 15 + 13 * chance(i, 93);
				const float bx = r * std::sin(a) / (b.hip * .74f + 14), by = (v + 182) / 112;
				if (std::fabs(a) < 1.3f && bx * bx + by * by > 1.1f) patch(spots, r * std::sin(a), v, size, size, 2, 2.5f);
			}
		}
	}

	// legs and feet
	for (int e : { -1, 1 })
	{
		if (s.sits)
		{
			tube(piece(on, deep, .2f), { e * b.hip * .45f, -112, 20 }, { e * b.hip * .72f, -110, 90 }, { e * b.hip * .86f, -106, 170 }, 46, 42, 6, 16);
			ball(piece(on, dark, .2f), { e * b.hip * .88f, -122, 206 }, { 52, 66, 28 }, 10, 18);
			ball(piece(on, pale), { e * b.hip * .88f, -120, 219 }, { 32, 40, 20 }, 9, 16);
			for (int t = -1; t < 2; t++) ball(piece(on, pale), { e * b.hip * .88f + t * 26, -176.f + std::abs(t) * 7, 221 }, { 12, 13, 14 }, 6, 10);
			continue;
		}
		tube(piece(on, deep, .2f), { e * b.hip * .46f, -120, 0 }, { e * b.hip * .5f, -80, 4 }, { e * b.hip * .52f, -38, 6 }, 50, 46, 5, 18);
		ball(piece(on, dark, .2f), { e * b.hip * .54f, -22, 26 }, { 62, 27, 74 }, 9, 20);
		for (int t = -1; t < 2; t++) ball(piece(on, pale, .3f), { e * b.hip * .54f + t * 34, -16.f, 90.f - std::abs(t) * 12 }, { 16, 14, 14 }, 7, 12);
	}

	// what grows on his head
	switch (g.top)
	{
	case 0: for (int e : { -1, 1 }) tube(piece(on, 0xfff0d2, .4f), { e * b.brow * .55f, -448, 0 }, { e * b.brow * 1.15f, -490, 4 }, { e * b.brow * 1.02f, -572, 10 }, [](float t) { return 30 * (1 - t) + 4 * t; }, 9, 14); break;	// horns
	case 1:	// a tuft
	{
		Mesh& m = piece(on, dark, .3f);
		for (int i = -3; i < 4; i++) for (int j = -1; j < 2; j += 2) tube(m, { i * 17.f, -470, j * 14.f }, { i * 24.f, -510, j * 18.f }, { i * 36.f, -560.f + std::abs(i) * 13, j * 24.f }, [](float t) { return 15 * (1 - t) + 2 * t; }, 6, 8);
		break;
	}
	case 2:	// a flower
		tube(piece(on, 0x4fae5a), { 0, -480, 0 }, { 14, -520, 0 }, { 0, -552, 0 }, 7, 6, 5, 8);
		for (int i = 0; i < 6; i++) ball(piece(on, extra, .2f), { 33 * std::cos(i * 1.047f), -566 + 33 * std::sin(i * 1.047f), 4 }, { 22, 22, 11 }, 7, 12);
		ball(piece(on, 0xffd54d, .3f), { 0, -566, 13 }, { 19, 19, 13 }, 8, 12);
		break;
	case 3: for (int e : { -1, 1 }) { tube(piece(on, dark), { e * 40.f, -472, 0 }, { e * 48.f, -540, 0 }, { e * 84.f, -556, 6 }, 8, 6, 7, 8); ball(piece(on, extra, .6f), { e * 88.f, -560, 6 }, { 23, 23, 23 }, 10, 14); } break;	// feelers
	case 4:	// a nightcap
		tube(piece(on, extra, .15f), { 0, -452, -6 }, { 20, -560, -10 }, { 150, -508, 10 }, [&](float t) { return b.brow * .86f * (1 - t) + 9 * t; }, 14, 24);
		hoop(piece(on, 0xffffff), { 0, -458, -4 }, { 1, 0, 0 }, { 0, 0, -1 }, b.brow * .84f, 19);
		ball(piece(on, 0xffffff), { 158, -502, 12 }, { 25, 25, 25 }, 9, 14);
		break;
	default:	// a crown
		tube(piece(on, 0xffc53d, .8f), { 0, -470, 0 }, { 0, -487, 0 }, { 0, -505, 0 }, 78, 84, 3, 26);
		for (int i = 0; i < 7; i++) { const float a = i * 2 * PI / 7 + .2f; tube(piece(on, 0xffc53d, .8f), { 72 * std::sin(a), -494, 72 * std::cos(a) }, { 78 * std::sin(a), -530, 78 * std::cos(a) }, { 88 * std::sin(a), -574, 88 * std::cos(a) }, [](float t) { return 19 * (1 - t) + 3 * t; }, 5, 10); }
		for (int i = -2; i < 3; i++) ball(piece(on, FEAST[(i + 3) * 2 % 6] & 0xffffff, .8f), { 80 * std::sin(i * .7f), -488, 80 * std::cos(i * .7f) }, { 11, 11, 11 }, 7, 10);
		break;
	}

	// his face
	const float eyeY = b.face - 22, big = g.eyes == 1 ? 47 : g.eyes == 3 ? 28 : 33, gap = g.eyes == 3 ? 58 : 45;
	for (int i = 0; i < g.eyes; i++)
	{
		const float x = g.eyes == 1 ? 0 : g.eyes == 3 ? (i - 1) * gap : (i * 2 - 1) * gap, y = eyeY - (g.eyes == 3 && i == 1 ? 34 : 0);
		if (s.ouch) { Mesh& m = piece(on, ink); const float q = x > 0 || (g.eyes == 1) ? 1 : -1; tube(m, front(x + q * big * .7f, y - big * .6f, 2), front(x, y - big * .3f, 5), front(x - q * big * .5f, y, 3), 7, 7, 4, 8); tube(m, front(x - q * big * .5f, y, 3), front(x, y + big * .3f, 5), front(x + q * big * .7f, y + big * .6f, 2), 7, 7, 4, 8); continue; }
		if (s.laughs || s.eats) { bow(piece(on, ink), front(x - big, y + 10, 1), front(x, y - big * .6f, 4), front(x + big, y + 10, 1), 7, 8); continue; }
		if (s.blink || s.yawns) { bow(piece(on, ink), front(x - big, y - 2, 1), front(x, y + big * .4f, 4), front(x + big, y - 2, 1), 7, 8); continue; }
		const V o = front(x, y, -big * .42f), look = unit({ -.12f, .1f, 1 });
		ball(piece(on, 0xffffff, .5f), o, { big, big * 1.08f, big }, 13, 20);
		ball(piece(on, ink, .9f), o + look * (big * .56f), { big * .56f, big * .6f, big * .52f }, 11, 16);
		ball(piece(on, 0xffffff), o + V{ -big * .32f, -big * .24f, big * .98f }, { big * .15f, big * .15f, big * .12f }, 6, 10);
	}
	if (!s.laughs && !s.ouch && !s.yawns && !s.eats)
	{
		// the brows say how grumpy he is still
		const float a = 34 * s.grumpy - 9 - (g.top == 4 ? 7 : 0);	// (a nightcap is low on his forehead)
		if (g.eyes == 1) bow(piece(on, dark), front(-52, eyeY - 48 + a * .2f, 12), front(0, eyeY - 52 + a * .6f, 18), front(52, eyeY - 48 + a * .2f, 12), 13, 8);
		else for (int e : { -1, 1 }) { const float out = g.eyes == 3 ? 84 : 78; tube(piece(on, dark), front(e * out, eyeY - 48 - a * .45f, 8), front(e * 46, eyeY - 52 + a * .1f, 16), front(e * (g.eyes == 3 ? 36 : 15), eyeY - 46 + a * .75f, g.eyes == 3 ? 24 : 14), 12, 12, 5, 10); }
	}
	ball(piece(on, dark, .5f), front(0, b.face + 24, 5), { 23, 17, 18 }, 9, 14);
	for (int e : { -1, 1 }) patch(piece(on, blended(skin, 0xff6f7f, 110)), e * b.brow * .66f, b.face + 34, 22, 15, 2, 3);
	const float my = b.face + 66;
	if (s.laughs) { ball(piece(on, 0x5a2230), front(0, my + 4, -10), { 54, 33, 20 }, 11, 20); ball(piece(on, 0xff7d8c, .4f), front(0, my + 19, -4), { 29, 15, 18 }, 8, 14); tube(piece(on, 0xffffff, .4f), front(-26, my - 20, 1), front(0, my - 17, 6), front(26, my - 20, 1), 8, 8, 5, 8); }
	else if (s.yawns) { ball(piece(on, 0x5a2230), front(0, my + 8, -8), { 31, 34, 18 }, 11, 18); ball(piece(on, 0xff7d8c, .4f), front(0, my + 25, -3), { 19, 12, 15 }, 8, 12); }
	else if (s.ouch) ball(piece(on, 0x5a2230), front(0, my, -6), { 22, 19, 15 }, 9, 14);
	else if (s.eats) { ball(piece(on, 0xfff4dc), front(4, my, -5), { 40, 16, 15 }, 9, 16); bow(piece(on, ink), front(-32, my, 7), front(0, my + 7, 12), front(32, my, 7), 5); }
	else
	{
		const float a = 24 * (s.grumpy * 1.6f - .8f);
		bow(piece(on, ink), front(-43, my + a, 2), front(0, my, 5), front(43, my + a, 2), 6.5f, 8);
		if (s.grumpy > .4f) for (int e : { -1, 1 }) tube(piece(on, 0xffffff, .5f), front(e * 24, my + a * .2f, 5), front(e * 24, my - 9 + a * .2f, 7), front(e * 24, my - 19 + a * .2f, 7), 9, 3, 4, 8);	// (two teeth, not very sharp)
	}

	// arms: the left one swings, the right one has the lid
	const float sy = b.face + 100, sw = width(sy) * .86f;
	const auto arm = [&](int e, V pull, V hand) { tube(piece(on, deep, .22f), { e * sw, sy, 0 }, pull, hand, [](float t) { return 37 - 6 * t; }, 10, 16); ball(piece(on, skin, .28f), hand, { 41, 39, 41 }, 11, 16); };
	if (s.sits) for (int e : { -1, 1 }) { const float x = 118 * (1 - s.clap) + 30; arm(e, { e * (b.hip + 60), sy + 70, 90 }, { e * x, -232, front(0, -232).z + 62 }); }
	else
	{
		const float up = clamp01(s.tool), ahead = clamp01(-s.tool), rest = 1 - up - ahead;
		const V hand = V{ -b.hip - 40, -165, 70 } * rest + V{ -b.brow - 60, -455, 20 } * up + V{ -b.hip * .55f, -120, b.hip + 105 } * ahead;
		const V to = unit(V{ -.32f, -1, .12f } * rest + V{ -.1f, -1, -.5f } * up + V{ -.12f, .3f, 1 } * ahead);
		if (s.eats)
		{
			const V bite = front(-46, my + 34, 52);
			arm(-1, { -b.hip - 90, sy + 60, 90 }, bite);
			ball(piece(on, 0xb87445), bite + V{ 26, -50, 12 }, { 44, 26, 34 }, 9, 16); ball(piece(on, 0xff9fbd, .3f), bite + V{ 26, -70, 12 }, { 46, 18, 36 }, 9, 16); ball(piece(on, 0xe2455b, .8f), bite + V{ 26, -94, 14 }, { 13, 13, 13 }, 8, 12);
		}
		else { arm(-1, V{ -b.hip - 70, (sy + hand.y) / 2, 10 + 60 * ahead }, hand); tool(on, g.tool, hand, to); }
		const float hold = s.lid, y = s.lidY * 500;
		const V guard = V{ 12, y, (y > -60 ? 100 : front(0, std::min(-90.f, y)).z) + (y > -90 ? 60 : 62) }, away = { b.hip + 66, -120, 74 }, at = away + (guard - away) * hold;
		arm(1, V{ b.hip + 76, (sy + at.y) / 2, 40 + 70 * hold }, at + V{ 26, 6, -34 });
		ball(piece(on, 0xb4bfd0, 1), at, { 98, 98, 46 }, 13, 36);
		hoop(piece(on, 0x75819a, .9f), at + V{ 0, 0, 4 }, { 1, 0, 0 }, { 0, 1, 0 }, 97, 10, 36);
		hoop(piece(on, 0x909cb2, .9f), at + V{ 0, 0, 36 }, { 1, 0, 0 }, { 0, 1, 0 }, 58, 5, 30);
		tube(piece(on, 0x7a4b32, .4f), at + V{ 0, 0, 40 }, at + V{ 0, 0, 50 }, at + V{ 0, 0, 58 }, 11, 15, 3, 14);
		ball(piece(on, 0x8f5a3c, .5f), at + V{ 0, 0, 68 }, { 25, 25, 17 }, 9, 16);
	}

	Place p;
	p.turn = tilt(s.lean) * about(s.yaw) * sized(wide, high, wide);
	p.to = { 0, down - hop, 0 };
	return picture(on, p, k);
}

void putGiant(Canvas& c, const glow::Picture& p, const Stand& s)
{
	const float k = c.w / W, small = 1 - std::min(.5f, s.hop / 300);
	buddies::Brush b(c);
	b.place((s.x + s.size * .03f) * k, (s.y - s.size * .012f) * k, s.size * k, s.size * k);
	for (int i = 0; i < 3; i++) b.oval(0, 0, (.44f - i * .045f) * small, (.085f - i * .013f) * small).fill(0x24150f30);
	putDown(c, p, s.x * k, s.y * k);
}

void drawGiant(Canvas& c, const Giant& g, const Stand& s) { putGiant(c, giantPicture(g, s, c.w / W), s); }

}
