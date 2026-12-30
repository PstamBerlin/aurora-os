// The test of the pieces and of the page that shows them: gallery-test THEME OUTDIR. The pictures it takes go to OUTDIR.
// (the stb implementations are made here, and only here: the macros go away before draw.h includes stb_image.h again)
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#undef STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"	// (the stb writer is not ours: its warnings are not either)
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include "../third_party/stb_image_write.h"
#pragma clang diagnostic pop
#undef STB_IMAGE_WRITE_IMPLEMENTATION
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
#include <string>
#include <vector>
#include "../src/aurora/draw.h"
#include "../src/menu/gallery.h"
#include "../src/near/pieces.h"

using aurora::Canvas;
using meet::Got;
using meet::Pieces;

// a failed check counts; the first lines are printed, so that a loop that fails cannot flood the output
static int fails = 0;
#define CHECK(ok) do { if (!(ok)) { fails++; if (fails <= 100) std::printf("line %d: %s\n", __LINE__, #ok); } } while (0)

static const unsigned SEVEN = 0x2665;	// pieces 0, 2, 5, 6, 9, 10 and 13

// pieces as a mask says, with so many doubles of its lowest piece
static Pieces with(unsigned mask, int doubles = 0)
{
	Pieces p;
	int which = -2;
	for (int i = 0; i < 16; i++)
		if (mask >> i & 1) p.give(i, 0, which);
	if (mask) for (int i = 0; i < doubles; i++) p.give(__builtin_ctz(mask), 0, which);
	return p;
}

static meet::Album album(const Pieces& p, int picture = 0)
{
	meet::Album a;
	a.of[picture] = p;
	return a;
}

static unsigned bits(const Pieces& p)
{
	unsigned m = 0;
	for (int i = 0; i < 16; i++) m |= (unsigned)p.has(i) << i;
	return m;
}

// 0xAARRGGBB pixels as a PNG: red and blue swapped into their places
static void png(const std::string& path, const Canvas& c)
{
	std::vector<unsigned char> rgba((size_t)c.w * c.h * 4);
	for (size_t i = 0; i < c.px.size(); i++)
	{
		rgba[i * 4] = (unsigned char)(c.px[i] >> 16);
		rgba[i * 4 + 1] = (unsigned char)(c.px[i] >> 8);
		rgba[i * 4 + 2] = (unsigned char)c.px[i];
		rgba[i * 4 + 3] = (unsigned char)(c.px[i] >> 24);
	}
	stbi_write_png(path.c_str(), c.w, c.h, 4, rgba.data(), c.w * 4);
}

// the pixels under the clock pill differ between two top screens
static bool clockAreaDiffers(const Canvas& a, const Canvas& b)
{
	for (int y = 12; y < 45; y++)
		for (int x = 380; x < 625; x++)
			if (a.px[(size_t)y * a.w + x] != b.px[(size_t)y * b.w + x]) return true;
	return false;
}

static bool same(const Canvas& a, const Canvas& b) { return a.px == b.px; }

static void testPieces()
{
	Pieces p;
	int which = -2;
	CHECK(p.give(4, 0, which) == Got::New && which == 4 && p.has(4) && p.count() == 1 && p.doubles() == 0);
	CHECK(p.give(4, 0, which) == Got::Double && which == -1 && p.doubles() == 1 && p.count() == 1);
	CHECK(p.give(4, 0, which) == Got::Double && p.doubles() == 2 && p.count() == 1);
	// the third double becomes a missing piece: luck 0 picks the lowest missing one (0), luck 2 the third one (3)
	CHECK(p.give(4, 0, which) == Got::Swapped && which == 0 && p.count() == 2 && p.doubles() == 0);
	CHECK(p.give(4, 9, which) == Got::Double && which == -1);
	CHECK(p.give(4, 0, which) == Got::Double);
	CHECK(p.give(4, 2, which) == Got::Swapped && which == 3 && !p.doubles());

	// luck picks the (luck % missing)-th missing piece, counted from 0, for every luck from 0 to 40
	// (every 391th mask, and to begin with: none at all is no double to give)
	for (unsigned mask = 1; mask < 65535; mask += 391)
	{
		const int missing = 16 - __builtin_popcount(mask), given = __builtin_ctz(mask);
		for (int luck = 0; luck <= 40; luck++)
		{
			Pieces q = with(mask, 2);
			int want = -1, w = -2;
			for (int i = 0, n = 0; i < 16; i++)
				if (!(mask >> i & 1) && n++ == luck % missing) want = i;
			CHECK(q.give(given, (unsigned)luck, w) == Got::Swapped && w == want);
		}
	}

	// a whole picture takes nothing more, and has no doubles
	Pieces whole = with(65535, 2);
	CHECK(whole.whole() && whole.doubles() == 0);
	CHECK(whole.give(3, 0, which) == Got::Nothing && which == -1 && whole.doubles() == 0);
	// the piece that makes it whole takes the doubles with it, new or swapped
	Pieces last = with(65534, 2);
	CHECK(last.give(0, 0, which) == Got::New && which == 0 && last.whole() && last.doubles() == 0);
	Pieces swap = with(0xfffe, 2);	// all but 0; its lowest piece (1) has two doubles
	CHECK(swap.give(1, 0, which) == Got::Swapped && which == 0 && swap.whole() && swap.doubles() == 0);

	// outside: not a piece we know
	CHECK(!p.has(-1) && !p.has(16));
	which = 7;
	CHECK(p.give(-1, 0, which) == Got::Nothing && which == -1);
	CHECK(p.give(16, 0, which) == Got::Nothing && which == -1);

	// save and load give the same, for every mask and every count of doubles
	for (unsigned mask = 0; mask < 65536; mask++)
		for (int d = 0; d < 3; d++)
		{
			char line[32];
			std::snprintf(line, sizeof line, "pieces %04x %d\n", mask, d);
			Pieces q;
			q.load(line);
			CHECK(q.save() == (mask == 65535 ? "pieces ffff 0\n" : std::string(line)) && bits(q) == mask);
		}
	// other lines before and after are ignored, and the first right one counts
	Pieces q;
	q.load("title Lantern Night\npieces 00ff 1\npieces 00f0 2\nmore\n");
	CHECK(q.save() == "pieces 00ff 1\n");
	q.load("pieces 1a2b 1\r\n");
	CHECK(q.save() == "pieces 1a2b 1\n");
	// a double count that cannot be is none, and a whole picture has none
	q.load("pieces 1a2b 5\n");
	CHECK(q.save() == "pieces 1a2b 0\n");
	q.load("pieces ffff 2\n");
	CHECK(q.save() == "pieces ffff 0\n");
	// twelve broken files load as if there were none
	const char* const BROKEN[] = { "", "pieces", "pieces 1a2b", "pieces 1a2b ", "pieces 1A2B 1", "pieces 1a2bb 1", "pieces 1a2b 12",
		"pieces 1a2b  x", "pieces 1a2b 1 extra", "pieces 1a2b\t1", " pieces 1a2b 1", "piees 1a2b 1" };
	for (const char* text : BROKEN)
	{
		q.load(text);
		CHECK(q.count() == 0 && q.doubles() == 0 && !q.whole());
	}
	q.load("");
	CHECK(q.count() == 0 && q.doubles() == 0);

	// 2000 random gives never lose a piece: what was there stays, and the count is right
	std::mt19937 luck((unsigned)7);
	Pieces r;
	for (int n = 0; n < 2000; n++)
	{
		const unsigned before = bits(r);
		const int piece = (int)(luck() % 20) - 2;	// so -2, -1, 16 and 17 come too
		int w = -2;
		const Got got = r.give(piece, luck(), w);
		CHECK((bits(r) & before) == before);	// what was there is still there
		CHECK(r.count() == __builtin_popcount(bits(r)));
		if (got == Got::New || got == Got::Swapped) CHECK(w >= 0 && r.has(w) && !(before >> w & 1));
		else CHECK(w == -1);
		if (got == Got::Nothing) CHECK(bits(r) == before);
		if (got == Got::New) CHECK(!(before >> piece & 1) && bits(r) == (before | 1u << piece));
	}
}

static void testAlbum(const std::string& theme)
{
	meet::Album a;
	int at = -1, which = -1;
	CHECK(a.count() == 0 && a.first() == 0 && a.save() == "pieces 0000 0\n");
	CHECK(a.give(2, 5, 0, at, which) == Got::New && at == 2 && which == 5 && a.first() == 2 && a.count() == 1);
	CHECK(a.give(2, 5, 0, at, which) == Got::Double && at == 2 && which == -1 && a.of[2].doubles() == 1 && !a.of[0].doubles());
	CHECK(a.save() == "pieces 0000 0\npicture 2 0020 1\n");
	CHECK(a.give(9, 1, 0, at, which) == Got::New && at == 0);	// (a later Starlight's picture)
	CHECK(a.give(-1, 1, 0, at, which) == Got::Double && at == 0);
	// a whole one gives its piece to the next that misses some, and from the last one round to the first
	a.of[2] = with(65535); a.of[3] = with(65535);
	CHECK(a.give(2, 7, 0, at, which) == Got::New && at == 4 && which == 7);
	a.of[4] = with(65535);
	CHECK(a.give(2, 7, 0, at, which) == Got::New && at == 0 && which == 7);
	meet::Album b;
	b.load(a.save());
	CHECK(b.save() == a.save() && b.count() == a.count() && b.of[3].whole());
	for (meet::Pieces& p : a.of) p = with(65535);
	CHECK(a.give(1, 3, 0, at, which) == Got::Nothing && which == -1 && a.first() == 0 && a.count() == 80);
	// the file of the first gate, broken lines, and pictures there are not
	b.load("pieces 2665 1\n"); CHECK(bits(b.of[0]) == SEVEN && b.count() == 7);
	b.load("pieces 0001 0\npicture 0 ffff 0\npicture 5 ffff 0\npicture 1 xyz\npicture 1\npicture  \npicture 4 00f0 2");
	CHECK(b.count() == 5 && bits(b.of[0]) == 1 && bits(b.of[4]) == 0xf0 && b.of[4].doubles() == 2);
	b.load(""); CHECK(b.count() == 0);

	// Left and Right go round all of them, the pills stay as they are, and the name's pill takes a tap
	menu::Gallery g(theme);
	aurora::Status s;
	Canvas top(640, 480), bottom(640, 480);
	meet::Album some = album(with(SEVEN), 3);
	g.open(some); CHECK(g.picture() == 3);
	g.open(some, 1); CHECK(g.picture() == 1);
	std::set<std::vector<uint32_t>> seen;
	for (int i = 0; i < meet::Album::ALL; i++)
	{
		for (meet::Pieces& p : some.of) p = with(65535);
		g.open(some, i); g.key(aurora::Key::A); g.tick(0); g.draw(top, bottom, s);
		seen.insert(top.px); seen.insert(bottom.px);
		CHECK(g.key(aurora::Key::Right) && g.picture() == (i + 1) % meet::Album::ALL && g.tick(1));
		CHECK(g.key(aurora::Key::Left) && g.picture() == i && !g.half(false).empty() && !g.half(true).empty());
	}
	CHECK((int)seen.size() == 2 * meet::Album::ALL);	// (every picture is there, and none of them twice)
	g.open(some, 0); g.tick(0); g.draw(top, bottom, s);
	CHECK(g.tap(100, 449) && g.picture() == 1 && g.wish() == menu::Gallery::Wish::None);
	g.draw(top, bottom, s); CHECK(g.tap(25, 449) && g.picture() == 0);
}

static void testPage(const std::string& theme, const std::string& out)
{
	menu::Gallery g(theme);
	aurora::Status s;
	s.date = "30 Dec 2026";
	s.clock = "21:05";
	Canvas top(640, 480), bottom(640, 480);

	// B leaves
	g.open(album(with(SEVEN)));
	CHECK(!g.key(aurora::Key::B));
	// Y only wishes when whole, and only once
	g.open(album(with(SEVEN)));
	CHECK(g.key(aurora::Key::Y) && g.wish() == menu::Gallery::Wish::None);
	g.open(album(with(65535)));
	CHECK(g.key(aurora::Key::Y) && g.wish() == menu::Gallery::Wish::Wallpaper && g.wish() == menu::Gallery::Wish::None);

	// A hides the pills: the pixels under the clock pill change, and come back with A again
	g.open(album(with(SEVEN)));
	CHECK(g.tick(0) && !g.tick(1));
	g.draw(top, bottom, s);
	const Canvas before = top;
	CHECK(g.key(aurora::Key::A) && g.tick(4) && !g.tick(4.5));
	g.draw(top, bottom, s);
	CHECK(clockAreaDiffers(before, top));
	CHECK(g.key(aurora::Key::A) && g.tick(5));
	g.draw(top, bottom, s);
	CHECK(same(before, top));

	// a tap on the pill is a Y; a tap anywhere else hides the pills
	g.open(album(with(65535)));
	g.tick(0);
	g.draw(top, bottom, s);
	CHECK(g.tap(560, 449) && g.wish() == menu::Gallery::Wish::Wallpaper);
	g.open(album(with(65535)));
	g.tick(0);
	g.draw(top, bottom, s);
	CHECK(g.tap(100, 100) && g.wish() == menu::Gallery::Wish::None);
	g.tick(1);
	g.draw(top, bottom, s);
	CHECK(clockAreaDiffers(before, top));	// (before had the pills, now they are off)

	// arriving: tick is true at the start and false after 3 s
	g.open(album(with(SEVEN)), 0, 8);
	CHECK(g.tick(0) && g.tick(1) && g.tick(2.6));
	CHECK(g.tick(3) && !g.tick(3.5));
	CHECK(!g.tick(10));

	// nothing changed: a canvas filled with one colour is left untouched
	g.open(album(with(65535)));
	CHECK(g.tick(0) && !g.tick(3));
	g.draw(top, bottom, s);
	const uint32_t paint = 0xff336699;
	std::fill(top.px.begin(), top.px.end(), paint);
	std::fill(bottom.px.begin(), bottom.px.end(), paint);
	g.draw(top, bottom, s);
	CHECK(top.px == std::vector<uint32_t>((size_t)640 * 480, paint));
	CHECK(bottom.px == std::vector<uint32_t>((size_t)640 * 480, paint));
	// the clock changed: it is drawn again
	s.clock = "21:06";
	g.draw(top, bottom, s);
	CHECK(top.px != std::vector<uint32_t>((size_t)640 * 480, paint));
	s.clock = "21:05";

	// What is missing is covered and what is there is seen, in every look. (Up in the corner of each place, clear of the
	// "?" and of the pills.)
	const aurora::Picture pic[2] = { aurora::image(theme + "/home/meetwork/lantern-night-top.jpg"), aurora::image(theme + "/home/meetwork/lantern-night-bottom.jpg") };
	CHECK(pic[0].w == 1024 && pic[1].w == 1024);
	for (const char* look : { "", "-cozy", "-night", "-clear" })
	{
		aurora::useLook(look);
		Canvas big[2] = { Canvas(1024, 768), Canvas(1024, 768) };
		g.open(album(with(SEVEN)));
		g.draw(big[0], big[1], s);
		for (int i = 0; i < 16; i++)
		{
			const size_t at = (size_t)(i % 8 / 4 * 384 + 100) * 1024 + i % 4 * 256 + 40;
			const uint32_t is = big[i / 8].px[at];
			int far = 0;
			for (int b = 0; b < 24; b += 8) far = std::max(far, std::abs((int)(is >> b & 255) - (int)(aurora::CARD >> b & 255)));
			if (SEVEN >> i & 1) CHECK(is == pic[i / 8].px[at]);
			else CHECK(far <= 16);
		}
	}
	aurora::useLook("");

	// a missing theme folder does not crash
	menu::Gallery bare(out + "/no-theme-folder");
	bare.open(album(with(SEVEN)), 0, 3);
	CHECK(bare.tick(0) && bare.tick(1) && bare.tick(3) && !bare.tick(4));
	Canvas small(320, 240), smallLow(320, 240);
	bare.draw(small, smallLow, s);
	CHECK(small.px[0] == 0xffffffffu);
}

static void pictures(const std::string& theme, const std::string& out)
{
	menu::Gallery g(theme);
	aurora::Status s;
	s.date = "30 Dec 2026";
	s.clock = "21:05";
	const int W = 1024, H = 768;
	auto shot = [&](const char* name, const Pieces& p, int fresh, double at, int which = 0)
	{
		g.open(album(p, which), which, fresh);
		g.tick(0);
		if (at > 0) g.tick(at);
		Canvas top(W, H), bottom(W, H);
		g.draw(top, bottom, s);
		png(out + "/" + name + "-top.png", top);
		png(out + "/" + name + "-bottom.png", bottom);
	};
	shot("seven", with(SEVEN, 1), -1, 0);
	aurora::useLook("-night");
	shot("arriving", with(SEVEN | 256, 1), 8, .6);
	aurora::useLook("");
	shot("ring", with(SEVEN | 256, 1), 8, 1.4);
	shot("whole", with(65535), -1, 0);
	for (int i = 1; i < meet::Album::ALL; i++) shot(("picture" + std::to_string(i)).c_str(), with(i % 2 ? 65535 : SEVEN, i % 2 ? 0 : 2), -1, 0, i);
	g.open(album(with(65535)));
	g.key(aurora::Key::A);
	g.tick(0);
	Canvas top(W, H), bottom(W, H);
	g.draw(top, bottom, s);
	png(out + "/whole-alone-top.png", top);
	png(out + "/whole-alone-bottom.png", bottom);
	aurora::useLook("-clear");
	shot("clear", with(SEVEN, 1), -1, 0);
	aurora::useLook("-cozy");
	shot("cozy", with(SEVEN, 2), -1, 0);
	aurora::useLook("");
}

int main(int argc, char** argv)
{
	if (argc < 3) { std::printf("gallery-test THEME OUTDIR\n"); return 2; }
	const std::string theme = argv[1], out = argv[2];
	testPieces();
	testAlbum(theme);
	testPage(theme, out);
	pictures(theme, out);
	std::printf("%d check%s failed\n", fails, fails == 1 ? "" : "s");
	return fails ? 1 : 0;
}
