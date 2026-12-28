// Starlight's own menu: which page is up and what the buttons do there, with nothing of the hardware in it, so it runs
// and is tested on any PC. screen.cpp puts the two canvases on the panels, buttons.cpp reads buttons and touch.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "badges.h"
#include "buddies.h"
#include "pages.h"

namespace menu {

enum class Do { Nothing, PowerOff, Restart, Launch };	// Launch: the game is game()

// the DS and 3DS games in these folders, by name; a folder that isn't there has none
std::vector<aurora::Item> games(const std::vector<std::string>& folders, const System& sys);

class Shell
{
public:
	enum Page { Home, Settings, Network, Card, Power, Devices, Post, People, Systems, Badges };
	Shell(System& sys, const std::string& assets, const std::vector<std::string>& folders);
	~Shell();

	Do key(aurora::Key k);
	Do start();	// START: the power card, or the password typed
	Do touchDown(float x, float y, double now);	// bottom screen, in 640x480 units
	Do touchMove(float x, float y, double now);
	Do touchUp(float x, float y, double now);
	bool tick(double now);	// true: draw again
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);

	void say(const std::string& what) { notice = what; }
	const std::string& game() const { return chosen; }
	void reload();		// the games read again (after a game, or Files)
	Page page() const { return at; }
	int choice() const { return pick; }
	const aurora::Home& home() const { return grid; }
	Wifi& wifi() { return net; }
	Files& files() { return card; }
	Bluetooth& bluetooth() { return blue; }
	Mail& mail() { return post; }
	Buddies& buddies() { return people; }
	bool singing() const { return at == People || (at == Power && before == People); }	// Aurora Buddies has music
	std::string music() const;	// Settings' choice of song: "auto", "home", "evening", "plaza" or "off"
	bool lively() const { return at == People; }	// something moves by itself: draw often
	void animate(bool on) { grid.animate(on); }	// the home screen hops and glides (off: all in its place at once)
	Consoles& consoles() { return machines; }
	Medals& medals() { return won; }
	int days() const { return streak; }	// played in a row; 0: not shown
	aurora::Prefs& settings() { return prefs; }

private:
	System& sys;
	std::vector<std::string> folders;
	aurora::Home grid;
	aurora::Prefs prefs;
	Wifi net;
	Files card;
	Bluetooth blue;
	Mail post;
	Buddies people;
	Consoles machines;
	Medals won;
	int streak = 0;	// 0 too while Settings has it off
	long streakDay = 0;	// the day it was counted on
	void countStreak();
	std::string wasPlayed;	// the game played last, and what its tile says
	std::unique_ptr<aurora::Art> art;
	std::string order, notice, chosen;
	Page at = Home, before = Home;
	bool finger = false;
	float fingerX = 0, fingerY = 0;
	int pick = 3;	// the power card's row: Back, so a stray press does nothing
	double nextInfo = 0;

	Do act(const aurora::Action& a);
	Do change(const aurora::Change& c);
	Do choose(int row);
	void openSettings();
	void openPower();
	void openConsoles();
	void openConsole();
	void showLast();
	std::vector<Badge> lookForBadges(int people);	// a new one is written down and told
	std::vector<buddies::Buddy> ownBuddies();
	void useZone();
};

}
