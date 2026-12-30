// The Wooden Knights, the fourth game with the visitors one has met: oneself and three of them, with wooden swords and
// shields, against a grumpy giant, and everything happens at once. One runs, strikes, jumps, rolls out of his way and holds
// up the shield, with the buttons or a finger; the others fight along. The rules are in knightrules.h, the giants in
// giants.cpp.
//
// If there are too few visitors, Starlight's own folk and the animals come. Only the stars are written down, and nothing of
// it is ever sent to anybody.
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
	enum View { Lineup, Fighting, Over };
	struct Member { buddies::Buddy who; std::string body; int own = -1, animal = -1; };	// body: a visitor; or one of Starlight's

	Knights(System& sys, const std::string& assets);
	~Knights();
	void me(const std::vector<buddies::Buddy>& own);
	void open();
	bool key(aurora::Key k);			// false: the page is left. In a fight the button is held until release()
	void release(aurora::Key k);
	void letGo();					// all of them
	bool touchDown(float x, float y);		// whether a finger there belongs to the fight
	void touchMove(float x, float y);
	bool touchUp(float x, float y);			// false: the page is left
	bool pause();					// whether there was a fight to pause, or to go on with
	bool tick(double now);
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void stale() { fresh = false; }

	View view() const { return at; }
	bool busy() const { return at == Fighting && !paused; }		// buttons are swords now: they make no sound of their own
	bool resting() const { return paused; }
	const knight::Battle& battle() const { return play; }
	const std::vector<Member>& crew() const { return with; }	// the three others: who leaps, who spins, who has the shield
	int chosen() const { return spot; }		// the giant looked at on the page of all of them
	int starsOf(int n) const { return stars[(size_t)n]; }
	bool openGiant(int n) const { return n == 0 || stars[(size_t)n - 1] > 0 || stars[(size_t)n] > 0; }
	int nextGiant() const;				// the first without a star; GIANTS: all have one
	bool slower() const { return falls > 1; }	// lost twice to the same one: he takes more time
	const std::string& notice() const { return message; }
	int cues() const { return cued; }
	const std::string& cue() const { return sound; }
	static std::string saved(const System& sys);	// for the page of games: "Giant 5"
	// somebody else holds the buttons, for the tests: asked before every step of the rules
	std::function<knight::Input(const knight::Battle&)> player;

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	View at = Lineup;
	buddies::Buddy mine;
	bool have = false, fresh = false, paused = false;
	std::vector<int> stars = std::vector<int>((size_t)knight::GIANTS);
	std::vector<meet::Book::Guest> book;
	std::vector<Member> with;
	knight::Battle play;
	int spot = 0, falls = 0, fellTo = -1;
	double clock = 0, since = 0, turnAt = -99;
	// the buttons and the finger
	bool held[10] = {};
	knight::Input next;				// pressed since the last step
	enum Finger { Off, Pad, Raise, Else } finger = Off;
	float padX = 0, padY = 0;
	int lit = -1;					// the sign a finger is on
	// what can be seen of what just happened
	struct Word { float x, y, size; std::string text; uint32_t color; double at; };
	struct Flash { int kind; float x, y; double at; };
	std::vector<Word> words;
	std::vector<Flash> flashes;
	double still = 0, late = 0;			// the time stands still for a moment when a sword meets him; what is left of a step
	double hitAt = -99, ouchAt = -99, shakeAt = -99, landAt = -99, endAt = 0;
	float shake = 0, lid = 0, lidY = -.7f, turn = -.52f;
	struct Spot { float x, z, lift; } last[knight::TEAM + 1] = {};	// where they were when it ended; the giant is the last
	std::string shown;				// what the lower screen says just now
	std::string message, sound;
	int cued = 0, paints = 0;
	std::vector<int> deck;
	aurora::Canvas place;				// where they fight, without them
	std::string placeFor, soonFor;
	std::future<aurora::Canvas> soon;		// the next one, while it is built
	struct Small { int happy = -1; float k = 0; glow::Picture picture; };
	std::vector<Small> small = std::vector<Small>((size_t)knight::GIANTS);	// all of them, for their page
	struct Head { int kind; float k; glow::Picture picture; };
	std::vector<Head> heads;			// the animals', for the lower screen
	glow::Picture toy;				// what he throws
	float toyFor = 0;

	std::string file() const { return sys.card() + "/aurora-knights.txt"; }
	void load();
	void save();
	std::vector<Member> gather(int number) const;
	void prepare(int number);
	double t() const { return clock - since; }
	void ring(const char* click) { sound = click; cued++; }
	void go(View v) { at = v; since = clock; fresh = false; }
	void start(int number);
	void hear();					// what the rules tell: sounds, words, stars
	void word(const std::string& text, float x, float y, float size, uint32_t color);
	void act(int sign);				// one of the round buttons, by key or finger
	void over();
	bool lineupKey(aurora::Key k);
	void overKey(aurora::Key k);

	const Member* member(int who) const { return who < 1 || who > (int)with.size() ? nullptr : &with[(size_t)who - 1]; }
	bool animal(int who) const { const Member* m = member(who); return m ? m->animal >= 0 : !have; }
	void portrait(aurora::Canvas& c, int who, float x, float y, float size);
	void arena(aurora::Canvas& c, float down);
	Spot spotOf(int who) const;
	buddies::Move pose(int who, float& lift) const;
	Stand stand() const;
	void floor(aurora::Canvas& c, float down);	// what is painted on the ground: where something will come down
	void team(aurora::Canvas& c, float down);
	void over(aurora::Canvas& c, float down);	// stars, words, swords in the air
	void drawLineup(aurora::Canvas& c);
	void drawFight(aurora::Canvas& c);
	void drawOver(aurora::Canvas& c);
	std::string says() const;
	void hearts(aurora::Canvas& c, float x, float y, float size);
};

}
