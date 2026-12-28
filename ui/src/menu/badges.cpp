#include "badges.h"
#include <algorithm>
#include <set>
#include "../aurora/draw.h"

namespace menu {

using namespace aurora;

namespace {

const int COLS = 5;
const float SIZE = 92, LEFT = 30, STEP_X = 122, TOP = 66, STEP_Y = 138, BAR = 52;
const long MINUTE = 60, HOUR = 3600;

// the console a game is for: its folder in roms/, "" for one that is none (apps, and the games Starlight brings)
std::string consoleOf(const std::string& game)
{
	const size_t at = game.rfind("/roms/");
	if (at == std::string::npos) return "";
	const std::string rest = game.substr(at + 6);
	const size_t slash = rest.find('/');
	return slash == std::string::npos ? "" : rest.substr(0, slash);
}

std::string howLong(long seconds)
{
	if (seconds < HOUR) return std::to_string(seconds / MINUTE) + " min";
	return std::to_string(seconds / HOUR) + " h" + (seconds % HOUR >= MINUTE ? " " + std::to_string(seconds % HOUR / MINUTE) + " min" : "");
}

std::string shown(const std::string& date)	// "2026-12-28" as "28 Dec 2026"
{
	static const char* const MONTHS[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
	int y, m, d;
	if (sscanf(date.c_str(), "%d-%d-%d", &y, &m, &d) != 3 || m < 1 || m > 12) return date;
	return std::to_string(d) + " " + MONTHS[m - 1] + " " + std::to_string(y);
}

}

int streakOf(const std::vector<PlayDay>& days, long today)
{
	int n = 0;
	long next = today;
	for (size_t i = days.size(); i-- > 0;)
	{
		if (days[i].number > today) continue;	// (the clock was wrong once)
		if (next - days[i].number > 2) break;
		next = days[i].number;
		n++;
	}
	return n;
}

std::vector<Badge> badges(const std::map<std::string, long>& played, const std::vector<PlayDay>& days, long today, int buddies)
{
	long all = 0, longest = 0, games = 0, ours = 0;
	std::set<std::string> consoles;
	for (const auto& g : played)
	{
		const std::string console = consoleOf(g.first);
		if (console == "ports" || g.second < MINUTE) continue;	// (an app, or a game only looked at)
		all += g.second;
		longest = std::max(longest, g.second);
		games++;
		if (!console.empty()) consoles.insert(console);
		if (g.first.find("/share/aurora/games/") != std::string::npos) ours = 1;
	}
	long count = 0, rest = 0, little = 0, last = 0;
	for (const PlayDay& d : days)
	{
		if (d.number > today) continue;
		if (count) rest = std::max(rest, d.number - last);
		// (today may still get longer)
		if (d.number < today && d.seconds >= 5 * MINUTE && d.seconds <= 20 * MINUTE) little = 1;
		last = d.number;
		count++;
	}
	return {
		{ "first", "First game", "Play your first game", games, 1, false, "" },
		{ "hour", "Warmed up", "Play for one hour in all", all, HOUR, true, "" },
		{ "ten", "Ten hours", "Play for ten hours in all", all, 10 * HOUR, true, "" },
		{ "friend", "Old friend", "Spend five hours with one game", longest, 5 * HOUR, true, "" },
		{ "homemade", "Homemade", "Play a game that comes with Starlight", ours, 1, false, "" },
		{ "explorer", "Explorer", "Play 5 different games", games, 5, false, "" },
		{ "collector", "Collector", "Play 15 different games", games, 15, false, "" },
		{ "traveller", "Time traveller", "Play games of 3 different consoles", (long)consoles.size(), 3, false, "" },
		{ "museum", "Museum", "Play games of 7 different consoles", (long)consoles.size(), 7, false, "" },
		{ "week", "Seven days", "Play on 7 days, whenever you like", count, 7, false, "" },
		{ "short", "Short and sweet", "Stop for the day after 5 to 20 minutes", little, 1, false, "" },
		{ "air", "Fresh air", "Take a whole day off, then come back", rest >= 2, 1, false, "" },
		{ "back", "Welcome back", "Come back after two weeks away", rest >= 14, 1, false, "" },
		{ "buddy", "Hello, you!", "Make your first buddy", buddies, 1, false, "" },
		{ "gang", "The whole gang", "Make 6 buddies", buddies, 6, false, "" },
	};
}

Medals::Medals(const std::string& assets) : assets(assets), art(new Art(assets)) {}
Medals::~Medals() = default;

bool Medals::key(Key k)
{
	if (k == Key::B) return false;
	const int n = (int)list.size();
	if (!n) return true;
	if (k == Key::Left) sel = std::max(0, sel - 1);
	if (k == Key::Right) sel = std::min(n - 1, sel + 1);
	if (k == Key::Up && sel >= COLS) sel -= COLS;
	if (k == Key::Down && sel + COLS < n) sel += COLS;
	return true;
}

bool Medals::tap(float x, float y)
{
	if (y < BAR) return x > 110;
	const int c = (int)((x - LEFT + (STEP_X - SIZE) / 2) / STEP_X), r = (int)((y - TOP) / STEP_Y), i = r * COLS + c;
	if (x >= LEFT / 2 && y >= TOP && c < COLS && i < (int)list.size()) sel = i;
	return true;
}

// one not earned yet is the same medal with its colours gone, only its shape to guess from
Sprite Medals::medal(const Badge& b, int size) const
{
	Sprite s = resized(image(assets + "/home/badges/" + b.id + ".png"), size, size);
	if (!b.date.empty()) return s;
	const uint32_t dark = SUB, light = PAPER;
	for (uint32_t& q : s.px)
	{
		const uint32_t o = q >> 24;
		if (!o) continue;
		const uint32_t grey = ((q >> 16 & 255) * 77 + (q >> 8 & 255) * 150 + (q & 255) * 29) / o;	// 0 to 256
		q = solid(mix(dark, light, .45f + .4f * std::min(255u, grey) / 255.f), o / 255.f * .8f);
	}
	return s;
}

void Medals::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	const float k = top.w / W;
	const Badge* it = list.empty() ? nullptr : &list[sel];
	art->view.compose(top, 0xfffff0c8, 0xffffc861);
	art->status(top, s);
	auto middle = [&](const Sprite& p, float y) { blit(top, p, (int)(W / 2 * k) - p.w / 2, (int)(y * k) - p.h / 2); };
	if (it)
	{
		middle(medal(*it, (int)(230 * k)), 176);
		middle(art->words(art->heavy, it->name, 36, k, INK, W - 60), 326);
		middle(art->words(art->bold, s.notice.empty() ? it->how : s.notice, 20, k, s.notice.empty() ? INK : ACCENT, W - 60), 372);
		std::string line;
		if (!it->date.empty()) line = it->date < "2026" ? "Earned" : "Earned on " + shown(it->date);	// (the clock wasn't set)
		else if (it->need > 1)
		{
			const float far = std::min(1.f, (float)it->have / it->need);
			Pen p(top);
			p.box(170, 404, 300, 16, 8, CARD, 2, EDGE);
			if (far > 0) p.box(173, 407, std::max(10.f, 294 * far), 10, 5, ACCENT);
			line = it->time ? howLong(it->have) + " of " + howLong(it->need) : std::to_string(it->have) + " of " + std::to_string(it->need);
		}
		if (!line.empty()) middle(art->words(art->bold, line, 18, k, INK, W - 60), it->date.empty() ? 440 : 416);
	}

	const float u = bottom.w / W;
	if (wide != bottom.w || look != lookName()) { small.clear(); wide = bottom.w; look = lookName(); }
	art->background(bottom, art->bottomBg);
	const int px = (int)(SIZE * u + .5f);
	int earned = 0;
	for (int i = 0; i < (int)list.size(); i++)
	{
		const Badge& b = list[i];
		earned += !b.date.empty();
		const std::string name = b.id + (b.date.empty() ? "" : "+");
		auto have = small.find(name);
		if (have == small.end()) have = small.emplace(name, medal(b, px)).first;
		const float x = LEFT + i % COLS * STEP_X, y = TOP + i / COLS * STEP_Y;
		if (i == sel)
		{
			const Sprite ring = makeRing(px, px, u);
			blit(bottom, ring, (int)(x * u) - (ring.w - px) / 2, (int)(y * u) - (ring.h - px) / 2);
		}
		blit(bottom, have->second, (int)(x * u), (int)(y * u));
		art->text(bottom, i == sel ? art->heavy : art->bold, b.name, x + SIZE / 2, y + SIZE + 11, 14, i == sel ? INK : SUB, 1, STEP_X - 6);
	}
	Pen p(bottom);
	p.box(-30, -30, 128, BAR + 30, 26, TAB);
	const int n = (int)(46 * u);
	blit(bottom, resized(image(assets + "/home/tool-home.png"), n, n), (int)(26 * u), (int)(2 * u));
	art->text(bottom, art->heavy, "Achievements", W / 2, 13, 23, INK, 1);
	art->text(bottom, art->bold, std::to_string(earned) + " of " + std::to_string(list.size()), W - 24, 17, 17, SUB, 2);
}

}
