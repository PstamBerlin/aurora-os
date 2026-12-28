// What Aurora's menu sounds like at any moment, mixed: a song that goes round, the first notes of the tune of what is
// chosen (all of it when a game opens) and the clicks, which ring out over each other. The song is quieter under both.
// It only counts samples, so it is tested on any PC; player.cpp gives what comes out to the speakers. Everything is 48 kHz.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "beat.h"

namespace menu {

const int RATE = 48000;

// a sound read from a WAV file: plain 16 bit, or IMA ADPCM (a quarter of the size), which is unpacked as it plays
struct Clip
{
	int channels = 1;
	size_t frames = 0;
	std::vector<int16_t> pcm;
	std::vector<uint8_t> packed;
	size_t block = 0, per = 0;	// packed: bytes in a block, and frames
};

inline std::shared_ptr<const Clip> readClip(const std::string& path)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (!f) return nullptr;
	std::vector<uint8_t> b;
	if (fseek(f, 0, SEEK_END) == 0)
	{
		const long size = ftell(f);
		if (size > 0 && size < 64 << 20) b.resize((size_t)size);
		rewind(f);
	}
	const bool whole = !b.empty() && fread(b.data(), 1, b.size(), f) == b.size();
	fclose(f);
	if (!whole || b.size() < 12 || memcmp(b.data(), "RIFF", 4) || memcmp(b.data() + 8, "WAVE", 4)) return nullptr;
	auto word = [&](size_t at, int n) { uint32_t v = 0; while (n--) v = v << 8 | b[at + (size_t)n]; return v; };
	auto c = std::make_shared<Clip>();
	uint32_t kind = 0, rate = 0, bits = 0, fact = 0;
	for (size_t at = 12; at + 8 <= b.size();)
	{
		const size_t len = word(at + 4, 4), from = at + 8;
		if (!memcmp(&b[at], "data", 4))
		{
			const size_t n = std::min(len, b.size() - from), ch = (size_t)c->channels;
			if (rate != (uint32_t)RATE || (ch != 1 && ch != 2)) return nullptr;
			if (kind == 1 && bits == 16)
			{
				c->frames = n / 2 / ch;
				c->pcm.resize(c->frames * ch);
				for (size_t i = 0; i < c->pcm.size(); i++) c->pcm[i] = (int16_t)word(from + 2 * i, 2);
			}
			else if (kind == 0x11 && bits == 4 && c->block >= 8 * ch && c->block % (4 * ch) == 0)
			{
				c->per = (c->block - 4 * ch) * 2 / ch + 1;
				c->packed.assign(b.begin() + (long)from, b.begin() + (long)(from + n / c->block * c->block));
				c->frames = n / c->block * c->per;
				if (fact) c->frames = std::min<size_t>(c->frames, fact);	// (the last block is filled up)
			}
			return c->frames ? c : nullptr;
		}
		if (len > b.size() - from) return nullptr;
		if (!memcmp(&b[at], "fmt ", 4) && len >= 16)
		{
			kind = word(from, 2); c->channels = (int)word(from + 2, 2); rate = word(from + 4, 4);
			c->block = word(from + 12, 2); bits = word(from + 14, 2);
		}
		if (!memcmp(&b[at], "fact", 4) && len >= 4) fact = word(from, 4);
		at = from + len + (len & 1);
	}
	return nullptr;
}

// where one sound is
class Reader
{
public:
	size_t at = 0;		// its next frame
	std::shared_ptr<const Clip> clip;

	Reader() = default;
	explicit Reader(std::shared_ptr<const Clip> c, size_t from = 0) : at(from), clip(std::move(c)) {}
	bool done() const { return !clip || at >= clip->frames; }
	void next(float& l, float& r)	// not when done()
	{
		const size_t ch = (size_t)clip->channels;
		const int16_t* s;
		if (clip->packed.empty()) s = &clip->pcm[at * ch];
		else
		{
			if (at / clip->per != have) unpack(at / clip->per);
			s = &open[at % clip->per * ch];
		}
		at++;
		l = s[0]; r = s[ch - 1];
	}

private:
	size_t have = (size_t)-1;	// the block that is unpacked
	std::vector<int16_t> open;

	void unpack(size_t which)
	{
		static const int STEP[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
			157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272,
			2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385,
			24623, 27086, 29794, 32767 };
		static const int MOVE[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
		have = which;
		const size_t ch = (size_t)clip->channels;
		const uint8_t* b = &clip->packed[which * clip->block];
		open.resize(clip->per * ch);
		for (size_t c = 0; c < ch; c++)
		{
			int v = (int16_t)(b[4 * c] | b[4 * c + 1] << 8), step = std::min<int>(88, b[4 * c + 2]);
			open[c] = (int16_t)v;
			// after the heads: four bytes of one side, four of the other, the low half of a byte first
			for (size_t i = 0; i + 1 < clip->per; i++)
			{
				const uint8_t two = b[4 * ch + i / 8 * 4 * ch + 4 * c + i % 8 / 2];
				const int n = i % 2 ? two >> 4 : two & 15, s = STEP[step];
				int d = s >> 3;
				if (n & 4) d += s;
				if (n & 2) d += s >> 1;
				if (n & 1) d += s >> 2;
				v = std::max(-32768, std::min(32767, n & 8 ? v - d : v + d));
				step = std::max(0, std::min(88, step + MOVE[n & 7]));
				open[(i + 1) * ch + c] = (int16_t)v;
			}
		}
	}
};

// a sound that is still being read while it plays (the media player's songs): always left and right
class Source
{
public:
	virtual ~Source() = default;
	virtual size_t take(int16_t* out, size_t frames) = 0;	// how many there were: fewer when it isn't read fast enough
	virtual bool done() = 0;				// nothing more will come
};

// how far the media player's sound is
struct Played { double at = 0; bool over = false; };

// what the media player asks of whoever plays its sounds (Player; the tests have their own)
class Speaker
{
public:
	virtual ~Speaker() = default;
	virtual void own(std::shared_ptr<Source> s) = 0;	// from now on, or none; the menu's songs keep quiet meanwhile
	virtual void hold(bool on) = 0;
	virtual Played played() = 0;				// seconds of it that were heard
	virtual void hear(Heard& h) = 0;
};

class Mixer
{
public:
	float clicks = 1, songs = 1;	// how loud (Settings)

	// the media player's; the one before comes back, to be let go where nothing waits for it
	std::shared_ptr<Source> own(std::shared_ptr<Source> s)
	{
		std::swap(mine, s);
		taken = 0; over = held = false; gain = 0;
		beat = Beat();
		std::fill(wave.begin(), wave.end(), 0.f);
		return s;
	}
	void hold(bool on) { held = on; }
	Played played() const { return { (double)taken / RATE, over }; }
	void hear(Heard& h) const
	{
		for (int i = 0; i < Heard::WAVE; i++) h.wave[i] = wave[(newest + (size_t)i) % Heard::WAVE];
		h.beats = beat.beats(); h.bpm = beat.bpm();
	}

	// The song from now on, or none. It comes softly while the one before it goes; one as long as that goes on at the
	// same place (day and evening are two mixes of one song).
	void song(std::shared_ptr<const Clip> c)
	{
		if (c == now.sound.clip && (!c || now.to > 0)) return;
		if (now.sound.clip) { before = std::move(now); before.to = 0; }
		now = Voice();
		if (!c) return;
		const bool same = before.sound.clip && before.sound.clip->frames == c->frames;
		now.sound = Reader(std::move(c), same ? before.sound.at : 0);
		now.level = 0; now.to = 1;
		now.speed = 1 / ((before.sound.clip ? 1.6f : .8f) * RATE);
		before.speed = 1 / (1.6f * RATE);
	}
	// a page is open: the song goes on as if in the next room
	void away(bool on) { far = on; }
	// soft: one of many in a row (a step from tile to tile): quiet, and the song doesn't step back for it
	void click(std::shared_ptr<const Clip> c, bool soft = false)
	{
		if (!c || clicks <= 0) return;
		if (ringing.size() >= 6) ringing.erase(ringing.begin());
		ringing.emplace_back();
		ringing.back().sound = Reader(std::move(c));
		if (soft) { ringing.back().soft = true; ringing.back().level = ringing.back().to = SOFT; }
	}
	// a game's tune, after a moment (so nothing plays while tiles go by); none: the one that plays goes away.
	// most: only so many seconds of it, the last of them fading (0: all of it)
	void tune(std::shared_ptr<const Clip> c, float after, float most = 0)
	{
		// (one that hasn't begun yet is just forgotten)
		if (playing.sound.clip && !wait) { going = std::move(playing); going.to = 0; going.speed = 1 / (.06f * RATE); }
		playing = Voice();
		wait = 0;
		if (!c || clicks <= 0) return;
		ends = most > 0 ? std::min(c->frames, (size_t)(most * RATE)) : c->frames;
		playing.sound = Reader(std::move(c));
		wait = (size_t)(after * RATE);
	}
	bool tuning() const { return playing.sound.clip != nullptr; }
	void hush()	// a game starts: everything goes within a third of a second
	{
		const float s = 1 / (.3f * RATE);
		for (Voice& v : ringing) { v.to = 0; v.speed = s; }
		tune(nullptr, 0);
		if (now.sound.clip) { before = std::move(now); now = Voice(); }
		before.to = 0; before.speed = s;
	}
	void drop() { ringing.clear(); playing = going = Voice(); }	// the short ones forgotten (no device to play them)
	bool sounding() const { return (mine && !over && (!held || gain > 0)) || now.sound.clip || before.sound.clip || playing.sound.clip || going.sound.clip || !ringing.empty(); }

	void render(int16_t* out, int frames)	// left and right
	{
		const float slow = 1 / (.14f * RATE), quick = 1 / (.05f * RATE), back = 1 / (.35f * RATE);
		const size_t own = ownBlock(frames);
		for (int i = 0; i < frames; i++)
		{
			float l = 0, r = 0;
			now.add(l, r, true); before.add(l, r, true);
			// behind a page: less of the high notes (about 850 Hz), and softer
			air += ((far ? .105f : 1.f) - air) * slow;
			near += ((far ? .55f : .8f) - near) * slow;
			for (int k = 0; k < 2; k++)
			{
				float& a = low[k][0]; float& b = low[k][1];
				a += air * ((k ? r : l) - a);
				b += air * (a - b);
			}
			// room for a tune, up to a moment before its end, and some for a click while it is still loud
			const bool room = playing.sound.clip && wait < (size_t)RATE / 12 && playing.sound.at + (size_t)RATE * (whole() ? 40 : 15) / 100 < ends;
			bool rings = false;
			for (const Voice& v : ringing) rings = rings || (v.sound.clip && !v.soft && v.sound.at + (size_t)RATE * 3 / 20 < v.sound.clip->frames);
			duck += ((room ? .22f : rings && clicks > 0 ? .42f : 1.f) - duck) * (room || rings ? quick : back);
			if (playing.sound.clip && !whole() && playing.sound.at + (size_t)FADE >= ends) { playing.to = 0; playing.speed = 1.f / FADE; }
			yield += ((mine && !over && !held ? 0.f : 1.f) - yield) * quick;
			l = low[0][1] * near * duck * songs * yield; r = low[1][1] * near * duck * songs * yield;
			// (your own music only steps back a little)
			if ((size_t)i < own) { const float mild = .5f + duck / 2; l += block[2 * (size_t)i] * mild; r += block[2 * (size_t)i + 1] * mild; }
			float cl = 0, cr = 0;
			going.add(cl, cr, false);
			if (wait) wait--; else playing.add(cl, cr, false);
			for (Voice& v : ringing) v.add(cl, cr, false);
			l += cl * clicks; r += cr * clicks;
			out[2 * i] = (int16_t)std::lround(std::max(-32767.f, std::min(32767.f, l)));
			out[2 * i + 1] = (int16_t)std::lround(std::max(-32767.f, std::min(32767.f, r)));
		}
		ringing.erase(std::remove_if(ringing.begin(), ringing.end(), [](const Voice& v) { return !v.sound.clip; }), ringing.end());
	}

private:
	struct Voice
	{
		Reader sound;
		float level = 1, to = 1, speed = 0;
		bool soft = false;
		void add(float& l, float& r, bool round)
		{
			if (!sound.clip) return;
			if (level < to) level = std::min(to, level + speed);
			else if (level > to) level = std::max(to, level - speed);
			if (sound.done() && round) sound.at = 0;
			if (sound.done() || (level <= 0 && to <= 0)) { *this = Voice(); return; }
			float a, b;
			sound.next(a, b);
			l += a * level; r += b * level;
		}
	};
	Voice now, before, playing, going;
	std::vector<Voice> ringing;
	static constexpr float SOFT = .35f;
	static constexpr int FADE = RATE / 5;	// how long the first notes of a tune take to go
	size_t wait = 0, ends = 0;	// ends: the frame the tune that plays is over at
	bool whole() const { return playing.sound.clip && ends >= playing.sound.clip->frames; }
	bool far = false;
	float air = 1, near = .8f, duck = 1, low[2][2] = {};

	std::shared_ptr<Source> mine;
	bool held = false, over = false;
	size_t taken = 0, newest = 0;
	float gain = 0, yield = 1;	// it comes and goes within a moment, so nothing cracks
	std::vector<int16_t> block;
	std::vector<float> mono, wave = std::vector<float>(Heard::WAVE, 0.f);
	Beat beat;
	size_t ownBlock(int frames)	// the next piece of it, into block
	{
		if (!mine || over || (held && gain <= 0)) return 0;
		block.resize((size_t)frames * 2);
		// (held: only as much as it takes to fade, so it goes on where it stopped)
		const size_t want = held ? std::min((size_t)frames, (size_t)(gain * .06f * RATE) + 1) : (size_t)frames, n = mine->take(block.data(), want);
		if (n < want && mine->done()) over = true;
		mono.resize(n);
		for (size_t i = 0; i < n; i++)
		{
			gain = held ? std::max(0.f, gain - 1 / (.06f * RATE)) : std::min(1.f, gain + 1 / (.03f * RATE));
			for (size_t k = 2 * i; k < 2 * i + 2; k++) block[k] = (int16_t)(block[k] * gain);
			mono[i] = (block[2 * i] + block[2 * i + 1]) / 65536.f;
			wave[newest] = mono[i];
			newest = (newest + 1) % Heard::WAVE;
		}
		beat.feed(mono.data(), (int)n);
		taken += n;
		return n;
	}
};

}
