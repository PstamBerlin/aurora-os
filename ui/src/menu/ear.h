// What the menu should sound like, from what it shows: which click a press makes, which song plays, and the tune of the
// game that was just chosen. It only looks at the pages, so every page sounds right without knowing about sound.
#pragma once
#include <string>
#include "shell.h"

namespace menu {

enum class Touch { None, Key, Back, Choose, Finger };	// what the hand did

class Ear
{
public:
	// click "": none. soft: a step among many, hardly heard. newTune: tune is new ("": it stops), its first notes; whole: a game opens with all of it
	struct Heard { std::string click, tune; bool newTune = false, whole = false, soft = false; };
	// once a round of the menu's loop: the pages as they are now, after what was pressed. launch: a game starts
	Heard listen(const Shell& s, Touch hand, bool launch);

private:
	bool first = true, carry = false, stick = false, ask = false, pick = false;
	Shell::Page page = Shell::Home;
	std::string folder, look, tuned;
	int sel = 0, rows = 0, choice = 0, button = -1, flips = 0, cues = 0, lampCues = 0, treeCues = 0, raceCues = 0, knightCues = 0;
};

// The song for a page: music is Settings' choice (a value of aurora::MUSIC), look the colours chosen.
// quiet: the seconds since anything was pressed; left alone for five minutes the menu falls silent
std::string songFor(const Shell& s, const std::string& music, const std::string& look, double quiet);
// the file in tunes/ for a tile: our own games' and Aurora's tiles have theirs; another game gets one that suits its
// console, always the same one
std::string tuneFor(const std::string& key);

}
