Hearthtome - learn spell tomes by a rite
========================================

Reading a spell tome no longer teaches its spell at once. It opens the tome's rite in the College of Winterhold's
Hall of the Elements: the tome's song plays, and its runes glide in along four spokes to a glowing ring. Speak each
one as it reaches the ring (W A S D, the arrow keys, a click on the ring's side, or the controller's D-pad or face
buttons). Some runes are held: keep the key down to the end of the ribbon. Every rune you speak plays its note and
writes a little more of the spell's sigil. Runes you miss, and the rite itself, drain your Magicka. Learn enough of
the sigil before the song ends and the spell is yours.

The tome is used up whether you pass or fail (or, with the setting, a failed rite only scorches it: read it again a
day later), and you take no damage. "Set it aside" closes the menu and keeps the tome for later.

- Five schools, each with its own Skyrim-style music theme, and four songs for every tome tier (Novice to Master):
  a spell's name picks which, so each spell plays its own. Any mod's spell tome works the same way, out of the box.
- Easy, Medium, Hard and Expert: how fast the runes come, how forgiving the timing is, how quickly Magicka drains,
  how much of the sigil you need (50 / 60 / 70 / 80%) and the experience it earns (x0.75 / x1 / x1.5 / x2).
- Grades: Learned, Understood, Mastered and Flawless. Better grades earn more of the school's experience (x1 to x3)
  and leave you Inspired: your Magicka regenerates 15 to 50% faster for a day of the game's time.
- Chains of ten, perfect runes, the spell's name and a count-in before the song, the sigil going into your hands.
- The game's own sound fades out while the rite is open (Game sound, in the settings) and comes back after.
- Calibrate (in the tome's menu): one combined sound-and-sight test, run twice, sets your timing offset.
- The hall is lit by the game's hour: sun or moonlight through its windows, its lights in the school's colour.
- Accessibility: a colour for each lane (told apart with colour blindness), Reduce flashing, Timing forgiveness.
- Settings: Mod Configuration (SKSE Menu Framework) > Hearthtome, or Hearthtome.ini: volumes, each school's
  instrument, difficulty, timing, rewards, a failed rite, the look and accessibility.
- Translations: Hearthtome\Translations (Hearthtome_ENGLISH.txt there is the template).

Requirements: SKSE, Address Library for SKSE Plugins. Optional: SKSE Menu Framework (the settings page).
Skyrim SE 1.5.97, AE 1.6.x and 1.7 (Steam and GOG), one DLL. Not VR.

Not alongside Don't Eat Spell Tomes or other mods that change how a spell tome is read: Hearthtome patches the same
place in the game's code. If it can't, spell tomes stay the game's own (Hearthtome.log says so).

Credits
- Instruments: the MusyngKite soundfont (Creative Commons Attribution-ShareAlike 3.0), as packaged by
  gleitz/midi-js-soundfonts. Hearthtome\Instruments is shared under the same licence.
- The spell-tome patch follows Don't Eat Spell Tomes by Exit-9B (MIT licence).
- MP3 decoding: minimp3 by lieff (CC0).
- Barlow Condensed by Jeremy Tribby (SIL Open Font License).
- Nothing of Bethesda's ships with Hearthtome: the hall's meshes and textures are read from the game's own archives.

Hearthtome is free software under the GNU General Public License v3 (LICENSE.txt).
