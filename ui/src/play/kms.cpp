// The console's two panels for a game: each has its own chain of buffers from the graphics chip (GBM), one OpenGL context
// draws for both.
#include "picture.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl31.h>
#include <cstdio>
#include <drm_fourcc.h>
#include <gbm.h>
#include <poll.h>
#include <unistd.h>
#include "../menu/panels.h"

namespace play {

static const uint32_t XRGB = GBM_FORMAT_XRGB8888;

class Console : public Screens
{
public:
	explicit Console(const std::string& top) : top(top) {}
	~Console() override { close(); }

	bool open(std::string& err) override
	{
		if (!menu::findPanels(top, found, err)) return false;
		w = found.panel[0].mode.hdisplay; h = found.panel[0].mode.vdisplay;
		menu::upright(found.card);
		device = gbm_create_device(found.card);
		if (!device) { err = "no GBM on the display"; return false; }
		auto getDisplay = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
		display = getDisplay ? getDisplay(EGL_PLATFORM_GBM_KHR, device, nullptr) : eglGetDisplay((EGLNativeDisplayType)device);
		if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) { err = "no EGL"; return false; }
		eglBindAPI(EGL_OPENGL_ES_API);
		const EGLint want[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE };
		EGLConfig all[64], config = nullptr;
		EGLint n = 0;
		eglChooseConfig(display, want, all, 64, &n);
		for (int i = 0; i < n && !config; i++)
		{
			EGLint format = 0;
			if (eglGetConfigAttrib(display, all[i], EGL_NATIVE_VISUAL_ID, &format) && (uint32_t)format == XRGB) config = all[i];
		}
		if (!config) { err = "EGL has no picture format for the panels"; return false; }
		const EGLint version[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE };
		context = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
		if (context == EGL_NO_CONTEXT) { err = "no OpenGL ES 3.1"; return false; }
		for (Panel& p : panel)
		{
			p.chain = gbm_surface_create(device, w, h, XRGB, GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING);
			if (p.chain) p.surface = eglCreateWindowSurface(display, config, (EGLNativeWindowType)p.chain, nullptr);
			if (!p.chain || p.surface == EGL_NO_SURFACE) { err = "no buffers for the panels"; return false; }
		}
		return eglMakeCurrent(display, panel[0].surface, panel[0].surface, context);
	}

	void to(int i) override
	{
		if (i != now) { eglMakeCurrent(display, panel[i].surface, panel[i].surface, context); now = i; }
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}

	void flip() override
	{
		// the pictures handed over last go on the glass first: a chain has no more than one waiting
		while (pending > 0)
		{
			pollfd p = { found.card, POLLIN, 0 };
			if (poll(&p, 1, 200) <= 0) { pending = 0; break; }	// (a sleep swallowed the answer)
			drmEventContext ev = {};
			ev.version = 2;
			ev.page_flip_handler = [](int, unsigned, unsigned, unsigned, void* data) { --*(int*)data; };
			drmHandleEvent(found.card, &ev);
		}
		for (int i = 0; i < 2; i++)
		{
			Panel& p = panel[i];
			to(i);
			eglSwapBuffers(display, p.surface);
			gbm_bo* next = gbm_surface_lock_front_buffer(p.chain);
			if (!next) continue;
			const uint32_t fb = picture(next);
			if (p.lit && drmModePageFlip(found.card, found.panel[i].crtc, fb, DRM_MODE_PAGE_FLIP_EVENT, &pending) == 0) pending++;
			else
			{
				if (p.lit) drmSetMaster(found.card);	// (after a sleep, or something else had the display)
				p.lit = drmModeSetCrtc(found.card, found.panel[i].crtc, fb, 0, 0, &found.panel[i].connector, 1, &found.panel[i].mode) == 0;
			}
			// the one before is on the glass until this flip is done: only the one before that is free
			if (p.old) gbm_surface_release_buffer(p.chain, p.old);
			p.old = p.shown;
			p.shown = next;
		}
	}

	void close() override
	{
		if (display != EGL_NO_DISPLAY) eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		for (Panel& p : panel)
		{
			if (p.old) gbm_surface_release_buffer(p.chain, p.old);
			if (p.shown) gbm_surface_release_buffer(p.chain, p.shown);
			if (p.surface != EGL_NO_SURFACE) eglDestroySurface(display, p.surface);
			if (p.chain) gbm_surface_destroy(p.chain);
			p = Panel();
		}
		if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
		if (display != EGL_NO_DISPLAY) eglTerminate(display);
		if (device) gbm_device_destroy(device);
		if (found.card >= 0) ::close(found.card);
		context = EGL_NO_CONTEXT; display = EGL_NO_DISPLAY; device = nullptr; found = menu::Panels(); pending = 0; now = 0;
	}

private:
	struct Panel { gbm_surface* chain = nullptr; EGLSurface surface = EGL_NO_SURFACE; gbm_bo *shown = nullptr, *old = nullptr; bool lit = false; };
	const std::string top;
	menu::Panels found;
	gbm_device* device = nullptr;
	EGLDisplay display = EGL_NO_DISPLAY;
	EGLContext context = EGL_NO_CONTEXT;
	Panel panel[2];
	int pending = 0, now = 0;

	uint32_t picture(gbm_bo* bo)	// the kernel's number for a buffer, made once and gone with it
	{
		if (void* kept = gbm_bo_get_user_data(bo)) return (uint32_t)(uintptr_t)kept;
		uint32_t handles[4] = { gbm_bo_get_handle(bo).u32 }, pitches[4] = { gbm_bo_get_stride(bo) }, offsets[4] = { 0 }, fb = 0;
		uint64_t kinds[4] = { gbm_bo_get_modifier(bo) };
		const bool named = kinds[0] != DRM_FORMAT_MOD_INVALID && drmModeAddFB2WithModifiers(found.card, w, h, XRGB, handles, pitches, offsets, kinds, &fb, DRM_MODE_FB_MODIFIERS) == 0;
		if (!named && drmModeAddFB2(found.card, w, h, XRGB, handles, pitches, offsets, &fb, 0) != 0) perror("aurora-play: a panel's buffer");
		gbm_bo_set_user_data(bo, (void*)(uintptr_t)fb, [](gbm_bo* b, void* kept) { drmModeRmFB(gbm_device_get_fd(gbm_bo_get_device(b)), (uint32_t)(uintptr_t)kept); });
		return fb;
	}
};

Screens* consoleScreens(const std::string& top) { return new Console(top); }

}
