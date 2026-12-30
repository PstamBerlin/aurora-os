// Your stickers: 40 of our own drawings, earned by playing and never bought, and those you make yourself from a Starfolk
// or a photo of yours. This is what there is and how each looks (every one in four ways), which are yours, and the page
// with all of them; where they are stuck on the home screen is aurora::Home's, on a Starfolk's card this page's.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "../aurora/sticker.h"
#include "../buddies/buddy.h"
#include "badges.h"
#include "system.h"

namespace menu {

struct StickerKind
{
	const char *id, *name, *theme;	// id: its picture, home/stickers/<id>.png
	uint32_t ground;		// the round badge behind it
	const char* badge;		// the achievement it comes with; "" for a surprise
	bool rare;
};
const std::vector<StickerKind>& stickerKinds();

// A drawing in one of the four looks, from nothing but what is solid in it: art is square, a sixteenth of it free on
// every side. One of your own gets them the same way
aurora::Sprite dressUp(const aurora::Sprite& art, int look, uint32_t ground);
// a Starfolk cut out, whole or down to the shoulders; a photo cut to a circle or a heart
aurora::Sprite figureOf(const buddies::Buddy& who, bool whole, int pose, int mood);
aurora::Sprite cutOut(const aurora::Picture& photo, bool heart, float closer, float up);

class Stickers
{
public:
	enum View { Album, Where, Make, Card };
	static const int A_DAY = 2;			// surprises a day at most: after a quarter of an hour, and after an hour
	static const int OWN = 24;			// so many can be made

	Stickers(System& sys, const std::string& assets);
	~Stickers();

	std::vector<aurora::Stuck> stuck() const { return home; }	// on the home screen, as the card has them
	void keep(const std::vector<aurora::Stuck>& onHome);
	aurora::Dressed dressed(const aurora::Stuck& s);
	// what playing has earned since the last time: those with the achievements, and the surprises. The names of the new ones
	std::vector<std::string> earn(const std::vector<Badge>& badges, const std::vector<PlayDay>& days, long today);
	unsigned dice = 1;
	bool news() const { return !unseen.empty(); }
	int count() const;				// of the 40
	bool has(const std::string& id) const { return have.count(id) > 0; }

	std::function<int()> photos;			// how many there are; one of them once it is ready, cut to w x h
	std::function<std::shared_ptr<const aurora::Picture>(int i, int w, int h)> photo;

	void open(std::vector<buddies::Buddy> own);
	bool key(aurora::Key k);			// false: the page is left
	void touchDown(float x, float y);
	void touchMove(float x, float y);
	bool touchUp(float x, float y);
	bool tick(double now);				// true: draw again
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void drawCard(aurora::Canvas& c, const buddies::Buddy& who);	// the stickers on their card, over it

	// what the home screen is asked to do: take this one into the hand, or let one be chosen (what is empty)
	struct Wish { bool any = false; std::string what; int look = 0; };
	Wish wish() { return std::exchange(asked, Wish()); }
	std::string gone() { return std::exchange(thrown, ""); }	// one of your own, thrown away

	View view() const { return at; }
	const std::string& chosen() const { return ids.empty() ? none : ids[(size_t)sel]; }	// "+" for making one
	bool choose(const std::string& id);
	const std::string& notice() const { return message; }
	const std::vector<aurora::Stuck>& onCards() const { return cards; }
	const aurora::Hand& inHand() const { return hand; }
	int row() const { return line; }

private:
	struct Own { std::string id, date, name; };
	struct Kept { std::shared_ptr<const aurora::Layers> pic; unsigned used = 0; };
	System& sys;
	std::string assets, none, message, thrown;
	std::unique_ptr<aurora::Art> art;
	std::map<std::string, std::string> have;	// the day each came
	std::set<std::string> unseen;
	std::map<long, int> given;			// surprises, by day
	long since = 0;					// the first day that counts
	std::map<std::string, int> looks;		// the look each was last given
	std::vector<Own> mine;
	std::vector<aurora::Stuck> home, cards;
	std::map<std::string, Kept> kept;
	unsigned used = 0;
	int fresh = 0;					// how many may still be dressed for this picture; the others wait for the next
	bool waits = false;

	View at = Album;
	std::vector<std::string> ids;			// the page's order
	std::vector<buddies::Buddy> folk;
	int sel = 0, line = 0, place = 0;		// place: 0 the home screen, then the Starfolks
	bool placing = false, sure = false;		// Where: to stick one on, or to change those that are
	float scroll = 0, goal = 0;
	int from = 0, values[2][5] = {}, makeLook = 0;	// Make: from a Starfolk (who, how much, pose, mood) or a photo (which, shape, closer, higher)
	aurora::Hand hand;
	int aimed = 0;					// Card: the one being chosen
	std::string cardOf, backFor;			// whose card it is; the lower screen under the stickers
	std::unique_ptr<aurora::Canvas> back;
	Wish asked;
	double clock = 0, drawnAt = -1, chosenAt = -9, letGoAt = -9;
	int letGo = 0;
	bool finger = false, dragged = false;
	float downX = 0, downY = 0, lastY = 0;
	std::string previewFor;
	std::shared_ptr<aurora::Layers> preview;
	aurora::Sprite made;				// what Make shows, not dressed yet

	const StickerKind* kindOf(const std::string& id) const;
	uint32_t groundOf(const std::string& id) const;
	std::shared_ptr<const aurora::Layers> pictureOf(const std::string& id, int look, bool now);
	aurora::Sprite artOf(const std::string& id) const;
	std::string fileOf(const std::string& own) const { return sys.card() + "/stickers/" + own + ".raw"; }
	void load();
	bool save() const;
	bool saveOn() const;
	void list();
	void select(int i);
	int lookOf(const std::string& id) const;
	void nextLook();
	void toWhere(bool put);
	void goTo(int n);
	void toCard(const buddies::Buddy& who);
	void throwAway();
	int countOf(int row) const;			// Make's rows: how many choices, and what the chosen one is called
	std::string choiceOf(int row) const;
	void turnRow(int row, int by);
	void make();
	bool preparePreview();				// false: the photo isn't read yet
	bool cardKey(aurora::Key k);
	void hands(int did);
	std::vector<int> onThis() const;
	const buddies::Buddy* whose() const;
	void press(int button);
	void use();					// A in the album
	void drawAlbum(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void drawWhere(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void drawMake(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void drawCardPage(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void drawFolk(aurora::Canvas& c, const buddies::Buddy& who, bool lively, const aurora::Status& s);
	void head(aurora::Canvas& c, const std::string& title, const std::string& right);
};

}
