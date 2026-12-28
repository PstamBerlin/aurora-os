// Friends: what is sent and kept, as bytes. A drawing, the lines of a chat's file, and how frames follow each other on
// the wire. Nothing of the network is in here: every reader takes whatever bytes come and says no to what isn't right.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace near {

const int WIDE = 320, HIGH = 180, COLORS = 16;	// a drawing: twice as large it fills the bottom screen's upper part
const size_t FACE = 95;		// a Starfolk: its 92 bytes, then hat, the hat's colour and outfit
const size_t TEXT = 400, NAME = 40, FRAME = 65536;
const int KEPT = 200;		// notes in a chat; older ones go

inline std::string hex(const std::string& s)
{
	std::string out;
	for (unsigned char c : s) { out += "0123456789abcdef"[c >> 4]; out += "0123456789abcdef"[c & 15]; }
	return out;
}

inline bool unhex(const std::string& s, std::string& out)
{
	auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
	out.clear();
	if (s.size() % 2) return false;
	for (size_t i = 0; i < s.size(); i += 2)
	{
		const int a = digit(s[i]), b = digit(s[i + 1]);
		if (a < 0 || b < 0) return false;
		out += (char)(a << 4 | b);
	}
	return true;
}

inline bool isId(const std::string& s) { return s.size() == 16 && s.find_first_not_of("0123456789abcdef") == std::string::npos; }

// Words from another console: whole UTF-8 letters only, no control characters (a line's end stays in a message)
inline std::string clean(const std::string& s, size_t most, bool lines = false)
{
	std::string out;
	for (size_t i = 0; i < s.size();)
	{
		const unsigned char c = (unsigned char)s[i];
		const size_t n = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0;
		bool ok = n && i + n <= s.size() && out.size() + n <= most;
		for (size_t k = 1; ok && k < n; k++) ok = ((unsigned char)s[i + k] & 0xc0) == 0x80;
		if (out.size() + (n ? n : 1) > most) break;
		if (ok && (c >= 32 || (lines && c == '\n')) && c != 127) out.append(s, i, n);
		i += ok ? n : 1;
	}
	return out;
}

// A drawing: one byte a dot, 0 the paper. Packed: its mark, then runs (how many less one, and the colour).
struct Drawing
{
	std::vector<uint8_t> px = std::vector<uint8_t>((size_t)WIDE * HIGH, 0);
	bool empty() const { return std::all_of(px.begin(), px.end(), [](uint8_t v) { return !v; }); }
};

inline std::string pack(const Drawing& d)
{
	std::string out = "SLD1";
	for (size_t i = 0; i < d.px.size();)
	{
		size_t n = 1;
		while (n < 16 && i + n < d.px.size() && d.px[i + n] == d.px[i]) n++;
		out += (char)((n - 1) << 4 | (d.px[i] & 15));
		i += n;
	}
	return out;
}

inline bool unpack(const std::string& s, Drawing& d)
{
	if (s.compare(0, 4, "SLD1")) return false;
	size_t at = 0;
	for (size_t i = 4; i < s.size(); i++)
	{
		const size_t n = ((unsigned char)s[i] >> 4) + 1u;
		if (at + n > d.px.size()) return false;
		std::fill_n(d.px.begin() + (long)at, n, (uint8_t)(s[i] & 15));
		at += n;
	}
	return at == d.px.size();
}

// One note of a chat. In the file: when, > or <, its id, t or d, 1 once it got there (2: in the mailbox), and the text
// with \n and \t written out.
struct Note
{
	long when = 0;
	bool mine = false, drawn = false, there = false, posted = false;	// posted: waits in the mailbox
	std::string id, text;
};

inline std::string line(const Note& n)
{
	std::string t;
	for (char c : n.text) if (c == '\n') t += "\\n"; else if (c == '\\') t += "\\\\"; else t += c == '\t' ? ' ' : c;
	return std::to_string(n.when) + "\t" + (n.mine ? ">" : "<") + "\t" + n.id + "\t" + (n.drawn ? "d" : "t") + "\t" + (n.there ? "1" : n.posted ? "2" : "0") + "\t" + t + "\n";
}

inline std::vector<std::string> cells(const std::string& s, size_t most = 99)
{
	std::vector<std::string> out;
	for (size_t a = 0;;)
	{
		const size_t tab = out.size() + 1 < most ? s.find('\t', a) : std::string::npos;
		out.push_back(s.substr(a, tab - a));
		if (tab == std::string::npos) return out;
		a = tab + 1;
	}
}

inline bool parse(const std::string& s, Note& n)
{
	const std::vector<std::string> c = cells(s, 6);
	if (c.size() < 6 || !isId(c[2])) return false;
	n.when = atol(c[0].c_str()); n.mine = c[1] == ">"; n.id = c[2]; n.drawn = c[3] == "d"; n.there = c[4] == "1"; n.posted = c[4] == "2";
	n.text.clear();
	for (size_t i = 0; i < c[5].size(); i++)
		if (c[5][i] != '\\' || i + 1 == c[5].size()) n.text += c[5][i];
		else n.text += c[5][++i] == 'n' ? '\n' : c[5][i];
	return true;
}

// A frame: how long it is (four bytes, the kind counted), what kind, and the rest
inline std::string frame(char kind, const std::string& body)
{
	const uint32_t n = (uint32_t)body.size() + 1;
	std::string out;
	for (int s = 24; s >= 0; s -= 8) out += (char)(n >> s & 255);
	return out + kind + body;
}

// The next whole frame off the front of `in`. 1: there was one, 0: more has to come, -1: this is no frame of ours
inline int next(std::string& in, char& kind, std::string& body)
{
	if (in.size() < 4) return 0;
	uint32_t n = 0;
	for (int i = 0; i < 4; i++) n = n << 8 | (unsigned char)in[(size_t)i];
	if (!n || n > FRAME) return -1;
	if (in.size() < 4 + (size_t)n) return 0;
	kind = in[4];
	body = in.substr(5, n - 1);
	in.erase(0, 4 + (size_t)n);
	return 1;
}

}
