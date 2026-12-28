// What reads the media player's files: ffmpeg, run beside the menu as a program of its own, its sound and pictures
// coming through a pipe. So a broken file ends that program and never the menu, and reading a long one keeps nothing
// waiting. A Track is sound for the mixer, a Film pictures by the clock, the Shelf everything small (what a file is,
// covers, photos), one after the other in the background, and a Recorder listens to the microphone.
#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../aurora/home.h"
#include "mixer.h"

namespace menu {

// a program and the pipe it writes to
class Child
{
public:
	Child() = default;
	~Child() { end(); }
	Child(const Child&) = delete;
	bool start(const std::vector<std::string>& argv);	// (not twice)
	size_t read(void* to, size_t bytes);	// waits for all of them; fewer: it has ended
	void stop();				// from any thread: what reads comes back
	void end();				// stop, and gone (not while another thread reads)
private:
	std::mutex m;
	int pid = -1, pipe = -1;
};

struct Info
{
	bool known = false, audio = false, video = false;	// known: asked, whatever came of it
	std::string title, artist;
	double seconds = 0, fps = 0;
	int w = 0, h = 0;	// as it is shown, turned already
};
Info readInfo(const std::string& text);		// what ffprobe prints
int photoTurn(const std::string& path);		// how a JPEG lies, 1 to 8 as cameras write it

// how a recording is played
struct Voice { const char* name; const char* filter; double pace; };
extern const Voice VOICES[];
const int NVOICES = 5;

class Track : public Source
{
public:
	Track(const std::string& path, double from = 0, const std::string& filter = "");
	~Track() override;
	size_t take(int16_t* out, size_t frames) override;
	bool done() override;
private:
	Child child;
	std::mutex m;
	std::condition_variable room;
	std::vector<int16_t> ring;
	size_t head = 0, count = 0;	// in samples
	bool ended = false, stop = false;
	std::thread reads;
	void run();
};

class Film
{
public:
	Film(const std::string& path, double from, int w, int h, double fps);
	~Film();
	const int w, h;
	// the picture for this moment of the file; nullptr: the one shown is still right
	std::shared_ptr<const std::vector<uint32_t>> at(double seconds);
	bool over();			// the last one was given
	double behind(double seconds);	// how far the newest picture there is lags (0: it doesn't)
private:
	struct Frame { double when; std::shared_ptr<std::vector<uint32_t>> px; };
	const double from, fps;
	Child child;
	std::mutex m;
	std::condition_variable room;
	std::deque<Frame> ready;
	double newest;
	bool ended = false, stop = false;
	std::thread reads;
	void run();
};

class Shelf
{
public:
	enum Kind { Cover, Thumb, Still, Photo };	// the picture in a song, a photo cut square-ish, a film's, a whole photo
	Shelf();
	~Shelf();
	// Asked for again each time it is drawn: nullptr while it isn't there yet. Asked last is done first, and what
	// nobody has asked for in a while is forgotten.
	const Info* info(const std::string& path);
	std::shared_ptr<const aurora::Picture> picture(const std::string& path, Kind kind, int w, int h);	// empty: none
	bool busy();
	bool news() { return fresh.exchange(false); }	// something came since the last time
	void forget(const std::string& path);
private:
	struct Want { std::string key, path; Kind kind = Cover; int w = 0, h = 0; bool info = false; };
	struct Have { std::shared_ptr<const aurora::Picture> px; unsigned used = 0; };
	std::mutex m;
	std::condition_variable asked;
	std::deque<Want> wants;
	std::string doing;
	std::map<std::string, Info> infos;	// (a node stays where it is: pointers into it are good)
	std::map<std::string, Have> have;
	unsigned clock = 0;
	bool stop = false;
	std::atomic<bool> fresh{ false };
	Child* now = nullptr;
	std::thread works;
	void want(Want w);
	void run();
	std::shared_ptr<const aurora::Picture> make(const Want& w);
	std::string all(const std::vector<std::string>& argv, size_t most);
};

class Recorder
{
public:
	static const int LONGEST = 60;	// seconds
	~Recorder() { stop(""); }
	bool start(const std::string& program);
	bool on() const { return going; }
	double seconds();
	bool over() { return going && ended; }		// a minute is full, or there is no microphone
	bool heard();					// anything at all
	void newest(float* to, int n);			// the last n samples, -1 to 1
	bool stop(const std::string& save);		// as a WAV file, made loud; "" throws it away. false: nothing saved
	static void raise(std::vector<float>& s);	// a voice as loud as music, the room behind it not
private:
	std::unique_ptr<Child> child;
	std::mutex m;
	std::vector<int16_t> pcm;
	std::atomic<bool> ended{ false };
	bool going = false;
	std::thread reads;
};

}
