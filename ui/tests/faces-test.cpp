// Aurora Buddies' faces for 3DS games: the file made, then opened as the 3DS core opens it (ncch_container.cpp, the
// games' own RomFS code) and every part looked at as a game does. faces-test [file to write it to]
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "../src/buddies/buddy.h"
#include "../src/buddies/res.h"
using namespace buddies;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)
typedef std::vector<uint8_t> V;
static uint32_t u32(const V& v, size_t at) { return at + 4 <= v.size() ? v[at] | v[at + 1] << 8 | v[at + 2] << 16 | (uint32_t)v[at + 3] << 24 : 0xdeadbeef; }
static int u16(const V& v, size_t at) { return at + 2 <= v.size() ? v[at] | v[at + 1] << 8 : -1; }

int main(int argc, char** argv)
{
	const V app = facePackage();
	if (argc > 1) if (FILE* f = fopen(argv[1], "wb")) { fwrite(app.data(), 1, app.size(), f); fclose(f); }
	CHECK(packageRevision(app) == REVISION && packageRevision(V(0x200)) == 0 && packageRevision(V()) == 0);

	// The package: "NCCH", not locked, without the older kind's sign (a size in bytes), with a file system
	CHECK(!memcmp(&app[0x100], "NCCH", 4) && (app[0x18f] & 4) && !(app[0x18f] & 2) && u32(app, 0x104) != app.size() && u32(app, 0x104) * 0x200 == app.size());
	CHECK(u32(app, 0x180) == 0 && u32(app, 0x1a0) == 0 && u32(app, 0x1a4) == 0);
	const size_t begin = u32(app, 0x1b0) * 0x200 + 0x1000, size = u32(app, 0x1b4) * 0x200 - 0x1000;
	CHECK(begin + size == app.size());
	const V fs(app.begin() + begin, app.begin() + begin + size);

	// the file, looked up by its name
	CHECK(u32(fs, 0) == 0x28);
	const char* name = "CFL_Res.dat";
	uint32_t h = 0 ^ 123456789;
	for (const char* p = name; *p; p++) h = (h >> 5 | h << 27) ^ (uint8_t)*p;
	const uint32_t table = u32(fs, 0x14), meta = u32(fs, 0x1c), entry = u32(fs, table + h % (u32(fs, 0x18) / 4) * 4);
	CHECK(entry == 0 && u32(fs, meta + 28) == 22);
	for (int i = 0; i < 11; i++) CHECK(u16(fs, meta + 32 + i * 2) == name[i]);
	CHECK(u32(fs, u32(fs, 4) + (123456789 % 3) * 4) == 0);		// the folder
	CHECK(u32(fs, u32(fs, 0x0c) + 12) == 0);			// and its first file
	const size_t data = u32(fs, 0x24) + u32(fs, meta + 8), len = u32(fs, meta + 16);
	CHECK(data + len <= fs.size());
	const V res(fs.begin() + data, fs.begin() + data + len);
	CHECK(res == faceParts());

	// the twenty groups, with as many parts as games ask for
	const int COUNT[20] = { 4, 264, 12, 264, 1, 264, 12, 18, 18, 132, 62, 24, 3, 12, 12, 9, 2, 37, 6, 18 };
	CHECK(u16(res, 0) == 20 && u16(res, 2) == 0x0509);
	int seen = 0, corners = 0;
	for (int g = 0; g < 20; g++)
	{
		const size_t at = u32(res, 4 + g * 4), n = u16(res, at), most = u16(res, at + 2), items = at + 4 + 4 * (n + 1), end = g < 19 ? u32(res, 8 + g * 4) : res.size();
		CHECK(n == (size_t)COUNT[g]);
		for (size_t i = 0; i < n; i++)
		{
			const size_t from = u32(res, at + 4 + i * 4), to = u32(res, at + 8 + i * 4);
			// (22 bits hold the place, and the longest is what a game keeps room for)
			if (!(from <= to && to < 1 << 22 && to - from <= most && items + to <= end && from % 4 == 0)) { CHECK(!"a part's place"); break; }
			if (from == to) continue;
			const V p(res.begin() + items + from, res.begin() + items + to);
			seen++;
			if (g >= 9)	// a picture: sides 8, 16, 32 ..., its size right
			{
				const int w = u16(p, 0), hi = u16(p, 2), bits = p[5] == 2 ? 4 : p[5] == 10 ? 16 : 0;
				CHECK(w >= 8 && hi >= 8 && !(w & (w - 1)) && !(hi & (hi - 1)) && p[4] == 1 && bits && p.size() == (size_t)(8 + w * hi * bits / 8));
				continue;
			}
			const size_t skip = g == 2 ? 36 : g == 5 ? 72 : 0;
			const int v = u16(p, skip), nn = u16(p, skip + 2), nt = u16(p, skip + 4);
			if (!v) { CHECK(g == 0 && i == 0); continue; }
			CHECK(v <= 256 && nn == v && (nt == 0 || nt == v) && (nt != 0) == (g == 2 || g == 4 || g == 6 || g == 7));
			corners = std::max(corners, v);
			const size_t step = nt ? 16 : 12, list = skip + 8 + v * step;
			const int k = u16(p, list + 2);
			CHECK(u16(p, list) == 4 && k > 0 && k % 3 == 0 && list + 4 + k + (g == 6 ? k / 3 * 2 : 0) <= p.size());
			double volume = 0;
			auto pos = [&](int c, int axis) { return (int16_t)u16(p, skip + 8 + c * step + axis * 2) / 256.; };
			for (int t = 0; t + 2 < k; t += 3)
			{
				const int a = p[list + 4 + t], b = p[list + 5 + t], c = p[list + 6 + t];
				if (a >= v || b >= v || c >= v) { CHECK(!"a corner that is there"); break; }
				volume += pos(a, 0) * (pos(b, 1) * pos(c, 2) - pos(b, 2) * pos(c, 1)) - pos(a, 1) * (pos(b, 0) * pos(c, 2) - pos(b, 2) * pos(c, 0)) + pos(a, 2) * (pos(b, 0) * pos(c, 1) - pos(b, 1) * pos(c, 0));
			}
			if (g == 2 || g == 5) CHECK(volume > 0);	// its outside is outside, the mirrored hair's too
			for (int c = 0; c < v; c++) for (int axis = 0; axis < 3; axis++) if (std::abs(pos(c, axis)) > 100) { CHECK(!"inside sensible sizes"); c = v; break; }
		}
	}
	printf("Aurora Buddies' faces for games: %zu bytes, %d parts, at most %d corners: %s\n", res.size(), seen, corners, fails ? "FAILED" : "ok");
	return fails != 0;
}
