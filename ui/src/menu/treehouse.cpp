#include "treehouse.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>
#include <sstream>
#include "media.h"
#include "pages.h"
#include "playkit.h"
#include "plaza.h"
#include "sparks.h"

namespace menu {

using namespace aurora;
using namespace playkit;
using tree::BRANCHES;
using tree::PART;

namespace {

const char* const PARTS[] = { "The low branches", "The middle", "The crown" };
enum Animal { Owl, Cat, Rabbit, Bear, Fox, Mouse, Frog, Hedgehog, ANIMALS };
const char* const ANIMAL[ANIMALS] = { "The owl", "The cat", "The rabbit", "The bear", "The fox", "The mouse", "The frog", "The hedgehog" };
const uint32_t WALL[9] = { 0xffffb3c7, 0xffffdf85, 0xffa5d5ff, 0xffc9b8ff, 0xffaee6b6, 0xffffc296, 0xff9be2dc, 0xfff1b9ec, 0xffdbdf90 };
const uint32_t WOOD = 0xff7a4b32, DARK = 0xff553124, PLANK = 0xffb67b4f;
const double ENDS = 1.3, RISE = 1.1;			// seconds until the last room is celebrated; one branch up
const float ROW_Y = 446, ROW_H = 122;
const float BOARD_X = 16, BOARD_Y = 48, BOARD_W = 358, BOARD_H = 246, HAND_X = 382, HAND_W = 242, SAY_Y = 302, SAY_H = 82;

// an animal's face, size high
void beast(Canvas& c, int kind, float x, float y, float size)
{
	if (kind == Owl) { owl(c, x, y, size * .95f, true); return; }
	static const uint32_t FUR[ANIMALS] = { 0, 0xfff0a25a, 0xffe9e2ee, 0xffa0694a, 0xffef7b3c, 0xffb3b1c4, 0xff6cc46a, 0xff8b6248 }, PALE[ANIMALS] = { 0, 0xffffe6c9, 0xffffffff, 0xffe6c3a3, 0xfffff3e6, 0xffeceaf4, 0xffd9f5c9, 0xfff3d9bb };
	const uint32_t fur = FUR[kind], pale = PALE[kind], ink = 0xff2a2030;
	const float k = c.w / W;
	buddies::Brush b(c);
	b.place(x * k, y * k, size * k, size * k);
	if (kind == Hedgehog)
	{
		for (int i = 0; i <= 26; i++) { const float a = 3.3f + i * (5.85f - 3.f) / 26 - .1f, r = i & 1 ? .52f : .4f; if (i) b.line(r * std::cos(a), .05f + r * std::sin(a)); else b.move(r * std::cos(a), .05f + r * std::sin(a)); }
		b.line(.4f, .2f).line(-.4f, .2f).fill(0xff5b3f31);
	}
	for (int s : { -1, 1 })
	{
		if (kind == Cat || kind == Fox) { b.move(s * .1f, -.3f).line(s * .36f, -.52f).line(s * .4f, -.08f).fill(fur); b.move(s * .2f, -.27f).line(s * .33f, -.41f).line(s * .35f, -.15f).fill(kind == Fox ? 0xff5a3326 : 0xffffb9b0); }
		if (kind == Rabbit) { b.oval(s * .15f, -.4f, .09f, .25f).fill(fur); b.oval(s * .15f, -.38f, .045f, .17f).fill(0xffffb9c6); }
		if (kind == Bear) { b.oval(s * .29f, -.26f, .13f, .13f).fill(fur); b.oval(s * .29f, -.26f, .07f, .07f).fill(pale); }
		if (kind == Mouse) { b.oval(s * .3f, -.24f, .18f, .18f).fill(fur); b.oval(s * .3f, -.24f, .11f, .11f).fill(0xffffc3cc); }
		if (kind == Frog) { b.oval(s * .2f, -.24f, .14f, .14f).fill(fur); }
	}
	b.oval(0, .05f, .4f, .35f).fill(kind == Hedgehog ? pale : fur);
	if (kind == Fox) for (int s : { -1, 1 }) b.move(0, .4f).bend(s * .42f, .36f, s * .39f, .06f).bend(s * .16f, .06f, 0, .4f).fill(pale);
	else if (kind != Hedgehog) b.oval(0, .19f, kind == Frog ? .3f : .2f, .15f).fill(pale);
	for (int s : { -1, 1 })
	{
		const float ex = s * (kind == Frog ? .2f : .16f), ey = kind == Frog ? -.25f : -.02f;
		if (kind == Frog) b.oval(ex, ey, .09f, .09f).fill(0xffffffff);
		b.oval(ex, ey, .05f, .06f).fill(ink);
		b.oval(ex - .015f, ey - .02f, .017f, .017f).fill(0xffffffff);
		if (kind != Fox) b.oval(s * .26f, .14f, .055f, .035f).fill(0x66ff7d8c);
	}
	if (kind != Frog) b.oval(0, .12f, .055f, .04f).fill(kind == Rabbit || kind == Mouse || kind == Cat ? 0xffff8c9c : ink);
	b.move(-.09f, .2f).bend(0, .28f, .09f, .2f).stroke(.03f, ink);
}

// and the whole of it, standing: x and y its feet
void creature(Canvas& c, int kind, float x, float y, float size, float hop, bool cheers)
{
	static const uint32_t FUR[ANIMALS] = { 0xff8a6fc4, 0xfff0a25a, 0xffe9e2ee, 0xffa0694a, 0xffef7b3c, 0xffb3b1c4, 0xff6cc46a, 0xff8b6248 };
	const float k = c.w / W;
	buddies::Brush b(c);
	const auto still = b.m;
	b.place(x * k, y * k, size * k, size * k);
	b.oval(0, 0, .3f, .05f).fill(0x40150f30);
	b.m = still;
	b.place(x * k, (y - hop) * k, size * k, size * k);
	for (int s : { -1, 1 })
	{
		b.oval(s * .13f, -.03f, .1f, .05f).fill(mix(FUR[kind], 0xff1b1350, .25f));
		b.move(s * .19f, -.33f).line(s * (cheers ? .36f : .29f), cheers ? -.5f : -.16f).stroke(.09f, FUR[kind]);
	}
	b.oval(0, -.22f, .22f, .22f).fill(FUR[kind]);
	b.oval(0, -.2f, .13f, .15f).fill(0x70ffffff);
	beast(c, kind, x, y - hop - size * .66f, size * .66f);
}

// What stands in a room: a cell of it, 1 wide and high, the floor at .9. Eight kinds of rooms
void thing(buddies::Brush& b, int kind, int i)
{
	const uint32_t dark = 0xff4a3a5e, wood = 0xffa8683f, white = 0xfffdf8f0;
	switch (kind * 2 + i % 2)
	{
	case 0: b.box(.18f, .48f, .64f, .42f, .05f).fill(0xffe9edf5); b.box(.26f, .6f, .48f, .22f, .04f).fill(dark); b.box(.3f, .3f, .34f, .18f, .05f).fill(0xffe2556a); b.box(.22f, .34f, .5f, .05f, .02f).fill(0xffb63a50); break;	// a pot on the stove
	case 1: b.box(.14f, .56f, .72f, .07f, .03f).fill(wood); b.box(.22f, .6f, .07f, .3f, .02f).fill(wood); b.box(.71f, .6f, .07f, .3f, .02f).fill(wood); b.oval(.5f, .5f, .2f, .08f).fill(white); b.oval(.45f, .45f, .07f, .08f).fill(0xffff6b5e); b.oval(.57f, .46f, .07f, .07f).fill(0xffffc53d); break;	// fruit on a table
	case 2: b.box(.08f, .4f, .1f, .5f, .03f).fill(wood); b.box(.1f, .62f, .82f, .2f, .06f).fill(0xff6f8fe8); b.box(.84f, .54f, .09f, .36f, .03f).fill(wood); b.box(.17f, .53f, .26f, .14f, .06f).fill(white); break;	// a bed
	case 3: b.box(.46f, .42f, .07f, .46f, .02f).fill(dark); b.box(.34f, .85f, .32f, .05f, .02f).fill(dark); b.move(.36f, .2f).line(.64f, .2f).line(.76f, .46f).line(.24f, .46f).fill(0xffffd25e); break;	// a lamp
	case 4: b.oval(.5f, .66f, .27f, .24f).fill(0xffe2556a); b.oval(.5f, .66f, .2f, .17f).fill(white); b.oval(.24f, .42f, .16f, .045f).fill(0xffffc53d); b.oval(.77f, .38f, .15f, .045f).fill(0xffffc53d); break;	// drums
	case 5: b.box(.46f, .14f, .08f, .46f, .02f).fill(dark); b.oval(.5f, .74f, .2f, .17f).fill(wood); b.oval(.5f, .56f, .14f, .12f).fill(wood); b.oval(.5f, .66f, .06f, .06f).fill(dark); break;	// a guitar
	case 6: b.box(.16f, .16f, .68f, .74f, .04f).fill(wood);
		for (int r = 0; r < 3; r++) { b.box(.21f, .21f + r * .23f, .58f, .19f, .02f).fill(0xff6b3f2a); for (int j = 0; j < 5; j++) b.box(.23f + j * .11f, .24f + r * .23f + (j * 7 + r) % 3 * .015f, .085f, .16f - (j * 7 + r) % 3 * .015f, .01f).fill(FEAST[(j + r * 2) % 6]); } break;	// books
	case 7: b.box(.46f, .66f, .08f, .2f, .02f).fill(dark); b.box(.32f, .85f, .36f, .05f, .02f).fill(dark); b.oval(.5f, .44f, .23f, .23f).fill(0xff5fb6f0); b.oval(.43f, .38f, .1f, .08f).fill(0xff64c97a); b.oval(.58f, .52f, .09f, .07f).fill(0xff64c97a); break;	// a globe
	case 8: for (int j = 0; j < 3; j++) { const float x = .24f + j * .26f, y = .4f + (j & 1) * .1f; b.box(x - .02f, y, .04f, .34f, .01f).fill(0xff3f9c57); for (int q = 0; q < 5; q++) b.oval(x + .07f * std::cos(q * 1.2566f), y + .07f * std::sin(q * 1.2566f), .05f, .05f).fill(FEAST[j]); b.oval(x, y, .04f, .04f).fill(0xffffe27a); }
		b.box(.1f, .72f, .8f, .18f, .05f).fill(0xffc9764a); break;	// flowers
	case 9: b.box(.34f, .66f, .32f, .24f, .05f).fill(0xffc9764a); b.oval(.5f, .42f, .13f, .27f).fill(0xff4cb06a); b.oval(.32f, .46f, .07f, .12f).fill(0xff4cb06a); b.oval(.68f, .4f, .07f, .12f).fill(0xff4cb06a); b.oval(.5f, .15f, .07f, .05f).fill(0xffff6fa5); break;	// a cactus
	case 10: b.box(.1f, .54f, .8f, .28f, .13f).fill(white); b.box(.06f, .5f, .88f, .08f, .04f).fill(0xffdfe6f2); for (int j = 0; j < 5; j++) b.oval(.24f + j * .13f, .46f - (j & 1) * .06f, .09f, .08f).fill(0xe0ffffff); b.box(.18f, .8f, .08f, .1f, .02f).fill(0xffffc53d); b.box(.74f, .8f, .08f, .1f, .02f).fill(0xffffc53d); break;	// a bath
	case 11: b.oval(.5f, .72f, .24f, .15f).fill(0xffffd23f); b.oval(.64f, .52f, .13f, .13f).fill(0xffffd23f); b.move(.74f, .5f).line(.88f, .54f).line(.74f, .58f).fill(0xffff8a3d); b.oval(.67f, .49f, .025f, .03f).fill(dark); break;	// its duck
	case 12: b.move(.5f, .6f).line(.3f, .9f).stroke(.05f, dark); b.move(.5f, .6f).line(.7f, .9f).stroke(.05f, dark); b.move(.26f, .66f).line(.74f, .32f).stroke(.17f, 0xff6a5cd8); b.move(.7f, .35f).line(.82f, .265f).stroke(.21f, 0xffffc53d); break;	// a telescope
	case 13: b.box(.16f, .2f, .68f, .5f, .04f).fill(0xff2b2a66); b.oval(.58f, .42f, .12f, .12f).fill(0xfffff0b8); for (int j = 0; j < 5; j++) b.oval(.24f + j * .13f, .28f + j * 3 % 4 * .1f, .018f, .018f).fill(0xffffffff); break;	// the night on the wall
	case 14: b.box(.2f, .2f, .6f, .33f, .06f).fill(0xff7a5be0); b.box(.27f, .25f, .46f, .23f, .03f).fill(0xff9fe8ff); b.box(.2f, .55f, .6f, .33f, .06f).fill(0xff7a5be0); b.box(.33f, .6f, .34f, .23f, .03f).fill(0xffffe08a); break;	// a console with two screens
	default: b.oval(.5f, .66f, .24f, .24f).fill(0xffff6fa5); b.move(.27f, .62f).bend(.5f, .74f, .73f, .62f).stroke(.05f, white); b.oval(.42f, .56f, .05f, .04f).fill(0xb0ffffff); break;	// a ball
	}
}

int kindOf(const Treehouse::Member& m)
{
	if (m.body.empty()) return m.animal >= 0 ? m.animal : 3 + m.own;
	unsigned h = 7;
	for (unsigned char ch : face(m.body)) h = h * 31 + ch;
	return (int)(h % 8);
}

}

Treehouse::Treehouse(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)) {}
Treehouse::~Treehouse() = default;

int Treehouse::nextBranch() const { int n = 0; while (n < BRANCHES && homes[(size_t)n].built) n++; return n; }
int Treehouse::people() const { int n = 0; for (const Home& h : homes) if (h.built) n += (int)h.who.size(); return n; }

std::string Treehouse::saved(const System& sys)
{
	std::istringstream all(slurp(sys.card() + "/aurora-tree.txt"));
	std::string l;
	std::vector<bool> has((size_t)BRANCHES + 1);
	while (std::getline(all, l)) if (int n = -1; sscanf(l.c_str(), "b %d", &n) == 1 && n >= 0 && n < BRANCHES) has[(size_t)n] = true;
	const int n = (int)(std::find(has.begin(), has.end(), false) - has.begin());
	return n >= BRANCHES ? "The tree is full" : "Branch " + std::to_string(n + 1);
}

void Treehouse::me(const std::vector<buddies::Buddy>& all)
{
	have = !all.empty();
	if (have) mine = all[0];
	fresh = false;
}

// ---- what is kept ---------------------------------------------------------------------------------------------------

static Treehouse::Member guest(const std::string& body)
{
	Treehouse::Member m;
	meet::Visitor v;
	meet::read(body, v, buddies::DANCES, buddies::NRARES);
	m.who = v.who; m.body = body; m.greeting = v.greeting; m.shape = v.dance % tree::SHAPES;
	return m;
}
// one of the tree's own (0 to 2: Starlight's folk, then the animals): on every branch they bring another room
static Treehouse::Member native(int which, int number)
{
	Treehouse::Member m;
	if (which < 3) { m.own = which; m.who = ourFolk(which); }
	else m.animal = which - 3;
	m.shape = (which * 5 + number * 7) % (number < 3 ? tree::SIMPLE : number < PART ? 9 : tree::SHAPES);
	m.greeting = which;
	return m;
}

// b <branch> <1: all alone>, then its rooms; run <branch> <how much help> for the one that is being built, then its rooms.
// A room: w <visitor> or w own <which> or w animal <which>, and <turn> <x> <y> <1: it is in>
void Treehouse::load()
{
	homes.assign((size_t)BRANCHES, Home());
	with.clear(); play = tree::Branch(); helped = 0;
	std::istringstream all(slurp(file()));
	std::string l;
	int number = -1, extra = 0;
	bool runs = false;
	std::vector<Member> crew;
	std::vector<tree::Place> places;
	std::vector<bool> in;
	const auto close = [&]
	{
		if (number < 0 || (int)crew.size() != tree::roomsOn(number)) return;
		if (!runs) { Home h; h.built = true; h.gold = extra == 1; h.who = crew; h.places = places; homes[(size_t)number] = h; return; }
		std::vector<int> shapes;
		for (const Member& m : crew) shapes.push_back(m.shape);
		tree::Branch b = tree::makeBranch(number, shapes);
		for (size_t i = 0; i < crew.size(); i++)
		{
			// (on the first branches nothing can be turned, so nobody may come in the wrong way round)
			if (in[i] && b.fits((int)i, places[i]) && (tree::turns(number) || places[i].turn == b.rooms[i].answer.turn)) { std::vector<int> out; tree::Branch t = b; if (t.put((int)i, places[i], &out) && out.empty()) b = t; }
			else b.rooms[i].at.turn = tree::turns(number) ? places[i].turn & 3 : b.rooms[i].answer.turn;
		}
		if (b.done()) return;
		with = crew; play = b; helped = std::max(0, std::min(99, extra));
	};
	while (std::getline(all, l))
	{
		std::istringstream line(l);
		std::string what, a;
		line >> what;
		if (what == "b" || what == "run")
		{
			close();
			crew.clear(); places.clear(); in.clear();
			runs = what == "run"; number = -1; extra = 0;
			int n = -1;
			if (line >> n >> extra && n >= 0 && n < BRANCHES) number = n;
		}
		if (what != "w" || number < 0 || crew.size() > (size_t)tree::MOST) continue;
		int i = -1, t = 0, x = 0, y = 0, is = 0;
		line >> a;
		if (a == "own" || a == "animal") line >> i;
		if (!(line >> t >> x >> y >> is)) continue;
		if (a == "own" && i >= 0 && i < 3) crew.push_back(native(i, number));
		else if (a == "animal" && i >= 0 && i < ANIMALS) crew.push_back(native(3 + i, number));
		else if (const std::string b = bodyOf(a); !b.empty()) crew.push_back(guest(b));
		else continue;
		places.push_back({ t & 3, std::max(-9, std::min(99, x)), std::max(-9, std::min(99, y)) });
		in.push_back(is == 1);
	}
	close();
	if (!with.empty() && !openBranch(play.number)) with.clear();
}

void Treehouse::save()
{
	const auto line = [](const Member& m, const tree::Place& p, bool in)
	{
		return "w " + (m.own >= 0 ? "own " + std::to_string(m.own) : m.animal >= 0 ? "animal " + std::to_string(m.animal) : hexOf(m.body)) + " " + std::to_string(p.turn) + " " + std::to_string(p.x) + " " + std::to_string(p.y) + (in ? " 1\n" : " 0\n");
	};
	std::string o;
	for (int n = 0; n < BRANCHES; n++)
	{
		const Home& h = homes[(size_t)n];
		if (!h.built) continue;
		o += "b " + std::to_string(n) + (h.gold ? " 1\n" : " 0\n");
		for (size_t i = 0; i < h.who.size(); i++) o += line(h.who[i], h.places[i], true);
	}
	if (running())
	{
		o += "run " + std::to_string(play.number) + " " + std::to_string(helped) + "\n";
		for (size_t i = 0; i < with.size(); i++) o += line(with[i], play.rooms[i].at, play.rooms[i].in);
	}
	const std::string next = file() + ".new";
	bool ok;
	{ std::ofstream f(next, std::ios::binary); f << o; f.flush(); ok = f.good(); }
	if (ok && !std::rename(next.c_str(), file().c_str())) return;
	std::remove(next.c_str());
	message = "The card is full or can't be written: this isn't kept";
}

const Treehouse::Home& Treehouse::made(int n)
{
	Home& h = homes[(size_t)n];
	if (h.made || !h.built) return h;
	h.made = true;
	std::vector<int> shapes;
	for (const Member& m : h.who) shapes.push_back(m.shape);
	h.branch = tree::makeBranch(n, shapes);
	for (size_t i = 0; i < h.places.size(); i++) h.branch.put((int)i, h.places[i]);
	// (places that can't be: they live where they were meant to)
	if (!h.branch.full()) for (size_t i = 0; i < h.branch.rooms.size(); i++) { h.branch.put((int)i, h.branch.rooms[i].answer); h.places[i] = h.branch.rooms[i].answer; }
	return h;
}

// ---- doing ----------------------------------------------------------------------------------------------------------

std::vector<Treehouse::Member> Treehouse::gather(int number) const
{
	const int n = tree::roomsOn(number);
	std::map<std::string, int> has;
	for (int i = 0; i < BRANCHES; i++) if (homes[(size_t)i].built && i != number) for (const Member& m : homes[(size_t)i].who) if (!m.body.empty()) has[face(m.body)]++;
	std::vector<std::string> guests;
	for (const auto& g : book) guests.push_back(g.body);
	std::stable_sort(guests.begin(), guests.end(), [&](const std::string& a, const std::string& b) { return has[face(a)] < has[face(b)]; });
	std::vector<Member> crew;
	for (const std::string& g : guests) if ((int)crew.size() < std::max(2, n - 2)) crew.push_back(guest(g));
	static const int ORDER[] = { 0, 3, 5, 1, 4, 6, 2, 7, 8, 9, 10 };
	for (int i = 0; (int)crew.size() < n; i++) crew.push_back(native(ORDER[(i + number * 3) % 11], number));
	return crew;
}

void Treehouse::open()
{
	book.clear();
	meet::Book b;
	b.load(slurp(sys.card() + "/aurora-visitors.txt"));
	for (const auto& g : b.guests()) if (!bodyOf(hexOf(g.body)).empty()) book.push_back(g);
	message.clear();
	opened = clock;
	load();
	putAt = doneAt = risesAt = -99;
	last = -1; drags = finger = false;
	houseFor.clear();
	spot = std::min(BRANCHES - 1, running() ? play.number : nextBranch());
	seenAt = (float)spot;
	go(Tree);
	if (running() && play.housed()) { go(Building); nextRoom(0); }	// (it goes on where it was)
}

void Treehouse::start(int number)
{
	with = gather(number);
	std::vector<int> shapes;
	for (const Member& m : with) shapes.push_back(m.shape);
	play = tree::makeBranch(number, shapes);
	helped = 0; last = -1; spot = number;
	putAt = doneAt = -99;
	moved = false;
	go(Building);
	choose(0);
	save();
	ring("tree-start");
}

void Treehouse::choose(int room)
{
	who = std::max(0, std::min((int)with.size() - 1, room));
	const tree::Room& r = play.rooms[(size_t)who];
	ghost = r.at;
	if (!r.in)
	{
		int w = 0;
		for (const tree::Cell& c : tree::turned(tree::shapeOf(r.shape), ghost.turn)) w = std::max(w, c.x + 1);
		ghost.x = (play.w - w) / 2; ghost.y = 0;
	}
	keep();
}

// the next room that has no place yet; if all have one, simply the next
void Treehouse::nextRoom(int from)
{
	const int n = (int)with.size();
	for (int i = 0; i < n; i++) if (!play.rooms[(size_t)((from + i) % n)].in) { choose((from + i) % n); return; }
	choose(from % n);
}

void Treehouse::keep()
{
	int w = 0, h = 0;
	for (const tree::Cell& c : tree::turned(tree::shapeOf(play.rooms[(size_t)who].shape), ghost.turn)) { w = std::max(w, c.x + 1); h = std::max(h, c.y + 1); }
	ghost.x = std::max(0, std::min(play.w - w, ghost.x));
	ghost.y = std::max(0, std::min(play.h - h, ghost.y));
}

void Treehouse::turn(int by)
{
	if (!tree::turns(play.number)) { message = "These rooms are the right way round already"; return; }
	const int t = (ghost.turn + by + 4) & 3;
	ghost.turn = t;
	if (!play.rooms[(size_t)who].in) play.rooms[(size_t)who].at.turn = t;
	keep();
	ring("tree-turn");
}

void Treehouse::put()
{
	std::vector<int> out;
	if (!play.put(who, ghost, &out)) { message = "It doesn't fit there"; ring("bump"); return; }
	last = who; putAt = clock;
	ring(play.rooms[(size_t)who].wish && play.granted(who) ? "tree-wish" : "tree-put");
	after();
	if (doneAt < 0) nextRoom(who + 1);
}

void Treehouse::after()
{
	fresh = false;
	if (play.done())
	{
		doneAt = clock;
		Home& h = homes[(size_t)play.number];
		const bool gold = !helped || (h.built && h.gold);
		h = Home();
		h.built = true; h.gold = gold; h.who = with;
		for (const tree::Room& r : play.rooms) h.places.push_back(r.at);
		deck.clear();
		for (int i = 0; i < buddies::DANCES; i++) deck.push_back(i);
		std::shuffle(deck.begin(), deck.end(), std::mt19937(std::random_device()()));
	}
	else if (play.full()) message = "All rooms fit! Now the wishes: change some places";
	save();
}

bool Treehouse::treeKey(Key k)
{
	if (k == Key::B) return false;
	int to = spot;
	if (k == Key::Up || k == Key::R) to++;
	if (k == Key::Down || k == Key::L) to--;
	if (to != spot)
	{
		if (to >= 0 && to < BRANCHES && openBranch(to)) spot = to;
		else if (to > spot && to < BRANCHES) { message = "First somebody has to live here"; ring("bump"); }
	}
	if (k != Key::A) return true;
	if (running() && play.number == spot) { go(Building); nextRoom(0); }
	else start(spot);
	return true;
}

void Treehouse::buildKey(Key k)
{
	if (k == Key::B) { spot = play.number; seenAt = (float)spot; go(Tree); return; }
	if (doneAt >= 0) { if (k == Key::A && clock - doneAt > .2) doneAt = std::min(doneAt, clock - ENDS); return; }
	if (k == Key::Left) ghost.x--;
	if (k == Key::Right) ghost.x++;
	if (k == Key::Up) ghost.y--;
	if (k == Key::Down) ghost.y++;
	keep();
	if (k == Key::R) turn(1);
	if (k == Key::L) turn(-1);
	if (k == Key::A) put();
	if (k == Key::Y) { nextRoom(who + 1); ring("tree-lift"); }
	if (k == Key::X)
	{
		const int one = play.help();
		if (one < 0) return;
		helped++;
		last = one; putAt = clock;
		ring("tree-put");
		after();
		if (doneAt < 0) nextRoom(one + 1);
	}
}

bool Treehouse::key(Key k)
{
	message.clear();
	fresh = drags = false;
	if (at == Tree) return treeKey(k);
	if (at == Building) { moved = true; buildKey(k); return true; }
	if (k == Key::A)
	{
		if (play.number + 1 < BRANCHES) { before = house; start(play.number + 1); risesAt = clock; }
		else { spot = play.number; seenAt = (float)spot; go(Tree); }
	}
	if (k == Key::X) start(play.number);
	if (k == Key::B) { spot = std::min(BRANCHES - 1, play.number + 1); seenAt = (float)play.number; go(Tree); }
	return true;
}

Treehouse::Board Treehouse::low() const
{
	const float u = std::min(50.f, std::min((BOARD_W - 18) / std::max(1, play.w), (BOARD_H - 18) / std::max(1, play.h)));
	return { BOARD_X + (BOARD_W - play.w * u) / 2, BOARD_Y + (BOARD_H - play.h * u) / 2, u };
}
Treehouse::Board Treehouse::high() const
{
	const float u = std::min(56.f, std::min(470.f / std::max(1, play.w), 236.f / std::max(1, play.h)));
	return { W / 2 - play.w * u / 2, 318 - play.h * u, u };
}

std::vector<int> Treehouse::waiting() const { std::vector<int> w; for (size_t i = 0; i < with.size(); i++) if (!play.rooms[i].in) w.push_back((int)i); return w; }

int Treehouse::handAt(float x, float y) const
{
	const int col = (int)std::floor((x - HAND_X) / (HAND_W / 3)), row = (int)std::floor((y - BOARD_Y) / (BOARD_H / 3));
	const std::vector<int> w = waiting();
	if (col < 0 || col > 2 || row < 0 || row > 2 || row * 3 + col >= (int)w.size()) return -1;
	return w[(size_t)(row * 3 + col)];
}

// A room is taken from the hand or from the tree and follows the finger; tapped only, it turns
bool Treehouse::touchDown(float x, float y)
{
	message.clear();
	fresh = drags = false;
	finger = moved = true;
	downX = fx = x; downY = fy = y;
	if (at != Building || doneAt >= 0) return true;
	const Board b = low();
	const int hx = (int)std::floor((x - b.x) / b.u), hy = (int)std::floor((y - b.y) / b.u);
	bool mine_ = false;
	for (const tree::Cell& c : play.cells(who, ghost)) mine_ |= c.x == hx && c.y == hy;
	const int there = mine_ ? who : play.at(hx, hy), waits = handAt(x, y);
	was_ = who;
	if (there >= 0)
	{
		if (there != who) choose(there);
		grabX = (x - b.x) / b.u - ghost.x; grabY = (y - b.y) / b.u - ghost.y;
		took = true;
	}
	else if (waits >= 0)
	{
		if (waits != who) choose(waits);
		float w = 0, h = 0;
		for (const tree::Cell& c : tree::turned(tree::shapeOf(play.rooms[(size_t)who].shape), ghost.turn)) { w = std::max(w, c.x + 1.f); h = std::max(h, c.y + 1.f); }
		grabX = w / 2; grabY = h / 2;
		took = true;
	}
	else took = false;
	return true;
}

void Treehouse::touchMove(float x, float y)
{
	if (!finger) return;
	fx = x; fy = y;
	if (at != Building || !took || doneAt >= 0) return;
	if (!drags && std::fabs(x - downX) + std::fabs(y - downY) > 12) { drags = true; ring("tree-lift"); }
	if (!drags) return;
	fresh = false;
	const Board b = low();
	ghost.x = (int)std::lround((x - b.x) / b.u - grabX); ghost.y = (int)std::lround((y - b.y) / b.u - grabY);
}

bool Treehouse::touchUp(float x, float y)
{
	if (!finger) return true;
	finger = false;
	fresh = false;
	if (at == Tree)
	{
		if (const int b = hit(FOUR, 4, x, y); b >= 0) return key(b == 0 ? Key::A : b == 1 ? Key::Up : b == 2 ? Key::Down : Key::B);
		return true;
	}
	if (at == Moved)
	{
		if (const int b = hit(THREE, 3, x, y); b >= 0) key(b == 0 ? Key::A : b == 1 ? Key::X : Key::B);
		return true;
	}
	if (drags)
	{
		drags = false;
		if (play.fits(who, ghost)) put();
		else choose(who);				// (let go beside the branch: back where it was)
		return true;
	}
	if (const int b = hit(FIVE, 5, x, y); b >= 0) { key(b == 0 ? Key::A : b == 1 ? Key::R : b == 2 ? Key::Y : b == 3 ? Key::X : Key::B); return true; }
	if (doneAt >= 0) return true;
	if (took) { if (who == was_ && tree::turns(play.number)) turn(1); return true; }
	const Board b = low();
	const int hx = (int)std::floor((x - b.x) / b.u), hy = (int)std::floor((y - b.y) / b.u);
	if (hx >= 0 && hy >= 0 && hx < play.w && hy < play.h) { ghost.x = hx; ghost.y = hy; keep(); }
	return true;
}

bool Treehouse::tick(double now)
{
	if (clock == 0) since = now;
	const double dt = std::min(.1, std::max(0., now - clock));
	clock = now;
	if (at == Tree) seenAt += (spot - seenAt) * (1 - (float)std::exp(-6 * dt));
	if (at == Building && doneAt >= 0 && now - doneAt >= ENDS) { go(Moved); ring(play.number % PART == PART - 1 ? "tree-cheer" : "tree-win"); }
	return true;
}

// ---- how it looks ---------------------------------------------------------------------------------------------------

std::string Treehouse::tip() const
{
	if (at != Building || play.housed()) return "";
	switch (play.number)
	{
	case 0: return "Fill the whole branch with our rooms!";
	case 3: return "From here on you can turn us: press R!";
	case PART: return "Some of us have a wish. Look at the signs!";
	case 2 * PART: case 2 * PART + 1: return play.nests() ? "Nests stay where they are: birds live there!" : "";
	default: return "";
	}
}

void Treehouse::portrait(Canvas& c, const Member& m, float x, float y, float size)
{
	if (m.animal >= 0) { beast(c, m.animal, x, y, size * .92f); return; }
	// (a new face takes its time: one in a picture, the others a moment later)
	if (buddies::drawPortrait(c, m.who, x - size / 2, y - size / 2, size, paints > 0)) return;
	Pen p(c);
	ringOf(p, x, y, size * .3f, 0x60ffffff, 0, 0);
	paints--;
	fresh = false;
}

// how high above the ground the sky is: 0 the first branch, 23 the last
void Treehouse::sky(Canvas& c, float height)
{
	static const uint32_t HIGH[] = { 0xff63b7ef, 0xff4a8de0, 0xff7a6ad8, 0xff2c2a72 }, LOW[] = { 0xffd8f3e0, 0xfffff0c4, 0xffffc7a8, 0xffb184d8 };
	const float at_ = std::max(0.f, std::min(2.999f, height / (BRANCHES - 1) * 3)), f = at_ - std::floor(at_);
	const int i = (int)at_;
	const uint32_t high = mix(HIGH[i], HIGH[i + 1], f), low_ = mix(LOW[i], LOW[i + 1], f);
	for (int y = 0; y < c.h; y++) std::fill_n(&c.px[(size_t)y * c.w], c.w, mix(high, low_, std::pow((float)y / c.h, 1.2f)));
	Pen p(c);
	if (height > 15) for (int i_ = 0; i_ < 50; i_++) ringOf(p, chance(i_, 60) * W, chance(i_, 61) * 260, .8f + 1.2f * chance(i_, 62), faded(0xffffffff, (height - 15) / 9 * (.3f + .6f * chance(i_, 63))), 0, 0);
	// clouds, that stay behind as one climbs
	for (int i_ = 0; i_ < 7; i_++)
	{
		const float y = std::fmod(60 + i_ * 97 + height * 46, 640.f) - 80, x = 40 + 560 * chance(i_, 64), w = 70 + 60 * chance(i_, 65);
		const uint32_t white = faded(0xffffffff, .55f);
		p.box(x - w / 2, y, w, w * .3f, w * .15f, white); ringOf(p, x - w * .12f, y, w * .2f, white, 0, 0); ringOf(p, x + w * .16f, y + 2, w * .15f, white, 0, 0);
	}
}

// One room, its cells on the board: walls, a floor, what stands in it and who lives there. fine: with a roof
void Treehouse::room(Canvas& c, const tree::Shape& cells, const Board& b, int color, const Member& m, bool fine)
{
	Pen p(c);
	const float k = c.w / W, u = b.u, thick = std::max(1.4f, u * .06f);
	const uint32_t wall = WALL[color % 9], edge = mix(wall, 0xff3b2350, .55f);
	const auto has = [&](int x, int y) { return std::find(cells.begin(), cells.end(), tree::Cell{ x, y }) != cells.end(); };
	for (const tree::Cell& q : cells)
	{
		const float x = b.x + q.x * u, y = b.y + q.y * u;
		p.box(x, y, u + .6f, u + .6f, 0, wall);
		if (fine && !has(q.x, q.y - 1)) p.box(x, y, u, u * .2f, 0, mix(wall, 0xffffffff, .35f));
		if (!has(q.x, q.y + 1)) p.box(x, y + u * .88f, u + .6f, u * .12f, 0, mix(PLANK, wall, .2f));
	}
	// the lowest of its cells is where they live, the others are furnished
	size_t home = 0;
	for (size_t i = 0; i < cells.size(); i++) if (cells[i].y >= cells[home].y) home = i;
	if (cells[home].x > 0 && has(cells[home].x - 1, cells[home].y)) home--;
	const int kind = kindOf(m);
	int n = 0;
	for (size_t i = 0; i < cells.size(); i++)
	{
		const float x = b.x + cells[i].x * u, y = b.y + cells[i].y * u;
		if (i == home) { portrait(c, m, x + u / 2, y + u * .5f, u * .9f); continue; }
		buddies::Brush brush(c);
		brush.place(x * k, y * k, u * k, u * k);
		if (!fine && u < 13) { n++; continue; }
		thing(brush, kind, n++);
	}
	for (const tree::Cell& q : cells)
	{
		const float x = b.x + q.x * u, y = b.y + q.y * u;
		if (!has(q.x - 1, q.y)) p.box(x, y, thick, u, 0, edge);
		if (!has(q.x + 1, q.y)) p.box(x + u - thick, y, thick, u, 0, edge);
		if (!has(q.x, q.y - 1)) p.box(x, y, u, thick, 0, edge);
		if (!has(q.x, q.y + 1)) p.box(x, y + u - thick, u, thick, 0, edge);
	}
}

// the sign of a wish; it gets a green rim once it has come true
void Treehouse::wish(Canvas& c, const tree::Branch& b, const std::vector<Member>& w, int one, float x, float y, float r)
{
	const tree::Room& q = b.rooms[(size_t)one];
	if (q.wish == tree::None) return;
	Pen p(c);
	const float k = c.w / W;
	const bool ok = b.granted(one);
	ringOf(p, x, y, r, 0xffffffff, r * .18f, ok ? 0xff2fae52 : q.in ? 0xffe2455b : 0xff8b82b8);
	buddies::Brush d(c);
	d.place(x * k, y * k, r * k, r * k);
	if (q.wish == tree::Sun)
	{
		for (int i = 0; i < 8; i++) d.move(.42f * std::cos(i * .785f), .42f * std::sin(i * .785f)).line(.64f * std::cos(i * .785f), .64f * std::sin(i * .785f)).stroke(.13f, 0xffffab2e);
		d.oval(0, 0, .32f, .32f).fill(0xffffc53d);
	}
	if (q.wish == tree::Shade)	// (a mushroom: the lowest floor)
	{
		d.box(-.14f, -.05f, .28f, .55f, .1f).fill(0xffefe0cc);
		d.move(-.55f, .08f).curve(-.5f, -.68f, .5f, -.68f, .55f, .08f).fill(0xffe2556a);
		for (int s : { -1, 0, 1 }) d.oval(s * .26f, s ? -.12f : -.3f, .08f, .08f).fill(0xffffffff);
	}
	if (q.wish == tree::Friend) portrait(c, w[(size_t)q.with], x, y, r * 1.55f);
}

// The sky, the trunk, the branch and its leaves; then the rooms on it
void Treehouse::scene(const Canvas& c)
{
	const int n = play.number;
	std::string want = std::to_string(n) + "x" + std::to_string(c.w);
	for (const tree::Room& r : play.rooms) want += "," + std::to_string(r.shape);
	const Board b = high();
	const float k = c.w / W;
	if (glow.empty()) glow = makeLight((int)(150 * k), (int)(150 * k), 0xffffdf7a, 0);
	const float wide = play.w * b.u, high_ = play.h * b.u;
	if (want != backFor)
	{
		backFor = want; houseFor.clear();
		Canvas m(c.w, c.h);
		sky(m, (float)n);
		buddies::Brush d(m);
		Pen p(m);
		// the trunk goes on up, but at the last branch
		const float thick = 96 - n * 2.2f;
		const float upTo = n == BRANCHES - 1 ? 318 - high_ * .6f : -20;
		d.move((W / 2 - thick * .62f) * k, 500 * k).line((W / 2 - thick / 2) * k, upTo * k).line((W / 2 + thick / 2) * k, upTo * k).line((W / 2 + thick * .62f) * k, 500 * k).fill(WOOD);
		for (int i = 0; i < 7; i++) d.move((W / 2 + (chance(i, 70) - .5f) * thick * .8f) * k, (40 + i * 66) * k).line((W / 2 + (chance(i, 70) - .5f) * thick * .8f + 2) * k, (74 + i * 66) * k).stroke(3 * k, DARK);
		// leaves behind everything that will be built, lighter towards the sun
		static const uint32_t LEAF[3][3] = { { 0xff2f8a55, 0xff3fa463, 0xff62bf74 }, { 0xff4f8f3e, 0xff74a945, 0xffa2c455 }, { 0xff3b6f86, 0xff4f8f98, 0xff7fb3a6 } };
		for (int layer = 0; layer < 3; layer++)
			for (int y = 0; y < play.h; y++) for (int x = 0; x < play.w; x++)
			{
				if (!play.free(x, y)) continue;
				const int i = y * 16 + x + layer * 131;
				const float r = b.u * (1.02f - layer * .16f) * (.85f + .3f * chance(i, 71));
				ringOf(p, b.x + (x + .5f) * b.u + (chance(i, 72) - .5f) * b.u * .7f - layer * 5, b.y + (y + .5f) * b.u + (chance(i, 73) - .5f) * b.u * .7f - layer * 7, r, LEAF[n / PART][layer], 0, 0);
			}
		// the branch they stand on, and ropes from it
		const float left = b.x - 26, right = b.x + wide + 26;
		d.move(left * k, 325 * k).bend(W / 2 * k, 318 * k, right * k, 325 * k).stroke(17 * k, WOOD);
		d.move((W / 2 - thick * .5f) * k, 400 * k).bend((W / 2 - thick * .5f) * k, 340 * k, (left + 36) * k, 326 * k).stroke(13 * k, WOOD);
		d.move((W / 2 + thick * .5f) * k, 400 * k).bend((W / 2 + thick * .5f) * k, 340 * k, (right - 36) * k, 326 * k).stroke(13 * k, WOOD);
		// what they wait on: the meadow, higher up a platform of planks
		if (n == 0) { d.move(-10 * k, 500 * k).line(-10 * k, 424 * k).bend(W / 2 * k, 392 * k, 650 * k, 424 * k).line(650 * k, 500 * k).fill(0xff6cc46a); for (int i = 0; i < 16; i++) ringOf(p, 20 + i * 40, 436 + 34 * chance(i, 74), 4, FEAST[i % 6], 1.5f, 0xffffffff); }
		else
		{
			p.box(-20, 418, W + 40, 90, 0, PLANK);
			p.box(-20, 418, W + 40, 6, 0, mix(PLANK, 0xffffffff, .3f));
			for (int i = 0; i < 9; i++) p.box(20 + i * 78 - n % 3 * 12, 424, 3, 70, 0, mix(PLANK, DARK, .45f));
		}
		back.w = c.w; back.h = c.h; back.px = std::move(m.px);
	}
	want.clear();
	for (const tree::Room& r : play.rooms) want += r.in ? std::to_string(r.at.x) + "." + std::to_string(r.at.y) + "." + std::to_string(r.at.turn) + "," : "-";
	if (want == houseFor) return;
	houseFor = want;
	Canvas m(c.w, c.h);
	std::copy(back.px.begin(), back.px.end(), m.px.begin());
	Pen p(m);
	buddies::Brush d(m);
	for (int y = 0; y < play.h; y++) for (int x = 0; x < play.w; x++)
	{
		const float px = b.x + x * b.u, py = b.y + y * b.u;
		if (play.free(x, y)) { p.box(px + 1, py + 1, b.u - 2, b.u - 2, 6, 0xb8432b20, 2, 0x90ffe9c4); continue; }
		bool under = false;
		for (int v = 0; v < y; v++) under |= play.free(x, v);
		if (!under) continue;
		// a nest, with a bird in it
		d.place(px * k, py * k, b.u * k, b.u * k);
		d.oval(.5f, .48f, .17f, .18f).fill(0xff5fb6f0); d.oval(.45f, .42f, .03f, .04f).fill(0xff1c1626); d.move(.33f, .44f).line(.2f, .49f).line(.33f, .53f).fill(0xffffb347);
		d.move(.12f, .58f).line(.88f, .58f).bend(.8f, .92f, .5f, .92f).bend(.2f, .92f, .12f, .58f).fill(0xff9a6b43);
		d.m = buddies::Brush::Matrix();
	}
	paints = 99;
	const bool f = fresh;
	for (size_t i = 0; i < play.rooms.size(); i++) if (play.rooms[i].in) room(m, play.cells((int)i, play.rooms[i].at), b, (int)i, with[i], true);
	fresh = f;
	// roofs on what looks up into the leaves
	for (int x = 0; x < play.w; x++) for (int y = 0; y < play.h; y++)
	{
		const int one = play.at(x, y);
		if (one < 0 || (y && play.free(x, y - 1))) continue;
		const float px = b.x + x * b.u, py = b.y + y * b.u;
		const bool l = play.at(x - 1, y) == one && !play.free(x - 1, y - 1), r = play.at(x + 1, y) == one && !play.free(x + 1, y - 1);
		const float h = b.u * .3f;
		const uint32_t tile = mix(WALL[one % 9], 0xffb8323f, .55f);
		d.move((px - (l ? 0 : 5)) * k, (py + 2) * k).line((px + (l ? 0 : b.u * .28f)) * k, (py - h) * k).line((px + b.u - (r ? 0 : b.u * .28f)) * k, (py - h) * k).line((px + b.u + (r ? 0 : 5)) * k, (py + 2) * k).fill(tile);
	}
	house.w = c.w; house.h = c.h; house.px = std::move(m.px);
}

void Treehouse::drawBranch(Canvas& c)
{
	scene(c);
	const float k = c.w / W;
	const double t = clock - since;
	const float up = clamp01((float)((clock - risesAt) / RISE));
	if (up < 1 && !before.empty() && before.px.size() == house.px.size())
	{
		// one branch up: the old one goes down, the new one comes from above
		const int off = std::min(c.h, (int)(c.h * gentle(up)));
		std::copy_n(house.px.begin() + (long)(c.h - off) * c.w, (long)off * c.w, c.px.begin());
		std::copy_n(before.px.begin(), (long)(c.h - off) * c.w, c.px.begin() + (long)off * c.w);
		return;
	}
	std::copy(house.px.begin(), house.px.end(), c.px.begin());
	Pen p(c);
	const Board b = high();
	const bool over = at == Moved || doneAt >= 0;
	// what is alive in the rooms: notes from the music, steam from the pots; lights in all of them in the end
	for (size_t i = 0; i < play.rooms.size(); i++)
	{
		if (!play.rooms[i].in) continue;
		const tree::Shape s = play.cells((int)i, play.rooms[i].at);
		const float x = b.x + (s[0].x + .5f) * b.u, y = b.y + (s[0].y + .5f) * b.u;
		const int kind = kindOf(with[i]);
		if (over) shine(c, glow, x, y, b.u / 60, .5f + .25f * (float)std::sin(clock * 3 + i * 2));
		const float f = (float)std::fmod(clock * .4 + i * .37, 1.);
		if (kind == 2)
		{
			buddies::Brush d(c);
			d.place((x + 10 * std::sin(f * 7)) * k, (y - 14 - 34 * f) * k, 16 * k, 16 * k);
			const uint32_t ink = faded(0xffffffff, 1 - f);
			d.oval(-.15f, .3f, .2f, .15f).fill(ink); d.box(-.02f, -.5f, .09f, .8f, .02f).fill(ink); d.box(-.02f, -.5f, .4f, .15f, .03f).fill(ink);
		}
		if (kind == 0) ringOf(p, x + 5 * std::sin(f * 6), y - 10 - 30 * f, 3 + 6 * f, faded(0xffffffff, .6f * (1 - f)), 0, 0);
	}
	if (last >= 0 && at == Building)
	{
		const tree::Shape s = play.cells(last, play.rooms[(size_t)last].at);
		if (play.rooms[(size_t)last].in) for (const tree::Cell& q : s) burst(c, b.x + (q.x + .5f) * b.u, b.y + (q.y + .5f) * b.u, (float)(clock - putAt), 5, b.u * 1.1f, 0xff9be27a);
	}
	// where the room in the hand would go
	if (at == Building && !over)
	{
		const bool ok = play.fits(who, ghost);
		const float swing = 2.5f * (float)std::sin(clock * 4);
		for (const tree::Cell& q : play.cells(who, ghost)) if (q.y >= 0) p.box(b.x + q.x * b.u + 3, b.y + q.y * b.u + 3 - 4 + swing, b.u - 6, b.u - 6, 7, faded(WALL[who % 9], ok ? .82f : .5f), 3, ok ? 0xffffffff : 0xffe2455b);
		portrait(c, with[(size_t)who], b.x + (play.cells(who, ghost)[0].x + .5f) * b.u, b.y + (play.cells(who, ghost)[0].y + .5f) * b.u - 4 + swing, b.u * .8f);
	}
	// who still waits, with yours at the left; in the end all of them dance
	std::vector<int> row = over ? std::vector<int>() : waiting();
	if (over) for (size_t i = 0; i < with.size(); i++) row.push_back((int)i);
	if (row.size() > 5)
	{
		const long here = std::find(row.begin(), row.end(), who) - row.begin(), from = over ? 0 : std::max(0L, std::min((long)row.size() - 5, here - 2));
		row = std::vector<int>(row.begin() + from, row.begin() + from + 5);
	}
	if (have) row.insert(row.begin(), -1);
	const int n = (int)row.size();
	const float step = std::min(108.f, 590.f / std::max(1, n));
	const double beat = std::max(0., (clock - opened) * 96 / 60 - std::ceil((since - opened) * 96 / 60));
	std::vector<buddies::Dancer> all;
	for (int i = 0; i < n; i++)
	{
		const int m = row[(size_t)i];
		float x = W / 2 + (i - (n - 1) / 2.f) * step;
		if (m >= 0 && with[(size_t)m].animal >= 0)
		{
			const float hop = over ? 22 * std::fabs(std::sin((float)clock * 5 + i)) : m == who ? 9 * std::fabs(std::sin((float)clock * 4)) : 0;
			creature(c, with[(size_t)m].animal, x, ROW_Y, 86, hop, over || m == who);
			continue;
		}
		buddies::Move q;
		q.bob = 2 * (float)std::sin(clock * 2 + i * 1.9);
		if (at == Moved) q = buddies::partyMove(deck, i, -1, "", beat, x);
		else if (over) { q.was = q.pose = { buddies::Hand::Up, buddies::Hand::Up }; q.hop = 26 * std::fabs(std::sin((float)clock * 5 + i)); q.mood = buddies::Mood::Laugh; }
		else if (m >= 0 && m == who) { q.hop = 8 * std::fabs(std::sin((float)clock * 4)); q.mood = buddies::Mood::Happy; q.was = q.pose = { buddies::Hand::Down, buddies::Hand::High }; }
		else if (m < 0 && clock - putAt < 1.2) { q.was = q.pose = { buddies::Hand::Clap, buddies::Hand::Clap }; q.mood = buddies::Mood::Laugh; }
		else q.look = .25f * (float)std::sin(clock * .7 + i * 2);
		q.blink = std::fmod(clock + i * 1.37, 3.9) < .13;
		q.time = (float)std::fmod(clock, 600.) + i;
		all.push_back({ m < 0 ? &mine : &with[(size_t)m].who, x, ROW_Y, ROW_H, q });
	}
	if (!all.empty()) buddies::drawBuddies(c, all);
	// a leaf now and then
	for (int i = 0; i < 6; i++)
	{
		const float f = (float)std::fmod(clock * .09 + i * .173, 1.);
		buddies::Brush d(c);
		d.place((60 + i * 104 + 26 * std::sin(f * 14 + i)) * k, (-10 + 430 * f) * k, 7 * k, 7 * k, std::sin(f * 11 + i));
		d.oval(0, 0, 1, .5f).fill(play.number < 2 * PART ? 0xc08fd36b : 0xc0f3e3a0);
	}
	if (at == Moved)
	{
		const bool part = play.number % PART == PART - 1;
		if (part) confetti(c, (float)t, 3, 70);
		for (int i = 0; i < (part ? 6 : 3); i++) burst(c, 80 + 480 * chance(i, 40), 90 + 110 * chance(i, 41), (float)(t - .2 - i * .45), 14, 110);
		const std::string big = part ? play.number == BRANCHES - 1 ? "The whole tree is full of friends!" : std::string(PARTS[play.number / PART]) + " are full!" : "";
		if (part)
		{
			const float wide = art->width(art->heavy, big, (int)(28 * k + .5f)) / k + 60, y = -60 + 112 * spring((float)t / 1.1f);
			p.box((W - wide) / 2, y, wide, 56, 28, CARD, 4, 0xffffc53d);
			art->text(c, art->heavy, big, W / 2, y + 9, 28, INK, 1);
		}
	}
}

// The whole tree, as far as it has grown. seenAt: the branch in the middle
void Treehouse::drawTree(Canvas& c)
{
	sky(c, seenAt);
	const float k = c.w / W, rise = 128;
	Pen p(c);
	buddies::Brush d(c);
	const auto yOf = [&](float n) { return 300 + (seenAt - n) * rise; };
	const int top = std::min(BRANCHES - 1, nextBranch());
	const float ground = yOf(-.9f), tip_ = yOf(top + .75f);
	// the trunk gets thinner towards the top
	const auto thick = [&](float y) { return std::max(16.f, 74 - (seenAt + (300 - y) / rise) * 2.1f); };
	const float a = std::max(-20.f, tip_), e = std::min(500.f, ground + 30);
	if (e > a) d.move((W / 2 - thick(e) / 2) * k, e * k).line((W / 2 - thick(a) / 2) * k, a * k).line((W / 2 + thick(a) / 2) * k, a * k).line((W / 2 + thick(e) / 2) * k, e * k).fill(WOOD);
	// its top, in the colours of the part it has grown into
	static const uint32_t LEAF[][2] = { { 0xff3fa463, 0xff62bf74 }, { 0xff74a945, 0xffa2c455 }, { 0xff4f8f98, 0xff7fb3a6 } };
	static const float CROWN[][3] = { { -62, 14, 34 }, { 62, 14, 34 }, { -34, -16, 40 }, { 36, -14, 40 }, { 0, -34, 42 }, { 0, 10, 40 } };
	for (int i = 0; i < 6; i++) ringOf(p, W / 2 + CROWN[i][0], tip_ + CROWN[i][1], CROWN[i][2], LEAF[top / PART][i / 2 & 1], 0, 0);
	if (ground < 520) { d.move(-10 * k, 700 * k).line(-10 * k, (ground + 14) * k).bend(W / 2 * k, (ground - 18) * k, 650 * k, (ground + 14) * k).line(650 * k, 700 * k).fill(0xff6cc46a); }
	for (int n = std::max(0, (int)seenAt - 3); n <= std::min(top, (int)seenAt + 3); n++)
	{
		const float y = yOf((float)n);
		if (y < -30 || y > 640) continue;
		const int side = n & 1 ? 1 : -1;
		const Home& h = made(n);
		const float mid = W / 2 + side * 152;
		d.move(W / 2 * k, (y + 26) * k).bend((W / 2 + side * 50) * k, (y + 8) * k, (mid + side * 92) * k, (y + 5) * k).stroke(11 * k, WOOD);
		if (h.built)
		{
			const tree::Branch& b = h.branch;
			const float u = std::min(25.f, std::min(210.f / b.w, 122.f / b.h));
			const Board s = { mid - b.w * u / 2, y - b.h * u, u };
			for (int v = 0; v < b.h; v++) for (int x = 0; x < b.w; x++) if (b.free(x, v) && (!b.free(x - 1, v) || !b.free(x + 1, v) || !b.free(x, v - 1))) ringOf(p, s.x + (x + .5f) * u, s.y + (v + .4f) * u, u * .85f, LEAF[n / PART][0], 0, 0);
			for (size_t i = 0; i < b.rooms.size(); i++) room(c, b.cells((int)i, b.rooms[i].at), s, (int)i, h.who[i], false);
		}
		else for (int i = 0; i < 5; i++) ringOf(p, mid + (i - 2) * 30, y - 10 - (i & 1) * 10, 21, LEAF[n / PART][i & 1], 0, 0);
		// its number, and a star
		const bool here = n == spot;
		const float bx = mid + side * 108, r = here ? 19 : 15;
		ringOf(p, bx, y - 4, r, here ? ACCENT : CARD, 2.5f, here ? 0xffffffff : EDGE);
		art->text(c, art->heavy, std::to_string(n + 1), bx, y - 4 - (here ? 14 : 12), here ? 20 : 17, here ? ON_ACCENT : INK, 1);
		if (h.built) star(c, bx, y - 34, 11, 0, h.gold ? 0xffffc53d : 0xffdfe3ee);
	}
}

void Treehouse::drawTop(Canvas& c, const Status& s)
{
	paints = 1;
	if (at == Tree) drawTree(c); else drawBranch(c);
	if ((at == Tree ? seenAt : play.number) > 13) { const Pale night; art->status(c, s); } else art->status(c, s);
	if (at == Tree)
	{
		Pen p(c);
		p.box(W / 2 - 140, 50, 280, 40, 20, CARD, 2, EDGE);
		art->text(c, art->heavy, "Big Treehouse", W / 2, 56, 22, INK, 1);
	}
	if (const std::string line = s.notice.empty() ? message : s.notice; !line.empty()) art->news(c, line);
}

void Treehouse::drawLowTree(Canvas& c)
{
	Pen p(c);
	const Home& h = homes[(size_t)spot];
	const bool goes = running() && play.number == spot;
	art->text(c, art->heavy, "Branch " + std::to_string(spot + 1), 24, 12, 24, INK);
	art->text(c, art->bold, PARTS[spot / PART], W - 24, 16, 19, SUB, 2);
	p.box(16, 48, W - 32, 332, 28, CARD, 2, EDGE);
	const std::vector<Member> who_ = h.built ? h.who : goes ? with : gather(spot);
	art->text(c, art->heavy, h.built ? "Who lives here" : goes ? "They are moving in" : "Who would like to move in", W / 2, 62, 23, INK, 1);
	const int n = (int)who_.size(), across = n > 5 ? (n + 1) / 2 : n;
	const float size = n > 5 ? 92 : 104, step = n > 5 ? 116 : 114;
	for (int i = 0; i < n; i++)
	{
		const int row = i / across, many = row ? n - across : across;
		const float x = W / 2 + (i % across - (many - 1) / 2.f) * step, y = n > 5 ? 148 + row * 104.f : 184;
		p.box(x - size / 2 - 3, y - size / 2, size + 6, size, 20, faded(WALL[i % 9], .5f));
		paints = 1;
		portrait(c, who_[(size_t)i], x, y, size * .9f);
	}
	const int all = people(), done = nextBranch();
	art->text(c, art->bold, all ? std::to_string(all) + " rooms in your tree, " + std::to_string(done) + " of " + std::to_string(BRANCHES) + " branches" : "Nobody lives in your tree yet", W / 2, 326, 19, SUB, 1);
	if (h.built) art->text(c, art->bold, h.gold ? "A golden star: built without any help" : "Build it again without help for a golden star", W / 2, 350, 15, SUB, 1);
	button(*art, c, FOUR[0].x, FOUR[0].w, "A", RED, goes ? "Go on" : h.built ? "Again" : "Build");
	button(*art, c, FOUR[1].x, FOUR[1].w, "R", 0xff6a6c84, "Up");
	button(*art, c, FOUR[2].x, FOUR[2].w, "L", 0xff6a6c84, "Down");
	button(*art, c, FOUR[3].x, FOUR[3].w, "B", AMBER, "Back");
}

void Treehouse::drawBoard(Canvas& c)
{
	Pen p(c);
	const float k = c.w / W;
	const int n = (int)with.size();
	art->text(c, art->heavy, "Branch " + std::to_string(play.number + 1), 24, 12, 23, INK);
	art->text(c, art->bold, PARTS[play.number / PART], 24 + art->width(art->heavy, "Branch " + std::to_string(play.number + 1), (int)(23 * k + .5f)) / k + 12, 15, 19, SUB);
	art->text(c, art->bold, std::to_string(play.housed()) + " of " + std::to_string(n) + " rooms", W - 56, 15, 19, SUB, 2);
	star(c, W - 36, 27, 12, 0, helped ? TRACK : 0xffffc53d);	// (golden as long as nobody helped)

	p.box(BOARD_X, BOARD_Y, BOARD_W, BOARD_H, 24, 0xff2c6b50, 2, EDGE);
	const Board b = low();
	for (int y = 0; y < play.h; y++) for (int x = 0; x < play.w; x++)
		if (play.free(x, y)) p.box(b.x + x * b.u + 1, b.y + y * b.u + 1, b.u - 2, b.u - 2, 6, 0xff7fae8a, 1.5f, 0xffc4e2c6);
		else
		{
			bool under = false;
			for (int v = 0; v < y; v++) under |= play.free(x, v);
			if (!under) continue;
			buddies::Brush d(c);
			d.place((b.x + x * b.u) * k, (b.y + y * b.u) * k, b.u * k, b.u * k);
			d.oval(.5f, .46f, .17f, .18f).fill(0xff5fb6f0); d.move(.33f, .42f).line(.2f, .47f).line(.33f, .51f).fill(0xffffb347);
			d.move(.12f, .56f).line(.88f, .56f).bend(.8f, .92f, .5f, .92f).bend(.2f, .92f, .12f, .56f).fill(0xff9a6b43);
		}
	const bool holds = doneAt < 0;
	for (int i = 0; i < n; i++)
	{
		const tree::Room& r = play.rooms[(size_t)i];
		if (!r.in) continue;
		const tree::Shape s = play.cells(i, r.at);
		room(c, s, b, i, with[(size_t)i], true);
		if (holds && i == who) for (const tree::Cell& q : s) p.box(b.x + q.x * b.u, b.y + q.y * b.u, b.u, b.u, 0, 0x90ffffff);	// (it has been picked up)
	}
	for (int i = 0; i < n; i++) if (play.rooms[(size_t)i].in && !(holds && i == who)) { const tree::Cell q = play.cells(i, play.rooms[(size_t)i].at)[0]; wish(c, play, with, i, b.x + q.x * b.u + 11, b.y + q.y * b.u + 11, 11); }

	const std::vector<int> w = waiting();
	p.box(HAND_X, BOARD_Y, HAND_W, BOARD_H, 24, CARD, 2, EDGE);
	if (w.empty()) { float y = BOARD_Y + 90; for (const char* l : { "Everybody has", "a place!" }) { art->text(c, art->heavy, l, HAND_X + HAND_W / 2, y, 21, SUB, 1); y += 28; } }
	for (size_t j = 0; j < w.size(); j++)
	{
		const float cw = HAND_W / 3, ch = BOARD_H / 3, x = HAND_X + j % 3 * cw, y = BOARD_Y + j / 3 * ch;
		const int i = w[j];
		if (i == who) p.box(x + 4, y + 4, cw - 8, ch - 8, 16, PICK, 3, ACCENT);
		const tree::Shape s = tree::turned(tree::shapeOf(play.rooms[(size_t)i].shape), i == who ? ghost.turn : play.rooms[(size_t)i].at.turn);
		int sw = 0, sh = 0;
		for (const tree::Cell& q : s) { sw = std::max(sw, q.x + 1); sh = std::max(sh, q.y + 1); }
		const float u = 14, ox = x + cw - 13 - u * 1.5f - sw * u / 2, oy = y + ch / 2 - sh * u / 2 + 8;
		for (const tree::Cell& q : s) p.box(ox + q.x * u, oy + q.y * u, u - 1, u - 1, 3, WALL[i % 9], 1.2f, mix(WALL[i % 9], 0xff3b2350, .55f));
		paints = 1;
		portrait(c, with[(size_t)i], x + 23, y + 24, 32);
		wish(c, play, with, i, x + 20, y + 58, 11);
	}

	// the one whose room it is, and what they say
	const Member& m = with[(size_t)who];
	const tree::Room& r = play.rooms[(size_t)who];
	p.box(16, SAY_Y, W - 32, SAY_H, 22, CARD, 2, EDGE);
	p.box(26, SAY_Y + 7, 68, 68, 18, WALL[who % 9]);
	paints = 1;
	portrait(c, m, 60, SAY_Y + 41, 62);
	art->text(c, art->bold, m.animal >= 0 ? ANIMAL[m.animal] : m.own >= 0 ? m.who.name : "A visitor", 110, SAY_Y + 13, 16, SUB);
	const std::string hint = doneAt < 0 && (!r.wish || !moved) ? tip() : "";		// (what is new on this branch, said once)
	const std::string say = !hint.empty() ? hint : doneAt >= 0 ? "We love it here!" : r.wish == tree::Sun ? "I'd like the sun: nothing above me!" : r.wish == tree::Shade ? "I'd like to live on the lowest floor!" : r.wish == tree::Friend ? "I'd like to live next door to" : "I'm happy anywhere!";
	art->text(c, art->heavy, say, 110, SAY_Y + 36, 21, INK);
	if (r.wish == tree::Friend && doneAt < 0 && hint.empty()) { const float x = 110 + art->width(art->heavy, say, (int)(21 * k + .5f)) / k + 34; paints = 1; p.box(x - 24, SAY_Y + 17, 50, 50, 14, WALL[r.with % 9]); portrait(c, with[(size_t)r.with], x + 1, SAY_Y + 42, 44); }

	// the room in the hand lies over everything
	if (holds)
	{
		const bool ok = play.fits(who, ghost);
		if (drags)
		{
			const Board free_ = { fx - grabX * b.u, fy - grabY * b.u, b.u };
			if (ok) for (const tree::Cell& q : play.cells(who, ghost)) p.box(b.x + q.x * b.u, b.y + q.y * b.u, b.u, b.u, 6, 0x70ffffff, 3, 0xffffffff);
			room(c, tree::turned(tree::shapeOf(r.shape), ghost.turn), free_, who, m, true);
		}
		else
		{
			for (const tree::Cell& q : play.cells(who, ghost)) p.box(b.x + q.x * b.u + 1, b.y + q.y * b.u + 1, b.u - 2, b.u - 2, 7, faded(WALL[who % 9], .8f), 3.5f, ok ? 0xffffffff : 0xffe2455b);
			const tree::Cell q = play.cells(who, ghost)[0];
			paints = 1;
			portrait(c, m, b.x + (q.x + .5f) * b.u, b.y + (q.y + .5f) * b.u, b.u * .8f);
		}
	}
	button(*art, c, FIVE[0].x, FIVE[0].w, "A", RED, "Put in", 17);
	button(*art, c, FIVE[1].x, FIVE[1].w, "R", tree::turns(play.number) ? 0xff6a6c84 : TRACK, "Turn", 17);
	button(*art, c, FIVE[2].x, FIVE[2].w, "Y", GREEN, "Next", 17);
	button(*art, c, FIVE[3].x, FIVE[3].w, "X", BLUE, "Help", 17);
	button(*art, c, FIVE[4].x, FIVE[4].w, "B", AMBER, "Tree", 17);
}

void Treehouse::drawMoved(Canvas& c)
{
	Pen p(c);
	const float t = (float)(clock - since);
	const int n = (int)with.size();
	p.box(16, 14, W - 32, 364, 28, CARD, 2, EDGE);
	art->text(c, art->heavy, "Everybody has moved in!", W / 2, 28, 32, INK, 1);
	const float up = spring(clamp01((t - .3f) / .8f));
	star(c, W / 2, 122, 42, 0, TRACK);
	star(c, W / 2, 122, 42 * up, .5f * (1 - up), helped ? 0xffc3c9d8 : 0xffffc53d);
	art->text(c, art->bold, helped ? "Without help you get a golden star" : "All by yourself: a golden star!", W / 2, 174, 20, SUB, 1);
	const int across = n > 5 ? (n + 1) / 2 : n;
	const float size = n > 5 ? 66 : 96, step = n > 5 ? 84 : 112;
	for (int i = 0; i < n; i++)
	{
		const int row = i / across, many = row ? n - across : across;
		paints = 1;
		portrait(c, with[(size_t)i], W / 2 + (i % across - (many - 1) / 2.f) * step, n > 5 ? 238 + row * 70.f : 266, size);
	}
	art->text(c, art->bold, std::to_string(people()) + " rooms in your tree now", W / 2, 346, 18, SUB, 1);
	button(*art, c, THREE[0].x, THREE[0].w, "A", RED, play.number + 1 < BRANCHES ? "Climb up" : "The tree");
	button(*art, c, THREE[1].x, THREE[1].w, "X", BLUE, "Once more");
	button(*art, c, THREE[2].x, THREE[2].w, "B", AMBER, play.number + 1 < BRANCHES ? "The tree" : "Back");
}

void Treehouse::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	const bool again = !fresh || (at == Moved && clock - since < 1.6);
	fresh = true;
	const bool lower = again;
	drawTop(top, s);
	fresh = true;
	if (!lower) return;
	art->background(bottom, art->bottomBg);
	if (at == Tree) drawLowTree(bottom); else if (at == Building) drawBoard(bottom); else drawMoved(bottom);
	fresh = true;
}

}
