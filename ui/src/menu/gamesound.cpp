#include "gamesound.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include "aurora/gameicon.h"

namespace menu {

namespace {

const double LONGEST = 4;	// seconds; the consoles allow three
const float LOUDEST = 21000;	// as our own tunes at most, whatever the file has

struct Bytes	// all that is read goes through here: past the end there are only zeros
{
	const std::vector<uint8_t>& b;
	bool has(size_t at, size_t n) const { return at <= b.size() && n <= b.size() - at; }
	uint8_t u8(size_t at) const { return at < b.size() ? b[at] : 0; }
	uint16_t u16(size_t at) const { return (uint16_t)(u8(at) | u8(at + 1) << 8); }
	int16_t s16(size_t at) const { return (int16_t)u16(at); }
	uint32_t u32(size_t at) const { return u16(at) | (uint32_t)u16(at + 2) << 16; }
	bool is(size_t at, const char* four) const { return has(at, 4) && !memcmp(&b[at], four, 4); }
};

// Four bits for each sample: eight bytes hold fourteen, the first byte says how much a step is worth and which of eight
// pairs of numbers guesses the next sample from the last two
std::vector<int16_t> packed(const Bytes& f, size_t data, size_t info, size_t n)
{
	std::vector<int16_t> out(n);
	int one = f.s16(info + 0x22), two = f.s16(info + 0x24), a = 0, b = 0, scale = 0;
	for (size_t i = 0; i < n; i++)
	{
		const size_t block = data + i / 14 * 8, in = i % 14;
		if (!in)
		{
			const int head = f.u8(block), pair = head >> 4 & 7;
			scale = 1 << std::min(head & 15, 12);
			a = f.s16(info + (size_t)pair * 4); b = f.s16(info + (size_t)pair * 4 + 2);
		}
		const int byte = f.u8(block + 1 + in / 2), nibble = in & 1 ? byte & 15 : byte >> 4, step = nibble > 7 ? nibble - 16 : nibble;
		const int64_t v = ((int64_t)step * scale * 2048 + 1024 + (int64_t)a * one + (int64_t)b * two) >> 11;
		two = one;
		one = (int)std::max<int64_t>(-32768, std::min<int64_t>(32767, v));
		out[i] = (int16_t)one;
	}
	return out;
}

}

std::shared_ptr<const Clip> parseGameSound(const std::vector<uint8_t>& banner)
{
	const Bytes f{banner};
	const size_t at = f.u32(0x84);
	if (!f.is(0, "CBMD") || at < 0x88 || !f.is(at, "CWAV") || f.u16(at + 4) != 0xfeff) return nullptr;
	const size_t info = at + f.u32(at + 24), data = at + f.u32(at + 36);
	if (!f.is(info, "INFO") || !f.is(data, "DATA")) return nullptr;
	const int codec = f.u8(info + 8);
	const uint32_t rate = f.u32(info + 12), frames = f.u32(info + 20), channels = f.u32(info + 28);
	if (codec > 2 || rate < 4000 || rate > 96000 || !frames || !channels || channels > 8) return nullptr;
	const size_t n = (size_t)std::min((double)frames, LONGEST * rate);

	std::vector<int16_t> side[2];
	const size_t sides = std::min(channels, 2u);
	for (size_t c = 0; c < sides; c++)
	{
		const size_t of = info + 28 + f.u32(info + 36 + 8 * c), from = data + 8 + f.u32(of + 4), numbers = of + f.u32(of + 12);
		const size_t size = codec == 0 ? n : codec == 1 ? n * 2 : (n + 13) / 14 * 8;
		if (!f.has(of, 20) || !f.has(from, size) || (codec == 2 && !f.has(numbers, 0x26))) return nullptr;
		if (codec == 2) { side[c] = packed(f, from, numbers, n); continue; }
		side[c].resize(n);
		for (size_t i = 0; i < n; i++) side[c][i] = codec ? f.s16(from + 2 * i) : (int16_t)((int8_t)f.u8(from + i) * 256);
	}

	// at the player's own rate: a curve through the four samples around each place
	auto clip = std::make_shared<Clip>();
	clip->channels = (int)sides;
	clip->frames = (size_t)((double)n * RATE / rate);
	if (!clip->frames) return nullptr;
	clip->pcm.resize(clip->frames * sides);
	float most = 1;
	for (size_t c = 0; c < sides; c++) for (int16_t v : side[c]) most = std::max(most, std::fabs((float)v));
	const float loud = std::min(1.f, LOUDEST / most);
	const size_t soft = std::min<size_t>(clip->frames, RATE / 100);	// (it may stop in the middle of a wave)
	for (size_t i = 0; i < clip->frames; i++)
	{
		const double where = (double)i * rate / RATE;
		const int64_t k = (int64_t)where;
		const float x = (float)(where - (double)k), end = std::min(1.f, (float)(clip->frames - 1 - i) / (float)soft);
		for (size_t c = 0; c < sides; c++)
		{
			auto s = [&](int64_t j) { return (float)side[c][(size_t)std::max<int64_t>(0, std::min<int64_t>((int64_t)n - 1, j))]; };
			const float p = s(k - 1), q = s(k), r = s(k + 1), t = s(k + 2);
			const float v = q + .5f * x * (r - p + x * (2 * p - 5 * q + 4 * r - t + x * (3 * (q - r) + t - p)));
			clip->pcm[i * sides + c] = (int16_t)std::lround(std::max(-32767.f, std::min(32767.f, v * loud * end)));
		}
	}
	return clip;
}

std::shared_ptr<const Clip> readGameSound(const std::string& path)
{
	return parseGameSound(aurora::readExefs(path, "banner"));
}

}
