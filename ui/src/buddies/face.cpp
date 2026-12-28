#include "face.h"
#include <algorithm>
#include <cmath>
#include "../aurora/draw.h"

namespace buddies {

const uint32_t SKIN[SKINS] = { 0xffffdcbe, 0xfff7c08a, 0xffe0955c, 0xffffc6b4, 0xffa9673a, 0xff6b4226 };
const uint32_t HAIR_COLOR[HAIR_COLORS] = { 0xff221e2a, 0xff4b2c1c, 0xff6e2f22, 0xff8a5630, 0xff8b8996, 0xff6d5a36, 0xffa97a35, 0xffe9c468 };
const uint32_t EYE_COLOR[EYE_COLORS] = { 0xff1c1a24, 0xff77757f, 0xff6e4326, 0xff71753a, 0xff3f63c4, 0xff35896a };
const uint32_t LIP[MOUTH_COLORS] = { 0xffd2623a, 0xffb8262c, 0xffe85a62, 0xffef9a76, 0xff8a4b3a };
const uint32_t GLASS_COLOR[GLASS_COLORS] = { 0xff25222e, 0xff65401f, 0xffb42a2e, 0xff3453a6, 0xffa8792a, 0xff8d8d9b };
const uint32_t SHIRT[SHIRTS] = { 0xffe2413d, 0xfff58a2e, 0xfff7cf3b, 0xff8ed23f, 0xff2f8f4b, 0xff3c6be0, 0xff4fc3ee, 0xfff27fae, 0xff8a57e0, 0xff7a5236, 0xfff1eff8, 0xff2c2a36 };
const char* const SHIRT_NAME[SHIRTS] = { "Red", "Orange", "Yellow", "Lime", "Green", "Blue", "Sky", "Pink", "Purple", "Brown", "White", "Black" };

namespace {

const float PI = 3.14159265f;

uint32_t mix(uint32_t a, uint32_t b, float t)
{
	auto ch = [&](int s) { const float x = (float)(a >> s & 255), y = (float)(b >> s & 255); return (uint32_t)(x + (y - x) * t + .5f) << s; };
	return 0xff000000u | ch(16) | ch(8) | ch(0);
}
uint32_t dark(uint32_t c, float t) { return mix(c, 0xff140a24, t); }
uint32_t light(uint32_t c, float t) { return mix(c, 0xffffffff, t); }
uint32_t faint(uint32_t c, float a) { return (c & 0xffffff) | (uint32_t)(a * 255) << 24; }

}

// --- shapes ----------------------------------------------------------------------------------------------------------

static Point through(const Brush::Matrix& m, float x, float y) { return { m.a * x + m.c * y + m.x, m.b * x + m.d * y + m.y }; }

Brush::Matrix Brush::place(float x, float y, float sx, float sy, float turn)
{
	const Matrix was = m;
	const float co = std::cos(turn), si = std::sin(turn);
	const Point o = through(m, x, y);
	const float a = co * sx, b = si * sx, c2 = -si * sy, d = co * sy;
	m = { was.a * a + was.c * b, was.b * a + was.d * b, was.a * c2 + was.c * d, was.b * c2 + was.d * d, o.x, o.y };
	return was;
}

Brush& Brush::move(float x, float y) { parts.push_back({ through(m, x, y) }); return *this; }
Brush& Brush::line(float x, float y) { parts.back().push_back(through(m, x, y)); return *this; }
Brush& Brush::curve(float x1, float y1, float x2, float y2, float x, float y)
{
	const Point p0 = parts.back().back(), p1 = through(m, x1, y1), p2 = through(m, x2, y2), p3 = through(m, x, y);
	const float len = std::hypot(p1.x - p0.x, p1.y - p0.y) + std::hypot(p2.x - p1.x, p2.y - p1.y) + std::hypot(p3.x - p2.x, p3.y - p2.y);
	const int n = std::max(3, std::min(24, (int)(std::sqrt(len) * 1.4f)));
	for (int i = 1; i <= n; i++)
	{
		const float t = (float)i / n, u = 1 - t, a = u * u * u, b = 3 * u * u * t, c2 = 3 * u * t * t, d = t * t * t;
		parts.back().push_back({ a * p0.x + b * p1.x + c2 * p2.x + d * p3.x, a * p0.y + b * p1.y + c2 * p2.y + d * p3.y });
	}
	return *this;
}
Brush& Brush::bend(float x1, float y1, float x, float y)
{
	// the same curve with two control points; they lie on the canvas, so the matrix is stepped over for them
	const Point p0 = parts.back().back(), q = through(m, x1, y1), p3 = through(m, x, y);
	const Matrix was = m;
	m = Matrix();
	curve(p0.x + (q.x - p0.x) * 2 / 3, p0.y + (q.y - p0.y) * 2 / 3, p3.x + (q.x - p3.x) * 2 / 3, p3.y + (q.y - p3.y) * 2 / 3, p3.x, p3.y);
	m = was;
	return *this;
}
Brush& Brush::oval(float x, float y, float rx, float ry)
{
	const float k = .5523f;
	move(x + rx, y);
	curve(x + rx, y + ry * k, x + rx * k, y + ry, x, y + ry);
	curve(x - rx * k, y + ry, x - rx, y + ry * k, x - rx, y);
	curve(x - rx, y - ry * k, x - rx * k, y - ry, x, y - ry);
	return curve(x + rx * k, y - ry, x + rx, y - ry * k, x + rx, y);
}
Brush& Brush::box(float x, float y, float w, float h, float r)
{
	r = std::min(r, std::min(w, h) / 2);
	const float k = r * .4477f;
	move(x + r, y).line(x + w - r, y).curve(x + w - k, y, x + w, y + k, x + w, y + r).line(x + w, y + h - r).curve(x + w, y + h - k, x + w - k, y + h, x + w - r, y + h);
	return line(x + r, y + h).curve(x + k, y + h, x, y + h - k, x, y + h - r).line(x, y + r).curve(x, y + k, x + k, y, x + r, y);
}
Brush& Brush::smooth(const std::vector<Point>& p, bool closed)
{
	const int n = (int)p.size();
	auto at = [&](int i) { return closed ? p[(i % n + n) % n] : p[std::max(0, std::min(n - 1, i))]; };
	move(p[0].x, p[0].y);
	for (int i = 0; i < (closed ? n : n - 1); i++)
	{
		const Point a = at(i - 1), b = at(i), d = at(i + 1), e = at(i + 2);
		curve(b.x + (d.x - a.x) / 6, b.y + (d.y - a.y) / 6, d.x - (e.x - b.x) / 6, d.y - (e.y - b.y) / 6, d.x, d.y);
	}
	return *this;
}

void Brush::fill(uint32_t color) { if (!gathering) paint(parts, color); parts.clear(); }

Brush& Brush::thick(float width)
{
	// each piece of the line a box, each joint a circle, all wound the same way round: together one shape
	const float s = std::sqrt(std::fabs(m.a * m.d - m.b * m.c)), r = std::max(.35f, width * s / 2);
	std::vector<std::vector<Point>> out;
	const int round = r < 2 ? 8 : 16;
	for (const auto& p : parts)
		for (size_t i = 0; i < p.size(); i++)
		{
			std::vector<Point> dot;
			for (int k = 0; k < round; k++) dot.push_back({ p[i].x + r * std::cos(2 * PI * k / round), p[i].y + r * std::sin(2 * PI * k / round) });
			out.push_back(std::move(dot));
			if (!i) continue;
			const float dx = p[i].x - p[i - 1].x, dy = p[i].y - p[i - 1].y, l = std::hypot(dx, dy);
			if (l < 1e-4f) continue;
			const float nx = -dy / l * r, ny = dx / l * r;
			out.push_back({ { p[i - 1].x - nx, p[i - 1].y - ny }, { p[i].x - nx, p[i].y - ny }, { p[i].x + nx, p[i].y + ny }, { p[i - 1].x + nx, p[i - 1].y + ny } });
		}
	parts = std::move(out);
	return *this;
}
void Brush::stroke(float width, uint32_t color) { thick(width).fill(color); }

// filled where the outline goes round at least once; four lines to a pixel, their ends exact
template <class F> void Brush::raster(const std::vector<std::vector<Point>>& shape, F give)
{
	struct Edge { float x, y0, y1, slope; int way; };
	std::vector<Edge> edges;
	float top = 1e9f, bottom = -1e9f, left = 1e9f, right = -1e9f;
	for (const auto& p : shape)
		for (size_t i = 0; i < p.size() && p.size() > 2; i++)
		{
			const Point a = p[i], b = p[(i + 1) % p.size()];
			left = std::min(left, a.x); right = std::max(right, a.x);
			if (a.y == b.y) continue;
			const Point u = a.y < b.y ? a : b, l = a.y < b.y ? b : a;
			edges.push_back({ u.x, u.y, l.y, (l.x - u.x) / (l.y - u.y), a.y < b.y ? 1 : -1 });
			top = std::min(top, u.y); bottom = std::max(bottom, l.y);
		}
	const int y0 = std::max(0, (int)std::floor(top)), y1 = std::min(c.h - 1, (int)std::floor(bottom));
	const int x0 = std::max(0, (int)std::floor(left)), x1 = std::min(c.w - 1, (int)std::floor(right));
	if (edges.empty() || y0 > y1 || x0 > x1) return;
	std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.y0 < b.y0; });
	std::vector<float> cover((size_t)(x1 - x0 + 2));
	std::vector<std::pair<float, int>> hits;
	std::vector<Edge> on;
	size_t next = 0;
	for (int y = y0; y <= y1; y++)
	{
		while (next < edges.size() && edges[next].y0 < y + 1) on.push_back(edges[next++]);
		on.erase(std::remove_if(on.begin(), on.end(), [&](const Edge& e) { return e.y1 <= y; }), on.end());
		std::fill(cover.begin(), cover.end(), 0.f);
		for (int k = 0; k < 4; k++)
		{
			const float sy = y + (k + .5f) / 4;
			hits.clear();
			for (const Edge& e : on) if (e.y0 <= sy && sy < e.y1) hits.push_back({ e.x + (sy - e.y0) * e.slope, e.way });
			std::sort(hits.begin(), hits.end());
			int round = 0;
			for (size_t i = 0; i + 1 < hits.size(); i++)
			{
				round += hits[i].second;
				if (!round) continue;
				const float a = std::max(hits[i].first, (float)x0), b = std::min(hits[i + 1].first, (float)x1 + 1);
				if (b <= a) continue;
				const int ia = (int)a, ib = std::min((int)b, x1);
				if (ia == ib) { cover[ia - x0] += (b - a) / 4; continue; }
				cover[ia - x0] += (ia + 1 - a) / 4;
				for (int x = ia + 1; x < ib; x++) cover[x - x0] += .25f;
				cover[ib - x0] += (b - ib) / 4;
			}
		}
		give(y, x0, x1, cover);
	}
}

void Brush::put(uint32_t& d, uint32_t color, float o) const
{
	if (o <= .002f) return;
	if (!raw) { aurora::blend(d, color, o); return; }
	// over what is there, which may be see-through
	const float sa = (color >> 24) / 255.f * o, da = (d >> 24) / 255.f, a = sa + da * (1 - sa);
	auto ch = [&](int s) { return a <= 0 ? 0u : (uint32_t)std::min(255.f, ((color >> s & 255) * sa + (d >> s & 255) * da * (1 - sa)) / a + .5f) << s; };
	d = (uint32_t)(a * 255 + .5f) << 24 | ch(16) | ch(8) | ch(0);
}

void Brush::paint(const std::vector<std::vector<Point>>& shape, uint32_t color)
{
	raster(shape, [&](int y, int x0, int x1, const std::vector<float>& cover)
	{
		uint32_t* row = &c.px[(size_t)y * c.w];
		for (int x = x0; x <= x1; x++) put(row[x], color, std::min(1.f, cover[x - x0]));
	});
}

// how much of each pixel the shape covers, with an empty border round it
Brush::Mask Brush::mask(int border)
{
	Mask k;
	float top = 1e9f, bottom = -1e9f, left = 1e9f, right = -1e9f;
	for (const auto& p : parts) for (const Point& q : p) { left = std::min(left, q.x); right = std::max(right, q.x); top = std::min(top, q.y); bottom = std::max(bottom, q.y); }
	left = std::max(left, 0.f); top = std::max(top, 0.f); right = std::min(right, (float)c.w); bottom = std::min(bottom, (float)c.h);
	if (left >= right || top >= bottom) return k;
	k.x = (int)left - border; k.y = (int)top - border; k.w = (int)right + border + 2 - k.x; k.h = (int)bottom + border + 2 - k.y;
	k.a.assign((size_t)k.w * k.h, 0.f);
	raster(parts, [&](int y, int x0, int x1, const std::vector<float>& cover)
	{
		if (y < k.y || y >= k.y + k.h) return;
		for (int x = std::max(x0, k.x); x <= std::min(x1, k.x + k.w - 1); x++) k.a[(size_t)(y - k.y) * k.w + x - k.x] = std::min(1.f, cover[x - x0]);
	});
	return k;
}

namespace {
// each point the mean of the 2 r + 1 beside it, along the rows and along the columns, three times over: nearly a Gauss curve
void soften(std::vector<float>& a, int w, int h, int r)
{
	if (r < 1) return;
	std::vector<float> line((size_t)std::max(w, h));
	auto run = [&](float* p, int n, int step)
	{
		float sum = 0;
		for (int i = 0; i < std::min(r, n); i++) sum += p[i * step];
		for (int i = 0; i < n; i++)
		{
			if (i + r < n) sum += p[(i + r) * step];
			line[i] = sum / (2 * r + 1);
			if (i - r >= 0) sum -= p[(i - r) * step];
		}
		for (int i = 0; i < n; i++) p[i * step] = line[i];
	};
	for (int k = 0; k < 3; k++)
	{
		for (int y = 0; y < h; y++) run(&a[(size_t)y * w], w, 1);
		for (int x = 0; x < w; x++) run(&a[x], h, w);
	}
}

// half as wide and half as high, each point the mean of four
std::vector<float> halved(const std::vector<float>& p, int& w, int& h)
{
	const int nw = (w + 1) / 2, nh = (h + 1) / 2;
	std::vector<float> n((size_t)nw * nh, 0.f);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) n[(size_t)(y / 2) * nw + x / 2] += p[(size_t)y * w + x] / 4;
	w = nw; h = nh;
	return n;
}

// A shape blown up like a balloon. The height squared, u, bends the same everywhere inside (its four neighbours' mean is
// a fixed bit less) and is 0 at the edge: for a circle that is exactly a ball. Solved coarse first, then finer from there.
struct Balloon
{
	struct Node { float u, gx, gy; };	// and how steep u is, for each pixel of the picture
	int w = 0, h = 0, cell = 1;
	std::vector<Node> n;

	Balloon(std::vector<float> in, int aw, int ah)
	{
		// the bigger the shape, the coarser will do: the edge one sees is the mask's
		int first = 1;
		for (const int most : { 64, 200 }) if (std::max(aw, ah) * first > most) { in = halved(in, aw, ah); first *= 2; }
		// a little wider than the shape, so its own edge lies where the slope is already even
		soften(in, aw, ah, first > 1 ? 1 : 3);
		for (float& a : in) a = std::min(1.f, a * 14);
		std::vector<std::vector<float>> level(1, std::move(in));
		std::vector<std::pair<int, int>> size(1, { aw, ah });
		while (std::max(aw, ah) > 28) { level.push_back(halved(level.back(), aw, ah)); size.push_back({ aw, ah }); }
		std::vector<float> u;
		for (int l = (int)level.size() - 1; l >= 0; l--)
		{
			const bool coarsest = l == (int)level.size() - 1;
			const int nw = size[l].first, nh = size[l].second, step = first << l;
			std::vector<float> f((size_t)nw * nh, 0.f);
			if (!coarsest) for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++)
			{
				const float px = std::max(0.f, std::min(w - 1.001f, x / 2.f - .25f)), py = std::max(0.f, std::min(h - 1.001f, y / 2.f - .25f));
				const int i = (int)px, j = (int)py;
				const float a = px - i, b = py - j;
				const float* p = &u[(size_t)j * w + i];
				f[(size_t)y * nw + x] = (p[0] * (1 - a) + p[1] * a) * (1 - b) + (p[w] * (1 - a) + p[w + 1] * a) * b;
			}
			u = std::move(f); w = nw; h = nh; cell = step;
			std::vector<float>& m = level[l];
			for (float& a : m) a = std::min(1.f, a * 1.5f);
			const float bend = 4.f * step * step, haste = coarsest ? 1.6f : 1.2f;
			for (int k = 0; k < (coarsest ? 60 : l ? 10 : 6); k++)
				for (int y = 1; y + 1 < h; y++)
				{
					const float* in = &m[(size_t)y * w];
					float* p = &u[(size_t)y * w];
					for (int x = 1; x + 1 < w; x++) if (in[x] > .03f) p[x] += (std::max(0.f, (p[x - 1] + p[x + 1] + p[x - w] + p[x + w] + bend) / 4) * in[x] - p[x]) * haste;
				}
		}
		n.assign((size_t)w * h, { 0, 0, 0 });
		for (int y = 1; y + 1 < h; y++) for (int x = 1; x + 1 < w; x++)
		{
			const size_t i = (size_t)y * w + x;
			n[i] = { std::max(0.f, u[i]), (u[i + 1] - u[i - 1]) / (4 * cell), (u[i + w] - u[i - w]) / (4 * cell) };
		}
	}
	Node at(float x, float y) const	// in the picture's pixels
	{
		x = std::max(0.f, std::min(w - 1.001f, x / cell - .5f)); y = std::max(0.f, std::min(h - 1.001f, y / cell - .5f));
		const int i = (int)x, j = (int)y;
		const float a = x - i, b = y - j, k0 = (1 - a) * (1 - b), k1 = a * (1 - b), k2 = (1 - a) * b, k3 = a * b;
		const Node* p = &n[(size_t)j * w + i];
		return { p[0].u * k0 + p[1].u * k1 + p[w].u * k2 + p[w + 1].u * k3, p[0].gx * k0 + p[1].gx * k1 + p[w].gx * k2 + p[w + 1].gx * k3,
			p[0].gy * k0 + p[1].gy * k1 + p[w].gy * k2 + p[w + 1].gy * k3 };
	}
};
}

void Brush::puff(uint32_t color, float flat, float gloss, float round)
{
	Mask k = mask(14);
	parts.clear();
	if (k.a.empty()) return;
	const Balloon all(k.a, k.w, k.h);
	const float lx = -.38f, ly = -.6f, lz = .7f;	// where the light is
	const float det = m.a * m.d - m.b * m.c;
	// from the shade over the colour itself to the light side
	const uint32_t shade = dark(color, .34f), bright = light(color, .16f);
	for (int y = 0; y < k.h; y++) for (int x = 0; x < k.w; x++)
	{
		const float o = k.a[(size_t)y * k.w + x];
		const int X = k.x + x, Y = k.y + y;
		if (o <= .002f || X < 0 || Y < 0 || X >= c.w || Y >= c.h) continue;
		const Balloon::Node at = all.at(x + .5f, y + .5f);
		float nx = -at.gx, ny = -at.gy, nz = std::sqrt(at.u) * flat + .3f;
		float l = 1 / std::sqrt(nx * nx + ny * ny + nz * nz);
		nx *= l; ny *= l; nz *= l;
		if (round > 0)
		{
			// what lies on the head takes its roundness: an egg round 0,-14 in the drawing's measure
			const float ex = X + .5f - m.x, ey = Y + .5f - m.y;
			const float hx = (m.d * ex - m.c * ey) / det, hy = (-m.b * ex + m.a * ey) / det + 14;
			const float ax = (m.a < 0 ? -hx : hx) / 108, ay = hy * 108 / (124 * 124), az = std::sqrt(std::max(.02f, 1 - hx * hx / (108.f * 108) - hy * hy / (124.f * 124)));
			l = round / std::sqrt(ax * ax + ay * ay + az * az);
			nx = nx * (1 - round) + ax * l; ny = ny * (1 - round) + ay * l; nz = nz * (1 - round) + az * l;
			l = 1 / std::sqrt(nx * nx + ny * ny + nz * nz);
			nx *= l; ny *= l; nz *= l;
		}
		const float t = std::max(0.f, std::min(1.f, (nx * lx + ny * ly + nz * lz + .3f) / 1.3f));	// (soft: it goes round into the shade)
		uint32_t p = t < .7f ? mix(shade, color, t / .7f) : mix(color, bright, (t - .7f) / .3f);
		if (gloss > 0)
		{
			// the shine, halfway between the light and us: a small bright spot (to the 40th) in a wide faint one (to the 8th)
			float s = std::max(0.f, nx * -.225f + ny * -.355f + nz * .907f);
			s *= s; s *= s; s *= s;
			const float s32 = s * s * s * s;
			p = mix(p, 0xffffffff, gloss * (.5f * s32 * s + .1f * s));
		}
		put(c.px[(size_t)Y * c.w + X], p, o);
	}
	under = std::move(k);
}

void Brush::lay(uint32_t color, float round, float gloss)
{
	if (gathering) { for (auto& p : parts) kept.push_back(std::move(p)); parts.clear(); }
	else if (flat) fill(color);
	else puff(color, 1.2f, gloss, round);
}

void Brush::shade(uint32_t color, float blur)
{
	const float s = std::sqrt(std::fabs(m.a * m.d - m.b * m.c));
	const int r = std::max(1, (int)std::lround(blur * s * .5f));
	Mask k = mask(3 * r + 1);
	parts.clear();
	soften(k.a, k.w, k.h, r);
	for (int y = 0; y < k.h; y++) for (int x = 0; x < k.w; x++)
	{
		const int X = k.x + x, Y = k.y + y, ux = X - under.x, uy = Y - under.y;
		if (X < 0 || Y < 0 || X >= c.w || Y >= c.h || ux < 0 || uy < 0 || ux >= under.w || uy >= under.h) continue;
		put(c.px[(size_t)Y * c.w + X], color, k.a[(size_t)y * k.w + x] * under.a[(size_t)uy * under.w + ux]);
	}
}

// --- eyes, brows, nose, mouth ----------------------------------------------------------------------------------------

namespace {
// where a part stands in the order it is offered: page and place, the two things its design is made from
void where(int kinds, int kind, int& page, int& place)
{
	const std::vector<int>& o = order(kinds);
	const int i = (int)(std::find(o.begin(), o.end(), kind) - o.begin()) % kinds;
	page = i / 12; place = i % 12;
}
}

// The place gives the eye's outline, the page how it is finished: plain, with lashes, a lid, a big iris, or all iris.
// Drawn as the right one, its outer corner at +x; the left one is its mirror picture.
void drawEye(Brush& b, int kind, int side, const EyeInk& ink)
{
	int page, place;
	where(EYES, kind, page, place);
	const Brush::Matrix was = b.place(0, 0, (float)side, 1);
	const float thick = .17f;
	// lashes, from points on the eye's edge straight outwards
	auto lash = [&](float x, float y, float dx, float dy, float len)
	{
		const float l = std::hypot(dx, dy);
		b.move(x, y).bend(x + dx / l * len * .6f, y + dy / l * len * .4f, x + dx / l * len, y + dy / l * len).stroke(.11f, ink.line);
	};
	auto lashes = [&](float rx, float ry, int n) { for (int i = 0; i < n; i++) { const float a = -.28f - i * .36f; lash(rx * std::cos(a), ry * std::sin(a), std::cos(a), std::sin(a) * .9f, .26f); } };
	// closed eyes: a line, whichever page
	if (place == 7 || place == 8 || place == 9)
	{
		const float bow = place == 7 ? -.55f : place == 8 ? .55f : 0;
		const float w = .76f + page * .04f;
		b.move(-w, -bow * .4f).bend(0, bow * 1.3f, w, -bow * .4f).stroke(thick + (page == 4 ? .1f : .03f), ink.line);
		if (page == 1 || page == 3)
			for (int i = 0; i < (page == 1 ? 2 : 3); i++)
			{
				// (on the curve itself, t of the way along it)
				const float t = 1 - i * .16f, x = w * (2 * t - 1), y = -bow * .4f * ((1 - t) * (1 - t) + t * t) + bow * 2.6f * t * (1 - t);
				lash(x, y, .8f - i * .25f, place == 8 ? .7f : -.7f, .24f);
			}
		if (page == 2) b.move(-w * .8f, -.42f).bend(0, -.42f + bow * .6f, w * .8f, -.42f).stroke(.06f, ink.line);
		b.m = was;
		return;
	}
	struct Shape { float rx, ry, tilt, lid, low; };	// lid, low: how far the eyelids come over it
	static const Shape shapes[12] = { { .62f, .88f, 0, 0, 0 }, { .5f, .9f, 0, 0, 0 }, { .88f, .66f, .06f, 0, 0 }, { .8f, .8f, 0, .42f, 0 }, { .8f, .72f, .24f, .14f, 0 },
		{ .8f, .72f, -.24f, .14f, 0 }, { .42f, .5f, 0, 0, 0 }, {}, {}, {}, { .88f, .9f, 0, 0, 0 }, { .86f, .76f, .08f, .5f, .12f } };
	const Shape& e = shapes[place];
	b.place(0, 0, 1, 1, e.tilt);
	const float up = -e.ry + e.ry * 2 * e.lid, down = e.ry - e.ry * 2 * e.low;
	if (place == 6 || page == 4)
	{
		// all iris: a dot with a light in it, cut straight by the lid
		if (e.lid > 0) { b.move(-e.rx, up).line(e.rx, up).curve(e.rx, e.ry * 1.25f, -e.rx, e.ry * 1.25f, -e.rx, up).fill(ink.iris); b.move(-e.rx * 1.15f, up).line(e.rx * 1.15f, up).stroke(thick, ink.line); }
		else b.oval(0, 0, e.rx * .8f, e.ry * .9f).fill(ink.iris);
		if (place != 6 || page == 3) b.oval(-e.rx * .25f, e.lid > 0 ? up + .24f : -e.ry * .35f, .13f, .16f).fill(ink.shine);
		if (place == 6 && page == 1) lashes(.35f, .45f, 2);
		if (place == 6 && page == 2) b.move(-.46f, -.66f).bend(0, -.9f, .46f, -.66f).stroke(.07f, ink.line);
		if (place == 6 && page == 4) b.oval(0, 0, .62f, .62f).stroke(.08f, ink.line);
		b.m = was;
		return;
	}
	// the white, the iris with its pupil and light, then the lids over them
	auto outline = [&]
	{
		if (e.lid <= 0) { b.oval(0, 0, e.rx, e.ry); return; }
		b.move(-e.rx, up + .06f).bend(0, up - .16f, e.rx, up).curve(e.rx * 1.02f, down * .9f, e.rx * .5f, down * 1.12f, 0, down * 1.1f).curve(-e.rx * .6f, down * 1.12f, -e.rx * 1.02f, down * .8f, -e.rx, up + .06f);
	};
	outline(); b.fill(ink.white);
	const float iris = (page == 3 ? .84f : .68f) * std::min(e.rx, e.ry), iy = e.lid > 0 ? (up + down) / 2 + .04f : -.02f;
	const float ir = std::min(iris * (e.lid > 0 ? 1.f : 1.25f), (down - up) / 2 * .98f);
	b.oval(-.05f, iy, iris * .92f, ir).fill(ink.iris);
	b.oval(-.05f, iy + ir * .06f, iris * .54f, ir * .6f).fill(ink.line);
	b.oval(-.05f - iris * .3f, iy - ir * .42f, iris * .27f, ir * .25f).fill(ink.shine);
	// the upper lid's line is the strong one
	if (e.lid <= 0) b.move(-e.rx, -.02f).curve(-e.rx * .98f, -e.ry * 1.3f, e.rx * .98f, -e.ry * 1.3f, e.rx, -.02f).stroke(thick, ink.line);
	else b.move(-e.rx * 1.05f, up + .06f).bend(0, up - .16f, e.rx * 1.08f, up).stroke(thick + .02f, ink.line);
	const float cx = e.rx * (e.lid > 0 ? 1.05f : .92f), cy = e.lid > 0 ? up : -e.ry * .42f;
	if (page == 1) { if (e.lid > 0) for (int i = 0; i < 3; i++) lash(cx - i * .2f, cy - i * .035f, .9f - i * .3f, -.7f, .26f); else lashes(e.rx, e.ry * .98f, 3); }
	if (page == 2) b.move(-e.rx * .8f, up - .14f).bend(0, up - .42f, e.rx * .95f, up - .1f).stroke(.07f, ink.line);
	if (page == 3) lash(cx, cy, 1, -.5f, .24f);
	b.m = was;
}

// Twelve shapes, on the second page heavy. Drawn as the right one, its outer end at +x.
void drawBrow(Brush& b, int kind, int side, uint32_t color)
{
	int page, place;
	where(BROWS, kind, page, place);
	const Brush::Matrix was = b.place(0, 0, (float)side, 1);
	const float t = page ? 1.7f : 1;
	auto tapered = [&](float y0, float yMid, float y1, float in, float out)	// thick inside, thin outside
	{
		b.move(-.85f, y0 - in * t).bend(-.05f, yMid - (in + out) * t, .9f, y1 - out * t * .3f).line(.9f, y1 + out * t * .3f).bend(-.05f, yMid + (in + out) * t * .55f, -.85f, y0 + in * t).fill(color);
	};
	switch (place)
	{
	case 0: tapered(-.02f, -.2f, .14f, .11f, .1f); break;
	case 1: b.move(-.8f, .02f).line(.8f, .02f).stroke(.24f * t, color); break;
	case 2: tapered(.05f, -.55f, .25f, .12f, .1f); break;
	case 3: b.move(-.8f, .22f).bend(0, -.5f, .8f, .22f).stroke(.17f * t, color); break;
	case 4: tapered(.28f, -.12f, -.26f, .14f, .08f); break;
	case 5: tapered(-.22f, -.12f, .26f, .14f, .08f); break;
	case 6: b.move(-.8f, .2f).line(.2f, -.2f).line(.85f, .22f).stroke(.17f * t, color); break;
	case 7: b.oval(-.05f, 0, .5f, .18f * t).fill(color); break;
	case 8: b.move(-.85f, .1f).curve(-.3f, -.4f, .2f, .35f, .85f, -.1f).stroke(.16f * t, color); break;
	case 9: for (int i = 0; i < 6; i++) b.move(-.75f + i * .28f, .2f).line(-.62f + i * .29f, -.16f * t).stroke(.14f, color); break;
	case 10: b.move(-.8f, 0).line(.8f, 0).stroke(.09f * t, color); break;
	default: b.move(-.85f, .02f).line(-.05f, -.02f).stroke(.2f * t, color); b.move(.3f, -.02f).line(.85f, .06f).stroke(.16f * t, color); break;
	}
	b.m = was;
}

MouthInk mouthInk(int color)
{
	MouthInk k;
	k.lower = LIP[color % MOUTH_COLORS];
	k.upper = dark(k.lower, .22f);
	k.line = dark(k.lower, .62f);
	k.inside = dark(k.lower, .7f);
	return k;
}

// First page lines, second page lips, third page open
void drawMouth(Brush& b, int kind, const MouthInk& k)
{
	int page, place;
	where(MOUTHS, kind, page, place);
	const float w[12] = { .6f, .42f, .8f, .6f, .5f, .6f, .28f, .7f, .55f, .62f, .45f, .74f };
	const float bow[12] = { .34f, .24f, .5f, 0, -.3f, .16f, .1f, -.18f, .3f, .3f, 0, .42f };
	const float W = w[place], B = bow[place];
	if (page == 0)
	{
		if (place == 6) { b.oval(0, 0, .16f, .16f).fill(k.line); return; }
		if (place == 8) { b.move(-W, .1f).bend(.1f, B + .2f, W, -.22f).stroke(.12f, k.line); return; }				// a smirk
		if (place == 9) { b.move(-W, -.12f).curve(-.42f, .34f, -.1f, .3f, 0, -.04f).curve(.1f, .3f, .42f, .34f, W, -.12f).stroke(.11f, k.line); return; }	// a cat's
		if (place == 10) { b.move(-W, .05f).curve(-.2f, -.25f, .2f, .3f, W, 0).stroke(.12f, k.line); return; }			// wobbly
		b.move(-W, -B * .4f).bend(0, B * 1.25f, W, -B * .4f).stroke(.12f, k.line);
		if (place == 2 || place == 11) for (int s = -1; s <= 1; s += 2) b.move(s * (W + .06f), -B * .4f - .1f).bend(s * (W - .06f), -B * .4f + .02f, s * (W - .02f), -B * .4f + .12f).stroke(.09f, k.line);
		if (place == 5) b.move(-.2f, .36f).line(.2f, .36f).stroke(.07f, faint(k.line, .6f));
		return;
	}
	if (page == 1)
	{
		const float full = place % 3 == 0 ? .3f : place % 3 == 1 ? .22f : .4f;
		b.move(-W, -B * .3f).curve(-W * .5f, -full * 1.1f - B * .1f, -W * .16f, -full * 1.25f, 0, -full * .75f).curve(W * .16f, -full * 1.25f, W * .5f, -full * 1.1f - B * .1f, W, -B * .3f).bend(0, B * .8f + .06f, -W, -B * .3f).fill(k.upper);
		b.move(-W, -B * .3f).bend(0, B * .8f + .06f, W, -B * .3f).curve(W * .5f, full * 1.5f + B * .5f, -W * .5f, full * 1.5f + B * .5f, -W, -B * .3f).fill(k.lower);
		b.move(-W * 1.02f, -B * .3f).bend(0, B * .8f + .06f, W * 1.02f, -B * .3f).stroke(.06f, k.line);
		if (place % 2) b.oval(-W * .22f, full * .72f + B * .25f, W * .16f, .05f).fill(faint(k.teeth, .55f));
		return;
	}
	// open: round ones, laughing ones and ones with teeth
	if (place == 6 || place == 1 || place == 10)
	{
		const float r = place == 6 ? .24f : place == 1 ? .34f : .46f;
		b.oval(0, 0, r * (place == 10 ? 1.2f : .85f), r).fill(k.inside);
		if (place != 6) b.oval(0, r * .55f, r * .55f, r * .32f).fill(k.lower);
		b.oval(0, 0, r * (place == 10 ? 1.2f : .85f), r).stroke(.07f, k.line);
		return;
	}
	const bool sad = B < 0;
	const float deep = place % 3 == 2 ? .75f : .52f;
	auto open = [&]
	{
		if (sad) b.move(-W, deep * .5f).curve(-W * .7f, -deep, W * .7f, -deep, W, deep * .5f).bend(0, deep * .25f, -W, deep * .5f);
		else b.move(-W, -.24f).bend(0, -.1f, W, -.24f).curve(W * .85f, deep * 1.1f, -W * .85f, deep * 1.1f, -W, -.24f);
	};
	open(); b.fill(place == 3 || place == 7 ? k.teeth : k.inside);
	if (place == 3 || place == 7)
	{
		// a grin, all teeth
		for (int i = -2; i <= 2; i++) b.move(i * W * .3f, -.16f + (sad ? -.1f : 0)).line(i * W * .28f, deep * .42f - std::abs(i) * .06f).stroke(.04f, faint(k.line, .45f));
	}
	else
	{
		if (!sad) b.move(-W * .86f, -.2f).bend(0, -.08f, W * .86f, -.2f).bend(W * .74f, .02f, W * .6f, .02f).line(-W * .6f, .02f).bend(-W * .74f, .02f, -W * .86f, -.2f).fill(k.teeth);
		if (place == 9) b.box(-.13f, 0, .26f, .16f, .04f).fill(k.teeth);
		if (place == 11 || place == 2) b.move(-W * .4f, deep * .52f).curve(-W * .3f, .1f, W * .3f, .1f, W * .4f, deep * .52f).curve(W * .2f, deep * .76f, -W * .2f, deep * .76f, -W * .4f, deep * .52f).fill(k.lower);
	}
	open(); b.stroke(.08f, k.line);
}

void drawNose(Brush& b, int kind, uint32_t line)
{
	int page, place;
	where(NOSES, kind, page, place);
	const float t = .15f;
	switch (page * 12 + place)
	{
	case 0: b.move(-.35f, .1f).bend(0, .62f, .35f, .1f).stroke(t, line); break;
	case 1: b.move(-.55f, 0).bend(0, .8f, .55f, 0).stroke(t, line); break;
	case 2: b.move(.05f, -.8f).curve(-.1f, -.2f, -.5f, .3f, -.3f, .45f).bend(0, .62f, .3f, .4f).stroke(t, line); break;
	case 3: b.oval(-.26f, .2f, .12f, .1f).oval(.26f, .2f, .12f, .1f).fill(line); break;
	case 4: b.move(-.6f, .1f).curve(-.75f, .5f, -.3f, .5f, 0, .35f).curve(.3f, .5f, .75f, .5f, .6f, .1f).stroke(t, line); break;
	case 5: b.oval(0, .1f, .3f, .24f).fill(line); break;
	case 6: b.move(-.2f, -.5f).line(-.42f, .4f).line(.2f, .4f).stroke(t, line); break;
	case 7: b.move(-.4f, .3f).line(0, -.25f).line(.4f, .3f).stroke(t, line); break;
	case 8: b.oval(0, .1f, .46f, .42f).stroke(t, line); break;
	case 9: b.move(-.3f, .25f).line(.3f, .25f).stroke(t, line); break;
	case 10: b.move(0, -.95f).line(0, .1f).stroke(t * .7f, line); b.move(-.45f, .1f).bend(0, .7f, .45f, .1f).stroke(t, line); break;
	case 11: b.move(.35f, -.6f).curve(.9f, .3f, .3f, .7f, -.3f, .4f).stroke(t, line); break;
	case 12: b.move(-.45f, -.1f).curve(-.8f, .3f, -.4f, .6f, -.22f, .35f).stroke(t, line); b.move(.45f, -.1f).curve(.8f, .3f, .4f, .6f, .22f, .35f).stroke(t, line); break;
	case 13: b.oval(0, .1f, .55f, .5f).fill(line); b.oval(-.18f, -.06f, .14f, .12f).fill(0x66ffffff); break;
	case 14: b.move(-.25f, .1f).bend(0, -.2f, .25f, .1f).stroke(t, line); break;
	case 15: b.move(-.16f, -.9f).curve(-.3f, 0, -.6f, .2f, -.3f, .5f).line(.3f, .5f).stroke(t, line); break;
	case 16: b.oval(0, .2f, .15f, .15f).fill(line); break;
	default: b.box(-.5f, -.15f, 1, .6f, .28f).stroke(t, line); b.oval(-.2f, .15f, .08f, .11f).oval(.2f, .15f, .08f, .11f).fill(line); break;
	}
}

void drawMustache(Brush& b, int kind, uint32_t color)
{
	for (int s = -1; s <= 1 && kind; s += 2)
	{
		const Brush::Matrix was = b.place(0, 0, (float)s, 1);
		switch (kind)
		{
		case 1: b.move(0, -.2f).curve(.4f, -.3f, .7f, -.1f, .95f, .25f).curve(.6f, .3f, .3f, .3f, 0, .12f).fill(color); break;
		case 2: b.move(0, -.1f).curve(.3f, -.4f, .5f, .3f, .95f, -.3f).curve(.9f, .4f, .35f, .5f, 0, .15f).fill(color); break;
		case 3: b.box(-.02f, -.22f, .34f, .42f, .06f).fill(color); break;
		case 4: b.move(.08f, -.02f).line(.85f, .04f).stroke(.12f, color); break;
		default: b.move(0, -.3f).curve(.6f, -.45f, .95f, 0, .8f, .7f).curve(.7f, .3f, .35f, .2f, 0, .25f).fill(color); break;
		}
		b.m = was;
	}
}

void drawGlasses(Brush& b, int kind, uint32_t color, uint32_t lens)
{
	if (!kind) return;
	const float t = .06f;
	for (int s = -1; s <= 1; s += 2)
	{
		const Brush::Matrix was = b.place(0, 0, (float)s, 1);
		auto frame = [&]
		{
			switch (kind)
			{
			case 1: b.oval(.5f, 0, .34f, .34f); break;					// round
			case 2: b.box(.14f, -.24f, .72f, .48f, .1f); break;				// square
			case 3: b.oval(.5f, 0, .38f, .22f); break;					// flat ovals
			case 4: b.move(.12f, -.3f).line(.98f, -.38f).curve(.98f, .2f, .75f, .32f, .5f, .32f).curve(.2f, .32f, .12f, .1f, .12f, -.3f); break;	// cat eyes
			case 5: b.move(.12f, 0).line(.88f, 0).curve(.86f, .36f, .16f, .36f, .12f, 0); break;	// half moons
			case 6: b.oval(.5f, 0, .36f, .36f); break;					// round and dark
			case 7: b.box(.1f, -.26f, .8f, .5f, .16f); break;				// square and dark
			default: b.move(.1f, -.24f).line(.94f, -.28f).curve(1, .3f, .7f, .42f, .45f, .38f).curve(.2f, .34f, .1f, .1f, .1f, -.24f); break;	// a pilot's
			}
		};
		const bool dim = kind >= 6;
		frame(); b.fill(dim ? faint(dark(color, .35f), .86f) : lens);
		if (dim) b.move(.34f, -.14f).line(.52f, -.18f).stroke(.05f, 0x88ffffff);
		frame(); b.stroke(kind == 2 || kind == 4 ? t * 1.6f : t, color);
		b.move(0, -.06f).bend(.08f, -.12f, .16f, -.04f).stroke(t, color);
		b.move(.87f, -.08f).line(1.04f, -.12f).stroke(t, color);
		b.m = was;
	}
}

// --- the head --------------------------------------------------------------------------------------------------------

namespace {

struct Jaw { float brow, cheek, jaw, chinW, chinY; };	// half widths, and how low the chin is
const Jaw JAWS[FACES] = { { 90, 95, 79, 38, 110 }, { 88, 91, 68, 29, 117 }, { 91, 94, 86, 47, 105 }, { 86, 98, 90, 43, 103 }, { 88, 88, 71, 33, 121 }, { 92, 100, 95, 56, 106 },
	{ 90, 96, 72, 25, 113 }, { 84, 90, 86, 48, 114 }, { 92, 89, 62, 22, 118 }, { 88, 93, 81, 47, 100 }, { 94, 95, 76, 36, 116 }, { 86, 102, 97, 50, 108 } };

void headShape(Brush& b, const Jaw& j, float grow = 0)
{
	const float g = grow;
	std::vector<Point> p = { { 0, -112 - g }, { j.brow * .62f + g, -98 - g }, { j.brow + g, -46 }, { j.cheek + g, 12 }, { j.jaw + g, 62 }, { j.chinW + g * .5f, j.chinY - 8 + g }, { 0, j.chinY + g } };
	for (int i = (int)p.size() - 2; i > 0; i--) p.push_back({ -p[i].x, p[i].y });
	b.smooth(p, true);
}

// The hair behind the head. page: what is at the back
void hairBack(Brush& b, int page, const Jaw& j, uint32_t c)
{
	const uint32_t shade = dark(c, .12f);
	const float w = std::max(j.cheek, j.brow);
	auto curls = [&](float cx, float cy, float rx, float ry, float r, int n, uint32_t col, float from = 0, float to = 2 * PI)
	{
		for (int i = 0; i < n; i++) { const float a = from + (to - from) * i / n; b.oval(cx + rx * std::cos(a), cy + ry * std::sin(a), r, r); }
		b.oval(cx, cy, rx, ry).lay(col);
	};
	switch (page)
	{
	case 0: headShape(b, { j.brow + 6, j.brow + 2, 30, 20, 40 }, 6); b.lay(shade); break;			// short
	case 1: b.move(-w - 18, -20).curve(-w - 26, -150, w + 26, -150, w + 18, -20).curve(w + 24, 50, w + 14, 84, w - 4, 86).line(-w + 4, 86).curve(-w - 14, 84, -w - 24, 50, -w - 18, -20).lay(shade); break;	// to the chin
	case 2: b.move(-w - 16, -20).curve(-w - 26, -150, w + 26, -150, w + 16, -20).line(w + 24, 170).bend(w * .5f, 186, w * .3f, 160).line(-w * .3f, 160).bend(-w * .5f, 186, -w - 24, 170).lay(shade); break;	// long and straight
	case 3:	// long and wavy
		b.smooth({ { 0, -132 }, { w * .8f, -100 }, { w + 18, -30 }, { w + 10, 20 }, { w + 32, 60 }, { w + 14, 100 }, { w + 34, 140 }, { w - 4, 176 }, { 0, 150 }, { -w + 4, 176 }, { -w - 34, 140 }, { -w - 14, 100 }, { -w - 32, 60 }, { -w - 10, 20 }, { -w - 18, -30 }, { -w * .8f, -100 } }, true).lay(shade);
		break;
	case 4:	// a ponytail, high
		b.smooth({ { 10, -128 }, { 70, -172 }, { 138, -150 }, { 156, -84 }, { 130, -10 }, { 142, 30 }, { 100, -6 }, { 104, -76 }, { 60, -110 } }, true).lay(shade);
		headShape(b, { j.brow + 6, j.brow, 26, 20, 20 }, 6); b.lay(shade);
		b.oval(52, -122, 17, 13).lay(0xffef5a8c);
		break;
	case 5:	// two bunches
		for (int s = -1; s <= 1; s += 2)
		{
			b.smooth({ { s * (w - 6), -60 }, { s * (w + 46), -74 }, { s * (w + 72), -14 }, { s * (w + 52), 60 }, { s * (w + 30), 92 }, { s * (w + 20), 30 }, { s * (w + 6), -8 } }, true).lay(shade);
			b.oval(s * (w + 8), -46, 13, 15).lay(0xffef5a8c);
		}
		headShape(b, { j.brow + 6, j.brow, 26, 20, 20 }, 6); b.lay(shade);
		break;
	case 6:	// a bun
		b.oval(0, -146, 42, 36).lay(shade);
		b.move(-24, -150).bend(0, -172, 24, -150).stroke(5, dark(c, .45f));
		headShape(b, { j.brow + 6, j.brow, 26, 20, 20 }, 6); b.lay(shade);
		break;
	case 7:	// spikes all round
	{
		b.move(0, -150);
		for (int i = 0; i <= 14; i++)
		{
			const float a = -PI / 2 + (i - 7) * .29f, r = i % 2 ? 1.f : 1.34f;
			b.line((w + 6) * r * std::cos(a), -18 + 112 * r * std::sin(a));
		}
		b.lay(shade);
		break;
	}
	case 8: curls(0, -42, w + 14, 96, 34, 14, shade); break;							// a big cloud of curls
	case 9:	// two plaits
		for (int s = -1; s <= 1; s += 2)
		{
			for (int i = 0; i < 5; i++) b.oval(s * (w + 8 + (i % 2 ? 4 : -2)), 20 + i * 32.f, 20 - i, 21).lay(i % 2 ? shade : dark(c, .06f));
			b.oval(s * (w + 6), 174, 12, 9).lay(0xffef5a8c);
			b.oval(s * (w + 6), 190, 10, 15).lay(shade);
		}
		headShape(b, { j.brow + 8, j.brow + 6, 40, 20, 40 }, 6); b.lay(shade);
		break;
	default:	// all of it over one shoulder
		b.smooth({ { -w - 4, -20 }, { -w - 30, 30 }, { -w - 20, 90 }, { -w + 6, 150 }, { -w + 40, 176 }, { -w + 36, 110 }, { -w + 34, 30 } }, true).lay(shade);
		headShape(b, { j.brow + 8, j.brow + 4, 40, 20, 40 }, 8); b.lay(shade);
		break;
	}
}

// The hair in front: the crown and what falls over the forehead. place: how it is cut
void hairFront(Brush& b, int page, int place, const Jaw& j, uint32_t c)
{
	const float w = j.brow + 7, side = page == 1 || page == 2 || page == 3 || page == 9 || page == 10 ? 26 : -18;	// how low it goes beside the face
	const uint32_t deep = dark(c, .2f);
	// from the left temple over the crown to the right one; each cut then brings the line back along the forehead
	auto crown = [&](float up = 128) { b.move(-w - 2, side).curve(-w - 14, -72, -w * .72f, -up, 0, -up).curve(w * .72f, -up, w + 14, -72, w + 2, side); };
	switch (place)
	{
	case 0: crown(); b.bend(w - 6, -44, w * .72f, -66).bend(0, -46, -w * .5f, -84).bend(-w + 6, -50, -w - 2, side).lay(c, .72f); break;			// swept over
	case 1: crown(); b.line(w - 12, side).bend(w - 10, -30, w * .84f, -46).bend(0, -34, -w * .84f, -46).bend(-w + 10, -30, -w + 12, side).lay(c, .72f);	// a straight fringe
		for (int i = -2; i <= 2; i++) b.move(i * 28.f, -72).line(i * 30.f, -44).stroke(3, faint(deep, .55f));
		break;
	case 2: crown(); b.bend(w - 8, -50, w * .66f, -62).bend(26, -78, 0, -112).bend(-26, -78, -w * .66f, -62).bend(-w + 8, -50, -w - 2, side).lay(c, .72f);		// parted in the middle
		b.move(0, -126).line(0, -104).stroke(3, deep); break;
	case 3:	// up in spikes
		b.move(-w - 2, side).line(-w - 12, -62).line(-w * .92f, -88);
		for (int i = 0; i < 5; i++) b.line(-w * .8f + i * w * .4f - 8, i == 2 ? -168.f : i % 2 ? -160.f : -148.f).line(-w * .56f + i * w * .36f, -112);
		b.line(w + 12, -62).line(w + 2, side).bend(w - 8, -52, w * .7f, -70).bend(0, -88, -w * .7f, -70).bend(-w + 8, -52, -w - 2, side).lay(c, .72f);
		break;
	case 4:	// curls over the forehead
		crown(122); b.bend(w - 8, -50, w * .7f, -70).line(-w * .7f, -70).bend(-w + 8, -50, -w - 2, side).lay(c, .72f);
		for (int i = 0; i < 7; i++) { b.oval(-w * .84f + i * w * .28f, -74 + (i % 2) * 8.f, 19, 18).lay(i % 2 ? c : mix(c, deep, .3f)); }
		for (int i = 0; i < 6; i++) b.oval(-w * .74f + i * w * .3f, -112 - (i == 2 || i == 3 ? 10.f : 0), 22, 20).lay(c, .72f);
		break;
	case 5: crown(); b.bend(w - 4, -56, w * .8f, -80).bend(w * .5f, -100, w * .3f, -112).bend(-w * .1f, -44, -w * .74f, -30).bend(-w + 2, -26, -w - 2, side).lay(c, .72f);	// parted at the side, heavy
		b.move(w * .3f, -124).line(w * .3f, -108).stroke(3, deep); break;
	case 6: b.move(-w + 4, -30).curve(-w - 4, -84, -w * .7f, -120, 0, -120).curve(w * .7f, -120, w + 4, -84, w - 4, -30).bend(w - 8, -62, w * .74f, -76).bend(0, -88, -w * .74f, -76).bend(-w + 8, -62, -w + 4, -30).lay(mix(c, 0xff808080, .12f), .85f, .2f); break;	// very short
	case 7: for (int s = -1; s <= 1; s += 2) b.move(s * (w + 2), side + 14).curve(s * (w + 12), -40, s * (w + 2), -74, s * (w * .78f), -84).bend(s * (w * .84f), -40, s * (w - 10), side + 14).lay(c, .72f); break;	// only at the sides
	case 8: b.move(-w - 2, side).curve(-w - 18, -80, -w * .9f, -166, 14, -168).curve(w * 1.02f, -166, w + 20, -96, w + 2, side).bend(w - 8, -54, w * .76f, -74).bend(0, -96, -w * .76f, -74).bend(-w + 8, -54, -w - 2, side).lay(c, .72f);	// a big wave break;
	case 9: crown(); b.line(w - 10, side); for (int i = 0; i < 7; i++) b.line(w * .84f - i * w * .28f, i % 2 ? -80.f : -40.f - (i % 4) * 4); b.line(-w + 10, side).lay(c, .72f); break;	// choppy
	case 10:	// swept, with a bow
		crown(); b.bend(w - 6, -44, w * .72f, -62).bend(0, -58, -w * .72f, -62).bend(-w + 6, -44, -w - 2, side).lay(c, .72f);
		for (int s = -1; s <= 1; s += 2) b.move(44, -118).curve(44 + s * 12, -150, 44 + s * 46, -146, 44 + s * 40, -118).curve(44 + s * 46, -90, 44 + s * 12, -88, 44, -118).lay(0xffef5a8c);
		b.oval(44, -118, 9, 10).lay(0xffc93c70);
		break;
	default:	// under a cap
		b.move(-w - 2, side).curve(-w - 8, -40, -w, -58, -w + 4, -64).line(w - 4, -64).curve(w, -58, w + 8, -40, w + 2, side).bend(w - 10, -40, w - 14, -56).line(-w + 14, -56).bend(-w + 10, -40, -w - 2, side).lay(c, .72f);
		b.move(-w - 6, -62).curve(-w - 8, -160, w + 8, -160, w + 6, -62).bend(0, -88, -w - 6, -62).lay(0xff6b55e0, .6f, .3f);
		b.move(-w + 14, -68).curve(-w * .5f, -84, w * .5f, -84, w - 14, -68).curve(w + 4, -46, w * .6f, -40, 0, -46).curve(-w * .6f, -40, -w - 4, -46, -w + 14, -68).lay(0xff4b38b0);
		b.oval(0, -136, 9, 6).lay(0xff4b38b0);
		break;
	}
}

// 0 none; lines and marks that lie on the skin
void drawWrinkles(Brush& b, int kind, uint32_t skin)
{
	const uint32_t line = faint(dark(skin, .5f), .7f);
	for (int s = -1; s <= 1 && kind; s += 2)
		switch (kind)
		{
		case 1: b.move(s * 30.f, 8).bend(s * 44.f, 18, s * 62.f, 12).stroke(3, line); break;
		case 2: b.move(s * 34.f, 34).bend(s * 50.f, 48, s * 46.f, 68).stroke(3.4f, line); break;
		case 3: b.move(s * 34.f, 34).bend(s * 50.f, 48, s * 46.f, 68).stroke(3.4f, line); b.move(s * 30.f, 8).bend(s * 44.f, 18, s * 62.f, 12).stroke(3, line); break;
		case 4: b.move(s * 4.f, -56).bend(s * 26.f, -62, s * 48.f, -56).stroke(3, line); break;
		case 5: b.move(s * 4.f, -56).bend(s * 26.f, -62, s * 48.f, -56).stroke(3, line); b.move(s * 4.f, -68).bend(s * 20.f, -74, s * 38.f, -68).stroke(3, line); break;
		case 6: for (int i = -1; i <= 1; i++) b.move(s * 76.f, -10 + i * 5.f).line(s * 88.f, -12 + i * 10.f).stroke(2.6f, line); break;
		case 7: b.move(s * 58.f, 26).bend(s * 72.f, 44, s * 58.f, 66).stroke(3, line); break;
		case 8: b.move(s * 10.f, 88).bend(0, 82, 0, 82).stroke(3, line); break;
		case 9: b.move(s * 5.f, -36).line(s * 7.f, -20).stroke(3, line); break;
		case 10: b.move(0, 84).line(0, 98).stroke(4, line); break;
		default: b.move(s * 32.f, 10).bend(s * 46.f, 24, s * 64.f, 14).stroke(3, line); b.move(s * 34.f, 36).bend(s * 52.f, 52, s * 44.f, 76).stroke(3.4f, line); b.move(s * 4.f, -58).bend(s * 26.f, -64, s * 48.f, -58).stroke(3, line); break;
		}
}

void drawMakeup(Brush& b, int kind, uint32_t skin)
{
	for (int s = -1; s <= 1 && kind; s += 2)
		switch (kind)
		{
		case 1: b.oval(s * 56.f, 30, 19, 12).fill(0x55ff5a7a); break;
		case 2: b.oval(s * 56.f, 30, 15, 15).fill(0x88ff6a6a); break;
		case 3: b.oval(s * 46.f, -14, 26, 17).fill(0x665a8cff); break;
		case 4: b.oval(s * 46.f, -14, 26, 17).fill(0x66a05aff); break;
		case 5: b.oval(s * 46.f, -14, 26, 17).fill(0x55ff9a3c); b.oval(s * 56.f, 30, 17, 11).fill(0x44ff5a7a); break;
		case 6: b.oval(s * 46.f, -14, 26, 17).fill(0x665a8cff); b.oval(s * 56.f, 30, 17, 11).fill(0x44ff5a7a); break;
		case 7: b.oval(s * 46.f, 14, 20, 8).fill(faint(dark(skin, .5f), .35f)); break;
		case 8: for (int i = 0; i < 5; i++) b.oval(s * (34.f + (i * 17) % 40), 22 + (i * 11) % 22, 2.8f, 2.8f).fill(faint(dark(skin, .5f), .7f)); break;	// freckles
		case 9: b.move(s * 88.f, 34).curve(s * 80.f, 80, s * 40.f, 104, 0, 108).line(0, 84).curve(s * 34.f, 80, s * 56.f, 60, s * 88.f, 34).fill(0x22203040); break;	// a shadow of a beard
		case 10: b.move(s * 40.f, 24).line(s * 74.f, 20).stroke(6, 0xffef4a5a); b.move(s * 42.f, 36).line(s * 72.f, 34).stroke(6, 0xfff7cf3b); break;	// a fan's stripes
		default: b.smooth({ { s * 56.f, 14 }, { s * 61.f, 25 }, { s * 72.f, 27 }, { s * 63.f, 34 }, { s * 66.f, 46 }, { s * 56.f, 39 }, { s * 46.f, 46 }, { s * 49.f, 34 }, { s * 40.f, 27 }, { s * 51.f, 25 } }, true).fill(0xffffd86b); break;
		}
}

void drawBeard(Brush& b, int kind, const Jaw& j, uint32_t c)
{
	const float y = j.chinY;
	switch (kind)
	{
	case 1: b.smooth({ { 0, y - 26 }, { 17, y - 14 }, { 13, y + 10 }, { 0, y + 20 }, { -13, y + 10 }, { -17, y - 14 } }, true).lay(c, 0, .25f); break;
	case 2: b.smooth({ { 0, y - 24 }, { 34, y - 24 }, { 40, y - 4 }, { 18, y + 34 }, { 0, y + 46 }, { -18, y + 34 }, { -40, y - 4 }, { -34, y - 24 } }, true).lay(c, 0, .25f); break;
	case 3:	// from ear to ear
		b.move(-j.cheek - 2, 6).curve(-j.jaw - 12, 60, -j.chinW - 24, y + 14, 0, y + 16).curve(j.chinW + 24, y + 14, j.jaw + 12, 60, j.cheek + 2, 6).curve(j.jaw - 12, 54, j.chinW + 6, y - 24, 0, y - 24).curve(-j.chinW - 6, y - 24, -j.jaw + 12, 54, -j.cheek - 2, 6).lay(c, 0, .25f);
		break;
	case 4: b.move(-j.cheek - 4, 0).curve(-j.jaw - 26, 80, -40, y + 60, 0, y + 64).curve(40, y + 60, j.jaw + 26, 80, j.cheek + 4, 0).curve(j.jaw - 10, 40, 46, y - 32, 0, y - 32).curve(-46, y - 32, -j.jaw + 10, 40, -j.cheek - 4, 0).lay(c, 0, .25f); break;	// a big one
	case 5: for (int s = -1; s <= 1; s += 2) b.move(s * (j.cheek + 1), -14).line(s * (j.jaw + 4), 50).curve(s * (j.jaw - 6), 62, s * (j.jaw - 22), 58, s * (j.jaw - 22), 44).line(s * (j.cheek - 14), -14).lay(c, 0, .25f); break;	// at the sides
	default: break;
	}
}

}

void drawHair(Brush& b, int hair, bool front, uint32_t color)
{
	int page, place;
	where(HAIRS, hair, page, place);
	if (front) hairFront(b, page, place, JAWS[0], color);
	else if (place != 7 || page == 2 || page == 3 || page == 9) hairBack(b, page, JAWS[0], color);
}
void drawMarks(Brush& b, int wrinkles, int makeup, uint32_t skin)
{
	drawMakeup(b, makeup, skin);
	drawWrinkles(b, wrinkles, skin);
}
void drawBeardOf(Brush& b, int beard, uint32_t color) { drawBeard(b, beard, JAWS[0], color); }
std::vector<Point> headOutline(int face, float grow)
{
	aurora::Canvas none(1, 1);
	Brush b(none);
	headShape(b, JAWS[face], grow);
	return b.outline();
}

namespace {

enum Part { Back = 1, Front = 2, Body = 4 };	// what hangs behind the body, the head itself, what it stands on
void head(Brush& b, const Buddy& in, bool blink, int what)
{
	Buddy w = in;
	limit(w);
	const Jaw& j = JAWS[w.face];
	const uint32_t skin = SKIN[w.skin], hair = HAIR_COLOR[w.hairColor];
	int page, place;
	where(HAIRS, w.hair, page, place);
	const float turned = w.flip ? -1.f : 1.f;
	Brush::Matrix was = b.place(0, 0, turned, 1);
	// ("only at the sides": what would go over the top at the back isn't there)
	const bool bald = place == 7;
	if (what & Back && !(bald && page != 2 && page != 3 && page != 9)) hairBack(b, page, j, hair);
	b.m = was;
	if (!(what & Front)) return;

	for (int s = -1; s <= 1; s += 2)
	{
		b.oval(s * (j.cheek + 3), 8, 14, 20);
		b.puff(skin, 1.2f, .1f);
		b.oval(s * (j.cheek + 5), 9, 7, 11).fill(faint(dark(skin, .3f), .35f));
	}
	headShape(b, j, bald ? 2 : 0);
	b.puff(skin, 1.25f, .22f);
	// the hair's shadow on the forehead
	was = b.place(0, 9, turned, 1);
	b.gather(true); hairFront(b, page, place, j, hair); b.gather(false);
	b.shade(faint(dark(skin, .55f), .38f), 13);
	b.m = was;
	drawMakeup(b, w.makeup, skin);
	drawWrinkles(b, w.wrinkles, skin);

	// Where games put the parts: on a sheet of 64 x 64 laid over the face, its middle at 32
	const float U = 3.55f;
	auto y64 = [&](float base, int y) { return (base + y * 1.16f - 32) * U - 6; };
	drawBeard(b, w.beard, j, HAIR_COLOR[w.beardColor]);
	{
		const float size = (1 + .4f * w.noseSize) * 11;
		was = b.place(0, y64(24.5f, w.noseY) - 4, size, size);
		b.oval(0, .06f, .4f, .34f).puff(skin, 1, .5f);
		drawNose(b, w.nose, dark(skin, .42f));
		b.m = was;
	}
	{
		const float s = 1 + .4f * w.mouthSize;
		was = b.place(0, y64(29.25f, w.mouthY), s * 12.6f, s * 9.6f * (.12f * w.mouthTall + .64f));
		drawMouth(b, w.mouth, mouthInk(w.mouthColor));
		b.m = was;
	}
	if (w.mustache)
	{
		const float s = 1 + .4f * w.mustacheSize;
		was = b.place(0, y64(31.7f, w.mustacheY), s * 13, s * 10);
		drawMustache(b, w.mustache, HAIR_COLOR[w.beardColor]);
		b.m = was;
	}
	EyeInk ink;
	ink.iris = EYE_COLOR[w.eyeColor];
	for (int s = -1; s <= 1; s += 2)
	{
		const float size = 1 + .4f * w.eyeSize, x = (3.4f + w.eyeApart * .89f + size * 2.05f) * U;
		was = b.place(s * x, y64(18.45f, w.eyeY), size * 11.6f, size * 11 * (blink ? .1f : .12f * w.eyeTall + .64f), s * (w.eyeTurn - 4) * -.19f);
		drawEye(b, w.eye, s, ink);
		b.m = was;
	}
	for (int s = -1; s <= 1; s += 2)
	{
		const float size = 1 + .4f * w.browSize, x = (3.4f + w.browApart * .89f + size * 2.05f) * U;
		was = b.place(s * x, y64(16.55f, w.browY), size * 11, size * 10 * (.12f * w.browTall + .64f), s * (w.browTurn - 6) * -.19f);
		drawBrow(b, w.brow, s, HAIR_COLOR[w.browColor]);
		b.m = was;
	}
	if (w.mole) b.oval((w.moleX * .89f - 14.2f) * U, y64(17.95f, w.moleY), 2.2f + w.moleSize * .7f, 2.2f + w.moleSize * .7f).fill(0xff2a1a22);

	was = b.place(0, 0, turned, 1);
	hairFront(b, page, place, j, hair);
	b.m = was;
	if (w.glasses)
	{
		const float s = (.4f * w.glassSize + 1) / 2.6f;
		was = b.place(0, y64(21, w.glassY) - 2, 92 * s, 92 * s);
		drawGlasses(b, w.glasses, GLASS_COLOR[w.glassColor], 0x30ffffff);
		b.m = was;
	}
}

// Standing: legs, a body like a bell with thin arms at its sides. The feet are at 0,0; returns where the head's middle goes
float standing(Brush& b, const Buddy& who, bool draw, Pose pose = Pose::Rest)
{
	const uint32_t shirt = SHIRT[who.shirt % SHIRTS], skin = SKIN[who.skin % SKINS];
	const float legs = 40 + who.height * .34f, trunk = 78 + who.height * .42f, wide = 34 + who.width * .38f, top = -legs - trunk;
	if (!draw) return top - 92;
	for (int e = -1; e <= 1; e += 2) b.move(e * wide * .46f, -legs - 10).line(e * wide * .5f, -9).thick(wide * .66f).puff(0xff55535f, 1.2f, .12f);
	for (int e = -1; e <= 1; e += 2)
	{
		if (pose == Pose::Clap || pose == Pose::PumpLeft || pose == Pose::PumpRight) continue;	// (those are before the body)
		if (pose == Pose::ArmsUp || (pose == Pose::LeftUp && e < 0) || (pose == Pose::RightUp && e > 0))
		{
			// past the head, which is wide
			const float hx = e * std::max(134.f, wide + 74), hy = top - 26;
			b.oval(hx + e * 4, hy - 8, 13, 13).puff(skin, 1, .2f);
			b.move(e * wide * .56f, top + 26).bend(e * (wide + 52), top + 52, hx, hy).thick(19).puff(dark(shirt, .03f), 1.1f, .2f);
			continue;
		}
		const float hx = e * (wide + 27), hy = top + 24 + trunk * .74f;
		b.oval(hx, hy + 5, 13, 13).puff(skin, 1, .2f);
		b.move(e * wide * .56f, top + 24).bend(e * (wide + 14), top + 30, hx, hy - 6).thick(19).puff(dark(shirt, .03f), 1.1f, .2f);
	}
	b.move(-wide * .5f, top + 6).curve(-wide * .86f, top + 14, -wide * 1.02f, top + trunk * .6f, -wide * 1.1f, -legs - 2).bend(0, -legs + 12, wide * 1.1f, -legs - 2);
	b.curve(wide * 1.02f, top + trunk * .6f, wide * .86f, top + 14, wide * .5f, top + 6).puff(shirt, 1.2f, .22f);
	b.oval(0, top - 2, wide * .95f, 24).shade(0x55100820, 12);	// the head's shadow
	if (pose == Pose::Clap)
		for (int e = -1; e <= 1; e += 2)
		{
			const float hy = top + 24 + trunk * .42f;
			b.move(e * wide * .7f, top + 28).bend(e * (wide + 34), hy + 10, e * 15, hy).thick(19).puff(dark(shirt, .12f), 1.1f, .2f);
			b.oval(e * 9, hy - 2, 13, 13).puff(skin, 1, .2f);
		}
	if (pose == Pose::PumpLeft || pose == Pose::PumpRight)
		for (int e = -1; e <= 1; e += 2)
		{
			const bool high = (e < 0) == (pose == Pose::PumpLeft);
			const float hx = e * (wide * .5f + 12), hy = top + trunk * (high ? .3f : .74f);
			b.move(e * wide * .66f, top + 26).bend(e * (wide + 44), top + trunk * (high ? .7f : .62f), hx, hy).thick(19).puff(dark(shirt, .12f), 1.1f, .2f);
			b.oval(hx - e * 5, hy, 15, 14).puff(skin, 1, .2f);
		}
	return top - 92;
}

// Painting a round buddy takes longer than a frame may on the console, so each picture is painted once and kept while
// it is in use. In layers, because the head moves on its body.
struct Picture
{
	Buddy who;
	int part = 0;
	bool blink = false;
	Pose pose = Pose::Rest;
	float scale = 0;
	int x = 0, y = 0;		// its top left from the drawing's 0,0, in pixels
	aurora::Canvas px = aurora::Canvas(1, 1);
	unsigned used = 0;
};
const Picture* picture(const Buddy& who, int part, bool blink, float scale, bool paint = true, Pose pose = Pose::Rest)
{
	static std::vector<Picture> kept;
	static unsigned clock = 0;
	// only what one can see in this layer tells two of them apart
	Buddy look;
	if (part == Body) { look.shirt = who.shirt; look.skin = who.skin; look.height = who.height; look.width = who.width; }
	else { look = who; const Buddy b; look.name = b.name; look.author.clear(); look.girl = look.month = look.day = look.shirt = 0; look.favourite = false; look.height = look.width = 64; look.id = 0; std::fill(look.system, look.system + 8, 0); std::fill(look.mac, look.mac + 6, 0); look.copy = b.copy; look.share = b.share; look.options = b.options; look.origin = b.origin; }
	blink = blink && part & Front;
	clock++;
	for (Picture& p : kept) if (p.part == part && p.blink == blink && p.pose == pose && p.scale == scale && p.who == look) { p.used = clock; return &p; }
	if (!paint) return nullptr;

	// room for the widest and the tallest there are, then cut down to what was painted
	const float left = -200, up = part == Body ? -260 : -215, w = 400, h = part == Body ? 280 : 420;
	aurora::Canvas c((int)(w * scale) + 2, (int)(h * scale) + 2);
	std::fill(c.px.begin(), c.px.end(), 0u);
	Brush b(c);
	b.raw = true;
	b.place(-left * scale, -up * scale, scale, scale);
	if (part == Body) standing(b, look, true, pose); else head(b, look, blink, part);
	int x0 = c.w, y0 = c.h, x1 = 0, y1 = 0;
	for (int y = 0; y < c.h; y++) for (int x = 0; x < c.w; x++) if (c.px[(size_t)y * c.w + x] >> 24) { x0 = std::min(x0, x); x1 = std::max(x1, x + 1); y0 = std::min(y0, y); y1 = std::max(y1, y + 1); }
	if (x0 >= x1) x0 = y0 = 0, x1 = y1 = 1;
	Picture p;
	p.who = look; p.part = part; p.blink = blink; p.pose = pose; p.scale = scale; p.used = clock;
	p.x = (int)std::floor(left * scale) + x0; p.y = (int)std::floor(up * scale) + y0;
	p.px = aurora::Canvas(x1 - x0, y1 - y0);
	for (int y = y0; y < y1; y++) std::copy(&c.px[(size_t)y * c.w + x0], &c.px[(size_t)y * c.w + x0] + (x1 - x0), &p.px.px[(size_t)(y - y0) * p.px.w]);

	// the ones not asked for the longest go first: 3 million pixels are 12 MB
	size_t all = p.px.px.size();
	for (const Picture& q : kept) all += q.px.px.size();
	while (all > 3000000 && !kept.empty())
	{
		const auto oldest = std::min_element(kept.begin(), kept.end(), [](const Picture& a, const Picture& b) { return a.used < b.used; });
		all -= oldest->px.px.size();
		kept.erase(oldest);
	}
	kept.push_back(std::move(p));
	return &kept.back();
}
// at x,y: across on whole pixels, down in between two as well, so slow breathing doesn't jump
void lay(aurora::Canvas& c, const Picture& p, float x, float y)
{
	const int X = (int)std::lround(x) + p.x, Y = (int)std::floor(y);
	const float f = y - Y;
	for (int j = 0; j <= p.px.h; j++)
	{
		const int cy = Y + p.y + j;
		if (cy < 0 || cy >= c.h) continue;
		const uint32_t* here = j < p.px.h ? &p.px.px[(size_t)j * p.px.w] : nullptr;
		const uint32_t* above = j ? &p.px.px[(size_t)(j - 1) * p.px.w] : nullptr;
		uint32_t* row = &c.px[(size_t)cy * c.w];
		for (int i = std::max(0, -X); i < p.px.w && X + i < c.w; i++)
		{
			const uint32_t a = here ? here[i] : 0, b = above ? above[i] : 0;
			if (!((a | b) >> 24)) continue;
			if (f < .02f || a == b) { if (a >> 24) aurora::blend(row[X + i], a, 1); continue; }
			const float wa = (a >> 24) * (1 - f), wb = (b >> 24) * f, sum = wa + wb;
			if (sum < .5f) continue;
			auto ch = [&](int s) { return (uint32_t)(((a >> s & 255) * wa + (b >> s & 255) * wb) / sum + .5f) << s; };
			aurora::blend(row[X + i], (uint32_t)(sum + .5f) << 24 | ch(16) | ch(8) | ch(0), 1);
		}
	}
}

}

void drawHead(Brush& b, const Buddy& who, bool blink) { head(b, who, blink, Back | Front); }

// the same turned and narrowed about mx,my; ox,oy is where the picture's 0,0 would be
void layTurned(aurora::Canvas& c, const Picture& p, float ox, float oy, float mx, float my, float turn, float slim)
{
	const float a = turn * 6.2831853f, co = std::cos(a), si = std::sin(a);
	const float thin = std::fabs(slim) < .08f ? .08f : slim;
	const float x0 = ox + p.x - mx, y0 = oy + p.y - my, x1 = x0 + p.px.w, y1 = y0 + p.px.h;
	const float far = std::sqrt(std::max(x0 * x0, x1 * x1) + std::max(y0 * y0, y1 * y1)) + 1;
	for (int y = std::max(0, (int)(my - far)); y < std::min<int>(c.h, (int)(my + far) + 1); y++)
		for (int x = std::max(0, (int)(mx - far)); x < std::min<int>(c.w, (int)(mx + far) + 1); x++)
		{
			const float dx = x + .5f - mx, dy = y + .5f - my;
			const float u = (dx * co + dy * si) / thin - x0 - .5f, v = dy * co - dx * si - y0 - .5f;
			const int i = (int)std::floor(u), j = (int)std::floor(v);
			if (i < -1 || j < -1 || i >= p.px.w || j >= p.px.h) continue;
			// (each corner counts as much as it is painted, or the edges would go dark)
			float sum[4] = {};
			for (int n = 0; n < 4; n++)
			{
				const int xx = i + (n & 1), yy = j + (n >> 1);
				if (xx < 0 || yy < 0 || xx >= p.px.w || yy >= p.px.h) continue;
				const uint32_t q = p.px.px[(size_t)yy * p.px.w + xx];
				const float w = (n & 1 ? u - i : 1 - u + i) * (n >> 1 ? v - j : 1 - v + j) * (q >> 24);
				sum[0] += w; sum[1] += w * (q >> 16 & 255); sum[2] += w * (q >> 8 & 255); sum[3] += w * (q & 255);
			}
			if (sum[0] < 1) continue;
			const uint32_t q = (uint32_t)(sum[1] / sum[0]) << 16 | (uint32_t)(sum[2] / sum[0]) << 8 | (uint32_t)(sum[3] / sum[0]);
			aurora::blend(c.px[(size_t)y * c.w + x], 0xff000000u | q, std::min(1.f, sum[0] / 255));
		}
}

void drawBuddy(aurora::Canvas& c, const Buddy& who, float x, float y, float w, float h, bool blink, float bob)
{
	// 500 high with the tallest hair on the tallest one
	const float s = c.w / aurora::W, k = std::min(w / 330, h / 500) * s, fx = (x + w / 2) * s, fy = (y + h) * s - 8 * k;
	Brush b(c);
	b.place(fx, fy, k, k);
	b.oval(0, 0, (34 + who.width * .38f) * 1.5f, 10).fill(0x33000000);
	const float up = (standing(b, who, false) + bob) * k;
	lay(c, *picture(who, Back, false, k), fx, fy + up);
	lay(c, *picture(who, Body, false, k), fx, std::round(fy));
	lay(c, *picture(who, Front, blink, k), fx, fy + up);
}

bool drawDancer(aurora::Canvas& c, const Buddy& who, float x, float y, float h, const Move& m, bool paint)
{
	const float s = c.w / aurora::W, k = h / 500 * s;
	// a new pose is a body to paint; the head is the same for all of them, and shut eyes can wait
	if (!paint && !(picture(who, Back, false, k, false) && picture(who, Body, false, k, false, m.pose) && picture(who, Front, false, k, false))) return false;
	const float fx = x * s, fy = y * s, air = std::max(0.f, m.hop) * k;
	Brush b(c);
	b.place(fx, fy, k, k);
	const float near = 1 - std::min(.45f, std::max(0.f, m.hop) / 120);	// (its shadow gets smaller as it leaves the floor)
	b.oval(0, 0, (34 + who.width * .38f) * 1.5f * near, 10 * near).fill(0x33000000);
	const float up = (standing(b, who, false) + m.bob) * k - air, hx = fx + m.lean * k;
	if (m.turn || m.slim != 1)
	{
		const float my = fy - air - 200 * k;	// about their belly
		if (m.slim > 0) layTurned(c, *picture(who, Back, false, k), hx, fy + up, fx, my, m.turn, m.slim);
		layTurned(c, *picture(who, Body, false, k, true, m.pose), fx, fy - air, fx, my, m.turn, m.slim);
		if (m.slim > 0) layTurned(c, *picture(who, Front, false, k), hx, fy + up, fx, my, m.turn, m.slim);
		else
		{
			// from behind: the head's skin, short hair on it, and what falls down behind
			const uint32_t skin = SKIN[who.skin % SKINS];
			Brush h(c);
			h.place(hx, fy + up, k * std::max(.08f, -m.slim), k);
			for (int e = -1; e <= 1; e += 2) h.oval(e * 84.f, 10, 13, 19).fill(dark(skin, .06f));
			h.oval(0, 6, 84, 96).fill(dark(skin, .04f));
			h.oval(0, -14, 90, 92).fill(HAIR_COLOR[who.hairColor % HAIR_COLORS]);
			h.oval(-26, -58, 30, 18).fill(0x22ffffff);
			layTurned(c, *picture(who, Back, false, k), hx, fy + up, fx, my, m.turn, m.slim);
		}
		return true;
	}
	lay(c, *picture(who, Back, false, k), hx, fy + up);
	lay(c, *picture(who, Body, false, k, true, m.pose), fx, std::round(fy - air));
	const Picture* front = m.blink ? picture(who, Front, true, k, paint) : nullptr;
	lay(c, front ? *front : *picture(who, Front, false, k), hx, fy + up);
	return true;
}

bool drawPortrait(aurora::Canvas& c, const Buddy& who, float x, float y, float size, bool paint)
{
	const float s = c.w / aurora::W;
	const Picture* p = picture(who, Back | Front, false, size / 325 * s, paint);
	if (p) lay(c, *p, (x + size / 2) * s, std::round((y + size * .53f) * s));
	return p;
}

}
