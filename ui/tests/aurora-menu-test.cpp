// Starlight's own menu on a made-up handheld (a folder with the tools, backlights and card a real one has): every
// page driven by buttons and touch, what it writes checked, the screens drawn.
// aurora-menu-test <theme assets> <out folder, ending in />
#include <algorithm>
#include <cmath>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <set>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <sys/stat.h>
#include <unistd.h>
#include "../src/menu/ear.h"
#include "../src/menu/shell.h"
#include "../src/near/air.h"
#include "../src/aurora/draw.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

using aurora::Key;
using menu::Do;
using menu::Shell;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static std::string out, root;
static void put(const std::string& path, const std::string& text, bool run = false)
{
	const std::string at = root + path;
	for (size_t i = root.size(); (i = at.find('/', i + 1)) != std::string::npos;) mkdir(at.substr(0, i).c_str(), 0755);
	std::ofstream(at) << text;
	if (run) chmod(at.c_str(), 0755);
}
static std::string read(const std::string& path)
{
	std::ifstream f(root + path);
	return std::string(std::istreambuf_iterator<char>(f), {});
}
static bool there(const std::string& path) { return access((root + path).c_str(), F_OK) == 0; }

static aurora::Canvas top(640, 480), bottom(640, 480);
static void save(const std::string& name)
{
	for (auto* c : { &top, &bottom })
	{
		std::vector<unsigned char> d(c->px.size() * 4);
		for (size_t i = 0; i < c->px.size(); i++) { d[i*4] = c->px[i] >> 16; d[i*4+1] = c->px[i] >> 8; d[i*4+2] = c->px[i]; d[i*4+3] = 255; }
		stbi_write_png((out + name + (c == &top ? "-top" : "-bottom") + ".png").c_str(), c->w, c->h, 4, d.data(), c->w * 4);
	}
}
static void shot(Shell& sh, const std::string& name)
{
	aurora::Status s; s.date = "Wed 23 Dec"; s.clock = "18:30"; s.battery = 80;
	sh.draw(top, bottom, s);
	save(name);
}

// let the programs the menu started finish
static void wait(Shell& sh, double& now)
{
	for (int i = 0; i < 60; i++) { usleep(20000); now += .2; sh.tick(now); }
}
static void press(Shell& sh, Key k, int n = 1) { while (n-- > 0) sh.key(k); }

// to a tile of the home screen (three rows: down a column, then on to the next); it gives up when there is none
static bool find(Shell& sh, const std::function<bool(const aurora::Item&)>& is)
{
	for (int i = 0; i < 60; i++)
	{
		if (sh.home().chosen() && is(*sh.home().chosen())) return true;
		if (sh.home().selected() % 3 != 2 && sh.home().selected() + 1 < (int)sh.home().items().size()) sh.key(Key::Down);
		else { press(sh, Key::Up, 2); sh.key(Key::Right); }
	}
	// (behind where it began)
	for (const aurora::Item& i : sh.home().items()) if (is(i)) return const_cast<aurora::Home&>(sh.home()).choose(i.key);
	return false;
}

// "Find a game": the games played last, the favourites, the search and the dice
static void findGames(const std::string& assets)
{
	using menu::Finder;
	auto to = [](Shell& sh, const char* key) { return const_cast<aurora::Home&>(sh.home()).choose(key); };
	// names as they are searched
	CHECK(menu::plainName("Pok\xc3\xa9mon: Schwarze  Edition 2!") == "pokemon schwarze edition 2");
	CHECK(menu::plainName("Pok" "e\xcc\x81" "mon") == "pokemon");	// (the accent by itself, from a Mac)
	CHECK(menu::plainName("Link's \xc3\x9c" "ber-Stra\xc3\x9f" "e \xc5\x81\xc3\xb3" "d\xc5\xba") == "links uber strasse lodz");
	CHECK(menu::plainName("\xe6\x97\xa5\xe6\x9c\xac") == "\xe6\x97\xa5\xe6\x9c\xac" && menu::plainName("  - ") == "" && menu::plainName("") == "" && menu::plainName("a\xff") .substr(0, 1) == "a");
	CHECK(menu::fits("super mario", "super") == 0 && menu::fits("super mario", "mario") == 1 && menu::fits("super mario", "mar sup") == 1 && menu::fits("super mario", "ario") == 2 &&
		menu::fits("super mario", "supermario") == 3 && menu::fits("super mario", "zelda") == -1 && menu::fits("super mario", "mario zelda") == -1 && menu::fits("super mario", "") == -1);
	const long now = 1800000000;
	CHECK(menu::agoOf(now - 60, now) == "Just now" && menu::agoOf(now - 1800, now) == "30 min ago" && menu::agoOf(now - 7200, now) == "2 h ago" && menu::agoOf(now - 90000, now) == "Yesterday" &&
		menu::agoOf(now - 5 * 86400, now) == "5 days ago" && menu::agoOf(now + 600, now).empty() && menu::agoOf(0, now).empty());

	const std::string was = root;
	root = was + "/find";
	mkdir(root.c_str(), 0755);
	menu::System own(root);
	const std::string dir = "/data/roms/nds/", at = root + dir;
	put("/etc/banana/systems.conf", "[nds]\nrun = /usr/libexec/banana/run-nds %ROM%\n");
	put("/data/banana/settings.conf", "");
	{
		// no games at all: a friendly word on every page, and nothing to press goes wrong
		mkdir((root + "/data/roms").c_str(), 0755);
		Shell none(own, assets, { root + "/data/roms/nds" });
		none.select(); CHECK(none.page() == Shell::Find && none.finder().view() == Finder::Typing);
		none.key(Key::A); CHECK(none.finder().typed() == "q" && none.finder().shown().empty());
		shot(none, "find-nothing");
		none.start(); CHECK(none.finder().view() == Finder::Typing);	// (nothing to show)
		none.key(Key::R); CHECK(none.finder().view() == Finder::Recent);
		CHECK(none.key(Key::A) == Do::Nothing); none.key(Key::Y); shot(none, "find-recent-none");
		none.key(Key::R); CHECK(none.finder().view() == Finder::Favourites && none.key(Key::A) == Do::Nothing); shot(none, "find-favourites-none");
		none.key(Key::X); CHECK(none.finder().view() == Finder::Surprise && !none.finder().rolling() && none.key(Key::A) == Do::Nothing); shot(none, "find-dice-none");
		none.touchDown(320, 160, 1); CHECK(none.touchUp(320, 160, 1.1) == Do::Nothing);
		none.key(Key::B); CHECK(none.finder().view() == Finder::Favourites);
		none.key(Key::B); CHECK(none.page() == Shell::Home);
	}
	const char* const names[] = { "Moon Racer", "Super Moon Party", "Caf\xc3\xa9 Moonlight", "Honeymoon Hotel", "Garden Days", "Robot Garage", "The Very Long Adventure of the Little Lighthouse Keeper", "Tiny Trains", "Zebra Crossing", "Zebra Crossing 2" };
	for (const char* n : names) put(dir + n + ".nds", "x");
	const auto key = [&](const char* n) { return at + n + ".nds"; };
	const long t0 = (long)time(nullptr);
	// played before there were times for it, then with them; a line of nonsense and a game that is gone
	put("/data/banana/aurora-played.txt", "4000\t" + key("Tiny Trains") + "\n9000\t" + key("Garden Days") + "\n");
	put("/data/banana/aurora-last.txt", std::to_string(t0 - 86400 * 3) + "\t" + key("Robot Garage") + "\n");
	own.addPlayed(key("Moon Racer"), 900, t0 - 7200);
	put("/data/banana/aurora-recent.txt", read("/data/banana/aurora-recent.txt") + "nonsense\n\t\n-5\t" + key("Zebra Crossing") + "\n" + std::to_string(t0 - 60) + "\t" + key("Gone") + "\n");
	own.addPlayed(key("Zebra Crossing"), 120, t0 - 1800);
	CHECK(own.playedWhen().size() == 4 && own.playedWhen()[key("Robot Garage")] == t0 - 86400 * 3);
	const std::vector<std::string> recent = { key("Zebra Crossing"), key("Moon Racer"), key("Robot Garage"), key("Garden Days"), key("Tiny Trains") };
	{
		Shell sh(own, assets, { root + "/data/roms/nds" });
		menu::Ear ear;
		ear.listen(sh, menu::Touch::None, false);
		// its tile, and the games played last
		CHECK(to(sh, "@find")); shot(sh, "home-find");
		ear.listen(sh, menu::Touch::Key, false);
		sh.key(Key::A);
		CHECK(sh.page() == Shell::Find && ear.listen(sh, menu::Touch::Key, false).click == "app-find");
		Finder& f = sh.finder();
		CHECK(f.view() == Finder::Recent && f.shown() == recent && f.chosen() == recent[0]);
		CHECK(menu::songFor(sh, "home", "", 0) == "consoles");
		shot(sh, "find-recent");
		press(sh, Key::Up); CHECK(f.chosen() == recent[0]); press(sh, Key::Down, 9); CHECK(f.chosen() == recent[4]);
		// favourites: in the order they were starred, by keys and by touch; taken off again
		sh.key(Key::Y); press(sh, Key::Up, 2); sh.key(Key::Y);
		sh.touchDown(590, 100, 1); CHECK(sh.touchUp(590, 100, 1.1) == Do::Nothing);
		CHECK(own.favourites() == std::vector<std::string>({ recent[4], recent[2], recent[0] }));
		shot(sh, "find-recent-stars");
		sh.key(Key::R); CHECK(f.view() == Finder::Favourites && f.shown() == own.favourites()); shot(sh, "find-favourites");
		press(sh, Key::Down); sh.key(Key::Y); CHECK(f.shown() == std::vector<std::string>({ recent[4], recent[0] }) && f.chosen() == recent[0]);
		// one that is gone isn't shown, and its line stays
		own.setFavourite(key("Gone"), true); own.setFavourite(recent[1], true);
		sh.reload(); CHECK(f.shown().size() == 3 && f.chosen() == recent[0] && own.favourites().size() == 4);
		// a tap chooses, another one on the same plays; the page is still there after it, and the game now the first
		sh.key(Key::L); CHECK(f.view() == Finder::Recent);
		sh.touchDown(200, 260, 1); CHECK(sh.touchUp(200, 260, 1.1) == Do::Nothing && f.chosen() == recent[2]);
		sh.touchDown(200, 260, 2); CHECK(sh.touchUp(200, 260, 2.1) == Do::Launch && sh.game() == recent[2]);
		own.addPlayed(recent[2], 100); sh.reload();
		CHECK(sh.page() == Shell::Find && f.shown()[0] == recent[2] && f.shown().size() == 5);
		CHECK(sh.key(Key::A) == Do::Launch && sh.key(Key::Up) == Do::Nothing);
		sh.key(Key::B); CHECK(sh.page() == Shell::Home);

		// SELECT: the search, from the home screen only; there it closes the page
		sh.select(); CHECK(sh.page() == Shell::Find && f.view() == Finder::Typing && f.typed().empty()); shot(sh, "find-search");
		sh.select(); CHECK(sh.page() == Shell::Home);
		CHECK(to(sh, "@badges")); sh.key(Key::A); sh.select(); CHECK(sh.page() == Shell::Badges); sh.key(Key::B);
		CHECK(to(sh, "@files")); sh.key(Key::Y); CHECK(sh.home().moving()); sh.select(); CHECK(sh.page() == Shell::Home); sh.key(Key::B);
		// typed with a finger; B takes a letter back, then leaves
		sh.select();
		auto tap = [&](float x, float y) { sh.touchDown(x, y, 1); return sh.touchUp(x, y, 1.1); };
		tap(595, 370); tap(535, 232); tap(535, 232); CHECK(f.typed() == "moo");
		press(sh, Key::B, 3); CHECK(f.typed().empty() && sh.page() == Shell::Find);
		tap(595, 370); tap(535, 232); tap(535, 232);
		tap(510, 370); CHECK(f.typed() == "moon");
		CHECK(f.shown() == std::vector<std::string>({ key("Moon Racer"), key("Caf\xc3\xa9 Moonlight"), key("Super Moon Party"), key("Honeymoon Hotel") }));
		shot(sh, "find-typed");
		sh.start(); CHECK(f.view() == Finder::Results && f.chosen() == key("Moon Racer")); shot(sh, "find-results");
		press(sh, Key::Down); CHECK(sh.key(Key::A) == Do::Launch && sh.game() == key("Caf\xc3\xa9 Moonlight"));
		sh.reload(); CHECK(sh.page() == Shell::Find && f.view() == Finder::Results && f.chosen() == key("Caf\xc3\xa9 Moonlight"));
		sh.key(Key::B); CHECK(f.view() == Finder::Typing && f.typed() == "moon");
		tap(320, 442); CHECK(f.typed() == "moo"); tap(100, 442); tap(100, 442); CHECK(f.typed() == "moo ");
		press(sh, Key::B, 4); tap(30, 232); CHECK(f.typed() == "q" && f.shown().empty()); shot(sh, "find-no-match");
		CHECK(tap(540, 442) == Do::Nothing && f.view() == Finder::Typing);
		// with the pad: every key can be reached, also from the long rows to the short ones and round
		for (int i = 0; i < 40; i++) { sh.key(i % 7 == 3 ? Key::Right : i % 2 ? Key::Down : Key::Left); sh.key(Key::Up); }
		while (sh.page() == Shell::Find) sh.key(Key::B);

		// the dice: it shows many, slower and slower, a tick for each, and stays on one; not the same twice running
		sh.select(); f.seed(7);
		double t = 100; sh.tick(t);
		ear.listen(sh, menu::Touch::Key, false);
		sh.key(Key::X); CHECK(f.view() == Finder::Surprise && f.rolling() && sh.pace() <= 16);
		const int before = f.flips(); int ticks = 0; bool pop = false; double from = t, first = 0, longest = 0, lastAt = t; std::string shownLast;
		while (f.rolling() && t < 110)
		{
			const int n = f.flips();
			sh.tick(t += .01);
			if (f.flips() == n) continue;
			CHECK(f.chosen() != shownLast); shownLast = f.chosen();
			if (!first) first = t; else longest = t - lastAt;
			lastAt = t;
			const auto h = ear.listen(sh, menu::Touch::None, false);
			if (h.click == "tick" && h.soft) ticks++;
			if (h.click == "pop") pop = true;
			if (n - before == 4) { sh.tick(t += .03); shot(sh, "find-dice-rolling"); }
		}
		CHECK(f.flips() - before == 14 && ticks == 13 && pop && t - from > 1.2 && t - from < 3 && longest > .2);
		for (int i = 0; i < 12; i++) sh.tick(t += .1);
		CHECK(!sh.tick(t += .1)); shot(sh, "find-dice");
		std::set<std::string> lots; std::string had = f.chosen(); bool twice = false;
		for (int i = 0; i < 150; i++)
		{
			sh.key(Key::X); sh.key(i % 2 ? Key::A : Key::B);	// (nobody has to wait for it)
			CHECK(!f.rolling() && f.view() == Finder::Surprise);
			if (f.chosen() == had) twice = true;
			had = f.chosen(); lots.insert(had);
		}
		CHECK(!twice && lots.size() == sizeof names / sizeof *names);
		{ const auto fav = own.favourites(); const bool on = std::count(fav.begin(), fav.end(), had) > 0; sh.key(Key::Y); const auto then = own.favourites(); CHECK((std::count(then.begin(), then.end(), had) > 0) != on); }
		CHECK(sh.key(Key::A) == Do::Launch && sh.game() == had);
		sh.reload(); CHECK(f.view() == Finder::Surprise && f.chosen() == had);
		CHECK(tap(320, 170) == Do::Launch); tap(320, 300); CHECK(f.rolling()); tap(320, 170); CHECK(!f.rolling());
		sh.key(Key::B); CHECK(f.view() == Finder::Typing); sh.key(Key::B); CHECK(sh.page() == Shell::Home);
		// the tabs by touch, and the home button
		sh.select(); tap(170, 25); CHECK(f.view() == Finder::Recent); tap(320, 25); CHECK(f.view() == Finder::Favourites); tap(460, 25); CHECK(f.view() == Finder::Typing);
		tap(590, 25); CHECK(f.view() == Finder::Surprise); tap(40, 25); CHECK(sh.page() == Shell::Home);

		// in every look and on both sizes of screen
		for (const char* look : { "-night", "-cozy", "-clear" })
		{
			aurora::useLook(look);
			sh.select(); tap(595, 370); shot(sh, std::string("find-typed") + look);
			sh.key(Key::R); shot(sh, std::string("find-recent-stars") + look);
			f.seed(3); sh.key(Key::X); sh.key(Key::A); for (int i = 0; i < 12; i++) sh.tick(t += .1);
			shot(sh, std::string("find-dice") + look);
			sh.select();
		}
		aurora::useLook("");
		const aurora::Canvas oldTop = top, oldBottom = bottom;
		top = aurora::Canvas(1024, 768); bottom = aurora::Canvas(1024, 768);
		sh.select(); sh.key(Key::R); shot(sh, "find-recent-1024"); sh.key(Key::L); tap(595, 370); shot(sh, "find-typed-1024"); sh.key(Key::X); sh.key(Key::A);
		for (int i = 0; i < 12; i++) sh.tick(t += .1);
		shot(sh, "find-dice-1024"); sh.select();
		top = oldTop; bottom = oldBottom;
	}
	{
		// many: the list scrolls under a finger and with the pad, and the chosen one stays in view
		for (int i = 0; i < 30; i++) put(dir + "Many " + std::to_string(i) + ".nds", "x");
		Shell sh(own, assets, { root + "/data/roms/nds" });
		Finder& f = sh.finder();
		auto tap = [&](float x, float y) { sh.touchDown(x, y, 1); return sh.touchUp(x, y, 1.1); };
		sh.select(); tap(595, 370); sh.start(); CHECK(f.shown().size() > 30);
		sh.touchDown(200, 400, 1); sh.touchMove(200, 80, 1.1); CHECK(sh.touchUp(200, 80, 1.2) == Do::Nothing && f.chosen() == f.shown()[4]);
		tap(200, 100); CHECK(f.chosen() == f.shown()[4]);
		press(sh, Key::Right, 20); CHECK(f.chosen() == f.shown().back()); shot(sh, "find-many");
		sh.touchDown(200, 80, 1); sh.touchMove(200, 9000, 1.1); sh.touchUp(200, 470, 1.2); tap(200, 100); CHECK(f.chosen() == f.shown()[0]);
	}
	{
		// one game alone: there is nothing to roll; and files that make no sense
		root = was + "/find1";
		mkdir(root.c_str(), 0755);
		menu::System one(root);
		put("/etc/banana/systems.conf", "[nds]\nrun = /usr/libexec/banana/run-nds %ROM%\n");
		put(dir + "Only.nds", "x");
		put("/data/banana/aurora-recent.txt", std::string("\0\xff\t\n999999999999999999999\tx\n", 26)); put("/data/banana/aurora-favourites.txt", "\n\n\xff\n" + root + dir + "Only.nds\n" + root + dir + "Only.nds");
		Shell sh(one, assets, { root + "/data/roms/nds" });
		CHECK(to(sh, "@find")); sh.key(Key::A);
		CHECK(sh.finder().view() == Finder::Typing);	// (nothing played yet)
		sh.key(Key::L); CHECK(sh.finder().shown().size() == 1);
		sh.key(Key::X); CHECK(!sh.finder().rolling() && sh.finder().chosen() == root + dir + "Only.nds");
		sh.key(Key::X); CHECK(sh.key(Key::A) == Do::Launch);
		sh.key(Key::Y); CHECK(one.favourites() == std::vector<std::string>({ "\xff" }));
	}
	root = was;
}

// The Plaza's gate, with the real aurora-meet behind it that only has no Bluetooth chip: the switch, what goes along with
// yours, and visitors who are let in one by one
static void theGate(const std::string& assets)
{
	const std::string was = root;
	const aurora::Canvas wasTop = top, wasBottom = bottom;
	top = bottom = aurora::Canvas(1024, 768);
	root = was + "/gate";
	mkdir(root.c_str(), 0755);
	put("/data/roms/nds/Star Racer (Europe).nds", "x"); put("/data/roms/nds/Pear.nds", "x"); put("/data/banana/x", ""); put("/run/banana/x", "");
	menu::System own(root);
	double now = 700;
	using menu::Gate;
	auto plaza = [&](Shell& sh) { CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@plaza"; })); sh.key(Key::A); CHECK(sh.page() == Shell::Square); };
	auto tap = [&](Shell& sh, float x, float y) { sh.touchDown(x, y, now); sh.touchUp(x, y, now); };
	{	// a system without it: no button, no row in Settings
		Shell none(own, assets, { root + "/data/roms/nds" });
		plaza(none); none.key(Key::L); CHECK(none.page() == Shell::Square);
	}
	put("/usr/bin/aurora-meet", "#!/bin/sh\n", true);

	meet::Options o;
	o.home = root + "/data/banana/aurora-meetwork"; o.run = root + "/run/banana/meet"; o.script = root + "/none"; o.banana = root + "/run/banana"; o.settings = root + "/none";
	o.open = [] { return -1; };
	std::unique_ptr<meet::Air> air(new meet::Air(o));
	std::string why;
	CHECK(air->start(why));
	Shell sh(own, assets, { root + "/data/roms/nds" });
	Gate& g = sh.gate();
	// (time goes by for the menu and for aurora-meet)
	auto pass = [&](double s) { for (int i = 0; i < s * 25; i++) { sh.tick(now += .04); if (i % 5 == 0) air->step(0); } };
	auto mine = [&] { meet::Visitor v; std::string raw; const std::string me = read("/data/banana/aurora-meetwork/me"); CHECK(near::unhex(me.substr(0, 80), raw) && meet::read(raw, v, buddies::DANCES, buddies::NRARES)); return v; };

	// off until somebody turns it on, and it says first what it does
	plaza(sh); pass(.2); shot(sh, "gate-plaza");
	tap(sh, 400, 420);
	CHECK(sh.page() == Shell::Meeting && g.view() == Gate::Asking && !g.on() && menu::songFor(sh, "home", "", 0) == "plaza");
	pass(.2); shot(sh, "gate-ask");
	sh.key(Key::B); CHECK(sh.page() == Shell::Square);
	sh.key(Key::L); CHECK(sh.page() == Shell::Meeting);
	tap(sh, 300, 430); CHECK(sh.page() == Shell::Square);	// ("Not now")
	sh.key(Key::L); sh.key(Key::A); pass(1);
	CHECK(g.view() == Gate::Asking && !g.notice().empty() && !g.on() && air->state().find("on 0") == 0);	// no Starfolk yet
	sh.key(Key::B); sh.key(Key::B);
	{
		buddies::Buddy b;
		b.id = 77; b.name = "Pia"; b.author = "Somebody"; b.month = 5; b.day = 6; b.hair = 50; b.shirt = 3; b.system[2] = 8;
		std::vector<uint8_t> db = buddies::emptyDb();
		buddies::writeDb(db, { b });
		put("/data/banana/buddies/x", "");
		std::ofstream(sh.buddies().ownFile(), std::ios::binary).write((const char*)db.data(), (std::streamsize)db.size());
		own.setRares({ { buddies::rareKey(b), "robot" } });
	}
	sh.reload(); plaza(sh); sh.key(Key::L);
	CHECK(air->state().find("on 0") == 0);
	tap(sh, 300, 350); pass(1.5);	// "Turn on"
	CHECK(g.on() && g.view() == Gate::Waiting && air->state().find("on 1") == 0 && g.waiting() == 0);
	shot(sh, "gate-empty");
	{
		const meet::Visitor v = mine();
		CHECK(v.who.hair == 50 && v.who.shirt == 3 && v.who.name.empty() && v.rare == buddies::rareOf("robot") && v.greeting == 0 && !v.system);
	}
	sh.key(Key::A); CHECK(!g.notice().empty() && g.view() == Gate::Waiting);	// nobody there

	// what yours takes along
	const int danced = mine().dance;
	press(sh, Key::Down); pass(.8); shot(sh, "gate-greeting");
	sh.key(Key::Right); pass(6); CHECK(mine().greeting == 1);
	sh.key(Key::Left); sh.key(Key::Left); pass(6); CHECK(mine().greeting == meet::NGREETINGS - 1);
	tap(sh, 500, 120); pass(1); CHECK(mine().greeting == 0);
	press(sh, Key::Down); sh.key(Key::A); pass(1.3); CHECK(mine().dance == (danced + 1) % buddies::DANCES); shot(sh, "gate-dance");
	press(sh, Key::Down); sh.key(Key::A); pass(1); CHECK(!mine().system && !g.notice().empty());	// (no game has a star)
	const std::string racer = root + "/data/roms/nds/Star Racer (Europe).nds";
	own.setFavourite(racer, true);
	sh.key(Key::A); pass(1);
	CHECK(meet::sameGame(mine(), Gate::systemNumber("DS"), meet::gameNumber("star racer")));
	shot(sh, "gate-game");
	sh.key(Key::A); pass(1); CHECK(!mine().system);
	sh.key(Key::A); pass(1); CHECK(mine().system);

	// three have come: with a piece that is new, with the same one, and with another that everybody has
	auto someone = [&](int seed, int piece, int rare, bool racerToo) {
		meet::Visitor v;
		buddies::Dice d((uint32_t)seed);
		buddies::randomFace(v.who, d);
		v.who.shirt = seed % 12; v.greeting = seed % meet::NGREETINGS; v.dance = seed * 5 % buddies::DANCES; v.rare = rare; v.piece = piece;
		if (racerToo) { v.system = Gate::systemNumber("DS"); v.game = meet::gameNumber("Star Racer [b]"); }
		return meet::body(v);
	};
	auto come = [&](const std::vector<std::string>& who) {
		meet::Gate at;
		at.load(read("/data/banana/aurora-meetwork/gate"), (long)time(nullptr));
		for (const std::string& w : who) CHECK(at.come(w, "", (long)time(nullptr)));
		put("/data/banana/aurora-meetwork/gate", at.save());
		air.reset(new meet::Air(o));
		CHECK(air->start(why));
	};
	come({ someone(11, 6, 3, true), someone(12, 6, -1, false), someone(13, 9, -1, false) });
	pass(1); CHECK(g.waiting() == 0);	// (who looks at the gate just now isn't told that somebody comes)
	sh.key(Key::B); CHECK(sh.page() == Shell::Square); pass(.2);
	CHECK(g.waiting() == 3 && g.line().size() == 3); shot(sh, "gate-plaza-three");
	sh.key(Key::L); pass(.2); shot(sh, "gate-three");
	for (const char* look : { "-night", "-cozy", "-clear" }) { aurora::useLook(look); g.stale(); shot(sh, std::string("gate") + look); }
	aurora::useLook(""); g.stale();
	sh.key(Key::A);
	CHECK(g.view() == Gate::Visiting && g.act() == Gate::Opening && g.visitor().rare == 3 && g.shared() == "Star Racer");
	CHECK(read("/data/banana/aurora-pieces.txt") == "pieces 0040 0\n");	// (kept before anything is seen of it)
	// (all of a visit, part by part: tests/gate-test.cpp)
	while (g.act() != Gate::Rare) { CHECK(g.view() == Gate::Visiting); sh.key(Key::A); }
	pass(1); shot(sh, "gate-rare");
	CHECK(sh.page() == Shell::Meeting && sh.pace() == 40);
	sh.key(Key::B); CHECK(g.guests().size() == 1 && g.line().size() == 2); pass(.5); shot(sh, "gate-after");
	CHECK(sh.page() == Shell::Meeting && g.view() == Gate::Waiting && g.waiting() == 2 && air->gate().size() == 2);
	// the next one has the same piece: a double. Every press goes on one step
	sh.key(Key::A); CHECK(!g.shared().size() && read("/data/banana/aurora-pieces.txt") == "pieces 0040 1\n");
	while (g.act() != Gate::Fitting) { CHECK(g.act() != Gate::Rare); sh.key(Key::A); }
	pass(2); shot(sh, "gate-double");
	sh.key(Key::B); CHECK(sh.page() == Shell::Meeting && g.view() == Gate::Waiting && g.waiting() == 1);
	// a card that takes nothing: the visitor goes on waiting. And so with aurora-meet gone, and the piece isn't given
	mkdir((own.card() + "/aurora-pieces.txt.new").c_str(), 0755);
	sh.key(Key::A); pass(.5); CHECK(g.view() == Gate::Waiting && !g.notice().empty() && g.waiting() == 1 && air->gate().size() == 1);
	rmdir((own.card() + "/aurora-pieces.txt.new").c_str());
	air.reset();
	sh.key(Key::A); CHECK(g.view() == Gate::Waiting && !g.notice().empty() && g.waiting() == 1 && read("/data/banana/aurora-pieces.txt") == "pieces 0040 1\n");
	air.reset(new meet::Air(o)); CHECK(air->start(why) && air->gate().size() == 1);
	// left in the middle: the piece is there all the same, and whoever was let in isn't there again
	sh.key(Key::A); sh.key(Key::A); sh.key(Key::B);
	CHECK(sh.page() == Shell::Meeting && g.waiting() == 0 && read("/data/banana/aurora-pieces.txt") == "pieces 0240 1\n");
	sh.key(Key::B); CHECK(g.waiting() == 0 && sh.page() == Shell::Square);	// (aurora-meet hasn't got to it yet)
	pass(6); CHECK(air->gate().size() == 0);
	sh.key(Key::B); plaza(sh); shot(sh, "gate-plaza-four"); CHECK(g.waiting() == 0);
	tap(sh, 320, 420); CHECK(sh.page() == Shell::Meeting);
	// the light: the star on the Plaza's tile from when aurora-meet says so, until somebody looks; and switched off, none
	sh.key(Key::B); sh.key(Key::B);
	const int without = (pass(.2), shot(sh, "gate-home"), g.news());
	put("/data/banana/aurora-meetwork/light", std::to_string((long)time(nullptr) - 5) + "\n");
	come({ someone(21, 3, -1, false) });
	pass(7);
	{	// (and a green dot at the top of every page; none when the light is switched off)
		auto dot = [&] { shot(sh, "gate-star"); int n = 0; for (int y = 28; y < 52; y++) for (int x = 700; x < top.w; x++) n += (top.px[(size_t)y * top.w + x] & 0xffffff) == 0x2fae52; return n; };
		const int with = dot();
		own.setVisitorLight(false); pass(.1); CHECK(dot() < with - 60);
		own.setVisitorLight(true); pass(.1); CHECK(dot() == with);
	}
	CHECK(!without && g.news() && access((o.run + "/light").c_str(), F_OK) == 0); shot(sh, "gate-star");
	CHECK(own.visitorLight()); own.setVisitorLight(false); CHECK(!own.visitorLight()); pass(.1);
	own.setVisitorLight(true); pass(.1);
	plaza(sh); pass(1); CHECK(!g.news() && access((o.run + "/light").c_str(), F_OK) && g.waiting() == 1);
	sh.key(Key::L); press(sh, Key::Down, 4); sh.key(Key::A); CHECK(!own.visitorLight()); pass(.1); shot(sh, "gate-light"); sh.key(Key::A); CHECK(own.visitorLight());
	press(sh, Key::Up, 4);
	// off again, and nobody left to visit others: off by itself
	press(sh, Key::Down, 5); sh.key(Key::A); pass(1.5); CHECK(!g.on() && air->state().find("on 0") == 0); shot(sh, "gate-off");
	sh.key(Key::A); CHECK(g.view() == Gate::Asking); sh.key(Key::A); pass(1.5); CHECK(g.on() && air->state().find("on 1") == 0);
	press(sh, Key::Down, 9); sh.key(Key::A); CHECK(sh.page() == Shell::Square);
	sh.key(Key::B);
	unlink(sh.buddies().ownFile().c_str());
	sh.reload(); pass(11); CHECK(air->state().find("on 0") == 0);
	// from Settings, and back there
	CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@settings"; }));
	sh.key(Key::A); press(sh, Key::Down, 2); sh.key(Key::A); CHECK(sh.settings().page() == aurora::Prefs::Wireless); pass(.1);
	press(sh, Key::Down, 3); shot(sh, "gate-settings"); sh.key(Key::A); CHECK(sh.page() == Shell::Meeting);
	sh.key(Key::B); CHECK(sh.page() == Shell::Settings && sh.settings().page() == aurora::Prefs::Wireless);
	sh.touchDown(300, 24 + 6 * 64 + 20, now); sh.touchUp(300, 24 + 6 * 64 + 20, now); CHECK(sh.settings().page() == aurora::Prefs::Main);	// (the last of seven rows is on the screen)
	root = was; top = wasTop; bottom = wasBottom;
}

int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	const std::string assets = argv[1];
	out = argv[2];
	root = out + "menu-root";
	if (system(("rm -rf '" + root + "'").c_str()) != 0) return 2;
	mkdir(root.c_str(), 0755);
	findGames(assets);
	if (argc > 3) { printf(fails ? "%d checks failed\n" : "all checks passed\n", fails); return fails ? 1 : 0; }	// (anything after the folder: only that page)
	for (const char* g : { "zebra.nds", "Apple.3dsx", "notes.txt", "._hidden.nds" }) put(std::string("/data/roms/nds/") + g, "x");
	put("/etc/banana/systems.conf", "[nds]\nrun = /usr/libexec/banana/run-nds %ROM%\nperf = superdrastic\n[3ds]\nrun = /usr/libexec/banana/run-3ds %ROM%\n[gba]\nrun = no\n");
	put("/etc/banana/version", "0.8.1\n");
	put("/etc/banana/board", "rgds-plus\n");
	put("/usr/libexec/banana/run-nds", "#!/bin/sh\n", true);
	put("/usr/libexec/banana/volume", "#!/bin/sh\n[ $1 = get ] && cat " + root + "/vol || echo $2 > " + root + "/vol\n", true);
	put("/vol", "60\n");
	put("/usr/libexec/banana/tailscale", "#!/bin/sh\nr=" + root + "\ncase $1 in\nup) [ -e $r/vpn-there ] || exit 2; : > $r/vpn-up;;\ndown) rm -f $r/vpn-up;;\nstatus) [ -e $r/vpn-there ] || { echo state=missing; exit 0; }; if [ -e $r/vpn-up ]; then echo state=login; echo url=https://login.tailscale.com/a/abc123; else echo state=off; fi;;\nesac\n", true);
	put("/usr/libexec/banana/wifi", "#!/bin/sh\ncase $1 in\nscan) printf 'bssid / frequency / signal level / flags / ssid\\naa\\t2412\\t-50\\t[WPA2-PSK-CCMP]\\tHome\\nbb\\t2412\\t-70\\t[ESS]\\tCafe\\n';;\nstatus) echo wpa_state=DISCONNECTED;;\n*) echo $1 >> " + root + "/wifi-ran;;\nesac\n", true);
	put("/usr/libexec/banana/bluetooth", "#!/bin/sh\ncase $1 in\ndevices|scan) printf 'AA:BB:CC:DD:EE:01\\t0\\t0\\tgamepad\\tNew pad\\nAA:BB:CC:DD:EE:02\\t1\\t0\\taudio\\tMy buds\\n';;\nup|down) echo $1 >> " + root + "/bt-ran;;\n*) echo \"$1 $2\" >> " + root + "/bt-ran; echo OK;;\nesac\n", true);
	put("/usr/libexec/banana/update", "#!/bin/sh\ncase $1 in\nlist) printf '" + root + "/data/banana/updates/a.update.tar\\t0.8.1\\trgds-plus\\n';;\napply) echo 'writing 40%' > " + root + "/run/banana/update-status;;\nesac\n", true);
	for (const char* p : { "backlight0", "backlight1" })
	{
		put(std::string("/sys/class/backlight/") + p + "/max_brightness", "200\n");
		put(std::string("/sys/class/backlight/") + p + "/brightness", "100\n");
	}
	put("/data/banana/settings.conf", "theme = x\nwifi = on\n");
	put("/data/bios/keep.bin", "bios");
	put("/data/pictures/cat.png", "cat");
	put("/data/pictures/dog.png", "dog");
	put("/data/pictures/old/a.txt", "a");
	mkdir((root + "/run").c_str(), 0755);
	mkdir((root + "/run/banana").c_str(), 0755);

	menu::System sys(root);
	auto list = menu::games({ root + "/data/roms/nds", out + "no-such-folder" }, sys);
	CHECK(list.size() == 2 && list[0].title == "Apple" && list[0].system == "3DS" && list[1].system == "DS");

	// a packed game file (.zcci) is a 3DS game like the others
	put("/data/roms/3ds/Packed.zcci", "x");
	auto packed = menu::games({ root + "/data/roms/3ds" }, sys);
	CHECK(packed.size() == 1 && packed[0].title == "Packed" && packed[0].system == "3DS");

	// starting a game: the system's own line, the file name quoted
	menu::Launch l = sys.launch("/data/roms/nds/Tom's game.nds");
	CHECK(l.problem.empty() && l.command == "/usr/libexec/banana/run-nds '/data/roms/nds/Tom'\\''s game.nds'" && l.perf == "superdrastic");
	CHECK(!sys.launch("/data/roms/3ds/x.3dsx").problem.empty());	// (no run-3ds in this tree)
	sys.addPlayed("/g.nds", 40); sys.addPlayed("/g.nds", 30);
	CHECK(sys.played("/g.nds") == 70);

	// the achievements: worked out from how long and on which days games were played
	{
		using menu::PlayDay;
		auto done = [](const std::vector<menu::Badge>& all) { std::string s; for (const auto& b : all) if (b.have >= b.need) s += b.id + " "; return s; };
		auto day = [](long n, long seconds) { PlayDay d; d.number = n; d.seconds = seconds; return d; };
		CHECK(menu::dateOf(20454) == "2026-01-01" && menu::dayOf(20454 * 86400L + 43200) == 20454);
		CHECK(menu::badges({}, {}, 20500, 0).size() == 15 && done(menu::badges({}, {}, 20500, 0)).empty());
		CHECK(done(menu::badges({ { "/data/roms/nds/a.nds", 59 }, { "/data/roms/ports/Browser.sh", 90000 } }, {}, 20500, 0)).empty());	// (a look, and an app)
		CHECK(done(menu::badges({ { "/usr/share/aurora/games/Blocks.nds", 60 } }, {}, 20500, 1)) == "first homemade buddy ");
		CHECK(done(menu::badges({ { "/data/roms/nds/a.nds", 5 * 3600 }, { "/run/sd2/roms/gba/b.gba", 100 }, { "/data/roms/gb/c.gb", 100 }, { "/data/roms/gb/d.gb", 100 }, { "/data/roms/gb/e.gb", 100 } }, {}, 20500, 6)) ==
			"first hour friend explorer traveller buddy gang ");
		// days: a short one counts once it is over, a day off, two weeks away; one in the future is a wrong clock
		CHECK(done(menu::badges({}, { day(20500, 600) }, 20500, 0)).empty() && done(menu::badges({}, { day(20500, 600) }, 20501, 0)) == "short ");
		CHECK(done(menu::badges({}, { day(20500, 9000), day(20501, 9000) }, 20501, 0)).empty());
		CHECK(done(menu::badges({}, { day(20500, 9000), day(20502, 9000) }, 20502, 0)) == "air " && done(menu::badges({}, { day(20500, 9000), day(20514, 9000) }, 20514, 0)) == "air back ");
		CHECK(done(menu::badges({}, { day(20500, 9000), day(29000, 9000) }, 20500, 0)).empty());
		// the streak: one day off breaks nothing, two do; today isn't over yet
		const std::vector<PlayDay> some = { day(20490, 60), day(20493, 60), day(20494, 60), day(20496, 60), day(29000, 60) };
		CHECK(menu::streakOf(some, 20496) == 3 && menu::streakOf(some, 20498) == 3 && menu::streakOf(some, 20499) == 0 && menu::streakOf({}, 20496) == 0);
		// what is written down: a game of a minute or more, both plays of a day together; nothing with a clock never set
		const long noon = 20500 * 86400L + 43200;
		sys.addPlayed("/g.nds", 30, noon); sys.addPlayed("/data/roms/ports/Browser.sh", 600, noon); sys.addPlayed("/g.nds", 600, 3600);
		CHECK(sys.playDays().empty());
		sys.addPlayed("/g.nds", 100, noon); sys.addPlayed("/g.nds", 60, noon + 60); sys.addPlayed("/g.nds", 60, noon + 86400);
		CHECK(sys.playDays().size() == 2 && sys.playDays()[0].number == 20500 && sys.playDays()[0].seconds == 160 && read("/data/banana/aurora-days.txt") == "2026-02-16\t160\n2026-02-17\t60\n");
		CHECK(remove((root + "/data/banana/aurora-days.txt").c_str()) == 0 && remove((root + "/data/banana/aurora-played.txt").c_str()) == 0);

		// the page, from its tile: a new one is told once and stays earned when the game is gone
		setenv("TZ", "UTC0", 1); tzset();
		{ Shell none(sys, assets, { root + "/data/roms/nds" }); CHECK(!there("/data/banana/aurora-badges.txt")); }
		const long now0 = (long)time(nullptr);
		sys.addPlayed("/usr/share/aurora/games/Blocks.nds", 4000, now0 - 2 * 86400);
		sys.addPlayed("/data/roms/nds/Apple.nds", 2000, now0);
		Shell sh(sys, assets, { root + "/data/roms/nds" });
		CHECK(sys.earned().size() == 4 && sys.earned().count("air") && sys.earned()["first"] == menu::dateOf(menu::dayOf(now0)));
		shot(sh, "badges-new");
		CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@badges"; }));
		shot(sh, "badges-tile");
		sh.key(Key::A); CHECK(sh.page() == Shell::Badges && sh.medals().all().size() == 15);
		shot(sh, "badges");
		sh.key(Key::Down); CHECK(sh.medals().selected() == 5); shot(sh, "badges-far");
		press(sh, Key::Down, 5); press(sh, Key::Right, 9); CHECK(sh.medals().selected() == 14);
		sh.touchDown(76, 110, 0); sh.touchUp(76, 110, .1); CHECK(sh.medals().selected() == 0);
		sh.touchDown(50, 20, 0); sh.touchUp(50, 20, .1); CHECK(sh.page() == Shell::Home);
		sh.key(Key::A); sh.key(Key::B); CHECK(sh.page() == Shell::Home);
		// switched on, the streak stands beside the date: the day before yesterday and today are two
		sys.setSetting("play_streak", "on");
		for (const char* l : { "", "-cozy", "-night", "-clear" })
		{
			aurora::useLook(l);
			sys.setSetting("aurora_look", l);
			Shell on(sys, assets, { root + "/data/roms/nds" });
			CHECK(on.days() == 2);
			CHECK(find(on, [](const aurora::Item& i) { return i.key == "@badges"; }));
			on.key(Key::A);
			for (int wide : { 640, 1024 })
			{
				top = aurora::Canvas(wide, wide * 3 / 4); bottom = aurora::Canvas(wide, wide * 3 / 4);
				shot(on, std::string("badges") + l + "-" + std::to_string(wide));
			}
			top = aurora::Canvas(640, 480); bottom = aurora::Canvas(640, 480);
		}
		aurora::useLook(""); sys.setSetting("aurora_look", ""); sys.setSetting("play_streak", "");
		for (const char* f : { "days", "played", "last", "badges" }) CHECK(remove((root + "/data/banana/aurora-" + f + ".txt").c_str()) == 0);
	}

	// folders of your own: X puts a game in one, it is saved, B comes back, taking the last game out removes it
	{
		aurora::Home h(assets);
		auto make = [](const char* k) { aurora::Item it; it.key = k; it.title = k; it.system = "DS"; return it; };
		h.setItems({ make("a"), make("b"), make("c") });
		h.key(Key::X); CHECK(h.choosing());
		aurora::Action did = h.key(Key::A);	// "New folder"
		CHECK(did.type == aurora::Action::Changed && h.items().size() == 3 && h.items()[0].key == "dir:Folder 1");
		h.key(Key::Down); h.key(Key::X); h.key(Key::A);	// b into Folder 1
		CHECK(h.items().size() == 2 && h.save(out + "folders.txt"));
		aurora::Home again(assets);
		again.load(out + "folders.txt");
		again.setItems({ make("c"), make("b"), make("a") });
		CHECK(again.items().size() == 2 && again.items()[0].key == "dir:Folder 1" && again.items()[1].key == "c");
		CHECK(again.key(Key::A).type == aurora::Action::None && again.folder() == "Folder 1" && again.items().size() == 2);
		again.setItems({ make("a"), make("b"), make("c") });	// (back from a game: the folder stays open)
		CHECK(again.folder() == "Folder 1" && again.items()[0].key == "a");
		again.key(Key::X); again.key(Key::A);	// a back to the home screen
		again.key(Key::X); again.key(Key::A);	// b too: the empty folder goes
		CHECK(again.folder().empty() && again.items().size() == 3);
		// dragged onto a folder with a finger
		float x, y, to;
		h.middle(1, x, y); h.middle(0, x, to);
		h.touchDown(x, y, 0); h.touchMove(x, y, 1);
		CHECK(h.moving());
		h.touchMove(x, to, 1.1);
		CHECK(h.touchUp(x, to, 1.2).type == aurora::Action::Changed && h.items().size() == 1);
	}

	// as many folders as there are games, and the card reaches them all
	{
		aurora::Home h(assets);
		std::vector<aurora::Item> many;
		for (int i = 0; i < 12; i++) { aurora::Item it; it.key = it.title = "g" + std::to_string(i); it.system = "DS"; many.push_back(it); }
		h.setItems(many);
		for (int i = 0; i < 12; i++)
		{
			while (h.selected() < i)	// (three rows: down a column, then on to the next)
				if (h.selected() % 3 != 2) h.key(Key::Down); else { h.key(Key::Up); h.key(Key::Up); h.key(Key::Right); }
			h.key(Key::X); h.key(Key::Up); h.key(Key::A);	// the card's last row: a new folder
		}
		CHECK(h.items().size() == 12 && h.items()[11].system.empty());
	}

	// another console's games: in a folder named after it, started by that console's own line
	{
		put("/etc/banana/systems.conf", "[nds]\nrun = /usr/libexec/banana/run-nds %ROM%\nperf = superdrastic\n[3ds]\nrun = /usr/libexec/banana/run-3ds %ROM%\n[gba]\nname = Game Boy Advance\next = gba zip\nrun = /usr/libexec/banana/run-gba gpsp %ROM%\n[ports]\next = sh\nrun = /usr/libexec/banana/run-gba %ROM%\n");
		put("/usr/libexec/banana/run-gba", "#!/bin/sh\n", true);
		put("/data/roms/gba/My own.gba", "x");
		put("/data/roms/gba/readme.txt", "x");
		CHECK(sys.consoles().size() == 1 && sys.consoles()[0].name == "Game Boy Advance");
		const menu::Launch g = sys.launch(root + "/data/roms/gba/My own.gba");
		CHECK(g.problem.empty() && g.system == "gba" && g.command.find("run-gba gpsp ") != std::string::npos);
		CHECK(sys.launch("/data/roms/nds/a.nds").system == "nds");
		Shell sh(sys, assets, { root + "/data/roms/nds" });
		CHECK(sh.home().items().size() == 11);	// two games, Files, Settings, Buddies, Plaza, Media player, Consoles, Achievements, Find a game
		CHECK(sh.home().count("Game Boy Advance") == 1);
		// the page of consoles, from its small button: DS, 3DS and this one; its games open, B comes back to the page
		CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@consoles"; })); sh.key(Key::A);
		CHECK(sh.page() == Shell::Systems && sh.consoles().all().size() == 3 && sh.consoles().all()[0].games == 1);
		shot(sh, "consoles");
		{
			// more than fit: they scroll, those without games are pale and at the end
			menu::Consoles many(assets);
			std::vector<menu::Consoles::Entry> all;
			const char* const ids[] = { "nds", "Nintendo DS", "3ds", "Nintendo 3DS", "gb", "Game Boy", "gbc", "Game Boy Color", "gba", "Game Boy Advance", "nes", "NES", "snes", "Super Nintendo", "n64", "Nintendo 64",
				"psx", "PlayStation", "psp", "PSP", "megadrive", "Mega Drive", "mastersystem", "Master System", "gamegear", "Game Gear", "dreamcast", "Dreamcast", "pcengine", "PC Engine", "atari2600", "Atari 2600",
				"c64", "Commodore 64", "arcade", "Arcade", "virtualboy", "Virtual Boy", "nothing-known", "Some console" };
			for (size_t i = 0; i < std::size(ids); i += 2) all.push_back({ ids[i], ids[i + 1], i % 10 == 6 ? 0 : (int)(i * 7 % 23) + 1 });
			many.open(all);
			for (int i = 0; i < 4; i++) many.key(Key::Right);
			aurora::Status st; st.date = "Mon 28 Dec"; st.clock = "18:30"; st.battery = 80; st.wifi = 3;
			aurora::Canvas t(1024, 768), b(1024, 768);
			many.draw(t, b, st);
			for (auto* c : { &t, &b }) { for (uint32_t& q : c->px) q = (q & 0xff00ff00u) | (q >> 16 & 255) | (q & 255) << 16; stbi_write_png((out + (c == &t ? "many-top.png" : "many-bottom.png")).c_str(), 1024, 768, 4, c->px.data(), 4096); }
			CHECK(many.all().back().games == 0 && many.all()[0].games > 0);
			for (int i = 0; i < 40; i++) many.key(Key::Down);
			CHECK(many.chosen()->games == 0);
			many.key(Key::R); CHECK(many.chosen() == &many.all().back());
			CHECK(!many.picked()); many.tap(70, 110); CHECK(!many.picked()); many.tap(70, 110); CHECK(many.picked() && !many.picked());
			CHECK(!many.tap(40, 20) && !many.key(Key::B));
		}
		while (sh.consoles().chosen()->id != "gba") sh.key(Key::Right);
		sh.key(Key::A);
		CHECK(sh.page() == Shell::Home && sh.home().folder() == "Game Boy Advance" && sh.home().items().size() == 1);
		shot(sh, "console-games");
		CHECK(sh.key(Key::A) == Do::Launch && sh.game() == root + "/data/roms/gba/My own.gba");
		sh.key(Key::B); CHECK(sh.page() == Shell::Systems);
		// a game taken out to the home screen, and put back in its console
		sh.key(Key::A); sh.key(Key::X); sh.key(Key::A);
		CHECK(sh.home().folder().empty() && sh.home().items().size() == 12 && sh.home().count("Game Boy Advance") == 0);
		sh.reload(); CHECK(sh.home().items().size() == 12);
		CHECK(find(sh, [](const aurora::Item& i) { return i.system == "Game Boy Advance"; }));
		sh.key(Key::X); sh.key(Key::A);
		CHECK(sh.home().items().size() == 11 && sh.home().count("Game Boy Advance") == 1);
		// an order saved when consoles had a tile of their own still loads
		CHECK(read("/data/banana/aurora-home.txt").find("dir:Game Boy Advance") != std::string::npos);
		CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@consoles"; })); sh.key(Key::A);
		while (sh.consoles().chosen()->id != "nds") sh.key(Key::Left);
		sh.key(Key::A); CHECK(sh.page() == Shell::Home && sh.home().chosen()->system == "DS");
		// its cover from the card, when there is one
		mkdir((root + "/data/roms/gba/media").c_str(), 0755);
		mkdir((root + "/data/roms/gba/media/box").c_str(), 0755);
		aurora::Item art;
		aurora::boxArt(root + "/data/roms/gba/My own.gba", art);
		CHECK(art.icon.empty());
		std::ifstream from(assets + "/bottom.jpg", std::ios::binary);
		std::ofstream(root + "/data/roms/gba/media/box/My own.jpg", std::ios::binary) << from.rdbuf();
		aurora::boxArt(root + "/data/roms/gba/My own.gba", art);
		CHECK(!art.icon.empty());
		unlink((root + "/data/roms/gba/My own.gba").c_str());
		sh.reload();
		CHECK(sh.home().items().size() == 11 && sh.home().count("Game Boy Advance") == 0);
		// a port or an app unpacked in roms/ports (BananaBrowser.sh): a tile in the folder "Apps", started as a port
		put("/data/roms/ports/BananaBrowser.sh", "#!/bin/sh\n");
		put("/data/roms/ports/notes.txt", "x");
		sh.reload();
		bool apps = false;
		for (auto& i : sh.home().items()) if (i.key == "dir:Apps") apps = true;
		CHECK(apps && sh.home().items().size() == 12);
		CHECK(sys.launch(root + "/data/roms/ports/BananaBrowser.sh").system == "ports");
	}
	put("/etc/banana/systems.conf", "[nds]\nrun = /usr/libexec/banana/run-nds %ROM%\nperf = superdrastic\n[3ds]\nrun = /usr/libexec/banana/run-3ds %ROM%\n[gba]\nrun = no\n");

	double now = 0;
	{
		// what the menu sounds like
		Shell sh(sys, assets, { root + "/data/roms/nds" });
		menu::Ear ear;
		using menu::Touch;
		auto after = [&](Key k, Touch t) { sh.key(k); return ear.listen(sh, t, false); };
		menu::Ear::Heard h = ear.listen(sh, Touch::None, false);
		CHECK(h.click.empty() && !h.newTune);	// nothing by itself
		h = ear.listen(sh, Touch::None, false); CHECK(h.click.empty() && !h.newTune);
		// a step: hardly a sound, and the tune of the tile that is chosen now (after a rest on it: the player's)
		h = after(Key::Down, Touch::Key);
		CHECK(h.click == "tick" && h.soft && h.newTune && sh.home().chosen() && h.tune == menu::tuneFor(sh.home().chosen()->key));
		// at the edge nothing moves: a soft bump, and the tune isn't played again
		for (int i = 0; i < 20; i++) sh.key(Key::Left);
		ear.listen(sh, Touch::None, false);
		h = after(Key::Left, Touch::Key); CHECK(h.click == "bump" && h.soft && !h.newTune);
		h = after(Key::Right, Touch::None); CHECK(h.click.empty() && h.newTune);	// (held down: it runs through them silently)
		sh.key(Key::Left); ear.listen(sh, Touch::None, false);
		h = after(Key::B, Touch::Back); CHECK(h.click == "bump");
		// a page: it opens, the tune ends, the song goes behind it; its own steps; and back
		sh.start(); h = ear.listen(sh, Touch::Key, false); CHECK(h.click == "app-power" && h.newTune && h.tune.empty());
		h = after(Key::Up, Touch::Key); CHECK(h.click == "tick" && h.soft);
		h = after(Key::B, Touch::Back); CHECK(h.click == "back" && !h.newTune);
		// a tile picked up and put down
		h = after(Key::Y, Touch::Key); if (sh.home().moving()) { CHECK(h.click == "pop"); h = after(Key::B, Touch::Back); CHECK(h.click == "back"); }
		// a game opens with all of its tune, and nothing over it; what has none has the common sound
		{
			Shell one(sys, assets, { root + "/data/roms/nds" });
			menu::Ear by;
			by.listen(one, Touch::None, false);
			for (int i = 0; i < 40 && one.game().empty(); i++) if (one.key(Key::A) != menu::Do::Launch) { one.key(Key::B); one.key(i % 6 == 5 ? Key::Right : Key::Down); }
			CHECK(!one.game().empty());
			h = by.listen(one, Touch::Choose, true); CHECK(h.whole && h.newTune && h.click.empty() && h.tune == menu::tuneFor(one.game()) && !h.tune.empty());
		}
		h = ear.listen(sh, Touch::Choose, true); CHECK(sh.game().empty() && h.click == "open" && h.newTune && h.tune.empty() && !h.whole);
		// the songs
		CHECK(menu::songFor(sh, "auto", "", 0) == "home" && menu::songFor(sh, "auto", "-clear", 0) == "home" && menu::songFor(sh, "auto", "-cozy", 0) == "evening" && menu::songFor(sh, "auto", "-night", 9) == "evening");
		CHECK(menu::songFor(sh, "weekend", "", 0) == "weekend" && menu::songFor(sh, "no such song", "", 0) == "home");
		CHECK(menu::songFor(sh, "plaza", "-cozy", 0) == "plaza" && menu::songFor(sh, "off", "", 0).empty() && menu::songFor(sh, "auto", "", 301).empty());
		// tunes: every one that can be asked for is there; the same game has the same one wherever it is
		auto there = [&](const std::string& t) { return access((assets + "/music/tunes/" + t + ".wav").c_str(), R_OK) == 0; };
		for (const auto& i : sh.home().items()) if (!i.key.empty()) CHECK(there(menu::tuneFor(i.key)));
		for (const char* g : { "/usr/share/aurora/games/Blocks.nds", "/x/Blocks 3D.nds", "/x/Desk.nds", "/x/Little One.nds", "/x/Little One 2.nds", "/x/Moon & Bloop.nds" }) { const std::string t = menu::tuneFor(g); CHECK(there(t) && t.find('-') == std::string::npos); }
		std::set<std::string> kinds, all;
		for (const char* id : { "nds", "3ds", "gb", "gba", "psp", "n64", "ports" })
			for (int i = 0; i < 60; i++)
			{
				const std::string t = menu::tuneFor(std::string("/data/roms/") + id + "/Game " + std::to_string(i) + ".zip");
				CHECK(there(t));
				kinds.insert(t.substr(0, t.find('-'))); all.insert(t);
			}
		CHECK(kinds.size() == 5 && all.size() == 40);
		CHECK(menu::tuneFor("/data/roms/nds/A Game.nds") == menu::tuneFor("/run/sd2/roms/nds/A Game.nds") && menu::tuneFor("/data/roms/nds/日本.nds").size() > 3);
		CHECK(menu::tuneFor("").empty() && menu::tuneFor("dir:My own").empty() && menu::tuneFor("@power") == "power" && menu::tuneFor("@no such app").empty());
		// and every click
		for (const char* c : { "move0", "move1", "move2", "move3", "move4", "move5", "move6", "tick", "pop", "open", "back", "spin", "bump", "start",
			"app-settings", "app-network", "app-files", "app-power", "app-devices", "app-mail", "app-buddies", "app-consoles", "app-badges", "app-media", "app-widgets", "app-friends", "app-find", "ring", "note", "sent" }) CHECK(access((assets + "/music/clicks/" + c + ".wav").c_str(), R_OK) == 0);
	}

	{
		Shell sh(sys, assets, { root + "/data/roms/nds" });
		CHECK(sh.home().items().size() == 11);	// two games, Files, Settings, Buddies, Media player, Consoles, Achievements, Find a game
		CHECK(sh.key(Key::A) == Do::Launch && sh.game() == root + "/data/roms/nds/Apple.3dsx");
		shot(sh, "home");
		// the power card
		sh.start(); CHECK(sh.page() == Shell::Power && sh.choice() == 2);
		CHECK(sh.key(Key::A) == Do::Nothing && sh.page() == Shell::Home);
		sh.start(); press(sh, Key::Up, 4); CHECK(sh.key(Key::A) == Do::PowerOff);
		press(sh, Key::Down); CHECK(sh.key(Key::A) == Do::Restart);
		shot(sh, "power");
		sh.start(); CHECK(sh.page() == Shell::Home);
		sh.start(); sh.touchDown(320, 130, now); CHECK(sh.touchUp(320, 130, now) == Do::Nothing);	// chooses
		sh.touchDown(320, 130, now); CHECK(sh.touchUp(320, 130, now) == Do::PowerOff);		// does it
		sh.key(Key::B);

		// Settings: the tile after Files
		sh.start(); sh.key(Key::B);
		press(sh, Key::Right); press(sh, Key::Down);	// (three rows: Find a game ends the first column, Files and this are in the next)
		CHECK(sh.key(Key::A) == Do::Nothing && sh.page() == Shell::Settings);
		CHECK(sh.settings().values.volume == 60 && sh.settings().values.brightness == 50);
		shot(sh, "settings");
		press(sh, Key::R); CHECK(read("/sys/class/backlight/backlight1/brightness") == "110\n" && read("/data/banana/backlight") == "550 550\n");
		press(sh, Key::Down); press(sh, Key::Right); CHECK(read("/vol") == "65\n");
		// four groups under the sliders. Sleep and power: the third
		using aurora::Prefs;
		press(sh, Key::Down, 2); press(sh, Key::A); CHECK(sh.settings().page() == Prefs::Sleeping);
		shot(sh, "settings-sleep");
		press(sh, Key::A); CHECK(read("/data/banana/bananad.conf") == "autosleep_minutes = 15\n");
		press(sh, Key::Down); press(sh, Key::A); CHECK(read("/data/banana/bananad.conf").find("lid_sleep = no") != std::string::npos);
		press(sh, Key::Down); press(sh, Key::A);	// Game speed
		CHECK(sys.fastGames() && read("/data/banana/settings.conf").find("theme = x") != std::string::npos);
		press(sh, Key::Down); press(sh, Key::A); CHECK(sh.page() == Shell::Power);	// Turn off
		sh.key(Key::B); CHECK(sh.page() == Shell::Settings && sh.settings().page() == Prefs::Sleeping);
		press(sh, Key::Down); press(sh, Key::A); CHECK(sh.settings().page() == Prefs::Main);	// (the last row goes back)
		// the clock's time zone, the menu's sounds and the look: each press goes on to the next one, kept in settings.conf
		press(sh, Key::Right); press(sh, Key::A); CHECK(sh.settings().page() == Prefs::System);
		shot(sh, "settings-system");
		press(sh, Key::Down); press(sh, Key::A);	// Time zone
		CHECK(read("/data/banana/settings.conf").find("timezone = CET-1CEST") != std::string::npos);
		press(sh, Key::B); CHECK(sh.page() == Shell::Settings && sh.settings().page() == Prefs::Main);
		press(sh, Key::Up); press(sh, Key::A); CHECK(sh.settings().page() == Prefs::Looks);
		shot(sh, "settings-look");
		press(sh, Key::Down, 2);	// Music: round once, back to where it was
		CHECK(sh.music() == "auto");
		for (const char* m : { "home", "evening", "bubbles", "moonrise", "weekend", "plaza", "off", "auto" }) { press(sh, Key::A); CHECK(sh.music() == m && sys.setting("music", "") == m); }
		{
			// the top buttons: the usual five (no Friends on this one), then others in their places; kept on the card
			using menu::Bar;
			press(sh, Key::Up); press(sh, Key::A); CHECK(sh.settings().page() == Prefs::Yours);
			press(sh, Key::Down, 3); press(sh, Key::A);
			Bar& b = sh.topBar();
			auto now = [&] { std::string l; for (const auto& p : b.places()) l += p; return l; };
			CHECK(sh.page() == Shell::TopBar && now() == "@consoles@buddies@friends@settings@plaza" && menu::songFor(sh, "home", "", 0) == "settings");
			shot(sh, "top-buttons");
			press(sh, Key::Right, 2); press(sh, Key::A); CHECK(b.place() == 2 && b.choice() == 0);
			for (int i = 0; i < 20 && b.choice() < 5; i++) sh.key(i % 5 == 4 ? Key::Down : Key::Right);
			shot(sh, "top-buttons-choose");
			sh.key(Key::A);
			CHECK(b.choice() == -1 && now() != "@consoles@buddies@friends@settings@plaza" && sys.setting("top_buttons", "").rfind("consoles,buddies,", 0) == 0);
			// one that is up there already: the two change places; touched
			const std::string first = b.places()[0], last = b.places()[4];
			sh.touchDown(60, 50, 1); sh.touchUp(60, 50, 1); CHECK(b.place() == 0);
			for (float x = 70; x < 640; x += 125) for (float y = 180; y < 480; y += 114) if (b.places()[0] != last) { sh.touchDown(60, 50, 1); sh.touchUp(60, 50, 1); sh.touchDown(x, y, 1); sh.touchUp(x, y, 1); }
			CHECK(b.places()[0] == last && std::set<std::string>(b.places().begin(), b.places().end()).size() == 5);
			sh.key(Key::Y); CHECK(now() == "@consoles@buddies@friends@settings@plaza");
			sh.key(Key::B); CHECK(sh.page() == Shell::Settings && sh.settings().page() == Prefs::Yours);
			// held down on the home screen: its place; a short touch opens the app
			press(sh, Key::B, 3); CHECK(sh.page() == Shell::Home);
			const auto shown = b.buttons({ "@consoles", "@buddies", "@settings", "@plaza" });
			CHECK(shown.size() == 4 && shown[2].first == "@settings");
			auto touch = [&](float x, double t) { sh.touchDown(x, 28, 5); sh.touchUp(x, 28, 5 + t); };
			float x = 100;
			for (; x < 530; x += 10) { touch(x, .1); if (sh.page() == Shell::Square) break; if (sh.page() != Shell::Home) sh.key(Key::B); }
			CHECK(sh.page() == Shell::Square); sh.key(Key::B);
			touch(x + 8, .9); CHECK(sh.page() == Shell::TopBar && b.place() == 4);
			sh.key(Key::B); CHECK(sh.page() == Shell::Home);
			CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@settings"; })); sh.key(Key::A);
			for (int i = 0; i < 9 && sh.settings().selected() != 3; i++) sh.key(i < 4 ? Key::Down : i == 4 ? Key::Up : Key::Right);
			sh.key(Key::A); CHECK(sh.settings().page() == Prefs::Looks);
			press(sh, Key::Up, 9); sh.key(Key::Down);
		}
		{
			// Make it yours: the one row, your colour, your wallpaper; each kept on the card and there after a new start
			press(sh, Key::A); CHECK(sh.settings().page() == Prefs::Yours);
			shot(sh, "yours");
			press(sh, Key::A); CHECK(sh.home().inLine() && sys.setting("home_layout", "") == "row");
			const uint32_t usual = aurora::ACCENT;
			press(sh, Key::Down); press(sh, Key::A); CHECK(sys.setting("colour", "") == "blue" && aurora::ACCENT != usual);
			shot(sh, "yours-blue");
			press(sh, Key::Down); press(sh, Key::A); CHECK(sh.page() == Shell::Playing && sh.media().tab() == menu::Media::Photos);
			sh.key(Key::X);	// (no photo on this one: nothing happens)
			sh.key(Key::B); CHECK(sh.page() == Shell::Home);
			for (const char* d : { "music", "photos", "videos", "voice" }) rmdir((root + "/data/" + d).c_str());	// (the empty folders the player made)
			{
				std::ofstream f(sys.card() + "/aurora-wallpaper", std::ios::binary);
				const uint32_t head[3] = { 0x57414c4c, 640, 480 };
				f.write((const char*)head, sizeof head);
				for (int y = 0; y < 480; y++) for (int x = 0; x < 640; x++) { const uint32_t q = 0xff000000u | (x * 255 / 640) << 16 | (160 << 8) | (y * 255 / 480); f.write((const char*)&q, 4); }
			}
			{
				Shell anew(sys, assets, { root + "/data/roms/nds" });
				CHECK(anew.home().inLine() && aurora::ACCENT != usual);
				anew.tick(1);
				shot(anew, "row-wallpaper");
				// down to the round buttons, along them, and back up; a round one opens its app
				const int was = anew.home().selected();
				anew.key(Key::Down); CHECK(anew.home().button() >= 0 && anew.home().selected() == was);
				for (int i = 0; i < 9; i++) anew.key(Key::Left);
				CHECK(anew.home().button() == 0);
				shot(anew, "row-button");
				for (int i = 0; i < 9; i++) anew.key(Key::Right);
				anew.key(Key::A); CHECK(anew.page() == Shell::Square);
				anew.key(Key::B); CHECK(anew.page() == Shell::Home);
				anew.key(Key::Up); CHECK(anew.home().button() < 0);
				// the sounds: a tick along the buttons
				menu::Ear ear;
				ear.listen(anew, menu::Touch::None, false);
				anew.key(Key::Down); CHECK(ear.listen(anew, menu::Touch::Key, false).click == "tick");
				anew.key(Key::B);
				// a page on and back
				anew.key(Key::L); anew.key(Key::L); anew.key(Key::L); anew.key(Key::L); anew.key(Key::L); const int first = anew.home().selected();
				anew.key(Key::R); CHECK(anew.home().selected() > first); anew.key(Key::L); CHECK(anew.home().selected() == first);
				// Settings knows of the wallpaper, and takes it away
				for (int i = 0; i < 30 && !(anew.home().chosen() && anew.home().chosen()->key == "@settings"); i++) anew.key(Key::Right);
				anew.key(Key::A); CHECK(anew.page() == Shell::Settings);
				for (int i = 0; i < 9 && anew.settings().selected() != 3; i++) anew.key(i < 4 ? Key::Down : i == 4 ? Key::Up : Key::Right);
				anew.key(Key::A); anew.key(Key::Down); anew.key(Key::A); CHECK(anew.settings().page() == Prefs::Yours && anew.settings().values.wallpaper && anew.settings().values.layout == 1);
				anew.key(Key::Down); anew.key(Key::Down); { std::ofstream f(sys.card() + "/aurora-wallpaper-low"); f << "the lower screen's"; }
				anew.key(Key::A); CHECK(!anew.settings().values.wallpaper && access((sys.card() + "/aurora-wallpaper").c_str(), F_OK) != 0 && access((sys.card() + "/aurora-wallpaper-low").c_str(), F_OK) != 0);
				CHECK(sys.setting("colour", "") == "blue");
				sys.setSetting("colour", ""); sys.setSetting("home_layout", "grid");
				// a broken file is none
				{ std::ofstream f(sys.card() + "/aurora-wallpaper"); f << "LLAWxxxx"; }
				Shell again(sys, assets, { root + "/data/roms/nds" });
				CHECK(!again.home().inLine() && aurora::ACCENT == usual);
				shot(again, "after-broken");
				unlink((sys.card() + "/aurora-wallpaper").c_str());
			}
			sh.lookAgain(); CHECK(!sh.home().inLine());
			CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@settings"; })); sh.key(Key::A);
			for (int i = 0; i < 9 && sh.settings().selected() != 3; i++) sh.key(i < 4 ? Key::Down : i == 4 ? Key::Up : Key::Right);
			sh.key(Key::A); CHECK(sh.settings().page() == Prefs::Looks);
			press(sh, Key::Up, 9); sh.key(Key::Down);
		}
		press(sh, Key::Down, 3);	// the play streak: off until it is switched on
		CHECK(!sh.settings().values.streak && sys.setting("play_streak", "").empty());
		press(sh, Key::A); CHECK(sh.settings().values.streak && sys.setting("play_streak", "") == "on");
		press(sh, Key::A); CHECK(!sh.settings().values.streak && sys.setting("play_streak", "") == "off");
		press(sh, Key::Up, 4);
		press(sh, Key::A);
		CHECK(sys.setting("aurora_look", "") == "-cozy" && aurora::lookName() == "-cozy");
		shot(sh, "settings-cozy");
		press(sh, Key::A); CHECK(aurora::lookName() == "-night"); shot(sh, "settings-night");
		press(sh, Key::A); CHECK(aurora::lookName() == "-clear"); shot(sh, "settings-clear");
		press(sh, Key::A); CHECK(aurora::lookName().empty());
		aurora::useLook("-frost"); CHECK(aurora::lookName().empty());	// (one that is no more)
		press(sh, Key::Down, 3); press(sh, Key::A); CHECK(sys.setting("sounds", "") == "quiet");	// Menu sounds
		press(sh, Key::B);

		// Wi-Fi: off, on, then join a network with a password typed on the keyboard
		press(sh, Key::Left); press(sh, Key::A);
		CHECK(sh.settings().page() == aurora::Prefs::Wireless);
		shot(sh, "settings-wifi");
		press(sh, Key::A); CHECK(!sys.wifiOn()); press(sh, Key::A); CHECK(sys.wifiOn());
		press(sh, Key::Down, 3); press(sh, Key::A); CHECK(sh.settings().info.tv);
		press(sh, Key::A); CHECK(!sh.settings().info.tv);
		// Tailscale: nothing on the card says so; with its programs there it is switched on, shows the login link,
		// and is switched off again
		press(sh, Key::Down); press(sh, Key::A); wait(sh, now);
		CHECK(sh.settings().info.vpn == "missing" && sys.setting("tailscale", "") != "on");
		put("/vpn-there", "x");
		wait(sh, now); CHECK(sh.settings().info.vpn == "off");
		press(sh, Key::A); wait(sh, now);
		CHECK(sys.setting("tailscale", "") == "on" && sh.settings().info.vpn == "login" && sh.settings().info.vpnUrl == "https://login.tailscale.com/a/abc123");
		shot(sh, "tailscale-login");
		press(sh, Key::A); wait(sh, now);
		CHECK(sys.setting("tailscale", "") == "off" && sh.settings().info.vpn == "off");
		press(sh, Key::Up, 3); press(sh, Key::A); CHECK(sh.page() == Shell::Network);
		wait(sh, now);
		CHECK(sh.wifi().networks().size() == 2 && sh.wifi().networks()[0].ssid == "Home" && sh.wifi().networks()[0].secured);
		shot(sh, "wifi");
		press(sh, Key::A); CHECK(sh.wifi().typing());
		press(sh, Key::A, 8);	// "qqqqqqqq"
		CHECK(sh.wifi().password() == "qqqqqqqq");
		shot(sh, "keyboard");
		sh.start(); CHECK(!sh.wifi().typing());
		wait(sh, now);
		CHECK(read("/data/banana/wifi.conf") == "network={\n\tssid=\"Home\"\n\tpsk=\"qqqqqqqq\"\n\tpriority=1\n}\n");
		CHECK(read("/wifi-ran").find("restart") != std::string::npos);
		press(sh, Key::Down); press(sh, Key::A); wait(sh, now);	// the open one
		CHECK(read("/data/banana/wifi.conf").find("ssid=\"Cafe\"\n\tkey_mgmt=NONE\n\tpriority=2") != std::string::npos);
		CHECK(sys.prefer("Home") && sys.savedNetworks().size() == 2 && sys.savedNetworks()[0] == "Home");
		press(sh, Key::B); CHECK(sh.page() == Shell::Settings && sh.settings().page() == Prefs::Wireless);	// (back where it was opened)

		// Updates: the file on the card, two presses to install
		press(sh, Key::B); CHECK(sh.settings().page() == Prefs::Main);
		press(sh, Key::Down); press(sh, Key::Right); press(sh, Key::A); press(sh, Key::A);
		CHECK(sh.settings().page() == aurora::Prefs::Updates && sh.settings().info.packages.size() == 1);
		press(sh, Key::A); CHECK(!sh.settings().installing());
		press(sh, Key::A); CHECK(sh.settings().installing());
		wait(sh, now);
		CHECK(sh.settings().info.install == "writing 40%");
		shot(sh, "installing");
		CHECK(sh.start() == Do::Nothing && sh.page() == Shell::Settings);	// nothing interrupts it
	}
	{
		// Bluetooth: on, the devices (paired before new), connect, search, forget with two presses
		Shell sh(sys, assets, { root + "/data/roms/nds" });
		menu::Bluetooth& bt = sh.bluetooth();
		CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@settings"; })); press(sh, Key::A);
		CHECK(sh.page() == Shell::Settings);
		press(sh, Key::Down, 2); press(sh, Key::A); press(sh, Key::Down, 2); press(sh, Key::A);
		CHECK(sh.page() == Shell::Devices && bt.devices().empty() && !sys.bluetoothOn());
		press(sh, Key::A); CHECK(sys.bluetoothOn());
		wait(sh, now); wait(sh, now);
		CHECK(bt.devices().size() == 2 && bt.devices()[0].name == "My buds" && read("/bt-ran") == "up\n");
		press(sh, Key::Down); press(sh, Key::A);
		wait(sh, now); wait(sh, now);
		CHECK(read("/bt-ran").find("connect AA:BB:CC:DD:EE:02") != std::string::npos && bt.notice() == "Done");
		shot(sh, "bluetooth");
		press(sh, Key::L); CHECK(read("/bt-ran").find("forget") == std::string::npos);
		press(sh, Key::L); wait(sh, now); wait(sh, now);
		CHECK(read("/bt-ran").find("forget AA:BB:CC:DD:EE:02") != std::string::npos);
		press(sh, Key::B); CHECK(sh.page() == Shell::Settings);
	}
	{
		// Files
		Shell sh(sys, assets, { root + "/data/roms/nds" });
		menu::Files& f = sh.files();
		press(sh, Key::Right); sh.key(Key::A);
		CHECK(sh.page() == Shell::Card && f.folder() == root + "/data");
		// banana, bios, pictures, roms: the system's folder offers nothing
		CHECK(f.chosen() == root + "/data/banana");
		press(sh, Key::Y); press(sh, Key::A); CHECK(there("/data/banana"));	// only Cancel
		press(sh, Key::Down, 2); CHECK(f.chosen() == root + "/data/pictures");
		press(sh, Key::A); CHECK(f.chosen() == root + "/data/pictures/old");
		shot(sh, "files");
		press(sh, Key::Down); CHECK(f.chosen() == root + "/data/pictures/cat.png");
		// copy cat.png into old/
		press(sh, Key::Y); press(sh, Key::Up, 9); shot(sh, "files-actions"); press(sh, Key::A);
		press(sh, Key::Up, 9); press(sh, Key::A); CHECK(f.folder() == root + "/data/pictures/old");
		press(sh, Key::Y); press(sh, Key::Up, 9);
		while (f.chosen() != "" && !there("/data/pictures/old/cat.png")) { press(sh, Key::Down, 3); press(sh, Key::A); break; }
		wait(sh, now);
		CHECK(read("/data/pictures/old/cat.png") == "cat" && there("/data/pictures/cat.png"));
		// move dog.png into old/
		press(sh, Key::B); press(sh, Key::Down, 9); CHECK(f.chosen() == root + "/data/pictures/dog.png");
		press(sh, Key::Y); press(sh, Key::Up, 9); press(sh, Key::Down); press(sh, Key::A);	// Move
		press(sh, Key::Up, 9); press(sh, Key::A);
		press(sh, Key::Y); press(sh, Key::Up, 9); press(sh, Key::Down, 3); press(sh, Key::A);
		wait(sh, now);
		CHECK(read("/data/pictures/old/dog.png") == "dog" && !there("/data/pictures/dog.png"));
		// delete takes two presses
		press(sh, Key::Up, 9);
		const std::string victim = f.chosen().substr(root.size());
		press(sh, Key::Y); press(sh, Key::Up, 9); press(sh, Key::Down, 2); press(sh, Key::A);
		CHECK(there(victim));
		press(sh, Key::A); wait(sh, now);
		CHECK(!there(victim));
		// B goes up, and out at the top
		press(sh, Key::B); CHECK(f.folder() == root + "/data/pictures");
		press(sh, Key::B, 2); CHECK(sh.page() == Shell::Home);
		CHECK(there("/data/bios/keep.bin"));
	}
	{
		// Mail, with a stand-in for aurora-mail: no tile without the helper; with it the login (the password given on
		// the helper's input, never as an argument), the inbox, a mail with a picture, a reply, logging out
		{ Shell none(sys, assets, { root + "/data/roms/nds" }); for (auto& i : none.home().items()) CHECK(i.key != "@mail"); }
		put("/usr/bin/aurora-mail", "#!/bin/sh\nr=" + root + "\necho \"$*\" >> $r/mail-args\ncase $1 in\n"
			"status) echo account=$(cat $r/mail-account 2>/dev/null);;\n"
			"login) read -r a; read -r p; [ \"$p\" = pw1 ] || { echo 'error: The address or the app password was not accepted'; exit 1; }; echo \"$a\" > $r/mail-account; echo ok;;\n"
			"logout) rm -f $r/mail-account; echo ok;;\n"
			"list) printf '7\\t0\\t25 Dec 10:00\\tOma\\tFrohe Weihnachten\\n5\\t1\\t24 Dec 18:30\\tshop@example.org\\tAngebot\\n';;\n"
			"read) mkdir -p $3; cp " + assets + "/bottom.jpg $3/2.jpg; printf 'from: Oma <oma@example.com>\\nto: me@example.com\\nsubject: Frohe Weihnachten\\ndate: Fri, 25 Dec 2026 10:00:00 +0100\\nreply-to: \\nid: <one@example.com>\\nfile: 2\\timage/jpeg\\t100\\tbaum.jpg\\t'$3'/2.jpg\\n\\nLiebe Gruesse von Oma.\\nBis bald!\\n' > $3/mail.txt;;\n"
			"send) cat > $r/mail-sent; echo ok;;\nesac\n", true);
		Shell sh(sys, assets, { root + "/data/roms/nds" });
		double now = 500;
		const aurora::Item* tile = nullptr;
		for (auto& i : sh.home().items()) if (i.key == "@mail") tile = &i;
		CHECK(tile && access((assets + "/home/mail.png").c_str(), R_OK) == 0);
		// to the tile and into it
		int where = 0;
		for (size_t i = 0; i < sh.home().items().size(); i++) if (sh.home().items()[i].key == "@mail") where = (int)i;
		press(sh, Key::Left, 20); press(sh, Key::Up, 5);
		press(sh, Key::Right, where / sh.home().rows()); press(sh, Key::Down, where % sh.home().rows());
		press(sh, Key::A);
		CHECK(sh.page() == Shell::Post);
		menu::Mail& m = sh.mail();
		wait(sh, now);
		CHECK(m.view() == menu::Mail::Setup);
		shot(sh, "mail-login");
		// typing, by touch: the key in a row (rows of 10, 10, 9 and 10 keys, 58 wide and 62 apart)
		auto type = [&](int row, int col)
		{
			const int n = row == 2 ? 9 : 10;
			const float x = (640 - (n * 62 - 4)) / 2 + col * 62 + 29, y = 130 + row * 62 + 27;
			sh.touchDown(x, y, now); sh.touchUp(x, y, now);
		};
		type(2, 0); type(3, 9); type(2, 0);	// a@a
		CHECK(m.typed(0) == "a@a");
		press(sh, Key::R);	// the password's field
		type(1, 9); type(1, 1); type(0, 1);	// pw2: a wrong one first
		CHECK(m.typed(1) == "pw2");
		sh.start(); wait(sh, now);
		CHECK(m.view() == menu::Mail::Setup && m.notice() == "The address or the app password was not accepted" && m.typed(1).empty());
		type(1, 9); type(1, 1); type(0, 0);	// pw1
		sh.start(); wait(sh, now);
		CHECK(m.view() == menu::Mail::Inbox && m.rows().size() == 2 && !m.rows()[0].seen && m.rows()[1].seen);
		CHECK(read("/mail-args").find("pw") == std::string::npos);	// the password was never an argument
		shot(sh, "mail-inbox");
		// a mail: its text, its picture, and back
		press(sh, Key::A); wait(sh, now);
		CHECK(m.view() == menu::Mail::Reading && m.body() == "Liebe Gruesse von Oma.\nBis bald!" && m.pictures() == 1 && m.rows()[0].seen);
		shot(sh, "mail-reading");
		press(sh, Key::Y); CHECK(m.view() == menu::Mail::Picture);
		shot(sh, "mail-picture");
		press(sh, Key::B); CHECK(m.view() == menu::Mail::Reading);
		// a reply: to the sender, "Re:", the text typed, sent with what it answers
		press(sh, Key::X);
		CHECK(m.view() == menu::Mail::Writing && m.typed(0) == "oma@example.com" && m.typed(1) == "Re: Frohe Weihnachten");
		type(2, 7); type(1, 7);	// "ki"
		shot(sh, "mail-writing");
		sh.start(); wait(sh, now);
		CHECK(m.notice() == "Sent" && m.view() == menu::Mail::Reading);
		CHECK(read("/mail-sent") == "to: oma@example.com\nsubject: Re: Frohe Weihnachten\nreply: <one@example.com>\n\nki\n");
		// back out: the mail's files are gone from memory's folder
		press(sh, Key::B); CHECK(m.view() == menu::Mail::Inbox && !there("/run/banana/mail/mail.txt"));
		// logging out takes L twice
		press(sh, Key::L); CHECK(there("/mail-account"));
		press(sh, Key::L); wait(sh, now);
		CHECK(m.view() == menu::Mail::Setup && !there("/mail-account"));
		press(sh, Key::B); CHECK(sh.page() == Shell::Home);
	}
	// Starfolks: made with buttons and with a finger, saved to our folder and to where the 3DS core looks for them
	{
		put("/data/aurora-play/launch", "");
		Shell sh(sys, assets, { root + "/data/roms/nds" });
		menu::Buddies& b = sh.buddies();
		b.atOnce = 1000;	// (pictures of whole pages)
		b.seed(20261228);
		auto tap = [&](float x, float y) { sh.touchDown(x, y, 0); sh.touchUp(x, y, .1); };
		int where = -1;
		for (size_t i = 0; i < sh.home().items().size(); i++) if (sh.home().items()[i].key == "@buddies") where = (int)i;
		CHECK(where >= 0 && !sh.home().items()[where].icon.empty());
		press(sh, Key::Left, 20); press(sh, Key::Up, 5);
		press(sh, Key::Right, where / sh.home().rows()); press(sh, Key::Down, where % sh.home().rows());
		sh.key(Key::A);
		CHECK(sh.page() == Shell::People && b.all().empty() && b.gamesFile().find("/data/aurora-play/save/Azahar/nand/") != std::string::npos);
		sh.tick(1); shot(sh, "buddies-empty");
		// a new one: every tab drawn, a part chosen, turned bigger, taken back
		press(sh, Key::A);
		CHECK(b.view() == menu::Buddies::Edit && b.making().name.empty());
		press(sh, Key::Right);
		sh.tick(2); shot(sh, "buddies-face");
		for (const char* n : { "hair", "eyes", "brows", "nose", "mouth", "beard", "glasses", "hat", "mole", "body", "about" }) { press(sh, Key::R); sh.tick(3); shot(sh, std::string("buddies-") + n); }
		press(sh, Key::R);
		CHECK(b.tabNow() == 0);
		press(sh, Key::R, 2);
		const buddies::Buddy was = b.making();
		tap(425 + 53, 70);	// the second eye colour, then "Bigger"
		const int size = b.making().eyeSize;
		CHECK(b.making().eyeColor == 1);
		tap(530, 176 + 2 * 49.5f + 10);
		CHECK(b.making().eyeSize == size + 1 || size == 7);
		press(sh, Key::Y, 2);
		CHECK(b.making().eyeColor == was.eyeColor && b.making().eyeSize == was.eyeSize);
		// every button of every tab, every cell: nothing out of range, whatever is pressed
		buddies::Dice d(7);
		for (int i = 0; i < 6000; i++)
		{
			if (d(3)) tap((float)d(640), (float)d(425)); else sh.key((Key[]){ Key::Up, Key::Down, Key::Left, Key::Right, Key::A, Key::L, Key::R, Key::X, Key::Y }[d(9)]);
			if (b.view() == menu::Buddies::Typing) { sh.key(Key::B); while (b.view() == menu::Buddies::Typing) sh.key(Key::B); }
			buddies::Buddy in = b.making(), kept = in;
			buddies::limit(in);
			in.name = kept.name;
			uint8_t x[0x5c], y[0x5c];
			buddies::pack(in, 0, x); buddies::pack(kept, 0, y);
			CHECK(b.view() == menu::Buddies::Edit && !std::memcmp(x, y, sizeof x));
			if (fails) break;
		}
		// saving asks for the name first (and all that pressing may have left the heart off)
		const bool liked = b.making().favourite;
		sh.start();
		CHECK(b.view() == menu::Buddies::Typing || !b.making().name.empty());
		auto type = [&](int row, int col, int n) { tap(12 + (col + .5f) * 616 / n, 116 + row * 70 + 20); };
		if (b.view() == menu::Buddies::Typing)
		{
			type(1, 9, 11); type(1, 2, 11); type(1, 4, 11);	// "Pet"
			sh.tick(4); shot(sh, "buddies-name");
			type(4, 3, 4);
		}
		CHECK(b.view() == menu::Buddies::List && b.all().size() == 1 && b.all()[0].name == "Pet" && b.all()[0].favourite == liked && b.notice() == "Saved");
		const std::string mine = read("/data/banana/buddies/CFL_DB.dat"), user = "/data/aurora-play/save/Azahar/nand/data/00000000000000000000000000000000/extdata/00048000/F000000B/user/";
		CHECK(mine.size() == 310560 && read(user + "CFL_DB.dat") == mine && read(user + "gamecoin.dat").size() == 20 && there(user + "../boss") && there(user + "../metadata"));
		CHECK(!there(user + "CFL_DB.dat.before-buddies"));	// (there was none)
		const std::string title = "/data/aurora-play/save/Azahar/nand/00000000000000000000000000000000/title/0004009b/00010202/content/00000000.app";
		for (int i = 0; i < 600 && !there(title); i++) usleep(100000);	// (made beside the app)
		CHECK(read(title).substr(0x100, 4) == "NCCH" && read(title).size() > 500000);
		{
			put(title, "from a 3DS");
			menu::Buddies other(sys, "");
			other.open();
		}
		CHECK(read(title) == "from a 3DS");
		// more of them, copied; one deleted, only at the second press; the main one changed
		for (int i = 0; i < 7; i++)
		{
			press(sh, Key::X); if (i) press(sh, Key::X, i);
			sh.start(); type(2, i, 11); type(1, 7, 11); type(4, 3, 4);
			CHECK(b.view() == menu::Buddies::List && (int)b.all().size() == i + 2);
		}
		press(sh, Key::R); CHECK(b.all().size() == 9 && b.all()[8].name == b.all()[7].name && b.all()[8].id != b.all()[7].id);
		sh.tick(5); shot(sh, "buddies-list");
		press(sh, Key::L); CHECK(b.all().size() == 9);
		press(sh, Key::L); CHECK(b.all().size() == 8);
		const std::string first = b.all()[7].name;
		press(sh, Key::Y); CHECK(b.all()[0].name == first && b.all().size() == 8);
		sh.tick(6); shot(sh, "buddies-main");
		// a page of new faces comes in one by one, and ends up as if painted at once
		{
			const aurora::Status s;
			b.atOnce = 1; press(sh, Key::A);
			sh.draw(top, bottom, s); const auto one = bottom.px;
			sh.draw(top, bottom, s); const auto two = bottom.px;
			for (int i = 0; i < 12; i++) sh.draw(top, bottom, s);
			const auto all = bottom.px;
			sh.draw(top, bottom, s); CHECK(one != two && two != all && bottom.px == all);
			b.atOnce = 1000; b.stale(); sh.draw(top, bottom, s); CHECK(bottom.px == all);
			press(sh, Key::B); CHECK(b.view() == menu::Buddies::List);
		}
		// a hat and an outfit: kept in a file of their own, seen on the home screen's people too, and a copy has them as well
		{
			press(sh, Key::A); press(sh, Key::R, 8);	// (to the hats)
			CHECK(b.view() == menu::Buddies::Edit && b.tabNow() == 8);
			press(sh, Key::Down);
			sh.tick(9); shot(sh, "buddies-hats");
			const int hat = b.making().hat;
			CHECK(hat > 0);
			tap(425 + 53, 70);
			CHECK(b.making().hatColor == 1);
			tap(380, 400); tap(60, 115);	// (the third page begins with Foil's cap, and that is black to begin with)
			if (b.making().hat != buddies::FOIL_CAP) { tap(380, 400); tap(60, 115); }
			CHECK(b.making().hat == buddies::FOIL_CAP && b.making().hatColor == buddies::BLACK);
			tap(425 + 53, 70);
			CHECK(b.making().hatColor == 1);
			press(sh, Key::Y); CHECK(b.making().hatColor == buddies::BLACK);
			sh.tick(9.5);
			shot(sh, "buddies-foil");
			press(sh, Key::R, 2); tap(380, 400); tap(360, 115);
			CHECK(b.making().outfit == 3);
			sh.tick(9.8); shot(sh, "buddies-outfits");
			sh.start();
			const buddies::Buddy& one = b.all()[0];
			CHECK(b.view() == menu::Buddies::List && one.hat == buddies::FOIL_CAP && one.hatColor == buddies::BLACK && one.outfit == 3);
			CHECK(sys.hats()[buddies::rareKey(one)] == "24 11 3");
			press(sh, Key::R);
			CHECK(b.all().size() == 9 && b.all()[1].hat == b.all()[0].hat && b.all()[1].outfit == b.all()[0].outfit && b.all()[1].id != b.all()[0].id);
			press(sh, Key::L, 2);
			CHECK(b.all().size() == 8 && sys.hats().size() == 8);
			menu::Buddies again(sys, "");
			again.open();
			CHECK(again.all()[0].hat == b.all()[0].hat);
		}
		// leaving a changed one asks; X leaves it as it was
		press(sh, Key::A); press(sh, Key::X); press(sh, Key::B);
		CHECK(b.view() == menu::Buddies::Leaving);
		sh.tick(7); shot(sh, "buddies-leaving");
		press(sh, Key::X); CHECK(b.view() == menu::Buddies::List && b.all()[0].name == first);
		press(sh, Key::B); CHECK(sh.page() == Shell::Home);
		shot(sh, "buddies-home");
		// a card with 3DS saves from before Starlight had its own player: those are used, the oldest place first (as run-3ds does)
		{
			const std::string was = root;
			root = was + "/older";
			mkdir(root.c_str(), 0755);
			put("/data/peel/save/a", ""); put("/data/aurora-play/save/a", "");
			menu::System older(root);
			menu::Buddies c(older, "");
			CHECK(c.gamesFile().find("/data/peel/save/Azahar/nand/") != std::string::npos);
			put("/data/3ds-dev/save/a", "");
			CHECK(c.gamesFile().find("/data/3ds-dev/save/Azahar/nand/") != std::string::npos);
			root = was;
		}
		// a games' file that isn't one is kept beside ours, and ours come back
		put(user + "CFL_DB.dat", "broken");
		b.open();
		CHECK(b.all().size() == 8 && read(user + "CFL_DB.dat.unreadable") == "broken" && read(user + "CFL_DB.dat").size() == 310560);
		// one a game made is there too, and what was before us is kept
		std::vector<uint8_t> db = buddies::emptyDb();
		buddies::Buddy g; g.name = "Game"; g.id = 0x90000001;
		std::vector<buddies::Buddy> one = { g };
		buddies::writeDb(db, one);
		put(user + "CFL_DB.dat", std::string(db.begin(), db.end()));
		b.open();
		CHECK(b.all().size() == 1 && b.all()[0].name == "Game");
	}
	// an app's own song, whatever the home screen plays, unless music is off; under the power card it goes on
	{
		const std::string was = root;
		root = was + "/songs";
		mkdir(root.c_str(), 0755);
		put("/data/roms/nds/Apple.nds", "x"); put("/data/banana/x", "");
		put("/usr/bin/aurora-mail", "#!/bin/sh\n"); chmod((root + "/usr/bin/aurora-mail").c_str(), 0755);	// (no tile without it)
		put("/usr/bin/aurora-near", "#!/bin/sh\n", true);
		menu::System own(root);
		std::set<std::string> songs;
		for (const char* app : { "@settings", "@files", "@mail", "@buddies", "@consoles", "@badges", "@media", "@friends", "@plaza" })
		{
			Shell sh(own, assets, { root + "/data/roms/nds" });
			CHECK(menu::songFor(sh, "weekend", "", 0) == "weekend");
			CHECK(find(sh, [&](const aurora::Item& i) { return i.key == app; }));
			sh.key(Key::A);
			const std::string song = menu::songFor(sh, "weekend", "", 0);
			CHECK(sh.page() != Shell::Home && song != "weekend" && access((assets + "/music/" + song + ".wav").c_str(), R_OK) == 0);
			CHECK(menu::songFor(sh, "off", "", 0).empty());
			sh.start();
			if (sh.page() == Shell::Power) CHECK(menu::songFor(sh, "auto", "", 0) == song);
			songs.insert(song);
		}
		CHECK(songs.size() == 9);
		root = was;
	}
	theGate(assets);
	// Friends, with a stand-in for aurora-near: what the page asks of it, and what it makes of the answers
	{
		const std::string was = root;
		root = was + "/friends";
		mkdir(root.c_str(), 0755);
		put("/data/roms/nds/Apple.nds", "x"); put("/data/banana/x", "");
		menu::System own(root);
		{ Shell none(own, assets, { root + "/data/roms/nds" }); for (auto& i : none.home().items()) CHECK(i.key != "@friends"); }
		put("/usr/bin/aurora-near", "#!/bin/sh\n", true);
		put("/run/banana/near/x", "");
		const std::string door = root + "/run/banana/near/do";
		unlink(door.c_str());
		sockaddr_un a = {};
		a.sun_family = AF_UNIX;
		CHECK(door.size() < sizeof a.sun_path);
		strncpy(a.sun_path, door.c_str(), sizeof a.sun_path - 1);
		const int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
		CHECK(bind(fd, (sockaddr*)&a, sizeof a) == 0);
		fcntl(fd, F_SETFL, O_NONBLOCK);
		// the last thing asked (and nothing before it matters)
		auto asked = [&] { std::string last; char b[2000]; for (ssize_t n; (n = recv(fd, b, sizeof b, 0)) >= 0;) last.assign(b, (size_t)n); return last; };
		auto faceOf = [](int k) {
			buddies::Buddy b;
			b.id = 1; b.name = "x"; b.hair = k * 7 % 60; b.shirt = k % 12; b.eye = k * 5 % 40; b.mouth = k * 3 % 24;
			uint8_t raw[buddies::RECORD];
			buddies::pack(b, 0, raw);
			std::string s((const char*)raw, sizeof raw);
			s += (char)(k % 5); s += (char)k; s += (char)k;
			return near::hex(s);
		};
		const std::string ben = "0011223344556677", mia = "8899aabbccddeeff", folder = "/data/banana/aurora-friends/" + ben;
		const std::string two = "friend\t" + mia + "\tMia\t" + faceOf(3) + "\t0\t0\t-\nfriend\t" + ben + "\tBen\t" + faceOf(1) + "\t1\t";
		auto state = [&](const std::string& s) { put("/run/banana/near/state", s); };
		state("on\t1\nsaid\t0\t\n" + two + "0\ta.0\n");
		Shell sh(own, assets, { root + "/data/roms/nds" });
		double now = 900;
		CHECK(asked().rfind("me Player\t", 0) == 0);	// nobody made yet: a name and a face all the same, and nothing else
		auto later = [&] { now += .5; sh.tick(now); };
		later();
		menu::Talk& t = sh.talk();
		CHECK(t.friends().size() == 2 && t.friends()[0].name == "Ben" && t.friends()[0].here && !t.friends()[1].here && t.bell().empty());
		{
			// your own: how it looks goes to friends, and nothing about who made it, where and when
			buddies::Buddy b;
			b.id = 77; b.name = "Pia"; b.author = "Somebody"; b.month = 5; b.day = 6; b.hair = 50; b.hat = 3; b.hatColor = 2; b.outfit = 4; b.mac[0] = 9; b.system[2] = 8;
			t.me({ b });
			const std::string o = asked();
			std::string raw;
			CHECK(o.rfind("me Pia\t", 0) == 0 && near::unhex(o.substr(std::min<size_t>(o.size(), 7)), raw) && raw.size() == near::FACE);
			raw.resize(near::FACE);
			buddies::Buddy got;
			CHECK(buddies::unpack((const uint8_t*)raw.data(), got) && got.hair == 50 && got.id == 1 && got.author.empty() && !got.month && !got.day && !got.mac[0] && !got.system[2]);
			CHECK(raw[buddies::RECORD] == 3 && raw[buddies::RECORD + 1] == 2 && raw[buddies::RECORD + 2] == 4);
		}
		// somebody writes while the home screen is on: said there, with a sound, once
		near::Note n; n.when = 5; n.id = "00000000000000aa"; n.text = "Hello! Are you coming to the ice rink later? Bring your console, the one with the see-through lid";
		std::string lines = near::line(n);
		n.mine = n.there = true; n.id = "00000000000000ab"; n.text = "Yes!"; lines += near::line(n);
		near::Drawing d;
		for (int y = 0; y < near::HIGH; y++) for (int x = 0; x < near::WIDE; x++) if (std::abs(std::hypot(x - 160, y - 90) - 60) < 4) d.px[(size_t)y * near::WIDE + (size_t)x] = 5;
		n.mine = false; n.drawn = true; n.id = "00000000000000ac"; n.text.clear(); lines += near::line(n);
		n.mine = true; n.drawn = n.there = false; n.id = "00000000000000ad"; n.text = "Not there yet"; lines += near::line(n);
		put(folder + "/notes", lines);
		{ std::ofstream f(root + folder + "/00000000000000ac.draw", std::ios::binary); f << near::pack(d); }
		state("on\t1\nsaid\t0\t\n" + two + "2\tc.1\n");
		later();
		CHECK(t.waiting() == 2 && t.bell() == "note" && t.bell().empty() && sh.page() == Shell::Home);
		shot(sh, "friends-home");
		// the Plaza: both friends take a walk there, with one of ours while there are so few
		{
			using menu::Plaza;
			CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@plaza"; }));
			shot(sh, "plaza-tile");
			sh.key(Key::A);
			Plaza& p = sh.plaza();
			const auto& w = p.walkers();
			CHECK(sh.page() == Shell::Square && menu::songFor(sh, "home", "", 0) == "plaza" && w.size() == 3 && w[0].from == Plaza::From::Friend && w[0].who.name == "Ben");
			CHECK(w[0].here && !w[1].here && w[2].from == Plaza::From::Starlight);
			auto pass = [&](double s) { for (int i = 0; i < s * 25; i++) CHECK(sh.tick(now += .04)); };
			pass(4);
			CHECK(w[0].with == -3 && std::fabs(w[0].x - 320) < 3 && w[0].speed == 0);	// (the first comes to the front and waves)
			shot(sh, "plaza-hello");
			// for minutes: nobody leaves the square or jumps, all of them go somewhere, and now and then two wave at each other
			double far[3] = {}; int waved = 0; bool good = true, met = false;
			for (int i = 0; i < 25 * 240; i++)
			{
				const std::vector<Plaza::Walker> was = w;
				sh.tick(now += .04);
				for (size_t k = 0; k < 3; k++)
				{
					const double step = std::hypot(w[k].x - was[k].x, w[k].y - was[k].y);
					far[k] += step;
					good &= step < 7 && w[k].x > 60 && w[k].x < 580 && w[k].y > 340 && w[k].y < 435;
					if (w[k].with >= 0 && was[k].with < 0) { waved++; good &= w[(size_t)w[k].with].with == (int)k; }
				}
				// (the picture's pause comes after all three are measured, or the third one's walk in it counts as one step)
				if (waved && !met) { met = true; pass(.9); shot(sh, "plaza-meet"); }
			}
			CHECK(good && waved >= 2 && far[0] > 900 && far[1] > 900 && far[2] > 900);
			shot(sh, "plaza-walk");
			for (const char* look : { "-night", "-cozy", "-clear" }) { aurora::useLook(look); p.stale(); shot(sh, std::string("plaza") + look); }
			aurora::useLook(""); p.stale();
			// touched: a card, and the dance button
			sh.touchDown(320, 90, now); sh.touchUp(320, 90, now); CHECK(p.selected() == 1);
			sh.touchDown(320, 420, now); sh.touchUp(320, 420, now); CHECK(p.dancing());
			pass(5); shot(sh, "plaza-dance");
			sh.key(Key::Y); CHECK(!p.dancing());
			// no piece of the visitors' picture yet: X does nothing, and there are three buttons, the last one for the game
			sh.key(Key::X); CHECK(sh.page() == Shell::Square);
			sh.key(Key::B); CHECK(sh.page() == Shell::Home);
			sh.key(Key::A); sh.touchDown(540, 420, now); sh.touchUp(540, 420, now); CHECK(sh.page() == Shell::Games && sh.pace() == 40); shot(sh, "plaza-games"); sh.key(Key::A); CHECK(sh.page() == Shell::Lighting && sh.pace() == 40 && menu::songFor(sh, "home", "", 0) == "moonrise");
			sh.key(Key::B); CHECK(sh.page() == Shell::Games);
			sh.touchDown(460, 130, now); sh.touchUp(460, 130, now); CHECK(sh.page() == Shell::Games); sh.touchDown(460, 130, now); sh.touchUp(460, 130, now); CHECK(sh.page() == Shell::Growing && sh.pace() == 40 && menu::songFor(sh, "home", "", 0) == "bubbles");
			sh.key(Key::B); CHECK(sh.page() == Shell::Games); sh.key(Key::Right); sh.key(Key::A); CHECK(sh.page() == Shell::Rolling && sh.pace() == 40 && menu::songFor(sh, "home", "", 0) == "weekend"); sh.key(Key::B); CHECK(sh.page() == Shell::Games); sh.key(Key::Right); sh.key(Key::A); CHECK(sh.page() == Shell::Fighting && sh.pace() == 40 && menu::songFor(sh, "home", "", 0) == "knights"); sh.key(Key::B); CHECK(sh.page() == Shell::Games); sh.key(Key::Up); sh.key(Key::A); CHECK(sh.page() == Shell::Growing); sh.key(Key::B); sh.key(Key::B); CHECK(sh.page() == Shell::Square); sh.key(Key::B);
			// with some of it there is another button, by X and by touch
			const std::string kept = own.card() + "/aurora-pieces.txt", wall = own.card() + "/aurora-wallpaper", low = wall + "-low";
			auto pieces = [&](const char* line) { std::ofstream f(kept); f << line; };
			pieces("pieces 2665 1\n");
			sh.key(Key::A); pass(.2); shot(sh, "plaza-picture");
			// (the power card over the Plaza goes away again too)
			const uint32_t under = bottom.px[620 * 1024 + 300];
			sh.start(); shot(sh, "plaza-power"); sh.key(Key::B); shot(sh, "plaza-after-power");
			CHECK(sh.page() == Shell::Square && bottom.px[620 * 1024 + 300] == under && bottom.px[200 * 1024 + 512] != aurora::PICK);
			{
				const std::vector<uint32_t> now_ = bottom.px;
				p.stale(); shot(sh, "plaza-after-power");
				CHECK(bottom.px == now_);
			}
			sh.touchDown(240, 420, now); sh.touchUp(240, 420, now); CHECK(p.dancing());
			sh.touchDown(540, 420, now); sh.touchUp(540, 420, now);
			CHECK(sh.page() == Shell::Pieces && sh.pace() == 500 && menu::songFor(sh, "home", "", 0) == "plaza" && sh.tick(now += .1) && !sh.tick(now += .1));
			shot(sh, "picture-some");
			sh.key(Key::Y); sh.tick(now += .1); CHECK(access(wall.c_str(), F_OK) != 0);
			// the power card lies over the lower half, which is there again after it
			const uint32_t was = bottom.px[100 * 1024 + 300];
			sh.start(); shot(sh, "picture-power"); CHECK(sh.page() == Shell::Power && bottom.px[100 * 1024 + 300] != was);
			sh.key(Key::B); shot(sh, "picture-again"); CHECK(sh.page() == Shell::Pieces && bottom.px[100 * 1024 + 300] == was);
			sh.key(Key::Right); CHECK(sh.gallery().picture() == 1 && sh.page() == Shell::Pieces); sh.tick(now += .1); shot(sh, "picture-next"); sh.key(Key::Left);
			sh.key(Key::B); CHECK(sh.page() == Shell::Square);
			// whole: Y makes it the wallpaper, a half on each screen, and it is there after a new start
			pieces("pieces ffff 0\n");
			sh.key(Key::X); CHECK(sh.page() == Shell::Pieces);
			// (first with a card that takes no new file: the page says so, and nothing is half kept)
			mkdir((wall + ".new").c_str(), 0755);
			sh.key(Key::Y); sh.tick(now += .1); shot(sh, "picture-full");
			CHECK(access(wall.c_str(), F_OK) != 0 && access(low.c_str(), F_OK) != 0 && access((low + ".next").c_str(), F_OK) != 0);
			rmdir((wall + ".new").c_str());
			sh.key(Key::Y); CHECK(sh.tick(now += .1)); shot(sh, "picture-kept");
			CHECK(!access(wall.c_str(), F_OK) && !access(low.c_str(), F_OK) && access((low + ".next").c_str(), F_OK) != 0);
			sh.key(Key::B); sh.key(Key::B); CHECK(sh.page() == Shell::Home);
			shot(sh, "picture-home");
			const std::vector<uint32_t> up = top.px, down = bottom.px;
			{
				Shell anew(own, assets, { root + "/data/roms/nds" });
				CHECK(find(anew, [](const aurora::Item& i) { return i.key == "@plaza"; }));
				shot(anew, "picture-start");
				CHECK(top.px == up && bottom.px == down);
			}
			for (const std::string& f : { kept, wall, low }) unlink(f.c_str());
		}
		{
			// many of yours: the main one is always there, never more than six; a first dance here is their one chance
			menu::Plaza p(own, assets);
			std::vector<buddies::Buddy> many;
			buddies::Dice d(7);
			for (int i = 0; i < 9; i++) { buddies::Buddy b; buddies::randomFace(b, d); b.id = 900 + (uint32_t)i; b.name = std::string("No ") + (char)('1' + i); b.shirt = i; b.height = 20 + i * 11; many.push_back(b); }
			p.open(many, t.friends());
			CHECK(p.walkers().size() == 6 && p.walkers()[0].who.name == "No 1" && p.walkers()[4].from == menu::Plaza::From::Friend);
			p.luck = 100;
			double at = 50;
			p.tick(at); p.key(Key::Y);
			for (int i = 0; i < 25 * 6; i++) p.tick(at += .04);
			aurora::Status s; s.date = "Wed 23 Dec"; s.clock = "18:30"; s.battery = 80;
			for (int i = 0; i < 9; i++) p.draw(top, bottom, s);
			save("plaza-many");
			const auto kept = own.rares();
			for (int i = 0; i < 4; i++) CHECK(buddies::rareOf(p.walkers()[(size_t)i].move) >= 0 && kept.at(buddies::rareKey(p.walkers()[(size_t)i].who)) == p.walkers()[(size_t)i].move);
			const std::string mine = p.walkers()[0].move;
			p.open(many, {}); CHECK(p.walkers().size() == 6 && p.walkers()[0].move == mine);
			p.open({}, {}); CHECK(p.walkers().size() == 3);
		}
		press(sh, Key::Left, 20); press(sh, Key::Up, 2);
		CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@friends"; }));
		sh.key(Key::A);
		CHECK(sh.page() == Shell::Chats && t.view() == menu::Talk::List && menu::songFor(sh, "home", "", 0) == "friends");
		for (const char* look : { "", "-night" }) { aurora::useLook(look); shot(sh, std::string("friends-list") + look); }
		aurora::useLook("");
		// (each with their own face)
		shot(sh, "friends-list");
		int unlike = 0;
		for (int y = 0; y < 58; y++) for (int x = 0; x < 58; x++) if (bottom.px[(size_t)(96 + y) * 640 + 26 + (size_t)x] != bottom.px[(size_t)(174 + y) * 640 + 26 + (size_t)x]) unlike++;
		CHECK(unlike > 900);
		asked();
		sh.key(Key::A);	// (the one who wrote is chosen)
		CHECK(t.view() == menu::Talk::Chat && t.chat().size() == 4 && t.chat()[2].drawn && asked() == "read " + ben);
		shot(sh, "friends-chat");
		press(sh, Key::Up, 9); shot(sh, "friends-chat-older"); press(sh, Key::Down, 9);
		// written with the keys, touched and pressed
		sh.key(Key::A);
		CHECK(t.view() == menu::Talk::Writing && t.busy());
		auto type = [&](int row, int col) {
			const int k = row == 4 ? 6 : row == 2 ? 9 : 10, w = row == 4 ? 100 : 58;
			const float x = (640 - (k * (w + 4) - 4)) / 2 + col * (w + 4) + 20, y = 130 + row * 62 + 20;
			sh.touchDown(x, y, now); sh.touchUp(x, y, now);
		};
		type(2, 5); type(1, 7); type(4, 2); type(1, 6); type(4, 4); type(3, 9);	// H i space u (gone again) ?
		CHECK(t.typed() == "Hi ?");
		shot(sh, "friends-write");
		sh.start();
		CHECK(asked() == "text " + ben + "\nHi ?" && t.view() == menu::Talk::Chat && t.typed().empty() && t.bell() == "sent");
		// no more than a message can be
		sh.key(Key::A);
		for (int i = 0; i < 450; i++) type(3, 1);
		CHECK(t.typed().size() == near::TEXT);
		for (int i = 0; i < 450; i++) type(4, 4);
		CHECK(t.typed().empty());
		sh.start(); CHECK(t.view() == menu::Talk::Writing && asked().empty());	// nothing to send
		sh.key(Key::B); CHECK(t.view() == menu::Talk::Chat);
		// drawn with the finger: a line without gaps, also when the finger is fast
		sh.key(Key::X);
		CHECK(t.view() == menu::Talk::Drawing);
		sh.touchDown(100, 100, now); sh.touchMove(500, 300, now); sh.touchUp(500, 300, now);
		for (int i = 0; i <= 40; i++) CHECK(t.paper().px[(size_t)((100 + i * 5) / 2) * near::WIDE + (size_t)((100 + i * 10) / 2)] == 1);
		sh.touchDown(110, 392, now); sh.touchUp(110, 392, now);	// the third colour
		sh.touchDown(400, 392, now); sh.touchUp(400, 392, now);	// the thick pen
		sh.touchDown(300, 60, now); sh.touchMove(320, 340, now); sh.touchUp(320, 420, now);
		CHECK(t.paper().px[(size_t)30 * near::WIDE + 150] == 2 && t.paper().px[(size_t)30 * near::WIDE + 154] == 2);
		shot(sh, "friends-draw");
		sh.key(Key::X); CHECK(t.paper().px[(size_t)30 * near::WIDE + 150] == 0 && t.paper().px[(size_t)50 * near::WIDE + 50] == 1);	// undone, the line before stays
		const near::Drawing drawn = t.paper();
		sh.key(Key::A);
		{
			const std::string o = asked(), at = "draw " + ben + " ";
			CHECK(o.rfind(at, 0) == 0);
			std::ifstream f(o.substr(std::min(o.size(), at.size())), std::ios::binary);
			near::Drawing got;
			CHECK(near::unpack(std::string(std::istreambuf_iterator<char>(f), {}), got) && got.px == drawn.px && t.paper().empty() && t.view() == menu::Talk::Chat);
		}
		sh.key(Key::B); CHECK(t.view() == menu::Talk::List);
		// removing takes two presses, with nothing in between
		asked();
		sh.key(Key::L); CHECK(asked().empty()); sh.key(Key::Down); sh.key(Key::Up); sh.key(Key::L); CHECK(asked().empty());
		sh.key(Key::L); CHECK(asked() == "remove " + ben);
		// far away: said what happens before anything is turned on; by itself once, and then from the first page
		{
			const std::string far = "on\t1\nfar\t0\nsaid\t0\t\n" + two + "0\tc.1\n", on = "on\t1\nfar\t1\nsaid\t0\t\n" + two + "0\tc.1\n";
			CHECK(t.faraway() == -1);
			sh.key(Key::Right); CHECK(t.view() == menu::Talk::List);	// (no mailbox: no such page)
			state(far); later(); shot(sh, "friends-far-line");
			auto write = [&](int friendRow) { press(sh, Key::Up, 5); press(sh, Key::Down, friendRow); sh.key(Key::A); sh.key(Key::A); type(2, 5); sh.start(); };
			write(1); CHECK(t.view() == menu::Talk::Chat && t.notice().empty());	// Ben is here: nothing to ask
			sh.key(Key::B); write(2);
			CHECK(t.view() == menu::Talk::Far && asked() == "text " + mia + "\nH");
			for (const char* look : { "", "-night" }) { aurora::useLook(look); shot(sh, std::string("friends-far") + look); }
			aurora::useLook("");
			sh.key(Key::B); CHECK(t.view() == menu::Talk::Chat && asked().empty());
			sh.key(Key::A); type(2, 5); sh.start(); CHECK(t.view() == menu::Talk::Chat && t.notice().find("the same Wi-Fi") != std::string::npos);
			sh.key(Key::B); asked();
			sh.touchDown(320, 440, now); sh.touchUp(320, 440, now); CHECK(t.view() == menu::Talk::Far && asked().empty());
			sh.touchDown(320, 180, now); sh.touchUp(320, 180, now); CHECK(t.view() == menu::Talk::List && asked() == "far on");
			state(on); later(); CHECK(t.faraway() == 1 && asked() == "look"); shot(sh, "friends-far-on");
			write(2); CHECK(t.view() == menu::Talk::Chat && t.notice() == "Mia gets it on any Wi-Fi");
			sh.key(Key::B); sh.key(Key::Right); shot(sh, "friends-far-off"); asked(); sh.key(Key::A); CHECK(asked() == "far off" && t.view() == menu::Talk::List);
			state("on\t1\nfar\t2\nsaid\t0\t\n" + two + "0\tc.1\n"); later(); press(sh, Key::Up, 5); shot(sh, "friends-far-away");
			state("on\t1\nsaid\t0\t\n" + two + "0\tc.1\n"); later();
		}
		// a new friend: asked, the same number, yes
		sh.key(Key::X);
		CHECK(t.view() == menu::Talk::Adding && asked() == "meet on");
		state("on\t1\nsaid\t0\t\nmeet\t170\nseen\tcc01\tLeo\t" + faceOf(4) + "\nseen\tcc02\tZo\xc3\xab\tnot a face\n" + two + "0\tc.1\n");
		later(); shot(sh, "friends-add");
		sh.key(Key::A); CHECK(asked() == "ask cc01");
		state("on\t1\nsaid\t0\t\nmeet\t160\npair\tcompare\tLeo\t" + faceOf(4) + "\t481516\t\n" + two + "0\tc.1\n");
		later(); shot(sh, "friends-same");
		CHECK(t.bell() == "note");
		sh.key(Key::A); CHECK(asked() == "yes");
		state("on\t1\nsaid\t0\t\nmeet\t160\npair\tfriends\tLeo\t" + faceOf(4) + "\t\t\n" + two + "0\tc.1\n");
		later(); CHECK(t.bell() == "app-badges"); shot(sh, "friends-now");
		sh.key(Key::A); CHECK(asked() == "meet off" && t.view() == menu::Talk::List);
		// a call: it rings wherever one is, has the speakers to itself, and goes back to where one was
		state("on\t1\nsaid\t0\t\n" + two + "0\tc.1\n"); later();
		sh.key(Key::B); CHECK(sh.page() == Shell::Home);
		CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@settings"; })); sh.key(Key::A); CHECK(sh.page() == Shell::Settings);
		state("on\t1\nsaid\t0\t\n" + two + "0\tc.1\ncall\t" + ben + "\tringing\t0\n");
		later();
		CHECK(sh.page() == Shell::Chats && t.ringing() && menu::songFor(sh, "home", "", 0).empty());
		int rings = 0;
		for (int i = 0; i < 12; i++) { if (t.bell() == "ring") rings++; later(); }
		CHECK(rings >= 2 && rings <= 4);
		shot(sh, "friends-ring");
		sh.start(); CHECK(sh.page() == Shell::Chats);	// (START isn't the power card now)
		asked(); sh.key(Key::A); CHECK(asked() == "answer");
		state("on\t1\nsaid\t0\t\n" + two + "0\tc.1\ncall\t" + ben + "\ttalking\t75\n");
		later(); CHECK(t.talking()); shot(sh, "friends-call");
		sh.touchDown(320, 320, now); sh.touchUp(320, 320, now); CHECK(asked() == "hang");
		state("on\t1\nsaid\t1\tBen hung up\n" + two + "0\tc.1\n");
		later(); CHECK(sh.page() == Shell::Settings && t.call().empty());
		// aurora-near started again: it is told who you are once more
		asked(); unlink((root + "/run/banana/near/state").c_str()); later();
		state("on\t1\nsaid\t0\t\n"); later(); CHECK(asked().rfind("me ", 0) == 0);
		// somebody removed on their side while the chat is open
		state("on\t1\nsaid\t0\t\n" + two + "0\tc.1\n"); later();
		press(sh, Key::B); press(sh, Key::Left, 20); press(sh, Key::Up, 2); CHECK(find(sh, [](const aurora::Item& i) { return i.key == "@friends"; })); sh.key(Key::A); sh.key(Key::A);
		CHECK(t.view() == menu::Talk::Chat);
		state("on\t1\nsaid\t0\t\n"); later(); CHECK(t.view() == menu::Talk::List && t.friends().empty()); shot(sh, "friends-none");
		// nobody there to ask: said, not waited for
		close(fd); unlink(door.c_str());
		sh.key(Key::X); CHECK(t.view() == menu::Talk::List && t.notice() == "Friends isn't running");
		root = was;
	}
	// the widgets: put on, looked at in each size, and pressed
	{
		const std::string was = root;
		root = was + "/widgets";
		mkdir(root.c_str(), 0755);
		put("/data/roms/nds/Apple.nds", "x"); put("/data/roms/nds/Moon.nds", "x"); put("/data/banana/x", "");
		menu::System own(root);
		own.setSetting("top_buttons", "consoles,widgets,settings");
		std::string sets[2];
		{
			Shell sh(own, assets, { root + "/data/roms/nds" });
			const std::vector<aurora::Item> all = sh.home().widgets();
			CHECK(all.size() == 9);
			double t = 1;
			sh.tick(t);
			// (the button for them along the top)
			for (float x = 200; x < 560 && !sh.home().picking(); x += 20) { sh.touchDown(x, 28, t += .1); sh.touchUp(x, 28, t += .05); if (sh.page() != Shell::Home) sh.key(Key::B); }
			CHECK(sh.home().picking());
			// (their card opens with a sound of its own, like an app, and shuts like one)
			{
				menu::Ear ear;
				ear.listen(sh, menu::Touch::None, false);
				sh.key(Key::B); CHECK(!sh.home().picking() && ear.listen(sh, menu::Touch::Back, false).click == "back");
				for (float x = 200; x < 560 && !sh.home().picking(); x += 20) { sh.touchDown(x, 28, t += .1); sh.touchUp(x, 28, t += .05); if (sh.page() != Shell::Home) sh.key(Key::B); }
				CHECK(sh.home().picking() && ear.listen(sh, menu::Touch::Finger, false).click == "app-widgets");
			}
			while (sh.home().shown()->key != all[0].key) sh.key(Key::Down);
			for (size_t i = 0; i < all.size(); i++) { if (!sh.home().has(sh.home().shown()->key)) sh.key(Key::A); sh.key(Key::Down); }
			for (const aurora::Item& w : all) CHECK(sh.home().has(w.key));
			for (int n = 0; n < 3; n++) { sh.key(Key::Right); sh.tick(t += 1); shot(sh, "widgets-card-" + std::to_string(n)); }
			sh.key(Key::B);
			CHECK(!sh.home().picking());
			// a bottom screen that isn't as fine as the top one has its widgets too: their pictures fit its tiles
			{
				aurora::Canvas fine(1440, 1080), low(1024, 768), same(1024, 768);
				aurora::Status st; st.date = "Wed 23 Dec"; st.clock = "18:30"; st.battery = 80;
				sh.draw(fine, low, st);
				sh.draw(same, same, st);
				sh.draw(same, same, st);
				aurora::Canvas both(1024, 768);
				sh.draw(same, both, st);
				CHECK(low.px == both.px);
			}
			// (find() knows small tiles only; aurora-home-test walks among the others)
			auto to = [&](const std::string& key) { return const_cast<aurora::Home&>(sh.home()).choose(key); };
			// each in all three sizes, without two pictures the same; X in the hand is the next size
			std::set<std::vector<uint32_t>> seen;
			int wrong = 0;
			for (const aurora::Item& w : all) for (int n = 0; n < 3; n++)
			{
				if (!to(w.key)) { wrong++; break; }
				const int before = sh.home().sizeOf(w.key);
				sh.key(Key::Y); sh.key(Key::X); sh.key(Key::A);
				if (sh.home().sizeOf(w.key) != (before + 1) % 3) wrong++;
				sh.tick(t += .1);
				shot(sh, "widget-" + w.key.substr(2) + "-" + std::to_string(sh.home().sizeOf(w.key)));
				if (!seen.insert(bottom.px).second) wrong++;
			}
			CHECK(wrong == 0);
			const struct { const char* key; Shell::Page page; } pages[] = { { "w:clock", Shell::Settings }, { "w:day", Shell::Badges }, { "w:badges", Shell::Badges }, { "w:music", Shell::Playing } };
			for (const auto& p : pages) { CHECK(to(p.key)); sh.key(Key::A); CHECK(sh.page() == p.page); for (int i = 0; i < 3 && sh.page() != Shell::Home; i++) sh.key(Key::B); CHECK(sh.page() == Shell::Home); }
			CHECK(to("w:buddy")); sh.key(Key::A); CHECK(sh.page() == Shell::Home);
			// the die lies still after a second, on one of the games
			CHECK(to("w:die")); sh.key(Key::A);
			for (int i = 0; i < 30; i++) sh.tick(t += .1);
			CHECK(sh.home().chosen() && sh.home().chosen()->key.find("/nds/") != std::string::npos);
			for (const aurora::Item& w : all) sets[0] += std::to_string(sh.home().sizeOf(w.key));
		}
		Shell again(own, assets, { root + "/data/roms/nds" });
		for (const aurora::Item& w : again.home().widgets()) { CHECK(again.home().has(w.key)); sets[1] += std::to_string(again.home().sizeOf(w.key)); }
		CHECK(sets[0] == sets[1]);	// they are where they were, as big as they were, after turning it off and on
		root = was;
	}
	printf(fails ? "%d checks failed\n" : "all checks passed\n", fails);
	return fails ? 1 : 0;
}
