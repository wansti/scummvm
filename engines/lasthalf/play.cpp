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

#include "lasthalf/play.h"

#include <math.h>
#include <string.h>

namespace Lasthalf {

//AI PIT input clock. The runtime computes the channel 2 divisor with
//AI integer division floor(kPitClock / freq) (BRUN20.EXE file offset
//AI 0x90fb: DX:AX = 0x1234DC, div cx).
static const double kPitClock = 1193180.0;

//AI Note slots in the original recording (lh1sounds.ogg) run ~3% longer
//AI than the notation implies (measured from note onset intervals:
//AI 1.02x-1.045x, mean ~1.031x). This is consistent with the runtime
//AI sequencing music on its int 8 ISR tick - PIT channel 0 reprogrammed
//AI to divisor 2048 = 582.6 Hz - while computing tick counts for an
//AI assumed 600 Hz tick. Set to 1.0 if this turns out to be an artifact
//AI of the recording pipeline rather than the original hardware.
static const double kSlotStretch = 600.0 / (kPitClock / 2048.0);

//AI Square wave amplitude for the unsigned 8-bit PCM (centered at 0x80).
static const byte kAmp = 64;

//AI Semitone offset within an octave for a note letter, -1 if invalid.
static int letterSemitone(char c) {
	switch (c) {
	case 'C': return 0;
	case 'D': return 2;
	case 'E': return 4;
	case 'F': return 5;
	case 'G': return 7;
	case 'A': return 9;
	case 'B': return 11;
	default:  return -1;
	}
}

//AI Parses a decimal number at p, advancing p past it.
static bool parseNumber(const char *&p, int &out) {
	if (*p < '0' || *p > '9')
		return false;
	int v = 0;
	while (*p >= '0' && *p <= '9') {
		v = v * 10 + (*p - '0');
		p++;
	}
	out = v;
	return true;
}

//AI PIT divisor for a runtime octave + semitone. Runtime octave N
//AI sounds at equal temperament octave N + 2 (empirical, see play.h),
//AI so the MIDI note number is 12 * (N + 3) + semitone (A4 = 69).
//AI The divisor is floored like the runtime's integer division.
static uint32 noteDivisor(int octave, int semitone) {
	int midi = 12 * (octave + 3) + semitone;
	double freq = 440.0 * pow(2.0, (midi - 69) / 12.0);
	return (uint32)(kPitClock / freq);
}

//AI Slot length in ms for a note length (1 = whole .. 64) at a tempo
//AI (quarter notes per minute), including the empirical slot stretch.
static uint16 slotMs(int length, int tempo) {
	if (length <= 0 || tempo <= 0)
		return 0;
	double ms = 240000.0 / ((double)tempo * length) * kSlotStretch;
	return (uint16)(ms + 0.5);
}

bool PlayTune::addNote(int octave, int semitone, int length, int tempo, int artNum, int artDen) {
	if (_numEvents >= kMaxEvents)
		return false;
	uint16 slot = slotMs(length, tempo);
	if (slot == 0)
		return false;
	Event &e = _events[_numEvents++];
	e.divisor = noteDivisor(octave, semitone);
	e.soundMs = (uint16)((uint32)slot * artNum / artDen);
	e.gapMs = (uint16)(slot - e.soundMs);
	return true;
}

bool PlayTune::addRest(int length, int tempo) {
	if (_numEvents >= kMaxEvents)
		return false;
	uint16 slot = slotMs(length, tempo);
	if (slot == 0)
		return false;
	Event &e = _events[_numEvents++];
	e.divisor = 0;
	e.soundMs = slot;  //AI a rest is silence for its whole slot
	e.gapMs = 0;
	return true;
}

bool PlayTune::parse(const char *notation) {
	_numEvents = 0;
	int octave = 4;              //AI QB default octave (both game tunes set O0 explicitly)
	int length = 4;              //AI QB default note length (quarter)
	int tempo = 120;             //AI QB default tempo
	int artNum = 7, artDen = 8;  //AI MN: sound 7/8 of the slot, gap 1/8

	const char *p = notation;
	while (*p) {
		char c = *p++;
		if (c == ' ' || c == '\t')
			continue;
		if (c >= 'a' && c <= 'z')
			c -= 'a' - 'A';  //AI case-insensitive

		if (c >= 'A' && c <= 'G' && letterSemitone(c) >= 0) {
			int semitone = letterSemitone(c);
			//AI accidental applies to the immediately preceding note
			if (*p == '+' || *p == '#') {
				semitone++;
				p++;
			} else if (*p == '-') {
				semitone--;
				p++;
			}
			while (semitone < 0) {
				semitone += 12;
				octave--;
			}
			while (semitone > 11) {
				semitone -= 12;
				octave++;
			}
			if (!addNote(octave, semitone, length, tempo, artNum, artDen))
				return false;
		} else if (c == 'O') {
			if (!parseNumber(p, octave))
				return false;
		} else if (c == 'L') {
			if (!parseNumber(p, length))
				return false;
		} else if (c == 'T') {
			if (!parseNumber(p, tempo))
				return false;
		} else if (c == 'P') {
			int restLen;
			if (!parseNumber(p, restLen))
				return false;
			if (!addRest(restLen, tempo))
				return false;
		} else if (c == 'M') {
			char m = *p++;
			if (m >= 'a' && m <= 'z')
				m -= 'a' - 'A';
			switch (m) {
			case 'L': artNum = 1; artDen = 1; break;  //AI legato: full slot
			case 'N': artNum = 7; artDen = 8; break;  //AI normal (default)
			case 'S': artNum = 3; artDen = 4; break;  //AI staccato
			case 'B':
			case 'F': break;  //AI background/foreground: engine playback is always async via the mixer
			default: return false;
			}
		} else if (c == '>') {
			octave++;
		} else if (c == '<') {
			octave--;
		} else {
			//AI unsupported command (e.g. N note numbers, dotted lengths)
			return false;
		}
	}
	return true;
}

uint32 PlayTune::totalMs() const {
	uint32 total = 0;
	for (uint32 i = 0; i < _numEvents; i++)
		total += _events[i].soundMs + _events[i].gapMs;
	return total;
}

uint32 PlayTune::renderSize(uint32 rate) const {
	return (uint32)(((uint64)totalMs() * rate + 999) / 1000);
}

void PlayTune::render(byte *buf, uint32 rate) const {
	uint32 pos = 0;
	uint32 cumMs = 0;
	for (uint32 i = 0; i < _numEvents; i++) {
		const Event &e = _events[i];
		//AI sample boundaries from cumulative ms, so rounding never drifts
		uint32 soundEndMs = cumMs + e.soundMs;
		uint32 gapEndMs = soundEndMs + e.gapMs;
		uint32 s1 = (uint32)(((uint64)soundEndMs * rate + 500) / 1000);
		uint32 s2 = (uint32)(((uint64)gapEndMs * rate + 500) / 1000);
		if (e.divisor == 0) {
			while (pos < s2)
				buf[pos++] = 0x80;
		} else {
			double freq = kPitClock / e.divisor;
			double inc = freq / rate;
			double phase = 0.0;
			while (pos < s1) {
				buf[pos++] = (phase < 0.5) ? (byte)(0x80 + kAmp) : (byte)(0x80 - kAmp);
				phase += inc;
				if (phase >= 1.0)
					phase -= 1.0;
			}
			while (pos < s2)
				buf[pos++] = 0x80;
		}
		cumMs = gapEndMs;
	}
}

} // End of namespace Lasthalf
