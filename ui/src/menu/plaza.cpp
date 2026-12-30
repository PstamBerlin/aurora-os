#include "plaza.h"
#include <algorithm>
#include <cmath>
#include <random>
#include "media.h"

namespace menu {

using namespace aurora;
using buddies::Hand;
using buddies::Mood;
using buddies::Move;

namespace {

const float PI = 3.14159265f;
// where one can walk: the fountain and what else stands there is behind it
const float LEFT = 74, RIGHT = 566, BACK = 346, FRONT = 428;
const double BPM = 112;		// the song's (tools/sounds/aurora/plaza.py), which starts when the page opens
// the cards on the lower screen, three in a row, and the two buttons under them
const float CARD_X = 14, CARD_Y = 14, CARD_W = 198, CARD_H = 168, GAP = 9;
struct Box { float x, y, w, h; };
const float LOW = 376, HIGH = 88;

Box cardOf(int i) { return { CARD_X + i % 3 * (CARD_W + GAP), CARD_Y + i / 3 * (CARD_H + GAP), CARD_W, CARD_H }; }
bool inside(const Box& b, float x, float y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
// the buttons are as wide as they can be side by side
Box buttonOf(int i, int n) { const float w = (3 * CARD_W + 2 * GAP - (n - 1) * GAP) / n; return { CARD_X + i * (w + GAP), LOW, w, HIGH }; }
float tall(float y) { return 150 + (y - BACK) / (FRONT - BACK) * 40; }	// (nearer is bigger)
float towards(float a, float b, float most) { return a + std::max(-most, std::min(most, b - a)); }

}

Plaza::Plaza(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)), dice((uint32_t)std::random_device()()) {}
Plaza::~Plaza() = default;

void Plaza::open(std::vector<buddies::Buddy> own, const std::vector<Talk::Pal>& friends)
{
	all.clear();
	// your main one always, then friends (those near first, as Friends has them) and as many more of yours as fit
	const size_t pals = std::min<size_t>(friends.size(), own.empty() ? MOST : own.size() > 2 ? 3 : MOST - own.size());
	for (size_t i = 1; i < own.size() && i < MOST; i++) std::swap(own[i], own[i + (size_t)dice((int)(own.size() - i))]);
	const std::map<std::string, std::string> rares = sys.rares();
	for (size_t i = 0; i < own.size() && i < MOST - pals; i++)
	{
		Walker w;
		w.who = own[i];
		const auto it = rares.find(buddies::rareKey(own[i]));
		if (it != rares.end()) w.move = it->second;
		all.push_back(std::move(w));
	}
	for (size_t i = 0; i < pals; i++)
	{
		Walker w;
		w.who = Talk::looksOf(friends[i].face);
		w.who.name = friends[i].name;
		w.from = From::Friend; w.here = friends[i].here;
		all.push_back(std::move(w));
	}
	for (int i = 0; all.size() < 3; i++)
	{
		Walker w;
		w.who = ourFolk(i);
		w.from = From::Starlight;
		all.push_back(std::move(w));
	}
	const int n = (int)all.size();
	for (int i = 0; i < n; i++)
	{
		Walker& w = all[(size_t)i];
		w.x = w.toX = LEFT + (RIGHT - LEFT) * (i + .5f) / n;
		w.y = w.toY = BACK + (FRONT - BACK) * (float)((i * 2 + 1) % 3) / 2;
		w.until = i ? .4 + dice(20) / 10. : 0;	// (from when the page comes up: tick() makes it the clock's)
	}
	deck.clear();
	for (int i = 0; i < buddies::DANCES; i++) deck.push_back(i);
	for (size_t i = deck.size(); i-- > 1;) std::swap(deck[i], deck[(size_t)dice((int)i + 1)]);
	proud.clear();
	star = -1; sel = 0;
	party = all_there = fresh = picture = toGate = toGame = false;
	before = opened = -1;
	hello();	// (the first thing: yours comes and waves)
}

double Plaza::beats() const { return std::max(0., clock - opened) * BPM / 60; }

// the one that is chosen comes to the front and waves at you
void Plaza::hello()
{
	if (all.empty()) return;
	party = all_there = false;
	for (Walker& w : all) if (w.with == -2) { w.with = -1; w.until = 0; }
	Walker& w = all[(size_t)sel];
	w.with = -2; w.toX = W / 2; w.toY = FRONT; w.until = 0;
}

void Plaza::dance()
{
	party = !party;
	all_there = false;
	star = -1; proud.clear();
	const int n = (int)all.size();
	for (int i = 0; i < n; i++)
	{
		Walker& w = all[(size_t)i];
		w.with = -1; w.until = 0;
		if (!party) { stroll(w); continue; }
		// (every other one a step back, seen between the two before them)
		w.toX = W / 2 + (i - (n - 1) / 2.f) * (n > 4 ? 94 : 120);
		w.toY = i & 1 ? BACK + 8 : FRONT;
	}
}

bool Plaza::key(Key k)
{
	const int n = (int)all.size(), was = sel;
	if (k == Key::B) return false;
	if (k == Key::Left) sel = std::max(0, sel - 1);
	if (k == Key::Right) sel = std::min(n - 1, sel + 1);
	if (k == Key::Up && sel >= 3) sel -= 3;
	if (k == Key::Down && sel < 3 && n > 3) sel = std::min(n - 1, sel + 3);
	if (k == Key::A) hello();
	if (k == Key::Y) dance();
	if (k == Key::X && pieces) picture = true;
	if (k == Key::L && gate >= 0) toGate = true;
	if (k == Key::R) toGame = true;
	if (sel != was || k == Key::Y || k == Key::A) fresh = false;
	return true;
}

void Plaza::tap(float x, float y)
{
	fresh = false;
	const std::vector<Button> low = buttons();
	for (size_t i = 0; i < low.size(); i++)
		if (inside(buttonOf((int)i, (int)low.size()), x, y))
		{
			key(low[i].sign == 'A' ? Key::A : low[i].sign == 'Y' ? Key::Y : low[i].sign == 'L' ? Key::L : low[i].sign == 'R' ? Key::R : Key::X);
			return;
		}
	for (int i = 0; i < (int)all.size(); i++) if (inside(cardOf(i), x, y)) { sel = i; if (!party) hello(); }
}

// "Say hello", "Dance", the gate where Meetwork is, the game with the visitors (lamps.cpp), and the visitors' picture once there is a piece of it
std::vector<Plaza::Button> Plaza::buttons() const
{
	std::vector<Button> all = { { 'A', gate >= 0 || pieces ? "Hello" : "Say hello" }, { 'Y', party ? "Stop" : "Dance" } };
	if (gate >= 0) all.push_back({ 'L', gate ? "Gate: " + std::to_string(gate) : "Gate" });
	all.push_back({ 'R', "Play" });
	if (pieces) all.push_back({ 'X', "Picture" });
	return all;
}

// somewhere else, best where nobody else goes
void Plaza::stroll(Walker& w)
{
	for (int t = 0; t < 8; t++)
	{
		w.toX = LEFT + (float)dice((int)(RIGHT - LEFT)); w.toY = BACK + (float)dice((int)(FRONT - BACK));
		bool free = std::fabs(w.toX - w.x) > 60;
		for (const Walker& o : all) if (&o != &w && std::fabs(o.toX - w.toX) < 84 && std::fabs(o.toY - w.toY) < 34) free = false;
		if (free) break;
	}
}

void Plaza::walk(Walker& w, float dt)
{
	const float dx = w.toX - w.x, dy = w.toY - w.y, far = std::sqrt(dx * dx + dy * dy);
	const bool stands = far < 1.5f || clock < w.until;
	// (slower for the last steps, so nobody stops dead)
	const float want = stands ? 0 : (party || w.with == -2 ? 130 : 58) * std::min(1.f, .25f + far / 40) * (.75f + .25f * tall(w.y) / 190);
	w.speed = towards(w.speed, want, 260 * dt);
	if (far >= 1.5f && w.speed > 0 && !(clock < w.until))
	{
		const float go = std::min(far, w.speed * dt);
		w.x += dx / far * go; w.y += dy / far * go;
		w.steps += go / (tall(w.y) * .3f);
	}
	else if (stands) w.speed = 0;
	// they look where they go: to a side, at us or away from us; and at whom they wave
	float look = 0;
	if (w.with >= 0) look = all[(size_t)w.with].x > w.x ? .8f : -.8f;
	else if (!stands) look = std::atan2(dx, dy * 2);
	float turn = std::remainder(look - w.yaw, 2 * PI);
	w.yaw = std::remainder(w.yaw + std::max(-6 * dt, std::min(6 * dt, turn)), 2 * PI);
	if (party || !stands || clock < w.until) return;
	if (w.with == -2) { w.until = clock + 3.2; w.with = -3; return; }	// (-3: there, and waving)
	if (w.with != -1) { w.with = -1; w.until = clock + 1 + dice(20) / 10.; return; }
	stroll(w);
	if (dice(3) == 0) w.until = clock + 1.5 + dice(30) / 10.;		// (now and then they just stand and look)
}

// two that come by each other stop and wave
void Plaza::meet()
{
	for (size_t i = 0; i < all.size(); i++)
		for (size_t j = i + 1; j < all.size(); j++)
		{
			Walker &a = all[i], &b = all[j];
			const float far = std::fabs(a.x - b.x);
			if (a.with != -1 || b.with != -1 || clock - a.met < 14 || clock - b.met < 14 || far < 62 || far > 112 || std::fabs(a.y - b.y) > 20) continue;
			a.with = (int)j; b.with = (int)i;
			a.met = b.met = clock;
			a.until = b.until = clock + 2.8;
			a.toX = a.x; a.toY = a.y; b.toX = b.x; b.toY = b.y;
		}
}

bool Plaza::tick(double now)
{
	if (opened < 0)
	{
		opened = now;
		for (Walker& w : all) { w.until += now; w.met = now - 11; }	// (not all at once as it opens)
		if (!all.empty()) all[(size_t)sel].until = 0;
	}
	clock = now;
	const float dt = before < 0 ? 0 : (float)std::min(.1, std::max(0., now - before));
	before = now;
	for (Walker& w : all) walk(w, dt);
	if (!party) { meet(); return true; }
	if (!all_there)
	{
		all_there = true;
		for (const Walker& w : all) all_there &= std::fabs(w.x - w.toX) < 2 && std::fabs(w.y - w.toY) < 2;
		if (all_there)	// whoever of yours has never danced has their one chance, here as in the media player
		{
			std::vector<buddies::Buddy> folk;
			std::vector<std::string> moves;
			for (const Walker& w : all) if (w.from == From::You) { folk.push_back(w.who); moves.push_back(w.move); }
			std::string what;
			star = firstDances(sys, folk, moves, luck, what);	// (yours are the first in the list)
			for (size_t i = 0; i < moves.size(); i++) all[i].move = moves[i];
			if (star >= 0) { proud = what; starAt = clock; fresh = false; }
		}
	}
	return true;
}

// The square itself: the scenery, a round of paving in rings, and what stands there
Picture plazaScene(Art& art, int w, int h, const std::vector<Prop>& props)
{
	Canvas made(w, h);
	uint32_t a = 0, b = 0;
	appColors("plaza", a, b);
	art.view.compose(made, a, b);
	const float k = w / W, cx = W / 2, cy = 392, rx = 330, ry = 100;
	const bool dark = lookName() == "-night" || lookName() == "-cozy";
	const uint32_t stone = dark ? mix(PAPER, 0xff9c86d8, .42f) : 0xfffbeadb, joint = dark ? mix(PAPER, 0xff9c86d8, .28f) : 0xffecd0ba, rim = dark ? mix(PAPER, 0xffb9a6f0, .6f) : 0xffffffff;
	for (int y = (int)((cy - ry - 4) * k); y < h; y++)
		for (int x = 0; x < w; x++)
		{
			const float dx = ((x + .5f) / k - cx) / rx, dy = ((y + .5f) / k - cy) / ry, r = std::sqrt(dx * dx + dy * dy);
			const float edge = (1.f - r) * ry * k;	// (about pixels, up and down)
			if (edge <= -1) continue;
			uint32_t q = stone;
			if (r > .955f) q = rim;
			else
			{
				// rings of stones, each ring's joints half a stone on from the last one's
				const float ring = r * 7, in = ring - std::floor(ring), n = std::max(6.f, std::floor(ring) * 8 + 6);
				const float way = (std::atan2(dy, dx) / (2 * PI) + 1) * n + (std::fmod(std::floor(ring), 2.f)) * .5f, side = way - std::floor(way);
				const float thin = .06f / std::max(.35f, r), line = std::max(1 - std::min(in, 1 - in) / .05f, 1 - std::min(side, 1 - side) / (thin * 1.1f));
				if (line > 0) q = mix(stone, joint, std::min(1.f, line * 1.6f));
			}
			blend(made.px[(size_t)y * w + x], q, std::min(1.f, edge + 1));
		}
	for (const Prop& q : props)
	{
		const int px = (int)(q.size * k + .5f);
		const Sprite p = resized(image(art.dir + "/home/" + q.name + ".png"), px, px);
		if (p.w > 0) blit(made, p, (int)(q.x * k) - px / 2, (int)(q.foot * k) - (int)(px * .9f));
	}
	Picture out;
	out.w = w; out.h = h; out.px = std::move(made.px);
	return out;
}

void Plaza::paintSquare(const Canvas& c)
{
	const std::string want = lookName() + std::to_string(c.w) + "x" + std::to_string(c.h);
	if (want == squareFor) return;
	squareFor = want;
	square = plazaScene(*art, c.w, c.h, { { "plaza-tree", 92, 322, 176 }, { "plaza-tree", 556, 322, 160 }, { "plaza-lamp", 182, 330, 128 },
		{ "plaza-lamp", 458, 330, 128 }, { "plaza", W / 2 + 10, 346, 210 } });
}

Move walkMove(float steps, float speed)
{
	Move m;
	const float swing = std::sin(steps * PI);
	m.stride = swing * std::min(1.f, speed / 40);
	m.was = { Hand::Back, Hand::Ahead }; m.pose = { Hand::Ahead, Hand::Back };
	m.go = .5f - .22f * swing;	// (each arm with the other side's foot)
	m.hop = 5 * std::fabs(std::sin(steps * PI)); m.lean = 2 * swing;
	return m;
}

// waving with one hand, and a little hop to begin with
Move waveMove(float gone, float all, bool right)
{
	Move m;
	if (gone >= all) return m;
	const float left = all - gone, u = gone * 2.6f;
	const Hand hand = (int)u & 1 ? Hand::Up : Hand::Out, last = u < 1 ? Hand::Down : hand == Hand::Up ? Hand::Out : Hand::Up;
	if (left > .3f) { (right ? m.pose.right : m.pose.left) = hand; (right ? m.was.right : m.was.left) = last; }
	else (right ? m.was.right : m.was.left) = Hand::Up;
	const float e = left > .3f ? u - std::floor(u) : 1 - left / .3f;
	m.go = e * e * (3 - 2 * e);
	if (gone < .5f) m.hop = 26 * 4 * gone * 2 * (1 - gone * 2);
	m.lean = 4 * std::sin(u * PI);
	m.mood = gone < 1.6f ? Mood::Laugh : Mood::Happy;
	return m;
}

void Plaza::drawTop(Canvas& c, const Status& s)
{
	paintSquare(c);
	std::copy(square.px.begin(), square.px.end(), c.px.begin());
	art->status(c, s);
	// the fountain's drops, up from its top and down into the pool, each on its own way round
	Pen p(c);
	for (int i = 0; i < 14; i++)
	{
		const float t = std::fmod((float)std::fmod(clock, 600.) * .8f + i * .618034f, 1.f), way = i * 2.399963f, far = 72 * t;
		const float x = W / 2 + 1 + std::cos(way) * far, y = 198 - 62 * t * (1 - t) + 100 * t * t + std::sin(way) * far * .36f, r = 2.6f * (1 - .4f * t);
		p.box(x - r, y - r, 2 * r, 2 * r, r, 0xd8f2fbff);
	}

	const int n = (int)all.size();
	const double beat = beats();
	std::vector<std::string> moves;
	for (const Walker& w : all) moves.push_back(w.move);
	const int solo = star >= 0 && clock - starAt < 7 ? star : buddies::soloist(moves, beat);
	struct Placed { buddies::Dancer d; int i; };
	std::vector<Placed> placed;
	for (int i = 0; i < n; i++)
	{
		const Walker& w = all[(size_t)i];
		buddies::Move m;
		float x = w.x;
		const bool going = w.speed > 4;
		if (party && all_there) m = buddies::partyMove(deck, i, solo, solo < 0 ? "" : moves[(size_t)solo], beat, x);
		else if (going) { m = walkMove(w.steps, w.speed); m.yaw = w.yaw; }
		else
		{
			if (w.with >= 0 || w.with == -3)	// (with the hand on the outer side)
			{
				const float all_ = w.with >= 0 ? 2.8f : 3.2f;
				m = waveMove(all_ - (float)(w.until - clock), all_, w.with >= 0 && w.yaw > 0);
			}
			else { m.bob = 2 * (float)std::sin(clock * 2 + i); m.look = .35f * (float)std::sin(clock * .7 + i * 2); }
			m.yaw = w.yaw;
		}
		m.blink = std::fmod(clock + i * .77, 3.9) < .13;
		m.time = (float)std::fmod(clock, 600.) + i * .37f;
		placed.push_back({ { &w.who, x, w.y, tall(w.y), m }, i });
	}
	std::stable_sort(placed.begin(), placed.end(), [](const Placed& a, const Placed& b) { return a.d.y < b.d.y; });
	std::vector<buddies::Dancer> crowd;
	for (const Placed& q : placed) crowd.push_back(q.d);
	buddies::drawBuddies(c, crowd);
	// only the one that is chosen has their name over them; nobody while all of them dance
	if (sel < n && !party)
	{
		const Walker& w = all[(size_t)sel];
		const float k = c.w / W, wide = art->width(art->heavy, w.who.name, (int)(18 * k + .5f)) / k + 28, x = std::max(16 + wide / 2, std::min(W - 16 - wide / 2, w.x));
		const float y = w.y - tall(w.y) - 22;
		p.box(x - wide / 2, y, wide, 30, 15, CARD, 2, ACCENT);
		art->text(c, art->heavy, w.who.name, x, y + 3, 18, INK, 1);
	}
	const std::string say = !s.notice.empty() ? s.notice : star >= 0 && clock - starAt < 7 ? proud : "";
	if (!say.empty()) art->news(c, say);
}

void Plaza::drawBottom(Canvas& c)
{
	art->background(c, art->bottomBg);
	Pen p(c);
	const uint32_t green = lookName() == "-night" || lookName() == "-cozy" ? 0xff7fe9ab : lookName() == "-clear" ? 0xff0c6b38 : 0xff178048;
	for (int i = 0; i < (int)all.size(); i++)
	{
		const Walker& w = all[(size_t)i];
		const Box b = cardOf(i);
		p.box(b.x, b.y, b.w, b.h, 24, i == sel ? PICK : CARD, i == sel ? 4 : 2, i == sel ? ACCENT : EDGE);
		buddies::drawPortrait(c, w.who, b.x + b.w / 2 - 52, b.y + 10, 104, true);
		art->text(c, art->heavy, w.who.name, b.x + b.w / 2, b.y + 116, 19, INK, 1, b.w - 20);
		const char* from = w.from == From::You ? "Yours" : w.from == From::Starlight ? "From Starlight" : w.here ? "Friend, here now" : "Friend";
		art->text(c, art->bold, from, b.x + b.w / 2, b.y + 140, 14, w.here ? green : SUB, 1, b.w - 16);
	}
	const std::vector<Button> low = buttons();
	const float size = low.size() > 4 ? 16 : low.size() > 3 ? 19 : 23;
	auto button = [&](const Box& b, const std::string& sign, uint32_t color, const std::string& what)
	{
		const float k = c.w / W, wide = art->width(art->heavy, what, (int)(size * k + .5f)) / k + 44, x = b.x + (b.w - wide) / 2;
		p.box(b.x, b.y, b.w, b.h, 26, CARD, 2, EDGE);
		p.box(x, b.y + b.h / 2 - 17, 34, 34, 17, color);
		art->text(c, art->heavy, sign, x + 17, b.y + b.h / 2 - 14, 20, 0xffffffff, 1);
		art->text(c, art->heavy, what, x + 44, b.y + b.h / 2 - size * .7f, size, INK);
	};
	for (size_t i = 0; i < low.size(); i++)
	{
		const char q = low[i].sign;
		button(buttonOf((int)i, (int)low.size()), std::string(1, q), q == 'A' ? 0xffe2455b : q == 'Y' ? 0xff128a6d : q == 'X' ? 0xff3f7fe8 : 0xff6a6c84, low[i].what);
	}
}

void Plaza::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	drawTop(top, s);
	if (!fresh) drawBottom(bottom);
	fresh = true;
}

}
