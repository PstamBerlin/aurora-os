// What makes a moment on the Plaza a feast: light, stars, confetti and a present to unwrap. Everything is worked out from
// the time alone, so nothing has to be remembered from one picture to the next, and it is small, for the console's chip.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../aurora/draw.h"
#include "../aurora/sprite.h"
#include "../buddies/face.h"

namespace menu {

inline float clamp01(float t) { return std::min(1.f, std::max(0.f, t)); }
inline float gentle(float t) { t = clamp01(t); return t * t * (3 - 2 * t); }
inline float chance(int i, int k) { const float v = std::sin(i * 127.1f + k * 311.7f) * 43758.547f; return v - std::floor(v); }	// 0 to 1, always the same

const uint32_t FEAST[] = { 0xffff6fa5, 0xffffc53d, 0xff4fc3ff, 0xff8b5cf6, 0xff3ecf8e, 0xffff8a3d };	// Aurora's own colours
const uint32_t GIFTS[] = { 0xff8b5cf6, 0xffff6fa5, 0xff3f9df0, 0xff2fb98a };

// Soft light, w wide and h high; rays: so many beams in it, 0: none. Made once and put down many times.
inline aurora::Sprite makeLight(int w, int h, uint32_t color, int rays)
{
	aurora::Sprite s(std::max(1, w), std::max(1, h));
	for (int y = 0; y < s.h; y++)
		for (int x = 0; x < s.w; x++)
		{
			const float dx = (x + .5f) / s.w * 2 - 1, dy = (y + .5f) / s.h * 2 - 1, r = std::sqrt(dx * dx + dy * dy);
			if (r >= 1) continue;
			float a = (1 - r) * (1 - r);
			if (rays) a = .55f * a + .6f * (1 - r) * std::min(1.f, r * 3) * std::pow(.5f + .5f * std::cos(std::atan2(dy, dx) * rays), 2.f);
			s.px[(size_t)y * s.w + x] = aurora::solid(color, std::min(1.f, a));
		}
	return s;
}

inline void shine(aurora::Canvas& c, const aurora::Sprite& s, float x, float y, float size, float alpha)
{
	const float k = c.w / aurora::W;
	if (alpha > .01f) aurora::blit(c, s, x * k, y * k, size, size, alpha);
}

inline void star(aurora::Canvas& c, float x, float y, float r, float turn, uint32_t color)
{
	if (r < .6f) return;
	const float k = c.w / aurora::W;
	buddies::Brush b(c);
	b.place(x * k, y * k, r * k, r * k, turn);
	for (int i = 0; i < 10; i++)
	{
		const float a = i * 3.14159265f / 5 - 3.14159265f / 2, far = i & 1 ? .5f : 1;
		if (i) b.line(far * std::cos(a), far * std::sin(a)); else b.move(far * std::cos(a), far * std::sin(a));
	}
	b.fill(color);
}

// stars that fly off to all sides and fall a little; t: seconds since then, over after 1.4
inline void burst(aurora::Canvas& c, float x, float y, float t, int many, float reach, uint32_t color = 0)
{
	if (t <= 0 || t >= 1.4f) return;
	for (int i = 0; i < many; i++)
	{
		const float a = (i + chance(i, 1) * .7f) / many * 6.2831853f, far = reach * (.55f + .45f * chance(i, 2)) * (1 - std::exp(-4 * t));
		const float r = (4 + 5 * chance(i, 3)) * (1 - gentle((t - .6f) / .8f));
		star(c, x + std::cos(a) * far, y + std::sin(a) * far * .8f + 60 * t * t, r, a + t * 3, color ? color : FEAST[i % 6]);
	}
}

// paper that comes down over the whole screen, each piece turning over; t: seconds since it began, lasts: until none is thrown any more
inline void confetti(aurora::Canvas& c, float t, float lasts, int many)
{
	if (t <= 0) return;
	aurora::Pen p(c);
	for (int i = 0; i < many; i++)
	{
		const float begins = chance(i, 4) * lasts, speed = 150 + 110 * chance(i, 5), y = -14 + (t - begins) * speed;
		if (t < begins || y > aurora::H) continue;
		const float x = chance(i, 6) * aurora::W + 22 * std::sin(t * (1.4f + chance(i, 7)) + i), over = std::fabs(std::cos(t * (3 + 3 * chance(i, 8)) + i));
		const float w = 9, h = 1.5f + 8 * over;
		p.box(x - w / 2, y - h / 2, w, h, 2, FEAST[i % 6]);
	}
}

// A present, the middle of its foot at x and y. lid: how far it is off, 0 to 1; turn: the whole of it, shaken
inline void present(aurora::Canvas& c, float x, float y, float size, float turn, float lid, uint32_t paper, float seen = 1)
{
	if (size < 3 || seen < .02f) return;
	const float k = c.w / aurora::W;
	const auto ink = [&](uint32_t q) { return (q & 0xffffff) | (uint32_t)(255 * clamp01(seen)) << 24; };
	const uint32_t dark = aurora::mix(paper, 0xff1b1350, .22f), light = aurora::mix(paper, 0xffffffff, .28f), gold = 0xffffd54d, deep = 0xfff0a92e;
	buddies::Brush b(c);
	b.place(x * k, y * k, size * k, size * k, turn);
	const auto still = b.m;
	b.box(-.43f, -.7f, .86f, .7f, .09f).fill(ink(paper));
	b.box(.17f, -.7f, .26f, .7f, .09f).fill(ink(dark));
	b.box(-.09f, -.7f, .18f, .7f, .01f).fill(ink(gold));
	if (lid > 0) b.box(-.4f, -.74f, .8f, .1f, .05f).fill(ink(aurora::mix(paper, 0xff1b1350, .55f)));
	// (the lid flies up and to one side, and is gone before it could come down again)
	if (lid >= 1) return;
	seen *= 1 - gentle((lid - .55f) / .45f);
	b.m = still;
	b.place(.75f * lid, -.7f - 1.5f * lid + .7f * lid * lid, 1, 1, 1.5f * lid);
	b.box(-.49f, -.2f, .98f, .23f, .07f).fill(ink(light));
	b.box(-.1f, -.2f, .2f, .23f, .01f).fill(ink(gold));
	for (int s : { -1, 1 }) b.move(0, -.2f).curve(s * .1f, -.52f, s * .42f, -.5f, s * .36f, -.3f).curve(s * .32f, -.18f, s * .12f, -.18f, 0, -.2f).fill(ink(s < 0 ? gold : deep));
	b.oval(0, -.23f, .075f, .075f).fill(ink(gold));
}

// Everything goes dark but for a cone of light from above, its foot at x and y. The mask is made once for each place.
struct Spotlight
{
	std::vector<uint8_t> dark;
	int w = 0, h = 0;
	float atX = -1;
	void draw(aurora::Canvas& c, float x, float y, float strength)
	{
		if (strength <= .01f) return;
		const float k = c.w / aurora::W;
		if (w != c.w || h != c.h || atX != x)
		{
			w = c.w; h = c.h; atX = x;
			dark.assign((size_t)w * h, 0);
			for (int v = 0; v < h; v++)
				for (int u = 0; u < w; u++)
				{
					const float px = (u + .5f) / k, py = (v + .5f) / k, half = 34 + 76 * clamp01(py / y), mid = aurora::W / 2 + (x - aurora::W / 2) * clamp01((py + 60) / (y + 60));
					const float beam = py < y ? (std::fabs(px - mid) - half) / 14 : 1;
					const float ex = (px - x) / 112, ey = (py - y) / 30, pool = (std::sqrt(ex * ex + ey * ey) - 1) * 6;
					dark[(size_t)v * w + u] = (uint8_t)(255 * gentle(std::min(beam, pool)));
				}
		}
		const uint32_t most = (uint32_t)(190 * clamp01(strength));
		for (size_t i = 0; i < c.px.size(); i++)
		{
			const uint32_t q = c.px[i], a = 256 - (dark[i] * most >> 8);
			c.px[i] = 0xff000000u | ((q & 0xff00ff) * a >> 8 & 0xff00ff) | ((q & 0x00ff00) * a >> 8 & 0x00ff00);
		}
	}
};

}
