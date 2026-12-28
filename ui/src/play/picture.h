// The game's picture and the menu's pages on two screens, with OpenGL ES. The core draws both of its screens into one
// texture; from there each goes to its panel.
#pragma once
#include <algorithm>
#include <string>
#include "../aurora/home.h"

namespace play {

// what there is to draw on: the console's panels (kms.cpp), or nothing but memory for a test on a PC (bare.cpp)
class Screens
{
public:
	int w = 0, h = 0;			// each panel
	virtual ~Screens() {}
	virtual bool open(std::string& err) = 0;	// OpenGL ES is ready then
	virtual void close() = 0;
	virtual void to(int i) = 0;		// what is drawn from now on goes to that panel (0: the upper one)
	virtual void flip() = 0;		// both pictures shown; waits for the ones before to be on the glass
	virtual bool read(int, aurora::Canvas&) { return false; }	// what the panel shows (tests)
};
Screens* consoleScreens(const std::string& top);
Screens* bareScreens(int w, int h);

struct Spot { float x, y, w, h; };
// where one of the 3DS's screens (0: the upper) is in a picture of both, 0..1 from the top left
inline Spot from(int screen) { return screen ? Spot{ .1f, .5f, .8f, .5f } : Spot{ 0, 0, 1, .5f }; }
// where it goes on a panel, in pixels: whole with bars, or as big as the panel with its sides cut (source follows)
inline Spot onto(int screen, int w, int h, bool fill, Spot& source)
{
	source = from(screen);
	const float shape = screen ? 320.f / 240 : 400.f / 240, panel = (float)w / h;
	if (fill && shape > panel * 1.001f)
	{
		const float part = panel / shape;
		source.x += source.w * (1 - part) / 2;
		source.w *= part;
		return { 0, 0, (float)w, (float)h };
	}
	const float tw = std::min((float)w, h * shape), th = tw / shape;
	return { (w - tw) / 2, (h - th) / 2, tw, th };
}

class Picture
{
public:
	bool open(std::string& err);
	void close();
	void size(int w, int h);		// of the core's picture
	unsigned target() const { return frame; }
	void game(Screens& s, bool fill);
	void pages(Screens& s, const aurora::Canvas* const page[2]);
	void grab(int screen, aurora::Canvas& out);	// a game screen as it is, any size

private:
	unsigned program = 0, corners = 0, texture = 0, depth = 0, frame = 0, page[2] = { 0, 0 };
	int W = 0, H = 0, pageW = 0, pageH = 0;
	int uFrom = -1, uTo = -1, uSize = -1, uEdges = -1;
	void draw(unsigned tex, const Spot& from, const Spot& to, int w, int h, bool upsideDown, int tw, int th);
};

}
