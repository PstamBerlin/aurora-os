#include "giants.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "../buddies/face.h"
#include "sparks.h"

namespace menu {

using namespace aurora;

Giant giantOf(int n)
{
	static const char* const NAME[] = {
		"Grumbo", "Mossy Mo", "Big Bertil", "Puddle Pit", "Thistle Tom", "Humpf", "Old Oakum", "King Clover",
		"Snorbert", "Cellar Sam", "Rusty Rolf", "Candle Cora", "Dusty Duke", "Twig Tilda", "Boomer Bo", "Queen Quarry",
		"Drizzle Dan", "Fluffo", "Windy Wim", "Nightcap Ned", "Hail Hetty", "Moon Mona", "Rumble Rik", "Emperor Puff" };
	static const uint32_t COLOR[] = { 0xff7cc46a, 0xff5fae7f, 0xfff0a25a, 0xff5fa8dc, 0xffb07ad6, 0xffe88a6a, 0xffa9805e, 0xff4fb07a,
		0xff9a8fc0, 0xff7d8fa8, 0xffd98a5a, 0xffe58aa8, 0xffc9b083, 0xff8fb35a, 0xffe07060, 0xff8a7fd0,
		0xff6fb6e6, 0xffd6c6f2, 0xff7fd0c4, 0xff6f7fd6, 0xffa8d2ea, 0xffe6cf8a, 0xff7a6fc0, 0xffc58ae6 };
	static const int EYES[] = { 2, 2, 1, 2, 2, 3, 2, 2, 2, 1, 2, 2, 2, 3, 1, 2, 2, 2, 3, 2, 2, 1, 2, 2 };
	n = std::max(0, std::min(23, n));
	Giant g;
	g.name = NAME[n]; g.color = COLOR[n];
	g.pale = mix(g.color, 0xfffff4dc, .62f);
	g.extra = FEAST[(n * 5 + 1) % 6];
	g.shape = (n + n / 8) % 3; g.eyes = EYES[n]; g.crown = n % 8 == 7; g.top = g.crown ? 5 : (n * 3 + n / 5) % 5; g.tool = (n + n / 6) % 5; g.belly = (n * 3 + n / 4) % 4;
	return g;
}

float giantPlace(int place) { return place == 0 ? -.8f : place == 1 ? -.43f : -.1f; }

namespace {

using buddies::Brush;

// what he swings, its handle at 0,0, pointing up, about .5 long
void tool(Brush& b, int kind)
{
	const uint32_t wood = 0xffa8713f, dark = 0xff7c4f2a;
	switch (kind)
	{
	case 0:	// a pillow on a stick
		b.move(0, .08f).line(0, -.2f).stroke(.035f, dark);
		b.move(-.17f, -.2f).bend(-.12f, -.36f, -.18f, -.54f).bend(0, -.49f, .18f, -.54f).bend(.12f, -.36f, .17f, -.2f).bend(0, -.25f, -.17f, -.2f).fill(0xfffbf4ff);
		for (float x : { -.07f, 0.f, .07f }) b.move(x, -.26f).line(x, -.48f).stroke(.018f, 0xffff9fbd);
		break;
	case 1:	// a broom
		b.move(0, .1f).line(0, -.34f).stroke(.035f, wood);
		b.move(-.06f, -.3f).line(-.14f, -.56f).line(.14f, -.56f).line(.06f, -.3f).fill(0xffe8c15a);
		for (float x : { -.07f, 0.f, .07f }) b.move(x * .6f, -.34f).line(x * 1.3f, -.55f).stroke(.012f, 0xffb98e2e);
		b.move(-.075f, -.33f).line(.075f, -.33f).stroke(.035f, 0xffe2455b);
		break;
	case 2:	// a ladle
		b.move(0, .1f).line(0, -.36f).stroke(.04f, 0xffb9c2d2);
		b.oval(0, -.44f, .14f, .12f).fill(0xff97a2b6);
		b.oval(0, -.46f, .11f, .08f).fill(0xffe2455b);
		break;
	case 3:	// a carrot
		for (float x : { -.07f, 0.f, .07f }) b.move(0, 0).bend(x, .06f, x * 1.8f, .15f).stroke(.035f, 0xff4fae5a);
		b.move(-.1f, -.02f).curve(-.12f, .05f, .12f, .05f, .1f, -.02f).bend(.06f, -.36f, 0, -.54f).bend(-.06f, -.36f, -.1f, -.02f).fill(0xffff8a3d);
		for (int i = 0; i < 3; i++) b.move(-.06f + i * .02f, -.1f - i * .11f).line(.0f + i * .015f, -.1f - i * .11f).stroke(.014f, 0xffd9661f);
		break;
	default:	// a big soft drumstick
		b.move(0, .1f).line(0, -.36f).stroke(.045f, wood);
		b.oval(0, -.44f, .13f, .13f).fill(0xffef6a78);
		b.oval(-.03f, -.48f, .05f, .04f).fill(0x80ffffff);
		break;
	}
}

void lid(Brush& b)
{
	b.oval(0, 0, .2f, .2f).fill(0xff5f6a80);
	b.oval(0, -.008f, .185f, .185f).fill(0xffaab6c8);
	b.oval(0, -.012f, .13f, .13f).fill(0xffc6d0de);
	b.oval(0, 0, .05f, .05f).fill(0xff7a4b32);
	b.oval(-.012f, -.015f, .02f, .02f).fill(0xffb98058);
	b.move(-.14f, -.06f).bend(-.1f, -.14f, -.02f, -.155f).stroke(.022f, 0xa0ffffff);
}

}

void drawGiant(Canvas& c, const Giant& g, const Stand& s)
{
	const float k = c.w / W, wide = 1 + s.squash * .35f, high = 1 - s.squash * .4f;
	const uint32_t dark = mix(g.color, 0xff1b1350, .28f), deep = mix(g.color, 0xff1b1350, .14f), light = mix(g.color, 0xffffffff, .3f), ink = 0xff2a2030;
	Brush b(c);
	const Brush::Matrix nothing = b.m;
	const auto floor = [&] { b.m = nothing; b.place(s.x * k, s.y * k, s.size * k, s.size * k); };
	floor();
	const float small = 1 - std::min(.5f, s.hop / 300);
	b.oval(0, 0, .4f * small, .055f * small).fill(0x48150f30);
	const float down = s.sits ? .13f : 0;
	b.m = nothing;
	b.place(s.x * k, (s.y - s.hop + down * s.size) * k, s.size * wide * k, s.size * high * k, s.lean);
	const Brush::Matrix body = b.m;
	const auto at = [&](float x, float y, float turn = 0, float size = 1) { b.m = body; b.place(x, y, size, size, turn); };
	const auto home = [&] { b.m = body; };

	// the shape: how wide he is at his belly and his head, and where his head is
	const float hip = g.shape == 0 ? .33f : g.shape == 1 ? .26f : .36f, brow = g.shape == 0 ? .23f : g.shape == 1 ? .24f : .29f, faceY = g.shape == 2 ? -.7f : -.76f;

	// what he swings is behind him when it is high up
	const float up = clamp01(s.tool), ahead = clamp01(-s.tool);
	const float hx = -hip - .07f - .02f * up - .12f * ahead, hy = -.34f - .56f * up + .14f * ahead, turn = -.35f + .75f * up - 1.55f * ahead;
	const auto arm = [&](float sx, float sy, float mx, float my, float ex, float ey)
	{
		b.move(sx, sy).bend(mx, my, ex, ey).stroke(.125f, deep);
		b.oval(ex, ey, .078f, .075f).fill(g.color);
	};
	if (!s.sits && !s.eats) { at(hx, hy, turn, 1.05f); tool(b, g.tool); home(); }

	// legs
	for (int e : { -1, 1 })
	{
		if (s.sits) { b.move(e * .14f, -.18f).bend(e * .3f, -.18f, e * .36f, -.17f).stroke(.17f, deep); b.oval(e * .4f, -.2f, .085f, .11f).fill(dark); b.oval(e * .41f, -.19f, .05f, .07f).fill(g.pale); continue; }
		b.move(e * .15f, -.24f).line(e * .16f, -.07f).stroke(.18f, deep);
		b.oval(e * .175f, -.045f, .125f, .055f).fill(dark);
		for (int t = -1; t < 2; t++) b.oval(e * .175f + t * .07f, -.025f, .032f, .024f).fill(g.pale);
	}
	// body and head in one
	b.move(0, -.13f).curve(hip * 1.15f, -.13f, hip * 1.2f, -.46f, brow * 1.12f, faceY + .1f).curve(brow * 1.1f, faceY - .16f, brow * .7f, -.97f, 0, -.97f)
	 .curve(-brow * .7f, -.97f, -brow * 1.1f, faceY - .16f, -brow * 1.12f, faceY + .1f).curve(-hip * 1.2f, -.46f, -hip * 1.15f, -.13f, 0, -.13f).fill(g.color);
	b.move(0, -.13f).curve(hip * 1.15f, -.13f, hip * 1.2f, -.46f, brow * 1.12f, faceY + .1f).curve(hip * .95f, -.4f, hip * .8f, -.2f, 0, -.13f).fill(faded(0xff1b1350, .16f));
	b.oval(-brow * .55f, faceY - .11f, .07f, .04f).fill(faded(0xffffffff, .35f));
	// his belly
	b.oval(0, -.36f, hip * .68f, .19f).fill(g.pale);
	if (g.belly == 1) for (int i = 0; i < 3; i++) { const float w = hip * (.5f - .07f * std::abs(i - 1)); b.move(-w, -.45f + i * .085f).bend(0, -.42f + i * .085f, w, -.45f + i * .085f).stroke(.028f, faded(g.color, .75f)); }
	if (g.belly == 2) for (int i = 0; i < 6; i++) b.oval((chance(i, 90) - .5f) * hip * 2.4f, -.52f + chance(i, 91) * .34f, .026f + .018f * chance(i, 92), .024f + .016f * chance(i, 92)).fill(faded(dark, .5f));
	if (g.belly == 3) { b.box(-.09f, -.43f, .17f, .14f, .02f).fill(g.extra); for (int i = 0; i < 4; i++) b.move(-.1f + (i & 1) * .19f, -.4f + (i / 2) * .08f).line(-.07f + (i & 1) * .19f, -.4f + (i / 2) * .08f).stroke(.012f, 0xffffffff); }
	else { b.move(-.02f, -.31f).bend(0, -.295f, .02f, -.31f).stroke(.014f, dark); }

	// what grows on his head
	switch (g.top)
	{
	case 0: for (int e : { -1, 1 }) b.move(e * brow * .55f, -.92f).bend(e * brow * 1.2f, -.98f, e * brow * 1.05f, -1.12f).bend(e * brow * .72f, -1.03f, e * brow * .3f, -.955f).fill(0xfffff0d2); break;		// horns
	case 1: for (int i = -2; i < 3; i++) b.move(i * .045f - .03f, -.945f).bend(i * .06f, -1.02f, i * .09f, -1.1f + std::abs(i) * .03f).bend(i * .07f + .03f, -1.f, i * .045f + .03f, -.945f).fill(dark); break;	// a tuft
	case 2: b.move(0, -.95f).bend(.02f, -1.03f, 0, -1.08f).stroke(.022f, 0xff4fae5a); for (int i = 0; i < 6; i++) b.oval(.05f * std::cos(i * 1.047f), -1.1f + .05f * std::sin(i * 1.047f), .033f, .033f).fill(g.extra); b.oval(0, -1.1f, .03f, .03f).fill(0xffffd54d); break;	// a flower
	case 3: for (int e : { -1, 1 }) { b.move(e * .07f, -.95f).bend(e * .1f, -1.06f, e * .15f, -1.08f).stroke(.022f, dark); b.oval(e * .155f, -1.09f, .035f, .035f).fill(g.extra); } break;					// feelers
	case 4: b.move(-brow * .8f, -.9f).curve(-brow * .5f, -1.1f, brow * .3f, -1.14f, brow * 1.05f, -.97f).bend(brow * .9f, -.94f, brow * .8f, -.9f).bend(0, -.99f, -brow * .8f, -.9f).fill(g.extra); b.oval(brow * 1.07f, -.95f, .04f, .04f).fill(0xffffffff); b.move(-brow * .82f, -.9f).bend(0, -.985f, brow * .82f, -.9f).stroke(.04f, 0xffffffff); break;	// a nightcap
	default: b.move(-.13f, -.93f).line(-.16f, -1.1f).line(-.07f, -1.02f).line(0, -1.13f).line(.07f, -1.02f).line(.16f, -1.1f).line(.13f, -.93f).bend(0, -.97f, -.13f, -.93f).fill(0xffffc53d); for (int i = -1; i < 2; i++) b.oval(i * .075f, -.985f + .01f * std::abs(i), .018f, .018f).fill(FEAST[(i + 1) * 2]); break;	// a crown
	}

	// his face. He looks at the team, to the left
	const float ex = -.035f, eyeY = faceY - .035f;
	const float gap = g.eyes == 3 ? .115f : .1f, big = g.eyes == 1 ? .092f : g.eyes == 3 ? .052f : .062f;
	for (int i = 0; i < g.eyes; i++)
	{
		const float x = ex + (i - (g.eyes - 1) / 2.f) * (g.eyes == 3 ? gap : 2 * gap * .92f), y = eyeY - (g.eyes == 3 && i == 1 ? .05f : 0);
		if (s.ouch) { b.move(x - big * .7f, y - big * .6f).line(x + big * .5f, y).line(x - big * .7f, y + big * .6f).stroke(.026f, ink); continue; }
		if (s.laughs || s.eats) { b.move(x - big, y + .015f).bend(x, y - big * 1.3f, x + big, y + .015f).stroke(.028f, ink); continue; }
		if (s.blink || s.yawns) { b.move(x - big, y).bend(x, y + big * .8f, x + big, y).stroke(.026f, ink); continue; }
		b.oval(x, y, big, big * 1.08f).fill(0xffffffff);
		b.oval(x - big * .32f, y + big * .12f, big * .5f, big * .56f).fill(ink);
		b.oval(x - big * .48f, y - big * .14f, big * .17f, big * .17f).fill(0xffffffff);
	}
	if (!s.laughs && !s.ouch && !s.yawns && !s.eats)
	{
		// the brows say how grumpy he is still
		const float a = .06f * s.grumpy - .02f;
		if (g.eyes == 1) b.move(ex - .1f, eyeY - .1f + a * .4f).bend(ex, eyeY - .1f + a, ex + .1f, eyeY - .1f + a * .4f).stroke(.036f, dark);
		else for (int e : { -1, 1 }) b.move(ex + e * .16f, eyeY - .1f - a * .45f).line(ex + e * .035f, eyeY - .1f + a * .75f).stroke(.036f, dark);
	}
	b.oval(ex - .01f, faceY + .045f, .042f, .032f).fill(dark);
	for (int e : { -1, 1 }) b.oval(ex + e * .16f, faceY + .06f, .038f, .024f).fill(0x60ff6f7f);
	const float my = faceY + .125f;
	if (s.laughs) { b.move(ex - .1f, my - .03f).bend(ex, my - .015f, ex + .1f, my - .03f).curve(ex + .09f, my + .085f, ex - .09f, my + .085f, ex - .1f, my - .03f).fill(0xff5a2230); b.oval(ex, my + .035f, .04f, .02f).fill(0xffff7d8c); }
	else if (s.yawns) { b.oval(ex, my + .012f, .06f, .062f).fill(0xff5a2230); b.oval(ex, my + .045f, .038f, .022f).fill(0xffff7d8c); }
	else if (s.ouch) { b.oval(ex, my, .042f, .036f).fill(0xff5a2230); }
	else if (s.eats) { b.oval(ex + .02f, my, .075f, .03f).fill(0xfffff4dc); b.move(ex - .06f, my).bend(ex, my + .025f, ex + .06f, my).stroke(.022f, ink); }
	else
	{
		const float a = .045f * (s.grumpy * 1.6f - .8f);
		b.move(ex - .085f, my + a).bend(ex, my - a, ex + .085f, my + a).stroke(.026f, ink);
		if (s.grumpy > .4f) for (int e : { -1, 1 }) b.move(ex + e * .045f - .016f, my + a * .3f).line(ex + e * .045f, my - .035f).line(ex + e * .045f + .016f, my + a * .3f).fill(0xffffffff);	// (two teeth, not very sharp)
	}

	// arms before him
	const float sy = faceY + .22f;
	if (s.sits)
	{
		for (int e : { -1, 1 }) arm(e * hip * .85f, sy, e * (hip + .1f), -.36f, e * (.24f * (1 - s.clap) + .055f), -.44f - .06f * (1 - s.clap));
		return;
	}
	if (s.eats)
	{
		arm(-hip * .85f, sy, -hip - .14f, sy - .02f, ex - .13f, my + .04f);
		// a cake, half of it left
		at(ex - .15f, my + .0f, -.2f);
		b.box(-.09f, -.07f, .18f, .09f, .02f).fill(0xffb87445); b.box(-.09f, -.1f, .18f, .05f, .025f).fill(0xffff9fbd); b.oval(0, -.11f, .024f, .024f).fill(0xffe2455b);
		home();
	}
	else arm(-hip * .85f, sy, -hip - .13f, (sy + hy) / 2, hx, hy);
	const float lx = (hip + .12f) * (1 - s.lid) - .06f * s.lid, ly = -.24f * (1 - s.lid) + s.lidY * s.lid;
	arm(hip * .85f, sy, hip + .16f, (sy + ly) / 2 + .05f, lx + .05f, ly);
	at(lx, ly, .12f * (1 - s.lid), 1);
	lid(b);
	home();
	(void)light;
}

}
