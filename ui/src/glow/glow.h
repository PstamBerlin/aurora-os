// Glow, Starlight's own 3D engine. It needs no graphics chip and nobody else's code: things are made of curved surfaces,
// and the processor paints them itself, in the light of a cartoon. A picture is made in four steps:
//   what the sun sees (so that a hat shades the face under it), the painting itself with a clear soft-edged shade, a thin
//   line where one thing ends in front of another, and last four points made into one, for smooth edges.
// It is for small pictures of a few round things; it knows nothing of who they are (buddies/solid.cpp does).
// Lengths are the thing's own units; x to the right, y down, z towards us.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace glow {

const float PI = 3.14159265f;

struct V { float x = 0, y = 0, z = 0; };
inline V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V operator*(V a, float t) { return { a.x * t, a.y * t, a.z * t }; }
inline V cross(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline V unit(V a) { const float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); return l > 1e-6f ? a * (1 / l) : V{ 0, 0, 1 }; }
inline float clamp(float v, float a, float b) { return std::max(a, std::min(b, v)); }
inline float smooth(float a, float b, float v) { v = clamp((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }

// a drawing: x0,y0 is its top left in units, fine its pixels for one unit; its colours multiplied by how solid they are
struct Sheet
{
	int w = 0, h = 0;
	float x0 = 0, y0 = 0, fine = 1;
	std::vector<uint32_t> px;
	bool empty() const { return px.empty(); }
	uint32_t near(float u, float v) const
	{
		const int x = (int)u, y = (int)v;
		return u < 0 || v < 0 || x >= w || y >= h ? 0 : px[(size_t)y * w + x];
	}
	uint32_t at(float u, float v) const	// between four pixels
	{
		const int fx = (int)(u * 256 - 128 + 65536) - 65536, fy = (int)(v * 256 - 128 + 65536) - 65536, x = fx >> 8, y = fy >> 8;
		if (x < 0 || y < 0 || x + 1 >= w || y + 1 >= h) return 0;
		const uint32_t* p = &px[(size_t)y * w + x];
		const uint32_t a = p[0], b = p[1], c = p[w], d = p[w + 1];
		if (a == b && b == c && c == d) return a;
		const uint32_t s = (uint32_t)(fx & 255), t = (uint32_t)(fy & 255);
		auto two = [](uint32_t p, uint32_t q, uint32_t t) {
			return ((((p & 0xff00ff) * (256 - t) + (q & 0xff00ff) * t) >> 8) & 0xff00ff) | (((p >> 8 & 0xff00ff) * (256 - t) + (q >> 8 & 0xff00ff) * t) & 0xff00ff00u);
		};
		return two(two(a, b, s), two(c, d, s), t);
	}
	float solid(float x, float y) const { return (float)(near((x - x0) * fine, (y - y0) * fine) >> 24) / 255; }
};

// a point of the skin: where, which way it looks, where on its drawing, and a shadow that always lies there
struct Corner { V p, n; float u = 0, v = 0, dim = 0; };
enum class Skin { Plain, Over, Cut, Glass };	// one colour; a drawing on it; only where the drawing is; see-through
struct Mesh
{
	std::vector<Corner> c;
	std::vector<int> t;
	Skin skin = Skin::Plain;
	uint32_t color = 0;
	const Sheet* sheet = nullptr;
	float gloss = .2f;
	bool both = false;	// seen from inside too
	float shine = 0;	// a band of light round it, as on brushed hair
};

// rows x cols points that make a surface, seen from the side they turn to us when the rows go down and the columns to the
// right. ring: the last column meets the first
void surface(Mesh& m, std::vector<Corner> g, int rows, int cols, bool ring);
void seam(Mesh& m, int rows, int cols);	// two halves of one thing meet at the sides: there they look the same way
void ball(Mesh& m, V o, V r, int rows = 9, int cols = 14);

// a round tube from a over b's pull to c, as thick as thick(t) says for t from 0 to 1, both ends round
template <class F> void tube(Mesh& m, V a, V b, V c, F thick, int steps = 9, int cols = 10)
{
	std::vector<Corner> g;
	V side = { 0, 0, 1 };
	const int rows = steps + 5;
	for (int j = 0; j < rows; j++)
	{
		const float t = clamp((j - 2) / (float)steps, 0, 1), u = 1 - t;
		const V o = a * (u * u) + b * (2 * u * t) + c * (t * t), d = unit((b - a) * (2 * u) + (c - b) * (2 * t));
		const V e = unit(cross(d, side));
		side = unit(cross(e, d));
		const float r = thick(t), end = j < 2 ? j ? -.7f : -1.f : j > rows - 3 ? j < rows - 1 ? .7f : 1.f : 0, wide = r * std::sqrt(std::max(0.f, 1 - end * end));
		for (int i = 0; i < cols; i++)
		{
			const float w = 2 * PI * i / cols;
			Corner q;
			q.p = o + d * (end * r) + side * (wide * std::cos(w)) + e * (wide * std::sin(w));
			g.push_back(q);
		}
	}
	surface(m, std::move(g), rows, cols, true);
}
inline void tube(Mesh& m, V a, V b, V c, float r0, float r1, int steps, int cols) { tube(m, a, b, c, [=](float t) { return r0 + (r1 - r0) * t; }, steps, cols); }

struct Turn { float m[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; V operator()(V a) const { return { m[0] * a.x + m[1] * a.y + m[2] * a.z, m[3] * a.x + m[4] * a.y + m[5] * a.z, m[6] * a.x + m[7] * a.y + m[8] * a.z }; } };
inline Turn operator*(const Turn& a, const Turn& b) { Turn o; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { o.m[i * 3 + j] = 0; for (int k = 0; k < 3; k++) o.m[i * 3 + j] += a.m[i * 3 + k] * b.m[k * 3 + j]; } return o; }
inline Turn about(float a) { const float c = std::cos(a), s = std::sin(a); Turn t; t.m[0] = c; t.m[2] = s; t.m[6] = -s; t.m[8] = c; return t; }	// to the side
inline Turn over(float a) { const float c = std::cos(a), s = std::sin(a); Turn t; t.m[4] = c; t.m[5] = -s; t.m[7] = s; t.m[8] = c; return t; }	// head over heels
inline Turn tilt(float a) { const float c = std::cos(a), s = std::sin(a); Turn t; t.m[0] = c; t.m[1] = -s; t.m[3] = s; t.m[4] = c; return t; }

inline uint32_t blended(uint32_t a, uint32_t b, uint32_t t)	// t of 256
{
	return ((((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8) & 0xff00ff) | (((a & 0xff00) * (256 - t) + (b & 0xff00) * t) >> 8 & 0xff00);
}

// how a thing stands in front of us: turned about middle, made bigger or smaller and then moved
struct Place { Turn turn; V middle, to; float size = 1; };

// how much room it takes there, in units from the origin: b is left, top, right, bottom and gets as big as it has to be
void room(const Mesh& m, const Place& p, float b[4]);

// a finished picture: where its top left is from the origin, in pixels, and its colours (see-through ones not multiplied)
struct Picture { int x = 0, y = 0, w = 0, h = 0; std::vector<uint32_t> px; };

// How much is done for a picture. 0: everything; 1: nothing shades anything else; 2: one point for each pixel as well.
// With automatic on, the engine goes a step down by itself when pictures take longer than a handheld has time for, and up
// again when there is plenty (what() tells it)
extern bool automatic;
int quality();
void setQuality(int q);
void took(double milliseconds);	// how long all the pictures of one frame took

// One picture. The things are told first and painted at the end, all together: they have to stay where they are until then
class Scene
{
public:
	// w x h pixels, k of them for one unit, the origin at ox, oy
	// only: how much is done, whatever is set for all (-1: that); sharp: how fine the sun's picture may be
	Scene(int w, int h, float k, float ox, float oy, int only = -1, int sharp = 256);
	void add(const Mesh& m, const Place& p, const Sheet* other = nullptr);	// other: another drawing instead of its own
	void paint(Picture& out);

private:
	struct Seen { float x, y, z, u, v, l, g, s, t, d; };	// on the picture; its drawing; light and gloss; as the sun sees it
	struct Thing { const Mesh* m; const Sheet* sheet; size_t first; };
	int fine, w, h;			// fine: points for one pixel, each way
	float k, ox, oy;
	std::vector<Seen> seen;
	std::vector<Thing> things;
	std::vector<uint32_t> px;	// 0: nothing there
	std::vector<float> z, sun;	// how near to us, and how near to the sun
	int x0, y0, x1, y1;		// what was painted
	bool shades;
	int sharp;
	int sees = 0;			// the sun's picture, each way
	void lookFromSun();
	float lit(float s, float t, float d) const;	// 0 in the shade of something else, 1 in the light
	void contours();
	template <Skin K> void triangle(const Mesh& m, const Sheet* sheet, const Seen& a, const Seen& b, const Seen& c, float area);
};

}
