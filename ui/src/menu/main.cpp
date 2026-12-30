// Starlight's own menu (aurora-menu), written for this handheld: the home screen of DS and 3DS games. banana-ui-session
// starts it, and again when it ends with anything but 0. Exit codes: 0 the handheld is going down, 1 it couldn't start.
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <dirent.h>
#include <fstream>
#include <fcntl.h>
#include <functional>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <string>
#include <vector>
#include "buttons.h"
#include "screen.h"
#include "../glow/glow.h"
#include "shell.h"
#include "status.h"
#include "system.h"
#include "../aurora/start.h"
#include "ear.h"
#include "gamesound.h"
#include "player.h"
// the picture reader the drawing uses, built into this program once (the old menu has its own copy)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "../../third_party/stb_image.h"

static volatile sig_atomic_t ending = 0, woke = 0;
static void onSignal(int s) { if (s == SIGUSR1) woke = 1; else if (s != SIGUSR2) ending = 1; }

static double seconds()
{
	timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

using menu::firstLine;
using menu::status;

// when a process started (in clock ticks), so a reused number isn't taken for the game
static unsigned long long startOf(pid_t pid)
{
	const std::string l = firstLine("/proc/" + std::to_string(pid) + "/stat");
	size_t at = l.rfind(')');
	if (at == std::string::npos) return 0;
	at += 2;
	for (int i = 0; i < 19 && at < l.size(); i++) at = l.find(' ', at) + 1;
	return at < l.size() ? strtoull(l.c_str() + at, nullptr, 10) : 0;
}

static void profile(const std::string& name)	// the clocks (banana-perf)
{
	if (system(("banana-perf " + menu::shellWord(name)).c_str()) != 0) {}
}

// The game, from start to end: the caller has let go of the screens and buttons. "" or why it didn't play.
static std::string play(menu::System& sys, const menu::Launch& l, const std::string& rom)
{
	const std::string log = sys.card() + "/logs/game.log";
	mkdir((sys.card() + "/logs").c_str(), 0755);
	profile(l.perf);
	std::ofstream("/run/banana/game.starting") << getpid() << "\n";
	const time_t began = time(nullptr);
	const double from = seconds();
	const pid_t pid = fork();
	if (pid == 0)
	{
		setsid();
		signal(SIGPIPE, SIG_DFL);
		setenv("BANANA_ROM", rom.c_str(), 1);
		setenv("BANANA_SYSTEM", l.system.c_str(), 1);
		const int out = open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (out >= 0) { dup2(out, 1); dup2(out, 2); if (out > 2) close(out); }
		execl("/bin/sh", "sh", "-c", l.command.c_str(), (char*)nullptr);
		_exit(127);
	}
	int status = 0;
	if (pid > 0)
	{
		// bananad pauses this process for a sleep, and doesn't dim or sleep by itself while it runs
		std::ofstream("/run/banana/game.pid.new") << pid << " " << startOf(pid) << "\n";
		rename("/run/banana/game.pid.new", "/run/banana/game.pid");
	}
	unlink("/run/banana/game.starting");
	while (pid > 0 && waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
	unlink("/run/banana/game.pid");
	profile("ui");
	woke = 0;
	if (pid < 0) return "The game couldn't be started";
	const double lasted = seconds() - from;
	if (lasted < 3 && !(WIFEXITED(status) && WEXITSTATUS(status) == 0))
		return "The game didn't start";
	sys.addPlayed(rom, (long)(time(nullptr) - began < 0 || time(nullptr) - began > 86400 ? lasted : time(nullptr) - began));
	// a DS game's saves as it left them, told to nds-saves
	if (l.system == "nds" || l.system == "petersgames")
	{
		menu::Job saves;
		saves.start({ sys.tool("nds-saves"), rom, "--played" });
		saves.finish();
	}
	return "";
}

static const char* env(const char* name, const char* otherwise)
{
	const char* v = getenv(name);
	return v && *v ? v : otherwise;
}

// the input devices there are now, by name: a different string when one came or went
static std::string inputNodes()
{
	std::vector<std::string> names;
	if (DIR* d = opendir("/dev/input"))
	{
		while (dirent* e = readdir(d))
			if (!strncmp(e->d_name, "event", 5)) names.push_back(e->d_name);
		closedir(d);
	}
	std::sort(names.begin(), names.end());
	std::string out;
	for (const std::string& n : names) out += n + " ";
	return out;
}

// Something that plays on both screens for so many seconds; skips: a button or a touch ends it early.
static void film(menu::Screen& screen, menu::Buttons& buttons, float length, bool skips, const std::function<void(float)>& draw, aurora::Canvas& top, aurora::Canvas& bottom)
{
	const double from = seconds();
	bool skip = false;
	while (!ending && !skip && seconds() - from < length)
	{
		if (!screen.busy())
		{
			draw((float)(seconds() - from));
			const uint32_t* const both[2] = { top.px.data(), bottom.px.data() };
			screen.show(both);
		}
		std::vector<pollfd> p;
		p.push_back({ screen.fd(), POLLIN, 0 });
		for (int f : buttons.fds()) p.push_back({ f, POLLIN, 0 });
		if (poll(p.data(), p.size(), 15) <= 0) continue;
		if (p[0].revents & POLLIN) screen.events();
		for (size_t i = 1; i < p.size(); i++)
			if (p[i].revents & POLLIN)
				buttons.read(p[i].fd, [&](const menu::Event& e) { if (skips && (e.type == menu::Event::Press || e.type == menu::Event::Start || e.type == menu::Event::Select || e.type == menu::Event::TouchDown)) skip = true; });
	}
}

// The start-up animation, once after a boot (not again when the menu was started a second time).
static void startUp(menu::Screen& screen, menu::Buttons& buttons, menu::Player& sound, const std::string& look, aurora::Canvas& top, aurora::Canvas& bottom)
{
	const char* const shown = "/run/banana/aurora-started";
	if (access(shown, F_OK) == 0) return;
	if (FILE* f = fopen(shown, "w")) fclose(f);
	aurora::useLook(look);
	aurora::Art art("/usr/share/banana/themes/aurora");
	sound.click("start");
	film(screen, buttons, aurora::START_SECONDS, true, [&](float t) { aurora::drawStart(art, top, bottom, t); }, top, bottom);
}

int main()
{
	// the power button's sleep (bananad) finds the menu by this name, and asks it to draw again with SIGUSR1
	prctl(PR_SET_NAME, "banana-ui", 0, 0, 0);
	struct sigaction sa = {};
	sa.sa_handler = onSignal;
	for (int s : { SIGTERM, SIGINT, SIGUSR1, SIGUSR2 }) sigaction(s, &sa, nullptr);

	menu::Screen screen;
	std::string err;
	for (int tries = 0; !screen.open(env("BANANA_TOP", "DSI-2"), err); tries++)
	{
		if (tries >= 100) { fprintf(stderr, "aurora-menu: %s\n", err.c_str()); return 1; }
		usleep(50000);
	}
	const std::string touch = env("BANANA_TOUCH", "fe5e0000.i2c");
	menu::System sys;
	const std::string data = sys.card();
	mkdir("/run/banana", 0755);
	glow::automatic = true;	// (the figures get simpler when this console is too slow for them)
	menu::Shell shell(sys, "/usr/share/banana/themes/aurora",
		{ "/data/roms/nds", "/data/roms/3ds", "/usr/share/aurora/games", "/run/sd2/roms/nds", "/run/sd2/roms/3ds" });
	menu::Buttons buttons;
	buttons.open(touch);
	aurora::Canvas top(screen.width(), screen.height()), bottom(screen.width(), screen.height());

	menu::Player sound("/usr/share/banana/themes/aurora/music");
	shell.media().speaker(&sound);
	menu::Ear ear;
	std::string music;
	auto loudness = [&] {	// (asked after a press only: Settings may have changed it)
		const std::string level = sys.setting("sounds", "on");
		const float quiet = level == "quiet" ? .4f : 1.f;
		sound.levels(level == "off" ? 0 : quiet, quiet);
		music = shell.music();
	};
	loudness();

	startUp(screen, buttons, sound, sys.setting("aurora_look", ""), top, bottom);

	shell.animate(true);
	bool dirty = true, hushed = false, heard = false, confirmed = false, touching = false, moving = false;
	int held = -1, minute = -1;
	double repeatAt = 0, rescanAt = seconds() + 5, pressedAt = seconds();
	menu::Touch hand = menu::Touch::None;
	std::string seen = inputNodes();	// what buttons.open last found there
	menu::Do what = menu::Do::Nothing;
	while (!ending)
	{
		const time_t wall = time(nullptr);
		if (wall / 60 != minute) { minute = wall / 60; dirty = true; }
		if (dirty && !screen.busy())
		{
			shell.draw(top, bottom, status());
			const uint32_t* const both[2] = { top.px.data(), bottom.px.data() };
			if (screen.show(both))
			{
				dirty = false;
				// the update's boot guard: a new system stays once the menu is up
				if (!confirmed) { if (FILE* f = fopen("/run/banana/boot-ok", "w")) fclose(f); confirmed = true; }
			}
		}
		std::vector<pollfd> p;
		p.push_back({ screen.fd(), POLLIN, 0 });
		for (int f : buttons.fds()) p.push_back({ f, POLLIN, 0 });
		if (poll(p.data(), p.size(), moving ? 8 : held >= 0 ? 30 : std::min(touching ? 100 : 500, shell.pace())) < 0 && errno != EINTR) break;
		const double now = seconds();
		if (woke) { woke = 0; screen.restore(); dirty = true; }
		if (p[0].revents & POLLIN) screen.events();
		bool gone = false;
		for (size_t i = 1; i < p.size(); i++)
		{
			if (p[i].revents & (POLLERR | POLLHUP)) gone = true;
			if (!(p[i].revents & POLLIN)) continue;
			buttons.read(p[i].fd, [&](const menu::Event& e)
			{
				// a button or a touch got here: the screen and the buttons work, so the trial's guard is let go
				if (!heard) { heard = true; unlink((data + "/menu.running").c_str()); }
				menu::Do d = menu::Do::Nothing;
				const float x = e.x * 640, y = e.y * 480;
				if (e.type == menu::Event::Press)
				{
					d = shell.key(e.key);
					hand = e.key == aurora::Key::B ? menu::Touch::Back : e.key == aurora::Key::A ? menu::Touch::Choose : menu::Touch::Key;
					if (e.key <= aurora::Key::Right) { held = (int)e.key; repeatAt = now + .35; }
				}
				else if (e.type == menu::Event::Release) { shell.release(e.key); if ((int)e.key == held) held = -1; }
				else if (e.type == menu::Event::Start) { d = shell.start(); hand = menu::Touch::Key; }
				else if (e.type == menu::Event::Select) { d = shell.select(); hand = shell.page() == menu::Shell::Home ? menu::Touch::Back : menu::Touch::Key; }
				else if (e.type == menu::Event::TouchDown) { touching = true; d = shell.touchDown(x, y, now); hand = menu::Touch::Finger; }
				else if (e.type == menu::Event::TouchMove) d = shell.touchMove(x, y, now);
				else { touching = false; d = shell.touchUp(x, y, now); }
				if (d != menu::Do::Nothing) what = d;
				pressedAt = now;
				dirty = true;
			});
		}
		if (held >= 0 && now >= repeatAt) { shell.key((aurora::Key)held); repeatAt = now + .09; dirty = true; pressedAt = now; }
		// a finger held still picks the tile up; the Wi-Fi page, updates and copies move on by themselves
		// (moving: the next picture is wanted as soon as this one is up)
		moving = shell.tick(now);
		if (moving || touching) dirty = true;
		// what that sounds like (a game's last click is heard out by release(), below)
		if (hand != menu::Touch::None) loudness();
		const menu::Ear::Heard h = ear.listen(shell, hand, what == menu::Do::Launch);
		hand = menu::Touch::None;
		// a call has the speakers to itself (aurora-near's: one program at a time can have them)
		const std::string bell = shell.talk().bell();
		const bool talking = shell.talk().talking();
		if (talking && !hushed) { shell.media().rest(); sound.release(); }
		hushed = talking;
		if (!talking)
		{
			if (!bell.empty()) sound.click(bell);
			else if (!h.click.empty()) sound.click(h.click, h.soft);
			if (h.newTune && !h.whole) sound.tune(shell.media().sounding() ? "" : h.tune);	// (not over your own music)
			sound.away(shell.page() != menu::Shell::Home && !shell.singing());
			sound.song(menu::songFor(shell, music, aurora::lookName(), now - pressedAt));
		}
		// a pad or touchscreen that came late or went away: a Bluetooth controller connects long after the menu
		// started, so the list of input devices is looked at every other second (not while a finger is down)
		bool changed = false;
		if (now >= rescanAt && !touching) { const std::string nodes = inputNodes(); changed = nodes != seen; seen = nodes; rescanAt = now + 2; }
		if (gone || changed) { buttons.open(touch); held = -1; shell.letGo(); }
		if (what == menu::Do::Launch)
		{
			what = menu::Do::Nothing;
			const std::string rom = shell.game();
			const menu::Launch l = sys.launch(rom);
			if (!l.problem.empty()) { sound.click("bump"); shell.say(l.problem); }
			else
			{
				shell.media().rest();
				while (screen.busy()) { pollfd f = { screen.fd(), POLLIN, 0 }; if (poll(&f, 1, 100) <= 0) break; screen.events(); }
				buttons.close();
				// (a 3DS game's own sound, from its file; every other game has a tune of ours)
				if (const auto own = menu::readGameSound(rom)) sound.jingle(own);
				else if (h.whole) sound.jingle(h.tune);
				sound.release();	// the game wants the speakers to itself
				screen.close();	// the game draws the panels itself
				const std::string why = play(sys, l, rom);
				for (int tries = 0; !screen.open(env("BANANA_TOP", "DSI-2"), err) && tries < 100; tries++) usleep(50000);
				if (screen.fd() < 0) { fprintf(stderr, "aurora-menu: after the game: %s\n", err.c_str()); return 1; }
				buttons.open(touch);
				held = -1; touching = false; pressedAt = seconds();
				shell.reload();
				ear = menu::Ear();
				if (!why.empty()) shell.say(why);
			}
			dirty = true;
			continue;
		}
		if (what == menu::Do::PowerOff || what == menu::Do::Restart) break;
	}
	shell.media().rest();
	shell.media().speaker(nullptr);
	if (!ending && (what == menu::Do::PowerOff || what == menu::Do::Restart))
	{
		aurora::Art art("/usr/share/banana/themes/aurora");
		sound.song("");
		sound.click("back");
		film(screen, buttons, aurora::STOP_SECONDS, false, [&](float t) { aurora::drawStop(art, top, bottom, t); }, top, bottom);
		sync();
		kill(1, what == menu::Do::PowerOff ? SIGUSR2 : SIGTERM);	// busybox init: powers off, or restarts
	}
	// going down: the screens stay dark until the system ends this program
	while (!ending) pause();
	return 0;
}
