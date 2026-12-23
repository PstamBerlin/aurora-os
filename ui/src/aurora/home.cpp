#include "home.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <ft2build.h>
#include FT_FREETYPE_H
#include "../../third_party/stb_image.h"

namespace aurora {
namespace {

const float W = 640, H = 480;	// the units everything is laid out in; a canvas of any 4:3 size scales them
const uint32_t INK = 0xfff3efff, SUB = 0xffc4bbe4, ACCENT = 0xffffd86b;

void blend(uint32_t& d, uint32_t c, float cover)
{
	float a = (c >> 24) / 255.f * cover;
	if (a <= 0) return;
	auto mix = [&](int s) { float o = (d >> s & 255), n = (c >> s & 255); return (uint32_t)(o + (n - o) * a + .5f) << s; };
	d = 0xff000000u | mix(16) | mix(8) | mix(0);
}

// how much of the pixel at (x, y) is inside a rounded rectangle
float inside(float x, float y, float rx, float ry, float w, float h, float r)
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

std::vector<uint32_t> points(const std::string& s)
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

// the middle of a picture cut to w:h, averaged down to at most w x h (a photo sampled pixel by pixel flickers)
Picture fit(const Picture& p, int w, int h)
{
	Picture out;
	if (p.empty()) return out;
	int cw = std::min(p.w, std::max(1, (int)((long long)p.h * w / h))), ch = std::min(p.h, std::max(1, (int)((long long)p.w * h / w)));
	int ox = (p.w - cw) / 2, oy = (p.h - ch) / 2;
	out.w = std::min(w, cw); out.h = std::min(h, ch);
	out.px.resize((size_t)out.w * out.h);
	for (int y = 0; y < out.h; y++)
		for (int x = 0; x < out.w; x++)
		{
			int x0 = ox + (long long)x * cw / out.w, x1 = ox + (long long)(x + 1) * cw / out.w;
			int y0 = oy + (long long)y * ch / out.h, y1 = oy + (long long)(y + 1) * ch / out.h;
			unsigned long long a = 0, r = 0, g = 0, b = 0, n = 0;
			for (int v = y0; v < y1; v++)
				for (int u = x0; u < x1; u++, n++)
				{
					uint32_t q = p.px[(size_t)v * p.w + u], qa = q >> 24;
					a += qa; r += (q >> 16 & 255) * qa; g += (q >> 8 & 255) * qa; b += (q & 255) * qa;
				}
			out.px[(size_t)y * out.w + x] = a ? (uint32_t)(a / n) << 24 | (uint32_t)(r / a) << 16 | (uint32_t)(g / a) << 8 | (uint32_t)(b / a) : 0;
		}
	return out;
}

Picture image(const std::string& path)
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

}

void customArt(const std::string& dir, const std::string& game, Item& item)
{
	size_t slash = game.rfind('/');
	std::string name = slash == std::string::npos ? game : game.substr(slash + 1);
	name = name.substr(0, name.rfind('.'));
	for (const char* ext : {".png", ".jpg"})
	{
		Picture p = fit(image(dir + "/icons/" + name + ext), 192, 192);
		if (!p.empty()) { item.icon = std::move(p); break; }
	}
	for (const char* ext : {".png", ".jpg"})
	{
		Picture p = fit(image(dir + "/pictures/" + name + ext), 640, 480);
		if (!p.empty()) { item.backdrop = std::move(p); break; }
	}
}

struct Home::Art
{
	Picture topBg, bottomBg;
	FT_Library ft = nullptr;
	FT_Face bold = nullptr, heavy = nullptr;

	void background(Canvas& c, const Picture& p)
	{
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

Home::Home(const std::string& assets) : art(new Art)
{
	art->topBg = image(assets + "/top.jpg");
	art->bottomBg = image(assets + "/bottom.jpg");
	if (!FT_Init_FreeType(&art->ft))
	{
		if (FT_New_Face(art->ft, (assets + "/fonts/Manrope-Bold.ttf").c_str(), 0, &art->bold)) art->bold = nullptr;
		if (FT_New_Face(art->ft, (assets + "/fonts/Manrope-ExtraBold.ttf").c_str(), 0, &art->heavy)) art->heavy = nullptr;
	}
}

Home::~Home()
{
	if (art->ft) FT_Done_FreeType(art->ft);
}

void Home::setItems(std::vector<Item> items)
{
	std::string was = sel < (int)list.size() ? list[sel].key : "";
	std::vector<std::string> order = saved;
	if (!list.empty()) { order.clear(); for (auto& i : list) order.push_back(i.key); }
	std::vector<Item> out;
	for (auto& k : order)
		for (auto& i : items)
			if (!i.key.empty() && i.key == k) { out.push_back(std::move(i)); i.key.clear(); break; }
	for (auto& i : items) if (!i.key.empty()) out.push_back(std::move(i));
	list = std::move(out);
	carry = down = false;
	sel = 0;
	for (size_t i = 0; i < list.size(); i++) if (list[i].key == was) sel = (int)i;
	show(sel);
}

void Home::load(const std::string& file)
{
	std::ifstream f(file);
	std::string line;
	saved.clear();
	while (std::getline(f, line))
	{
		if (line.rfind("rows=", 0) == 0) nrows = std::max(2, std::min(4, atoi(line.c_str() + 5)));
		else if (!line.empty()) saved.push_back(line);
	}
}

bool Home::save(const std::string& file) const
{
	// written beside it and renamed: a card pulled out mid-write leaves the old order whole
	std::string tmp = file + ".new";
	{
		std::ofstream f(tmp);
		f << "rows=" << nrows << "\n";
		for (auto& i : list) f << i.key << "\n";
		f.flush();
		if (!f) return false;
	}
	return std::rename(tmp.c_str(), file.c_str()) == 0;
}

// the grid: columns filled downwards, scrolling sideways
float Home::cell() const { return nrows == 2 ? 164.f : nrows == 3 ? 122.f : 94.f; }
float Home::top() const { return (H - 48 - nrows * cell()) / 2 + 4; }
float Home::maxScroll() const { int cols = ((int)list.size() + nrows - 1) / nrows; return std::max(0.f, cols * cell() + 30 - W); }
void Home::tileAt(int i, float& x, float& y) const
{
	x = 15 + (i / nrows) * cell() - scroll;
	y = top() + (i % nrows) * cell();
}

int Home::hit(float x, float y) const
{
	for (int i = 0; i < (int)list.size(); i++)
	{
		float tx, ty;
		tileAt(i, tx, ty);
		if (x >= tx && x < tx + cell() && y >= ty && y < ty + cell()) return i;
	}
	return -1;
}

void Home::show(int i)
{
	float left = 15 + (i / nrows) * cell();
	if (left - scroll < 15) scroll = left - 15;
	if (left + cell() - scroll > W - 15) scroll = left + cell() - W + 15;
	scroll = std::max(0.f, std::min(scroll, maxScroll()));
}

void Home::moveTo(int i)
{
	i = std::max(0, std::min(i, (int)list.size() - 1));
	if (i == sel) return;
	Item it = std::move(list[sel]);
	list.erase(list.begin() + sel);
	list.insert(list.begin() + i, std::move(it));
	sel = i;
}

Action Home::open()
{
	if (list.empty()) return {};
	return {list[sel].folder ? Action::OpenFolder : Action::Launch, list[sel].key};
}

Action Home::key(Key k)
{
	if (list.empty()) return {};
	if (k == Key::L || k == Key::R)
	{
		int n = std::max(2, std::min(4, nrows + (k == Key::L ? -1 : 1)));
		if (n == nrows) return {};
		nrows = n;
		scroll = std::min(scroll, maxScroll());
		show(sel);
		return {Action::Changed, ""};
	}
	int step = k == Key::Up ? -1 : k == Key::Down ? 1 : k == Key::Left ? -nrows : k == Key::Right ? nrows : 0;
	if (step)
	{
		// up and down stay in their column
		if ((k == Key::Up && sel % nrows == 0) || (k == Key::Down && sel % nrows == nrows - 1)) return {};
		int to = sel + step, n = (int)list.size();
		if (to >= n && k == Key::Right && sel / nrows < (n - 1) / nrows) to = n - 1;
		if (to < 0 || to >= n) return {};
		if (carry) moveTo(to); else sel = to;
		show(sel);
		return {};
	}
	if (carry)
	{
		if (k == Key::B) { moveTo(from); carry = false; show(sel); return {}; }
		if (k == Key::A || k == Key::Y) { carry = false; return {Action::Changed, ""}; }
		return {};
	}
	if (k == Key::Y) { carry = true; from = sel; return {}; }
	if (k == Key::A) return open();
	return {};
}

Action Home::touchDown(float x, float y, double now)
{
	down = true; dragged = false;
	downX = lastX = fingerX = x; downY = fingerY = y; downAt = now;
	downTile = hit(x, y);
	return {};
}

void Home::tick(double now)
{
	if (down && !dragged && !carry && downTile >= 0 && now - downAt >= .45) { sel = downTile; from = sel; carry = true; }
}

Action Home::touchMove(float x, float y, double now)
{
	if (!down) return {};
	tick(now);
	fingerX = x; fingerY = y;
	if (std::fabs(x - downX) > 12 || std::fabs(y - downY) > 12) dragged = true;
	if (carry)
	{
		// near an edge the grid slides on, and the tile goes where the finger is
		if (x < 40) scroll = std::max(0.f, scroll - 12);
		if (x > W - 40) scroll = std::min(maxScroll(), scroll + 12);
		int to = hit(x, y);
		if (to >= 0) moveTo(to);
	}
	else if (dragged) scroll = std::max(0.f, std::min(maxScroll(), scroll - (x - lastX)));
	lastX = x;
	return {};
}

Action Home::touchUp(float x, float y, double now)
{
	if (!down) return {};
	tick(now);
	down = false;
	if (carry) { carry = false; return {Action::Changed, ""}; }
	int i = hit(x, y);
	if (dragged || i < 0 || i != downTile) return {};
	// the first tap chooses, the next one starts it
	if (i != sel) { sel = i; show(sel); return {}; }
	return open();
}

void Home::drawTop(Canvas& c, const Status& s)
{
	Pen p(c);
	const Item* mine = !list.empty() && !list[sel].backdrop.empty() ? &list[sel] : nullptr;
	art->background(c, mine ? mine->backdrop : art->topBg);
	// darkened above and below, so the words can be read on any picture
	if (mine)
		for (int y = 0; y < c.h; y++)
		{
			float v = y * H / c.h, dark = v < 70 ? 1 - v / 70 : v > 250 ? std::min(1.f, (v - 250) / 90) : 0;
			if (dark > 0)
				for (int x = 0; x < c.w; x++) blend(c.px[(size_t)y * c.w + x], 0xc00b0818, dark);
		}
	art->text(c, art->bold, s.date, 22, 14, 20, SUB);
	art->text(c, art->heavy, s.clock, W / 2, 12, 24, INK, 1);
	if (s.battery >= 0) art->text(c, art->bold, (s.charging ? "+ " : "") + std::to_string(s.battery) + "%", W - 22, 14, 20, SUB, 2);
	auto banner = [&]
	{
		if (s.notice.empty()) return;
		p.box(40, 420, W - 80, 44, 16, 0xf0f3efff);
		art->text(c, art->heavy, s.notice, W / 2, 428, 20, 0xff120c28, 1, W - 120);
	};
	banner();
	if (list.empty())
	{
		art->text(c, art->heavy, "No games yet", W / 2, 200, 34, INK, 1);
		art->text(c, art->bold, "Put .nds and 3DS files in the roms folder", W / 2, 252, 20, SUB, 1);
		return;
	}
	const Item& it = list[sel];
	const float size = 192, x = (W - size) / 2, y = 80;
	if (mine) {}	// your picture has the screen to itself
	else if (it.folder)
	{
		p.box(x, y, size, size, 36, 0x22ffffff);
		p.box(x + 40, y + 58, 52, 30, 8, INK);
		p.box(x + 40, y + 70, 112, 68, 10, INK);
	}
	else if (!it.icon.empty()) p.picture(it.icon, x, y, size, 36);
	else
	{
		p.box(x, y, size, size, 36, 0x30ffffff);
		art->text(c, art->heavy, it.system, W / 2, y + 66, 46, INK, 1);
	}
	art->text(c, art->heavy, it.title, W / 2, 300, 36, INK, 1, W - 60);
	if (it.folder) { art->text(c, art->bold, "Other games, apps and settings", W / 2, 360, 20, SUB, 1); return; }
	std::string played = "not played yet";
	if (it.seconds >= 3600) played = "played " + std::to_string(it.seconds / 3600) + " h " + std::to_string(it.seconds / 60 % 60) + " min";
	else if (it.seconds >= 60) played = "played " + std::to_string(it.seconds / 60) + " min";
	art->text(c, art->bold, it.system + "   " + played, W / 2, 360, 20, SUB, 1);
}

void Home::drawBottom(Canvas& c)
{
	Pen p(c);
	art->background(c, art->bottomBg);
	float size = cell() - 14, r = size * .18f;
	auto tile = [&](int i, float x, float y, bool chosen)
	{
		const Item& it = list[i];
		p.box(x, y, size, size, r, chosen ? 0x44ffd86b : 0x1cffffff, chosen ? 4 : 2, chosen ? ACCENT : 0x26ffffff);
		float in = size * .09f, a = size - 2 * in;
		if (it.folder)
		{
			p.box(x + size * .2f, y + size * .3f, size * .27f, size * .16f, 4, INK);
			p.box(x + size * .2f, y + size * .37f, size * .6f, size * .34f, 5, INK);
		}
		else if (!it.icon.empty()) p.picture(it.icon, x + in, y + in, a, r * .7f);
		else
		{
			p.box(x + in, y + in, a, a, r * .7f, 0x30ffffff);
			art->text(c, art->heavy, it.title.substr(0, it.title.empty() ? 0 : 1 + ((it.title[0] & 0xc0) == 0xc0)), x + size / 2, y + size * .22f, size * .4f, INK, 1);
		}
	};
	for (int i = 0; i < (int)list.size(); i++)
	{
		float x, y;
		tileAt(i, x, y);
		if (x + cell() < 0 || x > W) continue;
		if (carry && i == sel) { p.box(x + 7, y + 7, size, size, r, 0x14ffffff, 2, 0x66ffd86b); continue; }
		tile(i, x + 7, y + 7, i == sel);
	}
	if (carry && sel < (int)list.size())
	{
		// the tile in hand: under the finger, or lifted a little with the buttons
		float x, y;
		tileAt(sel, x, y);
		if (down) tile(sel, fingerX - size / 2, fingerY - size / 2, true);
		else tile(sel, x + 1, y - 3, true);
	}
	if (maxScroll() > 0)
	{
		float len = std::max(40.f, 260 * W / (maxScroll() + W));
		p.box(190, H - 40, 260, 7, 4, 0x30ffffff);
		p.box(190 + (260 - len) * scroll / maxScroll(), H - 40, len, 7, 4, ACCENT);
	}
	art->text(c, art->bold, carry ? "Arrows move     A drop     B back" : "Y move     L / R size     A play", W / 2, H - 26, 15, SUB, 1);
}

}
