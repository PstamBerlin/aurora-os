#include "ear.h"
#include <cctype>
#include <cstdint>
#include <cstring>
#include "../aurora/look.h"

namespace menu {

std::string tuneFor(const std::string& key)
{
	if (key.empty()) return "";
	if (key == "@files" || key == "@settings" || key == "@mail" || key == "@buddies" || key == "@consoles" || key == "@badges" || key == "@media") return key.substr(1);
	if (key[0] == '@' || !key.compare(0, 4, "dir:")) return "";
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

std::string songFor(const Shell& s, const std::string& music, const std::string& look, double quiet)
{
	if (music == "off" || quiet > 300 || s.media().sounding()) return "";
	if (s.singing()) return "buddies";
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
	else if (launch) h.click = "open";
	else if (s.page() != page) h.click = home || (page == Shell::Power && hand != Touch::Choose) || hand == Touch::Back ? "back" : "open";
	else if (home && g.folder() != folder) h.click = g.folder().empty() ? "back" : "open";
	else if (aurora::lookName() != look || (home && g.rows() != rows)) h.click = "spin";
	else if (home && (g.moving() != carry || g.choosing() != ask)) h.click = hand == Touch::Back ? "back" : "pop";
	else if (home && g.selected() != sel) h.click = "move" + std::to_string((g.selected() + 1) % 7);
	else if (s.page() == Shell::Power && s.choice() != choice) h.click = "move" + std::to_string(3 - s.choice() % 4);
	else if (hand == Touch::Back) h.click = home ? "bump" : "back";
	else if (hand == Touch::Choose) h.click = "pop";
	else if (hand == Touch::Key) h.click = home ? "bump" : "tick";
	else if (hand == Touch::Finger && !home) h.click = "tick";
	// a game's tune when it is chosen, not while tiles are moved about; leaving the home screen ends it
	const bool still = home && !g.moving() && !g.choosing() && !launch;
	if (still && key != tuned) { h.newTune = true; h.tune = tuneFor(key); tuned = key; }
	else if (!first && (launch || (page == Shell::Home && !home) || (g.moving() && !carry))) h.newTune = true;
	first = false;
	page = s.page(); folder = g.folder(); look = aurora::lookName();
	carry = g.moving(); ask = g.choosing(); sel = g.selected(); rows = g.rows(); choice = s.choice();
	return h;
}

}
