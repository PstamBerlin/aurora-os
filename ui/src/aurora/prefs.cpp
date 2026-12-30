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

// the rows of the pages behind it: a little closer when there are six
float rowStep(int n) { return n > 6 ? 64 : n > 5 ? 74 : 76; }
int rowAt(float px, float py, int n)
{
	if (px < 16 || px >= W - 16) return -1;
	const float step = rowStep(n);
	int i = (int)((py - 24) / step);
	return py >= 24 && i < n && py - 24 - i * step < step - 12 ? i : -1;
}

// the groups of our own Settings: their signs and pages, in the order of the tiles
struct Group { const char* sign; Prefs::Page page; };
const Group GROUPS[] = {{"set-wifi", Prefs::Wireless}, {"set-look", Prefs::Looks}, {"set-sleep", Prefs::Sleeping}, {"set-system", Prefs::System}};

int percentAt(float x) { return std::max(0, std::min(100, (int)((x - 40) / (W - 80) * 20 + .5f) * 5)); }

}

Prefs::Prefs(const std::string& assets, bool own) : art(new Art(assets)), own(own)
{
	if (own) tiles = {{"Wi-Fi and Bluetooth", ""}, {"Look and sound", ""}, {"Sleep and power", ""}, {"System", ""}};
	// (in BananaOS's menu: a tile for each of its groups too, "*": its grid of groups)
	else tiles = {{"Sleep after", ""}, {"Closing the lid", ""}, {"Wi-Fi", ""}, {"Updates", ""}, {"Nintendo DS", "Nintendo DS"},
		{"Other systems", "Other systems"}, {"Look & sound", "Look & sound"}, {"Sleep & power", "Sleep & power"},
		{"System", "System"}, {"All settings", "*"}, {"Turn off", "power"}};
}

// (four big ones, or many small ones)
void Prefs::slotOf(int i, float& x, float& y, float& w, float& h) const
{
	slot(i, x, y, w, h);
	if (!own || i < 2) return;
	y = 172 + (i - 2) / 2 * 152; h = 140;
}

int Prefs::at(float px, float py) const
{
	for (int i = 0; i < count(); i++)
	{
		float x, y, w, h;
		slotOf(i, x, y, w, h);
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

// on to the next choice, round and round
Change Prefs::turn(Change::Type what)
{
	auto next = [](int& v, int n) { return v = (v + 1) % n; };
	switch (what)
	{
	case Change::Sleep:
	{
		int m = SLEEPS[0];
		for (int q : SLEEPS) if (q > values.sleepMinutes) { m = q; break; }
		values.sleepMinutes = m;
		return {what, m, ""};
	}
	case Change::Lid: values.lidSleeps = !values.lidSleeps; return {what, values.lidSleeps, ""};
	case Change::Speed: values.fast = !values.fast; return {what, values.fast, ""};
	case Change::Streak: values.streak = !values.streak; return {what, values.streak, ""};
	case Change::Zone: return {what, next(values.zone, (int)std::size(ZONES)), ""};
	case Change::Sounds: return {what, next(values.sounds, (int)std::size(SOUND_LEVELS)), ""};
	case Change::Music: return {what, next(values.music, (int)std::size(MUSIC)), ""};
	case Change::Look: return {what, next(values.look, (int)std::size(LOOKS)), ""};
	case Change::Layout: return {what, next(values.layout, (int)std::size(LAYOUTS)), ""};
	case Change::Colour: return {what, next(values.colour, (int)std::size(TINTS)), ""};
	case Change::NoWallpaper: values.wallpaper = false; return {what, 0, ""};
	default: return {};
	}
}

Change Prefs::press(int which)
{
	if (which < 2 || which >= count()) return {};
	Page to = Main;
	if (own) to = GROUPS[which - 2].page;
	else if (which == 2) return turn(Change::Sleep);
	else if (which == 3) return turn(Change::Lid);
	else if (which < 6) to = which == 4 ? Wireless : Updates;
	else return {Change::Open, 0, tiles[which - 2].section};
	at_ = to;
	row = 0; armed = -1;
	return {to == Wireless || to == Updates ? Change::Show : Change::None, 0, ""};
}

// one page up: Updates is behind System, Make it yours behind the looks
void Prefs::back()
{
	const bool deep = at_ == Yours;
	at_ = own && at_ == Updates ? System : deep ? Looks : Main;
	row = deep ? 1 : 0; armed = -1;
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
	const char* const more = "\xe2\x80\xba";	// (a page behind it)
	if (at_ == Wireless)
	{
		r.push_back({"Wi-Fi", info.wifiOn ? "On" : "Off", Change::Wifi, !info.wifiOn, ""});
		r.push_back({"Join a network", more, Change::Open, 0, ""});
		if (own) r.push_back({"Bluetooth", more, Change::Open, 2, "Headphones, speakers and controllers"});
		if (own && info.meet >= 0) r.push_back({"Meetwork", more, Change::Open, 6, info.meet ? "It is on: your Starfolk visits others near you" : "Starfolks that visit each other"});
		// (the address a TV's browser opens; value n: what a press makes it)
		r.push_back({"Show on TV", !info.tv ? "Off" : info.connected ? info.ip + ":8585" : "No Wi-Fi", Change::Tv, !info.tv, info.tv ? "Open this address on the TV" : "Your screen in a TV's browser"});
		const std::string& v = info.vpn;
		r.push_back({"Tailscale", v == "off" ? "Off" : v == "missing" ? "Not on the card" : v == "login" ? "Log in" :
			v == "on" ? info.vpnIp : "Starting", Change::Tailscale, v == "off" || v == "missing", "Reach your console from far away"});
	}
	else if (at_ == Looks)
	{
		r.push_back({"Look", LOOKS[values.look].name, Change::Look, 0, "The colours of everything"});
		if (own) r.push_back({"Make it yours", more, Change::Show, 1, "The home screen, your colour, your wallpaper"});
		r.push_back({"Music", MUSIC[values.music].name, Change::Music, 0, "The song that plays in the menu"});
		r.push_back({"Menu sounds", SOUND_LEVELS[values.sounds].name, Change::Sounds, 0, "The clicks, and each game's own little tune"});
		r.push_back({"Play streak", values.streak ? "On" : "Off", Change::Streak, 0, "Counts the days you play. A day off is fine"});
	}
	else if (at_ == Yours)
	{
		r.push_back({"Home screen", LAYOUTS[values.layout].name, Change::Layout, 0, values.layout ? "Big covers in one row" : "Tiles in a grid"});
		r.push_back({"Your colour", TINTS[values.colour].name, Change::Colour, 0, "For everything that is chosen"});
		r.push_back({"Wallpaper", values.wallpaper ? "On" : more, values.wallpaper ? Change::NoWallpaper : Change::Open, 5,
			values.wallpaper ? "A takes it away, the photo stays" : "A photo of yours behind your games"});
		r.push_back({"Quick buttons", more, Change::Open, 4, "The five small buttons by your games"});
	}
	else if (at_ == Sleeping)
	{
		r.push_back({"Sleep after", values.sleepMinutes ? std::to_string(values.sleepMinutes) + " min" : "Never", Change::Sleep, 0, "Left alone this long, it goes to sleep"});
		r.push_back({"Closing the lid", values.lidSleeps ? "Sleeps" : "Nothing", Change::Lid, 0, "What closing the lid does"});
		r.push_back({"Game speed", values.fast ? "Fast" : "Normal", Change::Speed, 0, "Fast uses more battery"});
		r.push_back({"Turn off", more, Change::Open, 3, "Turn off or restart"});
	}
	else if (at_ == System)
	{
		r.push_back({"Updates", more, Change::Show, 0, "You have Starlight " + info.version});
		r.push_back({"Time zone", ZONES[values.zone].name, Change::Zone, 0, "Which clock the menu shows"});
	}
	else
	{
		if (installing()) return r;
		if (!info.install.compare(0, 4, "done")) r.push_back({"Restart now", "", Change::Restart, 0, ""});
		else
		{
			// three fit beside the rest: the last in the list are the newest
			int n = (int)info.packages.size();
			for (int i = std::max(0, n - 3); i < n; i++)
				r.push_back({"Install " + info.packages[i].version, armed == i ? "A again" :
					info.packages[i].old ? "same or older" : "new", Change::Install, i, ""});
			if (!own) r.push_back({"Look online", "", Change::Open, 1, ""});
		}
	}
	r.push_back({"Back", "", Change::Close, 0, ""});
	return r;
}

Change Prefs::choose(int which)
{
	std::vector<Row> r = rows();
	if (which < 0 || which >= (int)r.size()) return {};
	const Row& it = r[which];
	row = which;
	if (it.type == Change::Close) { back(); return {}; }
	static const char* const PAGES[] = {"Network", "Updates", "Bluetooth", "power", "bar", "photos", "meet"};
	if (it.type == Change::Open) return {Change::Open, 0, PAGES[it.n]};
	if (it.type == Change::Show && it.n) { at_ = Yours; row = 0; return {}; }
	if (it.type == Change::Show) { at_ = Updates; row = 0; return {Change::Show, 0, ""}; }
	if (it.type == Change::Wifi) { info.wifiOn = it.n; info.connected = false; return {Change::Wifi, it.n, ""}; }
	if (it.type == Change::Tv || it.type == Change::Tailscale) return {it.type, it.n, ""};
	if (it.type == Change::Install)
	{
		if (armed != it.n) { armed = it.n; return {}; }	// writing a system takes two presses
		armed = -1;
		info.install = "starting";
		return {Change::Install, it.n, ""};
	}
	return it.type == Change::Restart ? Change{Change::Restart, 0, ""} : turn(it.type);
}

Change Prefs::key(Key k)
{
	if (at_ != Main)
	{
		if (installing()) return {};
		int n = (int)rows().size();
		row = std::max(0, std::min(row, n - 1));
		if (k == Key::B) { back(); return {}; }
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
	art->scene(c, "settings", s);
	std::string sign = "settings", title = "Settings", line, more, help;
	const std::vector<Row> all = at_ == Main ? std::vector<Row>() : rows();
	const Row* const it = all.empty() ? nullptr : &all[std::min(row, (int)all.size() - 1)];
	if (at_ == Main)
	{
		const std::string name = sel < 2 ? "" : tiles[sel - 2].name;
		line = sel == 0 ? "How bright both screens are" : sel == 1 ? "How loud everything is" : name;
		if (!own)
		{
			if (sel == 2) line = "Left alone this long, it goes to sleep";
			if (sel == 3) line = "What closing the lid does";
			if (name == "All settings") line = "Every setting there is";
			if (name == "Turn off") line = "Sleep, restart or shut down";
		}
		help = sel < 2 ? "" : "A Open";
	}
	else
	{
		for (const Group& g : GROUPS) if (g.page == (at_ == Yours ? Looks : at_)) sign = g.sign;
		if (it) line = it->about;
		help = it && it->type != Change::Close ? "A Choose" : "A Back";
		title = at_ == Yours ? "Make it yours" : at_ == Looks ? "Look and sound" : at_ == Sleeping ? "Sleep and power" : at_ == System ? "System" : at_ == Wireless ? "Wi-Fi" : "Updates";
		if (at_ == Wireless)
		{
			more = line;
			line = !info.wifiOn ? "Wi-Fi is off" : info.connected ? "Connected to " + info.ssid : "Not connected";
			if (more.empty() && info.wifiOn && info.connected) more = info.ip;
		}
		if (at_ == Updates)
		{
			sign = "set-system";
			const std::string& in = info.install;
			line = installing() ? "Installing the update" : !in.compare(0, 4, "done") ? "Update ready" :
				!in.compare(0, 6, "failed") ? "The update failed" : "You have Starlight " + info.version;
			more = installing() ? "Don't turn it off. This takes a minute or two." : !in.compare(0, 4, "done") ?
				"Restart to use it" : !in.compare(0, 6, "failed") ? in.substr(std::min<size_t>(8, in.size())) :
				info.packages.empty() ? "No update file on the card" : "";
			if (installing()) help.clear();
		}
	}
	// Tailscale's login: a link for a phone or a computer, nothing is typed here (it has the picture's place)
	if (at_ == Wireless && info.vpn == "login")
	{
		art->text(c, art->bold, "Tailscale: open this link on your phone", W / 2, 118, 20, SUB, 1, W - 40);
		art->text(c, art->heavy, info.vpnUrl.compare(0, 8, "https://") ? info.vpnUrl : info.vpnUrl.substr(8), W / 2, 152, 24, INK, 1, W - 30);
	}
	else art->show(c, sign, W / 2, 158, at_ == Main ? 220 : 150);
	art->text(c, art->heavy, title, W / 2, 272, 42, INK, 1);
	art->text(c, art->bold, line, W / 2, 336, 22, INK, 1, W - 60);
	art->text(c, art->bold, more, W / 2, 370, 18, SUB, 1, W - 40);
	if (!s.notice.empty()) art->news(c, s.notice);
	else art->hints(c, help);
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
			const float step = rowStep((int)r.size()), y = 24 + i * step;
			bool on = i == std::min(row, (int)r.size() - 1);
			p.box(16, y, W - 32, step - 12, 16, on ? PICK : CARD, on ? 3 : 2, on ? ACCENT : EDGE);
			const float mid = y + (step - 12) / 2;
			art->text(c, art->heavy, r[i].label, 40, mid - 14, 21, INK, 0, W - 220);
			const bool page = (unsigned char)r[i].value[0] == 0xe2;
			if (r[i].type == Change::Colour)
			{
				const float wide_ = art->width(art->bold, r[i].value, (int)(18 * c.w / W + .5f)) * W / c.w;
				p.box(W - 40 - wide_ - 34, mid - 12, 24, 24, 12, ACCENT);
			}
			art->text(c, page ? art->heavy : art->bold, r[i].value, W - 40, mid - (page ? 21 : 13), page ? 28 : 18, SUB, 2);
		}
		return;
	}
	for (int i = 0; i < count(); i++)
	{
		float x, y, w, h;
		slotOf(i, x, y, w, h);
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
		if (own)
		{
			signs.resize(std::size(GROUPS));
			Sprite& one = signs[i - 2];
			const float k = c.w / W;
			const int px = (int)(70 * k + .5f);
			if (one.w != px) one = resized(image(art->dir + "/home/" + GROUPS[i - 2].sign + ".png"), px, px);
			if (one.w > 0) blit(c, one, (int)((x + w / 2) * k) - px / 2, (int)((y + 18) * k));
			art->text(c, art->heavy, tiles[i - 2].name, x + w / 2, y + 98, 19, INK, 1, w - 20);
			continue;
		}
		std::string value;
		if (i == 2) value = values.sleepMinutes ? std::to_string(values.sleepMinutes) + " min" : "Never";
		if (i == 3) value = values.lidSleeps ? "Sleeps" : "Nothing";
		art->text(c, art->heavy, tiles[i - 2].name, x + 18, y + 11, 19, INK);
		if (!value.empty()) art->text(c, art->bold, value, x + w - 18, y + 12, 17, SUB, 2);
	}
}

}
