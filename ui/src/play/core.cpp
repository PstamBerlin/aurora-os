#include "core.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <fstream>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../../third_party/libretro.h"

namespace play {

struct Core::Calls
{
	decltype(&retro_init) init; decltype(&retro_deinit) deinit; decltype(&retro_run) run; decltype(&retro_reset) reset;
	decltype(&retro_load_game) load; decltype(&retro_unload_game) unload;
	decltype(&retro_get_system_av_info) av;
	decltype(&retro_serialize_size) stateSize; decltype(&retro_serialize) save; decltype(&retro_unserialize) restore;
	decltype(&retro_set_environment) environment; decltype(&retro_set_video_refresh) video;
	decltype(&retro_set_audio_sample) one; decltype(&retro_set_audio_sample_batch) many;
	decltype(&retro_set_input_poll) poll; decltype(&retro_set_input_state) state;
	retro_hw_render_callback hw;
};

void pointer(const Pad& p, int16_t& x, int16_t& y)
{
	auto within = [](float v) { return std::min(1.f, std::max(0.f, v)); };
	x = (int16_t)(((40 + within(p.x) * 319) / 400 * 2 - 1) * 32767);
	y = (int16_t)(((240 + within(p.y) * 239) / 480 * 2 - 1) * 32767);
}

// libretro calls back without saying who is asked: there is one core in this program
static Core* me;

static void speak(retro_log_level level, const char* format, ...)
{
	if (level < RETRO_LOG_WARN && !getenv("AURORA_PLAY_LOG")) return;
	va_list a;
	va_start(a, format);
	vfprintf(stderr, format, a);
	va_end(a);
}

struct Hooks
{
	static bool environment(unsigned what, void* data)
	{
		Core& c = *me;
		switch (what)
		{
		case RETRO_ENVIRONMENT_GET_CAN_DUPE: case RETRO_ENVIRONMENT_GET_JIT_CAPABLE: *(bool*)data = true; return true;
		case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((retro_log_callback*)data)->log = speak; return true;
		case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char**)data = c.system.c_str(); return true;
		case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char**)data = c.saves.c_str(); return true;
		case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: return *(const retro_pixel_format*)data == RETRO_PIXEL_FORMAT_XRGB8888;
		case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER: *(retro_hw_context_type*)data = RETRO_HW_CONTEXT_OPENGLES3; return true;
		case RETRO_ENVIRONMENT_SET_HW_SHARED_CONTEXT: return true;
		case RETRO_ENVIRONMENT_SET_HW_RENDER:
		{
			auto* hw = (retro_hw_render_callback*)data;
			if (hw->context_type != RETRO_HW_CONTEXT_OPENGLES3 && hw->context_type != RETRO_HW_CONTEXT_OPENGLES_VERSION) return false;
			hw->get_current_framebuffer = [] { return me->host.target ? me->host.target() : (uintptr_t)0; };
			hw->get_proc_address = [](const char* n) { return (retro_proc_address_t)(me->host.gl ? me->host.gl(n) : nullptr); };
			c.call->hw = *hw;
			return true;
		}
		case RETRO_ENVIRONMENT_GET_VARIABLE:
		{
			auto* v = (retro_variable*)data;
			const auto it = v->key ? c.options.find(v->key) : c.options.end();
			v->value = it == c.options.end() ? nullptr : it->second.c_str();
			return v->value != nullptr;
		}
		case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool*)data = c.optionsNew; c.optionsNew = false; return true;
		case RETRO_ENVIRONMENT_GET_FASTFORWARDING: *(bool*)data = false; return true;
		case RETRO_ENVIRONMENT_SET_GEOMETRY:
		{
			auto* g = (const retro_game_geometry*)data;
			c.bigger(g->base_width, g->base_height);
			return true;
		}
		case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
		{
			auto* av = (const retro_system_av_info*)data;
			c.bigger(av->geometry.base_width, av->geometry.base_height);
			if (av->timing.fps > 1) c.picturesPerSecond = av->timing.fps;
			if (av->timing.sample_rate > 1000) c.soundRate = av->timing.sample_rate;
			return true;
		}
		case RETRO_ENVIRONMENT_SET_MESSAGE:
			if (auto* m = (const retro_message*)data) if (m->msg) { c.message = m->msg; fprintf(stderr, "aurora-play: the core says: %s\n", m->msg); }
			return true;
		case RETRO_ENVIRONMENT_SHUTDOWN: c.finished = true; return true;
		// told and noted, there is nothing to do with them
		case RETRO_ENVIRONMENT_SET_VARIABLES: case RETRO_ENVIRONMENT_SET_CORE_OPTIONS: case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
		case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO: case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
		case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS: case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME: return true;
		case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned*)data = 2; return true;
		default: return false;	// (no microphone, no tilt, no Vulkan)
		}
	}
	static void video(const void* data, unsigned w, unsigned h, size_t)
	{
		if (!data) return;	// (the one before once more)
		if (data == RETRO_HW_FRAME_BUFFER_VALID && (int)w == me->size.w && (int)h == me->size.h) me->drawn = true;
	}
	static void one(int16_t l, int16_t r) { const int16_t s[2] = { l, r }; many(s, 1); }
	static size_t many(const int16_t* s, size_t n) { if (me->host.sound) me->host.sound(s, n); return n; }
	static void poll() {}
	static int16_t state(unsigned port, unsigned device, unsigned index, unsigned id)
	{
		const Pad& p = me->pad;
		if (port) return 0;
		if (device == RETRO_DEVICE_JOYPAD) return id == RETRO_DEVICE_ID_JOYPAD_MASK ? (int16_t)p.keys : id < 16 ? p.keys >> id & 1 : 0;
		if (device == RETRO_DEVICE_ANALOG) return index < 2 && id < 2 ? p.stick[index * 2 + id] : 0;
		if (device == RETRO_DEVICE_POINTER && !index)
		{
			int16_t x, y;
			pointer(p, x, y);
			return id == RETRO_DEVICE_ID_POINTER_X ? x : id == RETRO_DEVICE_ID_POINTER_Y ? y :
				id == RETRO_DEVICE_ID_POINTER_PRESSED ? p.touch : id == RETRO_DEVICE_ID_POINTER_COUNT ? p.touch : 0;
		}
		return 0;
	}
};

void Core::bigger(unsigned w, unsigned h)
{
	if (!w || !h || w > 8192 || h > 8192 || ((int)w == size.w && (int)h == size.h)) return;
	size.w = (int)w; size.h = (int)h;
	if (host.size) host.size(size.w, size.h);
}

bool Core::open(const std::string& library, std::string& err)
{
	close();
	me = this;
	lib = dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
	if (!lib) { err = dlerror(); return false; }
	call = new Calls();
	bool all = true;
	auto get = [&](auto& f, const char* name) { f = (std::remove_reference_t<decltype(f)>)dlsym(lib, name); if (!f) { all = false; err = std::string("it has no ") + name; } };
	get(call->init, "retro_init"); get(call->deinit, "retro_deinit"); get(call->run, "retro_run"); get(call->reset, "retro_reset");
	get(call->load, "retro_load_game"); get(call->unload, "retro_unload_game"); get(call->av, "retro_get_system_av_info");
	get(call->stateSize, "retro_serialize_size"); get(call->save, "retro_serialize"); get(call->restore, "retro_unserialize");
	get(call->environment, "retro_set_environment"); get(call->video, "retro_set_video_refresh");
	get(call->one, "retro_set_audio_sample"); get(call->many, "retro_set_audio_sample_batch");
	get(call->poll, "retro_set_input_poll"); get(call->state, "retro_set_input_state");
	if (!all) { delete call; call = nullptr; dlclose(lib); lib = nullptr; return false; }
	call->environment(Hooks::environment);
	call->video(Hooks::video); call->one(Hooks::one); call->many(Hooks::many);
	call->poll(Hooks::poll); call->state(Hooks::state);
	call->init();
	return true;
}

bool Core::load(const std::string& game, std::string& err)
{
	if (!call) { err = "no core"; return false; }
	retro_game_info g = {};
	g.path = game.c_str();
	message.clear();
	if (!call->load(&g)) { err = message.empty() ? "the game couldn't be read" : message; return false; }
	loaded = true;
	retro_system_av_info av = {};
	call->av(&av);
	Hooks::environment(RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO, &av);
	if (call->hw.context_reset) call->hw.context_reset();	// (Azahar starts the game here, now that it can draw)
	return true;
}

bool Core::run()
{
	drawn = false;
	if (loaded) call->run();
	return drawn;
}

void Core::reset() { if (loaded) call->reset(); }

void Core::close()
{
	if (loaded)
	{
		if (call->hw.context_destroy) call->hw.context_destroy();
		call->unload();
	}
	if (call) { call->deinit(); delete call; }
	if (lib) dlclose(lib);
	lib = nullptr; call = nullptr; loaded = false; finished = false;
	size = Frame();
}

static long freeMegabytes()
{
	std::ifstream in("/proc/meminfo");
	std::string name, unit;
	for (long kb; in >> name >> kb >> unit;) if (name == "MemAvailable:") return kb / 1024;
	return -1;
}

// A 3DS's memory is big (128 MB and more), and the core copies it once by itself. Written through a mapped file ours
// needs none of the console's own; with too little left for the core's, the game would be the one the kernel ends.
bool Core::saveState(const std::string& file, std::string& err)
{
	if (!loaded) return false;
	const char* least = getenv("AURORA_PLAY_ROOM");
	const long room = freeMegabytes(), needed = least ? atol(least) : 500;
	if (room >= 0 && room < needed) { err = "Not enough free memory. Please save in the game instead."; return false; }
	const size_t bytes = call->stateSize();
	if (!bytes) { err = "The game can't be saved at this moment."; return false; }
	const std::string part = file + ".part";
	const int fd = ::open(part.c_str(), O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
	bool ok = fd >= 0;
	// (space asked for first: a full card must not end the program in the middle of the copy)
#ifdef __linux__
	ok = ok && posix_fallocate(fd, 0, (off_t)bytes) == 0;
#else
	ok = ok && ftruncate(fd, (off_t)bytes) == 0;
#endif
	if (ok)
	{
		void* p = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		ok = p != MAP_FAILED && call->save(p, bytes);
		if (p != MAP_FAILED) { ok = msync(p, bytes, MS_SYNC) == 0 && ok; munmap(p, bytes); }
	}
	if (fd >= 0) { ok = fsync(fd) == 0 && ok; ::close(fd); }
	if (ok) ok = rename(part.c_str(), file.c_str()) == 0;
	if (!ok) { unlink(part.c_str()); err = "It couldn't be saved. Is the card full?"; }
	return ok;
}

bool Core::loadState(const std::string& file, std::string& err)
{
	if (!loaded) return false;
	const int fd = ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
	struct stat st = {};
	bool ok = fd >= 0 && fstat(fd, &st) == 0 && st.st_size > 0;
	if (ok)
	{
		void* p = mmap(nullptr, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
		ok = p != MAP_FAILED && call->restore(p, (size_t)st.st_size);
		if (p != MAP_FAILED) munmap(p, (size_t)st.st_size);
	}
	if (fd >= 0) ::close(fd);
	if (!ok) err = "This save can't be loaded.";
	return ok;
}

}
