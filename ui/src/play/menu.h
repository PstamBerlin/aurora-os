// The menu inside a game of our own player: the pages, colours, glass and springs of the emulators' menus (ui/pause),
// drawn with the home screen's code. It draws into plain pixel buffers and is told the time, so it is tested on any PC.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "../aurora/home.h"

namespace aurora { struct Art; }

namespace play {

struct Slot { bool used = false; long long time = 0; std::string when; aurora::Picture picture; };	// picture: both screens

struct Want { enum Type { None, Resume, Save, Load, Restart, Quit } type = None; int slot = 0; };

class Menu
{
public:
	static const int SLOTS = 3;
	struct Host	// what it shows and changes
	{
		std::function<int()> volume, brightness;		// percent; volume -1: none to change
		std::function<void(int)> setVolume, setBrightness;
		std::function<std::string(const std::string&)> get;	// a setting of the game's: "picture", "sharp"
		std::function<void(const std::string&, const std::string&)> set;
	};
	Menu(const std::string& assets, int w, int h);
	~Menu();
	Host host;
	std::string title, played;		// "12 min"
	aurora::Status status;
	std::vector<Slot> slots;

	// game: what the upper screen shows at this moment, the panel's size
	void open(const aurora::Canvas& game, long long now);
	Want press(aurora::Key k, long long now);
	Want touch(float x, float y, bool down, long long now);	// 0..1; not down: the finger moves
	void say(const std::string& line);	// a line under the page: "Saved in slot 1"
	void busy(const std::string& line);	// a page of its own while the game's memory is copied
	void main(long long now);		// back to the first page
	// both screens as they are at this moment; false: nothing moves, they are the ones from before
	bool draw(long long now);
	const aurora::Canvas* const* pages() const { return shown; }
	// on the way out: the game's picture grows back over the screen. Draw until it says false.
	void leave(long long now);
	bool leaving(long long now);

private:
	enum Page { Main, Slots, Quick, Ask, Busy };
	enum Move { Still, Open, Deeper, Back, Asked, Hop, Leave };
	struct Box { int x = 0, y = 0, w = 0, h = 0; bool has(int u, int v) const { return u >= x && v >= y && u < x + w && v < y + h; } };
	struct Part { Box at; bool side; };
	struct Screen
	{
		aurora::Canvas page, paper, out, under;
		Move move = Still;
		long long t0 = 0;
		std::vector<Part> parts;
		Screen(int w, int h) : page(w, h), paper(w, h), out(w, h), under(w, h) {}
	};
	struct Pics;
	std::unique_ptr<aurora::Art> art;
	std::unique_ptr<Pics> pics;
	const int W, H;
	const float s;
	aurora::Canvas game;
	Screen top, low;
	const aurora::Canvas* shown[2];
	Page page = Main, before = Main;
	bool saving = false, dirty = true, fresh = true;
	int picked = 0, slot = 0, row = 0;
	Want asked;
	std::string line, work;
	Box shot, chosen, chosenBefore, card, no, yes, bar[2];
	std::vector<Box> spots;		// what can be touched: the first one is the header's "back"

	int S(float v) const { return (int)(v * s + .5f); }
	void go(Page to, Move how, long long now);
	void part(Screen& on, float x, float y, float w, float h, bool side = false);
	void pane(aurora::Canvas& c, float x, float y, float w, float h, float r, bool pick);
	void icon(aurora::Canvas& c, const char* name, float cx, float cy, float size);
	void header(const std::string& name, const std::string& right, bool back);
	void level(int i, float y, const char* name, const char* icon, int percent, bool pick);
	void fact(aurora::Canvas& c, float cx, float y, const std::string& what, const std::string& value);
	void drawTop();
	void drawLow();
	bool compose(Screen& on, bool upper, long long now);
	void gameAt(aurora::Canvas& c, float t);
	void copy(aurora::Canvas& to, const aurora::Canvas& from, const aurora::Canvas& paper, const Box& r, int dx, int dy, float size, float alpha);
	Want choose(long long now);
	void turn(int by);
	int newest() const;
};

}
