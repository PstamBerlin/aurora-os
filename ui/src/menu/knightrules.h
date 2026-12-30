// The Wooden Knights, the rules alone: oneself and three others with wooden swords against one grumpy giant, all at the same
// time. One runs about, strikes, jumps, rolls out of the way and holds up a shield; the others help by themselves. The giant
// strolls, shows what he is about to do, does it, and then needs a moment: that is when to strike.
//
// Nobody is hurt: wooden swords only drive his grumpiness away, and when it is all gone he sits down and claps. He holds the
// lid of a pot before his head or his body until he has done something, and may be ticklish at one of them. A giant always
// does the same things in the same order, so he can be learnt.
//
// The floor is x to the right and z towards us, in the screen's units; y is up. Nothing here knows how it looks.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace knight {

const int GIANTS = 24, PART = 8, TEAM = 4, HEARTS = 5, CHEER = 8;	// CHEER: when it is full all four go at once
const float LEFT = 44, RIGHT = 596, BACK = -135, FRONT = 100;		// the floor
const float STEP = 1 / 120.f;
enum Place { None = -1, Head, Body, PLACES };
enum Attack { Yawn, Slam, Stomp, Sweep, Throw, Snack, Drum, Charge, Trick, ATTACKS };
enum Phase { Stroll, Wind, Blow, Open, Dizzy };			// Open: he needs a moment; Dizzy: a longer one
enum Job { Leaper, Spinner, Guard };				// what each of the three others is good at
enum What { Swung, Hit, Big, Clonk, Jumped, Rolled, Ouch, Blocked, Parry, Covered, Winding, Slammed, Stomped, Swept, Thrown, Returned, Charged, Yawning, Eating, Ate, Dropped, Helped, Fell, Shoved, Full, All, Won, Lost };
struct Told { What what; float x, y, z; int much; };			// something happened, there

struct Plan { int guard, itch, attack; };

inline uint32_t dice(int a, int b, int c)
{
	uint32_t h = 2166136261u;
	for (const int v : { a, b, c }) { h = (h ^ (uint32_t)v) * 16777619u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; }
	return h;
}
inline int hardness(int number) { return std::max(0, std::min(GIANTS - 1, number)); }
inline int moodOf(int number) { const int n = hardness(number); return 60 + n * 10 + (n % PART == PART - 1 ? 30 : 0); }
// how long he shows what he will do, and how long he strolls before, in seconds
inline float windTime(int number) { return 1.15f - .42f * hardness(number) / (GIANTS - 1); }
inline float strollTime(int number) { return 1.35f - .65f * hardness(number) / (GIANTS - 1); }

inline Plan planOf(int number, int turn)
{
	const int n = hardness(number);
	Plan p{ None, None, Slam };
	// the first giants teach one thing after the other, and what is new comes at once
	if (n >= 2 && ((int)(dice(n, turn, 1) % 100) < 50 + n || (n == 2 && !turn))) p.guard = (int)(dice(n, turn, 2) % PLACES);
	if (n >= 3 && ((int)(dice(n, turn, 3) % 100) < 40 || (n == 3 && !turn))) p.itch = p.guard == None ? (int)(dice(n, turn, 4) % PLACES) : 1 - p.guard;
	static const struct { int from, attack, often; } CAN[] = { { 0, Slam, 3 }, { 1, Stomp, 2 }, { 2, Sweep, 2 }, { 4, Throw, 2 }, { 6, Snack, 1 }, { 7, Drum, 2 }, { 9, Charge, 2 }, { 11, Trick, 2 } };
	std::vector<int> can;
	if (n < 2) can.push_back(Yawn);
	for (const auto& c : CAN) if (n >= c.from) for (int i = 0; i < c.often; i++) can.push_back(c.attack);
	p.attack = can[dice(n, turn, 5) % can.size()];
	for (const auto& c : CAN) if (n == c.from && !turn) p.attack = c.attack;
	if (turn && (p.attack == Snack || p.attack == Yawn) && planOf(number, turn - 1).attack == p.attack) p.attack = Slam;	// (not two cakes in a row)
	return p;
}

struct Input { float x = 0, z = 0; bool strike = false, jump = false, roll = false, all = false, shield = false; };	// (the shield is held, the others are pressed)

struct Hero
{
	float x = 170, z = 0, y = 0, up = 0;	// up: how fast they rise
	float goX = 0, goZ = 0;			// where to they run, as fast as that
	float yaw = 1.4f;			// where they look: atan2(x, z)
	float roll = -1, swing = -1, down = -1;	// seconds since it began, -1: not now
	int combo = 0;				// which of three strikes
	float again = 0, next = 0;		// for so long a strike goes on with the row; one was pressed a moment too early
	bool hits = false;			// this swing has met something
	bool shield = false, spent = false;	// spent: it was hit too often, the arm needs a rest
	float raised = 9, tired = 0, safe = 0;	// since when it is up; 0 to 3; nothing can happen to them for so long
};
struct Mate
{
	float x = 0, z = 0, y = 0, up = 0, yaw = 1.4f, goX = 0, goZ = 0;
	float swing = -1, down = -1, wait = 0, ready = 0;	// ready: when the one with the shield can step in again, in seconds
};
struct Ball { float x, y, z, goX, up, goZ; bool back; };

struct Battle
{
	int number = 0, mood = 0, hearts = HEARTS, cheer = 0, turn = 0, perfects = 0;
	bool slow = false;			// lost twice to him: he takes more time
	float time = 0;
	Phase phase = Stroll;
	float t = 0, most = 1;			// how long it goes on already, and how long it will
	float x = 440, z = -20, yaw = -1.2f, aim = -1.2f, hop = 0;	// the giant
	float wave = -1, waveX = 0, waveZ = 0;	// a stomp runs over the floor in a ring, so wide
	int bothered = 0;			// hit so often while he wasn't open: then he shoves one away
	int left = 0, taken = 0;		// blows or balls still to come; grumpiness lost while he eats
	int doing = Slam;			// (what he had planned, or what suits better)
	bool caught = false, wavePast = false;	// this one got somebody; the ring has passed oneself
	float together = -1;			// all four go: since when
	Hero me;
	Mate mate[TEAM - 1];
	std::vector<Ball> balls;
	std::vector<Told> told;			// since somebody last took them away

	Plan plan() const { return planOf(number, turn); }
	bool won() const { return mood <= 0; }
	bool lost() const { return hearts <= 0 && mood > 0; }
	bool over() const { return mood <= 0 || hearts <= 0; }
	bool open() const { return phase == Open || phase == Dizzy || (phase == Blow && (doing == Yawn || doing == Snack)); }
	int guard() const { return open() || (phase == Blow && doing == Charge) ? None : plan().guard; }
	int stars() const { return !won() ? 0 : hearts >= 4 ? 3 : hearts >= 2 ? 2 : 1; }
	float ease() const { return slow ? 1.4f : 1; }

	void step(float dt, const Input& in)
	{
		if (over()) return;
		time += dt;
		hero(dt, in);
		giant(dt);
		ring(dt);
		for (int i = 0; i < TEAM - 1; i++) help(i, dt);
		fly(dt);
		if (together >= 0) all(dt);
	}

private:
	static float size(float a, float b) { return std::sqrt(a * a + b * b); }
	static float turned(float from, float to, float most)	// a step towards an angle, the short way round
	{
		float d = std::remainder(to - from, 6.2831853f);
		return from + std::max(-most, std::min(most, d));
	}
	static float held(float v, float a, float b) { return std::max(a, std::min(b, v)); }
	void say(What w, float X, float Y, float Z, int much = 0) { if (told.size() < 64) told.push_back({ w, X, Y, Z, much }); }
	void go(Phase p, float seconds) { phase = p; t = 0; most = seconds; }
	void more(int n) { const bool was = cheer >= CHEER; cheer = std::min(CHEER, cheer + n); if (!was && cheer >= CHEER) say(Full, me.x, 100, me.z); }
	// nobody runs through him, or off the floor
	void keep(float& X, float& Z, float room) const
	{
		const float dx = X - x, dz = Z - z, d = size(dx, dz);
		if (d < room) { if (d < 1) X = x - room; else { X = x + dx / d * room; Z = z + dz / d * room; } }
		X = held(X, LEFT, RIGHT); Z = held(Z, BACK, FRONT);
	}
	void lose(int n, What w, float X, float Y, float Z)
	{
		n = std::min(n, mood);
		mood -= n; taken += n;
		say(w, X, Y, Z, n);
		if (mood <= 0) { balls.clear(); wave = -1; say(Won, x, 0, z); }
	}
	// a wooden sword meets him: n as strong as it is
	bool strike(int n, int place, float X, float Y, float Z, bool mine)
	{
		if (guard() == place) { if (mine) say(Clonk, x + (X - x) * .5f, place == Head ? 190 : 90, z + (Z - z) * .5f); return false; }
		const bool itch = plan().itch == place;
		// Before he has done anything a sword is hardly more than a fly to him, and one too many gets a shove
		if (open()) { n++; if (itch) n += mine ? 2 : 1; }
		else
		{
			n = 1;
			if (mine && ++bothered > 3)
			{
				const float d = std::max(1.f, size(X - x, Z - z));
				bothered = 0; me.down = .3f; me.swing = -1; me.goX = (X - x) / d * 520; me.goZ = (Z - z) / d * 520;
				say(Shoved, X, 60, Z);
				return false;
			}
		}
		lose(n, mine ? n > 3 ? Big : Hit : Helped, x + (X - x) * .4f, Y, z + (Z - z) * .4f);
		return true;
	}

	void hero(float dt, const Input& in)
	{
		Hero& h = me;
		h.safe = std::max(0.f, h.safe - dt); h.again = std::max(0.f, h.again - dt); h.next = std::max(0.f, h.next - dt);
		h.tired = std::max(0.f, h.tired - dt * .4f);
		if (h.tired < 1) h.spent = false;
		if (h.y > 0 || h.up > 0) { h.y += h.up * dt; h.up -= 980 * dt; if (h.y <= 0) h.y = h.up = 0; }
		const float dx = x - h.x, dz = z - h.z, far = size(dx, dz);
		if (h.down >= 0)
		{
			h.down += dt; h.shield = false;
			h.goX *= 1 - 5 * dt; h.goZ *= 1 - 5 * dt;
			if (h.down > .85f) h.down = -1;
		}
		else if (h.roll >= 0) { h.roll += dt; if (h.roll > .4f) h.roll = -1; }
		else
		{
			const float push = size(in.x, in.z);
			const bool free = h.swing < 0 || h.swing > .2f;
			if (in.roll && h.y <= 0 && free && together < 0)
			{
				// (nobody told where: away from him)
				const float ax = push > .2f ? in.x / push : far > 1 ? -dx / far : -1, az = push > .2f ? in.z / push : far > 1 ? -dz / far : 0;
				h.roll = 0; h.swing = -1; h.goX = ax * 430; h.goZ = az * 430; h.yaw = std::atan2(ax, az); h.shield = false;
				say(Rolled, h.x, 0, h.z);
			}
			else
			{
				if (in.jump && h.y <= 0 && !h.shield) { h.up = 350; say(Jumped, h.x, 0, h.z); }
				if (in.strike) h.next = .22f;
				if (h.next > 0 && (h.swing < 0 || h.swing > .26f))
				{
					h.combo = h.again > 0 ? (h.combo + 1) % 3 : 0;
					h.swing = 0; h.hits = false; h.next = 0; h.again = .75f; h.shield = false;
					say(Swung, h.x, 60 + h.y, h.z, h.combo);
				}
				const bool up = in.shield && h.y <= 0 && h.swing < 0 && !h.spent && together < 0;
				if (up && !h.shield) h.raised = 0;
				h.shield = up; h.raised += dt;
				const float fast = (h.shield ? 80 : h.swing >= 0 ? 95 : 205) / std::max(1.f, push);
				h.goX = in.x * fast; h.goZ = in.z * fast;
				if (h.swing >= 0 && far > 100 && far < 190) { h.goX += dx / far * 120; h.goZ += dz / far * 120; }	// (a step into it)
				h.yaw = turned(h.yaw, push > .2f && !h.shield && h.swing < 0 && far > 210 ? std::atan2(in.x, in.z) : std::atan2(dx, dz), 14 * dt);
			}
		}
		if (h.swing >= 0)
		{
			const float was = h.swing;
			h.swing += dt;
			if (was < .09f && h.swing >= .09f)
			{
				for (Ball& b : balls) if (!b.back && size(b.x - h.x, b.z - h.z) < 78 && std::fabs(b.y - 40 - h.y) < 60)
				{
					const float d = std::max(1.f, size(x - b.x, z - b.z));
					b.back = true; b.goX = (x - b.x) / d * 460; b.goZ = (z - b.z) / d * 460; b.up = 120;
					h.hits = true; say(Returned, b.x, b.y, b.z); more(1);
				}
				if (far < 128)
				{
					h.hits = true;
					const int place = h.y > 16 ? Head : Body;
					if (strike(1 + (h.combo == 2) + (place == Head), place, h.x, place == Head ? 185 : 80, h.z, true) && (h.combo == 2 || place == Head) && phase != Dizzy) more(1);	// (else he would never get up again)
				}
			}
			if (h.swing > (h.combo == 2 ? .42f : .3f)) h.swing = -1;
		}
		h.x += h.goX * dt; h.z += h.goZ * dt;
		if (together < 0) keep(h.x, h.z, 66);
		if (in.all && cheer >= CHEER && together < 0 && h.down < 0)
		{
			together = 0; cheer = 0; h.safe = 3; h.swing = h.roll = -1; h.shield = false; balls.clear(); wave = -1; hop = 0;
			go(Dizzy, 3); say(All, h.x, 60, h.z);
		}
	}

	// Something of his gets where oneself is. Returns whether it hurt
	bool meets(float X, float Z)
	{
		Hero& h = me;
		if (h.safe > 0 || h.down >= 0) return false;
		if (h.roll >= 0 && h.roll < .36f) return false;
		if (h.shield)
		{
			const float d = std::max(1.f, size(h.x - X, h.z - Z));
			if (h.raised < .24f)		// (just now: he staggers)
			{
				perfects++; more(2); say(Parry, h.x, 60, h.z); h.safe = .5f;
				if (phase != Dizzy) { left = 0; go(Dizzy, 2.2f * ease()); hop = 0; }
				return false;
			}
			h.x += (h.x - X) / d * 34; h.z += (h.z - Z) / d * 34; keep(h.x, h.z, 66);
			h.tired += 1; h.safe = .35f;
			if (h.tired >= 3) h.spent = true;
			say(Blocked, h.x, 60, h.z);
			return false;
		}
		Mate& g = mate[Guard];
		if (g.ready <= 0 && g.down < 0 && size(g.x - h.x, g.z - h.z) < 150)	// the one with the shield jumps in
		{
			g.x = h.x + (x - h.x) * .2f; g.z = h.z + (z - h.z) * .2f; g.ready = 14; g.wait = .8f; h.safe = .7f;
			say(Covered, g.x, 60, g.z);
			return false;
		}
		hearts--; caught = true;
		const float d = std::max(1.f, size(h.x - X, h.z - Z));
		h.down = 0; h.safe = 1.9f; h.swing = h.roll = -1; h.shield = false; h.goX = (h.x - X) / d * 260; h.goZ = (h.z - Z) / d * 260;
		say(Ouch, h.x, 60, h.z);
		if (hearts <= 0) { balls.clear(); wave = -1; say(Lost, h.x, 0, h.z); }
		return true;
	}
	// the same for the others: most of the time they jump aside; if not they sit down for a while
	void meetsMate(int i)
	{
		Mate& m = mate[i];
		if (m.down >= 0 || m.wait > 0 || m.y > 0) return;
		if (dice(number * 64 + i, turn, 7 + left) % 100 < 72) { m.up = 300; return; }
		m.down = 0; m.swing = -1;
		say(Fell, m.x, 40, m.z);
	}
	// how far a place on the floor is from the line his tool comes down on
	float beside(float X, float Z) const
	{
		const float dx = X - x, dz = Z - z, a = std::sin(aim), b = std::cos(aim), along = held(dx * a + dz * b, 70, REACH);
		return size(dx - a * along, dz - b * along);
	}
	void slam()
	{
		say(Slammed, x + std::sin(aim) * 200, 0, z + std::cos(aim) * 200);
		if (beside(me.x, me.z) < WIDE && me.y < 60) meets(x, z);
		for (int i = 0; i < TEAM - 1; i++) if (beside(mate[i].x, mate[i].z) < WIDE) meetsMate(i);
	}

public:
	static constexpr float REACH = 262, WIDE = 44, ROUND = 236;	// how far a slam gets, how wide; how far a sweep does

private:
	void giant(float dt)
	{
		t += dt;
		const float dx = me.x - x, dz = me.z - z, far = size(dx, dz), there = std::atan2(dx, dz);
		// (he never turns his back to us: whoever is behind him gets a stomp instead)
		const float to = held(there, -1.45f, 1.45f);
		switch (phase)
		{
		case Stroll:
		{
			yaw = aim = turned(yaw, to, 3.2f * dt);
			const float fast = 42 + 1.6f * number;
			if (far > 170) { x += dx / far * fast * dt; z += dz / far * fast * dt; }
			x = held(x, 110, 530); z = held(z, -80, 45);
			hop = far > 170 ? 5 * std::fabs(std::sin(time * 7)) : 0;
			if (t < most) return;
			doing = plan().attack; caught = false; taken = 0; hop = 0;
			if (std::fabs(there) > 1.8f && (doing == Slam || doing == Drum || doing == Trick)) doing = number ? Stomp : Yawn;
			bothered = 0;
			left = doing == Drum ? 3 : doing == Throw ? 1 + number / 8 : 1;
			static const float LONG[ATTACKS] = { .3f, 1, .95f, 1, .8f, .5f, .95f, 1.05f, 1.65f };
			go(Wind, windTime(number) * LONG[doing] * ease());
			say(Winding, x, 200, z, doing);
			return;
		}
		case Wind:
		{
			const float u = t / most;
			if (u < .68f) yaw = aim = turned(aim, to, (doing == Sweep ? 2.2f : 3.6f) * dt);
			if (doing == Stomp) hop = u < .55f ? 0 : 92 * std::sin(3.14159f * (u - .55f) / .45f);
			if (t < most) return;
			hop = 0;
			switch (doing)
			{
			case Slam: case Trick: go(Open, 1.75f); slam(); break;
			case Drum:
				left--;
				if (left) go(Wind, windTime(number) * .62f * ease()); else go(Open, 2);
				slam();
				break;
			case Stomp: go(Open, 1.5f); wave = 40; waveX = x; waveZ = z; wavePast = false; say(Stomped, x, 0, z); break;
			case Sweep: go(Blow, .26f); say(Swept, x, 60, z); break;
			case Throw: go(Blow, .1f); break;
			case Charge: go(Blow, 1.15f); say(Charged, x, 0, z); break;
			case Yawn: go(Blow, 1.7f); say(Yawning, x, 200, z); break;
			default: go(Blow, 2.5f * ease()); say(Eating, x, 200, z); break;
			}
			return;
		}
		case Blow:
			if (doing == Sweep)
			{
				yaw = aim + 1.5f - 3 * std::min(1.f, t / .24f);
				if (far < ROUND && me.y < 24 && !caught) { caught = true; meets(x, z); }
				if (phase != Blow) return;	// (held up at the right moment)
				if (t >= most) { for (int i = 0; i < TEAM - 1; i++) if (size(mate[i].x - x, mate[i].z - z) < ROUND) meetsMate(i); yaw = aim; go(Open, 1.35f); }
			}
			else if (doing == Throw)
			{
				yaw = aim = turned(yaw, to, 4 * dt);
				if (t < most) return;
				if (left > 0)
				{
					left--;
					const float bx = x + std::sin(aim) * 60, bz = z + std::cos(aim) * 60, d = std::max(1.f, size(me.x - bx, me.z - bz)), fast = 250 + 6 * number;
					balls.push_back({ bx, 150, bz, (me.x - bx) / d * fast, 0, (me.z - bz) / d * fast, false });
					balls.back().up = -110 * fast / d + .5f * 160 * d / fast;		// (it comes down where one stands)
					say(Thrown, bx, 150, bz);
					go(Blow, left ? .52f * ease() : .3f);
				}
				else go(Open, 1.35f);
			}
			else if (doing == Charge)
			{
				x += std::sin(aim) * 440 * dt; z += std::cos(aim) * 440 * dt;
				hop = 14 * std::fabs(std::sin(t * 15));
				if (far < 96 && me.y < 80 && !caught) { caught = true; meets(x, z); if (phase != Blow) return; }
				for (int i = 0; i < TEAM - 1; i++) if (size(mate[i].x - x, mate[i].z - z) < 90) meetsMate(i);
				const bool wall = x < 100 || x > 540 || z < -95 || z > 60;
				x = held(x, 100, 540); z = held(z, -95, 60);
				if (wall || t >= most) { hop = 0; say(Slammed, x, 0, z); go(caught ? Open : Dizzy, caught ? 1.2f : 2.3f); }
			}
			else if (doing == Snack)
			{
				if (taken >= CAKE) { say(Dropped, x, 200, z); more(1); go(Dizzy, 1.8f); }
				else if (t >= most) { const int m = std::min(moodOf(number), mood + 6 + number / 4) - mood; mood += m; say(Ate, x, 200, z, m); go(Open, .5f); }
			}
			else if (t >= most) go(Open, .2f);
			return;
		default:
			if (t < most || together >= 0) return;
			if (!caught) more(1);
			turn++;
			go(Stroll, strollTime(number) * ease());
			return;
		}
	}
	static const int CAKE = 6;		// so much while he eats, and the cake falls down

	void ring(float dt)
	{
		if (wave < 0) return;
		wave += (300 + 5 * number) * dt / ease();
		const float d = size(me.x - waveX, me.z - waveZ);
		if (!wavePast && wave >= d) { wavePast = true; if (me.y < 14) meets(waveX, waveZ); if (over()) return; }
		for (int i = 0; i < TEAM - 1; i++) { Mate& m = mate[i]; const float f = size(m.x - waveX, m.z - waveZ); if (std::fabs(f - wave - 34) < 6 && m.y <= 0 && m.down < 0) m.up = 270; }
		if (wave > 430) wave = -1;
	}

	void help(int i, float dt)
	{
		Mate& m = mate[i];
		m.wait = std::max(0.f, m.wait - dt); m.ready = std::max(0.f, m.ready - dt);
		if (m.y > 0 || m.up > 0) { m.y += m.up * dt; m.up -= 980 * dt; if (m.y <= 0) m.y = m.up = 0; }
		m.goX = m.goZ = 0;
		if (m.down >= 0) { m.down += dt; if (m.down > 1.9f) { m.down = -1; m.wait = .4f; } return; }
		if (m.swing >= 0) { m.swing += dt; if (m.swing > .4f) m.swing = -1; }
		if (together >= 0) return;
		const float dx = x - m.x, dz = z - m.z, far = std::max(1.f, size(dx, dz));
		float toX, toZ;
		const bool strikes = open();
		// (each at a place of their own round him, so that nobody stands in somebody else)
		if (strikes) { const float a = std::atan2(me.x - x, me.z - z) + (i - 1 + (i > 0)) * .62f; toX = x + std::sin(a) * 92; toZ = z + std::cos(a) * 80; }
		else
		{
			const float ax = me.x - x, az = me.z - z, d = std::max(1.f, size(ax, az)), a = std::atan2(ax / d, az / d) + (i - 1) * .95f;
			toX = me.x + std::sin(a) * 104; toZ = me.z + std::cos(a) * 96;
			if (toX < LEFT + 8 || toX > RIGHT - 8) toX = me.x + (i - 1) * 74 + (me.x < 320 ? 84 : -84);
		}
		toX = held(toX, LEFT, RIGHT); toZ = held(toZ, BACK, FRONT);
		const float gx = toX - m.x, gz = toZ - m.z, d = size(gx, gz), fast = strikes ? 235 : 185;
		if (d > 12 && m.wait <= 0) { m.goX = gx / d * fast; m.goZ = gz / d * fast; }
		m.x += m.goX * dt; m.z += m.goZ * dt;
		keep(m.x, m.z, 66);
		m.yaw = turned(m.yaw, strikes || d <= 12 ? std::atan2(dx, dz) : std::atan2(gx, gz), 9 * dt);
		if (strikes && d < 30 && far < 125 && m.wait <= 0 && m.y <= 0 && t > .35f)
		{
			const int place = i == Leaper ? Head : Body;
			m.swing = 0; m.wait = 2.6f + .5f * i;
			if (place == Head) m.up = 330;
			strike(1, place, m.x, place == Head ? 180 : 70, m.z, false);
		}
	}

	void fly(float dt)
	{
		for (size_t i = 0; i < balls.size();)
		{
			Ball& b = balls[i];
			b.x += b.goX * dt; b.z += b.goZ * dt; b.y += b.up * dt; b.up -= 160 * dt;
			bool gone = b.x < -40 || b.x > 680 || b.z < -260 || b.z > 240;
			if (b.y < 14) { b.y = 14; b.up = std::fabs(b.up) * .6f; }
			if (b.back)
			{
				if (size(b.x - x, b.z - z) < 70) { gone = true; lose(5, Big, b.x, 130, b.z); if (over()) return; if (phase != Dizzy) { left = 0; go(Dizzy, 1.8f); } }
			}
			else if (size(b.x - me.x, b.z - me.z) < 30 && b.y < 84 + me.y && b.y > me.y - 14 && !(me.roll >= 0 && me.roll < .36f) && me.safe <= 0)
			{
				gone = true;
				meets(b.x, b.z);
				if (over()) return;
			}
			if (gone) balls.erase(balls.begin() + (long)i); else i++;
		}
	}

	void all(float dt)
	{
		const float was = together;
		together += dt;
		if (was < .75f && together >= .75f) lose(16 + number / 2, Big, x, 130, z);
		if (together > 1.5f) { together = -1; me.safe = std::max(me.safe, .8f); keep(me.x, me.z, 90); go(Dizzy, 1); }
	}
};

inline Battle begin(int number, bool slow = false)
{
	Battle b;
	b.number = hardness(number); b.mood = moodOf(number); b.slow = slow; b.most = strollTime(number) * (slow ? 1.4f : 1) + .4f;
	static const float X[] = { 112, 60, 104 }, Z[] = { -62, 4, 66 };
	for (int i = 0; i < TEAM - 1; i++) { b.mate[i].x = X[i]; b.mate[i].z = Z[i]; }
	return b;
}

}
