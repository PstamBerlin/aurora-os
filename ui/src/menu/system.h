// What Starlight's menu asks of the system under it: the settings files, the small tools (volume, wifi, update), the
// backlights and how a game is started. Every path goes under `root` ("" on the handheld; a made-up tree in tests).
#pragma once
#include <map>
#include <string>
#include <vector>
#include "../aurora/prefs.h"

namespace menu {

// a program run beside the menu, what it prints collected; argv as it is, no shell
class Job
{
public:
	~Job() { finish(); }
	// input: what the program reads (a password, a mail to send: never on its command line, which ps shows)
	bool start(const std::vector<std::string>& argv, const std::string& input = std::string());
	bool running() const { return pid > 0; }
	bool poll();			// true once, when it has ended
	bool ok() const { return status == 0; }
	const std::string& output() const { return out; }
	void finish();			// wait for it

private:
	int pid = -1, pipe = -1, status = 0;
	std::string out;
	void drain();
};

struct Network
{
	std::string ssid;
	int dbm = -100;
	bool secured = false, saeOnly = false, unsupported = false, saved = false;
};

struct PlayDay		// a day something was played on
{
	long number = 0;	// days since 1970
	long seconds = 0;
};
// a day's number, and its date as the card's files have it ("2026-12-28"); dayOf: today's where the clock is set to
long dayOf(long when);
std::string dateOf(long day);

struct Device		// one Bluetooth knows
{
	std::string mac, kind, name;
	bool paired = false, connected = false;
};

struct Launch { std::string command, system, perf, problem; };	// problem: why it can't be started
struct Console { std::string id, name; std::vector<std::string> ext; };	// a system besides DS and 3DS

std::string getConf(const std::string& file, const std::string& key, const std::string& otherwise);
bool setConf(const std::string& file, const std::string& key, const std::string& value);	// the other lines stay
std::string firstLine(const std::string& file);
std::string shellWord(const std::string& s);	// as one word of a shell command
std::vector<Network> parseScan(const std::string& scan);	// wpa_cli scan_results: one per name, strongest first
bool passwordOk(const std::string& p);
std::vector<Device> parseDevices(const std::string& list);	// `bluetooth devices`: connected first, then paired

class System
{
public:
	explicit System(const std::string& root = "") : root(root) {}
	const std::string root;
	std::string data() const { return root + "/data"; }
	std::string card() const { return root + "/data/banana"; }
	std::string tool(const char* name) const { return root + "/usr/libexec/banana/" + name; }

	int brightness() const;			// percent
	void setBrightness(int percent) const;
	bool dark() const;			// the lid is shut on what goes on: the upper screen's light is off
	int volume() const;			// percent; -1: no sound card to ask
	void setVolume(int percent) const;
	bool visitorLight() const;			// the green light (and the star on the Plaza) for a visitor at the gate
	void setVisitorLight(bool on) const;
	int sleepMinutes() const;
	void setSleepMinutes(int m) const;
	bool lidSleeps() const;
	void setLidSleeps(bool on) const;
	std::string setting(const std::string& key, const std::string& otherwise) const;	// one of settings.conf's
	void setSetting(const std::string& key, const std::string& value) const;
	bool fastGames() const;
	void setFastGames(bool on) const;
	bool wifiOn() const;
	void setWifiOn(bool on) const;		// written down only: run `wifi up|down` beside it
	bool bluetoothOn() const;
	void setBluetoothOn(bool on) const;	// written down only: run `bluetooth up|down` beside it
	std::vector<std::string> savedNetworks() const;
	bool remember(const Network& n, const std::string& password) const;	// first in wifi.conf
	bool prefer(const std::string& ssid) const;	// a saved one moved first, its password as it is
	std::string version() const;
	std::vector<aurora::Info::Package> packages() const;

	Launch launch(const std::string& game) const;
	std::vector<Console> consoles() const;	// those this image can start, from systems.conf
	long played(const std::string& game) const;	// seconds
	std::map<std::string, long> allPlayed() const;	// every game's seconds
	void addPlayed(const std::string& game, long seconds, long when = 0) const;	// when it ended, 0: now
	std::vector<PlayDay> playDays() const;		// the oldest first
	std::map<std::string, std::string> earned() const;	// the achievements there are: id, and the date
	std::map<std::string, std::string> rares() const;	// the rare dance moves (buddies/rare.h)
	std::map<std::string, std::string> hats() const;	// who wears what (buddies/hats.h)
	void setHats(const std::map<std::string, std::string>& all) const;
	void setRares(const std::map<std::string, std::string>& all) const;
	void setEarned(const std::map<std::string, std::string>& all) const;
	std::map<std::string, long> playedWhen() const;	// the games played since this is written down, and when last
	std::vector<std::string> favourites() const;	// your favourites' files, in the order you starred them
	void setFavourite(const std::string& game, bool on) const;
	std::string lastPlayed(long& when) const;	// the game started last ("" for none yet), and when: seconds since 1970

private:
	void bananad(const std::string& key, const std::string& value) const;
};

}
