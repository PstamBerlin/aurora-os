// Aurora OS's own menu: what it shows and what the buttons do, with nothing of the hardware in it, so it runs and is
// tested on any PC. screen.cpp puts the two canvases on the panels, buttons.cpp reads the buttons and the touchscreen.
#pragma once
#include <string>
#include <vector>
#include "../aurora/home.h"

namespace menu {

enum class Do { Nothing, PowerOff, Restart, OldMenu };

// the DS and 3DS games in these folders, by name; a folder that isn't there has none
std::vector<aurora::Item> games(const std::vector<std::string>& folders, const std::string& artDir);

class Shell
{
public:
	Shell(const std::string& assets, const std::string& orderFile, std::vector<aurora::Item> games);
	~Shell();

	Do key(aurora::Key k);
	void start() { notice.clear(); if (power) power = false; else openPower(); }	// START: the power card
	Do touchDown(float x, float y, double now);	// bottom screen, in 640x480 units
	Do touchMove(float x, float y, double now);
	Do touchUp(float x, float y, double now);
	void tick(double now) { if (!power) home.tick(now); }
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, aurora::Status s);

	bool powerOpen() const { return power; }
	int choice() const { return pick; }

private:
	aurora::Home home;
	std::unique_ptr<aurora::Art> art;
	std::string order, notice;
	bool power = false, finger = false;
	int pick = 3;	// the power card's chosen row: Back, so a stray press does nothing

	Do act(const aurora::Action& a);
	Do choose(int row);
	void openPower();
};

}
