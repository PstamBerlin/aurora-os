#include "gate.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <fstream>
#include <random>
#include <sstream>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include "pages.h"
#include "plaza.h"

namespace menu {

using namespace aurora;

namespace {

const float FRONT_Y = 432, GATE_Y = 350;
const double WALK = 2.2, WAVE = 3.2, EIGHT = 8 * 60 / 112., GIVE = 3.6;	// seconds each part of a visit takes
const float ROW_Y = 14, ROW_STEP = 66, ROW_H = 57;
const float GUEST_X = 246, HOST_X = 424;		// the visitor and yours, side by side
// Where who waits stands behind the gate, and where who was let in stays: x, the feet, how tall. While it is shut the first
// of them stand beside its bars, not behind them: they would hide the face. Open, the first one is in the middle of it.
struct Spot { float x, y, high; };
const Spot SHUT[] = { { 440, 334, 114 }, { 204, 334, 114 }, { 492, 328, 104 }, { 152, 328, 104 }, { W / 2, 338, 110 } };
const Spot OPEN[] = { { W / 2, 338, 114 }, { 492, 330, 110 }, { 152, 330, 110 }, { 540, 326, 104 }, { 104, 326, 104 } };
const Spot INSIDE[] = { { 60, 432, 150 }, { 116, 398, 138 }, { 30, 376, 126 } };
const size_t LINE = 5, STAY = 3;
// what yours says to a visitor (it stays on this Starlight)
const char* const ANSWERS[] = { "Welcome!", "Come in, come in!", "How nice that you came!", "Good to see you!", "Welcome to my Plaza!", "Make yourself at home!",
	"What a nice surprise!", "Shall we dance?" };
const int NANSWERS = (int)(sizeof ANSWERS / sizeof *ANSWERS);
struct Box { float x, y, w, h; };
const Box YES = { 40, 318, 560, 66 }, NO = { 40, 396, 560, 66 }, ON = { 16, 384, 300, 80 }, OUT = { 324, 384, 300, 80 };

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
	std::string who;
	if (clock - lastAt < 5 && queue.size() && queue.next() == last) queue.welcome(who);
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

// The present is written down before anything is seen of it, and only then they are taken from the gate: whatever
// happens after that, nothing is lost and nobody brings the same piece twice
void Gate::welcome()
{
	const std::string who = queue.next();
	if (who.empty()) { message = isOn ? "Nobody is waiting yet" : "Turn Meetwork on to meet others"; return; }
	meet::Visitor v;
	std::string gone;
	if (!meet::read(who, v, buddies::DANCES, buddies::NRARES)) { tell("welcome " + hexOf(who)); queue.welcome(gone); lineUp(); return; }
	const std::string file = sys.card() + "/aurora-pieces.txt", before = slurp(file);
	meet::Album p = pieces(sys);
	int which = -1, whose = 0;
	const meet::Got g = p.give(v.picture, v.piece, std::random_device()(), whose, which);
	if (g != meet::Got::Nothing && !spit(file, p.save())) { message = "The card is full or can't be written"; return; }
	if (!tell("welcome " + hexOf(who)))
	{
		if (g != meet::Got::Nothing) { if (before.empty()) std::remove(file.c_str()); else spit(file, before); }
		message = "Meetwork isn't running";
		return;
	}
	last = who; lastAt = clock;
	queue.welcome(gone);
	lineUp();
	guest = v; got = g; came = which; page = whose; doubles = p.of[whose].doubles();
	both.clear();
	if (games && v.system)
		for (const Item* i : games())
			if (!i->system.empty() && meet::sameGame(v, systemNumber(i->system), meet::gameNumber(stem(i->key)))) { both = i->title.substr(0, i->title.find(" (")); break; }
	message.clear();
	at = Visiting;
	go(Coming);
}

void Gate::next()
{
	if (doing == Staying) { leave(true); return; }
	Act a = (Act)(doing + 1);
	if (a == Answer && !have) a = Dancing;
	if (a == Rare && guest.rare < 0) a = Giving;
	if (a == Staying && came >= 0) { leave(true); return; }	// (the picture's page shows the piece as it arrives)
	go(a);
}

void Gate::leave(bool show)
{
	at = Waiting;
	sel = Welcome;
	since = clock;
	in.insert(in.begin(), guest.who);
	if (in.size() > STAY) in.pop_back();
	piece = show ? came : -1;
	fresh = false;
}

bool Gate::longEnough() const
{
	const double t = clock - since;
	switch (doing)
	{
	case Coming: return t >= WALK;
	case Greeting: case Answer: return t >= WAVE;
	case Dancing: return t >= EIGHT;
	case Rare: return t >= EIGHT;		// (twice: once to be surprised, once to see it)
	case Giving: return t >= GIVE;
	default: return false;
	}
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
		if (k == Key::B) leave(false);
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
	if (at == Visiting) { if (inside(ON, x, y)) key(Key::A); else if (inside(OUT, x, y)) key(Key::B); return true; }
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
	if (shown && at == Visiting && longEnough()) next();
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
	case Answer: return ANSWERS[mixed(last) % (unsigned)NANSWERS];
	case Rare: return std::string("My rare move: ") + buddies::RARES[guest.rare].name + "!";
	case Giving: return "I brought you a piece of a picture!";
	case Staying: return got == meet::Got::Double ? "Oh, you have this one already!" : "All your pictures are whole already!";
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

	// who waits, behind the gate: now and then one of them waves
	std::vector<buddies::Dancer> all;
	for (size_t i = behind.size(); i-- > 0;)
	{
		const double own = std::fmod(clock + i * 2.3, 9.);
		buddies::Move m = own < WAVE ? waveMove((float)own, (float)WAVE, i & 1) : idle((int)i);
		m.hop *= .5f;		// (their heads stay under the arch)
		const Spot& at_ = (at == Visiting ? OPEN : SHUT)[i];
		all.push_back({ &behind[i], at_.x, at_.y, at_.high, alive(m, (int)i) });
	}
	if (!all.empty()) buddies::drawBuddies(c, all);
	const Sprite& gate = gates[at == Visiting];
	if (!gate.empty()) blit(c, gate, (int)(W / 2 * k) - gate.w / 2, (int)((GATE_Y + 38) * k) - (int)(gate.h * .9f));

	// who came in before, at the side
	all.clear();
	const bool shows = at == Waiting && have && (sel == Hello || sel == Dance);	// yours shows what it will do when it visits somebody
	for (size_t i = std::min(in.size(), STAY); i-- > 0;)
	{
		buddies::Move m = idle((int)i + 5);
		m.mood = buddies::Mood::Happy;
		all.push_back({ &in[i], INSIDE[i].x, INSIDE[i].y, INSIDE[i].high, alive(m, (int)i + 5) });
	}

	float x = W / 2, y = FRONT_Y, talk = 0, head = FRONT_Y;	// talk, head: who is speaking
	const auto tall = [](float foot) { return 150 + (foot - 346) / 82 * 40; };	// (as on the Plaza: nearer is bigger)
	if (at == Visiting)
	{
		const float stands = have ? GUEST_X : W / 2, went = doing == Coming ? (float)std::min(1., t / WALK) : 1;
		x = W / 2 + (stands - W / 2) * went;
		y = GATE_Y + (FRONT_Y - GATE_Y) * went;
		float hx = HOST_X;
		buddies::Move m = idle(0), h = idle(3);
		h.mood = buddies::Mood::Happy;
		if (doing == Coming) { m = walkMove((float)t * 2.4f, 58); h = waveMove((float)t, (float)WALK, true); }
		if (doing == Greeting) m = waveMove((float)t, (float)WAVE, false);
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
		}
		if (doing == Giving)
		{
			const bool given = have && t > 1.9;
			m.pose = { buddies::Hand::Ahead, buddies::Hand::Ahead };
			m.go = (float)(given ? std::max(0., 1 - (t - 1.9) * 2.5) : std::min(1., t * 2.5));
			m.mood = buddies::Mood::Happy;
			h.pose = m.pose;
			h.go = (float)std::min(1., std::max(0., (t - 1.1) * 2.5));
			h.mood = given ? buddies::Mood::Laugh : buddies::Mood::Happy;
		}
		if (doing == Staying) m.mood = buddies::Mood::Laugh;
		if (have) all.push_back({ &mine, hx, FRONT_Y, tall(FRONT_Y), alive(h, 3) });
		all.push_back({ &guest.who, x, y, tall(y), alive(m, 0) });
		talk = doing == Answer ? HOST_X : stands; head = y;
	}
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
	if (at == Visiting && doing == Giving)
	{
		// the piece: a small card in the picture's own violet and gold, out of their hands into yours
		const float up = (float)std::min(1., t * 2.5), size = 38 * up, far = have ? (float)std::min(1., std::max(0., (t - 1.3) / .7)) : 0, over = far * far * (3 - 2 * far);
		const float cx = (have ? GUEST_X : W / 2) + (HOST_X - GUEST_X) * over, cy = FRONT_Y - tall(FRONT_Y) * .235f - 3 * (float)std::sin(clock * 3) - 46 * std::sin(over * 3.14159265f);
		p.box(cx - size / 2 - 5, cy - size / 2 - 5, size + 10, size + 10, 13, 0x66ffd54d);
		p.box(cx - size / 2, cy - size / 2, size, size, 9, 0xff4a2f9e, 3, 0xffffd54d);
		if (up > .9f) art->text(c, art->heavy, "?", cx, cy - 16, 23, 0xffffe28a, 1);
	}
	bubble(c, said(), talk + 60, head - tall(head) - 84);
	std::string line = message;
	if (!s.notice.empty()) line = s.notice;
	if (!line.empty()) { art->news(c, line); return; }
	if (at == Visiting || shows) return;
	// the sign on the gate
	const int n = (int)queue.size();
	const std::string sign = at == Asking ? "Meetwork" : n ? (n == 1 ? "1 visitor is waiting" : std::to_string(n) + " visitors are waiting") : "Nobody is waiting yet";
	const std::string under = at == Asking ? "Starfolks that visit each other" : !isOn ? "Meetwork is off" : onAir ? "Meetwork is on: yours says hello to others" : "Meetwork is on: Bluetooth is starting";
	const float wide = std::max(art->width(art->heavy, sign, (int)(26 * k + .5f)), art->width(art->bold, under, (int)(17 * k + .5f))) / k + 56;
	p.box((W - wide) / 2, 384, wide, 78, 26, CARD, 2, EDGE);
	art->text(c, art->heavy, sign, W / 2, 392, 26, INK, 1);
	art->text(c, art->bold, under, W / 2, 428, 17, SUB, 1);
}

void Gate::drawBottom(Canvas& c)
{
	art->background(c, art->bottomBg);
	Pen p(c);
	const float k = c.w / W;
	auto button = [&](const Box& b, const char* sign, uint32_t color, const std::string& what)
	{
		const float wide = art->width(art->heavy, what, (int)(23 * k + .5f)) / k + 44, x = b.x + (b.w - wide) / 2;
		p.box(b.x, b.y, b.w, b.h, 24, CARD, 2, EDGE);
		p.box(x, b.y + b.h / 2 - 17, 34, 34, 17, color);
		art->text(c, art->heavy, sign, x + 17, b.y + b.h / 2 - 14, 20, 0xffffffff, 1);
		art->text(c, art->heavy, what, x + 44, b.y + b.h / 2 - 16, 23, INK);
	};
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
		button(YES, "A", 0xffe2455b, "Turn on");
		button(NO, "B", 0xffc27f00, "Not now");
		return;
	}
	if (at == Visiting)
	{
		p.box(16, 14, W - 32, 356, 28, CARD, 2, EDGE);
		buddies::drawPortrait(c, guest.who, W / 2 - 84, 24, 168, true);
		art->text(c, art->heavy, "A visitor", W / 2, 208, 28, INK, 1);
		std::string what, more;
		if (doing == Dancing || doing == Rare) what = doing == Rare ? "Only one in a hundred can do this" : std::string("Dances: ") + buddies::danceName(guest.dance);
		else if (doing == Staying) what = got == meet::Got::Double ? "Three you have already become a new one: " + std::to_string(doubles) + " of 3" : "Nothing is missing any more";
		else if (doing == Giving) what = "A present for you";
		else what = "From another Starlight";
		if (!both.empty()) more = "You both like " + both;
		art->text(c, art->bold, what, W / 2, 250, 20, SUB, 1, W - 80);
		if (!more.empty()) { p.box(48, 296, W - 96, 54, 20, PICK); art->text(c, art->heavy, more, W / 2, 309, 20, INK, 1, W - 130); }
		button(ON, "A", 0xffe2455b, doing == Staying ? "Goodbye" : "Go on");
		button(OUT, "B", 0xffc27f00, "Back");
		return;
	}
	meet::Visitor v;
	meet::read(body(), v, buddies::DANCES, buddies::NRARES);
	int system = 0; uint32_t number_ = 0;
	const std::string star = sys.setting("meet_game", "off") == "on" ? favourite(system, number_) : "";
	const int n = (int)queue.size();
	const std::string less = "\xe2\x80\xb9 ", more = " \xe2\x80\xba";
	const std::string label[ROWS] = { "Welcome a visitor", "Your greeting", "Your dance", "Your favourite game", "Light for visitors", "Meetwork", "Back" };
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
	if (!fresh) drawBottom(bottom);
	fresh = true;
}

}
