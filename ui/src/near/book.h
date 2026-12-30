// The guest book: who came through the gate until now, for the games on the Plaza and for the round numbers. It stays on
// this card and is never sent. A visitor stands in it as in meet.h: a face and numbers out of our own lists, no word of
// theirs, and no time or place of a meeting. The same face again is the same guest, in what they wear now.
#pragma once
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>
#include "meet.h"

namespace meet {

class Book
{
public:
	static const size_t MOST = 60;		// the ones that were not here for the longest go first
	static const int HIGHEST = 999999;
	struct Guest { std::string body; int visits = 1; };

	// how often they have been here now, 0: that is nobody
	int add(const std::string& came)
	{
		Visitor v;
		if (!read(came, v, DANCES_SENT, RARES_SENT)) return 0;
		Guest g;
		g.body = meet::body(v);
		for (size_t i = 0; i < all.size(); i++)
			if (!all[i].body.compare(0, FACE_N, g.body, 0, FACE_N)) { g.visits = std::min(HIGHEST, all[i].visits + 1); all.erase(all.begin() + (long)i); break; }
		all.insert(all.begin(), g);
		if (all.size() > MOST) all.pop_back();
		sum = std::min(HIGHEST, sum + 1);
		return g.visits;
	}
	int total() const { return sum; }
	const std::vector<Guest>& guests() const { return all; }	// the last one first

	// a number to celebrate: the first, 5, 10, 25, 50, 75, 100, and from then on every fifty
	static bool round(int n) { return n == 1 || n == 5 || n == 10 || n == 25 || n == 75 || (n > 0 && n % 50 == 0); }

	// the file: total <how many visits>, and for each guest: g <the 40 bytes> <their visits>
	std::string save() const
	{
		std::string o = "total " + std::to_string(sum) + "\n";
		for (const Guest& g : all)
		{
			o += "g ";
			for (unsigned char c : g.body) { o += "0123456789abcdef"[c >> 4]; o += "0123456789abcdef"[c & 15]; }
			o += " " + std::to_string(g.visits) + "\n";
		}
		return o;
	}
	// a line that is broken is left out, and so is a face that is there already
	void load(const std::string& file)
	{
		all.clear(); sum = 0;
		int seen = 0;
		for (size_t a = 0; a < file.size();)
		{
			const size_t e = std::min(file.find('\n', a), file.size());
			std::string l = file.substr(a, e - a);
			a = e + 1;
			if (!l.empty() && l.back() == '\r') l.pop_back();
			int n;
			if (!l.compare(0, 6, "total ") && number(l, 6, n)) { sum = n; continue; }
			if (l.compare(0, 2, "g ") || l.size() < 4 + 2 * BODY || l[2 + 2 * BODY] != ' ' || l.find_first_not_of("0123456789abcdef", 2) != 2 + 2 * BODY || !number(l, 3 + 2 * BODY, n) || !n || all.size() >= MOST) continue;
			std::string raw;
			for (size_t i = 2; i < 2 + 2 * BODY; i += 2) raw += (char)strtol(l.substr(i, 2).c_str(), nullptr, 16);
			Visitor v;
			if (!read(raw, v, DANCES_SENT, RARES_SENT)) continue;
			Guest g{ body(v), n };
			if (std::any_of(all.begin(), all.end(), [&](const Guest& o) { return !o.body.compare(0, FACE_N, g.body, 0, FACE_N); })) continue;
			seen = std::min(HIGHEST, seen + n);
			all.push_back(g);
		}
		sum = std::max(sum, seen);
	}

private:
	std::vector<Guest> all;
	int sum = 0;
	static bool number(const std::string& l, size_t at, int& n)
	{
		if (at >= l.size() || l.size() - at > 6 || l.find_first_not_of("0123456789", at) != std::string::npos) return false;
		n = atoi(l.c_str() + at);
		return true;
	}
};

}
