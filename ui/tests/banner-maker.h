// Makes a 3DS game file with a banner of its own drawing, for the tests: a striped box that hangs on a bone, and a
// see-through sign in front of it whose picture each language has for itself. Written from the format's description, as
// the reader is; nothing in it comes from a game.
#pragma once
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
	size_t material(const char* name, const char* picture, uint32_t clear)
	{
		const size_t at = object(0x2c0, 0x08000000, "MTOB", name);
		u32(at + 0x20, clear); u32(at + 0xdc, 0xffffffff);
		const size_t first = at + 0x250;	// (the pointers to the pictures' settings, three transforms before them)
		for (int i = 0; i < 3; i++) { f32(first - (3 - i) * 0x58 + 0x10, 1); f32(first - (3 - i) * 0x58 + 0x14, 1); }
		const size_t mapper = room(0x4c), ref = object(0x20, 0x20000004, "TXOB", ""), t = text(picture);
		u32(mapper, 0x80000000); point(mapper + 8, ref); point(ref + 0x18, t);
		u32(mapper + 0x10, 0); u32(mapper + 0x14, 0x000f0083);	// the edge goes on
		point(first, mapper);
		return at;
	}
	// points of eight numbers: place, direction, picture; bone: which of the shape's bones, all of them
	size_t shape(const std::vector<float>& p, const std::vector<uint16_t>& corners, int bone)
	{
		const size_t at = object(0x44, 0x10000001, "SOBJ", "");
		Bytes d;
		for (float f : p) { uint32_t v; memcpy(&v, &f, 4); for (int i = 0; i < 4; i++) d.push_back((uint8_t)(v >> (8 * i))); }
		const size_t data = bytes(d), buffer = room(0x30);
		u32(buffer, 0x40000002); u32(buffer + 4, 21); u32(buffer + 8, 2); u32(buffer + 0x14, (uint32_t)d.size()); point(buffer + 0x18, data); u32(buffer + 0x24, 32);
		std::vector<size_t> parts;
		const int uses[3] = {0, 1, 4}, counts[3] = {3, 3, 2}, offsets[3] = {0, 12, 24};
		for (int i = 0; i < 3; i++)
		{
			const size_t a = room(0x34);
			u32(a, 0x40000001); u32(a + 4, (uint32_t)uses[i]); u32(a + 8, 2); u32(a + 0x24, 0x1406); u32(a + 0x28, (uint32_t)counts[i]); f32(a + 0x2c, 1); u32(a + 0x30, (uint32_t)offsets[i]);
			parts.push_back(a);
		}
		list(buffer + 0x28, parts);
		list(at + 0x38, {buffer});
		Bytes ix;
		for (uint16_t c : corners) { ix.push_back((uint8_t)c); ix.push_back((uint8_t)(c >> 8)); }
		const size_t sub = room(0x14), face = room(0x18), how = room(0x2c), id = room(4), where = bytes(ix);
		u32(id, (uint32_t)bone); u32(sub, 1); point(sub + 4, id); u32(sub + 8, 0);
		list(sub + 0xc, {face}); list(face, {how});
		u32(how, 0x1403); b[how + 5] = 1; u32(how + 8, (uint32_t)ix.size()); point(how + 0xc, where);
		list(at + 0x2c, {sub});
		return at;
	}
	size_t mesh(uint32_t shape, uint32_t material)
	{
		const size_t at = object(0x90, 0x01000000, "SOBJ", "");
		u32(at + 0x18, shape); u32(at + 0x1c, material); b[at + 0x24] = 1;
		return at;
	}
};

inline Bytes cgfx(bool whole, uint32_t sign)	// whole: with the model; sign: the colour of the sign's picture
{
	Cgfx c;
	c.room(0x14 + 0x88);
	c.four(0, "CGFX"); c.u32(4, 0x0014feff); c.u32(8, 0x05000000); c.u32(0x10, 1); c.four(0x14, "DATA"); c.u32(0x18, 0x88);
	std::vector<std::pair<const char*, size_t>> pictures;
	if (whole) pictures.push_back({"box", c.texture("box", 3, [](int x, int y) { return y < 14 ? 0xffffc83du : ((x + y) / 8) & 1 ? 0xff7a5cffu : 0xff2ec4b6u; })});
	pictures.push_back({"sign", c.texture("sign", 0, [&](int x, int y) {
		const float u = x - 31.5f, v = y - 31.5f, r = std::sqrt(u * u + v * v), edge = 20 + 7 * std::cos(5 * std::atan2(u, -v));
		return r < edge - 4 ? sign : r < edge ? 0xffffffffu : 0x00000000u; })});
	size_t d = c.dict(pictures);
	c.u32(0x1c + 8, (uint32_t)pictures.size()); c.point(0x20 + 8, d);
	if (!whole) { c.u32(0xc, (uint32_t)c.b.size()); return c.b; }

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
	const size_t box = c.shape(p, t, 1);
	const size_t flat = c.shape({-9, -9, 0, 0, 0, 1, 0, 0,  9, -9, 0, 0, 0, 1, 1, 0,  -9, 9, 0, 0, 0, 1, 0, 1,  9, 9, 0, 0, 0, 1, 1, 1}, {0, 1, 2, 2, 1, 3}, 0);
	const size_t model = c.object(0xe4, 0x40000092, "CMDL", "COMMON");
	c.matrix(model + 0x54, 0, 0, 0); c.matrix(model + 0x84, 0, 0, 0);
	c.list(model + 0xb4, {c.mesh(0, 0), c.mesh(1, 1)});
	d = c.dict({{"a", c.material("a", "box", 0)}, {"b", c.material("b", "sign", 1)}});
	c.u32(model + 0xbc, 2); c.point(model + 0xc0, d);
	c.list(model + 0xc4, {box, flat});
	const size_t skeleton = c.object(0x2c, 0x02000000, "SOBJ", ""), root = c.room(0xe0), bone = c.room(0xe0);
	c.u32(root + 8, 0); c.matrix(root + 0x74, 0, 0, 13); c.u32(bone + 8, 1); c.matrix(bone + 0x74, 0, -3, 0);
	d = c.dict({{"root", root}, {"box", bone}});
	c.u32(skeleton + 0x18, 2); c.point(skeleton + 0x1c, d);
	c.point(model + 0xe0, skeleton);
	d = c.dict({{"COMMON", model}});
	c.u32(0x1c, 1); c.point(0x20, d);
	c.u32(0xc, (uint32_t)c.b.size());
	return c.b;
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

inline Bytes banner()	// the "CBMD": the scene all share, and England's pictures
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
	put(0x84, (uint32_t)out.size());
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
