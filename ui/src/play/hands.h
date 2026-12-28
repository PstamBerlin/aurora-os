// The buttons, sticks and touchscreen for a game, read from the kernel (evdev): the console's own and every controller
// that is plugged in or paired, all of them one player.
#pragma once
#include <string>
#include <vector>
#include "core.h"

struct input_event;

namespace play {

class Hands
{
public:
	enum Ask { Nothing, Menu, Quit, Fast, Save, Load };	// F with another button, as in the other emulators
	~Hands() { close(); }
	// bottomTouch: a part of the bottom touchscreen's device path; rightStick: whether the console itself has one
	// (the RG DS Plus says it does, and what comes from there is noise)
	void open(const std::string& bottomTouch, bool rightStick);
	void close();
	Ask read(Pad& pad);	// what has happened since, and how everything is held now
	void forget();		// nothing is held (the menu was open)

private:
	struct Device
	{
		int fd = -1;
		bool touch = false, down = false, triggers = false;
		int x = 0, y = 0, minX = 0, maxX = 0, minY = 0, maxY = 0;
		uint16_t keys = 0, hat = 0, pulled = 0;
		int mid[4] = { 0, 0, 0, 0 }, half[4] = { 0, 0, 0, 0 };
		int16_t stick[4] = { 0, 0, 0, 0 };
	};
	std::vector<Device> devices;
	std::string bottom;
	bool own = true, f = false;
	uint16_t eaten = 0;	// buttons that were a shortcut: not the game's until they are let go
	long long looked = 0;
	int there = 0;
	static int count();
	Ask take(Device& d, const input_event& e);
};

}
