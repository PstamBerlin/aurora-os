// The little 3D scene a 3DS game carries inside itself for the home menu: read from the user's own game file at the
// moment it is shown, and painted by the processor, moving as the file says. Nothing of it is kept anywhere.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "gameicon.h"

namespace aurora {

struct Sprite;	// (sprite.h)

struct Banner
{
	enum class Kind { Solid, Clear, Light, Dark, Tint };	// covers; lies over what is behind it; brightens it; darkens it; colours it

	// --- the shapes
	struct Point
	{
		float at[3], way[3], uv[3][2];	// y up, v up, as in the file; where it stands from its bone
		uint32_t color;			// 0xAARRGGBB
		uint8_t bone[4], share[4];	// which of its part's bones carry it, and how much (255 in all)
	};
	struct Hold { int bone; bool rest; };	// rest: the points are written where they stand at rest, not from the bone
	struct Part
	{
		std::vector<Point> points;
		std::vector<int> corners;	// three for each triangle
		std::vector<Hold> holds;
		int material = -1;
		Kind kind = Kind::Solid;
		int order = 0;			// the lower ones are painted first
		bool colored = false, directed = false;	// its points have colours, directions
	};
	struct Bone
	{
		std::string name;
		int parent = -1;
		float scale[3] = {1, 1, 1}, turn[3] = {0, 0, 0}, move[3] = {0, 0, 0};
		float back[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};	// from where it rests to the bone
		bool alone = false;		// it doesn't grow with its parent
	};

	// --- how they are coloured: up to three pictures and the light, put together in up to six steps
	struct Map
	{
		int picture = -1, wrapU = 2, wrapV = 2;	// 0 the edge goes on, 1 nothing there, 2 again and again, 3 mirrored
		int from = 0, how = 0, kind = 0;	// which of the points' pairs of numbers; 2: as a mirror; whose way of counting
		float scale[2] = {1, 1}, turn = 0, move[2] = {0, 0};
		float fixed[8] = {0, 0, 0, 0, 0, 0, 0, 0};	// the same as the file has worked it out, when nothing moves it
		bool moves = false;
	};
	struct Stage { uint8_t from[2][3], as[2][3], how[2], twice[2]; int constant; };	// [0] the colour, [1] how solid
	struct Material
	{
		std::string name;
		Map maps[3];
		std::vector<Stage> stages;
		float constants[6][4] = {}, glow[4] = {}, ambient[4] = {}, diffuse[4] = {1, 1, 1, 1}, shine[2][4] = {};	// r g b a, 0 to 1
		uint32_t kept = 0, keeps = 0;	// what the buffer has at first; which stages write to it
		int cull = 0;			// 0 both sides, 1 only the back, 2 only the front
		int test = -1;			// how solid it must be to be there at all; -1: always
		int lights = 0;			// which set of them
		bool lit = false, sky = false;	// lit by them; its points are coloured by the light from above
		int tables[2] = {-1, -1}, rim = -1;	// how the shine falls off (0 to 1 in 256 steps)
		int asks[2] = {0, 0}, rimAsks = 0;	// of which angle
		bool sharp = false;		// no shine where no light falls
	};
	struct Lamp { int kind = 0; float ambient[3], diffuse[3], shine[2][3], way[3], ground[3], mix; };	// 0 from afar, 1 from a place, 2 the sky, 3 everywhere
	struct Table { bool both; std::array<float, 256> v; };	// both: the sign of the angle doesn't matter

	// --- how all of it moves
	struct Key { float at, value, in, out; };
	struct Piece { float from, to; int how; std::vector<Key> keys; };	// 0 jumps, 1 straight, 2 in curves
	struct Curve { float from = 0, to = 0; bool again = false; std::vector<Piece> pieces; };
	struct Track { int whose, what; int curve; float value; };	// curve -1: always this value
	struct Turns { int bone, what; std::vector<std::array<float, 4>> v; };	// one for each of the sixty in a second: 0 turned (as a quaternion), 1 moved, 2 grown
	struct Motion { float length = 0; bool loops = true; std::vector<Track> bones, materials; std::vector<Turns> baked; };

	std::vector<Part> parts;
	std::vector<Bone> bones;
	std::vector<Material> materials;
	std::vector<Picture> textures;
	// each picture, halved, and again (the first is itself, empty here); there: which of its squares of 8x8 have anything
	struct Level { Picture p; std::vector<uint8_t> there; };
	std::vector<std::vector<Level>> levels;
	std::vector<std::vector<int>> sheets;		// pictures that take turns (a track's value is the place in one)
	std::vector<std::vector<Lamp>> lights;
	std::vector<Table> tables;
	std::vector<Curve> curves;
	std::vector<Motion> motions;

	float low[3] = {0, 0, 0}, high[3] = {0, 0, 0};	// the corners of the box round all of it, as it starts
	float far = 44.786f;				// from how far away it is looked at
	float midX = 0, midY = 1, wide = 40, tall = 24;	// what of it is shown, measured where it stands
	bool empty() const { return parts.empty(); }
	bool moves() const { return !motions.empty(); }
	bool turns() const;	// its shapes move; if not, it sways a little
};

// the game's banner; empty when it has none we can read (a DS game, a homebrew, an encrypted or a damaged file)
Banner readBanner(const std::string& path);
// the same from the banner itself, as it lies in the game ("CBMD")
Banner parseBanner(const std::vector<uint8_t>& file);
bool mayHaveBanner(const std::string& path);	// by its name

// w x h pixels, so many seconds after it began. detail: 2 is four points for each pixel, for a picture that stands still;
// less than 1 paints a smaller picture and enlarges it. hands: how many threads share the work
Sprite paintBanner(const Banner& b, int w, int h, double seconds, float detail = 1, int hands = 1);

}
