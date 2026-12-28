// Aurora Buddies' file: what 3DS games read, written and read back. buddy-test
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "../src/buddies/buddy.h"
using namespace buddies;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

int main()
{
	// the check number's published test value
	CHECK(crc16((const uint8_t*)"123456789", 9) == 0x31c3);

	// The 3DS core's own built-in one (hle/applets/mii_selector.cpp), as the bytes its structure makes
	const uint8_t known[RECORD] = { 3, 0, 0x10, 0x30, 0xd2,0x85,0xb6,0xb3,0x00,0xc8,0x85,0x0a, 0x98,0x39,0x1e,0xe4, 0x40,0xf4,0x07,0xb7,0x37,0x10, 0,0,
		0x00,0xa6, 'C',0,'i',0,'t',0,'r',0,'a',0,0,0,0,0,0,0,0,0,0,0, 0x40,0x40, 0,0, 0x21,1, 2,0x44,0x68,0x02+0 };
	Buddy b;
	CHECK(unpack(known, b));
	CHECK(b.name == "Citra" && b.id == 0x98391ee4 && b.hair == 0x21 && b.hairColor == 1 && b.height == 64 && b.width == 64);
	CHECK(b.eye == 2 && b.eyeColor == 0 && b.eyeSize == 2);

	// every value, back as it was
	Dice r(77);
	for (int n = 0; n < 3000; n++)
	{
		Buddy a;
		a.id = 0x90000000u + n; a.girl = r(2); a.month = r(13); a.day = r(32);
		a.name = n % 3 ? "Jörg" : "Ünï €漢字abc"; a.author = "Me";
		randomFace(a, r);
		a.eyeY = r(19); a.browY = 3 + r(16); a.moleY = r(31); a.glassY = r(21); a.mustacheY = r(17); a.wrinkles = r(12); a.eyeTurn = r(8); a.browTurn = r(12);
		for (int k = 0; k < 6; k++) a.mac[k] = (uint8_t)r(256);
		limit(a);
		uint8_t p[RECORD], q[RECORD];
		pack(a, n % 100, p);
		Buddy c;
		if (!unpack(p, c)) { CHECK(!"read back"); break; }
		pack(c, n % 100, q);
		CHECK(!memcmp(p, q, RECORD));
		CHECK(c.name == a.name && c.eyeY == a.eyeY && c.browY == a.browY && c.moleY == a.moleY && c.glassY == a.glassY && c.beard == a.beard && c.mustacheY == a.mustacheY && c.day == a.day);
		if (fails) break;
	}
	CHECK(shorten("äöüß", 2) == "äö");

	// the file
	std::vector<uint8_t> d = emptyDb();
	CHECK(d.size() == 310560 && dbOk(d) && readDb(d).empty());
	d[0x20000] = 0xab;	// (something a game kept further on)
	std::vector<Buddy> all;
	for (int i = 0; i < 100; i++) { Buddy x; x.id = 0x90000001u + i; x.name = "B" + std::to_string(i); randomFace(x, r); all.push_back(x); }
	writeDb(d, all);
	CHECK(dbOk(d) && d.size() == DB_SIZE && d[0x20000] == 0xab);
	std::vector<Buddy> back = readDb(d);
	CHECK(back.size() == 100 && back[99].name == "B99" && back[0].favourite && back[7] == all[7]);
	d[100] ^= 1;
	CHECK(!dbOk(d));
	d.resize(500);
	CHECK(!dbOk(d) && readDb(d).empty());
	uint8_t none[RECORD] = {};
	CHECK(!unpack(none, b));

	// the orders name every part once
	for (int kinds : { FACES, HAIRS, EYES, BROWS, NOSES, MOUTHS })
	{
		std::vector<int> o = order(kinds);
		std::sort(o.begin(), o.end());
		CHECK((int)o.size() == kinds);
		for (int i = 0; i < (int)o.size(); i++) if (o[i] != i) { CHECK(!"every part once"); printf("  of %d: %d\n", kinds, i); break; }
	}
	puts(fails ? "buddies' file: FAILED" : "buddies' file: ok");
	return fails != 0;
}
