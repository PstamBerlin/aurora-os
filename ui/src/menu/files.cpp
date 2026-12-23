#include "pages.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../aurora/draw.h"

namespace menu {

using aurora::Key;
using aurora::Pen;

namespace {
const int SHOWN = 7;
const float LIST_Y = 8, LIST_STEP = 64, LIST_H = 58;
const float CARD_Y = 30, CARD_STEP = 80, CARD_H = 68;

std::string baseName(const std::string& path) { return path.substr(path.rfind('/') + 1); }

std::string bytes(long long n)
{
	const char* unit[] = { "B", "KB", "MB", "GB" };
	double v = (double)n;
	int u = 0;
	while (v >= 1024 && u < 3) { v /= 1024; u++; }
	char out[32];
	snprintf(out, sizeof out, v < 10 && u ? "%.1f %s" : "%.0f %s", v, unit[u]);
	return out;
}
}

Files::Files(System& sys, const std::string& assets) : sys(sys), art(new aurora::Art(assets)) {}
Files::~Files() = default;

void Files::open()
{
	dir = sys.data();
	sel = top = 0;
	card = sure = false;
	message.clear();
	read();
}

void Files::read()
{
	list.clear();
	if (DIR* d = opendir(dir.c_str()))
	{
		while (dirent* e = readdir(d))
		{
			const std::string name = e->d_name;
			if (name[0] == '.') continue;
			struct stat st;
			if (lstat((dir + "/" + name).c_str(), &st) != 0) continue;
			list.push_back({ name, S_ISDIR(st.st_mode), (long long)st.st_size });
		}
		closedir(d);
	}
	std::sort(list.begin(), list.end(), [](const Entry& a, const Entry& b)
	{
		if (a.folder != b.folder) return a.folder;
		return std::lexicographical_compare(a.name.begin(), a.name.end(), b.name.begin(), b.name.end(),
			[](unsigned char x, unsigned char y) { return tolower(x) < tolower(y); });
	});
	sel = std::max(0, std::min(sel, (int)list.size() - 1));
	top = std::max(0, std::max(sel - SHOWN + 1, std::min(top, sel)));
}

std::string Files::chosen() const { return list.empty() ? "" : dir + "/" + list[sel].name; }

// the system's own folder, and the card's top folders: moving or deleting one would break things
bool Files::protectedPath(const std::string& path) const
{
	const std::string data = sys.data() + "/", own = sys.card() + "/";
	if (path == sys.card() || path.compare(0, own.size(), own) == 0) return true;
	struct stat st;
	return path.compare(0, data.size(), data) == 0 && path.find('/', data.size()) == std::string::npos &&
		lstat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

std::vector<std::string> Files::actions() const
{
	std::vector<std::string> a;
	if (!list.empty() && !protectedPath(chosen())) a = { "Copy", "Move", sure ? "Press again to delete" : "Delete" };
	if (!held.empty()) a.push_back(moving ? "Move it here" : "Paste here");
	a.push_back("Cancel");
	return a;
}

void Files::act(const std::string& what)
{
	const std::string at = chosen();
	if (what == "Copy" || what == "Move")
	{
		held = at; moving = what == "Move";
		message = baseName(held) + ": now open a folder, then press Y";
		card = false;
	}
	else if (what == "Delete") sure = true;
	else if (what == "Press again to delete")
	{
		if (!protectedPath(at) && job.start({ "rm", "-rf", "--", at })) message = "Deleting...";
		card = sure = false;
	}
	else if (what == "Paste here" || what == "Move it here")
	{
		card = false;
		const std::string to = dir + "/" + baseName(held);
		struct stat st;
		if (lstat(held.c_str(), &st) != 0) { message = "It isn't there any more"; held.clear(); return; }
		if (dir == held || dir.compare(0, held.size() + 1, held + "/") == 0) { message = "A folder can't go into itself"; return; }
		if (lstat(to.c_str(), &st) == 0) { message = "That name is already here"; return; }
		const std::vector<std::string> argv = moving ? std::vector<std::string>{ "mv", "--", held, to } :
			std::vector<std::string>{ "cp", "-R", "--", held, to };
		if (job.start(argv)) message = moving ? "Moving..." : "Copying...";
		held.clear();
	}
	else card = sure = false;
}

bool Files::tick()
{
	if (!job.poll()) return false;
	message = job.ok() ? "Done" : "That didn't work. Is the card full?";
	read();
	return true;
}

bool Files::key(Key k)
{
	if (busy()) return true;
	if (card)
	{
		const std::vector<std::string> a = actions();
		if (k == Key::Up && pick > 0) { pick--; sure = false; }
		if (k == Key::Down && pick + 1 < (int)a.size()) { pick++; sure = false; }
		if (k == Key::A) act(a[std::min(pick, (int)a.size() - 1)]);
		if (k == Key::B || k == Key::Y) card = sure = false;
		return true;
	}
	message.clear();
	if (k == Key::Up && sel > 0) sel--;
	if (k == Key::Down && sel + 1 < (int)list.size()) sel++;
	if (k == Key::L) sel = std::max(0, sel - SHOWN);
	if (k == Key::R) sel = std::max(0, std::min((int)list.size() - 1, sel + SHOWN));
	if (k == Key::Y) { card = true; sure = false; pick = (int)actions().size() - 1; }
	if (k == Key::A && !list.empty() && list[sel].folder) { dir = chosen(); sel = top = 0; read(); }
	if (k == Key::B)
	{
		if (dir == sys.data()) return false;
		const std::string was = baseName(dir);
		dir = dir.substr(0, dir.rfind('/'));
		sel = top = 0;
		read();
		for (int i = 0; i < (int)list.size(); i++) if (list[i].name == was) sel = i;
	}
	top = std::max(0, std::max(sel - SHOWN + 1, std::min(top, sel)));
	return true;
}

void Files::tap(float x, float y)
{
	if (busy() || x < 16 || x >= aurora::W - 16) return;
	if (card)
	{
		const std::vector<std::string> a = actions();
		const int i = y >= CARD_Y ? (int)((y - CARD_Y) / CARD_STEP) : -1;
		if (i < 0 || i >= (int)a.size()) return;
		if (i != pick) { pick = i; sure = false; }
		else act(a[i]);
		return;
	}
	const int i = y >= LIST_Y && y < LIST_Y + SHOWN * LIST_STEP ? top + (int)((y - LIST_Y) / LIST_STEP) : -1;
	if (i < 0 || i >= (int)list.size()) return;
	if (i != sel) { sel = i; message.clear(); }
	else key(Key::A);
}

void Files::draw(aurora::Canvas& upper, aurora::Canvas& lower, const aurora::Status& s)
{
	using namespace aurora;
	art->background(upper, art->topBg);
	art->text(upper, art->bold, s.date, 22, 14, 20, SUB);
	art->text(upper, art->heavy, s.clock, W / 2, 12, 24, INK, 1);
	if (s.battery >= 0) art->text(upper, art->bold, (s.charging ? "+ " : "") + std::to_string(s.battery) + "%", W - 22, 14, 20, SUB, 2);
	art->text(upper, art->heavy, "Files", W / 2, 80, 44, INK, 1);
	const std::string where = dir == sys.data() ? "Your card" : dir.substr(sys.data().size() + 1);
	art->text(upper, art->bold, where, W / 2, 150, 20, SUB, 1, W - 40);
	if (!list.empty())
	{
		art->text(upper, art->heavy, list[sel].name, W / 2, 220, 28, INK, 1, W - 40);
		art->text(upper, art->bold, list[sel].folder ? "Folder" : bytes(list[sel].size), W / 2, 266, 20, SUB, 1);
	}
	else art->text(upper, art->heavy, "This folder is empty", W / 2, 220, 28, INK, 1);
	art->text(upper, art->heavy, message, W / 2, 330, 20, ACCENT, 1, W - 40);
	art->text(upper, art->bold, "A open     B back     Y copy, move, delete", W / 2, 430, 18, SUB, 1);

	Pen p(lower);
	art->background(lower, art->bottomBg);
	if (card)
	{
		const std::vector<std::string> a = actions();
		for (int i = 0; i < (int)a.size(); i++)
		{
			const float y = CARD_Y + i * CARD_STEP;
			const bool on = i == std::min(pick, (int)a.size() - 1);
			p.box(80, y, W - 160, CARD_H, 22, on ? 0x44ffd86b : 0x1cffffff, on ? 4 : 2, on ? ACCENT : 0x26ffffff);
			art->text(lower, art->heavy, a[i], W / 2, y + 18, 24, INK, 1);
		}
		return;
	}
	for (int i = top; i < (int)list.size() && i < top + SHOWN; i++)
	{
		const float y = LIST_Y + (i - top) * LIST_STEP;
		const bool on = i == sel;
		p.box(16, y, W - 32, LIST_H, 14, on ? 0x44ffd86b : 0x1cffffff, on ? 3 : 2, on ? ACCENT : 0x26ffffff);
		if (list[i].folder)
		{
			p.box(34, y + 17, 17, 9, 3, INK);
			p.box(34, y + 21, 34, 22, 4, INK);
		}
		else p.box(39, y + 14, 24, 30, 4, 0x80ffffff);
		art->text(lower, art->heavy, list[i].name, 86, y + 16, 20, INK, 0, W - 220);
		if (!list[i].folder) art->text(lower, art->bold, bytes(list[i].size), W - 36, y + 17, 16, SUB, 2);
	}
}

}
