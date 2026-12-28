// Starfolks: one buddy (the face, body and name a 3DS keeps for a person) and the file 3DS games read them from,
// CFL_DB.dat in the shared folder F000000B. Nothing is drawn here (face.h) and nothing of the handheld is needed.
// The layout is the one 3dbrew.org documents ("Mii", "Mii Maker").
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace buddies {

// how many kinds of each part there are; every value from 0 up to it is one games know
const int FACES = 12, SKINS = 6, WRINKLES = 12, MAKEUPS = 12, HAIRS = 132, HAIR_COLORS = 8, EYES = 60, EYE_COLORS = 6, BROWS = 24,
	NOSES = 18, MOUTHS = 36, MOUTH_COLORS = 5, MUSTACHES = 6, BEARDS = 6, GLASSES = 9, GLASS_COLORS = 6, SHIRTS = 12;
const int HATS = 26, OUTFITS = 8;	// (ours alone: hats.h)
const int FOIL_CAP = 24, BLACK = 11;

struct Buddy
{
	std::string name = "Buddy", author;	// UTF-8, ten letters at most
	int girl = 0, month = 0, day = 0, shirt = 0;
	bool favourite = false, copy = true;
	int height = 64, width = 64;		// 0..127
	int face = 0, skin = 0, wrinkles = 0, makeup = 0;
	int hair = 33, hairColor = 1, flip = 0;
	int eye = 2, eyeColor = 0, eyeSize = 4, eyeTall = 3, eyeTurn = 4, eyeApart = 2, eyeY = 12;
	int brow = 6, browColor = 1, browSize = 4, browTall = 3, browTurn = 6, browApart = 2, browY = 10;
	int nose = 1, noseSize = 4, noseY = 9;
	int mouth = 23, mouthColor = 0, mouthSize = 4, mouthTall = 3, mouthY = 13;
	int mustache = 0, beard = 0, beardColor = 1, mustacheSize = 4, mustacheY = 10;
	int glasses = 0, glassColor = 0, glassSize = 4, glassY = 10;
	int mole = 0, moleSize = 4, moleX = 2, moleY = 20;
	// who made it and when: games tell two buddies apart by these. Kept as they were when one is edited.
	uint32_t id = 0;
	uint8_t system[8] = {}, mac[6] = {};
	uint8_t options = 0, origin = 0x30;	// (the region and letters a buddy from elsewhere came with)
	int share = 1;
	int hat = 0, hatColor = 0, outfit = 0;	// not in the file: hats.h

	bool operator==(const Buddy& o) const;
};

const int RECORD = 0x5c, MOST = 100;
const size_t DB_SIZE = 0x4bd20;

uint16_t crc16(const uint8_t* p, size_t n);	// CRC-16/XMODEM, what the file is checked with
void limit(Buddy& b);				// every value brought back to what games accept
void pack(const Buddy& b, int place, uint8_t out[RECORD]);
bool unpack(const uint8_t in[RECORD], Buddy& b);	// false: an empty place, or not a buddy
std::string shorten(const std::string& s, int letters);	// its first letters, never half of one

std::vector<uint8_t> emptyDb();
bool dbOk(const std::vector<uint8_t>& db);	// the size, the marks and the check number are right
std::vector<Buddy> readDb(const std::vector<uint8_t>& db);
void writeDb(std::vector<uint8_t>& db, const std::vector<Buddy>& all);	// the first is the owner's own; the rest of the file stays

// The parts in the order they are offered. order(HAIRS)[i] is the i-th hair's number.
const std::vector<int>& order(int kinds);

struct Dice { uint32_t s; explicit Dice(uint32_t seed) : s(seed ? seed : 1) {} int operator()(int n) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (int)(s % (uint32_t)n); } };
void randomFace(Buddy& b, Dice& dice);		// a new face; the name and who made it stay

}
