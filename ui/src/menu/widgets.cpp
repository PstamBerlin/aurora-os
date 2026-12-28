#include "widgets.h"
#include <cmath>
#include <ctime>
#include "../aurora/draw.h"
#include "../buddies/dances.h"

namespace menu {
using namespace aurora;

namespace {

// What is written on a tile, and what is white on it (a page, the face of the clock). At night the tiles are dark, so
// these turn round; paint() sets them.
uint32_t TEXT = 0xff3a2f66, SOFT = 0xff7d739f, SHEET = 0xffffffff, FAINT = 0xffe6e2f3, LILAC = 0xff7a57e0;
bool night = false;
const uint32_t PAGE = 0xffffffff;	// (white on a colour stays white)
const uint32_t PINK = 0xffff5f9e, VIOLET = 0xff7a57e0, GREEN = 0xff2fb566, SUN = 0xffffb02e, RED = 0xffff5f6d;
const double BEAT = .5, DANCE = 16 * BEAT;	// seconds: a dance is sixteen beats, then they stand and wave
const float PI = 3.14159265f;
const char* const WEEK[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
const char* const MONTH[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };

// A canvas is 640 units wide here too: a tile 640 high, the big card (showWidth x showHeight) this many
float height(const Canvas& c) { return c.h * W / c.w; }

void ground(Canvas& c, uint32_t up, uint32_t low)
{
	if (night) { up = atNight(low, .1f); low = atNight(low, .27f); }
	for (int y = 0; y < c.h; y++) std::fill(&c.px[(size_t)y * c.w], &c.px[(size_t)y * c.w] + c.w, mix(up, low, (y + .5f) / c.h));
}

buddies::Brush brush(Canvas& c, float x, float y, float k = 1)
{
	buddies::Brush b(c);
	const float s = c.w / W;
	b.place(x * s, y * s, k * s, k * s);
	return b;
}

// a part of a ring, from the top round to the right
void ring(Canvas& c, float x, float y, float r, float thick, float part, uint32_t on, uint32_t off)
{
	buddies::Brush b = brush(c, x, y);
	b.oval(0, 0, r, r).stroke(thick, off);
	if (part <= 0) return;
	std::vector<buddies::Point> p;
	const int n = std::max(2, (int)(48 * std::min(1.f, part)));
	for (int i = 0; i <= n; i++) { const float a = 2 * PI * std::min(1.f, part) * i / n; p.push_back({ r * std::sin(a), -r * std::cos(a) }); }
	b.move(p[0].x, p[0].y);
	for (int i = 1; i <= n; i++) b.line(p[(size_t)i].x, p[(size_t)i].y);
	b.stroke(thick, on);
}

std::string span(long seconds)
{
	const long m = seconds / 60;
	return m >= 60 ? std::to_string(m / 60) + " h " + std::to_string(m % 60) + " min" : std::to_string(m) + " min";
}

std::string minutes(double t)
{
	const int s = std::max(0, (int)t);
	return std::to_string(s / 60) + (s % 60 < 10 ? ":0" : ":") + std::to_string(s % 60);
}

void face(Canvas& c, float x, float y, float r, int hour, int minute)
{
	buddies::Brush b = brush(c, x, y, r / 100);
	b.oval(0, 6, 98, 98).fill(0x22301c66);
	b.oval(0, 0, 98, 98).fill(SHEET);
	b.oval(0, 0, 93, 93).stroke(10, VIOLET);
	for (int i = 0; i < 12; i++)
	{
		const float a = i * PI / 6, u = std::sin(a), v = -std::cos(a), far = i % 3 ? 74 : 70;
		b.oval(u * far, v * far, i % 3 ? 3.2f : 6, i % 3 ? 3.2f : 6).fill(i % 3 ? 0xffb9afd6 : TEXT);
	}
	const float m = minute * PI / 30, h = (hour % 12 + minute / 60.f) * PI / 6;
	b.move(0, 0).line(44 * std::sin(h), -44 * std::cos(h)).stroke(12, TEXT);
	b.move(0, 0).line(66 * std::sin(m), -66 * std::cos(m)).stroke(8, PINK);
	b.oval(0, 0, 9, 9).fill(TEXT);
	b.oval(0, 0, 4, 4).fill(SHEET);
}

void triangle(Canvas& c, float x, float y, float r, uint32_t ink)
{
	buddies::Brush b = brush(c, x, y, r / 20);
	b.move(-10, -17).line(17, 0).line(-10, 17).line(-10, -17).fill(ink);
	b.move(-10, -17).line(17, 0).line(-10, 17).line(-10, -17).stroke(5, ink);
}

void bars(Canvas& c, float x, float y, float r, uint32_t ink)	// (pause)
{
	buddies::Brush b = brush(c, x, y, r / 20);
	b.box(-14, -17, 10, 34, 4).fill(ink);
	b.box(4, -17, 10, 34, 4).fill(ink);
}

void record(Canvas& c, float x, float y, float r, float angle)
{
	buddies::Brush b = brush(c, x, y, r / 100);
	b.oval(0, 5, 100, 100).fill(0x2a301c66);
	b.oval(0, 0, 100, 100).fill(0xff2b2347);
	for (float q : { 84.f, 68.f, 53.f }) b.oval(0, 0, q, q).stroke(1.6f, 0xff453a6b);
	// (the light stays where it is while the disc turns, the label's mark goes round)
	for (int side = 0; side < 2; side++)
	{
		const float a = side * PI - .9f;
		b.move(42 * std::cos(a), 42 * std::sin(a)).line(94 * std::cos(a - .17f), 94 * std::sin(a - .17f)).line(94 * std::cos(a + .17f), 94 * std::sin(a + .17f)).line(42 * std::cos(a), 42 * std::sin(a)).fill(0x38ffffff);
	}
	b.oval(0, 0, 38, 38).fill(PINK);
	b.oval(22 * std::cos(angle), 22 * std::sin(angle), 8, 8).fill(0xffffd9e8);
	b.oval(0, 0, 6, 6).fill(0xff2b2347);
}

// a card's picture, colours multiplied (it is solid all over)
Sprite sprite(Canvas& c)
{
	Sprite s;
	s.w = c.w; s.h = c.h; s.px = std::move(c.px);
	for (uint32_t& q : s.px) q |= 0xff000000u;
	return s;
}

}

Widgets::Widgets(const std::string& assets) : art(new Art(assets)), assets(assets) { dice = (unsigned)time(nullptr) | 1; }
Widgets::~Widgets() = default;

std::vector<Item> Widgets::all()
{
	struct Kind { const char *key, *title, *about, *verb; uint32_t a, b; int size; };
	static const Kind KINDS[] = {
		{ "w:clock", "Clock", "The time and the date", "Settings", 0xffefeaff, 0xffb9a9f7, 1 },
		{ "w:day", "Calendar", "A dot is a day you played", "Days", 0xffffe3e6, 0xffff9fa9, 0 },
		{ "w:buddy", "My Starfolk", "Your main Starfolk", "Dance", 0xffd3eeff, 0xff86c5fb, 2 },
		{ "w:music", "Music", "Your songs", "Play", 0xffffdcf0, 0xffff9ad0, 1 },
		{ "w:played", "Play time", "The last seven days", "Days", 0xffd9f7e3, 0xff86dba6, 1 },
		{ "w:badges", "Achievements", "What you have done", "Open", 0xfffff0c9, 0xffffcf70, 0 },
		{ "w:photo", "Photo", "From your card's photos", "Next", 0xffd6f8f1, 0xff7edac9, 2 },
		{ "w:power", "Battery", "How much is left", "Settings", 0xffe2f8d4, 0xffa9de83, 0 },
		{ "w:die", "Surprise", "Picks a game for you", "Roll", 0xffffe9d2, 0xffffb77a, 0 },
	};
	std::vector<Item> out;
	for (const Kind& k : KINDS)
	{
		Item it;
		it.key = k.key; it.title = k.title; it.about = k.about; it.verb = k.verb;
		it.light = k.a; it.strong = k.b;
		it.widget = true; it.size = k.size;
		out.push_back(std::move(it));
	}
	return out;
}

void Widgets::news(std::vector<buddies::Buddy> own, std::vector<PlayDay> d, std::vector<Badge> b)
{
	ours = own.empty();
	who = buddies::Buddy();
	if (ours) { who.hair = 0x46; who.hairColor = 6; who.mouth = 0x1b; who.mouthColor = 2; who.makeup = 1; }
	else who = own[0];
	days = std::move(d);
	badges = std::move(b);
	have.clear();
}

int Widgets::roll(int n)
{
	dice = dice * 1103515245u + 12345;
	return n > 0 ? (int)((dice >> 16) % (unsigned)n) : 0;
}

Widgets::Now Widgets::now(const Status& s) const
{
	const time_t t = time(nullptr);
	tm d = {};
	localtime_r(&t, &d);
	Now n{ d.tm_year + 1900, d.tm_mon, d.tm_mday, d.tm_wday, d.tm_hour, d.tm_min, dayOf((long)t) };
	sscanf(s.clock.c_str(), "%d:%d", &n.hour, &n.minute);	// (the same minute as the one along the top)
	return n;
}

long Widgets::playedOn(long day) const
{
	for (const PlayDay& d : days) if (d.number == day) return d.seconds;
	return 0;
}

std::string Widgets::press(const std::string& key, Home& grid, Media& player)
{
	said.clear();
	if (key == "w:clock" || key == "w:power") return "@settings";
	if (key == "w:day" || key == "w:played" || key == "w:badges") return "@badges";
	if (key == "w:buddy") { danceFrom = clock; dance = roll(buddies::DANCES); }
	if (key == "w:music" && !player.playPause()) return "@media";	// (no songs yet: the page says where they go)
	if (key == "w:photo") { if (!player.photos()) return "@media"; photo++; }
	if (key == "w:die")
	{
		if (grid.games().empty()) said = "No games yet"; else rolling = clock;
	}
	return "";
}

bool Widgets::tick(double t, Home& grid, Media& player)
{
	const float dt = (float)std::min(.1, std::max(0., t - clock));
	clock = t;
	const Item* it = grid.shown();
	const std::string key = it && it->widget ? it->key : "";
	if (key != shown)
	{
		shown = key;
		rolling = -1;
		if (key == "w:buddy") { danceFrom = t; dance = roll(buddies::DANCES); }
	}
	bool more = false;
	if (key == "w:buddy" && !grid.picking() && t - danceFrom < DANCE + .1) more = true;
	if (key == "w:music" && player.playing()) { angle = std::fmod(angle + dt * 3.4f, 2 * PI); more = true; }
	if (rolling >= 0)
	{
		more = true;
		if (t - rolling > 1)
		{
			// it lies still: that game it is
			rolling = -1;
			const std::vector<std::string> games = grid.games();
			if (!games.empty() && grid.reveal(games[(size_t)roll((int)games.size())])) said = "How about this one?";
			moving = false;
			return true;
		}
	}
	moving = more;
	if (!more || t - drawn < .036) return false;	// (25 pictures a second are plenty)
	drawn = t;
	if (rolling >= 0) { const int was = pips; while (pips == was) pips = 1 + roll(6); }
	return true;
}

// What a picture shows, in a line: painted again when it is another
std::string Widgets::state(const std::string& key, bool big, const Status& s, Media& player) const
{
	const Now n = now(s);
	const std::string day = std::to_string(n.number);
	if (key == "w:clock") return s.clock + (big ? day : "");
	if (key == "w:day") return day;
	if (key == "w:buddy")
	{
		if (big && clock - danceFrom < DANCE + .1) return "d" + std::to_string(clock);
		return std::to_string(n.hour) + "/" + day;
	}
	if (key == "w:music") return player.songName() + (player.playing() ? ">" : "|") + std::to_string((int)player.position()) + "/" + std::to_string((int)player.length()) + (big ? std::to_string(angle) : "");
	if (key == "w:played" || key == "w:badges") return day;
	if (key == "w:photo") return std::to_string(photo) + "/" + day + (player.photoOf(photo + (int)n.number, 640, 360) ? "+" : "-") + (player.photoOf(photo + (int)n.number, 640, 640) ? "+" : "-");
	if (key == "w:power") return std::to_string(s.battery) + (s.charging ? "+" : "");
	return std::to_string(pips) + (rolling >= 0 ? std::to_string(clock) : "");
}

void Widgets::paint(Home& grid, Media& player, const Status& s, int topWide, int w)
{
	const Item* const it = grid.shown();
	const std::string look = lookName();
	night = look == "-night";
	TEXT = night ? 0xfff3f0ff : 0xff3a2f66; SOFT = night ? 0xffa79fc6 : 0xff7d739f; SHEET = night ? 0xff262236 : 0xffffffff; FAINT = night ? 0xff3d3753 : 0xffe6e2f3; LILAC = night ? 0xffb8a4ff : 0xff7a57e0;
	auto again = [&](const std::string& name, int cw, int ch, const std::string& is)
	{
		std::string& was = have[name];
		const std::string all = std::to_string(cw) + "x" + std::to_string(ch) + look + "|" + is;
		if (was == all) return false;
		was = all;
		return true;
	};
	for (const Item& k : grid.widgets())
	{
		if (grid.has(k.key))
		{
			int fw, fh;
			grid.face(k.key, w, fw, fh);
			const Shape shape = fw > fh * 3 / 2 ? Wide : grid.sizeOf(k.key) ? Big : Small;
			if (again(k.key, fw, fh, state(k.key, false, s, player))) { Canvas c(fw, fh); draw(c, k.key, shape, s, player); grid.setFace(k.key, sprite(c)); }
		}
		if (grid.picking())
		{
			const int n = w / 8;
			if (again("row " + k.key, n, n, state(k.key, false, s, player))) { Canvas c(n, n); draw(c, k.key, Small, s, player); grid.setRow(k.key, sprite(c)); }
		}
		if (it && it->key == k.key)
		{
			const int cw = Home::showWidth(topWide), ch = Home::showHeight(topWide);
			if (again("card " + k.key, cw, ch, state(k.key, true, s, player))) { Canvas c(cw, ch); draw(c, k.key, Card, s, player); grid.setShow(k.key, sprite(c)); }
		}
	}
}

void Widgets::draw(Canvas& c, const std::string& key, Shape shape, const Status& s, Media& player)
{
	if (key == "w:photo") drawPhoto(c, shape, player);
	else if (shape == Wide) drawWide(c, key, s, player);
	else if (key == "w:clock") drawClock(c, shape, s);
	else if (key == "w:day") drawDay(c, shape, s);
	else if (key == "w:buddy") drawBuddy(c, shape, s);
	else if (key == "w:music") drawMusic(c, shape, player);
	else if (key == "w:played") drawPlayed(c, shape);
	else if (key == "w:badges") drawBadges(c, shape);
	else if (key == "w:power") drawBattery(c, shape, s);
	else drawDie(c, shape);
}

// a line as big as it can be, but not wider than max: smaller first, cut only when that isn't enough
void Widgets::fit(Canvas& c, bool heavy, const std::string& t, float x, float y, float size, uint32_t ink, float max, int align)
{
	const FT_Face f = heavy ? art->heavy : art->bold;
	const float k = c.w / W;
	// (pixel by pixel: the letters' widths are whole pixels too, so half the size is not always half as wide)
	const int full = (int)(size * k + .5f);
	int px = full;
	while (px > full * .6f && art->width(f, t, px) > max * k) px--;
	const float now_ = px == full ? size : px / k;
	art->text(c, f, t, x, y + (size - now_) * .7f, now_, ink, align, max);
}

// The small one on the left, its ground going on to the right, and there what it means in words
void Widgets::drawWide(Canvas& c, const std::string& key, const Status& s, Media& player)
{
	Canvas left(c.h, c.h);
	draw(left, key, Small, s, player);
	for (int y = 0; y < c.h; y++)
	{
		uint32_t* const row = &c.px[(size_t)y * c.w];
		std::copy_n(&left.px[(size_t)y * c.h], c.h, row);
		std::fill(row + c.h, row + c.w, left.px[(size_t)y * c.h]);
	}
	const Now n = now(s);
	const float h = height(c), x = h + 14, max = W - x - 26;
	std::string big, small;
	uint32_t ink = TEXT;
	float part = -1;
	if (key == "w:clock") { big = s.clock; small = std::string(WEEK[n.week]).substr(0, 3) + " " + std::to_string(n.day) + " " + std::string(MONTH[n.month]).substr(0, 3); }
	if (key == "w:buddy") { buddies::Mood m = buddies::Mood::Own; big = greeting(n, m); small = ours ? "" : who.name; if (n.hour >= 22 || n.hour < 6) ink = PAGE; }
	if (key == "w:music")
	{
		const std::string name = player.songName();
		const size_t cut = name.find(" - ");
		big = name.empty() ? "No song yet" : cut == std::string::npos ? name : name.substr(cut + 3);
		small = name.empty() ? "Press A" : cut == std::string::npos ? player.playing() ? "Playing" : "Paused" : name.substr(0, cut);
		if (!name.empty()) part = player.length() > 0 ? (float)std::min(1., player.position() / player.length()) : 0;
	}
	if (key == "w:played")
	{
		long sum = 0;
		for (int i = 0; i < 7; i++) sum += playedOn(n.number - i);
		big = span(sum); small = "in seven days";
	}
	if (key == "w:badges")
	{
		int got; const Badge* last;
		const Badge* const next = nearest(got, last);
		big = next ? next->name : "All of them!"; small = next ? "Next" : "Well done";
		if (next) part = std::min(1.f, (float)next->have / next->need);
	}
	if (key == "w:power") { big = "Battery"; small = s.charging ? s.battery >= 100 ? "Full" : "Charging" : s.battery <= 15 ? "Time to charge" : "On battery"; }
	if (key == "w:die") { big = "Surprise"; small = "Press A to roll"; }
	if (key == "w:day")
	{
		fit(c, true, std::string(MONTH[n.month]) + " " + std::to_string(n.year), x, h * .04f, h * .18f, PAGE, max);
		fit(c, true, WEEK[n.week], x, h * .36f, h * .25f, TEXT, max);
		// this week, Monday to Sunday
		const int monday = (n.week + 6) % 7;
		Pen p(c);
		for (int i = 0; i < 7; i++)
		{
			const float r = h * .055f, u = x + r + i * (max - 2 * r) / 6;
			p.box(u - r, h * .74f - r, 2 * r, 2 * r, r, playedOn(n.number - monday + i) ? GREEN : FAINT, i == monday ? 5 : 0, VIOLET);
		}
		return;
	}
	const float up = part < 0 ? h * .22f : h * .13f;
	fit(c, true, big, x, up, h * (key == "w:clock" ? .36f : .25f), ink, max);
	fit(c, false, small, x, up + h * (key == "w:clock" ? .4f : .31f), h * .165f, ink == PAGE ? 0xffd9d2ff : SOFT, max);
	if (part < 0) return;
	Pen p(c);
	const uint32_t col = key == "w:music" ? PINK : SUN;
	p.box(x, h * .74f, max, h * .08f, h * .04f, SHEET);
	if (part > 0) p.box(x, h * .74f, std::max(h * .08f, max * part), h * .08f, h * .04f, col);
}

void Widgets::drawClock(Canvas& c, Shape shape, const Status& s)
{
	const Now n = now(s);
	ground(c, 0xfff6f3ff, 0xffd9cffb);
	if (shape == Small) { face(c, 320, 316, 268, n.hour, n.minute); return; }
	if (shape == Big)
	{
		const float h = height(c);
		face(c, 320, h * .39f, h * .345f, n.hour, n.minute);
		fit(c, true, std::string(WEEK[n.week]) + " " + std::to_string(n.day), 320, h * .8f, 70, TEXT, 590, 1);
		return;
	}
	face(c, 164, height(c) / 2, 132, n.hour, n.minute);
	art->text(c, art->heavy, s.clock, 460, 78, 112, TEXT, 1, 330);
	art->text(c, art->heavy, WEEK[n.week], 460, 212, 36, LILAC, 1, 330);
	art->text(c, art->bold, std::to_string(n.day) + " " + MONTH[n.month] + " " + std::to_string(n.year), 460, 262, 27, SOFT, 1, 330);
}

void Widgets::drawDay(Canvas& c, Shape shape, const Status& s)
{
	const Now n = now(s);
	Pen p(c);
	std::fill(c.px.begin(), c.px.end(), SHEET);
	if (shape == Small)
	{
		p.box(-20, -40, 680, 230, 0, RED);
		art->text(c, art->heavy, std::string(WEEK[n.week]).substr(0, 3), 320, 28, 118, PAGE, 1);
		art->text(c, art->heavy, std::to_string(n.day), 320, 200, 330, TEXT, 1);
		return;
	}
	// (the big tile has room for bigger numbers)
	const float f = shape == Big ? 1.45f : 1, head = 62 * f;
	p.box(-20, -40, 680, 40 + head, 0, RED);
	art->text(c, art->heavy, std::string(MONTH[n.month]) + " " + std::to_string(n.year), 320, 10 * f, 34 * f, PAGE, 1);
	// weeks begin on Monday
	const int first = ((n.week - (n.day - 1)) % 7 + 7 + 6) % 7;
	tm d = {};
	d.tm_year = n.year - 1900; d.tm_mon = n.month + 1; d.tm_mday = 0; d.tm_hour = 12;
	timegm(&d);
	const int count = d.tm_mday, rows = (first + count + 6) / 7;
	const float wide = 84, step = (height(c) - 104 * f) / rows, left = 320 - 3 * wide;
	for (int i = 0; i < 7; i++) art->text(c, art->heavy, std::string(WEEK[(i + 1) % 7]).substr(0, 2), left + i * wide, 66 * f, 22 * f, i > 4 ? RED : SOFT, 1);
	for (int day = 1; day <= count; day++)
	{
		const int at = first + day - 1;
		const float x = left + at % 7 * wide, y = 98 * f + at / 7 * step;
		const bool today = day == n.day, played = playedOn(n.number - n.day + day) > 0;
		if (today) p.box(x - 24 * f, y, 48 * f, std::min(step - 2, 44 * f), 14 * f, VIOLET);
		art->text(c, today ? art->heavy : art->bold, std::to_string(day), x, y + 3 * f, 25 * f, today ? PAGE : at % 7 > 4 ? RED : TEXT, 1);
		if (played) p.box(x - 4 * f, y + 33 * f, 8 * f, 8 * f, 4 * f, today ? SUN : GREEN);
	}
}

std::string Widgets::greeting(const Now& n, buddies::Mood& mood) const
{
	const bool late = n.hour >= 22 || n.hour < 6;
	const int date = (n.month + 1) * 100 + n.day;
	mood = late ? buddies::Mood::Sleepy : buddies::Mood::Happy;
	if (!ours && who.month == n.month + 1 && who.day == n.day) { mood = buddies::Mood::Love; return "It's my birthday!"; }
	if (date >= 1224 && date <= 1226) return "Merry Christmas!";
	if (date == 1231 || date == 101) return "Happy New Year!";
	return late ? "Good night!" : n.hour < 11 ? "Good morning!" : n.hour < 18 ? "Hello!" : "Good evening!";
}

// Whoever you made first: they dance when you come to them, and greet you
void Widgets::drawBuddy(Canvas& c, Shape shape, const Status& s)
{
	const Now n = now(s);
	const bool late = n.hour >= 22 || n.hour < 6 || night;	// (in the Night look the moon is always out)
	buddies::Mood mood;
	const std::string hello = greeting(n, mood);
	const float h = height(c);
	ground(c, late ? 0xff4b3f8f : 0xffbfe6ff, late ? 0xff8d7fd0 : 0xfff2fbff);
	const bool card = shape == Card;
	buddies::Brush b(c);
	const float k = c.w / W;
	auto circle = [&](float x, float y, float r, uint32_t col) { b.m = buddies::Brush::Matrix(); b.oval(x * k, y * k, r * k, r * k).fill(col); };
	if (late) { circle(card ? 90 : 540, card ? 70 : 110, card ? 34 : 60, 0xffffe9a8); circle(card ? 105 : 566, card ? 60 : 94, card ? 28 : 50, c.px[(size_t)(c.h * (card ? .2f : .15f)) * c.w]); }
	else circle(card ? 80 : 560, card ? 60 : 90, card ? 36 : 64, 0xffffd55e);
	buddies::Dancer d{ &who, 0, 0, 0, {} };
	if (shape == Small)
	{
		// the head and the shoulders
		d.x = 320; d.y = 880; d.h = 800;
		d.m.mood = mood;
		buddies::drawBuddies(c, { d }, 9);
		return;
	}
	circle(330, h + 480, 560, late ? 0xff3f7f6a : 0xff8fdc9a);
	if (card) { d.x = 440; d.y = h - 22; d.h = h - 70; } else { d.x = 320; d.y = h - 40; d.h = h * .72f; }
	const double beats = (clock - danceFrom) / BEAT;
	if (card && beats >= 0 && beats < 16)
	{
		float x = d.x;
		d.m = buddies::danceMove(dance, -1, std::fmod(beats, 8.), x);
		d.x += (x - d.x) * .6f;
		d.m.mood = buddies::danceFace(dance, (int)beats / 2);
		d.m.time = (float)clock;
	}
	else { d.m.pose = d.m.was = { buddies::Hand::Down, buddies::Hand::High }; d.m.mood = mood; d.m.lean = -4; }
	buddies::drawBuddies(c, { d }, 9);
	// what they say
	Pen p(c);
	if (!card)
	{
		const float size = 46, wide = art->width(art->heavy, hello, (int)(size * k + .5f)) / k + 60;
		p.box(284 - wide / 2, 26, wide, 84, 36, SHEET);
		for (int i = 0; i < 24; i++) p.box(284 - 14 + i * .5f, 108 + i, 28 - i, 1.6f, 0, SHEET);
		art->text(c, art->heavy, hello, 284, 38, size, TEXT, 1);
		return;
	}
	const std::string name = ours ? "" : who.name;
	const float wide = std::max(art->width(art->heavy, hello, (int)(34 * k + .5f)), art->width(art->bold, name, (int)(26 * k + .5f))) / k + 52, tall = name.empty() ? 70 : 104, x = std::max(18.f, 168 - wide / 2), y = 112;
	for (int i = 0; i < 22; i++) p.box(x + wide - 3 + i, y + tall / 2 - 11 + i * .5f, 1.6f, 22 - i, 0, SHEET);
	p.box(x, y, wide, tall, 28, SHEET);
	art->text(c, art->heavy, hello, x + wide / 2, y + 13, 34, TEXT, 1);
	if (!name.empty()) art->text(c, art->bold, name, x + wide / 2, y + 58, 26, SOFT, 1, wide - 30);
}

void Widgets::drawMusic(Canvas& c, Shape shape, Media& player)
{
	ground(c, 0xfffff0f8, 0xffffc4e2);
	const std::string name = player.songName();
	const double at = player.position(), all = player.length();
	if (shape == Small)
	{
		record(c, 320, 300, 250, 0);
		Pen p(c);
		p.box(376, 366, 220, 220, 110, SHEET);
		p.box(392, 382, 188, 188, 94, PINK);
		if (player.playing()) bars(c, 486, 476, 46, PAGE); else triangle(c, 484, 476, 46, PAGE);
		if (!name.empty() && all > 0) { p.box(40, 604, 560, 22, 11, SHEET); p.box(40, 604, (float)(560 * std::min(1., at / all)), 22, 11, VIOLET); }
		return;
	}
	const float h = height(c);
	if (shape == Big)
	{
		const size_t mid = name.find(" - ");
		record(c, 320, h * .34f, h * .3f, 0);
		Pen p(c);
		p.box(420, h * .44f, 124, 124, 62, SHEET);
		p.box(430, h * .44f + 10, 104, 104, 52, PINK);
		if (player.playing()) bars(c, 482, h * .44f + 62, 25, PAGE); else triangle(c, 481, h * .44f + 62, 25, PAGE);
		fit(c, true, name.empty() ? "No song yet" : mid == std::string::npos ? name : name.substr(mid + 3), 320, h * .69f, 56, TEXT, 580, 1);
		fit(c, false, name.empty() ? "Press A for some music" : mid == std::string::npos ? player.playing() ? "Playing" : "Paused" : name.substr(0, mid), 320, h * .8f, 40, SOFT, 580, 1);
		if (!name.empty()) { p.box(50, h * .915f, 540, 20, 10, SHEET); if (all > 0) p.box(50, h * .915f, std::max(20.f, (float)(540 * std::min(1., at / all))), 20, 10, PINK); }
		return;
	}
	record(c, 156, h / 2, 128, angle);
	Pen p(c);
	const std::string dash = " - ";
	const size_t cut = name.find(dash);
	const std::string title = name.empty() ? "No song yet" : cut == std::string::npos ? name : name.substr(cut + 3), by = name.empty() ? "Press A for some music" : cut == std::string::npos ? player.playing() ? "Playing" : "Paused" : name.substr(0, cut);
	art->text(c, art->heavy, title, 312, 74, 38, TEXT, 0, 306);
	art->text(c, art->bold, by, 312, 126, 27, SOFT, 0, 306);
	const float part = all > 0 ? (float)std::min(1., at / all) : 0;
	p.box(312, 186, 300, 16, 8, SHEET);
	if (part > 0) p.box(312, 186, std::max(16.f, 300 * part), 16, 8, PINK);
	if (all > 0) { art->text(c, art->bold, minutes(at), 312, 210, 23, SOFT); art->text(c, art->bold, minutes(all), 612, 210, 23, SOFT, 2); }
	p.box(428, 246, 72, 72, 36, PINK);
	if (player.playing()) bars(c, 464, 282, 17, PAGE); else triangle(c, 463, 282, 17, PAGE);
}

void Widgets::drawPlayed(Canvas& c, Shape shape)
{
	ground(c, 0xfff4fff7, 0xffc9f2d6);
	Pen p(c);
	const long today = dayOf((long)time(nullptr));
	long most = 1800, sum = 0;
	for (int i = 0; i < 7; i++) { most = std::max(most, playedOn(today - i)); sum += playedOn(today - i); }
	const float h = height(c), f = shape == Big ? 1.4f : 1, base = shape == Small ? 470 : h - 57 * f, room = shape == Small ? 330 : shape == Big ? h - 57 * f - 150 : 170, step = 84, wide = shape == Small ? 54 : 48, left = 320 - 3 * step;
	for (int i = 0; i < 7; i++)
	{
		const long day = today - 6 + i, t = playedOn(day);
		const float tall = t ? std::max(wide, room * t / most) : 0, x = left + i * step - wide / 2;
		p.box(x, base - room, wide, room, wide / 2, night ? 0x1cffffff : 0x90ffffff);
		if (t) p.box(x, base - tall, wide, tall, wide / 2, i == 6 ? VIOLET : GREEN);
		if (shape == Small) continue;
		// (1 January 1970 was a Thursday)
		art->text(c, i == 6 ? art->heavy : art->bold, std::string(WEEK[(day + 4) % 7]).substr(0, 2), x + wide / 2, base + 8, 23 * f, i == 6 ? LILAC : SOFT, 1);
		if (t) art->text(c, art->heavy, t >= 3600 ? std::to_string(t / 3600) + "h" + (t / 60 % 60 < 10 ? "0" : "") + std::to_string(t / 60 % 60) : std::to_string(std::max(1L, t / 60)) + "m", x + wide / 2, base - tall - 27 * f, 20 * f, TEXT, 1);
	}
	const long now_ = playedOn(today);
	if (shape != Small) { fit(c, true, (shape == Big ? "" : "This week: ") + span(sum), 320, 20, 32 * f, TEXT, 600, 1); return; }
	art->text(c, art->heavy, now_ >= 3600 ? std::to_string(now_ / 3600) + ":" + (now_ / 60 % 60 < 10 ? "0" : "") + std::to_string(now_ / 60 % 60) + " h" : std::to_string(now_ / 60) + " min", 320, h - 158, 106, TEXT, 1, 600);
}

// the one that is nearest to being earned, how many are, and the newest of them
const Badge* Widgets::nearest(int& got, const Badge*& last) const
{
	const Badge* next = nullptr;
	got = 0; last = nullptr;
	for (const Badge& b : badges)
	{
		if (!b.date.empty()) { got++; if (!last || b.date >= last->date) last = &b; }
		else if (!next || (double)b.have / b.need > (double)next->have / next->need) next = &b;
	}
	return next;
}

void Widgets::drawBadges(Canvas& c, Shape shape)
{
	ground(c, 0xfffffaf0, 0xffffe3a3);
	int got;
	const Badge* last;
	const Badge* const next = nearest(got, last);
	const float part = badges.empty() ? 0 : (float)got / badges.size(), k = c.w / W, h = height(c);
	const std::string count = std::to_string(got) + "/" + std::to_string(badges.size());
	if (shape == Small)
	{
		ring(c, 320, 320, 246, 62, part, SUN, SHEET);
		art->text(c, art->heavy, std::to_string(got), 320, 170, 190, TEXT, 1);
		art->text(c, art->bold, "of " + std::to_string(badges.size()), 320, 372, 82, SOFT, 1);
		return;
	}
	if (shape == Big)
	{
		const int n = (int)(h * .36f * k);
		ring(c, 320, h * .33f, h * .27f, 40, part, SUN, SHEET);
		if (last) blit(c, resized(image(assets + "/home/badges/" + last->id + ".png"), n, n), (int)(320 * k) - n / 2, (int)(h * .33f * k) - n / 2);
		fit(c, true, std::to_string(got) + " of " + std::to_string(badges.size()), 320, h * .665f, 60, TEXT, 590, 1);
		fit(c, false, next ? "Next: " + next->name : "You have them all!", 320, h * .78f, 42, LILAC, 590, 1);
		if (!next) return;
		Pen p(c);
		p.box(50, h * .905f, 540, 24, 12, SHEET);
		if (next->have) p.box(50, h * .905f, std::max(24.f, 540 * std::min(1.f, (float)next->have / next->need)), 24, 12, SUN);
		return;
	}
	ring(c, 150, h / 2, 108, 26, part, SUN, SHEET);
	const int size = (int)(130 * k);
	if (last) blit(c, resized(image(assets + "/home/badges/" + last->id + ".png"), size, size), (int)(150 * k) - size / 2, (int)(h / 2 * k) - size / 2);
	else art->text(c, art->heavy, count, 150, h / 2 - 34, 48, TEXT, 1);
	art->text(c, art->heavy, std::to_string(got) + " of " + std::to_string(badges.size()), 300, 46, 44, TEXT, 0, 320);
	if (!next) { art->text(c, art->bold, "You have them all!", 300, 112, 29, SOFT, 0, 320); return; }
	art->text(c, art->bold, "Next: " + next->name, 300, 112, 29, LILAC, 0, 320);
	// (its hint on two lines)
	std::string one = next->how, two;
	const int px = (int)(24 * k + .5f);
	while (art->width(art->bold, one, px) > 320 * k)
	{
		const size_t at = one.rfind(' ');
		if (at == std::string::npos) break;
		two = one.substr(at + 1) + (two.empty() ? "" : " " + two);
		one.resize(at);
	}
	art->text(c, art->bold, one, 300, 158, 24, SOFT, 0, 320);
	art->text(c, art->bold, two, 300, 188, 24, SOFT, 0, 320);
	Pen p(c);
	const float far = std::min(1.f, (float)next->have / next->need);
	p.box(300, 246, 312, 18, 9, SHEET);
	if (far > 0) p.box(300, 246, std::max(18.f, 312 * far), 18, 9, SUN);
	art->text(c, art->bold, next->time ? span(next->have) + " of " + span(next->need) : std::to_string(next->have) + " of " + std::to_string(next->need), 612, 272, 23, SOFT, 2);
}

void Widgets::drawPhoto(Canvas& c, Shape shape, Media& player)
{
	const auto px = player.photoOf(photo + (int)dayOf((long)time(nullptr)), 640, shape == Card || shape == Wide ? 360 : 640);
	if (px && !px->empty())
	{
		// it fills the card, its edges cut off
		const float k = std::max((float)c.w / px->w, (float)c.h / px->h);
		const int cw = std::min(px->w, (int)(c.w / k + .5f)), ch = std::min(px->h, (int)(c.h / k + .5f));
		Picture part;
		part.w = cw; part.h = ch; part.px.resize((size_t)cw * ch);
		const int x0 = (px->w - cw) / 2, y0 = (px->h - ch) / 2;
		for (int y = 0; y < ch; y++) std::copy_n(&px->px[(size_t)(y0 + y) * px->w + x0], cw, &part.px[(size_t)y * cw]);
		c.px = resized(part, c.w, c.h).px;
		return;
	}
	ground(c, 0xffe9fdf8, 0xffa9eadc);
	const float h = height(c), y = shape == Card ? h / 2 - 34 : h / 2;
	buddies::Brush b = brush(c, 320, y, shape == Card ? 5 : h * .017f);	// (a little landscape)
	b.box(-20, -15, 40, 30, 5).fill(SHEET);
	b.oval(-9, -6, 4, 4).fill(SUN);
	b.move(-16, 11).line(-4, -2).line(3, 5).line(8, -1).line(16, 11).line(-16, 11).fill(GREEN);
	if (shape == Card) art->text(c, art->bold, player.photos() ? "One moment..." : "Put photos in the folder \"pictures\" on your card", 320, h - 76, 25, TEXT, 1, 600);
}

void Widgets::drawBattery(Canvas& c, Shape shape, const Status& s)
{
	const int left = std::max(0, std::min(100, s.battery));
	const bool low = left <= 15 && !s.charging;
	const uint32_t col = low ? RED : GREEN;
	ground(c, 0xfffbfff7, low ? 0xffffc9cf : 0xffd3f1bd);
	const std::string much = s.battery < 0 ? "?" : std::to_string(left);
	auto bolt = [&](float x, float y, float k) { brush(c, x, y, k).move(3, -16).line(-9, 3).line(-1, 3).line(-3, 16).line(9, -4).line(1, -4).line(3, -16).fill(SUN); };
	if (shape == Small)
	{
		ring(c, 320, 320, 246, 62, left / 100.f, col, SHEET);
		art->text(c, art->heavy, much, 320, s.charging ? 176 : 200, 190, TEXT, 1);
		if (s.charging) bolt(320, 456, 4); else art->text(c, art->bold, "%", 320, 396, 82, SOFT, 1);
		return;
	}
	const std::string how = s.charging ? left >= 100 ? "Full" : "Charging" : low ? "Time to charge" : "On battery";
	if (shape == Big)
	{
		const float h = height(c);
		ring(c, 320, h * .39f, h * .31f, 52, left / 100.f, col, SHEET);
		art->text(c, art->heavy, much, 320, h * .39f - (s.charging ? 100 : 80), 128, TEXT, 1);
		if (s.charging) bolt(320, h * .39f + 78, 2.6f); else art->text(c, art->bold, "%", 320, h * .39f + 52, 56, SOFT, 1);
		fit(c, true, how, 320, h * .82f, 56, low ? RED : TEXT, 590, 1);
		return;
	}
	Pen p(c);
	p.box(48, 100, 262, 140, 36, SHEET, 10, TEXT);
	p.box(314, 144, 18, 52, 8, TEXT);
	if (left) p.box(66, 118, std::max(30.f, 226.f * left / 100), 104, 22, col);
	if (s.charging) bolt(178, 170, 2.6f);
	art->text(c, art->heavy, much + " %", 486, 96, 78, TEXT, 1, 290);
	art->text(c, art->bold, how, 486, 192, 29, low ? RED : SOFT, 1, 290);
}

void Widgets::drawDie(Canvas& c, Shape shape)
{
	ground(c, 0xfffff7ee, 0xffffd3a6);
	const float t = rolling >= 0 ? (float)(clock - rolling) : 1, h = height(c), hop = std::fabs(std::sin(t * PI * 3)) * (1 - std::min(1.f, t));
	const float r = shape == Card ? 92 : shape == Big ? h * .27f : 218, x = shape == Card ? 168 : 320, rest = shape == Card ? h / 2 + 6 : shape == Big ? h * .38f : 320, y = rest - hop * r * .5f, turn = (1 - std::min(1.f, t)) * 7;
	buddies::Brush b(c);
	const float k = c.w / W;
	b.place(x * k, (rest + r * 1.12f) * k, k, k);
	b.oval(0, 0, r * (1 - .3f * hop), r * .13f).fill(0x30301c66);
	b.m = buddies::Brush::Matrix();
	b.place(x * k, y * k, r / 50 * k, r / 50 * k, turn);
	b.box(-50, -50, 100, 100, 22).fill(0xffe23f7d);
	b.box(-50, -50, 100, 93, 22).fill(PINK);
	auto pip = [&](float u, float v) { b.oval(u * 26, v * 26 - 3, 9.5f, 9.5f).fill(PAGE); };
	if (pips % 2) pip(0, 0);
	if (pips > 1) { pip(-1, -1); pip(1, 1); }
	if (pips > 3) { pip(1, -1); pip(-1, 1); }
	if (pips == 6) { pip(-1, 0); pip(1, 0); }
	if (shape == Small) return;
	if (shape == Big) { fit(c, true, "What shall we play?", 320, h * .8f, 56, TEXT, 590, 1); return; }
	art->text(c, art->heavy, "What shall we play?", 460, 104, 32, TEXT, 1, 320);
	art->text(c, art->bold, "Press A and the die", 460, 164, 26, SOFT, 1, 320);
	art->text(c, art->bold, "picks one of your games", 460, 198, 26, SOFT, 1, 320);
}

}
