#include "buddy.h"
#include <algorithm>
#include <cstring>

namespace buddies {

namespace {

const size_t CHECK_AT = 0xc81e, NODES_AT = 0x2400, GUESTS_AT = 0xc820, GUESTS_CHECK_AT = 0xe4be;

void put16(uint8_t* p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
void put32(uint8_t* p, uint32_t v) { put16(p, v & 0xffff); put16(p + 2, v >> 16); }
unsigned get16(const uint8_t* p) { return p[0] | p[1] << 8; }
uint32_t get32(const uint8_t* p) { return get16(p) | (uint32_t)get16(p + 2) << 16; }
void check(uint8_t* at, const uint8_t* from, size_t n) { const uint16_t c = crc16(from, n); at[0] = (uint8_t)(c >> 8); at[1] = (uint8_t)c; }

void putName(uint8_t* p, const std::string& s)
{
	std::memset(p, 0, 20);
	int n = 0;
	for (size_t i = 0; i < s.size() && n < 10;)
	{
		const unsigned char c = (unsigned char)s[i++];
		const int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
		uint32_t v = more == 3 ? c & 7 : more == 2 ? c & 15 : more == 1 ? c & 31 : c & 127;
		for (int k = 0; k < more && i < s.size(); k++) v = v << 6 | ((unsigned char)s[i++] & 63);
		if (v > 0xffff) v = '?';	// (a 3DS name has no letters past the first 65,536)
		put16(p + 2 * n++, v);
	}
}

std::string getName(const uint8_t* p)
{
	std::string s;
	for (int i = 0; i < 10; i++)
	{
		const unsigned v = get16(p + 2 * i);
		if (!v) break;
		if (v < 0x80) s += (char)v;
		else if (v < 0x800) { s += (char)(0xc0 | v >> 6); s += (char)(0x80 | (v & 63)); }
		else { s += (char)(0xe0 | v >> 12); s += (char)(0x80 | (v >> 6 & 63)); s += (char)(0x80 | (v & 63)); }
	}
	return s;
}

void between(int& v, int lo, int hi) { v = std::max(lo, std::min(hi, v)); }

const std::vector<int> HAIR = {
	0x21,0x2f,0x28,0x25,0x20,0x6b,0x30,0x33,0x37,0x46,0x2c,0x42, 0x34,0x32,0x26,0x31,0x2b,0x1f,0x38,0x44,0x3e,0x73,0x4c,0x77,
	0x40,0x51,0x74,0x79,0x16,0x3a,0x3c,0x57,0x7d,0x75,0x49,0x4b, 0x2a,0x59,0x39,0x36,0x50,0x22,0x17,0x56,0x58,0x76,0x27,0x24,
	0x2d,0x43,0x3b,0x41,0x29,0x1e,0x0c,0x10,0x0a,0x52,0x80,0x81, 0x0e,0x5f,0x69,0x64,0x06,0x14,0x5d,0x66,0x1b,0x04,0x11,0x6e,
	0x7b,0x08,0x6a,0x48,0x03,0x15,0x00,0x62,0x3f,0x5a,0x0b,0x78, 0x05,0x4a,0x6c,0x5e,0x7c,0x19,0x63,0x45,0x23,0x0d,0x7a,0x71,
	0x35,0x18,0x55,0x53,0x47,0x83,0x60,0x65,0x1d,0x07,0x0f,0x70, 0x4f,0x01,0x6d,0x7f,0x5b,0x1a,0x3d,0x67,0x02,0x4d,0x12,0x5c,
	0x54,0x09,0x13,0x82,0x61,0x68,0x2e,0x4e,0x1c,0x72,0x7e,0x6f };
const std::vector<int> EYE = {
	0x02,0x04,0x00,0x08,0x27,0x11,0x01,0x1a,0x10,0x0f,0x1b,0x14, 0x21,0x0b,0x13,0x20,0x09,0x0c,0x17,0x22,0x15,0x19,0x28,0x23,
	0x05,0x29,0x0d,0x24,0x25,0x06,0x18,0x1e,0x1f,0x12,0x1c,0x2e, 0x07,0x2c,0x26,0x2a,0x2d,0x1d,0x03,0x2b,0x16,0x0a,0x0e,0x2f,
	0x30,0x31,0x32,0x35,0x3b,0x38,0x36,0x3a,0x39,0x37,0x33,0x34 };
const std::vector<int> BROW = { 6,0,12,1,9,19,7,21,8,17,5,4, 11,10,2,3,14,20,15,13,22,18,16,23 };
const std::vector<int> NOSE = { 1,10,2,3,6,0,5,4,8,9,7,11, 13,14,12,17,16,15 };
const std::vector<int> MOUTH = { 23,1,19,21,22,5,0,8,10,16,6,13, 7,9,2,17,3,4,15,11,20,18,14,12, 27,30,24,25,29,28,26,35,31,34,33,32 };
const std::vector<int> FACE = { 0,1,8,2,3,9,4,5,10,6,7,11 };

}

uint16_t crc16(const uint8_t* p, size_t n)
{
	unsigned c = 0;
	while (n--)
	{
		c ^= (unsigned)*p++ << 8;
		for (int i = 0; i < 8; i++) c = (c & 0x8000 ? c << 1 ^ 0x1021 : c << 1) & 0xffff;
	}
	return (uint16_t)c;
}

std::string shorten(const std::string& s, int letters)
{
	size_t i = 0;
	while (i < s.size() && letters-- > 0) { i++; while (i < s.size() && ((unsigned char)s[i] & 0xc0) == 0x80) i++; }
	return s.substr(0, i);
}

void limit(Buddy& b)
{
	b.name = shorten(b.name, 10);
	b.author = shorten(b.author, 10);
	if (b.name.empty()) b.name = "Buddy";	// (a buddy with no name isn't one to a game)
	between(b.girl, 0, 1); between(b.month, 0, 12); between(b.shirt, 0, SHIRTS - 1);
	static const int days[] = { 0, 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	if (b.month) between(b.day, 1, days[b.month]); else b.day = 0;
	between(b.height, 0, 127); between(b.width, 0, 127);
	between(b.face, 0, FACES - 1); between(b.skin, 0, SKINS - 1); between(b.wrinkles, 0, WRINKLES - 1); between(b.makeup, 0, MAKEUPS - 1);
	between(b.hair, 0, HAIRS - 1); between(b.hairColor, 0, HAIR_COLORS - 1); between(b.flip, 0, 1);
	between(b.eye, 0, EYES - 1); between(b.eyeColor, 0, EYE_COLORS - 1); between(b.eyeSize, 0, 7); between(b.eyeTall, 0, 6);
	between(b.eyeTurn, 0, 7); between(b.eyeApart, 0, 12); between(b.eyeY, 0, 18);
	between(b.brow, 0, BROWS - 1); between(b.browColor, 0, HAIR_COLORS - 1); between(b.browSize, 0, 8); between(b.browTall, 0, 6);
	between(b.browTurn, 0, 11); between(b.browApart, 0, 12); between(b.browY, 3, 18);
	between(b.nose, 0, NOSES - 1); between(b.noseSize, 0, 8); between(b.noseY, 0, 18);
	between(b.mouth, 0, MOUTHS - 1); between(b.mouthColor, 0, MOUTH_COLORS - 1); between(b.mouthSize, 0, 8); between(b.mouthTall, 0, 6); between(b.mouthY, 0, 18);
	between(b.mustache, 0, MUSTACHES - 1); between(b.beard, 0, BEARDS - 1); between(b.beardColor, 0, HAIR_COLORS - 1);
	between(b.mustacheSize, 0, 8); between(b.mustacheY, 0, 16);
	between(b.glasses, 0, GLASSES - 1); between(b.glassColor, 0, GLASS_COLORS - 1); between(b.glassSize, 0, 7); between(b.glassY, 0, 20);
	between(b.mole, 0, 1); between(b.moleSize, 0, 8); between(b.moleX, 0, 16); between(b.moleY, 0, 30);
	between(b.share, 0, 1);
}

void pack(const Buddy& from, int place, uint8_t o[RECORD])
{
	Buddy b = from;
	limit(b);
	std::memset(o, 0, RECORD);
	o[0] = 3;
	o[1] = (uint8_t)((b.options & 0x3e) | (b.copy ? 1 : 0));
	o[2] = (uint8_t)(place / 10 | place % 10 << 4);
	o[3] = b.origin;
	std::memcpy(o + 4, b.system, 8);
	for (int i = 0; i < 4; i++) o[12 + i] = (uint8_t)(b.id >> (24 - 8 * i));
	std::memcpy(o + 16, b.mac, 6);
	put16(o + 0x18, b.girl | b.month << 1 | b.day << 5 | b.shirt << 10 | (b.favourite ? 1 << 14 : 0));
	putName(o + 0x1a, b.name);
	o[0x2e] = (uint8_t)b.height;
	o[0x2f] = (uint8_t)b.width;
	o[0x30] = (uint8_t)((b.share ? 0 : 1) | b.face << 1 | b.skin << 5);
	o[0x31] = (uint8_t)(b.wrinkles | b.makeup << 4);
	o[0x32] = (uint8_t)b.hair;
	o[0x33] = (uint8_t)(b.hairColor | b.flip << 3);
	put32(o + 0x34, (uint32_t)(b.eye | b.eyeColor << 6 | b.eyeSize << 9 | b.eyeTall << 13 | b.eyeTurn << 16 | b.eyeApart << 21) | (uint32_t)b.eyeY << 25);
	put32(o + 0x38, (uint32_t)(b.brow | b.browColor << 5 | b.browSize << 8 | b.browTall << 12 | b.browTurn << 16 | b.browApart << 21) | (uint32_t)b.browY << 25);
	put16(o + 0x3c, b.nose | b.noseSize << 5 | b.noseY << 9);
	put16(o + 0x3e, b.mouth | b.mouthColor << 6 | b.mouthSize << 9 | b.mouthTall << 13);
	put16(o + 0x40, b.mouthY | b.mustache << 5);
	put16(o + 0x42, b.beard | b.beardColor << 3 | b.mustacheSize << 6 | b.mustacheY << 10);
	put16(o + 0x44, b.glasses | b.glassColor << 4 | b.glassSize << 7 | b.glassY << 11);
	put16(o + 0x46, b.mole | b.moleSize << 1 | b.moleX << 5 | b.moleY << 10);
	putName(o + 0x48, b.author);
}

bool unpack(const uint8_t i[RECORD], Buddy& b)
{
	b = Buddy();
	b.id = (uint32_t)i[12] << 24 | i[13] << 16 | i[14] << 8 | i[15];
	if (!b.id || i[0] != 3) return false;
	b.options = i[1] & 0x3e; b.copy = i[1] & 1;
	b.origin = i[3];
	std::memcpy(b.system, i + 4, 8);
	std::memcpy(b.mac, i + 16, 6);
	const unsigned a = get16(i + 0x18);
	b.girl = a & 1; b.month = a >> 1 & 15; b.day = a >> 5 & 31; b.shirt = a >> 10 & 15; b.favourite = a >> 14 & 1;
	b.name = getName(i + 0x1a);
	b.height = i[0x2e]; b.width = i[0x2f];
	b.share = !(i[0x30] & 1); b.face = i[0x30] >> 1 & 15; b.skin = i[0x30] >> 5;
	b.wrinkles = i[0x31] & 15; b.makeup = i[0x31] >> 4;
	b.hair = i[0x32]; b.hairColor = i[0x33] & 7; b.flip = i[0x33] >> 3 & 1;
	const uint32_t e = get32(i + 0x34), w = get32(i + 0x38);
	b.eye = e & 63; b.eyeColor = e >> 6 & 7; b.eyeSize = e >> 9 & 15; b.eyeTall = e >> 13 & 7; b.eyeTurn = e >> 16 & 31; b.eyeApart = e >> 21 & 15; b.eyeY = e >> 25 & 31;
	b.brow = w & 31; b.browColor = w >> 5 & 7; b.browSize = w >> 8 & 15; b.browTall = w >> 12 & 7; b.browTurn = w >> 16 & 15; b.browApart = w >> 21 & 15; b.browY = w >> 25 & 31;
	const unsigned n = get16(i + 0x3c), m = get16(i + 0x3e), t = get16(i + 0x40), d = get16(i + 0x42), g = get16(i + 0x44), l = get16(i + 0x46);
	b.nose = n & 31; b.noseSize = n >> 5 & 15; b.noseY = n >> 9 & 31;
	b.mouth = m & 63; b.mouthColor = m >> 6 & 7; b.mouthSize = m >> 9 & 15; b.mouthTall = m >> 13 & 7;
	b.mouthY = t & 31; b.mustache = t >> 5 & 7;
	b.beard = d & 7; b.beardColor = d >> 3 & 7; b.mustacheSize = d >> 6 & 15; b.mustacheY = d >> 10 & 31;
	b.glasses = g & 15; b.glassColor = g >> 4 & 7; b.glassSize = g >> 7 & 15; b.glassY = g >> 11 & 31;
	b.mole = l & 1; b.moleSize = l >> 1 & 15; b.moleX = l >> 5 & 31; b.moleY = l >> 10 & 31;
	b.author = getName(i + 0x48);
	limit(b);
	return true;
}

bool Buddy::operator==(const Buddy& o) const
{
	uint8_t a[RECORD], b[RECORD];
	pack(*this, 0, a);
	pack(o, 0, b);
	return !std::memcmp(a, b, RECORD) && hat == o.hat && hatColor == o.hatColor && outfit == o.outfit;
}

std::vector<uint8_t> emptyDb()
{
	std::vector<uint8_t> d(DB_SIZE, 0);
	std::memcpy(&d[0], "CFOG", 4);
	put32(&d[4], 0x100);
	std::memcpy(&d[0x23f8], "CFHE", 4);
	std::memset(&d[0x23fc], 0xff, 4);	// the list after it has no first and no last
	for (int i = 0; i < 3000; i++) { put16(&d[NODES_AT + i * 14 + 10], 0x7fff); put16(&d[NODES_AT + i * 14 + 12], 0x7fff); }
	std::memcpy(&d[GUESTS_AT], "CFRA", 4);
	check(&d[CHECK_AT], &d[0], CHECK_AT);
	check(&d[GUESTS_CHECK_AT], &d[GUESTS_AT], GUESTS_CHECK_AT - GUESTS_AT);
	return d;
}

bool dbOk(const std::vector<uint8_t>& d)
{
	if (d.size() < GUESTS_AT || std::memcmp(&d[0], "CFOG", 4)) return false;
	const uint16_t c = crc16(&d[0], CHECK_AT);
	return d[CHECK_AT] == c >> 8 && d[CHECK_AT + 1] == (c & 255);
}

std::vector<Buddy> readDb(const std::vector<uint8_t>& d)
{
	std::vector<Buddy> all;
	Buddy b;
	if (d.size() < GUESTS_AT) return all;
	for (int i = 0; i < MOST; i++) if (unpack(&d[8 + i * RECORD], b)) all.push_back(b);
	return all;
}

void writeDb(std::vector<uint8_t>& d, const std::vector<Buddy>& all)
{
	if (d.size() < GUESTS_AT) d = emptyDb();
	std::memset(&d[8], 0, MOST * RECORD);
	for (int i = 0; i < MOST && i < (int)all.size(); i++)
	{
		Buddy b = all[i];
		if (i == 0) b.favourite = true;	// (the owner's own always is one)
		pack(b, i, &d[8 + i * RECORD]);
	}
	check(&d[CHECK_AT], &d[0], CHECK_AT);
}

const std::vector<int>& order(int kinds)
{
	switch (kinds)
	{
	case HAIRS: return HAIR;
	case EYES: return EYE;
	case BROWS: return BROW;
	case NOSES: return NOSE;
	case MOUTHS: return MOUTH;
	default: return FACE;
	}
}

void randomFace(Buddy& b, Dice& r)
{
	Buddy n;
	n.name = b.name; n.author = b.author; n.month = b.month; n.day = b.day; n.favourite = b.favourite; n.copy = b.copy; n.share = b.share;
	n.id = b.id; n.options = b.options; n.origin = b.origin;
	std::memcpy(n.system, b.system, 8); std::memcpy(n.mac, b.mac, 6);
	n.girl = b.girl;
	n.shirt = r(SHIRTS);
	n.height = 30 + r(70); n.width = 30 + r(70);
	n.face = r(FACES); n.skin = r(SKINS);
	n.makeup = r(4) ? 0 : r(MAKEUPS);
	n.hair = HAIR[r(HAIRS)]; n.hairColor = r(HAIR_COLORS); n.flip = r(2);
	n.eye = EYE[r(EYES)]; n.eyeColor = r(EYE_COLORS); n.eyeSize = 3 + r(3); n.eyeTall = 2 + r(3); n.eyeTurn = 3 + r(3); n.eyeApart = 1 + r(3); n.eyeY = 11 + r(3);
	n.brow = BROW[r(BROWS)]; n.browColor = n.hairColor; n.browSize = 3 + r(3); n.browTurn = 5 + r(3); n.browY = n.eyeY - 3 - r(2);
	n.nose = NOSE[r(NOSES)]; n.noseSize = 3 + r(3); n.noseY = 8 + r(3);
	n.mouth = MOUTH[r(MOUTHS)]; n.mouthColor = r(MOUTH_COLORS); n.mouthSize = 3 + r(3); n.mouthY = 12 + r(3);
	n.beardColor = n.hairColor;
	if (!b.girl && !r(5)) { n.mustache = r(MUSTACHES); n.beard = r(BEARDS); }
	if (!r(4)) { n.glasses = 1 + r(GLASSES - 1); n.glassColor = r(GLASS_COLORS); }
	if (!r(8)) { n.mole = 1; n.moleX = 2 + r(13); n.moleY = 8 + r(18); }
	limit(n);
	b = n;
}

}
