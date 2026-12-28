// Starlight's own achievements: small medals for playing, trying things and making buddies, and the count of days played
// in a row (Settings' "Play streak", off until it is switched on). They are worked out from what the menu writes down
// anyway (how long each game was played, and on which days): no game is changed or watched for them, nothing goes to
// the internet, and the names and hints were all written here beforehand.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../aurora/sprite.h"
#include "system.h"

namespace menu {

struct Badge
{
	std::string id, name, how;	// id: its picture in home/badges, and what aurora-badges.txt calls it
	long have = 0, need = 1;	// earned once have reaches need
	bool time = false;		// have and need are seconds
	std::string date;		// the day it was earned ("2026-12-28"), "" for not yet
};

// all of them, in the order the page shows them. played: seconds for each game; days: by date, the oldest first
std::vector<Badge> badges(const std::map<std::string, long>& played, const std::vector<PlayDay>& days, long today, int buddies);

// Days played in a row. One day off in between breaks nothing, and today doesn't count against anybody before it is
// over: only two whole days without a game start it again.
int streakOf(const std::vector<PlayDay>& days, long today);

class Medals
{
public:
	Medals(const std::string& assets);
	~Medals();
	void open(std::vector<Badge> all) { list = std::move(all); }
	bool key(aurora::Key k);		// false: B, the page is left
	bool tap(float x, float y);		// false: the home button
	const std::vector<Badge>& all() const { return list; }
	int selected() const { return sel; }
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);

private:
	std::string assets, look;
	std::unique_ptr<aurora::Art> art;
	std::vector<Badge> list;
	std::map<std::string, aurora::Sprite> small;	// made when first seen
	int sel = 0, wide = 0;
	aurora::Sprite medal(const Badge& b, int size) const;
};

}
