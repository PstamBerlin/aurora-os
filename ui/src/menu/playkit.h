// What the games on the Plaza share (lamps.cpp, treehouse.cpp): the buttons along the bottom, what somebody says, a few
// drawings, and reading a visitor out of a file.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include "../aurora/draw.h"
#include "../buddies/dances.h"
#include "../buddies/face.h"
#include "../near/meet.h"

namespace menu {
namespace playkit {

using namespace aurora;

const float BUTTON_Y = 392, BUTTON_H = 74;
const uint32_t RED = 0xffe2455b, GREEN = 0xff128a6d, BLUE = 0xff3f7fe8, AMBER = 0xffc27f00;	// the signs of A, Y, X and B

struct Quarter { float x, w; };
const Quarter FIVE[] = { { 16, 116 }, { 139, 116 }, { 262, 116 }, { 385, 116 }, { 508, 116 } },
	FOUR[] = { { 16, 146 }, { 170, 146 }, { 324, 146 }, { 478, 146 } }, THREE[] = { { 16, 198 }, { 221, 198 }, { 426, 198 } };
inline int hit(const Quarter* q, int n, float x, float y)
{
	if (y < BUTTON_Y || y >= BUTTON_Y + BUTTON_H) return -1;
	for (int i = 0; i < n; i++) if (x >= q[i].x && x < q[i].x + q[i].w) return i;
	return -1;
}

inline std::string slurp(const std::string& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
inline std::string hexOf(const std::string& s)
{
	std::string o;
	for (unsigned char c : s) { o += "0123456789abcdef"[c >> 4]; o += "0123456789abcdef"[c & 15]; }
	return o;
}
// a visitor as the file has them; "" if it isn't one
inline std::string bodyOf(const std::string& hex)
{
	if (hex.size() != 2 * meet::BODY || hex.find_first_not_of("0123456789abcdef") != std::string::npos) return "";
	std::string raw;
	for (size_t i = 0; i < hex.size(); i += 2) raw += (char)strtol(hex.substr(i, 2).c_str(), nullptr, 16);
	meet::Visitor v;
	return meet::read(raw, v, buddies::DANCES, buddies::NRARES) ? raw : "";
}
inline std::string face(const std::string& body) { return body.substr(0, meet::FACE_N); }

// what is written on the night sky is pale, whichever look the menu has
struct Pale
{
	const uint32_t ink = INK, sub = SUB, track = TRACK;
	Pale() { INK = 0xfff4f0ff; SUB = 0xffcfc6f2; TRACK = 0xff5a5290; }
	~Pale() { INK = ink; SUB = sub; TRACK = track; }
};

inline void ringOf(Pen& p, float x, float y, float r, uint32_t fill, float edge, uint32_t color) { p.box(x - r, y - r, 2 * r, 2 * r, r, fill, edge, color); }

inline void owl(Canvas& c, float x, float y, float size, bool awake)
{
	const float k = c.w / W;
	buddies::Brush b(c);
	b.place(x * k, y * k, size * k, size * k);
	b.move(-.34f, -.3f).line(-.4f, -.56f).line(-.1f, -.42f).line(.1f, -.42f).line(.4f, -.56f).line(.34f, -.3f).fill(0xff8a6fc4);
	b.oval(0, .04f, .4f, .48f).fill(0xff8a6fc4);
	b.oval(0, .2f, .25f, .27f).fill(0xffd9c9f7);
	for (int s : { -1, 1 })
	{
		if (awake) { b.oval(s * .17f, -.14f, .17f, .17f).fill(0xffffffff); b.oval(s * .17f, -.14f, .08f, .08f).fill(0xff1c1626); }
		else b.move(s * .17f - .13f, -.14f).bend(s * .17f, .02f, s * .17f + .13f, -.14f).stroke(.05f, 0xff2a2050);
	}
	b.move(-.06f, -.02f).line(.06f, -.02f).line(0, .09f).fill(0xffffb347);
}

inline void button(Art& art, Canvas& c, float bx, float bw, const char* sign, uint32_t color, const std::string& what, float size = 19)
{
	Pen p(c);
	const float k = c.w / W, wide = art.width(art.heavy, what, (int)(size * k + .5f)) / k + 38, x = bx + (bw - wide) / 2, y = BUTTON_Y + BUTTON_H / 2;
	p.box(bx, BUTTON_Y, bw, BUTTON_H, 24, CARD, 2, EDGE);
	p.box(x, y - 15, 30, 30, 15, color);
	art.text(c, art.heavy, sign, x + 15, y - 13, 18, 0xffffffff, 1);
	art.text(c, art.heavy, what, x + 37, y - 13, size, INK);
}

inline void bubble(Art& art, Canvas& c, const std::string& what, float x, float y)
{
	if (what.empty()) return;
	Pen p(c);
	const float k = c.w / W, wide = std::min(W - 40, art.width(art.heavy, what, (int)(21 * k + .5f)) / k + 40), left = std::max(20.f, std::min(W - 20 - wide, x - wide / 2));
	p.box(x + 2, y + 48, 13, 13, 6.5f, CARD, 2, ACCENT);
	p.box(x - 4, y + 63, 8, 8, 4, CARD, 2, ACCENT);
	p.box(left, y, wide, 45, 22, CARD, 2, ACCENT);
	art.text(c, art.heavy, what, left + wide / 2, y + 8, 21, INK, 1, wide - 26);
}

}
}
