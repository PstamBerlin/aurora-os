// The Wooden Knights, the fourth game with the visitors: that every giant can be cheered up, by somebody who presses well
// always and by somebody who often doesn't sometimes, and the whole game played with keys and with a finger: with nobody
// met yet, with one, with ten and with broken ones, switched off in the middle, on a card that takes nothing.
// knights-test <theme assets> <out folder, ending in />     the checks, and pictures of the pages
// knights-test <theme assets> <out folder> cost         how long a picture of each page takes
// knights-test <theme assets> <out folder> film [look]  a fight as raw pictures on stdout, as gate-test makes them
#include <cmath>
#include <sys/resource.h>
#include "plaza-console.h"

using menu::Knights;

// somebody plays by the rules alone; good, perfect: how often they press so well
static knight::Fight fought(int n, double good, double perfect, bool clever, std::mt19937& dice)
{
	knight::Fight f = knight::begin(n);
	const auto q = [&] { const double u = dice() / 4294967296.; return u < perfect ? knight::Perfect : u < good ? knight::Good : knight::Miss; };
	while (f.turn < 300)
	{
		int who = knight::best(f);
		if (!clever) do who = (int)(dice() % 5); while (!f.can(who));
		const int before = f.mood, d = f.strike(who, q());
		CHECK(d >= 0 && f.mood == before - d && f.mood >= 0);
		if (f.won()) break;
		for (size_t i = 0; i < f.rings().size() && !f.lost(); i++) f.guard(q());
		if (f.lost()) break;
		f.snack();
		CHECK(f.mood > 0 && f.mood <= knight::moodOf(n) && f.hearts > 0 && f.cheer >= 0 && f.cheer <= knight::CHEER);
		f.next();
	}
	return f;
}

static void theRules()
{
	std::mt19937 dice(11);
	std::set<int> seen;
	double early = 0, late = 0;
	for (int n = 0; n < knight::GIANTS; n++)
	{
		const menu::Giant g = menu::giantOf(n);
		CHECK(!g.name.empty() && g.eyes >= 1 && g.eyes <= 3 && g.crown == (n % 8 == 7));
		for (int t = 0; t < 40; t++)
		{
			const knight::Turn a = knight::turnOf(n, t), b = knight::turnOf(n, t);
			CHECK(a.guard == b.guard && a.itch == b.itch && a.attack == b.attack);	// (no luck)
			CHECK(a.guard >= -1 && a.guard < 3 && a.itch >= -1 && a.itch < 3 && (a.itch < 0 || a.itch != a.guard) && a.attack >= 0 && a.attack < knight::ATTACKS);
			seen.insert(a.attack);
			knight::Fight f = knight::begin(n); f.turn = t;
			double last = 0;
			for (const knight::Ring& r : f.rings()) { CHECK(r.at - r.from - r.rest > .5 && r.at - last > .45); last = r.at; }	// (time to press for each)
			CHECK(f.can(knight::Strike) && f.power(knight::Strike, knight::Good) > 0);		// (there is always something one can do)
		}
		CHECK(knight::perfectFor(n) >= .055 && knight::goodFor(n) > knight::perfectFor(n) * 1.5);	// (a picture is .04 long)
		const knight::Fight all = fought(n, 1, 0, true, dice);
		CHECK(all.won() && all.stars() == 3 && all.turn < 12);
		int well = 0, badly = 0;
		for (int i = 0; i < 400; i++) { well += fought(n, .85, .3, true, dice).won(); badly += fought(n, .6, .15, false, dice).won(); }
		CHECK(well > 320 && badly > 4);
		if (n < 3) CHECK(badly > 380);
		if (n < 8) early += badly;
		if (n > 15) late += badly;
		if (n > 2) CHECK(fought(n, 0, 0, true, dice).lost());		// (who never presses doesn't win, but for the first ones)
	}
	CHECK(early > 1.5 * late && (int)seen.size() == knight::ATTACKS);
	// who went rests one turn; the shield; the cheer; the cake
	knight::Fight f = knight::begin(3);
	CHECK(f.now().attack == knight::Slam);
	f.strike(knight::Shield, knight::Good); CHECK(f.covered && !f.can(knight::Shield) && f.guard(knight::Miss) == 0);
	f.next(); CHECK(!f.covered && !f.can(knight::Shield)); f.strike(knight::Strike, knight::Good); CHECK(f.can(knight::Shield));
	f = knight::begin(3); f.strike(knight::Strike, knight::Good); CHECK(f.guard(knight::Miss) == 2 && f.hearts == 3);
	CHECK(!f.can(knight::Together) && f.strike(knight::Together, knight::Perfect) == 0); f.cheer = knight::CHEER; CHECK(f.can(knight::Together) && f.strike(knight::Together, knight::Good) == 12 && f.cheer == 0);
	f = knight::begin(5); CHECK(f.now().attack == knight::Snack); f.strike(knight::Shield, knight::Miss); const int m = f.mood; CHECK(f.snack() == std::min(4, knight::moodOf(5) - m)); f.dealt = 5; CHECK(f.snack() == 0);
}

struct Game : Console
{
	using Console::Console;
	Knights& game() { return sh->woodenKnights(); }
	const knight::Fight& fight() { return game().fight(); }
	void guests(const std::vector<std::string>& who) { meet::Book b; for (const std::string& w : who) b.add(w); put("/data/banana/aurora-visitors.txt", b.save()); }
	void enter()
	{
		toPlaza();
		sh->key(Key::A); CHECK(sh->page() == Shell::Square); pass(.04);
		sh->key(Key::R); CHECK(sh->page() == Shell::Games); pass(.04);
		sh->key(Key::Right); sh->key(Key::Right); sh->key(Key::Right); pass(.04); sh->key(Key::A); CHECK(sh->page() == Shell::Fighting); pass(.04);
	}
	// presses for the rings that are there, off seconds beside the right moment; 9: never
	void rings(double off, const char* picture = nullptr)
	{
		const auto view = game().view();
		CHECK(view == Knights::Striking || view == Knights::Dodging);
		for (int i = 0; i < 400 && game().view() == view; i++)
		{
			const std::vector<double> c = game().closing();
			if (!c.empty() && off < 5 && c[0] + off < .021) { key(Key::A); if (picture) { pass(.16); shot(picture); picture = nullptr; } }
			else pass(.04);
		}
		CHECK(game().view() != view);
	}
	void choose(int who) { for (int i = 0; i < 9 && game().who() != who; i++) key(Key::Right); CHECK(game().who() == who); }
	void turn(double hit = 0, double dodge = 0, int who = -1)
	{
		CHECK(game().view() == Knights::Choosing);
		choose(who < 0 ? knight::best(fight()) : who);
		key(Key::A); rings(hit);
		if (game().view() == Knights::Dodging) rings(dodge);
	}
	void win() { for (int i = 0; i < 60 && game().view() == Knights::Choosing; i++) turn(); CHECK(game().view() == Knights::Over && fight().won()); }
	void off(const std::string& assets) { sh.reset(new Shell(*sys, assets, { root + "/data/roms/nds" })); sh->reload(); }
	std::string file() { return read("/data/banana/aurora-knights.txt"); }
	int visitors() { int n = 0; for (const auto& m : game().crew()) n += !m.body.empty(); return n; }
};

static void small(const std::string& assets)
{
	for (const char* c : { "start", "go", "hit", "perfect", "clonk", "miss", "all", "wind", "yawn", "snack", "block", "ouch", "win", "cheer", "end" }) CHECK(access((assets + "/music/clicks/knight-" + c + ".wav").c_str(), R_OK) == 0);
	{	// nobody met yet: Starlight's own folk and the animals come along
		Game c("none", assets);
		c.toPlaza(); c.sh->key(Key::A); c.pass(.04); c.sh->key(Key::R); c.pass(.04); c.key(Key::Down); c.key(Key::Right); c.pass(.2); c.shot("0-games");
		c.key(Key::A); CHECK(c.sh->page() == Shell::Fighting && c.game().view() == Knights::Lineup && c.game().chosen() == 0 && Knights::saved(*c.sys) == "Giant 1");
		c.pass(.8); c.shot("1-giants-new");
		c.key(Key::Right); c.key(Key::A); CHECK(c.game().view() == Knights::Lineup && !c.game().notice().empty() && c.heard("bump"));	// (not open yet)
		c.key(Key::Left); c.key(Key::A); CHECK(c.game().view() == Knights::Choosing && c.game().crew().size() == 3 && !c.visitors() && c.heard("knight-start"));
		c.pass(.6); c.shot("2-choose");
		c.key(Key::X); CHECK(c.game().view() == Knights::Choosing && !c.game().notice().empty());	// (the cheer isn't full)
		// a press before the ring is there doesn't count, one long before it closes misses, and one only counts once
		c.choose(knight::Leap); c.key(Key::A); CHECK(c.game().view() == Knights::Striking); c.key(Key::A); CHECK(c.game().closing().size() == 1);
		c.pass(.6); c.shot("3-ring"); c.key(Key::A); CHECK(c.game().closing().empty() && c.fight().mood == knight::moodOf(0) - 2 && c.heard("knight-miss")); c.rings(9);
		CHECK(c.game().view() == Knights::Dodging); c.pass(1.2); c.shot("4-stomp"); c.rings(0, "4-jumped"); CHECK(c.fight().hearts == 5 && c.fight().turn == 1 && c.heard("knight-perfect") && c.heard("knight-wind"));
		CHECK(c.file().find("\nfight 0 ") != std::string::npos);
		c.key(Key::A); CHECK(c.game().view() == Knights::Choosing || c.game().who() != knight::Leap);	// (they rest)
		if (c.game().view() == Knights::Striking) { c.rings(.1); c.rings(9); CHECK(c.fight().hearts == 4 && c.heard("knight-ouch")); }
		c.key(Key::B); CHECK(c.game().view() == Knights::Lineup); const int mood = c.fight().mood; c.key(Key::A); CHECK(c.game().view() == Knights::Choosing && c.fight().mood == mood);	// (it goes on)
		c.win(); CHECK(c.game().starsOf(0) == 3 && c.file().compare(0, 8, "stars 3 ") == 0 && c.file().find("fight") == std::string::npos && c.heard("knight-win"));
		c.pass(1.8); c.shot("5-won");
		c.key(Key::X); CHECK(c.game().view() == Knights::Choosing && c.fight().number == 0); c.key(Key::B); c.key(Key::Right); c.key(Key::A); CHECK(c.fight().number == 1 && c.game().view() == Knights::Choosing);
		c.key(Key::B); CHECK(c.game().view() == Knights::Lineup); c.key(Key::B); CHECK(c.sh->page() == Shell::Games); c.key(Key::B); CHECK(c.sh->page() == Shell::Square);
	}
	{	// one visitor; lost twice, and the rings get easier
		Game c("one", assets);
		c.guests({ visitor(5, 0, 1) });
		c.enter(); c.key(Key::A);
		CHECK(c.visitors() == 1);
		for (int n = 0; n < 2; n++)
		{
			CHECK(!c.game().slower());
			for (int i = 0; i < 40 && c.game().view() == Knights::Choosing; i++) c.turn(9, 9, 0);
			CHECK(c.game().view() == Knights::Over && c.fight().lost() && c.game().starsOf(0) == 0 && c.heard("knight-end") && !c.game().openGiant(1));
			c.pass(1.2); if (!n) c.shot("6-lost");
			if (!n) c.key(Key::A);
		}
		CHECK(c.game().slower()); c.key(Key::A); c.win(); CHECK(!c.game().slower() && c.game().openGiant(1));
	}
	{	// a card that takes nothing: it says so, and one can go on playing
		Game c("full", assets);
		c.enter();
		c.put("/data/banana/aurora-knights.txt.new/x", "");	// (a folder where the file would be written)
		c.key(Key::A); CHECK(c.game().view() == Knights::Choosing && !c.game().notice().empty());
		c.win(); CHECK(c.file().empty());
	}
}

static void many(const std::string& assets)
{
	// ten take turns; switched off in the middle; all 24 giants
	Game c("ten", assets);
	std::vector<std::string> who;
	for (int i = 0; i < 10; i++) who.push_back(visitor(20 + i, 2, i));
	c.guests(who);
	c.enter(); c.key(Key::A);
	std::set<std::string> met;
	for (int i = 0; i < knight::GIANTS; i++)
	{
		CHECK(c.game().view() == Knights::Choosing && c.fight().number == i && c.visitors() == 3);
		for (const auto& m : c.game().crew()) met.insert(m.body);
		if (i == 1) { c.pass(.6); c.shot("lid"); }
		if (i == 2) { c.pass(.6); c.shot("tickles"); c.choose(knight::Leap); c.key(Key::A); c.rings(0, "leap"); c.rings(0); }
		if (i == 3) { c.choose(knight::Shield); c.key(Key::A); c.rings(0, "shield"); c.pass(1.1); c.shot("slam"); c.rings(9); CHECK(c.fight().hearts == 5); }
		if (i == 5) { c.choose(knight::Spin); c.key(Key::A); c.rings(0, "spin"); c.pass(.7); c.shot("cake"); c.rings(9); }
		if (i == 7) { c.turn(); c.choose(knight::Strike); c.key(Key::A); c.rings(0, "strike"); if (c.game().view() == Knights::Dodging) { c.pass(1.); c.shot("dodge-8"); c.rings(0); } }
		if (i == 10) { c.key(Key::A); c.rings(0); c.pass(1.3); c.shot("trick"); c.rings(0); }
		if (i == 7 || i == 12 || i == 23)
		{
			c.turn();
			const std::string kept = c.file(), first = c.game().crew()[0].body;
			const int mood = c.fight().mood, turn = c.fight().turn;
			c.off(assets); c.enter();
			CHECK(c.game().view() == Knights::Choosing && c.fight().number == i && c.fight().mood == mood && c.fight().turn == turn && c.game().crew()[0].body == first && c.file() == kept);
			c.pass(.5); c.shot("giant-" + std::to_string(i + 1));
			while (c.game().view() == Knights::Choosing && !c.fight().can(knight::Together)) c.turn(0, 0, 0);
			if (c.game().view() == Knights::Choosing) { c.pass(.3); c.shot("cheer-" + std::to_string(i + 1)); const int m = c.fight().mood; c.key(Key::X); CHECK(c.game().view() == Knights::Striking); c.rings(0, "together"); CHECK(c.fight().mood <= m - std::min(m, 12) && c.heard("knight-all")); if (c.game().view() == Knights::Dodging) c.rings(0); }
		}
		if (c.game().view() == Knights::Choosing) c.win();
		CHECK(c.game().starsOf(i) == 3);
		if (i == 7) { CHECK(c.heard("knight-cheer")); c.pass(1.4); c.shot("8-part"); }
		if (i == 23) { c.pass(2); c.shot("9-all"); }
		c.pass(.6);
		if (i < 23) c.key(Key::A);
	}
	CHECK(met.size() == 10);
	c.key(Key::B); CHECK(c.game().view() == Knights::Lineup && c.game().nextGiant() == 24 && Knights::saved(*c.sys) == "All giants happy"); c.pass(.5); for (int i = 0; i < 9; i++) c.draw(); c.shot("9-giants-full");
}

static void broken(const std::string& assets)
{
	{	// files that are broken: begun again, never a crash
		const std::string good = [&] { Game c("broken", assets); c.guests({ visitor(3, 0, 0) }); c.enter(); c.key(Key::A); c.turn(); return c.file(); }();
		CHECK(good.compare(0, 6, "stars ") == 0 && good.find("\nfight 0 ") != std::string::npos && good.find("\nm ") != std::string::npos);
		const std::string ff(80, 'f'), crew = "m own 0\nm own 1\nm own 2\n";
		for (const std::string& bad : std::vector<std::string>{ std::string(), std::string("\0\xff\n\n", 4), std::string("stars 9 -1 77\n"), "fight 99 5 5 0 1 0 0 0 0\n" + crew, good.substr(0, good.size() / 2), "fight 0 5 5 0 1 0 0 0 0\nm " + ff + "\nm own 1\nm own 1\n",
			"fight 0 -5 5 0 1 0 0 0 0\n" + crew, "fight 0 999 5 0 1 0 0 0 0\n" + crew, "fight 0 5 0 0 1 0 0 0 0\n" + crew, "fight 0 5 99 0 1 0 0 0 0\n" + crew, "fight 0 5 5 999 1 0 0 0 0\n" + crew, "fight 0 5 5 0 2000000000 0 0 0 0\n" + crew, "fight 0 5 5 0 -3 0 0 0 0\n" + crew,
			"fight 0 5 5 0 1 1 1 1 1\n" + crew, "fight 0 5 5 0 1 7 -7 7 7\n" + crew, "fight 9 5 5 0 1 0 0 0 0\n" + crew, "fight 0 5 5 0 1\n" + crew, "fight 0 5 5 8 1 0 0 0 0\nm animal 77\nm own -1\nm own 1\n", good + good + good, std::string(100000, 's') })
		{
			Game c("broken", assets);
			c.guests({ visitor(3, 0, 0), std::string(meet::BODY, '\xff') });
			c.put("/data/banana/aurora-knights.txt", bad);
			c.enter(); c.draw();
			for (int i = 0; i < knight::GIANTS; i++) CHECK(c.game().starsOf(i) >= 0 && c.game().starsOf(i) <= 3);
			if (c.game().view() == Knights::Lineup) c.key(Key::A);
			CHECK(c.game().view() == Knights::Choosing && c.fight().mood > 0 && c.fight().hearts > 0 && c.fight().can(0));
			c.draw(); c.win(); c.draw();
		}
	}
	{	// with a finger, without a Starfolk of one's own, in every look
		Game c("finger", assets, 0);
		c.guests({ visitor(81, 3, 1), visitor(82, 3, 9) });
		c.put("/data/banana/aurora-knights.txt", "stars 3 3 3\n");
		c.enter();
		const auto tap = [&](float x, float y) { c.sh->touchDown(x, y, c.now); c.sh->touchUp(x, y, c.now); c.pass(.04, menu::Touch::Finger); };
		tap(60, 100); CHECK(c.game().chosen() == 0 && c.game().view() == Knights::Lineup); tap(60 + 74 * 3, 100); CHECK(c.game().chosen() == 3); tap(100, 430); CHECK(c.game().view() == Knights::Choosing);
		for (const char* look : { "-night", "-cozy", "-clear" }) { aurora::useLook(look); c.game().stale(); c.pass(.1); c.shot(std::string("look") + look); }
		aurora::useLook("");
		tap(240, 200); CHECK(c.game().who() == knight::Leap && c.game().view() == Knights::Choosing); tap(240, 200); CHECK(c.game().view() == Knights::Striking);
		for (int i = 0; i < 99 && !c.game().closing().empty(); i++) if (c.game().closing()[0] < .021) { tap(320, 200); c.pass(.1); c.shot("finger-hit"); } else c.pass(.04);
		CHECK(c.fight().mood < knight::moodOf(3) - 4); c.rings(0); c.rings(0);
		tap(100, 430); CHECK(c.game().view() == Knights::Striking); c.rings(0); if (c.game().view() == Knights::Dodging) c.rings(0);
		c.win(); c.pass(1.6); c.shot("finger-over");
		tap(550, 430); CHECK(c.game().view() == Knights::Lineup); tap(550, 430); CHECK(c.sh->page() == Shell::Games);
	}
}
static void games(const std::string& assets) { small(assets); many(assets); broken(assets); }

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
	c.put("/data/banana/aurora-knights.txt", "stars 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3\n");
	c.enter(); c.pass(1); now = "the giants"; c.pass(2); now = ""; c.key(Key::A); c.pass(1); now = "choosing"; c.pass(2);
	c.key(Key::A); now = "a hit"; c.rings(0); now = "his turn"; if (c.game().view() == Knights::Dodging) c.rings(0);
	now = ""; c.win(); c.pass(2); now = "the end"; c.pass(3);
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
	c.put("/data/banana/aurora-knights.txt", "stars 3 3 2 3 3 3 2\n");
	c.enter(); c.pass(1); c.clicks.clear();
	std::vector<unsigned char> f;
	const double from = c.now;
	size_t told = 0;
	c.frame = [&] { c.draw(); f.clear(); half(top, f); half(bottom, f); fwrite(f.data(), 1, f.size(), stdout); for (; told < c.clicks.size(); told++) fprintf(stderr, "%.2f %s\n", c.now - from, c.clicks[told].c_str()); };
	c.pass(1.4); c.key(Key::A); c.pass(1.6);
	const auto fight = [&](int most) { for (int i = 0; i < most && c.game().view() == Knights::Choosing; i++) { const int who = knight::best(c.fight()); while (c.game().who() != who) { c.key(Key::Right); c.pass(.12); } c.pass(.5); c.turn(i == 1 ? .1 : 0, i == 2 ? 9 : 0, who); } };
	fight(40); c.pass(4.5); c.key(Key::A); c.pass(1.2); fight(2);
	c.pass(1);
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
	if (!fails) printf("The Wooden Knights: all right\n");
	return fails != 0;
}
