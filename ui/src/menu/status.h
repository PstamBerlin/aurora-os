// What is along the top of the upper screen, as the console has it now: for the menu and for the one inside a game.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <dirent.h>
#include <fstream>
#include <string>
#include "../aurora/home.h"
#include "system.h"

namespace menu {

inline aurora::Status status()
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
	// how good the Wi-Fi is, as one to three bars: "wlan0: 0000   54.  -56.  -256 ..."
	std::ifstream air("/proc/net/wireless");
	for (std::string l; std::getline(air, l);)
	{
		const size_t colon = l.find(':');
		unsigned state = 0;
		float link = 0, dbm = 0;
		if (colon == std::string::npos || sscanf(l.c_str() + colon + 1, "%x %f %f", &state, &link, &dbm) != 3 || dbm >= 0) continue;
		s.wifi = dbm >= -58 ? 3 : dbm >= -70 ? 2 : 1;
	}
	return s;
}

}
