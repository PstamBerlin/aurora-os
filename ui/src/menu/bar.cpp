#include "bar.h"
#include <algorithm>
#include <sstream>

namespace menu {

using namespace aurora;

namespace {

struct App { const char *key, *picture, *name; };
const App APPS[] = {
	{ "@consoles", "consoles", "Consoles" }, { "@buddies", "buddies", "Starfolks" }, { "@friends", "friends", "Friends" }, { "@settings", "settings", "Settings" },
	{ "@plaza", "plaza", "Plaza" }, { "@files", "files", "Files" }, { "@mail", "mail", "Mail" }, { "@media", "media", "Media player" },
	{ "@badges", "badges", "Achievements" }, { "@find", "find", "Find a game" }, { "@stickers", "stickers", "Stickers" }, { "@widgets", "widgets", "Widgets" }, { "@power", "power", "Power" }, { "", "", "Nothing" } };
const int NAPPS = (int)(sizeof APPS / sizeof *APPS), COLS = 5;
// (the Plaza is where Meetwork will bring the people you pass by)
const char USUAL[] = "consoles,buddies,friends,settings,plaza";
const float PLACE_X = 16, PLACE_W = 112, PLACE_STEP = 124, PLACE_Y = 16, PLACE_H = 84;
const float APP_X = 9, APP_W = 121, APP_STEP_X = 125, APP_Y = 130, APP_H = 104, APP_STEP_Y = 114;

const App* app(const std::string& key) { for (const App& a : APPS) if (key == a.key) return &a; return nullptr; }

}

Bar::Bar(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)) {}
Bar::~Bar() = default;

std::vector<std::string> Bar::kept() const
{
	std::vector<std::string> out;
	std::istringstream words(sys.setting("top_buttons", USUAL));
	for (std::string w; std::getline(words, w, ',') && (int)out.size() < PLACES;) out.push_back(app("@" + w) ? "@" + w : "");
	out.resize(PLACES);
	return out;
}

std::vector<std::pair<std::string, std::string>> Bar::buttons(const std::vector<std::string>& apps) const
{
	std::vector<std::pair<std::string, std::string>> out;
	for (const std::string& k : kept()) if (!k.empty() && std::find(apps.begin(), apps.end(), k) != apps.end()) out.push_back({ k, app(k)->picture });
	return out;
}

void Bar::open(const std::vector<std::string>& apps, int place)
{
	now = kept();
	all.clear();
	for (int i = 0; i < NAPPS; i++) if (!*APPS[i].key || std::find(apps.begin(), apps.end(), APPS[i].key) != apps.end()) all.push_back(i);
	at = std::max(0, std::min(PLACES - 1, place));
	pick = 0; below = false;
}

// an app that has a place already changes places with the one that was here
void Bar::put(int choice)
{
	const std::string key = APPS[all[(size_t)choice]].key;
	if (!key.empty()) for (std::string& other : now) if (other == key) other = now[(size_t)at];
	now[(size_t)at] = key;
	std::string line;
	for (const std::string& k : now) line += (line.empty() ? "" : ",") + (k.empty() ? "none" : k.substr(1));
	sys.setSetting("top_buttons", line);
}

bool Bar::key(Key k)
{
	const int n = (int)all.size();
	if (k == Key::Y) { sys.setSetting("top_buttons", USUAL); now = kept(); return true; }
	if (!below)
	{
		if (k == Key::B) return false;
		if (k == Key::Left) at = std::max(0, at - 1);
		if (k == Key::Right) at = std::min(PLACES - 1, at + 1);
		if (k == Key::Down || k == Key::A)
		{
			below = true; pick = 0;
			for (int i = 0; i < n; i++) if (now[(size_t)at] == APPS[all[(size_t)i]].key) pick = i;
		}
		return true;
	}
	if (k == Key::B || (k == Key::Up && pick < COLS)) { below = false; return true; }
	if (k == Key::Left) pick = std::max(0, pick - 1);
	if (k == Key::Right) pick = std::min(n - 1, pick + 1);
	if (k == Key::Up) pick -= COLS;
	if (k == Key::Down && pick / COLS < (n - 1) / COLS) pick = std::min(n - 1, pick + COLS);
	if (k == Key::A) { put(pick); below = false; }
	return true;
}

void Bar::tap(float x, float y)
{
	for (int i = 0; i < PLACES; i++)
		if (y >= PLACE_Y && y < PLACE_Y + PLACE_H && x >= PLACE_X + i * PLACE_STEP && x < PLACE_X + i * PLACE_STEP + PLACE_W) { at = i; below = false; }
	for (int i = 0; i < (int)all.size(); i++)
	{
		const float ax = APP_X + i % COLS * APP_STEP_X, ay = APP_Y + i / COLS * APP_STEP_Y;
		if (x >= ax && x < ax + APP_W && y >= ay && y < ay + APP_H) { put(i); below = false; }
	}
}

void Bar::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	art->scene(top, "settings", s);
	art->show(top, "set-look", W / 2, 158, 132);
	art->text(top, art->heavy, "Quick buttons", W / 2, 272, 42, INK, 1);
	art->text(top, art->bold, below ? "Which one goes there?" : "Choose a place, then what goes there", W / 2, 336, 21, INK, 1, W - 60);
	if (s.notice.empty()) art->hints(top, below ? "B Not now     A Take it" : "Y The usual ones     A Change"); else art->news(top, s.notice);

	const float k = bottom.w / W;
	art->background(bottom, art->bottomBg);
	Pen p(bottom);
	auto sign = [&](const App* a, float x, float y, float size)
	{
		if (!a || !*a->key) { p.box(x - 14, y - 2.5f, 28, 5, 2.5f, SUB); return; }
		const int n = (int)(size * k + .5f);
		blit(bottom, resized(image(art->dir + "/home/tool-" + a->picture + ".png"), n, n), (int)(x * k) - n / 2, (int)(y * k) - n / 2);
	};
	for (int i = 0; i < PLACES; i++)
	{
		const float x = PLACE_X + i * PLACE_STEP;
		const bool on = i == at;
		p.box(x, PLACE_Y, PLACE_W, PLACE_H, 26, on ? PICK : TAB, on ? 4 : 0, ACCENT);
		sign(app(now[(size_t)i]), x + PLACE_W / 2, PLACE_Y + PLACE_H / 2, 62);
	}
	for (int i = 0; i < (int)all.size(); i++)
	{
		const App& a = APPS[all[(size_t)i]];
		const float x = APP_X + i % COLS * APP_STEP_X, y = APP_Y + i / COLS * APP_STEP_Y;
		const bool on = below && i == pick;
		p.box(x, y, APP_W, APP_H, 22, on ? PICK : CARD, on ? 4 : 2, on ? ACCENT : EDGE);
		sign(&a, x + APP_W / 2, y + 40, 54);
		art->text(bottom, art->heavy, a.name, x + APP_W / 2, y + 72, 16, INK, 1, APP_W - 4);
	}
}

}
