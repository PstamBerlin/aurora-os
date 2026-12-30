// The Plaza: a square with a fountain where your Starfolks and your friends' take a walk. They go where they like, wave
// when they meet, come and say hello when they are asked to, and dance together. Friends' are here as the picture
// aurora-near has of them; nobody else ever is, and nothing is sent for it.
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "../aurora/draw.h"
#include "../buddies/dances.h"
#include "../buddies/face.h"
#include "system.h"
#include "talk.h"

namespace menu {

// what stands on the square: a picture of home/, its middle, its foot and its size
struct Prop { const char* name; float x, foot, size; };
// the scenery with the round of paving, and what stands there (also the gate's: gate.cpp)
aurora::Picture plazaScene(aurora::Art& art, int w, int h, const std::vector<Prop>& props);
buddies::Move walkMove(float steps, float speed);
buddies::Move waveMove(float gone, float all, bool right);	// seconds: since they began, and how long it takes them

class Plaza
{
public:
	static const int MOST = 6;		// at once: each is painted anew for every picture
	enum class From { You, Friend, Starlight };	// (Starlight: ours, while there are few)
	struct Walker
	{
		buddies::Buddy who;
		From from = From::You;
		bool here = false;		// a friend whose console is near
		std::string move;		// yours: the word of their rare move (buddies/rare.h)
		float x = 0, y = 0, toX = 0, toY = 0;	// where on the square, and where to
		float speed = 0, steps = 0, yaw = 0;
		double until = 0, met = -99;	// stands until then; waved at somebody last
		int with = -1;			// waves at that one, -2: at you
	};

	Plaza(System& sys, const std::string& assets);
	~Plaza();
	void open(std::vector<buddies::Buddy> own, const std::vector<Talk::Pal>& friends);
	bool key(aurora::Key k);		// false: B, the page is left
	void tap(float x, float y);
	bool tick(double now);			// true: draw again
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void stale() { fresh = false; }
	void setPieces(int n) { if (n != pieces) fresh = false; pieces = n; }	// of the visitors' picture; 0: nothing to show yet
	bool wantsPicture() { return std::exchange(picture, false); }	// X was pressed, or its button; once
	void setGate(int n) { if (n != gate) fresh = false; gate = n; }	// visitors waiting there; -1: no Meetwork here
	bool wantsGate() { return std::exchange(toGate, false); }	// L, or its button; once
	bool wantsGame() { return std::exchange(toGame, false); }	// R, or its button; once
	double songAt() const { return opened; }			// when the song began, on the menu's clock

	const std::vector<Walker>& walkers() const { return all; }
	int selected() const { return sel; }
	bool dancing() const { return party; }
	int luck = 1;				// in a hundred: that a first dance is a rare move

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	std::vector<Walker> all;
	std::vector<int> deck;			// the dances, shuffled
	std::string proud;			// "Rare! ..."
	bool toGame = false;
	int sel = 0, star = -1, pieces = 0, gate = -1;
	bool picture = false, toGate = false;
	struct Button { char sign; std::string what; };
	std::vector<Button> buttons() const;	// those there are now, from the left
	bool party = false, all_there = false, fresh = false;
	double clock = 0, before = -1, opened = -1, starAt = -99;
	buddies::Dice dice;
	aurora::Picture square;			// everything that stands still
	std::string squareFor;

	void hello();
	void dance();
	void stroll(Walker& w);
	void walk(Walker& w, float dt);
	void meet();
	double beats() const;
	void paintSquare(const aurora::Canvas& c);
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void drawBottom(aurora::Canvas& c);
};

}
