// The menu's music and clicks, on the console's speakers or headphones (ALSA). Files come from one folder: <name>.wav
// for a song, tunes/<name>.wav for a game's short tune, clicks/<name>.wav for the rest.
#pragma once
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include "mixer.h"

namespace menu {

class Player : public Speaker
{
public:
	explicit Player(const std::string& dir);
	~Player() override;
	void song(const std::string& name);		// "": none. Asked again it just plays on
	void away(bool on);
	void tune(const std::string& name);		// its first notes; "": none
	// A game opens: all of its tune, or as much as fits in a moment that isn't a wait. Returns when it was heard;
	// release() lets the rest fade.
	static const int JINGLE = 1300;			// at most, in milliseconds
	void jingle(const std::string& name);
	// The same with a sound the game has of its own. It was made to be heard to its end, and is
	static const int OWN = 3300;
	void jingle(std::shared_ptr<const Clip> c, int most = OWN);
	void click(const std::string& name, bool soft = false);
	void levels(float clicks, float songs);		// 0 to 1
	void own(std::shared_ptr<Source> s) override;	// (the media player's: see mixer.h)
	void hold(bool on) override;
	Played played() override;
	void hear(Heard& h) override;
	// The device closed, as a game wants it: what plays goes away first. The next song opens it again.
	void release();
	bool has(const std::string& tune) const;	// there is a tune of that name

private:
	const std::string dir;
	std::mutex m;
	std::condition_variable cv, asked;
	Mixer mix;				// (all below under m)
	std::map<std::string, std::shared_ptr<const Clip>> kept;	// the clicks
	std::string songWanted, songAsked, tuneAsked;
	bool songNew = false, tuneNew = false;
	bool stop = false, closing = false;
	std::thread plays, reads;
	void run();
	void read();
};

}
