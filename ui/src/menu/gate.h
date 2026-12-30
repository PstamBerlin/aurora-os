// The Plaza's gate: where the Starfolks wait that Meetwork (src/near/meet.h) brought from other Starlights. They are let
// in one by one, and each has a greeting, a dance and a piece of a picture with them. Here is also what yours takes along
// when it visits others, and the switch for all of it, which is off until somebody turns it on.
//
// Who waits stands behind the gate. Yours stands beside it, and welcomes whoever comes in: an answer to their greeting, a
// dance together, thanks for the present; and they stay on the square while the page is open.
//
// aurora-meet does the meeting and keeps who is waiting; this page reads its files and sends it orders. It looks who is
// there only as it opens and never says that somebody just came: that would tell when you met, and so perhaps whom. The
// green light and the star on the Plaza's tile (news()) come some time later, by chance: aurora-meet sees to that.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "../aurora/draw.h"
#include "../aurora/sprite.h"
#include "../buddies/face.h"
#include "../near/meet.h"
#include "../near/pieces.h"
#include "system.h"

namespace menu {

class Gate
{
public:
	enum View { Asking, Waiting, Visiting };	// the switch and what it means; the gate; somebody is here
	enum Act { Coming, Greeting, Answer, Dancing, Rare, Giving, Staying };	// what a visitor does, one after the other
	enum Row { Welcome, Hello, Dance, Game, Light, Switch, Back, ROWS };

	Gate(System& sys, const std::string& assets);
	~Gate();
	static bool here(const System& sys);		// this system has aurora-meet
	std::function<std::vector<const aurora::Item*>()> games;	// yours, to find a visitor's favourite among them
	void me(const std::vector<buddies::Buddy>& own);	// who visits others: your main Starfolk
	void look();					// who is waiting, as it is now
	void open(double song = -1);			// song: when the Plaza's began, on the menu's clock; -1: it begins now
	bool key(aurora::Key k);			// false: B, the page is left
	bool tap(float x, float y);			// false: "Back" or "Not now", the page is left
	bool tick(double now, bool shown);		// true: draw again
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void stale() { fresh = false; }

	bool on() const { return isOn; }
	int waiting() const { return (int)queue.size(); }
	bool news() const { return lit; }		// there is a visitor you haven't heard of, and by now it may be said
	void seen();					// somebody looks at the gate: no light any more
	const std::vector<buddies::Buddy>& line() const { return behind; }	// as many of the waiting as are seen
	const std::vector<buddies::Buddy>& guests() const { return in; }	// who was welcomed since the page opened
	View view() const { return at; }
	Act act() const { return doing; }
	int selected() const { return sel; }
	const meet::Visitor& visitor() const { return guest; }
	const std::string& notice() const { return message; }
	const std::string& shared() const { return both; }	// the visitor's favourite game, if you have it too
	int brings() { return std::exchange(piece, -1); }	// a piece that is new, to be shown on the picture's page; once
	static meet::Album pieces(const System& sys);	// what visitors brought until now, from aurora-pieces.txt
	int picture() const { return page; }		// the one brings() is a piece of
	static int systemNumber(const std::string& system);	// 1 to 255, the same on every Starlight

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	View at = Waiting;
	Act doing = Coming;
	buddies::Buddy mine;
	bool have = false, sent = true, isOn = false, onAir = false, fresh = false, lit = false;
	std::vector<buddies::Buddy> behind, in;
	meet::Gate queue;
	meet::Visitor guest;
	meet::Got got = meet::Got::Nothing;
	std::string message, both, last, state;		// last: who was let in last
	int sel = 0, page = 0, came = -1, piece = -1, doubles = 0;	// came: the piece this visitor brought, if it is a new one
	double clock = 0, song = -1, since = 0, nextLook = 0, lastAt = -99, seenAt = -99;
	bool wantSong = false;
	aurora::Picture square;				// all that stands still
	aurora::Sprite gates[2];			// shut and open: before those who wait, behind the others
	std::string madeFor;

	bool tell(const std::string& order);
	std::string body() const;
	int number(const char* key, int otherwise, int many) const;
	std::string favourite(int& system, uint32_t& number) const;
	void choose(int by);
	void welcome();
	void go(Act a) { doing = a; since = clock; fresh = false; }
	void next();
	void leave(bool show);
	void switchTo(bool on);
	bool longEnough() const;
	double beats() const { return std::max(0., clock - song) * 112 / 60; }
	std::string said() const;			// what the one at the front is saying
	void lineUp();
	bool welcomes() const { return have && at == Visiting; }
	void scene(const aurora::Canvas& c);
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void drawBottom(aurora::Canvas& c);
	void bubble(aurora::Canvas& c, const std::string& what, float x, float y);
};

}
