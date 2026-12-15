// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
//
// The rite's sound, rendered offline: each school's theme as the preview's "Play theme" plays it (the band under eight
// bars of its Adept song, the lead playing the melody), written to build/theme_<school>.wav, with its loudness. And
// the checks: a held note stops when let go of, the Song and Notes volumes each turn only their own part down.
// g++ -std=c++20 -O2 -Isrc -Iextern tests/music_test.cpp src/music/Mixer.cpp src/music/Band.cpp src/sim/Rite.cpp -o music_test

#define MINIMP3_IMPLEMENTATION
#include "minimp3/minimp3_ex.h"

#include "music/Band.h"
#include "music/Mixer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>

using namespace hm;

namespace
{
	int g_fail = 0;
	void Check(bool a_ok, const char* a_what)
	{
		std::printf("%s  %s\n", a_ok ? "ok  " : "FAIL", a_what);
		g_fail += a_ok ? 0 : 1;
	}

	int Load(Mixer& m, const std::string& a_dir, const std::string& a_inst)
	{
		int n = 0;
		for (const auto& e : std::filesystem::directory_iterator(a_dir + "/" + a_inst)) {
			if (e.path().extension() != ".mp3") {
				continue;
			}
			mp3dec_t           dec;
			mp3dec_file_info_t info{};
			if (mp3dec_load(&dec, e.path().string().c_str(), &info, nullptr, nullptr) || !info.samples) {
				continue;
			}
			std::vector<std::int16_t> pcm(info.samples / info.channels);
			for (std::size_t i = 0; i < pcm.size(); ++i) {
				pcm[i] = info.buffer[i * info.channels];
			}
			std::free(info.buffer);
			m.AddSample(a_inst, std::stoi(e.path().stem().string()), std::move(pcm), info.hz);
			++n;
		}
		return n;
	}

	void Wav(const std::string& a_path, const std::vector<float>& a_lr, int a_rate)
	{
		std::ofstream f(a_path, std::ios::binary);
		auto          u32 = [&](std::uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
		auto          u16 = [&](std::uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
		const std::uint32_t bytes = static_cast<std::uint32_t>(a_lr.size() * 2);
		f.write("RIFF", 4), u32(36 + bytes), f.write("WAVEfmt ", 8), u32(16), u16(1), u16(2), u32(a_rate), u32(a_rate * 4), u16(4), u16(16);
		f.write("data", 4), u32(bytes);
		for (const float x : a_lr) {
			u16(static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(std::clamp(x, -1.0f, 1.0f) * 32767))));
		}
	}

	double Rms(const std::vector<float>& a, std::size_t from = 0, std::size_t to = SIZE_MAX)
	{
		to = std::min(to, a.size());
		double s = 0;
		for (std::size_t i = from; i < to; ++i) {
			s += a[i] * a[i];
		}
		return to > from ? std::sqrt(s / (to - from)) : 0;
	}

	// the preview's "Play theme": t0 0.3 s in, four beats of count-in, eight bars of the Adept song with its melody
	std::vector<float> Theme(Mixer& m, int a_school, double a_res = .5)
	{
		const auto&  s = ht::SongOf(a_school, 2);
		const double b = 60.0 / ht::TierOf(2).bpm, t0 = .3;
		Band         band(m, s, a_school);
		const int    bus = m.NewBus();
		m.SetDelay(b * .75);
		m.SetBus(bus, Chan::Song, s.back);
		for (int nb = 0; nb < 4 + 8 * 4; ++nb) {
			const double t = t0 + nb * b;
			band.Beat(t, nb, b);
			if (nb % 4 == 0) {
				const int k = nb / 4 - 1;
				band.Bar(t, b, k < 0 ? 0 : s.prog[k], k < 0 ? -1 : k, a_res);
			}
		}
		m.SetBus(bus, Chan::Notes, 1);
		for (const auto& n : ht::Parse(s)) {
			if (n.bar < 8) {
				band.Lead(ht::Hz(s, n.d, s.oct), t0 + (4 + n.bar * 4 + n.pos / 2.0) * b, n.len / 2.0 * b * .95, .15, n.len >= 4);
			}
		}
		const int          frames = static_cast<int>((36 * b + 1.5) * m.Rate());
		std::vector<float> out(static_cast<std::size_t>(frames) * 2);
		for (int at = 0; at < frames; at += 512) {
			m.Render(out.data() + static_cast<std::size_t>(at) * 2, std::min(512, frames - at));
		}
		return out;
	}
}

int main(int argc, char** argv)
{
	const std::string dir = argc > 1 ? argv[1] : "assets/instruments";
	std::filesystem::create_directories("build");
	for (int sc = 0; sc < ht::kSchools; ++sc) {
		Mixer m(48000);
		int   got = 0;
		for (const auto& i : BandOf(sc)) {
			got += Load(m, dir, i);
		}
		const auto out = Theme(m, sc);
		Wav("build/theme_" + std::string(ht::SchoolOf(sc).key) + ".wav", out, 48000);
		double pk = 0;
		for (const float x : out) {
			pk = std::max(pk, static_cast<double>(std::abs(x)));
		}
		char what[200];
		std::snprintf(what, sizeof what, "%s theme: %d notes recorded, rms %.4f (%.1f dB), peak %.3f", ht::SchoolOf(sc).key, got, Rms(out), 20 * std::log10(Rms(out) + 1e-9), pk);
		Check(got > 20 && Rms(out) > 0.01 && pk < 1.0, what);
	}

	// a held note let go of: quiet within 0.1 s
	{
		Mixer m(48000);
		Load(m, dir, "fiddle");
		m.SetBus(m.NewBus(), Chan::Notes, 1);
		Opts o;
		o.a = .03, o.r = .14, o.pan = .12, o.wet = 0, o.loop = true;
		const Handle h = m.Play("fiddle", 440, 0.1, 3.0, .45, o);
		std::vector<float> out(48000 * 2 * 2);
		m.Render(out.data(), 48000);  // a second
		m.Stop(h, m.Now());
		m.Render(out.data() + 48000 * 2, 48000);
		const double before = Rms(out, static_cast<std::size_t>(0.8 * 48000) * 2, 48000 * 2), after = Rms(out, static_cast<std::size_t>(1.1 * 48000) * 2, static_cast<std::size_t>(1.3 * 48000) * 2);
		char what[160];
		std::snprintf(what, sizeof what, "a held note let go of: %.1f dB quieter within 0.1 s", 20 * std::log10(before / (after + 1e-12)));
		Check(before > 0.01 && 20 * std::log10(before / (after + 1e-12)) > 18, what);
	}

	// the two volumes: the song turned down leaves the notes, and the other way round
	{
		auto level = [&](double a_song, double a_notes, bool a_lead) {
			Mixer m(48000);
			for (const auto& i : BandOf(0)) {
				Load(m, dir, i);
			}
			m.SetVolume(Chan::Song, a_song);
			m.SetVolume(Chan::Notes, a_notes);
			std::vector<float> warm(512 * 2);
			m.Render(warm.data(), 512);
			Band b(m, ht::SongOf(0, 2), 0);
			const int bus = m.NewBus();
			if (a_lead) {
				m.SetBus(bus, Chan::Notes, 1);
				b.Lead(440, m.Now() + .05, 1.0, .15, false);
			} else {
				m.SetBus(bus, Chan::Song, .26);
				b.Bar(m.Now() + .05, .68, 0, 0, .5);
			}
			std::vector<float> out(48000 * 2);
			m.Render(out.data(), 48000);
			return Rms(out);
		};
		const double song = level(1, 1, false), songOff = level(0, 1, false), lead = level(1, 1, true), leadSongOff = level(0, 1, true), leadOff = level(1, 0, true);
		char what[200];
		std::snprintf(what, sizeof what, "Song volume 0 silences the band (%.4f -> %.5f), not the notes (%.4f -> %.4f); Notes 0 silences the notes (%.5f)", song, songOff, lead, leadSongOff, leadOff);
		Check(song > 0.005 && songOff < song * 0.01 && std::abs(leadSongOff - lead) < lead * 0.05 && leadOff < lead * 0.01, what);
	}
	std::printf(g_fail ? "%d check(s) failed\n" : "all checks passed\n", g_fail);
	return g_fail ? 1 : 0;
}
