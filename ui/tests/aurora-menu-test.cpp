// Aurora OS's own menu, without the hardware: the games found, the power card by buttons and touch, both screens drawn.
// aurora-menu-test <theme assets> <out prefix (a folder, ending in /)>
#include <cstdio>
#include <fstream>
#include <sys/stat.h>
#include "../src/menu/shell.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

using aurora::Key;
using menu::Do;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static void png(const std::string& path, const aurora::Canvas& c)
{
	std::vector<unsigned char> d(c.px.size() * 4);
	for (size_t i = 0; i < c.px.size(); i++) { d[i*4] = c.px[i] >> 16; d[i*4+1] = c.px[i] >> 8; d[i*4+2] = c.px[i]; d[i*4+3] = 255; }
	stbi_write_png(path.c_str(), c.w, c.h, 4, d.data(), c.w * 4);
}

int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	const std::string assets = argv[1], out = argv[2];
	const std::string roms = out + "menu-roms";
	mkdir(roms.c_str(), 0755);
	for (const char* n : { "zebra.nds", "Apple.3dsx", "notes.txt", "._hidden.nds" }) std::ofstream(roms + "/" + n) << "x";
	auto list = menu::games({ roms, out + "no-such-folder" }, out);
	CHECK(list.size() == 2 && list[0].title == "Apple" && list[0].system == "3DS" && list[1].system == "DS");

	aurora::Canvas top(640, 480), bottom(640, 480);
	aurora::Status s; s.date = "Wed 23 Dec"; s.clock = "18:30"; s.battery = 80;
	{
		menu::Shell sh(assets, out + "menu-order.txt", list);
		CHECK(sh.key(Key::A) == Do::Nothing && !sh.powerOpen());	// a game: not yet
		sh.draw(top, bottom, s); png(out + "menu-home-top.png", top); png(out + "menu-home-bottom.png", bottom);
		sh.start(); CHECK(sh.powerOpen() && sh.choice() == 3);
		CHECK(sh.key(Key::A) == Do::Nothing && !sh.powerOpen());	// Back
		sh.start(); sh.key(Key::Up); sh.key(Key::Up); sh.key(Key::Up); sh.key(Key::Up);
		CHECK(sh.choice() == 0 && sh.key(Key::A) == Do::PowerOff);
		sh.key(Key::Down); CHECK(sh.key(Key::A) == Do::Restart);
		sh.key(Key::Down); CHECK(sh.key(Key::A) == Do::OldMenu);
		sh.draw(top, bottom, s); png(out + "menu-power.png", bottom);
		// touch: a tap chooses a row, a second tap does it
		sh.touchDown(320, 100, 0); CHECK(sh.choice() == 0);
		CHECK(sh.touchUp(320, 100, .1) == Do::PowerOff);
		sh.key(Key::B); CHECK(!sh.powerOpen());
		// the finger that opened nothing on the card doesn't reach the grid under it
		sh.start(); sh.key(Key::B); CHECK(sh.touchUp(320, 100, 1) == Do::Nothing);
	}
	printf(fails ? "%d checks failed\n" : "all checks passed\n", fails);
	return fails ? 1 : 0;
}
