#include "ear.h"
#include <cctype>
#include <cstdint>
#include <cstring>
#include "../aurora/look.h"

namespace menu {

std::string tuneFor(const std::string& key)
{
	if (key.empty()) return "";
	if (key == "@stickers") return "badges";	// (earned the same way: they share a tune and a song)
	for (const char* own : { "files", "settings", "mail", "buddies", "consoles", "badges", "media", "friends", "plaza", "find", "power", "widgets" }) if (key.compare(0, 1, "@") == 0 && key.substr(1) == own) return own;
	if (key[0] == '@' || !key.compare(0, 2, "s:") || !key.compare(0, 4, "dir:")) return "";
	const size_t slash = key.rfind('/');
	std::string name = slash == std::string::npos ? key : key.substr(slash + 1);
	const size_t dot = name.rfind('.');
	const std::string ending = dot == std::string::npos ? "" : name.substr(dot + 1);
	name = name.substr(0, dot);
	std::string plain;
	for (unsigned char ch : name) if (isalnum(ch)) plain += (char)tolower(ch);
	for (const char* own : { "blocks", "blocks3d", "desk", "littleone", "littleone2", "moonbloop" }) if (plain == own) return own;
	// the console: the folder in roms/
	const size_t roms = key.rfind("/roms/");
	std::string id = roms == std::string::npos ? ending : key.substr(roms + 6);
	id = " " + id.substr(0, id.find('/')) + " ";
	const char* kind = "pluck";
	if (strstr(" gb gbc nes famicom fds mastersystem gamegear sg-1000 atari2600 atari5200 atari7800 lynx c64 amstradcpc zxspectrum msx pcengine coleco colecovision intellivision ngp ngpc wonderswan wonderswancolor pico-8 pico8 virtualboy ", id.c_str())) kind = "chip";
	else if (strstr(" gba snes sfc megadrive genesis segacd sega32x arcade fbneo mame neogeo amiga pokemini ", id.c_str())) kind = "mallet";
	else if (id == " nds " || id == " dsi " || id == " dsiware ") kind = "celesta";
	else if (id == " 3ds " || id == " n64 ") kind = "ocarina";
	uint32_t h = 2166136261u;	// (FNV: the same game has the same tune on every console)
	for (unsigned char ch : plain.empty() ? name : plain) h = (h ^ ch) * 16777619u;
	return std::string(kind) + "-" + std::to_string((h ^ h >> 16) % 8);
}

// every app of the system opens with a sound of its own: clicks/app-<name>.wav
static std::string opening(Shell::Page p)
{
	switch (p)
	{
	case Shell::Settings: return "app-settings";
	case Shell::TopBar: return "pop";
	case Shell::Network: return "app-network";
	case Shell::Card: return "app-files";
	case Shell::Power: return "app-power";
	case Shell::Devices: return "app-devices";
	case Shell::Post: return "app-mail";
	case Shell::People: return "app-buddies";
	case Shell::Systems: return "app-consoles";
	case Shell::Badges: return "app-badges";
	case Shell::Playing: return "app-media";
	case Shell::Chats: return "app-friends";
	case Shell::Square: return "app-plaza";
	case Shell::Find: return "app-find";
	case Shell::Pieces: case Shell::Meeting: case Shell::Sticking: case Shell::Lighting: case Shell::Games: case Shell::Growing: case Shell::Rolling: case Shell::Fighting: return "pop";
	default: return "open";
	}
}

// and it has a song of its own while it is open: music/<name>.wav. The small pages of the settings share theirs.
static std::string appSong(Shell::Page p)
{
	switch (p)
	{
	case Shell::Settings: case Shell::Network: case Shell::Devices: case Shell::TopBar: return "settings";
	case Shell::Card: return "files";
	case Shell::Post: return "mail";
	case Shell::People: return "buddies";
	case Shell::Systems: case Shell::Find: return "consoles";
	case Shell::Badges: case Shell::Sticking: return "badges";
	case Shell::Playing: return "media";
	case Shell::Chats: return "friends";
	case Shell::Square: case Shell::Pieces: case Shell::Meeting: case Shell::Games: return "plaza";
	case Shell::Lighting: return "moonrise";
	case Shell::Growing: return "bubbles";
	case Shell::Rolling: return "weekend";
	case Shell::Fighting: return "knights";
	default: return "";
	}
}

std::string songFor(const Shell& s, const std::string& music, const std::string& look, double quiet)
{
	if (music == "off" || quiet > 300 || s.media().sounding() || !s.talk().call().empty()) return "";
	if (s.singing()) return appSong(s.room());		// (an app's own song, whichever is chosen for the home screen)
	for (const auto& m : aurora::MUSIC) if (music == m.value && music != "auto") return music;
	return look == "-cozy" || look == "-night" ? "evening" : "home";
}

Ear::Heard Ear::listen(const Shell& s, Touch hand, bool launch)
{
	const aurora::Home& g = s.home();
	const aurora::Item* it = g.chosen();
	const std::string key = it ? it->key : "";
	Heard h;
	const bool home = s.page() == Shell::Home;
	if (first) tuned = key;		// (nothing sings by itself when the menu comes up)
	else if (launch) { h.tune = tuneFor(s.game()); h.whole = !h.tune.empty(); if (!h.whole) h.click = "open"; }
	else if (s.page() != page) h.click = home || (page == Shell::Power && hand != Touch::Choose) || hand == Touch::Back ? "back" : opening(s.page());
	else if (home && g.folder() != folder) h.click = g.folder().empty() ? "back" : "open";
	else if (aurora::lookStamp() != look || (home && g.rows() != rows)) h.click = "spin";
	else if (home && (g.moving() != carry || g.choosing() != ask)) h.click = hand == Touch::Back ? "back" : "pop";
	else if (home && g.sticking() != stick) h.click = hand == Touch::Back ? "back" : "pop";
	else if (home && g.picking() != pick) h.click = g.picking() ? "app-widgets" : "back";
	else if (home && g.button() != button) h.click = hand == Touch::None ? "" : "tick";	// (the round buttons under the one row)
	else if (home && g.selected() != sel) h.click = hand == Touch::None ? "" : "tick";	// (a pad held down runs through them without a sound)
	else if (s.page() == Shell::Power && s.choice() != choice) h.click = "tick";
	else if (s.finder().flips() != flips) h.click = s.finder().rolling() ? "tick" : "pop";	// (the dice: a tick for each game it shows)
	else if (hand == Touch::Back) h.click = home ? "bump" : "back";
	else if (hand == Touch::Choose) h.click = "pop";
	else if (hand == Touch::Key) h.click = home ? "bump" : "tick";
	else if (hand == Touch::Finger && !home) h.click = "tick";
	// (what happens at the gate has sounds of its own, also while nobody presses anything)
	if (!first && s.page() == Shell::Meeting && s.gate().cues() != cues) h.click = s.gate().cue();
	cues = s.gate().cues();
	if (!first && s.page() == Shell::Lighting && s.lampLighters().cues() != lampCues) h.click = s.lampLighters().cue();
	lampCues = s.lampLighters().cues();
	if (!first && s.page() == Shell::Growing && s.bigTreehouse().cues() != treeCues) h.click = s.bigTreehouse().cue();
	treeCues = s.bigTreehouse().cues();
	if (!first && s.page() == Shell::Rolling && s.marbleRace().cues() != raceCues) h.click = s.marbleRace().cue();
	raceCues = s.marbleRace().cues();
	if (s.page() == Shell::Fighting && page == Shell::Fighting && s.woodenKnights().busy()) h.click = "";	// (there the buttons are swords)
	if (!first && s.page() == Shell::Fighting && s.woodenKnights().cues() != knightCues) h.click = s.woodenKnights().cue();
	knightCues = s.woodenKnights().cues();
	h.soft = h.click == "tick" || h.click == "bump";
	// a game's tune when it is chosen, not while tiles are moved about; leaving the home screen ends it
	const bool still = home && !g.moving() && !g.choosing() && !launch;
	if (still && key != tuned) { h.newTune = true; h.tune = tuneFor(key); tuned = key; }
	else if (!first && (launch || (page == Shell::Home && !home) || (g.moving() && !carry))) h.newTune = true;
	first = false;
	page = s.page(); folder = g.folder(); look = aurora::lookStamp(); button = g.button();
	carry = g.moving(); stick = g.sticking(); ask = g.choosing(); pick = g.picking(); sel = g.selected(); rows = g.rows(); choice = s.choice(); flips = s.finder().flips();
	return h;
}

}
