// Aurora OS's home screen: the grid's moves, arranging, saving, and the icons read from game files; then both screens
// drawn to PNG. aurora-home-test <theme assets> <games folder> <out prefix>
#ifdef HAVE_ZSTD
#include <zstd.h>
#endif
#include <cstring>
#include <vector>
#include <cassert>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>
#include <algorithm>
#include "../src/aurora/home.h"
#include "../src/aurora/prefs.h"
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
	{
		// our Settings: the sliders move in steps and never turn the screens black, tiles cycle and open groups
		Prefs p(assets);
		p.values.brightness = 10; p.values.volume = 50;
		Change c = p.key(Key::Left); CHECK(c.type == Change::Brightness && c.value == 5);
		c = p.key(Key::Left); CHECK(c.type == Change::None);
		p.key(Key::Down); c = p.key(Key::Right); CHECK(c.type == Change::Volume && c.value == 55);
		p.key(Key::Down); CHECK(p.selected() == 2);
		c = p.key(Key::A); CHECK(c.type == Change::Sleep && c.value == 15);
		p.values.sleepMinutes = 30; c = p.key(Key::A); CHECK(c.value == 0);
		p.key(Key::Right); c = p.key(Key::A); CHECK(c.type == Change::Lid && !p.values.lidSleeps);
		p.key(Key::Down); c = p.key(Key::A); CHECK(c.type == Change::Show && p.page() == Prefs::Updates);
		p.key(Key::B); CHECK(p.page() == Prefs::Main);
		p.key(Key::Up); p.key(Key::Up); CHECK(p.selected() == 1);
		c = p.touchDown(600, 60); CHECK(c.type == Change::Brightness && c.value == 100);
		c = p.touchMove(320, 300); CHECK(c.value == 50);
		c = p.touchUp(320, 300); CHECK(c.type == Change::None);
		p.touchDown(100, 190); c = p.touchUp(100, 190); CHECK(c.type == Change::Sleep);
		CHECK(p.key(Key::B).type == Change::Close);
		// power off is a press away (the boot test shuts down with Y), and a tile to see
		c = p.key(Key::Y); CHECK(c.type == Change::Open && c.section == "power");
		p.touchDown(100, 447); c = p.touchUp(100, 447); CHECK(c.type == Change::Open && c.section == "power");
		p.values.volume = -1; p.key(Key::Up); p.key(Key::Up); p.key(Key::Down);
		CHECK(p.key(Key::Right).type == Change::None);
		p.values.volume = 45; p.values.brightness = 70; p.open();
		Canvas top(1024, 768), bottom(1024, 768);
		Status st; st.date = "23 Dec"; st.clock = "12:00"; st.battery = 80;
		p.drawTop(top, st); p.drawBottom(bottom);
		png(out + "settings-top.png", top); png(out + "settings-bottom.png", bottom);
	}
	{
		// the Wi-Fi and Updates pages
		Prefs p(assets);
		p.key(Key::Down); p.key(Key::Down); p.key(Key::Down); CHECK(p.selected() == 4);
		CHECK(p.key(Key::A).type == Change::Show && p.page() == Prefs::Wireless);
		p.info.connected = true; p.info.ssid = "Home"; p.info.ip = "192.168.1.20";
		Canvas top(1024, 768), bottom(1024, 768);
		Status st; st.date = "23 Dec"; st.clock = "12:00"; st.battery = 80;
		p.drawTop(top, st); p.drawBottom(bottom);
		png(out + "wifi-top.png", top); png(out + "wifi-bottom.png", bottom);
		Change c = p.key(Key::A); CHECK(c.type == Change::Wifi && c.value == 0 && !p.info.wifiOn);
		p.key(Key::Down); c = p.key(Key::A); CHECK(c.type == Change::Open && c.section == "Network");
		p.key(Key::Down); c = p.key(Key::A); CHECK(c.type == Change::Tv && c.value == 1);	// Show on TV: off, so a press is "on"
		p.key(Key::Down); c = p.key(Key::A); CHECK(c.type == Change::Tailscale && c.value == 1);	// Tailscale: off too
		p.key(Key::Down); p.key(Key::A); CHECK(p.page() == Prefs::Main);
		p.key(Key::Right); CHECK(p.selected() == 5);
		CHECK(p.key(Key::A).type == Change::Show);
		p.info.version = "0.8.1"; p.info.packages = {{"", "0.8.0", true}, {"", "0.8.2", false}};
		p.key(Key::Down); CHECK(p.key(Key::A).type == Change::None);	// asked once more first
		p.drawTop(top, st); p.drawBottom(bottom);
		png(out + "updates-top.png", top); png(out + "updates-bottom.png", bottom);
		c = p.key(Key::A); CHECK(c.type == Change::Install && c.value == 1 && p.installing());
		CHECK(p.key(Key::B).type == Change::None && p.page() == Prefs::Updates);
		p.info.install = "writing 42%"; p.drawTop(top, st); p.drawBottom(bottom);
		png(out + "installing-top.png", top); png(out + "installing-bottom.png", bottom);
		p.info.install = "failed: the card is full"; CHECK(!p.installing());
		p.info.install = "done 0.8.2";
		p.key(Key::Up); p.key(Key::Up); p.key(Key::Up); CHECK(p.key(Key::A).type == Change::Restart);
		p.touchDown(100, 120); CHECK(p.touchUp(100, 120).type == Change::None && p.page() == Prefs::Main);
	}
#ifdef HAVE_ZSTD
	{
		// a .zcci: a card made here (NCSD, its first partition's ExeFS with an "icon"), packed as Peel packs one, in
		// 64 KB frames with the table of their sizes at the end; the icon lies across two frames
		std::vector<uint8_t> card(0x50000, 0);
		auto put32 = [&](size_t at, uint32_t v) { for (int i = 0; i < 4; i++) card[at + i] = v >> (8 * i); };
		memcpy(&card[0x100], "NCSD", 4); put32(0x120, 0x4000 / 0x200);
		const size_t part = 0x4000, exefs = part + 0x3be00, smdh = exefs + 0x200;
		memcpy(&card[part + 0x100], "NCCH", 4); card[part + 0x188 + 7] = 4; put32(part + 0x1a0, 0x3be00 / 0x200);
		memcpy(&card[exefs], "icon", 4); put32(exefs + 8, 0); put32(exefs + 12, 0x36c0);
		memcpy(&card[smdh], "SMDH", 4);
		const char* name = "Test Card";
		for (size_t i = 0; name[i]; i++) card[smdh + 8 + 0x200 + i * 2] = name[i];
		for (size_t i = 0; i < 48 * 48 * 2; i++) card[smdh + 0x24c0 + i] = (uint8_t)(i * 7 + 1);
		std::vector<uint8_t> file(0x20 + 16, 0), table;
		memcpy(file.data(), "Z3DS", 4); memcpy(&file[4], "NCSD", 4); file[8] = 1; file[10] = 0x20; file[12] = 16;
		auto add32 = [](std::vector<uint8_t>& to, uint32_t v) { for (int i = 0; i < 4; i++) to.push_back(v >> (8 * i)); };
		uint32_t frames = 0;
		for (size_t at = 0; at < card.size(); at += 0x10000, frames++)
		{
			std::vector<uint8_t> out(ZSTD_compressBound(0x10000));
			const size_t n = ZSTD_compress(out.data(), out.size(), &card[at], 0x10000, 3);
			CHECK(!ZSTD_isError(n));
			file.insert(file.end(), out.begin(), out.begin() + n);
			add32(table, (uint32_t)n); add32(table, 0x10000);
		}
		add32(file, 0x184D2A5E); add32(file, (uint32_t)table.size() + 9);
		file.insert(file.end(), table.begin(), table.end());
		add32(file, frames); file.push_back(0); add32(file, 0x8F92EAB1);
		const uint64_t packed = file.size() - 0x30;
		for (int i = 0; i < 8; i++) file[16 + i] = packed >> (8 * i);
		const std::string path = out + "test.zcci";
		FILE* f = fopen(path.c_str(), "wb");
		CHECK(f && fwrite(file.data(), 1, file.size(), f) == file.size());
		if (f) fclose(f);
		GameInfo g = readGameInfo(path);
		CHECK(g.icon.w == 48 && g.icon.h == 48 && g.title == "Test Card");
		// cut short (a copy that stopped): no icon, and nothing worse
		if ((f = fopen(path.c_str(), "wb"))) { fwrite(file.data(), 1, file.size() / 2, f); fclose(f); }
		CHECK(readGameInfo(path).icon.empty());
		remove(path.c_str());
	}
#endif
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
	Item set; set.key = "@settings"; set.title = "Settings"; items.push_back(set);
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
