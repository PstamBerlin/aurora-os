// Aurora OS's 3DS player, the part with no hardware in it: a game's settings, where the two 3DS screens go on the two
// panels, and the pause menu in the Aurora look. host.cpp runs the emulator core and puts it all on the handheld.
#pragma once
#include <memory>
#include <string>
#include "../aurora/home.h"

namespace aurora { struct Art; }

namespace threeds {

struct Settings		// kept for each game: banana/aurora-3ds/<game>.conf
{
	int resolution = 1;	// 1 to 3 times the 3DS's own
	bool fast = false;	// as fast as it goes
	bool fill = false;	// the top screen stretched over the whole panel
	bool swap = false;	// the 3DS's bottom screen on the top panel
	int slot = 1;		// of 5 save states
	void load(const std::string& file);
	bool save(const std::string& file) const;
};

struct Rect { int x, y, w, h; };	// y from the bottom, as OpenGL counts
// the core draws both screens into one picture of 400 x 480 (times the resolution): the upper screen above, the
// lower one (320 wide) centred below
Rect source(bool lower, int frameW, int frameH);
Rect place(bool lowerScreen, bool fill, int panelW, int panelH);
// a finger on the bottom panel (0..1) as the core's pointer (-0x7fff..0x7fff over its whole picture)
void pointer(float x, float y, int& px, int& py);

enum class Do { Nothing, Resume, SaveState, LoadState, Changed, Quit };

class Pause
{
public:
	Pause(const std::string& assets, Settings& settings);
	~Pause();
	void open();
	Do key(aurora::Key k);
	Do tap(float x, float y);	// bottom screen, in 640x480 units
	void say(const std::string& what) { message = what; }
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const std::string& game, const aurora::Status& s);
	int row() const { return pick; }

private:
	std::unique_ptr<aurora::Art> art;
	Settings& set;
	std::string message;
	int pick = 0;
	Do choose(int row, int way);
};

}
