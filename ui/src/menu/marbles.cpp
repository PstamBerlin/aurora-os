#include "marbles.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <sstream>
#include "media.h"
#include "pages.h"
#include "playkit.h"
#include "plaza.h"
#include "sparks.h"

namespace menu {

using namespace aurora;
using namespace playkit;
using race::LANE;
using race::PART;
using race::RACES;

namespace {

const char* const PARTS[] = { "The garden", "The mountains", "The stars" };
const char* const KIND[] = { "glass", "rubber", "steel", "wood" };
const char* const PIECE[] = { "Ramp", "Arrows", "Bumps", "Loop", "Ice", "Hill", "Jump", "Mud" }, *const MANY[] = { "ramps", "arrows", "bumps", "loops", "ice", "hills", "jumps", "mud" };
const uint32_t FUR[ANIMALS] = { 0xff8a6fc4, 0xfff0a25a, 0xffe9e2ee, 0xffa0694a, 0xffef7b3c, 0xffb3b1c4, 0xff6cc46a, 0xff8b6248 };
const float LEFT = 72, CELL = 124, DROP = 22, BALL = 13;	// a row of the track, and how big a marble is on it
const float STRIP_Y = 48, STRIP_H = 52, BOX_Y = 192, TILE_W = 94, TILE_H = 92, VIEW_H = 290;

struct Frame { float ax, ay, bx, by; };				// where a part begins and ends
struct Spot2 { float x, y; };

float rowY(int parts, int row) { return parts > 2 * LANE ? 122 + row * 108.f : 176 + row * 128.f; }
Frame frameOf(int parts, int i)
{
	const int row = i / LANE, k = i % LANE;
	const float d = row & 1 ? -1 : 1, x = row & 1 ? LEFT + LANE * CELL : LEFT, y = rowY(parts, row);
	return { x + d * k * CELL, y + DROP * k / LANE, x + d * (k + 1) * CELL, y + DROP * (k + 1) / LANE };
}

// The way along a part: u from 0 to 1
Spot2 along(const Frame& f, int piece, float u, bool slip)
{
	const float size = std::fabs(f.bx - f.ax) / CELL, d = f.bx > f.ax ? 1 : -1, x = f.ax + (f.bx - f.ax) * u, y = f.ay + (f.by - f.ay) * u, pi = 3.14159265f;
	switch (piece)
	{
	case race::Bumps: return { x, y - 8 * size * std::fabs(std::sin(u * 4 * pi)) };
	case race::Hill: return { x, y - 25 * size * std::pow(std::sin(u * pi), 2.f) };
	case race::Mud: return { x, y + 5 * size * std::sin(u * pi) };
	case race::Jump:
		if (u < .25f || u > .75f) return { x, y };
		if (!slip) return { x, y - 26 * size * 4 * (u - .25f) * 2 * (1 - (u - .25f) * 2) };
		return { x, y + 40 * size * std::sin(std::min(1.f, (u < .5f ? u - .25f : .75f - u) * 4) * pi / 2) };
	case race::Loop:
	{
		// up to its foot, round it, and on
		const float r = 25 * size, mx = (f.ax + f.bx) / 2, my = (f.ay + f.by) / 2;
		if (u < .28f) return { f.ax + (mx - f.ax) * u / .28f, f.ay + (my - f.ay) * u / .28f };
		if (u > .72f) return { mx + (f.bx - mx) * (u - .72f) / .28f, my + (f.by - my) * (u - .72f) / .28f };
		const float a = (u - .28f) / .44f * 2 * pi;
		return { mx + d * r * std::sin(a), my - r * (1 - std::cos(a)) };
	}
	default: return { x, y };
	}
}
// and round the bend before the first part of a row, u from -1 to 0
Spot2 bend(int parts, int i, float u)
{
	const Frame a = frameOf(parts, i - 1), b = frameOf(parts, i);
	const float r = (b.ay - a.by) / 2, turn = (u + 1) * 3.14159265f, d = a.bx > a.ax ? 1 : -1;
	return { a.bx + d * r * .9f * std::sin(turn), a.by + r * (1 - std::cos(turn)) };
}

void line(buddies::Brush& b, const Frame& f, int piece, float from, float to, float lower)
{
	const int n = piece == race::Loop ? 30 : piece == race::Bumps || piece == race::Hill || piece == race::Mud ? 20 : 2;
	for (int i = 0; i <= n; i++) { const Spot2 s = along(f, piece, from + (to - from) * i / n, false); if (i) b.line(s.x, s.y + lower); else b.move(s.x, s.y + lower); }
}

// One part of the track
void part(Canvas& c, const Frame& f, int piece)
{
	const float k = c.w / W, size = std::fabs(f.bx - f.ax) / CELL, d = f.bx > f.ax ? 1 : -1;
	const float mx = (f.ax + f.bx) / 2, my = (f.ay + f.by) / 2;
	buddies::Brush b(c);
	b.place(0, 0, k, k);
	static const uint32_t COLOR[] = { 0xffd99a5b, 0xff7a5be0, 0xffff8a3d, 0xffff5d8f, 0xff8fe0ff, 0xff4cb06a, 0xff3f9df0, 0xff8a5a3c };
	const uint32_t color = COLOR[piece], light = mix(color, 0xffffffff, .45f), dark = mix(color, 0xff1b1350, .35f);
	const float thick = 11 * size, under = 6 * size;
	if (piece == race::Jump)
	{
		// a pond in the gap
		const float deep = (size < .85f ? 26 : 56) * size;	// (nearer in the small pictures)
		b.oval(mx, my + deep, 34 * size, 9 * size).fill(0xff2f7fd0);
		b.oval(mx - 4 * size, my + deep - 2 * size, 25 * size, 5 * size).fill(0xff7cc4ff);
		for (int s = 0; s < 2; s++)
		{
			const float u0 = s ? .75f : 0, u1 = s ? 1 : .25f;
			line(b, f, piece, u0, u1, under); b.stroke(thick, dark);
			line(b, f, piece, u0, u1, under); b.stroke(thick - 4 * size, color);
		}
		return;
	}
	if (piece == race::Loop)
	{
		const float r = 25 * size + under;
		b.oval(mx, my - 25 * size, r, r).stroke(thick * .8f, dark);
		b.oval(mx, my - 25 * size, r, r).stroke(thick * .45f, light);
		b.move(f.ax, f.ay + under).line(f.bx, f.by + under).stroke(thick, dark);
		b.move(f.ax, f.ay + under).line(f.bx, f.by + under).stroke(thick - 4 * size, color);
		return;
	}
	line(b, f, piece, 0, 1, under); b.stroke(thick, dark);
	line(b, f, piece, 0, 1, under); b.stroke(thick - 4 * size, color);
	if (piece == race::Arrows) for (int i = 0; i < 4; i++)
	{
		const Spot2 s = along(f, piece, .16f + i * .2f, false);
		b.move(s.x, s.y - 3 * size).line(s.x + d * 11 * size, s.y + 5.5f * size).line(s.x, s.y + 14 * size).stroke(4.5f * size, 0xffffe05e);
	}
	if (piece == race::Ice) for (int i = 0; i < 3; i++) { const Spot2 s = along(f, piece, .2f + i * .3f, false); b.move(s.x - 8 * size, s.y + 11 * size).line(s.x - 4 * size, s.y + 26 * size).line(s.x, s.y + 11 * size).fill(0xffd8f6ff); b.move(s.x - 14 * size, s.y + 3.5f * size).line(s.x + 6 * size, s.y + 4 * size).stroke(2.2f * size, 0xffffffff); }
	if (piece == race::Mud) for (int i = 0; i < 5; i++) { const Spot2 s = along(f, piece, .14f + i * .18f, false); b.oval(s.x, s.y + 4 * size, (7 + i % 2 * 3) * size, 4 * size).fill(i & 1 ? 0xffa8734d : 0xff6a4229); }
	if (piece == race::Hill) for (int i = 0; i < 3; i++) { const Spot2 s = along(f, piece, .3f + i * .2f, false); b.oval(s.x, s.y + 6 * size, 2.6f * size, 2.6f * size).fill(FEAST[i]); }
	if (piece == race::Ramp) for (int i = 0; i < 4; i++) { const Spot2 s = along(f, piece, .15f + i * .24f, false); b.move(s.x, s.y + 3 * size).line(s.x, s.y + 9 * size).stroke(1.6f * size, dark); }
}

void flag(Canvas& c, float x, float y, float size)
{
	Pen p(c);
	p.box(x - 1.5f, y - size, 3, size, 1, 0xff4a3a5e);
	for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) p.box(x + i * size * .14f, y - size + j * size * .14f, size * .14f + .4f, size * .14f + .4f, 0, (i + j) & 1 ? 0xffffffff : 0xff2a2050);
}

std::string nth(int n) { return n == 1 ? "1st" : n == 2 ? "2nd" : n == 3 ? "3rd" : std::to_string(n) + "th"; }
std::string seconds(double t) { char b[24]; snprintf(b, sizeof b, "%.1f s", std::max(0., t)); return b; }

Marbles::Member guest(const std::string& body)
{
	Marbles::Member m;
	meet::Visitor v;
	meet::read(body, v, buddies::DANCES, buddies::NRARES);
	m.who = v.who; m.body = body; m.kind = v.dance % race::KINDS;
	return m;
}
// 0 to 2: Starlight's own folk, then the animals
Marbles::Member native(int which)
{
	Marbles::Member m;
	if (which < 3) { m.own = which; m.who = ourFolk(which); } else m.animal = which - 3;
	m.kind = which % race::KINDS;
	return m;
}

const Quarter MARBLE_TWO[] = { { 16, 402 }, { 426, 198 } };

}

Marbles::Marbles(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)), small(1, 1), large(1, 1) {}
Marbles::~Marbles() = default;

int Marbles::nextRace() const { int n = 0; while (n < RACES && stars[(size_t)n] > 1) n++; return n; }

std::string Marbles::saved(const System& sys)
{
	std::istringstream all(slurp(sys.card() + "/aurora-marbles.txt"));
	std::string l, what;
	int n = 0;
	while (std::getline(all, l))
	{
		std::istringstream line(l);
		if (!(line >> what) || what != "stars") continue;
		n = 0;
		for (int s; n < RACES && line >> s && s > 1 && s < 4;) n++;
		break;
	}
	return n >= RACES ? "All tracks open" : "Race " + std::to_string(n + 1);
}

void Marbles::me(const std::vector<buddies::Buddy>& all)
{
	have = !all.empty();
	if (have) mine = all[0];
	fresh = false;
}

// ---- what is kept ---------------------------------------------------------------------------------------------------

// stars <24 numbers>; race <which> <how much help> for the track that is being built, m <who> for each of the others,
// p <the parts in its gaps, -1: none>
void Marbles::load()
{
	stars.assign((size_t)RACES, 0);
	with.clear(); play = race::Race(); helped = 0;
	std::istringstream all(slurp(file()));
	std::string l;
	int number = -1, help = 0;
	std::vector<Member> crew;
	std::vector<int> parts;
	while (std::getline(all, l))
	{
		std::istringstream line(l);
		std::string what, a;
		line >> what;
		if (what == "stars") for (int i = 0, s; i < RACES && line >> s; i++) stars[(size_t)i] = s >= 0 && s <= 3 ? s : 0;
		if (what == "race") { number = -1; crew.clear(); parts.clear(); int n; if (line >> n >> help && n >= 0 && n < RACES) number = n; }
		if (what == "m" && crew.size() < 9 && line >> a)
		{
			int i = -1;
			if (a == "own" || a == "animal") line >> i;
			if (a == "own" && i >= 0 && i < 3) crew.push_back(native(i));
			else if (a == "animal" && i >= 0 && i < ANIMALS) crew.push_back(native(3 + i));
			else if (const std::string b = bodyOf(a); !b.empty()) crew.push_back(guest(b));
		}
		if (what == "p") { parts.clear(); for (int p; parts.size() < 12 && line >> p;) parts.push_back(p); }
	}
	if (number < 0 || !openRace(number) || (int)crew.size() != race::rivalsIn(number)) return;
	std::vector<int> kinds;
	for (const Member& m : crew) kinds.push_back(m.kind);
	play = race::makeRace(number, kinds);
	for (size_t i = 0; i < parts.size() && i < play.put.size(); i++) play.set((int)i, parts[i]);
	with = crew; helped = std::max(0, std::min(99, help));
}

void Marbles::save()
{
	std::string o = "stars";
	for (int s : stars) o += " " + std::to_string(s);
	o += "\n";
	if (!with.empty())
	{
		o += "race " + std::to_string(play.number) + " " + std::to_string(helped) + "\n";
		for (const Member& m : with) o += "m " + (m.own >= 0 ? "own " + std::to_string(m.own) : m.animal >= 0 ? "animal " + std::to_string(m.animal) : hexOf(m.body)) + "\n";
		o += "p";
		for (int p : play.put) o += " " + std::to_string(p);
		o += "\n";
	}
	const std::string next = file() + ".new";
	bool ok;
	{ std::ofstream f(next, std::ios::binary); f << o; f.flush(); ok = f.good(); }
	if (ok && !std::rename(next.c_str(), file().c_str())) return;
	std::remove(next.c_str());
	message = "The card is full or can't be written: this isn't kept";
}

// ---- doing ----------------------------------------------------------------------------------------------------------

// Everybody gets their turn: with each race the row of visitors moves on
std::vector<Marbles::Member> Marbles::gather(int number) const
{
	const size_t n = (size_t)race::rivalsIn(number);
	std::vector<Member> crew;
	for (size_t i = 0; i < book.size() && crew.size() < n; i++) crew.push_back(guest(book[(i + (book.size() > n ? (size_t)number * n : 0)) % book.size()].body));
	static const int ORDER[] = { 0, 4, 6, 1, 7, 5, 2, 3, 8, 10, 9 };
	for (int i = 0; crew.size() < n; i++) crew.push_back(native(ORDER[(i + number * 2) % 11]));
	return crew;
}

void Marbles::prepare(int number)
{
	with = gather(number);
	std::vector<int> kinds;
	for (const Member& m : with) kinds.push_back(m.kind);
	play = race::makeRace(number, kinds);
	helped = 0; hole = 0; last = -1;
}

bool Marbles::begun() const { return !with.empty() && (helped || std::any_of(play.put.begin(), play.put.end(), [](int p) { return p != race::Empty; })); }

void Marbles::open()
{
	book.clear();
	meet::Book b;
	b.load(slurp(sys.card() + "/aurora-visitors.txt"));
	for (const auto& g : b.guests()) if (!bodyOf(hexOf(g.body)).empty()) book.push_back(g);
	message.clear();
	load();
	began = putAt = pushAt = -99;
	last = -1; hole = 0;
	runs.clear(); order.clear();
	if (begun()) { spot = play.number; go(Building); return; }	// (it goes on where it was)
	spot = std::min(RACES - 1, nextRace());
	prepare(spot);
	go(Tracks);
}

void Marbles::put(int piece)
{
	if (!play.set(hole, piece)) { message = "There is none of these left in the box"; ring("bump"); return; }
	if (std::all_of(play.put.begin(), play.put.end(), [](int p) { return p == race::Empty; })) helped = 0;	// (begun again)
	last = hole; putAt = clock;
	ring(piece == race::Empty ? "marble-out" : "marble-put");
	save();
}

// the next part that is still in the box, or none
void Marbles::change(int by)
{
	int p = play.put[(size_t)hole];
	for (int i = 0; i <= race::PIECES; i++)
	{
		p += by;
		if (p >= race::PIECES) p = race::Empty;
		if (p < race::Empty) p = race::PIECES - 1;
		if (p == race::Empty || p == play.put[(size_t)hole] || play.left(p) > 0) break;
	}
	put(p);
}

void Marbles::startRace()
{
	if (!play.ready())
	{
		message = "Fill all the gaps first";
		ring("bump");
		for (size_t i = 0; i < play.put.size(); i++) if (play.put[i] == race::Empty) { hole = (int)i; break; }
		return;
	}
	pushed.clear(); order.clear(); runs.clear();
	const std::vector<int> t = play.track();
	for (size_t i = 0; i < with.size(); i++) runs.push_back(race::roll(t, with[i].kind, play.startOf((int)i)));
	runs.push_back(race::roll(t, play.mine, play.startOf(-1)));
	began = clock; pushAt = -99; counted = false; beeps = slips = 0; heard = -1;
	go(Racing);
	ring("marble-ready");
}

void Marbles::push()
{
	const double t = time();
	if (t < play.startOf(-1) || counted) return;
	if (pushesLeft() < 1) { message = "No push left"; ring("bump"); return; }
	if (!pushed.empty() && t - pushed.back() < .25) return;	// (pressed twice at once)
	pushed.push_back(t); pushAt = clock;
	runs.back() = race::roll(play.track(), play.mine, play.startOf(-1), pushed);
	ring("marble-push");
}

int Marbles::place() const
{
	if (runs.empty()) return 1;
	const double t = std::max(0., time()), far = runs.back().far(t);
	int n = 1;
	for (size_t i = 0; i + 1 < runs.size(); i++) n += t >= runs.back().end ? runs[i].end < runs.back().end : runs[i].far(t) > far;
	return n;
}

// one's own marble is there: how it ended is known, and written down at once
void Marbles::count()
{
	counted = true;
	order.clear();
	for (int i = 0; i < (int)with.size(); i++) order.push_back(i);
	order.push_back(-1);
	const auto end = [&](int who) { return who < 0 ? runs.back().end : runs[(size_t)who].end; };
	std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return end(a) < end(b); });
	const int n = (int)(std::find(order.begin(), order.end(), -1) - order.begin()) + 1;
	before = stars[(size_t)play.number];
	stars[(size_t)play.number] = std::max(before, n == 1 ? helped ? 2 : 3 : n == 2 ? 2 : 1);
	deck.clear();
	for (int i = 0; i < buddies::DANCES; i++) deck.push_back(i);
	std::shuffle(deck.begin(), deck.end(), std::mt19937(std::random_device()()));
	save();
	ring("marble-flag");
}

bool Marbles::tracksKey(Key k)
{
	if (k == Key::B) return false;
	int to = spot;
	if (k == Key::Left) to--;
	if (k == Key::Right) to++;
	if (k == Key::Up) to -= PART;
	if (k == Key::Down) to += PART;
	if (to != spot && to >= 0 && to < RACES) { spot = to; if (openRace(spot)) prepare(spot); }
	if (k != Key::A) return true;
	if (!openRace(spot)) { message = "First be first or second in the race before"; ring("bump"); return true; }
	go(Building);
	save();
	ring("marble-start");
	return true;
}

void Marbles::buildKey(Key k)
{
	const int n = (int)play.put.size();
	if (k == Key::B) { spot = play.number; go(Tracks); }
	if (k == Key::Left) hole = (hole + n - 1) % n;
	if (k == Key::Right) hole = (hole + 1) % n;
	if (k == Key::Down || k == Key::R) change(1);
	if (k == Key::Up || k == Key::L) change(-1);
	if (k == Key::Y) { if (play.put[(size_t)hole] != race::Empty) put(race::Empty); }
	if (k == Key::A) startRace();
	if (k == Key::X)
	{
		const int g = play.help();
		if (g < 0) { message = "It's all right like this: race!"; return; }
		helped++; hole = last = g; putAt = clock;
		ring("marble-put");
		save();
	}
}

void Marbles::raceKey(Key k)
{
	if (k == Key::B && !counted) { runs.clear(); go(Building); return; }
	if (counted) { if (k == Key::A && time() > runs.back().end + .4) { go(Over); ring(order[0] < 0 ? play.number % PART == PART - 1 ? "marble-cheer" : "marble-win" : "marble-end"); } return; }
	if (k == Key::A || k == Key::Y) push();
}

void Marbles::overKey(Key k)
{
	const bool on = play.number + 1 < RACES && stars[(size_t)play.number] > 1;
	if (k == Key::A && on) { spot = play.number + 1; prepare(spot); go(Building); save(); ring("marble-start"); return; }
	if (k == Key::X || k == Key::A) { hole = 0; go(Building); }
	if (k == Key::B) { spot = on ? play.number + 1 : play.number; if (on) prepare(spot); go(Tracks); save(); }
}

bool Marbles::key(Key k)
{
	message.clear();
	fresh = false;
	switch (at)
	{
	case Tracks: return tracksKey(k);
	case Building: buildKey(k); break;
	case Racing: raceKey(k); break;
	case Over: overKey(k); break;
	}
	return true;
}

// the tiles of the track on the lower screen
static float stripW(int parts) { return (W - 32) / (float)parts; }

bool Marbles::tap(float x, float y)
{
	message.clear();
	fresh = false;
	if (at == Tracks)
	{
		if (const int b = hit(THREE, 3, x, y); b >= 0) return b == 1 ? true : key(b ? Key::B : Key::A);
		const int c = (int)std::floor((x - 24) / 74), r = (int)std::floor((y - 56) / 106);
		if (c < 0 || c >= PART || r < 0 || r > 2) return true;
		const int n = r * PART + c;
		if (n == spot) return key(Key::A);
		spot = n; if (openRace(spot)) prepare(spot);
		return true;
	}
	if (at == Building)
	{
		if (const int b = hit(FIVE, 5, x, y); b >= 0) { key(b == 0 ? Key::A : b == 1 ? Key::R : b == 2 ? Key::Y : b == 3 ? Key::X : Key::B); return true; }
		const std::vector<int> gaps = play.gaps();
		if (y >= STRIP_Y && y < STRIP_Y + STRIP_H)
		{
			const int i = (int)std::floor((x - 16) / stripW((int)play.fixed.size()));
			const auto g = std::find(gaps.begin(), gaps.end(), i);
			if (g == gaps.end()) return true;
			if (hole == (int)(g - gaps.begin()) && play.put[(size_t)hole] != race::Empty) put(race::Empty);	// (tapped again: back into the box)
			else hole = (int)(g - gaps.begin());
			return true;
		}
		const int c = (int)std::floor((x - 24) / TILE_W), r = (int)std::floor((y - BOX_Y) / TILE_H);
		if (c < 0 || c > 3 || r < 0 || r > 1 || !std::count(play.box.begin(), play.box.end(), r * 4 + c)) return true;
		if (play.put[(size_t)hole] == r * 4 + c) return true;
		if (play.left(r * 4 + c) < 1) { message = "There is none of these left in the box"; ring("bump"); return true; }
		put(r * 4 + c);
		for (size_t i = 1; i < play.put.size(); i++) if (const size_t g = ((size_t)hole + i) % play.put.size(); play.put[g] == race::Empty) { hole = (int)g; break; }
		return true;
	}
	if (at == Racing) { if (const int b = hit(MARBLE_TWO, 2, x, y); b >= 0) key(b ? Key::B : Key::A); else if (y < BUTTON_Y && !counted) push(); return true; }
	if (const int b = hit(THREE, 3, x, y); b >= 0) key(b == 0 ? Key::A : b == 1 ? Key::X : Key::B);
	return true;
}

bool Marbles::tick(double now)
{
	if (clock == 0) since = now;
	clock = now;
	if (at != Racing) return true;
	const double t = time();
	fresh = false;
	if (beeps == 0 && t >= 0) { beeps = 1; ring("marble-go"); }
	const race::Run& own = runs.back();
	if (!counted && t >= own.end) count();
	if (!counted && t > 0)
	{
		// what one hears of one's own marble: falling in, a loop, arrows
		const race::Stretch* s = own.on(t);
		if (s && s->slip && s->at != slips - 1) { slips = s->at + 1; ring("marble-slip"); }
		else if (s && s->at != heard && s->u0 >= 0) { heard = s->at; const int p = play.track()[(size_t)heard]; if (!s->slip && (p == race::Loop || p == race::Arrows || p == race::Jump)) ring("marble-whoosh"); }
	}
	double end = 0;
	for (const race::Run& r : runs) end = std::max(end, r.end);
	if (counted && (t >= end + .8 || t >= own.end + 3.2)) raceKey(Key::A);
	return true;
}

// ---- how it looks ---------------------------------------------------------------------------------------------------

void Marbles::portrait(Canvas& c, const Member* m, float x, float y, float size)
{
	if (m && m->animal >= 0) { beast(c, m->animal, x, y, size * .9f); return; }
	if (!m && !have) { star(c, x, y, size * .42f, 0, 0xffffc53d); return; }
	if (buddies::drawPortrait(c, m ? m->who : mine, x - size / 2, y - size / 2, size, paints > 0)) return;
	paints--;
}

// who: one of the others, -1 oneself. What it is made of can be seen on its rim, that turns as it rolls
void Marbles::marble(Canvas& c, int who, float x, float y, float r, float turn)
{
	const Member* m = who < 0 ? nullptr : &with[(size_t)who];
	const int kind = m ? m->kind : play.mine;
	const uint32_t color = m && m->animal >= 0 ? FUR[m->animal] : m || have ? buddies::SHIRT[std::max(0, std::min((int)buddies::SHIRTS - 1, (int)(m ? m->who : mine).shirt))] : 0xff7a5be0;
	const float k = c.w / W;
	if (x < -r * 2 || x > W + r * 2 || y < -r * 3 || y > H + r * 3) return;
	buddies::Brush b(c);
	const auto still = b.m;
	b.place(x * k, y * k, r * k, r * k);
	if (who < 0) b.oval(0, 0, 1.22f, 1.22f).fill(0xffffffff);
	static const uint32_t RIM[] = { 0xffd6f4ff, 0xff35324a, 0xffaab4c4, 0xffb0713f };
	b.oval(0, 0, 1.04f, 1.04f).fill(RIM[kind]);
	b.oval(0, 0, .84f, .84f).fill(mix(color, 0xffffffff, kind == race::Glass ? .5f : .25f));
	b.m = still;
	b.place(x * k, y * k, r * k, r * k, turn);
	for (int i = 0; i < 5; i++)
	{
		const float a = i * 1.2566f, cx = .94f * std::cos(a), cy = .94f * std::sin(a);
		if (kind == race::Glass) b.oval(cx, cy, .1f, .1f).fill(0xff6cc8ee);
		if (kind == race::Rubber) b.move(.84f * std::cos(a), .84f * std::sin(a)).line(1.04f * std::cos(a), 1.04f * std::sin(a)).stroke(.2f, 0xffff6fa5);
		if (kind == race::Steel) b.oval(cx, cy, .08f, .08f).fill(0xff5a6474);
		if (kind == race::Wood) b.move(.94f * std::cos(a), .94f * std::sin(a)).line(.94f * std::cos(a + .7f), .94f * std::sin(a + .7f)).stroke(.07f, 0xff7a4b28);
	}
	b.m = buddies::Brush::Matrix();
	portrait(c, m, x, y, r * 1.62f);
	b.place(x * k, y * k, r * k, r * k);
	b.move(-.62f, -.36f).bend(-.42f, -.7f, -.02f, -.76f).stroke(.13f, 0xb0ffffff);
}

// Sky, land and the whole track
void Marbles::track(Canvas& c, const std::vector<int>& parts)
{
	const int land = play.number / PART, n = (int)parts.size();
	const float k = c.w / W;
	static const uint32_t HIGH[] = { 0xff63b7ef, 0xff5d7fd6, 0xff1b1750 }, LOW[] = { 0xffe0f6e6, 0xffffd9c0, 0xff7a4fb0 };
	for (int y = 0; y < c.h; y++) std::fill_n(&c.px[(size_t)y * c.w], c.w, mix(HIGH[land], LOW[land], (float)y / c.h));
	Pen p(c);
	buddies::Brush b(c);
	b.place(0, 0, k, k);
	if (land < 2) for (int i = 0; i < 5; i++)
	{
		const float x = 50 + i * 134 + 30 * chance(i, 90), y = 62 + 70 * chance(i, 91), w = 66 + 40 * chance(i, 92);
		p.box(x - w / 2, y, w, w * .3f, w * .15f, 0x80ffffff); ringOf(p, x - w * .12f, y, w * .2f, 0x80ffffff, 0, 0); ringOf(p, x + w * .16f, y + 2, w * .15f, 0x80ffffff, 0, 0);
	}
	if (land == 0)
	{
		b.move(-10, 420).curve(120, 330, 260, 350, 380, 400).curve(480, 350, 580, 340, 650, 380).line(650, 500).line(-10, 500).fill(0xff9bd98a);
		b.move(-10, 452).bend(320, 408, 650, 446).line(650, 500).line(-10, 500).fill(0xff6cc46a);
		for (int i = 0; i < 22; i++) ringOf(p, 14 + i * 29.5f, 450 + 24 * chance(i, 93), 4, FEAST[i % 6], 1.5f, 0xffffffff);
	}
	if (land == 1)
	{
		static const float TOP[][3] = { { 90, 250, 190 }, { 300, 190, 240 }, { 520, 230, 210 } };
		for (const auto& t : TOP)
		{
			b.move(t[0] - t[2], 480).line(t[0], t[1]).line(t[0] + t[2], 480).fill(0xff8f93c9);
			b.move(t[0] - t[2] * .2f, t[1] + (480 - t[1]) * .2f).line(t[0], t[1]).line(t[0] + t[2] * .2f, t[1] + (480 - t[1]) * .2f).line(t[0] + t[2] * .07f, t[1] + (480 - t[1]) * .15f).line(t[0] - t[2] * .05f, t[1] + (480 - t[1]) * .22f).fill(0xffffffff);
		}
		b.move(-10, 450).bend(320, 412, 650, 452).line(650, 500).line(-10, 500).fill(0xff5f8f7c);
		for (int i = 0; i < 9; i++) { const float x = 30 + i * 74, y = 462 + 10 * chance(i, 94); b.move(x - 13, y).line(x, y - 34).line(x + 13, y).fill(0xff3f7362); }
	}
	if (land == 2)
	{
		for (int i = 0; i < 90; i++) ringOf(p, chance(i, 95) * W, chance(i, 96) * 440, .7f + 1.3f * chance(i, 97), faded(0xffffffff, .3f + .6f * chance(i, 98)), 0, 0);
		b.oval(540, 96, 34, 34).fill(0xffffd9a0); b.move(488, 108).bend(540, 122, 594, 84).stroke(6, 0xffff9fc0);
		b.oval(320, 560, 460, 130).fill(0xff5b4aa0);
		for (int i = 0; i < 7; i++) b.oval(50 + i * 92, 458 + 12 * chance(i, 99), 20, 5).fill(0xff483a86);
	}
	// what it stands on
	const uint32_t post = land == 2 ? 0xff8b82c8 : 0xffa58a72;
	for (int i = 0; i <= n; i++)
	{
		const Frame f = frameOf(n, std::min(n - 1, i));
		const float x = i < n ? f.ax : f.bx, y = i < n ? f.ay : f.by;
		if (i % LANE || i == n || i == 0) b.move(x, y + 8).line(x, 470).stroke(4, faded(post, .55f));
	}
	for (int i = LANE; i < n; i += LANE)
	{
		for (int s = 0; s < 3; s++)
		{
			for (int j = 0; j <= 16; j++) { const Spot2 q = bend(n, i, j / 16.f - 1); if (j) b.line(q.x, q.y); else b.move(q.x, q.y); }
			b.stroke(s == 0 ? 36 : s == 1 ? 31 : 22, s == 0 ? 0xff3a7f96 : s == 1 ? 0xff9fe3f2 : 0xffc9f2fa);	// (a pipe of glass)
		}
	}
	for (int i = 0; i < n; i++) if (parts[(size_t)i] != race::Empty) part(c, frameOf(n, i), parts[(size_t)i]);
	const Frame a = frameOf(n, 0), z = frameOf(n, n - 1);
	const float d = z.bx > z.ax ? 1 : -1;
	p.box(a.ax - 62, a.ay + 1, 64, 11, 4, 0xff4a3a5e);
	p.box(z.bx - (d < 0 ? 46 : 0), z.by + 1, 46, 11, 4, 0xff4a3a5e);
	flag(c, z.bx + d * 6, z.by + 3, 48);
}

// The track, drawn once for each way it is built; near: larger, for the lower screen
const Canvas& Marbles::picture(bool near, int w, int h)
{
	const std::vector<int> t = play.track();
	std::string want = std::to_string(play.number) + "x" + std::to_string(w);
	for (int p : t) want += "," + std::to_string(p);
	Canvas& c = near ? large : small;
	std::string& is = near ? largeFor : smallFor;
	if (is == want) return c;
	is = want;
	if (c.w != w || c.h != h) c = Canvas(w, h);
	track(c, t);
	return c;
}

// The marbles on it: left and top the corner of what is seen, zoom how much larger it is
void Marbles::rolling(Canvas& c, float left, float top, float zoom)
{
	const std::vector<int> t = play.track();
	const int n = (int)t.size();
	const double now = at == Racing ? time() : -1;
	std::vector<int> all = play.grid;
	std::stable_partition(all.begin(), all.end(), [](int w) { return w >= 0; });	// (one's own over the others)
	for (int who : all)
	{
		float x, y, turn = 0;
		const size_t slot = (size_t)(std::find(play.grid.begin(), play.grid.end(), who) - play.grid.begin());
		const race::Run* r = runs.empty() ? nullptr : &runs[who < 0 ? runs.size() - 1 : (size_t)who];
		const race::Stretch* s = r && now >= play.startOf(who) ? r->on(now) : nullptr;
		if (r && now >= r->end)
		{
			// there: they roll out one behind the other
			const Frame z = frameOf(n, n - 1);
			int first = 0;
			for (const race::Run& o : runs) first += o.end < r->end;
			const float d = z.bx > z.ax ? 1 : -1, out = std::max(6.f, 40.f - 9 * first);
			x = z.bx + d * out * clamp01((float)(now - r->end) * 3); y = z.by;
		}
		else if (s)
		{
			const float u = (float)race::Run::where(*s, now);
			const Spot2 q = u < 0 ? bend(n, s->at, u) : along(frameOf(n, s->at), t[(size_t)s->at], u, s->slip);
			x = q.x; y = q.y;
			turn = (float)(r->far(now) * CELL / BALL) * (s->at / LANE & 1 ? -1 : 1);
		}
		else { const Frame a = frameOf(n, 0); x = a.ax - 6 - slot * 11.f; y = a.ay; }
		const float size = BALL * zoom, px = (x - left) * zoom, py = (y - BALL + 2 - top) * zoom;
		if (s && s->slip && t[(size_t)s->at] == race::Jump && std::fabs(race::Run::where(*s, now) - .5) < .04) { Pen p(c); for (int i = 0; i < 3; i++) { const float f = (float)std::fmod(now * 1.5 + i * .33, 1.); ringOf(p, px, py + size * .5f, size * (1 + f), 0, 2, faded(0xffffffff, 1 - f)); } }
		if (who < 0 && clock - pushAt < .6) burst(c, px, py, (float)(clock - pushAt) * 1.6f, 8, 34 * zoom, 0xffffe05e);
		marble(c, who, px, py, size, turn);
	}
}

// what a marble loves: two small pictures of parts
void Marbles::likes(Canvas& c, int kind, float x, float y, float w)
{
	Pen p(c);
	for (int i = 0, n = 0; i < race::PIECES; i++)
	{
		if (!race::loves(kind, i)) continue;
		const float px = x + n++ * (w + 6);
		p.box(px, y, w, w * .72f, 8, 0xffeaf3ff, 1.5f, 0xffc9d6ee);
		part(c, { px + 5, y + w * .42f, px + w - 5, y + w * .46f }, i);
	}
}

void Marbles::drawPodium(Canvas& c)
{
	const Canvas& s = picture(false, c.w, c.h);
	// the track far behind them
	for (size_t i = 0; i < c.px.size(); i++) c.px[i] = mix(s.px[i], 0xff3a2f7a, .45f);
	Pen p(c);
	const float t = (float)(clock - since);
	const bool won = order[0] < 0, land = play.number % PART == PART - 1;
	p.box(-20, 424, W + 40, 90, 0, 0xff5b4aa0);
	static const float X[] = { W / 2, W / 2 - 132, W / 2 + 132 }, HIGH[] = { 118, 84, 58 };
	static const uint32_t METAL[] = { 0xffffc53d, 0xffc9d2e2, 0xffe09a5c };
	std::vector<buddies::Dancer> all;
	const double beat = std::max(0., (clock - since) * 112 / 60);
	for (int i = 0; i < std::min(3, (int)order.size()); i++)
	{
		const float up = gentle((t - (2 - i) * .25f) / .5f), h = HIGH[i] * up, y = 440 - h;
		float x = X[i];
		p.box(x - 62, y, 124, h + 60, 12, METAL[i]);
		p.box(x - 62, y, 124, 12, 6, mix(METAL[i], 0xffffffff, .5f));
		art->text(c, art->heavy, std::to_string(i + 1), x, y + 16, 34, 0xff4a3a5e, 1);
		const int who = order[(size_t)i];
		if (who >= 0 && with[(size_t)who].animal >= 0) { creature(c, with[(size_t)who].animal, x, y + 2, 118, 16 * std::fabs(std::sin((float)clock * 5 + i)), true); continue; }
		if (who < 0 && !have) { marble(c, who, x, y - 42 - 12 * std::fabs(std::sin((float)clock * 5)), 40, (float)clock); continue; }
		buddies::Move q = buddies::partyMove(deck, i, -1, "", beat, x);
		q.mood = i ? buddies::Mood::Happy : buddies::Mood::Laugh;	// (nobody cries up there, whatever they dance)
		q.time = (float)std::fmod(clock, 600.) + i;
		all.push_back({ who < 0 ? &mine : &with[(size_t)who].who, x, y + 3, 172, q });
	}
	if (!all.empty()) buddies::drawBuddies(c, all);
	if (won) { confetti(c, t, land ? 4 : 2.5f, land ? 90 : 50); for (int i = 0; i < 4; i++) burst(c, 80 + 480 * chance(i, 40), 90 + 110 * chance(i, 41), t - .3f - i * .4f, 14, 110); }
	const int own = (int)(std::find(order.begin(), order.end(), -1) - order.begin()) + 1;
	const std::string say = won && land ? play.number == RACES - 1 ? "Champion of all tracks!" : std::string(PARTS[play.number / PART]) + ": champion!" : won ? "You won the race!" : own == 2 ? "Second place!" : nth(own) + " place: try another track";
	const float k = c.w / W, wide = art->width(art->heavy, say, (int)(28 * k + .5f)) / k + 60, y = -60 + 108 * spring(t / 1.1f);
	p.box((W - wide) / 2, y, wide, 54, 27, CARD, 4, won ? 0xffffc53d : ACCENT);
	art->text(c, art->heavy, say, W / 2, y + 8, 28, INK, 1);
}

void Marbles::drawTop(Canvas& c, const Status& s)
{
	paints = 2;
	if (at == Over) drawPodium(c);
	else
	{
		const Canvas& t = picture(false, c.w, c.h);
		std::copy(t.px.begin(), t.px.end(), c.px.begin());
		Pen p(c);
		const std::vector<int> gaps = play.gaps();
		for (size_t i = 0; i < gaps.size(); i++)
		{
			const Frame f = frameOf((int)play.fixed.size(), gaps[i]);
			const float x = std::min(f.ax, f.bx), y = (f.ay + f.by) / 2;
			const bool here = at == Building && (int)i == hole;
			if (play.put[i] == race::Empty)
			{
				p.box(x + 4, y - 22, CELL - 8, 44, 14, 0x90ffffff, 2.5f, here ? ACCENT : 0xffffffff);
				art->text(c, art->heavy, "?", x + CELL / 2, y - 17, 26, 0xff5a4a9a, 1);
			}
			if (here) p.box(x + 1, y - 58, CELL - 2, 84, 16, faded(ACCENT, .1f + .06f * (float)std::sin(clock * 4)), 3, ACCENT);
			if ((int)i == last && at == Building && play.put[i] != race::Empty) burst(c, x + CELL / 2, y, (float)(clock - putAt), 9, 60);
		}
		rolling(c, 0, 0, 1);
		if (at == Racing && time() < .7)
		{
			// three lamps, then off they go
			const double t0 = time();
			p.box(W / 2 - 92, 52, 184, 62, 31, 0xff2a2050, 3, 0xffffffff);
			for (int i = 0; i < 3; i++) ringOf(p, W / 2 + (i - 1) * 52, 83, 19, t0 >= 0 ? 0xff3ecf8e : t0 > -COUNT + i * .8 ? 0xffe2455b : 0xff4a4080, 0, 0);
		}
		if (at == Racing && counted) for (int i = 0; i < 3; i++) burst(c, 200 + 120 * i, 150 + 50 * chance(i, 42), (float)(time() - runs.back().end - i * .25), 12, 90);
	}
	if (play.number >= 2 * PART || at == Over) { const Pale night; art->status(c, s); } else art->status(c, s);
	if (at == Tracks)
	{
		Pen p(c);
		p.box(W / 2 - 130, 46, 260, 38, 19, CARD, 2, EDGE);
		art->text(c, art->heavy, "Marble Race", W / 2, 51, 22, INK, 1);
	}
	if (const std::string line = s.notice.empty() ? message : s.notice; !line.empty()) art->news(c, line);
}

void Marbles::drawTracks(Canvas& c)
{
	Pen p(c);
	art->text(c, art->heavy, std::string(PARTS[spot / PART]) + ", race " + std::to_string(spot + 1), W / 2, 12, 24, INK, 1);
	p.box(16, 50, W - 32, 326, 26, CARD, 2, EDGE);
	static const uint32_t PART_COLOR[] = { 0xff3f9c57, 0xff5d7fd6, 0xff8b5cf6 };
	for (int i = 0; i < RACES; i++)
	{
		const float x = 24 + i % PART * 74.f, y = 56 + i / PART * 106.f, mid = x + 37;
		const bool can = openRace(i);
		const uint32_t color = PART_COLOR[i / PART];
		if (i == spot) p.box(x + 1, y + 3, 72, 98, 18, PICK, 3.5f, ACCENT);
		ringOf(p, mid, y + 38, 23, stars[(size_t)i] ? color : can ? CARD : SLOT, 3, can ? color : TRACK);
		art->text(c, art->heavy, std::to_string(i + 1), mid, y + 24, 21, stars[(size_t)i] ? 0xffffffff : can ? INK : SUB, 1);
		if (stars[(size_t)i]) for (int s = 0; s < 3; s++) star(c, mid + (s - 1) * 18, y + 78, 8, 0, s < stars[(size_t)i] ? 0xffffc53d : TRACK);
	}
	button(*art, c, THREE[0].x, THREE[0].w, "A", openRace(spot) ? RED : TRACK, "Build");
	int all = 0;
	for (int s : stars) all += s;
	art->text(c, art->bold, std::to_string(all) + " of " + std::to_string(3 * RACES) + " stars", W / 2, BUTTON_Y + 24, 19, SUB, 1);
	button(*art, c, THREE[2].x, THREE[2].w, "B", AMBER, "Back");
}

void Marbles::drawBox(Canvas& c)
{
	Pen p(c);
	const float k = c.w / W;
	const std::string title = "Race " + std::to_string(play.number + 1);
	art->text(c, art->heavy, title, 24, 12, 23, INK);
	art->text(c, art->bold, PARTS[play.number / PART], 24 + art->width(art->heavy, title, (int)(23 * k + .5f)) / k + 12, 15, 19, SUB);
	for (int s = 0; s < 3; s++) star(c, W - 84 + s * 24.f, 27, 10, 0, s < (helped ? 2 : 3) ? 0xffffc53d : TRACK);	// (what can be won)

	// the track in a row, its gaps to be tapped
	const std::vector<int> t = play.track(), gaps = play.gaps();
	const int n = (int)t.size();
	const float w = stripW(n);
	for (int i = 0; i < n; i++)
	{
		const float x = 16 + i * w;
		const auto g = std::find(gaps.begin(), gaps.end(), i);
		const bool gap = g != gaps.end(), here = gap && (int)(g - gaps.begin()) == hole;
		p.box(x + 1.5f, STRIP_Y, w - 3, STRIP_H, 10, gap ? 0xffffffff : 0xffd9e2f0, here ? 4 : gap ? 2.5f : 0, here ? ACCENT : 0xffb3a4f2);
		if (t[(size_t)i] == race::Empty) art->text(c, art->heavy, "?", x + w / 2, STRIP_Y + 10, 24, 0xff7a68c8, 1);
		else part(c, { x + 7, STRIP_Y + 31, x + w - 7, STRIP_Y + 34 }, t[(size_t)i]);
	}

	// one's own marble
	p.box(16, 108, W - 32, 74, 22, CARD, 2, EDGE);
	paints = 1;
	marble(c, -1, 56, 145, 27, 0);
	art->text(c, art->heavy, std::string("Yours is made of ") + KIND[play.mine], 98, 118, 20, INK);
	std::string love;
	for (int i = 0; i < race::PIECES; i++) if (race::loves(play.mine, i)) love += std::string(love.empty() ? "It loves " : " and ") + MANY[i];
	const bool first = play.number == 0 && !begun();
	art->text(c, art->bold, first ? "Build the track it likes best!" : love, 98, 147, 17, SUB);
	likes(c, play.mine, W - 32 - 146, 119, 68);

	// the box
	p.box(16, 188, 392, 196, 22, CARD, 2, EDGE);
	for (int i = 0; i < race::PIECES; i++)
	{
		const float x = 24 + i % 4 * TILE_W, y = BOX_Y + i / 4 * TILE_H + 4;
		const int all = (int)std::count(play.box.begin(), play.box.end(), i), left = play.left(i);
		if (!all) { p.box(x + 3, y, TILE_W - 6, TILE_H - 8, 14, SLOT); continue; }
		const bool in = play.put[(size_t)hole] == i;
		p.box(x + 3, y, TILE_W - 6, TILE_H - 8, 14, left ? 0xffeaf3ff : 0xffb9c0d0, in ? 4 : 2, in ? ACCENT : 0xffc9d6ee);
		part(c, { x + 14, y + 36, x + TILE_W - 14, y + 39 }, i);
		art->text(c, art->heavy, PIECE[i], x + 10, y + 59, 15, 0xff2a2050);
		art->text(c, art->heavy, std::to_string(left), x + TILE_W - 11, y + 57, 18, left ? 0xff6a4bd8 : 0xff6a7080, 2);
		if (!left) p.box(x + 3, y, TILE_W - 6, TILE_H - 8, 14, 0x60808898);
	}
	// and who else races, with what they love
	p.box(416, 188, 208, 196, 22, CARD, 2, EDGE);
	const float step = 188.f / std::max<size_t>(4, with.size());
	for (size_t i = 0; i < with.size(); i++)
	{
		const float y = 193 + (i + .5f) * step;
		paints = 1;
		marble(c, (int)i, 442, y, 15, 0);
		art->text(c, art->bold, KIND[with[i].kind], 464, y - 11, 16, INK);
		likes(c, with[i].kind, 522, y - 15, 42);
	}
	button(*art, c, FIVE[0].x, FIVE[0].w, "A", play.ready() ? RED : TRACK, "Race!", 17);
	button(*art, c, FIVE[1].x, FIVE[1].w, "R", 0xff6a6c84, "Part", 17);
	button(*art, c, FIVE[2].x, FIVE[2].w, "Y", GREEN, "Out", 17);
	button(*art, c, FIVE[3].x, FIVE[3].w, "X", BLUE, "Help", 17);
	button(*art, c, FIVE[4].x, FIVE[4].w, "B", AMBER, "Back", 17);
}

void Marbles::drawRace(Canvas& c)
{
	// one's own marble from nearby, the track moves under it
	const float zoom = 1.6f;
	const Canvas& t = picture(true, (int)(c.w * zoom), (int)(c.h * zoom));
	const int n = (int)play.fixed.size();
	const double now = time();
	const race::Run& own = runs.back();
	const race::Stretch* s = now >= play.startOf(-1) ? own.on(now) : nullptr;
	Spot2 q = { frameOf(n, 0).ax, frameOf(n, 0).ay };
	if (now >= own.end) q = { frameOf(n, n - 1).bx, frameOf(n, n - 1).by };
	else if (s) { const float u = (float)race::Run::where(*s, now); q = u < 0 ? bend(n, s->at, u) : along(frameOf(n, s->at), play.track()[(size_t)s->at], u, s->slip); }
	const float k = c.w / W, wide = W / zoom, high = VIEW_H / zoom;
	const int px = std::max(0, std::min(t.w - c.w, (int)((q.x - wide / 2) * zoom * k))), rows = (int)(VIEW_H * k), py = std::max(0, std::min(t.h - rows, (int)((q.y - high * .6f) * zoom * k)));
	for (int y = 0; y < rows; y++) std::copy_n(&t.px[(size_t)(py + y) * t.w + px], c.w, &c.px[(size_t)y * c.w]);
	paints = 2;
	rolling(c, px / (zoom * k), py / (zoom * k), zoom);

	Pen p(c);
	// under it: who is where
	p.box(0, VIEW_H, W, H - VIEW_H, 0, CARD);
	p.box(0, VIEW_H, W, 4, 0, ACCENT);
	const int pl = place();
	art->text(c, art->heavy, now < 0 ? "Ready?" : nth(pl), 24, VIEW_H + 24, 34, pl == 1 && now >= 0 ? 0xffe09a00 : INK);
	const float x0 = 184, x1 = 590, y = VIEW_H + 48;
	p.box(x0, y - 4, x1 - x0, 8, 4, TRACK);
	flag(c, x1 + 4, y + 16, 40);
	for (int i = 0; i < (int)runs.size(); i++)
	{
		const int who = i + 1 == (int)runs.size() ? -1 : i;
		marble(c, who, x0 + (x1 - x0) * (float)(runs[(size_t)i].far(std::max(0., now)) / n), y, who < 0 ? 17 : 13, 0);
	}
	const int left = pushesLeft();
	const Quarter& a = MARBLE_TWO[0];
	button(*art, c, a.x, a.w, "A", counted ? RED : left && now >= 0 ? RED : TRACK, counted ? "Go on" : left == 2 ? "Push! 2 left" : left == 1 ? "Push! 1 left" : "No push left", 24);
	button(*art, c, MARBLE_TWO[1].x, MARBLE_TWO[1].w, "B", counted ? TRACK : AMBER, "Stop");
}

void Marbles::drawOver(Canvas& c)
{
	Pen p(c);
	const float t = (float)(clock - since);
	const int own = (int)(std::find(order.begin(), order.end(), -1) - order.begin()), got = own == 0 ? helped ? 2 : 3 : own == 1 ? 2 : 1, n = (int)order.size();
	p.box(16, 14, W - 32, 364, 28, CARD, 2, EDGE);
	for (int s = 0; s < 3; s++)
	{
		star(c, W / 2 + (s - 1) * 76.f, 60 - (s == 1 ? 8 : 0), 30, 0, TRACK);
		if (s < got) star(c, W / 2 + (s - 1) * 76.f, 60 - (s == 1 ? 8 : 0), 30 * spring(clamp01((t - .3f - s * .3f) / .7f)), 0, 0xffffc53d);
	}
	art->text(c, art->bold, own == 0 && helped ? "Without help there are three stars" : own == 0 ? "Your track, your race!" : own == 1 ? "So close! The next track is open" : stars[(size_t)play.number] > 1 ? "The next track is open already" : "Come first or second for the next track", W / 2, 98, 18, SUB, 1);
	const float step = std::min(46.f, 236.f / n);
	for (int i = 0; i < n; i++)
	{
		const int who = order[(size_t)i];
		const float y = 134 + (i + .5f) * step;
		if (who < 0) p.box(90, y - step / 2 + 1, W - 180, step - 2, 14, PICK, 2.5f, ACCENT);
		art->text(c, art->heavy, std::to_string(i + 1), 118, y - 14, 22, INK, 1);
		paints = 1;
		marble(c, who, 160, y, std::min(17.f, step * .4f), 0);
		const Member* m = who < 0 ? nullptr : &with[(size_t)who];
		art->text(c, art->heavy, !m ? "You" : m->animal >= 0 ? ANIMAL[m->animal] : m->own >= 0 ? m->who.name : "A visitor", 194, y - 12, 19, INK);
		art->text(c, art->bold, KIND[m ? m->kind : play.mine], 388, y - 11, 17, SUB, 1);
		art->text(c, art->bold, seconds(who < 0 ? runs.back().end : runs[(size_t)who].end), W - 106, y - 11, 18, INK, 2);
	}
	const bool on = play.number + 1 < RACES && stars[(size_t)play.number] > 1;
	button(*art, c, THREE[0].x, THREE[0].w, "A", RED, on ? "Next race" : "Try again");
	button(*art, c, THREE[1].x, THREE[1].w, "X", BLUE, "Change track");
	button(*art, c, THREE[2].x, THREE[2].w, "B", AMBER, "All races");
}

void Marbles::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	drawTop(top, s);
	if (fresh && !(at == Over && clock - since < 2)) return;
	if (at != Racing) art->background(bottom, art->bottomBg);
	switch (at)
	{
	case Tracks: drawTracks(bottom); break;
	case Building: drawBox(bottom); break;
	case Racing: drawRace(bottom); break;
	case Over: drawOver(bottom); break;
	}
	fresh = true;
}

}
