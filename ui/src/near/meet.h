// Meetwork: Starfolks swapped in passing, by Bluetooth, with nobody connecting to anybody. What goes through the air, and
// who may wait at the Plaza's gate. No Bluetooth in here (that is meetair), and nothing of the menu.
//
// Strangers never get words to each other: a Starfolk travels without its name, its maker and its birthday, and all else is
// a number out of our own lists. What comes in may be anything anybody made up, so every value is brought back to one we
// know, and a visitor is written down as we read it, never as it came.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../buddies/buddy.h"

namespace meet {

const char* const GREETINGS[] = { "Hi there!", "Nice to meet you!", "Have a great day!", "I like your console!", "Let's dance!", "Good luck!",
	"See you again!", "What are you playing?", "Greetings from the Plaza!", "High five!", "You look great!", "Happy travels!",
	"Keep on playing!", "This is for you!", "I'm in a hurry!", "What a nice day!",
	// (new ones only at the end: a number means the same on every Starlight, and an older one says the first instead)
	"I came all this way!", "Beep boop!", "Is there cake?", "I like your hat!", "Watch my moves!", "You have a nice gate!",
	"I followed the stars!", "One more level!", "Do you like cats?", "I'm new here!", "Let's be a team!", "Smile!",
	"Did somebody say pizza?", "I practised this dance!", "Hello from my pocket!", "Never give up!", "My battery is full!",
	"I love this song!", "Guess my favourite game!", "Adventure time!", "I brought a present!", "Don't forget to save!",
	"You made my day!", "Until next time!" };
const int NGREETINGS = (int)(sizeof GREETINGS / sizeof *GREETINGS);
const int DANCES_SENT = 128, RARES_SENT = 16;		// what fits; the menu knows how many there are
const int PICTURES = 16, PIECES = 16;			// a present: one piece of a big picture

struct Visitor
{
	buddies::Buddy who;		// without name, maker and birthday
	int greeting = 0, dance = 0, rare = -1;	// rare: -1 none
	int picture = 0, piece = 0;
	int system = 0;			// their favourite game: the console it is for, 0: they don't say
	uint32_t game = 0;		// and a number made from its name; who has no such game sees nothing
};

// A game's number: its name without anything but letters and digits, so that two cards' file names agree
inline uint32_t gameNumber(const std::string& name)
{
	uint32_t h = 2166136261u;
	for (unsigned char c : name)
	{
		if (c == '(' || c == '[') break;	// "(Europe)" and the like
		if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
		if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c >= 128) h = (h ^ c) * 16777619u;
	}
	return h ? h : 1;
}

// 40 bytes: 26 of the face and body as they stand in a Starfolk's record, 9 of our own, 5 left for later (0)
const size_t BODY = 40, FACE_AT = 0x2e, FACE_N = 26;

inline std::string body(const Visitor& v)
{
	uint8_t r[buddies::RECORD], o[BODY] = {};
	buddies::Buddy b = v.who;
	b.name = b.author = "";
	b.share = 1;
	buddies::pack(b, 0, r);
	std::memcpy(o, r + FACE_AT, FACE_N);
	const auto in = [](int x, int many) { return (unsigned)(x < 0 || x >= many ? 0 : x); };
	o[26] = (uint8_t)(in(b.girl, 2) | in(b.shirt, buddies::SHIRTS) << 1 | in(b.outfit, buddies::OUTFITS) << 5);
	o[27] = (uint8_t)in(b.hat, buddies::HATS);
	o[28] = (uint8_t)(in(b.hatColor, buddies::SHIRTS) | in(v.rare + 1, RARES_SENT) << 4);
	o[29] = (uint8_t)in(v.dance, DANCES_SENT);
	o[30] = (uint8_t)in(v.greeting, NGREETINGS);
	o[31] = (uint8_t)(in(v.picture, PICTURES) << 4 | in(v.piece, PIECES));
	if (v.system > 0 && v.system < 256 && v.game)
	{
		o[32] = (uint8_t)v.system;
		// 16 bits: enough to find it among one card's games, too few to spell anything
		const unsigned g = (v.game ^ v.game >> 16) & 0xffff;
		o[33] = (uint8_t)(g >> 8); o[34] = (uint8_t)g;
	}
	return std::string((const char*)o, BODY);
}

// is this the game they meant? (the number that arrives is the short one)
inline bool sameGame(const Visitor& v, int system, uint32_t game) { return v.system && v.system == system && v.game == ((game ^ game >> 16) & 0xffff); }

// dances, rares: how many this Starlight knows; a newer one's become an ordinary dance
inline bool read(const std::string& s, Visitor& v, int dances, int rares)
{
	if (s.size() != BODY) return false;
	const uint8_t* o = (const uint8_t*)s.data();
	uint8_t r[buddies::RECORD] = {};
	r[0] = 3;
	std::memcpy(r + FACE_AT, o, FACE_N);
	const uint16_t c = buddies::crc16(o, FACE_N);
	r[12] = 0x90; r[13] = 'M'; r[14] = (uint8_t)(c >> 8); r[15] = (uint8_t)c;	// games want a number: made from the face, says nothing of its maker
	v = Visitor();
	if (!buddies::unpack(r, v.who)) return false;
	v.who.name = v.who.author = "";
	v.who.share = 1;
	const auto in = [](int x, int many) { return x < many ? x : 0; };
	v.who.girl = o[26] & 1;
	v.who.shirt = in(o[26] >> 1 & 15, buddies::SHIRTS);
	v.who.outfit = in(o[26] >> 5, buddies::OUTFITS);
	v.who.hat = in(o[27], buddies::HATS);
	v.who.hatColor = in(o[28] & 15, buddies::SHIRTS);
	v.rare = (o[28] >> 4) <= rares ? (o[28] >> 4) - 1 : -1;
	v.dance = in(o[29], dances);
	v.greeting = in(o[30], NGREETINGS);
	v.picture = o[31] >> 4;
	v.piece = o[31] & 15;
	v.system = o[32];
	v.game = v.system ? (uint32_t)(o[33] << 8 | o[34]) : 0;
	return true;
}

// On the air. An advertisement of the old kind holds 31 bytes, so a visitor goes in two, one after the other, each with the
// same three random bytes. The two go together only if the check number over both is right.
const size_t PIECE = 21, AD = 31;

inline std::string half(const std::string& body, const std::string& id, int i)
{
	std::string all = body;
	const uint16_t c = buddies::crc16((const uint8_t*)body.data(), body.size());
	all += (char)(c >> 8); all += (char)c;
	std::string o;
	o += (char)(9 + PIECE); o += (char)0xff; o += "\xff\xff" "SM";	// maker's own data; 0xffff: the number kept free for tests
	o += (char)(0x10 | i);
	return o + id + all.substr((size_t)i * PIECE, PIECE);
}

// one of ours among an advertisement's parts?
inline bool find(const std::string& ad, int& i, std::string& id, std::string& piece)
{
	for (size_t at = 0; at < ad.size();)
	{
		const size_t n = (unsigned char)ad[at];
		if (!n || at + 1 + n > ad.size()) return false;
		if (n == 9 + PIECE && !ad.compare(at + 1, 5, "\xff\xff\xff" "SM") && ((unsigned char)ad[at + 6] & 0xfe) == 0x10)
		{
			i = ad[at + 6] & 1;
			id = ad.substr(at + 7, 3);
			piece = ad.substr(at + 10, PIECE);
			return true;
		}
		at += 1 + n;
	}
	return false;
}

// Puts halves together. Somebody shouting made-up ids only pushes out other halves, never fills the memory
class Halves
{
public:
	static const size_t MOST = 32;
	bool add(const std::string& ad, long now, std::string& id, std::string& body)
	{
		int i;
		std::string piece;
		if (!find(ad, i, id, piece)) return false;
		all.erase(std::remove_if(all.begin(), all.end(), [&](const Open& o) { return now - o.at > 60 || o.at > now; }), all.end());
		auto it = std::find_if(all.begin(), all.end(), [&](const Open& o) { return o.id == id; });
		if (it == all.end())
		{
			if (all.size() >= MOST) all.erase(all.begin());		// the one that was quiet the longest
			all.push_back({ id, {}, now });
		}
		else { Open o = *it; all.erase(it); o.at = now; all.push_back(o); }
		Open& o = all.back();
		o.half[i] = piece;
		if (o.half[0].empty() || o.half[1].empty()) return false;
		const std::string both = o.half[0] + o.half[1];
		const uint16_t c = buddies::crc16((const uint8_t*)both.data(), BODY);
		if ((unsigned char)both[BODY] != c >> 8 || (unsigned char)both[BODY + 1] != (c & 255)) return false;	// the other half is from before they changed clothes
		body = both.substr(0, BODY);
		all.pop_back();
		return true;
	}
	size_t open() const { return all.size(); }
private:
	struct Open { std::string id, half[2]; long at; };
	std::vector<Open> all;		// the last heard is the last
};

// Who waits at the gate. Ten at most; the same person again after eight hours, told by the face: the id is another one
// every day. When somebody came is kept only as long as it is needed for that, and never shown.
class Gate
{
public:
	static const size_t MOST = 10;
	static const long AGAIN = 8 * 3600;
	bool come(const std::string& came, const std::string& own, long now)
	{
		Visitor v;
		if (!read(came, v, DANCES_SENT, RARES_SENT)) return false;
		const std::string body = meet::body(v);		// (bits nobody uses would make the same person look like another)
		if (face(body) == face(own) || waiting.size() >= MOST) return false;
		forget(now);
		for (const Seen& s : seen) if (s.face == face(body)) return false;
		for (const std::string& w : waiting) if (face(w) == face(body)) return false;
		waiting.push_back(body);
		if (seen.size() >= 500) seen.erase(seen.begin());
		seen.push_back({ face(body), now });
		return true;
	}
	bool welcome(std::string& body)		// the next one comes in
	{
		if (waiting.empty()) return false;
		body = waiting.front();
		waiting.erase(waiting.begin());
		return true;
	}
	size_t size() const { return waiting.size(); }
	std::string next() const { return waiting.empty() ? "" : waiting.front(); }	// who that will be
	const std::vector<std::string>& all() const { return waiting; }

	// the file: w <the 40 bytes>, s <the face's number> <when>
	std::string save() const
	{
		std::string o;
		for (const std::string& w : waiting)
		{
			o += "w ";
			for (unsigned char c : w) { o += "0123456789abcdef"[c >> 4]; o += "0123456789abcdef"[c & 15]; }
			o += '\n';
		}
		for (const Seen& s : seen) o += "s " + std::to_string(s.face) + " " + std::to_string(s.when) + "\n";
		return o;
	}
	void load(const std::string& file, long now)
	{
		waiting.clear(); seen.clear();
		for (size_t a = 0; a < file.size();)
		{
			const size_t e = std::min(file.find('\n', a), file.size());
			const std::string l = file.substr(a, e - a);
			a = e + 1;
			unsigned long long f; long t;
			if (!l.compare(0, 2, "w ") && l.size() == 2 + 2 * BODY && l.find_first_not_of("0123456789abcdef", 2) == std::string::npos && waiting.size() < MOST)
			{
				std::string w;
				for (size_t i = 2; i < l.size(); i += 2) w += (char)std::stoi(l.substr(i, 2), nullptr, 16);
				waiting.push_back(w);
			}
			else if (sscanf(l.c_str(), "s %llu %ld", &f, &t) == 2 && seen.size() < 500) seen.push_back({ (uint64_t)f, t });
		}
		forget(now);
	}
private:
	struct Seen { uint64_t face; long when; };
	std::vector<std::string> waiting;
	std::vector<Seen> seen;
	static uint64_t face(const std::string& b)
	{
		uint64_t h = 1469598103934665603ull;
		for (size_t i = 0; i < FACE_N && i < b.size(); i++) h = (h ^ (unsigned char)b[i]) * 1099511628211ull;
		return h;
	}
	// (a time that is still to come: the clock was put back, and nobody should stay away for years because of it)
	void forget(long now) { seen.erase(std::remove_if(seen.begin(), seen.end(), [&](const Seen& s) { return s.when > now || now - s.when >= AGAIN; }), seen.end()); }
};

}
