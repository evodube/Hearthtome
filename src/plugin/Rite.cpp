// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Rite.h"

#include "../music/Band.h"
#include "../sim/Rite.h"
#include "Audio.h"
#include "Config.h"
#include "Inspire.h"
#include "Lang.h"
#include "Overlay.h"
#include "Render3D.h"
#include "Scene.h"
#include "Scorch.h"
#include "SteamOverlay.h"
#include "Ui.h"

namespace Rite
{
	namespace
	{
		using namespace Ui;
		constexpr double kPi = 3.14159265358979323846;

		std::mt19937 g_rng{ 7 };
		double       Rnd(double a = 0, double b = 1) { return std::uniform_real_distribution<double>(a, b)(g_rng); }

		// the stage (the preview's): the ring's middle, the ring's radius (where runes are spoken), where they come from
		constexpr float W = 1920, H = 1080, CX = 960, CY = 468, RH = 178, RS = 400;

		std::mutex g_mtx;
		enum class Phase
		{
			Idle,
			Menu,    // the tome's menu
			Cal,     // the timing calibration
			Rite,    // the song playing
			Result
		};
		Phase  g_phase = Phase::Idle;
		bool   g_paused = false;
		double g_vt = 0.0;  // seconds since it opened (the drawing's clock)

		// the tome
		Tome::Read      g_read;
		std::string     g_spell;
		RE::ActorValue  g_av = RE::ActorValue::kAlteration;
		int             g_school = 0, g_tier = 0, g_skill = 0, g_diff = 1;
		int             g_variant = 0;  // which of the tome's four songs (fixed by the spell's name)
		bool            g_used = false;
		bool            g_keep = false;   // this rite's tome is scorched, not lost, if it fails (the setting as it began)
		int             g_inspire = 0;    // Inspired's strength (%), given once the rite's closed

		// the rite and its music
		ht::Rite                  g_rite;
		std::unique_ptr<hm::Band> g_band;
		int                       g_bus = 0;
		double                    g_t0 = 0.0;
		int                       g_nb = 0;
		std::vector<std::array<hm::Handle, 2>> g_ht;  // each rune's note (a held one stops when it breaks)
		double                    g_H = -1.0;           // the song's seconds as heard (the drawing's)
		double                    g_now = -1.0;         // and less the calibration (the judging's)
		bool                      g_resultShown = false;
		double                    g_resultAt = 0.0;

		// what's drawn
		double g_sf = 0.0, g_shake = 0.0, g_pulse = 0.0;
		float  g_gflash[4]{};
		struct Part
		{
			double x, y, vx, vy, life, t, s;
			int    l = -1;  // its lane (its colour, with a colour for each lane)
		};
		std::vector<Part> g_parts;
		struct Ring  // a ring of light spreading: from a gate on a perfect rune (l its lane), or from the ring (l -2) on a chain's tenth
		{
			double x, y, t;
			int    l;
		};
		std::vector<Ring> g_rings;
		double            g_chainAt = -10.0;  // when the chain last reached another ten (its number shown), and it
		int               g_chainN = 0;
		double            g_missDim = 0.0;    // runes missed in a row: the edges darken
		// the intro (the spell's name, the count-in) and the outro (the fade to black before the world comes back)
		constexpr double  kIntro = 2.4, kOutro = 0.45;
		bool              g_intro = false;
		double            g_outro = -1.0;
		bool Calm() { return Config::Get().reduceFlash; }
		// the spell into your hands (a learned rite's end): the sigil, finished, held a moment, then shrinking to a point
		// of light that drops off the bottom of the screen before the result's page
		double g_finishAt = -10.0;
		struct Flight
		{
			float sc = 1, dy = 0, a = 1, flare = 0;
			double e = 0;  // how far along (eased)
		};
		Flight SigilFlight()
		{
			const double k = std::clamp((g_vt - g_finishAt - .15) / .6, 0.0, 1.0), e = k * k;
			Flight f;
			f.e = e;
			f.sc = static_cast<float>(1 - .94 * e);
			f.dy = static_cast<float>(e * (H + 60 - CY));
			f.a = static_cast<float>(1 - std::clamp((k - .85) / .15, 0.0, 1.0));
			f.flare = static_cast<float>(std::clamp((g_vt - g_finishAt) / .15, 0.0, 1.0) * (1 - e) * .8);
			return f;
		}
		struct Floaty
		{
			int         l;
			std::string txt;
			ImU32       col;
			double      t;
		};
		std::vector<Floaty> g_floats;
		struct Mote
		{
			double x, y, v, p;
		};
		std::vector<Mote> g_motes;
		std::string       g_notice;
		bool              g_noticeGood = false;
		double            g_noticeUntil = 0.0, g_noticeA = 0.0;
		double            g_hudA = 0, g_menuA = 0, g_calA = 0, g_pauseA = 0, g_resA = 0, g_shadeA = 0, g_open = 0;
		int               g_ptrLane = -1;
		bool              g_laneHeld[4]{};

		// the calibration's test: two rounds of 14 beats with a two-beat break (the first 4 of each to find the beat)
		constexpr int ROUND = 14, GAP = 2, NB = ROUND * 2 + GAP;
		bool          IsBeat(int k) { return k < ROUND || k >= ROUND + GAP; }
		bool          Counts(int k) { return (k >= 4 && k < ROUND) || (k >= ROUND + GAP + 4 && k < NB); }
		int           RoundOf(int k) { return k < ROUND + GAP ? 1 : 2; }
		struct CalTest
		{
			double              t0 = 0, b = .6;
			std::vector<double> taps;
			bool                r2 = false;
		};
		std::optional<CalTest> g_ct;
		std::string            g_cst;

		// what the pages asked for (their buttons are pressed on the render thread)
		enum class Act
		{
			Begin,
			Calibrate,
			SetAside,
			Diff,
			CalStart,
			CalDone,
			CalReset,
			CalOffset,
			Pause,
			Resume,
			Abandon,
			Close
		};
		struct ActMsg
		{
			Act    a;
			int    i = 0;
			double v = 0;
		};
		std::vector<ActMsg> g_acts;
		std::mutex          g_actMtx;
		void                Post(Act a, int i = 0, double v = 0)
		{
			std::lock_guard lk(g_actMtx);
			g_acts.push_back({ a, i, v });
		}

		double Clamp(double x, double a, double b) { return std::max(a, std::min(b, x)); }
		double Offset() { return Config::Get().offsetMs / 1000.0; }
		std::string FmtMs(double s) { return fmt::format("{}{} ms", s >= 0 ? "+" : "", static_cast<int>(std::lround(s * 1000))); }

		hm::Mixer* M() { return Audio::Mix(); }
		void       ClickSound()
		{
			if (auto* m = M()) {
				m->SetBus(0, hm::Chan::Notes, 1);
				hm::Band::Click(*m);
			}
		}

#include "Hall.inl"

		// ---------------------------------------------------------------- opening and closing
		void Notice(const std::string& a_txt, bool a_good, double a_ms)
		{
			g_notice = a_txt;
			g_noticeGood = a_good;
			g_noticeUntil = a_ms > 0 ? g_vt + a_ms / 1000.0 : 1e30;
		}

		void Open()
		{
			hall::Build();
			g_vt = 0.0;
			g_parts.clear();
			g_floats.clear();
			g_motes.clear();
			for (int i = 0; i < 70; ++i) {
				g_motes.push_back({ Rnd() * W, Rnd() * H, 6 + Rnd() * 14, Rnd() * 6 });
			}
			g_notice.clear();
			g_hudA = g_menuA = g_calA = g_pauseA = g_resA = 0;
			g_shadeA = 1;
			g_open = 0;
			g_phase = Phase::Menu;
			g_paused = false;
			g_used = false;
			Scene::Open();
		}

		void Close()
		{
			if (auto* m = M()) {
				if (g_bus) {
					m->FadeBus(g_bus, .2);
				}
			}
			Audio::SetPaused(false);
			g_band.reset();
			g_bus = 0;
			g_ct.reset();
			g_phase = Phase::Idle;
			g_paused = false;
			g_outro = -1.0;
			Overlay::SetPadLanes(false);
			Scene::Close();
			if (g_used) {
				Tome::RefreshMenus();  // (the inventory under it shown again without the tome)
			}
			if (g_inspire > 0) {  // (cast once the world's back)
				const int   pct = g_inspire;
				const float hours = Config::Get().inspireHours;
				SKSE::GetTaskInterface()->AddTask([pct, hours] { Inspire::Give(pct, hours); });
				g_inspire = 0;
			}
		}

		// ---------------------------------------------------------------- the rite (the preview's begin, schedule, update, finish)
		void Begin()
		{
			auto* m = M();
			ClickSound();
			g_rite.Begin(g_school, g_tier, g_diff, g_skill, Config::Get().timingWindow / 100.0, g_variant);
			g_ht.assign(g_rite.notes().size(), { 0, 0 });
			// the tome is used up now, whether it's passed or not (unless a failure only scorches it: then at the end)
			g_keep = Config::Get().keepOnFail;
			g_inspire = 0;
			if (!g_used && !g_keep) {
				g_used = true;
				Tome::UseUp(g_read);
			}
			g_intro = Config::Get().intro;
			const double lead = g_intro ? kIntro : .6;  // (the song starts after the tome's opened)
			g_rings.clear();
			g_chainAt = -10.0;
			g_missDim = 0.0;
			g_sf = 0, g_shake = 0;
			for (auto& f : g_gflash) {
				f = 0;
			}
			for (auto& h : g_laneHeld) {
				h = false;
			}
			g_ptrLane = -1;
			g_resultShown = false;
			g_notice.clear();
			if (m) {
				g_bus = m->NewBus();
				g_band = std::make_unique<hm::Band>(*m, g_rite.song(), g_school);
				g_t0 = m->Now() + lead;
				m->SetDelay(g_rite.beat() * .75);
			} else {
				g_band.reset();
				g_t0 = g_vt + lead;
			}
			g_nb = 0;
			g_phase = Phase::Rite;
			g_paused = false;
			spdlog::info("The rite of {}: {} {}, {} ({} runes, {} bars), skill {}", g_spell, g_rite.school().key, g_rite.tier().name, g_rite.diff().name,
				g_rite.notes().size(), g_rite.bars(), g_skill);
		}

		void Schedule()
		{
			auto* m = M();
			if (!m || !g_band) {
				return;
			}
			const auto& s = g_rite.song();
			const double b = g_rite.beat();
			const int    endNb = g_rite.endBeat();
			while (g_nb <= endNb && g_t0 + g_nb * b < m->Now() + .35) {
				const int    nb = g_nb;
				const double t = g_t0 + nb * b;
				m->SetBus(g_bus, hm::Chan::Song, s.back);
				if (nb < endNb) {
					g_band->Beat(t, nb, b);
					if (nb % 4 == 0) {
						const int k = nb / 4 - 1;
						g_band->Bar(t, b, k < 0 ? 0 : s.prog[k], k < 0 ? -1 : k, g_rite.res());
					}
				} else {
					g_band->Ending(t, b);
				}
				++g_nb;
			}
			m->SetBus(g_bus, hm::Chan::Notes, 1);
		}

		std::array<double, 2> GateXY(int l, double r = RH)
		{
			const auto& L = ht::LaneOf(l);
			return { CX + L.dx * r, CY + L.dy * r };
		}
		void Burst(int l, int n, bool big)
		{
			const auto [x, y] = GateXY(l);
			if (Calm()) {
				n = (n + 1) / 2;
			}
			for (int i = 0; i < n; ++i) {
				const double a = Rnd() * kPi * 2, v = (big ? 220 : 140) * (.3 + Rnd());
				g_parts.push_back({ x, y, std::cos(a) * v, std::sin(a) * v, .6 + Rnd() * .4, 0, 2 + Rnd() * 3, l });
			}
		}
		void Judge(int l, const std::string& a_txt, ImU32 a_col) { g_floats.push_back({ l, a_txt, a_col, 0 }); }

		void StopNote(int i, double at)
		{
			if (auto* m = M(); m && i >= 0 && i < static_cast<int>(g_ht.size())) {
				m->Stop(g_ht[i][0], at);
				m->Stop(g_ht[i][1], at);
			}
		}

		void Learn(const ht::Result& r)
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc) {
				return;
			}
			if (r.ok && g_read.spell) {
				if (Config::Get().inspire && Inspire::Available()) {
					g_inspire = r.inspire;
				}
				if (!pc->HasSpell(g_read.spell)) {
					pc->AddSpell(g_read.spell);
				}
				const float xp = g_av == RE::ActorValue::kNone ? 0.0f : static_cast<float>(r.xp * Config::Get().xp);  // (a spell of no school: none)
				if (xp > 0) {
					pc->AddSkillExperience(g_av, xp);
				}
				spdlog::info("Learned {} ({}, {}%): +{:.0f} experience", g_spell, r.grade, r.pct, xp);
			} else {
				spdlog::info("The rite of {} failed ({}%, {})", g_spell, r.pct, r.why == ht::End::Magicka ? "Magicka ran dry" : r.why == ht::End::Abandon ? "abandoned" : "too little of the sigil");
			}
		}

		void Finish()
		{
			const auto& r = g_rite.result();
			auto*       m = M();
			if (m) {
				for (std::size_t i = 0; i < g_ht.size(); ++i) {
					if (g_rite.notes()[i].st == 2) {
						StopNote(static_cast<int>(i), m->Now());
					}
				}
				m->FadeBus(g_bus, r.why == ht::End::Done ? 1.2 : .2);
				g_bus = m->NewBus();
				m->SetBus(g_bus, hm::Chan::Notes, 1);
				const double t = m->Now();
				if (r.ok) {
					hm::Band::Learned(*m, g_rite.song(), t);
				} else {
					hm::Band::Failed(*m, g_rite.song(), t);
				}
			}
			Notice("", false, 0);
			g_paused = false;
			Audio::SetPaused(false);
			Learn(r);
			// a failure only scorching the tome: kept (read again after a day); learned, it's used up now
			if (g_keep && !g_used) {
				if (r.ok) {
					g_used = true;
					Tome::UseUp(g_read);
				} else if (g_read.book) {
					Scorch::Mark(g_read.book->GetFormID());
					spdlog::info("The tome {} scorched: it can be read again in a day", g_spell);
				}
			}
			g_phase = Phase::Result;
			g_finishAt = g_vt;
			g_resultAt = g_vt + (r.ok ? .95 : .9);  // (learned: once the sigil's gone into your hands)
			g_resultShown = false;
			Overlay::SetPadLanes(false);
		}

		void CloseResult()
		{
			Close();
			if (g_rite.result().ok) {
				RE::SendHUDMessage::ShowHUDMessage(TrF("Spell learned: {}", g_spell).c_str());
			}
		}

		void SetPause(bool p)
		{
			if (g_phase != Phase::Rite || p == g_paused) {
				return;
			}
			g_paused = p;
			Audio::SetPaused(p);
			Overlay::SetPadLanes(!p);
		}

		void Press(int l)
		{
			if (g_phase != Phase::Rite || g_paused) {
				return;
			}
			g_gflash[l] = 1;
			g_rite.Press(l, g_now);
		}
		void Release(int l)
		{
			if (g_phase != Phase::Rite) {
				return;
			}
			g_rite.Release(l, g_now);
		}

		void Events()
		{
			auto* m = M();
			for (const auto& e : g_rite.TakeEvents()) {
				switch (e.kind) {
				case ht::Ev::Hit:
					{
						const auto& n = g_rite.notes()[e.note];
						if (m && g_band) {
							m->SetBus(g_bus, hm::Chan::Notes, 1);
							hm::Handle second = 0;
							const hm::Handle h = g_band->Lead(n.f, m->Now(), n.hold() ? n.end - n.t + .2 : n.len, e.perfect ? .17 : .13, n.hold(), &second);
							g_ht[e.note] = { h, second };
						}
						Burst(e.lane, e.perfect ? 18 : 10, e.perfect);
						if (e.perfect && !Calm()) {
							const auto [x, y] = GateXY(e.lane);
							g_rings.push_back({ x, y, 0, e.lane });
						}
						Judge(e.lane, e.perfect ? Tr("Perfect") : Tr("Good"), e.perfect ? kBright : kBronzeHi);
						if (Config::Get().rumble) {  // (a perfect one firmer)
							Overlay::Rumble(0.0f, e.perfect ? 0.32f : 0.15f, e.perfect ? 70.0f : 50.0f);
						}
						break;
					}
				case ht::Ev::Miss:
					if (m) {
						m->SetBus(g_bus, hm::Chan::Notes, 1);
						hm::Band::Miss(*m, g_rite.school().root);
					}
					g_shake = Calm() ? 0 : .18;
					Judge(e.lane, Tr("Miss"), kHot);
					if (Config::Get().rumble) {  // (a dull thump: the heavy motor)
						Overlay::Rumble(0.35f, 0.0f, 90);
					}
					break;
				case ht::Ev::Broken:
					if (m) {
						StopNote(e.note, m->Now());
						m->SetBus(g_bus, hm::Chan::Notes, 1);
						hm::Band::Miss(*m, g_rite.school().root);
					}
					Judge(e.lane, Tr("Broken"), kHot);
					if (Config::Get().rumble) {
						Overlay::Rumble(0.3f, 0.0f, 80);
					}
					break;
				case ht::Ev::Chain:
					g_chainAt = g_vt;
					g_chainN = g_rite.chain();
					if (!Calm()) {
						g_rings.push_back({ CX, CY, 0, -2 });
					}
					if (m) {
						m->SetBus(g_bus, hm::Chan::Notes, 1);
						hm::Band::Swell(*m, g_rite.song(), m->Now());
					}
					if (Config::Get().rumble) {
						Overlay::Rumble(0.12f, 0.22f, 110);
					}
					break;
				case ht::Ev::HoldDone:
					Burst(e.lane, 14, true);
					break;
				case ht::Ev::Passed:
					Notice(Tr("The spell takes hold"), true, 1800);
					if (m) {
						m->SetBus(g_bus, hm::Chan::Notes, 1);
						hm::Band::Bell(*m, ht::Hz(g_rite.song(), 0, 2), m->Now(), .06);
					}
					break;
				case ht::Ev::Low:
					Notice(e.on ? Tr("Your focus is slipping") : "", false, 0);
					break;
				case ht::Ev::Finish:
					Finish();
					return;
				default:
					break;
				}
			}
		}

		void Update(double dt)
		{
			const double heard = M() ? Audio::Heard() : g_vt;
			g_H = heard - g_t0;
			g_now = g_H - Offset();
			Schedule();
			g_rite.Update(g_now, dt);
			Events();
		}

		// ---------------------------------------------------------------- the calibration (the preview's)
		double Median(std::vector<double> a)
		{
			if (a.empty()) {
				return 0;
			}
			std::sort(a.begin(), a.end());
			const auto m = a.size() / 2;
			return a.size() % 2 ? a[m] : (a[m - 1] + a[m]) / 2;
		}
		void EndTest(const std::string& a_msg)
		{
			g_ct.reset();
			if (!a_msg.empty()) {
				g_cst = a_msg;
			}
		}
		void StartTest()
		{
			auto* m = M();
			if (g_ct || !m) {
				return;
			}
			CalTest ct;
			ct.t0 = m->Now() + 1;
			const int bus = m->NewBus();
			m->SetBus(bus, hm::Chan::Notes, 1);
			for (int k = 0; k < NB; ++k) {
				if (IsBeat(k)) {
					const double t = ct.t0 + k * ct.b;
					hm::Band::Tom(*m, t, 125, .55, .25);
					hm::Band::Rim(*m, t, (k % ROUND) % 4 ? .14 : .24);
				}
			}
			g_ct = ct;
			g_cst = Tr("Round 1 of 2: find the beat, then tap");
		}
		void CalTap()
		{
			if (!g_ct) {
				return;
			}
			auto&        ct = *g_ct;
			const double Hh = Audio::Heard() - ct.t0;
			const int    k = static_cast<int>(std::lround(Hh / ct.b));
			if (!Counts(k)) {
				return;
			}
			const double d = Hh - k * ct.b;
			if (std::abs(d) > ct.b * .4) {
				return;
			}
			ct.taps.push_back(d);
			g_cst = TrF("Round {} of 2 · taps {} · {}", RoundOf(k), ct.taps.size(), FmtMs(Median(ct.taps)));
		}
		void CalFrame()
		{
			if (!g_ct) {
				return;
			}
			auto&        ct = *g_ct;
			const double Hh = Audio::Heard() - ct.t0;
			if (Hh > (ROUND + GAP) * ct.b - .2 && Hh < (ROUND + GAP) * ct.b && !ct.r2) {
				ct.r2 = true;
				g_cst = TrF("Round 2 of 2 · taps {}", ct.taps.size());
			}
			if (Hh > NB * ct.b + .4) {
				if (ct.taps.size() >= 8) {
					Config::Edit().offsetMs = static_cast<float>(std::clamp(Median(ct.taps) * 1000, -250.0, 250.0));
					Config::Save();
					EndTest(TrF("Done · timing offset {}", FmtMs(Offset())));
				} else {
					EndTest(Tr("Not enough taps. Try again."));
				}
			}
		}

		// ---------------------------------------------------------------- input
		int LaneOfKey(int k)
		{
			switch (k) {
			case 0x11:  // W
			case 0xC8:  // Up
				return 0;
			case 0x1E:  // A
			case 0xCB:  // Left
				return 1;
			case 0x1F:  // S
			case 0xD0:  // Down
				return 2;
			case 0x20:  // D
			case 0xCD:  // Right
				return 3;
			default:
				return -1;
			}
		}
		bool LaneKeyHeld(int l)
		{
			static const int keys[4][2] = { { 0x11, 0xC8 }, { 0x1E, 0xCB }, { 0x1F, 0xD0 }, { 0x20, 0xCD } };
			return Overlay::KeyHeld(keys[l][0]) || Overlay::KeyHeld(keys[l][1]);
		}

		void ProcessActs()
		{
			std::vector<ActMsg> acts;
			{
				std::lock_guard lk(g_actMtx);
				acts.swap(g_acts);
			}
			for (const auto& a : acts) {
				switch (a.a) {
				case Act::Begin:
					if (g_phase == Phase::Menu && Audio::Ready(hm::BandOf(g_school))) {
						Begin();
					}
					break;
				case Act::Calibrate:
					if (g_phase == Phase::Menu) {
						g_phase = Phase::Cal;
						g_cst.clear();
					}
					break;
				case Act::SetAside:
					if (g_phase == Phase::Menu) {
						spdlog::info("The tome {} set aside (kept)", g_spell);
						Close();
						return;
					}
					break;
				case Act::Diff:
					g_diff = std::clamp(a.i, 0, 3);
					Config::Edit().difficulty = g_diff;
					Config::Save();
					break;
				case Act::CalStart:
					StartTest();
					break;
				case Act::CalDone:
					EndTest("");
					g_phase = Phase::Menu;
					break;
				case Act::CalReset:
					if (!g_ct) {
						Config::Edit().offsetMs = 0;
						Config::Save();
						g_cst.clear();
					}
					break;
				case Act::CalOffset:
					Config::Edit().offsetMs = static_cast<float>(std::clamp(a.v, -250.0, 250.0));
					Config::Save();
					break;
				case Act::Pause:
					SetPause(!g_paused);
					break;
				case Act::Resume:
					SetPause(false);
					break;
				case Act::Abandon:
					if (g_phase == Phase::Rite) {
						Audio::SetPaused(false);
						g_paused = false;
						g_rite.Abandon();
						Events();
					}
					break;
				case Act::Close:
					if (g_phase == Phase::Result && g_outro < 0) {
						if (Config::Get().intro) {  // the outro: a fade to black first (Tick closes it)
							g_outro = 0.0;
							if (auto* m = M(); m && g_bus) {
								m->FadeBus(g_bus, kOutro);
							}
							break;
						}
						CloseResult();
						return;
					}
					break;
				}
			}
		}

		void HandleInput()
		{
			// the mouse: a click on the ring's side is that lane (as the preview's pointer)
			for (const auto& pr : Overlay::TakePresses()) {
				if (pr.button != 0 || g_phase != Phase::Rite || g_paused) {
					if (!pr.down && pr.button == 0 && g_ptrLane >= 0) {
						Release(g_ptrLane);
						g_ptrLane = -1;
					}
					continue;
				}
				if (pr.down && !pr.onItem) {
					const auto   st = Stage(ImVec2(pr.x, pr.y));
					const double x = st.x - CX, y = st.y - CY, a = std::atan2(y, x);
					const int    l = std::abs(a) < kPi / 4 ? 3 : std::abs(a) > kPi * 3 / 4 ? 1 : a < 0 ? 0 : 2;
					g_ptrLane = l;
					Press(l);
				} else if (!pr.down && g_ptrLane >= 0) {
					Release(g_ptrLane);
					g_ptrLane = -1;
				}
			}
			for (const int k : Overlay::TakeKeys()) {
				if (g_phase == Phase::Cal) {
					if (k == 0x01) {
						Post(Act::CalDone);
					} else {
						CalTap();
					}
					continue;
				}
				if (g_phase == Phase::Rite) {
					if (k == 0x01 || k == 0x19) {  // Esc, P
						Post(Act::Pause);
						continue;
					}
					const int l = LaneOfKey(k);
					if (l >= 0 && !g_paused) {
						g_laneHeld[l] = true;
						Press(l);
					}
					continue;
				}
				if (g_phase == Phase::Menu) {
					if (k == 0x1C) {
						Post(Act::Begin);
					} else if (k == 0x01) {
						Post(Act::SetAside);
					}
				} else if (g_phase == Phase::Result && (k == 0x1C || k == 0x01)) {
					Post(Act::Close);
				}
			}
			// a lane's key let go: its hold released
			if (g_phase == Phase::Rite) {
				for (int l = 0; l < 4; ++l) {
					if (g_laneHeld[l] && !LaneKeyHeld(l)) {
						g_laneHeld[l] = false;
						if (g_ptrLane != l) {
							Release(l);
						}
					}
				}
				if (g_ptrLane >= 0 && !Overlay::ButtonHeld(0)) {
					Release(g_ptrLane);
					g_ptrLane = -1;
				}
			}
		}

		// ---------------------------------------------------------------- the drawing's motion
		void StepVisuals(double dt)
		{
			const double fade = 1 - std::exp(-dt / .12);
			auto         to = [&](double& v, double want, double k) { v += (want - v) * k; };
			const bool   rite = g_phase == Phase::Rite;
			to(g_open, 1, 1 - std::exp(-dt / .25));
			to(g_hudA, rite ? 1 : 0, 1 - std::exp(-dt / .17));
			// one page at a time: the page going away fades out first (quickly), and only then the next fades in, so two
			// are never on screen together
			const bool   res = g_phase == Phase::Result && g_vt >= g_resultAt;
			double*      pages[4] = { &g_menuA, &g_calA, &g_pauseA, &g_resA };
			const bool   want[4] = { g_phase == Phase::Menu, g_phase == Phase::Cal, rite && g_paused, res };
			bool         leaving = false;
			for (int k = 0; k < 4; ++k) {
				if (!want[k] && *pages[k] > 0) {
					leaving = true;
				}
			}
			for (int k = 0; k < 4; ++k) {
				if (!want[k]) {
					*pages[k] = std::max(0.0, *pages[k] - dt / .1);  // (gone in a tenth of a second)
				} else if (!leaving) {
					to(*pages[k], 1, fade);
				}
			}
			to(g_shadeA, g_phase == Phase::Menu || g_phase == Phase::Cal || (rite && g_paused) || res ? 1 : 0, 1 - std::exp(-dt / .14));
			g_noticeA += ((!g_notice.empty() && g_vt < g_noticeUntil ? 1 : 0) - g_noticeA) * (1 - std::exp(-dt / .14));
			const double pdt = g_paused ? 0 : dt;
			// the beat's pulse: risen into over a few hundredths of a second and let go of slowly (not a hard flash)
			{
				const double b = g_rite.beat();
				const double want = rite && !g_paused && !Calm() && g_H > -b ? std::exp(-std::fmod(std::fmod(g_H, b) + b, b) / b * 3.2) : 0.0;
				g_pulse += (want - g_pulse) * (1 - std::exp(-dt / (want > g_pulse ? .035 : .09)));
			}
			g_rings.erase(std::remove_if(g_rings.begin(), g_rings.end(), [&](Ring& r) { return (r.t += pdt) >= (r.l == -2 ? .6 : .45); }), g_rings.end());
			// the sigil's trail as it drops
			if (g_phase == Phase::Result && g_rite.result().ok && !Calm() && pdt > 0) {
				const auto f = SigilFlight();
				if (f.e > 0 && f.a > .05f) {
					for (int i = 0; i < 2; ++i) {
						const double a = Rnd() * kPi * 2, v = 30 + Rnd() * 50;
						g_parts.push_back({ CX + (Rnd() - .5) * 20 * f.sc, CY + f.dy, std::cos(a) * v, std::sin(a) * v - 60, .35 + Rnd() * .3, 0, 1.5 + Rnd() * 2, -1 });
					}
				}
			}
			g_missDim += ((rite ? Clamp((g_rite.missRun() - 2) / 3.0, 0, 1) : 0) - g_missDim) * (1 - std::exp(-dt / .25));
			for (auto& f : g_gflash) {
				f = static_cast<float>(std::max(0.0, f - pdt * 5));
			}
			const double frac = rite || g_phase == Phase::Result ? g_rite.frac() : 0;
			g_sf += (frac - g_sf) * std::min(1.0, pdt * 6);
			g_parts.erase(std::remove_if(g_parts.begin(), g_parts.end(), [&](Part& p) { return (p.t += pdt) >= p.life; }), g_parts.end());
			for (auto& p : g_parts) {
				p.x += p.vx * pdt, p.y += p.vy * pdt;
				p.vx *= .95, p.vy *= .95;
			}
			g_floats.erase(std::remove_if(g_floats.begin(), g_floats.end(), [&](Floaty& f) { return (f.t += pdt) >= .7; }), g_floats.end());
			for (auto& m : g_motes) {
				m.y -= m.v * pdt;
				m.x += std::sin(g_vt * .5 + m.p) * 8 * pdt;
				if (m.y < -10) {
					m.y = H + 10, m.x = Rnd() * W;
				}
			}
			if (g_shake > 0 && !g_paused) {
				g_shake -= dt;
			}
		}

#include "RiteUi.inl"
	}

	// ==================================================================== the public face
	void Offer(const Tome::Read& a_read)
	{
		std::lock_guard lk(g_mtx);
		if (!Config::Get().enabled || Overlay::Broken()) {  // (or drawing the rite crashed earlier: not tried again until a restart)
			Tome::TeachAsGame(a_read);
			return;
		}
		if (a_read.book) {  // scorched by a failed rite: not yet
			if (const double h = Scorch::HoursLeft(a_read.book->GetFormID()); h > 0) {
				const int hours = std::max(1, static_cast<int>(std::ceil(h)));
				RE::SendHUDMessage::ShowHUDMessage((hours == 1 ? TrF("The pages of {} are still scorched. Try again in an hour.", a_read.book->GetName())
				                                               : TrF("The pages of {} are still scorched. Try again in {} hours.", a_read.book->GetName(), hours)).c_str());
				return;
			}
		}
		auto* pc = RE::PlayerCharacter::GetSingleton();
		if (!pc || !a_read.spell || !a_read.book) {
			return;
		}
		if (pc->HasSpell(a_read.spell)) {
			RE::SendHUDMessage::ShowHUDMessage(TrF("You already know {}.", a_read.spell->GetName()).c_str());
			return;
		}
		if (g_phase != Phase::Idle || Scene::IsOpen()) {
			return;
		}
		g_read = a_read;
		// the spell's name (a mod's spell may have none: then the tome's)
		g_spell = a_read.spell->GetName();
		if (g_spell.empty() && a_read.book) {
			g_spell = a_read.book->GetName();
		}
		if (g_spell.empty()) {
			g_spell = Tr("an unnamed spell");
		}
		// its school: the costliest effect's, else the first effect that has one (any mod's tome works the same way)
		auto schoolOf = [](RE::ActorValue a) {
			switch (a) {
			case RE::ActorValue::kDestruction: return 0;
			case RE::ActorValue::kAlteration: return 1;
			case RE::ActorValue::kConjuration: return 2;
			case RE::ActorValue::kIllusion: return 3;
			case RE::ActorValue::kRestoration: return 4;
			default: return -1;
			}
		};
		const RE::EffectSetting* fx = a_read.spell->GetAVEffect();
		if (!fx || schoolOf(fx->GetMagickSkill()) < 0) {
			for (const auto* e : a_read.spell->effects) {
				if (e && e->baseEffect && schoolOf(e->baseEffect->GetMagickSkill()) >= 0) {
					fx = e->baseEffect;
					break;
				}
			}
		}
		g_av = fx ? fx->GetMagickSkill() : RE::ActorValue::kNone;
		g_school = schoolOf(g_av);
		if (g_school < 0) {  // no school at all: a school's songs all the same (by its name), and no school's experience
			g_av = RE::ActorValue::kNone;
			g_school = static_cast<int>(std::hash<std::string>{}(g_spell) % ht::kSchools);
		}
		g_tier = ht::TierForSkill(fx ? fx->GetMinimumSkillLevel() : 0);
		g_skill = g_av == RE::ActorValue::kNone ? ht::TierOf(g_tier).req : static_cast<int>(pc->AsActorValueOwner()->GetActorValue(g_av));
		g_variant = ht::VariantOf(g_spell.c_str());
		g_diff = std::clamp(Config::Get().difficulty, 0, 3);
		Audio::Want(hm::BandOf(g_school));
		spdlog::info("The tome of {} ({}): {} {}, song {} ({}), your skill {}", g_spell, a_read.spell->GetFile(0) ? a_read.spell->GetFile(0)->GetFilename() : std::string_view("?"), ht::SchoolOf(g_school).key,
			ht::TierOf(g_tier).name, g_variant + 1, ht::SongOf(g_school, g_tier, g_variant).name, g_skill);
		Open();
	}

	void OnDataLoaded()
	{
		Scene::Register();
		Scene::Preload({ hall::kWall, hall::kWell });
		Ui::SetClickSound(&ClickSound);
		Audio::Start();
	}

	void OnGameLoaded()
	{
		std::lock_guard lk(g_mtx);
		if (Scene::IsOpen()) {
			Close();
		}
	}

	void Tick(float a_dt)
	{
		std::lock_guard lk(g_mtx);
		if (g_phase == Phase::Idle) {
			return;
		}
		const double dt = std::clamp(static_cast<double>(a_dt), 0.001, 0.05);
		Overlay::RumbleTick();
		// the game in the background or the Steam overlay up: the rite pauses (as the preview does when its tab is hidden)
		if (g_phase == Phase::Rite && !g_paused && (SteamOverlay::Open() || !Overlay::GameFocused())) {
			SetPause(true);
		}
		g_vt += dt;
		if (g_outro >= 0) {  // the fade to black, then the world
			g_outro += dt;
			if (g_outro >= kOutro) {
				CloseResult();
				return;
			}
		}
		ProcessActs();
		if (g_phase == Phase::Idle) {
			return;
		}
		if (SteamOverlay::Open() || !Overlay::GameFocused()) {
			Overlay::TakePresses();
			Overlay::TakeKeys();  // (typed into the Steam overlay, not here: a chat's Enter would answer the pause's buttons)
		} else {
			HandleInput();
		}
		if (g_phase == Phase::Rite && !g_paused) {
			Update(dt);
		}
		if (g_phase == Phase::Cal) {
			CalFrame();
		}
		if (g_phase == Phase::Menu) {
			Audio::Want(hm::BandOf(g_school));  // (a lead just picked in the settings: read in)
		}
		Overlay::SetPadLanes(g_phase == Phase::Rite && !g_paused);
		StepVisuals(dt);
		// the hall
		const bool   rite = g_phase == Phase::Rite;
		const double want = rite ? 30 + 35 * g_rite.res() : 28;
		hall::Place(dt, g_school, want, g_pulse, g_vt);
		Scene::SetMeshes({});
	}

	void Abort()
	{
		std::lock_guard lk(g_mtx);
		spdlog::error("The rite hit a problem and was closed{}", g_used ? "" : "; the tome is kept");
		Close();
	}

	void SetupUi(float a_screenH)
	{
		float w = 0, h = 0;
		Overlay::ScreenSize(w, h);
		Ui::SetStage(w, h > 0 ? h : a_screenH);
		Ui::Setup(a_screenH);
	}

	void DrawUi()
	{
		std::lock_guard lk(g_mtx);
		if (!Scene::IsOpen() || g_phase == Phase::Idle) {
			return;
		}
		DrawAll();
	}
}
