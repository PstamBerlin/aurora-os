// Chalkboard mini: Aurora OS's own browser, written here; the part that understands web pages is WebKit (WPE, the
// Debian package), as Chalkboard on a computer has Chromium inside it.
// This is its first step: one page, drawn by WebKit into plain memory (wpebackend-fdo's shared-memory buffers, no
// graphics chip needed), kept as a picture. That is what the build's check looks at, and what the handheld's two
// screens will be given next.
//   chalkboard-mini --shot <address> <picture.png> [width height]
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>
#include <glib.h>
#include <wayland-server.h>
#include <wpe/webkit.h>
#include <wpe/fdo.h>
#include <wpe/unstable/fdo-shm.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../ui/third_party/stb_image_write.h"

namespace {

struct Page
{
	wpe_view_backend_exportable_fdo* exportable = nullptr;
	GMainLoop* loop = nullptr;
	std::vector<uint32_t> pixels;	// the page as WebKit drew it last, 0xAARRGGBB
	int width = 0, height = 0, frames = 0;
	bool wantsFrame = false, loaded = false, failed = false;
	std::string out;
};

// WebKit has drawn the page: its picture is copied, and the buffer goes back at once
void drawn(void* data, wpe_fdo_shm_exported_buffer* buffer)
{
	Page* p = (Page*)data;
	wl_shm_buffer* shm = wpe_fdo_shm_exported_buffer_get_shm_buffer(buffer);
	const uint32_t format = wl_shm_buffer_get_format(shm);
	if (format == WL_SHM_FORMAT_ARGB8888 || format == WL_SHM_FORMAT_XRGB8888)
	{
		const int w = wl_shm_buffer_get_width(shm), h = wl_shm_buffer_get_height(shm), stride = wl_shm_buffer_get_stride(shm);
		wl_shm_buffer_begin_access(shm);
		const uint8_t* from = (const uint8_t*)wl_shm_buffer_get_data(shm);
		p->width = w; p->height = h;
		p->pixels.resize((size_t)w * h);
		for (int y = 0; y < h; y++) memcpy(&p->pixels[(size_t)y * w], from + (size_t)y * stride, (size_t)w * 4);
		wl_shm_buffer_end_access(shm);
		p->frames++;
	}
	wpe_view_backend_exportable_fdo_dispatch_release_shm_exported_buffer(p->exportable, buffer);
	p->wantsFrame = true;
}

// WebKit draws its next picture only after it is told the last one was shown
gboolean tick(gpointer data)
{
	Page* p = (Page*)data;
	if (p->wantsFrame) { p->wantsFrame = false; wpe_view_backend_exportable_fdo_dispatch_frame_complete(p->exportable); }
	return G_SOURCE_CONTINUE;
}

gboolean settle(gpointer data) { g_main_loop_quit(((Page*)data)->loop); return G_SOURCE_REMOVE; }
gboolean tooLong(gpointer data) { Page* p = (Page*)data; p->failed = true; fprintf(stderr, "chalkboard-mini: the page took too long\n"); g_main_loop_quit(p->loop); return G_SOURCE_REMOVE; }

void loading(WebKitWebView*, WebKitLoadEvent event, gpointer data)
{
	Page* p = (Page*)data;
	// (a little longer than "finished": the last picture comes after it)
	if (event == WEBKIT_LOAD_FINISHED && !p->loaded) { p->loaded = true; g_timeout_add(1500, settle, p); }
}
gboolean loadFailed(WebKitWebView*, WebKitLoadEvent, const char* uri, GError* error, gpointer data)
{
	Page* p = (Page*)data;
	p->failed = true;
	fprintf(stderr, "chalkboard-mini: %s: %s\n", uri, error ? error->message : "couldn't be loaded");
	g_main_loop_quit(p->loop);
	return FALSE;
}

}

int main(int argc, char** argv)
{
	if (argc < 4 || strcmp(argv[1], "--shot") != 0)
	{
		fprintf(stderr, "usage: chalkboard-mini --shot <address> <picture.png> [width height]\n");
		return 64;
	}
	const int width = argc > 5 ? atoi(argv[4]) : 640, height = argc > 5 ? atoi(argv[5]) : 480;
	Page page;
	page.out = argv[3];
	if (!wpe_loader_init("libWPEBackend-fdo-1.0.so.1") || !wpe_fdo_initialize_shm())
	{
		fprintf(stderr, "chalkboard-mini: WebKit's drawing backend couldn't start\n");
		return 1;
	}
	static wpe_view_backend_exportable_fdo_client client = {};
	client.export_shm_buffer = drawn;
	page.exportable = wpe_view_backend_exportable_fdo_create(&client, &page, (uint32_t)width, (uint32_t)height);
	WebKitWebViewBackend* backend = webkit_web_view_backend_new(wpe_view_backend_exportable_fdo_get_view_backend(page.exportable), nullptr, nullptr);
	WebKitWebView* view = WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW, "backend", backend, nullptr));
	page.loop = g_main_loop_new(nullptr, FALSE);
	g_signal_connect(view, "load-changed", G_CALLBACK(loading), &page);
	g_signal_connect(view, "load-failed", G_CALLBACK(loadFailed), &page);
	g_timeout_add(16, tick, &page);
	g_timeout_add_seconds(40, tooLong, &page);
	webkit_web_view_load_uri(view, argv[2]);
	g_main_loop_run(page.loop);

	if (page.failed || page.pixels.empty()) { fprintf(stderr, "chalkboard-mini: no picture of the page\n"); return 1; }
	std::vector<unsigned char> rgba(page.pixels.size() * 4);
	std::set<uint32_t> colours;
	for (size_t i = 0; i < page.pixels.size(); i++)
	{
		const uint32_t c = page.pixels[i];
		rgba[i * 4] = c >> 16; rgba[i * 4 + 1] = c >> 8; rgba[i * 4 + 2] = c; rgba[i * 4 + 3] = 255;
		if (colours.size() < 100000) colours.insert(c & 0xffffff);
	}
	if (!stbi_write_png(page.out.c_str(), page.width, page.height, 4, rgba.data(), page.width * 4))
	{ fprintf(stderr, "chalkboard-mini: %s couldn't be written\n", page.out.c_str()); return 1; }
	// (what the build's check reads: a blank page has one colour)
	printf("picture %dx%d frames %d colours %zu\n", page.width, page.height, page.frames, colours.size());
	return 0;
}
