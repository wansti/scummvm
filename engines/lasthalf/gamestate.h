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
#include "common/rect.h"

namespace Common { class Serializer; }

namespace Lasthalf {

/**
 * GameState — common base class for the mutable game state of both
 * Lasthalf games. Holds the state both games share (identity, current
 * room, cursor position) and the polymorphic reset/saveLoad interface.
 * Per-game state lives in the subclasses: LH1State (lh1state.h)
 * and LH2State (lh2state.h). Command::run* and the *Global helpers
 * take GameState& and can read gameID off whichever game's state is
 * passed to them.
 */
//AI Base class introduced in the GameState interface refactor: the old
//AI game-1 GameState class became LH1State, and this base takes over
//AI the GameState name so existing signatures (Command::run*,
//AI Room::setContext, RoomGraphics::setGameState, buildRoomRegistry)
//AI keep working unchanged for both games.
//AI gamestate.h now holds only the shared GameState base; LH1State
//AI moved to lh1state.h/cpp (content unchanged) so the file layout
//AI mirrors lh2state.h/cpp.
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

	// Turn counter, incremented after each successful action (exceptions exist).
	// Drives turn-based events in LH1 (e.g. girl state, dog).
	// Written to in LH2's actions but has no identified effect.
	int32 turnCounter = 0;

	// increment the turn counter
	void incrementTurn() { turnCounter++; }

	//AI Hoisted from LH1State (was an examine-specific field there) so the
	//AI shared examine walk in Command::runExamine can read it for both games.
	//AI ==0 required for most inventory-box examines (game 1 axe excepted);
	//AI semantics otherwise unknown, preserved from the original engine.
	//AI Never written by the engine (always 0), as in the original; game 2
	//AI has no such var, inherits the always-0 default and does not
	//AI serialize it (not in LH2State's variable table).
	int32 examineInvFlag = 0;

	//AI Examine boundary-check rects, read by Command::runExamine's shared
	//AI examineGlobal. Game 1's examine.exe rejects clicks outside the view
	//AI screen / inventory box (LH1State's ctor fills these); game 2's
	//AI EXAM2.EXE has no boundary check, so LH2State leaves both rects
	//AI empty, which disables the check (an empty rect contains nothing).
	Common::Rect examineViewRect;
	Common::Rect examineInvRect;

	//AI Per-game implementations live in LH1State and LH2State.
	virtual void reset() = 0;
	virtual void saveLoad(Common::Serializer &ser) = 0;

	//AI ----- inventory slot model (shared by both games) -----
	//AI Hoisted from LH1State so a single LasthalfEngine::drawInventory()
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
		//AI Examine hotspot + reply for this slot state, read by the shared
		//AI inventory walk in Command::runExamine. Empty rect / nullptr text
		//AI = no examine reply for this state. Extracted from the originals:
		//AI game 1 examine.exe if-chain, game 2 EXAM2.EXE lm 0x27e4-0x2e4c.
		Common::Rect examineRect;
		const char *examineText;
		//AI Optional secondary examine guard: when set, the reply only fires
		//AI while this other state var is nonzero (game 2 bag girl state 5
		//AI also requires girlPresent != 0, EXAM2.EXE lm 0x2dbf).
		int32 GameState::*examineGuardVar;

		//AI User-provided ctor with default args so the existing 4-field
		//AI brace initializers keep working (C++11 aggregates cannot have
		//AI default member initializers).
		InventorySlotState(int st, const char *p, int px, int py,
			const Common::Rect &r = Common::Rect(), const char *text = nullptr,
			int32 GameState::*guard = nullptr)
			: state(st), pix(p), x(px), y(py), examineRect(r), examineText(text), examineGuardVar(guard) {}
	};

	struct InventorySlot {
		//AI pointer-to-member on the GameState base: applying it to a
		//AI LH1State/LH2State object accesses that game's slot variable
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
		//AI true: this slot's examine entries fire regardless of
		//AI examineInvFlag (game 1 axe: its examine sits outside the flag
		//AI guard in the original examine.exe chain).
		bool examineAlways;
		//AI Examine priority among slots, lower wins; -1 = slot table
		//AI position. Reproduces the original first-match-wins chain order
		//AI where examine rects overlap; draw order is unaffected (the walk
		//AI in Command::runExamine picks the lowest order among matches).
		int examineOrder;

		InventorySlot(int32 GameState::*v, int n, const InventorySlotState *s,
				bool pending = true, int maxState_ = 0, bool examineAlways_ = false,
				int examineOrder_ = -1)
			: var(v), numStates(n), states(s), pendingQuirk(pending), maxState(maxState_),
			  examineAlways(examineAlways_), examineOrder(examineOrder_) {}
	};

	//AI Per-game inventory tables, polled by LasthalfEngine::drawInventory().
	virtual const InventorySlot *inventorySlots() const = 0;
	virtual int numInventorySlots() const = 0;
};

} // End of namespace Lasthalf

#endif // LASTHALF_GAMESTATE_H
