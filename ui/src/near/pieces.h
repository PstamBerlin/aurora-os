// The pieces of a picture that visitors bring, one at a time. Kept on its own (no meet.h), so that the menu can show
// the page without the rest of the meeting code.
#pragma once
#include <algorithm>
#include <cstdio>
#include <string>

namespace meet {

// Nothing: not a piece we know, or the picture is whole. Swapped: the third double became a missing one
enum class Got { Nothing, New, Double, Swapped };

class Pieces
{
public:
	static const int ALL = 16, SWAP = 3;

	// which: the piece that is new, -1 if none. luck picks among the missing ones: the (luck % missing)-th, counted from 0
	Got give(int piece, unsigned luck, int& which)
	{
		which = -1;
		if (!known(piece) || whole()) return Got::Nothing;
		if (!has(piece))
		{
			add(piece);
			which = piece;
			if (whole()) dbl = 0;
			return Got::New;
		}
		if (dbl < SWAP - 1)
		{
			dbl++;
			return Got::Double;
		}
		// the third double is spent with the two before it: one missing piece comes instead
		const int n = count();
		int want = (int)(luck % (unsigned)(ALL - n)), seen = 0;
		for (int i = 0; i < ALL; i++)
			if (!has(i) && seen++ == want)
			{
				add(i);
				which = i;
				break;
			}
		dbl = 0;
		return Got::Swapped;
	}

	bool has(int piece) const { return known(piece) && (mask >> piece & 1); }
	int count() const
	{
		int n = 0;
		for (unsigned m = mask; m; m &= m - 1) n++;
		return n;
	}
	int doubles() const { return dbl; }
	bool whole() const { return mask == (1u << ALL) - 1; }

	// "pieces 1a2b 2\n": the mask as 4 hex digits, small letters, then the doubles
	std::string save() const
	{
		char line[32];
		std::snprintf(line, sizeof line, "pieces %04x %d\n", mask, dbl);
		return line;
	}

	// anything broken: as if there were none. Other lines before or after are ignored; the first right one counts
	void load(const std::string& all)	// (what stands in the file, not its name)
	{
		mask = 0;
		dbl = 0;
		for (size_t at = 0; at < all.size();)
		{
			const size_t end = all.find('\n', at), stop = end == std::string::npos ? all.size() : end;
			if (line(all.substr(at, stop - at))) return;
			at = end == std::string::npos ? all.size() : end + 1;
		}
	}

private:
	unsigned mask = 0;	// bit i: piece i is here
	int dbl = 0;		// doubles so far, 0 to 2

	static bool known(int piece) { return piece >= 0 && piece < ALL; }
	void add(int piece) { mask |= 1u << piece; }

	// "pieces ", 4 hex digits of 0-9a-f, a space, one digit, then the end of the line. (A '\r' before it is allowed.)
	bool line(const std::string& l)
	{
		if (l.compare(0, 7, "pieces ") != 0 || l.size() < 13) return false;	// (the line is 13 signs long)
		unsigned m = 0;
		for (int i = 7; i < 11; i++)
		{
			const char c = l[i];
			const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
			if (v < 0) return false;
			m = m << 4 | (unsigned)v;
		}
		if (l[11] != ' ' || l[12] < '0' || l[12] > '9') return false;
		if (l.size() > 13 && !(l.size() == 14 && l[13] == '\r')) return false;	// (the end of the line, or a '\r' before it)
		mask = m;
		dbl = l[12] - '0';
		if (dbl > SWAP - 1 || whole()) dbl = 0;
		return true;
	}
};

// All the pictures there are, each with its own pieces and doubles. In the file the first one keeps its line from when
// it was the only one, each of the others has "picture 2 1a2b 0" once there is a piece of it (counted from 0).
struct Album
{
	static const int ALL = 5;
	Pieces of[ALL];

	int count() const
	{
		int n = 0;
		for (const Pieces& p : of) n += p.count();
		return n;
	}

	// at: the picture it went to. One that is whole already, or that only a later Starlight knows, gives its piece to the
	// next one that still misses some: nobody comes for nothing before all are whole.
	Got give(int picture, int piece, unsigned luck, int& at, int& which)
	{
		at = picture >= 0 && picture < ALL ? picture : 0;
		for (int i = 0; i < ALL - 1 && of[at].whole(); i++) at = (at + 1) % ALL;
		return of[at].give(piece, luck, which);
	}

	// the one to look at first: begun and not whole yet, else the first
	int first() const
	{
		for (int i = 0; i < ALL; i++) if (of[i].count() && !of[i].whole()) return i;
		return 0;
	}

	std::string save() const
	{
		std::string out = of[0].save();
		for (int i = 1; i < ALL; i++) if (of[i].count()) out += "picture " + std::to_string(i) + of[i].save().substr(6);
		return out;
	}

	void load(const std::string& all)
	{
		for (Pieces& p : of) p = Pieces();
		of[0].load(all);
		for (size_t at = 0; at < all.size();)
		{
			const size_t end = std::min(all.find('\n', at), all.size());
			const std::string l = all.substr(at, end - at);
			if (l.size() > 10 && l.compare(0, 8, "picture ") == 0 && l[8] > '0' && l[8] < '0' + ALL && l[9] == ' ') of[l[8] - '0'].load("pieces" + l.substr(9));
			at = end + 1;
		}
	}
};

}
