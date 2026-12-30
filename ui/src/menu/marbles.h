// The Marble Race, the third game with the visitors one has met: everybody gets a marble in the colour of their shirt, and
// one builds the track they all race down. Every marble is made of something and loves two of the parts, so the track has to
// be built so that one's own gets down first. The rules are in racerules.h; there is no luck in them.
//
// While they roll one may give one's marble two pushes. Whoever is first or second gets the next track. If there are too few
// visitors, Starlight's own folk and the animals come. The track is written down after each part, the stars after each race,
// and nothing of it is ever sent to anybody.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "../aurora/draw.h"
#include "../aurora/sprite.h"
#include "../buddies/face.h"
#include "../near/book.h"
#include "racerules.h"
#include "system.h"

namespace menu {

class Marbles
{
public:
	enum View { Tracks, Building, Racing, Over };
	struct Member { buddies::Buddy who; std::string body; int own = -1, animal = -1, kind = 0; };	// body: a visitor; or one of Starlight's

	Marbles(System& sys, const std::string& assets);
	~Marbles();
	void me(const std::vector<buddies::Buddy>& own);
	void open();
	bool key(aurora::Key k);			// false: the page is left
	bool tap(float x, float y);
	bool tick(double now);
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void stale() { fresh = false; }

	View view() const { return at; }
	const race::Race& track() const { return play; }
	const std::vector<Member>& crew() const { return with; }
	int chosen() const { return spot; }		// the race looked at on the page of all of them
	int gap() const { return hole; }
	int starsOf(int n) const { return stars[(size_t)n]; }
	bool openRace(int n) const { return n == 0 || stars[(size_t)n - 1] > 1 || stars[(size_t)n] > 0; }
	int nextRace() const;				// the first without two stars; RACES: all have them
	int pushesLeft() const { return PUSHES - (int)pushed.size(); }
	double time() const { return clock - began - COUNT; }	// since the start, below 0 while it is counted down
	int place() const;				// 1: first, as they roll now
	const std::string& notice() const { return message; }
	int cues() const { return cued; }
	const std::string& cue() const { return sound; }
	static std::string saved(const System& sys);	// for the page of games: "Race 5"

	static const int PUSHES = 2;
	static constexpr double COUNT = 2.4;

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	View at = Tracks;
	buddies::Buddy mine;
	bool have = false, fresh = false;
	std::vector<int> stars = std::vector<int>((size_t)race::RACES);
	std::vector<meet::Book::Guest> book;
	std::vector<Member> with;			// the others
	race::Race play;
	int spot = 0, hole = 0, helped = 0, last = -1, before = 0;	// last: the gap that was filled last; before: the stars it had
	std::vector<race::Run> runs;			// of the others, and one's own at the end
	std::vector<double> pushed;
	std::vector<int> order;				// who came first, second..; -1 is oneself
	double clock = 0, since = 0, began = -99, putAt = -99, pushAt = -99;
	bool counted = false;				// the race has been written down
	int beeps = 0, slips = 0, heard = -1;
	std::string message, sound;
	int cued = 0, paints = 0;
	std::vector<int> deck;
	aurora::Canvas small, large;			// the track as it stands, for the upper screen and from nearby
	std::string smallFor, largeFor;

	std::string file() const { return sys.card() + "/aurora-marbles.txt"; }
	void load();
	void save();
	std::vector<Member> gather(int number) const;
	void prepare(int number);
	bool begun() const;				// something is built, or was helped with
	void ring(const char* click) { sound = click; cued++; }
	void go(View v) { at = v; since = clock; fresh = false; }
	void put(int piece);
	void change(int by);
	void startRace();
	void push();
	void count();
	bool tracksKey(aurora::Key k);
	void buildKey(aurora::Key k);
	void raceKey(aurora::Key k);
	void overKey(aurora::Key k);

	void portrait(aurora::Canvas& c, const Member* m, float x, float y, float size);	// nullptr: oneself
	void marble(aurora::Canvas& c, int who, float x, float y, float r, float turn);
	void track(aurora::Canvas& c, const std::vector<int>& parts);
	const aurora::Canvas& picture(bool near, int w, int h);
	void rolling(aurora::Canvas& c, float left, float top, float zoom);
	void drawPodium(aurora::Canvas& c);
	void drawTracks(aurora::Canvas& c);
	void drawBox(aurora::Canvas& c);
	void drawRace(aurora::Canvas& c);
	void drawOver(aurora::Canvas& c);
	void likes(aurora::Canvas& c, int kind, float x, float y, float w);
};

}
