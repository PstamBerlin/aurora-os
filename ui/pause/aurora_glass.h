/* What every menu inside a game shares, whoever draws the rest: Peter's springs and the frosted glass. C for the
 * emulators' menus (aurora_pause.h), and the 3DS player's own menu (ui/src/play/menu.cpp) has it too. */
#ifndef AURORA_GLASS_H
#define AURORA_GLASS_H
#include <math.h>
#include "aurora_look.h"

/* Peter's two springs, the curves of his Springy set: one for what travels (8 % too far, then back), a livelier one for
 * small things (16 %) */
static const float AU_TRAVEL[33] = { 0, .037f, .131f, .258f, .398f, .539f, .669f, .783f, .878f, .953f, 1.008f, 1.047f, 1.07f, 1.081f, 1.083f, 1.079f,
	1.07f, 1.06f, 1.048f, 1.036f, 1.025f, 1.016f, 1.009f, 1.003f, .998f, .996f, .994f, .993f, .993f, .994f, .994f, .995f, 1 };
static const float AU_POP[33] = { 0, .055f, .193f, .374f, .566f, .746f, .899f, 1.017f, 1.098f, 1.145f, 1.162f, 1.158f, 1.138f, 1.11f, 1.078f, 1.048f,
	1.022f, 1.001f, .987f, .978f, .974f, .974f, .977f, .981f, .986f, .991f, .995f, .999f, 1.002f, 1.003f, 1.004f, 1.004f, 1 };
#define AU_MS 540	/* how long a spring takes */
#define AU_STEP 28	/* each piece this much after the one before */

static float au_curve(const float *k, float t)
{
	if (t <= 0) return 0;
	if (t >= 1) return 1;
	int i = (int)(t * 32);
	return k[i] + (k[i + 1] - k[i]) * (t * 32 - i);
}

/* ---------- frosted glass: the game behind the menu, as if through a matt pane in the look's paper colour ---------- */
#define AU_GX 40
#define AU_GY 30
#define AU_PANE .76f	/* how much of a card's own colour covers the glass */
static float au_light(uint32_t p)	/* how bright a colour is to the eye, 0 to 1 */
{
	float v[3];
	for (int i = 0; i < 3; i++) { float x = (p >> (16 - 8 * i) & 255) / 255.0f; v[i] = x <= .04f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); }
	return .2126f * v[0] + .7152f * v[1] + .0722f * v[2];
}
static float au_contrast(uint32_t a, uint32_t b)
{
	float x = au_light(a), y = au_light(b);
	return x > y ? (x + .05f) / (y + .05f) : (y + .05f) / (x + .05f);
}
/* the picture src blurred over the whole of dst, under as much paper as it takes for every word on it to be read
 * (4.5 to 1: ink straight on the glass, quiet words on a card) */
static void au_glass(uint32_t *dst, int w, int h, const uint32_t *src, int sw, int sh)
{
	static float g[2][AU_GY][AU_GX][3];
	uint32_t cell[AU_GY][AU_GX];
	for (int y = 0; y < AU_GY; y++) for (int x = 0; x < AU_GX; x++) {
		uint32_t sum[3] = { 0, 0, 0 }, n = 0;
		for (int v = y * sh / AU_GY; v < (y + 1) * sh / AU_GY; v += 2) for (int u = x * sw / AU_GX; u < (x + 1) * sw / AU_GX; u += 2, n++) {
			uint32_t p = src[(size_t)v * sw + u];
			sum[0] += p >> 16 & 255; sum[1] += p >> 8 & 255; sum[2] += p & 255;
		}
		for (int i = 0; i < 3; i++) g[0][y][x][i] = n ? (float)sum[i] / n : 0;
	}
	for (int pass = 0; pass < 10; pass++) for (int y = 0; y < AU_GY; y++) for (int x = 0; x < AU_GX; x++) for (int i = 0; i < 3; i++) {
		float sum = 0;	/* along the rows, then along the columns */
		for (int d = -2; d <= 2; d++) {
			int u = pass & 1 ? x : x + d, v = pass & 1 ? y + d : y;
			sum += g[pass & 1][v < 0 ? 0 : v >= AU_GY ? AU_GY - 1 : v][u < 0 ? 0 : u >= AU_GX ? AU_GX - 1 : u][i];
		}
		g[!(pass & 1)][y][x][i] = sum / 5;
	}
	for (int y = 0; y < AU_GY; y++) for (int x = 0; x < AU_GX; x++) {	/* (blurring greys colours: a little back) */
		const float *p = g[0][y][x]; float grey = (p[0] + p[1] + p[2]) / 3; uint32_t o = 0;
		for (int i = 0; i < 3; i++) { float v = grey + (p[i] - grey) * 1.35f; o = o << 8 | (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
		cell[y][x] = o;
	}
	float k = .58f;
	for (int ok = 0; !ok && k < .95f; ) {
		ok = 1;
		for (int y = 0; y < AU_GY && ok; y += 2) for (int x = 0; x < AU_GX && ok; x += 2) {
			uint32_t p = aurora_mix(cell[y][x], AU.paper, k);
			ok = au_contrast(p, AU.ink) >= 4.6f && au_contrast(aurora_mix(p, AU.card, AU_PANE), AU.soft) >= 4.6f;
		}
		if (!ok) k += .04f;
	}
	for (int y = 0; y < AU_GY; y++) for (int x = 0; x < AU_GX; x++) cell[y][x] = aurora_mix(cell[y][x], AU.paper, k);
	for (int y = 0; y < h; y++) {
		float fy = (y + .5f) * AU_GY / h - .5f; if (fy < 0) fy = 0;
		int y0 = (int)fy, y1 = y0 + 1 < AU_GY ? y0 + 1 : y0; int ty = (int)((fy - y0) * 256);
		uint32_t row[AU_GX][3];	/* (8 more bits than a colour has: no steps to be seen) */
		for (int x = 0; x < AU_GX; x++) for (int i = 0; i < 3; i++) { int sft = 16 - 8 * i; row[x][i] = (cell[y0][x] >> sft & 255) * (256 - ty) + (cell[y1][x] >> sft & 255) * ty; }
		static const uint32_t even[4] = { 8, 40, 56, 24 };	/* and the rest spread over neighbours */
		for (int x = 0; x < w; x++) {
			int f = (int)(((2 * x + 1) * (long long)AU_GX * 128) / w) - 128; if (f < 0) f = 0;
			int x0 = f >> 8, x1 = x0 + 1 < AU_GX ? x0 + 1 : x0; uint32_t t = f & 255, o = 0;
			for (int i = 0; i < 3; i++) { uint32_t v = (row[x0][i] * (256 - t) + row[x1][i] * t) >> 10; v = (v + even[(x & 1) | (y & 1) << 1]) >> 6; o = o << 8 | (v > 255 ? 255 : v); }
			dst[(size_t)y * w + x] = o;
		}
	}
}
#endif
