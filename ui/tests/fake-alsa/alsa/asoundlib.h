// A stand-in for ALSA, for tests/tune-test: what the sound player writes is kept in memory, at the pace a real device
// takes it (a hundred times as fast).
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>
#ifdef __APPLE__
#define st_mtim st_mtimespec
#endif
typedef long snd_pcm_sframes_t;
typedef unsigned long snd_pcm_uframes_t;
struct snd_pcm_t { int channels = 1; };
enum { SND_PCM_STREAM_PLAYBACK, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED };
namespace fake
{
	inline std::mutex m;
	inline std::vector<int16_t> heard;
	inline std::atomic<int> opened{ 0 }, open{ 0 }, refused{ 0 };
	inline std::atomic<bool> refuse{ false };
}
inline int snd_pcm_open(snd_pcm_t** p, const char*, int, int)
{
	if (fake::refuse) { fake::refused++; return -1; }
	*p = new snd_pcm_t; fake::opened++; fake::open++;
	return 0;
}
inline int snd_pcm_set_params(snd_pcm_t* p, int, int, unsigned ch, unsigned, int, unsigned) { p->channels = (int)ch; return 0; }
inline snd_pcm_sframes_t snd_pcm_writei(snd_pcm_t* p, const void* d, snd_pcm_uframes_t n)
{
	{
		std::lock_guard<std::mutex> l(fake::m);
		const int16_t* s = (const int16_t*)d;
		fake::heard.insert(fake::heard.end(), s, s + n * p->channels);
	}
	std::this_thread::sleep_for(std::chrono::microseconds(n * 1000000 / 48000 / 100));
	return (snd_pcm_sframes_t)n;
}
inline int snd_pcm_recover(snd_pcm_t*, int e, int) { return e; }
inline int snd_pcm_drop(snd_pcm_t*) { return 0; }
inline int snd_pcm_close(snd_pcm_t* p) { delete p; fake::open--; return 0; }
inline int snd_config_update_free_global() { return 0; }
