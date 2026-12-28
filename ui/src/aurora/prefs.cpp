#include "prefs.h"
#include "draw.h"

namespace aurora {
namespace {

const int SLEEPS[] = {0, 5, 10, 15, 30};

int slot(int i, float& x, float& y, float& w, float& h)	// where item i sits on the bottom screen
{
	if (i < 2) { x = 16; y = 12 + i * 76; w = W - 32; h = 68; return i; }
	int t = i - 2;
	x = 16 + (t % 2) * 308; y = 164 + (t / 2) * 52; w = 300; h = 46;
	return i;
}

// the rows of the Wi-Fi and Updates pages
int rowAt(float px, float py, int n)
{
	if (px < 16 || px >= W - 16) return -1;
	int i = (int)((py - 24) / 76);
	return py >= 24 && i < n && py - 24 - i * 76 < 64 ? i : -1;
}

int percentAt(float x) { return std::max(0, std::min(100, (int)((x - 40) / (W - 80) * 20 + .5f) * 5)); }

}

Prefs::Prefs(const std::string& assets, bool own) : art(new Art(assets)), own(own)
{
	if (own) tiles = {{"Sleep after", ""}, {"Closing the lid", ""}, {"Wi-Fi", ""}, {"Updates", ""}, {"Game speed", ""}, {"Bluetooth", "Bluetooth"}, {"Turn off", "power"}, {"Time zone", ""}, {"Menu sounds", ""}, {"Music", ""}, {"Look", ""}, {"Play streak", ""}};
	// (in BananaOS's menu: a tile for each of its groups too, "*": its grid of groups)
	else tiles = {{"Sleep after", ""}, {"Closing the lid", ""}, {"Wi-Fi", ""}, {"Updates", ""}, {"Nintendo DS", "Nintendo DS"},
		{"Other systems", "Other systems"}, {"Look & sound", "Look & sound"}, {"Sleep & power", "Sleep & power"},
		{"System", "System"}, {"All settings", "*"}, {"Turn off", "power"}};
}

int Prefs::at(float px, float py) const
{
	for (int i = 0; i < count(); i++)
	{
		float x, y, w, h;
		slot(i, x, y, w, h);
		if (px >= x && px < x + w && py >= y && py < y + h) return i;
	}
	return -1;
}
Prefs::~Prefs() = default;

Change Prefs::slide(int which, int percent)
{
	int& v = which == 0 ? values.brightness : values.volume;
	if (v < 0) return {};
	// (brightness never to black: nothing would be left to turn it up by)
	percent = std::max(which == 0 ? 5 : 0, std::min(100, percent));
	if (percent == v) return {};
	v = percent;
	return {which == 0 ? Change::Brightness : Change::Volume, v, ""};
}

Change Prefs::press(int which)
{
	if (which == 2)
	{
		int next = SLEEPS[0];
		for (int m : SLEEPS) if (m > values.sleepMinutes) { next = m; break; }
		values.sleepMinutes = next;
		return {Change::Sleep, next, ""};
	}
	if (which == 3) { values.lidSleeps = !values.lidSleeps; return {Change::Lid, values.lidSleeps, ""}; }
	if (which == 4 || which == 5)
	{
		at_ = which == 4 ? Wireless : Updates;
		row = 0; armed = -1;
		return {Change::Show, 0, ""};
	}
	if (which >= 2 && which < count())
	{
		const Tile& t = tiles[which - 2];
		if (t.section[0]) return {Change::Open, 0, t.section};
		if (own && which == 9) { values.zone = (values.zone + 1) % (int)std::size(ZONES); return {Change::Zone, values.zone, ""}; }
		if (own && which == 10) { values.sounds = (values.sounds + 1) % (int)std::size(SOUND_LEVELS); return {Change::Sounds, values.sounds, ""}; }
		if (own && which == 11) { values.music = (values.music + 1) % (int)std::size(MUSIC); return {Change::Music, values.music, ""}; }
		if (own && which == 12) { values.look = (values.look + 1) % (int)std::size(LOOKS); return {Change::Look, values.look, ""}; }
		if (own && which == 13) { values.streak = !values.streak; return {Change::Streak, values.streak, ""}; }
		if (which == 6) { values.fast = !values.fast; return {Change::Speed, values.fast, ""}; }
	}
	return {};
}

bool Prefs::installing() const
{
	const std::string& s = info.install;
	return !s.empty() && s.compare(0, 4, "done") && s.compare(0, 6, "failed");
}

// (the last row always goes back; Change::Close stands for it)
std::vector<Prefs::Row> Prefs::rows() const
{
	std::vector<Row> r;
	if (at_ == Wireless)
	{
		r.push_back({"Wi-Fi", info.wifiOn ? "On" : "Off", Change::Wifi, !info.wifiOn});
		r.push_back({"Join a network", "", Change::Open, 0});
		// (the address a TV's browser opens; value n: what a press makes it)
		r.push_back({"Show on TV", !info.tv ? "Off" : info.connected ? info.ip + ":8585" : "No Wi-Fi", Change::Tv, !info.tv});
		const std::string& v = info.vpn;
		r.push_back({"Tailscale", v == "off" ? "Off" : v == "missing" ? "Not on the card" : v == "login" ? "Log in" :
			v == "on" ? info.vpnIp : "Starting", Change::Tailscale, v == "off" || v == "missing"});
	}
	else
	{
		if (installing()) return r;
		if (!info.install.compare(0, 4, "done")) r.push_back({"Restart now", "", Change::Restart, 0});
		else
		{
			// three fit beside the rest: the last in the list are the newest
			int n = (int)info.packages.size();
			for (int i = std::max(0, n - 3); i < n; i++)
				r.push_back({"Install " + info.packages[i].version, armed == i ? "A again" :
					info.packages[i].old ? "same or older" : "new", Change::Install, i});
			if (!own) r.push_back({"Look online", "", Change::Open, 1});
		}
	}
	r.push_back({"Back", "", Change::Close, 0});
	return r;
}

Change Prefs::choose(int which)
{
	std::vector<Row> r = rows();
	if (which < 0 || which >= (int)r.size()) return {};
	const Row& it = r[which];
	row = which;
	if (it.type == Change::Close) { at_ = Main; armed = -1; return {}; }
	if (it.type == Change::Open) return {Change::Open, 0, it.n ? "Updates" : "Network"};
	if (it.type == Change::Wifi) { info.wifiOn = it.n; info.connected = false; return {Change::Wifi, it.n, ""}; }
	if (it.type == Change::Tv || it.type == Change::Tailscale) return {it.type, it.n, ""};
	if (it.type == Change::Install)
	{
		if (armed != it.n) { armed = it.n; return {}; }	// writing a system takes two presses
		armed = -1;
		info.install = "starting";
		return {Change::Install, it.n, ""};
	}
	return {it.type, 0, ""};
}

Change Prefs::key(Key k)
{
	if (at_ != Main)
	{
		if (installing()) return {};
		int n = (int)rows().size();
		row = std::max(0, std::min(row, n - 1));
		if (k == Key::B) { at_ = Main; armed = -1; }
		if (k == Key::Up || k == Key::Down) { row = std::max(0, std::min(n - 1, row + (k == Key::Up ? -1 : 1))); armed = -1; }
		return k == Key::A ? choose(row) : Change();
	}
	const int n = count();
	if (k == Key::B) return {Change::Close, 0, ""};
	if (k == Key::Y) return {Change::Open, 0, "power"};	// as in the menu's own: Sleep, Restart, Shut down
	if (k == Key::L || k == Key::R) return slide(0, values.brightness + (k == Key::L ? -5 : 5));
	if (k == Key::Left || k == Key::Right)
	{
		int step = k == Key::Left ? -1 : 1;
		if (sel < 2) return slide(sel, (sel == 0 ? values.brightness : values.volume) + 5 * step);
		if ((sel - 2) % 2 == (k == Key::Left ? 1 : 0) && sel + step < n) sel += step;
		return {};
	}
	if (k == Key::Up) sel = sel >= 4 ? sel - 2 : sel >= 2 ? 1 : std::max(0, sel - 1);
	// (over a last row with one tile, the right side goes down to it too)
	if (k == Key::Down) sel = sel < 2 ? sel + 1 : sel + 2 < n ? sel + 2 : sel % 2 && sel + 1 < n ? n - 1 : sel;
	if (k == Key::A) return press(sel);
	return {};
}

Change Prefs::touchDown(float x, float y)
{
	if (at_ != Main)
	{
		drag = -1;
		pressed = rowAt(x, y, (int)rows().size());
		if (pressed >= 0) row = pressed;
		return {};
	}
	pressed = at(x, y);
	drag = pressed >= 0 && pressed < 2 ? pressed : -1;
	if (pressed >= 0) sel = pressed;
	return drag >= 0 ? slide(drag, percentAt(x)) : Change();
}

Change Prefs::touchMove(float x, float)
{
	return drag >= 0 ? slide(drag, percentAt(x)) : Change();
}

Change Prefs::touchUp(float x, float y)
{
	int was = pressed;
	pressed = -1;
	if (at_ != Main) return was >= 0 && rowAt(x, y, (int)rows().size()) == was ? choose(was) : Change();
	if (drag >= 0) { drag = -1; return {}; }
	return was >= 2 && at(x, y) == was ? press(was) : Change();
}

void Prefs::drawTop(Canvas& c, const Status& s)
{
	art->background(c, art->topBg);
	art->status(c, s);
	if (at_ != Main)
	{
		std::string line, more;
		if (at_ == Wireless)
		{
			line = !info.wifiOn ? "Wi-Fi is off" : info.connected ? "Connected to " + info.ssid : "Not connected";
			more = info.wifiOn && info.connected ? info.ip : "";
		}
		else
		{
			const std::string& in = info.install;
			line = installing() ? "Installing the update" : !in.compare(0, 4, "done") ? "Update ready" :
				!in.compare(0, 6, "failed") ? "The update failed" : "You have Starlight " + info.version;
			more = installing() ? "Don't turn it off. This takes a minute or two." : !in.compare(0, 4, "done") ?
				"Restart to use it" : !in.compare(0, 6, "failed") ? in.substr(std::min<size_t>(8, in.size())) :
				info.packages.empty() ? "No update file on the card" : "";
		}
		art->text(c, art->heavy, at_ == Wireless ? "Wi-Fi" : "Updates", W / 2, 110, 48, INK, 1);
		art->text(c, art->heavy, line, W / 2, 206, 28, INK, 1, W - 60);
		art->text(c, art->bold, more, W / 2, 252, 20, SUB, 1, W - 40);
		// Tailscale's login: a link for a phone or a computer, nothing is typed here
		if (at_ == Wireless && info.vpn == "login")
		{
			art->text(c, art->bold, "Tailscale: open this link on your phone", W / 2, 300, 18, SUB, 1, W - 40);
			art->text(c, art->heavy, info.vpnUrl.compare(0, 8, "https://") ? info.vpnUrl : info.vpnUrl.substr(8), W / 2, 328, 22, INK, 1, W - 30);
		}
		else if (at_ == Wireless && info.vpn == "on")
			art->text(c, art->bold, "Tailscale: aurora-ds, " + info.vpnIp, W / 2, 300, 18, SUB, 1, W - 40);
		art->text(c, art->bold, !s.notice.empty() ? s.notice : installing() ? "" : "A choose     B back", W / 2, 420, 18, SUB, 1, W - 60);
		return;
	}
	art->text(c, art->heavy, "Settings", W / 2, 150, 48, INK, 1);
	const std::string name = sel < 2 ? "" : tiles[sel - 2].name;
	std::string what = sel == 0 ? "How bright both screens are" : sel == 1 ? "How loud everything is" :
		sel == 2 ? "Left alone this long, it goes to sleep" : sel == 3 ? "What closing the lid does" :
		name == "Game speed" ? "Fast: games run at full power and use more battery" :
		name == "Time zone" ? "Which clock the menu shows" : name == "Menu sounds" ? "The clicks, and each game's own little tune" :
		name == "Music" ? "The song that plays in the menu" :
		name == "Play streak" ? "Counts the days you play. A day off is fine" :
		name == "Look" ? "The colours of everything" :
		name == "All settings" ? "Every setting there is" : name == "Turn off" ? (own ? "Turn off or restart" : "Sleep, restart or shut down") : name;
	art->text(c, art->bold, what, W / 2, 232, 22, SUB, 1, W - 60);
	art->text(c, art->bold, s.notice.empty() ? "L / R brightness     A choose     B back     Y power" : s.notice, W / 2, 420, 18, SUB, 1, W - 60);
}

void Prefs::drawBottom(Canvas& c)
{
	Pen p(c);
	art->background(c, art->bottomBg);
	if (at_ != Main)
	{
		if (installing())
		{
			// "writing 42%"; checking what was written comes after
			const std::string& in = info.install;
			int pct = !in.compare(0, 8, "writing ") ? std::min(100, std::max(0, atoi(in.c_str() + 8))) : in == "verifying" ? 100 : 0;
			art->text(c, art->heavy, in == "verifying" ? "Checking it" : std::to_string(pct) + "%", W / 2, 160, 48, INK, 1);
			p.box(60, 260, W - 120, 16, 8, TRACK);
			if (pct > 0) p.box(60, 260, (W - 120) * pct / 100.f, 16, 8, ACCENT);
			return;
		}
		std::vector<Row> r = rows();
		for (int i = 0; i < (int)r.size(); i++)
		{
			float y = 24 + i * 76;
			bool on = i == std::min(row, (int)r.size() - 1);
			p.box(16, y, W - 32, 64, 16, on ? PICK : CARD, on ? 3 : 2, on ? ACCENT : EDGE);
			art->text(c, art->heavy, r[i].label, 40, y + 18, 21, INK, 0, W - 220);
			art->text(c, art->bold, r[i].value, W - 40, y + 19, 18, SUB, 2);
		}
		return;
	}
	for (int i = 0; i < count(); i++)
	{
		float x, y, w, h;
		slot(i, x, y, w, h);
		bool on = i == sel;
		p.box(x, y, w, h, 16, on ? PICK : CARD, on ? 3 : 2, on ? ACCENT : EDGE);
		if (i < 2)
		{
			int v = i == 0 ? values.brightness : values.volume;
			art->text(c, art->heavy, i == 0 ? "Brightness" : "Volume", x + 24, y + 8, 20, INK);
			art->text(c, art->bold, v < 0 ? "no sound card" : std::to_string(v) + "%", x + w - 24, y + 8, 20, SUB, 2);
			float bx = 40, bw = W - 80, by = y + 48;
			p.box(bx, by - 5, bw, 10, 5, TRACK);
			if (v > 0) p.box(bx, by - 5, bw * v / 100, 10, 5, ACCENT);
			if (v >= 0) p.box(bx + bw * v / 100 - 13, by - 13, 26, 26, 13, 0xffffffff, 3, ACCENT);
			continue;
		}
		std::string value;
		if (i == 2) value = values.sleepMinutes ? std::to_string(values.sleepMinutes) + " min" : "Never";
		if (i == 3) value = values.lidSleeps ? "Sleeps" : "Nothing";
		if (own && i == 6) value = values.fast ? "Fast" : "Normal";
		if (own && i == 9) value = ZONES[values.zone].name;
		if (own && i == 10) value = SOUND_LEVELS[values.sounds].name;
		if (own && i == 11) value = MUSIC[values.music].name;
		if (own && i == 12) value = LOOKS[values.look].name;
		if (own && i == 13) value = values.streak ? "On" : "Off";
		art->text(c, art->heavy, tiles[i - 2].name, x + 18, y + 11, 19, INK);
		if (!value.empty()) art->text(c, art->bold, value, x + w - 18, y + 12, 17, SUB, 2);
	}
}

}
