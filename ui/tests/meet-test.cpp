// Meetwork (src/near/meet.h): what goes through the air and who may wait at the gate. meet-test
#include <cstdio>
#include "../src/near/meet.h"
using namespace meet;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static Visitor someone(buddies::Dice& r)
{
	Visitor v;
	v.who.id = 0x91234567; v.who.name = "Secretname"; v.who.author = "Makername"; v.who.month = 7; v.who.day = 21;
	for (uint8_t& s : v.who.system) s = 0xa5;
	for (uint8_t& m : v.who.mac) m = 0xb6;
	v.who.girl = r(2);
	buddies::randomFace(v.who, r);
	v.who.hat = r(buddies::HATS); v.who.hatColor = r(buddies::SHIRTS); v.who.outfit = r(buddies::OUTFITS);
	v.greeting = r(NGREETINGS); v.dance = r(64); v.rare = r(14) - 1; v.picture = r(PICTURES); v.piece = r(PIECES);
	if (r(2)) { v.system = 1 + r(200); v.game = gameNumber("Game " + std::to_string(r(999))); }
	return v;
}

int main()
{
	buddies::Dice r(2912);
	Halves h;
	for (int n = 0; n < 3000; n++)
	{
		const Visitor v = someone(r);
		const std::string b = body(v), id = { (char)r(256), (char)r(256), (char)r(256) }, one = half(b, id, 0), two = half(b, id, 1);
		CHECK(b.size() == BODY && one.size() == AD && two.size() == AD);
		std::string who, got;
		CHECK(!h.add(n % 2 ? one : two, n, who, got) && h.add(n % 2 ? two : one, n, who, got) && who == id && got == b);
		Visitor w;
		CHECK(read(got, w, 64, 13));
		// all of the looks, the greeting, the dance and the present...
		CHECK(body(w).substr(0, 32) == b.substr(0, 32) && w.who.hat == v.who.hat && w.who.outfit == v.who.outfit && w.who.shirt == v.who.shirt && w.who.girl == v.who.girl);
		CHECK(w.who.hatColor == v.who.hatColor && w.who.hair == v.who.hair && w.greeting == v.greeting && w.dance == v.dance && w.rare == v.rare && w.picture == v.picture && w.piece == v.piece);
		CHECK(v.system ? sameGame(w, v.system, v.game) && !sameGame(w, v.system + 1, v.game) : !w.system && !w.game);
		// ...and nothing of who made it
		CHECK(w.who.name.empty() && w.who.author.empty() && !w.who.month && !w.who.day && w.who.id != v.who.id);
		for (uint8_t s : w.who.system) CHECK(!s);
	}
	{	// the same looks under another name, birthday and maker are the same bytes: none of it can be in there
		Visitor v = someone(r), w = v;
		w.who.name = "Other"; w.who.author = ""; w.who.month = 1; w.who.day = 2; w.who.id = 5; w.who.system[0] = 1; w.who.mac[5] = 9; w.who.favourite = true; w.who.copy = false; w.who.share = 0;
		CHECK(body(v) == body(w));
	}
	CHECK(gameNumber("Star Racer (Europe).nds") == gameNumber("star-racer [b1].nds") && gameNumber("Star Racer") != gameNumber("Star Race"));

	{	// halves that don't belong together, and changed clothes in between
		const std::string a = body(someone(r)), b = body(someone(r));
		std::string who, got;
		Halves t;
		CHECK(!t.add(half(a, "abc", 0), 1, who, got) && !t.add(half(b, "abc", 1), 1, who, got));
		CHECK(t.add(half(b, "abc", 0), 2, who, got) && got == b);
		CHECK(!t.add(half(a, "xyz", 0), 1, who, got) && !t.add(half(a, "xyz", 1), 90, who, got));	// too long ago
		for (int i = 0; i < 5000; i++) t.add(half(a, { (char)i, (char)(i >> 8), 'q' }, 0), 100, who, got);
		CHECK(t.open() <= Halves::MOST);
		CHECK(!t.add("\x02\x01\x06" + std::string("\x05\xff\xff\xff" "SM"), 100, who, got) && !t.add("", 100, who, got));
	}
	// anything at all may come
	for (int n = 0; n < 200000; n++)
	{
		std::string ad;
		if (n % 2) for (int i = r(40); i > 0; i--) ad += (char)r(256);
		else { ad = half(std::string(BODY, 'x'), "abc", n / 2 % 2); for (int k = r(4); k >= 0; k--) ad[(size_t)r((int)ad.size())] = (char)r(256); if (!r(3)) ad.resize((size_t)r(31)); }
		std::string who, got, any;
		h.add(ad, n / 50, who, got);
		for (size_t i = 0; i < BODY; i++) any += (char)r(256);
		Visitor v;
		CHECK(read(any, v, 64, 13));
		CHECK(v.greeting < NGREETINGS && v.dance < 64 && v.rare < 13 && v.rare >= -1 && v.who.hat < buddies::HATS && v.who.hair < buddies::HAIRS && v.who.name.empty());
		CHECK(v.who.eye < buddies::EYES && v.who.mouth < buddies::MOUTHS && v.who.shirt < buddies::SHIRTS && v.who.hatColor < buddies::SHIRTS);
	}
	Visitor none;
	CHECK(!read("", none, 64, 13) && !read(std::string(41, 0), none, 64, 13));

	{	// the gate
		CHECK(Gate::AGAIN == 28800 && Gate::MOST == 10);	// eight hours, ten people: what was agreed
		const long day = 1800000000;
		const std::string own = body(someone(r));
		std::vector<std::string> all;
		for (int i = 0; i < 12; i++) all.push_back(body(someone(r)));
		Gate g;
		CHECK(!g.come(own, own, day));
		CHECK(g.come(all[0], own, day) && !g.come(all[0], own, day + 5));
		std::string odd = all[0];
		odd[2] = (char)(odd[2] ^ 1); odd[13] = (char)(odd[13] ^ 0x80); odd[39] = 7;	// the same face with unused bits set
		CHECK(!g.come(odd, own, day + 6) && !g.come("", own, day) && !g.come("short", own, day));
		for (int i = 1; i < 10; i++) CHECK(g.come(all[(size_t)i], own, day + i));
		CHECK(g.size() == 10 && !g.come(all[10], own, day + 20));	// full
		std::string in;
		CHECK(g.welcome(in) && in == all[0] && g.size() == 9);
		CHECK(!g.come(all[0], own, day + Gate::AGAIN - 1));	// not yet eight hours
		CHECK(g.come(all[10], own, day + 30));			// who found it full wasn't written down
		CHECK(g.welcome(in) && in == all[1]);
		Gate k;							// switched off and on
		k.load(g.save(), day + 100);
		CHECK(k.size() == 9 && k.save() == g.save() && !k.come(all[0], own, day + 100));
		CHECK(k.come(all[0], own, day + Gate::AGAIN));
		CHECK(k.save().find("s ") != std::string::npos);
		Gate back;						// the clock was years ahead, and is right again
		back.load(g.save(), day - 9999999);
		CHECK(back.welcome(in) && back.come(all[0], own, day - 9999999));
		std::string junk = "w 12\nw " + std::string(80, 'g') + "\ns\ns x y\n\n\nw";
		for (int i = 0; i < 40; i++) junk += "\nw " + std::string(80, 'a');
		back.load(junk, day);
		CHECK(back.size() == Gate::MOST);
		while (back.welcome(in)) {}
		CHECK(back.size() == 0);
	}
	if (!fails) printf("Meetwork's messages and its gate: all right\n");
	return fails != 0;
}
