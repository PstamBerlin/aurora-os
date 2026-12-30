// Lamp Lighters, the rules alone: a row of lamps on the way to the lighthouse, each with a wish for a colour, and helpers
// who throw light. A light is red, yellow or blue, and it falls on one lamp or on several at once. What falls on a lamp
// stays and mixes: red and blue are purple. A night is made backwards, from lights that are thrown to the wishes they
// come to, with the very helpers one has: so it can always be solved, whoever they are.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace lamps {

enum Light { Red = 1, Yellow = 2, Blue = 4 };		// they add up: 3 orange, 5 purple, 6 green, 7 white
enum Reach { One, Next, Sides, Wide, REACHES };		// where it falls: there; there and the next; on both sides of it; all three
const int NIGHTS = 24, PART = 8, MOST = 10, HELPERS = 5;	// (three parts of eight nights)

struct Helper { int light = Red; int reach = One; };
struct Throw { int helper = 0, lamp = 0; };

inline std::vector<int> falls(int reach, int lamp, int lamps)
{
	std::vector<int> on;
	for (int d = -1; d <= 1; d++)
		if ((d == 0 ? reach != Sides : d == 1 ? reach != One : reach == Sides || reach == Wide) && lamp + d >= 0 && lamp + d < lamps) on.push_back(lamp + d);
	return on;
}

struct Night
{
	int number = 0;
	std::vector<Helper> crew;
	std::vector<int> wish;			// each lamp's colour; 0: an owl sleeps there, it is to stay dark
	std::vector<bool> fog;			// its wish is only seen once the lamp before it is right
	std::vector<int> sparks;		// how many lights each helper has
	std::vector<Throw> answer;		// one way to do it; so many lights are three stars
	std::vector<Throw> thrown;		// by the player

	int size() const { return (int)wish.size(); }
	int left(int helper) const { int n = sparks[(size_t)helper]; for (const Throw& t : thrown) n -= t.helper == helper; return n; }
	std::vector<int> now(size_t without = 0) const { return shine(std::vector<Throw>(thrown.begin(), thrown.end() - (long)std::min(without, thrown.size()))); }
	std::vector<int> shine(const std::vector<Throw>& all) const
	{
		std::vector<int> on(wish.size(), 0);
		for (const Throw& t : all) for (int i : falls(crew[(size_t)t.helper].reach, t.lamp, size())) on[(size_t)i] |= crew[(size_t)t.helper].light;
		return on;
	}
	bool seen(int lamp, const std::vector<int>& on) const { return !fog[(size_t)lamp] || on[(size_t)lamp - 1] == wish[(size_t)lamp - 1]; }
	bool done() const { return now() == wish; }
	bool put(int helper, int lamp)
	{
		if (helper < 0 || helper >= (int)crew.size() || lamp < 0 || lamp >= size() || left(helper) < 1 || done()) return false;
		thrown.push_back({ helper, lamp });
		return true;
	}
	int stars() const { const int over = (int)thrown.size() - (int)answer.size(); return over <= 0 ? 3 : over <= 1 ? 2 : 1; }
};

class Chance
{
public:
	explicit Chance(uint32_t seed) : s(seed * 2654435769u + 1) {}
	int operator()(int n) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return n < 2 ? 0 : (int)(s >> 8) % n; }
private:
	uint32_t s;
};

// The crew has to have all three colours in it (menu/lamps.cpp sees to that)
inline Night makeNight(int number, std::vector<Helper> crew)
{
	static const int LAMPS[NIGHTS] = { 4, 4, 5, 5, 6, 6, 7, 7, 6, 7, 7, 8, 8, 8, 9, 9, 8, 8, 9, 9, 10, 10, 10, 10 };
	static const int LIGHTS[NIGHTS] = { 4, 5, 4, 5, 5, 6, 6, 7, 5, 6, 6, 7, 7, 8, 8, 9, 6, 7, 7, 8, 8, 9, 9, 10 };
	static const int OWLS[NIGHTS] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 1, 2, 2, 0, 1, 1, 0, 1, 2, 1, 2 };
	static const int FOG[NIGHTS] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 3, 3, 3, 3, 4, 4 };
	number = std::max(0, std::min(NIGHTS - 1, number));
	const int n = LAMPS[number], owls = OWLS[number];
	Night w;
	w.number = number;
	uint32_t seed = (uint32_t)number * 7919 + 17;
	for (Helper& h : crew)
	{
		if (number < 2) h.reach = One;			// (the first two nights every light falls on one lamp)
		seed = seed * 31 + (uint32_t)(h.light * 8 + h.reach);
	}
	w.crew = crew;
	w.wish.assign((size_t)n, 0);
	w.fog.assign((size_t)n, false);
	Chance dice(seed);
	int most = LIGHTS[number];
	for (int tries = 1; ; tries++)
	{
		if (tries % 600 == 0) most++;			// (a crew whose lights all fall wide apart needs more of them)
		std::vector<Throw> all;
		std::vector<int> on((size_t)n, 0);
		// every light has to change something, or it could be left out
		for (int k = 0; k < most * 6 && (int)all.size() < most; k++)
		{
			const Throw t = { dice((int)crew.size()), dice(n) };
			const std::vector<int> at = falls(crew[(size_t)t.helper].reach, t.lamp, n);
			const int light = crew[(size_t)t.helper].light;
			int news = 0;
			for (int i : at) news += !(on[(size_t)i] & light);
			if (!news || (crew[(size_t)t.helper].reach != One && at.size() < 2)) continue;
			if (number == 0 && on[(size_t)t.lamp]) continue;	// (and the first night nothing is mixed)
			for (int i : at) on[(size_t)i] |= light;
			all.push_back(t);
		}
		const int dark = (int)std::count(on.begin(), on.end(), 0), white = (int)std::count(on.begin(), on.end(), 7);
		std::vector<bool> used(8);
		for (int c : on) used[(size_t)c] = true;
		if (dark != owls || (int)all.size() < most || white > 1 + number / 6 || std::count(used.begin() + 1, used.end(), true) < 3) { if (tries < 6000) continue; if (dark) continue; }
		w.wish = on;
		w.answer = all;
		break;
	}
	for (int k = 0, left = FOG[number]; k < 200 && left; k++)
	{
		const int i = 1 + dice(n - 1);
		if (w.fog[(size_t)i] || (i > 1 && w.fog[(size_t)i - 1])) continue;	// (never two of them side by side)
		w.fog[(size_t)i] = true; left--;
	}
	w.sparks.assign(crew.size(), 0);
	for (const Throw& t : w.answer) w.sparks[(size_t)t.helper]++;
	for (int& s : w.sparks) s = std::max(1, s);
	if (number > 1) w.sparks[(size_t)dice((int)crew.size())]++;		// one that may lead astray
	return w;
}

}
