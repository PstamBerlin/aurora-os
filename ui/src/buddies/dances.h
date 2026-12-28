// What Starfolks can dance. The ordinary dances are a table (dances.cpp), one line each, and everybody knows them all.
// The rare moves (rare.h) are written out one by one.
#pragma once
#include <string>
#include <vector>
#include "face.h"
#include "rare.h"

namespace buddies {

extern const int DANCES;
const char* danceName(int dance);
Mood danceFace(int dance, int turn);	// what they feel meanwhile, turn by turn
// How one stands at this beat of a dance; every eight beats it starts again. before: the dance they come from, for the
// arms' first way (-1: from standing still). x moves aside with their steps.
Move danceMove(int dance, int before, double beats, float& x);
// a rare move at beat t of four
Move rareMove(Rare r, float t, float& x);
// Several together: the same dance for eight beats, then the next of the deck; every fourth time each one of their own.
// solo: whoever shows their rare move meanwhile (words: each one's, rare.h), at the end of every sixteen beats, one after
// the other; -1: nobody. The others clap and look at them.
int soloist(const std::vector<std::string>& words, double beats);
Move partyMove(const std::vector<int>& deck, int i, int solo, const std::string& word, double beats, float& x);

}
