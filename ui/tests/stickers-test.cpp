// Starlight's stickers on a made-up handheld: how each looks, how they are earned, stuck on the home screen and on a
// Starfolk's card, moved, turned, resized and taken off by touch and by buttons, and that a restart finds them all again.
// stickers-test <theme assets> <out folder, ending in />
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#include "../src/menu/shell.h"
#include "../src/menu/ear.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

using aurora::Hand;
using aurora::Key;
using aurora::Stuck;
using menu::Shell;
using menu::Stickers;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static std::string out, root, assets;
static void put(const std::string& path, const std::string& text)
{
	const std::string at = root + path;
	for (size_t i = root.size(); (i = at.find('/', i + 1)) != std::string::npos;) mkdir(at.substr(0, i).c_str(), 0755);
	std::ofstream(at, std::ios::binary) << text;
}
static std::string read(const std::string& path)
{
	std::ifstream f(root + path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(f), {});
}
static bool there(const std::string& path) { return access((root + path).c_str(), F_OK) == 0; }

static void png(const std::string& name, const aurora::Canvas& c)
{
	std::vector<unsigned char> d(c.px.size() * 3);
	for (size_t i = 0; i < c.px.size(); i++) { d[i*3] = c.px[i] >> 16; d[i*3+1] = c.px[i] >> 8; d[i*3+2] = c.px[i]; }
	stbi_write_png((out + name + ".png").c_str(), c.w, c.h, 3, d.data(), c.w * 3);
}
static double now = 100;
static void shot(Shell& sh, const std::string& name, int w = 640)
{
	aurora::Canvas top(w, w * 3 / 4), bottom(w, w * 3 / 4);
	aurora::Status s; s.date = "Wed 30 Dec"; s.clock = "18:30"; s.battery = 80;
	for (int i = 0; i < 40; i++) { now += .1; sh.tick(now); sh.draw(top, bottom, s); if (i > 1 && sh.page() != Shell::Sticking) break; }
	png(name + "-top", top); png(name + "-bottom", bottom);
}
static aurora::Home& grid(Shell& sh) { return const_cast<aurora::Home&>(sh.home()); }
static void press(Shell& sh, Key k, int n = 1) { while (n-- > 0) sh.key(k); }
static void drag(Shell& sh, float x0, float y0, float x1, float y1)
{
	sh.touchDown(x0, y0, now);
	for (int i = 1; i <= 8; i++) { now += .02; sh.touchMove(x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * i / 8, now); }
	now += .02;
	sh.touchUp(x1, y1, now);
}
static void tap(Shell& sh, float x, float y) { now += .05; sh.touchDown(x, y, now); now += .05; sh.touchUp(x, y, now); }
static void openPage(Shell& sh) { CHECK(grid(sh).choose("@stickers")); sh.key(Key::A); CHECK(sh.page() == Shell::Sticking && sh.stickers().view() == Stickers::Album); }
// the first one in the album that is this one, stuck on: it is in the hand on the home screen after it
static void take(Shell& sh, const std::string& id)
{
	openPage(sh);
	CHECK(sh.stickers().choose(id));
	sh.key(Key::A);
	if (sh.page() == Shell::Sticking) { CHECK(sh.stickers().view() == Stickers::Where); sh.key(Key::A); }
	CHECK(sh.page() == Shell::Home && sh.home().sticking() && sh.home().inHand().on && sh.home().inHand().s.what == id);
}
static bool about(float a, float b, float by = .02f) { return std::fabs(a - b) < by; }

int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	assets = argv[1]; out = argv[2];
	root = out + "stickers-root";
	if (std::system(("rm -rf '" + root + "'").c_str())) return 2;
	mkdir(root.c_str(), 0755);
	menu::System sys(root);
	put("/etc/banana/systems.conf", "[nds]\nrun = /usr/libexec/banana/run-nds %ROM%\n");
	for (const char* n : { "Moon Racer", "Garden Days", "Tiny Trains", "Robot Garage", "Zebra Crossing" }) put(std::string("/data/roms/nds/") + n + ".nds", "x");
	const std::vector<std::string> folders = { root + "/data/roms/nds" };
	put("/data/banana/settings.conf", "");
	const long t0 = (long)time(nullptr), today = menu::dayOf(t0);
	const auto& kinds = menu::stickerKinds();

	// what there is: forty, ten of a kind, six rare ones, one for each achievement and every one with its picture
	{
		std::map<std::string, int> themes, badges;
		std::set<std::string> ids;
		int rare = 0;
		for (const auto& k : kinds)
		{
			themes[k.theme]++; ids.insert(k.id); rare += k.rare;
			if (*k.badge) { badges[k.badge]++; CHECK(!k.rare); }
			const aurora::Picture p = aurora::image(assets + "/home/stickers/" + k.id + ".png");
			if (p.w != 320 || p.h != 320) { printf("FAIL no picture of %s\n", k.id); fails++; continue; }
			// (room for the rim and the shadow all round, and something in the middle)
			bool edge = false; int full = 0;
			for (int y = 0; y < 320; y++) for (int x = 0; x < 320; x++) { const bool on = p.px[(size_t)y * 320 + x] >> 24 > 40; full += on; if (on && (x < 24 || y < 24 || x > 295 || y > 295)) edge = true; }
			if (edge || full < 14000) { printf("FAIL %s goes to the edge or is too small (%d)\n", k.id, full); fails++; }
		}
		CHECK(kinds.size() == 40 && ids.size() == 40 && themes.size() == 4 && rare == 6);
		for (const auto& t : themes) CHECK(t.second == 10);
		const auto all = menu::badges({}, {}, today, 0);
		CHECK(badges.size() == all.size());
		for (const auto& b : all) CHECK(badges[b.id] == 1);
	}
	// the four looks: nothing more colour than it is solid, the rim white, the badge round
	{
		const aurora::Sprite art = aurora::resized(aurora::image(assets + "/home/stickers/cat.png"), 320, 320);
		aurora::Canvas c(4 * 320, 320);
		std::fill(c.px.begin(), c.px.end(), 0xff9fb4d8u);
		int solid[4] = {};
		for (int l = 0; l < 4; l++)
		{
			const aurora::Sprite s = menu::dressUp(art, l, 0xff8f7bff);
			CHECK(s.w == 320 && s.h == 320);
			bool ok = true;
			for (uint32_t q : s.px) { const uint32_t o = q >> 24; if ((q >> 16 & 255) > o || (q >> 8 & 255) > o || (q & 255) > o) ok = false; solid[l] += o > 250; }
			CHECK(ok && s.px[0] >> 24 == 0 && s.px[160 * 320 + 160] >> 24 == 255);
			aurora::blit(c, s, l * 320, 0);
		}
		CHECK(solid[0] < solid[1] && solid[2] < solid[1] && solid[1] < solid[3]);
		png("looks", c);
		// stamped: at any size and turn, a middle one on its middle and never outside its box
		const auto l = [&] { aurora::Layers v; v.full = menu::dressUp(art, 0, 0); v.half = aurora::halved(v.full); v.quarter = aurora::halved(v.half); return v; }();
		for (float w : { 30.f, 90.f, 200.f, 500.f })
			for (float turn : { 0.f, .7f, 2.f, -3.f })
			{
				aurora::Canvas d(300, 300);
				aurora::stamp(d, l, 150, 150, w, turn, 1, 1, 1, turn);
				CHECK(d.px[150 * 300 + 150] != 0xff000000u);
				const int far = (int)(w * .71f) + 3;
				if (far < 150) for (int i = 0; i < 300; i++) CHECK(d.px[(size_t)i * 300 + (150 - far)] == 0xff000000u && d.px[(size_t)(150 - far) * 300 + i] == 0xff000000u);
			}
		aurora::Canvas d(50, 50);
		aurora::stamp(d, l, -400, 90, 100, 1); aurora::stamp(d, l, 25, 25, 0, 0); aurora::stamp(d, l, 25, 25, 5000, .4f);
	}
	// the hand by itself: its corner makes it larger and turns it
	{
		Hand h;
		Stuck s; s.what = "cat";
		h.take(s, 300, 250, 100, true);
		float cx, cy;
		h.corner(cx, cy);
		h.touchDown(cx, cy); h.touchMove(300 + (cx - 300) * 2, 250 + (cy - 250) * 2); CHECK(about(h.size, 200, 1) && about(h.turn, 0));
		h.touchMove(300 - (cy - 250), 250 + (cx - 300)); CHECK(about(h.size, 100, 1) && about(h.turn, 1.5708f));
		CHECK(h.touchUp(200, 300) == Hand::Nothing && h.on);
		h.touchDown(300, 250); h.touchMove(340, 280); h.touchUp(340, 280); CHECK(about(h.x, 340, 1) && about(h.y, 280, 1));
		h.touchDown(20, 460); CHECK(h.touchUp(20, 460) == Hand::Done);	// (a tap beside it)
		h.key(Key::L); h.key(Key::R); CHECK(about(h.turn, 1.5708f));
		for (int i = 0; i < 24; i++) h.key(Key::R);
		CHECK(about(std::fabs(h.turn), 1.5708f));
		for (int i = 0; i < 200; i++) { h.key(Key::Left); h.key(Key::Up); }
		CHECK(h.x >= 8 && h.y >= Hand::BAR);
		h.key(Key::Y); CHECK(h.s.look == 1); for (int i = 0; i < 3; i++) h.key(Key::Y); CHECK(h.s.look == 0);
		h.touchDown(200, 20); h.touchUp(200, 20); CHECK(h.s.look == 1);
		h.touchDown(200, 20); CHECK(h.touchUp(500, 300) == Hand::Nothing && h.s.look == 1);	// (slid off the button)
		h.touchDown(20, 20); CHECK(h.touchUp(20, 20) == Hand::Off);
		h.touchDown(600, 20); CHECK(h.touchUp(600, 20) == Hand::Done);
	}

	// ---- earning ----
	{
		auto day = [](long n, long s) { menu::PlayDay d; d.number = n; d.seconds = s; return d; };
		{
			Stickers s(sys, assets);
			s.dice = 5;
			CHECK(s.earn({}, { day(20000, 90000) }, 20500).empty() && s.count() == 0);	// (from before there were any)
			CHECK(s.earn({}, { day(20500, 899) }, 20500).empty());
			CHECK(s.earn({}, { day(20500, 900) }, 20500).size() == 1 && s.news());
			CHECK(s.earn({}, { day(20500, 3599) }, 20500).empty());
			CHECK(s.earn({}, { day(20500, 3600) }, 20500).size() == 1);
			CHECK(s.earn({}, { day(20500, 80000) }, 20500).empty() && s.count() == 2);	// two a day, however long
		}
		{
			Stickers s(sys, assets);	// after a restart: the same two, and today's are given
			CHECK(s.count() == 2 && s.news() && s.earn({}, { day(20500, 80000) }, 20500).empty());
			// an achievement brings its own, once
			std::vector<menu::Badge> b = menu::badges({}, {}, 20500, 0);
			CHECK(s.earn(b, {}, 20500).empty());
			b[0].date = "2026-02-17";
			CHECK(s.earn(b, {}, 20500) == std::vector<std::string>{ "Handheld" } && s.has("handheld") && s.earn(b, {}, 20500).empty());
			// a clock that was years ahead for a day
			s.earn({}, {}, 30000);
			CHECK(s.earn({}, { day(20501, 1000) }, 20501).size() == 1);
			// day after day until there are no more surprises: all 25, the rare ones too, and none of the others
			std::vector<menu::PlayDay> days;
			int most = 0;
			for (long d = 20502; d < 20530; d++) { days.push_back(day(d, 7200)); most = std::max(most, (int)s.earn({}, days, d).size()); }
			CHECK(most == 2 && s.count() == 26);
			for (const auto& k : kinds) CHECK(s.has(k.id) == (!*k.badge || std::string(k.id) == "handheld"));
		}
		// how often a rare one comes: about one in eight, while there are both
		int rare = 0;
		for (int i = 0; i < 400; i++)
		{
			std::remove((root + "/data/banana/aurora-stickers.txt").c_str());
			Stickers s(sys, assets);
			s.dice = (unsigned)i * 7919 + 3;
			s.earn({}, { day(20500, 900) }, 20500);
			for (const auto& k : kinds) if (k.rare && s.has(k.id)) rare++;
		}
		CHECK(rare > 20 && rare < 90);
		std::remove((root + "/data/banana/aurora-stickers.txt").c_str());
	}

	// ---- on the home screen ----
	std::string t = "since\t" + std::to_string(today) + "\n";
	for (const auto& k : kinds) if (std::string(k.id) != "owl" && std::string(k.id) != "handheld") t += std::string("have\t") + k.id + "\t2026-12-30\n";
	put("/data/banana/aurora-stickers.txt", t);
	put("/data/banana/settings.conf", "");
	{
		Shell sh(sys, assets, folders);
		CHECK(sh.stickers().count() == 38 && sh.home().stuck().empty());
		shot(sh, "home-none");
		openPage(sh);
		shot(sh, "album");
		CHECK(menu::songFor(sh, "home", "", 0) == "badges");
		// one that isn't ours yet can't be stuck on
		CHECK(sh.stickers().choose("owl")); sh.key(Key::A); CHECK(sh.page() == Shell::Sticking && !sh.stickers().notice().empty()); shot(sh, "album-unknown");
		sh.key(Key::Y); sh.key(Key::B); CHECK(sh.page() == Shell::Home);
		// nothing on yet: nothing to change
		openPage(sh); sh.key(Key::X); CHECK(sh.page() == Shell::Home && !sh.home().sticking());

		// on a tile, with the buttons: it belongs to that tile
		take(sh, "cat");
		const std::string game = root + "/data/roms/nds/Garden Days.nds";
		int at = -1;
		for (int i = 0; i < (int)sh.home().items().size(); i++) if (sh.home().items()[(size_t)i].key == game) at = i;
		CHECK(at >= 0);
		float gx, gy;
		grid(sh).choose(game);
		grid(sh).middle(at, gx, gy);
		drag(sh, sh.home().inHand().x, sh.home().inHand().y, gx + 40, gy - 30);
		CHECK(about(sh.home().inHand().x, gx + 40, 1));
		press(sh, Key::R, 2); sh.key(Key::Y);
		shot(sh, "in-hand");
		sh.key(Key::A);
		CHECK(!sh.home().sticking() && sh.home().stuck().size() == 1);
		{ const Stuck& s = sh.home().stuck()[0]; CHECK(s.on == game && s.look == 1 && about(s.turn, .5236f) && s.x > .2f && s.y < -.1f); }
		CHECK(read("/data/banana/aurora-stuck.txt").find("Garden Days") != std::string::npos);

		// on a free place: a tile of its own, and nothing else moved
		grid(sh).choose(sh.home().items()[0].key);
		const size_t many = sh.home().items().size();
		take(sh, "moon");
		// (the last column, with the first place after the last tile in it)
		for (int i = 0; i < 40; i++) { now += .1; sh.tick(now); }
		sh.key(Key::B); CHECK(!sh.home().sticking() && sh.home().items().size() == many && sh.home().stuck().size() == 1);
		grid(sh).choose(sh.home().items().back().key);
		take(sh, "moon");
		grid(sh).middle((int)many, gx, gy);
		CHECK(gx > 0 && gx < 640);
		drag(sh, sh.home().inHand().x, sh.home().inHand().y, gx + 8, gy + 6);
		shot(sh, "in-hand-place");
		sh.key(Key::A);
		CHECK(sh.home().stuck().size() == 2 && sh.home().stuck()[1].on.empty() && sh.home().items().size() == many + 1);
		CHECK(sh.home().chosen() && sh.home().chosen()->title == "Moon" && sh.home().chosen()->key == "s:2");
		shot(sh, "stuck");
		// it moves as every other tile does
		sh.key(Key::Y); CHECK(sh.home().moving()); sh.key(Key::Up); sh.key(Key::A);
		CHECK(sh.home().chosen()->key == "s:2" && sh.home().items().size() == many + 1);
		menu::Ear ear;
		ear.listen(sh, menu::Touch::None, false);
		CHECK(menu::tuneFor("s:2").empty());
		// A on it: in the hand again. Back where it was with B, away with the button
		sh.key(Key::A); CHECK(sh.home().inHand().on && !sh.home().inHand().fresh);
		CHECK(ear.listen(sh, menu::Touch::Key, false).click == "pop");
		sh.key(Key::B); CHECK(sh.home().stuck().size() == 2 && sh.home().items().size() == many + 1);
		bool still = false;
		for (const auto& i : sh.home().items()) still = still || i.key == "s:2";
		CHECK(still);

		// a rare one two by two on free places, and it stays there however often it is picked up
		take(sh, "robot");
		sh.key(Key::X); sh.key(Key::X); CHECK(sh.home().inHand().size > 160);
		std::vector<std::string> before;
		for (const auto& i : sh.home().items()) before.push_back(i.key);
		// (behind all the others: the grid goes on when the finger is at its edge, and there are two free columns)
		sh.touchDown(sh.home().inHand().x, sh.home().inHand().y, now);
		for (int i = 0; i < 200; i++) { now += .02; sh.touchMove(631 + i % 2, 240, now); }
		sh.touchUp(631, 240, now);
		float x0, y0;
		grid(sh).middle(0, x0, y0);
		drag(sh, sh.home().inHand().x, sh.home().inHand().y, 32 + 2 * 152 + 135 + 9, y0 + 69 - 7);
		shot(sh, "in-hand-big");
		sh.key(Key::A);
		const bool placed = sh.home().stuck().back().what == "robot" && sh.home().stuck().back().on.empty();
		CHECK(placed && sh.home().stuck().back().size == 2);
		size_t k = 0;
		for (const auto& i : sh.home().items()) if (k < before.size() && !before[k].empty() && i.key == before[k]) k++; else if (k < before.size() && before[k].empty()) { k++; if (i.key == before[std::min(k, before.size() - 1)]) k++; }
		CHECK(k == before.size());
		shot(sh, "stuck-big");
		const std::string layout = read("/data/banana/aurora-home.txt");
		for (int i = 0; i < 3; i++) { sh.key(Key::A); CHECK(sh.home().inHand().on); sh.key(Key::B); }
		grid(sh).save(root + "/data/banana/again.txt");
		CHECK(read("/data/banana/again.txt") == layout);
	}
	{
		// after a restart everything is where it was
		const std::string on = read("/data/banana/aurora-stuck.txt"), layout = read("/data/banana/aurora-home.txt");
		Shell sh(sys, assets, folders);
		CHECK(sh.home().stuck().size() == 3);
		grid(sh).save(root + "/data/banana/again.txt");
		CHECK(read("/data/banana/again.txt") == layout);
		sh.stickers().keep(sh.home().stuck());
		CHECK(read("/data/banana/aurora-stuck.txt") == on);
		grid(sh).choose(sh.home().items()[0].key);
		shot(sh, "restarted");

		// held with a finger the sticker is picked up, not the tile under it; pulled at its corner, let go with a tap
		const Stuck cat = sh.home().stuck()[0];
		CHECK(cat.what == "cat");
		int at = -1;
		for (int i = 0; i < (int)sh.home().items().size(); i++) if (sh.home().items()[(size_t)i].key == cat.on) at = i;
		grid(sh).choose(cat.on);
		for (int i = 0; i < 5; i++) { now += .1; sh.tick(now); }
		float x, y, x0, y0;
		grid(sh).middle(at, x, y); grid(sh).middle(at + 1 < (int)sh.home().items().size() && at % 3 != 2 ? at + 1 : at - 1, x0, y0);
		const float size = std::fabs(y0 - y) - 20;	// (three rows: a tile of 118 and 20 under it)
		const float cx = x + cat.x * size, cy = y + cat.y * size;
		sh.touchDown(cx, cy, now); now += .5; sh.tick(now);
		CHECK(sh.home().inHand().on && sh.home().inHand().s.id == cat.id && !sh.home().moving());
		sh.touchMove(cx + 30, cy + 10, now); sh.touchUp(cx + 30, cy + 10, now);
		CHECK(sh.home().inHand().on && about(sh.home().inHand().x, cx + 30, 1.5f));
		float px, py;
		sh.home().inHand().corner(px, py);
		const float hx = sh.home().inHand().x, hy = sh.home().inHand().y, was = sh.home().inHand().size;
		drag(sh, px, py, hx + (px - hx) * 1.4f, hy + (py - hy) * 1.4f);
		CHECK(about(sh.home().inHand().size, was * 1.4f, 2));
		tap(sh, hx < 320 ? 620 : 20, 460);
		CHECK(!sh.home().sticking() && sh.home().stuck().size() == 3 && sh.home().stuck().back().what == "cat" && about(sh.home().stuck().back().size, cat.size * 1.4f, .05f));
		// a short tap on it is one on the tile
		const std::string chosen = sh.home().stuck().back().on;
		grid(sh).choose(sh.home().items()[0].key);

		// it goes with its tile into another place, and is gone with it when a folder is open
		grid(sh).choose(chosen);
		sh.key(Key::Y); sh.key(Key::Right); shot(sh, "carried"); sh.key(Key::A);
		CHECK(sh.home().stuck().back().on == chosen);
		shot(sh, "moved");

		// one after the other to choose from: X takes them off
		openPage(sh); sh.key(Key::X);
		CHECK(sh.page() == Shell::Home && sh.home().sticking() && sh.home().aimedAt() > 0);
		shot(sh, "aim");
		const int first = sh.home().aimedAt();
		sh.key(Key::Right); CHECK(sh.home().aimedAt() != first); press(sh, Key::Right, 2); CHECK(sh.home().aimedAt() == first);
		sh.key(Key::X); CHECK(sh.home().stuck().size() == 2 && sh.home().sticking());
		sh.key(Key::X); sh.key(Key::X); CHECK(sh.home().stuck().empty() && !sh.home().sticking());
		CHECK(read("/data/banana/aurora-stuck.txt").empty());
		for (const auto& i : sh.home().items()) CHECK(i.key.compare(0, 2, "s:"));

		// as many as there may be, each as often as one likes, in every look and with every number of rows
		for (int i = 0; i < aurora::Home::STICKERS; i++)
		{
			const auto& k = kinds[(size_t)(i * 7 % 40)];
			CHECK(grid(sh).stick(k.id, i % 4));
			drag(sh, sh.home().inHand().x, sh.home().inHand().y, 40 + i * 97 % 560, 90 + i * 61 % 360);
			grid(sh).key(Key::A);
			CHECK(!sh.home().inHand().on);
		}
		CHECK((int)sh.home().stuck().size() == aurora::Home::STICKERS && !grid(sh).stick("cat", 0));
		std::set<int> ids;
		for (const Stuck& s : sh.home().stuck()) ids.insert(s.id);
		CHECK((int)ids.size() == aurora::Home::STICKERS);
		shot(sh, "full", 1024);
		aurora::Canvas top(1024, 768), bottom(1024, 768);
		const clock_t c0 = clock();
		for (int i = 0; i < 50; i++) sh.draw(top, bottom, aurora::Status());
		printf("60 stickers on the home screen: %.2f ms a picture\n", (double)(clock() - c0) / CLOCKS_PER_SEC * 20);
		for (int r = 0; r < 4; r++) { grid(sh).key(r ? Key::R : Key::L); if (!r) press(sh, Key::L, 3); shot(sh, "rows" + std::to_string(r + 1)); }
	}
	// what is on the card may be anything
	put("/data/banana/aurora-stuck.txt", "x\n1\tcat\t9\tnan\t0\t1\t0\t@files\n2\tcat\t9\t0.1\t0\t1\t0\t@files\n2\tcat\t1\t0\t0\t1\t0\t@files\n3\tnobody\t0\t0\t0\t1\t0\t\n4\tcat\t0\t0\t0\t900\t0\t@files\n5\tcat\t0\t0\t0\t1\t0\n6\tsun\t0\t0\t0\t1\t0\tdir:Gone\n");
	{
		Shell sh(sys, assets, folders);
		CHECK(sh.home().stuck().size() == 3 && sh.home().stuck()[0].look == 3);
		shot(sh, "odd-card");
	}
	std::remove((root + "/data/banana/aurora-stuck.txt").c_str());
	std::remove((root + "/data/banana/aurora-home.txt").c_str());

	// ---- of one's own, and on a Starfolk's card ----
	{
		std::vector<buddies::Buddy> folk(3);
		buddies::Dice dice{77};
		const char* const names[] = { "Milo", "Ada", "Bo" };
		for (int i = 0; i < 3; i++) { buddies::randomFace(folk[(size_t)i], dice); folk[(size_t)i].name = names[i]; folk[(size_t)i].id = 0x80000000u + i + 1; folk[(size_t)i].height = i == 2 ? 10 : 90; }
		std::vector<uint8_t> db = buddies::emptyDb();
		buddies::writeDb(db, folk);
		put("/data/banana/buddies/CFL_DB.dat", std::string(db.begin(), db.end()));
		std::vector<unsigned char> d(600 * 400 * 3);
		for (int y = 0; y < 400; y++) for (int x = 0; x < 600; x++) { d[(size_t)(y * 600 + x) * 3] = (unsigned char)(x * 255 / 600); d[(size_t)(y * 600 + x) * 3 + 1] = (unsigned char)(y * 255 / 400); d[(size_t)(y * 600 + x) * 3 + 2] = (x / 40 + y / 40) % 2 ? 220 : 90; }
		put("/data/pictures/x", "");
		stbi_write_png((root + "/data/pictures/park.png").c_str(), 600, 400, 3, d.data(), 1800);

		Shell sh(sys, assets, folders);
		Stickers& st = sh.stickers();
		openPage(sh);
		CHECK(st.choose("+")); shot(sh, "album-make"); sh.key(Key::A); CHECK(st.view() == Stickers::Make);
		shot(sh, "make-whole");
		sh.key(Key::Down); sh.key(Key::Down); sh.key(Key::Right); sh.key(Key::Down); sh.key(Key::Right); sh.key(Key::Down); sh.key(Key::Right); shot(sh, "make-head");
		sh.key(Key::Down); sh.key(Key::A);
		CHECK(st.view() == Stickers::Album && st.chosen() == "me-1" && there("/data/banana/stickers/me-1.raw"));
		shot(sh, "album-mine");
		// from a photo, cut to a heart
		CHECK(st.choose("+")); sh.key(Key::A);
		press(sh, Key::Up, 6); sh.key(Key::Right); press(sh, Key::Down, 2); sh.key(Key::Right);
		for (int i = 0; i < 40; i++) { shot(sh, "make-photo"); usleep(20000); }
		sh.key(Key::Y); shot(sh, "make-photo");
		press(sh, Key::Down, 3); sh.key(Key::A);
		CHECK(st.chosen() == "me-2" && there("/data/banana/stickers/me-2.raw"));
		sh.key(Key::B);

		// on the second Starfolk's card
		openPage(sh); st.choose("rocket"); sh.key(Key::A); CHECK(st.view() == Stickers::Where); shot(sh, "where");
		press(sh, Key::Right, 2); shot(sh, "where-folk"); sh.key(Key::A);
		CHECK(st.view() == Stickers::Card && st.inHand().on);
		drag(sh, st.inHand().x, st.inHand().y, 500, 330); sh.key(Key::L); shot(sh, "card-hand");
		tap(sh, 600, 20);
		CHECK(!st.inHand().on && st.onCards().size() == 1 && about(st.onCards()[0].x, 1.8f) && about(st.onCards()[0].y, .9f) && st.onCards()[0].turn < 0);
		shot(sh, "card");
		tap(sh, 500, 330); CHECK(st.inHand().on && !st.inHand().fresh); sh.key(Key::B); CHECK(st.onCards().size() == 1);
		sh.key(Key::B); CHECK(st.view() == Stickers::Album); sh.key(Key::B);
		// the Starfolks page has it, on that one only
		grid(sh).choose("@buddies"); sh.key(Key::A); CHECK(sh.page() == Shell::People); press(sh, Key::Right, 2); shot(sh, "people"); sh.key(Key::B);
		// and "me" on the home screen
		take(sh, "me-1"); drag(sh, 320, sh.home().inHand().y, 200, 200); sh.key(Key::A); CHECK(sh.home().stuck().size() == 1); shot(sh, "me-home");
	}
	{
		Shell sh(sys, assets, folders);
		Stickers& st = sh.stickers();
		CHECK(st.onCards().size() == 1); CHECK(sh.home().stuck().size() == 1 && sh.home().stuck()[0].what == "me-1");
		// thrown away (asked twice): off the home screen too, the other one stays
		openPage(sh); CHECK(st.choose("me-1")); sh.key(Key::L); CHECK(there("/data/banana/stickers/me-1.raw")); sh.key(Key::Left); sh.key(Key::Right); sh.key(Key::L); CHECK(there("/data/banana/stickers/me-1.raw"));
		sh.key(Key::L); CHECK(!there("/data/banana/stickers/me-1.raw") && there("/data/banana/stickers/me-2.raw") && sh.home().stuck().empty() && !st.choose("me-1") && st.choose("me-2"));
		st.choose("cat"); sh.key(Key::L); sh.key(Key::L); CHECK(st.has("cat"));	// (only one's own)
		// changing what is on a card: taken off
		sh.key(Key::X); CHECK(st.view() == Stickers::Where); press(sh, Key::Right, 2); sh.key(Key::A); CHECK(st.view() == Stickers::Card && !st.inHand().on);
		sh.key(Key::X); CHECK(st.onCards().empty()); sh.key(Key::B); CHECK(st.view() == Stickers::Album);
		// by touch: chosen, chosen again to stick it on, the page left at its corner
		st.choose("+"); shot(sh, "album-top"); tap(sh, 170, 110); const std::string second = st.chosen(); CHECK(second != "+"); tap(sh, 170, 110); CHECK(st.view() == Stickers::Where);
		tap(sh, 40, 20); CHECK(st.view() == Stickers::Album);
		drag(sh, 300, 380, 300, 100); CHECK(st.chosen() == second && st.view() == Stickers::Album);
		tap(sh, 40, 20); CHECK(sh.page() == Shell::Home);
	}
	// every look of the system, on the console's own size
	put("/data/banana/aurora-stuck.txt", "1\tcat\t0\t.3\t-.3\t.7\t.2\t@settings\n2\trobot\t1\t-.4\t.3\t.9\t-.2\t@files\n3\tmoon\t3\t0\t0\t1\t0\t\n4\tice\t2\t.5\t.4\t.8\t.3\t@buddies\n5\trocket\t0\t0\t0\t2\t0\t\n");
	for (const char* look : { "", "-cozy", "-night", "-clear" })
	{
		put("/data/banana/settings.conf", std::string("aurora_look=") + look + "\n");
		Shell sh(sys, assets, folders);
		grid(sh).choose("s:5");
		shot(sh, std::string("look") + look, 1024);
		openPage(sh); shot(sh, std::string("look-album") + look, 1024);
	}
	aurora::useLook("");
	if (fails) { printf("%d checks failed\n", fails); return 1; }
	printf("stickers-test: all checks passed\n");
	return 0;
}
