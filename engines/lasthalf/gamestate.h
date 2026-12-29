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

#ifndef LASTHALF_GAMESTATE_H
#define LASTHALF_GAMESTATE_H

#include "common/scummsys.h"

namespace Common { class Serializer; }

namespace Lasthalf {

/**
 * GameState — common base class for the mutable game state of both
 * Lasthalf games. Holds the state both games share (identity, current
 * room, cursor position) and the polymorphic reset/saveLoad interface.
 * Per-game state lives in the subclasses: GameState1 (gamestate1.h)
 * and GameState2 (gamestate2.h). Command::run* and the *Global helpers
 * take GameState& and can read gameID off whichever game's state is
 * passed to them.
 */
//AI Base class introduced in the GameState interface refactor: the old
//AI game-1 GameState class became GameState1, and this base takes over
//AI the GameState name so existing signatures (Command::run*,
//AI Room::setContext, RoomGraphics::setGameState, buildRoomRegistry)
//AI keep working unchanged for both games.
//AI gamestate.h now holds only the shared GameState base; GameState1
//AI moved to gamestate1.h/cpp (content unchanged) so the file layout
//AI mirrors gamestate2.h/cpp.
class GameState {
public:
	//AI Identity is fixed at construction (1 = LHoD I, 2 = LHoD II) and is
	//AI deliberately not part of any reset/saveLoad variable table, so
	//AI reset() and saveLoad() never touch it. Mirrors Room::_gameID.
	explicit GameState(int id) : gameID(id) {}
	virtual ~GameState() {}

	int32 gameID;	//AI engine-side identity, not an original game variable
	int32 currentRoom = 0;	// current room ID (same semantics in both games)
	int32 cursorX = 0;	    // cursor X (screen pixels; game 1 clamps to [2,600])
	int32 cursorY = 0;	    // cursor Y (screen pixels; game 1 clamps to [2,330])

	//AI Per-game implementations live in GameState1 and GameState2.
	virtual void reset() = 0;
	virtual void saveLoad(Common::Serializer &ser) = 0;

	//AI ----- inventory slot model (shared by both games) -----
	//AI Hoisted from GameState1 so a single LasthalfEngine::drawInventory()
	//AI can walk whichever game's table the passed-in state supplies.
	//AI Verified against both originals: game 1 (previous drawInventory)
	//AI and game 2 LASTHALF.EXE panel routine lm 0x39b8-0x3dab plus the
	//AI savegame-load full redraw lm 0xe67b-0xeb21.
	struct InventorySlotState {
		//AI slot var value this sprite represents
		int state;
		//AI sprite file
		const char *pix;
		//AI draw position: screen pixels, top-left corner
		int x, y;
	};

	struct InventorySlot {
		//AI pointer-to-member on the GameState base: applying it to a
		//AI GameState1/GameState2 object accesses that game's slot variable
		//AI (tables static_cast their derived member pointers up to this type).
		int32 GameState::*var;
		int numStates;
		const InventorySlotState *states;  //AI ascending by state
		//AI true: odd state = pending draw of the state+1 sprite, after which
		//AI the draw promotes the var to state+1 (both games' normal items;
		//AI game 2 verified at lm 0x39b8-0x3dab). false: direct state->sprite
		//AI mapping with no promotion (game 2 bag girl DS:0x18f2, lm 0xe7d9-0xe88b:
		//AI states 1/2 are set explicitly by game events with one-shot draws).
		bool pendingQuirk;
		//AI 0 = no upper limit (game 1 behaviour unchanged). >0: var values
		//AI above this draw nothing (game 2 bag girl: states 3/4 are
		//AI examine-only and state 5 draws nothing in the original).
		int maxState;

		InventorySlot(int32 GameState::*v, int n, const InventorySlotState *s,
				bool pending = true, int maxState_ = 0)
			: var(v), numStates(n), states(s), pendingQuirk(pending), maxState(maxState_) {}
	};

	//AI Per-game inventory tables, polled by LasthalfEngine::drawInventory().
	virtual const InventorySlot *inventorySlots() const = 0;
	virtual int numInventorySlots() const = 0;
};

} // End of namespace Lasthalf

#endif // LASTHALF_GAMESTATE_H
