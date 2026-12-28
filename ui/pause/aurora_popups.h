/* Aurora OS: what a game shows over itself: an achievement or a message, the volume or brightness after its key, and the
 * speed. menu.c's bmenu_overlay (BananaDS's and BananaFront's) slides them in; here is how they look. */
static void ov_card(canvas *c, int x0, int y0, int x1, int y1, float rad)
{
	box(c, x0, y0, x1, y1, rad, S(2) < 1 ? 1 : S(2), AU.line, AU.card);
}
static void ov_draw_popup(canvas *c)
{
	aurora_ready();
	int x0 = S(8), y0 = S(5), x1 = c->w - S(8), y1 = c->h - S(5), bs = y1 - y0 - S(14), x = x0 + S(10), y = y0 + S(7), w = 0, h = 0, n;
	ov_card(c, x0, y0, x1, y1, (float)S(20));
	uint8_t *img = *op_badge ? stbi_load(op_badge, &w, &h, &n, 4) : 0;
	if (img) { draw_img(c, img, w, h, x, y, bs, (float)S(12)); stbi_image_free(img); }
	else au_icon(c, op_accent == 0xffd84a ? AI_CHEATS : AI_PLAY, x, y, bs);
	float tx = (float)(x + bs + S(14)), room = x1 - S(16) - tx;
	text(c, &F_MED, op_l1, tx, (float)(y0 + S(9)), (float)S(17), op_accent == 0xffd84a ? AU.accent : AU.ink, room, 0);
	text(c, &F_REG, op_l2, tx, (float)(y0 + S(32)), (float)S(18), op_accent == 0xffd84a ? AU.ink : AU.soft, room, 0);
}
static void ov_draw_level(canvas *c)	/* (c is exactly the card) */
{
	aurora_ready();
	int is = c->h - S(12), a = S(10) + is + S(12), b = c->w - S(66), th = S(8), y = (c->h - th) / 2, k = a + (b - a) * (ov_pct < 0 ? 0 : ov_pct) / 100;
	char t[8]; snprintf(t, sizeof t, "%d%%", ov_pct);
	ov_card(c, 0, 0, c->w, c->h, c->h / 2.0f);
	au_icon(c, ov_kind ? AI_SUN : AI_VOLUME, S(10), S(6), is);
	rrect(c, a, y, b, y + th, th / 2.0f, AU.track, 1.0f);
	if (k - a >= th) rrect(c, a, y, k, y + th, th / 2.0f, AU.accent, 1.0f);
	text_raw(c, &F_MED, t, (float)(c->w - S(16)), au_mid(0, (float)c->h, (float)S(18)), (float)S(18), AU.ink, 0, 2);
}
static void ov_draw_fps(canvas *c)
{
	aurora_ready();
	/* the game's own speed too, when its 3D is slower than the emulator */
	char t[40], f[16];
	if (of_game >= 0 && of_val - of_game >= 15) snprintf(t, sizeof t, "%d.%d FPS  emu %d", of_game / 10, of_game % 10, (of_val + 5) / 10);
	else snprintf(t, sizeof t, "%d.%d FPS", of_val / 10, of_val % 10);
	ov_card(c, 0, 0, c->w, c->h, c->h / 2.0f);
	text_raw(c, &F_MED, t, (float)S(14), au_mid(0, (float)c->h, (float)S(16)), (float)S(16), AU.ink, 0, 0);
	if (!of_ff) return;
	if (of_ff == 99) snprintf(f, sizeof f, "Max"); else snprintf(f, sizeof f, "%dx", of_ff);
	text_raw(c, &F_MED, f, (float)(c->w - S(14)), au_mid(0, (float)c->h, (float)S(16)), (float)S(16), AU.accent, 0, 2);
}
