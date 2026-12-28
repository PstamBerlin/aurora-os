#include "pages.h"
#include <algorithm>
#include "../aurora/draw.h"

namespace menu {

using namespace aurora;

namespace {

const int COLS = 5, ROWS = 3;
const float SIZE = 92, LEFT = 30, STEP_X = 122, TOP = 66, STEP_Y = 138, BAR = 52;

}

Consoles::Consoles(const std::string& assets) : assets(assets), art(new Art(assets)) {}
Consoles::~Consoles() = default;

void Consoles::open(std::vector<Entry> all)
{
	const std::string was = chosen() ? chosen()->id : "";
	std::stable_sort(all.begin(), all.end(), [](const Entry& a, const Entry& b) { return (a.games > 0) > (b.games > 0); });
	list = std::move(all);
	sel = row = 0;
	go = false;
	for (size_t i = 0; i < list.size(); i++) if (list[i].id == was) sel = (int)i;
	show();
}

void Consoles::show()
{
	row = std::max(0, std::min(row, sel / COLS));
	row = std::max(row, sel / COLS - ROWS + 1);
}

bool Consoles::picked() { const bool was = go; go = false; return was; }

bool Consoles::key(Key k)
{
	if (k == Key::B) return false;
	const int n = (int)list.size();
	if (!n) return true;
	if (k == Key::Left) sel = std::max(0, sel - 1);
	if (k == Key::Right) sel = std::min(n - 1, sel + 1);
	if (k == Key::Up && sel >= COLS) sel -= COLS;
	if (k == Key::Down && sel / COLS < (n - 1) / COLS) sel = std::min(n - 1, sel + COLS);
	if (k == Key::L) sel = std::max(0, sel - COLS * ROWS);
	if (k == Key::R) sel = std::min(n - 1, sel + COLS * ROWS);
	if (k == Key::A) go = true;
	show();
	return true;
}

bool Consoles::tap(float x, float y)
{
	if (y < BAR) return x > 110;
	const int c = (int)((x - LEFT + (STEP_X - SIZE) / 2) / STEP_X), r = (int)((y - TOP) / STEP_Y), i = (row + r) * COLS + c;
	if (x < LEFT / 2 || y < TOP || c >= COLS || r >= ROWS || i >= (int)list.size()) return true;
	if (i == sel) go = true;	// (the first tap chooses, the next one opens)
	sel = i;
	show();
	return true;
}

Picture Consoles::picture(const std::string& id) const
{
	Picture p = image(assets + "/home/consoles/" + id + ".png");
	return p.empty() ? image(assets + "/home/consoles.png") : p;
}

void Consoles::draw(Canvas& top, Canvas& bottom, const Status& s)
{
	const float k = top.w / W;
	const Entry* it = chosen();
	const Picture big = it ? picture(it->id) : image(assets + "/home/consoles.png");
	uint32_t a, b;
	colorsOf(big, it ? it->id : "", a, b);
	art->view.compose(top, a, b);
	art->status(top, s);
	const Sprite model = resized(big, (int)(280 * k), (int)(280 * k));
	blit(top, model, (int)(W / 2 * k) - model.w / 2, (int)(196 * k) - model.h / 2);
	const Sprite name = art->words(art->heavy, it ? it->name : "Consoles", 36, k, INK, W - 60);
	blit(top, name, (int)(W / 2 * k) - name.w / 2, (int)(378 * k) - name.h / 2);
	const std::string line = !s.notice.empty() ? s.notice : !it ? "" : it->games ? std::to_string(it->games) + (it->games == 1 ? " game" : " games") : "No games yet. Put them in roms/" + it->id + " on the card";
	const Sprite sub = art->words(art->bold, line, 20, k, s.notice.empty() ? INK : ACCENT, W - 60);
	blit(top, sub, (int)(W / 2 * k) - sub.w / 2, (int)(424 * k) - sub.h / 2);

	const float u = bottom.w / W;
	if (wide != bottom.w || look != lookName()) { tiles.clear(); wide = bottom.w; look = lookName(); }
	art->background(bottom, art->bottomBg);
	Pen p(bottom);
	const int m = tileRoom(u), px = (int)(SIZE * u + .5f);
	for (int i = row * COLS; i < (int)list.size() && i < (row + ROWS) * COLS; i++)
	{
		const Entry& e = list[i];
		auto have = tiles.find(e.id);
		if (have == tiles.end())
		{
			const Picture pic = picture(e.id);
			uint32_t ta, tb;
			colorsOf(pic, e.id, ta, tb);
			have = tiles.emplace(e.id, makeTile(resized(pic, (int)(px * .84f), (int)(px * .84f)), ta, tb, px, px, u)).first;
		}
		const float x = LEFT + i % COLS * STEP_X, y = TOP + (i / COLS - row) * STEP_Y;
		blit(bottom, have->second, (int)(x * u) - m, (int)(y * u) - m, e.games ? 1 : .45f);
		if (i == sel)
		{
			const Sprite ring = makeRing(px, px, u);
			blit(bottom, ring, (int)(x * u) - (ring.w - px) / 2, (int)(y * u) - (ring.h - px) / 2);
		}
		if (e.games)
		{
			const std::string n = std::to_string(e.games);
			const float w = std::max(26.f, 14 + 10.f * n.size());
			p.box(x + SIZE - w + 8, y - 7, w, 26, 13, ACCENT);
			art->text(bottom, art->heavy, n, x + SIZE - w / 2 + 8, y - 4, 16, ON_ACCENT, 1);
		}
		art->text(bottom, i == sel ? art->heavy : art->bold, e.name, x + SIZE / 2, y + SIZE + 11, 14, i == sel ? INK : SUB, 1, STEP_X - 8);
	}
	p.box(-30, -30, 128, BAR + 30, 26, TAB);
	const int n = (int)(46 * u);
	blit(bottom, resized(image(assets + "/home/tool-home.png"), n, n), (int)(26 * u), (int)(2 * u));
	art->text(bottom, art->heavy, "Consoles", W / 2, 13, 23, INK, 1);
	const int pages = ((int)list.size() + COLS * ROWS - 1) / (COLS * ROWS);
	if (pages > 1) art->text(bottom, art->bold, std::to_string(sel / (COLS * ROWS) + 1) + " of " + std::to_string(pages), W - 24, 17, 17, SUB, 2);
}

}
