#include "gallery.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "../aurora/draw.h"

namespace menu {

using namespace aurora;

namespace {

// a pill: how tall, the room round its words, its edge, the words' size
const float PILL = 33, ROOM = 15, FRAME = 2, WORD = 18.5f;
const float CELL_W = 160, CELL_H = 240, IN = 3.75f, COVER_W = 152.5f, COVER_H = 232.5f;	// a piece's place on its screen
const float ARRIVE = 2.7f;					// so long the page still moves after a piece came
const float COVER_AT = .35f, COVER_END = .95f;		// the new piece's cover: when it starts to go, when it is gone
const float RING_AT = .35f, RING_FADE = 1.8f, RING_END = 2.6f;	// the gold ring round the new piece
const float STEP = 10, SIGN = 23, LOW = 433;		// room between two things in a pill; the round sign's size; where the lower ones are
const uint32_t GOLD = 0xffffd54d, GREEN = 0xff128a6d;

const struct { const char *name, *file; } PICTURES[] = { { "Lantern Night", "lantern-night" }, { "Underwater City", "underwater-city" },
	{ "Space Station", "space-station" }, { "Snowy Village", "snowy-village" }, { "Jungle Treehouse", "jungle-treehouse" } };
static_assert(sizeof PICTURES / sizeof *PICTURES == meet::Album::ALL, "each picture of the album has a name and a file");
const char* const ARRIVING = "A new piece from a visitor!";
const char* const DONE = "You have the whole picture!";
const char* const WALLPAPER = "It is your wallpaper now!";
const char* const ASK = "Make it my wallpaper";
const char* const DOUBLES = "Doubles";

// (1-(1-t)^3): quick at first and slow at the end, as things that come to rest are
float eased(float t) { t = std::min(1.f, std::max(0.f, t)); return 1 - std::pow(1 - t, 3); }

}

Gallery::Gallery(const std::string& assets) : assets(assets), art(new Art(assets)) {}
Gallery::~Gallery() = default;

const char* Gallery::title(int picture) { return PICTURES[picture].name; }
std::string Gallery::file(const std::string& assets, int picture, bool lower) { return assets + "/home/meetwork/" + PICTURES[picture].file + (lower ? "-bottom.jpg" : "-top.jpg"); }

// the picture over both screens: six megabytes, so they are here only while the page is
void Gallery::loadPictures()
{
	if (loaded) return;
	loaded = true;
	picTop = image(file(assets, shown, false));
	picBottom = image(file(assets, shown, true));
}

void Gallery::open(const meet::Album& all, int picture, int fresh)
{
	album = all;
	const int want = picture >= 0 && picture < meet::Album::ALL ? picture : album.first();
	if (want != shown) loaded = false;
	shown = want;
	loadPictures();
	pieces = album.of[shown];
	this->fresh = fresh;
	said = asked = false;
	pills = true;
	dirty = true;
	after = false;
	start = -1;
	stampTop = stampBottom = "?";	// neither screen was drawn from this page yet
}

void Gallery::turn(int by)
{
	const bool seen = pills;
	picTop = picBottom = Picture();		// (never two of them in memory)
	open(album, (shown + by + meet::Album::ALL) % meet::Album::ALL);
	pills = seen;
}

bool Gallery::key(Key k)
{
	if (k == Key::Left || k == Key::Right) { turn(k == Key::Left ? -1 : 1); return true; }
	if (k == Key::B) { picTop = picBottom = Picture(); loaded = false; return false; }
	if (k == Key::A)
	{
		pills = !pills;
		dirty = true;
	}
	// Y is only for a whole picture: then it may be made the wallpaper
	if (k == Key::Y && pieces.whole() && !said) asked = true;
	return true;
}

bool Gallery::tap(float x, float y)
{
	// the pill only answers while it is there to be seen
	if (pieces.whole() && pills && x >= askX && x < askX + askW && y >= askY && y < askY + askH) return key(Key::Y);
	if (pills && x >= nameX && x < nameX + nameW && y >= LOW - 6 && y < LOW + PILL + 6) return key(x < nameX + nameW / 4 ? Key::Left : Key::Right);
	return key(Key::A);
}

bool Gallery::tick(double now)
{
	this->now = now;
	if (start < 0) start = now;	// time begins at the first tick after open
	if (fresh >= 0 && since() < ARRIVE)
	{
		dirty = false;	// it is drawn again anyway
		return true;
	}
	if (fresh >= 0 && !after)
	{
		after = true;	// one last picture, with everything in its place
		return true;
	}
	const bool again = dirty;
	dirty = false;
	return again;
}

Gallery::Wish Gallery::wish()
{
	if (!asked) return Wish::None;
	asked = false;
	return Wish::Wallpaper;
}

void Gallery::made(bool ok)
{
	said = ok;
	dirty = true;
}

// how far the arriving piece is, in steps small enough for the eye: "" for none, or once it is over
std::string Gallery::arrival() const
{
	if (fresh < 0) return "";
	const float u = since();
	if (u >= ARRIVE) return "";
	const float t = (u - COVER_AT) / (COVER_END - COVER_AT);
	const float ring = u < RING_AT ? 0 : u < RING_FADE ? 1 : std::max(0.f, 1 - (u - RING_FADE) / (RING_END - RING_FADE));
	char out[32];
	std::snprintf(out, sizeof out, "%d %d", (int)(eased(t) * 200), (int)(ring * 200));
	return out;
}

std::string Gallery::line(const Status& s) const
{
	if (!s.notice.empty()) return s.notice;
	if (said) return WALLPAPER;
	if (fresh >= 0 && since() < ARRIVE) return ARRIVING;
	if (pieces.whole()) return DONE;
	return "";
}

// one screen. s: the status, for the upper screen's pills (nullptr for the lower one)
void Gallery::screen(Canvas& c, const Picture& pic, int from, std::string& stamp, const Status* s)
{
	const bool here = fresh >= from && fresh < from + 8;	// the arriving piece is on this screen
	// (the clock and the notice may change without anything on our side doing so)
	const std::string words_ = s ? s->clock + "|" + s->notice + "|" + line(*s) : "";
	const std::string want = std::to_string(shown) + pieces.save() + "|" + (here ? arrival() : "") + (pills ? "|p|" : "|-|") + (said ? "said|" : "") + lookStamp() + "|" + words_
		+ "|" + std::to_string(c.w) + "x" + std::to_string(c.h);
	if (want == stamp) return;
	stamp = want;
	Scenery::stretch(c, pic);	// (a missing picture leaves the paper)

	const float u = since();
	for (int i = 0; i < 8; i++)
	{
		if (!here || from + i != fresh) { if (!pieces.has(from + i)) cover(c, i, 1, 1); continue; }
		// the new one: its cover stands there for a moment, then goes, and the light comes out from under it
		const float e = eased((u - COVER_AT) / (COVER_END - COVER_AT));
		if (u >= COVER_AT) ring(c, i, std::min(1.f, (u - COVER_AT) / .2f) * (1 - std::min(1.f, std::max(0.f, (u - RING_FADE) / (RING_END - RING_FADE)))));
		if (e < 1) cover(c, i, 1 - .4f * e, 1 - e);
	}
	if (!pills) return;

	const float mid = LOW + PILL / 2;
	Pen p(c);
	if (s)
	{
		const float cw = 2 * ROOM + wide(c, s->clock);
		pill(c, W - ROOM - cw, 12, cw);
		words(c, s->clock, W - ROOM - cw / 2, 12 + PILL / 2, WORD, INK, 1);
		const std::string l = line(*s);
		if (l.empty()) return;
		const float lw = std::min(W - 2 * ROOM, 2 * ROOM + wide(c, l));
		pill(c, (W - lw) / 2, LOW, lw);
		words(c, l, W / 2, mid, WORD, INK, 1, lw - 2 * ROOM + 1);
		return;
	}
	const std::string count = std::to_string(pieces.count()) + " of " + std::to_string(meet::Pieces::ALL);
	// (the arrows: Left and Right show the other pictures)
	const std::string title = PICTURES[shown].name;
	const float tw = wide(c, title), aw = wide(c, "\u2039") + 8;
	nameX = ROOM; nameW = 2 * ROOM + tw + STEP + wide(c, count) + 2 * aw;
	pill(c, nameX, LOW, nameW);
	words(c, "\u2039", 2 * ROOM - 2, mid, WORD, ACCENT, 0);
	words(c, title, 2 * ROOM + aw, mid, WORD, INK, 0);
	words(c, count, 2 * ROOM + aw + tw + STEP, mid, WORD, SUB, 0);
	words(c, "\u203a", nameX + nameW - ROOM + 2, mid, WORD, ACCENT, 2);
	askX = askY = askW = askH = 0;
	if (pieces.whole())
	{
		if (said) return;	// (asked for already: nothing more to press)
		const float w = 2 * ROOM - 6 + SIGN + 8 + wide(c, ASK), x = W - ROOM - w;
		pill(c, x, LOW, w);
		p.box(x + ROOM - 6, mid - SIGN / 2, SIGN, SIGN, SIGN / 2, GREEN);
		words(c, "Y", x + ROOM - 6 + SIGN / 2, mid, 14, 0xffffffff, 1);
		words(c, ASK, x + ROOM - 6 + SIGN + 8, mid, WORD, INK, 0);
		askX = x; askY = LOW; askW = w; askH = PILL;
		return;
	}
	// one dot for each double that is needed for a missing piece
	const float dw = wide(c, DOUBLES), w = 2 * ROOM + dw + STEP + meet::Pieces::SWAP * 17 - 6, x = W - ROOM - w;
	pill(c, x, LOW, w);
	words(c, DOUBLES, x + ROOM, mid, WORD, INK, 0);
	for (int i = 0; i < meet::Pieces::SWAP; i++)
	{
		const bool lit = i < pieces.doubles();
		p.box(x + ROOM + dw + STEP + i * 17, mid - 5.5f, 11, 11, 5.5f, lit ? ACCENT : SLOT, lit ? 0 : 1.5f, mix(EDGE, SUB, .4f));
	}
}

void Gallery::cover(Canvas& c, int at, float size, float seen)
{
	const float cx = (at % 4 + .5f) * CELL_W, cy = (at / 4 + .5f) * CELL_H, w = COVER_W * size, h = COVER_H * size;
	Pen(c).box(cx - w / 2, cy - h / 2, w, h, 16 * size, faded(CARD, .94f * seen), FRAME, faded(EDGE, seen));
	words(c, "?", cx, cy, 52 * size, faded(mix(CARD, SUB, .38f), seen), 1);
}

// a bright line, and its light falling off to both sides: inwards onto the piece, outwards onto what is next to it
void Gallery::ring(Canvas& c, int at, float seen)
{
	const float k = c.w / W, x = at % 4 * CELL_W + IN, y = at / 4 * CELL_H + IN, far = 24;
	const int x0 = std::max(0, (int)((x - far) * k)), x1 = std::min(c.w, (int)((x + COVER_W + far) * k) + 1);
	const int y0 = std::max(0, (int)((y - far) * k)), y1 = std::min(c.h, (int)((y + COVER_H + far) * k) + 1);
	for (int py = y0; py < y1; py++)
		for (int px = x0; px < x1; px++)
		{
			const float d = std::fabs(outside((px + .5f) / k, (py + .5f) / k, x, y, COVER_W, COVER_H, 16));
			if (d >= far) continue;
			const float line = std::min(1.f, std::max(0.f, (2.2f - d) * k + .5f)), light = (1 - d / far) * (1 - d / far) * .55f;
			blend(c.px[(size_t)py * c.w + px], GOLD, std::max(line, light) * seen);
		}
}

// how wide words are, in units
float Gallery::wide(const Canvas& c, const std::string& text)
{
	const float k = c.w / W;
	return art->width(art->heavy, text, (int)(WORD * k + .5f)) / k;
}

void Gallery::pill(Canvas& c, float x, float y, float w) { Pen(c).box(x, y, w, PILL, PILL / 2, faded(CARD, .95f), FRAME, EDGE); }

// Words with the middle of their capitals at cy. (Not the middle of their ink: a "g" would lift the whole line, and two
// of them side by side would not be level.)
void Gallery::words(Canvas& c, const std::string& text, float x, float cy, float size, uint32_t ink, int align, float max)
{
	if (art->heavy) art->text(c, art->heavy, text, x, cy - (1 - .36f) * size, size, ink, align, max);
}

void Gallery::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	screen(top, picTop, 0, stampTop, &s);
	screen(bottom, picBottom, 8, stampBottom, nullptr);
}

}
