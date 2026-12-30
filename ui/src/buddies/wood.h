// The wooden sword and the shield, solid ones, for whoever holds them: Starfolks (solid.cpp) and the animals (menu/beasts.cpp).
#pragma once
#include <deque>
#include "../glow/glow.h"

namespace buddies {

inline glow::Mesh& piece(std::deque<glow::Mesh>& on, uint32_t color, float gloss = .12f)
{
	on.emplace_back();
	on.back().color = color & 0xffffff; on.back().gloss = gloss;
	return on.back();
}

// grip: the middle of the hand; to: which way it points, one long; hilt: the colour of whoever has it
inline void woodenSword(std::deque<glow::Mesh>& on, glow::V grip, glow::V to, uint32_t hilt)
{
	using glow::V;
	const V across = glow::unit(glow::cross(to, V{ 1, 0, 0 }));
	glow::Mesh &wood = piece(on, 0xe0ac6b, .25f), &guard = piece(on, hilt, .3f), &dark = piece(on, 0x8a5a34, .2f);
	glow::tube(dark, grip - to * 20, grip, grip + to * 16, 6.5f, 6.5f, 3, 10);
	glow::ball(guard, grip - to * 24, { 10, 10, 10 }, 7, 10);
	glow::tube(guard, grip + to * 18 - across * 30, grip + to * 18, grip + to * 18 + across * 30, 7.5f, 7.5f, 6, 10);
	for (float s : { -1.f, 1.f })
	{
		const V side = across * (s * 6.5f);
		glow::tube(wood, grip + to * 20 + side, grip + to * 90 + side, grip + to * 150 + side * .7f, 8.5f, 7.f, 6, 10);
		glow::ball(wood, grip + to * 151 + side * .7f, { 7.5f, 7.5f, 7.5f }, 6, 10);
	}
	glow::tube(dark, grip + to * 34 + V{ 9, 0, 0 }, grip + to * 84 + V{ 9, 0, 0 }, grip + to * 134 + V{ 8, 0, 0 }, 1.6f, 1.2f, 4, 6);	// (the grain)
}

inline void woodenShield(std::deque<glow::Mesh>& on, glow::V at, uint32_t color)	// it looks ahead
{
	using glow::V;
	glow::ball(piece(on, 0x8a5a34, .2f), at, { 55, 62, 8 }, 9, 24);
	glow::ball(piece(on, color, .35f), at + V{ 0, 0, 4 }, { 47, 54, 9 }, 9, 24);
	glow::ball(piece(on, 0xfbf8ff, .3f), at + V{ 0, 0, 7 }, { 33, 38, 8.5f }, 8, 20);
	glow::ball(piece(on, color, .35f), at + V{ 0, 0, 9.5f }, { 25, 29, 8.5f }, 8, 18);
	glow::ball(piece(on, 0xffc637, .6f), at + V{ 0, 0, 14 }, { 12, 12, 9 }, 7, 14);
}

}
