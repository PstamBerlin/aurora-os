// Aurora OS's menu: the Wi-Fi page (the networks around, and a keyboard for the password) and Files (the card: open,
// copy, move, delete). Each draws its two screens and takes the buttons and the touch, in 640x480 units.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "system.h"

namespace menu {

class Wifi
{
public:
	Wifi(System& sys, const std::string& assets);
	~Wifi();
	void open();
	bool key(aurora::Key k);		// false: B on the list, the page is left
	void start();				// START: the password typed
	void tap(float x, float y);
	bool tick(double now);			// true: something changed
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);

	bool typing() const { return keyboard; }
	const std::string& password() const { return text; }
	const std::vector<Network>& networks() const { return list; }

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	Job scan, join, state;
	std::vector<Network> list;
	std::string text, joining, message, connected;
	int sel = 0, top = 0, row = 1, col = 0;
	bool keyboard = false, shift = false, symbols = false;
	double nextState = 0;

	void rescan();
	void choose();
	void connect();
	void press();
	std::vector<std::vector<std::string>> keys() const;
	void keyBox(int r, int c, float& x, float& y, float& w, float& h) const;
};

// headphones, speakers and controllers. The first row switches Bluetooth, the rest are what it knows or found
class Bluetooth
{
public:
	Bluetooth(System& sys, const std::string& assets);
	~Bluetooth();
	void open();
	bool key(aurora::Key k);		// false: B, the page is left
	void tap(float x, float y);
	bool tick();				// true: something changed
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);

	bool busy() const { return job.running(); }
	const std::vector<Device>& devices() const { return list; }
	const std::string& notice() const { return message; }

private:
	enum Doing { Nothing, Switching, Listing, Scanning, Changing };
	System& sys;
	std::unique_ptr<aurora::Art> art;
	Job job;
	Doing doing = Nothing;
	std::vector<Device> list;
	std::string message, forget;	// forget: the device waiting for a second L
	int sel = 0, top = 0;

	void run(Doing what, const std::vector<std::string>& args, const std::string& say);
	void choose();
};

class Files
{
public:
	Files(System& sys, const std::string& assets);
	~Files();
	void open();
	bool key(aurora::Key k);		// false: B at the top of the card, Files is left
	void tap(float x, float y);
	bool tick();				// true: something changed
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);

	bool busy() const { return job.running(); }
	const std::string& folder() const { return dir; }
	std::string chosen() const;		// the chosen entry's path, "" in an empty folder
	const std::string& notice() const { return message; }

private:
	struct Entry { std::string name; bool folder; long long size; };
	System& sys;
	std::unique_ptr<aurora::Art> art;
	Job job;
	std::vector<Entry> list;
	std::string dir, held, message;	// held: what Paste puts here
	bool moving = false, card = false, sure = false;
	int sel = 0, top = 0, pick = 0;

	void read();
	bool protectedPath(const std::string& path) const;
	std::vector<std::string> actions() const;
	void act(const std::string& what);
};

}
