#include "knights.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <random>
#include <sstream>
#include "../buddies/dances.h"
#include "media.h"
#include "pages.h"
#include "playkit.h"
#include "plaza.h"
#include "sparks.h"

namespace menu {

using namespace aurora;
using namespace playkit;
using knight::GIANTS;
using knight::PART;
using knight::TEAM;

namespace {

const float PI = 3.14159265f, GROUND = 418, TALL = 158, CARD_Y = 122, CARD_H = 206;
const uint32_t GOLD = 0xffffc53d, OUCH = 0xffe2455b, FINE = 0xff128a6d;
const char* const PARTS[] = { "The meadow", "The castle", "The clouds" };
const char* const SWING[] = { "Strike", "Leap", "Spin", "Shield" };
const char* const PLACE[] = { "head", "belly", "legs" };
struct Told { const char *name, *how; };
const Told ATTACK[] = { { "Next he yawns", "Nothing to be afraid of" }, { "Next he stomps", "One ring: jump!" }, { "Next he slams", "One quick ring, it costs 2 hearts" }, { "Next he drums", "Three rings, one after the other" },
	{ "Next he plays a trick", "The ring stops, wait for it! 2 hearts" }, { "Next he eats cake", "Take 5 from him now and it falls down" } };

Knights::Member guest(const std::string& body)
{
	Knights::Member m;
	meet::Visitor v;
	meet::read(body, v, buddies::DANCES, buddies::NRARES);
	m.who = v.who; m.body = body;
	return m;
}
Knights::Member native(int which)	// 0 to 2: Starlight's own folk, then the animals
{
	Knights::Member m;
	if (which < 3) { m.own = which; m.who = ourFolk(which); } else m.animal = which - 3;
	return m;
}

// a sword for those who are drawn flat, its handle at x, y; turn: 0 up
void sword(Canvas& c, float x, float y, float size, float turn, uint32_t hilt)
{
	const float k = c.w / W;
	buddies::Brush b(c);
	b.place(x * k, y * k, size * k, size * k, turn);
	b.move(0, .16f).line(0, -.06f).stroke(.1f, 0xff8a5a34);
	b.oval(0, .19f, .07f, .07f).fill(hilt);
	b.move(0, -.14f).line(0, -.92f).stroke(.17f, 0xffc48b4c);
	b.move(0, -.14f).line(0, -.92f).stroke(.12f, 0xffe6b777);
	b.move(0, -.2f).line(0, -.82f).stroke(.02f, 0xffb67c3e);
	b.move(-.2f, -.1f).line(.2f, -.1f).stroke(.09f, hilt);
}
void shield(Canvas& c, float x, float y, float size, uint32_t color)
{
	Pen p(c);
	ringOf(p, x, y, size, 0xff8a5a34, 0, 0);
	ringOf(p, x, y, size * .84f, color, 0, 0);
	ringOf(p, x, y, size * .6f, 0xfffbf8ff, 0, 0);
	ringOf(p, x, y, size * .45f, color, 0, 0);
	ringOf(p, x, y, size * .22f, GOLD, 0, 0);
}
void heart(Canvas& c, float x, float y, float size, uint32_t color)
{
	const float k = c.w / W;
	buddies::Brush b(c);
	b.place(x * k, y * k, size * k, size * k);
	b.move(0, .42f).curve(-.7f, -.02f, -.42f, -.52f, 0, -.2f).curve(.42f, -.52f, .7f, -.02f, 0, .42f).fill(color);
}
// how far a ring has closed, 0 to 1
double closed(const knight::Ring& r, double t)
{
	const double all = r.at - r.from - r.rest, e = t - r.from, half = all * .55;
	return std::max(0., (e < half ? e : e < half + r.rest ? half : e - r.rest) / all);
}

}

Knights::Knights(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)), place(1, 1) {}
Knights::~Knights() = default;

int Knights::nextGiant() const { int n = 0; while (n < GIANTS && stars[(size_t)n] > 0) n++; return n; }

std::string Knights::saved(const System& sys)
{
	std::istringstream all(slurp(sys.card() + "/aurora-knights.txt"));
	std::string l, what;
	int n = 0;
	while (std::getline(all, l))
	{
		std::istringstream line(l);
		if (!(line >> what) || what != "stars") continue;
		n = 0;
		for (int s; n < GIANTS && line >> s && s > 0 && s < 4;) n++;
		break;
	}
	return n >= GIANTS ? "All giants happy" : "Giant " + std::to_string(n + 1);
}

void Knights::me(const std::vector<buddies::Buddy>& all)
{
	have = !all.empty();
	if (have) mine = all[0];
	fresh = false;
}

// ---- what is kept ---------------------------------------------------------------------------------------------------

// stars <24 numbers>; fight <which> <his mood> <hearts> <cheer> <turn> <who rests, four numbers> as it stood before this
// turn, and m <who> for each of the three others
void Knights::load()
{
	stars.assign((size_t)GIANTS, 0);
	with.clear(); play = knight::Fight();
	std::istringstream all(slurp(file()));
	std::string l;
	knight::Fight f;
	bool there = false;
	std::vector<Member> crew;
	while (std::getline(all, l))
	{
		std::istringstream line(l);
		std::string what, a;
		line >> what;
		if (what == "stars") for (int i = 0, s; i < GIANTS && line >> s; i++) stars[(size_t)i] = s >= 0 && s <= 3 ? s : 0;
		if (what == "fight")
		{
			crew.clear(); f = knight::Fight();
			there = bool(line >> f.number >> f.mood >> f.hearts >> f.cheer >> f.turn >> f.rest[0] >> f.rest[1] >> f.rest[2] >> f.rest[3]);
			there = there && f.number >= 0 && f.number < GIANTS && f.mood > 0 && f.mood <= knight::moodOf(f.number) && f.hearts > 0 && f.hearts <= knight::HEARTS && f.cheer >= 0 && f.cheer <= knight::CHEER && f.turn >= 0 && f.turn < 10000;
			for (int i = 0; i < TEAM; i++) f.rest[i] = i && f.rest[i] == 1;		// (oneself never rests)
		}
		if (what == "m" && crew.size() < 9 && line >> a)
		{
			int i = -1;
			if (a == "own" || a == "animal") line >> i;
			if (a == "own" && i >= 0 && i < 3) crew.push_back(native(i));
			else if (a == "animal" && i >= 0 && i < ANIMALS) crew.push_back(native(3 + i));
			else if (const std::string b = bodyOf(a); !b.empty()) crew.push_back(guest(b));
		}
	}
	if (!there || !openGiant(f.number) || (int)crew.size() != TEAM - 1) return;
	play = f; with = crew;
}

void Knights::save()
{
	std::string o = "stars";
	for (int s : stars) o += " " + std::to_string(s);
	o += "\n";
	if (!with.empty() && !play.won() && !play.lost())
	{
		o += "fight";
		for (int v : { play.number, play.mood, play.hearts, play.cheer, play.turn, play.rest[0], play.rest[1], play.rest[2], play.rest[3] }) o += " " + std::to_string(v);
		o += "\n";
		for (const Member& m : with) o += "m " + (m.own >= 0 ? "own " + std::to_string(m.own) : m.animal >= 0 ? "animal " + std::to_string(m.animal) : hexOf(m.body)) + "\n";
	}
	const std::string next = file() + ".new";
	bool ok;
	{ std::ofstream f(next, std::ios::binary); f << o; f.flush(); ok = f.good(); }
	if (ok && !std::rename(next.c_str(), file().c_str())) return;
	std::remove(next.c_str());
	message = "The card is full or can't be written: this isn't kept";
}

// ---- doing ----------------------------------------------------------------------------------------------------------

// Everybody gets their turn: with each giant the row of visitors moves on, and so does who leaps, spins or has the shield
std::vector<Knights::Member> Knights::gather(int number) const
{
	const size_t n = TEAM - 1;
	std::vector<Member> crew;
	for (size_t i = 0; i < book.size() && crew.size() < n; i++) crew.push_back(guest(book[(i + (book.size() > n ? (size_t)number * n : 0)) % book.size()].body));
	static const int ORDER[] = { 0, 6, 4, 1, 7, 5, 2, 3, 8, 10, 9 };
	for (int i = 0; crew.size() < n; i++) crew.push_back(native(ORDER[(i + number * 2) % 11]));
	std::rotate(crew.begin(), crew.begin() + number % (int)n, crew.end());
	return crew;
}

void Knights::prepare(int number)
{
	with = gather(number);
	play = knight::begin(number);
	pick = 0; perfects = 0;
}

void Knights::open()
{
	book.clear();
	meet::Book b;
	b.load(slurp(sys.card() + "/aurora-visitors.txt"));
	for (const auto& g : b.guests()) if (!bodyOf(hexOf(g.body)).empty()) book.push_back(g);
	message.clear(); word.clear();
	load();
	beats.clear(); falls = 0; fellTo = -1; perfects = 0; pick = 0;
	turnAt = wordAt = -99;
	if (begun()) { spot = play.number; go(Choosing); return; }	// (it goes on where it was)
	spot = std::min(GIANTS - 1, nextGiant());
	prepare(spot);
	go(Lineup);
}

void Knights::choose(int who)
{
	pick = who;
	fresh = false;
}

void Knights::forward()
{
	if (!play.can(pick)) { message = pick == knight::Together ? "Press at the right moment to fill the cheer" : "They went just now and have to rest"; ring("bump"); return; }
	const double r = knight::ringTime(play.number);
	beats.assign(1, {});
	beats[0].ring = { .35, .35 + r, 0 };
	dealt = hurt = thumps = 0; done = false; word.clear();
	go(Striking);
	ring("knight-go");
}

std::vector<double> Knights::closing() const
{
	std::vector<double> o;
	if (at == Striking || at == Dodging) for (const Beat& b : beats) if (b.q < 0) o.push_back(b.ring.at - t());
	return o;
}

void Knights::press()
{
	for (Beat& b : beats)
	{
		if (b.q >= 0) continue;
		if (t() < b.ring.from) return;			// (it isn't there yet)
		const double off = t() - b.ring.at;
		b.early = off < 0;
		judge(b, std::fabs(off) <= perfect() ? knight::Perfect : std::fabs(off) <= good() ? knight::Good : knight::Miss);
		return;
	}
}

void Knights::judge(Beat& b, int q)
{
	b.q = q; b.when = t();
	fresh = false;
	if (q == knight::Perfect) perfects++;
	const bool full = play.cheer >= knight::CHEER;
	if (at == Striking)
	{
		const int target = pick == knight::Together ? knight::None : play.target(pick);
		const bool lid = pick != knight::Together && target == play.now().guard, itch = pick != knight::Together && target != knight::None && target == play.now().itch;
		dealt = play.strike(pick, q);
		if (lid) { say("CLONK! The lid", 0xff5f6a80); ring("knight-clonk"); }
		else if (q == knight::Miss) { say(b.early ? "Too early" : "Too late", OUCH); ring("knight-miss"); }
		else { say(itch ? "That tickles!" : q == knight::Perfect ? "Perfect!" : "Good!", q == knight::Perfect ? GOLD : FINE); ring(pick == knight::Together ? "knight-all" : q == knight::Perfect ? "knight-perfect" : "knight-hit"); }
	}
	else
	{
		const bool shielded = play.covered && q == knight::Miss;
		const int h = play.guard(q);
		hurt += h;
		if (h) { say(b.early ? "Too early: ouch!" : "Ouch!", OUCH); ring("knight-ouch"); }
		else if (shielded) { say("The shield holds!", 0xff3f7fe8); ring("knight-block"); }
		else { say(q == knight::Perfect ? "Perfect!" : "Good!", q == knight::Perfect ? GOLD : FINE); ring(q == knight::Perfect ? "knight-perfect" : "knight-block"); }
		// (who has no hearts left needn't jump any more)
		if (play.lost()) for (Beat& o : beats) if (o.q < 0) { o.q = knight::Miss; o.when = 1e9; }
	}
	if (!full && play.cheer >= knight::CHEER) message = "The cheer is full: X, all together!";
}

void Knights::finish()
{
	if (at == Striking)
	{
		if (play.won()) { over(); return; }
		beats.clear();
		for (const knight::Ring& r : play.rings()) { Beat b; b.ring = r; beats.push_back(b); }
		thumps = 0; done = false; word.clear();
		go(Dodging);
		if (play.now().attack == knight::Yawn) ring("knight-yawn"); else if (play.now().attack == knight::Snack) ring("knight-snack"); else ring("knight-wind");
		return;
	}
	if (play.lost()) { over(); return; }
	play.next();
	beats.clear();
	pick = play.can(pick) && pick != knight::Together ? pick : play.can(knight::Together) ? knight::Together : 0;
	turnAt = clock;
	go(Choosing);
	save();
}

void Knights::over()
{
	const bool won = play.won();
	if (won) stars[(size_t)play.number] = std::max(stars[(size_t)play.number], play.stars());
	if (won) falls = 0; else { falls = fellTo == play.number ? falls + 1 : 1; fellTo = play.number; }
	deck.clear();
	for (int i = 0; i < buddies::DANCES; i++) deck.push_back(i);
	std::shuffle(deck.begin(), deck.end(), std::mt19937(std::random_device()()));
	word.clear(); message.clear(); beats.clear();
	go(Over);
	save();
	ring(won ? play.number % PART == PART - 1 ? "knight-cheer" : "knight-win" : "knight-end");
}

bool Knights::lineupKey(Key k)
{
	if (k == Key::B) return false;
	int to = spot;
	if (k == Key::Left) to--;
	if (k == Key::Right) to++;
	if (k == Key::Up) to -= PART;
	if (k == Key::Down) to += PART;
	if (to != spot && to >= 0 && to < GIANTS) { spot = to; if (spot != play.number || !begun()) turnAt = clock; }
	if (k != Key::A) return true;
	if (!openGiant(spot)) { message = "First cheer up the giant before"; ring("bump"); return true; }
	if (!begun() || play.number != spot) prepare(spot);	// (else it goes on)
	turnAt = clock;
	go(Choosing);
	save();
	ring("knight-start");
	return true;
}

void Knights::chooseKey(Key k)
{
	if (k == Key::B) { spot = play.number; go(Lineup); return; }
	const int all = play.can(knight::Together) ? TEAM + 1 : TEAM;
	if (k == Key::Left || k == Key::L) choose((pick + all - 1) % all);
	if (k == Key::Right || k == Key::R) choose((pick + 1) % all);
	if (k == Key::Down && play.can(knight::Together)) choose(knight::Together);
	if (k == Key::Up && pick == knight::Together) choose(0);
	if (k == Key::X) { choose(knight::Together); if (!play.can(pick)) { forward(); choose(0); return; } forward(); }
	if (k == Key::A) forward();
}

void Knights::overKey(Key k)
{
	const bool on = play.won() && play.number + 1 < GIANTS;
	if (k == Key::B) { spot = on ? play.number + 1 : play.number; prepare(spot); turnAt = clock; go(Lineup); save(); return; }
	if (k != Key::A && k != Key::X) return;
	if (clock - since < .5) return;			// (still pressing for the last ring)
	spot = k == Key::A && on ? play.number + 1 : play.number;
	prepare(spot); turnAt = clock;
	go(Choosing); save(); ring("knight-start");
}

bool Knights::key(Key k)
{
	if (at == Striking || at == Dodging) { if (k == Key::A || k == Key::B || k == Key::X || k == Key::Y) press(); return true; }
	message.clear();
	fresh = false;
	switch (at)
	{
	case Lineup: return lineupKey(k);
	case Choosing: chooseKey(k); break;
	default: overKey(k); break;
	}
	return true;
}

bool Knights::tap(float x, float y)
{
	if (at == Striking || at == Dodging) { press(); return true; }
	message.clear();
	fresh = false;
	if (const int b = hit(THREE, 3, x, y); b >= 0)
	{
		if (at == Lineup) return b == 1 ? true : key(b ? Key::B : Key::A);
		return key(b == 0 ? Key::A : b == 1 ? Key::X : Key::B);
	}
	if (at == Lineup)
	{
		const int c = (int)std::floor((x - 24) / 74), r = (int)std::floor((y - 56) / 106);
		if (c < 0 || c >= PART || r < 0 || r > 2) return true;
		if (r * PART + c == spot) return key(Key::A);
		spot = r * PART + c;
	}
	if (at == Choosing)
	{
		if (y >= CARD_Y && y < CARD_Y + CARD_H) for (int i = 0; i < TEAM; i++) if (x >= FOUR[i].x && x < FOUR[i].x + FOUR[i].w) { if (i == pick) forward(); else choose(i); return true; }
		if (y >= 332 && y < 386 && play.can(knight::Together)) { if (pick == knight::Together) forward(); else choose(knight::Together); }
	}
	return true;
}

bool Knights::tick(double now)
{
	if (clock == 0) since = now;
	clock = now;
	if (at != Striking && at != Dodging) return true;
	fresh = false;
	for (Beat& b : beats) if (b.q < 0 && t() > b.ring.at + good()) { b.early = false; judge(b, knight::Miss); }
	double last = 0;
	for (const Beat& b : beats) last = std::max(last, b.ring.at);
	if (at == Striking) { if (t() > last + (play.won() ? 1.5 : 1.05)) finish(); return true; }
	const int attack = play.now().attack;
	if (attack == knight::Snack && !done && t() > 1.1)
	{
		done = true;
		const bool fell = play.dealt >= knight::Fight::HARD;
		const int m = play.snack();
		say(fell ? "His cake fell down!" : m ? "Yum! Grumpy again: +" + std::to_string(m) : "Yum!", fell ? FINE : OUCH);
		if (fell) ring("knight-perfect");
	}
	if (t() > (beats.empty() ? attack == knight::Snack ? 2.5 : 1.7 : last + (play.lost() ? 1.6 : 1.05))) finish();
	return true;
}

// ---- how it looks ---------------------------------------------------------------------------------------------------

void Knights::portrait(Canvas& c, int who, float x, float y, float size)
{
	const Member* m = member(who);
	if (m && m->animal >= 0) { beast(c, m->animal, x, y, size * .9f); return; }
	if (!m && !have) { star(c, x, y, size * .42f, 0, GOLD); return; }
	if (buddies::drawPortrait(c, m ? m->who : mine, x - size / 2, y - size / 2, size, paints > 0)) return;
	paints--;
}

void Knights::hearts(Canvas& c, float x, float y, float size)
{
	for (int i = 0; i < knight::HEARTS; i++) heart(c, x + i * size * 1.12f, y, size, i < play.hearts ? OUCH : faded(0xff1b1350, .22f));
}

// The meadow, the castle's yard or the clouds, and who looks on. Made once for each giant
void Knights::arena(Canvas& c)
{
	const int part = (at == Lineup ? spot : play.number) / PART;
	std::string key = std::to_string(part) + " " + std::to_string(c.w);
	for (const Member& m : with) key += " " + std::to_string(m.animal);
	if (key != placeFor)
	{
		placeFor = key;
		place = Canvas(c.w, c.h);
		Canvas& q = place;
		Pen p(q);
		const float k = q.w / W;
		buddies::Brush b(q);
		b.place(0, 0, k, k);
		static const uint32_t SKY[][2] = { { 0xff6cc0f5, 0xffd9f3ff }, { 0xfff7b26a, 0xffffe6bd }, { 0xff3a2f7a, 0xfff09ac0 } };
		for (int y = 0; y < q.h; y++) std::fill_n(&q.px[(size_t)y * q.w], q.w, mix(SKY[part][0], SKY[part][1], std::min(1.f, y / (q.h * .72f))));
		const auto cloud = [&](float x, float y, float s, uint32_t color) { for (const auto& o : { std::array<float, 3>{ -26, 4, 16 }, { -8, -6, 21 }, { 14, -3, 18 }, { 30, 6, 13 } }) ringOf(p, x + o[0] * s, y + o[1] * s, o[2] * s, color, 0, 0); p.box(x - 42 * s, y + 4 * s, 84 * s, 15 * s, 7 * s, color); };
		if (part == 0)
		{
			for (int i = 0; i < 5; i++) cloud(60 + i * 140, 80 + 40 * chance(i, 100), .8f + .4f * chance(i, 101), 0xccffffff);
			b.move(-10, 330).curve(120, 240, 240, 260, 340, 310).curve(430, 250, 560, 250, 660, 320).line(660, 480).line(-10, 480).fill(0xff9ad88c);
			// two tents
			for (int i = 0; i < 2; i++)
			{
				const float x = i ? 566 : 82, y = 318;
				const uint32_t one = i ? 0xff4fa8ef : 0xffef6a78;
				b.move(x - 62, y).line(x - 50, y - 62).line(x + 50, y - 62).line(x + 62, y).fill(0xfffffaf0);
				for (int s = -1; s < 2; s++) b.move(x + s * 38 - 10, y).line(x + s * 32 - 8, y - 62).line(x + s * 32 + 8, y - 62).line(x + s * 38 + 10, y).fill(one);
				b.move(x - 60, y - 58).line(x, y - 118).line(x + 60, y - 58).bend(x, y - 48, x - 60, y - 58).fill(one);
				b.move(x, y - 116).line(x, y - 144).stroke(3, 0xff7a4b32);
				b.move(x, y - 144).line(x + 26, y - 136).line(x, y - 127).fill(GOLD);
			}
		}
		if (part == 1)
		{
			// the wall with its two towers
			p.box(-10, 176, W + 20, 200, 0, 0xffc9b2a0);
			for (int i = 0; i < 12; i++) p.box(-6 + i * 58.f, 156, 34, 24, 3, 0xffc9b2a0);
			for (int i = 0; i < 40; i++) p.box(chance(i, 102) * 620, 190 + 24.f * (i % 7), 34, 13, 4, 0x28805a50);
			for (float x : { 40.f, 600.f })
			{
				p.box(x - 46, 96, 92, 270, 4, 0xffb89d8c);
				for (int i = 0; i < 3; i++) p.box(x - 50 + i * 36.f, 76, 28, 26, 3, 0xffb89d8c);
				p.box(x - 13, 128, 26, 40, 13, 0xff5b4660);
				b.move(x - 20, 196).line(x + 20, 196).line(x + 20, 268).line(x, 254).line(x - 20, 268).fill(x < 100 ? 0xffe2455b : 0xff3f7fe8);
				star(q, x, 224, 11, 0, GOLD);
			}
			b.move(275, 330).line(275, 250).curve(275, 196, 365, 196, 365, 250).line(365, 330).fill(0xff8a6a52);
			for (int i = 0; i < 4; i++) b.move(288 + i * 21.f, 330).line(288 + i * 21.f, 214).stroke(4, 0xff6c5040);
		}
		if (part == 2)
		{
			for (int i = 0; i < 60; i++) ringOf(p, W * chance(i, 103), 210 * chance(i, 104), .8f + 1.1f * chance(i, 105), faded(0xffffffff, .4f + .6f * chance(i, 106)), 0, 0);
			ringOf(p, 540, 92, 34, 0xffffe9b0, 0, 0); ringOf(p, 554, 84, 30, 0xff4d3d88, 0, 0);
			for (int i = 0; i < 9; i++) cloud(20 + i * 78, 296 + 16 * chance(i, 107), 1.5f, mix(0xffe6b9e8, 0xffffffff, .3f * chance(i, 108)));
		}
		// little flags over it all
		for (int s = 0; s < 2; s++) for (int i = 0; i < 9; i++)
		{
			const float f = (i + .5f) / 9, x = s * 320 + f * 320, y = 118 + (part == 1 ? 6 : 0) + 34 * 4 * f * (1 - f) * .7f;
			if (!i) b.move(s * 320.f, 118).bend(s * 320 + 160.f, 118 + 50, s * 320 + 320.f, 118).stroke(2.5f, 0xffffffff);
			b.move(x - 9, y).line(x + 9, y).line(x, y + 19).fill(FEAST[(i + s * 2) % 6]);
		}
		// who looks on, behind a fence
		int seat = 0;
		for (int i = 0; i < ANIMALS; i++)
		{
			if (std::any_of(with.begin(), with.end(), [&](const Member& m) { return m.animal == i; })) continue;
			beast(q, i, 44 + seat * 78.f + 12 * (chance(i, 109) - .5f), 326 - 7 * chance(i, 110), 48);
			seat++;
		}
		const uint32_t rail = part == 2 ? 0xffb58ad6 : part ? 0xff8f6448 : 0xffb9804a;
		p.box(-10, 338, W + 20, 10, 4, rail); p.box(-10, 356, W + 20, 10, 4, rail);
		for (int i = 0; i < 9; i++) p.box(14 + i * 76.f, 328, 12, 48, 4, mix(rail, 0xff1b1350, .12f));
		static const uint32_t FLOOR[][2] = { { 0xff7ecb74, 0xff5bb060 }, { 0xffe2c493, 0xffcba873 }, { 0xfff3dcf6, 0xffd3b2e2 } };
		for (int y = (int)(372 * k); y < q.h; y++) std::fill_n(&q.px[(size_t)y * q.w], q.w, mix(FLOOR[part][0], FLOOR[part][1], (y / k - 372) / 108));
		for (int i = 0; i < 26; i++) p.box(W * chance(i, 111), 382 + 92 * chance(i, 112), 12 + 16 * chance(i, 113), 4, 2, faded(FLOOR[part][1], .8f));
	}
	std::copy(place.px.begin(), place.px.end(), c.px.begin());
}

// the giant as he stands now
Stand Knights::stand() const
{
	Stand s;
	s.x = 492; s.y = GROUND; s.size = 276;
	const float breath = (float)std::sin(clock * 2.1), t = (float)this->t();
	s.squash = .025f * breath;
	s.blink = std::fmod(clock + 1.3, 3.7) < .13;
	const int number = at == Lineup ? spot : play.number;
	if (at == Lineup) { s.lean = .02f * breath; return s; }
	s.grumpy = clamp01(play.mood / (float)knight::moodOf(number));
	if (at == Over)
	{
		if (!play.won()) { s.tool = .5f + .5f * (float)std::sin(clock * 4); s.lean = .03f * (float)std::sin(clock * 4); return s; }
		s.sits = s.laughs = true;
		s.clap = .5f + .5f * (float)std::sin(clock * 12);
		s.squash = .04f * (float)std::fabs(std::sin(clock * 6));
		return s;
	}
	// the lid goes to its place
	const knight::Turn now = play.now(), was = play.turn ? knight::turnOf(number, play.turn - 1) : knight::Turn{ knight::None, knight::None, 0 };
	const float move = gentle((float)(clock - turnAt - .1) / .4f);
	const float from = was.guard == knight::None ? 0 : 1, to = now.guard == knight::None ? 0 : 1;
	s.lid = from + (to - from) * move;
	const float toY = to > 0 ? giantPlace(now.guard) : giantPlace(was.guard), fromY = from > 0 ? giantPlace(was.guard) : toY;
	s.lidY = fromY + (toY - fromY) * move;
	if (at == Striking && !beats.empty() && beats[0].q >= 0)
	{
		const float h = t - (float)std::max(beats[0].when, beats[0].ring.at - .12);
		if (dealt > 0 && h > 0)
		{
			s.ouch = h < .45f && !play.won(); s.laughs = h >= .45f || play.won();
			s.squash = .26f * std::exp(-5 * h) * std::cos(h * 22); s.lean = .16f * std::exp(-4 * h) * (pick == knight::Shield ? 1.6f : 1);
		}
		else if (h > 0) s.lean = .05f * std::exp(-4 * h) * std::sin(h * 30);
	}
	if (at == Dodging)
	{
		const float free = gentle(t / .3f);
		switch (now.attack)
		{
		case knight::Yawn: s.yawns = t < 1.3f; s.lean = -.06f * std::sin(t * 2.4f); break;
		case knight::Snack: s.eats = play.dealt < knight::Fight::HARD || t < .9f; if (s.eats) s.squash += .05f * (float)std::fabs(std::sin(clock * 9)); else s.ouch = t < 1.7f; s.lid *= 1 - free; break;
		case knight::Stomp:
		{
			const float u = (t - (float)beats[0].ring.at + .55f) / .55f, h = t - (float)beats[0].ring.at;
			if (u < 0) s.squash = .22f * clamp01(1 + u * 1.6f);
			else if (u < 1) { s.hop = 88 * std::sin(PI * u); s.squash = -.1f; }
			else s.squash = .34f * std::exp(-6 * h) * std::cos(h * 16);
			break;
		}
		case knight::Slam: case knight::Trick:
		{
			const knight::Ring& r = beats[0].ring;
			const float u = (float)closed(r, t), h = t - (float)r.at;
			if (h > 0) s.tool = -1 * (1 - gentle((h - .35f) / .4f)); else if (h > -.13f) s.tool = 1 + 2 * h / -.13f - 2; else s.tool = gentle(u * 1.7f);
			if (h > -.13f && h <= 0) s.tool = 1 - 2 * (h + .13f) / .13f;
			s.lean = h > 0 ? -.12f * std::exp(-5 * h) : .1f * gentle(u);
			if (r.rest > 0 && u > .53f && u < .56f) s.lean += .03f * std::sin(t * 26);		// (he holds it up there and shakes)
			break;
		}
		case knight::Drum:
		{
			float near = 9;
			for (const Beat& b : beats) near = std::min(near, std::fabs(t - (float)b.ring.at));
			s.tool = -1 + 1.5f * gentle(near / .3f) * (t < beats.back().ring.at ? 1 : 1 - gentle((t - (float)beats.back().ring.at) / .5f) * .33f);
			break;
		}
		}
	}
	return s;
}

void Knights::team(Canvas& c)
{
	static const float X[] = { 258, 186, 116, 48 }, Y[] = { GROUND + 8, GROUND - 6, GROUND + 10, GROUND - 4 };
	static const float REACH[] = { 352, 366, 344, 338 };
	Pen p(c);
	std::vector<buddies::Dancer> all;
	const float t = (float)this->t(), now = (float)std::fmod(clock, 600.);
	const bool party = at == Over && play.won();
	int first = -1;					// (drawn last: who is in front)
	struct Flat { int who; float x, y, turn; bool cheers; };
	std::vector<Flat> flat;
	for (int i = 0; i < TEAM; i++)
	{
		float x = X[i], y = Y[i], lift = 0;
		buddies::Move m;
		m.time = now + i;
		m.holds = buddies::Move::Sword | buddies::Move::Shield;
		m.pose = { buddies::Hand::Chest, buddies::Hand::Ahead };
		m.yaw = .95f; m.blade = .45f + .07f * std::sin(now * 2.2f + i * 1.3f); m.bob = 2 * std::sin(now * 2.2f + i);
		m.blink = std::fmod(now + i * .9f, 4.1f) < .13f;
		const bool goes = at == Striking && (pick == i || pick == knight::Together);
		if (at == Choosing && play.rest[i]) { m.pose = { buddies::Hand::Down, buddies::Hand::Down }; m.blade = 1.9f; m.squat = .35f; m.mood = buddies::Mood::Sleepy; }
		if (at == Choosing && (pick == i || pick == knight::Together)) { m.pose.right = buddies::Hand::Top; m.blade = -.15f + .2f * std::sin(now * 5); lift = 5 * std::fabs(std::sin(now * 5)); m.yaw = .7f; }
		if (goes && !beats.empty())
		{
			const Beat& b = beats[0];
			const float u = (t - (float)b.ring.from) / (float)(b.ring.at - b.ring.from), way = gentle((u - .12f) / .62f), hitAt = b.q >= 0 ? (float)std::max(b.when, b.ring.at - .12) : 1e9f, h = t - hitAt;
			const float back = gentle((t - (float)b.ring.at - .42f) / .5f), far = way * (1 - back);
			x += (REACH[i] - x) * far; y += (GROUND + 14 + (i & 1 ? -8 : 0) - y) * far;
			m.stride = way > .02f && way < .98f ? std::sin(t * 17) : back > .02f && back < .98f ? std::sin(t * 14) : 0;
			if (back > .5f && back < .98f) m.yaw = -.9f;
			const float swung = h < 0 ? 0 : clamp01(h / .11f);
			const int target = pick == knight::Together ? (i == 1 ? knight::Head : i == 2 ? knight::Legs : knight::Belly) : play.target(i);
			m.was = { m.pose.left, buddies::Hand::Top }; m.pose = m.was;
			m.blade = -.8f;
			if (h >= 0) { m.pose.right = buddies::Hand::Ahead; m.go = swung; m.blade = -.8f + 2.5f * swung; if (h > .5f) { m.blade = .5f; } }
			const float rise = i == knight::Leap ? 1 : i == knight::Strike && target == knight::Head ? .7f : 0;
			if (rise > 0) lift = 176 * rise * gentle((u - .5f) / .42f) * (h > .12f || b.q < 0 ? 1 - gentle((t - (float)b.ring.at - .12f) / .35f) : 1);
			if (i == knight::Spin && far > .1f && (h < .35f)) { m.pose = m.was = { buddies::Hand::Out, buddies::Hand::Out }; m.go = 1; m.blade = PI / 2; m.yaw = .95f + std::fmod(t * 15.f, 2 * PI); m.squat = .35f; m.stride = 0; }
			if (i == knight::Shield && far > .1f) { m.pose = m.was = { buddies::Hand::Ahead, buddies::Hand::Side }; m.go = 1; m.blade = .4f; m.yaw = 1.15f; if (h >= 0 && h < .3f) x += 14 * std::sin(PI * h / .3f); m.nod = .15f; }
			m.mood = b.q == knight::Miss && h > .1f ? buddies::Mood::Wow : h > .2f ? buddies::Mood::Happy : buddies::Mood::Own;
			first = pick == knight::Together ? 0 : i;
		}
		if (at == Dodging)
		{
			const bool jump = play.now().attack == knight::Stomp || play.now().attack == knight::Drum;
			if (i == knight::Shield && play.covered) { x += (322 - x) * gentle(t / .35f); y = GROUND + 12; m.pose.left = buddies::Hand::Ahead; m.yaw = 1.1f; m.squat = .2f; first = i; }
			for (const Beat& b : beats)
			{
				if (b.q < 0) continue;
				const float h = t - (float)b.when - i * .02f;
				if (h < 0) continue;
				if (b.q == knight::Miss && !play.covered && h < (play.lost() ? 9 : .8f)) { m.mood = buddies::Mood::Dizzy; m.squat = .8f * (play.lost() ? 1 : 1 - gentle((h - .5f) / .3f)); m.pose = { buddies::Hand::Down, buddies::Hand::Down }; m.blade = 2.f; x -= 16 * std::exp(-4 * h); m.sway = -.12f * std::exp(-3 * h); continue; }
				if (b.q == knight::Miss) continue;
				if (jump && h < .5f) { lift = 46 * std::sin(PI * h / .5f); m.pose = { buddies::Hand::Out, buddies::Hand::Up }; m.blade = 0; m.mood = buddies::Mood::Happy; }
				else if (!jump && h < .55f) { m.pose.left = buddies::Hand::High; m.squat = .5f * (1 - gentle((h - .35f) / .2f)); m.mood = buddies::Mood::Happy; }
			}
		}
		if (party)
		{
			float dx = X[i];
			const int holds = m.holds;
			m = buddies::partyMove(deck, i, -1, "", std::max(0., t * 104. / 60), dx);
			x = std::max(48.f, dx); m.mood = i & 1 ? buddies::Mood::Happy : buddies::Mood::Laugh; m.time = now + i; m.holds = holds & buddies::Move::Sword; m.blade = .1f;
		}
		else if (at == Over) { m.squat = .9f; m.pose = { buddies::Hand::Clap, buddies::Hand::Clap }; m.holds = 0; m.go = 1; m.mood = i & 1 ? buddies::Mood::Dizzy : buddies::Mood::Shy; m.yaw = .5f; }
		const float small = 1 - std::min(.45f, lift / 260);
		p.box(x - 30 * small, y - 6 * small, 60 * small, 12 * small, 6 * small, 0x40150f30);
		const Member* w = member(i);
		if ((w && w->animal >= 0) || (!w && !have)) flat.push_back({ i, x, y - lift, m.blade + (i == knight::Spin && goes ? m.yaw : 0), party || m.mood == buddies::Mood::Happy });
		else all.push_back({ w ? &w->who : &mine, x, y - lift, TALL, m });
	}
	// who goes is in front of the others
	const buddies::Buddy* front = first < 0 ? nullptr : first ? &with[(size_t)first - 1].who : &mine;
	std::stable_sort(all.begin(), all.end(), [&](const buddies::Dancer& a, const buddies::Dancer& b) { return (a.who == front) < (b.who == front); });
	std::stable_sort(flat.begin(), flat.end(), [&](const Flat& a, const Flat& b) { return (a.who == first) < (b.who == first); });
	const auto flats = [&]
	{
		for (const Flat& f : flat)
		{
			const Member* w = member(f.who);
			const uint32_t color = FEAST[(f.who * 2 + 1) % 6];
			if (w) creature(c, w->animal, f.x, f.y, 124, 0, f.cheers);
			else star(c, f.x, f.y - 46, 42, .1f * std::sin(now * 2), GOLD);
			sword(c, f.x + 36, f.y - (f.cheers ? 62 : 24), 62, f.turn, color);
			if (!party) shield(c, f.x - 22, f.y - 34, 20, color);
		}
	};
	const bool flatFront = std::any_of(flat.begin(), flat.end(), [&](const Flat& f) { return f.who == first; });
	if (!flatFront) flats();
	if (!all.empty()) buddies::drawBuddies(c, all, 1, false);
	if (flatFront) flats();
	// the shield that is up shines over all of them
	if (at == Dodging && play.covered)
	{
		const float k = c.w / W;
		buddies::Brush b(c);
		b.place(0, 0, k, k);
		const float a = .5f + .2f * std::sin(now * 6);
		b.move(352, GROUND + 14).curve(392, 300, 330, 214, 190, 206).stroke(9, faded(0xff6fb6ff, a * .5f));
		b.move(352, GROUND + 14).curve(392, 300, 330, 214, 190, 206).stroke(3.5f, faded(0xffffffff, a));
	}
}

// The rings that close: small ones on the upper screen where it happens, large ones on the lower screen
void Knights::drawRings(Canvas& c, bool large)
{
	Pen p(c);
	const float t = (float)this->t(), r = large ? beats.size() > 1 ? 44 : 60 : 26, wide = large ? 1.25f : 2.1f;
	for (size_t i = 0; i < beats.size(); i++)
	{
		const Beat& b = beats[i];
		if (t < b.ring.from) continue;
		float x, y;
		if (large) { x = W / 2 + ((float)i - (beats.size() - 1) / 2.f) * 190; y = 200; }
		else if (at == Striking)
		{
			const int target = pick == knight::Together ? knight::Belly : play.target(pick);
			// (after the hit the ticklish place may be another: it stays where it was)
			x = 470; y = GROUND + giantPlace(target) * 276;
		}
		else { x = 156 + ((float)i - (beats.size() - 1) / 2.f) * 84; y = 214; }
		if (b.q >= 0)
		{
			const float h = t - (float)b.when, a = 1 - gentle((h - .25f) / .4f);
			const uint32_t color = b.q == knight::Perfect ? GOLD : b.q == knight::Good ? 0xff3ecf8e : OUCH;
			if (h < 0 || a <= 0) continue;
			ringOf(p, x, y, r * (1 + .5f * gentle(h / .4f)), faded(color, .35f * a), large ? 7 : 4, faded(color, a));
			if (b.q != knight::Miss) burst(c, x, y, h * 1.4f, b.q == knight::Perfect ? 14 : 8, r * 2.1f, b.q == knight::Perfect ? 0 : color);
			continue;
		}
		const float u = (float)closed(b.ring, t), off = std::fabs(t - (float)b.ring.at);
		const bool now = off < good();
		const float seen = clamp01((t - (float)b.ring.from) / .12f), big = r * (1 + wide * std::max(0.f, 1 - u));
		ringOf(p, x, y, r + (large ? 7 : 4), faded(0xffffffff, .55f * seen), 0, 0);
		ringOf(p, x, y, r, now ? RED : faded(0xffd4506a, seen), large ? 6 : 3.5f, faded(0xffffffff, seen));
		art->text(c, art->heavy, "A", x, y - r * .62f, r * .95f, 0xffffffff, 1);
		ringOf(p, x, y, big, 0, large ? 8 : 4.5f, faded(now ? GOLD : large ? ACCENT : 0xffffffff, seen));
	}
}

void Knights::drawTop(Canvas& c, const Status& s)
{
	paints = 2;
	if (with.empty()) prepare(spot);
	arena(c);
	Pen p(c);
	const float t = (float)this->t();
	const int number = at == Lineup ? spot : play.number;
	const Giant g = giantOf(number);
	Stand st = stand();
	const bool known = at != Lineup || openGiant(spot);
	if (at == Lineup) { const float in = spring(clamp01((float)(clock - turnAt) / .7f)); st.x += 60 * (1 - in); }
	drawGiant(c, g, st);
	const float k = c.w / W;
	// the ticklish place
	if ((at == Choosing || (at == Striking && !beats.empty() && beats[0].q < 0)) && play.now().itch != knight::None)
	{
		const float y = GROUND + giantPlace(play.now().itch) * 276, x = 512, f = (float)std::fmod(clock, 1.2) / 1.2f;
		ringOf(p, x, y, 13 + 15 * f, 0, 3, faded(GOLD, 1 - f));
		star(c, x, y, 17 + 2.5f * (float)std::sin(clock * 7), .25f * (float)std::sin(clock * 5), 0xffffffff);
		star(c, x, y, 13 + 2 * (float)std::sin(clock * 7), .25f * (float)std::sin(clock * 5), GOLD);
	}
	// dust when something big comes down
	if (at == Dodging) for (const Beat& b : beats)
	{
		const float h = t - (float)b.ring.at, x = play.now().attack == knight::Stomp ? 492 : 360;
		if (h > 0 && h < .7f) for (int i = 0; i < 10; i++) { const float a = (i / 9.f - .5f) * 2, f = 1 - std::exp(-5 * h); ringOf(p, x + a * 150 * f, GROUND + 4 - 26 * f * (1 - std::fabs(a)) * chance(i, 114), 13 * (1 - h / .7f) + 2, faded(0xfffff6e0, .8f * (1 - h / .7f)), 0, 0); }
	}
	team(c);
	if (at == Striking && !beats.empty() && beats[0].q >= 0 && dealt > 0)
	{
		const float h = t - (float)std::max(beats[0].when, beats[0].ring.at - .12), y = 176 - 40 * gentle(h / .8f), size = 46 * spring(clamp01(h / .3f));
		burst(c, 452, 260, h * 1.3f, 12, 120);
		if (h > 0 && size > 4) { art->text(c, art->heavy, "-" + std::to_string(dealt), 596 + 3, y + 3, size, faded(0xff1b1350, .5f), 1); art->text(c, art->heavy, "-" + std::to_string(dealt), 596, y, size, 0xffffffff, 1); }
	}
	if (at == Striking || at == Dodging) drawRings(c, false);

	const bool dark = number >= 2 * PART;
	if (dark) { const Pale night; art->status(c, s); } else art->status(c, s);
	if (at == Lineup)
	{
		p.box(W / 2 - 140, 46, 280, 38, 19, CARD, 2, EDGE);
		art->text(c, art->heavy, known ? "Wooden Knights" : "Not yet!", W / 2, 51, 22, INK, 1);
	}
	else if (at != Over)
	{
		// the team's hearts, his name and how grumpy he is
		p.box(16, 46, 190, 40, 20, CARD, 2, EDGE);
		hearts(c, 40, 67, 30);
		p.box(372, 46, 252, 52, 22, CARD, 2, EDGE);
		art->text(c, art->heavy, g.name, 388, 49, 18, INK);
		art->text(c, art->heavy, std::to_string(play.mood), 610, 49, 18, INK, 2);
		const float w = 222 * clamp01(play.mood / (float)knight::moodOf(number));
		p.box(388, 75, 222, 13, 6.5f, TRACK);
		if (w > 1) p.box(388, 75, std::max(13.f, w), 13, 6.5f, play.mood * 3 < knight::moodOf(number) ? GOLD : OUCH);
	}
	if (at == Over)
	{
		const bool won = play.won(), land = play.number % PART == PART - 1;
		if (won) { confetti(c, t, land ? 4 : 2.5f, land ? 90 : 50); for (int i = 0; i < 4; i++) burst(c, 80 + 480 * chance(i, 40), 120 + 110 * chance(i, 41), t - .3f - i * .4f, 14, 110); }
		const std::string line = won ? land ? play.number == GIANTS - 1 ? "Knights of all giants!" : std::string(PARTS[number / PART]) + ": champions!" : g.name + " is happy again!" : g.name + " is still grumpy";
		const float wide = art->width(art->heavy, line, (int)(27 * k + .5f)) / k + 60, y = -60 + 106 * spring(t / 1.1f);
		p.box((W - wide) / 2, y, wide, 54, 27, CARD, 4, won ? GOLD : ACCENT);
		art->text(c, art->heavy, line, W / 2, y + 9, 27, INK, 1);
	}
	if (!word.empty() && clock - wordAt < 1.1)
	{
		const float h = (float)(clock - wordAt), size = 26 * spring(clamp01(h / .35f));
		const float wide = art->width(art->heavy, word, (int)(26 * k + .5f)) / k + 44, x = at == Striking ? 236 : 190, left = std::max(12.f, std::min(W - 12 - wide, x - wide / 2)), y = 112;
		if (size > 10) { p.box(left, y, wide, 48, 24, 0xffffffff, 4, wordColor); art->text(c, art->heavy, word, left + wide / 2, y + 8, std::min(26.f, size), wordColor == GOLD ? 0xffc27f00 : wordColor, 1); }
	}
	if (const std::string line = s.notice.empty() ? message : s.notice; !line.empty()) art->news(c, line);
}

void Knights::drawLineup(Canvas& c)
{
	Pen p(c);
	art->text(c, art->heavy, openGiant(spot) ? giantOf(spot).name : "Who is this?", W / 2, 12, 24, INK, 1);
	p.box(16, 50, W - 32, 326, 26, CARD, 2, EDGE);
	for (int i = 0; i < GIANTS; i++)
	{
		const float x = 24 + i % PART * 74.f, y = 56 + i / PART * 106.f, mid = x + 37;
		const bool can = openGiant(i);
		if (i == spot) p.box(x + 1, y + 3, 72, 98, 18, PICK, 3.5f, ACCENT);
		if (can)
		{
			Giant g = giantOf(i);
			Stand st;
			st.x = mid; st.y = y + 72; st.size = 54; st.grumpy = 1; st.laughs = st.sits = stars[(size_t)i] > 0; st.clap = .5f;
			drawGiant(c, g, st);
		}
		else { ringOf(p, mid, y + 44, 23, SLOT, 3, TRACK); art->text(c, art->heavy, std::to_string(i + 1), mid, y + 30, 21, SUB, 1); }
		if (stars[(size_t)i]) for (int s = 0; s < 3; s++) star(c, mid + (s - 1) * 18, y + 87, 8, 0, s < stars[(size_t)i] ? GOLD : TRACK);
	}
	const bool on = begun() && play.number == spot;
	button(*art, c, THREE[0].x, THREE[0].w, "A", openGiant(spot) ? RED : TRACK, on ? "Go on" : "Fight");
	int all = 0;
	for (int s : stars) all += s;
	art->text(c, art->bold, std::to_string(all) + " of " + std::to_string(3 * GIANTS) + " stars", W / 2, BUTTON_Y + 24, 19, SUB, 1);
	button(*art, c, THREE[2].x, THREE[2].w, "B", AMBER, "Back");
}

void Knights::drawChoice(Canvas& c)
{
	Pen p(c);
	const knight::Turn now = play.now();
	art->text(c, art->heavy, "Who goes?", 24, 10, 23, INK);
	art->text(c, art->bold, std::string(PARTS[play.number / PART]) + ", giant " + std::to_string(play.number + 1), W - 24, 14, 18, SUB, 2);
	// what he will do, what he covers, where he is ticklish
	const bool bad = knight::hurtOf(now.attack) > 1 || now.attack == knight::Drum;
	p.box(16, 44, W - 32, 70, 22, CARD, 2, bad ? OUCH : EDGE);
	art->text(c, art->heavy, ATTACK[now.attack].name, 34, 51, 20, bad ? OUCH : INK);
	art->text(c, art->bold, play.turn >= knight::LATE && !beats.size() && knight::hurtOf(now.attack) ? "He is really cross: one heart more!" : ATTACK[now.attack].how, 34, 80, 16, SUB);
	if (now.guard != knight::None) { ringOf(p, 444, 63, 10, 0xffaab6c8, 3, 0xff5f6a80); art->text(c, art->bold, std::string("Lid: ") + PLACE[now.guard], 462, 52, 17, INK); }
	if (now.itch != knight::None) { star(c, 444, 92, 11, 0, GOLD); art->text(c, art->bold, std::string("Tickles: ") + PLACE[now.itch], 462, 80, 17, INK); }

	for (int i = 0; i < TEAM; i++)
	{
		const float x = FOUR[i].x, mid = x + FOUR[i].w / 2, y = CARD_Y;
		const bool here = pick == i || pick == knight::Together, can = play.can(i);
		p.box(x, y, FOUR[i].w, CARD_H, 24, here ? PICK : CARD, here ? 4 : 2, here ? ACCENT : EDGE);
		portrait(c, i, mid, y + 44, 70);
		art->text(c, art->heavy, SWING[i], mid, y + 90, 21, INK, 1);
		const int where = play.target(i), power = play.power(i, knight::Good);
		if (!can) { art->text(c, art->bold, "rests", mid, y + 118, 17, SUB, 1); p.box(x, y, FOUR[i].w, CARD_H, 24, faded(CARD, .55f)); continue; }
		art->text(c, art->bold, std::string("the ") + PLACE[where], mid, y + 117, 17, SUB, 1);
		const bool lid = where == now.guard, itch = where == now.itch;
		art->text(c, art->heavy, std::to_string(power), mid - (itch || lid ? 16 : 0), y + 138, 38, lid ? SUB : itch ? 0xffd98a00 : INK, 1);
		if (itch) star(c, mid + 20, y + 164, 13, 0, GOLD);
		if (lid) ringOf(p, mid + 20, y + 164, 11, 0xffaab6c8, 3, 0xff5f6a80);
		if (i == knight::Shield) art->text(c, art->bold, "guards all", mid, y + 180, 15, SUB, 1);
	}
	// the cheer
	const bool full = play.can(knight::Together);
	p.box(16, 334, W - 32, 50, 20, full ? pick == knight::Together ? PICK : 0xfffff0c8 : CARD, full ? 4 : 2, full ? pick == knight::Together ? ACCENT : GOLD : EDGE);
	art->text(c, art->heavy, full ? "All together!" : "Cheer", 34, 345, 20, full && pick != knight::Together ? 0xff5a3d00 : INK);
	for (int i = 0; i < knight::CHEER; i++) star(c, 236 + i * 50.f, 360, 14, 0, i < play.cheer ? GOLD : TRACK);
	button(*art, c, THREE[0].x, THREE[0].w, "A", play.can(pick) ? RED : TRACK, "Go!");
	button(*art, c, THREE[1].x, THREE[1].w, "X", full ? BLUE : TRACK, "All together");
	button(*art, c, THREE[2].x, THREE[2].w, "B", AMBER, "Back");
}

void Knights::drawPress(Canvas& c)
{
	Pen p(c);
	const int attack = play.now().attack;
	const std::string head = at == Striking ? pick == knight::Together ? "All together!" : pick ? std::string(SWING[pick]) + "!" : "Your turn!" : attack == knight::Yawn ? "He yawns.." : attack == knight::Snack ? "He eats a cake" : attack == knight::Stomp ? "He stomps: jump!" : attack == knight::Drum ? "He drums: jump three times!" : attack == knight::Trick ? "A trick: wait for it!" : "He slams: shields up!";
	art->text(c, art->heavy, head, W / 2, 14, 28, INK, 1);
	p.box(16, 58, W - 32, 312, 30, CARD, 2, EDGE);
	if (beats.empty()) { drawGiant(c, giantOf(play.number), [&] { Stand s = stand(); s.x = W / 2; s.y = 352; s.size = 240; return s; }()); }
	else drawRings(c, true);
	p.box(0, 380, W, 100, 0, 0);
	art->text(c, art->bold, beats.empty() ? "" : slower() ? "The rings are easier now. Press when they meet!" : "Press A or tap when the rings meet", W / 2, 341, 17, SUB, 1);
	p.box(16, BUTTON_Y, W - 32, BUTTON_H, 24, CARD, 2, EDGE);
	hearts(c, 50, BUTTON_Y + 38, 36);
	for (int i = 0; i < knight::CHEER; i++) star(c, 314 + i * 40.f, BUTTON_Y + 38, 14, 0, i < play.cheer ? GOLD : TRACK);
}

void Knights::drawOver(Canvas& c)
{
	Pen p(c);
	const float t = (float)(clock - since);
	const bool won = play.won();
	const int got = play.stars();
	p.box(16, 14, W - 32, 364, 28, CARD, 2, EDGE);
	for (int s = 0; s < 3; s++)
	{
		star(c, W / 2 + (s - 1) * 100.f, 82 - (s == 1 ? 10 : 0), 42, 0, TRACK);
		if (s < got) star(c, W / 2 + (s - 1) * 100.f, 82 - (s == 1 ? 10 : 0), 42 * spring(clamp01((t - .3f - s * .3f) / .7f)), 0, GOLD);
	}
	art->text(c, art->heavy, won ? got == 3 ? "What a team!" : "Well done!" : "You sat down. He bows to you!", W / 2, 142, 25, INK, 1);
	art->text(c, art->bold, won ? got == 3 ? "Hardly a scratch on your shields" : "Keep four hearts for three stars" : slower() ? "The rings will be easier now: try again!" : "He always does the same: learn his moves!", W / 2, 178, 18, SUB, 1);
	const struct { const char* what; int n; } LINE[] = { { "Turns", play.turn + 1 }, { "Hearts left", play.hearts }, { "Perfect!", perfects } };
	for (int i = 0; i < 3; i++)
	{
		p.box(44 + i * 188.f, 220, 176, 72, 18, SLOT);
		art->text(c, art->heavy, std::to_string(LINE[i].n), 132 + i * 188.f, 224, 32, INK, 1);
		art->text(c, art->bold, LINE[i].what, 132 + i * 188.f, 263, 16, SUB, 1);
	}
	for (int i = 0; i < TEAM; i++) portrait(c, i, W / 2 + (i - 1.5f) * 78, 334, 62);
	const bool on = won && play.number + 1 < GIANTS;
	button(*art, c, THREE[0].x, THREE[0].w, "A", RED, on ? "Next giant" : "Try again");
	if (on) button(*art, c, THREE[1].x, THREE[1].w, "X", BLUE, "Once more");
	button(*art, c, THREE[2].x, THREE[2].w, "B", AMBER, "All giants");
}

void Knights::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	drawTop(top, s);
	if (fresh && !(at == Over && clock - since < 2)) return;
	art->background(bottom, art->bottomBg);
	paints = 1;
	const int could = paints;
	switch (at)
	{
	case Lineup: drawLineup(bottom); break;
	case Choosing: drawChoice(bottom); break;
	case Striking: case Dodging: drawPress(bottom); break;
	case Over: drawOver(bottom); break;
	}
	fresh = paints == could;		// (a face was painted just now: maybe there are more to paint)
}

}
