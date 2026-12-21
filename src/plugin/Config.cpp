// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#include "Config.h"
#include "UiLook.h"
#include "Ini.h"
#include "../music/Band.h"

namespace Config
{
	namespace
	{
		Values    g_values;
		Ini::File g_ini{ "Hearthtome.ini" };  // (read and written as a file: see Ini.h)

		std::string Trim(std::string s)
		{
			if (const auto c = s.find_first_of(";#"); c != std::string::npos) {
				s.resize(c);
			}
			while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) {
				s.pop_back();
			}
			while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
				s.erase(s.begin());
			}
			return s;
		}
		std::string Str(const char* a_section, const char* a_key, const char* a_def) { return Trim(g_ini.Get(a_section, a_key, a_def)); }
		float       Float(const char* a_section, const char* a_key, float a_def)
		{
			const auto s = Str(a_section, a_key, "");
			if (s.empty()) {
				return a_def;
			}
			try {
				return std::stof(s);
			} catch (...) {
				return a_def;
			}
		}
		bool Bool(const char* a_section, const char* a_key, bool a_def)
		{
			const auto s = Str(a_section, a_key, "");
			if (s.empty()) {
				return a_def;
			}
			return s == "1" || _stricmp(s.c_str(), "true") == 0 || _stricmp(s.c_str(), "on") == 0;
		}
		constexpr const char* kDiffs[4] = { "Easy", "Medium", "Hard", "Expert" };
		constexpr const char* kSchoolKey[5] = { "Destruction", "Alteration", "Conjuration", "Illusion", "Restoration" };
	}

	const Values& Get() { return g_values; }
	Values&       Edit() { return g_values; }

	void Save()
	{
		const auto& v = g_values;
		std::vector<std::tuple<std::string, std::string, std::string>> puts;
		auto put = [&puts](const char* a_section, const char* a_key, const std::string& a_value) { puts.emplace_back(a_section, a_key, a_value); };
		auto f = [](float a_v) { return fmt::format("{:.2f}", a_v); };
		auto b = [](bool a_v) { return std::string(a_v ? "1" : "0"); };
		put("General", "Enabled", b(v.enabled));
		put("Rite", "Difficulty", kDiffs[std::clamp(v.difficulty, 0, 3)]);
		put("Rite", "TimingOffsetMs", fmt::format("{:.0f}", v.offsetMs));
		put("Rite", "TimingWindow", fmt::format("{:.0f}", v.timingWindow));
		put("Rite", "OnFailure", v.keepOnFail ? "Keep" : "Lose");
		put("Sound", "Song", fmt::format("{:.0f}", v.songVolume));
		put("Sound", "Notes", fmt::format("{:.0f}", v.notesVolume));
		put("Sound", "Choir", fmt::format("{:.0f}", v.choirVolume));
		put("Sound", "Game", fmt::format("{:.0f}", v.gameVolume));
		for (int k = 0; k < 5; ++k) {
			put("Instruments", kSchoolKey[k], hm::LeadKey(v.lead[k]));
		}
		put("Rewards", "Experience", f(v.xp));
		put("Rewards", "Inspired", b(v.inspire));
		put("Rewards", "InspiredHours", fmt::format("{:.0f}", v.inspireHours));
		put("Play", "MouseSpeed", f(v.mouseSpeed));
		put("Play", "UiScale", f(v.uiScale));
		put("Play", "Rumble", b(v.rumble));
		put("Play", "ControllerButtons", v.padStyle == 1 ? "PlayStation" : "Xbox");
		put("Look", "Interface", UiLook::kIni[std::clamp(v.uiStyle, 0, 3)]);
		put("Look", "Light", v.light == 1 ? "Day" : v.light == 2 ? "Night" : "Game");
		put("Look", "Glow", f(v.glow));
		put("Look", "Intro", b(v.intro));
		put("Look", "LaneColors", v.laneColors == 1 ? "Lanes" : "School");
		put("Look", "ReduceFlashing", b(v.reduceFlash));
		put("Debug", "LogInput", b(v.logInput));
		const bool ok = g_ini.Change([&puts](Ini::File::Edit& a_e) {
			for (const auto& [sec, key, val] : puts) {
				a_e.Set(sec, key, val);
			}
		});
		if (ok) {
			spdlog::info("Settings saved to {}", Ini::File::Text(g_ini.Path()));
		} else {
			spdlog::error("Settings NOT saved: {}", g_ini.LastError());
		}
	}

	void Load()
	{
		g_ini.Load();
		auto& v = g_values;
		v = Values{};
		v.enabled = Bool("General", "Enabled", v.enabled);
		{
			const auto d = Str("Rite", "Difficulty", "Medium");
			for (int k = 0; k < 4; ++k) {
				if (_stricmp(d.c_str(), kDiffs[k]) == 0 || d == std::to_string(k)) {
					v.difficulty = k;
				}
			}
		}
		v.offsetMs = std::clamp(Float("Rite", "TimingOffsetMs", v.offsetMs), -250.0f, 250.0f);
		v.songVolume = std::clamp(Float("Sound", "Song", v.songVolume), 0.0f, 100.0f);
		v.notesVolume = std::clamp(Float("Sound", "Notes", v.notesVolume), 0.0f, 100.0f);
		v.choirVolume = std::clamp(Float("Sound", "Choir", v.choirVolume), 0.0f, 100.0f);
		v.gameVolume = std::clamp(Float("Sound", "Game", v.gameVolume), 0.0f, 100.0f);
		v.timingWindow = std::clamp(Float("Rite", "TimingWindow", v.timingWindow), 100.0f, 150.0f);
		v.keepOnFail = _stricmp(Str("Rite", "OnFailure", "Lose").c_str(), "Keep") == 0;
		for (int k = 0; k < 5; ++k) {
			const auto w = Str("Instruments", kSchoolKey[k], "Default");
			for (int l = 0; l < hm::kLeads; ++l) {
				if (_stricmp(w.c_str(), hm::LeadKey(l)) == 0) {
					v.lead[k] = l;
				}
			}
		}
		v.xp = std::clamp(Float("Rewards", "Experience", v.xp), 0.0f, 5.0f);
		v.inspire = Bool("Rewards", "Inspired", v.inspire);
		v.inspireHours = std::clamp(Float("Rewards", "InspiredHours", v.inspireHours), 1.0f, 72.0f);
		v.mouseSpeed = std::clamp(Float("Play", "MouseSpeed", v.mouseSpeed), 0.1f, 5.0f);
		v.uiScale = std::clamp(Float("Play", "UiScale", v.uiScale), 0.5f, 2.0f);
		v.rumble = Bool("Play", "Rumble", v.rumble);
		{
			const auto pad = Str("Play", "ControllerButtons", "Xbox");
			v.padStyle = _stricmp(pad.c_str(), "PlayStation") == 0 || _stricmp(pad.c_str(), "PS") == 0 ? 1 : 0;
		}
		{
			const int s = UiLook::FromIni(Str("Look", "Interface", "DearDiary"));
			v.uiStyle = s < 0 ? 1 : s;
		}
		{
			const auto l = Str("Look", "Light", "Game");
			v.light = _stricmp(l.c_str(), "Day") == 0 ? 1 : _stricmp(l.c_str(), "Night") == 0 ? 2 : 0;
		}
		v.glow = std::clamp(Float("Look", "Glow", v.glow), 0.0f, 2.0f);
		v.intro = Bool("Look", "Intro", v.intro);
		v.laneColors = _stricmp(Str("Look", "LaneColors", "School").c_str(), "Lanes") == 0 ? 1 : 0;
		v.reduceFlash = Bool("Look", "ReduceFlashing", v.reduceFlash);
		v.logInput = Bool("Debug", "LogInput", v.logInput);
		spdlog::info("Settings: {}, difficulty {}, timing offset {:+.0f} ms, song {:.0f}%, notes {:.0f}%, experience x{:.2f}", v.enabled ? "on" : "off (the game's own tomes)",
			kDiffs[v.difficulty], v.offsetMs, v.songVolume, v.notesVolume, v.xp);
	}
}
