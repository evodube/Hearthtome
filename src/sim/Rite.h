// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

#include <array>
#include <string>
#include <vector>

// The rite's rules, ported from the preview: plain C++, no game code. The tome's song is played as runes falling to a
// ring on four lanes (W, A, S, D); each rune you speak on time plays its note and writes a little more of the spell's
// sigil. Runes you miss, and the rite itself, drain your Magicka; learn enough of the sigil before the song ends to
// keep the spell. tests/rite_test.cpp plays it by script.
namespace ht
{
	// ---------------------------------------------------------------- the data (as the preview's tables)
	struct School
	{
		const char*  key;          // Destruction ...
		int          rgb[3];       // its colour
		double       root;         // Hz
		int          sides, step;  // its sigil: a polygon (or a star, stepping round)
		const char*  spells[5];    // the preview's example spell per tome
	};
	struct Tier
	{
		const char* name;
		int         req;     // the skill the tome asks for
		double      bpm;
		double      appr;    // seconds a rune takes from the edge to the ring
		double      cost;    // the rite's own drain over the song (of a full Magicka)
		double      xp;      // experience for learning it (times the grade and the difficulty)
	};
	struct Diff
	{
		const char* name;
		double      win;   // the timing windows, times
		double      appr;  // the runes' fall time, times
		double      cost;  // the Magicka drain, times
		double      pass;  // the sigil you need, 0..1
		double      xp;    // experience, times
	};
	inline constexpr int kSchools = 5, kTiers = 5, kDiffs = 4, kLanes = 4;
	const School& SchoolOf(int a_i);
	const Tier&   TierOf(int a_i);
	const Diff&   DiffOf(int a_i);
	int           TierForSkill(int a_minimumSkill);  // a spell's minimum skill (0, 25, 50, 75, 100) to its tome
	const char*   DiffWord(int a_gap);              // the tome's ask over your skill, in a word (Easy .. Reckless)

	// the lanes: W up, A left, S down, D right (screen: y down)
	struct Lane
	{
		double dx, dy;
		char   key;
	};
	const Lane& LaneOf(int a_l);

	// a rune's glyph, per lane: polylines in -1..1
	using Poly = std::vector<std::array<double, 2>>;
	const std::vector<Poly>& Glyph(int a_lane);
	// the spell's sigil for a school (the preview's buildSigil), in pixels about the ring's middle, and its length
	const std::vector<Poly>& Sigil(int a_school, double* a_length = nullptr);

	// ---------------------------------------------------------------- the songs
	struct Song
	{
		const char*              name;
		const char*              inst;     // the lead: fiddle, acoustic_guitar_nylon ... (and what the menu says)
		int                      mode[7];  // semitones of the scale's degrees
		double                   root, oct, back;
		std::vector<int>         prog;     // the chord (a degree) under each bar
		std::vector<std::string> mel;      // a bar each: "degree,eighths,level" tokens, r = rest
	};
	constexpr int kVariants = 4;  // songs a tome (a school and tier): which one a spell plays is fixed by its name
	const Song&   SongOf(int a_school, int a_tier, int a_variant = 0);
	int           VariantOf(const char* a_spellName);  // (FNV-1a of its UTF-8 bytes, mod kVariants: the preview's variantOf)
	double      Semi(const Song& a_s, int a_degree);
	double      Hz(const Song& a_s, int a_degree, double a_oct);
	std::array<double, 3> Triad(const Song& a_s, int a_chord, double a_oct);

	struct SongNote
	{
		int bar, pos, d, len, lvl;  // bar, its place in eighths, degree, length in eighths, level (0 main .. 2 everything)
	};
	std::vector<SongNote> Parse(const Song& a_s);
	const char*           LeadWords(const char* a_inst);  // "a fiddle", "an English horn" ...

	// ---------------------------------------------------------------- the chart
	struct Note
	{
		double t = 0;       // song seconds it reaches the ring
		int    lane = 0;
		double f = 0;       // its pitch (Hz)
		double len = 0;     // how long its note sounds (a tap)
		double end = -1;    // a hold's end (song seconds), or -1
		int    st = 0;      // 0 coming, 1 done, 2 held, 3 missed
		bool   hold() const { return end >= 0; }
	};
	struct Chart
	{
		std::vector<Note> notes;
		int               bars = 0;
	};
	Chart MakeChart(const Song& a_s, int a_tier, int a_diff);

	// ---------------------------------------------------------------- the rite
	constexpr int kChainStep = 10;  // a chain milestone every this many runes (most songs run 30 to 80)

	enum class Ev
	{
		Hit,      // a rune spoken on time: perfect or good (its note plays)
		Stray,    // a key with no rune near
		Miss,     // a rune let go by
		Broken,   // a hold let go of too soon (its note stops)
		HoldDone, // a hold carried to its end
		Chain,    // the chain reached another kChainStep runes
		Passed,   // enough of the sigil: the spell takes hold
		Low,      // Magicka under 15% (on), or back over it (off)
		Finish
	};
	struct Event
	{
		Ev   kind;
		int  lane = -1, note = -1;
		bool perfect = false, on = false;
	};
	enum class End
	{
		None,
		Done,     // the song's over
		Magicka,  // ran dry
		Abandon
	};
	struct Result
	{
		bool        ok = false;
		int         pct = 0;
		const char* grade = "Failed";
		double      mult = 0;     // the experience's: Learned 1, Understood 1.5, Mastered 2, Flawless 3
		int         inspire = 0;  // Inspired: Magicka regenerates this much faster (%): 15, 25, 35, 50 by the grade
		int         xp = 0;
		End         why = End::None;
	};

	class Rite
	{
	public:
		// a_skill: the player's skill in the school
		// a_window: the timing's forgiveness (1 .. 1.5, the windows widened by it)
		void Begin(int a_school, int a_tier, int a_diff, int a_skill, double a_window = 1.0, int a_variant = 0);

		// a_now: the judge's clock (song seconds of what's being heard, less the calibration)
		void Update(double a_now, double a_dt);
		void Press(int a_lane, double a_now);
		void Release(int a_lane, double a_now);
		void Abandon();
		std::vector<Event> TakeEvents();

		bool          over() const { return m_end != End::None; }
		const Result& result() const { return m_result; }

		// what the HUD shows
		const School& school() const { return SchoolOf(m_school); }
		const Tier&   tier() const { return TierOf(m_tier); }
		const Diff&   diff() const { return DiffOf(m_diff); }
		const Song&   song() const { return *m_song; }
		int           schoolIndex() const { return m_school; }
		int           tierIndex() const { return m_tier; }
		int           diffIndex() const { return m_diff; }
		const std::vector<Note>& notes() const { return m_chart.notes; }
		const Note*   held(int a_lane) const { return m_holds[a_lane] >= 0 ? &m_chart.notes[m_holds[a_lane]] : nullptr; }
		int           heldIndex(int a_lane) const { return m_holds[a_lane]; }
		double magicka() const { return m_M; }
		double frac() const { return m_max > 0 ? m_score / m_max : 0.0; }
		double pass() const { return m_pass; }
		bool   passed() const { return m_passed; }
		bool   low() const { return m_low; }
		int    chain() const { return m_chain; }
		int    missRun() const { return m_missRun; }      // runes missed in a row (0 after a hit)
		int    best() const { return m_best; }
		int    perfect() const { return m_perf; }
		int    good() const { return m_good; }
		int    missed() const { return m_miss; }
		double res() const { return m_res; }          // the chain's resonance, 0..1 (the music swells with it)
		double beat() const { return m_b; }           // seconds a beat
		double appr() const { return m_appr; }        // a rune's fall
		double length() const { return m_endT; }      // the song's length (seconds, from its start)
		int    bars() const { return m_chart.bars; }
		int    endBeat() const { return m_endNb; }    // the beat the closing chord falls on
		double now() const { return m_now; }

	private:
		void Cost(double a_x);
		void HitNote(int a_i, double a_dt);
		void MissNote(int a_i);
		void Tail(int a_i, bool a_ok);
		void Finish(End a_why);

		int         m_school = 0, m_tier = 0, m_diff = 1;
		const Song* m_song = nullptr;
		Chart       m_chart;
		double      m_b = 0.5, m_ws = 1, m_f = 1, m_pw = 0.1, m_gw = 0.2, m_appr = 2, m_pass = 0.6;
		double      m_max = 1, m_endT = 0, m_drain = 0;
		int         m_endNb = 0;
		double      m_M = 1, m_score = 0, m_used = 0, m_res = 0, m_now = -1;
		int         m_chain = 0, m_missRun = 0, m_best = 0, m_perf = 0, m_good = 0, m_miss = 0;
		bool        m_passed = false, m_low = false;
		int         m_holds[kLanes]{ -1, -1, -1, -1 };
		End         m_end = End::None;
		Result      m_result;
		std::vector<Event> m_events;
	};
}
