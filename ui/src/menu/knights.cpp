#include "knights.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <sstream>
#include "../buddies/dances.h"
#include "arena.h"
#include "beasts.h"
#include "media.h"
#include "pages.h"
#include "playkit.h"
#include "plaza.h"
#include "sparks.h"

namespace menu {

using namespace aurora;
using namespace playkit;
using knight::GIANTS;
using knight::PART;
using knight::TEAM;

namespace {

const float PI = 3.14159265f, GROUND = 418, TALL = 132, HIGH = 240;	// (how high a Starfolk and a giant are)
const float DEEP = .36f;						// the floor seen from the side: so much of its depth is left
const double READY = 1.3;						// before it begins
const uint32_t GOLD = 0xffffc53d, OUCH = 0xffe2455b, FINE = 0xff128a6d, SKY = 0xff3f7fe8;
const char* const PARTS[] = { "The meadow", "The castle", "The clouds" };
struct Hint { const char *name, *how; };
const Hint ATTACK[] = { { "He yawns", "Strike him now!" }, { "He lifts it up high!", "Roll out of the lane!" }, { "He is about to stomp!", "Jump when the ring gets to you" }, { "He swings all around!", "Jump, or run out of the circle" },
	{ "He throws balls!", "Strike them back at him" }, { "He eats a cake", "Strike fast and it falls down!" }, { "He drums three times!", "Roll out of each lane" }, { "He is going to run!", "Roll out of his way" }, { "A trick! He waits..", "Not yet.. roll when it comes down" } };
// the round buttons on the lower screen: where they are, and what they do
enum Sign { Strike, Roll, Leap, Together, Cover, Rest, SIGNS };
struct Round { float x, y, r; const char *letter, *what; uint32_t color; };
const Round SIGN[] = { { 572, 226, 46, "A", "Strike", RED }, { 480, 308, 46, "B", "Roll", AMBER }, { 480, 144, 46, "X", "Jump", BLUE }, { 388, 226, 46, "Y", "All", GREEN } };
const float PAD_X = 126, PAD_Y = 226, PAD_R = 92;
const float RAISE_X = 250, RAISE_Y = 336, RAISE_W = 140, RAISE_H = 44, REST_X = 508, REST_W = 116;

float low(float z) { return GROUND + z * DEEP; }
float near(float z) { return 1 + z * .0011f; }

Knights::Member guest(const std::string& body)
{
	Knights::Member m;
	meet::Visitor v;
	meet::read(body, v, buddies::DANCES, buddies::NRARES);
	m.who = v.who; m.body = body;
	return m;
}
Knights::Member native(int which)	// 0 to 2: Starlight's own folk, then the animals
{
	Knights::Member m;
	if (which < 3) { m.own = which; m.who = ourFolk(which); } else m.animal = which - 3;
	return m;
}

void heart(Canvas& c, float x, float y, float size, uint32_t color)
{
	const float k = c.w / W;
	buddies::Brush b(c);
	b.place(x * k, y * k, size * k, size * k);
	b.move(0, .42f).curve(-.7f, -.02f, -.42f, -.52f, 0, -.2f).curve(.42f, -.52f, .7f, -.02f, 0, .42f).fill(color);
}
// a circle on the floor; wide: how thick its line is, 0: all of it
void onFloor(Canvas& c, float x, float y, float r, float wide, uint32_t color)
{
	const float k = c.w / W;
	buddies::Brush b(c);
	b.place(x * k, y * k, k, k);
	b.oval(0, 0, r, r * DEEP);
	if (wide > 0) b.stroke(wide, color); else b.fill(color);
}

}

Knights::Knights(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)), place(1, 1) {}
Knights::~Knights() = default;

int Knights::nextGiant() const { int n = 0; while (n < GIANTS && stars[(size_t)n] > 0) n++; return n; }

std::string Knights::saved(const System& sys)
{
	std::istringstream all(slurp(sys.card() + "/aurora-knights.txt"));
	std::string l, what;
	int n = 0;
	while (std::getline(all, l))
	{
		std::istringstream line(l);
		if (!(line >> what) || what != "stars") continue;
		n = 0;
		for (int s; n < GIANTS && line >> s && s > 0 && s < 4;) n++;
		break;
	}
	return n >= GIANTS ? "All giants happy" : "Giant " + std::to_string(n + 1);
}

void Knights::me(const std::vector<buddies::Buddy>& all)
{
	have = !all.empty();
	if (have) mine = all[0];
	fresh = false;
}

// ---- what is kept ---------------------------------------------------------------------------------------------------

// stars <24 numbers>. (A fight lasts a minute: it isn't kept. The first version wrote more, which is passed over.)
void Knights::load()
{
	stars.assign((size_t)GIANTS, 0);
	std::istringstream all(slurp(file()));
	std::string l;
	while (std::getline(all, l))
	{
		std::istringstream line(l);
		std::string what;
		line >> what;
		if (what == "stars") for (int i = 0, s; i < GIANTS && line >> s; i++) stars[(size_t)i] = s >= 0 && s <= 3 ? s : 0;
	}
}

void Knights::save()
{
	std::string o = "stars";
	for (int s : stars) o += " " + std::to_string(s);
	o += "\n";
	const std::string next = file() + ".new";
	bool ok;
	{ std::ofstream f(next, std::ios::binary); f << o; f.flush(); ok = f.good(); }
	if (ok && !std::rename(next.c_str(), file().c_str())) return;
	std::remove(next.c_str());
	message = "The card is full or can't be written: this isn't kept";
}

// ---- doing ----------------------------------------------------------------------------------------------------------

// Everybody gets their turn: with each giant the row of visitors moves on, and so does who leaps, spins or has the shield
std::vector<Knights::Member> Knights::gather(int number) const
{
	const size_t n = TEAM - 1;
	std::vector<Member> crew;
	for (size_t i = 0; i < book.size() && crew.size() < n; i++) crew.push_back(guest(book[(i + (book.size() > n ? (size_t)number * n : 0)) % book.size()].body));
	static const int ORDER[] = { 0, 6, 4, 1, 7, 5, 2, 3, 8, 10, 9 };
	for (int i = 0; crew.size() < n; i++) crew.push_back(native(ORDER[(i + number * 2) % 11]));
	std::rotate(crew.begin(), crew.begin() + number % (int)n, crew.end());
	return crew;
}

void Knights::prepare(int number)
{
	with = gather(number);
	play = knight::begin(number, slower() && fellTo == number);
	words.clear(); flashes.clear();
	hitAt = ouchAt = shakeAt = landAt = -99; still = late = endAt = 0;
	lid = 0; turn = play.yaw;
}

void Knights::open()
{
	book.clear();
	meet::Book b;
	b.load(slurp(sys.card() + "/aurora-visitors.txt"));
	for (const auto& g : b.guests()) if (!bodyOf(hexOf(g.body)).empty()) book.push_back(g);
	message.clear();
	load();
	falls = 0; fellTo = -1; paused = false; turnAt = -99;
	letGo();
	spot = std::min(GIANTS - 1, nextGiant());
	prepare(spot);
	go(Lineup);
}

void Knights::start(int number)
{
	spot = number;
	prepare(number);
	paused = false;
	letGo();
	go(Fighting);
	ring("knight-start");
}

void Knights::word(const std::string& text, float x, float y, float size, uint32_t color)
{
	if (words.size() > 7) words.erase(words.begin());
	// (two numbers at the same place would be one that nobody can read)
	const float aside = size < 45 && text.size() < 3 ? 40 * (chance(cued + (int)words.size(), 7) - .5f) : 0;
	words.push_back({ x + aside, y, size, text, color, clock });
}

// What the rules tell. Several things may happen at once, and only the one that matters most is heard
void Knights::hear()
{
	static const struct { const char* click; int much; } SOUND[] = { { "knight-swing", 1 }, { "knight-hit", 4 }, { "knight-perfect", 6 }, { "knight-clonk", 5 }, { "knight-jump", 2 }, { "knight-roll", 2 }, { "knight-ouch", 9 }, { "knight-block", 7 }, { "knight-parry", 8 }, { "knight-block", 7 },
		{ "knight-wind", 5 }, { "knight-slam", 6 }, { "knight-slam", 6 }, { "knight-roll", 5 }, { "knight-throw", 4 }, { "knight-hit", 6 }, { "knight-wind", 5 }, { "knight-yawn", 5 }, { "knight-snack", 5 }, { "knight-miss", 5 }, { "knight-perfect", 7 }, { "knight-hit", 1 }, { "knight-miss", 3 }, { "knight-ouch", 7 },
		{ "knight-full", 8 }, { "knight-all", 10 }, { "knight-all", 11 }, { "knight-miss", 11 } };
	int best = 0;
	for (const knight::Told& e : play.told)
	{
		const auto& s = SOUND[e.what];
		if (s.much > best) { best = s.much; ring(s.click); }
		const float x = e.x, y = low(e.z) - e.y;
		const auto flash = [&](int kind) { if (flashes.size() > 11) flashes.erase(flashes.begin()); flashes.push_back({ kind, x, y, clock }); };
		const auto quake = [&](float much) { shakeAt = clock; shake = much; };
		switch (e.what)
		{
		case knight::Hit: hitAt = clock; still = .045; flash(0); word(std::to_string(e.much), x, y - 26, 30, 0xffffffff); break;
		case knight::Big: hitAt = clock; still = .08; flash(1); quake(4); word(std::to_string(e.much), x, y - 30, 42, GOLD); break;
		case knight::Helped: hitAt = std::max(hitAt, clock - .1); flash(0); word(std::to_string(e.much), x, y - 20, 20, 0xffe4dcff); break;
		case knight::Clonk: still = .04; flash(2); word("CLONK!", x, y - 24, 25, 0xffd5dcea); break;
		case knight::Returned: flash(1); word("Back to you!", x, y - 30, 22, 0xffffffff); break;
		case knight::Ouch: ouchAt = clock; still = .09; quake(7); flash(3); word("Ouch!", x, y - 66, 27, 0xffff8d9c); break;
		case knight::Shoved: quake(4); word("Hey!", play.x, low(play.z) - 250, 26, 0xffffffff); break;
		case knight::Blocked: quake(3); flash(2); word("Blocked", x, y - 60, 22, 0xffbfe0ff); break;
		case knight::Parry: still = .16; quake(5); flash(4); word("Perfect block!", x, y - 66, 29, GOLD); break;
		case knight::Covered: quake(3); flash(4); word("A friend jumped in!", x, y - 66, 23, 0xffbfe0ff); break;
		case knight::Winding: if (e.much != knight::Yawn) word("!", x, low(e.z) - 262, 46, e.much == knight::Snack ? GOLD : 0xffff8d9c); break;
		case knight::Slammed: case knight::Stomped: landAt = clock; quake(9); flash(5); break;
		case knight::Dropped: flash(1); word("His cake fell down!", x, y - 40, 25, GOLD); break;
		case knight::Ate: word("Yum! +" + std::to_string(e.much), x, y - 40, 26, 0xffff8d9c); break;
		case knight::Full: message = "The cheer is full: press Y, all together!"; break;
		case knight::All: message.clear(); word("All together!", W / 2, 150, 38, GOLD); break;
		default: break;
		}
	}
	play.told.clear();
}

void Knights::act(int sign)
{
	switch (sign)
	{
	case Strike: next.strike = true; break;
	case Roll: next.roll = true; break;
	case Leap: next.jump = true; break;
	case Together: next.all = true; if (play.cheer < knight::CHEER && play.together < 0) { message = "Fill the stars first: hit him, and dodge"; fresh = false; } break;
	default: break;
	}
}

bool Knights::pause()
{
	if (at != Fighting || play.over()) return false;
	paused = !paused;
	letGo();
	fresh = false;
	return true;
}

void Knights::over()
{
	const bool won = play.won();
	if (won) stars[(size_t)play.number] = std::max(stars[(size_t)play.number], play.stars());
	if (won) falls = 0; else { falls = fellTo == play.number ? falls + 1 : 1; fellTo = play.number; }
	deck.clear();
	for (int i = 0; i < buddies::DANCES; i++) deck.push_back(i);
	std::shuffle(deck.begin(), deck.end(), std::mt19937(std::random_device()()));
	message.clear();
	for (int i = 0; i <= TEAM; i++) last[i] = spotOf(i);
	letGo();
	go(Over);
	save();
	ring(won ? play.number % PART == PART - 1 ? "knight-cheer" : "knight-win" : "knight-end");
}

bool Knights::lineupKey(Key k)
{
	if (k == Key::B) return false;
	int to = spot;
	if (k == Key::Left) to--;
	if (k == Key::Right) to++;
	if (k == Key::Up) to -= PART;
	if (k == Key::Down) to += PART;
	if (to != spot && to >= 0 && to < GIANTS) { spot = to; prepare(spot); turnAt = clock; }
	if (k != Key::A) return true;
	if (!openGiant(spot)) { message = "First cheer up the giant before"; ring("bump"); return true; }
	start(spot);
	return true;
}

void Knights::overKey(Key k)
{
	if (clock - since < .8) return;			// (still striking)
	const bool on = play.won() && play.number + 1 < GIANTS;
	if (k == Key::B) { spot = on ? play.number + 1 : play.number; prepare(spot); turnAt = clock; go(Lineup); return; }
	if (k == Key::A || k == Key::X) start(k == Key::A && on ? play.number + 1 : play.number);
}

bool Knights::key(Key k)
{
	if (busy())
	{
		// (a direction that is held down comes again and again: that is one press)
		const bool was = held[(int)k];
		held[(int)k] = true;
		if (was) return true;
		if (k == Key::A) act(Strike);
		if (k == Key::B) act(Roll);
		if (k == Key::X) act(Leap);
		if (k == Key::Y) act(Together);
		return true;
	}
	message.clear();
	fresh = false;
	if (at == Lineup) return lineupKey(k);
	if (at == Over) { overKey(k); return true; }
	if (k == Key::A) pause();
	if (k == Key::X) start(play.number);
	if (k == Key::B) { paused = false; spot = play.number; prepare(spot); turnAt = clock; go(Lineup); }
	return true;
}

void Knights::release(Key k) { held[(int)k] = false; }
void Knights::letGo() { std::fill(std::begin(held), std::end(held), false); next = knight::Input(); finger = Off; padX = padY = 0; lit = -1; }

bool Knights::touchDown(float x, float y)
{
	if (!busy()) return false;
	finger = Else; fresh = false;
	for (int i = 0; i < 4; i++) if (std::hypot(x - SIGN[i].x, y - SIGN[i].y) < SIGN[i].r + 8) { lit = i; act(i); return true; }
	if (x >= RAISE_X && x < RAISE_X + RAISE_W && y >= RAISE_Y - 6 && y < RAISE_Y + RAISE_H + 6) { finger = Raise; lit = Cover; return true; }
	if (x >= REST_X && y >= BUTTON_Y) { lit = Rest; return true; }
	if (x < 246 && y < BUTTON_Y - 8 && y > 90) { finger = Pad; touchMove(x, y); }
	return true;
}
void Knights::touchMove(float x, float y)
{
	if (finger != Pad) return;
	const float dx = (x - PAD_X) / 52, dy = (y - PAD_Y) / 52, far = std::hypot(dx, dy);
	padX = far < .25f ? 0 : dx / std::max(1.f, far); padY = far < .25f ? 0 : dy / std::max(1.f, far);
	fresh = false;
}
bool Knights::touchUp(float x, float y)
{
	if (finger != Off)
	{
		const bool rest = lit == Rest && x >= REST_X && y >= BUTTON_Y;
		finger = Off; padX = padY = 0; lit = -1; fresh = false;
		if (rest) pause();
		return true;
	}
	if (at == Fighting) { if (!paused) return true; const int b = hit(THREE, 3, x, y); return b < 0 ? true : key(b == 0 ? Key::A : b == 1 ? Key::X : Key::B); }
	message.clear();
	fresh = false;
	if (const int b = hit(THREE, 3, x, y); b >= 0)
	{
		if (at == Lineup) return b == 1 ? true : key(b ? Key::B : Key::A);
		return key(b == 0 ? Key::A : b == 1 ? Key::X : Key::B);
	}
	if (at == Lineup)
	{
		const int c = (int)std::floor((x - 24) / 74), r = (int)std::floor((y - 56) / 106);
		if (c < 0 || c >= PART || r < 0 || r > 2) return true;
		if (r * PART + c == spot) return key(Key::A);
		spot = r * PART + c; prepare(spot); turnAt = clock;
	}
	return true;
}

bool Knights::tick(double now)
{
	if (clock == 0) since = now;
	float dt = (float)std::max(0., std::min(.1, now - clock));	// (after a long wait it goes on where it was)
	clock = now;
	if (at != Fighting) return true;
	if (paused) { since += dt; return true; }
	words.erase(std::remove_if(words.begin(), words.end(), [&](const Word& w) { return clock - w.at > 1; }), words.end());
	flashes.erase(std::remove_if(flashes.begin(), flashes.end(), [&](const Flash& f) { return clock - f.at > 1; }), flashes.end());
	// the lid goes to its place, and he turns, a little behind the rules
	const int guard = play.guard();
	lid += ((guard != knight::None ? 1.f : 0.f) - lid) * std::min(1.f, dt * 11);
	if (guard != knight::None) { const float to = giantPlace(guard == knight::Head ? 0 : 1); lidY = lid < .2f ? to : lidY + (to - lidY) * std::min(1.f, dt * 12); }
	const float to = play.phase == knight::Wind && play.doing == knight::Sweep ? play.aim + 1.5f * gentle(play.t / play.most * 1.4f) : std::max(-1.12f, std::min(1.12f, play.yaw));	// (his face can always be seen)
	turn = play.phase == knight::Blow && play.doing == knight::Sweep ? play.yaw : turn + std::max(-9 * dt, std::min(9 * dt, to - turn));
	if (t() < READY) { next = knight::Input(); return true; }
	if (play.over()) { if (endAt <= 0) endAt = clock; if (clock - endAt > 1.3) over(); return true; }
	if (still > 0) { still -= dt; if (still > 0) return true; dt = (float)-still; still = 0; }
	next.x = (float)held[(int)Key::Right] - (float)held[(int)Key::Left] + padX;
	next.z = (float)held[(int)Key::Down] - (float)held[(int)Key::Up] + padY;
	if (const float push = std::hypot(next.x, next.z); push > 1) { next.x /= push; next.z /= push; }
	next.shield = held[(int)Key::L] || held[(int)Key::R] || finger == Raise;
	for (late += dt; late >= knight::STEP; late -= knight::STEP)
	{
		play.step(knight::STEP, player ? player(play) : next);
		next.strike = next.jump = next.roll = next.all = false;
	}
	hear();
	return true;
}

// ---- how it looks ---------------------------------------------------------------------------------------------------

void Knights::portrait(Canvas& c, int who, float x, float y, float size)
{
	const Member* m = member(who);
	if ((m && m->animal >= 0) || (!m && !have))
	{
		const int kind = m ? m->animal : STARLET;
		const float s = c.w / W, k = size / (m ? 290 : 380) * s;
		auto it = std::find_if(heads.begin(), heads.end(), [&](const Head& h) { return h.kind == kind && h.k == k; });
		if (it == heads.end())
		{
			BeastPose pose;
			pose.headOnly = true; pose.yaw = .2f;
			if (heads.size() > 11) heads.clear();
			heads.push_back({ kind, k, beastPicture(kind, pose, k) });
			it = heads.end() - 1;
		}
		putDown(c, it->picture, x * s, y * s + (m ? 285 : 190) * k);
		return;
	}
	if (buddies::drawPortrait(c, m ? m->who : mine, x - size / 2, y - size / 2, size, paints > 0)) return;
	paints--;
}

void Knights::hearts(Canvas& c, float x, float y, float size)
{
	for (int i = 0; i < knight::HEARTS; i++) heart(c, x + i * size * 1.12f, y, size, i < play.hearts ? OUCH : faded(0xff1b1350, .22f));
}

// The meadow, the castle's yard or the clouds, and who looks on. Made once for each giant. down: the ground shakes
void Knights::arena(Canvas& c, float down)
{
	const int part = (at == Lineup ? spot : play.number) / PART;
	std::vector<int> looksOn;
	for (int i = 0; i < ANIMALS; i++) if (std::none_of(with.begin(), with.end(), [&](const Member& m) { return m.animal == i; })) looksOn.push_back(i);
	std::string key = std::to_string(part) + " " + std::to_string(c.w);
	for (int i : looksOn) key += " " + std::to_string(i);
	if (key != placeFor && !soon.valid())
	{
		soonFor = key;
		soon = std::async(std::launch::async, [part, looksOn, w = c.w, h = c.h] { Canvas q(w, h); paintArena(q, part, looksOn, GROUND); return q; });
	}
	// (building it takes a handheld half a second. Leafing through the giants doesn't wait for it: the last place stays until then)
	if (soon.valid() && (at != Lineup || placeFor.empty() || soon.wait_for(std::chrono::seconds(0)) == std::future_status::ready))
	{
		place = soon.get(); placeFor = soonFor;
		if (key != placeFor && at != Lineup) { paintArena(place, part, looksOn, GROUND); placeFor = key; }
	}
	const int by = (int)std::lround(down * c.w / W);
	for (int y = 0; y < c.h; y++) std::copy_n(&place.px[(size_t)std::max(0, std::min(c.h - 1, y - by)) * c.w], c.w, &c.px[(size_t)y * c.w]);
}

// Where somebody is: the four, and TEAM for the giant
Knights::Spot Knights::spotOf(int who) const
{
	static const Spot HOME[TEAM + 1] = { { 250, 34, 0 }, { 186, -34, 0 }, { 118, 34, 0 }, { 56, -34, 0 }, { 490, 0, 0 } };
	if (at == Lineup) return HOME[who];
	if (at == Over)
	{
		const float u = gentle((float)t() / .7f);
		return { last[who].x + (HOME[who].x - last[who].x) * u, last[who].z + (HOME[who].z - last[who].z) * u, last[who].lift * (1 - u) };
	}
	if (who == TEAM) return { play.x, play.z, play.hop };
	Spot s = who ? Spot{ play.mate[who - 1].x, play.mate[who - 1].z, play.mate[who - 1].y } : Spot{ play.me.x, play.me.z, play.me.y };
	if (play.together >= 0)		// (all four fly at him from where they stand, and back again)
	{
		const float u = play.together, there = gentle(u / .72f) * (1 - gentle((u - .95f) / .5f)), a = -1.2f + who * .75f;
		s.x += (play.x + std::sin(a) * 92 - s.x) * there; s.z += (play.z + 30 + std::cos(a) * 40 - s.z) * there;
		s.lift = 150 * std::sin(PI * clamp01(u / .8f)) + 40 * std::sin(PI * clamp01((u - .9f) / .5f));
	}
	return s;
}

// the giant as he stands now
Stand Knights::stand() const
{
	Stand s;
	const Spot here = spotOf(TEAM);
	const float breath = (float)std::sin(clock * 2.1), u = play.t / std::max(.01f, play.most), h = play.t;
	s.x = here.x; s.y = low(here.z); s.size = HIGH * near(here.z);
	s.squash = .025f * breath;
	s.blink = std::fmod(clock + 1.3, 3.7) < .13;
	if (at == Lineup) { s.lean = .02f * breath; return s; }
	s.grumpy = clamp01(play.mood / (float)knight::moodOf(play.number));
	if (at == Over)
	{
		if (!play.won()) { s.tool = .5f + .5f * (float)std::sin(clock * 4); s.lean = .03f * (float)std::sin(clock * 4); return s; }
		s.sits = s.laughs = true;
		s.clap = .5f + .5f * (float)std::sin(clock * 12);
		s.squash = .04f * (float)std::fabs(std::sin(clock * 6));
		return s;
	}
	s.yaw = turn; s.hop = here.lift; s.lid = lid; s.lidY = lidY;
	const float side = turn < 0 ? -1.f : 1.f;
	const auto down = [&](float held) { s.tool = -1 + gentle((h - held) / .45f); };
	switch (play.phase)
	{
	case knight::Stroll: if (here.lift > 0) s.lean = .05f * (float)std::sin(play.time * 7); break;
	case knight::Wind:
		switch (play.doing)
		{
		case knight::Slam: case knight::Trick: case knight::Drum:
		{
			const float falls = clamp01((h - (play.most - .1f)) / .1f);
			s.tool = play.doing == knight::Drum && play.left < 3 ? -1 + 2 * gentle(u / .5f) : gentle(u * (play.doing == knight::Trick ? 2.6f : 1.8f));
			s.tool += (-1 - s.tool) * falls;
			s.lean = -side * .1f * gentle(u);
			if (play.doing == knight::Trick && u > .4f && u < .9f) s.lean += .025f * (float)std::sin(clock * 26);	// (he holds it up there and shakes)
			break;
		}
		case knight::Stomp: s.squash = u < .55f ? .24f * gentle(u / .5f) : -.1f; break;
		case knight::Sweep: s.tool = -.75f * gentle(u * 2); s.squash = .1f * gentle(u); break;
		case knight::Throw: s.tool = gentle(u * 1.6f); break;
		case knight::Charge: s.squash = .16f * gentle(u) + .02f * (float)std::sin(clock * 30); s.lean = -side * .12f * gentle(u); break;
		default: break;
		}
		break;
	case knight::Blow:
		switch (play.doing)
		{
		case knight::Sweep: s.tool = -.9f; break;
		case knight::Throw: s.tool = play.left ? 1 - 2 * std::exp(-9 * h) : -std::exp(-4 * h); break;
		case knight::Charge: s.lean = side * .2f; break;
		case knight::Yawn: s.yawns = h < 1.4f; s.lean = -.06f * std::sin(h * 2.4f); break;
		default: s.eats = true; s.squash += .05f * (float)std::fabs(std::sin(clock * 9)); break;
		}
		break;
	default:
		if (play.doing == knight::Slam || play.doing == knight::Drum || play.doing == knight::Trick) down(.5f);
		if (play.doing == knight::Stomp) s.squash += .34f * std::exp(-6 * h) * std::cos(h * 16);
		s.squash += .035f * (float)std::sin(clock * 9);				// (out of breath)
		if (play.phase == knight::Dizzy) { s.lean = .13f * (float)std::sin(clock * 5); s.ouch = h < .5f; }
		break;
	}
	if (const float since = (float)(clock - hitAt); since < .5f)
	{
		s.ouch = since < .3f || play.over();
		s.squash += .2f * std::exp(-7 * since) * std::cos(since * 26); s.lean -= side * .13f * std::exp(-6 * since);
	}
	if (play.won()) { const float e = endAt > 0 ? (float)(clock - endAt) : 0; s.ouch = e < .6f; s.laughs = !s.ouch; s.grumpy = 0; s.lean = .14f * std::sin(e * 9) * (1 - gentle(e)); }
	return s;
}

// how one of the four moves; lift: up from the floor
buddies::Move Knights::pose(int who, float& lift) const
{
	using buddies::Hand;
	const float now = (float)std::fmod(clock, 600.), run = (float)std::fmod(play.time, 600.f);
	buddies::Move m;
	m.time = now + who;
	m.holds = buddies::Move::Sword | buddies::Move::Shield;
	m.pose = { Hand::Chest, Hand::Ahead };
	m.yaw = .95f; m.blade = .45f + .07f * std::sin(now * 2.2f + who * 1.3f); m.bob = 2 * std::sin(now * 2.2f + who);
	m.blink = std::fmod(now + who * .9f, 4.1f) < .13f;
	lift = spotOf(who).lift;
	if (at != Fighting)
	{
		if (at == Over && !play.won()) { m.squat = .9f; m.pose = { Hand::Clap, Hand::Clap }; m.holds = 0; m.mood = who & 1 ? buddies::Mood::Dizzy : buddies::Mood::Shy; m.yaw = .5f; }
		return m;
	}
	const knight::Hero& h = play.me;
	const knight::Mate* mate = who ? &play.mate[who - 1] : nullptr;
	const float goX = mate ? mate->goX : h.goX, goZ = mate ? mate->goZ : h.goZ, fast = std::hypot(goX, goZ), swing = mate ? mate->swing : h.swing, down = mate ? mate->down : h.down;
	m.yaw = mate ? mate->yaw : h.yaw;
	if (play.together >= 0)
	{
		const float u = play.together, hit = clamp01((u - .66f) / .12f);
		m.yaw = std::atan2(play.x - spotOf(who).x, play.z - spotOf(who).z + 1); m.was = m.pose = { Hand::Out, Hand::Top }; m.blade = -.8f + 2.5f * hit;
		if (hit > 0) { m.pose.right = Hand::Ahead; m.go = hit; }
		m.mood = buddies::Mood::Laugh;
		return m;
	}
	if (down >= 0)
	{
		m.squat = .85f * (1 - gentle((down - (mate ? 1.5f : .6f)) / .3f)); m.pose = { Hand::Down, Hand::Down }; m.blade = 2; m.mood = buddies::Mood::Dizzy; m.sway = -.14f * std::exp(-3 * down);
		return m;
	}
	if (fast > 20 && lift < 4) { m.stride = std::sin(run * (fast > 150 ? 17 : 11) + who); m.bob = 3 * std::fabs(std::sin(run * 17 + who)); m.pose.right = Hand::Side; m.blade = .8f; }
	if (lift > 4) { m.pose = { Hand::Out, Hand::Up }; m.blade = 0; m.stride = .5f; m.mood = buddies::Mood::Happy; }
	if (!mate && h.roll >= 0)
	{
		const float u = clamp01(h.roll / .4f);
		m.flip = u; m.squat = .8f * std::sin(PI * u); m.pose = { Hand::Chest, Hand::Chest }; m.blade = .3f; m.stride = 0; lift += 10 * std::sin(PI * u);
		return m;
	}
	if (!mate && h.shield)
	{
		m.pose = { Hand::Ahead, Hand::Side }; m.blade = .3f; m.yaw += .3f; m.squat = .22f; m.nod = .12f;
		if (h.tired > 1.6f) m.sway = .03f * std::sin(now * 34);		// (the arm gets heavy)
		return m;
	}
	if (swing >= 0)
	{
		const int way = mate ? who == 2 ? 2 : who == 1 ? 0 : 1 : h.combo;
		const float u = clamp01((swing - .03f) / .1f), all = clamp01(swing / (way == 2 ? .4f : .3f));
		m.stride = .7f; m.mood = buddies::Mood::Own;
		if (way == 0) { m.was = { m.pose.left, Hand::Top }; m.pose.right = Hand::Ahead; m.go = u; m.blade = -.8f + 2.6f * u; m.nod = .1f * u; }
		if (way == 1) { m.was = m.pose = { Hand::Chest, Hand::Out }; m.blade = PI / 2; m.yaw += 1.1f - 2.2f * gentle(u); }
		if (way == 2) { m.was = m.pose = { Hand::Out, Hand::Out }; m.blade = PI / 2; m.yaw += 2 * PI * gentle(all); m.squat = .2f; m.stride = 0; }
	}
	if (play.won()) m.mood = buddies::Mood::Laugh;
	if (play.lost()) m.mood = buddies::Mood::Wow;
	return m;
}

// Where something is about to come down is painted on the floor: it fills up, and when it is full it happens
void Knights::floor(Canvas& c, float down)
{
	if (at != Fighting || play.over()) return;
	const float k = c.w / W, u = clamp01(play.t / play.most), x = play.x, y = low(play.z) + down;
	const bool close = u > .72f;
	const uint32_t color = close ? OUCH : GOLD;
	if (play.phase == knight::Wind)
	{
		const float seen = clamp01(play.t / .15f);
		if (play.doing == knight::Slam || play.doing == knight::Trick || play.doing == knight::Drum || play.doing == knight::Charge)
		{
			const float a = std::sin(play.aim), b = std::cos(play.aim), from = 60, to = play.doing == knight::Charge ? 520 : play.REACH + 26, wide = play.doing == knight::Charge ? 62 : play.WIDE + 6;
			const auto lane = [&](float far, uint32_t fill, float edge)
			{
				buddies::Brush q(c);
				q.place(x * k, y * k, k, k);
				const auto put = [&](float along, float side, bool first) { const float X = a * along + b * side, Y = (b * along - a * side) * DEEP; if (first) q.move(X, Y); else q.line(X, Y); };
				put(from, -wide, true); put(far - 24, -wide, false); put(far, -wide + 24, false); put(far, wide - 24, false); put(far - 24, wide, false); put(from, wide, false); put(from, -wide, false);
				if (edge > 0) q.stroke(edge, fill); else q.fill(fill);
			};
			lane(to, faded(color, .28f * seen), 0);
			lane(from + (to - from) * std::max(.12f, u), faded(color, .45f * seen), 0);
			lane(to, faded(0xffffffff, .8f * seen), 2.5f);
		}
		if (play.doing == knight::Sweep || play.doing == knight::Stomp)
		{
			const float r = play.doing == knight::Sweep ? play.ROUND : 96;
			onFloor(c, x, y, r, 0, faded(color, .26f * seen));
			onFloor(c, x, y, r * std::max(.1f, u), 0, faded(color, .36f * seen));
			onFloor(c, x, y, r, 2.5f, faded(0xffffffff, .8f * seen));
		}
	}
	if (play.wave >= 0)
	{
		const float r = play.wave, a = 1 - gentle((r - 330) / 100), wy = low(play.waveZ) + down;
		onFloor(c, play.waveX, wy, r, 22, faded(OUCH, .4f * a)); onFloor(c, play.waveX, wy, r, 11, faded(GOLD, .9f * a)); onFloor(c, play.waveX, wy - 3, r, 4, faded(0xffffffff, .95f * a));
	}
}

// Everybody in the order of who stands behind whom
void Knights::team(Canvas& c, float down)
{
	const float k = c.w / W, now = (float)std::fmod(clock, 600.);
	const bool party = at == Over && play.won() && t() > .7;
	Pen p(c);
	Stand st = stand();
	if (at == Lineup) { const float in = spring(clamp01((float)(clock - turnAt) / .7f)); st.x += 60 * (1 - in); }
	const float floorOf = st.y;
	st.y += down;
	const Giant g = giantOf(at == Lineup ? spot : play.number);
	std::future<glow::Picture> he = std::async(std::launch::async, [g, st, k] { return giantPicture(g, st, k); });

	std::vector<buddies::Dancer> all;
	struct Thing { float at; std::function<void()> put; };
	std::vector<Thing> things;		// all that isn't a Starfolk
	things.push_back({ floorOf, [&] { putGiant(c, he.get(), st); } });
	struct Order { float at; buddies::Dancer d; };
	std::vector<Order> order;
	std::vector<std::shared_future<glow::Picture>> kept;
	const bool blinks = at == Fighting && play.me.down < 0 && play.me.safe > 0 && clock - ouchAt < 2.2 && std::fmod(clock, .2) < .08;
	for (int i = 0; i < TEAM; i++)
	{
		if (!i && blinks) continue;		// (nothing can happen to them just now)
		const Spot s = spotOf(i);
		float lift, x = s.x;
		buddies::Move m = pose(i, lift);
		if (party)
		{
			float dx = x;
			m = buddies::partyMove(deck, i, -1, "", (t() - .7) * 104. / 60, dx);
			x = std::max(48.f, dx); m.mood = i & 1 ? buddies::Mood::Happy : buddies::Mood::Laugh; m.time = now + i; m.holds = buddies::Move::Sword; m.blade = .1f;
		}
		const float y = low(s.z), size = near(s.z), small = size * (1 - std::min(.45f, lift / 260));
		p.box(x - 27 * small, y + down - 6 * small, 54 * small, 12 * small, 6 * small, 0x48150f30);
		if (!i && at == Fighting) onFloor(c, x, y + down, 32 * size, 3, faded(0xffffffff, .85f));	// (this is you)
		if (animal(i))
		{
			const Member* w = member(i);
			BeastPose b;
			b.yaw = m.yaw + 2 * PI * m.flip; b.blade = m.blade; b.blink = m.blink; b.sword = true; b.shield = !party;
			b.cheers = party; b.color = FEAST[(i * 2 + 1) % 6] & 0xffffff;
			// (each is painted beside the others, as Starfolks are)
			std::shared_future<glow::Picture> f = std::async(std::launch::async, [kind = w ? w->animal : STARLET, b, k = .3f * k * TALL / 158 * size] { return beastPicture(kind, b, k); }).share();
			things.push_back({ y, [&c, f, x, Y = y - lift + down, k] { putDown(c, f.get(), x * k, Y * k); } });
		}
		else { const Member* w = member(i); order.push_back({ y, { w ? &w->who : &mine, x, y - lift + down, TALL * size, m } }); }
	}
	for (const knight::Ball& b : play.balls) if (at == Fighting)
	{
		const float y = low(b.z), size = near(b.z);
		p.box(b.x - 15 * size, y + down - 4, 30 * size, 8, 4, 0x48150f30);
		things.push_back({ y, [&, b, y] { putDown(c, toy, b.x * k, (y - b.y + down) * k); } });
		if (toyFor != k)
		{
			Parts on;
			ball(buddies::piece(on, 0xff5f86, .5f), { 0, 0, 0 }, { 23, 23, 23 }, 12, 18);
			hoop(buddies::piece(on, 0xffffff, .5f), { 0, 0, 0 }, { .8f, .6f, 0 }, { 0, 0, 1 }, 21, 5, 26);
			ball(buddies::piece(on, 0xffd23f, .6f), { 0, 0, 14 }, { 11, 11, 11 }, 8, 12);
			toy = picture(on, glow::Place(), k); toyFor = k;
		}
	}
	std::stable_sort(order.begin(), order.end(), [](const Order& a, const Order& b) { return a.at < b.at; });
	std::stable_sort(things.begin(), things.end(), [](const Thing& a, const Thing& b) { return a.at < b.at; });
	for (const Order& o : order) all.push_back(o.d);
	size_t done = 0;
	const auto upTo = [&](float y) { while (done < things.size() && things[done].at <= y) things[done++].put(); };
	buddies::drawBuddies(c, all, 1, false, {}, [&](size_t i) { upTo(order[i].at); });
	upTo(1e9f);
}

// what flies about in front of them
void Knights::over(Canvas& c, float down)
{
	const float k = c.w / W;
	if (at != Fighting) return;
	Pen p(c);
	const knight::Hero& h = play.me;
	const float hx = h.x, hy = low(h.z) - h.y + down;
	if (h.swing > .02f && h.swing < .24f && play.together < 0)	// the way the sword went
	{
		const float u = (h.swing - .02f) / .22f, a = .85f * (1 - u) * (1 - u), sx = std::sin(h.yaw), side = sx < 0 ? -1.f : 1.f;
		buddies::Brush b(c);
		if (h.combo == 0) { b.place((hx + side * 14) * k, (hy - 58) * k, side * k, k); b.move(-6, -72).curve(66, -66, 82, 0, 52, 46).curve(62, 0, 44, -44, -6, -72).fill(faded(0xffffffff, a)); }
		else if (h.combo == 1) { b.place((hx + side * 10) * k, (hy - 46) * k, side * k, k); b.move(-20, -22).curve(70, -44, 104, 0, 10, 30).curve(72, 2, 48, -22, -20, -22).fill(faded(0xffffffff, a)); }
		else { b.place(hx * k, (hy - 46) * k, k, k); b.oval(0, 0, 74 + 22 * u, 26 + 8 * u).stroke(15 * (1 - u) + 1, faded(GOLD, a)); b.oval(0, 0, 74 + 22 * u, 26 + 8 * u).stroke(6 * (1 - u) + 1, faded(0xffffffff, a)); }
	}
	if (play.together < 0 && !play.over())		// (in the crowd: this is you)
	{
		const float y = hy - TALL * near(h.z) - 14 + 3 * (float)std::sin(clock * 5);
		buddies::Brush b(c);
		b.place(hx * k, y * k, k, k);
		b.move(-11, -9).line(11, -9).line(0, 8).line(-11, -9).stroke(5, 0xffffffff); b.move(-11, -9).line(11, -9).line(0, 8).fill(ACCENT);
	}
	if (h.shield)
	{
		const float side = std::sin(h.yaw) < 0 ? -1.f : 1.f, a = h.raised < .24f ? 1 : .5f, y = hy - 52;
		buddies::Brush b(c);
		b.place((hx + side * 22) * k, y * k, side * k, k);
		b.move(0, -56).curve(44, -40, 44, 40, 0, 56).stroke(8, faded(h.raised < .24f ? GOLD : 0xff6fb6ff, a * .6f)); b.move(0, -56).curve(44, -40, 44, 40, 0, 56).stroke(3, faded(0xffffffff, a));
	}
	const Stand st = stand();
	const float gx = st.x, gy = st.y - st.hop + down;
	if (play.phase == knight::Dizzy && !play.over()) for (int i = 0; i < 5; i++) { const float a = (float)clock * 4 + i * 2 * PI / 5; star(c, gx + 62 * std::cos(a), gy - HIGH * 1.02f + 15 * std::sin(a), 11 + 3 * std::sin(a), a, GOLD); }
	// the ticklish place
	const knight::Plan plan = play.plan();
	if (plan.itch != knight::None && !play.over() && play.phase != knight::Dizzy && t() > READY)
	{
		const float y = gy + giantPlace(plan.itch == knight::Head ? 0 : 1) * st.size, x = gx + std::sin(turn) * 34, f = (float)std::fmod(clock, 1.2) / 1.2f;
		ringOf(p, x, y, 12 + 14 * f, 0, 3, faded(GOLD, 1 - f));
		star(c, x, y, 16 + 2.5f * (float)std::sin(clock * 7), .25f * (float)std::sin(clock * 5), 0xffffffff);
		star(c, x, y, 12 + 2 * (float)std::sin(clock * 7), .25f * (float)std::sin(clock * 5), GOLD);
	}
	for (const Flash& f : flashes)
	{
		const float e = (float)(clock - f.at), y = f.y + down;
		if (f.kind == 0) burst(c, f.x, y, e * 2.2f, 7, 62, 0xffffffff);
		if (f.kind == 1) burst(c, f.x, y, e * 1.6f, 14, 118);
		if (f.kind == 2) burst(c, f.x, y, e * 2.4f, 7, 58, 0xffc9d3e2);
		if (f.kind == 3) burst(c, f.x, y, e * 1.8f, 9, 84, 0xffff8d9c);
		if (f.kind == 4 && e < .45f) { const float r = 26 + 170 * gentle(e / .45f); ringOf(p, f.x, y, r, 0, 9 * (1 - e / .45f) + 1, faded(GOLD, 1 - e / .45f)); burst(c, f.x, y, e * 1.6f, 14, 120); }
		if (f.kind == 5 && e < .7f) for (int i = 0; i < 10; i++) { const float a = (i / 9.f - .5f) * 2, g = 1 - std::exp(-5 * e); ringOf(p, f.x + a * 130 * g, y + 2 - 24 * g * (1 - std::fabs(a)) * chance(i, 114), 8 + 12 * g, faded(0xfffff6e0, .5f * (1 - e / .7f)), 0, 0); }
	}
	for (const Word& w : words)
	{
		const float e = (float)(clock - w.at), size = w.size * spring(clamp01(e / .3f)), a = 1 - gentle((e - .6f) / .4f);
		if (size < 8 || a <= .02f) continue;
		const float wide = art->width(art->heavy, w.text, (int)(size * k + .5f)) / k / 2 + 8, x = std::max(wide, std::min(W - wide, w.x)), y = std::max(104.f, w.y - 34 * gentle(e)) + down;
		for (int i = 0; i < 4; i++) art->text(c, art->heavy, w.text, x + (i & 1 ? 2.f : -2.f), y + (i & 2 ? 2.f : -2.f), size, faded(0xff1b1350, .75f * a), 1);
		art->text(c, art->heavy, w.text, x, y, size, faded(w.color, a), 1);
	}
}

void Knights::drawTop(Canvas& c, const Status& s)
{
	paints = 2;
	if (with.empty()) prepare(spot);
	const float k = c.w / W, t = (float)this->t(), shook = (float)(clock - shakeAt), down = at == Fighting && shook < .5f ? shake * std::exp(-8 * shook) * std::cos(shook * 44) : 0;
	arena(c, down);
	Pen p(c);
	const int number = at == Lineup ? spot : play.number;
	const Giant g = giantOf(number);
	floor(c, down);
	team(c, down);
	over(c, down);

	const bool dark = number >= 2 * PART;
	if (dark) { const Pale night; art->status(c, s); } else art->status(c, s);
	if (at == Lineup)
	{
		p.box(W / 2 - 140, 46, 280, 38, 19, CARD, 2, EDGE);
		art->text(c, art->heavy, openGiant(spot) ? "Wooden Knights" : "Not yet!", W / 2, 51, 22, INK, 1);
	}
	else if (at == Fighting)
	{
		// one's hearts, his name and how grumpy he is
		p.box(16, 46, 190, 40, 20, CARD, 2, EDGE);
		hearts(c, 40, 67, 30);
		p.box(340, 46, 284, 52, 22, CARD, 2, EDGE);
		art->text(c, art->heavy, g.name, 356, 49, 18, INK);
		art->text(c, art->heavy, std::to_string(play.mood), 610, 49, 18, INK, 2);
		const float w = 254 * clamp01(play.mood / (float)knight::moodOf(number));
		p.box(356, 75, 254, 13, 6.5f, TRACK);
		if (w > 1) p.box(356, 75, std::max(13.f, w), 13, 6.5f, play.mood * 3 < knight::moodOf(number) ? GOLD : OUCH);
		// it begins
		const std::string what = t < READY ? "Ready.." : t < READY + .7 ? "Fight!" : "";
		if (!what.empty())
		{
			const float e = t < READY ? t : t - (float)READY, size = 62 * spring(clamp01(e / .4f)), a = 1 - gentle((e - (float)(t < READY ? READY - .2 : .45)) / .2f);
			if (size > 10) { for (int i = 0; i < 4; i++) art->text(c, art->heavy, what, W / 2 + (i & 1 ? 3.f : -3.f), 176 + (i & 2 ? 3.f : -3.f), size, faded(0xff1b1350, .8f * a), 1); art->text(c, art->heavy, what, W / 2, 176, size, faded(t < READY ? 0xffffffff : GOLD, a), 1); }
		}
		if (paused) { p.box(0, 0, W, H, 0, 0x701b1350); p.box(W / 2 - 110, 190, 220, 62, 31, CARD, 3, ACCENT); art->text(c, art->heavy, "Pause", W / 2, 199, 32, INK, 1); }
	}
	else
	{
		const bool won = play.won(), land = play.number % PART == PART - 1;
		if (won) { confetti(c, t, land ? 4 : 2.5f, land ? 90 : 50); for (int i = 0; i < 4; i++) burst(c, 80 + 480 * chance(i, 40), 120 + 110 * chance(i, 41), t - .3f - i * .4f, 14, 110); }
		const std::string line = won ? land ? play.number == GIANTS - 1 ? "Knights of all giants!" : std::string(PARTS[number / PART]) + ": champions!" : g.name + " is happy again!" : g.name + " is still grumpy";
		const float wide = art->width(art->heavy, line, (int)(27 * k + .5f)) / k + 60, y = -60 + 106 * spring(t / 1.1f);
		p.box((W - wide) / 2, y, wide, 54, 27, CARD, 4, won ? GOLD : ACCENT);
		art->text(c, art->heavy, line, W / 2, y + 9, 27, INK, 1);
	}
	if (const std::string line = s.notice.empty() ? message : s.notice; !line.empty()) art->news(c, line);
}

void Knights::drawLineup(Canvas& c)
{
	Pen p(c);
	art->text(c, art->heavy, openGiant(spot) ? giantOf(spot).name : "Who is this?", W / 2, 12, 24, INK, 1);
	p.box(16, 50, W - 32, 326, 26, CARD, 2, EDGE);
	int left = 3;
	for (int i = 0; i < GIANTS; i++)
	{
		const float x = 24 + i % PART * 74.f, y = 56 + i / PART * 106.f, mid = x + 37;
		const bool can = openGiant(i);
		if (i == spot) p.box(x + 1, y + 3, 72, 98, 18, PICK, 3.5f, ACCENT);
		if (can)
		{
			// (24 of them take a while: each is kept, and a few new ones are painted at a time)
			Stand st;
			st.x = mid; st.y = y + 72; st.size = 54; st.grumpy = 1; st.laughs = st.sits = stars[(size_t)i] > 0; st.clap = .5f;
			const float s = c.w / W;
			Small& one = small[(size_t)i];
			if (one.happy != (int)st.sits || one.k != s)
			{
				if (left > 0) { left--; one = { (int)st.sits, s, giantPicture(giantOf(i), st, s) }; } else paints = 0;
			}
			if (one.k == s) putGiant(c, one.picture, st);
		}
		else { ringOf(p, mid, y + 44, 23, SLOT, 3, TRACK); art->text(c, art->heavy, std::to_string(i + 1), mid, y + 30, 21, SUB, 1); }
		if (stars[(size_t)i]) for (int s = 0; s < 3; s++) star(c, mid + (s - 1) * 18, y + 87, 8, 0, s < stars[(size_t)i] ? GOLD : TRACK);
	}
	button(*art, c, THREE[0].x, THREE[0].w, "A", openGiant(spot) ? RED : TRACK, "Fight");
	int all = 0;
	for (int s : stars) all += s;
	art->text(c, art->bold, std::to_string(all) + " of " + std::to_string(3 * GIANTS) + " stars", W / 2, BUTTON_Y + 24, 19, SUB, 1);
	button(*art, c, THREE[2].x, THREE[2].w, "B", AMBER, "Back");
}

// what the card on the lower screen says: only when that changes is it painted again
std::string Knights::says() const
{
	std::string s = std::to_string(play.hearts) + " " + std::to_string(play.cheer) + (paused ? "p" : "") + (play.mate[knight::Guard].ready > 0 ? "r" : "") + (play.me.spent ? "s" : "") + " " + std::to_string(t() < READY ? 1 : 0) + " ";
	s += std::to_string((int)play.phase) + " " + std::to_string(play.phase == knight::Stroll ? play.guard() * 4 + play.plan().itch : play.doing);
	for (int i = 0; i < 10; i++) s += held[i] ? '1' : '0';
	return s;
}

void Knights::drawFight(Canvas& c)
{
	Pen p(c);
	const float k = c.w / W;
	if (paused)
	{
		art->text(c, art->heavy, "Pause", W / 2, 14, 28, INK, 1);
		p.box(16, 58, W - 32, 312, 30, CARD, 2, EDGE);
		static const char* const HELP[][2] = { { "A", "Strike, three in a row is strongest" }, { "B", "Roll: nothing can get you" }, { "X", "Jump. In the air you hit his head" }, { "Y", "All together, when the stars are full" }, { "L R", "Hold the shield up. Just in time: he is dizzy" } };
		static const uint32_t COLOR[] = { RED, AMBER, BLUE, GREEN, 0xff6a5fa0 };
		for (int i = 0; i < 5; i++)
		{
			const float y = 92 + i * 58.f;
			p.box(36, y - 20, i == 4 ? 62 : 42, 42, 21, COLOR[i]);
			art->text(c, art->heavy, HELP[i][0], 36 + (i == 4 ? 31 : 21), y - 14, 22, 0xffffffff, 1);
			art->text(c, art->bold, HELP[i][1], 112, y - 12, 19, INK);
		}
		button(*art, c, THREE[0].x, THREE[0].w, "A", RED, "Go on");
		button(*art, c, THREE[1].x, THREE[1].w, "X", BLUE, "Again");
		button(*art, c, THREE[2].x, THREE[2].w, "B", AMBER, "Stop");
		return;
	}
	// what he is up to, and what helps
	const knight::Plan plan = play.plan();
	Hint h = { "Get ready!", "Watch what he does, then strike" };
	uint32_t edge = EDGE;
	if (t() >= READY) switch (play.phase)
	{
	case knight::Stroll:
		h = { "Watch him..", "He shows you what he will do" };
		if (plan.guard == knight::Head) h.how = "The lid is at his head"; else if (plan.guard == knight::Body) h.how = "The lid is at his belly: jump and strike";
		if (plan.itch == knight::Head) h = { "His head is ticklish!", "Jump and strike there" }; else if (plan.itch == knight::Body) h = { "His belly is ticklish!", "Strike there" };
		break;
	case knight::Wind: case knight::Blow: h = ATTACK[play.doing]; edge = play.doing == knight::Yawn || play.doing == knight::Snack ? GOLD : OUCH; break;
	case knight::Open: h = { "Now! He is out of breath", "Strike, strike, strike!" }; edge = FINE; break;
	case knight::Dizzy: h = { "He is dizzy!", "Strike as fast as you can!" }; edge = FINE; break;
	}
	p.box(16, 10, W - 32, 72, 24, CARD, edge == EDGE ? 2 : 4, edge);
	art->text(c, art->heavy, h.name, 38, 17, 25, edge == EDGE ? INK : edge == GOLD ? 0xffc27f00 : edge);
	art->text(c, art->bold, h.how, 38, 49, 18, SUB);

	// running: the cross, or a finger on this pad
	ringOf(p, PAD_X, PAD_Y, PAD_R, CARD, 3, EDGE);
	const float dx = (float)held[(int)Key::Right] - (float)held[(int)Key::Left] + padX, dy = (float)held[(int)Key::Down] - (float)held[(int)Key::Up] + padY;
	for (int i = 0; i < 4; i++)
	{
		const float a = i * PI / 2, x = std::cos(a), y = std::sin(a);
		buddies::Brush b(c);
		b.place((PAD_X + x * 70) * k, (PAD_Y + y * 70) * k, k, k, a);
		b.move(-8, -13).line(11, 0).line(-8, 13).fill(x * dx + y * dy > .3f ? ACCENT : SUB);
	}
	ringOf(p, PAD_X + dx * 30, PAD_Y + dy * 30, 38, ACCENT, 4, 0xffffffff);
	art->text(c, art->heavy, "Run", PAD_X + dx * 30, PAD_Y + dy * 30 - 13, 20, 0xffffffff, 1);

	static const Key OF[] = { Key::A, Key::B, Key::X, Key::Y };
	const bool full = play.cheer >= knight::CHEER;
	for (int i = 0; i < 4; i++)
	{
		const Round& r = SIGN[i];
		const bool on = lit == i || held[(int)OF[i]], can = i != Together || full;
		ringOf(p, r.x, r.y, r.r + (on ? 5 : 0), can ? r.color : TRACK, on ? 6 : i == Together && full ? 5 : 3, i == Together && full ? GOLD : 0xffffffff);
		art->text(c, art->heavy, r.letter, r.x, r.y - 30, 32, 0xffffffff, 1);
		art->text(c, art->heavy, r.what, r.x, r.y + 6, 16, 0xffffffff, 1);
	}
	const bool up = lit == Cover || held[(int)Key::L] || held[(int)Key::R];
	p.box(RAISE_X, RAISE_Y, RAISE_W, RAISE_H, 22, play.me.spent ? TRACK : up ? SKY : 0xff6a5fa0, 3, 0xffffffff);
	art->text(c, art->heavy, play.me.spent ? "Too tired" : "L R  Shield", RAISE_X + RAISE_W / 2, RAISE_Y + 9, 18, 0xffffffff, 1);

	// who is with you, and the cheer
	p.box(16, BUTTON_Y, 480, BUTTON_H, 24, full ? 0xfffff0c8 : CARD, full ? 4 : 2, full ? GOLD : EDGE);
	for (int i = 1; i < TEAM; i++) portrait(c, i, 50 + (i - 1) * 54, BUTTON_Y + 38, 50);
	for (int i = 0; i < knight::CHEER; i++) star(c, 214 + i * 36.f, BUTTON_Y + 38, 14, 0, i < play.cheer ? GOLD : TRACK);
	p.box(REST_X, BUTTON_Y, REST_W, BUTTON_H, 24, lit == Rest ? PICK : CARD, 2, EDGE);
	for (int i : { -1, 1 }) p.box(REST_X + REST_W / 2 + i * 9 - 4.5f, BUTTON_Y + 13, 9, 26, 4, INK);
	art->text(c, art->bold, "SELECT", REST_X + REST_W / 2, BUTTON_Y + 45, 14, SUB, 1);
}

void Knights::drawOver(Canvas& c)
{
	Pen p(c);
	const float t = (float)(clock - since);
	const bool won = play.won();
	const int got = play.stars();
	p.box(16, 14, W - 32, 364, 28, CARD, 2, EDGE);
	for (int s = 0; s < 3; s++)
	{
		star(c, W / 2 + (s - 1) * 100.f, 82 - (s == 1 ? 10 : 0), 42, 0, TRACK);
		if (s < got) star(c, W / 2 + (s - 1) * 100.f, 82 - (s == 1 ? 10 : 0), 42 * spring(clamp01((t - .3f - s * .3f) / .7f)), 0, GOLD);
	}
	art->text(c, art->heavy, won ? got == 3 ? "What a fight!" : "Well done!" : "You sat down. He bows to you!", W / 2, 142, 25, INK, 1);
	art->text(c, art->bold, won ? got == 3 ? "Hardly a scratch on your shield" : "Keep four hearts for three stars" : slower() ? "He takes more time now: try again!" : "He always does the same: learn his moves!", W / 2, 178, 18, SUB, 1);
	const struct { const char* what; int n; } LINE[] = { { "Seconds", (int)play.time }, { "Hearts left", play.hearts }, { "Perfect blocks", play.perfects } };
	for (int i = 0; i < 3; i++)
	{
		p.box(44 + i * 188.f, 220, 176, 72, 18, SLOT);
		art->text(c, art->heavy, std::to_string(LINE[i].n), 132 + i * 188.f, 224, 32, INK, 1);
		art->text(c, art->bold, LINE[i].what, 132 + i * 188.f, 263, 16, SUB, 1);
	}
	for (int i = 0; i < TEAM; i++) portrait(c, i, W / 2 + (i - 1.5f) * 78, 334, 62);
	const bool on = won && play.number + 1 < GIANTS;
	button(*art, c, THREE[0].x, THREE[0].w, "A", RED, on ? "Next giant" : "Try again");
	if (on) button(*art, c, THREE[1].x, THREE[1].w, "X", BLUE, "Once more");
	button(*art, c, THREE[2].x, THREE[2].w, "B", AMBER, "All giants");
}

void Knights::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	drawTop(top, s);
	if (at == Fighting) if (const std::string now = says(); now != shown) { shown = now; fresh = false; }
	if (fresh && !(at == Over && clock - since < 2)) return;
	art->background(bottom, art->bottomBg);
	paints = 1;
	const int could = paints;
	switch (at)
	{
	case Lineup: drawLineup(bottom); break;
	case Fighting: drawFight(bottom); break;
	case Over: drawOver(bottom); break;
	}
	fresh = paints == could;		// (a face was painted just now: maybe there are more to paint)
}

}
