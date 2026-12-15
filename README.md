# Hearthtome

Learn spell tomes by a rite, in SE, AE, 1.7 and GOG (one DLL). A sibling of Hearthforge and Hearthenchant: the same
renderer, overlay and input, the game's own meshes and textures, and a Dear Diary-style interface.

Reading a spell tome no longer teaches its spell at once. It opens the tome's menu over the paused game, in the College
of Winterhold's Hall of the Elements (its own wall piece twelve times round and its well, lit by the game's hour): the
spell, your skill against the tome's, the difficulty, and **Begin the rite**, **Calibrate** or **Set it aside**.

The rite is a rhythm game played to the tome's song: runes glide in along four spokes (W A S D, the arrows, the
controller's D-pad or face buttons) and each one spoken as it reaches the ring plays its note and writes more of the
spell's sigil. Held runes are held to the end of their ribbon. Missed runes, and the rite itself, drain the rite's
Magicka; learn enough of the sigil (50, 60, 70 or 80% by difficulty) before the song ends to keep the spell. The tome
is used up either way, and the rite does no damage. Each school has its own Skyrim-style orchestration (strings, choir,
horns, taiko, timpani, and a lead: fiddle, guitar, English horn, flute or harp), and each tome its own song.

Everything matches the browser preview: its rules, its charts (every rune of all 100, checked in CI), its songs, and its
sound (the same recorded instruments, reverb, echo and master compressor, rendered offline and compared).

## How it's built

- `src/sim/Rite.*`: the rite's rules, ported from the preview (schools, tomes, difficulties, the charts, judging,
  Magicka, the grade). `src/sim/Songs.inc` holds the 25 songs (`tools/make_songs.py` from `assets/songs/songs.json`, the
  preview's own). `tests/rite_test.cpp` plays it by script; `tests/check_charts.py` checks every chart against the
  preview's (`tests/charts_ref.json`).
- `src/music/Mixer.*`: the preview's Web Audio graph in C++: recorded notes repitched (with their sustain looped),
  the preview's synthesised sounds, its convolution reverb, echo, compressor and limiter, and two volumes (the song, the
  notes). `src/music/Band.*`: each school's orchestration. `tests/music_test.cpp` renders each theme to a WAV.
- `src/plugin/Tome.cpp`: the spell-tome patch (as Don't Eat Spell Tomes makes it, MIT); `Rite.cpp` the game's side,
  `RiteUi.inl` its interface, `Hall.inl` the hall; `Audio.cpp` streams the mixer through XAudio2 and reads the
  instruments (`assets/instruments`, MP3s decoded with minimp3).
- `src/plugin/Scene.*`, `Render3D.*`, `Overlay.*`: the shared renderer and overlay (Hearthforge's).

Builds on GitHub Actions (Windows, CommonLibSSE-NG, vcpkg); `Actions > build > Run workflow` publishes the package to
the `dist` branch.

GPL-3.0 (LICENSE.txt). Instruments: MusyngKite (CC BY-SA 3.0). Fonts: Barlow Condensed (SIL OFL).
