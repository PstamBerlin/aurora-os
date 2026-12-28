// The little 3D scene a 3DS game carries inside itself for the home menu: read from the user's own game file at the
// moment it is shown, and painted by the processor. Nothing of it is kept anywhere.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "gameicon.h"

namespace aurora {

struct Sprite;	// (sprite.h)

struct Banner
{
	struct Point { float x, y, z, nx, ny, nz, u, v; uint32_t color; };	// y up, v down; 0xAARRGGBB
	enum class Kind { Solid, Clear, Light };	// covers; lies over what is behind it; brightens it
	struct Part
	{
		std::vector<Point> points;
		std::vector<int> corners;	// three for each triangle
		int texture = -1;
		int wrapU = 2, wrapV = 2;	// 0 the edge goes on, 1 nothing there, 2 again and again, 3 mirrored
		Kind kind = Kind::Solid;
		int order = 0;			// the lower ones are painted first
		bool lit = false;		// it has directions and no colours of its own: our light falls on it
	};
	std::vector<Part> parts;
	std::vector<Picture> textures;
	float low[3] = {0, 0, 0}, high[3] = {0, 0, 0};	// the corners of the box round all of it
	bool empty() const { return parts.empty(); }
};

// the game's banner; empty when it has none we can read (a DS game, a homebrew, an encrypted or a damaged file)
Banner readBanner(const std::string& path);
// the same from the banner itself, as it lies in the game ("CBMD")
Banner parseBanner(const std::vector<uint8_t>& file);
bool mayHaveBanner(const std::string& path);	// by its name

// w x h pixels, turned to the side by so much (radians). fine: four points for a pixel
Sprite paintBanner(const Banner& b, int w, int h, float turn, bool fine);

}
