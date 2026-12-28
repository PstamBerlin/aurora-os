// The media player: your own songs, photos, films and voice recordings from the card, and nothing from the internet.
// The upper screen shows it (a song is a disc that turns and gives off its sound as waves, with your Starfolks dancing
// to the beat if you like), the lower one has the lists and the buttons. A song goes on while other pages are open and
// with the lid shut; a game ends it.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "../buddies/buddy.h"
#include "../buddies/dances.h"
#include "../buddies/rare.h"
#include "reel.h"
#include "system.h"

namespace menu {

// the disc with its waves, drawn point by point from two maps of how far and in which direction each one is
class Disc
{
public:
	static const int BANDS = 24;
	float levels[BANDS] = {};		// how loud each height of tone is, 0 to 1
	void listen(const Heard& h, float seconds);	// seconds since the last time; levels follow
	void quiet(float seconds);
	// alive 0 to 1: how much the waves show. The label's picture is square; angle in turns
	void draw(aurora::Canvas& c, float x, float y, float r, float angle, double beats, float alive, const aurora::Picture& label);
private:
	int half = 0;
	std::vector<uint16_t> far, way;		// eighths of a point; 1024 is a whole turn
	void maps(int need);
};

// the three Starfolks of ours who join in while there are few of yours (i: 0 to 2)
buddies::Buddy ourFolk(int i);
// Who of these has never danced gets their one chance of a rare move; moves: each one's word, kept on the card. Who got
// one comes back (-1: nobody) and what to say about it.
int firstDances(System& sys, const std::vector<buddies::Buddy>& folk, std::vector<std::string>& moves, int luck, std::string& proud);

class Media
{
public:
	enum Tab { Music, Photos, Videos, Voices };
	enum Mode { Nothing, Song, Clip, Watching };	// what the speaker plays for us
	struct File { std::string path, name; };

	Media(System& sys, const std::string& assets);
	~Media();
	void speaker(Speaker* s) { out = s; }
	void open(std::vector<buddies::Buddy> own);	// (who can dance)
	bool key(aurora::Key k);		// false: B on a list, the page is left
	void touchDown(float x, float y);
	void touchMove(float x, float y);
	void touchUp(float x, float y);
	bool tick(double now, bool shown);	// also while another page is up: the next song comes. true: draw again
	void draw(aurora::Canvas& top, aurora::Canvas& bottom, const aurora::Status& s);
	void stale() { fresh = false; }
	void rest();				// a game starts, or the handheld goes down: all quiet

	bool sounding() const { return (mode != Nothing && !paused) || mic.on(); }	// the menu's own songs keep quiet
	bool playing() const { return mode == Song && !paused; }
	bool watching() const { return film != nullptr || opening; }
	bool lively() const { return !dark && (sounding() || watching() || show || moving); }
	bool dancing() const { return dance; }
	bool shuffled() const { return shuffle; }
	bool showing() const { return show; }
	bool recording() const { return mic.on(); }
	Tab tab() const { return at; }
	int selected() const { return sel[at]; }
	const std::vector<File>& files() const { return lists[at]; }
	const std::string& song() const { return current; }
	double position() const;
	double length();
	// for the home screen's widgets: the song there is, "Artist - Title"; play or pause (false: there is none); how many
	// photos there are; one of them made to fit (nullptr while it isn't ready)
	std::string songName();
	bool playPause();
	int photos();
	std::shared_ptr<const aurora::Picture> photoOf(int i, int w, int h);
	void openPhotos(std::vector<buddies::Buddy> own) { open(std::move(own)); choose(Photos); message = lists[Photos].empty() ? "" : "Choose one, then press X"; }
	// the photo that was asked for as the wallpaper, cut to fill a screen; once, when it is ready
	std::shared_ptr<const aurora::Picture> newWallpaper() { return std::exchange(wallpaper, nullptr); }
	void say(const std::string& what) { message = what; fresh = false; }
	const std::string& notice() const { return message; }
	bool waiting() { return shelf.busy(); }
	int luck = 1;				// in a hundred: that somebody's first dance is a rare move
	const std::string& learned() const { return proud; }

private:
	struct Spot { float x, y, w, h; int what; };
	System& sys;
	std::unique_ptr<aurora::Art> art;
	Speaker* out = nullptr;
	Shelf shelf;
	Recorder mic;
	Disc disc;
	std::vector<File> lists[4];
	std::vector<buddies::Buddy> folk;
	int guests = 0;			// ours among them, at the end: they have no rare moves
	std::vector<std::string> moves;	// each one's word (buddies/rare.h)
	std::string proud;		// "Rare! Peter does the Backflip!"
	int star = -1;			// who did
	std::vector<int> deck;		// the dances, shuffled
	double starAt = -99;
	std::string message, wanted;	// wanted: the photo that is to be the wallpaper
	std::shared_ptr<const aurora::Picture> wallpaper;
	Tab at = Music;
	int sel[4] = {};
	float scroll[4] = {};
	bool fresh = false;		// the lower screen is as it should be
	double clock = 0, drawnAt = -1, shownSecond = -1;

	Mode mode = Nothing;
	bool paused = false, shuffle = false, dance = false;
	std::string current, clip;	// the song; what else plays
	double base = 0, pace = 1, songAt = 0;
	int failed = 0;			// songs in a row that gave no sound
	std::vector<int> order;		// shuffled
	unsigned dice = 1;

	std::unique_ptr<Film> film;
	bool opening = false, rolling = false;
	double filmAt = 0, filmNow = 0, jumped = 0;
	bool filmSound = false;
	std::shared_ptr<const std::vector<uint32_t>> frame;
	int filmW = 0, filmH = 0, topW = 1024, topH = 768;

	bool show = false;		// the slideshow
	double nextPhoto = 0, slidAt = -9;
	int slideWay = 1;
	std::string photoNow;
	std::shared_ptr<const aurora::Picture> photo, photoBefore;

	int voice = 0;
	bool sure = false;		// Delete was pressed once

	float angle = 0, speed = 0, alive = 0, party = 0;
	bool moving = false, dark = false;
	double looked = 0;
	std::string marked;		// what bananad was told
	aurora::Canvas stage;		// the scenery in the song's colours
	std::string stageOf;
	aurora::Picture label;
	std::string labelOf;
	std::vector<std::pair<std::string, aurora::Sprite>> words;	// (lines with their soft cloud, kept)

	bool down = false, dragged = false;
	int held = 0;
	float downX = 0, downY = 0, downScroll = 0, seekTo = -1;

	std::string folder(Tab t) const;
	void scan(Tab t);
	void choose(Tab t);
	void move(int by);
	void keepSeen();
	float rowStep(Tab t) const;
	void listBox(float& y, float& h) const;
	float farthest() const;
	std::vector<Spot> spots() const;
	void press(int what);

	void sound(const std::string& path, double from, const std::string& filter, bool wait);
	void playSong(const std::string& path, double from = 0);
	void pauseSong();
	void toggle();
	void step(int by);
	void playClip();
	void endClip();
	void seek(double to);
	void openFilm();
	void roll(double from);
	void closeFilm();
	double filmClock();
	void record();
	void removeClip();
	void tell();
	std::string titleOf(const std::string& path, std::string* artist = nullptr);

	const aurora::Sprite& line(bool heavy, const std::string& t, float size, float k, uint32_t ink, float max);
	void drawMusic(aurora::Canvas& c, const aurora::Status& s, float since);
	void drawPhoto(aurora::Canvas& c, const aurora::Status& s);
	void drawFilm(aurora::Canvas& c, const aurora::Status& s);
	void drawVoice(aurora::Canvas& c, const aurora::Status& s);
	void firstDances();
	void drawFolk(aurora::Canvas& c, double beats, float in);
	void drawList(aurora::Canvas& c);
	void drawRow(aurora::Canvas& c, int i, float y);
	void bar(aurora::Canvas& c, float x, float y, float w);
};

}
