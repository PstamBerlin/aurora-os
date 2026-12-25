#include "pages.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <dirent.h>
#include <unistd.h>
#include "../aurora/draw.h"

namespace menu {

using aurora::Key;
using aurora::Pen;

namespace {
const int SHOWN = 6, LINES = 13;
const float LIST_Y = 12, LIST_STEP = 76, LIST_H = 68, KEY_Y = 130, KEY_STEP = 62, KEY_H = 54, TEXT_SIZE = 18;

void head(aurora::Art& art, aurora::Canvas& c, const aurora::Status& s)
{
	art.background(c, art.topBg);
	art.text(c, art.bold, s.date, 22, 14, 20, aurora::SUB);
	art.text(c, art.heavy, s.clock, aurora::W / 2, 12, 24, aurora::INK, 1);
	if (s.battery >= 0) art.text(c, art.bold, (s.charging ? "+ " : "") + std::to_string(s.battery) + "%", aurora::W - 22, 14, 20, aurora::SUB, 2);
}

// the last character, whole (a letter with an umlaut is two bytes)
void dropLast(std::string& s)
{
	if (s.empty()) return;
	size_t at = s.size() - 1;
	while (at > 0 && ((unsigned char)s[at] & 0xc0) == 0x80) at--;
	s.erase(at);
}

// what aurora-mail said went wrong, without its "error: "
std::string problem(const std::string& out)
{
	std::string line = out.substr(0, out.find('\n'));
	if (line.compare(0, 7, "error: ") == 0) line.erase(0, 7);
	return line.empty() ? "That didn't work" : line;
}

void removeAll(const std::string& dir)
{
	if (DIR* d = opendir(dir.c_str()))
	{
		while (dirent* e = readdir(d)) if (e->d_name[0] != '.') unlink((dir + "/" + e->d_name).c_str());
		closedir(d);
		rmdir(dir.c_str());
	}
}

// the three buttons under a mail, and the two that move its text
struct Button { const char* name; float x, y, w, h; };
const Button BUTTONS[] = {{"Reply", 16, 20, 296, 100}, {"Picture", 328, 20, 296, 100}, {"Up", 16, 140, 296, 150}, {"Down", 328, 140, 296, 150},
	{"Back", 16, 310, 608, 100}};
}

Mail::Mail(System& sys, const std::string& assets) : sys(sys), art(new aurora::Art(assets)) {}
Mail::~Mail() { leaveMail(); }

std::string Mail::tool() const { return sys.root.empty() ? "aurora-mail" : sys.root + "/usr/bin/aurora-mail"; }
// where the mail being read is: in memory (/run), gone when it is left and when the handheld goes off
std::string Mail::folder() const { return sys.root + "/run/banana/mail"; }

void Mail::run(Doing what, const std::vector<std::string>& args, const std::string& say, const std::string& input)
{
	if (job.running()) return;
	std::vector<std::string> argv = { tool() };
	argv.insert(argv.end(), args.begin(), args.end());
	if (!job.start(argv, input)) { message = "Mail couldn't start"; return; }
	doing = what;
	message = say;
}

void Mail::open()
{
	leaveMail();
	at = Loading;
	list.clear();
	sel = top = 0;
	sure = false;
	for (std::string& f : fields) f.clear();
	run(Asking, { "status" }, "");
}

void Mail::refresh() { at = Inbox; run(Listing, { "list", "30" }, "Looking for new mail..."); }

void Mail::leaveMail()
{
	removeAll(folder());
	shots.clear(); lines.clear(); text.clear();
	shown = aurora::Picture();
	lineWidth = 0;
}

void Mail::read()
{
	if (sel >= (int)list.size()) return;
	leaveMail();
	run(Fetching, { "read", list[sel].uid, folder() }, "Opening...");
}

void Mail::write(bool reply)
{
	for (std::string& f : fields) f.clear();
	answering.clear();
	if (reply)
	{
		fields[0] = replyTo.empty() ? from : replyTo;
		// just the address of "Name <a@b.c>"
		const size_t open = fields[0].rfind('<'), close = fields[0].find('>', open == std::string::npos ? 0 : open);
		if (open != std::string::npos && close != std::string::npos) fields[0] = fields[0].substr(open + 1, close - open - 1);
		fields[1] = subject.compare(0, 4, "Re: ") == 0 || subject.compare(0, 4, "RE: ") == 0 ? subject : "Re: " + subject;
		answering = id;
	}
	at = Writing;
	field = reply ? 2 : 0;
	row = 1; col = 0; shift = symbols = false;
	message.clear();
}

void Mail::submit()
{
	if (job.running()) return;
	if (at == Setup)
	{
		if (fields[0].empty() || fields[1].empty()) { message = "Type the address and the app password"; return; }
		run(LoggingIn, { "login" }, "Logging in...", fields[0] + "\n" + fields[1] + "\n");
		// (given to aurora-mail: not kept here a moment longer)
		std::fill(fields[1].begin(), fields[1].end(), ' ');
		fields[1].clear();
	}
	else if (at == Writing)
	{
		if (fields[0].find('@') == std::string::npos) { message = "Who is it for? Type an address"; field = 0; return; }
		if (fields[2].empty()) { message = "The mail has no text yet"; field = 2; return; }
		std::string one = fields[1];
		for (char& c : one) if (c == '\n' || c == '\r') c = ' ';
		std::string in = "to: " + fields[0] + "\nsubject: " + one + "\n";
		if (!answering.empty()) in += "reply: " + answering + "\n";
		run(Sending, { "send" }, "Sending...", in + "\n" + fields[2] + "\n");
	}
}

void Mail::done()
{
	const std::string& out = job.output();
	const Doing what = doing;
	doing = Nothing;
	message.clear();
	if (what == Asking)
	{
		const size_t eq = out.find("account=");
		account = eq == std::string::npos ? "" : out.substr(eq + 8, out.find('\n', eq) - eq - 8);
		if (!job.ok()) { at = Setup; message = "Mail isn't in this system"; }
		else if (account.empty()) { at = Setup; field = 0; row = 1; col = 0; shift = symbols = false; }
		else refresh();
	}
	else if (what == LoggingIn)
	{
		if (job.ok()) { account = fields[0]; fields[0].clear(); refresh(); }
		else message = problem(out);
	}
	else if (what == LoggingOut) { account.clear(); list.clear(); at = Setup; field = 0; }
	else if (what == Listing)
	{
		if (!job.ok()) { message = problem(out); return; }
		list.clear();
		std::istringstream in(out);
		for (std::string line; std::getline(in, line);)
		{
			std::vector<std::string> cell;
			for (size_t a = 0;;) { const size_t tab = line.find('\t', a); cell.push_back(line.substr(a, tab - a)); if (tab == std::string::npos) break; a = tab + 1; }
			if (cell.size() < 5) continue;
			Row r;
			r.uid = cell[0]; r.seen = cell[1] == "1"; r.date = cell[2]; r.from = cell[3]; r.subject = cell[4];
			list.push_back(r);
		}
		sel = std::min(sel, std::max(0, (int)list.size() - 1));
		message = list.empty() ? "No mail in the inbox" : "";
	}
	else if (what == Fetching)
	{
		if (!job.ok()) { message = problem(out); return; }
		std::ifstream f(folder() + "/mail.txt");
		from.clear(); to.clear(); subject.clear(); date.clear(); replyTo.clear(); id.clear(); text.clear();
		std::string line;
		while (std::getline(f, line) && !line.empty())
		{
			auto is = [&](const char* k, std::string& into) { const size_t n = strlen(k); if (line.compare(0, n, k) == 0) { into = line.substr(n); return true; } return false; };
			std::string file;
			if (is("from: ", from) || is("to: ", to) || is("subject: ", subject) || is("date: ", date) || is("reply-to: ", replyTo) || is("id: ", id)) continue;
			if (is("file: ", file))
			{
				// (the picture's file is the last cell, when there is one)
				const size_t tab = file.rfind('\t');
				if (tab != std::string::npos && tab + 1 < file.size()) shots.push_back(file.substr(tab + 1));
			}
		}
		std::ostringstream rest;
		rest << f.rdbuf();
		text = rest.str();
		while (!text.empty() && text.back() == '\n') text.pop_back();
		if (text.size() > 200000) text.resize(200000);	// (a very long mail: its start)
		if (sel < (int)list.size()) list[sel].seen = true;
		at = Reading;
		scroll = shot = 0;
	}
	else if (what == Sending)
	{
		if (!job.ok()) { message = problem(out); return; }
		for (std::string& f : fields) f.clear();
		at = text.empty() && from.empty() ? Inbox : (answering.empty() ? Inbox : Reading);
		message = "Sent";
	}
}

bool Mail::tick()
{
	if (!job.poll()) return false;
	done();
	return true;
}

std::vector<std::vector<std::string>> Mail::keys() const
{
	std::vector<std::vector<std::string>> k;
	if (symbols)
		k = {{"!", "?", "#", "$", "%", "&", "*", "(", ")", "="}, {"-", "_", "+", "/", ":", ";", "'", "\"", "<", ">"},
			{"\xc3\xa4", "\xc3\xb6", "\xc3\xbc", "\xc3\x9f", "\xe2\x82\xac", "[", "]", "{", "}"}, {"~", "^", "|", "\\", "`"}};
	else
	{
		for (const char* r : {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm,.@"})
		{
			std::vector<std::string> out;
			for (const char* c = r; *c; c++) out.push_back(std::string(1, shift ? (char)toupper((unsigned char)*c) : *c));
			k.push_back(out);
		}
	}
	k.push_back({ shift ? "abc" : "ABC", symbols ? "123" : "#+=", "Space", at == Writing && field == 2 ? "Enter" : "Next", "Delete", at == Setup ? "Log in" : "Send" });
	return k;
}

void Mail::keyBox(int r, int c, float& x, float& y, float& w, float& h) const
{
	const int n = (int)keys()[r].size();
	w = r == 4 ? 100 : 58;
	const float step = w + 4;
	x = (aurora::W - (n * step - 4)) / 2 + c * step;
	y = KEY_Y + r * KEY_STEP;
	h = KEY_H;
}

void Mail::press()
{
	const std::string k = keys()[row][col];
	std::string& f = fields[field];
	const size_t most = at == Writing && field == 2 ? 20000 : 200;
	if (row < 4) { if (f.size() < most) f += k; if (shift) shift = false; return; }
	if (col == 0) shift = !shift;
	else if (col == 1) symbols = !symbols;
	else if (col == 2) { if (f.size() < most) f += ' '; }
	else if (col == 3) { if (at == Writing && field == 2) { if (f.size() < most) f += '\n'; } else field = (field + 1) % fieldCount(); }
	else if (col == 4) dropLast(f);
	else submit();
}

void Mail::start() { if (typing()) submit(); }

bool Mail::key(Key k)
{
	if (job.running() && k != Key::B) return true;	// (one thing at a time)
	if (k != Key::L) sure = false;
	if (typing())
	{
		if (k == Key::Up) row = (row + 4) % 5;
		if (k == Key::Down) row = (row + 1) % 5;
		const int n = (int)keys()[row].size();
		col = std::min(col, n - 1);
		if (k == Key::Left) col = (col + n - 1) % n;
		if (k == Key::Right) col = (col + 1) % n;
		if (k == Key::A) press();
		if (k == Key::Y) shift = !shift;
		if (k == Key::L) field = (field + fieldCount() - 1) % fieldCount();
		if (k == Key::R) field = (field + 1) % fieldCount();
		if (k == Key::B)
		{
			if (!fields[field].empty()) dropLast(fields[field]);
			else if (at == Setup) return false;
			else
			{
				// an empty field: back to where the writing started, unless something is typed elsewhere
				if (fields[2].empty()) { at = answering.empty() ? Inbox : Reading; message.clear(); }
				else message = "The mail has text: delete it to leave, or START sends it";
			}
		}
		col = std::min(col, (int)keys()[row].size() - 1);
		return true;
	}
	if (at == Loading) return k != Key::B;
	if (at == Picture)
	{
		if (k == Key::B || k == Key::A) at = Reading;
		if ((k == Key::Right || k == Key::Y) && !shots.empty()) { shot = (shot + 1) % (int)shots.size(); shown = aurora::image(shots[shot]); }
		if (k == Key::Left && !shots.empty()) { shot = (shot + (int)shots.size() - 1) % (int)shots.size(); shown = aurora::image(shots[shot]); }
		return true;
	}
	if (at == Reading)
	{
		const int most = std::max(0, (int)lines.size() - LINES);
		if (k == Key::Up) scroll = std::max(0, scroll - 4);
		if (k == Key::Down) scroll = std::min(most, scroll + 4);
		if (k == Key::X) write(true);
		if (k == Key::Y && !shots.empty()) { shown = aurora::image(shots[shot]); at = Picture; }
		if (k == Key::B) { leaveMail(); at = Inbox; message.clear(); }
		return true;
	}
	// the inbox
	if (k == Key::B) return false;
	if (k == Key::Up && sel > 0) sel--;
	if (k == Key::Down && sel + 1 < (int)list.size()) sel++;
	if (k == Key::A) read();
	if (k == Key::X) { from.clear(); text.clear(); write(false); }
	if (k == Key::Y) refresh();
	if (k == Key::L)
	{
		// logging out takes two presses
		if (!sure) { sure = true; message = "L again logs out of " + account; }
		else { sure = false; run(LoggingOut, { "logout" }, "Logging out..."); }
	}
	top = std::max(sel - SHOWN + 1, std::min(top, sel));
	return true;
}

void Mail::tap(float x, float y)
{
	if (job.running()) return;
	if (typing())
	{
		const auto all = keys();
		for (int r = 0; r < (int)all.size(); r++)
			for (int c = 0; c < (int)all[r].size(); c++)
			{
				float bx, by, w, h;
				keyBox(r, c, bx, by, w, h);
				if (x >= bx && x < bx + w && y >= by && y < by + h) { row = r; col = c; press(); return; }
			}
		// the three fields' names above the keys
		if (y < KEY_Y - 10) field = std::min(fieldCount() - 1, (int)(x / (aurora::W / fieldCount())));
		return;
	}
	if (at == Picture) { at = Reading; return; }
	if (at == Reading)
	{
		for (const Button& b : BUTTONS)
			if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h)
			{
				const std::string n = b.name;
				key(n == "Reply" ? Key::X : n == "Picture" ? Key::Y : n == "Up" ? Key::Up : n == "Down" ? Key::Down : Key::B);
				return;
			}
		return;
	}
	if (at != Inbox) return;
	const int i = y >= LIST_Y && y < LIST_Y + SHOWN * LIST_STEP ? top + (int)((y - LIST_Y) / LIST_STEP) : -1;
	if (i < 0 || i >= (int)list.size()) return;
	// the first tap chooses, the next one opens
	if (i != sel) sel = i;
	else read();
}

// the mail's text in lines that fit the top screen (made again when the canvas is another size)
void Mail::wrap(aurora::Canvas& c)
{
	if (lineWidth == c.w && !lines.empty()) return;
	lineWidth = c.w;
	lines.clear();
	const float s = c.w / aurora::W;
	const int px = (int)(TEXT_SIZE * s);
	const float most = (aurora::W - 48) * s;
	std::istringstream in(text);
	for (std::string para; std::getline(in, para);)
	{
		std::string line, word;
		auto put = [&](const std::string& w)
		{
			const std::string tried = line.empty() ? w : line + " " + w;
			if (art->width(art->bold, tried, px) <= most) { line = tried; return; }
			if (!line.empty()) { lines.push_back(line); line.clear(); }
			// a word wider than the screen (a long link) is cut where it has to be
			std::string part;
			for (size_t i = 0; i < w.size();)
			{
				size_t n = 1;
				while (i + n < w.size() && ((unsigned char)w[i + n] & 0xc0) == 0x80) n++;
				if (!part.empty() && art->width(art->bold, part + w.substr(i, n), px) > most) { lines.push_back(part); part.clear(); }
				part += w.substr(i, n);
				i += n;
			}
			line = part;
		};
		std::istringstream words(para);
		while (words >> word) put(word);
		lines.push_back(line);
		if (lines.size() > 4000) break;
	}
}

void Mail::draw(aurora::Canvas& upper, aurora::Canvas& lower, const aurora::Status& s)
{
	using namespace aurora;
	Pen p(lower);
	if (at == Picture && !shown.empty())
	{
		// the picture whole, as large as the screen takes it
		const float scale = std::min((float)upper.w / shown.w, (float)upper.h / shown.h);
		const int w = std::max(1, (int)(shown.w * scale)), h = std::max(1, (int)(shown.h * scale)), ox = (upper.w - w) / 2, oy = (upper.h - h) / 2;
		std::fill(upper.px.begin(), upper.px.end(), 0xff000000u);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
				upper.px[(size_t)(oy + y) * upper.w + ox + x] = 0xff000000u | shown.px[(size_t)(y * shown.h / h) * shown.w + x * shown.w / w];
	}
	else
	{
		head(*art, upper, s);
		if (at == Reading || at == Picture)
		{
			wrap(upper);
			art->text(upper, art->heavy, subject.empty() ? "(no subject)" : subject, 24, 48, 24, INK, 0, W - 48);
			art->text(upper, art->bold, from, 24, 82, 17, ACCENT, 0, W - 190);
			// "Fri, 25 Dec 2026 10:00:00 +0100" as "25 Dec 2026 10:00"
			std::string when = date.substr(date.find(", ") == std::string::npos ? 0 : date.find(", ") + 2);
			when = when.substr(0, when.rfind(' '));
			if (std::count(when.begin(), when.end(), ':') == 2) when = when.substr(0, when.rfind(':'));
			art->text(upper, art->bold, when, W - 24, 82, 15, SUB, 2, 170);
			for (int i = 0; i < LINES && scroll + i < (int)lines.size(); i++)
				art->text(upper, art->bold, lines[scroll + i], 24, 116 + i * 24, TEXT_SIZE, INK);
			const std::string more = (int)lines.size() > scroll + LINES ? "Down for more     " : "";
			art->text(upper, art->bold, !message.empty() ? message : more + "X reply" + (shots.empty() ? "" : "     Y picture") + "     B back", W / 2, 440, 17, SUB, 1, W - 40);
		}
		else if (typing())
		{
			art->text(upper, art->heavy, at == Setup ? "Mail" : answering.empty() ? "New mail" : "Reply", W / 2, 46, 34, INK, 1);
			const char* const setup[] = {"Mail address", "App password"};
			const char* const writing[] = {"To", "Subject", "Text"};
			float y = 100;
			for (int i = 0; i < fieldCount(); i++)
			{
				const bool on = i == field, big = at == Writing && i == 2;
				art->text(upper, art->bold, at == Setup ? setup[i] : writing[i], 30, y, 16, on ? ACCENT : SUB);
				std::string shownText = fields[i];
				// a password: only the letter just typed is readable
				if (at == Setup && i == 1 && !shownText.empty()) shownText = std::string(shownText.size() - 1, '*') + shownText.back();
				if (big)
				{
					// the end of the text: its last lines
					std::vector<std::string> tail;
					std::istringstream in(shownText + (on ? "_" : ""));
					for (std::string l; std::getline(in, l);) tail.push_back(l);
					const int from = std::max(0, (int)tail.size() - 7);
					for (int k = from; k < (int)tail.size(); k++) art->text(upper, art->bold, tail[k], 30, y + 24 + (k - from) * 24, 18, INK, 0, W - 60);
				}
				else art->text(upper, art->heavy, shownText.empty() && !on ? "-" : shownText + (on ? "_" : ""), 30, y + 22, 22, INK, 0, W - 60);
				y += 64;
			}
			if (at == Setup && message.empty())
				art->text(upper, art->bold, "Gmail wants an app password, made in your Google account", W / 2, 250, 17, SUB, 1, W - 40);
			art->text(upper, art->bold, !message.empty() ? message : std::string("A type     B delete     L R field     START ") + (at == Setup ? "log in" : "send"), W / 2, 440, 17, message.empty() ? SUB : ACCENT, 1, W - 40);
		}
		else
		{
			art->text(upper, art->heavy, "Mail", W / 2, 90, 48, INK, 1);
			art->text(upper, art->heavy, account, W / 2, 180, 24, INK, 1, W - 60);
			int fresh = 0;
			for (const Row& r : list) if (!r.seen) fresh++;
			art->text(upper, art->bold, !message.empty() ? message : fresh ? std::to_string(fresh) + " new" : at == Loading ? "" : "Nothing new", W / 2, 236, 20, message.empty() ? SUB : ACCENT, 1, W - 40);
			if (at == Inbox) art->text(upper, art->bold, "A read     X write     Y look again     L log out     B back", W / 2, 440, 17, SUB, 1, W - 30);
		}
	}

	art->background(lower, art->bottomBg);
	if (typing())
	{
		const auto all = keys();
		for (int r = 0; r < (int)all.size(); r++)
			for (int c = 0; c < (int)all[r].size(); c++)
			{
				float x, y, w, h;
				keyBox(r, c, x, y, w, h);
				const bool on = r == row && c == col;
				p.box(x, y, w, h, 12, on ? 0x55ffd86b : 0x24ffffff, on ? 3 : 1, on ? ACCENT : 0x26ffffff);
				art->text(lower, art->heavy, all[r][c], x + w / 2, y + 13, r == 4 ? 18 : 24, INK, 1, w - 8);
			}
		const char* const setup[] = {"Address", "Password"};
		const char* const writing[] = {"To", "Subject", "Text"};
		for (int i = 0; i < fieldCount(); i++)
		{
			const float w = (W - 32) / fieldCount(), x = 16 + i * w;
			p.box(x + 4, 30, w - 8, 60, 14, i == field ? 0x44ffd86b : 0x1cffffff, i == field ? 3 : 1, i == field ? ACCENT : 0x26ffffff);
			art->text(lower, art->heavy, at == Setup ? setup[i] : writing[i], x + w / 2, 48, 20, INK, 1);
		}
		return;
	}
	if (at == Reading || at == Picture)
	{
		for (const Button& b : BUTTONS)
		{
			std::string name = b.name;
			const bool off = name == "Picture" && shots.empty();
			if (name == "Picture") name = shots.empty() ? "No pictures" : at == Picture ? "Picture " + std::to_string(shot + 1) + " of " + std::to_string(shots.size()) : shots.size() == 1 ? "Picture" : std::to_string(shots.size()) + " pictures";
			p.box(b.x, b.y, b.w, b.h, 18, off ? 0x10ffffff : 0x24ffffff, 2, 0x26ffffff);
			art->text(lower, art->heavy, name, b.x + b.w / 2, b.y + b.h / 2 - 13, 24, off ? SUB : INK, 1, b.w - 20);
		}
		return;
	}
	for (int i = top; i < (int)list.size() && i < top + SHOWN; i++)
	{
		const Row& r = list[i];
		const float y = LIST_Y + (i - top) * LIST_STEP;
		const bool on = i == sel;
		p.box(16, y, W - 32, LIST_H, 16, on ? 0x44ffd86b : 0x1cffffff, on ? 3 : 2, on ? ACCENT : 0x26ffffff);
		// a mail not read yet has a dot, and its sender stands out
		if (!r.seen) p.box(30, y + 18, 12, 12, 6, ACCENT);
		art->text(lower, art->heavy, r.from, r.seen ? 34 : 52, y + 10, 20, r.seen ? SUB : INK, 0, W - 220);
		art->text(lower, art->bold, r.date, W - 34, y + 12, 16, SUB, 2);
		art->text(lower, art->bold, r.subject.empty() ? "(no subject)" : r.subject, 34, y + 38, 17, r.seen ? SUB : INK, 0, W - 80);
	}
}

}
