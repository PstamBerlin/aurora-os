// Meetwork on the air (src/near/air.h): two consoles with pretend chips in one room. air-test
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../src/near/air.h"
using namespace meet;
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static std::string slurp(const std::string& p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }
static void put(const std::string& p, const std::string& s) { std::ofstream(p) << s; }
static std::string hex(const std::string& s) { std::string o; char t[3]; for (unsigned char c : s) { snprintf(t, sizeof t, "%02x", c); o += t; } return o; }

struct Chip		// answers as a chip does; what the others in the room say comes in while it scans
{
	int side = -1;
	std::atomic<bool> scan{false}, adv{false}, gone{false}, stop{false};
	std::atomic<int> refuse{0}, wrong{0}, opened{0};
	std::mutex m;
	std::string data, address;
	std::set<std::string> ids, addresses;
	std::vector<Chip*> room;
	std::vector<std::string> noise;		// whole events, as they are
	std::thread t;
	int open()
	{
		if (gone) return -1;
		shut();
		int s[2];
		if (socketpair(AF_UNIX, SOCK_DGRAM, 0, s)) return -1;
		side = s[1]; stop = false; opened++;
		t = std::thread([this] { run(); });
		return s[0];
	}
	void shut() { stop = true; if (t.joinable()) t.join(); if (side >= 0) close(side); side = -1; adv = scan = false; }
	~Chip() { shut(); }
	void run()
	{
		timeval w = { 0, 3000 };
		setsockopt(side, SOL_SOCKET, SO_RCVTIMEO, &w, sizeof w);
		size_t k = 0;
		while (!stop && !gone)
		{
			unsigned char b[300];
			const ssize_t n = recv(side, b, sizeof b, 0);
			if (n >= 4)
			{
				const int code = b[1] | b[2] << 8, size = b[3];
				if (b[0] != 1 || size != n - 4) wrong++;
				char bad = 0;
				if (code == refuse) bad = 0x0c;
				else if (code == 0x200c) { if (size != 2) wrong++; scan = b[4] == 1; }
				else if (code == 0x200a) { if (size != 1) wrong++; adv = b[4] == 1; }
				else if (code == 0x2005) { if (size != 6 || b[9] > 63 || adv) wrong++; std::lock_guard<std::mutex> l(m); address.assign((char*)b + 4, 6); addresses.insert(address); }
				else if (code == 0x2006) { if (size != 15 || (b[4] | b[5] << 8) < 160 || b[8] != 3 || adv) wrong++; }
				else if (code == 0x200b) { if (size != 7 || b[4] || scan) wrong++; }
				else if (code == 0x2008) { if (size != 32 || b[4] != 31) wrong++; std::lock_guard<std::mutex> l(m); data.assign((char*)b + 5, 31); ids.insert(data.substr(7, 3)); }
				else wrong++;
				const char a[] = { 4, 0x0e, 4, 1, (char)b[1], (char)b[2], bad };
				send(side, a, sizeof a, 0);
			}
			if (!scan) continue;
			for (Chip* c : room)
			{
				std::string d;
				{ std::lock_guard<std::mutex> l(c->m); if (c->adv) d = c->data; }
				if (d.empty()) continue;
				std::string e = { 2, 1, 3, 1, 9, 9, 9, 9, 9, 9, (char)d.size() };
				e += d + "\xc8";
				e = std::string("\x04\x3e") + (char)e.size() + e;
				send(side, e.data(), e.size(), 0);
			}
			if (!noise.empty()) { const std::string& e = noise[k++ % noise.size()]; send(side, e.data(), e.size(), 0); }
		}
	}
};

static std::string base;
struct Console
{
	Chip chip;
	Options o;
	std::unique_ptr<Air> air;
	explicit Console(const std::string& n)
	{
		const std::string d = base + "/" + n;
		mkdir(d.c_str(), 0755);
		o.home = d + "/home"; o.run = d + "/run"; o.banana = d; o.settings = d + "/settings.conf"; o.script = d + "/bluetooth";
		o.open = [this] { return chip.open(); };
		o.turn = .02; o.patience = .15;
		put(o.script, "echo $1 >> " + d + "/did\nif [ $1 = up ]; then echo 1 > " + d + "/bluetoothd.pid; else rm -f " + d + "/bluetoothd.pid; fi\n");
		put(d + "/bluetoothd.pid", "1");
		start();
	}
	void start() { air.reset(); air.reset(new Air(o)); std::string why; if (!air->start(why)) { printf("FAIL start: %s\n", why.c_str()); fails++; } }
	std::string did() const { return slurp(o.banana + "/did"); }
};
template <class F> static bool until(std::vector<Console*> all, F ok, double most = 4)
{
	for (const double end = now() + most; now() < end;) { for (Console* c : all) c->air->step(3); if (ok()) return true; }
	return false;
}

int main()
{
	char t[] = "/tmp/air-XXXXXX";
	base = mkdtemp(t);
	buddies::Dice r(77);
	const auto one = [&] { Visitor v; v.who.id = 1; buddies::randomFace(v.who, r); v.greeting = r(NGREETINGS); v.dance = r(64); v.piece = r(16); return body(v); };
	const std::string mine = one(), yours = one();
	{
		Console a("a"), b("b");
		a.chip.room = { &b.chip, &a.chip };	// (one's own echo, too)
		b.chip.room = { &a.chip };
		// events that are cut off, that promise more than they hold, that aren't ours
		for (int i = 0; i < 300; i++)
		{
			std::string e;
			for (int k = r(60); k > 0; k--) e += (char)r(256);
			if (i % 2) { e = std::string("\x04\x3e\x20\x02", 4) + (char)r(8) + e; }
			if (e.empty()) e = "\x04";
			if (e.size() > 2 && e[0] == 4 && (e[1] == 0x0e || e[1] == 0x0f)) e[1] = 1;
			a.chip.noise.push_back(e);
		}
		// nothing is said before it is switched on, and nothing without a Starfolk
		until({ &a, &b }, [] { return false; }, .1);
		CHECK(!a.chip.opened && a.air->state() == "on 0\nair 0\nwaiting 0\nlight 0\n" && slurp(a.o.run + "/state") == a.air->state());
		a.air->order("on");
		until({ &a, &b }, [] { return false; }, .1);
		CHECK(!a.chip.opened);
		a.air->order("me " + hex(mine));
		b.air->order("me nonsense"); b.air->order("me " + hex(yours)); b.air->order("on"); b.air->order("welcome"); b.air->order("welcome " + hex(yours)); b.air->order("");
		CHECK(until({ &a, &b }, [&] { return a.air->gate().size() == 1 && b.air->gate().size() == 1; }));
		until({ &a, &b }, [] { return false; }, .3);
		CHECK(a.air->gate().size() == 1 && b.air->gate().size() == 1);		// once, and never oneself
		CHECK(slurp(a.o.home + "/gate").find("w " + hex(yours)) == 0 && slurp(b.o.home + "/gate").find("w " + hex(mine)) == 0);
		CHECK(slurp(a.o.run + "/state") == "on 1\nair 1\nwaiting 1\nlight 0\n");
		CHECK(!a.chip.wrong && !b.chip.wrong && a.chip.ids.size() == 1);
		a.air->order("welcome"); a.air->order("welcome " + hex(mine));		// (nobody is taken from the gate but the one that is meant)
		CHECK(a.air->gate().size() == 1);
		a.air->order("welcome " + hex(yours));
		CHECK(a.air->gate().size() == 0 && slurp(a.o.home + "/gate").find("w ") == std::string::npos);
		// started again: still on, and who was here isn't new
		a.start();
		CHECK(until({ &a, &b }, [&] { return a.chip.adv && a.chip.scan; }));
		until({ &a, &b }, [] { return false; }, .3);
		CHECK(a.air->gate().size() == 0);
		// off: silence at once, and Bluetooth stays as it was
		a.air->order("off");
		CHECK(!a.chip.adv && !a.chip.scan && slurp(a.o.home + "/on") == "0\n" && slurp(a.o.run + "/state") == "on 0\nair 0\nwaiting 0\nlight 0\n");
		until({ &a, &b }, [] { return false; }, .1);
		CHECK(a.did().empty());
	}
	{	// Bluetooth is off: after a while it is switched on, but not in a sleep; and off again after us
		Console a("c");
		a.o.home += "2";
		unlink((a.o.banana + "/bluetoothd.pid").c_str());
		put(a.o.banana + "/bt-was-up", "");
		a.air->order("me " + hex(mine)); a.air->order("on");
		until({ &a }, [] { return false; }, .4);
		CHECK(a.did().empty());
		unlink((a.o.banana + "/bt-was-up").c_str());
		CHECK(until({ &a }, [&] { return a.chip.adv && a.chip.scan; }) && a.did() == "up\n");
		a.air->order("off");
		CHECK(until({ &a }, [&] { return a.did() == "up\ndown\n" && access((a.o.banana + "/bluetoothd.pid").c_str(), F_OK); }));
		a.air->order("on");
		CHECK(until({ &a }, [&] { return a.chip.adv && a.chip.scan; }));
		put(a.o.settings, "volume = 5\nbluetooth = on\n");	// the player switched it on themselves meanwhile
		a.air->order("off");
		until({ &a }, [] { return false; }, .3);
		CHECK(a.did() == "up\ndown\nup\n");
	}
	{	// the light: not when they come but later, once, out when somebody looked, and as it was after a new start
		Console a("l"), b("m");
		a.chip.room = { &b.chip };
		a.o.late = 2; a.o.latest = 3;
		a.start();
		const std::string file = a.o.run + "/light", kept = a.o.home + "/light";
		const auto there = [](const std::string& p) { return !access(p.c_str(), F_OK); };
		a.air->order("me " + hex(mine)); a.air->order("on"); b.air->order("me " + hex(yours)); b.air->order("on");
		CHECK(until({ &a, &b }, [&] { return a.air->gate().size() == 1; }));
		until({ &a, &b }, [] { return false; }, .3);
		CHECK(!there(file) && a.air->state().find("light 0") != std::string::npos);
		const long at = atol(slurp(kept).c_str()), wall = (long)time(nullptr);
		CHECK(at >= wall && at <= wall + 3);
		CHECK(until({ &a, &b }, [&] { return there(file); }, 5) && (long)time(nullptr) >= at && a.air->state().find("light 1") != std::string::npos);
		a.air->order("off"); until({ &a }, [] { return false; }, .05); CHECK(!there(file));
		a.air->order("on"); CHECK(until({ &a, &b }, [&] { return there(file); }));
		a.start(); CHECK(!there(file)); CHECK(until({ &a, &b }, [&] { return there(file); }));
		a.air->order("seen"); CHECK(!there(file) && !there(kept) && a.air->gate().size() == 1);
		until({ &a, &b }, [] { return false; }, .2); CHECK(!there(file));	// (the same visitor is no news)
		put(kept, std::to_string(wall + 99999999) + "\n");		// the clock was put back
		a.start(); until({ &a, &b }, [] { return false; }, .05);
		CHECK(atol(slurp(kept).c_str()) <= (long)time(nullptr) + 3);
		a.air->order("welcome " + hex(yours)); CHECK(!there(kept) && !a.air->gate().size());
		const Options as_it_is;
		CHECK(as_it_is.late >= 600 && as_it_is.latest >= 2 * as_it_is.late);
		a.air.reset(); b.air.reset(); a.chip.shut(); b.chip.shut();	// (they hear each other: both silent before either is gone)
	}
	for (int code : { 0x2005, 0x2006, 0x2008, 0x200a, 0x200b, 0x200c })	// a chip that says no: it says so, and tries again
	{
		Console a("d" + std::to_string(code));
		a.chip.refuse = code;
		a.air->order("me " + hex(mine)); a.air->order("on");
		until({ &a }, [] { return false; }, .1);
		CHECK(a.air->state() == "on 1\nair 0\nwaiting 0\nlight 0\n" && a.chip.opened == 1);
	}
	{	// Bluetooth goes away in the middle and comes back; a new address and id with every renewal
		Console a("e");
		a.o.renew = .1;
		a.start();
		a.air->order("me " + hex(mine)); a.air->order("on");
		CHECK(until({ &a }, [&] { return a.chip.ids.size() >= 3; }) && a.chip.addresses.size() >= 3 && !a.chip.wrong);
		a.chip.gone = true;
		a.chip.shut();
		CHECK(until({ &a }, [&] { return a.air->state().find("air 0") != std::string::npos; }));
		a.chip.gone = false;
		CHECK(until({ &a }, [&] { return a.air->state().find("air 1") != std::string::npos; }, 6));
	}
	if (!fails) { system(("rm -rf " + base).c_str()); printf("Meetwork on the air: all right\n"); }
	else printf("(files: %s)\n", base.c_str());
	return fails != 0;
}
