#include "stickers.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>
#include "../buddies/face.h"
#include "../buddies/rare.h"

namespace menu {

using namespace aurora;

namespace {

const int PX = 320;			// a drawing's size as it is kept
const float K = PX / 288.f;		// pixels for one of the 256 units it is drawn in
const int COLS = 6, WHERE_COLS = 5, WHERE_ROWS = 3, ROWS = 5, ON_A_CARD = 12;
const float LEFT = 14, STEP = 102, SIZE = 96, TOP = 62, LOW = 420, STRIP = 426, STRIP_H = 48, BAR = 52;
const float ROW_X = 40, ROW_W = 560, ROW_Y = 62, ROW_STEP = 60, ROW_H = 52;

const struct { const char* name; buddies::Hand left, right; } POSES[] = {
	{ "Standing", buddies::Hand::Down, buddies::Hand::Down }, { "Waving", buddies::Hand::Down, buddies::Hand::High }, { "Cheering", buddies::Hand::Up, buddies::Hand::Up },
	{ "Strong", buddies::Hand::Flex, buddies::Hand::Flex }, { "Hands on hips", buddies::Hand::Hip, buddies::Hand::Hip }, { "Clapping", buddies::Hand::Clap, buddies::Hand::Clap },
	{ "Arms crossed", buddies::Hand::Cross, buddies::Hand::Cross }, { "Thinking", buddies::Hand::Hip, buddies::Hand::Face } };
const struct { const char* name; buddies::Mood mood; } MOODS[] = {
	{ "As they are", buddies::Mood::Own }, { "Happy", buddies::Mood::Happy }, { "Laughing", buddies::Mood::Laugh }, { "Singing", buddies::Mood::Sing }, { "Amazed", buddies::Mood::Wow },
	{ "Winking", buddies::Mood::Wink }, { "Cool", buddies::Mood::Cool }, { "In love", buddies::Mood::Love }, { "Shy", buddies::Mood::Shy }, { "Sleepy", buddies::Mood::Sleepy },
	{ "Dizzy", buddies::Mood::Dizzy }, { "Sad", buddies::Mood::Sad }, { "Cross", buddies::Mood::Cross } };
const float CLOSER[] = { 1, 1.35f, 1.8f, 2.4f };

struct Field { int w, h; std::vector<float> v; };

// three soft boxes after each other are as good as the round blur of a drawing program, and take the same time at any size
Field blurred(const Field& in, float sigma)
{
	Field a = in, b = in;
	const int r = std::max(1, (int)(sigma * .94f + .5f));
	const float part = 1.f / (2 * r + 1);
	for (int pass = 0; pass < 3; pass++)
		for (int way = 0; way < 2; way++)
		{
			const int n = way ? a.h : a.w, m = way ? a.w : a.h, step = way ? a.w : 1, next = way ? 1 : a.w;
			for (int j = 0; j < m; j++)
			{
				const float* from = &a.v[(size_t)j * next];
				float* to = &b.v[(size_t)j * next];
				float sum = 0;
				for (int i = -r; i < n; i++)
				{
					if (i + r < n) sum += from[(size_t)(i + r) * step];
					if (i - r - 1 >= 0) sum -= from[(size_t)(i - r - 1) * step];
					if (i >= 0) to[(size_t)i * step] = sum * part;
				}
			}
			std::swap(a, b);
		}
	return a;
}

inline float one(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

uint32_t lit(uint32_t q, float times, float plus)	// (multiplied already: no brighter than it is solid)
{
	const float o = q >> 24;
	auto ch = [&](int sh) { return (uint32_t)std::min(o, std::max(0.f, (q >> sh & 255) * times + plus * o) + .5f) << sh; };
	return (q & 0xff000000u) | ch(16) | ch(8) | ch(0);
}

}

const std::vector<StickerKind>& stickerKinds()
{
	static const std::vector<StickerKind> all = {
		{ "cat", "Cat", "Animals", 0xff8f7bff, "buddy", false }, { "sloth", "Sloth", "Animals", 0xff7fdc9a, "", false }, { "frog", "Frog", "Animals", 0xffffc64f, "", false },
		{ "fox", "Fox", "Animals", 0xff5cc9b8, "", false }, { "penguin", "Penguin", "Animals", 0xff6fc8ff, "gang", false }, { "axolotl", "Axolotl", "Animals", 0xff4fb5e8, "", true },
		{ "hedgehog", "Hedgehog", "Animals", 0xffa6db6b, "friend", false }, { "octopus", "Octopus", "Animals", 0xff3f8df0, "", false }, { "bee", "Bee", "Animals", 0xff86c5fb, "", false },
		{ "owl", "Owl", "Animals", 0xff4b3fa8, "", true },
		{ "ice", "Ice lolly", "Food and sweets", 0xff5fd0ff, "short", false }, { "pizza", "Pizza", "Food and sweets", 0xff6fd58f, "ten", false }, { "ramen", "Ramen", "Food and sweets", 0xffffa65f, "hour", false },
		{ "doughnut", "Doughnut", "Food and sweets", 0xff7fd6ef, "", false }, { "pretzel", "Pretzel", "Food and sweets", 0xffe86a7c, "", false }, { "sushi", "Sushi", "Food and sweets", 0xff8fd8b0, "", false },
		{ "popcorn", "Popcorn", "Food and sweets", 0xff5b8df0, "", false }, { "watermelon", "Watermelon", "Food and sweets", 0xffffd166, "", false }, { "cupcake", "Cupcake", "Food and sweets", 0xff9a86ff, "", true },
		{ "lemonade", "Lemonade", "Food and sweets", 0xffff9fc4, "", false },
		{ "moon", "Moon", "Space and weather", 0xff4b3fa8, "", false }, { "rocket", "Rocket", "Space and weather", 0xffffd04f, "explorer", false }, { "planet", "Planet", "Space and weather", 0xff3b2f86, "", true },
		{ "sun", "Sun", "Space and weather", 0xff66c6ff, "week", false }, { "rainbow", "Rainbow", "Space and weather", 0xff9fdcff, "", false }, { "storm", "Storm cloud", "Space and weather", 0xffffc861, "", false },
		{ "comet", "Comet", "Space and weather", 0xff3d3591, "", true }, { "ufo", "Flying saucer", "Space and weather", 0xff5a49c0, "", false }, { "umbrella", "Umbrella", "Space and weather", 0xff7cc7ee, "back", false },
		{ "snowflake", "Snowflake", "Space and weather", 0xff4f8fe6, "", false },
		{ "robot", "Robot", "Inventor things", 0xffff9fc4, "", true }, { "printer", "3D printer", "Inventor things", 0xffffd98a, "", false }, { "cassette", "Cassette", "Inventor things", 0xff7ee0cf, "collector", false },
		{ "bulb", "Light bulb", "Inventor things", 0xff7a6bf0, "museum", false }, { "handheld", "Handheld", "Inventor things", 0xffffb765, "first", false }, { "toolbox", "Toolbox", "Inventor things", 0xff8fd4ff, "homemade", false },
		{ "headphones", "Headphones", "Inventor things", 0xffffcf5e, "", false }, { "camera", "Camera", "Inventor things", 0xffff93a8, "traveller", false }, { "plane", "Paper plane", "Inventor things", 0xff5db8f5, "air", false },
		{ "magnet", "Magnet", "Inventor things", 0xff8be0b4, "", false } };
	return all;
}

Sprite dressUp(const Sprite& art, int look, uint32_t ground)
{
	const int w = art.w, h = art.h;
	const float k = w / 288.f;
	Sprite out(w, h);
	if (look == 3)
	{
		// a round button badge: a white edge, its ground lit from the upper left, the drawing on it and a shine
		Picture small;
		small.w = w; small.h = h; small.px = art.px;
		for (uint32_t& q : small.px)	// (as resized takes it: not multiplied)
		{
			const uint32_t o = q >> 24;
			if (o && o < 255) { auto ch = [&](int sh) { return std::min(255u, (q >> sh & 255) * 255 / o) << sh; }; q = o << 24 | ch(16) | ch(8) | ch(0); }
		}
		const int n = (int)(w * .76f);
		const Sprite in = resized(small, n, n);
		Sprite on(w, h);
		put(on, in, (w - n) / 2, (h - n) / 2);
		const float c = w / 2.f;
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				const float u = (x + .5f - c) / k, v = (y + .5f - c) / k, r = std::hypot(u, v), aa = k;
				uint32_t q = solid(0xff2a1c66, one((134 - std::hypot(u, v - 6)) / 12) * .3f);
				q = over(q, solid(0xffffffff, one((126 - r) * aa + .5f)));
				const float far = std::hypot(u + 34, v + 50) / 200;
				const uint32_t g = far < .6f ? mix(mix(ground, 0xffffffff, .45f), ground, one(far / .6f)) : mix(ground, 0xff32145a, one((far - .6f) / .4f) * .3f);
				const float disc = one((118 - r) * aa + .5f);
				q = over(q, solid(g, disc));
				q = over(q, on.px[(size_t)y * w + x]);
				// (the shine: an arc along the upper left edge, soft at both ends)
				const float a = std::atan2(v, u), along = one(1 - std::fabs(a + 2.36f) / .75f);
				q = over(q, solid(0xffffffff, one((5.5f - std::fabs(r - 105)) * aa + .5f) * std::min(1.f, along * 4) * .7f));
				out.px[(size_t)y * w + x] = q;
			}
		return out;
	}
	Field solid_{ w, h, std::vector<float>(art.px.size()) };
	for (size_t i = 0; i < art.px.size(); i++) solid_.v[i] = (art.px[i] >> 24) / 255.f;
	// the rim: the drawing's own outline, further out and rounder
	Field rim = blurred(solid_, (look == 1 ? 8 : 3.5f) * k);
	for (float& v : rim.v) v = one(26 * v - 1.6f);
	const Field dark = blurred(rim, 3.5f * k);
	Field up, low;
	const float high = look == 1 ? 17 : 9, rise = look == 1 ? 5 : 2;
	if (look)
	{
		// how high it stands: a big swelling for the light, a smaller one at the edge for the shine
		up = blurred(rim, 9 * k);
		low = blurred(rim, 3.5f * k);
	}
	const float ex = -.329f, ey = -.469f, ez = .819f;	// (where the light is)
	const float len = std::sqrt(ex * ex + ey * ey + (ez + 1) * (ez + 1)), hx = ex / len, hy = ey / len, hz = (ez + 1) / len;
	const int fall = (int)(4 * k + .5f);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
		{
			const size_t i = (size_t)y * w + x;
			uint32_t q = solid(0xff2a1c66, (y >= fall ? dark.v[i - (size_t)fall * w] : 0) * .38f);
			if (rim.v[i] > 0)
			{
				uint32_t s = over(solid(0xffffffff, rim.v[i]), art.px[i]);
				if (look)
				{
					const int xa = std::max(0, x - 1), xb = std::min(w - 1, x + 1), ya = std::max(0, y - 1), yb = std::min(h - 1, y + 1);
					auto slope = [&](const Field& f, float scale, float& nx, float& ny, float& nz)
					{
						nx = -scale * (f.v[(size_t)y * w + xb] - f.v[(size_t)y * w + xa]) / 2 * k; ny = -scale * (f.v[(size_t)yb * w + x] - f.v[(size_t)ya * w + x]) / 2 * k;
						const float l = 1 / std::sqrt(nx * nx + ny * ny + 1);
						nx *= l; ny *= l; nz = l;
					};
					float nx, ny, nz;
					slope(up, high, nx, ny, nz);
					const float light = std::max(0.f, nx * ex + ny * ey + nz * ez) / ez;	// (1 where it lies flat)
					slope(low, rise, nx, ny, nz);
					const float shine = std::pow(std::max(0.f, nx * hx + ny * hy + nz * hz), 26.f) - std::pow(hz, 26.f);
					s = lit(s, look == 1 ? .36f + .64f * light : .6f + .4f * light, std::max(0.f, shine) * (look == 1 ? .9f : .6f));
				}
				q = over(q, s);
			}
			out.px[i] = q;
		}
	return out;
}

// what is solid of it, as large as a sticker may be, in the middle
static Sprite centred(const Sprite& s, float most)
{
	int x0 = s.w, y0 = s.h, x1 = 0, y1 = 0;
	for (int y = 0; y < s.h; y++)
		for (int x = 0; x < s.w; x++)
			if (s.px[(size_t)y * s.w + x] >> 24 > 24) { x0 = std::min(x0, x); x1 = std::max(x1, x + 1); y0 = std::min(y0, y); y1 = std::max(y1, y + 1); }
	Sprite out(PX, PX);
	if (x1 <= x0) return out;
	Picture p;
	p.w = x1 - x0; p.h = y1 - y0;
	for (int y = y0; y < y1; y++)
		for (int x = x0; x < x1; x++)
		{
			const uint32_t q = s.px[(size_t)y * s.w + x], o = q >> 24;
			auto ch = [&](int sh) { return std::min(255u, (q >> sh & 255) * 255 / o) << sh; };
			p.px.push_back(o ? o << 24 | ch(16) | ch(8) | ch(0) : 0);
		}
	const float k = most * K / std::max(p.w, p.h);
	const Sprite one_ = resized(p, (int)(p.w * k), (int)(p.h * k));
	put(out, one_, (PX - one_.w) / 2, (PX - one_.h) / 2);
	return out;
}

Sprite figureOf(const buddies::Buddy& who, bool whole, int pose, int mood)
{
	const int n = 480;
	buddies::Move m;
	m.pose = m.was = { POSES[std::max(0, std::min((int)std::size(POSES) - 1, pose))].left, POSES[std::max(0, std::min((int)std::size(POSES) - 1, pose))].right };
	m.mood = MOODS[std::max(0, std::min((int)std::size(MOODS) - 1, mood))].mood;
	m.time = .62f;
	m.yaw = .12f;
	auto drawn = [&](float feet, float high)
	{
		Canvas black(n, n), white(n, n);
		std::fill(white.px.begin(), white.px.end(), 0xffffffffu);
		for (Canvas* c : { &black, &white }) buddies::drawBuddies(*c, { { &who, W / 2, feet, high, m } }, 1, false);
		Sprite s(n, n);
		for (size_t i = 0; i < s.px.size(); i++)
		{
			const uint32_t b = black.px[i], o = 255 - ((white.px[i] >> 8 & 255) - std::min(white.px[i] >> 8 & 255, b >> 8 & 255));
			auto ch = [&](int sh) { return std::min(o, b >> sh & 255) << sh; };
			s.px[i] = o << 24 | ch(16) | ch(8) | ch(0);
		}
		return s;
	};
	Sprite s = drawn(600, 540);
	if (whole) return centred(s, 236);
	// Down to the shoulders: large enough that the head fills it, wherever its top is on somebody small or tall, and cut
	// round below
	int first = 0;
	while (first < n * n - 1 && s.px[(size_t)first] >> 24 < 200) first++;
	const float unit = W / n, head = 600 - first / n * unit, big = 1000;
	s = drawn(50 + head * big / 540, big);
	const float cy = 300, r = 250;
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++)
		{
			const float u = (x + .5f) * unit - W / 2, v = (y + .5f) * unit - cy;
			const float on = v > 0 ? one((r - std::hypot(u, v)) / unit + .5f) : one((r - std::fabs(u)) / unit + .5f);
			if (on < 1) s.px[(size_t)y * n + x] = dimmed(s.px[(size_t)y * n + x], (uint32_t)(on * 256));
		}
	return centred(s, 232);
}

Sprite cutOut(const Picture& photo, bool heart, float closer, float up)
{
	Sprite out(PX, PX);
	if (photo.empty()) return out;
	const int side = std::max(1, (int)(std::min(photo.w, photo.h) / std::max(1.f, closer)));
	const int x0 = (photo.w - side) / 2, y0 = std::max(0, std::min(photo.h - side, (int)((photo.h - side) * (.5f - up / 2))));
	Picture p;
	p.w = p.h = side;
	for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) p.px.push_back(photo.px[(size_t)(y0 + y) * photo.w + x0 + x] | 0xff000000u);
	const int n = (int)(228 * K);
	Sprite s = resized(p, n, n);
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++)
		{
			float on;
			const float u = (x + .5f) / n * 2 - 1, v = (y + .5f) / n * 2 - 1;
			if (!heart) on = one((1 - std::hypot(u, v)) * n / 2 + .5f);
			else
			{
				// (two round shoulders and a point: how far inside, by the slope there)
				auto f = [](float a, float b) { a = std::fabs(a) * 1.17f; b = .18f - b * 1.13f; const float q = a * a + b * b - 1; return a * a * b * b * b - q * q * q; };
				const float e = 1.f / n, gx = (f(u + e, v) - f(u - e, v)) / (2 * e), gy = (f(u, v + e) - f(u, v - e)) / (2 * e);
				on = one(f(u, v) / std::max(.05f, std::hypot(gx, gy)) * n / 2 + .5f);
			}
			if (on < 1) s.px[(size_t)y * n + x] = dimmed(s.px[(size_t)y * n + x], (uint32_t)(on * 256));
		}
	put(out, s, (PX - n) / 2, (PX - n) / 2);
	return out;
}

// ---- what the card has ----------------------------------------------------------------------------------------------

Stickers::Stickers(System& sys, const std::string& assets) : dice((unsigned)time(nullptr) * 2654435761u ^ (unsigned)getpid()), sys(sys), assets(assets), art(new Art(assets)) { load(); }
Stickers::~Stickers() = default;

static std::vector<std::string> fields(const std::string& line)
{
	std::vector<std::string> out;
	std::istringstream in(line);
	for (std::string f; std::getline(in, f, '\t');) out.push_back(f);
	return out;
}

void Stickers::load()
{
	std::ifstream f(sys.card() + "/aurora-stickers.txt");
	for (std::string line; std::getline(f, line);)
	{
		const std::vector<std::string> v = fields(line);
		if (v.size() < 2) continue;
		if (v[0] == "since") since = atol(v[1].c_str());
		if (v[0] == "new") unseen.insert(v[1]);
		if (v.size() < 3) continue;
		if (v[0] == "have" && kindOf(v[1])) have[v[1]] = v[2];
		if (v[0] == "day") given[atol(v[1].c_str())] = atoi(v[2].c_str());
		if (v[0] == "look") looks[v[1]] = std::max(0, std::min(DRESSES - 1, atoi(v[2].c_str())));
		if (v[0] == "own" && v[1].find('/') == std::string::npos && (int)mine.size() < OWN && !access(fileOf(v[1]).c_str(), R_OK))
			mine.push_back({ v[1], v[2], v.size() > 3 ? v[3] : "Mine" });
	}
	for (auto i = unseen.begin(); i != unseen.end();) i = have.count(*i) ? std::next(i) : unseen.erase(i);
	std::ifstream g(sys.card() + "/aurora-stuck.txt");
	std::set<int> numbers[2];	// (the home screen's and the cards' are counted each by themselves)
	for (std::string line; std::getline(g, line);)
	{
		const std::vector<std::string> v = fields(line);
		if (v.size() < 7) continue;
		Stuck s;
		s.id = atoi(v[0].c_str()); s.what = v[1]; s.look = std::max(0, std::min(DRESSES - 1, atoi(v[2].c_str())));
		s.x = strtof(v[3].c_str(), nullptr); s.y = strtof(v[4].c_str(), nullptr); s.size = strtof(v[5].c_str(), nullptr); s.turn = strtof(v[6].c_str(), nullptr);
		if (v.size() > 7) s.on = v[7];
		const bool known = kindOf(s.what) || std::any_of(mine.begin(), mine.end(), [&](const Own& o) { return o.id == s.what; });
		// (a card may be written on anywhere: nothing from it may be drawn a mile wide)
		if (!known || s.id <= 0 || !std::isfinite(s.x + s.y + s.size + s.turn) || std::fabs(s.x) > 20 || std::fabs(s.y) > 20 || s.size < .05f || s.size > 8) continue;
		const bool folk_ = !s.on.compare(0, 5, "folk:");
		if (!numbers[folk_].insert(s.id).second) continue;
		std::vector<Stuck>& to = folk_ ? cards : home;
		if (to.size() < (&to == &home ? (size_t)Home::STICKERS : 400)) to.push_back(s);
	}
}

// written beside it and renamed: a card pulled out mid-write leaves the old one whole
static bool writeLines(const std::string& file, const std::string& text)
{
	const std::string tmp = file + ".new";
	FILE* f = fopen(tmp.c_str(), "w");
	if (!f) return false;
	bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
	ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
	ok = fclose(f) == 0 && ok;
	if (ok && !std::rename(tmp.c_str(), file.c_str())) return true;
	std::remove(tmp.c_str());
	return false;
}

bool Stickers::save() const
{
	std::string t = "since\t" + std::to_string(since) + "\n";
	for (const auto& h : have) t += "have\t" + h.first + "\t" + h.second + "\n";
	for (const Own& o : mine) t += "own\t" + o.id + "\t" + o.date + "\t" + o.name + "\n";
	for (const std::string& n : unseen) t += "new\t" + n + "\n";
	for (const auto& d : given) t += "day\t" + std::to_string(d.first) + "\t" + std::to_string(d.second) + "\n";
	for (const auto& l : looks) if (l.second) t += "look\t" + l.first + "\t" + std::to_string(l.second) + "\n";
	return writeLines(sys.card() + "/aurora-stickers.txt", t);
}

bool Stickers::saveOn() const
{
	std::string t;
	for (const auto* v : { &home, &cards })
		for (const Stuck& s : *v)
		{
			char at_[96];
			snprintf(at_, sizeof at_, "\t%d\t%.4f\t%.4f\t%.4f\t%.4f\t", s.look, s.x, s.y, s.size, s.turn);
			t += std::to_string(s.id) + "\t" + s.what + at_ + s.on + "\n";
		}
	return writeLines(sys.card() + "/aurora-stuck.txt", t);
}

void Stickers::keep(const std::vector<Stuck>& onHome)
{
	auto same = [](const Stuck& a, const Stuck& b) { return a.id == b.id && a.what == b.what && a.look == b.look && a.on == b.on && a.x == b.x && a.y == b.y && a.size == b.size && a.turn == b.turn; };
	if (onHome.size() == home.size() && std::equal(home.begin(), home.end(), onHome.begin(), same)) return;
	home = onHome;
	saveOn();
}

const StickerKind* Stickers::kindOf(const std::string& id) const
{
	for (const StickerKind& k : stickerKinds()) if (id == k.id) return &k;
	return nullptr;
}

uint32_t Stickers::groundOf(const std::string& id) const
{
	if (const StickerKind* k = kindOf(id)) return k->ground;
	static const uint32_t some[] = { 0xff8f7bff, 0xff5fd0ff, 0xffffc64f, 0xffff93b8, 0xff7fdc9a, 0xffffa65f };
	const size_t dash = id.rfind('-');
	return some[(unsigned)atoi(id.c_str() + (dash == std::string::npos ? 0 : dash + 1)) % std::size(some)];
}

static const uint32_t RAW = 0x4b435453;	// "STCK"

Sprite Stickers::artOf(const std::string& id) const
{
	if (kindOf(id)) return resized(image(assets + "/home/stickers/" + id + ".png"), PX, PX);
	Sprite s;
	FILE* f = fopen(fileOf(id).c_str(), "rb");
	if (!f) return s;
	uint32_t head_[3];
	if (fread(head_, sizeof head_, 1, f) == 1 && head_[0] == RAW && head_[1] == (uint32_t)PX && head_[2] == (uint32_t)PX)
	{
		s = Sprite(PX, PX);
		if (fread(s.px.data(), 4, s.px.size(), f) != s.px.size()) s = Sprite();
		// (more colour than there is of it would spill over when it is drawn)
		for (uint32_t& q : s.px) { const uint32_t o = q >> 24; q = o << 24 | std::min(o, q >> 16 & 255) << 16 | std::min(o, q >> 8 & 255) << 8 | std::min(o, q & 255); }
	}
	fclose(f);
	return s;
}

static std::shared_ptr<Layers> layersOf(Sprite s)
{
	auto l = std::make_shared<Layers>();
	l->full = std::move(s);
	l->half = halved(l->full);
	l->quarter = halved(l->half);
	return l;
}

// look -1: one that isn't yours yet, only its shape
std::shared_ptr<const Layers> Stickers::pictureOf(const std::string& id, int look, bool now)
{
	const std::string name = id + "/" + std::to_string(look) + (look < 0 ? lookStamp() : "");
	const auto it = kept.find(name);
	if (it != kept.end()) { it->second.used = ++used; return it->second.pic; }
	if (!now && fresh <= 0) { waits = true; return nullptr; }
	fresh--;
	Sprite s = artOf(id);
	if (s.empty()) return nullptr;
	if (look < 0) { const uint32_t col = mix(PAPER, SUB, .38f); for (uint32_t& q : s.px) q = solid(col, (q >> 24) / 255.f); }
	else s = dressUp(s, look, groundOf(id));
	// (each is half a megabyte)
	if (kept.size() >= 72) kept.erase(std::min_element(kept.begin(), kept.end(), [](const auto& a, const auto& b) { return a.second.used < b.second.used; }));
	Kept& k = kept[name];
	k.pic = layersOf(std::move(s)); k.used = ++used;
	return k.pic;
}

Dressed Stickers::dressed(const Stuck& s)
{
	Dressed d;
	const StickerKind* k = kindOf(s.what);
	d.name = k ? k->name : "Mine";
	for (const Own& o : mine) if (o.id == s.what) d.name = o.name;
	d.rare = k && k->rare;
	d.pic = pictureOf(s.what, s.look, true);
	d.strong = mix(groundOf(s.what), 0xffffffff, .25f);
	d.light = mix(groundOf(s.what), 0xffffffff, .8f);
	return d;
}

int Stickers::count() const { return (int)have.size(); }

std::vector<std::string> Stickers::earn(const std::vector<Badge>& badges, const std::vector<PlayDay>& days, long today)
{
	std::vector<std::string> out;
	auto get = [&](const StickerKind& k, long day) { have[k.id] = dateOf(day); unseen.insert(k.id); out.push_back(k.name); };
	for (const StickerKind& k : stickerKinds())
		if (*k.badge && !have.count(k.id))
			for (const Badge& b : badges) if (b.id == k.badge && !b.date.empty()) { get(k, today); break; }
	// (from the day there are stickers on; a clock that was wrong once must not hold them up)
	if (!since || since > today) since = today;
	for (const PlayDay& d : days)
	{
		if (d.number < since || d.number > today) continue;
		const int due = d.seconds >= 3600 ? A_DAY : d.seconds >= 900 ? 1 : 0;
		while (given[d.number] < due)
		{
			given[d.number]++;
			std::vector<const StickerKind*> usual, rare;
			for (const StickerKind& k : stickerKinds()) if (!*k.badge && !have.count(k.id)) (k.rare ? rare : usual).push_back(&k);
			if (usual.empty() && rare.empty()) break;
			auto roll = [&] { dice = dice * 1103515245u + 12345; return dice >> 16; };
			const std::vector<const StickerKind*>& from_ = usual.empty() || (!rare.empty() && roll() % 8 == 0) ? rare : usual;
			get(*from_[roll() % from_.size()], d.number);
		}
		if (!given[d.number]) given.erase(d.number);
	}
	if (!out.empty()) { save(); list(); }
	return out;
}

// ---- the page -------------------------------------------------------------------------------------------------------

void Stickers::list()
{
	const std::string was = ids.empty() ? "" : ids[(size_t)sel];
	ids.assign(1, "+");
	for (const Own& o : mine) ids.push_back(o.id);
	for (const StickerKind& k : stickerKinds()) ids.push_back(k.id);
	sel = std::max(0, std::min(sel, (int)ids.size() - 1));
	for (size_t i = 0; i < ids.size(); i++) if (ids[i] == was) sel = (int)i;
}

void Stickers::open(std::vector<buddies::Buddy> own)
{
	folk = std::move(own);
	at = Album;
	message.clear();
	asked = Wish(); sure = finger = false;
	hand.on = false; aimed = 0;
	for (auto& v : values) for (int& i : v) i = 0;
	from = folk.empty() ? 1 : 0;
	previewFor.clear();
	list();
	select(sel ? sel : 1);
	for (size_t i = 0; i < ids.size(); i++) if (unseen.count(ids[i])) { select((int)i); break; }
	scroll = goal;
}

bool Stickers::choose(const std::string& id)
{
	for (size_t i = 0; i < ids.size(); i++) if (ids[i] == id) { select((int)i); return true; }
	return false;
}

void Stickers::select(int i)
{
	sel = std::max(0, std::min((int)ids.size() - 1, i));
	sure = false;
	chosenAt = clock;
	const float y = sel / COLS * STEP;
	const float all = std::max(0.f, ((int)ids.size() + COLS - 1) / COLS * STEP - (LOW - TOP));
	goal = std::min(all, std::max(std::min(goal, y), y + STEP - (LOW - TOP)));
	goal = std::max(0.f, goal);
}

int Stickers::lookOf(const std::string& id) const { const auto it = looks.find(id); return it == looks.end() ? 0 : it->second; }

void Stickers::nextLook()
{
	const std::string& id = chosen();
	if (id == "+" || (kindOf(id) && !has(id))) return;
	looks[id] = (lookOf(id) + 1) % DRESSES;
	chosenAt = clock;
	save();
}

void Stickers::use()
{
	const std::string& id = chosen();
	if (id == "+")
	{
		if ((int)mine.size() >= OWN) { message = "You have " + std::to_string(OWN) + " of your own: throw one away first"; return; }
		at = Make; line = 0;
		return;
	}
	if (kindOf(id) && !has(id)) { message = *kindOf(id)->badge ? "It comes with an achievement" : "Play a little: it may be the next one"; return; }
	toWhere(true);
}

void Stickers::toWhere(bool put)
{
	placing = put;
	if (folk.empty()) { place = 0; goTo(0); return; }
	place = 0;
	at = Where;
}

// 0 the home screen, then the Starfolks
void Stickers::goTo(int n)
{
	if (n > 0 && n <= (int)folk.size()) { toCard(folk[(size_t)n - 1]); return; }
	asked.any = true;
	asked.what = placing ? chosen() : "";
	asked.look = placing ? lookOf(chosen()) : 0;
	at = Album;
}

const buddies::Buddy* Stickers::whose() const
{
	for (const buddies::Buddy& b : folk) if ("folk:" + buddies::rareKey(b) == cardOf) return &b;
	return nullptr;
}

std::vector<int> Stickers::onThis() const
{
	std::vector<std::pair<float, int>> all;
	for (const Stuck& s : cards) if (s.on == cardOf) all.push_back({ s.x + s.y * .01f, s.id });
	std::sort(all.begin(), all.end());
	std::vector<int> out;
	for (const auto& a : all) out.push_back(a.second);
	return out;
}

void Stickers::toCard(const buddies::Buddy& who)
{
	cardOf = "folk:" + buddies::rareKey(who);
	const std::vector<int> there = onThis();
	if (!placing && there.empty()) { message = "Nothing on " + (who.name.empty() ? std::string("this") : who.name) + "'s card yet"; return; }
	if (placing && (int)there.size() >= ON_A_CARD) { message = "This card is full"; return; }
	at = Card;
	letGo = 0;
	if (placing)
	{
		Stuck s;
		s.what = chosen(); s.look = lookOf(s.what);
		hand.take(s, 130, 190, 110, true);
	}
	else aimed = there[0];
}

void Stickers::hands(int did)
{
	if (did == Hand::Nothing) return;
	hand.on = false;
	Stuck s = hand.s;
	if (did == Hand::Back) { if (hand.fresh) at = Album; return; }
	if (hand.fresh && did == Hand::Off) { at = Album; return; }
	if (!hand.fresh) cards.erase(std::remove_if(cards.begin(), cards.end(), [&](const Stuck& o) { return o.id == s.id; }), cards.end());
	if (did == Hand::Done)
	{
		if (hand.fresh) for (const Stuck& o : cards) s.id = std::max(s.id, o.id);
		if (hand.fresh) s.id++;
		s.on = cardOf;
		s.x = (hand.x - W / 2) / 100; s.y = (hand.y - H / 2) / 100; s.size = hand.size / 100; s.turn = hand.turn;
		cards.push_back(s);
		letGo = s.id; letGoAt = clock;
	}
	if (!saveOn()) message = "The card is full or can't be written";
}

bool Stickers::cardKey(Key k)
{
	if (hand.on) { hands(hand.key(k)); return true; }
	const std::vector<int> all = onThis();
	int i = 0;
	for (int n = 0; n < (int)all.size(); n++) if (all[(size_t)n] == aimed) i = n;
	if (k == Key::B || all.empty()) { at = Album; aimed = 0; return true; }
	if (!aimed) { aimed = all.back(); return true; }
	if (k == Key::Left || k == Key::Up) i = (i + (int)all.size() - 1) % (int)all.size();
	if (k == Key::Right || k == Key::Down) i = (i + 1) % (int)all.size();
	aimed = all[(size_t)i];
	if (k == Key::A || k == Key::X)
		for (const Stuck& s : cards)
			if (s.id == aimed)
			{
				hand.take(s, W / 2 + s.x * 100, H / 2 + s.y * 100, s.size * 100, false);
				if (k == Key::X) hands(Hand::Off);
				aimed = 0;
				break;
			}
	return true;
}

void Stickers::throwAway()
{
	const std::string id = chosen();
	const auto it = std::find_if(mine.begin(), mine.end(), [&](const Own& o) { return o.id == id; });
	if (it == mine.end()) return;
	if (!sure) { sure = true; message = "Press it once more to throw it away"; return; }
	mine.erase(it);
	cards.erase(std::remove_if(cards.begin(), cards.end(), [&](const Stuck& s) { return s.what == id; }), cards.end());
	looks.erase(id);
	std::remove(fileOf(id).c_str());
	for (int l = 0; l < DRESSES; l++) kept.erase(id + "/" + std::to_string(l));
	save(); saveOn();
	thrown = id;
	list();
	select(sel);
}

int Stickers::countOf(int row) const
{
	if (row == 0) return 2;
	if (!from) return row == 1 ? (int)folk.size() : row == 2 ? 2 : row == 3 ? (int)std::size(POSES) : (int)std::size(MOODS);
	return row == 1 ? (photos ? photos() : 0) : row == 2 ? 2 : row == 3 ? (int)std::size(CLOSER) : 3;
}

std::string Stickers::choiceOf(int row) const
{
	const int v = row < ROWS ? values[from][row] : 0;
	if (row == 0) return from ? "A photo" : "A Starfolk";
	if (!countOf(row)) return from ? "No photos yet" : "No Starfolks yet";
	if (!from) return row == 1 ? (folk[(size_t)v].name.empty() ? "Starfolk" : folk[(size_t)v].name) : row == 2 ? (v ? "Head and shoulders" : "All of them") : row == 3 ? POSES[v].name : MOODS[v].name;
	static const char* const NEAR[] = { "All of it", "A little closer", "Closer", "Very close" };
	static const char* const HIGH[] = { "The middle", "The upper part", "The lower part" };
	return row == 1 ? std::to_string(v + 1) + " of " + std::to_string(countOf(1)) : row == 2 ? (v ? "A heart" : "A circle") : row == 3 ? NEAR[v] : HIGH[v];
}

void Stickers::turnRow(int row, int by)
{
	message.clear();
	if (row == 0) { from = !from; return; }
	const int n = countOf(row);
	if (row < ROWS && n) values[from][row] = (values[from][row] + by + n) % n;
}

bool Stickers::preparePreview()
{
	std::string want = std::to_string(from) + lookName();
	for (int v : values[from]) want += "," + std::to_string(v);
	const std::string dressedFor = want + "/" + std::to_string(makeLook);
	if (previewFor == dressedFor) return preview != nullptr;
	if (previewFor.compare(0, want.size() + 1, want + "/") || made.empty())
	{
		made = Sprite();
		preview.reset();
		const int i = values[from][1];
		if (!countOf(1)) { previewFor = dressedFor; return false; }
		if (!from) made = figureOf(folk[(size_t)i], !values[0][2], values[0][3], values[0][4]);
		else
		{
			const auto p = photo ? photo(i, 480, 480) : nullptr;
			if (!p) { waits = true; return false; }
			made = cutOut(*p, values[1][2], CLOSER[values[1][3]], values[1][4] == 1 ? 1.f : values[1][4] == 2 ? -1.f : 0.f);
		}
		chosenAt = clock;
	}
	int n = 0;
	for (const Own& o : mine) n = std::max(n, atoi(o.id.c_str() + 3));
	preview = layersOf(dressUp(made, makeLook, groundOf("me-" + std::to_string(n + 1))));
	previewFor = dressedFor;
	return true;
}

void Stickers::make()
{
	if (!countOf(1)) { message = from ? "Put photos in the card's pictures folder" : "Make a Starfolk first"; return; }
	if (!preparePreview() || made.empty()) { message = "One moment"; return; }
	int n = 0;
	for (const Own& o : mine) n = std::max(n, atoi(o.id.c_str() + 3));
	Own o;
	o.id = "me-" + std::to_string(n + 1);
	o.date = dateOf(dayOf((long)time(nullptr)));
	o.name = from ? "My photo" : folk[(size_t)values[0][1]].name.empty() ? "Starfolk" : folk[(size_t)values[0][1]].name;
	for (char& c : o.name) if (c == '\t' || c == '\n') c = ' ';
	mkdir((sys.card() + "/stickers").c_str(), 0755);
	const std::string file = fileOf(o.id), tmp = file + ".new";
	FILE* f = fopen(tmp.c_str(), "wb");
	const uint32_t head_[3] = { RAW, (uint32_t)PX, (uint32_t)PX };
	bool ok = f && fwrite(head_, sizeof head_, 1, f) == 1 && fwrite(made.px.data(), 4, made.px.size(), f) == made.px.size();
	if (f) ok = !fclose(f) && ok;
	ok = ok && !std::rename(tmp.c_str(), file.c_str());
	if (ok) { mine.insert(mine.begin(), o); looks[o.id] = makeLook; ok = save(); if (!ok) { mine.erase(mine.begin()); std::remove(file.c_str()); } }
	if (!ok) { std::remove(tmp.c_str()); message = "The card is full or can't be written"; return; }
	at = Album;
	list();
	choose(o.id);
	message = "Your new sticker is ready";
}

// Album's strip: stick it on, its look, change those that are on
void Stickers::press(int button)
{
	if (button == 0) use();
	if (button == 1) nextLook();
	if (button == 2) toWhere(false);
}

bool Stickers::key(Key k)
{
	const bool wasSure = sure;
	message.clear();
	if (k != Key::L) sure = false;
	if (at == Card) return cardKey(k);
	if (at == Where)
	{
		const int n = (int)folk.size() + 1;
		if (k == Key::B) at = Album;
		if (k == Key::Left) place = std::max(0, place - 1);
		if (k == Key::Right) place = std::min(n - 1, place + 1);
		if (k == Key::Up && place >= WHERE_COLS) place -= WHERE_COLS;
		if (k == Key::Down) place = std::min(n - 1, place + WHERE_COLS);
		if (k == Key::A) goTo(place);
		return true;
	}
	if (at == Make)
	{
		if (k == Key::B) at = Album;
		if (k == Key::Up) line = std::max(0, line - 1);
		if (k == Key::Down) line = std::min(ROWS, line + 1);
		if (k == Key::Left || k == Key::Right) turnRow(line, k == Key::Left ? -1 : 1);
		if (k == Key::Y) makeLook = (makeLook + 1) % DRESSES;
		if (k == Key::A) { if (line == ROWS) make(); else turnRow(line, 1); }
		return true;
	}
	if (k == Key::B) { if (!unseen.empty()) { unseen.clear(); save(); } return false; }
	const int n = (int)ids.size();
	if (k == Key::Left) select(sel - 1);
	if (k == Key::Right) select(sel + 1);
	if (k == Key::Up && sel >= COLS) select(sel - COLS);
	if (k == Key::Down && sel / COLS < (n - 1) / COLS) select(std::min(n - 1, sel + COLS));
	if (k == Key::A) use();
	if (k == Key::Y) nextLook();
	if (k == Key::X) toWhere(false);
	if (k == Key::L) { sure = wasSure; throwAway(); }
	return true;
}

void Stickers::touchDown(float x, float y)
{
	finger = true; dragged = false;
	downX = x; downY = lastY = y;
	if (at == Card && hand.on) hand.touchDown(x, y);
}

void Stickers::touchMove(float x, float y)
{
	if (!finger) return;
	if (at == Card && hand.on) { hand.touchMove(x, y); return; }
	if (std::hypot(x - downX, y - downY) > 12) dragged = true;
	if (at == Album && dragged && downY > BAR && downY < LOW)
	{
		const float all = std::max(0.f, ((int)ids.size() + COLS - 1) / COLS * STEP - (LOW - TOP));
		scroll = goal = std::max(0.f, std::min(all, scroll - (y - lastY)));
	}
	lastY = y;
}

bool Stickers::touchUp(float x, float y)
{
	if (!finger) return true;
	finger = false;
	message.clear();
	if (at == Card)
	{
		if (hand.on) { hands(hand.touchUp(x, y)); return true; }
		if (y < BAR) { at = Album; aimed = 0; return true; }
		for (size_t i = cards.size(); i-- > 0;)
		{
			const Stuck& s = cards[i];
			if (s.on != cardOf || std::hypot(x - W / 2 - s.x * 100, y - H / 2 - s.y * 100) > std::max(22.f, s.size * 45)) continue;
			aimed = 0;
			hand.take(s, W / 2 + s.x * 100, H / 2 + s.y * 100, s.size * 100, false);
			break;
		}
		return true;
	}
	if (dragged) return true;
	if (y < BAR && x < 110) { if (at != Album) { at = Album; return true; } return key(Key::B); }
	if (at == Where)
	{
		const int first = std::max(0, place / WHERE_COLS - WHERE_ROWS + 1);
		const int c = (int)((x - 14) / 124), r = (int)((y - 66) / 134), i = (first + r) * WHERE_COLS + c;
		if (x >= 14 && y >= 66 && c < WHERE_COLS && r < WHERE_ROWS && i <= (int)folk.size()) { place = i; goTo(i); }
		return true;
	}
	if (at == Make)
	{
		const int r = y < ROW_Y ? -1 : (int)((y - ROW_Y) / ROW_STEP);
		if (r >= 0 && r < ROWS) { line = r; turnRow(r, x < W / 2 + 40 && x > ROW_X + 170 ? -1 : 1); }
		else if (r >= ROWS) { if (x < W / 2 - 60) makeLook = (makeLook + 1) % DRESSES; else { line = ROWS; make(); } }
		return true;
	}
	if (y >= STRIP) { press(std::min(2, (int)(x / (W / 3)))); return true; }
	if (y < TOP || y >= LOW) return true;
	const int c = (int)((x - LEFT) / STEP), i = (int)((y - TOP + scroll) / STEP) * COLS + c;
	if (x < LEFT || c >= COLS || i >= (int)ids.size()) return true;
	if (i == sel) use(); else select(i);
	return true;
}

bool Stickers::tick(double now)
{
	const float dt = (float)std::min(.1, std::max(0., now - clock));
	clock = now;
	bool more = waits || clock - chosenAt < 1.1 || at == Card || (at == Album && kindOf(chosen()) && kindOf(chosen())->rare && has(chosen()));
	if (std::fabs(goal - scroll) > .5f) { scroll += (goal - scroll) * (1 - std::exp(-dt * 14)); more = true; }
	else if (scroll != goal) { scroll = goal; more = true; }
	if (hand.on && hand.tick(dt)) more = true;
	if (!more || now - drawnAt < .03) return false;
	drawnAt = now;
	return true;
}

// ---- drawing --------------------------------------------------------------------------------------------------------

void Stickers::head(Canvas& c, const std::string& title, const std::string& right)
{
	Pen p(c);
	const float k = c.w / W;
	p.box(-30, -30, 128, BAR + 30, 26, TAB);
	const int n = (int)(46 * k);
	blit(c, resized(image(assets + "/home/tool-home.png"), n, n), (int)(26 * k), (int)(2 * k));
	art->text(c, art->heavy, title, W / 2, 13, 23, INK, 1, 380);
	if (!right.empty()) art->text(c, art->bold, right, W - 24, 17, 17, SUB, 2);
}

void Stickers::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	fresh = 3;	// (each takes a moment on the console: a page full of them comes in a few at a time)
	waits = false;
	Status now = s;
	if (!message.empty()) now.notice = message;
	if (at == Album) drawAlbum(top, bottom, now);
	else if (at == Where) drawWhere(top, bottom, now);
	else if (at == Make) drawMake(top, bottom, now);
	else drawCardPage(top, bottom, now);
	if (!now.notice.empty()) art->news(top, now.notice);
}

void Stickers::drawAlbum(Canvas& top, Canvas& bottom, const Status& s)
{
	const float k = top.w / W, u = bottom.w / W;
	const std::string& id = chosen();
	const StickerKind* kind = kindOf(id);
	const bool mine_ = !kind && id != "+", got = mine_ || (kind && has(id));
	const uint32_t ground = id == "+" ? 0xffb9a9f7 : groundOf(id);
	art->view.compose(top, mix(ground, 0xffffffff, .72f), mix(ground, 0xffffffff, .25f));
	art->status(top, s);
	auto middle = [&](const Sprite& p, float y) { blit(top, p, (int)(W / 2 * k) - p.w / 2, (int)(y * k) - p.h / 2); };
	Pen p(top);
	std::string name, line_, help;
	const Wobble w = wobble((float)(clock - chosenAt));
	if (id == "+")
	{
		p.box(W / 2 - 92, 96, 184, 184, 92, faded(CARD, .85f), 5, ACCENT);
		p.box(W / 2 - 48, 181, 96, 14, 7, ACCENT); p.box(W / 2 - 7, 140, 14, 96, 7, ACCENT);
		name = "Make your own"; line_ = "From a Starfolk or one of your photos"; help = "A Make one";
	}
	else
	{
		const auto pic = pictureOf(id, got ? lookOf(id) : -1, true);
		if (pic) stamp(top, *pic, W / 2 * k, 184 * k, 250 * STICKER_ROOM * k, w.turn * .7f, w.sx, w.sy, 1, kind && kind->rare && got ? (float)std::fmod(clock * .22, 1.) : -1);
		name = kind ? kind->name : dressed({ 0, id }).name;
		if (mine_) line_ = "Made by you";
		else if (got) line_ = std::string(kind->rare ? "Rare! " : "") + kind->theme;
		else if (!*kind->badge) line_ = kind->rare ? "A rare surprise for playing" : "A surprise for playing: up to 2 a day";
		else
		{
			std::string of;
			for (const Badge& b : badges({}, {}, 0, 0)) if (b.id == kind->badge) of = b.name;
			line_ = "Comes with the achievement \"" + of + "\"";
		}
		help = got ? std::string(mine_ ? "L Throw away  " : "") + "X Change  Y Look  A Stick on" : "X Change";
	}
	middle(art->words(art->heavy, name, 36, k, INK, W - 60), 334);
	middle(art->words(art->bold, line_, 20, k, INK, W - 60), 378);
	if (s.notice.empty()) art->hints(top, help);

	art->background(bottom, art->bottomBg);
	Pen q(bottom);
	for (int i = 0; i < (int)ids.size(); i++)
	{
		const float x = LEFT + i % COLS * STEP, y = TOP + i / COLS * STEP - scroll;
		if (y + STEP < BAR || y > LOW) continue;
		if (i == sel) q.box(x, y, SIZE, SIZE, 24, PICK, 4, ACCENT);
		if (ids[(size_t)i] == "+")
		{
			q.box(x + 16, y + 16, SIZE - 32, SIZE - 32, 32, CARD, 3, EDGE);
			q.box(x + 32, y + SIZE / 2 - 3.5f, SIZE - 64, 7, 3.5f, ACCENT); q.box(x + SIZE / 2 - 3.5f, y + 32, 7, SIZE - 64, 3.5f, ACCENT);
			continue;
		}
		const std::string& one_ = ids[(size_t)i];
		const StickerKind* kd = kindOf(one_);
		const bool yours = !kd || has(one_);
		if (const auto pic = pictureOf(one_, yours ? lookOf(one_) : -1, false))
			stamp(bottom, *pic, (x + SIZE / 2) * u, (y + SIZE / 2) * u, 80 * STICKER_ROOM * u, 0, 1, 1, 1, kd && kd->rare && yours ? Hand::foilAt(x, y) + (i == sel ? (float)std::fmod(clock * .22, 1.) : 0) : -1);
		if (unseen.count(one_))
		{
			q.box(x + SIZE - 28, y + 6, 20, 20, 10, 0xffffffff);
			q.box(x + SIZE - 25, y + 9, 14, 14, 7, 0xffff5f8f);
		}
	}
	// (what scrolled under the bar and the buttons)
	q.box(-10, -10, W + 20, TOP + 8, 0, PAPER);
	q.box(-10, LOW, W + 20, H - LOW + 10, 0, PAPER);
	head(bottom, "Stickers", std::to_string(count()) + " of " + std::to_string(stickerKinds().size()));
	const std::string names[3] = { id == "+" ? "Make one" : "Stick on", got ? std::string("Look: ") + DRESS_NAMES[lookOf(id)] : "Look", "Change" };
	for (int i = 0; i < 3; i++)
	{
		const float w3 = W / 3;
		const bool can = i == 2 || (i == 0 ? got || id == "+" : got), main_ = !i && can;
		q.box(i * w3 + 12, STRIP, w3 - 24, STRIP_H, 20, main_ ? ACCENT : CARD, main_ ? 0 : 2, EDGE);
		art->text(bottom, art->heavy, names[i], (i + .5f) * w3, STRIP + 11, 20, main_ ? ON_ACCENT : can ? INK : faded(SUB, .5f), 1, w3 - 40);
	}
}

void Stickers::drawWhere(Canvas& top, Canvas& bottom, const Status& s)
{
	const float k = top.w / W;
	art->scene(top, "buddies", s);
	if (!place) art->show(top, "folder", W / 2, 190, 230);
	else drawFolk(top, folk[(size_t)place - 1], true, s);
	if (placing)
	{
		if (const auto pic = pictureOf(chosen(), lookOf(chosen()), true)) stamp(top, *pic, 128 * k, 150 * k, 130 * STICKER_ROOM * k, -.15f);
	}
	if (!place)
	{
		const Sprite t = art->words(art->heavy, "Home screen", 34, k, INK, W - 60);
		blit(top, t, (int)(W / 2 * k) - t.w / 2, (int)(396 * k) - t.h / 2);
	}
	if (s.notice.empty()) art->hints(top, placing ? "A Stick it here" : "A Change these");

	const float u = bottom.w / W;
	art->background(bottom, art->bottomBg);
	head(bottom, placing ? "Where does it go?" : "Which ones?", "");
	Pen p(bottom);
	const int first = std::max(0, place / WHERE_COLS - WHERE_ROWS + 1);
	for (int i = first * WHERE_COLS; i < (first + WHERE_ROWS) * WHERE_COLS && i <= (int)folk.size(); i++)
	{
		const float x = 14 + i % WHERE_COLS * 124.f, y = 66 + (i / WHERE_COLS - first) * 134.f;
		p.box(x, y, 116, 126, 22, i == place ? PICK : CARD, i == place ? 4 : 2, i == place ? ACCENT : EDGE);
		if (!i)
		{
			const int n = (int)(70 * u);
			blit(bottom, resized(image(assets + "/home/tool-home.png"), n, n), (int)((x + 23) * u), (int)((y + 14) * u));
			art->text(bottom, art->heavy, "Home", x + 58, y + 96, 17, INK, 1);
			continue;
		}
		const buddies::Buddy& b = folk[(size_t)i - 1];
		if (!buddies::drawPortrait(bottom, b, x + 12, y + 3, 92, fresh > 0)) waits = true;
		else fresh--;
		art->text(bottom, art->heavy, b.name.empty() ? "Starfolk" : b.name, x + 58, y + 96, 17, INK, 1, 104);
	}
}

void Stickers::drawMake(Canvas& top, Canvas& bottom, const Status& s)
{
	const float k = top.w / W;
	art->scene(top, from ? "media" : "buddies", s);
	Pen p(top);
	const bool there = preparePreview();
	const Wobble w = wobble((float)(clock - chosenAt));
	if (there) stamp(top, *preview, W / 2 * k, 210 * k, 300 * STICKER_ROOM * k, w.turn * .5f, w.sx, w.sy);
	else
	{
		art->text(top, art->heavy, countOf(1) ? "One moment..." : from ? "No photos yet" : "No Starfolks yet", W / 2, 180, 30, INK, 1);
		if (!countOf(1)) art->text(top, art->bold, from ? "Put some in the card's pictures folder" : "Make one on the Starfolks page first", W / 2, 224, 20, SUB, 1);
	}
	const Sprite t = art->words(art->heavy, std::string("Look: ") + DRESS_NAMES[makeLook], 26, k, INK, W - 60);
	blit(top, t, (int)(W / 2 * k) - t.w / 2, (int)(404 * k) - t.h / 2);
	if (s.notice.empty()) art->hints(top, std::string("<> Change  Y Look  A ") + (line == ROWS ? "Make it" : "Next"));

	art->background(bottom, art->bottomBg);
	head(bottom, "Make your own", "");
	Pen q(bottom);
	static const char* const NAMES[2][ROWS] = { { "From", "Who", "How much", "Pose", "Mood" }, { "From", "Photo", "Shape", "Closer", "Which part" } };
	for (int i = 0; i < ROWS; i++)
	{
		const float y = ROW_Y + i * ROW_STEP;
		q.box(ROW_X, y, ROW_W, ROW_H, 20, i == line ? PICK : CARD, i == line ? 4 : 2, i == line ? ACCENT : EDGE);
		art->text(bottom, art->bold, NAMES[from][i], ROW_X + 22, y + 14, 19, SUB);
		art->text(bottom, art->heavy, choiceOf(i), ROW_X + 370, y + 12, 21, INK, 1, 280);
		for (int side : { -1, 1 }) for (int d = -6; d <= 6; d++)	// (an arrow at both ends)
			q.box(ROW_X + 370 + side * (170 - std::fabs((float)d) * .9f) - 1.7f, y + ROW_H / 2 + d * 1.1f - 1.7f, 3.4f, 3.4f, 1.7f, ACCENT);
	}
	const float y = ROW_Y + ROWS * ROW_STEP + 8;
	q.box(ROW_X, y, 200, 58, 24, CARD, 2, EDGE);
	art->text(bottom, art->heavy, std::string("Look: ") + DRESS_NAMES[makeLook], ROW_X + 100, y + 16, 20, INK, 1, 180);
	q.box(ROW_X + 214, y, ROW_W - 214, 58, 24, there ? ACCENT : SLOT, line == ROWS ? 5 : 0, line == ROWS ? INK : 0);
	art->text(bottom, art->heavy, "Make it", ROW_X + 214 + (ROW_W - 214) / 2, y + 15, 23, there ? ON_ACCENT : SUB, 1);
}

// their card, as the page of the Starfolks has it
void Stickers::drawFolk(Canvas& c, const buddies::Buddy& who, bool lively, const Status& s)
{
	art->scene(c, "buddies", s);
	Pen p(c);
	p.box(W / 2 - 150, 74, 300, 300, 150, faded(CARD, .3f));
	p.box(W / 2 - 110, 114, 220, 220, 110, faded(CARD, .4f));
	buddies::Move m;
	if (lively)
	{
		m.bob = std::max(0.f, (float)std::sin(clock * 2.1) * 2.6f);
		m.blink = std::fmod(clock, 3.7) < .13;
		m.yaw = .32f * (float)std::sin(clock * .7);
		m.look = -.35f * m.yaw;
	}
	buddies::drawBuddy(c, who, W / 2 - 160, 42, 320, 334, m);
	p.box(W / 2 - 120, 378, 240, 44, 22, faded(CARD, .92f), 2, EDGE);
	art->text(c, art->heavy, who.name.empty() ? "Starfolk" : who.name, W / 2, 387, 24, INK, 1, 220);
	drawCard(c, who);
}

void Stickers::drawCard(Canvas& c, const buddies::Buddy& who)
{
	const std::string on = "folk:" + buddies::rareKey(who);
	const float k = c.w / W;
	for (const Stuck& s : cards)
	{
		if (s.on != on || (at == Card && hand.on && !hand.fresh && s.id == hand.s.id)) continue;
		const Dressed d = dressed(s);
		if (!d.pic) continue;
		const Wobble w = wobble(at == Card && s.id == letGo ? (float)(clock - letGoAt) : 9);
		stamp(c, *d.pic, (W / 2 + s.x * 100) * k, (H / 2 + s.y * 100) * k, s.size * 100 * STICKER_ROOM * k, s.turn + w.turn, w.sx, w.sy, 1, d.rare ? Hand::foilAt(s.x * 100, s.y * 100) : -1);
	}
}

void Stickers::drawCardPage(Canvas& top, Canvas& bottom, const Status& s)
{
	const buddies::Buddy* who = whose();
	if (!who) { at = Album; drawAlbum(top, bottom, s); return; }
	const float k = top.w / W;
	drawFolk(top, *who, true, s);
	if (hand.on)
	{
		const Dressed d = dressed(hand.s);
		if (d.pic) stamp(top, *d.pic, hand.x * k, hand.y * k, hand.size * STICKER_ROOM * k, hand.turn + hand.leaning(), 1.05f, 1.05f, 1, d.rare ? Hand::foilAt(hand.x, hand.y) : -1);
	}
	if (s.notice.empty()) art->hints(top, hand.on ? "L R Turn  X Size  Y Look  A Stick on" : aimed ? "B Done  X Take off  A Move" : "B Done  A Change");

	// the lower screen is the same card, to be touched: its figure stands still, or it would take all the time there is
	const std::string want = cardOf + lookStamp() + std::to_string(bottom.w) + who->name;
	if (want != backFor || !back)
	{
		backFor = want;
		back.reset(new Canvas(bottom.w, bottom.h));
		const std::vector<Stuck> all = std::move(cards);
		cards.clear();
		Status none_;
		drawFolk(*back, *who, false, none_);
		cards = all;
	}
	bottom.px = back->px;
	drawCard(bottom, *who);
	Pen p(bottom);
	if (hand.on) { hand.draw(bottom, dressed(hand.s)); hand.bar(bottom, *art); return; }
	p.box(-30, -30, W + 60, BAR + 30, 24, TAB);
	const int n = (int)(46 * bottom.w / W);
	blit(bottom, resized(image(assets + "/home/tool-home.png"), n, n), (int)(26 * bottom.w / W), (int)(2 * bottom.w / W));
	art->text(bottom, art->heavy, "Tap a sticker to change it", W / 2 + 20, 14, 20, INK, 1);
	for (const Stuck& one_ : cards)
		if (one_.id == aimed && one_.on == cardOf)
		{
			const float r = std::max(26.f, one_.size * 56);
			p.box(W / 2 + one_.x * 100 - r, H / 2 + one_.y * 100 - r, 2 * r, 2 * r, r, 0, 5, ACCENT);
		}
}

}
