// Makes a 3DS game file with a banner of its own drawing, for the tests: a striped box on an arm that is turned a
// quarter, a ribbon held by two bones whose end goes up and down, a see-through sign in front of them whose picture
// each language has for itself, a badge that only the language's part has, and a sound. Written from the format's
// description, as the reader is; nothing in it comes from a game.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace making {

typedef std::vector<uint8_t> Bytes;

struct Cgfx
{
	Bytes b;
	size_t end() { while (b.size() & 3) b.push_back(0); return b.size(); }
	size_t room(size_t n) { const size_t at = end(); b.resize(at + n, 0); return at; }
	void u32(size_t at, uint32_t v) { for (int i = 0; i < 4; i++) b[at + i] = (uint8_t)(v >> (8 * i)); }
	void f32(size_t at, float f) { uint32_t v; memcpy(&v, &f, 4); u32(at, v); }
	void four(size_t at, const char* s) { memcpy(&b[at], s, 4); }
	void point(size_t at, size_t to) { u32(at, (uint32_t)(to - at)); }
	size_t text(const char* s) { const size_t at = end(); b.insert(b.end(), s, s + strlen(s) + 1); return at; }
	size_t bytes(const Bytes& d) { const size_t at = end(); b.insert(b.end(), d.begin(), d.end()); return at; }
	size_t object(size_t n, uint32_t type, const char* magic, const char* name)
	{
		const size_t at = room(n);
		u32(at, type); four(at + 4, magic); u32(at + 8, 0x05000000);
		const size_t t = text(name);
		point(at + 0xc, t);
		return at;
	}
	size_t dict(const std::vector<std::pair<const char*, size_t>>& things)
	{
		const size_t at = room(0x1c + things.size() * 16);
		four(at, "DICT"); u32(at + 4, (uint32_t)(0x1c + things.size() * 16)); u32(at + 8, (uint32_t)things.size());
		for (size_t i = 0; i < things.size(); i++) { const size_t e = at + 0x1c + i * 16, t = text(things[i].first); point(e + 8, t); point(e + 12, things[i].second); }
		return at;
	}
	void list(size_t at, const std::vector<size_t>& things)	// the number and the pointer to the pointers
	{
		const size_t table = room(things.size() * 4);
		u32(at, (uint32_t)things.size()); point(at + 4, table);
		for (size_t i = 0; i < things.size(); i++) point(table + i * 4, things[i]);
	}
	void matrix(size_t at, float x, float y, float z) { const float m[12] = {1, 0, 0, x, 0, 1, 0, y, 0, 0, 1, z}; for (int i = 0; i < 12; i++) f32(at + i * 4, m[i]); }

	// colour(x, y) of a 64x64 picture; kind 3: 565, 0: with see-through
	template <class F> size_t texture(const char* name, uint32_t kind, F colour)
	{
		Bytes d;
		for (int ty = 0; ty < 64; ty += 8) for (int tx = 0; tx < 64; tx += 8) for (int i = 0; i < 64; i++)
		{
			const int x = tx + ((i & 1) | (i >> 1 & 2) | (i >> 2 & 4)), y = ty + ((i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4));
			const uint32_t c = colour(x, y);
			if (kind == 0) for (int s : {24, 0, 8, 16}) d.push_back((uint8_t)(c >> s));
			else { const uint32_t v = (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31); d.push_back((uint8_t)v); d.push_back((uint8_t)(v >> 8)); }
		}
		const size_t at = object(0x5c, 0x20000011, "TXOB", name), data = bytes(d);
		u32(at + 0x18, 64); u32(at + 0x1c, 64); u32(at + 0x28, 1); u32(at + 0x34, kind); u32(at + 0x3c, 64); u32(at + 0x40, 64);
		u32(at + 0x44, (uint32_t)d.size()); point(at + 0x48, data);
		return at;
	}
	// clear: which layer, 0 covers what is behind it. half: the picture, and in a second step half of its colour (one
	// of the material's own numbers); without it there are no steps written at all
	size_t material(const char* name, const char* picture, uint32_t clear, bool half = false)
	{
		const size_t at = object(0x2c0, 0x08000000, "MTOB", name);
		u32(at + 0x20, clear); u32(at + 0xdc, 0xffffffff); u32(at + 0xe8 + 2 * 4, 0xff808080);
		const size_t first = at + 0x274;	// (the pointers to the pictures' settings, three transforms before them)
		u32(first - 3 * 0x58 - 4, 1);
		for (int i = 0; i < 3; i++) { f32(first - (3 - i) * 0x58 + 0x10, 1); f32(first - (3 - i) * 0x58 + 0x14, 1); }
		const size_t mapper = room(0x4c), ref = object(0x20, 0x20000004, "TXOB", ""), t = text(picture);
		u32(mapper, 0x80000000); point(mapper + 8, ref); point(ref + 0x18, t);
		u32(mapper + 0x10, 0); u32(mapper + 0x14, 0x000f0083);	// the edge goes on
		point(first, mapper);
		if (half)
		{
			const size_t steps = room(0xe8);
			auto stage = [&](int i, uint32_t from, uint32_t how, uint32_t constant) { const size_t q = steps + 0x2c + (size_t)i * 0x1c; u32(q, constant); u32(q + 4, from); u32(q + 0x10, how); };
			stage(0, 0x00030003, 0, 0);		// the picture, as it is
			stage(1, 0x000f00ef, 1, 2);		// (what there is) times (the third number); how solid it is stays
			for (int i = 2; i < 6; i++) stage(i, 0x000f000f, 0, 0);
			point(first + 0x14, steps);
		}
		return at;
	}
	// points of eight numbers: place, direction, picture; and, held by two bones, four more: which two, and how much each
	size_t shape(const std::vector<float>& p, const std::vector<uint16_t>& corners, const std::vector<uint32_t>& bones)
	{
		const bool held = bones.size() > 1;
		const size_t at = object(0x44, 0x10000001, "SOBJ", "");
		Bytes d;
		for (float f : p) { uint32_t v; memcpy(&v, &f, 4); for (int i = 0; i < 4; i++) d.push_back((uint8_t)(v >> (8 * i))); }
		const size_t data = bytes(d), buffer = room(0x30);
		u32(buffer, 0x40000002); u32(buffer + 4, 21); u32(buffer + 8, 2); u32(buffer + 0x14, (uint32_t)d.size()); point(buffer + 0x18, data); u32(buffer + 0x24, held ? 48 : 32);
		std::vector<size_t> parts;
		const int uses[5] = {0, 1, 4, 7, 8}, counts[5] = {3, 3, 2, 2, 2}, offsets[5] = {0, 12, 24, 32, 40};
		for (int i = 0; i < (held ? 5 : 3); i++)
		{
			const size_t a = room(0x34);
			u32(a, 0x40000001); u32(a + 4, (uint32_t)uses[i]); u32(a + 8, 2); u32(a + 0x24, 0x1406); u32(a + 0x28, (uint32_t)counts[i]); f32(a + 0x2c, 1); u32(a + 0x30, (uint32_t)offsets[i]);
			parts.push_back(a);
		}
		list(buffer + 0x28, parts);
		list(at + 0x38, {buffer});
		Bytes ix;
		for (uint16_t c : corners) { ix.push_back((uint8_t)c); ix.push_back((uint8_t)(c >> 8)); }
		const size_t sub = room(0x14), face = room(0x18), how = room(0x2c), id = room(4 * bones.size()), where = bytes(ix);
		for (size_t i = 0; i < bones.size(); i++) u32(id + 4 * i, bones[i]);
		u32(sub, (uint32_t)bones.size()); point(sub + 4, id); u32(sub + 8, held ? 2 : 0);
		list(sub + 0xc, {face}); list(face, {how});
		u32(how, 0x1403); b[how + 5] = 1; u32(how + 8, (uint32_t)ix.size()); point(how + 0xc, where);
		list(at + 0x2c, {sub});
		return at;
	}
	// where it stands from its parent, turned round z; at rest its points are `from` away from where they are written
	size_t bone(uint32_t id, uint32_t parent, float x, float y, float z, float turn, float from = 0)
	{
		const size_t at = room(0xe0);
		u32(at + 8, id); u32(at + 0xc, parent);
		for (int i = 0; i < 3; i++) f32(at + 0x20 + i * 4, 1);
		f32(at + 0x34, turn); f32(at + 0x38, x); f32(at + 0x3c, y); f32(at + 0x40, z);
		matrix(at + 0xa4, -from, 0, 0);
		return at;
	}
	// a curve through these: when, how much (straight lines, or in curves that are flat at each)
	size_t curve(const std::vector<std::pair<float, float>>& keys, bool round)
	{
		const size_t at = room(0x18), piece = room(0x14);
		f32(at, keys.front().first); f32(at + 4, keys.back().first); u32(at + 8, 0x100); u32(at + 0x10, 1); point(at + 0x14, piece);
		f32(piece, keys.front().first); f32(piece + 4, keys.back().first);
		u32(piece + 8, round ? 2 << 2 | 3 << 5 : 1 << 2 | 6 << 5); u32(piece + 0xc, (uint32_t)keys.size());
		for (const auto& k : keys) { const size_t q = room(round ? 12 : 8); f32(q, k.first); f32(q + 4, k.second); }
		return at;
	}
	size_t motion(const char* what, float length, const std::vector<std::pair<const char*, size_t>>& of)
	{
		const size_t at = object(0x24, 0, "CANM", what), d = dict(of);
		u32(at + 0x10, 1); f32(at + 0x14, length); u32(at + 0x18, (uint32_t)of.size()); point(at + 0x1c, d);
		return at;
	}
	// a flat square with its middle there, half as wide and high
	size_t square(float x, float y, float z, float half, uint32_t of)
	{
		return shape({x - half, y - half, z, 0, 0, 1, 0, 0,  x + half, y - half, z, 0, 0, 1, 1, 0,  x - half, y + half, z, 0, 0, 1, 0, 1,  x + half, y + half, z, 0, 0, 1, 1, 1}, {0, 1, 2, 2, 1, 3}, {of});
	}
	size_t model(const std::vector<size_t>& meshes, const std::vector<std::pair<const char*, size_t>>& materials, const std::vector<size_t>& shapes, const std::vector<std::pair<const char*, size_t>>& bones)
	{
		const size_t at = object(0xe4, 0x40000092, "CMDL", "COMMON");
		for (int i = 0; i < 3; i++) f32(at + 0x30 + i * 4, 1);
		list(at + 0xb4, meshes);
		size_t d = dict(materials);
		u32(at + 0xbc, (uint32_t)materials.size()); point(at + 0xc0, d);
		list(at + 0xc4, shapes);
		const size_t skeleton = object(0x2c, 0x02000000, "SOBJ", "");
		d = dict(bones);
		u32(skeleton + 0x18, (uint32_t)bones.size()); point(skeleton + 0x1c, d);
		point(at + 0xe0, skeleton);
		return at;
	}
	void put(int which, const std::vector<std::pair<const char*, size_t>>& things)	// 0 models, 1 pictures, 9 how bones move, 10 how materials do
	{
		const size_t d = dict(things);
		u32(0x1c + 8 * (size_t)which, (uint32_t)things.size()); point(0x20 + 8 * (size_t)which, d);
	}
	size_t mesh(uint32_t shape, uint32_t material)
	{
		const size_t at = object(0x90, 0x01000000, "SOBJ", "");
		u32(at + 0x18, shape); u32(at + 0x1c, material); b[at + 0x24] = 1;
		return at;
	}
};

const uint32_t NONE = 0xffffffffu;

// whole: the scene all share, else one language's part: its picture for the sign, and the badge; sign: that picture's colour
inline Bytes cgfx(bool whole, uint32_t sign)
{
	Cgfx c;
	c.room(0x14 + 0x88);
	c.four(0, "CGFX"); c.u32(4, 0x0014feff); c.u32(8, 0x05000000); c.u32(0x10, 1); c.four(0x14, "DATA"); c.u32(0x18, 0x88);
	std::vector<std::pair<const char*, size_t>> pictures;
	if (whole)
	{
		pictures.push_back({"box", c.texture("box", 3, [](int x, int y) { return y < 14 ? 0xffffc83du : ((x + y) / 8) & 1 ? 0xff7a5cffu : 0xff2ec4b6u; })});
		pictures.push_back({"white", c.texture("white", 3, [](int, int) { return 0xffffffffu; })});
		pictures.push_back({"red", c.texture("red", 3, [](int, int) { return 0xffff0000u; })});
	}
	pictures.push_back({"sign", c.texture("sign", 0, [&](int x, int y) {
		const float u = x - 31.5f, v = y - 31.5f, r = std::sqrt(u * u + v * v), edge = 20 + 7 * std::cos(5 * std::atan2(u, -v));
		return r < edge - 4 ? sign : r < edge ? 0xffffffffu : 0x00000000u; })});
	if (!whole) pictures.push_back({"badge", c.texture("badge", 3, [](int, int) { return 0xff0000ffu; })});
	c.put(1, pictures);
	if (!whole)
	{
		const size_t model = c.model({c.mesh(0, 0)}, {{"badge", c.material("badge", "badge", 0)}}, {c.square(0, 0, 0, 2, 0)}, {{"own", c.bone(0, NONE, -14, 9, 0, 0)}});
		c.put(0, {{"COMMON", model}});
		c.u32(0xc, (uint32_t)c.b.size());
		return c.b;
	}

	std::vector<float> p;
	std::vector<uint16_t> t;
	const float sides[6][9] = {	// the way it looks, to the right, up
		{0, 0, 1, 1, 0, 0, 0, 1, 0}, {0, 0, -1, -1, 0, 0, 0, 1, 0}, {1, 0, 0, 0, 0, -1, 0, 1, 0}, {-1, 0, 0, 0, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 0, 0, 0, 0, -1}, {0, -1, 0, 1, 0, 0, 0, 0, 1}};
	for (const auto& s : sides)
	{
		const uint16_t n = (uint16_t)(p.size() / 8);
		for (int i = 0; i < 4; i++)
		{
			const float x = i & 1 ? 1.f : -1.f, y = i & 2 ? 1.f : -1.f;
			for (int k = 0; k < 3; k++) p.push_back((s[k] + s[3 + k] * x + s[6 + k] * y) * (k == 0 ? 14.f : 8.f));
			for (int k = 0; k < 3; k++) p.push_back(s[k]);
			p.push_back((x + 1) / 2); p.push_back((y + 1) / 2);
		}
		for (int i : {0, 1, 2, 2, 1, 3}) t.push_back((uint16_t)(n + i));
	}
	const float Q = 1.5707963f;
	// The arm stands three under the middle and is turned a quarter to the left; the box, two along it (so two up), is
	// turned back. The ribbon lies as it is written: its left end on the root, its right on the tail
	const size_t box = c.shape(p, t, {2}), flat = c.square(0, 0, 0, 9, 3);
	const size_t ribbon = c.shape({-6, -10, 9, 0, 0, 1, 0, 0, 0, 1, 1, 0,  16, -10, 9, 0, 0, 1, 1, 0, 0, 1, 0, 1,  -6, -7, 9, 0, 0, 1, 0, 1, 0, 1, 1, 0,  16, -7, 9, 0, 0, 1, 1, 1, 0, 1, 0, 1}, {0, 1, 2, 2, 1, 3}, {0, 4});
	const size_t model = c.model({c.mesh(0, 0), c.mesh(1, 1), c.mesh(2, 2)},
		{{"a", c.material("a", "box", 0)}, {"b", c.material("b", "sign", 1)}, {"c", c.material("c", "white", 0, true)}}, {box, flat, ribbon},
		{{"root", c.bone(0, NONE, 0, 0, 0, 0)}, {"arm", c.bone(1, 0, 0, -3, 0, Q)}, {"box", c.bone(2, 1, 2, 0, 0, -Q)}, {"sign", c.bone(3, 0, 0, 0, 13, 0)}, {"tail", c.bone(4, 0, 16, 0, 0, 0, 16)}});
	c.put(0, {{"COMMON", model}});
	// two seconds, round and round: the box to one side and back, the ribbon's end up, the ribbon red for the second half
	const size_t turns = c.room(0x40), tail = c.room(0x40), swaps = c.room(0x20);
	c.u32(turns, 0x3ff0000 & ~(1u << 20)); c.u32(turns + 0x10, 5); c.point(turns + 0x14 + 4 * 4, c.curve({{0, 0}, {30, .5f}, {60, 0}, {90, -.5f}, {120, 0}}, false));
	c.u32(tail, 0x3ff0000 & ~(1u << 24)); c.u32(tail + 0x10, 5); c.point(tail + 0x14 + 8 * 4, c.curve({{0, 0}, {60, 6}, {120, 0}}, true));
	c.put(9, {{"moves", c.motion("moves", 120, {{"box", turns}, {"tail", tail}})}});
	const size_t white = c.object(0x20, 0x20000004, "TXOB", ""), red = c.object(0x20, 0x20000004, "TXOB", "");
	const size_t n1 = c.text("white"), n2 = c.text("red"), jumps = c.curve({{0, 0}, {60, 1}, {120, 1}}, false);
	c.point(white + 0x18, n1); c.point(red + 0x18, n2);
	c.u32(jumps + 0x18 + 8, 0 << 2 | 6 << 5);	// (it doesn't go through what lies between)
	c.u32(swaps + 0x10, 7); c.point(swaps + 0x14, jumps); c.list(swaps + 0x18, {white, red});
	c.put(10, {{"looks", c.motion("looks", 120, {{"Materials[\"c\"].TextureMappers[0].Texture", swaps}})}});
	c.u32(0xc, (uint32_t)c.b.size());
	return c.b;
}

// A sound ("CWAV"), as long as left and right are: codec 0 eight bits, 1 sixteen, 2 packed into four
inline Bytes sound(const std::vector<int16_t>& left, const std::vector<int16_t>& right, int codec, uint32_t rate)
{
	const std::vector<int16_t>* const sides[2] = {&left, &right};
	Bytes data(8 + 0x18, 0), numbers[2];	// (the first sample lies on a round place)
	uint32_t starts[2];
	for (int c = 0; c < 2; c++)
	{
		const std::vector<int16_t>& s = *sides[c];
		while (data.size() & 31) data.push_back(0);
		starts[c] = (uint32_t)data.size() - 8;
		if (codec == 0) for (int16_t v : s) data.push_back((uint8_t)(v >> 8));
		else if (codec == 1) for (int16_t v : s) { data.push_back((uint8_t)v); data.push_back((uint8_t)(v >> 8)); }
		else
		{
			// guesses: the same as the last one, or on in the same line; whichever comes nearer, with the finest step that does
			const int pairs[2][2] = {{2048, 0}, {4096, -2048}};
			numbers[c].assign(0x30, 0);
			for (int k = 0; k < 2; k++) for (int j = 0; j < 2; j++) { numbers[c][(size_t)(k * 4 + j * 2)] = (uint8_t)pairs[k][j]; numbers[c][(size_t)(k * 4 + j * 2 + 1)] = (uint8_t)(pairs[k][j] >> 8); }
			int one = 0, two = 0;
			for (size_t i = 0; i < s.size(); i += 14)
			{
				double least = 1e30;
				int was1 = 0, was2 = 0;
				Bytes best;
				for (int k = 0; k < 2; k++) for (int scale = 0; scale < 13; scale++)
				{
					int a = one, b = two;
					double off = 0;
					Bytes block = {(uint8_t)(k << 4 | scale), 0, 0, 0, 0, 0, 0, 0};
					for (size_t j = 0; j < 14; j++)
					{
						const int want = i + j < s.size() ? s[i + j] : 0, guess = pairs[k][0] * a + pairs[k][1] * b;
						const int n = std::max(-8, std::min(7, (int)std::lround((want - guess / 2048.) / (1 << scale))));
						const int v = std::max(-32768, std::min(32767, ((n * (1 << scale)) * 2048 + 1024 + guess) >> 11));
						block[1 + j / 2] |= (uint8_t)((n & 15) << (j & 1 ? 0 : 4));
						b = a; a = v; off += (double)(v - want) * (v - want);
					}
					if (off < least) { least = off; best = block; was1 = a; was2 = b; }
				}
				one = was1; two = was2;
				data.insert(data.end(), best.begin(), best.end());
			}
		}
	}
	while (data.size() & 31) data.push_back(0);
	Bytes info(8 + 0x18 + 16 + 40, 0);
	auto put = [](Bytes& b, size_t at, uint32_t v) { for (int i = 0; i < 4; i++) b[at + i] = (uint8_t)(v >> (8 * i)); };
	info[8] = (uint8_t)codec;
	put(info, 12, rate); put(info, 20, (uint32_t)left.size()); put(info, 28, 2);
	for (size_t c = 0; c < 2; c++)
	{
		const size_t of = 48 + 20 * c;
		put(info, 32 + 8 * c, 0x7100); put(info, 36 + 8 * c, (uint32_t)(of - 28));
		put(info, of, 0x1f00); put(info, of + 4, starts[c]); put(info, of + 8, codec == 2 ? 0x300 : 0); put(info, of + 12, codec == 2 ? (uint32_t)(info.size() - of) : 0xffffffffu);
		info.insert(info.end(), numbers[c].begin(), numbers[c].end());
	}
	while (info.size() & 31) info.push_back(0);
	memcpy(&info[0], "INFO", 4); put(info, 4, (uint32_t)info.size());
	memcpy(&data[0], "DATA", 4); put(data, 4, (uint32_t)data.size());
	Bytes out(64, 0);
	memcpy(&out[0], "CWAV", 4); put(out, 4, 0x0040feff); put(out, 8, 0x02010000); put(out, 12, (uint32_t)(64 + info.size() + data.size())); put(out, 16, 2);
	put(out, 20, 0x7000); put(out, 24, 64); put(out, 28, (uint32_t)info.size());
	put(out, 32, 0x7001); put(out, 36, (uint32_t)(64 + info.size())); put(out, 40, (uint32_t)data.size());
	out.insert(out.end(), info.begin(), info.end());
	out.insert(out.end(), data.begin(), data.end());
	return out;
}

inline Bytes lz11(const Bytes& in)
{
	Bytes out = {0x11, (uint8_t)in.size(), (uint8_t)(in.size() >> 8), (uint8_t)(in.size() >> 16)};
	for (size_t at = 0; at < in.size();)
	{
		const size_t flag = out.size();
		out.push_back(0);
		for (int i = 7; i >= 0 && at < in.size(); i--)
		{
			// the longest of what was there a few distances back
			size_t best = 0, back = 0;
			for (size_t d : {1, 2, 3, 4, 8, 16, 32, 64, 128, 256, 1024, 4096})
			{
				size_t n = 0;
				if (d <= at) while (at + n < in.size() && n < 0x1000 && in[at + n] == in[at + n - d]) n++;
				if (n > best) { best = n; back = d; }
			}
			if (best < 3) { out.push_back(in[at++]); continue; }
			out[flag] |= (uint8_t)(1 << i);
			at += best;
			const size_t b = back - 1;
			if (best <= 16) { out.push_back((uint8_t)((best - 1) << 4 | b >> 8)); }
			else if (best <= 0x110) { const size_t n = best - 0x11; out.push_back((uint8_t)(n >> 4)); out.push_back((uint8_t)(n << 4 | b >> 8)); }
			else { const size_t n = best - 0x111; out.push_back((uint8_t)(0x10 | n >> 12)); out.push_back((uint8_t)(n >> 4)); out.push_back((uint8_t)(n << 4 | b >> 8)); }
			out.push_back((uint8_t)b);
		}
	}
	return out;
}

inline Bytes banner(const Bytes& sound = Bytes())	// the "CBMD": the scene all share, England's part, and the sound
{
	Bytes out(0x88, 0);
	auto put = [&](size_t at, uint32_t v) { for (int i = 0; i < 4; i++) out[at + i] = (uint8_t)(v >> (8 * i)); };
	memcpy(out.data(), "CBMD", 4);
	put(8, (uint32_t)out.size());
	const Bytes all = lz11(cgfx(true, 0xffff0000));	// (red for those without words of their own)
	out.insert(out.end(), all.begin(), all.end());
	while (out.size() & 15) out.push_back(0);
	put(0xc, (uint32_t)out.size());
	const Bytes own = lz11(cgfx(false, 0xffffd54a));
	out.insert(out.end(), own.begin(), own.end());
	while (out.size() & 31) out.push_back(0);
	put(0x84, (uint32_t)out.size());
	out.insert(out.end(), sound.begin(), sound.end());
	return out;
}

inline Bytes card(const Bytes& banner)	// a .cci with only that in it
{
	const size_t part = 0x4000, exefs = part + 0x400;
	Bytes c(exefs + 0x200 + banner.size(), 0);
	auto put = [&](size_t at, uint32_t v) { for (int i = 0; i < 4; i++) c[at + i] = (uint8_t)(v >> (8 * i)); };
	memcpy(&c[0x100], "NCSD", 4); put(0x120, (uint32_t)(part / 0x200));
	memcpy(&c[part + 0x100], "NCCH", 4); c[part + 0x188 + 7] = 4; put(part + 0x1a0, 0x400 / 0x200);
	memcpy(&c[exefs], "banner", 6); put(exefs + 12, (uint32_t)banner.size());
	std::copy(banner.begin(), banner.end(), c.begin() + (long)(exefs + 0x200));
	return c;
}

}
