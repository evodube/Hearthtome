// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

// A failed rite with the settings' "A failed rite: scorches it": the tome is kept, its pages scorched, and it can't be
// read again until a day (of the game's time) has passed. Which tomes are scorched, and when, is kept in the save (the
// SKSE co-save).
namespace Scorch
{
	void   Install();                    // (at the plugin's load: the co-save's callbacks)
	void   Mark(RE::FormID a_book);      // scorched now
	double HoursLeft(RE::FormID a_book);  // the game hours before it can be read again (0: it can)
}
