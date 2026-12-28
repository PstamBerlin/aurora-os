// See solid.h. Lengths are the drawings' units; x to the right, y down, z towards us.
#include "solid.h"
#include <algorithm>
#include <cmath>
#include "balloon.h"

namespace buddies {
namespace {

const float PI = 3.14159265f;

struct V { float x = 0, y = 0, z = 0; };
V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
V operator*(V a, float t) { return { a.x * t, a.y * t, a.z * t }; }
V cross(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
V unit(V a) { const float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); return l > 1e-6f ? a * (1 / l) : V{ 0, 0, 1 }; }
float clamp(float v, float a, float b) { return std::max(a, std::min(b, v)); }
float smooth(float a, float b, float v) { v = clamp((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }

// a drawing: x0,y0 is its top left in units, fine its pixels for one unit; its colours multiplied by how solid they are
struct Sheet
{
	int w = 0, h = 0;
	float x0 = 0, y0 = 0, fine = 1;
	std::vector<uint32_t> px;
	bool empty() const { return px.empty(); }
	uint32_t near(float u, float v) const
	{
		const int x = (int)u, y = (int)v;
		return u < 0 || v < 0 || x >= w || y >= h ? 0 : px[(size_t)y * w + x];
	}
	uint32_t at(float u, float v) const	// between four pixels
	{
		const int fx = (int)(u * 256 - 128 + 65536) - 65536, fy = (int)(v * 256 - 128 + 65536) - 65536, x = fx >> 8, y = fy >> 8;
		if (x < 0 || y < 0 || x + 1 >= w || y + 1 >= h) return 0;
		const uint32_t* p = &px[(size_t)y * w + x];
		const uint32_t a = p[0], b = p[1], c = p[w], d = p[w + 1];
		if (a == b && b == c && c == d) return a;
		const uint32_t s = (uint32_t)(fx & 255), t = (uint32_t)(fy & 255);
		auto two = [](uint32_t p, uint32_t q, uint32_t t) {
			return ((((p & 0xff00ff) * (256 - t) + (q & 0xff00ff) * t) >> 8) & 0xff00ff) | (((p >> 8 & 0xff00ff) * (256 - t) + (q >> 8 & 0xff00ff) * t) & 0xff00ff00u);
		};
		return two(two(a, b, s), two(c, d, s), t);
	}
	float solid(float x, float y) const { return (float)(near((x - x0) * fine, (y - y0) * fine) >> 24) / 255; }
};

// a point of the skin: where, which way it looks, where on its drawing, and a shadow that always lies there
struct Corner { V p, n; float u = 0, v = 0, dim = 0; };
enum class Skin { Plain, Over, Cut, Glass };	// one colour; a drawing on it; only where the drawing is; see-through
struct Mesh
{
	std::vector<Corner> c;
	std::vector<int> t;
	Skin skin = Skin::Plain;
	uint32_t color = 0;
	const Sheet* sheet = nullptr;
	float gloss = .2f;
	bool both = false;	// seen from inside too
};

// rows x cols points that make a surface. turn: the last column meets the first
void surface(Mesh& m, std::vector<Corner> g, int rows, int cols, bool ring)
{
	auto at = [&](int r, int c) -> Corner& { return g[(size_t)r * cols + (ring ? (c + cols) % cols : std::max(0, std::min(cols - 1, c)))]; };
	std::vector<V> n(g.size());
	for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
	{
		V across = at(r, c + 1).p - at(r, c - 1).p;
		const V down = at(std::min(rows - 1, r + 1), c).p - at(std::max(0, r - 1), c).p;
		// (at a pole the ring is a point: the next one's direction)
		if (across.x * across.x + across.y * across.y + across.z * across.z < .01f) { const int q = r ? r - 1 : 1; across = at(q, c + 1).p - at(q, c - 1).p; }
		n[(size_t)r * cols + c] = unit(cross(across, down));
	}
	const int first = (int)m.c.size();
	for (size_t i = 0; i < g.size(); i++) { g[i].n = n[i]; m.c.push_back(g[i]); }
	for (int r = 0; r + 1 < rows; r++) for (int c = 0; c + (ring ? 0 : 1) < cols; c++)
	{
		const int a = first + r * cols + c, b = first + r * cols + (c + 1) % cols;
		for (int i : { a, b, a + cols, b, b + cols, a + cols }) m.t.push_back(i);
	}
}

// two halves of one thing meet at the sides: there they look the same way
void seam(Mesh& m, int rows, int cols)
{
	for (int r = 0; r < rows; r++) for (int c : { 0, cols - 1 }) { V& n = m.c[(size_t)r * cols + c].n; n = unit({ n.x, n.y, 0 }); }
}

void ball(Mesh& m, V o, V r, int rows = 9, int cols = 14)
{
	std::vector<Corner> g;
	for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++)
	{
		const float a = PI * j / (rows - 1), b = 2 * PI * i / cols;
		Corner c;
		c.p = { o.x + r.x * std::sin(a) * std::sin(b), o.y - r.y * std::cos(a), o.z + r.z * std::sin(a) * std::cos(b) };
		g.push_back(c);
	}
	surface(m, std::move(g), rows, cols, true);
}

// a round tube from a over b's pull to c, as thick as thick(t) says for t from 0 to 1, both ends round
template <class F> void tube(Mesh& m, V a, V b, V c, F thick, int steps = 9, int cols = 10)
{
	std::vector<Corner> g;
	V side = { 0, 0, 1 };
	const int rows = steps + 5;
	for (int j = 0; j < rows; j++)
	{
		const float t = clamp((j - 2) / (float)steps, 0, 1), u = 1 - t;
		const V o = a * (u * u) + b * (2 * u * t) + c * (t * t), d = unit((b - a) * (2 * u) + (c - b) * (2 * t));
		const V e = unit(cross(d, side));
		side = unit(cross(e, d));
		const float r = thick(t), end = j < 2 ? j ? -.7f : -1.f : j > rows - 3 ? j < rows - 1 ? .7f : 1.f : 0, wide = r * std::sqrt(std::max(0.f, 1 - end * end));
		for (int i = 0; i < cols; i++)
		{
			const float w = -2 * PI * i / cols;
			Corner q;
			q.p = o + d * (end * r) + side * (wide * std::cos(w)) + e * (wide * std::sin(w));
			g.push_back(q);
		}
	}
	surface(m, std::move(g), rows, cols, true);
}
void tube(Mesh& m, V a, V b, V c, float r0, float r1, int steps, int cols) { tube(m, a, b, c, [=](float t) { return r0 + (r1 - r0) * t; }, steps, cols); }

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
	Sheet face, shut, hair, back, beard, glass;
	std::vector<Mesh> head;		// round the head's own middle
	std::vector<Mesh> last;		// see-through, after everything else
};

namespace {

Sheet draw(const Buddy& who, int part, bool blink, float fine)
{
	const float left = -205, up = -215, w = 410, h = 420;
	aurora::Canvas c((int)(w * fine) + 2, (int)(h * fine) + 2);
	std::fill(c.px.begin(), c.px.end(), 0u);
	Brush b(c);
	b.raw = b.flat = true;
	b.place(-left * fine, -up * fine, fine, fine);
	drawLayer(b, who, part, blink);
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
	s.face = draw(w, Layer::Features, false, s.fine);
	s.hair = draw(w, Layer::Crown, false, s.fine);
	s.back = draw(w, Layer::Behind, false, s.fine);
	s.beard = draw(w, Layer::Beard, false, s.fine);
	s.glass = draw(w, Layer::Glasses, false, s.fine);

	auto lies = [](Corner& c, const Sheet& s) { c.u = (c.p.x - s.x0) * s.fine; c.v = (c.p.y - s.y0) * s.fine; };

	// the head itself: in front with the face on it, behind plain
	for (int half = 0; half < 2; half++)
	{
		Mesh m;
		m.skin = half ? Skin::Plain : Skin::Over; m.color = skin; m.sheet = &s.face; m.gloss = .2f;
		std::vector<Corner> g;
		const int rows = 25, cols = 21;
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
		for (int e = -1; e <= 1; e += 2) ball(m, { e * (egg.wide(8) + 2), 8, -2 }, { 12, 20, 11 });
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
		m.skin = Skin::Cut; m.sheet = &s.hair; m.color = half ? hair : 0; m.gloss = .45f; m.both = true;
		if (all) { m.sheet = &s.back; m.color = curls ? dark(hair) : 0; }
		// (from here up there is hair everywhere, whatever the drawing says)
		const float sure = bald ? -200 : all || cut.cut == 11 ? m.sheet->y0 + 14 : cut.cut == 2 || cut.cut == 5 ? -114.f : -105.f;
		std::vector<Corner> g;
		const int rows = all ? 30 : 23, cols = all ? 27 : 23;
		for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
		{
			const float a = PI * ((float)c / (cols - 1) - .5f + (half ? 1 : 0)), side = std::fabs(std::sin(a));
			// behind the ear it goes up
			const float to = !half || all ? low : low - (low - std::max(-6.f, cut.side)) * std::pow(side, 5.f);
			// (closer together where the top bends)
			const float t = (float)r / (rows - 1), y = from + (to - from) * (rest ? t : t * t * .5f + t * .5f);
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
			float x = wide * std::sin(a);
			// (the drawing's own edge comes to lie at the side, wherever it is)
			const float edge = all ? backSides[(size_t)clamp(y + 200, 0, 419)] : hairSides[(size_t)clamp(y + 200, 0, 419)];
			if (!bald && edge > 6 && edge < wide * 1.02f) x += (edge * .96f * std::sin(a) - x) * std::max(std::pow(side, 4.f), clamp((wide - edge) / wide * 4, 0, 1));
			q.p = { pole ? 0 : (wide + thick) * std::sin(a), y - (pole ? 2 : 0), pole ? 0 : (deep + thick) * std::cos(a) };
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
	tuft.color = dark(hair); tuft.gloss = .4f; band.color = 0xef5a8c; band.gloss = .4f;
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
	front.color = hair; front.gloss = .45f;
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

struct Turn { float m[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; V operator()(V a) const { return { m[0] * a.x + m[1] * a.y + m[2] * a.z, m[3] * a.x + m[4] * a.y + m[5] * a.z, m[6] * a.x + m[7] * a.y + m[8] * a.z }; } };
Turn operator*(const Turn& a, const Turn& b) { Turn o; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { o.m[i * 3 + j] = 0; for (int k = 0; k < 3; k++) o.m[i * 3 + j] += a.m[i * 3 + k] * b.m[k * 3 + j]; } return o; }
Turn round(float a) { const float c = std::cos(a), s = std::sin(a); Turn t; t.m[0] = c; t.m[2] = s; t.m[6] = -s; t.m[8] = c; return t; }	// to the side
Turn over(float a) { const float c = std::cos(a), s = std::sin(a); Turn t; t.m[4] = c; t.m[5] = -s; t.m[7] = s; t.m[8] = c; return t; }	// head over heels
Turn tilt(float a) { const float c = std::cos(a), s = std::sin(a); Turn t; t.m[0] = c; t.m[1] = -s; t.m[3] = s; t.m[4] = c; return t; }

uint32_t blended(uint32_t a, uint32_t b, uint32_t t)	// t of 256
{
	return ((((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8) & 0xff00ff) | (((a & 0xff00) * (256 - t) + (b & 0xff00) * t) >> 8 & 0xff00);
}

// The picture being made, twice as wide and high as it will be, so its edges come out smooth
struct Film
{
	int w, h;
	std::vector<uint32_t> px;	// 0: nothing there
	std::vector<float> z;
	int x0, y0, x1, y1;		// what was painted
	Film(int w, int h) : w(w), h(h), px((size_t)w * h, 0u), z((size_t)w * h, -1e9f), x0(w), y0(h), x1(0), y1(0) {}
};

struct Seen { float x, y, z, u, v, l, g; };

template <Skin K> void triangle(Film& f, const Mesh& m, const Seen& a, const Seen& b, const Seen& c, float area)
{
	const int x0 = std::max(0, (int)std::ceil(std::min({ a.x, b.x, c.x }) - .5f)), x1 = std::min(f.w - 1, (int)std::floor(std::max({ a.x, b.x, c.x }) - .5f));
	const int y0 = std::max(0, (int)std::ceil(std::min({ a.y, b.y, c.y }) - .5f)), y1 = std::min(f.h - 1, (int)std::floor(std::max({ a.y, b.y, c.y }) - .5f));
	if (x0 > x1 || y0 > y1) return;
	const float d = 1 / area, bx = (c.y - a.y) * d, by = -(c.x - a.x) * d, cx = -(b.y - a.y) * d, cy = (b.x - a.x) * d;
	// each value is a plane over the picture: at the first point, one to the right, one down
	auto plane = [&](float p, float q, float r, float& dx, float& dy) { dx = (q - p) * bx + (r - p) * cx; dy = (q - p) * by + (r - p) * cy; return p + (x0 + .5f - a.x) * dx + (y0 + .5f - a.y) * dy; };
	float zx, zy, ux, uy, vx, vy, lx, ly, gx, gy;
	const float z0 = plane(a.z, b.z, c.z, zx, zy), u0 = plane(a.u, b.u, c.u, ux, uy), v0 = plane(a.v, b.v, c.v, vx, vy), l0 = plane(a.l, b.l, c.l, lx, ly), g0 = plane(a.g, b.g, c.g, gx, gy);
	const float wb0 = (x0 + .5f - a.x) * bx + (y0 + .5f - a.y) * by, wc0 = (x0 + .5f - a.x) * cx + (y0 + .5f - a.y) * cy;
	const uint32_t none = m.color & 0xffffff;
	for (int y = y0; y <= y1; y++)
	{
		const int r = y - y0;
		float wb = wb0 + r * by, wc = wc0 + r * cy;
		// from where to where this row is inside
		float from = 0, to = (float)(x1 - x0);
		auto edge = [&](float v, float dv) { if (std::fabs(dv) < 1e-9f) { if (v < 0) to = -1; } else if (dv > 0) from = std::max(from, -v / dv); else to = std::min(to, -v / dv); };
		edge(wb, bx); edge(wc, cx); edge(1 - wb - wc, -bx - cx);
		const int i0 = (int)std::ceil(from), i1 = (int)std::floor(to);
		if (i0 > i1) continue;
		const size_t row = (size_t)y * f.w + x0;
		bool any = false;
		for (int i = i0; i <= i1; i++)
		{
			const float z = z0 + r * zy + i * zx;
			if (z <= f.z[row + i]) continue;
			uint32_t col = none, mark = 0;
			if (K != Skin::Plain)
			{
				const uint32_t q = m.sheet->at(u0 + r * uy + i * ux, v0 + r * vy + i * vx);
				if (K == Skin::Cut)
				{
					if (q >> 24 > (none ? 32u : 127u)) { const uint32_t k = q >> 24; col = k > 250 ? q & 0xffffff : (std::min(255u, (q >> 16 & 255) * 255 / k) << 16 | std::min(255u, (q >> 8 & 255) * 255 / k) << 8 | std::min(255u, (q & 255) * 255 / k)); }
					else if (!none) continue;
				}
				else mark = q;
				if (K == Skin::Glass && !(mark >> 24)) continue;
			}
			const float l = l0 + r * ly + i * lx, g = g0 + r * gy + i * gx;
			// from the shade over the colour itself to the light side
			const int t = std::max(0, std::min(256, (int)(l * 256)));
			if (K != Skin::Glass) col = t < 154 ? blended(blended(col, 0x140a24, 92), col, (uint32_t)(t * 256 / 154)) : blended(col, 0xffffff, (uint32_t)((t - 154) * 42 / 102));
			if (mark >> 24)
			{
				// (eyes and mouth stay bright: only a little of the shade)
				const uint32_t k = 256 - (mark >> 24) - (mark >> 31), dim = (uint32_t)std::min(256, 214 + t / 4);
				const uint32_t under = K == Skin::Glass ? f.px[row + i] : col;
				if (K == Skin::Glass && !(under >> 24)) { if (mark >> 24 < 200) continue; }
				col = ((((under & 0xff00ff) * k >> 8) & 0xff00ff) | (((under & 0xff00) * k >> 8) & 0xff00)) + ((((mark & 0xff00ff) * dim >> 8) & 0xff00ff) | (((mark & 0xff00) * dim >> 8) & 0xff00));
			}
			if (g > .004f) col = blended(col, 0xffffff, (uint32_t)std::min(256, (int)(g * 256)));
			f.px[row + i] = 0xff000000u | col;
			if (K != Skin::Glass || mark >> 24 > 200) f.z[row + i] = z;
			any = true;
		}
		if (any) { f.y0 = std::min(f.y0, y); f.y1 = std::max(f.y1, y + 1); f.x0 = std::min(f.x0, x0 + i0); f.x1 = std::max(f.x1, x0 + i1 + 1); }
	}
}

// how the figure stands in front of us: turned about middle and then moved
struct Place { Turn turn; V middle, to; };

struct Eye
{
	Film& f;
	float k, ox, oy;	// pixels of the film for a unit; where the feet's middle is on it
	std::vector<Seen> seen;

	void show(const Mesh& m, const Place& p, const Sheet* other = nullptr)
	{
		// We look a little down on them, from not too far away
		const float cp = .9945f, sp = .1045f, far = 1700, centre = -210;
		seen.resize(m.c.size());
		for (size_t i = 0; i < m.c.size(); i++)
		{
			const Corner& c = m.c[i];
			const V a = p.turn(c.p - p.middle) + p.to, n = p.turn(c.n);
			const float y = a.y * cp + a.z * sp, z = a.z * cp - a.y * sp, s = far / (far - z) * k;
			Seen& q = seen[i];
			q.x = ox + a.x * s; q.y = oy + centre * k + (y - centre) * s; q.z = z; q.u = c.u; q.v = c.v;
			const V e = { n.x, n.y * cp + n.z * sp, n.z * cp - n.y * sp };
			q.l = clamp((e.x * -.38f + e.y * -.6f + e.z * .7f + .3f) / 1.3f, 0, 1) * (1 - c.dim);
			float g = std::max(0.f, e.x * -.225f + e.y * -.355f + e.z * .907f);
			g *= g; g *= g; g *= g;
			const float g4 = g * g * g * g;
			q.g = m.gloss * (.5f * g4 * g + .1f * g);
		}
		Seen inside[3];
		Mesh swapped;
		const Mesh* with = &m;
		if (other && m.sheet) { swapped.color = m.color; swapped.sheet = other; with = &swapped; }
		for (size_t i = 0; i + 2 < m.t.size(); i += 3)
		{
			const Seen &a = seen[(size_t)m.t[i]], &b = seen[(size_t)m.t[i + 1]], &c = seen[(size_t)m.t[i + 2]];
			const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
			if (std::fabs(area) < .01f || (area < 0 && !m.both)) continue;
			if (area < 0) { inside[0] = a; inside[1] = b; inside[2] = c; for (Seen& q : inside) { q.l *= .7f; q.g = 0; } }
			const Seen &A = area < 0 ? inside[0] : a, &B = area < 0 ? inside[1] : b, &C = area < 0 ? inside[2] : c;
			switch (m.skin)
			{
			case Skin::Plain: triangle<Skin::Plain>(f, *with, A, B, C, area); break;
			case Skin::Over: triangle<Skin::Over>(f, *with, A, B, C, area); break;
			case Skin::Cut: triangle<Skin::Cut>(f, *with, A, B, C, area); break;
			case Skin::Glass: triangle<Skin::Glass>(f, *with, A, B, C, area); break;
			}
		}
	}
};

struct Arm { V pull, hand; };
Arm arm(Pose p, int e, float wide, float top, float trunk, float deep)
{
	const bool up = p == Pose::ArmsUp || (p == Pose::LeftUp && e < 0) || (p == Pose::RightUp && e > 0);
	if (up) return { { e * (wide + 52), top + 52, 2 }, { e * std::max(132.f, wide + 74), top - 28, 14 } };
	if (p == Pose::Clap) return { { e * (wide + 44), top + 30 + trunk * .42f, 24 }, { e * 10.f, top + 20 + trunk * .42f, deep + 28 } };
	if (p == Pose::PumpLeft || p == Pose::PumpRight)
	{
		const bool high = (e < 0) == (p == Pose::PumpLeft);
		return { { e * (wide + 40), top + trunk * .72f, high ? 14.f : -6.f }, { e * (wide * .5f + 14), top + trunk * (high ? .26f : .66f), deep + (high ? 38 : 18) } };
	}
	return { { e * (wide + 14), top + 30, -4 }, { e * (wide + 27), top + 26 + trunk * .74f, 5 } };
}

}

std::shared_ptr<Solid> makeSolid(const Buddy& who, float fine)
{
	auto s = std::make_shared<Solid>();
	s->who = who;
	limit(s->who);
	s->fine = fine;
	build(*s);
	return s;
}

void shutEyes(Solid& s) { if (s.shut.empty()) s.shut = draw(s.who, Layer::Features, true, s.fine); }

void render(const Solid& s, const Move& m, float k, Shot& out, bool headOnly)
{
	const Buddy& w = s.who;
	const float legs = 40 + w.height * .34f, trunk = 78 + w.height * .42f, wide = 34 + w.width * .38f, top = -legs - trunk, deep = wide * .66f;
	const float air = headOnly ? 0 : std::max(0.f, m.hop), belly = -legs - trunk * .5f;
	// room for a jump head over heels; for a head alone, round its middle
	const float left = -260, up = headOnly ? -230 : -520 - air, all = headOnly ? 460 : 640 + air;
	const float K = k * 2;
	Film f((int)(520 * K) + 2, (int)(all * K) + 2);
	Eye eye{ f, K, -left * K, -up * K, {} };

	Place body;
	body.turn = round(m.yaw) * over(-m.flip * 2 * PI);	// (over their own side, whichever way they look)
	body.middle = { 0, belly, 0 };
	body.to = { 0, belly - air, 0 };
	Place head = body;
	const float neck = top + 6;
	const Turn own = tilt(m.lean * .009f) * over(m.nod) * round(m.look);
	if (headOnly) { head.turn = round(m.yaw) * own; head.middle = {}; head.to = { 0, 0, 0 }; }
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
		const uint32_t shirt = SHIRT[w.shirt], skin = SKIN[w.skin];
		Mesh cloth, hands, trousers;
		cloth.color = shirt; cloth.gloss = .2f; hands.color = skin; trousers.color = 0xff55535f; trousers.gloss = .12f;
		{
			const float low = -legs;
			const float ROW[][2] = { { top - 4, 0 }, { top - 2, .3f }, { top + 6, .56f }, { top + 18, .75f }, { top + trunk * .36f, .92f }, { top + trunk * .62f, 1.03f }, { top + trunk * .85f, 1.09f }, { low - 1, 1.1f }, { low + 5, 1.04f }, { low + 8, .88f }, { low + 8, 0 } };
			const int rows = (int)(sizeof ROW / sizeof *ROW), cols = 24;
			std::vector<Corner> g;
			for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++)
			{
				const float a = 2 * PI * c / cols;
				Corner q;
				q.p = { wide * ROW[r][1] * std::sin(a), ROW[r][0], deep * ROW[r][1] * std::cos(a) };
				q.dim = .42f * (1 - smooth(top + 6, top + 44, ROW[r][0]));	// (the head's shadow)
				g.push_back(q);
			}
			surface(cloth, std::move(g), rows, cols, true);
		}
		for (int e = -1; e <= 1; e += 2)
		{
			const Arm a = arm(m.was, e, wide, top, trunk, deep), b = arm(m.pose, e, wide, top, trunk, deep);
			const float t = clamp(m.go, 0, 1);
			const V shoulder = { e * wide * .56f, top + 25, 0 }, pull = a.pull + (b.pull - a.pull) * t, hand = a.hand + (b.hand - a.hand) * t;
			tube(cloth, shoulder, pull, hand, 10.5f, 9.5f, 9, 10);
			ball(hands, hand + unit(hand - pull) * 8, { 13.5f, 13.5f, 13.5f });
			// a step: one foot forward and up, the other back
			const float go = m.stride * e, lift = std::max(0.f, go) * 16;
			const V hip = { e * wide * .46f, -legs - 10, 0 }, foot = { e * wide * .5f, -wide * .3f - lift, go * 24 };
			tube(trousers, hip, (hip + foot) * .5f + V{ 0, 0, std::max(0.f, go) * 14 }, foot, wide * .33f, wide * .3f, 6, 14);
			ball(trousers, foot + V{ 0, wide * .3f - 11, wide * .12f }, { wide * .34f, 11, wide * .46f }, 9, 16);
		}
		eye.show(cloth, body); eye.show(hands, body); eye.show(trousers, body);
	}
	for (const Mesh& h : s.head) eye.show(h, head, m.blink && h.sheet == &s.face && !s.shut.empty() ? &s.shut : nullptr);
	for (const Mesh& h : s.last) eye.show(h, head);

	// down to size: four points make one
	const int x0 = f.x0 / 2, y0 = f.y0 / 2, x1 = (f.x1 + 1) / 2, y1 = (f.y1 + 1) / 2;
	out.w = std::max(0, x1 - x0); out.h = std::max(0, y1 - y0);
	out.x = x0 - (int)std::lround(-left * k); out.y = y0 - (int)std::lround(-up * k);
	out.px.assign((size_t)out.w * out.h, 0u);
	for (int y = 0; y < out.h; y++)
	{
		const uint32_t *p = &f.px[(size_t)(2 * (y + y0)) * f.w + 2 * x0], *q = p + (2 * (y + y0) + 1 < f.h ? f.w : 0);
		uint32_t* o = &out.px[(size_t)y * out.w];
		for (int x = 0; x < out.w; x++, p += 2, q += 2)
		{
			const uint32_t a = p[0], b = p[1], c = q[0], d = q[1], n = (a >> 31) + (b >> 31) + (c >> 31) + (d >> 31);
			if (!n) continue;
			const uint32_t rb = (a & 0xff00ff) + (b & 0xff00ff) + (c & 0xff00ff) + (d & 0xff00ff), g = (a >> 8 & 255) + (b >> 8 & 255) + (c >> 8 & 255) + (d >> 8 & 255);
			o[x] = n == 4 ? 0xff000000u | (rb >> 2 & 0xff00ff) | (g >> 2) << 8 : (n * 255 / 4) << 24 | ((rb >> 16) / n) << 16 | (g / n) << 8 | ((rb & 0xffff) / n);
		}
	}
}

}
