// Aurora OS's home screen: every DS and 3DS game a tile of its own, the rest behind one folder. The top screen shows
// the chosen game, the bottom one the grid. It draws into plain pixel buffers, so it runs and is tested on any PC.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "gameicon.h"

namespace aurora {

struct Canvas
{
	int w, h;
	std::vector<uint32_t> px;
	Canvas(int w, int h) : w(w), h(h), px((size_t)w * h, 0xff000000u) {}
};

struct Item
{
	std::string key;		// the game file, "@files", "@settings", or "dir:<name>" for a folder of yours
	std::string title, system;	// system: "DS", "3DS", "" for the folder
	long seconds = 0;		// played
	Picture icon;
	Picture backdrop;	// your own picture for the top screen, or empty
	std::string group;	// the folder it goes into the first time it is seen, "" for the home screen
	bool folder = false;
};

enum class Key { Up, Down, Left, Right, A, B, Y, L, R, X };

struct Action
{
	enum Type { None, Launch, OpenFolder, Changed } type = None;	// Changed: the order or size is new, save it
	std::string key;
};

struct Status { std::string date, clock; int battery = -1; bool charging = false; std::string notice; };	// notice: a line shown over the top screen

// Your own pictures from the card: <dir>/icons/<the game file's name>.png (or .jpg) takes the icon's place,
// <dir>/pictures/<name>.png fills the top screen while that game is chosen. A missing or broken one changes nothing.
void customArt(const std::string& dir, const std::string& game, Item& item);
// the cover the card has for a game (<its folder>/media/box/<name>.png or .jpg), for one with no icon of its own
void boxArt(const std::string& game, Item& item);

struct Art;	// (draw.h)

class Home
{
public:
	// assets: the folder with top.jpg, bottom.jpg and fonts/
	explicit Home(const std::string& assets);
	~Home();
	// the games there are now. Ones the saved order knows keep their places, new ones go after them.
	void setItems(std::vector<Item> items);
	void load(const std::string& file);
	bool save(const std::string& file) const;

	Action key(Key k);
	Action touchDown(float x, float y, double now);	// bottom screen, in 640x480 units
	Action touchMove(float x, float y, double now);
	Action touchUp(float x, float y, double now);
	void tick(double now);				// a finger held still long enough picks the tile up

	void drawTop(Canvas& c, const Status& s);
	void drawBottom(Canvas& c);

	const std::vector<Item>& items() const { return list; }
	int selected() const { return sel; }
	bool moving() const { return carry; }
	int rows() const { return nrows; }
	const std::string& folder() const { return inside; }	// the folder that is open, "" on the home screen
	bool choosing() const { return ask >= 0; }		// the "put into a folder" card is up

private:
	std::unique_ptr<Art> art;
	std::vector<Item> list;
	std::vector<std::string> saved;	// the saved layout, a key a line; a folder's games follow it, a tab in front
	// your folders. While one is open, list holds its games, outer the home screen and dirs the other folders
	std::map<std::string, std::vector<Item>> dirs;
	std::vector<Item> outer;
	std::string inside;
	std::vector<std::string> choices;	// the card's rows: folders' names, "" for back to home, "+" for a new one
	int ask = -1, hover = -1;		// the card's chosen row; the folder a dragged game is over
	int sel = 0, nrows = 3, from = -1;
	bool carry = false;
	float scroll = 0;
	// the finger
	bool down = false, dragged = false;
	float downX = 0, downY = 0, lastX = 0, fingerX = 0, fingerY = 0;
	double downAt = 0;
	int downTile = -1;

	float cell() const;
	float top() const;
	float maxScroll() const;
	void tileAt(int i, float& x, float& y) const;
	int hit(float x, float y) const;
	void show(int i);
	void moveTo(int i);
	Action open();
	std::vector<std::string> layout() const;
	void enter(const std::string& name);
	void leave();
	void offer();
	Action putInto(std::string where);
	const std::vector<Item>& contents(const std::string& name) const;
};

}
