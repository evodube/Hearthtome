// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
//
// Candidate sounds for the rite's end (learned, failed), rendered through the game's own mixer to build/stingers/*.wav
// for listening: each in the key of the Destruction Adept tome's song (D).
// g++ -std=c++20 -O2 -Isrc -Iextern tests/stingers.cpp src/music/Mixer.cpp src/music/Band.cpp src/sim/Rite.cpp -o stingers

#define MINIMP3_IMPLEMENTATION
#include "minimp3/minimp3_ex.h"

#include "music/Band.h"
#include "music/Mixer.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>

using namespace hm;

namespace
{
	void Load(Mixer& m, const std::string& a_inst)
	{
		for (const auto& e : std::filesystem::directory_iterator("assets/instruments/" + a_inst)) {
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
		}
	}
	void Wav(const std::string& a_path, const std::vector<float>& a, int rate)
	{
		std::ofstream f(a_path, std::ios::binary);
		auto u32 = [&](std::uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
		auto u16 = [&](std::uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
		const auto bytes = static_cast<std::uint32_t>(a.size() * 2);
		f.write("RIFF", 4), u32(36 + bytes), f.write("WAVEfmt ", 8), u32(16), u16(1), u16(2), u32(rate), u32(rate * 4), u16(4), u16(16), f.write("data", 4), u32(bytes);
		for (const float x : a) {
			u16(static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(std::clamp(x, -1.0f, 1.0f) * 32767))));
		}
	}
	Opts O(double a, double r, double pan, double wet, double dl = 0, bool loop = false)
	{
		Opts o;
		o.a = a, o.r = r, o.pan = pan, o.wet = wet, o.dl = dl, o.loop = loop;
		return o;
	}
	constexpr double R = 146.83;  // D3: the song's root
	double           H(double s, double oct = 1) { return R * oct * std::pow(2.0, s / 12); }
}

int main()
{
	std::filesystem::create_directories("build/stingers");
	const char* all[] = { "tubular_bells", "orchestral_harp", "choir_aahs", "voice_oohs", "string_ensemble_1", "french_horn", "timpani", "taiko_drum", "contrabass", "cello" };
	struct Take
	{
		std::string                  name;
		std::function<void(Mixer&)> play;
	};
	const double t = 0.2;
	std::vector<Take> takes = {
		// ---- learned
		{ "Learned 0 - Now (two bells)", [&](Mixer& m) { Band::Bell(m, H(0, 4), t, .07), Band::Bell(m, H(7, 4), t + .18, .05); } },
		{ "Learned A - Rising bells", [&](Mixer& m) {
			 const int s[4] = { 0, 4, 7, 12 };
			 for (int i = 0; i < 4; ++i) {
				 m.Play("tubular_bells", H(s[i], 2), t + i * .14, 3.4, .30 - i * .02, O(.004, .8, -.3 + i * .2, .8, .15));
			 }
			 const int g[8] = { 0, 4, 7, 12, 16, 19, 24, 28 };
			 for (int i = 0; i < 8; ++i) {
				 m.Play("orchestral_harp", H(g[i], 1), t + i * .06, 2.4, .22, O(.002, .5, -.4 + i * .1, .6));
			 }
		 } },
		{ "Learned B - Choir bloom", [&](Mixer& m) {
			 for (const int s : { 0, 4, 7 }) {
				 m.Play("choir_aahs", H(s, 2), t, 3.4, .34, O(.45, 1.4, (s - 4) * .1, .85, 0, true));
				 m.Play("string_ensemble_1", H(s, 1), t, 3.4, .24, O(.35, 1.4, (s - 4) * .12, .7, 0, true));
			 }
			 m.Play("contrabass", H(0, .5), t, 3.2, .34, O(.2, 1.2, 0, .45, 0, true));
			 m.Play("timpani", H(0, .5), t, 3, .45, O(.004, .5, 0, .5));
			 m.Play("tubular_bells", H(12, 2), t + .5, 3.2, .24, O(.004, .8, .25, .8, .2));
		 } },
		{ "Learned C - Harp and horns", [&](Mixer& m) {
			 const int g[7] = { 0, 4, 7, 12, 16, 19, 24 };
			 for (int i = 0; i < 7; ++i) {
				 m.Play("orchestral_harp", H(g[i], 1), t + i * .075, 2.8, .30, O(.002, .5, -.45 + i * .15, .6));
			 }
			 for (const int s : { 0, 7, 12 }) {
				 m.Play("french_horn", H(s, .5), t + .35, 2.6, .30, O(.25, 1.2, (s - 6) * .05, .7, 0, true));
			 }
			 m.Play("tubular_bells", H(12, 2), t + .55, 3.2, .2, O(.004, .8, .3, .8));
		 } },
		{ "Learned D - Fanfare", [&](Mixer& m) {
			 for (const int s : { 0, 4, 7 }) {
				 m.Play("french_horn", H(s, 1), t, .18, .30, O(.01, .08, (s - 4) * .1, .5));
				 m.Play("french_horn", H(s, 1), t + .24, 2.4, .34, O(.03, 1.0, (s - 4) * .1, .6, 0, true));
				 m.Play("string_ensemble_1", H(s, 1), t + .24, 2.6, .24, O(.08, 1.1, (s - 4) * .15, .6, 0, true));
			 }
			 m.Play("timpani", H(0, .5), t, 2, .4, O(.004, .3, 0, .4));
			 m.Play("timpani", H(0, .5), t + .24, 3, .55, O(.004, .5, 0, .5));
			 m.Play("taiko_drum", 65.41, t + .24, 2.2, .6, O(.004, .4, 0, .35));
			 m.Play("tubular_bells", H(12, 2), t + .24, 3.2, .22, O(.004, .8, .2, .8));
		 } },
		// ---- failed
		{ "Failed 0 - Now (a hiss and a falling buzz)", [&](Mixer& m) {
			 m.Noise(t, 1.4, .35, Mixer::Filt::Lowpass, 300, .8, .5);
			 m.Tone(Mixer::Wave::Saw, R, t, 1.6, .08, .5, R * .4);
		 } },
		{ "Failed A - Fading choir", [&](Mixer& m) {
			 for (const int s : { 0, 3, 7 }) {
				 m.Play("choir_aahs", H(s, 1), t, 1.8, .30, O(.06, 1.6, (s - 3) * .1, .85, 0, true));
			 }
			 m.Play("string_ensemble_1", H(0, .5), t, 2.2, .26, O(.05, 1.6, -.2, .7, 0, true));
			 m.Play("string_ensemble_1", H(1, .5), t, 2.2, .16, O(.05, 1.6, .2, .7, 0, true));
			 m.Play("contrabass", H(0, .5), t, 2.4, .34, O(.05, 1.6, 0, .45, 0, true));
			 m.Play("timpani", H(0, .5), t, 3, .5, O(.004, .5, 0, .5));
		 } },
		{ "Failed B - Low toll", [&](Mixer& m) {
			 m.Play("tubular_bells", H(0, 2), t, 4, .32, O(.004, 1.2, -.15, .85, .15));
			 m.Play("tubular_bells", H(1, 2), t + .02, 4, .16, O(.004, 1.2, .15, .85));
			 m.Play("contrabass", H(0, .5), t, 3, .36, O(.05, 1.6, 0, .5, 0, true));
			 m.Play("taiko_drum", 55.0, t, 2.2, .7, O(.004, .4, 0, .4));
		 } },
		{ "Failed C - Unravelling harp", [&](Mixer& m) {
			 const int g[8] = { 15, 12, 10, 7, 3, 0, -2, -5 };
			 for (int i = 0; i < 8; ++i) {
				 m.Play("orchestral_harp", H(g[i], 1), t + i * .1, 2.6, .30 - i * .02, O(.002, .6, .4 - i * .1, .6 + i * .04, .12));
			 }
			 m.Noise(t, 1.6, .18, Mixer::Filt::Lowpass, 260, .8, .6);
			 m.Play("contrabass", H(0, .5), t + .4, 2.4, .26, O(.3, 1.4, 0, .5, 0, true));
		 } },
		{ "Failed D - Snuffed out", [&](Mixer& m) {
			 m.Play("taiko_drum", 55.0, t, 2.2, .8, O(.004, .4, 0, .4));
			 m.Noise(t, .9, .3, Mixer::Filt::Lowpass, 420, .8, .45);
			 for (const int s : { 0, 3, 6 }) {
				 m.Play("string_ensemble_1", H(s, .5), t, .9, .30, O(.01, .7, (s - 3) * .12, .6));
			 }
			 m.Play("cello", H(0, .5), t, 1.4, .34, O(.01, 1.0, 0, .5));
			 m.Play("contrabass", H(0, .25), t, 2.0, .3, O(.01, 1.4, 0, .45));
		 } },
	};
	for (const auto& tk : takes) {
		Mixer m(48000);
		for (const char* i : all) {
			Load(m, i);
		}
		m.SetVolume(Chan::Notes, .85);
		m.SetVolume(Chan::Song, .70);
		m.SetBus(m.NewBus(), Chan::Notes, 1);
		tk.play(m);
		const int          frames = 48000 * 5;
		std::vector<float> out(static_cast<std::size_t>(frames) * 2);
		for (int at = 0; at < frames; at += 512) {
			m.Render(out.data() + static_cast<std::size_t>(at) * 2, std::min(512, frames - at));
		}
		Wav("build/stingers/" + tk.name + ".wav", out, 48000);
		double s = 0;
		for (const float x : out) {
			s += x * x;
		}
		std::printf("%-44s rms %.4f\n", tk.name.c_str(), std::sqrt(s / out.size()));
	}
}
