#include "screen.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>
#include <xf86drm.h>
#include <xf86drmMode.h>

namespace menu {

static_assert(sizeof(drmModeModeInfo) == 68, "mode size");

static void flipped(int, unsigned, unsigned, unsigned, void* data)
{
	int* pending = (int*)data;
	if (*pending > 0) (*pending)--;
}

// a game may leave a picture plane turned, and that outlives the game: every plane upright again
static void upright(int card)
{
	drmSetClientCap(card, DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1);
	drmModePlaneRes* planes = drmModeGetPlaneResources(card);
	for (uint32_t j = 0; planes && j < planes->count_planes; j++)
		if (drmModeObjectProperties* all = drmModeObjectGetProperties(card, planes->planes[j], DRM_MODE_OBJECT_PLANE))
		{
			for (uint32_t i = 0; i < all->count_props; i++)
				if (drmModePropertyRes* p = drmModeGetProperty(card, all->props[i]))
				{
					if (!strcmp(p->name, "rotation") && all->prop_values[i] != DRM_MODE_ROTATE_0)
						drmModeObjectSetProperty(card, planes->planes[j], DRM_MODE_OBJECT_PLANE, p->prop_id, DRM_MODE_ROTATE_0);
					drmModeFreeProperty(p);
				}
			drmModeFreeObjectProperties(all);
		}
	drmModeFreePlaneResources(planes);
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
	std::vector<std::string> cards;
	if (DIR* d = opendir("/dev/dri"))
	{
		while (dirent* e = readdir(d))
			if (!strncmp(e->d_name, "card", 4)) cards.push_back(std::string("/dev/dri/") + e->d_name);
		closedir(d);
	}
	std::sort(cards.begin(), cards.end());
	const std::string type = top.substr(0, top.find('-'));
	err = "no display with two connected " + type + " panels";
	for (const std::string& path : cards)
	{
		int f = ::open(path.c_str(), O_RDWR | O_CLOEXEC);
		if (f < 0) continue;
		drmModeRes* res = drmModeGetResources(f);
		if (!res) { ::close(f); continue; }
		struct Found { uint32_t connector, crtc; drmModeModeInfo mode; bool top; };
		std::vector<Found> found;
		for (int i = 0; i < res->count_connectors && found.size() < 2; i++)
		{
			drmModeConnector* c = drmModeGetConnector(f, res->connectors[i]);
			if (!c) continue;
			const char* kind = drmModeGetConnectorTypeName(c->connector_type);
			if (kind && type == kind && c->connection == DRM_MODE_CONNECTED && c->count_modes > 0)
			{
				drmModeModeInfo mode = c->modes[0];
				for (int m = 0; m < c->count_modes; m++)
					if (c->modes[m].type & DRM_MODE_TYPE_PREFERRED) { mode = c->modes[m]; break; }
				// a picture pipe this panel can use and the other one doesn't have
				uint32_t crtc = 0;
				for (int e = 0; e < c->count_encoders && !crtc; e++)
				{
					drmModeEncoder* enc = drmModeGetEncoder(f, c->encoders[e]);
					if (!enc) continue;
					for (int k = 0; k < res->count_crtcs && !crtc; k++)
						if ((enc->possible_crtcs & (1u << k)) && (found.empty() || found[0].crtc != res->crtcs[k]))
							crtc = res->crtcs[k];
					drmModeFreeEncoder(enc);
				}
				const std::string name = std::string(kind) + "-" + std::to_string(c->connector_type_id);
				if (crtc) found.push_back({ c->connector_id, crtc, mode, name == top });
			}
			drmModeFreeConnector(c);
		}
		drmModeFreeResources(res);
		if (found.size() < 2 || found[0].mode.hdisplay != found[1].mode.hdisplay || found[0].mode.vdisplay != found[1].mode.vdisplay)
		{
			::close(f);
			continue;
		}
		if (found[1].top || (!found[0].top && !found[1].top)) std::swap(found[0], found[1]);
		card = f;
		// the boot's early light-up may hold the display for a moment
		for (int t = 0; t < 100 && drmSetMaster(card) != 0; t++) usleep(10000);
		W = found[0].mode.hdisplay; H = found[0].mode.vdisplay;
		for (int i = 0; i < 2; i++)
		{
			panel[i] = Panel();
			panel[i].connector = found[i].connector; panel[i].crtc = found[i].crtc;
			memcpy(panel[i].mode, &found[i].mode, sizeof panel[i].mode);
			if (!make(panel[i].buffer[0]) || !make(panel[i].buffer[1])) { err = "can't make the screen buffers"; close(); return false; }
		}
		restore();
		return true;
	}
	return false;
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
