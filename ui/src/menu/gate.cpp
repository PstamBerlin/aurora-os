#include "gate.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>
#include <fstream>
#include <random>
#include <sstream>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include "gallery.h"
#include "pages.h"
#include "plaza.h"

namespace menu {

using namespace aurora;

namespace {

const float FRONT_Y = 432, GATE_Y = 350;
// seconds each part of a visit takes. OPENS, LID, DIVE, LANDS: when in its part the gate opens, the lid comes off, the piece
// sets off for the lower screen, and when it is in its place there
const double OPENING = 1.7, OPENS = .9, WALK = 2.6, WAVE = 2.8, EIGHT = 8 * 60 / 112., GIVE = 1.7, WRAP = 2.7, LID = .95, FIT = 3, DIVE = .3, OFF = .7, LANDS = 1.35, CHEER = 3.4;
const float PRESENT_X = 335, PRESENT_Y = 424;
// the visitor's picture on the lower screen: its place, and a piece's
const float PIC_X = 40, PIC_Y = 24, CELL_W = 58, CELL_H = 84;
const float BIG_W = 104, BIG_H = 151;			// a piece as it comes out of the present
const float ROW_Y = 14, ROW_STEP = 66, ROW_H = 57;
const float GUEST_X = 246, HOST_X = 424;		// the visitor and yours, side by side
// Where who waits stands behind the gate, and where who was let in stays: x, the feet, how tall. While it is shut the first
// of them stand beside its bars, not behind them: they would hide the face. Open, the first one is in the middle of it.
struct Spot { float x, y, high; };
const Spot SHUT[] = { { 440, 334, 114 }, { 204, 334, 114 }, { 492, 328, 104 }, { 152, 328, 104 }, { W / 2, 338, 110 } };
const Spot OPEN[] = { { W / 2, 338, 114 }, { 492, 330, 110 }, { 152, 330, 110 }, { 540, 326, 104 }, { 104, 326, 104 } };
const Spot INSIDE[] = { { 60, 432, 150 }, { 116, 398, 138 }, { 30, 376, 126 } };
const size_t LINE = 5, STAY = 3, DANCE = 5;	// (DANCE: so many of them, and yours)
// what yours says to a visitor (it stays on this Starlight)
const char* const ANSWERS[] = { "Welcome!", "Come in, come in!", "How nice that you came!", "Good to see you!", "Welcome to my Plaza!", "Make yourself at home!",
	"What a nice surprise!", "Shall we dance?" };
const int NANSWERS = (int)(sizeof ANSWERS / sizeof *ANSWERS);
struct Box { float x, y, w, h; };
const Box YES = { 40, 318, 560, 66 }, NO = { 40, 396, 560, 66 }, ON = { 16, 392, 198, 74 }, ALL = { 221, 392, 198, 74 }, OUT = { 426, 392, 198, 74 };

bool inside(const Box& b, float x, float y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

std::string slurp(const std::string& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
bool spit(const std::string& p, const std::string& all)
{
	const std::string next = p + ".new";
	bool ok;
	{ std::ofstream f(next, std::ios::binary); f << all; f.flush(); ok = f.good(); }
	if (ok && !std::rename(next.c_str(), p.c_str())) return true;
	std::remove(next.c_str());
	return false;
}
std::string hexOf(const std::string& s)
{
	std::string o;
	for (unsigned char c : s) { o += "0123456789abcdef"[c >> 4]; o += "0123456789abcdef"[c & 15]; }
	return o;
}
uint32_t mixed(const std::string& s)
{
	uint32_t h = 2166136261u;
	for (unsigned char c : s) h = (h ^ c) * 16777619u;
	return h ^ h >> 15;
}
std::string stem(const std::string& file)
{
	const std::string name = file.substr(file.find_last_of('/') + 1);
	return name.substr(0, name.find_last_of('.'));
}

}

Gate::Gate(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)) {}
Gate::~Gate() = default;

bool Gate::here(const System& sys) { return access((sys.root + "/usr/bin/aurora-meet").c_str(), X_OK) == 0; }

meet::Album Gate::pieces(const System& sys)
{
	meet::Album p;
	p.load(slurp(sys.card() + "/aurora-pieces.txt"));
	return p;
}

meet::Book Gate::book(const System& sys)
{
	meet::Book b;
	b.load(slurp(sys.card() + "/aurora-visitors.txt"));
	return b;
}

int Gate::systemNumber(const std::string& system) { return 1 + (int)(meet::gameNumber(system) % 255); }

// ---- aurora-meet's side ---------------------------------------------------------------------------------------------

bool Gate::tell(const std::string& order)
{
	sockaddr_un a = {};
	a.sun_family = AF_UNIX;
	const std::string path = sys.root + "/run/banana/meet/do";
	if (path.size() >= sizeof a.sun_path) return false;
	strcpy(a.sun_path, path.c_str());
	const int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
	if (fd < 0) return false;
	const bool ok = sendto(fd, order.data(), order.size(), 0, (sockaddr*)&a, sizeof a) == (ssize_t)order.size();
	close(fd);
	nextLook = 0;
	return ok;
}

int Gate::number(const char* key, int otherwise, int many) const
{
	const std::string v = sys.setting(key, "");
	const int n = v.empty() || v.find_first_not_of("0123456789") != std::string::npos || v.size() > 4 ? otherwise : atoi(v.c_str());
	return n < many ? n : otherwise;
}

// the first of your favourites that is still there, "" for none
std::string Gate::favourite(int& system, uint32_t& number) const
{
	if (!games) return "";
	const std::vector<const Item*> all = games();
	for (const std::string& f : sys.favourites())
		for (const Item* i : all)
			if (i->key == f && !i->system.empty())
			{
				system = systemNumber(i->system);
				number = meet::gameNumber(stem(f));
				return i->title;
			}
	return "";
}

// What yours takes along. The piece is another one every day, so that who meets often finds different ones
std::string Gate::body() const
{
	meet::Visitor v;
	v.who = mine;
	const std::string face = meet::body(v).substr(0, meet::FACE_N);
	v.greeting = number("meet_greeting", 0, meet::NGREETINGS);
	v.dance = number("meet_dance", (int)(mixed(face) % (unsigned)buddies::DANCES), buddies::DANCES);
	const auto rares = sys.rares();
	const auto it = rares.find(buddies::rareKey(mine));
	v.rare = it == rares.end() ? -1 : buddies::rareOf(it->second);
	const unsigned today = mixed(face + std::to_string(dayOf((long)time(nullptr))));
	v.piece = (int)(today % meet::PIECES);
	v.picture = (int)(today / meet::PIECES % meet::Album::ALL);
	if (sys.setting("meet_game", "off") == "on") favourite(v.system, v.game);
	return meet::body(v);
}

void Gate::me(const std::vector<buddies::Buddy>& own)
{
	have = !own.empty();
	if (have) mine = own[0];
	sent = false;
	fresh = false;
}

void Gate::look()
{
	// (whoever was let in a moment ago may still stand in the file: aurora-meet takes them out when it gets to it)
	queue.load(slurp(sys.card() + "/aurora-meetwork/gate"), (long)time(nullptr));
	gone.erase(std::remove_if(gone.begin(), gone.end(), [&](const auto& g) { return clock - g.second >= 5; }), gone.end());
	std::string who;
	while (std::any_of(gone.begin(), gone.end(), [&](const auto& g) { return g.first == queue.next(); }) && queue.welcome(who)) {}
	lineUp();
	fresh = false;
	nextLook = 0;
}

void Gate::lineUp()
{
	behind.clear();
	meet::Visitor v;
	for (const std::string& w : queue.all()) if (behind.size() < LINE && meet::read(w, v, buddies::DANCES, buddies::NRARES)) behind.push_back(v.who);
}

void Gate::seen()
{
	if (Gate::here(sys)) tell("seen");
	lit = false;
	seenAt = clock;
}

// ---- doing ----------------------------------------------------------------------------------------------------------

void Gate::open(double from)
{
	song = from;
	wantSong = from < 0;
	message.clear();
	piece = -1;
	in.clear();
	line_.clear();
	rush = false;
	seen();
	const std::string s = slurp(sys.root + "/run/banana/meet/state");
	isOn = s.find("on 1") != std::string::npos;
	look();
	at = isOn || queue.size() ? Waiting : Asking;
	sel = Welcome;
}

void Gate::switchTo(bool want)
{
	if (want && !have) { message = "Make your own Starfolk first"; return; }
	if (want && !tell("me " + hexOf(body()))) { message = "Meetwork isn't running"; return; }
	if (!tell(want ? "on" : "off")) { message = "Meetwork isn't running"; return; }
	isOn = want;
	onAir = false;
	at = Waiting;
	message = want ? "Meetwork is on" : "Meetwork is off";
	nextLook = clock + 1;		// (its file still says what was before)
}

// The present and the visit are written down before anything is seen of them, and only then they are taken from the gate:
// whatever happens after that, nothing is lost and nobody brings the same piece twice
bool Gate::admit()
{
	const std::string who = queue.next();
	if (who.empty()) return false;
	meet::Visitor v;
	std::string out;
	const auto let = [&] { gone.push_back({ who, clock }); queue.welcome(out); lineUp(); moved = clock; };
	if (!meet::read(who, v, buddies::DANCES, buddies::NRARES)) { tell("welcome " + hexOf(who)); let(); return false; }
	const std::string file = sys.card() + "/aurora-pieces.txt", before = slurp(file), names = sys.card() + "/aurora-visitors.txt", then = slurp(names);
	const auto back = [](const std::string& f, const std::string& all) { if (all.empty()) std::remove(f.c_str()); else spit(f, all); };
	meet::Album p = pieces(sys);
	meet::Book known = book(sys);
	int which = -1, whose = 0;
	const meet::Got g = p.give(v.picture, v.piece, std::random_device()(), whose, which);
	const int often = known.add(who);
	if (g != meet::Got::Nothing && !spit(file, p.save())) { message = "The card is full or can't be written"; return false; }
	if (!spit(names, known.save()))
	{
		if (g != meet::Got::Nothing) back(file, before);
		message = "The card is full or can't be written";
		return false;
	}
	if (!tell("welcome " + hexOf(who)))
	{
		if (g != meet::Got::Nothing) back(file, before);
		back(names, then);
		message = "Meetwork isn't running";
		return false;
	}
	last = who; let();
	guest = v; got = g; came = which; page = whose; doubles = p.of[whose].doubles();
	times = often; sum = known.total(); nth++;
	if (came >= 0 && p.of[whose].whole()) { piece = came; pieceOf = whose; }	// (that one is looked at on the picture's own page, at the end)
	line_.push_back({ v.who, g, often });
	both.clear();
	if (games && v.system)
		for (const Item* i : games())
			if (!i->system.empty() && meet::sameGame(v, systemNumber(i->system), meet::gameNumber(stem(i->key)))) { both = i->title.substr(0, i->title.find(" (")); break; }
	return true;
}

void Gate::welcome()
{
	if (!queue.size()) { message = isOn ? "Nobody is waiting yet" : "Turn Meetwork on to meet others"; return; }
	line_.clear();
	nth = 0; piece = -1; rush = false;
	bool one = false;
	while (!(one = admit()) && queue.size() && message.empty()) {}	// (what can't be read is sent away)
	if (!one) return;
	message.clear();
	readPicture();
	at = Visiting;
	go(Opening);
}

void Gate::next()
{
	if (doing == Cheer) { done(true); return; }
	Act a = (Act)(doing + 1);
	// (yours answers the first of a line and whoever comes again; the others are answered with a wave)
	if (a == Answer && (!have || (nth > 1 && times < 2))) a = Dancing;
	if (a == Rare && guest.rare < 0) a = Giving;
	if (a == Cheer && !meet::Book::round(sum)) { done(true); return; }
	go(a);
}

// This visit is over. The next one comes in by itself, unless a picture has just become whole: that is seen first
void Gate::done(bool goOn)
{
	in.insert(in.begin(), guest.who);
	if (in.size() > STAY) in.pop_back();
	fresh = false;
	inAt = clock;
	if (!goOn || piece >= 0) { leave(); return; }
	message.clear();
	while (queue.size() && message.empty()) if (admit()) { readPicture(); go(Coming); return; }
	if (line_.size() > 1) feast(); else leave();
}

void Gate::leave()
{
	at = Waiting;
	sel = Welcome;
	since = shutAt = clock;
	rush = fresh = false;
}

void Gate::feast()
{
	const bool hurried = rush;
	at = Together;
	since = clock;
	rush = fresh = false;
	in.clear();
	for (size_t i = line_.size(); i-- > 0 && in.size() < STAY;) in.push_back(line_[i].who);
	inAt = -99;
	deck.clear();
	for (int i = 0; i < buddies::DANCES; i++) deck.push_back(i);
	std::shuffle(deck.begin(), deck.end(), std::mt19937(std::random_device()()));
	ring(!hurried && doing == Cheer ? "gate-next" : "gate-cheer");	// (a round number has just had the big one)
}

// Y: nobody has to watch all of it. They hurry in one after the other, and every present is kept (tick)
void Gate::everybody()
{
	if (queue.size() == 0 && line_.size() < 2) { done(true); return; }
	rush = true;
	message.clear();
	at = Together;
	since = clock;
	rushAt = clock + .15;
	fresh = false;
}

bool Gate::longEnough() const
{
	static const double LONG[] = { OPENING, WALK, WAVE, WAVE, EIGHT, EIGHT, GIVE, WRAP, FIT, CHEER };
	return clock - since >= LONG[doing];
}

// the sounds of a visit, each at its own moment
void Gate::ringing()
{
	static const struct { Act act; double at; const char* click; } ALL[] = { { Opening, 0, "gate-light" }, { Opening, OPENS, "gate-open" }, { Coming, 0, "gate-next" },
		{ Rare, 0, "gate-rare" }, { Giving, .1, "gate-hand" }, { Unwrap, .1, "gate-shake" }, { Unwrap, LID, "gate-gift" }, { Fitting, LANDS, "gate-fit" }, { Cheer, 0, "gate-cheer" } };
	const double t = clock - since;
	for (const auto& a : ALL)
	{
		if (a.act != doing || a.at <= heard || a.at > t) continue;
		if (a.act == Coming && nth == 1) continue;			// (the gate has just opened with one of its own)
		ring(a.act == Fitting && came < 0 ? "pop" : a.click);
		if (a.act == Fitting) fresh = false;				// (it counts from now on)
	}
	heard = t;
}

// The picture is read while they come in: half a second on the console that nobody should have to wait for
void Gate::readPicture()
{
	const int which = page, one = came >= 0 ? came : guest.piece;
	if (small.picture == which && small.piece == one && !reading.valid()) return;
	if (reading.valid()) reading.wait();
	const float lk = lowK, tk = topK;
	const std::string up = Gallery::file(art->dir, which, false), down = Gallery::file(art->dir, which, true);
	reading = std::async(std::launch::async, [=]
	{
		Small s;
		s.picture = which; s.piece = one;
		const int w = (int)(CELL_W * 4 * lk + .5f), h = (int)(CELL_H * 2 * lk + .5f);
		s.all = Sprite(w, 2 * h);
		for (int i = 0; i < 2; i++)
		{
			Picture p = image(i ? down : up);
			if (p.empty()) continue;
			put(s.all, resized(p, w, h), 0, i * h);
			if (one / 8 != i) continue;
			Picture q;
			q.w = p.w / 4; q.h = p.h / 2; q.px.resize((size_t)q.w * q.h);
			for (int y = 0; y < q.h; y++) std::copy_n(&p.px[(size_t)(one % 8 / 4 * q.h + y) * p.w + one % 4 * q.w], q.w, &q.px[(size_t)y * q.w]);
			s.big = resized(q, (int)(BIG_W * tk + .5f), (int)(BIG_H * tk + .5f));
			roundOff(s.big, 9 * tk);
		}
		return s;
	});
}

const Gate::Small& Gate::picture_()
{
	if (reading.valid()) small = reading.get();
	return small;
}

void Gate::choose(int by)
{
	if (sel == Hello)
	{
		const int n = meet::NGREETINGS;
		sys.setSetting("meet_greeting", std::to_string((number("meet_greeting", 0, n) + by + n) % n));
	}
	else if (sel == Dance)
	{
		meet::Visitor v;
		if (!meet::read(body(), v, buddies::DANCES, buddies::NRARES)) return;
		sys.setSetting("meet_dance", std::to_string((v.dance + by + buddies::DANCES) % buddies::DANCES));
	}
	else if (sel == Game)
	{
		const bool was = sys.setting("meet_game", "off") == "on";
		int system = 0; uint32_t number = 0;
		if (!was && favourite(system, number).empty()) { message = "Give a game a star first"; return; }
		sys.setSetting("meet_game", was ? "off" : "on");
	}
	else if (sel == Light) { sys.setVisitorLight(!sys.visitorLight()); return; }
	else return;
	sent = false;
	since = clock;
}

bool Gate::key(Key k)
{
	message.clear();
	fresh = false;
	if (at == Asking)
	{
		if (k == Key::A) switchTo(true);
		return k != Key::B;
	}
	if (at == Visiting)
	{
		if (k == Key::A) next();
		if (k == Key::Y) everybody();
		if (k == Key::B) done(false);
		return true;
	}
	if (at == Together)
	{
		// (whoever is still on the way in is let in by tick(), whatever is pressed meanwhile)
		if (!rush && (k == Key::A || k == Key::B)) leave();
		return true;
	}
	if (k == Key::B) return false;
	const int was = sel;
	if (k == Key::Up) sel = std::max(0, sel - 1);
	if (k == Key::Down) sel = std::min((int)ROWS - 1, sel + 1);
	if (sel != was) since = clock;
	if (k == Key::Left || k == Key::Right) choose(k == Key::Left ? -1 : 1);
	if (k != Key::A) return true;
	if (sel == Back) return false;
	if (sel == Welcome) welcome();
	else if (sel == Switch) { if (isOn) switchTo(false); else at = Asking; }
	else choose(1);
	return true;
}

bool Gate::tap(float x, float y)
{
	if (at == Asking) return inside(YES, x, y) ? key(Key::A) : !inside(NO, x, y);
	if (at == Visiting) { if (inside(ON, x, y)) key(Key::A); else if (inside(ALL, x, y)) key(Key::Y); else if (inside(OUT, x, y)) key(Key::B); return true; }
	if (at == Together) { if (inside({ 16, 392, 608, 74 }, x, y)) key(Key::A); return true; }
	const int r = (int)std::floor((y - ROW_Y) / ROW_STEP);
	if (x < 16 || x >= W - 16 || r < 0 || r >= ROWS || y - ROW_Y - r * ROW_STEP >= ROW_H) return true;
	if (r != sel) since = clock;
	sel = r;
	fresh = false;
	// (the left half of a choice goes back one)
	return key((r == Hello || r == Dance) && x < W / 2 ? Key::Left : Key::A);
}

bool Gate::tick(double now, bool shown)
{
	clock = now;
	if (wantSong && shown) { song = now; since = now; wantSong = false; }
	if (now >= nextLook)
	{
		nextLook = now + (shown ? .5 : 5);
		const std::string is = slurp(sys.root + "/run/banana/meet/state");
		if (is != state) fresh = false;
		state = is;
		isOn = is.find("on 1") != std::string::npos;
		onAir = is.find("air 1") != std::string::npos;
		lit = is.find("light 1") != std::string::npos && now - seenAt > 2;	// (it takes a moment to hear that it was seen)
		// (it may start after the menu, and keeps what it was told: once is enough)
		if (!sent && !is.empty()) sent = have ? tell("me " + hexOf(body())) : !isOn || tell("off");	// (nobody is left who could visit)
	}
	if (shown && at == Visiting) { if (longEnough()) next(); if (at == Visiting) ringing(); }
	if (shown && rush && now >= rushAt)
	{
		rushAt = now + .14;
		if (!queue.size() || (!admit() && !message.empty())) { if (piece >= 0) leave(); else feast(); }
		else { ring("pop"); fresh = false; }
	}
	return shown;
}

// ---- how it looks ---------------------------------------------------------------------------------------------------

void Gate::scene(const Canvas& c)
{
	const std::string want = lookName() + std::to_string(c.w) + "x" + std::to_string(c.h);
	if (want == madeFor) return;
	madeFor = want;
	square = plazaScene(*art, c.w, c.h, { { "plaza-tree", 66, 322, 176 }, { "plaza-tree", 580, 322, 160 }, { "plaza-lamp", 142, 336, 128 }, { "plaza-lamp", 498, 336, 128 } });
	const int px = (int)(380 * c.w / W + .5f);
	gates[0] = resized(image(art->dir + "/home/plaza-gate.png"), px, px);
	gates[1] = resized(image(art->dir + "/home/plaza-gate-open.png"), px, px);
	if (rays.empty()) { rays = makeLight(256, 256, 0xffffd866, 14); glow = makeLight(128, 128, 0xffffe79a, 0); }
	topK = c.w / W;
}

void Gate::bubble(Canvas& c, const std::string& what, float x, float y)
{
	if (what.empty()) return;
	Pen p(c);
	const float k = c.w / W, wide = std::min(W - 40, art->width(art->heavy, what, (int)(22 * k + .5f)) / k + 44);
	const float left = std::max(20.f, std::min(W - 20 - wide, x - wide / 2));
	p.box(x + 14, y + 52, 14, 14, 7, CARD, 2, ACCENT);
	p.box(x + 8, y + 68, 8, 8, 4, CARD, 2, ACCENT);
	p.box(left, y, wide, 48, 24, CARD, 2, ACCENT);
	art->text(c, art->heavy, what, left + wide / 2, y + 9, 22, INK, 1, wide - 30);
}

std::string Gate::said() const
{
	if (at == Waiting) return sel == Hello && have ? meet::GREETINGS[number("meet_greeting", 0, meet::NGREETINGS)] : "";
	if (at != Visiting) return "";
	switch (doing)
	{
	case Greeting: return meet::GREETINGS[guest.greeting];
	case Answer: return times > 1 ? "Welcome back!" : ANSWERS[mixed(last) % (unsigned)NANSWERS];
	case Rare: return std::string("My rare move: ") + buddies::RARES[guest.rare].name + "!";
	case Giving: return "This is for you!";
	default: return "";
	}
}

void Gate::drawTop(Canvas& c, const Status& s)
{
	scene(c);
	std::copy(square.px.begin(), square.px.end(), c.px.begin());
	art->status(c, s);
	Pen p(c);
	const float k = c.w / W;
	const double t = clock - since;
	const auto alive = [&](buddies::Move m, int i)	// (nobody blinks together with somebody else)
	{
		m.blink = std::fmod(clock + i * 1.37, 3.9) < .13;
		m.time = (float)std::fmod(clock + i, 600.);
		return m;
	};
	const auto idle = [&](int i) { buddies::Move m; m.bob = 2 * (float)std::sin(clock * 2 + i * 1.9); return m; };
	const auto dance = [&](int which, float& x)
	{
		// (from the first whole beat of theirs, in step with the song)
		const double b = beats() - std::floor((since - song) * 112 / 60);
		buddies::Move m = buddies::danceMove(which, -1, std::fmod(std::max(0., b), 8.), x);
		m.mood = buddies::danceFace(which, (int)b / 2);
		return m;
	};

	const float open = opened();
	const bool opening = at == Visiting && doing == Opening;
	const float cx = W / 2 * k, starY = 104;	// (the star on top of the gate)
	const auto between = [](const Spot& a, const Spot& b, float f) { return Spot{ a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.high + (b.high - a.high) * f }; };
	const auto going = [&](const Spot& from, const Spot& to, float f, buddies::Move m)	// on their way from here to there
	{
		if (f <= 0 || f >= 1 || std::fabs(from.x - to.x) + std::fabs(from.y - to.y) < 12) return m;
		m = walkMove(f * 4, 58);
		m.yaw = to.x > from.x ? .9f : -.9f;
		return m;
	};

	// the light behind the gate as it opens
	const float flash = opening ? gentle((float)(t - OPENS + .25) / .3f) * (1 - .55f * gentle((float)(t - OPENS) / .8f)) : at == Visiting && doing == Coming ? .45f * (1 - gentle((float)t / 1.6f)) : 0;
	shine(c, rays, W / 2, 250, (1.5f + .5f * flash) * k, flash);

	// who waits, behind the gate: now and then one of them waves
	std::vector<buddies::Dancer> all;
	const size_t most = at == Visiting ? 3 : std::min(LINE, 6 - in.size());	// (each is painted anew for every picture, and seven solid ones are kept)
	for (size_t i = std::min(behind.size(), most); i-- > 0;)
	{
		const double own = std::fmod(clock + i * 2.3, 9.);
		buddies::Move m = own < WAVE ? waveMove((float)own, (float)WAVE, i & 1) : idle((int)i);
		m.hop *= .5f;		// (their heads stay under the arch)
		const Spot* const inLine = at == Waiting || (opening && t < OPENS) ? SHUT : OPEN;
		const size_t before = std::min(i + 1, LINE - 1);
		Spot from = inLine[i], to = inLine[i];
		float f = 1;
		if (at == Waiting && clock - shutAt < 1) { from = OPEN[i]; f = gentle((float)(clock - shutAt)); }
		else if (at == Visiting && nth == 1 && clock - moved < OPENS) from = to = SHUT[before];	// (the first one goes on alone)
		else if (at == Visiting) { from = (nth == 1 ? SHUT : OPEN)[before]; f = gentle((float)((clock - moved - (nth == 1 ? OPENS : 0)) / 1.2)); }
		m = going(from, to, f, m);
		const Spot is = between(from, to, f);
		all.push_back({ &behind[i], is.x, is.y, is.high, alive(m, (int)i) });
	}
	if (opening)	// to the middle, seen through the bars
	{
		const float f = gentle((float)t / .85f);
		const Spot is = between(SHUT[0], OPEN[0], f);
		all.push_back({ &guest.who, is.x, is.y, is.high, alive(going(SHUT[0], OPEN[0], f, idle(0)), 0) });
	}
	if (!all.empty()) buddies::drawBuddies(c, all);
	const auto gate = [&](const Sprite& g, float alpha, float aside) { if (!g.empty()) blit(c, g, (int)(cx + aside * k) - g.w / 2, (int)((GATE_Y + 38) * k) - (int)(g.h * .9f), alpha); };
	if (open > 0) gate(gates[1], 1, 0);
	// (it shakes a little before it gives way)
	if (open < 1) gate(gates[0], 1 - open, opening ? 1.6f * gentle((float)t / OPENS) * (float)std::sin(t * 46) : 0);
	// its star: it glows while somebody is waiting, more and more as the gate is about to open, and then throws sparks
	const float lit_ = opening ? .5f + .5f * gentle((float)t / OPENS) : at == Visiting || at == Together ? .6f : queue.size() ? .42f + .22f * (float)std::sin(clock * 2.4) : 0;
	shine(c, glow, W / 2, starY, (1 + .35f * lit_) * k * 1.1f, lit_);
	if (opening) burst(c, W / 2, starY, (float)(t - OPENS), 16, 170);

	// who came in before, at the side
	all.clear();
	const bool shows = at == Waiting && have && (sel == Hello || sel == Dance);	// yours shows what it will do when it visits somebody
	const float moves = gentle((float)(clock - inAt) / 1.2f);
	if (at != Together)
		for (size_t i = std::min(in.size(), at == Visiting ? STAY - 1 : STAY); i-- > 0;)
		{
			const Spot from = i ? INSIDE[i - 1] : Spot{ have ? GUEST_X : W / 2, FRONT_Y, 190 }, is = between(from, INSIDE[i], moves);
			buddies::Move m = idle((int)i + 5);
			m.mood = buddies::Mood::Happy;
			all.push_back({ &in[i], is.x, is.y, is.high, alive(going(from, INSIDE[i], moves, m), (int)i + 5) });
		}

	float x = W / 2, y = FRONT_Y, talk = 0, head = FRONT_Y;	// talk, head: who is speaking
	const auto tall = [](float foot) { return 150 + (foot - 346) / 82 * 40; };	// (as on the Plaza: nearer is bigger)
	if (at == Visiting && !opening)
	{
		if (doing == Rare)
		{
			if (!all.empty()) buddies::drawBuddies(c, all);
			all.clear();
			spot.draw(c, have ? GUEST_X : W / 2, FRONT_Y, gentle((float)t / .45f) * (1 - gentle((float)(t - EIGHT + .5) / .5f)));
		}
		const float stands = have ? GUEST_X : W / 2, went = doing == Coming ? gentle((float)(t / (WALK - .35))) : 1;
		x = W / 2 + (stands - W / 2) * went;
		y = GATE_Y + (FRONT_Y - GATE_Y) * went;
		float hx = HOST_X;
		buddies::Move m = idle(0), h = idle(3);
		h.mood = buddies::Mood::Happy;
		if (doing == Coming)
		{
			// in with the arms of their own dance, and some with a turn on the way
			float aside = 0;
			m = dance(guest.dance, aside);
			const buddies::Move step = walkMove((float)t * 2.4f, 58);
			m.stride = went < 1 ? step.stride : 0; m.hop = std::max(step.hop, m.hop * .5f); m.lean = step.lean;
			m.flip = m.roll = m.squat = m.kick = m.split = 0;
			m.yaw = mixed(last) % 3 == 0 ? 2 * 3.14159265f * gentle((float)(t - .5) / 1.2f) : .35f * (float)std::sin(t * 4);
			h = waveMove((float)t, (float)WALK, true);
		}
		if (doing == Greeting) { m = waveMove((float)t, (float)WAVE, false); if (nth > 1) h = waveMove((float)(t - .6 < 0 ? WAVE : t - .6), (float)WAVE, true); }
		if (doing == Answer) { h = waveMove((float)t, (float)WAVE, true); m.mood = buddies::Mood::Happy; }
		if (doing == Dancing) { m = dance(guest.dance, x); h = dance(guest.dance, hx); }
		if (doing == Rare)
		{
			m = buddies::rareMove(buddies::RARES[guest.rare].move, (float)std::fmod(std::max(0., t * 112 / 60), 4.), x);
			m.mood = m.hop > 40 || m.flip ? buddies::Mood::Wow : buddies::Mood::Happy;
			// (yours claps to it)
			h.was = { buddies::Hand::Clap, buddies::Hand::Clap }; h.pose = { buddies::Hand::Out, buddies::Hand::Out };
			h.go = .5f - .5f * (float)std::cos(t * 112 / 60 * 2 * 3.14159265);
			h.mood = buddies::Mood::Wow;
			// stars round their feet, the ones at the back behind them
			for (int i = 0; i < 8; i++) if (const float a = (float)t * 1.9f + i * .7853982f; std::sin(a) < 0) star(c, stands + 96 * std::cos(a), FRONT_Y + 24 * std::sin(a), 7 * gentle((float)t / .5f), a, 0xffffd54d);
		}
		if (doing == Giving)
		{
			m.pose = { buddies::Hand::Ahead, buddies::Hand::Ahead };
			m.go = (float)(t < 1 ? std::min(1., t * 3) : std::max(0., 1 - (t - 1) * 2.5));
			m.mood = buddies::Mood::Happy;
		}
		if (doing == Unwrap || doing == Fitting)
		{
			const bool out = doing == Fitting || t > LID;
			const buddies::Mood face = !out ? buddies::Mood::Happy : came >= 0 ? buddies::Mood::Wow : buddies::Mood::Laugh;
			h.mood = face; m.mood = buddies::Mood::Laugh;
			if (doing == Unwrap && t > LID) h.hop = m.hop = 22 * std::max(0.f, (float)std::sin((t - LID) * 7)) * (1 - gentle((float)(t - LID) / 1.2f));
			m.look = .3f; h.look = -.3f;
		}
		if (doing == Cheer)
		{
			for (buddies::Move* q : { &m, &h })
			{
				const float up = std::fabs(std::sin((float)t * 5 + (q == &h ? .8f : 0)));
				q->was = q->pose = { buddies::Hand::Up, buddies::Hand::Up };
				q->hop = 34 * up; q->mood = buddies::Mood::Laugh;
			}
		}
		if (have) all.push_back({ &mine, hx, FRONT_Y, tall(FRONT_Y), alive(h, 3) });
		all.push_back({ &guest.who, x, y, tall(y), alive(m, 0) });
		talk = doing == Answer ? HOST_X : stands; head = y;
	}
	else if (opening && have) all.push_back({ &mine, 566 + (HOST_X - 566) * gentle((float)t / 1.4f), 432, tall(432), alive(going({ 566, 432, 0 }, { HOST_X, 432, 0 }, gentle((float)t / 1.4f), idle(3)), 3) });
	else if (rush && have) all.push_back({ &mine, HOST_X, FRONT_Y, tall(FRONT_Y), alive(waveMove((float)std::fmod(t, WAVE), (float)WAVE, true), 3) });
	else if (shows)
	{
		buddies::Move m;
		meet::Visitor v;
		if (sel == Dance && meet::read(body(), v, buddies::DANCES, buddies::NRARES)) m = dance(v.dance, x);
		else m = waveMove((float)std::fmod(t, WAVE + 1.5), (float)WAVE, false);
		all.push_back({ &mine, x, y, tall(y), alive(m, 3) });
		talk = W / 2;
	}
	else if (at == Waiting && have)
	{
		// yours beside the gate; with somebody there it waves them in
		const double own = std::fmod(t, WAVE + 2.5);
		buddies::Move m = behind.empty() || own >= WAVE ? idle(3) : waveMove((float)own, (float)WAVE, true);
		all.push_back({ &mine, 566, 432, tall(432), alive(m, 3) });
	}
	if (!all.empty()) buddies::drawBuddies(c, all);
	if (at == Together) drawTogether(c);
	if (at == Visiting)
	{
		const float stands = have ? GUEST_X : W / 2, there = have ? PRESENT_X : W / 2 + 118;
		const uint32_t paper = GIFTS[mixed(last) / 7 % 4];
		if (doing == Rare)
		{
			for (int i = 0; i < 8; i++) if (const float a = (float)t * 1.9f + i * .7853982f; std::sin(a) >= 0) star(c, stands + 96 * std::cos(a), FRONT_Y + 24 * std::sin(a), 9 * gentle((float)t / .5f), a, 0xffffd54d);
			burst(c, stands, FRONT_Y - 110, (float)(t - EIGHT + 1.35), 18, 190, 0xffffd54d);
		}
		if (doing == Giving)	// out of their hands, in a bow on to the square between the two
		{
			const float up = std::min(1.f, (float)t * 3), far = gentle((float)(t - .5) / .75f);
			present(c, stands + (there - stands) * far, FRONT_Y - 38 + (PRESENT_Y - FRONT_Y + 38) * far - 62 * std::sin(far * 3.14159265f), up * (44 + 50 * far), .5f * std::sin(far * 3.14159265f), 0, paper);
		}
		if (doing == Unwrap)
		{
			const float off = clamp01((float)(t - LID) / .8f), shakes = t > .1 && t < LID ? .13f * (float)std::sin(t * 34) * gentle((float)(t / LID)) : 0, light = gentle((float)(t - LID) / .3f);
			shine(c, rays, there, PRESENT_Y - 150, (1.25f + .1f * (float)std::sin(clock * 3)) * k, light * .95f);
			present(c, there, PRESENT_Y, 94 * (1 + .06f * gentle((float)(t / LID)) * (t < LID)), shakes, off, paper);
			burst(c, there, PRESENT_Y - 80, (float)(t - LID), 14, 150);
			const float rises = spring(clamp01((float)(t - LID) / 1.1f));
			if (t > LID && got != meet::Got::Nothing && picture_().piece >= 0) blit(c, small.big, there * k, (PRESENT_Y - 60 - 118 * rises) * k, .3f + .7f * rises, .3f + .7f * rises, light);
			if (t > LID && got == meet::Got::Nothing) star(c, there, PRESENT_Y - 60 - 110 * rises, 46 * rises, (float)t * .8f, 0xffffd54d);
		}
		if (doing == Fitting)
		{
			// the piece hops, and then goes down to the lower screen (drawBottom has the rest of its way)
			const float left = 1 - gentle((float)t / .4f), falls = clamp01((float)((t - DIVE) / (OFF - DIVE)));
			shine(c, rays, there, PRESENT_Y - 150, 1.25f * k, left * .95f);
			present(c, there, PRESENT_Y, 94, 0, 1, paper, 1 - gentle((float)(t - .5) / .5f));
			const float py = PRESENT_Y - 178 - 16 * std::sin(clamp01((float)(t / DIVE)) * 3.14159265f) + 320 * falls * falls;
			if (got == meet::Got::Nothing) star(c, there, PRESENT_Y - 170, 46 * (1 - gentle((float)(t - 1.4) / .5f)), (float)(t + WRAP) * .8f, 0xffffd54d);
			else if (falls < 1 && picture_().piece >= 0) blit(c, small.big, there * k, py * k, 1.f, 1.f);
		}
		if (doing == Cheer)
		{
			confetti(c, (float)t, 1.6f, 70);
			const std::string big = sum == 1 ? "Your first visitor!" : std::to_string(sum) + " visitors!";
			const float up = spring((float)t / 1.1f), wide = art->width(art->heavy, big, (int)(38 * k + .5f)) / k + 70, py = -70 + 142 * up;
			p.box((W - wide) / 2, py, wide, 68, 34, CARD, 4, 0xffffc53d);
			art->text(c, art->heavy, big, W / 2, py + 8, 38, INK, 1);
		}
	}
	bubble(c, said(), talk + 60, head - tall(head) - 84);
	std::string line = message;
	if (!s.notice.empty()) line = s.notice;
	if (!line.empty()) { art->news(c, line); return; }
	if (at != Asking && (at != Waiting || shows)) return;
	// the sign on the gate
	const int n = (int)queue.size();
	const std::string sign = at == Asking ? "Meetwork" : n ? (n == 1 ? "1 visitor is waiting" : std::to_string(n) + " visitors are waiting") : "Nobody is waiting yet";
	const std::string under = at == Asking ? "Starfolks that visit each other" : !isOn ? "Meetwork is off" : onAir ? "Meetwork is on: yours says hello to others" : "Meetwork is on: Bluetooth is starting";
	const float wide = std::max(art->width(art->heavy, sign, (int)(26 * k + .5f)), art->width(art->bold, under, (int)(17 * k + .5f))) / k + 56;
	p.box((W - wide) / 2, 384, wide, 78, 26, CARD, 2, EDGE);
	art->text(c, art->heavy, sign, W / 2, 392, 26, INK, 1);
	art->text(c, art->bold, under, W / 2, 428, 17, SUB, 1);
}

float Gate::opened() const
{
	if (at == Waiting) return 1 - gentle((float)(clock - shutAt) / .4f);
	if (at == Asking) return 0;
	return at == Visiting && doing == Opening ? gentle((float)(clock - since - OPENS) / .22f) : 1;
}

// everybody who came in, dancing with yours: first they run to their places
void Gate::drawTogether(Canvas& c)
{
	const float t = (float)(clock - since);
	if (rush) { burst(c, W / 2, 300, (float)std::fmod(t, .7f), 9, 130); return; }
	std::vector<const buddies::Buddy*> who;
	for (size_t i = line_.size() > DANCE ? line_.size() - DANCE : 0; i < line_.size(); i++) who.push_back(&line_[i].who);
	if (have) who.insert(who.begin() + (long)who.size() / 2, &mine);
	const int n = (int)who.size();
	std::vector<buddies::Dancer> all;
	const double beat = beats() - std::floor((since + 1.5 - song) * 112 / 60);
	for (const int back : { 1, 0 })			// (those a step behind are painted first)
		for (int i = 0; i < n; i++)
		{
			if ((i & 1) != back) continue;
			const float toX = W / 2 + (i - (n - 1) / 2.f) * (n > 4 ? 94 : 120), toY = back ? 354 : 428, f = gentle((t - i * .09f) / 1.f);
			float x = W / 2 + (toX - W / 2) * f;
			const float y = GATE_Y + (toY - GATE_Y) * f;
			buddies::Move m;
			if (f < 1) { m = walkMove(t * 3.4f, 58); m.mood = buddies::Mood::Laugh; }
			else if (beat < 0) m.mood = buddies::Mood::Happy;
			else m = buddies::partyMove(deck, i, -1, "", beat, x);
			m.blink = std::fmod(clock + i * .77, 3.9) < .13;
			m.time = (float)std::fmod(clock, 600.) + i * .37f;
			all.push_back({ who[(size_t)i], x, y, 150 + (y - 346) / 82 * 40, m });
		}
	buddies::drawBuddies(c, all);
	confetti(c, t, 2.4f, 70);
}

void Gate::button(Canvas& c, float bx, float by, float bw, float bh, const char* sign, uint32_t color, const std::string& what, float size)
{
	Pen p(c);
	const float wide = art->width(art->heavy, what, (int)(size * c.w / W + .5f)) / (c.w / W) + 42, x = bx + (bw - wide) / 2;
	p.box(bx, by, bw, bh, 24, CARD, 2, EDGE);
	p.box(x, by + bh / 2 - 17, 34, 34, 17, color);
	art->text(c, art->heavy, sign, x + 17, by + bh / 2 - 14, 20, 0xffffffff, 1);
	art->text(c, art->heavy, what, x + 42, by + bh / 2 - size * .7f, size, INK);
}

// The lower screen of a visit: who it is, and from the present on the picture that its piece belongs to
void Gate::drawCome(Canvas& c)
{
	Pen p(c);
	const float k = c.w / W;
	lowK = k;
	p.box(16, 14, W - 32, 364, 28, CARD, 2, EDGE);
	button(c, ON.x, ON.y, ON.w, ON.h, "A", 0xffe2455b, "Next", 21);
	button(c, ALL.x, ALL.y, ALL.w, ALL.h, "Y", 0xff128a6d, "Skip all", 21);
	button(c, OUT.x, OUT.y, OUT.w, OUT.h, "B", 0xffc27f00, "Back", 21);
	const std::string which = sum == 1 ? "Your first visitor" : "Visitor number " + std::to_string(sum);
	if (doing < Unwrap)
	{
		buddies::drawPortrait(c, guest.who, W / 2 - 84, 24, 168, true);
		art->text(c, art->heavy, which, W / 2, 206, 28, INK, 1);
		const std::string what = doing == Rare ? "Only one in a hundred can do this" : doing == Dancing ? std::string("Dances: ") + buddies::danceName(guest.dance)
			: doing == Giving ? "A present for you" : times > 1 ? "Was here before: visit " + std::to_string(times) : "From another Starlight";
		art->text(c, art->bold, what, W / 2, 248, 20, SUB, 1, W - 80);
		if (!both.empty()) { p.box(48, 300, W - 96, 54, 20, PICK); art->text(c, art->heavy, "You both like " + both, W / 2, 313, 20, INK, 1, W - 130); }
		return;
	}
	const meet::Pieces mine_ = pieces(sys).of[page];
	const Small& s = picture_();
	if (!s.all.empty()) blit(c, s.all, (int)(PIC_X * k), (int)(PIC_Y * k));
	const bool there = doing == Cheer || (doing == Fitting && clock - since >= LANDS);	// (until then the new one is still on its way)
	for (int i = 0; i < meet::Pieces::ALL; i++)
	{
		const float x = PIC_X + i % 4 * CELL_W, y = PIC_Y + i / 4 * CELL_H;
		if (mine_.has(i) && (i != came || there)) continue;
		p.box(x + 1.5f, y + 1.5f, CELL_W - 3, CELL_H - 3, 9, (CARD & 0xffffff) | 0xf0000000, 2, EDGE);
		art->text(c, art->heavy, "?", x + CELL_W / 2, y + 24, 24, SUB, 1);
	}
	const float mid = 448, room = 300;
	buddies::drawPortrait(c, guest.who, mid - 56, 24, 112, true);
	art->text(c, art->heavy, Gallery::title(page), mid, 152, 26, INK, 1, room);
	const int n = mine_.count() - (came >= 0 && !there);
	art->text(c, art->bold, std::to_string(n) + " of " + std::to_string(meet::Pieces::ALL) + " pieces", mid, 188, 19, SUB, 1);
	const std::string say = doing == Unwrap ? "What is in it?" : got == meet::Got::Nothing ? "All your pictures are whole. A star for you!" : got == meet::Got::Double ? "You have this one. Three of those become a new one."
		: got == meet::Got::Swapped ? "Your third double: it turns into a new piece!" : "A new piece!";
	float y = 232;
	for (const std::string& l : wrapped(*art, art->heavy, say, (int)(20 * k + .5f), room * k)) { art->text(c, art->heavy, l, mid, y, 20, INK, 1); y += 28; }
	if (doing != Unwrap && got == meet::Got::Double)
		for (int i = 0; i < meet::Pieces::SWAP; i++) p.box(mid - 47 + i * 36, 322, 22, 30, 6, i < doubles - 1 ? 0xffffc53d : TRACK, 2, EDGE);
}

// with everybody who came in: their faces, and who had something new
void Gate::drawAll(Canvas& c)
{
	Pen p(c);
	const size_t n = line_.size();
	int fresh_ = 0;
	for (const Came& q : line_) fresh_ += q.got == meet::Got::New || q.got == meet::Got::Swapped;
	p.box(16, 14, W - 32, 364, 28, CARD, 2, EDGE);
	art->text(c, art->heavy, n == 1 ? "1 visitor came in" : std::to_string(n) + " visitors came in", W / 2, 26, 27, INK, 1);
	art->text(c, art->bold, !fresh_ ? "They were happy to see you" : fresh_ == 1 ? "1 new piece for your pictures" : std::to_string(fresh_) + " new pieces for your pictures", W / 2, 62, 18, SUB, 1);
	const size_t across = n > 5 ? (n + 1) / 2 : n;
	const float size = n > 5 ? 100 : n > 3 ? 112 : 150, step = n > 5 ? 116 : n > 3 ? 118 : 176;
	for (size_t i = 0; i < n && i < 10; i++)
	{
		const size_t row = i / across, many = row ? n - across : across;
		const float x = W / 2 + ((float)(i % across) - ((float)many - 1) / 2) * step, y = n > 5 ? 96 + row * 138.f : 150;
		buddies::drawPortrait(c, line_[i].who, x - size / 2, y, size, true);
		const bool one = line_[i].got == meet::Got::New || line_[i].got == meet::Got::Swapped;
		if (one) star(c, x + size * .36f, y + size * .9f, 13, 0, 0xffffc53d);
	}
	if (!rush) button(c, 16, 392, 608, 74, "A", 0xffe2455b, "Back to the gate");
}

void Gate::drawBottom(Canvas& c)
{
	art->background(c, art->bottomBg);
	Pen p(c);
	const float k = c.w / W;
	if (at == Asking)
	{
		static const char* const SAY[] = { "When another Starlight is near you, your Starfolks visit each other, by Bluetooth.",
			"Others see your Starfolk, a greeting from our list, its dance and a piece of a picture. Never its name, and nothing about you.",
			"Nobody can write to you, and nothing says when or where you met.", "It uses some battery. Ask your parents first." };
		p.box(16, 14, W - 32, 292, 24, CARD, 2, EDGE);
		float y = 26;
		for (const char* one : SAY)
		{
			p.box(36, y + 9, 10, 10, 5, ACCENT);
			for (const std::string& l : wrapped(*art, art->bold, one, (int)(19 * k + .5f), (W - 116) * k)) { art->text(c, art->bold, l, 60, y, 19, INK); y += 26; }
			y += 10;
		}
		button(c, YES.x, YES.y, YES.w, YES.h, "A", 0xffe2455b, "Turn on");
		button(c, NO.x, NO.y, NO.w, NO.h, "B", 0xffc27f00, "Not now");
		return;
	}
	if (at == Visiting) { drawCome(c); return; }
	if (at == Together) { drawAll(c); return; }
	meet::Visitor v;
	meet::read(body(), v, buddies::DANCES, buddies::NRARES);
	int system = 0; uint32_t number_ = 0;
	const std::string star = sys.setting("meet_game", "off") == "on" ? favourite(system, number_) : "";
	const int n = (int)queue.size();
	const std::string less = "\xe2\x80\xb9 ", more = " \xe2\x80\xba";
	const std::string label[ROWS] = { queue.size() ? "Open the gate" : "The gate", "Your greeting", "Your dance", "Your favourite game", "Light for visitors", "Meetwork", "Back" };
	const std::string value[ROWS] = { n ? std::to_string(n) + " waiting" : "Nobody yet", less + meet::GREETINGS[v.greeting] + more, less + buddies::danceName(v.dance) + more,
		star.empty() ? "Not told" : star, sys.visitorLight() ? "On" : "Off", isOn ? "On" : "Off", "" };
	for (int i = 0; i < ROWS; i++)
	{
		const float y = ROW_Y + i * ROW_STEP;
		p.box(16, y, W - 32, ROW_H, 20, i == sel ? PICK : CARD, i == sel ? 4 : 2, i == sel ? ACCENT : EDGE);
		art->text(c, art->heavy, label[i], 40, y + 15, 21, i || n ? INK : SUB);
		art->text(c, art->bold, value[i], W - 40, y + 16, 19, i == 0 && n ? ACCENT : SUB, 2, 320);
	}
}

void Gate::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	drawTop(top, s);
	const bool flies = at == Visiting && doing == Fitting;
	if (!fresh)
	{
		drawBottom(bottom);
		if (flies) { low.w = bottom.w; low.h = bottom.h; low.px.assign(bottom.px.begin(), bottom.px.end()); }
		else low = Picture();
	}
	fresh = true;
	if (!flies || low.empty() || got == meet::Got::Nothing) return;
	// the piece comes in from above, gets smaller on the way, and is in its place; a double goes to the other doubles
	std::copy(low.px.begin(), low.px.end(), bottom.px.begin());
	const float t = (float)(clock - since), k = bottom.w / W, f = clamp01((t - (float)OFF) / (float)(LANDS - OFF)), e = 1 - (1 - f) * (1 - f);
	const bool dbl = came < 0;
	const float toX = dbl ? 448 - 47 + (doubles - 1) * 36 + 11 : PIC_X + (came % 4 + .5f) * CELL_W, toY = dbl ? 337 : PIC_Y + (came / 4 + .5f) * CELL_H;
	const float from = have ? PRESENT_X : W / 2 + 118, x = from + (toX - from) * e, y = -90 + (toY + 90) * e, size = 1 + ((dbl ? 30 / BIG_H : CELL_H / BIG_H) - 1) * e;
	const float after = t - (float)LANDS;
	if (t < OFF) return;
	const Small& s_ = picture_();
	if (after > 0 && !dbl)
	{
		Pen p(bottom);
		const float ring = 1 - gentle((after - .9f) / .6f), big = 5 * (1 - gentle(after / .3f));
		p.box(toX - CELL_W / 2 - 3 - big, toY - CELL_H / 2 - 3 - big, CELL_W + 6 + 2 * big, CELL_H + 6 + 2 * big, 11, 0, 4, (uint32_t)(255 * ring) << 24 | 0xffd54d);
	}
	if (s_.piece >= 0) blit(bottom, s_.big, x * k, y * k, size * k / topK, size * k / topK);
	burst(bottom, toX, toY, after, dbl ? 7 : 14, dbl ? 60 : 110);
}

}
