#include "buddies.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <sys/stat.h>
#include <unistd.h>
#include "../aurora/draw.h"
#include "../buddies/dances.h"
#include "../buddies/face.h"
#include "../buddies/res.h"

namespace menu {

using aurora::Key;
using aurora::Pen;
using namespace buddies;

namespace {

enum Tab { Face, Hair, Eyes, Brows, Nose, Mouth, Beard, Glasses, Hat, Mole, Body, About, TABS };
const char* const TAB_NAME[TABS] = { "Face", "Hair", "Eyes", "Eyebrows", "Nose", "Mouth", "Beard", "Glasses", "Hat", "Beauty mark", "Body", "About" };

// the list
const int COLS = 5, SHOWN = 3;
const float CELL_X = 14, CELL_Y = 10, CELL_W = 118, CELL_H = 130, STEP_X = 123.5f, STEP_Y = 136;
const char* const ACTIONS[] = { "Edit", "Main", "Copy", "Delete" };
const float ACT_Y = 424, ACT_H = 46;
// the editor
const float TAB_X = 8, TAB_Y = 8, TAB_STEP = 52, TAB_W = 48, TAB_H = 48;
const float GRID_X = 14, GRID_Y = 66, GRID_W = 94, GRID_H = 98, GRID_SX = 99, GRID_SY = 103, TURN_Y = 377, TURN_H = 44;
const float SIDE_X = 420, SIDE_W = 206, INK_SIZE = 46, INK_STEP = 53, ADJ_Y = 176, ADJ_H = 44, ADJ_STEP = 49.5f;
const float BAR_Y = 430, BAR_H = 42, BAR_STEP = 206;
const float LINE_Y = 66, LINE_STEP = 51, LINE_H = 46;
const char* const LINES[] = { "Name", "Made by", "", "Birthday: month", "Birthday: day", "Favourite", "Others may copy" };
const int NLINES = 7;
const char* const MONTHS[] = { "-", "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };

struct Adjust { const char* name; int Buddy::*what; int by; };
const std::vector<Adjust>& adjusts(int tab)
{
	static const std::vector<Adjust> all[TABS] = {
		{},
		{ { "Flip", &Buddy::flip, 0 } },
		{ { "Up", &Buddy::eyeY, -1 }, { "Down", &Buddy::eyeY, 1 }, { "Closer", &Buddy::eyeApart, -1 }, { "Apart", &Buddy::eyeApart, 1 }, { "Smaller", &Buddy::eyeSize, -1 },
			{ "Bigger", &Buddy::eyeSize, 1 }, { "Flatter", &Buddy::eyeTall, -1 }, { "Taller", &Buddy::eyeTall, 1 }, { "Turn in", &Buddy::eyeTurn, -1 }, { "Turn out", &Buddy::eyeTurn, 1 } },
		{ { "Up", &Buddy::browY, -1 }, { "Down", &Buddy::browY, 1 }, { "Closer", &Buddy::browApart, -1 }, { "Apart", &Buddy::browApart, 1 }, { "Smaller", &Buddy::browSize, -1 },
			{ "Bigger", &Buddy::browSize, 1 }, { "Flatter", &Buddy::browTall, -1 }, { "Taller", &Buddy::browTall, 1 }, { "Turn in", &Buddy::browTurn, -1 }, { "Turn out", &Buddy::browTurn, 1 } },
		{ { "Up", &Buddy::noseY, -1 }, { "Down", &Buddy::noseY, 1 }, { "Smaller", &Buddy::noseSize, -1 }, { "Bigger", &Buddy::noseSize, 1 } },
		{ { "Up", &Buddy::mouthY, -1 }, { "Down", &Buddy::mouthY, 1 }, { "Smaller", &Buddy::mouthSize, -1 }, { "Bigger", &Buddy::mouthSize, 1 }, { "Flatter", &Buddy::mouthTall, -1 }, { "Taller", &Buddy::mouthTall, 1 } },
		{ { "Up", &Buddy::mustacheY, -1 }, { "Down", &Buddy::mustacheY, 1 }, { "Smaller", &Buddy::mustacheSize, -1 }, { "Bigger", &Buddy::mustacheSize, 1 } },
		{ { "Up", &Buddy::glassY, -1 }, { "Down", &Buddy::glassY, 1 }, { "Smaller", &Buddy::glassSize, -1 }, { "Bigger", &Buddy::glassSize, 1 } },
		{},
		{ { "Up", &Buddy::moleY, -1 }, { "Down", &Buddy::moleY, 1 }, { "Left", &Buddy::moleX, -1 }, { "Right", &Buddy::moleX, 1 }, { "Smaller", &Buddy::moleSize, -1 }, { "Bigger", &Buddy::moleSize, 1 } },
		{ { "Smaller", &Buddy::height, -8 }, { "Taller", &Buddy::height, 8 }, { "Slimmer", &Buddy::width, -8 }, { "Wider", &Buddy::width, 8 } },
		{} };
	return all[tab];
}

struct Inks { const uint32_t* colors; int count; int Buddy::*what; };
Inks inks(int tab)
{
	switch (tab)
	{
	case Face: return { SKIN, SKINS, &Buddy::skin };
	case Hair: return { HAIR_COLOR, HAIR_COLORS, &Buddy::hairColor };
	case Eyes: return { EYE_COLOR, EYE_COLORS, &Buddy::eyeColor };
	case Brows: return { HAIR_COLOR, HAIR_COLORS, &Buddy::browColor };
	case Mouth: return { LIP, MOUTH_COLORS, &Buddy::mouthColor };
	case Beard: return { HAIR_COLOR, HAIR_COLORS, &Buddy::beardColor };
	case Glasses: return { GLASS_COLOR, GLASS_COLORS, &Buddy::glassColor };
	case Hat: return { SHIRT, SHIRTS, &Buddy::hatColor };
	default: return { nullptr, 0, nullptr };
	}
}

int pages(int tab) { static const int n[TABS] = { 3, 11, 5, 2, 2, 3, 2, 1, 3, 1, 2, 1 }; return n[tab]; }
int Buddy::*slot(int tab, int page)
{
	switch (tab)
	{
	case Face: return page == 0 ? &Buddy::face : page == 1 ? &Buddy::wrinkles : &Buddy::makeup;
	case Hair: return &Buddy::hair;
	case Eyes: return &Buddy::eye;
	case Brows: return &Buddy::brow;
	case Nose: return &Buddy::nose;
	case Mouth: return &Buddy::mouth;
	case Beard: return page ? &Buddy::beard : &Buddy::mustache;
	case Glasses: return &Buddy::glasses;
	case Hat: return &Buddy::hat;
	case Mole: return &Buddy::mole;
	default: return page ? &Buddy::outfit : &Buddy::shirt;
	}
}
// the part offered in a cell, -1 none
int offered(int tab, int page, int cell)
{
	const int i = page * 12 + cell;
	auto from = [&](int kinds) { return i < kinds ? order(kinds)[i] : -1; };
	switch (tab)
	{
	case Face: return page == 0 ? from(FACES) : cell;
	case Hair: return from(HAIRS);
	case Eyes: return from(EYES);
	case Brows: return from(BROWS);
	case Nose: return from(NOSES);
	case Mouth: return from(MOUTHS);
	case Beard: return cell < 6 ? cell : -1;
	case Glasses: return cell < GLASSES ? cell : -1;
	case Mole: return cell < 2 ? cell : -1;
	case Hat: return i < HATS ? i : -1;
	case Body: return !page || cell < OUTFITS ? cell : -1;
	default: return -1;
	}
}

const std::vector<std::vector<std::string>>& letters(bool shift)
{
	static const std::vector<std::vector<std::string>> small = { { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" }, { "q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "\u00fc" },
		{ "a", "s", "d", "f", "g", "h", "j", "k", "l", "\u00f6", "\u00e4" }, { "y", "x", "c", "v", "b", "n", "m", "\u00df", "-", ".", "!" }, { "Shift", "Space", "Delete", "Done" } };
	static const std::vector<std::vector<std::string>> big = { { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" }, { "Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "\u00dc" },
		{ "A", "S", "D", "F", "G", "H", "J", "K", "L", "\u00d6", "\u00c4" }, { "Y", "X", "C", "V", "B", "N", "M", "\u00df", "'", ",", "?" }, { "Shift", "Space", "Delete", "Done" } };
	return shift ? big : small;
}
void keyBox(int r, int c, float& x, float& y, float& w, float& h)
{
	const int n = (int)letters(false)[r].size();
	w = (aurora::W - 24) / n - 5; h = 62;
	x = 12 + c * (aurora::W - 24) / n + 2.5f; y = 116 + r * 70.f;
}

bool there(const std::string& p) { return access(p.c_str(), F_OK) == 0; }
void folders(const std::string& path)	// every folder of it that isn't there yet
{
	for (size_t i = 1; (i = path.find('/', i)) != std::string::npos; i++) mkdir(path.substr(0, i).c_str(), 0755);
	mkdir(path.c_str(), 0755);
}
std::vector<uint8_t> bytes(const std::string& path)
{
	std::ifstream f(path, std::ios::binary);
	return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}
// beside it first, then in its place: a console that goes off half way leaves the old file whole
bool putBytes(const std::string& path, const void* data, size_t n)
{
	const std::string part = path + ".new";
	FILE* f = fopen(part.c_str(), "wb");
	if (!f) return false;
	const bool wrote = fwrite(data, 1, n, f) == n && !fflush(f) && !fsync(fileno(f));
	if (fclose(f) || !wrote || rename(part.c_str(), path.c_str())) { unlink(part.c_str()); return false; }
	return true;
}

}

Buddies::Buddies(System& sys, const std::string& assets) : sys(sys), art(new aurora::Art(assets)), dice((uint32_t)time(nullptr) ^ (uint32_t)getpid() << 16) {}
Buddies::~Buddies() { if (faces.joinable()) faces.join(); }

// 3DS games' own memory is in the 3DS core's save folder: run-3ds looks in the same places, in the same order (the first
// two are from before Starlight had its own player)
std::string Buddies::gamesFile() const
{
	std::string save;
	for (const char* d : { "/3ds-dev/save", "/peel/save" }) if (save.empty() && there(sys.data() + d)) save = sys.data() + d;
	if (save.empty())
	{
		if (!there(sys.data() + "/aurora-play") && !there("/usr/share/aurora-3ds")) return "";
		save = sys.data() + "/aurora-play/save";
	}
	return save + "/Azahar/nand/data/00000000000000000000000000000000/extdata/00048000/F000000B/user/CFL_DB.dat";
}

void Buddies::load()
{
	const std::string games = gamesFile();
	db = games.empty() ? std::vector<uint8_t>() : bytes(games);
	const bool fromGames = dbOk(db);
	// a file of the games' that can't be read is kept beside the new one, not lost
	if (!fromGames && !db.empty() && !there(games + ".unreadable")) putBytes(games + ".unreadable", db.data(), db.size());
	if (!fromGames) db = bytes(ownFile());
	if (!dbOk(db)) db = emptyDb();
	list = readDb(db);
	putHatsOn(list, sys.hats());
	if (!fromGames && !games.empty() && !list.empty()) save();	// (3DS games came after the buddies)
}

// The parts games draw a face from (res.h), where the 3DS core looks for the system's face file before it takes its own
// blank one. A file that isn't ours came from the owner's 3DS and is better than ours: left alone, wherever it is.
// Making it takes the console some seconds, so it happens beside the app, once.
void Buddies::giveFaces()
{
	const std::string games = gamesFile();
	if (games.empty() || faces.joinable()) return;
	const std::string title = games.substr(0, games.find("/nand/data/")) + "/nand/00000000000000000000000000000000/title/0004009b/";
	const std::string dir = title + "00010202/content", file = dir + "/00000000.app";
	if (there(title + "20010202/content") || there(dir + "/00000000.tmd")) return;	// (the first: a New 3DS's own)
	if (there(file))
	{
		std::vector<uint8_t> start(0x200);
		if (FILE* f = fopen(file.c_str(), "rb")) { start.resize(fread(start.data(), 1, start.size(), f)); fclose(f); }
		const int made = packageRevision(start);
		if (!made || made == REVISION) return;
	}
	faces = std::thread([dir, file] { const std::vector<uint8_t> made = facePackage(); folders(dir); putBytes(file, made.data(), made.size()); });
}

bool Buddies::save()
{
	writeDb(db, list);
	folders(sys.card() + "/buddies");
	bool ok = putBytes(ownFile(), db.data(), db.size());
	sys.setHats(hatsOf(list));
	const std::string games = gamesFile();
	if (!ok) message = "The card didn't take it: is it full?";
	else if (games.empty()) message = "Saved. Games see them after the first 3DS game";
	else
	{
		const std::string dir = games.substr(0, games.rfind('/')), base = dir.substr(0, dir.rfind('/'));
		if (!there(dir))
		{
			// The folder as the 3DS core makes it (ptm.cpp): it only does so, and only then puts the play coins in, while
			// there is none
			folders(dir);
			folders(base + "/boss");
			const uint8_t none[16] = {}, coins[20] = { 0, 0x4f, 0, 0, 42, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xde, 7, 12, 29 };
			putBytes(base + "/metadata", none, sizeof none);
			putBytes(dir + "/gamecoin.dat", coins, sizeof coins);
		}
		// how it was before Starfolks first wrote it
		if (there(games) && !there(games + ".before-buddies")) { const std::vector<uint8_t> was = bytes(games); putBytes(games + ".before-buddies", was.data(), was.size()); }
		ok = putBytes(games, db.data(), db.size());
		message = ok ? "Saved" : "Saved here, but the games' folder didn't take it";
	}
	return ok;
}

// Who made it and when. The maker's number is made up once for this card, so games know they are all from here.
void Buddies::sign(Buddy& b)
{
	const std::string file = sys.card() + "/buddies/maker";
	std::vector<uint8_t> who = bytes(file);
	if (who.size() != 14)
	{
		who.assign(14, 0);
		if (FILE* f = fopen("/dev/urandom", "rb")) { if (fread(who.data(), 1, 14, f) != 14) who[0] = 1; fclose(f); }
		who[8] = (uint8_t)((who[8] & 0xfc) | 2);	// (a hardware address of nobody's: the "made up" bit)
		folders(sys.card() + "/buddies");
		putBytes(file, who.data(), who.size());
	}
	std::memcpy(b.system, who.data(), 8);
	std::memcpy(b.mac, who.data() + 8, 6);
	const long long since = std::max(0LL, (long long)time(nullptr) - 1262304000LL);	// 2010, in steps of two seconds
	b.id = 0x90000000u | (uint32_t)(since / 2 & 0xfffffff);
	while (std::any_of(list.begin(), list.end(), [&](const Buddy& o) { return o.id == b.id; })) b.id = 0x90000000u | ((b.id + 1) & 0xfffffff);
}

void Buddies::open()
{
	message.clear();
	rares = sys.rares();
	load();
	giveFaces();
	at = List;
	sel = list.empty() ? 0 : 1;
	top = 0;
	sure = fresh = false;
}

void Buddies::make(int place)
{
	message.clear();
	index = place;
	if (place < 0)
	{
		if ((int)list.size() >= MOST) { message = "That's 100, the most there can be"; return; }
		now = Buddy();
		now.name.clear();
		if (!list.empty()) now.author = list[0].author;
		now.girl = dice(2);
		randomFace(now, dice);
		now.outfit = dice(OUTFITS);
		now.name.clear();
		sign(now);
	}
	else now = list[place];
	before = now;
	undo.clear();
	at = Edit;
	showTab(Face);
}

void Buddies::done()
{
	if (now.name.empty())
	{
		// a buddy needs a name: asked for once, at the end
		at = Typing; field = 0; typed.clear(); row = 1; col = 0; shift = ending = true;
		message = "What's your Starfolk's name?";
		return;
	}
	limit(now);
	if (index < 0) { list.push_back(now); index = (int)list.size() - 1; }
	else list[index] = now;
	sel = index + 1;
	top = std::max(0, std::min(sel / COLS, std::max(top, sel / COLS - SHOWN + 1)));
	at = List;
	save();
	popped = clock;
}

void Buddies::keep()
{
	undo.push_back(now);
	if (undo.size() > 60) undo.erase(undo.begin());
	popped = clock;
}

void Buddies::toPart()
{
	cell = 0;
	for (int i = 0; i < 12; i++) if (offered(tab, page, i) == now.*slot(tab, page)) { cell = i; return; }
}

void Buddies::showTab(int t)
{
	tab = (t + TABS) % TABS;
	page = 0; side = -1; cell = 0;
	if (tab == About) return;
	// the page with the part it has
	if (tab != Face && tab != Beard && tab != Body)
		for (int p = 0; p < pages(tab); p++) for (int i = 0; i < 12; i++) if (offered(tab, p, i) >= 0 && offered(tab, p, i) == now.*slot(tab, p)) { page = p; cell = i; return; }
	toPart();
}

void Buddies::take(int c)
{
	const int part = offered(tab, page, c);
	if (part < 0) return;
	cell = c;
	int& v = now.*slot(tab, page);
	if (v == part) return;
	keep();
	v = part;
	if (tab == Hat && part == FOIL_CAP) now.hatColor = BLACK;	// (as Foil wears it; any other colour after that)
}

void Buddies::press(int b)
{
	const Inks k = inks(tab);
	if (b < 0) return;
	if (b < k.count) { if (now.*k.what != b) { keep(); now.*k.what = b; if (tab == Hair) { if (now.browColor == undo.back().hairColor) now.browColor = b; if (now.beardColor == undo.back().hairColor) now.beardColor = b; } } return; }
	const std::vector<Adjust>& a = adjusts(tab);
	if (b - k.count >= (int)a.size()) return;
	const Adjust& j = a[b - k.count];
	Buddy next = now;
	if (j.by) next.*j.what += j.by; else next.*j.what ^= 1;
	const std::string name = next.name;
	limit(next);
	next.name = name;	// (a new one has none yet)
	if (next.*j.what == now.*j.what) { message = "That's as far as it goes"; return; }
	keep();
	now = next;
}

void Buddies::bar(int b)
{
	if (b == 0) { keep(); const std::string name = now.name; randomFace(now, dice); now.name = name; if (tab == About) return; showTab(tab); }
	else if (b == 1)
	{
		if (undo.empty()) { message = "Nothing to take back"; return; }
		now = undo.back(); undo.pop_back(); popped = clock;
		const int s = side; showTab(tab); side = s;
	}
	else done();
}

void Buddies::change(int what, int by)
{
	auto loop = [&](int v, int n) { return (v + by + n) % n; };
	if (what < 2)
	{
		at = Typing; field = what; typed = what ? now.author : now.name; row = 1; col = 0; shift = typed.empty(); ending = false;
		return;
	}
	keep();
	static const int days[] = { 1, 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	if (what == 2) now.girl ^= 1;
	if (what == 3) { now.month = loop(now.month, 13); now.day = now.month ? std::max(1, std::min(now.day, days[now.month])) : 0; }
	if (what == 4) { if (now.month) now.day = (now.day - 1 + by + days[now.month]) % days[now.month] + 1; else message = "Choose the month first"; }
	if (what == 5) now.favourite = !now.favourite;
	if (what == 6) now.copy = !now.copy;
}

void Buddies::type(int r, int c)
{
	row = r; col = c;
	const std::string k = letters(shift)[r][c];
	int n = 0;
	for (unsigned char ch : typed) if ((ch & 0xc0) != 0x80) n++;
	if (k == "Shift") { shift = !shift; return; }
	if (k == "Delete") { typed = shorten(typed, std::max(0, n - 1)); shift = typed.empty(); return; }
	if (k == "Done") { start(); return; }
	if (n >= 10) { message = "Ten letters is the most"; return; }
	message.clear();
	typed += k == "Space" ? " " : k;
	shift = k == "Space";
}

void Buddies::start()
{
	fresh = false;
	if (at == Leaving) { at = Edit; return; }
	if (at == Edit) { done(); return; }
	if (at != Typing) return;
	while (!typed.empty() && typed.back() == ' ') typed.pop_back();
	while (!typed.empty() && typed.front() == ' ') typed.erase(0, 1);
	if (typed.empty() && field == 0) { message = "It needs a name"; return; }
	message.clear();
	if ((field ? now.author : now.name) != typed) { keep(); (field ? now.author : now.name) = typed; }
	at = Edit;
	if (ending) done();
}

void Buddies::act(const std::string& what)
{
	const int i = sel - 1;
	if (what != "Delete") sure = false;
	if (what == "New" || i < 0) { make(-1); return; }
	if (i >= (int)list.size()) return;
	if (what == "Edit") make(i);
	if (what == "Main")
	{
		if (!i) { message = list[0].name + " is your main Starfolk"; return; }
		Buddy b = list[i];
		b.favourite = true;
		list.erase(list.begin() + i);
		list.insert(list.begin(), b);
		sel = 1; top = 0;
		if (save()) message = b.name + " is your main Starfolk now";
	}
	if (what == "Copy")
	{
		if ((int)list.size() >= MOST) { message = "That's 100, the most there can be"; return; }
		Buddy b = list[i];
		sign(b);
		list.insert(list.begin() + i + 1, b);
		sel++;
		save();
	}
	if (what == "Delete")
	{
		if (!sure) { sure = true; message = "Delete " + list[i].name + "? Once more to do it"; return; }
		sure = false;
		const std::string name = list[i].name;
		list.erase(list.begin() + i);
		sel = std::min(sel, (int)list.size());
		if (save()) message = name + " is gone";
	}
	top = std::max(sel / COLS - SHOWN + 1, std::min(top, sel / COLS));
}

bool Buddies::key(Key k)
{
	fresh = false;
	const std::string was = message;
	message.clear();
	if (at == Leaving)
	{
		if (k == Key::A) { at = Edit; done(); }
		else if (k == Key::X) { at = List; }
		else if (k == Key::B) at = Edit;
		return true;
	}
	if (at == Typing)
	{
		const auto& keys = letters(shift);
		message = was;
		if (k == Key::Up && row > 0) { const float at01 = (col + .5f) / keys[row].size(); row--; col = (int)(at01 * keys[row].size()); }
		if (k == Key::Down && row + 1 < (int)keys.size()) { const float at01 = (col + .5f) / keys[row].size(); row++; col = (int)(at01 * keys[row].size()); }
		if (k == Key::Left) col = (col + (int)keys[row].size() - 1) % (int)keys[row].size();
		if (k == Key::Right) col = (col + 1) % (int)keys[row].size();
		if (k == Key::A) type(row, col);
		if (k == Key::Y || (k == Key::B && !typed.empty())) { const int r = row, c = col; type(4, 2); row = r; col = c; }
		else if (k == Key::B) { at = Edit; message.clear(); }
		if (k == Key::X || k == Key::L || k == Key::R) shift = !shift;
		return true;
	}
	if (at == List)
	{
		const int n = (int)list.size();
		if (k == Key::B) return false;
		if (k != Key::L) sure = false;
		if (k == Key::Left && sel > 0) sel--;
		if (k == Key::Right && sel < n) sel++;
		if (k == Key::Up && sel >= COLS) sel -= COLS;
		if (k == Key::Down) sel = std::min(n, sel + COLS);
		if (k == Key::A) act(sel ? "Edit" : "New");
		if (k == Key::X) make(-1);
		if (k == Key::Y && sel) act("Main");
		if (k == Key::R && sel) act("Copy");
		if (k == Key::L && sel) act("Delete");
		top = std::max(sel / COLS - SHOWN + 1, std::min(top, sel / COLS));
		return true;
	}
	// the editor
	if (k == Key::B) { if (now == before && index >= 0) at = List; else at = Leaving; return true; }
	if (k == Key::L || k == Key::R) { showTab(tab + (k == Key::R ? 1 : -1)); return true; }
	if (k == Key::X) { bar(0); return true; }
	if (k == Key::Y) { bar(1); return true; }
	if (tab == About)
	{
		if (k == Key::Up) cell = (cell + NLINES - 1) % NLINES;
		if (k == Key::Down) cell = (cell + 1) % NLINES;
		if (k == Key::A || ((k == Key::Left || k == Key::Right) && cell > 1)) change(cell, k == Key::Left ? -1 : 1);
		return true;
	}
	const int colors = inks(tab).count, buttons = colors + (int)adjusts(tab).size();
	if (side >= 0)
	{
		// colours four in a line, the buttons under them two in a line
		const bool ink = side < colors;
		const int i = ink ? side : side - colors, across = ink ? 4 : 2, c = i % across;
		if (k == Key::A) press(side);
		if (k == Key::Left) { if (c) side--; else side = -1; }
		if (k == Key::Right && c + 1 < across && side + 1 < (ink ? colors : buttons)) side++;
		if (k == Key::Down)
		{
			if (ink && i + 4 < colors) side += 4;
			else if (ink) { if (buttons > colors) side = std::min(buttons - 1, colors + (c > 1)); }
			else if (side + 2 < buttons) side += 2;
		}
		if (k == Key::Up)
		{
			if (i >= across) side -= across;
			else if (!ink && colors) side = std::min(colors - 1, (colors - 1) / 4 * 4 + c * 2);
		}
		return true;
	}
	if (k == Key::Right)
	{
		if (cell % 4 == 3 || offered(tab, page, cell + 1) < 0) { if (buttons) side = 0; }
		else take(cell + 1);
	}
	if (k == Key::Left && cell % 4) take(cell - 1);
	if (k == Key::Down)
	{
		if (cell + 4 < 12 && offered(tab, page, cell + 4) >= 0) take(cell + 4);
		else if (page + 1 < pages(tab)) { page++; cell %= 4; if (tab == Face || tab == Beard || tab == Body) toPart(); else take(cell); }
	}
	if (k == Key::Up)
	{
		if (cell >= 4) take(cell - 4);
		else if (page) { page--; if (tab == Face || tab == Beard || tab == Body) toPart(); else take(offered(tab, page, 8 + cell) >= 0 ? 8 + cell : cell); }
	}
	return true;
}

void Buddies::tap(float x, float y)
{
	fresh = false;
	message.clear();
	if (at == Leaving)
	{
		if (y < 150 || y > 366) return;
		key(y < 222 ? Key::A : y < 294 ? Key::X : Key::B);
		return;
	}
	if (at == Typing)
	{
		for (int r = 0; r < 5; r++) for (int c = 0; c < (int)letters(shift)[r].size(); c++)
		{
			float bx, by, w, h;
			keyBox(r, c, bx, by, w, h);
			if (x >= bx && x < bx + w && y >= by && y < by + h) { type(r, c); return; }
		}
		return;
	}
	if (at == List)
	{
		if (y >= ACT_Y) { if (sel) act(ACTIONS[std::max(0, std::min(3, (int)((x - CELL_X) / 153)))]); return; }
		sure = false;
		const int c = (int)((x - CELL_X) / STEP_X), r = (int)((y - CELL_Y) / STEP_Y), i = (top + r) * COLS + c;
		if (x < CELL_X || y < CELL_Y || c >= COLS || r >= SHOWN || i > (int)list.size()) return;
		if (!i) { sel = 0; make(-1); }
		else if (i != sel) sel = i;
		else make(i - 1);
		return;
	}
	if (y < TAB_Y + TAB_H + 5) { showTab(std::max(0, std::min(TABS - 1, (int)((x - TAB_X) / TAB_STEP)))); return; }
	if (y >= BAR_Y) { bar(std::max(0, std::min(2, (int)((x - GRID_X) / BAR_STEP)))); return; }
	if (tab == About)
	{
		const int i = (int)((y - LINE_Y) / LINE_STEP);
		if (i < 0 || i >= NLINES) return;
		cell = i;
		change(i, x < aurora::W * .62f && i > 2 && i < 5 ? -1 : 1);	// (left of the word goes back)
		return;
	}
	if (x < SIDE_X - 6)
	{
		if (y >= TURN_Y) { if (pages(tab) > 1) { page = (page + (x < GRID_X + 196 ? pages(tab) - 1 : 1)) % pages(tab); side = -1; cell = -1; for (int i = 0; i < 12; i++) if (offered(tab, page, i) == now.*slot(tab, page)) cell = i; if (cell < 0) cell = 0; } return; }
		const int c = (int)((x - GRID_X) / GRID_SX), r = (int)((y - GRID_Y) / GRID_SY);
		if (x >= GRID_X && c < 4 && r >= 0 && r < 3) { side = -1; take(r * 4 + c); }
		return;
	}
	const int colors = inks(tab).count, n = (int)adjusts(tab).size();
	if ((y < ADJ_Y || !n) && colors)
	{
		const int i = std::min(3, (int)((x - SIDE_X) / INK_STEP)) + 4 * (int)((y - GRID_Y) / INK_STEP);
		if (i >= 0 && i < colors) { side = i; press(i); }
		return;
	}
	const int i = (x >= SIDE_X + SIDE_W / 2 ? 1 : 0) + 2 * (int)((y - (colors ? ADJ_Y : GRID_Y)) / ADJ_STEP);
	if (i >= 0 && i < n) { side = colors + i; press(side); }
}

bool Buddies::tick(double t)
{
	clock = t;
	if (t - drawnAt < .045) return false;
	drawnAt = t;
	return true;
}

// --- drawing ---------------------------------------------------------------------------------------------------------

void Buddies::draw(aurora::Canvas& upper, aurora::Canvas& lower, const aurora::Status& s)
{
	drawTop(upper, s);
	if (fresh) return;	// the top one moves; the bottom one only changes when something is pressed
	painted = 0; waiting = false;
	art->background(lower, art->bottomBg);
	if (at == List) drawList(lower);
	else if (at == Typing) drawKeys(lower);
	else drawEdit(lower);
	fresh = !waiting;
}

void Buddies::drawTop(aurora::Canvas& c, const aurora::Status& s)
{
	using namespace aurora;
	Pen p(c);
	art->scene(c, "buddies", s);

	// breathing, a blink every few seconds, a little hop when something changed
	const float hop = (float)(clock - popped), bob = (float)std::sin(clock * 2.1) * 2.6f - (hop >= 0 && hop < .36f ? 15 * (float)std::sin(hop / .36f * 3.14159f) : 0);
	const bool blink = std::fmod(clock, 3.7) < .13;
	std::string hint;
	const Buddy* who = at != List ? &now : sel ? &list[sel - 1] : nullptr;
	// a soft light behind
	p.box(W / 2 - 150, 74, 300, 300, 150, faded(CARD, .3f));
	p.box(W / 2 - 110, 114, 220, 220, 110, faded(CARD, .4f));
	if (who)
	{
		// looking around a little; while their hair is chosen they turn all the way, to show the back too
		Move m;
		m.blink = blink; m.bob = std::max(0.f, bob); m.hop = std::max(0.f, -bob);
		m.time = (float)std::fmod(clock, 600.);
		const bool round = at == Edit && (tab == Hair || tab == Hat || (tab == Body && page));
		m.yaw = round ? (float)std::fmod(clock * .8, 6.2831853) : .32f * (float)std::sin(clock * .7);
		m.look = -.35f * m.yaw;
		if (round) m.look = 0;
		// glad about something new; and left alone on the list they dance a little by themselves
		if (hop >= 0 && hop < 1.3f) m.mood = at == Edit && tab == Hat ? Mood::Love : Mood::Happy;
		else if (at == List && message.empty())
		{
			const double part = std::fmod(clock, 13) - 6;
			const int which = (int)(clock / 13) * 11 % DANCES;
			float aside = 0;
			if (part >= 0 && part < 4) { const float b = m.bob; m = danceMove(which, -1, part * 2, aside); m.mood = danceFace(which, (int)part); m.bob += b; m.time = (float)std::fmod(clock, 600.); }
			else if (part >= 4 && part < 4.3) { float x = 0; m.was = danceMove(which, -1, 7.99, x).pose; m.go = (float)(part - 4) / .3f; m.mood = Mood::Happy; }
			else if (part >= 4 && part < 5.5) m.mood = Mood::Happy;
		}
		drawBuddy(c, *who, W / 2 - 160, 42, 320, 334, m);
		const std::string name = at == Typing && !field ? typed + "_" : who->name.empty() ? "New Starfolk" : who->name;
		p.box(W / 2 - 120, 378, 240, 44, 22, faded(CARD, .92f), 2, EDGE);
		art->text(c, art->heavy, name, W / 2, 387, 24, INK, 1, 220);
		// the rare move that was their first dance in the media player
		const auto it = rares.find(rareKey(*who));
		const int rare = it == rares.end() || at != List ? -1 : rareOf(it->second);
		if (rare >= 0)
		{
			p.box(478, 196, 146, 60, 22, ACCENT);
			art->text(c, art->bold, "Rare move", 551, 203, 14, ON_ACCENT, 1);
			art->text(c, art->heavy, RARES[rare].name, 551, 223, 20, ON_ACCENT, 1, 134);
		}
		if (at == List && stickers) stickers(c, *who);
	}
	else
	{
		art->text(c, art->heavy, "Starfolks", W / 2, 150, 46, INK, 1);
		art->text(c, art->bold, list.empty() ? "Make yourself, your family and your friends" : std::to_string(list.size()) + (list.size() == 1 ? " Starfolk" : " Starfolks"), W / 2, 214, 21, SUB, 1);
		art->text(c, art->bold, "They can play in your 3DS games too", W / 2, 246, 19, SUB, 1);
	}
	if (at == List) hint = sel ? sel == 1 ? "L Delete     R Copy     A Edit" : "L Delete     R Copy     Y Main     A Edit" : "A Make one";
	else if (at == Typing)
	{
		if (field) { p.box(W / 2 - 190, 60, 380, 50, 25, faded(CARD, .95f), 2, ACCENT); art->text(c, art->heavy, "Made by: " + typed + "_", W / 2, 72, 22, INK, 1, 350); }
		hint = "X Shift     B Delete     A Type     START Done";
	}
	else
	{
		p.box(20, 56, art->width(art->heavy, TAB_NAME[tab], (int)(24 * c.w / W)) / (c.w / W) + 36, 44, 22, CARD, 2, EDGE);
		art->text(c, art->heavy, TAB_NAME[tab], 38, 65, 24, INK);
		hint = at == Leaving ? "B Keep going     X Don't save     A Save" : "L R Part     Y Undo     X Random     START Save";
	}
	if (at == List && sel == 1) { p.box(W / 2 - 62, 56, 124, 32, 16, ACCENT); art->text(c, art->heavy, "Main", W / 2, 62, 17, ON_ACCENT, 1); }
	if (message.empty() && s.notice.empty()) art->hints(c, hint);
	else art->news(c, message.empty() ? s.notice : message);
}

// Painting a face takes a few frames' time on the console: a page full of new ones comes in two by two instead of all at
// once after a wait
void Buddies::portrait(aurora::Canvas& c, const Buddy& who, float x, float y, float size, bool whole)
{
	if (drawPortrait(c, who, x, y, size, false, whole)) return;
	if (painted < atOnce) { painted++; drawPortrait(c, who, x, y, size, true, whole); return; }
	waiting = true;
	Pen p(c);
	p.box(x + size * .2f, y + size * .2f, size * .6f, size * .66f, size * .3f, aurora::faded(aurora::CARD, .5f));
}

void Buddies::drawList(aurora::Canvas& c)
{
	using namespace aurora;
	Pen p(c);
	const float s = c.w / W;
	for (int i = top * COLS; i < (top + SHOWN) * COLS && i <= (int)list.size(); i++)
	{
		const float x = CELL_X + i % COLS * STEP_X, y = CELL_Y + (i / COLS - top) * STEP_Y;
		const bool on = i == sel;
		p.box(x, y, CELL_W, CELL_H, 20, on ? PICK : CARD, on ? 4 : 2, on ? ACCENT : EDGE);
		if (!i)
		{
			Brush b(c);
			b.place((x + CELL_W / 2) * s, (y + 52) * s, s, s);
			b.move(-20, 0).line(20, 0); b.move(0, -20).line(0, 20); b.stroke(8, INK);
			art->text(c, art->heavy, "New", x + CELL_W / 2, y + 98, 18, INK, 1);
			continue;
		}
		const Buddy& w = list[i - 1];
		portrait(c, w, x + 13, y + 5, 92);
		if (w.favourite) p.box(x + CELL_W - 24, y + 10, 12, 12, 6, i == 1 ? ACCENT : 0xffef5a8c);
		art->text(c, art->heavy, w.name, x + CELL_W / 2, y + 100, 17, INK, 1, CELL_W - 12);
	}
	for (int i = 0; i < 4 && sel; i++)
	{
		const float x = CELL_X + i * 153.f;
		p.box(x, ACT_Y, 147, ACT_H, 18, i == 3 && sure ? 0x88ef4a5a : CARD, 2, EDGE);
		art->text(c, art->heavy, i == 3 && sure ? "Really?" : ACTIONS[i], x + 73, ACT_Y + 11, 20, INK, 1);
	}
}

void Buddies::drawEdit(aurora::Canvas& c)
{
	using namespace aurora;
	Pen p(c);
	const float s = c.w / W;
	auto at2 = [&](float x, float y, float size) { Brush b(c); b.place(x * s, y * s, size * s, size * s); return b; };

	for (int i = 0; i < TABS; i++)
	{
		const float x = TAB_X + i * TAB_STEP, mx = x + TAB_W / 2, my = TAB_Y + TAB_H / 2;
		const bool on = i == tab;
		p.box(x, TAB_Y, TAB_W, TAB_H, 15, on ? ACCENT : CARD, on ? 0 : 1, EDGE);
		const uint32_t ink = on ? ON_ACCENT : INK, under = on ? ACCENT : CARD;
		EyeInk e; e.line = e.iris = ink; e.white = faded(ink, .2f); e.shine = under;
		if (i == Eyes) { Brush b = at2(mx, my + 1, 24); drawEye(b, 2, 1, e); }
		if (i == Brows) { Brush b = at2(mx, my, 20); drawBrow(b, 12, 1, ink); }
		if (i == Nose) { Brush b = at2(mx, my + 2, 19); drawNose(b, 2, ink); }
		if (i == Mouth) { MouthInk m; m.line = m.inside = ink; m.teeth = under; m.lower = 0xffef5a8c; Brush b = at2(mx, my, 22); drawMouth(b, 24, m); }
		if (i == Beard) { Brush b = at2(mx, my, 20); drawMustache(b, 2, ink); }
		if (i == Glasses) { Brush b = at2(mx, my, 21); drawGlasses(b, 1, ink, 0); }
		Brush b = at2(mx, my, 1);
		if (i == Face) { b.oval(0, 0, 15, 17).stroke(3.2f, ink); }
		if (i == Hair) { b.move(-15, 13).curve(-20, -22, 20, -22, 15, 13).bend(10, -4, 6, -4).bend(-4, 0, -9, -5).bend(-12, 0, -15, 13).fill(ink); }
		if (i == Hat) { b.move(-18, 9).bend(0, 16, 18, 9).stroke(4.5f, ink); b.move(-10, 8).curve(-9, -19, 9, -19, 10, 8).bend(0, 12, -10, 8).fill(ink); }
		if (i == Mole) b.oval(6, 5, 4.5f, 4.5f).fill(ink), b.move(-14, 10).bend(-2, 16, 4, 12).stroke(3, ink);
		if (i == Body) { b.move(-7, -14).bend(0, -7, 7, -14).line(19, -6).line(14, 3).line(10, 1).line(10, 15).line(-10, 15).line(-10, 1).line(-14, 3).line(-19, -6).fill(ink); }
		if (i == About) { b.oval(0, -11, 3.2f, 3.2f).fill(ink); b.move(0, -2).line(0, 13).stroke(5.4f, ink); }
	}

	const char* const bars[] = { "Random", "Undo", "Save" };
	for (int i = 0; i < 3; i++)
	{
		const bool off = i == 1 && undo.empty();
		p.box(GRID_X + i * BAR_STEP, BAR_Y, 199, BAR_H, 18, i == 2 ? ACCENT : off ? SLOT : CARD);
		art->text(c, art->heavy, bars[i], GRID_X + i * BAR_STEP + 99, BAR_Y + 9, 20, i == 2 ? ON_ACCENT : off ? SUB : INK, 1);
	}

	if (tab == About)
	{
		for (int i = 0; i < NLINES; i++)
		{
			const float y = LINE_Y + i * LINE_STEP;
			const bool on = i == cell;
			std::string v = i == 0 ? now.name.empty() ? "Tap to type" : now.name : i == 1 ? now.author.empty() ? "Tap to type" : now.author : i == 2 ? now.girl ? "Girl" : "Boy" :
				i == 3 ? MONTHS[now.month] : i == 4 ? now.month ? std::to_string(now.day) : "-" : i == 5 ? now.favourite ? "Yes" : "No" : now.copy ? "Yes" : "No";
			p.box(GRID_X, y, 612, LINE_H, 16, on ? PICK : CARD, on ? 3 : 1, on ? ACCENT : EDGE);
			art->text(c, art->bold, i == 2 ? "Boy or girl" : LINES[i], GRID_X + 20, y + 12, 19, SUB);
			art->text(c, art->heavy, i > 2 && i < 5 ? "<   " + v + "   >" : v, GRID_X + 592, y + 11, 21, INK, 2, 330);
		}
	}
	else
	{
		for (int i = 0; i < 12; i++)
		{
			const int part = offered(tab, page, i);
			const float x = GRID_X + i % 4 * GRID_SX, y = GRID_Y + i / 4 * GRID_SY, mx = x + GRID_W / 2, my = y + GRID_H / 2;
			if (part < 0) continue;
			const bool has = part == now.*slot(tab, page), on = has && side < 0;
			const bool skin = tab >= Eyes && tab <= Mouth;	// (parts of the face lie on its skin)
			p.box(x, y, GRID_W, GRID_H, 18, tab == Body && !page ? SHIRT[part] : skin ? SKIN[now.skin] : has ? PICK : CARD, has ? on ? 5 : 3 : 2, has ? ACCENT : EDGE);
			Buddy look = now;
			look.*slot(tab, page) = part;
			if (tab == Hat && part == FOIL_CAP && now.hat != FOIL_CAP) look.hatColor = BLACK;
			const bool none = !part && (tab == Glasses || (tab == Face && page) || tab == Beard || tab == Mole || tab == Hat);
			if (none) { art->text(c, art->heavy, "None", mx, my - 12, 19, INK, 1); continue; }
			switch (tab)
			{
			case Face: if (!page) { look.hair = 0x45; look.glasses = 0; } portrait(c, look, x + 2, y + 4, 90); break;
			case Hat: portrait(c, look, x + 2, y + 4, 90); break;
			case Hair: portrait(c, look, x + 2, y + 4, 90); break;
			case Eyes: for (int e = -1; e <= 1; e += 2) { Brush b = at2(mx + e * 21, my, 20); EyeInk k; k.iris = EYE_COLOR[now.eyeColor]; drawEye(b, part, e, k); } break;
			case Brows: for (int e = -1; e <= 1; e += 2) { Brush b = at2(mx + e * 21, my, 18); drawBrow(b, part, e, HAIR_COLOR[now.browColor]); } break;
			case Nose: { Brush b = at2(mx, my, 29); drawNose(b, part, 0xaa3a1a14); break; }
			case Mouth: { Brush b = at2(mx, my, 38); drawMouth(b, part, mouthInk(now.mouthColor)); break; }
			case Beard: portrait(c, look, x + 2, y + 4, 90); break;
			case Glasses: { Brush b = at2(mx, my, 40); drawGlasses(b, part, GLASS_COLOR[now.glassColor], 0x30ffffff); break; }
			case Mole: look.mole = 1; portrait(c, look, x + 2, y + 4, 90); break;
			default:
				if (page) { look.hat = 0; portrait(c, look, x + 2, y + 3, 92, true); break; }
				art->text(c, art->heavy, SHIRT_NAME[part], mx, my - 11, 17, part == 2 || part == 3 || part == 6 || part == 7 || part == 10 ? 0xff2a1c50 : 0xfff3efff, 1); break;
			}
		}
		if (pages(tab) > 1)
		{
			p.box(GRID_X, TURN_Y, 193, TURN_H, 18, CARD);
			p.box(GRID_X + 198, TURN_Y, 193, TURN_H, 18, CARD);
			const char* const kinds[] = { "Shape", "Lines", "Make-up" };
			const std::string n = tab == Face ? kinds[page] : tab == Beard ? page ? "Beard" : "Moustache" : tab == Body ? page ? "Outfit" : "Colour" : std::to_string(page + 1) + " of " + std::to_string(pages(tab));
			Brush b = at2(GRID_X + 26, TURN_Y + TURN_H / 2, 1);
			b.move(5, -9).line(-5, 0).line(5, 9).stroke(4, INK);
			Brush d = at2(GRID_X + 391 - 26, TURN_Y + TURN_H / 2, 1);
			d.move(-5, -9).line(5, 0).line(-5, 9).stroke(4, INK);
			p.box(GRID_X + 196 - 66, TURN_Y + 5, 132, TURN_H - 10, 16, TAB);
			art->text(c, art->heavy, n, GRID_X + 196, TURN_Y + 11, 18, INK, 1);
		}
		const Inks k = inks(tab);
		for (int i = 0; i < k.count; i++)
		{
			const float x = SIDE_X + i % 4 * INK_STEP, y = GRID_Y + i / 4 * INK_STEP;
			const bool has = now.*k.what == i, on = side == i;
			p.box(x, y, INK_SIZE, INK_SIZE, 23, k.colors[i], has ? 5 : 2, has ? ACCENT : EDGE);
			if (on) p.box(x - 3, y - 3, INK_SIZE + 6, INK_SIZE + 6, 26, 0, 2, INK);
		}
		if (tab == Hat || (tab == Body && page))
		{
			// its name, and an honest word: a game's own people have no place for either
			const float y = tab == Hat ? 246 : 280;
			p.box(SIDE_X, y, SIDE_W, 92, 18, CARD, 1, EDGE);
			art->text(c, art->heavy, tab == Hat ? HAT_NAME[now.hat] : OUTFIT_NAME[now.outfit], SIDE_X + SIDE_W / 2, y + 12, 21, INK, 1, SIDE_W - 20);
			art->text(c, art->bold, "Only in Starlight:", SIDE_X + SIDE_W / 2, y + 42, 15, SUB, 1);
			art->text(c, art->bold, tab == Hat ? "games have no hats" : "games show the colour", SIDE_X + SIDE_W / 2, y + 61, 15, SUB, 1);
		}
		const std::vector<Adjust>& a = adjusts(tab);
		for (int i = 0; i < (int)a.size(); i++)
		{
			const float x = SIDE_X + i % 2 * 105.f, y = (k.count ? ADJ_Y : GRID_Y) + i / 2 * ADJ_STEP;
			const bool on = side == k.count + i;
			p.box(x, y, 100, ADJ_H, 15, on ? PICK : CARD, on ? 3 : 1, on ? ACCENT : EDGE);
			art->text(c, art->heavy, a[i].name, x + 50, y + 12, 17, INK, 1, 94);
		}
	}
	if (at != Leaving) return;
	p.box(0, 0, W, H, 0, faded(PAPER, .95f));
	art->text(c, art->heavy, "Save " + (now.name.empty() ? std::string("your Starfolk") : now.name) + "?", W / 2, 90, 30, INK, 1, W - 60);
	const char* const what[] = { "Save", "Don't save", "Keep going" };
	for (int i = 0; i < 3; i++)
	{
		p.box(150, 150 + i * 72.f, 340, 62, 22, i ? CARD : ACCENT, 2, EDGE);
		art->text(c, art->heavy, what[i], W / 2, 166 + i * 72.f, 23, i ? INK : ON_ACCENT, 1);
	}
}

void Buddies::drawKeys(aurora::Canvas& c)
{
	using namespace aurora;
	Pen p(c);
	p.box(100, 26, 440, 64, 22, CARD, 2, EDGE);
	art->text(c, art->heavy, typed.empty() ? field ? "Who made it?" : "Name" : typed + "_", W / 2, 41, 28, typed.empty() ? SUB : INK, 1, 420);
	const auto& keys = letters(shift);
	for (int r = 0; r < (int)keys.size(); r++)
		for (int k = 0; k < (int)keys[r].size(); k++)
		{
			float x, y, w, h;
			keyBox(r, k, x, y, w, h);
			const bool on = r == row && k == col, last = r == 4 && k == 3, held = r == 4 && !k && shift;
			p.box(x, y, w, h, 14, last ? ACCENT : on || held ? PICK : CARD, on ? 4 : 1, on ? last ? INK : ACCENT : EDGE);
			art->text(c, art->heavy, keys[r][k], x + w / 2, y + 16, r == 4 ? 20 : 25, last ? ON_ACCENT : INK, 1);
		}
}

}
