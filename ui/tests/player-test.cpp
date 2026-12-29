// The menu's music, tunes and clicks: files packed and plain, a song that goes round without a gap, day and evening
// changing over in step, room made for a tune, and a game that starts finds the device closed. With a made-up ALSA
// (tests/fake-alsa). Also the sound a 3DS game has of its own, with files made here.  player-test <theme's music folder> <out folder>
#include <algorithm>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <sys/stat.h>
#include "../src/menu/player.cpp"
#include "../src/menu/gamesound.cpp"
#include "banner-maker.h"
using namespace menu;

static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static void wav(const std::string& path, const std::vector<int16_t>& s, int ch = 1, int rate = RATE)
{
	std::ofstream f(path, std::ios::binary);
	auto n = [&](uint32_t v, int k) { for (int i = 0; i < k; i++) f.put((char)(v >> (8 * i))); };
	f << "RIFF"; n(36 + (uint32_t)s.size() * 2, 4); f << "WAVEfmt "; n(16, 4); n(1, 2); n((uint32_t)ch, 2); n((uint32_t)rate, 4); n((uint32_t)(rate * 2 * ch), 4); n((uint32_t)(2 * ch), 2); n(16, 2);
	f << "data"; n((uint32_t)s.size() * 2, 4);
	for (int16_t v : s) n((uint16_t)v, 2);
}
static std::vector<int16_t> play(Mixer& m, int frames) { std::vector<int16_t> o((size_t)frames * 2); m.render(o.data(), frames); return o; }
static int top(const std::vector<int16_t>& v, size_t from = 0) { int t = 0; for (size_t i = from; i < v.size(); i++) t = std::max(t, std::abs((int)v[i])); return t; }
static std::vector<int16_t> heard() { std::lock_guard<std::mutex> l(fake::m); return fake::heard; }
static void forget() { std::lock_guard<std::mutex> l(fake::m); fake::heard.clear(); }
template <class F> static bool soon(F f) { for (int i = 0; i < 3000; i++) { if (f()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(1)); } return false; }
static bool endsSilent() { const auto h = heard(); return h.size() > 9600 && !top(h, h.size() - 9600); }

int main(int argc, char** argv)
{
	const std::string music = argc > 1 ? argv[1] : "", dir = argc > 2 ? argv[2] : ".";

	// the files that are shipped: all can be read, songs are stereo and go round without a step, and nothing is too loud
	const auto day = readClip(music + "/home.wav"), evening = readClip(music + "/evening.wav");
	CHECK(day && evening && day->channels == 2 && evening->frames == day->frames && !day->packed.empty());
	for (const char* n : { "home", "evening", "bubbles", "moonrise", "weekend", "plaza", "buddies", "settings", "files", "mail", "consoles", "badges", "media", "friends" })
	{
		const auto c = readClip(music + "/" + n + ".wav");
		CHECK(c != nullptr);
		if (!c) continue;
		Reader r(c);
		float l = 0, x = 0, was = 0, start = 0, most = 0, usual = 0;
		for (size_t i = 0; !r.done(); i++) { r.next(l, x); if (!i) start = l; else usual += std::abs(l - was); most = std::max(most, std::abs(l)); was = l; }
		usual /= (float)c->frames;
		CHECK(std::abs(start - was) < 12 * usual + 60 && most > 3000 && most < 32000);
	}
	int found = 0;
	for (const char* sub : { "/tunes", "/clicks" })
		if (DIR* d = opendir((music + sub).c_str()))
		{
			while (dirent* e = readdir(d))
			{
				if (e->d_name[0] == '.') continue;
				const auto c = readClip(music + sub + "/" + e->d_name);
				found++;
				if (!c || c->frames > 4u * RATE) { printf("%s\n", e->d_name); CHECK(!"a sound that can't be read, or is too long"); continue; }
				Reader r(c);
				float l = 0, x = 0, most = 0;
				while (!r.done()) { r.next(l, x); most = std::max(most, std::abs(l)); }
				if (most < 300 || most > 24000 || std::abs(l) > 200) { printf("%s: %.0f, ends at %.0f\n", e->d_name, most, l); CHECK(!"too soft, too loud, or cut off"); }
			}
			closedir(d);
		}
	CHECK(found >= 60);
	// broken files are no sound, and no crash
	{
		std::ifstream f(music + "/clicks/pop.wav", std::ios::binary);
		const std::string good(std::istreambuf_iterator<char>(f), {});
		int read = 0;
		for (size_t cut = 0; cut < good.size(); cut += 1 + good.size() / 300)
		{
			std::ofstream(dir + "/cut.wav", std::ios::binary) << good.substr(0, cut);
			if (const auto c = readClip(dir + "/cut.wav")) { read++; Reader r(c); float a, b; while (!r.done()) r.next(a, b); }
		}
		for (size_t at = 0; at < 60 && at < good.size(); at++)
			for (int v : { 0, 255, 0x80 })
			{
				std::string bad = good; bad[at] = (char)v;
				std::ofstream(dir + "/cut.wav", std::ios::binary) << bad;
				if (const auto c = readClip(dir + "/cut.wav")) { read++; Reader r(c); float a, b; while (!r.done()) r.next(a, b); }
			}
		CHECK(read > 0 && !readClip(dir + "/none.wav"));
	}

	// a 3DS game's own sound: a high tone left and a low one right, written in all three ways
	std::shared_ptr<const Clip> own;
	{
		const uint32_t rate = 32000;
		auto tone = [&](double hz, double loud) { std::vector<int16_t> v(rate * 2); for (size_t i = 0; i < v.size(); i++) v[i] = (int16_t)std::lround(loud * std::sin(6.283185307 * hz * (double)i / rate)); return v; };
		const std::vector<int16_t> left = tone(1500, 12000), right = tone(220, 6000);
		for (int codec : { 0, 1, 2 })
		{
			const auto c = parseGameSound(making::banner(making::sound(left, right, codec, rate)));
			CHECK(c && c->channels == 2 && c->frames == 2u * RATE && c->pcm.size() == 4u * RATE);
			if (!c) continue;
			double off = 0;
			for (size_t i = 1000; i < 90000; i++)
				for (int k = 0; k < 2; k++) { const double d = c->pcm[2 * i + (size_t)k] - (k ? 6000 : 12000) * std::sin(6.283185307 * (k ? 220 : 1500) * (double)i / RATE); off += d * d; }
			off = std::sqrt(off / 178000);
			if (off > (codec == 1 ? 20 : 150)) { printf("a sound written in way %d is off by %.0f\n", codec, off); CHECK(!"not the sound that was written"); }
			CHECK(!c->pcm.back() && !c->pcm[c->pcm.size() - 2]);	// (it ends in silence, wherever it is cut)
			own = c;
		}
		// too loud a one is made softer, one that goes on for a minute ends after four seconds
		const auto loud = parseGameSound(making::banner(making::sound(tone(300, 32000), right, 1, rate)));
		CHECK(loud && *std::max_element(loud->pcm.begin(), loud->pcm.end()) <= 21000 && *std::max_element(loud->pcm.begin(), loud->pcm.end()) > 20000);
		{
			const std::vector<int16_t> minute(60 * 8000, 5000);
			const auto c = parseGameSound(making::banner(making::sound(minute, minute, 0, 8000)));
			CHECK(c && c->frames == 4u * RATE);
		}
		// from a game's file; none in a banner without one, in a DS game, in no file at all
		auto file = [&](const std::string& name, const making::Bytes& b) { std::ofstream(dir + "/" + name, std::ios::binary).write((const char*)b.data(), (std::streamsize)b.size()); return dir + "/" + name; };
		const making::Bytes whole = making::banner(making::sound(left, right, 2, rate));
		CHECK(readGameSound(file("game.cci", making::card(whole))) != nullptr);
		CHECK(!readGameSound(file("game.nds", making::card(whole))) && !readGameSound(file("game.cci", making::card(making::banner()))) && !readGameSound(dir + "/nothing.cci") && !parseGameSound({}));
		// damaged: cut off anywhere it is silent, whatever else is wrong it is at most a wrong sound, never more than four seconds
		const size_t start = whole.size() - making::sound(left, right, 2, rate).size();
		for (size_t cut = 0; cut + 32 < whole.size(); cut += 1 + whole.size() / 500) CHECK(!parseGameSound(making::Bytes(whole.begin(), whole.begin() + (long)cut)));
		uint32_t dice = 11;
		auto roll = [&](size_t n) { dice = dice * 1664525u + 1013904223u; return (size_t)(dice >> 8) % n; };
		const making::Bytes little = making::banner(making::sound(std::vector<int16_t>(600, 900), std::vector<int16_t>(600, -900), 2, rate));
		int still = 0;
		for (int i = 0; i < 4000; i++)
		{
			making::Bytes bad = little;
			for (int k = 0; k < 3; k++) bad[k ? start + roll(256) : 0x84 + roll(4)] = (uint8_t)(roll(3) ? roll(256) : roll(2) * 255);
			if (i & 1) std::copy(little.begin() + 0x84, little.begin() + 0x88, bad.begin() + 0x84);
			if (const auto c = parseGameSound(bad)) { still++; CHECK(c->frames <= 4u * RATE && c->pcm.size() == c->frames * (size_t)c->channels); }
		}
		CHECK(still > 100 && still < 3900);
	}

	// a song: a slow line, so every sample says where it is
	auto line = [](size_t n, int low) { std::vector<int16_t> v(n); for (size_t i = 0; i < n; i++) v[i] = (int16_t)(low + (int)(i * 4000 / n)); return v; };
	wav(dir + "/a.wav", line(50000, 8000)); wav(dir + "/b.wav", line(50000, 8000)); wav(dir + "/c.wav", line(30000, 100));
	const auto a = readClip(dir + "/a.wav"), b = readClip(dir + "/b.wav"), c = readClip(dir + "/c.wav");
	{
		Mixer m;
		CHECK(!m.sounding() && !top(play(m, 1000)));
		m.song(a);
		std::vector<int16_t> o = play(m, 200000);
		// softly in, then steady, round and round, on both sides
		CHECK(o[2] < 20 && top(o) <= 12000 * .8f + 2);
		size_t bad = 0;
		for (size_t i = 100000; i < 200000; i++) { const float want = (8000 + (float)((i % 50000) * 4000 / 50000)) * .8f; if (i % 50000 > 60 && std::abs(o[2 * i] - want) > 12) bad++; if (o[2 * i] != o[2 * i + 1]) bad++; }
		CHECK(!bad);
		// the other mix of it: at the same place all the way, so the sum never leaves the line
		m.song(b); o = play(m, 100000); bad = 0;
		for (size_t i = 0; i < 100000; i++) if (i % 50000 > 60 && std::abs(o[2 * i] - (8000 + (float)((i % 50000) * 4000 / 50000)) * .8f) > 25) bad++;
		CHECK(!bad);
		m.song(b); CHECK(play(m, 100)[150] > 6000);	// (asked again: it plays on)
		// behind a page it is softer, and back again
		m.away(true); o = play(m, 48000); CHECK(top(o, 90000) < 12000 * .56f);
		m.away(false); o = play(m, 96000); CHECK(top(o, 150000) > 12000 * .75f);
		// a tune: after its moment, with room made for it, then the song is back
		wav(dir + "/t.wav", std::vector<int16_t>(60000, 0)); m.tune(readClip(dir + "/t.wav"), .24f);
		o = play(m, 11000); CHECK(o[2 * 5000] > 6000);
		o = play(m, 30000); CHECK(o[2 * 25000] < 3000 && o[2 * 25000] > 1000);
		o = play(m, 96000); CHECK(o[2 * 95000] > 6000);
		// only its first notes: the song is back long before the tune would be over, and the last of it fades
		m.tune(readClip(dir + "/t.wav"), .12f, .55f);
		o = play(m, 24000); CHECK(o[2 * 20000] < 3000);
		o = play(m, 48000); CHECK(o[2 * 47000] > 6000 && !m.tuning());
		// a click: the song steps back while it is loud, less than for a tune, and comes again
		wav(dir + "/still.wav", std::vector<int16_t>(24000, 0)); m.click(readClip(dir + "/still.wav"));
		o = play(m, 12000); CHECK(o[2 * 11000] > 3000 && o[2 * 11000] < 5000);
		o = play(m, 96000); CHECK(o[2 * 95000] > 6000);
		// a step from tile to tile: about a third as loud, and the song doesn't step back for it
		m.click(readClip(dir + "/still.wav"), true);
		o = play(m, 12000); CHECK(o[2 * 11000] > 6000);
		// changed its mind before the moment was over: nothing of the first is heard
		m.song(nullptr); play(m, 96000); CHECK(!m.sounding());
		wav(dir + "/loud.wav", std::vector<int16_t>(9600, 5000)); wav(dir + "/other.wav", std::vector<int16_t>(9600, 700));
		wav(dir + "/held.wav", std::vector<int16_t>(60000, 5000)); m.tune(readClip(dir + "/held.wav"), 0, .5f);
		o = play(m, 30000); CHECK(o[2 * 10000] == 5000 && o[2 * 23000] < 1200 && !o[2 * 25000] && !m.sounding());
		m.tune(readClip(dir + "/loud.wav"), .24f); play(m, 5000); m.tune(readClip(dir + "/other.wav"), .24f);
		o = play(m, 30000); CHECK(top(o) == 700 && !m.sounding());
		// clicks ring over each other; seven at once are six; too much is held at the top, never wrapped round
		for (int i = 0; i < 2; i++) m.click(readClip(dir + "/loud.wav"));
		o = play(m, 100); CHECK(o[50] == 10000);
		for (int i = 0; i < 9; i++) m.click(readClip(dir + "/loud.wav"));
		o = play(m, 100); CHECK(o[50] == 30000);
		for (int i = 0; i < 9; i++) { wav(dir + "/most.wav", std::vector<int16_t>(960, 30000)); m.click(readClip(dir + "/most.wav")); }
		o = play(m, 100); CHECK(*std::min_element(o.begin(), o.end()) >= 0 && top(o) == 32767);
		// quiet, and off
		play(m, 20000); m.clicks = .4f; m.click(readClip(dir + "/loud.wav")); CHECK(play(m, 10)[4] == 2000);
		play(m, 20000); m.clicks = 0; m.click(readClip(dir + "/loud.wav")); m.tune(readClip(dir + "/loud.wav"), 0); CHECK(!m.sounding());
		// a game: all gone within a third of a second
		m.clicks = 1; m.song(a); m.click(readClip(dir + "/loud.wav")); play(m, 4000); m.hush(); play(m, 15000); CHECK(!m.sounding());
		(void)c;
	}
	// how long the mixing takes here
	{
		Mixer m;
		m.song(day); play(m, 480); m.song(evening);
		for (int i = 0; i < 6; i++) m.click(readClip(music + "/clicks/start.wav"));
		m.tune(readClip(music + "/tunes/ocarina-1.wav"), 0);
		const auto t = std::chrono::steady_clock::now();
		play(m, RATE);
		printf("mixing: %.1f ms for a second of sound, all at once\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
	}

	// the player on a device
	mkdir((dir + "/clicks").c_str(), 0755); mkdir((dir + "/tunes").c_str(), 0755);
	wav(dir + "/clicks/pop.wav", std::vector<int16_t>(960, 9000));
	wav(dir + "/tunes/x.wav", std::vector<int16_t>(4800, 4000));
	{
		Player p(dir);
		std::this_thread::sleep_for(std::chrono::milliseconds(30));
		CHECK(fake::opened == 0);	// (not asked for before there is something to play)
		p.song("a"); p.song("a");
		CHECK(soon([] { return heard().size() > 200000; }) && fake::opened == 1 && top(heard()) > 9000);
		forget(); p.click("pop"); p.click("nothing");
		CHECK(soon([] { return top(heard()) > 15000; }));
		CHECK(p.has("x") && !p.has("none of that name"));
		p.song(""); CHECK(soon(endsSilent));
		forget(); p.tune("x"); CHECK(soon([] { return top(heard()) == 4000; }));
		CHECK(heard().size() > 2 * 40000);	// (only after a rest of a second on the tile)
		// a game that opens: all of its tune is heard before jingle() returns, a long one isn't waited for, none at all neither
		wav(dir + "/tunes/y.wav", std::vector<int16_t>(24000, 4100)); wav(dir + "/tunes/long.wav", std::vector<int16_t>(300000, 4200));
		CHECK(soon(endsSilent)); forget(); p.jingle("y");
		const auto all = heard();	// (one copy: heard() gives a new one each time)
		CHECK(std::count(all.begin(), all.end(), (int16_t)4100) >= 2 * 20000);
		const auto began = std::chrono::steady_clock::now();
		p.jingle("none of that name"); p.jingle(""); CHECK(std::chrono::steady_clock::now() - began < std::chrono::milliseconds(100));
		p.jingle("long"); CHECK(std::chrono::steady_clock::now() - began < std::chrono::milliseconds(Player::JINGLE + 900));
		p.release(); CHECK(fake::open == 0);
		// a game's own sound is heard to its end, and then the device is the game's
		p.song("b"); CHECK(soon([] { return top(heard()) > 5000; }));
		forget(); p.jingle(own); p.release();
		{ const auto h = heard(); CHECK(own && h.size() / 2 >= own->frames && std::count_if(h.begin(), h.end(), [](int16_t v) { return std::abs((int)v) > 5000; }) > 50000 && fake::open == 0); }
		p.levels(0, 1); const auto off = std::chrono::steady_clock::now(); p.jingle(own); CHECK(std::chrono::steady_clock::now() - off < std::chrono::milliseconds(100)); p.levels(1, 1);
		// a game: closed when release() returns, though a song was playing, and it stays closed
		p.song("a"); forget(); CHECK(soon([] { return top(heard()) > 5000; }));
		p.release(); CHECK(fake::open == 0);
		std::this_thread::sleep_for(std::chrono::milliseconds(60)); CHECK(fake::open == 0);
		// after it the same song again
		forget(); p.song("a"); CHECK(soon([] { return top(heard()) > 5000; }));
		p.release();
		// a song asked for just before the game doesn't open the device under it
		p.song("b"); p.release(); std::this_thread::sleep_for(std::chrono::milliseconds(60)); CHECK(fake::open == 0);
		// a device that can't be opened isn't asked for all the time, and release() doesn't wait for it
		fake::refuse = true; p.song("a"); p.click("pop");
		std::this_thread::sleep_for(std::chrono::milliseconds(300));
		CHECK(fake::refused >= 1 && fake::refused <= 2);
		const auto t = std::chrono::steady_clock::now();
		p.release(); CHECK(std::chrono::steady_clock::now() - t < std::chrono::milliseconds(500));
		fake::refuse = false;
		p.song("missing"); p.click("pop"); CHECK(soon([] { return fake::open == 1; }));	// (not there: no harm)
	}
	CHECK(fake::open == 0);
	// The beat of the songs that have a drum, and a sound of the media player's own: the menu's song makes room for it,
	// it can wait, and it is over at its end
	{
		const struct { const char* n; float bpm; } SONGS[] = { { "bubbles", 96 }, { "plaza", 112 }, { "weekend", 112 } };
		for (const auto& s : SONGS)
		{
			const auto c = readClip(music + "/" + s.n + ".wav");
			CHECK(c != nullptr);
			if (!c) continue;
			Beat b;
			Reader r(c);
			std::vector<float> mono(480);
			while (!r.done()) { int n = 0; for (float l, x; n < 480 && !r.done(); n++) { r.next(l, x); mono[(size_t)n] = (l + x) / 65536; } b.feed(mono.data(), n); }
			const double want = (double)c->frames / RATE * s.bpm / 60;
			if (std::abs(b.bpm() - s.bpm) > 1.5f || std::abs(b.beats() - want) > 8) { printf("%s: %.1f a minute, %.1f beats of %.1f\n", s.n, b.bpm(), b.beats(), want); CHECK(!"its beat"); }
		}
		struct Tone : Source
		{
			size_t left = RATE;
			size_t take(int16_t* o, size_t n) override { n = std::min(n, left); left -= n; for (size_t i = 0; i < 2 * n; i++) o[i] = 9000; return n; }
			bool done() override { return !left; }
		};
		Mixer m;
		m.song(readClip(music + "/home.wav"));
		play(m, RATE);
		m.own(std::make_shared<Tone>());
		play(m, RATE / 4);
		auto v = play(m, 480);
		CHECK(top(v) > 8900 && top(v) < 9200 && m.sounding() && std::abs(m.played().at - .26) < .001);
		m.hold(true);
		play(m, RATE / 2);
		{ const int t = top(play(m, RATE / 2)); if (t <= 300) printf("menu song at %d, own at %.2f\n", t, m.played().at); CHECK(t > 300 && std::abs(m.played().at - .26) < .08); }	// (the menu's song again)
		m.hold(false);
		play(m, RATE);
		CHECK(m.played().over && m.own(nullptr) != nullptr && !m.played().over);
	}

	printf(fails ? "%d checks failed\n" : "the menu's music and clicks: ok\n", fails);
	return fails ? 1 : 0;
}
