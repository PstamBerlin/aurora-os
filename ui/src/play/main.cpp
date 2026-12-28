// aurora-play: a game in an emulator's libretro core on the console's two screens, with Starlight's own menu over it.
// The program around the emulator is all ours; the emulator is the core's (for 3DS games Azahar, tools/azahar).
//   aurora-play [--data folder] [--saves folder] [--set option=value]... core.so game
// For a test on a PC, with no screens and no buttons (needs EGL): --bare 1024x768 --pictures folder --do "..." (below)
#include <algorithm>
#include <cerrno>
#include <climits>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>
#include <EGL/egl.h>
#include "../aurora/look.h"
#include "../aurora/sprite.h"
#include "../menu/buttons.h"
#include "../menu/status.h"
#include "../menu/system.h"
#include "core.h"
#include "hands.h"
#include "menu.h"
#include "picture.h"
#include "sound.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "../../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../third_party/stb_image_write.h"
#include "../../third_party/libretro.h"

using namespace play;
using aurora::Canvas;
using aurora::Key;

static volatile sig_atomic_t ending = 0;
static void onSignal(int) { ending = 1; }

static double seconds()
{
	timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}
static std::string env(const char* name, const char* otherwise) { const char* v = getenv(name); return v && *v ? v : otherwise; }
static void folders(const std::string& path)
{
	for (size_t i = 1; i <= path.size(); i++)
		if (i == path.size() || path[i] == '/') mkdir(path.substr(0, i).c_str(), 0755);
}

static std::string when(time_t at)
{
	const time_t now = time(nullptr);
	tm a = {}, b = {};
	localtime_r(&at, &a);
	localtime_r(&now, &b);
	char text[40];
	const bool today = a.tm_year == b.tm_year && a.tm_yday == b.tm_yday;
	strftime(text, sizeof text, today ? "Today, %H:%M" : "%d %b, %H:%M", &a);
	return text;
}
static std::string howLong(double s)
{
	const int m = (int)(s / 60);
	return m < 1 ? "less than a minute" : m < 60 ? std::to_string(m) + " min" : std::to_string(m / 60) + " h " + std::to_string(m % 60) + " min";
}

static bool png(const std::string& file, const Canvas& c)
{
	std::vector<unsigned char> rgb;
	rgb.reserve(c.px.size() * 3);
	for (uint32_t p : c.px) for (int k : { 16, 8, 0 }) rgb.push_back((unsigned char)(p >> k));
	const std::string part = file + ".part";
	if (stbi_write_png(part.c_str(), c.w, c.h, 3, rgb.data(), c.w * 3) && rename(part.c_str(), file.c_str()) == 0) return true;
	unlink(part.c_str());
	return false;
}
static aurora::Picture picture(const std::string& file)
{
	aurora::Picture p;
	int n = 0;
	if (unsigned char* d = stbi_load(file.c_str(), &p.w, &p.h, &n, 4))
	{
		p.px.resize((size_t)p.w * p.h);
		for (size_t i = 0; i < p.px.size(); i++) p.px[i] = 0xff000000u | d[i * 4] << 16 | d[i * 4 + 1] << 8 | d[i * 4 + 2];
		stbi_image_free(d);
	}
	else p.w = p.h = 0;
	return p;
}

// What a test does, a step at a time: "60 wait; 20 press A; 5 touch .5 .5; menu; key Down; 40 wait; shot name"
struct Script
{
	struct Step { int times = 1; std::string what, a, b; };
	std::deque<Step> steps;
	explicit Script(const std::string& text)
	{
		std::stringstream all(text);
		for (std::string one; std::getline(all, one, ';');)
		{
			std::stringstream in(one);
			Step s;
			std::string first;
			if (!(in >> first)) continue;
			if (isdigit((unsigned char)first[0])) { s.times = atoi(first.c_str()); in >> s.what; }
			else s.what = first;
			in >> s.a >> s.b;
			steps.push_back(s);
		}
	}
	static int id(const std::string& name)
	{
		static const char* const names[] = { "B", "Y", "Select", "Start", "Up", "Down", "Left", "Right", "A", "X", "L", "R", "ZL", "ZR" };
		for (int i = 0; i < 14; i++) if (name == names[i]) return i;
		return -1;
	}
	static Key key(const std::string& name)
	{
		return name == "Up" ? Key::Up : name == "Down" ? Key::Down : name == "Left" ? Key::Left : name == "Right" ? Key::Right : name == "B" ? Key::B : name == "X" ? Key::X : Key::A;
	}
};

int main(int argc, char** argv)
{
	std::string data = "/data/aurora-play", saves, bare, pictures, todo;
	std::vector<std::string> rest;
	Core core;
	for (int i = 1; i < argc; i++)
	{
		const std::string a = argv[i];
		const bool more = i + 1 < argc;
		if (a == "--data" && more) data = argv[++i];
		else if (a == "--saves" && more) saves = argv[++i];
		else if (a == "--bare" && more) bare = argv[++i];
		else if (a == "--pictures" && more) pictures = argv[++i];
		else if (a == "--do" && more) todo = argv[++i];
		else if (a == "--set" && more)
		{
			const std::string v = argv[++i];
			core.options[v.substr(0, v.find('='))] = v.find('=') == std::string::npos ? "" : v.substr(v.find('=') + 1);
		}
		else rest.push_back(a);
	}
	if (rest.size() != 2) { fprintf(stderr, "aurora-play [--data folder] [--saves folder] [--set option=value] core.so game\n"); return 2; }
	const std::string game = rest[1];
	std::string name = game.substr(game.rfind('/') + 1);
	if (name.rfind('.') != std::string::npos && name.rfind('.') > 0) name.resize(name.rfind('.'));
	const std::string own = data + "/" + name, conf = own + "/settings.conf";	// this game's saves of the menu, and its settings
	core.saves = saves.empty() ? data + "/save" : saves;
	core.system = data + "/system";
	folders(own); folders(core.saves); folders(core.system);

	struct sigaction sa = {};
	sa.sa_handler = onSignal;
	for (int s : { SIGTERM, SIGINT, SIGHUP, SIGUSR1 }) sigaction(s, &sa, nullptr);
	signal(SIGPIPE, SIG_IGN);

	menu::System system(env("AURORA_ROOT", ""));
	const std::string zone = system.setting("timezone", "");
	if (!zone.empty()) { setenv("TZ", zone.c_str(), 1); tzset(); }
	aurora::tintValue() = system.setting("colour", "");
	aurora::useLook(env("AURORA_LOOK", system.setting("aurora_look", "").c_str()));

	int bw = 1024, bh = 768;
	if (!bare.empty() && sscanf(bare.c_str(), "%dx%d", &bw, &bh) != 2) return 2;
	std::unique_ptr<Screens> screens(bare.empty() ? consoleScreens(env("BANANA_TOP", "DSI-2")) : bareScreens(bw, bh));
	std::string err;
	bool open = false;	// (the menu that started this may still be letting go of the display)
	for (int tries = 0; !(open = screens->open(err)) && bare.empty() && tries < 100 && !ending; tries++) { screens->close(); usleep(50000); }
	if (!open) { fprintf(stderr, "aurora-play: %s\n", err.c_str()); return 1; }

	Picture view;
	Sound speaker;
	Hands hands;
	menu::Buttons buttons;
	const std::string touch = env("BANANA_TOUCH", "fe5e0000.i2c");
	if (bare.empty()) { hands.open(touch, env("AURORA_STICKS", "2") != "1"); buttons.open(touch); }

	const auto setting = [&](const std::string& k) { return menu::getConf(conf, k, ""); };
	// what Azahar is told besides its own choices (--set comes before them): the right stick is the game's and not a
	// pointer over the lower screen, and the quick way for shaders, which this graphics chip needs
	for (const auto& o : std::map<std::string, std::string>{ { "citra_graphics_api", "OpenGL" }, { "citra_analog_function", "c_stick" },
		{ "citra_use_hw_shader", "enabled" }, { "citra_shaders_accurate_mul", "disabled" } }) core.options.insert(o);
	core.options["citra_resolution_factor"] = setting("sharp") == "2" ? "2" : "1";
	core.host.target = [&] { return (uintptr_t)view.target(); };
	core.host.gl = [](const char* n) { return (void*)eglGetProcAddress(n); };
	core.host.size = [&](int w, int h) { view.size(w, h); };
	core.host.sound = [&](const int16_t* s, size_t n) { speaker.push(s, n); };
	if (!view.open(err) || !core.open(rest[0], err) || !core.load(game, err))
	{
		fprintf(stderr, "aurora-play: %s: %s\n", name.c_str(), err.c_str());
		core.close(); view.close(); screens->close();
		return 1;
	}
	if (bare.empty()) speaker.open(core.rate());

	const std::string theme = env("AURORA_THEME", "/usr/share/banana/themes/aurora");
	std::unique_ptr<Menu> menu;	// (made when it is first opened: a game needs the memory more)
	const Canvas* pages[2];
	const double began = seconds();
	double playing = 0, inCore = 0, slowest = 0, last = began;
	long made = 0, steps = 0;
	bool inMenu = false, fast = false, fill = setting("picture") == "fill";
	Script script(todo);

	// (a test's time goes by the picture, whatever the PC takes for one)
	const auto now = [&] { return bare.empty() ? (long long)(seconds() * 1000) : (long long)steps * 16; };
	const auto slotFile = [&](int i) { return own + "/slot" + std::to_string(i + 1); };
	const auto readSlots = [&]
	{
		for (int i = 0; i < Menu::SLOTS; i++)
		{
			Slot& s = menu->slots[(size_t)i];
			struct stat st = {};
			s = Slot();
			if (stat((slotFile(i) + ".state").c_str(), &st) != 0) continue;
			s.used = true; s.time = st.st_mtime; s.when = when(st.st_mtime);
			s.picture = picture(slotFile(i) + ".png");
		}
	};
	const auto show = [&] { for (int i = 0; i < 2; i++) pages[i] = menu->pages()[i]; view.pages(*screens, pages); };
	const auto shot = [&](const std::string& file)	// both panels as they are, one above the other
	{
		Canvas both(screens->w, screens->h * 2), one(screens->w, screens->h);
		for (int i = 0; i < 2; i++)
		{
			if (!screens->read(i, one)) return;
			std::copy(one.px.begin(), one.px.end(), both.px.begin() + (long)one.px.size() * i);
		}
		png(file, both);
	};
	const auto bothSmall = [&]	// a save's picture
	{
		Canvas up(200, 120), low(160, 120), both(200, 240);
		view.grab(0, up); view.grab(1, low);
		std::copy(up.px.begin(), up.px.end(), both.px.begin());
		for (int y = 0; y < 120; y++) std::copy_n(&low.px[(size_t)y * 160], 160, &both.px[(size_t)(120 + y) * 200 + 20]);
		return both;
	};
	const auto save = [&](int i)
	{
		const Canvas small = bothSmall();
		const double t = seconds();
		std::string why;
		if (!core.saveState(slotFile(i) + ".state", why)) return why;
		png(slotFile(i) + ".png", small);
		struct stat st = {};
		stat((slotFile(i) + ".state").c_str(), &st);
		fprintf(stderr, "aurora-play: saved in slot %d: %lld MB in %.1f s\n", i + 1, (long long)st.st_size >> 20, seconds() - t);
		return std::string();
	};
	const auto openMenu = [&]
	{
		if (!menu)
		{
			menu.reset(new Menu(theme, screens->w, screens->h));
			menu->title = name;
			menu->host.volume = [&] { return bare.empty() ? system.volume() : 50; };
			menu->host.setVolume = [&](int v) { if (bare.empty()) system.setVolume(v); };
			menu->host.brightness = [&] { return bare.empty() ? system.brightness() : 50; };
			menu->host.setBrightness = [&](int v) { if (bare.empty()) system.setBrightness(v); };
			menu->host.get = setting;
			menu->host.set = [&](const std::string& k, const std::string& v)
			{
				menu::setConf(conf, k, v);
				if (k == "picture") fill = v == "fill";
				if (k == "sharp") { core.options["citra_resolution_factor"] = v == "2" ? "2" : "1"; core.changed(); }
			};
		}
		speaker.pause(true);
		readSlots();
		menu->status = menu::status();
		menu->played = howLong(playing);
		// the upper panel as it is: the game's screen with its bars, or filled
		Canvas full(400, 240), panel(screens->w, screens->h);
		view.grab(0, full);
		Spot a;
		const Spot b = onto(0, panel.w, panel.h, fill, a);
		for (int y = 0; y < panel.h; y++)
			for (int x = 0; x < panel.w; x++)
			{
				const float u = (x + .5f - b.x) / b.w, v = (y + .5f - b.y) / b.h;
				if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
				panel.px[(size_t)y * panel.w + x] = full.px[(size_t)(v * 240) * 400 + (size_t)((a.x + u * a.w) * 400)];
			}
		menu->open(panel, now());
		if (bare.empty()) for (int fd : buttons.fds()) buttons.read(fd, [](const menu::Event&) {});	// (what the game had)
		inMenu = true;
	};
	const auto closeMenu = [&](bool flying)
	{
		if (flying) for (menu->leave(now()); menu->leaving(now());) { menu->draw(now()); show(); steps++; }
		if (bare.empty()) hands.forget();
		speaker.pause(false);
		inMenu = false;
		last = seconds();
	};
	const auto obey = [&](const Want& w)
	{
		std::string why;
		switch (w.type)
		{
		case Want::None: return;
		case Want::Resume: closeMenu(true); return;
		case Want::Restart: core.reset(); closeMenu(false); return;
		case Want::Quit: ending = 1; return;
		case Want::Save: case Want::Load:
			menu->busy(w.type == Want::Save ? "Saving..." : "Loading...");
			menu->draw(now()); show(); show();	// (the second one waits until the first is on the glass)
			if (w.type == Want::Save) { why = save(w.slot); readSlots(); menu->say(why.empty() ? "Saved in slot " + std::to_string(w.slot + 1) : why); }
			else if (core.loadState(slotFile(w.slot) + ".state", why)) closeMenu(false);
			else menu->say(why);
		}
	};

	while (!ending && !core.over())
	{
		Hands::Ask ask = Hands::Nothing;
		if (bare.empty() && !inMenu) ask = hands.read(core.pad);
		if (!bare.empty())
		{
			if (script.steps.empty()) break;
			Script::Step& s = script.steps.front();
			core.pad = Pad();
			if (s.what == "press" && Script::id(s.a) >= 0) core.pad.keys = (uint16_t)(1u << Script::id(s.a));
			else if (s.what == "touch") { core.pad.touch = true; core.pad.x = (float)atof(s.a.c_str()); core.pad.y = (float)atof(s.b.c_str()); }
			else if (s.what == "stick" || s.what == "cstick")
			{
				int16_t* to = core.pad.stick + (s.what == "cstick" ? 2 : 0);
				to[0] = (int16_t)(atof(s.a.c_str()) * 32767); to[1] = (int16_t)(atof(s.b.c_str()) * 32767);
			}
			else if (s.what == "menu") { if (!inMenu) ask = Hands::Menu; }
			else if (s.what == "key" && inMenu) obey(menu->press(Script::key(s.a), now()));
			else if (s.what == "shot") shot(pictures + "/" + s.a + ".png");
			else if (s.what == "save") ask = Hands::Save;
			else if (s.what == "load") ask = Hands::Load;
			if (--s.times <= 0) script.steps.pop_front();
		}
		steps++;
		if (inMenu)
		{
			// (one touch and press after another: what the first one did may have closed the menu)
			if (bare.empty()) for (int fd : buttons.fds()) buttons.read(fd, [&](const menu::Event& e)
			{
				if (!inMenu || ending) return;
				if (e.type == menu::Event::Press) obey(menu->press(e.key, now()));
				else if (e.type == menu::Event::TouchDown || e.type == menu::Event::TouchMove) obey(menu->touch(e.x, e.y, e.type == menu::Event::TouchDown, now()));
			});
			if (!inMenu || ending) continue;
			if (menu->draw(now())) show();
			else if (bare.empty()) usleep(16000);
			continue;
		}
		switch (ask)
		{
		case Hands::Menu: openMenu(); continue;
		case Hands::Quit: ending = 1; continue;
		case Hands::Fast: fast = !fast; speaker.pause(fast); break;
		case Hands::Save: case Hands::Load:
		{
			// the newest place, or the first: with the page that says so, for it takes a moment
			openMenu();
			int at = 0;
			for (int i = 1; i < Menu::SLOTS; i++) if (menu->slots[(size_t)i].used && menu->slots[(size_t)i].time > menu->slots[(size_t)at].time) at = i;
			if (ask == Hands::Load && !menu->slots[(size_t)at].used) { closeMenu(false); continue; }
			obey({ ask == Hands::Save ? Want::Save : Want::Load, at });
			if (inMenu && ask == Hands::Save) closeMenu(false);
			continue;
		}
		case Hands::Nothing: break;
		}
		const double t = seconds();
		for (int i = 0; i < (fast ? 3 : 1); i++) core.run();
		const double took = seconds() - t;
		view.game(*screens, fill);
		inCore += took;
		if (made > 60) slowest = std::max(slowest, took);
		made++;
		// (a sleep isn't playing: a picture never takes longer than this)
		playing += std::min(1., seconds() - last);
		last = seconds();
	}
	speaker.close();
	if (made)
	{
		// how fast it really was, beside the game's saves: what to look at when one is slow
		std::ofstream out(own + "/speed.txt");
		char text[200];
		snprintf(text, sizeof text, "%ld pictures in %.0f s: %.1f a second (the 3DS has 59.8); the emulator took %.1f ms for one, at most %.0f ms\n",
			made, playing, made / std::max(.001, playing), inCore / made * 1000, slowest * 1000);
		out << text;
		fprintf(stderr, "aurora-play: %s", text);
	}
	core.close();	// (it writes what the game saved last)
	view.close();
	screens->close();
	return 0;
}
