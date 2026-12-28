/* Aurora OS's menu inside a game: how the emulators' menus look. SuperDrastic's, BananaDS's and BananaFront's menu.c
 * keep what they do (pausing, saves, the buttons); this draws every page of theirs, so all of them are one menu to
 * whoever plays, and it is the home screen's: the look chosen in Settings, its cards, letters and icons. Their packages
 * copy it beside menu.c, which includes it after its helpers (tools/aurora-menus.py); AURORA_SD: SuperDrastic's.
 * Everything is laid out on 640 x 480; S() scales it to the panel. */

#ifndef AURORA_SD
#define AU_BATTERY(chg) (H.battery ? H.battery(H.ctx, chg) : -1)
#define AU_RESUME (H.resume_on)
#define AU_CAN_DROP (H.resume_on && H.quit_nosave)
#define AU_MIC(l, f, t) (H.mic_meter ? H.mic_meter(H.ctx, l, f, t) : -1)
#define AU_GRAB(px, w, h) (H.grab_top && H.grab_top(H.ctx, px, (w) * 4, w, h))
#define AU_HAS_KEYS (H.hotkey != 0)
#else
#define AU_BATTERY(chg) dsflip_battery(chg)
#define AU_RESUME resume_on()
#define AU_CAN_DROP resume_on()
#define AU_MIC(l, f, t) audio_mic_meter(l, f, t)
#define AU_GRAB(px, w, h) dsflip_menu_grab_top(px, (w) * 4, w, h)
#define AU_HAS_KEYS 1
#endif

/* ---------- icons: PNGs of our own, made smaller once and kept at the size they are drawn ---------- */
enum { AI_PLAY, AI_SAVE, AI_LOAD, AI_QUICK, AI_RESTART, AI_MORE, AI_QUIT, AI_VOLUME, AI_SUN, AI_MIC, AI_CHEATS, AI_OPTION, AI_N };
static const char *const AI_NAME[AI_N] = { "play", "save", "load", "quick", "restart", "more", "quit", "volume", "sun", "mic", "cheats", "option" };
static struct { int id, size; uint8_t *px; } au_kept[64];	/* (premultiplied RGBA) */
static int au_nkept;

static pthread_mutex_t au_icons = PTHREAD_MUTEX_INITIALIZER;	/* (the pop-ups are drawn on another thread than the menu) */
static const uint8_t *au_scaled_(int id, int size)
{
	for (int i = 0; i < au_nkept; i++) if (au_kept[i].id == id && au_kept[i].size == size) return au_kept[i].px;
	if (au_nkept == (int)(sizeof au_kept / sizeof *au_kept) || size < 1) return 0;
	const char *dir = getenv("AURORA_PAUSE");	/* (another folder: tests) */
	char p[300]; int w = 0, h = 0, n = 0;
	snprintf(p, sizeof p, "%s/%s.png", dir && *dir ? dir : "/usr/share/banana/themes/aurora/pause", AI_NAME[id]);
	uint8_t *img = stbi_load(p, &w, &h, &n, 4), *out = calloc((size_t)size * size, 4);
	if (img && out)
		for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {	/* the average of what falls on a pixel */
			int x0 = x * w / size, x1 = (x + 1) * w / size, y0 = y * h / size, y1 = (y + 1) * h / size;
			if (x1 <= x0) x1 = x0 + 1;
			if (y1 <= y0) y1 = y0 + 1;
			uint32_t sum[4] = { 0, 0, 0, 0 }, cells = (uint32_t)((x1 - x0) * (y1 - y0));
			for (int v = y0; v < y1; v++) for (int u = x0; u < x1; u++) {
				const uint8_t *q = img + ((size_t)v * w + u) * 4;
				for (int k = 0; k < 3; k++) sum[k] += q[k] * (uint32_t)q[3] / 255;
				sum[3] += q[3];
			}
			for (int k = 0; k < 4; k++) out[((size_t)y * size + x) * 4 + k] = (uint8_t)(sum[k] / cells);
		}
	if (img) stbi_image_free(img);
	au_kept[au_nkept].id = id; au_kept[au_nkept].size = size; au_kept[au_nkept].px = out;
	return au_kept[au_nkept++].px;
}
static const uint8_t *au_scaled(int id, int size)
{
	pthread_mutex_lock(&au_icons);
	const uint8_t *px = au_scaled_(id, size);
	pthread_mutex_unlock(&au_icons);
	return px;
}
static void au_icon(canvas *c, int id, int x, int y, int size)
{
	const uint8_t *im = au_scaled(id, size);
	if (!im) return;
	for (int v = 0; v < size; v++) for (int u = 0; u < size; u++) {
		const uint8_t *q = im + ((size_t)v * size + u) * 4;
		if (!q[3] || x + u < 0 || y + v < 0 || x + u >= c->w || y + v >= c->h) continue;
		uint32_t *d = &c->px[(size_t)(y + v) * c->w + x + u], keep = 255 - q[3];
		uint32_t r = q[0] + (*d >> 16 & 255) * keep / 255, g = q[1] + (*d >> 8 & 255) * keep / 255, b = q[2] + (*d & 255) * keep / 255;
		*d = r << 16 | g << 8 | b;
	}
}

/* the look chosen in Settings, from settings.conf (BANANA_SETTINGS: another file, for tests) */
static void aurora_read(void)
{
	char line[256], look[32] = ""; const char *p = getenv("BANANA_SETTINGS");
	FILE *f = fopen(p && *p ? p : "/data/banana/settings.conf", "r");
	while (f && fgets(line, sizeof line, f)) sscanf(line, " aurora_look = %31[^ \r\n]", look);
	if (f) fclose(f);
	aurora_use(look);
}
static void aurora_ready(void) { if (!AU.ink) aurora_read(); }	/* (a pop-up can come before the first menu) */

/* ---------- the upper screen's game, and how things move ---------- */
static uint32_t *au_game;	/* the game's picture, the panel's size */
static int au_has_game;
#include "aurora_fly.h"

/* ---------- pieces of a page ---------- */
static float au_mid(float y, float h, float px) { return y + (h - px) / 2 - px * .06f; }	/* text of that size in the middle */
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
static int au_gw, au_gh;	/* the size of au_game */
static void au_paper(canvas *c)	/* the lower screen's: the glass (or plain paper) with its dots, drawn once */
{
	size_t all = (size_t)c->w * c->h * 4;
	if (FLY[1].paper) { memcpy(c->px, FLY[1].paper, all); return; }
	if (au_has_game) au_glass(c->px, c->w, c->h, au_game, au_gw, au_gh);
	else fill(c, 0, 0, c->w, c->h, AU.paper, 1.0f);
	float step = 12 * c->s, r = 1.5f * c->s;
	for (float y = step / 2; y < c->h; y += step) for (float x = step / 2; x < c->w; x += step)
		for (int v = (int)(y - r - 1); v <= (int)(y + r + 1); v++) for (int u = (int)(x - r - 1); u <= (int)(x + r + 1); u++) {
			float a = r + .5f - hypotf(u + .5f - x, v + .5f - y);
			if (a > 0 && u >= 0 && v >= 0 && u < c->w && v < c->h) blendpx(c, u, v, AU.dot, (a > 1 ? 1 : a) * (au_has_game ? .45f : 1));
		}
	if (au_buffer(&FLY[1].paper, 1)) memcpy(FLY[1].paper, c->px, all);
}
/* a pane of a card's colour on the glass, a little clearer towards its foot; bw: how thick its edge is */
static void au_pane(canvas *c, int x0, int y0, int x1, int y1, float r, int bw, uint32_t edge, uint32_t in)
{
	if (!au_has_game) { box(c, x0, y0, x1, y1, r, bw, edge, in); return; }
	float ri = r > bw ? r - bw : 0;
	for (int y = y0 < 0 ? 0 : y0; y < y1 && y < c->h; y++) {
		int ends = y < y0 + r || y >= y1 - r;
		float a = AU_PANE + .1f * (1 - (float)(y - y0) / (y1 - y0));
		for (int x = x0 < 0 ? 0 : x0; x < x1 && x < c->w; x++) {
			int side = x < x0 + r || x >= x1 - r;
			float o = ends && side ? rr_cov(x + .5f, y + .5f, (float)x0, (float)y0, (float)x1, (float)y1, r) : 1;
			float i = (ends && side) || x < x0 + bw || x >= x1 - bw || y < y0 + bw || y >= y1 - bw
				? rr_cov(x + .5f, y + .5f, (float)x0 + bw, (float)y0 + bw, (float)x1 - bw, (float)y1 - bw, ri) : 1;
			if (o - i > 0) blendpx(c, x, y, edge, (o - i) * (edge == AU.line ? .85f : 1));
			if (i > 0) blendpx(c, x, y, in, i * a);
		}
	}
}
/* a card: chosen, it has the accent's edge */
static void au_card(canvas *c, int x0, int y0, int x1, int y1, float r, int chosen)
{
	int bw = chosen ? S(4) : S(2) < 1 ? 1 : S(2);
	if (chosen) au_chosen = (rect){ x0, y0, x1, y1 };
	au_pane(c, x0, y0, x1, y1, r, bw, chosen ? AU.accent : AU.line, chosen ? AU.pick : AU.card);
}
static void au_badge(canvas *c, int x, int y, int sz, const char *k)	/* a button's letter in a round key */
{
	rrect(c, x, y, x + sz, y + sz, sz / 2.0f, AU.accent, 1.0f);
	text_raw(c, &F_MED, k, x + sz / 2.0f, au_mid((float)y, (float)sz, sz * .62f), sz * .62f, AU.on_accent, 0, 1);
}
/* a button with its letter; look 0: a plain one, 1: the one A presses, 2: that one when it can't be taken back */
static rect au_button(canvas *c, int x, int y, int right, const char *k, const char *label, int look)
{
	int h = S(38), ks = S(24), px = S(17);
	int w = S(8) + ks + S(8) + (int)ceilf(text_w(&F_MED, label, (float)px, 99)) + S(16);
	if (right) x -= w;
	uint32_t bg = look == 1 ? AU.accent : look == 2 ? AU.warn : AU.card, fg = look == 1 ? AU.on_accent : look == 2 ? AU.on_warn : AU.ink;
	if (look) rrect(c, x, y, x + w, y + h, h / 2.0f, bg, 1.0f);
	else au_pane(c, x, y, x + w, y + h, h / 2.0f, S(2) < 1 ? 1 : S(2), AU.line, bg);
	rrect(c, x + S(8), y + (h - ks) / 2, x + S(8) + ks, y + (h + ks) / 2, ks / 2.0f, look ? fg : AU.accent, 1.0f);
	text_raw(c, &F_MED, k, x + S(8) + ks / 2.0f, au_mid(y + (h - ks) / 2.0f, (float)ks, ks * .62f), ks * .62f, look ? bg : AU.on_accent, 0, 1);
	text(c, &F_MED, label, x + S(16) + ks, au_mid((float)y, (float)h, (float)px), px, fg, 0, 0);
	return (rect){ x, y, x + w, y + h };
}
static void au_header(canvas *c, const char *name, const char *right, int back_key)
{
	int x = S(24);
	R_HEAD_B = (rect){ 0, 0, 0, 0 };
	if (back_key) { au_badge(c, x, S(13), S(28), "B"); R_HEAD_B = (rect){ 0, 0, x + S(40), S(52) }; x += S(40); }
	text(c, &F_MED, name, x, S(13), S(24), AU.ink, 0, 0);
	float room = c->w - S(24) - x - text_w(&F_MED, name, S(24), 99) - S(24);
	if (right && *right) { mq_pick = 1; text(c, &F_REG, right, c->w - S(24), S(18), S(17), AU.ink, room, 2); mq_pick = 0; }
}
/* a row with its icon, name and what is on the right; the text in it is given back in *mid as its height */
static void au_row(canvas *c, int x0, int y, int x1, int rh, int sel, int icon, const char *label, const char *value)
{
	int is = rh - S(12) > S(36) ? S(36) : rh - S(12), px = S(19);
	au_card(c, x0, y, x1, y + rh, S(16), sel);
	au_icon(c, icon, x0 + S(14), y + (rh - is) / 2, is);
	text(c, &F_MED, label, x0 + S(62), au_mid((float)y, (float)rh, (float)px), px, AU.ink, 0, 0);
	if (value) text(c, &F_REG, value, x1 - S(20), au_mid((float)y, (float)rh, S(17)), S(17), sel ? AU.ink : AU.soft, S(300), 2);
}
static void au_level(canvas *c, int x0, int y, int x1, int rh, int sel, int icon, const char *label, int val, rect *bar_r)
{
	char v[16]; snprintf(v, sizeof v, "%d%%", val);
	au_row(c, x0, y, x1, rh, sel, icon, label, 0);
	text_raw(c, &F_REG, v, x1 - S(20), au_mid((float)y, (float)rh, S(17)), S(17), sel ? AU.ink : AU.soft, 0, 2);
	int a = x0 + S(200), b = x1 - S(92), th = S(8), ty = y + (rh - th) / 2, k = a + (b - a) * val / 100, kr = S(10);
	rrect(c, a, ty, b, ty + th, th / 2.0f, AU.track, 1.0f);
	if (k > a) rrect(c, a, ty, k, ty + th, th / 2.0f, AU.accent, 1.0f);
	box(c, k - kr, y + rh / 2 - kr, k + kr, y + rh / 2 + kr, (float)kr, S(3), AU.accent, 0xffffff);
	*bar_r = (rect){ a - S(12), y, b + S(12), y + rh };
}
static int bar_value(rect b, int px, canvas *c)	/* a tap on a row's line: its level, in steps of 5 */
{
	int v = (px - b.x0 - S(12)) * 100 / (b.x1 - b.x0 - S(24)); v = (v + 2) / 5 * 5;
	return v < 0 ? 0 : v > 100 ? 100 : v;
}
/* a question over the page: B no, A yes, and with alt a third answer under them, X */
static void au_ask(canvas *c, const char *title, const char *body, const char *no, const char *yes, int danger, const char *alt)
{
	size_t all = (size_t)c->w * c->h * 4;
	if (au_buffer(&au_page, 1)) memcpy(au_page, c->px, all);
	fill(c, 0, 0, c->w, c->h, 0x171226, .55f);
	if (au_buffer(&FLY[1].under, 1)) memcpy(FLY[1].under, c->px, all);
	int w = S(500), h = alt ? S(262) : S(214), x0 = (c->w - w) / 2, y0 = (c->h - h) / 2;
	box(c, x0, y0, x0 + w, y0 + h, S(26), S(2) < 1 ? 1 : S(2), AU.line, AU.card);
	text(c, &F_MED, title, c->w / 2.0f, y0 + S(24), S(25), AU.ink, w - S(48), 1);
	char l1[200], l2[200]; int n = wrap2(&F_REG, body, S(17), w - S(64), l1, l2, sizeof l1, 1);
	text(c, &F_REG, l1, c->w / 2.0f, y0 + S(66), S(17), AU.soft, w - S(48), 1);
	if (n > 1) text(c, &F_REG, l2, c->w / 2.0f, y0 + S(90), S(17), AU.soft, w - S(48), 1);
	int by = y0 + h - (alt ? S(112) : S(62));
	R_DLG_A = au_button(c, x0 + w - S(26), by, 1, "A", yes, danger ? 2 : 1);
	R_DLG_B = au_button(c, x0 + S(26), by, 0, "B", no, 0);
	R_DLG_X = (rect){ 0, 0, 0, 0 };
	if (alt) R_DLG_X = au_button(c, x0 + S(26), by + S(50), 0, "X", alt, 0);
	FLY[1].n = 0; au_piece(1, x0, y0, x0 + w, y0 + h, 0);
	au_chosen = (rect){ 0, 0, 0, 0 };
}
static void au_565(canvas *c, const uint16_t *pic, int rows, int x0, int y0, int w, int h, float rad)	/* a save's picture, its corners round */
{
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		if (x0 + x < 0 || y0 + y < 0 || x0 + x >= c->w || y0 + y >= c->h) continue;
		uint16_t p = pic[(size_t)(y * rows / h) * 256 + x * 256 / w];
		uint32_t r = p >> 11, g = p >> 5 & 63, b = p & 31;
		int edge = (x < rad || x >= w - rad) && (y < rad || y >= h - rad);
		blendpx(c, x0 + x, y0 + y, (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2),
		        edge ? rr_cov(x + .5f, y + .5f, 0, 0, (float)w, (float)h, rad) : 1.0f);
	}
}

#ifdef AURORA_BF
uint32_t *bf_frame_rgb(unsigned *w, unsigned *h) __attribute__((weak));	/* (its main.c) the core's last picture, to be freed */
#endif
/* ---------- the upper screen: the game as it stands, small, with what there is to know about it ---------- */
static void grab_background(void)
{
	aurora_read();	/* (each time: Settings may have changed it) */
	free(FLY[1].paper); FLY[1].paper = 0;
	au_was = -1;
	free(au_game); au_game = 0; au_has_game = 0;
#ifdef AURORA_BF
	if (single) {	/* one screen: the game's last picture, the size its console made it, only shines through */
		unsigned w = 0, h = 0;
		if (bf_frame_rgb) au_game = bf_frame_rgb(&w, &h);
		au_gw = (int)w; au_gh = (int)h;
		au_has_game = au_game && au_gw >= 2 * AU_GX && au_gh >= 2 * AU_GY;
		return;
	}
#endif
	au_gw = pw[0]; au_gh = ph[0];
	au_game = malloc((size_t)au_gw * au_gh * 4);
	au_has_game = au_game && AU_GRAB(au_game, au_gw, au_gh);
	canvas t = { bgtop, pw[0], ph[0], pw[0] / 640.0f }, *c = &t;
	if (au_has_game) { au_glass(bgtop, pw[0], ph[0], au_game, au_gw, au_gh); return; }
	uint32_t glow = aurora_mix(AU.paper, AU.accent, .16f);
	for (int y = 0; y < c->h; y++) for (int x = 0; x < c->w; x++) {	/* the paper, warmer in the middle */
		float dx = (x - c->w * .5f) / (c->w * .56f), dy = (y - c->h * .47f) / (c->h * .56f), d = dx * dx + dy * dy;
		c->px[(size_t)y * c->w + x] = d >= 1 ? AU.paper : aurora_mix(AU.paper, glow, (1 - d) * (1 - d) * (3 - 2 * (1 - d)));
	}
}
static void au_shot(canvas *c, int x0, int y0, int w, int h)	/* the game's picture on a card */
{
	float rad = S(16); int e = S(4);
	au_shot_at = (rect){ x0, y0, x0 + w, y0 + h };
	if (!au_has_game) au_piece(0, x0 - e, y0 - e, x0 + w + e, y0 + h + e + S(8), 0);
	rrect(c, x0 - e, y0 - e + S(8), x0 + w + e, y0 + h + e + S(8), rad + e, 0x171226, .14f);
	rrect(c, x0 - e, y0 - e, x0 + w + e, y0 + h + e, rad + e, AU.card, 1.0f);
	if (!au_has_game) { rrect(c, x0, y0, x0 + w, y0 + h, rad, AU.slot, 1.0f); au_icon(c, AI_PLAY, x0 + (w - S(96)) / 2, y0 + (h - S(96)) / 2, S(96)); return; }
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		int u0 = x * pw[0] / w, u1 = (x + 1) * pw[0] / w, v0 = y * ph[0] / h, v1 = (y + 1) * ph[0] / h;
		if (u1 <= u0) u1 = u0 + 1;
		if (v1 <= v0) v1 = v0 + 1;
		uint32_t r = 0, g = 0, b = 0, n = (uint32_t)((u1 - u0) * (v1 - v0));
		for (int v = v0; v < v1; v++) for (int u = u0; u < u1; u++) {
			uint32_t p = au_game[(size_t)v * pw[0] + u];
			r += p >> 16 & 255; g += p >> 8 & 255; b += p & 255;
		}
		int edge = (x < rad || x >= w - rad) && (y < rad || y >= h - rad);
		blendpx(c, x0 + x, y0 + y, r / n << 16 | g / n << 8 | b / n, edge ? rr_cov(x + .5f, y + .5f, 0, 0, (float)w, (float)h, rad) : 1.0f);
	}
}
static void au_status(canvas *c)	/* the date, the battery and the time, where the home screen has them */
{
	char b[32]; time_t t = time(0); struct tm lt; localtime_r(&t, &lt);
	strftime(b, sizeof b, "%a %d %b", &lt);
	text_raw(c, &F_REG, b, S(22), S(15), S(20), AU.ink, 0, 0);
	strftime(b, sizeof b, "%H:%M", &lt);
	text_raw(c, &F_MED, b, c->w - S(22), S(15), S(20), AU.ink, 0, 2);
	int chg = 0, pct = AU_BATTERY(&chg);
	if (pct < 0) return;
	int x1 = c->w - S(22) - (int)text_w_raw(&F_MED, b, S(20), 99) - S(14), y = S(18), low = pct <= 15 && !chg;
	uint32_t col = low ? AU.warn : 0x2fae57;
	rrect(c, x1 - S(28), y, x1 - S(3), y + S(16), S(5), col, 1.0f);
	rrect(c, x1 - S(2), y + S(5), x1, y + S(11), S(1), col, 1.0f);
	int lv = S(19) * (pct > 100 ? 100 : pct) / 100;
	if (lv > 0) rrect(c, x1 - S(25), y + S(3), x1 - S(25) + lv, y + S(13), S(3), chg ? 0xffe27a : 0xa5f0b4, 1.0f);
	snprintf(b, sizeof b, "%d%%", pct > 100 ? 100 : pct);
	text_raw(c, &F_REG, b, x1 - S(35), S(16), S(17), AU.ink, 0, 2);
}
static int au_fact_w(canvas *c, const char *what, const char *v) { return (int)(text_w(&F_REG, what, S(16), 99) + text_w(&F_MED, v, S(16), 99)) + S(38); }
static void au_fact(canvas *c, int x, int y, const char *what, const char *v)	/* "Last save  Slot 2, 14:20" on a small card */
{
	int w = au_fact_w(c, what, v), h = S(34);
	au_pane(c, x, y, x + w, y + h, h / 2.0f, S(2) < 1 ? 1 : S(2), AU.line, AU.card);
	text(c, &F_REG, what, x + S(15), au_mid((float)y, (float)h, S(16)), S(16), AU.soft, 0, 0);
	text(c, &F_MED, v, x + w - S(15), au_mid((float)y, (float)h, S(16)), S(16), AU.ink, 0, 2);
}
static void draw_top(void)
{
	canvas *c = &CV[0];
	memcpy(c->px, bgtop, (size_t)pw[0] * ph[0] * 4);
	au_shot_at = (rect){ 0, 0, 0, 0 };
	FLY[0].n = 0;
	au_status(c);
	if (scr == SC_SAVE || scr == SC_LOAD || scr == SC_OVERWRITE) {	/* the place chosen: both its screens, and what A does */
		slot *s = &SL[sel_slot];
		int h = S(376), w = h * 2 / 3, x = S(62), y = S(66), ix = x + w + S(44), iw = c->w - S(34) - ix;
		rrect(c, x - S(4), y + S(4), x + w + S(4), y + h + S(12), S(20), 0x171226, .14f);
		rrect(c, x - S(4), y - S(4), x + w + S(4), y + h + S(4), S(20), AU.card, 1.0f);
		if (s->used && s->pic) {
			rrect(c, x, y, x + w, y + h, S(16), AU.slot, 1.0f);
			au_565(c, s->pic, s->pic_rows, x, y, w, s->pic_rows == 384 ? h : h / 2, S(16));
		} else {
			rrect(c, x, y, x + w, y + h, S(16), AU.slot, 1.0f);
			text(c, &F_MED, s->used ? "No picture" : "Empty", x + w / 2.0f, y + h / 2 - S(12), S(21), AU.soft, w - S(16), 1);
		}
		char t[64]; snprintf(t, sizeof t, "Slot %d", sel_slot + 1);
		au_piece(0, 0, 0, c->w, S(46), 0);
		au_piece(0, x - S(6), y - S(6), x + w + S(6), y + h + S(14), 0);
		au_piece(0, ix - S(4), y, c->w, y + h, 0);
		int ty = y + S(84);
		text(c, &F_MED, t, ix, ty, S(38), AU.ink, iw, 0); ty += S(52);
		if (s->used) { when_text(s->mt, t, sizeof t); text(c, &F_REG, t, ix, ty, S(19), AU.ink, iw, 0); }
		ty += S(48);
		const char *hint = scr != SC_LOAD ? (s->used ? "Save here. It takes the place of this one." : "Save here")
		                                  : s->used ? "Load this save. You can undo it after." : "Nothing saved here yet";
		int can = scr != SC_LOAD || s->used, hx = ix;
		if (can) { au_badge(c, ix, ty, S(28), "A"); hx += S(38); }
		char l1[200], l2[200]; int n = wrap2(&F_REG, hint, S(18), c->w - S(30) - hx, l1, l2, sizeof l1, 1);
		text(c, &F_REG, l1, hx, ty + S(3), S(18), AU.ink, c->w - S(30) - hx, 0);
		if (n > 1) text(c, &F_REG, l2, hx, ty + S(28), S(18), AU.ink, c->w - S(30) - hx, 0);
		return;
	}
	au_piece(0, 0, 0, c->w, S(46), 0);
	char time_[48], save[100], l1[200], l2[200];
	fmt_dur(now_ms() - session_t0, time_, sizeof time_);
	int nb = newest_slot();
	if (nb >= 0) { char w[48]; when_text(SL[nb].mt, w, sizeof w); snprintf(save, sizeof save, "Slot %d, %s", nb + 1, w); }
	else snprintf(save, sizeof save, "None yet");
	if (!ra_has) {
		au_shot(c, S(134), S(56), S(372), S(279));
		au_piece(0, 0, S(350), c->w, S(420), 0);
		au_piece(0, 0, S(421), c->w, c->h, 0);
		int n = wrap2(&F_MED, gtitle, S(26), S(560), l1, l2, sizeof l1, 0), y = n > 1 ? S(352) : S(364);
		text(c, &F_MED, l1, c->w / 2.0f, y, S(26), AU.ink, S(580), 1);
		if (n > 1) text(c, &F_MED, l2, c->w / 2.0f, y + S(31), S(26), AU.ink, S(580), 1);
		int a = au_fact_w(c, "Playing for", time_), b = au_fact_w(c, "Last save", save), x = (c->w - a - b - S(14)) / 2;
		au_fact(c, x, S(424), "Playing for", time_);
		au_fact(c, x + a + S(14), S(424), "Last save", save);
		return;
	}
	/* with achievements: the game on the left, the latest ones beside it */
	au_shot(c, S(30), S(62), S(288), S(216));
	au_piece(0, 0, S(296), S(335), c->h, 0);
	au_piece(0, S(340), S(54), c->w, S(458), 1);
	int n = wrap2(&F_MED, gtitle, S(22), S(292), l1, l2, sizeof l1, 0), y = S(300);
	text(c, &F_MED, l1, S(28), y, S(22), AU.ink, S(292), 0); y += S(27);
	if (n > 1) { text(c, &F_MED, l2, S(28), y, S(22), AU.ink, S(292), 0); y += S(27); }
	au_fact(c, S(28), y + S(12), "Playing for", time_);
	au_fact(c, S(28), y + S(54), "Last save", save);
	int x0 = S(344), x1 = c->w - S(26), y0 = S(58), y1 = S(452);
	au_pane(c, x0, y0, x1, y1, S(20), S(2) < 1 ? 1 : S(2), AU.line, AU.card);
	text(c, &F_MED, "Achievements", x0 + S(18), y0 + S(16), S(19), AU.ink, 0, 0);
	char v[48]; snprintf(v, sizeof v, "%u / %u", ra_un, ra_tot);
	text_raw(c, &F_REG, v, x1 - S(18), y0 + S(18), S(16), AU.soft, 0, 2);
	int bx = x0 + S(18), bw = x1 - S(18) - bx, by = y0 + S(48), fw = (int)((long long)bw * ra_un / ra_tot);
	rrect(c, bx, by, bx + bw, by + S(8), S(4), AU.track, 1.0f);
	if (ra_un) rrect(c, bx, by, bx + (fw < S(8) ? S(8) : fw), by + S(8), S(4), AU.accent, 1.0f);
	if (!nrec) text(c, &F_REG, "None yet. Good luck!", bx, by + S(30), S(17), AU.soft, bw, 0);
	for (int i = 0; i < nrec; i++) {
		int ry = by + S(28) + i * S(102), bs = S(52), tx = bx + bs + S(12), tw = x1 - S(16) - tx;
		rrect(c, bx, ry, bx + bs, ry + bs, S(12), AU.slot, 1.0f);
		if (rec_img[i]) draw_img(c, rec_img[i], rec_w[i], rec_h[i], bx, ry, bs, S(12));
		int m = wrap2(&F_MED, REC[i].title, S(16), tw, l1, l2, sizeof l1, 0);
		text(c, &F_MED, l1, tx, ry, S(16), AU.ink, tw, 0);
		if (m > 1) text(c, &F_MED, l2, tx, ry + S(20), S(16), AU.ink, tw, 0);
		char w[48]; when_text((time_t)REC[i].when, w, sizeof w);
		text(c, &F_REG, w, tx, ry + (m > 1 ? S(42) : S(23)), S(14), AU.soft, tw, 0);
	}
}

/* ---------- the lower screen ---------- */
static void au_main_page(canvas *c, int gx0, int gx1)
{
	static const char *const name[6] = { "Continue", "Save", "Load", "Quick settings",
#ifndef AURORA_SD
		"Start again",
#else
		"More options",
#endif
		"Quit" };
	static const int icon[6] = { AI_PLAY, AI_SAVE, AI_LOAD, AI_QUICK,
#ifndef AURORA_SD
		AI_RESTART,
#else
		AI_MORE,
#endif
		AI_QUIT };
	au_header(c, "Paused", gtitle, 0);
	int gap = S(12), tw = (gx1 - gx0 - 2 * gap) / 3, th = S(144), y0 = S(54);
	for (int i = 0; i < 6; i++) {
		int x = gx0 + i % 3 * (tw + gap), y = y0 + i / 3 * (th + gap), sel = i == sel_main, is = sel ? S(84) : S(76);
		R_TILE[i] = (rect){ x, y, x + tw, y + th };
		au_piece(1, x, y, x + tw, y + th, 0);
		au_card(c, x, y, x + tw, y + th, S(24), sel);
		au_icon(c, icon[i], x + (tw - is) / 2, y + S(56) - is / 2, is);
		mq_pick = sel; text(c, &F_MED, name[i], x + tw / 2.0f, y + S(106), S(19), AU.ink, tw - S(20), 1); mq_pick = 0;
	}
	int y = y0 + 2 * (th + gap), rh = S(48);
	R_MBRI = (rect){ gx0, y, gx1, y + rh };
	au_piece(1, gx0, y, gx1, y + rh, 0);
	au_level(c, gx0, y, gx1, rh, sel_main == MAIN_BRI, AI_SUN, "Brightness", bri, &R_MBRI_BAR);
}
static void au_slots_page(canvas *c, int gx0, int gx1, int save)
{
	char sub[48]; snprintf(sub, sizeof sub, "Slot %d of %d", sel_slot + 1, NSLOT);
	au_header(c, save ? "Save" : "Load", sub, 1);
	int gap = S(10), y0 = S(54), cw = (gx1 - gx0 - 3 * gap) / 4, ch = S(176), nb = newest_slot();
	for (int n = 0; n < NSLOT; n++) {
		slot *sl = &SL[n];
		int x = gx0 + n % 4 * (cw + gap), y = y0 + n / 4 * (ch + gap), sel = n == sel_slot;
		R_SLOT[n] = (rect){ x, y, x + cw, y + ch };
		au_piece(1, x, y, x + cw, y + ch, 0);
		au_card(c, x, y, x + cw, y + ch, S(18), sel);
		char t[48]; snprintf(t, sizeof t, "%d", n + 1);
		text_raw(c, &F_MED, t, x + S(14), y + S(9), S(19), sl->used || save ? AU.ink : AU.soft, 0, 0);
		if (n == nb) {
			int w = (int)text_w(&F_MED, "Newest", S(13), 99) + S(16);
			rrect(c, x + cw - S(10) - w, y + S(10), x + cw - S(10), y + S(30), S(10), AU.accent, 1.0f);
			text(c, &F_MED, "Newest", x + cw - S(10) - w / 2.0f, au_mid(y + S(10), S(20), S(13)), S(13), AU.on_accent, 0, 1);
		}
		int ph_ = S(108), pw_ = ph_ * 2 / 3, px = x + (cw - pw_) / 2, py = y + S(37);
		if (sl->used && sl->pic && sl->pic_rows == 384) au_565(c, sl->pic, 384, px, py, pw_, ph_, S(8));
		else if (sl->used && sl->pic) { int w = cw - S(20); au_565(c, sl->pic, 192, x + S(10), py + (ph_ - w * 3 / 4) / 2, w, w * 3 / 4, S(8)); }
		else rrect(c, px, py, px + pw_, py + ph_, S(8), AU.track, .6f);
		if (sl->used) when_text(sl->mt, t, sizeof t); else snprintf(t, sizeof t, "Empty");
		text(c, &F_REG, t, x + cw / 2.0f, y + S(152), S(14), sel ? AU.ink : AU.soft, cw - S(12), 1);
	}
}
static void au_settings_page(canvas *c, int gx0, int gx1)
{
	au_header(c, "Quick settings", "", 1);
	int y = S(54), gap = nrows > 5 ? S(5) : S(10), rh = (S(392) - y - (nrows - 1) * gap) / nrows;
	if (rh > S(52)) rh = S(52);
	for (int r = 0; r < nrows; r++, y += rh + gap) {
		int sel = r == sel_set, id = rows[r];
		au_piece(1, gx0, y, gx1, y + rh, 0);
		R_ROW[r] = (rect){ gx0, y, gx1, y + rh }; R_BAR[r] = (rect){ 0, 0, 0, 0 };
		if (id == ROW_VOL) au_level(c, gx0, y, gx1, rh, sel, AI_VOLUME, "Volume", vol, &R_BAR[r]);
		else if (id == ROW_BRI) au_level(c, gx0, y, gx1, rh, sel, AI_SUN, "Brightness", bri, &R_BAR[r]);
		else if (id == ROW_MIC) au_row(c, gx0, y, gx1, rh, sel, AI_MIC, "Microphone", "Test and blow");
#ifndef AURORA_SD
		else if (id == ROW_CHEAT) {
			char v[32]; int n = H.cheat_count(H.ctx), on = 0;
			for (int i = 0; i < n; i++) on += H.cheat_get(H.ctx, i) != 0;
			if (n) snprintf(v, sizeof v, "%d of %d on", on, n); else snprintf(v, sizeof v, "None found");
			au_row(c, gx0, y, gx1, rh, sel, AI_CHEATS, "Cheats", v);
		} else au_row(c, gx0, y, gx1, rh, sel, AI_OPTION, H.opt_label(H.ctx, id - ROW_OPT), H.opt_value_name(H.ctx, id - ROW_OPT, H.opt_get(H.ctx, id - ROW_OPT)));
#endif
	}
	const char *help = "Left and right change it. It stays for the next game.";
	switch (rows[sel_set]) {
	case ROW_VOL: help = "Left and right change it, or slide the line"; break;
	case ROW_BRI: help = "Left and right change it, for both screens"; break;
	case ROW_MIC: help = "See if the microphone hears you, or let the game hear a blow"; break;
#ifndef AURORA_SD
	case ROW_CHEAT: help = "Codes for this game"; break;
#endif
	}
	au_piece(1, 0, S(396), c->w, S(426), 0);
	text(c, &F_REG, help, c->w / 2.0f, S(400), S(16), AU.ink, gx1 - gx0, 1);
}
#ifndef AURORA_SD
static void au_cheats_page(canvas *c, int gx0, int gx1)
{
	int n = H.cheat_count(H.ctx), on = 0;
	for (int i = 0; i < n; i++) on += H.cheat_get(H.ctx, i) != 0;
	char sub[48] = ""; if (n) snprintf(sub, sizeof sub, "%d of %d on", on, n);
	au_header(c, "Cheats", sub, 1);
	for (int r = 0; r < CHEAT_ROWS; r++) R_ROW[r] = (rect){ 0, 0, 0, 0 };
	if (!n) {
		au_card(c, gx0, S(54), gx1, S(250), S(24), 0);
		au_piece(1, gx0, S(54), gx1, S(250), 0);
		static const char *const l[] = { "No cheats for this game yet",
#ifdef AURORA_BF
			"They come with RetroArch's own update", "of its cheat list." };
#else
			"Put a cheat file named after the game", "in bananads/cheats on the card." };
#endif
		for (int i = 0; i < 3; i++) text(c, i ? &F_REG : &F_MED, l[i], c->w / 2.0f, S(104) + i * S(30) + (i ? S(8) : 0), i ? S(17) : S(22), i ? AU.soft : AU.ink, gx1 - gx0 - S(32), 1);
		return;
	}
	int rh = S(42), gap = S(6), y = S(54);
	if (sel_cheat >= n) sel_cheat = n - 1;
	if (sel_cheat < top_cheat) top_cheat = sel_cheat;
	if (sel_cheat >= top_cheat + CHEAT_ROWS) top_cheat = sel_cheat - CHEAT_ROWS + 1;
	for (int r = 0; r < CHEAT_ROWS && top_cheat + r < n; r++, y += rh + gap) {
		int i = top_cheat + r, sel = i == sel_cheat, o = H.cheat_get(H.ctx, i) != 0;
		R_ROW[r] = (rect){ gx0, y, gx1, y + rh };
		au_piece(1, gx0, y, gx1, y + rh, 0);
		au_card(c, gx0, y, gx1, y + rh, S(16), sel);
		/* a switch: its knob on the right when it is on */
		int sw = S(46), sh = S(24), sx = gx1 - S(16) - sw, sy = y + (rh - sh) / 2, k = sh - S(6);
		rrect(c, sx, sy, sx + sw, sy + sh, sh / 2.0f, o ? AU.accent : AU.track, 1.0f);
		int kx = o ? sx + sw - S(3) - k : sx + S(3);
		rrect(c, kx, sy + S(3), kx + k, sy + S(3) + k, k / 2.0f, o ? AU.on_accent : AU.card, 1.0f);
		text_raw(c, &F_REG, H.cheat_name(H.ctx, i), gx0 + S(18), au_mid((float)y, (float)rh, S(18)), S(18), AU.ink, sx - gx0 - S(34), 0);
	}
	if (n > CHEAT_ROWS) {	/* where in the list */
		int t0 = S(54), all = CHEAT_ROWS * (rh + gap) - gap, h = all * CHEAT_ROWS / n;
		if (h < S(20)) h = S(20);
		int t = t0 + (int)((long long)(all - h) * top_cheat / (n - CHEAT_ROWS));
		rrect(c, gx1 + S(6), t, gx1 + S(11), t + h, S(2), AU.soft, 1.0f);
	}
	au_piece(1, gx1 + 1, S(54), c->w, S(396), 0);
	au_piece(1, 0, S(396), c->w, S(426), 0);
	text(c, &F_REG, "Some codes only work after the game starts again", c->w / 2.0f, S(400), S(16), AU.ink, gx1 - gx0, 1);
}
#endif
static void au_keys_page(canvas *c, int gx0, int gx1)
{
	au_header(c, "Buttons", "while you play", 1);
	int y0 = S(54), rh = (S(410) - y0) / (nkeys > 8 ? nkeys : 8), y = y0 + S(6);
	au_card(c, gx0, y0, gx1, y0 + nkeys * rh + S(12), S(20), 0);
	au_piece(1, gx0, y0, gx1, y0 + nkeys * rh + S(12), 0);
	for (int i = 0; i < nkeys; i++, y += rh) {
		if (i) fill(c, gx0 + S(16), y, gx1 - S(16), y + (S(1) < 1 ? 1 : S(1)), AU.line, 1.0f);
		if (KEYS[i].keys[0]) {
			int kh = rh - S(10), kw = (int)text_w_raw(&F_MED, KEYS[i].keys, S(15), 99) + S(20);
			rrect(c, gx0 + S(14), y + S(5), gx0 + S(14) + kw, y + S(5) + kh, kh / 2.0f, AU.accent, 1.0f);
			text_raw(c, &F_MED, KEYS[i].keys, gx0 + S(14) + kw / 2.0f, au_mid(y + S(5), (float)kh, S(15)), S(15), AU.on_accent, 0, 1);
		} else text(c, &F_REG, "Not set", gx0 + S(24), au_mid((float)y, (float)rh, S(16)), S(16), AU.soft, 0, 0);
		text(c, &F_REG, KEYS[i].what, gx0 + S(230), au_mid((float)y, (float)rh, S(17)), S(17), AU.ink, gx1 - gx0 - S(246), 0);
	}
}
static void au_mic_page(canvas *c, int gx0, int gx1)
{
	au_header(c, "Microphone", "", 1);
	float lv = 0, fl = 0, th = 0; int st = AU_MIC(&lv, &fl, &th);
	/* over the room's own noise; a sound counts past the line (the middle setting's, when it is off). The bar goes up at
	 * once and down slowly, on a square root: a soft sound moves it too */
	float line = th > 0 ? th : .15f, v = lv - fl - .015f;
	int heard = st == 1 && lv - fl > line;
	static float shown;
	if (v < 0) v = 0;
	shown = v > shown ? v : shown * .8f;
	int y0 = S(54), y1 = S(300), a = gx0 + S(24), b = gx1 - S(24), by = y0 + S(92), bh = S(44);
	au_card(c, gx0, y0, gx1, y1, S(24), heard);
	au_piece(1, gx0, y0, gx1, y1, 0); au_piece(1, 0, y1, c->w, S(426), 0);
	au_chosen = (rect){ 0, 0, 0, 0 };
	text(c, &F_MED, "Blow or talk", a, y0 + S(24), S(23), AU.ink, 0, 0);
	const char *say = st < 0 ? "No microphone found" : st == 0 ? "Starting..." : heard ? "Heard!" : "Listening";
	int w = (int)text_w(&F_MED, say, S(16), 99) + S(28);
	rrect(c, b - w, y0 + S(22), b, y0 + S(54), S(16), heard ? AU.accent : AU.slot, 1.0f);
	text(c, &F_MED, say, b - w / 2.0f, au_mid(y0 + S(22), S(32), S(16)), S(16), heard ? AU.on_accent : AU.soft, 0, 1);
	#define AU_AT(v) ((int)((b - a) * sqrtf(fminf(fmaxf((v) / .4f, 0.0f), 1.0f))))
	int full = AU_AT(shown), lx = a + AU_AT(line - .015f);
	rrect(c, a, by, b, by + bh, bh / 2.0f, AU.track, 1.0f);
	if (full > 0) rrect(c, a, by, a + (full < bh ? bh : full), by + bh, bh / 2.0f, heard ? AU.accent : AU.soft, 1.0f);
	#undef AU_AT
	rrect(c, lx - S(2), by - S(10), lx + S(2), by + bh + S(10), S(2), AU.warn, 1.0f);
	const char *msg = th > 0 ? "The game hears what goes past the red line" : "The microphone is off, so the game only hears the blow from A";
	#ifndef AURORA_SD
	if (th <= 0) msg = "The game hears everything the microphone does";
	#endif
	text(c, &F_REG, msg, c->w / 2.0f, by + bh + S(32), S(17), AU.ink, b - a, 1);
	text(c, &F_REG, "It doesn't hear you? A makes the game hear a blow for 3 seconds.", c->w / 2.0f, y1 + S(22), S(16), AU.ink, gx1 - gx0, 1);
}
static void draw_bottom(void)
{
	canvas *c = &CV[1];
	au_paper(c);
	FLY[1].n = 0; au_chosen = (rect){ 0, 0, 0, 0 };
	au_piece(1, 0, 0, c->w, S(52), 0);
	int gx0 = S(22), gx1 = c->w - S(22);
	int s = scr == SC_OVERWRITE ? SC_SAVE : scr == SC_QUIT || scr == SC_QUIT_NOSAVE ? SC_MAIN : scr;
#ifndef AURORA_SD
	if (scr == SC_RESTART) s = SC_MAIN;
#endif
	if (scr == SC_BUSY) {
		int w = S(420), h = S(170), x0 = (c->w - w) / 2, y0 = (c->h - h) / 2;
		au_card(c, x0, y0, x0 + w, y0 + h, S(26), 0);
		au_icon(c, AI_SAVE, x0 + (w - S(56)) / 2, y0 + S(22), S(56));
		text(c, &F_MED, busy_msg, c->w / 2.0f, y0 + S(90), S(23), AU.ink, w - S(40), 1);
		text(c, &F_REG, "One moment...", c->w / 2.0f, y0 + S(124), S(17), AU.soft, 0, 1);
		return;
	}
	const char *yes = "Choose";
	if (s == SC_MAIN) au_main_page(c, gx0, gx1);
	else if (s == SC_SAVE || s == SC_LOAD) { au_slots_page(c, gx0, gx1, s == SC_SAVE); yes = s == SC_SAVE ? "Save" : "Load"; }
	else if (s == SC_SET) { au_settings_page(c, gx0, gx1); yes = rows[sel_set] == ROW_MIC ? "Open" : "OK"; }
	else if (s == SC_KEYS) { au_keys_page(c, gx0, gx1); yes = "OK"; }
	else if (s == SC_MIC) { au_mic_page(c, gx0, gx1); yes = "Blow"; }
#ifndef AURORA_SD
	if (s == SC_SET && rows[sel_set] == ROW_CHEAT) yes = "Open";
	if (s == SC_CHEAT) { au_cheats_page(c, gx0, gx1); yes = !H.cheat_count(H.ctx) ? "OK" : H.cheat_get(H.ctx, sel_cheat) ? "Turn off" : "Turn on"; }
#endif
	int fy = c->h - S(50);
	au_piece(1, 0, fy, c->w, c->h, 0);
	R_FOOT_L = au_button(c, gx0, fy, 0, "B", s == SC_MAIN ? "Continue" : "Back", 0);
	R_FOOT_R = au_button(c, gx1, fy, 1, "A", yes, 1);
	R_UNDO = R_KEYS = (rect){ 0, 0, 0, 0 };
	if (s == SC_LOAD && undo_ok) R_UNDO = au_button(c, R_FOOT_R.x0 - S(12), fy, 1, "Y", "Undo last load", 0);
	else if (s == SC_MAIN && AU_HAS_KEYS) R_KEYS = au_button(c, R_FOOT_R.x0 - S(12), fy, 1, "X", "Buttons", 0);
	if (s == SC_SET && lang_active() && *lang_by()) {	/* who translated the menu */
		char credit[160]; snprintf(credit, sizeof credit, "%s · %s", lang_name(), lang_by()); lang_keep(credit);
		text(c, &F_REG, credit, c->w / 2.0f, fy + S(11), S(14), AU.ink, S(260), 1);
	}
	const char *lost = "Anything since your last save will be lost.", *kept = "Your spot is kept. Next time you go on right here.";
	if (scr == SC_OVERWRITE) {
		char t[64], w[48], b[160]; snprintf(t, sizeof t, "Replace slot %d?", sel_slot + 1);
		when_text(SL[sel_slot].mt, w, sizeof w);
		snprintf(b, sizeof b, "What was saved there (%s) goes away.", w);
		au_ask(c, t, b, "Cancel", "Replace", 0, 0);
	} else if (scr == SC_QUIT) {
		if (AU_CAN_DROP) au_ask(c, "Stop playing?", kept, "Keep playing", "Quit", 0, "Quit without keeping my spot");
		else au_ask(c, "Stop playing?", AU_RESUME ? kept : lost, "Keep playing", "Quit", !AU_RESUME, 0);
	} else if (scr == SC_QUIT_NOSAVE) au_ask(c, "Quit without keeping your spot?", lost, "Cancel", "Quit", 1, 0);
#ifndef AURORA_SD
	else if (scr == SC_RESTART) au_ask(c, "Start the game again?", "Back to its title screen. Anything since your last save will be lost.", "Keep playing", "Start again", 1, 0);
#endif
}
