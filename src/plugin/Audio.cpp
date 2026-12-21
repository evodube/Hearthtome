// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Audio.h"
#include "Config.h"
#include "Overlay.h"
#include "../music/Band.h"

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_STDIO
#include "minimp3/minimp3_ex.h"

// CommonLib targets Windows 7; XAudio2 2.8+ needs 8 or later in its header. We load the DLL ourselves (see Start).
#pragma push_macro("_WIN32_WINNT")
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#include <xaudio2.h>
#pragma pop_macro("_WIN32_WINNT")

namespace Audio
{
	namespace
	{
		constexpr UINT32 kRate = 48000;
		constexpr int    kBlock = 512;  // 10.7 ms
		constexpr int    kBuffers = 4;  // 43 ms queued

		IXAudio2*                  g_xa = nullptr;
		IXAudio2MasteringVoice*    g_master = nullptr;
		IXAudio2SourceVoice*       g_voice = nullptr;
		std::unique_ptr<hm::Mixer> g_mix;
		bool                       g_tried = false, g_ok = false;
		std::mutex                 g_initMtx;
		std::array<std::array<float, kBlock * 2>, kBuffers> g_bufs{};
		int                        g_nextBuf = 0;
		std::atomic<bool>          g_paused{ false };

		// the heard clock, smoothed between XAudio2's updates of what it's played
		std::mutex                            g_clockMtx;
		std::uint64_t                         g_lastPlayed = 0;
		std::chrono::steady_clock::time_point g_lastAt{};
		double                                g_lastHeard = 0.0;

		// the instruments being read in
		std::mutex            g_loadMtx;
		std::set<std::string> g_loaded, g_loading;

		void FillAndSubmit();

		class Callback final : public IXAudio2VoiceCallback
		{
		public:
			void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override {}
			void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
			void STDMETHODCALLTYPE OnStreamEnd() override {}
			void STDMETHODCALLTYPE OnBufferStart(void*) override {}
			void STDMETHODCALLTYPE OnBufferEnd(void*) override { FillAndSubmit(); }
			void STDMETHODCALLTYPE OnLoopEnd(void*) override {}
			void STDMETHODCALLTYPE OnVoiceError(void*, HRESULT a_err) override { spdlog::error("Audio: voice error {:08X}", static_cast<std::uint32_t>(a_err)); }
		};
		Callback g_callback;

		void FillAndSubmit()
		{
			auto& buf = g_bufs[g_nextBuf];
			g_nextBuf = (g_nextBuf + 1) % kBuffers;
			g_mix->Render(buf.data(), kBlock);
			XAUDIO2_BUFFER xb{};
			xb.AudioBytes = kBlock * 2 * sizeof(float);
			xb.pAudioData = reinterpret_cast<const BYTE*>(buf.data());
			g_voice->SubmitSourceBuffer(&xb);
		}

		void LoadOne(const std::string& a_inst)
		{
			const std::filesystem::path dir = std::filesystem::path("Data/SKSE/Plugins/Hearthtome/Instruments") / a_inst;
			int                         n = 0;
			std::error_code             ec;
			for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
				if (e.path().extension() != ".mp3") {
					continue;
				}
				int midi = 0;
				try {
					midi = std::stoi(e.path().stem().string());
				} catch (...) {
					continue;
				}
				std::ifstream f(e.path(), std::ios::binary);
				std::vector<std::uint8_t> raw((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
				if (raw.empty()) {
					continue;
				}
				mp3dec_t           dec;
				mp3dec_file_info_t info{};
				if (mp3dec_load_buf(&dec, raw.data(), raw.size(), &info, nullptr, nullptr) || !info.samples || !info.buffer) {
					spdlog::warn("Audio: couldn't read {}", Overlay::ToUtf8(e.path().wstring()));
					continue;
				}
				std::vector<std::int16_t> pcm(info.samples / std::max(1, info.channels));
				for (std::size_t i = 0; i < pcm.size(); ++i) {
					pcm[i] = info.buffer[i * std::max(1, info.channels)];
				}
				std::free(info.buffer);
				g_mix->AddSample(a_inst, midi, std::move(pcm), info.hz);
				++n;
			}
			spdlog::info("Audio: {} read in ({} notes){}", a_inst, n, n ? "" : " - not found: Data\\SKSE\\Plugins\\Hearthtome\\Instruments is missing it");
		}
	}

	bool Start()
	{
		std::lock_guard lk(g_initMtx);
		if (g_tried) {
			return g_ok;
		}
		g_tried = true;
		if (FAILED(::CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
			// already initialised differently on this thread: XAudio2 copes
		}
		using create_t = HRESULT(__stdcall*)(IXAudio2**, UINT32, UINT32);
		create_t create = nullptr;
		for (const char* dll : { "xaudio2_9.dll", "xaudio2_8.dll" }) {
			if (HMODULE h = ::LoadLibraryA(dll)) {
				create = reinterpret_cast<create_t>(::GetProcAddress(h, "XAudio2Create"));
				if (create) {
					spdlog::info("Audio: using {}", dll);
					break;
				}
			}
		}
		if (!create || FAILED(create(&g_xa, 0, 0x00000001)) || !g_xa) {
			spdlog::error("Audio: XAudio2 couldn't start - the rite will be silent");
			return false;
		}
		if (FAILED(g_xa->CreateMasteringVoice(&g_master)) || !g_master) {
			spdlog::error("Audio: no audio device - the rite will be silent");
			return false;
		}
		WAVEFORMATEX wf{};
		wf.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
		wf.nChannels = 2;
		wf.nSamplesPerSec = kRate;
		wf.wBitsPerSample = 32;
		wf.nBlockAlign = 8;
		wf.nAvgBytesPerSec = kRate * 8;
		g_mix = std::make_unique<hm::Mixer>(kRate);
		ApplyVolumes();
		if (FAILED(g_xa->CreateSourceVoice(&g_voice, &wf, 0, 2.0f, &g_callback)) || !g_voice) {
			spdlog::error("Audio: couldn't make a voice - the rite will be silent");
			return false;
		}
		for (int i = 0; i < kBuffers; ++i) {
			FillAndSubmit();
		}
		g_voice->Start();
		g_ok = true;
		spdlog::info("Audio: streaming at {} Hz, {} x {} samples buffered", kRate, kBuffers, kBlock);
		return true;
	}

	hm::Mixer* Mix() { return g_ok ? g_mix.get() : nullptr; }

	void Want(const std::vector<std::string>& a_insts)
	{
		if (!Start()) {
			return;
		}
		std::vector<std::string> todo;
		{
			std::lock_guard lk(g_loadMtx);
			for (const auto& i : a_insts) {
				if (!g_loaded.count(i) && !g_loading.count(i)) {
					g_loading.insert(i);
					todo.push_back(i);
				}
			}
		}
		if (todo.empty()) {
			return;
		}
		std::thread([todo] {
			for (const auto& i : todo) {
				try {
					LoadOne(i);
				} catch (const std::exception& e) {
					spdlog::error("Audio: reading {} failed: {}", i, e.what());
				}
				std::lock_guard lk(g_loadMtx);
				g_loading.erase(i);
				g_loaded.insert(i);
			}
		}).detach();
	}

	bool Ready(const std::vector<std::string>& a_insts)
	{
		if (!g_ok) {
			return true;  // (no sound at all: nothing to wait for)
		}
		std::lock_guard lk(g_loadMtx);
		for (const auto& i : a_insts) {
			if (!g_loaded.count(i)) {
				return false;
			}
		}
		return true;
	}

	double Heard()
	{
		if (!g_voice) {
			return 0.0;
		}
		XAUDIO2_VOICE_STATE st{};
		g_voice->GetState(&st, 0);
		std::lock_guard lk(g_clockMtx);
		const auto now = std::chrono::steady_clock::now();
		if (st.SamplesPlayed != g_lastPlayed) {
			g_lastPlayed = st.SamplesPlayed;
			g_lastAt = now;
		}
		double t = static_cast<double>(g_lastPlayed) / kRate;
		if (!g_paused) {  // (between XAudio2's updates: on by the wall clock, no further than one update)
			t += std::min(0.012, std::chrono::duration<double>(now - g_lastAt).count());
		}
		g_lastHeard = std::max(g_lastHeard, t);
		return g_lastHeard;
	}

	void SetPaused(bool a_paused)
	{
		if (!g_voice || g_paused == a_paused) {
			return;
		}
		g_paused = a_paused;
		if (a_paused) {
			g_voice->Stop();
		} else {
			g_voice->Start();
		}
	}

	void ApplyVolumes()
	{
		if (!g_mix) {
			return;
		}
		g_mix->SetVolume(hm::Chan::Song, Config::Get().songVolume / 100.0);
		g_mix->SetVolume(hm::Chan::Notes, Config::Get().notesVolume / 100.0);
		hm::Band::SetChoir(Config::Get().choirVolume / 100.0);
		for (int k = 0; k < 5; ++k) {
			hm::Band::SetLead(k, Config::Get().lead[k]);
		}
	}
}
