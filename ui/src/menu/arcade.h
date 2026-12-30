// The games of the Plaza, to choose one of: a card for each on the lower screen, and on the upper one the place itself, as
// one left it.
#pragma once
#include <memory>
#include <string>
#include "../aurora/draw.h"
#include "system.h"

namespace menu {

class Arcade
{
public:
	enum Game { Lamps, Treehouse, Marbles, Knights, GAMES };
	Arcade(System& sys, const std::string& assets);
	~Arcade();
	void open();					// (reads how far each of them is)
	bool key(aurora::Key k);			// false: the page is left
	bool tap(float x, float y);
	void draw(aurora::Canvas& bottom);		// the lower screen; the upper one is the game's own
	void stale() { fresh = false; }
	int chosen() const { return pick; }
	bool wants() { const bool w = go; go = false; return w; }	// the chosen one is to be played

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	int pick = 0;
	bool go = false, fresh = false;
	std::string far[GAMES];
};

}
