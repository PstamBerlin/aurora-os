// The game's sound on the console's speakers or headphones. A game makes a little more or less of it than the sound
// chip plays (its clock is another one, and it may be slow for a moment), so the pitch is bent by up to half a percent
// to keep a small, even store: nobody hears that, but everybody hears a gap.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace play {

// from one rate to another, a straight line between two samples
class Bend
{
public:
	void rates(double from, double to) { step = from / to; }
	// fill: how full the store is, 0 to 1, best at a half
	void push(const int16_t* s, size_t pairs, double fill, std::vector<int16_t>& out)
	{
		const double by = step * (1 + .01 * (std::min(1., std::max(0., fill)) - .5));
		for (size_t i = 0; i < pairs; i++)
		{
			for (; at < 1; at += by)
				for (int c = 0; c < 2; c++) out.push_back((int16_t)(before[c] + (s[i * 2 + c] - before[c]) * at));
			at -= 1;
			before[0] = s[i * 2]; before[1] = s[i * 2 + 1];
		}
	}
private:
	double step = 1, at = 0;
	int16_t before[2] = { 0, 0 };
};

class Sound
{
public:
	~Sound() { close(); }
	void open(double rate);			// the game's
	void push(const int16_t* s, size_t pairs);
	void pause(bool on);			// while the menu is open
	void close();

private:
	void* pcm = nullptr;
	double from = 32728;
	long room = 0;				// pairs the store holds
	bool quiet = false;
	long long route = 0, looked = 0;
	Bend bend;
	std::vector<int16_t> out;
	void start();
	void stop();
};

}
