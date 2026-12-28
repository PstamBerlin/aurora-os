#include <sys/wait.h>
#include <unistd.h>
#include "shell.h"
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <cctype>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include "../aurora/draw.h"
#include "../buddies/face.h"

namespace menu {

using aurora::Change;
using aurora::Key;
using aurora::Prefs;

namespace {

const int ROWS = 4;
const char* const NAMES[ROWS] = { "Turn off", "Restart", "Old menu", "Back" };
const float ROW_X = 120, ROW_Y = 64, ROW_W = 400, ROW_H = 72, ROW_STEP = 92;

int rowAt(float x, float y)
{
	for (int i = 0; i < ROWS; i++)
		if (x >= ROW_X && x < ROW_X + ROW_W && y >= ROW_Y + i * ROW_STEP && y < ROW_Y + i * ROW_STEP + ROW_H) return i;
	return -1;
}

}

std::vector<aurora::Item> games(const std::vector<std::string>& folders, const System& sys)
{
	std::vector<aurora::Item> out;
	for (const std::string& folder : folders)
	{
		DIR* d = opendir(folder.c_str());
		if (!d) continue;
		while (dirent* e = readdir(d))
		{
			std::string name = e->d_name;
			const size_t dot = name.rfind('.');
			if (name[0] == '.' || dot == std::string::npos) continue;
			std::string ext = name.substr(dot + 1);
			for (char& c : ext) c = (char)tolower((unsigned char)c);
			if (ext != "nds" && ext != "dsi" && ext != "3ds" && ext != "3dsx" && ext != "cci" && ext != "zcci" && ext != "cxi") continue;
			aurora::Item it;
			it.key = folder + "/" + name;
			it.title = name.substr(0, dot);
			it.system = ext == "nds" || ext == "dsi" ? "DS" : "3DS";
			it.icon = aurora::readGameInfo(it.key).icon;
			it.seconds = sys.played(it.key);
			aurora::customArt(sys.card(), it.key, it);
			aurora::boxArt(it.key, it);
			out.push_back(std::move(it));
		}
		closedir(d);
	}
	std::sort(out.begin(), out.end(), [](const aurora::Item& a, const aurora::Item& b)
	{
		return std::lexicographical_compare(a.title.begin(), a.title.end(), b.title.begin(), b.title.end(),
			[](unsigned char x, unsigned char y) { return tolower(x) < tolower(y); });
	});
	return out;
}

// Every other console's games, each console's in a folder named after it (roms/<console>/, both cards)
static void addConsoleGames(const System& sys, std::vector<aurora::Item>& out)
{
	const std::vector<Console> consoles = sys.consoles();
	for (const char* base : { "/data/roms/", "/run/sd2/roms/" })
		for (const Console& c : consoles)
		{
			const std::string folder = sys.root + base + c.id;
			DIR* d = opendir(folder.c_str());
			if (!d) continue;
			std::vector<std::string> names;
			while (dirent* e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name);
			closedir(d);
			std::sort(names.begin(), names.end());
			for (const std::string& name : names)
			{
				const size_t dot = name.rfind('.');
				if (dot == std::string::npos) continue;
				std::string ext = name.substr(dot + 1);
				for (char& ch : ext) ch = (char)tolower((unsigned char)ch);
				if (std::find(c.ext.begin(), c.ext.end(), ext) == c.ext.end()) continue;
				// a CD's .bin beside its .cue is a part of that game, not one of its own
				if (ext == "bin" && std::binary_search(names.begin(), names.end(), name.substr(0, dot) + ".cue")) continue;
				aurora::Item it;
				it.key = folder + "/" + name;
				it.title = name.substr(0, dot);
				it.system = it.group = c.name;
				it.seconds = sys.played(it.key);
				aurora::customArt(sys.card(), it.key, it);
			aurora::boxArt(it.key, it);
				out.push_back(std::move(it));
			}
		}
	// Ports and the apps unpacked beside them (BananaBrowser): each is a script in roms/ports, shown in "Apps"
	for (const char* base : { "/data/roms/ports", "/run/sd2/roms/ports" })
	{
		const std::string folder = sys.root + base;
		DIR* d = opendir(folder.c_str());
		if (!d) continue;
		std::vector<std::string> names;
		while (dirent* e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name);
		closedir(d);
		std::sort(names.begin(), names.end());
		for (const std::string& name : names)
		{
			if (name.size() < 4 || name.compare(name.size() - 3, 3, ".sh")) continue;
			aurora::Item it;
			it.key = folder + "/" + name;
			if (!sys.launch(it.key).problem.empty()) continue;	// this image has nothing to run ports with
			it.title = name.substr(0, name.size() - 3);
			it.system = it.group = "Apps";
			it.seconds = sys.played(it.key);
			aurora::customArt(sys.card(), it.key, it);
			out.push_back(std::move(it));
		}
	}
}

// the clock follows settings.conf's time zone, when it has one
void Shell::useZone()
{
	const std::string tz = sys.setting("timezone", "");
	if (!tz.empty()) { setenv("TZ", tz.c_str(), 1); tzset(); }
}

Shell::Shell(System& sys, const std::string& assets, const std::vector<std::string>& folders)
	: sys(sys), folders(folders), grid(assets), prefs(assets, true), net(sys, assets), card(sys, assets), blue(sys, assets), post(sys, assets),
	  people(sys, assets),
	  art(new aurora::Art(assets)), order(sys.card() + "/aurora-home.txt")
{
	useZone();
	aurora::lookName() = aurora::LOOKS[aurora::choiceOf(aurora::LOOKS, sys.setting("aurora_look", ""))].value;
	grid.load(order);
	reload();
}

Shell::~Shell() = default;

void Shell::reload()
{
	std::vector<aurora::Item> list = games(folders, sys);
	addConsoleGames(sys, list);
	aurora::Item files, set, mail;
	files.key = "@files"; files.title = "Files"; files.folder = true;
	set.key = "@settings"; set.title = "Settings";
	// Mail, when this system has its helper (aurora-mail): a tile with an envelope drawn here
	if (access((sys.root + "/usr/bin/aurora-mail").c_str(), X_OK) == 0)
	{
		mail.key = "@mail"; mail.title = "Mail"; mail.system = "Aurora OS";
		const int n = 96;
		mail.icon.w = mail.icon.h = n;
		mail.icon.px.assign(n * n, 0xff3b2a78u);
		auto dot = [&](int x, int y) { for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (x + dx >= 0 && x + dx < n && y + dy >= 0 && y + dy < n) mail.icon.px[(y + dy) * n + x + dx] = 0xfff3efffu; };
		for (int x = 16; x <= 80; x++) { dot(x, 28); dot(x, 68); }
		for (int y = 28; y <= 68; y++) { dot(16, y); dot(80, y); }
		for (int i = 0; i <= 32; i++) { dot(16 + i, 28 + i * 22 / 32); dot(80 - i, 28 + i * 22 / 32); }
		list.push_back(std::move(mail));
	}
	list.push_back(std::move(files));
	list.push_back(std::move(set));
	// Aurora Buddies: its picture is your main buddy, or one of ours while there is none
	{
		aurora::Item it;
		it.key = "@buddies"; it.title = "Aurora Buddies"; it.system = "Aurora OS";
		std::vector<buddies::Buddy> all;
		{
			std::ifstream f(people.ownFile(), std::ios::binary);
			const std::vector<uint8_t> db(std::istreambuf_iterator<char>(f), {});
			if (buddies::dbOk(db)) all = buddies::readDb(db);
		}
		buddies::Buddy ours;
		ours.hair = 0x46; ours.hairColor = 6; ours.mouth = 0x1b; ours.mouthColor = 2; ours.makeup = 1;
		const int n = 96;
		aurora::Canvas c(n, n);
		std::fill(c.px.begin(), c.px.end(), 0xff7a5cf0u);
		buddies::drawPortrait(c, all.empty() ? ours : all[0], 0, 0, aurora::W);
		it.icon.w = it.icon.h = n;
		it.icon.px = c.px;
		list.push_back(std::move(it));
	}
	grid.setItems(std::move(list));
}

void Shell::openSettings()
{
	prefs.open();
	prefs.values.brightness = sys.brightness();
	prefs.values.volume = sys.volume();
	prefs.values.sleepMinutes = sys.sleepMinutes();
	prefs.values.lidSleeps = sys.lidSleeps();
	prefs.values.fast = sys.fastGames();
	prefs.values.zone = aurora::choiceOf(aurora::ZONES, sys.setting("timezone", "UTC0"));
	prefs.values.sounds = aurora::choiceOf(aurora::SOUND_LEVELS, sys.setting("sounds", "on"));
	prefs.values.look = aurora::choiceOf(aurora::LOOKS, sys.setting("aurora_look", ""));
	prefs.info.version = sys.version();
	prefs.info.install.clear();
	nextInfo = 0;
	at = Settings;
}

void Shell::openPower()
{
	if (at != Power) before = at;
	at = Power;
	pick = 3;
}

// (a folder item is the home screen's "open folder": here that is Files)
Do Shell::act(const aurora::Action& a)
{
	if (a.type == aurora::Action::Changed) grid.save(order);
	if (a.type == aurora::Action::OpenFolder) { card.open(); at = Card; }
	if (a.type != aurora::Action::Launch) return Do::Nothing;
	if (a.key == "@settings") { openSettings(); return Do::Nothing; }
	if (a.key == "@mail") { post.open(); at = Post; return Do::Nothing; }
	if (a.key == "@buddies") { people.open(); at = People; return Do::Nothing; }
	chosen = a.key;
	return Do::Launch;
}

Do Shell::change(const Change& c)
{
	switch (c.type)
	{
	case Change::Brightness: sys.setBrightness(c.value); break;
	case Change::Volume: sys.setVolume(c.value); break;
	case Change::Sleep: sys.setSleepMinutes(c.value); break;
	case Change::Lid: sys.setLidSleeps(c.value); break;
	case Change::Speed: sys.setFastGames(c.value); break;
	case Change::Zone: sys.setSetting("timezone", aurora::ZONES[c.value].value); useZone(); break;
	case Change::Sounds: sys.setSetting("sounds", aurora::SOUND_LEVELS[c.value].value); break;
	case Change::Look:
		sys.setSetting("aurora_look", aurora::LOOKS[c.value].value);
		aurora::lookName() = aurora::LOOKS[c.value].value;
		break;
	case Change::Wifi:
	{
		sys.setWifiOn(c.value);
		Job run;
		run.start({ "/bin/sh", "-c", shellWord(sys.tool("wifi")) + (c.value ? " up" : " down") + " >/dev/null 2>&1 &" });
		break;
	}
	case Change::Tv:
	{
		// aurora-cast (src/cast) until it is turned off or the console restarts: never on by itself
		const std::string pid = shellWord(sys.root + "/run/banana/cast.pid"), log = shellWord(sys.card() + "/logs/tv.log");
		// (waited for: both return at once, and the row must not read the file before it is there)
		const std::string run = c.value ? "mkdir -p " + shellWord(sys.card() + "/logs") + "; aurora-cast >" + log + " 2>&1 </dev/null & echo $! >" + pid
			: "kill \"$(cat " + pid + ")\" 2>/dev/null; rm -f " + pid;
		if (std::system(run.c_str()) != 0) say("Show on TV didn't start");
		prefs.info.tv = c.value;
		nextInfo = 0;
		break;
	}
	case Change::Tailscale:
		// (kept in settings.conf: rcS starts it again after a restart)
	{
		// ("up" says 2 when the card has no Tailscale: the page may not have asked how it is yet)
		const int went = std::system((shellWord(sys.tool("tailscale")) + (c.value ? " up" : " down") + " >/dev/null 2>&1").c_str());
		const bool missing = c.value && WIFEXITED(went) && WEXITSTATUS(went) == 2;
		if (missing) say("Tailscale's programs go in banana/tailscale on the card");
		else if (c.value && went != 0) say("Tailscale didn't start");
		sys.setSetting("tailscale", c.value && went == 0 ? "on" : "off");
		nextInfo = 0;
		break;
	}
	case Change::Show:
		nextInfo = 0;
		if (prefs.page() == Prefs::Updates) prefs.info.packages = sys.packages();
		break;
	case Change::Install:
		if (c.value >= 0 && c.value < (int)prefs.info.packages.size())
		{
			std::remove((sys.root + "/run/banana/update-status").c_str());
			Job run;
			run.start({ "/bin/sh", "-c", shellWord(sys.tool("update")) + " apply " + shellWord(prefs.info.packages[c.value].path) + " >/dev/null 2>&1 &" });
		}
		break;
	case Change::Restart: return Do::Restart;
	case Change::Open:
		if (c.section == "Network") { net.open(); at = Network; }
		if (c.section == "power") openPower();
		if (c.section == "Bluetooth") { blue.open(); at = Devices; }
		break;
	case Change::Close: at = Home; break;
	default: break;
	}
	return Do::Nothing;
}

Do Shell::choose(int row)
{
	if (card.busy()) { at = before; notice = "Wait for the copy to finish"; return Do::Nothing; }
	if (row == 0) return Do::PowerOff;
	if (row == 1) return Do::Restart;
	if (row == 2) return Do::OldMenu;
	at = before;
	return Do::Nothing;
}

Do Shell::start()
{
	notice.clear();
	if (at == Power) { at = before; return Do::Nothing; }
	if (at == Network && net.typing()) { net.start(); return Do::Nothing; }
	if (at == Post && post.typing()) { post.start(); return Do::Nothing; }
	if (at == People && people.busy()) { people.start(); return Do::Nothing; }
	if (at == Settings && prefs.installing()) return Do::Nothing;	// nothing interrupts an update
	openPower();
	return Do::Nothing;
}

Do Shell::key(Key k)
{
	notice.clear();
	switch (at)
	{
	case Home: return act(grid.key(k));
	case Settings: return change(prefs.key(k));
	case Network: if (!net.key(k)) openSettings(); break;
	case Devices: if (!blue.key(k)) openSettings(); break;
	case Card: if (!card.key(k)) { reload(); at = Home; } break;
	case Post: if (!post.key(k)) at = Home; break;
	case People: if (!people.key(k)) { reload(); at = Home; } break;
	case Power:
		if (k == Key::Up) pick = std::max(0, pick - 1);
		else if (k == Key::Down) pick = std::min(ROWS - 1, pick + 1);
		else if (k == Key::A) return choose(pick);
		else if (k == Key::B) at = before;
		break;
	}
	return Do::Nothing;
}

// The home screen and Settings follow the finger; the other pages take a tap where it lets go
Do Shell::touchDown(float x, float y, double now)
{
	notice.clear();
	finger = true;
	fingerX = x; fingerY = y;
	if (at == Home) return act(grid.touchDown(x, y, now));
	if (at == Settings) return change(prefs.touchDown(x, y));
	if (at == Power && rowAt(x, y) >= 0 && rowAt(x, y) != pick) { pick = rowAt(x, y); finger = false; }
	return Do::Nothing;
}

Do Shell::touchMove(float x, float y, double now)
{
	if (!finger) return Do::Nothing;
	if (at == Home) return act(grid.touchMove(x, y, now));
	if (at == Settings) return change(prefs.touchMove(x, y));
	return Do::Nothing;
}

Do Shell::touchUp(float x, float y, double now)
{
	// a finger that went down on another page does nothing here
	if (!finger) return Do::Nothing;
	finger = false;
	switch (at)
	{
	case Home: return act(grid.touchUp(x, y, now));
	case Settings: return change(prefs.touchUp(x, y));
	case Network: net.tap(x, y); break;
	case Devices: blue.tap(x, y); break;
	case Card: card.tap(x, y); break;
	case Post: post.tap(x, y); break;
	case People: people.tap(x, y); break;
	case Power:
		// a tap chooses a row, a tap on the chosen row does it
		if (rowAt(x, y) == pick && rowAt(fingerX, fingerY) == pick) return choose(pick);
		break;
	}
	return Do::Nothing;
}

bool Shell::tick(double now)
{
	bool changed = false;
	if (at == Home) { const bool was = grid.moving(); grid.tick(now); changed = was != grid.moving(); }
	if (at == Network) changed = net.tick(now);
	if (at == Post && post.tick()) changed = true;
	if (at == People && people.tick(now)) changed = true;
	if (card.busy() && card.tick()) changed = true;
	if (blue.busy() && blue.tick()) changed = true;
	if (at == Settings && prefs.page() != Prefs::Main && now >= nextInfo)
	{
		nextInfo = now + (prefs.installing() ? .5 : 2);
		aurora::Info& in = prefs.info;
		if (prefs.page() == Prefs::Wireless)
		{
			in.wifiOn = sys.wifiOn();
			// (still on from before the menu started again)
			in.tv = !access((sys.root + "/run/banana/cast.pid").c_str(), F_OK);
			in.connected = false;
			in.ssid.clear(); in.ip.clear();
			if (in.wifiOn)
				if (FILE* p = popen((shellWord(sys.tool("wifi")) + " status 2>/dev/null").c_str(), "r"))
				{
					char line[256];
					while (fgets(line, sizeof line, p))
					{
						std::string l = line;
						if (!l.empty() && l.back() == '\n') l.pop_back();
						if (l == "wpa_state=COMPLETED") in.connected = true;
						if (l.compare(0, 5, "ssid=") == 0) in.ssid = l.substr(5);
						if (l.compare(0, 11, "ip_address=") == 0) in.ip = l.substr(11);
					}
					pclose(p);
				}
			in.vpn = "off"; in.vpnUrl.clear(); in.vpnIp.clear();
			if (FILE* p = popen((shellWord(sys.tool("tailscale")) + " status 2>/dev/null").c_str(), "r"))
			{
				char line[256];
				while (fgets(line, sizeof line, p))
				{
					std::string l = line;
					if (!l.empty() && l.back() == '\n') l.pop_back();
					if (l.compare(0, 6, "state=") == 0) in.vpn = l.substr(6);
					if (l.compare(0, 4, "url=") == 0) in.vpnUrl = l.substr(4);
					if (l.compare(0, 3, "ip=") == 0) in.vpnIp = l.substr(3);
				}
				pclose(p);
			}
		}
		else
		{
			const std::string state = firstLine(sys.root + "/run/banana/update-status");
			if (!state.empty()) in.install = state;
		}
		changed = true;
	}
	return changed;
}

void Shell::draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& status)
{
	aurora::Status s = status;
	s.notice = notice;
	const Page shown = at == Power ? before : at;
	if (shown == Home) { grid.drawTop(top, s); grid.drawBottom(bottom); }
	if (shown == Settings) { prefs.drawTop(top, s); prefs.drawBottom(bottom); }
	if (shown == Network) net.draw(top, bottom, s);
	if (at != People) people.stale();
	if (shown == People) people.draw(top, bottom, s);
	if (shown == Post) post.draw(top, bottom, s);
	if (shown == Card) card.draw(top, bottom, s);
	if (shown == Devices) blue.draw(top, bottom, s);
	if (at != Power) return;
	aurora::Pen p(bottom);
	art->background(bottom, art->bottomBg);
	for (int i = 0; i < ROWS; i++)
	{
		const float y = ROW_Y + i * ROW_STEP;
		p.box(ROW_X, y, ROW_W, ROW_H, 24, i == pick ? 0x44ffd86b : 0x1cffffff, i == pick ? 4 : 2, i == pick ? aurora::ACCENT : 0x26ffffff);
		art->text(bottom, art->heavy, NAMES[i], aurora::W / 2, y + 18, 28, aurora::INK, 1);
	}
	art->text(bottom, art->bold, "A choose     B back", aurora::W / 2, aurora::H - 26, 15, aurora::SUB, 1);
}

}
