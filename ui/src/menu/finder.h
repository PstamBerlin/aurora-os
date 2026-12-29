// "Find a game": the games played last, your favourites, a search by name, and a dice that picks one. Opened from its
// tile, or with SELECT on the home screen.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include "../aurora/draw.h"
#include "../aurora/sprite.h"
#include "system.h"

namespace menu {

// how long ago: "Just now", "2 h ago", "Yesterday"; the handheld's clock may have been set back since: "" then
std::string agoOf(long when, long now);
// a name as it is searched: small letters without accents, what is neither letter nor number as one space
std::string plainName(const std::string& name);
// How well a name fits what was typed: 0 it begins with it, 1 its words do, 2 it is somewhere inside, 3 only when the
// spaces are left out; -1 not at all. Both as plainName makes them.
int fits(const std::string& name, const std::string& typed);

class Finder
{
public:
	enum View { Recent, Favourites, Typing, Results, Surprise };
	Finder(System& sys, const std::string& assets);
	~Finder();
	// the picture of a game for the top screen (the home screen makes it)
	std::function<aurora::Sprite(const aurora::Item&, int)> card;
	// Every game there is. They stay the home screen's: to be given again whenever it has moved them, so also before
	// the page opens
	void games(const std::vector<const aurora::Item*>& all);
	void open(View v);
	bool key(aurora::Key k);		// false: B, the page is left
	void start();				// START: what was found, as a list
	bool touchDown(float x, float y);
	void touchMove(float x, float y);
	bool touchUp(float x, float y);		// false: the home button
	bool tick(double now);			// true: something changed
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);

	bool picked() { const bool was = go; go = false; return was; }	// true once, when chosen() is to be played
	View view() const { return at; }
	const std::string& typed() const { return text; }
	std::string chosen() const;			// the game's file, "" for none
	std::vector<std::string> shown() const;		// the files of the list that is up
	bool rolling() const { return left > 0; }
	int flips() const { return flipped; }		// how often the dice has shown another game
	void seed(unsigned n) { dice.seed(n); }		// (the tests: always the same luck)

private:
	// (its file kept by itself: the item is gone before the next ones are given)
	struct Game { const aurora::Item* item; std::string key, plain; long when; };
	System& sys;
	std::unique_ptr<aurora::Art> art;
	std::vector<Game> all;
	std::vector<std::string> stars;		// your favourites' files, also of games that aren't there now
	std::vector<int> list;			// what is shown, places in `all`
	View at = Recent, before = Recent;	// before: where the dice was thrown
	std::string text;
	int sel = 0, top = 0, row = 1, col = 0;
	bool go = false;
	// the dice: how many games it still shows before it lies still, and when the next one comes
	std::mt19937 dice;
	int left = 0, flipped = 0, now_ = -1, last = -1;
	double next = -1, since = 9, clock = -1;
	// the finger
	bool down = false, dragged = false;
	float downX = 0, downY = 0;
	int downTop = 0;
	// pictures made once
	std::string madeFor;
	std::map<std::string, aurora::Sprite> icons, cards;

	bool starred(const std::string& key) const;
	void star(int game);
	void fill();
	void show();
	void turn(int by);
	void throwDice();
	void flip();
	void type(int r, int c);
	int current() const;			// the chosen game, a place in `all`; -1 for none
	const aurora::Sprite& icon(const aurora::Item& it, int px);
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void line(aurora::Canvas& c, int game, float y, bool chosen, bool withStar);
};

}
