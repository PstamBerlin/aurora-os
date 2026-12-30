// Somebody who plays the Wooden Knights by themselves, better or worse: skill 1 sees everything at once, 0 only runs up to
// him and strikes. For knights-test and its film.
#pragma once
#include <cmath>
#include <random>
#include "../src/menu/knightrules.h"

struct Robot
{
	double skill;
	std::mt19937 any;
	int phase = -1, turn = -1, left = -1;
	bool sees = true, did = false;
	float wait = 0, late = 0;
	Robot(double skill, uint32_t seed) : skill(skill), any(seed) {}
	double luck() { return any() / 4294967296.; }

	knight::Input play(const knight::Battle& b)
	{
		knight::Input in;
		const knight::Hero& h = b.me;
		// whether they notice what he does this time, and how late they are
		if ((int)b.phase != phase || b.turn != turn || b.left != left) { phase = b.phase; turn = b.turn; left = b.left; sees = luck() < .12 + skill * .9; did = false; late = (float)((1 - skill) * .22 * luck()); }
		wait -= knight::STEP;
		const float dx = b.x - h.x, dz = b.z - h.z, d = std::max(1.f, std::sqrt(dx * dx + dz * dz));
		const auto run = [&](float x, float z) { const float l = std::max(1.f, std::sqrt(x * x + z * z)); in.x = x / l; in.z = z / l; };
		if (b.cheer >= knight::CHEER && skill > .2) in.all = true;
		const bool falls = b.phase == knight::Wind && (b.doing == knight::Slam || b.doing == knight::Trick || b.doing == knight::Drum);
		if (sees && falls && skill > .6 && b.turn % 3 == 2 && !h.spent)		// (now and then the shield, at the last moment)
		{
			if (b.most - b.t < .17f - late) { in.shield = true; return in; }
			if (b.most - b.t < .6f) return in;
		}
		else if (sees && !did)
		{
			const float rest = b.most - b.t;
			if (falls && rest < .24f - late)
			{
				// out of the line, to the side that is nearer
				const float side = dx * std::cos(b.aim) - dz * std::sin(b.aim) > 0 ? -1 : 1;
				run(std::cos(b.aim) * side, -std::sin(b.aim) * side); in.roll = did = true; return in;
			}
			if (((b.phase == knight::Wind && b.doing == knight::Sweep && rest < .06f - late) || (b.phase == knight::Blow && b.doing == knight::Sweep)) && d < 280) { in.jump = did = true; return in; }
			if (b.phase == knight::Blow && b.doing == knight::Charge && d < 190) { run(-dz, dx); in.roll = did = true; return in; }
		}
		if (sees && b.wave >= 0 && !b.wavePast) { const float w = std::sqrt((h.x - b.waveX) * (h.x - b.waveX) + (h.z - b.waveZ) * (h.z - b.waveZ)) - b.wave; if (w < 62 && w > 0) in.jump = true; }
		for (const knight::Ball& q : b.balls) if (sees && !q.back && std::fabs(q.x - h.x) + std::fabs(q.z - h.z) < 82) { in.strike = true; return in; }
		const bool go = b.open() || skill < .3;
		if (go && d > 100) run(dx, dz);
		if (!go && d < 200) run(-dx, -dz);
		if (!go && b.phase == knight::Stroll && b.guard() != knight::Body && d < 260) { run(dx, dz); if (d < 120) in.x = in.z = 0; }
		if (d < 122 && wait <= 0 && (go || b.guard() != knight::Body)) { in.strike = true; wait = (float)(.14 + (1 - skill) * .35 * luck()); if (skill > .4 && b.plan().itch == knight::Head && h.y <= 0) in.jump = true; }
		return in;
	}
};
