// Friends: who they are, what you wrote and drew to each other, and calls. The page only shows and types: aurora-near
// (src/near) runs beside it, finds the friends' consoles and carries everything; it is asked through a socket and says
// how things are in a file.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "system.h"
#include "../aurora/sprite.h"
#include "../buddies/buddy.h"
#include "../near/note.h"

namespace menu {

// a Starfolk with nothing behind it, to put on whatever is there
aurora::Picture portraitOf(const buddies::Buddy& who, int size);

class Talk
{
public:
	enum View { List, Adding, Chat, Writing, Drawing, Far };
	Talk(System& sys, const std::string& assets);
	~Talk();
	static bool here(const System& sys);	// this system has aurora-near
	static buddies::Buddy looksOf(const std::string& bytes);	// Pal::face as a Starfolk (without their name)
	void me(const std::vector<buddies::Buddy>& own);	// who friends see: your main Starfolk
	void open();
	bool key(aurora::Key k);		// false: B on the list, the page is left
	void start();				// START: send
	void touchDown(float x, float y);
	void touchMove(float x, float y);
	void touchUp(float x, float y);
	bool tick(double now, bool shown);	// true: something changed
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void stale() { drawn.clear(); }		// something else was drawn on the top screen

	struct Pal { std::string id, name, face, mark; bool here = false; int fresh = 0; };
	struct Near { std::string key, name, face; };
	View view() const { return at; }
	bool busy() const { return at == Writing || at == Drawing; }	// START is for this page, not the power card
	const std::vector<Pal>& friends() const { return pals; }
	const std::vector<near::Note>& chat() const { return notes; }
	const std::string& typed() const { return text; }
	const near::Drawing& paper() const { return sheet; }
	const std::string& notice() const { return message; }
	const std::string& call() const { return line; }	// "", "calling", "ringing" or "talking"
	bool ringing() const { return line == "ringing"; }
	int faraway() const { return far; }	// messages through the mailbox: -1 there is none, 0 off, 1 on, 2 on but it doesn't answer
	bool talking() const { return line == "talking"; }	// (the speakers and the microphone are the call's)
	int waiting() const;			// notes nobody has looked at
	// once each: a sound for what just happened ("" none), and a sentence for the other pages
	std::string bell() { return std::exchange(ring, ""); }
	std::string news() { return std::exchange(told, ""); }

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	View at = List, before = List;		// (before: where the page about far-away messages goes back to)
	std::vector<Pal> pals;
	std::vector<Near> seen;
	std::vector<near::Note> notes;		// of the friend whose chat is open
	std::string mine, with, read, message, ring, told, text;
	std::string line, partner;		// the call, and with whom
	std::string stage, other, looks, six, why;	// becoming friends
	std::string state, said, drawn;		// the file as it was read; the last sentence's number; what the top screen shows
	std::map<std::string, aurora::Picture> faces, pictures;
	near::Drawing sheet;
	std::vector<std::vector<uint8_t>> undo;
	bool on = true, running = false, first = true, sure = false, down = false, shift = true, symbols = false;
	int far = -1, sel = 0, top = 0, scroll = 0, row = 1, col = 0, color = 1, pen = 1, seconds = 0, left = 0;
	float lastX = 0, lastY = 0;
	double nextLook = 0, nextRing = 0, nextFar = 0;

	std::string folder() const { return sys.card() + "/aurora-friends"; }
	bool tell(const std::string& order);
	void look(double now, bool shown);
	void load();
	const Pal* pal(const std::string& id) const;
	const aurora::Picture& face(const std::string& bytes, int size);
	const aurora::Picture& picture(const std::string& id);
	void add();
	void leaveAdding();
	void openFar();
	void openChat(const std::string& id);
	void send();
	void press();
	void clear();
	void dab(float x, float y);
	void tool(float x, float y);
	std::vector<std::vector<std::string>> keys() const;
	void keyBox(int r, int c, float& x, float& y, float& w, float& h) const;
	void tap(float x, float y);
	void drawTop(aurora::Canvas& c, const aurora::Status& s);
	void drawChat(aurora::Canvas& c);
	void drawBottom(aurora::Canvas& c);
	void paper(aurora::Canvas& c, const near::Drawing& d, float x, float y, float w);
};

}
