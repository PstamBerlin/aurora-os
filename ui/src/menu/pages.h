// Starlight's menu: the Wi-Fi page (the networks around, and a keyboard for the password), Files (the card: open,
// copy, move, delete) and the page of consoles. Each draws its two screens and takes the buttons and the touch, in 640x480 units.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../aurora/draw.h"
#include "../aurora/sprite.h"
#include "system.h"

namespace menu {

// a text in lines no wider than `most` pixels
std::vector<std::string> wrapped(aurora::Art& art, FT_Face font, const std::string& text, int px, float most);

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

// Mail: the inbox, a mail, and one to write. It only shows and types: aurora-mail (src/mail) talks to the server,
// started for each thing, and is given what was typed on its input.
class Mail
{
public:
	enum View { Loading, Setup, Inbox, Reading, Picture, Writing };
	Mail(System& sys, const std::string& assets);
	~Mail();
	void open();
	bool key(aurora::Key k);		// false: B on the inbox (or the login), Mail is left
	void start();				// START: log in, or send
	void tap(float x, float y);
	bool tick();				// true: something changed
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);

	struct Row { std::string uid, date, from, subject; bool seen = false; };
	View view() const { return at; }
	bool busy() const { return job.running(); }
	bool typing() const { return at == Setup || at == Writing; }
	const std::vector<Row>& rows() const { return list; }
	const std::string& notice() const { return message; }
	const std::string& typed(int field) const { return fields[field]; }
	const std::string& body() const { return text; }
	int pictures() const { return (int)shots.size(); }

private:
	enum Doing { Nothing, Asking, LoggingIn, Listing, Fetching, Sending, LoggingOut };
	System& sys;
	std::unique_ptr<aurora::Art> art;
	Job job;
	Doing doing = Nothing;
	View at = Loading;
	std::vector<Row> list;
	std::string account, message;
	std::string from, to, subject, date, replyTo, id, text;	// the mail being read
	std::vector<std::string> shots, lines;	// its pictures' files; its text in lines as wide as the screen
	aurora::Picture shown;			// the picture on the top screen
	int lineWidth = 0;			// the canvas the lines were made for
	std::string fields[3];			// Setup: address, password. Writing: to, subject, text
	std::string answering;			// Writing: the mail's id this is a reply to
	int field = 0, sel = 0, top = 0, scroll = 0, shot = 0, row = 1, col = 0;
	bool shift = false, symbols = false, sure = false;

	std::string tool() const;
	std::string folder() const;
	void run(Doing what, const std::vector<std::string>& args, const std::string& say, const std::string& input = std::string());
	void done();
	void refresh();
	void read();
	void write(bool reply);
	void submit();
	void leaveMail();
	void press();
	int fieldCount() const { return at == Setup ? 2 : 3; }
	std::vector<std::vector<std::string>> keys() const;
	void keyBox(int r, int c, float& x, float& y, float& w, float& h) const;
	void wrap(aurora::Canvas& c);
};

// Every console this system can play, with how many games it has; the chosen one's folder is opened on the home screen
class Consoles
{
public:
	struct Entry { std::string id, name; int games; };
	Consoles(const std::string& assets);
	~Consoles();
	void open(std::vector<Entry> all);	// those with games first; the one chosen before stays chosen
	bool key(aurora::Key k);		// false: B, the page is left
	bool tap(float x, float y);		// false: the home button
	bool picked();				// true once, when chosen() is to be opened
	const Entry* chosen() const { return list.empty() ? nullptr : &list[sel]; }
	const std::vector<Entry>& all() const { return list; }
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);

private:
	std::string assets, look;
	std::unique_ptr<aurora::Art> art;
	std::vector<Entry> list;
	std::map<std::string, aurora::Sprite> tiles;	// made when first seen
	int sel = 0, row = 0, wide = 0;			// row: the first in view
	bool go = false;
	aurora::Picture picture(const std::string& id) const;
	void show();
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
