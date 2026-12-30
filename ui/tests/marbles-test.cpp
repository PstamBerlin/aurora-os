// The Marble Race, the third game with the visitors: that every track can be won whoever comes, and the whole game played with
// keys and with a finger: with nobody met yet, with one, with ten and with broken ones, stopped in the middle, on a card that
// takes nothing.
// marbles-test <theme assets> <out folder, ending in />     the checks, and pictures of the pages
// marbles-test <theme assets> <out folder> cost         how long a picture of each page takes
// marbles-test <theme assets> <out folder> film [look]  a game as raw pictures on stdout, as gate-test makes them
#include <cmath>
#include <sys/resource.h>
#include "plaza-console.h"

using menu::Marbles;

// the rules alone: others of every kind, all races
static void theRules()
{
	for (int k = 0; k < race::KINDS; k++) { int n = 0; for (int p = 0; p < race::PIECES; p++) n += race::loves(k, p); CHECK(n == 2); }
	race::Chance dice(5);
	const auto theirs = [&](int n, int only) { std::vector<int> r; for (int k = 0; k < race::rivalsIn(n); k++) r.push_back(only >= 0 ? only : dice(race::KINDS)); return r; };
	double early = 0, late = 0;
	for (int round = 0; round < 40; round++) for (int i = 0; i < race::RACES; i++)
	{
		const std::vector<int> r = theirs(i, round < 4 ? round : -1);
		race::Race a = race::makeRace(i, r);
		const race::Race again = race::makeRace(i, r);
		CHECK(a.fixed == again.fixed && a.box == again.box && a.answer == again.answer && a.mine == again.mine && a.grid == again.grid);
		CHECK((int)a.fixed.size() == race::partsIn(i) && (int)a.gaps().size() == race::gapsIn(i) && a.put.size() == a.gaps().size() && !a.ready() && a.grid.size() == r.size() + 1);
		CHECK(a.box.size() > a.gaps().size());				// (there is something to choose)
		CHECK(a.lead(a.answer) > .17);					// (it can be won, and seen)
		for (int k = 0; k < 40 && a.help() >= 0; k++) {}
		CHECK(a.put == a.answer && a.ready() && a.help() < 0);
		for (int p = 0; p < race::PIECES; p++) CHECK(a.left(p) >= 0);
		if (i < 3) early += a.wins;
		if (i > 20) late += a.wins;
		// what is tried out quickly is what is seen later; nobody rolls back up the track but for a slip, or stands still
		for (int k = 0; k < race::KINDS; k++)
		{
			const race::Run run = race::roll(a.track(), k, .3);
			CHECK(std::fabs(run.end - race::arrival(a.track(), k, .3)) < 1e-6 && run.end > 3 && run.end < 60);
			double far = 0;
			for (double t = 0; t < run.end; t += .1) { const double f = run.far(t); const race::Stretch* s = run.on(t); CHECK(f >= far - (s->slip || a.track()[(size_t)s->at] == race::Loop ? .5 : 1e-6) && f <= (double)a.fixed.size()); far = f; }
			CHECK(run.far(run.end + 1) == (double)a.fixed.size());
			CHECK(race::roll(a.track(), k, .3, { .8, 2. }).end < run.end + 1e-6);	// (a push never makes it slower)
		}
	}
	CHECK(early > 5 * late);							// (it gets harder)
	race::Race a = race::makeRace(8, { 0, 1, 2, 3 });
	const int p = a.box[0];
	while (a.left(p)) { int g = 0; while (a.put[(size_t)g] != race::Empty) g++; CHECK(a.set(g, p)); }
	int g = 0; while (g < (int)a.put.size() && a.put[(size_t)g] != race::Empty) g++;
	CHECK(!a.set(g, p) && !a.set(-1, p) && !a.set(99, p) && !a.set(0, 99) && a.set(0, race::Empty));
}

struct Game : Console
{
	using Console::Console;
	Marbles& game() { return sh->marbleRace(); }
	const race::Race& track() { return game().track(); }
	void guests(const std::vector<std::string>& who) { meet::Book b; for (const std::string& w : who) b.add(w); put("/data/banana/aurora-visitors.txt", b.save()); }
	void enter()
	{
		toPlaza();
		sh->key(Key::A); CHECK(sh->page() == Shell::Square); pass(.04);
		sh->key(Key::R); CHECK(sh->page() == Shell::Games); pass(.04);
		sh->key(Key::Right); sh->key(Key::Right); pass(.04); sh->key(Key::A); CHECK(sh->page() == Shell::Rolling); pass(.04);
	}
	void fill(const std::vector<int>& how, double pause = .04)	// with the keys, as a player does
	{
		for (size_t i = 0; i < how.size(); i++) if (track().put[i] != race::Empty && track().put[i] != how[i]) { while (game().gap() != (int)i) key(Key::Right); key(Key::Y); }
		for (size_t i = 0; i < how.size(); i++)
		{
			while (game().gap() != (int)i) { key(Key::Right); pass(pause); }
			for (int n = 0; n < 12 && track().put[i] != how[i]; n++) { key(Key::R); pass(pause); }
			CHECK(track().put[i] == how[i]);
			pass(pause * 2);
		}
	}
	void roll(double at = 0) { key(Key::A); CHECK(game().view() == Marbles::Racing); for (int i = 0; i < 3000 && game().view() == Marbles::Racing && (at <= 0 || game().time() < at); i++) pass(.04); if (at <= 0) CHECK(game().view() == Marbles::Over); }
	void roll_on() { for (int i = 0; i < 3000 && game().view() == Marbles::Racing; i++) pass(.04); }
	void off(const std::string& assets) { sh.reset(new Shell(*sys, assets, { root + "/data/roms/nds" })); sh->reload(); }
	std::string file() { return read("/data/banana/aurora-marbles.txt"); }
	int visitors() { int n = 0; for (const auto& m : game().crew()) n += !m.body.empty(); return n; }
};

static void games(const std::string& assets)
{
	for (const char* c : { "put", "out", "start", "ready", "go", "push", "whoosh", "slip", "flag", "win", "cheer", "end" }) CHECK(access((assets + "/music/clicks/marble-" + c + ".wav").c_str(), R_OK) == 0);
	{	// nobody met yet: Starlight's own folk and the animals race
		Game c("none", assets);
		c.toPlaza(); c.sh->key(Key::A); c.pass(.04); c.sh->key(Key::R); c.key(Key::Right); c.key(Key::Right); c.pass(.2); c.shot("0-games");
		c.key(Key::A); CHECK(c.sh->page() == Shell::Rolling && c.game().view() == Marbles::Tracks && c.game().chosen() == 0 && Marbles::saved(*c.sys) == "Race 1");
		c.shot("1-tracks-new");
		c.key(Key::Right); c.key(Key::A); CHECK(c.game().view() == Marbles::Tracks && !c.game().notice().empty() && c.heard("bump"));	// (not open yet)
		c.key(Key::Left); c.key(Key::A); CHECK(c.game().view() == Marbles::Building && c.game().crew().size() == 2 && !c.visitors() && c.heard("marble-start"));
		c.pass(.5); c.shot("2-build");
		c.key(Key::A); CHECK(c.game().view() == Marbles::Building && !c.game().notice().empty());	// (a gap is left)
		c.fill(c.track().answer); CHECK(c.heard("marble-put") && c.file().find("race 0 0") != std::string::npos);
		c.key(Key::Y); CHECK(!c.track().ready() && c.heard("marble-out")); c.fill(c.track().answer);
		c.key(Key::A); CHECK(c.game().view() == Marbles::Racing && c.game().time() < 0); c.key(Key::A); CHECK(c.game().pushesLeft() == 2);	// (not before they are off)
		c.pass(1.5); c.shot("3-lamps");
		c.pass(2.6); c.shot("4-race");
		c.key(Key::B); CHECK(c.game().view() == Marbles::Building && c.track().ready() && c.game().starsOf(0) == 0);	// (stopped: the track stays)
		c.roll(); CHECK(c.game().starsOf(0) == 3 && c.game().place() == 1 && c.file().compare(0, 8, "stars 3 ") == 0 && c.heard("marble-ready") && c.heard("marble-go") && c.heard("marble-flag") && c.heard("marble-win"));
		c.pass(1.8); c.shot("5-won");
		c.key(Key::X); CHECK(c.game().view() == Marbles::Building && c.track().number == 0 && c.track().ready());
		c.key(Key::B); CHECK(c.game().view() == Marbles::Tracks); c.key(Key::Right); c.key(Key::A); CHECK(c.track().number == 1 && c.game().view() == Marbles::Building);
		// with help: it is won, for two stars
		c.key(Key::X); c.key(Key::Y); c.fill(c.track().answer); c.roll(1); c.key(Key::B);	// (all taken out again: begun anew)
		c.fill({ race::Empty, race::Empty });
		while (!c.track().ready() || c.track().put != c.track().answer) c.key(Key::X);
		c.roll(); CHECK(c.game().place() == 1 && c.game().starsOf(1) == 2 && c.game().nextRace() == 2);
		c.key(Key::B); CHECK(c.game().view() == Marbles::Tracks && c.game().chosen() == 2); c.key(Key::B); CHECK(c.sh->page() == Shell::Games); c.key(Key::B); CHECK(c.sh->page() == Shell::Square);
	}
	{	// one visitor races along
		Game c("one", assets);
		c.guests({ visitor(5, 0, 1) });
		c.enter(); c.key(Key::A);
		CHECK(c.visitors() == 1 && !c.game().crew()[0].body.empty());
		// two pushes, no more; they make it faster
		c.fill(c.track().answer); c.roll(1); const double t = race::roll(c.track().track(), c.track().mine, c.track().startOf(-1)).end;
		c.key(Key::A); CHECK(c.game().pushesLeft() == 1 && c.heard("marble-push")); c.key(Key::A); CHECK(c.game().pushesLeft() == 1); c.pass(.4); c.shot("6-push"); c.key(Key::Y); CHECK(c.game().pushesLeft() == 0);
		c.key(Key::A); CHECK(!c.game().notice().empty());
		for (int i = 0; i < 2000 && c.game().starsOf(0) == 0; i++) c.pass(.04);
		CHECK(c.game().time() < t - .1);
	}
	{	// ten take turns; stopped in the middle; all 24 races
		Game c("ten", assets);
		std::vector<std::string> who;
		for (int i = 0; i < 10; i++) who.push_back(visitor(20 + i, 2, i));
		c.guests(who);
		c.enter(); c.key(Key::A);
		std::set<std::string> met;
		for (int i = 0; i < race::RACES; i++)
		{
			CHECK(c.game().view() == Marbles::Building && c.track().number == i && c.visitors() == race::rivalsIn(i));
			for (const auto& m : c.game().crew()) met.insert(m.body);
			const std::vector<int> way = c.track().answer;
			if (i == 3 || i == 7 || i == 8 || i == 13 || i == 16 || i == 23)
			{
				std::vector<int> some = way; for (size_t k = some.size() / 2; k < some.size(); k++) some[k] = race::Empty;
				c.fill(some); c.pass(.5); c.shot("race-" + std::to_string(i + 1));
				const std::string kept = c.file(), first = c.game().crew()[0].body;
				c.off(assets); c.enter();
				CHECK(c.game().view() == Marbles::Building && c.track().number == i && c.track().put == some && c.game().crew()[0].body == first && c.file() == kept);
				c.fill(way); c.roll(4.5); c.shot("race-" + std::to_string(i + 1) + "-rolling");
				c.key(Key::B);
			}
			c.fill(way); c.roll();
			CHECK(c.game().place() == 1 && c.game().starsOf(i) == 3);
			if (i == 7) { CHECK(c.heard("marble-cheer")); c.pass(1.4); c.shot("8-part"); }
			if (i == 23) { c.pass(2); c.shot("9-all"); }
			if (i < 23) c.key(Key::A);
		}
		CHECK(met.size() == 10);
		c.key(Key::B); CHECK(c.game().view() == Marbles::Tracks && c.game().nextRace() == 24 && Marbles::saved(*c.sys) == "All tracks open"); c.shot("9-tracks-full");
	}
	{	// last: one star, and the next track stays shut; the worst track there is
		Game c("last", assets);
		c.guests({ visitor(3, 0, 0), visitor(4, 0, 0) });
		c.put("/data/banana/aurora-marbles.txt", "stars 3 3 3 3 3 3 3 3 3 3 3 3\n");
		c.enter(); c.key(Key::A); CHECK(c.track().number == 12);
		std::vector<int> in = c.track().box, worst;
		double lead = 1e9;
		for (int i = 0; i < 300; i++) { std::shuffle(in.begin(), in.end(), std::mt19937((unsigned)i)); std::vector<int> t(in.begin(), in.begin() + (long)c.track().put.size()); if (const double l = c.track().lead(t); l < lead) { lead = l; worst = t; } }
		c.fill(worst); c.roll(); c.pass(1.5); c.shot("7-lost");
		CHECK(lead < 0 && c.game().place() > 1 && c.game().starsOf(12) == (c.game().place() == 2 ? 2 : 1) && c.heard("marble-end") && c.game().openRace(13) == (c.game().place() == 2));
	}
	{	// files that are broken: begun again, never a crash
		const std::string good = [&] { Game c("broken", assets); c.guests({ visitor(3, 0, 0) }); c.enter(); c.key(Key::A); c.fill(c.track().answer); return c.file(); }();
		CHECK(good.compare(0, 6, "stars ") == 0 && good.find("\nrace 0 0\nm ") != std::string::npos && good.find("\np ") != std::string::npos);
		const std::string ff(80, 'f');
		for (const std::string& bad : { std::string(), std::string("\0\xff\n\n", 4), std::string("stars 9 -1 77\n"), std::string("stars\nrace 99 0\nm own 0\nm own 1\np 1\n"), good.substr(0, good.size() / 2), "race 0 0\nm " + ff + "\nm own 1\np 0\n",
			std::string("race 0 -5\nm own 0\nm animal 77\np 0\n"), std::string("race 0 0\nm own 0\nm own 1\np 99 -7 3 3 3 3 3 3 3 3 3 3 3 3 3\n"), std::string("race 7 0\nm own 0\nm own 1\nm own 2\nm own 0\np 1 1 1 1 1\n"),
			good + good + good, std::string("race 0 0\n") + [] { std::string s; for (int i = 0; i < 40; i++) s += "m own 1\n"; return s; }(), std::string(100000, 's') })
		{
			Game c("broken", assets);
			c.guests({ visitor(3, 0, 0), std::string(meet::BODY, '\xff') });
			c.put("/data/banana/aurora-marbles.txt", bad);
			c.enter(); c.draw();
			for (int i = 0; i < race::RACES; i++) CHECK(c.game().starsOf(i) >= 0 && c.game().starsOf(i) <= 3);
			if (c.game().view() == Marbles::Tracks) c.key(Key::A);
			CHECK(c.game().view() == Marbles::Building);
			c.draw(); c.fill(c.track().answer); c.roll(); c.draw(); CHECK(c.game().place() == 1);
		}
	}
	{	// a card that takes nothing: it says so, and one can go on playing
		Game c("full", assets);
		c.enter();
		c.put("/data/banana/aurora-marbles.txt.new/x", "");	// (a folder where the file would be written)
		c.key(Key::A); CHECK(c.game().view() == Marbles::Building && !c.game().notice().empty());
		c.fill(c.track().answer); c.roll(); CHECK(c.game().place() == 1 && c.file().empty());
	}
	{	// with a finger, without a Starfolk of one's own, in every look
		Game c("finger", assets, 0);
		c.guests({ visitor(81, 3, 1), visitor(82, 3, 9) });
		c.put("/data/banana/aurora-marbles.txt", "stars 3 3 3\n");
		c.enter();
		const auto tap = [&](float x, float y) { c.sh->touchDown(x, y, c.now); c.sh->touchUp(x, y, c.now); c.pass(.04, menu::Touch::Finger); };
		tap(60, 100); CHECK(c.game().chosen() == 0 && c.game().view() == Marbles::Tracks); tap(60 + 74 * 3, 100); CHECK(c.game().chosen() == 3); tap(100, 430); CHECK(c.game().view() == Marbles::Building);
		const std::vector<int> way = c.track().answer, gaps = c.track().gaps();
		for (size_t i = 0; i < way.size(); i++)
		{
			tap(16 + (gaps[i] + .5f) * 608 / (float)c.track().fixed.size(), 70); CHECK(c.game().gap() == (int)i);
			tap(24 + (way[i] % 4 + .5f) * 94, 192 + (way[i] / 4 + .5f) * 92); CHECK(c.track().put[i] == way[i]);
		}
		for (const char* look : { "-night", "-cozy", "-clear" }) { aurora::useLook(look); c.game().stale(); c.shot(std::string("look") + look); }
		aurora::useLook("");
		tap(16 + (gaps.back() + .5f) * 608 / (float)c.track().fixed.size(), 70);
		if (c.track().ready()) tap(16 + (gaps.back() + .5f) * 608 / (float)c.track().fixed.size(), 70);
		CHECK(!c.track().ready()); tap(24 + (way.back() % 4 + .5f) * 94, 192 + (way.back() / 4 + .5f) * 92); CHECK(c.track().ready());
		tap(74, 430); CHECK(c.game().view() == Marbles::Racing); c.pass(3); tap(200, 430); CHECK(c.game().pushesLeft() == 1); c.pass(.5); tap(300, 200); CHECK(c.game().pushesLeft() == 0); c.pass(1); c.shot("finger-race");
		for (int i = 0; i < 2000 && c.game().view() == Marbles::Racing; i++) c.pass(.04);
		CHECK(c.game().view() == Marbles::Over); c.pass(1.5); c.shot("finger-over");
		tap(550, 430); CHECK(c.game().view() == Marbles::Tracks); tap(550, 430); CHECK(c.sh->page() == Shell::Games);
	}
}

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
	Game c("cost", assets);
	std::vector<std::string> who;
	for (int i = 0; i < 10; i++) who.push_back(visitor(20 + i, 2, i));
	c.guests(who); watch(c);
	c.put("/data/banana/aurora-marbles.txt", "stars 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3\n");
	c.enter(); c.pass(1); now = "the tracks"; c.pass(2); now = ""; c.key(Key::A); c.pass(1); now = "building"; c.pass(2); now = "keys pressed"; c.fill(c.track().answer);
	now = "a race"; c.roll(9); now = ""; c.roll_on(); c.pass(2); now = "the end"; c.pass(4);
	double plaza = 0;
	for (auto& t : took)
	{
		std::sort(t.second.begin(), t.second.end());
		const double mid = t.second[t.second.size() / 2];
		if (!plaza) plaza = mid;				// ("(" comes before every letter)
		printf("%-13s middle %5.1f ms (%.1f of the Plaza's), slowest twentieth %5.1f ms\n", t.first.c_str(), mid, mid / plaza, t.second[t.second.size() * 19 / 20]);
	}
}

static void film(const std::string& assets, const std::string& look)
{
	aurora::useLook(look);
	Game c("film", assets);
	std::vector<std::string> who;
	for (int i = 0; i < 7; i++) who.push_back(visitor(30 + i * 5, 0, i));
	c.guests(who);
	c.put("/data/banana/aurora-marbles.txt", "stars 3 3 2 3 3 3 2\n");
	c.enter(); c.pass(1); c.clicks.clear();
	std::vector<unsigned char> f;
	const double from = c.now;
	size_t told = 0;
	c.frame = [&] { c.draw(); f.clear(); half(top, f); half(bottom, f); fwrite(f.data(), 1, f.size(), stdout); for (; told < c.clicks.size(); told++) fprintf(stderr, "%.2f %s\n", c.now - from, c.clicks[told].c_str()); };
	c.pass(1.2); c.key(Key::A); c.pass(1.5); c.fill(c.track().answer, .14); c.pass(.6);
	c.roll(4); c.key(Key::A); c.roll_on(); c.pass(6);
	c.key(Key::A); c.pass(1.2); c.fill(c.track().answer, .1); c.pass(.4); c.roll(6); c.key(Key::A); c.pass(1.5); c.key(Key::A); c.roll_on(); c.pass(6);
}

int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	out = argv[2];
	const std::string assets = argv[1];
	if (argc > 3 && !strcmp(argv[3], "film")) { film(assets, argc > 4 ? argv[4] : ""); return fails != 0; }
	if (argc > 3 && !strcmp(argv[3], "cost")) { cost(assets); return fails != 0; }
	theRules();
	games(assets);
	if (!fails) printf("The Marble Race: all right\n");
	return fails != 0;
}
