// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).

#include "Band.h"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace hm
{
	namespace
	{
		// the recordings (the MusyngKite soundfont's General MIDI instruments)
		constexpr const char* SE = "string_ensemble_1";
		constexpr const char* CH = "choir_aahs";
		constexpr const char* VO = "voice_oohs";
		constexpr const char* CB = "contrabass";
		constexpr const char* CE = "cello";
		constexpr const char* HN = "french_horn";
		constexpr const char* TK = "taiko_drum";
		constexpr const char* TP = "timpani";
		constexpr const char* HP = "orchestral_harp";
		constexpr const char* GT = "acoustic_guitar_nylon";
		constexpr const char* BL = "tubular_bells";
		constexpr const char* WB = "woodblock";
		constexpr const char* FD = "fiddle";
		constexpr const char* FL = "flute";
		constexpr const char* EH = "english_horn";

		double Mhz(int m) { return 440 * std::pow(2.0, (m - 69) / 12.0); }
		Opts   Sustain(double a = .25, double r = .5, double wet = .45)
		{
			Opts o;
			o.a = a, o.r = r, o.loop = true, o.wet = wet;
			return o;
		}
		Opts O(double a, double r, double pan, double wet, double dl = 0, bool loop = false)
		{
			Opts o;
			o.a = a, o.r = r, o.pan = pan, o.wet = wet, o.dl = dl, o.loop = loop;
			return o;
		}
		std::vector<double> V3(const std::array<double, 3>& a) { return { a[0], a[1], a[2] }; }
	}

	namespace
	{
		std::atomic<int> g_lead[ht::kSchools]{};
		// the picked leads: their instrument and words
		constexpr const char* kLeadInst[kLeads] = { nullptr, FD, GT, EH, FL, HP, CE, HN };
		constexpr const char* kLeadName[kLeads] = { "The school's own", "Fiddle", "Lute", "English horn", "Flute", "Harp", "Cello", "Horn" };
		constexpr const char* kLeadKey[kLeads] = { "Default", "Fiddle", "Lute", "EnglishHorn", "Flute", "Harp", "Cello", "Horn" };
		constexpr const char* kLeadWords[kLeads] = { nullptr, "a fiddle", "a lute", "an English horn", "a flute", "a harp", "a cello", "a horn" };
	}
	const char* LeadName(int a_l) { return kLeadName[std::clamp(a_l, 0, kLeads - 1)]; }
	const char* LeadKey(int a_l) { return kLeadKey[std::clamp(a_l, 0, kLeads - 1)]; }
	const char* LeadWordsFor(int a_school, const char* a_songInst)
	{
		const int l = g_lead[std::clamp(a_school, 0, ht::kSchools - 1)].load();
		return l > 0 ? kLeadWords[l] : ht::LeadWords(a_songInst);
	}
	void Band::SetLead(int a_school, int a_lead) { g_lead[std::clamp(a_school, 0, ht::kSchools - 1)] = std::clamp(a_lead, 0, kLeads - 1); }

	std::vector<std::string> BandOf(int a_school)
	{
		static const std::vector<std::string> k[ht::kSchools] = {
			{ FD, SE, CE, CB, HN, CH, TK, TP },
			{ GT, CE, CB, VO, SE, TK, WB },
			{ EH, CH, CB, HN, TK, TP, SE },
			{ FL, HP, SE, CH, BL, TK, CB },
			{ HP, CH, VO, SE, CB, BL, TK }
		};
		const int                s = std::clamp(a_school, 0, ht::kSchools - 1);
		std::vector<std::string> v = k[s];
		for (const char* i : { HP, HN, BL, CB, TK }) {  // (the rite's end: Learned, Failed)
			if (std::find(v.begin(), v.end(), i) == v.end()) {
				v.emplace_back(i);
			}
		}
		if (const int l = g_lead[s].load(); l > 0 && std::find(v.begin(), v.end(), kLeadInst[l]) == v.end()) {
			v.emplace_back(kLeadInst[l]);
		}
		return v;
	}

	namespace
	{
		std::atomic<double> g_choir{ 1.0 };
	}
	void Band::SetChoir(double a_v) { g_choir = std::clamp(a_v, 0.0, 1.0); }

	void Band::Chord(const char* a_inst, const std::vector<double>& fs, double t, double d, double v, Opts o, double a_spread)
	{
		if (a_inst == CH || a_inst == VO) {  // the choir and the voices: their own level (off: not played at all)
			const double c = g_choir.load();
			if (c <= 0.0) {
				return;
			}
			v *= c * c;
		}
		const double base = o.pan;
		for (std::size_t i = 0; i < fs.size(); ++i) {
			o.pan = a_spread != 0 ? (static_cast<double>(i) - (static_cast<double>(fs.size()) - 1) / 2) * a_spread : base;
			m_mix.Play(a_inst, fs[i], t, d, v, o);
		}
	}

	void Band::Tk(double t, double v, int m, double pan) { m_mix.Play(TK, Mhz(m), t, 2.2, v, O(.004, .4, pan, .35)); }

	void Band::Beat(double t, int nb, double b)
	{
		switch (m_school) {
		case 0:
			{
				const int k = nb % 4;
				if (k == 0) {
					Tk(t, .75, 36), Tk(t + b * .5, .25, 43, .2);
				} else if (k == 1) {
					Tk(t, .35, 45, -.2);
				} else if (k == 2) {
					Tk(t, .6, 36), Tk(t + b * .5, .4, 38);
				} else {
					Tk(t, .35, 45, -.2), Tk(t + b * .5, .2, 47, .2), Tk(t + b * .75, .3, 43);
				}
				break;
			}
		case 1:
			{
				const int k = nb % 4;
				if (k == 0) {
					Tk(t, .6, 36);
				} else if (k == 2) {
					Tk(t, .42, 41);
				} else {
					m_mix.Play(WB, Mhz(64), t, .6, .34, O(.004, .25, .3, .3));
				}
				m_mix.Play(WB, Mhz(70), t + b * .5, .4, .12, O(.004, .25, -.3, .3));
				break;
			}
		case 2:
			if (nb % 2 == 0) {
				Tk(t, .62, 36), Tk(t + b * .28, .36, 36);
			}
			break;
		case 3:
			if (nb % 2 == 0) {
				Tk(t, nb % 4 == 0 ? .36 : .24, 38);
			}
			break;
		default:
			if (nb % 2 == 0) {
				Tk(t, nb % 4 == 0 ? .42 : .28, 38);
			}
			break;
		}
	}

	void Band::Bar(double t, double b, int c, int i, double a_res)
	{
		const double R = .6 + .8 * a_res;
		switch (m_school) {
		case 0:  // Destruction: strings and cellos driving, the bass, choir in the second half, horns and timpani
			{
				Chord(SE, V3(ht::Triad(m_s, c, 1)), t, b * 4, .3, Sustain(.25, .5, .55), .7);
				const double xs[8] = { 0, .5, 1, 1.5, 2, 2.5, 3, 3.5 };
				for (int j = 0; j < 8; ++j) {
					m_mix.Play(CE, Hz(c, .5), t + xs[j] * b, b * .42, j % 2 ? .22 : .34, O(.008, .07, -.3, .3));
				}
				auto cb = Sustain(.02, .5, .3);
				m_mix.Play(CB, Hz(c, .5), t, b * 4, .32, cb);
				if (i < 0) {
					return;
				}
				if (i >= 8 || i % 4 >= 2) {
					Chord(CH, V3(ht::Triad(m_s, c, 1)), t, b * 4, .3 * R, Sustain(.25, .5, .75), .5);
				}
				if (i % 4 == 0) {
					Chord(HN, { Hz(c, .5), Hz(c + 4, .5) }, t, b * 2.5, .36, O(.06, .5, 0, .6, 0, true), .3);
				}
				if (i % 2 == 0) {
					m_mix.Play(TP, Hz(c, .5), t, 3, .5, O(.004, .5, 0, .45));
				}
				break;
			}
		case 1:  // Alteration: cellos, a walking bass, voices, then strings
			{
				Chord(CE, V3(ht::Triad(m_s, c, .5)), t, b * 4, .26, Sustain(.25, .5, .5), .5);
				m_mix.Play(CB, Hz(c, .25), t, b * 1.9, .4, O(.01, .2, 0, .3));
				m_mix.Play(CB, Hz(c, .25), t + b * 2, b * 1.9, .36, O(.01, .2, 0, .3));
				if (i >= 4) {
					Chord(VO, V3(ht::Triad(m_s, c, 1)), t, b * 4, .24 * R, Sustain(.25, .5, .75), .5);
				}
				if (i >= 8) {
					Chord(SE, V3(ht::Triad(m_s, c, 1)), t, b * 4, .16, Sustain(.25, .5, .6), .7);
				}
				break;
			}
		case 2:  // Conjuration: a low drone, a choir, a far horn, timpani
			{
				m_mix.Play(CB, Hz(c, .5), t, b * 4, .32, Sustain(.3, .5, .45));
				Chord(SE, V3(ht::Triad(m_s, c, .5)), t, b * 4, .12, Sustain(.5, .5, .65), .6);
				if (i < 0) {
					return;
				}
				Chord(CH, V3(ht::Triad(m_s, c, 1)), t, b * 4, .24 * R, Sustain(.6, .7, .85), .5);
				if (i % 4 == 0) {
					m_mix.Play(HN, Hz(c, 1), t, b * 3, .28, O(.6, .9, .3, .75, 0, true));
				}
				if (i % 8 == 0) {
					m_mix.Play(TP, Hz(c, .5), t, 3, .45, O(.004, .25, 0, .6));
				}
				break;
			}
		case 3:  // Illusion: high strings, a choir, the bass, a harp's arpeggio, a bell
			{
				Chord(SE, V3(ht::Triad(m_s, c, 2)), t, b * 4, .17, Sustain(.4, .5, .75), .8);
				Chord(CH, V3(ht::Triad(m_s, c, 1)), t, b * 4, .15 * R, Sustain(.5, .5, .85), .6);
				m_mix.Play(CB, Hz(c, .5), t, b * 4, .26, Sustain(.3, .5, .5));
				const int tones[4] = { c, c + 2, c + 4, c + 7 }, ks[8] = { 0, 1, 2, 3, 2, 1, 0, 1 };
				for (int j = 0; j < 8; ++j) {
					m_mix.Play(HP, Hz(tones[ks[j]], 1), t + j * b * .5, 2.4, .26, O(.004, .4, -.4 + j * .1, .6, .15));
				}
				if (i >= 0 && i % 4 == 0) {
					m_mix.Play(BL, Hz(c, 2), t, 3.2, .3, O(.004, .25, .3, .8, .3));
				}
				break;
			}
		default:  // Restoration: choir and voices, strings, the bass, a bell
			{
				Chord(CH, V3(ht::Triad(m_s, c, 1)), t, b * 4, .3 * R, Sustain(.25, .5, .8), .5);
				Chord(VO, V3(ht::Triad(m_s, c, .5)), t, b * 4, .2 * R, Sustain(.4, .5, .75), .4);
				Chord(SE, V3(ht::Triad(m_s, c, .5)), t, b * 4, .14, Sustain(.4, .5, .6), .6);
				m_mix.Play(CB, Hz(c, .5), t, b * 1.9, .32, O(.02, .3, 0, .35));
				m_mix.Play(CB, Hz(c, .5), t + b * 2, b * 1.9, .28, O(.02, .3, 0, .35));
				if (i >= 0 && i % 4 == 0) {
					m_mix.Play(BL, Hz(c, 2), t, 3.2, .32, O(.004, .25, .25, .8));
				}
				break;
			}
		}
	}

	void Band::Ending(double t, double b)
	{
		const auto fs = ht::Triad(m_s, 0, 1);
		Chord(CH, V3(fs), t, b * 6, .32, Sustain(.2, 1.2, .85), .5);
		Chord(SE, { fs[0] / 2, fs[1] / 2, fs[2] / 2 }, t, b * 6, .24, Sustain(.2, 1.2, .45), .6);
		m_mix.Play(CB, Hz(0, .5), t, b * 6, .36, Sustain(.25, 1.2, .45));
		Tk(t, .8, 36);
		m_mix.Play(TP, Hz(0, .5), t, 3, .45, O(.004, .25, 0, .5));
		m_mix.Play(BL, Hz(0, 2), t, 3.2, .25, O(.004, .25, 0, .8));
	}

	Handle Band::Lead(double f, double t, double d, double v, bool h, Handle* a_second)
	{
		if (a_second) {
			*a_second = 0;
		}
		if (const int l = g_lead[m_school].load(); l > 0) {
			// a lead the player picked: played as the school that owns it plays it, moved by octaves into its range
			int lo = 0, hi = 127;
			if (m_mix.Range(kLeadInst[l], lo, hi)) {
				double m = 69 + 12 * std::log2(f / 440);
				while (m < lo - 2) {
					f *= 2, m += 12;
				}
				while (m > hi + 2) {
					f /= 2, m -= 12;
				}
			}
			switch (l) {
			case 1: return m_mix.Play(FD, f, t, d, v * 3, O(.03, .14, .12, .32, 0, true));
			case 2:
			case 5:
				{
					const Handle a = l == 2 ? m_mix.Play(GT, f, t, std::max(d, 2.2), v * 2.8, O(.002, .35, -.15, .32)) : m_mix.Play(HP, f, t, 2.6, v * 3.7, O(.002, .4, -.1, .38));
					if (h && a_second) {
						*a_second = m_mix.Play(SE, f, t, d, v * (l == 2 ? .35 : .3), O(.2, .3, 0, .6, 0, true));
					}
					return a;
				}
			case 3: return m_mix.Play(EH, f, t, d, v * 3, O(.04, .2, .1, .35, 0, true));
			case 4: return m_mix.Play(FL, f, t, d, v * 2.8, O(.04, .2, .15, .38, 0, true));
			case 6: return m_mix.Play(CE, f, t, d, v * 3, O(.05, .2, .1, .35, 0, true));
			default: return m_mix.Play(HN, f, t, d, v * 2.6, O(.06, .25, .1, .4, 0, true));
			}
		}
		switch (m_school) {
		case 0: return m_mix.Play(FD, f, t, d, v * 3, O(.03, .14, .12, .32, 0, true));
		case 1:
			{
				const Handle a = m_mix.Play(GT, f, t, std::max(d, 2.2), v * 2.8, O(.002, .35, -.15, .32));
				if (h && a_second) {
					*a_second = m_mix.Play(SE, f, t, d, v * .35, O(.2, .3, 0, .6, 0, true));
				}
				return a;
			}
		case 2: return m_mix.Play(EH, f, t, d, v * 3, O(.04, .2, .1, .35, 0, true));
		case 3: return m_mix.Play(FL, f, t, d, v * 2.8, O(.04, .2, .15, .38, 0, true));
		default:
			{
				const Handle a = m_mix.Play(HP, f, t, 2.6, v * 3.7, O(.002, .4, -.1, .38));
				if (h && a_second) {
					*a_second = m_mix.Play(SE, f, t, d, v * .3, O(.2, .3, 0, .6, 0, true));
				}
				return a;
			}
		}
	}

	// ---- the rite's own sounds (the preview's tone() and noise())
	void Band::Click(Mixer& m) { m.Tone(Mixer::Wave::Sine, 1320, m.Now(), .08, .04, .2); }
	void Band::Miss(Mixer& m, double root)
	{
		const double t = m.Now();
		m.Noise(t, .25, .13, Mixer::Filt::Bandpass, 520, 1.2, .3);
		m.Tone(Mixer::Wave::Saw, root * .94, t, .25, .04, .2, root * .66);
	}
	void Band::Bell(Mixer& m, double f, double t, double v)
	{
		m.Tone(Mixer::Wave::Sine, f, t, 2.4, v, .7);
		m.Tone(Mixer::Wave::Sine, f * 2.4, t, 1.4, v * .35, .7);
		m.Tone(Mixer::Wave::Sine, f * 3.9, t, .6, v * .15, .7);
	}
	void Band::Fail(Mixer& m, double root)
	{
		const double t = m.Now();
		m.Noise(t, 1.4, .35, Mixer::Filt::Lowpass, 300, .8, .5);
		m.Tone(Mixer::Wave::Saw, root, t, 1.6, .08, .5, root * .4);
	}
	void Band::Learned(Mixer& m, const ht::Song& s, double t)
	{
		auto H = [&](double st, double oct) { return s.root * oct * std::pow(2.0, st / 12); };
		const int g[7] = { 0, 4, 7, 12, 16, 19, 24 };
		for (int i = 0; i < 7; ++i) {
			m.Play(HP, H(g[i], 1), t + i * .075, 2.8, .30, O(.002, .5, -.45 + i * .15, .6));
		}
		for (const int st : { 0, 7, 12 }) {
			m.Play(HN, H(st, .5), t + .35, 2.6, .30, O(.25, 1.2, (st - 6) * .05, .7, 0, true));
		}
		m.Play(BL, H(12, 2), t + .55, 3.2, .2, O(.004, .8, .3, .8));
	}
	void Band::Failed(Mixer& m, const ht::Song& s, double t)
	{
		auto H = [&](double st, double oct) { return s.root * oct * std::pow(2.0, st / 12); };
		m.Play(BL, H(0, 2), t, 4, .32, O(.004, 1.2, -.15, .85, .15));
		m.Play(BL, H(1, 2), t + .02, 4, .16, O(.004, 1.2, .15, .85));
		m.Play(CB, H(0, .5), t, 3, .36, O(.05, 1.6, 0, .5, 0, true));
		m.Play(TK, 55.0, t, 2.2, .7, O(.004, .4, 0, .4));
	}
	void Band::Swell(Mixer& m, const ht::Song& s, double t)
	{
		auto      H = [&](double st, double oct) { return s.root * oct * std::pow(2.0, st / 12); };
		const int g[4] = { 0, 7, 12, 19 };
		for (int i = 0; i < 4; ++i) {
			m.Play(HP, H(g[i], 2), t + i * .055, 1.6, .11, O(.002, .45, -.3 + i * .2, .7));
		}
		m.Play(BL, H(24, 1), t + .22, 2.0, .05, O(.004, .7, .2, .8));
	}
	void Band::Tom(Mixer& m, double t, double f, double v, double dec)
	{
		m.Tone(Mixer::Wave::Sine, f, t, dec, v, .15, f * .45);
		m.Noise(t, .04, v * .22, Mixer::Filt::Lowpass, 1400, .7, .1);
	}
	void Band::Rim(Mixer& m, double t, double v)
	{
		m.Tone(Mixer::Wave::Triangle, 820, t, .04, v, .15);
		m.Noise(t, .02, v * .5, Mixer::Filt::Bandpass, 2500, 2, .1);
	}
}
