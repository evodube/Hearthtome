// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

#include <string>

// Data\SKSE\Plugins\Hearthtome.ini (and the settings page in SKSE Menu Framework)
namespace Config
{
	struct Values
	{
		bool enabled = true;  // off: spell tomes teach as the game's own do
		int  difficulty = 1;  // the rite's difficulty the tome's menu starts on: 0 Easy, 1 Medium, 2 Hard, 3 Expert
		float offsetMs = 0.0f;  // the timing calibration: + if your presses count as late (the menu's Calibrate sets it)

		// sound (the settings' Sound section): the song behind the rite, the notes you play; 0..100
		float songVolume = 70.0f;
		float notesVolume = 85.0f;
		float choirVolume = 100.0f;
		float gameVolume = 0.0f;  // the game's own sound (music, wind, voices) while the rite is open: 0 silent .. 100 as it was
		int   lead[5]{};  // the instrument each school plays your notes with: 0 its own, then Fiddle, Lute, English horn, Flute, Harp, Cello, Horn  // the song's choir and voices (the "aah"s), within the song: 0 mutes them

		// what it earns
		float xp = 1.0f;  // the school's skill experience for learning a tome by the rite, times this (0 none)
		bool  inspire = true;        // a learned rite leaves you Inspired: faster Magicka regeneration, more the better the grade
		float inspireHours = 24.0f;  // how long, in the game's hours (its clock: waiting and sleeping count)

		// the rite
		bool  keepOnFail = false;  // a failed rite scorches the tome instead of destroying it: read it again after a day
		float timingWindow = 100.0f;  // the timing's forgiveness: 100% as the difficulty sets it .. 150% (wider windows)

		// play
		float mouseSpeed = 1.0f;
		float uiScale = 0.8f;
		int   padStyle = 0;  // the controller's button names: 0 Xbox, 1 PlayStation
		int   uiStyle = 1;   // the interface's look: 0 Forged, 1 Dear Diary (its own), 2 Skyrim (the game's own), 3 SkyUI
		bool  rumble = true;
		int   light = 0;     // the hall lit by the game's hour (0), always day (1), always night (2)

		// the look
		float glow = 1.0f;  // bloom
		bool  intro = true;        // the spell's name and the count-in before the song, the fade back to the world after
		int   laneColors = 0;      // the runes in the school's colour (0), or each lane its own (1: colour-blind safe)
		bool  reduceFlash = false;  // no beat pulse, shake or bursts of light

		bool logInput = false;
		float tiltDeg = 40.0f;  // (the shared scene's; the rite sets its own camera)
		float stickSpeed = 1.0f;
		float zoom = 1.0f;      // (the shared scene's)
	};

	const Values& Get();
	Values&       Edit();
	void          Load();
	void          Save();
}
