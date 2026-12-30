// The animals of the Plaza's games as solid things (glow/glow.h), as high as a Starfolk is: for the Wooden Knights, where
// they stand among solid ones. The flat ones are in playkit.h; the numbers are the same (playkit::Animal), and one more, a star.
#pragma once
#include "solids.h"

namespace menu {

const int STARLET = 8;			// oneself, before one has made a Starfolk

struct BeastPose
{
	float yaw = .3f;		// to the right
	float hop = 0;			// up, in units (a beast is 420 high)
	float blade = 0;		// how far the sword is swung, 0 up, 1.6 ahead
	bool cheers = false, sword = false, shield = false, blink = false, headOnly = false;
	uint32_t color = 0xe2455b;	// of the shield and the hilt
};
void beastParts(Parts& on, int kind, const BeastPose& p);
glow::Picture beastPicture(int kind, const BeastPose& p, float k);	// k: pixels for one unit

}
