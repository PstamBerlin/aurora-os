/* Starlight's menu inside a game (ui/pause), in the emulator's own menu.c: every page on a pretend console, drawn at both
 * consoles' sizes in every look; pictures of them when a folder is given. pause-menu-test.sh builds and runs it; MENU is
 * the emulator's menu.c with our patch, AURORA_IS which one (1 SuperDrastic, 2 BananaDS, 3 BananaFront). */
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <pthread.h>
#ifdef __APPLE__
#define st_mtim st_mtimespec
#define pthread_setname_np(t, n) ((void)(n))
#endif
static long long clock_now = 1000;	/* the pretend clock: only the test moves it */
static int test_clock(clockid_t id, struct timespec *t) { (void)id; t->tv_sec = clock_now / 1000; t->tv_nsec = clock_now % 1000 * 1000000; return 0; }
static int test_sleep(unsigned us) { clock_now += us / 1000 + 12; return 0; }	/* (a picture takes a while too) */
#define clock_gettime test_clock
#define usleep test_sleep
#include MENU
#undef clock_gettime
#undef usleep
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

/* ---------- the pretend console ---------- */
static int W_ = 640, H__ = 480, frames[2], ach;
static uint32_t *screen_[2], *game_;
static int t_canvas(int i, uint32_t **px, int *pitch, int *w, int *h)
{
#ifdef AURORA_BF
	if (!i) return -1;
#endif
	*px = screen_[i]; *pitch = W_ * 4; *w = W_; *h = H__;
	return 0;
}
static int t_grab(uint32_t *d) { memcpy(d, game_, (size_t)W_ * H__ * 4); return 1; }
int lang_init(const char *p) { (void)p; return 0; }
int lang_active(void) { return 0; }
const char *lang_name(void) { return "English"; }
const char *lang_by(void) { return ""; }
const char *lang_tr(const char *s) { return s; }
void lang_keep(const char *s) { (void)s; }
int lang_cjk(int c) { (void)c; return 0; }
int lang_break_between(int a, int b) { (void)a; (void)b; return 0; }
int banana_setting(const char *k, char *o, int n) { (void)k; (void)o; (void)n; return 0; }
int banana_menu_sounds(void) { return 0; }
int ra_progress(unsigned *u, unsigned *t) { *u = 7; *t = 24; return ach; }
int ra_recent(ra_recent_t *o, int max)
{
	static const char *const name[] = { "First Steps", "The Long Way Round the Mountain", "Night Owl" };
	for (int i = 0; i < 3 && i < max; i++) { memset(&o[i], 0, sizeof o[i]); snprintf(o[i].title, sizeof o[i].title, "%s", name[i]); o[i].when = time(0) - 4000 * (i + 1); }
	return max < 3 ? max : 3;
}
#ifdef AURORA_BF
uint32_t *bf_frame_rgb(unsigned *w, unsigned *h)	/* a Game Boy's picture: the smallest there is */
{
	uint32_t *o = malloc(160 * 144 * 4);
	for (int y = 0; y < 144; y++) for (int x = 0; x < 160; x++) o[y * 160 + x] = game_[(y * H__ / 144) * W_ + x * W_ / 160];
	*w = 160; *h = 144;
	return o;
}
#endif
#ifdef AURORA_SD
volatile int dsflip_hold, dsflip_swap;
int dsflip_menu_canvas(int i, uint32_t **px, int *p, int *w, int *h) { return t_canvas(i, px, p, w, h); }
void dsflip_menu_show(int i, int k) { (void)k; frames[i]++; }
int dsflip_menu_grab_top(uint32_t *d, int p, int w, int h) { (void)p; (void)w; (void)h; return t_grab(d); }
int dsflip_battery(int *c) { *c = 0; return 78; }
int dsflip_drastic_menu(void) { return 0; }
void dsflip_mic_key(int d) { (void)d; }
void dsflip_toast(const char *a, const char *b, uint32_t c, int d) { (void)a; (void)b; (void)c; (void)d; }
void dsflip_log(const char *f, ...) { va_list a; va_start(a, f); if (getenv("PAUSE_LOG")) vfprintf(stderr, f, a); va_end(a); }
int lid_home_pressed(void) { return 0; }
int lid_home_on(void) { return 1; }
long long lid_wall_ms(void) { return 0; }
int lid_vol_since(long long s) { (void)s; return 0; }
void cpugov_boost(int ms) { (void)ms; }
void cpugov_menu(int o) { (void)o; }
void SDL_PauseAudio(int o) { (void)o; }
int SDL_PushEvent(void *e) { (void)e; return 0; }
void audio_mute(int o) { (void)o; }
int audio_ui_load(int i, const int16_t *p, int f, int r, int c) { (void)i; (void)p; (void)f; (void)r; (void)c; return 0; }
void audio_ui_play(int i) { (void)i; }
int audio_mic_meter(float *l, float *f, float *t) { *l = .2f; *f = .02f; *t = .1f; return 1; }
void audio_mic_quiet(int o) { (void)o; }
int resume_control_button(const char *n) { (void)n; return -1; }
int resume_menu_save(const char *p, const char *a, const char *b) { (void)p; (void)a; (void)b; return 0; }
int resume_menu_load(const char *p, const char *q, const char *a, const char *b) { (void)p; (void)q; (void)a; (void)b; return 0; }
int resume_menu_busy(void) { return 0; }
void resume_press(int b) { (void)b; }
void resume_hotkey_state(int s) { (void)s; }
int resume_quit(void) { return 0; }
void resume_quit_nosave(void) {}
int resume_on(void) { return 1; }
int resume_quit_pending(void) { return 0; }
int resume_exit_combo(int *a, int *b, int *c, int *d) { *a = 9; *b = 8; *c = 10; *d = -1; return 1; }
#else
int ra_popup_take(char *a, int n, char *b, int m, char *c, int k, uint32_t *u, int *ms) { (void)a; (void)n; (void)b; (void)m; (void)c; (void)k; (void)u; (void)ms; return 0; }
static int h_canvas(void *x, int i, uint32_t **px, int *p, int *w, int *h) { (void)x; return t_canvas(i, px, p, w, h); }
static void h_show(void *x, int i, int k) { (void)x; (void)k; frames[i]++; }
static int h_grab(void *x, uint32_t *d, int p, int w, int h) { (void)x; (void)p; (void)w; (void)h; return t_grab(d); }
static int h_battery(void *x, int *c) { (void)x; *c = 0; return 78; }
static int h_mic(void *x, float *l, float *f, float *t) { (void)x; *l = .2f; *f = .02f; *t = .1f; return 1; }
static void h_quit(void *x) { (void)x; }
static int h_hotkey(void *x, int i, const char **k, const char **w)
{
	static const char *const l[][2] = { { "F / HOME", "This menu" }, { "F + R", "Save to slot 1" }, { "F + L", "Load slot 1" }, { "F + SELECT", "Swap screens" }, { "R2", "Fast-forward" }, { "F + START", "Keep your spot and quit" } };
	(void)x; if (i >= 6) return 0;
	*k = l[i][0]; *w = l[i][1]; return 1;
}
static int h_two(void *x) { (void)x; return 5; }
static const char *h_label(void *x, int i) { static const char *const l[] = { "Shader", "Edge marking", "Fog", "Smooth text", "Screens" }; (void)x; return l[i]; }
static int h_n(void *x, int i) { (void)x; (void)i; return 2; }
static const char *h_value(void *x, int i, int v) { (void)x; (void)i; return v ? "On" : "Off"; }
static int h_get(void *x, int i) { (void)x; return i & 1; }
static int cheats_ = 11;
static int h_cheats(void *x) { (void)x; return cheats_; }
static const char *h_cheat(void *x, int i) { (void)x; return i % 2 ? "All levels open" : "Endless time"; }
#endif

/* ---------- the test ---------- */
static int bad;
static const char *out_dir, *look_name = "white";
#define CHECK(ok, ...) do { if (!(ok)) { bad++; printf("FAILED: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void picture(const char *name)
{
	if (!out_dir) return;
	for (int i = 0; i < 2; i++) {
		char p[600]; snprintf(p, sizeof p, "%s/%s-%d-%s-%s.png", out_dir, look_name, W_, name, i ? "low" : "top");
		uint8_t *rgb = malloc((size_t)W_ * H__ * 3);
		for (int k = 0; k < W_ * H__; k++) { rgb[k * 3] = screen_[i][k] >> 16; rgb[k * 3 + 1] = screen_[i][k] >> 8; rgb[k * 3 + 2] = screen_[i][k]; }
		stbi_write_png(p, W_, H__, 3, rgb, W_ * 3);
		free(rgb);
	}
}
static void settle(void) { for (int i = 0; i < 90 && (au_moving(0) || au_moving(1) || dirty_top || dirty_bot); i++) { redraw(); clock_now += 16; } }
static int inside(rect r) { return r.x0 >= 0 && r.y0 >= 0 && r.x1 <= W_ && r.y1 <= H__ && r.x1 > r.x0 && r.y1 > r.y0; }
static void page(int s, const char *name)	/* go there, see it move, and see it whole at the end */
{
	scr = s; dirty_top = dirty_bot = 1;
	int before = frames[1];
	redraw();
	CHECK(FLY[1].n <= 16, "%s: %d pieces", name, FLY[1].n);
	for (int i = 0; i < FLY[1].n; i++) { rect r = FLY[1].part[i].r; CHECK(r.x0 >= 0 && r.y0 >= 0 && r.x1 <= W_ && r.y1 <= H__, "%s: piece %d leaves the screen", name, i); }
	if (s != SC_BUSY) CHECK(au_moving(1), "%s doesn't move in", name);
	settle();
	CHECK(!au_moving(1) && frames[1] > before + (s == SC_BUSY ? 0 : 8), "%s: %d pictures", name, frames[1] - before);
	CHECK(!memcmp(screen_[1], CV[1].px, (size_t)W_ * H__ * 4), "%s: what is left on the screen isn't the page", name);
	if (s != SC_BUSY) { CHECK(inside(R_FOOT_L) && inside(R_FOOT_R) && R_FOOT_L.x1 < R_FOOT_R.x0, "%s: the buttons at the bottom", name); }
	/* every part of the page belongs to a piece: anything else would only appear at the very end */
	if (s != SC_BUSY && s != SC_QUIT && s != SC_OVERWRITE && s != SC_QUIT_NOSAVE) {
		long lost = 0;
		for (int y = 0; y < H__; y++) for (int x = 0; x < W_; x++) {
			if (CV[1].px[y * W_ + x] == FLY[1].paper[y * W_ + x]) continue;
			int in = 0;
			for (int i = 0; i < FLY[1].n && !in; i++) { rect r = FLY[1].part[i].r; in = x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1; }
			lost += !in;
		}
		CHECK(!lost, "%s: %ld dots of it belong to no piece", name, lost);
	}
	picture(name);
}
static void all(int w, int h, const char *look, const char *name)
{
	W_ = w; H__ = h; look_name = name;
	FILE *f = fopen(getenv("BANANA_SETTINGS"), "w"); fprintf(f, "music = on\naurora_look = %s\n", look); fclose(f);
	for (int i = 0; i < 2; i++) { free(screen_[i]); screen_[i] = calloc((size_t)w * h, 4); free(FLY[i].paper); free(FLY[i].out); free(FLY[i].under); FLY[i].paper = FLY[i].out = FLY[i].under = 0; }
	for (int i = 0; i < au_nkept; i++) free(au_kept[i].px);
	au_nkept = 0; free(au_page); au_page = 0; free(au_game); au_game = 0; free(game_);
	game_ = malloc((size_t)w * h * 4);
	int gw = 0, gh = 0, gn; uint8_t *shot = getenv("PAUSE_GAME") ? stbi_load(getenv("PAUSE_GAME"), &gw, &gh, &gn, 3) : 0;
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		const uint8_t *q = shot ? shot + ((size_t)(y * gh / h) * gw + x * gw / w) * 3 : 0;
		game_[y * w + x] = q ? (uint32_t)(q[0] << 16 | q[1] << 8 | q[2]) : (uint32_t)(((x * 8 / w + y * 6 / h) & 1) ? 0x3f8f6a : 0x79c98f);
	}
	if (shot) stbi_image_free(shot);
	inited = 0; CHECK(setup(), "the menu couldn't open"); if (!inited) return;
	snprintf(gtitle, sizeof gtitle, "Peter's Blocks"); gbase[0] = 'x';
	session_t0 = now_ms() - 37 * 60000;
	for (int n = 0; n < NSLOT; n++) {
		SL[n].used = n < 3; SL[n].mt = time(0) - 3000 * (n + 1);
		free(SL[n].pic); SL[n].pic = 0;
		if (n < 2) {
			SL[n].pic_rows = n ? 192 : 384; SL[n].pic = malloc(256 * 384 * 2);
			for (int y = 0; y < SL[n].pic_rows; y++) for (int x = 0; x < 256; x++) { uint32_t p = game_[(y % 192) * h / 192 * w + x * w / 256]; SL[n].pic[y * 256 + x] = (uint16_t)((p >> 19 & 31) << 11 | (p >> 10 & 63) << 5 | (p >> 3 & 31)); }
		}
	}
	vol = 60; bri = 45; sel_main = sel_set = 0; sel_slot = 1; open_ = 1; ach = 0; nrec = 0; ra_has = 0;
	make_rows(); make_keys(); grab_background();
	/* every word can be read on the glass, whatever the game shows */
	uint32_t *under = malloc((size_t)w * h * 4), *glass = malloc((size_t)w * h * 4);
	static const uint32_t shade[] = { 0, 0xffffff, 0xff0000, 0x00ff00, 0x2030ff, 0x808080, 0xffe000 };
	for (size_t n = 0; n < sizeof shade / sizeof *shade; n++) {
		for (int k = 0; k < w * h; k++) under[k] = k % w < w / 2 ? shade[n] : shade[(n + 1) % (sizeof shade / sizeof *shade)];
		au_glass(glass, w, h, under, w, h);
		float low = 99, quiet = 99;
		for (int k = 0; k < w * h; k += 997) { low = fminf(low, au_contrast(glass[k], AU.ink)); quiet = fminf(quiet, au_contrast(aurora_mix(glass[k], AU.card, AU_PANE), AU.soft)); }
		CHECK(low >= 4.5f && quiet >= 4.5f, "words on the glass over %06x: %.1f and %.1f to 1", shade[n], low, quiet);
	}
	free(under); free(glass);
	/* the way in, seen on the way */
	scr = SC_MAIN; dirty_top = dirty_bot = 1; redraw(); clock_now += 110; redraw(); picture("in1"); clock_now += 110; redraw(); picture("in2");
	au_was = -1;
	page(SC_MAIN, "main");
	for (int i = 0; i < 6; i++) CHECK(inside(R_TILE[i]), "tile %d", i);
#ifndef AURORA_BF
	CHECK(!memcmp(screen_[0], CV[0].px, (size_t)w * h * 4), "the upper screen isn't its page");
#endif
	/* another tile picked: it hops, and the page is whole again after it */
	nav(1, 0); redraw(); CHECK(sel_main == 1 && au_moving(1), "the picked tile doesn't hop"); settle();
	CHECK(!memcmp(screen_[1], CV[1].px, (size_t)w * h * 4), "the page after a hop");
	sel_main = 0;
	page(SC_SAVE, "save"); page(SC_LOAD, "load"); page(SC_SET, "settings"); page(SC_MIC, "mic");
	for (int r = 0; r < nrows; r++) CHECK(inside(R_ROW[r]) && R_ROW[r].y1 <= 400 * h / 480, "row %d", r);
	CHECK(bar_value(R_BAR[0], (R_BAR[0].x0 + R_BAR[0].x1) / 2, &CV[1]) == 50 && bar_value(R_BAR[0], 0, &CV[1]) == 0 && bar_value(R_BAR[0], w, &CV[1]) == 100, "a tap on the volume");
	page(SC_KEYS, "buttons");
#ifndef AURORA_SD
	page(SC_CHEAT, "cheats"); cheats_ = 0; page(SC_SET, "settings"); page(SC_CHEAT, "nocheats"); cheats_ = 11;
#endif
	page(SC_MAIN, "main"); page(SC_QUIT, "quit");
	CHECK(inside(R_DLG_A) && inside(R_DLG_B) && inside(R_DLG_X) && R_DLG_B.x1 < R_DLG_A.x0, "the question's buttons");
	scr = SC_MAIN; dirty_bot = 1; redraw(); CHECK(!au_moving(1), "an answered question's page moves");
	page(SC_SAVE, "save"); page(SC_OVERWRITE, "replace");
	CHECK(inside(R_DLG_A) && inside(R_DLG_B) && !R_DLG_X.x1, "the question's buttons");
	snprintf(busy_msg, sizeof busy_msg, "Saving to slot 2"); page(SC_BUSY, "busy");
	ach = 1; load_recent(); page(SC_MAIN, "achievements"); ach = 0;
	for (int i = 0; i < au_nkept; i++) CHECK(au_kept[i].px && au_kept[i].size > 0, "icon %d", au_kept[i].id);
	CHECK(au_nkept < 50, "%d icons are kept", au_nkept);
	/* and back to the game: at the end its picture fills the screen again */
	long long t = now_ms(); int n = frames[1];
	close_menu();
	CHECK(!open_ && now_ms() - t < 400 && frames[1] > n + 4, "closing took %lld ms, %d pictures", now_ms() - t, frames[1] - n);
#ifndef AURORA_BF
	CHECK(!memcmp(screen_[0], game_, (size_t)w * h * 4), "the game isn't whole when the menu has closed");
#endif
#ifndef AURORA_SD
	/* what comes over a game: the volume, a message */
	memcpy(screen_[0], game_, (size_t)w * h * 4);
	snprintf(op_l1, sizeof op_l1, "Achievement unlocked"); snprintf(op_l2, sizeof op_l2, "The Long Way Round the Mountain"); op_accent = 0xffd84a;
	canvas probe = { 0, w, h, w / 640.0f }, *c = &probe;
	CHECK(ov_make(&OP, w, S(72), 0, 0, c->s, ov_draw_popup), "a message");
	ov_blit(&OP, screen_[0], w, h, 0);
	ov_kind = 0; ov_pct = 60; CHECK(ov_make(&OV, S(310), S(42), (w - S(310)) / 2, S(90), c->s, ov_draw_level), "the volume");
	ov_blit(&OV, screen_[0], w, h, 0);
	of_val = 598; of_ff = 0; CHECK(ov_make(&OF, S(108), S(32), S(8), S(140), c->s, ov_draw_fps), "the speed");
	ov_blit(&OF, screen_[0], w, h, 0);
	picture("over"); of_val = -1;
#endif
}

/* the menu coming, being used and going again, as raw pictures for a film (60 a second, the two screens over each other) */
static FILE *film_;
static void shoot(int n)
{
	for (; n > 0; n--, clock_now += n % 3 ? 17 : 16) {
		redraw();
		for (int i = 0; i < 2; i++) fwrite(screen_[i], 4, (size_t)W_ * H__, film_);
	}
}
static void film(const char *path)
{
	if (!(film_ = fopen(path, "wb"))) return;
	int opt = open_; open_ = 1;
	memcpy(screen_[0], game_, (size_t)W_ * H__ * 4);
	for (int k = 0; k < W_ * H__; k++) screen_[1][k] = 0x101018;
	for (int n = 0; n < 40; n++) for (int i = 0; i < 2; i++) fwrite(screen_[i], 4, (size_t)W_ * H__, film_);
	grab_background(); scr = SC_MAIN; sel_main = 0; dirty_top = dirty_bot = 1; shoot(75);
	for (int i = 0; i < 3; i++) { nav(1, 0); shoot(24); }
	static const int to[] = { SC_SET, SC_MAIN, SC_SAVE, SC_MAIN, SC_QUIT, SC_MAIN };
	for (int i = 0; i < 6; i++) { scr = to[i]; dirty_top = dirty_bot = 1; shoot(to[i] == SC_MAIN ? 50 : 70); }
	open_ = opt;
	fclose(film_);
}

int main(int argc, char **argv)
{
	out_dir = argc > 1 ? argv[1] : 0;
	stbi_write_png_compression_level = 2;	/* (quick) */
#ifndef AURORA_SD
	H = (bmenu_host){ 0 };
	H.canvas = h_canvas; H.show = h_show; H.grab_top = h_grab; H.battery = h_battery; H.quit = H.quit_nosave = h_quit; H.hotkey = h_hotkey; H.resume_on = 1;
	H.opt_count = h_two; H.opt_label = h_label; H.opt_values = h_n; H.opt_value_name = h_value; H.opt_get = h_get; H.cheat_count = h_cheats; H.cheat_name = h_cheat; H.cheat_get = h_get;
#ifndef AURORA_BF
	H.mic_meter = h_mic;
#endif
#endif
	static const char *const look[] = { "", "-cozy", "-night", "-clear" }, *const name[] = { "white", "cozy", "night", "clear" };
	for (int i = 0; i < 4; i++) { all(640, 480, look[i], name[i]); all(1024, 768, look[i], name[i]); }
	if (getenv("PAUSE_FILM")) { all(640, 480, "", "white"); film(getenv("PAUSE_FILM")); }
	printf(bad ? "%d checks failed\n" : "all checks passed\n", bad);
	return bad != 0;
}
