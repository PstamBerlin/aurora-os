// Starlight's own menu: which page is up and what the buttons do there, with nothing of the hardware in it, so it runs
// and is tested on any PC. screen.cpp puts the two canvases on the panels, buttons.cpp reads buttons and touch.
#pragma once
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "badges.h"
#include "bar.h"
#include "buddies.h"
#include "finder.h"
#include "gallery.h"
#include "gate.h"
#include "arcade.h"
#include "knights.h"
#include "lamps.h"
#include "marbles.h"
#include "treehouse.h"
#include "media.h"
#include "pages.h"
#include "plaza.h"
#include "stickers.h"
#include "talk.h"
#include "widgets.h"

namespace menu {

enum class Do { Nothing, PowerOff, Restart, Launch };	// Launch: the game is game()

// the DS and 3DS games in these folders, by name; a folder that isn't there has none
std::vector<aurora::Item> games(const std::vector<std::string>& folders, const System& sys);

class Shell
{
public:
	enum Page { Home, Settings, Network, Card, Power, Devices, Post, People, Systems, Badges, Playing, Chats, Square, TopBar, Find, Pieces, Meeting, Sticking, Lighting, Games, Growing, Rolling, Fighting };
	Shell(System& sys, const std::string& assets, const std::vector<std::string>& folders);
	~Shell();

	Do key(aurora::Key k);
	void release(aurora::Key k) { brave.release(k); }	// (only the Wooden Knights ask how long a button is held)
	void letGo() { brave.letGo(); }		// nobody knows any more which are
	Do start();	// START: the power card, or the password typed
	Do select();	// SELECT: a game by its name, from the home screen; there: back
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
	Talk& talk() { return chats; }
	const Talk& talk() const { return chats; }
	Plaza& plaza() { return square; }
	Gallery& gallery() { return puzzle; }
	menu::Gate& gate() { return door; }
	const menu::Gate& gate() const { return door; }
	Lamps& lampLighters() { return hills; }
	const Lamps& lampLighters() const { return hills; }
	Treehouse& bigTreehouse() { return grove; }
	const Treehouse& bigTreehouse() const { return grove; }
	Marbles& marbleRace() { return downhill; }
	const Marbles& marbleRace() const { return downhill; }
	Knights& woodenKnights() { return brave; }
	const Knights& woodenKnights() const { return brave; }
	Finder& finder() { return search; }
	const Finder& finder() const { return search; }
	void lookAgain();		// look, colour and layout as the settings have them
	Bar& topBar() { return bar; }
	Media& media() { return player; }
	const Media& media() const { return player; }
	Page room() const { return at == Power ? before : at; }		// (the power card lies over the page it came up on)
	bool singing() const { return room() != Home && room() != Power; }	// every app has a song of its own
	std::string music() const;	// Settings' choice of song, a value of aurora::MUSIC
	// how long the menu may wait for the next picture, in thousandths of a second: less while something moves by itself
	int pace() const
	{
		if (at == Home) return std::min(live.lively() ? 40 : 500, grid.pace());
		if ((at == Playing && player.lively()) || (at == Find && search.rolling())) return 10;
		if (at == Pieces && puzzle.moving()) return 40;
		if (at == Sticking) return 40;
		return at == People || at == Square || at == Meeting || at == Lighting || at == Games || at == Growing || at == Rolling || at == Fighting ? 40 : at == Chats ? 150 : 500;
	}
	void animate(bool on) { grid.animate(on); }	// the home screen hops and glides (off: all in its place at once)
	Consoles& consoles() { return machines; }
	Medals& medals() { return won; }
	Stickers& stickers() { return album; }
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
	Stickers album;
	Media player;
	Talk chats;
	Plaza square;
	Gallery puzzle;
	menu::Gate door;
	Lamps hills;
	Treehouse grove;
	Marbles downhill;
	Knights brave;
	Arcade arcade;
	Finder search;
	Bar bar;
	Widgets live;
	int streak = 0;	// 0 too while Settings has it off
	long streakDay = 0;	// the day it was counted on
	void countStreak();
	std::string wasPlayed;	// the game played last, and what its tile says
	std::unique_ptr<aurora::Art> art;
	std::string order, notice, chosen;
	Page at = Home, before = Home, rungIn = Chats;	// rungIn: where a call came in, to go back there after it
	Page barFrom = Settings;	// where the page of the top buttons was opened
	Page picFrom = Square, doorFrom = Square;	// and the visitors' picture, and the gate
	bool finger = false;
	float fingerX = 0, fingerY = 0;
	int pick = 3;	// the power card's row: Back, so a stray press does nothing
	double nextDim = 0, nextInfo = 0;

	Do act(const aurora::Action& a);
	Do change(const aurora::Change& c);
	Do choose(int row);
	void openFind(Finder::View v);
	Do found();
	void openSettings();
	void openPower();
	void openConsoles();
	void openConsole();
	void showLast();
	std::vector<Badge> lookForBadges(int people);	// a new one is written down and told
	std::vector<buddies::Buddy> ownBuddies();
	void openStickers();
	void stickerWish();	// what their page asks of the home screen
	void useZone();
	void openPicture(int picture = -1, int fresh = -1);
	bool keepPicture();
	void openGate();
	void toSquare();
	void toGames();
	void play();
	void leaveGate();
	std::vector<std::string> apps() const;	// what can be opened here, as the tiles' keys
	void openBar(const std::string& app = "");
	void leaveBar();
	std::string wallpaperFile() const { return sys.card() + "/aurora-wallpaper"; }
	std::string lowerFile() const { return wallpaperFile() + "-low"; }	// only for a picture that goes over both screens
};

}
