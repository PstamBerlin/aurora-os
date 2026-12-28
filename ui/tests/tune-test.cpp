// The menu's sound player with a tune under its sounds (Aurora Buddies): it goes round without a gap, a click is heard
// over it, it fades away, and a game that starts finds the device closed. With a made-up ALSA (tests/fake-alsa).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include "../src/sound.cpp"
namespace rnds { ThemeFiles themeFiles; }

static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static void wav(const std::string& path, const std::vector<int16_t>& s, int rate)
{
	std::ofstream f(path, std::ios::binary);
	auto n = [&](uint32_t v, int k) { for (int i = 0; i < k; i++) f.put((char)(v >> (8 * i))); };
	f << "RIFF"; n(36 + (uint32_t)s.size() * 2, 4); f << "WAVEfmt "; n(16, 4); n(1, 2); n(1, 2); n(rate, 4); n(rate * 2, 4); n(2, 2); n(16, 2);
	f << "data"; n((uint32_t)s.size() * 2, 4);
	for (int16_t v : s) n((uint16_t)v, 2);
}
static std::vector<int16_t> heard() { std::lock_guard<std::mutex> l(fake::m); return fake::heard; }
static void forget() { std::lock_guard<std::mutex> l(fake::m); fake::heard.clear(); }
template <class F> static bool soon(F f) { for (int i = 0; i < 2000; i++) { if (f()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(1)); } return false; }

int main(int argc, char** argv)
{
	const std::string dir = argc > 1 ? argv[1] : ".";
	// a tune of 2.5 blocks and a bit: a rising line, so every sample says where it is
	std::vector<int16_t> up(12345), click(960, 9000);
	for (size_t i = 0; i < up.size(); i++) up[i] = (int16_t)(i % 5000 + 100);
	wav(dir + "/tune.wav", up, 48000);
	wav(dir + "/scroll.wav", click, 48000);
	{
		banana::Sound s(dir);
		s.music(dir + "/tune.wav");
		CHECK(soon([] { return heard().size() > 100000; }));
		std::vector<int16_t> h = heard();
		// after it has come in: exactly the tune, round and round
		size_t bad = 0;
		for (size_t i = 24100; i < h.size(); i++) if (std::abs(h[i] - up[i % up.size()]) > 1) bad++;
		CHECK(bad == 0 && fake::opened == 1 && h[0] == 0 && h[12000] < up[12000]);
		s.music(dir + "/tune.wav");	// (asked again: it plays on)
		// a click over it: both together, and the tune still in step after it
		forget();
		s.play("scroll");
		CHECK(soon([] { return heard().size() > 30000; }));
		h = heard();
		size_t from = 0;
		while (from < h.size() && h[from] < 9000) from++;
		CHECK(from + 960 < h.size());
		size_t loud = 0;
		while (from + loud < h.size() && h[from + loud] >= 9000) loud++;
		CHECK(loud == 960 && h[from + 960] < 5200);
		// quieter with the Quiet setting
		s.gain = .4f; forget();
		CHECK(soon([] { return heard().size() > 20000; }));
		h = heard();
		CHECK(*std::max_element(h.begin() + 2000, h.end()) <= 5100 * .4f + 1);
		s.gain = 1;
		// away: it fades and silence follows
		s.music("");
		CHECK(soon([] { auto h = heard(); return h.size() > 5000 && !*std::max_element(h.end() - 5000, h.end()); }));
		// a game: closed when release() returns, though the tune was playing; and it stays closed
		s.music(dir + "/tune.wav");
		CHECK(soon([] { return heard().back() > 0; }));
		s.release();
		CHECK(fake::open == 0);
		std::this_thread::sleep_for(std::chrono::milliseconds(60));
		CHECK(fake::open == 0);
		// after it, the same tune again
		forget();
		s.music(dir + "/tune.wav");
		CHECK(soon([] { return heard().size() > 5000; }));
		// sounds off: no tune
		s.enabled = false; s.music(dir + "/tune.wav");
		CHECK(soon([] { auto h = heard(); return h.size() > 5000 && !*std::max_element(h.end() - 5000, h.end()); }));
		s.enabled = true; s.release();
		// a device that can't be opened isn't asked for all the time
		fake::refuse = true;
		s.music(dir + "/tune.wav");
		std::this_thread::sleep_for(std::chrono::milliseconds(300));
		CHECK(fake::refused >= 1 && fake::refused <= 2);
		fake::refuse = false;
		s.music(dir + "/missing.wav");	// not there: silence, no harm
		s.play("scroll");
		CHECK(soon([] { return fake::open == 1; }));
	}
	CHECK(fake::open == 0);
	printf(fails ? "%d checks failed\n" : "the tune under the menu's sounds: ok\n", fails);
	return fails ? 1 : 0;
}
