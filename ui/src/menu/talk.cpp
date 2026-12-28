#include "talk.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include "pages.h"
#include "../aurora/draw.h"
#include "../buddies/face.h"
#include "../buddies/hats.h"

namespace menu {

using aurora::Key;
using aurora::Pen;

namespace {
const int SHOWN = 5;
const float ROW_Y = 12, ROW_STEP = 78, ROW_H = 70, KEY_Y = 130, KEY_STEP = 62, KEY_H = 54, SHEET_H = 360;	// (the paper: twice as large as it is)
const uint32_t GREEN = 0xff2fae52, RED = 0xffee4b5e;
// what one draws with; the first is the paper
const uint32_t INKS[near::COLORS] = { 0xffffffff, 0xff2b2340, 0xffe23b4e, 0xffff8a3d, 0xffffcc33, 0xff36b25f, 0xff1fb5b0, 0xff3f8df0, 0xff6d4fe0, 0xffe25fb0,
	0xff8a5a3c, 0xffa9a6bb, 0xffffc9a3, 0xff000000, 0xff000000, 0xff000000 };
const int COLORS_SHOWN = 12;
const float PENS[] = { 1.f, 2.6f, 5.5f };

struct Button { const char* name; Key key; float x, y, w, h; };
const Button CHAT[] = {{"Write", Key::A, 16, 16, 296, 120}, {"Draw", Key::X, 328, 16, 296, 120}, {"Call", Key::Y, 16, 152, 296, 120}, {"Back", Key::B, 328, 152, 296, 120},
	{"Older", Key::Up, 16, 288, 296, 100}, {"Newer", Key::Down, 328, 288, 296, 100}};
const Button YESNO[] = {{"Yes, the same", Key::A, 40, 150, 560, 110}, {"No", Key::B, 40, 280, 560, 110}};
const Button FAR[] = {{"Turn on", Key::A, 40, 110, 560, 130}, {"Not now", Key::B, 40, 262, 560, 130}};
const Button FAR_LINE = {"", Key::Right, 120, 412, 400, 56};
const Button CALL[] = {{"Answer", Key::A, 40, 110, 560, 130}, {"Hang up", Key::B, 40, 262, 560, 130}};

bool in(const Button& b, float x, float y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

std::string clockOf(int s) { char t[16]; snprintf(t, sizeof t, "%d:%02d", s / 60, s % 60); return t; }
}

// Drawn once on black and once on white: where the two differ, what is behind shows through, whatever the look
aurora::Picture portraitOf(const buddies::Buddy& who, int n)
{
	aurora::Canvas c(n, n), white(n, n);
	std::fill(c.px.begin(), c.px.end(), 0xff000000u);
	std::fill(white.px.begin(), white.px.end(), 0xffffffffu);
	for (aurora::Canvas* one : { &c, &white }) buddies::drawPortrait(*one, who, 0, 0, aurora::W);
	aurora::Picture p;
	p.w = p.h = n;
	p.px = c.px;
	for (size_t i = 0; i < c.px.size(); i++)
	{
		const uint32_t through = std::min(255u, (white.px[i] >> 8 & 255) - std::min(white.px[i] >> 8 & 255, c.px[i] >> 8 & 255));
		p.px[i] = (255 - through) << 24 | (c.px[i] & 0xffffff);
	}
	return p;
}

Talk::Talk(System& sys, const std::string& assets) : sys(sys), art(new aurora::Art(assets)) {}
Talk::~Talk() = default;

bool Talk::here(const System& sys) { return access((sys.root + "/usr/bin/aurora-near").c_str(), X_OK) == 0; }

// ---- aurora-near's side ---------------------------------------------------------------------------------------------

bool Talk::tell(const std::string& order)
{
	sockaddr_un a = {};
	a.sun_family = AF_UNIX;
	const std::string path = sys.root + "/run/banana/near/do";
	if (path.size() >= sizeof a.sun_path) return false;
	strcpy(a.sun_path, path.c_str());
	const int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
	if (fd < 0) return false;
	const bool ok = sendto(fd, order.data(), order.size(), 0, (sockaddr*)&a, sizeof a) == (ssize_t)order.size();
	close(fd);
	nextLook = 0;
	return ok;
}

// Your main Starfolk, and no more of it than how it looks: not which console made it, who, or its birthday
void Talk::me(const std::vector<buddies::Buddy>& own)
{
	buddies::Buddy b = own.empty() ? buddies::Buddy() : own[0];
	const std::string name = own.empty() || b.name.empty() ? "Player" : b.name;
	b.id = 1; b.author.clear(); b.month = b.day = 0;
	std::fill(std::begin(b.system), std::end(b.system), (uint8_t)0);
	std::fill(std::begin(b.mac), std::end(b.mac), (uint8_t)0);
	uint8_t bytes[buddies::RECORD];
	buddies::pack(b, 0, bytes);
	std::string face((const char*)bytes, sizeof bytes);
	face += (char)b.hat; face += (char)b.hatColor; face += (char)b.outfit;
	mine = "me " + near::clean(name, near::NAME) + "\t" + near::hex(face);
	tell(mine);
}

const aurora::Picture& Talk::face(const std::string& bytes, int size)
{
	const std::string key = std::to_string(size) + bytes;
	const auto it = faces.find(key);
	if (it != faces.end()) return it->second;
	if (faces.size() > 60) faces.clear();
	buddies::Buddy b;
	std::string raw;
	// (from another console: anything may be in it, and what isn't right is brought to what is)
	if (near::unhex(bytes, raw) && raw.size() == near::FACE && buddies::unpack((const uint8_t*)raw.data(), b))
	{
		auto part = [&](size_t i, int most) { const int v = (unsigned char)raw[buddies::RECORD + i]; return v < most ? v : 0; };
		b.hat = part(0, buddies::HATS); b.hatColor = part(1, buddies::SHIRTS); b.outfit = part(2, buddies::OUTFITS);
	}
	return faces[key] = portraitOf(b, size);
}

const Talk::Pal* Talk::pal(const std::string& id) const
{
	for (const Pal& p : pals) if (p.id == id) return &p;
	return nullptr;
}

int Talk::waiting() const { int n = 0; for (const Pal& p : pals) n += p.fresh; return n; }

void Talk::load()
{
	notes.clear();
	std::ifstream f(folder() + "/" + with + "/notes");
	for (std::string l; std::getline(f, l);) { near::Note n; if (near::parse(l, n)) notes.push_back(n); }
	scroll = std::max(0, std::min(scroll, (int)notes.size() - 1));
}

void Talk::look(double now, bool shown)
{
	std::ifstream f(sys.root + "/run/banana/near/state");
	running = (bool)f;
	const std::string is((std::istreambuf_iterator<char>(f)), {});
	if (is == state) return;
	// (started again, or for the first time: it doesn't know yet who you are)
	if (state.empty() && !mine.empty()) { state = "?"; tell(mine); }
	state = is;
	drawn.clear();
	const int before = first ? 1 << 30 : waiting();
	const std::vector<Pal> were = std::move(pals);
	const std::string was = line, wasStage = stage;
	pals.clear(); seen.clear(); line.clear(); partner.clear(); stage.clear();
	left = 0; far = -1;
	std::istringstream lines(is);
	for (std::string l; std::getline(lines, l);)
	{
		std::vector<std::string> c = near::cells(l);
		c.resize(std::max<size_t>(c.size(), 7));
		if (c[0] == "on") on = c[1] != "0";
		else if (c[0] == "far") far = atoi(c[1].c_str());
		else if (c[0] == "said") { if (!first && c[1] != said) { message = c[2]; if (!shown) told = c[2]; } said = c[1]; }
		else if (c[0] == "meet") left = atoi(c[1].c_str());
		else if (c[0] == "seen") seen.push_back({ c[1], c[2], c[3] });
		else if (c[0] == "pair") { stage = c[1]; other = c[2]; looks = c[3]; six = c[4]; why = c[5]; }
		else if (c[0] == "friend" && near::isId(c[1])) pals.push_back({ c[1], c[2], c[3], c[6], c[4] == "1", atoi(c[5].c_str()) });
		else if (c[0] == "call") { partner = c[1]; line = c[2]; seconds = atoi(c[3].c_str()); }
	}
	// those here first, and by name
	std::sort(pals.begin(), pals.end(), [](const Pal& a, const Pal& b) { return a.here != b.here ? a.here : a.name < b.name; });
	if (at == List && sel > 0 && sel <= (int)were.size())	// (the one chosen stays chosen)
		for (size_t i = 0; i < pals.size(); i++) if (pals[i].id == were[(size_t)sel - 1].id) sel = (int)i + 1;
	sel = std::min(sel, (int)pals.size());
	if (waiting() > before)
	{
		ring = "note";
		for (const Pal& p : pals)
		{
			int had = 0;
			for (const Pal& o : were) if (o.id == p.id) had = o.fresh;
			if (p.fresh > had && !(shown && with == p.id && at != List)) told = p.name + " wrote to you";
		}
	}
	first = false;
	if (stage != wasStage && (stage == "compare" || stage == "friends")) ring = stage == "friends" ? "app-badges" : "note";
	if (line == "ringing" && was != line) nextRing = now;
	if (line.empty() && !was.empty()) ring = "back";
	if (at == Chat || at == Writing || at == Drawing)
	{
		const Pal* p = pal(with);
		if (!p) { at = List; with.clear(); notes.clear(); message = "You two aren't friends any more"; return; }
		if (p->mark != read) { read = p->mark; load(); }
		if (p->fresh && shown) tell("read " + with);
	}
}

bool Talk::tick(double now, bool shown)
{
	bool changed = false;
	if (now >= nextLook)
	{
		nextLook = now + (shown ? .15 : .4);
		const std::string was = state, m = message;
		look(now, shown);
		changed = state != was || message != m;
	}
	// (it looks into the mailbox once a minute, and more often while somebody waits for an answer)
	if (shown && far > 0 && now >= nextFar) { nextFar = now + 10; tell("look"); }
	if (ringing() && now >= nextRing) { nextRing = now + 2.6; ring = "ring"; }
	return changed && shown;
}

// ---- doing ----------------------------------------------------------------------------------------------------------

void Talk::open()
{
	at = List;
	sel = pals.empty() ? 0 : 1; top = 0;
	for (size_t i = 0; i < pals.size(); i++) if (pals[i].fresh) { sel = (int)i + 1; break; }
	message.clear(); drawn.clear();
	sure = down = false;
	nextLook = 0;
	if (!mine.empty()) tell(mine);
}

void Talk::add()
{
	message.clear();
	if (!on) { message = "Friends is off: press R to turn it on"; return; }
	if (!tell("meet on")) { message = "Friends isn't running"; return; }
	at = Adding; sel = top = 0;
}

void Talk::leaveAdding() { tell("meet off"); at = List; sel = top = 0; message.clear(); }

// What happens to a message then is said each time before it is turned on
void Talk::openFar() { before = at; at = Far; message.clear(); std::ofstream f(folder() + "/asked"); }

void Talk::openChat(const std::string& id)
{
	with = id; at = Chat; scroll = 0; message.clear();
	const Pal* p = pal(id);
	read = p ? p->mark : "";
	pictures.clear();
	load();
	tell("read " + id);
}

void Talk::send()
{
	bool ok = false;
	if (at == Writing)
	{
		if (text.find_first_not_of(" \n") == std::string::npos) { message = "Nothing is written yet"; return; }
		ok = tell("text " + with + "\n" + text);
		if (ok) text.clear();
	}
	else if (at == Drawing)
	{
		if (sheet.empty()) { message = "The paper is empty"; return; }
		const std::string file = sys.root + "/run/banana/near/drawing";
		{ std::ofstream f(file, std::ios::binary); f << near::pack(sheet); ok = (bool)f; }
		ok = ok && tell("draw " + with + " " + file);
		if (ok) { sheet = near::Drawing(); undo.clear(); }
	}
	else return;
	if (!ok) { message = "Friends isn't running"; return; }
	const Pal* p = pal(with);
	message = !p || p->here ? "" : far > 0 ? p->name + " gets it on any Wi-Fi" : p->name + " gets it when you're both on the same Wi-Fi";
	ring = "sent";
	at = Chat; scroll = 0;
	// (asked by itself once; after that it is on the first page)
	if (p && !p->here && far == 0 && access((folder() + "/asked").c_str(), F_OK) != 0) openFar();
}

void Talk::start() { send(); }

std::vector<std::vector<std::string>> Talk::keys() const
{
	std::vector<std::vector<std::string>> k;
	if (symbols)
		k = {{"!", "?", "#", "$", "%", "&", "*", "(", ")", "="}, {"-", "_", "+", "/", ":", ";", "'", "\"", "<", ">"},
			{"\xc3\xa4", "\xc3\xb6", "\xc3\xbc", "\xc3\x9f", "\xe2\x82\xac", "[", "]", "{", "}"}, {"~", "^", "|", "\\", "`"}};
	else
		for (const char* r : {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm,.?"})
		{
			std::vector<std::string> out;
			for (const char* c = r; *c; c++) out.push_back(std::string(1, shift ? (char)toupper((unsigned char)*c) : *c));
			k.push_back(out);
		}
	k.push_back({ shift ? "abc" : "ABC", symbols ? "123" : "#+=", "Space", "Enter", "Delete", "Send" });
	return k;
}

void Talk::keyBox(int r, int c, float& x, float& y, float& w, float& h) const
{
	const int n = (int)keys()[(size_t)r].size();
	w = r == 4 ? 100 : 58;
	x = (aurora::W - (n * (w + 4) - 4)) / 2 + c * (w + 4);
	y = KEY_Y + r * KEY_STEP;
	h = KEY_H;
}

void Talk::press()
{
	const std::string k = keys()[(size_t)row][(size_t)col];
	message.clear();
	auto put = [&](const std::string& s) { if (text.size() + s.size() <= near::TEXT) text += s; else message = "That's as long as a message can be"; };
	if (row < 4) { put(k); shift = false; }
	else if (col == 0) shift = !shift;
	else if (col == 1) symbols = !symbols;
	else if (col == 2) put(" ");
	else if (col == 3) put("\n");
	else if (col == 4) { while (!text.empty() && ((unsigned char)text.back() & 0xc0) == 0x80) text.pop_back(); if (!text.empty()) text.pop_back(); }
	else send();
}

bool Talk::key(Key k)
{
	drawn.clear();
	if (!line.empty())
	{
		if (k == Key::A && ringing()) tell("answer");
		if (k == Key::B) tell("hang");
		return true;
	}
	if (k != Key::L) sure = false;
	if (at == Far)
	{
		if (k == Key::A)
		{
			const bool ok = tell(far > 0 ? "far off" : "far on");
			at = before;
			message = !ok ? "Friends isn't running" : far > 0 ? "Messages stay on your own Wi-Fi now" : "Far-away messages are on";
		}
		if (k == Key::B) at = before;
		return true;
	}
	if (at == List)
	{
		const int rows = (int)pals.size() + 1;	// the first is "Add a friend"
		if (k == Key::B) return false;
		if (k == Key::Up) sel = std::max(0, sel - 1);
		if (k == Key::Down) sel = std::min(rows - 1, sel + 1);
		top = std::max(sel - SHOWN + 1, std::min(top, sel));
		if (k == Key::Right && far >= 0 && on) openFar();
		else if (k == Key::X || (k == Key::A && !sel)) add();
		else if (k == Key::A) openChat(pals[(size_t)sel - 1].id);
		else if (k == Key::R) { tell(on ? "off" : "on"); message = on ? "Friends is off: nobody finds you or can write" : ""; }
		else if (sel && k == Key::Y) tell("call " + pals[(size_t)sel - 1].id);
		else if (sel && k == Key::L)
		{
			const Pal& p = pals[(size_t)sel - 1];
			if (!sure) { sure = true; message = "L again removes " + p.name + ", and all you wrote"; }
			else { sure = false; tell("remove " + p.id); message = p.name + " is removed"; }
		}
		else if (k != Key::L) message.clear();
		return true;
	}
	if (at == Adding)
	{
		if (stage == "compare") { if (k == Key::A) tell("yes"); if (k == Key::B) tell("no"); return true; }
		if (stage == "asking" || stage == "waiting") { if (k == Key::B) tell("no"); return true; }
		if (stage == "friends") { if (k == Key::A || k == Key::B) leaveAdding(); return true; }
		if (stage == "failed") { if (k == Key::A || k == Key::B) { tell("no"); tell("meet on"); } return true; }
		if (k == Key::B) { leaveAdding(); return true; }
		if (k == Key::Up) sel = std::max(0, sel - 1);
		if (k == Key::Down) sel = std::min(std::max(0, (int)seen.size() - 1), sel + 1);
		top = std::max(sel - SHOWN + 1, std::min(top, sel));
		if (k == Key::A) { if (!left) tell("meet on"); else if (sel < (int)seen.size()) tell("ask " + seen[(size_t)sel].key); }
		return true;
	}
	if (at == Chat)
	{
		if (k == Key::B) { at = List; sel = 0; for (size_t i = 0; i < pals.size(); i++) if (pals[i].id == with) sel = (int)i + 1; top = std::max(0, sel - SHOWN + 1); with.clear(); }
		if (k == Key::A) { at = Writing; row = 1; col = 0; shift = text.empty(); symbols = false; }
		if (k == Key::X) { at = Drawing; down = false; }
		if (k == Key::Y) tell("call " + with);
		if (k == Key::Up) scroll = std::min(std::max(0, (int)notes.size() - 1), scroll + 1);
		if (k == Key::Down) scroll = std::max(0, scroll - 1);
		if (k != Key::Y) message.clear();
		return true;
	}
	if (at == Writing)
	{
		if (k == Key::Up) row = (row + 4) % 5;
		if (k == Key::Down) row = (row + 1) % 5;
		const int n = (int)keys()[(size_t)row].size();
		col = std::min(col, n - 1);
		if (k == Key::Left) col = (col + n - 1) % n;
		if (k == Key::Right) col = (col + 1) % n;
		if (k == Key::A) press();
		if (k == Key::Y) shift = !shift;
		if (k == Key::B) { if (text.empty()) at = Chat; else { const int r = row, c = col; row = 4; col = 4; press(); row = r; col = c; } }
		col = std::min(col, (int)keys()[(size_t)row].size() - 1);
		return true;
	}
	// drawing: the finger or the stylus draws, the buttons choose
	if (k == Key::B) at = Chat;	// (the paper stays as it is)
	if (k == Key::A) send();
	if (k == Key::X && !undo.empty()) { sheet.px = undo.back(); undo.pop_back(); }
	if (k == Key::Y) pen = (pen + 1) % 3;
	if (k == Key::L) color = (color + COLORS_SHOWN - 1) % COLORS_SHOWN;
	if (k == Key::R) color = (color + 1) % COLORS_SHOWN;
	return true;
}

void Talk::dab(float x, float y)
{
	x /= 2; y /= 2;
	const float r = PENS[pen] * (color ? 1 : 1.8f);
	for (int py = std::max(0, (int)(y - r)); py <= std::min(near::HIGH - 1, (int)(y + r + 1)); py++)
		for (int px = std::max(0, (int)(x - r)); px <= std::min(near::WIDE - 1, (int)(x + r + 1)); px++)
			if (std::hypot(px + .5f - x, py + .5f - y) <= r) sheet.px[(size_t)py * near::WIDE + (size_t)px] = (uint8_t)color;
}

void Talk::clear()
{
	if (sheet.empty()) return;
	undo.push_back(sheet.px);
	sheet = near::Drawing();
}

// what is under the paper: twelve colours, three pens and the rubber, and what to do
void Talk::tool(float x, float y)
{
	const int r = y < 422 ? 0 : 1;
	if (x < 276) color = std::min(5, (int)((x - 8) / 44)) + r * 6;
	else if (x < 432) { if (!r) pen = std::min(2, (int)((x - 280) / 50)); else color = 0; }
	else if (x < 536) { if (!r) key(Key::X); else clear(); }
	else send();
}

void Talk::touchDown(float x, float y)
{
	down = false;
	if (at != Drawing || !line.empty() || y >= SHEET_H) return;
	down = true;
	message.clear();
	undo.push_back(sheet.px);
	if (undo.size() > 20) undo.erase(undo.begin());
	dab(lastX = x, lastY = y);
}

void Talk::touchMove(float x, float y)
{
	if (!down) return;
	const float far = std::hypot(x - lastX, y - lastY);
	const int n = std::max(1, (int)(far / 2));
	for (int i = 1; i <= n; i++) dab(lastX + (x - lastX) * i / n, lastY + (y - lastY) * i / n);
	lastX = x; lastY = y;
}

void Talk::touchUp(float x, float y)
{
	if (down) { touchMove(x, y); down = false; return; }
	tap(x, y);
}

void Talk::tap(float x, float y)
{
	if (!line.empty()) { for (const Button& b : CALL) if (in(b, x, y)) key(b.key); return; }
	if (at == Drawing) { if (y >= SHEET_H) { drawn.clear(); tool(x, y); } return; }
	if (at == Writing)
	{
		const auto all = keys();
		for (int r = 0; r < (int)all.size(); r++)
			for (int c = 0; c < (int)all[(size_t)r].size(); c++)
			{
				float bx, by, w, h;
				keyBox(r, c, bx, by, w, h);
				if (x >= bx && x < bx + w && y >= by && y < by + h) { row = r; col = c; drawn.clear(); press(); return; }
			}
		if (y < 100) { drawn.clear(); at = Chat; }
		return;
	}
	if (at == Chat) { for (const Button& b : CHAT) if (in(b, x, y)) key(b.key); return; }
	if (at == Far) { for (const Button& b : FAR) if (in(b, x, y)) key(b.key); return; }
	if (at == List && in(FAR_LINE, x, y)) { key(FAR_LINE.key); return; }
	if (at == Adding && !stage.empty())
	{
		if (stage == "compare") { for (const Button& b : YESNO) if (in(b, x, y)) key(b.key); }
		else if (in(YESNO[1], x, y)) key(Key::B);
		return;
	}
	const int i = y >= ROW_Y && y < ROW_Y + SHOWN * ROW_STEP ? top + (int)((y - ROW_Y) / ROW_STEP) : -1;
	const int rows = at == List ? (int)pals.size() + 1 : (int)seen.size();
	if (i < 0 || i >= rows) return;
	// the first tap chooses, the next one opens; "Add a friend" and a console to ask need only one
	if (i != sel && at == List && i) { sel = i; sure = false; message.clear(); drawn.clear(); }
	else { sel = i; key(Key::A); }
}

// ---- how it looks ---------------------------------------------------------------------------------------------------

void Talk::paper(aurora::Canvas& c, const near::Drawing& d, float x, float y, float w)
{
	const float s = c.w / aurora::W;
	const int x0 = (int)(x * s), y0 = (int)(y * s), wide = (int)(w * s), high = wide * near::HIGH / near::WIDE;
	for (int py = std::max(0, -y0); py < high && y0 + py < c.h; py++)
		for (int px = 0; px < wide && x0 + px < c.w; px++)
			c.px[(size_t)(y0 + py) * c.w + (size_t)(x0 + px)] = INKS[d.px[(size_t)(py * near::HIGH / high) * near::WIDE + (size_t)(px * near::WIDE / wide)] & 15];
}

void Talk::drawChat(aurora::Canvas& c)
{
	using namespace aurora;
	Pen p(c);
	const Pal* who = pal(with);
	if (notes.empty()) art->text(c, art->bold, "Nothing written yet. Say hello!", W / 2, 230, 21, SUB, 1);
	float y = at == Writing ? 330.f : 426.f;	// from the newest upwards
	for (int i = (int)notes.size() - 1 - scroll; i >= 0 && y > 60; i--)
	{
		const near::Note& n = notes[(size_t)i];
		std::vector<std::string> lines;
		float w = 268, h = 164;
		if (!n.drawn)
		{
			lines = wrapped(*art, art->bold, n.text, (int)(19 * c.w / W + .5f), 380 * c.w / W);
			if (lines.size() > 12) { lines.resize(12); lines.back() += "..."; }
			w = 0;
			for (const std::string& l : lines) w = std::max(w, art->width(art->bold, l, (int)(19 * c.w / W + .5f)) / (c.w / W));
			w = std::max(60.f, w + 34);
			h = lines.size() * 25 + 20;
		}
		y -= h + 10;
		const float x = n.mine ? W - 22 - w : 22;
		p.box(x, y, w, h, 18, n.mine ? ACCENT : CARD, n.mine ? 0 : 2, EDGE);
		if (n.drawn)
		{
			auto it = pictures.find(n.id);
			if (it == pictures.end())
			{
				if (pictures.size() > 12) pictures.clear();
				std::ifstream f(folder() + "/" + with + "/" + n.id + ".draw", std::ios::binary);
				near::Drawing d;
				if (!near::unpack(std::string(std::istreambuf_iterator<char>(f), {}), d)) d = near::Drawing();
				Picture small;
				small.w = near::WIDE; small.h = near::HIGH;
				for (uint8_t v : d.px) small.px.push_back(INKS[v & 15]);
				it = pictures.emplace(n.id, std::move(small)).first;
			}
			const float s = c.w / W;
			const int x0 = (int)((x + 6) * s), y0 = (int)((y + 10) * s), wide = (int)(256 * s), high = (int)(144 * s);
			for (int py = std::max(0, -y0); py < high && y0 + py < c.h; py++)
				for (int px = 0; px < wide; px++)
					c.px[(size_t)(y0 + py) * c.w + (size_t)(x0 + px)] = it->second.px[(size_t)(py * near::HIGH / high) * near::WIDE + (size_t)(px * near::WIDE / wide)];
		}
		for (size_t l = 0; l < lines.size(); l++) art->text(c, art->bold, lines[l], x + 17, y + 8 + l * 25, 19, n.mine ? ON_ACCENT : INK);
		// (not there yet: a small dot beside it, until it is; in colour once it waits in the mailbox)
		if (n.mine && !n.there) p.box(x - 18, y + h - 16, 9, 9, 4.5f, n.posted ? ACCENT : TRACK);
	}
	// over the notes: who this is
	p.box(0, 0, W, 58, 0, PAPER);
	if (who)
	{
		p.picture(face(who->face, 128), 14, 4, 50, 25);
		art->text(c, art->heavy, who->name, 74, 14, 24, INK, 0, 330);
		art->text(c, art->bold, who->here ? "Here now" : "Not here now", W - 22, 18, 18, who->here ? GREEN : SUB, 2);
	}
	if (at == Writing)
	{
		p.box(16, 344, W - 32, 88, 18, CARD, 3, ACCENT);
		std::vector<std::string> l = wrapped(*art, art->bold, text + "_", (int)(20 * c.w / W + .5f), 570 * c.w / W);
		for (size_t i = l.size() > 3 ? l.size() - 3 : 0, k = 0; i < l.size(); i++, k++) art->text(c, art->bold, l[i], 34, 352 + k * 25, 20, INK);
	}
	const char* const help = at == Writing ? "A type     B delete     START send" : at == Drawing ? "A send     X undo     Y pen     L R colour     B back" : "A write     X draw     Y call     B back";
	p.box(0, 434, W, 46, 0, PAPER);
	art->text(c, art->bold, message.empty() ? help : message, W / 2, 444, 17, message.empty() ? SUB : ACCENT, 1, W - 30);
}

void Talk::drawTop(aurora::Canvas& c, const aurora::Status& s)
{
	using namespace aurora;
	Pen p(c);
	art->background(c, art->topBg);
	if (!line.empty())
	{
		const Pal* who = pal(partner);
		art->status(c, s);
		if (who)
		{
			p.box(220, 76, 200, 200, 100, CARD, 4, talking() ? GREEN : ACCENT);
			p.picture(face(who->face, 256), 226, 82, 188, 94);
			art->text(c, art->heavy, who->name, W / 2, 296, 36, INK, 1, W - 60);
		}
		art->text(c, art->bold, talking() ? clockOf(seconds) : ringing() ? "is calling you" : "Calling...", W / 2, 346, 24, talking() ? GREEN : ACCENT, 1);
		art->text(c, art->bold, talking() ? "Headphones sound best     B hang up" : ringing() ? "A answer     B not now" : "B hang up", W / 2, 440, 17, SUB, 1);
		return;
	}
	if (at == Chat || at == Writing || at == Drawing) { drawChat(c); return; }
	art->status(c, s);
	if (at == Far)
	{
		art->text(c, art->heavy, far > 0 ? "Far-away messages are on" : "Messages far away?", W / 2, 66, 36, INK, 1, W - 40);
		const char* const lines[] = { "A friend on another Wi-Fi gets what you write and draw", "through a mailbox on the internet.", "", "It is locked: only your friend's console can open it.",
			"It is deleted once it is there, or after 30 days.", "Your friend has to turn this on, too.", "", "Ask your parents before you turn it on." };
		float y = 134;
		for (const char* l : lines) { if (*l) art->text(c, art->bold, l, W / 2, y, 20, y > 320 ? ACCENT : INK, 1, W - 40); y += *l ? 32 : 16; }
		art->text(c, art->bold, far > 0 ? "A turn off     B back" : "A turn on     B not now", W / 2, 440, 17, SUB, 1);
		return;
	}
	std::string help = "A open     X add     Y call     L remove     R turn off     B back";
	if (at == Adding)
	{
		const bool compare = stage == "compare" || stage == "waiting";
		if (!stage.empty()) { p.box(240, 62, 160, 160, 80, CARD, 3, ACCENT); p.picture(face(looks, 256), 246, 68, 148, 74); art->text(c, art->heavy, other, W / 2, 232, 30, INK, 1, W - 60); }
		else art->text(c, art->heavy, "Add a friend", W / 2, 80, 40, INK, 1);
		if (compare)
		{
			art->text(c, art->heavy, six.substr(0, 3) + " " + six.substr(3), W / 2, 276, 62, ACCENT, 1);
			art->text(c, art->bold, stage == "waiting" ? "Waiting for " + other + " to say yes" : "Is the same number on your friend's console?", W / 2, 368, 20, INK, 1, W - 40);
		}
		else if (stage == "asking") art->text(c, art->bold, "Asking...", W / 2, 300, 24, SUB, 1);
		else if (stage == "friends") art->text(c, art->heavy, "You are friends now!", W / 2, 300, 30, GREEN, 1);
		else if (stage == "failed") art->text(c, art->bold, why, W / 2, 300, 22, INK, 1, W - 60);
		else
		{
			art->text(c, art->bold, "Sit together, on the same Wi-Fi. Your friend opens", W / 2, 168, 20, INK, 1);
			art->text(c, art->bold, "Friends and Add a friend on their console, too.", W / 2, 196, 20, INK, 1);
			art->text(c, art->bold, !left ? "Nobody can see you any more: A looks again" : seen.empty() ? "Looking...  " + clockOf(left) : "Choose who it is", W / 2, 262, 22, ACCENT, 1);
		}
		help = stage == "compare" ? "A yes     B no" : stage.empty() ? "A ask     B back" : stage == "friends" || stage == "failed" ? "A go on" : "B stop";
	}
	else
	{
		const Pal* who = sel && sel <= (int)pals.size() ? &pals[(size_t)sel - 1] : nullptr;
		if (who)
		{
			p.box(210, 66, 220, 220, 110, CARD, 4, who->here ? GREEN : EDGE);
			p.picture(face(who->face, 256), 217, 73, 206, 103);
			art->text(c, art->heavy, who->name, W / 2, 300, 36, INK, 1, W - 60);
			art->text(c, art->bold, who->here ? "Here now" : "Not here now", W / 2, 348, 21, who->here ? GREEN : SUB, 1);
		}
		else
		{
			art->text(c, art->heavy, "Friends", W / 2, 90, 48, INK, 1);
			art->text(c, art->bold, "Write, draw and talk with friends on the same Wi-Fi.", W / 2, 180, 20, INK, 1);
			art->text(c, art->bold, "Only those you both said yes to can reach you.", W / 2, 208, 20, SUB, 1);
			help = "A add a friend     R turn off     B back";
		}
		const std::string state = !running ? "Friends isn't running" : !on ? "Friends is off: R turns it on" : !sys.wifiOn() ? "Wi-Fi is off: friends are found over Wi-Fi" : far == 2 ? "The mailbox for far-away messages doesn't answer" : "";
		if (!state.empty()) art->text(c, art->bold, state, W / 2, 392, 20, ACCENT, 1, W - 40);
	}
	art->text(c, art->bold, message.empty() ? help : message, W / 2, 440, 17, message.empty() ? SUB : ACCENT, 1, W - 30);
}

void Talk::drawBottom(aurora::Canvas& c)
{
	using namespace aurora;
	Pen p(c);
	auto button = [&](const Button& b, const std::string& name, uint32_t col, uint32_t ink)
	{
		p.box(b.x, b.y, b.w, b.h, 24, col, 2, col == CARD ? EDGE : col);
		art->text(c, art->heavy, name, b.x + b.w / 2, b.y + b.h / 2 - 15, 26, ink, 1, b.w - 20);
	};
	if (at == Drawing && line.empty())
	{
		p.box(0, SHEET_H, W, H - SHEET_H, 0, PAPER);
		paper(c, sheet, 0, 0, W);
		p.box(0, SHEET_H, W, 2, 0, EDGE);
		for (int i = 0; i < COLORS_SHOWN; i++)
			p.box(10 + i % 6 * 44, 370 + i / 6 * 54, 38, 46, 12, INKS[i], i == color ? 4 : 1, i == color ? ACCENT : EDGE);
		for (int i = 0; i < 3; i++)
		{
			p.box(282 + i * 50, 370, 44, 46, 12, i == pen ? PICK : CARD, i == pen ? 3 : 1, i == pen ? ACCENT : EDGE);
			const float r = 3 + i * 4;
			p.box(304 + i * 50 - r, 393 - r, 2 * r, 2 * r, r, INK);
		}
		auto small = [&](const char* name, float x, float y, float w, float h, bool strong, bool chosen) {
			p.box(x, y, w, h, 14, strong ? ACCENT : chosen ? PICK : CARD, chosen ? 3 : strong ? 0 : 1, chosen ? ACCENT : EDGE);
			art->text(c, art->heavy, name, x + w / 2, y + h / 2 - 10, 18, strong ? ON_ACCENT : INK, 1, w - 6);
		};
		small("Rubber", 282, 424, 144, 46, false, !color);
		small("Undo", 438, 370, 92, 46, false, false);
		small("Clear", 438, 424, 92, 46, false, false);
		small("Send", 540, 370, 92, 100, true, false);
		return;
	}
	art->background(c, art->bottomBg);
	if (!line.empty())
	{
		if (ringing()) button(CALL[0], "Answer", GREEN, 0xffffffff);
		button(CALL[1], ringing() ? "Not now" : "Hang up", RED, 0xffffffff);
		return;
	}
	if (at == Writing)
	{
		const auto all = keys();
		for (int r = 0; r < (int)all.size(); r++)
			for (int k = 0; k < (int)all[(size_t)r].size(); k++)
			{
				float x, y, w, h;
				keyBox(r, k, x, y, w, h);
				const bool on = r == row && k == col;
				p.box(x, y, w, h, 12, on ? PICK : CARD, on ? 3 : 1, on ? ACCENT : EDGE);
				art->text(c, art->heavy, all[(size_t)r][(size_t)k], x + w / 2, y + 13, r == 4 ? 18 : 24, INK, 1, w - 8);
			}
		p.box(16, 30, W - 32, 60, 14, CARD, 1, EDGE);
		art->text(c, art->heavy, "Back to the chat", W / 2, 48, 20, INK, 1);
		return;
	}
	if (at == Chat)
	{
		for (const Button& b : CHAT)
		{
			const Pal* who = pal(with);
			const bool off = (b.key == Key::Y && !(who && who->here)) || (b.key == Key::Up && scroll + 1 >= (int)notes.size()) || (b.key == Key::Down && !scroll);
			button(b, b.name, CARD, off ? SUB : INK);
		}
		return;
	}
	if (at == Far)
	{
		button(FAR[0], far > 0 ? "Turn off" : FAR[0].name, far > 0 ? CARD : GREEN, far > 0 ? INK : 0xffffffff);
		button(FAR[1], far > 0 ? "Back" : FAR[1].name, CARD, INK);
		return;
	}
	if (at == Adding && !stage.empty())
	{
		if (stage == "compare") { button(YESNO[0], YESNO[0].name, GREEN, 0xffffffff); button(YESNO[1], YESNO[1].name, CARD, INK); }
		else button(YESNO[1], stage == "friends" || stage == "failed" ? "Go on" : "Stop", CARD, INK);
		return;
	}
	const bool list = at == List;
	const int rows = list ? (int)pals.size() + 1 : (int)seen.size();
	for (int i = top; i < rows && i < top + SHOWN; i++)
	{
		const float y = ROW_Y + (i - top) * ROW_STEP;
		const bool on = i == sel;
		p.box(16, y, W - 32, ROW_H, 20, on ? PICK : CARD, on ? 3 : 2, on ? ACCENT : EDGE);
		if (list && !i)
		{
			p.box(28, y + 10, 50, 50, 25, ACCENT);
			p.box(43, y + 33, 20, 4, 2, ON_ACCENT); p.box(51, y + 25, 4, 20, 2, ON_ACCENT);
			art->text(c, art->heavy, "Add a friend", 94, y + 21, 24, INK);
			continue;
		}
		const std::string name = list ? pals[(size_t)i - 1].name : seen[(size_t)i].name;
		p.picture(face(list ? pals[(size_t)i - 1].face : seen[(size_t)i].face, 128), 26, y + 6, 58, 29);
		art->text(c, art->heavy, name, 100, y + 21, 24, INK, 0, 360);
		if (!list) continue;
		const Pal& who = pals[(size_t)i - 1];
		if (who.here) p.box(66, y + 46, 17, 17, 8.5f, GREEN, 3, CARD);
		if (who.fresh)
		{
			const std::string n = who.fresh > 99 ? "99" : std::to_string(who.fresh);
			p.box(W - 82, y + 18, 46, 34, 17, RED);
			art->text(c, art->heavy, n, W - 59, y + 24, 19, 0xffffffff, 1);
		}
	}
	if (list && far >= 0 && on)
	{
		p.box(FAR_LINE.x, FAR_LINE.y, FAR_LINE.w, FAR_LINE.h, 20, CARD, 2, EDGE);
		art->text(c, art->bold, far ? "Far-away messages: on" : "Far-away messages: off", W / 2, FAR_LINE.y + 18, 19, far ? GREEN : SUB, 1);
		return;
	}
	art->text(c, art->bold, list ? (pals.empty() ? "" : std::to_string(pals.size()) + (pals.size() == 1 ? " friend" : " friends")) : "", W / 2, 432, 18, SUB, 1);
}

void Talk::draw(aurora::Canvas& upper, aurora::Canvas& lower, const aurora::Status& s)
{
	// while a line is drawn below, the top screen has nothing new: it is left as it is
	const std::string now = std::to_string(at) + aurora::lookName() + "|" + s.clock + s.date + std::to_string(s.battery) + "," + std::to_string(s.wifi) + (s.charging ? "+" : "") + "|" + message + "|" + std::to_string(scroll);
	if (at != Drawing || now != drawn) drawTop(upper, s);
	drawn = now;
	drawBottom(lower);
}

}
