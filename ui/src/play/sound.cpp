#include "sound.h"
#include <cstdio>
#include <ctime>
#include <sys/stat.h>
#ifdef BANANA_ALSA
#include <alsa/asoundlib.h>
#endif

namespace play {

static const unsigned RATE = 48000;

static long long seconds() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec; }
// where sound plays is bananad's file, replaced when headphones go in or out (as in the menu's player.cpp)
static long long routeId()
{
	struct stat st;
	return stat("/run/banana/asound.conf", &st) ? 0 : (long long)st.st_ino * 1000003 + st.st_mtime;
}

void Sound::open(double rate)
{
	close();
	from = rate;
	bend = Bend();
	bend.rates(from, RATE);
	start();
}

#ifdef BANANA_ALSA
void Sound::start()
{
	stop();
	route = routeId();
	looked = seconds();
	snd_pcm_t* p = nullptr;
	int e = snd_pcm_open(&p, "default", SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK);
	if (e < 0) { fprintf(stderr, "aurora-play: no sound: %s\n", snd_strerror(e)); return; }
	e = snd_pcm_set_params(p, SND_PCM_FORMAT_S16, SND_PCM_ACCESS_RW_INTERLEAVED, 2, RATE, 1, 100000);
	snd_pcm_uframes_t all = 0, part = 0;
	if (e < 0 || snd_pcm_get_params(p, &all, &part) < 0)
	{
		fprintf(stderr, "aurora-play: no sound: %s\n", snd_strerror(e));
		snd_pcm_close(p);
		return;
	}
	pcm = p;
	room = (long)all;
}

void Sound::stop()
{
	if (!pcm) return;
	snd_pcm_drop((snd_pcm_t*)pcm);
	snd_pcm_close((snd_pcm_t*)pcm);
	pcm = nullptr;
}

void Sound::push(const int16_t* s, size_t pairs)
{
	if (quiet) return;
	if (seconds() != looked)
	{
		looked = seconds();
		if (routeId() != route) { stop(); snd_config_update_free_global(); start(); }
	}
	snd_pcm_t* p = (snd_pcm_t*)pcm;
	if (!p) return;
	long left = snd_pcm_avail_update(p);
	if (left < 0)	// it ran dry: from the start, with half a store of silence so it doesn't at once again
	{
		if (snd_pcm_recover(p, (int)left, 1) < 0) { stop(); return; }
		out.assign((size_t)room / 2 * 2, 0);
		snd_pcm_writei(p, out.data(), (snd_pcm_uframes_t)room / 2);
		left = room / 2;
	}
	out.clear();
	bend.push(s, pairs, 1 - (double)left / std::max(1l, room), out);
	const long n = std::min(left, (long)(out.size() / 2));	// (a full store: the rest is left out)
	if (n > 0) snd_pcm_writei(p, out.data(), (snd_pcm_uframes_t)n);
}
#else
void Sound::start() { (void)routeId; }
void Sound::stop() {}
void Sound::push(const int16_t* s, size_t pairs) { if (quiet) return; out.clear(); bend.push(s, pairs, .5, out); }
#endif

void Sound::pause(bool on)
{
	if (on == quiet) return;
	quiet = on;
	if (on) stop(); else start();
}
void Sound::close() { stop(); }

}
