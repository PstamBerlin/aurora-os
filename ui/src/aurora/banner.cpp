// A banner is a "CBMD": where the scene ("CGFX", packed) that all languages share is, and where those with a language's
// own pictures are. A CGFX is a tree of objects that point to each other, each pointer counted from where it is written.
// Every read here says for itself whether it is inside the file: a damaged banner gives nothing or a piece, never a crash.
#include "banner.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <strings.h>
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

Matrix matrix(const File& f, size_t at)
{
	Matrix o;
	bool any = false;
	for (int i = 0; i < 12; i++) any = any || (i % 4 < 3 && f.f32(at + i * 4) != 0);
	if (any) for (int i = 0; i < 12; i++) o.m[i] = f.f32(at + i * 4);
	return o;
}

void turned(const Matrix& a, float* p, bool place)
{
	const float x = p[0], y = p[1], z = p[2];
	for (int i = 0; i < 3; i++) p[i] = a.m[i * 4] * x + a.m[i * 4 + 1] * y + a.m[i * 4 + 2] * z + (place ? a.m[i * 4 + 3] : 0);
}

struct Material
{
	std::string texture;
	float scaleU = 1, scaleV = 1, turn = 0, moveU = 0, moveV = 0;
	int wrapU = 2, wrapV = 2;
	uint32_t color = 0xffffffff;
	uint32_t clear = 0;	// 0 solid, 1 see-through, 2 darkens, 3 brightens
};

Material material(const File& f, size_t at)
{
	Material m;
	if (!f.is(at + 4, "MTOB")) return m;
	m.clear = f.u32(at + 0x20);
	const uint32_t c = f.u32(at + 0xdc);
	if (c) m.color = rgba(c & 255, c >> 8 & 255, c >> 16 & 255, c >> 24);
	// The pointer to the first picture's settings lies behind parts whose length differs from version to version: it is
	// the first that leads to a reference to a picture
	for (size_t p = at + 0x100; p < at + 0x400; p += 4)
	{
		const size_t mapper = f.to(p), ref = mapper ? f.to(mapper + 8) : 0;
		if (!ref || f.u32(ref) != 0x20000004 || f.u32(mapper) != 0x80000000) continue;
		m.texture = f.text(f.to(ref + 0x18));
		// what the graphics chip is told, a value and where it goes: 0x83 has how the picture goes on past its edge
		const size_t to = mapper + 0x10;
		for (int i = 0; i + 1 < 14;)
		{
			const uint32_t head = f.u32(to + (size_t)(i + 1) * 4), more = head >> 20 & 255;
			auto value = [&](uint32_t reg, uint32_t v) { if (reg == 0x83 || reg == 0x93 || reg == 0x9b) { m.wrapU = (int)(v >> 12 & 3); m.wrapV = (int)(v >> 8 & 3); } };
			value(head & 0xffff, f.u32(to + (size_t)i * 4));
			for (uint32_t k = 0; k < more && i + 2 + (int)k < 14; k++) value((head & 0xffff) + (head >> 31 ? k + 1 : 0), f.u32(to + (size_t)(i + 2 + (int)k) * 4));
			i += 2 + (int)more + (int)(more & 1);
		}
		const size_t how = p - 3 * 0x58;	// (three of them, right before the pointers)
		const float su = f.f32(how + 0x10), sv = f.f32(how + 0x14);
		if (su != 0 && sv != 0 && std::fabs(su) < 100 && std::fabs(sv) < 100)
		{
			m.scaleU = su; m.scaleV = sv; m.turn = f.f32(how + 0x18); m.moveU = f.f32(how + 0x1c); m.moveV = f.f32(how + 0x20);
		}
		break;
	}
	return m;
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

void model(const File& f, size_t at, Banner& out, std::map<std::string, int>& names)
{
	if (!f.is(at + 4, "CMDL")) return;
	const Matrix whole = matrix(f, at + 0x84);
	std::vector<Matrix> bones;
	if (f.u32(at) & 0x80)
		if (const size_t skeleton = f.to(at + 0xe0))
			for (const auto& b : f.dict(f.to(skeleton + 0x1c)))
			{
				const uint32_t id = f.u32(b.second + 8);
				if (id >= 512) continue;
				if (bones.size() <= id) bones.resize(id + 1);
				bones[id] = matrix(f, b.second + 0x74);
			}
	std::vector<Material> materials;
	for (const auto& m : f.dict(f.to(at + 0xc0))) materials.push_back(material(f, m.second));
	const std::vector<size_t> shapes = f.list(at + 0xc4);
	for (size_t mesh : f.list(at + 0xb4))
	{
		const uint32_t which = f.u32(mesh + 0x18), of = f.u32(mesh + 0x1c);
		if (which >= shapes.size() || !(f.u8(mesh + 0x24) & 1) || out.parts.size() >= 512) continue;
		const size_t shape = shapes[which];
		const Material m = of < materials.size() ? materials[of] : Material();
		const std::vector<Stream> all = streams(f, shape);
		const Stream *place = nullptr, *way = nullptr, *color = nullptr, *uv = nullptr, *bone = nullptr;
		for (const Stream& s : all)
			switch (s.use) { case 0: place = &s; break; case 1: way = &s; break; case 3: color = &s; break; case 4: uv = &s; break; case 7: bone = &s; break; }
		if (!place || place->always) continue;
		const float shift[3] = {f.f32(shape + 0x20), f.f32(shape + 0x24), f.f32(shape + 0x28)};
		for (size_t sub : f.list(shape + 0x2c))
		{
			Banner::Part part;
			part.kind = m.clear == 0 ? Banner::Kind::Solid : m.clear == 3 ? Banner::Kind::Light : Banner::Kind::Clear;
			part.order = (int)(m.clear << 8 | f.u8(mesh + 0x25));
			part.wrapU = m.wrapU; part.wrapV = m.wrapV;
			part.lit = way && !color;
			const auto name = names.find(m.texture);
			if (name != names.end()) part.texture = name->second;
			const uint32_t skin = f.u32(sub + 8), nbones = std::min(f.u32(sub), 64u);
			const size_t boneList = f.to(sub + 4);
			std::map<uint32_t, int> have;
			bool seen = false;
			auto point = [&](uint32_t i) -> int
			{
				const auto h = have.find(i);
				if (h != have.end()) return h->second;
				float p[4] = {0, 0, 0, 1}, n[4] = {0, 0, 0, 0}, c[4] = {1, 1, 1, 1}, t[4] = {0, 0, 0, 0}, b[4] = {0, 0, 0, 0};
				if (!get(f, *place, i, p)) return -1;
				if (way) get(f, *way, i, n);
				if (color) get(f, *color, i, c);
				if (uv) get(f, *uv, i, t);
				if (bone) get(f, *bone, i, b);
				for (int k = 0; k < 3; k++) p[k] += shift[k];
				// (points of a smooth skin are written where they stand at rest; the others from their bone)
				if (skin != 2 && nbones && boneList && !bones.empty())
				{
					const uint32_t local = skin == 1 && b[0] >= 0 && b[0] < nbones ? (uint32_t)b[0] : 0, id = f.u32(boneList + local * 4);
					if (id < bones.size()) { turned(bones[id], p, true); turned(bones[id], n, false); }
				}
				turned(whole, p, true); turned(whole, n, false);
				float u = t[0] * m.scaleU, v = t[1] * m.scaleV;
				if (m.turn != 0) { const float cs = std::cos(m.turn), sn = std::sin(m.turn), q = u; u = q * cs - v * sn; v = q * sn + v * cs; }
				auto part255 = [](float q) { return (uint32_t)(std::max(0.f, std::min(1.f, q)) * 255 + .5f); };
				Banner::Point o = {p[0], p[1], p[2], n[0], n[1], n[2], u + m.moveU, 1 - (v + m.moveV), rgba(part255(c[0]), part255(c[1]), part255(c[2]), color && color->count < 4 ? 255 : part255(c[3]))};
				seen = seen || o.color >> 24;
				part.points.push_back(o);
				return have[i] = (int)part.points.size() - 1;
			};
			for (size_t face : f.list(sub + 0xc))
				for (size_t d : f.list(face))
				{
					const bool two = f.u32(d) & 2;	// (0x1401: bytes, 0x1403: two bytes)
					const uint32_t how = f.u8(d + 4), n = std::min(f.u32(d + 8), 1u << 20) / (two ? 2 : 1);
					const size_t data = f.to(d + 0xc);
					if (!data || !f.has(data, (size_t)n * (two ? 2 : 1))) continue;
					auto index = [&](uint32_t i) { return point(two ? f.u16(data + i * 2) : f.u8(data + i)); };
					auto add = [&](int a, int b, int c) { if (a >= 0 && b >= 0 && c >= 0 && a != b && b != c && a != c) part.corners.insert(part.corners.end(), {a, b, c}); };
					if (how == 1) for (uint32_t i = 0; i + 2 < n; i++) i & 1 ? add(index(i + 1), index(i), index(i + 2)) : add(index(i), index(i + 1), index(i + 2));
					else if (how == 2) for (uint32_t i = 1; i + 1 < n; i++) add(index(0), index(i), index(i + 1));
					else for (uint32_t i = 0; i + 2 < n; i += 3) add(index(i), index(i + 1), index(i + 2));
				}
			// (colours that are see-through everywhere are kept for something else; without a picture the colour is the material's)
			for (Banner::Point& p : part.points)
			{
				if (!seen) p.color |= 0xff000000u;
				if (part.texture < 0 && !color) p.color = m.color | 0xff000000u;
			}
			if (!part.corners.empty()) out.parts.push_back(std::move(part));
		}
	}
}

void pictures(const File& f, Banner& out, std::map<std::string, int>& names)
{
	if (!f.is(0, "CGFX") || !f.is(0x14, "DATA")) return;
	for (const auto& t : f.dict(f.to(0x1c + 8 + 4)))
	{
		if (names.count(t.first)) continue;
		Picture p = texture(f, t.second);
		if (p.empty()) continue;
		names[t.first] = (int)out.textures.size();
		out.textures.push_back(std::move(p));
	}
}

}

bool mayHaveBanner(const std::string& path)
{
	const size_t dot = path.rfind('.');
	const char* ext = dot == std::string::npos ? "" : path.c_str() + dot + 1;
	for (const char* e : {"cci", "3ds", "cxi", "zcci"}) if (!strcasecmp(ext, e)) return true;
	return false;
}

Banner parseBanner(const std::vector<uint8_t>& file)
{
	Banner out;
	const File f{file};
	if (!f.is(0, "CBMD")) return out;
	std::map<std::string, int> names;
	const Bytes shared = unpack(file, f.u32(8));
	// The pictures with words on them are kept for each language, under the same names: English first (Europe's, then
	// America's), then whatever there is, and last the ones all share
	const int first[] = {0, 9};
	std::vector<uint32_t> places;
	for (int i : first) places.push_back(f.u32(0xc + (size_t)i * 4));
	for (int i = 0; i < 13; i++) places.push_back(f.u32(0xc + (size_t)i * 4));
	Bytes own;
	for (uint32_t at : places) if (at && (own = unpack(file, at)).size()) break;
	const File a{own}, b{shared};
	pictures(a, out, names);
	pictures(b, out, names);
	for (const File* q : {&b, &a})
	{
		if (!q->is(0, "CGFX") || !q->is(0x14, "DATA") || !out.parts.empty()) continue;
		for (const auto& m : q->dict(q->to(0x1c + 4))) model(*q, m.second, out, names);
	}
	std::stable_sort(out.parts.begin(), out.parts.end(), [](const Banner::Part& x, const Banner::Part& y) { return x.order < y.order; });
	bool any = false;
	for (const Banner::Part& p : out.parts)
		for (int i : p.corners)
		{
			const Banner::Point& q = p.points[(size_t)i];
			const float v[3] = {q.x, q.y, q.z};
			for (int k = 0; k < 3; k++) { out.low[k] = any ? std::min(out.low[k], v[k]) : v[k]; out.high[k] = any ? std::max(out.high[k], v[k]) : v[k]; }
			any = true;
		}
	if (out.high[0] - out.low[0] < 1e-4f && out.high[1] - out.low[1] < 1e-4f) out.parts.clear();
	return out;
}

Banner readBanner(const std::string& path)
{
	const std::vector<uint8_t> file = readExefs(path, "banner");
	return file.empty() ? Banner() : parseBanner(file);
}

// --- painting --------------------------------------------------------------------------------------------------------

namespace {

struct Seen { float x, y, q, u, v, r, g, b, a; };	// q: one over how far; the rest multiplied by it

int around(int i, int n, int how)
{
	if (i >= 0 && i < n) return i;
	if (how == 2) { i %= n; return i < 0 ? i + n : i; }
	if (how == 3) { i %= 2 * n; if (i < 0) i += 2 * n; return i < n ? i : 2 * n - 1 - i; }
	return how == 1 ? -1 : i < 0 ? 0 : n - 1;
}

// the colour between four points of a picture, a colour's share by how solid it is
void sample(const Picture& t, float u, float v, int wu, int wv, float* out)
{
	const float x = u * t.w - .5f, y = v * t.h - .5f;
	if (!(std::fabs(x) < 1e6f && std::fabs(y) < 1e6f)) { out[0] = out[1] = out[2] = out[3] = 0; return; }
	const int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
	const float fx = x - x0, fy = y - y0;
	const int xs[2] = {around(x0, t.w, wu), around(x0 + 1, t.w, wu)}, ys[2] = {around(y0, t.h, wv), around(y0 + 1, t.h, wv)};
	float r = 0, g = 0, b = 0, a = 0;
	for (int j = 0; j < 2; j++)
		for (int i = 0; i < 2; i++)
		{
			if (xs[i] < 0 || ys[j] < 0) continue;
			const uint32_t c = t.px[(size_t)ys[j] * t.w + xs[i]];
			const float k = (i ? fx : 1 - fx) * (j ? fy : 1 - fy) * (float)(c >> 24);
			r += k * (c >> 16 & 255); g += k * (c >> 8 & 255); b += k * (c & 255); a += k;
		}
	if (a > 0) { out[0] = r / a; out[1] = g / a; out[2] = b / a; } else out[0] = out[1] = out[2] = 0;
	out[3] = a / 255;
}

}

Sprite paintBanner(const Banner& b, int w, int h, float turn, bool fine)
{
	Sprite out(w, h);
	if (b.empty() || w < 8 || h < 8) return out;
	const int k = fine ? 2 : 1, W = w * k, H = h * k;
	std::vector<uint32_t> px((size_t)W * H, 0);
	std::vector<float> depth((size_t)W * H, 0);
	// from in front and a little above, near enough for the depth to show; as big as fits, also while it turns
	const float mx = (b.low[0] + b.high[0]) / 2, my = (b.low[1] + b.high[1]) / 2, mz = (b.low[2] + b.high[2]) / 2;
	const float sx = std::max(1e-3f, b.high[0] - b.low[0]), sy = std::max(1e-3f, b.high[1] - b.low[1]), sz = b.high[2] - b.low[2];
	const float big = std::max(sx, std::max(sy, sz)), far = big * 3, tip = .09f;
	const float cs = std::cos(turn), sn = std::sin(turn), ct = std::cos(tip), st = std::sin(tip);
	const float needW = sx + sz * .3f, needH = sy + sz * tip, near = far / (far - sz / 2);
	const float size = std::min(W / needW, H / needH) * .96f / std::max(1.f, near);
	for (const Banner::Part& part : b.parts)
	{
		const Picture* t = part.texture >= 0 && part.texture < (int)b.textures.size() ? &b.textures[(size_t)part.texture] : nullptr;
		std::vector<Seen> seen;
		seen.reserve(part.points.size());
		for (const Banner::Point& p : part.points)
		{
			const float x = p.x - mx, y = p.y - my, z = p.z - mz;
			const float X = x * cs + z * sn, Z = z * cs - x * sn, Y = y * ct - Z * st, D = Z * ct + y * st;
			const float q = far / std::max(far * .05f, far - D);
			float light = 1;
			if (part.lit)
			{
				const float nx = p.nx * cs + p.nz * sn, nz = p.nz * cs - p.nx * sn, l = std::sqrt(nx * nx + p.ny * p.ny + nz * nz);
				if (l > 1e-5f) light = .74f + .26f * std::max(0.f, (nx * -.35f + p.ny * .55f + std::fabs(nz) * .76f) / l);
			}
			const float c = q * light;
			seen.push_back({W / 2.f + X * size * q, H / 2.f - Y * size * q, q, p.u * q, p.v * q,
				(p.color >> 16 & 255) / 255.f * c, (p.color >> 8 & 255) / 255.f * c, (p.color & 255) / 255.f * c, (p.color >> 24) / 255.f * q});
		}
		for (size_t i = 0; i + 2 < part.corners.size(); i += 3)
		{
			const Seen &a = seen[(size_t)part.corners[i]], &c = seen[(size_t)part.corners[i + 1]], &d = seen[(size_t)part.corners[i + 2]];
			const float area = (c.x - a.x) * (d.y - a.y) - (c.y - a.y) * (d.x - a.x);
			if (!(std::fabs(area) > .01f)) continue;
			const int x0 = std::max(0, (int)std::ceil(std::min({a.x, c.x, d.x}) - .5f)), x1 = std::min(W - 1, (int)std::floor(std::max({a.x, c.x, d.x}) - .5f));
			const int y0 = std::max(0, (int)std::ceil(std::min({a.y, c.y, d.y}) - .5f)), y1 = std::min(H - 1, (int)std::floor(std::max({a.y, c.y, d.y}) - .5f));
			const float one = 1 / area, cx = (d.y - a.y) * one, cy = -(d.x - a.x) * one, dx = -(c.y - a.y) * one, dy = (c.x - a.x) * one;
			for (int y = y0; y <= y1; y++)
			{
				const float Y = y + .5f - a.y, wc0 = (x0 + .5f - a.x) * cx + Y * cy, wd0 = (x0 + .5f - a.x) * dx + Y * dy;
				float from = 0, to = (float)(x1 - x0);
				auto edge = [&](float v, float s) { if (std::fabs(s) < 1e-9f) { if (v < 0) to = -1; } else if (s > 0) from = std::max(from, -v / s); else to = std::min(to, -v / s); };
				edge(wc0, cx); edge(wd0, dx); edge(1 - wc0 - wd0, -cx - dx);
				for (int n = (int)std::ceil(from), last = (int)std::floor(to); n <= last; n++)
				{
					const size_t at = (size_t)y * W + x0 + n;
					const float wc = wc0 + n * cx, wd = wd0 + n * dx, wa = 1 - wc - wd, q = a.q * wa + c.q * wc + d.q * wd;
					// (what lies in the same plane as what is there already comes over it)
					if (q < depth[at] * .99995f) continue;
					const float r = 1 / q;
					float col[4] = {255, 255, 255, 1};
					if (t) sample(*t, (a.u * wa + c.u * wc + d.u * wd) * r, (a.v * wa + c.v * wc + d.v * wd) * r, part.wrapU, part.wrapV, col);
					float s = col[3] * (a.a * wa + c.a * wc + d.a * wd) * r;
					if (part.kind == Banner::Kind::Solid) { if (s < .12f) continue; s = 1; }
					else if (s < .004f) continue;
					s = std::min(1.f, std::max(0.f, s));
					auto channel = [&](float v, float p, float m, float e) { return (uint32_t)std::max(0.f, std::min(255.f, v * (p * wa + m * wc + e * wd) * r * s + .5f)); };
					const uint32_t R = channel(col[0], a.r, c.r, d.r), G = channel(col[1], a.g, c.g, d.g), B = channel(col[2], a.b, c.b, d.b);
					uint32_t& o = px[at];
					if (part.kind == Banner::Kind::Light)
					{
						auto more = [&](int sh, uint32_t v) { return std::min(255u, (o >> sh & 255) + v) << sh; };
						o = std::max(o >> 24, std::max(R, std::max(G, B))) << 24 | more(16, R) | more(8, G) | more(0, B);
						continue;
					}
					o = s >= 1 ? 0xff000000u | R << 16 | G << 8 | B : over(o, (uint32_t)(s * 255 + .5f) << 24 | R << 16 | G << 8 | B);
					if (s > .5f) depth[at] = q;
				}
			}
		}
	}
	if (k == 1) { out.px = std::move(px); return out; }
	for (int y = 0; y < h; y++)
	{
		const uint32_t *p = &px[(size_t)(2 * y) * W], *q = p + W;
		for (int x = 0; x < w; x++, p += 2, q += 2)
		{
			auto mean = [&](int sh) { return (((p[0] >> sh & 255) + (p[1] >> sh & 255) + (q[0] >> sh & 255) + (q[1] >> sh & 255) + 2) / 4) << sh; };
			out.px[(size_t)y * w + x] = mean(24) | mean(16) | mean(8) | mean(0);
		}
	}
	return out;
}

}
