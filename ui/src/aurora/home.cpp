#include "home.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <thread>
#include "banner.h"
#include "draw.h"
#include "sticker.h"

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

// The game's own scene, read from the card and painted beside the menu, so that neither ever waits for the other. One
// thing is done at a time: the menu asks (busy), looks now and then whether it is there (done), and takes it
struct Fetch
{
	std::string key;		// whose banner it is; another one than `has` is read first
	double at = 0;			// this moment of it
	int w = 0, h = 0;
	bool busy = false;
	std::atomic<bool> done{false};
	std::shared_ptr<Sprite> fresh, shown;	// just painted (nothing: the game has no banner); on the top screen

	void ask(const std::string& game, double seconds)
	{
		key = game; at = seconds; done = false; busy = true;
		if (!work.joinable()) work = std::thread([this] { run(); });
		std::lock_guard<std::mutex> l(lock);
		asked = true;
		wake.notify_one();
	}
	bool take()	// true: what was asked for is there, in `fresh`
	{
		if (!busy || !done) return false;
		busy = false;
		return true;
	}
	void forget() { shown.reset(); if (!busy) { has.clear(); banner = Banner(); fresh.reset(); } }
	~Fetch()
	{
		{ std::lock_guard<std::mutex> l(lock); ends = true; wake.notify_one(); }
		if (work.joinable()) work.join();
	}

private:
	std::thread work;
	std::mutex lock;
	std::condition_variable wake;
	bool asked = false, ends = false;
	// (the thread's own while busy)
	std::string has;
	Banner banner;
	float detail = 1;
	int late = 0;

	Sprite paint(double& took)
	{
		const auto from = std::chrono::steady_clock::now();
		Sprite s = paintBanner(banner, w, h, at, detail, HANDS);
		took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
		return s;
	}
	void run()
	{
		for (;;)
		{
			{
				std::unique_lock<std::mutex> l(lock);
				wake.wait(l, [this] { return asked || ends; });
				if (ends) return;
				asked = false;
			}
			double took = 0;
			if (has != key)
			{
				banner = readBanner(key); has = key;
				// a small picture first, to see how fast this one goes here: as fine as time allows from the beginning
				detail = .5f; late = 0;
				if (!banner.empty()) { paint(took); detail = detailFor(took * 4); }
			}
			fresh.reset(banner.empty() ? nullptr : new Sprite(paint(took)));
			// (a moment with more in it, or something else going on: only when it lasts it gets coarser)
			late = took > SLOW ? late + 1 : 0;
			if (late > 8 && detail > .5f) { detail = std::max(.5f, detail * .8f); late = 0; }
			done = true;
		}
	}
	static constexpr int HANDS = 2;			// threads for one picture (the consoles have four cores)
	static constexpr double GOAL = 20, SLOW = 30;	// milliseconds for one picture
	static float detailFor(double whole)	// whole: what a picture in full takes
	{
		const float d = (float)std::sqrt(GOAL / std::max(.01, whole));
		return d > .9f ? 1 : std::max(.5f, d);
	}
};

Home::Home(const std::string& assets) : art(new Art(assets)), fetch(new Fetch), hand(new Hand) {}

Home::~Home() = default;

namespace {

const int ROWS_SHOWN = 6;	// what fits on the card; more folders scroll

// the first row in view, keeping the chosen one on the card
int firstRow(int chosen) { return std::max(0, chosen - ROWS_SHOWN + 1); }

bool isFolder(const std::string& key) { return key.rfind("dir:", 0) == 0; }

bool isSticker(const std::string& key) { return key.compare(0, 2, "s:") == 0; }

const char* const GAP = "-";	// an empty place, in the saved layout

Item folderTile(const std::string& name)
{
	Item it;
	it.key = "dir:" + name;
	it.title = name;
	it.folder = true;
	return it;
}

const float BAR = 58;		// the small buttons' height
const float HOME_W = 98, SIZE_X = 536, TOOL_W = 67;
const float ROUND_Y = 372, ROUND_STEP = 92;	// the round buttons under the one row

// for 1 to 4 rows: a tile, between two under and beside each other, the room above and below, the left edge, and how
// many columns are whole
struct Grid { float size, under, above, below, beside, left; int whole; };
// (the first: the one row of big covers)
const Grid GRID[5] = {{212, 26, 32, 178, 18, 30, 2}, {196, 26, 118, 20, 26, 32, 2}, {140, 24, 82, 16, 28, 32, 3}, {118, 20, 0, 4, 34, 32, 4}, {86, 16, 0, 4, 15, 24.5f, 6}};

}

const std::vector<Item>& Home::contents(const std::string& name) const
{
	static const std::vector<Item> none;
	if (name == inside) return list;
	auto it = dirs.find(name);
	return it == dirs.end() ? none : it->second;
}

const Item* Home::chosen() const
{
	if (sel < 0) return wide() ? &last : nullptr;
	return sel < (int)list.size() && !list[sel].key.empty() ? &list[sel] : nullptr;
}

std::vector<std::string> Home::layout() const
{
	std::vector<std::string> out;
	auto folder = [&](const std::string& name)
	{
		out.push_back("dir:" + name);
		for (auto& g : contents(name)) out.push_back("\t" + (g.key.empty() ? std::string(GAP) : g.key));
	};
	for (auto& i : inside.empty() ? list : outer)
	{
		if (isFolder(i.key)) folder(i.key.substr(4));
		else out.push_back(i.key.empty() ? GAP : i.widget ? i.key + "=" + std::to_string(i.size) : i.key);
	}
	for (auto& name : away) if (!contents(name).empty()) folder(name);
	return out;
}

// no empty places after the last tile
void Home::trim() { while (!list.empty() && list.back().key.empty()) list.pop_back(); }

void Home::setItems(std::vector<Item> items)
{
	if (hand->on) putBack();
	aimed = 0;
	const Item* now = chosen();
	const bool wasWide = sel < 0;
	const std::string was = now ? now->key : "", open = inside;
	if (!list.empty()) saved = layout();
	away.clear();
	for (auto& i : items) if (i.away) away.insert(i.group);
	kinds.clear();
	for (auto& i : items) if (i.widget) kinds.push_back(i);
	pick = -1;
	for (const Stuck& s : stickers) if (s.on.empty()) items.push_back(stickerTile(s));
	std::vector<Item> root;
	std::map<std::string, std::vector<Item>> in;
	std::string dir;
	for (auto& line : saved)
	{
		if (isFolder(line))
		{
			dir = line.substr(4);
			if (!in.count(dir)) { in[dir]; if (!away.count(dir)) root.push_back(folderTile(dir)); }
			continue;
		}
		const bool child = !line.empty() && line[0] == '\t';
		if (!child) dir.clear();
		const std::string k = child ? line.substr(1) : line;
		std::vector<Item>& to = child && !dir.empty() ? in[dir] : root;
		if (k == GAP) { to.push_back(Item()); continue; }
		for (auto& i : items)
			if (!i.key.empty() && (i.key == k || (i.widget && k.compare(0, i.key.size() + 1, i.key + "=") == 0)))
			{
				if (i.widget && k.size() > i.key.size()) i.size = std::max(0, std::min(2, atoi(k.c_str() + i.key.size() + 1)));
				for (Item& w : kinds) if (w.key == i.key) w.size = i.size;
				to.push_back(std::move(i));
				i.key.clear();
				break;
			}
	}
	auto tidy = [](std::vector<Item>& v) { while (!v.empty() && v.back().key.empty()) v.pop_back(); };
	tidy(root);
	for (auto& d : in) tidy(d.second);
	// new ones: on the home screen, or into the folder they name (another console's games)
	for (auto& i : items)
	{
		if (i.key.empty() || i.widget) continue;
		if (i.group.empty()) { root.push_back(std::move(i)); continue; }
		if (!in.count(i.group)) { in[i.group]; if (!i.away) root.push_back(folderTile(i.group)); }
		in[i.group].push_back(std::move(i));
	}
	// a folder whose games are all gone goes too
	for (size_t i = root.size(); i-- > 0;)
		if (isFolder(root[i].key) && in[root[i].title].empty()) root.erase(root.begin() + i);
	for (auto d = in.begin(); d != in.end();) d = d->second.empty() ? in.erase(d) : std::next(d);
	list = std::move(root);
	dirs = std::move(in);
	outer.clear();
	inside.clear();
	carry = down = false;
	ask = hover = -1;
	tiles.clear();
	glide.clear();
	modelFor.clear();
	skyFor.clear();
	if (!last.key.empty()) setLast(last.key, lastWhen);
	const int keep = rootSel;
	if (!open.empty() && dirs.count(open)) enter(open);
	rootSel = keep;
	sel = wasWide && wide() ? -1 : 0;
	if (!wasWide) for (size_t i = 0; i < list.size(); i++) if (!was.empty() && list[i].key == was) sel = (int)i;
	show(sel);
	scroll = goal;
}

void Home::setLast(const std::string& key, const std::string& when)
{
	const bool had = wide(), first = last.key.empty() && sel == 0;
	Item found;
	auto look = [&](const std::vector<Item>& v) { for (auto& i : v) if (!key.empty() && i.key == key) found = i; };
	look(list);
	look(outer);
	for (auto& d : dirs) look(d.second);
	last = std::move(found);
	lastWhen = when;
	tiles.erase("@wide");
	if (!wide() && had && sel < 0) sel = 0;
	if (first && wide()) sel = -1;	// (it is in front: where you start)
	if (first && line && !last.key.empty() && inside.empty()) choose(last.key);
}

void Home::setTools(const std::vector<std::pair<std::string, std::string>>& t) { tools = t; lowFor.clear(); onTool = -1; }

void Home::setLine(bool on)
{
	if (on == line) return;
	if (carry) drop();
	const Item* now = chosen();
	const std::string was = now ? now->key : "";
	line = on;
	if (on) { gridRows = nrows; nrows = 1; } else nrows = gridRows;
	onTool = -1;
	tiles.clear(); glide.clear(); lowFor.clear();
	// (the wide tile is only in the grid: here its game is chosen where it stands)
	if (sel < 0 && !wide()) { sel = 0; if (!was.empty()) reveal(was); }
	goal = 0; hopFor = 0;
	show(sel);
	scroll = goal;
}

void Home::setWallpaper(Picture p, Picture lower)
{
	wall = std::move(p);
	wallLow = std::move(lower);
	wallNo++;
	skyFor.clear(); lowFor.clear(); topFor.clear();
}

void Home::enter(const std::string& name)
{
	rootSel = sel;
	outer = std::move(list);
	list = std::move(dirs[name]);
	dirs.erase(name);
	inside = name;
	glide.clear();
	select(0);
	scroll = goal = 0;
}

bool Home::openFolder(const std::string& name)
{
	if (name == inside) return true;
	leave();
	if (!dirs.count(name)) return false;
	enter(name);
	return true;
}

bool Home::choose(const std::string& key)
{
	for (size_t i = 0; i < list.size(); i++)
		if (list[i].key == key) { select((int)i); return true; }
	return false;
}

void Home::leave()
{
	if (inside.empty()) return;
	const std::string name = inside;
	inside.clear();
	trim();
	const bool empty = list.empty();
	if (!empty) dirs[name] = std::move(list);
	list = std::move(outer);
	outer.clear();
	glide.clear();
	int to = rootSel;
	for (size_t i = 0; i < list.size(); i++)
		if (list[i].key == "dir:" + name)
		{
			to = (int)i;
			if (empty) { list.erase(list.begin() + i); trim(); }
			break;
		}
	select(std::max(wide() ? -1 : 0, std::min(to, (int)list.size() - 1)));
	scroll = goal;
}

// (a tile's edge, as makeTile has it)
static int inner(int side, int small) { return side - 2 * (int)(.085f * small); }

int Home::sizeOf(const std::string& key) const
{
	for (auto& i : inside.empty() ? list : outer) if (i.key == key) return sizeOf(i);
	for (auto& i : kinds) if (i.key == key) return sizeOf(i);
	return 0;
}

void Home::face(const std::string& key, int w, int& fw, int& fh) const
{
	const float s = w / W, size = GRID[shape()].size;
	const int n = sizeOf(key), tw = (int)((n ? size + across() : size) * s + .5f), th = (int)((n == 2 ? size + down_() : size) * s + .5f);
	const int small = (int)(size * s + .5f);	// (all have the edge of the small one)
	fw = inner(tw, small); fh = inner(th, small);
}

Action Home::resize(const std::string& key, int size)
{
	size = std::max(0, std::min(2, size));
	const auto was = places();
	for (auto& i : kinds) if (i.key == key) i.size = size;
	for (auto& i : inside.empty() ? list : outer) if (i.key == key) i.size = size;
	tiles.erase(key);
	slideFrom(was);
	hopFor = 0;
	show(sel);
	return {Action::Changed, ""};
}

bool Home::has(const std::string& key) const
{
	for (auto& i : inside.empty() ? list : outer) if (i.key == key) return true;
	return false;
}

void Home::setFace(const std::string& key, Sprite picture)
{
	faces[key] = std::move(picture);
	tiles.erase(key);
}

void Home::setRow(const std::string& key, Sprite picture)
{
	rowFaces[key] = std::move(picture);
	tiles.erase("@row" + key);
}

void Home::setShow(const std::string& key, Sprite picture)
{
	shows[key] = std::move(picture);
	const Item* it = shown();
	if (it && it->key == key) renewed = true;
}

std::vector<std::string> Home::games() const
{
	std::vector<std::string> out;
	auto from_ = [&](const std::vector<Item>& v) { for (auto& i : v) if (!i.system.empty()) out.push_back(i.key); };
	from_(list);
	from_(outer);
	for (auto& d : dirs) from_(d.second);
	return out;
}

std::vector<const Item*> Home::every() const
{
	std::vector<const Item*> out;
	auto from_ = [&](const std::vector<Item>& v) { for (auto& i : v) if (!i.system.empty()) out.push_back(&i); };
	from_(list);
	from_(outer);
	for (auto& d : dirs) from_(d.second);
	return out;
}

bool Home::reveal(const std::string& key)
{
	leave();
	if (choose(key)) return true;
	for (auto& d : dirs)
		for (auto& i : d.second)
			if (i.key == key) { const std::string name = d.first; return openFolder(name) && choose(key); }
	return false;
}

// The card with every widget there is, those on the home screen ticked
void Home::pickWidgets()
{
	if (kinds.empty()) return;
	if (carry) drop();
	const Item* now = chosen();
	const std::string was = now ? now->key : "";
	leave();
	ask = -1;
	pick = 0;
	for (size_t i = 0; i < kinds.size(); i++) if (kinds[i].key == was) pick = (int)i;
}

// a new one goes in front, where it is seen; an empty place, if there is one, takes up the step the others make
void Home::toggleWidget()
{
	const std::string key = kinds[pick].key;
	const auto was = places();
	size_t at = 0;
	while (at < list.size() && list[at].key != key) at++;
	if (at < list.size())
	{
		list.erase(list.begin() + at);
		if (sel > (int)at || (sel == (int)at && sel >= (int)list.size())) sel--;
		if (sel < 0 && !wide()) sel = 0;
	}
	else
	{
		size_t gap = 0;
		while (gap < list.size() && !list[gap].key.empty()) gap++;
		if (gap < list.size()) list.erase(list.begin() + gap);
		list.insert(list.begin(), kinds[pick]);
		sel = 0;
	}
	trim();
	slideFrom(was);
	show(sel);
}

Action Home::donePicking()
{
	const std::string key = kinds[pick].key;
	pick = -1;
	hopFor = 0;
	choose(key);
	return {Action::Changed, ""};
}

// the card that puts the chosen game somewhere else
void Home::offer()
{
	if (sel < 0 || !chosen() || list[sel].system.empty()) return;	// games only
	choices.clear();
	if (!inside.empty()) choices.push_back("");
	for (auto& i : inside.empty() ? list : outer)
		if (isFolder(i.key) && i.title != inside) choices.push_back(i.title);
	const std::string& own = list[sel].group;
	if (away.count(own) && own != inside) choices.push_back(own);	// (back to its console)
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
		tiles.erase("dir:" + where);
	}
	carry = false;
	hover = ask = -1;
	glide.clear();
	trim();
	if (list.empty()) leave();
	else select(std::max(0, std::min(sel, (int)list.size() - 1)));
	return {Action::Changed, ""};
}

void Home::load(const std::string& file)
{
	std::ifstream f(file);
	std::string line;
	saved.clear();
	while (std::getline(f, line))
	{
		if (line.rfind("rows=", 0) == 0) (this->line ? gridRows : nrows) = std::max(1, std::min(4, atoi(line.c_str() + 5)));
		else if (!line.empty()) saved.push_back(line);
	}
}

bool Home::save(const std::string& file) const
{
	// written beside it and renamed: a card pulled out mid-write leaves the old order whole
	std::string tmp = file + ".new";
	{
		std::ofstream f(tmp);
		f << "rows=" << (line ? gridRows : nrows) << "\n";
		for (auto& line : layout()) f << line << "\n";
		f.flush();
		if (!f) return false;
	}
	return std::rename(tmp.c_str(), file.c_str()) == 0;
}

// The grid. A slot is a place in it, counted down each column; the wide tile has the first slot of two columns, and
// the tiles go round it.
float Home::across() const { return GRID[shape()].size + GRID[shape()].beside; }
float Home::down_() const { return GRID[shape()].size + GRID[shape()].under; }
float Home::top() const
{
	const Grid& g = GRID[shape()];
	return BAR + g.above + (H - BAR - g.above - g.below - nrows * down_() + g.under) / 2;
}
float Home::tileW(int i) const { return GRID[shape()].size + (spanX(i) - 1) * across(); }
float Home::tileH(int i) const { return GRID[shape()].size + (spanY(i) - 1) * down_(); }

// With wide and big tiles among them: each takes the first free place it fits in, so small ones fill what is left
// between. An empty place counts as a small tile, as it does everywhere.
bool Home::lay() const
{
	bool plain = true;
	for (const Item& i : list) if (i.size) { plain = false; break; }
	if (plain) return false;
	std::vector<int> now{ nrows, wide() };
	for (const Item& i : list) now.push_back(sizeOf(i));
	if (now == layFor) return true;
	layFor = std::move(now);
	slots.assign(list.size(), 0);
	owners.clear();
	auto free = [&](int slot) { return slot >= (int)owners.size() || owners[(size_t)slot] == -2; };
	auto take = [&](int slot, int who) { if (slot >= (int)owners.size()) owners.resize((size_t)slot + 1, -2); owners[(size_t)slot] = who; };
	if (wide()) { take(0, -1); take(nrows, -1); }
	int from_ = 0;
	for (int i = 0; i < (int)list.size(); i++)
	{
		const int w = spanX(i), h = spanY(i);
		while (!free(from_)) from_++;
		for (int slot = from_; ; slot++)
		{
			bool fits = slot % nrows + h <= nrows;
			for (int x = 0; x < w && fits; x++) for (int y = 0; y < h; y++) if (!free(slot + x * nrows + y)) fits = false;
			if (!fits) continue;
			for (int x = 0; x < w; x++) for (int y = 0; y < h; y++) take(slot + x * nrows + y, i);
			slots[(size_t)i] = slot;
			break;
		}
	}
	return true;
}

std::map<std::string, std::pair<float, float>> Home::places() const
{
	std::map<std::string, std::pair<float, float>> out;
	if (!live) return out;
	for (int i = 0; i < (int)list.size(); i++)
	{
		if (list[i].key.empty() || (carry && i == sel)) continue;
		float x, y;
		place(slotOf(i), x, y);
		out[list[i].key] = { x + scroll, y };
	}
	return out;
}

// what is somewhere else now glides there from where it was
void Home::slideFrom(const std::map<std::string, std::pair<float, float>>& was)
{
	for (int i = 0; i < (int)list.size(); i++)
	{
		const auto it = was.find(list[i].key);
		if (it == was.end() || (carry && i == sel)) continue;
		float x, y;
		place(slotOf(i), x, y);
		const float dx = it->second.first - x - scroll, dy = it->second.second - y;
		if (dx || dy) { auto& g = glide[list[i].key]; g.first += dx; g.second += dy; }
	}
}

bool Home::corner(float& x, float& y) const
{
	if (sel < 0 || sel >= (int)list.size() || !list[sel].widget || pick >= 0 || ask >= 0) return false;
	place(slotOf(sel), x, y);
	x += tileW(sel) - 3; y += tileH(sel) - 3;
	return true;
}

int Home::slotOf(int i) const
{
	if (i >= 0 && lay())
	{
		if (i < (int)slots.size()) return slots[(size_t)i];
		// (past the last: the free places after each other)
		int left = i - (int)slots.size();
		for (int slot = 0; ; slot++) if ((slot >= (int)owners.size() || owners[(size_t)slot] == -2) && !left--) return slot;
	}
	if (!wide()) return i;
	if (i < 0) return 0;
	const int second = nrows == 1 ? 1 : nrows;
	return i + 1 >= second ? i + 2 : i + 1;
}
int Home::indexAt(int slot) const
{
	if (lay())
	{
		if (slot < (int)owners.size() && owners[(size_t)slot] != -2) return owners[(size_t)slot];
		int before_ = 0;
		for (int k = 0; k < slot; k++) if (k >= (int)owners.size() || owners[(size_t)k] == -2) before_++;
		return (int)list.size() + before_;
	}
	if (!wide()) return slot;
	const int second = nrows == 1 ? 1 : nrows;
	return slot == 0 || slot == second ? -1 : slot > second ? slot - 2 : slot - 1;
}
int Home::columns() const
{
	int used = 0;
	if (lay()) used = ((int)owners.size() + nrows - 1) / nrows;
	else if (!list.empty()) used = slotOf((int)list.size() - 1) / nrows + 1;
	if (wide()) used = std::max(used, 2);
	return std::max(used + (carry ? 1 : hand->on ? 2 : 0),	// (room to put it behind all the others)
		 GRID[shape()].whole);
}
float Home::maxScroll() const { return (columns() - GRID[shape()].whole) * across(); }
void Home::place(int slot, float& x, float& y) const
{
	x = GRID[shape()].left + (slot / nrows) * across() - scroll;
	y = top() + (slot % nrows) * down_();
}
void Home::middle(int i, float& x, float& y) const
{
	place(slotOf(i), x, y);
	x += tileW(i) / 2;
	y += tileH(i) / 2;
}
int Home::hit(float x, float y) const
{
	const Grid& g = GRID[shape()];
	const float u = x + scroll - g.left + g.beside / 2, v = y - top() + g.under / 2;
	if (y < BAR || u < 0 || v < 0 || v >= nrows * down_()) return -1;
	return (int)(u / across()) * nrows + std::min(nrows - 1, (int)(v / down_()));
}
// 0 the home button, 1 and 2 bigger and smaller, 10 and up the others; -1 none
int Home::toolAt(float x, float y) const
{
	if (line)
	{
		if (!inside.empty() && y < 44 && x < 400) return 0;	// (the folder's name: out of it)
		const int i = (int)std::floor((x - W / 2) / ROUND_STEP + tools.size() / 2.f);
		return std::fabs(y - ROUND_Y) < 46 && i >= 0 && i < (int)tools.size() ? 10 + i : -1;
	}
	if (y >= BAR) return -1;
	if (x < HOME_W) return 0;
	if (x >= SIZE_X) return x < (SIZE_X + W) / 2 ? 1 : 2;
	const float left = (HOME_W + SIZE_X - TOOL_W * tools.size()) / 2;
	const int i = x < left ? -1 : (int)((x - left) / TOOL_W);
	return inside.empty() && i >= 0 && i < (int)tools.size() ? 10 + i : -1;
}

void Home::show(int i)
{
	const int col = slotOf(i) / nrows, whole = GRID[shape()].whole;
	if (col * across() < goal) goal = col * across();
	const int end = col + (i < 0 ? 1 : spanX(i)) - 1;
	if ((end - whole + 1) * across() > goal) goal = (end - whole + 1) * across();
	goal = std::max(0.f, std::min(goal, maxScroll()));
	if (!live) scroll = goal;
}

void Home::select(int i)
{
	if (i != sel) { hopFor = 0; restSince = -1; rested = false; }
	sel = i;
	show(i);
}

// the tile in hand changes places with what is at i: the rest of the grid stays as you made it
void Home::moveTo(int i)
{
	if (i < 0 || i == sel) return;
	if (i >= (int)list.size()) list.resize(i + 1);
	const auto was = places();
	std::swap(list[from], list[sel]);
	std::swap(list[from], list[i]);
	sel = i;
	trim();
	if (sel >= (int)list.size()) list.resize(sel + 1);
	slideFrom(was);
}

Action Home::drop()
{
	carry = false;
	hover = -1;
	trim();
	hopFor = 0;
	show(sel);
	return {Action::Changed, ""};
}

Action Home::open()
{
	const Item* it = chosen();
	if (!it) return {};
	if (isSticker(it->key)) { grab(atoi(it->key.c_str() + 2)); return {}; }
	if (isFolder(it->key))
	{
		enter(it->title);
		return {};
	}
	return {it->folder ? Action::OpenFolder : Action::Launch, it->key};
}

Action Home::size(int by)
{
	if (line)	// (one size only: a page on or back)
	{
		onTool = -1;
		int to = sel;
		for (int i = 0, way = by < 0 ? -1 : 1; i < 3; i++) { int k = to + way; while (k >= 0 && k < (int)list.size() && list[k].key.empty()) k += way; if (k < 0 || k >= (int)list.size()) break; to = k; }
		if (!carry && to >= 0) select(to);
		return {};
	}
	const int n = std::max(1, std::min(4, nrows + by));
	if (n == nrows || carry) return {};
	nrows = n;
	tiles.clear();
	glide.clear();
	goal = 0;
	hopFor = 0;
	show(sel);
	scroll = goal;
	return {Action::Changed, ""};
}

Action Home::key(Key k)
{
	if (hand->on)
	{
		const int did = hand->key(k);
		// (at the edge the grid goes on under it)
		if (k == Key::Left && hand->x < 40) goal = std::max(0.f, goal - across() / 3);
		if (k == Key::Right && hand->x > W - 40) goal = std::min(maxScroll(), goal + across() / 3);
		if (!live) scroll = goal;
		return hands(did);
	}
	if (aimed) return aimKey(k);
	if (list.empty() && !wide() && pick < 0 && k != Key::X) return {};
	if (k == Key::X) onTool = -1;
	if (ask >= 0)
	{
		// round the ends: up from the first row is the new folder
		if (k == Key::Up) ask = (ask + (int)choices.size() - 1) % (int)choices.size();
		else if (k == Key::Down) ask = (ask + 1) % (int)choices.size();
		else if (k == Key::A) return putInto(choices[ask]);
		else if (k == Key::B || k == Key::X) ask = -1;
		return {};
	}
	if (pick >= 0)
	{
		const int n = (int)kinds.size();
		if (k == Key::Up) pick = (pick + n - 1) % n;
		else if (k == Key::Down) pick = (pick + 1) % n;
		else if (k == Key::A) { toggleWidget(); return {Action::Changed, ""}; }
		else if (k == Key::Left || k == Key::Right) return resize(kinds[pick].key, (kinds[pick].size + (k == Key::Left ? 2 : 1)) % 3);
		else if (k == Key::B || k == Key::X) return donePicking();
		return {};
	}
	if (k == Key::X)
	{
		// (a game goes into a folder; on anything else X brings the widgets)
		if (!carry && !kinds.empty() && (sel < 0 || !chosen() || chosen()->system.empty())) { pickWidgets(); return {}; }
		// (a widget in hand: the next size)
		if (carry && chosen() && chosen()->widget) return resize(chosen()->key, (chosen()->size + 1) % 3);
		if (carry) drop();
		offer();
		return ask < 0 ? Action() : Action{Action::Changed, ""};
	}
	if (k == Key::L || k == Key::R) return size(k == Key::L ? -1 : 1);
	if (line && !carry && onTool < 0 && k == Key::Down && !tools.empty())
	{
		// to the round button nearest to the chosen cover
		float x = W / 2, y;
		if (sel >= 0) middle(sel, x, y);
		onTool = std::max(0, std::min((int)tools.size() - 1, (int)std::floor((x - W / 2) / ROUND_STEP + tools.size() / 2.f)));
		return {};
	}
	if (onTool >= 0)
	{
		if (k == Key::Up || k == Key::B) { onTool = -1; hopFor = 0; }
		if (k == Key::Left) onTool = std::max(0, onTool - 1);
		if (k == Key::Right) onTool = std::min((int)tools.size() - 1, onTool + 1);
		if (k == Key::A) return {Action::Launch, tools[(size_t)onTool].first};
		if (k == Key::Y) return {Action::Launch, "@bar:" + tools[(size_t)onTool].first};
		return {};
	}
	if (k == Key::Up || k == Key::Down || k == Key::Left || k == Key::Right)
	{
		// (one in the hand goes by its first place)
		const int first = slotOf(sel), n = (int)list.size(), slot = !carry && cell >= 0 && indexAt(cell) == sel ? cell : first;
		int row = slot % nrows, col = slot / nrows;
		if (k == Key::Up || k == Key::Down) row = first % nrows; else col = first / nrows;
		// up and down stay in their column
		if ((k == Key::Up && row == 0) || (k == Key::Down && row + spanY(sel) >= nrows)) return {};
		if (k == Key::Right) col += spanX(sel) - 1;
		const int to = (col + (k == Key::Left ? -1 : k == Key::Right ? 1 : 0)) * nrows + row + (k == Key::Up ? -1 : k == Key::Down ? spanY(sel) : 0);
		if (to < 0 || (k == Key::Left && col == 0)) return {};
		int i = indexAt(to);
		if (carry) { if (i >= 0 && to / nrows < columns()) { moveTo(i); show(sel); } return {}; }
		if (i >= n)
		{
			// nothing there: the nearest one further that way
			int best = n;
			const int step = k == Key::Left || k == Key::Up ? -1 : 1;
			if (k == Key::Up || k == Key::Down) for (int r = to % nrows; r >= 0 && r < nrows && best >= n; r += step) best = indexAt(to / nrows * nrows + r);
			else for (int c = to / nrows; c >= 0 && c < columns() && best >= n; c += step)
				for (int far = 0; far < nrows && best >= n; far++) for (int r : {row - far, row + far})
					if (r >= 0 && r < nrows && best >= n) best = indexAt(c * nrows + r);
			if (best >= n || best == sel) return {};
			i = best;
		}
		cell = to;
		select(i);
		return {};
	}
	if (carry)
	{
		if (k == Key::B) { moveTo(from); carry = false; trim(); show(sel); return {}; }
		if (k == Key::A || k == Key::Y) return drop();
		return {};
	}
	if (k == Key::Y) { if (sel >= 0 && chosen()) { carry = true; from = sel; hopFor = 0; } return {}; }
	if (k == Key::A) return open();
	if (k == Key::B) leave();
	return {};
}

Action Home::touchDown(float x, float y, double now)
{
	if (hand->on) { down = true; hand->touchDown(x, y); return {}; }
	down = true; dragged = false; hover = -1;
	downX = lastX = fingerX = x; downY = fingerY = y; downAt = lastAt = now;
	speed = 0;
	{
		float cx, cy;
		sizing = !carry && !aimed && corner(cx, cy) && std::fabs(x - cx) < 24 && std::fabs(y - cy) < 24;
		onTool = -1;
		if (sizing) { place(slotOf(sel), pullX, pullY); downSlot = downTool = -1; goal = scroll; return {}; }
	}
	downSlot = ask >= 0 || pick >= 0 ? -1 : hit(x, y);
	downTool = ask >= 0 || pick >= 0 ? -1 : toolAt(x, y);
	goal = scroll;
	return {};
}

bool Home::tick(double now)
{
	const float dt = clock < 0 ? 0 : (float)std::min(.05, std::max(0., now - clock));
	clock = now;
	bool more = false;
	if (down && !dragged && !carry && !hand->on && ask < 0 && pick < 0 && !sizing && !aimed && now - downAt >= .45)
		if (const int id = stickerAt(downX, downY)) { grab(id); hand->follow(fingerX, fingerY); more = true; }
	if (hand->on && live && hand->tick(dt)) more = true;
	for (auto s = settling.begin(); s != settling.end();)
	{
		more = true;
		s->second += dt;
		if (s->second >= 1 || !live) s = settling.erase(s); else ++s;
	}
	if (down && !dragged && !carry && !hand->on && !aimed && ask < 0 && downSlot >= 0 && now - downAt >= .45)
	{
		const int i = indexAt(downSlot);
		if (i >= 0 && i < (int)list.size() && !list[i].key.empty()) { select(i); from = sel; carry = true; hopFor = 0; more = true; }
	}
	if (!live) { scroll = goal; glide.clear(); hopFor = openFor = 9; return more; }
	if (std::fabs(goal - scroll) > .4f) { scroll += (goal - scroll) * (1 - std::exp(-dt * 14)); more = true; }
	else if (scroll != goal) { scroll = goal; more = true; }
	for (auto g = glide.begin(); g != glide.end();)
	{
		const float k = std::exp(-dt * 15);
		g->second.first *= k; g->second.second *= k;
		more = true;
		if (std::fabs(g->second.first) + std::fabs(g->second.second) < .6f) g = glide.erase(g); else ++g;
	}
	// (one picture more after the end, with everything at rest; the bubble fades at 1.6 to 1.8 s)
	if (hopFor < 9)
	{
		const bool bubble = nrows > 2 && ask < 0;
		if (hopFor < .75f || (bubble && hopFor > 1.5f && hopFor < 1.95f)) more = true;
		hopFor += dt;
		if (hopFor > 2) hopFor = 9;
	}
	// (long enough on one tile: the help comes)
	// (by the clock: at rest the menu asks only now and then, and dt stops at a twentieth of a second)
	if (restSince < 0) restSince = now;
	const bool rests = now - restSince >= 3;
	if (rests != rested) { rested = rests; more = true; }
	if (openFor < 9) { more = true; openFor += dt; if (openFor > .95f) openFor = 9; }
	return sceneTick(now) || more;
}

bool Home::sceneTick(double now)
{
	const Item* it = shown();
	const std::string want = it && pick < 0 && !carry && it->backdrop.empty() && mayHaveBanner(it->key) ? it->key : "";
	Fetch& f = *fetch;
	bool more = false;
	if (!scene.empty() && scene != want) { scene.clear(); f.forget(); }
	if (f.take())
	{
		if (f.key != want) f.forget();	// (it came too late)
		else if (!f.fresh) { noScene = want; f.forget(); }
		else
		{
			if (scene.empty()) { scene = want; sceneFor = sceneAt = 0; sceneClock = now; }
			f.shown = std::move(f.fresh);
			sceneStep = more = true;
		}
	}
	// its time goes on by the clock, however seldom the menu looks; not through a long sleep or another page
	if (!scene.empty())
	{
		const double gone = std::max(0., now - sceneClock);
		if (!still && gone < 1) { sceneAt += gone; sceneFor += (float)gone; }
		if (sceneFor < .4f) more = true;	// (it comes in)
	}
	sceneClock = now;
	sceneWaits = !want.empty() && want != noScene && !(still && !scene.empty());
	if (!sceneWaits || f.busy || sceneW <= 0) return more;
	// going through the games, none is read; one that is shown moves for as long as it is chosen, at most thirty
	// pictures a second (a little less than a thirtieth: the menu looks every sixtieth)
	if (scene.empty() ? now - restSince < .45 : now - sceneAsked < .03 && now >= sceneAsked) return more;
	sceneAsked = now;
	f.w = sceneW; f.h = sceneH;
	f.ask(want, scene.empty() ? 0 : sceneAt);
	return more;
}

int Home::pace() const { return live && sceneWaits ? 16 : 500; }

Action Home::touchMove(float x, float y, double now)
{
	if (!down) return {};
	tick(now);
	fingerX = x; fingerY = y;
	if (hand->on)
	{
		// near an edge the grid goes on under it (not while its corner is pulled)
		if (!hand->pulled() && x < 24) goal = std::max(0.f, goal - 10);
		if (!hand->pulled() && x > W - 24) goal = std::min(maxScroll(), goal + 10);
		if (!live) scroll = goal;
		hand->touchMove(x, y);
		return {};
	}
	if (std::fabs(x - downX) > 12 || std::fabs(y - downY) > 12) dragged = true;
	if (ask >= 0)
	{
		for (; fingerY - downY <= -50; downY -= 50) ask = std::min((int)choices.size() - 1, ask + 1);
		for (; fingerY - downY >= 50; downY += 50) ask = std::max(0, ask - 1);
		return {};
	}
	if (sizing)
	{
		// the corner follows the finger, place by place
		if (!dragged) return {};
		// (from where it was: with another size it may have gone to another place)
		const float half = GRID[shape()].size + GRID[shape()].beside / 2 + across() * .3f, low_ = GRID[shape()].size + GRID[shape()].under / 2 + down_() * .3f;
		const int to = nrows > 1 && y - pullY > low_ ? 2 : x - pullX > half ? 1 : 0;
		return to != sizeOf(list[sel]) ? resize(list[sel].key, to) : Action();
	}
	if (pick >= 0)
	{
		for (; fingerY - downY <= -50; downY -= 50) pick = std::min((int)kinds.size() - 1, pick + 1);
		for (; fingerY - downY >= 50; downY += 50) pick = std::max(0, pick - 1);
		return {};
	}
	if (carry)
	{
		// near an edge the grid slides on, and the tile goes where the finger is
		if (x < 40) goal = std::max(0.f, goal - 12);
		if (x > W - 40) goal = std::min(maxScroll(), goal + 12);
		if (!live) scroll = goal;
		const int slot = hit(x, y), to = slot < 0 || slot / nrows >= columns() ? -1 : indexAt(slot);
		// a game held over a folder goes into it when let go, the folder stays where it is
		hover = to >= 0 && to < (int)list.size() && to != sel && isFolder(list[to].key) && !list[sel].system.empty() ? to : -1;
		if (to >= 0 && hover < 0) moveTo(to);
	}
	else if (dragged && downTool < 0)
	{
		scroll = goal = std::max(0.f, std::min(maxScroll(), scroll - (x - lastX)));
		if (now > lastAt) speed = speed * .6f + (lastX - x) / (float)(now - lastAt) * .4f;
	}
	lastX = x; lastAt = now;
	return {};
}

Action Home::touchUp(float x, float y, double now)
{
	if (!down) return {};
	tick(now);
	down = false;
	if (hand->on) return hands(hand->touchUp(x, y));
	if (aimed)
	{
		// a tap takes the one there, one beside them ends it
		if (dragged) return {};
		const int id = stickerAt(x, y);
		aimed = 0;
		if (id) grab(id);
		return {};
	}
	if (sizing)
	{
		sizing = false;	// (only tapped: the next size)
		return dragged ? Action{Action::Changed, ""} : resize(list[sel].key, (list[sel].size + 1) % 3);
	}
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
	if (pick >= 0)
	{
		if (dragged) return {};
		const int first = firstRow(pick);
		for (int i = first; i < (int)kinds.size() && i < first + ROWS_SHOWN; i++)
			if (x >= 90 && x < 550 && y >= 60 + (i - first) * 62 && y < 112 + (i - first) * 62)
			{
				pick = i;
				if (x >= 396 && x < 494) return resize(kinds[i].key, (kinds[i].size + 1) % 3);
			 	toggleWidget();
				return {Action::Changed, ""};
			}
		return donePicking();
	}
	if (carry)
	{
		if (hover >= 0) return putInto(list[hover].title);
		return drop();
	}
	if (downTool >= 0)
	{
		const int t = downTool;
		downTool = -1;
		if (toolAt(x, y) != t) return {};
		if (t == 1 || t == 2) return size(t == 1 ? -1 : 1);
		// (held down: another app for this button)
		if (t >= 10 && now - downAt > .6) return {Action::Launch, "@bar:" + tools[t - 10].first};
		if (t >= 10) return {Action::Launch, tools[t - 10].first};
		if (!inside.empty()) leave();
		else select(wide() ? -1 : 0);
		return {};
	}
	if (dragged)
	{
		// let go: it runs on a little and comes to rest on a whole column
		if (now - lastAt > .1) speed = 0;
		goal = std::max(0.f, std::min(maxScroll(), std::round((scroll + std::max(-900.f, std::min(900.f, speed * .3f))) / across()) * across()));
		if (!live) scroll = goal;
		return {};
	}
	const int slot = hit(x, y);
	if (slot < 0 || downSlot < 0 || indexAt(slot) != indexAt(downSlot)) return {};
	const int i = indexAt(slot);
	if (i >= (int)list.size() || (i >= 0 && list[i].key.empty())) return {};
	// the first tap chooses, the next one starts it
	if (i != sel) { select(i); return {}; }
	return open();
}

// ---- stickers ----

void Home::setStuck(std::vector<Stuck> all) { stickers = std::move(all); }

bool Home::sticking() const { return hand->on || aimed; }

Stuck* Home::stuckOf(int id)
{
	for (Stuck& s : stickers) if (s.id == id) return &s;
	return nullptr;
}

Item Home::stickerTile(const Stuck& s) const
{
	Item it;
	it.key = "s:" + std::to_string(s.id);
	it.size = s.size > 1.35f ? 2 : 0;
	const Dressed d = dressed ? dressed(s) : Dressed();
	it.title = d.name; it.light = d.light; it.strong = d.strong;
	it.verb = "Change";
	return it;
}

bool Home::where(const Stuck& s, float& x, float& y) const
{
	const std::string key = s.on.empty() ? "s:" + std::to_string(s.id) : s.on;
	const float size = GRID[shape()].size;
	if (key == "@wide") { if (!wide()) return false; middle(-1, x, y); x += s.x * size; y += s.y * size; return true; }
	for (int i = 0; i < (int)list.size(); i++)
		if (list[i].key == key)
		{
			middle(i, x, y);
			if (!s.on.empty()) { x += s.x * size; y += s.y * size; }
			return true;
		}
	return false;
}

std::vector<int> Home::here() const
{
	std::vector<std::pair<float, int>> all;
	float x, y;
	for (const Stuck& s : stickers) if (where(s, x, y)) all.push_back({ x + y * .01f, s.id });
	std::sort(all.begin(), all.end());
	std::vector<int> out;
	for (const auto& a : all) out.push_back(a.second);
	return out;
}

int Home::stickerAt(float x, float y) const
{
	// (the last one lies on top. While one is chosen those with a place of their own count too: else that is a tile)
	for (size_t i = stickers.size(); i-- > 0;)
	{
		const Stuck& s = stickers[i];
		float cx, cy;
		if ((s.on.empty() && !aimed) || !where(s, cx, cy)) continue;
		if (std::hypot(x - cx, y - cy) < std::max(20.f, s.size * GRID[shape()].size * .44f)) return s.id;
	}
	return 0;
}

bool Home::freeAt(int slot) const
{
	if (slot < 0) return false;
	const int i = indexAt(slot);
	return i >= (int)list.size() || (i >= 0 && list[i].key.empty());
}

// Near the middle of a free place it goes there. One of more than a place and a third takes two by two
int Home::landing(bool& big) const
{
	big = false;
	if (!inside.empty()) return -1;
	const float size = GRID[shape()].size;
	if (hand->size > size * 2.6f) return -1;
	big = nrows > 1 && hand->size > size * 1.35f;
	const int slot = big ? hit(hand->x - across() / 2, hand->y - down_() / 2) : hit(hand->x, hand->y);
	if (slot < 0 || (big && slot % nrows + 1 >= nrows)) return -1;
	float x, y;
	place(slot, x, y);
	x += (big ? size + across() : size) / 2; y += (big ? size + down_() : size) / 2;
	if (std::fabs(x - hand->x) > size * .34f || std::fabs(y - hand->y) > size * .34f) return -1;
	if (!freeAt(slot) || (big && !(freeAt(slot + 1) && freeAt(slot + nrows) && freeAt(slot + nrows + 1)))) return -1;
	return slot;
}

// the empty places it takes up are its own now, so that nothing else has to move
void Home::toPlace(int slot, bool big, const Stuck& s)
{
	const int i = indexAt(slot);
	std::vector<int> others;
	if (big) for (int k : { slot + 1, slot + nrows, slot + nrows + 1 }) if (indexAt(k) < (int)list.size()) others.push_back(indexAt(k));
	if (i >= (int)list.size()) list.resize((size_t)i + 1);
	list[(size_t)i] = stickerTile(s);
	std::sort(others.rbegin(), others.rend());
	for (int k : others) list.erase(list.begin() + k);
}

// and the other way round: they are empty again
void Home::fromPlace(int i)
{
	const int slot = slotOf(i);
	const bool big = spanY(i) == 2;
	list[(size_t)i] = Item();
	if (big) for (int k : { slot + 1, slot + nrows, slot + nrows + 1 })
	{
		const int at = indexAt(k);
		if (at >= 0 && at < (int)list.size()) list.insert(list.begin() + at, Item());
	}
}

bool Home::stick(const std::string& what, int look)
{
	if (hand->on) putBack();
	aimed = 0;
	// (one whose game is gone waits for it to come back, but not when there is no room left)
	for (size_t i = 0; (int)stickers.size() >= STICKERS && i < stickers.size();)
	{
		const std::string& on = stickers[i].on;
		bool there = on.empty() || on == "@wide";
		for (const auto* v : { &list, &outer }) for (const Item& it : *v) there = there || it.key == on;
		for (const auto& d : dirs) for (const Item& it : d.second) there = there || it.key == on;
		if (there) i++; else stickers.erase(stickers.begin() + i);
	}
	if ((int)stickers.size() >= STICKERS) return false;
	if (carry) drop();
	pick = ask = -1; onTool = -1;
	Stuck s;
	s.what = what; s.look = look;
	cameFrom = -1;
	hand->take(s, W / 2, (BAR + H) / 2, GRID[shape()].size * (nrows == 1 ? .6f : 1), true);
	return true;
}

bool Home::aim()
{
	const std::vector<int> all = here();
	if (carry) drop();
	pick = ask = -1; onTool = -1;
	if (all.empty()) return false;
	aimed = all[0];
	float x, y;
	for (int id : all) if (where(*stuckOf(id), x, y) && x > 0 && x < W) { aimed = id; break; }
	return true;
}

void Home::grab(int id)
{
	const Stuck* s = stuckOf(id);
	float x, y;
	if (!s || !where(*s, x, y)) return;
	const Stuck it = *s;
	aimed = 0;
	cameFrom = -1;
	if (it.on.empty())
		for (int i = 0; i < (int)list.size(); i++)
			if (list[i].key == "s:" + std::to_string(id)) { cameFrom = slotOf(i); fromPlace(i); tiles.erase("s:" + std::to_string(id)); break; }
	hand->take(it, x, y, it.size * GRID[shape()].size, false);
	hopFor = 9;
}

void Home::putBack()
{
	hand->on = false;
	if (hand->fresh) return;
	const Stuck* s = stuckOf(hand->s.id);
	if (s && cameFrom >= 0) toPlace(cameFrom, s->size > 1.35f && nrows > 1, *s);
	trim();
	if (sel >= (int)list.size()) sel = std::max(wide() ? -1 : 0, (int)list.size() - 1);
}

Action Home::letGo()
{
	Stuck s = hand->s;
	const float size = GRID[shape()].size;
	bool big;
	const int slot = landing(big);
	s.turn = hand->turn;
	s.size = hand->size / size;
	int near = -2;
	if (slot < 0)
	{
		// the tile it is on, or else the nearest one
		float best = 1e9f;
		for (int i = wide() ? -1 : 0; i < (int)list.size(); i++)
		{
			if (i >= 0 && (list[i].key.empty() || isSticker(list[i].key))) continue;
			float x, y;
			middle(i, x, y);
			const float w = tileW(i) / 2, h = tileH(i) / 2;
			const float far = std::hypot(std::max(0.f, std::fabs(hand->x - x) - w), std::max(0.f, std::fabs(hand->y - y) - h)) + .01f * std::hypot(hand->x - x, hand->y - y);
			if (far < best) { best = far; near = i; }
		}
		if (near == -2) return {};	// (nothing to be on: it stays in the hand)
		float x, y;
		middle(near, x, y);
		s.on = near < 0 ? "@wide" : list[near].key;
		s.x = (hand->x - x) / size; s.y = (hand->y - y) / size;
	}
	else { s.on.clear(); s.x = s.y = 0; s.size = big ? 2 : 1; }
	hand->on = false;
	if (!s.id) for (const Stuck& o : stickers) s.id = std::max(s.id, o.id);
	if (hand->fresh) s.id++;
	// (it is the last one now: on top of the others)
	stickers.erase(std::remove_if(stickers.begin(), stickers.end(), [&](const Stuck& o) { return o.id == s.id; }), stickers.end());
	stickers.push_back(s);
	tiles.erase("s:" + std::to_string(s.id));
	if (slot >= 0) { toPlace(slot, big, s); choose("s:" + std::to_string(s.id)); hopFor = 0; }
	trim();
	if (sel >= (int)list.size()) sel = std::max(wide() ? -1 : 0, (int)list.size() - 1);
	if (live) settling[s.id] = 0;
	modelFor.clear(); skyFor.clear();	// (it may look different now)
	return { Action::Changed, "" };
}

Action Home::takeOff()
{
	hand->on = false;
	const int id = hand->s.id;
	if (!hand->fresh) stickers.erase(std::remove_if(stickers.begin(), stickers.end(), [&](const Stuck& o) { return o.id == id; }), stickers.end());
	trim();
	if (sel >= (int)list.size()) sel = std::max(wide() ? -1 : 0, (int)list.size() - 1);
	return { Action::Changed, "" };
}

Action Home::hands(int did)
{
	if (did == Hand::Nothing) return {};
	Action a;
	if (did == Hand::Done) a = letGo();
	if (did == Hand::Off) a = takeOff();
	if (did == Hand::Back) putBack();
	// (the free columns behind the last tile are gone again)
	goal = std::min(goal, maxScroll());
	if (!live) scroll = goal;
	return a;
}

Action Home::aimKey(Key k)
{
	const std::vector<int> all = here();
	int at = 0;
	for (int i = 0; i < (int)all.size(); i++) if (all[i] == aimed) at = i;
	if (k == Key::B || all.empty()) { aimed = 0; return {}; }
	if (k == Key::A) { grab(aimed); return {}; }
	if (k == Key::X)
	{
		grab(aimed);
		const Action a = takeOff();
		const std::vector<int> left = here();
		aimed = left.empty() ? 0 : left[std::min(at, (int)left.size() - 1)];
		return a;
	}
	if (k == Key::Left || k == Key::Up) at = (at + (int)all.size() - 1) % (int)all.size();
	if (k == Key::Right || k == Key::Down) at = (at + 1) % (int)all.size();
	aimed = all[at];
	// the grid goes where it is
	float x, y;
	if (where(*stuckOf(aimed), x, y) && (x < 60 || x > W - 60)) goal = std::max(0.f, std::min(maxScroll(), scroll + x - W / 2));
	if (!live) scroll = goal;
	return {};
}

Action Home::peel(const std::string& what)
{
	if (hand->on) putBack();
	aimed = 0;
	bool any = false;
	for (size_t i = 0; i < stickers.size();)
	{
		if (stickers[i].what != what) { i++; continue; }
		const std::string key = "s:" + std::to_string(stickers[i].id);
		for (auto* v : { &list, &outer }) for (Item& it : *v) if (it.key == key) it = Item();
		tiles.erase(key);
		stickers.erase(stickers.begin() + i);
		any = true;
	}
	trim();
	if (sel >= (int)list.size()) sel = std::max(wide() ? -1 : 0, (int)list.size() - 1);
	return { any ? Action::Changed : Action::None, "" };
}

void Home::drawStuck(Canvas& c, const std::string& on)
{
	const float k = c.w / W, size = GRID[shape()].size * k;
	if (lying.size() > stickers.size() + 8) lying.clear();	// (some were taken off)
	for (const Stuck& s : stickers)
	{
		if ((hand->on && s.id == hand->s.id) || !dressed) continue;
		const bool own = s.on.empty();
		const std::string key = own ? "s:" + std::to_string(s.id) : s.on;
		if (on.empty() ? carry && sel >= 0 && sel < (int)list.size() && key == list[sel].key : key != on) continue;
		const auto spot = spots.find(key);
		const auto since = settling.find(s.id);
		if (spot == spots.end()) continue;
		const Dressed d = dressed(s);
		if (!d.pic) continue;
		// (one with a place of its own is drawn with the tiles, unless it has foil on it)
		if (own && !d.rare) continue;
		const Wobble w = wobble(since == settling.end() ? 9 : since->second);
		const Spot& p = spot->second;
		const float x = p.x + s.x * size * p.sx, y = p.y + s.y * size * p.sy;
		const float wide_ = own ? 1.04f * (s.size > 1.35f && nrows > 1 ? size + std::min(across(), down_()) * k : size) : s.size * size;
		const float foil = d.rare ? Hand::foilAt(x / k, y / k) : -1, sx = p.sx * w.sx, sy = p.sy * w.sy;
		if (std::fabs(sx - 1) < .004f && std::fabs(sy - 1) < .004f && std::fabs(w.turn) < .004f)
		{
			Lying& l = lying[s.id];
			if (l.pic.lock() != d.pic || l.wide != wide_ || l.turn != s.turn) l = { d.pic, wide_, s.turn, std::make_shared<Sprite>(turned(*d.pic, wide_ * STICKER_ROOM, s.turn)) };
			aurora::lay(c, *l.sprite, x, y, wide_ * STICKER_ROOM, foil);
		}
		else stamp(c, *d.pic, x, y, wide_ * STICKER_ROOM, s.turn + (own ? 0 : w.turn), sx, sy, 1, foil);
	}
}

void Home::drawHand(Canvas& c)
{
	Pen p(c);
	if (hand->on)
	{
		if (dressed) hand->draw(c, dressed(hand->s));
		hand->bar(c, *art);
		return;
	}
	const Stuck* s = stuckOf(aimed);
	float x, y;
	if (!s || !where(*s, x, y)) return;
	const float r = std::max(26.f, (s->on.empty() ? GRID[shape()].size * (s->size > 1.35f ? 2 : 1) : s->size * GRID[shape()].size) * .56f);
	p.box(x - r, y - r, 2 * r, 2 * r, r, 0, 5, ACCENT);
}

// ---- drawing ----

int tileRoom(float s) { return (int)(13 * s); }

// The tile the lab page has: a soft pale body with light on its upper edge and a shadow under it, the picture on a
// second, stronger plate.
uint32_t atNight(uint32_t colour, float how)
{
	// (the colours are pale ones: twice as strong first, or only a grey is left of them)
	const int r = colour >> 16 & 255, g = colour >> 8 & 255, b = colour & 255, top = std::max(r, std::max(g, b));
	auto deep = [&](int v) { return (uint32_t)std::max(0, top - (top - v) * 2); };
	return mix(0xff12101b, 0xff000000u | deep(r) << 16 | deep(g) << 8 | deep(b), how);
}

Sprite makeTile(const Sprite& inner, uint32_t a, uint32_t b, int w, int h, float s, int like)
{
	const int m = tileRoom(s);
	if (!like) like = std::min(w, h);
	Sprite out(w + 2 * m, h + 2 * m);
	// (at night the tile is dark too, with only a little of its colour)
	const bool night = lookName() == "-night";
	const uint32_t f = night ? atNight(b, .34f) : mix(0xffffffff, b, .46f), light = night ? mix(f, 0xffffffff, .07f) : mix(0xffffffff, f, .78f);
	if (night) { a = atNight(b, .12f); b = atNight(b, .28f); }
	const float r = .24f * like, edge = .085f * like, ir = .18f * .83f * like, iw = w - 2 * edge, ih = h - 2 * edge;
	const float fall = 10 * s, low = 4 * s;
	const bool dark = lookName() == "-night" || lookName() == "-cozy";
	for (int y = 0; y < out.h; y++)
	{
		const float v = y - m + .5f;
		const uint32_t body = mix(light, f, std::min(1.f, std::max(0.f, v / h))), plate = mix(a, b, std::min(1.f, std::max(0.f, (v - edge) / ih)));
		for (int x = 0; x < out.w; x++)
		{
			const float u = x - m + .5f;
			const float d = outside(u, v, 0, 0, (float)w, (float)h, r), on = std::min(1.f, std::max(0.f, .5f - d));
			uint32_t q = 0;
			if (on < 1)
			{
				const float far = std::max(0.f, 1 - std::max(0.f, outside(u, v - low, 0, 0, (float)w, (float)h, r) + fall * .3f) / fall);
				q = solid(dark ? 0x50000000 : 0x342a1c66, far * far);
			}
			if (on > 0)
			{
				uint32_t col = body;
				if (d > -3 * s)
				{
					// (the light and the shade along the two edges)
					const float up = covered(u, v - 2 * s, 0, 0, (float)w, (float)h, r), dn = covered(u, v + 3 * s, 0, 0, (float)w, (float)h, r);
					if (v < h / 2.f) col = mix(col, 0xffffffff, (night ? .3f : .85f) * (1 - up));
					else col = mix(col, 0xff2a1c66, .1f * (1 - dn));
				}
				q = over(q, solid(col, on));
				const float in = covered(u, v, edge, edge, iw, ih, ir);
				if (in > 0) q = over(q, solid(plate, in));
			}
			out.px[(size_t)y * out.w + x] = q;
		}
	}
	put(out, inner, (out.w - inner.w) / 2, (out.h - inner.h) / 2);
	return out;
}

// a flat square in two colours for the one row, the picture on it, with small corners and a soft shadow
static Sprite makeCover(const Sprite& inner, uint32_t a, uint32_t b, int px, float s)
{
	const int m = tileRoom(s);
	Sprite out(px + 2 * m, px + 2 * m);
	if (lookName() == "-night") { a = atNight(b, .3f); b = atNight(b, .5f); }
	const float r = .09f * px, fall = 10 * s;
	const bool dark = lookName() == "-night" || lookName() == "-cozy";
	for (int y = 0; y < out.h; y++)
		for (int x = 0; x < out.w; x++)
		{
			const float u = x - m + .5f, v = y - m + .5f;
			const float far = std::max(0.f, 1 - std::max(0.f, outside(u, v - 3 * s, 0, 0, (float)px, (float)px, r) + fall * .3f) / fall);
			uint32_t q = solid(dark ? 0x50000000 : 0x30241c50, far * far);
			const float on = covered(u, v, 0, 0, (float)px, (float)px, r);
			if (on > 0) q = over(q, solid(mix(a, b, std::min(1.f, std::max(0.f, v / px))), on));
			out.px[(size_t)y * out.w + x] = q;
		}
	put(out, inner, (out.w - inner.w) / 2, (out.h - inner.h) / 2);
	return out;
}

// round the chosen tile: light blue to violet, or in your own colour
Sprite makeRing(int w, int h, float s, int like)
{
	const float away_ = 8 * s, thick = 5 * s;
	if (!like) like = std::min(w, h);
	Sprite out(w + 2 * (int)away_, h + 2 * (int)away_);
	const float r = .27f * (like + 2 * (int)away_);
	const bool own = lookStamp().back() != '#';	// (a colour of your own)
	for (int y = 0; y < out.h; y++)
		for (int x = 0; x < out.w; x++)
		{
			const float d = outside(x + .5f, y + .5f, 0, 0, (float)out.w, (float)out.h, r);
			const float on = std::min(1.f, std::max(0.f, .5f - d)) - std::min(1.f, std::max(0.f, .5f - d - thick));
			if (on <= 0) continue;
			const float t = std::min(1.f, std::max(0.f, (x * .87f / out.w + y * .5f / out.h) / 1.37f));
			if (own) { out.px[(size_t)y * out.w + x] = solid(mix(mix(ACCENT, 0xffffffff, .35f), ACCENT, std::min(1.f, t * 1.6f)), on); continue; }
			out.px[(size_t)y * out.w + x] = solid(t < .6f ? mix(0xff35c3ff, 0xff7a57e0, t / .6f) : mix(0xff7a57e0, 0xffb277ff, (t - .6f) / .4f), on);
		}
	return out;
}

// the colour a picture has most of, made into a light and a strong one; a grey one gets a colour by its name
void colorsOf(const Picture& p, const std::string& name, uint32_t& a, uint32_t& b)
{
	double x = 0, y = 0, sum = 0;
	for (size_t i = 0; i < p.px.size(); i += 1 + p.px.size() / 4000)
	{
		const uint32_t q = p.px[i];
		if (q >> 24 < 128) continue;
		const float r = (q >> 16 & 255) / 255.f, g = (q >> 8 & 255) / 255.f, l = (q & 255) / 255.f;
		x += r - (g + l) / 2; y += (g - l) * .866f;	// (the colour circle; greys are in its middle)
		sum += 1;
	}
	float turn;
	if (sum > 0 && std::sqrt(x * x + y * y) / sum > .05) turn = (float)(std::atan2(y, x) / 6.2831853);
	else
	{
		unsigned n = 5381;
		for (unsigned char ch : name) n = n * 33 + ch;
		const float some[] = {.57f, .72f, .11f, .47f, .03f, .33f, .92f, .63f};
		turn = some[n % 8];
	}
	turn -= std::floor(turn);
	auto of = [&](float sat, float light)
	{
		auto one = [&](float t)
		{
			t -= std::floor(t);
			const float k = t < 1 / 6.f ? 6 * t : t < .5f ? 1 : t < 2 / 3.f ? (2 / 3.f - t) * 6 : 0;
			return (uint32_t)((light + sat * (1 - std::fabs(2 * light - 1)) * (k - .5f)) * 255 + .5f);
		};
		return 0xff000000u | one(turn + 1 / 3.f) << 16 | one(turn) << 8 | one(turn - 1 / 3.f);
	};
	a = of(.9f, .92f);
	b = of(.8f, .74f);
}

// a sticker's white rim is too bright on black
static void dim(Sprite& s)
{
	for (uint32_t& q : s.px) q = (q & 0xff000000u) | (q >> 16 & 255) * 205 / 255 << 16 | (q >> 8 & 255) * 205 / 255 << 8 | (q & 255) * 212 / 255;
}

const Picture& Home::picture(const std::string& name)
{
	auto it = pics.find(name);
	if (it == pics.end()) it = pics.emplace(name, image(art->dir + "/home/" + name + ".png")).first;
	return it->second;
}

// the model (home/<this>.png) of what has no picture of its own, "" for a game
std::string Home::modelOf(const Item& it) const
{
	if (it.key == "dir:Apps") return "apps";
	if (isFolder(it.key) || it.key == "@more") return "folder";
	return it.key.size() > 1 && it.key[0] == '@' ? it.key.substr(1) : "";
}

void Home::colors(const Item& it, uint32_t& a, uint32_t& b)
{
	if (it.strong) { a = it.light; b = it.strong; return; }
	if (appColors(modelOf(it), a, b)) return;
	colorsOf(it.icon, it.key, a, b);
}

// a sticker as a sprite of its own, w pixels wide in the middle of it: drawn on black and on white, and what differs shows
// through (stamp only draws on what is solid)
static void flat(Sprite& out, const Layers& of, float w, float turn)
{
	Canvas black(out.w, out.h), white(out.w, out.h);
	std::fill(white.px.begin(), white.px.end(), 0xffffffffu);
	for (Canvas* c : { &black, &white }) stamp(*c, of, out.w / 2.f, out.h / 2.f, w, turn);
	for (size_t i = 0; i < out.px.size(); i++)
	{
		const uint32_t b = black.px[i], through = (white.px[i] >> 8 & 255) - std::min(white.px[i] >> 8 & 255, b >> 8 & 255), o = 255 - through;
		auto one = [&](int sh) { return std::min(o, b >> sh & 255) << sh; };
		out.px[i] = o << 24 | one(16) | one(8) | one(0);
	}
}

const Sprite& Home::tile(const Item& it, float s)
{
	auto have = tiles.find(it.key);
	if (have != tiles.end()) return have->second;
	const int px = (int)(GRID[shape()].size * s + .5f), m = tileRoom(s);
	if (it.widget)
	{
		int fw, fh;
		face(it.key, (int)(W * s + .5f), fw, fh);
		const int n = sizeOf(it), tw = (int)((n ? GRID[shape()].size + across() : GRID[shape()].size) * s + .5f), th = (int)((n == 2 ? GRID[shape()].size + down_() : GRID[shape()].size) * s + .5f);
		const auto have_ = faces.find(it.key);
		Sprite in = have_ != faces.end() && have_->second.w == fw && have_->second.h == fh ? have_->second : Sprite(fw, fh);
		roundOff(in, px * .83f * .18f);
		return tiles[it.key] = makeTile(in, it.light, it.strong, tw, th, s, line ? px * 3 / 8 : px);
	}
	if (isSticker(it.key))	// itself, with no tile under it
	{
		const Stuck* s_ = stuckOf(atoi(it.key.c_str() + 2));
		const Dressed d = s_ && dressed ? dressed(*s_) : Dressed();
		const int w = std::min((int)((GRID[shape()].size + (it.size ? across() : 0)) * s), (int)((GRID[shape()].size + (it.size && nrows > 1 ? down_() : 0)) * s));
		const int tw = (int)((GRID[shape()].size + (it.size ? across() : 0)) * s + .5f), th = (int)((GRID[shape()].size + (it.size && nrows > 1 ? down_() : 0)) * s + .5f);
		Sprite out(tw + 2 * m, th + 2 * m);
		if (d.pic && !d.rare) flat(out, *d.pic, w * 1.04f * STICKER_ROOM, s_->turn);	// (the foil runs: drawStuck does those)
		return tiles[it.key] = std::move(out);
	}
	const std::string model = modelOf(it);
	if (model == "files" && !line)	// a sticker, with no tile under it
	{
		Sprite out(px + 2 * m, px + 2 * m);
		Sprite one = resized(picture("files-tile"), px, px);
		if (lookName() == "-night") dim(one);
		put(out, one, m, m);
		return tiles[it.key] = std::move(out);
	}
	uint32_t a, b;
	colors(it, a, b);
	// (in the one row a cover that is big enough fills its tile; a game's small picture would only get blurred)
	const bool full = line && it.icon.w >= 96 && it.icon.h >= 96 && it.key[0] != '@';
	const int in = full ? px : (int)(px * (line && !it.icon.empty() ? .62f : line && !isFolder(it.key) ? .78f : .83f));
	Sprite inner(in, in);
	if (isFolder(it.key))
	{
		const std::vector<Item>& g = contents(it.title);
		const int gap = in / 12, k = (in - 3 * gap) / 2;
		int n = 0;
		for (auto& i : g)
		{
			if (n == 4) break;
			if (i.key.empty()) continue;
			uint32_t ga, gb;
			colors(i, ga, gb);
			Sprite one = i.icon.empty() ? Sprite(k, k) : resized(i.icon, k, k);
			if (i.icon.empty()) std::fill(one.px.begin(), one.px.end(), gb);
			roundOff(one, k * .2f);
			put(inner, one, gap + n % 2 * (k + gap), gap + n / 2 * (k + gap));
			n++;
		}
	}
	else if (!it.icon.empty()) inner = resized(it.icon, in, in);
	else if (!model.empty()) inner = resized(picture(model), in, in);
	else inner = art->words(art->heavy, it.title.substr(0, it.title.empty() ? 0 : 1 + ((it.title[0] & 0xc0) == 0xc0)), GRID[shape()].size * .42f, s, lookName() == "-night" ? mix(0xffffffff, b, .3f) : 0xff3a2f66, 200);
	if (!it.icon.empty()) roundOff(inner, full ? px * .09f : in * .12f);
	return tiles[it.key] = line ? makeCover(inner, a, b, px, s) : makeTile(inner, a, b, px, px, s);
}

// the game played last: a piece of its scenery, its picture and its name
Sprite Home::wideTile(float s)
{
	const Grid& g = GRID[shape()];
	const int h = (int)(g.size * s + .5f), w = (int)((g.size + across()) * s + .5f), edge = (int)(.085f * h), iw = w - 2 * edge, ih = h - 2 * edge;
	uint32_t a, b;
	colors(last, a, b);
	Canvas piece(iw, ih);
	{
		Canvas all(iw * 3 / 2, iw * 3 / 2 * 3 / 4);
		const std::string look = lookName();
		// (always by day: the tile is light in every look)
		if (last.backdrop.empty()) { if (look == "-cozy") Scenery::stretch(all, art->view.cozy); else art->view.compose(all, a, b, 1, false); }
		else Scenery::stretch(all, last.backdrop);
		const int x0 = (all.w - iw) / 2, y0 = std::min(all.h - ih, (int)(all.h * (last.backdrop.empty() ? .54f : .25f)));
		for (int y = 0; y < ih; y++)
			for (int x = 0; x < iw; x++)
			{
				const float dark = std::max(0.f, (y - ih * .45f) / (ih * .55f));
				piece.px[(size_t)y * iw + x] = mix(all.px[(size_t)(y0 + y) * all.w + x0 + x], 0xff17123a, dark * .62f);
			}
	}
	const float u = h / 118.f / s;	// (the words as big as the tile)
	Item shown = last;
	const int k = (int)(ih * (last.icon.empty() ? .8f : .6f));
	Sprite face = last.icon.empty() ? resized(picture(modelOf(last).empty() ? "card" : modelOf(last)), k, k) : resized(last.icon, k, k);
	if (!last.icon.empty()) roundOff(face, k * .2f);
	blit(piece, face, iw - k - (int)(ih * .13f), (int)(ih * .16f));
	Pen p(piece);
	const float s2 = piece.w / W;	// (Pen and text think the canvas is 640 wide)
	art->text(piece, art->heavy, last.title, 12 * u * s / s2, ih / s2 - 30 * u * s / s2, 19 * u * s / s2, 0xffffffff, 0, (iw - 24 * u * s) / s2);
	if (!lastWhen.empty())
	{
		const float size = 14 * u * s / s2, wide_ = art->width(art->heavy, lastWhen, (int)(size * s2 + .5f)) / s2;
		p.box(10 * u * s / s2, 9 * u * s / s2, wide_ + 18 * u * s / s2, 21 * u * s / s2, 11 * u * s / s2, 0xe8ffffff);
		art->text(piece, art->heavy, lastWhen, 19 * u * s / s2, 10.5f * u * s / s2, size, 0xff3b3478);
	}
	Sprite inner(iw, ih);
	inner.px = piece.px;
	roundOff(inner, .15f * h);
	return makeTile(inner, a, b, w, h, s);
}

// what floats on the top screen: our model, or a game card with the game's picture as its label
Sprite Home::card(const Item& it, int size) { return toy(it, size); }

Sprite Home::toy(const Item& it, int size)
{
	if (it.widget)
	{
		const int cw = sky ? sky->w : (int)(size / 286.f * W + .5f);
		const float k = cw / W;
		uint32_t a, b;
		colors(it, a, b);
		const auto have = shows.find(it.key);
		Sprite inner = have != shows.end() && have->second.w == showWidth(cw) ? have->second : Sprite(showWidth(cw), showHeight(cw));
		roundOff(inner, 34 * k);
		return makeTile(inner, a, b, (int)(452 * k), (int)(270 * k), k);
	}
	if (isSticker(it.key))
	{
		const Stuck* s = stuckOf(atoi(it.key.c_str() + 2));
		const Dressed d = s && dressed ? dressed(*s) : Dressed();
		Sprite out(size, size);
		if (d.pic) flat(out, *d.pic, size * .95f, 0);
		return out;
	}
	const std::string m = modelOf(it);
	if (it.key == "@buddies" && !it.icon.empty()) return resized(it.icon, size, size);	// (your own one, as on its tile)
	if (!m.empty() && !picture(m).empty()) return resized(picture(m), size, size);
	Sprite card = resized(picture("card"), size, size);
	uint32_t a, b;
	colors(it, a, b);
	const uint32_t tint = mix(b, 0xffffffff, .12f);
	const float k = size / 512.f;
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++)
		{
			uint32_t& q = card.px[(size_t)y * size + x];
			if (!(q >> 24) || (y > 412 * k && y < 462 * k && (q & 255) + 40 < (q >> 16 & 255))) continue;	// (the gold stays gold)
			auto one = [&](int sh) { return ((q >> sh & 255) * (tint >> sh & 255) / 255) << sh; };
			q = (q & 0xff000000u) | one(16) | one(8) | one(0);
		}
	const int lx = (int)(90 * k), ly = (int)(53 * k), lw = (int)(332 * k), lh = (int)(331 * k);
	Sprite label = it.icon.empty() ? Sprite(lw, lh) : resized(it.icon, lw, lh);
	if (it.icon.empty())
	{
		for (int y = 0; y < lh; y++) std::fill(&label.px[(size_t)y * lw], &label.px[(size_t)y * lw] + lw, mix(a, 0xffffffff, .4f * y / lh));
		const float k2 = size / 290.f * .9f, wide_ = art->width(art->heavy, it.system, (int)(46 * k2 + .5f)) / k2;
		const Sprite t = art->words(art->heavy, it.system, std::min(46.f, std::max(18.f, 46 * 165 / std::max(1.f, wide_))), k2, 0xff3a2f66, 175);
		put(label, t, (lw - t.w) / 2, (lh - t.h) / 2);
	}
	roundOff(label, 38 * k);
	put(card, label, lx, ly);
	return card;
}

std::string playTime(long seconds)
{
	if (seconds >= 3600) return std::to_string(seconds / 3600) + " h " + std::to_string(seconds / 60 % 60) + " min";
	return std::to_string(seconds / 60) + " min";
}

void groundShadow(Canvas& c)
{
	const float k = c.w / W;
	for (int y = (int)(322 * k); y < (int)(358 * k); y++)
		for (int x = (int)(180 * k); x < (int)(460 * k); x++)
		{
			const float u = (x / k - 320) / 140, v = (y / k - 340) / 17, o = 1 - std::sqrt(u * u + v * v);
			if (o > 0) blend(c.px[(size_t)y * c.w + x], 0xff1d1147, o * .34f);
		}
}

namespace {

std::string note(const Item& it, int games)
{
	if (it.widget) return it.about;
	if (isSticker(it.key)) return "One of your stickers";
	if (it.key == "@stickers") return "Yours to stick anywhere";
	if (it.key == "@settings") return "Sound, Wi-Fi and looks";
	if (it.key == "@files") return "Everything on your card";
	if (it.key == "@buddies") return "Make people for your games";
	if (it.key == "@consoles") return "Every console and its games";
	if (it.key == "@badges") return "What you have done so far";
	if (it.key == "@mail") return "Your letters";
	if (it.key == "@friends") return "Write, draw and talk";
	if (it.key == "@media") return "Your music, photos and videos";
	if (it.key == "@plaza") return "Where Starfolks meet and dance";
	if (it.key == "@find") return "Or just press SELECT";
	if (it.key == "@more") return "Other games, apps and settings";
	if (isFolder(it.key)) return std::to_string(games) + (games == 1 ? " game" : " games");
	if (it.seconds >= 60) return playTime(it.seconds);
	return it.system.empty() ? "" : "New";
}

}

void Home::drawTop(Canvas& c, const Status& s)
{
	const float k = c.w / W;
	const Item* it = shown();
	uint32_t a = 0xffdfe4ff, b = 0xffa9b4f0;
	if (it) colors(*it, a, b);
	// (a banner is there from its first picture on. Their words are often black, made for a white screen: where ours is
	// dark there is a light behind them)
	const bool own = it && it->key == scene && it->backdrop.empty() && fetch->shown, dark = (INK >> 8 & 255) > 128;
	const std::string want = std::to_string(c.w) + lookStamp() + "|" + (it ? it->key : "-") + "|" + std::to_string(it ? it->seconds : 0) + "|" + s.date + s.clock + std::to_string(s.battery) +
		(s.charging ? "+" : "") + std::to_string(s.wifi) + "s" + std::to_string(s.streak) + (s.visitor ? "v" : "") + (carry ? "c" : "") + (rested ? "r" : "") + (ask >= 0 ? "a" : "") + inside + (pick >= 0 ? has(it->key) ? "p-" : "p+" : "") + (it ? it->verb + it->about : "") + (own && dark ? "g" : "") + (hand->on ? hand->fresh ? "hf" : "h" : aimed ? "i" : "");
	if (want != skyFor || !sky)
	{
		skyFor = want;
		if (!sky || sky->w != c.w || sky->h != c.h) sky.reset(new Canvas(c.w, c.h));
		const bool behind = it && it->backdrop.empty() && !wall.empty();	// (your wallpaper, the model stands before it)
		if (it && (behind || !it->backdrop.empty()))
		{
			Scenery::stretch(*sky, behind ? wall : it->backdrop);
			// the paper's colour above and below, so the words can be read on any picture
			for (int y = 0; y < sky->h; y++)
			{
				const float v = y / k, o = v < 90 ? 1 - v / 90 : v > 300 ? std::min(1.f, (v - 300) / 110) : 0;
				if (o > 0) for (int x = 0; x < sky->w; x++) blend(sky->px[(size_t)y * sky->w + x], PAPER, o * .92f);
			}
		}
		else
		{
			art->view.compose(*sky, a, b);
			if (it && !it->widget) groundShadow(*sky);
		}
		if (own && dark)
			for (int y = (int)(20 * k); y < (int)(384 * k); y++)
				for (int x = (int)(40 * k); x < (int)(600 * k); x++)
				{
					const float u = (x / k - 320) / 280, v = (y / k - 202) / 182, o = 1 - u * u - v * v;
					if (o > 0) blend(sky->px[(size_t)y * sky->w + x], 0xfff4f0ff, o * o * (3 - 2 * o) * .55f);
				}
		art->status(*sky, s);
		// (the other buttons only after a while on one tile: going through them, a name and a picture are enough)
		std::string help;
		if (hand->on) help = std::string(hand->fresh ? "B Not now" : "B Put back") + "  L R Turn  X Size  Y Look  A Stick on";
		else if (aimed) help = "B Done  X Take off  A Move";
		else if (ask >= 0) help = "B Back  A Choose";
		else if (pick >= 0) help = std::string("B Done  <> Size  A ") + (has(it->key) ? "Take off" : "Put on");
		else if (carry) help = std::string("B Cancel  A Drop") + (it && it->widget ? "  X Size" : "");
		else if (it)
		{
			if (rested && it->system.empty() && !kinds.empty() && inside.empty()) help = "X Widgets  ";
			else if (rested && sel >= 0 && !it->system.empty()) help = "X Folder  ";
			if (rested && sel >= 0) help += "Y Move  ";
			help += "A " + (it->verb.empty() ? std::string("Open") : it->verb);
		}
		const float right = art->hints(*sky, help, 20) - 16;
		if (it && !hand->on && !aimed)
		{
			const std::string line = note(*it, isFolder(it->key) ? count(it->title) : 0);
			const bool game = !it->system.empty() && it->key[0] != '@';
			Pen p(*sky);
			float x = 20;
			if (game)	// a small clock
			{
				p.box(20, 441, 25, 25, 12.5f, PAPER, 3, 0xffff5f6d);
				p.box(31, 446, 3, 9, 1.5f, 0xffff5f6d);
				p.box(31, 452, 8, 3, 1.5f, 0xffff5f6d);
				x = 54;
			}
			art->text(*sky, art->bold, line, x, 441, 20, game ? INK : SUB, 0, right - x);
		}
	}
	// at rest and already on this canvas: nothing to do (it is copied out as it is)
	const std::string all = std::to_string((size_t)&c) + s.notice + "|" + want;
	const bool moves = sceneStep;
	if (all == topFor && openFor >= 9 && !before && !renewed && !moves) return;
	topFor = openFor >= 9 ? all : "";
	c.px = sky->px;
	const int size = (int)(286 * k);
	sceneW = (int)(430 * k); sceneH = (int)(272 * k);
	// (without movement everything is there at once, the scene too: one picture of it, a fine one)
	if (!live && it && pick < 0 && it->backdrop.empty() && scene != it->key && noScene != it->key && mayHaveBanner(it->key))
	{
		const Banner b = readBanner(it->key);
		(b.empty() ? noScene : scene) = it->key;
		if (!b.empty()) fetch->shown.reset(new Sprite(paintBanner(b, sceneW, sceneH, 0, 2)));
	}
	const bool here = it && it->key == scene && it->backdrop.empty() && fetch->shown;	// (it may have come just now)
	const std::string wants = it && it->backdrop.empty() ? it->key + lookStamp() + std::to_string(size) + (here ? "3" : "") : "";
	sceneStep = false;
	// (the title stays where it is: only the model gives its place to the scene)
	if (here) { model = fetch->shown; modelFor = wants; }
	else if (wants != modelFor)
	{
		before = std::move(model);
		model.reset(wants.empty() ? nullptr : new Sprite(toy(*it, size)));
		modelFor = wants;
		openFor = live ? 0 : 9;
	}
	else if (renewed && it && it->widget) model.reset(new Sprite(toy(*it, size)));
	renewed = false;
	const float high = it && it->widget ? 196 : 202;
	if (before && openFor < .2f)	// the one before goes off to the left
	{
		const float q = 1 - openFor * 5;
		blit(c, *before, (W / 2 - (1 - q) * 170) * k, 202 * k, q, q);
	}
	else before.reset();
	if (model)
	{
		const float in = here && live && sceneFor < .35f ? .88f + .12f * spring(sceneFor / .35f) : 1;
		if (in != 1) blit(c, *model, W / 2 * k, high * k, in, in, std::min(1.f, sceneFor / .12f));
		else if (openFor >= .8f) blit(c, *model, (int)(W / 2 * k) - model->w / 2, (int)(high * k) - model->h / 2);
		else blit(c, *model, W / 2 * k, high * k, spring(openFor * 1.25f), spring(openFor * 1.25f));
	}
	const std::string name = it ? it->title + lookName() + std::to_string(c.w) : "";
	if (name != titleFor || (it && !title))
	{
		titleFor = name;
		title.reset(it ? new Sprite(art->words(art->heavy, it->title, 38, k, INK, W - 60)) : nullptr);
	}
	if (title)
	{
		const float t = spring(openFor / .55f);
		if (openFor >= .55f) blit(c, *title, (int)(W / 2 * k) - title->w / 2, (int)(396 * k) - title->h / 2);
		else blit(c, *title, W / 2 * k, 396 * k, .6f + .4f * t, .4f + .6f * t);
	}
	if (list.empty() && !wide())
	{
		art->text(c, art->heavy, "No games yet", W / 2, 200, 34, INK, 1);
		art->text(c, art->bold, "Put .nds and 3DS files in the roms folder", W / 2, 252, 20, SUB, 1);
	}
	if (s.notice.empty()) return;
	art->news(c, s.notice);
}

// the chosen one's name over it: always there with big tiles, for a moment with small ones
void Home::bubble(Canvas& c)
{
	if (line) return;	// (its name stands over it)
	const bool small = nrows > 2;
	const Item* it = chosen();
	if (!it || carry || down || hand->on || aimed || (small && (!live || hopFor > 1.9f))) return;
	const float o = small ? std::min(1.f, (1.9f - hopFor) / .25f) : 1, k = c.w / W;
	const float size = small ? 21 : 25, w = small ? art->width(art->heavy, it->title, (int)(size * k + .5f)) / k + 40 : 500;
	float x, y;
	middle(sel, x, y);
	const float half = tileH(sel) / 2, tw = std::min(w, 420.f), box = small ? tw : w, h = small ? 46 : nrows == 1 ? 88 : 60;
	const float left = small ? std::max(10.f, std::min(W - 10 - box, x - box / 2)) : (W - box) / 2;
	const bool under = small && slotOf(sel) % nrows == 0;
	const float at = small ? (under ? y + half + 20 : y - half - 20 - h) : nrows == 1 ? 74 : 70;
	Pen p(c);
	const float tail = std::max(left + 24, std::min(left + box - 24, x));
	// (the little tail: rows that get shorter)
	for (int i = 0; i < 11; i++) p.box(tail - 11 + i, under ? at - i - 1 : at + h - 1 + i, 22 - 2 * i, 1.6f, 0, faded(CARD, o));
	p.box(left, at + 2, box, h, 22, faded(EDGE, o));
	p.box(left, at, box, h, 22, faded(CARD, o), 1.5f, faded(EDGE, o));
	art->text(c, art->heavy, it->title, left + box / 2, at + (small ? 9 : nrows == 1 ? 14 : 14), size, faded(INK, o), 1, box - 30);
	if (nrows == 1) art->text(c, art->bold, note(*it, isFolder(it->key) ? count(it->title) : 0), W / 2, at + 50, 18, SUB, 1, box - 30);
}

std::string Home::toolName(const std::string& key) const
{
	if (key == "@widgets") return "Widgets";
	if (key == "@power") return "Power";
	for (const auto* v : {&list, &outer}) for (const Item& i : *v) if (i.key == key) return i.title;
	for (const auto& d : dirs) for (const Item& i : d.second) if (i.key == key) return i.title;
	return "";
}

// what is round the one row of covers: the name over the chosen one, the way out of a folder, the round buttons
void Home::drawLine(Canvas& c)
{
	const float s = c.w / W;
	Pen p(c);
	auto sign = [&](const std::string& name, float x, float y, float size)
	{
		const int n = (int)(size * s + .5f);
		auto have = tiles.find("@sign" + name);
		if (have == tiles.end())
		{
			Sprite one = resized(picture("tool-" + name), n, n);
			if (lookName() == "-night") dim(one);
			have = tiles.emplace("@sign" + name, std::move(one)).first;
		}
		blit(c, have->second, (int)((x - size / 2) * s), (int)((y - size / 2) * s));
	};
	if (!inside.empty())
	{
		sign("home", 34, 22, 34);
		art->text(c, art->heavy, inside, 60, 10, 20, SUB, 0, 340);
	}
	const Item* it = chosen();
	if (it && !carry)
	{
		float x, y;
		middle(sel, x, y);
		const float size = 25, wide_ = std::min(440.f, art->width(art->heavy, it->title, (int)(size * s + .5f)) / s);
		x = std::max(26 + wide_ / 2, std::min(W - 26 - wide_ / 2, x));
		if (!wall.empty()) p.box(x - wide_ / 2 - 14, 43, wide_ + 28, 35, 17, faded(PAPER, .85f));
		art->text(c, art->heavy, it->title, x, 45, size, onTool < 0 ? ACCENT : SUB, 1, 440);
	}
	const float left = W / 2 - ROUND_STEP * tools.size() / 2 + ROUND_STEP / 2;
	for (size_t i = 0; i < tools.size(); i++)
	{
		const float x = left + ROUND_STEP * i;
		const bool on = (int)i == onTool, held = down && downTool == 10 + (int)i;
		const float r = 34;
		if (on) p.box(x - r - 6, ROUND_Y - r - 6, 2 * r + 12, 2 * r + 12, r + 6, 0, 4, ACCENT);
		p.box(x - r, ROUND_Y - r, 2 * r, 2 * r, r, held || on ? PICK : lookName().empty() ? TAB : CARD);
		sign(tools[i].second, x, ROUND_Y, 44);
		if (!on) continue;
		const std::string name = toolName(tools[i].first);
		const float w = art->width(art->heavy, name, (int)(19 * s + .5f)) / s;
		if (!wall.empty()) p.box(x - w / 2 - 12, 418, w + 24, 30, 15, faded(PAPER, .85f));
		art->text(c, art->heavy, name, x, 421, 19, ACCENT, 1);
	}
}

bool Home::setNews(const std::string& key, bool on) { return on ? news.insert(key).second : news.erase(key) > 0; }

// A gold star with a white rim and a glow round it, n pixels wide: something is there to see
static Sprite newsStar(int n)
{
	Sprite s(n, n);
	const float r = n * .3f, deep = .5f;	// (how far the points stand out)
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++)
		{
			const float dx = x + .5f - n / 2.f, dy = y + .5f - n / 2.f, far = std::hypot(dx, dy);
			// one of the ten halves of its points, all alike
			const float step = 3.14159265f / 5;
			float a = std::fmod(std::fabs(std::atan2(dx, -dy)), 2 * step);
			if (a > step) a = 2 * step - a;
			const float px = far * std::cos(a), py = far * std::sin(a), ix = r * deep * std::cos(step), iy = r * deep * std::sin(step);
			const float ex = ix - r, ey = iy, out = ((px - r) * ey - py * ex) / std::hypot(ex, ey);	// how far beyond its edge
			uint32_t q = 0;
			const float glow = std::max(0.f, 1 - far / (n / 2.f));
			auto over_ = [&](uint32_t color, float o) { o = std::min(1.f, std::max(0.f, o)); q = over(q, dimmed(color, (uint32_t)(o * 256))); };
			over_(0xffffd54d, glow * glow * .9f);
			over_(0xffffffff, r * .22f - out + .5f);
			over_(mix(0xffffe07a, 0xffffb020, std::min(1.f, std::max(0.f, dy / r * .5f + .5f))), .5f - out);
			s.px[(size_t)y * n + x] = q;
		}
	return s;
}

void Home::drawBottom(Canvas& c)
{
	const float s = c.w / W;
	const Grid& g = GRID[shape()];
	Pen p(c);
	if (tilesFor != lookStamp() + std::to_string(c.w)) { tiles.clear(); tilesFor = lookStamp() + std::to_string(c.w); }
	const std::string want = tilesFor + std::to_string(shape()) + "|" + inside + "|" + std::to_string(wallNo);
	art->view.read(c.w, c.h);
	if (want != lowFor || !low)
	{
		// the paper and the small buttons
		lowFor = want;
		if (!low || low->w != c.w || low->h != c.h) low.reset(new Canvas(c.w, c.h));
		art->background(*low, art->bottomBg);
		if (!wall.empty())
		{
			// (soft, in the look's own paper: tiles and names are read on it)
			Scenery::stretch(*low, wallLow.empty() ? wall : wallLow);
			for (uint32_t& q : low->px) q = mix(q, PAPER, .5f);
		}
		Pen q(*low);
		if (!line)
		{
		q.box(-30, -30, HOME_W + 30, BAR + 24, 26, TAB);
		q.box(SIZE_X, -30, W - SIZE_X + 30, BAR + 24, 26, TAB);
		auto sign = [&](const std::string& name, float x, float y, float size, float o)
		{
			const int n = (int)(size * s + .5f);
			Sprite one = resized(picture("tool-" + name), n, n);
			if (lookName() == "-night") dim(one);
			blit(*low, one, (int)((x - size / 2) * s), (int)((y - size / 2) * s), o);
		};
		sign("home", HOME_W / 2, 26, 48, 1);
		sign("bigger", (SIZE_X + (SIZE_X + W) / 2) / 2 + 2, 26, 36, nrows == 1 ? .3f : 1);
		sign("smaller", (W + (SIZE_X + W) / 2) / 2 - 2, 26, 36, nrows == 4 ? .3f : 1);
		const float left = (HOME_W + SIZE_X - TOOL_W * tools.size()) / 2;
		if (!inside.empty()) art->text(*low, art->heavy, inside, (HOME_W + SIZE_X) / 2, 13, 23, INK, 1, SIZE_X - HOME_W - 30);
		else for (size_t i = 0; i < tools.size(); i++) sign(tools[i].second, left + TOOL_W * (i + .5f), 28, 50, 1);
		}
	}
	c.px = low->px;
	spots.clear();
	bool big = false;
	const int land = hand->on ? landing(big) : -1;
	if (line) drawLine(c);
	else if (downTool >= 0 && down)
		p.box(downTool == 0 ? 8 : downTool == 1 ? SIZE_X + 4 : downTool == 2 ? (SIZE_X + W) / 2 + 2 : (HOME_W + SIZE_X - TOOL_W * tools.size()) / 2 + TOOL_W * (downTool - 10) + 6, 3,
			downTool == 0 ? HOME_W - 16 : downTool < 3 ? 46 : TOOL_W - 12, 48, 16, faded(ACCENT, .2f));
	const int m = tileRoom(s);
	const float px = (float)(int)(g.size * s + .5f);
	const int cols = columns() + 1, first = (int)(scroll / across());
	for (int col = std::max(0, first - 1); col < std::max(cols, first + g.whole + 2); col++)
		for (int row = 0; row < nrows; row++)
		{
			const int slot = col * nrows + row, i = indexAt(slot);
			if (i >= 0 && i < (int)list.size() && slot != slotOf(i)) continue;	// (the rest of a bigger one)
			float x, y;
			place(slot, x, y);
			if (x > W || x + 2 * across() < 0) continue;
			if (i < 0)
			{
				if (slot) continue;
				auto have = tiles.find("@wide");
				if (have == tiles.end()) have = tiles.emplace("@wide", wideTile(s)).first;
				const Sprite& t = have->second;
				const float hop = sel < 0 && hopFor < .6f ? .94f + .06f * spring(hopFor / .6f) : down && !dragged && indexAt(std::max(0, downSlot)) < 0 && downSlot >= 0 ? .97f : 1;
				if (hop == 1) blit(c, t, (int)(x * s) - m, (int)(y * s) - m);
				else blit(c, t, (int)(x * s) - m + t.w / 2.f, (int)(y * s) - m + t.h / 2.f, hop, hop);
				spots["@wide"] = { (int)(x * s) - m + t.w / 2.f, (int)(y * s) - m + t.h / 2.f, hop, hop };
				continue;
			}
			const bool there = i < (int)list.size() && !list[i].key.empty();
			const bool lands = land >= 0 && !there && (slot == land || (big && (slot == land + 1 || slot == land + nrows || slot == land + nrows + 1)));
			if (!there && !carry && !lands) continue;	// (an empty place is only drawn while there is something to put in it)
			if (!there || (carry && i == sel)) {
				const int ew = there ? (int)(tileW(i) * s + .5f) : (int)px, eh = there ? (int)(tileH(i) * s + .5f) : (int)px;
				const std::string name = "@slot" + std::to_string(ew) + "x" + std::to_string(eh);
				auto slot_ = tiles.find(name);
				if (slot_ == tiles.end())
				{
					Sprite e(ew, eh);
					std::fill(e.px.begin(), e.px.end(), SLOT);
					roundOff(e, px * (line ? .09f : .24f));
					slot_ = tiles.emplace(name, std::move(e)).first;
				}
				blit(c, slot_->second, (int)(x * s), (int)(y * s));
				if (!there || carry) continue;
			}
			auto off = glide.find(list[i].key);
			if (off != glide.end()) { x += off->second.first; y += off->second.second; }
			const Sprite& t = tile(list[i], s);
			float sx = 1, sy = 1;
			if (i == sel && hopFor < .6f) sx = sy = .86f + .14f * spring(hopFor / .6f);
			if (carry && i == hover) sx = sy = 1.12f;
			if (down && !dragged && !carry && downSlot >= 0 && i == indexAt(downSlot)) { sx = 1.04f; sy = .92f; }
			if (sx == 1 && sy == 1) blit(c, t, (int)(x * s) - m, (int)(y * s) - m);
			else blit(c, t, (int)(x * s) - m + t.w / 2.f, (int)(y * s) - m + t.h / 2.f, sx, sy);
			spots[list[i].key] = { (int)(x * s) - m + t.w / 2.f, (int)(y * s) - m + t.h / 2.f, sx, sy };
			if (news.count(list[i].key))
			{
				auto star = tiles.find("@news");
				if (star == tiles.end()) star = tiles.emplace("@news", newsStar((int)(54 * s))).first;
				blit(c, star->second, (int)((x + tileW(i) - 13) * s) - star->second.w / 2, (int)((y + 13) * s) - star->second.h / 2);
			}
		}
	drawStuck(c, "");
	// the ring, and the tile in hand: under the finger, or lifted a little with the buttons
	{
		float x, y;
		place(slotOf(sel), x, y);
		const int w = (int)(tileW(sel) * s + .5f), h = (int)(tileH(sel) * s + .5f);
		const std::string name = "@ring" + std::to_string(w) + "x" + std::to_string(h);
		auto ring = tiles.find(name);
		if (ring == tiles.end()) ring = tiles.emplace(name, makeRing(w, h, s, line ? (int)(px * .33f) : (int)px)).first;
		if (sel >= -(int)wide() && (chosen() || carry) && onTool < 0 && !hand->on && !aimed) blit(c, ring->second, (int)(x * s) - (ring->second.w - w) / 2, (int)(y * s) - (ring->second.h - h) / 2);
		float cx, cy;
		if (!carry && !hand->on && !aimed && corner(cx, cy))	// (something to pull at)
		{
			const float r = sizing ? 15 : 12;
			const uint32_t pull = lookStamp().back() == '#' ? 0xff7a57e0 : mix(ACCENT, 0xff000000, lookName() == "-night" || lookName() == "-cozy" ? .4f : 0);
			p.box(cx - r, cy - r, 2 * r, 2 * r, r, 0xffffffff, 3, pull);
			for (int d = -4; d <= 4; d++) p.box(cx + d * .9f - 1.1f, cy + d * .9f - 1.1f, 2.2f, 2.2f, 1.1f, pull);
			for (int e : {-1, 1}) for (int d = 0; d < 5; d++) { p.box(cx + e * 4.2f - 1.1f - e * d * .9f, cy + e * 4.2f - 1.1f, 2.2f, 2.2f, 1.1f, pull); p.box(cx + e * 4.2f - 1.1f, cy + e * 4.2f - 1.1f - e * d * .9f, 2.2f, 2.2f, 1.1f, pull); }
		}
		if (carry && sel >= 0 && sel < (int)list.size() && !list[sel].key.empty())
		{
			const Sprite& t = tile(list[sel], s);
			const float up = 1 + .1f * spring(hopFor / .5f);
			const float tx = (down ? fingerX : x + tileW(sel) / 2) * s, ty = (down ? fingerY : y + tileH(sel) / 2 - 6) * s;
			blit(c, t, tx, ty, up, up, down ? .93f : .96f);
			spots[list[sel].key] = { tx, ty, up, up };
			drawStuck(c, list[sel].key);
		}
	}
	if (hand->on || aimed) { drawHand(c); return; }
	if (pick < 0) bubble(c);
	if (pick >= 0)
	{
		p.box(0, 0, W, H, 0, faded(PAPER, .97f));
		art->text(c, art->heavy, "Widgets", W / 2, 16, 26, INK, 1);
		const int start = firstRow(pick);
		for (int i = start; i < (int)kinds.size() && i < start + ROWS_SHOWN; i++)
		{
			const float y = 60 + (i - start) * 62.f;
			p.box(90, y, 460, 52, 18, i == pick ? PICK : CARD, i == pick ? 4 : 2, i == pick ? ACCENT : EDGE);
			auto small = tiles.find("@row" + kinds[i].key);
			if (small == tiles.end())
			{
				const auto face = rowFaces.find(kinds[i].key);
				const int n = (int)(38 * s);
				Sprite one(n, n);
				uint32_t a, b;
				colors(kinds[i], a, b);
				std::fill(one.px.begin(), one.px.end(), b);
				if (face != rowFaces.end())
				{
					// (its pixels are multiplied already, and a face is nearly all solid: averaged as they are)
					Picture q;
					q.w = face->second.w; q.h = face->second.h; q.px = face->second.px;
					put(one, resized(q, n, n), 0, 0);
				}
				roundOff(one, 9 * s);
				small = tiles.emplace("@row" + kinds[i].key, std::move(one)).first;
			}
			blit(c, small->second, (int)(103 * s), (int)((y + 7) * s));
			art->text(c, art->heavy, kinds[i].title, 156, y + 12, 21, INK, 0, 232);
			static const char* const SIZES[] = {"Small", "Wide", "Big"};
			p.box(396, y + 10, 98, 32, 16, SLOT, i == pick ? 2 : 0, ACCENT);
			art->text(c, art->bold, SIZES[kinds[i].size], 445, y + 15, 17, INK, 1);
			const bool on = has(kinds[i].key);
			p.box(504, y + 11, 30, 30, 15, on ? ACCENT : SLOT, on ? 0 : 2.5f, EDGE);
			if (on)	// a tick, from small dots along two lines
				for (int d = 0; d <= 24; d++)
				{
					const float t = d / 24.f, u = t < .35f ? 511.5f + t / .35f * 5 : 516.5f + (t - .35f) / .65f * 9.5f, v = t < .35f ? 26 + t / .35f * 5 : 31 - (t - .35f) / .65f * 10.5f;
					p.box(u - 1.7f, y + v - 1.7f, 3.4f, 3.4f, 1.7f, ON_ACCENT);
				}
		}
		if ((int)kinds.size() > ROWS_SHOWN)	// how far down one is
		{
			const float all = 6 * 62 - 10, one = all * ROWS_SHOWN / kinds.size();
			p.box(564, 60, 6, all, 3, TRACK);
			p.box(564, 60 + (all - one) * start / (kinds.size() - ROWS_SHOWN), 6, one, 3, ACCENT);
		}
		return;
	}
	if (ask < 0) return;
	p.box(0, 0, W, H, 0, faded(PAPER, .97f));
	art->text(c, art->heavy, "Put " + list[sel].title + " into", W / 2, 18, 23, INK, 1, W - 60);
	const int start = firstRow(ask);
	for (int i = start; i < (int)choices.size() && i < start + ROWS_SHOWN; i++)
	{
		const float y = 60 + (i - start) * 62.f;
		p.box(120, y, 400, 52, 18, i == ask ? PICK : CARD, i == ask ? 4 : 2, i == ask ? ACCENT : EDGE);
		art->text(c, art->heavy, choices[i] == "+" ? "New folder" : choices[i].empty() ? "Home screen" : choices[i], W / 2, y + 12, 22, INK, 1, 370);
	}
}

}
