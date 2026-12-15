// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).

#include <cstdint>
#include "Rite.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace ht
{
	namespace
	{
		constexpr double kPi = 3.14159265358979323846;
		double           Clamp(double x, double a, double b) { return std::max(a, std::min(b, x)); }  // (the preview's clamp)

		const School kSchoolsT[kSchools] = {
			{ "Destruction", { 255, 118, 48 }, 146.83, 3, 1, { "Flames", "Firebolt", "Fireball", "Incinerate", "Fire Storm" } },
			{ "Alteration", { 120, 214, 192 }, 164.81, 4, 1, { "Oakflesh", "Stoneflesh", "Ironflesh", "Ebonyflesh", "Dragonhide" } },
			{ "Conjuration", { 150, 120, 255 }, 130.81, 5, 2, { "Conjure Familiar", "Flame Atronach", "Frost Atronach", "Storm Atronach", "Flame Thrall" } },
			{ "Illusion", { 226, 110, 255 }, 185.0, 6, 2, { "Fury", "Calm", "Frenzy", "Invisibility", "Mayhem" } },
			{ "Restoration", { 255, 226, 150 }, 196.0, 8, 3, { "Healing", "Fast Healing", "Close Wounds", "Grand Healing", "Guardian Circle" } }
		};
		const Tier kTiersT[kTiers] = {
			{ "Novice", 0, 76, 2.2, 0.18, 20 },
			{ "Apprentice", 25, 82, 2.0, 0.22, 40 },
			{ "Adept", 50, 88, 1.85, 0.26, 80 },
			{ "Expert", 75, 96, 1.7, 0.30, 140 },
			{ "Master", 100, 104, 1.55, 0.35, 220 }
		};
		const Diff kDiffsT[kDiffs] = {
			{ "Easy", 1.3, 1.2, 0.6, 0.5, 0.75 },
			{ "Medium", 1.0, 1.0, 1.0, 0.6, 1.0 },
			{ "Hard", 0.7, 0.8, 1.8, 0.7, 1.5 },
			{ "Expert", 0.55, 0.68, 2.3, 0.8, 2.0 }
		};
		const Lane kLanesT[kLanes] = { { 0, -1, 'W' }, { -1, 0, 'A' }, { 0, 1, 'S' }, { 1, 0, 'D' } };

		const Song kSongs[kSchools * kTiers * kVariants] = {
#include "Songs.inc"
		};
	}

	const School& SchoolOf(int a_i) { return kSchoolsT[std::clamp(a_i, 0, kSchools - 1)]; }
	const Tier&   TierOf(int a_i) { return kTiersT[std::clamp(a_i, 0, kTiers - 1)]; }
	const Diff&   DiffOf(int a_i) { return kDiffsT[std::clamp(a_i, 0, kDiffs - 1)]; }
	const Lane&   LaneOf(int a_l) { return kLanesT[std::clamp(a_l, 0, kLanes - 1)]; }
	int           TierForSkill(int a_min) { return a_min < 25 ? 0 : a_min < 50 ? 1 : a_min < 75 ? 2 : a_min < 100 ? 3 : 4; }
	const char*   DiffWord(int a_gap)
	{
		return a_gap <= -25 ? "Easy" : a_gap <= 0 ? "Fair" : a_gap <= 20 ? "Demanding" : a_gap <= 40 ? "Perilous" : "Reckless";
	}

	const std::vector<Poly>& Glyph(int a_lane)
	{
		static const std::vector<Poly> g[kLanes] = {
			{ { { -.3, -1 }, { -.3, 1 } }, { { -.3, -1 }, { .5, -.45 } }, { { -.3, -.2 }, { .5, .35 } } },
			{ { { 0, -1 }, { 0, 1 } }, { { 0, -.05 }, { -.62, -.8 } }, { { 0, -.05 }, { .62, -.8 } } },
			{ { { 0, -1 }, { .55, -.35 }, { 0, .3 }, { -.55, -.35 }, { 0, -1 } }, { { 0, .3 }, { -.6, 1 } }, { { 0, .3 }, { .6, 1 } } },
			{ { { -.6, -1 }, { -.6, 1 } }, { { .6, -1 }, { .6, 1 } }, { { -.6, -1 }, { .6, 1 } }, { { .6, -1 }, { -.6, 1 } } }
		};
		return g[std::clamp(a_lane, 0, kLanes - 1)];
	}

	const std::vector<Poly>& Sigil(int a_school, double* a_length)
	{
		static std::vector<Poly> s_sig[kSchools];
		static double            s_len[kSchools]{};
		const int                si = std::clamp(a_school, 0, kSchools - 1);
		auto&                    sig = s_sig[si];
		if (sig.empty()) {
			const auto& sc = kSchoolsT[si];
			auto        circ = [](double r, int n) {
                Poly p;
                for (int i = 0; i <= n; ++i) {
                    const double a = static_cast<double>(i) / n * kPi * 2 - kPi / 2;
                    p.push_back({ std::cos(a) * r, std::sin(a) * r });
                }
                return p;
			};
			sig.push_back(circ(124, 72));
			const int    n = sc.sides, st = sc.step;
			const double R = 118;
			auto         v = [&](int i) -> std::array<double, 2> {
                const double a = static_cast<double>(i) / n * kPi * 2 - kPi / 2;
                return { std::cos(a) * R, std::sin(a) * R };
			};
			if (n == 6) {
				sig.push_back({ v(0), v(2), v(4), v(0) });
				sig.push_back({ v(1), v(3), v(5), v(1) });
			} else {
				Poly p;
				for (int k = 0; k <= n; ++k) {
					p.push_back(v(k * st % n));
				}
				sig.push_back(p);
			}
			sig.push_back(circ(50, 48));
			for (int k = 0; k < 12; ++k) {
				const double a = k / 12.0 * kPi * 2 + kPi / 12;
				sig.push_back({ { std::cos(a) * 130, std::sin(a) * 130 }, { std::cos(a) * 144, std::sin(a) * 144 } });
			}
			for (int k = 0; k < n; ++k) {
				const double a = static_cast<double>(k) / n * kPi * 2 - kPi / 2;
				sig.push_back({ { std::cos(a) * 14, std::sin(a) * 14 }, { std::cos(a) * 38, std::sin(a) * 38 } });
			}
			sig.push_back(circ(8, 16));
			double len = 0;
			for (const auto& p : sig) {
				for (std::size_t i = 1; i < p.size(); ++i) {
					len += std::hypot(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]);
				}
			}
			s_len[si] = len;
		}
		if (a_length) {
			*a_length = s_len[si];
		}
		return sig;
	}

	// ---------------------------------------------------------------- songs
	const Song& SongOf(int a_school, int a_tier, int a_variant)
	{
		return kSongs[(std::clamp(a_school, 0, kSchools - 1) * kTiers + std::clamp(a_tier, 0, kTiers - 1)) * kVariants + std::clamp(a_variant, 0, kVariants - 1)];
	}
	int VariantOf(const char* a_name)
	{
		std::uint32_t h = 0x811c9dc5u;
		for (const char* p = a_name ? a_name : ""; *p; ++p) {
			h ^= static_cast<unsigned char>(*p);
			h *= 16777619u;
		}
		return static_cast<int>(h % kVariants);
	}
	double Semi(const Song& a_s, int d)
	{
		const int m = ((d % 7) + 7) % 7;
		return a_s.mode[m] + 12.0 * std::floor(d / 7.0);
	}
	double Hz(const Song& a_s, int a_d, double a_oct) { return a_s.root * a_oct * std::pow(2.0, Semi(a_s, a_d) / 12.0); }
	std::array<double, 3> Triad(const Song& a_s, int c, double a_oct) { return { Hz(a_s, c, a_oct), Hz(a_s, c + 2, a_oct), Hz(a_s, c + 4, a_oct) }; }

	std::vector<SongNote> Parse(const Song& a_s)
	{
		std::vector<SongNote> ns;
		for (std::size_t bi = 0; bi < a_s.mel.size(); ++bi) {
			std::istringstream in(a_s.mel[bi]);
			std::string        tok;
			int                pos = 0;
			while (in >> tok) {
				int        v[3]{};
				bool       rest = false;
				std::size_t p0 = 0;
				for (int k = 0; k < 3; ++k) {
					const auto p1 = tok.find(',', p0);
					const auto part = tok.substr(p0, p1 == std::string::npos ? std::string::npos : p1 - p0);
					if (k == 0 && part == "r") {
						rest = true;
					} else if (!part.empty()) {
						v[k] = std::atoi(part.c_str());
					}
					if (p1 == std::string::npos) {
						break;
					}
					p0 = p1 + 1;
				}
				if (!rest) {
					ns.push_back({ static_cast<int>(bi), pos, v[0], v[1], v[2] });
				}
				pos += v[1];
			}
		}
		return ns;
	}

	const char* LeadWords(const char* a_inst)
	{
		const std::string i = a_inst ? a_inst : "";
		return i == "fiddle" ? "a fiddle" : i == "lute" ? "a lute" : i == "voice" ? "a lone voice" : i == "cello" ? "a cello" :
		       i == "english_horn"                                                                       ? "an English horn" :
		       i == "flute"                                                                              ? "a flute" :
		       i == "harp"                                                                               ? "a harp" :
		                                                                                                   "a lute";
	}

	// ---------------------------------------------------------------- the chart (the preview's chart())
	Chart MakeChart(const Song& th, int tier, int diff)
	{
		Chart        c;
		const double b = 60.0 / TierOf(tier).bpm;
		const auto   song = Parse(th);
		const int    N = static_cast<int>(th.mel.size());
		c.bars = N;
		const int maxL = std::max(0, std::array<int, 4>{ 0, 1, 2, 2 }[std::clamp(diff, 0, 3)] - (tier == 0 && diff < 3 ? 1 : 0));
		int       lo = 1 << 30, hi = -(1 << 30);
		for (const auto& n : song) {
			lo = std::min(lo, n.d), hi = std::max(hi, n.d);
		}
		const double span = (hi - lo + 1) / 4.0;
		auto         laneOf = [&](int d) {
            static const int L[4] = { 2, 1, 3, 0 };
            return L[static_cast<int>(Clamp(std::floor((d - lo) / span), 0, 3))];
		};
		const bool chords = diff == 3 || (diff == 2 && tier >= 2);
		auto&      notes = c.notes;
		for (int k = 0; k < N; ++k) {
			const int bi = k;
			for (const auto& n : song) {
				if (n.bar != bi || n.lvl > maxL) {
					continue;
				}
				const double t = (4 + k * 4 + n.pos / 2.0) * b, len = n.len / 2.0 * b;
				Note         o;
				o.t = t, o.lane = laneOf(n.d), o.f = Hz(th, n.d, th.oct), o.len = len * .95;
				if (tier >= 1 && n.len >= 4) {
					o.end = t + len - b * .3;
				}
				notes.push_back(o);
				if (chords && n.lvl == 0 && ((n.pos == 0 && (k % 2 == 1 || diff == 3)) || (diff == 3 && tier >= 2 && n.pos == 4))) {
					const int d2 = n.d - 2;
					int       l2 = laneOf(d2);
					if (l2 == o.lane) {
						l2 = (o.lane + 2) % 4;
					}
					Note o2;
					o2.t = t, o2.lane = l2, o2.f = Hz(th, d2, th.oct), o2.len = len * .95;
					notes.push_back(o2);
				}
			}
		}
		std::stable_sort(notes.begin(), notes.end(), [](const Note& a, const Note& z) { return a.t < z.t; });
		for (std::size_t i = 0; i < notes.size(); ++i) {
			auto& n = notes[i];
			if (n.hold()) {
				continue;
			}
			std::size_t j = i + 1;
			while (j < notes.size() && notes[j].t <= n.t + .001) {
				++j;
			}
			const double gap = j < notes.size() ? notes[j].t - n.t : b * 4;
			n.len = Clamp(gap - .03, n.len, b * 4);
		}
		for (std::size_t i = 0; i < notes.size(); ++i) {
			auto& n = notes[i];
			if (!n.hold()) {
				continue;
			}
			const Note* nx = nullptr;
			for (std::size_t m = 0; m < notes.size(); ++m) {
				if (m != i && notes[m].lane == n.lane && notes[m].t > n.t) {
					nx = &notes[m];
					break;
				}
			}
			if (nx && nx->t < n.end + b * .4) {
				n.end = nx->t - b * .5;
			}
			if (n.end - n.t < b * 1.4) {
				n.end = -1;
			}
		}
		return c;
	}

	// ---------------------------------------------------------------- the rite
	void Rite::Begin(int a_school, int a_tier, int a_diff, int a_skill, double a_window, int a_variant)
	{
		*this = Rite{};
		m_school = std::clamp(a_school, 0, kSchools - 1), m_tier = std::clamp(a_tier, 0, kTiers - 1), m_diff = std::clamp(a_diff, 0, kDiffs - 1);
		const auto& T = TierOf(m_tier);
		const auto& D = DiffOf(m_diff);
		const int   gap = T.req - a_skill;
		m_pass = D.pass;
		m_b = 60.0 / T.bpm;
		m_ws = Clamp(1 - gap / 200.0, .85, 1.3) * D.win * Clamp(a_window, 1.0, 1.5);
		m_f = Clamp(1 + gap / 150.0, .75, 1.3) * D.cost;
		m_pw = .115 * m_ws, m_gw = .23 * m_ws;
		m_appr = T.appr * D.appr;
		m_song = &SongOf(m_school, m_tier, a_variant);
		m_chart = MakeChart(*m_song, m_tier, m_diff);
		m_max = 0;
		for (const auto& n : m_chart.notes) {
			m_max += n.hold() ? 2 : 1;
		}
		if (m_max <= 0) {
			m_max = 1;
		}
		m_endNb = 4 + m_chart.bars * 4;
		m_endT = (m_endNb + 2) * m_b;
		m_drain = T.cost * m_f / m_endT;
	}

	void Rite::Cost(double x)
	{
		m_M -= x;
		m_used += x;
		if (m_M < 0) {
			m_M = 0;
		}
	}

	void Rite::HitNote(int i, double dt)
	{
		auto&      n = m_chart.notes[i];
		const bool perfect = std::abs(dt) <= m_pw;
		if (perfect) {
			m_score += 1, ++m_perf, m_M = std::min(1.0, m_M + .008);
		} else {
			m_score += .8, ++m_good, m_M = std::min(1.0, m_M + .003);
		}
		++m_chain;
		m_best = std::max(m_best, m_chain);
		m_missRun = 0;
		m_events.push_back({ Ev::Hit, n.lane, i, perfect });
		if (m_chain % kChainStep == 0) {
			m_events.push_back({ Ev::Chain, n.lane, i });
		}
		if (n.hold()) {
			n.st = 2;
			m_holds[n.lane] = i;
		} else {
			n.st = 1;
		}
	}

	void Rite::MissNote(int i)
	{
		auto& n = m_chart.notes[i];
		n.st = 3;
		++m_miss;
		m_chain = 0;
		++m_missRun;
		Cost(.03 * m_f);
		m_events.push_back({ Ev::Miss, n.lane, i });
	}

	void Rite::Tail(int i, bool ok)
	{
		auto& n = m_chart.notes[i];
		m_holds[n.lane] = -1;
		if (ok) {
			n.st = 1;
			m_score += 1;
			++m_chain;
			m_best = std::max(m_best, m_chain);
			m_events.push_back({ Ev::HoldDone, n.lane, i });
			if (m_chain % kChainStep == 0) {
				m_events.push_back({ Ev::Chain, n.lane, i });
			}
		} else {
			n.st = 3;
			m_chain = 0;
			++m_missRun;
			++m_miss;
			Cost(.02 * m_f);
			m_events.push_back({ Ev::Broken, n.lane, i });
		}
	}

	void Rite::Press(int l, double now)
	{
		if (over() || l < 0 || l >= kLanes) {
			return;
		}
		int best = -1;
		for (std::size_t i = 0; i < m_chart.notes.size(); ++i) {
			const auto& n = m_chart.notes[i];
			if (n.t > now + m_gw) {
				break;
			}
			if (n.lane == l && n.st == 0 && std::abs(n.t - now) <= m_gw) {
				best = static_cast<int>(i);
				break;
			}
		}
		if (best >= 0) {
			HitNote(best, m_chart.notes[best].t - now);
		} else {
			Cost(.004 * m_f);
			m_events.push_back({ Ev::Stray, l });
		}
	}

	void Rite::Release(int l, double now)
	{
		if (over() || l < 0 || l >= kLanes) {
			return;
		}
		const int i = m_holds[l];
		if (i < 0) {
			return;
		}
		Tail(i, now >= m_chart.notes[i].end - .08);
	}

	void Rite::Update(double now, double dt)
	{
		if (over()) {
			return;
		}
		m_now = now;
		for (std::size_t i = 0; i < m_chart.notes.size(); ++i) {
			auto& n = m_chart.notes[i];
			if (n.t > now + 1) {
				break;
			}
			if (n.st == 0 && now > n.t + m_gw) {
				MissNote(static_cast<int>(i));
			} else if (n.st == 2 && now >= n.end) {
				Tail(static_cast<int>(i), true);
			}
		}
		if (now >= 0 && now < m_endT) {
			Cost(m_drain * dt);
		}
		const bool low = m_M < .15 && now > 0;
		if (low != m_low) {
			m_low = low;
			Event e{ Ev::Low };
			e.on = low;
			m_events.push_back(e);
		}
		if (!m_passed && frac() >= m_pass) {
			m_passed = true;
			m_events.push_back({ Ev::Passed });
		}
		m_res += (std::min(1.0, m_chain / 24.0) - m_res) * std::min(1.0, dt * 3);
		if (m_M <= 0) {
			Finish(End::Magicka);
			return;
		}
		if (now > m_endT) {
			Finish(End::Done);
		}
	}

	void Rite::Abandon() { Finish(End::Abandon); }

	void Rite::Finish(End a_why)
	{
		if (over()) {
			return;
		}
		m_end = a_why;
		for (auto& h : m_holds) {
			h = -1;
		}
		Result r;
		r.why = a_why;
		r.pct = static_cast<int>(std::lround(m_score / m_max * 100));
		r.ok = a_why == End::Done && r.pct >= m_pass * 100 - 1e-9;
		if (r.ok) {
			if (r.pct >= 100) {
				r.grade = "Flawless", r.mult = 3, r.inspire = 50;
			} else if (r.pct >= 90) {
				r.grade = "Mastered", r.mult = 2, r.inspire = 35;
			} else if (r.pct >= 75) {
				r.grade = "Understood", r.mult = 1.5, r.inspire = 25;
			} else {
				r.grade = "Learned", r.mult = 1, r.inspire = 15;
			}
		}
		r.xp = static_cast<int>(std::lround(TierOf(m_tier).xp * r.mult * DiffOf(m_diff).xp));
		m_result = r;
		m_events.push_back({ Ev::Finish });
	}

	std::vector<Event> Rite::TakeEvents()
	{
		std::vector<Event> e;
		e.swap(m_events);
		return e;
	}
}
