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

#include "lasthalf/room.h"
#include "lasthalf/lh1state.h"
//AI LH2Logic include for the game-2 unlit-torch marker hover test
//AI (LH2Logic::exitGlyphHovered) used by drawExitGlyphs below.
#include "lasthalf/lh2logic.h"

namespace Lasthalf {

// ----- RoomGraphics convenience helpers -----

void RoomGraphics::drawAnimation(const char *fileB, const char *fileA, int x, int y) {
	drawAnimation(fileB, fileA, x, y, x, y);
}

void RoomGraphics::drawAnimation(const char *fileB, const char *fileA, int xB, int yB, int xA, int yA) {
	// animations consist of two frames alternating (except ghost)
	//AI _gs is base-typed (both games); the frame counters are game-1 fields,
	//AI so the downcast below is only valid for game 1. Game 2 rooms do not
	//AI use these helpers yet — guard against a LH2State ever reaching here.
	if (!_gs || _gs->gameID != 1)
		return;
	if (static_cast<LH1State *>(_gs)->animCounter >= 100) {
		if (fileB)
			drawSprite(fileB, xB, yB);
	} else {
		if (fileA)
			drawSprite(fileA, xA, yA);
	}
}

void RoomGraphics::drawSlide(const char *file, int y) {
	//AI game-1 counter field, see drawAnimation above (same game-1-only guard).
	if (!_gs || _gs->gameID != 1)
		return;
	const int c = static_cast<LH1State *>(_gs)->slideCounter;
	const int x = (c <= 49) ? 150 - c : c + 52;
	drawSprite(file, x, y);
}

// ----- Room base class -----

// Copy constructor
Room::Room(int gameID, int id, const char *name, const char *pix,
           const char *description, const Common::Array<Common::Rect> &exitGlyphs,
           const Common::Array<Common::Rect> &doorRects)
	: _exitGlyphs(exitGlyphs), _doorRects(doorRects), _id(id), _name(name),
	  _pix(pix), _description(description), _gameID(gameID) {
}

void Room::drawExitGlyphs(RoomGraphics &g) const {
	//AI Game-2 unlit-torch markers: with the torch out (var 1 or 2) the
	//AI static exit markers are hidden and each glyph only appears while
	//AI the cursor hovers its box (LH2Logic::exitGlyphHovered, original
	//AI main-loop hover chain lm 0x5d84-0x6364, torch gate lm 0x5b02).
	//AI User-verified in the original: this applies in every room (an
	//AI earlier reading of the panel guard lm 0x3dab-0x3ddd suggested a
	//AI rooms-1-48 restriction plus a hover-toggle quirk in room 0/49+,
	//AI but testing shows no such quirk — no blink-off anywhere). The
	//AI engine redraws every frame, so the original's XOR toggle becomes
	//AI a plain conditional draw and its erase-cycle counter (DS:0x2bde)
	//AI needs no equivalent. Game 1 is unaffected (_gs2 null).
	if (_gs2 && (_gs2->torch == 1 || _gs2->torch == 2)) {
		for (const Common::Rect &r : exitGlyphs()) {
			if (LH2Logic::exitGlyphHovered(*_gs2, r))
				g.drawExitMarker(r);
		}
		return;
	}
	for (const Common::Rect &r : exitGlyphs())
		g.drawExitMarker(r);
}

// default does nothing, implement to draw room-specific sprites
void Room::drawSprites(RoomGraphics &) const {
}

// All command handlers return false by default
// Implement for room-specific behaviour
bool Room::examine(int, int, ExamineResult &) {
	return false;
}

bool Room::go(int, int, CommandResult &) {
	return false;
}

bool Room::take(int, int, CommandResult &) {
	return false;
}

bool Room::open(int, int, CommandResult &) {
	return false;
}

bool Room::close(int, int, CommandResult &) {
	return false;
}

bool Room::hit(int, int, CommandResult &) {
	return false;
}

bool Room::speak(int, int, const Common::String &, CommandResult &) {
	return false;
}

bool Room::operate(int, int, CommandResult &) {
	return false;
}

// Rooms are not deadly by default
bool Room::death() {
	return false;
}
// Implement if death text differs from room description
const char *Room::deathText() const {
	return nullptr;
}

} // End of namespace Lasthalf
