#include "system.h"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <csignal>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <map>
#include <sstream>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace menu {

// version numbers compared part by part ("0.10" after "0.9")
static int compareVersions(const char* a, const char* b)
{
	while (*a || *b)
	{
		if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b))
		{
			char *ea, *eb;
			const long x = strtol(a, &ea, 10), y = strtol(b, &eb, 10);
			if (x != y) return x < y ? -1 : 1;
			a = ea; b = eb;
		}
		else if (*a != *b) return (unsigned char)*a < (unsigned char)*b ? -1 : 1;
		else { a++; b++; }
	}
	return 0;
}

bool Job::start(const std::vector<std::string>& argv, const std::string& input)
{
	if (running() || argv.empty()) return false;
	int fd[2], in[2] = { -1, -1 };
	if (::pipe(fd) != 0) return false;
	if (!input.empty() && ::pipe(in) != 0) { close(fd[0]); close(fd[1]); return false; }
	std::vector<char*> a;
	for (const std::string& s : argv) a.push_back(const_cast<char*>(s.c_str()));
	a.push_back(nullptr);
	const pid_t child = fork();
	if (child == 0)
	{
		const int none = in[0] >= 0 ? in[0] : open("/dev/null", O_RDONLY);
		dup2(none, 0);
		dup2(fd[1], 1);
		close(fd[0]); close(fd[1]); close(none);
		if (in[1] >= 0) close(in[1]);
		execvp(a[0], a.data());
		_exit(127);
	}
	close(fd[1]);
	if (in[0] >= 0)
	{
		// (what is given is small, a pipe holds it: written whole before the program has read a byte)
		close(in[0]);
		if (child > 0)
		{
			signal(SIGPIPE, SIG_IGN);
			for (size_t at = 0; at < input.size();)
			{
				const ssize_t n = write(in[1], input.data() + at, input.size() - at);
				if (n <= 0) break;
				at += (size_t)n;
			}
		}
		close(in[1]);
	}
	if (child < 0) { close(fd[0]); return false; }
	fcntl(fd[0], F_SETFL, O_NONBLOCK);
	fcntl(fd[0], F_SETFD, FD_CLOEXEC);
	pid = child; pipe = fd[0]; out.clear(); status = -1;
	return true;
}

void Job::drain()
{
	char buf[4096];
	ssize_t n;
	while (pipe >= 0 && (n = read(pipe, buf, sizeof buf)) > 0)
		if (out.size() < 65536) out.append(buf, n);
}

bool Job::poll()
{
	if (!running()) return false;
	drain();
	int st = 0;
	const pid_t got = waitpid(pid, &st, WNOHANG);
	if (got == 0) return false;
	drain();
	status = got == pid && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
	close(pipe);
	pid = pipe = -1;
	return true;
}

void Job::finish()
{
	while (running() && !poll()) usleep(20000);
}

std::string firstLine(const std::string& file)
{
	std::ifstream f(file);
	std::string l;
	std::getline(f, l);
	return l;
}

static std::string trim(const std::string& s)
{
	const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
	return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// "key = value" lines; the last one of a key counts
std::string getConf(const std::string& file, const std::string& key, const std::string& otherwise)
{
	std::ifstream f(file);
	std::string line, value = otherwise;
	while (std::getline(f, line))
	{
		const size_t eq = line.find('=');
		if (eq != std::string::npos && trim(line.substr(0, eq)) == key) value = trim(line.substr(eq + 1));
	}
	return value;
}

static bool writeWhole(const std::string& file, const std::string& text)
{
	const std::string tmp = file + ".new";
	FILE* f = fopen(tmp.c_str(), "w");
	if (!f) return false;
	bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
	ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
	ok = fclose(f) == 0 && ok;
	if (ok) ok = rename(tmp.c_str(), file.c_str()) == 0;
	if (!ok) unlink(tmp.c_str());
	return ok;
}

bool setConf(const std::string& file, const std::string& key, const std::string& value)
{
	std::ifstream f(file);
	std::string line, out;
	bool done = false;
	while (std::getline(f, line))
	{
		const size_t eq = line.find('=');
		if (eq != std::string::npos && trim(line.substr(0, eq)) == key)
		{
			if (!done) out += key + " = " + value + "\n";
			done = true;
		}
		else out += line + "\n";
	}
	if (!done) out += key + " = " + value + "\n";
	return writeWhole(file, out);
}

std::string shellWord(const std::string& s)
{
	std::string out = "'";
	for (char c : s)
		if (c == '\'') out += "'\\''";
		else out += c;
	return out + "'";
}

// the panels' backlights: backlight1 lights the top one, backlight0 the bottom one
int System::brightness() const
{
	const std::string dir = root + "/sys/class/backlight/backlight1/";
	const int max = atoi(firstLine(dir + "max_brightness").c_str()), now = atoi(firstLine(dir + "brightness").c_str());
	return max > 0 ? (now * 100 + max / 2) / max : 50;
}

void System::setBrightness(int percent) const
{
	percent = std::max(5, std::min(100, percent));	// never black
	for (const char* panel : { "backlight1", "backlight0" })
	{
		const std::string dir = root + "/sys/class/backlight/" + panel + "/";
		const int max = atoi(firstLine(dir + "max_brightness").c_str());
		if (max > 0) std::ofstream(dir + "brightness") << std::max(1, (max * percent + 50) / 100) << "\n";
	}
	// bananad puts these back at the next start (tenths of a percent, top then bottom)
	writeWhole(card() + "/backlight", std::to_string(percent * 10) + " " + std::to_string(percent * 10) + "\n");
}

bool System::dark() const
{
	const std::string l = firstLine(root + "/sys/class/backlight/backlight1/bl_power");
	return !l.empty() && l != "0";
}

int System::volume() const
{
	int level = -1;
	if (FILE* p = popen((shellWord(tool("volume")) + " get 2>/dev/null").c_str(), "r"))
	{
		if (fscanf(p, "%d", &level) != 1) level = -1;
		pclose(p);
	}
	return level;
}

static void signalDaemon(const std::string& root, const char* name)
{
	DIR* d = opendir((root + "/proc").c_str());
	if (!d) return;
	while (dirent* e = readdir(d))
		if (atoi(e->d_name) > 1 && firstLine(root + "/proc/" + e->d_name + "/comm") == name) kill(atoi(e->d_name), SIGHUP);
	closedir(d);
}

void System::setVolume(int percent) const
{
	if (std::system((shellWord(tool("volume")) + " set " + std::to_string(std::max(0, std::min(100, percent))) + " >/dev/null 2>&1").c_str()) != 0) {}
	signalDaemon(root, "bananad");	// it keeps the level across restarts
}

void System::bananad(const std::string& key, const std::string& value) const
{
	setConf(card() + "/bananad.conf", key, value);
	signalDaemon(root, "bananad");
}

static std::string bananadGet(const System& s, const std::string& key, const std::string& otherwise)
{
	return getConf(s.card() + "/bananad.conf", key, getConf(s.root + "/etc/banana/bananad.conf", key, otherwise));
}

bool System::visitorLight() const { return bananadGet(*this, "visitor_light", "on") == "on"; }
void System::setVisitorLight(bool on) const { bananad("visitor_light", on ? "on" : "off"); }
int System::sleepMinutes() const { return atoi(bananadGet(*this, "autosleep_minutes", "10").c_str()); }
void System::setSleepMinutes(int m) const { bananad("autosleep_minutes", std::to_string(m)); }
bool System::lidSleeps() const { return bananadGet(*this, "lid_sleep", "yes") != "no"; }
void System::setLidSleeps(bool on) const { bananad("lid_sleep", on ? "yes" : "no"); }

std::string System::setting(const std::string& key, const std::string& otherwise) const { return getConf(card() + "/settings.conf", key, otherwise); }
void System::setSetting(const std::string& key, const std::string& value) const { setConf(card() + "/settings.conf", key, value); }

bool System::fastGames() const { return getConf(card() + "/settings.conf", "game_speed", "normal") == "fast"; }
void System::setFastGames(bool on) const { setConf(card() + "/settings.conf", "game_speed", on ? "fast" : "normal"); }
bool System::wifiOn() const { return getConf(card() + "/settings.conf", "wifi", "on") != "off"; }
void System::setWifiOn(bool on) const { setConf(card() + "/settings.conf", "wifi", on ? "on" : "off"); }

std::string System::version() const { return firstLine(root + "/etc/banana/version"); }

std::vector<aurora::Info::Package> System::packages() const
{
	std::vector<aurora::Info::Package> out;
	const std::string mine = version(), board = firstLine(root + "/etc/banana/board");
	if (FILE* p = popen((shellWord(tool("update")) + " list 2>/dev/null").c_str(), "r"))
	{
		char line[1024];
		while (fgets(line, sizeof line, p))
		{
			std::istringstream in(line);
			std::string path, version, forBoard;
			if (!std::getline(in, path, '\t') || !std::getline(in, version, '\t') || !std::getline(in, forBoard)) continue;
			aurora::Info::Package k;
			k.path = path; k.version = version;
			forBoard = trim(forBoard);
			// "old": not a higher number than the one running (our own builds keep the number)
			k.old = !mine.empty() && !version.empty() && (forBoard == board || forBoard == "universal") && compareVersions(version.c_str(), mine.c_str()) <= 0;
			out.push_back(k);
		}
		pclose(p);
	}
	return out;
}

bool System::bluetoothOn() const { return getConf(card() + "/settings.conf", "bluetooth", "off") == "on"; }
void System::setBluetoothOn(bool on) const { setConf(card() + "/settings.conf", "bluetooth", on ? "on" : "off"); }

// wpa_cli escapes odd names: \xNN, \\, \"
static std::string unescape(const std::string& s)
{
	std::string r;
	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] != '\\' || i + 1 >= s.size()) { r += s[i]; continue; }
		const char c = s[++i];
		if (c == 'x' && i + 2 < s.size() && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2]))
		{
			r += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
			i += 2;
		}
		else r += c;
	}
	return r;
}

std::vector<Network> parseScan(const std::string& scan)
{
	std::map<std::string, Network> best;
	std::istringstream in(scan);
	std::string line;
	while (std::getline(in, line))
	{
		std::vector<std::string> f;	// address, frequency, signal, flags, then the name
		size_t a = 0;
		for (int i = 0; i < 4; i++)
		{
			const size_t t = line.find('\t', a);
			if (t == std::string::npos) break;
			f.push_back(line.substr(a, t - a));
			a = t + 1;
		}
		if (f.size() < 4) continue;
		Network n;
		n.ssid = unescape(line.substr(a));
		if (n.ssid.empty() || n.ssid.find('\0') != std::string::npos) continue;	// hidden
		n.dbm = atoi(f[2].c_str());
		const std::string& flags = f[3];
		const bool psk = flags.find("PSK") != std::string::npos, sae = flags.find("SAE") != std::string::npos;
		if (flags.find("EAP") != std::string::npos || flags.find("WEP") != std::string::npos || flags.find("OWE") != std::string::npos)
			n.unsupported = true;
		else if (psk || sae) { n.secured = true; n.saeOnly = sae && !psk; }
		// one row a name: the strongest, but one with a password before one without (so a saved password is never
		// used to join an open network that borrowed the name)
		auto it = best.find(n.ssid);
		if (it == best.end() || (n.secured != it->second.secured ? n.secured : it->second.dbm < n.dbm)) best[n.ssid] = n;
	}
	std::vector<Network> out;
	for (auto& kv : best) out.push_back(kv.second);
	std::stable_sort(out.begin(), out.end(), [](const Network& x, const Network& y) { return x.dbm > y.dbm; });
	return out;
}

std::vector<Device> parseDevices(const std::string& list)
{
	std::vector<Device> out;
	for (size_t at = 0; at < list.size();)
	{
		size_t end = list.find('\n', at);
		if (end == std::string::npos) end = list.size();
		const std::string line = list.substr(at, end - at);
		at = end + 1;
		std::vector<std::string> f;
		size_t from = 0;
		for (int i = 0; i < 4; i++)
		{
			const size_t tab = line.find('\t', from);
			if (tab == std::string::npos) break;
			f.push_back(line.substr(from, tab - from));
			from = tab + 1;
		}
		if (f.size() != 4 || f[0].size() != 17 || from >= line.size()) continue;
		Device d;
		d.mac = f[0];
		d.paired = f[1] == "1";
		d.connected = f[2] == "1";
		d.kind = f[3];
		d.name = line.substr(from);
		out.push_back(d);
	}
	std::stable_sort(out.begin(), out.end(), [](const Device& a, const Device& b)
		{ return a.connected * 2 + a.paired > b.connected * 2 + b.paired; });
	return out;
}

bool passwordOk(const std::string& p)
{
	if (p.size() < 8 || p.size() > 63) return false;
	for (unsigned char c : p) if (c < 0x20 || c > 0x7e) return false;
	return true;
}

namespace {
struct Block { std::string ssid, text; int priority = 0; };

std::string ssidLine(const std::string& ssid)	// how a name is written in wifi.conf
{
	bool printable = true;
	for (unsigned char c : ssid) if (c < 0x20 || c > 0x7e) printable = false;
	if (printable) return "\"" + ssid + "\"";
	std::string hex;
	char h[3];
	for (unsigned char c : ssid) { snprintf(h, sizeof h, "%02x", c); hex += h; }
	return hex;
}

// wifi.conf taken apart: what stands before the first network, and each network's block as written
void readNetworks(const std::string& file, std::string& head, std::vector<Block>& blocks)
{
	std::ifstream f(file);
	std::string line;
	bool in = false;
	while (std::getline(f, line))
	{
		const std::string t = trim(line);
		if (!in && t.compare(0, 9, "network={") == 0) { in = true; blocks.push_back(Block()); }
		if (!in) { head += line + "\n"; continue; }
		Block& b = blocks.back();
		b.text += line + "\n";
		if (t.compare(0, 5, "ssid=") == 0)
		{
			std::string v = t.substr(5);
			if (v.size() >= 2 && v.front() == '"' && v.back() == '"') b.ssid = v.substr(1, v.size() - 2);
			else for (size_t i = 0; i + 1 < v.size(); i += 2) b.ssid += (char)strtol(v.substr(i, 2).c_str(), nullptr, 16);
		}
		if (t.compare(0, 9, "priority=") == 0) b.priority = atoi(t.c_str() + 9);
		if (t == "}") in = false;
	}
}
}

std::vector<std::string> System::savedNetworks() const
{
	std::string head;
	std::vector<Block> blocks;
	readNetworks(card() + "/wifi.conf", head, blocks);
	std::vector<std::string> out;
	for (const Block& b : blocks) out.push_back(b.ssid);
	return out;
}

bool System::remember(const Network& n, const std::string& password) const
{
	if (n.ssid.empty() || n.unsupported || (n.secured && !passwordOk(password))) return false;
	std::string head, out;
	std::vector<Block> blocks;
	readNetworks(card() + "/wifi.conf", head, blocks);
	int top = 0;
	for (const Block& b : blocks) top = std::max(top, b.priority);
	out = head + "network={\n\tssid=" + ssidLine(n.ssid) + "\n";
	if (!n.secured) out += "\tkey_mgmt=NONE\n";
	else
	{
		out += "\tpsk=\"" + password + "\"\n";
		if (n.saeOnly) out += "\tkey_mgmt=SAE\n\tieee80211w=2\n";
	}
	out += "\tpriority=" + std::to_string(top + 1) + "\n}\n";
	for (const Block& b : blocks) if (b.ssid != n.ssid) out += b.text;
	return writeWhole(card() + "/wifi.conf", out);
}

bool System::prefer(const std::string& ssid) const
{
	std::string head, first, rest;
	std::vector<Block> blocks;
	readNetworks(card() + "/wifi.conf", head, blocks);
	int top = 0;
	for (const Block& b : blocks) top = std::max(top, b.priority);
	for (const Block& b : blocks)
		if (b.ssid != ssid || !first.empty()) rest += b.text;
		else
		{
			std::istringstream in(b.text);
			std::string line;
			while (std::getline(in, line))
			{
				if (trim(line).compare(0, 9, "priority=") == 0) continue;
				if (trim(line) == "}") first += "\tpriority=" + std::to_string(top + 1) + "\n";
				first += line + "\n";
			}
		}
	return !first.empty() && writeWhole(card() + "/wifi.conf", head + first + rest);
}

// one system's "key = value" in systems.conf
static std::string systemValue(const std::string& file, const std::string& system, const std::string& key)
{
	std::ifstream f(file);
	std::string line, value;
	bool mine = false;
	while (std::getline(f, line))
	{
		const std::string t = trim(line);
		if (!t.empty() && t[0] == '[') { mine = t == "[" + system + "]"; continue; }
		const size_t eq = t.find('=');
		if (mine && eq != std::string::npos && t[0] != '#' && trim(t.substr(0, eq)) == key) value = trim(t.substr(eq + 1));
	}
	return value;
}

static void replaceAll(std::string& s, const std::string& from, const std::string& to)
{
	for (size_t at = 0; (at = s.find(from, at)) != std::string::npos; at += to.size()) s.replace(at, from.size(), to);
}

// the start-up's merged list (the card's own changes in it), else the built-in one
static std::string systemsFile(const std::string& root)
{
	const std::string conf = root + "/run/banana/systems.conf";
	return access(conf.c_str(), R_OK) == 0 ? conf : root + "/etc/banana/systems.conf";
}

std::vector<Console> System::consoles() const
{
	const std::string conf = systemsFile(root);
	std::vector<Console> out;
	std::ifstream f(conf);
	std::string line;
	while (std::getline(f, line))
	{
		const std::string t = trim(line);
		if (t.size() < 3 || t[0] != '[' || t.back() != ']') continue;
		Console c;
		c.id = t.substr(1, t.size() - 2);
		// DS and 3DS have their own tiles; ports are scripts, not game files
		if (c.id == "nds" || c.id == "3ds" || c.id == "petersgames" || c.id == "ports") continue;
		const std::string run = systemValue(conf, c.id, "run");
		if (run.empty() || run[0] != '/' || access((root + run.substr(0, run.find(' '))).c_str(), X_OK) != 0) continue;
		c.name = systemValue(conf, c.id, "name");
		if (c.name.empty()) c.name = c.id;
		std::istringstream words(systemValue(conf, c.id, "ext"));
		for (std::string w; words >> w;) if (w != "sh") c.ext.push_back(w);
		if (!c.ext.empty()) out.push_back(std::move(c));
	}
	return out;
}

Launch System::launch(const std::string& game) const
{
	Launch l;
	std::string ext = game.substr(game.rfind('.') + 1);
	for (char& c : ext) c = (char)tolower((unsigned char)c);
	const bool mine = game.compare(0, (root + "/usr/share/aurora/games/").size(), root + "/usr/share/aurora/games/") == 0;
	l.system = mine ? "petersgames" : ext == "nds" || ext == "dsi" ? "nds" : "3ds";
	const std::string conf = systemsFile(root);
	// another console's game is in that console's folder: roms/<id>/<file>
	const size_t slash = game.rfind('/'), before = slash == std::string::npos || !slash ? std::string::npos : game.rfind('/', slash - 1);
	if (!mine && before != std::string::npos && game.compare(before >= 5 ? before - 5 : 0, 6, "/roms/") == 0)
	{
		const std::string folder = game.substr(before + 1, slash - before - 1);
		if (folder != "nds" && folder != "3ds" && !systemValue(conf, folder, "run").empty()) l.system = folder;
	}
	const std::string run = systemValue(conf, l.system, "run");
	l.perf = systemValue(conf, l.system, "perf");
	if (l.perf.empty()) l.perf = "balanced";
	if (run.empty()) { l.problem = "This image has no way to run it"; return l; }
	const std::string program = run.substr(0, run.find(' '));
	if (!program.empty() && program[0] == '/' && access((root + program).c_str(), X_OK) != 0) { l.problem = program + " is missing"; return l; }
	l.command = run;
	replaceAll(l.command, "%ROM%", shellWord(game));
	replaceAll(l.command, "%SYSTEM%", shellWord(l.system));
	return l;
}

// banana/aurora-played.txt: "<seconds>\t<game>" a line
static std::map<std::string, long> readPlayed(const std::string& file)
{
	std::map<std::string, long> out;
	std::ifstream f(file);
	std::string line;
	while (std::getline(f, line))
	{
		const size_t tab = line.find('\t');
		if (tab != std::string::npos) out[line.substr(tab + 1)] = atol(line.c_str());
	}
	return out;
}

// a small file of "<name>\t<value>" lines
static std::map<std::string, std::string> readPairs(const std::string& file)
{
	std::map<std::string, std::string> out;
	std::ifstream f(file);
	std::string line;
	while (std::getline(f, line))
	{
		const size_t tab = line.find('\t');
		if (tab != std::string::npos) out[line.substr(0, tab)] = line.substr(tab + 1);
	}
	return out;
}
static void writePairs(const std::string& file, const std::map<std::string, std::string>& all)
{
	std::string out;
	for (const auto& kv : all) out += kv.first + "\t" + kv.second + "\n";
	writeWhole(file, out);
}

long System::played(const std::string& game) const { return readPlayed(card() + "/aurora-played.txt")[game]; }

std::map<std::string, long> System::allPlayed() const { return readPlayed(card() + "/aurora-played.txt"); }

long dayOf(long when)
{
	const time_t t = when;
	tm d = {};
	localtime_r(&t, &d);
	d.tm_hour = 12; d.tm_min = d.tm_sec = 0;	// (counted as if it were UTC: no summer time in between)
	return timegm(&d) / 86400;
}

std::string dateOf(long day)
{
	const time_t t = day * 86400;
	tm d = {};
	gmtime_r(&t, &d);
	char out[32];
	strftime(out, sizeof out, "%Y-%m-%d", &d);
	return out;
}

// banana/aurora-days.txt: "<date>\t<seconds>" a line
std::vector<PlayDay> System::playDays() const
{
	std::vector<PlayDay> out;
	for (const auto& kv : readPairs(card() + "/aurora-days.txt"))
	{
		tm d = {};
		if (sscanf(kv.first.c_str(), "%d-%d-%d", &d.tm_year, &d.tm_mon, &d.tm_mday) != 3) continue;
		d.tm_year -= 1900; d.tm_mon--;
		PlayDay p;
		p.number = timegm(&d) / 86400;
		p.seconds = atol(kv.second.c_str());
		out.push_back(p);
	}
	return out;	// (a map's order is the dates' order)
}

std::map<std::string, std::string> System::earned() const { return readPairs(card() + "/aurora-badges.txt"); }
std::map<std::string, std::string> System::rares() const { return readPairs(card() + "/starfolks-moves.txt"); }
std::map<std::string, std::string> System::hats() const { return readPairs(card() + "/starfolks-hats.txt"); }
void System::setHats(const std::map<std::string, std::string>& all) const { writePairs(card() + "/starfolks-hats.txt", all); }
void System::setRares(const std::map<std::string, std::string>& all) const { writePairs(card() + "/starfolks-moves.txt", all); }
void System::setEarned(const std::map<std::string, std::string>& all) const { writePairs(card() + "/aurora-badges.txt", all); }

void System::addPlayed(const std::string& game, long seconds, long when) const
{
	if (!when) when = (long)time(nullptr);
	// The day too, for the achievements and the streak: not for an app, not for a look of a few seconds, and not while
	// the clock was never set (it starts long before there was a Starlight)
	const long today = dayOf(when);
	if (seconds >= 60 && today >= 20454 && game.find("/roms/ports/") == std::string::npos)
	{
		auto days = readPairs(card() + "/aurora-days.txt");
		std::string& d = days[dateOf(today)];
		d = std::to_string(atol(d.c_str()) + seconds);
		writePairs(card() + "/aurora-days.txt", days);
	}
	auto all = readPlayed(card() + "/aurora-played.txt");
	all[game] += seconds;
	std::string out;
	for (auto& kv : all) out += std::to_string(kv.second) + "\t" + kv.first + "\n";
	writeWhole(card() + "/aurora-played.txt", out);
	auto recent = playedWhen();	// (read before the last one is written anew: a card from before this file has only that)
	recent[game] = when;
	out.clear();
	for (auto& kv : recent) out += std::to_string(kv.second) + "\t" + kv.first + "\n";
	writeWhole(card() + "/aurora-recent.txt", out);
	writeWhole(card() + "/aurora-last.txt", std::to_string(when) + "\t" + game + "\n");
}

// banana/aurora-recent.txt: "<when>\t<game>" a line
std::map<std::string, long> System::playedWhen() const
{
	std::map<std::string, long> out;
	for (const auto& kv : readPlayed(card() + "/aurora-recent.txt")) if (kv.second > 0 && !kv.first.empty()) out[kv.first] = kv.second;
	long when = 0;
	const std::string game = lastPlayed(when);
	if (!game.empty() && when > 0) out[game] = std::max(out[game], when);
	return out;
}

// banana/aurora-favourites.txt: a game a line. One that isn't on the card now keeps its line: the card may be the other one
std::vector<std::string> System::favourites() const
{
	std::vector<std::string> out;
	std::ifstream f(card() + "/aurora-favourites.txt");
	for (std::string line; std::getline(f, line);)
		if (!line.empty() && std::find(out.begin(), out.end(), line) == out.end()) out.push_back(line);
	return out;
}

void System::setFavourite(const std::string& game, bool on) const
{
	std::vector<std::string> all = favourites();
	all.erase(std::remove(all.begin(), all.end(), game), all.end());
	if (on) all.push_back(game);
	std::string out;
	for (const std::string& g : all) out += g + "\n";
	writeWhole(card() + "/aurora-favourites.txt", out);
}

std::string System::lastPlayed(long& when) const
{
	const std::string line = firstLine(card() + "/aurora-last.txt");
	const size_t tab = line.find('\t');
	when = atol(line.c_str());
	return tab == std::string::npos ? "" : line.substr(tab + 1);
}

}
