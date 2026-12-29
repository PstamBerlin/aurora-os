#include "box.h"
#include <algorithm>
#include <chrono>
#include <curl/curl.h>

namespace near {

namespace {
const size_t MOST = 2 << 20;	// of an answer: twenty letters are less

size_t take(char* p, size_t one, size_t n, void* to)
{
	std::string& s = *(std::string*)to;
	if (s.size() + one * n > MOST) return 0;
	s.append(p, one * n);
	return one * n;
}


struct Stop { std::atomic<bool> &ending, &hurried; };
int stop(void* s, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return ((Stop*)s)->ending || ((Stop*)s)->hurried ? 1 : 0; }

bool only(const std::string& s, const char* what) { return !s.empty() && s.find_first_not_of(what) == std::string::npos; }
const char HEX[] = "0123456789abcdef", DIGITS[] = "0123456789";
const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=";

std::vector<std::string> split(const std::string& s, char at)
{
	std::vector<std::string> out;
	for (size_t a = 0; a <= s.size();)
	{
		const size_t b = std::min(s.find(at, a), s.size());
		out.push_back(s.substr(a, b - a));
		a = b + 1;
	}
	return out;
}
}

// (without https only to this very console: the tests' server)
bool Box::right(const std::string& url, const std::string& key)
{
	const char ok[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._";
	const bool safe = url.rfind("https://", 0) == 0, here = url.rfind("http://127.0.0.1:", 0) == 0;
	return (safe && only(url.substr(8), ok)) || (here && only(url.substr(17), DIGITS)) ? key.size() < 1000 && only(key, ok) : false;
}

Box::Box(const std::string& url, const std::string& key) : url(url), key(key)
{
	curl_global_init(CURL_GLOBAL_DEFAULT);
	worker = std::thread([this] { run(); });
}

Box::~Box()
{
	{ std::lock_guard<std::mutex> l(m); ending = true; }
	wake.notify_all();
	worker.join();
}

void Box::add(Job j)
{
	{ std::lock_guard<std::mutex> l(m); jobs.push_back(std::move(j)); }
	wake.notify_all();
}

void Box::tell(News n) { std::lock_guard<std::mutex> l(m); news.push_back(std::move(n)); }

bool Box::next(News& n)
{
	std::lock_guard<std::mutex> l(m);
	if (news.empty()) return false;
	n = std::move(news.front());
	news.pop_front();
	return true;
}

void Box::hurry()
{
	{ std::lock_guard<std::mutex> l(m); hurried = true; }
	wake.notify_all();
}

bool Box::idle() { std::lock_guard<std::mutex> l(m); return jobs.empty() && news.empty() && !asking; }

// (nothing in these needs quoting: addresses are hexadecimal, numbers digits, letters base64)
void Box::post(const std::string& mark, const std::string& box, const std::string& what)
{
	if (only(box, HEX) && only(what, B64)) add({ 'p', mark, "{\"to_box\":\"" + box + "\",\"what\":\"" + what + "\"}" });
}

void Box::done(const std::vector<Letter>& read)
{
	std::string all;
	for (const Letter& l : read) all += (all.empty() ? "" : ";") + l.id + " " + l.box;
	if (!all.empty()) add({ 'd', "", "{\"which\":\"" + all + "\"}" });
}

void Box::look(const std::vector<std::string>& boxes)
{
	std::string all;
	for (const std::string& b : boxes) if (only(b, HEX)) all += (all.empty() ? "" : ",") + b;
	if (all.empty()) return;
	{ std::lock_guard<std::mutex> l(m); for (const Job& j : jobs) if (j.kind == 'l') return; }
	add({ 'l', "", "{\"boxes\":\"" + all + "\"}" });
}

// false: nobody answered
bool Box::ask(const char* what, const std::string& body, long& code, std::string& answer)
{
	CURL* c = curl_easy_init();
	if (!c) return false;
	curl_slist* h = curl_slist_append(nullptr, "Content-Type: application/json");
	h = curl_slist_append(h, "Accept: application/json");
	h = curl_slist_append(h, "Expect:");
	h = curl_slist_append(h, ("apikey: " + key).c_str());
	curl_easy_setopt(c, CURLOPT_URL, (url + "/rest/v1/rpc/" + what).c_str());
	curl_easy_setopt(c, CURLOPT_HTTPHEADER, h);
	curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
	curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)body.size());
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, take);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, &answer);
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
	curl_easy_setopt(c, CURLOPT_TIMEOUT, 40L);
	curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, stop);
	Stop when{ ending, hurried };
	curl_easy_setopt(c, CURLOPT_XFERINFODATA, &when);
	const CURLcode r = curl_easy_perform(c);
	code = 0;
	curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
	curl_slist_free_all(h);
	curl_easy_cleanup(c);
	return r == CURLE_OK;
}

void Box::run()
{
	int wrong = 0;
	for (;;)
	{
		Job j;
		{
			std::unique_lock<std::mutex> l(m);
			asking = false;
			wake.wait(l, [this] { return ending || !jobs.empty(); });
			if (ending) return;
			if (hurried) { hurried = false; wrong = 0; }
			j = jobs.front();
			asking = true;
		}
		long code = 0;
		std::string answer;
		const bool there = ask(j.kind == 'p' ? "letter_put" : j.kind == 'd' ? "letters_done" : "letters_take", j.body, code, answer);
		if (ending) return;
		// (cut short by hurry(): the same once more, at once. A letter that got there all the same comes twice, and counts once)
		if (!there && hurried) continue;
		// Not there, too busy, or its database is asleep: later again, longer apart each time
		if (!there || code == 429 || code >= 500 || !code)
		{
			tell({ News::Away, "", {} });
			std::unique_lock<std::mutex> l(m);
			wake.wait_for(l, std::chrono::seconds(std::min(60, 2 << std::min(wrong++, 8))), [this] { return ending || hurried; });
			continue;
		}
		wrong = 0;
		{ std::lock_guard<std::mutex> l(m); jobs.pop_front(); }
		const bool good = code >= 200 && code < 300;
		// (an answer is one JSON string; what it can hold needs no quoting)
		if (answer.size() >= 2 && answer[0] == '"') { answer.erase(0, 1); answer.erase(answer.find('"')); } else answer.clear();
		if (j.kind == 'p') tell({ good && answer == "ok" ? News::Posted : good && answer == "full" ? News::Full : News::Refused, j.mark, {} });
		if (j.kind == 'l' && !good) tell({ News::Away, "", {} });
		if (j.kind == 'l' && good)
		{
			News n;
			n.kind = News::Letters;
			for (const std::string& one : split(answer, ';'))
			{
				const std::vector<std::string> c = split(one, ' ');
				if (c.size() == 3 && c[0].size() < 19 && only(c[0], DIGITS) && c[1].size() == 32 && only(c[1], HEX) && only(c[2], B64)) n.letters.push_back({ c[0], c[1], c[2] });
			}
			tell(std::move(n));
		}
	}
}

}
