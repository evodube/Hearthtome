// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

#include "../sim/Rite.h"
#include "Mixer.h"

// The preview's orchestra, school by school: what plays under each bar and on each beat (strings, choir, horns,
// cellos, harp, bells, taiko and timpani), the lead that plays each rune's note, and the closing chord. Each school's
// backing swells with the rite's chain (its resonance). Plays into a Mixer on its clock.
namespace hm
{
	// the recordings each school's band needs (instruments\<name>\<midi>.mp3), with the lead picked for it
	std::vector<std::string> BandOf(int a_school);

	// the leads a school's notes can be played with (the settings' Instruments): 0 the school's own
	inline constexpr int kLeads = 8;
	const char*          LeadName(int a_lead);   // "The school's own", "Fiddle", "Lute" ...
	const char*          LeadKey(int a_lead);    // its INI word: Default, Fiddle, Lute, EnglishHorn ...
	const char*          LeadWordsFor(int a_school, const char* a_songInst);  // "a fiddle" ... (the menu's "led by")

	class Band
	{
	public:
		Band(Mixer& a_mix, const ht::Song& a_song, int a_school) : m_mix(a_mix), m_s(a_song), m_school(a_school) {}

		// the backing, on the song channel at the song's own level (the rite's bus)
		void Beat(double a_t, int a_nb, double a_b);
		void Bar(double a_t, double a_b, int a_chord, int a_i, double a_res);
		void Ending(double a_t, double a_b);
		// a rune's note (on the notes channel); a_hold: a held rune (it sustains)
		Handle Lead(double a_hz, double a_t, double a_dur, double a_v, bool a_hold, Handle* a_second = nullptr);

		// the choir's and the voices' level (the settings' Choir volume), 0..1 (heard as v^2, as the other volumes)
		static void SetChoir(double a_v01);
		static void SetLead(int a_school, int a_lead);  // the lead picked for a school (0 its own)

		// the rite's own sounds (on the notes channel)
		static void Click(Mixer& a_m);
		static void Miss(Mixer& a_m, double a_root);
		static void Bell(Mixer& a_m, double a_f, double a_t, double a_v);  // the spell taking hold, the rite won
		static void Fail(Mixer& a_m, double a_root);                         // the rite lost (the old sound: no recordings needed)
		// the rite's end, in the song's key: learned (a harp up two octaves of the chord, warm horns, a bell on top);
		// failed (a low toll: two bells a semitone apart, over the bass and a taiko)
		static void Learned(Mixer& a_m, const ht::Song& a_s, double a_t);
		static void Failed(Mixer& a_m, const ht::Song& a_s, double a_t);
		// the chain reaching another ten: a soft harp run up the song's fifth and octave, a bell on top
		static void Swell(Mixer& a_m, const ht::Song& a_s, double a_t);
		static void Tom(Mixer& a_m, double a_t, double a_f, double a_v, double a_dec = .45);  // the calibration's drum
		static void Rim(Mixer& a_m, double a_t, double a_v);

	private:
		double Hz(int a_d, double a_oct) const { return ht::Hz(m_s, a_d, a_oct); }
		void   Chord(const char* a_inst, const std::vector<double>& a_fs, double a_t, double a_d, double a_v, Opts a_o, double a_spread);
		void   Tk(double a_t, double a_v, int a_m = 36, double a_pan = 0);

		Mixer&          m_mix;
		const ht::Song& m_s;
		int             m_school;
	};
}
