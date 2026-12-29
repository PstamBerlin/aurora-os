// Starlight's own menu: the buttons, the d-pad, the left stick and the bottom touchscreen, read from the kernel (evdev).
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../aurora/home.h"

namespace menu {

struct Event
{
	enum Type { Press, Release, TouchDown, TouchMove, TouchUp, Start, Select } type;
	aurora::Key key = aurora::Key::A;
	float x = 0, y = 0;	// the touch, 0..1 across the bottom screen
};

class Buttons
{
public:
	~Buttons() { close(); }
	// bottomTouch: a part of the bottom touchscreen's device path ("fe5e0000.i2c")
	void open(const std::string& bottomTouch);
	void close();
	std::vector<int> fds() const;
	void read(int fd, const std::function<void(const Event&)>& sink);

private:
	struct Device
	{
		int fd = -1;
		bool touch = false, down = false, wasDown = false, moved = false;
		int x = 0, y = 0, minX = 0, maxX = 0, minY = 0, maxY = 0;
		int mid[2] = { 0, 0 }, half[2] = { 0, 0 }, held[2] = { 0, 0 };	// the stick: centre, half range, direction
		int hat[2] = { 0, 0 };
	};
	std::vector<Device> devices;
};

}
