#include "res.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include "face.h"

namespace buddies {

namespace {

using aurora::Canvas;

// The head's drawing (face.cpp: about 200 wide, y down) in a game's measure: 50 wide, chin at 0, y up, looking to +z
const float S = .25f, UP = 27, DEEP = 21, BACK = 23;
const float MASK = 113.6f, MASK_Y = -6;	// the sheet of eyes and mouth: half its side, and its middle, in the drawing
const uint32_t WHITE = 0xffffffff;
const int WIDE = 170, HIGH = 210;	// a drawing of hair or a beard as a shape is read from: 2 of the head's units a pixel
const float MID = 10;			// and its middle, down from the head's

struct Bytes
{
	std::vector<uint8_t> v;
	void u8(int x) { v.push_back((uint8_t)x); }
	void u16(int x) { u8(x); u8(x >> 8); }
	void u32(uint32_t x) { u16((int)(x & 0xffff)); u16((int)(x >> 16)); }
	void f32(float x) { uint32_t u; std::memcpy(&u, &x, 4); u32(u); }
	void pad(size_t to) { while (v.size() % to) v.push_back(0); }
	void put(size_t at, uint32_t x) { for (int i = 0; i < 4; i++) v[at + i] = (uint8_t)(x >> (8 * i)); }
};

// --- pictures --------------------------------------------------------------------------------------------------------

enum Format { A4 = 2, RGBA4 = 10 };
// in 8x8 tiles, each in the order the 3DS's graphics chip reads them; the first tile is the picture's top left
std::vector<uint8_t> picture(const Canvas& c, Format format)
{
	Bytes b;
	b.u16(c.w); b.u16(c.h);
	b.u8(1); b.u8(format); b.u8(0); b.u8(0);
	std::vector<int> px;
	for (int ty = 0; ty < c.h; ty += 8) for (int tx = 0; tx < c.w; tx += 8) for (int i = 0; i < 64; i++)
	{
		const int x = (i & 1) | (i >> 1 & 2) | (i >> 2 & 4), y = (i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4);
		const uint32_t p = c.px[(size_t)(ty + y) * c.w + tx + x];
		auto four = [&](int s) { return (int)(((p >> s & 255) * 15 + 127) / 255); };
		px.push_back(format == A4 ? four(24) : four(16) << 12 | four(8) << 8 | four(0) << 4 | four(24));
	}
	if (format == A4) for (size_t i = 0; i < px.size(); i += 2) b.u8(px[i] | px[i + 1] << 4);
	else for (int p : px) b.u16(p);
	return b.v;
}
// a drawing on nothing; the matrix puts -1..1 (or the measure asked for) on the picture
template <class F> std::vector<uint8_t> drawn(int w, int h, Format format, float halfW, float halfH, float midX, float midY, F draw)
{
	Canvas c(w, h);
	std::fill(c.px.begin(), c.px.end(), 0u);
	Brush b(c);
	b.raw = b.flat = true;
	b.place(w / 2.f, h / 2.f, w / 2.f / halfW, h / 2.f / halfH);
	b.place(-midX, -midY, 1, 1);
	draw(b);
	return picture(c, format);
}

// --- shapes ----------------------------------------------------------------------------------------------------------

struct Vertex { float x, y, z, nx, ny, nz, u, v; };
struct Shape
{
	std::vector<Vertex> v;
	std::vector<int> tri;
	void face(int a, int b, int c) { tri.push_back(a); tri.push_back(b); tri.push_back(c); }
	// each corner's direction from the triangles round it
	void light()
	{
		for (Vertex& a : v) a.nx = a.ny = a.nz = 0;
		for (size_t i = 0; i + 2 < tri.size(); i += 3)
		{
			const Vertex &a = v[tri[i]], &b = v[tri[i + 1]], &c = v[tri[i + 2]];
			const float x1 = b.x - a.x, y1 = b.y - a.y, z1 = b.z - a.z, x2 = c.x - a.x, y2 = c.y - a.y, z2 = c.z - a.z;
			const float nx = y1 * z2 - z1 * y2, ny = z1 * x2 - x1 * z2, nz = x1 * y2 - y1 * x2;
			for (int k = 0; k < 3; k++) { Vertex& d = v[tri[i + k]]; d.nx += nx; d.ny += ny; d.nz += nz; }
		}
		for (Vertex& a : v)
		{
			const float l = std::sqrt(a.nx * a.nx + a.ny * a.ny + a.nz * a.nz);
			if (l > 1e-6f) { a.nx /= l; a.ny /= l; a.nz /= l; } else { a.nx = a.ny = 0; a.nz = 1; }
		}
	}
};
int fixed(float x, float by) { return std::max(-32768, std::min(32767, (int)std::lround(x * by))); }
void model(Bytes& b, const Shape& s, bool uv, bool canvas = false)
{
	const int n = (int)s.v.size();
	if (!n) { b.u32(0); b.u32(0); return; }
	b.u16(n); b.u16(n); b.u16(uv ? n : 0); b.u16(1);
	for (const Vertex& a : s.v)
	{
		for (float p : { a.x, a.y, a.z, a.nx, a.ny, a.nz }) b.u16(fixed(p, 256));
		if (uv) { b.u16(fixed(a.u, 8192)); b.u16(fixed(a.v, 8192)); }
	}
	b.u16(4); b.u16((int)s.tri.size());
	for (int i : s.tri) b.u8(i);
	if (canvas) for (size_t i = 0; i < s.tri.size() / 3; i++) b.u16(0);
	b.pad(4);
}

// how far from the middle a head's edge is, in each direction: what makes a flat outline round
struct Round
{
	std::vector<float> r;
	explicit Round(const std::vector<Point>& outline) : r(180, 1.f)
	{
		for (int i = 0; i < 180; i++)
		{
			const float a = i * 3.14159265f / 90, dx = std::cos(a), dy = std::sin(a);
			for (size_t k = 0; k < outline.size(); k++)
			{
				const Point p = outline[k], q = outline[(k + 1) % outline.size()];
				const float ex = q.x - p.x, ey = q.y - p.y, d = dx * ey - dy * ex;
				if (std::fabs(d) < 1e-6f) continue;
				const float t = (p.x * ey - p.y * ex) / d, s = (p.x * dy - p.y * dx) / d;
				if (t > 0 && s >= 0 && s <= 1) r[i] = std::max(r[i], t);
			}
		}
	}
	void both(const Round& o) { for (int i = 0; i < 180; i++) r[i] = std::max(r[i], o.r[i]); }
	float edge(float a) const { a = a * 90 / 3.14159265f; a = std::fmod(a + 360, 180.f); const int i = (int)a % 180; return r[i] + (r[(i + 1) % 180] - r[i]) * (a - (int)a); }
	// 1 in the middle, 0 at the edge and beyond
	float dome(float x, float y) const { const float d = std::hypot(x, y); const float t = d < 1e-3f ? 0 : d / edge(std::atan2(y, x)); return t >= 1 ? 0 : std::sqrt(1 - t * t); }
};

Vertex at(float x, float y, float z)	// from the drawing's measure to the game's
{
	return { x * S, UP - y * S, z, 0, 0, 1, (x / MASK + 1) / 2, (1 - (y - MASK_Y) / MASK) / 2 };
}

// The whole head: rings from the nose out to the edge, and on behind
Shape head(int face)
{
	const Round o(headOutline(face));
	Shape s;
	s.v.push_back(at(0, 0, DEEP));
	const int SIDES = 24;
	const float rings[] = { .4f, .7f, .9f, 1, .86f, .5f };
	for (int k = 0; k < 6; k++) for (int i = 0; i < SIDES; i++)
	{
		const float a = i * 2 * 3.14159265f / SIDES, d = rings[k] * o.edge(a), z = std::sqrt(std::max(0.f, 1 - rings[k] * rings[k]));
		s.v.push_back(at(d * std::cos(a), d * std::sin(a), k < 4 ? DEEP * z : -BACK * z));
	}
	s.v.push_back(at(0, 0, -BACK));
	const int last = (int)s.v.size() - 1;
	for (int i = 0; i < SIDES; i++)
	{
		const int n = (i + 1) % SIDES;	// (the drawing's y goes down: round the other way)
		s.face(0, 1 + n, 1 + i);
		for (int k = 0; k + 1 < 6; k++) { const int p = 1 + k * SIDES, q = p + SIDES; s.face(p + i, p + n, q + i); s.face(p + n, q + n, q + i); }
		s.face(last, 1 + 5 * SIDES + i, 1 + 5 * SIDES + n);
	}
	// ears
	for (int side = -1; side <= 1; side += 2)
	{
		const float x = side * (o.edge(side > 0 ? 0 : 3.14159265f) + 3);
		const int first = (int)s.v.size();
		s.v.push_back(at(x + side * 3, 6, 3));
		for (int i = 0; i < 8; i++) { const float a = i * 2 * 3.14159265f / 8; s.v.push_back(at(x + 17 * std::cos(a), 6 + 24 * std::sin(a), 0)); }
		s.v.push_back(at(x + side * 3, 6, -3));
		for (int i = 0; i < 8; i++) { const int n = (i + 1) % 8; s.face(first, first + 1 + n, first + 1 + i); s.face(first + 9, first + 1 + i, first + 1 + n); }
	}
	s.light();
	return s;
}

// what the eyes and mouth are laid on: a sheet over the front of the head
Shape sheet(int face)
{
	const Round o(headOutline(face));
	Shape s;
	const int N = 8;
	for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++)
	{
		const float x = (i * 2.f / N - 1) * 84, y = (j * 2.f / N - 1) * 88 + MASK_Y;
		// (what would stick out over the edge stays on it)
		const float d = std::hypot(x, y), e = o.edge(std::atan2(y, x)) * .95f, k = d > e ? e / d : 1;
		s.v.push_back(at(x * k, y * k, DEEP * o.dome(x * k, y * k) + .35f));
	}
	for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { const int a = j * (N + 1) + i, b = a + 1, c = a + N + 1, d = c + 1; s.face(a, c, b); s.face(b, c, d); }
	s.light();
	return s;
}

// A flat drawing as a surface: where it is drawn, at the height given for each place. Its edge is found between the
// points of a coarse grid, so few corners give a smooth outline. dir 1 looks forward, -1 back.
template <class Z> void surface(Shape& s, const Canvas& c, float cell, int dir, Z z, const Round* hug = nullptr)
{
	// (the canvas: 1 pixel is 2 of the drawing's units, its middle at 0,MID)
	auto full = [&](float x, float y)
	{
		float sum = 0;
		const float r = cell * .22f;
		for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++)
		{
			const int px = (int)std::lround((x + i * r) / 2 + c.w / 2.f), py = (int)std::lround((y + j * r - MID) / 2 + c.h / 2.f);
			if (px >= 0 && py >= 0 && px < c.w && py < c.h) sum += (float)(c.px[(size_t)py * c.w + px] >> 24) / 255;
		}
		return sum / 9 - .5f;
	};
	const int nx = (int)(c.w * 2 / cell) / 2 + 1, ny = (int)(c.h * 2 / cell) / 2 + 1, W = 2 * nx + 1, H = 2 * ny + 1;
	std::vector<float> f((size_t)W * H);
	for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) f[(size_t)j * W + i] = full((i - nx) * cell, (j - ny) * cell + MID);
	std::vector<int> node((size_t)W * H, -1), right(node), down(node);
	auto put = [&](float x, float y)
	{
		float k = 1;
		if (hug && y > -70)
		{
			// beside the face it lies close to the head: from the side it would stand off like a wing
			const float d = std::hypot(x, y), e = hug->edge(std::atan2(y, x)) * 1.03f;
			if (d > e) k = 1 + (e / d - 1) * std::min(1.f, (y + 70) / 40);
		}
		s.v.push_back(at(x * k, y * k, z(x * k, y * k)));
		return (int)s.v.size() - 1;
	};
	auto corner = [&](int i, int j) { int& k = node[(size_t)j * W + i]; if (k < 0) k = put((i - nx) * cell, (j - ny) * cell + MID); return k; };
	auto between = [&](std::vector<int>& kept, int i, int j, int i2, int j2)
	{
		int& k = kept[(size_t)j * W + i];
		if (k >= 0) return k;
		const float a = f[(size_t)j * W + i], b = f[(size_t)j2 * W + i2], t = std::max(.08f, std::min(.92f, a / (a - b)));
		return k = put((i + (i2 - i) * t - nx) * cell, (j + (j2 - j) * t - ny) * cell + MID);
	};
	for (int j = 0; j + 1 < H; j++) for (int i = 0; i + 1 < W; i++)
	{
		const int ci[4] = { i, i + 1, i + 1, i }, cj[4] = { j, j, j + 1, j + 1 };
		std::vector<int> ring;
		for (int k = 0; k < 4; k++)
		{
			const int n = (k + 1) % 4;
			const bool in = f[(size_t)cj[k] * W + ci[k]] > 0, next = f[(size_t)cj[n] * W + ci[n]] > 0;
			if (in) ring.push_back(corner(ci[k], cj[k]));
			if (in != next) ring.push_back(k == 0 ? between(right, i, j, i + 1, j) : k == 1 ? between(down, i + 1, j, i + 1, j + 1) : k == 2 ? between(right, i, j + 1, i + 1, j + 1) : between(down, i, j, i, j + 1));
		}
		for (size_t k = 2; k < ring.size(); k++) { if (dir > 0) s.face(ring[0], ring[k], ring[k - 1]); else s.face(ring[0], ring[k - 1], ring[k]); }
	}
}

const Round& allHeads(float grow)	// around every head there is: hair fits them all
{
	static const Round near = [] { Round r(headOutline(0, 4)); for (int f = 1; f < FACES; f++) r.both(Round(headOutline(f, 4))); return r; }();
	static const Round far = [] { Round r(headOutline(0, 22)); for (int f = 1; f < FACES; f++) r.both(Round(headOutline(f, 22))); return r; }();
	return grow > 10 ? far : near;
}

// The hair lying on the skull: over the top and the sides as far as the ears, and down the back to the neck. bald: only
// round the back and sides
void skull(Shape& s, bool bald)
{
	const Round& o = allHeads(0);
	const int SIDES = 18, first = (int)s.v.size();
	const float grow = 1.035f;
	for (int k = 0; k < 4; k++) for (int i = 0; i < SIDES; i++)
	{
		// the ring's place from the front edge (over the forehead's end, or behind the ear) to the middle of the back
		const float a = i * 2 * 3.14159265f / SIDES, down = std::sin(a);	// down: 1 under the chin, -1 on top
		const float begin = down < -.1f ? .62f : down < .3f ? -.12f : -.55f, turn = begin + (-1.571f - begin) * k / 4;	// the angle forward of the edge
		const float r = std::cos(turn) * grow, z = std::sin(turn);
		const float d = r * o.edge(a);
		s.v.push_back(at(d * std::cos(a), d * std::sin(a) - 2, z * (z > 0 ? DEEP + 1.4f : BACK + 2.2f)));
	}
	s.v.push_back(at(0, 0, -BACK - 2.2f));
	const int last = (int)s.v.size() - 1;
	auto keep = [&](int x, int y, int z)
	{
		const float top = UP + 40 * S, low = std::min({ s.v[x].y, s.v[y].y, s.v[z].y });
		if (!bald || low < top) s.face(x, y, z);
	};
	for (int i = 0; i < SIDES; i++)
	{
		const int n = (i + 1) % SIDES;
		for (int k = 0; k < 3; k++) { const int p = first + k * SIDES, q = p + SIDES; keep(p + i, p + n, q + i); keep(p + n, q + n, q + i); }
		keep(last, first + 3 * SIDES + i, first + 3 * SIDES + n);
	}
}

Shape hairShape(int hair)
{
	Canvas front(WIDE, HIGH), all(WIDE, HIGH);
	for (Canvas* c : { &front, &all })
	{
		std::fill(c->px.begin(), c->px.end(), 0u);
		Brush b(*c);
		b.raw = b.flat = true;
		b.place(c->w / 2.f, c->h / 2.f - MID / 2, .5f, .5f);
		drawHair(b, hair, true, WHITE);
		if (c == &all) drawHair(b, hair, false, WHITE);
	}
	// what stands out from the head or hangs beside it
	const Round &in = allHeads(0), &out = allHeads(22);
	for (int y = 0; y < all.h; y++) for (int x = 0; x < all.w; x++) if (in.dome((x - all.w / 2.f) * 2, (y - all.h / 2.f) * 2 + MID) > .55f) all.px[(size_t)y * all.w + x] = 0;
	const std::vector<int>& o = order(HAIRS);
	const bool bald = (std::find(o.begin(), o.end(), hair) - o.begin()) % 12 == 7;
	// the finest grid whose corners stay few: 264 of these are in the file
	for (float cell = 15; ; cell += 1.5f)
	{
		Shape s;
		skull(s, bald);
		surface(s, front, cell, 1, [&](float x, float y) { return (DEEP + 2.6f) * out.dome(x, y) + .6f; }, &in);
		const int before = (int)s.v.size();
		surface(s, all, cell * 1.3f, 1, [&](float x, float y) { return 1.5f + 4 * out.dome(x, y); });
		const int sheet = (int)s.v.size() - before, faces = (int)s.tri.size();
		// its other side: the same corners further back, turned round
		for (int i = 0; i < sheet; i++) { Vertex v = s.v[before + i]; v.z = -6 - v.z; s.v.push_back(v); }
		for (int i = 0; i + 2 < faces; i += 3) if (s.tri[i] >= before) s.face(s.tri[i] + sheet, s.tri[i + 2] + sheet, s.tri[i + 1] + sheet);
		if (s.v.size() <= 175 || cell > 60) { s.light(); return s; }
	}
}

Shape mirrored(Shape s)
{
	for (Vertex& a : s.v) { a.x = -a.x; a.nx = -a.nx; }
	for (size_t i = 0; i + 2 < s.tri.size(); i += 3) std::swap(s.tri[i], s.tri[i + 1]);
	return s;
}

Shape beardShape(int beard)
{
	Canvas c(WIDE, HIGH);
	std::fill(c.px.begin(), c.px.end(), 0u);
	Brush b(c);
	b.raw = b.flat = true;
	b.place(c.w / 2.f, c.h / 2.f - MID / 2, .5f, .5f);
	drawBeardOf(b, beard, WHITE);
	Shape s;
	surface(s, c, 13, 1, [&](float x, float y) { return (DEEP + 1.5f) * allHeads(22).dome(x, y) + .8f; });
	surface(s, c, 17, -1, [&](float, float) { return 0.f; });
	s.light();
	return s;
}

Shape square(float w, float h, float z)
{
	Shape s;
	for (int i = 0; i < 4; i++) { Vertex a = { i & 1 ? w : -w, i & 2 ? h : -h, z, 0, 0, 1, i & 1 ? 1.f : 0, i & 2 ? 1.f : 0 }; s.v.push_back(a); }
	s.face(0, 1, 2); s.face(1, 3, 2);
	return s;
}

// a small round nose; the line on it is a picture
Shape noseShape(int kind)
{
	const float wide = 1.5f + (kind * 7 % 5) * .28f, tall = 1.5f + (kind * 5 % 4) * .4f, out = 1.6f + (kind * 3 % 4) * .4f;
	Shape s;
	s.v.push_back({ 0, 0, out, 0, 0, 1, 0, 0 });
	for (int k = 1; k <= 2; k++) for (int i = 0; i < 10; i++)
	{
		const float a = i * 2 * 3.14159265f / 10, r = k == 1 ? .62f : 1;
		s.v.push_back({ wide * r * std::cos(a), tall * r * std::sin(a), k == 1 ? out * .72f : -1.f, 0, 0, 1, 0, 0 });
	}
	for (int i = 0; i < 10; i++) { const int n = (i + 1) % 10; s.face(0, 1 + i, 1 + n); s.face(1 + i, 11 + i, 1 + n); s.face(1 + n, 11 + i, 11 + n); }
	s.light();
	return s;
}

// one group of parts: how many, the longest, where each begins (the same one twice is there once), the parts
void group(Bytes& out, const std::vector<std::vector<uint8_t>>& items)
{
	size_t most = 0;
	for (const auto& i : items) most = std::max(most, (i.size() + 3) / 4 * 4);
	out.u16((int)items.size()); out.u16((int)most);
	uint32_t where = 0;
	for (const auto& i : items) { out.u32(where); where += (uint32_t)((i.size() + 3) / 4 * 4); }
	out.u32(where);
	for (const auto& i : items) { out.v.insert(out.v.end(), i.begin(), i.end()); out.pad(4); }
}

}

std::vector<uint8_t> faceParts()
{
	std::vector<std::vector<uint8_t>> parts[20];
	auto shape = [&](int group, const Shape& s, bool uv, const std::vector<float>& before = {}, bool canvas = false)
	{
		Bytes b;
		for (float f : before) b.f32(f);
		model(b, s, uv, canvas);
		parts[group].push_back(b.v);
	};
	for (int i = 0; i < 4; i++) shape(0, i ? beardShape(i) : Shape(), false);
	for (int i = 0; i < HAIRS * 2; i++) { parts[1].push_back({}); parts[3].push_back({}); }		// (nothing on the hair; the head has its own top)
	// a head: where hair, nose and beard sit on it
	for (int i = 0; i < FACES; i++)
	{
		shape(2, head(i), true, { 0, 0, 0, 0, UP + 1.2f, DEEP - .3f, 0, 0, 0 });
		shape(6, sheet(i), true, {}, true);
	}
	shape(4, square(24.4f, 12.2f, 2.5f), true);
	const std::vector<float> hats(18, 0.f);
	for (int i = 0; i < HAIRS; i++) { const Shape s = hairShape(i); shape(5, s, false, hats); shape(5, mirrored(s), false, hats); }
	for (int i = 0; i < NOSES; i++) { shape(7, square(6.5f, 6.5f, 3.4f), true); shape(8, noseShape(i), false); }
	for (int i = 0; i < HAIRS; i++) parts[9].push_back({});
	// eyes: the game paints red black, green white and blue the eye's own colour. Two more than one can choose: asleep
	EyeInk e;
	e.line = 0xffff0000; e.white = e.shine = 0xff00ff00; e.iris = 0xff0000ff;
	for (int i = 0; i < EYES + 2; i++) parts[10].push_back(drawn(32, 32, RGBA4, 1.06f, 1.06f, 0, 0, [&](Brush& b) { drawEye(b, i < EYES ? i : order(EYES)[i == EYES ? 9 : 7], -1, e); }));
	for (int i = 0; i < BROWS; i++) parts[11].push_back(drawn(32, 32, A4, 1.06f, 1.06f, 0, 0, [&](Brush& b) { drawBrow(b, i, -1, WHITE); }));
	// beards that lie on the skin (the last two), wrinkles and make-up: on the same sheet as the face
	for (int i = 0; i < 3; i++) parts[12].push_back(drawn(32, 32, A4, MASK, MASK, 0, MASK_Y, [&](Brush& b) { if (i) drawBeardOf(b, i + 3, WHITE); }));
	for (int i = 0; i < WRINKLES; i++) parts[13].push_back(drawn(64, 64, A4, MASK, MASK, 0, MASK_Y, [&](Brush& b) { drawMarks(b, i, 0, SKIN[1]); }));
	for (int i = 0; i < MAKEUPS; i++) parts[14].push_back(drawn(32, 32, RGBA4, MASK, MASK, 0, MASK_Y, [&](Brush& b) { drawMarks(b, 0, i, SKIN[1]); }));
	for (int i = 0; i < GLASSES; i++) parts[15].push_back(drawn(64, 32, A4, 1.06f, .53f, 0, 0, [&](Brush& b) { drawGlasses(b, i, WHITE, 0); }));
	for (int i = 0; i < 2; i++) parts[16].push_back(drawn(8, 8, A4, 1, 1, 0, 0, [&](Brush& b) { if (i) b.oval(0, 0, .8f, .8f).fill(WHITE); }));
	// mouths: red the darker lip and the line, green the lighter one, blue the teeth
	MouthInk m;
	m.line = m.upper = m.inside = 0xffff0000; m.lower = 0xff00ff00; m.teeth = 0xff0000ff;
	for (int i = 0; i < MOUTHS + 1; i++) parts[17].push_back(drawn(32, 32, RGBA4, 1.06f, 1.06f, 0, 0, [&](Brush& b) { drawMouth(b, i < MOUTHS ? i : order(MOUTHS)[25], m); }));
	// a moustache is drawn half, and shown twice
	for (int i = 0; i < MUSTACHES; i++) parts[18].push_back(drawn(32, 32, A4, .5f, .8f, -.5f, 0, [&](Brush& b) { drawMustache(b, i, WHITE); }));
	for (int i = 0; i < NOSES; i++) parts[19].push_back(drawn(32, 32, RGBA4, 1.06f, 1.06f, 0, 0, [&](Brush& b) { drawNose(b, i, 0xff5a3222); }));

	Bytes out;
	out.u16(20); out.u16(0x0509);
	for (int i = 0; i < 20; i++) out.u32(0);
	for (int i = 0; i < 20; i++) { out.put(4 + i * 4, (uint32_t)out.v.size()); group(out, parts[i]); }
	return out.v;
}

std::vector<uint8_t> facePackage()
{
	const std::vector<uint8_t> file = faceParts();
	// the file system inside (RomFS, its third level): one folder, one file
	Bytes fs;
	const char* const name = "CFL_Res.dat";
	const int letters = 11, entry = 32 + 24;	// (the name in 16 bits a letter, filled up to 4)
	const uint32_t at[] = { 0x28, 0x34, 0x4c, 0x58 };	// folders' index, folders, files' index, files
	const uint32_t data = (at[3] + entry + 15) / 16 * 16;
	for (uint32_t x : { 0x28u, at[0], 0x0cu, at[1], 0x18u, at[2], 0x0cu, at[3], (uint32_t)entry, data }) fs.u32(x);
	// (three places in each index; the folder's is worked out from its parent, 0, and its empty name: (0 ^ 123456789) % 3)
	auto place = [&](uint32_t parent, const char* s) { uint32_t h = parent ^ 123456789; for (; *s; s++) { h = h >> 5 | h << 27; h ^= (uint8_t)*s; } return h % 3; };
	for (uint32_t i = 0; i < 3; i++) fs.u32(i == place(0, "") ? 0 : 0xffffffff);
	fs.u32(0); fs.u32(0xffffffff); fs.u32(0xffffffff); fs.u32(0); fs.u32(0xffffffff); fs.u32(0);
	for (uint32_t i = 0; i < 3; i++) fs.u32(i == place(0, name) ? 0 : 0xffffffff);
	fs.u32(0); fs.u32(0xffffffff); fs.u32(0); fs.u32(0); fs.u32((uint32_t)file.size()); fs.u32(0); fs.u32(0xffffffff); fs.u32(letters * 2);
	for (int i = 0; i < letters; i++) fs.u16(name[i]);
	fs.pad(4);
	while (fs.v.size() < data) fs.u8(0);
	fs.v.insert(fs.v.end(), file.begin(), file.end());
	fs.pad(0x200);

	// the package round it (NCCH), not locked: a header, then the file system after a page the core steps over
	Bytes out;
	out.v.assign(0x200, 0);
	const uint32_t blocks = (uint32_t)((0x1000 + fs.v.size()) / 0x200);
	std::memcpy(&out.v[0x100], "NCCH", 4);
	out.put(0x104, blocks + 1);
	out.put(0x118, 0x00010202); out.put(0x11c, 0x0004009b);
	std::memcpy(&out.v[0x150], "AURORA-BUDDIES", 14);	// (the product code: how we know our own)
	out.v[0x15e] = REVISION;
	out.v[0x18c] = 1;		// for every 3DS
	out.v[0x18d] = 1;		// data, no program
	out.v[0x18f] = 4;		// not locked
	out.put(0x1b0, 1); out.put(0x1b4, blocks);
	out.v.resize(0x200 + 0x1000, 0);
	std::memcpy(&out.v[0x200], "IVFC", 4);
	out.v.insert(out.v.end(), fs.v.begin(), fs.v.end());
	return out.v;
}

int packageRevision(const std::vector<uint8_t>& s) { return s.size() >= 0x200 && !std::memcmp(&s[0x100], "NCCH", 4) && !std::memcmp(&s[0x150], "AURORA-BUDDIES", 14) ? s[0x15e] : 0; }

}
