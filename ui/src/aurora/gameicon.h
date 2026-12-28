// The little picture and name a DS or 3DS game file carries inside itself.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace aurora {

struct Picture
{
	int w = 0, h = 0;
	std::vector<uint32_t> px;	// 0xAARRGGBB
	bool empty() const { return px.empty(); }
};

struct GameInfo
{
	Picture icon;		// empty: the file has none we can read (an encrypted 3DS dump, a homebrew without one)
	std::string title;	// empty: the same
};

// .nds (the banner), .3dsx (its SMDH), .cci/.3ds/.cxi (the SMDH in an unencrypted ExeFS). Never throws: a short or
// odd file gives an empty GameInfo.
GameInfo readGameInfo(const std::string& path);

// one of the files in a 3DS game's ExeFS, "icon" or "banner", as it lies there; empty if there is none or it is encrypted
std::vector<uint8_t> readExefs(const std::string& path, const char* name);

}
