// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
//
// The settings page in SKSE Menu Framework (if it's installed): every INI setting, changed live, saved to the INI.
// Sound first, as the preview's SKSE menu shows it: the song behind the rite and the notes you play, each its own volume.
#include "Menu.h"
#include "Audio.h"
#include "Config.h"
#include "Lang.h"
#include "../music/Band.h"

#define _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
#include "SKSEMenuFramework.h"

namespace Menu
{
	namespace
	{
		namespace UI = ImGuiMCP;

		bool g_dirty = false;

		void Hint(const char* a_english)
		{
			UI::TextDisabled("%s", Tr(a_english).c_str());
			UI::Spacing();
		}
		void Changed(bool a_changed) { g_dirty |= a_changed; }
		// a label in the player's language, the English kept as its id (so a translation doesn't move its setting)
		std::string L(const char* a_english) { return Tr(a_english) + "##" + a_english; }

		void Choice(const char* a_label, int& a_value, std::initializer_list<const char*> a_names)
		{
			const auto* names = a_names.begin();
			const int   n = static_cast<int>(a_names.size()), cur = std::clamp(a_value, 0, n - 1);
			if (UI::BeginCombo(L(a_label).c_str(), Tr(names[cur]).c_str())) {
				for (int k = 0; k < n; ++k) {
					if (UI::Selectable(L(names[k]).c_str(), cur == k)) {
						a_value = k;
						g_dirty = true;
					}
				}
				UI::EndCombo();
			}
		}

		void __stdcall Settings()
		{
			auto& v = Config::Edit();
			UI::SeparatorText(L("Sound").c_str());
			if (UI::SliderFloat(L("Song volume").c_str(), &v.songVolume, 0.0f, 100.0f, "%.0f%%")) {
				g_dirty = true;
				Audio::ApplyVolumes();
			}
			Hint("The music behind the rite.");
			if (UI::SliderFloat(L("Choir volume").c_str(), &v.choirVolume, 0.0f, 100.0f, "%.0f%%")) {
				g_dirty = true;
				Audio::ApplyVolumes();
			}
			Hint("The choir and the voices singing in the song (their \"aah\"s), within the song's volume. 0 leaves them out.");
			if (UI::SliderFloat(L("Notes volume").c_str(), &v.notesVolume, 0.0f, 100.0f, "%.0f%%")) {
				g_dirty = true;
				Audio::ApplyVolumes();
			}
			Hint("The notes you play as you speak each rune.");
			Changed(UI::SliderFloat(L("Game sound").c_str(), &v.gameVolume, 0.0f, 100.0f, "%.0f%%"));
			Hint("The game's own sound (music, wind, voices) while the rite is open. 0: silent, only the rite.");

			UI::SeparatorText(L("Instruments").c_str());
			{
				static const char* schools[5] = { N_("Destruction"), N_("Alteration"), N_("Conjuration"), N_("Illusion"), N_("Restoration") };
				for (int k = 0; k < 5; ++k) {
					const int cur = std::clamp(v.lead[k], 0, hm::kLeads - 1);
					if (UI::BeginCombo(L(schools[k]).c_str(), Tr(hm::LeadName(cur)).c_str())) {
						for (int l = 0; l < hm::kLeads; ++l) {
							UI::PushID(l);
							if (UI::Selectable(Tr(hm::LeadName(l)).c_str(), cur == l)) {
								v.lead[k] = l;
								g_dirty = true;
								Audio::ApplyVolumes();
							}
							UI::PopID();
						}
						UI::EndCombo();
					}
				}
				Hint("The instrument each school plays your notes with. Swap one you find grating.");
			}

			UI::SeparatorText(L("Rite").c_str());
			Changed(UI::Checkbox(L("Learn spell tomes by the rite").c_str(), &v.enabled));
			Hint("Off: spell tomes teach at once, as the game's own do.");
			Choice(N_("Default difficulty"), v.difficulty, { N_("Easy"), N_("Medium"), N_("Hard"), N_("Expert") });
			Hint("The difficulty a tome's menu starts on (you can change it there).");
			Changed(UI::SliderFloat(L("Timing offset").c_str(), &v.offsetMs, -250.0f, 250.0f, "%+.0f ms"));
			Hint("The same offset as Calibrate in the tome's menu. Raise it if your presses count as late, lower it if they count as early.");
			Changed(UI::SliderFloat(L("Timing forgiveness").c_str(), &v.timingWindow, 100.0f, 150.0f, "%.0f%%"));
			Hint("How wide the timing windows are: 100% as the difficulty sets them, up to half as wide again.");
			{
				int keep = v.keepOnFail ? 1 : 0;
				Choice(N_("A failed rite"), keep, { N_("Destroys the tome"), N_("Scorches it (a day's wait)") });
				v.keepOnFail = keep == 1;
			}
			Hint("Scorched: the tome is kept, and you can read it again a day later.");
			Changed(UI::SliderFloat(L("Skill experience").c_str(), &v.xp, 0.0f, 5.0f, "x%.2f"));
			Hint("The school's experience for learning a tome by the rite (by the tome, the grade and the difficulty), times this. 0: none.");
			Changed(UI::Checkbox(L("Inspired").c_str(), &v.inspire));
			Hint("A learned rite leaves you Inspired: your Magicka regenerates faster, more the better the grade.");
			Changed(UI::SliderFloat(L("Inspired for").c_str(), &v.inspireHours, 1.0f, 72.0f, "%.0f h"));
			Hint("In the game's hours (24: a day).");

			UI::SeparatorText(L("Controls and look").c_str());
			Changed(UI::SliderFloat(L("Mouse speed").c_str(), &v.mouseSpeed, 0.2f, 3.0f, "%.2f"));
			Changed(UI::SliderFloat(L("Stick speed").c_str(), &v.stickSpeed, 0.2f, 3.0f, "%.2f"));
			Hint("How fast the controller's left stick moves the pointer on the pages.");
			Changed(UI::Checkbox(L("Controller rumble").c_str(), &v.rumble));
			{
				const char* styles[] = { "Xbox", "PlayStation" };
				if (UI::BeginCombo(L("Controller buttons").c_str(), styles[v.padStyle == 1 ? 1 : 0])) {
					for (int k = 0; k < 2; ++k) {
						if (UI::Selectable(styles[k], v.padStyle == k)) {
							v.padStyle = k;
							g_dirty = true;
						}
					}
					UI::EndCombo();
				}
			}
			Choice(N_("The hall's light"), v.light, { N_("The game's hour"), N_("Always day"), N_("Always night") });
			Changed(UI::SliderFloat(L("Glow").c_str(), &v.glow, 0.0f, 2.0f, "%.2f"));
			Hint("How much the windows' light blooms.");
			Changed(UI::Checkbox(L("Intro and outro").c_str(), &v.intro));
			Hint("The spell's name and the count-in before the song, and the fade back to the world after.");

			UI::SeparatorText(L("Accessibility").c_str());
			Choice(N_("Rune colours"), v.laneColors, { N_("The school's colour"), N_("A colour for each lane") });
			Hint("A colour for each lane: four colours told apart with colour blindness.");
			Changed(UI::Checkbox(L("Reduce flashing").c_str(), &v.reduceFlash));
			Hint("No beat pulse, shaking or bursts of light.");

			{

				const std::string styles[] = { L("Forged"), L("Dear Diary"), L("Skyrim"), L("SkyUI") };

				if (UI::BeginCombo(L("Interface style").c_str(), styles[std::clamp(v.uiStyle, 0, 3)].c_str())) {

					for (int k = 0; k < 4; ++k) {

						if (UI::Selectable(styles[k].c_str(), v.uiStyle == k)) {

							v.uiStyle = k;

							g_dirty = true;

						}

					}

					UI::EndCombo();

				}

				Hint("How the mod's pages, HUD and keys look. Forged: the Hearth mods' smoke-black bands and bone text. Dear Diary (its own): black pages in thin bronze frames, warm peach text. Skyrim: the game's own bands and white type. SkyUI: flat black panels in thin grey lines, white type, the chosen one a light bar.");

			}

			UI::SeparatorText(L("Language").c_str());
			{
				const auto file = Lang::File();
				UI::TextDisabled("%s", (file.empty() ? TrF("{}: no translation file, the rite speaks English", Lang::Language())
				                                     : TrF("{}: {} lines from {}", Lang::Language(), Lang::Count(), file)).c_str());
				if (UI::Button(L("Reload the translation").c_str())) {
					Lang::Load();
				}
				Hint("Translations go in Data\\SKSE\\Plugins\\Hearthtome\\Translations (Hearthtome_ENGLISH.txt there is the template). Hearthtome.log lists the lines not translated yet.");
			}
			UI::Separator();
			Changed(UI::Checkbox(L("Debug: log the keys and buttons").c_str(), &v.logInput));
			UI::Spacing();
			UI::Separator();
			if (UI::Button(L("Save to Hearthtome.ini").c_str())) {
				Config::Save();
				g_dirty = false;
			}
			UI::SameLine();
			if (UI::Button(L("Undo changes").c_str())) {
				Config::Load();
				Audio::ApplyVolumes();
				g_dirty = false;
			}
			if (g_dirty) {
				UI::SameLine();
				UI::TextDisabled("%s", Tr("(not saved yet: changes last until you quit)").c_str());
			}
		}
	}

	void Register()
	{
		if (!SKSEMenuFramework::IsInstalled()) {
			spdlog::info("SKSE Menu Framework not installed: settings are in Hearthtome.ini");
			return;
		}
		SKSEMenuFramework::SetSection("Hearthtome");
		SKSEMenuFramework::AddSectionItem("Settings", Settings);
		spdlog::info("Settings page added to SKSE Menu Framework");
	}
}
