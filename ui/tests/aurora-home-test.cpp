// Starlight's home screen: the grid's moves, arranging, saving, and the icons read from game files; then both screens
// drawn to PNG. aurora-home-test <theme assets> <games folder> <out prefix>
#ifdef HAVE_ZSTD
#include <zstd.h>
#endif
#include <chrono>
#include <cmath>
#include <unistd.h>
#include <cstring>
#include <vector>
#include <cassert>
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>
#include <algorithm>
#include <fstream>
#include <set>
#include "../src/aurora/home.h"
#include "../src/aurora/prefs.h"
#include "../src/aurora/draw.h"
#include "../src/aurora/start.h"
#include "../src/aurora/banner.h"
#include "banner-maker.h"
extern "C" {
#include "../pause/aurora_look.h"
}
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
		h.key(Key::L); h.key(Key::L); h.key(Key::L); h.key(Key::L); CHECK(h.rows() == 1); h.key(Key::R); CHECK(h.rows() == 2);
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
		float x1, y, x2;
		h.middle(3, x1, y); h.middle(6, x2, y);	// column 2 and 3, row 1 (three rows)
		h.touchDown(x1, y, 0); Action a = h.touchUp(x1, y, .1); CHECK(a.type == Action::None && h.selected() == 3);
		h.touchDown(x1, y, 1); a = h.touchUp(x1, y, 1.1); CHECK(a.type == Action::Launch && a.key == "nds/3");
		h.touchDown(x1, y, 2); h.tick(2.6); CHECK(h.moving());
		h.touchMove(x2, y, 2.7); a = h.touchUp(x2, y, 2.8);
		CHECK(a.type == Action::Changed && h.items()[6].key == "nds/3" && !h.moving());
		h.touchDown(500, y, 4); h.touchMove(100, y, 4.1); a = h.touchUp(100, y, 4.2);
		CHECK(a.type == Action::None && !h.moving());
	}
	{
		// a tile put past the end leaves empty places before it, and they are saved; the others stay where they were
		Home h(assets);
		h.setItems(fake(4));	// (0 to 3, then the folder)
		h.key(Key::Y); h.key(Key::Down); CHECK(h.items()[0].key == "nds/1" && h.items()[1].key == "nds/0" && h.items()[2].key == "nds/2");
		h.key(Key::Right); h.key(Key::Right); CHECK(h.selected() == 7 && h.items().size() == 8 && h.items()[0].key.empty() && h.items()[1].key == "nds/1");
		CHECK(h.key(Key::A).type == Action::Changed && h.save(out + "gaps.txt"));
		Home again(assets);
		again.load(out + "gaps.txt");
		again.setItems(fake(4));
		CHECK(again.items().size() == 8 && again.items()[0].key.empty() && again.items()[7].key == "nds/0" && again.items()[5].key.empty());
		// an empty place can be chosen but nothing is started there
		while (again.selected() != 0) again.key(again.selected() % 3 ? Key::Up : Key::Left);
		CHECK(!again.chosen() && again.key(Key::A).type == Action::None);
		again.key(Key::Y); CHECK(!again.moving());
		// back to the front: the places at the end go
		again.key(Key::Right); again.key(Key::Right); again.key(Key::Down);
		again.key(Key::Y); again.key(Key::Left); again.key(Key::Left); again.key(Key::Up); again.key(Key::A);
		CHECK(again.items().size() == 5 && again.items()[0].key == "nds/0");
	}
	{
		// the game played last: a wide tile in front, the grid goes round it, in every size
		Home h(assets);
		h.setItems(fake(20));
		h.setLast("nds/7", "2 h ago");
		CHECK(h.selected() == -1 && h.chosen() && h.chosen()->key == "nds/7" && h.items().size() == 21);
		CHECK(h.key(Key::A).key == "nds/7");
		h.key(Key::Y); CHECK(!h.moving());
		h.key(Key::Down); CHECK(h.selected() == 0); h.key(Key::Up); CHECK(h.selected() == -1);
		for (int rows = 4; rows >= 1; rows--)
		{
			while (h.rows() < rows) h.key(Key::R);
			while (h.rows() > rows) h.key(Key::L);
			// every tile is reached by its own middle, and no two are in one place
			std::set<std::pair<int, int>> places;
			for (int i = -1; i < 21; i++)
			{
				float x, y;
				h.choose(i < 0 ? "nds/0" : h.items()[i].key);
				h.middle(i, x, y);
				if (i < 0) continue;
				CHECK(places.insert({(int)x, (int)y}).second || rows < 4);
				h.touchDown(x, y, 10 + i); Action a = h.touchUp(x, y, 10.1 + i);
				CHECK(h.selected() == i && a.type != Action::None);
			}
			while (h.selected() >= 0 && h.selected() >= rows) h.key(Key::Left);
			h.key(Key::Left); while (h.selected() > 0) h.key(Key::Up); h.key(Key::Up); h.key(Key::Left);
			CHECK(h.selected() <= 0);
		}
		h.setLast("", ""); CHECK(h.selected() >= 0);
	}
	{
		// what moves comes to rest: nothing is drawn for ever, which would empty the battery
		Home h(assets);
		h.animate(true);
		h.setItems(fake(20));
		double now = 1;
		auto rest = [&] { int n = 0; while (h.tick(now += .016) && n < 1000) n++; return n; };
		rest();
		h.key(Key::Right); CHECK(h.tick(now += .016)); int n = rest(); CHECK(n > 10 && n < 200);
		h.key(Key::Y); h.key(Key::Right); h.key(Key::A); n = rest(); CHECK(n > 10 && n < 200);
		CHECK(!h.tick(now += .5));
		// after a while on one tile the help comes, once
		n = 0; for (int i = 0; i < 8; i++) n += h.tick(now += .5); CHECK(n == 1);
		for (int i = 0; i < 30; i++) h.key(Key::Right);
		rest();
		float x, y;
		h.middle(h.selected(), x, y); CHECK(x > 0 && x < 640 && y > 60 && y < 480);	// (in view)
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
		// a .zcci: a card made here (NCSD, its first partition's ExeFS with an "icon"), packed as Azahar packs one, in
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
	{
		// the little scene of a 3DS game: a card made here (banner-maker.h)
		const std::string path = out + "scene.cci";
		auto write = [&](const making::Bytes& b) { FILE* f = fopen(path.c_str(), "wb"); CHECK(f && fwrite(b.data(), 1, b.size(), f) == b.size()); if (f) fclose(f); };
		const making::Bytes made = making::banner();
		write(making::card(made));
		CHECK(readExefs(path, "banner") == made && readExefs(path, "icon").empty());
		const Banner b = readBanner(path);
		CHECK(b.parts.size() == 4 && b.textures.size() == 5 && b.motions.size() == 2 && b.turns());
		if (b.parts.size() == 4)
		{
			// (the see-through sign comes last; the badge stands only in the language's part)
			const Banner::Part &box = b.parts[0], &ribbon = b.parts[1], &badge = b.parts[2], &sign = b.parts[3];
			CHECK(box.kind == Banner::Kind::Solid && box.points.size() == 24 && box.corners.size() == 36 && box.directed && !box.colored);
			CHECK(sign.kind == Banner::Kind::Clear && sign.points.size() == 4 && sign.corners.size() == 6 && badge.points.size() == 4);
			CHECK(ribbon.holds.size() == 2 && ribbon.holds[0].rest && !box.holds[0].rest && ribbon.points[1].bone[1] == 1 && ribbon.points[1].share[1] == 255 && !ribbon.points[1].share[0]);
			// Where everything stands: the box on its arm, which is turned; the ribbon as it is written; the badge
			CHECK(std::fabs(b.low[0] + 16) < .01f && std::fabs(b.high[0] - 16) < .01f && std::fabs(b.low[1] + 10) < .01f && std::fabs(b.high[1] - 11) < .01f && std::fabs(b.low[2] + 8) < .01f && std::fabs(b.high[2] - 13) < .01f);
			// the sign has the picture of its language, not the one all share
			const int at = b.materials[(size_t)sign.material].maps[0].picture;
			CHECK(at >= 0 && b.materials[(size_t)box.material].maps[0].picture != at && b.materials[(size_t)box.material].maps[0].wrapU == 0);
			if (at >= 0) CHECK(b.textures[(size_t)at].px[32 * 64 + 32] == 0xffffd54a);
		}
		// what is where in a picture, in its hundredths: the colour there
		auto at = [](const Sprite& p, int x, int y) { return p.px[(size_t)(p.h * y / 100) * p.w + (size_t)(p.w * x / 100)]; };
		auto near = [](uint32_t q, uint32_t want) { for (int k = 0; k < 32; k += 8) if (std::abs((int)(q >> k & 255) - (int)(want >> k & 255)) > 5) return false; return true; };
		const Sprite s = paintBanner(b, 430, 272, 0, 2);
		int full = 0;
		for (uint32_t q : s.px) full += q >> 24 == 255;
		CHECK(full > 430 * 272 / 4 && !(s.px[0] >> 24));
		const uint32_t colors[4] = {at(s, 46, 45), at(s, 85, 90), at(s, 11, 12), at(s, 12, 25)};
		// the sign, the ribbon (its white picture, half of it), the badge, the box's edge
		const uint32_t want[4] = {0xffffd54a, 0xff808080, 0xff0000ff, 0xffffc83d};
		for (int i = 0; i < 4; i++) { if (!near(colors[i], want[i])) printf("colour %d is %08x\n", i, colors[i]); CHECK(near(colors[i], want[i])); }
		// it moves: after a second the ribbon's end is up and the ribbon red (half of it), after two all begins again
		const Sprite half = paintBanner(b, 430, 272, 1.02), round = paintBanner(b, 430, 272, 2), once = paintBanner(b, 430, 272, 0);
		CHECK(near(at(half, 95, 65), 0xff800000) && !(at(once, 95, 65) >> 24) && round.px == once.px);
		// painted by several, it is the same picture; a smaller one enlarged is nearly the same
		CHECK(paintBanner(b, 430, 272, .4, 1, 3).px == paintBanner(b, 430, 272, .4).px);
		{
			const Sprite rough = paintBanner(b, 430, 272, 0, .6f);
			size_t off = 0;
			for (size_t i = 0; i < rough.px.size(); i++) for (int k = 0; k < 32; k += 8) if (std::abs((int)(rough.px[i] >> k & 255) - (int)(once.px[i] >> k & 255)) > 60) { off++; break; }
			CHECK(rough.w == 430 && rough.h == 272 && off < rough.px.size() / 12);
		}
		// damaged ones: whatever is wrong in them, there is at most less to see
		std::vector<uint8_t> plain = making::cgfx(true, 0xffff0000);
		uint32_t dice = 7;
		auto roll = [&](size_t n) { dice = dice * 1664525u + 1013904223u; return (size_t)(dice >> 8) % n; };
		int left = 0;
		for (int i = 0; i < 1500; i++)
		{
			std::vector<uint8_t> bad = i & 1 ? made : std::vector<uint8_t>(0x88, 0);
			if (!(i & 1))	// (inside the packing, where every pointer is)
			{
				std::vector<uint8_t> inner = plain;
				for (int k = 0; k < 6; k++) inner[roll(k & 1 ? inner.size() : 0x9c) + 0] = (uint8_t)roll(256);
				for (int k = 0; k < 6; k++) { const size_t at = inner.size() - 1 - roll(6000); inner[at] = (uint8_t)roll(256); }
				memcpy(bad.data(), "CBMD", 4); bad[8] = 0x88;
				bad.push_back(0x11); for (int k = 0; k < 3; k++) bad.push_back((uint8_t)(inner.size() >> (8 * k)));
				for (size_t at = 0; at < inner.size(); at++) { if (at % 8 == 0) bad.push_back(0); bad.push_back(inner[at]); }
			}
			else if (i % 3 == 0) bad.resize(roll(bad.size()));
			else for (int k = 0; k < 4; k++) bad[roll(bad.size())] = (uint8_t)roll(256);
			const Banner q = parseBanner(bad);
			left += !q.empty();
			if (i % 5 == 0) paintBanner(q, 60, 40, i * .01, i % 10 ? 1 : .7f);
		}
		printf("banners: of 1500 damaged ones %d still show something\n", left);

		// on the home screen: read once its tile was chosen for a moment, it moves for as long as the game is chosen
		const std::string second = out + "second.3ds";
		{ const making::Bytes g = making::card(making::banner()); FILE* f = fopen(second.c_str(), "wb"); CHECK(f && fwrite(g.data(), 1, g.size(), f) == g.size()); if (f) fclose(f); }
		{
			Home h(assets);
			Item it; it.key = path; it.title = "Our Test Game"; it.system = "3DS"; it.seconds = 7800;
			Item other; other.key = "other.nds"; other.title = "Other"; other.system = "DS";
			Item more; more.key = second; more.title = "The Second"; more.system = "3DS";
			h.setItems({it, other, more});
			Status s2; s2.date = "23 Dec"; s2.clock = "09:00"; s2.battery = 80;
			Canvas top(1024, 768);
			for (int one = 0; one < 2; one++)
			{
				if (one) h.setLine(true);
				for (const Look& l : LOOK_COLORS)
				{
					useLook(l.value);
					h.drawTop(top, s2);
					CHECK(h.banner());
					png(out + (one ? "scene-row" : "scene") + (l.value[0] ? l.value : "-aurora") + "-top.png", top);
				}
			}
			h.setLine(false);
			useLook("");
			h.animate(true);
			double now = 100;
			// a round as the menu makes it: looks, draws what is new, waits as long as it may
			std::vector<uint32_t> before;
			int changes = 0, ticks = 0;
			double slowest = 0;
			auto go = [&](double seconds)
			{
				changes = ticks = 0; slowest = 0;
				for (const double end = now + seconds; now < end;)
				{
					const auto from = std::chrono::steady_clock::now();
					const bool more = h.tick(now);
					ticks++;
					if (more) { h.drawTop(top, s2); changes += top.px != before; before = top.px; }
					slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count());
					const int wait = more ? 16 : std::min(500, h.pace());
					usleep((useconds_t)wait * 1000);
					now += wait / 1000.;
				}
			};
			h.key(Key::Down); h.tick(now); CHECK(!h.banner());
			h.key(Key::Up); h.tick(now += .1); CHECK(!h.banner());
			go(.3); CHECK(!h.banner());
			go(1.2); CHECK(h.banner());
			png(out + "scene-moving-top.png", top);
			go(12);		// (long past its two seconds)
			printf("a banner on the home screen: %.1f pictures a second, one round takes %.1f ms at most\n", changes / 12., slowest);
			CHECK(changes > 12 * 12 && changes < 12 * 33 && h.pace() < 40);
			// the screens are dimmed: it stands still and the menu rests; then it goes on
			h.rest(true); go(1); go(3); CHECK(!changes && ticks < 12 && h.pace() == 500 && h.banner());
			h.rest(false); go(1); CHECK(changes > 10 && h.banner());
			// off to the next game and back again, however fast and at whatever moment: never the wrong one, never an old one
			for (int i = 0; i < 60; i++)
			{
				h.key(i % 3 ? Key::Down : Key::Up); go(.02 * (i % 7));
				CHECK(!h.banner() || (h.chosen() && h.chosen()->key != "other.nds"));
			}
			while (h.selected() > 0) h.key(Key::Up);
			go(1.5); CHECK(h.banner());
			h.key(Key::Down); h.tick(now += .02); CHECK(!h.banner());
			go(1); CHECK(h.pace() == 500 && !h.banner());
			h.key(Key::Down); h.key(Key::Down); go(.6);	// (and gone while one is being read or painted)
		}
		remove(second.c_str());
		// a file that is no game at all
		write(making::Bytes(2000, 9));
		CHECK(readBanner(path).empty());
		remove(path.c_str());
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
	Item set; set.key = "@settings"; set.title = "Settings"; items.push_back(set);
	Item f; f.key = "@more"; f.title = "More"; f.folder = true; items.push_back(f);
	Home h(assets);
	h.setItems(items);
	Status s; s.date = "23 Dec"; s.clock = "09:00"; s.battery = 80;
	Canvas top(1024, 768), bottom(1024, 768);
	h.drawTop(top, s); h.drawBottom(bottom);
	png(out + "top.png", top); png(out + "bottom.png", bottom);
	h.key(Key::Y); h.drawBottom(bottom); png(out + "moving.png", bottom);
	h.key(Key::B);
	// every look and every size, on the RG DS Plus's panels and the RG DS's
	if (items.size() > 3) h.setLast(items[2].key, "2 h ago");
	h.setTools({{"@consoles", "consoles"}, {"@buddies", "buddies"}, {"@files", "files"}, {"@settings", "settings"}, {"@power", "power"}});
	s.wifi = 3;
	for (const Look& l : LOOK_COLORS)
	{
		useLook(l.value);
		for (int rows = 1; rows <= 4; rows++)
		{
			while (h.rows() < rows) h.key(Key::R);
			while (h.rows() > rows) h.key(Key::L);
			h.drawTop(top, s); h.drawBottom(bottom);
			const std::string name = out + "look" + (l.value[0] ? l.value : "-aurora") + "-" + std::to_string(rows);
			png(name + "-top.png", top); png(name + "-bottom.png", bottom);
			Canvas small(640, 480);
			h.drawBottom(small);
			if (rows == 3) { png(name + "-small.png", small); h.drawTop(small, s); png(name + "-small-top.png", small); }
			for (const Canvas* c : {&top, &bottom}) for (uint32_t q : c->px) if (q >> 24 != 255) { CHECK(!"a hole in the picture"); break; }
		}
	}
	// a colour of your own: words in it are read on the paper and on a card, and words on it too
	{
		auto light = [](uint32_t q) { auto one = [&](int s) { const double v = (q >> s & 255) / 255.; return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); }; return .2126 * one(16) + .7152 * one(8) + .0722 * one(0); };
		auto apart = [&](uint32_t a, uint32_t b) { const double x = light(a), y = light(b); return (std::max(x, y) + .05) / (std::min(x, y) + .05); };
		for (const Look& l : LOOK_COLORS)
			for (const Tint& t : TINTS)
			{
				tintValue() = t.value; useLook(l.value);
				const bool good = apart(ACCENT, PAPER) >= 4.5 && apart(ACCENT, ON_ACCENT) >= 4.5;
				if (!good) std::fprintf(stderr, "colour %s in look %s: %.2f on the paper, %.2f under words\n", t.name, l.value, apart(ACCENT, PAPER), apart(ACCENT, ON_ACCENT));
				if (*t.value) CHECK(good);
			}
		tintValue() = "no such colour"; useLook(""); CHECK(ACCENT == LOOK_COLORS[0].accent);
		tintValue() = "";
	}
	// the one row: the grid's rows come back after it, the order is the same, and it is drawn in every look
	{
		const int rows = h.rows();
		std::vector<std::string> before;
		for (const Item& i : h.items()) before.push_back(i.key);
		h.setLine(true);
		CHECK(h.inLine() && h.selected() >= 0);
		std::vector<Item> more = items;
		Picture cover; cover.w = cover.h = 192; cover.px.resize(192 * 192);
		for (int y = 0; y < 192; y++) for (int x = 0; x < 192; x++) cover.px[y * 192 + x] = std::hypot(x - 96, y - 80) < 46 ? 0xffffd23f : mix(0xff2456c8, 0xff18a88a, y / 192.f);
		if (more.size() > 1) more[1].icon = cover;
		Home r(assets);
		r.setItems(more); r.setLine(true);
		r.setTools({{"@consoles", "consoles"}, {"@buddies", "buddies"}, {"@friends", "friends"}, {"@settings", "settings"}, {"@plaza", "plaza"}});
		for (const Look& l : LOOK_COLORS)
		{
			useLook(l.value);
			r.drawTop(top, s); r.drawBottom(bottom);
			png(out + "row" + (l.value[0] ? l.value : "-aurora") + "-top.png", top); png(out + "row" + (l.value[0] ? l.value : "-aurora") + "-bottom.png", bottom);
			for (const Canvas* c : {&top, &bottom}) for (uint32_t q : c->px) if (q >> 24 != 255) { CHECK(!"a hole in the picture"); break; }
		}
		useLook("");
		r.key(Key::Right); r.key(Key::Down); CHECK(r.button() >= 0); r.drawBottom(bottom); png(out + "row-down-bottom.png", bottom);
		CHECK(r.key(Key::A).key[0] == '@'); r.key(Key::Up); CHECK(r.button() < 0);
		// by touch: a round button, and the way out of a folder
		CHECK(r.touchDown(320, 372, 60).type == Action::None && r.touchUp(320, 372, 60.1).key == "@friends");
		r.touchDown(320, 372, 61); CHECK(r.touchUp(320, 372, 61.8).key == "@bar:@friends");
		h.save(out + "row-order.txt");
		h.setLine(false);
		CHECK(h.rows() == rows && !h.inLine());
		std::vector<std::string> now;
		for (const Item& i : h.items()) now.push_back(i.key);
		CHECK(now == before);
		Home kept(assets); kept.setLine(true); kept.load(out + "row-order.txt"); kept.setItems(items); kept.setLine(false); CHECK(kept.rows() == rows);
	}
	// a top screen left as it was is the same as one drawn anew
	{
		h.animate(false);
		h.tick(50);
		Canvas anew(1024, 768);
		h.drawTop(top, s); h.drawTop(top, s); h.drawTop(anew, s);
		CHECK(top.px == anew.px);
		std::fill(top.px.begin(), top.px.end(), 0xff000000u);
		h.stale(); h.drawTop(top, s); CHECK(top.px == anew.px);
		h.key(Key::Right); h.drawTop(top, s); CHECK(top.px != anew.px);
	}
	// the scenery in white on white is white everywhere: no colour runs over into the next one, at any size
	useLook("");
	for (int w : {1024, 640})
	{
		Art art(assets);
		Canvas c(w, w * 3 / 4);
		art.view.compose(c, 0xffffffff, 0xffffffff);
		size_t bad = 0;
		for (uint32_t q : c.px) bad += q != 0xffffffffu;
		CHECK(!art.view.weights.empty() && bad == 0);
		art.view.compose(c, 0xffd3eeff, 0xff86c5fb);
		for (uint32_t q : c.px) if ((q & 255) < 0xfa) { CHECK(!"a wrong colour in the scenery"); break; }
	}
	// a box is what its rule says at every pixel, however it is filled
	{
		Canvas is(200, 150), should(200, 150);
		std::fill(is.px.begin(), is.px.end(), 0xff102030u);
		should.px = is.px;
		struct { float x, y, w, h, r, b; uint32_t col; } const boxes[] = {{3.3f, 4.7f, 120.4f, 60.9f, 12, 3, 0xffabcdefu}, {40, 50, 90, 70, 45, 0, 0x80ff8000u}, {-9, -9, 30.5f, 200, 6, 1.5f, 0xff00ff00u}, {60.2f, 90.1f, 5, 4, 2, 1, 0xffffffffu}, {0, 0, 200, 150, 0, 0, 0x30ffffffu}};
		for (auto& b : boxes)
		{
			Pen p(is); p.s = 1;
			p.box(b.x, b.y, b.w, b.h, b.r, b.col, b.b, 0xffaa3366u);
			const float r = std::min(b.r, std::min(b.w, b.h) / 2);
			for (int y = 0; y < 150; y++)
				for (int x = 0; x < 200; x++)
				{
					const float o = covered(x + .5f, y + .5f, b.x, b.y, b.w, b.h, r), in = b.b > 0 ? covered(x + .5f, y + .5f, b.x + b.b, b.y + b.b, b.w - 2 * b.b, b.h - 2 * b.b, std::max(0.f, r - b.b)) : o;
					if (o <= 0) continue;
					uint32_t& d = should.px[(size_t)y * 200 + x];
					blend(d, b.col, in);
					if (b.b > 0) blend(d, 0xffaa3366u, std::max(0.f, o - in));
				}
			CHECK(is.px == should.px);
		}
	}
	// widgets: tiles of three sizes among the others
	{
		Home g(assets);
		std::vector<Item> all = fake(17);
		for (int i = 0; i < 5; i++) { Item w; w.key = "w:" + std::to_string(i); w.title = w.key; w.widget = true; w.size = i % 3; w.light = 0xffefeaff; w.strong = 0xffb9a9f7; all.push_back(w); }
		g.setItems(all);
		CHECK(g.items().size() == 18 && g.widgets().size() == 5);	// none is there until it is put on
		const std::string file = out + "widgets.txt";
		auto at = [&](const std::string& key) { for (int i = 0; i < (int)g.items().size(); i++) if (g.items()[i].key == key) return i; return -99; };
		// every tile lies in the rows there are and on no other, and each can be reached with the pad alone
		auto fits = [&]()
		{
			Home plain(assets);
			plain.setItems(fake(17));
			while (plain.rows() != g.rows()) plain.key(plain.rows() > g.rows() ? Key::L : Key::R);
			float x0, y0, x1, y1;
			plain.middle(0, x0, y0); plain.middle(g.rows(), x1, y1);
			const float across = x1 - x0;
			float down = 1000;
			if (g.rows() > 1) { plain.middle(1, x1, y1); down = y1 - y0; }
			const float top = y0, big = 1.01f;
			struct Box { float x, y, w, h; };
			std::vector<Box> b;
			for (int i = 0; i < (int)g.items().size(); i++)
			{
				const int n = g.items()[i].key.empty() ? 0 : g.sizeOf(g.items()[i].key);
				float x, y;
				g.middle(i, x, y);
				b.push_back({ x - across * (n ? 1 : .5f), y - down * (n == 2 ? 1 : .5f), across * (n ? 2 : 1), down * (n == 2 ? 2 : 1) });
				if (b.back().y < top - down * .5f - big || b.back().y + b.back().h > top + down * (g.rows() - .5f) + big) return false;
			}
			for (size_t i = 0; i < b.size(); i++)
				for (size_t k = i + 1; k < b.size(); k++)
					if (b[i].x + b[i].w > b[k].x + big && b[k].x + b[k].w > b[i].x + big && b[i].y + b[i].h > b[k].y + big && b[k].y + b[k].h > b[i].y + big) return false;
			// (somebody wandering about on it)
			std::set<int> seen;
			unsigned way = 3;
			for (int i = 0; i < 6000; i++)
			{
				way = way * 1103515245u + 12345u;
				g.key(std::vector<Key>{ Key::Up, Key::Down, Key::Left, Key::Right }[way >> 16 & 3]);
				seen.insert(g.selected());
			}
			for (int i = 0; i < (int)g.items().size(); i++) if (!g.items()[i].key.empty() && !seen.count(i)) { printf("  not reached: %s\n", g.items()[i].key.c_str()); return false; }
			return true;
		};
		g.pickWidgets();
		CHECK(g.picking());
		for (int i = 0; i < 5; i++) { if (i) g.key(Key::Down); CHECK(g.key(Key::A).type == Action::Changed); }
		for (int i = 0; i < 5; i++) CHECK(g.has("w:" + std::to_string(i)) && g.sizeOf("w:" + std::to_string(i)) == i % 3);
		CHECK(g.key(Key::Right).type == Action::Changed);	// the size, on the card too
		CHECK(g.sizeOf("w:4") == 2 && g.key(Key::Left).type == Action::Changed && g.sizeOf("w:4") == 1);
		g.key(Key::B);
		CHECK(!g.picking() && g.items().size() == 23);
		for (int r = 0; r < 4; r++) { CHECK(fits()); g.key(Key::R); }
		while (g.rows() != 3) g.key(Key::L);
		// any sizes in any order
		unsigned dice = 7;
		auto roll = [&](unsigned n) { dice = dice * 1103515245u + 12345u; return (dice >> 16) % n; };
		for (int i = 0; i < 60; i++)
		{
			g.resize("w:" + std::to_string(roll(5)), roll(3));
			g.choose(g.items()[roll(g.items().size())].key);
			if (g.chosen() && !g.chosen()->key.empty()) { g.key(Key::Y); for (int k = 0; k < 4; k++) g.key(std::vector<Key>{ Key::Up, Key::Down, Key::Left, Key::Right }[roll(4)]); if (g.moving()) g.key(Key::A); }
			if (i % 20 == 19) g.key(i % 40 == 19 ? Key::R : Key::L);
			if (!fits()) { CHECK(!"the tiles fit beside each other"); break; }
		}
		std::set<std::string> keys;
		for (const Item& i : g.items()) if (!i.key.empty()) keys.insert(i.key);
		CHECK(keys.size() == 23);	// and none got lost
		// pulling at the corner, there and back; a tap on it is the next size
		while (g.rows() != 3) g.key(g.rows() > 3 ? Key::L : Key::R);
		g.resize("w:1", 0); g.choose("w:1");
		float x, y;
		double t = 50;
		auto edge = [&](float& cx, float& cy)
		{
			// (the ring's button sits on the tile's lower right corner)
			const int n = g.sizeOf("w:1");
			g.middle(at("w:1"), x, y);
			cx = x + (n ? 135 : 59) - 3 + (n ? .5f : 0); cy = y + (n == 2 ? 128 : 59) - 3;
		};
		float cx, cy;
		edge(cx, cy);
		g.touchDown(cx, cy, t); g.touchMove(cx + 90, cy, t += .1); CHECK(g.sizeOf("w:1") == 1);
		g.touchMove(cx + 90, cy + 90, t += .1); CHECK(g.sizeOf("w:1") == 2);
		g.touchMove(cx + 2, cy + 2, t += .1); CHECK(g.sizeOf("w:1") == 0);
		g.touchMove(cx + 90, cy, t += .1);
		CHECK(g.touchUp(cx + 90, cy, t += .1).type == Action::Changed && g.sizeOf("w:1") == 1 && g.chosen()->key == "w:1");
		edge(cx, cy);
		g.touchDown(cx, cy, t += 1); g.touchUp(cx, cy, t += .1); CHECK(g.sizeOf("w:1") == 2);
		// X while it is in the hand is the next size too
		g.key(Key::Y); g.key(Key::X); CHECK(g.moving() && g.sizeOf("w:1") == 0); g.key(Key::X); g.key(Key::A);
		// what was saved comes back: the places and the sizes, also with more games
		CHECK(g.save(file));
		{
			Home again(assets);
			again.load(file);
			again.setItems(all);
			CHECK(again.items().size() == g.items().size());
			for (size_t i = 0; i < std::min(again.items().size(), g.items().size()); i++) CHECK(again.items()[i].key == g.items()[i].key && (g.items()[i].key.empty() || again.sizeOf(g.items()[i].key) == g.sizeOf(g.items()[i].key)));
			CHECK(again.sizeOf("w:1") == 1);
		}
		// a layout from before there were sizes
		{ std::ofstream(file) << "nds/3\nw:0\nnds/1\n"; }
		Home old(assets);
		old.load(file);
		old.setItems(all);
		CHECK(old.items()[1].key == "w:0" && old.items()[2].key == "nds/1");
		// taking one off leaves the games as they are
		g.choose("nds/2");
		g.pickWidgets(); CHECK(g.shown()->key == "w:0"); g.key(Key::A); g.key(Key::B);
		CHECK(!g.has("w:0") && g.has("w:1") && fits());
		// at night the tiles are dark, by day they are light
		Status st;
		for (const char* look : { "", "-night" })
		{
			useLook(look);
			Canvas b(640, 480);
			g.choose("w:1"); g.tick(t += 3);
			g.drawBottom(b);
			g.middle(at("w:1"), x, y);
			const uint32_t q = b.px[(size_t)y * 640 + (size_t)x];
			CHECK(((q >> 8 & 255) < 90) == (std::string(look) == "-night"));
			png(out + "widgets" + look + ".png", b);
		}
		useLook("");
	}
	// the menu inside a game (ui/pause) has the same looks
	CHECK(sizeof AURORA_LOOKS / sizeof *AURORA_LOOKS == sizeof LOOK_COLORS / sizeof *LOOK_COLORS);
	for (size_t i = 0; i < sizeof LOOK_COLORS / sizeof *LOOK_COLORS; i++)
	{
		const aurora_look& a = AURORA_LOOKS[i];
		const Look& b = LOOK_COLORS[i];
		const uint32_t there[] = { a.paper, a.dot, a.tab, a.card, a.line, a.ink, a.soft, a.accent, a.on_accent, a.slot }, here[] = { b.paper, b.dot, b.tab, b.card, b.line, b.ink, b.soft, b.accent, b.onAccent, b.slot };
		CHECK(!strcmp(a.value, b.value));
		for (int n = 0; n < 10; n++) CHECK((there[n] | 0xff000000u) == here[n]);
	}
	// starting and turning off, in every look at both consoles' sizes
	for (const Look& l : LOOK_COLORS) for (int wide : { 640, 1024 })
	{
		useLook(l.value);
		Art art(assets);
		Canvas a(wide, wide * 3 / 4), b(wide, wide * 3 / 4), a2 = a, b2 = b;
		const std::string name = out + "start" + l.value + "-" + std::to_string(wide);
		drawStart(art, a, b, 1.3f); png(name + "-a-top.png", a); png(name + "-a-low.png", b);
		drawStart(art, a, b, START_SECONDS); png(name + "-b-top.png", a); png(name + "-b-low.png", b);
		drawStart(art, a2, b2, START_SECONDS + .5f); CHECK(b.px == b2.px);	// nothing is still moving at its end
		drawStop(art, a, b, .5f); png(name + "-c-top.png", a); png(name + "-c-low.png", b);
		drawStop(art, a, b, STOP_SECONDS);
		for (uint32_t v : a.px) if (v & 0xffffff) { CHECK(!"the screen is dark when it goes off"); break; }
	}
	useLook("");
	// how long a picture takes here (the handheld is several times slower)
	h.animate(true);
	double now = 100;
	int n = 0;
	clock_t up = 0, low = 0;
	for (int i = 0; i < 12; i++)
	{
		h.key(i < 6 ? Key::Right : Key::Left);
		for (int f = 0; f < 20; f++, n++) { h.tick(now += .016); clock_t t = clock(); h.drawTop(top, s); up += clock() - t; t = clock(); h.drawBottom(bottom); low += clock() - t; }
	}
	printf("moving: %.2f ms a picture for the top screen, %.2f ms for the bottom one\n", up * 1000. / CLOCKS_PER_SEC / n, low * 1000. / CLOCKS_PER_SEC / n);
	useLook("");
	printf(fails ? "aurora-home-test: %d failed\n" : "aurora-home-test: all checks passed\n", fails);
	return fails != 0;
}
