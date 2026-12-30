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
#include "../buddies/hats.h"

namespace menu {

using aurora::Change;
using aurora::Key;
using aurora::Prefs;

namespace {

const int ROWS = 3;
const char* const NAMES[ROWS] = { "Turn off", "Restart", "Back" };
const float ROW_X = 120, ROW_Y = 100, ROW_W = 400, ROW_H = 72, ROW_STEP = 92;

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
				it.away = true;	// (the page of consoles opens it)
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

// Your wallpaper is kept as the points of the screen, cut to size already: a photo of many megabytes would hold up
// every start. (written beside it and renamed, as the home screen's order is)
static bool writeRaw(const std::string& file, const aurora::Picture& p)
{
	const std::string tmp = file + ".new";
	FILE* f = fopen(tmp.c_str(), "wb");
	if (!f) return false;
	const uint32_t head[3] = { 0x57414c4c, (uint32_t)p.w, (uint32_t)p.h };
	bool ok = fwrite(head, sizeof head, 1, f) == 1 && fwrite(p.px.data(), 4, p.px.size(), f) == p.px.size();
	ok = !fclose(f) && ok;
	if (ok && !std::rename(tmp.c_str(), file.c_str())) return true;
	std::remove(tmp.c_str());
	return false;
}

static aurora::Picture readRaw(const std::string& file)
{
	aurora::Picture p;
	FILE* f = fopen(file.c_str(), "rb");
	if (!f) return p;
	uint32_t head[3];
	if (fread(head, sizeof head, 1, f) == 1 && head[0] == 0x57414c4c && head[1] >= 64 && head[1] <= 2048 && head[2] >= 64 && head[2] <= 2048)
	{
		p.px.resize((size_t)head[1] * head[2]);
		if (fread(p.px.data(), 4, p.px.size(), f) == p.px.size()) { p.w = (int)head[1]; p.h = (int)head[2]; }
		else p.px.clear();
		for (uint32_t& q : p.px) q |= 0xff000000u;
	}
	fclose(f);
	return p;
}

Shell::Shell(System& sys, const std::string& assets, const std::vector<std::string>& folders)
	: sys(sys), folders(folders), grid(assets), prefs(assets, true), net(sys, assets), card(sys, assets), blue(sys, assets), post(sys, assets),
	  people(sys, assets), machines(assets), won(assets), album(sys, assets), player(sys, assets), chats(sys, assets), square(sys, assets), puzzle(assets), door(sys, assets), hills(sys, assets), grove(sys, assets), downhill(sys, assets), brave(sys, assets), arcade(sys, assets), search(sys, assets), bar(sys, assets), live(assets),
	  art(new aurora::Art(assets)), order(sys.card() + "/aurora-home.txt")
{
	search.card = [this](const aurora::Item& it, int size) { return grid.card(it, size); };
	door.games = [this] { return grid.every(); };
	album.photos = [this] { return player.photos(); };
	album.photo = [this](int i, int w, int h) { return player.photoOf(i, w, h); };
	people.stickers = [this](aurora::Canvas& c, const buddies::Buddy& who) { album.drawCard(c, who); };
	grid.dressed = [this](const aurora::Stuck& s) { return album.dressed(s); };
	grid.setStuck(album.stuck());
	useZone();
	lookAgain();
	grid.setWallpaper(readRaw(wallpaperFile()), readRaw(lowerFile()));
	grid.load(order);
	reload();
}

Shell::~Shell() = default;

void Shell::lookAgain()
{
	aurora::tintValue() = sys.setting("colour", "");
	aurora::useLook(sys.setting("aurora_look", ""));
	grid.setLine(sys.setting("home_layout", "") == "row");
}

void Shell::reload()
{
	std::vector<aurora::Item> list = games(folders, sys);
	addConsoleGames(sys, list);
	aurora::Item files, set, mail, consoles, medals, media, plaza;
	files.key = "@files"; files.title = "Files"; files.folder = true;
	set.key = "@settings"; set.title = "Settings";
	// Mail, when this system has its helper (aurora-mail)
	if (access((sys.root + "/usr/bin/aurora-mail").c_str(), X_OK) == 0)
	{
		mail.key = "@mail"; mail.title = "Mail";
		list.push_back(std::move(mail));
	}
	// and Friends, when it has aurora-near
	if (Talk::here(sys))
	{
		aurora::Item it;
		it.key = "@friends"; it.title = "Friends";
		list.push_back(std::move(it));
	}
	{
		aurora::Item it;
		it.key = "@find"; it.title = "Find a game";
		list.push_back(std::move(it));
	}
	list.push_back(std::move(files));
	list.push_back(std::move(set));
	// Starfolks: its picture is your main buddy, or one of ours while there is none
	{
		aurora::Item it;
		it.key = "@buddies"; it.title = "Starfolks";
		const std::vector<buddies::Buddy> all = ownBuddies();
		if (Talk::here(sys)) chats.me(all);
		if (Gate::here(sys)) door.me(all);
		hills.me(all);
		grove.me(all);
		downhill.me(all);
		brave.me(all);
		live.news(all, sys.playDays(), lookForBadges((int)all.size()));
		buddies::Buddy ours;
		ours.hair = 0x46; ours.hairColor = 6; ours.mouth = 0x1b; ours.mouthColor = 2; ours.makeup = 1;
		it.icon = portraitOf(all.empty() ? ours : all[0], 256);	// (it stands big on the top screen too)
		list.push_back(std::move(it));
	}
	plaza.key = "@plaza"; plaza.title = "Plaza";
	list.push_back(std::move(plaza));
	media.key = "@media"; media.title = "Media player";
	list.push_back(std::move(media));
	consoles.key = "@consoles"; consoles.title = "Consoles";
	list.push_back(std::move(consoles));
	medals.key = "@badges"; medals.title = "Achievements";
	list.push_back(std::move(medals));
	{
		aurora::Item it;
		it.key = "@stickers"; it.title = "Stickers";
		list.push_back(std::move(it));
	}
	for (aurora::Item& w : Widgets::all()) list.push_back(std::move(w));
	grid.setItems(std::move(list));
	search.games(grid.every());
	grid.setTools(bar.buttons(apps()));
	if (grid.has("w:photo")) player.photos();
	wasPlayed.clear();
	showLast();
}

// the wide tile: the game played last and how long ago (the handheld's clock may have been set back since)
void Shell::showLast()
{
	long when = 0;
	const std::string game = sys.lastPlayed(when);
	const std::string ago = agoOf(when, (long)time(nullptr)), text = game.empty() ? "" : ago.empty() ? "Last played" : ago;
	if (game + text == wasPlayed) return;
	wasPlayed = game + text;
	grid.setLast(game, text);
}

std::vector<buddies::Buddy> Shell::ownBuddies()
{
	std::ifstream f(people.ownFile(), std::ios::binary);
	const std::vector<uint8_t> db(std::istreambuf_iterator<char>(f), {});
	std::vector<buddies::Buddy> all = buddies::dbOk(db) ? buddies::readDb(db) : std::vector<buddies::Buddy>();
	buddies::putHatsOn(all, sys.hats());
	return all;
}

// What was earned stays earned: aurora-badges.txt has it with its date, whatever happens to the games later
std::vector<Badge> Shell::lookForBadges(int people)
{
	const long today = dayOf((long)time(nullptr));
	const std::vector<PlayDay> days = sys.playDays();
	std::vector<Badge> all = badges(sys.allPlayed(), days, today, people);
	std::map<std::string, std::string> have = sys.earned();
	std::vector<std::string> fresh;
	for (Badge& b : all)
	{
		if (!have.count(b.id) && b.have >= b.need) { have[b.id] = dateOf(today); fresh.push_back(b.name); }
		if (have.count(b.id)) b.date = have[b.id];
	}
	const std::vector<std::string> stuck = album.earn(all, days, today);
	if (!fresh.empty())
	{
		sys.setEarned(have);
		say((fresh.size() == 1 ? "New achievement: " + fresh[0] : std::to_string(fresh.size()) + " new achievements") + (stuck.empty() ? "" : stuck.size() == 1 ? ", and a sticker" : ", and stickers"));
	}
	else if (!stuck.empty()) say(stuck.size() == 1 ? "New sticker: " + stuck[0] : std::to_string(stuck.size()) + " new stickers");
	countStreak();
	return all;
}

void Shell::countStreak()
{
	streakDay = dayOf((long)time(nullptr));
	streak = sys.setting("play_streak", "off") == "on" ? streakOf(sys.playDays(), streakDay) : 0;
}

std::vector<std::string> Shell::apps() const
{
	std::vector<std::string> out = { "@widgets", "@power" };
	for (const char* k : { "@consoles", "@buddies", "@friends", "@settings", "@plaza", "@files", "@mail", "@media", "@badges", "@find", "@stickers" }) if (grid.has(k)) out.push_back(k);
	return out;
}

void Shell::openBar(const std::string& app)
{
	int place = 0;
	bar.open(apps());
	for (int i = 0; i < Bar::PLACES; i++) if (!app.empty() && bar.places()[(size_t)i] == app) place = i;
	bar.open(apps(), place);
	barFrom = at == Home ? Home : Settings;
	at = TopBar;
}

void Shell::leaveBar()
{
	grid.setTools(bar.buttons(apps()));
	at = barFrom;
}

void Shell::openConsoles()
{
	std::vector<Consoles::Entry> all;
	int ds = 0, threeDs = 0;
	for (const aurora::Item& i : games(folders, sys)) (i.system == "DS" ? ds : threeDs)++;
	all.push_back({ "nds", "Nintendo DS", ds });
	all.push_back({ "3ds", "Nintendo 3DS", threeDs });
	for (const Console& c : sys.consoles()) all.push_back({ c.id, c.name, grid.count(c.name) });
	machines.open(std::move(all));
	at = Systems;
}

// a console's games are a folder of the home screen; DS and 3DS games are on it already
void Shell::openConsole()
{
	const Consoles::Entry* c = machines.chosen();
	if (!c) return;
	if (!c->games) { say("No games yet: put them in roms/" + c->id); return; }
	if (c->id == "nds" || c->id == "3ds")
	{
		grid.home();
		for (const aurora::Item& i : grid.items()) if (i.system == (c->id == "nds" ? "DS" : "3DS")) { grid.choose(i.key); break; }
		at = Home;
	}
	else if (grid.openFolder(c->name)) at = Home;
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
	prefs.values.music = aurora::choiceOf(aurora::MUSIC, music());
	prefs.values.look = aurora::choiceOf(aurora::LOOKS, sys.setting("aurora_look", ""));
	prefs.values.layout = aurora::choiceOf(aurora::LAYOUTS, sys.setting("home_layout", ""));
	prefs.values.wallpaper = !access(wallpaperFile().c_str(), R_OK);
	prefs.values.colour = 0;
	for (int i = 0; i < (int)std::size(aurora::TINTS); i++) if (sys.setting("colour", "") == aurora::TINTS[i].value) prefs.values.colour = i;
	prefs.values.streak = sys.setting("play_streak", "off") == "on";
	prefs.info.version = sys.version();
	prefs.info.install.clear();
	nextInfo = 0;
	at = Settings;
}

// (someone who had turned the sounds off gets no music either, until they ask for it)
std::string Shell::music() const { return sys.setting("music", sys.setting("sounds", "on") == "off" ? "off" : "auto"); }

void Shell::openPower()
{
	if (at != Power) before = at;
	at = Power;
	pick = ROWS - 1;
}

// (a folder item is the home screen's "open folder": here that is Files)
Do Shell::act(const aurora::Action& a)
{
	if (a.type == aurora::Action::Changed) { album.keep(grid.stuck()); grid.save(order); }
	if (a.type == aurora::Action::OpenFolder) { card.open(); at = Card; }
	if (a.type != aurora::Action::Launch) return Do::Nothing;
	if (a.key == "@widgets") { grid.pickWidgets(); player.photos(); return Do::Nothing; }
	if (a.key.rfind("w:", 0) == 0)
	{
		const std::string to = live.press(a.key, grid, player);
		if (!live.line().empty()) say(live.line());
		return to.empty() ? Do::Nothing : act({ aurora::Action::Launch, to });
	}
	if (a.key.rfind("@bar:", 0) == 0) { openBar(a.key.substr(5)); return Do::Nothing; }
	if (a.key == "@settings") { openSettings(); return Do::Nothing; }
	if (a.key == "@consoles") { openConsoles(); return Do::Nothing; }
	if (a.key == "@badges") { won.open(lookForBadges((int)ownBuddies().size())); at = Badges; return Do::Nothing; }
	if (a.key == "@stickers") { openStickers(); return Do::Nothing; }
	if (a.key == "@files") { card.open(); at = Card; return Do::Nothing; }
	if (a.key == "@power") { openPower(); return Do::Nothing; }
	if (a.key == "@mail") { post.open(); at = Post; return Do::Nothing; }
	if (a.key == "@friends") { chats.open(); at = Chats; return Do::Nothing; }
	if (a.key == "@buddies") { people.open(); at = People; return Do::Nothing; }
	if (a.key == "@plaza") { square.open(ownBuddies(), Talk::here(sys) ? chats.friends() : std::vector<Talk::Pal>()); toSquare(); return Do::Nothing; }
	if (a.key == "@find") { openFind(Finder::Recent); return Do::Nothing; }
	if (a.key == "@media") { player.open(ownBuddies()); at = Playing; return Do::Nothing; }
	chosen = a.key;
	return Do::Launch;
}

void Shell::openStickers()
{
	const std::vector<buddies::Buddy> own = ownBuddies();
	lookForBadges((int)own.size());
	notice.clear();	// (the page shows the new ones itself)
	player.photos();
	album.open(own);
	at = Sticking;
}

void Shell::stickerWish()
{
	if (const std::string id = album.gone(); !id.empty()) act(grid.peel(id));
	const Stickers::Wish w = album.wish();
	if (!w.any) return;
	at = Home;
	if (w.what.empty()) { if (!grid.aim()) say("Nothing is stuck on here yet"); }
	else if (!grid.stick(w.what, w.look)) say("The home screen is full of stickers: take one off first");
}

// the Plaza as it goes on, with the buttons there are now
// The games with the visitors: which one, and how it looks there
void Shell::toGames()
{
	hills.open(); grove.open(); downhill.open(); brave.open(); arcade.open();
	at = Games;
}

void Shell::play()
{
	if (arcade.chosen() == Arcade::Lamps) { hills.open(); at = Lighting; }
	else if (arcade.chosen() == Arcade::Treehouse) { grove.open(); at = Growing; }
	else if (arcade.chosen() == Arcade::Marbles) { downhill.open(); at = Rolling; }
	else { brave.open(); at = Fighting; }
}

void Shell::toSquare()
{
	const bool meets = Gate::here(sys);
	if (meets) { door.look(); door.seen(); }	// (its button says how many there are)
	square.setPieces(Gate::pieces(sys).count());
	square.setGate(meets ? door.waiting() : -1);
	at = Square;
}

void Shell::openGate()
{
	doorFrom = at;
	door.open(at == Square ? square.songAt() : -1);
	at = Meeting;
}

void Shell::leaveGate()
{
	if (doorFrom == Square) toSquare();
	else { at = doorFrom; nextInfo = 0; }
}

void Shell::openPicture(int picture, int fresh)
{
	picFrom = at;
	puzzle.open(Gate::pieces(sys), picture, fresh);
	at = Pieces;
}

// The visitors' picture as the wallpaper, its lower half on the lower screen. The lower one is written beside the old
// one and takes its place last: when the card is full, the wallpaper from before is still there, both halves of it.
bool Shell::keepPicture()
{
	const std::string next = lowerFile() + ".next";
	const aurora::Picture &up = puzzle.half(false), &low = puzzle.half(true);
	const bool kept = !up.empty() && !low.empty() && writeRaw(next, low) && writeRaw(wallpaperFile(), up) && !std::rename(next.c_str(), lowerFile().c_str());
	if (kept) grid.setWallpaper(up, low);
	else { std::remove(next.c_str()); say("The card is full or can't be written"); }
	return kept;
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
	case Change::Music: sys.setSetting("music", aurora::MUSIC[c.value].value); break;
	case Change::Streak:
		sys.setSetting("play_streak", c.value ? "on" : "off");
		lookForBadges((int)ownBuddies().size());
		break;
	case Change::Look:
		sys.setSetting("aurora_look", aurora::LOOKS[c.value].value);
		aurora::useLook(aurora::LOOKS[c.value].value);
		break;
	case Change::Layout: sys.setSetting("home_layout", aurora::LAYOUTS[c.value].value); lookAgain(); break;
	case Change::Colour: sys.setSetting("colour", aurora::TINTS[c.value].value); lookAgain(); break;
	case Change::NoWallpaper:	// (only our own copy of it)
		std::remove(wallpaperFile().c_str());
		std::remove(lowerFile().c_str());
		grid.setWallpaper(aurora::Picture());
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
		if (missing) say("Put Tailscale's programs on the card first");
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
		if (c.section == "bar") openBar();
		if (c.section == "photos") { player.openPhotos(ownBuddies()); at = Playing; }
		if (c.section == "meet") openGate();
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
	if (at == Chats && !chats.call().empty()) return Do::Nothing;
	if (at == Chats && chats.busy()) { chats.start(); return Do::Nothing; }
	if (at == Find && search.view() == Finder::Typing) { search.start(); return Do::Nothing; }
	if (at == Settings && prefs.installing()) return Do::Nothing;	// nothing interrupts an update
	openPower();
	return Do::Nothing;
}

void Shell::openFind(Finder::View v)
{
	search.games(grid.every());	// (a tile moved since the start may have moved them all)
	search.open(v);
	if (v == Finder::Recent && search.shown().empty()) search.open(Finder::Typing);	// (nothing played yet: that is of more use)
	at = Find;
}

Do Shell::select()
{
	notice.clear();
	if (at == Fighting) brave.pause();
	else if (at == Find) at = Home;
	else if (at == Home && !grid.sticking() && !grid.moving() && !grid.choosing() && !grid.picking()) openFind(Finder::Typing);
	return Do::Nothing;
}

// a game chosen on the page that finds them is played as from its tile, and the page is there again after it
Do Shell::found() { return search.picked() ? act({ aurora::Action::Launch, search.chosen() }) : Do::Nothing; }

Do Shell::key(Key k)
{
	notice.clear();
	switch (at)
	{
	case Home:
	{
		// B in a console's folder goes back to the page it was opened from
		const std::string was = grid.folder();
		live.still();
		if (k == Key::X) player.photos();	// (the card with the widgets shows one)
		const Do d = act(grid.key(k));
		const Consoles::Entry* c = machines.chosen();
		if (k == Key::B && !was.empty() && grid.folder().empty() && c && c->name == was) openConsoles();
		return d;
	}
	case Systems: if (!machines.key(k)) at = Home; else if (machines.picked()) openConsole(); break;
	case Settings: return change(prefs.key(k));
	case Network: if (!net.key(k)) { at = Settings; nextInfo = 0; } break;	// (the page it was opened from)
	case Devices: if (!blue.key(k)) { at = Settings; nextInfo = 0; } break;
	case Card: if (!card.key(k)) { reload(); at = Home; } break;
	case Post: if (!post.key(k)) at = Home; break;
	case Badges: if (!won.key(k)) at = Home; break;
	case Sticking: if (!album.key(k)) at = Home; stickerWish(); break;
	case People: if (!people.key(k)) { reload(); at = Home; } break;
	case Playing: if (!player.key(k)) at = Home; break;
	case Chats: if (!chats.key(k)) at = Home; break;
	case Square: if (!square.key(k)) at = Home; else if (square.wantsPicture()) openPicture(); else if (square.wantsGate()) openGate(); else if (square.wantsGame()) toGames(); break;
	case Lighting: if (!hills.key(k)) toGames(); break;
	case Growing: if (!grove.key(k)) toGames(); break;
	case Rolling: if (!downhill.key(k)) toGames(); break;
	case Fighting: if (!brave.key(k)) toGames(); break;
	case Games: if (!arcade.key(k)) toSquare(); else if (arcade.wants()) play(); break;
	case Pieces: if (!puzzle.key(k)) { if (picFrom == Square) toSquare(); else at = picFrom; } break;
	case Meeting: if (!door.key(k)) leaveGate(); break;
	case Find: if (!search.key(k)) at = Home; return found();
	case TopBar: if (!bar.key(k)) leaveBar(); break;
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
	if (at == Playing) player.touchDown(x, y);
	if (at == Sticking) album.touchDown(x, y);
	if (at == Growing) grove.touchDown(x, y);
	if (at == Fighting) brave.touchDown(x, y);
	if (at == Chats) chats.touchDown(x, y);
	if (at == Find) search.touchDown(x, y);
	if (at == Power && rowAt(x, y) >= 0 && rowAt(x, y) != pick) { pick = rowAt(x, y); finger = false; }
	return Do::Nothing;
}

Do Shell::touchMove(float x, float y, double now)
{
	if (!finger) return Do::Nothing;
	if (at == Home) return act(grid.touchMove(x, y, now));
	if (at == Settings) return change(prefs.touchMove(x, y));
	if (at == Playing) player.touchMove(x, y);
	if (at == Sticking) album.touchMove(x, y);
	if (at == Growing) grove.touchMove(x, y);
	if (at == Fighting) brave.touchMove(x, y);
	if (at == Chats) chats.touchMove(x, y);
	if (at == Find) search.touchMove(x, y);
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
	case Badges: if (!won.tap(x, y)) at = Home; break;
	case Sticking: if (!album.touchUp(x, y)) at = Home; stickerWish(); break;
	case People: people.tap(x, y); break;
	case Square: square.tap(x, y); if (square.wantsPicture()) openPicture(); else if (square.wantsGate()) openGate(); else if (square.wantsGame()) toGames(); break;
	case Lighting: if (!hills.tap(x, y)) toGames(); break;
	case Growing: if (!grove.touchUp(x, y)) toGames(); break;
	case Rolling: if (!downhill.tap(x, y)) toGames(); break;
	case Fighting: if (!brave.touchUp(x, y)) toGames(); break;
	case Games: if (!arcade.tap(x, y)) toSquare(); else if (arcade.wants()) play(); break;
	case Meeting: if (!door.tap(x, y)) leaveGate(); break;
	case Pieces: puzzle.tap(x, y); break;
	case Find: if (!search.touchUp(x, y)) at = Home; return found();
	case TopBar: bar.tap(x, y); break;
	case Playing: player.touchUp(x, y); break;
	case Chats: chats.touchUp(x, y); break;
	case Systems: if (!machines.tap(x, y)) at = Home; else if (machines.picked()) openConsole(); break;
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
	// (bananad notes that it dimmed the screens, until the next press)
	if (at == Home && (now >= nextDim || now < nextDim - 2)) { nextDim = now + 1; grid.rest(!access((sys.root + "/run/banana/dim").c_str(), F_OK)); }
	if (at == Home) { const bool was = grid.moving(); changed = grid.tick(now) || was != grid.moving(); }
	if (at == Home && live.tick(now, grid, player)) { changed = true; if (!live.line().empty()) { say(live.line()); live.quiet(); } }
	if (at == Network) changed = net.tick(now);
	if (at == Post && post.tick()) changed = true;
	if (at == People && people.tick(now)) changed = true;
	if (at == Square && square.tick(now)) changed = true;
	if (at == Pieces)
	{
		if (puzzle.wish() == Gallery::Wish::Wallpaper) puzzle.made(keepPicture());
		if (puzzle.tick(now)) changed = true;
	}
	if (Gate::here(sys) && door.tick(now, at == Meeting)) changed = true;
	if ((at == Lighting || (at == Games && arcade.chosen() == Arcade::Lamps)) && hills.tick(now)) changed = true;
	if ((at == Growing || (at == Games && arcade.chosen() == Arcade::Treehouse)) && grove.tick(now)) changed = true;
	if ((at == Rolling || (at == Games && arcade.chosen() == Arcade::Marbles)) && downhill.tick(now)) changed = true;
	if ((at == Fighting || (at == Games && arcade.chosen() == Arcade::Knights)) && brave.tick(now)) changed = true;
	if (grid.setNews("@plaza", door.news() && sys.visitorLight())) changed = true;
	if (grid.setNews("@stickers", album.news())) changed = true;
	if (at == Sticking && album.tick(now)) changed = true;
	// (a new piece of the picture is shown as it arrives, and the gate is there again after it)
	if (at == Meeting) if (const int came = door.brings(); came >= 0) { openPicture(door.picture(), came); changed = true; }
	if (at == Find && search.tick(now)) changed = true;
	if (const auto wall = player.newWallpaper())
	{
		const bool kept = writeRaw(wallpaperFile(), *wall);
		if (kept) { std::remove(lowerFile().c_str()); grid.setWallpaper(*wall); }
		player.say(kept ? "It is your wallpaper now" : "The card is full or can't be written");
		changed = true;
	}
	if (player.tick(now, at == Playing)) changed = true;	// (always: a song goes on behind the other pages)
	if (chats.tick(now, at == Chats)) changed = true;
	if (const std::string n = chats.news(); !n.empty() && at != Chats) { say(n); changed = true; }
	// a call comes up over whatever is there (not over an update), and what was there comes back after it
	if (chats.ringing() && at != Chats && !(at == Settings && prefs.installing())) { rungIn = room(); at = Chats; finger = false; changed = true; }
	if (chats.call().empty() && rungIn != Chats) { at = rungIn; rungIn = Chats; changed = true; }
	if (card.busy() && card.tick()) changed = true;
	if (blue.busy() && blue.tick()) changed = true;
	if (at == Settings && (prefs.page() == Prefs::Wireless || prefs.page() == Prefs::Updates) && now >= nextInfo)
	{
		nextInfo = now + (prefs.installing() ? .5 : 2);
		aurora::Info& in = prefs.info;
		if (prefs.page() == Prefs::Wireless)
		{
			in.wifiOn = sys.wifiOn();
			// (still on from before the menu started again)
			in.tv = !access((sys.root + "/run/banana/cast.pid").c_str(), F_OK);
			in.meet = !Gate::here(sys) ? -1 : door.on();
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
		else if (prefs.page() == Prefs::Updates)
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
	if (dayOf((long)time(nullptr)) != streakDay) countStreak();	// (left on overnight, or asleep for days)
	s.streak = streak;
	s.visitor = at != Meeting && door.news() && sys.visitorLight();
	const Page shown = at == Power ? before : at;
	if (shown != Home) grid.stale();
	if (shown == Home) { showLast(); live.paint(grid, player, s, top.w, bottom.w); grid.drawTop(top, s); grid.drawBottom(bottom); }
	if (shown == Systems) machines.draw(top, bottom, s);
	if (shown == Badges) won.draw(top, bottom, s);
	if (shown == Sticking) album.draw(top, bottom, s);
	if (shown == Settings) { prefs.drawTop(top, s); prefs.drawBottom(bottom); }
	if (shown == Network) net.draw(top, bottom, s);
	if (at != People) people.stale();
	if (shown == People) people.draw(top, bottom, s);
	if (at != Square) square.stale();
	if (shown == Square) square.draw(top, bottom, s);
	if (at != Pieces) puzzle.stale();
	if (shown == Pieces) puzzle.draw(top, bottom, s);
	if (at != Meeting) door.stale();
	if (shown == Meeting) door.draw(top, bottom, s);
	if (at != Lighting) hills.stale();
	if (shown == Lighting) hills.draw(top, bottom, s);
	if (at != Growing) grove.stale();
	if (shown == Growing) grove.draw(top, bottom, s);
	if (at != Rolling) downhill.stale();
	if (shown == Rolling) downhill.draw(top, bottom, s);
	if (at != Fighting) brave.stale();
	if (shown == Fighting) brave.draw(top, bottom, s);
	if (at != Games) arcade.stale();
	if (shown == Games) { if (arcade.chosen() == Arcade::Lamps) hills.drawTop(top, s); else if (arcade.chosen() == Arcade::Treehouse) grove.drawTop(top, s); else if (arcade.chosen() == Arcade::Marbles) downhill.drawTop(top, s); else brave.drawTop(top, s); arcade.draw(bottom); }
	if (shown == Find) search.draw(top, bottom, s);
	if (shown == TopBar) bar.draw(top, bottom, s);
	if (at != Playing) player.stale();
	if (shown == Playing) player.draw(top, bottom, s);
	if (shown == Post) post.draw(top, bottom, s);
	if (at != Chats) chats.stale();
	if (shown == Chats) chats.draw(top, bottom, s);
	if (shown == Card) card.draw(top, bottom, s);
	if (shown == Devices) blue.draw(top, bottom, s);
	if (at != Power) return;
	// the card is drawn over a page that leaves its lower screen as it is while nothing on it changes: it has to be
	// drawn again when the card goes, or the card stays there under it
	people.stale(); square.stale(); puzzle.stale(); door.stale(); hills.stale(); grove.stale(); downhill.stale(); brave.stale(); arcade.stale(); player.stale(); chats.stale();
	aurora::Pen p(bottom);
	art->background(bottom, art->bottomBg);
	for (int i = 0; i < ROWS; i++)
	{
		const float y = ROW_Y + i * ROW_STEP;
		p.box(ROW_X, y, ROW_W, ROW_H, 24, i == pick ? aurora::PICK : aurora::CARD, i == pick ? 4 : 2, i == pick ? aurora::ACCENT : aurora::EDGE);
		art->text(bottom, art->heavy, NAMES[i], aurora::W / 2, y + 18, 28, aurora::INK, 1);
	}
}

}
