// Friends (src/near): consoles made up here find each other over this computer's own network, become friends, write,
// draw and call. And those who are no friends, or send nonsense, get nothing.
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include "near/box.h"
#include "near/link.h"
#include "near/voice.h"

using namespace near;

static int bad = 0;
static std::string here = "tests";	// this test's own folder
static void check(bool ok, const char* what) { if (!ok) { printf("FAILED: %s\n", what); bad++; } }

struct Tin : Audio		// says a packet every time it is asked, up to ten, and keeps what it is given
{
	bool on = false;
	int starts = 0, left = 0;
	std::vector<std::string> got;
	bool start() override { on = true; starts++; left = 10; return true; }
	void stop() override { on = false; }
	bool take(std::string& p) override { if (!left) return false; left--; p = "voice" + std::to_string(left); return true; }
	void give(const std::string& p) override { got.push_back(p); }
};

struct Console
{
	Tin tin;
	Options o;
	std::unique_ptr<Link> link;
	Console(const std::string& dir, const std::string& name, int port, std::vector<int> others, char face)
	{
		o.home = dir + "/" + name + "/home"; o.run = dir + "/" + name + "/run"; o.port = port; o.game = dir + "/" + name + "/game";
		for (int p : others) o.to.push_back({ "127.0.0.1", p });
		wake();
		link->order("me " + name + "\t" + hex(std::string(FACE, face)));
	}
	void wake() { link.reset(new Link(o, &tin)); std::string why; if (!link->start(why)) { printf("%s\n", why.c_str()); exit(1); } }
	bool says(const std::string& s) const { return link->state().find(s) != std::string::npos; }
	std::string id() const { return hex(link->print()).substr(0, 16); }
	std::string cell(const std::string& row, size_t n) const	// of the first line that starts so
	{
		const std::string s = "\n" + link->state();
		const size_t at = s.find("\n" + row + "\t");
		if (at == std::string::npos) return "";
		const std::vector<std::string> c = cells(s.substr(at + 1, s.find('\n', at + 1) - at - 1));
		return n < c.size() ? c[n] : "";
	}
};

static bool until(std::vector<Console*> all, double seconds, const std::function<bool()>& done)
{
	const double end = clockNow() + seconds;
	while (clockNow() < end)
	{
		for (Console* c : all) if (c->link) c->link->step(3);
		if (done()) return true;
	}
	return false;
}

static std::string read(const std::string& p) { std::ifstream f(p, std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), {}); }

static int connectTo(int port)
{
	sockaddr_in a = {};
	a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); inet_aton("127.0.0.1", &a.sin_addr);
	const int fd = socket(AF_INET, SOCK_STREAM, 0);
	if (connect(fd, (sockaddr*)&a, sizeof a)) { close(fd); return -1; }
	return fd;
}

static void bytes()
{
	Drawing d, e;
	for (int i = 0; i < 5000; i++) d.px[(size_t)(i * 37 % (WIDE * HIGH))] = (uint8_t)(i % COLORS);
	check(unpack(pack(d), e) && e.px == d.px, "a drawing packed and unpacked is the same");
	check(pack(d).size() < FRAME - 100, "and fits in a frame");
	std::string worst = pack(d);
	for (size_t i = 0; i < d.px.size(); i++) d.px[i] = i & 1 ? 3 : 5;
	worst = pack(d);
	check(worst.size() < FRAME - 100, "the busiest drawing there can be fits, too");
	check(!unpack(worst + "x", e) && !unpack(worst.substr(0, 900), e) && !unpack("", e) && !unpack("SLD1", e), "a drawing too long or too short is none");

	Note n, m;
	n.when = 5; n.mine = true; n.id = "0123456789abcdef"; n.text = "a\\n\nb\tc\\";
	check(parse(line(n).substr(0, line(n).size() - 1), m) && m.text == "a\\n\nb c\\" && m.mine && !m.drawn && m.id == n.id, "a note's line reads back as it was");
	check(!parse("", m) && !parse("1\t>\t../../etc/pass\tt\t1\thi", m), "a line that isn't one, or with a made-up id, is left out");
	check(clean("a\x01\x7f\xff" "b\xc3\xa4\xc3", 99) == "ab\xc3\xa4" && clean("\xc3\xa4\xc3\xa4", 3) == "\xc3\xa4" && clean("a\nb", 9) == "ab" && clean("a\nb", 9, true) == "a\nb", "words from outside: whole letters only");

	std::string in = frame('T', "one") + frame('P', ""), body;
	char kind;
	check(next(in, kind, body) == 1 && kind == 'T' && body == "one" && next(in, kind, body) == 1 && kind == 'P' && body.empty() && next(in, kind, body) == 0, "frames come apart as they went together");
	in = "GET / HTTP/1.1\r\n";
	check(next(in, kind, body) == -1, "something that isn't ours is seen as that");
}

static void voices()
{
	// a voice-like sound there and back
	int16_t part[PART], back[PART];
	Squeeze s;
	double off = 0, all = 0;
	for (int k = 0; k < 50; k++)
	{
		for (int i = 0; i < PART; i++) { const double t = (k * PART + i) / (double)VOICE_RATE; part[i] = (int16_t)(6000 * std::sin(t * 1400) + 2500 * std::sin(t * 5200)); }
		const std::string p = squeeze(part, s);
		check(p.size() == PACKET && unsqueeze(p, back), "a packet is packed");
		if (k) for (int i = 0; i < PART; i++) { off += std::pow(part[i] - back[i], 2); all += std::pow(part[i], 2); }
	}
	check(10 * std::log10(all / off) > 20, "and sounds as it did (more than 20 dB over its noise)");
	check(!unsqueeze("", back) && !unsqueeze(std::string(PACKET, '\xff'), back), "nonsense is no sound");

	// the friend's voice from the speakers comes back in quietly; your own over silence stays
	auto loud = [](const int16_t* p) { double a = 0; for (int i = 0; i < PART; i++) a += (double)p[i] * p[i]; return std::sqrt(a / PART); };
	auto wave = [](int16_t* p, int k, double how) { for (int i = 0; i < PART; i++) p[i] = (int16_t)(how * std::sin((k * PART + i) * .2)); };
	double echo = 0, own = 0, wearing = 0;
	{ Hush h; for (int k = 0; k < 30; k++) { wave(part, k, 8000); h.played(part); wave(part, k, 1200); h.heard(part); echo = loud(part); } }
	{ Hush h; for (int k = 0; k < 30; k++) { wave(part, k, 0); h.played(part); wave(part, k, 1200); h.heard(part); own = loud(part); } }
	{ Hush h; h.phones = true; for (int k = 0; k < 30; k++) { wave(part, k, 8000); h.played(part); wave(part, k, 1200); h.heard(part); wearing = loud(part); } }
	check(echo < own * .1 && wearing > own * .95, "the speakers' sound is hushed, your own isn't, and headphones need none of it");
}

// Two friends who don't share a Wi-Fi, and a mailbox on this computer (mailbox-server.py)
static void farAway(Console& a, Console& b, const std::string& dir)
{
	const std::string post = dir + "/post", ia = a.id(), ib = b.id();
	mkdir(post.c_str(), 0755);
	const pid_t server = fork();
	if (!server) { execlp("python3", "python3", "-I", (here + "/mailbox-server.py").c_str(), post.c_str(), (char*)nullptr); _exit(1); }
	for (int i = 0; i < 100 && read(post + "/port").empty(); i++) usleep(100000);
	const std::string url = "http://127.0.0.1:" + read(post + "/port");
	const auto before = a.o;
	for (Console* c : { &a, &b })
	{
		c->link.reset();
		c->o.mailbox = dir + "/mailbox"; c->o.grace = 1; c->o.every = 1;
		c->o.to = { { "127.0.0.1", 9 } };	// (nobody: another Wi-Fi)
	}
	a.wake(); b.wake();
	check(!a.says("far\t"), "without a mailbox nothing is said of one");
	{ std::ofstream f(dir + "/mailbox"); f << url << "\nsb_publishable_test\n"; }
	a.link.reset(); a.wake(); b.link.reset(); b.wake();
	auto lies = [&] { std::vector<Letter> all; std::istringstream in(read(post + "/letters")); for (Letter l; in >> l.id >> l.box >> l.what;) all.push_back(l); return all; };
	auto notes = [&](Console& c, const std::string& id) { return read(c.o.home + "/" + id + "/notes"); };
	auto count = [&](Console& c, const std::string& id, const std::string& what) { int n = 0; const std::string s = notes(c, id); for (size_t i = 0; (i = s.find(what, i)) != std::string::npos; i++) n++; return n; };

	a.link->order("text " + ib + "\nfrom far away");
	until({ &a, &b }, 4, [] { return false; });
	check(a.says("far\t0") && lies().empty(), "far away is off until it is turned on: nothing leaves the console");
	a.link->order("far on");
	b.link.reset();
	check(until({ &a }, 8, [&] { return lies().size() == 1 && notes(a, ib).find("\tt\t2\tfrom far away") != std::string::npos; }), "on: the message waits in the mailbox, and its writer knows");
	const Letter first = lies().empty() ? Letter() : lies()[0];
	check(first.box.size() == 32 && first.what.size() == 720 && first.what.find("far") == std::string::npos && ia.find(first.box.substr(0, 8)) == std::string::npos && ib.find(first.box.substr(0, 8)) == std::string::npos,
		"locked, as long as any short one, and its address is nobody's name");
	Drawing d, e;
	for (size_t i = 0; i < d.px.size(); i++) d.px[i] = i & 1 ? 3 : 5;	// (the longest there can be)
	{ std::ofstream f(dir + "/far.draw", std::ios::binary); f << pack(d); }
	a.link->order("draw " + ib + " " + dir + "/far.draw");
	check(until({ &a }, 8, [&] { return lies().size() == 2; }) && lies()[1].what.size() < 90000, "the busiest drawing fits, too");

	// the writer's console is off when the friend's comes on: that is what the mailbox is for
	a.link.reset(); a.wake(); a.link.reset();
	b.wake();
	const int fresh = atoi(b.cell("friend", 5).c_str());
	until({ &b }, 3, [] { return false; });
	check(b.says("far\t0") && lies().size() == 2, "the friend has to turn it on, too");
	b.link->order("far on");
	check(until({ &b }, 8, [&] { return atoi(b.cell("friend", 5).c_str()) == fresh + 2; }), "then both get there");
	check(count(b, ia, "from far away") == 1, "as it was written");
	Note n;
	{ std::istringstream in(notes(b, ia)); for (std::string l; std::getline(in, l);) parse(l, n); }
	check(n.drawn && !n.mine && unpack(read(b.o.home + "/" + ia + "/" + n.id + ".draw"), e) && e.px == d.px, "dot for dot");
	check(until({ &b }, 8, [&] { const auto l = lies(); return l.size() == 1 && l[0].box != first.box; }), "and are deleted from the mailbox: only the word that they came is left in the other one");
	a.wake();
	check(until({ &a, &b }, 8, [&] { return lies().empty() && count(a, ib, "\tt\t1\tfrom far away") == 1; }), "the writer hears it, and the mailbox is empty");

	// somebody at the server: the same letter again, one with a dot changed, one in the wrong mailbox, and rubbish
	if (first.what.size() == 720)
	{
		Box forger(url, "sb_publishable_test");
		std::string other = first.what;
		other[200] = other[200] == 'A' ? 'B' : 'A';
		const int had = atoi(b.cell("friend", 5).c_str()), hadA = atoi(a.cell("friend", 5).c_str());
		const std::string toA = hex(std::string(16, 'x'));
		for (const std::string& w : { first.what, other, std::string("AAAA"), std::string(720, 'A') }) forger.post("", first.box, w);
		forger.post("", toA, first.what);
		until({ &a, &b }, 5, [] { return false; });
		check(atoi(b.cell("friend", 5).c_str()) == had && atoi(a.cell("friend", 5).c_str()) == hadA && count(b, ia, "from far away") == 1, "a letter sent twice comes once, and a changed one or rubbish not at all");
		check(until({ &a, &b }, 8, [&] { const auto l = lies(); return l.size() == 1 && l[0].box == toA; }), "and none of it is left in the friend's mailbox");
	}

	// the server is away for a while
	{ std::ofstream f(post + "/broken"); }
	b.link->order("text " + ia + "\nafter the storm");
	check(until({ &a, &b }, 8, [&] { return a.says("far\t2") && b.says("far\t2"); }), "a mailbox that doesn't answer is said");
	unlink((post + "/broken").c_str());
	check(until({ &a, &b }, 40, [&] { return count(a, ib, "after the storm") == 1; }) && a.says("far\t1"), "and what was written gets there afterwards");

	// a console that looks once in ten minutes, as if it had slept: asked, it looks at once and says when all is done
	a.link->order("far on");
	b.link.reset(); b.o.every = 600; b.wake();
	const std::string asked = b.o.run + "/looked";
	until({ &b }, 2, [] { return false; });
	check(read(asked).empty(), "nobody asked it to look: it says nothing of it");
	auto forB = [&] { int n = 0; for (const Letter& l : lies()) n += l.box == first.box; return n; };
	a.link->order("text " + ib + "\nwhile you slept");
	check(until({ &a }, 8, [&] { return forB() == 1; }), "a message for a console that sleeps lies in the mailbox");
	until({ &b }, 2, [] { return false; });
	check(!count(b, ia, "while you slept"), "and isn't fetched before its time");
	b.link->look();
	check(until({ &b }, 3, [&] { return !read(asked).empty(); }) && count(b, ia, "while you slept") == 1, "asked to look, it has the message within a moment");
	{ const auto l = lies(); check(!forB() && l.size() == 2, "and by the time it says so the mailbox has let go of it, and the writer can hear that it came"); }
	const std::string one = read(asked);
	{ std::ofstream f(post + "/broken"); }
	b.link->look();
	until({ &b }, 9, [] { return false; });		// (tried again after 2 and 4 seconds, and then only after 8)
	check(read(asked) == one, "a mailbox that doesn't answer: it doesn't say it has looked");
	unlink((post + "/broken").c_str());
	b.link->look();
	check(until({ &b }, 3, [&] { return read(asked) != one && !read(asked).empty(); }), "asked again, it doesn't wait until it would have tried");
	b.link.reset(); b.o.every = 1; b.wake();
	a.link->order("far off"); b.link->order("far off");
	b.link->order("text " + ia + "\nnot this one");
	const size_t was = lies().size();
	until({ &a, &b }, 3, [] { return false; });
	check(a.says("far\t0") && lies().size() <= was && !count(a, ib, "not this one"), "off again: nothing leaves any more");
	check(!Box::right("http://example.org", "k") && !Box::right("https://exa mple.org", "k") && !Box::right("https://x.org/\r\nA: b", "k") && !Box::right("https://x.org", "k\r\nHost: y") && Box::right("https://x.supabase.co", "sb_publishable_1-_"),
		"only https, and nothing smuggled into it");

	kill(server, SIGTERM);
	for (Console* c : { &a, &b })
	{
		c->link.reset();
		c->o.to = before.to; c->o.mailbox.clear(); c->o.grace = before.grace; c->o.every = before.every;
		c->wake();
	}
	check(until({ &a, &b }, 25, [&] { return count(a, ib, "not this one") == 1; }), "back on one Wi-Fi it goes from console to console again");
}

int main(int argc, char** argv)
{
	signal(SIGPIPE, SIG_IGN);
	if (const char* end = strrchr(argv[0], '/')) here.assign(argv[0], (size_t)(end - argv[0]));
	const std::string dir = argc > 1 ? argv[1] : "/tmp/near-test";
	if (dir.size() > 4) { const std::string rm = "rm -rf '" + dir + "'"; if (system(rm.c_str())) return 1; }
	mkdir(dir.c_str(), 0755);
	bytes();
	voices();

	const int P = 27000 + (int)(getpid() % 2000) * 3;
	Console a(dir, "Ada", P, { P, P + 1, P + 2 }, 1), b(dir, "Ben", P + 1, { P, P + 1, P + 2 }, 2), c(dir, "Cleo", P + 2, { P, P + 1, P + 2 }, 3);
	const std::vector<Console*> all = { &a, &b, &c };
	std::string ia = a.id(), ib = b.id(), ic = c.id();

	// nobody is told of until the page for it is open on both
	b.link->order("meet on");
	until(all, 2, [] { return false; });
	check(!a.says("seen\t") && !b.says("seen\t"), "a console that isn't adding a friend neither sees nor is seen");
	a.link->order("meet on");
	check(until(all, 5, [&] { return a.says("\tBen\t") && b.says("\tAda\t"); }), "two that both are see each other");
	check(!c.says("seen\t"), "and the third one doesn't");

	// one says no
	a.link->order("ask " + a.cell("seen", 1));
	check(until(all, 5, [&] { return a.cell("pair", 1) == "compare" && b.cell("pair", 1) == "compare"; }), "asked: both show a code");
	const std::string six = a.cell("pair", 4);
	check(six.size() == 6 && six == b.cell("pair", 4), "it is the same six digits");
	a.link->order("yes");
	until(all, .5, [] { return false; });
	check(!a.says("friend\t") && !b.says("friend\t"), "one yes is not enough");
	b.link->order("no");
	check(until(all, 5, [&] { return a.cell("pair", 1) == "failed"; }) && !a.says("friend\t"), "a no is a no");

	// both ask at once, both say yes
	a.link->order("no"); a.link->order("meet on"); b.link->order("meet on");
	until(all, 5, [&] { return a.says("seen\t") && b.says("seen\t"); });
	a.link->order("ask " + a.cell("seen", 1)); b.link->order("ask " + b.cell("seen", 1));
	check(until(all, 8, [&] { return a.cell("pair", 1) == "compare" && b.cell("pair", 1) == "compare"; }) && a.cell("pair", 4) == b.cell("pair", 4), "both asked at once: still one code");
	a.link->order("yes"); b.link->order("yes");
	check(until(all, 5, [&] { return a.says("friend\t" + ib + "\tBen") && b.says("friend\t" + ia + "\tAda"); }), "both yes: friends, with names");
	check(a.cell("friend", 3) == hex(std::string(FACE, 2)) && a.cell("friend", 4) == "1" && !a.says("meet\t"), "with the Starfolk, there, and the page is closed again");

	// words, and a drawing
	a.link->order("text " + ib + "\nHello\nBen \xc3\xa4!");
	check(until(all, 5, [&] { return b.cell("friend", 5) == "1"; }), "a message arrives");
	check(read(b.o.home + "/" + ia + "/notes").find("Hello\\nBen \xc3\xa4!") != std::string::npos, "as it was written");
	check(until(all, 5, [&] { return read(a.o.home + "/" + ib + "/notes").find("\tt\t1\t") != std::string::npos; }), "and the writer knows it got there");
	Drawing d, e;
	d.px[777] = 4; d.px[40000] = 9;
	{ std::ofstream f(dir + "/one.draw", std::ios::binary); f << pack(d); }
	b.link->order("draw " + ia + " " + dir + "/one.draw");
	check(until(all, 5, [&] { return a.cell("friend", 5) == "1"; }), "a drawing arrives");
	Note n;
	{ std::istringstream in(read(a.o.home + "/" + ib + "/notes")); for (std::string l; std::getline(in, l);) parse(l, n); }
	check(n.drawn && !n.mine && unpack(read(a.o.home + "/" + ib + "/" + n.id + ".draw"), e) && e.px == d.px, "dot for dot");
	a.link->order("read " + ib);
	check(a.cell("friend", 5) == "0", "looked at: not new any more");

	// a new name is told to friends
	b.link->order("me Benny\t" + hex(std::string(FACE, 7)));
	check(until(all, 5, [&] { return a.says("\tBenny\t" + hex(std::string(FACE, 7))); }), "a new name and Starfolk are seen at the friend's");

	// calls
	a.link->order("call " + ib);
	check(until(all, 5, [&] { return b.cell("call", 2) == "ringing"; }) && a.cell("call", 2) == "calling" && !a.tin.on && !b.tin.on, "a call rings, and nobody is listened to before it is answered");
	b.link->order("answer");
	check(until(all, 5, [&] { return a.tin.got.size() == 10 && b.tin.got.size() == 10; }) && a.cell("call", 2) == "talking", "answered: both hear each other");
	b.link->order("hang");
	check(until(all, 5, [&] { return a.cell("call", 1).empty(); }) && !a.tin.on && !b.tin.on, "hung up: both microphones are off");
	b.link->order("call " + ia);
	until(all, 5, [&] { return a.cell("call", 2) == "ringing"; });
	a.link->order("hang");
	check(until(all, 5, [&] { return b.says("Ada can't talk now"); }) && a.tin.starts == 1, "a call not taken");
	{ std::ofstream f(b.o.game); f << "1"; }
	a.link->order("call " + ib);
	check(until(all, 5, [&] { return a.says("Benny is playing a game"); }) && !b.says("call\t"), "a game isn't rung into");
	unlink(b.o.game.c_str());

	// away, written to, and back
	b.link.reset();
	check(until(all, 20, [&] { return a.cell("friend", 4) == "0"; }), "one that went off isn't here");
	a.link->order("text " + ib + "\nfor later");
	check(!read(a.o.home + "/" + ib + "/notes").empty(), "a message to them is kept");
	// (a console hears what it calls out itself, too, as on a real Wi-Fi: it must not take itself for its friend)
	a.link.reset(); a.o.to.push_back({ "127.0.0.1", a.o.port }); a.wake();
	until({ &a }, 6, [] { return false; });
	check(a.link->called() == 0 && a.cell("friend", 4) == "0", "its own call isn't its friend's");
	a.o.to.pop_back();
	a.link.reset(); a.wake();
	b.wake();
	check(until(all, 25, [&] { return b.cell("friend", 5) == "2"; }), "and gets there when they are back, though this one was off in between");
	check(until(all, 5, [&] { return a.cell("friend", 6).find(".0") != std::string::npos; }), "known as there");
	check(b.says("\tAda\t") && a.says("\tBenny\t"), "friends stay friends");

	farAway(a, b, dir);

	// Cleo is nobody's friend: a line to Ada's door, and nothing of it is taken
	int port = 0;
	{
		// (where the door is: what Ada calls out)
		const int u = socket(AF_INET, SOCK_DGRAM, 0);
		sockaddr_in at = {};
		at.sin_family = AF_INET; at.sin_port = 0; inet_aton("127.0.0.1", &at.sin_addr);
		if (bind(u, (sockaddr*)&at, sizeof at)) return 1;
		socklen_t len = sizeof at;
		getsockname(u, (sockaddr*)&at, &len);
		a.link.reset(); a.o.to.push_back({ "127.0.0.1", ntohs(at.sin_port) }); a.wake();
		until({ &a }, .3, [] { return false; });
		char got[600];
		const ssize_t size = recv(u, got, sizeof got, 0);
		check(size == 15 + 32 * 6 && std::string(got, (size_t)size).find("Ada") == std::string::npos && std::string(got, (size_t)size).find(a.link->print().substr(0, 8)) == std::string::npos, "what is called out says neither who nor how many friends");
		port = (unsigned char)got[13] << 8 | (unsigned char)got[14];
		// and nonsense thrown at that door and at the other
		srand(3);
		for (int i = 0; i < 400; i++)
		{
			std::string junk((size_t)(rand() % 300), '\0');
			for (char& ch : junk) ch = (char)rand();
			if (i % 2) junk = "STL1" + std::string(i % 4 == 1 ? "F" : "M") + junk;
			at.sin_port = htons((uint16_t)P);
			if (sendto(u, junk.data(), junk.size(), 0, (sockaddr*)&at, sizeof at) < 0) {}
		}
		close(u);
		std::vector<int> fds;
		for (int i = 0; i < 12; i++)
		{
			const int fd = connectTo(port);
			if (fd < 0) continue;
			if (i % 2 && write(fd, "GET / HTTP/1.0\r\n\r\n", 18) < 0) {}
			fds.push_back(fd);
			until(all, .05, [] { return false; });
		}
		until(all, 8, [] { return false; });
		int shut = 0;
		for (int fd : fds) { char x; if (recv(fd, &x, 1, MSG_DONTWAIT) == 0) shut++; else if (errno != EAGAIN) shut++; close(fd); }
		check(shut == (int)fds.size(), "those who say nothing, or nonsense, are hung up on");
	}
	check(until(all, 20, [&] { return a.cell("friend", 4) == "1"; }), "and friends still get through");

	// a friend no more
	a.link->order("remove " + ib);
	check(!a.says("friend\t") && access((a.o.home + "/" + ib).c_str(), F_OK) != 0, "removed: gone, with what was written");
	b.link->order("text " + ia + "\nstill there?");
	until(all, 8, [] { return false; });
	check(!a.says("friend\t") && access((a.o.home + "/" + ib).c_str(), F_OK) != 0 && b.cell("friend", 4) == "0", "and gets nothing in any more");

	// off means off
	b.link->order("off");
	b.link.reset(); b.wake();
	check(b.says("on\t0") && !b.says("meet\t"), "switched off stays off");
	b.link->order("meet on");
	check(!b.says("meet\t"), "and nobody can be added then");

	if (bad) { printf("%d failed\n", bad); return 1; }
	printf("near-test: all checks passed\n");
	return 0;
}
