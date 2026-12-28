#include "voice.h"
#include <algorithm>
#include <cmath>
#include <csignal>
#include <fstream>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace near {

static const int STEPS[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
	157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272,
	2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385,
	24623, 27086, 29794, 32767 };
static const int MOVES[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static void follow(Squeeze& s, int code)
{
	const int step = STEPS[s.step];
	int d = step >> 3;
	if (code & 4) d += step;
	if (code & 2) d += step >> 1;
	if (code & 1) d += step >> 2;
	s.value = std::max(-32768, std::min(32767, s.value + (code & 8 ? -d : d)));
	s.step = std::max(0, std::min(88, s.step + MOVES[code & 7]));
}

std::string squeeze(const int16_t* part, Squeeze& s)
{
	std::string out = { (char)(s.value >> 8 & 255), (char)(s.value & 255), (char)s.step };
	int half = 0;
	for (int i = 0; i < PART; i++)
	{
		int d = part[i] - s.value, code = 0;
		const int step = STEPS[s.step];
		if (d < 0) { code = 8; d = -d; }
		if (d >= step) { code |= 4; d -= step; }
		if (d >= step >> 1) { code |= 2; d -= step >> 1; }
		if (d >= step >> 2) code |= 1;
		follow(s, code);
		if (i & 1) out += (char)(half | code); else half = code << 4;
	}
	return out;
}

bool unsqueeze(const std::string& packet, int16_t* part)
{
	if (packet.size() != PACKET || (unsigned char)packet[2] > 88) return false;
	Squeeze s;
	s.value = (int16_t)((unsigned char)packet[0] << 8 | (unsigned char)packet[1]);
	s.step = packet[2];
	for (int i = 0; i < PART; i++)
	{
		const int two = (unsigned char)packet[3 + (size_t)i / 2];
		follow(s, i & 1 ? two & 15 : two >> 4);
		part[i] = (int16_t)s.value;
	}
	return true;
}

static float level(const int16_t* part)
{
	float all = 0;
	for (int i = 0; i < PART; i++) all += (float)part[i] * part[i];
	return std::sqrt(all / PART);
}

// (held for about half a second: the sound takes that long out of the speakers and back in)
void Hush::played(const int16_t* part) { loud = std::max(level(part), loud * .93f); }

void Hush::heard(int16_t* part)
{
	for (int i = 0; i < PART; i++)
	{
		slow += .02f * (part[i] - slow);
		// (this microphone is quiet: three times as loud)
		part[i] = (int16_t)std::max(-32767.f, std::min(32767.f, (part[i] - slow) * 3));
	}
	const float now = level(part);
	const float to = phones || loud < 500 || now > loud * 1.5f ? 1.f : .06f;
	const float from = gain;
	// quickly down, gently up again
	gain += (to - gain) * (to < gain ? .7f : .25f);
	for (int i = 0; i < PART; i++) part[i] = (int16_t)(part[i] * (from + (gain - from) * i / PART));
}

// a program with one end of a pipe on its output (reading: we read) or input
static int run(const std::vector<std::string>& argv, bool reading, int& fd)
{
	int p[2];
	if (pipe(p)) return -1;
	std::vector<char*> a;
	for (const std::string& s : argv) a.push_back(const_cast<char*>(s.c_str()));
	a.push_back(nullptr);
	const pid_t pid = fork();
	if (pid == 0)
	{
		signal(SIGPIPE, SIG_DFL);
		dup2(p[reading ? 1 : 0], reading ? 1 : 0);
		const int none = open("/dev/null", O_RDWR);
		dup2(none, reading ? 0 : 1);
		dup2(none, 2);
		for (int i = 3; i < 256; i++) close(i);
		execvp(a[0], a.data());
		_exit(127);
	}
	close(p[reading ? 1 : 0]);
	fd = p[reading ? 0 : 1];
	if (pid < 0) { close(fd); return -1; }
	fcntl(fd, F_SETFD, FD_CLOEXEC);
#ifdef F_SETPIPE_SZ
	fcntl(fd, F_SETPIPE_SZ, 4096);	// (what waits in the pipe is what the friend is behind)
#endif
	return pid;
}

static void end(std::atomic<int>& pid)
{
	const int p = pid.exchange(-1);
	if (p > 0) { kill(p, SIGKILL); waitpid(p, nullptr, 0); }
}

bool Voice::start()
{
	stop();
	out.clear(); in.clear();
	hush = Hush();
	std::ifstream f(route);
	std::string first;
	std::getline(f, first);
	hush.phones = first.find("eadphones)") != std::string::npos;	// ("sound plays now (headphones)", "(Bluetooth headphones)")
	going = true;
	hears = std::thread([this] { hear(); });
	plays = std::thread([this] { play(); });
	return true;
}

void Voice::stop()
{
	if (!going.exchange(false)) return;
	// (ends their reads and writes; the threads clear up after their own programs)
	for (std::atomic<int>* p : { &micPid, &playPid }) if (const int pid = *p; pid > 0) kill(pid, SIGKILL);
	hears.join(); plays.join();
}

void Voice::hear()
{
	Squeeze s;
	while (going)
	{
		int fd = -1;
		micPid = run({ recorder, "-q", "-t", "raw", "-f", "S16_LE", "-r", std::to_string(VOICE_RATE), "-c", "1", "--buffer-time=80000", "--period-time=20000" }, true, fd);
		if (micPid > 0)
		{
			int16_t part[PART];
			size_t have = 0;
			for (ssize_t n; going && (n = read(fd, (char*)part + have, sizeof part - have)) > 0;)
			{
				if ((have += (size_t)n) < sizeof part) continue;
				have = 0;
				std::lock_guard<std::mutex> l(m);
				hush.heard(part);
				out.push_back(squeeze(part, s));
				while (out.size() > 10) out.pop_front();
			}
			close(fd);
			end(micPid);
		}
		for (int i = 0; i < 10 && going; i++) usleep(20000);	// (the menu may not have let go of the sound yet)
	}
}

void Voice::play()
{
	while (going)
	{
		int fd = -1;
		playPid = run({ player, "-q", "-t", "raw", "-f", "S16_LE", "-r", std::to_string(VOICE_RATE), "-c", "1", "--buffer-time=80000", "--period-time=20000" }, false, fd);
		if (playPid > 0)
		{
			bool wait = true;	// three packets first, so that one that comes late is no hole
			while (going)
			{
				std::vector<int16_t> part;
				{
					std::lock_guard<std::mutex> l(m);
					if (in.size() > 12) in.erase(in.begin(), in.end() - 4);	// (too far behind: on to what is said now)
					if (wait && in.size() >= 3) wait = false;
					if (!wait && !in.empty()) { part = std::move(in.front()); in.pop_front(); }
					else { wait = true; part.assign(PART, 0); }
					hush.played(part.data());
				}
				// the player takes it when it needs it: that keeps the time here
				const char* p = (const char*)part.data();
				size_t left = part.size() * 2;
				while (left) { const ssize_t n = write(fd, p, left); if (n <= 0) break; p += n; left -= (size_t)n; }
				if (left) break;
			}
			close(fd);
			end(playPid);
		}
		for (int i = 0; i < 10 && going; i++) usleep(20000);
	}
}

bool Voice::take(std::string& packet)
{
	std::lock_guard<std::mutex> l(m);
	if (out.empty()) return false;
	packet = std::move(out.front());
	out.pop_front();
	return true;
}

void Voice::give(const std::string& packet)
{
	std::vector<int16_t> part(PART);
	if (!unsqueeze(packet, part.data())) return;
	std::lock_guard<std::mutex> l(m);
	in.push_back(std::move(part));
}

}
