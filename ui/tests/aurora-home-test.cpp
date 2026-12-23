// Aurora OS's home screen: the grid's moves, arranging, saving, and the icons read from game files; then both screens
// drawn to PNG. aurora-home-test <theme assets> <games folder> <out prefix>
#include <cassert>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>
#include <algorithm>
#include "../src/aurora/home.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

using namespace aurora;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static std::vector<Item> fake(int n)
{
	std::vector<Item> v;
	for (int i = 0; i < n; i++) { Item it; it.key = "nds/" + std::to_string(i); it.title = it.key; it.system = "DS"; v.push_back(it); }
	Item f; f.key = "@more"; f.title = "More"; f.folder = true; v.push_back(f);
	return v;
}

static void png(const std::string& path, const Canvas& c)
{
	std::vector<unsigned char> d(c.px.size() * 4);
	for (size_t i = 0; i < c.px.size(); i++) { d[i*4] = c.px[i] >> 16; d[i*4+1] = c.px[i] >> 8; d[i*4+2] = c.px[i]; d[i*4+3] = 255; }
	stbi_write_png(path.c_str(), c.w, c.h, 4, d.data(), c.w * 4);
}

int main(int argc, char** argv)
{
	if (argc < 4) return 2;
	std::string assets = argv[1], games = argv[2], out = argv[3];
	{
		Home h(assets);
		h.setItems(fake(20));
		CHECK(h.items().size() == 21 && h.selected() == 0);
		h.key(Key::Up); CHECK(h.selected() == 0);
		h.key(Key::Down); h.key(Key::Down); CHECK(h.selected() == 2);
		h.key(Key::Down); CHECK(h.selected() == 2);		// the column's end
		h.key(Key::Right); CHECK(h.selected() == 5);
		h.key(Key::Left); h.key(Key::Left); CHECK(h.selected() == 2);
		Action a = h.key(Key::A); CHECK(a.type == Action::Launch && a.key == "nds/2");
		// pick up, move a column right, drop
		h.key(Key::Y); CHECK(h.moving());
		h.key(Key::Right); CHECK(h.selected() == 5 && h.items()[5].key == "nds/2");
		a = h.key(Key::A); CHECK(a.type == Action::Changed && !h.moving());
		// pick up, move, cancel: back where it was
		h.key(Key::Y); h.key(Key::Left); h.key(Key::B); CHECK(h.items()[5].key == "nds/2" && !h.moving());
		h.key(Key::R); CHECK(h.rows() == 4); h.key(Key::R); CHECK(h.rows() == 4);
		h.key(Key::L); h.key(Key::L); h.key(Key::L); CHECK(h.rows() == 2);
		CHECK(h.save(out + "order.txt"));
		Home again(assets);
		again.load(out + "order.txt");
		std::vector<Item> more = fake(20);
		Item n; n.key = "3ds/new"; n.title = "new"; more.push_back(n);
		more.erase(more.begin());	// nds/0 was taken off the card
		again.setItems(more);
		CHECK(again.rows() == 2);
		CHECK(again.items().size() == 21 && again.items()[4].key == "nds/2" && again.items().back().key == "3ds/new");
		// the last tile: A on the folder opens it
		for (int i = 0; i < 30; i++) again.key(Key::Right);
		CHECK(again.selected() == 20);
	}
	{
		// touch: a tap chooses, a second starts; a hold picks up and drags; a swipe scrolls and starts nothing
		Home h(assets);
		h.setItems(fake(20));
		float x1 = 15 + 122 + 61, y = 60;	// column 2, row 1 (three rows)
		h.touchDown(x1, y, 0); Action a = h.touchUp(x1, y, .1); CHECK(a.type == Action::None && h.selected() == 3);
		h.touchDown(x1, y, 1); a = h.touchUp(x1, y, 1.1); CHECK(a.type == Action::Launch && a.key == "nds/3");
		h.touchDown(x1, y, 2); h.tick(2.6); CHECK(h.moving());
		h.touchMove(x1 + 122, y, 2.7); a = h.touchUp(x1 + 122, y, 2.8);
		CHECK(a.type == Action::Changed && h.items()[6].key == "nds/3" && !h.moving());
		h.touchDown(500, y, 4); h.touchMove(100, y, 4.1); a = h.touchUp(100, y, 4.2);
		CHECK(a.type == Action::None && !h.moving());
	}
	{
		// your own pictures: an icon cut square and shrunk, a picture for the top screen, broken ones ignored
		mkdir((out + "icons").c_str(), 0755);
		mkdir((out + "pictures").c_str(), 0755);
		Canvas wide(800, 400);
		for (size_t i = 0; i < wide.px.size(); i++) wide.px[i] = i % 800 < 400 ? 0xffff8040u : 0xff2060c0u;
		png(out + "icons/My Game.png", wide);
		png(out + "pictures/My Game.png", wide);
		Item it;
		customArt(out.substr(0, out.size() - 1), "/roms/nds/My Game.nds", it);
		CHECK(it.icon.w == 192 && it.icon.h == 192 && it.backdrop.w == 533 && it.backdrop.h == 400);
		FILE* f = fopen((out + "icons/Bad.png").c_str(), "w");
		fputs("not a picture", f);
		fclose(f);
		Item bad;
		customArt(out.substr(0, out.size() - 1), "Bad.nds", bad);
		CHECK(bad.icon.empty() && bad.backdrop.empty());
	}
	// real game files
	std::vector<std::string> names;
	if (DIR* d = opendir(games.c_str())) { while (dirent* e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name); closedir(d); }
	std::sort(names.begin(), names.end());
	std::vector<Item> items;
	for (auto& n : names)
	{
		GameInfo g = readGameInfo(games + "/" + n);
		bool three = n.size() > 4 && n.substr(n.size() - 4) != ".nds";
		Item it; it.key = n; it.system = three ? "3DS" : "DS"; it.icon = g.icon;
		it.title = n.substr(0, n.rfind('.'));
		it.seconds = items.empty() ? 7800 : 0;
		printf("%s: icon %dx%d, title '%s'\n", n.c_str(), g.icon.w, g.icon.h, g.title.c_str());
		items.push_back(it);
	}
	Item f; f.key = "@more"; f.title = "More"; f.folder = true; items.push_back(f);
	Home h(assets);
	h.setItems(items);
	Status s; s.date = "23 Dec"; s.clock = "09:00"; s.battery = 80;
	Canvas top(1024, 768), bottom(1024, 768);
	h.drawTop(top, s); h.drawBottom(bottom);
	png(out + "top.png", top); png(out + "bottom.png", bottom);
	h.key(Key::Y); h.drawBottom(bottom); png(out + "moving.png", bottom);
	printf(fails ? "aurora-home-test: %d failed\n" : "aurora-home-test: all checks passed\n", fails);
	return fails != 0;
}
