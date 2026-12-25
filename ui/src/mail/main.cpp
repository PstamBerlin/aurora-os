// aurora-mail: Aurora OS's Mail talks to the mail servers through this (IMAP to read, SMTP to send, both with TLS;
// libcurl). The menu's Mail page starts it for each thing and reads what it prints: the menu itself never holds a
// connection, and the password is here only.
//   aurora-mail status              "account=<address>" or "account="
//   aurora-mail login               the address, then the app password, a line each on its input (never on a command
//                                   line, which ps shows): tried on the server, then kept, the password sealed
//   aurora-mail logout              the account forgotten
//   aurora-mail list [count]        the newest mails, newest first: uid, read (1) or new (0), date, from, subject (tabs)
//   aurora-mail read <uid> <dir>    <dir>/mail.txt: "from:", "to:", "subject:", "date:", "reply-to:", "id:" and a
//                                   "file:" line for each attachment (number, type, bytes, name, the picture's file
//                                   in <dir> when it is one that can be shown), an empty line, the text
//   aurora-mail send                on its input "to:", "subject:" and (a reply) "reply:" lines, an empty line, the text
// What goes wrong is one line, "error: ...", and exit 1. The account is banana/mail.conf on the card; its password is
// sealed as Files' are (src/fetch/secret.cpp: it opens on this handheld only). A server is only ever spoken to with
// TLS: a plain address is refused unless it is this machine (the tests' servers).
#include "mime.h"
#include "../fetch/servers.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>
#include <curl/curl.h>

namespace {

const size_t BIGGEST = 30u << 20;	// a mail larger than this isn't fetched (the handheld has 1 GB for everything)
const size_t BIGGEST_PICTURE = 8u << 20;

std::string dir() { const char* d = getenv("AURORA_MAIL_DIR"); return d && *d ? d : "/data/banana"; }

struct Account { std::string address, imap = "imaps://imap.gmail.com", smtp = "smtps://smtp.gmail.com:465", sealed; };

std::string trim(const std::string& s)
{
	size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
	return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

bool load(Account& a)
{
	std::ifstream f(dir() + "/mail.conf");
	std::string line;
	while (std::getline(f, line))
	{
		const size_t eq = line.find('=');
		if (eq == std::string::npos || line[0] == '#') continue;
		const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
		if (k == "address") a.address = v; else if (k == "imap") a.imap = v; else if (k == "smtp") a.smtp = v; else if (k == "password") a.sealed = v;
	}
	return !a.address.empty() && !a.sealed.empty();
}

// what the password is bound to: moved to another account's file it doesn't open
banana::fetch::ServerRec bound(const Account& a)
{
	banana::fetch::ServerRec s;
	s.protocol = "mail"; s.host = a.imap; s.user = a.address;
	return s;
}
bool box(banana::fetch::SecretBox& b)
{
	const char* serial = getenv("AURORA_MAIL_SERIAL");
	return b.open(dir() + "/mail.key", serial && *serial ? serial : "/proc/device-tree/serial-number");
}

int fail(const std::string& why) { printf("error: %s\n", why.c_str()); return 1; }

bool local(const std::string& url)
{
	const size_t at = url.find("://");
	const std::string host = at == std::string::npos ? url : url.substr(at + 3);
	return host.compare(0, 10, "127.0.0.1:") == 0 || host.compare(0, 10, "localhost:") == 0;
}
bool secure(const std::string& url) { return url.compare(0, 8, "imaps://") == 0 || url.compare(0, 8, "smtps://") == 0 || local(url); }

size_t collect(char* p, size_t size, size_t n, void* to)
{
	std::string* s = (std::string*)to;
	if (s->size() + size * n > BIGGEST) return 0;	// (libcurl stops: too large)
	s->append(p, size * n);
	return size * n;
}

std::string why(CURLcode c)
{
	switch (c)
	{
	case CURLE_LOGIN_DENIED: return "The address or the app password wasn't accepted";
	case CURLE_COULDNT_RESOLVE_HOST: case CURLE_COULDNT_CONNECT: return "No connection to the mail server";
	case CURLE_OPERATION_TIMEDOUT: return "The mail server took too long";
	case CURLE_PEER_FAILED_VERIFICATION: case CURLE_SSL_CONNECT_ERROR: return "The mail server's certificate wasn't right";
	case CURLE_WRITE_ERROR: return "The mail is too large";
	default: return curl_easy_strerror(c);
	}
}

struct Session
{
	CURL* c = nullptr;
	Account account;
	std::string password;
	Session() { c = curl_easy_init(); }
	~Session() { if (c) curl_easy_cleanup(c); }
	void common(const std::string& url)
	{
		curl_easy_setopt(c, CURLOPT_URL, url.c_str());
		curl_easy_setopt(c, CURLOPT_USERNAME, account.address.c_str());
		curl_easy_setopt(c, CURLOPT_PASSWORD, password.c_str());
		curl_easy_setopt(c, CURLOPT_USE_SSL, local(url) ? (long)CURLUSESSL_NONE : (long)CURLUSESSL_ALL);
		curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 20L);
		curl_easy_setopt(c, CURLOPT_TIMEOUT, 120L);
		curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
		curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, collect);
	}
	// an IMAP command (or, with none, the URL's own fetch): what the server says
	CURLcode imap(const std::string& path, const char* command, std::string& out)
	{
		out.clear();
		common(account.imap + path);
		curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, command);
		curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
		return curl_easy_perform(c);
	}
};

bool ready(Session& s, std::string& problem)
{
	if (!s.c) { problem = "Mail couldn't start"; return false; }
	if (!load(s.account)) { problem = "No mail account yet"; return false; }
	if (!secure(s.account.imap) || !secure(s.account.smtp)) { problem = "The mail server's address has no TLS"; return false; }
	banana::fetch::SecretBox b;
	if (!box(b) || !b.unseal(s.account.sealed, bound(s.account), s.password))
	{ problem = "The password doesn't open on this handheld: log in again"; return false; }
	return true;
}

// "Fri, 25 Dec 2026 10:00:00 +0100" as "25 Dec 10:00"
std::string shortDate(const std::string& d)
{
	std::istringstream in(d);
	std::vector<std::string> w;
	for (std::string x; in >> x;) w.push_back(x);
	size_t i = !w.empty() && w[0].find(',') != std::string::npos ? 1 : 0;
	if (w.size() < i + 4) return d;
	return w[i] + " " + w[i + 1] + " " + w[i + 3].substr(0, 5);
}
std::string oneLine(std::string s) { for (char& c : s) if (c == '\t' || c == '\n' || c == '\r') c = ' '; return s; }

int list(int count)
{
	Session s;
	std::string problem, out;
	if (!ready(s, problem)) return fail(problem);
	CURLcode r = s.imap("/", "EXAMINE INBOX", out);
	if (r != CURLE_OK) return fail(why(r));
	long exists = -1;
	std::istringstream lines(out);
	for (std::string l; std::getline(lines, l);)
		if (l.compare(0, 2, "* ") == 0 && l.find(" EXISTS") != std::string::npos) exists = atol(l.c_str() + 2);
	if (exists < 0) return fail("The mail server's answer wasn't understood");
	if (exists == 0) return 0;
	const long first = exists > count ? exists - count + 1 : 1;
	const std::string command = "FETCH " + std::to_string(first) + ":" + std::to_string(exists) + " (UID FLAGS ENVELOPE)";
	r = s.imap("/INBOX", command.c_str(), out);
	if (r != CURLE_OK) return fail(why(r));
	std::vector<mail::Row> rows;
	std::istringstream fetched(out);
	for (std::string l; std::getline(fetched, l);)
	{
		if (!l.empty() && l.back() == '\r') l.pop_back();
		mail::Row row;
		if (mail::parseRow(l, row)) rows.push_back(row);
	}
	for (size_t i = rows.size(); i-- > 0;)
		printf("%ld\t%d\t%s\t%s\t%s\n", rows[i].uid, rows[i].seen ? 1 : 0, oneLine(shortDate(rows[i].date)).c_str(),
			oneLine(rows[i].from).c_str(), oneLine(rows[i].subject).c_str());
	return 0;
}

int read(const std::string& uid, const std::string& to)
{
	for (char c : uid) if (c < '0' || c > '9') return fail("Not a mail's number");
	Session s;
	std::string problem, raw;
	if (uid.empty() || !ready(s, problem)) return fail(uid.empty() ? "Not a mail's number" : problem);
	const CURLcode r = s.imap("/INBOX/;UID=" + uid, nullptr, raw);
	// (the server's "no": deleted or moved since the list was made)
	if (r == CURLE_REMOTE_FILE_NOT_FOUND || r == CURLE_QUOTE_ERROR) return fail("That mail isn't there any more");
	if (r != CURLE_OK) return fail(why(r));
	const mail::Message m = mail::parse(raw);
	mkdir(to.c_str(), 0700);
	std::ofstream f(to + "/mail.txt", std::ios::binary | std::ios::trunc);
	f << "from: " << oneLine(m.from) << "\nto: " << oneLine(m.to) << "\nsubject: " << oneLine(m.subject) << "\ndate: " << oneLine(m.date)
		<< "\nreply-to: " << oneLine(m.replyTo) << "\nid: " << oneLine(m.id) << "\n";
	for (const mail::Attachment& a : m.files)
	{
		// a picture the menu can draw is put beside the text, named by us: never by the mail
		const char* ext = a.type == "image/jpeg" || a.type == "image/jpg" ? "jpg" : a.type == "image/png" ? "png" : a.type == "image/gif" ? "gif" : nullptr;
		std::string saved;
		if (ext && a.data.size() <= BIGGEST_PICTURE)
		{
			saved = to + "/" + std::to_string(a.index) + "." + ext;
			std::ofstream p(saved, std::ios::binary | std::ios::trunc);
			p.write(a.data.data(), (std::streamsize)a.data.size());
			if (!p) saved.clear();
		}
		f << "file: " << a.index << "\t" << oneLine(a.type) << "\t" << a.data.size() << "\t" << oneLine(a.name) << "\t" << saved << "\n";
	}
	f << "\n" << m.text << "\n";
	return f ? 0 : fail("The mail couldn't be written to the card");
}

struct Upload { std::string data; size_t at = 0; };
size_t give(char* p, size_t size, size_t n, void* from)
{
	Upload* u = (Upload*)from;
	const size_t take = std::min(size * n, u->data.size() - u->at);
	memcpy(p, u->data.data() + u->at, take);
	u->at += take;
	return take;
}

int send()
{
	mail::Draft d;
	std::string line;
	while (std::getline(std::cin, line) && !line.empty())
	{
		if (line.compare(0, 4, "to: ") == 0) d.to = trim(line.substr(4));
		else if (line.compare(0, 9, "subject: ") == 0) d.subject = line.substr(9);
		else if (line.compare(0, 7, "reply: ") == 0) d.inReplyTo = trim(line.substr(7));
	}
	std::ostringstream body;
	body << std::cin.rdbuf();
	d.text = body.str();
	Session s;
	std::string problem;
	if (!ready(s, problem)) return fail(problem);
	d.from = s.account.address;
	const std::string to = mail::address(d.to);
	if (to.empty()) return fail("That isn't a mail address");
	char date[64], id[40] = "";
	const time_t now = time(nullptr);
	tm local;
	localtime_r(&now, &local);
	strftime(date, sizeof date, "%a, %d %b %Y %H:%M:%S %z", &local);
	unsigned char random[12] = {};
	if (FILE* r = fopen("/dev/urandom", "rb")) { if (fread(random, 1, sizeof random, r) != sizeof random) random[0] = (unsigned char)now; fclose(r); }
	for (size_t i = 0; i < sizeof random; i++) snprintf(id + i * 2, 3, "%02x", random[i]);
	Upload up;
	up.data = mail::compose(d, date, id);
	std::string answer;
	s.common(s.account.smtp);
	const std::string from = "<" + s.account.address + ">", rcpt = "<" + to + ">";
	curl_slist* list = curl_slist_append(nullptr, rcpt.c_str());
	curl_easy_setopt(s.c, CURLOPT_MAIL_FROM, from.c_str());
	curl_easy_setopt(s.c, CURLOPT_MAIL_RCPT, list);
	curl_easy_setopt(s.c, CURLOPT_READFUNCTION, give);
	curl_easy_setopt(s.c, CURLOPT_READDATA, &up);
	curl_easy_setopt(s.c, CURLOPT_UPLOAD, 1L);
	curl_easy_setopt(s.c, CURLOPT_INFILESIZE_LARGE, (curl_off_t)up.data.size());
	curl_easy_setopt(s.c, CURLOPT_WRITEDATA, &answer);
	const CURLcode r = curl_easy_perform(s.c);
	curl_slist_free_all(list);
	if (r != CURLE_OK) return fail(r == CURLE_SEND_ERROR || r == CURLE_RECV_ERROR ? "The mail server refused the mail" : why(r));
	puts("ok");
	return 0;
}

int login()
{
	Account a;
	std::string password;
	if (!std::getline(std::cin, a.address) || !std::getline(std::cin, password)) return fail("An address and a password, a line each");
	a.address = mail::address(trim(a.address));
	// (an app password is shown in groups of four with blanks between: they aren't part of it)
	std::string joined;
	for (char c : password) if (c != ' ' && c != '\r' && c != '\t') joined += c;
	if (a.address.empty()) return fail("That isn't a mail address");
	if (joined.empty()) return fail("No password");
	if (const char* u = getenv("AURORA_MAIL_IMAP")) if (*u) a.imap = u;
	if (const char* u = getenv("AURORA_MAIL_SMTP")) if (*u) a.smtp = u;
	if (!secure(a.imap) || !secure(a.smtp)) return fail("The mail server's address has no TLS");
	Session s;
	if (!s.c) return fail("Mail couldn't start");
	s.account = a;
	s.password = joined;
	std::string out;
	const CURLcode r = s.imap("/", "EXAMINE INBOX", out);
	if (r != CURLE_OK) return fail(why(r));
	banana::fetch::SecretBox b;
	if (!box(b)) return fail("The password couldn't be locked on the card");
	a.sealed = b.seal(joined, bound(a));
	if (a.sealed.empty()) return fail("The password couldn't be locked on the card");
	const std::string path = dir() + "/mail.conf", tmp = path + ".new";
	{
		std::ofstream f(tmp, std::ios::trunc);
		f << "# Aurora OS's Mail: the account. The password is kept sealed: it opens on this handheld only.\n"
			<< "address = " << a.address << "\nimap = " << a.imap << "\nsmtp = " << a.smtp << "\npassword = " << a.sealed << "\n";
		if (!f) return fail("The account couldn't be written to the card");
	}
	if (rename(tmp.c_str(), path.c_str()) != 0) return fail("The account couldn't be written to the card");
	puts("ok");
	return 0;
}

}

int main(int argc, char** argv)
{
	const std::string what = argc > 1 ? argv[1] : "";
	if (what == "status") { Account a; load(a); printf("account=%s\n", a.sealed.empty() ? "" : a.address.c_str()); return 0; }
	if (what == "logout") { unlink((dir() + "/mail.conf").c_str()); puts("ok"); return 0; }
	curl_global_init(CURL_GLOBAL_DEFAULT);
	int r = 64;
	if (what == "login") r = login();
	else if (what == "list") r = list(argc > 2 ? std::max(1, std::min(100, atoi(argv[2]))) : 30);
	else if (what == "read" && argc > 3) r = read(argv[2], argv[3]);
	else if (what == "send") r = send();
	else fprintf(stderr, "usage: aurora-mail status|login|logout|list [count]|read <uid> <dir>|send\n");
	curl_global_cleanup();
	return r;
}
