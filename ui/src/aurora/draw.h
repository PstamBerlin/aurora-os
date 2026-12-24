// Drawing into plain pixel buffers, shared by the home screen and Settings: rounded boxes, pictures and words.
// Everything is laid out in 640x480 units; a canvas of any 4:3 size scales them.
#pragma once
#include <algorithm>
#include <cmath>
#include <ft2build.h>
#include FT_FREETYPE_H
#include "home.h"
#include "../../third_party/stb_image.h"

namespace aurora {

const float W = 640, H = 480;	// the units everything is laid out in; a canvas of any 4:3 size scales them
const uint32_t INK = 0xfff3efff, SUB = 0xffc4bbe4, ACCENT = 0xffffd86b;

inline void blend(uint32_t& d, uint32_t c, float cover)
{
	float a = (c >> 24) / 255.f * cover;
	if (a <= 0) return;
	auto mix = [&](int s) { float o = (d >> s & 255), n = (c >> s & 255); return (uint32_t)(o + (n - o) * a + .5f) << s; };
	d = 0xff000000u | mix(16) | mix(8) | mix(0);
}

// how much of the pixel at (x, y) is inside a rounded rectangle
inline float inside(float x, float y, float rx, float ry, float w, float h, float r)
{
	float dx = std::max(std::max(rx + r - x, x - (rx + w - r)), 0.f), dy = std::max(std::max(ry + r - y, y - (ry + h - r)), 0.f);
	float d = dx > 0 && dy > 0 ? std::sqrt(dx * dx + dy * dy) - r : std::max({rx - x, x - (rx + w), ry - y, y - (ry + h)});
	return std::min(1.f, std::max(0.f, .5f - d));
}

struct Pen
{
	Canvas& c;
	float s;
	explicit Pen(Canvas& c) : c(c), s(c.w / W) {}

	void box(float x, float y, float w, float h, float r, uint32_t col, float border = 0, uint32_t edge = 0)
	{
		x *= s; y *= s; w *= s; h *= s; r = std::min(r * s, std::min(w, h) / 2); border *= s;
		for (int py = std::max(0, (int)y - 1); py < std::min(c.h, (int)(y + h) + 2); py++)
			for (int px = std::max(0, (int)x - 1); px < std::min(c.w, (int)(x + w) + 2); px++)
			{
				float o = inside(px + .5f, py + .5f, x, y, w, h, r);
				if (o <= 0) continue;
				uint32_t& d = c.px[(size_t)py * c.w + px];
				float in = border > 0 ? inside(px + .5f, py + .5f, x + border, y + border, w - 2 * border, h - 2 * border, std::max(0.f, r - border)) : o;
				blend(d, col, in);
				if (border > 0) blend(d, edge, std::max(0.f, o - in));
			}
	}

	// a picture in a rounded square, its pixels kept sharp
	void picture(const Picture& p, float x, float y, float size, float r)
	{
		if (p.empty()) return;
		x *= s; y *= s; size *= s; r *= s;
		for (int py = std::max(0, (int)y); py < std::min(c.h, (int)(y + size) + 1); py++)
			for (int px = std::max(0, (int)x); px < std::min(c.w, (int)(x + size) + 1); px++)
			{
				float o = inside(px + .5f, py + .5f, x, y, size, size, r);
				if (o <= 0) continue;
				int u = std::min(p.w - 1, std::max(0, (int)((px + .5f - x) / size * p.w)));
				int v = std::min(p.h - 1, std::max(0, (int)((py + .5f - y) / size * p.h)));
				blend(c.px[(size_t)py * c.w + px], p.px[(size_t)v * p.w + u], o);
			}
	}
};

inline std::vector<uint32_t> points(const std::string& s)
{
	std::vector<uint32_t> out;
	for (size_t i = 0; i < s.size();)
	{
		unsigned char c = s[i++];
		int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
		uint32_t v = c & (more == 3 ? 7 : more == 2 ? 15 : more == 1 ? 31 : 127);
		while (more-- > 0 && i < s.size()) v = v << 6 | (s[i++] & 63);
		out.push_back(v);
	}
	return out;
}

inline Picture image(const std::string& path)
{
	Picture p;
	int w, h, n;
	// a huge picture would take the handheld's memory with it
	if (!stbi_info(path.c_str(), &w, &h, &n) || (long long)w * h > 16000000) return p;
	unsigned char* d = stbi_load(path.c_str(), &w, &h, &n, 4);
	if (!d) return p;
	p.w = w; p.h = h; p.px.resize((size_t)w * h);
	for (size_t i = 0; i < p.px.size(); i++) p.px[i] = (uint32_t)d[i * 4 + 3] << 24 | d[i * 4] << 16 | d[i * 4 + 1] << 8 | d[i * 4 + 2];
	stbi_image_free(d);
	return p;
}

// which background pictures: top<this>.jpg and bottom<this>.jpg ("" the usual Aurora)
inline std::string& lookName() { static std::string n; return n; }

struct Art
{
	Picture topBg, bottomBg;
	std::string dir, shown;
	FT_Library ft = nullptr;
	FT_Face bold = nullptr, heavy = nullptr;

	explicit Art(const std::string& assets) : dir(assets)
	{
		backgrounds();
		if (!FT_Init_FreeType(&ft))
		{
			if (FT_New_Face(ft, (assets + "/fonts/Manrope-Bold.ttf").c_str(), 0, &bold)) bold = nullptr;
			if (FT_New_Face(ft, (assets + "/fonts/Manrope-ExtraBold.ttf").c_str(), 0, &heavy)) heavy = nullptr;
		}
	}
	~Art() { if (ft) FT_Done_FreeType(ft); }
	Art(const Art&) = delete;
	void backgrounds()
	{
		shown = lookName();
		topBg = image(dir + "/top" + shown + ".jpg");
		bottomBg = image(dir + "/bottom" + shown + ".jpg");
	}
	// (p: topBg or bottomBg; read again first when the look was changed)
	void background(Canvas& c, const Picture& p)
	{
		if (shown != lookName()) backgrounds();
		for (int y = 0; y < c.h; y++)
			for (int x = 0; x < c.w; x++)
				c.px[(size_t)y * c.w + x] = p.empty() ? 0xff120c28u : p.px[(size_t)(y * p.h / c.h) * p.w + x * p.w / c.w];
	}
	float width(FT_Face f, const std::string& t, int px)
	{
		if (!f) return 0;
		FT_Set_Pixel_Sizes(f, 0, px);
		float w = 0;
		for (uint32_t ch : points(t))
			if (!FT_Load_Char(f, ch, FT_LOAD_DEFAULT)) w += f->glyph->advance.x / 64.f;
		return w;
	}
	// align: 0 from x, 1 centred on x, 2 ending at x. A line too long for max is cut with three dots.
	void text(Canvas& c, FT_Face f, std::string t, float x, float y, float size, uint32_t col, int align = 0, float max = 0)
	{
		if (!f) return;
		float s = c.w / W;
		int px = (int)(size * s + .5f);
		if (max > 0 && width(f, t, px) > max * s)
		{
			while (!t.empty() && width(f, t + "...", px) > max * s)
			{
				while (!t.empty() && (t.back() & 0xc0) == 0x80) t.pop_back();
				if (!t.empty()) t.pop_back();
			}
			t += "...";
		}
		float pen = x * s - width(f, t, px) * align / 2.f;
		int base = (int)((y + size) * s);
		FT_Set_Pixel_Sizes(f, 0, px);
		for (uint32_t ch : points(t))
		{
			if (FT_Load_Char(f, ch, FT_LOAD_RENDER)) continue;
			FT_GlyphSlot g = f->glyph;
			for (int gy = 0; gy < (int)g->bitmap.rows; gy++)
				for (int gx = 0; gx < (int)g->bitmap.width; gx++)
				{
					int dx = (int)pen + g->bitmap_left + gx, dy = base - g->bitmap_top + gy;
					if (dx < 0 || dy < 0 || dx >= c.w || dy >= c.h) continue;
					blend(c.px[(size_t)dy * c.w + dx], col, g->bitmap.buffer[gy * g->bitmap.pitch + gx] / 255.f);
				}
			pen += g->advance.x / 64.f;
		}
	}
};

}
