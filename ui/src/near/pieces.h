// The pieces of a picture that visitors bring, one at a time. Kept on its own (no meet.h), so that the menu can show
// the page without the rest of the meeting code.
#pragma once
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

}
