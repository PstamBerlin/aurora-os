// The Marble Race, the rules alone: a track of parts, one after the other, and marbles of four kinds that each love other
// parts. Some places on the track are empty, and one fills them out of a box so that one's own marble is the first to get
// down. What a part does depends on how fast somebody comes, so the order matters: a loop wants arrows before it.
//
// Nothing here is left to luck: the same track and the same marbles always end the same way. A race is made by trying many
// tracks and counting how many ways there are to fill them that win: many in the first races, few in the last ones. One of
// them is remembered, that is what X helps with.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace race {

const int RACES = 24, PART = 8, LANE = 4, KINDS = 4;		// LANE: so many parts in a row, then the track turns round
enum Kind { Glass, Rubber, Steel, Wood };
enum Piece { Empty = -1, Ramp, Arrows, Bumps, Loop, Ice, Hill, Jump, Mud, PIECES };
const double PACE = .65, GRID = .2, TURN = .7;				// (the speeds are in parts a beat; a start later for each one in front)

inline bool loves(int kind, int piece)
{
	static const int LOVE[KINDS][2] = { { Ice, Ramp }, { Bumps, Jump }, { Loop, Mud }, { Arrows, Hill } };
	return kind >= 0 && kind < KINDS && (LOVE[kind][0] == piece || LOVE[kind][1] == piece);
}

// How a marble goes over a part: from 0 to 1 of it, a stretch at a time; -1 to 0 is the bend before the first of a row
struct Stretch { int at; double t0, t1, u0, u1, v0, v1; bool slip; };	// slip: too slow, it rolls back or falls in
struct Run
{
	std::vector<Stretch> way;
	double end = 0;
	const Stretch* on(double t) const { for (const Stretch& s : way) if (t < s.t1) return &s; return nullptr; }
	// which part, and how far on it: 3.5 is the middle of the fourth
	double far(double t) const
	{
		const Stretch* s = on(t);
		return way.empty() || t <= way[0].t0 ? 0 : s ? s->at + std::max(0., where(*s, t)) : way.back().at + 1;
	}
	static double where(const Stretch& s, double t)
	{
		const double f = std::max(0., t - s.t0) / std::max(1e-9, s.t1 - s.t0), v = s.v0 + s.v1;
		return s.u0 + (s.u1 - s.u0) * (v > 0 ? (2 * s.v0 * f + (s.v1 - s.v0) * f * f) / v : f);
	}
	int slips() const { int n = 0; for (size_t i = 0; i < way.size(); i++) n += way[i].slip && (!i || !way[i - 1].slip); return n; }
};

inline double lengthOf(int piece) { return piece == Loop ? 1.9 : 1; }

// pushes: when somebody gave it a push, in seconds since the start
inline Run roll(const std::vector<int>& track, int kind, double start, const std::vector<double>& pushes = {})
{
	Run r;
	double t = start, v = 1.2;
	size_t next = 0;
	const auto go = [&](int at, double u0, double u1, double out, double length, bool slip)
	{
		out = std::max(.6, std::min(3.6, out));
		while (u0 < u1)
		{
			const double takes = (u1 - u0) * length / ((v + out) / 2) / PACE;
			while (next < pushes.size() && pushes[next] < t) next++;
			if (next < pushes.size() && pushes[next] < t + takes)
			{
				// pushed on the way: faster from there on
				const double f = (pushes[next] - t) / takes, u = u0 + (u1 - u0) * (2 * v * f + (out - v) * f * f) / (v + out), now = v + (out - v) * f;
				r.way.push_back({ at, t, pushes[next], u0, u, v, now, slip });
				t = pushes[next++]; u0 = u; v = std::min(4.8, now + 1.1); out = std::min(4.8, out + .8);
				continue;
			}
			r.way.push_back({ at, t, t + takes, u0, u1, v, out, slip });
			t += takes; v = out; u0 = u1;
		}
	};
	const auto wait = [&](int at, double u0, double u1, double takes) { r.way.push_back({ at, t, t + takes, u0, u1, 1, 1, true }); t += takes; };
	for (int i = 0; i < (int)track.size(); i++)
	{
		const int p = track[(size_t)i];
		const bool own = loves(kind, p);
		const double l = lengthOf(p);
		if (i && i % LANE == 0) go(i, -1, 0, v, TURN, false);
		switch (p)
		{
		case Arrows: go(i, 0, 1, v + (own ? 1.5 : .9), l, false); break;
		case Bumps: go(i, 0, 1, own ? v + .3 : v * .6, l, false); break;
		case Ice: go(i, 0, 1, own ? v + 1 : v + .1, l, false); break;
		case Hill: go(i, 0, 1, v * (own ? .9 : .6), l, false); break;
		case Mud: go(i, 0, 1, v * (own ? .95 : .5), l, false); break;
		case Loop:
			if (v >= (own ? 1.2 : 2.1)) { go(i, 0, 1, v * (own ? 1.05 : .85), l, false); break; }
			go(i, 0, .4, v * .6, l, true); wait(i, .4, .1, .7); v = 1.5; go(i, .1, 1, 1, l, false);
			break;
		case Jump:
			if (v >= (own ? 1.3 : 2.3)) { go(i, 0, 1, v + (own ? .3 : 0), l, false); break; }
			go(i, 0, .5, v, l, true); wait(i, .5, .5, 1.2); v = .8; go(i, .5, 1, .9, l, false);
			break;
		default: go(i, 0, 1, v + (own ? .6 : .35), l, false);
		}
	}
	r.end = t;
	return r;
}

// Only when it gets there: the same as roll() without a push, but quick, for the many tracks that are tried
inline double arrival(const std::vector<int>& track, int kind, double start)
{
	double t = 0, v = 1.2;
	const auto go = [&](double part, double out, double length) { out = std::max(.6, std::min(3.6, out)); t += part * length * 2 / (v + out); v = out; };
	const auto wait = [&](double takes) { t += takes * PACE; };
	for (int i = 0; i < (int)track.size(); i++)
	{
		const int p = track[(size_t)i];
		const bool own = loves(kind, p);
		if (i && i % LANE == 0) go(1, v, TURN);
		switch (p)
		{
		case Arrows: go(1, v + (own ? 1.5 : .9), 1); break;
		case Bumps: go(1, own ? v + .3 : v * .6, 1); break;
		case Ice: go(1, own ? v + 1 : v + .1, 1); break;
		case Hill: go(1, v * (own ? .9 : .6), 1); break;
		case Mud: go(1, v * (own ? .95 : .5), 1); break;
		case Loop:
			if (v >= (own ? 1.2 : 2.1)) go(1, v * (own ? 1.05 : .85), lengthOf(Loop));
			else { go(.4, v * .6, lengthOf(Loop)); wait(.7); v = 1.5; go(.9, 1, lengthOf(Loop)); }
			break;
		case Jump:
			if (v >= (own ? 1.3 : 2.3)) go(1, v + (own ? .3 : 0), 1);
			else { go(.5, v, 1); wait(1.2); v = .8; go(.5, .9, 1); }
			break;
		default: go(1, v + (own ? .6 : .35), 1);
		}
	}
	return start + t / PACE;
}

class Chance
{
public:
	explicit Chance(uint32_t seed) : s(seed * 2654435769u + 1) {}
	int operator()(int n) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return n < 2 ? 0 : (int)((s >> 8) % (uint32_t)n); }
private:
	uint32_t s;
};

struct Race
{
	int number = 0, mine = Glass;			// mine: what one's own marble is made of here
	std::vector<int> fixed;				// the parts that are there, Empty: a gap
	std::vector<int> box;				// all parts one was given, in order
	std::vector<int> rivals, grid;			// their kinds; grid: who stands where, -1 is oneself
	std::vector<int> answer, put;			// what is in each gap
	double wins = 0;				// how many of all ways win, 0 to 1

	std::vector<int> gaps() const { std::vector<int> g; for (size_t i = 0; i < fixed.size(); i++) if (fixed[i] == Empty) g.push_back((int)i); return g; }
	std::vector<int> track(const std::vector<int>& in) const { std::vector<int> t = fixed; size_t k = 0; for (int& p : t) if (p == Empty && k < in.size()) p = in[k++]; return t; }
	std::vector<int> track() const { return track(put); }
	bool ready() const { return std::find(put.begin(), put.end(), (int)Empty) == put.end(); }
	int left(int piece) const { return (int)(std::count(box.begin(), box.end(), piece) - std::count(put.begin(), put.end(), piece)); }
	double startOf(int who) const { for (size_t i = 0; i < grid.size(); i++) if (grid[i] == who) return (double)i * GRID; return 0; }
	bool set(int gap, int piece)			// Empty: taken out
	{
		if (gap < 0 || gap >= (int)put.size() || piece < Empty || piece >= PIECES) return false;
		if (piece == put[(size_t)gap]) return true;
		if (piece != Empty && left(piece) < 1) return false;
		put[(size_t)gap] = piece;
		return true;
	}
	// one gap filled as in the answer; what is missing for it is taken from another gap. Which, -1: all of them are right
	int help()
	{
		for (size_t i = 0; i < put.size(); i++)
		{
			if (put[i] == answer[i]) continue;
			const int want = answer[i];
			put[i] = Empty;
			if (left(want) < 1) for (size_t k = put.size(); k-- > 0;) if (put[k] == want && answer[k] != want) { put[k] = Empty; break; }
			put[i] = want;
			return (int)i;
		}
		return -1;
	}
	// by how many seconds one is first (below 0: one isn't)
	double lead(const std::vector<int>& in) const { return leadOn(track(in)); }
	double leadOn(const std::vector<int>& t) const
	{
		double best = 1e9;
		for (size_t i = 0; i < rivals.size(); i++) best = std::min(best, arrival(t, rivals[i], startOf((int)i)));
		return best - arrival(t, mine, startOf(-1));
	}
};

inline int gapsIn(int number)
{
	static const int GAPS[RACES] = { 1, 2, 2, 3, 3, 4, 4, 5, 4, 4, 5, 5, 6, 6, 6, 7, 6, 6, 7, 7, 7, 8, 8, 8 };
	return GAPS[std::max(0, std::min(RACES - 1, number))];
}
inline int rivalsIn(int number) { return number < 2 ? 2 : number < 5 ? 3 : number < 12 ? 4 : 5; }
inline int partsIn(int number) { return number < PART ? 2 * LANE : 3 * LANE; }
inline int piecesKnown(int number) { return number < 1 ? 3 : number < 3 ? 4 : number < 5 ? 5 : number < 7 ? 6 : number < 10 ? 7 : 8; }

// rivals: what the marbles of the others are made of, as many as rivalsIn() says
inline Race makeRace(int number, const std::vector<int>& rivals)
{
	number = std::max(0, std::min(RACES - 1, number));
	uint32_t seed = (uint32_t)number * 7919 + 77;
	for (int k : rivals) seed = seed * 31 + (uint32_t)k;
	Chance dice(seed);
	const int known = piecesKnown(number), gaps = gapsIn(number), extra = number < 2 ? 1 : number < 12 ? 2 : 3;
	const double want = .5 * std::pow(.86, number);		// (half of all ways in the first race, one in sixty in the last)
	Race best;
	double worst = 1e9;
	for (int tries = 0; tries < 900 && (tries < 70 ? tries < 12 || worst > .25 : worst > 50); tries++)
	{
		Race r;
		r.number = number; r.rivals = rivals;
		// one's own marble is another kind in each race, best one that few of the others are
		int few = 99;
		for (int k = 0, from = dice(KINDS); k < KINDS; k++) { const int kind = (from + k) % KINDS, n = (int)std::count(rivals.begin(), rivals.end(), kind) * 4 + dice(4); if (n < few && (number > 0 || kind != Steel)) { few = n; r.mine = kind; } }
		// who is the same kind starts behind: they would be as fast. (Where nothing else helps one stands in front of all)
		const bool front = tries >= 70;
		if (front) r.grid.push_back(-1);
		for (size_t i = 0; i < rivals.size(); i++) if (rivals[i] != r.mine) r.grid.push_back((int)i);
		if (!front) r.grid.push_back(-1);
		for (size_t i = 0; i < rivals.size(); i++) if (rivals[i] == r.mine) r.grid.push_back((int)i);
		for (int i = 0; i < partsIn(number); i++) r.fixed.push_back(dice(3) ? dice(known) : (int)Ramp);
		std::vector<int> places;
		for (int i = 0; i < partsIn(number); i++) places.push_back(i);
		for (size_t i = places.size(); i > 1; i--) std::swap(places[i - 1], places[(size_t)dice((int)i)]);
		for (int i = 0; i < gaps; i++) r.fixed[(size_t)places[(size_t)i]] = Empty;
		for (int i = 0; i < gaps + extra; i++) r.box.push_back(dice(known));
		if (std::count(r.box.begin(), r.box.end(), r.box[0]) == (long)r.box.size()) continue;	// (nothing to choose)
		std::sort(r.box.begin(), r.box.end());
		const int all = 200;
		int won = 0;
		double lead = -1e9;
		std::vector<int> in = r.box, t = r.fixed;
		const std::vector<int> free = r.gaps();
		std::vector<double> starts;
		for (size_t i = 0; i < rivals.size(); i++) starts.push_back(r.startOf((int)i));
		const double from = r.startOf(-1);
		for (int k = 0; k < all; k++)
		{
			for (size_t i = in.size(); i > 1; i--) std::swap(in[i - 1], in[(size_t)dice((int)i)]);
			for (size_t i = 0; i < free.size(); i++) t[(size_t)free[i]] = in[i];
			double l = 1e9;
			const double own = arrival(t, r.mine, from);
			for (int kind = 0; kind < KINDS; kind++)	// (all of a kind are as fast: the one in front counts)
			{
				double first = 1e9;
				for (size_t i = 0; i < rivals.size(); i++) if (rivals[i] == kind) first = std::min(first, starts[i]);
				if (first < 1e9) l = std::min(l, arrival(t, kind, first) - own);
			}
			if (l > .1) won++;
			if (l > lead) { lead = l; r.answer.assign(in.begin(), in.begin() + gaps); }
		}
		r.wins = (double)won / all;
		// (won by a hair can't be seen, and what nobody wins isn't a race)
		const double off = lead < .18 ? 100 - lead : std::fabs(std::log((r.wins + .002) / want));
		if (off >= worst) continue;
		worst = off;
		best = r;
	}
	best.put.assign(best.answer.size(), (int)Empty);
	return best;
}

}
