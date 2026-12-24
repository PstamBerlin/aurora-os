#include "home.h"
#include <cstdio>
#include <fstream>
#include "draw.h"

namespace aurora {
namespace {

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

}

namespace {

// Settings' sign: three sliders
void sliders(Pen& p, float x, float y, float size)
{
	const float at[3] = {.62f, .35f, .52f};
	for (int i = 0; i < 3; i++)
	{
		float ly = y + size * (.3f + .2f * i);
		p.box(x + size * .2f, ly - size * .025f, size * .6f, size * .05f, size * .025f, INK);
		p.box(x + size * at[i] - size * .07f, ly - size * .07f, size * .14f, size * .14f, size * .07f, ACCENT);
	}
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

void boxArt(const std::string& game, Item& item)
{
	const size_t slash = game.rfind('/');
	if (!item.icon.empty() || slash == std::string::npos) return;
	std::string name = game.substr(slash + 1);
	name = name.substr(0, name.rfind('.'));
	for (const char* ext : {".png", ".jpg"})
	{
		Picture p = fit(image(game.substr(0, slash) + "/media/box/" + name + ext), 192, 192);
		if (!p.empty()) { item.icon = std::move(p); return; }
	}
}

Home::Home(const std::string& assets) : art(new Art(assets)) {}

Home::~Home() = default;

static const int ROWS_SHOWN = 6;	// what fits on the card; more folders scroll

// the first row in view, keeping the chosen one on the card
static int firstRow(int chosen) { return std::max(0, chosen - ROWS_SHOWN + 1); }

static bool isFolder(const std::string& key) { return key.rfind("dir:", 0) == 0; }

static Item folderTile(const std::string& name)
{
	Item it;
	it.key = "dir:" + name;
	it.title = name;
	it.folder = true;
	return it;
}

const std::vector<Item>& Home::contents(const std::string& name) const
{
	static const std::vector<Item> none;
	if (name == inside) return list;
	auto it = dirs.find(name);
	return it == dirs.end() ? none : it->second;
}

std::vector<std::string> Home::layout() const
{
	std::vector<std::string> out;
	for (auto& i : inside.empty() ? list : outer)
	{
		out.push_back(i.key);
		if (isFolder(i.key))
			for (auto& g : contents(i.key.substr(4))) out.push_back("\t" + g.key);
	}
	return out;
}

void Home::setItems(std::vector<Item> items)
{
	const std::string was = sel < (int)list.size() ? list[sel].key : "", open = inside;
	if (!list.empty()) saved = layout();
	std::vector<Item> root;
	std::map<std::string, std::vector<Item>> in;
	std::string dir;
	for (auto& line : saved)
	{
		if (isFolder(line))
		{
			dir = line.substr(4);
			if (!in.count(dir)) { in[dir]; root.push_back(folderTile(dir)); }
			continue;
		}
		const bool child = !line.empty() && line[0] == '\t';
		if (!child) dir.clear();
		const std::string k = child ? line.substr(1) : line;
		for (auto& i : items)
			if (!i.key.empty() && i.key == k)
			{
				(child && !dir.empty() ? in[dir] : root).push_back(std::move(i));
				i.key.clear();
				break;
			}
	}
	// new ones: on the home screen, or into the folder they name (another console's games)
	for (auto& i : items)
	{
		if (i.key.empty()) continue;
		if (i.group.empty()) { root.push_back(std::move(i)); continue; }
		if (!in.count(i.group)) { in[i.group]; root.push_back(folderTile(i.group)); }
		in[i.group].push_back(std::move(i));
	}
	// a folder whose games are all gone goes too
	for (size_t i = root.size(); i-- > 0;)
		if (isFolder(root[i].key) && in[root[i].title].empty()) { in.erase(root[i].title); root.erase(root.begin() + i); }
	list = std::move(root);
	dirs = std::move(in);
	outer.clear();
	inside.clear();
	carry = down = false;
	ask = hover = -1;
	scroll = 0;
	if (!open.empty() && dirs.count(open)) enter(open);
	sel = 0;
	for (size_t i = 0; i < list.size(); i++) if (list[i].key == was) sel = (int)i;
	show(sel);
}

void Home::enter(const std::string& name)
{
	outer = std::move(list);
	list = std::move(dirs[name]);
	dirs.erase(name);
	inside = name;
	sel = 0;
	scroll = 0;
}

void Home::leave()
{
	if (inside.empty()) return;
	const std::string name = inside;
	inside.clear();
	const bool empty = list.empty();
	if (!empty) dirs[name] = std::move(list);
	list = std::move(outer);
	outer.clear();
	sel = 0;
	for (size_t i = 0; i < list.size(); i++)
		if (list[i].key == "dir:" + name)
		{
			sel = (int)i;
			if (empty) list.erase(list.begin() + i);
			break;
		}
	sel = std::max(0, std::min(sel, (int)list.size() - 1));
	scroll = 0;
	show(sel);
}

// the card that puts the chosen game somewhere else
void Home::offer()
{
	if (list.empty() || list[sel].system.empty()) return;	// games only
	choices.clear();
	if (!inside.empty()) choices.push_back("");
	for (auto& i : inside.empty() ? list : outer)
		if (isFolder(i.key) && i.title != inside) choices.push_back(i.title);
	if (inside.empty()) choices.push_back("+");
	ask = 0;
}

// where: a folder's name, "" for the home screen, "+" for a new folder
Action Home::putInto(std::string where)
{
	const bool fresh = where == "+";
	if (fresh)
		for (int n = 1; ; n++)
		{
			where = "Folder " + std::to_string(n);
			if (!dirs.count(where)) break;
		}
	Item game = std::move(list[sel]);
	list.erase(list.begin() + sel);
	if (where.empty()) outer.push_back(std::move(game));
	else
	{
		// the new folder's tile takes the game's place
		if (fresh) list.insert(list.begin() + sel, folderTile(where));
		dirs[where].push_back(std::move(game));
	}
	carry = false;
	hover = ask = -1;
	sel = std::max(0, std::min(sel, (int)list.size() - 1));
	if (list.empty()) leave();
	else { scroll = std::min(scroll, maxScroll()); show(sel); }
	return {Action::Changed, ""};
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
		for (auto& line : layout()) f << line << "\n";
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
	if (isFolder(list[sel].key))
	{
		enter(list[sel].title);
		return {};
	}
	return {list[sel].folder ? Action::OpenFolder : Action::Launch, list[sel].key};
}

Action Home::key(Key k)
{
	if (list.empty()) return {};
	if (ask >= 0)
	{
		// round the ends: up from the first row is the new folder
		if (k == Key::Up) ask = (ask + (int)choices.size() - 1) % (int)choices.size();
		else if (k == Key::Down) ask = (ask + 1) % (int)choices.size();
		else if (k == Key::A) return putInto(choices[ask]);
		else if (k == Key::B || k == Key::X) ask = -1;
		return {};
	}
	if (k == Key::X) { carry = false; offer(); return {}; }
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
	if (k == Key::B) leave();
	return {};
}

Action Home::touchDown(float x, float y, double now)
{
	down = true; dragged = false; hover = -1;
	downX = lastX = fingerX = x; downY = fingerY = y; downAt = now;
	downTile = ask >= 0 ? -1 : hit(x, y);
	return {};
}

void Home::tick(double now)
{
	if (down && !dragged && !carry && ask < 0 && downTile >= 0 && now - downAt >= .45) { sel = downTile; from = sel; carry = true; }
}

Action Home::touchMove(float x, float y, double now)
{
	if (!down) return {};
	tick(now);
	fingerX = x; fingerY = y;
	if (std::fabs(x - downX) > 12 || std::fabs(y - downY) > 12) dragged = true;
	if (ask >= 0)
	{
		for (; fingerY - downY <= -50; downY -= 50) ask = std::min((int)choices.size() - 1, ask + 1);
		for (; fingerY - downY >= 50; downY += 50) ask = std::max(0, ask - 1);
		return {};
	}
	if (carry)
	{
		// near an edge the grid slides on, and the tile goes where the finger is
		if (x < 40) scroll = std::max(0.f, scroll - 12);
		if (x > W - 40) scroll = std::min(maxScroll(), scroll + 12);
		int to = hit(x, y);
		// a game held over a folder goes into it when let go, the folder stays where it is
		hover = to >= 0 && isFolder(list[to].key) && !list[sel].system.empty() ? to : -1;
		if (to >= 0 && hover < 0) moveTo(to);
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
	if (ask >= 0)
	{
		// a tap on a row does it, one anywhere else puts the card away
		if (dragged) return {};
		const int first = firstRow(ask);
		for (int i = first; i < (int)choices.size() && i < first + ROWS_SHOWN; i++)
			if (x >= 120 && x < 520 && y >= 60 + (i - first) * 62 && y < 112 + (i - first) * 62) return putInto(choices[i]);
		ask = -1;
		return {};
	}
	if (carry)
	{
		if (hover >= 0) return putInto(list[hover].title);
		carry = false;
		return {Action::Changed, ""};
	}
	if (!inside.empty() && !dragged && x < 110 && y > H - 40) { leave(); return {}; }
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
	else if (it.key == "@settings")
	{
		p.box(x, y, size, size, 36, 0x22ffffff);
		sliders(p, x, y, size);
	}
	else if (isFolder(it.key))
	{
		p.box(x, y, size, size, 36, 0x22ffffff);
		const std::vector<Item>& g = contents(it.title);
		for (int i = 0; i < 4 && i < (int)g.size(); i++)
		{
			const float mx = x + 18 + (i % 2) * 82, my = y + 18 + (i / 2) * 82;
			if (!g[i].icon.empty()) p.picture(g[i].icon, mx, my, 74, 14);
			else p.box(mx, my, 74, 74, 14, 0x40ffffff);
		}
	}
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
		art->text(c, art->heavy, it.system, W / 2, y + 66, 46, INK, 1, size - 20);
	}
	art->text(c, art->heavy, it.title, W / 2, 300, 36, INK, 1, W - 60);
	if (it.key == "@settings") { art->text(c, art->bold, "Brightness, sound, Wi-Fi and more", W / 2, 360, 20, SUB, 1); return; }
	if (isFolder(it.key))
	{
		const size_t n = contents(it.title).size();
		art->text(c, art->bold, std::to_string(n) + (n == 1 ? " game" : " games"), W / 2, 360, 20, SUB, 1);
		return;
	}
	if (it.folder && it.key != "@files") { art->text(c, art->bold, "Other games, apps and settings", W / 2, 360, 20, SUB, 1); return; }
	if (it.key == "@files") { art->text(c, art->bold, "Copy, move and delete what is on your card", W / 2, 360, 20, SUB, 1); return; }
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
		if (it.key == "@settings") sliders(p, x, y, size);
		else if (isFolder(it.key))
		{
			const std::vector<Item>& g = contents(it.title);
			const float m = size * .36f;
			for (int k = 0; k < 4 && k < (int)g.size(); k++)
			{
				const float mx = x + size * .11f + (k % 2) * (m + size * .06f), my = y + size * .11f + (k / 2) * (m + size * .06f);
				if (!g[k].icon.empty()) p.picture(g[k].icon, mx, my, m, m * .18f);
				else p.box(mx, my, m, m, m * .18f, 0x40ffffff);
			}
		}
		else if (it.folder)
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
		tile(i, x + 7, y + 7, i == sel || (carry && i == hover));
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
	art->text(c, art->bold, carry ? "Arrows move     A drop     X folder" : "Y move     X folder     L / R size     A open", W / 2, H - 26, 15, SUB, 1);
	if (!inside.empty())
	{
		art->text(c, art->heavy, inside, W / 2, 6, 18, INK, 1);
		p.box(10, H - 36, 96, 30, 15, 0x30ffffff);
		art->text(c, art->bold, "B back", 58, H - 30, 15, INK, 1);
	}
	if (ask < 0) return;
	p.box(0, 0, W, H, 0, 0xfa120c28);
	p.box(0, H - 40, W, 40, 0, 0xff120c28);	// (the grid's own hint does not show through)
	art->text(c, art->heavy, "Put " + list[sel].title + " into", W / 2, 20, 22, INK, 1, W - 60);
	const int first = firstRow(ask);
	for (int i = first; i < (int)choices.size() && i < first + ROWS_SHOWN; i++)
	{
		const float y = 60 + (i - first) * 62.f;
		p.box(120, y, 400, 52, 18, i == ask ? 0x44ffd86b : 0x1cffffff, i == ask ? 4 : 2, i == ask ? ACCENT : 0x26ffffff);
		art->text(c, art->heavy, choices[i] == "+" ? "New folder" : choices[i].empty() ? "Home screen" : choices[i], W / 2, y + 12, 22, INK, 1, 370);
	}
	art->text(c, art->bold, "A choose     B back", W / 2, H - 26, 15, SUB, 1);
}

}
