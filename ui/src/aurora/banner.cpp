// A banner is a "CBMD": where the scene ("CGFX", packed) that all languages share is, and where those with a language's
// own things are: its pictures, or a sign that stands in the same scene. A CGFX is a tree of objects that point to each
// other, each pointer counted from where it is written. Every read here says for itself whether it is inside the file: a
// damaged banner gives nothing or a piece, never a crash.
#include "banner.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <strings.h>
#include <thread>
#include "sprite.h"

namespace aurora {
namespace {

typedef std::vector<uint8_t> Bytes;

struct File
{
	const Bytes& b;
	bool has(size_t at, size_t n) const { return at <= b.size() && n <= b.size() - at; }
	uint32_t u32(size_t at) const { return has(at, 4) ? b[at] | b[at + 1] << 8 | b[at + 2] << 16 | (uint32_t)b[at + 3] << 24 : 0; }
	uint32_t u16(size_t at) const { return has(at, 2) ? b[at] | b[at + 1] << 8 : 0; }
	uint32_t u8(size_t at) const { return has(at, 1) ? b[at] : 0; }
	float f32(size_t at) const
	{
		const uint32_t v = u32(at);
		float f;
		memcpy(&f, &v, 4);
		return std::isfinite(f) && std::fabs(f) < 1e7f ? f : 0;
	}
	size_t to(size_t at) const	// what the pointer there points to; 0 for nothing
	{
		const uint32_t v = u32(at);
		const size_t p = (uint32_t)(at + v);
		return v && has(p, 4) ? p : 0;
	}
	bool is(size_t at, const char* four) const { return has(at, 4) && memcmp(&b[at], four, 4) == 0; }
	std::string text(size_t at) const
	{
		std::string s;
		for (; at && has(at, 1) && b[at] && s.size() < 128; at++) s += (char)b[at];
		return s;
	}
	// a dictionary's names and what they stand for
	std::vector<std::pair<std::string, size_t>> dict(size_t at) const
	{
		std::vector<std::pair<std::string, size_t>> out;
		if (!is(at, "DICT")) return out;
		const uint32_t n = std::min(u32(at + 8), 1024u);
		for (uint32_t i = 0; i < n; i++)
		{
			const size_t e = at + 0x1c + i * 16;
			if (const size_t thing = to(e + 12)) out.push_back({text(to(e + 8)), thing});
		}
		return out;
	}
	std::vector<size_t> list(size_t count) const	// a number, and a pointer to that many pointers
	{
		std::vector<size_t> out;
		const size_t table = to(count + 4);
		if (table) for (uint32_t i = 0, n = std::min(u32(count), 4096u); i < n; i++) if (const size_t p = to(table + i * 4)) out.push_back(p);
		return out;
	}
};

// Nintendo's LZ77, type 0x11
Bytes unpack(const Bytes& b, size_t at)
{
	Bytes out;
	File f{b};
	if (f.u8(at) != 0x11) return out;
	size_t size = f.u32(at) >> 8, p = at + 4;
	if (!size) { size = f.u32(p); p += 4; }
	if (!size || size > (4u << 20)) return out;
	out.reserve(size);
	while (out.size() < size && p < b.size())
	{
		const uint32_t flags = b[p++];
		for (int i = 7; i >= 0 && out.size() < size; i--)
		{
			if (!(flags >> i & 1)) { if (p >= b.size()) return Bytes(); out.push_back(b[p++]); continue; }
			const uint32_t a = f.u8(p), c = f.u8(p + 1), d = f.u8(p + 2), e = f.u8(p + 3);
			size_t n, back;
			if (a >> 4 == 0) { n = ((a & 15) << 4 | c >> 4) + 0x11; back = (c & 15) << 8 | d; p += 3; }
			else if (a >> 4 == 1) { n = ((a & 15) << 12 | c << 4 | d >> 4) + 0x111; back = (d & 15) << 8 | e; p += 4; }
			else { n = (a >> 4) + 1; back = (a & 15) << 8 | c; p += 2; }
			back++;
			if (back > out.size() || p > b.size()) return Bytes();
			for (; n && out.size() < size; n--) out.push_back(out[out.size() - back]);
		}
	}
	return out.size() == size ? out : Bytes();
}

// --- pictures --------------------------------------------------------------------------------------------------------

uint32_t rgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a) { return a << 24 | r << 16 | g << 8 | b; }
uint32_t wide(uint32_t v, int bits) { return v * 255 / ((1u << bits) - 1); }

// four by four points of an ETC1 picture
void etc1(uint64_t v, uint32_t* out)
{
	static const int steps[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
	const uint32_t hi = (uint32_t)(v >> 32), lo = (uint32_t)v;
	int base[2][3];
	for (int i = 0; i < 3; i++)
	{
		const int sh = 24 - i * 8;
		if (hi & 2)
		{
			const int one = hi >> (sh + 3) & 31, more = (int)(hi >> sh & 7), two = (one + (more > 3 ? more - 8 : more)) & 31;
			base[0][i] = one << 3 | one >> 2; base[1][i] = two << 3 | two >> 2;
		}
		else { base[0][i] = (int)(hi >> (sh + 4) & 15) * 17; base[1][i] = (int)(hi >> sh & 15) * 17; }
	}
	const int table[2] = {(int)(hi >> 5 & 7), (int)(hi >> 2 & 7)};
	for (int x = 0; x < 4; x++)
		for (int y = 0; y < 4; y++)
		{
			const int half = hi & 1 ? y >= 2 : x >= 2, i = x * 4 + y;
			int d = steps[table[half]][lo >> i & 1];
			if (lo >> (16 + i) & 1) d = -d;
			auto c = [&](int k) { return (uint32_t)std::max(0, std::min(255, base[half][k] + d)); };
			out[y * 4 + x] = rgba(c(0), c(1), c(2), 255);
		}
}

Picture texture(const File& f, size_t at)
{
	Picture out;
	if (!f.is(at + 4, "TXOB") || f.u32(at) != 0x20000011) return out;
	const uint32_t h = f.u32(at + 0x18), w = f.u32(at + 0x1c), kind = f.u32(at + 0x34);
	static const int bits[14] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
	const size_t data = f.to(at + 0x48);
	if (!data || kind > 13 || w < 8 || h < 8 || w > 1024 || h > 1024 || (w & 7) || (h & 7) || !f.has(data, (size_t)w * h * bits[kind] / 8)) return out;
	const uint8_t* p = &f.b[data];
	out.w = (int)w; out.h = (int)h;
	out.px.resize((size_t)w * h);
	for (uint32_t ty = 0; ty < h; ty += 8)
		for (uint32_t tx = 0; tx < w; tx += 8)
		{
			uint32_t* tile = &out.px[(size_t)ty * w + tx];
			if (kind >= 12)	// four blocks of four by four, in Z order too
			{
				for (int q = 0; q < 4; q++)
				{
					uint64_t alpha = ~0ull, v = 0;
					if (kind == 13) { alpha = 0; for (int i = 0; i < 8; i++) alpha |= (uint64_t)*p++ << (8 * i); }
					for (int i = 0; i < 8; i++) v |= (uint64_t)*p++ << (8 * i);
					uint32_t four[16];
					etc1(v, four);
					for (int i = 0; i < 16; i++)
					{
						const int x = i & 3, y = i >> 2;
						const uint32_t a = (uint32_t)(alpha >> ((x * 4 + y) * 4) & 15) * 17;
						tile[(size_t)((q >> 1) * 4 + y) * w + (q & 1) * 4 + x] = (four[i] & 0xffffff) | a << 24;
					}
				}
				continue;
			}
			for (int i = 0; i < 64; i++)
			{
				const int x = (i & 1) | (i >> 1 & 2) | (i >> 2 & 4), y = (i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4);
				uint32_t c = 0, v = 0;
				if (bits[kind] == 16) { v = p[0] | p[1] << 8; p += 2; }
				else if (bits[kind] == 8) v = *p++;
				else if (bits[kind] == 4) { v = i & 1 ? p[0] >> 4 : p[0] & 15; p += i & 1; }
				switch (kind)
				{
				case 0: c = rgba(p[3], p[2], p[1], p[0]); p += 4; break;
				case 1: c = rgba(p[2], p[1], p[0], 255); p += 3; break;
				case 2: c = rgba(wide(v >> 11, 5), wide(v >> 6 & 31, 5), wide(v >> 1 & 31, 5), v & 1 ? 255 : 0); break;
				case 3: c = rgba(wide(v >> 11, 5), wide(v >> 5 & 63, 6), wide(v & 31, 5), 255); break;
				case 4: c = rgba((v >> 12) * 17, (v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17); break;
				case 5: case 6: c = rgba(v >> 8, v >> 8, v >> 8, kind == 5 ? v & 255 : 255); break;
				case 7: c = rgba(v, v, v, 255); break;
				case 8: c = rgba(255, 255, 255, v); break;
				case 9: c = rgba((v >> 4) * 17, (v >> 4) * 17, (v >> 4) * 17, (v & 15) * 17); break;
				case 10: c = rgba(v * 17, v * 17, v * 17, 255); break;
				case 11: c = rgba(255, 255, 255, v * 17); break;
				}
				tile[(size_t)y * w + x] = c;
			}
		}
	return out;
}

// --- the scene -------------------------------------------------------------------------------------------------------

struct Matrix { float m[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; };	// three rows of four

Matrix operator*(const Matrix& a, const Matrix& b)
{
	Matrix o;
	for (int i = 0; i < 3; i++)
		for (int k = 0; k < 4; k++)
			o.m[i * 4 + k] = a.m[i * 4] * b.m[k] + a.m[i * 4 + 1] * b.m[4 + k] + a.m[i * 4 + 2] * b.m[8 + k] + (k == 3 ? a.m[i * 4 + 3] : 0);
	return o;
}

bool matrix(const File& f, size_t at, float* m)	// false: nothing is written there
{
	bool any = false;
	for (int i = 0; i < 12; i++) any = any || (i % 4 < 3 && f.f32(at + i * 4) != 0);
	if (any) for (int i = 0; i < 12; i++) m[i] = f.f32(at + i * 4);
	return any;
}

// what a file may ask for in all: more than any banner has, little enough for the menu
const size_t MOST_POINTS = 60000, MOST_CORNERS = 240000, MOST_KEYS = 60000, MOST_PIXELS = 4 << 20, MOST_STEPS = 1 << 20;

struct Reading	// one banner being read, from up to two scenes
{
	Banner& out;
	std::map<std::string, int> pictures, tables;
	std::map<std::string, Banner::Lamp> lamps;
	size_t points = 0, corners = 0, keys = 0, pixels = 0;
	size_t steps = 0;	// (what was looked at, also what led to nothing: a damaged file has endless lists of the same)
	mutable bool missing = false;	// a picture that something asks for isn't there
};

void color(const File& f, size_t at, float* c) { for (int i = 0; i < 4; i++) c[i] = (float)f.u8(at + (size_t)i) / 255; }
void three(const File& f, size_t at, float* v) { for (int i = 0; i < 3; i++) v[i] = f.f32(at + (size_t)i * 4); }

Banner::Material material(const File& f, size_t at, const std::string& name, const Reading& r)
{
	Banner::Material m;
	m.name = name;
	if (!f.is(at + 4, "MTOB")) return m;
	const uint32_t flags = f.u32(at + 0x18);
	m.lit = flags & 1; m.sky = flags & 0x10;
	color(f, at + 0xd4, m.glow); color(f, at + 0xd8, m.ambient); color(f, at + 0xdc, m.diffuse);
	color(f, at + 0xe0, m.shine[0]); color(f, at + 0xe4, m.shine[1]);
	for (int i = 0; i < 6; i++) color(f, at + 0xe8 + (size_t)i * 4, m.constants[i]);
	m.cull = (int)f.u32(at + 0x110);
	// where the pointers to the pictures' settings are: the first that leads to a reference to a picture
	size_t first = at + 0x274;
	auto leads = [&](size_t p) { const size_t mapper = f.to(p), ref = mapper ? f.to(mapper + 8) : 0; return ref && f.u32(ref) == 0x20000004 && f.u32(mapper) == 0x80000000; };
	if (!leads(first)) for (size_t p = at + 0x100; p < at + 0x400; p += 4) if (leads(p)) { first = p; break; }
	const size_t moves = first - 3 * 0x58;	// (three of them, right before the pointers)
	const uint32_t given = f.u32(moves - 4);
	for (int i = 0; i < 3; i++)
	{
		if (!leads(first + (size_t)i * 4)) continue;
		const size_t mapper = f.to(first + (size_t)i * 4);
		Banner::Map& map = m.maps[i];
		const auto pic = r.pictures.find(f.text(f.to(f.to(mapper + 8) + 0x18)));
		if (pic != r.pictures.end()) map.picture = pic->second; else r.missing = true;
		// what the graphics chip is told, a value and where it goes: 0x83 has how the picture goes on past its edge
		const size_t to = mapper + 0x10;
		for (int k = 0; k + 1 < 14;)
		{
			const uint32_t head = f.u32(to + (size_t)(k + 1) * 4), more = head >> 20 & 255;
			auto value = [&](uint32_t reg, uint32_t v) { if (reg == 0x83 || reg == 0x93 || reg == 0x9b) { map.wrapU = (int)(v >> 12 & 3); map.wrapV = (int)(v >> 8 & 3); } };
			value(head & 0xffff, f.u32(to + (size_t)k * 4));
			for (uint32_t n = 0; n < more && k + 2 + (int)n < 14; n++) value((head & 0xffff) + (head >> 31 ? n + 1 : 0), f.u32(to + (size_t)(k + 2 + (int)n) * 4));
			k += 2 + (int)more + (int)(more & 1);
		}
		// (a third picture without a place of its own lies where the second does)
		const size_t how = moves + (size_t)(given >= 1 && given <= 3 ? std::min(i, (int)given - 1) : i) * 0x58;
		map.from = (int)std::min(f.u32(how), 2u); map.how = (int)f.u32(how + 4); map.kind = (int)f.u32(how + 0xc);
		map.scale[0] = f.f32(how + 0x10); map.scale[1] = f.f32(how + 0x14); map.turn = f.f32(how + 0x18);
		map.move[0] = f.f32(how + 0x1c); map.move[1] = f.f32(how + 0x20);
		for (int k = 0; k < 8; k++) map.fixed[k] = f.f32(how + 0x28 + (size_t)k * 4);
	}
	// the steps the colour is put together in
	const size_t steps = f.to(first + 0x14);
	if (steps && f.has(steps, 0xe8))
	{
		for (int i = 0; i < 6; i++)
		{
			const size_t s = steps + 0x2c + (size_t)i * 0x1c;
			const uint32_t from = f.u32(s + 4), as = f.u32(s + 0xc), how = f.u32(s + 0x10), twice = f.u32(s + 0x18);
			Banner::Stage g;
			g.constant = (int)std::min(f.u32(s), 5u);
			for (int k = 0; k < 3; k++)
			{
				g.from[0][k] = from >> (4 * k) & 15; g.from[1][k] = from >> (16 + 4 * k) & 15;
				g.as[0][k] = as >> (4 * k) & 15; g.as[1][k] = as >> (12 + 4 * k) & 7;
			}
			g.how[0] = how & 15; g.how[1] = how >> 16 & 15; g.twice[0] = twice & 3; g.twice[1] = twice >> 16 & 3;
			m.stages.push_back(g);
		}
		const uint32_t test = f.u32(steps + 0xd4);
		if (test & 1) { const int over = (int)(test >> 8 & 255), kind = (int)(test >> 4 & 7); m.test = kind == 0 ? 256 : kind == 6 ? over + 1 : kind == 7 ? over : -1; }
		m.kept = f.u32(steps + 0xdc); m.keeps = f.u32(steps + 0xe4) >> 8 & 255;
		// the light's tables: which of them count, and the angle each is asked with
		const uint32_t uses = f.u32(steps + 0x10);
		m.sharp = uses & 1;
		if (const size_t list = f.to(steps + 0x28))
			for (int i = 3; i < 6; i++)
			{
				const size_t t = f.to(list + (size_t)i * 4), ref = t ? f.to(t + 8) : 0;
				if (!ref || (i < 5 && !(uses >> (i - 2) & 1)) || (i == 5 && !(f.u32(steps + 0x18) & 2))) continue;
				const auto found = r.tables.find(f.text(f.to(ref + 4)) + "/" + f.text(f.to(ref + 8)));
				if (found == r.tables.end()) continue;
				(i == 5 ? m.rim : m.tables[i - 3]) = found->second;
				(i == 5 ? m.rimAsks : m.asks[i - 3]) = (int)f.u32(t);
			}
	}
	m.lights = (int)f.u32(first + 0x24);
	return m;
}

Banner::Kind kindOf(const File& f, size_t at)	// how a material's colour meets what is there already
{
	if (!f.is(at + 4, "MTOB")) return Banner::Kind::Solid;
	const uint32_t layer = f.u32(at + 0x20), word = f.u32(at + 0x148), from = word >> 16 & 15, to = word >> 20 & 15;
	if (!f.u32(at + 0x12c)) return layer ? Banner::Kind::Clear : Banner::Kind::Solid;
	if ((word & 7) == 1 || (word & 7) == 2) return Banner::Kind::Dark;
	if (from == 1 && to == 0) return Banner::Kind::Solid;
	if ((from == 4 && to == 0) || (from == 0 && to == 2)) return Banner::Kind::Tint;
	return to == 1 ? Banner::Kind::Light : Banner::Kind::Clear;
}

struct Stream { uint32_t use = 0, format = 0, count = 0, step = 0; size_t data = 0, end = 0; float scale = 1; float fixed[4] = {0, 0, 0, 0}; bool always = false; };

int bytesOf(uint32_t format) { return format == 0x1406 || format == 0x140c ? 4 : format == 0x1402 || format == 0x1403 ? 2 : 1; }

bool get(const File& f, const Stream& s, uint32_t i, float* out)	// up to four numbers
{
	if (s.always) { for (int k = 0; k < 4; k++) out[k] = s.fixed[k]; return true; }
	const size_t at = s.data + (size_t)i * s.step, one = (size_t)bytesOf(s.format);
	if (at + one * s.count > s.end) return false;
	for (uint32_t k = 0; k < s.count && k < 4; k++)
	{
		const size_t p = at + k * one;
		float v = 0;
		switch (s.format)
		{
		case 0x1400: v = (float)(int8_t)f.u8(p); break;
		case 0x1401: v = (float)f.u8(p); break;
		case 0x1402: v = (float)(int16_t)f.u16(p); break;
		case 0x1403: v = (float)f.u16(p); break;
		case 0x1406: v = f.f32(p); break;
		}
		out[k] = v * s.scale;
	}
	return true;
}

std::vector<Stream> streams(const File& f, size_t shape)
{
	std::vector<Stream> out;
	auto attribute = [&](size_t a, size_t data, size_t size, uint32_t step)
	{
		Stream s;
		s.use = f.u32(a + 4); s.format = f.u32(a + 0x24); s.count = std::min(f.u32(a + 0x28), 4u); s.scale = f.f32(a + 0x2c);
		if (s.scale == 0) s.scale = 1;
		const uint32_t from = step ? f.u32(a + 0x30) : 0;
		s.step = step ? step : (uint32_t)bytesOf(s.format) * s.count;
		s.data = data + from; s.end = data + size;
		if (data && f.has(data, size) && s.step && from < size) out.push_back(s);
	};
	for (size_t v : f.list(shape + 0x38))
	{
		const uint32_t type = f.u32(v);
		if (type == 0x40000002) for (size_t a : f.list(v + 0x28)) attribute(a, f.to(v + 0x18), f.u32(v + 0x14), f.u32(v + 0x24));
		else if (type == 0x40000001) attribute(v, f.to(v + 0x18), f.u32(v + 0x14), 0);
		else if (type == 0x80000000)
		{
			Stream s;
			s.use = f.u32(v + 4); s.always = true; s.count = 4;
			const float scale = f.f32(v + 0x14);
			const size_t p = f.to(v + 0x1c);
			for (uint32_t k = 0; p && k < 4 && k < f.u32(v + 0x18); k++) s.fixed[k] = f.f32(p + k * 4) * (scale == 0 ? 1 : scale);
			out.push_back(s);
		}
	}
	return out;
}

void model(const File& f, size_t at, Reading& r)
{
	if (!f.is(at + 4, "CMDL")) return;
	Banner& out = r.out;
	// The bones. A model without any gets one for all of it; every bone without a parent hangs on where the model stands
	const int stands = (int)out.bones.size();
	{
		Banner::Bone b;
		three(f, at + 0x30, b.scale); three(f, at + 0x3c, b.turn); three(f, at + 0x48, b.move);
		if (b.scale[0] == 0 && b.scale[1] == 0 && b.scale[2] == 0) for (float& s : b.scale) s = 1;
		out.bones.push_back(b);
	}
	const int firstBone = (int)out.bones.size();
	if (f.u32(at) & 0x80)
		if (const size_t skeleton = f.to(at + 0xe0))
			for (const auto& e : f.dict(f.to(skeleton + 0x1c)))
			{
				const uint32_t id = f.u32(e.second + 8);
				if (id >= 256) continue;
				if (out.bones.size() <= (size_t)firstBone + id) out.bones.resize((size_t)firstBone + id + 1);
				Banner::Bone& b = out.bones[(size_t)firstBone + id];
				const uint32_t parent = f.u32(e.second + 0xc);
				b.name = e.first;
				b.parent = parent < 256 && parent != id ? firstBone + (int)parent : stands;
				b.alone = f.u32(e.second + 4) & 0x20;
				three(f, e.second + 0x20, b.scale); three(f, e.second + 0x2c, b.turn); three(f, e.second + 0x38, b.move);
				matrix(f, e.second + 0xa4, b.back);
			}
	const int bones = (int)out.bones.size() - firstBone;
	for (int i = firstBone; i < (int)out.bones.size(); i++) if (out.bones[(size_t)i].parent < 0 || out.bones[(size_t)i].parent >= (int)out.bones.size()) out.bones[(size_t)i].parent = stands;

	const int firstMaterial = (int)out.materials.size();
	std::vector<std::pair<Banner::Kind, uint32_t>> kinds;	// (and its layer)
	for (const auto& m : f.dict(f.to(at + 0xc0)))
	{
		out.materials.push_back(material(f, m.second, m.first, r));
		kinds.push_back({kindOf(f, m.second), std::min(f.u32(m.second + 0x20), 3u)});
	}
	const std::vector<size_t> shapes = f.list(at + 0xc4);
	for (size_t mesh : f.list(at + 0xb4))
	{
		const uint32_t which = f.u32(mesh + 0x18), of = f.u32(mesh + 0x1c);
		if (which >= shapes.size() || !(f.u8(mesh + 0x24) & 1) || out.parts.size() >= 512) continue;
		if ((r.steps += 256) > MOST_STEPS) return;
		const size_t shape = shapes[which];
		const std::vector<Stream> all = streams(f, shape);
		const Stream *place = nullptr, *way = nullptr, *color = nullptr, *uv[3] = {nullptr, nullptr, nullptr}, *bone = nullptr, *share = nullptr;
		for (const Stream& s : all)
			switch (s.use)
			{
			case 0: place = &s; break; case 1: way = &s; break; case 3: color = &s; break;
			case 4: case 5: case 6: uv[s.use - 4] = &s; break;
			case 7: bone = &s; break; case 8: share = &s; break;
			}
		if (!place || place->always) continue;
		const float shift[3] = {f.f32(shape + 0x20), f.f32(shape + 0x24), f.f32(shape + 0x28)};
		for (size_t sub : f.list(shape + 0x2c))
		{
			Banner::Part part;
			uint32_t layer = 0;
			if (of < kinds.size()) { part.material = firstMaterial + (int)of; part.kind = kinds[of].first; layer = kinds[of].second; }
			part.order = (int)(layer << 8 | f.u8(mesh + 0x25));
			part.colored = color; part.directed = way;
			if ((r.steps += 64) > MOST_STEPS) return;
			const uint32_t skin = f.u32(sub + 8), nbones = std::min(f.u32(sub), 64u);
			const size_t boneList = f.to(sub + 4);
			// (points of a smooth skin are written where they stand at rest; the others from their bone)
			for (uint32_t i = 0; boneList && i < nbones; i++) { const uint32_t id = f.u32(boneList + i * 4); part.holds.push_back({id < (uint32_t)bones ? firstBone + (int)id : stands, skin == 2}); }
			if (part.holds.empty()) part.holds.push_back({stands, false});
			std::map<uint32_t, int> have;
			auto point = [&](uint32_t i) -> int
			{
				const auto h = have.find(i);
				if (h != have.end()) return h->second;
				float p[4] = {0, 0, 0, 1}, n[4] = {0, 0, 1, 0}, c[4] = {1, 1, 1, 1}, b[4] = {0, 0, 0, 0}, s[4] = {1, 0, 0, 0};
				if (r.points >= MOST_POINTS || !get(f, *place, i, p)) return -1;
				if (way) get(f, *way, i, n);
				if (color) get(f, *color, i, c);
				if (bone) get(f, *bone, i, b);
				Banner::Point o = {};
				for (int k = 0; k < 3; k++)
				{
					float t[4] = {0, 0, 0, 0};
					if (uv[k]) get(f, *uv[k], i, t);
					o.uv[k][0] = t[0]; o.uv[k][1] = t[1];
					o.at[k] = p[k] + shift[k]; o.way[k] = n[k];
				}
				const int held = skin == 2 && bone ? (int)std::min(bone->count, 4u) : 1;
				float sum = 0;
				if (held > 1 && share)
				{
					s[0] = 0;
					get(f, *share, i, s);
					for (int k = 0; k < held; k++) sum += s[k] = std::max(0.f, k < (int)share->count || share->always ? s[k] : 0.f);
				}
				if (!(sum > 0)) { s[0] = sum = 1; s[1] = s[2] = s[3] = 0; }
				int left = 255;
				for (int k = 0; k < held; k++)
				{
					o.bone[k] = b[k] >= 0 && b[k] < (float)part.holds.size() ? (uint8_t)b[k] : 0;
					o.share[k] = (uint8_t)std::min(left, (int)std::lround(s[k] / sum * 255));
					left -= o.share[k];
				}
				o.share[0] = (uint8_t)(o.share[0] + left);
				auto part255 = [](float q) { return (uint32_t)(std::max(0.f, std::min(1.f, q)) * 255 + .5f); };
				o.color = rgba(part255(c[0]), part255(c[1]), part255(c[2]), color && !color->always && color->count < 4 ? 255 : part255(c[3]));
				part.points.push_back(o);
				r.points++;
				return have[i] = (int)part.points.size() - 1;
			};
			for (size_t face : f.list(sub + 0xc))
				for (size_t d : f.list(face))
				{
					const bool two = f.u32(d) & 2;	// (0x1401: bytes, 0x1403: two bytes)
					const uint32_t how = f.u8(d + 4), n = std::min(f.u32(d + 8), 1u << 20) / (two ? 2 : 1);
					const size_t data = f.to(d + 0xc);
					if ((r.steps += n + 16) > MOST_STEPS) return;
					if (!data || !f.has(data, (size_t)n * (two ? 2 : 1))) continue;
					auto index = [&](uint32_t i) { return point(two ? f.u16(data + i * 2) : f.u8(data + i)); };
					auto add = [&](int a, int b, int c)
					{
						if (a < 0 || b < 0 || c < 0 || a == b || b == c || a == c || r.corners >= MOST_CORNERS) return;
						part.corners.insert(part.corners.end(), {a, b, c});
						r.corners += 3;
					};
					if (how == 1) for (uint32_t i = 0; i + 2 < n; i++) i & 1 ? add(index(i + 1), index(i), index(i + 2)) : add(index(i), index(i + 1), index(i + 2));
					else if (how == 2) for (uint32_t i = 1; i + 1 < n; i++) add(index(0), index(i), index(i + 1));
					else for (uint32_t i = 0; i + 2 < n; i += 3) add(index(i), index(i + 1), index(i + 2));
				}
			if (!part.corners.empty()) out.parts.push_back(std::move(part));
		}
	}
}

// --- how it moves

int curve(const File& f, size_t at, Reading& r)	// -1: there is none
{
	if (!at || r.out.curves.size() >= 2048) return -1;
	Banner::Curve c;
	c.from = f.f32(at); c.to = f.f32(at + 4); c.again = f.u32(at + 8) & 0x100;
	const uint32_t n = std::min(f.u32(at + 0x10), 64u);
	for (uint32_t i = 0; i < n; i++)
	{
		const size_t p = f.to(at + 0x14 + i * 4);
		if (!p) continue;
		Banner::Piece piece;
		piece.from = f.f32(p); piece.to = f.f32(p + 4);
		const uint32_t flags = f.u32(p + 8), written = flags >> 5 & 7, keys = std::min(f.u32(p + 0xc), 4096u);
		piece.how = (int)(flags >> 2 & 7);
		if (flags & 1) { piece.how = 0; piece.keys.push_back({0, f.f32(p + 0xc), 0, 0}); }	// (the same all the time)
		else
		{
			// when, how much, and how steep before and after: four numbers, three when both are the same, two without
			const int step = written == 0 ? 4 : written == 3 ? 3 : written == 6 ? 2 : 0;
			if (!step || r.keys + keys > MOST_KEYS || !f.has(p + 0x14, (size_t)keys * (size_t)step * 4)) continue;
			for (uint32_t k = 0; k < keys; k++)
			{
				const size_t q = p + 0x14 + (size_t)k * (size_t)step * 4;
				const float in = step > 2 ? f.f32(q + 8) : 0;
				piece.keys.push_back({f.f32(q), f.f32(q + 4), in, step == 4 ? f.f32(q + 12) : in});
			}
		}
		r.keys += piece.keys.size();
		if (!piece.keys.empty()) c.pieces.push_back(std::move(piece));
	}
	if (c.pieces.empty()) return -1;
	r.out.curves.push_back(std::move(c));
	return (int)r.out.curves.size() - 1;
}

void track(const File& f, size_t at, bool always, int whose, int what, std::vector<Banner::Track>& to, Reading& r)
{
	if (always) { to.push_back({whose, what, -1, f.f32(at)}); return; }
	const int c = curve(f, f.to(at), r);
	if (c >= 0) to.push_back({whose, what, c, 0});
}

void skeleton(const File& f, size_t at, int firstBone, Reading& r)
{
	Banner::Motion m;
	m.length = f.f32(at + 0x14); m.loops = f.u32(at + 0x10) & 1;
	for (const auto& e : f.dict(f.to(at + 0x1c)))
	{
		int whose = -1;
		for (int i = firstBone; i < (int)r.out.bones.size(); i++) if (!r.out.bones[(size_t)i].name.empty() && r.out.bones[(size_t)i].name == e.first) { whose = i; break; }
		if (whose < 0) continue;
		const size_t p = e.second;
		const uint32_t flags = f.u32(p), kind = f.u32(p + 0x10);
		if (kind == 5)
			for (int i = 0; i < 10; i++)	// how large, how turned (four places, the last unused), where
			{
				if (i == 6 || flags >> (16 + i) & 1) continue;
				track(f, p + 0x14 + (size_t)i * 4, flags >> (6 + i) & 1, whose, i > 6 ? i - 1 : i, m.bones, r);
			}
		else if (kind == 8)	// worked out already, for every sixtieth of a second
			for (int i = 0; i < 3; i++)
			{
				const size_t v = f.to(p + 0x14 + (size_t)i * 4);
				if (!v) continue;
				Banner::Turns t{whose, i, {}};
				const size_t step = i ? 16 : 20;
				const size_t n = f.u32(v + 0xc) & 1 ? 1 : (size_t)std::max(0.f, std::min(3600.f, f.f32(v + 4) - f.f32(v))) + 1;
				if (!f.has(v + 0x10, n * step - 4) || r.keys + n > MOST_KEYS) continue;
				for (size_t k = 0; k < n; k++) { const size_t q = v + 0x10 + k * step; t.v.push_back({f.f32(q), f.f32(q + 4), f.f32(q + 8), i ? 0 : f.f32(q + 12)}); }
				r.keys += n;
				m.baked.push_back(std::move(t));
			}
	}
	if (m.length > 0 && (!m.bones.empty() || !m.baked.empty())) r.out.motions.push_back(std::move(m));
}

enum What { SCALE = 0, TURN = 2, MOVE = 3, MAP = 10, PICTURE = 30, COLOR = 40 };	// of a material: + 10 for each map; colours + 4 for each

void materials(const File& f, size_t at, int firstMaterial, Reading& r)
{
	Banner::Motion m;
	m.length = f.f32(at + 0x14); m.loops = f.u32(at + 0x10) & 1;
	for (const auto& e : f.dict(f.to(at + 0x1c)))
	{
		// Materials["name"].TextureCoordinators[0].Scale
		const std::string& n = e.first;
		const size_t open = n.find("[\""), shut = n.find("\"]");
		if (open == std::string::npos || shut == std::string::npos || shut < open) continue;
		const std::string name = n.substr(open + 2, shut - open - 2), rest = n.substr(shut + 2);
		int whose = -1;
		for (int i = firstMaterial; i < (int)r.out.materials.size(); i++) if (r.out.materials[(size_t)i].name == name) { whose = i; break; }
		if (whose < 0) continue;
		const size_t p = e.second, number = rest.find('[');
		const uint32_t flags = f.u32(p), kind = f.u32(p + 0x10);
		const int map = number != std::string::npos && number + 1 < rest.size() && rest[number + 1] >= '0' && rest[number + 1] <= '2' ? rest[number + 1] - '0' : 0;
		auto ends = [&](const char* s) { const size_t l = strlen(s); return rest.size() >= l && rest.compare(rest.size() - l, l, s) == 0; };
		int what = -1, count = 1;
		if (rest.compare(0, 8, ".Texture") == 0)
		{
			if (ends(".Scale")) { what = MAP * map + SCALE; count = 2; }
			else if (ends(".Rotate")) what = MAP * map + TURN;
			else if (ends(".Translate")) { what = MAP * map + MOVE; count = 2; }
			else if (ends(".Texture")) what = PICTURE + map;
			if (what >= 0 && what < PICTURE) r.out.materials[(size_t)whose].maps[map].moves = true;
		}
		else if (rest.compare(0, 14, ".MaterialColor") == 0)
		{
			static const char* const names[11] = {".Constant0", ".Constant1", ".Constant2", ".Constant3", ".Constant4", ".Constant5", ".Emission", ".Ambient", ".Diffuse", ".Specular0", ".Specular1"};
			for (int i = 0; i < 11; i++) if (ends(names[i])) { what = COLOR + 4 * i; count = 4; }
		}
		if (what < 0 || kind != (what >= COLOR ? 6u : what >= PICTURE ? 7u : count == 2 ? 3u : 0u)) continue;
		if (kind == 7)
		{
			std::vector<int> sheet;
			for (size_t ref : f.list(p + 0x18))
			{
				const auto pic = r.pictures.find(f.text(f.to(ref + 0x18)));
				sheet.push_back(pic == r.pictures.end() ? -1 : pic->second);
			}
			const int c = curve(f, f.to(p + 0x14), r);
			if (sheet.empty() || sheet.size() > 256 || c < 0 || r.out.sheets.size() >= 64) continue;
			m.materials.push_back({whose, what, c, (float)r.out.sheets.size()});
			r.out.sheets.push_back(std::move(sheet));
			continue;
		}
		for (int i = 0; i < count; i++) if (!(flags >> (count + i) & 1)) track(f, p + 0x14 + (size_t)i * 4, flags >> i & 1, whose, what + i, m.materials, r);
	}
	if (m.length > 0 && !m.materials.empty()) r.out.motions.push_back(std::move(m));
}

// --- the light

void light(const File& f, const std::pair<std::string, size_t>& e, Reading& r)
{
	const size_t p = e.second;
	Banner::Lamp l = {};
	auto put = [&](float* to, size_t at) { three(f, at, to); };
	if (!(f.u32(p + 0xb4) & 1)) return;
	switch (f.u32(p))
	{
	case 0x400000a2:
		l.kind = f.u32(p + 0xb8) ? 1 : 0;
		put(l.ambient, p + 0xbc); put(l.diffuse, p + 0xcc); put(l.shine[0], p + 0xdc); put(l.shine[1], p + 0xec);
		put(l.way, l.kind ? p + 0x48 : p + 0x10c);
		break;
	case 0x40000122:
		l.kind = 2; put(l.ground, p + 0xb8); put(l.diffuse, p + 0xc8); put(l.way, p + 0xd8); l.mix = f.f32(p + 0xe4);
		break;
	case 0x40000422:
		l.kind = 3; put(l.ambient, p + 0xb8);
		break;
	default: return;
	}
	r.lamps[e.first] = l;
}

// one of a table's numbers for each 256th: twelve bits, two to a command for the graphics chip and 126 after it
void table(const File& f, size_t at, const std::string& name, Reading& r)
{
	const size_t data = f.to(at + 0x10), size = std::min(f.u32(at + 0xc), 0x1000u);
	Banner::Table t;
	t.both = f.u32(at + 8) & 1;
	size_t n = 0;
	if (!data || !f.has(data, size) || r.out.tables.size() >= 64) return;
	for (size_t i = 0; i + 8 <= size;)
	{
		const uint32_t head = f.u32(data + i + 4), more = head >> 20 & 255, reg = head & 0xffff;
		if (reg >= 0x1c8 && reg <= 0x1cf)
			for (uint32_t k = 0; k <= more && n < 256; k++) t.v[n++] = (float)(f.u32(data + i + (k ? 4 + k * 4 : 0)) & 0xfff) / 4095;
		i += 8 + (more + (more & 1)) * 4;
	}
	if (n < 256) return;
	r.tables[name] = (int)r.out.tables.size();
	r.out.tables.push_back(t);
}

void lightsOf(const File& f, Reading& r)
{
	for (const auto& t : f.dict(f.to(0x1c + 8 * 2 + 4)))
		for (const auto& s : f.dict(f.to(t.second + 0x1c))) table(f, s.second, t.first + "/" + s.first, r);
	for (const auto& l : f.dict(f.to(0x1c + 8 * 6 + 4))) light(f, l, r);
	if (!r.out.lights.empty()) return;
	for (const auto& scene : f.dict(f.to(0x1c + 8 * 8 + 4)))
	{
		for (size_t set : f.list(scene.second + 0x20))
		{
			std::vector<Banner::Lamp> lamps;
			for (size_t ref : f.list(set + 4))
			{
				const auto l = r.lamps.find(f.text(f.to(ref + 4)));
				if (l != r.lamps.end() && lamps.size() < 8) lamps.push_back(l->second);
			}
			const size_t n = std::min(f.u32(set), 7u);
			if (r.out.lights.size() <= n) r.out.lights.resize(n + 1);
			r.out.lights[n] = lamps;
		}
		break;
	}
}

// for every square of 8x8 points: whether anything of it can be seen, or of the points round it
std::vector<uint8_t> there(const Picture& p)
{
	const int w = (p.w + 7) / 8, h = (p.h + 7) / 8;
	std::vector<uint8_t> out((size_t)w * h, 0);
	for (int y = 0; y < p.h; y++)
		for (int x = 0; x < p.w; x++)
			if (p.px[(size_t)y * p.w + x] >> 24)
				for (int j = std::max(0, y - 1) / 8; j <= std::min(p.h - 1, y + 1) / 8; j++)
					for (int i = std::max(0, x - 1) / 8; i <= std::min(p.w - 1, x + 1) / 8; i++) out[(size_t)j * w + i] = 1;
	return out;
}

void pictures(const File& f, Reading& r)
{
	for (const auto& t : f.dict(f.to(0x1c + 8 + 4)))
	{
		if (r.pictures.count(t.first)) continue;
		Picture p = texture(f, t.second);
		if (p.empty() || r.pixels + p.px.size() > MOST_PIXELS) continue;
		r.pixels += p.px.size();
		r.pictures[t.first] = (int)r.out.textures.size();
		// half the size, and again: far away or from the side a picture would flicker
		std::vector<Banner::Level> levels;
		levels.push_back({Picture(), there(p)});
		for (const Picture* from = &p; levels.size() < 6 && from->w >= 16 && from->h >= 16; from = &levels.back().p)
		{
			Picture half;
			half.w = from->w / 2; half.h = from->h / 2;
			half.px.resize((size_t)half.w * half.h);
			for (int y = 0; y < half.h; y++)
				for (int x = 0; x < half.w; x++)
				{
					const uint32_t *a = &from->px[(size_t)(2 * y) * from->w + 2 * x], *b = a + from->w;
					auto mean = [&](int sh) { return ((a[0] >> sh & 255) + (a[1] >> sh & 255) + (b[0] >> sh & 255) + (b[1] >> sh & 255) + 2) / 4 << sh; };
					half.px[(size_t)y * half.w + x] = mean(24) | mean(16) | mean(8) | mean(0);
				}
			std::vector<uint8_t> some = there(half);
			levels.push_back({std::move(half), std::move(some)});
		}
		r.out.textures.push_back(std::move(p));
		r.out.levels.push_back(std::move(levels));
	}
}

// --- where everything is at one moment -------------------------------------------------------------------------------

float valueOf(const Banner::Curve& c, float t)
{
	const float all = c.to - c.from;
	if (c.again && all > 0 && (t < c.from || t > c.to)) t = c.from + (t - c.from) - all * std::floor((t - c.from) / all);
	const Banner::Piece* p = &c.pieces.front();
	for (const Banner::Piece& q : c.pieces) if (t >= q.from) p = &q;
	t -= p->from;
	const std::vector<Banner::Key>& k = p->keys;
	size_t i = 0;
	for (size_t lo = 0, hi = k.size(); lo < hi;) { const size_t mid = (lo + hi) / 2; if (k[mid].at <= t) { i = mid; lo = mid + 1; } else hi = mid; }
	if (t <= k[i].at || i + 1 >= k.size() || p->how == 0) return k[i].value;
	const Banner::Key &a = k[i], &b = k[i + 1];
	const float d = b.at - a.at, x = d > 0 ? (t - a.at) / d : 1;
	if (p->how == 1) return a.value + (b.value - a.value) * x;
	const float y = x - 1;
	return a.value + (a.value - b.value) * (2 * x - 3) * x * x + (t - a.at) * y * (y * a.out + x * b.in);
}

float frameOf(const Banner::Motion& m, double seconds)
{
	const double t = std::max(0., seconds) * 60;
	return (float)(m.loops ? std::fmod(t, (double)m.length) : std::min(t, (double)m.length));
}

std::vector<Matrix> pose(const Banner& b, double seconds)
{
	std::vector<Banner::Bone> bones = b.bones;	// (their names are short or shared: this is nothing beside the painting)
	std::vector<const Banner::Turns*> turned(bones.size(), nullptr);
	std::vector<std::array<float, 4>> quaternion(bones.size());
	for (const Banner::Motion& m : b.motions)
	{
		const float t = frameOf(m, seconds);
		for (const Banner::Track& k : m.bones)
		{
			Banner::Bone& o = bones[(size_t)k.whose];
			(k.what < 3 ? o.scale : k.what < 6 ? o.turn : o.move)[k.what % 3] = k.curve < 0 ? k.value : valueOf(b.curves[(size_t)k.curve], t);
		}
		for (const Banner::Turns& k : m.baked)
		{
			const size_t i = std::min((size_t)t, k.v.size() - 1), j = std::min(i + 1, k.v.size() - 1);
			const float x = t - std::floor(t);
			// (the same turn can be written with either sign)
			const float side = !k.what && k.v[i][0] * k.v[j][0] + k.v[i][1] * k.v[j][1] + k.v[i][2] * k.v[j][2] + k.v[i][3] * k.v[j][3] < 0 ? -1.f : 1.f;
			std::array<float, 4> v;
			for (int n = 0; n < 4; n++) v[(size_t)n] = k.v[i][(size_t)n] * (1 - x) + k.v[j][(size_t)n] * side * x;
			if (k.what == 0) { turned[(size_t)k.bone] = &k; quaternion[(size_t)k.bone] = v; }
			else for (int n = 0; n < 3; n++) (k.what == 1 ? bones[(size_t)k.bone].move : bones[(size_t)k.bone].scale)[n] = v[(size_t)n];
		}
	}
	std::vector<Matrix> out(bones.size());
	std::vector<char> done(bones.size(), 0);
	std::vector<int> line;
	for (size_t i = 0; i < bones.size(); i++)
	{
		// (a parent first; one that is its own grandparent, in a damaged file, ends the line)
		line.clear();
		for (int at = (int)i; at >= 0 && !done[(size_t)at]; at = bones[(size_t)at].parent) { done[(size_t)at] = 1; line.push_back(at); }
		for (size_t n = line.size(); n--;)
		{
			const Banner::Bone& o = bones[(size_t)line[n]];
			Matrix m;
			if (turned[(size_t)line[n]])
			{
				const auto& q = quaternion[(size_t)line[n]];
				const float s = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3], k = s > 1e-9f ? 2 / s : 0, x = q[0], y = q[1], z = q[2], w = q[3];
				const float r[9] = {1 - k * (y * y + z * z), k * (x * y - z * w), k * (x * z + y * w), k * (x * y + z * w), 1 - k * (x * x + z * z), k * (y * z - x * w), k * (x * z - y * w), k * (y * z + x * w), 1 - k * (x * x + y * y)};
				for (int a = 0; a < 3; a++) for (int c = 0; c < 3; c++) m.m[a * 4 + c] = r[a * 3 + c];
			}
			else
			{
				const float cx = std::cos(o.turn[0]), sx = std::sin(o.turn[0]), cy = std::cos(o.turn[1]), sy = std::sin(o.turn[1]), cz = std::cos(o.turn[2]), sz = std::sin(o.turn[2]);
				const float r[9] = {cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx, sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx, -sy, cy * sx, cy * cx};
				for (int a = 0; a < 3; a++) for (int c = 0; c < 3; c++) m.m[a * 4 + c] = r[a * 3 + c];
			}
			for (int a = 0; a < 3; a++)
			{
				for (int c = 0; c < 3; c++) m.m[a * 4 + c] *= o.scale[c];
				if (o.alone && o.parent >= 0) { const float s = bones[(size_t)o.parent].scale[a]; if (std::fabs(s) > 1e-6f) for (int c = 0; c < 3; c++) m.m[a * 4 + c] /= s; }
				m.m[a * 4 + 3] = o.move[a];
			}
			out[(size_t)line[n]] = o.parent >= 0 ? out[(size_t)o.parent] * m : m;
		}
	}
	return out;
}

std::vector<Banner::Material> colours(const Banner& b, double seconds)
{
	std::vector<Banner::Material> out = b.materials;
	for (const Banner::Motion& m : b.motions)
	{
		const float t = frameOf(m, seconds);
		for (const Banner::Track& k : m.materials)
		{
			Banner::Material& o = out[(size_t)k.whose];
			const float v = k.curve < 0 ? k.value : valueOf(b.curves[(size_t)k.curve], t);
			if (k.what >= COLOR)
			{
				const int which = (k.what - COLOR) / 4;
				float* const to = which < 6 ? o.constants[which] : which == 6 ? o.glow : which == 7 ? o.ambient : which == 8 ? o.diffuse : o.shine[which - 9];
				to[k.what % 4] = v;
			}
			else if (k.what >= PICTURE)
			{
				const std::vector<int>& sheet = b.sheets[(size_t)k.value];
				o.maps[k.what - PICTURE].picture = sheet[(size_t)std::max(0.f, std::min((float)sheet.size() - 1, v + .5f))];
			}
			else
			{
				Banner::Map& map = o.maps[k.what / MAP];
				const int what = k.what % MAP;
				(what < TURN ? map.scale[what] : what == TURN ? map.turn : map.move[what - MOVE]) = v;
			}
		}
	}
	return out;
}

struct Stood { float x, y, z, nx, ny, nz; };

void stand(const Banner& b, const Banner::Part& part, const std::vector<Matrix>& bones, std::vector<Stood>& out)
{
	std::vector<Matrix> held;
	for (const Banner::Hold& h : part.holds)
	{
		Matrix m = bones[(size_t)h.bone];
		if (h.rest) { Matrix back; memcpy(back.m, b.bones[(size_t)h.bone].back, sizeof back.m); m = m * back; }
		held.push_back(m);
	}
	out.resize(part.points.size());
	for (size_t i = 0; i < part.points.size(); i++)
	{
		const Banner::Point& p = part.points[i];
		float v[6] = {0, 0, 0, 0, 0, 0};
		for (int k = 0; k < 4; k++)
		{
			if (!p.share[k]) continue;
			const float* m = held[p.bone[k]].m;
			const float s = p.share[k] == 255 ? 1 : p.share[k] / 255.f;
			for (int a = 0; a < 3; a++)
			{
				v[a] += s * (m[a * 4] * p.at[0] + m[a * 4 + 1] * p.at[1] + m[a * 4 + 2] * p.at[2] + m[a * 4 + 3]);
				v[3 + a] += s * (m[a * 4] * p.way[0] + m[a * 4 + 1] * p.way[1] + m[a * 4 + 2] * p.way[2]);
			}
		}
		for (float& q : v) if (!(std::fabs(q) < 1e6f)) q = 0;
		const float l = std::sqrt(v[3] * v[3] + v[4] * v[4] + v[5] * v[5]), k = l > 1e-9f ? 1 / l : 0;
		out[i] = {v[0], v[1], v[2], v[3] * k, v[4] * k, v[5] * k};
	}
}

struct View { float midX, midY, size; };	// what lies in the middle of the picture, and pixels for a step

// A look round all of it, before it is shown: a banner stands in the same place in front of the same eye on every
// console, 40 steps wide and 24 high. Most leave a wide edge, which our smaller picture has no room for: what can be seen
// of it at sixteen moments says how near it may come. What only flies past doesn't count.
void frame(Banner& b);

}

bool mayHaveBanner(const std::string& path)
{
	const size_t dot = path.rfind('.');
	const char* ext = dot == std::string::npos ? "" : path.c_str() + dot + 1;
	for (const char* e : {"cci", "3ds", "cxi", "zcci"}) if (!strcasecmp(ext, e)) return true;
	return false;
}

bool Banner::turns() const
{
	for (const Motion& m : motions) if (!m.bones.empty() || !m.baked.empty()) return true;
	return false;
}

namespace {

// own: the part for one language, or nothing
Banner scene(const Bytes& shared, const Bytes& own, bool& missing)
{
	Banner out;
	Reading r{out, {}, {}, {}};
	const File a{own}, b{shared};
	std::vector<const File*> scenes;
	for (const File* q : {&b, &a}) if (q->is(0, "CGFX") && q->is(0x14, "DATA")) scenes.push_back(q);
	for (size_t i = scenes.size(); i--;) pictures(*scenes[i], r);
	for (const File* q : scenes) lightsOf(*q, r);
	// (a sign of its own stands in the scene all share, and each moves as its own file says)
	for (const File* q : scenes)
	{
		const int bone = (int)out.bones.size(), look = (int)out.materials.size();
		for (const auto& m : q->dict(q->to(0x1c + 4))) model(*q, m.second, r);
		for (const auto& m : q->dict(q->to(0x1c + 8 * 9 + 4))) { skeleton(*q, m.second, bone, r); break; }
		for (const auto& m : q->dict(q->to(0x1c + 8 * 10 + 4))) { materials(*q, m.second, look, r); break; }
	}
	missing = r.missing || out.parts.empty();
	bool any = false;
	const std::vector<Matrix> bones = pose(out, 0);
	std::vector<Stood> at;
	std::vector<std::pair<int, float>> far;
	for (Banner::Part& p : out.parts)
	{
		stand(out, p, bones, at);
		float sum = 0;
		for (int i : p.corners)
		{
			const float v[3] = {at[(size_t)i].x, at[(size_t)i].y, at[(size_t)i].z};
			for (int k = 0; k < 3; k++) { out.low[k] = any ? std::min(out.low[k], v[k]) : v[k]; out.high[k] = any ? std::max(out.high[k], v[k]) : v[k]; }
			any = true;
			sum += v[2];
		}
		far.push_back({(int)far.size(), sum / (float)p.corners.size()});
	}
	if (out.high[0] - out.low[0] < 1e-4f && out.high[1] - out.low[1] < 1e-4f) { out.parts.clear(); return out; }
	// what can be seen through comes after what is behind it
	std::stable_sort(far.begin(), far.end(), [&](const std::pair<int, float>& x, const std::pair<int, float>& y)
	{
		const Banner::Part &p = out.parts[(size_t)x.first], &q = out.parts[(size_t)y.first];
		if (p.order != q.order) return p.order < q.order;
		return p.order >> 8 && std::floor(x.second * 4) < std::floor(y.second * 4);
	});
	std::vector<Banner::Part> sorted;
	for (const auto& i : far) sorted.push_back(std::move(out.parts[(size_t)i.first]));
	out.parts = std::move(sorted);
	frame(out);
	return out;
}

}

Banner parseBanner(const std::vector<uint8_t>& file)
{
	const File f{file};
	if (!f.is(0, "CBMD")) return Banner();
	const Bytes shared = unpack(file, f.u32(8));
	// What has words on it is kept for each language, a picture under the same name as the one all share. English is
	// Europe's or America's, or else what all share; another language only when something is missing without it
	bool missing = false;
	Bytes own;
	for (int i : {0, 9}) if (const uint32_t at = f.u32(0xc + (size_t)i * 4)) if ((own = unpack(file, at)).size()) break;
	Banner out = scene(shared, own, missing);
	if (missing && own.empty())
		for (int i = 0; i < 13; i++)
			if (const uint32_t at = f.u32(0xc + (size_t)i * 4))
				if ((own = unpack(file, at)).size()) { Banner other = scene(shared, own, missing); if (!missing || out.empty()) out = std::move(other); break; }
	return out;
}

Banner readBanner(const std::string& path)
{
	const std::vector<uint8_t> file = readExefs(path, "banner");
	return file.empty() ? Banner() : parseBanner(file);
}

// --- painting --------------------------------------------------------------------------------------------------------

namespace {

// A colour is four numbers of sixteen bits, counted together: blue, green, red, how solid (each 0 to 255). Pixels are
// worked out sixteen in a row, two at a time
typedef uint16_t Four __attribute__((vector_size(8)));
typedef uint16_t Eight __attribute__((vector_size(16)));
typedef uint8_t Packed __attribute__((vector_size(8)));
typedef uint8_t Pair __attribute__((vector_size(4)));
typedef int32_t Wide __attribute__((vector_size(16)));
const int ROW = 16;

inline Four all(int v) { const uint16_t q = (uint16_t)v; return Four{q, q, q, q}; }
inline Eight every(int v) { const uint16_t q = (uint16_t)v; return Eight{q, q, q, q, q, q, q, q}; }
inline Four open(uint32_t c) { Pair p; memcpy(&p, &c, 4); return __builtin_convertvector(p, Four); }
inline uint32_t shut(Four c) { const Pair p = __builtin_convertvector(c, Pair); uint32_t o; memcpy(&o, &p, 4); return o; }
inline Eight openTwo(const uint32_t* c) { Packed p; memcpy(&p, c, 8); return __builtin_convertvector(p, Eight); }
template <class V> inline V small(V a, V b) { const V m = (V)(a < b); return (a & m) | (b & ~m); }
template <class V> inline V large(V a, V b) { const V m = (V)(a > b); return (a & m) | (b & ~m); }
template <class V> inline V shared(V v) { v += 128; return (v + (v >> 8)) >> 8; }	// v / 255
template <class V> inline V times(V a, V b) { return shared(a * b); }

enum { PRIM, DIFFUSE, SHINE, T0, T1, T2, OUT, CONST = OUT + 6, REGS = CONST + 40 };

// One step of a material as it is worked out for every pixel: what is the same all over the part is done beforehand, and
// what makes no difference is left out
struct Step
{
	uint8_t arg[2][3], as[2][3], how[2], twice[2], to;	// as: 0 as it is, 1 what is left to 255, 2 one of the four for all, + which * 4
	bool one;	// colour and solidity are worked out in the same way
};

// gate: the picture without which there is nothing (-1: there isn't one)
struct Recipe { std::vector<Step> steps; Four reg[REGS]; int color = PRIM, solid = PRIM, gate = -1; uint32_t uses = 0; };

inline Four taken(const Four* reg, uint8_t from, uint8_t as)
{
	Four v = reg[from];
	if (as & 2) v = all(v[as >> 2]);
	return as & 1 ? 255 - v : v;
}

// what a step does with its two or three numbers
template <class V, class F> inline void mix(int how, V m, V half, F with)
{
	switch (how)
	{
	case 1: with([=](V a, V b, V) { return times(a, b); }); break;
	case 2: with([=](V a, V b, V) { return small<V>(a + b, m); }); break;
	case 3: with([=](V a, V b, V) { return small<V>(large<V>(a + b, half) - half, m); }); break;
	case 4: with([=](V a, V b, V c) { return shared<V>(a * c + b * (m - c)); }); break;
	case 5: with([=](V a, V b, V) { return large(a, b) - b; }); break;
	case 8: with([=](V a, V b, V c) { return small<V>(times(a, b) + c, m); }); break;
	case 9: with([=](V a, V b, V c) { return times(small<V>(a + b, m), c); }); break;
	default: with([=](V a, V, V) { return a; });
	}
}

inline Four mixed(int how, Four a, Four b, Four c)
{
	Four o = a;
	mix(how, all(255), all(128), [&](auto f) { o = f(a, b, c); });
	return o;
}

struct alignas(16) Row { Eight v[ROW / 2]; };

// one of a step's numbers for a row of pixels
inline const Row& taken(const Row* reg, uint8_t from, uint8_t as, Row& room, int n)
{
	if (!as) return reg[from];
	const Row& r = reg[from];
	const Eight turn = every(as & 1 ? 255 : 0);
	if (as & 2)
	{
		const int l = as >> 2;
		for (int i = 0; i < n; i++) { const Eight v = r.v[i]; const uint16_t a = v[l], b = v[4 + l]; room.v[i] = Eight{a, a, a, a, b, b, b, b} ^ turn; }
	}
	else for (int i = 0; i < n; i++) room.v[i] = r.v[i] ^ turn;
	return room;
}

inline void half(const Step& s, int h, const Row* reg, Row& to, int n)
{
	Row room[3];
	const Row &a = taken(reg, s.arg[h][0], s.as[h][0], room[0], n), &b = taken(reg, s.arg[h][1], s.as[h][1], room[1], n), &c = taken(reg, s.arg[h][2], s.as[h][2], room[2], n);
	const int more = s.twice[h];
	mix(s.how[h], every(255), every(128), [&](auto f)
	{
		if (more) for (int i = 0; i < n; i++) to.v[i] = small<Eight>(f(a.v[i], b.v[i], c.v[i]) << (uint16_t)more, every(255));
		else for (int i = 0; i < n; i++) to.v[i] = f(a.v[i], b.v[i], c.v[i]);
	});
}

inline void step(const Step& s, Row* reg, int n)	// n: pairs of pixels
{
	half(s, 0, reg, reg[s.to], n);
	if (s.one) return;
	const Eight solid = {0, 0, 0, 0xffff, 0, 0, 0, 0xffff};
	Row room;
	const Row* a = &room;
	if (!s.how[1] && !s.twice[1] && !s.as[1][0]) a = &reg[s.arg[1][0]]; else half(s, 1, reg, room, n);
	for (int i = 0; i < n; i++) reg[s.to].v[i] = (reg[s.to].v[i] & ~solid) | (a->v[i] & solid);
}

Four colorOf(const float* c)	// r g b a, 0 to 1
{
	auto n = [](float v) { return (uint16_t)std::lround(std::max(0.f, std::min(1.f, v)) * 255); };
	return Four{n(c[2]), n(c[1]), n(c[0]), n(c[3])};
}

// same: which of the points' colours (prim, diffuse, shine) are the same all over, and reg has them
Recipe recipe(const Banner::Material* m, const Four* same, const bool* isSame)
{
	static const int needs[16] = {1, 2, 2, 2, 3, 2, 1, 1, 3, 3, 1, 1, 1, 1, 1, 1};
	Recipe r;
	for (Four& v : r.reg) v = all(255);
	bool known[REGS] = {};
	for (int i = 0; i < 3; i++) { known[i] = isSame[i]; if (isSame[i]) r.reg[i] = same[i]; }
	int next = CONST;
	auto constant = [&](Four v) { if (next < REGS) { r.reg[next] = v; known[next] = true; return next++; } return REGS - 1; };
	if (!m || m->stages.empty())
	{
		// (no picture, or a file that doesn't say: the picture in the material's colour)
		if (m && m->maps[0].picture >= 0) { Step s = {{{T0, PRIM, PRIM}, {T0, PRIM, PRIM}}, {}, {1, 1}, {}, OUT, true}; r.steps.push_back(s); r.color = r.solid = OUT; r.uses = 1 << T0 | 1 << PRIM; }
		else r.uses = 1 << PRIM;
		return r;
	}
	// where the colour and the solidity of the step before are, and of the buffer (which is one step late)
	int prev[2] = {constant(all(0)), 0}, buffer[2], late[2];
	prev[1] = prev[0];
	buffer[0] = buffer[1] = late[0] = late[1] = constant(open(rgba(m->kept & 255, m->kept >> 8 & 255, m->kept >> 16 & 255, m->kept >> 24)));
	for (int i = 0; i < (int)m->stages.size() && i < 6; i++)
	{
		const Banner::Stage& g = m->stages[(size_t)i];
		Step s = {};
		s.to = (uint8_t)(OUT + i);
		const int fixed = constant(colorOf(m->constants[g.constant]));
		int out[2];
		bool plain[2];
		for (int half = 0; half < 2; half++)	// the colour, how solid
		{
			int how = g.how[half];
			if (how == 6 || how == 7 || how > 9) how = 0;	// (nothing here takes two directions together)
			bool sure = true;
			for (int k = 0; k < 3; k++)
			{
				auto place = [&](int from, int h) { return from < 3 ? from : from <= 5 ? (m->maps[from - 3].picture >= 0 ? from : constant(all(255))) : from == 13 ? buffer[h] : from == 14 ? fixed : from == 15 ? prev[h] : constant(all(0)); };
				if (k >= needs[how]) { s.arg[half][k] = (uint8_t)(CONST); continue; }
				const int as = g.as[half][k];
				int lane, h;	// which of the four; -1: all as they are
				if (half == 0) { lane = as < 2 ? -1 : as < 4 ? 3 : as < 6 ? 2 : as < 8 ? -1 : as < 10 ? 1 : as < 12 ? -1 : as < 14 ? 0 : -1; h = lane == 3; }
				else { lane = as < 2 ? -1 : as < 4 ? 2 : as < 6 ? 1 : 0; h = lane == -1; }
				s.arg[half][k] = (uint8_t)place(g.from[half][k], h);
				s.as[half][k] = (uint8_t)((lane < 0 ? 0 : 2 | lane << 2) | (as & 1));
				if (known[s.arg[half][k]] && s.as[half][k]) { s.arg[half][k] = (uint8_t)constant(taken(r.reg, s.arg[half][k], s.as[half][k])); s.as[half][k] = 0; }
				sure = sure && known[s.arg[half][k]];
			}
			// what a number that is known already makes of it
			auto is = [&](int k, int v) { if (!known[s.arg[half][k]]) return false; const Four q = r.reg[s.arg[half][k]]; return half ? q[3] == v : q[0] == v && q[1] == v && q[2] == v; };
			auto only = [&](int k) { s.arg[half][0] = s.arg[half][k]; s.as[half][0] = s.as[half][k]; how = 0; };
			auto swap = [&](int k, int n) { std::swap(s.arg[half][k], s.arg[half][n]); std::swap(s.as[half][k], s.as[half][n]); };
			if (!sure)
			{
				if (how == 9 && is(2, 255)) how = 2;
				if (how == 9 && (is(0, 0) || is(1, 0))) { if (is(0, 0)) swap(0, 1); swap(1, 2); how = 1; }
				if (how == 8 && (is(0, 0) || is(1, 0))) only(2);
				if (how == 8 && is(2, 0)) how = 1;
				if (how == 8 && is(0, 255)) { swap(0, 2); how = 2; }
				if (how == 8 && is(1, 255)) { swap(1, 2); how = 2; }
				if (how == 4 && is(2, 255)) only(0);
				if (how == 4 && is(2, 0)) only(1);
				if (how == 1 && is(0, 255)) only(1);
				if (how == 1 && is(1, 255)) only(0);
				if (how == 2 && is(0, 0)) only(1);
				if ((how == 2 || how == 5) && is(1, 0)) only(0);
				if (how == 1 && (is(0, 0) || is(1, 0))) { s.arg[half][0] = (uint8_t)constant(all(0)); s.as[half][0] = 0; how = 0; sure = true; }
			}
			s.how[half] = (uint8_t)how; s.twice[half] = g.twice[half];
			for (int k = needs[how]; k < 3; k++) { s.arg[half][k] = s.arg[half][0]; s.as[half][k] = 0; }
			plain[half] = how == 0 && !s.twice[half] && !s.as[half][0];
			if (sure)
			{
				Four v = mixed(how, taken(r.reg, s.arg[half][0], s.as[half][0]), taken(r.reg, s.arg[half][1], s.as[half][1]), taken(r.reg, s.arg[half][2], s.as[half][2]));
				if (s.twice[half]) v = small<Four>(v << s.twice[half], all(255));
				s.arg[half][0] = s.arg[half][1] = s.arg[half][2] = (uint8_t)constant(v); s.how[half] = 0; s.twice[half] = 0;
				for (uint8_t& a : s.as[half]) a = 0;
				plain[half] = true;
			}
			out[half] = plain[half] ? s.arg[half][0] : s.to;
		}
		if (!plain[0] || !plain[1])
		{
			s.one = !s.twice[0] && !s.twice[1] && s.how[0] == s.how[1] && !memcmp(s.arg[0], s.arg[1], 3) && !memcmp(s.as[0], s.as[1], 3);
			r.steps.push_back(s);
		}
		for (int half = 0; half < 2; half++)
		{
			buffer[half] = late[half];
			if (i < 4 && m->keeps >> (i + 4 * half) & 1) late[half] = out[half];
			prev[half] = out[half];
		}
	}
	r.color = prev[0]; r.solid = prev[1];
	// from the end: what nobody asks for isn't worked out
	uint64_t wanted = 1ull << r.color | 1ull << r.solid;
	for (size_t i = r.steps.size(); i--;)
	{
		const Step& s = r.steps[i];
		if (!(wanted >> s.to & 1)) { r.steps.erase(r.steps.begin() + (long)i); continue; }
		for (int half = 0; half < 2; half++) for (int k = 0; k < needs[s.how[half]]; k++) wanted |= 1ull << s.arg[half][k];
	}
	r.uses = (uint32_t)(wanted & 63);
	for (int at = r.solid, i = (int)r.steps.size(); at >= OUT && at < CONST;)	// (how solid it is, back to where that comes from)
	{
		while (i-- > 0 && r.steps[(size_t)i].to != at) {}
		if (i < 0) break;
		const Step& s = r.steps[(size_t)i];
		int from = -1;
		for (int k = 0; k < needs[s.how[1]] && s.how[1] < 2; k++) if (!s.as[1][k] && s.arg[1][k] >= T0 && s.arg[1][k] < CONST) { from = s.arg[1][k]; if (from <= T2) break; }
		if (from >= T0 && from <= T2) r.gate = from;
		if (from < OUT) break;
		at = from;
	}
	if (r.solid >= T0 && r.solid <= T2) r.gate = r.solid;
	for (int i = 0; i < 6; i++) if (known[i]) r.uses &= ~(1u << i);
	return r;
}

inline int around(int i, int n, int how)
{
	if ((unsigned)i < (unsigned)n) return i;
	if (how == 2) { i %= n; return i < 0 ? i + n : i; }
	if (how == 3) { i %= 2 * n; if (i < 0) i += 2 * n; return i < n ? i : 2 * n - 1 - i; }
	return how == 1 ? -1 : i < 0 ? 0 : n - 1;
}

// the colour between four points of a picture; x and y in 65536ths of a point
inline Four sample(const Picture& t, int32_t x, int32_t y, int wu, int wv)
{
	const int x0 = x >> 16, y0 = y >> 16;
	const uint16_t fx = (uint16_t)(x >> 8 & 255), fy = (uint16_t)(y >> 8 & 255);
	Eight a, b;	// (two points beside each other, and the two below)
	if ((unsigned)x0 < (unsigned)(t.w - 1) && (unsigned)y0 < (unsigned)(t.h - 1))
	{
		const uint32_t* p = &t.px[(size_t)y0 * (size_t)t.w + (size_t)x0];
		a = openTwo(p); b = openTwo(p + t.w);
	}
	else
	{
		const int xs[2] = {around(x0, t.w, wu), around(x0 + 1, t.w, wu)}, ys[2] = {around(y0, t.h, wv), around(y0 + 1, t.h, wv)};
		auto at = [&](int i, int j) { return xs[i] < 0 || ys[j] < 0 ? 0 : t.px[(size_t)ys[j] * (size_t)t.w + (size_t)xs[i]]; };
		const uint32_t four[4] = {at(0, 0), at(1, 0), at(0, 1), at(1, 1)};
		a = openTwo(four); b = openTwo(four + 2);
	}
	a = (a * (uint16_t)(256 - fy) + b * fy) >> 8;
	Four two[2];
	memcpy(two, &a, 16);
	return (two[0] * (uint16_t)(256 - fx) + two[1] * fx) >> 8;
}

float fall(const Banner& b, int table, float angle)	// what a table says of an angle's cosine
{
	if (table < 0) return 1;
	const Banner::Table& t = b.tables[(size_t)table];
	if (t.both)
	{
		const float x = std::min(255.f, std::fabs(angle) * 256);
		const int i = (int)x, j = std::min(255, i + 1);
		return t.v[(size_t)i] + (t.v[(size_t)j] - t.v[(size_t)i]) * (x - (float)i);
	}
	const int i = std::max(-128, std::min(127, (int)std::floor(angle * 128)));	// (the second half is for angles below nothing)
	return t.v[(size_t)(i & 255)];
}

struct Shades { float diffuse[4], shine[4], sky[3]; };

// The light on one point: seen from in front, as every banner is
Shades shades(const Banner& b, const Banner::Material& m, const Stood& p)
{
	Shades o = {{m.glow[0], m.glow[1], m.glow[2], 1}, {0, 0, 0, 1}, {1, 1, 1}};
	static const std::vector<Banner::Lamp> none;
	const std::vector<Banner::Lamp>& lamps = m.lights >= 0 && m.lights < (int)b.lights.size() ? b.lights[(size_t)m.lights] : b.lights.empty() ? none : b.lights[0];
	bool any = false;
	for (const Banner::Lamp& l : lamps)
	{
		if (l.kind == 2)
		{
			const float up = (p.nx * l.way[0] + p.ny * l.way[1] + p.nz * l.way[2] + 1) * .5f;
			for (int k = 0; k < 3; k++) o.sky[k] = l.ground[k] + (l.diffuse[k] - l.ground[k]) * up;
			continue;
		}
		if (l.kind == 3) { for (int k = 0; k < 3; k++) o.diffuse[k] += m.ambient[k] * l.ambient[k]; continue; }
		any = true;
		float x = -l.way[0], y = -l.way[1], z = -l.way[2];
		if (l.kind) { x = l.way[0] - p.x; y = l.way[1] - p.y; z = l.way[2] - p.z; }
		const float n = std::sqrt(x * x + y * y + z * z);
		if (n < 1e-6f) continue;
		x /= n; y /= n; z /= n;
		const float on = p.nx * x + p.ny * y + p.nz * z, h = std::sqrt(std::max(1e-9f, x * x + y * y + (z + 1) * (z + 1)));
		const float nh = (p.nx * x + p.ny * y + p.nz * (z + 1)) / h, vh = (z + 1) / h;
		auto angle = [&](int asks) { return asks == 0 ? nh : asks == 1 ? vh : asks == 2 ? p.nz : asks == 3 ? on : 0; };
		const float d = std::max(0.f, on);
		for (int k = 0; k < 3; k++) o.diffuse[k] += m.ambient[k] * l.ambient[k] + m.diffuse[k] * l.diffuse[k] * d;
		if (!m.sharp || on > 0)
			for (int i = 0; i < 2; i++)
			{
				const float f = fall(b, m.tables[i], angle(m.asks[i]));
				for (int k = 0; k < 3; k++) o.shine[k] += m.shine[i][k] * l.shine[i][k] * f;
			}
		if (m.rim >= 0) o.shine[3] = fall(b, m.rim, angle(m.rimAsks));
	}
	// (a banner without a light gets the menu's, from above on the left)
	if (!any) { const float d = .74f + .26f * std::max(0.f, p.nx * -.35f + p.ny * .55f + std::fabs(p.nz) * .76f); for (int k = 0; k < 3; k++) o.diffuse[k] += m.diffuse[k] * d; }
	return o;
}

struct Seen { float x, y, q, uv[3][2], c[3][4]; };	// q: one over how far; c: blue, red, green, solid (0 to 255) of prim, diffuse, shine

struct Sheet	// what is painted on
{
	int w, h;
	std::vector<uint32_t> px;
	std::vector<float> depth;
};

void triangle(Sheet& s, const Recipe& r, Row* reg, const Banner::Part& part, const Banner::Material* m, const Banner& b, const Seen& a, const Seen& c, const Seen& d, int top, int bottom, int64_t& left)
{
	const float area = (c.x - a.x) * (d.y - a.y) - (c.y - a.y) * (d.x - a.x);
	if (!(std::fabs(area) > .01f)) return;
	if (m && ((m->cull == 2 && area > 0) || (m->cull == 1 && area < 0))) return;
	const int W = s.w;
	const int x0 = std::max(0, (int)std::ceil(std::max(-1e6f, std::min({a.x, c.x, d.x})) - .5f)), x1 = std::min(W - 1, (int)std::floor(std::min(1e6f, std::max({a.x, c.x, d.x})) - .5f));
	const int y0 = std::max(top, (int)std::ceil(std::max(-1e6f, std::min({a.y, c.y, d.y})) - .5f)), y1 = std::min(bottom - 1, (int)std::floor(std::min(1e6f, std::max({a.y, c.y, d.y})) - .5f));
	if (x0 > x1 || y0 > y1) return;
	const float one = 1 / area, cx = (d.y - a.y) * one, cy = -(d.x - a.x) * one, dx = -(c.y - a.y) * one, dy = (c.x - a.x) * one;
	// the pictures, each in the size that has about a point for a pixel
	struct Lies { const Picture* t; const uint8_t* there; int wu, wv, reg; float u[3], v[3]; } lies[3];
	int nlies = 0;
	for (int i = 0; i < 3; i++)
	{
		if (!(r.uses >> (T0 + i) & 1) || !m) continue;
		const Banner::Map& map = m->maps[i];
		const size_t which = (size_t)map.picture;
		const Picture* t = &b.textures[which];
		const float ua = a.uv[i][0], va = a.uv[i][1], u1 = c.uv[i][0] - ua, v1 = c.uv[i][1] - va, u2 = d.uv[i][0] - ua, v2 = d.uv[i][1] - va;
		const float points = std::fabs(u1 * v2 - v1 * u2) * (float)t->w * (float)t->h * std::fabs(one);
		size_t level = 0;
		for (float p = points; p > 2.6f && level + 1 < b.levels[which].size(); p /= 4) level++;
		if (level) t = &b.levels[which][level].p;
		// (a picture that repeats is taken from near its start: the numbers stay small)
		const float ou = map.wrapU >= 2 ? 2 * std::floor(ua / 2) : 0, ov = map.wrapV >= 2 ? 2 * std::floor(va / 2) : 0;
		const float w = (float)t->w, h = (float)t->h;
		lies[nlies++] = {t, b.levels[which][level].there.data(), map.wrapU, map.wrapV, T0 + i, {(ua - ou) * w * a.q, (c.uv[i][0] - ou) * w * c.q, (d.uv[i][0] - ou) * w * d.q}, {(va - ov) * h * a.q, (c.uv[i][1] - ov) * h * c.q, (d.uv[i][1] - ov) * h * d.q}};
	}
	for (int i = 1; i < nlies; i++) if (lies[i].reg == r.gate) std::swap(lies[0], lies[i]);
	int colors[3], ncolors = 0;
	for (int i = 0; i < 3; i++) if (r.uses >> i & 1) colors[ncolors++] = i;
	const int test = m ? m->test : -1;
	const float dq = (c.q - a.q) * cx + (d.q - a.q) * dx;
	for (int y = y0; y <= y1; y++)
	{
		const float Y = y + .5f - a.y, wc0 = (x0 + .5f - a.x) * cx + Y * cy, wd0 = (x0 + .5f - a.x) * dx + Y * dy;
		float from = 0, to = (float)(x1 - x0);
		auto edge = [&](float v, float g) { if (std::fabs(g) < 1e-9f) { if (v < 0) to = -1; } else if (g > 0) from = std::max(from, -v / g); else to = std::min(to, -v / g); };
		edge(wc0, cx); edge(wd0, dx); edge(1 - wc0 - wd0, -cx - dx);
		int n = (int)std::ceil(from);
		const int last = (int)std::floor(to);
		while (n <= last)
		{
			// sixteen pixels in a straight line: only their ends are worked out with how far away they are
			const int end = std::min(last, n + 15), len = end - n;
			const float wc = wc0 + (float)n * cx, wd = wd0 + (float)n * dx, ec = wc0 + (float)end * cx, ed = wd0 + (float)end * dx;
			auto at = [&](const float* v, float p, float e) { return v[0] + (v[1] - v[0]) * p + (v[2] - v[0]) * e; };
			const float q = a.q + (c.q - a.q) * wc + (d.q - a.q) * wd;
			const float r0 = 1 / q, r1 = 1 / (a.q + (c.q - a.q) * ec + (d.q - a.q) * ed), by = len ? 1.f / (float)len : 0;
			int32_t u[3], v[3], du[3], dv[3];
			for (int i = 0; i < nlies; i++)
			{
				auto fixed = [](float p) { return (int32_t)(std::max(-8000.f, std::min(8000.f, p - .5f)) * 65536); };
				u[i] = fixed(at(lies[i].u, wc, wd) * r0); v[i] = fixed(at(lies[i].v, wc, wd) * r0);
				du[i] = (int32_t)((float)(fixed(at(lies[i].u, ec, ed) * r1) - u[i]) * by); dv[i] = (int32_t)((float)(fixed(at(lies[i].v, ec, ed) * r1) - v[i]) * by);
			}
			const size_t p = (size_t)y * (size_t)W + (size_t)(x0 + n);
			const float* const deep = &s.depth[p];
			// (what lies in the same plane as what is there already comes over it)
			float qs[ROW];
			int first = ROW, over = -1;
			for (int i = 0; i <= len; i++) { qs[i] = q + dq * (float)i; if (qs[i] >= deep[i] * .99995f) { over = i; if (first == ROW) first = i; } }
			n = end + 1;
			if ((left -= len + 1) < 0) return;
			if (over < 0) continue;
			if (nlies && lies[0].reg == r.gate && part.kind != Banner::Kind::Solid)
			{
				// (a row that lies where the picture has nothing, as most of a sign's edge)
				const Lies& l = lies[0];
				const int far = l.t->w, deepest = l.t->h, across = (far + 7) / 8;
				const int xa = std::min(u[0], u[0] + du[0] * len) >> 16, xb = (std::max(u[0], u[0] + du[0] * len) >> 16) + 1, ya = std::min(v[0], v[0] + dv[0] * len) >> 16, yb = (std::max(v[0], v[0] + dv[0] * len) >> 16) + 1;
				if (xa >= 0 && ya >= 0 && xb < far && yb < deepest && (xb / 8 - xa / 8 + 1) * (yb / 8 - ya / 8 + 1) <= 8)
				{
					uint8_t any = 0;
					for (int j = ya / 8; j <= yb / 8; j++) for (int i = xa / 8; i <= xb / 8; i++) any |= l.there[j * across + i];
					if (!any) continue;
				}
			}
			const int pairs = over / 2 + 1;
			bool there = true;
			for (int j = 0; j < nlies && there; j++)
			{
				Four* const to = (Four*)&reg[lies[j].reg];
				int32_t x = u[j] + du[j] * first, z = v[j] + dv[j] * first;
				for (int i = first; i <= over; i++, x += du[j], z += dv[j]) to[i] = sample(*lies[j].t, x, z, lies[j].wu, lies[j].wv);
				if (lies[j].reg == r.gate) { uint16_t any = 0; for (int i = first; i <= over; i++) any |= to[i][3]; there = any || part.kind == Banner::Kind::Solid; }
			}
			if (!there) continue;
			for (int j = 0; j < ncolors; j++)
			{
				Wide k, dk;
				for (int l = 0; l < 4; l++)
				{
					const float c3[3] = {a.c[colors[j]][l], c.c[colors[j]][l], d.c[colors[j]][l]};
					auto fixed = [&](float x, float z) { return (int32_t)(std::max(0.f, std::min(255.f, at(c3, x, z))) * 65536); };
					k[l] = fixed(wc, wd);
					dk[l] = (int32_t)((float)(fixed(ec, ed) - k[l]) * by);
				}
				Four* const to = (Four*)&reg[colors[j]];
				for (int i = 0; i <= over; i++, k += dk) to[i] = __builtin_convertvector(k >> 16, Four);
			}
			for (const Step& t : r.steps) step(t, reg, pairs);
			const Four *const col = (const Four*)&reg[r.color], *const sol = (const Four*)&reg[r.solid];
			uint32_t* const o = &s.px[p];
			float* const z = &s.depth[p];
			for (int i = first; i <= over; i++)
			{
				const int solid = sol[i][3];
				if (!(qs[i] >= z[i] * .99995f) || solid < test) continue;
				if (part.kind == Banner::Kind::Solid) { o[i] = shut(col[i]) | 0xff000000u; z[i] = qs[i]; continue; }
				if (!solid) continue;
				if (part.kind == Banner::Kind::Clear)
				{
					if (solid > 127) z[i] = qs[i];
					if (solid == 255) { o[i] = shut(col[i]) | 0xff000000u; continue; }
					Four c4 = col[i];
					c4[3] = 255;
					o[i] = shut(shared<Four>(c4 * all(solid) + open(o[i]) * all(255 - solid)));
					continue;
				}
				const Four was = open(o[i]);
				Four to = times(col[i], all(solid));
				const int most = std::max(to[0], std::max(to[1], to[2]));
				if (part.kind == Banner::Kind::Light) { to = small<Four>(was + to, all(255)); to[3] = (uint16_t)std::max<int>(was[3], most); }
				else if (part.kind == Banner::Kind::Dark)	// (what shows through the picture gets darker too)
				{
					to = large(was, to) - to;
					to[3] = (uint16_t)(255 - (255 - was[3]) * (255 - most) / 255);
				}
				else
				{
					to = times(was, col[i]);
					to[3] = (uint16_t)(255 - (255 - was[3]) * ((col[i][0] + 5 * col[i][1] + 2 * col[i][2]) / 8) / 255);
				}
				o[i] = shut(to);
			}
		}
	}
}

// how often a picture may be painted over in all, some ten times what any banner needs: a damaged file can ask for it a
// hundred thousand times
const int MOST_LAYERS = 60;

void paint(const Banner& b, Sheet& s, const View& view, double seconds, float sway, int hands)
{
	const std::vector<Matrix> bones = pose(b, seconds);
	const std::vector<Banner::Material> looks = colours(b, seconds);
	const float cs = std::cos(sway), sn = std::sin(sway), mz = (b.low[2] + b.high[2]) / 2;
	std::vector<Stood> at;
	struct Ready { const Banner::Part* part; const Banner::Material* look; Recipe recipe; std::vector<Seen> seen; };
	std::vector<Ready> ready;
	for (const Banner::Part& part : b.parts)
	{
		const Banner::Material* m = part.material >= 0 && part.material < (int)looks.size() ? &looks[(size_t)part.material] : nullptr;
		stand(b, part, bones, at);
		std::vector<Seen> seen(at.size());
		// where each picture lies on it
		float lie[3][8];
		for (int i = 0; m && i < 3; i++)
		{
			const Banner::Map& map = m->maps[i];
			float* o = lie[i];
			memcpy(o, map.fixed, sizeof map.fixed);
			bool any = false;
			for (int k = 0; k < 8; k++) any = any || o[k] != 0;
			if (any && !map.moves) continue;
			const float c = std::cos(map.turn), n = std::sin(map.turn), su = map.scale[0], sv = map.scale[1], tu = map.move[0], tv = map.move[1];
			o[2] = o[6] = 0;
			if (map.kind == 2)
			{
				o[0] = su * c; o[1] = -su * n; o[3] = su * (-c * (tu + .5f) - n * (tv - .5f)) + .5f;
				o[4] = sv * n; o[5] = sv * c; o[7] = sv * (-n * (tu + .5f) + c * (tv - .5f)) + .5f;
			}
			else
			{
				o[0] = su * c; o[1] = -su * n; o[3] = su * (.5f * n - .5f * c + .5f - tu);
				o[4] = sv * n; o[5] = sv * c; o[7] = sv * (-.5f * n - .5f * c + .5f - tv);
			}
		}
		const bool lit = m && m->lit, sky = m && m->sky;
		float low[3][4], high[3][4];
		for (auto& v : low) for (float& x : v) x = 255;
		for (auto& v : high) for (float& x : v) x = 0;
		for (size_t i = 0; i < at.size(); i++)
		{
			const Banner::Point& p = part.points[i];
			Stood w = at[i];
			if (sway != 0)
			{
				const float z = w.z - mz, nx = w.nx;
				at[i].x = w.x * cs + z * sn; at[i].z = z * cs - w.x * sn + mz;
				w = at[i];
				w.nx = nx * cs + at[i].nz * sn; w.nz = at[i].nz * cs - nx * sn;
			}
			const float q = b.far / std::max(b.far * .05f, b.far - w.z);
			Seen& o = seen[i];
			o.x = (float)s.w / 2 + (w.x * q - view.midX) * view.size; o.y = (float)s.h / 2 - ((w.y - 1) * q + 1 - view.midY) * view.size; o.q = q;
			for (int k = 0; m && k < 3; k++)
			{
				const Banner::Map& map = m->maps[k];
				if (map.picture < 0) continue;
				const float u = map.how == 2 ? .5f + .5f * w.nx : p.uv[map.from][0], v = map.how == 2 ? .5f + .5f * w.ny : p.uv[map.from][1];
				const float x = lie[k][0] * u + lie[k][1] * v + lie[k][3], y = 1 - (lie[k][4] * u + lie[k][5] * v + lie[k][7]);
				o.uv[k][0] = std::fabs(x) < 1e4f ? x : 0; o.uv[k][1] = std::fabs(y) < 1e4f ? y : 0;
			}
			const Shades l = lit || sky ? shades(b, *m, w) : Shades{{0, 0, 0, 1}, {0, 0, 0, 1}, {1, 1, 1}};
			const float own[4] = {(float)(p.color >> 16 & 255), (float)(p.color >> 8 & 255), (float)(p.color & 255), (float)(p.color >> 24)};
			float prim[4];
			for (int k = 0; k < 4; k++) prim[k] = part.colored ? own[k] * (k == 3 && m ? m->diffuse[3] : 1) : m ? m->diffuse[k] * 255 : 255;
			if (sky) for (int k = 0; k < 3; k++) prim[k] *= l.sky[k];
			static const int lane[4] = {2, 1, 0, 3};
			for (int k = 0; k < 4; k++) { o.c[0][lane[k]] = prim[k]; o.c[1][lane[k]] = std::min(1.f, l.diffuse[k]) * 255; o.c[2][lane[k]] = std::min(1.f, l.shine[k]) * 255; }
			for (int c = 0; c < 3; c++) for (int k = 0; k < 4; k++) { low[c][k] = std::min(low[c][k], o.c[c][k]); high[c][k] = std::max(high[c][k], o.c[c][k]); }
		}
		Four same[3];
		bool isSame[3];
		for (int c = 0; c < 3; c++)
		{
			isSame[c] = true;
			for (int k = 0; k < 4; k++) { isSame[c] = isSame[c] && high[c][k] - low[c][k] < 1; same[c][k] = (uint16_t)std::lround(std::max(0.f, std::min(255.f, (low[c][k] + high[c][k]) / 2))); }
		}
		Recipe r = recipe(m, same, isSame);
		if (r.solid >= CONST || (r.solid < 3 && isSame[r.solid]))	// seen through altogether: not there
		{
			const int solid = r.reg[r.solid][3];
			if ((!solid && part.kind != Banner::Kind::Solid && part.kind != Banner::Kind::Tint) || solid < (m ? m->test : -1)) continue;
		}
		ready.push_back({&part, m, std::move(r), std::move(seen)});
	}
	// each hand has its own rows of the picture
	auto rows = [&](int top, int bottom)
	{
		std::vector<Row> reg(REGS);
		int64_t left = (int64_t)s.w * (bottom - top) * MOST_LAYERS;
		for (const Ready& p : ready)
		{
			for (int i = 0; i < REGS; i++) if (i < OUT || i >= CONST) for (int k = 0; k < ROW; k++) ((Four*)&reg[(size_t)i])[k] = p.recipe.reg[i];
			const std::vector<int>& c = p.part->corners;
			for (size_t i = 0; i + 2 < c.size() && left >= 0; i += 3) triangle(s, p.recipe, reg.data(), *p.part, p.look, b, p.seen[(size_t)c[i]], p.seen[(size_t)c[i + 1]], p.seen[(size_t)c[i + 2]], top, bottom, left);
		}
	};
	std::vector<std::thread> others;
	hands = std::max(1, std::min(hands, 8));
	for (int i = 1; i < hands; i++) others.emplace_back(rows, s.h * i / hands, s.h * (i + 1) / hands);
	rows(0, s.h / hands);
	for (std::thread& t : others) t.join();
}

void frame(Banner& b)
{
	const float sx = b.high[0] - b.low[0], sy = b.high[1] - b.low[1], big = std::max(sx, std::max(sy, b.high[2] - b.low[2]));
	// (one that isn't made for that place, far too small or too large, is looked at from where it fits)
	const bool usual = big > 6 && big < 400;
	float midX = 0, midY = 1, wide = 40, tall = 24;
	if (!usual) { b.far = big * 2; midX = (b.low[0] + b.high[0]) / 2; midY = (b.low[1] + b.high[1]) / 2; tall = std::max(sy, sx * .6f) * 1.3f; wide = tall / .6f; }
	const int W = 100, H = 60, TIMES = 16;
	Sheet s{W, H, {}, {}};
	std::vector<uint8_t> often((size_t)W * H, 0);
	float length = 0;
	for (const Banner::Motion& m : b.motions) length = std::max(length, m.length / 60);
	const int times = b.moves() ? TIMES : 1;
	for (int i = 0; i < times; i++)
	{
		s.px.assign((size_t)W * H, 0); s.depth.assign((size_t)W * H, 0);
		paint(b, s, View{midX, midY, W / wide}, length * i / (float)times, 0, 1);
		for (size_t p = 0; p < s.px.size(); p++) often[p] = (uint8_t)(often[p] + (s.px[p] >> 24 > 50));
	}
	int x0 = W, x1 = -1, y0 = H, y1 = -1;
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (often[(size_t)y * W + x] * 3 >= times) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
	b.midX = midX; b.midY = midY; b.wide = wide; b.tall = tall;
	if (x1 < 0) return;
	const float step = wide / W, room = 1.08f;
	b.midX = midX + ((float)(x0 + x1 + 1) / 2 - W / 2.f) * step; b.midY = midY - ((float)(y0 + y1 + 1) / 2 - H / 2.f) * step;
	b.wide = (float)(x1 + 1 - x0) * step * room; b.tall = (float)(y1 + 1 - y0) * step * room;
}

}

Sprite paintBanner(const Banner& b, int w, int h, double seconds, float detail, int hands)
{
	Sprite out(w, h);
	if (b.empty() || w < 8 || h < 8) return out;
	const bool fine = detail >= 2, less = detail < .99f;
	const int W = fine ? w * 2 : less ? std::max(8, (int)((float)w * detail)) : w, H = fine ? h * 2 : less ? std::max(8, (int)((float)h * detail)) : h;
	Sheet s{W, H, std::vector<uint32_t>((size_t)W * H, 0), std::vector<float>((size_t)W * H, 0)};
	const float size = std::min((float)W / std::max(1e-3f, b.wide), (float)H / std::max(1e-3f, b.tall));
	// what doesn't move by itself sways, slowly
	const float sway = b.turns() ? 0 : .2f * std::sin((float)std::fmod(seconds, 7.) / 7 * 6.2831853f);
	paint(b, s, View{b.midX, b.midY, size}, seconds, sway, hands);
	// what reaches past the edge of the picture goes softly, not as if cut off
	const int soft = std::max(2, H / 16);
	auto fade = [&](uint32_t& c, int n) { if (c) c = shut(times(open(c), all(255 * n / (soft + 1)))); };
	for (int i = 0; i < soft; i++)
	{
		for (int x = 0; x < W; x++) { fade(s.px[(size_t)i * W + x], i + 1); fade(s.px[(size_t)(H - 1 - i) * W + x], i + 1); }
		for (int y = 0; y < H; y++) { fade(s.px[(size_t)y * W + i], i + 1); fade(s.px[(size_t)y * W + W - 1 - i], i + 1); }
	}
	if (fine)
		for (int y = 0; y < h; y++)
		{
			const uint32_t *p = &s.px[(size_t)(2 * y) * W], *q = p + W;
			for (int x = 0; x < w; x++, p += 2, q += 2)
			{
				auto mean = [&](int sh) { return (((p[0] >> sh & 255) + (p[1] >> sh & 255) + (q[0] >> sh & 255) + (q[1] >> sh & 255) + 2) / 4) << sh; };
				out.px[(size_t)y * w + x] = mean(24) | mean(16) | mean(8) | mean(0);
			}
		}
	else if (!less) out.px = std::move(s.px);
	else
	{
		// enlarged: each row is made from the two nearest, and then each point of it from two
		std::vector<Eight> line((size_t)W / 2 + 2, every(0));
		std::vector<std::pair<int, uint16_t>> where((size_t)w);
		auto place = [](int i, int from, int to) { const int at = std::max(0, std::min((from - 1) * 256, (int)((2 * (int64_t)i + 1) * from * 128 / to) - 128)); return std::pair<int, uint16_t>(at >> 8, (uint16_t)(at & 255)); };
		for (int x = 0; x < w; x++) where[(size_t)x] = place(x, W, w);
		for (int y = 0; y < h; y++)
		{
			const auto r = place(y, H, h);
			const uint32_t *p = &s.px[(size_t)r.first * W], *q = r.first + 1 < H ? p + W : p;
			uint32_t any = 0;
			for (int x = 0; x < W; x++) any |= p[x] | q[x];
			if (!any) continue;
			for (int x = 0; x + 1 < W; x += 2) line[(size_t)x / 2] = (openTwo(p + x) * (uint16_t)(256 - r.second) + openTwo(q + x) * r.second) >> 8;
			Four* const l = (Four*)line.data();
			if (W & 1) l[W - 1] = (open(p[W - 1]) * (uint16_t)(256 - r.second) + open(q[W - 1]) * r.second) >> 8;
			l[W] = l[W - 1];
			uint32_t* const o = &out.px[(size_t)y * w];
			for (int x = 0; x < w; x++) { const Four *c = l + where[(size_t)x].first; const uint16_t f = where[(size_t)x].second; o[x] = shut((c[0] * (uint16_t)(256 - f) + c[1] * f) >> 8); }
		}
	}
	return out;
}

}
