// What the media player's pictures move to: the last bit of sound, and where in the beat the music is. Fed with every
// block the mixer plays; it only counts samples, so it is tested on any PC.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace menu {

struct Heard
{
	static const int WAVE = 1024;
	float wave[WAVE] = {};	// the newest last, -1 to 1
	double beats = 0;	// counted from the song's start: 12.5 is half way from a beat to the next
	float bpm = 0;		// 0: not found yet, beats goes on at an easy pace
};

// Every hundredth of a second: how much louder the low, middle and high notes got. Twice a second the last eight
// seconds of that are laid over themselves: the distance at which they fit best is the beat, and the place where they
// are loudest is when it falls.
class Beat
{
public:
	static const int HOP = 480;	// at 48 kHz
	Beat() : rise(KEEP, 0) {}

	void feed(const float* s, int n)
	{
		for (int i = 0; i < n; i++)
		{
			const float x = s[i];
			low += .018f * (x - low); lower += .018f * (low - lower);	// (about 140 Hz)
			mid += .26f * (x - mid);					// (about 2 kHz)
			const float parts[3] = { lower, mid - low, x - mid };
			for (int k = 0; k < 3; k++) sum[k] += parts[k] * parts[k];
			if (++have == HOP) hop();
		}
	}
	double beats() const { return at; }
	float bpm() const { return sure ? 6000 / period : 0; }

private:
	static const int KEEP = 800, SHORT = 30, LONG = 100;	// 200 to 60 beats a minute
	std::vector<float> rise;	// a ring
	size_t hops = 0;
	int have = 0;
	float low = 0, lower = 0, mid = 0, sum[3] = {}, was[3] = {};
	float period = 55;		// hops in a beat
	double at = 0, owed = 0;	// owed: how far the count is off, made good little by little
	bool sure = false;

	float back(size_t n) const { return rise[(hops - 1 - n) % KEEP]; }	// n hops ago
	void hop()
	{
		static const float WEIGHT[3] = { 1.3f, 1, .7f };
		float up = 0;
		for (int k = 0; k < 3; k++)
		{
			const float now = std::log(1 + 300 * std::sqrt(sum[k] / HOP));
			up += WEIGHT[k] * std::max(0.f, now - was[k]);
			was[k] = now; sum[k] = 0;
		}
		have = 0;
		rise[hops++ % KEEP] = up;
		const double fix = std::max(-.35, std::min(.35, owed * .08));	// (never backwards)
		at += (1 + fix) / period;
		owed -= fix / period;
		if (hops % 50 == 0 && hops >= 200) look();
	}
	void look()
	{
		const int n = (int)std::min<size_t>(hops, KEEP);
		std::vector<float> e((size_t)n);
		float mean = 0;
		for (int i = 0; i < n; i++) mean += e[(size_t)i] = back((size_t)i);
		mean /= n;
		float all = 0;
		for (float& v : e) { v = std::min(v - mean, 6 * mean + .001f); all += v * v; }
		if (mean < .004f) { sure = false; return; }	// silence, or one long note
		auto fits = [&](int lag) { float s = 0; for (int i = 0; i + lag < n; i++) s += e[(size_t)i] * e[(size_t)(i + lag)]; return s / (float)(n - lag) * n / all; };
		std::vector<float> fit((size_t)std::min(n - 40, 4 * LONG + 4), 0);
		for (size_t l = SHORT / 2; l < fit.size(); l++) fit[l] = fits((int)l);
		auto near = [&](float lag) { const int c = (int)(lag + .5f); float b = -1; for (int l = c - 1; l <= c + 1; l++) if (l >= 0 && l < (int)fit.size()) b = std::max(b, fit[(size_t)l]); return b < -.9f ? 0 : b; };
		float best = -9;
		int lag = 0;
		for (int l = SHORT; l <= LONG && l < (int)fit.size(); l++)
		{
			const float far = std::log2(l / 54.f);	// (about 110 a minute is what a foot taps to)
			float score = (near((float)l) + .6f * near(2.f * l) + .4f * near(4.f * l)) * std::exp(-.5f * far * far / .36f);
			if (std::fabs(l - period) < 2 && sure) score *= 1.3f;	// (it doesn't jump about between two that fit)
			if (score > best) { best = score; lag = l; }
		}
		if (best < .12f) { sure = false; return; }
		// its length more finely, from four beats at once
		float fine = (float)lag;
		for (int k : { 2, 4 })
		{
			const int c = (int)(fine * k + .5f);
			int top = 0;
			for (int l = c - k; l <= c + k; l++) if (l > 0 && l + 1 < (int)fit.size() && (!top || fit[(size_t)l] > fit[(size_t)top])) top = l;
			if (!top) break;
			const float a = fit[(size_t)top - 1], b = fit[(size_t)top], d = fit[(size_t)top + 1], bend = a - 2 * b + d;
			fine = (top + (bend < 0 ? std::max(-.5f, std::min(.5f, .5f * (a - d) / bend)) : 0)) / k;
		}
		period = std::max((float)SHORT, std::min((float)LONG, fine));
		// when it fell last
		float most = -1e9f, when = 0;
		const int beatsBack = std::min(8, (int)((n - 2) / period) - 1);
		for (float o = 0; o < period; o += .5f)
		{
			float s = 0;
			for (int k = 0; k < beatsBack; k++) { const int i = (int)(o + k * period + .5f); s += e[(size_t)i] + .5f * e[(size_t)std::min(n - 1, i + 1)] + (i ? .5f * e[(size_t)i - 1] : 0); }
			if (s > most) { most = s; when = o; }
		}
		double off = when / period - at;	// what the count should be, but for whole beats
		off -= std::floor(off + .5);
		owed = off;
		if (!sure) { const double jump = off < 0 ? off + 1 : off; at += jump; owed = 0; }
		sure = true;
	}
};

}
