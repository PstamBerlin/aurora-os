#include "media.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <dirent.h>
#include <random>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../aurora/draw.h"

namespace menu {

using namespace aurora;
using buddies::Brush;

namespace {

const char* const TAB_NAMES[] = { "Music", "Photos", "Videos", "Voice" };
const char* const FOLDERS[] = { "music", "pictures", "videos", "recordings" };
const float LEFT = 14, WIDE = 612, TAB_Y = 10, TAB_H = 44, TAB_STEP = 154, BAR_Y = 388, BAR_H = 78;
const float CELL_X = 154, CELL_Y = 110;		// the photos' steps
enum What { None, Prev, Play, Next, Shuffle, Dance, Seek, Slides, Back10, On10, List, Record, Delete, Tabs = 20, Effects = 30, Rows = 100 };

bool ends(const std::string& name, const char* const* kinds)
{
	const size_t dot = name.rfind('.');
	if (dot == std::string::npos) return false;
	for (; *kinds; kinds++) if (!strcasecmp(name.c_str() + dot + 1, *kinds)) return true;
	return false;
}

// "Song 10" after "Song 9"
bool before(const std::string& a, const std::string& b)
{
	size_t i = 0, j = 0;
	while (i < a.size() && j < b.size())
	{
		if (isdigit((unsigned char)a[i]) && isdigit((unsigned char)b[j]))
		{
			size_t x = i, y = j;
			while (x < a.size() && a[x] == '0') x++;
			while (y < b.size() && b[y] == '0') y++;
			size_t p = x, q = y;
			while (p < a.size() && isdigit((unsigned char)a[p])) p++;
			while (q < b.size() && isdigit((unsigned char)b[q])) q++;
			if (p - x != q - y) return p - x < q - y;
			const int c = a.compare(x, p - x, b, y, q - y);
			if (c) return c < 0;
			i = p; j = q;
			continue;
		}
		const int c = tolower((unsigned char)a[i]) - tolower((unsigned char)b[j]);
		if (c) return c < 0;
		i++; j++;
	}
	return a.size() - i < b.size() - j;
}

void look(const std::string& dir, const char* const* kinds, int deep, std::vector<Media::File>& to)
{
	DIR* d = opendir(dir.c_str());
	if (!d) return;
	std::vector<std::string> names;
	while (dirent* e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name);
	closedir(d);
	std::sort(names.begin(), names.end(), before);
	for (const std::string& n : names)
	{
		if (to.size() >= 3000) return;
		const std::string path = dir + "/" + n;
		if (ends(n, kinds)) { to.push_back({ path, n.substr(0, n.rfind('.')) }); continue; }
		struct stat st;
		if (deep > 0 && stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) look(path, kinds, deep - 1, to);
	}
}

std::string minutes(double s)
{
	char b[32];
	const long t = std::max(0L, (long)s);
	if (t >= 3600) snprintf(b, sizeof b, "%ld:%02ld:%02ld", t / 3600, t / 60 % 60, t % 60);
	else snprintf(b, sizeof b, "%ld:%02ld", t / 60, t % 60);
	return b;
}

// "2026-12-28 14.30.05" as "28 Dec, 14:30"
std::string when(const std::string& name)
{
	static const char* const MONTHS[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
	int y, m, d, h, n;
	if (sscanf(name.c_str(), "%d-%d-%d %d.%d", &y, &m, &d, &h, &n) != 5 || m < 1 || m > 12) return name;
	char b[48];
	snprintf(b, sizeof b, "%d %s, %02d:%02d", d, MONTHS[m - 1], h, n);
	return b;
}

// the buttons' signs, about 40 across, their middle at x,y
void sign(Canvas& c, int what, float x, float y, float size, uint32_t ink)
{
	const float s = c.w / W, k = size / 40 * s;
	Brush b(c);
	b.place(x * s, y * s, k, k);
	auto arrow = [&](float at, float way) { b.move(at - 9 * way, -13).line(at + 10 * way, 0).line(at - 9 * way, 13).line(at - 9 * way, -13).fill(ink); };
	switch (what)
	{
	case Prev: b.box(-17, -13, 5, 26, 2).fill(ink); arrow(3, -1); break;
	case Next: b.box(12, -13, 5, 26, 2).fill(ink); arrow(-3, 1); break;
	case Play: b.move(-10, -17).line(17, 0).line(-10, 17).line(-10, -17).fill(ink); b.move(-10, -17).line(17, 0).line(-10, 17).line(-10, -17).stroke(4, ink); break;
	case Seek: b.box(-14, -18, 10, 36, 4).fill(ink); b.box(4, -18, 10, 36, 4).fill(ink); break;	// (pause)
	case Shuffle:
		b.move(-17, -9).line(-9, -9).curve(0, -9, 0, 9, 9, 9).line(13, 9).stroke(4, ink);
		b.move(-17, 9).line(-9, 9).curve(0, 9, 0, -9, 9, -9).line(13, -9).stroke(4, ink);
		for (int e = -1; e <= 1; e += 2) b.move(11, e * 9 - 7).line(20, e * 9.f).line(11, e * 9 + 7).line(11, e * 9 - 7).fill(ink);
		break;
	case Dance:	// one with both arms up
		b.oval(0, -10, 8.5f, 8.5f).fill(ink);
		b.move(-5, 2).line(5, 2).line(8, 13).line(-8, 13).line(-5, 2).fill(ink); b.move(-4, 13).line(-5, 19).stroke(5, ink); b.move(4, 13).line(5, 19).stroke(5, ink);
		b.move(-5, 4).bend(-14, 3, -16, -9).stroke(4, ink); b.move(5, 4).bend(14, 3, 16, -9).stroke(4, ink);
		break;
	case Slides: b.box(-18, -13, 28, 22, 4).stroke(3.6f, ink); b.move(-8, 15).line(13, 15).bend(17, 15, 17, 11).line(17, -6).stroke(3.6f, ink); b.move(-7, -7).line(2, -2).line(-7, 3).line(-7, -7).fill(ink); break;
	case Back10: case On10:
	{
		const float e = what == On10 ? 1.f : -1.f;
		b.move(e * 8, -13).curve(-e * 6, -20, -e * 20, -8, -e * 15, 5).curve(-e * 10, 18, e * 10, 18, e * 15, 5).stroke(4, ink);
		b.move(e * 4, -21).line(e * 15, -11).line(e * 2, -5).line(e * 4, -21).fill(ink);
		break;
	}
	case Delete: b.move(-13, -10).line(13, -10).stroke(4, ink); b.move(-4, -15).line(4, -15).stroke(4, ink); b.move(-10, -6).line(-8, 16).line(8, 16).line(10, -6).stroke(4, ink); break;
	case Tabs + Media::Music: b.oval(-8, 11, 7, 5.6f).fill(ink); b.oval(11, 7, 7, 5.6f).fill(ink); b.move(-2.5f, 11).line(-2.5f, -13).line(16.5f, -17).line(16.5f, 7).stroke(3.6f, ink); break;
	case Tabs + Media::Photos: b.box(-18, -14, 36, 28, 6).stroke(3.6f, ink); b.oval(-8, -5, 3.6f, 3.6f).fill(ink); b.move(-13, 9).line(-2, 0).line(4, 5).line(9, -1).line(14, 9).line(-13, 9).fill(ink); break;
	case Tabs + Media::Videos: b.box(-18, -14, 36, 28, 6).stroke(3.6f, ink); b.move(-5, -7).line(8, 0).line(-5, 7).line(-5, -7).fill(ink); break;
	case Tabs + Media::Voices: b.box(-7, -18, 14, 23, 7).fill(ink); b.move(-13, -3).curve(-13, 13, 13, 13, 13, -3).stroke(3.4f, ink); b.move(0, 9).line(0, 17).stroke(3.4f, ink); break;
	default: break;
	}
}

}

Media::Media(System& sys, const std::string& assets) : sys(sys), art(new Art(assets)), stage(1, 1)
{
	// (left by a menu that went away in the middle of a song: they would hold the sleep)
	for (const char* f : { "media", "film" }) unlink((sys.root + "/run/banana/" + f + ".pid").c_str());
}
Media::~Media() { rest(); }

// ---- the lists ------------------------------------------------------------------------------------------------------

std::string Media::folder(Tab t) const { return sys.data() + "/" + FOLDERS[t]; }

void Media::scan(Tab t)
{
	static const char* const SONGS[] = { "mp3", "m4a", "aac", "flac", "ogg", "oga", "opus", "wav", "wma", "aif", "aiff", nullptr };
	static const char* const PHOTOS[] = { "jpg", "jpeg", "png", "webp", "bmp", "gif", nullptr };
	static const char* const FILMS[] = { "mp4", "m4v", "mov", "mkv", "webm", "avi", "mpg", "mpeg", "3gp", nullptr };
	static const char* const SAID[] = { "wav", nullptr };
	static const char* const* const KINDS[] = { SONGS, PHOTOS, FILMS, SAID };
	const std::string was = sel[t] < (int)lists[t].size() ? lists[t][(size_t)sel[t]].path : "";
	std::vector<File> all;
	mkdir(folder(t).c_str(), 0755);		// (there to be found, and to put things in)
	look(folder(t), KINDS[t], 4, all);
	if (t != Voices) look(sys.root + "/run/sd2/" + FOLDERS[t], KINDS[t], 4, all);
	if (t == Voices)
	{
		std::reverse(all.begin(), all.end());	// (their names are dates: the newest first)
		for (File& f : all) f.name = when(f.name);
	}
	lists[t] = std::move(all);
	sel[t] = 0;
	for (size_t i = 0; i < lists[t].size(); i++) if (lists[t][i].path == was) sel[t] = (int)i;
	if (t == Music) order.clear();
}

void Media::open(std::vector<buddies::Buddy> own)
{
	folk = std::move(own);
	dice = (unsigned)time(nullptr) | 1;
	// (of many, others each time, but the main one always)
	for (size_t i = 1; i < folk.size() && i < 5; i++) { dice = dice * 1103515245u + 12345; std::swap(folk[i], folk[i + (dice >> 16) % (folk.size() - i)]); }
	if (folk.size() > 5) folk.resize(5);
	moves.assign(folk.size(), "");
	const std::map<std::string, std::string> have = sys.rares();
	for (size_t i = 0; i < folk.size(); i++) { const auto it = have.find(buddies::rareKey(folk[i])); if (it != have.end()) moves[i] = it->second; }
	guests = 0;
	star = -1; proud.clear();
	// ours dance along while there are few of yours
	static const int HAIR[] = { 0x46, 0x21, 12 }, COLOR[] = { 6, 3, 1 }, COAT[] = { 0, 5, 3 };
	for (int i = 0; folk.size() < 3; i++)
	{
		buddies::Buddy b;
		b.hair = HAIR[i]; b.hairColor = b.browColor = COLOR[i]; b.shirt = COAT[i]; b.height = 50 + i * 22; b.width = 50 + i * 12;
		folk.push_back(b);
		moves.push_back("");
		guests++;
	}
	dance = sys.setting("media_dance", "off") == "on";
	shuffle = sys.setting("media_shuffle", "off") == "on";
	message.clear();
	fresh = sure = down = false;
	for (Tab t : { Music, Photos, Videos, Voices }) scan(t);
	keepSeen();
}

void Media::choose(Tab t)
{
	if (mic.on() || t == at) return;
	endClip();
	show = sure = false;
	at = t;
	photoNow.clear();
	fresh = false;
	keepSeen();
}

float Media::rowStep(Tab t) const { return t == Music ? 56 : t == Photos ? CELL_Y : t == Videos ? 80 : 48; }
void Media::listBox(float& y, float& h) const { y = 64; h = at == Music ? 280 : at == Photos ? 324 : at == Videos ? 402 : 194; }

float Media::farthest() const
{
	float y, h;
	listBox(y, h);
	const int n = (int)lists[at].size(), rows = at == Photos ? (n + 3) / 4 : n;
	return std::max(0.f, rows * rowStep(at) - h);
}

void Media::keepSeen()
{
	float y, h;
	listBox(y, h);
	const float st = rowStep(at), row = (float)(at == Photos ? sel[at] / 4 : sel[at]) * st;
	scroll[at] = std::max(0.f, std::min(farthest(), std::max(row + st - h, std::min(row, scroll[at]))));
	fresh = false;
}

void Media::move(int by)
{
	const int n = (int)lists[at].size();
	if (!n) return;
	const int to = std::max(0, std::min(n - 1, sel[at] + by));
	if (to != sel[at] && at == Photos) slideWay = to > sel[at] ? 1 : -1;
	sel[at] = to;
	sure = false;
	keepSeen();
}

std::string Media::titleOf(const std::string& path, std::string* artist)
{
	const Info* in = shelf.info(path);
	std::string name = path.substr(path.rfind('/') + 1);
	name = name.substr(0, name.rfind('.'));
	std::string who = in ? in->artist : "", title = in ? in->title : "";
	if (title.empty())
	{
		// "Artist - Title", and a number before it
		size_t at = 0;
		while (at < name.size() && isdigit((unsigned char)name[at])) at++;
		if (at && at < 4 && at + 1 < name.size() && strchr(" .-_", name[at])) { while (at < name.size() && strchr(" .-_", name[at])) at++; if (at < name.size()) name = name.substr(at); }
		const size_t dash = name.find(" - ");
		if (dash != std::string::npos && who.empty()) { who = name.substr(0, dash); title = name.substr(dash + 3); }
		else title = name;
	}
	if (artist) *artist = who;
	return title;
}

// ---- what plays -----------------------------------------------------------------------------------------------------

double Media::position() const { return mode == Nothing || !out ? (mode == Nothing ? songAt : base) : base + out->played().at * pace; }

double Media::length()
{
	const Info* in = shelf.info(mode == Watching || film || opening ? lists[Videos][(size_t)sel[Videos]].path : mode == Clip ? clip : current);
	return in ? in->seconds : 0;
}

void Media::sound(const std::string& path, double from, const std::string& filter, bool wait)
{
	base = from; pace = 1; paused = wait;
	if (!out) return;
	out->own(std::make_shared<Track>(path, from, filter));
	out->hold(wait);
}

void Media::playSong(const std::string& path, double from)
{
	if (path != current) angle = 0;
	mode = Song;
	current = path;
	sound(path, from, "", false);
	fresh = false;
}

// (another sound wants the speaker, or a game comes: where it was is kept)
void Media::pauseSong()
{
	if (mode != Song) return;
	songAt = position();
	paused = true;
	if (out) out->hold(true);
	fresh = false;
}

void Media::toggle()
{
	fresh = false;
	if (mode == Song && !paused) { pauseSong(); return; }
	if (mode == Song) { paused = false; if (out) out->hold(false); return; }
	if (!current.empty()) { playSong(current, songAt); return; }
	if (sel[Music] < (int)lists[Music].size()) { failed = 0; playSong(lists[Music][(size_t)sel[Music]].path); }
}

void Media::step(int by)
{
	const int n = (int)lists[Music].size();
	if (!n) return;
	if (by < 0 && position() > 4 && !current.empty()) { playSong(current); return; }
	int i = 0;
	for (int k = 0; k < n; k++) if (lists[Music][(size_t)k].path == current) i = k;
	if (shuffle)
	{
		// one round through all of them before one comes again
		if ((int)order.size() != n)
		{
			order.resize((size_t)n);
			for (int k = 0; k < n; k++) order[(size_t)k] = k;
			for (int k = n - 1; k > 0; k--) { dice = dice * 1103515245u + 12345; std::swap(order[(size_t)k], order[(dice >> 16) % (unsigned)(k + 1)]); }
			for (int k = 0; k < n; k++) if (order[(size_t)k] == i) { std::swap(order[0], order[(size_t)k]); break; }
		}
		int k = 0;
		while (k < n && order[(size_t)k] != i) k++;
		i = order[(size_t)((k + by + n) % n)];
	}
	else i = (i + by + n) % n;
	songAt = 0;
	playSong(lists[Music][(size_t)i].path);
	if (at == Music) { sel[Music] = i; keepSeen(); }
}

void Media::playClip()
{
	if (mic.on() || sel[Voices] >= (int)lists[Voices].size()) return;
	pauseSong();
	clip = lists[Voices][(size_t)sel[Voices]].path;
	mode = Clip;
	sound(clip, 0, VOICES[voice].filter, false);
	pace = VOICES[voice].pace;
	fresh = false;
}

void Media::endClip()
{
	if (mode != Clip) return;
	mode = Nothing; paused = false;
	if (out) out->own(nullptr);
	fresh = false;
}

void Media::seek(double to)
{
	const double all = length();
	to = std::max(0., all > 1 ? std::min(all - 1, to) : to);
	if (film) { roll(to); return; }
	if (mode == Clip || current.empty()) return;
	const bool was = paused || mode != Song;
	songAt = to;
	playSong(current, to);
	if (was) { paused = true; if (out) out->hold(true); }
}

void Media::rest()
{
	if (mic.on()) record();
	endClip();
	closeFilm();
	pauseSong();
	mode = Nothing; paused = false;
	if (out) out->own(nullptr);
	show = false;
	tell();
}

// ---- films ----------------------------------------------------------------------------------------------------------

void Media::openFilm()
{
	if (sel[Videos] >= (int)lists[Videos].size()) return;
	opening = true;		// (tick goes on when it is known what it is)
	frame = nullptr;
	message.clear();
	fresh = false;
}

void Media::roll(double from)
{
	const std::string& path = lists[Videos][(size_t)sel[Videos]].path;
	const Info* in = shelf.info(path);
	if (!in) return;
	pauseSong();
	film.reset();		// (one program less before the next)
	// as big as the screen has room for, on even points
	const float s = std::min((float)topW / in->w, (float)topH / in->h);
	filmW = std::max(16, (int)(in->w * s) & ~1); filmH = std::max(16, (int)(in->h * s) & ~1);
	double fps = in->fps > 1 ? in->fps : 25;
	while (fps > 31) fps /= 2;
	filmSound = in->audio;
	mode = Watching;
	if (filmSound) sound(path, from, "", true);
	else if (out) out->own(nullptr);
	paused = false; rolling = false;	// (the sound waits for the first picture)
	base = filmAt = from;
	filmNow = clock;
	film.reset(new Film(path, from, filmW, filmH, fps));
	fresh = false;
}

void Media::closeFilm()
{
	if (!film && !opening) return;
	film.reset();
	opening = false;
	frame = nullptr;
	if (mode == Watching) { mode = Nothing; paused = false; if (out) out->own(nullptr); }
	fresh = false;
}

double Media::filmClock()
{
	if (!rolling) return filmAt;
	const Played p = filmSound && out ? out->played() : Played{ 0, true };
	if (!p.over) filmAt = std::max(filmAt, base + p.at - .04);	// (what was mixed is heard a moment later)
	else if (!paused) filmAt += std::min(.5, clock - filmNow);
	filmNow = clock;
	return filmAt;
}

// ---- the microphone -------------------------------------------------------------------------------------------------

void Media::record()
{
	fresh = false;
	sure = false;
	if (!mic.on())
	{
		endClip();
		pauseSong();
		message.clear();
		// (the made-up handheld of the tests has its own)
		if (!mic.start(sys.root.empty() ? "arecord" : sys.root + "/usr/bin/arecord")) message = "The microphone didn't answer";
		return;
	}
	const bool heard = mic.heard();
	char name[64];
	const time_t t = time(nullptr);
	struct tm now;
	localtime_r(&t, &now);
	strftime(name, sizeof name, "/%Y-%m-%d %H.%M.%S.wav", &now);
	mkdir(folder(Voices).c_str(), 0755);
	const std::string path = folder(Voices) + name;
	if (!mic.stop(path)) { message = heard ? "That was too short" : "The microphone didn't answer"; return; }
	message = heard ? "" : "Nothing was heard";
	shelf.forget(path);
	scan(Voices);
	for (size_t i = 0; i < lists[Voices].size(); i++) if (lists[Voices][i].path == path) sel[Voices] = (int)i;
	keepSeen();
}

void Media::removeClip()
{
	if (mic.on() || sel[Voices] >= (int)lists[Voices].size()) return;
	fresh = false;
	if (!sure) { sure = true; return; }
	sure = false;
	endClip();
	if (unlink(lists[Voices][(size_t)sel[Voices]].path.c_str()) != 0) message = "It couldn't be deleted";
	const int was = sel[Voices];
	scan(Voices);
	sel[Voices] = std::max(0, std::min((int)lists[Voices].size() - 1, was));
	keepSeen();
}

// ---- buttons and touch ----------------------------------------------------------------------------------------------

bool Media::key(Key k)
{
	message.clear();
	fresh = false;
	if (watching())
	{
		if (k == Key::B) closeFilm();
		if (k == Key::A) press(Play);
		if (k == Key::Left || k == Key::L) press(Back10);
		if (k == Key::Right || k == Key::R) press(On10);
		return true;
	}
	if (k == Key::B)
	{
		if (show) { show = false; return true; }
		if (sure) { sure = false; return true; }
		if (mic.on()) record();
		endClip();
		return false;
	}
	if (k == Key::L) { choose((Tab)((at + 3) % 4)); return true; }
	if (k == Key::R) { choose((Tab)((at + 1) % 4)); return true; }
	switch (at)
	{
	case Music:
		if (k == Key::Up || k == Key::Down) move(k == Key::Up ? -1 : 1);
		if (k == Key::Left) press(Prev);
		if (k == Key::Right) press(Next);
		if (k == Key::A && sel[Music] < (int)lists[Music].size()) press(lists[Music][(size_t)sel[Music]].path == current ? Play : Rows + sel[Music]);
		if (k == Key::X) press(Dance);
		if (k == Key::Y) press(Shuffle);
		break;
	case Photos:
		if (k == Key::Up || k == Key::Down) move(k == Key::Up ? (sel[at] >= 4 ? -4 : 0) : 4);
		if (k == Key::Left || k == Key::Right) move(k == Key::Left ? -1 : 1);
		if (k == Key::A) press(Slides);
		break;
	case Videos:
		if (k == Key::Up || k == Key::Down) move(k == Key::Up ? -1 : 1);
		if (k == Key::A) openFilm();
		break;
	case Voices:
		if (k == Key::Up || k == Key::Down) { endClip(); move(k == Key::Up ? -1 : 1); }
		if (k == Key::Left || k == Key::Right) { voice = (voice + (k == Key::Left ? NVOICES - 1 : 1)) % NVOICES; if (mode == Clip) playClip(); }
		if (k == Key::A) press(Play);
		if (k == Key::X) press(Record);
		if (k == Key::Y) press(Delete);
		break;
	}
	return true;
}

void Media::press(int what)
{
	fresh = false;
	if (what != Delete) sure = false;
	if (what >= Rows)
	{
		const int i = what - Rows;
		if (i >= (int)lists[at].size()) return;
		if (at == Photos && i != sel[at]) slideWay = i > sel[at] ? 1 : -1;
		const bool again = i == sel[at];
		sel[at] = i;
		if (at == Music) { failed = 0; songAt = 0; playSong(lists[Music][(size_t)i].path); }
		if (at == Videos) openFilm();
		if (at == Voices) { if (again && mode == Clip) endClip(); else playClip(); }
		return;
	}
	if (what >= Effects) { voice = what - Effects; playClip(); return; }
	if (what >= Tabs) { choose((Tab)(what - Tabs)); return; }
	switch (what)
	{
	case Prev: if (at == Photos) move(-1); else step(-1); break;
	case Next: if (at == Photos) move(1); else step(1); break;
	case Play:
		if (film)
		{
			paused = !paused;
			if (rolling && out) out->hold(paused);
			filmNow = clock;
		}
		else if (at == Voices) { if (mode == Clip) endClip(); else playClip(); }
		else if (!opening) toggle();
		break;
	case Shuffle: shuffle = !shuffle; order.clear(); sys.setSetting("media_shuffle", shuffle ? "on" : "off"); break;
	case Dance: dance = !dance; sys.setSetting("media_dance", dance ? "on" : "off"); break;
	case Slides: show = !show && lists[Photos].size() > 0; nextPhoto = clock + 5; break;
	case Back10: if (film) seek(filmAt - 10); break;
	case On10: if (film) seek(filmAt + 10); break;
	case List: closeFilm(); break;
	case Record: record(); break;
	case Delete: removeClip(); break;
	default: break;
	}
}

std::vector<Media::Spot> Media::spots() const
{
	std::vector<Spot> s;
	auto row = [&](std::initializer_list<int> what, float y, float h) {
		const float w = (WIDE - 6 * ((float)what.size() - 1)) / (float)what.size();
		float x = LEFT;
		for (int i : what) { s.push_back({ x, y, w, h, i }); x += w + 6; }
	};
	if (watching())
	{
		s.push_back({ 60, 196, 520, 44, Seek });
		s.push_back({ 74, 268, 130, 96, Back10 }); s.push_back({ 220, 262, 200, 108, Play }); s.push_back({ 436, 268, 130, 96, On10 });
		s.push_back({ 200, 404, 240, 54, List });
		return s;
	}
	for (int t = 0; t < 4; t++) s.push_back({ LEFT + t * TAB_STEP, TAB_Y, 150, TAB_H, Tabs + t });
	if (at == Music) { s.push_back({ LEFT, 348, WIDE, 34, Seek }); row({ Prev, Play, Next, Shuffle, Dance }, BAR_Y, BAR_H); }
	if (at == Photos) { s.push_back({ LEFT, 402, 130, 64, Prev }); s.push_back({ 152, 402, 336, 64, Slides }); s.push_back({ 496, 402, 130, 64, Next }); }
	if (at == Voices)
	{
		row({ Effects, Effects + 1, Effects + 2, Effects + 3, Effects + 4 }, 270, 46);
		s.push_back({ 40, 356, 130, 84, Play }); s.push_back({ 256, 334, 128, 128, Record }); s.push_back({ 470, 356, 130, 84, Delete });
	}
	return s;
}

void Media::touchDown(float x, float y)
{
	message.clear();
	down = true; dragged = false;
	downX = x; downY = y; downScroll = scroll[at];
	held = None;
	seekTo = -1;
	for (const Spot& s : spots()) if (x >= s.x && x < s.x + s.w && y >= s.y && y < s.y + s.h) held = s.what;
	if (held == Seek) touchMove(x, y);
	fresh = false;
}

void Media::touchMove(float x, float y)
{
	if (!down) return;
	if (held == Seek)
	{
		const float x0 = watching() ? 60 : 80, w = watching() ? 520 : 480;
		seekTo = std::max(0.f, std::min(1.f, (x - x0) / w));
		fresh = false;
		return;
	}
	float ly, lh;
	listBox(ly, lh);
	if (held == None && !watching() && downY >= ly && downY < ly + lh && (dragged || std::fabs(y - downY) > 8))
	{
		dragged = true;
		scroll[at] = std::max(0.f, std::min(farthest(), downScroll + downY - y));
		fresh = false;
	}
}

void Media::touchUp(float x, float y)
{
	if (!down) return;
	down = false;
	fresh = false;
	const int what = held;
	held = None;
	if (what == Seek)
	{
		const double all = length();
		if (seekTo >= 0 && all > 0) seek(seekTo * all);
		seekTo = -1;
		return;
	}
	if (dragged) return;
	if (what != None)
	{
		for (const Spot& s : spots()) if (s.what == what && x >= s.x && x < s.x + s.w && y >= s.y && y < s.y + s.h) { press(what); return; }
		return;
	}
	float ly, lh;
	listBox(ly, lh);
	if (watching() || y < ly || y >= ly + lh || x < LEFT || x >= LEFT + WIDE + 2) return;
	const int r = (int)((y - ly + scroll[at]) / rowStep(at));
	const int i = at == Photos ? r * 4 + std::min(3, (int)((x - LEFT) / CELL_X)) : r;
	if (i < (int)lists[at].size()) press(Rows + i);
}

// ---- time goes by ---------------------------------------------------------------------------------------------------

// bananad is told: with a song on, the shut lid leaves the handheld awake and dark; a film or the slideshow isn't
// dimmed, nor put to sleep because nobody presses anything
void Media::tell()
{
	const std::string now = playing() ? "media" : (film && !paused) || show ? "film" : "";
	if (now == marked) return;
	if (!marked.empty()) unlink((sys.root + "/run/banana/" + marked + ".pid").c_str());
	if (!now.empty())
		if (FILE* f = fopen((sys.root + "/run/banana/" + now + ".pid").c_str(), "w")) { fprintf(f, "%d\n", (int)getpid()); fclose(f); }
	marked = now;
}

bool Media::tick(double now, bool shown)
{
	clock = now;
	if (mode == Song && !paused && out)
	{
		const Played p = out->played();
		if (p.over)
		{
			// one that can't be played: the next, but not round and round
			if (p.at < .1 && base < 1) { failed++; message = "One song can't be played"; } else failed = 0;
			if (failed >= std::max(1, (int)lists[Music].size()) || lists[Music].empty()) { failed = 0; rest(); songAt = 0; }
			else step(1);
		}
	}
	if (mode == Clip && out && out->played().over) endClip();
	if (mic.on() && mic.over()) record();
	if (opening)
	{
		const std::string path = sel[Videos] < (int)lists[Videos].size() ? lists[Videos][(size_t)sel[Videos]].path : "";
		if (const Info* in = shelf.info(path))
		{
			opening = false;
			if (in->video) roll(0); else { message = "This video can't be played"; fresh = false; }
		}
	}
	bool draw = false;
	if (film)
	{
		const double t = filmClock();
		if (auto f = paused && rolling && frame ? nullptr : film->at(rolling ? t : t + 1))
		{
			frame = std::move(f);
			draw = true;
			if (!rolling) { rolling = true; filmNow = now; if (out && filmSound && !paused) out->hold(false); }
		}
		// the handheld can't keep up: on from a little later instead of further and further behind
		if (rolling && !paused && film->behind(t) > 1.5 && now - jumped > 4) { jumped = now; const double to = t + 1; film.reset(new Film(lists[Videos][(size_t)sel[Videos]].path, to, filmW, filmH, 24)); }
		if (film->over() && (!rolling || !filmSound || !out || out->played().over))
		{
			if (!rolling) message = "This video can't be played";
			closeFilm();
		}
	}
	tell();
	if (sounding() && now - looked > 1)
	{
		looked = now;
		const bool was = dark;
		dark = playing() && sys.dark();
		if (was && !dark) { fresh = false; draw = true; }
	}
	if (!sounding()) dark = false;
	if (!shown || dark) return draw && shown;
	if (shelf.news()) { fresh = false; draw = true; }
	if (show && now >= nextPhoto && lists[Photos].size() > 1)
	{
		nextPhoto = now + 5;
		slideWay = 1;
		sel[Photos] = (sel[Photos] + 1) % (int)lists[Photos].size();
		keepSeen();
		draw = true;
	}
	if ((lively() && !film && now - drawnAt >= .03) || (opening && now - drawnAt >= .2)) draw = true;
	const double second = std::floor(mic.on() ? mic.seconds() : film ? filmAt : position());
	if (second != shownSecond) { shownSecond = second; fresh = false; draw = true; }
	return draw;
}

// ---- the upper screen -----------------------------------------------------------------------------------------------

// words on the scenery have a soft cloud, which takes a while to make: each line once
const Sprite& Media::line(bool heavy, const std::string& t, float size, float k, uint32_t ink, float max)
{
	const std::string key = t + "|" + std::to_string(size) + "|" + std::to_string(k) + "|" + std::to_string(ink) + lookName() + (heavy ? "h" : "b");
	for (auto& w : words) if (w.first == key) return w.second;
	if (words.size() >= 8) words.erase(words.begin());
	words.emplace_back(key, art->words(heavy ? art->heavy : art->bold, t, size, k, ink, max));
	return words.back().second;
}

void Media::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	const float since = drawnAt < 0 ? .03f : (float)std::max(0., std::min(.2, clock - drawnAt));
	drawnAt = clock;
	topW = top.w; topH = top.h;
	if (watching() || (at == Videos && !lists[Videos].empty())) drawFilm(top, s);
	else if (at == Photos) drawPhoto(top, s);
	else if (at == Voices) drawVoice(top, s);
	else drawMusic(top, s, since);
	if (fresh) return;
	drawList(bottom);
	fresh = true;
}

void Media::drawMusic(Canvas& c, const Status& s, float since)
{
	const float k = c.w / W;
	const bool on = playing();
	std::string path = current, artist;
	if (path.empty() && sel[Music] < (int)lists[Music].size()) path = lists[Music][(size_t)sel[Music]].path;
	const std::string title = path.empty() ? "Music" : titleOf(path, &artist);
	const auto cover = path.empty() ? nullptr : shelf.picture(path, Shelf::Cover, 256, 256);

	// the disc's label: the song's picture, or a note in a colour of its own; the scenery takes its colours
	const std::string now = path + (cover && !cover->empty() ? "+" : "") + lookName() + std::to_string(c.w);
	if (now != stageOf)
	{
		stageOf = now;
		uint32_t a, b;
		const bool own = cover && !cover->empty();
		colorsOf(own ? *cover : Picture(), path, a, b);
		if (own) label = *cover;
		else
		{
			Canvas l(256, 256);
			const uint32_t strong = mix(b, 0xff2a1a6a, .32f);
			for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) l.px[(size_t)y * 256 + (size_t)x] = mix(mix(b, 0xffffffff, .25f), strong, (float)(x + y) / 510);
			const float u = W / 256;	// (a canvas of 256 is 640 units wide)
			Pen(l).box(0, 118 * u, 60 * u, 6 * u, 0, 0x66ffffff); Pen(l).box(196 * u, 118 * u, 60 * u, 6 * u, 0, 0x66ffffff);
			sign(l, Tabs + Music, 128 * u, 74 * u, 74 * u, 0xffffffff);
			label.w = label.h = 256; label.px = l.px;
		}
		stage = Canvas(c.w, c.h);
		art->view.compose(stage, a, b);
	}
	c.px = stage.px;

	// the disc gets up to speed and runs out like a heavy one
	speed += ((on ? .42f : 0) - speed) * (1 - std::exp(-since * 3.2f));
	alive += ((on ? 1 : 0) - alive) * (1 - std::exp(-since * 5));
	party += ((dance ? 1 : 0) - party) * (1 - std::exp(-since * 7));
	if (std::fabs((dance ? 1 : 0) - party) < .004f) party = dance ? 1.f : 0;
	angle += speed * since; angle -= std::floor(angle);
	moving = speed > .004f || alive > .01f || party != (dance ? 1.f : 0);
	Heard h;
	if (out && mode == Song) out->hear(h);
	if (on) disc.listen(h, since); else disc.quiet(since);
	const float in = party * party * (3 - 2 * party);
	disc.draw(c, W / 2, 210 - 54 * in, 112 - 24 * in, angle, h.beats, alive, label);
	if (in > 0) drawFolk(c, h.beats, in);
	if (on && dance && in > .9f && alive > .9f) firstDances();
	if (star >= 0 && clock - starAt < 7 && in > .5f)
	{
		// paper falls, and it says who
		const float t = (float)(clock - starAt);
		static const uint32_t COLORS[] = { 0xffff6fb5, 0xff7a57e0, 0xff35b8ff, 0xffffc53d, 0xff3ecf8e };
		Pen p(c);
		for (int i = 0; i < 70; i++)
		{
			const float a = std::fmod(i * .618034f, 1.f), b = std::fmod(i * .754878f, 1.f), y = -30 - b * 260 + t * (120 + 90 * a), x = a * W + 14 * std::sin(t * 3 + i);
			const float wide = 9 * std::fabs(std::cos(t * 4 + i)) + 2;
			if (y > -12 && y < H) p.box(x - wide / 2, y, wide, 11, 2, COLORS[i % 5]);
		}
		const float k2 = c.w / W, w = std::min(600.f, art->width(art->heavy, proud, (int)(24 * k2 + .5f)) / k2 + 52);
		p.box(W / 2 - w / 2, 52, w, 48, 24, ACCENT);
		art->text(c, art->heavy, proud, W / 2, 63, 24, ON_ACCENT, 1, 560);
	}
	art->status(c, s);

	auto middle = [&](const Sprite& p, float y) { blit(c, p, (int)(W / 2 * k) - p.w / 2, (int)(y * k) - p.h / 2); };
	const std::string low = !message.empty() ? message : !s.notice.empty() ? s.notice : path.empty() ? "Put songs in the folder \"music\" on your card" : artist;
	if (in < .5f)
	{
		middle(line(true, title, 32, k, INK, W - 60), low.empty() ? 420 : 410);
		if (!low.empty()) middle(line(false, low, 20, k, message.empty() && s.notice.empty() ? INK : ACCENT, W - 60), 448);
	}
	else middle(line(true, low.empty() ? title : title + "  ·  " + low, 21, k, INK, W - 40), 455);
}

// Whoever dances for the first time ever has their one chance
void Media::firstDances()
{
	bool any = false;
	for (size_t i = 0; i < moves.size() - (size_t)guests; i++) any |= moves[i].empty();
	if (!any) return;
	buddies::Dice d((uint32_t)std::random_device()());
	for (int i = 0; i < 8; i++) d(2);
	std::map<std::string, std::string> all = sys.rares();
	for (size_t i = 0; i < moves.size() - (size_t)guests; i++)
	{
		if (!moves[i].empty()) continue;
		const int got = buddies::firstDance(d, moves[i], luck);
		all[buddies::rareKey(folk[i])] = moves[i];
		if (got < 0) continue;
		star = (int)i; starAt = clock;
		proud = "Rare! " + folk[i].name + " does the " + buddies::RARES[got].name + "!";
	}
	sys.setRares(all);
}

// a rare move at beat t of four
void Media::perform(buddies::Rare r, float t, float& x, buddies::Move& m) const
{
	using buddies::Pose;
	using buddies::Rare;
	const float pi = 3.14159265f, f = t - std::floor(t), two = std::fmod(t, 2.f), arc = 4 * f * (1 - f);
	const int n = (int)t;
	auto ease = [](float u) { u = std::max(0.f, std::min(1.f, u)); return u * u * (3 - 2 * u); };
	m = buddies::Move();
	// (from the arms of the step before to the new ones, in the first third of the step)
	auto arms = [&](Pose was, Pose now, float u) { m.was = was; m.pose = now; m.go = ease(u * 3); };
	switch (r)
	{
	case Rare::Flip:	// down, up and round, and landed on the second beat
	{
		const float u = std::max(0.f, std::min(1.f, (two - .45f) / 1.2f));
		if (two < 1.6f) arms(Pose::Rest, Pose::ArmsUp, (two - .3f) / .6f);
		else arms(Pose::ArmsUp, Pose::Rest, (two - 1.6f) * 2.5f);
		m.hop = 150 * 4 * u * (1 - u);
		m.flip = u < 1 ? -ease(u) : 0;
		m.yaw = .85f * ease((two - .1f) * 2.5f) * (1 - ease((two - 1.6f) * 2.5f));	// (half from the side one sees it best)
		if (two < .45f) m.bob = 16 * std::sin(two / .45f * pi);
		break;
	}
	case Rare::Pump:
	{
		const int k = (int)(t * 2) & 1;
		arms(k ? Pose::PumpLeft : Pose::PumpRight, k ? Pose::PumpRight : Pose::PumpLeft, std::fmod(t * 2, 1.f));
		m.lean = 9 * std::sin(t * pi); m.yaw = .28f * std::sin(t * pi); m.bob = 5 * std::fabs(std::sin(t * 2 * pi)); x += 5 * std::sin(t * pi);
		break;
	}
	case Rare::Twirl: m.pose = m.was = Pose::ArmsUp; m.hop = 12 * arc; m.yaw = 2 * pi * (std::floor(t / 2) + ease(two / 1.8f)); break;
	case Rare::Slide:	// seen from the side, gliding backwards while the feet walk forwards
	{
		const bool back = t >= 2;
		const float round = ease(two * 3) * 2 - 1;	// (turning takes a third of a beat)
		m.yaw = (back ? 1.15f : -1.15f) * round;
		m.stride = std::sin(t * 2 * pi); m.lean = back ? 6 : -6; m.nod = .12f * std::sin(t * 2 * pi);
		x += (back ? 1 - two / 2 : two / 2) * 60 - 30;
		break;
	}
	case Rare::Robot:	// from one stiff pose to the next, all in the first moment of the beat
	{
		static const Pose P[] = { Pose::LeftUp, Pose::PumpLeft, Pose::RightUp, Pose::PumpRight };
		const float e = std::min(1.f, f * 7), way = (n & 1 ? 1 : -1) * (2 * e - 1);
		m.was = P[(n + 3) & 3]; m.pose = P[n & 3]; m.go = e;
		m.yaw = .6f * way; m.look = .35f * way; m.lean = 8 * way;
		break;
	}
	default: break;
	}
}

// How somebody dances at a beat, together with the others: on every beat they land, and what they do changes every eight.
// i: which of n
static buddies::Move steps(double beats, int i, int n, float& x)
{
	using buddies::Pose;
	const float pi = 3.14159265f;
	const int step = (int)std::floor(beats);
	const float f = (float)(beats - step), arc = 4 * f * (1 - f), side = (float)std::sin(std::fmod(beats, 4.) * pi / 2), spin = 2 * pi * f * f * (3 - 2 * f);
	auto pose = [&](int at) {
		const bool odd = at & 1;
		switch (at / 8 % 4)
		{
		case 0: return odd ? Pose::LeftUp : Pose::RightUp;
		case 1: return odd ? Pose::Rest : Pose::ArmsUp;
		case 2: return odd ? Pose::Clap : Pose::Rest;
		default: return at % n == i ? Pose::ArmsUp : odd ? Pose::Clap : Pose::Rest;
		}
	};
	buddies::Move m;
	const float g = std::min(1.f, f * 2.6f);
	m.pose = pose(step); m.was = step ? pose(step - 1) : Pose::Rest; m.go = g * g * (3 - 2 * g);
	switch (step / 8 % 4)
	{
	case 0: m.hop = 9 * arc; m.lean = 6 * (float)std::sin(std::fmod(beats, 2.) * pi); m.yaw = .3f * side; break;
	case 1: m.hop = 30 * arc; if (step % 8 == 7) m.yaw = spin; break;		// jumping, the last one all the way round
	case 2: m.hop = 8 * arc; x += 16 * side; m.lean = 5 * side; m.yaw = .55f * (float)std::cos(std::fmod(beats, 4.) * pi / 2); m.stride = .8f * (float)std::sin(std::fmod(beats, 2.) * pi); break;
	default: if (step % n == i) { m.hop = 40 * arc; m.yaw = spin; } else m.hop = 5 * arc; break;	// one after the other
	}
	return m;
}

void Media::drawFolk(Canvas& c, double beats, float in)
{
	const int n = (int)folk.size(), step = (int)std::floor(beats);
	const float f = (float)(beats - step), space = n > 4 ? 120 : n > 3 ? 140 : 160, floor_ = 430 + 260 * (1 - in);
	const float land = 7 * std::exp(-9 * f) * alive;
	// the rare ones: at the end of every sixteen beats, one after the other; somebody's first dance, at once and for a while
	int who = -1, able = 0;
	for (int k = 0; k < n; k++) able += buddies::rareOf(moves[(size_t)k]) >= 0;
	if (star >= 0 && clock - starAt < 7) who = star;
	else if (able && step % 16 >= 12) { int k = step / 16 % able; for (int j = 0; j < n; j++) if (buddies::rareOf(moves[(size_t)j]) >= 0 && !k--) who = j; }
	std::vector<buddies::Dancer> all;
	for (int i = 0; i < n; i++)
	{
		buddies::Move m;
		float x = W / 2 + (i - (n - 1) / 2.f) * space;
		if (alive > .5f)
		{
			if (who < 0) m = steps(beats, i, n, x);
			else if (i == who) perform(buddies::RARES[buddies::rareOf(moves[(size_t)i])].move, (float)(beats - std::floor(beats / 4) * 4), x, m);
			else	// the others clap, and look at them
			{
				m.pose = step & 1 ? buddies::Pose::Clap : buddies::Pose::Rest; m.was = step & 1 ? buddies::Pose::Rest : buddies::Pose::Clap; m.go = std::min(1.f, f * 2.6f);
				m.hop = 6 * 4 * f * (1 - f); m.yaw = i < who ? .35f : -.35f; m.look = m.yaw * .6f;
			}
		}
		m.hop *= alive;
		m.bob += land + (1 - alive) * 2 * (float)std::sin(clock * 2 + i);
		m.blink = std::fmod(clock + i * .77, 3.9) < .13;
		all.push_back({ &folk[(size_t)i], x, floor_, 226, m });
	}
	buddies::drawBuddies(c, all);	// (who isn't made yet comes in a frame later)
}

void Media::drawPhoto(Canvas& c, const Status& s)
{
	const float k = c.w / W;
	const int n = (int)lists[Photos].size();
	moving = false;
	if (!n)
	{
		art->background(c, art->topBg);
		art->status(c, s);
		sign(c, Tabs + Photos, W / 2, 190, 120, SUB);
		art->text(c, art->heavy, "No photos yet", W / 2, 290, 32, INK, 1);
		art->text(c, art->bold, "Put them in the folder \"pictures\" on your card", W / 2, 338, 20, SUB, 1);
		return;
	}
	const std::string path = lists[Photos][(size_t)sel[Photos]].path;
	const auto now = shelf.picture(path, Shelf::Photo, c.w, c.h);
	if (now && path != photoNow) { photoBefore = photoNow.empty() ? nullptr : photo; photo = now; photoNow = path; slidAt = clock; nextPhoto = std::max(nextPhoto, clock + 4); }
	if (now && n > 1) shelf.picture(lists[Photos][(size_t)((sel[Photos] + 1) % n)].path, Shelf::Photo, c.w, c.h);	// (the next one is ready)

	std::fill(c.px.begin(), c.px.end(), 0xff0c0a12u);
	auto put = [&](const Picture& p, float x) {
		const int dx = (int)std::lround(x);
		if (p.empty()) return;
		for (int y = 0; y < c.h && y < p.h; y++)
			for (int i = std::max(0, -dx); i < p.w && i + dx < c.w; i++)
			{
				const uint32_t q = p.px[(size_t)y * (size_t)p.w + (size_t)i];
				if (q >> 24 == 255) c.px[(size_t)y * (size_t)c.w + (size_t)(i + dx)] = q;
				else if (q >> 24) blend(c.px[(size_t)y * (size_t)c.w + (size_t)(i + dx)], q, 1);
			}
	};
	const float t = (float)(clock - slidAt) / .54f;
	if (photo)
	{
		const float gone = t >= 1 || !photoBefore ? 1 : 1 - std::pow(1 - std::max(0.f, t), 4.f);
		if (gone < 1) { moving = true; put(*photoBefore, -slideWay * gone * c.w); }
		else photoBefore = nullptr;
		put(*photo, slideWay * (1 - gone) * c.w);
		if (photo->empty()) art->text(c, art->heavy, "This photo can't be shown", W / 2, 220, 24, 0xffe9e4f5, 1);
	}
	if (show) return;
	Pen p(c);
	const std::string name = lists[Photos][(size_t)sel[Photos]].name + "   " + std::to_string(sel[Photos] + 1) + " of " + std::to_string(n);
	const float w = std::min(560.f, art->width(art->bold, name, (int)(17 * k + .5f)) / k) + 40;
	p.box(W / 2 - w / 2, 434, w, 34, 17, 0xaa0c0a12);
	art->text(c, art->bold, name, W / 2, 441, 17, 0xfff3efff, 1, 560);
}

void Media::drawFilm(Canvas& c, const Status& s)
{
	std::fill(c.px.begin(), c.px.end(), 0xff000000u);
	if (frame && film && film->w <= c.w && film->h <= c.h)
	{
		const int x = (c.w - film->w) / 2, y0 = (c.h - film->h) / 2;
		for (int y = 0; y < film->h; y++) std::copy(frame->begin() + (long)y * film->w, frame->begin() + (long)(y + 1) * film->w, c.px.begin() + (long)(y0 + y) * c.w + x);
	}
	else if (!watching())
	{
		// the one that is chosen, waiting
		const File& f = lists[Videos][(size_t)sel[Videos]];
		if (const auto p = shelf.picture(f.path, Shelf::Still, c.w, c.h)) if (p->w == c.w && p->h == c.h) c.px = p->px;
		const std::string say = message.empty() ? f.name : message;
		const float k = c.w / W, w = std::min(580.f, art->width(art->heavy, say, (int)(22 * k + .5f)) / k) + 44;
		Pen(c).box(W / 2 - w / 2, 416, w, 44, 22, 0xb00c0a12);
		art->text(c, art->heavy, say, W / 2, 426, 22, 0xfff3efff, 1, 580);
	}
	else art->text(c, art->heavy, "Just a moment", W / 2, 224, 24, 0xffe9e4f5, 1);
	if (paused || !watching()) { Pen(c).box(W / 2 - 46, H / 2 - 46, 92, 92, 46, 0xaa0c0a12); sign(c, Play, W / 2 + 3, H / 2, 44, 0xffffffff); }
	if (!watching() && !s.notice.empty()) art->text(c, art->heavy, s.notice, W / 2, 20, 20, 0xfff3efff, 1, 600);
}

void Media::drawVoice(Canvas& c, const Status& s)
{
	const float k = c.w / W;
	art->background(c, art->topBg);
	art->status(c, s);
	moving = false;
	const bool rec = mic.on(), on = mode == Clip;
	Heard h;
	if (rec) mic.newest(h.wave, Heard::WAVE); else if (on && out) out->hear(h);
	Pen p(c);
	p.box(30, 110, 580, 190, 40, faded(CARD, .85f), 2, EDGE);
	// what is said, as a line of bars from the middle outwards
	const int n = 41;
	for (int i = 0; i < n; i++)
	{
		const int from = std::abs(i - n / 2) * (Heard::WAVE / (n / 2 + 1));
		float most = 0;
		for (int j = 0; j < Heard::WAVE / (n / 2 + 1); j++) most = std::max(most, std::fabs(h.wave[Heard::WAVE - 1 - from - j]));
		const float tall = std::max(6.f, std::min(1.f, std::pow(most * (rec ? 4.f : 1.4f), .6f)) * 150 * (1 - .55f * std::abs(i - n / 2) / (n / 2.f)));
		const float t = i / (n - 1.f);
		p.box(56 + i * 12.95f, 205 - tall / 2, 8, tall, 4, rec ? 0xffee4b5e : t < .5f ? mix(0xff35b8ff, 0xff8a5cf0, t * 2) : mix(0xff8a5cf0, 0xffff7fc0, t * 2 - 1));
	}
	std::string big, small;
	if (rec) { big = minutes(mic.seconds()); small = "Recording"; }
	else if (sel[Voices] < (int)lists[Voices].size()) { big = lists[Voices][(size_t)sel[Voices]].name; small = std::string("Voice: ") + VOICES[voice].name; }
	else { big = "Say something"; small = "Press the red button, and again when you are done"; }
	if (!message.empty()) small = message; else if (!s.notice.empty()) small = s.notice;
	const Sprite& b = line(true, big, 40, k, INK, W - 60);
	blit(c, b, (int)(W / 2 * k) - b.w / 2, (int)(352 * k) - b.h / 2);
	// the red dot: there as long as the microphone listens, and only then
	if (rec) p.box(W / 2 - b.w / k / 2 - 32, 340, 26, 26, 13, 0xffee4b5e);
	art->text(c, art->bold, small, W / 2, 392, 21, message.empty() && s.notice.empty() ? SUB : ACCENT, 1, W - 40);
}

// ---- the lower screen -----------------------------------------------------------------------------------------------

void Media::bar(Canvas& c, float x, float y, float w)
{
	const double all = length(), now = film || opening ? filmAt : position();
	const float far = seekTo >= 0 ? seekTo : all > 0 ? (float)std::max(0., std::min(1., now / all)) : 0;
	Pen p(c);
	p.box(x, y - 5, w, 10, 5, TRACK);
	if (far > 0) p.box(x, y - 5, std::max(10.f, w * far), 10, 5, ACCENT);
	p.box(x + w * far - 12, y - 12, 24, 24, 12, ACCENT, 5, CARD);
}

void Media::drawRow(Canvas& c, int i, float y)
{
	const float k = c.w / W;
	const File& f = lists[at][(size_t)i];
	const bool on = i == sel[at];
	Pen p(c);
	if (at == Photos)
	{
		const float x = LEFT + i % 4 * CELL_X, w = 150, h = CELL_Y - 6;
		const int pw = (int)((w - 8) * k), ph = (int)((h - 8) * k);
		p.box(x, y, w, h, 16, on ? ACCENT : CARD, on ? 0 : 1, EDGE);
		if (auto pic = shelf.picture(f.path, Shelf::Thumb, pw, ph))
		{
			if (pic->empty()) { sign(c, Tabs + Photos, x + w / 2, y + h / 2, 34, SUB); return; }
			Sprite t(pw, ph);
			t.px = pic->px;
			roundOff(t, 12 * k);
			blit(c, t, (int)((x + 4) * k), (int)((y + 4) * k));
		}
		return;
	}
	const float h = rowStep(at) - 4;
	const bool now = at == Music ? f.path == current : at == Voices && mode == Clip && f.path == clip;
	p.box(LEFT, y, WIDE, h, 16, on ? PICK : CARD, on ? 3 : 1, on ? ACCENT : EDGE);
	if (at == Voices)
	{
		sign(c, now ? Seek : Play, LEFT + 28, y + h / 2, 20, now ? ACCENT : INK);
		art->text(c, art->heavy, f.name, LEFT + 56, y + 10, 19, INK, 0, 400);
		if (const Info* in = shelf.info(f.path)) art->text(c, art->bold, minutes(in->seconds + .5), LEFT + WIDE - 20, y + 12, 16, SUB, 2);
		return;
	}
	const bool film_ = at == Videos;
	const float iw = film_ ? 116 : 42, ih = film_ ? 66 : 42, ix = LEFT + 7, iy = y + (h - ih) / 2;
	const int pw = (int)(iw * k), ph = (int)(ih * k);
	const auto pic = shelf.picture(f.path, film_ ? Shelf::Still : Shelf::Cover, pw, ph);
	if (pic && !pic->empty())
	{
		Sprite t(pw, ph);
		t.px = pic->px;
		roundOff(t, 9 * k);
		blit(c, t, (int)(ix * k), (int)(iy * k));
	}
	else
	{
		uint32_t a, b;
		colorsOf(Picture(), f.path, a, b);
		p.box(ix, iy, iw, ih, 9, b);
		sign(c, film_ ? Tabs + Videos : Tabs + Music, ix + iw / 2, iy + ih / 2, film_ ? 30 : 24, 0xffffffff);
	}
	std::string artist;
	const std::string title = film_ ? f.name : titleOf(f.path, &artist);
	const Info* in = shelf.info(f.path);
	const float x = ix + iw + 14;
	const bool two = !artist.empty();
	art->text(c, art->heavy, title, x, y + (film_ ? 24 : two ? 4 : 13), 20, now ? ACCENT : INK, 0, film_ ? 380 : 430);
	if (two) art->text(c, art->bold, artist, x, y + 27, 15, SUB, 0, 430);
	if (in && in->seconds > 0) art->text(c, art->bold, minutes(in->seconds), LEFT + WIDE - 18, y + h / 2 - 10, 17, now ? ACCENT : SUB, 2);
}

void Media::drawList(Canvas& c)
{
	const float k = c.w / W;
	art->background(c, art->bottomBg);
	Pen p(c);
	if (watching())
	{
		const double all = length();
		art->text(c, art->heavy, lists[Videos][(size_t)sel[Videos]].name, W / 2, 84, 28, INK, 1, 560);
		art->text(c, art->bold, minutes(seekTo >= 0 ? seekTo * all : filmAt), 60, 162, 19, SUB);
		if (all > 0) art->text(c, art->bold, minutes(all), 580, 162, 19, SUB, 2);
		bar(c, 60, 218, 520);
	}
	else
	{
		float ly, lh;
		listBox(ly, lh);
		const int n = (int)lists[at].size(), per = at == Photos ? 4 : 1;
		const float st = rowStep(at);
		for (int r = (int)(scroll[at] / st); r * st < scroll[at] + lh; r++)
			for (int i = r * per; i < (r + 1) * per && i < n; i++) drawRow(c, i, ly + r * st - scroll[at]);
		// what stuck out above and below is papered over
		auto paper = [&](int from, int to) {
			const Picture& b = art->bottomBg;
			for (int y = std::max(0, from); y < std::min(c.h, to); y++)
				if (b.w == c.w && b.h == c.h) std::copy(b.px.begin() + (long)y * b.w, b.px.begin() + (long)(y + 1) * b.w, c.px.begin() + (long)y * c.w);
				else std::fill(c.px.begin() + (long)y * c.w, c.px.begin() + (long)(y + 1) * c.w, PAPER);
		};
		paper(0, (int)((ly - 3) * k)); paper((int)((ly + lh - 1) * k), c.h);
		if (farthest() > 0)
		{
			const float all = farthest() + lh, tall = std::max(30.f, lh * lh / all);
			p.box(W - 10, ly + (lh - tall) * scroll[at] / farthest(), 5, tall, 2.5f, faded(SUB, .6f));
		}
		if (!n && at != Voices)
		{
			static const char* const NONE[] = { "No songs yet", "No photos yet", "No videos yet" };
			art->text(c, art->heavy, NONE[at], W / 2, ly + lh / 2 - 34, 26, INK, 1);
			art->text(c, art->bold, std::string("They go in the folder \"") + FOLDERS[at] + "\" on your card", W / 2, ly + lh / 2 + 6, 18, SUB, 1);
		}
		if (!n && at == Voices) art->text(c, art->bold, "Your recordings come here", W / 2, ly + 84, 19, SUB, 1);
	}
	for (const Spot& s : spots())
	{
		const float mx = s.x + s.w / 2, my = s.y + s.h / 2;
		const bool pushed = down && held == s.what && s.what != Seek;
		if (s.what >= Effects)
		{
			const bool on = s.what - Effects == voice;
			p.box(s.x, s.y, s.w, s.h, 18, on ? ACCENT : pushed ? PICK : CARD, on ? 0 : 1, EDGE);
			art->text(c, art->heavy, VOICES[s.what - Effects].name, mx, s.y + 12, 18, on ? ON_ACCENT : INK, 1);
			continue;
		}
		if (s.what >= Tabs)
		{
			const bool on = s.what - Tabs == at;
			const char* name = TAB_NAMES[s.what - Tabs];
			const float w = art->width(art->heavy, name, (int)(18 * k + .5f)) / k + 32;
			p.box(s.x, s.y, s.w, s.h, 18, on ? ACCENT : pushed ? PICK : CARD, on ? 0 : 1, EDGE);
			sign(c, s.what, mx - w / 2 + 11, my, 23, on ? ON_ACCENT : INK);
			art->text(c, art->heavy, name, mx - w / 2 + 32, s.y + 11, 18, on ? ON_ACCENT : INK);
			continue;
		}
		if (s.what == Seek)
		{
			if (watching()) continue;
			const double all = length();
			art->text(c, art->bold, current.empty() ? "" : minutes(seekTo >= 0 ? seekTo * all : mode == Clip ? songAt : position()), 64, my - 9, 15, SUB, 2);
			if (all > 0 && !current.empty()) art->text(c, art->bold, minutes(all), 576, my - 9, 15, SUB);
			bar(c, 80, my, 480);
			continue;
		}
		if (s.what == Record)
		{
			p.box(s.x, s.y, s.w, s.h, 64, CARD, 3, pushed || mic.on() ? 0xffee4b5e : EDGE);
			if (mic.on()) p.box(mx - 24, my - 24, 48, 48, 12, 0xffee4b5e); else p.box(mx - 44, my - 44, 88, 88, 44, 0xffee4b5e);
			continue;
		}
		const bool lit = (s.what == Shuffle && shuffle) || (s.what == Dance && dance) || (s.what == Slides && show), main = s.what == Play && at != Voices;
		const bool going = film ? !paused : at == Voices ? mode == Clip : playing(), danger = s.what == Delete && sure;
		p.box(s.x, s.y, s.w, s.h, 24, danger ? 0xffee4b5e : lit || main ? ACCENT : pushed ? PICK : CARD, lit || main || danger ? pushed ? 4 : 0 : 2, pushed ? INK : EDGE);
		const uint32_t ink = danger ? 0xffffffff : lit || main ? ON_ACCENT : INK;
		if (s.what == Slides)
		{
			sign(c, Slides, s.x + 90, my, 36, ink);
			art->text(c, art->heavy, show ? "Stop" : "Slideshow", s.x + 122, my - 13, 22, ink);
			continue;
		}
		if (s.what == List) { art->text(c, art->heavy, "Back to the list", mx, my - 12, 20, INK, 1); continue; }
		const char* under = s.what == Dance ? "Dance" : s.what == Shuffle ? "Mix" : s.what == Back10 || s.what == On10 ? "10 s" : s.what == Delete ? sure ? "Really?" : "Delete" : at == Voices ? going ? "Stop" : "Play" : "";
		const float big = watching() && s.what == Play ? 56 : 38;
		sign(c, s.what == Play && going ? (int)Seek : s.what, mx + (s.what == Play && !going ? 2 : 0), *under ? my - 11 : my, big, ink);
		if (*under) art->text(c, art->heavy, under, mx, my + 14, 15, ink, 1);
	}
	if (at == Voices || watching() || message.empty() || at == Music) return;
	p.box(W / 2 - 200, 220, 400, 54, 27, ACCENT);
	art->text(c, art->heavy, message, W / 2, 235, 20, ON_ACCENT, 1, 370);
}

}
