#include "shell.h"
#include <algorithm>
#include <cctype>
#include <dirent.h>
#include "../aurora/draw.h"

namespace menu {
namespace {

const int ROWS = 4;
const char* const NAMES[ROWS] = { "Turn off", "Restart", "Old menu", "Back" };
const float ROW_X = 120, ROW_Y = 64, ROW_W = 400, ROW_H = 72, ROW_STEP = 92;

int rowAt(float x, float y)
{
	for (int i = 0; i < ROWS; i++)
		if (x >= ROW_X && x < ROW_X + ROW_W && y >= ROW_Y + i * ROW_STEP && y < ROW_Y + i * ROW_STEP + ROW_H) return i;
	return -1;
}

}

std::vector<aurora::Item> games(const std::vector<std::string>& folders, const std::string& artDir)
{
	std::vector<aurora::Item> out;
	for (const std::string& folder : folders)
	{
		DIR* d = opendir(folder.c_str());
		if (!d) continue;
		while (dirent* e = readdir(d))
		{
			std::string name = e->d_name;
			size_t dot = name.rfind('.');
			if (name[0] == '.' || dot == std::string::npos) continue;
			std::string ext = name.substr(dot + 1);
			for (char& c : ext) c = (char)tolower((unsigned char)c);
			if (ext != "nds" && ext != "3ds" && ext != "3dsx" && ext != "cci" && ext != "cxi") continue;
			aurora::Item it;
			it.key = folder + "/" + name;
			it.title = name.substr(0, dot);
			it.system = ext == "nds" ? "DS" : "3DS";
			it.icon = aurora::readGameInfo(it.key).icon;
			aurora::customArt(artDir, it.key, it);
			out.push_back(std::move(it));
		}
		closedir(d);
	}
	std::sort(out.begin(), out.end(), [](const aurora::Item& a, const aurora::Item& b)
	{
		return std::lexicographical_compare(a.title.begin(), a.title.end(), b.title.begin(), b.title.end(),
			[](unsigned char x, unsigned char y) { return tolower(x) < tolower(y); });
	});
	return out;
}

Shell::Shell(const std::string& assets, const std::string& orderFile, std::vector<aurora::Item> list)
	: home(assets), art(new aurora::Art(assets)), order(orderFile)
{
	home.load(order);
	aurora::Item p;
	p.key = "@power"; p.title = "Power";
	list.push_back(std::move(p));
	home.setItems(std::move(list));
}

Shell::~Shell() = default;	// (here, where Art is whole)

void Shell::openPower() { power = true; pick = 3; }

Do Shell::act(const aurora::Action& a)
{
	if (a.type == aurora::Action::Changed) home.save(order);
	if (a.type != aurora::Action::Launch) return Do::Nothing;
	if (a.key == "@power") openPower();
	else notice = "Games start in the next step";
	return Do::Nothing;
}

Do Shell::choose(int row)
{
	if (row == 0) return Do::PowerOff;
	if (row == 1) return Do::Restart;
	if (row == 2) return Do::OldMenu;
	power = false;
	return Do::Nothing;
}

Do Shell::key(aurora::Key k)
{
	notice.clear();
	if (!power) return act(home.key(k));
	if (k == aurora::Key::Up) pick = std::max(0, pick - 1);
	else if (k == aurora::Key::Down) pick = std::min(ROWS - 1, pick + 1);
	else if (k == aurora::Key::A) return choose(pick);
	else if (k == aurora::Key::B) power = false;
	return Do::Nothing;
}

Do Shell::touchDown(float x, float y, double now)
{
	notice.clear();
	if (!power) { finger = true; return act(home.touchDown(x, y, now)); }
	finger = false;
	int i = rowAt(x, y);
	if (i >= 0) pick = i;
	return Do::Nothing;
}

Do Shell::touchMove(float x, float y, double now)
{
	return power || !finger ? Do::Nothing : act(home.touchMove(x, y, now));
}

// on the power card a tap chooses the row, a tap on the chosen row does it
Do Shell::touchUp(float x, float y, double now)
{
	if (!power)
	{
		if (!finger) return Do::Nothing;
		finger = false;
		return act(home.touchUp(x, y, now));
	}
	int i = rowAt(x, y);
	return i >= 0 && i == pick ? choose(i) : Do::Nothing;
}

void Shell::draw(aurora::Canvas& top, aurora::Canvas& bottom, aurora::Status s)
{
	s.notice = notice;
	home.drawTop(top, s);
	if (!power) { home.drawBottom(bottom); return; }
	aurora::Pen p(bottom);
	art->background(bottom, art->bottomBg);
	for (int i = 0; i < ROWS; i++)
	{
		float y = ROW_Y + i * ROW_STEP;
		p.box(ROW_X, y, ROW_W, ROW_H, 24, i == pick ? 0x44ffd86b : 0x1cffffff, i == pick ? 4 : 2, i == pick ? aurora::ACCENT : 0x26ffffff);
		art->text(bottom, art->heavy, NAMES[i], aurora::W / 2, y + 18, 28, aurora::INK, 1);
	}
	art->text(bottom, art->bold, "A choose     B back     START close", aurora::W / 2, aurora::H - 26, 15, aurora::SUB, 1);
}

}
