// Meetwork on the air: this console's Starfolk said over and over by Bluetooth, others' heard at the same time, and the
// ones who may come put at the gate (meet.h). The program aurora-meet is this in a loop; it runs beside the menu and the
// games, and does nothing at all until Meetwork is switched on.
//
// It speaks to the chip through Linux's raw HCI socket, beside bluetoothd, because each message is changed five times a
// second and nobody ever connects. The address it uses is made up and becomes another one every quarter of an hour,
// together with the id both halves carry. What it hears that isn't ours is dropped at once: no address is ever kept.
#pragma once
#include <functional>
#include <string>
#include <sys/types.h>
#include "meet.h"

namespace meet {

struct Options
{
	std::string home, run;			// what is kept on the card (on, me, gate), and what is only for now (state, do)
	std::string script;			// Bluetooth's: up, down
	std::string banana;			// where bluetoothd.pid and bt-was-up are
	std::string settings;			// settings.conf: is Bluetooth on without us, too?
	std::function<int()> open;		// (tests: another chip than the console's)
	double turn = .2, renew = 900, patience = 10;	// seconds: each half; the same address; before Bluetooth is switched on by us
	int late = 600, latest = 3600;		// seconds: the light for a visitor comes on at some moment between the two
};

class Air
{
public:
	explicit Air(const Options& o);
	~Air();
	bool start(std::string& why);
	void step(int ms);			// waits at most so long
	// what comes to run/do: "on", "off", "me <40 bytes as hex>" (the menu makes them), "welcome <40 bytes>" (the first at the gate went in),
	// "seen" (somebody looked at the gate: the light goes out until another visitor comes)
	void order(const std::string& s);
	std::string state() const;		// run/state: "on 0|1", "air 0|1" (it really sends and listens), "waiting <n>", "light 0|1"
	const Gate& gate() const { return atGate; }

private:
	const Options o;
	int orders = -1, chip = -1;
	bool on = false, dirty = false, ours = false;	// ours: Bluetooth is on because of Meetwork
	pid_t helper = -1;				// the script at work
	std::string me, id, written;
	Gate atGate;
	Halves halves;
	double missing = -1, again = 0, turnAt = 0, renewAt = 0, checkAt = 0;
	int which = 0;
	long lightAt = 0;				// by the clock on the wall, 0: nobody new. Kept in home/light
	bool lit = false;

	bool script(const char* what);
	void listen(int ms);
	int ask(int code, const std::string& body, double wait = 1);	// 0 done, >0 the chip's no, -1 it said nothing or is gone
	int event(const std::string& p, int code);
	bool begin(double now);
	bool look();
	void quiet();
	void save();
	void light(long at);
	void publish();
};

int openChip();					// the console's own; -1: there is none now

}
