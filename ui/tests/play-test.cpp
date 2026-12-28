// Our own player around an emulator (src/play), as far as a PC without the console's screens can tell: what it answers
// a core, saves and their safety, where the two screens go, the sound's store, and every page of the menu inside a game.
//   play-test <theme folder> <fake core> <work folder> [pictures folder]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <map>
#include <sys/stat.h>
#include "../src/play/core.h"
#include "../src/play/menu.h"
#include "../src/play/picture.h"
#include "../src/play/sound.h"
#include "../src/aurora/look.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
#include "../third_party/libretro.h"

using namespace play;
using aurora::Canvas;
using aurora::Key;

static int bad;
static void check(bool ok, const char* what) { if (!ok) { bad++; printf("FAILED: %s\n", what); } }
static bool there(const std::string& f) { struct stat st; return stat(f.c_str(), &st) == 0; }

static void core(const std::string& library, const std::string& work)
{
	Core c;
	std::string err;
	check(!c.open(work + "/no-such-core.so", err) && !err.empty(), "a core that isn't there: said, no crash");
	check(c.open(library, err), "the core opens");
	c.saves = work + "/saves";
	c.options["citra_resolution_factor"] = "1";
	std::vector<Frame> sizes;
	size_t heard = 0;
	c.host.target = [] { return (uintptr_t)7; };
	c.host.gl = [](const char*) { return (void*)&core; };
	c.host.size = [&](int w, int h) { sizes.push_back({ w, h }); };
	c.host.sound = [&](const int16_t*, size_t n) { heard += n; };
	check(!c.load("/broken.3ds", err) && err == "This ROM is encrypted", "a game it can't read: its own words come back");
	check(c.load("/game.3dsx", err), "the game loads");
	check(sizes.size() == 1 && sizes[0].w == 400 && sizes[0].h == 480 && c.rate() == 32728, "the picture's size and the sound's rate");
	void* same = dlopen(library.c_str(), RTLD_NOW | RTLD_NOLOAD);
	auto seen = (const char* (*)())dlsym(same, "fake_seen");
	auto memory = (unsigned char* (*)(unsigned))dlsym(same, "retro_get_memory_data");
	check(strstr(seen(), ("saves=" + c.saves + " size=1").c_str()) != nullptr, "its folder for saves and its settings");
	c.pad.keys = 1 << RETRO_DEVICE_ID_JOYPAD_A; c.pad.touch = true; c.pad.stick[3] = 0x1200;
	check(c.run() && memory(0)[1] == 1 && memory(0)[2] == 1 && memory(0)[3] == 0x12, "buttons, touch and the right stick arrive");
	check(heard == 547, "so does the sound");
	check(!c.run(), "a picture shown twice isn't a new one");
	c.options["citra_resolution_factor"] = "2"; c.changed();
	c.run();
	check(sizes.size() == 2 && sizes[1].w == 800 && c.frame().h == 960, "a sharper picture while the game runs");
	const std::string f = work + "/state1";
	setenv("AURORA_PLAY_ROOM", "0", 1);
	check(c.saveState(f, err) && there(f) && !there(f + ".part"), "a save is written");
	const int then = memory(0)[0];
	c.run(); c.run();
	check(memory(0)[0] != then && c.loadState(f, err) && memory(0)[0] == then, "and loaded: the game is where it was");
	check(!c.saveState(work + "/no/such/folder/state", err) && !err.empty(), "a save that can't be written says so");
	std::ofstream(work + "/short") << "abc";
	check(!c.loadState(work + "/short", err) && memory(0)[0] == then, "a broken save changes nothing");
#ifdef __linux__
	setenv("AURORA_PLAY_ROOM", "99999999", 1);
	check(!c.saveState(f, err) && err.find("memory") != std::string::npos && there(f), "too little memory: no save, the old one stays");
#endif
	c.close();
	check(strstr(seen(), "destroy unload deinit") != nullptr, "the end in the right order");
	dlclose(same);
}

static void screens()
{
	auto near = [](float a, float b) { return std::fabs(a - b) < .6f; };
	Spot a, b = onto(0, 640, 480, false, a);
	check(near(b.x, 0) && near(b.y, 48) && near(b.w, 640) && near(b.h, 384) && a.w == 1, "the upper screen whole: 640 x 384, bars above and below");
	b = onto(0, 1024, 768, true, a);
	check(near(b.w, 1024) && near(b.h, 768) && std::fabs(a.w - .8f) < .001f && std::fabs(a.x - .1f) < .001f, "the upper screen filled: a tenth cut on each side");
	b = onto(1, 1024, 768, false, a);
	check(near(b.w, 1024) && near(b.h, 768) && std::fabs(a.x - .1f) < .001f && a.y == .5f, "the lower screen fits exactly");
	b = onto(1, 640, 480, true, a);
	check(near(b.w, 640) && std::fabs(a.w - .8f) < .001f, "and there is nothing to cut on it");
	int16_t x, y;
	pointer({ 0, {}, true, 0, 0 }, x, y);
	check(std::abs(x + 26214) < 40 && std::abs(y) < 40, "a touch at the lower screen's top left corner");
	pointer({ 0, {}, true, 1, 1 }, x, y);
	check(x > 25900 && x < 26250 && y > 32500, "and at its bottom right one: still on the 3DS's screen");
}

static void sound()
{
	// a minute of a game that is a little too fast for the sound chip, and one that is a little too slow
	for (double game : { 32728 * 1.003, 32728 * .997 })
	{
		Bend bend;
		bend.rates(32728, 48000);
		const double room = 4800;
		double store = room / 2, low = room, high = 0;
		std::vector<int16_t> in(2 * 547), out;
		for (int i = 0; i < 3600; i++)
		{
			out.clear();
			bend.push(in.data(), 547, store / room, out);
			store += (double)out.size() / 2 - 547 / game * 48000;
			low = std::min(low, store); high = std::max(high, store);
		}
		check(low > 0 && high < room, "the sound's store never runs dry and never spills");
	}
	Bend b;
	b.rates(1, 2);
	std::vector<int16_t> out;
	const int16_t in[] = { 100, -100, 200, -200 };
	b.push(in, 2, .5, out);
	check(out.size() == 8 && out[4] == 100 && out[6] == 150 && out[7] == -150, "between two samples is a straight line");
}

static Canvas scene(int w, int h)	// something like a game: sky, hills, a ball
{
	Canvas c(w, h);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
		{
			const float u = (float)x / w, v = (float)y / h, hill = .62f + .1f * std::sin(u * 9);
			uint32_t p = v < hill ? 0xff5aa8ffu - ((uint32_t)(v * 60) << 8) : 0xff2f9e4fu;
			if (std::hypot(u - .5f, (v - .5f) * h / w) < .09f) p = 0xffff7a3d;
			c.px[(size_t)y * w + x] = p;
		}
	return c;
}

struct Look2 { std::string name, value; };

static void menu(const std::string& theme, const std::string& pictures, int w, int h, const Look2& look)
{
	aurora::useLook(look.value);
	Menu m(theme, w, h);
	std::map<std::string, std::string> set;
	int volume = 40, light = 60;
	m.host.volume = [&] { return volume; }; m.host.brightness = [&] { return light; };
	m.host.setVolume = [&](int v) { volume = v; }; m.host.setBrightness = [&](int v) { light = v; };
	m.host.get = [&](const std::string& k) { return set[k]; };
	m.host.set = [&](const std::string& k, const std::string& v) { set[k] = v; };
	m.title = "Blocks 3D"; m.played = "12 min";
	m.status.date = "Mon 28 Dec"; m.status.clock = "14:20"; m.status.battery = 82;
	const Canvas game = scene(w, h), both = scene(200, 240);
	m.slots[1].used = true; m.slots[1].time = 5; m.slots[1].when = "Today, 13:05";
	m.slots[1].picture.w = 200; m.slots[1].picture.h = 240; m.slots[1].picture.px = both.px;
	long long t = 1000;
	auto keep = [&](const std::string& name)
	{
		if (pictures.empty()) return;
		for (int i = 0; i < 2; i++)
		{
			std::vector<unsigned char> rgb;
			for (uint32_t p : m.pages()[i]->px) for (int k : { 16, 8, 0 }) rgb.push_back((unsigned char)(p >> k));
			stbi_write_png((pictures + "/" + look.name + "-" + std::to_string(w) + "-" + name + (i ? "-low.png" : "-top.png")).c_str(), w, h, 3, rgb.data(), w * 3);
		}
	};
	auto settled = [&](const std::string& name) { for (int i = 0; i < 90; i++) m.draw(t += 16); check(!m.draw(t += 16), "a page at rest isn't drawn again"); keep(name); };
	auto press = [&](Key k) { return m.press(k, t).type; };

	m.open(game, t);
	m.draw(t);
	check(m.pages()[0]->px == game.px, "opening starts from the game's whole picture");
	m.draw(t + 90); keep("in1");
	m.draw(t + 200); keep("in2");
	settled("main");
	check(press(Key::Right) == Want::None && m.draw(t) && m.draw(t + 60), "the next tile hops");
	settled("save-picked");
	press(Key::A);
	settled("save");
	check(press(Key::A) == Want::None, "saving over a save asks first");
	settled("over");
	press(Key::B);
	settled("save-again");
	press(Key::A);
	Want over = m.press(Key::A, t);
	check(over.type == Want::Save && over.slot == 1, "A in the question saves there");
	m.busy("Saving..."); m.draw(t); keep("busy");
	check(press(Key::A) == Want::None, "nothing can be pressed meanwhile");
	m.say("Saved in slot 2"); m.draw(t); keep("saved");
	press(Key::Left);
	Want empty = m.press(Key::A, t);
	check(empty.type == Want::Save && empty.slot == 0, "an empty slot is saved in at once");
	press(Key::B);
	settled("back");
	press(Key::Right); press(Key::A); m.draw(t);
	press(Key::Left); press(Key::Left);
	check(press(Key::A) == Want::None, "an empty slot can't be loaded");
	press(Key::Right);
	check(m.press(Key::A, t).type == Want::Load, "a used one can");
	settled("load");
	press(Key::B); m.draw(t);
	press(Key::Left); press(Key::Down); press(Key::Up);	// (from Load over Save, down to Start again and back)
	press(Key::Left); press(Key::Down); press(Key::A);	// Quick settings
	settled("quick");
	press(Key::Right);
	check(volume == 45, "right: a little louder");
	press(Key::Down); press(Key::Left);
	check(light == 55, "left: a little darker");
	press(Key::Down); press(Key::A);
	check(set["picture"] == "fill", "the upper screen filled");
	press(Key::Down); press(Key::Right);
	check(set["sharp"] == "2", "sharper pictures");
	settled("quick-set");
	m.touch(.3465f + .475f * .5f, (60 + 25) / 480.f, true, t);
	check(volume >= 45 && volume <= 55, "a touch on the volume's line");
	m.touch(.02f, .02f, true, t);
	settled("touched-back");
	m.touch(.85f, .6f, true, t);
	settled("quit");
	check(m.touch(.2f, .6f, true, t).type == Want::None, "No, touched");
	m.draw(t);
	press(Key::A);
	check(press(Key::A) == Want::Quit, "Yes: quit");
	press(Key::B); m.draw(t);
	check(press(Key::B) == Want::Resume, "B on the first page goes back to the game");
	for (int i = 0; i < 90; i++) m.draw(t += 16);
	m.leave(t);
	int n = 0;
	for (; m.leaving(t); n++) m.draw(t += 16);
	check(n > 8 && n < 20, "on the way out for a fifth of a second");
	// words on the glass and on a card have to be readable whatever the game shows: the first page over white and black
	for (uint32_t plain : { 0xffffffffu, 0xff000000u })
	{
		Canvas c(w, h);
		std::fill(c.px.begin(), c.px.end(), plain);
		m.open(c, t);
		for (int i = 0; i < 90; i++) m.draw(t += 16);
		keep(plain == 0xff000000u ? "over-black" : "over-white");
	}
}

int main(int n, char** a)
{
	if (n < 4) { fprintf(stderr, "play-test <theme> <fake core> <work folder> [pictures]\n"); return 2; }
	core(a[2], a[3]);
	screens();
	sound();
	const std::string pictures = n > 4 ? a[4] : "";
	for (const Look2& l : { Look2{ "usual", "" }, Look2{ "cozy", "-cozy" }, Look2{ "night", "-night" }, Look2{ "clear", "-clear" } })
		for (int w : { 640, 1024 }) menu(a[1], pictures, w, w * 3 / 4, l);
	printf(bad ? "%d checks failed\n" : "all checks passed\n", bad);
	return bad != 0;
}
