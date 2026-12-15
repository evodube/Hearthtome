// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
//
// The rite played by script, as the preview's bots played it:
//   rite_test            the checks (exit 1 if one fails)
//   rite_test --charts   every chart as JSON (tests/check_charts.py compares them with the preview's own)
// g++ -std=c++20 -O2 -Isrc/sim tests/rite_test.cpp src/sim/Rite.cpp -o rite_test && ./rite_test

#include "Rite.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>

using namespace ht;

namespace
{
	int g_fail = 0;
	void Check(bool a_ok, const char* a_what)
	{
		std::printf("%s  %s\n", a_ok ? "ok  " : "FAIL", a_what);
		if (!a_ok) {
			++g_fail;
		}
	}

	void DumpCharts()
	{
		std::printf("{");
		bool first = true;
		for (int s = 0; s < kSchools; ++s) {
			for (int t = 0; t < kTiers; ++t) {
				for (int v = 0; v < kVariants; ++v) {
					for (int d = 0; d < kDiffs; ++d) {
						const auto c = MakeChart(SongOf(s, t, v), t, d);
						std::printf("%s\"%s%d%d%d\":{\"N\":%d,\"notes\":[", first ? "" : ",", SchoolOf(s).key, t, v, d, c.bars);
						first = false;
						for (std::size_t i = 0; i < c.notes.size(); ++i) {
							const auto& n = c.notes[i];
							std::printf("%s[%.6f,%d,%.4f,%.6f,%.6f]", i ? "," : "", n.t, n.lane, n.f, n.len, n.end);
						}
						std::printf("]}");
					}
				}
			}
		}
		std::printf("}\n");
	}

	// a player: hits a share of the runes, off by up to a_slop seconds, lets go of holds at the end (or halfway)
	struct Play
	{
		int  pct = 0;
		bool ok = false;
		End  why = End::None;
		int  stray = 0;
	};
	Play Bot(int s, int t, int d, int skill, double a_skip, double a_slop, double a_letGo, unsigned a_seed)
	{
		Rite r;
		r.Begin(s, t, d, skill);
		std::mt19937                           rng(a_seed);
		std::uniform_real_distribution<double> u(0, 1);
		struct Plan
		{
			double at;
			int    lane;
			bool   down;
		};
		std::vector<Plan> plan;
		for (const auto& n : r.notes()) {
			if (u(rng) < a_skip) {
				continue;
			}
			const double at = n.t + (u(rng) * 2 - 1) * a_slop;
			plan.push_back({ at, n.lane, true });
			const double up = n.hold() ? (u(rng) < a_letGo ? n.t + (n.end - n.t) * 0.5 : n.end + 0.02) : at + 0.08;
			plan.push_back({ up, n.lane, false });
		}
		std::stable_sort(plan.begin(), plan.end(), [](const Plan& a, const Plan& b) { return a.at < b.at; });
		const double dt = 1 / 120.0;
		std::size_t  k = 0;
		for (double now = -2.4; !r.over() && now < r.length() + 2; now += dt) {
			while (k < plan.size() && plan[k].at <= now) {
				if (plan[k].down) {
					r.Press(plan[k].lane, now);
				} else {
					r.Release(plan[k].lane, now);
				}
				++k;
			}
			r.Update(now, dt);
		}
		Play p;
		p.pct = r.result().pct, p.ok = r.result().ok, p.why = r.result().why;
		return p;
	}
}

int main(int argc, char** argv)
{
	if (argc > 1 && std::strcmp(argv[1], "--charts") == 0) {
		DumpCharts();
		return 0;
	}
	// the songs: 100, each with runes on three lanes at least (as the preview's)
	for (int s = 0; s < kSchools; ++s) {
		for (int t = 0; t < kTiers * kVariants; ++t) {
			const auto c = MakeChart(SongOf(s, t / kVariants, t % kVariants), t / kVariants, 1);
			int        lanes[4]{};
			for (const auto& n : c.notes) {
				++lanes[n.lane];
			}
			char what[160];
			std::snprintf(what, sizeof what, "%s %s song %d: %d bars, %zu runes on Medium (lanes %d/%d/%d/%d)", SchoolOf(s).key, TierOf(t / kVariants).name, t % kVariants + 1, c.bars, c.notes.size(), lanes[0], lanes[1], lanes[2], lanes[3]);
			Check(c.notes.size() > 10 && (lanes[0] > 0) + (lanes[1] > 0) + (lanes[2] > 0) + (lanes[3] > 0) >= 3, what);
		}
	}
	// harder difficulties never have fewer runes than easier ones
	bool more = true;
	for (int s = 0; s < kSchools; ++s) {
		for (int t = 0; t < kTiers * kVariants; ++t) {
			std::size_t last = 0;
			for (int d = 0; d < kDiffs; ++d) {
				const auto n = MakeChart(SongOf(s, t / kVariants, t % kVariants), t / kVariants, d).notes.size();
				more = more && n >= last;
				last = n;
			}
		}
	}
	Check(more, "each harder difficulty has as many runes or more");

	// a perfect player passes everything, Flawless
	bool allFlawless = true;
	for (int s = 0; s < kSchools; ++s) {
		for (int t = 0; t < kTiers; ++t) {
			for (int d = 0; d < kDiffs; ++d) {
				const auto p = Bot(s, t, d, TierOf(t).req, 0, 0.0, 0, 7);
				allFlawless = allFlawless && p.ok && p.pct == 100;
			}
		}
	}
	Check(allFlawless, "a perfect player learns every tome on every difficulty, Flawless");

	// a sloppy player (15% skipped, +-130 ms): passes Easy and Medium at the tome's skill, as the preview's bot did
	int passE = 0, passM = 0, passX = 0, runs = 0;
	for (int s = 0; s < kSchools; ++s) {
		for (int t = 0; t < kTiers; ++t) {
			++runs;
			passE += Bot(s, t, 0, TierOf(t).req, 0.15, 0.13, 0.1, 11 + s * 5 + t).ok;
			passM += Bot(s, t, 1, TierOf(t).req, 0.15, 0.13, 0.1, 11 + s * 5 + t).ok;
			passX += Bot(s, t, 3, TierOf(t).req, 0.15, 0.13, 0.1, 11 + s * 5 + t).ok;
		}
	}
	char what[160];
	std::snprintf(what, sizeof what, "a sloppy player passes Easy %d/%d, Medium %d/%d, Expert %d/%d", passE, runs, passM, runs, passX, runs);
	Check(passE >= passM && passM >= passX && passE >= runs * 0.8, what);

	// a player who does nothing runs dry
	const auto idle = Bot(2, 4, 3, 0, 1.0, 0, 0, 3);
	Check(!idle.ok && idle.why == End::Magicka, "a player who speaks no runes runs out of Magicka");

	// holds let go of halfway break
	{
		Rite r;
		r.Begin(0, 2, 1, 50);
		int hold = -1;
		for (std::size_t i = 0; i < r.notes().size(); ++i) {
			if (r.notes()[i].hold()) {
				hold = static_cast<int>(i);
				break;
			}
		}
		bool broke = false, done = false;
		if (hold >= 0) {
			const auto n = r.notes()[hold];
			for (double now = -2; now < n.end + 0.5; now += 1 / 120.0) {
				r.Update(now, 1 / 120.0);
				if (std::abs(now - n.t) < 1 / 240.0) {
					r.Press(n.lane, now);
				}
				if (std::abs(now - (n.t + n.end) / 2) < 1 / 240.0) {
					r.Release(n.lane, now);
				}
				for (const auto& e : r.TakeEvents()) {
					broke = broke || (e.kind == Ev::Broken && e.note == hold);
					done = done || (e.kind == Ev::HoldDone && e.note == hold);
				}
			}
		}
		Check(hold >= 0 && broke && !done, "a hold let go of halfway breaks");
	}

	std::printf(g_fail ? "%d check(s) failed\n" : "all checks passed\n", g_fail);
	return g_fail ? 1 : 0;
}
