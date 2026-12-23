// Aurora OS's own Settings: brightness and volume as sliders, sleep and the lid, and a tile for each of the other
// groups, which open the menu's own pages until ours do them. It only says what was chosen: the menu changes it.
#pragma once
#include <memory>
#include <string>
#include "home.h"

namespace aurora {

struct Values
{
	int brightness = 50, volume = -1;	// percent; volume -1: no sound card to ask
	int sleepMinutes = 10;			// 0: never
	bool lidSleeps = true;
};

struct Change
{
	enum Type { None, Brightness, Volume, Sleep, Lid, Open, Close } type = None;
	int value = 0;
	std::string section;			// Open: the menu's group ("*": its grid of groups)
};

class Prefs
{
public:
	explicit Prefs(const std::string& assets);
	~Prefs();
	Values values;
	void open() { sel = 0; drag = pressed = -1; }
	Change key(Key k);
	Change touchDown(float x, float y);	// bottom screen, in 640x480 units
	Change touchMove(float x, float y);
	Change touchUp(float x, float y);
	void drawTop(Canvas& c, const Status& s);
	void drawBottom(Canvas& c);
	int selected() const { return sel; }	// 0 brightness, 1 volume, then the tiles
private:
	std::unique_ptr<Art> art;
	int sel = 0, drag = -1, pressed = -1;
	Change slide(int which, int percent);
	Change press(int which);
};

}
