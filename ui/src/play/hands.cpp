#include "hands.h"
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "../../third_party/libretro.h"

namespace play {

static bool bit(const unsigned long* bits, int n) { return bits[n / (8 * sizeof(long))] >> (n % (8 * sizeof(long))) & 1; }
static uint16_t key(int id) { return (uint16_t)(1u << id); }
static long long seconds() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec; }

// (A is the east button, as on the 3DS itself. The clicks of the sticks are left out: the core has its own uses for them)
static uint16_t button(int code)
{
	switch (code)
	{
	case BTN_EAST: return key(RETRO_DEVICE_ID_JOYPAD_A);
	case BTN_SOUTH: return key(RETRO_DEVICE_ID_JOYPAD_B);
	case BTN_NORTH: return key(RETRO_DEVICE_ID_JOYPAD_X);
	case BTN_WEST: return key(RETRO_DEVICE_ID_JOYPAD_Y);
	case BTN_TL: return key(RETRO_DEVICE_ID_JOYPAD_L);
	case BTN_TR: return key(RETRO_DEVICE_ID_JOYPAD_R);
	case BTN_TL2: return key(RETRO_DEVICE_ID_JOYPAD_L2);
	case BTN_TR2: return key(RETRO_DEVICE_ID_JOYPAD_R2);
	case BTN_SELECT: return key(RETRO_DEVICE_ID_JOYPAD_SELECT);
	case BTN_START: return key(RETRO_DEVICE_ID_JOYPAD_START);
	case BTN_DPAD_UP: return key(RETRO_DEVICE_ID_JOYPAD_UP);
	case BTN_DPAD_DOWN: return key(RETRO_DEVICE_ID_JOYPAD_DOWN);
	case BTN_DPAD_LEFT: return key(RETRO_DEVICE_ID_JOYPAD_LEFT);
	case BTN_DPAD_RIGHT: return key(RETRO_DEVICE_ID_JOYPAD_RIGHT);
	}
	return 0;
}

int Hands::count()
{
	int n = 0;
	if (DIR* d = opendir("/dev/input"))
	{
		while (dirent* e = readdir(d)) n += !strncmp(e->d_name, "event", 5);
		closedir(d);
	}
	return n;
}

void Hands::open(const std::string& bottomTouch, bool rightStick)
{
	close();
	bottom = bottomTouch;
	own = rightStick;
	there = count();
	looked = seconds();
	DIR* dir = opendir("/dev/input");
	if (!dir) return;
	while (dirent* e = readdir(dir))
	{
		if (strncmp(e->d_name, "event", 5)) continue;
		const int fd = ::open((std::string("/dev/input/") + e->d_name).c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0) continue;
		unsigned long keys[KEY_MAX / (8 * sizeof(long)) + 1] = {}, abs[ABS_MAX / (8 * sizeof(long)) + 1] = {};
		ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
		ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs), abs);
		Device d;
		d.fd = fd;
		char link[512], real[PATH_MAX] = "";
		snprintf(link, sizeof link, "/sys/class/input/%s/device", e->d_name);
		if (!realpath(link, real)) real[0] = 0;
		if (bit(abs, ABS_MT_POSITION_X) && !bit(keys, BTN_SOUTH))
		{
			// only the bottom screen is touched: a touchscreen anywhere else is left alone
			input_absinfo ax = {}, ay = {};
			if (!strstr(real, bottom.c_str()) || ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &ax) || ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay)) { ::close(fd); continue; }
			d.touch = true;
			d.minX = ax.minimum; d.maxX = ax.maximum; d.minY = ay.minimum; d.maxY = ay.maximum;
			input_absinfo px = {}, py = {};	// (a second tap on the same spot sends no position)
			if (bit(abs, ABS_X) && !ioctl(fd, EVIOCGABS(ABS_X), &px) && !ioctl(fd, EVIOCGABS(ABS_Y), &py)) { d.x = px.value; d.y = py.value; }
		}
		else if (bit(keys, BTN_SOUTH) || bit(keys, BTN_DPAD_UP) || bit(keys, BTN_MODE))
		{
			const bool built = strstr(real, "/platform/") && !strstr(real, "usb") && !strstr(real, "bluetooth") && !strstr(real, "uhid");
			static const int axis[4] = { ABS_X, ABS_Y, ABS_RX, ABS_RY };
			for (int i = 0; i < 4; i++)
			{
				input_absinfo a = {};
				if ((i >= 2 && built && !own) || !bit(abs, axis[i]) || ioctl(fd, EVIOCGABS(axis[i]), &a) || a.maximum - a.minimum < 16) continue;
				d.mid[i] = (a.minimum + a.maximum) / 2;
				d.half[i] = (a.maximum - a.minimum) / 2;
			}
			d.triggers = bit(abs, ABS_Z) && bit(abs, ABS_RZ) && !bit(keys, BTN_TL2);
			if (d.triggers)
			{
				input_absinfo a = {};
				if (!ioctl(fd, EVIOCGABS(ABS_Z), &a)) d.maxX = a.maximum;
				if (!ioctl(fd, EVIOCGABS(ABS_RZ), &a)) d.maxY = a.maximum;
			}
		}
		else { ::close(fd); continue; }
		devices.push_back(d);
	}
	closedir(dir);
}

void Hands::close()
{
	for (Device& d : devices) ::close(d.fd);
	devices.clear();
	f = false;
	eaten = 0;
}

void Hands::forget()
{
	for (Device& d : devices)
	{
		input_event e[64];
		while (::read(d.fd, e, sizeof e) > 0) {}
		d.keys = d.hat = d.pulled = 0;
		d.down = false;
		for (int16_t& s : d.stick) s = 0;
	}
	f = false;
	eaten = 0;
}

Hands::Ask Hands::take(Device& d, const input_event& e)
{
	if (d.touch)
	{
		if (e.type == EV_ABS && e.code == ABS_MT_POSITION_X) d.x = e.value;
		else if (e.type == EV_ABS && e.code == ABS_MT_POSITION_Y) d.y = e.value;
		else if (e.type == EV_ABS && e.code == ABS_MT_TRACKING_ID) d.down = e.value >= 0;
		else if (e.type == EV_KEY && e.code == BTN_TOUCH) d.down = e.value != 0;
		return Nothing;
	}
	if (e.type == EV_ABS)
	{
		auto pair = [&](int less, int more) { d.hat &= (uint16_t)~(key(less) | key(more)); if (e.value) d.hat |= key(e.value < 0 ? less : more); };
		auto stick = [&](int i) { if (d.half[i]) d.stick[i] = (int16_t)std::max(-32767ll, std::min(32767ll, (e.value - d.mid[i]) * 32767ll / d.half[i])); };
		auto pull = [&](int id, int most) { d.pulled &= (uint16_t)~key(id); if (e.value * 3 > most) d.pulled |= key(id); };
		switch (e.code)
		{
		case ABS_HAT0X: pair(RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_RIGHT); break;
		case ABS_HAT0Y: pair(RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN); break;
		case ABS_X: stick(0); break;
		case ABS_Y: stick(1); break;
		case ABS_RX: stick(2); break;
		case ABS_RY: stick(3); break;
		case ABS_Z: if (d.triggers) pull(RETRO_DEVICE_ID_JOYPAD_L2, d.maxX); break;
		case ABS_RZ: if (d.triggers) pull(RETRO_DEVICE_ID_JOYPAD_R2, d.maxY); break;
		}
		return Nothing;
	}
	if (e.type != EV_KEY || e.value == 2) return Nothing;
	if (e.code == BTN_MODE) { f = e.value != 0; return Nothing; }
	const uint16_t k = button(e.code);
	if (!k) return Nothing;
	if (!e.value) { d.keys &= (uint16_t)~k; eaten &= (uint16_t)~k; return Nothing; }
	d.keys |= k;
	if (!f) return Nothing;
	eaten |= k;
	switch (e.code)
	{
	case BTN_NORTH: return Menu;
	case BTN_START: return Quit;
	case BTN_TR2: return Fast;
	case BTN_TL: return Load;
	case BTN_TR: return Save;
	}
	return Nothing;
}

Hands::Ask Hands::read(Pad& pad)
{
	if (seconds() - looked >= 2)	// a controller that came or went
	{
		looked = seconds();
		if (count() != there) open(std::string(bottom), own);
	}
	Ask ask = Nothing;
	pad = Pad();
	for (Device& d : devices)
	{
		input_event e[64];
		ssize_t n;
		while ((n = ::read(d.fd, e, sizeof e)) > 0)
			for (int i = 0; i < n / (int)sizeof *e; i++)
				if (const Ask a = take(d, e[i])) ask = a;
		if (d.touch)
		{
			if (!d.down || d.maxX <= d.minX || d.maxY <= d.minY) continue;
			pad.touch = true;
			pad.x = (float)(d.x - d.minX) / (d.maxX - d.minX);
			pad.y = (float)(d.y - d.minY) / (d.maxY - d.minY);
			continue;
		}
		pad.keys |= d.keys | d.hat | d.pulled;
		for (int i = 0; i < 4; i++) if (abs(d.stick[i]) > abs(pad.stick[i])) pad.stick[i] = d.stick[i];	// (whoever pushes most)
	}
	pad.keys &= (uint16_t)~eaten;
	return ask;
}

}
