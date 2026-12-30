// Starfolks: how a buddy looks. Every part is drawn here from curves, our own designs, so there are no pictures to
// load; the same drawings make the face file 3DS games use (res.h), so a game shows what the maker showed.
#pragma once
#include <functional>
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

// What a face shows for a while, whatever it was made with. Own: as it was made
enum class Mood { Own, Blink, Happy, Laugh, Sing, Wow, Sad, Cross, Love, Sleepy, Wink, Cool, Dizzy, Shy };
const int MOODS = 14;

// The layers a solid head is made of (solid.h), each a drawing of its own: the face without its skin, the hair in front,
// what hangs behind, the beard, the glasses. The middle of the head at 0,0, about 200 wide and 230 high
enum Layer { Features = 1, Crown = 2, Behind = 4, Beard = 8, Glasses = 16 };
void drawLayer(Brush& b, const Buddy& who, int layers, Mood mood = Mood::Own);
float faceY(float base, int y);	// where a part of the face is that somebody moved y down
// What a head with this hair needs to know of it: the two halves it is made of (what is behind, 0 to 10, and how it is cut
// in front, 0 to 11; see hairBack and hairFront), how far down it goes behind, and how low before the ear
struct HairCut { int behind, cut; float neck, side; };
HairCut hairCut(int hair);

// How one stands. pose: where the hands are, on their way from where they were (go: from 0 to 1). hop: up from the floor;
// lean: the head to one side, about -15 to 15; bob: the head down; all in units (a figure is 500 high). yaw: round itself,
// look and nod: the head alone, sway: the whole of them to one side on their feet, all in radians. In whole turns: flip head
// over heels (less than 0 backwards), roll like a wheel. From 0 to 1, or -1 to 1 where it has two sides: stride the left foot
// forward, squat, kick a leg to its side, split both of them
enum class Hand { Down, Up, Out, Clap, Low, High, Hip, Ahead, Flex, Cross, Chest, Head, Top, Back, Floor, Face, Side };
struct Pose { Hand left = Hand::Down, right = Hand::Down; };
struct Move
{
	Pose pose, was;
	float go = 1, hop = 0, lean = 0, bob = 0, yaw = 0, look = 0, nod = 0, flip = 0, stride = 0;
	float sway = 0, roll = 0, squat = 0, kick = 0, split = 0;
	bool blink = false;
	Mood mood = Mood::Own;
	float time = 0;		// (seconds: what floats round their head moves with it)
	// Wooden things in their hands: Sword in the right one, Shield on the left. blade: which way it points, 0 up, pi/2 ahead
	enum { Sword = 1, Shield = 2 };
	int holds = 0;
	float blade = 0;
};
struct Dancer { const Buddy* who; float x, y, h; Move m; };	// the feet's middle, how high a figure is (640x480 units)
// Several at once. make: how many may be made ready now if they aren't yet; returns whether all are there
// floor: their shadows on it. behind: done when they are painted but not put down yet, for something that is behind them and
// was painted meanwhile. before: done just before each of them is put down (which one), for what stands between them
bool drawBuddies(aurora::Canvas& c, const std::vector<Dancer>& all, int make = 1, bool floor = true, const std::function<void()>& behind = {}, const std::function<void(size_t)>& before = {});
// one in a box w x h whose top left is x,y
void drawBuddy(aurora::Canvas& c, const Buddy& who, float x, float y, float w, float h, const Move& m = Move());
// only the head, filling a square. paint false: only if it has been painted before; returns whether it is there
bool drawPortrait(aurora::Canvas& c, const Buddy& who, float x, float y, float size, bool paint = true, bool whole = false);	// (whole: all of them)

}
