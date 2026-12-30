#include "lamps.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <sstream>
#include "../buddies/dances.h"
#include "media.h"
#include "pages.h"
#include "plaza.h"
#include "sparks.h"

namespace menu {

using namespace aurora;
using lamps::NIGHTS;
using lamps::PART;

namespace {

const uint32_t LIT[8] = { 0xff3a3560, 0xffff5b62, 0xffffcf33, 0xffff9436, 0xff4796ff, 0xffa968ff, 0xff43cf86, 0xfffff4d6 };
const char* const COLOR[8] = { "dark", "red", "yellow", "orange", "blue", "purple", "green", "white" };
const char* const PARTS[] = { "The hill", "The old wood", "The cliff" };
const double FLY = .45, ENDS = 1.1;			// seconds a light is in the air; from there until the night's end is celebrated
const size_t GUESTS = 3, ACROSS = 5, PAGE = 10;		// so many visitors at once; cards on the page of helpers
const float CREW_Y = 446, CREW_H = 122;
const float LAMPS_Y = 50, LAMPS_H = 190, CARDS_Y = 248, CARDS_H = 134, BUTTON_Y = 392, BUTTON_H = 74;
const float MAP_X = 34, MAP_Y = 54, MAP_W = 71.5f, MAP_H = 108;	// a night on the map

struct Quarter { float x, w; };
const Quarter FOUR[] = { { 16, 146 }, { 170, 146 }, { 324, 146 }, { 478, 146 } }, THREE[] = { { 16, 198 }, { 221, 198 }, { 426, 198 } };
int hit(const Quarter* q, int n, float x, float y)
{
	if (y < BUTTON_Y || y >= BUTTON_Y + BUTTON_H) return -1;
	for (int i = 0; i < n; i++) if (x >= q[i].x && x < q[i].x + q[i].w) return i;
	return -1;
}

std::string slurp(const std::string& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
std::string hexOf(const std::string& s)
{
	std::string o;
	for (unsigned char c : s) { o += "0123456789abcdef"[c >> 4]; o += "0123456789abcdef"[c & 15]; }
	return o;
}
// a visitor as the file has them; "" if it isn't one
std::string bodyOf(const std::string& hex)
{
	if (hex.size() != 2 * meet::BODY || hex.find_first_not_of("0123456789abcdef") != std::string::npos) return "";
	std::string raw;
	for (size_t i = 0; i < hex.size(); i += 2) raw += (char)strtol(hex.substr(i, 2).c_str(), nullptr, 16);
	meet::Visitor v;
	return meet::read(raw, v, buddies::DANCES, buddies::NRARES) ? raw : "";
}
std::string face(const std::string& body) { return body.substr(0, meet::FACE_N); }

Lamps::Member own(int i)
{
	static const int FALLS[] = { lamps::One, lamps::Next, lamps::Wide };
	Lamps::Member m;
	m.who = ourFolk(i); m.own = i; m.greeting = 5; m.dance = 3 + i * 11;
	m.gives = { Lamps::lightOf(m.who), FALLS[i] };
	return m;
}
Lamps::Member guest(const std::string& body)
{
	Lamps::Member m;
	meet::Visitor v;
	meet::read(body, v, buddies::DANCES, buddies::NRARES);
	m.who = v.who; m.body = body; m.greeting = v.greeting; m.dance = v.dance;
	m.gives = { Lamps::lightOf(v.who), v.dance % lamps::REACHES };
	return m;
}

// what is written on the night sky is pale, whichever look the menu has
struct Pale
{
	const uint32_t ink = INK, sub = SUB, track = TRACK;
	Pale() { INK = 0xfff4f0ff; SUB = 0xffcfc6f2; TRACK = 0xff5a5290; }
	~Pale() { INK = ink; SUB = sub; TRACK = track; }
};

void ringOf(Pen& p, float x, float y, float r, uint32_t fill, float edge, uint32_t color) { p.box(x - r, y - r, 2 * r, 2 * r, r, fill, edge, color); }

void owl(Canvas& c, float x, float y, float size, bool awake)
{
	const float k = c.w / W;
	buddies::Brush b(c);
	b.place(x * k, y * k, size * k, size * k);
	b.move(-.34f, -.3f).line(-.4f, -.56f).line(-.1f, -.42f).line(.1f, -.42f).line(.4f, -.56f).line(.34f, -.3f).fill(0xff8a6fc4);
	b.oval(0, .04f, .4f, .48f).fill(0xff8a6fc4);
	b.oval(0, .2f, .25f, .27f).fill(0xffd9c9f7);
	for (int s : { -1, 1 })
	{
		if (awake) { b.oval(s * .17f, -.14f, .17f, .17f).fill(0xffffffff); b.oval(s * .17f, -.14f, .08f, .08f).fill(0xff1c1626); }
		else b.move(s * .17f - .13f, -.14f).bend(s * .17f, .02f, s * .17f + .13f, -.14f).stroke(.05f, 0xff2a2050);
	}
	b.move(-.06f, -.02f).line(.06f, -.02f).line(0, .09f).fill(0xffffb347);
}

void cloud(Canvas& c, float x, float y, float size, uint32_t color)
{
	Pen p(c);
	p.box(x - size * .5f, y - size * .08f, size, size * .36f, size * .18f, color);
	ringOf(p, x - size * .16f, y - size * .06f, size * .22f, color, 0, 0);
	ringOf(p, x + size * .14f, y - size * .02f, size * .18f, color, 0, 0);
}

}

Lamps::Lamps(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)) {}
Lamps::~Lamps() = default;

int Lamps::lightOf(const buddies::Buddy& b)
{
	static const int LIGHT[buddies::SHIRTS] = { lamps::Red, lamps::Red, lamps::Yellow, lamps::Yellow, lamps::Yellow, lamps::Blue, lamps::Blue, lamps::Red, lamps::Blue, lamps::Red,
		lamps::Yellow, lamps::Blue };
	return LIGHT[std::max(0, std::min(buddies::SHIRTS - 1, b.shirt))];
}

int Lamps::nextNight() const { int n = 0; while (n < NIGHTS && stars[n]) n++; return n; }

std::string Lamps::saved(const System& sys)
{
	std::istringstream all(slurp(sys.card() + "/aurora-lamps.txt"));
	std::string l;
	int n = 0;
	while (std::getline(all, l)) if (!l.compare(0, 6, "stars ")) { std::istringstream in(l.substr(6)); for (int s; n < NIGHTS && in >> s && s > 0; ) n++; }
	return n >= NIGHTS ? "All lit" : "Night " + std::to_string(n + 1);
}

void Lamps::me(const std::vector<buddies::Buddy>& all)
{
	have = !all.empty();
	if (have) mine = all[0];
	fresh = false;
}

// ---- what is kept ---------------------------------------------------------------------------------------------------

// stars <24 numbers, 0 to 3>, with <a visitor who was chosen>, and the night that was begun: night <0 to 23>, its helpers
// (c <a visitor> or c own <which>) and each light: t <helper> <lamp>. A night that can't be read whole is begun again.
void Lamps::load()
{
	std::fill(stars, stars + NIGHTS, 0);
	chosen.clear(); with.clear(); play = lamps::Night();
	std::istringstream all(slurp(file()));
	std::string l;
	int number = -1;
	bool good = true;
	std::vector<Member> crew;
	std::vector<lamps::Throw> thrown;
	while (std::getline(all, l))
	{
		if (!l.empty() && l.back() == '\r') l.pop_back();
		std::istringstream in(l);
		std::string what, a;
		in >> what;
		if (what == "stars") for (int i = 0, s; i < NIGHTS && in >> s; i++) stars[i] = s >= 0 && s <= 3 ? s : 0;
		if (what == "with" && in >> a && chosen.size() < GUESTS) if (const std::string b = bodyOf(a); !b.empty()) chosen.push_back(b);
		if (what == "night") { if (!(in >> number) || number < 0 || number >= NIGHTS) good = false; }
		if (what == "c")
		{
			int i = -1;
			in >> a;
			const std::string b = bodyOf(a);
			if (a == "own" && in >> i && i >= 0 && i < 3) crew.push_back(own(i));
			else if (!b.empty()) crew.push_back(guest(b));
			else good = false;
		}
		if (what == "t") { lamps::Throw t; if (in >> t.helper >> t.lamp && thrown.size() < 40) thrown.push_back(t); else good = false; }
	}
	for (int i = 1; i < NIGHTS; i++) if (!stars[i - 1]) stars[i] = 0;	// (a night is only open after the one before)
	int colors = 0;
	for (const Member& m : crew) colors |= m.gives.light;
	if (number < 0 || !good || !openNight(number) || colors != 7 || crew.size() > (size_t)lamps::HELPERS) return;
	std::vector<lamps::Helper> gives;
	for (const Member& m : crew) gives.push_back(m.gives);
	lamps::Night n = lamps::makeNight(number, gives);
	for (const lamps::Throw& t : thrown) if (!n.put(t.helper, t.lamp)) return;
	if (n.done()) return;
	with = crew; play = n; was = stars[number];
}

void Lamps::save()
{
	std::string o = "stars";
	for (int s : stars) o += " " + std::to_string(s);
	o += "\n";
	for (const std::string& b : chosen) o += "with " + hexOf(b) + "\n";
	if (running())
	{
		o += "night " + std::to_string(play.number) + "\n";
		for (const Member& m : with) o += "c " + (m.body.empty() ? "own " + std::to_string(m.own) : hexOf(m.body)) + "\n";
		for (const lamps::Throw& t : play.thrown) o += "t " + std::to_string(t.helper) + " " + std::to_string(t.lamp) + "\n";
	}
	// (beside the old one first: switched off meanwhile, one of the two is there and whole)
	const std::string next = file() + ".new";
	bool ok;
	{ std::ofstream f(next, std::ios::binary); f << o; f.flush(); ok = f.good(); }
	if (ok && !std::rename(next.c_str(), file().c_str())) return;
	std::remove(next.c_str());
	message = "The card is full or can't be written: this isn't kept";
}

// ---- doing ----------------------------------------------------------------------------------------------------------

std::vector<Lamps::Member> Lamps::gather() const
{
	std::vector<Member> crew;
	for (const std::string& b : chosen) crew.push_back(guest(b));
	if (chosen.empty()) for (const auto& g : book) { if (crew.size() >= GUESTS) break; crew.push_back(guest(g.body)); }
	int colors = 0;
	for (const Member& m : crew) colors |= m.gives.light;
	for (int i = 0; i < 3; i++) if (const Member m = own(i); !(colors & m.gives.light)) { crew.push_back(m); colors |= m.gives.light; }
	for (int i = 0; i < 3 && crew.size() < 3; i++)
		if (std::none_of(crew.begin(), crew.end(), [&](const Member& m) { return m.body.empty() && m.own == i; })) crew.push_back(own(i));
	return crew;
}

void Lamps::open()
{
	book.clear();
	{
		meet::Book b;
		b.load(slurp(sys.card() + "/aurora-visitors.txt"));
		for (const auto& g : b.guests()) if (!bodyOf(hexOf(g.body)).empty()) book.push_back(g);
	}
	message.clear();
	opened = clock;
	load();
	flying = lit = false;
	thrownAt = tookAt = -99;
	spot = std::min(NIGHTS - 1, running() ? play.number : nextNight());
	who = lamp = 0;
	go(running() && !play.thrown.empty() ? Playing : Map);	// (a night that was begun goes on where it was)
}

void Lamps::start(int number)
{
	with = gather();
	std::vector<lamps::Helper> gives;
	for (const Member& m : with) gives.push_back(m.gives);
	play = lamps::makeNight(number, gives);
	was = stars[number];
	who = lamp = 0; spot = number;
	flying = lit = false;
	thrownAt = tookAt = -99;
	save();
	go(Playing);
	ring("lamps-right");
}

bool Lamps::light()
{
	const lamps::Helper& h = play.crew[(size_t)who];
	if (play.left(who) < 1) { message = with[(size_t)who].who.name.empty() || !with[(size_t)who].body.empty() ? "This helper has no light left" : with[(size_t)who].who.name + " has no light left"; ring("bump"); return false; }
	if (lamps::falls(h.reach, lamp, play.size()).empty() || !play.put(who, lamp)) return false;
	before = who;
	thrownAt = clock;
	flying = true;
	ring("lamps-throw");
	if (play.done()) finish();
	else
	{
		save();
		// (on to somebody who has a light, if this was their last one)
		for (int i = 0; i < (int)with.size() && play.left(who) < 1; i++) who = (who + 1) % (int)with.size();
		if (play.left(who) < 1 && message.empty()) message = "No light left: take one back with Y";
	}
	return true;
}

// It counts from now on, whatever is still to be seen of it
void Lamps::finish()
{
	stars[play.number] = std::max(stars[play.number], play.stars());
	save();
	deck.clear();
	for (int i = 0; i < buddies::DANCES; i++) deck.push_back(i);
	std::shuffle(deck.begin(), deck.end(), std::mt19937(std::random_device()()));
}

bool Lamps::mapKey(Key k)
{
	if (k == Key::B) return false;
	if (k == Key::X && !book.empty()) { card = 0; go(Choosing); return true; }
	if (k == Key::X) { message = "Nobody came through the gate yet: our own folk help you"; return true; }
	int to = spot;
	if (k == Key::Left) to--;
	if (k == Key::Right) to++;
	if (k == Key::Up) to -= PART;
	if (k == Key::Down) to += PART;
	if (to >= 0 && to < NIGHTS) spot = to;
	if (k != Key::A) return true;
	if (!openNight(spot)) { message = "First light the night before it"; ring("bump"); return true; }
	if (running() && play.number == spot && !play.thrown.empty()) go(Playing);
	else start(spot);
	return true;
}

void Lamps::crewKey(Key k)
{
	const int n = (int)book.size();
	int to = card;
	if (k == Key::Left) to--;
	if (k == Key::Right) to++;
	if (k == Key::Up) to -= (int)ACROSS;
	if (k == Key::Down) to = std::min(n - 1, to + (int)ACROSS);
	if (to >= 0 && to < n) card = to;
	if (k == Key::A)
	{
		const std::string& b = book[(size_t)card].body;
		const auto it = std::find_if(chosen.begin(), chosen.end(), [&](const std::string& c) { return face(c) == face(b); });
		if (it != chosen.end()) chosen.erase(it);
		else if (chosen.size() < GUESTS) chosen.push_back(b);
		else { message = "Three can come along"; ring("bump"); return; }
		save();
	}
	if (k == Key::Y && !chosen.empty()) { chosen.clear(); save(); }
	if (k == Key::B || k == Key::X) go(Map);
}

void Lamps::playKey(Key k)
{
	const int n = play.size(), m = (int)with.size();
	if (k == Key::B) { spot = play.number; go(Map); return; }
	if (play.done()) { if (k == Key::A && clock - thrownAt > .2) thrownAt = std::min(thrownAt, clock - FLY - ENDS); return; }	// (on to the end at once)
	if (k == Key::Left) lamp = (lamp + n - 1) % n;
	if (k == Key::Right) lamp = (lamp + 1) % n;
	if (k == Key::Up || k == Key::L) who = (who + m - 1) % m;
	if (k == Key::Down || k == Key::R) who = (who + 1) % m;
	if (k == Key::A) light();
	if (k == Key::Y)
	{
		if (play.thrown.empty()) { message = "No light was thrown yet"; ring("bump"); return; }
		who = play.thrown.back().helper; lamp = play.thrown.back().lamp;
		play.thrown.pop_back();
		flying = false; tookAt = clock;
		save();
		ring("lamps-back");
	}
	if (k == Key::X && !play.thrown.empty())
	{
		play.thrown.clear();
		flying = false; tookAt = clock;
		save();
		ring("lamps-back");
	}
}

void Lamps::wonKey(Key k)
{
	if (k == Key::A)
	{
		if (play.number + 1 < NIGHTS) start(play.number + 1);
		else { spot = play.number; go(Map); }
	}
	if (k == Key::X) start(play.number);
	if (k == Key::B) { spot = std::min(NIGHTS - 1, play.number + 1); go(Map); }
}

bool Lamps::key(Key k)
{
	message.clear();
	fresh = false;
	switch (at)
	{
	case Map: return mapKey(k);
	case Choosing: crewKey(k); break;
	case Playing: playKey(k); break;
	case Won: wonKey(k); break;
	}
	return true;
}

bool Lamps::tap(float x, float y)
{
	message.clear();
	fresh = false;
	if (at == Map)
	{
		if (const int b = hit(THREE, 3, x, y); b >= 0) return key(b == 0 ? Key::A : b == 1 ? Key::X : Key::B);
		const int col = (int)std::floor((x - MAP_X) / MAP_W), row = (int)std::floor((y - MAP_Y) / MAP_H);
		if (col < 0 || col >= PART || row < 0 || row >= NIGHTS / PART) return true;
		if (const int one = row * PART + col; one != spot) spot = one; else key(Key::A);	// (a second tap begins it)
		return true;
	}
	if (at == Choosing)
	{
		if (const int b = hit(THREE, 3, x, y); b >= 0) return key(b == 0 ? Key::A : b == 1 ? Key::Y : Key::B);
		const int col = (int)std::floor((x - 20) / 120), row = (int)std::floor((y - 62) / 160), one = card / (int)PAGE * (int)PAGE + row * (int)ACROSS + col;
		if (col < 0 || col >= (int)ACROSS || row < 0 || row > 1 || one >= (int)book.size()) return true;
		card = one;
		return key(Key::A);
	}
	if (at == Won)
	{
		if (const int b = hit(THREE, 3, x, y); b >= 0) key(b == 0 ? Key::A : b == 1 ? Key::X : Key::B);
		return true;
	}
	if (const int b = hit(FOUR, 4, x, y); b >= 0) { key(b == 0 ? Key::A : b == 1 ? Key::Y : b == 2 ? Key::X : Key::B); return true; }
	if (play.done()) return true;
	if (y >= CARDS_Y && y < CARDS_Y + CARDS_H && x >= 16 && x < W - 16) who = std::min((int)with.size() - 1, (int)((x - 16) / ((W - 32) / with.size())));
	if (y >= LAMPS_Y && y < LAMPS_Y + LAMPS_H && x >= 20 && x < W - 20)
	{
		const int one = std::min(play.size() - 1, (int)((x - 20) / ((W - 40) / play.size())));
		if (one != lamp) lamp = one; else key(Key::A);	// (the first tap shows where it would fall)
	}
	return true;
}

bool Lamps::tick(double now)
{
	if (clock == 0) since = now;
	clock = now;
	if (at != Playing) return true;
	if (flying && now - thrownAt >= FLY)
	{
		flying = false; fresh = false;
		if (!play.done())
		{
			const std::vector<int> on = play.now(), old = play.now(1);
			bool right = false;
			for (int i : lamps::falls(play.crew[(size_t)play.thrown.back().helper].reach, play.thrown.back().lamp, play.size())) right |= on[(size_t)i] == play.wish[(size_t)i] && old[(size_t)i] != on[(size_t)i];
			ring(right ? "lamps-right" : "lamps-on");
		}
		else ring("lamps-right");
	}
	if (play.done() && now - thrownAt >= FLY + ENDS) { go(Won); ring(play.number % PART == PART - 1 ? "lamps-cheer" : "lamps-win"); }
	return true;
}

// ---- how it looks ---------------------------------------------------------------------------------------------------

// what is new on a night is said once, before the first light
std::string Lamps::tip() const
{
	if (at != Playing || !play.thrown.empty()) return "";
	switch (play.number)
	{
	case 0: return "Light each lamp in the colour of its ring!";
	case 1: return "Two lights mix: red and yellow make orange!";
	case 2: return "Some of us light more lamps at once!";
	case 3: return "Red and blue make purple, blue and yellow green!";
	case PART: return "Psst! Where an owl sleeps, leave it dark!";
	case 2 * PART: return "Fog! It lifts when the lamp before it is right.";
	default: return "";
	}
}

float Lamps::lampX(int i) const { const int n = std::max(2, play.size()); return 46 + i * (n > 8 ? 452.f : 440.f) / (n - 1); }
float Lamps::lampY(int i) const { return 262 - 9 * std::sin(i * 1.15f + play.number) - lampX(i) * .045f; }

// The night sky, the hills, the way and the lighthouse at its end, which is nearer every night
void Lamps::scene(const Canvas& c)
{
	const int number = at == Map ? spot : play.number, part = number / PART;
	const std::string want = std::to_string(number) + "x" + std::to_string(c.w) + "x" + std::to_string(c.h);
	if (want == madeFor) return;
	madeFor = want;
	const float k = c.w / W;
	if (glow[1].empty()) for (int i = 0; i < 8; i++) glow[i] = makeLight((int)(116 * k), (int)(116 * k), LIT[i], 0);
	static const uint32_t HIGH[] = { 0xff251b57, 0xff14264f, 0xff1d1748 }, LOW[] = { 0xff8e63c9, 0xff3d7f9f, 0xff6a5cb8 }, FAR[] = { 0xff4a3a8c, 0xff235a72, 0xff40377f },
		NEAR[] = { 0xff33276c, 0xff17405a, 0xff2b2563 }, GROUND[] = { 0xff251c54, 0xff112f47, 0xff1e1a4c };
	Canvas made(c.w, c.h);
	for (int y = 0; y < c.h; y++) std::fill_n(&made.px[(size_t)y * c.w], c.w, mix(HIGH[part], LOW[part], std::min(1.f, std::pow(y / k / 330, 1.6f))));
	Pen p(made);
	buddies::Brush b(made);
	for (int i = 0; i < 70; i++)
	{
		const float r = .7f + 1.3f * chance(i, 12) * chance(i, 13), x = chance(i, 10) * W, y = 46 + 190 * chance(i, 11);
		ringOf(p, x, y, r, faded(0xffffffff, .35f + .6f * chance(i, 14)), 0, 0);
	}
	shine(made, glow[7], 86, 104, 1.5f, .5f);
	ringOf(p, 86, 104, 27, 0xfffff3cf, 0, 0);
	ringOf(p, 97, 96, 24, mix(HIGH[part], LOW[part], std::pow(96 / 330.f, 1.6f)), 0, 0);	// (a crescent)
	const auto land = [&](float base, float high, float a, float shift, uint32_t color)
	{
		b.move(-4 * k, H * k);
		for (int x = -4; x <= W + 8; x += 6) b.line(x * k, (base - high * std::sin(x * a + shift) - high * .5f * std::sin(x * a * 2.3f + shift * 2)) * k);
		b.line((W + 8) * k, H * k).fill(color);
	};
	land(236, 22, .011f, number * .7f, FAR[part]);
	if (part == 1)		// the wood: firs, one behind the other
		for (int i = 0; i < 17; i++)
		{
			const float x = 8 + i * 39 + 14 * chance(i, 20), foot = 262 + 10 * chance(i, 21), h = 66 + 60 * chance(i, 22);
			for (int s = 0; s < 3; s++) b.move((x - h * (.15f + s * .055f)) * k, (foot - h * (.62f - s * .24f)) * k).line(x * k, (foot - h * (1.02f - s * .22f)) * k).line((x + h * (.15f + s * .055f)) * k, (foot - h * (.62f - s * .24f)) * k).fill(mix(FAR[part], NEAR[part], .3f + .7f * chance(i, 23)));
		}
	if (part == 2)		// the cliff: the sea behind it, the moon's light on it
	{
		p.box(-10, 236, W + 20, 60, 0, 0xff3b4fa6);
		for (int i = 0; i < 26; i++) { const float w = 10 + 34 * chance(i, 31), y = 241 + 26 * chance(i, 32); p.box(86 + (chance(i, 30) - .5f) * (90 + 340 * chance(i, 33)) - w / 2, y, w, 2, 1, faded(0xffe9e4ff, .5f)); }
	}
	land(268, 9, .017f, 2 + number * .9f, NEAR[part]);
	// the lighthouse on its rock
	const float high = 96 + 130.f * number / (NIGHTS - 1), foot = 282, x = 584;
	b.oval(x * k, (foot + 6) * k, high * .36f * k, 16 * k).fill(GROUND[part]);
	const auto at_ = b.place(x * k, foot * k, high * k, high * k);
	b.move(-.13f, 0).line(-.085f, -.74f).line(.085f, -.74f).line(.13f, 0).fill(0xfff3ecff);
	for (int i = 0; i < 3; i++)
	{
		const float a = .08f + i * .24f, e = a + .12f, wa = .13f - .061f * a, we = .13f - .061f * e;
		b.move(-wa, -a).line(-we, -e).line(we, -e).line(wa, -a).fill(0xffe2556a);
	}
	b.move(.02f, 0).line(.015f, -.74f).line(.085f, -.74f).line(.13f, 0).fill(0x281b1350);
	b.box(-.12f, -.78f, .24f, .045f, .02f).fill(0xff2a2058);
	b.box(-.07f, -.9f, .14f, .13f, .02f).fill(0xff4b4283);
	b.move(-.1f, -.9f).bend(0, -1.06f, .1f, -.9f).fill(0xffe2556a);
	b.m = at_;
	// the ground in front and the way
	land(292, 4, .02f, number, GROUND[part]);
	const uint32_t way = mix(GROUND[part], 0xffe5d6ff, .3f);
	std::vector<buddies::Point> line;
	for (int i = 0; i <= 12; i++) line.push_back({ (-20 + i * 51.f) * k, (322 - i * 2.4f + 6 * std::sin(i * 1.1f + number)) * k });
	b.smooth(line, false).stroke(17 * k, way);
	p.box(-20, 408, W + 40, 100, 34, mix(GROUND[part], 0xffcbb8ff, .16f));
	hill.w = c.w; hill.h = c.h; hill.px = std::move(made.px);
}

void Lamps::bubble(Canvas& c, const std::string& what, float x, float y)
{
	if (what.empty()) return;
	Pen p(c);
	const float k = c.w / W, wide = std::min(W - 40, art->width(art->heavy, what, (int)(21 * k + .5f)) / k + 40), left = std::max(20.f, std::min(W - 20 - wide, x - wide / 2));
	p.box(x + 2, y + 48, 13, 13, 6.5f, CARD, 2, ACCENT);
	p.box(x - 4, y + 63, 8, 8, 4, CARD, 2, ACCENT);
	p.box(left, y, wide, 45, 22, CARD, 2, ACCENT);
	art->text(c, art->heavy, what, left + wide / 2, y + 8, 21, INK, 1, wide - 26);
}

void Lamps::drawTop(Canvas& c, const Status& s)
{
	scene(c);
	std::copy(hill.px.begin(), hill.px.end(), c.px.begin());
	{ const Pale night; art->status(c, s); }
	Pen p(c);
	const float k = c.w / W;
	const double t = clock - since;
	const bool won = at == Won, night = at == Playing || won;
	const int number = night ? play.number : spot;
	const float high = 96 + 130.f * number / (NIGHTS - 1), lightX = 584, lightY = 282 - high * .835f;
	const bool shines = won || (at == Map && stars[spot]);

	// the lighthouse: it turns once this night is lit
	if (shines)
	{
		const float seen = won ? gentle((float)t / .5f) : .6f, turn = (float)std::fmod(clock * .9, 2 * 3.14159265), across = std::cos(turn), wide = 26 + 26 * std::fabs(std::sin(turn));
		buddies::Brush b(c);
		// (a beam goes round: it fades as it turns away, and the light itself is brightest as it looks this way)
		for (int i = 0; i < 3; i++)
		{
			const float far = across < 0 ? -640 : 640, half = wide * (1 - i * .28f), up = 50 + 30 * std::sin(turn);
			b.move(lightX * k, (lightY - 3) * k).line((lightX - far) * k, (lightY - up - half) * k).line((lightX - far) * k, (lightY - up + half) * k).line(lightX * k, (lightY + 3) * k).fill(faded(0xffffeaa0, .16f * seen * gentle(std::fabs(across) * 1.6f)));
		}
		shine(c, glow[2], lightX, lightY, .75f + .5f * std::max(0.f, std::sin(turn)), seen);
		ringOf(p, lightX, lightY, high * .05f, 0xfffff6cf, 0, 0);
	}

	// the lamps
	const float size = play.size() > 8 ? 13 : 15;
	const std::vector<int> on = night ? play.now(flying ? 1 : 0) : std::vector<int>();
	const auto target = [&](int i) { return won || (!flying && at == Playing && play.done()) ? 1.f + .12f * (float)std::sin(clock * 5 + i) : 1.f; };
	if (night)
		for (int i = 0; i < play.size(); i++)
		{
			const float x = lampX(i), y = lampY(i), foot = 322 - x * .048f;
			const int is = on[(size_t)i], wish = play.wish[(size_t)i];
			const bool seen = play.seen(i, on), right = seen && is == wish;
			if (is) shine(c, glow[is], x, y, target(i) * (right ? 1.15f : .8f), right ? .95f : .6f);
			p.box(x - 2.5f, y + size, 5, foot - y - size, 2, 0xff15103a);
			p.box(x - 8, foot - 4, 16, 6, 3, 0xff15103a);
			p.box(x - size * .6f, y + size - 2, size * 1.2f, 5, 2.5f, 0xff15103a);
			ringOf(p, x, y, size, is ? LIT[is] : 0xff2c2656, 3.5f, seen ? (wish ? LIT[wish] : 0xff8a83b8) : 0xffb7aede);
			if (is) ringOf(p, x - size * .3f, y - size * .35f, size * .2f, 0xb0ffffff, 0, 0);
			if (seen && !wish) owl(c, x, y - size - 13, 27, is != 0);
			if (!seen) cloud(c, x + 3 * (float)std::sin(clock * .8 + i), y - 2, 54, 0xe8d6d0f0);
		}
	// where the light of the one who is chosen would fall
	if (at == Playing && !play.done() && !flying)
		for (int i : lamps::falls(play.crew[(size_t)who].reach, lamp, play.size()))
		{
			const float y = lampY(i) - size - (play.wish[(size_t)i] || !play.seen(i, on) ? 17 : 38) - 3 * std::fabs((float)std::sin(clock * 4));
			buddies::Brush b(c);
			b.move((lampX(i) - 7) * k, (y - 5) * k).line((lampX(i) + 7) * k, (y - 5) * k).line(lampX(i) * k, (y + 5) * k).fill(LIT[play.crew[(size_t)who].light]);
		}

	// who helps, and yours at the left
	std::vector<Member> show = with;
	if (!night) show = gather();
	const int n = (int)show.size() + have;
	const float step = std::min(104.f, 590.f / n);
	std::vector<buddies::Dancer> all;
	float talkX = W / 2, handX = 0;
	const double beat = std::max(0., (clock - opened) * 80 / 60 - std::ceil((since - opened) * 80 / 60));
	for (int i = 0; i < n; i++)
	{
		const int m = i - have;				// (-1: yours)
		float x = W / 2 + (i - (n - 1) / 2.f) * step;
		buddies::Move q;
		q.bob = 2 * (float)std::sin(clock * 2 + i * 1.9);
		if (won) q = buddies::partyMove(deck, i, -1, "", beat, x);
		else if (at == Playing && play.done()) { q.was = q.pose = { buddies::Hand::Up, buddies::Hand::Up }; q.hop = 26 * std::fabs(std::sin((float)clock * 5 + i)); q.mood = buddies::Mood::Laugh; }
		else if (flying && m == before)
		{
			const float f = (float)((clock - thrownAt) / FLY);
			q.was = { buddies::Hand::Low, buddies::Hand::Low }; q.pose = { buddies::Hand::Up, buddies::Hand::Out }; q.go = gentle(f * 2.2f);
			q.hop = 26 * std::sin(3.14159265f * f); q.mood = buddies::Mood::Wow;
		}
		else if (at == Playing && m == who)
		{
			q.hop = 7 * std::fabs(std::sin((float)clock * 4)); q.mood = buddies::Mood::Happy;
			q.was = { buddies::Hand::Down, buddies::Hand::Down }; q.pose = { buddies::Hand::Down, buddies::Hand::High };
		}
		else if (at == Playing) q.look = .25f * (float)std::sin(clock * .7 + i * 2);
		q.blink = std::fmod(clock + i * 1.37, 3.9) < .13;
		q.time = (float)std::fmod(clock, 600.) + i;
		if (m == who) talkX = x;
		if (m == before) handX = x;
		if (m >= 0 && at == Playing && !play.done())
		{
			// the light they stand in; one who has none left stands in the dark
			const bool left = play.left(m) > 0;
			if (m == who) shine(c, glow[show[(size_t)m].gives.light], x, CREW_Y - 58, 1.35f, left ? .75f : .25f);
			p.box(x - 30, CREW_Y - 7, 60, 14, 7, faded(LIT[show[(size_t)m].gives.light], left ? .85f : .25f));
		}
		all.push_back({ m < 0 ? &mine : &show[(size_t)m].who, x, CREW_Y, CREW_H, q });
	}
	buddies::drawBuddies(c, all);

	// the light that was thrown, on its way
	if (flying && !play.thrown.empty())
	{
		const lamps::Throw& last = play.thrown.back();
		const int color = play.crew[(size_t)last.helper].light;
		const float f = clamp01((float)((clock - thrownAt) / FLY));
		for (int i : lamps::falls(play.crew[(size_t)last.helper].reach, last.lamp, play.size()))
			for (int j = 5; j >= 0; j--)
			{
				const float g = f - j * .05f;
				if (g < 0) continue;
				const float x = handX + (lampX(i) - handX) * g, y = CREW_Y - CREW_H + (lampY(i) - CREW_Y + CREW_H) * g - 60 * std::sin(3.14159265f * g), r = 9 - j * 1.3f;
				if (!j) shine(c, glow[color], x, y, .55f, .9f);
				ringOf(p, x, y, r, faded(j ? LIT[color] : 0xffffffff, 1 - j * .15f), j ? 0 : 3, LIT[color]);
			}
	}
	else if (!play.thrown.empty() && night)
		for (int i : lamps::falls(play.crew[(size_t)play.thrown.back().helper].reach, play.thrown.back().lamp, play.size())) burst(c, lampX(i), lampY(i), (float)(clock - thrownAt - FLY), 7, 46, LIT[on[(size_t)i]]);

	if (won)
	{
		const bool part = number % PART == PART - 1;
		if (part) confetti(c, (float)t, 3, 70);
		for (int i = 0; i < (part ? 6 : 3); i++) burst(c, 90 + 440 * chance(i, 40), 90 + 90 * chance(i, 41), (float)(t - .2 - i * .45), 14, 110);
		if (part)
		{
			const std::string big = std::string(PARTS[number / PART]) + (number / PART == 2 ? ": it is all lit!" : " is lit!");
			const float wide = art->width(art->heavy, big, (int)(30 * k + .5f)) / k + 60, y = -60 + 116 * spring((float)t / 1.1f);
			p.box(290 - wide / 2, y, wide, 58, 29, CARD, 4, 0xffffc53d);	// (beside the lighthouse's own light)
			art->text(c, art->heavy, big, 290, y + 9, 30, INK, 1);
		}
		// one of the helpers says something, first of all somebody one has met
		else if (t > 1 && t < 5.5 && !with.empty()) bubble(c, meet::GREETINGS[with[0].greeting], W / 2 + (have - (n - 1) / 2.f) * step, CREW_Y - CREW_H - 88);
	}
	if (at == Playing && s.notice.empty() && message.empty()) if (const std::string say = tip(); !say.empty()) bubble(c, say, talkX, 58);
	if (!night)
	{
		const float wide = 330;
		p.box((W - wide) / 2, 60, wide, 74, 26, CARD, 2, EDGE);
		art->text(c, art->heavy, "Lamp Lighters", W / 2, 66, 28, INK, 1);
		int sum = 0;
		for (int q : stars) sum += q;
		art->text(c, art->bold, std::to_string(sum) + " of " + std::to_string(3 * NIGHTS) + " stars", W / 2, 102, 18, SUB, 1);
	}
	if (const std::string line = s.notice.empty() ? message : s.notice; !line.empty()) art->news(c, line);
}

void Lamps::button(Canvas& c, float bx, float bw, const char* sign, uint32_t color, const std::string& what)
{
	Pen p(c);
	const float size = 19, k = c.w / W, wide = art->width(art->heavy, what, (int)(size * k + .5f)) / k + 38, x = bx + (bw - wide) / 2, y = BUTTON_Y + BUTTON_H / 2;
	p.box(bx, BUTTON_Y, bw, BUTTON_H, 24, CARD, 2, EDGE);
	p.box(x, y - 15, 30, 30, 15, color);
	art->text(c, art->heavy, sign, x + 15, y - 13, 18, 0xffffffff, 1);
	art->text(c, art->heavy, what, x + 37, y - 13, size, INK);
}

void Lamps::reach(Canvas& c, const lamps::Helper& h, float x, float y, float size)
{
	Pen p(c);
	const std::vector<int> on = lamps::falls(h.reach, 1, 3);
	for (int i = 0; i < 3; i++)
	{
		const bool is = std::find(on.begin(), on.end(), i) != on.end();
		ringOf(p, x + (i - 1) * size * 1.25f, y, size / 2, is ? LIT[h.light] : 0, is ? 0 : 1.5f, i == 1 ? INK : SUB);
		if (i == 1 && is) ringOf(p, x, y, size / 2, 0, 1.5f, INK);	// (the middle one is where it is thrown)
	}
}

const uint32_t RED = 0xffe2455b, GREEN = 0xff128a6d, BLUE = 0xff3f7fe8, AMBER = 0xffc27f00;	// the signs of A, Y, X and B

void Lamps::drawNight(Canvas& c)
{
	Pen p(c);
	const float k = c.w / W;
	art->text(c, art->heavy, "Night " + std::to_string(play.number + 1), 24, 12, 23, INK);
	art->text(c, art->bold, PARTS[play.number / PART], 24 + art->width(art->heavy, "Night " + std::to_string(play.number + 1), (int)(23 * k + .5f)) / k + 12, 15, 19, SUB);
	const int used = (int)play.thrown.size(), least = (int)play.answer.size();
	const std::string count = std::to_string(used) + (used == 1 ? " light" : " lights");
	art->text(c, art->bold, count, W - 104, 15, 19, SUB, 2);
	// how many stars it would be with one light more
	const int over = used + 1 - least, would = play.done() ? play.stars() : over <= 0 ? 3 : over <= 1 ? 2 : 1;
	for (int i = 0; i < 3; i++) star(c, W - 82 + i * 26, 29, 11, 0, i < would ? 0xffffc53d : TRACK);

	p.box(16, LAMPS_Y, W - 32, LAMPS_H, 26, 0xff221b52, 2, EDGE);
	const int n = play.size();
	const float cell = (W - 40) / n, r = std::min(29.f, cell * .4f), y = LAMPS_Y + 82;
	const std::vector<int> on = play.now(flying ? 1 : 0);
	const std::vector<int> would_ = lamps::falls(play.crew[(size_t)who].reach, lamp, n);
	for (int i = 0; i < n; i++)
	{
		const float x = 20 + (i + .5f) * cell;
		const int is = on[(size_t)i], wish = play.wish[(size_t)i];
		const bool seen = play.seen(i, on), right = seen && is == wish, falls = !play.done() && std::find(would_.begin(), would_.end(), i) != would_.end();
		if (falls)
		{
			p.box(x - cell / 2 + 2, LAMPS_Y + 10, cell - 4, LAMPS_H - 20, 16, 0x26ffffff);
			p.box(x - cell * .3f, LAMPS_Y + LAMPS_H - 24, cell * .6f, 7, 3.5f, LIT[play.crew[(size_t)who].light]);
		}
		if (i == lamp && !play.done()) p.box(x - cell / 2 + 2, LAMPS_Y + 10, cell - 4, LAMPS_H - 20, 16, 0, 3.5f, 0xffffffff);
		if (!seen)
		{
			ringOf(p, x, y, r, is ? LIT[is] : 0xff17123c, r * .24f, 0xffb7aede);
			cloud(c, x, y - 2, r * 2.1f, 0xf0d6d0f0);
			art->text(c, art->heavy, "?", x, y - 15, 20, 0xff4a3f86, 1);
			continue;
		}
		ringOf(p, x, y, r, wish || is ? 0xff17123c : 0xff2f2865, r * .24f, wish ? LIT[wish] : 0xff6f67a6);
		if (is) ringOf(p, x, y, r * .62f, LIT[is], 0, 0);
		if (!wish) owl(c, x, y, r * 1.5f, is != 0);
		if (right && wish) star(c, x, LAMPS_Y + 30, 9, 0, 0xffffd54d);
		if (!wish) { art->text(c, art->bold, "dark", x, y + r + 9, 14, 0xffcfc6f2, 1); continue; }
		// what its colour is mixed of, and which of it is there: also for whoever can't tell the colours apart
		std::vector<int> parts;
		for (int l : { lamps::Red, lamps::Yellow, lamps::Blue }) if (wish & l) parts.push_back(l);
		for (size_t j = 0; j < parts.size(); j++)
		{
			const float px = x + ((float)j - (parts.size() - 1) / 2.f) * 17;
			ringOf(p, px, y + r + 18, 6.5f, is & parts[j] ? LIT[parts[j]] : 0, 2.2f, LIT[parts[j]]);
		}
		if (is & ~wish) art->text(c, art->heavy, "too much", x, y + r + 30, 13, 0xffffb3bd, 1, cell - 2);
		else if (parts.size() > 1) art->text(c, art->bold, COLOR[wish], x, y + r + 30, 13, 0xffcfc6f2, 1, cell - 2);
	}

	const int m = (int)with.size();
	const float wide = (W - 32 + 6) / (float)m;
	for (int i = 0; i < m; i++)
	{
		const float x = 16 + i * wide, w = wide - 6, mid = x + w / 2;
		const int left = play.left(i);
		p.box(x, CARDS_Y, w, CARDS_H, 20, i == who ? PICK : CARD, i == who ? 4 : 2, i == who ? LIT[play.crew[(size_t)i].light] : EDGE);
		buddies::drawPortrait(c, with[(size_t)i].who, mid - 58, CARDS_Y + 8, 68, true);
		// the lights they have, one below the other
		for (int j = 0; j < std::max(left, play.sparks[(size_t)i]); j++)
		{
			const float sx = mid + 22 + j / 3 * 19, sy = CARDS_Y + 23 + j % 3 * 20;
			ringOf(p, sx, sy, 7, j < left ? LIT[play.crew[(size_t)i].light] : 0, 1.5f, j < left ? mix(LIT[play.crew[(size_t)i].light], 0xff1b1350, .3f) : SUB);
		}
		reach(c, play.crew[(size_t)i], mid, CARDS_Y + 90, 15);
		const std::string name = std::string(1, (char)toupper(COLOR[play.crew[(size_t)i].light][0])) + (COLOR[play.crew[(size_t)i].light] + 1);
		art->text(c, art->heavy, name, mid, CARDS_Y + 103, 16, left ? INK : SUB, 1);
	}
	button(c, FOUR[0].x, FOUR[0].w, "A", RED, "Light");
	button(c, FOUR[1].x, FOUR[1].w, "Y", GREEN, "Undo");
	button(c, FOUR[2].x, FOUR[2].w, "X", BLUE, "Again");
	button(c, FOUR[3].x, FOUR[3].w, "B", AMBER, "Nights");
}

void Lamps::drawMap(Canvas& c)
{
	Pen p(c);
	art->text(c, art->heavy, std::string(PARTS[spot / PART]) + ", night " + std::to_string(spot + 1), W / 2, 12, 24, INK, 1);
	p.box(16, MAP_Y - 6, W - 32, 3 * MAP_H + 8, 26, CARD, 2, EDGE);
	for (int i = 0; i < NIGHTS; i++)
	{
		const float x = MAP_X + i % PART * MAP_W, y = MAP_Y + i / PART * MAP_H, mid = x + MAP_W / 2;
		const bool open = openNight(i), begun = running() && !play.thrown.empty() && play.number == i;
		static const uint32_t PART_COLOR[] = { 0xff8b5cf6, 0xff2a9bb8, 0xff5668e0 };
		if (i == spot) p.box(x + 1, y + 3, MAP_W - 2, MAP_H - 10, 18, PICK, 3.5f, ACCENT);
		ringOf(p, mid, y + 40, 24, stars[i] ? PART_COLOR[i / PART] : open ? CARD : SLOT, 3, open ? PART_COLOR[i / PART] : TRACK);
		art->text(c, art->heavy, std::to_string(i + 1), mid, y + 26, 21, stars[i] ? 0xffffffff : open ? INK : SUB, 1);
		if (begun) ringOf(p, mid + 19, y + 21, 7, 0xffffc53d, 2, CARD);	// (somebody is in the middle of it)
		if (stars[i]) for (int s = 0; s < 3; s++) star(c, mid + (s - 1) * 18, y + 80, 8, 0, s < stars[i] ? 0xffffc53d : TRACK);
	}
	button(c, THREE[0].x, THREE[0].w, "A", RED, running() && !play.thrown.empty() && play.number == spot ? "Go on" : "Play");
	button(c, THREE[1].x, THREE[1].w, "X", BLUE, "Helpers");
	button(c, THREE[2].x, THREE[2].w, "B", AMBER, "Back");
}

void Lamps::drawCrew(Canvas& c)
{
	Pen p(c);
	const int first = card / (int)PAGE * (int)PAGE, pages = ((int)book.size() + (int)PAGE - 1) / (int)PAGE;
	art->text(c, art->heavy, "Who comes along?", 24, 14, 25, INK);
	art->text(c, art->bold, chosen.empty() ? "The last three who came" : std::to_string(chosen.size()) + " of 3 chosen", W - 24, 19, 19, SUB, 2);
	for (int i = first; i < std::min((int)book.size(), first + (int)PAGE); i++)
	{
		const float x = 20 + (i - first) % (int)ACROSS * 120.f, y = 62 + (i - first) / (int)ACROSS * 160.f;
		const Member m = guest(book[(size_t)i].body);
		const bool in = std::any_of(chosen.begin(), chosen.end(), [&](const std::string& b) { return face(b) == face(m.body); }) || (chosen.empty() && i < (int)GUESTS);
		p.box(x + 3, y, 114, 152, 20, i == card ? PICK : CARD, i == card ? 4 : 2, i == card ? ACCENT : EDGE);
		buddies::drawPortrait(c, m.who, x + 17, y + 8, 86, true);
		reach(c, m.gives, x + 60, y + 108, 18);
		art->text(c, art->bold, book[(size_t)i].visits == 1 ? "1 visit" : std::to_string(book[(size_t)i].visits) + " visits", x + 60, y + 124, 15, SUB, 1);
		if (in) star(c, x + 98, y + 20, 14, 0, chosen.empty() ? TRACK : 0xffffc53d);
	}
	if (pages > 1) for (int i = 0; i < pages; i++) ringOf(p, W / 2 + (i - (pages - 1) / 2.f) * 16, 385, 3.5f, i == card / (int)PAGE ? ACCENT : TRACK, 0, 0);
	button(c, THREE[0].x, THREE[0].w, "A", RED, "Choose");
	button(c, THREE[1].x, THREE[1].w, "Y", GREEN, "The last ones");
	button(c, THREE[2].x, THREE[2].w, "B", AMBER, "Done");
}

void Lamps::drawWon(Canvas& c)
{
	Pen p(c);
	p.box(16, 14, W - 32, 364, 28, CARD, 2, EDGE);
	art->text(c, art->heavy, "Night " + std::to_string(play.number + 1) + " is lit!", W / 2, 28, 34, INK, 1);
	const float t = (float)(clock - since);
	const int got = play.stars();
	for (int i = 0; i < 3; i++)
	{
		const float x = W / 2 + (i - 1) * 104, up = spring(clamp01((t - .3f - i * .35f) / .8f));
		star(c, x, 142, 44, 0, TRACK);
		if (i < got) star(c, x, 142, 44 * up, .4f * (1 - up), 0xffffc53d);
	}
	const int used = (int)play.thrown.size();
	const std::string how = got == 3 ? "Not one light too many!" : "You used " + std::to_string(used) + " lights. " + std::to_string(play.answer.size()) + " are enough.";
	art->text(c, art->bold, got > was && was ? "Better than last time! " + how : how, W / 2, 202, 20, SUB, 1, W - 80);
	const float size = 104, step = std::min(118.f, 580.f / with.size());
	for (size_t i = 0; i < with.size(); i++) buddies::drawPortrait(c, with[i].who, W / 2 + ((float)i - (with.size() - 1) / 2.f) * step - size / 2, 240, size, true);
	art->text(c, art->bold, "Thank you, helpers!", W / 2, 348, 17, SUB, 1);
	button(c, THREE[0].x, THREE[0].w, "A", RED, play.number + 1 < NIGHTS ? "Next night" : "Nights");
	button(c, THREE[1].x, THREE[1].w, "X", BLUE, "Once more");
	button(c, THREE[2].x, THREE[2].w, "B", AMBER, play.number + 1 < NIGHTS ? "Nights" : "Back");
}

void Lamps::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	drawTop(top, s);
	if (fresh && !(at == Won && clock - since < 2.2)) return;	// (only the stars move there)
	art->background(bottom, art->bottomBg);
	switch (at)
	{
	case Map: drawMap(bottom); break;
	case Choosing: drawCrew(bottom); break;
	case Playing: drawNight(bottom); break;
	case Won: drawWon(bottom); break;
	}
	fresh = true;
}

}
