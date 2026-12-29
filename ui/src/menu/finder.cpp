#include "finder.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>

namespace menu {

using namespace aurora;

namespace {

const int SHOWN = 5, FLIPS = 14;
const float BAR = 54, ROW_Y = 66, ROW_STEP = 81, ROW_H = 74, ROW_X = 12, ROW_W = 616, STAR_W = 70;
// along the top: the three lists and the dice
struct Tab { float x, w; const char* name; };
const Tab TABS[] = { { 112, 126, "Recent" }, { 246, 152, "Favourites" }, { 406, 126, "Search" } };
const float DICE_X = 548, DICE_W = 80;

const std::vector<std::vector<std::string>>& letters()
{
	static const std::vector<std::vector<std::string>> all = { { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" }, { "q", "w", "e", "r", "t", "z", "u", "i", "o", "p" },
		{ "a", "s", "d", "f", "g", "h", "j", "k", "l" }, { "y", "x", "c", "v", "b", "n", "m" }, { "Space", "Delete", "Show" } };
	return all;
}
void keyBox(int r, int c, float& x, float& y, float& w, float& h)
{
	const int n = (int)letters()[(size_t)r].size();
	w = (W - 24) / n - 6; h = 60;
	x = 12 + c * (W - 24) / n + 3; y = 134 + r * 68.f;
}

int tabOf(Finder::View v) { return v == Finder::Recent ? 0 : v == Finder::Favourites ? 1 : v == Finder::Surprise ? -1 : 2; }

// the letters of Europe without what is on, under or through them; 0 for one that isn't of those
const char* bare(uint32_t c)
{
	static const char* const LATIN[64] = { "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i", "d", "n", "o", "o", "o", "o", "o", " ", "o", "u", "u", "u", "u", "y", "th", "ss",
		"a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i", "d", "n", "o", "o", "o", "o", "o", " ", "o", "u", "u", "u", "u", "y", "th", "y" };
	if (c >= 0xc0 && c <= 0xff) return LATIN[c - 0xc0];
	struct Range { uint32_t last; const char* to; };
	static const Range MORE[] = { { 0x105, "a" }, { 0x10d, "c" }, { 0x111, "d" }, { 0x11b, "e" }, { 0x123, "g" }, { 0x127, "h" }, { 0x131, "i" }, { 0x133, "ij" }, { 0x135, "j" }, { 0x138, "k" }, { 0x142, "l" },
		{ 0x14b, "n" }, { 0x151, "o" }, { 0x153, "oe" }, { 0x159, "r" }, { 0x161, "s" }, { 0x167, "t" }, { 0x173, "u" }, { 0x175, "w" }, { 0x178, "y" }, { 0x17e, "z" }, { 0x17f, "s" } };
	if (c >= 0x100 && c <= 0x17f) for (const Range& r : MORE) if (c <= r.last) return r.to;
	return nullptr;
}

}

std::string agoOf(long when, long now)
{
	const long ago = (now - when) / 60;
	return when <= 0 || ago < 0 || ago > 60 * 24 * 365 ? "" : ago < 10 ? "Just now" : ago < 60 ? std::to_string(ago) + " min ago" :
		ago < 60 * 24 ? std::to_string(ago / 60) + " h ago" : ago < 60 * 48 ? "Yesterday" : std::to_string(ago / 60 / 24) + " days ago";
}

std::string plainName(const std::string& name)
{
	std::string out;
	for (size_t i = 0; i < name.size();)
	{
		const unsigned char ch = (unsigned char)name[i];
		if (ch < 0x80)
		{
			i++;
			if (isalnum(ch)) out += (char)tolower(ch);
			else if (ch != '\'' && !out.empty() && out.back() != ' ') out += ' ';	// (Link's is links)
			continue;
		}
		const size_t from = i++;
		while (i < name.size() && ((unsigned char)name[i] & 0xc0) == 0x80) i++;
		const std::string one = name.substr(from, i - from);
		const std::vector<uint32_t> p = points(one);
		const uint32_t c = p.empty() ? 0 : p[0];
		if (c >= 0x300 && c < 0x370) continue;	// an accent by itself, as a Mac writes them in file names
		if (c == 0x2019) continue;		// (the curly one of Link's)
		if (const char* b = bare(c)) { if (*b != ' ' || (!out.empty() && out.back() != ' ')) out += b; }
		else if (c < 0xc0 || (c >= 0x2000 && c < 0x2070) || c == 0x3000) { if (!out.empty() && out.back() != ' ') out += ' '; }
		else out += one;	// (another script: as it is)
	}
	while (!out.empty() && out.back() == ' ') out.pop_back();
	return out;
}

int fits(const std::string& name, const std::string& typed)
{
	if (typed.empty()) return -1;
	if (!name.compare(0, typed.size(), typed)) return 0;
	const std::string in = " " + name;
	bool words = true, inside = true;
	for (size_t i = 0; i < typed.size();)
	{
		size_t end = typed.find(' ', i);
		if (end == std::string::npos) end = typed.size();
		const std::string word = typed.substr(i, end - i);
		if (in.find(" " + word) == std::string::npos) words = false;
		if (in.find(word) == std::string::npos) inside = false;
		i = end + 1;
	}
	if (words) return 1;
	if (inside) return 2;
	auto close = [](std::string s) { s.erase(std::remove(s.begin(), s.end(), ' '), s.end()); return s; };
	return close(name).find(close(typed)) != std::string::npos ? 3 : -1;
}

Finder::Finder(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)), dice(std::random_device{}()) {}
Finder::~Finder() = default;

int Finder::current() const { return at == Surprise ? now_ : sel >= 0 && sel < (int)list.size() ? list[(size_t)sel] : -1; }
std::string Finder::chosen() const { const int i = current(); return i < 0 ? "" : all[(size_t)i].key; }

std::vector<std::string> Finder::shown() const
{
	std::vector<std::string> out;
	for (int i : list) out.push_back(all[(size_t)i].key);
	return out;
}

void Finder::games(const std::vector<const Item*>& games)
{
	const std::string was = chosen(), wasLast = last >= 0 ? all[(size_t)last].key : "";
	const std::map<std::string, long> when = sys.playedWhen();
	stars = sys.favourites();
	all.clear(); icons.clear(); cards.clear();
	now_ = last = -1;
	left = 0; down = false;
	for (const Item* it : games)
	{
		const auto w = when.find(it->key);
		if (it->key == was) now_ = (int)all.size();
		if (it->key == wasLast) last = (int)all.size();
		all.push_back({ it, it->key, plainName(it->title), w == when.end() ? 0 : w->second });
	}
	if (at == Surprise && now_ < 0) at = before;	// (that game is gone)
	fill();
	// the list as it is now, with the same game chosen; the one just played is the first of the recent ones
	for (size_t i = 0; i < list.size(); i++) if (at != Recent && all[(size_t)list[i]].key == was) sel = (int)i;
	show();
}

void Finder::open(View v)
{
	at = v;
	if (v == Typing) { text.clear(); row = 1; col = 0; }
	left = 0; go = down = false;
	sel = top = 0;
	fill();
}

bool Finder::starred(const std::string& key) const { return std::find(stars.begin(), stars.end(), key) != stars.end(); }

void Finder::star(int game)
{
	if (game < 0) return;
	const std::string key = all[(size_t)game].key;
	sys.setFavourite(key, !starred(key));
	stars = sys.favourites();
	if (at == Favourites) { fill(); show(); }
}

// what the list that is up has in it
void Finder::fill()
{
	list.clear();
	if (at == Recent)
	{
		for (int i = 0; i < (int)all.size(); i++) if (all[(size_t)i].when > 0 || all[(size_t)i].item->seconds > 0) list.push_back(i);
		std::stable_sort(list.begin(), list.end(), [&](int a, int b)
		{
			const Game &x = all[(size_t)a], &y = all[(size_t)b];
			return x.when != y.when ? x.when > y.when : x.item->seconds > y.item->seconds;
		});
	}
	else if (at == Favourites)
	{
		for (const std::string& key : stars)
			for (int i = 0; i < (int)all.size(); i++) if (all[(size_t)i].key == key) { list.push_back(i); break; }
	}
	else if (at == Typing || at == Results)
	{
		const std::string want = plainName(text);
		std::vector<std::pair<int, int>> found;
		for (int i = 0; i < (int)all.size(); i++) { const int f = fits(all[(size_t)i].plain, want); if (f >= 0) found.push_back({ f, i }); }
		std::stable_sort(found.begin(), found.end(), [&](const std::pair<int, int>& a, const std::pair<int, int>& b)
		{
			return a.first != b.first ? a.first < b.first : all[(size_t)a.second].plain < all[(size_t)b.second].plain;
		});
		for (const auto& f : found) list.push_back(f.second);
	}
	show();
}

void Finder::show()
{
	sel = std::max(0, std::min(sel, (int)list.size() - 1));
	top = std::max(0, std::min({ top, sel, (int)list.size() - SHOWN }));
	top = std::max(top, sel - SHOWN + 1);
}

// to the list beside this one, round and round
void Finder::turn(int by)
{
	const int n = tabOf(at == Surprise ? before : at);
	open(std::array<View, 3>{ Recent, Favourites, Typing }[(size_t)((n + by + 3) % 3)]);
}

// ---- the dice ----

void Finder::flip()
{
	std::vector<int> of;
	for (int i = 0; i < (int)all.size(); i++) if (all[(size_t)i].item->group != "Apps") of.push_back(i);
	// no picture twice running, and at the end not the game of the time before
	auto drop = [&](int i) { const auto it = std::find(of.begin(), of.end(), i); if (it != of.end() && of.size() > 1) of.erase(it); };
	if (left <= 1) drop(last);
	drop(now_);
	now_ = of.empty() ? -1 : of[dice() % of.size()];
	flipped++; since = 0;
	if (left > 0) left--;
	if (!left) last = now_;
}

void Finder::throwDice()
{
	if (at != Surprise) before = at == Results ? Results : at;
	at = Surprise;
	list.clear();
	int games = 0;
	for (const Game& g : all) games += g.item->group != "Apps";
	left = games > 1 ? FLIPS : 1;
	next = -1;
	if (games <= 1) flip();
}

bool Finder::tick(double now)
{
	const double step = clock < 0 ? 0 : std::min(.1, std::max(0., now - clock));
	clock = now;
	if (at != Surprise) return false;
	const bool moves = left > 0 || since < 1;
	since += step;
	if (left > 0 && (next < 0 || now >= next))
	{
		flip();
		const float t = 1 - (float)left / FLIPS;	// quick at first, then slower and slower
		next = now + .05 + .32 * t * t * t;
	}
	return moves;
}

// ---- what is pressed ----

void Finder::type(int r, int c)
{
	row = r; col = c;
	const std::string& k = letters()[(size_t)r][(size_t)c];
	if (k == "Show") { start(); return; }
	if (k == "Delete") { if (!text.empty()) text.pop_back(); }
	else if (text.size() < 24) text += k == "Space" ? (text.empty() || text.back() == ' ' ? "" : " ") : k;
	sel = top = 0;
	fill();
}

void Finder::start()
{
	if (at == Typing && !list.empty()) { at = Results; sel = top = 0; show(); }
}

bool Finder::key(Key k)
{
	if (at == Surprise)
	{
		if (left > 0 && (k == Key::A || k == Key::B)) { left = 1; flip(); return true; }	// (nobody has to wait for it)
		if (left > 0 && k == Key::X) return true;
		if (k == Key::X) throwDice();
		else if (k == Key::Y) star(now_);
		else if (k == Key::A) go = now_ >= 0;
		else if (k == Key::L || k == Key::R) turn(k == Key::L ? -1 : 1);
		else if (k == Key::B)
		{
			const std::string was = chosen();
			at = before; fill();
			for (size_t i = 0; i < list.size(); i++) if (all[(size_t)list[i]].key == was) sel = (int)i;
			show();
		}
		return true;
	}
	if (k == Key::X) { throwDice(); return true; }
	if (k == Key::L || k == Key::R) { turn(k == Key::L ? -1 : 1); return true; }
	if (at == Typing)
	{
		const auto& keys = letters();
		const int was = (int)keys[(size_t)row].size();
		if (k == Key::B) { if (text.empty()) return false; type(4, 1); row = 1; col = 0; return true; }
		if (k == Key::Left) col = (col + was - 1) % was;
		if (k == Key::Right) col = (col + 1) % was;
		if (k == Key::Up || k == Key::Down)
		{
			// to the key that lies under this one, whatever the rows' lengths
			row = (row + (k == Key::Up ? 4 : 1)) % 5;
			const int n = (int)keys[(size_t)row].size();
			col = std::min(n - 1, (int)((col + .5f) * n / was));
		}
		if (k == Key::A) type(row, col);
		return true;
	}
	if (k == Key::B) { if (at == Results) { at = Typing; fill(); return true; } return false; }
	if (k == Key::Up) sel--;
	if (k == Key::Down) sel++;
	if (k == Key::Left) sel -= SHOWN;
	if (k == Key::Right) sel += SHOWN;
	show();
	if (k == Key::A) go = current() >= 0;
	if (k == Key::Y) star(current());
	return true;
}

bool Finder::touchDown(float x, float y)
{
	down = true; dragged = false;
	downX = x; downY = y; downTop = top;
	return true;
}

void Finder::touchMove(float, float y)
{
	if (!down || at == Typing || at == Surprise || downY < BAR) return;
	if (std::fabs(y - downY) > 14) dragged = true;
	if (!dragged) return;
	top = std::max(0, std::min((int)list.size() - SHOWN, downTop + (int)std::lround((downY - y) / ROW_STEP)));
	sel = std::max(top, std::min(top + SHOWN - 1, sel));	// (the chosen one stays in view)
}

bool Finder::touchUp(float x, float y)
{
	if (!down) return true;
	down = false;
	if (dragged) return true;
	if (y < BAR && downY < BAR)
	{
		if (x < 104) return false;
		for (int i = 0; i < 3; i++)
			if (x >= TABS[i].x && x < TABS[i].x + TABS[i].w) open(std::array<View, 3>{ Recent, Favourites, Typing }[(size_t)i]);
		if (x >= DICE_X && !left) throwDice();
		return true;
	}
	if (at == Typing)
	{
		for (int r = 0; r < 5; r++) for (int c = 0; c < (int)letters()[(size_t)r].size(); c++)
		{
			float bx, by, w, h;
			keyBox(r, c, bx, by, w, h);
			if (x >= bx - 3 && x < bx + w + 3 && y >= by - 4 && y < by + h + 4) { type(r, c); return true; }
		}
		return true;
	}
	if (at == Surprise)
	{
		if (left > 0) key(Key::A);
		else if (y >= 90 && y < 250) key(Key::A);
		else if (y >= 266 && y < 346) key(Key::X);
		else if (y >= 362 && y < 442) key(Key::Y);
		return true;
	}
	const int i = y < ROW_Y ? -1 : top + (int)((y - ROW_Y) / ROW_STEP);
	if (i < 0 || i >= (int)list.size() || i >= top + SHOWN) return true;
	if (x >= ROW_X + ROW_W - STAR_W) { star(list[(size_t)i]); return true; }
	if (i == sel) go = true;	// (the first tap chooses, the next one plays)
	sel = i;
	return true;
}

// ---- drawing ----

const Sprite& Finder::icon(const Item& it, int px)
{
	const std::string name = it.key + "#" + std::to_string(px);
	const auto have = icons.find(name);
	if (have != icons.end()) return have->second;
	if (icons.size() > 60) icons.clear();
	Sprite s(px, px);
	if (!it.icon.empty()) s = resized(it.icon, px, px);
	else
	{
		uint32_t a, b;
		colorsOf(it.icon, it.key, a, b);
		std::fill(s.px.begin(), s.px.end(), b);
		const size_t first = it.title.empty() ? 0 : 1;
		size_t n = first;
		while (n < it.title.size() && ((unsigned char)it.title[n] & 0xc0) == 0x80) n++;
		const int size = px / 2;
		Canvas c(px, px);
		std::fill(c.px.begin(), c.px.end(), b);
		// (text() counts in the units of a whole screen)
		const float k = c.w / W;
		art->text(c, art->heavy, it.title.substr(0, n), W / 2, (px - size * 1.36f) / 2 / k, size / k, 0xff3a2f66, 1);
		s.px = c.px;
	}
	roundOff(s, px * .2f);
	return icons[name] = std::move(s);
}

// a game in a row: its picture, its name, what it runs on and how long and when it was played
void Finder::line(Canvas& c, int game, float y, bool chosen, bool withStar)
{
	const float k = c.w / W;
	const Game& g = all[(size_t)game];
	Pen p(c);
	p.box(ROW_X, y, ROW_W, ROW_H, 20, chosen ? PICK : CARD, chosen ? 4 : 2, chosen ? ACCENT : EDGE);
	blit(c, icon(*g.item, (int)(54 * k + .5f)), (int)((ROW_X + 11) * k), (int)((y + 10) * k));
	const std::string ago = agoOf(g.when, (long)time(nullptr));
	const float right = ROW_X + ROW_W - (withStar ? STAR_W : 18), side = ago.empty() ? 0 : art->width(art->bold, ago, (int)(17 * k + .5f)) / k + 14;
	art->text(c, art->heavy, g.item->title, ROW_X + 80, y + 9, 22, INK, 0, right - ROW_X - 84);
	std::string what = g.item->system;
	if (g.item->seconds >= 60) what += ", " + playTime(g.item->seconds);
	art->text(c, art->bold, what, ROW_X + 80, y + 40, 17, SUB, 0, right - ROW_X - 84 - side);
	if (!ago.empty()) art->text(c, art->bold, ago, right - 4, y + 40, 17, SUB, 2);
	if (!withStar) return;
	const int n = (int)(40 * k + .5f);
	const std::string name = "star" + std::to_string(n);
	if (!icons.count(name)) icons[name] = resized(image(art->dir + "/home/tool-star.png"), n, n);
	blit(c, icons[name], (int)((right + 14) * k), (int)((y + 17) * k), starred(g.key) ? 1 : .2f);
}

void Finder::drawTop(Canvas& c, const Status& s)
{
	const float k = c.w / W;
	const int game = current();
	if (at == Typing || game < 0)
	{
		art->scene(c, "find", s);
		if (at == Typing && !list.empty())
		{
			const int n = (int)list.size();
			art->text(c, art->heavy, n == 1 ? "1 game" : std::to_string(n) + " games", 22, 52, 24, INK);
			for (int i = 0; i < std::min(4, n); i++) line(c, list[(size_t)i], 92 + i * 82.f, false, false);
			if (s.notice.empty()) art->hints(c, "START Show them", 20); else art->news(c, s.notice);
			return;
		}
		art->show(c, "find", W / 2, 178, 210);
		const std::string head = at == Typing ? plainName(text).empty() ? "Which game?" : "Nothing found" : at == Favourites ? "No favourites yet" : at == Surprise ? "No games yet" : at == Results ? "Nothing found" : "Nothing played yet";
		const std::string say = at == Typing ? plainName(text).empty() ? "A few letters of its name are enough" : "No game has that in its name" : at == Favourites ? "Press Y on a game, or tap its star" :
			at == Surprise ? "Put some on the card first" : at == Results ? "B goes back to the letters" : "Play something and it will be here";
		art->text(c, art->heavy, head, W / 2, 306, 38, INK, 1, W - 60);
		art->text(c, art->bold, say, W / 2, 364, 21, INK, 1, W - 60);
		if (!s.notice.empty()) art->news(c, s.notice);
		return;
	}
	const Item& it = *all[(size_t)game].item;
	uint32_t a, b;
	colorsOf(it.icon, it.key, a, b);
	art->view.compose(c, a, b);
	groundShadow(c);
	art->status(c, s);
	if (cards.size() > 8 || (!cards.empty() && cards.begin()->second.w != (int)(286 * k))) cards.clear();
	if (!cards.count(it.key)) cards[it.key] = card ? card(it, (int)(286 * k)) : Sprite((int)(286 * k), (int)(286 * k));
	const Sprite& model = cards[it.key];
	// while the dice rolls each one hops a little; the one it stays on lands as a tile does on the home screen
	const float t = at != Surprise || since >= .8 ? 1 : left > 0 ? .9f + .1f * std::min(1.f, (float)since / .08f) : .7f + .3f * spring((float)since * 1.25f);
	if (t == 1) blit(c, model, (int)(W / 2 * k) - model.w / 2, (int)(202 * k) - model.h / 2);
	else blit(c, model, W / 2 * k, 202 * k, t, t);
	const Sprite name = art->words(art->heavy, it.title, 38, k, INK, W - 60);
	blit(c, name, (int)(W / 2 * k) - name.w / 2, (int)(396 * k) - name.h / 2);
	if (!s.notice.empty()) { art->news(c, s.notice); return; }
	if (left > 0) return;
	const float right = art->hints(c, std::string(at == Surprise ? "X Again  " : "") + "Y " + (starred(it.key) ? "Take the star off" : "Favourite") + "  A Play", 20) - 16;
	art->text(c, art->bold, it.system, 20, 441, 20, INK, 0, right - 20);
}

void Finder::draw(Canvas& upper, Canvas& lower, const Status& s)
{
	const std::string want = lookStamp() + std::to_string(upper.w) + "x" + std::to_string(lower.w);
	if (want != madeFor) { icons.clear(); cards.clear(); madeFor = want; }
	drawTop(upper, s);

	const float k = lower.w / W;
	art->background(lower, art->bottomBg);
	Pen p(lower);
	auto sign = [&](const char* name, float x, float y, float size, float alpha = 1)
	{
		const int n = (int)(size * k + .5f);
		const std::string as = name + std::to_string(n);
		if (!icons.count(as)) icons[as] = resized(image(art->dir + "/home/tool-" + name + ".png"), n, n);
		blit(lower, icons[as], (int)(x * k) - n / 2, (int)(y * k) - n / 2, alpha);
	};
	p.box(-30, -30, 128, 82, 26, TAB);
	sign("home", 49, 25, 46);
	for (int i = 0; i < 3; i++)
	{
		const bool on = i == tabOf(at);
		p.box(TABS[i].x, 6, TABS[i].w, 42, 21, on ? ACCENT : TAB);
		art->text(lower, art->heavy, TABS[i].name, TABS[i].x + TABS[i].w / 2, 14, 19, on ? ON_ACCENT : INK, 1);
	}
	p.box(DICE_X, 6, DICE_W, 42, 21, at == Surprise ? ACCENT : TAB);
	sign("dice", DICE_X + DICE_W / 2, 27, 38);

	if (at == Typing)
	{
		p.box(12, 66, W - 24, 58, 22, CARD, 2, EDGE);
		sign("find", 44, 95, 38);
		art->text(lower, art->heavy, text.empty() ? "Type a name" : text + "_", 76, 77, 26, text.empty() ? SUB : INK, 0, W - 110);
		const auto& keys = letters();
		for (int r = 0; r < (int)keys.size(); r++)
			for (int i = 0; i < (int)keys[(size_t)r].size(); i++)
			{
				float x, y, w, h;
				keyBox(r, i, x, y, w, h);
				const bool on = r == row && i == col, last_ = r == 4 && i == 2, off = last_ && list.empty();
				p.box(x, y, w, h, 15, last_ && !off ? ACCENT : on ? PICK : CARD, on ? 4 : 1, on ? last_ && !off ? INK : ACCENT : EDGE);
				art->text(lower, art->heavy, keys[(size_t)r][(size_t)i], x + w / 2, y + (r == 4 ? 17 : 14), r == 4 ? 20 : 25, off ? SUB : last_ ? ON_ACCENT : INK, 1);
			}
		return;
	}
	if (at == Surprise)
	{
		const bool still = left <= 0 && now_ >= 0;
		p.box(60, 90, W - 120, 160, 34, still ? ACCENT : CARD, still ? 0 : 2, EDGE);
		if (still) art->text(lower, art->heavy, "Play it", W / 2, 142, 40, ON_ACCENT, 1);
		else sign("dice", W / 2, 170, 96);
		const char* const names[2] = { "Another one", now_ >= 0 && still && starred(all[(size_t)now_].key) ? "Take the star off" : "Favourite" };
		for (int i = 0; i < 2; i++)
		{
			p.box(60, 266 + i * 96.f, W - 120, 80, 26, CARD, 2, EDGE);
			sign(i ? "star" : "dice", 116, 306 + i * 96.f, 48, still ? 1 : .35f);
			art->text(lower, art->heavy, names[i], W / 2, 290 + i * 96.f, 24, still ? INK : SUB, 1);
		}
		return;
	}
	for (int i = top; i < (int)list.size() && i < top + SHOWN; i++) line(lower, list[(size_t)i], ROW_Y + (i - top) * ROW_STEP, i == sel, true);
	if (list.empty()) art->text(lower, art->bold, at == Favourites ? "Your favourites come here" : "The games you play come here", W / 2, 240, 22, SUB, 1, W - 60);
}

}
