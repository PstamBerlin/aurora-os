// Aurora OS's 3DS player without the handheld: the settings file, where the screens go, touch, and the pause menu.
// aurora-3ds-test <theme assets> <out folder, ending in />
#include <cstdio>
#include <string>
#include <vector>
#include "../src/threeds/pause.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

using namespace threeds;
using aurora::Key;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	const std::string out = argv[2], file = out + "game.conf";
	std::remove(file.c_str());

	Settings s;
	s.load(file);
	CHECK(s.resolution == 1 && !s.fast && !s.fill && !s.swap && s.slot == 1);
	s.resolution = 2; s.slot = 4; s.swap = true;
	CHECK(s.save(file));
	Settings t;
	t.load(file);
	CHECK(t.resolution == 2 && t.slot == 4 && t.swap && !t.fast);

	Rect r = source(false, 400, 480);
	CHECK(r.x == 0 && r.y == 240 && r.w == 400 && r.h == 240);
	r = source(true, 800, 960);
	CHECK(r.x == 80 && r.y == 0 && r.w == 640 && r.h == 480);
	r = place(false, false, 640, 480);
	CHECK(r.x == 0 && r.y == 48 && r.w == 640 && r.h == 384);
	r = place(true, false, 640, 480);
	CHECK(r.y == 0 && r.h == 480);
	CHECK(place(false, true, 640, 480).h == 480);

	int x, y;
	pointer(.5f, .5f, x, y);
	CHECK(x == 0 && y > 0x3f00 && y < 0x4100);	// the middle of the lower screen: three quarters down the picture
	pointer(0, 0, x, y);
	CHECK(x < -0x6600 && x > -0x6700 && y == 0);

	Settings g;
	Pause p(argv[1], g);
	p.open();
	CHECK(p.key(Key::A) == Do::Resume && p.key(Key::B) == Do::Resume);
	p.key(Key::Down); CHECK(p.key(Key::A) == Do::SaveState);
	p.key(Key::Down); CHECK(p.key(Key::A) == Do::LoadState);
	p.key(Key::Down); CHECK(p.key(Key::Left) == Do::Changed && g.slot == 5);
	p.key(Key::Down); CHECK(p.key(Key::Right) == Do::Changed && g.resolution == 2);
	p.key(Key::Right); p.key(Key::Right); CHECK(g.resolution == 1);
	p.key(Key::Down); p.key(Key::A); CHECK(g.fast);
	p.key(Key::Down); p.key(Key::A); CHECK(g.fill);
	p.key(Key::Down); p.key(Key::A); CHECK(g.swap);
	p.key(Key::Down); CHECK(p.key(Key::Left) == Do::Nothing && p.key(Key::A) == Do::Quit);
	p.key(Key::Down); CHECK(p.row() == 0);
	CHECK(p.tap(320, 14 + 51 * 4 + 20) == Do::Changed && g.resolution == 2 && p.row() == 4);
	CHECK(p.tap(10, 100) == Do::Nothing && p.tap(320, 479) == Do::Nothing);

	aurora::Canvas top(640, 480), bottom(640, 480);
	aurora::Status st; st.date = "Wed 23 Dec"; st.clock = "19:30"; st.battery = 76;
	p.say("Saved in slot 1");
	p.draw(top, bottom, "Blocks 3D", st);
	std::vector<unsigned char> d(640 * 960 * 4);
	for (int i = 0; i < 640 * 960; i++)
	{
		const uint32_t c = i < 640 * 480 ? top.px[i] : bottom.px[i - 640 * 480];
		d[i*4] = c >> 16; d[i*4+1] = c >> 8; d[i*4+2] = c; d[i*4+3] = 255;
	}
	stbi_write_png((out + "pause.png").c_str(), 640, 960, 4, d.data(), 640 * 4);
	printf(fails ? "%d checks failed\n" : "all checks passed\n", fails);
	return fails ? 1 : 0;
}
