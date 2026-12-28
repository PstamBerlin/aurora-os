// Starlight's own program around an emulator: the emulator itself is a libretro core, a library that makes one picture
// and a little sound each time it is asked to. This loads it, answers its questions and hands it the buttons.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>

namespace play {

struct Pad	// the console as the game sees it
{
	uint16_t keys = 0;			// a bit per RETRO_DEVICE_ID_JOYPAD_*
	int16_t stick[4] = { 0, 0, 0, 0 };	// left x, y, right x, y
	bool touch = false;
	float x = 0, y = 0;			// 0..1 across the game's lower screen
};

struct Frame { int w = 0, h = 0; };		// both screens in one picture, the upper one above

class Core
{
public:
	struct Host
	{
		std::function<uintptr_t()> target;			// the frame buffer the core draws into
		std::function<void*(const char*)> gl;			// OpenGL's functions by name
		std::function<void(int w, int h)> size;		// a picture will be that big
		std::function<void(const int16_t*, size_t)> sound;	// left and right, so many pairs
	};
	Host host;
	std::map<std::string, std::string> options;	// what the core is told of its settings; the rest is as it comes
	std::string saves, system;			// its folders
	Pad pad;

	~Core() { close(); }
	bool open(const std::string& library, std::string& err);
	bool load(const std::string& game, std::string& err);	// OpenGL must be ready
	bool run();			// one picture; false when the game showed the one before again
	void reset();
	void close();
	bool saveState(const std::string& file, std::string& err);
	bool loadState(const std::string& file, std::string& err);
	void changed() { optionsNew = true; }		// options: read them again
	double rate() const { return soundRate; }
	double fps() const { return picturesPerSecond; }
	Frame frame() const { return size; }
	const std::string& said() const { return message; }	// the last thing the core had to say
	bool over() const { return finished; }

private:
	void* lib = nullptr;
	bool loaded = false, optionsNew = false, drawn = false, finished = false;
	double soundRate = 32728, picturesPerSecond = 59.83;
	Frame size;
	std::string message;
	struct Calls;
	Calls* call = nullptr;
	void bigger(unsigned w, unsigned h);
	friend struct Hooks;
};

// where a touch on the lower game screen is in the whole picture, as a libretro pointer has it (-32767..32767): the
// 3DS's lower screen is 320 wide under the middle of the upper one's 400
void pointer(const Pad& p, int16_t& x, int16_t& y);

}
