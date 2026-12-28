#include "reel.h"
#include <cerrno>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <sstream>
#include <strings.h>
#include <sys/wait.h>
#include <unistd.h>

namespace menu {

const Voice VOICES[] = {
	{ "Normal", "", 1 },
	{ "High", "asetrate=76800,aresample=48000,atempo=0.625", 1 },
	{ "Low", "asetrate=33600,aresample=48000,atempo=1.42857", 1 },
	{ "Fast", "atempo=1.8", 1.8 },
	{ "Slow", "atempo=0.6", .6 },
};

// ---- the program ----------------------------------------------------------------------------------------------------

bool Child::start(const std::vector<std::string>& argv)
{
	int fd[2];
#ifdef __linux__
	if (pipe2(fd, O_CLOEXEC) != 0) return false;	// (no other program started now may hold its end open)
	fcntl(fd[0], F_SETPIPE_SZ, 1 << 20);
#else
	if (::pipe(fd) != 0) return false;
	fcntl(fd[0], F_SETFD, FD_CLOEXEC); fcntl(fd[1], F_SETFD, FD_CLOEXEC);
#endif
	std::vector<char*> a;
	for (const std::string& s : argv) a.push_back(const_cast<char*>(s.c_str()));
	a.push_back(nullptr);
	const int most = (int)std::min(4096L, sysconf(_SC_OPEN_MAX));
	const pid_t p = fork();
	if (p == 0)
	{
		const int none = open("/dev/null", O_RDWR);
		dup2(none, 0); dup2(fd[1], 1); dup2(none, 2);
		// (the screens, the buttons and the speakers are the menu's: a game must get them while this one still ends)
		for (int i = 3; i < most; i++) close(i);
		signal(SIGPIPE, SIG_DFL);
		execvp(a[0], a.data());
		_exit(127);
	}
	close(fd[1]);
	if (p < 0) { close(fd[0]); return false; }
	std::lock_guard<std::mutex> l(m);
	pid = p; pipe = fd[0];
	return true;
}

size_t Child::read(void* to, size_t bytes)
{
	size_t have = 0;
	while (have < bytes && pipe >= 0)
	{
		const ssize_t n = ::read(pipe, (char*)to + have, bytes - have);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		have += (size_t)n;
	}
	return have;
}

void Child::stop() { std::lock_guard<std::mutex> l(m); if (pid > 0) kill(pid, SIGKILL); }

void Child::end()
{
	std::lock_guard<std::mutex> l(m);
	if (pid > 0)
	{
		kill(pid, SIGKILL);
		while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}
	}
	if (pipe >= 0) close(pipe);
	pid = pipe = -1;
}

static std::string number(double v) { char b[32]; snprintf(b, sizeof b, "%.3f", v); return b; }

// a name that starts with a dash or has a colon in it is still a file, and nothing is ever fetched
static std::string file(const std::string& path) { return "file:" + path; }

// ---- what a file is -------------------------------------------------------------------------------------------------

Info readInfo(const std::string& text)
{
	Info in;
	in.known = true;
	std::istringstream s(text);
	std::string l, kind;
	int w = 0, h = 0, turn = 0;
	double fps = 0;
	bool still = false;	// a cover, which is told as a video of one picture
	auto stream = [&] {
		if (kind == "audio") in.audio = true;
		if (kind == "video" && !still && !in.video && w > 0 && h > 0)
		{
			in.video = true; in.fps = fps;
			in.w = turn % 180 ? h : w; in.h = turn % 180 ? w : h;
		}
		kind.clear(); w = h = turn = 0; fps = 0; still = false;
	};
	while (std::getline(s, l))
	{
		const size_t eq = l.find('=');
		if (eq == std::string::npos) continue;
		const std::string key = l.substr(0, eq), v = l.substr(eq + 1);
		if (key == "codec_type") { stream(); kind = v; }
		else if (key == "width") w = atoi(v.c_str());
		else if (key == "height") h = atoi(v.c_str());
		else if (key == "rotation") turn = std::abs(atoi(v.c_str()));
		else if (key == "avg_frame_rate") { double a = 0, b = 1; if (sscanf(v.c_str(), "%lf/%lf", &a, &b) >= 1 && b > 0) fps = a / b; }
		else if (key == "DISPOSITION:attached_pic") still = v == "1";
		else if (key == "duration") in.seconds = std::max(0., atof(v.c_str()));
		else if (!strcasecmp(key.c_str(), "TAG:title") && in.title.empty()) in.title = v;
		else if (!strcasecmp(key.c_str(), "TAG:artist") && in.artist.empty()) in.artist = v;
	}
	stream();
	return in;
}

int photoTurn(const std::string& path)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (!f) return 1;
	std::vector<unsigned char> b(65536 + 4096);
	b.resize(fread(b.data(), 1, b.size(), f));
	fclose(f);
	if (b.size() < 4 || b[0] != 0xff || b[1] != 0xd8) return 1;
	for (size_t at = 2; at + 4 < b.size() && b[at] == 0xff && b[at + 1] != 0xda;)
	{
		const size_t len = (size_t)b[at + 2] << 8 | b[at + 3], t = at + 10;
		if (b[at + 1] == 0xe1 && len > 16 && at + 2 + len <= b.size() && !memcmp(&b[at + 4], "Exif", 4))
		{
			const size_t end = at + 2 + len;
			const bool big = b[t] == 'M';
			auto num = [&](size_t p, int n) { size_t v = 0; for (int i = 0; i < n; i++) v |= (size_t)b[p + (size_t)i] << 8 * (big ? n - 1 - i : i); return v; };
			const size_t dir = t + num(t + 4, 4);
			if (dir < t || dir + 2 > end) return 1;
			const size_t n = num(dir, 2);
			for (size_t i = 0; i < n && dir + 14 + 12 * i <= end; i++)
				if (num(dir + 2 + 12 * i, 2) == 0x112) { const int v = (int)num(dir + 10 + 12 * i, 2); return v >= 1 && v <= 8 ? v : 1; }
			return 1;
		}
		at += 2 + std::max<size_t>(2, len);
	}
	return 1;
}

// ---- sound ----------------------------------------------------------------------------------------------------------

Track::Track(const std::string& path, double from, const std::string& filter) : ring(RATE * 2 * 2)	// (two seconds)
{
	std::vector<std::string> a = { "ffmpeg", "-nostdin", "-v", "quiet", "-protocol_whitelist", "file,pipe" };
	if (from > 0) { a.push_back("-ss"); a.push_back(number(from)); }
	a.insert(a.end(), { "-i", file(path), "-vn", "-sn", "-dn" });
	if (!filter.empty()) { a.push_back("-af"); a.push_back(filter); }
	a.insert(a.end(), { "-ac", "2", "-ar", "48000", "-f", "s16le", "pipe:1" });
	child.start(a);
	reads = std::thread([this] { run(); });
}

Track::~Track()
{
	{ std::lock_guard<std::mutex> l(m); stop = true; }
	child.stop();
	room.notify_all();
	reads.join();
}

void Track::run()
{
	std::vector<int16_t> part(4096);
	for (;;)
	{
		const size_t n = child.read(part.data(), part.size() * 2) / 4 * 2;
		std::unique_lock<std::mutex> l(m);
		for (size_t i = 0; i < n && !stop;)
		{
			room.wait(l, [this] { return stop || count < ring.size(); });
			while (i < n && count < ring.size()) { ring[(head + count) % ring.size()] = part[i++]; count++; }
		}
		if (stop || n < part.size()) { ended = true; return; }
	}
}

size_t Track::take(int16_t* out, size_t frames)
{
	size_t n;
	{
		std::lock_guard<std::mutex> l(m);
		n = std::min(frames, count / 2);
		for (size_t i = 0; i < 2 * n; i++) { out[i] = ring[head]; if (++head == ring.size()) head = 0; }
		count -= 2 * n;
	}
	room.notify_one();
	return n;
}

bool Track::done() { std::lock_guard<std::mutex> l(m); return ended && count < 2; }

// ---- films ----------------------------------------------------------------------------------------------------------

Film::Film(const std::string& path, double from, int w, int h, double fps) : w(w), h(h), from(from), fps(fps), newest(from)
{
	std::vector<std::string> a = { "ffmpeg", "-nostdin", "-v", "quiet", "-protocol_whitelist", "file,pipe" };
	if (from > 0) { a.push_back("-ss"); a.push_back(number(from)); }
	a.insert(a.end(), { "-i", file(path), "-an", "-sn", "-dn", "-vf",
		"fps=" + number(fps) + ",scale=" + std::to_string(w) + ":" + std::to_string(h) + ":flags=fast_bilinear", "-pix_fmt", "bgra", "-f", "rawvideo", "pipe:1" });
	child.start(a);
	reads = std::thread([this] { run(); });
}

Film::~Film()
{
	{ std::lock_guard<std::mutex> l(m); stop = true; }
	child.stop();
	room.notify_all();
	reads.join();
}

void Film::run()
{
	for (long i = 0;; i++)
	{
		auto px = std::make_shared<std::vector<uint32_t>>((size_t)w * h);
		const bool whole = child.read(px->data(), px->size() * 4) == px->size() * 4;
		std::unique_lock<std::mutex> l(m);
		if (stop || !whole) { ended = true; return; }
		room.wait(l, [this] { return stop || ready.size() < 6; });
		if (stop) return;
		newest = from + (double)i / fps;
		ready.push_back({ newest, std::move(px) });
	}
}

std::shared_ptr<const std::vector<uint32_t>> Film::at(double seconds)
{
	std::shared_ptr<const std::vector<uint32_t>> got;
	{
		std::lock_guard<std::mutex> l(m);
		while (!ready.empty() && ready.front().when <= seconds + .5 / fps) { got = std::move(ready.front().px); ready.pop_front(); }
	}
	if (got) room.notify_one();
	return got;
}

bool Film::over() { std::lock_guard<std::mutex> l(m); return ended && ready.empty(); }
double Film::behind(double seconds) { std::lock_guard<std::mutex> l(m); return ended || !ready.empty() ? 0 : std::max(0., seconds - newest); }

// ---- the shelf ------------------------------------------------------------------------------------------------------

Shelf::Shelf() { works = std::thread([this] { run(); }); }

Shelf::~Shelf()
{
	{ std::lock_guard<std::mutex> l(m); stop = true; if (now) now->stop(); }
	asked.notify_all();
	works.join();
}

void Shelf::want(Want w)	// (under m)
{
	if (w.key == doing) return;
	for (auto it = wants.begin(); it != wants.end(); ++it) if (it->key == w.key) { wants.erase(it); break; }
	wants.push_front(std::move(w));
	if (wants.size() > 40) wants.pop_back();
	asked.notify_all();
}

const Info* Shelf::info(const std::string& path)
{
	std::lock_guard<std::mutex> l(m);
	auto it = infos.find(path);
	if (it != infos.end()) return &it->second;
	Want w;
	w.key = "?" + path; w.path = path; w.info = true;
	want(std::move(w));
	return nullptr;
}

std::shared_ptr<const aurora::Picture> Shelf::picture(const std::string& path, Kind kind, int w, int h)
{
	const std::string key = std::to_string(kind) + ":" + std::to_string(w) + "x" + std::to_string(h) + ":" + path;
	std::lock_guard<std::mutex> l(m);
	auto it = have.find(key);
	if (it != have.end()) { it->second.used = ++clock; return it->second.px; }
	Want n;
	n.key = key; n.path = path; n.kind = kind; n.w = w; n.h = h;
	want(std::move(n));
	return nullptr;
}

bool Shelf::busy() { std::lock_guard<std::mutex> l(m); return !wants.empty() || !doing.empty(); }

void Shelf::forget(const std::string& path)
{
	std::lock_guard<std::mutex> l(m);
	infos.erase(path);
}

std::string Shelf::all(const std::vector<std::string>& argv, size_t most)
{
	Child c;
	{
		std::lock_guard<std::mutex> l(m);
		if (stop) return "";
		now = &c;
	}
	std::string out(most, 0);
	size_t n = 0;
	if (c.start(argv)) n = c.read(&out[0], most);
	{ std::lock_guard<std::mutex> l(m); now = nullptr; }
	c.end();
	out.resize(n);
	return out;
}

std::shared_ptr<const aurora::Picture> Shelf::make(const Want& w)
{
	const std::string W = std::to_string(w.w), H = std::to_string(w.h);
	std::vector<std::string> a = { "ffmpeg", "-nostdin", "-v", "quiet", "-protocol_whitelist", "file,pipe" };
	std::string first;
	if (w.kind == Still) { a.push_back("-ss"); a.push_back("2"); }
	if (w.kind == Thumb || w.kind == Photo)
	{
		static const char* const TURN[] = { "", "", "hflip,", "hflip,vflip,", "vflip,", "transpose=0,", "transpose=1,", "transpose=3,", "transpose=2," };
		first = TURN[photoTurn(w.path)];
		a.push_back("-noautorotate");
	}
	a.insert(a.end(), { "-i", file(w.path), "-an", "-sn", "-dn", "-frames:v", "1", "-vf",
		first + (w.kind == Photo ? "scale=" + W + ":" + H + ":force_original_aspect_ratio=decrease,format=bgra,pad=" + W + ":" + H + ":-1:-1:color=black@0" :
			"scale=" + W + ":" + H + ":force_original_aspect_ratio=increase,crop=" + W + ":" + H), "-pix_fmt", "bgra", "-f", "rawvideo", "pipe:1" });
	const size_t bytes = (size_t)w.w * w.h * 4;
	auto p = std::make_shared<aurora::Picture>();
	std::string got = all(a, bytes);
	if (got.size() < bytes && w.kind == Still) { a.erase(std::find(a.begin(), a.end(), "-ss"), a.begin() + 8); got = all(a, bytes); }	// (shorter than two seconds)
	if (got.size() == bytes)
	{
		p->w = w.w; p->h = w.h; p->px.resize((size_t)w.w * w.h);
		memcpy(p->px.data(), got.data(), bytes);
	}
	return p;
}

void Shelf::run()
{
	std::unique_lock<std::mutex> l(m);
	for (;;)
	{
		asked.wait(l, [this] { return stop || !wants.empty(); });
		if (stop) return;
		const Want w = std::move(wants.front());
		wants.pop_front();
		doing = w.key;
		l.unlock();
		Info in;
		std::shared_ptr<const aurora::Picture> px;
		if (w.info)
			in = readInfo(all({ "ffprobe", "-v", "quiet", "-protocol_whitelist", "file,pipe", "-show_entries",
				"stream=codec_type,width,height,avg_frame_rate:stream_disposition=attached_pic:stream_tags=title,artist:stream_side_data=rotation:format=duration:format_tags=title,artist",
				"-of", "default=noprint_wrappers=1", file(w.path) }, 65536));
		else px = make(w);
		l.lock();
		doing.clear();
		if (stop) return;
		if (w.info) infos[w.path] = in;
		else
		{
			have[w.key] = { px, ++clock };
			size_t all = 0;
			for (auto& h : have) all += h.second.px->px.size();
			while (all > 6000000 && have.size() > 1)	// (24 MB)
			{
				auto old = have.begin();
				for (auto it = have.begin(); it != have.end(); ++it) if (it->second.used < old->second.used) old = it;
				all -= old->second.px->px.size();
				have.erase(old);
			}
		}
		fresh = true;
	}
}

// ---- the microphone -------------------------------------------------------------------------------------------------

bool Recorder::start(const std::string& program)
{
	if (going) return false;
	child.reset(new Child);
	pcm.clear();
	ended = false;
	if (!child->start({ program, "-q", "-t", "raw", "-f", "S16_LE", "-r", "48000", "-c", "1" })) return false;
	going = true;
	reads = std::thread([this] {
		int16_t part[480];
		size_t n;
		while ((n = child->read(part, sizeof part) / 2) > 0)
		{
			std::lock_guard<std::mutex> l(m);
			pcm.insert(pcm.end(), part, part + n);
			if (pcm.size() >= (size_t)LONGEST * RATE) break;
		}
		ended = true;
	});
	return true;
}

double Recorder::seconds() { std::lock_guard<std::mutex> l(m); return (double)pcm.size() / RATE; }

bool Recorder::heard()
{
	std::lock_guard<std::mutex> l(m);
	for (int16_t v : pcm) if (v > 40 || v < -40) return true;
	return false;
}

void Recorder::newest(float* to, int n)
{
	std::lock_guard<std::mutex> l(m);
	const long from = (long)pcm.size() - n;
	for (int i = 0; i < n; i++) to[i] = from + i < 0 ? 0 : pcm[(size_t)(from + i)] / 32768.f;
}

// The handheld's microphone is quiet (a word from arm's length: an RMS of about 2600 of 32767, the room's noise 400),
// and the press that ends a recording is the loudest thing in it, so the top of the wave says nothing about the voice.
// Its level is taken from every hundredth of a second instead: a voice comes to LOUD, words said softly come up with it,
// what is as quiet as the room stays behind, and what is too much is rounded off, not cut.
void Recorder::raise(std::vector<float>& s)
{
	const float LOUD = 9500, MOST = 40, ROUND = 31000;
	const size_t part = RATE / 100, parts = s.size() / part;
	if (parts < 5) return;
	// no hum (below about 120 Hz), and neither the crack as the microphone is switched on nor the press at the end
	float slow[2] = { s[0], 0 };
	for (size_t i = 0; i < s.size(); i++)
	{
		for (float& k : slow) { k += .0157f * (s[i] - k); s[i] -= k; }
		s[i] *= std::min(1.f, i / (.12f * RATE)) * std::min(1.f, (s.size() - 1 - i) / (.15f * RATE));
	}
	std::vector<float> level(parts);
	for (size_t p = 0; p < parts; p++)
	{
		float all = 0;
		for (size_t i = p * part; i < (p + 1) * part; i++) all += s[i] * s[i];
		level[p] = std::sqrt(all / part);
	}
	std::vector<float> sorted(level.begin() + 12, level.end() - std::min<size_t>(15, parts / 4));
	if (parts < 40 || sorted.empty()) sorted = level;
	std::sort(sorted.begin(), sorted.end());
	const float room = sorted[sorted.size() / 10], voice = std::max(1.f, sorted[sorted.size() * 9 / 10]);
	const float gate = std::max(1.f, std::min(room * 2, voice * .4f));
	float env = 0, now = 0;
	std::vector<float> gain(parts + 1);
	for (size_t p = 0; p < parts; p++)
	{
		env = std::max(level[p], env * .93f);
		float to = std::min(MOST, LOUD / std::max(env, voice * .5f));
		if (env < gate) to *= env / gate * (env / gate);
		now = p ? now + (to - now) * (to < now ? .7f : .3f) : to;
		gain[p] = now;
	}
	gain[parts] = now;
	for (size_t i = 0; i < s.size(); i++)
	{
		const size_t p = std::min(parts - 1, i / part);
		const float in = std::min(1.f, (float)(i - p * part) / part);
		s[i] = ROUND * std::tanh(s[i] * (gain[p] + (gain[p + 1] - gain[p]) * in) / ROUND);
	}
}

bool Recorder::stop(const std::string& save)
{
	if (!going) return false;
	child->stop();
	reads.join();
	child.reset();
	going = false;
	if (save.empty() || pcm.size() < (size_t)RATE / 5) return false;
	std::vector<float> s(pcm.begin(), pcm.end());
	raise(s);
	FILE* f = fopen(save.c_str(), "wb");
	if (!f) return false;
	std::string head;
	auto n = [&](uint32_t v, int k) { for (int i = 0; i < k; i++) head += (char)(v >> 8 * i); };
	const uint32_t bytes = (uint32_t)pcm.size() * 2;
	head += "RIFF"; n(36 + bytes, 4); head += "WAVEfmt "; n(16, 4); n(1, 2); n(1, 2); n(RATE, 4); n(RATE * 2, 4); n(2, 2); n(16, 2); head += "data"; n(bytes, 4);
	for (float v : s) n((uint16_t)(int16_t)std::lround(std::max(-32767.f, std::min(32767.f, v))), 2);
	const bool ok = fwrite(head.data(), 1, head.size(), f) == head.size();
	const bool shut = fclose(f) == 0;
	if (!ok || !shut) { remove(save.c_str()); return false; }
	return true;
}

}
