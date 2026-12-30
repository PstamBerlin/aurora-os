// The Plaza's gate from the first beam of light to the dance of all who came, with pretend visitors: none, one, ten and
// broken ones, skipping, leaving in the middle, and the guest book.
// gate-test <theme assets> <out folder, ending in />          the checks, and a picture of each part
// gate-test <theme assets> <out folder> cost             how long a picture of each part takes
// gate-test <theme assets> <out folder> film <visitors> [look]  the whole of it as raw pictures on stdout, 25 a second,
//                                                      512 wide, the upper screen over the lower one (768 high); on stderr
//                                                      each sound and when it is heard
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../src/menu/ear.h"
#include "../src/menu/shell.h"
#include "../src/near/air.h"
#include "../src/near/book.h"
#include "../src/aurora/draw.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"

using aurora::Key;
using menu::Gate;
using menu::Shell;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static std::string out;
static aurora::Canvas top(1024, 768), bottom(1024, 768);

static std::string visitor(int seed, int picture, int piece, int rare = -1)
{
	meet::Visitor v;
	buddies::Dice d((uint32_t)seed * 7919u + 3);
	buddies::randomFace(v.who, d);
	v.who.shirt = seed % 12; v.who.hat = seed % 3 ? 0 : seed % buddies::HATS;
	v.greeting = seed * 3 % meet::NGREETINGS; v.dance = seed * 5 % buddies::DANCES; v.rare = rare; v.picture = picture; v.piece = piece;
	return meet::body(v);
}

// a screen at half its size, added at the end of what is there
static void half(const aurora::Canvas& c, std::vector<unsigned char>& to)
{
	for (int y = 0; y < c.h; y += 2) for (int x = 0; x < c.w; x += 2)
	{
		const uint32_t *p = &c.px[(size_t)y * c.w + x], *q = p + c.w;
		for (int sh : { 16, 8, 0 }) to.push_back((unsigned char)(((p[0] >> sh & 255) + (p[1] >> sh & 255) + (q[0] >> sh & 255) + (q[1] >> sh & 255) + 2) / 4));
	}
}

// a console of its own: a folder, the menu, and the real aurora-meet that only has no Bluetooth chip
struct Console
{
	std::string root;
	std::unique_ptr<menu::System> sys;
	std::unique_ptr<meet::Air> air;
	std::unique_ptr<Shell> sh;
	menu::Ear ear;
	meet::Options o;
	double now = 700;
	std::vector<std::string> clicks;
	std::function<void()> frame;

	Console(const std::string& name, const std::string& assets, int own = 1)
	{
		root = out + name;
		if (system(("rm -rf '" + root + "'").c_str())) {}
		put("/data/roms/nds/Pear.nds", "x"); put("/data/banana/x", ""); put("/run/banana/x", ""); put("/usr/bin/aurora-meet", "#!/bin/sh\n");
		chmod((root + "/usr/bin/aurora-meet").c_str(), 0755);
		o.home = root + "/data/banana/aurora-meetwork"; o.run = root + "/run/banana/meet"; o.script = root + "/none"; o.banana = root + "/run/banana"; o.settings = root + "/none";
		o.open = [] { return -1; };
		sys.reset(new menu::System(root));
		if (own)
		{
			std::vector<buddies::Buddy> all(1);
			buddies::Buddy& b = all[0];
			b.id = 77; b.name = "Pia"; b.hair = 50; b.shirt = 3; b.system[2] = 8;
			buddies::Dice d(5);
			for (int i = 1; i < own; i++) { buddies::Buddy o; buddies::randomFace(o, d); o.id = 77u + (unsigned)i; o.name = "Six"; o.system[2] = 8; all.push_back(o); }
			std::vector<uint8_t> db = buddies::emptyDb();
			buddies::writeDb(db, all);
			put("/data/banana/buddies/x", "");
			sh.reset(new Shell(*sys, assets, { root + "/data/roms/nds" }));
			std::ofstream(sh->buddies().ownFile(), std::ios::binary).write((const char*)db.data(), (std::streamsize)db.size());
		}
		start();
		sh.reset(new Shell(*sys, assets, { root + "/data/roms/nds" }));
		sh->reload();
	}
	void put(const std::string& path, const std::string& text)
	{
		const std::string at = root + path;
		for (size_t i = out.size(); (i = at.find('/', i + 1)) != std::string::npos;) mkdir(at.substr(0, i).c_str(), 0755);
		std::ofstream(at, std::ios::binary) << text;
	}
	std::string read(const std::string& path) { std::ifstream f(root + path, std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), {}); }
	void start() { std::string why; air.reset(new meet::Air(o)); CHECK(air->start(why)); }
	// they are at the gate as if they had come by: lines that aurora-meet reads as it starts
	void waiting(const std::vector<std::string>& who)
	{
		std::string f;
		for (const std::string& w : who) f += "w " + hex(w) + "\n";
		put("/data/banana/aurora-meetwork/gate", f);
		start();
	}
	static std::string hex(const std::string& w) { std::string s; char h[3]; for (unsigned char c : w) { snprintf(h, 3, "%02x", c); s += h; } return s; }
	void pass(double s, menu::Touch hand = menu::Touch::None)
	{
		for (int i = 0; i < s * 25 - .01; i++)
		{
			sh->tick(now += .04);
			const menu::Ear::Heard h = ear.listen(*sh, hand, false);
			hand = menu::Touch::None;
			if (!h.click.empty()) clicks.push_back(h.click);
			if (i % 5 == 0) air->step(0);
			if (frame) frame();
		}
	}
	void key(Key k) { sh->key(k); pass(.04, k == Key::B ? menu::Touch::Back : k == Key::A ? menu::Touch::Choose : menu::Touch::Key); }
	Gate& gate() { return sh->gate(); }
	void toPlaza()
	{
		for (int i = 0; i < 40 && !(sh->home().chosen() && sh->home().chosen()->key == "@plaza"); i++)
		{
			if (i % 3 != 2) { sh->key(Key::Down); continue; }
			sh->key(Key::Right); sh->key(Key::Up); sh->key(Key::Up);
		}
	}
	void open()	// from the home screen on to the Plaza and to its gate
	{
		toPlaza();
		sh->key(Key::A); CHECK(sh->page() == Shell::Square); pass(.04);
		sh->key(Key::L); CHECK(sh->page() == Shell::Meeting); pass(.04);
	}
	void draw() { aurora::Status s; s.date = "Wed 30 Dec"; s.clock = "18:30"; s.battery = 80; sh->draw(top, bottom, s); }
	void shot(const std::string& name)
	{
		draw();
		for (auto* c : { &top, &bottom })
		{
			std::vector<unsigned char> d;
			half(*c, d);
			stbi_write_png((out + name + (c == &top ? "-top" : "-bottom") + ".png").c_str(), 512, 384, 3, d.data(), 512 * 3);
		}
	}
	bool heard(const char* c) const { return std::find(clicks.begin(), clicks.end(), c) != clicks.end(); }
	int count(const char* c) const { return (int)std::count(clicks.begin(), clicks.end(), c); }
	meet::Book book() { return Gate::book(*sys); }
	int pieces() { return Gate::pieces(*sys).count(); }
};

static void theBook()
{
	meet::Book b;
	CHECK(b.total() == 0 && b.guests().empty() && b.add("nobody") == 0 && b.total() == 0);
	const std::string one = visitor(1, 0, 3), two = visitor(2, 0, 4);
	CHECK(b.add(one) == 1 && b.add(two) == 1 && b.add(one) == 2 && b.total() == 3 && b.guests().size() == 2 && b.guests()[0].visits == 2);
	std::string dressed = one; dressed[27] = 2;		// (another hat: still the same one, and the hat is the new one)
	CHECK(b.add(dressed) == 3 && b.guests().size() == 2 && b.guests()[0].body[27] == 2);
	meet::Book c; c.load(b.save());
	CHECK(c.save() == b.save() && c.total() == 4);
	// whatever stands in the file, it is read without harm: cut off at every place, and full of nonsense
	const std::string all = b.save();
	for (size_t i = 0; i <= all.size(); i++) { c.load(all.substr(0, i)); CHECK(c.guests().size() <= 2 && c.total() <= 4); }
	c.load("total 99999999999\ng 12 3\ng " + std::string(80, 'z') + " 1\ng " + std::string(80, 'f') + " 0\ntotal -4\n\ng\n");
	CHECK(c.total() == 0 && c.guests().empty());
	c.load(all + all + "\r\n");
	CHECK(c.guests().size() == 2);
	c.load("total 1\n" + all.substr(all.find("g ")));
	CHECK(c.total() == 4);					// (never fewer than there are in it)
	for (int i = 0; i < 100; i++) b.add(visitor(100 + i, 0, 0));
	CHECK(b.guests().size() == meet::Book::MOST && b.total() == 104);
	CHECK(b.save().find("Pia") == std::string::npos);
	std::set<int> round;
	for (int i = 0; i <= 200; i++) if (meet::Book::round(i)) round.insert(i);
	CHECK(round == (std::set<int>{ 1, 5, 10, 25, 50, 75, 100, 150, 200 }));
}

static void visits(const std::string& assets)
{
	{	// nobody: the gate stays shut and says so
		Console c("nobody", assets);
		c.open();
		CHECK(c.gate().view() == Gate::Asking);
		c.key(Key::A); c.pass(1); CHECK(c.gate().on() && c.gate().view() == Gate::Waiting);
		c.key(Key::A); CHECK(c.gate().view() == Gate::Waiting && !c.gate().notice().empty() && !c.gate().cues());
		c.key(Key::Y); CHECK(c.gate().view() == Gate::Waiting && c.book().total() == 0 && c.read("/data/banana/aurora-visitors.txt").empty());
		c.shot("0-nobody");
	}
	{	// one, watched to the end without a press: every part in its order, a sound for each, and the first visitor is a feast
		Console c("one", assets);
		c.waiting({ visitor(5, 1, 6, 0) });
		c.open(); c.pass(.6); c.shot("1-waiting");
		c.key(Key::A);
		CHECK(c.gate().view() == Gate::Visiting && c.gate().act() == Gate::Opening && c.gate().total() == 1 && c.pieces() == 1 && c.book().total() == 1);
		static const char* const NAME[] = { "opening", "coming", "greeting", "answer", "dancing", "rare", "giving", "unwrap", "fitting", "cheer" };
		static const double WHEN[] = { 1.05, 1.1, .8, .8, 1.5, 1.9, .9, 1.7, 1.1, 1.3 };
		std::vector<int> order;
		double from = c.now;
		for (int i = 0; i < 25 * 60 && c.gate().view() == Gate::Visiting; i++)
		{
			if (order.empty() || order.back() != c.gate().act()) { order.push_back(c.gate().act()); from = c.now; }
			const double was = c.now - from;
			c.pass(.04);
			if (c.gate().view() == Gate::Visiting && order.back() == c.gate().act() && was < WHEN[order.back()] && was + .041 >= WHEN[order.back()]) c.shot(std::string("2-") + (char)('a' + order.back()) + "-" + NAME[order.back()]);
		}
		CHECK(order == (std::vector<int>{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 }));
		CHECK(c.gate().view() == Gate::Waiting && c.gate().waiting() == 0 && c.gate().guests().size() == 1 && c.sh->page() == Shell::Meeting);
		for (const char* s : { "gate-light", "gate-open", "gate-rare", "gate-hand", "gate-shake", "gate-gift", "gate-fit", "gate-cheer" })
		{
			CHECK(c.count(s) == 1);
			CHECK(access((assets + "/music/clicks/" + s + ".wav").c_str(), R_OK) == 0);
		}
		CHECK(!c.heard("gate-next") && access((assets + "/music/clicks/gate-next.wav").c_str(), R_OK) == 0);
		CHECK(c.air->gate().size() == 0);
		c.pass(1); c.shot("3-after");
	}
	{	// ten, each part gone on with A: they follow each other by themselves, and in the end all of them dance
		Console c("ten", assets);
		std::vector<std::string> who;
		for (int i = 0; i < 10; i++) who.push_back(visitor(20 + i, 2, i));
		c.waiting(who);
		c.open(); c.pass(.2); CHECK(c.gate().waiting() == 10); c.shot("4-ten");
		c.key(Key::A);
		int cheers = 0, presses = 0, answers = 0;
		for (; presses < 200 && c.gate().view() == Gate::Visiting; presses++)
		{
			CHECK(c.gate().total() == c.book().total() && c.gate().total() + c.gate().waiting() == 10);
			cheers += c.gate().act() == Gate::Cheer; answers += c.gate().act() == Gate::Answer;
			if (c.gate().total() == 4 && c.gate().act() == Gate::Coming) { c.pass(.8); c.shot("5-fourth"); }
			c.key(Key::A);
		}
		CHECK(cheers == 3 && answers == 1 && presses < 80);	// (the first, the fifth, the tenth; yours answers the first)
		CHECK(c.gate().view() == Gate::Together && c.gate().party().size() == 10 && c.pieces() == 10);
		c.pass(3); c.shot("6-together");
		c.key(Key::Y); CHECK(c.gate().view() == Gate::Together);
		c.key(Key::A); CHECK(c.gate().view() == Gate::Waiting && c.gate().guests().size() == 3 && c.air->gate().size() == 0);
		c.pass(1); c.shot("7-after-ten");
	}
	{	// everything skipped with one button: nobody and nothing is lost, and it is over soon
		Console c("skip", assets);
		std::vector<std::string> who;
		for (int i = 0; i < 9; i++) who.push_back(visitor(40 + i, i % 5, i));
		who.insert(who.begin() + 4, std::string(meet::BODY, '\xff'));
		c.waiting(who);
		c.open(); c.key(Key::A); c.key(Key::Y);
		CHECK(c.gate().rushing());
		c.key(Key::B); c.key(Key::A);				// (a press meanwhile changes nothing)
		const double from = c.now;
		while (c.gate().rushing() && c.now - from < 9) c.pass(.04);
		CHECK(c.now - from < 2.5 && c.gate().view() == Gate::Together);
		CHECK(c.book().total() == (int)c.gate().party().size() && c.gate().party().size() >= 9 && c.pieces() >= 9);
		c.pass(1); CHECK(c.air->gate().size() == 0);
		c.key(Key::B); CHECK(c.gate().view() == Gate::Waiting);
		// back a moment later: nobody of them stands there again
		c.key(Key::B); c.sh->key(Key::L); CHECK(c.gate().waiting() == 0);
	}
	{	// left in the middle, and the console switched off in the middle: who came in is written down, the others wait
		Console c("middle", assets);
		c.waiting({ visitor(61, 0, 1), visitor(62, 0, 2), visitor(63, 0, 3) });
		c.open(); c.key(Key::A); c.key(Key::A); c.key(Key::A);
		c.key(Key::B);
		CHECK(c.gate().view() == Gate::Waiting && c.gate().waiting() == 2 && c.book().total() == 1 && c.pieces() == 1);
		c.key(Key::A); c.pass(1);
		CHECK(c.gate().waiting() == 1 && c.book().total() == 2);
		c.sh.reset(new Shell(*c.sys, assets, { c.root + "/data/roms/nds" })); c.sh->reload();	// off, and on again
		c.start();
		c.open();
		CHECK(c.gate().waiting() == 1 && c.book().total() == 2 && c.pieces() == 2);
		// a card that takes no guest book: the visitor goes on waiting, and the piece isn't given either
		mkdir((c.sys->card() + "/aurora-visitors.txt.new").c_str(), 0755);
		c.key(Key::A); CHECK(c.gate().view() == Gate::Waiting && !c.gate().notice().empty() && c.gate().waiting() == 1 && c.pieces() == 2 && c.book().total() == 2);
		rmdir((c.sys->card() + "/aurora-visitors.txt.new").c_str());
		c.key(Key::A); CHECK(c.gate().view() == Gate::Visiting && c.pieces() == 3 && c.book().total() == 3);
	}
	{	// somebody who was here before; a double; and a picture that becomes whole is seen on its own page
		Console c("again", assets);
		const std::string old = visitor(70, 0, 5);
		meet::Book b; b.add(old); b.add(visitor(71, 0, 6));
		c.put("/data/banana/aurora-visitors.txt", b.save());
		c.put("/data/banana/aurora-pieces.txt", "pieces fffe 0\n");
		c.waiting({ old, visitor(72, 0, 0), visitor(73, 1, 4) });
		c.open(); c.key(Key::A);
		CHECK(c.gate().visits() == 2 && c.gate().total() == 3);
		while (c.gate().act() != Gate::Fitting) c.key(Key::A);
		c.pass(1.8); c.shot("8-double");
		while (c.gate().total() == 3 && c.gate().view() == Gate::Visiting) c.key(Key::A);
		CHECK(c.gate().total() == 4);
		for (int i = 0; i < 20 && c.sh->page() == Shell::Meeting; i++) c.key(Key::A);
		CHECK(c.sh->page() == Shell::Pieces && c.sh->gallery().picture() == 0); c.pass(3); c.shot("9-whole");
		c.key(Key::B); CHECK(c.sh->page() == Shell::Meeting && c.gate().waiting() == 1);
	}
	{	// without a Starfolk of one's own, and in every look
		Console c("alone", assets, 0);
		c.waiting({ visitor(81, 3, 1), visitor(82, 3, 9) });
		c.open(); c.key(Key::A);
		CHECK(c.gate().view() == Gate::Visiting);
		while (c.gate().act() != Gate::Unwrap) { CHECK(c.gate().act() != Gate::Answer); c.key(Key::A); }
		c.pass(1.7);
		for (const char* look : { "-night", "-cozy", "-clear" }) { aurora::useLook(look); c.gate().stale(); c.shot(std::string("look") + look); }
		aurora::useLook("");
		while (c.gate().view() == Gate::Visiting) c.key(Key::A);
		c.pass(2); c.shot("alone-together");
	}
}

// What a picture of each part costs, beside one of the Plaza with six of them dancing, the most there was before.
// In time of the processor, all of its cores added up: what else runs on this computer hardly changes that
static double worked() { struct rusage u; getrusage(RUSAGE_SELF, &u); return (u.ru_utime.tv_sec + u.ru_stime.tv_sec) * 1000. + (u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1000.; }
static void cost(const std::string& assets)
{
	std::map<std::string, std::vector<double>> took;
	std::string now;
	const auto watch = [&](Console& c) { c.frame = [&] { const double a = worked(); c.draw(); if (!now.empty()) took[now].push_back(worked() - a); }; };
	{
		Console c("six", assets, 6);
		watch(c);
		c.toPlaza(); c.sh->key(Key::A); c.sh->key(Key::Y); c.pass(4); now = "(the Plaza)"; c.pass(4);
	}
	now = "";
	Console c("cost", assets);
	std::vector<std::string> who;
	for (int i = 0; i < 8; i++) who.push_back(visitor(90 + i, 2, i, i ? -1 : 3));
	watch(c);
	c.waiting(who);
	c.open(); c.pass(1);
	now = "waiting"; c.pass(2);
	c.sh->key(Key::A);
	static const char* const NAME[] = { "opening", "coming", "greeting", "answer", "dancing", "rare", "giving", "unwrap", "fitting", "cheer" };
	while (c.gate().view() == Gate::Visiting && c.gate().total() < 3) { now = NAME[c.gate().act()]; c.pass(.04); }
	now = "skipping"; c.key(Key::Y); while (c.gate().rushing()) c.pass(.04);
	now = "together"; c.pass(5);
	double plaza = 0;
	for (auto& t : took)
	{
		std::sort(t.second.begin(), t.second.end());
		const double mid = t.second[t.second.size() / 2];
		if (!plaza) plaza = mid;				// ("(" comes before every letter)
		printf("%-11s middle %5.1f ms (%.1f of the Plaza's), slowest twentieth %5.1f ms\n", t.first.c_str(), mid, mid / plaza, t.second[t.second.size() * 19 / 20]);
	}
}

static void film(const std::string& assets, int many, const std::string& look)
{
	aurora::useLook(look);
	Console c("film", assets);
	std::vector<std::string> who;
	for (int i = 0; i < many; i++) who.push_back(visitor(30 + i * 3, 0, (6 + i * 5) % 16, i == 1 ? 5 : -1));
	meet::Book b;
	for (int i = 0; i < 10 - many; i++) b.add(visitor(300 + i, 0, 0));
	c.put("/data/banana/aurora-visitors.txt", b.save());
	c.put("/data/banana/aurora-pieces.txt", "pieces 8421 1\n");
	c.waiting(who);
	c.open();
	std::vector<unsigned char> f;
	c.frame = [&] {
		c.draw();
		f.clear();
		half(top, f); half(bottom, f);
		fwrite(f.data(), 1, f.size(), stdout);
	};
	const double from = c.now;
	size_t told = c.clicks.size();
	const auto go = [&](double t) { for (; t > 0; t -= .04) { c.pass(.04); for (; told < c.clicks.size(); told++) fprintf(stderr, "%.2f %s\n", c.now - from, c.clicks[told].c_str()); } };
	go(2.4); c.key(Key::A);
	while (c.gate().view() == Gate::Visiting) go(.04);
	go(8);
}

int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	out = argv[2];
	const std::string assets = argv[1];
	if (argc > 4 && !strcmp(argv[3], "film")) { film(assets, atoi(argv[4]), argc > 5 ? argv[5] : ""); return fails != 0; }
	if (argc > 3 && !strcmp(argv[3], "cost")) { cost(assets); return fails != 0; }
	theBook();
	visits(assets);
	if (!fails) printf("the gate and its visitors: all right\n");
	return fails != 0;
}
