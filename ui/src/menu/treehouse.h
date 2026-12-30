// The Big Treehouse, the second game with the visitors one has met: a giant tree, and everybody who comes brings a room of
// their own shape. All the rooms that come for a branch have to fit on it, then they move in and stay, and one climbs up to
// the next one. The rules are in treerules.h.
//
// Whoever has no room yet comes first, the last visitor before the others. Starlight's own folk and the animals of the tree
// bring the rooms that are missing, so it can be played before anybody was met. Nothing can be lost: a room can be moved as
// often as one likes, and X shows where one belongs (only the golden star is for doing it alone). It is all written down
// after each room, so the console may be switched off in the middle, and nothing of it is ever sent to anybody.
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "../aurora/draw.h"
#include "../aurora/sprite.h"
#include "../buddies/face.h"
#include "../near/book.h"
#include "system.h"
#include "treerules.h"

namespace menu {

class Treehouse
{
public:
	enum View { Tree, Building, Moved };		// the whole tree; a branch; everybody has moved in
	struct Member					// one who brings a room
	{
		buddies::Buddy who;
		std::string body;			// a visitor as in the guest book, or "":
		int own = -1, animal = -1;		// one of Starlight's own folk, or an animal
		int shape = 0, greeting = 0;
	};
	struct Home { bool built = false, gold = false, made = false; std::vector<Member> who; std::vector<tree::Place> places; tree::Branch branch; };

	Treehouse(System& sys, const std::string& assets);
	~Treehouse();
	void me(const std::vector<buddies::Buddy>& own);
	void open();
	bool key(aurora::Key k);			// false: the page is left
	bool touchDown(float x, float y);
	void touchMove(float x, float y);
	bool touchUp(float x, float y);			// false: the page is left
	bool tick(double now);				// true: draw again
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void stale() { fresh = false; }

	View view() const { return at; }
	const tree::Branch& branch() const { return play; }
	const std::vector<Member>& crew() const { return with; }
	int chosen() const { return who; }		// whose room is in the hand
	const tree::Place& hand() const { return ghost; }
	int climbed() const { return spot; }		// the branch looked at on the tree
	const Home& home(int n) const { return homes[(size_t)n]; }
	bool openBranch(int n) const { return n == 0 || homes[(size_t)n - 1].built || homes[(size_t)n].built; }
	int nextBranch() const;				// the first nobody lives on yet; BRANCHES: the tree is full
	int people() const;				// how many rooms there are in the tree
	bool running() const { return !with.empty() && !play.done(); }
	const std::string& notice() const { return message; }
	int cues() const { return cued; }
	const std::string& cue() const { return sound; }
	static std::string saved(const System& sys);	// for the page of games: "Branch 5"

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	View at = Tree;
	buddies::Buddy mine;
	bool have = false, fresh = false;
	std::vector<Home> homes = std::vector<Home>((size_t)tree::BRANCHES);
	std::vector<meet::Book::Guest> book;
	std::vector<Member> with;			// who brings a room to the branch that is being built
	tree::Branch play;
	tree::Place ghost;
	int who = 0, spot = 0, helped = 0, last = -1;	// last: the room that was put down last
	bool finger = false, drags = false, took = false, moved = false;	// drags: a room is being dragged; took: the finger went down on one; moved: something was pressed on this branch
	int was_ = 0;					// whose room was in the hand before
	float downX = 0, downY = 0, fx = 0, fy = 0, grabX = 0, grabY = 0;
	double clock = 0, opened = 0, since = 0, putAt = -99, doneAt = -99, risesAt = -99;
	float seenAt = 0;				// the branch the tree is scrolled to, on its way to spot
	std::string message, sound;
	int cued = 0, paints = 0;			// paints: faces that may be made in this picture
	std::vector<int> deck;
	aurora::Picture back, house, before;		// the sky and the tree; with the rooms; the branch below, as one climbs on
	std::string backFor, houseFor;
	aurora::Sprite glow;

	std::string file() const { return sys.card() + "/aurora-tree.txt"; }
	void load();
	void save();
	std::vector<Member> gather(int number) const;
	const Home& made(int n);			// with its branch, worked out when it is first looked at
	void start(int number);
	void choose(int room);
	void nextRoom(int from);
	void keep();					// the room in the hand stays inside
	void turn(int by);
	void put();
	void after();					// something changed: written down, and perhaps done
	void ring(const char* click) { sound = click; cued++; }
	void go(View v) { at = v; since = clock; fresh = false; }
	std::string tip() const;
	bool treeKey(aurora::Key k);
	void buildKey(aurora::Key k);

	struct Board { float x, y, u; };		// where the branch is on a screen, and how big a cell
	Board low() const;
	Board high() const;
	int handAt(float x, float y) const;		// which waiting room is there, -1: none
	std::vector<int> waiting() const;
	void sky(aurora::Canvas& c, float height);
	void portrait(aurora::Canvas& c, const Member& m, float x, float y, float size);	// x, y: its middle
	void room(aurora::Canvas& c, const tree::Shape& cells, const Board& b, int color, const Member& m, bool fine);
	void wish(aurora::Canvas& c, const tree::Branch& b, const std::vector<Member>& w, int room, float x, float y, float r);
	void scene(const aurora::Canvas& c);
	void drawTree(aurora::Canvas& c);
	void drawBranch(aurora::Canvas& c);
	void drawLowTree(aurora::Canvas& c);
	void drawBoard(aurora::Canvas& c);
	void drawMoved(aurora::Canvas& c);
};

}
