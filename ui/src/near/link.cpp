#include "link.h"
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <openssl/evp.h>
#include <openssl/ec.h>
#include <openssl/hmac.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

namespace near {

namespace {
const char MARK[] = "STL1";
const double EVERY = 4, MEET = 180, GONE = 16, GREET = 6, RING = 40, PAIR = 120;
const int MOST = 32, STRANGERS = 4;	// friends; lines open at once to those who haven't said who they are
// the kinds of frames. Lower case: only before two are friends
const char COMMIT = 'c', NONCE = 'n', REVEAL = 'r', YES = 'y', NO = 'x';
const char TEXT_ = 'T', DRAW = 'D', ACK = 'A', PING = 'P', PONG = 'O', PROFILE = 'W', RINGS = 'R', ANSWER = 'S', END = 'E', VOICE = 'V';

std::string sha(const std::string& s)
{
	unsigned char d[32];
	unsigned n = 0;
	EVP_Digest(s.data(), s.size(), d, &n, EVP_sha256(), nullptr);
	return std::string((char*)d, 32);
}

std::string random(size_t n)
{
	std::string s(n, '\0');
	// (without random numbers nothing here is safe: better no Friends than guessable ones)
	if (RAND_bytes((unsigned char*)&s[0], (int)n) != 1) abort();
	return s;
}

// (who calls is in it: a console hears its own call too, and must not take itself for its friend)
std::string tag(const std::string& secret, const std::string& nonce, const std::string& caller)
{
	unsigned char d[32];
	unsigned n = 0;
	const std::string m = "starlight friend " + nonce + caller;
	HMAC(EVP_sha256(), secret.data(), (int)secret.size(), (const unsigned char*)m.data(), m.size(), d, &n);
	return std::string((char*)d, 6);
}

bool same(const std::string& a, const std::string& b) { return a.size() == b.size() && CRYPTO_memcmp(a.data(), b.data(), a.size()) == 0; }

std::string two(int v) { return { (char)(v >> 8 & 255), (char)(v & 255) }; }
int two(const std::string& s, size_t at) { return (unsigned char)s[at] << 8 | (unsigned char)s[at + 1]; }

std::string mac(const std::string& secret, const std::string& what)
{
	unsigned char d[32];
	unsigned n = 0;
	HMAC(EVP_sha256(), secret.data(), (int)secret.size(), (const unsigned char*)what.data(), what.size(), d, &n);
	return std::string((char*)d, 32);
}

// A letter: twelve random bytes, what is locked, and the lock's sixteen, as base64. Inside: how long, then the words,
// then nothing up to the next 512 bytes. The mailbox's address is under the lock, too: a letter moved to another one
// doesn't open.
std::string locked(const std::string& key, const std::string& box, const std::string& what)
{
	std::string in = { (char)(what.size() >> 16 & 255), (char)(what.size() >> 8 & 255), (char)(what.size() & 255) };
	in += what;
	in.resize((in.size() + 511) / 512 * 512, '\0');
	std::string out = random(12) + std::string(in.size() + 16, '\0');
	unsigned char* const to = (unsigned char*)&out[0];
	int n = 0;
	EVP_CIPHER_CTX* c = EVP_CIPHER_CTX_new();
	const bool ok = c && EVP_EncryptInit_ex(c, EVP_aes_256_gcm(), nullptr, (const unsigned char*)key.data(), to) == 1 &&
		EVP_EncryptUpdate(c, nullptr, &n, (const unsigned char*)box.data(), (int)box.size()) == 1 &&
		EVP_EncryptUpdate(c, to + 12, &n, (const unsigned char*)in.data(), (int)in.size()) == 1 &&
		EVP_EncryptFinal_ex(c, to + 12 + n, &n) == 1 &&
		EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_GCM_GET_TAG, 16, to + 12 + in.size()) == 1;
	EVP_CIPHER_CTX_free(c);
	if (!ok) return "";
	std::string text((out.size() + 2) / 3 * 4 + 1, '\0');
	text.resize((size_t)EVP_EncodeBlock((unsigned char*)&text[0], to, (int)out.size()));
	return text;
}

bool unlocked(const std::string& key, const std::string& box, const std::string& text, std::string& what)
{
	if (text.size() % 4 || text.size() < 720 || text.size() > 90000) return false;
	std::string raw(text.size() / 4 * 3, '\0');
	if (EVP_DecodeBlock((unsigned char*)&raw[0], (const unsigned char*)text.data(), (int)text.size()) < 0) return false;
	raw.resize(raw.size() - (text[text.size() - 1] == '=') - (text[text.size() - 2] == '='));
	if ((raw.size() - 28) % 512) return false;
	std::string in(raw.size() - 28, '\0');
	const unsigned char* const from = (const unsigned char*)raw.data();
	int n = 0;
	EVP_CIPHER_CTX* c = EVP_CIPHER_CTX_new();
	const bool ok = c && EVP_DecryptInit_ex(c, EVP_aes_256_gcm(), nullptr, (const unsigned char*)key.data(), from) == 1 &&
		EVP_DecryptUpdate(c, nullptr, &n, (const unsigned char*)box.data(), (int)box.size()) == 1 &&
		EVP_DecryptUpdate(c, (unsigned char*)&in[0], &n, from + 12, (int)in.size()) == 1 &&
		EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_GCM_SET_TAG, 16, (void*)(from + raw.size() - 16)) == 1 &&
		EVP_DecryptFinal_ex(c, (unsigned char*)&in[0] + n, &n) == 1;
	EVP_CIPHER_CTX_free(c);
	if (!ok) return false;
	const size_t size = (size_t)(unsigned char)in[0] << 16 | (size_t)two(in, 1);
	if (size > in.size() - 3) return false;
	what = in.substr(3, size);
	return true;
}

void dirs(const std::string& path)
{
	for (size_t i = 1; (i = path.find('/', i)) != std::string::npos; i++) mkdir(path.substr(0, i).c_str(), 0755);
	mkdir(path.c_str(), 0755);
}

std::string slurp(const std::string& path)
{
	std::ifstream f(path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(f), {});
}

// whole or not at all: the console may be switched off in the middle
bool spit(const std::string& path, const std::string& what, bool safe = true)
{
	const std::string tmp = path + ".new";
	const int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd < 0) return false;
	size_t at = 0;
	while (at < what.size()) { const ssize_t n = write(fd, what.data() + at, what.size() - at); if (n <= 0) break; at += (size_t)n; }
	bool ok = at == what.size() && (!safe || fsync(fd) == 0);
	ok = close(fd) == 0 && ok;
	if (ok && rename(tmp.c_str(), path.c_str()) == 0) return true;
	unlink(tmp.c_str());
	return false;
}

void quick(int fd)
{
	fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
	fcntl(fd, F_SETFD, FD_CLOEXEC);
}

std::string printOf(X509* x)
{
	unsigned char d[32];
	unsigned n = 0;
	return x && X509_digest(x, EVP_sha256(), d, &n) == 1 ? std::string((char*)d, 32) : "";
}

void removeFolder(const std::string& dir)
{
	if (DIR* d = opendir(dir.c_str()))
	{
		while (dirent* e = readdir(d)) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) unlink((dir + "/" + e->d_name).c_str());
		closedir(d);
		rmdir(dir.c_str());
	}
}
}

// how long it has slept since it was switched on: one clock goes on in a sleep, the other doesn't
static double asleep()
{
#ifdef CLOCK_BOOTTIME
	timespec all = {}, awake = {};
	if (clock_gettime(CLOCK_BOOTTIME, &all) || clock_gettime(CLOCK_MONOTONIC, &awake)) return 0;
	return (double)(all.tv_sec - awake.tv_sec) + (double)(all.tv_nsec - awake.tv_nsec) / 1e9;
#else
	return 0;
#endif
}

double clockNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

Link::Link(const Options& o, Audio* audio) : o(o), audio(audio) {}

Link::~Link()
{
	if (line_ != Quiet) hangUp("", true);
	for (auto& c : conns) { flush(*c); drop(*c); }
	conns.clear();
	shut();
	if (orders >= 0) { close(orders); unlink((o.run + "/do").c_str()); }
	if (ctx) SSL_CTX_free(ctx);
}

// ---- who this console is --------------------------------------------------------------------------------------------

bool Link::identity(std::string& why)
{
	const std::string file = o.home + "/key.pem";
	EVP_PKEY* key = nullptr;
	X509* cert = nullptr;
	if (FILE* f = fopen(file.c_str(), "r"))
	{
		key = PEM_read_PrivateKey(f, nullptr, nullptr, nullptr);
		cert = PEM_read_X509(f, nullptr, nullptr, nullptr);
		fclose(f);
	}
	if (!key || !cert)
	{
		// the first time (or a file that can't be read any more: this console is then a new one to its friends)
		if (key) EVP_PKEY_free(key);
		if (cert) X509_free(cert);
		key = EVP_EC_gen("P-256");
		cert = X509_new();
		bool ok = key && cert;
		if (ok)
		{
			ASN1_INTEGER_set_uint64(X509_get_serialNumber(cert), 1);
			X509_set_version(cert, 2);
			// (from 1970 for a hundred years: a console's clock may stand anywhere, and nobody looks at this)
			ASN1_TIME_set(X509_getm_notBefore(cert), 0);
			ASN1_TIME_set(X509_getm_notAfter(cert), (time_t)4000000000LL);
			X509_set_pubkey(cert, key);
			X509_NAME* n = X509_get_subject_name(cert);
			X509_NAME_add_entry_by_txt(n, "CN", MBSTRING_ASC, (const unsigned char*)"starlight", -1, -1, 0);
			X509_set_issuer_name(cert, n);
			ok = X509_sign(cert, key, EVP_sha256()) > 0;
		}
		BIO* b = BIO_new(BIO_s_mem());
		ok = ok && PEM_write_bio_PrivateKey(b, key, nullptr, nullptr, 0, nullptr, nullptr) && PEM_write_bio_X509(b, cert);
		char* p = nullptr;
		const long n = BIO_get_mem_data(b, &p);
		ok = ok && spit(file, std::string(p, (size_t)n));
		BIO_free(b);
		if (!ok) { why = "the card can't be written to"; return false; }
	}
	mine = printOf(cert);
	ctx = SSL_CTX_new(TLS_method());
	const bool ok = ctx && SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION) && SSL_CTX_use_certificate(ctx, cert) == 1 && SSL_CTX_use_PrivateKey(ctx, key) == 1;
	X509_free(cert);
	EVP_PKEY_free(key);
	if (!ok) { why = "encryption didn't start"; return false; }
	// Both have to show a certificate, and any is taken here: whose it is, is looked at right after (greeted()), by its
	// fingerprint. There is nobody above two friends who could vouch for them.
	SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, [](int, X509_STORE_CTX*) { return 1; });
	SSL_CTX_set_session_cache_mode(ctx, SSL_SESS_CACHE_OFF);
	SSL_CTX_set_num_tickets(ctx, 0);
	SSL_CTX_set_mode(ctx, SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
	return true;
}

namespace {
template <class F> void addresses(F& f, const std::string& mine)
{
	f.to = hex(mac(f.secret, "starlight mailbox " + f.print)).substr(0, 32);
	f.from = hex(mac(f.secret, "starlight mailbox " + mine)).substr(0, 32);
	f.lock = mac(f.secret, "starlight letter " + f.print);
	f.open = mac(f.secret, "starlight letter " + mine);
}
}

void Link::load()
{
	off = access((o.home + "/off").c_str(), F_OK) == 0;
	for (const std::string& file : { o.home + "/mailbox", o.mailbox })
	{
		std::istringstream in(slurp(file));
		if (!canFar && std::getline(in, boxUrl) && std::getline(in, boxKey)) canFar = Box::right(boxUrl, boxKey);
	}
	far = canFar && access((o.home + "/far").c_str(), F_OK) == 0;
	const std::string me = slurp(o.home + "/me");
	if (!me.empty()) order("me " + me.substr(0, me.find('\n')));
	DIR* d = opendir(o.home.c_str());
	if (!d) return;
	while (dirent* e = readdir(d))
	{
		if (!isId(e->d_name)) continue;
		Friend f;
		f.id = e->d_name;
		std::istringstream in(slurp(o.home + "/" + f.id + "/who"));
		for (std::string l; std::getline(in, l);)
		{
			const size_t eq = l.find('=');
			const std::string k = l.substr(0, eq), v = eq == std::string::npos ? "" : l.substr(eq + 1);
			if (k == "print") unhex(v, f.print);
			if (k == "secret") unhex(v, f.secret);
			if (k == "name") f.name = clean(v, NAME);
			if (k == "face") unhex(v, f.face);
			if (k == "fresh") f.fresh = std::max(0, std::min(KEPT, atoi(v.c_str())));
		}
		if (f.print.size() != 32 || f.secret.size() != 32 || hex(f.print).compare(0, 16, f.id)) continue;
		if (f.face.size() != FACE) f.face.clear();
		std::istringstream notes(slurp(o.home + "/" + f.id + "/notes"));
		for (std::string l; std::getline(notes, l);) { Note n; if (parse(l, n)) f.notes.push_back(n); }
		addresses(f, mine);
		if ((int)friends.size() < MOST) friends[f.id] = f;
	}
	closedir(d);
}

void Link::save(const Friend& f) const
{
	dirs(o.home + "/" + f.id);
	spit(o.home + "/" + f.id + "/who", "name=" + f.name + "\nprint=" + hex(f.print) + "\nsecret=" + hex(f.secret) + "\nface=" + hex(f.face) + "\nfresh=" + std::to_string(f.fresh) + "\n");
}

void Link::saveNotes(const Friend& f) const
{
	std::string all;
	for (const Note& n : f.notes) all += line(n);
	spit(o.home + "/" + f.id + "/notes", all);
}

bool Link::start(std::string& why)
{
	dirs(o.home);
	dirs(o.run);
	chmod(o.run.c_str(), 0700);
	if (!identity(why)) return false;
	load();
	orders = socket(AF_UNIX, SOCK_DGRAM, 0);
	sockaddr_un a = {};
	a.sun_family = AF_UNIX;
	const std::string path = o.run + "/do";
	if (path.size() >= sizeof a.sun_path) { why = "the path is too long"; return false; }
	strcpy(a.sun_path, path.c_str());
	unlink(path.c_str());
	if (orders < 0 || bind(orders, (sockaddr*)&a, sizeof a) < 0) { why = "no socket for orders"; return false; }
	chmod(path.c_str(), 0600);
	quick(orders);
	sockets();
	started = clockNow();
	if (!off) setFar(far);
	publish();
	return true;
}

// ---- the network's doors: only open while somebody may come through them --------------------------------------------

bool Link::open() const { return !off && (!friends.empty() || meetUntil > 0 || pair.stage != Nobody); }

void Link::sockets()
{
	if (!open()) { shut(); return; }
	const int yes = 1;
	if (udp < 0)
	{
		udp = socket(AF_INET, SOCK_DGRAM, 0);
		setsockopt(udp, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
		setsockopt(udp, SOL_SOCKET, SO_BROADCAST, &yes, sizeof yes);
		sockaddr_in a = {};
		a.sin_family = AF_INET;
		a.sin_port = htons((uint16_t)o.port);
		if (bind(udp, (sockaddr*)&a, sizeof a) < 0) { close(udp); udp = -1; } else quick(udp);
	}
	if (tcp < 0)
	{
		tcp = socket(AF_INET, SOCK_STREAM, 0);
		sockaddr_in a = {};
		a.sin_family = AF_INET;	// (any free port: it is said in what is called out)
		socklen_t n = sizeof a;
		if (bind(tcp, (sockaddr*)&a, sizeof a) < 0 || listen(tcp, 8) < 0 || getsockname(tcp, (sockaddr*)&a, &n) < 0) { close(tcp); tcp = -1; }
		else { quick(tcp); tcpPort = ntohs(a.sin_port); }
	}
}

void Link::shut()
{
	if (udp >= 0) close(udp);
	if (tcp >= 0) close(tcp);
	udp = tcp = -1;
}

void Link::callOut(double now)
{
	if (udp < 0 || tcp < 0) return;
	std::vector<std::string> what;
	if (!friends.empty())
	{
		// always as long as for the most friends one can have: how many there are is nobody's business
		const std::string nonce = random(8);
		std::vector<std::string> tags;
		for (const auto& f : friends) tags.push_back(tag(f.second.secret, nonce, mine));
		while ((int)tags.size() < MOST) tags.push_back(random(6));
		std::sort(tags.begin(), tags.end());
		std::string s = MARK + std::string("F") + nonce + two(tcpPort);
		for (const std::string& t : tags) s += t;
		what.push_back(s);
	}
	if (now < meetUntil) what.push_back(MARK + std::string("M") + mine.substr(0, 8) + two(tcpPort) + (char)name.size() + name + face);
	std::vector<sockaddr_in> all;
	auto add = [&](in_addr host, int port) { sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_addr = host; a.sin_port = htons((uint16_t)port); all.push_back(a); };
	for (const auto& t : o.to) { in_addr h; if (inet_aton(t.first.c_str(), &h)) add(h, t.second); }
	ifaddrs* ifs = nullptr;
	if (o.to.empty() && getifaddrs(&ifs) == 0)
	{
		for (ifaddrs* i = ifs; i; i = i->ifa_next)
			if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_UP) && (i->ifa_flags & IFF_BROADCAST) && !(i->ifa_flags & IFF_LOOPBACK) && i->ifa_broadaddr)
				add(((sockaddr_in*)i->ifa_broadaddr)->sin_addr, o.port);
		freeifaddrs(ifs);
	}
	for (const std::string& s : what)
		for (const sockaddr_in& a : all) if (sendto(udp, s.data(), s.size(), 0, (const sockaddr*)&a, sizeof a) < 0) {}	// (the next one is soon)
}

void Link::hear(const std::string& s, const std::string& host, double now)
{
	if (s.size() < 15 || s.compare(0, 4, MARK)) return;
	const int port = two(s, 13);
	if (s[4] == 'F' && s.size() == 15 + (size_t)MOST * 6)
	{
		const std::string nonce = s.substr(5, 8);
		for (auto& it : friends)
		{
			Friend& f = it.second;
			const std::string t = tag(f.secret, nonce, f.print);
			bool found = false;
			for (int i = 0; i < MOST; i++) if (same(s.substr(15 + (size_t)i * 6, 6), t)) found = true;
			if (!found) continue;
			if (now - f.heard > GONE) f.first = now;
			f.heard = now;
			f.host = host; f.port = port;
			// One of the two calls: the one with the smaller fingerprint, the other only when nothing came of it
			if (!to(f.id) && now - f.tried > 5 && (mine < f.print || now - f.first > 6)) { f.tried = now; call(host, port, f.print, false, now); }
			return;
		}
	}
	if (s[4] == 'M' && now < meetUntil && s.size() > 16)
	{
		const size_t n = (unsigned char)s[15];
		const std::string key = hex(s.substr(5, 8));
		if (n > NAME || s.size() != 16 + n + FACE || key == hex(mine.substr(0, 8)) || ((int)seen.size() >= 12 && !seen.count(key))) return;
		Seen& one = seen[key];
		one.name = clean(s.substr(16, n), NAME); one.face = s.substr(16 + n);
		one.host = host; one.port = port; one.last = now;
		if (one.name.empty()) one.name = "Player";
	}
}

// ---- lines ----------------------------------------------------------------------------------------------------------

Link::Conn* Link::to(const std::string& id)
{
	for (auto& c : conns) if (!c->dead && c->greeted && c->who == id) return c.get();
	return nullptr;
}

bool Link::call(const std::string& host, int port, const std::string& wanted, bool pairing, double now)
{
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_port = htons((uint16_t)port);
	if (!port || !inet_aton(host.c_str(), &a.sin_addr)) return false;
	std::unique_ptr<Conn> c(new Conn);
	c->fd = socket(AF_INET, SOCK_STREAM, 0);
	if (c->fd < 0) return false;
	quick(c->fd);
	if (connect(c->fd, (sockaddr*)&a, sizeof a) < 0 && errno != EINPROGRESS) { close(c->fd); return false; }
	const int yes = 1;
	setsockopt(c->fd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof yes);
	c->called = c->connecting = true;
	calledOut++;
	c->wanted = wanted; c->pairing = pairing;
	c->born = c->heard = c->counted = now;
	c->ssl = SSL_new(ctx);
	SSL_set_fd(c->ssl, c->fd);
	SSL_set_connect_state(c->ssl);
	if (pairing) pair.c = c.get();
	conns.push_back(std::move(c));
	return true;
}

void Link::drop(Conn& c)
{
	if (c.dead) return;
	c.dead = true;
	if (c.greeted) SSL_shutdown(c.ssl);
	SSL_free(c.ssl);
	close(c.fd);
	c.ssl = nullptr; c.fd = -1;
	if (pair.c == &c) { pair.c = nullptr; if (pair.stage != Friends) fail(pair.why.empty() ? "The other console went away" : pair.why); }
	if (!c.who.empty() && c.who == with && line_ != Quiet && !to(with)) hangUp("The line was lost", false);
}

void Link::send(Conn& c, char kind, const std::string& body)
{
	if (c.dead) return;
	c.out += frame(kind, body);
	flush(c);
}

void Link::flush(Conn& c)
{
	c.wantWrite = false;
	while (!c.dead && c.greeted && !c.out.empty())
	{
		const int n = SSL_write(c.ssl, c.out.data(), (int)std::min<size_t>(c.out.size(), 16384));
		if (n > 0) { c.out.erase(0, (size_t)n); continue; }
		const int e = SSL_get_error(c.ssl, n);
		if (e == SSL_ERROR_WANT_WRITE) c.wantWrite = true;
		else if (e != SSL_ERROR_WANT_READ) c.heard = -1e9;	// (gone: closed by step(), never under a caller's feet)
		return;
	}
}

void Link::greeted(Conn& c, double now)
{
	c.greeted = true;
	c.heard = c.asked = now;
	X509* x = SSL_get1_peer_certificate(c.ssl);
	c.print = printOf(x);
	if (x) X509_free(x);
	if (c.print.size() != 32 || c.print == mine || (c.called && c.print.compare(0, c.wanted.size(), c.wanted))) { drop(c); return; }
	if (c.pairing)
	{
		// we asked: a number of ours, but only its hash until theirs is here (or the six digits could be steered)
		pair.mine = random(32);
		send(c, COMMIT, sha("commit" + mine + c.print + pair.mine));
		return;
	}
	auto it = friends.find(hex(c.print).substr(0, 16));
	if (it == friends.end() || !same(it->second.print, c.print))
	{
		// A stranger: let in only while a friend is being added, and then only for that (got())
		if (now >= meetUntil) drop(c);
		return;
	}
	if (Conn* old = to(it->first))
		if (old != &c)
		{
			// Two lines to one friend: both keep the one called by the smaller fingerprint, unless the old one is silent
			const std::string& caller = c.called ? mine : c.print;
			if (now - old->heard < 8 && caller != std::min(mine, c.print)) { drop(c); return; }
			old->who.clear();	// (its end is not the friend's)
			drop(*old);
		}
	c.who = it->first;
	send(c, PROFILE, std::string(1, (char)name.size()) + name + face);
	// what was written while the friend was away
	for (const Note& n : it->second.notes)
		if (n.mine && !n.there)
		{
			std::string id;
			unhex(n.id, id);
			send(c, n.drawn ? DRAW : TEXT_, id + (n.drawn ? slurp(o.home + "/" + it->first + "/" + n.id + ".draw") : n.text));
		}
}

void Link::serve(Conn& c, double now)
{
	if (c.connecting)
	{
		int e = 0;
		socklen_t n = sizeof e;
		if (getsockopt(c.fd, SOL_SOCKET, SO_ERROR, &e, &n) < 0 || e) { drop(c); return; }
		c.connecting = false;
	}
	if (!c.greeted)
	{
		const int r = SSL_do_handshake(c.ssl);
		if (r != 1)
		{
			const int e = SSL_get_error(c.ssl, r);
			c.wantWrite = e == SSL_ERROR_WANT_WRITE;
			if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) drop(c);
			return;
		}
		greeted(c, now);
		if (c.dead) return;
	}
	char part[16384];
	for (int k = 0; k < 16 && !c.dead; k++)		// (a turn for the others, too)
	{
		const int n = SSL_read(c.ssl, part, sizeof part);
		if (n <= 0)
		{
			const int e = SSL_get_error(c.ssl, n);
			if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) { drop(c); return; }
			break;
		}
		c.heard = now;
		c.in.append(part, (size_t)n);
		char kind;
		std::string body;
		int r;
		while (!c.dead && (r = next(c.in, kind, body)) > 0) got(c, kind, body, now);
		if (!c.dead && r < 0) drop(c);
	}
	if (!c.dead) flush(c);
}

void Link::got(Conn& c, char kind, const std::string& body, double now)
{
	if (c.who.empty()) { gotPair(c, kind, body, now); return; }
	Friend& f = friends[c.who];
	switch (kind)
	{
	case PING: send(c, PONG, ""); break;
	case PONG: break;
	case PROFILE:
	{
		const size_t n = body.empty() ? 999 : (unsigned char)body[0];
		if (n > NAME || body.size() != 1 + n + FACE) break;
		const std::string called = clean(body.substr(1, n), NAME), looks = body.substr(1 + n);
		if (called.empty() || (called == f.name && looks == f.face)) break;
		f.name = called; f.face = looks;
		save(f);
		break;
	}
	case TEXT_: case DRAW:
		// forty at once and then two a second: more than anyone writes, and a stuck console can't fill the card
		c.allowance = std::min(40., c.allowance + (now - c.counted) * 2);
		c.counted = now;
		if (--c.allowance < 0) { drop(c); return; }
		if (gotNote(f, kind == DRAW, body, (long)time(nullptr))) send(c, ACK, body.substr(0, 8));	// (it is on the card; and again when the first one got lost)
		break;
	case ACK:
		for (Note& n : f.notes) if (n.mine && !n.there && n.id == hex(body)) { n.there = true; n.posted = false; saveNotes(f); }
		break;
	case RINGS:
		if (line_ == Calling && with == c.who) { line_ = Talking; lineSince = now; send(c, ANSWER, ""); talk(); }	// (both at once)
		else if (!o.game.empty() && access(o.game.c_str(), F_OK) == 0) send(c, END, "is playing a game");
		else if (line_ != Quiet) send(c, END, "is in another call");
		else { line_ = Rung; with = c.who; lineSince = now; }
		break;
	case ANSWER:
		if (line_ == Calling && with == c.who) { line_ = Talking; lineSince = now; talk(); }
		break;
	case END:
		if (with == c.who && line_ != Quiet)
		{
			// (one of the sentences above, never words of the other's choosing)
			const bool known = body == "is playing a game" || body == "is in another call";
			hangUp(known ? f.name + " " + body : line_ == Calling ? f.name + " can't talk now" : "The call has ended", false);
		}
		break;
	case VOICE:
		if (line_ == Talking && with == c.who && audio && body.size() < 600) audio->give(body);
		break;
	default: break;		// (something newer than this program: left alone)
	}
}

// false: that was no note
bool Link::gotNote(Friend& f, bool drawn, const std::string& body, long when)
{
	if (body.size() < 9) return false;
	Note n;
	n.id = hex(body.substr(0, 8));
	n.when = when;
	n.drawn = drawn; n.there = true;
	const std::string rest = body.substr(8);
	Drawing d;
	if (drawn ? !unpack(rest, d) : (n.text = clean(rest, TEXT, true)).empty()) return false;
	bool had = false;
	for (const Note& o : f.notes) if (o.id == n.id) had = true;
	if (!had) { f.fresh = std::min(KEPT, f.fresh + 1); put(f, n, drawn ? rest : ""); save(f); }
	return true;
}

void Link::put(Friend& f, Note n, const std::string& drawing)
{
	dirs(o.home + "/" + f.id);
	if (n.drawn) spit(o.home + "/" + f.id + "/" + n.id + ".draw", drawing);
	f.notes.push_back(std::move(n));
	while ((int)f.notes.size() > KEPT)
	{
		if (f.notes[0].drawn) unlink((o.home + "/" + f.id + "/" + f.notes[0].id + ".draw").c_str());
		f.notes.erase(f.notes.begin());
	}
	saveNotes(f);
}

// ---- far away -------------------------------------------------------------------------------------------------------

void Link::setFar(bool on)
{
	box.reset();
	flying.clear();
	away = false;
	farNext = postNext = 0;
	if (on && canFar) box.reset(new Box(boxUrl, boxKey));
}

// After a sleep the Wi-Fi is a new one, and what came meanwhile has waited long enough
void Link::look()
{
	farNext = 0;
	looking = Asked;
	if (box) box->hurry();
}

void Link::farAway(double now)
{
	const double was = slept;
	slept = asleep();
	if (was >= 0 && slept - was > 2 && looking == None) look();
	if (!box) { looking = None; return; }
	const Look before = looking;
	Box::News news;
	while (box->next(news))
	{
		const auto letter = std::find(flying.begin(), flying.end(), news.mark);
		if (!news.mark.empty() && letter != flying.end()) flying.erase(letter);
		away = news.kind == Box::News::Away;
		if (news.kind == Box::News::Letters)
		{
			gotLetters(news.letters);
			if (looking == Asked) looking = Came;
		}
		const auto f = friends.find(news.mark.substr(0, 16));
		if (f == friends.end() || news.mark.size() != 32) continue;
		if (news.kind == Box::News::Posted)
		{
			for (Note& n : f->second.notes) if (n.mine && !n.there && n.id == news.mark.substr(16)) { n.posted = true; saveNotes(f->second); }
		}
		else if (news.kind != Box::News::Away) postNext = now + 600;	// (full, or refused: no sense in trying at once)
		if (news.kind == Box::News::Full) say("The mailbox is full: " + f->second.name + " gets it later");
	}
	if (now >= farNext)
	{
		farNext = now + o.every;
		std::vector<std::string> ours;
		for (const auto& f : friends) ours.push_back(f.second.from);
		box->look(ours);
	}
	// (its letters are on the card, their writers know, and there are no more: whoever asked may switch the Wi-Fi off)
	if (looking == Came && before == Came && farNext > now + 1 && box->idle())
	{
		looking = None;
		spit(o.run + "/looked", std::to_string(++looked) + "\n", false);
	}
	// What waits for a friend who isn't on this Wi-Fi. After the start they get a moment to turn up.
	if (now < postNext || now - started < o.grace) return;
	for (auto& it : friends)
	{
		Friend& f = it.second;
		if (to(f.id) || now - f.heard < o.grace) continue;
		for (const Note& n : f.notes)
		{
			const std::string mark = f.id + n.id;
			if (!n.mine || n.there || n.posted || flying.size() >= 8 || std::find(flying.begin(), flying.end(), mark) != flying.end()) continue;
			std::string id, when;
			unhex(n.id, id);
			// (written while this console's clock wasn't set yet: now is nearer than 1970)
			const long long today = (long long)time(nullptr), stamp = n.when > today || n.when < today - 30L * 86400 ? today : n.when;
			for (int s = 56; s >= 0; s -= 8) when += (char)(stamp >> s & 255);
			const std::string what = n.drawn ? slurp(o.home + "/" + f.id + "/" + n.id + ".draw") : n.text;
			if (what.empty()) continue;
			flying.push_back(mark);
			box->post(mark, f.to, locked(f.lock, f.to, std::string(1, n.drawn ? DRAW : TEXT_) + when + id + what));
		}
	}
}

void Link::gotLetters(const std::vector<Letter>& all)
{
	std::vector<Letter> read;
	std::map<std::string, std::string> there;	// for each friend, the notes that came
	const long now = (long)time(nullptr);
	for (const Letter& l : all)
		for (auto& it : friends)
		{
			Friend& f = it.second;
			if (f.from != l.box) continue;
			// (one that doesn't open is deleted as well: nobody else can do anything with it)
			read.push_back(l);
			std::string in;
			if (!unlocked(f.open, f.from, l.what, in) || in.empty()) break;
			if (in[0] == ACK)
			{
				bool some = false;
				for (size_t i = 1; i + 8 <= in.size(); i += 8)
					for (Note& n : f.notes) if (n.mine && !n.there && n.id == hex(in.substr(i, 8))) { n.there = some = true; n.posted = false; }
				if (some) saveNotes(f);
				break;
			}
			if ((in[0] != TEXT_ && in[0] != DRAW) || in.size() < 18) break;
			long long when = 0;
			for (size_t i = 1; i < 9; i++) when = when << 8 | (unsigned char)in[i];
			// older than letters get: somebody kept it and sent it again
			if (when < now - 40L * 86400) break;
			if (gotNote(f, in[0] == DRAW, in.substr(9), (long)std::min<long long>(when, now))) there[it.first] += in.substr(9, 8);
			break;
		}
	// First the friend hears that they came, then the server may delete them: switched off in between, they come again
	for (const auto& t : there) { const Friend& f = friends[t.first]; box->post("", f.to, locked(f.lock, f.to, ACK + t.second)); }
	box->done(read);
	if (read.size() >= 10) farNext = clockNow() + 1;	// (it gives ten at once: there may be more)
}

// ---- becoming friends -----------------------------------------------------------------------------------------------
// The caller sends the hash of a number, the called one its number, the caller then the number itself. The six digits
// come from both numbers and both certificates. Someone between the two would have two pairs of certificates, so two
// different sixes, and since the first number is fixed before the second is known can't try out numbers until they agree:
// one chance in a million, and the two people see it.

std::string Link::code(const std::string& caller, const std::string& called, const std::string& a, const std::string& b) const
{
	const std::string h = sha("code" + caller + called + a + b);
	uint32_t v = 0;
	for (int i = 0; i < 4; i++) v = v << 8 | (unsigned char)h[(size_t)i];
	char s[8];
	snprintf(s, sizeof s, "%06u", v % 1000000);
	return s;
}

void Link::gotPair(Conn& c, char kind, const std::string& body, double now)
{
	if (kind == COMMIT && !c.called && !c.pairing && body.size() == 32)
	{
		if (now >= meetUntil) { drop(c); return; }
		if (pair.stage == Asking && pair.c && pair.c->called && c.print.compare(0, pair.c->wanted.size(), pair.c->wanted) == 0)
		{
			// both asked each other at the same moment: the smaller fingerprint's question is the one that counts
			if (mine < c.print) { drop(c); return; }
			Conn* ours = pair.c;
			pair.c = nullptr;
			drop(*ours);
		}
		else if (pair.stage == Asking || pair.stage == Compare || pair.stage == Waiting) { send(c, NO, ""); flush(c); drop(c); return; }
		const auto who = seen.find(hex(c.print.substr(0, 8)));
		pair = Pairing();
		pair.name = who == seen.end() ? "Player" : who->second.name;
		pair.face = who == seen.end() ? "" : who->second.face;
		pair.c = &c; pair.commit = body; pair.mine = random(32);
		pair.stage = Asking; pair.since = now;
		c.pairing = true;
		send(c, NONCE, pair.mine);
		return;
	}
	if (pair.c != &c) { drop(c); return; }
	if (kind == NONCE && c.called && pair.stage == Asking && body.size() == 32)
	{
		pair.theirs = body;
		send(c, REVEAL, pair.mine);
		pair.code = code(mine, c.print, pair.mine, pair.theirs);
		pair.stage = Compare; pair.since = now;
	}
	else if (kind == REVEAL && !c.called && pair.stage == Asking && body.size() == 32)
	{
		if (!same(sha("commit" + c.print + mine + body), pair.commit)) { fail("That didn't work: try again"); drop(c); return; }
		pair.theirs = body;
		pair.code = code(c.print, mine, pair.theirs, pair.mine);
		pair.stage = Compare; pair.since = now;
	}
	else if (kind == YES && (pair.stage == Compare || pair.stage == Waiting) && body.size() > 33)
	{
		const size_t n = (unsigned char)body[32];
		if (n > NAME || body.size() != 33 + n + FACE) { drop(c); return; }
		pair.otherHalf = body.substr(0, 32);
		pair.name = clean(body.substr(33, n), NAME); pair.face = body.substr(33 + n);
		if (pair.name.empty()) pair.name = "Player";
		pair.otherYes = true;
		settle(now);
	}
	else if (kind == NO) { pair.why = pair.name + " said no"; drop(c); }
	else drop(c);
}

void Link::settle(double now)
{
	if (!pair.yes || !pair.otherYes || !pair.c) return;
	Conn& c = *pair.c;
	Friend f;
	f.id = hex(c.print).substr(0, 16);
	const auto old = friends.find(f.id);
	if (old != friends.end()) f = old->second;		// (friends already: the notes stay)
	f.print = c.print; f.name = pair.name; f.face = pair.face;
	f.secret = sha("secret" + std::min(pair.half, pair.otherHalf) + std::max(pair.half, pair.otherHalf));
	addresses(f, mine);
	f.heard = f.first = f.tried = now;
	for (Note& n : f.notes) n.posted = false;	// (what lies in the mailbox was locked with the old secret)
	if (Conn* before = to(f.id)) if (before != &c) { before->who.clear(); drop(*before); }
	friends[f.id] = f;
	save(f);
	c.who = f.id; c.pairing = false;
	pair.stage = Friends; pair.c = nullptr; pair.since = now;
	meetUntil = 0;
	seen.clear();
}

void Link::fail(const std::string& why)
{
	pair.stage = Failed;
	pair.why = why;
	pair.since = clockNow();
	pair.code.clear(); pair.mine.clear(); pair.half.clear();
}

// ---- calls ----------------------------------------------------------------------------------------------------------

void Link::talk() { if (audio && !audio->start()) say("The microphone didn't answer"); }

void Link::hangUp(const std::string& why, bool tell)
{
	const std::string whom = with;
	const bool sound = line_ == Talking;
	line_ = Quiet;
	with.clear();
	if (sound && audio) audio->stop();
	if (tell) if (Conn* c = to(whom)) send(*c, END, "");
	if (!why.empty()) say(why);
}

// ---- the menu's side ------------------------------------------------------------------------------------------------
// Orders, one a packet: "me NAME<tab>FACE", "meet on", "meet off", "ask KEY", "yes", "no", "text ID<newline>...",
// "draw ID PATH", "read ID", "call ID", "answer", "hang", "remove ID", "on", "off", "far on", "far off", "look".

void Link::order(const std::string& s)
{
	const double now = clockNow();
	const size_t sp = s.find(' ');
	const std::string what = s.substr(0, sp), rest = sp == std::string::npos ? "" : s.substr(sp + 1);
	const std::string id = rest.substr(0, 16);
	const auto it = friends.find(id);
	if (what == "me")
	{
		const std::vector<std::string> c = cells(rest, 2);
		std::string looks;
		if (c.size() < 2 || !unhex(c[1], looks) || looks.size() != FACE) return;
		const std::string called = clean(c[0], NAME);
		const std::string now_ = called.empty() ? "Player" : called;
		if (now_ == name && looks == face) return;
		name = now_; face = looks;
		spit(o.home + "/me", name + "\t" + hex(face) + "\n");
		for (auto& f : friends) if (Conn* c1 = to(f.first)) send(*c1, PROFILE, std::string(1, (char)name.size()) + name + face);
	}
	if (what == "on" || what == "off")
	{
		off = what == "off";
		if (off)
		{
			spit(o.home + "/off", "");
			if (line_ != Quiet) hangUp("", true);
			meetUntil = 0; seen.clear();
			for (auto& c : conns) { flush(*c); drop(*c); }
			pair = Pairing();
		}
		else unlink((o.home + "/off").c_str());
		callNext = 0;
		setFar(far && !off);
	}
	if (what == "far" && canFar)
	{
		far = rest == "on";
		if (far) spit(o.home + "/far", ""); else unlink((o.home + "/far").c_str());
		setFar(far && !off);
	}
	if (what == "look" && farNext > now + 5) farNext = now + 5;		// (somebody has the page open)
	if (what == "meet")
	{
		if (rest == "on" && !off)
		{
			if (face.size() != FACE) face.assign(FACE, '\0');
			if (pair.stage == Friends || pair.stage == Failed) pair = Pairing();
			meetUntil = now + MEET;
			callNext = 0;
		}
		else
		{
			meetUntil = 0; seen.clear();
			if (pair.c) { Conn* c = pair.c; pair.c = nullptr; send(*c, NO, ""); drop(*c); }
			pair = Pairing();
		}
	}
	if (what == "ask" && now < meetUntil && seen.count(rest) && !pair.c)
	{
		const Seen& s1 = seen[rest];
		if ((int)friends.size() >= MOST && !friends.count(rest)) { say("There is room for " + std::to_string(MOST) + " friends"); return; }
		std::string start;
		unhex(rest, start);
		pair = Pairing();
		pair.name = s1.name; pair.face = s1.face;
		pair.stage = Asking; pair.since = now;
		if (!call(s1.host, s1.port, start, true, now)) fail("The other console didn't answer");
	}
	if (what == "yes" && pair.stage == Compare && pair.c)
	{
		pair.half = random(32);
		pair.yes = true;
		pair.stage = Waiting;
		send(*pair.c, YES, pair.half + (char)name.size() + name + (face.size() == FACE ? face : std::string(FACE, '\0')));
		settle(now);
	}
	if (what == "no" && pair.stage != Nobody)
	{
		if (pair.c) { Conn* c = pair.c; pair.c = nullptr; send(*c, NO, ""); drop(*c); }
		pair = Pairing();
	}
	if (it == friends.end()) { if (what == "answer" || what == "hang") {} else return; }
	if ((what == "text" || what == "draw") && it != friends.end())
	{
		Friend& f = it->second;
		Note n;
		n.mine = true; n.when = (long)time(nullptr); n.id = hex(random(8)); n.drawn = what == "draw";
		std::string drawing;
		Drawing d;
		if (n.drawn)
		{
			if (rest.size() < 18) return;
			drawing = slurp(rest.substr(17));
			unlink(rest.substr(17).c_str());
			if (!unpack(drawing, d) || d.empty()) return;
		}
		else if (rest.size() < 18 || (n.text = clean(rest.substr(17), TEXT, true)).empty()) return;
		put(f, n, drawing);
		std::string raw;
		unhex(n.id, raw);
		if (Conn* c = to(id)) send(*c, n.drawn ? DRAW : TEXT_, raw + (n.drawn ? drawing : n.text));
	}
	if (what == "read" && it != friends.end() && it->second.fresh) { it->second.fresh = 0; save(it->second); }
	if (what == "remove" && it != friends.end())
	{
		if (with == id) hangUp("", true);
		Conn* c = to(id);
		friends.erase(it);
		removeFolder(o.home + "/" + id);
		if (c) { c->who.clear(); drop(*c); }
	}
	if (what == "call" && line_ == Quiet)
	{
		Conn* c = to(id);
		if (!c) { say(friends[id].name + " isn't here just now"); return; }
		line_ = Calling; with = id; lineSince = now;
		send(*c, RINGS, "");
	}
	if (what == "answer" && line_ == Rung) if (Conn* c = to(with)) { line_ = Talking; lineSince = now; send(*c, ANSWER, ""); talk(); }
	if (what == "hang" && line_ != Quiet) hangUp("", true);
}

// Lines of cells with tabs between them:
//   on 0|1; far 0|1|2 (off, on, on and the mailbox doesn't answer; no such line: there is no mailbox); said NUMBER SENTENCE; meet SECONDS; seen KEY NAME FACE; pair STAGE NAME FACE CODE WHY;
//   friend ID NAME FACE HERE FRESH NOTES; call ID STATE SECONDS
std::string Link::state() const
{
	const double now = clockNow();
	std::string s = std::string("on\t") + (off ? "0" : "1") + "\n";
	if (canFar) s += std::string("far\t") + (!far ? "0" : away ? "2" : "1") + "\n";
	if (saidNumber) s += "said\t" + std::to_string(saidNumber) + "\t" + said + "\n";
	if (now < meetUntil) s += "meet\t" + std::to_string((int)(meetUntil - now)) + "\n";
	for (const auto& e : seen) s += "seen\t" + e.first + "\t" + e.second.name + "\t" + hex(e.second.face) + "\n";
	const char* const stages[] = { "", "asking", "compare", "waiting", "friends", "failed" };
	if (pair.stage != Nobody) s += std::string("pair\t") + stages[pair.stage] + "\t" + pair.name + "\t" + hex(pair.face) + "\t" + pair.code + "\t" + pair.why + "\n";
	for (const auto& e : friends)
	{
		const Friend& f = e.second;
		int waiting = 0;
		int posted = 0;
		for (const Note& n : f.notes) if (n.mine && !n.there) { waiting++; posted += n.posted; }
		bool here = false;
		for (const auto& c : conns) if (!c->dead && c->greeted && c->who == f.id) here = true;
		// (the last cell changes with every note and whenever one got there: the page reads the file again then)
		s += "friend\t" + f.id + "\t" + f.name + "\t" + hex(f.face) + "\t" + (here ? "1" : "0") + "\t" + std::to_string(f.fresh) + "\t" + (f.notes.empty() ? "" : f.notes.back().id) + "." + std::to_string(waiting) + (posted ? "." + std::to_string(posted) : "") + "\n";
	}
	const char* const lines[] = { "", "calling", "ringing", "talking" };
	if (line_ != Quiet) s += "call\t" + with + "\t" + lines[line_] + "\t" + std::to_string((int)(now - lineSince)) + "\n";
	return s;
}

void Link::publish()
{
	const std::string s = state();
	if (s == written) return;
	if (spit(o.run + "/state", s, false)) written = s;
}

// ---- the loop -------------------------------------------------------------------------------------------------------

void Link::step(int ms)
{
	sockets();
	std::vector<pollfd> p;
	p.push_back({ orders, POLLIN, 0 });
	p.push_back({ udp, POLLIN, 0 });	// (-1, while closed, is passed over)
	p.push_back({ tcp, POLLIN, 0 });
	const size_t many = conns.size();
	for (auto& c : conns) p.push_back({ c->fd, (short)(POLLIN | (c->connecting || c->wantWrite ? POLLOUT : 0)), 0 });
	poll(p.data(), (nfds_t)p.size(), line_ == Talking ? std::min(ms, 10) : ms);
	const double now = clockNow();
	char part[4096];
	if (p[0].revents & POLLIN)
		for (ssize_t n; (n = recv(orders, part, sizeof part, 0)) > 0;) order(std::string(part, (size_t)n));
	if (p[1].revents & POLLIN && udp >= 0)
		for (int k = 0; k < 32; k++)
		{
			sockaddr_in from = {};
			socklen_t len = sizeof from;
			const ssize_t n = recvfrom(udp, part, sizeof part, 0, (sockaddr*)&from, &len);
			if (n <= 0) break;
			hear(std::string(part, (size_t)n), inet_ntoa(from.sin_addr), now);
		}
	if (p[2].revents & POLLIN && tcp >= 0)
		for (int fd; (fd = accept(tcp, nullptr, nullptr)) >= 0;)
		{
			int strangers = 0;
			for (auto& c : conns) if (!c->dead && c->who.empty() && !c->called) strangers++;
			if (strangers >= STRANGERS) { close(fd); continue; }
			quick(fd);
			const int yes = 1;
			setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof yes);
			std::unique_ptr<Conn> c(new Conn);
			c->fd = fd;
			c->born = c->heard = c->counted = now;
			c->ssl = SSL_new(ctx);
			SSL_set_fd(c->ssl, fd);
			SSL_set_accept_state(c->ssl);
			conns.push_back(std::move(c));
		}
	for (size_t i = 0; i < many; i++) if (p[3 + i].revents && !conns[i]->dead) serve(*conns[i], now);
	if (line_ == Talking && audio)
		if (Conn* c = to(with))
			for (std::string packet; audio->take(packet);)
				if (c->out.size() < 1500) send(*c, VOICE, packet);	// (a slow Wi-Fi: words are left out, not kept for later)
	for (size_t i = 0; i < conns.size(); i++)
	{
		Conn& c = *conns[i];
		if (c.dead) continue;
		if (!c.greeted ? now - c.born > GREET : c.who.empty() ? (pair.c == &c ? now - c.born > 2 * PAIR : now - c.born > GREET) : now - c.heard > GONE) { drop(c); continue; }
		if (!c.who.empty() && now - c.asked > 5) { c.asked = now; send(c, PING, ""); }
	}
	conns.erase(std::remove_if(conns.begin(), conns.end(), [](const std::unique_ptr<Conn>& c) { return c->dead; }), conns.end());
	for (auto s = seen.begin(); s != seen.end();) if (now - s->second.last > 10) s = seen.erase(s); else ++s;
	if (meetUntil > 0 && now >= meetUntil && pair.stage != Compare && pair.stage != Waiting) { meetUntil = 0; seen.clear(); }
	if (pair.c && now - pair.since > (pair.stage == Asking ? 15 : PAIR)) { pair.why = "Nobody answered"; drop(*pair.c); }
	// (a game has the speakers and the microphone to itself)
	if (line_ != Quiet && !o.game.empty() && access(o.game.c_str(), F_OK) == 0) hangUp("", true);
	if ((line_ == Calling || line_ == Rung) && now - lineSince > RING) hangUp(line_ == Calling ? "Nobody answered" : "You missed a call from " + friends[with].name, true);
	farAway(now);
	if (now >= callNext && open()) { callNext = now + (now < meetUntil ? 1.5 : EVERY); callOut(now); }
	publish();
}

}
