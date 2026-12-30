// Starfolks: the page where you make little people with your own faces. Saved to the card, and to the file 3DS
// games look for them in. The faces are drawn by src/buddies; this is the list, the editor and the saving.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include "system.h"
#include "../buddies/buddy.h"
#include "../buddies/hats.h"

namespace menu {

class Buddies
{
public:
	enum View { List, Edit, Typing, Leaving };
	Buddies(System& sys, const std::string& assets);
	~Buddies();
	void open();
	bool key(aurora::Key k);		// false: B on the list, the page is left
	void start();				// START: save the one being made, or the name typed
	void tap(float x, float y);
	bool tick(double now);			// true: draw again (they breathe and blink)
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void stale() { fresh = false; }		// something else was drawn on the bottom screen

	View view() const { return at; }
	bool busy() const { return at != List; }	// START is for this page, not the power card
	const std::vector<buddies::Buddy>& all() const { return list; }
	const buddies::Buddy& making() const { return now; }
	int atOnce = 2;		// how many new faces are painted in one frame, at most
	const std::string& notice() const { return message; }
	int tabNow() const { return tab; }
	int chosen() const { return sel; }
	std::string gamesFile() const;		// where 3DS games look; "" without the 3DS core
	void giveFaces();
	std::function<void(aurora::Canvas&, const buddies::Buddy&)> stickers;	// what is stuck on their card
	std::thread faces;			// (makes the games' face file)
	std::string ownFile() const { return sys.card() + "/buddies/CFL_DB.dat"; }
	void seed(uint32_t s) { dice.s = s ? s : 1; }

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	std::vector<buddies::Buddy> list;
	std::map<std::string, std::string> rares;	// who knows which rare dance moves
	std::vector<uint8_t> db;		// the file as it was read: what isn't ours in it stays
	buddies::Buddy now, before;		// the one being made; as it was when it was opened
	std::vector<buddies::Buddy> undo;
	buddies::Dice dice;
	std::string message, typed;
	View at = List;
	int index = -1;				// its place in the list, -1 a new one
	int sel = 0, top = 0;			// the list: 0 is "New"
	int tab = 0, page = 0, cell = 0, side = -1;	// side: the button chosen on the right, -1 none
	int row = 1, col = 0, field = 0;	// the keyboard; field 0 the name, 1 who made it
	bool shift = true, sure = false, fresh = false, ending = false;	// ending: the name asked for by Save
	double clock = 0, drawnAt = 0, popped = -9;

	void load();
	bool save();
	void sign(buddies::Buddy& b);
	void make(int place);
	void done();
	void keep();				// before a change: so it can be taken back
	void take(int c);			// the part in this cell
	void toPart();				// page and cell of what the buddy has now
	void showTab(int t);
	void press(int button);			// one on the right
	void bar(int button);			// one of the three at the bottom
	void change(int what, int by);		// a line of the last tab
	void type(int r, int c);
	void act(const std::string& what);	// on the chosen one in the list
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void portrait(aurora::Canvas& c, const buddies::Buddy& who, float x, float y, float size, bool whole = false);
	int painted = 0;
	bool waiting = false;	// for faces still to be painted
	void drawList(aurora::Canvas& c);
	void drawEdit(aurora::Canvas& c);
	void drawKeys(aurora::Canvas& c);
};

}
