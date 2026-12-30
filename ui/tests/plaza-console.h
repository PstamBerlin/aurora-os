// For the tests of the Plaza's pages (gate-test, lamps-test): a console of its own in a folder, with the menu and pretend
// visitors, that is played with keys and whose screens are looked at.
#pragma once
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>
#include "../src/menu/ear.h"
#include "../src/menu/shell.h"
#include "../src/near/air.h"
#include "../src/near/book.h"
#include "../src/aurora/draw.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

using aurora::Key;
using menu::Gate;
using menu::Shell;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static std::string out;
static aurora::Canvas top(1024, 768), bottom(1024, 768);

static std::string visitor(int seed, int picture, int piece, int rare = -1)
{
	meet::Visitor v;
	buddies::Dice d((uint32_t)seed * 7919u + 3);
	buddies::randomFace(v.who, d);
	v.who.shirt = seed % 12; v.who.hat = seed % 3 ? 0 : seed % buddies::HATS;
	v.greeting = seed * 3 % meet::NGREETINGS; v.dance = seed * 5 % buddies::DANCES; v.rare = rare; v.picture = picture; v.piece = piece;
	return meet::body(v);
}

// a screen at half its size, added at the end of what is there
static void half(const aurora::Canvas& c, std::vector<unsigned char>& to)
{
	for (int y = 0; y < c.h; y += 2) for (int x = 0; x < c.w; x += 2)
	{
		const uint32_t *p = &c.px[(size_t)y * c.w + x], *q = p + c.w;
		for (int sh : { 16, 8, 0 }) to.push_back((unsigned char)(((p[0] >> sh & 255) + (p[1] >> sh & 255) + (q[0] >> sh & 255) + (q[1] >> sh & 255) + 2) / 4));
	}
}

// a console of its own: a folder, the menu, and the real aurora-meet that only has no Bluetooth chip
struct Console
{
	std::string root;
	std::unique_ptr<menu::System> sys;
	std::unique_ptr<meet::Air> air;
	std::unique_ptr<Shell> sh;
	menu::Ear ear;
	meet::Options o;
	double now = 700;
	std::vector<std::string> clicks;
	std::function<void()> frame;

	Console(const std::string& name, const std::string& assets, int own = 1)
	{
		root = out + name;
		if (system(("rm -rf '" + root + "'").c_str())) {}
		put("/data/roms/nds/Pear.nds", "x"); put("/data/banana/x", ""); put("/run/banana/x", ""); put("/usr/bin/aurora-meet", "#!/bin/sh\n");
		chmod((root + "/usr/bin/aurora-meet").c_str(), 0755);
		o.home = root + "/data/banana/aurora-meetwork"; o.run = root + "/run/banana/meet"; o.script = root + "/none"; o.banana = root + "/run/banana"; o.settings = root + "/none";
		o.open = [] { return -1; };
		sys.reset(new menu::System(root));
		if (own)
		{
			std::vector<buddies::Buddy> all(1);
			buddies::Buddy& b = all[0];
			b.id = 77; b.name = "Pia"; b.hair = 50; b.shirt = 3; b.system[2] = 8;
			buddies::Dice d(5);
			for (int i = 1; i < own; i++) { buddies::Buddy o; buddies::randomFace(o, d); o.id = 77u + (unsigned)i; o.name = "Six"; o.system[2] = 8; all.push_back(o); }
			std::vector<uint8_t> db = buddies::emptyDb();
			buddies::writeDb(db, all);
			put("/data/banana/buddies/x", "");
			sh.reset(new Shell(*sys, assets, { root + "/data/roms/nds" }));
			std::ofstream(sh->buddies().ownFile(), std::ios::binary).write((const char*)db.data(), (std::streamsize)db.size());
		}
		start();
		sh.reset(new Shell(*sys, assets, { root + "/data/roms/nds" }));
		sh->reload();
	}
	void put(const std::string& path, const std::string& text)
	{
		const std::string at = root + path;
		for (size_t i = out.size(); (i = at.find('/', i + 1)) != std::string::npos;) mkdir(at.substr(0, i).c_str(), 0755);
		std::ofstream(at, std::ios::binary) << text;
	}
	std::string read(const std::string& path) { std::ifstream f(root + path, std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), {}); }
	void start() { std::string why; air.reset(new meet::Air(o)); CHECK(air->start(why)); }
	// they are at the gate as if they had come by: lines that aurora-meet reads as it starts
	void waiting(const std::vector<std::string>& who)
	{
		std::string f;
		for (const std::string& w : who) f += "w " + hex(w) + "\n";
		put("/data/banana/aurora-meetwork/gate", f);
		start();
	}
	static std::string hex(const std::string& w) { std::string s; char h[3]; for (unsigned char c : w) { snprintf(h, 3, "%02x", c); s += h; } return s; }
	void pass(double s, menu::Touch hand = menu::Touch::None)
	{
		for (int i = 0; i < s * 25 - .01; i++)
		{
			sh->tick(now += .04);
			const menu::Ear::Heard h = ear.listen(*sh, hand, false);
			hand = menu::Touch::None;
			if (!h.click.empty()) clicks.push_back(h.click);
			if (i % 5 == 0) air->step(0);
			if (frame) frame();
		}
	}
	void key(Key k) { sh->key(k); pass(.04, k == Key::B ? menu::Touch::Back : k == Key::A ? menu::Touch::Choose : menu::Touch::Key); }
	Gate& gate() { return sh->gate(); }
	void toPlaza()
	{
		for (int i = 0; i < 40 && !(sh->home().chosen() && sh->home().chosen()->key == "@plaza"); i++)
		{
			if (i % 3 != 2) { sh->key(Key::Down); continue; }
			sh->key(Key::Right); sh->key(Key::Up); sh->key(Key::Up);
		}
	}
	void open()	// from the home screen on to the Plaza and to its gate
	{
		toPlaza();
		sh->key(Key::A); CHECK(sh->page() == Shell::Square); pass(.04);
		sh->key(Key::L); CHECK(sh->page() == Shell::Meeting); pass(.04);
	}
	void draw() { aurora::Status s; s.date = "Wed 30 Dec"; s.clock = "18:30"; s.battery = 80; sh->draw(top, bottom, s); }
	void shot(const std::string& name)
	{
		draw();
		for (auto* c : { &top, &bottom })
		{
			std::vector<unsigned char> d;
			half(*c, d);
			stbi_write_png((out + name + (c == &top ? "-top" : "-bottom") + ".png").c_str(), 512, 384, 3, d.data(), 512 * 3);
		}
	}
	bool heard(const char* c) const { return std::find(clicks.begin(), clicks.end(), c) != clicks.end(); }
	int count(const char* c) const { return (int)std::count(clicks.begin(), clicks.end(), c); }
	meet::Book book() { return Gate::book(*sys); }
	int pieces() { return Gate::pieces(*sys).count(); }
};
