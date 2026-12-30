// The Wooden Knights, the fourth game with the visitors: that every giant can be cheered up, by somebody who fights well
// always and by somebody who often doesn't sometimes, what helps against each thing he does, and the whole game played with
// keys and with a finger: with nobody met yet, with one, with ten and with broken ones, on a card that takes nothing.
// knights-test <theme assets> <out folder, ending in />     the checks, and pictures of the pages
// knights-test <theme assets> <out folder> rules|small|many|broken      one part of them
// knights-test <theme assets> <out folder> cost         how long a picture of each page takes
// knights-test <theme assets> <out folder> film [look]  a fight as raw pictures on stdout, as gate-test makes them
#include <cmath>
#include <sys/resource.h>
#include "plaza-console.h"
#include "robot.h"

using menu::Knights;

// somebody plays by the rules alone
static knight::Battle fought(int n, double skill, uint32_t seed, bool slow = false)
{
	knight::Battle b = knight::begin(n, slow);
	Robot who(skill, seed);
	int hearts = b.hearts;
	while (!b.over() && b.time < 300)
	{
		b.step(knight::STEP, who.play(b));
		CHECK(b.mood >= 0 && b.mood <= knight::moodOf(n) && b.cheer >= 0 && b.cheer <= knight::CHEER && (b.hearts == hearts || b.hearts == hearts - 1));
		hearts = b.hearts;
		const auto on = [](float x, float z) { return x >= knight::LEFT - 1 && x <= knight::RIGHT + 1 && z >= knight::BACK - 1 && z <= knight::FRONT + 1; };
		CHECK(on(b.me.x, b.me.z) && on(b.x, b.z) && b.me.y >= 0 && b.me.y < 90 && b.balls.size() < 9 && b.told.size() < 65);
		for (const knight::Mate& m : b.mate) CHECK(on(m.x, m.z) && m.y >= 0 && m.y < 90);
		if (b.told.size() > 40) b.told.clear();
	}
	CHECK(b.over());		// (it always comes to an end)
	return b;
}
// so long until he does this, and one does only what do_ says
static knight::Battle until(int number, int doing, knight::Phase phase, const knight::Input& in = {})
{
	knight::Battle b = knight::begin(number);
	for (int i = 0; i < 200000 && !(b.phase == phase && b.doing == doing && b.t > 0); i++) { b.me.safe = 1; b.step(knight::STEP, in); b.told.clear(); }
	CHECK(b.phase == phase && b.doing == doing);
	b.me.safe = 0; b.me.down = -1; b.mate[knight::Guard].ready = 99;	// (nobody jumps in)
	return b;
}
static bool told(const knight::Battle& b, int what) { return std::any_of(b.told.begin(), b.told.end(), [&](const knight::Told& t) { return t.what == what; }); }
static void wait(knight::Battle& b, float s, const knight::Input& in = {}) { for (; s > 0 && !b.over(); s -= knight::STEP) b.step(knight::STEP, in); }

static void theRules()
{
	std::set<int> seen;
	double early = 0, late = 0;
	for (int n = 0; n < knight::GIANTS; n++)
	{
		const menu::Giant g = menu::giantOf(n);
		CHECK(!g.name.empty() && g.eyes >= 1 && g.eyes <= 3 && g.crown == (n % 8 == 7));
		CHECK(knight::windTime(n) > .7f && (!n || (knight::windTime(n) <= knight::windTime(n - 1) && knight::moodOf(n) > knight::moodOf(n - 1) - 31)));
		for (int t = 0; t < 40; t++)
		{
			const knight::Plan a = knight::planOf(n, t), b = knight::planOf(n, t);
			CHECK(a.guard == b.guard && a.itch == b.itch && a.attack == b.attack);	// (no luck)
			CHECK(a.guard >= -1 && a.guard < 2 && a.itch >= -1 && a.itch < 2 && (a.itch < 0 || a.itch != a.guard) && a.attack >= 0 && a.attack < knight::ATTACKS);
			seen.insert(a.attack);
		}
		// who sees everything wins, who only sees half of it wins at the beginning, who only strikes has no chance later
		int well = 0, half = 0, badly = 0;
		for (uint32_t i = 0; i < 25; i++) { well += fought(n, .95, i).won(); half += fought(n, .5, i).won(); badly += fought(n, 0, i).won(); }
		CHECK(well >= 23 && half >= 12);
		if (n < 3) CHECK(half == 25 && badly >= 15);
		if (n < 8) early += badly;
		if (n > 15) late += badly;
	}
	CHECK(early > 4 * late && (int)seen.size() == knight::ATTACKS);

	// each of his doings, and what helps against it
	knight::Battle b = until(0, knight::Slam, knight::Open); (void)b;
	const auto slam = [&](const knight::Input& in, float before) { knight::Battle q = until(0, knight::Slam, knight::Wind); q.me.x = q.x - 150; q.me.z = q.z; while (q.phase == knight::Wind && q.most - q.t > before) { q.me.safe = 0; q.step(knight::STEP, knight::Input()); } q.told.clear(); q.step(knight::STEP, in); knight::Input held; held.shield = in.shield; wait(q, before + .1f, held); return q; };
	knight::Input in;
	CHECK(slam(in, .2f).hearts == 4);			// (standing there)
	in.roll = true; in.z = 1; CHECK(slam(in, .2f).hearts == 5);
	in = {}; in.shield = true;
	{ const knight::Battle q = slam(in, .6f); CHECK(q.hearts == 5 && told(q, knight::Blocked) && q.phase == knight::Open); }
	{ const knight::Battle q = slam(in, .15f); CHECK(q.hearts == 5 && told(q, knight::Parry) && q.phase == knight::Dizzy && q.perfects == 1 && q.cheer >= 2); }
	{	// a stomp runs over the floor; one jump is enough
		for (bool jumps : { false, true })
		{
			knight::Battle q = until(1, knight::Stomp, knight::Open);
			q.me.x = q.x - 180; q.me.z = q.z;
			while (q.wave >= 0 && q.wave < 130) q.step(knight::STEP, knight::Input());
			knight::Input j; j.jump = jumps; q.step(knight::STEP, j); wait(q, .5f);
			CHECK(q.wavePast && q.hearts == (jumps ? 5 : 4));
		}
	}
	{	// he swings all around: far away nothing happens
		for (float far : { 120.f, 300.f }) { knight::Battle q = until(2, knight::Sweep, knight::Wind); q.x = 480; q.me.x = q.x - far; q.me.z = q.z; while (q.phase == knight::Wind || q.phase == knight::Blow) q.step(knight::STEP, knight::Input()); CHECK(q.hearts == (far < 200 ? 4 : 5)); }
	}
	{	// what he throws goes back to him
		knight::Battle q = until(4, knight::Throw, knight::Blow); q.me.x = q.x - 250; q.me.z = q.z; knight::Input s; int mood = q.mood;
		for (int i = 0; i < 400 && !told(q, knight::Returned); i++) { s.strike = !q.balls.empty() && std::fabs(q.balls[0].x - q.me.x) < 70; q.step(knight::STEP, s); }
		CHECK(told(q, knight::Returned) && q.hearts == 5); wait(q, .9f); CHECK(q.mood <= mood - 5);
	}
	{	// the cake: eaten, he is grumpier; struck, it falls
		knight::Battle q = until(6, knight::Snack, knight::Blow); q.mood = 50; q.me.x = 60; for (auto& m : q.mate) m.down = 0; wait(q, 1.f); for (auto& m : q.mate) m.down = 0; wait(q, 1.7f); CHECK(told(q, knight::Ate) && q.mood > 50);
		q = until(6, knight::Snack, knight::Blow); q.me.x = q.x - 100; q.me.z = q.z; knight::Input s; for (int i = 0; i < 220; i++) { s.strike = i % 25 == 0; q.step(knight::STEP, s); } CHECK(told(q, knight::Dropped));
	}
	{	// the lid; the head only from the air; too many blows and he shoves
		knight::Battle q = until(2, knight::planOf(2, 0).attack, knight::Wind); q = knight::begin(2);
		const int guard = q.plan().guard; CHECK(guard != knight::None);
		q.me.x = q.x - 100; q.me.z = q.z; knight::Input s; s.strike = true; s.jump = guard == knight::Head; q.step(knight::STEP, s); wait(q, .3f); CHECK(told(q, knight::Clonk) && q.mood == knight::moodOf(2));
		q = knight::begin(0); q.most = 99; q.me.x = q.x - 100; q.me.z = q.z; for (int i = 0; i < 400; i++) { s = {}; s.strike = i % 30 == 0; q.step(knight::STEP, s); } CHECK(told(q, knight::Shoved) && q.hearts == 5);
	}
	{	// all together
		knight::Battle q = knight::begin(9); knight::Input y; y.all = true; q.step(knight::STEP, y); CHECK(q.together < 0);
		q.cheer = knight::CHEER; q.step(knight::STEP, y); CHECK(q.together >= 0 && q.cheer == 0); wait(q, 1.4f); CHECK(q.mood <= knight::moodOf(9) - 20 && q.hearts == 5);
	}
	{	// the friend with the shield jumps in, but not all the time
		knight::Battle q = until(0, knight::Slam, knight::Wind); q.mate[knight::Guard].ready = 0; q.me.x = q.x - 150; q.me.z = q.z; q.mate[knight::Guard].x = q.me.x - 20; q.mate[knight::Guard].z = q.me.z;
		while (q.phase == knight::Wind) q.step(knight::STEP, knight::Input());
		CHECK(told(q, knight::Covered) && q.hearts == 5 && q.mate[knight::Guard].ready > 10);
	}
	CHECK(knight::begin(5, true).ease() > 1.3f);
}

struct Game : Console
{
	using Console::Console;
	Knights& game() { return sh->woodenKnights(); }
	const knight::Battle& fight() { return game().battle(); }
	std::shared_ptr<Robot> robot;
	void guests(const std::vector<std::string>& who) { meet::Book b; for (const std::string& w : who) b.add(w); put("/data/banana/aurora-visitors.txt", b.save()); }
	void enter()
	{
		toPlaza();
		sh->key(Key::A); CHECK(sh->page() == Shell::Square); pass(.04);
		sh->key(Key::R); CHECK(sh->page() == Shell::Games); pass(.04);
		sh->key(Key::Right); sh->key(Key::Right); sh->key(Key::Right); pass(.04); sh->key(Key::A); CHECK(sh->page() == Shell::Fighting); pass(.04);
	}
	void tap(Key k, double s = .04) { sh->key(k); pass(s); sh->release(k); }	// (pressed for so long)
	// somebody who plays like that holds the buttons
	void plays(double skill, uint32_t seed = 5) { robot = std::make_shared<Robot>(skill, seed); game().player = [r = robot](const knight::Battle& b) { return r->play(b); }; }
	bool wait(const std::function<bool()>& what, double most = 60) { for (int i = 0; i < most * 25; i++) { if (what()) return true; pass(.04); } return false; }
	void win(double skill = .95) { plays(skill); CHECK(wait([&] { return game().view() == Knights::Over; }, 200)); CHECK(fight().won()); game().player = {}; }
	void off(const std::string& assets) { sh.reset(new Shell(*sys, assets, { root + "/data/roms/nds" })); sh->reload(); }
	std::string file() { return read("/data/banana/aurora-knights.txt"); }
	int visitors() { int n = 0; for (const auto& m : game().crew()) n += !m.body.empty(); return n; }
};

static void small(const std::string& assets)
{
	for (const char* c : { "start", "hit", "perfect", "clonk", "miss", "all", "wind", "yawn", "snack", "block", "parry", "ouch", "win", "cheer", "end", "swing", "jump", "roll", "slam", "throw", "full" }) CHECK(access((assets + "/music/clicks/knight-" + c + ".wav").c_str(), R_OK) == 0);
	CHECK(access((assets + "/music/knights.wav").c_str(), R_OK) == 0);
	{	// nobody met yet: Starlight's own folk and the animals come along
		Game c("none", assets);
		c.toPlaza(); c.sh->key(Key::A); c.pass(.04); c.sh->key(Key::R); c.pass(.04); c.key(Key::Down); c.key(Key::Right); c.pass(.2); c.shot("0-games");
		c.key(Key::A); CHECK(c.sh->page() == Shell::Fighting && c.game().view() == Knights::Lineup && c.game().chosen() == 0 && Knights::saved(*c.sys) == "Giant 1");
		c.pass(.8); c.shot("1-giants-new");
		c.key(Key::Right); c.key(Key::A); CHECK(c.game().view() == Knights::Lineup && !c.game().notice().empty() && c.heard("bump"));	// (not open yet)
		c.key(Key::Left); c.key(Key::A); CHECK(c.game().view() == Knights::Fighting && c.game().crew().size() == 3 && !c.visitors() && c.heard("knight-start"));
		c.sh->release(Key::A); c.pass(.6); c.shot("2-ready"); CHECK(c.fight().time == 0); c.pass(.8); CHECK(c.fight().time > 0);
		// the buttons: held, let go, and pressed once however often the menu says so again
		const float x = c.fight().me.x; c.tap(Key::Right, .3); CHECK(c.fight().me.x > x + 30); const float there = c.fight().me.x; c.pass(.2); CHECK(std::fabs(c.fight().me.x - there) < 12);
		c.tap(Key::Up, .2); CHECK(c.fight().me.z < -20); c.sh->key(Key::Left); c.sh->key(Key::Left); c.sh->key(Key::Down); c.pass(.2); CHECK(c.fight().me.goX < -100 && c.fight().me.goZ > 100); c.shot("3-runs"); c.sh->letGo(); c.pass(.08); CHECK(c.fight().me.goX == 0);
		c.tap(Key::X); CHECK(c.fight().me.y > 0 && c.heard("knight-jump")); c.pass(.8); CHECK(c.fight().me.y == 0);
		c.clicks.clear(); c.tap(Key::A); CHECK(c.heard("knight-swing") && !c.heard("pop")); c.pass(.4);
		c.tap(Key::B); CHECK(c.heard("knight-roll") && c.sh->page() == Shell::Fighting); c.pass(.5);
		c.sh->key(Key::L); c.pass(.12); CHECK(c.fight().me.shield); c.shot("3-shield"); c.sh->release(Key::L); c.pass(.08); CHECK(!c.fight().me.shield);
		c.key(Key::Y); CHECK(!c.game().notice().empty()); c.sh->release(Key::Y);	// (the cheer isn't full)
		// SELECT holds everything still; START puts the power card over it
		c.sh->select(); c.pass(.04); const float when = c.fight().time; CHECK(c.game().resting()); c.pass(1); CHECK(c.fight().time == when); c.shot("4-pause");
		c.key(Key::A); c.sh->release(Key::A); c.pass(.2); CHECK(!c.game().resting() && c.fight().time > when);
		c.sh->start(); CHECK(c.sh->page() == Shell::Power); const float then = c.fight().time; c.pass(1); CHECK(c.fight().time == then); c.sh->start(); c.pass(.2); CHECK(c.sh->page() == Shell::Fighting && c.fight().time > then && c.fight().time < then + .4f);
		c.win(); CHECK(c.game().starsOf(0) >= 2 && c.file().compare(0, 6, "stars ") == 0 && c.file()[6] > '1' && c.heard("knight-win") && c.heard("knight-hit") && c.heard("knight-slam"));
		c.pass(1.8); c.shot("5-won");
		c.key(Key::X); CHECK(c.game().view() == Knights::Fighting && c.fight().number == 0); c.sh->select(); c.key(Key::B); CHECK(c.game().view() == Knights::Lineup); c.key(Key::Right); c.key(Key::A); CHECK(c.fight().number == 1 && c.game().view() == Knights::Fighting);
		c.sh->select(); c.key(Key::B); CHECK(c.game().view() == Knights::Lineup); c.key(Key::B); CHECK(c.sh->page() == Shell::Games); c.key(Key::B); CHECK(c.sh->page() == Shell::Square);
	}
	{	// one visitor; lost twice, and he takes more time
		Game c("one", assets);
		c.guests({ visitor(5, 0, 1) });
		c.put("/data/banana/aurora-knights.txt", "stars 3\n");
		c.enter(); c.key(Key::A); c.sh->release(Key::A);
		CHECK(c.visitors() == 1);
		for (int n = 0; n < 2; n++)
		{
			CHECK(!c.fight().slow);
			c.game().player = [](const knight::Battle& b) { knight::Input in; const float dx = b.x - b.me.x, dz = b.z - b.me.z, d = std::hypot(dx, dz) + 1; if (d > 130) { in.x = dx / d; in.z = dz / d; } return in; };	// (stands there and looks)
			CHECK(c.wait([&] { return c.game().view() == Knights::Over; }, 200));
			CHECK(c.fight().number == 1 && c.fight().lost() && c.game().starsOf(1) == 0 && c.heard("knight-end") && c.heard("knight-ouch") && !c.game().openGiant(2));
			c.pass(1.2); if (!n) c.shot("6-lost");
			if (!n) c.key(Key::A);
		}
		CHECK(c.game().slower()); c.key(Key::A); CHECK(c.fight().slow); c.win(); CHECK(!c.game().slower() && c.game().openGiant(2));
	}
	{	// a card that takes nothing: it says so, and one can go on playing
		Game c("full", assets);
		c.enter();
		c.put("/data/banana/aurora-knights.txt.new/x", "");	// (a folder where the file would be written)
		c.key(Key::A); c.win(); CHECK(c.file().empty() && !c.game().notice().empty() && c.game().starsOf(0) > 0);
	}
}

static void many(const std::string& assets)
{
	// ten take turns; switched off in between; all 24 giants
	Game c("ten", assets);
	std::vector<std::string> who;
	for (int i = 0; i < 10; i++) who.push_back(visitor(20 + i, 2, i));
	c.guests(who);
	c.enter(); c.key(Key::A);
	std::set<std::string> met;
	std::set<int> pictures;
	for (int i = 0; i < knight::GIANTS; i++)
	{
		CHECK(c.game().view() == Knights::Fighting && c.fight().number == i && c.visitors() == 3);
		for (const auto& m : c.game().crew()) met.insert(m.body);
		for (int tries = 0; tries < 9; tries++)
		{
			c.plays(.95, 7 + (uint32_t)tries);
			// a picture of each thing he does, just before it happens and as it does
			static const char* const NAME[] = { "yawn", "slam", "stomp", "sweep", "throw", "cake", "drum", "charge", "trick" };
			for (int f = 0; f < 5000 && c.game().view() == Knights::Fighting; f++)
			{
				c.pass(.04);
				const knight::Battle& b = c.fight();
				const int now = b.doing * 2 + (b.phase != knight::Wind);
				if (b.over() || b.phase == knight::Stroll || (b.phase == knight::Wind ? b.t < b.most * .8f : b.t < .1f)) continue;
				if (pictures.insert(now).second) c.shot(std::string(b.phase == knight::Wind ? "a-" : "b-") + NAME[b.doing]);
				if (b.phase == knight::Dizzy && pictures.insert(90).second) c.shot("dizzy");
				if (b.together > .5f && pictures.insert(91 + i / 8).second) c.shot("together-" + std::to_string(i / 8));
				if (b.me.swing > .05f && b.me.combo == 2 && b.open() && pictures.insert(95 + i / 8).second) c.shot("strike-" + std::to_string(i / 8));
			}
			CHECK(c.game().view() == Knights::Over);
			if (c.fight().won()) break;
			c.pass(1); c.key(Key::A);
		}
		CHECK(c.fight().won() && c.game().starsOf(i) > 0);
		if (i == 7) { CHECK(c.heard("knight-cheer")); c.pass(1.4); c.shot("8-part"); }
		if (i == 23) { c.pass(2); c.shot("9-all"); }
		if (i == 12) { const std::string kept = c.file(); const int stars = c.game().starsOf(i); c.off(assets); c.enter(); CHECK(c.game().view() == Knights::Lineup && c.game().chosen() == 13 && c.game().starsOf(i) == stars && c.file() == kept); c.key(Key::A); continue; }
		c.pass(1);
		if (i < 23) c.key(Key::A);
	}
	CHECK(met.size() == 10 && c.heard("knight-parry") && c.heard("knight-all") && c.heard("knight-full") && c.heard("knight-throw"));
	for (int d = 1; d < knight::ATTACKS; d++) CHECK(pictures.count(d * 2) && pictures.count(d * 2 + 1));
	c.game().player = {};
	c.key(Key::B); CHECK(c.game().view() == Knights::Lineup && c.game().nextGiant() == 24 && Knights::saved(*c.sys) == "All giants happy"); c.pass(.5); for (int i = 0; i < 9; i++) c.draw(); c.shot("9-giants-full");
}

static void broken(const std::string& assets)
{
	{	// files that are broken, or from the first version: the stars that can be read are there, never a crash
		const std::string ff(80, 'f'), all = "stars 3 2 1\n";
		for (const std::string& bad : std::vector<std::string>{ std::string(), std::string("\0\xff\n\n", 4), std::string("stars 9 -1 77\n"), "stars", "stars x y\n", all + "fight 2 5 5 0 1 0 0 0 0\nm own 0\nm own 1\nm " + ff + "\n", all + all + all, std::string(100000, 's') })
		{
			Game c("broken", assets);
			c.guests({ visitor(3, 0, 0), std::string(meet::BODY, '\xff') });
			c.put("/data/banana/aurora-knights.txt", bad);
			c.enter(); c.draw();
			for (int i = 0; i < knight::GIANTS; i++) CHECK(c.game().starsOf(i) >= 0 && c.game().starsOf(i) <= 3);
			CHECK(c.game().view() == Knights::Lineup && c.game().chosen() == (bad.compare(0, 11, "stars 3 2 1") ? 0 : 3));
			c.key(Key::A); CHECK(c.game().view() == Knights::Fighting && c.fight().mood > 0); c.pass(2); c.draw();
		}
	}
	{	// with a finger, without a Starfolk of one's own, in every look
		Game c("finger", assets, 0);
		c.guests({ visitor(81, 3, 1), visitor(82, 3, 9) });
		c.put("/data/banana/aurora-knights.txt", "stars 3 3 3\n");
		c.enter();
		const auto down = [&](float x, float y) { c.sh->touchDown(x, y, c.now); };
		const auto up = [&](float x, float y) { c.sh->touchUp(x, y, c.now); c.pass(.04, menu::Touch::Finger); };
		const auto tap = [&](float x, float y) { down(x, y); up(x, y); };
		tap(60, 100); CHECK(c.game().chosen() == 0 && c.game().view() == Knights::Lineup); tap(60 + 74 * 3, 100); CHECK(c.game().chosen() == 3); tap(100, 430); CHECK(c.game().view() == Knights::Fighting);
		c.pass(1.4);
		for (const char* look : { "-night", "-cozy", "-clear" }) { aurora::useLook(look); c.game().stale(); c.pass(.04); c.shot(std::string("look") + look); }
		aurora::useLook("");
		const float x = c.fight().me.x; down(126 + 70, 226); c.pass(.2); CHECK(c.fight().me.goX > 100); c.shot("finger-runs"); c.sh->touchMove(126 - 70, 226, c.now); c.pass(.12); CHECK(c.fight().me.goX < -100); up(56, 226); c.pass(.04); CHECK(c.fight().me.goX == 0 && c.fight().me.x != x);
		c.clicks.clear(); tap(572, 226); CHECK(c.heard("knight-swing")); c.pass(.5); tap(480, 144); c.pass(.1); CHECK(c.fight().me.y > 0); c.pass(.8); tap(480, 308); CHECK(c.heard("knight-roll")); c.pass(.5);
		down(320, 356); c.pass(.12); CHECK(c.fight().me.shield); up(320, 356); c.pass(.04); CHECK(!c.fight().me.shield);
		tap(566, 430); CHECK(c.game().resting()); tap(100, 430); CHECK(!c.game().resting()); tap(566, 430); tap(550, 430); CHECK(c.game().view() == Knights::Lineup);
		tap(100, 430); c.win(); c.pass(1.6); c.shot("finger-over");
		tap(550, 430); CHECK(c.game().view() == Knights::Lineup); tap(550, 430); CHECK(c.sh->page() == Shell::Games);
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
	c.put("/data/banana/aurora-knights.txt", "stars 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3\n");
	c.enter(); c.pass(1); now = "the giants"; c.pass(2); now = ""; c.plays(.5); c.key(Key::A); c.pass(2); now = "the fight"; c.wait([&] { return c.game().view() == Knights::Over; }, 60);
	now = ""; c.pass(2); now = "the end"; c.pass(3);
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
	c.plays(.8, 3);
	c.pass(1.2); c.key(Key::A); c.wait([&] { return c.game().view() == Knights::Over; }, 80);
	c.pass(4.2); c.plays(.9, 6); c.key(Key::A); c.wait([&] { return c.game().view() == Knights::Over; }, 60);
	c.pass(3);
}

int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	out = argv[2];
	const std::string assets = argv[1];
	if (argc > 3 && !strcmp(argv[3], "film")) { film(assets, argc > 4 ? argv[4] : ""); return fails != 0; }
	if (argc > 3 && !strcmp(argv[3], "cost")) { cost(assets); return fails != 0; }
	const std::string only = argc > 3 ? argv[3] : "";	// (its parts can also run beside each other)
	if (only.empty() || only == "rules") theRules();
	if (only.empty() || only == "small") small(assets);
	if (only.empty() || only == "many") many(assets);
	if (only.empty() || only == "broken") broken(assets);
	if (!fails) printf("The Wooden Knights: all right\n");
	return fails != 0;
}
