// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// Inspired: a learned rite leaves your Magicka regenerating faster for a while, more the better the grade. The game's
// own Fortify Magicka Regen (from Skyrim.esm: a potion's or a spell's) is cast on you at the grade's strength and given
// the settings' length, so it shows in Active Effects and is kept in the save like any potion's (the mod has no plugin).
namespace Inspire
{
	void Find();                                      // (when the game's data has loaded)
	bool Available();                                 // the effect was found
	void Give(int a_percent, float a_gameHours);      // (after the rite's closed)
}
