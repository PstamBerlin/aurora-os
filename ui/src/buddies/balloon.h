// A drawing's outline blown up like a balloon: what makes flat curves look round, and how thick hair is on a solid head
#pragma once
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace buddies {

// each point the mean of the 2 r + 1 beside it, along the rows and along the columns, three times over: nearly a Gauss curve
inline void soften(std::vector<float>& a, int w, int h, int r)
{
	if (r < 1) return;
	std::vector<float> line((size_t)std::max(w, h));
	auto run = [&](float* p, int n, int step)
	{
		float sum = 0;
		for (int i = 0; i < std::min(r, n); i++) sum += p[i * step];
		for (int i = 0; i < n; i++)
		{
			if (i + r < n) sum += p[(i + r) * step];
			line[i] = sum / (2 * r + 1);
			if (i - r >= 0) sum -= p[(i - r) * step];
		}
		for (int i = 0; i < n; i++) p[i * step] = line[i];
	};
	for (int k = 0; k < 3; k++)
	{
		for (int y = 0; y < h; y++) run(&a[(size_t)y * w], w, 1);
		for (int x = 0; x < w; x++) run(&a[x], h, w);
	}
}

// half as wide and half as high, each point the mean of four
inline std::vector<float> halved(const std::vector<float>& p, int& w, int& h)
{
	const int nw = (w + 1) / 2, nh = (h + 1) / 2;
	std::vector<float> n((size_t)nw * nh, 0.f);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) n[(size_t)(y / 2) * nw + x / 2] += p[(size_t)y * w + x] / 4;
	w = nw; h = nh;
	return n;
}

// A shape blown up like a balloon. The height squared, u, bends the same everywhere inside (its four neighbours' mean is
// a fixed bit less) and is 0 at the edge: for a circle that is exactly a ball. Solved coarse first, then finer from there.
struct Balloon
{
	struct Node { float u, gx, gy; };	// and how steep u is, for each pixel of the picture
	int w = 0, h = 0, cell = 1;
	std::vector<Node> n;

	Balloon(std::vector<float> in, int aw, int ah)
	{
		// the bigger the shape, the coarser will do: the edge one sees is the mask's
		int first = 1;
		for (const int most : { 64, 200 }) if (std::max(aw, ah) * first > most) { in = halved(in, aw, ah); first *= 2; }
		// a little wider than the shape, so its own edge lies where the slope is already even
		soften(in, aw, ah, first > 1 ? 1 : 3);
		for (float& a : in) a = std::min(1.f, a * 14);
		std::vector<std::vector<float>> level(1, std::move(in));
		std::vector<std::pair<int, int>> size(1, { aw, ah });
		while (std::max(aw, ah) > 28) { level.push_back(halved(level.back(), aw, ah)); size.push_back({ aw, ah }); }
		std::vector<float> u;
		for (int l = (int)level.size() - 1; l >= 0; l--)
		{
			const bool coarsest = l == (int)level.size() - 1;
			const int nw = size[l].first, nh = size[l].second, step = first << l;
			std::vector<float> f((size_t)nw * nh, 0.f);
			if (!coarsest) for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++)
			{
				const float px = std::max(0.f, std::min(w - 1.001f, x / 2.f - .25f)), py = std::max(0.f, std::min(h - 1.001f, y / 2.f - .25f));
				const int i = (int)px, j = (int)py;
				const float a = px - i, b = py - j;
				const float* p = &u[(size_t)j * w + i];
				f[(size_t)y * nw + x] = (p[0] * (1 - a) + p[1] * a) * (1 - b) + (p[w] * (1 - a) + p[w + 1] * a) * b;
			}
			u = std::move(f); w = nw; h = nh; cell = step;
			std::vector<float>& m = level[l];
			for (float& a : m) a = std::min(1.f, a * 1.5f);
			const float bend = 4.f * step * step, haste = coarsest ? 1.6f : 1.2f;
			for (int k = 0; k < (coarsest ? 60 : l ? 10 : 6); k++)
				for (int y = 1; y + 1 < h; y++)
				{
					const float* in = &m[(size_t)y * w];
					float* p = &u[(size_t)y * w];
					for (int x = 1; x + 1 < w; x++) if (in[x] > .03f) p[x] += (std::max(0.f, (p[x - 1] + p[x + 1] + p[x - w] + p[x + w] + bend) / 4) * in[x] - p[x]) * haste;
				}
		}
		n.assign((size_t)w * h, { 0, 0, 0 });
		for (int y = 1; y + 1 < h; y++) for (int x = 1; x + 1 < w; x++)
		{
			const size_t i = (size_t)y * w + x;
			n[i] = { std::max(0.f, u[i]), (u[i + 1] - u[i - 1]) / (4 * cell), (u[i + w] - u[i - w]) / (4 * cell) };
		}
	}
	Node at(float x, float y) const	// in the picture's pixels
	{
		x = std::max(0.f, std::min(w - 1.001f, x / cell - .5f)); y = std::max(0.f, std::min(h - 1.001f, y / cell - .5f));
		const int i = (int)x, j = (int)y;
		const float a = x - i, b = y - j, k0 = (1 - a) * (1 - b), k1 = a * (1 - b), k2 = (1 - a) * b, k3 = a * b;
		const Node* p = &n[(size_t)j * w + i];
		return { p[0].u * k0 + p[1].u * k1 + p[w].u * k2 + p[w + 1].u * k3, p[0].gx * k0 + p[1].gx * k1 + p[w].gx * k2 + p[w + 1].gx * k3,
			p[0].gy * k0 + p[1].gy * k1 + p[w].gy * k2 + p[w + 1].gy * k3 };
	}
};

}
