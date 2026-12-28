// The five small buttons along the top of the home screen, and the page where each of them gets another app. Opened from
// Settings (Look and sound) or by holding one of the buttons down.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "../aurora/draw.h"
#include "system.h"

namespace menu {

class Bar
{
public:
	static const int PLACES = 5;
	Bar(System& sys, const std::string& assets);
	~Bar();
	// which apps this system has (keys: "@mail"), and which place is to be changed first
	void open(const std::vector<std::string>& apps, int place = 0);
	bool key(aurora::Key k);		// false: B, the page is left
	void tap(float x, float y);
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	// for the home screen: a key and a picture (home/tool-*.png) for each that is there
	std::vector<std::pair<std::string, std::string>> buttons(const std::vector<std::string>& apps) const;
	const std::vector<std::string>& places() const { return now; }	// "": none
	int place() const { return at; }
	int choice() const { return below ? pick : -1; }

private:
	System& sys;
	std::unique_ptr<aurora::Art> art;
	std::vector<std::string> now;
	std::vector<int> all;			// what there is to choose from, places in APPS
	int at = 0, pick = 0;
	bool below = false;			// among the apps, not among the places
	std::vector<std::string> kept() const;
	void put(int choice);
};

}
