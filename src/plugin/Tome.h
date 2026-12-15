// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// Reading a spell tome: the game's own teaching (the spell learned at once, the tome eaten) is taken out, and the
// tome's rite is offered instead. The patch is the one Don't Eat Spell Tomes makes (Exit-9B, MIT): the few
// instructions in the game's book reading that teach the spell and take the book are replaced by a call to us.
namespace Tome
{
	bool Install();  // at load; false (and logged) if the game's code isn't as expected: tomes stay the game's own
	bool Installed();

	// the tome the player just read, waiting for the rite (main thread)
	struct Read
	{
		RE::TESObjectBOOK* book = nullptr;
		RE::SpellItem*     spell = nullptr;
		RE::ObjectRefHandle container;  // read from a container (a chest's menu open), not the player's pack
		RE::ObjectRefHandle world;      // read lying in the world (the crosshair on it)
	};

	// the tome used up by the rite (whether it's passed or not): one taken from where it was read
	void UseUp(const Read& a_read);
	// the inventory's (or a chest's) list redrawn, so a tome used up is gone from it at once
	void RefreshMenus();
	// the game's own teaching, as if Hearthtome weren't here (turned off in the settings)
	void TeachAsGame(const Read& a_read);
}
