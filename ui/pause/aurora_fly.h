/* Aurora OS's menu inside a game: how it moves (aurora_pause.h draws it). A page is drawn once, whole, and says which
 * rectangles of it are pieces (au_piece); while it arrives, each picture shown is the paper with the pieces copied to
 * where they are by then, which is cheap enough for every frame. Nothing here waits: a button pressed on the way in
 * counts at once. Only closing the menu holds the game back, for the moment the picture needs to grow. */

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

enum { AF_NONE, AF_OPEN, AF_DEEPER, AF_BACK, AF_ASK, AF_HOP };
typedef struct { rect r; int side; } au_part;	/* side: which way it comes from, for the upper screen (0: below, 1: the right) */
static struct {
	int kind;
	long long t0;
	au_part part[16];
	int n;
	uint32_t *paper, *out, *under;	/* what the pieces fly over; the picture being shown; a question's page, dimmed */
} FLY[2];
static uint32_t *au_page;	/* the page a question is asked over, before it is dimmed */
static rect au_chosen, au_was_chosen;	/* the lower screen's picked thing */
static int au_was = -1;	/* the page last shown */
static rect au_shot_at;	/* where the upper screen has the game's picture (empty: nowhere) */

static uint32_t *au_buffer(uint32_t **p, int i) { return *p ? *p : (*p = malloc((size_t)pw[i] * ph[i] * 4)); }
static void au_piece(int i, int x0, int y0, int x1, int y1, int side)
{
	if (FLY[i].n < (int)(sizeof FLY[i].part / sizeof *FLY[i].part)) FLY[i].part[FLY[i].n++] = (au_part){ { x0, y0, x1, y1 }, side };
}
static uint32_t au_lerp(uint32_t a, uint32_t b, uint32_t k)	/* k of 256 of b in a */
{
	uint32_t rb = ((a & 0xff00ff) * (256 - k) + (b & 0xff00ff) * k) >> 8, g = ((a & 0xff00) * (256 - k) + (b & 0xff00) * k) >> 8;
	return (rb & 0xff00ff) | (g & 0xff00);
}
/* a rectangle of the drawn page, moved, drawn sc times its size round its middle and a of 256 visible; where it is only
 * the paper it was drawn on, nothing */
static void au_copy(int i, const uint32_t *from, const uint32_t *paper, rect r, int dx, int dy, float sc, uint32_t a)
{
	uint32_t *out = FLY[i].out;
	int W = pw[i], H_ = ph[i], w = r.x1 - r.x0, h = r.y1 - r.y0;
	int tw = (int)(w * sc + .5f), th = (int)(h * sc + .5f), tx = r.x0 + dx + (w - tw) / 2, ty = r.y0 + dy + (h - th) / 2;
	if (tw < 1 || th < 1 || !a) return;
	for (int y = ty < 0 ? 0 : ty; y < ty + th && y < H_; y++) {
		int v = r.y0 + (tw == w ? y - ty : (y - ty) * h / th);
		if (v < 0 || v >= H_) continue;
		const uint32_t *s = from + (size_t)v * W, *p = paper + (size_t)v * W;
		uint32_t *d = out + (size_t)y * W;
		for (int x = tx < 0 ? 0 : tx; x < tx + tw && x < W; x++) {
			int u = r.x0 + (tw == w ? x - tx : (x - tx) * w / tw);
			if (u < 0 || u >= W || s[u] == p[u]) continue;
			d[x] = a >= 256 ? s[u] : au_lerp(d[x], s[u], a);
		}
	}
}
/* the game's picture anywhere between its card (t 0) and the whole screen (t 1) */
static void au_game_at(float t)
{
	canvas o = { FLY[0].out, pw[0], ph[0], pw[0] / 640.0f }, *c = &o;
	rect a = au_shot_at;
	float x0 = a.x0 - a.x0 * t, y0 = a.y0 - a.y0 * t, x1 = a.x1 + (c->w - a.x1) * t, y1 = a.y1 + (c->h - a.y1) * t;
	int X0 = (int)floorf(x0 + .5f), Y0 = (int)floorf(y0 + .5f), w = (int)(x1 - x0 + .5f), h = (int)(y1 - y0 + .5f), e = S(4);
	float rad = S(16) * (t > 1 ? 0 : t < 0 ? 1 : 1 - t);
	if (w < 1 || h < 1) return;
	if (t < 1) rrect(c, X0 - e, Y0 - e, X0 + w + e, Y0 + h + e, rad + e, AU.card, 1.0f);
	for (int y = Y0 < 0 ? 0 : Y0; y < Y0 + h && y < c->h; y++) {
		const uint32_t *s = au_game + (size_t)((y - Y0) * ph[0] / h) * pw[0];
		uint32_t *d = c->px + (size_t)y * c->w;
		int side = y - Y0 < rad || y - Y0 >= h - rad;
		for (int x = X0 < 0 ? 0 : X0; x < X0 + w && x < c->w; x++) {
			uint32_t p = s[(x - X0) * pw[0] / w];
			if (side && (x - X0 < rad || x - X0 >= w - rad)) blendpx(c, x, y, p, rr_cov(x - X0 + .5f, y - Y0 + .5f, 0, 0, (float)w, (float)h, rad));
			else d[x] = p;
		}
	}
}

/* the page changed (or the picked thing on it): what moves now */
static void au_notice(void)
{
	int now = scr, ask = now == SC_OVERWRITE || now == SC_QUIT || now == SC_QUIT_NOSAVE;
	int was_ask = au_was == SC_OVERWRITE || au_was == SC_QUIT || au_was == SC_QUIT_NOSAVE;
#ifndef AURORA_SD
	ask |= now == SC_RESTART; was_ask |= au_was == SC_RESTART;
#endif
	if (now == au_was) return;
	long long t = now_ms();
	int back = now == SC_MAIN || (now == SC_SET && au_was != SC_MAIN);
	if (au_was < 0) { FLY[0].kind = FLY[1].kind = AF_OPEN; FLY[0].t0 = FLY[1].t0 = t; }
	else if (now == SC_BUSY) FLY[0].kind = FLY[1].kind = AF_NONE;	/* (drawn once, and then the work) */
	else if (ask) { FLY[1].kind = AF_ASK; FLY[1].t0 = t; }
	else if (was_ask) FLY[1].kind = AF_NONE;
	else {
		FLY[1].kind = back ? AF_BACK : AF_DEEPER; FLY[1].t0 = t;
		if (now == SC_SAVE || now == SC_LOAD || au_was == SC_SAVE || au_was == SC_LOAD) FLY[0] = (__typeof__(FLY[0])){ FLY[1].kind, t, { { { 0, 0, 0, 0 }, 0 } }, 0, FLY[0].paper, FLY[0].out, FLY[0].under };
	}
	au_was = now;
	au_was_chosen = (rect){ -1, -1, -1, -1 };
}
/* screen i as it is at this moment into FLY[i].out; 0: it has arrived, the page itself is the picture */
static int au_compose(int i)
{
	int kind = FLY[i].kind;
	if (kind == AF_NONE || !au_buffer(&FLY[i].out, i)) return 0;
	const uint32_t *paper = i ? FLY[1].paper : bgtop, *page = CV[i].px;
	size_t all = (size_t)pw[i] * ph[i];
	float ms = (float)(now_ms() - FLY[i].t0), k = pw[i] / 640.0f;
	if (!paper || ms >= AU_MS + AU_STEP * FLY[i].n) { FLY[i].kind = AF_NONE; return 0; }
	if (kind == AF_HOP) {	/* the thing just picked hops */
		memcpy(FLY[i].out, page, all * 4);
		rect r = au_chosen;
		for (int y = r.y0; y < r.y1; y++) memcpy(FLY[i].out + (size_t)y * pw[i] + r.x0, paper + (size_t)y * pw[i] + r.x0, (size_t)(r.x1 - r.x0) * 4);
		au_copy(i, page, paper, r, 0, 0, .95f + .05f * au_curve(AU_POP, ms / AU_MS), 256);
		return 1;
	}
	if (kind == AF_ASK) {	/* the page dims and the question flies up from below */
		if (!au_page || !FLY[1].under) return 0;
		uint32_t dim = ms >= 160 ? 256 : (uint32_t)(ms * 256 / 160);
		if (dim == 256) memcpy(FLY[i].out, FLY[1].under, all * 4);
		else for (size_t n = 0; n < all; n++) FLY[i].out[n] = au_lerp(au_page[n], FLY[1].under[n], dim);
		for (int n = 0; n < FLY[i].n; n++)
			au_copy(i, page, FLY[1].under, FLY[i].part[n].r, 0, (int)((1 - au_curve(AU_TRAVEL, ms / AU_MS)) * 300 * k), 1, 256);
		return 1;
	}
	memcpy(FLY[i].out, paper, all * 4);
	for (int n = 0; n < FLY[i].n; n++) {
		float t = (ms - AU_STEP * n) / AU_MS, s = au_curve(AU_TRAVEL, t);
		int far = (int)((1 - s) * (kind == AF_OPEN ? 320 : 200) * k), sideways = kind == AF_DEEPER || kind == AF_BACK || FLY[i].part[n].side;
		if (kind == AF_OPEN && !FLY[i].part[n].r.y0) far = -far / 5;	/* what is at the top edge comes from above it */
		uint32_t a = t <= 0 ? 0 : t >= .3f ? 256 : (uint32_t)(t / .3f * 256);
		au_copy(i, page, paper, FLY[i].part[n].r, sideways ? kind == AF_BACK ? -far : far : 0, sideways ? 0 : far, 1, a);
	}
	if (!i && kind == AF_OPEN && au_has_game && au_shot_at.x1) au_game_at(1 - au_curve(AU_TRAVEL, ms / AU_MS));
	return 1;
}
static void show(int i);
static void au_show(int i)	/* the panel's next picture: the page, or the page on its way in */
{
	uint32_t *page = CV[i].px;
	if (au_compose(i)) CV[i].px = FLY[i].out;
	show(i);
	CV[i].px = page;
}
/* the lower page is drawn: a hop for what is picked now, if that is new and nothing else moves */
static void au_picked(void)
{
	rect a = au_chosen, b = au_was_chosen;
	if (b.x0 >= 0 && a.x1 && (a.x0 != b.x0 || a.y0 != b.y0) && (FLY[1].kind == AF_NONE || FLY[1].kind == AF_HOP)) { FLY[1].kind = AF_HOP; FLY[1].t0 = now_ms(); }
	au_was_chosen = a;
}
static int au_moving(int i) { return FLY[i].kind != AF_NONE; }

/* back to the game: its picture grows to the whole screen while the lower one's pieces drop out */
static void au_leave(void)
{
	int go = scr != SC_BUSY && scr != SC_QUIT && scr != SC_QUIT_NOSAVE;
	long long t0 = now_ms();
	au_was = -1;
	if (!go || !FLY[1].paper || !au_buffer(&FLY[0].out, 0) || !au_buffer(&FLY[1].out, 1)) { FLY[0].kind = FLY[1].kind = AF_NONE; return; }
	int top = au_has_game && au_shot_at.x1;
	uint32_t *page0 = CV[0].px, *page1 = CV[1].px;
	for (float t = 0; t < 1; ) {
		t = (now_ms() - t0) / 200.0f;
		if (t > 1) t = 1;
		if (top) { memcpy(FLY[0].out, page0, (size_t)pw[0] * ph[0] * 4); au_game_at(t * t * (3 - 2 * t)); CV[0].px = FLY[0].out; show(0); CV[0].px = page0; }
		memcpy(FLY[1].out, FLY[1].paper, (size_t)pw[1] * ph[1] * 4);
		for (int n = 0; n < FLY[1].n; n++) au_copy(1, page1, FLY[1].paper, FLY[1].part[n].r, 0, (int)(t * t * ph[1]), 1, 256);
		CV[1].px = FLY[1].out; show(1); CV[1].px = page1;
		usleep(4000);
	}
	FLY[0].kind = FLY[1].kind = AF_NONE;
}
