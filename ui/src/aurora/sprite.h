// Pictures made ready once and then only copied: what lets the home screen move with no graphics chip. A sprite's
// colours are already multiplied by how solid they are.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "home.h"

namespace aurora {

struct Sprite
{
	int w = 0, h = 0;
	std::vector<uint32_t> px;
	Sprite() = default;
	Sprite(int w, int h) : w(w), h(h), px((size_t)w * h, 0) {}
	bool empty() const { return px.empty(); }
};

// how far (x, y) is outside a rounded rectangle, negative inside
inline float outside(float x, float y, float rx, float ry, float w, float h, float r)
{
	const float dx = std::fabs(x - rx - w / 2) - w / 2 + r, dy = std::fabs(y - ry - h / 2) - h / 2 + r;
	if (dx > 0 && dy > 0) return std::sqrt(dx * dx + dy * dy) - r;
	return std::max(dx, dy) - r;
}
inline float covered(float x, float y, float rx, float ry, float w, float h, float r)
{
	return std::min(1.f, std::max(0.f, .5f - outside(x, y, rx, ry, w, h, r)));
}

inline uint32_t dimmed(uint32_t s, uint32_t a)	// a: 0 to 256
{
	return ((s & 0xff00ff) * a >> 8 & 0xff00ff) | ((s >> 8 & 0xff00ff) * a & 0xff00ff00u);
}
inline uint32_t solid(uint32_t col, float cover)	// a plain colour as a sprite's pixel
{
	const uint32_t a = (uint32_t)((col >> 24) * std::min(1.f, std::max(0.f, cover)) + .5f);
	return (dimmed(col & 0xffffffu, a + (a >> 7)) & 0xffffffu) | a << 24;
}
inline uint32_t over(uint32_t under, uint32_t s)	// (both multiplied already)
{
	uint32_t a = 255 - (s >> 24);
	a += a >> 7;
	return s + dimmed(under, a);
}

inline void blit(Canvas& c, const Sprite& s, int x, int y, float alpha = 1)
{
	const int x0 = std::max(0, -x), x1 = std::min(s.w, c.w - x), a = (int)(std::min(1.f, std::max(0.f, alpha)) * 256);
	if (a <= 0) return;
	for (int v = std::max(0, -y); v < s.h && y + v < c.h; v++)
	{
		const uint32_t* from = &s.px[(size_t)v * s.w];
		uint32_t* to = &c.px[(size_t)(y + v) * c.w] + x;
		for (int u = x0; u < x1; u++)
		{
			if (!(from[u] >> 24)) continue;
			const uint32_t q = a == 256 ? from[u] : dimmed(from[u], a);
			if (q >> 24) to[u] = (q >> 24) == 255 ? q : over(to[u], q) | 0xff000000u;
		}
	}
}

// stretched round its middle: for the moment something hops, pops or is pressed
inline void blit(Canvas& c, const Sprite& s, float cx, float cy, float sx, float sy, float alpha = 1)
{
	if (s.empty() || sx < .02f || sy < .02f) return;
	const float w = s.w * sx, h = s.h * sy, left = cx - w / 2, top = cy - h / 2;
	const int a = (int)(std::min(1.f, std::max(0.f, alpha)) * 256);
	if (a <= 0) return;
	const int du = (int)(65536 / sx), dv = (int)(65536 / sy);
	const int x0 = std::max(0, (int)std::ceil(left)), x1 = std::min(c.w, (int)(left + w)), y0 = std::max(0, (int)std::ceil(top)), y1 = std::min(c.h, (int)(top + h));
	for (int y = y0; y < y1; y++)
	{
		const int v = std::max(0, (int)(((y + .5f - top) / sy - .5f) * 65536)), v0 = std::min(s.h - 1, v >> 16), v1 = std::min(s.h - 1, v0 + 1);
		const uint32_t fv = v >> 8 & 255, *r0 = &s.px[(size_t)v0 * s.w], *r1 = &s.px[(size_t)v1 * s.w];
		int u = std::max(0, (int)(((x0 + .5f - left) / sx - .5f) * 65536));
		(void)dv;
		for (int x = x0; x < x1; x++, u += du)
		{
			const int u0 = std::min(s.w - 1, u >> 16), u1 = std::min(s.w - 1, u0 + 1);
			const uint32_t p00 = r0[u0], p01 = r0[u1], p10 = r1[u0], p11 = r1[u1];
			if (!((p00 | p01 | p10 | p11) >> 24)) continue;
			const uint32_t fu = u >> 8 & 255;
			auto pair = [&](int sh)
			{
				const uint32_t t = ((p00 >> sh & 0xff00ff) * (256 - fu) + (p01 >> sh & 0xff00ff) * fu) >> 8 & 0xff00ff;
				const uint32_t b = ((p10 >> sh & 0xff00ff) * (256 - fu) + (p11 >> sh & 0xff00ff) * fu) >> 8 & 0xff00ff;
				return (t * (256 - fv) + b * fv) >> 8 & 0xff00ff;
			};
			uint32_t q = pair(0) | pair(8) << 8;
			if (a < 256) q = dimmed(q, a);
			uint32_t& to = c.px[(size_t)y * c.w + x];
			to = over(to, q) | 0xff000000u;
		}
	}
}

// one sprite put into another
inline void put(Sprite& c, const Sprite& s, int x, int y)
{
	for (int v = std::max(0, -y); v < s.h && y + v < c.h; v++)
		for (int u = std::max(0, -x); u < s.w && x + u < c.w; u++)
		{
			uint32_t& to = c.px[(size_t)(y + v) * c.w + x + u];
			to = over(to, s.px[(size_t)v * s.w + u]);
		}
}

// A picture at another size. Each new pixel is the average of what it covers: small ones stay smooth, and a game's
// 32x32 icon made big keeps its own square pixels.
inline Sprite resized(const Picture& p, int w, int h)
{
	Sprite out(std::max(1, w), std::max(1, h));
	if (p.empty()) return out;
	w = out.w; h = out.h;
	std::vector<float> row((size_t)w * 4), sum((size_t)w * 4);
	auto across = [&](int v)
	{
		const uint32_t* from = &p.px[(size_t)v * p.w];
		for (int x = 0; x < w; x++)
		{
			const float a = (float)x * p.w / w, b = (float)(x + 1) * p.w / w;
			float t[4] = {0, 0, 0, 0};
			for (int u = (int)a; u < p.w && u < b; u++)
			{
				const uint32_t q = from[u];
				const float k = std::min(b, u + 1.f) - std::max(a, (float)u), o = (q >> 24) * k;
				t[0] += o; t[1] += (q >> 16 & 255) * o; t[2] += (q >> 8 & 255) * o; t[3] += (q & 255) * o;
			}
			for (int i = 0; i < 4; i++) row[(size_t)x * 4 + i] = t[i];
		}
	};
	const float area = (float)p.w / w * p.h / h;
	int have = -1;
	for (int y = 0; y < h; y++)
	{
		const float a = (float)y * p.h / h, b = (float)(y + 1) * p.h / h;
		std::fill(sum.begin(), sum.end(), 0.f);
		for (int v = (int)a; v < p.h && v < b; v++)
		{
			if (v != have) { across(v); have = v; }
			const float k = std::min(b, v + 1.f) - std::max(a, (float)v);
			for (size_t i = 0; i < sum.size(); i++) sum[i] += row[i] * k;
		}
		for (int x = 0; x < w; x++)
		{
			const float* t = &sum[(size_t)x * 4];
			const uint32_t o = std::min(255u, (uint32_t)(t[0] / area + .5f));
			auto one = [&](int i) { return std::min(o, (uint32_t)(t[i] / area / 255 + .5f)); };
			out.px[(size_t)y * w + x] = o << 24 | one(1) << 16 | one(2) << 8 | one(3);
		}
	}
	return out;
}

inline void roundOff(Sprite& s, float r)
{
	for (int y = 0; y < s.h; y++)
		for (int x = 0; x < s.w; x++)
		{
			if (x >= r && x < s.w - r) { x = std::max(x, (int)(s.w - r) - 1); continue; }
			const float o = covered(x + .5f, y + .5f, 0, 0, (float)s.w, (float)s.h, r);
			if (o < 1) s.px[(size_t)y * s.w + x] = dimmed(s.px[(size_t)y * s.w + x], (uint32_t)(o * 256));
		}
}

// Peter's spring (0 to 1, a little past it and back)
inline float spring(float t) { return t >= 1 ? 1 : t <= 0 ? 0 : 1 - std::exp(-6 * t) * std::cos(11 * t); }

}
