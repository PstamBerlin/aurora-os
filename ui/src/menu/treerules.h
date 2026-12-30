// The Big Treehouse, the rules alone: everybody who comes brings a room of its own shape, and all of them together have to
// fit on a branch, whose outline is seen. A branch is made backwards: the rooms this very crew brings are packed together
// first, and the outline is what they cover. So they always fit, whoever they are. Wishes (sun, the shade, next door to
// somebody) are taken from the way they were packed, so those can come true as well.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace tree {

struct Cell { int x, y; bool operator==(const Cell& o) const { return x == o.x && y == o.y; } bool operator<(const Cell& o) const { return y != o.y ? y < o.y : x < o.x; } };
using Shape = std::vector<Cell>;

const int BRANCHES = 24, PART = 8, SHAPES = 12, SIMPLE = 4, MOST = 9, WIDE = 9, HIGH = 6;	// (SIMPLE: the first of them are the easy ones)
enum Wish { None, Sun, Shade, Friend };			// nothing above it; on the lowest floor; next door to one of the others

inline const Shape& shapeOf(int i)
{
	static const Shape ALL[SHAPES] = { { { 0, 0 }, { 1, 0 } }, { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } }, { { 0, 0 }, { 0, 1 }, { 1, 1 } }, { { 0, 0 }, { 1, 0 }, { 2, 0 } },
		{ { 0, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } }, { { 2, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } }, { { 1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } }, { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 2, 1 } },
		{ { 1, 0 }, { 2, 0 }, { 0, 1 }, { 1, 1 } }, { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 }, { 0, 2 } }, { { 0, 0 }, { 2, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } }, { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 1, 2 }, { 2, 2 } } };
	return ALL[std::max(0, std::min(SHAPES - 1, i))];
}

// turned so many quarters to the right, its corner at 0,0 again
inline Shape turned(Shape s, int turns)
{
	for (int t = turns & 3; t > 0; t--) for (Cell& c : s) c = { -c.y, c.x };
	int x = 99, y = 99;
	for (const Cell& c : s) { x = std::min(x, c.x); y = std::min(y, c.y); }
	for (Cell& c : s) { c.x -= x; c.y -= y; }
	std::sort(s.begin(), s.end());
	return s;
}

struct Place { int turn = 0, x = 0, y = 0; };
struct Room { int shape = 0; int wish = None, with = -1; bool in = false; Place at, answer; };

class Chance
{
public:
	explicit Chance(uint32_t seed) : s(seed * 2654435769u + 1) {}
	int operator()(int n) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return n < 2 ? 0 : (int)((s >> 8) % (uint32_t)n); }
private:
	uint32_t s;
};

struct Branch
{
	int number = 0, w = 0, h = 0;
	std::vector<char> open;				// w * h: 1 where a room may be, 0 leaves
	std::vector<Room> rooms;

	bool free(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h && open[(size_t)(y * w + x)]; }
	Shape cells(int room, const Place& p) const { Shape s = turned(shapeOf(rooms[(size_t)room].shape), p.turn); for (Cell& c : s) { c.x += p.x; c.y += p.y; } return s; }
	int at(int x, int y) const			// whose room is there, -1: nobody's
	{
		for (size_t i = 0; i < rooms.size(); i++) if (rooms[i].in) for (const Cell& c : cells((int)i, rooms[i].at)) if (c.x == x && c.y == y) return (int)i;
		return -1;
	}
	bool fits(int room, const Place& p) const { for (const Cell& c : cells(room, p)) if (!free(c.x, c.y)) return false; return true; }
	// Put there; whoever is in the way steps out. false: it isn't all on the branch
	bool put(int room, const Place& p, std::vector<int>* out = nullptr)
	{
		if (room < 0 || room >= (int)rooms.size() || !fits(room, p)) return false;
		rooms[(size_t)room].in = false;
		for (const Cell& c : cells(room, p)) if (const int who = at(c.x, c.y); who >= 0) { rooms[(size_t)who].in = false; if (out) out->push_back(who); }
		rooms[(size_t)room].at = p;
		rooms[(size_t)room].at.turn &= 3;
		return rooms[(size_t)room].in = true;
	}
	bool beside(int a, int b) const
	{
		if (!rooms[(size_t)a].in || !rooms[(size_t)b].in) return false;
		for (const Cell& c : cells(a, rooms[(size_t)a].at)) for (const Cell& d : cells(b, rooms[(size_t)b].at)) if (std::abs(c.x - d.x) + std::abs(c.y - d.y) == 1) return true;
		return false;
	}
	bool granted(int room) const
	{
		const Room& r = rooms[(size_t)room];
		if (!r.in) return false;
		if (r.wish == Friend) return beside(room, r.with);
		if (r.wish == None) return true;
		for (const Cell& c : cells(room, r.at))
		{
			if (r.wish == Shade && c.y == h - 1) return true;
			if (r.wish != Sun) continue;
			bool sky = true;
			for (int y = 0; y < c.y; y++) sky = sky && !free(c.x, y);
			if (sky) return true;
		}
		return false;
	}
	int nests() const			// gaps with something over them: nobody may build there
	{
		int n = 0;
		for (int x = 0; x < w; x++) { bool under = false; for (int y = 0; y < h; y++) if (free(x, y)) under = true; else n += under; }
		return n;
	}
	int housed() const { int n = 0; for (const Room& r : rooms) n += r.in; return n; }
	bool full() const { return housed() == (int)rooms.size(); }
	bool done() const { if (!full()) return false; for (size_t i = 0; i < rooms.size(); i++) if (!granted((int)i)) return false; return true; }
	// one more room where it belongs (or the first that isn't); which one, -1: all of them are
	int help()
	{
		const auto right = [](const Room& r) { return r.in && r.at.x == r.answer.x && r.at.y == r.answer.y && r.at.turn == r.answer.turn; };
		for (size_t i = 0; i < rooms.size(); i++) if (!right(rooms[i])) { put((int)i, rooms[i].answer); return (int)i; }
		return -1;
	}
};

inline int roomsOn(int number)
{
	static const int ROOMS[BRANCHES] = { 3, 3, 4, 4, 5, 5, 6, 6, 5, 5, 6, 6, 7, 7, 7, 8, 6, 7, 7, 8, 8, 8, 9, 9 };
	return ROOMS[std::max(0, std::min(BRANCHES - 1, number))];
}
inline bool turns(int number) { return number >= 3; }		// (before that every room comes the right way round)

// crew: the shape each of them brings, as many as roomsOn() says
inline Branch makeBranch(int number, const std::vector<int>& crew)
{
	number = std::max(0, std::min(BRANCHES - 1, number));
	uint32_t seed = (uint32_t)number * 7919 + 31;
	for (int s : crew) seed = seed * 31 + (uint32_t)s;
	Chance dice(seed);
	Branch best;
	int worst = 1 << 20;
	const int W = WIDE, H = HIGH, want = number < 2 * PART ? 0 : 1;	// (want: so many nests)
	for (int tries = 0; tries < 60; tries++)
	{
		std::vector<int> grid((size_t)(W * H), -1);
		const auto busy = [&](int x, int y) { return x >= 0 && y >= 0 && x < W && y < H && grid[(size_t)(y * W + x)] >= 0; };
		std::vector<Place> where(crew.size());
		std::vector<int> order;
		for (size_t i = 0; i < crew.size(); i++) order.push_back((int)i);
		for (size_t i = order.size(); i > 1; i--) std::swap(order[i - 1], order[(size_t)dice((int)i)]);
		bool ok = true;
		const int least = 3 + (int)crew.size() / 3;		// (how high the pile may get before it is made wider)
		for (size_t k = 0; k < order.size() && ok; k++)
		{
			int top = -(1 << 20);
			Place spot;
			for (int t = 0; t < 4; t++)
			{
				const Shape s = turned(shapeOf(crew[(size_t)order[k]]), t);
				for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
				{
					int touch = 0; bool can = true, near = !k, floor = false;
					for (const Cell& c : s)
					{
						const int cx = x + c.x, cy = y + c.y;
						if (cx >= W || cy >= H || busy(cx, cy)) { can = false; break; }
						floor = floor || cy == H - 1;
						for (const Cell& d : { Cell{ 1, 0 }, Cell{ -1, 0 }, Cell{ 0, 1 }, Cell{ 0, -1 } }) if (busy(cx + d.x, cy + d.y)) { touch++; near = true; }
						if (cy == H - 1) touch++;
						if (cy < H - least) touch -= 3;
						// nothing under it: a room in the air, with a hole that nobody fills
						if (cy + 1 < H && !busy(cx, cy + 1) && std::find(s.begin(), s.end(), Cell{ c.x, c.y + 1 }) == s.end()) touch -= 3;
					}
					if (!can || !near || (!k && (!floor || std::abs(x - W / 2 + 1) > 1))) continue;
					const int worth = touch * 8 + dice(9);
					if (worth > top) { top = worth; spot = { t, x, y }; }
				}
			}
			if (top == -(1 << 20)) { ok = false; break; }
			where[(size_t)order[k]] = spot;
			for (const Cell& c : turned(shapeOf(crew[(size_t)order[k]]), spot.turn)) grid[(size_t)((spot.y + c.y) * W + spot.x + c.x)] = order[k];
		}
		if (!ok) continue;
		// a gap with something over it is a nest nobody may build on: how many there are
		int holes = 0, x0 = W, x1 = -1, y0 = H;
		for (int x = 0; x < W; x++)
		{
			bool under = false;
			for (int y = 0; y < H; y++) if (busy(x, y)) { under = true; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); } else if (under) holes++;
		}
		const int off = std::abs(holes - want);
		if (off >= worst) continue;
		worst = off;
		best = Branch();
		best.number = number; best.w = x1 - x0 + 1; best.h = H - y0;
		best.open.assign((size_t)(best.w * best.h), 0);
		for (int y = y0; y < H; y++) for (int x = x0; x <= x1; x++) best.open[(size_t)((y - y0) * best.w + x - x0)] = busy(x, y);
		for (size_t i = 0; i < crew.size(); i++) { Room r; r.shape = crew[i]; r.answer = { where[i].turn, where[i].x - x0, where[i].y - y0 }; best.rooms.push_back(r); }
		if (!off) break;
	}
	// wishes from the ninth branch on: what is true the way it was packed, but not for everybody
	static const int WISHES[BRANCHES] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 5, 5, 6 };
	Branch solved = best;
	for (Room& r : solved.rooms) { r.at = r.answer; r.in = true; }
	const int n = (int)best.rooms.size();
	for (int k = 0, left = WISHES[number]; k < 300 && left && n; k++)
	{
		Room& r = solved.rooms[(size_t)dice(n)];
		if (r.wish) continue;
		const int me = (int)(&r - &solved.rooms[0]);
		r.wish = 1 + dice(3); r.with = r.wish == Friend ? dice(n) : -1;
		if (r.with == me || (r.with >= 0 && solved.rooms[(size_t)r.with].with == me) || !solved.granted(me)) { r.wish = None; r.with = -1; continue; }
		left--;
	}
	for (int i = 0; i < n; i++)
	{
		Room& r = best.rooms[(size_t)i];
		r.wish = solved.rooms[(size_t)i].wish; r.with = solved.rooms[(size_t)i].with;
		r.at.turn = turns(number) ? dice(4) : r.answer.turn;	// (how it comes)
	}
	return best;
}

}
