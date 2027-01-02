/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef LASTHALF_SOUND_H
#define LASTHALF_SOUND_H

#include "common/scummsys.h"
#include "common/str.h"
#include "audio/mixer.h"

namespace Lasthalf {

// Sound System
// All sound is optional in lasthalf, if files are not found or ScummVM was built
// without sound or vorbis support, playback will silently fail (literally).
// Sound in lasthalf1 is provided through an optional file (lh1sounds.ogg)
// which contains recordings of the original PC speaker and Covox Speech Thing
// lines.
class Sound {
public:
	// Voice lines, originally available through the Covox Speech Thing.
	// Recorded from the original game and provided via an optional data
	// file, lh1sounds.ogg. The file contains the samples concatenated one
	// after another; the part boundaries live in sound.cpp.
	enum VoiceLine {
		kVoiceWelcome = 0,  // Title screen (Laugh, Welcome, title melody)
		kVoiceGoodEvening,  // Room 1 (opening the front door)
		kVoiceOnlyFools,    // Room 32 (opening the secret bookcase door)
		kVoiceNoEscape,     // Room 28 (attic) death sound, instead of the melody
		kVoiceScream,       // Scream played after 40 turns
		kVoiceDeath         // Death melody with the play-again question
	};

	//AI The two PC-speaker melodies of the games. Only these two exist,
	//AI so the QB PLAY notation parser was replaced by fixed event tables
	//AI (sound.cpp) dumped from the parser's output - the rendered PCM is
	//AI byte-identical to the parsed version. The notations are
	//AI byte-verified against both game EXEs and are identical in game 1
	//AI and game 2.
	enum Tune {
		kTuneTitle = 0,	//AI "MB O0 AA FF L1 A L2 F AG L2 F L2 AF L1 A" (G1 DS:0x1eaa / G2 DS:0x1dd8)
		kTuneDeath,		//AI "L4 O0 G P16 G P16 L8 G P32 L2 G L2 A+ P64 A P64 L4 G P32 G P32 L2 G- L1 G" (G1 DS:0x3602 / G2 DS:0x401e).
						//AI The original plays it on death only when the setup-menu music flag
						//AI (G2 DS:0x192a) is 1; the engine has no setup menu, so it plays
						//AI unconditionally, like the title tune.
	};

	~Sound();

	// Looks for lh1sounds.ogg in the game directory and keeps the
	// whole file in memory. Called once at engine start; absent file
	// means silent by design.
	void init();

	// Plays one voice line from the in-memory copy of lh1sounds.ogg.
	//AI When the file is absent (or the build has no vorbis), the
	//AI PC-speaker melodies fall back to the synthesized tunes
	//AI (playTune): kVoiceWelcome -> title melody, kVoiceDeath and
	//AI kVoiceNoEscape (room 28) -> death tune (notations byte-verified
	//AI against both game EXEs, identical in both). Voice-only lines stay
	//AI silent. The most recently started
	// line can be interrupted with stop().
	void playLH1Sound(VoiceLine line);

	//AI Plays a game-2 voice file in the Covox SAY "V2" format (3-bit ADPCM,
	//AI decoded in sound.cpp). Analogous to playLH1Sound: shares the same
	//AI handle, so stop() interrupts whichever sound is playing. Silent
	//AI when the file is missing or has an unsupported format.
	void say(const Common::String &filename);

	//AI Plays one of the two PC-speaker melodies (Tune enum above),
	//AI rendered to a square wave from the fixed event tables in
	//AI sound.cpp. Uses a dedicated music handle so it can overlap with
	//AI voice playback, like the original where PLAY MB runs on the timer
	//AI ISR while SAY.EXE plays. stop() interrupts both melody and voice.
	void playTune(Tune tune);

	//AI Plays a raw PC-speaker tone, modeling the QB SOUND statement
	//AI (BRUN20.EXE RT3E_94/95, handlers disassembled): a 50% square wave
	//AI at PIT divisor floor(1193180 / freqHz), gated for the given number
	//AI of 18.2 Hz clock ticks (ticks * 65536 / 1193180 seconds; the
	//AI original's fn95 handler busy-waits the tick count). Same music
	//AI handle as playTune, so it overlaps voice like the original's
	//AI PC speaker + Covox Speech Thing. Used for the game-2 flute
	//AI (SOUND 1000, 5).
	void playTone(uint32 freqHz, uint32 ticks);

	// Interrupts the voice line currently playing (if any).
	void stop();

private:
	// stop() interrupts both handles; these interrupt only one.
	void stopVoice();
	void stopMusic();

	Audio::SoundHandle _currentHandle;
	bool _handleActive = false;
	Audio::SoundHandle _musicHandle;
	bool _musicActive = false;
#ifdef USE_VORBIS
	byte *_soundData = nullptr;       // in-memory copy of lh1sounds.ogg
	uint32 _soundSize = 0;
#endif
};

} // End of namespace Lasthalf

#endif // LASTHALF_SOUND_H
