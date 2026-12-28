// The console's two panels, found through the kernel's display interface: for the menu's pictures (screen.cpp) and for a
// game's (src/play/kms.cpp).
#pragma once
#include <cstdint>
#include <string>
#include <xf86drm.h>
#include <xf86drmMode.h>

namespace menu {

struct Panels
{
	struct One { uint32_t connector, crtc; drmModeModeInfo mode; bool top; };
	int card = -1;		// open and ours to draw on; whoever asked closes it
	One panel[2] = {};	// the upper one, the lower one
};
// the display with two connected panels of top's connector type and one size; top ("DSI-2") is the upper one
bool findPanels(const std::string& top, Panels& out, std::string& err);
void upright(int card);

}
