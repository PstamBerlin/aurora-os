#include "air.h"
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <poll.h>
#include <random>
#include <sstream>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

namespace meet {

namespace {

double clockNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
bool there(const std::string& p) { struct stat s; return !stat(p.c_str(), &s); }
std::string slurp(const std::string& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }

bool spit(const std::string& path, const std::string& all)
{
	const std::string tmp = path + ".new";
	bool ok;
	{ std::ofstream f(tmp, std::ios::binary); f << all; f.flush(); ok = f.good(); }
	if (ok && !rename(tmp.c_str(), path.c_str())) return true;
	unlink(tmp.c_str());
	return false;
}

void dirs(const std::string& p) { for (size_t i = 1; i <= p.size(); i++) if (i == p.size() || p[i] == '/') mkdir(p.substr(0, i).c_str(), 0755); }

std::string dice(size_t n)
{
	static std::random_device r;
	std::string s;
	while (n--) s += (char)(r() & 255);
	return s;
}

std::string unhex(const std::string& s)
{
	std::string o;
	if (s.size() != 2 * BODY || s.find_first_not_of("0123456789abcdef") != std::string::npos) return o;
	for (size_t i = 0; i < s.size(); i += 2) o += (char)std::stoi(s.substr(i, 2), nullptr, 16);
	return o;
}

const std::string OFF(1, 0), ON(1, 1);
enum { ADV_ADDRESS = 0x2005, ADV_HOW = 0x2006, ADV_DATA = 0x2008, ADV = 0x200a, SCAN_HOW = 0x200b, SCAN = 0x200c };

}

int openChip()
{
#ifdef __linux__
	const int fd = socket(31, SOCK_RAW | SOCK_CLOEXEC, 1);		// AF_BLUETOOTH, BTPROTO_HCI
	if (fd < 0) return -1;
	struct { unsigned short family, dev, channel; } a = { 31, 0, 0 };
	// only events, and of those only: a command is done, a command was taken, something was heard
	struct { unsigned type, events[2]; unsigned short code; } f = { 1 << 4, { 1u << 0x0e | 1u << 0x0f, 1u << (0x3e - 32) }, 0 };
	if (bind(fd, (sockaddr*)&a, sizeof a) || setsockopt(fd, 0, 2, &f, sizeof f)) { close(fd); return -1; }
	return fd;
#else
	return -1;
#endif
}

Air::Air(const Options& given) : o(given) {}

Air::~Air()
{
	quiet();
	if (orders >= 0) { close(orders); unlink((o.run + "/do").c_str()); unlink((o.run + "/light").c_str()); }
}

bool Air::start(std::string& why)
{
	dirs(o.home);
	dirs(o.run);
	on = slurp(o.home + "/on").substr(0, 1) == "1";
	me = unhex(slurp(o.home + "/me").substr(0, 2 * BODY));
	atGate.load(slurp(o.home + "/gate"), (long)time(nullptr));
	lightAt = atGate.size() ? atol(slurp(o.home + "/light").c_str()) : 0;
	unlink((o.run + "/light").c_str());
	sockaddr_un a = {};
	a.sun_family = AF_UNIX;
	const std::string path = o.run + "/do";
	if (path.size() >= sizeof a.sun_path) { why = "the path is too long"; return false; }
	strcpy(a.sun_path, path.c_str());
	unlink(path.c_str());
	orders = socket(AF_UNIX, SOCK_DGRAM, 0);
	if (orders < 0 || bind(orders, (sockaddr*)&a, sizeof a) < 0) { why = "no socket for orders"; return false; }
	chmod(path.c_str(), 0600);
	fcntl(orders, F_SETFL, O_NONBLOCK);
	fcntl(orders, F_SETFD, FD_CLOEXEC);
	publish();
	return true;
}

void Air::order(const std::string& s)
{
	std::string in;
	if (s == "on" || s == "off")
	{
		if (on == (s == "on")) return;
		on = !on;
		spit(o.home + "/on", on ? "1\n" : "0\n");
		missing = -1;
		again = 0;
		if (!on) quiet();
	}
	else if (!s.compare(0, 3, "me ") && !unhex(s.substr(3)).empty())
	{
		if (me == unhex(s.substr(3))) return;
		me = unhex(s.substr(3));
		spit(o.home + "/me", s.substr(3) + "\n");	// (on the air with the next half)
	}
	// (by who they are: the same order twice, or one that comes late, never sends the next one away unseen)
	else if (!s.compare(0, 8, "welcome ") && atGate.size() && unhex(s.substr(8)) == atGate.next() && atGate.welcome(in)) { save(); if (!atGate.size()) light(0); }
	else if (s == "seen") light(0);
	publish();
}

bool Air::script(const char* what)
{
	if (helper > 0) return false;
	helper = fork();
	if (helper) return helper > 0;
	const int none = open("/dev/null", O_RDWR);
	for (int i = 0; i < 3; i++) dup2(none, i);
	execl("/bin/sh", "sh", o.script.c_str(), what, (char*)nullptr);
	_exit(127);
}

void Air::step(int ms)
{
	const double now = clockNow();
	if (helper > 0 && waitpid(helper, nullptr, WNOHANG)) helper = -1;
	const bool want = on && !me.empty(), up = there(o.banana + "/bluetoothd.pid");
	if (!want)
	{
		if (chip >= 0) quiet();
		if (ours && helper < 0)
		{
			// the player's own setting stays as it is: with Bluetooth on there, it stays on
			bool theirs = false;
			std::istringstream f(slurp(o.settings));
			for (std::string l, k, e, v; std::getline(f, l);) { std::istringstream w(l); k = e = v = ""; if (w >> k >> e >> v && k == "bluetooth" && e == "=") theirs = v == "on"; }
			if (theirs || !up || script("down")) ours = false;
		}
	}
	else if (!up)
	{
		if (chip >= 0) quiet();
		// asleep, or about to be: the sleep's own hook has it (bt-was-up) and brings it back. Else it is off, and we need it
		if (there(o.banana + "/bt-was-up")) missing = -1;
		else if (missing < 0) missing = now;
		else if (now - missing >= o.patience && helper < 0) { ours = script("up"); missing = now + 20; }
	}
	else
	{
		missing = -1;
		if (chip < 0 && now >= again && !begin(now)) { quiet(); again = now + 3; }	// (it is still waking up, or somebody else has it: soon again)
		if (chip >= 0 && now >= renewAt && !begin(now)) quiet();
		if (chip >= 0 && now >= checkAt)
		{
			// a search in Settings leaves the chip with its own way of looking, or with none
			checkAt = now + 30;
			if (!look()) { quiet(); again = now + 3; }
		}
		if (chip >= 0 && now >= turnAt)
		{
			turnAt = now + o.turn;
			which ^= 1;
			if (ask(ADV_DATA, (char)AD + half(me, id, which))) { quiet(); again = now + 3; }
		}
		if (chip >= 0) ms = std::min(ms, std::max(1, (int)((turnAt - clockNow()) * 1000)));
	}
	// The light. Never at once: on a quiet street it would say who that was. So it comes on some time later, by chance,
	// and only once for all who came meanwhile. (A clock that was put back must not keep it waiting for years)
	const long wall = (long)time(nullptr);
	if (lightAt > wall + o.latest) light(wall + o.latest);
	lit = on && lightAt && wall >= lightAt;
	publish();
	listen(ms);
	if (dirty) save();
}

void Air::listen(int ms)
{
	pollfd p[2] = { { orders, POLLIN, 0 }, { chip, POLLIN, 0 } };
	if (poll(p, chip >= 0 ? 2 : 1, ms) <= 0) return;
	char b[512];
	if (chip >= 0 && p[1].revents)
		for (int i = 0; i < 64; i++)		// (a room full of telephones must not keep us from our own turn)
		{
			const ssize_t n = recv(chip, b, sizeof b, MSG_DONTWAIT);
			if (n > 0) { event(std::string(b, (size_t)n), -1); continue; }
			if (!n || (errno != EAGAIN && errno != EINTR)) quiet();		// Bluetooth was switched off
			break;
		}
	if (p[0].revents) for (ssize_t n; (n = recv(orders, b, sizeof b, 0)) > 0;) order(std::string(b, (size_t)n));
}

// One event of the chip. Returns the answer to the command `code` (0 or its error), -1: it was something else
int Air::event(const std::string& p, int code)
{
	const auto at = [&](size_t i) { return i < p.size() ? (int)(unsigned char)p[i] : 0; };
	if (p.size() < 4 || at(0) != 4) return -1;
	if (at(1) == 0x0e && p.size() >= 7) return (at(4) | at(5) << 8) == code ? at(6) : -1;
	if (at(1) == 0x0f && p.size() >= 7) return (at(5) | at(6) << 8) == code && at(3) ? at(3) : -1;
	if (at(1) != 0x3e || at(3) != 2) return -1;
	size_t i = 5;
	for (int n = at(4); n > 0 && i + 9 <= p.size(); n--)
	{
		const size_t size = (size_t)at(i + 8);
		if (i + 9 + size > p.size()) break;
		std::string who, body;
		if (halves.add(p.substr(i + 9, size), (long)clockNow(), who, body) && who != id && atGate.come(body, me, (long)time(nullptr)))
		{
			dirty = true;
			if (!lightAt) light((long)time(nullptr) + o.late + (long)(std::random_device()() % (unsigned)(o.latest - o.late + 1)));
		}
		i += 10 + size;
	}
	return -1;
}

int Air::ask(int code, const std::string& body, double wait)
{
	std::string c = { 1, (char)(code & 255), (char)(code >> 8), (char)body.size() };
	c += body;
	if (send(chip, c.data(), c.size(), 0) != (ssize_t)c.size()) return -1;
	for (const double end = clockNow() + wait;;)
	{
		const int left = (int)((end - clockNow()) * 1000);
		pollfd p = { chip, POLLIN, 0 };
		if (left <= 0 || poll(&p, 1, left) < 0) return -1;
		if (!p.revents) continue;
		char b[512];
		const ssize_t n = recv(chip, b, sizeof b, MSG_DONTWAIT);
		if (n <= 0) { if (n < 0 && (errno == EAGAIN || errno == EINTR)) continue; return -1; }
		const int got = event(std::string(b, (size_t)n), code);
		if (got >= 0) return got;
	}
}

// only listens (nobody is asked anything), half of the time
bool Air::look()
{
	ask(SCAN, OFF + OFF);
	const char how[] = { 0, (char)160, 0, 80, 0, 0, 0 };
	return !ask(SCAN_HOW, std::string(how, sizeof how)) && !ask(SCAN, ON + OFF);
}

// a new address and id, and off we go: every 100 ms, on all three channels, nobody can connect
bool Air::begin(double now)
{
	if (chip < 0 && (chip = o.open()) < 0) return false;
	id = dice(3);
	std::string address = dice(6);
	address[5] = (char)(address[5] & 0x3f);		// a made-up one that can't be asked about
	std::string how("\xa0\0\xa0\0\x03\x01\0\0\0\0\0\0\0\x07\0", 15);
	ask(ADV, OFF);					// (an error only says that it wasn't on)
	ask(SCAN, OFF + OFF);
	if (ask(ADV_ADDRESS, address) || ask(ADV_HOW, how) || ask(ADV_DATA, (char)AD + half(me, id, 0)) || ask(ADV, ON) || !look()) return false;
	which = 0;
	turnAt = now + o.turn;
	renewAt = now + o.renew;
	checkAt = now + 30;
	return true;
}

void Air::quiet()
{
	if (chip < 0) return;
	if (ask(ADV, OFF, .3) >= 0) ask(SCAN, OFF + OFF, .3);
	close(chip);
	chip = -1;
}

void Air::save()
{
	dirty = false;
	spit(o.home + "/gate", atGate.save());
	publish();
}

std::string Air::state() const
{
	return std::string("on ") + (on ? "1" : "0") + "\nair " + (chip >= 0 ? "1" : "0") + "\nwaiting " + std::to_string(atGate.size()) + "\nlight " + (lit ? "1" : "0") + "\n";
}

void Air::light(long at)
{
	if (at == lightAt) return;
	lightAt = at;
	lit = false;
	if (at) spit(o.home + "/light", std::to_string(at) + "\n");
	else unlink((o.home + "/light").c_str());
}

void Air::publish()
{
	const std::string s = state();
	if (s == written || !spit(o.run + "/state", s)) return;
	written = s;
	// (bananad looks for this one: the console's own green light)
	if (lit) spit(o.run + "/light", "1\n");
	else unlink((o.run + "/light").c_str());
}

}
