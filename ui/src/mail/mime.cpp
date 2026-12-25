#include "mime.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

namespace mail {
namespace {

std::string lower(std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; }
std::string trim(const std::string& s)
{
	size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
	return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

void utf8(std::string& out, unsigned c)
{
	if (c < 0x80) out += (char)c;
	else if (c < 0x800) { out += (char)(0xc0 | c >> 6); out += (char)(0x80 | (c & 63)); }
	else if (c < 0x10000) { out += (char)(0xe0 | c >> 12); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
	else if (c < 0x110000) { out += (char)(0xf0 | c >> 18); out += (char)(0x80 | (c >> 12 & 63)); out += (char)(0x80 | (c >> 6 & 63)); out += (char)(0x80 | (c & 63)); }
}

// what isn't UTF-8 becomes "?": a broken byte would stop the text being drawn
std::string cleanUtf8(const std::string& s)
{
	std::string out;
	for (size_t i = 0; i < s.size();)
	{
		const unsigned char c = s[i];
		const int n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 0;
		bool ok = n > 0 && i + n <= s.size();
		for (int k = 1; ok && k < n; k++) ok = ((unsigned char)s[i + k] & 0xc0) == 0x80;
		if (ok) { out.append(s, i, n); i += n; } else { out += '?'; i++; }
	}
	return out;
}

std::string unquoted(const std::string& s, bool header)
{
	std::string out;
	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] == '=' && i + 2 < s.size() + 0 && isxdigit((unsigned char)s[i + 1]) && i + 2 < s.size() && isxdigit((unsigned char)s[i + 2]))
		{ out += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
		else if (s[i] == '=' && !header && i + 1 < s.size() && (s[i + 1] == '\n' || s[i + 1] == '\r'))
		{ i++; if (s[i] == '\r' && i + 1 < s.size() && s[i + 1] == '\n') i++; }	// a line that goes on
		else if (s[i] == '_' && header) out += ' ';
		else out += s[i];
	}
	return out;
}

// name="value" (or name=value) of a header like Content-Type
std::string param(const std::string& header, const char* name)
{
	const std::string l = lower(header), key = std::string(name) + "=";
	size_t at = 0;
	while ((at = l.find(key, at)) != std::string::npos)
	{
		if (at && (isalnum((unsigned char)l[at - 1]) || l[at - 1] == '-')) { at += key.size(); continue; }
		at += key.size();
		if (at < header.size() && header[at] == '"')
		{
			const size_t end = header.find('"', at + 1);
			return header.substr(at + 1, end == std::string::npos ? std::string::npos : end - at - 1);
		}
		const size_t end = header.find_first_of("; \t\r\n", at);
		return header.substr(at, end == std::string::npos ? std::string::npos : end - at);
	}
	return "";
}

struct Head { std::string name, value; };
// the header lines up to the first empty one (a line that starts with a blank goes on from the one before)
std::vector<Head> headers(const std::string& raw, size_t from, size_t to, size_t& body)
{
	std::vector<Head> out;
	size_t at = from;
	body = to;
	while (at < to)
	{
		size_t end = raw.find('\n', at);
		if (end == std::string::npos || end > to) end = to;
		std::string line = raw.substr(at, end - at);
		if (!line.empty() && line.back() == '\r') line.pop_back();
		at = end < to ? end + 1 : to;
		if (line.empty()) { body = at; break; }
		if ((line[0] == ' ' || line[0] == '\t') && !out.empty()) { out.back().value += " " + trim(line); continue; }
		const size_t colon = line.find(':');
		if (colon == std::string::npos) continue;
		out.push_back({lower(line.substr(0, colon)), trim(line.substr(colon + 1))});
	}
	return out;
}
std::string get(const std::vector<Head>& h, const char* name)
{
	for (const Head& x : h) if (x.name == name) return x.value;
	return "";
}

std::string decoded(const std::string& body, const std::string& encoding)
{
	const std::string e = lower(trim(encoding));
	std::string out;
	if (e == "base64") { unbase64(body, out); return out; }
	if (e == "quoted-printable") return unquoted(body, false);
	return body;
}

struct Found { std::string plain, html; bool hasPlain = false, hasHtml = false; };

void walk(const std::string& raw, size_t from, size_t to, int depth, Found& found, std::vector<Attachment>& files, int& count)
{
	size_t body;
	const std::vector<Head> h = headers(raw, from, to, body);
	const std::string ct = get(h, "content-type"), type = lower(trim(ct.substr(0, ct.find(';'))));
	const std::string disposition = get(h, "content-disposition");
	if (type.compare(0, 10, "multipart/") == 0 && depth < 8)
	{
		const std::string mark = "--" + param(ct, "boundary");
		if (mark.size() == 2) return;
		// each part lies between two lines that are the boundary; "--boundary--" ends them
		size_t at = raw.find(mark, body), start = std::string::npos;
		while (at != std::string::npos && at < to)
		{
			const bool lineStart = at == 0 || raw[at - 1] == '\n';
			if (lineStart)
			{
				if (start != std::string::npos)
				{
					size_t end = at;
					if (end > start && raw[end - 1] == '\n') end--;
					if (end > start && raw[end - 1] == '\r') end--;
					walk(raw, start, end, depth + 1, found, files, count);
				}
				if (raw.compare(at + mark.size(), 2, "--") == 0) break;
				start = raw.find('\n', at);
				if (start == std::string::npos) break;
				start++;
			}
			at = raw.find(mark, at + mark.size());
		}
		return;
	}
	count++;
	std::string data = decoded(raw.substr(body, to - body), get(h, "content-transfer-encoding"));
	std::string name = decodeWords(param(disposition, "filename"));
	if (name.empty()) name = decodeWords(param(ct, "name"));
	const bool attached = lower(disposition).compare(0, 10, "attachment") == 0 || !name.empty();
	const bool text = type.empty() || type == "text/plain", html = type == "text/html";
	if (!attached && text && !found.hasPlain) { found.plain = toUtf8(data, param(ct, "charset")); found.hasPlain = true; }
	else if (!attached && html && !found.hasHtml) { found.html = toUtf8(data, param(ct, "charset")); found.hasHtml = true; }
	else
	{
		Attachment a;
		a.index = count;
		a.type = type.empty() ? "text/plain" : type;
		a.name = name;
		a.data.swap(data);
		files.push_back(std::move(a));
	}
}

// 0x80 to 0x9f of Windows-1252 (0: not used)
const unsigned short CP1252[32] = {0x20ac, 0, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0,
	0x17d, 0, 0, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0, 0x17e, 0x178};

const struct { const char* name; unsigned code; } ENTITIES[] = {{"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''},
	{"nbsp", ' '}, {"auml", 0xe4}, {"ouml", 0xf6}, {"uuml", 0xfc}, {"Auml", 0xc4}, {"Ouml", 0xd6}, {"Uuml", 0xdc}, {"szlig", 0xdf},
	{"euro", 0x20ac}, {"copy", 0xa9}, {"reg", 0xae}, {"hellip", 0x2026}, {"ndash", 0x2013}, {"mdash", 0x2014}, {"lsquo", 0x2018},
	{"rsquo", 0x2019}, {"ldquo", 0x201c}, {"rdquo", 0x201d}, {"bdquo", 0x201e}, {"laquo", 0xab}, {"raquo", 0xbb}, {"eacute", 0xe9},
	{"egrave", 0xe8}, {"agrave", 0xe0}, {"aacute", 0xe1}, {"ccedil", 0xe7}, {"ntilde", 0xf1}, {"middot", 0xb7}, {"bull", 0x2022},
	{"trade", 0x2122}, {"deg", 0xb0}, {"zwnj", 0x200c}, {"shy", 0}};

}

std::string base64(const std::string& s)
{
	static const char* const A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	for (size_t i = 0; i < s.size(); i += 3)
	{
		const unsigned n = (unsigned char)s[i] << 16 | (i + 1 < s.size() ? (unsigned char)s[i + 1] << 8 : 0) | (i + 2 < s.size() ? (unsigned char)s[i + 2] : 0);
		out += A[n >> 18]; out += A[n >> 12 & 63];
		out += i + 1 < s.size() ? A[n >> 6 & 63] : '=';
		out += i + 2 < s.size() ? A[n & 63] : '=';
	}
	return out;
}

bool unbase64(const std::string& text, std::string& out)
{
	unsigned acc = 0;
	int bits = 0;
	out.clear();
	for (unsigned char c : text)
	{
		int v;
		if (c >= 'A' && c <= 'Z') v = c - 'A';
		else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
		else if (c >= '0' && c <= '9') v = c - '0' + 52;
		else if (c == '+' || c == '-') v = 62;
		else if (c == '/' || c == '_') v = 63;
		else if (c == '=') break;
		else if (isspace(c)) continue;
		else return false;
		acc = acc << 6 | v; bits += 6;
		if (bits >= 8) { bits -= 8; out += (char)(acc >> bits & 0xff); }
	}
	return true;
}

std::string toUtf8(const std::string& bytes, const std::string& charset)
{
	const std::string c = lower(trim(charset));
	if (c.empty() || c == "utf-8" || c == "utf8" || c == "us-ascii" || c == "ascii") return cleanUtf8(bytes);
	const bool latin1 = c == "iso-8859-1" || c == "latin1", latin9 = c == "iso-8859-15", win = c == "windows-1252" || c == "cp1252";
	std::string out;
	for (unsigned char b : bytes)
	{
		if (b < 0x80) { out += (char)b; continue; }
		if (!latin1 && !latin9 && !win) { out += '?'; continue; }
		unsigned u = b;
		if ((win || latin1) && b < 0xa0) u = CP1252[b - 0x80] ? CP1252[b - 0x80] : '?';	// (mail marked Latin-1 is often 1252)
		if (latin9) u = b == 0xa4 ? 0x20ac : b == 0xa6 ? 0x160 : b == 0xa8 ? 0x161 : b == 0xb4 ? 0x17d : b == 0xb8 ? 0x17e :
			b == 0xbc ? 0x152 : b == 0xbd ? 0x153 : b == 0xbe ? 0x178 : b;
		utf8(out, u);
	}
	return out;
}

std::string decodeWords(const std::string& h)
{
	std::string out;
	size_t at = 0;
	bool lastWasWord = false;
	while (at < h.size())
	{
		const size_t start = h.find("=?", at);
		if (start == std::string::npos) { out += h.substr(at); break; }
		const size_t q1 = h.find('?', start + 2), q2 = q1 == std::string::npos ? q1 : h.find('?', q1 + 1);
		const size_t end = q2 == std::string::npos ? q2 : h.find("?=", q2 + 1);
		if (end == std::string::npos || q2 != q1 + 2) { out += h.substr(at, start + 2 - at); at = start + 2; lastWasWord = false; continue; }
		// (blanks between two encoded words are not part of the text)
		const std::string between = h.substr(at, start - at);
		if (!(lastWasWord && trim(between).empty())) out += between;
		const std::string charset = h.substr(start + 2, q1 - start - 2), body = h.substr(q2 + 1, end - q2 - 1);
		std::string bytes;
		if (tolower((unsigned char)h[q1 + 1]) == 'b') unbase64(body, bytes); else bytes = unquoted(body, true);
		out += toUtf8(bytes, charset.substr(0, charset.find('*')));
		at = end + 2;
		lastWasWord = true;
	}
	return cleanUtf8(out);
}

std::string htmlToText(const std::string& html)
{
	std::string out;
	const std::string l = lower(html);
	for (size_t i = 0; i < html.size(); i++)
	{
		const char c = html[i];
		if (c == '<')
		{
			// what is inside a script or a style is never text
			for (const char* skip : {"script", "style", "head", "title"})
				if (l.compare(i + 1, strlen(skip), skip) == 0 && !isalnum((unsigned char)l[i + 1 + strlen(skip)]))
				{
					const size_t end = l.find(std::string("</") + skip, i);
					i = end == std::string::npos ? html.size() : end;
					break;
				}
			if (i >= html.size()) break;
			if (l.compare(i, 4, "<!--") == 0) { const size_t end = html.find("-->", i); i = end == std::string::npos ? html.size() : end + 2; continue; }
			size_t end = html.find('>', i);
			if (end == std::string::npos) break;
			std::string tag = l.substr(i + 1, end - i - 1);
			if (!tag.empty() && tag[0] == '/') tag.erase(0, 1);
			tag = tag.substr(0, tag.find_first_of(" \t\r\n/"));
			for (const char* brk : {"br", "p", "div", "tr", "li", "h1", "h2", "h3", "h4", "table", "blockquote"})
				if (tag == brk) { out += '\n'; break; }
			i = end;
		}
		else if (c == '&')
		{
			const size_t end = html.find(';', i);
			if (end != std::string::npos && end - i <= 10)
			{
				const std::string name = html.substr(i + 1, end - i - 1);
				unsigned code = 0xffffffff;
				if (name.size() > 1 && name[0] == '#') code = (unsigned)strtoul(name.c_str() + (tolower((unsigned char)name[1]) == 'x' ? 2 : 1), nullptr, tolower((unsigned char)name[1]) == 'x' ? 16 : 10);
				else for (const auto& e : ENTITIES) if (name == e.name) { code = e.code; break; }
				if (code != 0xffffffff) { if (code == 0xa0) code = ' '; if (code) utf8(out, code); i = end; continue; }
			}
			out += c;
		}
		else if (c == '\r' || c == '\n' || c == '\t') { if (out.empty() || (out.back() != ' ' && out.back() != '\n')) out += ' '; }
		else out += c;
	}
	// lines without blanks at their ends, and never more than one empty line in a row
	std::string tidy;
	size_t at = 0;
	int empty = 2;
	while (at <= out.size())
	{
		size_t end = out.find('\n', at);
		if (end == std::string::npos) end = out.size();
		const std::string line = trim(out.substr(at, end - at));
		if (line.empty()) { if (++empty <= 1) tidy += '\n'; }
		else { tidy += line + '\n'; empty = 0; }
		at = end + 1;
	}
	while (!tidy.empty() && tidy.back() == '\n') tidy.pop_back();
	return tidy;
}

Message parse(const std::string& raw)
{
	Message m;
	size_t body;
	const std::vector<Head> h = headers(raw, 0, raw.size(), body);
	m.from = decodeWords(get(h, "from"));
	m.to = decodeWords(get(h, "to"));
	m.subject = decodeWords(get(h, "subject"));
	m.date = get(h, "date");
	m.replyTo = decodeWords(get(h, "reply-to"));
	m.id = get(h, "message-id");
	Found found;
	int count = 0;
	walk(raw, 0, raw.size(), 0, found, m.files, count);
	m.text = found.hasPlain && !trim(found.plain).empty() ? found.plain : found.hasHtml ? htmlToText(found.html) : found.plain;
	// (the server's line ends)
	std::string t;
	for (char c : m.text) if (c != '\r') t += c;
	m.text = trim(t);
	return m;
}

std::string address(const std::string& header)
{
	const size_t open = header.rfind('<'), close = header.find('>', open == std::string::npos ? 0 : open);
	std::string a = open != std::string::npos && close != std::string::npos ? header.substr(open + 1, close - open - 1) : trim(header);
	a = trim(a);
	const size_t at = a.find('@');
	if (at == std::string::npos || at == 0 || at + 1 >= a.size()) return "";
	for (unsigned char c : a) if (c <= ' ' || c >= 0x7f || c == '<' || c == '>' || c == ',' || c == ';' || c == '"') return "";
	return a;
}

std::string compose(const Draft& d, const std::string& date, const std::string& id)
{
	auto header = [](const std::string& s)
	{
		// (never a line break from what was typed: it would start a header of its own)
		std::string clean;
		for (char c : s) clean += c == '\r' || c == '\n' ? ' ' : c;
		bool plain = true;
		for (unsigned char c : clean) if (c >= 0x80) plain = false;
		return plain ? clean : "=?UTF-8?B?" + base64(clean) + "?=";
	};
	const std::string from = address(d.from);
	std::string m = "From: <" + from + ">\r\nTo: <" + address(d.to) + ">\r\nSubject: " + header(d.subject) + "\r\nDate: " + date +
		"\r\nMessage-ID: <" + id + "@" + from.substr(from.find('@') + 1) + ">\r\n";
	if (!d.inReplyTo.empty() && d.inReplyTo.find_first_of("\r\n") == std::string::npos)
		m += "In-Reply-To: " + d.inReplyTo + "\r\nReferences: " + d.inReplyTo + "\r\n";
	m += "MIME-Version: 1.0\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Transfer-Encoding: base64\r\n\r\n";
	std::string text;
	for (size_t i = 0; i < d.text.size(); i++)
	{
		if (d.text[i] == '\n' && (i == 0 || d.text[i - 1] != '\r')) text += '\r';
		text += d.text[i];
	}
	const std::string b = base64(text);
	for (size_t i = 0; i < b.size(); i += 76) m += b.substr(i, 76) + "\r\n";
	return m;
}

namespace {

// IMAP's lists: ( ... ) of "strings", NIL, words and lists
struct Item { std::string text; bool list = false, nil = false; std::vector<Item> items; };
bool readItem(const std::string& s, size_t& at, Item& out, int depth)
{
	while (at < s.size() && s[at] == ' ') at++;
	if (at >= s.size() || depth > 12) return false;
	if (s[at] == '(')
	{
		out.list = true;
		at++;
		for (;;)
		{
			while (at < s.size() && s[at] == ' ') at++;
			if (at >= s.size()) return false;
			if (s[at] == ')') { at++; return true; }
			Item child;
			if (!readItem(s, at, child, depth + 1)) return false;
			out.items.push_back(std::move(child));
		}
	}
	if (s[at] == '"')
	{
		for (at++; at < s.size() && s[at] != '"'; at++)
		{
			if (s[at] == '\\' && at + 1 < s.size()) at++;
			out.text += s[at];
		}
		if (at >= s.size()) return false;
		at++;
		return true;
	}
	const size_t end = s.find_first_of(" ()", at);
	out.text = s.substr(at, end == std::string::npos ? std::string::npos : end - at);
	at = end == std::string::npos ? s.size() : end;
	out.nil = out.text == "NIL";
	if (out.nil) out.text.clear();
	return !out.text.empty() || out.nil;
}

}

bool parseRow(const std::string& line, Row& row)
{
	const size_t fetch = line.find(" FETCH (");
	if (line.compare(0, 2, "* ") != 0 || fetch == std::string::npos) return false;
	size_t at = fetch + 7;
	Item all;
	if (!readItem(line, at, all, 0) || !all.list) return false;
	row = Row();
	for (size_t i = 0; i + 1 < all.items.size(); i += 2)
	{
		const std::string key = all.items[i].text;
		const Item& v = all.items[i + 1];
		if (key == "UID") row.uid = atol(v.text.c_str());
		else if (key == "FLAGS") { for (const Item& f : v.items) if (!strcasecmp(f.text.c_str(), "\\Seen")) row.seen = true; }
		else if (key == "ENVELOPE" && v.items.size() >= 3)
		{
			row.date = v.items[0].text;
			row.subject = decodeWords(v.items[1].text);
			// from: a list of (name route mailbox host); the name when it has one
			if (v.items[2].list && !v.items[2].items.empty() && v.items[2].items[0].items.size() >= 4)
			{
				const std::vector<Item>& a = v.items[2].items[0].items;
				row.from = decodeWords(a[0].text);
				if (row.from.empty()) row.from = a[2].text + "@" + a[3].text;
			}
		}
	}
	return row.uid > 0;
}

}
