#include "menu.h"
#include <map>
#include "../aurora/draw.h"
#include "../../pause/aurora_glass.h"

namespace play {

using namespace aurora;

struct Menu::Pics
{
	std::string dir;
	std::map<std::pair<std::string, int>, Sprite> kept;
	const Sprite& get(const std::string& name, int size)
	{
		Sprite& p = kept[{ name, size }];
		if (p.empty()) p = resized(image(dir + "/pause/" + name + ".png"), size, size);
		return p;
	}
};

static const char* const NAMES[6] = { "Continue", "Save", "Load", "Quick settings", "Start again", "Quit" };
static const char* const ICONS[6] = { "play", "save", "load", "quick", "restart", "quit" };
static const int BRIGHTNESS = 6, ROWS = 4;	// the main page's last row; the quick settings'

Menu::Menu(const std::string& assets, int w, int h) : art(new Art(assets)), pics(new Pics), W(w), H(h), s(w / 640.f), game(w, h), top(w, h), low(w, h)
{
	pics->dir = assets;
	slots.resize(SLOTS);
	shown[0] = &top.page; shown[1] = &low.page;
}
Menu::~Menu() {}

int Menu::newest() const
{
	int n = -1;
	for (int i = 0; i < SLOTS; i++) if (slots[i].used && (n < 0 || slots[i].time > slots[n].time)) n = i;
	return n;
}

void Menu::part(Screen& on, float x, float y, float w, float h, bool side) { on.parts.push_back({ { S(x), S(y), S(w), S(h) }, side }); }

void Menu::open(const Canvas& picture, long long now)
{
	game = picture;
	aurora_use(lookName().c_str());
	for (Screen* on : { &top, &low }) au_glass(on->paper.px.data(), W, H, game.px.data(), W, H);
	for (Screen* on : { &top, &low }) for (uint32_t& p : on->paper.px) p |= 0xff000000u;
	Pen p(low.paper);
	for (float y = 6; y < 480; y += 12) for (float x = 6; x < 640; x += 12) p.box(x - 1.5f, y - 1.5f, 3, 3, 1.5f, faded(DOT, .45f));
	picked = 0; line.clear(); work.clear();
	const int n = newest();
	slot = n < 0 ? 0 : n;
	page = before = Main;
	top.move = low.move = Open;
	top.t0 = low.t0 = now;
	fresh = dirty = true;
}

void Menu::go(Page to, Move how, long long now)
{
	if (how == Asked) low.under = low.page;
	before = page; page = to;
	if (how != Asked && !(before == Ask && how == Still))
	{
		line.clear();
		// (the upper screen changes only between the slots and the rest)
		if (to == Slots || before == Slots || (before == Ask && asked.type == Want::Save)) { top.move = how; top.t0 = now; }
	}
	low.move = how; low.t0 = now;
	fresh = dirty = true;
}

void Menu::main(long long now) { go(Main, Back, now); }
void Menu::say(const std::string& t) { line = t; page = page == Busy || page == Ask ? before : page; low.move = top.move = Still; dirty = fresh = true; }
void Menu::busy(const std::string& t)
{
	if (page == Ask) page = before;
	before = page; page = Busy; work = t;
	low.move = top.move = Still;
	dirty = true;
}

/* ---------- drawing ---------- */
void Menu::pane(Canvas& c, float x, float y, float w, float h, float r, bool pick)
{
	Pen(c).box(x, y, w, h, r, pick ? faded(PICK, .92f) : faded(CARD, AU_PANE + .06f), pick ? 4 : 2, pick ? ACCENT : faded(EDGE, .85f));
	if (pick) chosen = { S(x), S(y), S(w), S(h) };
}

void Menu::icon(Canvas& c, const char* name, float cx, float cy, float size)
{
	const Sprite& p = pics->get(name, S(size));
	blit(c, p, S(cx) - p.w / 2, S(cy) - p.h / 2);
}

void Menu::header(const std::string& name, const std::string& right, bool back)
{
	Canvas& c = low.page;
	float x = 24;
	spots.push_back(back ? Box{ 0, 0, S(170), S(52) } : Box());
	if (back) { Pen(c).box(x, 13, 28, 28, 14, ACCENT); art->text(c, art->heavy, "B", x + 14, 16.5f, 17.5f, ON_ACCENT, 1); x += 40; }
	art->text(c, art->heavy, name, x, 11, 24, INK);
	art->text(c, art->bold, right, 616, 16, 17, INK, 2, 592 - x - art->width(art->heavy, name, S(24)) / s - 24);
	part(low, 0, 0, 640, 52);
}

void Menu::level(int i, float y, const char* name, const char* pic, int percent, bool pick)
{
	Canvas& c = low.page;
	Pen p(c);
	pane(c, 22, y, 596, 50, 16, pick);
	icon(c, pic, 54, y + 25, 34);
	art->text(c, art->heavy, name, 84, y + 13, 19, INK);
	art->text(c, art->bold, percent < 0 ? "None" : std::to_string(percent) + "%", 598, y + 14, 17, pick ? INK : SUB, 2);
	bar[i] = percent < 0 ? Box() : Box{ S(222), S(y), S(304), S(50) };
	part(low, 22, y, 596, 50);
	if (percent < 0) return;
	const float a = 222, w = 304, k = a + w * percent / 100;
	p.box(a, y + 21, w, 8, 4, TRACK);
	p.box(a, y + 21, std::max(8.f, k - a), 8, 4, ACCENT);
	p.box(k - 10, y + 15, 20, 20, 10, 0xffffffff, 3, ACCENT);
}

void Menu::fact(Canvas& c, float x, float y, const std::string& what, const std::string& value)
{
	const float a = art->width(art->bold, what, S(16)) / s, b = art->width(art->heavy, value, S(16)) / s, w = a + b + 38;
	pane(c, x, y, w, 34, 17, false);
	art->text(c, art->bold, what, x + 15, y + 6, 16, SUB);
	art->text(c, art->heavy, value, x + w - 15, y + 6, 16, INK, 2);
}

// a picture at any size with round corners
static void framed(Canvas& c, const Picture& p, int x0, int y0, int w, int h, float r)
{
	const Sprite sized = resized(p, w, h);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			if (x0 + x >= 0 && y0 + y >= 0 && x0 + x < c.w && y0 + y < c.h)
				blend(c.px[(size_t)(y0 + y) * c.w + x0 + x], sized.px[(size_t)y * w + x] | 0xff000000u, covered(x + .5f, y + .5f, 0, 0, (float)w, (float)h, r));
}

void Menu::drawTop()
{
	Canvas& c = top.page;
	c.px = top.paper.px;
	top.parts.clear();
	shot = Box();
	// (straight on the glass only the words' own colour is sure to be read)
	const uint32_t quiet = SUB;
	SUB = INK;
	art->status(c, status);
	SUB = quiet;
	part(top, 0, 0, 640, 46);
	Pen p(c);
	const int n = newest();
	if (page == Slots || (page == Busy && before == Slots) || (page == Ask && asked.type == Want::Save))
	{
		const Slot& sl = slots[slot];
		p.box(46, 74, 304, 364, 20, faded(0xff171226, .14f));
		p.box(46, 66, 304, 364, 20, CARD);
		if (sl.used && !sl.picture.empty()) framed(c, sl.picture, S(50), S(70), S(296), S(356), 16 * s);
		else { p.box(50, 70, 296, 356, 16, SLOT); art->text(c, art->heavy, sl.used ? "No picture" : "Empty", 198, 232, 21, SUB, 1); }
		part(top, 44, 64, 308, 376);
		const float x = 384;
		art->text(c, art->heavy, "Slot " + std::to_string(slot + 1), x, 140, 38, INK);
		if (sl.used) art->text(c, art->bold, sl.when, x, 194, 19, INK, 0, 234);
		const char* hint = saving ? (sl.used ? "Save over this one" : "Save here") : sl.used ? "Load this save" : "Nothing saved here yet";
		const bool can = saving || sl.used;
		if (can) { p.box(x, 244, 28, 28, 14, ACCENT); art->text(c, art->heavy, "A", x + 14, 247.5f, 17.5f, ON_ACCENT, 1); }
		art->text(c, art->bold, hint, x + (can ? 38 : 0), 246, 18, INK, 0, can ? 200 : 236);
		part(top, x - 4, 130, 640 - x, 160);
		return;
	}
	// the game as it stands, small, and what there is to know about it
	shot = { S(134), S(62), S(372), S(279) };
	Picture g;
	g.w = W; g.h = H; g.px = game.px;
	p.box(130, 66, 380, 287, 20, faded(0xff171226, .14f));
	p.box(130, 58, 380, 287, 20, CARD);
	framed(c, g, shot.x, shot.y, shot.w, shot.h, 16 * s);
	art->text(c, art->heavy, title, 320, 362, 26, INK, 1, 580);
	part(top, 0, 356, 640, 58);
	const std::string save = n < 0 ? "None yet" : "Slot " + std::to_string(n + 1) + ", " + slots[n].when;
	const float a = (art->width(art->bold, "Playing for", S(16)) + art->width(art->heavy, played, S(16))) / s + 38;
	const float b = (art->width(art->bold, "Last save", S(16)) + art->width(art->heavy, save, S(16))) / s + 38, x = (640 - a - b - 14) / 2;
	fact(c, x, 424, "Playing for", played);
	fact(c, x + a + 14, 424, "Last save", save);
	part(top, 0, 418, 640, 62);
}

void Menu::drawLow()
{
	Canvas& c = low.page;
	Pen p(c);
	if (page != Ask) c.px = low.paper.px;
	low.parts.clear();
	spots.clear();
	chosen = Box();
	bar[0] = bar[1] = Box();
	if (page == Main)
	{
		header("Paused", title, false);
		const float w = (596 - 24) / 3.f, h = 144;
		for (int i = 0; i < 6; i++)
		{
			const float x = 22 + i % 3 * (w + 12), y = 54 + i / 3 * (h + 12.f);
			const bool pick = i == picked;
			pane(c, x, y, w, h, 24, pick);
			icon(c, ICONS[i], x + w / 2, y + 56, pick ? 84 : 76);
			art->text(c, art->heavy, NAMES[i], x + w / 2, y + 104, 19, INK, 1, w - 20);
			part(low, x, y, w, h);
			spots.push_back({ S(x), S(y), S(w), S(h) });
		}
		level(0, 366, "Brightness", "sun", host.brightness ? host.brightness() : 50, picked == BRIGHTNESS);
		spots.push_back({ S(22), S(366), S(596), S(50) });
	}
	else if (page == Slots)
	{
		header(saving ? "Save" : "Load", "Slot " + std::to_string(slot + 1) + " of " + std::to_string(SLOTS), true);
		const float w = (596 - 24) / 3.f, h = 300;
		for (int i = 0; i < SLOTS; i++)
		{
			const Slot& sl = slots[i];
			const float x = 22 + i * (w + 12), y = 60;
			pane(c, x, y, w, h, 22, i == slot);
			art->text(c, art->heavy, std::to_string(i + 1), x + 16, y + 9, 21, INK);
			if (i == newest()) { p.box(x + w - 82, y + 13, 70, 22, 11, ACCENT); art->text(c, art->heavy, "Newest", x + w - 47, y + 14.5f, 14, ON_ACCENT, 1); }
			if (sl.used && !sl.picture.empty()) framed(c, sl.picture, S(x + w / 2 - 80), S(y + 48), S(160), S(192), 10 * s);
			else p.box(x + w / 2 - 80, y + 48, 160, 192, 10, faded(TRACK, .6f));
			art->text(c, art->bold, sl.used ? sl.when : "Empty", x + w / 2, y + 254, 16, i == slot ? INK : SUB, 1, w - 16);
			part(low, x, y, w, h);
			spots.push_back({ S(x), S(y), S(w), S(h) });
		}
		art->text(c, art->bold, line.empty() ? "A save is big: about 150 MB on the card" : line, 320, 384, 16, INK, 1, 596);
		part(low, 0, 378, 640, 40);
	}
	else if (page == Quick)
	{
		header("Quick settings", "", true);
		level(0, 60, "Volume", "volume", host.volume ? host.volume() : 50, row == 0);
		level(1, 120, "Brightness", "sun", host.brightness ? host.brightness() : 50, row == 1);
		const bool fill = host.get && host.get("picture") == "fill", sharp = host.get && host.get("sharp") == "2";
		const char* const name[2] = { "Upper screen", "Sharper pictures" };
		const std::string value[2] = { fill ? "Fills the screen" : "Whole picture", sharp ? "On (slower)" : "Off" };
		for (int i = 0; i < 2; i++)
		{
			const float y = 180 + i * 60.f;
			pane(c, 22, y, 596, 50, 16, row == 2 + i);
			icon(c, "option", 54, y + 25, 34);
			art->text(c, art->heavy, name[i], 84, y + 13, 19, INK);
			art->text(c, art->bold, value[i], 598, y + 14, 17, row == 2 + i ? INK : SUB, 2);
			part(low, 22, y, 596, 50);
		}
		for (int i = 0; i < ROWS; i++) spots.push_back({ S(22), S(60 + i * 60.f), S(596), S(50) });
		static const char* const help[ROWS] = { "Left and right change it, or slide the line", "Left and right change it, for both screens",
			"Filling it cuts a little off the left and right", "Finer 3D. Most games get slower with it." };
		art->text(c, art->bold, help[row], 320, 384, 16, INK, 1, 596);
		part(low, 0, 378, 640, 40);
	}
	else if (page == Ask)
	{
		if (fresh)
		{
			for (uint32_t& q : low.under.px) q = mix(q, 0xff171226, .55f);
			fresh = false;
		}
		c.px = low.under.px;
		const char *title = "Quit the game?", *body = "What you saved in the game stays. The rest is gone.", *ok = "Quit";
		if (asked.type == Want::Restart) { title = "Start again?"; ok = "Start again"; }
		if (asked.type == Want::Save) { title = "Save over this one?"; body = "The save that is there now is gone then."; ok = "Save"; }
		card = { S(60), S(130), S(520), S(200) };
		p.box(60, 130, 520, 200, 26, CARD, 2, EDGE);
		art->text(c, art->heavy, title, 320, 154, 25, INK, 1, 480);
		art->text(c, art->bold, body, 320, 200, 17, SUB, 1, 490);
		auto button = [&](float x, const char* key, const std::string& label, bool main, bool right) -> Box
		{
			const float w = art->width(art->heavy, label, S(17)) / s + 56;
			if (right) x -= w;
			const uint32_t bad = 0xffc9304b, bg = !main ? CARD : asked.type == Want::Save ? ACCENT : bad, fg = !main ? INK : asked.type == Want::Save ? ON_ACCENT : 0xffffffff;
			p.box(x, 268, w, 40, 20, bg, main ? 0 : 2, EDGE);
			p.box(x + 8, 276, 24, 24, 12, main ? fg : ACCENT);
			art->text(c, art->heavy, key, x + 20, 278.5f, 15, main ? bg : ON_ACCENT, 1);
			art->text(c, art->heavy, label, x + 40, 275.5f, 17, fg);
			return { S(x), S(268), S(w), S(40) };
		};
		no = button(86, "B", "No", false, false);
		yes = button(554, "A", ok, true, true);
		part(low, 60, 130, 520, 200);
	}
	else
	{
		pane(c, 120, 170, 400, 110, 26, false);
		art->text(c, art->heavy, work, 320, 192, 24, INK, 1, 370);
		art->text(c, art->bold, "This takes a moment. Don't turn it off.", 320, 234, 16, SUB, 1, 370);
	}
}

/* ---------- moving ---------- */
void Menu::copy(Canvas& to, const Canvas& from, const Canvas& paper, const Box& r, int dx, int dy, float size, float alpha)
{
	const int tw = (int)(r.w * size + .5f), th = (int)(r.h * size + .5f), tx = r.x + dx + (r.w - tw) / 2, ty = r.y + dy + (r.h - th) / 2;
	if (tw < 1 || th < 1 || alpha <= 0) return;
	for (int y = std::max(0, ty); y < std::min(H, ty + th); y++)
	{
		const int v = r.y + (y - ty) * r.h / th;
		if (v < 0 || v >= H) continue;
		for (int x = std::max(0, tx); x < std::min(W, tx + tw); x++)
		{
			const int u = r.x + (x - tx) * r.w / tw;
			if (u < 0 || u >= W) continue;
			const uint32_t q = from.px[(size_t)v * W + u];
			if (q == paper.px[(size_t)v * W + u]) continue;
			uint32_t& d = to.px[(size_t)y * W + x];
			d = alpha >= 1 ? q : mix(d, q, alpha);
		}
	}
}

// the game's picture anywhere between its card (t 0) and the whole screen (t 1)
void Menu::gameAt(Canvas& c, float t)
{
	const float x0 = shot.x * (1 - t), y0 = shot.y * (1 - t), x1 = shot.x + shot.w + (W - shot.x - shot.w) * t, y1 = shot.y + shot.h + (H - shot.y - shot.h) * t;
	const float w = x1 - x0, h = y1 - y0, r = t >= 1 ? 0 : 16 * s * (1 - std::max(0.f, t));
	if (w < 2 || h < 2) return;
	for (int y = std::max(0, (int)y0); y < std::min(H, (int)(y1 + 1)); y++)
	{
		const int v = std::min(H - 1, std::max(0, (int)((y + .5f - y0) * H / h)));
		const bool ends = y < y0 + r + 1 || y > y1 - r - 1;
		for (int x = std::max(0, (int)x0); x < std::min(W, (int)(x1 + 1)); x++)
		{
			const uint32_t q = game.px[(size_t)v * W + std::min(W - 1, std::max(0, (int)((x + .5f - x0) * W / w)))];
			uint32_t& d = c.px[(size_t)y * W + x];
			if (ends || x < x0 + 1 || x > x1 - 1 || r > 0) { const float o = covered(x + .5f, y + .5f, x0, y0, w, h, r); if (o >= 1) d = q; else blend(d, q, o); }
			else d = q;
		}
	}
}

bool Menu::compose(Screen& on, bool upper, long long now)
{
	const float ms = (float)(now - on.t0);
	if (on.move == Still || ms >= AU_MS + AU_STEP * (float)on.parts.size()) { on.move = Still; return false; }
	Canvas& o = on.out;
	if (on.move == Hop)
	{
		o.px = on.page.px;
		for (int y = std::max(0, chosen.y); y < std::min(H, chosen.y + chosen.h); y++)
			std::copy_n(&on.paper.px[(size_t)y * W + chosen.x], chosen.w, &o.px[(size_t)y * W + chosen.x]);
		copy(o, on.page, on.paper, chosen, 0, 0, .95f + .05f * au_curve(AU_POP, ms / AU_MS), 1);
		return true;
	}
	if (on.move == Asked)
	{
		o.px = on.under.px;
		copy(o, on.page, on.under, card, 0, (int)((1 - au_curve(AU_TRAVEL, ms / AU_MS)) * S(300)), 1, 1);
		return true;
	}
	o.px = on.paper.px;
	if (on.move == Leave)
	{
		const float t = std::min(1.f, ms / 200);
		if (upper && shot.w) { o.px = on.page.px; gameAt(o, t * t * (3 - 2 * t)); }
		else for (const Part& p : on.parts) copy(o, on.page, on.paper, p.at, 0, (int)(t * t * H), 1, 1);
		return true;
	}
	int n = 0;
	for (const Part& p : on.parts)
	{
		const float t = (ms - AU_STEP * n++) / AU_MS;
		int away = (int)((1 - au_curve(AU_TRAVEL, t)) * S(on.move == Open ? 320 : 200));
		if (on.move == Open && !p.at.y) away = -away / 5;	// (what is along the top comes from above it)
		const bool sideways = on.move != Open || p.side;
		copy(o, on.page, on.paper, p.at, sideways ? (on.move == Back ? -away : away) : 0, sideways ? 0 : away, 1, std::min(1.f, std::max(0.f, t / .3f)));
	}
	if (upper && on.move == Open && shot.w) gameAt(o, 1 - au_curve(AU_TRAVEL, ms / AU_MS));
	return true;
}

bool Menu::draw(long long now)
{
	const bool drawn = dirty;
	if (dirty)
	{
		dirty = false;
		if (page != Ask) drawTop();
		drawLow();
		if (page != Ask) fresh = false;
		if (low.move == Still && chosen.w && chosenBefore.w && (chosen.x != chosenBefore.x || chosen.y != chosenBefore.y)) { low.move = Hop; low.t0 = now; }
		chosenBefore = chosen;
	}
	const bool was = shown[0] != &top.page || shown[1] != &low.page;
	const bool a = compose(top, true, now), b = compose(low, false, now);
	shown[0] = a ? &top.out : &top.page;
	shown[1] = b ? &low.out : &low.page;
	return drawn || a || b || was;
}

void Menu::leave(long long now) { top.move = low.move = Leave; top.t0 = low.t0 = now; }
bool Menu::leaving(long long now) { return top.move == Leave && now - top.t0 < 200; }

/* ---------- the buttons ---------- */
Want Menu::choose(long long now)
{
	if (page == Main) switch (picked)
	{
	case 0: return { Want::Resume, 0 };
	case 1: case 2: saving = picked == 1; go(Slots, Deeper, now); break;
	case 3: row = 0; go(Quick, Deeper, now); break;
	case 4: case 5: asked = { picked == 4 ? Want::Restart : Want::Quit, 0 }; go(Ask, Asked, now); break;
	}
	else if (page == Slots)
	{
		if (!saving) { if (slots[slot].used) return { Want::Load, slot }; }
		else if (slots[slot].used) { asked = { Want::Save, slot }; go(Ask, Asked, now); }
		else return { Want::Save, slot };
	}
	else if (page == Quick && row >= 2) turn(1);
	return {};
}

void Menu::turn(int by)
{
	const bool main = page == Main;
	dirty = true;
	auto step = [&](int v) { return std::max(0, std::min(100, (by > 0 ? v / 5 + 1 : (v + 4) / 5 - 1) * 5)); };
	if (!main && row == 0) { if (host.volume && host.volume() >= 0) host.setVolume(step(host.volume())); }
	else if (main || row == 1) { if (host.brightness) host.setBrightness(std::max(5, step(host.brightness()))); }
	else if (row == 2) host.set("picture", host.get("picture") == "fill" ? "" : "fill");
	else host.set("sharp", host.get("sharp") == "2" ? "1" : "2");
}

Want Menu::press(Key k, long long now)
{
	if (page == Busy) return {};
	if (page == Ask)
	{
		if (k == Key::A) return asked;
		if (k == Key::B) { const Page to = before; go(to, Still, now); }
		return {};
	}
	const int was = page == Main ? picked : page == Slots ? slot : row;
	if (k == Key::A) return choose(now);
	if (k == Key::B || k == Key::X) { if (page == Main || k == Key::X) return { Want::Resume, 0 }; go(Main, Back, now); return {}; }
	const int dx = k == Key::Right ? 1 : k == Key::Left ? -1 : 0, dy = k == Key::Down ? 1 : k == Key::Up ? -1 : 0;
	if (page == Main)
	{
		if (picked == BRIGHTNESS) { if (dx) turn(dx); else if (dy < 0) picked = 4; }
		else if (dx) { if (picked % 3 + dx >= 0 && picked % 3 + dx < 3) picked += dx; }
		else if (dy > 0) picked = picked < 3 ? picked + 3 : BRIGHTNESS;
		else if (dy < 0 && picked >= 3) picked -= 3;
	}
	else if (page == Slots) { if (dx) { slot = std::max(0, std::min(SLOTS - 1, slot + dx)); line.clear(); } }
	else if (dy) row = std::max(0, std::min(ROWS - 1, row + dy));
	else if (dx) turn(dx);
	if (was != (page == Main ? picked : page == Slots ? slot : row)) dirty = true;
	return {};
}

Want Menu::touch(float x, float y, bool down, long long now)
{
	const int u = (int)(x * W), v = (int)(y * H);
	if (page == Busy) return {};
	if (page == Ask)
	{
		if (down && yes.has(u, v)) return asked;
		if (down && no.has(u, v)) return press(Key::B, now);
		return {};
	}
	for (int i = 0; i < 2; i++)
	{
		Box wide = bar[i];
		wide.x -= S(14); wide.w += S(28);
		if (!bar[i].w || !wide.has(u, v)) continue;
		const int percent = std::max(0, std::min(100, ((u - bar[i].x) * 100 / bar[i].w + 2) / 5 * 5));
		if (page == Main) picked = BRIGHTNESS; else row = i;
		if (page == Quick && i == 0) host.setVolume(percent); else host.setBrightness(std::max(5, percent));
		dirty = true;
		return {};
	}
	if (!down) return {};
	for (size_t i = 0; i < spots.size(); i++)
	{
		if (!spots[i].has(u, v)) continue;
		if (!i) return press(Key::B, now);
		int& at = page == Main ? picked : page == Slots ? slot : row;
		// a slot is picked first and used with the second tap: it can't be taken back
		const bool again = at == (int)i - 1;
		at = (int)i - 1;
		dirty = true;
		if (page == Slots && !again) { line.clear(); return {}; }
		if (page == Main && at == BRIGHTNESS) return {};
		return choose(now);
	}
	return {};
}

}
