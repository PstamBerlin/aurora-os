#include "dances.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace buddies {
namespace {

const float PI = 3.14159265f;
float ease(float u) { u = std::max(0.f, std::min(1.f, u)); return u * u * (3 - 2 * u); }

// faces: what they feel, by turns (danceFace). arms: two letters are where the left and the right hand are (HANDS), four pairs go one a beat, eight one every half
// beat. Then how far each thing goes, 0 for not at all:
//   hop up on every beat; lean the head to and fro; sway the whole body; turn a little to and fro; walk on the spot;
//   squat down on every beat; kick a leg out, left and right in turn; step aside and back; spin so many times round in four
//   beats; nod the head
struct Line { const char* name; const char* faces; const char* arms; float hop, lean, sway, turn, walk, squat, kick, step, spin, nod; };
const char HANDS[] = "duoclhpafxtekbgsn";	// in the order of enum Hand
const Line TABLE[] = {
	{ "Hello hello", "hl",	"nu un nu un",			9, 6, 0, .3f, 0, 0, 0, 0, 0, 0 },
	{ "Jump up", "wl",		"uu dd uu dd",			32, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ "Side step", "hs",		"dd cc dd cc",			8, 5, 0, .5f, .8f, 0, 0, 18, 0, 0 },
	{ "Chicken", "lh",		"tt ff tt ff tt ff tt ff",	0, 0, 0, .25f, 0, .7f, 0, 0, 0, .1f },
	{ "Disco", "cs",		"pu pu xp pu",			0, 7, .06f, .35f, 0, .3f, 0, 0, 0, 0 },
	{ "Disco other way", "cs",	"up up px up",			0, -7, -.06f, -.35f, 0, .3f, 0, 0, 0, 0 },
	{ "Strong arms", "xh",	"ff uu ff uu",			5, 0, 0, .3f, 0, .5f, 0, 0, 0, 0 },
	{ "Zombie", ".z",		"aa aa aa aa",			0, 12, .1f, .25f, .7f, 0, 0, 10, 0, 0 },
	{ "Little train", "hl",	"hl lh hl lh hl lh hl lh",	0, 0, 0, .9f, 1, .15f, 0, 26, 0, 0 },
	{ "Swim", "hw",		"ad da ad da",			0, 6, 0, .3f, 0, .3f, 0, 14, 0, 0 },
	{ "Big wave", "lw",		"on uo ou no on uo ou no",	0, 0, .1f, 0, 0, .2f, 0, 0, 0, 0 },
	{ "Hula", "hv",		"pp pp pp pp",			0, -8, .13f, .3f, 0, .2f, 0, 6, 0, 0 },
	{ "Hawaii", "vh",		"no no on on",			0, 6, .1f, .35f, .4f, .1f, 0, 14, 0, 0 },
	{ "Kick kick", "hl",		"pp pp pp pp",			8, 0, 0, 0, 0, 0, 1, 0, 0, 0 },
	{ "Cancan", "lh",		"oo oo oo oo",			14, 0, 0, .15f, 0, 0, 1.2f, 0, 0, 0 },
	{ "Cossack", "xl",		"tt tt oo oo",			4, 0, 0, 0, 0, 1, .8f, 0, 0, 0 },
	{ "Penguin", ".h",		"nn nn nn nn",			0, 10, .16f, 0, .6f, 0, 0, 12, 0, 0 },
	{ "Bird", "hl",		"uu nn uu nn uu nn uu nn",	12, 0, 0, .3f, 0, 0, 0, 0, 0, 0 },
	{ "Aeroplane", "hs",		"oo oo oo oo",			0, 0, .2f, .4f, .5f, 0, 0, 20, 0, 0 },
	{ "Spinning top", "wy",	"oo oo oo oo",			0, 0, 0, 0, 0, 0, 0, 0, 1, 0 },
	{ "Ballet", "bh",		"kk kk oo kk",			10, 0, 0, 0, 0, 0, 0, 0, 1, 0 },
	{ "Rock", "xl",		"hl hl lh lh",			4, 0, 0, .2f, 0, .4f, 0, 0, 0, .3f },
	{ "Air guitar", "cl",		"ol oh ol oh ol oh ol oh",	0, 5, -.05f, .3f, 0, .4f, 0, 0, 0, .22f },
	{ "Drummer", "lh",		"hl lh hl lh hl lh hl lh",	0, 4, 0, 0, 0, .25f, 0, 0, 0, .18f },
	{ "Head bang", "xl",		"pp pp pp pp",			0, 0, 0, 0, 0, .35f, 0, 0, 0, .45f },
	{ "Yes yes", "hs",		"cc dd cc dd",			5, 0, 0, 0, 0, 0, 0, 0, 0, .3f },
	{ "Monkey", "wl",		"ud du ud du ud du ud du",	0, 8, 0, 0, 0, .6f, 0, 0, 0, 0 },
	{ "Gorilla", "xh",		"tn nt tn nt tn nt tn nt",	0, 5, .08f, 0, .5f, .5f, 0, 0, 0, 0 },
	{ "Crab", ".w",		"ff nn ff nn",			0, 0, 0, 0, .5f, .8f, 0, 34, 0, 0 },
	{ "Frog", "wl",		"gg uu gg uu",			46, 0, 0, 0, 0, .9f, 0, 0, 0, 0 },
	{ "Bunny", "hw",		"tt tt tt tt",			26, 0, 0, .4f, 0, .3f, 0, 0, 0, 0 },
	{ "Kangaroo", "lw",		"tt tt tt tt",			44, 0, 0, .8f, 0, .5f, 0, 22, 0, 0 },
	{ "Horse", "lh",		"aa ll aa ll aa ll aa ll",	10, 0, 0, .5f, .7f, .35f, 0, 12, 0, 0 },
	{ "Lasso", "hs",		"pu pk pu pk pu pk pu pk",	8, 0, .04f, .35f, .5f, .3f, 0, 8, 0, 0 },
	{ "Skater", "ch",		"bo ob bo ob",			0, 5, .13f, .6f, .9f, .3f, 0, 30, 0, 0 },
	{ "Surfer", "ch",		"on on no no",			0, 0, .12f, 1.1f, 0, .6f, 0, 12, 0, 0 },
	{ "Boxer", "xx",		"ah ha ah ha ah ha ah ha",	5, 0, 0, .35f, .5f, .25f, 0, 6, 0, 0 },
	{ "Karate", "xw",		"at ta at ta",			0, 0, 0, .4f, 0, .5f, .9f, 0, 0, 0 },
	{ "Goalkeeper", "wl",		"uo ou uo ou",			10, 0, .2f, 0, 0, .3f, 0, 30, 0, 0 },
	{ "Basketball", "hl",		"dl dl dl uu",			14, 0, 0, .3f, .3f, .4f, 0, 0, 0, 0 },
	{ "Windscreen wiper", ".d",	"on no on no",			0, 0, .24f, 0, 0, 0, 0, 0, 0, 0 },
	{ "Tick tock", ".h",		"dd dd dd dd",			0, 15, .1f, 0, 0, 0, 0, 0, 0, 0 },
	{ "Sleepy", "zz",		"ss dd ss dd",			0, 14, .05f, 0, 0, .15f, 0, 0, 0, .12f },
	{ "Peekaboo", "zw",		"ss oo ss oo",			0, 0, 0, 0, 0, .5f, 0, 0, 0, 0 },
	{ "Oh no", "d.",		"ee ee ee ee",			0, 13, .05f, .2f, 0, .2f, 0, 0, 0, 0 },
	{ "Flip-flop arms", "h.",	"bo ob bo ob bo ob bo ob",	0, 0, .09f, .15f, 0, .1f, 0, 0, 0, 0 },
	{ "Roller", "sh",		"hl lh hl lh hl lh hl lh",	0, 4, 0, .5f, 0, .5f, 0, 0, 0, 0 },
	{ "Pharaoh", "c.",		"fn fn nf nf",			0, 0, 0, 1.2f, .5f, 0, 0, 14, 0, .06f },
	{ "Statue", "ww",		"uo uo pk pk",			0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ "Clap clap turn", "hl",	"cc cc cc uu",			7, 0, 0, 0, 0, 0, 0, 0, 1, 0 },
	{ "Star jump", "lw",		"uu dd uu dd uu dd uu dd",	34, 0, 0, 0, 0, .2f, 0, 0, 0, 0 },
	{ "Marching band", "xh",	"hd dh hd dh",			5, 0, 0, .2f, 1, 0, 0, 0, 0, 0 },
	{ "Queen", "hb",		"pn pu pn pu pn pu pn pu",	0, 6, .04f, .3f, 0, 0, 0, 0, 0, 0 },
	{ "Moonwalkers' arms", "cs",	"db bd db bd",			0, 0, 0, .7f, .9f, 0, 0, 24, 0, 0 },
	{ "Snake", "v.",		"kk tt kk tt",			0, 10, .14f, .3f, 0, .5f, 0, 0, 0, 0 },
	{ "Washing machine", "yy",	"tt tt tt tt",			0, 0, 0, 1.3f, 0, .25f, 0, 0, 0, 0 },
	{ "Popcorn", "wl",		"dd uu tt oo dd uu tt oo",	40, 0, 0, .3f, 0, .3f, 0, 0, 0, 0 },
	{ "Rocker", "xl",		"uu uu uu uu",			6, 9, .1f, 0, 0, .2f, 0, 0, 0, 0 },
	{ "Helicopter", "yw",		"oo oo oo oo",			18, 0, 0, 0, 0, 0, 0, 0, 2, 0 },
	{ "Tightrope", "ww",		"oo oo oo oo",			0, 0, .17f, 0, 1, 0, 0, 0, 0, 0 },
	{ "Cheerleader", "sl",	"uu ou uu uo",			18, 0, 0, .2f, 0, .2f, .8f, 0, 0, 0 },
	{ "Shy", "b.",		"bb bb bb bb",			0, 9, .06f, .4f, 0, 0, 0, 0, 0, .1f },
	{ "Cool", "c.",		"xx xx pp pp",			0, 5, .03f, .3f, 0, .3f, 0, 0, 0, .15f },
	{ "Everybody", "hs",		"uu cc uu cc",			20, 5, 0, .3f, 0, .2f, 0, 10, 0, 0 },
};

Hand hand(char c) { const char* p = std::strchr(HANDS, c); return p && *p ? (Hand)(p - HANDS) : Hand::Down; }
Pose arms(int dance, int half)	// half: the half beat, 0 to 15
{
	const char* a = TABLE[dance].arms;
	const int pairs = ((int)std::strlen(a) + 1) / 3, i = (pairs == 8 ? half : half / 2) % pairs;
	return { hand(a[i * 3]), hand(a[i * 3 + 1]) };
}

}

const int DANCES = (int)(sizeof TABLE / sizeof *TABLE);
Mood danceFace(int dance, int turn)
{
	const char* f = TABLE[dance].faces;
	switch (f[turn % (int)std::strlen(f)])
	{
	case 'h': return Mood::Happy;
	case 'l': return Mood::Laugh;
	case 's': return Mood::Sing;
	case 'w': return Mood::Wow;
	case 'd': return Mood::Sad;
	case 'x': return Mood::Cross;
	case 'v': return Mood::Love;
	case 'z': return Mood::Sleepy;
	case 'k': return Mood::Wink;
	case 'c': return Mood::Cool;
	case 'y': return Mood::Dizzy;
	case 'b': return Mood::Shy;
	default: return Mood::Own;
	}
}
const char* danceName(int dance) { return TABLE[dance].name; }

Move danceMove(int dance, int before, double beats, float& x)
{
	const Line& l = TABLE[dance];
	const float b = (float)std::fmod(beats, 8.), f = b - std::floor(b), arc = 4 * f * (1 - f), two = std::sin(b * PI), four = std::sin(b * PI / 2);
	const int half = (int)(b * 2);
	Move m;
	m.pose = arms(dance, half);
	m.was = half ? arms(dance, half - 1) : before >= 0 ? arms(before, 15) : Pose();
	m.go = ease((b * 2 - half) * 1.45f);
	m.hop = l.hop * arc; m.lean = l.lean * two; m.sway = l.sway * two; m.yaw = l.turn * four; m.stride = l.walk * two;
	// (down as they land and up in the air: who only squats goes down on the beat's middle)
	m.squat = l.squat * (l.hop > 8 ? 1 - arc : arc);
	m.kick = l.kick * std::sin(f * PI) * ((int)b & 1 ? 1 : -1);
	m.nod = l.nod * (1 - std::cos(b * 2 * PI)) / 2;
	m.yaw += 2 * PI * l.spin * ease(std::fmod(b, 4.f) / 4);
	x += l.step * four;
	return m;
}

Move rareMove(Rare r, float t, float& x)
{
	const Pose Rest, Up{ Hand::Up, Hand::Up }, Out{ Hand::Out, Hand::Out }, Top{ Hand::Top, Hand::Top };
	const float f = t - std::floor(t), two = std::fmod(t, 2.f), arc = 4 * f * (1 - f);
	const int n = (int)t;
	Move m;
	// (from the arms of the step before to the new ones, in the first third of the step)
	auto arms = [&](Pose was, Pose now, float u) { m.was = was; m.pose = now; m.go = ease(u * 3); };
	auto hold = [&](Pose p) { m.was = m.pose = p; };
	switch (r)
	{
	case Rare::Flip:	// down, up and round, and landed on the second beat
	case Rare::Front:
	case Rare::Double:	// (twice round in the air, higher)
	{
		const float u = std::max(0.f, std::min(1.f, (two - .45f) / 1.2f));
		if (two < 1.6f) arms(Rest, Up, (two - .3f) / .6f);
		else arms(Up, Rest, (two - 1.6f) * 2.5f);
		m.hop = (r == Rare::Double ? 190 : 120) * 4 * u * (1 - u);
		m.flip = u < 1 ? ease(u) * (r == Rare::Front ? 1 : r == Rare::Double ? -2 : -1) : 0;
		m.yaw = .85f * ease((two - .1f) * 2.5f) * (1 - ease((two - 1.6f) * 2.5f));	// (half from the side one sees it best)
		m.squat = two < .45f ? std::sin(two / .45f * PI) : two > 1.65f ? std::sin((two - 1.65f) / .35f * PI) * .7f : 0;
		break;
	}
	case Rare::Pump:
	{
		const Pose L{ Hand::High, Hand::Low }, R{ Hand::Low, Hand::High };
		const int k = (int)(t * 2) & 1;
		arms(k ? L : R, k ? R : L, std::fmod(t * 2, 1.f));
		m.lean = 9 * std::sin(t * PI); m.yaw = .28f * std::sin(t * PI); m.squat = .3f * std::fabs(std::sin(t * 2 * PI)); x += 5 * std::sin(t * PI);
		break;
	}
	case Rare::Twirl: hold(Up); m.hop = 12 * arc; m.yaw = 2 * PI * (std::floor(t / 2) + ease(two / 1.8f)); break;
	case Rare::Slide:	// seen from the side, gliding backwards while the feet walk forwards
	{
		const bool back = t >= 2;
		const float round = ease(two * 3) * 2 - 1;	// (turning takes a third of a beat)
		m.yaw = (back ? 1.15f : -1.15f) * round;
		m.stride = std::sin(t * 2 * PI); m.lean = back ? 6 : -6; m.nod = .12f * std::sin(t * 2 * PI);
		x += (back ? 1 - two / 2 : two / 2) * 60 - 30;
		break;
	}
	case Rare::Robot:	// from one stiff pose to the next, all in the first moment of the beat
	{
		static const Pose P[] = { { Hand::Up, Hand::Low }, { Hand::Ahead, Hand::Hip }, { Hand::Low, Hand::Up }, { Hand::Hip, Hand::Ahead } };
		const float e = std::min(1.f, f * 7), way = (n & 1 ? 1 : -1) * (2 * e - 1);
		m.was = P[(n + 3) & 3]; m.pose = P[n & 3]; m.go = e;
		m.yaw = .6f * way; m.look = .35f * way; m.lean = 8 * way;
		break;
	}
	case Rare::Wheel:	// a cartwheel to the side and one back
	{
		const float u = ease(two / 1.8f);
		hold(two < .2f ? Out : Up);
		m.roll = t < 2 ? u : -u;
		x += 80 * (t < 2 ? u : 1 - u) - 40;
		break;
	}
	case Rare::Spin:	// upside down on their head, round and round
	{
		const float up = ease(t * 1.6f) * (1 - ease((t - 3.4f) * 1.7f));
		hold(Out);
		m.flip = .5f * up; m.yaw = 2 * PI * 3 * ease(t / 4); m.split = .5f * up;
		break;
	}
	case Rare::Headstand:	// upside down, the legs kicking to the beat
	{
		const float up = ease(t * 1.6f) * (1 - ease((t - 3.4f) * 1.7f));
		hold(up > .5f ? Up : Out);
		m.flip = .5f * up; m.yaw = PI * up + .5f * std::sin(t * PI / 4);	// (half round, or one would see only the back of the head) m.kick = up * std::sin(t * 2 * PI);
		break;
	}
	case Rare::Rocket:	// three beats to count down, then off
	{
		const float u = std::max(0.f, std::min(1.f, (t - 2) / 1.8f));
		hold(t < 2 ? Pose{ Hand::Clap, Hand::Clap } : Top);
		m.squat = t < 2 ? .4f + .3f * std::floor(t) : 0;
		if (t < 2) x += 3 * std::sin(t * 60);
		m.hop = 260 * 4 * u * (1 - u); m.yaw = 2 * PI * 2 * ease(u);
		break;
	}
	case Rare::Splits:	// down, and up again
	{
		const float s = ease(two * 2.2f) * (1 - ease((two - 1.35f) * 2));
		m.was = Rest; m.pose = Up; m.go = s; m.split = s; m.hop = two > 1.5f ? 30 * std::sin((two - 1.5f) * 2 * PI) : 0;
		if (m.hop < 0) m.hop = 0;
		break;
	}
	case Rare::Star:	// a star jump that turns in the air
	{
		const float u = std::max(0.f, std::min(1.f, (two - .4f) / 1.3f));
		m.was = Rest; m.pose = Up; m.go = std::sin(u * PI); m.split = .8f * std::sin(u * PI);
		m.hop = 130 * 4 * u * (1 - u); m.yaw = 2 * PI * ease(u); m.squat = two < .4f ? std::sin(two / .4f * PI) : 0;
		break;
	}
	default: break;
	}
	return m;
}

int soloist(const std::vector<std::string>& words, double beats)
{
	const int step = (int)std::floor(beats);
	int able = 0;
	for (const std::string& w : words) able += rareOf(w) >= 0;
	if (!able || step % 16 < 12) return -1;
	int k = step / 16 % able;
	for (int i = 0; i < (int)words.size(); i++) if (rareOf(words[(size_t)i]) >= 0 && !k--) return i;
	return -1;
}

Move partyMove(const std::vector<int>& deck, int i, int solo, const std::string& word, double beats, float& x)
{
	const int step = (int)std::floor(beats), turn = step / 8, rare = rareOf(word);
	const float f = (float)(beats - step);
	Move m;
	if (solo < 0 || rare < 0)
	{
		auto what = [&](int t) { return deck[(size_t)((t % 4 == 3 ? t + i * 7 : t) % (int)deck.size())]; };
		m = danceMove(what(turn), turn ? what(turn - 1) : -1, std::fmod(beats, 8.), x);
		m.mood = danceFace(what(turn), step / 2 + i);
	}
	else if (i == solo)
	{
		m = rareMove(RARES[rare].move, (float)(beats - std::floor(beats / 4) * 4), x);
		m.mood = m.hop > 40 || m.flip ? Mood::Wow : Mood::Happy;
	}
	else	// the others clap, and look at them
	{
		const Pose clap{ Hand::Clap, Hand::Clap };
		(step & 1 ? m.pose : m.was) = clap; m.go = std::min(1.f, f * 2.6f);
		m.hop = 6 * 4 * f * (1 - f); m.yaw = i < solo ? .35f : -.35f; m.look = m.yaw * .6f;
		m.mood = (step / 2 + i) & 1 ? Mood::Wow : Mood::Laugh;
	}
	return m;
}

}
