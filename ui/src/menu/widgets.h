// The home screen's widgets: tiles that show something by themselves (the time, a song, how long was played). Each is
// drawn for its tile, which can be small, wide or big, and for the top screen while it is the chosen one, and only again when what it
// shows is another. Everything on them comes from the handheld and its card, nothing from the internet.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../aurora/home.h"
#include "../buddies/face.h"
#include "badges.h"
#include "media.h"
#include "system.h"

namespace menu {

class Widgets
{
public:
	explicit Widgets(const std::string& assets);
	~Widgets();
	static std::vector<aurora::Item> all();		// one tile for each kind there is

	// what they tell: your Starfolks (the first is the main one), the days played, the achievements
	void news(std::vector<buddies::Buddy> own, std::vector<PlayDay> days, std::vector<Badge> badges);
	// A on one of them. Where to go then: a page's key ("@settings"), or "" to stay
	std::string press(const std::string& key, aurora::Home& grid, Media& player);
	void still() { rolling = -1; }				// another button: the die lies where it is
	bool tick(double now, aurora::Home& grid, Media& player);	// true: draw again
	void paint(aurora::Home& grid, Media& player, const aurora::Status& s, int topWide, int w);	// before the home screen is drawn, w wide
	bool lively() const { return moving; }
	const std::string& line() const { return said; }	// what the die says, once
	void quiet() { said.clear(); }

private:
	std::unique_ptr<aurora::Art> art;
	std::string assets;
	buddies::Buddy who;
	bool ours = true;		// nobody made yet: one of ours
	std::vector<PlayDay> days;
	std::vector<Badge> badges;
	std::map<std::string, std::string> have;	// what each picture shows now: painted again when that is another

	bool moving = false;
	double clock = 0, drawn = 0, danceFrom = -99, rolling = -1;
	int dance = 0, photo = 0, pips = 5;
	unsigned dice = 1;
	float angle = 0;
	std::string shown, said;

	struct Now { int year, month, day, week, hour, minute; long number; };
	Now now(const aurora::Status& s) const;
	int roll(int n);
	long playedOn(long day) const;
	std::string state(const std::string& key, bool big, const aurora::Status& s, Media& player) const;
	// Small and Big are nearly square, Wide is more than twice as wide as high, Card is the one on the top screen
	enum Shape { Small, Wide, Big, Card };
	void draw(aurora::Canvas& c, const std::string& key, Shape shape, const aurora::Status& s, Media& player);

	void drawWide(aurora::Canvas& c, const std::string& key, const aurora::Status& s, Media& player);
	void fit(aurora::Canvas& c, bool heavy, const std::string& t, float x, float y, float size, uint32_t ink, float max, int align = 0);
	std::string greeting(const Now& n, buddies::Mood& mood) const;
	const Badge* nearest(int& got, const Badge*& last) const;
	void drawClock(aurora::Canvas& c, Shape shape, const aurora::Status& s);
	void drawDay(aurora::Canvas& c, Shape shape, const aurora::Status& s);
	void drawBuddy(aurora::Canvas& c, Shape shape, const aurora::Status& s);
	void drawMusic(aurora::Canvas& c, Shape shape, Media& player);
	void drawPlayed(aurora::Canvas& c, Shape shape);
	void drawBadges(aurora::Canvas& c, Shape shape);
	void drawPhoto(aurora::Canvas& c, Shape shape, Media& player);
	void drawBattery(aurora::Canvas& c, Shape shape, const aurora::Status& s);
	void drawDie(aurora::Canvas& c, Shape shape);
};

}
