// Solid things of the menu's own (giants.cpp, beasts.cpp, arena.cpp), made with Starlight's 3D engine (glow/glow.h): what
// they have in common, and how a finished picture gets onto the screen.
#pragma once
#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>
#include "../aurora/draw.h"
#include "../buddies/wood.h"
#include "../glow/glow.h"

namespace menu {

using Parts = std::deque<glow::Mesh>;		// (a mesh has to stay where it is until the picture is painted)

inline void putDown(aurora::Canvas& c, const glow::Picture& s, float x, float y, int low = 1 << 20)	// x, y: pixels, where its origin goes; low: nothing below that
{
	const int X = (int)std::lround(x) + s.x, Y = (int)std::lround(y) + s.y;
	for (int j = std::max(0, -Y); j < s.h && Y + j < std::min(c.h, low); j++)
	{
		const uint32_t* p = &s.px[(size_t)j * s.w];
		uint32_t* row = &c.px[(size_t)(Y + j) * c.w];
		for (int i = std::max(0, -X); i < s.w && X + i < c.w; i++)
			if (p[i] >> 24 == 255) row[X + i] = p[i];
			else if (p[i] >> 24) aurora::blend(row[X + i], p[i], 1);
	}
}

// a curved line that goes through m halfway
inline void bow(glow::Mesh& q, glow::V a, glow::V m, glow::V b, float r, int steps = 7) { glow::tube(q, a, m * 2 - (a + b) * .5f, b, r, r, steps, 8); }

// longer or flatter
inline glow::Turn sized(float x, float y, float z) { glow::Turn t; t.m[0] = x; t.m[4] = y; t.m[8] = z; return t; }

// a ring round o, R wide and r thick; u and v: two ways across it (u to the right and v down: it looks at us)
inline void hoop(glow::Mesh& m, glow::V o, glow::V u, glow::V v, float R, float r, int cols = 30)
{
	const glow::V n = glow::cross(u, v);
	const int rows = 9;
	std::vector<glow::Corner> g;
	for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++)
	{
		const float a = 2 * glow::PI * j / (rows - 1), b = 2 * glow::PI * i / cols;
		glow::Corner c;
		c.p = o + (u * std::cos(b) + v * std::sin(b)) * (R + r * std::cos(a)) + n * (r * std::sin(a));
		g.push_back(c);
	}
	glow::surface(m, std::move(g), rows, cols, true);
}

// what a potter makes: at o, as wide as each point's x and as high as its y, from the top down, with edges between them.
// from and to: only a piece of the round
inline void lathe(glow::Mesh& m, glow::V o, const std::vector<glow::V>& shape, int cols, float from = 0, float to = 2 * glow::PI)
{
	std::vector<glow::V> rows;
	for (size_t i = 0; i + 1 < shape.size(); i++) for (float t : { 0.f, .03f, .97f }) rows.push_back(shape[i] + (shape[i + 1] - shape[i]) * t);
	rows.push_back(shape.back());
	const bool ring = to - from > 6.28f;
	std::vector<glow::Corner> g;
	for (const glow::V& r : rows) for (int i = 0; i < cols; i++)
	{
		const float a = from + (to - from) * i / (ring ? cols : cols - 1);
		glow::Corner c;
		c.p = o + glow::V{ r.x * std::sin(a), r.y, r.x * std::cos(a) };
		g.push_back(c);
	}
	glow::surface(m, std::move(g), (int)rows.size(), cols, ring);
}

// a flat piece with four corners, seen from where a, b, c, d are its top left, top right, bottom left and bottom right
inline void sheet(glow::Mesh& m, glow::V a, glow::V b, glow::V c, glow::V d)
{
	std::vector<glow::Corner> g(4);
	g[0].p = a; g[1].p = b; g[2].p = c; g[3].p = d;
	glow::surface(m, std::move(g), 2, 2, false);
}

// a box: the middle, and half its width, height and depth (its back and its bottom are never seen)
inline void block(glow::Mesh& m, glow::V o, glow::V h)
{
	const auto p = [&](float x, float y, float z) { return o + glow::V{ x * h.x, y * h.y, z * h.z }; };
	sheet(m, p(-1, -1, 1), p(1, -1, 1), p(-1, 1, 1), p(1, 1, 1));
	sheet(m, p(-1, -1, -1), p(1, -1, -1), p(-1, -1, 1), p(1, -1, 1));
	sheet(m, p(-1, -1, -1), p(-1, -1, 1), p(-1, 1, -1), p(-1, 1, 1));
	sheet(m, p(1, -1, 1), p(1, -1, -1), p(1, 1, 1), p(1, 1, -1));
}

// a star like a pillow, looking ahead
inline void puffyStar(glow::Mesh& m, glow::V o, float r, float deep)
{
	const int rows = 11, cols = 40;
	std::vector<glow::Corner> g;
	for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++)
	{
		const float a = glow::PI * j / (rows - 1), b = 2 * glow::PI * i / cols, point = .5f + .5f * std::cos(5 * b), far = r * (.52f + .48f * point) * std::sin(a);
		glow::Corner c;
		// (seen from the front the poles are its middle, so the rows go outwards and the columns the other way round)
		c.p = { o.x - far * std::sin(b), o.y - far * std::cos(b), o.z + deep * std::cos(a) };
		g.push_back(c);
	}
	glow::surface(m, std::move(g), rows, cols, true);
}

// all the parts in one picture, just as big as it has to be
inline glow::Picture picture(const Parts& on, const glow::Place& p, float k)
{
	float b[4] = { 1e9f, 1e9f, -1e9f, -1e9f };
	for (const glow::Mesh& m : on) glow::room(m, p, b);
	const float left = std::ceil(-b[0] * k) + 2, top = std::ceil(-b[1] * k) + 2;
	glow::Scene scene((int)(left + b[2] * k) + 3, (int)(top + b[3] * k) + 3, k, left, top);
	for (const glow::Mesh& m : on) scene.add(m, p);
	glow::Picture out;
	scene.paint(out);
	return out;
}

}
