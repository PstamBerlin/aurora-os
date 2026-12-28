// The rare moves. The first time a Starfolk ever dances, in the media player or on the Plaza, there is one chance in a hundred that
// their first move is a rare one: then it is theirs for good. Nobody gets a second try, and a copy is somebody new.
// Kept on the card by the numbers games tell two buddies apart by: the move's word, or "-" for one who has danced.
#pragma once
#include <cstdio>
#include <string>
#include "buddy.h"

namespace buddies {

enum class Rare { None, Flip, Pump, Twirl, Slide, Robot, Front, Double, Wheel, Spin, Headstand, Rocket, Splits, Star };
struct RareMove { Rare move; const char* word; const char* name; };
const RareMove RARES[] = { { Rare::Flip, "flip", "Backflip" }, { Rare::Pump, "pump", "Double pump" }, { Rare::Twirl, "twirl", "Twirl" },
	{ Rare::Slide, "slide", "Moon slide" }, { Rare::Robot, "robot", "Robot" }, { Rare::Front, "front", "Front flip" },
	{ Rare::Double, "double", "Double backflip" }, { Rare::Wheel, "wheel", "Cartwheel" }, { Rare::Spin, "spin", "Head spin" },
	{ Rare::Headstand, "headstand", "Headstand" }, { Rare::Rocket, "rocket", "Rocket" }, { Rare::Splits, "splits", "Splits" },
	{ Rare::Star, "star", "Flying star" } };
const int NRARES = (int)(sizeof RARES / sizeof *RARES);

inline std::string rareKey(const Buddy& b)
{
	char t[40];
	int n = snprintf(t, sizeof t, "%08x", b.id);
	for (uint8_t v : b.system) n += snprintf(t + n, sizeof t - (size_t)n, "%02x", v);
	return t;
}
inline int rareOf(const std::string& word)	// -1: none
{
	for (int i = 0; i < NRARES; i++) if (word == RARES[i].word) return i;
	return -1;
}

// their first dance; word is empty until then
inline int firstDance(Dice& dice, std::string& word, int inHundred = 1)
{
	if (!word.empty()) return -1;
	const int got = dice(100) < inHundred ? dice(NRARES) : -1;
	word = got < 0 ? "-" : RARES[got].word;
	return got;
}

}
