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
#include "lasthalf/lh2logic.h"

namespace Lasthalf {

// ----- RoomGraphics convenience helpers -----

void RoomGraphics::drawAnimation(const char *fileB, const char *fileA, int x, int y) {
	drawAnimation(fileB, fileA, x, y, x, y);
}

void RoomGraphics::drawAnimation(const char *fileB, const char *fileA, int xB, int yB, int xA, int yA) {
	// LH1 animations consist of two frames alternating (except the ghost in the dining room).
	// LH2 uses a different animation system (lh2animation.cpp) so this is LH1 only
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
	// The matchbox slide animation is only used once in LH1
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

	// Last Half 2 has a torch mechanic where exit glyphs only appear
	// on mouse hover if the torch is unlit.
	// (Applies only in rooms 1-49.)
	if (_gs2 && (_gs2->torch == 1 || _gs2->torch == 2)) {
		for (const Common::Rect &r : exitGlyphs()) {
			if (LH2Logic::exitGlyphHovered(*_gs2, r))
				g.drawExitMarker(r);
		}
		return;
	}

	// draw exit markers as normal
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
