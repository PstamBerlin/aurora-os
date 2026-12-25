// Aurora OS's 3DS player: runs a 3DS emulator core (libretro, Azahar) for one game, puts its two screens on the two
// panels with the GPU, plays its sound, reads buttons and the bottom touch screen, and shows the pause menu (pause.h).
//   aurora-3ds-play <core.so> <game>
// F (or START with SELECT) opens the pause menu. Exit 0: the player quit. 1: it couldn't run the game.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <alsa/asoundlib.h>
#include <algorithm>
#include <cerrno>
#include <climits>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <fstream>
#include <gbm.h>
#include <linux/input.h>
#include <map>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include "pause.h"
#include "../menu/system.h"
#include "../../third_party/libretro.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "../../third_party/stb_image.h"

static volatile sig_atomic_t stop = 0, woke = 0;
static void onStop(int) { stop = 1; }
static void onWake(int) { woke = 1; }

static const char* env(const char* name, const char* otherwise)
{
	const char* v = getenv(name);
	return v && *v ? v : otherwise;
}

// --- the two panels: one picture surface each, flipped to when drawn ----------------------------------------------

struct Panel
{
	uint32_t connector = 0, crtc = 0;
	drmModeModeInfo mode = {};
	gbm_surface* surface = nullptr;
	EGLSurface egl = EGL_NO_SURFACE;
	gbm_bo *shown = nullptr, *next = nullptr;
	bool set = false;
};
static int card = -1, pending = 0;
static gbm_device* gbm = nullptr;
static EGLDisplay display = EGL_NO_DISPLAY;
static EGLContext context = EGL_NO_CONTEXT;
static Panel panel[2];		// top, bottom
static int W = 640, H = 480;

static void flipped(int, unsigned, unsigned, unsigned, void*) { if (pending > 0) pending--; }

static void waitFlips()
{
	drmEventContext ev = {};
	ev.version = 2;
	ev.page_flip_handler = flipped;
	while (pending > 0)
	{
		pollfd f = { card, POLLIN, 0 };
		const int n = poll(&f, 1, 100);
		if (n > 0) drmHandleEvent(card, &ev);
		else if (n == 0) pending = 0;	// (a flip that never comes, as across a sleep)
	}
}

static void freeFb(gbm_bo* bo, void* data)
{
	drmModeRmFB(gbm_device_get_fd(gbm_bo_get_device(bo)), (uint32_t)(uintptr_t)data);
}

static uint32_t fbOf(gbm_bo* bo)
{
	if (void* d = gbm_bo_get_user_data(bo)) return (uint32_t)(uintptr_t)d;
	uint32_t handles[4] = { gbm_bo_get_handle(bo).u32 }, pitches[4] = { gbm_bo_get_stride(bo) }, offsets[4] = { 0 }, fb = 0;
	if (drmModeAddFB2(card, gbm_bo_get_width(bo), gbm_bo_get_height(bo), GBM_FORMAT_XRGB8888, handles, pitches, offsets, &fb, 0)) return 0;
	gbm_bo_set_user_data(bo, (void*)(uintptr_t)fb, freeFb);
	return fb;
}

// the pictures the last flips put up are on the panels now: the ones before them can be drawn into again
static void retire()
{
	for (Panel& p : panel)
	{
		if (!p.next) continue;
		if (p.shown) gbm_surface_release_buffer(p.surface, p.shown);
		p.shown = p.next;
		p.next = nullptr;
	}
}

// whether both panels can take a new picture, without waiting for them
static bool panelsFree()
{
	if (pending > 0)
	{
		drmEventContext ev = {};
		ev.version = 2;
		ev.page_flip_handler = flipped;
		pollfd f = { card, POLLIN, 0 };
		while (pending > 0 && poll(&f, 1, 0) > 0) drmHandleEvent(card, &ev);
	}
	if (pending > 0) return false;
	retire();
	return true;
}

// the drawn pictures of both panels onto them. wait: until they are up (the pause menu). A game doesn't wait: the
// time spent waiting for the screen was taken from the game, and a late frame then cost a whole refresh, so a
// game that was a little slow ran at half speed with its sound running dry
static void flip(bool wait)
{
	for (Panel& p : panel)
	{
		eglMakeCurrent(display, p.egl, p.egl, context);
		eglSwapBuffers(display, p.egl);
		p.next = gbm_surface_lock_front_buffer(p.surface);
		const uint32_t fb = p.next ? fbOf(p.next) : 0;
		if (!fb) continue;
		if (p.set && drmModePageFlip(card, p.crtc, fb, DRM_MODE_PAGE_FLIP_EVENT, nullptr) == 0) pending++;
		else
		{
			drmSetMaster(card);
			p.set = drmModeSetCrtc(card, p.crtc, fb, 0, 0, &p.connector, 1, &p.mode) == 0;
		}
	}
	if (!wait) return;
	waitFlips();
	retire();
}

static bool findPanels(const std::string& top)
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
	for (const std::string& path : cards)
	{
		const int f = open(path.c_str(), O_RDWR | O_CLOEXEC);
		if (f < 0) continue;
		drmModeRes* res = drmModeGetResources(f);
		if (!res) { close(f); continue; }
		std::vector<std::pair<Panel, bool>> found;
		for (int i = 0; i < res->count_connectors && found.size() < 2; i++)
		{
			drmModeConnector* c = drmModeGetConnector(f, res->connectors[i]);
			if (!c) continue;
			const char* kind = drmModeGetConnectorTypeName(c->connector_type);
			if (kind && type == kind && c->connection == DRM_MODE_CONNECTED && c->count_modes > 0)
			{
				Panel p;
				p.connector = c->connector_id;
				p.mode = c->modes[0];
				for (int m = 0; m < c->count_modes; m++)
					if (c->modes[m].type & DRM_MODE_TYPE_PREFERRED) { p.mode = c->modes[m]; break; }
				for (int e = 0; e < c->count_encoders && !p.crtc; e++)
				{
					drmModeEncoder* enc = drmModeGetEncoder(f, c->encoders[e]);
					if (!enc) continue;
					for (int k = 0; k < res->count_crtcs && !p.crtc; k++)
						if ((enc->possible_crtcs & (1u << k)) && (found.empty() || found[0].first.crtc != res->crtcs[k]))
							p.crtc = res->crtcs[k];
					drmModeFreeEncoder(enc);
				}
				if (p.crtc) found.push_back({ p, std::string(kind) + "-" + std::to_string(c->connector_type_id) == top });
			}
			drmModeFreeConnector(c);
		}
		drmModeFreeResources(res);
		if (found.size() < 2) { close(f); continue; }
		if (found[1].second) std::swap(found[0], found[1]);
		card = f;
		panel[0] = found[0].first;
		panel[1] = found[1].first;
		W = panel[0].mode.hdisplay; H = panel[0].mode.vdisplay;
		return true;
	}
	return false;
}

static bool openScreens()
{
	if (!findPanels(env("BANANA_TOP", "DSI-2"))) { fprintf(stderr, "aurora-3ds: no two panels\n"); return false; }
	for (int t = 0; t < 100 && drmSetMaster(card) != 0; t++) usleep(20000);
	gbm = gbm_create_device(card);
	if (!gbm) return false;
	auto platform = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
	display = platform ? platform(EGL_PLATFORM_GBM_KHR, gbm, nullptr) : eglGetDisplay((EGLNativeDisplayType)gbm);
	if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) return false;
	eglBindAPI(EGL_OPENGL_ES_API);
	const EGLint want[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
		EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR, EGL_NONE };
	EGLConfig configs[64], config = nullptr;
	EGLint n = 0;
	eglChooseConfig(display, want, configs, 64, &n);
	for (int i = 0; i < n && !config; i++)
	{
		EGLint format = 0;
		eglGetConfigAttrib(display, configs[i], EGL_NATIVE_VISUAL_ID, &format);
		if (format == GBM_FORMAT_XRGB8888) config = configs[i];
	}
	if (!config) return false;
	// 3.1, as Peel asks: the Plus's graphics chip offers no 3.2 (the first try on it failed there)
	const EGLint es[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE };
	context = eglCreateContext(display, config, EGL_NO_CONTEXT, es);
	if (context == EGL_NO_CONTEXT) { fprintf(stderr, "aurora-3ds: no OpenGL ES 3.1 (EGL 0x%x)\n", eglGetError()); return false; }
	for (Panel& p : panel)
	{
		p.surface = gbm_surface_create(gbm, W, H, GBM_FORMAT_XRGB8888, GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING);
		if (!p.surface) return false;
		p.egl = eglCreateWindowSurface(display, config, (EGLNativeWindowType)p.surface, nullptr);
		if (p.egl == EGL_NO_SURFACE) return false;
	}
	return eglMakeCurrent(display, panel[0].egl, panel[0].egl, context);
}

// --- the core -------------------------------------------------------------------------------------------------

struct Core
{
	void (*set_environment)(retro_environment_t);
	void (*set_video_refresh)(retro_video_refresh_t);
	void (*set_audio_sample)(retro_audio_sample_t);
	void (*set_audio_sample_batch)(retro_audio_sample_batch_t);
	void (*set_input_poll)(retro_input_poll_t);
	void (*set_input_state)(retro_input_state_t);
	void (*init)();
	void (*deinit)();
	void (*get_system_av_info)(retro_system_av_info*);
	bool (*load_game)(const retro_game_info*);
	void (*unload_game)();
	void (*run)();
	size_t (*serialize_size)();
	bool (*serialize)(void*, size_t);
	bool (*unserialize)(const void*, size_t);
} core;

template <class F> static bool symbol(void* so, const char* name, F& f)
{
	f = (F)dlsym(so, name);
	if (!f) fprintf(stderr, "aurora-3ds: the core has no %s\n", name);
	return f != nullptr;
}

static bool loadCore(const char* path)
{
	void* so = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!so) { fprintf(stderr, "aurora-3ds: %s\n", dlerror()); return false; }
	return symbol(so, "retro_set_environment", core.set_environment) && symbol(so, "retro_set_video_refresh", core.set_video_refresh) &&
		symbol(so, "retro_set_audio_sample", core.set_audio_sample) && symbol(so, "retro_set_audio_sample_batch", core.set_audio_sample_batch) &&
		symbol(so, "retro_set_input_poll", core.set_input_poll) && symbol(so, "retro_set_input_state", core.set_input_state) &&
		symbol(so, "retro_init", core.init) && symbol(so, "retro_deinit", core.deinit) &&
		symbol(so, "retro_get_system_av_info", core.get_system_av_info) && symbol(so, "retro_load_game", core.load_game) &&
		symbol(so, "retro_unload_game", core.unload_game) && symbol(so, "retro_run", core.run) &&
		symbol(so, "retro_serialize_size", core.serialize_size) && symbol(so, "retro_serialize", core.serialize) &&
		symbol(so, "retro_unserialize", core.unserialize);
}

static std::map<std::string, std::string> options;
static bool optionsChanged = false;
static retro_hw_render_callback hw = {};
static GLuint gameFb = 0;
static int frameW = 400, frameH = 480;
static bool fresh = false;	// the core has drawn a picture the panels have not shown
static const char *systemDir = "", *saveDir = "";

static uintptr_t currentFramebuffer() { return gameFb; }
static retro_proc_address_t procAddress(const char* name) { return (retro_proc_address_t)eglGetProcAddress(name); }

static void coreLog(retro_log_level level, const char* format, ...)
{
	if (level < RETRO_LOG_WARN) return;
	va_list a;
	va_start(a, format);
	vfprintf(stderr, format, a);
	va_end(a);
}

static bool environment(unsigned cmd, void* data)
{
	switch (cmd)
	{
	case RETRO_ENVIRONMENT_GET_VARIABLE:
	{
		retro_variable* v = (retro_variable*)data;
		auto it = options.find(v->key);
		v->value = it == options.end() ? nullptr : it->second.c_str();
		return v->value != nullptr;
	}
	case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool*)data = optionsChanged; optionsChanged = false; return true;
	case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char**)data = systemDir; return true;
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char**)data = saveDir; return true;
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: return true;
	case RETRO_ENVIRONMENT_SET_GEOMETRY: case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: return true;
	case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool*)data = true; return true;
	case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER: *(unsigned*)data = RETRO_HW_CONTEXT_OPENGLES3; return true;
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((retro_log_callback*)data)->log = coreLog; return true;
	case RETRO_ENVIRONMENT_SET_HW_RENDER:
	{
		retro_hw_render_callback* cb = (retro_hw_render_callback*)data;
		if (cb->context_type != RETRO_HW_CONTEXT_OPENGLES3 && cb->context_type != RETRO_HW_CONTEXT_OPENGLES_VERSION) return false;
		cb->get_current_framebuffer = currentFramebuffer;
		cb->get_proc_address = procAddress;
		hw = *cb;
		return true;
	}
	case RETRO_ENVIRONMENT_SET_HW_SHARED_CONTEXT: return true;	// its shader threads have contexts of their own
	case RETRO_ENVIRONMENT_SHUTDOWN: stop = 1; return true;
	default: return false;
	}
}

static void videoRefresh(const void* data, unsigned w, unsigned h, size_t)
{
	// no data: the same picture again, or one the core left out to keep the game at full speed
	if (data && w && h) { frameW = w; frameH = h; fresh = true; }
}

// --- sound ----------------------------------------------------------------------------------------------------

static snd_pcm_t* pcm = nullptr;
static bool muted = false;

static snd_pcm_uframes_t soundBuffer = 0;

// half a buffer of silence ahead of the game's sound: a frame that takes long is heard late, not as a crackle
static void prime()
{
	static const int16_t silence[2 * 512] = {};
	for (long left = soundBuffer / 2; left > 0; left -= 512)
		if (snd_pcm_writei(pcm, silence, std::min(left, 512L)) <= 0) break;
}

static bool soundLow()
{
	if (!pcm || !soundBuffer) return false;
	const snd_pcm_sframes_t space = snd_pcm_avail(pcm);
	return space >= 0 && soundBuffer - std::min<snd_pcm_uframes_t>(space, soundBuffer) < soundBuffer / 3;
}

static void openSound(double rate)
{
	if (snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) != 0) { pcm = nullptr; return; }
	snd_pcm_uframes_t period = 0;
	if (snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, (unsigned)(rate + .5), 1, 170000) != 0 ||
		snd_pcm_get_params(pcm, &soundBuffer, &period) != 0) { snd_pcm_close(pcm); pcm = nullptr; return; }
	// playing from the first sample: ALSA's own start waits for a full buffer, which a game at just its own speed
	// never writes
	snd_pcm_sw_params_t* sw;
	snd_pcm_sw_params_alloca(&sw);
	if (snd_pcm_sw_params_current(pcm, sw) == 0)
	{
		snd_pcm_sw_params_set_start_threshold(pcm, sw, 1);
		snd_pcm_sw_params(pcm, sw);
	}
	prime();
}

static size_t audioBatch(const int16_t* data, size_t frames)
{
	if (!pcm || muted) return frames;
	// sound that doesn't fit is let go rather than waited for
	const snd_pcm_sframes_t n = snd_pcm_writei(pcm, data, frames);
	if (n < 0 && n != -EAGAIN && snd_pcm_recover(pcm, (int)n, 1) == 0)
	{
		prime();
		snd_pcm_writei(pcm, data, frames);
	}
	return frames;
}
static void audioSample(int16_t l, int16_t r) { const int16_t s[2] = { l, r }; audioBatch(s, 1); }

// --- buttons and touch ----------------------------------------------------------------------------------------

struct Pad { int fd; bool touch; int minX, maxX, minY, maxY; int mid[6], half[6]; };
static std::vector<Pad> pads;
static uint16_t buttons = 0;
static int16_t stick[2][2];
static float touchX = 0, touchY = 0;
static int rawX = 0, rawY = 0;
static bool touching = false, menuWanted = false;
static std::vector<aurora::Key> presses;	// for the pause menu
static bool tapped = false;

static bool bit(const unsigned long* bits, int n) { return (bits[n / (8 * sizeof(long))] >> (n % (8 * sizeof(long)))) & 1; }

static void openPads(const std::string& bottomTouch)
{
	DIR* d = opendir("/dev/input");
	if (!d) return;
	while (dirent* e = readdir(d))
	{
		if (strncmp(e->d_name, "event", 5)) continue;
		const int fd = open((std::string("/dev/input/") + e->d_name).c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0) continue;
		unsigned long keys[KEY_MAX / (8 * sizeof(long)) + 1] = {}, abs[ABS_MAX / (8 * sizeof(long)) + 1] = {};
		ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
		ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs), abs);
		Pad p = {};
		p.fd = fd;
		const bool multi = bit(abs, ABS_MT_POSITION_X);
		if (multi || (bit(abs, ABS_X) && bit(keys, BTN_TOUCH)))
		{
			char link[512], real[PATH_MAX];
			snprintf(link, sizeof link, "/sys/class/input/%s/device", e->d_name);
			if (!realpath(link, real) || std::string(real).find(bottomTouch) == std::string::npos) { close(fd); continue; }
			input_absinfo ax = {}, ay = {};
			ioctl(fd, EVIOCGABS(multi ? ABS_MT_POSITION_X : ABS_X), &ax);
			ioctl(fd, EVIOCGABS(multi ? ABS_MT_POSITION_Y : ABS_Y), &ay);
			p.touch = true;
			p.minX = ax.minimum; p.maxX = ax.maximum; p.minY = ay.minimum; p.maxY = ay.maximum;
		}
		else
		{
			const int axes[6] = { ABS_X, ABS_Y, 0, ABS_RX, ABS_RY, 0 };
			for (int i = 0; i < 6; i++)
			{
				if (i % 3 == 2 || !bit(abs, axes[i])) continue;
				input_absinfo a = {};
				if (ioctl(fd, EVIOCGABS(axes[i]), &a) != 0 || a.maximum - a.minimum < 16) continue;
				p.mid[i] = (a.minimum + a.maximum) / 2;
				p.half[i] = (a.maximum - a.minimum) / 2;
			}
		}
		pads.push_back(p);
	}
	closedir(d);
}

static void press(int id, bool down, aurora::Key menuKey, bool forMenu)
{
	if (down) buttons |= 1 << id; else buttons &= ~(1 << id);
	if (down && forMenu) presses.push_back(menuKey);
}

static void readPads()
{
	using aurora::Key;
	for (Pad& p : pads)
	{
		input_event ev[64];
		ssize_t n;
		while ((n = read(p.fd, ev, sizeof ev)) > 0)
			for (int i = 0; i < n / (int)sizeof(input_event); i++)
			{
				const input_event& e = ev[i];
				if (p.touch)
				{
					if (e.type == EV_ABS && (e.code == ABS_MT_POSITION_X || e.code == ABS_X)) rawX = e.value;
					else if (e.type == EV_ABS && (e.code == ABS_MT_POSITION_Y || e.code == ABS_Y)) rawY = e.value;
					else if (e.type == EV_ABS && e.code == ABS_MT_TRACKING_ID && e.value < 0) touching = false;
					else if (e.type == EV_KEY && e.code == BTN_TOUCH)
					{
						touching = e.value != 0;
						if (!touching) tapped = true;
					}
					else if (e.type == EV_SYN && p.maxX > p.minX && p.maxY > p.minY)
					{
						touchX = (float)(rawX - p.minX) / (p.maxX - p.minX);
						touchY = (float)(rawY - p.minY) / (p.maxY - p.minY);
					}
					continue;
				}
				if (e.type == EV_KEY && e.value != 2)
				{
					const bool down = e.value != 0;
					switch (e.code)	// the console's A is the east button, as on a 3DS
					{
					case BTN_EAST: press(RETRO_DEVICE_ID_JOYPAD_A, down, Key::A, true); break;
					case BTN_SOUTH: press(RETRO_DEVICE_ID_JOYPAD_B, down, Key::B, true); break;
					case BTN_NORTH: press(RETRO_DEVICE_ID_JOYPAD_X, down, Key::A, false); break;
					case BTN_WEST: press(RETRO_DEVICE_ID_JOYPAD_Y, down, Key::Y, false); break;
					case BTN_TL: press(RETRO_DEVICE_ID_JOYPAD_L, down, Key::L, false); break;
					case BTN_TR: press(RETRO_DEVICE_ID_JOYPAD_R, down, Key::R, false); break;
					case BTN_TL2: press(RETRO_DEVICE_ID_JOYPAD_L2, down, Key::L, false); break;
					case BTN_TR2: press(RETRO_DEVICE_ID_JOYPAD_R2, down, Key::R, false); break;
					case BTN_SELECT: press(RETRO_DEVICE_ID_JOYPAD_SELECT, down, Key::A, false); break;
					case BTN_START: press(RETRO_DEVICE_ID_JOYPAD_START, down, Key::A, false); break;
					case BTN_DPAD_UP: press(RETRO_DEVICE_ID_JOYPAD_UP, down, Key::Up, true); break;
					case BTN_DPAD_DOWN: press(RETRO_DEVICE_ID_JOYPAD_DOWN, down, Key::Down, true); break;
					case BTN_DPAD_LEFT: press(RETRO_DEVICE_ID_JOYPAD_LEFT, down, Key::Left, true); break;
					case BTN_DPAD_RIGHT: press(RETRO_DEVICE_ID_JOYPAD_RIGHT, down, Key::Right, true); break;
					case BTN_MODE: case KEY_F1: if (down) menuWanted = true; break;
					}
					const int both = (1 << RETRO_DEVICE_ID_JOYPAD_START) | (1 << RETRO_DEVICE_ID_JOYPAD_SELECT);
					if (down && (e.code == BTN_START || e.code == BTN_SELECT) && (buttons & both) == both) menuWanted = true;
				}
				else if (e.type == EV_ABS && (e.code == ABS_HAT0X || e.code == ABS_HAT0Y))
				{
					const bool y = e.code == ABS_HAT0Y;
					press(y ? RETRO_DEVICE_ID_JOYPAD_UP : RETRO_DEVICE_ID_JOYPAD_LEFT, e.value < 0, y ? Key::Up : Key::Left, true);
					press(y ? RETRO_DEVICE_ID_JOYPAD_DOWN : RETRO_DEVICE_ID_JOYPAD_RIGHT, e.value > 0, y ? Key::Down : Key::Right, true);
				}
				else if (e.type == EV_ABS)
				{
					const int a = e.code == ABS_X ? 0 : e.code == ABS_Y ? 1 : e.code == ABS_RX ? 3 : e.code == ABS_RY ? 4 : -1;
					if (a < 0 || !p.half[a]) continue;
					const int v = (int)((long long)(e.value - p.mid[a]) * 0x7fff / p.half[a]);
					stick[a >= 3][a % 3] = (int16_t)std::max(-0x7fff, std::min(0x7fff, v));
				}
			}
	}
}

static threeds::Settings settings;

static void inputPoll() {}

static int16_t inputState(unsigned port, unsigned device, unsigned index, unsigned id)
{
	if (port) return 0;
	if (device == RETRO_DEVICE_JOYPAD) return id < 16 ? (buttons >> id) & 1 : 0;
	if (device == RETRO_DEVICE_ANALOG && index < 2 && id < 2) return stick[index][id];
	if (device == RETRO_DEVICE_POINTER && index == 0 && !settings.swap)
	{
		int x, y;
		threeds::pointer(touchX, touchY, x, y);
		if (id == RETRO_DEVICE_ID_POINTER_X) return (int16_t)x;
		if (id == RETRO_DEVICE_ID_POINTER_Y) return (int16_t)y;
		if (id == RETRO_DEVICE_ID_POINTER_PRESSED) return touching;
		if (id == RETRO_DEVICE_ID_POINTER_COUNT) return touching;
	}
	return 0;
}

// --- drawing --------------------------------------------------------------------------------------------------

static GLuint menuTex = 0, menuFb = 0;

static void makeTargets()
{
	GLuint color, depth;
	glGenTextures(1, &color);
	glBindTexture(GL_TEXTURE_2D, color);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 1600, 1920);
	glGenRenderbuffers(1, &depth);
	glBindRenderbuffer(GL_RENDERBUFFER, depth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 1600, 1920);
	glGenFramebuffers(1, &gameFb);
	glBindFramebuffer(GL_FRAMEBUFFER, gameFb);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depth);
	glGenTextures(1, &menuTex);
	glBindTexture(GL_TEXTURE_2D, menuTex);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, W, H);
	glGenFramebuffers(1, &menuFb);
	glBindFramebuffer(GL_FRAMEBUFFER, menuFb);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, menuTex, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// the current panel's picture, cleared and ready to be copied into
static void clean(int i)
{
	eglMakeCurrent(display, panel[i].egl, panel[i].egl, context);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDisable(GL_SCISSOR_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
}

static void drawGame()
{
	for (int i = 0; i < 2; i++)
	{
		const bool lower = (i == 1) != settings.swap;
		const threeds::Rect s = threeds::source(lower, frameW, frameH), d = threeds::place(lower, settings.fill, W, H);
		clean(i);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, gameFb);
		glBlitFramebuffer(s.x, s.y, s.x + s.w, s.y + s.h, d.x, d.y, d.x + d.w, d.y + d.h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
	}
	flip(false);
	fresh = false;
}

static void drawMenu(const aurora::Canvas& top, const aurora::Canvas& bottom)
{
	waitFlips();
	retire();
	static std::vector<uint32_t> rgba;
	for (int i = 0; i < 2; i++)
	{
		const aurora::Canvas& c = i ? bottom : top;
		rgba.resize(c.px.size());
		// the canvas is ARGB, the texture wants the bytes as red, green, blue
		for (size_t k = 0; k < c.px.size(); k++)
			rgba[k] = 0xff000000u | ((c.px[k] & 0xff) << 16) | (c.px[k] & 0xff00) | ((c.px[k] >> 16) & 0xff);
		clean(i);
		glBindTexture(GL_TEXTURE_2D, menuTex);
		glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
		glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, c.w, c.h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
		glBindFramebuffer(GL_READ_FRAMEBUFFER, menuFb);
		glBlitFramebuffer(0, 0, c.w, c.h, 0, c.h, c.w, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST);	// (top row first: turned over)
	}
	flip(true);
}

// --- save states, status --------------------------------------------------------------------------------------

static bool saveState(const std::string& file)
{
	const size_t n = core.serialize_size();
	if (!n) return false;
	std::vector<char> data(n);
	if (!core.serialize(data.data(), n)) return false;
	const std::string tmp = file + ".new";
	std::ofstream f(tmp, std::ios::binary);
	f.write(data.data(), n);
	f.close();
	return f.good() && rename(tmp.c_str(), file.c_str()) == 0;
}

static bool loadState(const std::string& file)
{
	std::ifstream f(file, std::ios::binary);
	if (!f) return false;
	const std::vector<char> data((std::istreambuf_iterator<char>(f)), {});
	return !data.empty() && core.unserialize(data.data(), data.size());
}

static aurora::Status status()
{
	aurora::Status s;
	char buf[32];
	const time_t t = time(nullptr);
	const tm* now = localtime(&t);
	strftime(buf, sizeof buf, "%a %d %b", now);
	s.date = buf;
	strftime(buf, sizeof buf, "%H:%M", now);
	s.clock = buf;
	const std::string level = menu::firstLine("/sys/class/power_supply/battery/capacity");
	if (!level.empty()) s.battery = atoi(level.c_str());
	s.charging = menu::firstLine("/sys/class/power_supply/battery/status") == "Charging";
	return s;
}

static void readOptions(const std::string& file)
{
	std::ifstream f(file);
	std::string line;
	while (std::getline(f, line))
	{
		const size_t eq = line.find(" = \""), end = line.rfind('"');
		if (eq != std::string::npos && end > eq + 3) options[line.substr(0, eq)] = line.substr(eq + 4, end - eq - 4);
	}
}

int main(int argc, char** argv)
{
	if (argc != 3) { fprintf(stderr, "aurora-3ds-play <core.so> <game>\n"); return 1; }
	const std::string rom = argv[2];
	const size_t slash = rom.rfind('/');
	std::string name = rom.substr(slash == std::string::npos ? 0 : slash + 1);
	name = name.substr(0, name.rfind('.'));
	signal(SIGTERM, onStop);
	signal(SIGINT, onStop);
	signal(SIGCONT, onWake);

	const std::string data = env("AURORA_3DS_DATA", "/data/banana/aurora-3ds");
	systemDir = env("AURORA_3DS_SYSTEM", "/data/peel/system");	// where Peel keeps them: the same saves either way
	saveDir = env("AURORA_3DS_SAVE", "/data/peel/save");
	mkdir(data.c_str(), 0755);
	mkdir((data + "/states").c_str(), 0755);
	const std::string settingsFile = data + "/" + name + ".conf";
	settings.load(settingsFile);
	readOptions(env("AURORA_3DS_OPTIONS", "/usr/share/aurora-3ds/runtime/core-options.cfg"));
	options["citra_layout_option"] = "default";
	options["citra_swap_screen"] = "Top";
	auto apply = [&]() { options["citra_resolution_factor"] = std::to_string(settings.resolution); optionsChanged = true; };
	apply();

	if (!loadCore(argv[1])) return 1;
	if (!openScreens()) { fprintf(stderr, "aurora-3ds: the screens couldn't be opened\n"); return 1; }
	fprintf(stderr, "aurora-3ds: screens open, %dx%d, %s\n", W, H, (const char*)glGetString(GL_VERSION));
	makeTargets();
	openPads(env("BANANA_TOUCH", "fe5e0000.i2c"));

	core.set_environment(environment);
	core.set_video_refresh(videoRefresh);
	core.set_audio_sample(audioSample);
	core.set_audio_sample_batch(audioBatch);
	core.set_input_poll(inputPoll);
	core.set_input_state(inputState);
	core.init();
	retro_game_info info = {};
	info.path = rom.c_str();
	if (!core.load_game(&info)) { fprintf(stderr, "aurora-3ds: the core can't load %s\n", rom.c_str()); return 1; }
	fprintf(stderr, "aurora-3ds: game loaded\n");
	if (hw.context_reset) hw.context_reset();
	fprintf(stderr, "aurora-3ds: graphics ready, starting\n");
	retro_system_av_info av = {};
	core.get_system_av_info(&av);
	openSound(av.timing.sample_rate);
	// the game's own clock keeps the time, not the screens
	const long frameNs = (long)(1e9 / (av.timing.fps > 1 ? av.timing.fps : 60));
	timespec due = {};
	clock_gettime(CLOCK_MONOTONIC, &due);
	timespec since = due;
	int ran = 0, shown = 0;	// frames of the game and pictures put up, since `since`

	threeds::Pause pause("/usr/share/banana/themes/aurora", settings);
	aurora::Canvas top(W, H), bottom(W, H);
	bool paused = false, dirty = false;
	int last = -1;
	while (!stop)
	{
		if (woke) { woke = 0; waitFlips(); retire(); drmSetMaster(card); panel[0].set = panel[1].set = false; dirty = true; }
		presses.clear();
		tapped = false;
		readPads();
		if (menuWanted)
		{
			menuWanted = false;
			paused = !paused;
			if (paused) { pause.open(); dirty = true; }
			clock_gettime(CLOCK_MONOTONIC, &since);	// time in the menu isn't the game's
			ran = shown = 0;
			presses.clear();
		}
		if (!paused)
		{
			// fast forward: up to three frames of the game for one on the screens, without their sound
			const int frames = settings.fast ? 3 : 1;
			for (int i = 0; i < frames; i++)
			{
				muted = i > 0 || settings.fast;
				core.run();
			}
			ran += frames;
			if (fresh && panelsFree()) { drawGame(); shown++; }
			// wait for the next frame's time, unless the sound is running out. Far behind (a long load, the menu):
			// the clock starts again from now rather than racing to catch up
			due.tv_nsec += frameNs;
			if (due.tv_nsec >= 1000000000) { due.tv_nsec -= 1000000000; due.tv_sec++; }
			timespec now = {};
			clock_gettime(CLOCK_MONOTONIC, &now);
			const long long left = (due.tv_sec - now.tv_sec) * 1000000000LL + (due.tv_nsec - now.tv_nsec);
			if (left < -100000000LL || left > 2LL * frameNs || (left > 0 && soundLow())) due = now;
			else if (left > 0) clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &due, nullptr);
			// a picture that found the panels busy goes up now that they have had time
			if (fresh && panelsFree()) { drawGame(); shown++; }
			// every ten seconds, how fast the game ran, into aurora-3ds.log: Peel's last.log says the same of its own
			clock_gettime(CLOCK_MONOTONIC, &now);
			const double took = (now.tv_sec - since.tv_sec) + (now.tv_nsec - since.tv_nsec) / 1e9;
			if (took >= 10)
			{
				fprintf(stderr, "aurora-3ds: game %.1f of %.1f frames a second, %.1f shown\n", ran / took, 1e9 / frameNs, shown / took);
				since = now;
				ran = shown = 0;
			}
			continue;
		}
		threeds::Do what = threeds::Do::Nothing;
		for (aurora::Key k : presses)
		{
			dirty = true;
			what = pause.key(k);
			if (what != threeds::Do::Nothing) break;
		}
		if (tapped && what == threeds::Do::Nothing) { what = pause.tap(touchX * W, touchY * H); dirty = true; }
		const std::string state = data + "/states/" + name + "." + std::to_string(settings.slot);
		switch (what)
		{
		case threeds::Do::Resume: paused = false; continue;
		case threeds::Do::Quit: stop = 1; break;
		case threeds::Do::SaveState: pause.say(saveState(state) ? "Saved in slot " + std::to_string(settings.slot) : "The state couldn't be saved"); break;
		case threeds::Do::LoadState:
			if (loadState(state)) { paused = false; continue; }
			pause.say("Nothing to load in this slot");
			break;
		case threeds::Do::Changed: apply(); settings.save(settingsFile); break;
		default: break;
		}
		const int minute = (int)(time(nullptr) / 60);
		if (dirty || minute != last)
		{
			last = minute;
			dirty = false;
			pause.draw(top, bottom, name, status());
			drawMenu(top, bottom);
		}
		else usleep(16000);
	}
	settings.save(settingsFile);
	if (pcm) snd_pcm_close(pcm);
	if (hw.context_destroy) hw.context_destroy();
	core.unload_game();
	core.deinit();
	drmDropMaster(card);
	return 0;
}
