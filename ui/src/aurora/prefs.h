// Starlight's own Settings: brightness and volume as sliders and four groups, each a short page of its own. (In
// BananaOS's menu, which has pages for the rest: sleep and the lid, and a tile for each of its groups.) It only says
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
	int zone = 0, sounds = 0, music = 0, look = 0;	// which of ZONES, SOUND_LEVELS, MUSIC and LOOKS
	int layout = 0, colour = 0;		// which of LAYOUTS and TINTS (look.h)
	bool wallpaper = false;
	bool streak = false;			// the days played in a row are shown
};

// the choices a press goes round: what is shown, and what settings.conf gets
struct Choice { const char* name; const char* value; };
const Choice ZONES[] = {{"UTC", "UTC0"}, {"Berlin", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"London", "GMT0BST,M3.5.0/1,M10.5.0"},
	{"New York", "EST5EDT,M3.2.0,M11.1.0"}, {"Los Angeles", "PST8PDT,M3.2.0,M11.1.0"}, {"Shanghai", "CST-8"}, {"Tokyo", "JST-9"}};
const Choice SOUND_LEVELS[] = {{"On", "on"}, {"Quiet", "quiet"}, {"Off", "off"}};
// (auto: the day song, or the evening one with the two dark looks)
const Choice MUSIC[] = {{"Auto", "auto"}, {"Day", "home"}, {"Evening", "evening"}, {"Bubbles", "bubbles"},
	{"Moonrise", "moonrise"}, {"Weekend", "weekend"}, {"Plaza", "plaza"}, {"Off", "off"}};
const Choice LOOKS[] = {{"Aurora", ""}, {"Cozy", "-cozy"}, {"Night", "-night"}, {"Clear", "-clear"}};
const Choice LAYOUTS[] = {{"Grid", "grid"}, {"One row", "row"}};
template <int N> int choiceOf(const Choice (&all)[N], const std::string& value)
{
	for (int i = 0; i < N; i++) if (value == all[i].value) return i;
	return 0;
}

struct Info	// how Wi-Fi and updates are, for their pages
{
	bool wifiOn = true, connected = false;
	int meet = -1;				// Meetwork: 1 on, 0 off, -1 there is none
	bool tv = false;			// the screen is being served to the network (Show on TV)
	std::string ssid, ip;
	std::string vpn = "off", vpnUrl, vpnIp;	// Tailscale: missing, off, starting, login (vpnUrl) or on (vpnIp)
	std::string version;			// the one running
	struct Package { std::string path, version; bool old = false; };	// old: not newer than the one running
	std::vector<Package> packages;		// the update files on the card
	std::string install;			// "", "starting", "writing 42%", "verifying", "done 1.2", "failed: why"
};

struct Change
{
	// Show: one of our pages opened, info wanted. Install: value is the package. Wifi: value 1 on, 0 off
	enum Type { None, Brightness, Volume, Sleep, Lid, Open, Close, Show, Wifi, Install, Restart, Speed, Zone, Sounds, Music, Look, Layout, Colour, NoWallpaper, Streak, Tv, Tailscale } type = None;
	int value = 0;
	std::string section;			// Open: the menu's group ("*": its grid of groups)
};

class Prefs
{
public:
	// own: the tiles of aurora-menu, which has no other menu's pages to open
	explicit Prefs(const std::string& assets, bool own = false);
	~Prefs();
	enum Page { Main, Wireless, Updates, Looks, Yours, Sleeping, System };	// (the last four only in aurora-menu)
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
	std::vector<Sprite> signs;	// the groups', at the size they are drawn in
	int sel = 0, drag = -1, pressed = -1, row = 0, armed = -1;
	Page at_ = Main;
	const bool own;
	struct Tile { const char* name; const char* section; };	// section "": done on this page
	std::vector<Tile> tiles;
	int at(float x, float y) const;
	// about: what it is, said on the top screen while it is chosen
	struct Row { std::string label, value; Change::Type type; int n; std::string about; };
	void slotOf(int i, float& x, float& y, float& w, float& h) const;
	void back();
	Change turn(Change::Type what);
	std::vector<Row> rows() const;
	Change choose(int which);
	int count() const { return 2 + (int)tiles.size(); }
	Change slide(int which, int percent);
	Change press(int which);
};

}
