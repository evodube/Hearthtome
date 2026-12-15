// Hearthtome - learn spell tomes by a rite.
// Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#pragma once

#include "../music/Mixer.h"

// The rite's sound: the mixer (src/music) streamed through our own XAudio2 voice (low latency, and it plays while the
// game is paused, as the preview plays it). The instruments are read from Data\SKSE\Plugins\Hearthtome\Instruments
// (an MP3 a note) in the background, the first time a school's band is wanted.
namespace Audio
{
	bool       Start();
	hm::Mixer* Mix();  // null if there's no audio

	// the school's band read in (in the background); true once every one of them is in (or can't be)
	void Want(const std::vector<std::string>& a_insts);
	bool Ready(const std::vector<std::string>& a_insts);

	// seconds on the mixer's clock of what's being heard now (behind Mix()->Now() by what's queued)
	double Heard();
	// the stream held (the rite paused, the game in the background) and let go on: what's queued waits
	void SetPaused(bool a_paused);
	void ApplyVolumes();  // the settings' Song and Notes volumes
}
