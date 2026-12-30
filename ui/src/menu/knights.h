// The Wooden Knights, the fourth game with the visitors one has met: oneself and three of them, with wooden swords and
// shields, against a grumpy giant. One chooses who goes, and presses when a ring closes; then the giant does what he showed
// before, and the same ring helps the team out of his way. The rules are in knightrules.h, the giants in giants.cpp.
//
// If there are too few visitors, Starlight's own folk and the animals come. The fight is written down after each turn, and
// nothing of it is ever sent to anybody.
#pragma once
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>
#include "../aurora/draw.h"
#include "../aurora/sprite.h"
#include "../buddies/face.h"
#include "../near/book.h"
#include "giants.h"
#include "knightrules.h"
#include "system.h"

namespace menu {

class Knights
{
public:
	enum View { Lineup, Choosing, Striking, Dodging, Over };
	struct Member { buddies::Buddy who; std::string body; int own = -1, animal = -1; };	// body: a visitor; or one of Starlight's

	Knights(System& sys, const std::string& assets);
	~Knights();
	void me(const std::vector<buddies::Buddy>& own);
	void open();
	bool key(aurora::Key k);			// false: the page is left
	bool tap(float x, float y);
	bool tick(double now);
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void stale() { fresh = false; }

	View view() const { return at; }
	const knight::Fight& fight() const { return play; }
	const std::vector<Member>& crew() const { return with; }	// the three others: the one who leaps, who spins, who has the shield
	int chosen() const { return spot; }		// the giant looked at on the page of all of them
	int who() const { return pick; }		// who goes next (knight::Swing)
	int starsOf(int n) const { return stars[(size_t)n]; }
	bool openGiant(int n) const { return n == 0 || stars[(size_t)n - 1] > 0 || stars[(size_t)n] > 0; }
	int nextGiant() const;				// the first without a star; GIANTS: all have one
	std::vector<double> closing() const;		// when the rings that are still open close, in seconds from now
	bool slower() const { return falls > 1; }	// lost twice to the same one: the rings forgive more
	const std::string& notice() const { return message; }
	int cues() const { return cued; }
	const std::string& cue() const { return sound; }
	static std::string saved(const System& sys);	// for the page of games: "Giant 5"

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	View at = Lineup;
	buddies::Buddy mine;
	bool have = false, fresh = false;
	std::vector<int> stars = std::vector<int>((size_t)knight::GIANTS);
	std::vector<meet::Book::Guest> book;
	std::vector<Member> with;
	knight::Fight play;
	int spot = 0, pick = 0, falls = 0, fellTo = -1;
	double clock = 0, since = 0, turnAt = -99;
	// what is going on in this half of a turn
	struct Beat { knight::Ring ring; int q = -1; double when = 0; bool early = false, tried = false; };
	std::vector<Beat> beats;
	int dealt = 0, hurt = 0, perfects = 0;
	bool done = false;				// the snack is eaten, the drop heard
	double wordAt = -99;
	std::string word, message, sound;
	uint32_t wordColor = 0;
	int cued = 0, paints = 0, thumps = 0;
	std::vector<int> deck;
	aurora::Canvas place;				// where they fight, without them
	std::string placeFor, soonFor;
	std::future<aurora::Canvas> soon;		// the next one, while it is built
	glow::Picture he;				// the giant as he was painted last
	struct Small { int happy = -1; float k = 0; glow::Picture picture; };
	std::vector<Small> small = std::vector<Small>((size_t)knight::GIANTS);	// all of them, for their page
	struct Head { int kind; float k; glow::Picture picture; };
	std::vector<Head> heads;			// the animals', for the lower screen

	std::string file() const { return sys.card() + "/aurora-knights.txt"; }
	void load();
	void save();
	std::vector<Member> gather(int number) const;
	void prepare(int number);
	bool begun() const { return !with.empty() && play.mood > 0 && play.hearts > 0 && play.turn > 0; }
	double t() const { return clock - since; }
	double good() const { return knight::goodFor(play.number) * (slower() ? 1.4 : 1); }
	double perfect() const { return knight::perfectFor(play.number) * (slower() ? 1.4 : 1); }
	void ring(const char* click) { sound = click; cued++; }
	void go(View v) { at = v; since = clock; fresh = false; }
	void say(const std::string& what, uint32_t color) { word = what; wordColor = color; wordAt = clock; }
	void choose(int who);
	void forward();					// who is chosen goes
	void press();
	void judge(Beat& b, int q);
	void finish();					// this half of the turn is over
	void over();
	bool lineupKey(aurora::Key k);
	void chooseKey(aurora::Key k);
	void overKey(aurora::Key k);

	const Member* member(int who) const { return who < 1 || who > (int)with.size() ? nullptr : &with[(size_t)who - 1]; }
	void portrait(aurora::Canvas& c, int who, float x, float y, float size);
	void arena(aurora::Canvas& c);
	void team(aurora::Canvas& c, const std::function<void()>& behind);	// behind: puts down what is behind them
	Stand stand() const;
	void drawRings(aurora::Canvas& c, bool large);
	void drawLineup(aurora::Canvas& c);
	void drawChoice(aurora::Canvas& c);
	void drawPress(aurora::Canvas& c);
	void drawOver(aurora::Canvas& c);
	void hearts(aurora::Canvas& c, float x, float y, float size);
};

}
