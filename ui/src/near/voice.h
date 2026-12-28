// Friends: what a call sounds like. The microphone (arecord) in packets of 20 ms, a quarter of their size (IMA ADPCM),
// and the friend's packets to the speakers (aplay).
#pragma once
#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "link.h"

namespace near {

const int VOICE_RATE = 16000, PART = 320;	// samples a second, and in a packet
const size_t PACKET = 3 + PART / 2;

struct Squeeze { int value = 0, step = 0; };	// where the packing is; every packet starts with it, so one lost harms no other
std::string squeeze(const int16_t* part, Squeeze& s);
bool unsqueeze(const std::string& packet, int16_t* part);	// false: not one of these packets

// The speakers are right beside the microphone, so the friend would hear their own words come back. While theirs are
// loud here, the microphone is turned down, unless somebody speaks up over them. With headphones there is no need.
class Hush
{
public:
	void played(const int16_t* part);
	void heard(int16_t* part);
	bool phones = false;
private:
	float loud = 0, gain = 1;
	float slow = 0;		// the hum under everything, taken out
};

class Voice : public Audio
{
public:
	Voice(std::string recorder, std::string player, std::string route) : recorder(std::move(recorder)), player(std::move(player)), route(std::move(route)) {}
	~Voice() override { stop(); }
	bool start() override;
	void stop() override;
	bool take(std::string& packet) override;
	void give(const std::string& packet) override;

private:
	const std::string recorder, player, route;	// route: bananad's file, which says where sound plays now
	std::thread hears, plays;
	std::mutex m;
	std::deque<std::string> out;
	std::deque<std::vector<int16_t>> in;
	Hush hush;
	std::atomic<bool> going{ false };
	std::atomic<int> micPid{ -1 }, playPid{ -1 };
	void hear();
	void play();
};

}
