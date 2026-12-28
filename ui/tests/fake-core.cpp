// A libretro core that does nothing much, for tests/play-test.cpp: it asks for what Azahar asks for, says what it was
// given (fake_seen) and has a memory of a few bytes to save.
#include <cstring>
#include <string>
#include "../third_party/libretro.h"

static retro_environment_t ask;
static retro_video_refresh_t video;
static retro_audio_sample_batch_t sound;
static retro_input_poll_t poll;
static retro_input_state_t state;
static retro_hw_render_callback hw;
static std::string seen;
static unsigned char memory[4096];
static bool started;

extern "C" {
const char* fake_seen() { return seen.c_str(); }
void retro_set_environment(retro_environment_t f) { ask = f; }
void retro_set_video_refresh(retro_video_refresh_t f) { video = f; }
void retro_set_audio_sample(retro_audio_sample_t) {}
void retro_set_audio_sample_batch(retro_audio_sample_batch_t f) { sound = f; }
void retro_set_input_poll(retro_input_poll_t f) { poll = f; }
void retro_set_input_state(retro_input_state_t f) { state = f; }
void retro_init() { seen = "init "; started = false; }
void retro_deinit() { seen += "deinit "; }
unsigned retro_api_version() { return RETRO_API_VERSION; }
void retro_get_system_info(retro_system_info* i) { memset(i, 0, sizeof *i); }
void retro_get_system_av_info(retro_system_av_info* av) { *av = { { 400, 480, 400, 480, 0 }, { 59.83, 32728 } }; }
void retro_set_controller_port_device(unsigned, unsigned) {}
void retro_reset() { memset(memory, 0, sizeof memory); }
bool retro_load_game(const retro_game_info* g)
{
	if (strstr(g->path, "broken")) { retro_message m = { "This ROM is encrypted", 100 }; ask(RETRO_ENVIRONMENT_SET_MESSAGE, &m); return false; }
	retro_pixel_format f = RETRO_PIXEL_FORMAT_XRGB8888;
	const char* dir = nullptr;
	retro_variable v = { "citra_resolution_factor", nullptr };
	hw.context_type = RETRO_HW_CONTEXT_OPENGLES3; hw.version_major = 3; hw.version_minor = 1; hw.depth = true; hw.bottom_left_origin = true;
	hw.context_reset = [] { started = hw.get_current_framebuffer() == 7 && hw.get_proc_address("glClear"); };
	hw.context_destroy = [] { seen += "destroy "; };
	if (!ask(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &f) || !ask(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw)) return false;
	ask(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &dir);
	ask(RETRO_ENVIRONMENT_GET_VARIABLE, &v);
	seen += std::string("saves=") + dir + " size=" + (v.value ? v.value : "none") + " ";
	return true;
}
bool retro_load_game_special(unsigned, const retro_game_info*, size_t) { return false; }
void retro_unload_game() { seen += "unload "; }
void retro_run()
{
	static int16_t quiet[2 * 547];
	bool news = false;
	if (ask(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &news) && news)
	{
		retro_variable v = { "citra_resolution_factor", nullptr };
		ask(RETRO_ENVIRONMENT_GET_VARIABLE, &v);
		const unsigned n = v.value ? (unsigned)(v.value[0] - '0') : 1;
		retro_game_geometry g = { 400 * n, 480 * n, 400 * n, 480 * n, 0 };
		ask(RETRO_ENVIRONMENT_SET_GEOMETRY, &g);
		seen += "news ";
	}
	poll();
	memory[0]++;
	memory[1] = (unsigned char)state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A);
	memory[2] = (unsigned char)state(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_PRESSED);
	memory[3] = (unsigned char)(state(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y) >> 8);
	sound(quiet, 547);
	if (started && memory[0] % 2) video(RETRO_HW_FRAME_BUFFER_VALID, 400, 480, 0);
	else video(nullptr, 400, 480, 0);
}
size_t retro_serialize_size() { return sizeof memory; }
bool retro_serialize(void* p, size_t n) { if (n < sizeof memory) return false; memcpy(p, memory, sizeof memory); return true; }
bool retro_unserialize(const void* p, size_t n) { if (n != sizeof memory) return false; memcpy(memory, p, n); return true; }
void retro_cheat_reset() {}
void retro_cheat_set(unsigned, bool, const char*) {}
unsigned retro_get_region() { return 0; }
void* retro_get_memory_data(unsigned) { return memory; }
size_t retro_get_memory_size(unsigned) { return sizeof memory; }
}
