// Aurora OS's own Settings: brightness and volume as sliders, sleep and the lid, and a tile for each of the other
// groups; Wi-Fi and Updates have pages of ours, the rest open the menu's own until ours do them. It only says
// what was chosen: the menu changes it, and tells us how things are (info).
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "home.h"

namespace aurora {

struct Values
{
	int brightness = 50, volume = -1;	// percent; volume -1: no sound card to ask
	int sleepMinutes = 10;			// 0: never
	bool lidSleeps = true;
	bool fast = false;			// games on the fastest clock
};

struct Info	// how Wi-Fi and updates are, for their pages
{
	bool wifiOn = true, connected = false;
	std::string ssid, ip;
	std::string version;			// the one running
	struct Package { std::string path, version; bool old = false; };	// old: not newer than the one running
	std::vector<Package> packages;		// the update files on the card
	std::string install;			// "", "starting", "writing 42%", "verifying", "done 1.2", "failed: why"
};

struct Change
{
	// Show: one of our pages opened, info wanted. Install: value is the package. Wifi: value 1 on, 0 off
	enum Type { None, Brightness, Volume, Sleep, Lid, Open, Close, Show, Wifi, Install, Restart, Speed } type = None;
	int value = 0;
	std::string section;			// Open: the menu's group ("*": its grid of groups)
};

class Prefs
{
public:
	// own: the tiles of aurora-menu, which has no other menu's pages to open
	explicit Prefs(const std::string& assets, bool own = false);
	~Prefs();
	enum Page { Main, Wireless, Updates };
	Values values;
	Info info;
	Page page() const { return at_; }
	bool installing() const;	// being written: nothing leaves the page
	void open() { sel = row = 0; drag = pressed = armed = -1; at_ = Main; }
	Change key(Key k);
	Change touchDown(float x, float y);	// bottom screen, in 640x480 units
	Change touchMove(float x, float y);
	Change touchUp(float x, float y);
	void drawTop(Canvas& c, const Status& s);
	void drawBottom(Canvas& c);
	int selected() const { return sel; }	// 0 brightness, 1 volume, then the tiles
private:
	std::unique_ptr<Art> art;
	int sel = 0, drag = -1, pressed = -1, row = 0, armed = -1;
	Page at_ = Main;
	const bool own;
	struct Tile { const char* name; const char* section; };	// section "": done on this page
	std::vector<Tile> tiles;
	int at(float x, float y) const;
	struct Row { std::string label, value; Change::Type type; int n; };
	std::vector<Row> rows() const;
	Change choose(int which);
	int count() const { return 2 + (int)tiles.size(); }
	Change slide(int which, int percent);
	Change press(int which);
};

}
