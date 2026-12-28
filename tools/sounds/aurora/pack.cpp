// pack IN.wav OUT.wav ...: 16 bit WAV files packed as IMA ADPCM, a quarter of the size, for ui/src/menu/mixer.h. It
// counts exactly as that unpacks (ffmpeg rounds otherwise, which adds up inside a block: 17 dB of noise under a tune
// instead of 35), looks a few steps ahead, and puts the true length into the "fact" chunk: the last block is filled up,
// which a song that goes round must not play. Built and used by make.py.
#include "../../../ui/src/menu/mixer.h"

using namespace menu;
static const int STEP[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
	157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272,
	2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385,
	24623, 27086, 29794, 32767 };
static const int MOVE[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

struct State { int v = 0, step = 0; };
static State go(State s, int n)
{
	const int q = STEP[s.step];
	int d = q >> 3;
	if (n & 4) d += q;
	if (n & 2) d += q >> 1;
	if (n & 1) d += q >> 2;
	s.v = std::max(-32768, std::min(32767, n & 8 ? s.v - d : s.v + d));
	s.step = std::max(0, std::min(88, s.step + MOVE[n & 7]));
	return s;
}
static int nearest(const State& s, int want)
{
	const int d = want - s.v, q = STEP[s.step], n = std::min(7, std::max(0, (std::abs(d) * 8 / q - 1 + 1) / 2));
	return d < 0 ? n | 8 : n;
}
// the way of least error through the next few samples: the nearest value and its neighbours
static double best(const State& s, const int16_t* x, size_t left, size_t ch, int deep, int& pick)
{
	if (!left || !deep) return 0;
	const int n = nearest(s, *x);
	double low = 1e30;
	for (int k = -1; k <= 1; k++)
	{
		const int m = (n & 7) + k;
		if (m < 0 || m > 7) continue;
		const State t = go(s, m | (n & 8));
		const double e = t.v - *x;
		int unused;
		const double all = e * e + best(t, x + ch, left - 1, ch, deep - 1, unused);
		if (all < low) { low = all; pick = m | (n & 8); }
	}
	return low;
}

int main(int argc, char** argv)
{
	for (int a = 1; a + 1 < argc; a += 2)
	{
		const auto c = readClip(argv[a]);
		if (!c || c->pcm.empty()) { fprintf(stderr, "%s: not a 48 kHz, 16 bit WAV\n", argv[a]); return 1; }
		const size_t ch = (size_t)c->channels, block = 1024 * ch, per = (block - 4 * ch) * 2 / ch + 1, blocks = (c->frames + per - 1) / per;
		std::vector<int16_t> x = c->pcm;
		x.resize(blocks * per * ch, 0);
		std::vector<uint8_t> out(blocks * block, 0);
		std::vector<State> s(ch);
		for (size_t b = 0; b < blocks; b++)
			for (size_t k = 0; k < ch; k++)
			{
				const int16_t* p = &x[b * per * ch + k];
				uint8_t* o = &out[b * block];
				s[k].v = *p;
				// (the first block starts with the step its first change asks for)
				if (!b) while (s[k].step < 88 && STEP[s[k].step] < std::abs(p[ch] - p[0])) s[k].step++;
				o[4 * k] = (uint8_t)(*p & 255); o[4 * k + 1] = (uint8_t)(*p >> 8 & 255); o[4 * k + 2] = (uint8_t)s[k].step;
				for (size_t i = 0; i + 1 < per; i++)
				{
					int n = 0;
					best(s[k], p + (i + 1) * ch, per - 1 - i, ch, 3, n);
					s[k] = go(s[k], n);
					o[4 * ch + i / 8 * 4 * ch + 4 * k + i % 8 / 2] |= (uint8_t)(i % 2 ? n << 4 : n);
				}
			}
		FILE* f = fopen(argv[a + 1], "wb");
		if (!f) { perror(argv[a + 1]); return 1; }
		auto word = [&](size_t v, int n) { while (n--) { fputc((int)(v & 255), f); v >>= 8; } };
		fwrite("RIFF", 1, 4, f); word(4 + 28 + 12 + 8 + out.size(), 4); fwrite("WAVEfmt ", 1, 8, f); word(20, 4);
		word(0x11, 2); word(ch, 2); word((size_t)RATE, 4); word((size_t)RATE * block / per, 4); word(block, 2); word(4, 2); word(2, 2); word(per, 2);
		fwrite("fact", 1, 4, f); word(4, 4); word(c->frames, 4);
		fwrite("data", 1, 4, f); word(out.size(), 4); fwrite(out.data(), 1, out.size(), f);
		if (fclose(f)) { perror(argv[a + 1]); return 1; }
		// read back as the menu does
		const auto got = readClip(argv[a + 1]);
		if (!got || got->frames != c->frames) { fprintf(stderr, "%s: came out wrong\n", argv[a + 1]); return 1; }
		Reader r(got);
		double had = 1, off = 1;
		for (size_t i = 0; i < c->frames; i++)
		{
			float y[2];
			r.next(y[0], y[1]);
			for (size_t k = 0; k < ch; k++) { const double w = c->pcm[i * ch + k], e = y[k] - w; had += w * w; off += e * e; }
		}
		printf("%-22s %5zu KB %6.2f s, noise %.1f dB under it\n", strrchr(argv[a + 1], '/') ? strrchr(argv[a + 1], '/') + 1 : argv[a + 1], out.size() / 1024, (double)c->frames / RATE, 10 * std::log10(had / off));
	}
}
