#include "pause.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "../aurora/draw.h"
#include "../menu/system.h"

namespace threeds {

using aurora::Key;

namespace {
enum Row { RESUME, SAVE, LOAD, SLOT, RESOLUTION, FAST, FIT, SWAP, QUIT, ROWS };
const float ROW_X = 60, ROW_Y = 14, ROW_W = 520, ROW_H = 44, ROW_STEP = 51;
}

void Settings::load(const std::string& file)
{
	auto number = [&](const char* key, int now, int low, int high)
	{
		const int v = atoi(menu::getConf(file, key, std::to_string(now)).c_str());
		return std::max(low, std::min(high, v));
	};
	resolution = number("resolution", resolution, 1, 3);
	slot = number("slot", slot, 1, 5);
	fast = number("fast", fast, 0, 1);
	fill = number("fill", fill, 0, 1);
	swap = number("swap", swap, 0, 1);
}

bool Settings::save(const std::string& file) const
{
	bool ok = true;
	const std::pair<const char*, int> all[] = { { "resolution", resolution }, { "slot", slot }, { "fast", fast }, { "fill", fill }, { "swap", swap } };
	for (const auto& v : all) ok = menu::setConf(file, v.first, std::to_string(v.second)) && ok;
	return ok;
}

Rect source(bool lower, int frameW, int frameH)
{
	const int half = frameH / 2;
	if (lower) return { frameW / 10, 0, frameW * 8 / 10, half };
	return { 0, frameH - half, frameW, half };
}

Rect place(bool lowerScreen, bool fill, int panelW, int panelH)
{
	// the lower 3DS screen is 4:3, as the panels are; the upper one is 5:3
	if (lowerScreen || fill) return { 0, 0, panelW, panelH };
	const int h = std::min(panelH, panelW * 3 / 5);
	return { 0, (panelH - h) / 2, panelW, h };
}

void pointer(float x, float y, int& px, int& py)
{
	const float fx = (40 + std::max(0.f, std::min(1.f, x)) * 320) / 400;
	const float fy = (240 + std::max(0.f, std::min(1.f, y)) * 240) / 480;
	px = (int)((fx * 2 - 1) * 0x7fff);
	py = (int)((fy * 2 - 1) * 0x7fff);
}

Pause::Pause(const std::string& assets, Settings& settings) : art(new aurora::Art(assets)), set(settings) {}
Pause::~Pause() = default;

void Pause::open()
{
	pick = RESUME;
	message.clear();
}

// way: -1 left, 1 right, 0 A or a tap
Do Pause::choose(int row, int way)
{
	const int step = way ? way : 1;
	message.clear();
	switch (row)
	{
	case RESUME: return way ? Do::Nothing : Do::Resume;
	case SAVE: return way ? Do::Nothing : Do::SaveState;
	case LOAD: return way ? Do::Nothing : Do::LoadState;
	case QUIT: return way ? Do::Nothing : Do::Quit;
	case SLOT: set.slot = (set.slot - 1 + step + 5) % 5 + 1; break;
	case RESOLUTION: set.resolution = (set.resolution - 1 + step + 3) % 3 + 1; break;
	case FAST: set.fast = !set.fast; break;
	case FIT: set.fill = !set.fill; break;
	case SWAP: set.swap = !set.swap; break;
	default: return Do::Nothing;
	}
	return Do::Changed;
}

Do Pause::key(Key k)
{
	if (k == Key::Up) pick = (pick + ROWS - 1) % ROWS;
	else if (k == Key::Down) pick = (pick + 1) % ROWS;
	else if (k == Key::Left) return choose(pick, -1);
	else if (k == Key::Right) return choose(pick, 1);
	else if (k == Key::A) return choose(pick, 0);
	else if (k == Key::B) return Do::Resume;
	return Do::Nothing;
}

Do Pause::tap(float x, float y)
{
	const int row = y >= ROW_Y ? (int)((y - ROW_Y) / ROW_STEP) : -1;
	if (x < ROW_X || x >= ROW_X + ROW_W || row < 0 || row >= ROWS) return Do::Nothing;
	pick = row;
	return choose(row, 0);
}

void Pause::draw(aurora::Canvas& top, aurora::Canvas& bottom, const std::string& game, const aurora::Status& s)
{
	using namespace aurora;
	art->background(top, art->topBg);
	art->text(top, art->bold, s.date, 22, 14, 20, SUB);
	art->text(top, art->heavy, s.clock, W / 2, 12, 24, INK, 1);
	if (s.battery >= 0) art->text(top, art->bold, (s.charging ? "+ " : "") + std::to_string(s.battery) + "%", W - 22, 14, 20, SUB, 2);
	art->text(top, art->heavy, "Paused", W / 2, 140, 52, INK, 1);
	art->text(top, art->bold, game, W / 2, 230, 24, SUB, 1, W - 40);
	art->text(top, art->heavy, message, W / 2, 310, 22, ACCENT, 1, W - 40);
	art->text(top, art->bold, "A choose     Left / Right change     B play on", W / 2, 430, 18, SUB, 1);

	const std::string names[ROWS] = { "Play on", "Save state", "Load state", "Save slot", "Resolution", "Fast forward", "Top screen", "Screens", "Quit game" };
	const std::string values[ROWS] = { "", "", "", std::to_string(set.slot), std::to_string(set.resolution) + "x", set.fast ? "On" : "Off",
		set.fill ? "Fill" : "Keep shape", set.swap ? "Swapped" : "Normal", "" };
	Pen p(bottom);
	art->background(bottom, art->bottomBg);
	for (int i = 0; i < ROWS; i++)
	{
		const float y = ROW_Y + i * ROW_STEP;
		const bool on = i == pick;
		p.box(ROW_X, y, ROW_W, ROW_H, 16, on ? 0x44ffd86b : 0x1cffffff, on ? 3 : 2, on ? ACCENT : 0x26ffffff);
		art->text(bottom, art->heavy, names[i], ROW_X + 24, y + 10, 20, INK);
		art->text(bottom, art->bold, values[i], ROW_X + ROW_W - 24, y + 11, 19, SUB, 2);
	}
}

}
