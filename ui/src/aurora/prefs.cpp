#include "prefs.h"
#include "draw.h"

namespace aurora {
namespace {

const char* const NAMES[] = {"Sleep after", "Closing the lid", "Wi-Fi", "Updates", "Nintendo DS", "Other systems",
	"Look & sound", "Sleep & power", "System", "All settings"};
// the menu's group each tile opens ("": the first two are ours; "*": its grid of groups)
const char* const SECTIONS[] = {"", "", "Network", "Updates", "Nintendo DS", "Other systems", "Look & sound", "Sleep & power", "System", "*"};
const int TILES = 10, SLEEPS[] = {0, 5, 10, 15, 30};

int slot(int i, float& x, float& y, float& w, float& h)	// where item i sits on the bottom screen
{
	if (i < 2) { x = 16; y = 12 + i * 76; w = W - 32; h = 68; return i; }
	int t = i - 2;
	x = 16 + (t % 2) * 308; y = 166 + (t / 2) * 55; w = 300; h = 50;
	return i;
}

int at(float px, float py)
{
	for (int i = 0; i < 2 + TILES; i++)
	{
		float x, y, w, h;
		slot(i, x, y, w, h);
		if (px >= x && px < x + w && py >= y && py < y + h) return i;
	}
	return -1;
}

int percentAt(float x) { return std::max(0, std::min(100, (int)((x - 40) / (W - 80) * 20 + .5f) * 5)); }

}

Prefs::Prefs(const std::string& assets) : art(new Art(assets)) {}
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
	if (which >= 4) return {Change::Open, 0, SECTIONS[which - 2]};
	return {};
}

Change Prefs::key(Key k)
{
	const int n = 2 + TILES;
	if (k == Key::B) return {Change::Close, 0, ""};
	if (k == Key::L || k == Key::R) return slide(0, values.brightness + (k == Key::L ? -5 : 5));
	if (k == Key::Left || k == Key::Right)
	{
		int step = k == Key::Left ? -1 : 1;
		if (sel < 2) return slide(sel, (sel == 0 ? values.brightness : values.volume) + 5 * step);
		if ((sel - 2) % 2 == (k == Key::Left ? 1 : 0)) sel += step;
		return {};
	}
	if (k == Key::Up) sel = sel >= 4 ? sel - 2 : sel >= 2 ? 1 : std::max(0, sel - 1);
	if (k == Key::Down) sel = sel < 2 ? sel + 1 : sel + 2 < n ? sel + 2 : sel;
	if (k == Key::A) return press(sel);
	return {};
}

Change Prefs::touchDown(float x, float y)
{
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
	if (drag >= 0) { drag = -1; return {}; }
	return was >= 2 && at(x, y) == was ? press(was) : Change();
}

void Prefs::drawTop(Canvas& c, const Status& s)
{
	art->background(c, art->topBg);
	art->text(c, art->bold, s.date, 22, 14, 20, SUB);
	art->text(c, art->heavy, s.clock, W / 2, 12, 24, INK, 1);
	if (s.battery >= 0) art->text(c, art->bold, (s.charging ? "+ " : "") + std::to_string(s.battery) + "%", W - 22, 14, 20, SUB, 2);
	art->text(c, art->heavy, "Settings", W / 2, 150, 48, INK, 1);
	std::string what = sel == 0 ? "How bright both screens are" : sel == 1 ? "How loud everything is" :
		sel == 2 ? "Left alone this long, it goes to sleep" : sel == 3 ? "What closing the lid does" :
		sel == 2 + TILES - 1 ? "Every setting there is" : NAMES[sel - 2];
	art->text(c, art->bold, what, W / 2, 232, 22, SUB, 1, W - 60);
	art->text(c, art->bold, s.notice.empty() ? "L / R brightness     A choose     B back" : s.notice, W / 2, 420, 18, SUB, 1, W - 60);
}

void Prefs::drawBottom(Canvas& c)
{
	Pen p(c);
	art->background(c, art->bottomBg);
	for (int i = 0; i < 2 + TILES; i++)
	{
		float x, y, w, h;
		slot(i, x, y, w, h);
		bool on = i == sel;
		p.box(x, y, w, h, 16, on ? 0x44ffd86b : 0x1cffffff, on ? 3 : 2, on ? ACCENT : 0x26ffffff);
		if (i < 2)
		{
			int v = i == 0 ? values.brightness : values.volume;
			art->text(c, art->heavy, i == 0 ? "Brightness" : "Volume", x + 24, y + 8, 20, INK);
			art->text(c, art->bold, v < 0 ? "no sound card" : std::to_string(v) + "%", x + w - 24, y + 8, 20, SUB, 2);
			float bx = 40, bw = W - 80, by = y + 48;
			p.box(bx, by - 5, bw, 10, 5, 0x30ffffff);
			if (v > 0) p.box(bx, by - 5, bw * v / 100, 10, 5, ACCENT);
			if (v >= 0) p.box(bx + bw * v / 100 - 13, by - 13, 26, 26, 13, 0xffffffff);
			continue;
		}
		std::string value;
		if (i == 2) value = values.sleepMinutes ? std::to_string(values.sleepMinutes) + " min" : "Never";
		if (i == 3) value = values.lidSleeps ? "Sleeps" : "Nothing";
		art->text(c, art->heavy, NAMES[i - 2], x + 18, y + 13, 19, INK);
		if (!value.empty()) art->text(c, art->bold, value, x + w - 18, y + 14, 17, SUB, 2);
	}
}

}
