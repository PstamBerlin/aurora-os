// The media player on a made-up handheld: songs, photos, videos and a microphone that ffmpeg makes for it, every
// button and touch, what is heard and shown, and what bananad is told. Its clock runs faster than a real one.
// media-test <theme assets> <out folder, ending in />
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <sys/stat.h>
#include <unistd.h>
#include "../src/menu/ear.h"
#include "../src/menu/shell.h"
#include "../src/aurora/draw.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

using aurora::Key;
using menu::Media;
using menu::Shell;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static std::string out, root;
static bool there(const std::string& path) { return access((root + path).c_str(), F_OK) == 0; }
static bool sh(const std::string& cmd) { return system(cmd.c_str()) == 0; }

// the speakers: a mixer that is asked for its sound by hand
struct Box : menu::Speaker
{
	menu::Mixer m;
	std::vector<int16_t> b;
	int loudest = 0, most = 0;	// of the last piece; since it was set to 0
	void own(std::shared_ptr<menu::Source> s) override { m.own(s); }
	void hold(bool on) override { m.hold(on); }
	menu::Played played() override { return m.played(); }
	void hear(menu::Heard& h) override { m.hear(h); }
	void play(int frames)
	{
		b.resize((size_t)frames * 2);
		m.render(b.data(), frames);
		loudest = 0;
		for (int16_t v : b) loudest = std::max(loudest, std::abs((int)v));
		most = std::max(most, loudest);
	}
};

static aurora::Canvas top(640, 480), bottom(640, 480);
static uint32_t at(const aurora::Canvas& c, int x, int y) { return c.px[(size_t)y * (size_t)c.w + (size_t)x]; }
static int red(uint32_t p) { return p >> 16 & 255; }
static int green(uint32_t p) { return p >> 8 & 255; }
static int blue(uint32_t p) { return p & 255; }

int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	out = argv[2];
	root = out + "root";
	if (!sh("ffmpeg -version >/dev/null 2>&1") || !sh("ffprobe -version >/dev/null 2>&1")) { printf("skipped: no ffmpeg here\n"); return 0; }

	// What ffprobe says, and what it says of files that aren't any
	{
		CHECK(!menu::readInfo("").audio && !menu::readInfo("rubbish\n=\n[STREAM]").video);
		CHECK(menu::photoTurn("/no/such/file") == 1);
	}

	const std::string d = root + "/data", ff = "ffmpeg -nostdin -v error -y ";
	if (!sh("rm -rf '" + root + "' && mkdir -p '" + d + "/music/Two' '" + d + "/pictures' '" + d + "/videos' '" + d + "/banana' '" + root + "/run/banana' '" + root + "/usr/bin' '" + root + "/sys/class/backlight/backlight1'")) return 2;
	// a drum at 120 a minute, with a picture; one without a name; a short one; one that is broken
	const std::string drum = "-f lavfi -i \"aevalsrc='0.8*exp(-22*mod(t,0.5))*sin(2*PI*90*mod(t,0.5))+0.05*sin(2*PI*880*t)':s=48000:d=30\" ";
	CHECK(sh(ff + "-f lavfi -i color=red:s=64x64:d=1 -frames:v 1 '" + root + "/red.png'"));
	CHECK(sh(ff + drum + "-i '" + root + "/red.png' -map 0:a -map 1:v -c:a flac -c:v png -disposition:v attached_pic -metadata title='The drum' -metadata artist=Peter '" + d + "/music/1 a.flac'"));
	CHECK(sh(ff + "-f lavfi -i sine=f=440:d=3 '" + d + "/music/Two/Somebody - A tone.wav'"));
	std::ofstream(d + "/music/2 broken.mp3") << "this is no song";
	std::ofstream(d + "/music/._1 a.flac") << "a Mac's own file";
	CHECK(sh(ff + "-f lavfi -i color=red:s=320x240:d=1 -frames:v 1 '" + d + "/pictures/p 2.png'"));
	CHECK(sh(ff + "-f lavfi -i color=lime:s=240x320:d=1 -frames:v 1 '" + d + "/pictures/p 10.png'"));
	std::ofstream(d + "/pictures/p 11.jpg") << "no photo";
	CHECK(sh(ff + "-f lavfi -i color=blue:s=320x240:r=25:d=6 -f lavfi -i sine=f=300:d=6 -c:v mpeg4 -q:v 2 -shortest '" + d + "/videos/blue.mkv'"));
	std::ofstream(d + "/videos/zz.mp4") << "no video";
	// the microphone: two seconds of a tone, then nothing more
	std::ofstream(root + "/usr/bin/arecord") << "#!/bin/sh\nffmpeg -nostdin -v quiet -f lavfi -i sine=f=500:r=48000:d=2 -f s16le -ac 1 pipe:1\nexec sleep 100\n";
	chmod((root + "/usr/bin/arecord").c_str(), 0755);
	std::ofstream(root + "/sys/class/backlight/backlight1/bl_power") << "0\n";
	std::ofstream(root + "/run/banana/media.pid") << "1\n";

	// two Starfolks of our own, to dance
	std::vector<buddies::Buddy> two(2);
	two[0].name = "Peter"; two[0].id = 0x80000001; two[1].name = "Mika"; two[1].id = 0x80000002; two[1].hair = 12;
	{
		std::vector<uint8_t> db = buddies::emptyDb();
		buddies::writeDb(db, two);
		CHECK(sh("mkdir -p '" + d + "/banana/buddies'"));
		std::ofstream(d + "/banana/buddies/CFL_DB.dat", std::ios::binary).write((const char*)db.data(), (std::streamsize)db.size());
	}

	// a rare first dance: about one in a hundred, each kind of them, and never a second try
	{
		buddies::Dice dice(7);
		int hits = 0, kinds[buddies::NRARES] = {};
		for (int i = 0; i < 200000; i++) { std::string word; const int got = buddies::firstDance(dice, word); if (got >= 0) { hits++; kinds[got]++; } CHECK(!word.empty() && buddies::rareOf(word) == got); }
		CHECK(hits > 1800 && hits < 2200);
		for (int k : kinds) CHECK(k > 80);	// (2000 among 13)
		std::string word;
		buddies::firstDance(dice, word, 0);
		CHECK(word == "-" && buddies::firstDance(dice, word, 100) == -1 && word == "-");
		CHECK(buddies::rareKey(two[0]) != buddies::rareKey(two[1]));
	}

	menu::System sys(root);
	sys.setRares({ { buddies::rareKey(two[1]), "-" } });
	Shell shell(sys, argv[1], {});
	CHECK(!there("/run/banana/media.pid"));		// (one left by a menu that went away)
	Media& m = shell.media();
	Box box;
	m.speaker(&box);
	double now = 0;
	int drawn = 0;
	aurora::Status st; st.date = "Mon 28 Dec"; st.clock = "18:30"; st.battery = 80;
	auto look = [&] { shell.draw(top, bottom, st); };
	auto run = [&](double sec) {
		for (const double e = now + sec; now < e; now += .02)
		{
			box.play(960);
			if (shell.tick(now)) { look(); drawn++; }
			usleep(1500);
		}
	};
	auto until = [&](const std::function<bool()>& f) { for (int i = 0; i < 1500 && !f(); i++) run(.02); return f(); };
	auto shot = [&](const std::string& name) {
		look();
		for (auto* c : { &top, &bottom })
		{
			std::vector<unsigned char> p(c->px.size() * 4);
			for (size_t i = 0; i < c->px.size(); i++) { p[i*4] = c->px[i] >> 16; p[i*4+1] = c->px[i] >> 8; p[i*4+2] = c->px[i]; p[i*4+3] = 255; }
			stbi_write_png((out + name + (c == &top ? "-top" : "-bottom") + ".png").c_str(), c->w, c->h, 4, p.data(), c->w * 4);
		}
	};
	auto tap = [&](float x, float y) { shell.touchDown(x, y, now); shell.touchUp(x, y, now); };
	auto open = [&] {
		for (int i = 0; i < 40 && !(shell.home().chosen() && shell.home().chosen()->key == "@media"); i++)
			if (shell.home().selected() % 3 != 2 && shell.home().selected() + 1 < (int)shell.home().items().size()) shell.key(Key::Down);
			else { shell.key(Key::Up); shell.key(Key::Up); shell.key(Key::Right); }
		shell.key(Key::A);
	};

	open();
	CHECK(shell.page() == Shell::Playing && there("/data/recordings"));
	CHECK(m.files().size() == 3 && m.files()[0].name == "1 a" && m.files()[2].name == "Somebody - A tone");
	look();
	CHECK(until([&] { return !m.waiting(); }));
	shot("music");
	CHECK(menu::songFor(shell, "home", "", 0) != "" && !m.sounding() && shell.pace() == 500);

	// A song: heard, its picture turns on the disc, its beat is found, and the menu's own song makes room
	shell.key(Key::A);
	run(1);
	CHECK(m.playing() && box.most > 2000 && menu::songFor(shell, "home", "", 0) == "" && there("/run/banana/media.pid") && shell.pace() < 40);
	run(12);
	CHECK(m.position() > 11 && m.position() < 13.5 && m.length() > 29.9 && m.length() < 30.1);
	look();
	CHECK(red(at(top, 320 + 30, 210)) > 200 && green(at(top, 320 + 30, 210)) < 60);
	menu::Heard h;
	box.hear(h);
	CHECK(h.bpm > 118 && h.bpm < 122 && h.beats > 15 && h.beats < 30);
	shot("disc");

	// They dance: Mika has danced before and stays without a rare move; for Peter it is the first time (here a sure
	// one), which is on the card from then on. What the upper screen shows changes, also between two beats
	m.luck = 100;
	shell.key(Key::X);
	CHECK(m.dancing() && sys.setting("media_dance", "") == "on");
	run(3);
	shot("dance");
	auto was = top.px;
	run(.24);
	look();
	size_t moved = 0;
	for (size_t i = 640 * 230; i < 640 * 430; i++) moved += was[i] != top.px[i];
	CHECK(moved > 6000);

	const std::string rare = sys.rares()[buddies::rareKey(two[0])];
	CHECK(buddies::rareOf(rare) >= 0 && m.learned().find("Rare! Peter does the ") == 0 && sys.rares()[buddies::rareKey(two[1])] == "-");
	tap(80 + 48, 365);
	run(14);
	shot("rare");
	CHECK(sys.rares().size() == 2 && sys.rares()[buddies::rareKey(two[0])] == rare);

	// Paused, on again, somewhere else, by touch
	shell.key(Key::A); run(.3);
	CHECK(!m.playing() && box.loudest == 0 && !there("/run/banana/media.pid"));
	const double stood = m.position();
	run(.5); CHECK(m.position() == stood);
	shell.key(Key::A); run(.3); CHECK(m.playing() && m.position() > stood);
	tap(80 + 240, 365); run(.3);
	CHECK(m.playing() && m.position() > 14.9 && m.position() < 16);
	tap(200, 425); run(.2); CHECK(!m.playing());
	tap(200, 425); run(.2); CHECK(m.playing());

	// it goes on while another page is open, and with the lid shut, when nothing is drawn
	shell.key(Key::B); CHECK(shell.page() == Shell::Home);
	run(.5); look(); CHECK(m.playing() && box.loudest > 500);
	open(); run(.1); CHECK(m.playing() && m.song().find("1 a") != std::string::npos);
	std::ofstream(root + "/sys/class/backlight/backlight1/bl_power") << "4\n";
	run(1.2); drawn = 0; run(1); CHECK(drawn == 0 && m.playing() && there("/run/banana/media.pid"));
	std::ofstream(root + "/sys/class/backlight/backlight1/bl_power") << "0\n";
	run(1.2); CHECK(drawn > 0);

	// At its end the next one; the broken one is passed over; after the last the first
	tap(80 + 470, 365);
	CHECK(until([&] { return m.song().find("A tone") != std::string::npos; }) && m.selected() == 2);
	CHECK(until([&] { return m.position() > .2; }) && m.notice() == "One song can't be played");
	CHECK(until([&] { return m.song().find("1 a") != std::string::npos; }));
	shell.key(Key::Left); run(.1); CHECK(m.song().find("A tone") != std::string::npos);
	shell.key(Key::Y); CHECK(m.shuffled()); shell.key(Key::Y); CHECK(!m.shuffled());

	// Photos, in the order people count; the one that is none has a word for it. The song goes on
	shell.key(Key::R);
	CHECK(m.tab() == Media::Photos && m.files().size() == 3 && m.files()[1].name == "p 10");
	look();
	CHECK(until([&] { return !m.waiting(); })); run(1); look();
	CHECK(red(at(top, 320, 100)) > 240 && red(at(bottom, 60, 100)) > 200 && m.playing());
	shell.key(Key::Right); run(1.2); look();
	CHECK(green(at(top, 320, 100)) > 240 && blue(at(top, 40, 100)) < 40);
	// X: this one is the wallpaper, as big as the screen, kept on the card and there after a new start
	// (and the lower screen has none of its own any more, which a picture over both screens left there)
	{ std::ofstream f(sys.card() + "/aurora-wallpaper-low"); f << "the lower half"; }
	shell.key(Key::X);
	{
		const std::string file = sys.card() + "/aurora-wallpaper";
		CHECK(until([&] { return !access(file.c_str(), R_OK); }));
		CHECK(access((file + "-low").c_str(), F_OK) != 0);
		std::ifstream f(file, std::ios::binary);
		uint32_t head[3] = {}, q = 0;
		f.read((char*)head, sizeof head); f.read((char*)&q, 4);
		CHECK(head[1] == (uint32_t)top.w && head[2] == (uint32_t)top.h && green(q) > 240);
		look(); shot("photo-wallpaper");
		unlink(file.c_str());
	}
	tap(216, 434);
	CHECK(m.showing() && until([&] { return m.selected() == 2; }));
	CHECK(until([&] { return m.selected() == 0; }));
	shell.key(Key::B); CHECK(!m.showing() && shell.page() == Shell::Playing);
	shot("photos");

	// A video: its pictures, its sound, further on, to its end. The song waits meanwhile
	shell.key(Key::R); look();
	CHECK(m.tab() == Media::Videos && m.files().size() == 2);
	shell.key(Key::A);
	CHECK(until([&] { return blue(at(top, 320, 240)) > 200 && red(at(top, 320, 240)) < 60; }));
	run(.5);
	CHECK(m.watching() && !m.playing() && box.loudest > 500 && there("/run/banana/film.pid") && !there("/run/banana/media.pid"));
	shot("video");
	shell.key(Key::A); run(.2); CHECK(box.loudest == 0 && !there("/run/banana/film.pid"));
	shell.key(Key::A); run(.2); CHECK(box.loudest > 500);
	tap(60 + 520 * .8f, 218);
	CHECK(until([&] { return !m.watching(); }) && shell.page() == Shell::Playing);
	shell.key(Key::Down); shell.key(Key::A);
	CHECK(until([&] { return !m.watching(); }) && m.notice() == "This video can't be played");

	// A quiet voice comes out loud, however loud the press at the end was; the room behind it doesn't, and nothing wraps
	for (const float voice : { 2600.f, 300.f })
	{
		std::vector<float> s(4 * menu::RATE);
		uint32_t dice = 7;
		auto speaks = [](size_t i) { return i / (menu::RATE / 2) % 2 == 1; };
		for (size_t i = 0; i < s.size(); i++)
		{
			dice = dice * 1664525u + 1013904223u;
			s[i] = ((float)(dice >> 16) / 32768 - 1) * voice * .15f * 1.73f + 700;
			if (speaks(i)) s[i] += voice * (std::sin(i * .026f) + std::sin(i * .092f));
			if (i > s.size() - 1500 && i < s.size() - 900) s[i] = i % 40 < 20 ? 30000 : -30000;
		}
		auto rms = [&](bool said) { double all = 0; size_t n = 0; for (size_t i = menu::RATE / 2; i < s.size() - menu::RATE / 2; i++) if (speaks(i) == said && i % (menu::RATE / 2) > menu::RATE / 4) { all += (double)s[i] * s[i]; n++; } return std::sqrt(all / n); };
		menu::Recorder::raise(s);
		const double loud = rms(true), behind = rms(false);
		if (!(loud > 7000 && behind < loud * .12)) { printf("a voice of %.0f: %.0f, the room %.0f\n", voice, loud, behind); CHECK(!"loud, and the room quiet"); }
		CHECK(*std::max_element(s.begin(), s.end()) < 32000 && *std::min_element(s.begin(), s.end()) > -32000);
	}
	{ std::vector<float> none(menu::RATE, 0.f), tiny(300, 50.f); menu::Recorder::raise(none); menu::Recorder::raise(tiny); CHECK(none[5000] == 0 && tiny.size() == 300); }

	// The microphone: recorded, played in five ways, thrown away only when asked twice
	shell.key(Key::R); CHECK(m.tab() == Media::Voices && m.files().empty());
	shell.key(Key::X); CHECK(m.recording());
	for (int i = 0; i < 200; i++) { run(.02); usleep(8000); }
	shot("recording");
	shell.key(Key::X); CHECK(!m.recording() && m.files().size() == 1 && m.notice().empty());
	CHECK(sh("ffprobe -v error -show_entries stream=sample_rate,channels -of csv '" + (m.files().empty() ? "" : m.files()[0].path) + "' >/dev/null"));
	double took[2] = {};
	for (int fast = 0; fast < 2; fast++)
	{
		if (fast) { tap(75 + 3 * 123, 293); } else shell.key(Key::A);
		CHECK(until([&] { return m.sounding() && box.loudest > 1500; }));
		const double from = now;
		until([&] { return !m.sounding(); });
		took[fast] = now - from;
	}
	CHECK(took[0] > 1.2 && took[1] < took[0] * .8);
	shell.key(Key::Y); CHECK(m.files().size() == 1);
	shell.key(Key::B); CHECK(shell.page() == Shell::Playing);
	shell.key(Key::Y); shell.key(Key::Y); CHECK(m.files().empty());

	// A game starts in the middle of a song: silence, nothing left behind; after it the song is where it was
	shell.key(Key::R); shell.key(Key::A); run(1);
	CHECK(m.tab() == Media::Music && m.playing());
	const std::string song = m.song();
	const double place = m.position();
	m.rest(); run(.2);
	CHECK(!m.sounding() && box.loudest == 0 && !there("/run/banana/media.pid"));
	tap(200, 425); run(.3); CHECK(m.playing() && m.song() == song && m.position() > place - .5);
	m.rest();
	// their own page shows it
	shell.key(Key::B);
	for (int i = 0; i < 10; i++) shell.key(Key::Left);
	for (int i = 0; i < 40 && !(shell.home().chosen() && shell.home().chosen()->key == "@buddies"); i++)
		if (shell.home().selected() % 3 != 2 && shell.home().selected() + 1 < (int)shell.home().items().size()) shell.key(Key::Down);
		else { shell.key(Key::Up); shell.key(Key::Up); shell.key(Key::Right); }
	shell.key(Key::A); CHECK(shell.page() == Shell::People);
	shot("starfolks");
	m.speaker(nullptr);
	printf(fails ? "%d checks failed\n" : "the media player: all good\n", fails);
	return fails != 0;
}
