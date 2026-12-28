// Starfolks as solid figures: the drawings of face.h laid on a head one can walk around, with a body, arms and legs that
// bend. No graphics chip is needed: the figure is small, so the processor fills its triangles itself.
#pragma once
#include <memory>
#include <vector>
#include "face.h"

namespace buddies {

// a finished picture of one: where its top left is from the feet's middle, in pixels, and its colours (not multiplied)
struct Shot { int x = 0, y = 0, w = 0, h = 0; std::vector<uint32_t> px; };

struct Solid;
// Made once for each look, which takes a while. fine: how many pixels of the drawings go on one unit of the figure
std::shared_ptr<Solid> makeSolid(const Buddy& who, float fine);
void shutEyes(Solid& s);	// makes the face with its eyes shut, if it isn't there yet
// k: pixels for one unit (a figure is 500 high). Can be done for several at once, each on a thread of its own
void render(const Solid& s, const Move& m, float k, Shot& out, bool headOnly = false);

}
