// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// The rite's sound, as the preview's Web Audio graph makes it, in plain C++ (no game code): recorded instrument notes
// (the MusyngKite soundfont's) played at their pitch, the preview's few synthesised sounds (a click, a drum, a bell), a
// hall's reverb (the preview's own impulse, convolved), an echo, and the master's compressor and limiter. Two levels:
// the song behind the rite and the notes you play (the settings' Song and Notes volumes).
//
// Everything is scheduled on the mixer's own clock (seconds of sound rendered, as the preview's ac.currentTime), from
// any thread; Render runs on the audio thread and starts each sound on its sample.
namespace hm
{
	enum class Chan : std::uint8_t
	{
		Song,  // the backing: strings, choir, horns, drums
		Notes  // the runes' notes, and the rite's own sounds
	};

	struct Opts  // the preview's play() options
	{
		double a = 0.004, r = 0.25;  // attack, release (s)
		double pan = 0;              // -1 .. 1 (0: the mono note as it is, as the preview's)
		double wet = 0.45, dl = 0;   // reverb and echo sends
		bool   loop = false;         // long notes loop their sustain
	};

	using Handle = std::uint32_t;  // a sound, to stop it early (0: none)

	class Mixer
	{
	public:
		explicit Mixer(double a_rate = 48000);
		~Mixer();
		double Rate() const { return m_rate; }

		// ---- instruments: decoded recordings, one per note (mono 16-bit at their own rate)
		void AddSample(const std::string& a_inst, int a_midi, std::vector<std::int16_t>&& a_pcm, double a_rate);
		bool Has(const std::string& a_inst) const;
		void Drop(const std::string& a_inst);
		bool Range(const std::string& a_inst, int& a_lo, int& a_hi) const;  // the notes it was recorded at (MIDI)  // (its sounds stopped first: none may be playing it)

		// ---- sounds (from any thread)
		double Now() const { return m_now.load(); }  // the clock: seconds rendered
		int    NewBus();                             // a rite's sounds, to fade together
		void   FadeBus(int a_bus, double a_tc);      // fade it out from now (time constant, s)
		void   SetBus(int a_bus, Chan a_chan, double a_level);  // what follows goes to this bus and channel, at this level (the backing's)

		// a recorded note: the instrument's nearest note, repitched; v its loudness (the preview's)
		Handle Play(const std::string& a_inst, double a_hz, double a_t, double a_dur, double a_v, const Opts& a_o = {});
		void   Stop(Handle a_h, double a_at);  // let it go from then (a short fade)
		// the preview's synthesised sounds
		enum class Wave : std::uint8_t { Sine, Saw, Triangle, Square };
		enum class Filt : std::uint8_t { Lowpass, Highpass, Bandpass };
		void Tone(Wave a_w, double a_f, double a_t, double a_dur, double a_vol, double a_wet = .4, double a_f2 = 0, double a_dl = 0);
		void Noise(double a_t, double a_dur, double a_vol, Filt a_ft, double a_fr, double a_q = 1, double a_wet = .2, double a_dl = 0);

		void SetDelay(double a_seconds);            // the echo's time
		void SetVolume(Chan a_chan, double a_v01);  // the settings' volumes, 0..1 (heard as v^2, as the preview)
		void SetPaused(bool a_paused);              // held (silence; the clock stops)
		bool Paused() const { return m_paused.load(); }
		void StopAll();

		// ---- the audio thread: interleaved stereo
		void Render(float* a_out, int a_frames);

		int Voices() const { return m_voiceCount.load(); }

	private:
		struct Impl;
		std::unique_ptr<Impl> m_i;
		double                m_rate;
		std::atomic<double>   m_now{ 0.0 };
		std::atomic<bool>     m_paused{ false };
		std::atomic<int>      m_voiceCount{ 0 };
	};
}
