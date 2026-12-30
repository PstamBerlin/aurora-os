// The Big Treehouse, the building game with the visitors: that the rooms fit on every branch whoever brings them, and the
// whole game played with keys and with a finger: with nobody met yet, with one, with ten and with broken ones, switched off
// in the middle, on a card that takes nothing.
// treehouse-test <theme assets> <out folder, ending in />     the checks, and pictures of the pages
// treehouse-test <theme assets> <out folder> cost         how long a picture of each page takes
// treehouse-test <theme assets> <out folder> film [look]  a game as raw pictures on stdout, as gate-test makes them
#include <sys/resource.h>
#include "plaza-console.h"

using menu::Treehouse;

// the rules alone: crews of every kind, all branches
static void theRules()
{
	for (int i = 0; i < tree::SHAPES; i++)
	{
		for (int t = 0; t < 4; t++) CHECK(tree::turned(tree::shapeOf(i), t).size() == tree::shapeOf(i).size());
		CHECK(tree::turned(tree::turned(tree::shapeOf(i), 1), 3) == tree::turned(tree::shapeOf(i), 0));
	}
	tree::Chance dice(5);
	int high = 0, nests = 0;
	for (int round = 0; round < 60; round++) for (int i = 0; i < tree::BRANCHES; i++)
	{
		std::vector<int> crew;
		const int only = round % 4 ? -1 : dice(tree::SHAPES);			// (now and then all bring the same one)
		for (int k = 0; k < tree::roomsOn(i); k++) crew.push_back(only >= 0 ? only : dice(tree::SHAPES));
		tree::Branch b = tree::makeBranch(i, crew);
		const tree::Branch again = tree::makeBranch(i, crew);
		CHECK((int)b.rooms.size() == tree::roomsOn(i) && b.open == again.open && b.w == again.w && b.w <= tree::WIDE && b.h <= tree::HIGH && !b.done() && !b.housed());
		size_t cells = 0, open = 0;
		int wishes = 0;
		for (size_t k = 0; k < crew.size(); k++)
		{
			CHECK(b.rooms[k].shape == crew[k] && b.rooms[k].wish == again.rooms[k].wish && b.rooms[k].with == again.rooms[k].with && b.rooms[k].with != (int)k && b.rooms[k].at.turn == again.rooms[k].at.turn);
			if (i < 3) CHECK(b.rooms[k].at.turn == b.rooms[k].answer.turn);	// (they come the right way round)
			cells += tree::shapeOf(crew[k]).size();
			wishes += b.rooms[k].wish != tree::None;
		}
		for (char o : b.open) open += o != 0;
		CHECK(open == cells);							// (all of it is needed)
		CHECK(i < tree::PART ? !wishes : wishes > 0);
		if (i >= 2 * tree::PART && only < 0) { high++; nests += b.nests() > 0; }
		int help = 0;
		while (b.help() >= 0) help++;
		CHECK(b.done() && help == tree::roomsOn(i));
	}
	CHECK(nests > high * 9 / 10);						// (up in the crown there are birds)
	// whoever is in the way steps out, and nothing stands beside the branch
	tree::Branch b = tree::makeBranch(3, { 0, 1, 2, 3 });
	std::vector<int> out;
	CHECK(b.put(0, b.rooms[0].answer) && b.housed() == 1);
	tree::Place p = b.rooms[0].answer; p.x = -5;
	CHECK(!b.put(0, p) && b.housed() == 1 && !b.put(9, p) && !b.put(-1, p));
	int went = 0;
	for (int t = 0; t < 4 && !went; t++) for (int y = 0; y < b.h && !went; y++) for (int x = 0; x < b.w && !went; x++) { out.clear(); if (b.put(1, { t, x, y }, &out)) went = (int)out.size(); }
	CHECK(went == 1 && !b.rooms[0].in && b.rooms[1].in);
}

struct Game : Console
{
	using Console::Console;
	Treehouse& game() { return sh->bigTreehouse(); }
	const tree::Branch& branch() { return game().branch(); }
	void guests(const std::vector<std::string>& who) { meet::Book b; for (const std::string& w : who) b.add(w); put("/data/banana/aurora-visitors.txt", b.save()); }
	void enter()
	{
		toPlaza();
		sh->key(Key::A); CHECK(sh->page() == Shell::Square); pass(.04);
		sh->key(Key::R); CHECK(sh->page() == Shell::Games); pass(.04);
		sh->key(Key::Right); pass(.04); sh->key(Key::A); CHECK(sh->page() == Shell::Growing); pass(.04);
	}
	void place(int room, const tree::Place& to, double pause = .04)		// with the keys, as a player does
	{
		for (int i = 0; i < 20 && game().chosen() != room; i++) { key(Key::Y); pass(pause); }
		for (int i = 0; i < 4 && game().hand().turn != to.turn; i++) { key(Key::R); pass(pause); }
		for (int i = 0; i < 20 && game().hand().x != to.x; i++) { key(game().hand().x < to.x ? Key::Right : Key::Left); pass(pause); }
		for (int i = 0; i < 20 && game().hand().y != to.y; i++) { key(game().hand().y < to.y ? Key::Down : Key::Up); pass(pause); }
		CHECK(game().chosen() == room && game().hand().x == to.x && game().hand().y == to.y && game().hand().turn == to.turn);
		pass(pause * 2); key(Key::A); pass(pause * 4);
	}
	void solve(double pause = .04, int leave = 0)
	{
		for (int i = 0; i < 99 && branch().housed() < (int)branch().rooms.size() - leave; i++)
		{
			int next = -1;
			for (size_t r = 0; r < branch().rooms.size() && next < 0; r++) if (!branch().rooms[r].in) next = (int)r;
			place(next, branch().rooms[(size_t)next].answer, pause);
		}
		CHECK(leave || branch().done());
	}
	void off(const std::string& assets) { sh.reset(new Shell(*sys, assets, { root + "/data/roms/nds" })); sh->reload(); }
	std::string file() { return read("/data/banana/aurora-tree.txt"); }
	int visitors() { int n = 0; for (const auto& m : game().crew()) n += !m.body.empty(); return n; }
};

static void games(const std::string& assets)
{
	for (const char* c : { "tree-lift", "tree-turn", "tree-put", "tree-wish", "tree-start", "tree-win", "tree-cheer", "bump" }) CHECK(access((assets + "/music/clicks/" + c + ".wav").c_str(), R_OK) == 0);
	{	// nobody met yet: Starlight's own folk and the animals bring the rooms
		Game c("none", assets);
		c.toPlaza(); c.sh->key(Key::A); c.pass(.04); c.sh->key(Key::R); c.pass(.2); c.shot("0-games");
		c.key(Key::Right); c.pass(.2); c.shot("0-games-tree");
		c.key(Key::A); CHECK(c.sh->page() == Shell::Growing && c.game().view() == Treehouse::Tree && c.game().climbed() == 0 && Treehouse::saved(*c.sys) == "Branch 1");
		c.pass(.4); c.shot("1-tree-new");
		c.key(Key::Up); CHECK(c.game().climbed() == 0 && !c.game().notice().empty() && c.heard("bump"));	// (nobody lives below yet)
		c.key(Key::Down); CHECK(c.game().climbed() == 0);
		c.key(Key::A); CHECK(c.game().view() == Treehouse::Building && c.game().crew().size() == 3 && !c.visitors() && c.heard("tree-start"));
		c.pass(1); c.shot("2-first");
		const tree::Place was = c.game().hand();
		c.key(Key::R); CHECK(c.game().hand().turn == was.turn && !c.game().notice().empty());	// (nothing to turn yet)
		c.place(0, c.branch().rooms[0].answer); CHECK(c.branch().housed() == 1 && c.heard("tree-put") && c.game().chosen() == 1);
		c.pass(.2); c.shot("3-one-in");
		c.key(Key::X); CHECK(c.branch().housed() == 2);
		c.solve(); CHECK(c.game().home(0).built && !c.game().home(0).gold && c.file().compare(0, 6, "b 0 0\n") == 0 && c.file().find("run") == std::string::npos);
		c.pass(2); CHECK(c.game().view() == Treehouse::Moved && c.heard("tree-win")); c.pass(1.5); c.shot("4-moved");
		c.key(Key::X); CHECK(c.game().view() == Treehouse::Building && c.branch().number == 0 && !c.branch().housed());
		CHECK(c.file().compare(0, 6, "b 0 0\n") == 0);			// (they live there until the new rooms are in)
		c.solve(); c.pass(2); CHECK(c.game().home(0).gold);
		c.key(Key::A); CHECK(c.game().view() == Treehouse::Building && c.branch().number == 1); c.pass(.5); c.shot("5-climbing");
		c.key(Key::X); while (!c.branch().done()) c.key(Key::X);		// (help alone gets everywhere)
		c.key(Key::A); CHECK(c.game().view() == Treehouse::Building);	// (pressed once too often: the end isn't missed)
		c.pass(.3); c.key(Key::A); c.pass(.1); CHECK(c.game().view() == Treehouse::Moved);	// (A: no waiting for the end)
		c.key(Key::B); CHECK(c.game().view() == Treehouse::Tree && c.game().climbed() == 2);
		c.key(Key::B); CHECK(c.sh->page() == Shell::Games); c.key(Key::B); CHECK(c.sh->page() == Shell::Square);
	}
	{	// one visitor brings a room, and brings it first
		Game c("one", assets);
		c.guests({ visitor(5, 0, 1) });
		c.enter(); c.key(Key::A);
		CHECK(c.visitors() == 1 && !c.game().crew()[0].body.empty());
		c.solve(); c.pass(.3); c.key(Key::A); c.pass(.1); c.key(Key::A);
		CHECK(c.branch().number == 1 && c.visitors() == 1);	// (and the next time as well)
	}
	{	// ten: who has no room yet comes first; switched off in the middle; all 24 branches
		Game c("ten", assets);
		std::vector<std::string> who;
		for (int i = 0; i < 10; i++) who.push_back(visitor(20 + i, 2, i));
		c.guests(who);
		c.enter(); c.key(Key::A);
		std::set<std::string> met;
		for (int i = 0; i < tree::BRANCHES; i++)
		{
			CHECK(c.game().view() == Treehouse::Building && c.branch().number == i && c.visitors() >= 2);
			for (const auto& m : c.game().crew()) if (!m.body.empty()) met.insert(m.body);
			if (i == 5) CHECK(met.size() == 10);
			if (i == 3 || i == 6 || i == 9 || i == 12 || i == 16 || i == 23)
			{
				c.pass(1.4); c.shot("branch-" + std::to_string(i + 1));
				c.solve(.04, 2); c.pass(1); c.shot("branch-" + std::to_string(i + 1) + "-half");
				const int in = c.branch().housed();
				const std::vector<char> open = c.branch().open;
				const std::string first = c.game().crew()[0].body, kept = c.file();
				c.off(assets); c.enter();
				CHECK(c.game().view() == Treehouse::Building && c.branch().number == i && c.branch().housed() == in && c.branch().open == open && c.game().crew()[0].body == first && c.file() == kept);
			}
			c.solve(); c.pass(1.7);
			CHECK(c.game().view() == Treehouse::Moved && c.game().home(i).gold);
			if (i == 7) { CHECK(c.heard("tree-cheer")); c.pass(1.2); c.shot("8-part"); }
			if (i == 23) { c.pass(2); c.shot("9-all"); }
			if (i == 11) { c.key(Key::B); c.pass(2); c.shot("7-tree-12"); c.key(Key::Down); CHECK(c.game().climbed() == 11); c.key(Key::Up); }
			c.key(Key::A);
		}
		CHECK(c.game().view() == Treehouse::Tree && c.game().nextBranch() == 24 && Treehouse::saved(*c.sys) == "The tree is full"); c.pass(1); c.shot("9-tree-full");
		for (int i = 0; i < 30; i++) c.key(Key::Down);
		CHECK(c.game().climbed() == 0); c.pass(3); c.shot("9-tree-low");
		// once more, with help: the golden star stays
		c.key(Key::A); while (!c.branch().done()) c.key(Key::X);
		CHECK(c.game().home(0).gold && c.game().nextBranch() == 24);
	}
	{	// a room in the way goes back to the others, one that is in can be taken again, and all in but a wish not
		Game c("change", assets);
		c.guests({ visitor(3, 0, 0), visitor(4, 0, 0) });
		c.enter(); c.key(Key::A);
		for (int i = 0; i < 8; i++) { while (!c.branch().done()) c.key(Key::X); c.pass(.3); c.key(Key::A); c.pass(.1); c.key(Key::A); }
		CHECK(c.branch().number == 8);
		c.solve(.04, 1);
		int last = 0; while (c.branch().rooms[(size_t)last].in) last++;
		CHECK(c.game().chosen() == last);
		for (int i = 0; i < 9; i++) { c.key(Key::Left); c.key(Key::Down); }
		const int in = c.branch().housed();
		c.key(Key::A);						// (onto somebody, or beside the branch: nothing gets lost)
		CHECK(c.branch().housed() <= in && c.branch().rooms.size() == 5 && c.game().view() == Treehouse::Building);
		c.solve(); c.pass(2); CHECK(c.game().view() == Treehouse::Moved);
	}
	{	// files that are broken: begun again, never a crash
		const std::string good = [&] { Game c("broken", assets); c.guests({ visitor(3, 0, 0) }); c.enter(); c.key(Key::A); c.solve(); c.pass(2); c.key(Key::A); c.solve(.04, 1); return c.file(); }();
		CHECK(good.compare(0, 4, "b 0 ") == 0 && good.find("\nrun 1 0\nw ") != std::string::npos);
		const std::string ff(80, 'f');
		std::string moved = good;
		for (size_t i = 0; (i = moved.find(" 1\nw", i)) != std::string::npos; i++) moved[i - 1] = '7';	// (rooms where none can be)
		for (const std::string& bad : { std::string(), std::string("\0\xff\n\n", 4), std::string("b 0 1\n"), std::string("b 99 1\nw own 0 0 0 0 1\n"), std::string("b 0 1\nw own 0 0 0 0 1\nw own 9 0 0 0 1\nw animal 77 0 0 0 1\n"), good.substr(0, good.size() / 2),
			"run 0 0\nw " + ff + " 0 0 0 1\nw own 0 0 0 0 1\nw own 1 0 0 0 1\n", std::string("run 0 0\nw own 0 0 0 0 1\nw own 1 0 0 0 1\nw own 2 0 0 0 1\n"), std::string("run 0 -9\nw own 0 9 -99999 99999 1\nw own 1 -1 0 0 1\nw animal 0 5 99 99 1\n"),
			std::string("run 7 0\nw own 0 0 0 0 1\n"), std::string("b 0 0\nw own 0 0 0 0 1\nw own 0 0 0 0 1\nw own 0 0 0 0 1\n"), std::string("run 23 0\n") + [] { std::string s; for (int i = 0; i < 30; i++) s += "w own 1 0 0 0 1\n"; return s; }(), moved, good + good + good, std::string(100000, 'w') })
		{
			Game c("broken", assets);
			c.guests({ visitor(3, 0, 0), std::string(meet::BODY, '\xff') });
			c.put("/data/banana/aurora-tree.txt", bad);
			c.enter(); c.pass(.1); c.draw();
			if (c.game().view() == Treehouse::Tree) c.key(Key::A);
			CHECK(c.game().view() == Treehouse::Building);
			c.draw(); c.solve(); c.pass(2); CHECK(c.game().view() == Treehouse::Moved); c.draw();
			c.key(Key::B); c.pass(.5); c.draw(); CHECK(c.game().view() == Treehouse::Tree);
		}
	}
	{	// a card that takes nothing: it says so, and one can go on playing
		Game c("full", assets);
		c.enter();
		c.put("/data/banana/aurora-tree.txt.new/x", "");	// (a folder where the file would be written)
		c.key(Key::A); CHECK(c.game().view() == Treehouse::Building && !c.game().notice().empty());
		c.solve(); c.pass(2); CHECK(c.game().view() == Treehouse::Moved && c.file().empty());
	}
	{	// with a finger, without a Starfolk of one's own, in every look
		Game c("finger", assets, 0);
		c.guests({ visitor(81, 3, 1), visitor(82, 3, 9) });
		c.enter();
		const auto drag = [&](float x, float y, float x1, float y1) { c.sh->touchDown(x, y, c.now); for (int i = 1; i <= 5; i++) { c.sh->touchMove(x + (x1 - x) * i / 5, y + (y1 - y) * i / 5, c.now); c.pass(.04); if (i == 3 && x1 < 300) c.shot("drag"); } c.sh->touchUp(x1, y1, c.now); c.pass(.04, menu::Touch::Finger); };
		const auto tap = [&](float x, float y) { c.sh->touchDown(x, y, c.now); c.sh->touchUp(x, y, c.now); c.pass(.04, menu::Touch::Finger); };
		for (int i = 0; i < 3; i++) { tap(80, 430); while (!c.branch().done()) tap(440, 430); c.pass(2); CHECK(c.game().view() == Treehouse::Moved); tap(550, 430); CHECK(c.game().view() == Treehouse::Tree); }
		tap(80, 430); CHECK(c.branch().number == 3);
		const int turn = c.game().hand().turn;
		tap(420, 90); CHECK(c.game().hand().turn == ((turn + 1) & 3));		// (the first room waiting: a tap turns it)
		tap(200, 430); CHECK(c.game().hand().turn == ((turn + 2) & 3));
		tap(500, 90); CHECK(c.game().chosen() == 1); tap(320, 430); CHECK(c.game().chosen() == 2); tap(420, 90); CHECK(c.game().chosen() == 0);
		// dragged from the hand to its place: found by trying places all over the branch
		for (int i = 0; i < 4 && c.game().hand().turn != c.branch().rooms[0].answer.turn; i++) tap(420, 90);
		for (int y = 60; y < 290 && !c.branch().rooms[0].in; y += 20) for (int x = 40; x < 360 && !c.branch().rooms[0].in; x += 20) drag(420, 90, (float)x, (float)y);
		CHECK(c.branch().rooms[0].in);
		drag(420, 90, 600, 200); CHECK(!c.branch().rooms[1].in);		// (let go beside the branch: still waiting)
		for (const char* look : { "-night", "-cozy", "-clear" }) { aurora::useLook(look); c.game().stale(); c.shot(std::string("look") + look); }
		aurora::useLook("");
		tap(550, 430); CHECK(c.game().view() == Treehouse::Tree); tap(240, 430); CHECK(c.game().climbed() == 3); tap(400, 430); CHECK(c.game().climbed() == 2);
		tap(550, 430); CHECK(c.sh->page() == Shell::Games);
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
	c.guests(who); watch(c); c.enter(); c.key(Key::A);
	for (int i = 0; i < 20; i++) { while (!c.branch().done()) c.key(Key::X); c.pass(.3); c.key(Key::A); c.pass(.1); c.key(Key::A); }
	c.pass(3); now = "building"; c.pass(3); now = "keys pressed"; c.solve(.1, 1);
	now = "a tap"; c.pass(.4); now = ""; c.solve(); c.pass(2); now = "the end"; c.pass(5);
	now = ""; c.key(Key::B); c.pass(3); now = "the tree"; c.pass(3); now = "climbing"; for (int i = 0; i < 6; i++) { c.key(Key::Down); c.pass(.4); }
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
	for (int i = 0; i < 6; i++) who.push_back(visitor(30 + i * 5, 0, i));
	c.guests(who); c.enter(); c.key(Key::A);
	for (int i = 0; i < 9; i++) { while (!c.branch().done()) c.key(Key::X); c.pass(.3); c.key(Key::A); c.pass(.1); if (i < 8) c.key(Key::A); }
	c.key(Key::B); c.pass(3); c.clicks.clear();
	std::vector<unsigned char> f;
	c.frame = [&] { c.draw(); f.clear(); half(top, f); half(bottom, f); fwrite(f.data(), 1, f.size(), stdout); };
	const double from = c.now;
	size_t told = 0;
	const auto was = c.frame;
	c.frame = [&, was] { was(); for (; told < c.clicks.size(); told++) fprintf(stderr, "%.2f %s\n", c.now - from, c.clicks[told].c_str()); };
	c.pass(1.5); for (int i = 0; i < 4; i++) { c.key(Key::Down); c.pass(.6); } for (int i = 0; i < 4; i++) { c.key(Key::Up); c.pass(.35); }
	c.pass(1); c.key(Key::A); c.pass(2); c.solve(.16); c.pass(8);
	c.key(Key::A); c.pass(2.5); c.solve(.08); c.pass(8);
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
	if (!fails) printf("The Big Treehouse: all right\n");
	return fails != 0;
}
