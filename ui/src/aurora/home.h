// Starlight's home screen: every DS and 3DS game a tile of its own, the rest behind one folder. The top screen shows
// the chosen game, the bottom one the grid. It draws into plain pixel buffers, so it runs and is tested on any PC.
#pragma once
#include <functional>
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
	// A widget: a tile that shows something by itself. It is only there once it was put there (X, or its small button),
	// what is on it comes from outside (setFace, setShow), and a press gives its key to Launch, as any other tile's does.
	bool widget = false;
	std::string about, verb;	// a widget's line on the top screen, and what A does there
	uint32_t light = 0, strong = 0;	// its tile's two colours
	int size = 0;			// 0 one place, 1 wide: two beside each other, 2 big: two by two (wide where there is one row)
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
	bool visitor = false;	// a green dot: somebody is at the Plaza's gate (menu/gate.h says when that may be told)
};

// Your own pictures from the card: <dir>/icons/<the game file's name>.png (or .jpg) takes the icon's place,
// <dir>/pictures/<name>.png fills the top screen while that game is chosen. A missing or broken one changes nothing.
void customArt(const std::string& dir, const std::string& game, Item& item);
// the cover the card has for a game (<its folder>/media/box/<name>.png or .jpg), for one with no icon of its own
void boxArt(const std::string& game, Item& item);

struct Art;	// (draw.h)
struct Sprite;	// (sprite.h)
struct Fetch;	// (home.cpp)
struct Stuck;	// (sticker.h)
struct Dressed;
struct Layers;
class Hand;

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

	// The other way to lay it out: one row of big covers, flat, the chosen one's name over it and the small buttons as
	// round ones under it (Down goes to them). The rows of the grid are kept for when it comes back.
	void setLine(bool on);
	bool inLine() const { return line; }
	int button() const { return onTool; }		// the round button the pad is on, -1: on the covers
	// your own picture behind everything on the home screen, empty for none
	void setWallpaper(Picture p, Picture lower = Picture());	// lower: the lower screen's own; empty: the same one

	Action key(Key k);
	Action touchDown(float x, float y, double now);	// bottom screen, in 640x480 units
	Action touchMove(float x, float y, double now);
	Action touchUp(float x, float y, double now);
	// Time goes on: a finger held still long enough picks the tile up. With animate(true) things also hop, glide and
	// slide, and true means there is a next picture to draw; without it all is in its place at once.
	bool tick(double now);
	void animate(bool on) { live = on; }
	void rest(bool on) { still = on; }	// nobody looks (the screens are dimmed): the game's scene stands still
	int pace() const;			// tick is wanted again after so many thousandths of a second

	void drawTop(Canvas& c, const Status& s);
	void drawBottom(Canvas& c);
	// a widget's picture, colours multiplied: on its tile (face() is how big, for a canvas w wide), in its row of the card
	// with all of them (a square), and on the big card over the top screen (showWidth x showHeight) while it is chosen
	void face(const std::string& key, int w, int& fw, int& fh) const;
	int sizeOf(const std::string& key) const;			// as it is shown now
	Action resize(const std::string& key, int size);		// one that isn't put on keeps it for when it is
	static int showWidth(int w) { return (int)(452.f * w / 640) - 2 * (int)(23.f * w / 640); }
	static int showHeight(int w) { return (int)(270.f * w / 640) - 2 * (int)(23.f * w / 640); }
	void setFace(const std::string& key, Sprite picture);
	void setRow(const std::string& key, Sprite picture);
	void setShow(const std::string& key, Sprite picture);
	const std::vector<Item>& widgets() const { return kinds; }	// all there are
	bool has(const std::string& key) const;				// that tile is on the home screen
	bool setNews(const std::string& key, bool on);			// a small star on that tile; true: that is new
	bool picking() const { return pick >= 0; }			// the card with all widgets is up
	void pickWidgets();
	const Item* shown() const { return pick >= 0 ? &kinds[pick] : chosen(); }	// what the top screen is about
	std::vector<std::string> games() const;				// the keys of all games, also in folders
	std::vector<const Item*> every() const;				// and the games themselves, until the next setItems
	Sprite card(const Item& it, int size);			// what stands on the top screen for it
	bool reveal(const std::string& key);				// chooses it, its folder opened first
	bool banner() const { return !scene.empty(); }		// the top screen shows the game's own little scene
	// Stickers. One dropped on a free place is a tile like the others; anywhere else it belongs to the tile it is
	// nearest to and goes wherever that one goes. dressed: how each of them looks
	std::function<Dressed(const Stuck&)> dressed;
	void setStuck(std::vector<Stuck> all);		// before the first setItems
	const std::vector<Stuck>& stuck() const { return stickers; }
	static const int STICKERS = 60;			// so many at once: each is drawn again whenever something moves
	bool stick(const std::string& what, int look);	// a new one in the hand; false: it is full
	bool aim();					// choose one of those that are on (false: there is none here)
	bool sticking() const;				// one is in the hand, or being chosen
	const Hand& inHand() const { return *hand; }
	int aimedAt() const { return aimed; }		// the chosen one's id, 0 for none
	Action peel(const std::string& what);		// all of this kind come off (it is no more)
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
	std::vector<Item> kinds;		// every widget there is
	std::map<std::string, Sprite> faces, rowFaces, shows;
	std::set<std::string> news;		// the tiles with a star
	bool sizing = false;			// the finger has the chosen widget's corner
	float pullX = 0, pullY = 0;		// where that tile's other corner was then
	// where everything is, worked out again when a size or a place is another: the first slot of each tile, and whose
	// each slot is (-1 the wide tile, -2 nobody's)
	mutable std::vector<int> layFor, slots, owners;
	bool renewed = false;			// the big card has a new picture
	int pick = -1;				// the widgets' card: its chosen row
	int ask = -1, hover = -1;		// the card's chosen row; the folder a dragged game is over
	bool line = false;
	int gridRows = 3, onTool = -1;
	Picture wall, wallLow;
	int wallNo = 0;
	int sel = 0, nrows = 3, from = -1, rootSel = 0;
	int cell = -1;				// the place in a bigger tile the pad came in by: it goes on from there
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
	double restSince = -1;	// the same tile has been chosen since then
	bool rested = false;
	std::map<std::string, std::pair<float, float>> glide;	// how far a tile still is from its place

	// what is made once and copied: tiles by key, the ring and pictures by name
	std::map<std::string, Sprite> tiles;
	std::map<std::string, Picture> pics;
	std::string tilesFor, skyFor, topFor, lowFor, modelFor, titleFor;
	std::unique_ptr<Canvas> sky, low;
	std::shared_ptr<Sprite> model, before;
	std::unique_ptr<Sprite> title;
	// A 3DS game's own scene in place of the model. It is read and painted beside the menu (Fetch) once its tile has
	// been chosen for a moment, comes in, and moves for as long as the game is chosen; the game left, it is forgotten
	std::unique_ptr<Fetch> fetch;
	std::string scene, noScene;		// whose it is; a game found to have none
	float sceneFor = 0;			// seconds since it came
	double sceneAt = 0, sceneClock = 0, sceneAsked = 0;	// the moment of it; the last tick; the last picture asked for
	int sceneW = 0, sceneH = 0;		// how large it is on this screen
	bool sceneStep = false, sceneWaits = false, still = false;	// a new picture of it is there; another is to come
	bool sceneTick(double now);

	std::vector<Stuck> stickers;
	std::unique_ptr<Hand> hand;
	int aimed = 0;				// the one being chosen, by its id
	int cameFrom = -1;			// the place the one in hand had, -1: it was on a tile
	struct Lying { std::weak_ptr<const Layers> pic; float wide = 0, turn = 0; std::shared_ptr<const Sprite> sprite; };
	std::map<int, Lying> lying;		// each as it lies there, turned and resized once (sticker.h: turned())
	std::map<int, float> settling;		// seconds since each was let go
	struct Spot { float x, y, sx, sy; };	// (pixels: a tile's middle as it was just drawn, and how it was squashed)
	std::map<std::string, Spot> spots;
	Stuck* stuckOf(int id);
	const Stuck* stuckOf(int id) const { return const_cast<Home*>(this)->stuckOf(id); }
	Item stickerTile(const Stuck& s) const;
	bool where(const Stuck& s, float& x, float& y) const;	// its middle on the lower screen; false: not on this one
	std::vector<int> here() const;		// those on this screen, from left to right
	int stickerAt(float x, float y) const;	// its id, 0 for none
	bool freeAt(int slot) const;
	int landing(bool& big) const;		// the free place the one in hand would go to, -1 for none
	void grab(int id);
	Action letGo();
	Action takeOff();
	void putBack();
	void toPlace(int slot, bool big, const Stuck& s);
	void fromPlace(int i);
	Action hands(int did);
	Action aimKey(Key k);
	void drawStuck(Canvas& c, const std::string& on);	// what is on this tile, or with "" on all but the one in hand
	void drawHand(Canvas& c);

	int shape() const { return line ? 0 : nrows; }	// (its place in GRID)
	bool wide() const { return !line && !last.key.empty() && inside.empty(); }
	int sizeOf(const Item& it) const { return nrows == 1 ? std::min(it.size, 1) : it.size; }
	int spanX(int i) const { return i < 0 || (i < (int)list.size() && list[i].size) ? 2 : 1; }
	int spanY(int i) const { return i >= 0 && i < (int)list.size() && sizeOf(list[i]) == 2 ? 2 : 1; }
	float tileW(int i) const, tileH(int i) const;
	bool corner(float& x, float& y) const;	// of the chosen widget, to pull at
	bool lay() const;			// false: all are of one place, the plain rule does
	std::map<std::string, std::pair<float, float>> places() const;
	void slideFrom(const std::map<std::string, std::pair<float, float>>& was);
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
	void toggleWidget();
	Action donePicking();
	Action putInto(std::string where);
	const std::vector<Item>& contents(const std::string& name) const;

	std::string modelOf(const Item& it) const;
	const Picture& picture(const std::string& name);
	void colors(const Item& it, uint32_t& a, uint32_t& b);
	const Sprite& tile(const Item& it, float s);
	void drawLine(Canvas& c);
	std::string toolName(const std::string& key) const;
	Sprite wideTile(float s);
	Sprite toy(const Item& it, int size);
	void bubble(Canvas& c);
};

// a tile's colour at night: dark, but still that colour (how: 0 nothing of it, 1 all)
uint32_t atNight(uint32_t colour, float how);
// what the top screen of a game has besides, for the other pages that show one: how long it was played ("2 h 5 min"),
// and the soft shadow on the ground under it
std::string playTime(long seconds);
void groundShadow(Canvas& c);
// for the page of consoles, which draws tiles as these are: a tile in the two colours with a picture on it, size
// pixels wide and with room for its shadow round it (tileRoom); and the two colours that go with a picture
Sprite makeTile(const Sprite& inner, uint32_t a, uint32_t b, int w, int h, float s, int like = 0);	// (with the edge and the corners of one this big)
int tileRoom(float s);
Sprite makeRing(int w, int h, float s, int like = 0);
void colorsOf(const Picture& p, const std::string& name, uint32_t& a, uint32_t& b);

}
