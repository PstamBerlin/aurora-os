// What a buddy can wear: hats and outfits, all there from the start. Games know neither, and have no place in their file
// to keep them: starfolks-hats.txt on the card says who wears what.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "rare.h"

namespace buddies {

const char* const HAT_NAME[HATS] = { "None", "Party hat", "Crown", "Top hat", "Woolly hat", "Wizard hat", "Cowboy hat", "Chef's hat", "Headphones", "Cat ears", "Flower crown", "Captain's hat",
	"Propeller cap", "Winter hat", "Space helmet", "Bunny ears", "Halo", "Straw hat", "Bowler hat", "Bear ears", "Antlers", "Big bow", "Horned helmet", "Graduation cap", "Foil cap", "Cap" };

const char* const OUTFIT_NAME[OUTFITS] = { "T-shirt", "Stripes", "Hoodie", "Shirt", "Star", "Dungarees", "Dress", "Jacket" };

typedef std::map<std::string, std::string> Hats;	// rareKey: "<hat> <colour> <outfit>"
inline void putHatsOn(std::vector<Buddy>& all, const Hats& hats)
{
	for (Buddy& b : all)
	{
		const auto it = hats.find(rareKey(b));
		// (who never chose doesn't look like everybody else)
		int hat = 0, color = 0, outfit = (int)(b.id % (uint32_t)OUTFITS);
		if (it != hats.end()) sscanf(it->second.c_str(), "%d %d %d", &hat, &color, &outfit);
		b.hat = hat < 0 || hat >= HATS ? 0 : hat;
		b.hatColor = color < 0 || color >= SHIRTS ? 0 : color;
		b.outfit = outfit < 0 || outfit >= OUTFITS ? 0 : outfit;
	}
}
inline Hats hatsOf(const std::vector<Buddy>& all)
{
	Hats out;
	for (const Buddy& b : all) out[rareKey(b)] = std::to_string(b.hat) + " " + std::to_string(b.hatColor) + " " + std::to_string(b.outfit);
	return out;
}

}
