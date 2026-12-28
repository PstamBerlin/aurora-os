// Starlight's four looks: the colours everything is drawn in, and the scenery behind both screens. A page draws with
// the names here (INK, CARD, ...), never with a colour of its own, so it follows the look.
#pragma once
#include <cstdint>
#include <string>

namespace aurora {

struct Look
{
	const char* value;	// what settings.conf has
	uint32_t paper, dot, tab, card, line, ink, soft, accent, onAccent, slot;
};
const Look LOOK_COLORS[] = {
	{"", 0xffffffff, 0xffe9eaf3, 0xffeceef6, 0xffffffff, 0xffdfe1ee, 0xff33354c, 0xff62647d, 0xff6d4fe0, 0xffffffff, 0xfff3f4f9},
	{"-cozy", 0xff43265f, 0xff5a3a78, 0xff5a3577, 0xff66407f, 0xffa86fa8, 0xfffff4e8, 0xfff0d2dc, 0xffffc861, 0xff3a1c2e, 0xff573473},
	{"-night", 0xff07060d, 0xff1d1a30, 0xff1c1830, 0xff17142a, 0xff332c57, 0xfff7f3ff, 0xffc5b9ea, 0xffffd54d, 0xff241246, 0xff141122},
	{"-clear", 0xffb496ee, 0xffa17fe0, 0xff9a77dc, 0xffc9b2f5, 0xffefe4ff, 0xff210c54, 0xff35187a, 0xff4a1fb0, 0xffffffff, 0xff9d7ce2},
};

inline uint32_t mix(uint32_t a, uint32_t b, float t)	// t of b in a
{
	auto one = [&](int s) { float x = (a >> s & 255), y = (b >> s & 255); return (uint32_t)(x + (y - x) * t + .5f) << s; };
	return 0xff000000u | one(16) | one(8) | one(0);
}
inline uint32_t faded(uint32_t col, float a) { return (col & 0x00ffffffu) | (uint32_t)((col >> 24) * (a < 0 ? 0 : a > 1 ? 1 : a)) << 24; }

// words, quiet words, what is chosen and the words on it; the paper, a card or key on it and its edge, a chosen one,
// the corner tabs, an empty place, the unlit part of a slider
inline uint32_t INK, SUB, ACCENT, ON_ACCENT, PAPER, CARD, EDGE, PICK, TAB, SLOT, TRACK, DOT;
inline std::string& lookValue() { static std::string v; return v; }
inline const std::string& lookName() { return lookValue(); }

inline void useLook(const std::string& value)
{
	const Look* l = &LOOK_COLORS[0];	// (one that is no more, Frost: the usual)
	for (const Look& it : LOOK_COLORS) if (value == it.value) l = &it;
	lookValue() = l->value;
	INK = l->ink; SUB = l->soft; ACCENT = l->accent; ON_ACCENT = l->onAccent; PAPER = l->paper; CARD = l->card;
	EDGE = l->line; TAB = l->tab; SLOT = l->slot; DOT = l->dot;
	PICK = mix(CARD, ACCENT, .14f);
	TRACK = mix(PAPER, INK, .16f);
}
inline const bool lookReady = (useLook(""), true);

}
