// Starfolks as solid figures (src/buddies/solid.cpp): every hair from every side without a hole in it, the face only in
// front, and the moves the way round they are meant.
#include "buddies/solid.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>
#include "aurora/draw.h"
using namespace buddies;

static int bad = 0;
#define CHECK(x, ...) do { if (!(x)) { bad++; printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t at(const Shot& s, int x, int y)	// (as far from the feet, or a head's middle, as the shot counts)
{
	x -= s.x; y -= s.y;
	return x < 0 || y < 0 || x >= s.w || y >= s.h ? 0 : s.px[(size_t)y * s.w + x];
}
static bool skin(uint32_t p) { return p >> 24 > 200 && (p >> 16 & 255) > 150 && (p & 255) > 90; }	// (the hair here is dark)

int main()
{
	const float k = .5f, PI = 3.14159265f;
	for (int hair = 0; hair < HAIRS; hair++)
	{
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
	}

	// the whole figure: on its feet, upside down in the middle of a flip, and jumping
	Buddy b;
	const auto solid = makeSolid(b, 1);
	auto reach = [&](const Move& m, int& top, int& low, double& middle) {
		Shot s;
		render(*solid, m, k, s);
		top = 1 << 20; low = -top;
		double sum = 0, n = 0;
		for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++)
		{
			const uint32_t p = s.px[(size_t)y * s.w + x];
			if (p >> 24 < 128) continue;
			top = std::min(top, y + s.y); low = std::max(low, y + s.y);
			if (skin(p)) { sum += y + s.y; n++; }
		}
		middle = n ? sum / n : 0;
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
	CHECK(head2 > head + 30, "head over heels, the head is not below (%.0f, %.0f before)", head2, head);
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
