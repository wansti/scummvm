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

#ifndef LASTHALF_ROOM_H
#define LASTHALF_ROOM_H

#include "common/scummsys.h"
#include "common/array.h"
#include "common/hashmap.h"
#include "common/rect.h"
#include "common/str.h"

#include "lasthalf/command.h"

namespace Lasthalf {

class GameState;
class LH1State;
class LH2State;
class Sound;

// Point of interest — shorthand macro to make examine commands more readable
#define POI(x1, y1, x2, y2, text) \
	if (Common::Rect(x1, y1, x2, y2).contains(x, y)) { r.reply = text; return true; }

// Forward declaration for drawing functiond (so room.h does not depend on graphics.h)
class RoomGraphics {
public:
	virtual ~RoomGraphics() {}
	// Draw one exit marker box. The rect is both the visual box and the
	// go() click area (Room::go checks the same array element with
	// contains()), so the drawn outline matches the clickable pixels.
	virtual void drawExitMarker(const Common::Rect &r) = 0;
	// Draw one sprite file at absolute screen coordinates
	virtual void drawSprite(const char *file, int x, int y) = 0;
	//AI XOR draw (the original's BLIT mode 4): palette-index XOR into
	//AI the framebuffer, so color-0 pixels are no-ops like the original's
	//AI XOR blits. Used for the game-2 ghost (GHST1-3) and room-64 eyes
	//AI flash animations (region B, lm 0x51d6-0x53b1 / 0x583b-0x5909).
	virtual void drawSpriteXor(const char *file, int x, int y) = 0;
	//AI Filled rectangle (the original's fn132/133/134 rect draws use filled
	//AI black rects as erases, e.g. the room-3 girl take erasing the hole
	//AI eyes lm 0x742f-0x7449). w/h in pixels from (x,y).
	virtual void fillRect(int x, int y, int w, int h, byte color) = 0;
	// Draw one frame of a two-frame flicker animation
	void drawAnimation(const char *fileB, const char *fileA, int x, int y);
	void drawAnimation(const char *fileB, const char *fileA, int xB, int yB, int xA, int yA);
	// Draw a horizontally sliding sprite (room 60's matchbox)
	void drawSlide(const char *file, int y);

	// Engine game state, set by the implementing graphics manager at
	// construction; the animation helpers above read the frame counters.
	//AI Base-typed so both games' states can be passed; the game-1 animation
	//AI helpers in room.cpp downcast to LH1State for the counter fields.
	void setGameState(GameState *gs) { _gs = gs; }

protected:
	GameState *_gs = nullptr;
};


/**
 * Room — abstract base class for one room of the game.
 *
 * Each room of the original game has exactly one subclass (defined in
 * lh1rooms.cpp) and one instance, registered there in a hash map keyed by
 * room ID. Static room information (id, name, description, pix file) is
 * filled at construction; each room has exactly one description text.
 * Room-specific command execution lives in the
 * examine()/go()/take()/open()/close()/hit()/speak()/operate() overrides;
 * game state is read and written through the LH1State (game 1) resp.
 * LH2State (game 2) context pointers below. Both games' rooms derive
 * directly from this class (the former intermediate Room2Base was folded
 * into Room in the GameState interface refactor).
 */
class Room {
public:
	virtual ~Room() {}

	// ----- static room information -----
	int getID() const { return _id; }
	const char *getName() const { return _name; }
	//AI Virtual so rooms with state-dependent descriptions (game-2 room 3:
	//AI TEXT2.DAT line 5 only while room3Wall==0, else the group-4 passage
	//AI line 6 - original description dispatch lm 0x46e1-0x4766) can
	//AI override it; the base returns the constructor text.
	virtual const char *getDescription() const { return _description; }
	//AI Virtual for the same reason as getDescription(): game-2 group-4
	//AI rooms swap their room picture to DOG.PIX in the random dog event
	//AI (original loader BLOAD lm 0x244f); the base returns the
	//AI constructor pix.
	virtual const char *getPixFile() const { return _pix; }
	int getGameID() const { return _gameID; }

	// ----- command execution -----
	// Executed for the current room after global evaluation finished.
	// Override these to implement room-specific behaviour.
	virtual bool examine(int x, int y, ExamineResult &r);
	virtual bool go(int x, int y, CommandResult &r);
	virtual bool take(int x, int y, CommandResult &r);
	virtual bool open(int x, int y, CommandResult &r);
	virtual bool close(int x, int y, CommandResult &r);
	virtual bool hit(int x, int y, CommandResult &r);
	virtual bool speak(int x, int y, const Common::String &sentence, CommandResult &r);
	virtual bool operate(int x, int y, CommandResult &r);

	// ----- death -----
	// returns true if any action in the room (or the room itself)
	// results in death. Defaults to false, override if required.
	virtual bool death();

	// The text shown with the "play again" question when death() returns
	// true. Default: nullptr, meaning the room description IS the death text).
	// Rooms whose death text is a separate message (49, 72) override this.
	virtual const char *deathText() const;

	// Draws this room's exit marker boxes via the given graphics interface.
	// Implemented once here: it iterates the room's glyph array (see
	// exitGlyphs()), so the drawn boxes are exactly the rects go() checks
	// with contains().
	void drawExitGlyphs(RoomGraphics &g) const;

	// Draws this room's state-dependent sprites (items lying around, open
	// doors, changed scenery) via the given graphics interface. The base
	// implementation draws nothing; rooms with sprites override it.
	virtual void drawSprites(RoomGraphics &g) const;

	// Engine context, set once by the engine when it builds its room
	// registry. All game-state and sound access goes through these.
	//AI Game 1 rooms use _gs (LH1State); game 2 rooms use _gs2 (LH2State)
	//AI — the former Room2Base members folded into Room so both games'
	//AI rooms derive directly from this class.
	void setContext(LH1State *gs, Sound *sound) { _gs = gs; _sound = sound; }
	void setContext2(LH2State *gs, Sound *sound) { _gs2 = gs; _sound = sound; }

protected:
	Room(int gameID, int id, const char *name, const char *pix,
	     const char *description,
	     const Common::Array<Common::Rect> &exitGlyphs = Common::Array<Common::Rect>(),
	     const Common::Array<Common::Rect> &doorRects = Common::Array<Common::Rect>());

	// Engine context (see setContext/setContext2); exactly one of _gs/_gs2
	// is non-null per game (Room::getGameID() says which).
	LH1State *_gs = nullptr;
	LH2State *_gs2 = nullptr;
	Sound *_sound = nullptr;

	// This room's exit marker boxes
	const Common::Array<Common::Rect> _exitGlyphs;

	// Non-virtual accessor for the glyph array above.
	const Common::Array<Common::Rect> &exitGlyphs() const { return _exitGlyphs; }

	// This room's door hotspots; some doors have separate rects for open/closed state
	const Common::Array<Common::Rect> _doorRects;

protected:
	//AI Constructor description text, for subclasses whose getDescription()
	//AI override switches texts by state (game-2 room 3).
	const char *baseDescription() const { return _description; }
	//AI Constructor pix file, for subclasses whose getPixFile() override
	//AI swaps the picture by state (game-2 group-4 dog event).
	const char *basePixFile() const { return _pix; }

private:
	const int _id;			   // room id
	const char *_name;         // room name (displayed above room graphics), nullptr if unnamed
	const char *_pix;          // room image file
	const char *_description;  // the room's one description, nullptr if none
	const int _gameID;         // 1 = Last Half of Darkness, 2 = for Future implementation of Part II
};

// Builds the room registry: one heap-allocated instance per room class,
// each given the engine context. The engine owns the returned map and
// the room instances
Common::HashMap<int, Room *> buildRoomRegistry(LH1State *gs, Sound *sound);

//AI Game 2 (The Last Half of Darkness II) variant, defined in lh2rooms.cpp.
// Same ownership rules as buildRoomRegistry().
Common::HashMap<int, Room *> buildRoomRegistry2(LH2State *gs, Sound *sound);

} // End of namespace Lasthalf

#endif // LASTHALF_ROOM_H
