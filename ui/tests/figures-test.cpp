// Starfolks as solid figures (src/buddies/solid.cpp): every hair from every side without a hole in it, the face only in
// front, and the moves the way round they are meant; every dance with its feet on the floor, every hat and outfit seen,
// every mood a face of its own; and the shadows and steps of the engine that paints them (src/glow).
#include "buddies/dances.h"
#include "buddies/hats.h"
#include "buddies/solid.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>
#include "aurora/draw.h"
using namespace buddies;

static std::atomic<int> bad{ 0 };
#define CHECK(x, ...) do { if (!(x)) { bad++; printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t at(const Shot& s, int x, int y)	// (as far from the feet, or a head's middle, as the shot counts)
{
	x -= s.x; y -= s.y;
	return x < 0 || y < 0 || x >= s.w || y >= s.h ? 0 : s.px[(size_t)y * s.w + x];
}
static bool skin(uint32_t p) { return p >> 24 > 200 && (p >> 16 & 255) > 185 && (p & 255) > 90 && (p >> 16 & 255) > (p & 255) + 25; }	// (the hair here is dark, also where it shines)

// the same for each of n things, on three threads: this is a lot to paint
template <class F> static void each(int n, F what)
{
	std::vector<std::thread> all;
	for (int k = 0; k < 3; k++) all.emplace_back([=] { for (int i = k; i < n; i += 3) what(i); });
	for (std::thread& t : all) t.join();
}

int main()
{
	const float k = .5f, PI = 3.14159265f;
	each(HAIRS, [=](int hair) {
		Buddy b;
		b.hair = hair; b.hairColor = 1;
		const HairCut cut = hairCut(hair);
		const auto solid = makeSolid(b, 1);
		for (int turn = 0; turn < 8; turn++)
		{
			Move m;
			m.yaw = turn * PI / 4;
			Shot s;
			render(*solid, m, k, s, true);
			// the head is closed: no gap in it anywhere near its middle
			int holes = 0, bare = 0, seen = 0;
			for (int y = -48; y < 48; y++) for (int x = -36; x <= 36; x++) if (x * x / 1296.f + y * y / 2304.f < 1 && at(s, x, y) >> 24 < 250) holes++;
			CHECK(!holes, "hair %d, side %d: %d holes", hair, turn, holes);
			// from behind there is hair and no skin, unless they are bald
			if (turn < 3 || turn > 5 || cut.cut == 7) continue;
			for (int y = -44; y < -8; y++) for (int x = -30; x <= 30; x++) { seen++; bare += skin(at(s, x, y)); }
			CHECK(cut.cut == 11 || cut.cut == 10 || bare * 100 < seen, "hair %d, side %d: skin shows through, %d of %d", hair, turn, bare, seen);
		}
	});

	// the whole figure: on its feet, upside down in the middle of a flip, and jumping
	Buddy b;
	b.outfit = 1;	// (long sleeves: the skin is the head's)
	const auto solid = makeSolid(b, 1);
	auto reach = [&](const Move& m, int& top, int& low, double& middle) {
		Shot s;
		render(*solid, m, k, s);
		top = 1 << 20; low = -top;
		for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++) if (s.px[(size_t)y * s.w + x] >> 24 >= 128) { top = std::min(top, y + s.y); low = std::max(low, y + s.y); }
		middle = s.hy;
	};
	int top, low, top2, low2;
	double head, head2;
	reach(Move(), top, low, head);
	CHECK(low > -8 && low < 12, "the feet are at %d", low);
	CHECK(top < -150 && top > -260, "the head's top is at %d", top);
	Move up;
	up.hop = 100;
	reach(up, top2, low2, head2);
	CHECK(low2 - low < -40 && low2 - low > -60, "a jump of 100 lifts the feet by %d", low - low2);
	Move over;
	over.flip = -.5f; over.hop = 100;
	reach(over, top2, low2, head2);
	CHECK(head2 > (top2 + low2) / 2 && head < (top + low) / 2, "head over heels, the head is not below (%.0f, %d to %d)", head2, top2, low2);
	// a quarter of the way backwards one looks at the face from below, forwards at the hair
	auto faceSeen = [&](float flip) {
		Move m;
		m.flip = flip; m.hop = 100;
		Shot s;
		render(*solid, m, k, s);
		int face = 0;
		for (uint32_t p : s.px) face += skin(p);
		return face;
	};
	CHECK(faceSeen(-.2f) > faceSeen(.2f) * 2, "backwards is the wrong way round");

	// Every dance and every rare move: nobody sinks into the floor or leaves the stage, and from one moment to the next, also
	// from one dance to another, no part of them jumps
	auto apart = [](const Shot& a, const Shot& b) { return std::abs(a.y - b.y) + std::abs(a.y + a.h - b.y - b.h); };
	auto dance = [&](const char* name, auto at, double beats) {
		Shot was;
		float before = 0;
		for (int i = 0; i <= (int)(beats * 12); i++)
		{
			float x = 0;
			const Move m = at(i / 12., x);
			Shot s;
			render(*solid, m, k, s);
			const int low = s.y + s.h, top = s.y;
			CHECK(low < 24 && top > -345 && std::fabs(x) < 200, "%s, beat %.2f: from %d to %d, %.0f aside", name, i / 12., top, low, x);
			if (i) CHECK(apart(s, was) < 112 && std::fabs(x - before) < 45, "%s jumps at beat %.2f: %d, %.0f", name, i / 12., apart(s, was), x - before);
			was = s; before = x;
		}
	};
	each(DANCES, [&](int d) {
		dance(danceName(d), [&](double t, float& x) { return danceMove(d, (d + 7) % DANCES, t, x); }, 7.99);
		for (int d2 = 0; d2 < d; d2++) CHECK(std::string(danceName(d)) != danceName(d2), "two dances are called %s", danceName(d));
		for (int turn = 0; turn < 8; turn++) CHECK((int)danceFace(d, turn) < MOODS, "%s has no such face", danceName(d));
	});
	for (const RareMove& r : RARES) dance(r.name, [&](double t, float& x) { return rareMove(r.move, (float)t, x); }, 3.99);

	// hats, outfits and moods: each looks like itself, and a hat stands as high as the picture leaves room for
	auto differ = [](const Shot& a, const Shot& b) {
		int n = 0;
		for (int y = std::min(a.y, b.y); y < std::max(a.y + a.h, b.y + b.h); y++) for (int x = std::min(a.x, b.x); x < std::max(a.x + a.w, b.x + b.w); x++) n += at(a, x, y) != at(b, x, y);
		return n;
	};
	Shot plain;
	render(*solid, Move(), k, plain);
	std::vector<Shot> seen;
	for (int hat = 1; hat < HATS; hat++)
	{
		Buddy h = b;
		h.hat = hat; h.hatColor = 5;
		Shot s;
		render(*makeSolid(h, 1), Move(), k, s);
		CHECK(differ(s, plain) > 100, "%s cannot be seen", HAT_NAME[hat]);
		CHECK(plain.y - s.y <= hatTall(hat) * k + 14, "%s is %d high", HAT_NAME[hat], plain.y - s.y);
		for (const Shot& o : seen) CHECK(differ(s, o) > 40, "%s looks like another hat", HAT_NAME[hat]);
		seen.push_back(s);
	}
	seen.assign(1, plain);
	for (int fit = 0; fit < OUTFITS; fit++)
	{
		if (fit == b.outfit) continue;
		Buddy h = b;
		h.outfit = fit;
		Shot s;
		render(*makeSolid(h, 1), Move(), k, s);
		for (const Shot& o : seen) CHECK(differ(s, o) > 60, "%s looks like another outfit", OUTFIT_NAME[fit]);
		seen.push_back(s);
	}
	seen.assign(1, plain);
	for (int mood = 1; mood < MOODS; mood++)
	{
		CHECK(!feel(*solid, (Mood)mood, false) && feel(*solid, (Mood)mood, true) && !feel(*solid, (Mood)mood, true), "mood %d has no face", mood);
		Move m;
		m.mood = (Mood)mood;
		Shot s;
		render(*solid, m, k, s);
		for (const Shot& o : seen) CHECK(differ(s, o) > 20, "mood %d looks like another", mood);
		seen.push_back(s);
	}

	// The engine: a ball between the sun and a wall puts a round shadow on the wall, only where shadows are wanted, and it
	// goes a step down when it is too slow for the machine and up again later
	{
		glow::Mesh wall, thing;
		wall.color = 0xffffffff; thing.color = 0xffff0000;
		wall.gloss = thing.gloss = 0;
		std::vector<glow::Corner> g;
		for (int r = 0; r < 2; r++) for (int c = 0; c < 2; c++) { glow::Corner q; q.p = { c * 200.f - 100, r * 200.f - 100, 0 }; g.push_back(q); }
		glow::surface(wall, g, 2, 2, false);
		glow::ball(thing, { 0, 0, 90 }, { 24, 24, 24 }, 15, 24);
		for (int q : { 0, 1, 2 })
		{
			glow::setQuality(q);
			glow::Scene scene(300, 300, 1, 150, 150);
			scene.add(wall, {}); scene.add(thing, {});
			glow::Picture p;
			scene.paint(p);
			auto white = [&](int x, int y) { return p.px[(size_t)(y - p.y) * p.w + x - p.x] >> 8 & 255; };
			// (the sun is up on the left: the shadow lies down on the right)
			CHECK(white(-70, -70) > 235 && (q ? white(49, 72) > 235 : white(49, 72) < 215), "step %d: %u in the light, %u in the shade", q, white(-70, -70), white(49, 72));
		}
		glow::setQuality(0); glow::automatic = true;
		for (int i = 0; i < 100; i++) glow::took(60);
		CHECK(glow::quality() == 2, "too slow, and still at step %d", glow::quality());
		for (int i = 0; i < 3000; i++) glow::took(2);
		CHECK(glow::quality() == 0, "fast again, and still at step %d", glow::quality());
		glow::automatic = false;
	}

	// three of them dancing, as the media player asks for them
	std::vector<Buddy> who(3);
	who[1].hair = 60; who[2].hair = 90;
	aurora::Canvas c(1024, 768);
	std::vector<Dancer> all;
	for (int i = 0; i < 3; i++) all.push_back({ &who[(size_t)i], 160.f + i * 160, 430, 226, Move() });
	for (int i = 0; i < 3 && !drawBuddies(c, all); i++) {}
	CHECK(drawBuddies(c, all, 0), "three dancers are not all ready after three pictures");
	const auto from = std::chrono::steady_clock::now();
	for (int i = 0; i < 20; i++) { for (Dancer& d : all) d.m.yaw = i * .3f; drawBuddies(c, all, 0); }
	printf("Starfolks as figures: %d hairs from 8 sides, three dancers in %.1f ms: %s\n", HAIRS, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count() / 20, bad ? "FAILED" : "ok");
	return bad != 0;
}
