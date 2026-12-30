// Drawing into plain pixel buffers, shared by the home screen and Settings: rounded boxes, pictures and words.
// Everything is laid out in 640x480 units; a canvas of any 4:3 size scales them.
#pragma once
#include <algorithm>
#include <cmath>
#include <ft2build.h>
#include FT_FREETYPE_H
#include "home.h"
#include "look.h"
#include "sprite.h"
#include "../../third_party/stb_image.h"

namespace aurora {

const float W = 640, H = 480;	// the units everything is laid out in; a canvas of any 4:3 size scales them

inline void blend(uint32_t& d, uint32_t c, float cover)
{
	float a = (c >> 24) / 255.f * cover;
	if (a <= 0) return;
	auto mix = [&](int s) { float o = (d >> s & 255), n = (c >> s & 255); return (uint32_t)(o + (n - o) * a + .5f) << s; };
	d = 0xff000000u | mix(16) | mix(8) | mix(0);
}

struct Pen
{
	Canvas& c;
	float s;
	explicit Pen(Canvas& c) : c(c), s(c.w / W) {}

	void box(float x, float y, float w, float h, float r, uint32_t col, float border = 0, uint32_t edge = 0)
	{
		x *= s; y *= s; w *= s; h *= s; r = std::min(r * s, std::min(w, h) / 2); border *= s;
		// between the corners, clear of the edges, every pixel is just the colour
		const float deep = border + 1;
		const int inner0 = std::max(0, (int)std::ceil(x + std::max(r, deep))), inner1 = std::min(c.w, (int)(x + w - std::max(r, deep)));
		for (int py = std::max(0, (int)y - 1); py < std::min(c.h, (int)(y + h) + 2); py++)
		{
			const bool plain = inner1 > inner0 && py >= y + deep && py + 1 <= y + h - deep;
			for (int px = std::max(0, (int)x - 1); px < std::min(c.w, (int)(x + w) + 2); px++)
			{
				if (plain && px == inner0)
				{
					uint32_t* const row = &c.px[(size_t)py * c.w];
					if (col >> 24 == 255) std::fill(row + inner0, row + inner1, col);
					else if (col >> 24) for (int i = inner0; i < inner1; i++) blend(row[i], col, 1);
					px = inner1 - 1;
					continue;
				}
				float o = covered(px + .5f, py + .5f, x, y, w, h, r);
				if (o <= 0) continue;
				uint32_t& d = c.px[(size_t)py * c.w + px];
				float in = border > 0 ? covered(px + .5f, py + .5f, x + border, y + border, w - 2 * border, h - 2 * border, std::max(0.f, r - border)) : o;
				blend(d, col, in);
				if (border > 0) blend(d, edge, std::max(0.f, o - in));
			}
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
				float o = covered(px + .5f, py + .5f, x, y, size, size, r);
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

// The scenery as home/scene.png keeps it (tools/aurora-art/make.py): how much of each colour a pixel has. Red: the
// light colour, green: the strong one, blue: the far hills' highlight, alpha: white; the rest is the paper.
struct Scenery
{
	std::string dir, look = "?";
	Picture weights, cozy, topBg, bottomBg;
	int w = 0, h = 0;	// the screens' size, which all four are kept in

	// a colour's pair as the look shows it, and the pixel mixed from them (screen: c is a whole one, not a piece)
	void compose(Canvas& c, uint32_t a, uint32_t b, float strength = 1, bool screen = true)
	{
		if (screen) read(c.w, c.h);
		if (lookName() == "-cozy") { stretch(c, cozy); return; }
		if (weights.empty()) { std::fill(c.px.begin(), c.px.end(), PAPER); return; }
		uint32_t high = 0xffffffff;
		if (lookName() == "-night") { a = mix(0xff33257c, a, .14f); b = mix(0xff1b1350, b, .16f); high = 0xff4a37b0; }
		if (lookName() == "-clear") { a = mix(0xffd9c4ff, a, .7f); b = mix(0xffa77ff0, b, .62f); }
		a = mix(PAPER, a, strength); b = mix(PAPER, b, strength); high = mix(PAPER, high, strength);
		const uint32_t white = mix(PAPER, 0xffffffff, strength);
		// two channels side by side in one number: a sum of weights never passes 255, so they don't spill over
		auto rb = [](uint32_t q) { return q & 0xff00ff; };
		auto g = [](uint32_t q) { return q >> 8 & 255; };
		for (int y = 0; y < c.h; y++)
		{
			const uint32_t* from = &weights.px[(size_t)(y * weights.h / c.h) * weights.w];
			uint32_t* to = &c.px[(size_t)y * c.w];
			for (int x = 0; x < c.w; x++)
			{
				const uint32_t q = from[c.w == weights.w ? x : x * weights.w / c.w];
				uint32_t wa = q >> 16 & 255, wb = q >> 8 & 255, wh = q & 255;
				const uint32_t ww = q >> 24, sum = wa + wb + wh + ww, wp = sum < 255 ? 255 - sum : 0;
				// (rounded one by one they can come to a little more than 255: taken off the biggest)
				if (sum > 255) { uint32_t& big = wa > wb ? wa > wh ? wa : wh : wb > wh ? wb : wh; big -= std::min(big, sum - 255); }
				const uint32_t two = rb(a) * wa + rb(b) * wb + rb(high) * wh + rb(white) * ww + rb(PAPER) * wp;
				const uint32_t one = g(a) * wa + g(b) * wb + g(high) * wh + g(white) * ww + g(PAPER) * wp;
				to[x] = 0xff000000u | (((two >> 16) + 128) * 257 >> 16 << 16) | ((one + 128) * 257 >> 16 << 8) | ((two & 0xffff) + 128) * 257 >> 16;
			}
		}
	}
	static void stretch(Canvas& c, const Picture& p)
	{
		if (p.w == c.w && p.h == c.h) { std::copy(p.px.begin(), p.px.end(), c.px.begin()); return; }
		for (int y = 0; y < c.h; y++)
			for (int x = 0; x < c.w; x++)
				c.px[(size_t)y * c.w + x] = p.empty() ? PAPER : p.px[(size_t)(y * p.h / c.h) * p.w + x * p.w / c.w];
	}
	// a picture in another size, its four parts averaged each by itself (in the weights the last one is no opacity)
	static Picture sized(const Picture& p, int w, int h)
	{
		if (p.empty() || (p.w == w && p.h == h)) return p;
		Picture out;
		out.w = w; out.h = h; out.px.resize((size_t)w * h);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				const float x0 = (float)x * p.w / w, x1 = (float)(x + 1) * p.w / w, y0 = (float)y * p.h / h, y1 = (float)(y + 1) * p.h / h;
				float t[4] = {0, 0, 0, 0}, all = 0;
				for (int v = (int)y0; v < p.h && v < y1; v++)
					for (int u = (int)x0; u < p.w && u < x1; u++)
					{
						const float k = (std::min(x1, u + 1.f) - std::max(x0, (float)u)) * (std::min(y1, v + 1.f) - std::max(y0, (float)v));
						const uint32_t q = p.px[(size_t)v * p.w + u];
						for (int i = 0; i < 4; i++) t[i] += k * (q >> 8 * i & 255);
						all += k;
					}
				uint32_t q = 0;
				for (int i = 0; i < 4; i++) q |= std::min(255u, (uint32_t)(t[i] / all + .5f)) << 8 * i;
				out.px[(size_t)y * w + x] = q;
			}
		return out;
	}
	void read(int cw, int ch)
	{
		if (look == lookName() && w == cw && h == ch) return;
		look = lookName(); w = cw; h = ch;
		weights = look == "-cozy" ? Picture() : sized(image(dir + (look == "-night" ? "/home/scene-night.png" : "/home/scene.png")), w, h);
		cozy = look == "-cozy" ? sized(image(dir + "/home/cozy.jpg"), w, h) : Picture();
		Canvas c(w, h);
		compose(c, 0xffdfe6ff, 0xffb4bdf6, look == "-cozy" ? 1 : .6f);
		if (look == "-cozy") for (uint32_t& q : c.px) q = mix(q, PAPER, .45f);	// (words are read on it)
		topBg.w = c.w; topBg.h = c.h; topBg.px = c.px;
		// (the lower screen: plain paper, the tiles are what there is to see. It had small dots.)
		std::fill(c.px.begin(), c.px.end(), PAPER);
		bottomBg.w = c.w; bottomBg.h = c.h; bottomBg.px = std::move(c.px);
	}
};
// (one for all the pages: they are big)
inline Scenery& scenery(const std::string& dir) { static Scenery s; if (s.dir != dir && !dir.empty()) { s.dir = dir; s.look = "?"; } return s; }

// the two colours of each of our apps: its tile and its scenery; false for what is none of them
inline bool appColors(const std::string& app, uint32_t& a, uint32_t& b)
{
	struct Two { const char* app; uint32_t a, b; };
	static const Two OURS[] = {{"files", 0xffe3ecff, 0xff9dbbfa}, {"settings", 0xffffeac9, 0xffffc56f}, {"mail", 0xffffdfe6, 0xffff9fb4},
		{"buddies", 0xffd3eeff, 0xff86c5fb}, {"media", 0xffffdcf0, 0xffff9ad0}, {"friends", 0xffe0f5d8, 0xff8fdc8c}, {"plaza", 0xffffe9dc, 0xffffbb98}, {"stickers", 0xffe6dcff, 0xffb79cff}, {"consoles", 0xfffff0c9, 0xffffcf70}, {"find", 0xffd3f7fb, 0xff7fdcea},
		{"apps", 0xffd6f8f1, 0xff7edac9}, {"folder", 0xffefeaff, 0xffb9a9f7}};
	for (const Two& o : OURS) if (app == o.app) { a = o.a; b = o.b; return true; }
	return false;
}

struct Art
{
	std::string dir;
	Scenery& view;
	const Picture &topBg, &bottomBg;
	FT_Library ft = nullptr;
	FT_Face bold = nullptr, heavy = nullptr;
	Sprite flame;	// the streak's, made when first shown
	Picture kept; std::string sceneFor;	// scene()'s last one
	Sprite shown; std::string shownFor;	// show()'s

	explicit Art(const std::string& assets) : dir(assets), view(scenery(assets)), topBg(view.topBg), bottomBg(view.bottomBg)
	{
		if (!FT_Init_FreeType(&ft))
		{
			if (FT_New_Face(ft, (assets + "/fonts/Manrope-Bold.ttf").c_str(), 0, &bold)) bold = nullptr;
			if (FT_New_Face(ft, (assets + "/fonts/Manrope-ExtraBold.ttf").c_str(), 0, &heavy)) heavy = nullptr;
		}
	}
	~Art() { if (ft) FT_Done_FreeType(ft); }
	Art(const Art&) = delete;
	// (p: topBg or bottomBg; made again first when the look was changed)
	void background(Canvas& c, const Picture& p) { view.read(c.w, c.h); Scenery::stretch(c, p); }
	// The top screen of one of our apps: the scenery in the app's own colours, and what is always along the top. The
	// last one is kept: a page is drawn again at every press.
	void scene(Canvas& c, const std::string& app, const Status& s)
	{
		const std::string want = app + lookName() + std::to_string(c.w) + "x" + std::to_string(c.h);
		if (want != sceneFor)
		{
			uint32_t a = 0xffdfe4ff, b = 0xffa9b4f0;
			appColors(app, a, b);
			Canvas made(c.w, c.h);
			view.compose(made, a, b);
			kept.w = c.w; kept.h = c.h; kept.px = std::move(made.px);
			sceneFor = want;
		}
		std::copy(kept.px.begin(), kept.px.end(), c.px.begin());
		status(c, s);
	}
	// a picture of home/, its middle at x and y
	void show(Canvas& c, const std::string& name, float x, float y, float size)
	{
		const float s = c.w / W;
		const int px = (int)(size * s + .5f);
		if (shownFor != name || shown.w != px) { shown = resized(image(dir + "/home/" + name + ".png"), px, px); shownFor = name; }
		if (shown.w > 0) blit(c, shown, (int)(x * s) - shown.w / 2, (int)(y * s) - shown.h / 2);
	}
	// Which button does what, small, at the lower right: "A open     Y copy" with the buttons as coloured signs. Two or
	// more spaces between them. (B goes back everywhere, so no page says it unless it does something else there.)
	// The x it starts at comes back.
	float hints(Canvas& c, const std::string& line, float size = 18, float right = W - 20, float least = 20)
	{
		struct One { std::vector<std::string> signs; std::string what; float w; };
		std::vector<One> all;
		const float s = c.w / W;
		for (size_t i = 0; i < line.size();)
		{
			size_t end = line.find("  ", i);
			if (end == std::string::npos) end = line.size();
			std::string part = line.substr(i, end - i);
			One one;
			for (;;)
			{
				const std::string word = part.substr(0, part.find(' '));
				if (word != "A" && word != "B" && word != "X" && word != "Y" && word != "L" && word != "R" && word != "START" && word != "<>") break;
				one.signs.push_back(word);
				part = word.size() < part.size() ? part.substr(word.size() + 1) : "";
			}
			one.what = part;
			if (!one.signs.empty() || !part.empty()) all.push_back(std::move(one));
			i = line.find_first_not_of(' ', end);
			if (i == std::string::npos) break;
		}
		Pen p(c);
		auto sign = [&](const std::string& q) { return q.size() == 1 ? size * 1.4f : width(heavy, q, (int)(size * .72f * s + .5f)) / s + size * .8f; };
		auto measure = [&]
		{
			float sum = 0;
			for (One& o : all)
			{
				o.w = o.what.empty() ? 0 : width(bold, o.what, (int)(size * s + .5f)) / s;
				for (const std::string& q : o.signs) o.w += sign(q) + size * .3f;
				sum += o.w + size;
			}
			return sum - size;
		};
		while (measure() > right - least && size > 12) size -= 1;
		const float high = size * 1.4f, y = 454 - high / 2;
		float x = right;
		for (size_t n = all.size(); n--;)
		{
			const One& o = all[n];
			text(c, bold, o.what, x, y + (high - size * 1.36f) / 2, size, INK, 2);
			float at = x - o.w;
			for (const std::string& q : o.signs)
			{
				const float w = sign(q);
				p.box(at, y, w, high, high / 2, q == "A" ? 0xffe2455b : q == "B" ? 0xffc27f00 : q == "X" ? 0xff3f7fe8 : q == "Y" ? 0xff128a6d : 0xff6a6c84);
				const float letter = q.size() == 1 ? size * .85f : size * .72f;
				text(c, heavy, q, at + w / 2, y + (high - letter * 1.36f) / 2, letter, 0xffffffff, 1);
				at += w + size * .3f;
			}
			x -= o.w + size;
		}
		return x + size;
	}
	// what just happened, in the place of the help
	void news(Canvas& c, const std::string& what)
	{
		Pen p(c);
		const float s = c.w / W, w = std::min(W - 40, width(heavy, what, (int)(20 * s + .5f)) / s + 56);
		p.box((W - w) / 2, 430, w, 42, 21, CARD, 2, ACCENT);
		text(c, heavy, what, W / 2, 438, 20, INK, 1, w - 40);
	}
	// what is always along the top: the date, Wi-Fi, the battery and the clock
	void status(Canvas& c, const Status& s)
	{
		Pen p(c);
		text(c, bold, s.date, 22, 13, 21, INK);
		if (s.streak > 0)
		{
			const float x = 22 + width(bold, s.date, (int)(21 * c.w / W + .5f)) / (c.w / W) + 16;
			const int size = (int)(30 * c.w / W + .5f);
			if (flame.w != size) flame = resized(image(dir + "/home/streak.png"), size, size);
			blit(c, flame, (int)(x * c.w / W), (int)(10 * c.w / W));
			text(c, heavy, std::to_string(s.streak), x + 33, 13, 21, INK);
		}
		const float clock = width(heavy, s.clock, (int)(22 * c.w / W + .5f)) / (c.w / W);
		text(c, heavy, s.clock, W - 20, 12, 22, INK, 2);
		float x = W - 20 - clock - 12;
		if (s.battery >= 0)
		{
			const uint32_t body = s.battery <= 15 && !s.charging ? 0xffe2455b : 0xff2fae52, full = s.battery <= 15 && !s.charging ? 0xffff9aa6 : 0xff9df0ac;
			x -= 33;
			p.box(x, 17, 28, 17, 5.5f, body);
			p.box(x + 29.5f, 22, 3, 7, 1.5f, body);
			p.box(x + 3, 20, std::max(3.f, 22.f * std::min(100, s.battery) / 100), 11, 3, full);
			if (s.charging) { p.box(x + 9, 24, 10, 3, 1, 0xff135c28); p.box(x + 12.5f, 20.5f, 3, 10, 1, 0xff135c28); }
			x -= 6;
			const std::string left = std::to_string(s.battery) + "%";
			text(c, bold, left, x, 14, 18, SUB, 2);
			x -= width(bold, left, (int)(18 * c.w / W + .5f)) / (c.w / W) + 12;
		}
		if (s.wifi >= 0)
		{
			for (int i = 0; i < 3; i++) p.box(x - 26 + i * 9, 28 - i * 5.f, 7, 6 + i * 5.f, 2, i < s.wifi ? 0xff3f9df0 : TRACK);
			x -= 38;
		}
		if (s.visitor) { p.box(x - 19, 15, 21, 21, 10.5f, 0x552fae52); p.box(x - 15, 19, 13, 13, 6.5f, 0xff2fae52, 1.5f, 0xffffffff); }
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
	std::string cut(FT_Face f, std::string t, int px, float max)
	{
		if (width(f, t, px) <= max) return t;
		while (!t.empty() && width(f, t + "...", px) > max)
		{
			while (!t.empty() && (t.back() & 0xc0) == 0x80) t.pop_back();
			if (!t.empty()) t.pop_back();
		}
		return t + "...";
	}
	// align: 0 from x, 1 centred on x, 2 ending at x. A line too long for max is cut with three dots.
	void text(Canvas& c, FT_Face f, std::string t, float x, float y, float size, uint32_t col, int align = 0, float max = 0)
	{
		if (!f) return;
		float s = c.w / W;
		int px = (int)(size * s + .5f);
		if (max > 0) t = cut(f, t, px, max * s);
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
	// a line as a sprite, on a soft cloud of the paper's colour: to be read on the scenery, and to pop
	Sprite words(FT_Face f, const std::string& line, float size, float s, uint32_t ink, float max)
	{
		if (!f || line.empty()) return Sprite();
		const int px = (int)(size * s + .5f), soft = (int)(7 * s);
		const std::string t = cut(f, line, px, max * s);
		Sprite out((int)width(f, t, px) + 2 * soft + 4, (int)(px * 1.4f) + 2 * soft);
		std::vector<float> on(out.px.size(), 0);
		float pen = soft + 2;
		FT_Set_Pixel_Sizes(f, 0, px);
		for (uint32_t ch : points(t))
		{
			if (FT_Load_Char(f, ch, FT_LOAD_RENDER)) continue;
			FT_GlyphSlot g = f->glyph;
			for (int gy = 0; gy < (int)g->bitmap.rows; gy++)
				for (int gx = 0; gx < (int)g->bitmap.width; gx++)
				{
					const int x = (int)pen + g->bitmap_left + gx, y = soft + px - g->bitmap_top + gy;
					if (x < 0 || y < 0 || x >= out.w || y >= out.h) continue;
					float& o = on[(size_t)y * out.w + x];
					o = std::max(o, g->bitmap.buffer[gy * g->bitmap.pitch + gx] / 255.f);
				}
			pen += g->advance.x / 64.f;
		}
		std::vector<float> glow = on, tmp(on.size());
		const int r = std::max(1, soft / 3);
		for (int pass = 0; pass < 2; pass++)
			for (int way = 0; way < 2; way++)
			{
				const int n = way ? out.h : out.w, m = way ? out.w : out.h, step = way ? out.w : 1, line2 = way ? 1 : out.w;
				for (int j = 0; j < m; j++)
				{
					float sum = 0;
					for (int i2 = -r; i2 < n; i2++)
					{
						if (i2 + r < n) sum += glow[(size_t)j * line2 + (size_t)(i2 + r) * step];
						if (i2 - r - 1 >= 0) sum -= glow[(size_t)j * line2 + (size_t)(i2 - r - 1) * step];
						if (i2 >= 0) tmp[(size_t)j * line2 + (size_t)i2 * step] = sum / (2 * r + 1);
					}
				}
				glow.swap(tmp);
			}
		for (size_t k = 0; k < on.size(); k++) out.px[k] = over(solid(PAPER, std::min(.92f, glow[k] * 2.2f)), solid(ink, on[k]));
		return out;
	}
};

}
