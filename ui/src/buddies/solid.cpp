// See solid.h. Lengths are the drawings' units; x to the right, y down, z towards us (glow.h).
#include "solid.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include "balloon.h"
#include "../glow/glow.h"

namespace buddies {
namespace {

using namespace glow;

// The head's shape: how wide it is at each height, from its drawing, and how deep
struct Egg
{
	float top = 0, chin = 0;
	std::vector<float> half;	// one for each unit from the top down
	Egg() {}
	explicit Egg(int face, float grow)
	{
		const std::vector<Point> p = headOutline(face, grow);
		top = chin = p[0].y;
		for (const Point& q : p) { top = std::min(top, q.y); chin = std::max(chin, q.y); }
		half.assign((size_t)(chin - top) + 2, 0);
		for (size_t i = 0; i < p.size(); i++)
		{
			const Point a = p[i], b = p[(i + 1) % p.size()];
			const int n = 2 + (int)std::fabs(a.y - b.y) * 2;
			for (int j = 0; j <= n; j++) { const float t = (float)j / n, y = a.y + (b.y - a.y) * t; float& h = half[(size_t)clamp(y - top + .5f, 0, half.size() - 1.f)]; h = std::max(h, std::fabs(a.x + (b.x - a.x) * t)); }
		}
	}
	float wide(float y) const
	{
		const float t = clamp(y - top, 0, half.size() - 1.001f);
		const int i = (int)t;
		return half[(size_t)i] + (half[(size_t)i + 1] - half[(size_t)i]) * (t - i);
	}
	float deep(float y) const
	{
		const float n = std::fabs((y - (top + chin) / 2) / ((chin - top) / 2));
		return n >= 1 ? 0 : (chin - top) * .415f * std::pow(1 - std::pow(n, 2.5f), .46f);
	}
	float at(float x, float y) const	// how far in front the skin is there; 0 beside the head
	{
		if (y <= top || y >= chin) return 0;
		const float w = wide(y), n = w > 0 ? x / w : 2;
		return n * n >= 1 ? 0 : deep(y) * std::sqrt(1 - n * n);
	}
};

}

static uint32_t dark(uint32_t c)	// what lies behind is a little darker
{
	return ((c & 0xff00ff) * 230 >> 8 & 0xff00ff) | ((c & 0xff00) * 230 >> 8 & 0xff00);
}

struct Solid
{
	Buddy who;
	float fine = 1;
	Egg egg;
	Sheet face, moods[MOODS], hair, back, beard, glass, sign;
	std::vector<Mesh> head;		// round the head's own middle
	std::vector<Mesh> last;		// see-through, after everything else
};

namespace {

// what paint does with a brush, cut out as a drawing
template <class F> Sheet drawn(float fine, F paint)
{
	const float left = -205, up = -215, w = 410, h = 420;
	aurora::Canvas c((int)(w * fine) + 2, (int)(h * fine) + 2);
	std::fill(c.px.begin(), c.px.end(), 0u);
	Brush b(c);
	b.raw = b.flat = true;
	b.place(-left * fine, -up * fine, fine, fine);
	paint(b);
	Sheet s;
	s.fine = fine;
	int x0 = c.w, y0 = c.h, x1 = 0, y1 = 0;
	for (int y = 0; y < c.h; y++) for (int x = 0; x < c.w; x++) if (c.px[(size_t)y * c.w + x] >> 24) { x0 = std::min(x0, x); x1 = std::max(x1, x + 1); y0 = std::min(y0, y); y1 = std::max(y1, y + 1); }
	if (x0 >= x1) return s;
	x0 = std::max(0, x0 - 2); y0 = std::max(0, y0 - 2); x1 = std::min(c.w, x1 + 2); y1 = std::min(c.h, y1 + 2);
	s.w = x1 - x0; s.h = y1 - y0; s.x0 = left + x0 / fine; s.y0 = up + y0 / fine;
	s.px.resize((size_t)s.w * s.h);
	for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++)
	{
		const uint32_t q = c.px[(size_t)(y + y0) * c.w + x + x0], a = q >> 24, k = a + (a >> 7);
		s.px[(size_t)y * s.w + x] = a << 24 | ((q & 0xff00ff) * k >> 8 & 0xff00ff) | ((q & 0xff00) * k >> 8 & 0xff00);
	}
	return s;
}
Sheet draw(const Buddy& who, int part, Mood mood, float fine) { return drawn(fine, [&](Brush& b) { drawLayer(b, who, part, mood); }); }

// The sign of Foil, Peter's screen protectors, 100 wide round 0,0: his own word, its i a phone whose film is being peeled
// off. ground: the cloth it is sewn on; on a dark one the word is white
void foilSign(Brush& b, uint32_t ground, bool dark)
{
	const uint32_t ink = dark ? 0xffffffff : 0xff141414, white = 0xffffffff;
	b.place(0, 0, .089f, .089f);
	b.place(-684, -288, 1, 1);
	b.move(123, 139).line(469, 139).line(469, 239).line(242, 239).line(242, 292).line(460, 292).line(460, 392).line(242, 392).line(242, 522).line(123, 522).fill(ink);
	b.oval(680, 376, 191, 155).fill(ink);
	b.oval(680, 376, 73, 69).fill(ground);
	b.box(1128, 129, 118, 393, 0).fill(ink);
	b.oval(990, 105, 59, 60).fill(ink);
	b.box(906, 192, 176, 330, 46).fill(ink);
	b.box(922, 208, 144, 298, 30).fill(dark ? ground : white);
	b.box(928, 213, 133, 288, 24).fill(0xffa78bfa);
	b.move(1062, 420).line(1062, 502).line(981, 502).fill(dark ? ground : white);
	b.oval(994, 238, 8, 8).fill(ink);
	b.move(954, 389).line(998, 293).stroke(13, white);
	b.move(981, 420).line(1062, 420).line(981, 500).line(981, 420).line(1062, 420).stroke(11, ink);
	b.move(986, 426).line(1049, 426).line(986, 488).fill(0xfffde68a);
}

// how thick each place of a drawing is, blown up like a balloon, in units
struct Thick
{
	const Sheet& s;
	std::unique_ptr<Balloon> b;
	explicit Thick(const Sheet& s) : s(s)
	{
		if (s.empty()) return;
		std::vector<float> a(s.px.size());
		for (size_t i = 0; i < a.size(); i++) a[i] = (float)(s.px[i] >> 24) / 255;
		b.reset(new Balloon(std::move(a), s.w, s.h));
	}
	float at(float x, float y) const
	{
		const float u = (x - s.x0) * s.fine, v = (y - s.y0) * s.fine;
		return !b || u < 0 || v < 0 || u >= s.w || v >= s.h ? 0 : std::sqrt(b->at(u, v).u) / s.fine;
	}
};

// What a drawing shows, as a body of its own. shape(x, y, front, back) says how far each place reaches to the front and
// to the back, and whether one can see it at all; at the drawing's edge the two meet
template <class F> void relief(Mesh& m, const Sheet& s, F shape)
{
	if (s.empty()) return;
	const float step = 5;
	const int cols = (int)(s.w / s.fine / step) + 3, rows = (int)(s.h / s.fine / step) + 3;
	struct Spot { float x, y, z[2]; bool in, edge, seen; };
	std::vector<Spot> g((size_t)rows * cols);
	for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
	{
		Spot& p = g[(size_t)r * cols + c];
		p.x = s.x0 + (c - .5f) * step; p.y = s.y0 + (r - .5f) * step;
		p.in = s.solid(p.x, p.y) > .5f; p.edge = false;
	}
	// a place just outside is moved to where the drawing begins
	for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
	{
		Spot& p = g[(size_t)r * cols + c];
		if (p.in) continue;
		float best = 1e9f, bx = 0, by = 0;
		for (int k = 0; k < 9; k++)
		{
			const int rr = r + k / 3 - 1, cc = c + k % 3 - 1;
			if (rr < 0 || cc < 0 || rr >= rows || cc >= cols || !g[(size_t)rr * cols + cc].in) continue;
			float a = 0, b = 1;
			const float dx = (cc - c) * step, dy = (rr - r) * step;
			for (int n = 0; n < 5; n++) { const float t = (a + b) / 2; if (s.solid(p.x + dx * t, p.y + dy * t) > .5f) b = t; else a = t; }
			const float far = b * std::hypot(dx, dy);
			if (far < best) { best = far; bx = dx * b; by = dy * b; }
		}
		if (best < 1e8f) { p.edge = true; p.x += bx; p.y += by; }
	}
	for (Spot& p : g)
	{
		p.seen = shape(p.x, p.y, p.z[0], p.z[1]);
		if (!p.in) p.z[0] = p.z[1] = (p.z[0] + p.z[1]) / 2;
	}
	for (int side = 0; side < 2; side++)
	{
		const int first = (int)m.c.size();
		auto at = [&](int r, int c) -> V { const Spot& p = g[(size_t)std::max(0, std::min(rows - 1, r)) * cols + std::max(0, std::min(cols - 1, c))]; return { p.x, p.y, p.z[side] }; };
		for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
		{
			const Spot& p = g[(size_t)r * cols + c];
			Corner q;
			q.p = { p.x, p.y, p.z[side] };
			if (p.edge)
			{
				// (it looks away from the shape)
				V out;
				for (int k = 0; k < 9; k++) { const int rr = std::max(0, std::min(rows - 1, r + k / 3 - 1)), cc = std::max(0, std::min(cols - 1, c + k % 3 - 1)); if (!g[(size_t)rr * cols + cc].in) out = out + V{ (float)(k % 3 - 1), (float)(k / 3 - 1), 0 }; }
				q.n = unit(out + V{ 0, 0, side ? -.4f : .4f });
			}
			else
			{
				const V n = cross(at(r, c + 1) - at(r, c - 1), at(r + 1, c) - at(r - 1, c));
				q.n = unit(side ? n * -1 : n);
			}
			q.u = (p.x - s.x0) * s.fine; q.v = (p.y - s.y0) * s.fine;
			m.c.push_back(q);
		}
		for (int r = 0; r + 1 < rows; r++) for (int c = 0; c + 1 < cols; c++)
		{
			const int a = r * cols + c;
			auto put = [&](int x, int y, int z) {
				const Spot &p = g[(size_t)x], &q = g[(size_t)y], &o = g[(size_t)z];
				if (!(p.in || p.edge) || !(q.in || q.edge) || !(o.in || o.edge) || (!p.seen && !q.seen && !o.seen)) return;
				for (int k : { x, side ? z : y, side ? y : z }) m.t.push_back(first + k);
			};
			// (cut the way that keeps a corner that is outside on its own)
			const bool other = !(g[(size_t)a].in || g[(size_t)a].edge) || !(g[(size_t)a + cols + 1].in || g[(size_t)a + cols + 1].edge);
			if (other) { put(a, a + 1, a + cols); put(a + 1, a + cols + 1, a + cols); }
			else { put(a, a + 1, a + cols + 1); put(a, a + cols + 1, a + cols); }
		}
	}
}

void build(Solid& s)
{
	const Buddy& w = s.who;
	const uint32_t skin = SKIN[w.skin], hair = HAIR_COLOR[w.hairColor];
	const HairCut cut = hairCut(w.hair);
	s.egg = Egg(w.face, 0);
	const Egg& egg = s.egg;
	s.face = draw(w, Layer::Features, Mood::Own, s.fine);
	s.hair = draw(w, Layer::Crown, Mood::Own, s.fine);
	s.back = draw(w, Layer::Behind, Mood::Own, s.fine);
	s.beard = draw(w, Layer::Beard, Mood::Own, s.fine);
	s.glass = draw(w, Layer::Glasses, Mood::Own, s.fine);

	auto lies = [](Corner& c, const Sheet& s) { c.u = (c.p.x - s.x0) * s.fine; c.v = (c.p.y - s.y0) * s.fine; };

	// the head itself: in front with the face on it, behind plain
	for (int half = 0; half < 2; half++)
	{
		Mesh m;
		m.skin = half ? Skin::Plain : Skin::Over; m.color = skin; m.sheet = &s.face; m.gloss = .2f;
		std::vector<Corner> g;
		const int rows = 31, cols = 27;
		for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
		{
			const float y = (egg.top + egg.chin) / 2 - (egg.chin - egg.top) / 2 * std::cos(PI * r / (rows - 1)), a = PI * ((float)c / (cols - 1) - .5f + half);
			Corner q;
			q.p = { r && r < rows - 1 ? egg.wide(y) * std::sin(a) : 0, y, r && r < rows - 1 ? egg.deep(y) * std::cos(a) : 0 };
			lies(q, s.face);
			g.push_back(q);
		}
		surface(m, std::move(g), rows, cols, false);
		seam(m, rows, cols);
		s.head.push_back(std::move(m));
	}
	{
		Mesh m;
		m.color = skin;
		for (int e = -1; e <= 1; e += 2) ball(m, { e * (egg.wide(8) + 2), 8, -2 }, { 12, 20, 11 }, 13, 18);
		s.head.push_back(std::move(m));
	}
	{
		// the nose, with its lines on it
		const float size = (1 + .4f * w.noseSize) * 11, y = faceY(24.5f, w.noseY) - 4 + .06f * size;
		Mesh m;
		m.skin = Skin::Over; m.color = skin; m.sheet = &s.face; m.gloss = .35f;
		ball(m, { 0, y, egg.at(0, y) - 1 }, { size * .4f, size * .34f, size * .42f });
		for (Corner& c : m.c) lies(c, s.face);
		s.head.push_back(std::move(m));
	}

	// The hair that lies on the head, a shell a little bigger than it: in front where it is drawn, at the back down to the
	// neck, or as far as long hair falls
	const Thick crown(s.hair), chin(s.beard);
	const Egg wideCap(w.face, 12), slimCap(w.face, 6);
	const bool bald = cut.cut == 7, high = cut.cut == 8 || cut.cut == 11, falls = cut.behind >= 1 && cut.behind <= 3, curls = cut.behind == 8 && !bald;
	const float cloth = s.back.empty() ? 0 : s.back.y0 + s.back.h / s.fine - 2;	// the lowest of it
	const bool shell = (falls || curls) && !s.back.empty();
	// how far to the side a drawing reaches, for each unit down
	auto sides = [&](const Sheet& d) {
		std::vector<float> reach;
		for (float y = -200; y < 220; y++)
		{
			float r = 0;
			for (float x = 200; x > 0 && !r; x -= 1.5f) if (d.solid(x, y) > .5f || d.solid(-x, y) > .5f) r = x;
			reach.push_back(r || reach.empty() ? r : y > 0 || y > d.y0 + d.h / d.fine - 8 ? reach.back() : 0);
		}
		return reach;
	};
	const std::vector<float> backSides = shell ? sides(s.back) : std::vector<float>(), hairSides = sides(s.hair);
	const float top = high ? s.hair.y0 + 3 : wideCap.top;
	auto capWide = [&](float y) {
		const float t = smooth(-55, 5, y), w = wideCap.wide(y) * (1 - t) + std::max(slimCap.wide(y), y > 40 ? egg.wide(40) * .8f : 0.f) * t;
		if (!high || y > -40) return w;
		float sum = 0;
		for (int k = -4; k <= 4; k++) sum += hairSides[(size_t)clamp(y + 200 + k * 2, 0, 419)];
		return std::max(w, sum / 9);
	};
	auto capDeep = [&](float y) {
		const float t = smooth(-55, 5, y), d = wideCap.deep(y) * (1 - t) + slimCap.deep(y) * t;
		return high && y < -40 ? std::max(d, capWide(y) * .92f) : d;
	};
	auto reaches = [&](float y) { float sum = 0; for (int k = -4; k <= 4; k++) sum += backSides[(size_t)clamp(y + 200 + k * 2, 0, 419)]; return sum / 9; };
	if (!s.hair.empty()) for (int half = 0; half < 2 + shell; half++)
	{
		// (long hair and curls are a second shell, further out)
		const bool all = half == 2, rest = half == 1 && bald;
		const float from = rest ? -52 : all ? std::min(wideCap.top, s.back.y0 + 3) : top, low = half ? all ? falls ? cloth : 62 : cut.neck : 70;
		Mesh m;
		m.skin = Skin::Cut; m.sheet = &s.hair; m.color = half ? hair : 0; m.gloss = .1f; m.shine = .42f; m.both = true;
		if (all) { m.sheet = &s.back; m.color = curls ? dark(hair) : 0; }
		// (from here up there is hair everywhere, whatever the drawing says)
		const float sure = bald ? -200 : all || cut.cut == 11 ? m.sheet->y0 + 14 : cut.cut == 2 || cut.cut == 5 ? -114.f : -105.f;
		std::vector<Corner> g;
		const int rows = all ? 34 : 29, cols = 43;
		for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
		{
			const float a = PI * ((float)c / (cols - 1) - .5f + (half ? 1 : 0)), side = std::fabs(std::sin(a));
			// behind the ear it goes up
			const float to = !half || all ? low : low - (low - std::max(-6.f, cut.side)) * std::pow(side, 5.f);
			// (closer together where the top bends)
			const float t = (float)r / (rows - 1), y = from + (to - from) * (rest ? t : t * t * .75f + t * .25f);
			const bool pole = !r && !rest;
			Corner q;
			float wide = capWide(y), deep = capDeep(y), thick;
			if (all)
			{
				const float down = smooth(10, 100, y);
				wide = std::max(falls && y < 0 ? wide : 0.f, reaches(y));
				deep = std::max({ capDeep(std::min(y, 20.f)) * (1 - down) + (falls ? 50 : 40) * down, egg.deep(y) + 7, 6.f });
				if (curls) deep = std::max(deep, wide * .92f);
				thick = curls ? 5 * std::fabs(std::sin(a * 6 + ((int)std::floor((y + 300) / 30) & 1) * PI / 2)) * std::fabs(std::sin(y * PI / 30)) : 1;
			}
			else if (half) thick = 3 * std::min(1.f, std::sqrt(std::max(0.f, (to - y) / 26))) - (rest ? 6 * (1 - std::min(1.f, (y - from) / 12)) : 0);
			else thick = (std::min(5.f, crown.at(capWide(y) * std::sin(a) * .96f, y) * .4f) - 2) * (1 - smooth(.75f, 1, side)) + 3 * smooth(.75f, 1, side);
			// it lies in locks, shallow at the top and deeper towards the tips
			if (!rest && !curls && cut.cut != 4) thick += 3.4f * smooth(from + 6, from + 66, y) * (std::fabs(std::sin(a * 5.5f + .4f + std::sin(y * .03f) * .35f)) - .5f);
			float x = wide * std::sin(a);
			// (the drawing's own edge comes to lie at the side, wherever it is)
			const float edge = all ? backSides[(size_t)clamp(y + 200, 0, 419)] : hairSides[(size_t)clamp(y + 200, 0, 419)];
			if (!bald && edge > 6 && edge < wide * 1.02f) x += (edge * .96f * std::sin(a) - x) * std::max(std::pow(side, 4.f), clamp((wide - edge) / wide * 4, 0, 1));
			q.p = { pole ? 0 : (wide + thick) * std::sin(a), y, pole ? 0 : (deep + thick) * std::cos(a) };
			q.u = (x * .97f - m.sheet->x0) * s.fine; q.v = (std::max(y, sure) - m.sheet->y0) * s.fine;
			g.push_back(q);
		}
		surface(m, std::move(g), rows, cols, false);
		seam(m, rows, cols);
		s.head.push_back(std::move(m));
	}
	// What stands out or hangs down, each a round thing of its own
	const float side = w.flip ? -1.f : 1.f, broad = w.face < FACES ? egg.wide(-46) + 2 : 92;
	Mesh tuft, band;
	tuft.color = dark(hair); tuft.gloss = .12f; tuft.shine = .34f; band.color = 0xef5a8c; band.gloss = .4f;
	auto spike = [&](V from, V way, float r, float length) { const V d = unit(way), tip = from + d * length; tube(tuft, from, (from + tip) * .5f, tip, r, 1, 3, 8); };
	auto tail = [](float most, float at) { return [=](float t) { return t < at ? most * (.55f + .45f * std::sin(t / at * PI / 2)) : std::max(2.f, most * std::cos((t - at) / (1 - at) * PI / 2)); }; };
	if (!bald || cut.behind == 9) switch (cut.behind)
	{
	case 4:	// a ponytail, high
		tube(tuft, V{ side * 46, -112, -30 }, V{ side * 190, -210, -40 }, V{ side * 122, 22, -46 }, tail(27, .45f), 14, 14);
		ball(band, { side * 54, -120, -31 }, { 15, 17, 17 });
		break;
	case 5:	// two bunches
		for (int e = -1; e <= 1; e += 2)
		{
			tube(tuft, V{ e * (broad + 2), -48, -8 }, V{ e * (broad + 92), -84, -14 }, V{ e * (broad + 30), 88, -8 }, tail(27, .5f), 12, 14);
			ball(band, { e * (broad + 11), -50, -8 }, { 11, 16, 16 });
		}
		break;
	case 6:	// a bun
		ball(tuft, { 0, -142, -16 }, { 42, 35, 40 }, 13, 20);
		ball(band, { 0, -118, -14 }, { 29, 9, 28 });
		break;
	case 7:	// spikes all round, but not over the face
		for (int ring = 0; ring < 4; ring++)
		{
			const float up = 1.25f - ring * .5f;	// (how steep they point up)
			const int n = ring ? 9 + ring : 5;
			for (int i = 0; i < n; i++)
			{
				const float a = ring ? PI * (.5f + (i + (ring & 1) * .5f) / (n - .5f)) : 2 * PI * i / n;
				const V d = { std::sin(a) * std::cos(up), -std::sin(up), std::cos(a) * std::cos(up) }, at = { d.x * 96, -20 + d.y * 98, d.z * 90 };
				spike(at, d, 25, 46);
			}
		}
		break;
	case 9:	// two plaits
		for (int e = -1; e <= 1; e += 2)
		{
			for (int i = 0; i < 5; i++) ball(tuft, { e * (broad + 9 + (i % 2 ? 4 : -2)), 24 + i * 30.f, -2 + (i % 2 ? 5.f : -5.f) }, { 21.f - i, 21, 20.f - i });
			ball(band, { e * (broad + 8), 172, 0 }, { 13, 8, 13 });
			tube(tuft, V{ e * (broad + 8), 178, 0 }, V{ e * (broad + 8), 188, 0 }, V{ e * (broad + 7), 200, 0 }, tail(12, .4f), 4, 10);
		}
		break;
	case 10:	// all of it over one shoulder
		tube(tuft, V{ -side * (broad - 16), 6, -34 }, V{ -side * (broad + 50), 70, -20 }, V{ -side * (broad - 26), 178, 40 }, tail(27, .45f), 12, 14);
		break;
	default: break;
	}
	Mesh front;
	front.color = hair; front.gloss = .12f; front.shine = .38f;
	std::swap(tuft, front);
	if (cut.cut == 3)	// up in spikes
		for (int row = 0; row < 4; row++) for (int i = 0; i < 5 - (row & 1); i++)
		{
			const float x = (i - (4 - (row & 1)) / 2.f) * 38, z = 52 - row * 38.f, y = -16 - 98 * std::sqrt(std::max(.1f, 1 - x * x / 10400 - z * z / 9800));
			spike({ x, y, z }, { x * .5f, -100, z * .5f + 14 }, 23, 52);
		}
	if (cut.cut == 4)	// curls on top and over the forehead
		for (int row = 0; row < 5; row++) for (int i = 0; i < 7; i++)
		{
			const float up = .62f + row * .36f, a = (i - 3 + (row & 1) * .5f) * .42f;	// from the forehead over the top
			const V d = { std::sin(a), -std::sin(up) * std::cos(a), std::cos(up) * std::cos(a) };
			ball(tuft, { d.x * 98, -18 + d.y * 100, d.z * 92 }, { 22, 21, 22 }, 7, 11);
		}
	std::swap(tuft, front);
	if (cut.cut == 10)	// a bow
	{
		const float z = egg.at(44, -96) + 4;
		for (int e = -1; e <= 1; e += 2) ball(band, { side * 44 + e * 23.f, -118, z }, { 21, 22, 11 });
		Mesh knot;
		knot.color = 0xc93c70; knot.gloss = .4f;
		ball(knot, { side * 44, -118, z + 4 }, { 10, 11, 11 });
		s.head.push_back(std::move(knot));
	}
	if (cut.cut == 11)	// the cap's button
	{
		Mesh knob;
		knob.color = 0x4b38b0; knob.gloss = .3f;
		ball(knob, { 0, top - 2, 0 }, { 10, 6, 10 });
		s.head.push_back(std::move(knob));
	}
	for (Mesh* m : { &tuft, &front, &band }) if (!m->t.empty()) s.head.push_back(std::move(*m));
	{
		Mesh m;
		m.skin = Skin::Cut; m.sheet = &s.beard; m.color = HAIR_COLOR[w.beardColor]; m.gloss = .25f;
		relief(m, s.beard, [&](float x, float y, float& front, float& rear) {
			// below the chin it hangs a little in front
			const float t = chin.at(x, y), e = std::max(egg.at(x, y), y > egg.chin - 26 ? 46 * std::sqrt(std::max(0.f, 1 - x * x / 3600)) : 0.f);
			front = e + std::min(8.f, t * .8f); rear = e - std::min(14.f, t) - 2;
			return true;
		});
		s.head.push_back(std::move(m));
	}
	if (!s.glass.empty())
	{
		Mesh m;
		m.skin = Skin::Glass; m.sheet = &s.glass; m.both = true; m.gloss = .3f;
		const float size = 92 * (.4f * w.glassSize + 1) / 2.6f, y = faceY(21, w.glassY) - 2;
		std::vector<Corner> g;
		const int rows = 9, cols = 17;
		for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
		{
			Corner q;
			const float x = size * 1.12f * (2.f * c / (cols - 1) - 1), yy = y + size * .5f * (2.f * r / (rows - 1) - 1);
			q.p = { x, yy, egg.at(0, y) + 9 - 26 * (x / size) * (x / size) };
			lies(q, s.glass);
			g.push_back(q);
		}
		surface(m, std::move(g), rows, cols, false);
		s.last.push_back(std::move(m));
		Mesh arms;
		arms.color = GLASS_COLOR[w.glassColor];
		for (int e = -1; e <= 1; e += 2)
		{
			const V a = { e * size * 1.03f, y - size * .11f, egg.at(0, y) - 18 }, b = { e * (egg.wide(0) + 5), -2, -8 };
			tube(arms, a, (a + b) * .5f + V{ e * 5.f, 0, 0 }, b, 2.6f, 2.6f, 4, 6);
		}
		s.head.push_back(std::move(arms));
	}
}

// an arm bends round pull on its way from the shoulder to the hand. e: -1 the left one, 1 the right one
struct Arm { V pull, hand; };
Arm arm(Hand h, int e, float w, float top, float trunk, float deep)
{
	V p, o;	// (x is how far out to its own side)
	switch (h)
	{
	case Hand::Up: p = { w + 52, 52, 2 }; o = { std::max(132.f, w + 74), -28, 14 }; break;
	case Hand::Out: p = { w + 30, 22, 0 }; o = { w + 80, 18, 4 }; break;
	case Hand::Clap: p = { w + 44, 30 + trunk * .42f, 24 }; o = { 10, 20 + trunk * .42f, deep + 28 }; break;
	case Hand::High: p = { w + 40, trunk * .72f, 14 }; o = { w * .5f + 14, trunk * .26f, deep + 38 }; break;
	case Hand::Low: p = { w + 40, trunk * .72f, -6 }; o = { w * .5f + 14, trunk * .66f, deep + 18 }; break;
	case Hand::Hip: p = { w + 62, trunk * .45f, -8 }; o = { w + 8, trunk * .76f, deep * .3f }; break;
	case Hand::Ahead: p = { w * .75f + 8, 28, deep + 14 }; o = { w * .6f, 24, deep + 72 }; break;
	case Hand::Flex: p = { w + 84, 52, 0 }; o = { w + 60, -22, 8 }; break;
	case Hand::Cross: p = { w * .8f, 60, deep + 44 }; o = { -w * .8f, 26, deep + 30 }; break;
	case Hand::Chest: p = { w + 74, 34, 10 }; o = { w * .4f, 36, deep + 16 }; break;
	case Hand::Head: p = { w + 100, 0, 6 }; o = { 106, -78, 30 }; break;
	case Hand::Top: p = { w + 104, -20, 0 }; o = { 112, -124, 6 }; break;
	case Hand::Back: p = { w + 30, 44, -deep - 6 }; o = { w + 8, trunk * .52f, -deep - 48 }; break;
	case Hand::Floor: p = { w + 26, trunk * .55f, 10 }; o = { w + 10, trunk + 24, 26 }; break;
	case Hand::Face: p = { w + 66, 26, 40 }; o = { 40, -34, 112 }; break;
	case Hand::Side: p = { w + 32, 36, 0 }; o = { w + 62, trunk * .52f, 6 }; break;
	default: p = { w + 14, 30, -4 }; o = { w + 27, 26 + trunk * .74f, 5 }; break;
	}
	return { { e * p.x, top + p.y, p.z }, { e * o.x, top + o.y, o.z } };
}

struct Ring { float r, y, x = 0, z = 0; };	// how wide (1: as the hat's own measure), how high, and moved aside

// A hat: solid parts on the head. What it covers is pressed under it first, so no hair comes through
void wear(Solid& s)
{
	const int hat = s.who.hat;
	if (hat <= 0 || hat >= HATS) return;
	const uint32_t main = SHIRT[s.who.hatColor % SHIRTS], white = 0xfff6f2ff, gold = 0xffffc637, gone = 0xff4a4658;
	const uint32_t deep = blended(main, 0x140a24, 90), pale = blended(main, 0xffffff, 120);
	const Egg shell(s.who.face, 12), dome(s.who.face, 19);
	const float L = -56, bx = dome.wide(L) + 1, bz = dome.deep(L) + 1;
	std::deque<Mesh> parts;	// (its parts stay where they are while more are added)
	auto part = [&](uint32_t color, float gloss = .25f) -> Mesh& { parts.emplace_back(); parts.back().color = color; parts.back().gloss = gloss; return parts.back(); };
	auto turned = [&](Mesh& m, std::vector<Ring> rings, float sx, float sz, int cols = 40)
	{
		// (the corners of the outline cut off twice: felt and wool have no sharp ones; a square board has)
		if (cols > 8) for (int k = 0; k < 2; k++)
		{
			std::vector<Ring> r(1, rings[0]);
			auto between = [](const Ring& a, const Ring& b, float t) { return Ring{ a.r + (b.r - a.r) * t, a.y + (b.y - a.y) * t, a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t }; };
			for (size_t i = 0; i + 1 < rings.size(); i++) { if (i) r.push_back(between(rings[i], rings[i + 1], .22f)); if (i + 2 < rings.size()) r.push_back(between(rings[i], rings[i + 1], .78f)); }
			r.push_back(rings.back());
			rings = std::move(r);
		}
		std::vector<Corner> g;
		for (const Ring& r : rings) for (int c = 0; c < cols; c++)
		{
			const float a = 2 * PI * c / cols;
			Corner q;
			q.p = { r.x + r.r * sx * std::sin(a), r.y, r.z + r.r * sz * std::cos(a) };
			g.push_back(q);
		}
		surface(m, std::move(g), (int)rings.size(), cols, true);
	};
	// a round rope along a way, t from 0 to 1
	auto rope = [&](Mesh& m, auto way, auto thick, int steps, int cols = 8)
	{
		std::vector<Corner> g;
		for (int i = 0; i <= steps; i++)
		{
			const float t = (float)i / steps;
			const V p = way(t), d = unit(way(t + .01f) - way(t - .01f));
			const V side = unit(cross(std::fabs(d.y) > .9f ? V{ 0, 0, 1 } : V{ 0, 1, 0 }, d)), up = cross(d, side);
			for (int c = 0; c < cols; c++) { const float a = 2 * PI * c / cols; Corner q; q.p = p + side * (std::cos(a) * thick(t)) + up * (std::sin(a) * thick(t)); g.push_back(q); }
		}
		surface(m, std::move(g), steps + 1, cols, true);
		m.both = true;
	};
	auto hoop = [&](Mesh& m, float y, float rx, float rz, float thick) { rope(m, [=](float t) { return V{ rx * std::sin(t * 2 * PI), y, rz * std::cos(t * 2 * PI) }; }, [=](float) { return thick; }, 40, 10); };
	// a cap over the whole crown, from its top down to the line
	auto cap = [&](Mesh& m, float more = 0, float low = -56)
	{
		std::vector<Ring> r;
		const float top = dome.top - more;
		for (int i = 0; i <= 12; i++) { const float y = top + (low - top) * (1 - std::cos(i / 12.f * PI / 2)), at = dome.top + (y - top) * (low - dome.top) / (low - top); r.push_back({ i ? dome.wide(at) / bx : 0, y }); }
		turned(m, r, bx, bz);
	};
	auto press = [&](float low)
	{
		for (size_t i = 4; i < s.head.size(); i++) for (Corner& c : s.head[i].c)	// (after the head, the ears and the nose)
		{
			if (c.p.y > low) continue;
			c.p.y = std::max(c.p.y, shell.top + 2);
			const float x = shell.wide(c.p.y), z = shell.deep(c.p.y), q = std::hypot(c.p.x / std::max(1.f, x), c.p.z / std::max(1.f, z));
			if (q > 1) { c.p.x /= q; c.p.z /= q; }
		}
	};
	// how high the hair is there
	auto high = [&](float x)
	{
		float y = s.egg.top + 8;
		for (size_t i = 4; i < s.head.size(); i++) for (const Corner& c : s.head[i].c) if (std::fabs(c.p.x - x) < 24 && std::fabs(c.p.z) < 26) y = std::min(y, c.p.y);
		return y;
	};
	const float top = high(0);
	switch (hat)
	{
	case 1:	// party
	{
		turned(part(main), { { 0, top - 96 }, { .1f, top - 94 }, { .55f, top - 40 }, { 1, top + 16 } }, 48, 48);
		Mesh& dots = part(white);
		for (int i = 0; i < 15; i++) { const float a = i * 2.4f, t = .2f + .75f * i / 15, r = 48 * t + 1; ball(dots, { r * std::sin(a), top - 96 + 112 * t, r * std::cos(a) }, { 6, 6, 6 }, 7, 10); }
		ball(part(gold), { 0, top - 98, 0 }, { 14, 14, 14 });
		hoop(part(gold), top + 15, 47, 47, 4);
		break;
	}
	case 2:	// crown
	{
		press(-84);
		const float r = dome.wide(-84) + 1, z = dome.deep(-84) + 1;
		Mesh& band = part(gold, .7f);
		band.both = true;
		turned(band, { { 1.06f, -128 }, { 1, -82 } }, r, z);
		hoop(band, -82, r, z, 5);
		Mesh& gems = part(main, .8f);
		for (int i = 0; i < 8; i++)
		{
			const float a = i * PI / 4, x = std::sin(a) * r, y = std::cos(a) * z;
			tube(band, { x * 1.05f, -124, y * 1.05f }, { x * 1.1f, -142, y * 1.1f }, { x * 1.15f, -160, y * 1.15f }, 17, 2, 4, 8);
			ball(gems, { x * 1.15f, -163, y * 1.15f }, { 7, 7, 7 }, 7, 9);
			ball(gems, { x * 1.05f, -103, y * 1.05f }, { 8, 8, 8 }, 7, 9);
		}
		turned(part(deep), { { 0, -122 }, { .8f, -120 }, { 1, -112 } }, r - 2, z - 2);	// the cushion
		break;
	}
	case 3:	// top hat
		press(L);
		turned(part(main, .5f), { { 0, -214 }, { .98f, -214 }, { 1.04f, -209 }, { 1, -160 }, { .98f, L - 8 }, { 1.05f, L - 4 }, { 1.4f, L - 9 }, { 1.45f, L - 5 }, { 1.4f, L }, { .9f, L + 3 } }, bx, bz);
		turned(part(pale), { { 1.01f, -96 }, { 1.03f, -94 }, { 1.02f, L - 6 } }, bx, bz);
		break;
	case 4:	// woolly
	{
		press(L);
		cap(part(main, .08f), 4);
		Mesh& rim = part(pale, .08f);
		hoop(rim, L, bx, bz, 13);
		ball(rim, { 0, dome.top - 18, 0 }, { 25, 24, 25 }, 13, 20);
		// knitted: ribs all round the rim, and tufts on the bobble
		for (Corner& c : rim.c)
		{
			const float a = std::atan2(c.p.x, c.p.z);
			if (c.p.y > L - 20) { const float k = 1 + .025f * std::cos(a * 20); c.p.x *= k; c.p.z *= k; }
		}
		Mesh& line = part(white, .08f);
		hoop(line, -88, dome.wide(-88) - 1, dome.deep(-88) - 1, 5);
		break;
	}
	case 5:	// wizard
	{
		press(L);
		turned(part(main, .15f), { { 0, -262, 46, -8 }, { .07f, -258, 44, -8 }, { .2f, -232, 28, -6 }, { .42f, -190, 9, -3 }, { .74f, -130, 1 }, { 1, L - 8 }, { 1.1f, L - 4 }, { 1.55f, L + 4 }, { 1.58f, L + 8 }, { 1.5f, L + 9 }, { .9f, L + 3 } }, bx, bz);
		turned(part(gold, .5f), { { .93f, -84 }, { .98f, -82 }, { 1.05f, L - 5 } }, bx, bz);
		Mesh& stars = part(gold, .6f);
		for (int i = 0; i < 10; i++) { const float a = i * 2.4f + .4f, y = -100 - i * 11.f, r = .9f - (-100 - y) * .0052f; ball(stars, { r * bx * std::sin(a) + (i > 6 ? 8 : 2), y, r * bz * std::cos(a) }, { 7, 7, 7 }, 7, 10); }
		break;
	}
	case 6: case 17:	// cowboy, straw
	{
		press(L);
		const bool straw = hat == 17;
		Mesh& m = part(straw ? 0xffeccb7cu : main, .12f);
		turned(m, { { 0, straw ? -138.f : -140.f }, { .5f, straw ? -138.f : -150.f }, { .84f, straw ? -130.f : -150.f }, { .97f, -112 }, { 1, L - 8 }, { 1.12f, L - 3 }, { 1.7f, L - 2 }, { 1.74f, L + 2 }, { 1.68f, L + 4 }, { .9f, L + 3 } }, bx, bz);
		// (the cowboy's brim curls up at both sides, and his crown has a dent)
		if (!straw) for (Corner& c : m.c) { const float r = std::hypot(c.p.x / bx, c.p.z / bz), q = c.p.x / bx; if (r > 1.05f) c.p.y -= 34 * (r - 1.05f) * q * q; }
		turned(part(straw ? main : deep), { { 1.01f, -88 }, { 1.035f, -86 }, { 1.03f, L - 6 } }, bx, bz);
		break;
	}
	case 7:	// chef
	{
		press(L);
		turned(part(white, .1f), { { .98f, -122 }, { 1.02f, -118 }, { 1, L } }, bx, bz);
		Mesh& puff = part(white, .1f);
		for (int i = 0; i < 7; i++) { const float a = i * 2 * PI / 7; ball(puff, { 66 * std::sin(a), -146, 62 * std::cos(a) }, { 46, 38, 46 }, 13, 18); }
		ball(puff, { 0, -166, 0 }, { 62, 34, 60 }, 13, 22);
		turned(part(main), { { 1.025f, L - 18 }, { 1.03f, L - 16 }, { 1.02f, L - 2 } }, bx, bz);
		break;
	}
	case 8:	// headphones
	{
		const float out = shell.wide(4) + 12;
		rope(part(gone, .4f), [&](float t) { const float a = (t - .5f) * PI; return V{ out * std::sin(a), 4 - (4 - top + 8) * std::cos(a), 0 }; }, [](float) { return 8.f; }, 24);
		for (int e = -1; e <= 1; e += 2)
		{
			ball(part(main, .5f), { e * (out + 6), 8, 0 }, { 17, 34, 32 });
			ball(part(gone), { e * (out - 6), 8, 0 }, { 14, 38, 36 });
		}
		break;
	}
	case 9: case 15: case 19:	// cat, bunny, bear
	{
		const float at = hat == 15 ? 36 : 60;
		Mesh& fur = part(main, .12f);
		for (int e = -1; e <= 1; e += 2)
		{
			const float y = high(e * at);
			if (hat == 9)
			{
				tube(fur, { e * at, y + 26, 0 }, { e * (at + 8), y - 8, 0 }, { e * (at + 15), y - 48, 0 }, 34, 3, 7, 12);
				tube(part(0xffffa6bdu, .12f), { e * (at + 1), y + 20, 14 }, { e * (at + 8), y - 8, 9 }, { e * (at + 14), y - 36, 2 }, 24, 2, 6, 10);
			}
			else if (hat == 15)
			{
				ball(parts[0], { e * (at + 6), y - 52, 0 }, { 21, 74, 13 }, 13, 14);
				ball(part(0xffffa6bdu, .12f), { e * (at + 6), y - 52, 6 }, { 12, 58, 10 }, 11, 12);
			}
			else
			{
				ball(parts[0], { e * (at + 6), y - 6, 0 }, { 33, 32, 17 }, 11, 16);
				ball(part(pale, .12f), { e * (at + 6), y - 4, 9 }, { 20, 19, 12 }, 9, 14);
			}
		}
		break;
	}
	case 10:	// flowers
	{
		const float y = -76, r = shell.wide(y) + 6, z = shell.deep(y) + 6;
		press(y + 8);
		hoop(part(0xff4fa35bu, .1f), y, r, z, 6);
		static const uint32_t COL[] = { 0, 0xfffffaffu, 0xffffd45eu, 0xffff9fc4u };
		Mesh& hearts = part(gold);
		for (int i = 0; i < 12; i++)
		{
			const float a = i * PI / 6, sx = std::sin(a), cz = std::cos(a);
			Mesh& petals = part(i % 4 ? COL[i % 4] : main, .1f);
			const V mid = { sx * (r + 5), y, cz * (z + 5) }, side = { cz, 0, -sx };
			for (int p = 0; p < 5; p++) { const float g = p * 2 * PI / 5; ball(petals, mid + side * (12 * std::sin(g)) + V{ 0, -12 * std::cos(g), 0 }, { 9.5f, 9.5f, 9.5f }, 6, 9); }
			ball(hearts, mid + V{ sx * 7, 0, cz * 7 }, { 7, 7, 7 }, 5, 8);
		}
		break;
	}
	case 11:	// a ship's captain: the brim folded up in front and behind
	{
		press(L);
		cap(part(deep, .15f), 8);
		auto rise = [](float a) { return .3f + .7f * std::pow(std::fabs(std::cos(a)), 1.4f); };
		Mesh& flap = part(main, .15f);
		std::vector<Corner> g;
		const int cols = 32;
		for (int r = 0; r < 5; r++) for (int c = 0; c < cols; c++)
		{
			const float a = 2 * PI * c / cols, t = 1 - r / 4.f, w = 1.03f + .22f * t + .3f * t * std::pow(std::fabs(std::sin(a)), 3.f);
			Corner q;
			q.p = { bx * w * std::sin(a), L + 2 - 88 * t * rise(a), bz * w * std::cos(a) };
			g.push_back(q);
		}
		surface(flap, std::move(g), 5, cols, true);
		flap.both = true;
		rope(part(gold, .5f), [&](float t) { const float a = 2 * PI * t, w = 1.25f + .3f * std::pow(std::fabs(std::sin(a)), 3.f); return V{ bx * w * std::sin(a), L + 2 - 88 * rise(a), bz * w * std::cos(a) }; }, [](float) { return 4.5f; }, 40, 7);
		ball(part(gold, .7f), { 0, L - 42, bz * 1.17f + 4 }, { 14, 14, 6 });
		tube(part(white, .1f), { bx * .7f, L - 60, bz * .5f }, { bx * 1.15f, L - 140, 0 }, { bx * 1.5f, L - 128, -bz * .4f }, 12, 3, 9, 8);	// a feather
		break;
	}
	case FOIL_CAP: case 25:	// a cap with a peak; one of them is Foil's, all of one colour with the sign on it
	{
		press(L);
		const bool foil = hat == FOIL_CAP;
		const uint32_t cloth = foil && s.who.hatColor == BLACK ? 0xff17151d : main;	// (black is really black)
		const bool dark = (cloth >> 16 & 255) * 3 + (cloth >> 8 & 255) * 6 + (cloth & 255) < 1600;
		const uint32_t seam = blended(cloth, dark ? 0xffffff : 0x140a24, dark ? 46 : 60), below = blended(cloth, 0x140a24, 70);
		// Its crown: six pieces of cloth, in front standing up a little higher than the head, as if there were card in it.
		// Where it is, a round it from the front and t from the button down to the edge; more: so far outside it
		auto crown = [&](float a, float t, float more)
		{
			const float y = dome.top - 5 + (L - dome.top + 5) * (1 - std::cos(t * PI / 2)), stand = smooth(-.2f, .9f, std::cos(a)) * std::sin(std::min(1.f, t * 1.35f) * PI) ;
			const float in = dome.top + (y - dome.top + 5) * (L - dome.top) / (L - dome.top + 5), w = t > 0 ? dome.wide(in) : 0, d = t > 0 ? dome.deep(in) : 0;
			const V out = unit({ std::sin(a) * std::sin(t * PI / 2), -std::cos(t * PI / 2), std::cos(a) * std::sin(t * PI / 2) });
			return V{ w * std::sin(a), y - stand * 6, d * std::cos(a) + stand * 7 } + out * more;
		};
		auto sewn = [&](Mesh& m, float a0, float a1, float t0, float t1, float more, int rows, int cols, const Sheet* sheet)	// a piece of cloth on it
		{
			std::vector<Corner> g;
			for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
			{
				const float u = (float)c / (cols - 1), v = (float)r / (rows - 1);
				Corner q;
				q.p = crown(a0 + (a1 - a0) * u, t0 + (t1 - t0) * v, more);
				if (sheet) { q.u = ((u - .5f) * 106 - sheet->x0) * sheet->fine; q.v = ((v - .5f) * 52 - sheet->y0) * sheet->fine; }
				g.push_back(q);
			}
			surface(m, std::move(g), rows, cols, false);
		};
		{
			std::vector<Corner> g;
			const int rows = 15, cols = 48;
			for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) { Corner q; q.p = crown(2 * PI * c / cols, r / (rows - 1.f), 0); g.push_back(q); }
			surface(part(cloth, .1f), std::move(g), rows, cols, true);
		}
		if (foil)
		{
			s.sign = drawn(3, [&](Brush& b) { foilSign(b, cloth, dark); });
			Mesh& word = part(0, 0);
			word.skin = Skin::Cut; word.sheet = &s.sign;
			sewn(word, -.47f, .47f, .5f, .9f, 2, 11, 17, &s.sign);
		}
		// the seams, the sewn edges of its little air holes, the button, and the edge
		Mesh &lines = part(seam, .1f), &edge = part(below, .1f);
		for (int i = 0; i < 6; i++)
		{
			const float a = i * PI / 3, h = a + PI / 6;
			rope(lines, [&](float t) { return crown(a, .04f + t * ((i || !foil) ? .95f : .36f), .6f); }, [](float) { return 1.3f; }, 14, 5);
			const V mid = crown(h, .42f, .4f), on = unit(crown(h, .42f, 2) - crown(h, .42f, 0)), side = unit(cross({ 0, 1, 0 }, on)), up = cross(on, side);
			rope(lines, [&](float t) { return mid + side * (3.6f * std::cos(2 * PI * t)) + up * (3.6f * std::sin(2 * PI * t)); }, [](float) { return 1.4f; }, 10, 5);
		}
		ball(part(cloth, .2f), { 0, dome.top - 6, 0 }, { 8, 5, 8 }, 9, 16);
		rope(edge, [&](float t) { return crown(2 * PI * t, 1, -.4f); }, [](float) { return 2.2f; }, 44, 7);
		// behind, an opening with a strap below it
		sewn(part(HAIR_COLOR[s.who.hairColor], .1f), PI - .34f, PI + .34f, .68f, .9f, .7f, 6, 11, nullptr);
		rope(edge, [&](float t) { return crown(PI + .37f * std::cos(PI * t), .93f - .28f * std::sin(PI * t), .8f); }, [](float) { return 2.2f; }, 18, 6);
		ball(part(gold, .7f), crown(PI, .95f, 2), { 7, 5, 3 }, 7, 12);
		{
			// the peak: out from the edge in front, bent down to both sides, with a top, a rounded rim and a side below
			auto peak = [&](float u, float t)	// u from -1 to 1 across it, t from the cap out to its rim
			{
				const float a = u * 1.12f, full = std::pow(std::max(0.f, 1 - std::pow(std::fabs(u), 2.4f)), .5f), out = t * 76 * full;
				const V from = crown(a, 1, -3);
				return V{ from.x * (1 - .1f * t * u * u), from.y - 1 + out * .2f + from.x * from.x * .0026f * t * full, from.z + out };
			};
			const int cols = 33;
			static const float T[][2] = { { 0, 0 }, { .3f, 0 }, { .65f, 0 }, { .93f, 0 }, { .985f, .7f }, { 1, 2.4f }, { .985f, 4.2f }, { .93f, 5 }, { .5f, 5 }, { 0, 5 } };
			for (int half = 0; half < 2; half++)
			{
				std::vector<Corner> g;
				const int from = half ? 6 : 0, to = half ? 9 : 6;
				for (int r = from; r <= to; r++) for (int c = 0; c < cols; c++) { Corner q; q.p = peak(c / (cols - 1.f) * 2 - 1, T[r][0]) + V{ 0, T[r][1], 0 }; g.push_back(q); }
				surface(part(half ? below : cloth, .15f), std::move(g), to - from + 1, cols, false);
				parts.back().both = true;
			}
			for (float t : { .55f, .74f, .9f }) rope(part(seam, .1f), [&](float q) { return peak((q * 2 - 1) * .93f, t) - V{ 0, .3f, 0 }; }, [](float) { return .8f; }, 24, 4);
		}
		break;
	}
	case 12:	// propeller
	{
		press(L);
		cap(part(main), 2);
		turned(part(gold), { { 1.02f, L - 9 }, { 1.03f, L - 7 }, { 1.02f, L + 1 } }, bx, bz);
		{
			Mesh& peak = part(gold);
			ball(peak, { 0, L + 1, bz * .8f }, { bx * .84f, 8, bz * .84f }, 9, 24);
			for (Corner& c : peak.c) c.p.y += std::max(0.f, c.p.z - bz) * .3f;
		}
		tube(part(gone, .4f), { 0, dome.top, 0 }, { 0, dome.top - 12, 0 }, { 0, dome.top - 24, 0 }, 5, 5, 3, 8);
		ball(part(0xffef4a5au, .5f), { 34, dome.top - 26, 6 }, { 36, 4, 12 }, 7, 14);
		ball(part(0xff36a7f0u, .5f), { -34, dome.top - 26, -6 }, { 36, 4, 12 }, 7, 14);
		ball(part(gold), { 0, dome.top - 28, 0 }, { 8, 7, 8 }, 7, 10);
		break;
	}
	case 13:	// winter: it hangs over to one side
	{
		press(L);
		turned(part(main, .1f), { { 0, -176, 104, 4 }, { .13f, -180, 96, 4 }, { .3f, -192, 70, 2 }, { .5f, -180, 40 }, { .72f, -146, 16 }, { .9f, -108, 4 }, { 1, L } }, bx, bz);
		Mesh& fur = part(white, .05f);
		hoop(fur, L, bx, bz, 15);
		ball(fur, { 112, -166, 4 }, { 21, 21, 21 });
		break;
	}
	case 14:	// space: a round shell, open in front of the face
	{
		for (size_t i = 4; i < s.head.size(); i++) for (Corner& c : s.head[i].c)
		{
			const V d = c.p - V{ 0, -4, 0 };
			const float r = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
			if (c.p.y < 100 && r > 134) c.p = V{ 0, -4, 0 } + d * (134 / r);
		}
		Mesh& m = part(white, .6f);
		const int rows = 14, cols = 30;
		const float open = .88f, R = 144;
		std::vector<Corner> g;
		for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
		{
			const float a = PI - (PI - open) * r / (rows - 1), b = -2 * PI * c / cols;
			Corner q;
			q.p = { R * std::sin(a) * std::sin(b), -4 + R * std::sin(a) * std::cos(b), R * std::cos(a) };
			g.push_back(q);
		}
		surface(m, std::move(g), rows, cols, true);
		m.both = true;
		const float rim = R * std::sin(open), z = R * std::cos(open);
		rope(part(main, .5f), [&](float t) { return V{ rim * std::sin(2 * PI * t), -4 + rim * std::cos(2 * PI * t), z }; }, [](float) { return 9.f; }, 32);
		for (int e = -1; e <= 1; e += 2) ball(part(main, .5f), { e * (R + 2), 0, 0 }, { 13, 28, 28 });
		tube(part(gone, .4f), { 86, -112, -20 }, { 94, -140, -20 }, { 102, -168, -20 }, 4, 3, 4, 7);
		ball(part(0xffef4a5au, .7f), { 102, -172, -20 }, { 9, 9, 9 }, 7, 10);
		break;
	}
	case 16:	// halo
		rope(part(0xffffe27au, .9f), [&](float t) { const float a = 2 * PI * t; return V{ 62 * std::sin(a), top - 34 - 9 * std::cos(a), 56 * std::cos(a) }; }, [](float) { return 8.f; }, 30);
		break;
	case 18:	// bowler
		press(L);
		cap(part(main, .3f), 16, L - 4);
		turned(part(main, .3f), { { .97f, L - 7 }, { 1.1f, L - 3 }, { 1.28f, L - 10 }, { 1.33f, L - 9 }, { 1.27f, L + 1 }, { .9f, L + 3 } }, bx, bz);
		turned(part(pale), { { .985f, L - 26 }, { 1.03f, L - 24 }, { 1.04f, L - 6 } }, bx, bz);
		break;
	case 20:	// antlers
	{
		Mesh& horn = part(0xff9a6b43u, .15f);
		for (int e = -1; e <= 1; e += 2)
		{
			const float x = e * 44.f, y = high(x);
			tube(horn, { x, y + 14, 0 }, { x + e * 14, y - 40, 0 }, { x + e * 50, y - 84, 0 }, 9, 5, 8, 9);
			tube(horn, { x + e * 10, y - 26, 0 }, { x + e * 34, y - 32, 4 }, { x + e * 48, y - 46, 8 }, 6.5f, 4, 6, 8);
			tube(horn, { x + e * 22, y - 54, 0 }, { x + e * 16, y - 76, 0 }, { x + e * 14, y - 94, 0 }, 6.5f, 4, 6, 8);
			for (const V& p : { V{ x + e * 50, y - 84, 0 }, V{ x + e * 48, y - 46, 8 }, V{ x + e * 14, y - 94, 0 } }) ball(horn, p, { 5, 5, 5 }, 5, 8);
		}
		ball(part(0xffef4a5au, .6f), { 0, top + 2, 30 }, { 13, 11, 13 });
		break;
	}
	case 21:	// bow
	{
		Mesh& m = part(main, .3f);
		for (int e = -1; e <= 1; e += 2) tube(m, { e * 6.f, top - 12, 14 }, { e * 40.f, top - 32, 14 }, { e * 72.f, top - 20, 12 }, 10, 34, 9, 14), ball(m, { e * 74.f, top - 20, 12 }, { 14, 34, 32 });
		ball(part(deep, .3f), { 0, top - 14, 16 }, { 17, 19, 17 });
		break;
	}
	case 22:	// horns
	{
		press(L);
		cap(part(0xffb9c0d2u, .7f), 6);
		Mesh& band = part(main, .4f);
		hoop(band, L - 2, bx, bz, 9);
		rope(band, [&](float t) { const float a = (t - .5f) * PI, y = L - (L - dome.top + 5) * std::cos(a); return V{ 0, y, bz * std::sin(a) }; }, [](float) { return 7.f; }, 20);
		for (int e = -1; e <= 1; e += 2) tube(part(0xfffff1d6u, .4f), { e * (bx - 8), L - 26, 0 }, { e * (bx + 62), L - 24, 0 }, { e * (bx + 52), L - 104, 0 }, 19, 2, 11, 12);
		break;
	}
	case 23:	// graduation
	{
		press(L);
		cap(part(main, .15f), 0);
		turned(part(main, .25f), { { 0, -140 }, { .98f, -140 }, { 1, -136 }, { .98f, -132 }, { 0, -132 } }, 142, 142, 4);
		const size_t board = parts.size() - 1;
		Mesh& gilt = part(gold, .4f);
		ball(gilt, { 0, -143, 0 }, { 9, 5, 9 }, 5, 10);
		rope(gilt, [](float t) { return t < .55f ? V{ 74 * t / .55f, -145, 62 * t / .55f } : V{ 74, -145 + 62 * (t - .55f) / .45f, 62 + 5 * (t - .55f) }; }, [](float t) { return t > .8f ? 8.f : 3.f; }, 20, 7);
		for (size_t i = board; i < parts.size(); i++) for (Corner& c : parts[i].c) { c.p.y += c.p.z * .2f + 6; c.n = unit(c.n + V{ 0, 0, .2f }); }	// (tipped to the front, so one sees it from above)
		break;
	}
	}
	for (Mesh& m : parts) s.head.push_back(std::move(m));
}

}

float hatTall(int hat)
{
	static const float T[HATS] = { 0, 90, 30, 80, 25, 135, 20, 75, 5, 35, 0, 40, 30, 60, 50, 125, 45, 15, 15, 20, 90, 50, 45, 15, 20, 20 };
	return hat > 0 && hat < HATS ? T[hat] : 0;
}

std::shared_ptr<Solid> makeSolid(const Buddy& who, float fine)
{
	auto s = std::make_shared<Solid>();
	s->who = who;
	limit(s->who);
	s->fine = fine;
	build(*s);
	wear(*s);
	return s;
}

bool feel(Solid& s, Mood mood, bool make)
{
	Sheet& face = s.moods[(int)mood];
	if (!make || mood == Mood::Own || !face.empty()) return false;
	face = draw(s.who, Layer::Features, mood, s.fine);
	return true;
}

void render(const Solid& s, const Move& m, float k, Shot& out, bool headOnly)
{
	const Buddy& w = s.who;
	const float legs = 40 + w.height * .34f, trunk = 78 + w.height * .42f, wide = 34 + w.width * .38f, top = -legs - trunk, deep = wide * .66f;
	const float belly = -legs - trunk * .5f, sink = m.squat * 30 + m.split * legs * .55f;
	float air = headOnly ? 0 : std::max(0.f, m.hop);
	if (m.flip || m.roll)
	{
		// (upside down the head reaches further below the middle than the feet did: nobody goes through the floor)
		const float c = std::cos(m.flip * 2 * PI) * std::cos(m.roll * 2 * PI), reach = std::max(-belly * c, (96 + hatTall(w.hat) - top + belly) * -c + 120);
		air += std::max(0.f, reach + belly);
	}
	// room for a jump head over heels; for a head alone, round its middle
	const bool far = m.roll || std::fabs(m.sway) > .2f || m.holds;
	const float left = far ? -380 : -260, up = headOnly ? -280 : -600 - air, all = headOnly ? 520 : 720 + air;
	Scene scene((int)(-2 * left * k) + 1, (int)(all * k) + 1, k, -left * k, -up * k);
	std::deque<Mesh> on;	// (what they wear and their arms and legs, there until it is painted)

	Place body;
	body.turn = tilt(m.sway + m.roll * 2 * PI) * about(m.yaw) * over(-m.flip * 2 * PI);	// (over their own side, whichever way they look)
	body.middle = { 0, belly, 0 };
	body.to = tilt(m.sway)({ 0, belly + sink, 0 }) - V{ 0, air, 0 };
	Place head = body;
	const float neck = top + 6;
	const Turn own = tilt(m.lean * .009f) * over(m.nod) * about(m.look);
	if (headOnly) { head.turn = about(m.yaw) * own; head.middle = {}; head.to = { 0, 0, 0 }; }
	else
	{
		// (it tilts on its neck; the neck goes where the body goes)
		const V at = { m.lean * .45f, neck + m.bob, 0 };
		head.turn = body.turn * own;
		head.middle = { 0, 98, 0 };
		head.to = body.turn(at - body.middle) + body.to;
	}

	if (!headOnly)
	{
		// trousers and shoes that go with the shirt
		static const uint32_t TROUSERS[SHIRTS] = { 0xff40548c, 0xff4a5a86, 0xff3f63ae, 0xff6b5442, 0xffc4a474, 0xffd6c49c, 0xff43517c, 0xff7284c0, 0xff474266, 0xff93a05e, 0xff4470b8, 0xff767c92 };
		static const uint32_t SHOES[SHIRTS] = { 0xfff1edfa, 0xff7a5238, 0xffef4a5a, 0xfff1edfa, 0xff80583a, 0xffef5a3c, 0xfff1edfa, 0xffff7fb0, 0xffffc637, 0xff5c4636, 0xffef4a5a, 0xfff1edfa };
		enum { TShirt, Stripes, Hoodie, Shirt, Star, Dungarees, Dress, Jacket };
		const int fit = w.outfit;
		const uint32_t shirt = SHIRT[w.shirt], skin = SKIN[w.skin], pants = TROUSERS[w.shirt];
		const uint32_t other = w.shirt == 10 ? 0xff5b8def : w.shirt == 2 ? 0xffff7a45 : 0xfffbf8ff;	// (what is seen well on the shirt)
		const uint32_t deeper = blended(shirt, 0x140a24, 62);
		auto part = [&](uint32_t color, float gloss = .12f) -> Mesh& { on.emplace_back(); on.back().color = color; on.back().gloss = gloss; return on.back(); };
		const float low = -legs;
		const float ROW[][2] = { { top - 4, 0 }, { top - 2, .3f }, { top + 6, .56f }, { top + 18, .75f }, { top + trunk * .36f, .92f }, { top + trunk * .62f, 1.03f }, { top + trunk * .85f, 1.09f }, { low - 1, 1.1f }, { low + 5, 1.04f }, { low + 8, .88f }, { low + 8, 0 } };
		const int rows = (int)(sizeof ROW / sizeof *ROW);
		auto girth = [&](float y) { for (int r = 1; r < rows - 1; r++) if (y <= ROW[r][0]) return ROW[r - 1][1] + (ROW[r][1] - ROW[r - 1][1]) * clamp((y - ROW[r - 1][0]) / (ROW[r][0] - ROW[r - 1][0]), 0, 1); return ROW[7][1]; };
		auto dim = [&](float y) { return .42f * (1 - smooth(top + 6, top + 44, y)); };	// (the head's shadow)
		auto around = [&](Mesh& m, const std::vector<Point>& r, float more)	// (x: how wide, y: where)
		{
			const int cols = 34;
			std::vector<Corner> g;
			for (const Point& p : r) for (int c = 0; c < cols; c++)
			{
				const float a = 2 * PI * c / cols, o = p.x > 0 ? more : 0;
				Corner q;
				q.p = { (wide * p.x + o) * std::sin(a), p.y, (deep * p.x + o) * std::cos(a) };
				q.dim = dim(p.y);
				g.push_back(q);
			}
			surface(m, std::move(g), (int)r.size(), cols, true);
		};
		auto belt = [&](Mesh& m, float y0, float y1, float more) { std::vector<Point> r; for (int i = 0; i < 5; i++) { const float y = y0 + (y1 - y0) * i / 4; r.push_back({ girth(y), y }); } around(m, r, more); };
		auto front = [&](float x, float y, float more) { const float r = girth(y), n = x / (wide * r); return V{ x, y, (deep * r) * std::sqrt(std::max(0.f, 1 - n * n)) + more }; };
		// a piece of cloth sewn on in front
		auto patch = [&](Mesh& m, float x0, float x1, float y0, float y1, float more)
		{
			std::vector<Corner> g;
			for (int r = 0; r < 6; r++) for (int c = 0; c < 7; c++) { Corner q; q.p = front(x0 + (x1 - x0) * c / 6, y0 + (y1 - y0) * r / 5, more); q.dim = dim(q.p.y); g.push_back(q); }
			surface(m, std::move(g), 6, 7, false);
		};
		auto shape = [&](Mesh& m, float x, float y, const std::vector<Point>& p, float more)	// (its points clockwise round x, y)
		{
			const int first = (int)m.c.size();
			auto add = [&](float X, float Y) { Corner q; q.p = front(X, Y, more); q.n = unit({ X / wide, 0, .9f }); q.dim = dim(Y); m.c.push_back(q); };
			add(x, y);
			for (const Point& q : p) add(x + q.x, y + q.y);
			for (int i = 0; i < (int)p.size(); i++) for (int q : { first, first + 1 + i, first + 1 + (i + 1) % (int)p.size() }) m.t.push_back(q);
		};
		{
			std::vector<Point> r;
			for (int i = 0; i < rows; i++) r.push_back({ ROW[i][1], ROW[i][0] });
			if (fit == Dress)	// a skirt that swings out
			{
				r.resize(5);
				r.push_back({ .93f, top + trunk * .5f });
				r.push_back({ 1.16f, top + trunk * .72f }); r.push_back({ 1.42f, low - 2 }); r.push_back({ 1.55f, low + legs * .3f }); r.push_back({ 1.5f, low + legs * .3f + 4 }); r.push_back({ 1.2f, low + 4 }); r.push_back({ 0, low });
			}
			// (its outline rounded; the belts and pockets lie a little outside it)
			std::vector<Point> soft(1, r[0]);
			for (size_t i = 0; i + 1 < r.size(); i++) for (float t : { .2f, .8f }) if ((i || t > .5f) && (i + 2 < r.size() || t < .5f)) soft.push_back({ r[i].x + (r[i + 1].x - r[i].x) * t, r[i].y + (r[i + 1].y - r[i].y) * t });
			soft.push_back(r.back());
			around(part(shirt), soft, 0);
		}
		switch (fit)
		{
		case Stripes: { Mesh& m = part(other); for (float y : { .3f, .55f, .8f }) belt(m, top + trunk * y, top + trunk * (y + .11f), 1.2f); break; }
		case Hoodie:
			tube(part(deeper), { -wide * .56f, top + 16, deep * .3f }, { 0, top + 34, -deep * 2.2f }, { wide * .56f, top + 16, deep * .3f }, 13, 13, 12, 10);	// the hood, down
			patch(part(deeper), -wide * .5f, wide * .5f, top + trunk * .6f, top + trunk * .88f, 1.8f);
			for (int e = -1; e <= 1; e += 2) tube(part(other), front(e * 8, top + 14, 1), front(e * 9, top + 28, 5), front(e * 9, top + trunk * .44f, 3), 2.4f, 2.8f, 4, 6);
			belt(part(deeper), low - 5, low + 4, 1.4f);
			break;
		case Shirt:
		{
			patch(part(blended(shirt, 0xffffff, 46)), -5, 5, top + 10, low + 3, 1.2f);
			Mesh& knobs = part(other, .5f);
			for (float y : { .3f, .5f, .7f, .9f }) ball(knobs, front(0, top + trunk * y, 2), { 3.4f, 3.4f, 2.4f }, 5, 8);
			Mesh& collar = part(other);
			for (int e = -1; e <= 1; e += 2) { std::vector<Point> p = { { -e * 13.f, -9 }, { e * 12.f, -10 }, { e * 5.f, 13 } }; if (e < 0) std::reverse(p.begin(), p.end()); shape(collar, e * 14.f, top + 22, p, 4); }
			break;
		}
		case Star:
		{
			std::vector<Point> p;
			const float R = std::min(wide * .5f, trunk * .27f);
			for (int i = 0; i < 10; i++) { const float a = i * PI / 5, r = i & 1 ? R * .48f : R; p.push_back({ r * std::sin(a), -r * std::cos(a) }); }
			shape(part(w.shirt == 2 ? 0xfffbf8ffu : 0xffffd23cu, .3f), 0, top + trunk * .56f, p, 3);
			break;
		}
		case Dungarees:
		{
			Mesh& m = part(pants);
			belt(m, top + trunk * .62f, low + 4, 1.6f);
			patch(m, -wide * .46f, wide * .46f, top + trunk * .32f, top + trunk * .66f, 2.2f);
			patch(part(blended(pants, 0x140a24, 50)), -wide * .22f, wide * .22f, top + trunk * .42f, top + trunk * .56f, 3.2f);
			for (int e = -1; e <= 1; e += 2)
			{
				tube(m, front(e * wide * .4f, top + trunk * .36f, 1), V{ e * wide * .46f, top - 6, deep * .6f }, V{ e * wide * .4f, top + 26, -deep * .72f }, 5, 5, 9, 7);
				ball(part(0xffffc637, .6f), front(e * wide * .37f, top + trunk * .38f, 5), { 5, 5, 3.4f }, 7, 10);
			}
			break;
		}
		case Dress: belt(part(other), top + trunk * .44f, top + trunk * .52f, 1.8f); break;
		case Jacket:
			patch(part(other), -wide * .27f, wide * .27f, top + 8, low + 4, 1.4f);
			for (int e = -1; e <= 1; e += 2) tube(part(deeper), front(e * wide * .27f, top + 12, 1), front(e * wide * .29f, top + trunk * .5f, 1.5f), front(e * wide * .28f, low + 2, 1), 3.4f, 3.4f, 8, 7);
			belt(part(deeper), low - 5, low + 4, .8f);
			break;
		default: break;
		}
		// a collar round the neck, and a hem below
		if (fit == TShirt || fit == Stripes || fit == Star || fit == Dungarees || fit == Dress) belt(part(fit == Stripes || fit == Dress ? other : deeper), top + 2, top + 10, 2.4f);
		if (fit == TShirt || fit == Star) belt(part(deeper), low - 1, low + 4, .9f);
		const bool shorts = fit == TShirt || fit == Star || fit == Dungarees || fit == Dress;	// (sleeves)
		Mesh &sleeves = part(shirt), &hands = part(skin, .16f), &trousers = part(fit == Dress ? skin : pants), &shoes = part(SHOES[w.shirt], .3f), &soles = part(w.shirt == 0 || w.shirt == 3 || w.shirt == 6 || w.shirt == 11 ? 0xffb9b3cc : 0xfff6f2ff), &cuffs = part(fit == Stripes ? other : deeper), &cuffs2 = part(blended(pants, 0xffffff, 40));
		for (int e = -1; e <= 1; e += 2)
		{
			const Arm a = arm(e < 0 ? m.was.left : m.was.right, e, wide, top, trunk, deep), b = arm(e < 0 ? m.pose.left : m.pose.right, e, wide, top, trunk, deep);
			const float t = clamp(m.go, 0, 1);
			const V shoulder = { e * wide * .56f, top + 25, 0 }, pull = a.pull + (b.pull - a.pull) * t, hand = a.hand + (b.hand - a.hand) * t, way = unit(hand - pull);
			// a part of the arm's bend is a bend of its own
			auto some = [&](Mesh& m, float from, float to, float r0, float r1, int steps)
			{
				auto on = [&](float q) { const float u = 1 - q; return shoulder * (u * u) + pull * (2 * u * q) + hand * (q * q); };
				const V p = on(from), q = on(to);
				tube(m, p, p + ((pull - shoulder) * (1 - from) + (hand - pull) * from) * (to - from), q, r0, r1, steps, 15);
			};
			if (shorts) { some(sleeves, 0, .46f, 12, 14, 6); some(cuffs, .43f, .47f, 14.7f, 14.7f, 1); some(hands, .4f, 1, 9.2f, 8.4f, 7); }
			else { some(sleeves, 0, 1, 11.5f, 10.8f, 10); some(cuffs, .9f, .99f, 12, 12, 2); }
			// a hand: the palm, four soft fingers side by side, and the thumb to the front
			{
				V up = { -e * .55f, -.35f, .8f };
				up = unit(up - way * (up.x * way.x + up.y * way.y + up.z * way.z));
				tube(hands, hand + way * 1, hand + way * 6, hand + way * 10, 10.4f, 11.8f, 4, 14);
				if (k > .7f) for (int f = 0; f < 4; f++)	// (only where they are big enough to see)
				{
					const float q = f - 1.5f, long_ = f == 0 || f == 3 ? 11.f : 14.f;
					const V from = hand + way * 11 - up * (q * 5.6f), across = cross(way, up);
					tube(hands, from, from + way * long_ * .6f, from + way * long_ - across * (e * 3.f), 4.5f, 4, 3, 9);
				}
				else tube(hands, hand + way * 8, hand + way * 12, hand + way * 16, 12, 11, 3, 11);
				tube(hands, hand + way * 3 + up * 6, hand + way * 6 + up * 14, hand + way * 13 + up * 17.5f, 5.4f, 4.8f, 5, 9);
			}
			if (e > 0 && m.holds & Move::Sword)
			{
				// (all of wood, and round at the end)
				const V to = unit({ .1f, -std::cos(m.blade), std::sin(m.blade) }), grip = hand + way * 11, across = unit(cross(to, V{ 1, 0, 0 }));
				Mesh &wood = part(0xffe0ac6b, .25f), &hilt = part(shirt, .3f), &dark = part(0xff8a5a34, .2f);
				tube(dark, grip - to * 20, grip, grip + to * 16, 6.5f, 6.5f, 3, 10);
				ball(hilt, grip - to * 24, { 10, 10, 10 }, 7, 10);
				tube(hilt, grip + to * 18 - across * 30, grip + to * 18, grip + to * 18 + across * 30, 7.5f, 7.5f, 6, 10);
				for (float s : { -1.f, 1.f }) { const V side = across * (s * 6.5f); tube(wood, grip + to * 20 + side, grip + to * 90 + side, grip + to * 150 + side * .7f, 8.5f, 7.f, 6, 10); ball(wood, grip + to * 151 + side * .7f, { 7.5f, 7.5f, 7.5f }, 6, 10); }
				tube(dark, grip + to * 34 + V{ 9, 0, 0 }, grip + to * 84 + V{ 9, 0, 0 }, grip + to * 134 + V{ 8, 0, 0 }, 1.6f, 1.2f, 4, 6);	// (the grain)
			}
			if (e < 0 && m.holds & Move::Shield)
			{
				const V at = hand + V{ 0, 0, 20 };
				ball(part(0xff8a5a34, .2f), at, { 55, 62, 8 }, 9, 24);
				ball(part(shirt, .35f), at + V{ 0, 0, 4 }, { 47, 54, 9 }, 9, 24);
				ball(part(0xfffbf8ff, .3f), at + V{ 0, 0, 7 }, { 33, 38, 8.5f }, 8, 20);
				ball(part(shirt, .35f), at + V{ 0, 0, 9.5f }, { 25, 29, 8.5f }, 8, 18);
				ball(part(0xffffc637, .6f), at + V{ 0, 0, 14 }, { 12, 12, 9 }, 7, 14);
			}
			// a step: one foot forward and up, the other back
			const float go = m.stride * e, lift = std::max(0.f, go) * 16;
			// (squatting the body comes down and the feet stay; a kick is one leg out to its side, a split both)
			const float out = std::max(0.f, m.kick * e);
			const V hip = { e * wide * .46f, -legs - 10, 0 }, foot = { e * (wide * .5f + out * 50 + m.split * 66 + m.squat * 8), -wide * .3f - lift - sink - out * 38, go * 24 };
			const float thick = fit == Dress ? .24f : .33f;
			tube(trousers, hip, (hip + foot) * .5f + V{ e * m.squat * 16, 0, std::max(0.f, go) * 14 + m.squat * 16 }, foot, wide * thick, wide * thick * .95f, 7, 18);
			if (fit != Dress) tube(cuffs2, foot - V{ 0, 9, 0 }, foot - V{ 0, 7, 0 }, foot - V{ 0, 5, 0 }, wide * thick * 1.02f, wide * thick * 1.02f, 2, 18);
			const V at = foot + V{ 0, wide * .3f - 12, wide * .13f };
			// a shoe: higher at the ankle than at the toes, a thick sole all round, and laces
			const float sw = wide * .37f, sl = wide * .5f, floor = at.y + 9;
			{
				const int rows = 9, cols = 22;
				std::vector<Corner> g;
				for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++)
				{
					const float a = PI * .5f * j / (rows - 1), b = 2 * PI * i / cols, z = std::sin(a) * std::cos(b), front = .5f + .5f * z;
					Corner q;
					q.p = { at.x + sw * std::sin(a) * std::sin(b) * (1 + .1f * front), floor - (24 - 10 * front * front) * std::cos(a), at.z + sl * z };
					g.push_back(q);
				}
				surface(shoes, std::move(g), rows, cols, true);
			}
			{
				std::vector<Corner> g;
				static const float R[][2] = { { .9f, -3 }, { 1.05f, -2 }, { 1.09f, 1 }, { 1.07f, 4 }, { 0, 5 } };
				for (const float* r : R) for (int i = 0; i < 24; i++)
				{
					const float b = 2 * PI * i / 24;
					Corner q;
					q.p = { at.x + sw * r[0] * std::sin(b) * (1.04f + .06f * std::cos(b)), floor + r[1], at.z + sl * r[0] * std::cos(b) };
					g.push_back(q);
				}
				surface(soles, std::move(g), 5, 24, true);
			}
			if (k > .7f) for (int l = 0; l < 3; l++)
			{
				const float z = at.z + sl * (.38f - l * .24f), y = floor - 16.5f - l * 2.6f;
				tube(soles, { at.x - sw * .42f, y + 4, z }, { at.x, y - 4, z + 1 }, { at.x + sw * .42f, y + 4, z }, 1.7f, 1.7f, 6, 6);
			}
			if (fit == Dress) tube(soles, foot - V{ 0, 14, 0 }, foot - V{ 0, 11, 0 }, foot - V{ 0, 8, 0 }, wide * .27f, wide * .27f, 2, 14);	// socks
		}
		for (const Mesh& p : on) if (!p.t.empty()) scene.add(p, body);
	}
	const Sheet* felt = &s.moods[(int)m.mood];
	if (felt->empty()) felt = m.blink && !s.moods[(int)Mood::Blink].empty() ? &s.moods[(int)Mood::Blink] : nullptr;
	for (const Mesh& h : s.head) scene.add(h, head, h.sheet == &s.face ? felt : nullptr);
	{
		const V at = head.turn(V{} - head.middle) + head.to;
		out.hx = at.x * k; out.hy = at.y * k;
	}
	for (const Mesh& h : s.last) scene.add(h, head);

	scene.paint(out);
}

}
