#include "screen.h"
#include <cstdio>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>
#include "panels.h"

namespace menu {

static_assert(sizeof(drmModeModeInfo) == 68, "mode size");

static void flipped(int, unsigned, unsigned, unsigned, void* data)
{
	int* pending = (int*)data;
	if (*pending > 0) (*pending)--;
}

bool Screen::make(Buffer& b)
{
	drm_mode_create_dumb c = {};
	c.width = W; c.height = H; c.bpp = 32;
	if (drmIoctl(card, DRM_IOCTL_MODE_CREATE_DUMB, &c)) return false;
	b.handle = c.handle; b.pitch = c.pitch; b.size = c.size;
	uint32_t handles[4] = { b.handle }, pitches[4] = { b.pitch }, offsets[4] = { 0 };
	if (drmModeAddFB2(card, W, H, 0x34325258 /* XR24 */, handles, pitches, offsets, &b.fb, 0)) return false;
	drm_mode_map_dumb m = {};
	m.handle = b.handle;
	if (drmIoctl(card, DRM_IOCTL_MODE_MAP_DUMB, &m)) return false;
	void* p = mmap(nullptr, b.size, PROT_READ | PROT_WRITE, MAP_SHARED, card, m.offset);
	if (p == MAP_FAILED) return false;
	b.map = (uint8_t*)p;
	memset(b.map, 0, b.size);
	return true;
}

bool Screen::set(int i)
{
	Panel& p = panel[i];
	return drmModeSetCrtc(card, p.crtc, p.buffer[p.front].fb, 0, 0, &p.connector, 1, (drmModeModeInfo*)p.mode) == 0;
}

bool Screen::open(const std::string& top, std::string& err)
{
	close();
	Panels found;
	if (!findPanels(top, found, err)) return false;
	card = found.card;
	W = found.panel[0].mode.hdisplay; H = found.panel[0].mode.vdisplay;
	for (int i = 0; i < 2; i++)
	{
		panel[i] = Panel();
		panel[i].connector = found.panel[i].connector; panel[i].crtc = found.panel[i].crtc;
		memcpy(panel[i].mode, &found.panel[i].mode, sizeof panel[i].mode);
		if (!make(panel[i].buffer[0]) || !make(panel[i].buffer[1])) { err = "can't make the screen buffers"; close(); return false; }
	}
	restore();
	return true;
}

void Screen::restore()
{
	if (card < 0) return;
	drmSetMaster(card);
	upright(card);
	for (int i = 0; i < 2; i++)
		if (!set(i)) perror("aurora-menu: the panel");
	pending = 0;
}

bool Screen::show(const uint32_t* const canvas[2])
{
	if (card < 0 || pending) return false;
	for (int i = 0; i < 2; i++)
	{
		Panel& p = panel[i];
		const int back = p.front ^ 1;
		Buffer& b = p.buffer[back];
		for (int y = 0; y < H; y++)
			memcpy(b.map + (size_t)y * b.pitch, canvas[i] + (size_t)y * W, (size_t)W * 4);
		p.front = back;
		if (drmModePageFlip(card, p.crtc, b.fb, DRM_MODE_PAGE_FLIP_EVENT, &pending) == 0) pending++;
		else
		{
			drmSetMaster(card);
			if (!set(i)) perror("aurora-menu: the panel");
		}
	}
	return true;
}

void Screen::events()
{
	if (card < 0) return;
	drmEventContext ev = {};
	ev.version = 2;
	ev.page_flip_handler = flipped;
	drmHandleEvent(card, &ev);
}

void Screen::close()
{
	if (card < 0) return;
	for (Panel& p : panel)
		for (Buffer& b : p.buffer)
		{
			if (b.map) munmap(b.map, b.size);
			if (b.fb) drmModeRmFB(card, b.fb);
			if (b.handle) { drm_mode_destroy_dumb d = {}; d.handle = b.handle; drmIoctl(card, DRM_IOCTL_MODE_DESTROY_DUMB, &d); }
			b = Buffer();
		}
	::close(card);
	card = -1;
	pending = 0;
}

}
