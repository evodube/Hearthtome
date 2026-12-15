// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

#include "Tome.h"

// The rite, as the preview plays it: reading a spell tome opens its menu (the spell, your skill against the tome's,
// the difficulty, Begin the rite / Calibrate / Set it aside) over the paused game, in the College of Winterhold's Hall
// of the Elements (the game's own meshes, lit by the game's hour). Begin, and the tome's song plays: speak each rune
// (W A S D, the arrows, the controller's D-pad or face buttons) as it reaches the ring. Learn enough of the sigil
// before the song ends and the spell is yours; the tome is used up either way.
namespace Rite
{
	void Offer(const Tome::Read& a_read);  // a spell tome read (main thread)

	void OnDataLoaded();
	void OnGameLoaded();
	void Tick(float a_dt);  // every frame while it's open, from its menu (main thread)
	void Abort();           // something failed: close it (the tome is kept, if the rite hadn't begun)
	void SetupUi(float a_screenH);
	void DrawUi();          // ImGui, inside Present
}
