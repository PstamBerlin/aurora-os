// The page that shows the picture the visitors' pieces make: the whole of it over both screens, the places that are
// still missing, and what to do with it once it is whole.
#pragma once
#include <memory>
#include <string>
#include "../aurora/sprite.h"
#include "../near/pieces.h"

namespace menu {

class Gallery
{
public:
	enum class Wish { None, Wallpaper };

	Gallery(const std::string& assets);
	~Gallery();
	// picture: which one, -1 for the one still being collected; fresh: its piece that just came, shown arriving
	void open(const meet::Album& all, int picture = -1, int fresh = -1);
	int picture() const { return shown; }
	static const char* title(int picture);
	static std::string file(const std::string& assets, int picture, bool lower);	// one half of it
	bool key(aurora::Key k);		// false: B, the page is left
	bool tap(float x, float y);		// 640x480 units on the lower screen; false: never (kept like the other pages)
	bool tick(double now);			// true: draw again
	Wish wish();				// what was asked for, once; then None again
	void made(bool ok);			// what became of it: only then the page says that it is the wallpaper
	const aurora::Picture& half(bool lower) const { return lower ? picBottom : picTop; }
	void stale() { stampTop = stampBottom = "?"; }	// another page was drawn over it
	bool moving() const { return fresh >= 0 && !after; }	// (a piece is arriving)
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);

private:
	std::string assets;
	std::unique_ptr<aurora::Art> art;
	meet::Album album;
	meet::Pieces pieces;		// of the one that is shown
	int shown = 0;
	float nameX = 0, nameW = 0;	// the pill with its name: a tap there shows the next one
	int fresh = -1;			// the piece shown arriving, -1 for none
	bool pills = true;		// the pills are on (A hides them, so that the picture is seen alone)
	bool said = false;		// the wallpaper line stands in the upper pill
	bool asked = false;		// the wish was made and not taken yet
	bool dirty = false;		// a key changed something
	bool loaded = false;		// the picture over both screens was read
	bool after = false;		// the one true tick after the arriving is over was given
	double start = -1, now = 0;	// when time began (the first tick after open); the last tick
	std::string stampTop, stampBottom;	// what each screen was last drawn from
	aurora::Picture picTop, picBottom;	// read as the page opens, let go as it is left
	float askX = 0, askY = 0, askW = 0, askH = 0;	// the lower right pill with its sign, where a tap is a Y

	float since() const { return (float)(start < 0 ? 0 : now - start); }
	std::string arrival() const;	// how far the arriving piece is, in steps small enough for the eye; "": none, or over
	std::string line(const aurora::Status& s) const;	// the one line of the upper screen, "" for none
	void loadPictures();
	void turn(int by);
	// one screen, the pieces from..from+7: drawn again only when something on it changed, else it is left as it is
	void screen(aurora::Canvas& c, const aurora::Picture& pic, int from, std::string& stamp, const aurora::Status* s);
	void cover(aurora::Canvas& c, int at, float size, float seen);	// over the place of a missing piece; size, seen: 0 to 1
	void ring(aurora::Canvas& c, int at, float seen);		// the gold light round a new one
	float wide(const aurora::Canvas& c, const std::string& text);	// words in units
	void pill(aurora::Canvas& c, float x, float y, float w);
	void words(aurora::Canvas& c, const std::string& text, float x, float cy, float size, uint32_t ink, int align, float max = 0);
};

}
