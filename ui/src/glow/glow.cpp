// See glow.h
#include "glow.h"
#include <atomic>

namespace glow {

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

void seam(Mesh& m, int rows, int cols)
{
	for (int r = 0; r < rows; r++) for (int c : { 0, cols - 1 }) { V& n = m.c[(size_t)r * cols + c].n; n = unit({ n.x, n.y, 0 }); }
}

void ball(Mesh& m, V o, V r, int rows, int cols)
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

// --- how much is done ------------------------------------------------------------------------------------------------

bool automatic = false;
namespace { std::atomic<int> level{ 0 }; }
int quality() { return level; }
void setQuality(int q) { level = std::max(0, std::min(2, q)); }
void took(double ms)
{
	// (the mean of the last ones: a single slow one is the card or the network, and a step up has to be earned for longer)
	static double mean = 0;
	static int since = 0;
	if (!automatic) return;
	mean += (ms - mean) * .1;
	if (++since < 40) return;
	if (mean > 26 && level < 2) { level++; since = 0; mean = 15; }
	else if (mean < 7 && level > 0 && since > 600) { level--; since = 0; mean = 15; }
}

// --- one picture -----------------------------------------------------------------------------------------------------

namespace {
const V SUN = unit({ -.38f, -.6f, .7f }), ACROSS = unit(cross({ 0, 1, 0 }, SUN)), DOWN = cross(SUN, ACROSS);
float along(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
}

// We look a little down on them, from not too far away
static const float cp = .9945f, sp = .1045f, far = 1700, centre = -210;

void room(const Mesh& m, const Place& p, float b[4])
{
	for (const Corner& c : m.c)
	{
		const V a = p.turn(c.p - p.middle) * p.size + p.to;
		const float s = far / (far - a.z * cp + a.y * sp), x = a.x * s, y = centre + (a.y * cp + a.z * sp - centre) * s;
		b[0] = std::min(b[0], x); b[1] = std::min(b[1], y); b[2] = std::max(b[2], x); b[3] = std::max(b[3], y);
	}
}

Scene::Scene(int W, int H, float K, float X, float Y, int only, int most) : fine((only < 0 ? quality() : only) < 2 ? 2 : 1), w(W * fine), h(H * fine), k(K * fine), ox(X * fine), oy(Y * fine),
	px((size_t)w * h, 0u), z((size_t)w * h, -1e9f), x0(w), y0(h), x1(0), y1(0), shades((only < 0 ? quality() : only) < 1), sharp(most) {}

void Scene::add(const Mesh& m, const Place& p, const Sheet* other)
{
	things.push_back({ &m, other && m.sheet ? other : m.sheet, seen.size() });
	for (const Corner& c : m.c)
	{
		const V a = p.turn(c.p - p.middle) * p.size + p.to, n = p.turn(c.n);
		const float y = a.y * cp + a.z * sp, zz = a.z * cp - a.y * sp, s = far / (far - zz) * k;
		Seen q;
		q.x = ox + a.x * s; q.y = oy + centre * k + (y - centre) * s; q.z = zz; q.u = c.u; q.v = c.v;
		q.s = along(a, ACROSS); q.t = along(a, DOWN); q.d = along(a, SUN);
		const V e = { n.x, n.y * cp + n.z * sp, n.z * cp - n.y * sp };
		q.l = clamp((e.x * -.38f + e.y * -.6f + e.z * .7f + .3f) / 1.3f, 0, 1) * (1 - c.dim);
		float g = std::max(0.f, e.x * -.225f + e.y * -.355f + e.z * .907f);
		g *= g; g *= g; g *= g;
		const float g4 = g * g * g * g;
		q.g = m.gloss * (.55f * g4 * g + .06f * g);
		// light from behind along the edge that is away from the sun, and the band on hair
		const float edge = 1 - std::max(0.f, e.z);
		q.g += .3f * smooth(.5f, .95f, edge) * clamp(e.x * .9f - e.y * .3f, 0, 1) * (1 - c.dim);
		if (m.shine > 0) { const float b = (e.y + .5f) / .13f; q.g += m.shine * std::exp(-b * b) * smooth(.25f, .7f, e.z) * (.72f + .28f * std::sin(std::atan2(c.n.x, c.n.z) * 11)); }
		seen.push_back(q);
	}
}

// What the sun sees: only how near to it the nearest thing is, at every place
void Scene::lookFromSun()
{
	float s0 = 1e9f, t0 = 1e9f, s1 = -1e9f, t1 = -1e9f;
	for (const Seen& q : seen) { s0 = std::min(s0, q.s); s1 = std::max(s1, q.s); t0 = std::min(t0, q.t); t1 = std::max(t1, q.t); }
	// (its picture about half as fine as ours: the edges are soft anyway)
	sees = std::max(96, std::min(sharp, (int)(std::max(s1 - s0, t1 - t0) * k * .42f)));
	const float a = (sees - 4) / std::max(1.f, s1 - s0), b = (sees - 4) / std::max(1.f, t1 - t0);
	for (Seen& q : seen) { q.s = (q.s - s0) * a + 2; q.t = (q.t - t0) * b + 2; }
	sun.assign((size_t)sees * sees, -1e9f);
	for (const Thing& g : things)
	{
		if (g.m->skin == Skin::Glass) continue;
		const bool holes = g.m->skin == Skin::Cut && !(g.m->color & 0xffffff);
		for (size_t i = 0; i + 2 < g.m->t.size(); i += 3)
		{
			const Seen &p = seen[g.first + (size_t)g.m->t[i]], &q = seen[g.first + (size_t)g.m->t[i + 1]], &r = seen[g.first + (size_t)g.m->t[i + 2]];
			const float area = (q.s - p.s) * (r.t - p.t) - (q.t - p.t) * (r.s - p.s);
			// (of a closed thing the side towards the sun is enough)
			if (std::fabs(area) < .01f || (area < 0 && !g.m->both)) continue;
			const int xa = (int)std::ceil(std::min({ p.s, q.s, r.s }) - .5f), xb = (int)std::floor(std::max({ p.s, q.s, r.s }) - .5f);
			const int ya = (int)std::ceil(std::min({ p.t, q.t, r.t }) - .5f), yb = (int)std::floor(std::max({ p.t, q.t, r.t }) - .5f);
			if (xa > xb || ya > yb) continue;
			const float one = 1 / area, fx = (r.t - p.t) * one, fy = -(r.s - p.s) * one, ex = -(q.t - p.t) * one, ey = (q.s - p.s) * one;
			const float dx = (q.d - p.d) * fx + (r.d - p.d) * ex, dy = (q.d - p.d) * fy + (r.d - p.d) * ey;
			for (int y = ya; y <= yb; y++)
			{
				const float X = xa + .5f - p.s, Y = y + .5f - p.t;
				float f = X * fx + Y * fy, e = X * ex + Y * ey, d = p.d + X * dx + Y * dy;
				float* have = &sun[(size_t)y * sees + xa];
				for (int x = xa; x <= xb; x++, have++, f += fx, e += ex, d += dx)
				{
					if (f < 0 || e < 0 || f + e > 1 || d <= *have) continue;
					if (holes && g.sheet->near(p.u + (q.u - p.u) * f + (r.u - p.u) * e, p.v + (q.v - p.v) * f + (r.v - p.v) * e) >> 24 < 128) continue;
					*have = d;
				}
			}
		}
	}
}

float Scene::lit(float s, float t, float d) const	// between four places
{
	s -= .5f; t -= .5f;
	const int x = (int)s, y = (int)t;
	if (x < 1 || y < 1 || x + 2 >= sees || y + 2 >= sees) return 1;
	const float* p = &sun[(size_t)(y - 1) * sees + x - 1];
	const float a = s - x, b = t - y;
	// (most places are all light or all shade: the corners say so)
	const int n = (p[0] < d) + (p[3] < d) + (p[3 * sees] < d) + (p[3 * sees + 3] < d);
	if (n == 0 || n == 4) return n / 4.f;
	// a soft edge: the mean of three by three, moved between them
	const float across[4] = { 1 - a, 1, 1, a }, down[4] = { 1 - b, 1, 1, b };
	float sum = 0;
	for (int j = 0; j < 4; j++, p += sees) sum += down[j] * ((p[0] < d) * across[0] + (p[1] < d) + (p[2] < d) + (p[3] < d) * across[3]);
	return sum / 9;
}

template <Skin K> void Scene::triangle(const Mesh& m, const Sheet* sheet, const Seen& a, const Seen& b, const Seen& c, float area)
{
	const int left = std::max(0, (int)std::ceil(std::min({ a.x, b.x, c.x }) - .5f)), right = std::min(w - 1, (int)std::floor(std::max({ a.x, b.x, c.x }) - .5f));
	const int high = std::max(0, (int)std::ceil(std::min({ a.y, b.y, c.y }) - .5f)), low = std::min(h - 1, (int)std::floor(std::max({ a.y, b.y, c.y }) - .5f));
	if (left > right || high > low) return;
	const float d = 1 / area, bx = (c.y - a.y) * d, by = -(c.x - a.x) * d, cx = -(b.y - a.y) * d, cy = (b.x - a.x) * d;
	// each value is a plane over the picture: at the first point, one to the right, one down
	auto plane = [&](float p, float q, float r, float& ax, float& ay) { ax = (q - p) * bx + (r - p) * cx; ay = (q - p) * by + (r - p) * cy; return p + (left + .5f - a.x) * ax + (high + .5f - a.y) * ay; };
	float zx, zy, ux, uy, vx, vy, lx, ly, gx, gy, sx, sy, tx, ty, dx, dy;
	const float z0 = plane(a.z, b.z, c.z, zx, zy), u0 = plane(a.u, b.u, c.u, ux, uy), v0 = plane(a.v, b.v, c.v, vx, vy), l0 = plane(a.l, b.l, c.l, lx, ly), g0 = plane(a.g, b.g, c.g, gx, gy);
	const float s0 = plane(a.s, b.s, c.s, sx, sy), t0 = plane(a.t, b.t, c.t, tx, ty), d0 = plane(a.d, b.d, c.d, dx, dy);
	const float wb0 = (left + .5f - a.x) * bx + (high + .5f - a.y) * by, wc0 = (left + .5f - a.x) * cx + (high + .5f - a.y) * cy;
	const uint32_t none = m.color & 0xffffff;
	for (int y = high; y <= low; y++)
	{
		const int r = y - high;
		float wb = wb0 + r * by, wc = wc0 + r * cy;
		// from where to where this row is inside
		float from = 0, to = (float)(right - left);
		auto edge = [&](float v, float dv) { if (std::fabs(dv) < 1e-9f) { if (v < 0) to = -1; } else if (dv > 0) from = std::max(from, -v / dv); else to = std::min(to, -v / dv); };
		edge(wb, bx); edge(wc, cx); edge(1 - wb - wc, -bx - cx);
		const int i0 = (int)std::ceil(from), i1 = (int)std::floor(to);
		if (i0 > i1) continue;
		const size_t row = (size_t)y * w + left;
		bool any = false;
		for (int i = i0; i <= i1; i++)
		{
			const float z = z0 + r * zy + i * zx;
			if (z <= this->z[row + i]) continue;
			uint32_t col = none, mark = 0;
			if (K != Skin::Plain)
			{
				const uint32_t q = sheet->at(u0 + r * uy + i * ux, v0 + r * vy + i * vx);
				if (K == Skin::Cut)
				{
					if (q >> 24 > (none ? 32u : 127u)) { const uint32_t k = q >> 24; col = k > 250 ? q & 0xffffff : (std::min(255u, (q >> 16 & 255) * 255 / k) << 16 | std::min(255u, (q >> 8 & 255) * 255 / k) << 8 | std::min(255u, (q & 255) * 255 / k)); }
					else if (!none) continue;
				}
				else mark = q;
				if (K == Skin::Glass && !(mark >> 24)) continue;
			}
			const float l = l0 + r * ly + i * lx, g = g0 + r * gy + i * gx;
			// Drawn light: the colour itself, a warm shade with a soft edge, and a little lighter where the light falls straight
			// on. Inside each it still turns a little, so round things stay round
			int t = std::max(0, std::min(256, (int)(l * 256)));
			if (shades && t > 88)
			{
				const float open = lit(s0 + r * sy + i * sx, t0 + r * ty + i * tx, d0 + r * dy + i * dx + 6 + 14 * (1 - l));
				t = 88 + (int)((t - 88) * open);
			}
			if (K != Skin::Glass)
			{
				if (t < 132)
				{
					const uint32_t deep = (uint32_t)(228 + t * 28 / 132), shade = ((col >> 16 & 255) * 218 * deep >> 16) << 16 | ((col >> 8 & 255) * 190 * deep >> 16) << 8 | ((col & 255) * 208 * deep >> 16);
					col = t < 92 ? shade : blended(shade, col, (uint32_t)((t - 92) * 256 / 40));
				}
				else if (t > 190) col = blended(col, 0xffffff, (uint32_t)std::min(30, (t - 190) * 3 / 4));
			}
			if (mark >> 24)
			{
				// (eyes and mouth stay bright: only a little of the shade)
				const uint32_t k = 256 - (mark >> 24) - (mark >> 31), dim = (uint32_t)std::min(256, 214 + t / 4);
				const uint32_t under = K == Skin::Glass ? px[row + i] : col;
				if (K == Skin::Glass && !(under >> 24)) { if (mark >> 24 < 200) continue; }
				col = ((((under & 0xff00ff) * k >> 8) & 0xff00ff) | (((under & 0xff00) * k >> 8) & 0xff00)) + ((((mark & 0xff00ff) * dim >> 8) & 0xff00ff) | (((mark & 0xff00) * dim >> 8) & 0xff00));
			}
			if (g > .004f) col = blended(col, 0xffffff, (uint32_t)std::min(256, (int)(g * 256)));
			px[row + i] = 0xff000000u | col;
			if (K != Skin::Glass || mark >> 24 > 200) this->z[row + i] = z;
			any = true;
		}
		if (any) { y0 = std::min(y0, y); y1 = std::max(y1, y + 1); x0 = std::min(x0, left + i0); x1 = std::max(x1, left + i1 + 1); }
	}
}

// A thin line where one thing ends in front of another, in its own colour but darker
void Scene::contours()
{
	const int wide = std::max(1, k < 1.3f ? 1 : k < 2.6f ? 2 : 3), down = wide * w;
	for (int y = std::max(0, y0); y < y1; y++) for (int x = std::max(0, x0); x < x1; x++)
	{
		const size_t i = (size_t)y * w + x;
		if (!px[i]) continue;
		const float far = z[i] - 15;
		if (x >= wide && x + wide < w && y >= wide && y + wide < h && z[i - wide] > far && z[i + wide] > far && z[i - down] > far && z[i + down] > far) continue;
		const uint32_t c = px[i];
		px[i] = 0xff000000u | ((c >> 16 & 255) * 138 >> 8) << 16 | ((c >> 8 & 255) * 108 >> 8) << 8 | ((c & 255) * 128 >> 8);
	}
}

void Scene::paint(Picture& out)
{
	if (shades) lookFromSun();
	// What is nearest to us first: what it hides need not be painted. Glass last, it wants to see what is behind it
	std::vector<std::pair<float, const Thing*>> order;
	for (size_t i = 0; i < things.size(); i++)
	{
		float near = -1e9f;
		if (things[i].m->skin != Skin::Glass) for (size_t c = things[i].first, end = c + things[i].m->c.size(); c < end; c++) near = std::max(near, seen[c].z);
		order.push_back({ near, &things[i] });
	}
	std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
	for (const auto& o : order)
	{
		const Thing& g = *o.second;
		const Mesh& m = *g.m;
		for (size_t i = 0; i + 2 < m.t.size(); i += 3)
		{
			Seen a = seen[g.first + (size_t)m.t[i]], b = seen[g.first + (size_t)m.t[i + 1]], c = seen[g.first + (size_t)m.t[i + 2]];
			const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
			if (std::fabs(area) < .01f || (area < 0 && !m.both)) continue;
			if (area < 0) for (Seen* q : { &a, &b, &c }) { q->l *= .45f; q->g = 0; }	// (its inside)
			switch (m.skin)
			{
			case Skin::Plain: triangle<Skin::Plain>(m, g.sheet, a, b, c, area); break;
			case Skin::Over: triangle<Skin::Over>(m, g.sheet, a, b, c, area); break;
			case Skin::Cut: triangle<Skin::Cut>(m, g.sheet, a, b, c, area); break;
			case Skin::Glass: triangle<Skin::Glass>(m, g.sheet, a, b, c, area); break;
			}
		}
	}
	contours();

	// down to size: four points make one
	const int xa = x0 / fine, ya = y0 / fine, xb = (x1 + fine - 1) / fine, yb = (y1 + fine - 1) / fine;
	out.w = std::max(0, xb - xa); out.h = std::max(0, yb - ya);
	out.x = xa - (int)std::lround(ox / fine); out.y = ya - (int)std::lround(oy / fine);
	out.px.assign((size_t)out.w * out.h, 0u);
	for (int y = 0; y < out.h; y++)
	{
		uint32_t* o = &out.px[(size_t)y * out.w];
		if (fine == 1) { const uint32_t* p = &px[(size_t)(y + ya) * w + xa]; std::copy(p, p + out.w, o); continue; }
		const uint32_t *p = &px[(size_t)(2 * (y + ya)) * w + 2 * xa], *q = p + (2 * (y + ya) + 1 < h ? w : 0);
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
