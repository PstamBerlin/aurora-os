// Friends: the program that runs beside the menu and the games (aurora-near). It finds the consoles of friends on the
// same Wi-Fi, keeps a line open to each one that is there, and carries notes and calls over it. The menu's Friends page
// only shows what this says in run/state and sends its orders to the socket run/do.
//
// Who may talk: only a friend. A console has a key of its own; its certificate's fingerprint is who it is. Two become
// friends when both have the page for it open, one asks, and both people say that the same six digits stand on both
// screens (see Pairing). From then on each has the other's fingerprint and only ever talks to that one, over TLS 1.3
// with both sides showing their certificate. Anyone else is hung up on before a word of theirs is read.
//
// What the Wi-Fi sees: nothing while there are no friends and nobody is being added. With friends, every few seconds a
// line of numbers that only a friend can tell apart (a fresh number, and it hashed with the secret shared with each
// friend), no name and nothing that stays the same. The name and the Starfolk are only called out while the page for
// adding a friend is open, and that closes by itself.
//
// Far away: a friend who isn't on this Wi-Fi gets notes through a mailbox on the internet (box.h), if it is turned on.
// Each letter is locked with a key both have from their secret (AES-256-GCM), and padded, so that the server sees
// neither words, names nor how long it is; a mailbox's address comes from the secret, too, one for each direction.
// Calls never go that way.
#pragma once
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "box.h"
#include "note.h"

typedef struct ssl_ctx_st SSL_CTX;
typedef struct ssl_st SSL;

namespace near {

// a call's sound: the microphone in packets, and the other's packets to the speakers
struct Audio
{
	virtual ~Audio() = default;
	virtual bool start() = 0;
	virtual void stop() = 0;
	virtual bool take(std::string& packet) = 0;	// false: nothing said since
	virtual void give(const std::string& packet) = 0;
};

struct Options
{
	std::string home, run;			// what is kept (on the card), and what is only for now
	std::string game;			// this file is there while a game runs: no calls then
	int port = 26470;
	std::vector<std::pair<std::string, int>> to;	// (tests: where to call out, instead of the whole Wi-Fi)
	std::string mailbox;			// a file with two lines, the mailbox's address and its key; home/mailbox goes before it
	double grace = 12, every = 60;		// a friend may still turn up on this Wi-Fi; how often one looks into the mailbox
};

class Link
{
public:
	Link(const Options& o, Audio* audio);
	~Link();
	bool start(std::string& why);
	void step(int ms);			// waits at most so long for something to do, and does it
	void order(const std::string& s);	// what comes to run/do; see order() in link.cpp
	void look();				// into the mailbox, now; run/looked has a new number once all of it is done
	std::string state() const;		// what run/state has
	const std::string& print() const { return mine; }	// this console's fingerprint
	int called() const { return calledOut; }		// how many lines it tried to open (tests)

private:
	int calledOut = 0;
	struct Friend
	{
		std::string id, print, secret, name, face;	// id: the fingerprint's first 16 digits, and the folder's name
		std::vector<Note> notes;
		int fresh = 0;				// notes not looked at yet
		double heard = -99, tried = -99, first = -99;	// its call last heard; last connected to; heard since
		std::string host; int port = 0;
		std::string to, from, lock, open;	// far away: the friend's mailbox and ours, and a key for each
	};
	struct Seen { std::string name, face, host; int port = 0; double last = 0; };
	struct Conn
	{
		int fd = -1;
		SSL* ssl = nullptr;
		bool called = false;		// by us
		bool connecting = false, greeted = false, wantWrite = false, dead = false;
		std::string print, in, out;
		std::string who;		// the friend's id, once it is one
		std::string wanted;		// whose fingerprint has to begin like this (we called them)
		bool pairing = false;
		double born = 0, heard = 0, asked = 0;
		double allowance = 40, counted = 0;
	};
	enum Stage { Nobody, Asking, Compare, Waiting, Friends, Failed };
	struct Pairing
	{
		Stage stage = Nobody;
		Conn* c = nullptr;
		std::string name, face, code, mine, theirs, commit, half, otherHalf, why;
		bool yes = false, otherYes = false;
		double since = 0;
	};
	enum Line { Quiet, Calling, Rung, Talking };

	const Options o;
	Audio* const audio;
	std::string mine, name = "Player", face, said;	// said: one sentence for the page, and its number
	int saidNumber = 0;
	bool off = false;
	SSL_CTX* ctx = nullptr;
	int udp = -1, tcp = -1, orders = -1, tcpPort = 0;
	std::map<std::string, Friend> friends;
	std::map<std::string, Seen> seen;		// others adding a friend just now, by the start of their fingerprint
	std::vector<std::unique_ptr<Conn>> conns;
	Pairing pair;
	double meetUntil = 0, callNext = 0;
	Line line_ = Quiet;
	std::string with;				// the friend in the call
	double lineSince = 0;
	std::string written;
	std::unique_ptr<Box> box;			// only while far-away messages are on
	bool canFar = false, far = false, away = false;	// there is a mailbox; it is on; it doesn't answer
	std::string boxUrl, boxKey;
	std::vector<std::string> flying;		// letters on their way there
	double started = 0, farNext = 0, postNext = 0;
	double slept = -1;				// how long this console has slept since it was started
	int looked = 0;
	enum Look { None, Asked, Came } looking = None;

	bool identity(std::string& why);
	void load();
	void save(const Friend& f) const;
	void saveNotes(const Friend& f) const;
	bool open() const;				// anybody who may be listened to at all
	void sockets();
	void shut();
	void callOut(double now);
	void hear(const std::string& s, const std::string& host, double now);
	bool call(const std::string& host, int port, const std::string& wanted, bool pairing, double now);
	void serve(Conn& c, double now);
	void flush(Conn& c);
	void greeted(Conn& c, double now);
	void got(Conn& c, char kind, const std::string& body, double now);
	void gotPair(Conn& c, char kind, const std::string& body, double now);
	bool gotNote(Friend& f, bool drawn, const std::string& body, long when);
	void setFar(bool on);
	void farAway(double now);
	void gotLetters(const std::vector<Letter>& all);
	void send(Conn& c, char kind, const std::string& body);
	void settle(double now);			// becomes friends once both said yes
	void fail(const std::string& why);
	void hangUp(const std::string& why, bool tell);
	void talk();
	void drop(Conn& c);
	Conn* to(const std::string& id);
	void put(Friend& f, Note n, const std::string& drawing);
	void say(const std::string& s) { said = s; saidNumber++; }
	void publish();
	std::string code(const std::string& caller, const std::string& called, const std::string& a, const std::string& b) const;
};

double clockNow();

}
