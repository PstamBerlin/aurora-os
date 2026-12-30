// Where the Wooden Knights fight (knights.cpp): a meadow with tents, the yard of a castle, or the clouds at night, built of
// solid things (glow/glow.h) with the animals looking on from behind a fence. It is painted once and kept.
#pragma once
#include <vector>
#include "../aurora/draw.h"

namespace menu {

void paintArena(aurora::Canvas& c, int part, const std::vector<int>& looksOn, float ground);	// ground: how low the feet are

}
