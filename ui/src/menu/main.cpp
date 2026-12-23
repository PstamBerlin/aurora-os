// Aurora OS's own menu (aurora-menu), written for this handheld: the home screen of DS and 3DS games. It is on trial:
// banana-ui-session starts it only when the card has an empty file banana/try-aurora, and goes back to the old menu
// when it ends with anything but 0. Exit codes: 0 the handheld is going down, 10 "Old menu", 1 it couldn't start.
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <dirent.h>
#include <fstream>
#include <poll.h>
#include <sys/prctl.h>
#include <unistd.h>
#include "buttons.h"
#include "screen.h"
#include "shell.h"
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

static std::string firstLine(const std::string& path)
{
	std::ifstream f(path);
	std::string l;
	std::getline(f, l);
	return l;
}

static aurora::Status status()
{
	aurora::Status s;
	char text[32];
	const time_t now = time(nullptr);
	tm t = {};
	localtime_r(&now, &t);
	strftime(text, sizeof text, "%a %d %b", &t); s.date = text;
	strftime(text, sizeof text, "%H:%M", &t); s.clock = text;
	if (DIR* d = opendir("/sys/class/power_supply"))
	{
		while (dirent* e = readdir(d))
		{
			const std::string dir = std::string("/sys/class/power_supply/") + e->d_name + "/";
			if (e->d_name[0] == '.' || firstLine(dir + "type") != "Battery") continue;
			const std::string left = firstLine(dir + "capacity");
			if (left.empty()) continue;
			s.battery = atoi(left.c_str());
			s.charging = firstLine(dir + "status") == "Charging";
		}
		closedir(d);
	}
	return s;
}

static const char* env(const char* name, const char* otherwise)
{
	const char* v = getenv(name);
	return v && *v ? v : otherwise;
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
	const std::string data = "/data/banana", touch = env("BANANA_TOUCH", "fe5e0000.i2c");
	menu::Shell shell("/usr/share/banana/themes/aurora", data + "/aurora-home.txt",
		menu::games({ "/data/roms/nds", "/data/roms/3ds", "/data/roms/petersgames" }, data));
	menu::Buttons buttons;
	buttons.open(touch);
	aurora::Canvas top(screen.width(), screen.height()), bottom(screen.width(), screen.height());

	bool dirty = true, heard = false, confirmed = false, touching = false;
	int held = -1, minute = -1;
	double repeatAt = 0, rescanAt = seconds() + 5;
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
		if (poll(p.data(), p.size(), held >= 0 ? 30 : touching ? 100 : 500) < 0 && errno != EINTR) break;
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
				if (!heard) { heard = true; unlink((data + "/try-aurora.running").c_str()); }
				menu::Do d = menu::Do::Nothing;
				const float x = e.x * 640, y = e.y * 480;
				if (e.type == menu::Event::Press)
				{
					d = shell.key(e.key);
					if (e.key <= aurora::Key::Right) { held = (int)e.key; repeatAt = now + .35; }
				}
				else if (e.type == menu::Event::Release) { if ((int)e.key == held) held = -1; }
				else if (e.type == menu::Event::Start) shell.start();
				else if (e.type == menu::Event::TouchDown) { touching = true; d = shell.touchDown(x, y, now); }
				else if (e.type == menu::Event::TouchMove) d = shell.touchMove(x, y, now);
				else { touching = false; d = shell.touchUp(x, y, now); }
				if (d != menu::Do::Nothing) what = d;
				dirty = true;
			});
		}
		if (held >= 0 && now >= repeatAt) { shell.key((aurora::Key)held); repeatAt = now + .09; dirty = true; }
		// a finger held still picks the tile up, with no event to say so
		shell.tick(now);
		if (touching) dirty = true;
		// a pad or touchscreen that came late or went away
		if (gone || (buttons.fds().empty() && now >= rescanAt)) { buttons.open(touch); held = -1; rescanAt = now + 5; }
		if (what == menu::Do::OldMenu) return 10;
		if (what == menu::Do::PowerOff) { sync(); kill(1, SIGUSR2); break; }	// busybox init powers off
		if (what == menu::Do::Restart) { sync(); kill(1, SIGTERM); break; }	// and restarts
	}
	// going down: the screens stay as they are until the system ends this program
	while (!ending) pause();
	return 0;
}
