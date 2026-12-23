// Aurora OS's own menu: both panels through the kernel's display interface (KMS), no compositor and no GPU. Each panel
// has two buffers; show() fills the hidden one and flips to it.
#pragma once
#include <cstdint>
#include <string>

namespace menu {

class Screen
{
public:
	~Screen() { close(); }
	// the display with two connected panels of top's connector type; top ("DSI-2") is the upper one
	bool open(const std::string& top, std::string& err);
	void close();	// the display let go of, for a game
	int width() const { return W; }
	int height() const { return H; }
	// both canvases (top, bottom: width() x height() words each) onto the panels; false while a flip is still pending
	bool show(const uint32_t* const canvas[2]);
	int fd() const { return card; }
	bool busy() const { return pending > 0; }
	void events();		// the flips that finished
	void restore();		// after a sleep: the pictures put up again

private:
	struct Buffer { uint32_t handle = 0, fb = 0, pitch = 0; uint64_t size = 0; uint8_t* map = nullptr; };
	struct Panel { uint32_t connector = 0, crtc = 0; uint8_t mode[68]; Buffer buffer[2]; int front = 0; };
	int card = -1, W = 0, H = 0, pending = 0;
	Panel panel[2];
	bool make(Buffer& b);
	bool set(int i);
};

}
