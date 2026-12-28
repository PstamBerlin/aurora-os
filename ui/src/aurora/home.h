// Aurora OS's home screen: every DS and 3DS game a tile of its own, the rest behind one folder. The top screen shows
// the chosen game, the bottom one the grid. It draws into plain pixel buffers, so it runs and is tested on any PC.
#pragma once
#include <map>
#include <memory>
#include <set>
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
	bool away = false;	// its folder (group) has no tile here: the page of consoles opens it (openFolder)
};

enum class Key { Up, Down, Left, Right, A, B, Y, L, R, X };

struct Action
{
	enum Type { None, Launch, OpenFolder, Changed } type = None;	// Changed: the order or size is new, save it
	std::string key;
};

struct Status	// notice: a line shown over the top screen. wifi: bars, 0 to 3, or -1 for none shown
{
	std::string date, clock;
	int battery = -1;
	bool charging = false;
	std::string notice;
	int wifi = -1;
	int streak = 0;		// days played in a row; 0: not shown
};

// Your own pictures from the card: <dir>/icons/<the game file's name>.png (or .jpg) takes the icon's place,
// <dir>/pictures/<name>.png fills the top screen while that game is chosen. A missing or broken one changes nothing.
void customArt(const std::string& dir, const std::string& game, Item& item);
// the cover the card has for a game (<its folder>/media/box/<name>.png or .jpg), for one with no icon of its own
void boxArt(const std::string& game, Item& item);

struct Art;	// (draw.h)
struct Sprite;	// (sprite.h)

// The grid scrolls sideways, its columns filled downwards, one to four tiles in each. The game played last has a wide
// tile of its own in front (selected() is -1 there). A tile can be put anywhere, also with empty places before it.
class Home
{
public:
	// assets: the folder with fonts/ and home/
	explicit Home(const std::string& assets);
	~Home();
	// the games there are now. Ones the saved order knows keep their places, new ones go after them.
	void setItems(std::vector<Item> items);
	void load(const std::string& file);
	bool save(const std::string& file) const;
	// the game for the wide tile (it stays where it is in the grid too), and when it was played: "2 h ago"
	void setLast(const std::string& key, const std::string& when);
	// the small buttons along the top of the lower screen: each a key a press asks to Launch, its picture
	// home/tool-<name>.png. With none, the home button is there alone.
	void setTools(const std::vector<std::pair<std::string, std::string>>& keysAndNames);

	Action key(Key k);
	Action touchDown(float x, float y, double now);	// bottom screen, in 640x480 units
	Action touchMove(float x, float y, double now);
	Action touchUp(float x, float y, double now);
	// Time goes on: a finger held still long enough picks the tile up. With animate(true) things also hop, glide and
	// slide, and true means there is a next picture to draw; without it all is in its place at once.
	bool tick(double now);
	void animate(bool on) { live = on; }

	void drawTop(Canvas& c, const Status& s);
	void drawBottom(Canvas& c);
	void stale() { topFor.clear(); }		// another page drew on the top canvas: it is drawn whole again

	const std::vector<Item>& items() const { return list; }	// (an empty place has no key)
	int selected() const { return sel; }
	const Item* chosen() const;			// nullptr on an empty place
	bool moving() const { return carry; }
	int rows() const { return nrows; }
	const std::string& folder() const { return inside; }	// the folder that is open, "" on the home screen
	bool openFolder(const std::string& name);		// false: there is none of that name
	void home() { leave(); }				// the folder that is open is closed
	bool choose(const std::string& key);			// that tile is the chosen one, when it is on this screen
	int count(const std::string& name) const { return (int)contents(name).size(); }
	bool choosing() const { return ask >= 0; }		// the "put into a folder" card is up
	void middle(int i, float& x, float& y) const;		// of tile i (-1: the wide one), where it is now

private:
	std::unique_ptr<Art> art;
	std::vector<Item> list;
	std::vector<std::string> saved;	// the saved layout, a key a line; a folder's games follow it, a tab in front
	// your folders. While one is open, list holds its games, outer the home screen and dirs the other folders
	std::map<std::string, std::vector<Item>> dirs;
	std::set<std::string> away;
	std::vector<Item> outer;
	std::string inside;
	std::vector<std::string> choices;	// the card's rows: folders' names, "" for back to home, "+" for a new one
	std::vector<std::pair<std::string, std::string>> tools;
	Item last;				// the wide tile's game, no key for none
	std::string lastWhen;
	int ask = -1, hover = -1;		// the card's chosen row; the folder a dragged game is over
	int sel = 0, nrows = 3, from = -1, rootSel = 0;
	bool carry = false;
	float scroll = 0, goal = 0;		// where the grid is, and where it is going
	// the finger
	bool down = false, dragged = false;
	float downX = 0, downY = 0, lastX = 0, fingerX = 0, fingerY = 0, speed = 0;
	double downAt = 0, lastAt = 0;
	int downSlot = -1, downTool = -1;
	// what moves
	bool live = false;
	double clock = -1;
	float hopFor = 9, openFor = 9;	// seconds since a tile was chosen; since the top screen's model came
	std::map<std::string, std::pair<float, float>> glide;	// how far a tile still is from its place

	// what is made once and copied: tiles by key, the ring and pictures by name
	std::map<std::string, Sprite> tiles;
	std::map<std::string, Picture> pics;
	std::string tilesFor, skyFor, topFor, lowFor, modelFor, titleFor;
	std::unique_ptr<Canvas> sky, low;
	std::unique_ptr<Sprite> model, before, title;

	bool wide() const { return !last.key.empty() && inside.empty(); }
	int slotOf(int i) const;
	int indexAt(int slot) const;	// -1 for the wide tile; may be past the last
	int columns() const;
	float across() const;		// from a tile to the next
	float down_() const;
	float top() const;
	float maxScroll() const;
	void place(int slot, float& x, float& y) const;
	int hit(float x, float y) const;	// the slot there, -1 for none
	int toolAt(float x, float y) const;
	void select(int i);
	void show(int i);
	void moveTo(int i);
	void trim();
	Action drop();
	Action open();
	Action size(int by);
	std::vector<std::string> layout() const;
	void enter(const std::string& name);
	void leave();
	void offer();
	Action putInto(std::string where);
	const std::vector<Item>& contents(const std::string& name) const;

	std::string modelOf(const Item& it) const;
	const Picture& picture(const std::string& name);
	void colors(const Item& it, uint32_t& a, uint32_t& b);
	const Sprite& tile(const Item& it, float s);
	Sprite wideTile(float s);
	Sprite toy(const Item& it, int size);
	void bubble(Canvas& c);
};

// for the page of consoles, which draws tiles as these are: a tile in the two colours with a picture on it, size
// pixels wide and with room for its shadow round it (tileRoom); and the two colours that go with a picture
Sprite makeTile(const Sprite& inner, uint32_t a, uint32_t b, int w, int h, float s);
int tileRoom(float s);
Sprite makeRing(int w, int h, float s);
void colorsOf(const Picture& p, const std::string& name, uint32_t& a, uint32_t& b);

}
