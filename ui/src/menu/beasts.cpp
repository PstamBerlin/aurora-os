// See beasts.h
#include "beasts.h"
#include <algorithm>
#include <cmath>
#include "playkit.h"

namespace menu {

using namespace glow;
using namespace playkit;
using buddies::piece;
using buddies::woodenShield;
using buddies::woodenSword;

void beastParts(Parts& on, int kind, const BeastPose& s)
{
	static const uint32_t FUR[] = { 0x8a6fc4, 0xf0a25a, 0xe9e2ee, 0xa0694a, 0xef7b3c, 0xb3b1c4, 0x6cc46a, 0x9a7050, 0xffc637 };
	static const uint32_t PALE[] = { 0xd9c9f7, 0xffe6c9, 0xffffff, 0xe6c3a3, 0xfff3e6, 0xeceaf4, 0xd9f5c9, 0xf3d9bb, 0xffe08a };
	const uint32_t fur = FUR[kind], pale = PALE[kind], dark = blended(fur, 0x1b1350, 70), ink = 0x2a2030, pink = 0xff9fbd;
	const V H = { 0, -268, 8 };			// the middle of the head
	const float hw = kind == Frog ? 116 : 106, hh = kind == Frog ? 82 : 94, hd = 92;
	const auto on_ = [&](float x, float y, float more = 0) { return V{ H.x + x, H.y + y, H.z + hd * std::sqrt(std::max(0.f, 1 - x * x / (hw * hw) - y * y / (hh * hh))) + more }; };	// on the face

	if (kind == STARLET)
	{
		puffyStar(piece(on, fur, .5f), { 0, -190, 0 }, 178, 62);
		for (int e : { -1, 1 })
		{
			ball(piece(on, ink, .9f), { e * 36.f, -204, 52 }, { 15, s.blink ? 3.f : 20.f, 10 }, 9, 14);
			ball(piece(on, 0xffffff), { e * 36.f - 5, -211, 61 }, { 5, 5, 4 }, 6, 8);
			ball(piece(on, 0xffa24d), { e * 60.f, -178, 44 }, { 14, 9, 8 }, 7, 12);
		}
		bow(piece(on, ink), { -17, -180, 58 }, { 0, -168, 62 }, { 17, -180, 58 }, 4.5f);
	}
	else
	{
		if (!s.headOnly)
		{
			ball(piece(on, fur, .22f), { 0, -110, 0 }, { 80, 96, 72 }, 13, 20);
			ball(piece(on, pale, .12f), { 0, -108, 20 }, { 58, 76, 58 }, 12, 18);
			for (int e : { -1, 1 }) ball(piece(on, dark, .2f), { e * 42.f, -14, 18 }, { 36, 17, 46 }, 8, 14);
		}
		ball(piece(on, fur, .25f), H, { hw, hh, hd }, 15, 24);

		// ears and what else grows there
		for (int e : { -1, 1 })
		{
			const auto cone = [&](uint32_t c, V a, V b, float r) { tube(piece(on, c, .2f), a, (a + b) * .5f, b, [=](float t) { return r * (1 - t) + 7 * t; }, 7, 14); };
			switch (kind)
			{
			case Owl: cone(fur, { e * 58.f, -336, 0 }, { e * 98.f, -410, 0 }, 34); break;
			case Cat: cone(fur, { e * 60.f, -330, 0 }, { e * 88.f, -416, 4 }, 42); cone(pink, { e * 61.f, -336, 20 }, { e * 84.f, -396, 18 }, 25); break;
			case Fox: cone(fur, { e * 60.f, -330, 0 }, { e * 98.f, -436, 0 }, 44); cone(0x3a2a30, { e * 88.f, -404, 0 }, { e * 100.f, -442, 0 }, 17); cone(0xfff3e6, { e * 61.f, -338, 22 }, { e * 85.f, -396, 17 }, 24); break;
			case Rabbit: tube(piece(on, fur, .2f), { e * 36.f, -330, 0 }, { e * 44.f, -420, 0 }, { e * 58.f, -494, -6 }, [](float t) { return 22 + 9 * std::sin(t * 2.6f); }, 9, 14); tube(piece(on, pink), { e * 38.f, -350, 17 }, { e * 45.f, -420, 23 }, { e * 56.f, -484, 13 }, [](float t) { return 9 + 7 * std::sin(t * 2.6f); }, 9, 12); break;
			case Bear: ball(piece(on, fur, .2f), { e * 78.f, -340, 0 }, { 36, 36, 22 }, 10, 16); ball(piece(on, pale), { e * 77.f, -338, 14 }, { 21, 21, 14 }, 8, 14); break;
			case Mouse: ball(piece(on, fur, .2f), { e * 94.f, -346, -4 }, { 56, 56, 16 }, 11, 20); ball(piece(on, pink), { e * 93.f, -345, 6 }, { 40, 40, 12 }, 10, 18); break;
			case Frog: ball(piece(on, fur, .3f), { e * 56.f, -338, 22 }, { 38, 38, 36 }, 11, 18); break;
			case Hedgehog: ball(piece(on, fur, .2f), { e * 82.f, -324, 12 }, { 22, 22, 14 }, 8, 14); break;
			default: break;
			}
		}
		if (kind == Hedgehog)	// his prickles, over the head and down the back
		{
			Mesh& m = piece(on, 0x5c4032, .25f);
			for (int j = 0; j < 6; j++) for (int i = -4; i < 5; i++)
			{
				const float a = .35f + j * .42f, b = i * .36f + (j & 1 ? .18f : 0);
				const V n = unit({ std::sin(b), -std::cos(a) * std::cos(b), -std::sin(a) * std::cos(b) + .25f });
				const V o = { H.x + n.x * 96, H.y + n.y * 86, H.z - 8 + n.z * 86 };
				tube(m, o, o + n * 26, o + n * 52, [](float t) { return 14 * (1 - t) + 2 * t; }, 3, 6);
			}
		}

		// the face
		if (kind == Owl)
		{
			for (int e : { -1, 1 })
			{
				ball(piece(on, 0xffffff, .3f), on_(e * 42, -8, -10), { 41, 41, 18 }, 11, 20);
				if (s.blink) bow(piece(on, ink), on_(e * 42 - 22, -8, 14), on_(e * 42, 4, 16), on_(e * 42 + 22, -8, 14), 5);
				else { ball(piece(on, ink, .9f), on_(e * 40, -8, 5), { 21, 22, 11 }, 9, 16); ball(piece(on, 0xffffff), on_(e * 40 - 7, -16, 15), { 7, 7, 5 }, 6, 10); }
			}
			tube(piece(on, 0xffb347, .5f), on_(0, 10, -2), on_(0, 18, 24), on_(0, 36, 14), [](float t) { return 16 * (1 - t) + 4 * t; }, 6, 12);
		}
		else
		{
			const float ey = kind == Frog ? -72 : -10, ex = kind == Frog ? 56 : 42;
			for (int e : { -1, 1 })
			{
				const V o = kind == Frog ? V{ e * ex, H.y + ey, 54 } : on_(e * ex, ey, -5);
				if (kind == Frog) ball(piece(on, 0xffffff, .5f), o + V{ 0, 0, -8 }, { 27, 27, 16 }, 10, 16);
				if (s.blink) { bow(piece(on, ink), o + V{ -15, 0, 8 }, o + V{ 0, 8, 10 }, o + V{ 15, 0, 8 }, 4.5f); continue; }
				if (s.cheers) { bow(piece(on, ink), o + V{ -16, 5, 6 }, o + V{ 0, -11, 12 }, o + V{ 16, 5, 6 }, 5.5f); continue; }
				ball(piece(on, ink, .9f), o, { 14, 18, 12 }, 9, 14);
				ball(piece(on, 0xffffff), o + V{ -4, -7, 9 }, { 5, 5, 4 }, 6, 8);
			}
			for (int e : { -1, 1 }) ball(piece(on, blended(fur, 0xff6f7f, 120)), on_(e * 70, 26, -7), { 15, 10, 11 }, 7, 12);
			if (kind == Frog) bow(piece(on, ink), on_(-52, 6, 3), on_(0, 34, 4), on_(52, 6, 3), 5, 10);
			else
			{
				// a snout: a long one, or two round cheeks
				const float out = kind == Fox || kind == Mouse || kind == Hedgehog ? 34 : 14;
				tube(piece(on, pale, .2f), on_(0, 26, -22), on_(0, 27, out * .4f), on_(0, 28, out), [&](float t) { return 36 * (1 - t) + (out > 20 ? 16 : 30) * t; }, 6, 16);
				const V tip = on_(0, 22, out + (out > 20 ? 14 : 24));
				ball(piece(on, kind == Rabbit || kind == Cat || kind == Mouse ? 0xe8718f : ink, .8f), tip, { 13, 10, 10 }, 8, 12);
				bow(piece(on, ink), tip + V{ -17, 20, -14 }, tip + V{ 0, 27, -8 }, tip + V{ 17, 20, -14 }, 3.5f, 6);
				if (kind == Cat || kind == Mouse) for (int e : { -1, 1 }) for (int i = 0; i < 2; i++) tube(piece(on, dark), on_(e * 44, 24 + i * 12, 2), on_(e * 66, 22 + i * 16, 24), V{ e * 122.f, H.y + 16 + i * 26, 60 }, 2.6f, 1.4f, 4, 6);
			}
		}
		// a tail
		if (!s.headOnly) switch (kind)
		{
		case Cat: tube(piece(on, fur), { -40, -50, -50 }, { -150, -20, -90 }, { -128, -150, -80 }, 15, 11, 9, 12); break;
		case Fox: tube(piece(on, fur), { -30, -50, -50 }, { -130, -30, -90 }, { -150, -120, -80 }, [](float t) { return 16 + 30 * std::sin(t * 2.4f); }, 9, 16); ball(piece(on, 0xfff3e6), { -150, -138, -80 }, { 28, 38, 28 }, 9, 14); break;
		case Mouse: tube(piece(on, pink), { -30, -30, -55 }, { -140, 0, -90 }, { -150, -90, -80 }, 8, 4, 9, 8); break;
		case Rabbit: ball(piece(on, 0xffffff), { -46, -66, -66 }, { 28, 28, 28 }, 9, 14); break;
		default: break;
		}
	}
	if (s.headOnly) return;

	// arms: a sword in the right one, the shield on the left
	const float sx = kind == STARLET ? 96 : 66, sy = kind == STARLET ? -180 : -152;
	for (int e : { -1, 1 })
	{
		V hand = s.cheers ? V{ e * 138.f, -292, 34 } : V{ e * 112.f, -84, 24 };
		if (!s.cheers && e > 0 && s.sword) hand = V{ 100, -150 - 50 * std::cos(s.blade), 62 + 44 * std::sin(s.blade) };
		if (!s.cheers && e < 0 && s.shield) hand = V{ -72, -118, 84 };
		if (kind != STARLET || e > 0 || !s.shield) tube(piece(on, fur, .2f), { e * sx, sy, 6 }, { e * (sx + 46), (sy + hand.y) / 2 + 14, 20 }, hand, 22, 19, 8, 12);
		ball(piece(on, dark, .2f), hand, { 24, 23, 24 }, 9, 12);
		if (e > 0 && s.sword) woodenSword(on, hand + V{ 0, 0, 6 }, unit({ .1f, -std::cos(s.blade), std::sin(s.blade) }), s.color);
		if (e < 0 && s.shield && !s.cheers) woodenShield(on, hand + V{ 0, 0, 22 }, s.color);
	}
}

glow::Picture beastPicture(int kind, const BeastPose& s, float k)
{
	Parts on;
	beastParts(on, kind, s);
	Place p;
	p.turn = about(s.yaw);
	p.to = { 0, -s.hop, 0 };
	return picture(on, p, k);
}

}
