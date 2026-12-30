// See arena.h
#include "arena.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "beasts.h"
#include "sparks.h"

namespace menu {

using namespace aurora;
using namespace glow;
using buddies::piece;

void paintArena(Canvas& c, int part, const std::vector<int>& looksOn, float ground)
{
	const float k = c.w / W;
	static const uint32_t SKY[][2] = { { 0xff58b4f2, 0xffdcf4ff }, { 0xfff7a75c, 0xffffeac6 }, { 0xff322873, 0xffee97c0 } };
	for (int y = 0; y < c.h; y++) std::fill_n(&c.px[(size_t)y * c.w], c.w, mix(SKY[part][0], SKY[part][1], std::min(1.f, y / (c.h * .66f))));
	if (part == 2) { aurora::Pen p(c); for (int i = 0; i < 60; i++) { const float r = .8f + 1.1f * chance(i, 105); p.box(W * chance(i, 103) - r, 230 * chance(i, 104) - r, 2 * r, 2 * r, r, faded(0xffffffff, .4f + .6f * chance(i, 106))); } }

	Parts on;
	std::vector<Place> where;		// (one for each piece that is not simply where it says)
	const auto small = [](float z) { return 1700 / (1700 - z * .9945f); };	// how much smaller things look that far back
	// the place that is seen at x, y of the screen, z behind the fighters
	const auto at = [&](float x, float y, float z) { const float s = small(z); return V{ (x - W / 2) / s, ((y - ground + 210) / s - 210 - z * .1045f) / .9945f, z }; };
	const auto cloud = [&](float x, float y, float z, float r, uint32_t color)
	{
		Mesh& m = piece(on, color, .1f);
		const V o = at(x, y, z);
		r /= small(z);
		ball(m, o, { r * 1.1f, r, r * .8f }, 11, 18); ball(m, o + V{ -r * 1.2f, r * .3f, 0 }, { r * .8f, r * .68f, r * .6f }, 10, 16);
		ball(m, o + V{ r * 1.15f, r * .25f, 0 }, { r * .9f, r * .74f, r * .6f }, 10, 16); ball(m, o + V{ r * 2.f, r * .48f, 0 }, { r * .55f, r * .46f, r * .45f }, 9, 14); ball(m, o + V{ -r * 2.f, r * .5f, 0 }, { r * .5f, r * .42f, r * .4f }, 9, 14);
	};
	const auto pennant = [&](V top, V foot, uint32_t color)	// a pole with its flag
	{
		tube(piece(on, 0x7a4b32), foot, (foot + top) * .5f, top, 3, 3, 3, 8);
		ball(piece(on, 0xffc637, .8f), top, { 6, 6, 6 }, 7, 10);
		Mesh& m = piece(on, color);
		m.both = true;
		std::vector<Corner> g;
		for (int j = 0; j < 2; j++) for (int i = 0; i < 9; i++) { const float u = i / 8.f; Corner q; q.p = top + V{ 3 + 46 * u, 6 + 12 * u + j * 26 * (1 - u) + 2 * std::sin(u * 6), 7 * std::sin(u * 7) }; g.push_back(q); }
		surface(m, std::move(g), 2, 9, false);
	};

	// the floor, with a ring where they fight
	static const uint32_t FLOOR[] = { 0x74c66a, 0xdcbd8a, 0xecd2f2 }, RING[] = { 0x93d97f, 0xefd8a8, 0xfaeafd }, TUFT[] = { 0x4fa355, 0xc09a62, 0xffffff };
	{
		std::vector<Corner> g;
		for (int j = 0; j < 9; j++) for (int i = 0; i < 9; i++) { Corner q; q.p = { -900 + 225.f * i, 0, -1100 + 175.f * j }; g.push_back(q); }
		surface(piece(on, FLOOR[part], 0), std::move(g), 9, 9, false);
		std::vector<Corner> r;
		for (int j = 0; j < 5; j++) for (int i = 0; i < 40; i++) { const float a = -2 * PI * i / 40, f = j / 4.f; Corner q; q.p = { 10 + 330 * f * std::cos(a), -.5f, -40 + 190 * f * std::sin(a) }; r.push_back(q); }
		surface(piece(on, RING[part], 0), std::move(r), 5, 40, true);
	}
	for (int i = 0; i < 26; i++)
	{
		const V o = { -420 + 840 * chance(i, 111), 0, -230 + 400 * chance(i, 112) };
		if (std::fabs(o.x - 10) < 300 && std::fabs(o.z + 40) < 150) continue;	// (nobody trips over it)
		Mesh& m = piece(on, TUFT[part], .1f);
		if (part == 0) for (int b = -1; b < 2; b++) tube(m, o + V{ b * 4.f, 2, 0 }, o + V{ b * 5.f, -8, 0 }, o + V{ b * 11.f, -17.f + std::abs(b) * 4, 0 }, 3.4f, .8f, 3, 6);
		else ball(m, o, { 9 + 9 * chance(i, 113), 5 + 4 * chance(i, 114), 8 }, 7, 12);
	}

	if (part == 0)
	{
		static const uint32_t HILL[] = { 0x8fd482, 0x7fca78, 0x9bdc8b };
		for (int i = 0; i < 5; i++) { const V o = { at(20 + i * 150, 0, -1000).x, 6, -1000 }; ball(piece(on, HILL[i % 3], 0), o, { 190, 72.f + 46 * chance(i, 115), 90 }, 13, 26); }
		// trees on them
		for (int i = 0; i < 9; i++)
		{
			const float x = 175 + 34 * i + 14 * chance(i, 116);
			if (x > 480) break;
			const V o = { at(x, 0, -800).x, 0, -800 + 90 * chance(i, 117) };
			tube(piece(on, 0x8a5a34), o, o + V{ 0, -14, 0 }, o + V{ 0, -30, 0 }, 7, 6, 3, 8);
			ball(piece(on, i & 1 ? 0x4fa355 : 0x5cb35c, .1f), o + V{ 0, -58, 0 }, { 32, 38, 28 }, 10, 14);
		}
		for (int i = 0; i < 2; i++)	// two tents
		{
			const V o = at(i ? 566 : 80, 326, -560);
			const uint32_t one = i ? 0x4fa8ef : 0xef6a78;
			for (int s = 0; s < 14; s++)
			{
				const float a = s * 2 * PI / 14, b = a + 2 * PI / 14 + .01f;
				lathe(piece(on, s & 1 ? one : 0xfffaf0, .1f), o, { { 74, -88 }, { 88, 0 } }, 4, a, b);
				lathe(piece(on, s & 1 ? 0xfffaf0 : one, .15f), o, { { 2, -176 }, { 34, -132 }, { 100, -84 }, { 100, -74 } }, 4, a, b);
			}
			hoop(piece(on, 0xffc637, .5f), o + V{ 0, -78, 0 }, { 1, 0, 0 }, { 0, 0, -1 }, 100, 4.5f, 36);
			// its door
			Mesh& door = piece(on, 0x6a3f5c, 0);
			tube(door, o + V{ 0, -2, 82 }, o + V{ 0, -26, 78 }, o + V{ 0, -52, 74 }, [](float t) { return 19 - 13 * t; }, 6, 10);
			pennant(o + V{ 0, -224, 0 }, o + V{ 0, -172, 0 }, 0xffc637);
		}
		for (int i = 0; i < 4; i++) cloud(60 + i * 178, 96 + 34 * chance(i, 100), -900, 19 + 10 * chance(i, 101), 0xffffff);
	}
	if (part == 1)
	{
		const uint32_t stone = 0xcdb6a4, tower = 0xc0a694, seam = 0xb79d8b;
		const float z = -540, y = at(0, 330, z).y, high = 214;
		block(piece(on, stone, .05f), { 0, y - high / 2, z - 30 }, { 470, high / 2, 30 });
		for (int i = 0; i < 13; i++) block(piece(on, stone, .05f), { -444 + i * 74.f, y - high - 13, z - 16 }, { 22, 13, 16 });
		Mesh& bricks = piece(on, seam, .05f);
		for (int i = 0; i < 34; i++) { const float x = -430 + 860 * chance(i, 102), v = y - 22 - 27.f * (i % 7); if (std::fabs(x) < 100 && v > y - 190) continue; block(bricks, { x, v, z + 1 }, { 20, 8, 3 }); }
		// the gate, with its boards and iron
		tube(piece(on, tower, .1f), { 0, y + 40, z - 24 }, { 0, y - 60, z - 24 }, { 0, y - 108, z - 24 }, 82, 82, 4, 34);
		tube(piece(on, 0x8a5f40, .15f), { 0, y + 40, z - 6 }, { 0, y - 60, z - 6 }, { 0, y - 106, z - 6 }, 68, 68, 4, 30);
		for (float x : { -40.f, -14.f, 14.f, 40.f }) tube(piece(on, 0x64442f), { x, y, z - 6 + std::sqrt(68 * 68 - x * x) }, { x, y - 60, z - 6 + std::sqrt(68 * 68 - x * x) }, { x, y - 110, z - 6 + std::sqrt(68 * 68 - x * x) }, 2.5f, 2.5f, 3, 6);
		for (int e : { -1, 1 })
		{
			const V o = { e * 366.f, y, z + 30 };
			lathe(piece(on, tower, .1f), o, { { 70, -262 }, { 70, -240 }, { 62, -228 }, { 62, 0 } }, 26);
			lathe(piece(on, e < 0 ? 0xe2455b : 0x3f7fe8, .3f), o, { { 1, -346 }, { 82, -260 }, { 78, -254 } }, 26);
			pennant(o + V{ 0, -388, 0 }, o + V{ 0, -342, 0 }, 0xffc637);
			tube(piece(on, 0x4c3a52), o + V{ -e * 10.f, -196, 48 }, o + V{ -e * 10.f, -212, 48 }, o + V{ -e * 10.f, -224, 48 }, 14, 14, 3, 14);
			// a banner with a star
			const float x = e * 210.f;
			Mesh& cloth = piece(on, e < 0 ? 0xe2455b : 0x3f7fe8, .1f);
			cloth.both = true;
			std::vector<Corner> g;
			for (int j = 0; j < 6; j++) for (int i = 0; i < 7; i++) { const float u = i / 6.f * 2 - 1, v = j / 5.f; Corner q; q.p = { x + 32 * u, y - 186 + v * (112 - 20 * (1 - std::fabs(u))), z + 14 + 4 * std::sin(u * 5 + v * 2) }; g.push_back(q); }
			surface(cloth, std::move(g), 6, 7, false);
			tube(piece(on, 0x7a4b32), { x - 40, y - 188, z + 14 }, { x, y - 188, z + 14 }, { x + 40, y - 188, z + 14 }, 4, 4, 3, 8);
			puffyStar(piece(on, 0xffc637, .6f), { x, y - 138, z + 20 }, 19, 5);
		}
		for (int i = 0; i < 3; i++) cloud(150 + i * 175, 98 + 24 * chance(i, 100), -900, 16 + 6 * chance(i, 101), 0xfff3e2);
	}
	if (part == 2)
	{
		const V moon = at(540, 100, -900);
		ball(piece(on, 0xffe9b0, .3f), moon, { 58, 58, 58 }, 18, 30);
		for (int i = 0; i < 6; i++) { const V n = unit({ -1 + 2 * chance(i, 120), -1 + 2 * chance(i, 121), 1.1f }); const float r = 9 + 8 * chance(i, 122); ball(piece(on, 0xf2d592, .1f), moon + n * (58 - r * .72f), { r, r, r }, 9, 14); }
		static const uint32_t PUFF[] = { 0xe9c0ec, 0xf6def6, 0xdcaee6 };
		for (int row = 0; row < 3; row++) for (int i = 0; i < 8; i++) { const float z = -960 + row * 190.f, s = small(z), low = (-210 + (210 + z * .1045f) * s) + ground; cloud(-20 + i * 96 + row * 34, low - 7 - 9 * chance(i + row * 9, 107), z, 24, PUFF[(i + row) % 3]); }
		for (int i = 0; i < 5; i++) puffyStar(piece(on, 0xffd54d, .8f), at(60 + 98 * i, 176 + 46 * chance(i, 123), -800), 14 + 6 * chance(i, 124), 6);	// (they hang there)
	}

	// little flags over it all
	for (int s = 0; s < 2; s++)
	{
		const float z = -190;
		const auto rope = [&](float u) { const V a = at(s * 320 - 6 + 332 * u, 118, z); return V{ a.x, a.y + 4 * 40 * u * (1 - u), z }; };
		bow(piece(on, 0xffffff), rope(0), rope(.5f), rope(1), 2.2f, 16);
		for (int i = 0; i < 9; i++)
		{
			const float u = (i + .5f) / 9;
			Mesh& m = piece(on, FEAST[(i + s * 2) % 6] & 0xffffff, .1f);
			m.both = true;
			std::vector<Corner> g;
			for (int j = 0; j < 4; j++) for (int q = 0; q < 5; q++) { const float x = q / 4.f * 2 - 1, v = j / 3.f; Corner n; n.p = rope(u) + V{ x * 13 * (1 - v * .96f), v * 28, 3.5f * std::sin(x * 2 + i) + 7 * v }; g.push_back(n); }
			surface(m, std::move(g), 4, 5, false);
		}
	}

	// the fence, and who looks on behind it
	const uint32_t rail = part == 2 ? 0xb58ad6 : part ? 0x9a6b4a : 0xc08a52, post = blended(rail, 0x1b1350, 30);
	const float z = -270;
	for (float y : { -24.f, -48.f }) for (int s = 0; s < 2; s++) tube(piece(on, rail, .15f), { -430.f + s * 430, y, z }, { -215.f + s * 430, y + 1, z }, { 0.f + s * 430, y, z }, 6.5f, 6.5f, 6, 10);
	for (int i = 0; i < 10; i++) { const float x = -396 + i * 88.f; tube(piece(on, post, .2f), { x, 0, z + 2 }, { x, -30, z + 2 }, { x, -58, z + 2 }, 8.5f, 8, 4, 10); ball(piece(on, rail, .3f), { x, -68, z + 2 }, { 11, 9, 11 }, 8, 12); }
	where.assign(on.size(), Place{});
	for (size_t i = 0; i < looksOn.size(); i++)
	{
		BeastPose pose;
		pose.cheers = i % 3 == 1;
		const size_t was = on.size();
		beastParts(on, looksOn[i], pose);
		Place p;
		const float x = -352 + i * 88.f + 12 * (chance((int)i, 109) - .5f);
		p.turn = about((10 - x) / 420);		// (they look at the fight)
		p.to = { x, 0, z - 44 }; p.size = .235f;
		where.resize(on.size(), p);
		for (size_t j = was; j < on.size(); j++) where[j] = p;
	}

	// (a little larger than the screen: where the picture ends there is a line)
	Scene scene(c.w + 16, c.h + 16, k, W / 2 * k + 8, ground * k + 8, 0, 1400);
	for (size_t i = 0; i < on.size(); i++) scene.add(on[i], where[i]);
	glow::Picture out;
	scene.paint(out);
	putDown(c, out, W / 2 * k, ground * k);
}

}
