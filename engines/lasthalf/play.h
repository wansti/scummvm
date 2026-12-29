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

#ifndef LASTHALF_PLAY_H
#define LASTHALF_PLAY_H

#include "common/scummsys.h"

namespace Lasthalf {

//AI Interpreter for QB PLAY notation (the PC speaker melodies).
//AI Parses a PLAY string into note/rest events and renders them as an
//AI unsigned 8-bit mono square wave, replicating what the original
//AI BRUN20.EXE runtime produces on the PC speaker: each note programs
//AI PIT channel 2 with divisor floor(1193180 / freq) and gates the
//AI speaker, yielding a 50% square wave at 1193180 / divisor Hz.
//AI
//AI The musical model is empirical, calibrated against the original
//AI game's recordings (lh1sounds.ogg):
//AI - Octaves: the runtime's "O0" sounds at equal temperament octave 2
//AI   (A = 110 Hz); runtime octave N maps to ET octave N + 2.
//AI - Articulation: default MN (a note sounds 7/8 of its slot, then
//AI   1/8 silence), ML = full slot, MS = 3/4.
//AI - Tempo: default T120 (quarter note = 500 ms); note slots in the
//AI   recording run ~3% long (see kSlotStretch in play.cpp).
//AI Deliberately dependency-light (only common/scummsys.h) so the class
//AI can be compiled standalone for validation against the recordings.
class PlayTune {
public:
	struct Event {
		uint32 divisor;  //AI PIT channel 2 divisor; 0 = rest
		uint16 soundMs;  //AI audible part of the slot
		uint16 gapMs;    //AI silence after the sound (articulation)
	};

	enum {
		kMaxEvents = 256
	};

	PlayTune() : _numEvents(0) {}

	//AI Parses the notation; returns false on a syntax error, an
	//AI unsupported command, or when the event limit is exceeded.
	bool parse(const char *notation);

	uint32 numEvents() const { return _numEvents; }
	const Event &event(uint32 i) const { return _events[i]; }

	//AI Total length of all events in ms.
	uint32 totalMs() const;

	//AI Bytes needed to render at the given sample rate.
	uint32 renderSize(uint32 rate) const;

	//AI Renders unsigned 8-bit mono PCM (0x80 = silence) into buf,
	//AI which must hold at least renderSize(rate) bytes.
	void render(byte *buf, uint32 rate) const;

private:
	bool addNote(int octave, int semitone, int length, int tempo, int artNum, int artDen);
	bool addRest(int length, int tempo);

	Event _events[kMaxEvents];
	uint32 _numEvents;
};

} // End of namespace Lasthalf

#endif // LASTHALF_PLAY_H
