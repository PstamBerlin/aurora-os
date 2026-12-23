#include "gameicon.h"
#include <cstdio>
#include <cstring>
#include <strings.h>

namespace aurora {
namespace {

bool readAt(FILE* f, uint64_t at, void* to, size_t n) { return fseeko(f, (off_t)at, SEEK_SET) == 0 && fread(to, 1, n, f) == n; }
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

GameInfo nds(FILE* f)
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

GameInfo smdh(FILE* f, uint64_t at)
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

GameInfo threedsx(FILE* f)
{
	uint8_t h[0x2c];
	// "3DSX", then the header's size: an extended header (0x2c) says where the SMDH is
	if (!readAt(f, 0, h, sizeof h) || memcmp(h, "3DSX", 4) != 0 || le16(h + 4) < 0x2c || le32(h + 0x24) < 0x36c0) return GameInfo();
	return smdh(f, le32(h + 0x20));
}

GameInfo ncch(FILE* f, uint64_t base)
{
	uint8_t h[0x200], e[0x200];
	if (!readAt(f, base, h, sizeof h) || memcmp(h + 0x100, "NCCH", 4) != 0) return GameInfo();
	if (!(h[0x188 + 7] & 4)) return GameInfo();	// encrypted (no NoCrypto flag): left alone
	uint64_t exefs = base + (uint64_t)le32(h + 0x1a0) * 0x200;
	if (!readAt(f, exefs, e, sizeof e)) return GameInfo();
	for (int i = 0; i < 10; i++)
		if (memcmp(e + i * 16, "icon\0\0\0\0", 8) == 0) return smdh(f, exefs + 0x200 + le32(e + i * 16 + 8));
	return GameInfo();
}

GameInfo cci(FILE* f)
{
	uint8_t h[0x200];
	if (!readAt(f, 0, h, sizeof h) || memcmp(h + 0x100, "NCSD", 4) != 0) return GameInfo();
	return ncch(f, (uint64_t)le32(h + 0x120) * 0x200);
}

}

GameInfo readGameInfo(const std::string& path)
{
	size_t dot = path.rfind('.');
	const char* ext = dot == std::string::npos ? "" : path.c_str() + dot + 1;
	FILE* f = fopen(path.c_str(), "rb");
	if (!f) return GameInfo();
	GameInfo g;
	if (!strcasecmp(ext, "nds")) g = nds(f);
	else if (!strcasecmp(ext, "3dsx")) g = threedsx(f);
	else if (!strcasecmp(ext, "cci") || !strcasecmp(ext, "3ds")) g = cci(f);
	else if (!strcasecmp(ext, "cxi")) g = ncch(f, 0);
	fclose(f);
	return g;
}

}
