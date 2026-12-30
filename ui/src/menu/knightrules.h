// The Wooden Knights, the rules alone: a team of four, oneself and three others, against one grumpy giant. Each turn one of
// the four goes, and how well they hit depends on pressing at the right moment, when a ring closes. Then the giant does what
// he showed before, and with the same ring the team gets out of the way.
//
// Nobody is hurt: wooden swords only drive his grumpiness away, and when it is all gone he sits down and claps. He guards one
// place with the lid of a pot, and some other place may be ticklish; both can be seen before one chooses. A giant always does
// the same things in the same order, so there is no luck in it and he can be learnt.
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace knight {

const int GIANTS = 24, PART = 8, TEAM = 4, HEARTS = 5, CHEER = 8;	// CHEER: when it is full all four go at once
enum Place { None = -1, Head, Belly, Legs, PLACES };
enum Swing { Strike, Leap, Spin, Shield, Together };			// what each of the team does; Strike is oneself
enum Attack { Yawn, Stomp, Slam, Drum, Trick, Snack, ATTACKS };
enum Quality { Miss, Good, Perfect };
const int LATE = 12;							// from this turn on he hits harder

struct Turn { int guard, itch, attack; };
// When a ring is there and when it closes, in seconds since the turn of whoever moves began. rest: for so long it stops half way
struct Ring { double from, at, rest; };

inline uint32_t dice(int a, int b, int c)
{
	uint32_t h = 2166136261u;
	for (const int v : { a, b, c }) { h = (h ^ (uint32_t)v) * 16777619u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; }
	return h;
}

inline int hardness(int number) { return std::max(0, std::min(GIANTS - 1, number)); }
inline int moodOf(int number) { const int n = hardness(number); return (n < 3 ? 15 + n * 2 : 20 + n * 8 / 5) + (n % PART == PART - 1 ? 6 : 0); }
// how long a ring takes, and how far off one may be
inline double ringTime(int number) { return 1.25 - .45 * hardness(number) / (GIANTS - 1); }
inline double goodFor(int number) { return .21 - .07 * hardness(number) / (GIANTS - 1); }
inline double perfectFor(int number) { return goodFor(number) * .42; }

inline Turn turnOf(int number, int turn)
{
	const int n = hardness(number);
	Turn t{ None, None, Stomp };
	// the first giants teach one thing after the other: hitting, the lid, the ticklish place, then all he can do
	if (n >= 1 && ((int)(dice(n, turn, 1) % 100) < 55 + n * 2 || (n == 1 && !turn))) t.guard = (int)(dice(n, turn, 2) % PLACES);
	if (n >= 2 && ((int)(dice(n, turn, 3) % 100) < 45 || (n == 2 && !turn))) { t.itch = (int)(dice(n, turn, 4) % PLACES); if (t.itch == t.guard) t.itch = (t.itch + 1) % PLACES; }
	std::vector<int> can = { Stomp, Stomp };
	if (n < 3) can.push_back(Yawn);
	if (n >= 3) { can.push_back(Slam); can.push_back(Slam); }
	if (n >= 5) { can.push_back(Snack); }
	if (n >= 7) { can.push_back(Drum); can.push_back(Drum); }
	if (n >= 10) { can.push_back(Trick); can.push_back(Trick); }
	if (n >= 14) can.erase(can.begin());
	t.attack = can[dice(n, turn, 5) % can.size()];
	const int fresh = n == 3 ? Slam : n == 5 ? Snack : n == 7 ? Drum : n == 10 ? Trick : -1;	// (what is new comes at once)
	if (turn == 0 && fresh >= 0) t.attack = fresh;
	if (turn && t.attack == Snack && turnOf(number, turn - 1).attack == Snack) t.attack = Stomp;	// (not two cakes in a row)
	return t;
}

inline int placeOf(int who) { return who == Leap ? Head : who == Spin ? Legs : who == Shield ? Belly : None; }	// None: wherever it is best
inline int hurtOf(int attack) { return attack == Slam || attack == Trick ? 2 : attack == Stomp || attack == Drum ? 1 : 0; }

struct Fight
{
	int number = 0, mood = 0, hearts = HEARTS, cheer = 0, turn = 0;
	int rest[TEAM] = { 0, 0, 0, 0 };		// 1: they went just now and sit this turn out
	bool covered = false;				// the shield is up
	int dealt = 0;					// in this turn

	Turn now() const { return turnOf(number, turn); }
	bool won() const { return mood <= 0; }
	bool lost() const { return hearts <= 0 && mood > 0; }
	bool can(int who) const { return who == Together ? cheer >= CHEER : who >= 0 && who < TEAM && !rest[who]; }
	int target(int who) const			// where they will hit
	{
		if (placeOf(who) != None) return placeOf(who);
		const Turn t = now();
		return t.itch != None ? t.itch : t.guard == Belly ? Head : Belly;
	}
	int power(int who, int q) const			// what it would do
	{
		static const int HIT[][3] = { { 1, 3, 4 }, { 2, 5, 7 }, { 2, 5, 7 }, { 1, 2, 3 }, { 8, 12, 15 } };
		const Turn t = now();
		const int hit = HIT[who][q];
		if (who == Together) return hit;
		if (target(who) == t.guard) return q == Perfect ? 1 : 0;
		// (oneself finds the ticklish place too, but it is no more than a good hit elsewhere)
		return target(who) == t.itch ? who == Strike ? hit + 1 : hit * 2 : hit;
	}
	int strike(int who, int q)
	{
		if (!can(who)) return 0;
		dealt = std::min(mood, power(who, q));
		mood -= dealt;
		for (int i = 0; i < TEAM; i++) rest[i] = 0;
		if (who == Together) cheer = 0; else { cheer = std::min(CHEER, cheer + q); if (who != Strike) rest[who] = 1; }
		covered = who == Shield;
		return dealt;
	}
	std::vector<Ring> rings() const			// of what he does now
	{
		const double r = ringTime(number);
		switch (now().attack)
		{
		case Stomp: return { { .5, .5 + r, 0 } };
		case Slam: return { { .5, .5 + r * .8, 0 } };
		case Drum: return { { .5, .5 + r, 0 }, { .5 + r * .62, .5 + r * 1.62, 0 }, { .5 + r * 1.24, .5 + r * 2.24, 0 } };
		case Trick: return { { .5, .5 + r * 1.55, r * .55 } };
		default: return {};
		}
	}
	// one of his rings; returns how many hearts it cost
	int guard(int q)
	{
		if (q != Miss) { cheer = std::min(CHEER, cheer + q); if (q == Perfect && mood > 1) mood--; return 0; }	// (he trips over himself)
		if (covered) return 0;
		const int h = std::min(hearts, hurtOf(now().attack) + (turn >= LATE ? 1 : 0));
		hearts -= h;
		return h;
	}
	static const int HARD = 5;			// so much in one turn, and his cake falls down
	int snack() { if (now().attack != Snack || dealt >= HARD) return 0; const int m = std::min(moodOf(number), mood + 4) - mood; mood += m; return m; }
	void next() { turn++; covered = false; dealt = 0; }
	int stars() const { return !won() ? 0 : hearts >= 4 ? 3 : hearts >= 2 ? 2 : 1; }
};

inline Fight begin(int number) { Fight f; f.number = hardness(number); f.mood = moodOf(number); return f; }

// what somebody clever would do: the most for this turn, a little for the shield before something hard, and the cake
inline int best(const Fight& f)
{
	if (f.can(Together) && (f.now().guard != None || f.mood <= 12)) return Together;
	int who = Strike, most = -1;
	for (int i = 0; i < TEAM; i++)
	{
		if (!f.can(i)) continue;
		int v = f.power(i, Good) * 2;
		if (i == Shield) v += hurtOf(f.now().attack) * (f.now().attack == Drum ? 3 : 2);
		if (f.now().attack == Snack && f.power(i, Good) >= Fight::HARD) v += 6;
		if (v > most) { most = v; who = i; }
	}
	return who;
}

}
