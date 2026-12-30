// Lamp Lighters, the game with the visitors one has met: it got dark on the way to the lighthouse, and the lamps are lit
// again, each in the colour it wishes for. Who came through the Plaza's gate helps: everybody throws light in the colour
// of their shirt, and how it falls comes with their dance. The rules are in lamprules.h.
//
// Up to three visitors come along, the last ones or the ones that are chosen, and Starlight's own folk join them so that
// there are always at least three helpers and every colour: it can be played before anybody was met. Nothing can be lost:
// a light can be taken back, and a night can be done again for more stars. All of it is written down after each light, so
// the console may be switched off in the middle. Nothing of it is ever sent to anybody.
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "../aurora/draw.h"
#include "../aurora/sprite.h"
#include "../buddies/face.h"
#include "../near/book.h"
#include "lamprules.h"
#include "system.h"

namespace menu {

class Lamps
{
public:
	enum View { Map, Choosing, Playing, Won };	// the nights; who comes along; a night; it is lit
	struct Member					// one who helps
	{
		buddies::Buddy who;
		std::string body;			// a visitor as in the guest book, "": one of Starlight's own
		int own = 0, greeting = 0, dance = 0;	// (own: which of them)
		lamps::Helper gives;
	};

	Lamps(System& sys, const std::string& assets);
	~Lamps();
	void me(const std::vector<buddies::Buddy>& own);	// your main Starfolk walks along
	void open();
	bool key(aurora::Key k);			// false: the page is left
	bool tap(float x, float y);			// false: the same
	bool tick(double now);				// true: draw again
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void stale() { fresh = false; }

	View view() const { return at; }
	const lamps::Night& night() const { return play; }
	const std::vector<Member>& crew() const { return with; }
	int chosenHelper() const { return who; }
	int chosenLamp() const { return lamp; }
	int chosenNight() const { return spot; }
	int starsOf(int night) const { return stars[night]; }
	bool openNight(int night) const { return night == 0 || stars[night - 1] > 0; }
	int nextNight() const;				// the first that isn't lit yet; NIGHTS: all are
	bool running() const { return !with.empty() && play.size() && !play.done(); }
	const std::string& notice() const { return message; }
	int cues() const { return cued; }		// as at the gate: counts the sounds this page wants, and the last one's name
	const std::string& cue() const { return sound; }
	static int lightOf(const buddies::Buddy& b);	// the light that goes with a shirt
	static std::string saved(const System& sys);	// for the gate's button: "Night 5"

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	View at = Map;
	buddies::Buddy mine;
	bool have = false, fresh = false, flying = false, lit = false;	// flying: the last light is on its way; lit: the end of this night was seen
	int stars[lamps::NIGHTS] = {};
	std::vector<std::string> chosen;		// who is to come along, "" none: the last ones who came
	std::vector<meet::Book::Guest> book;
	std::vector<Member> with;
	lamps::Night play;
	int who = 0, lamp = 0, spot = 0, card = 0, was = 0, before = 0;	// spot: on the map; card: on the page of helpers; was: this night's stars until now; before: the lamp lit by the light in the air
	double clock = 0, opened = 0, since = 0, thrownAt = -99, tookAt = -99;
	std::string message, sound;
	int cued = 0;
	std::vector<int> deck;				// the dances at the end, shuffled
	aurora::Picture hill;				// all that stands still on the upper screen
	std::string madeFor;
	aurora::Sprite glow[8];				// a lamp's light in each colour

	std::string file() const { return sys.card() + "/aurora-lamps.txt"; }
	void load();
	void save();
	std::vector<Member> gather() const;		// who comes along now
	void start(int number);
	void finish();
	bool light();
	void ring(const char* click) { sound = click; cued++; }
	void go(View v) { at = v; since = clock; fresh = false; }
	std::string tip() const;
	bool mapKey(aurora::Key k);
	void crewKey(aurora::Key k);
	void playKey(aurora::Key k);
	void wonKey(aurora::Key k);

	float lampX(int i) const;
	float lampY(int i) const;
	void scene(const aurora::Canvas& c);
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void drawMap(aurora::Canvas& c);
	void drawCrew(aurora::Canvas& c);
	void drawNight(aurora::Canvas& c);
	void drawWon(aurora::Canvas& c);
	void button(aurora::Canvas& c, float x, float w, const char* sign, uint32_t color, const std::string& what);
	void bubble(aurora::Canvas& c, const std::string& what, float x, float y);
	void reach(aurora::Canvas& c, const lamps::Helper& h, float x, float y, float size);	// how a helper's light falls, as a picture
};

}
