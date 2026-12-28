#include <complex>
#include "media.h"
#include "../aurora/draw.h"

namespace menu {

using namespace aurora;

// ---- what is heard, as heights of tone -------------------------------------------------------------------------------

void Disc::listen(const Heard& h, float seconds)
{
	const int N = Heard::WAVE;
	static std::vector<std::complex<float>> v((size_t)N), turn;
	if (turn.empty()) for (int i = 0; i < N / 2; i++) turn.push_back(std::polar(1.f, -6.2831853f * i / N));
	for (int i = 0, j = 0; i < N; i++)
	{
		v[(size_t)j] = h.wave[i] * (.5f - .5f * std::cos(6.2831853f * i / (N - 1)));
		int bit = N >> 1;
		while (bit && j & bit) { j ^= bit; bit >>= 1; }
		j |= bit;
	}
	for (int len = 2; len <= N; len *= 2)
		for (int at = 0; at < N; at += len)
			for (int i = 0; i < len / 2; i++)
			{
				const auto a = v[(size_t)(at + i)], b = v[(size_t)(at + i + len / 2)] * turn[(size_t)(i * (N / len))];
				v[(size_t)(at + i)] = a + b; v[(size_t)(at + i + len / 2)] = a - b;
			}
	const float up = 1 - std::exp(-seconds * 38), down = 1 - std::exp(-seconds * 7);
	for (int b = 0; b < BANDS; b++)
	{
		// from 55 Hz to 11 kHz, each band as much wider than the last
		auto edge = [&](float i) { return 55 * std::pow(200.f, i / BANDS) / (48000.f / N); };
		const float lo = edge((float)b), hi = std::max(edge(b + 1.f), lo + 1);
		float most = 0;
		for (int i = (int)lo; i <= (int)hi && i < N / 2; i++) most = std::max(most, std::abs(v[(size_t)i]));
		const float db = 20 * std::log10(most / (N / 4.f) + 1e-6f) + b * .9f;	// (high tones are softer in all music)
		const float want = std::max(0.f, std::min(1.f, (db + 52) / 44));
		levels[b] += (want - levels[b]) * (want > levels[b] ? up : down);
	}
}

void Disc::quiet(float seconds) { for (float& l : levels) l *= std::exp(-seconds * 5); }

// ---- the disc -------------------------------------------------------------------------------------------------------

void Disc::maps(int need)
{
	if (half >= need) return;
	half = need;
	const int n = 2 * half;
	far.resize((size_t)n * n); way.resize(far.size());
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++)
		{
			const float dx = x + .5f - half, dy = y + .5f - half;
			far[(size_t)y * n + x] = (uint16_t)(std::sqrt(dx * dx + dy * dy) * 8 + .5f);
			way[(size_t)y * n + x] = (uint16_t)((int)((std::atan2(dx, -dy) / 6.2831853f + 1) * 1024) & 1023);	// 0 is up, clockwise
		}
}

void Disc::draw(Canvas& c, float px, float py, float pr, float angle, double beats, float alive, const Picture& label)
{
	const float k = c.w / W;
	const int cx = (int)(px * k), cy = (int)(py * k);
	const float beat = (float)(beats - std::floor(beats)), r = pr * (1 + .03f * alive * std::exp(-5 * beat)) * k;
	const float reach = 74 * k;
	maps((int)(r + reach) + 3);

	// the waves: the tones laid round the disc on both sides, deep ones below. Three of them, one before the other
	static const float HIGH[3] = { 1, .68f, .38f };
	uint32_t wave[3][1024];		// eighths of a point from the middle
	uint32_t hue[1024];
	int shine[1024];
	float soft[BANDS];	// (round waves, no teeth)
	for (int i = 0; i < BANDS; i++) soft[i] = (levels[std::max(0, i - 1)] + 2 * levels[i] + levels[std::min(BANDS - 1, i + 1)]) / 4;
	for (int a = 0; a < 1024; a++)
	{
		const float half_ = a < 512 ? a / 512.f : (1024 - a) / 512.f;	// 0 above, 1 below
		for (int w = 0; w < 3; w++)
		{
			const float at = std::max(0.f, std::min((float)BANDS - 1, (1 - half_) * (BANDS - 1) + (w - 1) * .8f));
			const int i = std::min(BANDS - 2, (int)at);
			const float t = at - i, s = t * t * (3 - 2 * t), l = soft[i] + (soft[i + 1] - soft[i]) * s;
			wave[w][a] = (uint32_t)((r + (3 + (reach / k - 12) * l * HIGH[w]) * k * alive) * 8);
		}
		const float t = half_;
		hue[a] = t < .5f ? mix(0xffff7fc0, 0xff8a5cf0, t * 2) : mix(0xff8a5cf0, 0xff35b8ff, t * 2 - 1);
		const float s = std::cos((a - 110) / 1024.f * 6.2831853f * 2);
		shine[a] = s > 0 ? (int)(110 * std::pow(s, 14.f)) : 0;
	}
	// ... and on every beat a ring that goes out
	const int last = (int)(r + reach) + 2;
	std::vector<uint8_t> ring((size_t)last + 2, 0), groove((size_t)last + 2, 0);
	float loud = 0;
	for (float l : levels) loud = std::max(loud, l);
	for (int n = 0; n < 2; n++)
	{
		const float age = (beat + n) / 2, on = alive * std::min(1.f, loud * 1.6f) * (1 - age) * (1 - age);
		const float mid = r + (4 + 66 * (1 - (1 - age) * (1 - age))) * k, wide = (2.4f - age) * k;
		for (int i = std::max(0, (int)(mid - wide - 1)); i <= std::min(last, (int)(mid + wide + 1)); i++)
			ring[(size_t)i] = (uint8_t)std::max<float>(ring[(size_t)i], 200 * on * std::max(0.f, std::min(1.f, wide - std::fabs(i - mid) + .5f)));
	}
	const float rl = r * .64f;
	for (int i = 0; i <= last; i++)
	{
		const float u = i / k;
		groove[(size_t)i] = (uint8_t)(10 + 9 * std::sin(u * 2.1f) + 5 * std::sin(u * .37f) + (i > r * .8f && i < r * .815f ? 16 : 0));	// (between two songs)
	}
	const uint32_t rim = (uint32_t)(r * 8), lab = (uint32_t)(rl * 8), hole = (uint32_t)(4.5f * k * 8);
	const uint32_t most = std::min<uint32_t>((uint32_t)((r + reach) * 8), 65535);
	const float turn = angle * 6.2831853f, scale = label.empty() ? 0 : label.w / (2 * rl) * 65536;
	const int co = (int)(std::cos(turn) * scale), si = (int)(std::sin(turn) * scale), m = label.w << 15, edge = (label.w - 1) << 16;
	const int n = 2 * half, box = (int)(r + reach) + 1;
	auto put = [](uint32_t& d, uint32_t q, uint32_t a) {	// a of 256
		const uint32_t rb = d & 0xff00ff, g = d & 0xff00;
		d = 0xff000000u | ((rb + (((q & 0xff00ff) - rb) * a >> 8)) & 0xff00ff) | ((g + (((q & 0xff00) - g) * a >> 8)) & 0xff00);
	};
	for (int y = std::max(-box, -cy); y < std::min(box, c.h - cy); y++)
	{
		const size_t line = (size_t)(y + half) * (size_t)n + (size_t)half;
		uint32_t* to = &c.px[(size_t)(cy + y) * (size_t)c.w];
		for (int x = std::max(-box, -cx); x < std::min(box, c.w - cx); x++)
		{
			const uint32_t d = far[line + (size_t)(long)x];
			if (d > most) continue;
			const uint32_t a = way[line + (size_t)(long)x];
			uint32_t& q = to[cx + x];
			if (d >= rim)
			{
				uint32_t on = 0;
				for (int w = 0; w < 3; w++)
					if (d < wave[w][a] + 8) on += d < wave[w][a] ? (w ? 66u : 58u) : (wave[w][a] + 8 - d) * 8;
				on = std::max(on, (uint32_t)ring[d >> 3]);
				if (on) put(q, hue[a], std::min(256u, on));
				if (d < rim + 8) put(q, 0xff0d0a14, (rim + 8 - d) * 32);
				continue;
			}
			uint32_t p;
			if (d < lab && scale > 0)
			{
				int u = x * co + y * si + m + (co + si) / 2 - 32768, v = y * co - x * si + m + (co - si) / 2 - 32768;
				u = std::max(0, std::min(edge - 1, u)); v = std::max(0, std::min(edge - 1, v));
				const uint32_t fu = (uint32_t)(u >> 8) & 255, fv = (uint32_t)(v >> 8) & 255;
				const uint32_t* s = &label.px[(size_t)(v >> 16) * (size_t)label.w + (size_t)(u >> 16)];
				auto two = [](uint32_t e, uint32_t f, uint32_t t) {
					return (((e & 0xff00ff) * (256 - t) + (f & 0xff00ff) * t) >> 8 & 0xff00ff) | (((e >> 8 & 0xff) * (256 - t) + (f >> 8 & 0xff) * t) & 0xff00);
				};
				p = 0xff000000u | two(two(s[0], s[1], fu), two(s[label.w], s[label.w + 1], fu), fv);
				if (d + 8 > lab) put(p, 0xff17121f, (d + 8 - lab) * 32);
				if (d < hole + 8) put(p, 0xffe9e4f5, std::min(256u, (hole + 8 - d) * 32));
			}
			else
			{
				const uint32_t g = groove[d >> 3];
				p = 0xff000000u | (16 + g) << 16 | (12 + g) << 8 | (24 + g);
				put(p, 0xffd9ccff, (uint32_t)shine[a]);
			}
			q = p;
		}
	}
}

}
