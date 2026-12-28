// Starfolks: how a buddy looks. Every part is drawn here from curves, our own designs, so there are no pictures to
// load; the same drawings make the face file 3DS games use (res.h), so a game shows what the maker showed.
#pragma once
#include <vector>
#include "../aurora/home.h"
#include "buddy.h"

namespace buddies {

struct Point { float x, y; };

// A shape made of curves, filled or drawn as a line, its edges smooth. The matrix places it on the canvas.
class Brush
{
public:
	explicit Brush(aurora::Canvas& c) : c(c) {}
	struct Matrix { float a = 1, b = 0, c = 0, d = 1, x = 0, y = 0; };
	Matrix m;
	bool raw = false;	// the colours put down as they are, see-through kept (the pictures for games), not blended
	bool flat = false;		// hair and beards without the light: only their outline is wanted

	Brush& move(float x, float y);
	Brush& line(float x, float y);
	Brush& curve(float x1, float y1, float x2, float y2, float x, float y);
	Brush& bend(float x1, float y1, float x, float y);	// one control point
	Brush& oval(float x, float y, float rx, float ry);
	Brush& box(float x, float y, float w, float h, float r);
	Brush& smooth(const std::vector<Point>& p, bool closed);	// a curve through all of them
	void fill(uint32_t color);				// and the shape is forgotten
	void stroke(float width, uint32_t color);
	Brush& thick(float width);				// the line becomes a shape of its own
	// The shape as a round body in soft light from the upper left. flat: 1 as thick as it is wide, more is flatter;
	// gloss: how much it shines, 0..1; round: how much of the head's own roundness it takes, for what lies on it
	void puff(uint32_t color, float flat, float gloss, float round = 0);
	void lay(uint32_t color, float round = 0, float gloss = .6f);	// the same for hair, or filled when all is to be flat
	void shade(uint32_t color, float blur);			// the shape's soft shadow, on what was last puffed only
	// between gather(true) and gather(false) nothing is painted; what was laid is then one shape, for the shadow of it all
	void gather(bool on) { gathering = on; if (on) kept.clear(); else parts = std::move(kept); }
	void clear() { parts.clear(); }
	const std::vector<Point>& outline() const { return parts.front(); }

	Matrix place(float x, float y, float sx, float sy, float turn = 0);	// moves on from here; returns what it was

private:
	aurora::Canvas& c;
	std::vector<std::vector<Point>> parts;
	void paint(const std::vector<std::vector<Point>>& p, uint32_t color);
	struct Mask { int x = 0, y = 0, w = 0, h = 0; std::vector<float> a; };	// how much of each pixel is covered, 0..1
	template <class F> void raster(const std::vector<std::vector<Point>>& p, F give);
	Mask mask(int border);
	void put(uint32_t& d, uint32_t color, float o) const;
	bool gathering = false;
	std::vector<std::vector<Point>> kept;
	Mask under;	// what the last puff covered
};

// the colours to choose from
extern const uint32_t SKIN[SKINS], HAIR_COLOR[HAIR_COLORS], EYE_COLOR[EYE_COLORS], LIP[MOUTH_COLORS], GLASS_COLOR[GLASS_COLORS], SHIRT[SHIRTS];
extern const char* const SHIRT_NAME[SHIRTS];

// one part alone, in a box from -1 to 1. side: -1 the left one, 1 the right one
struct EyeInk { uint32_t line = 0xff1c1626, white = 0xffffffff, iris = 0xff1c1626, shine = 0xffffffff; };
void drawEye(Brush& b, int kind, int side, const EyeInk& ink);
void drawBrow(Brush& b, int kind, int side, uint32_t color);
struct MouthInk { uint32_t line = 0xff5a2230, upper = 0xffc8505a, lower = 0xffe0707a, teeth = 0xffffffff, inside = 0xff5a2230; };
void drawMouth(Brush& b, int kind, const MouthInk& ink);
void drawNose(Brush& b, int kind, uint32_t line);
void drawMustache(Brush& b, int kind, uint32_t color);
void drawGlasses(Brush& b, int kind, uint32_t color, uint32_t lens);
MouthInk mouthInk(int color);

// pieces of the head alone, in the head's own measure, for the games' face file (res.cpp)
void drawHair(Brush& b, int hair, bool front, uint32_t color);	// the part before the head, or the part behind it
void drawMarks(Brush& b, int wrinkles, int makeup, uint32_t skin);
void drawBeardOf(Brush& b, int beard, uint32_t color);
std::vector<Point> headOutline(int face, float grow = 0);	// from the chin round to the chin

// The head, looking at us: middle of the face at 0,0, about 200 wide and 230 high; hair reaches further
void drawHead(Brush& b, const Buddy& who, bool blink = false);
// head and body in a box w x h whose top left is x,y (640x480 units)
void drawBuddy(aurora::Canvas& c, const Buddy& who, float x, float y, float w, float h, bool blink = false, float bob = 0);
// One that dances, the same way, with the feet's middle at x and the floor at y. hop: up from the floor; lean: the head
// to one side; both in the units of the drawing (500 high). paint false: only if this pose has been painted before
enum class Pose { Rest, ArmsUp, LeftUp, RightUp, Clap, PumpLeft, PumpRight };	// (Pump: both fists in front, one higher)
// turn: head over heels, 1 is all the way round; slim: from 1 (facing us) over 0 to -1, for one that spins
struct Move { Pose pose = Pose::Rest; float hop = 0, lean = 0, bob = 0; bool blink = false; float turn = 0, slim = 1; };
bool drawDancer(aurora::Canvas& c, const Buddy& who, float x, float y, float h, const Move& m, bool paint = true);
// only the head, filling a square. paint false: only if it has been painted before; returns whether it is there
bool drawPortrait(aurora::Canvas& c, const Buddy& who, float x, float y, float size, bool paint = true);

}
