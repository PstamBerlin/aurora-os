// aurora-near: finds friends' consoles on the same Wi-Fi and carries notes and calls (link.h says how). Started at boot,
// it runs beside the menu and the games; the menu's Friends page shows what it says.
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include "link.h"
#include "voice.h"

static volatile sig_atomic_t ending = 0, look = 0;

int main()
{
	signal(SIGPIPE, SIG_IGN);
	signal(SIGTERM, [](int) { ending = 1; });
	signal(SIGINT, [](int) { ending = 1; });
	signal(SIGUSR1, [](int) { look = 1; });	// sleep-mail: awake for a moment in a sleep, is there anything?
	auto env = [](const char* n, const char* otherwise) { const char* v = getenv(n); return std::string(v && *v ? v : otherwise); };
	near::Options o;
	o.home = env("AURORA_NEAR_HOME", "/data/banana/aurora-friends");
	o.run = env("AURORA_NEAR_RUN", "/run/banana/near");
	o.game = "/run/banana/game.pid";
	o.mailbox = env("AURORA_NEAR_MAILBOX", "/etc/banana/friends-mailbox");
	near::Voice voice(env("AURORA_NEAR_RECORD", "arecord"), env("AURORA_NEAR_PLAY", "aplay"), "/run/banana/asound.conf");
	near::Link link(o, &voice);
	std::string why;
	if (!link.start(why)) { fprintf(stderr, "aurora-near: %s\n", why.c_str()); return 1; }
	while (!ending)
	{
		if (look) { look = 0; link.look(); }
		link.step(500);
	}
	return 0;
}
