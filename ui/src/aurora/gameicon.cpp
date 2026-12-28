#include "gameicon.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <vector>
#ifdef HAVE_ZSTD
#include <zstd.h>
#endif

namespace aurora {
namespace {

uint32_t le32(const uint8_t* p);

// A game file to read from: as it is, or a .zcci (Azahar's compressed card: a "Z3DS" header, then the card
// in zstd's seekable format, many small frames and a table of their sizes at the end), of which only the frames that
// hold the icon are unpacked. Without zstd in the build a .zcci has no icon, as before.
struct Src
{
	FILE* file = nullptr;
	bool packed = false;
	struct Frame { uint64_t at, from; uint32_t size, holds; };	// at: in the file; from: in the card
	std::vector<Frame> frames;
	std::vector<uint8_t> open;	// the frame unpacked last
	size_t which = (size_t)-1;
};

bool raw(FILE* f, uint64_t at, void* to, size_t n) { return fseeko(f, (off_t)at, SEEK_SET) == 0 && fread(to, 1, n, f) == n; }

// the table at the end of a seekable file: a skippable frame of (packed size, unpacked size[, checksum]) for each
// frame, then how many, a flag byte and 0x8F92EAB1
bool openPacked(Src& s)
{
	uint8_t h[0x20], foot[9];
	if (!raw(s.file, 0, h, sizeof h) || memcmp(h, "Z3DS", 4) != 0 || h[8] != 1) return false;
	const uint64_t start = (uint64_t)(h[10] | h[11] << 8) + le32(h + 12);
	const uint64_t size = le32(h + 16) | (uint64_t)le32(h + 20) << 32;
	if (size < 17 || !raw(s.file, start + size - 9, foot, 9) || le32(foot + 5) != 0x8F92EAB1u) return false;
	const uint32_t count = le32(foot);
	const size_t each = foot[4] & 0x80 ? 12 : 8;
	if (!count || count > (1u << 22) || (uint64_t)count * each + 17 > size) return false;
	std::vector<uint8_t> table(count * each);
	if (!raw(s.file, start + size - 9 - table.size(), table.data(), table.size())) return false;
	uint64_t at = start, from = 0;
	for (uint32_t i = 0; i < count; i++)
	{
		const uint32_t packed = le32(&table[i * each]), holds = le32(&table[i * each + 4]);
		if (packed > (64u << 20) || holds > (64u << 20)) return false;	// (they are 256 KB)
		s.frames.push_back({at, from, packed, holds});
		at += packed; from += holds;
	}
	s.packed = true;
	return true;
}

bool readAt(Src& s, uint64_t at, void* to, size_t n)
{
	if (!s.packed) return raw(s.file, at, to, n);
#ifdef HAVE_ZSTD
	uint8_t* out = (uint8_t*)to;
	while (n)
	{
		// the frame that holds this place (they are in order: halve the list)
		size_t lo = 0, hi = s.frames.size();
		while (lo + 1 < hi) { const size_t mid = (lo + hi) / 2; if (s.frames[mid].from <= at) lo = mid; else hi = mid; }
		if (lo >= s.frames.size()) return false;
		const Src::Frame& fr = s.frames[lo];
		if (at < fr.from || at >= fr.from + fr.holds) return false;
		if (s.which != lo)
		{
			std::vector<uint8_t> in(fr.size);
			s.open.resize(fr.holds);
			s.which = (size_t)-1;
			if (!raw(s.file, fr.at, in.data(), in.size())) return false;
			if (ZSTD_decompress(s.open.data(), s.open.size(), in.data(), in.size()) != fr.holds) return false;
			s.which = lo;
		}
		const size_t take = std::min<uint64_t>(n, fr.from + fr.holds - at);
		memcpy(out, &s.open[at - fr.from], take);
		out += take; at += take; n -= take;
	}
	return true;
#else
	(void)at; (void)to; (void)n;
	return false;
#endif
}
uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
uint16_t le16(const uint8_t* p) { return p[0] | p[1] << 8; }

// UTF-16 to UTF-8, up to the first end of line (a DS banner's second and third lines are the maker)
std::string utf8(const uint8_t* p, int units)
{
	std::string s;
	for (int i = 0; i < units; i++)
	{
		uint32_t c = le16(p + i * 2);
		if (c == 0 || c == '\n') break;
		if (c >= 0xd800 && c <= 0xdfff) continue;
		if (c < 0x80) s += (char)c;
		else if (c < 0x800) { s += (char)(0xc0 | c >> 6); s += (char)(0x80 | (c & 63)); }
		else { s += (char)(0xe0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
	}
	return s;
}

GameInfo nds(Src& f)
{
	GameInfo g;
	uint8_t at[4], b[0x440];
	if (!readAt(f, 0x68, at, 4) || le32(at) == 0 || !readAt(f, le32(at), b, sizeof b)) return g;
	const uint8_t *bits = b + 0x20, *pal = b + 0x220;
	g.icon.w = g.icon.h = 32;
	g.icon.px.assign(32 * 32, 0);
	bool any = false;
	for (int y = 0; y < 32; y++)
		for (int x = 0; x < 32; x++)
		{
			// sixteen 8x8 tiles, 4 bits a pixel, the left pixel in the low half
			int o = ((y / 8) * 4 + x / 8) * 32 + (y % 8) * 4 + (x % 8) / 2;
			int i = x & 1 ? bits[o] >> 4 : bits[o] & 15;
			if (!i) continue;	// colour 0: see through
			uint16_t c = le16(pal + i * 2);
			uint32_t r = (c & 31) * 255 / 31, gg = (c >> 5 & 31) * 255 / 31, bl = (c >> 10 & 31) * 255 / 31;
			g.icon.px[y * 32 + x] = 0xff000000u | r << 16 | gg << 8 | bl;
			any = true;
		}
	if (!any) g.icon = Picture();
	g.title = utf8(b + 0x340, 128);	// English
	return g;
}

GameInfo smdh(Src& f, uint64_t at)
{
	GameInfo g;
	std::vector<uint8_t> b(0x36c0);
	if (!readAt(f, at, b.data(), b.size()) || memcmp(b.data(), "SMDH", 4) != 0) return g;
	g.title = utf8(b.data() + 8 + 0x200, 64);	// the second entry: English, its short name
	g.icon.w = g.icon.h = 48;
	g.icon.px.assign(48 * 48, 0);
	const uint8_t* p = b.data() + 0x24c0;
	for (int ty = 0; ty < 48; ty += 8)
		for (int tx = 0; tx < 48; tx += 8)
			for (int i = 0; i < 64; i++, p += 2)
			{
				// inside a tile the pixels go in Z order
				int x = (i & 1) | (i >> 1 & 2) | (i >> 2 & 4), y = (i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4);
				uint16_t c = le16(p);
				uint32_t r = (c >> 11) * 255 / 31, gg = (c >> 5 & 63) * 255 / 63, bl = (c & 31) * 255 / 31;
				g.icon.px[(ty + y) * 48 + tx + x] = 0xff000000u | r << 16 | gg << 8 | bl;
			}
	return g;
}

GameInfo threedsx(Src& f)
{
	uint8_t h[0x2c];
	// "3DSX", then the header's size: an extended header (0x2c) says where the SMDH is
	if (!readAt(f, 0, h, sizeof h) || memcmp(h, "3DSX", 4) != 0 || le16(h + 4) < 0x2c || le32(h + 0x24) < 0x36c0) return GameInfo();
	return smdh(f, le32(h + 0x20));
}

// where a file of the ExeFS is, and how long; false: there is none, or the game is encrypted (no NoCrypto flag) and
// left alone
bool inExefs(Src& f, uint64_t base, const char* name, uint64_t& at, uint32_t& size)
{
	uint8_t h[0x200], e[0x200];
	char want[8] = {};
	for (int i = 0; i < 8 && name[i]; i++) want[i] = name[i];
	if (!readAt(f, base, h, sizeof h) || memcmp(h + 0x100, "NCCH", 4) != 0 || !(h[0x188 + 7] & 4)) return false;
	const uint64_t exefs = base + (uint64_t)le32(h + 0x1a0) * 0x200;
	if (!readAt(f, exefs, e, sizeof e)) return false;
	for (int i = 0; i < 10; i++)
		if (memcmp(e + i * 16, want, 8) == 0) { at = exefs + 0x200 + le32(e + i * 16 + 8); size = le32(e + i * 16 + 12); return true; }
	return false;
}

// where the game itself begins: a card (.cci, .3ds, .zcci) has it as its first partition, a .cxi is one
bool program(Src& f, const char* ext, uint64_t& base)
{
	uint8_t h[0x200];
	base = 0;
	if (!strcasecmp(ext, "cxi")) return true;
	if (!strcasecmp(ext, "zcci")) { if (!openPacked(f)) return false; }
	else if (strcasecmp(ext, "cci") && strcasecmp(ext, "3ds")) return false;
	if (!readAt(f, 0, h, sizeof h) || memcmp(h + 0x100, "NCSD", 4) != 0) return false;
	base = (uint64_t)le32(h + 0x120) * 0x200;
	return true;
}

const char* extension(const std::string& path)
{
	const size_t dot = path.rfind('.');
	return dot == std::string::npos ? "" : path.c_str() + dot + 1;
}

}

std::vector<uint8_t> readExefs(const std::string& path, const char* name)
{
	std::vector<uint8_t> out;
	Src f;
	f.file = fopen(path.c_str(), "rb");
	if (!f.file) return out;
	uint64_t base, at;
	uint32_t size;
	if (program(f, extension(path), base) && inExefs(f, base, name, at, size) && size && size <= (4u << 20))
	{
		out.resize(size);
		if (!readAt(f, at, out.data(), size)) out.clear();
	}
	fclose(f.file);
	return out;
}

GameInfo readGameInfo(const std::string& path)
{
	const char* ext = extension(path);
	FILE* file = fopen(path.c_str(), "rb");
	if (!file) return GameInfo();
	Src f;
	f.file = file;
	GameInfo g;
	uint64_t base, at;
	uint32_t size;
	if (!strcasecmp(ext, "nds")) g = nds(f);
	else if (!strcasecmp(ext, "3dsx")) g = threedsx(f);
	else if (program(f, ext, base) && inExefs(f, base, "icon", at, size)) g = smdh(f, at);
	fclose(file);
	return g;
}

}
