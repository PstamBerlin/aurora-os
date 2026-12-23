#include "pages.h"
#include <algorithm>
#include <cctype>
#include "../aurora/draw.h"

namespace menu {

using aurora::Key;
using aurora::Pen;

namespace {
const int SHOWN = 6;
const float LIST_Y = 12, LIST_STEP = 70, LIST_H = 62, KEY_Y = 130, KEY_STEP = 62, KEY_H = 54;

void head(aurora::Art& art, aurora::Canvas& c, const aurora::Status& s)
{
	art.background(c, art.topBg);
	art.text(c, art.bold, s.date, 22, 14, 20, aurora::SUB);
	art.text(c, art.heavy, s.clock, aurora::W / 2, 12, 24, aurora::INK, 1);
	if (s.battery >= 0) art.text(c, art.bold, (s.charging ? "+ " : "") + std::to_string(s.battery) + "%", aurora::W - 22, 14, 20, aurora::SUB, 2);
}
}

Wifi::Wifi(System& sys, const std::string& assets) : sys(sys), art(new aurora::Art(assets)) {}
Wifi::~Wifi() = default;

void Wifi::open()
{
	keyboard = false;
	sel = top = 0;
	message.clear();
	connected.clear();
	nextState = 0;
	rescan();
}

void Wifi::rescan()
{
	if (!sys.wifiOn()) { message = "Wi-Fi is off: switch it on first"; list.clear(); return; }
	if (scan.start({ sys.tool("wifi"), "scan" })) message = "Looking for networks...";
}

bool Wifi::tick(double now)
{
	bool changed = false;
	if (scan.poll())
	{
		list = parseScan(scan.output());
		const std::vector<std::string> saved = sys.savedNetworks();
		for (Network& n : list) n.saved = std::find(saved.begin(), saved.end(), n.ssid) != saved.end();
		sel = std::min(sel, std::max(0, (int)list.size() - 1));
		message = list.empty() ? "No networks found. Y looks again" : "";
		changed = true;
	}
	if (join.poll())
	{
		message = join.ok() ? "Connecting to " + joining + "..." : "That didn't work";
		changed = true;
	}
	if (state.poll())
	{
		std::string line, ssid;
		bool up = false;
		for (size_t at = 0; at < state.output().size();)
		{
			size_t end = state.output().find('\n', at);
			if (end == std::string::npos) end = state.output().size();
			line = state.output().substr(at, end - at);
			at = end + 1;
			if (line.compare(0, 5, "ssid=") == 0) ssid = line.substr(5);
			if (line == "wpa_state=COMPLETED") up = true;
		}
		const std::string is = up ? ssid : "";
		if (is != connected) { connected = is; changed = true; }
		if (!connected.empty() && connected == joining) { message = "Connected"; joining.clear(); changed = true; }
	}
	if (now >= nextState && !join.running()) { nextState = now + 2; state.start({ sys.tool("wifi"), "status" }); }
	return changed;
}

void Wifi::connect()
{
	const Network& n = list[sel];
	joining = n.ssid;
	// a saved one as it is, unless a password was just typed
	const bool written = text.empty() && n.saved ? sys.prefer(n.ssid) : sys.remember(n, text);
	text.clear();
	keyboard = false;
	if (!written) { message = "The network couldn't be saved"; return; }
	join.start({ sys.tool("wifi"), "restart" });
	message = "Connecting to " + joining + "...";
}

void Wifi::choose()
{
	if (sel >= (int)list.size()) return;
	const Network& n = list[sel];
	text.clear();
	if (n.unsupported) { message = "This kind of network isn't supported"; return; }
	if (n.secured && !n.saved) { keyboard = true; row = 1; col = 0; shift = symbols = false; message.clear(); return; }
	connect();
}

std::vector<std::vector<std::string>> Wifi::keys() const
{
	std::vector<std::vector<std::string>> k;
	const std::vector<std::string> rows = symbols ?
		std::vector<std::string>{ "!@#$%^&*()", "-_=+[]{}<>", ";:'\",.?/\\|", "`~" } :
		std::vector<std::string>{ "1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm" };
	for (const std::string& r : rows)
	{
		std::vector<std::string> out;
		for (char c : r) out.push_back(std::string(1, shift ? (char)toupper((unsigned char)c) : c));
		k.push_back(out);
	}
	k.push_back({ shift ? "abc" : "ABC", symbols ? "123" : "#+=", "Space", "Delete", "Join" });
	return k;
}

void Wifi::keyBox(int r, int c, float& x, float& y, float& w, float& h) const
{
	const int n = (int)keys()[r].size();
	w = r == 4 ? 120 : 58;
	const float step = w + 4;
	x = (aurora::W - (n * step - 4)) / 2 + c * step;
	y = KEY_Y + r * KEY_STEP;
	h = KEY_H;
}

void Wifi::press()
{
	const std::string k = keys()[row][col];
	if (row < 4) { if (text.size() < 63) text += k; return; }
	if (col == 0) shift = !shift;
	else if (col == 1) { symbols = !symbols; }
	else if (col == 2) { if (text.size() < 63) text += ' '; }
	else if (col == 3) { if (!text.empty()) text.pop_back(); }
	else start();
}

void Wifi::start()
{
	if (!keyboard) return;
	if (!passwordOk(text)) { message = "A password has 8 to 63 letters"; return; }
	connect();
}

bool Wifi::key(Key k)
{
	if (keyboard)
	{
		const auto all = keys();
		if (k == Key::Up) row = (row + 4) % 5;
		if (k == Key::Down) row = (row + 1) % 5;
		const int n = (int)keys()[row].size();
		col = std::min(col, n - 1);
		if (k == Key::Left) col = (col + n - 1) % n;
		if (k == Key::Right) col = (col + 1) % n;
		if (k == Key::A) press();
		if (k == Key::Y) shift = !shift;
		if (k == Key::B) { if (text.empty()) { keyboard = false; message.clear(); } else text.pop_back(); }
		if (keyboard) col = std::min(col, (int)keys()[row].size() - 1);
		return true;
	}
	if (k == Key::B) return false;
	if (k == Key::Up && sel > 0) sel--;
	if (k == Key::Down && sel + 1 < (int)list.size()) sel++;
	if (k == Key::Y) rescan();
	if (k == Key::A) choose();
	top = std::max(sel - SHOWN + 1, std::min(top, sel));
	return true;
}

void Wifi::tap(float x, float y)
{
	if (keyboard)
	{
		const auto all = keys();
		for (int r = 0; r < (int)all.size(); r++)
			for (int c = 0; c < (int)all[r].size(); c++)
			{
				float bx, by, w, h;
				keyBox(r, c, bx, by, w, h);
				if (x >= bx && x < bx + w && y >= by && y < by + h) { row = r; col = c; press(); return; }
			}
		return;
	}
	const int i = y >= LIST_Y && y < LIST_Y + SHOWN * LIST_STEP ? top + (int)((y - LIST_Y) / LIST_STEP) : -1;
	if (i < 0 || i >= (int)list.size()) return;
	// the first tap chooses, the next one joins
	if (i != sel) sel = i;
	else choose();
}

void Wifi::draw(aurora::Canvas& upper, aurora::Canvas& lower, const aurora::Status& s)
{
	using namespace aurora;
	head(*art, upper, s);
	art->text(upper, art->heavy, "Wi-Fi", W / 2, 90, 48, INK, 1);
	art->text(upper, art->heavy, connected.empty() ? "Not connected" : "Connected to " + connected, W / 2, 180, 26, INK, 1, W - 60);
	art->text(upper, art->bold, message, W / 2, 240, 20, SUB, 1, W - 40);
	if (keyboard)
	{
		art->text(upper, art->bold, "Password for " + list[sel].ssid, W / 2, 300, 20, SUB, 1, W - 40);
		art->text(upper, art->heavy, text.empty() ? "-" : text, W / 2, 336, 28, ACCENT, 1, W - 30);
		art->text(upper, art->bold, "A type     B delete     Y capitals     START join", W / 2, 430, 18, SUB, 1);
	}
	else art->text(upper, art->bold, "A join     Y look again     B back", W / 2, 430, 18, SUB, 1);

	Pen p(lower);
	art->background(lower, art->bottomBg);
	if (keyboard)
	{
		const auto all = keys();
		for (int r = 0; r < (int)all.size(); r++)
			for (int c = 0; c < (int)all[r].size(); c++)
			{
				float x, y, w, h;
				keyBox(r, c, x, y, w, h);
				const bool on = r == row && c == col;
				p.box(x, y, w, h, 12, on ? 0x55ffd86b : 0x24ffffff, on ? 3 : 1, on ? ACCENT : 0x26ffffff);
				art->text(lower, art->heavy, all[r][c], x + w / 2, y + 13, r == 4 ? 20 : 24, INK, 1);
			}
		return;
	}
	for (int i = top; i < (int)list.size() && i < top + SHOWN; i++)
	{
		const Network& n = list[i];
		const float y = LIST_Y + (i - top) * LIST_STEP;
		const bool on = i == sel;
		p.box(16, y, W - 32, LIST_H, 16, on ? 0x44ffd86b : 0x1cffffff, on ? 3 : 2, on ? ACCENT : 0x26ffffff);
		art->text(lower, art->heavy, n.ssid, 40, y + 17, 21, INK, 0, W - 250);
		const std::string what = n.ssid == connected ? "Connected" : n.saved ? "Saved" : n.secured ? "Password" : n.unsupported ? "Not supported" : "Open";
		art->text(lower, art->bold, what, W - 90, y + 18, 17, SUB, 2);
		const int bars = n.dbm >= -55 ? 3 : n.dbm >= -67 ? 2 : n.dbm >= -78 ? 1 : 0;
		for (int b = 0; b < 3; b++) p.box(W - 72 + b * 14, y + 36 - b * 8, 9, 8 + b * 8, 3, b < bars ? INK : 0x30ffffff);
	}
}

}
