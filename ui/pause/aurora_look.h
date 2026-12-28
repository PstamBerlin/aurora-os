/* Aurora OS's colours for the menu inside a game, the same four looks as the home screen's (ui/src/aurora/look.h; the
 * menu's test compares them). C, because the emulators' menus are. */
#ifndef AURORA_LOOK_H
#define AURORA_LOOK_H
#include <stdint.h>
#include <string.h>

typedef struct {
	const char *value;	/* settings.conf's aurora_look */
	uint32_t paper, dot, tab, card, line, ink, soft, accent, on_accent, slot;
} aurora_look;
static const aurora_look AURORA_LOOKS[] = {
	{ "", 0xffffff, 0xe9eaf3, 0xeceef6, 0xffffff, 0xdfe1ee, 0x33354c, 0x62647d, 0x6d4fe0, 0xffffff, 0xf3f4f9 },
	{ "-cozy", 0x43265f, 0x5a3a78, 0x5a3577, 0x66407f, 0xa86fa8, 0xfff4e8, 0xf0d2dc, 0xffc861, 0x3a1c2e, 0x573473 },
	{ "-night", 0x07060d, 0x1d1a30, 0x1c1830, 0x17142a, 0x332c57, 0xf7f3ff, 0xc5b9ea, 0xffd54d, 0x241246, 0x141122 },
	{ "-clear", 0xb496ee, 0xa17fe0, 0x9a77dc, 0xc9b2f5, 0xefe4ff, 0x210c54, 0x35187a, 0x4a1fb0, 0xffffff, 0x9d7ce2 },
};
static struct { uint32_t paper, dot, tab, card, line, ink, soft, accent, on_accent, slot, pick, track, warn, on_warn; } AU;

static uint32_t aurora_mix(uint32_t a, uint32_t b, float t)	/* t of b in a */
{
	uint32_t o = 0;
	for (int s = 0; s <= 16; s += 8) {
		float x = (float)(a >> s & 255), y = (float)(b >> s & 255);
		o |= (uint32_t)(x + (y - x) * t + .5f) << s;
	}
	return o;
}
static void aurora_use(const char *value)
{
	const aurora_look *l = &AURORA_LOOKS[0];
	for (size_t i = 0; i < sizeof AURORA_LOOKS / sizeof *AURORA_LOOKS; i++)
		if (!strcmp(value, AURORA_LOOKS[i].value)) l = &AURORA_LOOKS[i];
	AU.paper = l->paper; AU.dot = l->dot; AU.tab = l->tab; AU.card = l->card; AU.line = l->line; AU.ink = l->ink;
	AU.soft = l->soft; AU.accent = l->accent; AU.on_accent = l->on_accent; AU.slot = l->slot;
	AU.pick = aurora_mix(AU.card, AU.accent, .14f);
	AU.track = aurora_mix(AU.paper, AU.ink, .16f);
	AU.warn = 0xc9304b; AU.on_warn = 0xffffff;
}
#endif
