// Starfolks as solid figures: the drawings of face.h laid on a head one can walk around, with a body, arms and legs that
// bend. Our own engine paints them (src/glow).
#pragma once
#include <memory>
#include <vector>
#include "../glow/glow.h"
#include "face.h"

namespace buddies {

// a finished picture of one, from the feet's middle; hx, hy: where the head's middle is
struct Shot : glow::Picture { float hx = 0, hy = 0; };

struct Solid;
// Made once for each look, which takes a while. fine: how many pixels of the drawings go on one unit of the figure
std::shared_ptr<Solid> makeSolid(const Buddy& who, float fine);
bool feel(Solid& s, Mood mood, bool make);	// their face in this mood, if it isn't there yet and may be made; whether it was
float hatTall(int hat);	// how far it stands out over the hair
// k: pixels for one unit (a figure is 500 high). Can be done for several at once, each on a thread of its own
void render(const Solid& s, const Move& m, float k, Shot& out, bool headOnly = false);

}
