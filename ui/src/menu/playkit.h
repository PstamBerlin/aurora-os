// What the games on the Plaza share (lamps.cpp, treehouse.cpp, marbles.cpp): the buttons along the bottom, what somebody says, a few
// drawings, and reading a visitor out of a file.
#pragma once
#include <algorithm>
#include <cmath>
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

// the animals that play along when there are too few visitors
enum Animal { Owl, Cat, Rabbit, Bear, Fox, Mouse, Frog, Hedgehog, ANIMALS };
const char* const ANIMAL[ANIMALS] = { "The owl", "The cat", "The rabbit", "The bear", "The fox", "The mouse", "The frog", "The hedgehog" };

// an animal's face, size high
inline void beast(Canvas& c, int kind, float x, float y, float size)
{
	if (kind == Owl) { owl(c, x, y, size * .95f, true); return; }
	static const uint32_t FUR[ANIMALS] = { 0, 0xfff0a25a, 0xffe9e2ee, 0xffa0694a, 0xffef7b3c, 0xffb3b1c4, 0xff6cc46a, 0xff8b6248 }, PALE[ANIMALS] = { 0, 0xffffe6c9, 0xffffffff, 0xffe6c3a3, 0xfffff3e6, 0xffeceaf4, 0xffd9f5c9, 0xfff3d9bb };
	const uint32_t fur = FUR[kind], pale = PALE[kind], ink = 0xff2a2030;
	const float k = c.w / W;
	buddies::Brush b(c);
	b.place(x * k, y * k, size * k, size * k);
	if (kind == Hedgehog)
	{
		for (int i = 0; i <= 26; i++) { const float a = 3.3f + i * (5.85f - 3.f) / 26 - .1f, r = i & 1 ? .52f : .4f; if (i) b.line(r * std::cos(a), .05f + r * std::sin(a)); else b.move(r * std::cos(a), .05f + r * std::sin(a)); }
		b.line(.4f, .2f).line(-.4f, .2f).fill(0xff5b3f31);
	}
	for (int s : { -1, 1 })
	{
		if (kind == Cat || kind == Fox) { b.move(s * .1f, -.3f).line(s * .36f, -.52f).line(s * .4f, -.08f).fill(fur); b.move(s * .2f, -.27f).line(s * .33f, -.41f).line(s * .35f, -.15f).fill(kind == Fox ? 0xff5a3326 : 0xffffb9b0); }
		if (kind == Rabbit) { b.oval(s * .15f, -.4f, .09f, .25f).fill(fur); b.oval(s * .15f, -.38f, .045f, .17f).fill(0xffffb9c6); }
		if (kind == Bear) { b.oval(s * .29f, -.26f, .13f, .13f).fill(fur); b.oval(s * .29f, -.26f, .07f, .07f).fill(pale); }
		if (kind == Mouse) { b.oval(s * .3f, -.24f, .18f, .18f).fill(fur); b.oval(s * .3f, -.24f, .11f, .11f).fill(0xffffc3cc); }
		if (kind == Frog) { b.oval(s * .2f, -.24f, .14f, .14f).fill(fur); }
	}
	b.oval(0, .05f, .4f, .35f).fill(kind == Hedgehog ? pale : fur);
	if (kind == Fox) for (int s : { -1, 1 }) b.move(0, .4f).bend(s * .42f, .36f, s * .39f, .06f).bend(s * .16f, .06f, 0, .4f).fill(pale);
	else if (kind != Hedgehog) b.oval(0, .19f, kind == Frog ? .3f : .2f, .15f).fill(pale);
	for (int s : { -1, 1 })
	{
		const float ex = s * (kind == Frog ? .2f : .16f), ey = kind == Frog ? -.25f : -.02f;
		if (kind == Frog) b.oval(ex, ey, .09f, .09f).fill(0xffffffff);
		b.oval(ex, ey, .05f, .06f).fill(ink);
		b.oval(ex - .015f, ey - .02f, .017f, .017f).fill(0xffffffff);
		if (kind != Fox) b.oval(s * .26f, .14f, .055f, .035f).fill(0x66ff7d8c);
	}
	if (kind != Frog) b.oval(0, .12f, .055f, .04f).fill(kind == Rabbit || kind == Mouse || kind == Cat ? 0xffff8c9c : ink);
	b.move(-.09f, .2f).bend(0, .28f, .09f, .2f).stroke(.03f, ink);
}

// and the whole of it, standing: x and y its feet
inline void creature(Canvas& c, int kind, float x, float y, float size, float hop, bool cheers)
{
	static const uint32_t FUR[ANIMALS] = { 0xff8a6fc4, 0xfff0a25a, 0xffe9e2ee, 0xffa0694a, 0xffef7b3c, 0xffb3b1c4, 0xff6cc46a, 0xff8b6248 };
	const float k = c.w / W;
	buddies::Brush b(c);
	const auto still = b.m;
	b.place(x * k, y * k, size * k, size * k);
	b.oval(0, 0, .3f, .05f).fill(0x40150f30);
	b.m = still;
	b.place(x * k, (y - hop) * k, size * k, size * k);
	for (int s : { -1, 1 })
	{
		b.oval(s * .13f, -.03f, .1f, .05f).fill(mix(FUR[kind], 0xff1b1350, .25f));
		b.move(s * .19f, -.33f).line(s * (cheers ? .36f : .29f), cheers ? -.5f : -.16f).stroke(.09f, FUR[kind]);
	}
	b.oval(0, -.22f, .22f, .22f).fill(FUR[kind]);
	b.oval(0, -.2f, .13f, .15f).fill(0x70ffffff);
	beast(c, kind, x, y - hop - size * .66f, size * .66f);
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
