// aurora-meet: Meetwork's program (air.h). Started at boot; switched off, it only waits for an order.
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include "air.h"

static volatile sig_atomic_t ending = 0;

int main()
{
	signal(SIGPIPE, SIG_IGN);
	signal(SIGTERM, [](int) { ending = 1; });
	signal(SIGINT, [](int) { ending = 1; });
	const auto env = [](const char* n, const char* otherwise) { const char* v = getenv(n); return std::string(v && *v ? v : otherwise); };
	meet::Options o;
	o.home = env("AURORA_MEET_HOME", "/data/banana/aurora-meetwork");
	o.run = env("AURORA_MEET_RUN", "/run/banana/meet");
	o.script = "/usr/libexec/banana/bluetooth";
	o.banana = "/run/banana";
	o.settings = "/data/banana/settings.conf";
	o.open = meet::openChip;
	meet::Air air(o);
	std::string why;
	if (!air.start(why)) { fprintf(stderr, "aurora-meet: %s\n", why.c_str()); return 1; }
	while (!ending) air.step(1000);
	return 0;
}
