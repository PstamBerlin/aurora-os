// Lamp Lighters, the game with the visitors: that every night can be done whoever helps, and the whole game played with
// keys and with a finger: with nobody met yet, with one, with ten and with broken ones, switched off in the middle, on a
// card that takes nothing.
// lamps-test <theme assets> <out folder, ending in />     the checks, and pictures of the pages
// lamps-test <theme assets> <out folder> cost         how long a picture of each page takes
// lamps-test <theme assets> <out folder> film [look]  a game as raw pictures on stdout, as gate-test makes them
#include <sys/resource.h>
#include "plaza-console.h"

using menu::Lamps;

// the rules alone: crews of every kind, all nights
static void theRules()
{
	CHECK((lamps::falls(lamps::One, 2, 5) == std::vector<int>{ 2 }) && (lamps::falls(lamps::Next, 4, 5) == std::vector<int>{ 4 }) && (lamps::falls(lamps::Sides, 0, 5) == std::vector<int>{ 1 })
		&& (lamps::falls(lamps::Wide, 2, 5) == std::vector<int>{ 1, 2, 3 }));
	lamps::Chance dice(5);
	for (int round = 0; round < 60; round++)
	{
		std::vector<lamps::Helper> crew = { { lamps::Red, dice(4) }, { lamps::Yellow, dice(4) }, { lamps::Blue, dice(4) } };
		for (int more = dice(3); more > 0; more--) crew.push_back({ 1 << dice(3), dice(4) });
		std::shuffle(crew.begin(), crew.end(), std::mt19937((unsigned)round));
		for (int i = 0; i < lamps::NIGHTS; i++)
		{
			lamps::Night n = lamps::makeNight(i, crew);
			const lamps::Night again = lamps::makeNight(i, crew);
			CHECK(n.wish == again.wish && n.fog == again.fog && n.sparks == again.sparks);	// (a game that was saved finds the same night)
			CHECK(n.size() >= 4 && n.size() <= lamps::MOST && !n.fog[0] && !n.done());
			CHECK(std::set<int>(n.wish.begin(), n.wish.end()).size() >= 3 || i >= 2);	// (the first ones aren't all in one colour)
			for (const lamps::Throw& t : n.answer) CHECK(n.put(t.helper, t.lamp));
			CHECK(n.done() && n.stars() == 3 && !n.put(0, 0));
			n.thrown.pop_back(); CHECK(!n.done());
		}
	}
	// a mistake can always be taken back, and what is too much is not right
	lamps::Night n = lamps::makeNight(0, { { lamps::Red, 0 }, { lamps::Yellow, 0 }, { lamps::Blue, 0 } });
	while (n.left(0)) CHECK(n.put(0, 0));
	CHECK(!n.put(0, 0) && !n.put(3, 0) && !n.put(0, 99) && !n.put(-1, 0));
}

struct Game : Console
{
	using Console::Console;
	Lamps& game() { return sh->lampLighters(); }
	void guests(const std::vector<std::string>& who) { meet::Book b; for (const std::string& w : who) b.add(w); put("/data/banana/aurora-visitors.txt", b.save()); }
	void enter()
	{
		toPlaza();
		sh->key(Key::A); CHECK(sh->page() == Shell::Square); pass(.04);
		sh->key(Key::R); CHECK(sh->page() == Shell::Games); pass(.04); sh->key(Key::A); CHECK(sh->page() == Shell::Lighting); pass(.04);
	}
	void aim(int helper, int lamp)
	{
		for (int i = 0; i < 9 && game().chosenHelper() != helper; i++) key(Key::Down);
		for (int i = 0; i < 12 && game().chosenLamp() != lamp; i++) key(Key::Right);
		CHECK(game().chosenHelper() == helper && game().chosenLamp() == lamp);
	}
	void solve(double pause = .5)	// as it was made; what was thrown until now is taken back
	{
		if (!game().night().thrown.empty()) key(Key::X);
		const std::vector<lamps::Throw> way = game().night().answer;
		for (const lamps::Throw& t : way) { aim(t.helper, t.lamp); key(Key::A); pass(pause); }
		CHECK(game().night().done());
	}
	void off(const std::string& assets) { sh.reset(new Shell(*sys, assets, { root + "/data/roms/nds" })); sh->reload(); }
	std::string file() { return read("/data/banana/aurora-lamps.txt"); }
};

static bool allColors(const Lamps& g) { int c = 0; for (const auto& m : g.crew()) c |= m.gives.light; return c == 7; }

static void games(const std::string& assets)
{
	const auto exists = [&](const char* click) { return access((assets + "/music/clicks/" + click + ".wav").c_str(), R_OK) == 0; };
	for (const char* c : { "lamps-throw", "lamps-on", "lamps-right", "lamps-back", "lamps-win", "lamps-cheer", "bump" }) CHECK(exists(c));
	{	// nobody met yet: Starlight's own folk help
		Game c("none", assets);
		c.enter();
		CHECK(c.game().view() == Lamps::Map && c.game().chosenNight() == 0 && Lamps::saved(*c.sys) == "Night 1");
		c.shot("1-map-new");
		c.key(Key::X); CHECK(c.game().view() == Lamps::Map && !c.game().notice().empty());	// (nobody to choose)
		c.key(Key::Right); CHECK(c.game().chosenNight() == 1);
		c.key(Key::A); CHECK(c.game().view() == Lamps::Map && !c.game().notice().empty() && c.heard("bump"));	// (not open yet)
		c.key(Key::Left); c.key(Key::A);
		CHECK(c.game().view() == Lamps::Playing && c.game().crew().size() == 3 && allColors(c.game()));
		c.pass(1); c.shot("2-first");
		c.key(Key::Y); CHECK(!c.game().notice().empty());	// (nothing to take back)
		c.aim(0, 1); c.key(Key::A); c.pass(.2); c.shot("3-flying"); c.pass(.5);
		CHECK(c.game().night().thrown.size() == 1 && c.heard("lamps-throw") && (c.heard("lamps-on") || c.heard("lamps-right")));
		c.key(Key::Y); CHECK(c.game().night().thrown.empty() && c.heard("lamps-back") && c.game().chosenHelper() == 0 && c.game().chosenLamp() == 1);
		c.solve();
		CHECK(c.game().starsOf(0) == 3 && c.file().compare(0, 9, "stars 3 0") == 0 && c.file().find("night") == std::string::npos);	// (counted at once)
		c.pass(2); CHECK(c.game().view() == Lamps::Won && c.heard("lamps-win")); c.pass(2); c.shot("4-won");
		c.key(Key::A); CHECK(c.game().view() == Lamps::Playing && c.game().night().number == 1);
		// too much light in the wrong place, until nothing is left: nothing is lost, and one star less for each two
		for (int i = 0; i < 20 && !c.game().night().done(); i++) { if (c.game().night().left(c.game().chosenHelper()) < 1) break; c.key(Key::A); }
		CHECK(c.game().view() == Lamps::Playing);
		c.key(Key::X); CHECK(c.game().night().thrown.empty());
		c.key(Key::B); CHECK(c.game().view() == Lamps::Map); c.key(Key::B); CHECK(c.sh->page() == Shell::Games); c.key(Key::B); CHECK(c.sh->page() == Shell::Square);
	}
	{	// one visitor: in the crew, first, with the colour of their shirt
		Game c("one", assets);
		c.guests({ visitor(5, 0, 1) });
		c.enter(); c.key(Key::A);
		CHECK(c.game().crew().size() == 3 && !c.game().crew()[0].body.empty() && c.game().crew()[1].body.empty() && allColors(c.game()));
		CHECK(c.game().crew()[0].gives.light == Lamps::lightOf(c.game().crew()[0].who));
		c.solve(.1); CHECK(c.game().starsOf(0) == 3);	// (faster than the lights fly)
		c.pass(.2); c.key(Key::A); c.pass(.1); CHECK(c.game().view() == Lamps::Won);	// (A: no waiting for the end)
	}
	{	// ten, who comes along is chosen; switched off in the middle and gone on with; all 24 nights
		Game c("ten", assets);
		std::vector<std::string> who;
		for (int i = 0; i < 13; i++) who.push_back(visitor(20 + i, 2, i));
		c.guests(who);
		c.enter();
		c.key(Key::X); CHECK(c.game().view() == Lamps::Choosing); c.shot("5-helpers");
		c.key(Key::Down); c.key(Key::A); c.key(Key::Right); c.key(Key::A); c.key(Key::Right); c.key(Key::A);
		CHECK(c.file().find("with ") != std::string::npos);
		c.key(Key::Right); c.key(Key::A); CHECK(!c.game().notice().empty());	// (a fourth)
		c.key(Key::Left); c.key(Key::A); c.key(Key::A); c.shot("6-chosen");
		for (int i = 0; i < 5; i++) c.key(Key::Down);
		c.pass(.1); c.shot("7-more-helpers");
		c.key(Key::B); c.key(Key::A);
		CHECK(c.game().crew().size() >= 3 && c.game().crew().size() <= 5 && c.game().crew()[0].who.shirt == buddies::Buddy(c.game().crew()[0].who).shirt && allColors(c.game()));
		const std::string first = c.game().crew()[0].body;
		CHECK(!first.empty() && !first.compare(0, 20, who[7], 0, 20));		// (the newest is first on the page: the sixth card is the eighth who came)
		c.aim(1, 2); c.key(Key::A); c.pass(1);
		const std::vector<int> wish = c.game().night().wish, on = c.game().night().now();
		c.off(assets);
		c.enter();
		CHECK(c.game().view() == Lamps::Playing && c.game().night().wish == wish && c.game().night().now() == on && c.game().night().thrown.size() == 1 && c.game().crew()[0].body == first);
		CHECK(Lamps::saved(*c.sys) == "Night 1");
		for (int i = 0; i < lamps::NIGHTS; i++)
		{
			CHECK(c.game().view() == Lamps::Playing && c.game().night().number == i);
			if (i == 2 || i == 5 || i == 10 || i == 14 || i == 16 || i == 23)
			{
				c.pass(.6); c.shot("night-" + std::to_string(i + 1));
				const std::vector<lamps::Throw> way = c.game().night().answer;
				for (size_t t = 0; t < way.size() / 2 + 1; t++) { c.aim(way[t].helper, way[t].lamp); c.key(Key::A); c.pass(.5); }
				c.pass(1); c.shot("night-" + std::to_string(i + 1) + "-half");
			}
			c.solve(.04); c.pass(1.7);
			CHECK(c.game().view() == Lamps::Won && c.game().starsOf(i) == 3);
			if (i == 7) { CHECK(c.heard("lamps-cheer")); c.pass(1.2); c.shot("8-part"); }
			if (i == 23) { c.pass(2); c.shot("9-all"); }
			c.key(Key::A);
		}
		CHECK(c.game().view() == Lamps::Map && c.game().nextNight() == 24 && Lamps::saved(*c.sys) == "All lit"); c.shot("9-map-full");
		// once more, and worse: the stars stay
		c.key(Key::A); CHECK(c.game().view() == Lamps::Playing && c.game().starsOf(23) == 3);
	}
	{	// files that are broken: begun again, never a crash, and stars that can't be are none
		const std::string good = [&] { Game c("broken", assets); c.guests({ visitor(3, 0, 0) }); c.enter(); c.key(Key::A); c.key(Key::A); c.pass(1); return c.file(); }();
		CHECK(good.find("night 0\nc ") != std::string::npos && good.find("\nt 0 0\n") != std::string::npos);
		const std::string ff(80, 'f');
		for (const std::string& bad : { std::string(), std::string("\0\xff\n\n", 4), std::string("stars 9 -1 3 3\n"), std::string("stars 0 3 3\nnight 2\n"), good.substr(0, good.size() / 2),
			"stars 1\nnight 1\nc " + ff + "\nc own 0\nc own 1\nc own 2\n", std::string("stars 1\nnight 0\nc own 7\n"), std::string("night 0\nc own 0\nc own 1\nc own 2\nt 0 99\n"),
			std::string("night 0\nc own 0\nc own 1\nc own 2\nt 9 0\n"), std::string("night 99\nc own 0\nc own 1\nc own 2\n"), "with " + ff + "\nwith 12\nstars 2 2\n", good + good + good, std::string(100000, 't') })
		{
			Game c("broken", assets);
			c.guests({ visitor(3, 0, 0), std::string(meet::BODY, '\xff') });
			c.put("/data/banana/aurora-lamps.txt", bad);
			c.enter();
			for (int i = 0; i < lamps::NIGHTS; i++) CHECK(c.game().starsOf(i) >= 0 && c.game().starsOf(i) <= 3);
			if (c.game().view() == Lamps::Map) c.key(Key::A);
			CHECK(c.game().view() == Lamps::Playing);
			c.solve(.04); c.pass(2); CHECK(c.game().view() == Lamps::Won);
		}
		Game c("same", assets); c.guests({ visitor(3, 0, 0) }); c.put("/data/banana/aurora-lamps.txt", good); c.enter(); CHECK(c.game().view() == Lamps::Playing && c.file() == good);
	}
	{	// a card that takes nothing: it says so, and one can go on playing
		Game c("full", assets);
		c.enter();
		c.put("/data/banana/aurora-lamps.txt.new/x", "");	// (a folder where the file would be written)
		c.key(Key::A); CHECK(c.game().view() == Lamps::Playing && !c.game().notice().empty());
		c.solve(.04); c.pass(2); CHECK(c.game().view() == Lamps::Won && c.file().empty());
	}
	{	// with a finger, without a Starfolk of one's own, in every look
		Game c("finger", assets, 0);
		c.guests({ visitor(81, 3, 1), visitor(82, 3, 9) });
		c.enter();
		const auto tap = [&](float x, float y) { c.sh->touchDown(x, y, c.now); c.sh->touchUp(x, y, c.now); c.pass(.04, menu::Touch::Finger); };
		tap(68, 90); CHECK(c.game().view() == Lamps::Playing);
		tap(600, 300); CHECK(c.game().chosenHelper() == (int)c.game().crew().size() - 1);
		tap(600, 120); CHECK(c.game().chosenLamp() == c.game().night().size() - 1 && c.game().night().thrown.empty());
		tap(600, 120); CHECK(c.game().night().thrown.size() == 1);
		tap(240, 430); CHECK(c.game().night().thrown.empty());
		tap(80, 430); CHECK(c.game().night().thrown.size() == 1);
		tap(400, 430); CHECK(c.game().night().thrown.empty());
		for (const char* look : { "-night", "-cozy", "-clear" })
		{
			aurora::useLook(look); c.game().stale(); c.shot(std::string("look") + look);
		}
		aurora::useLook("");
		tap(550, 430); CHECK(c.game().view() == Lamps::Map);
		tap(320, 430); CHECK(c.game().view() == Lamps::Choosing); tap(200, 100); CHECK(c.file().find("with ") != std::string::npos);
		tap(320, 430); CHECK(c.file().find("with ") == std::string::npos); tap(550, 430); CHECK(c.game().view() == Lamps::Map);
		tap(550, 430); CHECK(c.sh->page() == Shell::Games); tap(550, 430); CHECK(c.sh->page() == Shell::Square);
		c.pass(.2); c.shot("plaza");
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
	c.guests({ visitor(27, 0, 0), visitor(39, 0, 1), visitor(51, 0, 2) });	// (all with the same shirt: five helpers)
	c.put("/data/banana/aurora-lamps.txt", "stars 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 0\n");
	watch(c);
	c.enter(); c.pass(1); now = "the nights"; c.pass(2); now = ""; c.key(Key::A); c.pass(1);
	now = "playing"; c.pass(3); now = "keys pressed"; c.solve(.3);
	now = ""; c.pass(2); now = "the end"; c.pass(5);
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
	c.guests({ visitor(30, 0, 0), visitor(45, 0, 1), visitor(36, 0, 2) });
	c.put("/data/banana/aurora-lamps.txt", "stars 3 3 2 3 3 1\n");
	c.enter(); c.pass(1);
	std::vector<unsigned char> f;
	c.frame = [&] { c.draw(); f.clear(); half(top, f); half(bottom, f); fwrite(f.data(), 1, f.size(), stdout); };
	const double from = c.now;
	size_t told = c.clicks.size();
	const auto go = [&](double t) { for (; t > 0; t -= .04) { c.pass(.04); for (; told < c.clicks.size(); told++) fprintf(stderr, "%.2f %s\n", c.now - from, c.clicks[told].c_str()); } };
	const auto play = [&](double think) {
		const std::vector<lamps::Throw> way = c.game().night().answer;
		for (const lamps::Throw& t : way)
		{
			while (c.game().chosenHelper() != t.helper) { c.key(Key::Down); go(.22); }
			while (c.game().chosenLamp() != t.lamp) { c.key(c.game().chosenLamp() < t.lamp ? Key::Right : Key::Left); go(.14); }
			go(think); c.key(Key::A); go(.7);
		}
	};
	go(2); c.key(Key::A); go(1.5); play(.4); go(7);
	c.key(Key::A); go(1.2); play(.15); go(9);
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
	if (!fails) printf("Lamp Lighters: all right\n");
	return fails != 0;
}
