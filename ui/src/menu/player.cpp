#include "player.h"
#include <chrono>
#include <dirent.h>
#include <unistd.h>
#ifdef BANANA_ALSA
#include <alsa/asoundlib.h>
#include <sys/stat.h>
#endif

namespace menu {

Player::Player(const std::string& dir) : dir(dir)
{
	if (DIR* d = opendir((dir + "/clicks").c_str()))
	{
		while (dirent* e = readdir(d))
		{
			const std::string n = e->d_name;
			if (n.size() < 5 || n[0] == '.' || n.compare(n.size() - 4, 4, ".wav")) continue;
			if (auto c = readClip(dir + "/clicks/" + n)) kept[n.substr(0, n.size() - 4)] = c;
		}
		closedir(d);
	}
	plays = std::thread([this] { run(); });
	reads = std::thread([this] { read(); });
}

Player::~Player()
{
	{ std::lock_guard<std::mutex> l(m); stop = true; }
	cv.notify_all(); asked.notify_all();
	plays.join(); reads.join();
}

bool Player::has(const std::string& tune) const { return access((dir + "/tunes/" + tune + ".wav").c_str(), R_OK) == 0; }

// So long a tile is chosen before its tune is tasted: going through them is quiet (Peter, 28 Dec 2026: "too much noise
// when just going through"; every tile played its first notes after a tenth of a second)
static const float REST = 1.f;

void Player::song(const std::string& name)
{
	std::lock_guard<std::mutex> l(m);
	if (name == songWanted) return;
	songWanted = songAsked = name;
	songNew = true;
	asked.notify_all();
}

void Player::tune(const std::string& name)
{
	std::lock_guard<std::mutex> l(m);
	mix.tune(nullptr, 0);	// (the one before goes at once, not when the next is read)
	tuneAsked = name;
	tuneNew = true;
	asked.notify_all();
}

void Player::jingle(const std::string& name)
{
	if (name.empty()) return;
	jingle(readClip(dir + "/tunes/" + name + ".wav"), JINGLE);
}

void Player::jingle(std::shared_ptr<const Clip> c, int most)
{
	std::unique_lock<std::mutex> l(m);
	tuneAsked.clear(); tuneNew = false;
	mix.tune(std::move(c), 0);
	cv.notify_all();
	// (without a device the tune is dropped, with the sounds off it never starts: neither is waited for)
	for (int i = 0; i < most / 20 && mix.tuning(); i++) cv.wait_for(l, std::chrono::milliseconds(20), [this] { return !mix.tuning(); });
}

void Player::away(bool on) { std::lock_guard<std::mutex> l(m); mix.away(on); }
void Player::levels(float clicks, float songs) { std::lock_guard<std::mutex> l(m); mix.clicks = clicks; mix.songs = songs; }

void Player::click(const std::string& name, bool soft)
{
	{
		std::lock_guard<std::mutex> l(m);
		auto it = kept.find(name);
		if (it == kept.end() || closing) return;
		mix.click(it->second, soft);
	}
	cv.notify_all();
}

void Player::own(std::shared_ptr<Source> s)
{
	std::shared_ptr<Source> before;	// (let go at the end, without the lock: a song's program is ended then)
	{ std::lock_guard<std::mutex> l(m); before = mix.own(std::move(s)); }
	cv.notify_all();
}

void Player::hold(bool on) { { std::lock_guard<std::mutex> l(m); mix.hold(on); } cv.notify_all(); }
Played Player::played() { std::lock_guard<std::mutex> l(m); return mix.played(); }
void Player::hear(Heard& h) { std::lock_guard<std::mutex> l(m); mix.hear(h); }

void Player::release()
{
	own(nullptr);
	std::unique_lock<std::mutex> l(m);
	songWanted.clear(); songAsked.clear(); tuneAsked.clear();
	songNew = tuneNew = false;
	mix.hush();
	closing = true;
	cv.notify_all();
	cv.wait_for(l, std::chrono::milliseconds(1500), [this] { return !closing; });
}

// Files are read here: a song is 3 MB, and neither the picture nor the sound may wait for the card
void Player::read()
{
	std::unique_lock<std::mutex> l(m);
	for (;;)
	{
		asked.wait(l, [this] { return stop || songNew || tuneNew; });
		if (stop) return;
		const bool song = !tuneNew;
		const std::string name = song ? songAsked : tuneAsked;
		(song ? songNew : tuneNew) = false;
		l.unlock();
		const auto c = name.empty() ? nullptr : readClip(dir + (song ? "/" : "/tunes/") + name + ".wav");
		l.lock();
		if (song ? songNew || songAsked != name : tuneNew || tuneAsked != name) continue;	// something else is wanted by now
		if (closing) continue;
		if (song) mix.song(c); else mix.tune(c, REST, .55f);	// (a taste of it: all of it is for when it opens)
		cv.notify_all();
	}
}

void Player::run()
{
#ifdef BANANA_ALSA
	// While the device is open the stream never stops: after a sound, silence follows, until QUIET with nothing to
	// play. The RG DS Plus's speaker amplifiers (aw88166) are started by their driver when the stream powers up, and
	// the first try fails because the I2S clock isn't running yet; the next is ~0.4 s later and finds no clock either
	// if a short click has already ended, so an amplifier gave up for as long as the device was open (as sound.cpp,
	// the old menu's player).
	const auto QUIET = std::chrono::seconds(20);
	const int FRAMES = RATE / 100;
	snd_pcm_t* pcm = nullptr;
	int16_t block[RATE / 100 * 2];
	// Where sound plays (speakers or headphones) is bananad's /run/banana/asound.conf, which it replaces when the jack
	// changes. alsa-lib reads its configuration once per process, so a change means: close, forget it, open again.
	auto routeId = [] { struct stat st; return stat("/run/banana/asound.conf", &st) ? 0LL : (long long)st.st_ino * 1000003LL + st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec; };
	long long route = routeId();
	auto shut = [&] { if (pcm) { snd_pcm_drop(pcm); snd_pcm_close(pcm); pcm = nullptr; } };
	auto last = std::chrono::steady_clock::now();
	int look = 0, tail = -1;	// tail: the blocks of silence still to write before a close, which the amplifiers cut short
	std::unique_lock<std::mutex> l(m);
	while (!stop)
	{
		if (!pcm)
		{
			if (closing) { closing = false; cv.notify_all(); }
			cv.wait(l, [this] { return stop || closing || mix.sounding(); });
			if (stop || closing) continue;
			l.unlock();
			if (long long r = routeId(); r != route) { snd_config_update_free_global(); route = r; }
			bool ok = snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, 0) >= 0;
			if (!ok) pcm = nullptr;
			else if (snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, RATE, 1, 30000) < 0) { snd_pcm_close(pcm); pcm = nullptr; ok = false; }
			l.lock();
			last = std::chrono::steady_clock::now();
			look = 0; tail = -1;
			// no device: asked again in a while, and the clicks of now aren't played then
			if (!ok) { mix.drop(); cv.wait_for(l, std::chrono::seconds(2), [this] { return stop || closing; }); continue; }
		}
		const auto now = std::chrono::steady_clock::now();
		if (mix.sounding()) last = now;
		else if (closing) { if (tail < 0) tail = 15; if (!tail--) { l.unlock(); shut(); l.lock(); continue; } }
		else if (now - last >= QUIET) { l.unlock(); shut(); l.lock(); continue; }
		mix.render(block, FRAMES);
		l.unlock();
		if (++look >= 25) { look = 0; if (routeId() != route) shut(); }
		const int16_t* p = block;
		for (snd_pcm_sframes_t left = FRAMES; pcm && left > 0;)
		{
			const snd_pcm_sframes_t w = snd_pcm_writei(pcm, p, (snd_pcm_uframes_t)left);	// waits while the buffer is full
			if (w < 0) { if (snd_pcm_recover(pcm, (int)w, 1) < 0) shut(); continue; }
			left -= w; p += w * 2;
		}
		l.lock();
	}
	l.unlock();
	shut();
#else
	std::unique_lock<std::mutex> l(m);
	while (!stop)
	{
		cv.wait(l, [this] { return stop || closing; });
		if (closing) { closing = false; cv.notify_all(); }
	}
#endif
}

}
