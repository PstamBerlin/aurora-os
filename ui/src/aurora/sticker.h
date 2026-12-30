// Stickers: how one is drawn on whatever is there, turned and at any size, and the hand that moves, turns and resizes
// it. What there is to stick on and how each of them looks comes from the menu (src/menu/stickers.h); the home screen
// and a Starfolk's card only know the few numbers kept here.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "draw.h"

namespace aurora {

const int DRESSES = 4;		// the looks each of them has: a thin rim, puffy, between the two, a round button badge
const char* const DRESS_NAMES[DRESSES] = { "Clear", "Puffy", "Mix", "Badge" };
const float STICKER_ROOM = 288 / 256.f;	// (its picture is a little larger than it is: the shadow is in it)

struct Stuck
{
	int id = 0;
	std::string what;	// which sticker
	int look = 0;
	std::string on;		// the tile it is on (its key, "@wide" for the wide one), a Starfolk's card, "" for a place of its own
	// from that tile's middle, and how big: 1 is as much as a tile. turn: in radians
	float x = 0, y = 0, size = 1, turn = 0;
};

// One ready to be drawn, whole and in two smaller sizes: made small in one step it would flicker
struct Layers { Sprite full, half, quarter; };
struct Dressed
{
	std::shared_ptr<const Layers> pic;	// nothing: there is no such sticker (any more)
	std::string name;
	bool rare = false;
	uint32_t light = 0xffefeaff, strong = 0xffb9a9f7;
};

inline Sprite halved(const Sprite& s)
{
	Sprite out(s.w / 2, s.h / 2);
	for (int y = 0; y < out.h; y++)
		for (int x = 0; x < out.w; x++)
		{
			const uint32_t* p = &s.px[(size_t)y * 2 * s.w + x * 2];
			const uint32_t q[4] = { p[0], p[1], p[s.w], p[s.w + 1] };
			uint32_t rb = 0x20002, ga = 0x20002;
			for (uint32_t v : q) { rb += v & 0xff00ff; ga += v >> 8 & 0xff00ff; }
			out.px[(size_t)y * out.w + x] = (rb >> 2 & 0xff00ff) | (ga >> 2 & 0xff00ff) << 8;
		}
	return out;
}

// the rare ones' foil: five colours that go over into each other, and a bright line between two of them
inline const uint32_t* foilColours()
{
	static const std::vector<uint32_t> all = []
	{
		const uint32_t c[5] = { 0xffff5fa8, 0xffffd44f, 0xff6fe08a, 0xff4fc3ff, 0xffb07cff };
		std::vector<uint32_t> v(256);
		for (int i = 0; i < 256; i++)
		{
			const float t = i / 256.f * 5;
			const float glint = std::max(0.f, 1 - std::fabs(i - 128.f) / 14.f);
			v[(size_t)i] = mix(mix(c[(int)t], c[((int)t + 1) % 5], t - (int)t), 0xffffffff, glint * .85f);
		}
		return v;
	}();
	return all.data();
}

// foil over one pixel: most where it is light, hardly any where it is dark, or a small one loses its face
inline uint32_t foiled(uint32_t q, uint32_t colour)
{
	const int light = (int)std::max(q >> 16 & 255, std::max(q >> 8 & 255, q & 255)), w = 8 + light * 88 / 255;
	return dimmed(q, 256 - w) + dimmed(colour, (int)(q >> 24) * w >> 8);
}

// Its middle at cx, cy and w pixels wide; squashed by sx and sy the way the screen stands, whatever its turn. foil: how
// far the colours have run over a rare one, less than 0 for any other.
inline void stamp(Canvas& c, const Layers& of, float cx, float cy, float w, float turn, float sx = 1, float sy = 1, float alpha = 1, float foil = -1)
{
	const Sprite& s = w <= of.quarter.w ? of.quarter : w <= of.half.w ? of.half : of.full;
	const int a = (int)(std::min(1.f, std::max(0.f, alpha)) * 256);
	if (s.empty() || w < 2 || sx < .05f || sy < .05f || a <= 0) return;
	const float k = s.w / w, co = std::cos(turn), si = std::sin(turn);
	const float rx = w / 2 * (std::fabs(co) + std::fabs(si)) * sx, ry = w / 2 * (std::fabs(co) + std::fabs(si)) * sy;
	const int x0 = std::max(0, (int)(cx - rx)), x1 = std::min(c.w, (int)(cx + rx) + 2), y0 = std::max(0, (int)(cy - ry)), y1 = std::min(c.h, (int)(cy + ry) + 2);
	const int du = (int)(co / sx * k * 65536), dv = (int)(-si / sx * k * 65536);
	const uint32_t* const colours = foilColours();
	const float run = 256 * .9f / w * 1.4f;	// (a little more than one round of the colours over all of it)
	for (int y = y0; y < y1; y++)
	{
		const float dx = (x0 + .5f - cx) / sx, dy = (y + .5f - cy) / sy;
		int u = (int)(((dx * co + dy * si) * k + s.w / 2.f - .5f) * 65536), v = (int)(((-dx * si + dy * co) * k + s.h / 2.f - .5f) * 65536);
		uint32_t* const row = &c.px[(size_t)y * c.w];
		for (int x = x0; x < x1; x++, u += du, v += dv)
		{
			const int u0 = u >> 16, v0 = v >> 16;
			if (u0 < 0 || v0 < 0 || u0 + 1 >= s.w || v0 + 1 >= s.h) continue;
			const uint32_t* const p = &s.px[(size_t)v0 * s.w + u0];
			const uint32_t p00 = p[0], p01 = p[1], p10 = p[s.w], p11 = p[s.w + 1];
			if (!((p00 | p01 | p10 | p11) >> 24)) continue;
			const uint32_t fu = u >> 8 & 255, fv = v >> 8 & 255;
			auto pair = [&](int sh)
			{
				const uint32_t t = ((p00 >> sh & 0xff00ff) * (256 - fu) + (p01 >> sh & 0xff00ff) * fu) >> 8 & 0xff00ff;
				const uint32_t b = ((p10 >> sh & 0xff00ff) * (256 - fu) + (p11 >> sh & 0xff00ff) * fu) >> 8 & 0xff00ff;
				return (t * (256 - fv) + b * fv) >> 8 & 0xff00ff;
			};
			uint32_t q = pair(0) | pair(8) << 8;
			if (foil >= 0 && q >> 24 > 200)
			{
				const uint32_t f = colours[(int)((x - cx + y - cy) * run + foil * 256 + 4096) & 255];
				q = foiled(q, f);
			}
			if (a < 256) q = dimmed(q, a);
			row[x] = q >> 24 == 255 ? q : over(row[x], q) | 0xff000000u;
		}
	}
}

// One that lies still is turned and resized once and copied from then on: with a screen full of them that is the
// difference between a home screen that glides and one that doesn't. Its middle is the picture's middle.
inline Sprite turned(const Layers& of, float w, float turn)
{
	const Sprite& s = w <= of.quarter.w ? of.quarter : w <= of.half.w ? of.half : of.full;
	Sprite r;
	if (s.empty() || w < 2) return r;
	const float k = s.w / w, co = std::cos(turn), si = std::sin(turn);
	r.w = r.h = 2 * (int)std::ceil(w / 2 * (std::fabs(co) + std::fabs(si)));
	r.px.assign((size_t)r.w * r.h, 0);
	for (int y = 0; y < r.h; y++)
		for (int x = 0; x < r.w; x++)
		{
			const float dx = x + .5f - r.w / 2.f, dy = y + .5f - r.h / 2.f;
			const int u = (int)(((dx * co + dy * si) * k + s.w / 2.f - .5f) * 65536), v = (int)(((-dx * si + dy * co) * k + s.h / 2.f - .5f) * 65536);
			const int u0 = u >> 16, v0 = v >> 16;
			if (u0 < 0 || v0 < 0 || u0 + 1 >= s.w || v0 + 1 >= s.h) continue;
			const uint32_t* const p = &s.px[(size_t)v0 * s.w + u0];
			const uint32_t fu = u >> 8 & 255, fv = v >> 8 & 255;
			auto pair = [&](int sh)
			{
				const uint32_t t = ((p[0] >> sh & 0xff00ff) * (256 - fu) + (p[1] >> sh & 0xff00ff) * fu) >> 8 & 0xff00ff;
				const uint32_t b = ((p[s.w] >> sh & 0xff00ff) * (256 - fu) + (p[s.w + 1] >> sh & 0xff00ff) * fu) >> 8 & 0xff00ff;
				return (t * (256 - fv) + b * fv) >> 8 & 0xff00ff;
			};
			r.px[(size_t)y * r.w + x] = pair(0) | pair(8) << 8;
		}
	return r;
}

// one made by turned(), with its middle at cx, cy; the foil's colours run over it as they do in stamp()
inline void lay(Canvas& c, const Sprite& s, float cx, float cy, float w, float foil = -1)
{
	const int left = (int)std::lround(cx) - s.w / 2, top = (int)std::lround(cy) - s.h / 2;
	if (foil < 0) return blit(c, s, left, top);
	const uint32_t* const colours = foilColours();
	const float run = 256 * .9f / w * 1.4f;
	const int step = (int)(run * 256);
	for (int y = std::max(0, -top); y < s.h && top + y < c.h; y++)
	{
		const uint32_t* const from = &s.px[(size_t)y * s.w];
		uint32_t* const to = &c.px[(size_t)(top + y) * c.w];
		const int x0 = std::max(0, -left);
		int f = (int)(((x0 + y - s.w / 2 - s.h / 2) * run + foil * 256 + 4096) * 256);
		for (int x = x0; x < s.w && left + x < c.w; x++, f += step)
		{
			uint32_t q = from[x];
			if (!(q >> 24)) continue;
			if (q >> 24 > 200) q = foiled(q, colours[f >> 8 & 255]);
			to[left + x] = over(to[left + x], q) | 0xff000000u;
		}
	}
}

// what a sticker does when it is let go: it swings and gives a little, and is still after a second
struct Wobble { float turn = 0, sx = 1, sy = 1; };
inline Wobble wobble(float t)	// seconds since; from 1 on nothing
{
	Wobble w;
	if (t < 0 || t >= 1) return w;
	const float left = std::exp(-5 * t) * (1 - t);
	w.turn = .24f * left * std::sin(19 * t);
	w.sx = 1 + .16f * left * std::cos(17 * t);
	w.sy = 1 - .16f * left * std::cos(17 * t);
	return w;
}

// The hand with one sticker in it: a finger drags it and pulls its corner, the buttons do the same. In 640x480 units;
// where it goes when it is let go is the page's own business.
class Hand
{
public:
	enum Did { Nothing, Done, Back, Off };	// stick it on; as it was before; take it away
	static constexpr float BAR = 56;	// its five buttons, along the top
	bool on = false, fresh = false;		// fresh: it wasn't on anything yet
	Stuck s;
	float x = W / 2, y = 260, size = 120, turn = 0, least = 44, most = 300;

	void take(const Stuck& what, float X, float Y, float how, bool isNew)
	{
		s = what; x = X; y = Y; size = how; turn = what.turn; fresh = isNew; on = true;
		lean = speed = 0; press = -1; pulling = false; down = false;
	}
	bool pulled() const { return pulling; }
	float leaning() const { return lean; }
	// where one pulls: outside its lower right corner, or whichever is still on the screen
	void corner(float& cx, float& cy) const
	{
		cx = x + std::cos(turn + side()) * size * REACH;
		cy = y + std::sin(turn + side()) * size * REACH;
	}

	Did key(Key k)
	{
		if (k == Key::Left) move(-STEP, 0);
		if (k == Key::Right) move(STEP, 0);
		if (k == Key::Up) move(0, -STEP);
		if (k == Key::Down) move(0, STEP);
		if (k == Key::L || k == Key::R) turnBy(k == Key::L ? -1 : 1);
		if (k == Key::X) bigger();
		if (k == Key::Y) s.look = (s.look + 1) % DRESSES;
		return k == Key::A ? Done : k == Key::B ? Back : Nothing;
	}
	void touchDown(float X, float Y)
	{
		down = true; moved = false;
		fromX = lastX = X; fromY = lastY = Y;
		press = Y < BAR ? std::min(4, (int)(X / (W / 5))) : -1;
		float cx, cy;
		pulling = false;
		held = side();
		corner(cx, cy);
		pulling = press < 0 && std::hypot(X - cx, Y - cy) < 30;
		inside = std::hypot(X - x, Y - y) < size * .55f;
	}
	void touchMove(float X, float Y)
	{
		if (!down) return;
		if (std::hypot(X - fromX, Y - fromY) > 8) moved = true;
		if (press >= 0) return;
		if (pulling)
		{
			const float dx = X - x, dy = Y - y;
			size = std::min(most, std::max(least, std::hypot(dx, dy) / REACH));
			turn = plain(std::atan2(dy, dx) - held);
			if (std::fabs(turn) < .07f) turn = 0;	// (upright is easy to find again)
		}
		else if (moved) { speed = X - lastX; move(X - lastX, Y - lastY); lastX = X; lastY = Y; }
	}
	Did touchUp(float X, float Y)
	{
		if (!down) return Nothing;
		down = false;
		const int was = press;
		const bool pulled_ = pulling;
		press = -1; pulling = false;
		if (was < 0) return !moved && !pulled_ && !inside ? Done : Nothing;	// (a tap beside it: there it stays)
		if (Y >= BAR || std::min(4, (int)(X / (W / 5))) != was) return Nothing;
		if (was == 0) return Off;
		if (was == 1) s.look = (s.look + 1) % DRESSES;
		if (was == 2) bigger();
		if (was == 3) turnBy(1);
		return was == 4 ? Done : Nothing;
	}
	// picked up by a finger that was down already
	void follow(float X, float Y) { touchDown(X, Y); press = -1; pulling = false; inside = moved = true; }
	// it leans the way it is dragged; true: draw again
	bool tick(float dt)
	{
		const float want = down && !pulling ? std::max(-.35f, std::min(.35f, speed * .03f)) : 0;
		speed *= std::exp(-dt * 12);
		const float was = lean;
		lean += (want - lean) * (1 - std::exp(-dt * 12));
		if (std::fabs(lean) < .003f && want == 0) lean = 0;
		return lean != was;
	}
	void draw(Canvas& c, const Dressed& d) const	// lifted: a little larger
	{
		const float k = c.w / W;
		if (d.pic) stamp(c, *d.pic, x * k, y * k, size * STICKER_ROOM * k, turn + lean, 1.05f, 1.05f, 1, d.rare ? foilAt(x, y) : -1);
		float cx, cy;
		corner(cx, cy);
		Pen p(c);
		const float r = pulling ? 17 : 14;
		p.box(cx - r, cy - r, 2 * r, 2 * r, r, 0xffffffff, 3, 0xff7a57e0);
		// (an arrow round, from dots: it turns as well)
		for (int i = 0; i < 22; i++) { const float a = .6f + i * .22f; p.box(cx + std::cos(a) * 6.5f - 1.2f, cy + std::sin(a) * 6.5f - 1.2f, 2.4f, 2.4f, 1.2f, 0xff7a57e0); }
		const float ex = cx + std::cos(.6f) * 6.5f, ey = cy + std::sin(.6f) * 6.5f;
		p.box(ex - 2.6f, ey - 2.6f, 5.2f, 5.2f, 2.6f, 0xff7a57e0);
	}
	void bar(Canvas& c, Art& art) const
	{
		const std::string names[5] = { fresh ? "Not now" : "Take off", DRESS_NAMES[s.look], "Size", "Turn", "Done" };
		Pen p(c);
		p.box(-30, -30, W + 60, BAR + 28, 24, TAB);
		for (int i = 0; i < 5; i++)
		{
			const float w = W / 5;
			const bool last = i == 4;
			p.box(i * w + 5, 6, w - 10, BAR - 14, 17, press == i ? PICK : last ? ACCENT : CARD, last ? 0 : 2, EDGE);
			art.text(c, art.heavy, names[i], (i + .5f) * w, 15, 18, last && press != i ? ON_ACCENT : INK, 1, w - 18);
		}
	}
	static float foilAt(float X, float Y) { return (X * .7f + Y) / 210; }

private:
	static constexpr float STEP = 8, REACH = .68f;
	float lean = 0, speed = 0, fromX = 0, fromY = 0, lastX = 0, lastY = 0, held = 0;
	int press = -1;
	bool down = false, moved = false, pulling = false, inside = false;

	static float plain(float a) { return std::remainder(a, 6.2831853f); }
	float side() const
	{
		if (pulling) return held;
		for (float a : { .785398f, 2.356194f, -.785398f, -2.356194f })
		{
			const float X = x + std::cos(turn + a) * size * REACH, Y = y + std::sin(turn + a) * size * REACH;
			if (X > 14 && X < W - 14 && Y > BAR + 14 && Y < H - 14) return a;
		}
		return .785398f;
	}
	void move(float dx, float dy)
	{
		x = std::min(W - 8, std::max(8.f, x + dx));
		y = std::min(H - 8, std::max(BAR, y + dy));
	}
	void turnBy(int n) { turn = plain((std::round(turn / STEP_TURN) + n) * STEP_TURN); if (std::fabs(turn) < .01f) turn = 0; }
	void bigger()
	{
		static const float sizes[] = { 60, 85, 120, 165, 225 };
		for (float v : sizes) if (v > size + 2) { size = v; return; }
		size = sizes[0];
	}
	static constexpr float STEP_TURN = .2617994f;	// (15 degrees)
};

}
