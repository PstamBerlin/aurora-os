// Friends: the mailbox for friends who aren't on this Wi-Fi. A small server on the internet (its side is mailbox.sql)
// keeps letters until the friend's console takes them, and then they are deleted. It gets letters it can't open and
// addresses that say nothing: what is in a letter and who it is for is only known in link.cpp.
//
// This is the part that waits for the internet, in a thread of its own: the menu and calls never wait for it.
#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace near {

struct Letter { std::string id, box, what; };	// its number at the server, whose mailbox, and the locked letter (base64)

class Box
{
public:
	struct News
	{
		enum Kind { Posted, Full, Refused, Letters, Away } kind = Away;	// Away: the server wasn't reached (it is tried again)
		std::string mark;				// which letter, as post() was told
		std::vector<Letter> letters;
	};
	Box(const std::string& url, const std::string& key);
	~Box();
	// One after the other, in the order they were asked for; what the internet stops is tried again
	void post(const std::string& mark, const std::string& box, const std::string& what);
	void done(const std::vector<Letter>& read);	// these are on the card: the server can delete them
	void look(const std::vector<std::string>& boxes);	// what is there for us? (asked once at a time)
	bool next(News& n);				// what came of it
	void hurry();					// the Wi-Fi is new (a sleep is over): what hangs or waits to be tried again starts afresh
	bool idle();					// nothing left to ask, and next() has told everything
	static bool right(const std::string& url, const std::string& key);	// an address and a key that may be used at all

private:
	struct Job { char kind; std::string mark, body; };
	const std::string url, key;
	std::mutex m;
	std::condition_variable wake;
	std::deque<Job> jobs;
	std::deque<News> news;
	std::atomic<bool> ending{false}, hurried{false};
	bool asking = false;
	std::thread worker;

	void run();
	void add(Job j);
	void tell(News n);
	bool ask(const char* what, const std::string& body, long& code, std::string& answer);
};

}
