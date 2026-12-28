#include "panels.h"
#include <algorithm>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <vector>

namespace menu {

// a game may leave a picture plane turned, and that outlives the game: every plane upright again
void upright(int card)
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

bool findPanels(const std::string& top, Panels& out, std::string& err)
{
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
		std::vector<Panels::One> found;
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
		// the boot's early light-up may hold the display for a moment
		for (int t = 0; t < 100 && drmSetMaster(f) != 0; t++) usleep(10000);
		out.card = f;
		out.panel[0] = found[0]; out.panel[1] = found[1];
		return true;
	}
	return false;
}

}
