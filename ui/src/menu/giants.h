// The giants of the Wooden Knights (knights.cpp): big, round and grumpy. Each is put together out of its number: a colour, a
// shape, eyes, what grows on his head, and the silly thing he swings. He holds the lid of a pot before what he guards.
// They are solid (glow/glow.h) and turned a little towards the team.
#pragma once
#include <string>
#include "../aurora/draw.h"
#include "../glow/glow.h"

namespace menu {

struct Giant
{
	std::string name;
	uint32_t color, pale, extra;
	int shape;			// 0 a pear, 1 tall, 2 a ball
	int eyes;			// 1 to 3
	int top;			// what grows on his head
	int tool;			// what he swings
	int belly;			// 0 plain, 1 stripes, 2 spots, 3 a patch
	bool crown;			// the last one of a part
};
Giant giantOf(int number);

struct Stand				// how he stands just now
{
	float x = 470, y = 414, size = 300;	// his feet, and how high he is
	float hop = 0;			// up from the ground
	float squash = 0;		// 0 to 1 flat, less than 0 long
	float lean = 0;			// to one side (radians)
	float tool = 0;			// 0 beside him, 1 high up, -1 down on the ground before him
	float lidY = -.3f, lid = 0;	// where the lid is (-1 his head's top, 0 his feet), and how far it is before him, 0 to 1
	float grumpy = 1;		// 1 very, 0 not at all any more
	bool ouch = false, laughs = false, blink = false, yawns = false, eats = false, sits = false;
	float yaw = -.52f;		// how he is turned (0: to us, less: to the left)
	float clap = 0;			// (sitting: his hands, 0 apart, 1 together)
};
void drawGiant(aurora::Canvas& c, const Giant& g, const Stand& s);
// The same in two steps, so that he can be painted while something else is: k is how many pixels a unit of the screen has
glow::Picture giantPicture(const Giant& g, const Stand& s, float k);
void putGiant(aurora::Canvas& c, const glow::Picture& p, const Stand& s);
// where on him a place is: 0 the head, 1 the belly, 2 the legs
float giantPlace(int place);

}
