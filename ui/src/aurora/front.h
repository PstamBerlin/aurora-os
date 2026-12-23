// What the menu (main.cpp) holds of Aurora OS's home screen: whether it's in front, its two canvases, and the finger.
// The folder tile puts the old menu in front (everything that isn't a DS or 3DS game); B there comes back.
#pragma once
#include "home.h"
#include "prefs.h"

namespace aurora {

struct Front
{
	Home home;
	Canvas top, bottom;
	std::string file;			// where the order is kept
	bool on, folder = false, finger = false;
	Prefs prefs;
	bool settings = false;		// our Settings is in front of the home screen
	bool stale = true;			// the games are to be read again

	Front(const std::string& assets, const std::string& file, int w, int h, bool on) : home(assets), top(w, h), bottom(w, h), file(file), on(on), prefs(assets)
	{
		home.load(file);
	}
	bool inFront() const { return on && !folder; }
	// what an action asks for: the game to start ("" for none); a new order saved, the folder opened
	std::string act(const Action& a)
	{
		if (a.type == Action::Changed) home.save(file);
		if (a.type == Action::OpenFolder) folder = true;
		return a.type == Action::Launch ? a.key : std::string();
	}
};

}
