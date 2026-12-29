#include "buttons.h"
#include <cstdlib>
#include <cstring>
#include <climits>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace menu {

using aurora::Key;

static bool bit(const unsigned long* bits, int n) { return (bits[n / (8 * sizeof(long))] >> (n % (8 * sizeof(long)))) & 1; }

// the console's A is the east button, as on a Nintendo handheld
static bool map(int code, Key& k)
{
	switch (code)
	{
	case BTN_DPAD_LEFT: case KEY_LEFT: k = Key::Left; return true;
	case BTN_DPAD_RIGHT: case KEY_RIGHT: k = Key::Right; return true;
	case BTN_DPAD_UP: case KEY_UP: k = Key::Up; return true;
	case BTN_DPAD_DOWN: case KEY_DOWN: k = Key::Down; return true;
	case BTN_EAST: case KEY_ENTER: k = Key::A; return true;
	case BTN_SOUTH: case KEY_BACKSPACE: case KEY_ESC: k = Key::B; return true;
	case BTN_WEST: case KEY_Y: k = Key::Y; return true;
	case BTN_NORTH: case KEY_X: k = Key::X; return true;
	case BTN_TL: case BTN_TL2: case KEY_PAGEUP: k = Key::L; return true;
	case BTN_TR: case BTN_TR2: case KEY_PAGEDOWN: k = Key::R; return true;
	default: return false;
	}
}

void Buttons::open(const std::string& bottomTouch)
{
	close();
	DIR* d = opendir("/dev/input");
	if (!d) return;
	while (dirent* e = readdir(d))
	{
		if (strncmp(e->d_name, "event", 5)) continue;
		const int fd = ::open((std::string("/dev/input/") + e->d_name).c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0) continue;
		unsigned long keys[KEY_MAX / (8 * sizeof(long)) + 1] = {}, abs[ABS_MAX / (8 * sizeof(long)) + 1] = {};
		ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
		ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs), abs);
		Device dv;
		dv.fd = fd;
		const bool multi = bit(abs, ABS_MT_POSITION_X) && bit(abs, ABS_MT_POSITION_Y);
		if (multi || (bit(abs, ABS_X) && bit(abs, ABS_Y) && bit(keys, BTN_TOUCH)))
		{
			// only the bottom screen is touched: a touchscreen anywhere else is left alone
			char link[512], real[PATH_MAX];
			snprintf(link, sizeof link, "/sys/class/input/%s/device", e->d_name);
			if (!realpath(link, real) || std::string(real).find(bottomTouch) == std::string::npos) { ::close(fd); continue; }
			input_absinfo ax = {}, ay = {};
			ioctl(fd, EVIOCGABS(multi ? ABS_MT_POSITION_X : ABS_X), &ax);
			ioctl(fd, EVIOCGABS(multi ? ABS_MT_POSITION_Y : ABS_Y), &ay);
			dv.touch = true;
			dv.minX = ax.minimum; dv.maxX = ax.maximum; dv.minY = ay.minimum; dv.maxY = ay.maximum;
			// a second tap on the same spot sends no position, so start from where the finger last was
			input_absinfo px = {}, py = {};
			if (bit(abs, ABS_X) && bit(abs, ABS_Y) && ioctl(fd, EVIOCGABS(ABS_X), &px) == 0 && ioctl(fd, EVIOCGABS(ABS_Y), &py) == 0)
			{ dv.x = px.value; dv.y = py.value; }
		}
		else
		{
			bool useful = bit(abs, ABS_HAT0X) || bit(keys, BTN_START);
			Key k;
			for (int c = KEY_ESC; c < KEY_MAX && !useful; c++)
				if (bit(keys, c) && map(c, k)) useful = true;
			if (!useful) { ::close(fd); continue; }
			for (int a = 0; a < 2 && bit(abs, ABS_X) && bit(abs, ABS_Y); a++)
			{
				input_absinfo ai = {};
				if (ioctl(fd, EVIOCGABS(a ? ABS_Y : ABS_X), &ai) != 0 || ai.maximum - ai.minimum < 16) continue;
				dv.mid[a] = (ai.minimum + ai.maximum) / 2;
				dv.half[a] = (ai.maximum - ai.minimum) / 2;
			}
		}
		devices.push_back(dv);
	}
	closedir(d);
}

void Buttons::close()
{
	for (Device& d : devices) ::close(d.fd);
	devices.clear();
}

std::vector<int> Buttons::fds() const
{
	std::vector<int> out;
	for (const Device& d : devices) out.push_back(d.fd);
	return out;
}

void Buttons::read(int fd, const std::function<void(const Event&)>& sink)
{
	Device* dv = nullptr;
	for (Device& d : devices) if (d.fd == fd) dv = &d;
	if (!dv) return;
	// a direction of an axis (the hat or the stick) let go and the new one pressed
	auto turn = [&](int& held, int now, int axis)
	{
		if (now == held) return;
		if (held) sink({ Event::Release, axis ? (held < 0 ? Key::Up : Key::Down) : (held < 0 ? Key::Left : Key::Right), 0, 0 });
		if (now) sink({ Event::Press, axis ? (now < 0 ? Key::Up : Key::Down) : (now < 0 ? Key::Left : Key::Right), 0, 0 });
		held = now;
	};
	input_event ev[64];
	ssize_t n;
	while ((n = ::read(fd, ev, sizeof ev)) > 0)
		for (int i = 0; i < n / (int)sizeof(input_event); i++)
		{
			const input_event& e = ev[i];
			if (dv->touch)
			{
				if (e.type == EV_ABS && (e.code == ABS_MT_POSITION_X || e.code == ABS_X)) { dv->x = e.value; dv->moved = true; }
				else if (e.type == EV_ABS && (e.code == ABS_MT_POSITION_Y || e.code == ABS_Y)) { dv->y = e.value; dv->moved = true; }
				else if (e.type == EV_ABS && e.code == ABS_MT_TRACKING_ID && e.value < 0) dv->down = false;
				else if (e.type == EV_KEY && e.code == BTN_TOUCH) dv->down = e.value != 0;
				else if (e.type == EV_SYN && e.code == SYN_REPORT)
				{
					const float x = dv->maxX > dv->minX ? (float)(dv->x - dv->minX) / (dv->maxX - dv->minX) : 0;
					const float y = dv->maxY > dv->minY ? (float)(dv->y - dv->minY) / (dv->maxY - dv->minY) : 0;
					if (dv->down && !dv->wasDown) sink({ Event::TouchDown, Key::A, x, y });
					else if (dv->down && dv->moved) sink({ Event::TouchMove, Key::A, x, y });
					else if (!dv->down && dv->wasDown) sink({ Event::TouchUp, Key::A, x, y });
					dv->wasDown = dv->down;
					dv->moved = false;
				}
				continue;
			}
			Key k;
			if (e.type == EV_KEY && e.code == BTN_START && e.value == 1) sink({ Event::Start, Key::A, 0, 0 });
			else if (e.type == EV_KEY && e.code == BTN_SELECT && e.value == 1) sink({ Event::Select, Key::A, 0, 0 });
			else if (e.type == EV_KEY && e.value != 2 && map(e.code, k)) sink({ e.value ? Event::Press : Event::Release, k, 0, 0 });
			else if (e.type == EV_ABS && (e.code == ABS_HAT0X || e.code == ABS_HAT0Y))
			{
				const int a = e.code == ABS_HAT0Y;
				turn(dv->hat[a], e.value < 0 ? -1 : e.value > 0 ? 1 : 0, a);
			}
			else if (e.type == EV_ABS && (e.code == ABS_X || e.code == ABS_Y) && dv->half[e.code == ABS_Y])
			{
				// pressed past half way out, let go back under a third
				const int a = e.code == ABS_Y, v = e.value - dv->mid[a], far = abs(v);
				int now = dv->held[a];
				if (far * 2 > dv->half[a]) now = v < 0 ? -1 : 1;
				else if (far * 3 < dv->half[a]) now = 0;
				turn(dv->held[a], now, a);
			}
		}
}

}
