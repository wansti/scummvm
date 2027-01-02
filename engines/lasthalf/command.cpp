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

#include "lasthalf/command.h"

#include "common/rect.h"

#include "lasthalf/lh1state.h"
#include "lasthalf/lh2state.h"
#include "lasthalf/room.h"
#include "lasthalf/lh1logic.h"
#include "lasthalf/lh2logic.h"

namespace Lasthalf {

//AI ----- shared message texts -----
//AI Only texts shared by both games remain here; game-specific constants
//AI live in LH1Logic (lh1logic.cpp) and LH2Logic (lh2logic.cpp).

//AI Used by both games' room classes (lh1rooms.cpp and lh2rooms.cpp go rules).
const char Command::kGoMsgCantWalk[] = "You can't walk through the door!";

//AI Shared speak sentence prompt (LasthalfEngine::processSpeak and the
//AI speak input modal echo, both games).
const char Command::kSpeakPrompt[] = "Enter your sentence:";

//AI ----- shared global rules -----
//AI These walk the polymorphic GameState interface (slot tables, boundary
//AI rects) and contain no game-specific code, so they stay here.

static bool examineGlobal(GameState &state, int x, int y, CommandResult &r) {
	//AI Boundary check: game 1's examine.exe rejects clicks outside the view
	//AI screen / inventory box. The rects come from the state (LH1State's
	//AI ctor fills them); game 2's EXAM2.EXE has no boundary check, so its
	//AI empty rects disable the check here. Message text kept with the other
	//AI command texts in this file.
	if (!state.examineViewRect.isEmpty() &&
		!state.examineInvRect.contains(x, y) && !state.examineViewRect.contains(x, y)) {
		r.message = "That command can only be used within the view screen or inventory box.";
		return true;
	}

	//AI Inventory walk over the state's slot table - data-driven replacement
	//AI for the original hardcoded if-chains (game 1 examine.exe; game 2
	//AI EXAM2.EXE lm 0x27e4-0x2e4c). Exact match on the raw slot var value;
	//AI among all matching entries the lowest examineOrder wins (slot table
	//AI position when examineOrder is -1), which reproduces the original
	//AI first-match-wins chain order where examine rects overlap.
	const GameState::InventorySlot *slots = state.inventorySlots();
	const GameState::InventorySlotState *best = nullptr;
	int bestOrder = 0;
	for (int i = 0; i < state.numInventorySlots(); i++) {
		const GameState::InventorySlot &slot = slots[i];
		//AI examineInvFlag gates all inventory examines except examineAlways
		//AI slots (game 1 axe: its examine sits outside the flag guard in
		//AI the original chain).
		if (state.examineInvFlag != 0 && !slot.examineAlways)
			continue;
		int32 cur = state.*slot.var;
		if (cur <= 0)
			continue;
		for (int j = 0; j < slot.numStates; j++) {
			const GameState::InventorySlotState &st = slot.states[j];
			if (st.state != cur || !st.examineText)
				continue;
			//AI Secondary guard var (game 2 bag girl state 5 also requires
			//AI girlPresent != 0, EXAM2.EXE lm 0x2dbf).
			if (st.examineGuardVar && state.*(st.examineGuardVar) == 0)
				continue;
			if (!st.examineRect.contains(x, y))
				continue;
			int order = slot.examineOrder >= 0 ? slot.examineOrder : i;
			if (!best || order < bestOrder) {
				best = &st;
				bestOrder = order;
			}
		}
	}
	if (best) {
		r.message = best->examineText;
		return true;
	}
	return false;
}

//AI Original speak handler entry: the cursor must be inside
//AI the view screen — outside, the boundary message is shown and no
//AI sentence prompt follows. Returns true when the message was set.
bool Command::speakBoundary(int x, int y, CommandResult &r) {
	//AI lm0xe866 (game 1); game 2's boundary check (lm 0xcf81-0xcfc1)
	//AI uses the same rect and the same message text (desc@DS:0x39e4),
	//AI so the gameID gate in processSpeak is gone. Accepted deviation:
	//AI the original bounds are strict (x>1 && x<300 etc.), the engine
	//AI Rect is half-open (project convention, 1px lower-edge difference).
	if (!Common::Rect(1, 20, 300, 180).contains(x, y)) {
		r.message = "That command can only be used within the view screen.";
		return true;
	}
	return false;
}

//AI Silence check: an empty or single-space sentence is
//AI "(Silence is spoken.)" — evaluated before the room rules.
//AI Shared by both games: game 2's silence rule (lm 0xcfef-0xd01f)
//AI compares against the same empty (DS:0x1ada) and single-space
//AI (DS:0x2c0a) descriptors and prints the same text (DS:0x3a3a).
static bool speakGlobal(const Common::String &sentence, CommandResult &r) {
	if ((sentence.empty() || sentence == " ")) {
		r.message = "(Silence is spoken.)";
		return true;
	}
	return false;
}

//AI Global hit rule: boundary check (the cursor is outside the view screen).
static bool hitGlobal(int x, int y, CommandResult &r) {
	//AI LH2 is 1,20,300,190 - everything else is the same so this deviation
	//AI is acceptable.
	if (!Common::Rect(1, 20, 300, 180).contains(x, y)) {
		r.message = "That command can only be used within the view screen.";
		return true;
	}
	return false;
}

//AI ----- command dispatchers -----
//AI Each run* initializes the result struct, runs the shared global rules
//AI where the original handler has them, and delegates the game-specific
//AI handler paths (global rules, room rules, fallbacks) to LH1Logic /
//AI LH2Logic after a gameID check. The downcasts are safe: the gameID
//AI check guarantees the dynamic type (gameID is fixed at state
//AI construction).

void Command::runExamine(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message.clear();
	r.special = kExSpecialNone;
	//AI targetRoom init for the game-2 in-game examine pre-rules (see
	//AI CommandResult in command.h); game 1 never sets it.
	r.targetRoom = -1;

	//AI Shared global walk (see examineGlobal above).
	if (examineGlobal(state, x, y, r))
		return;

	//AI Room-specific entries: implemented by the current room's class
	//AI examine() method (lh1rooms.cpp for game 1, lh2rooms.cpp for game 2).
	if (room && room->examine(x, y, r))
		return;

	//AI Game-2 specials (map print dialog) and fallback live in LH2Logic;
	//AI game 1 has no examine specials and uses LH1Logic's fallback text.
	if (state.gameID == 2) {
		LH2Logic logic(static_cast<LH2State &>(state));
		if (logic.examineSpecial(x, y, r))
			return;
		r.message = "Try repositioning the arrow on an 'Interesting Object!'";  //AI was kExamineFallback2 (DS:0x3154)
		return;
	}
	r.message = "Try repositioning the cursor on an 'interesting' object.";  //AI was kExamineFallback
}

void Command::runGo(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message.clear();
	//AI voiceFile initialized in every run* block: only the speak submit
	//AI path reads it, but no result field is left uninitialized.
	r.voiceFile = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;
	//AI bookPagePrompt initialized in every run* block like the other
	//AI scalar fields (callers may reuse the result struct).
	r.bookPagePrompt = 0;
	//AI headPrompt initialized in every run* block like the other
	//AI scalar fields (callers may reuse the result struct).
	r.headPrompt = 0;

	//AI Game-specific handler paths (room rules + fallbacks) delegate to
	//AI the logic classes.
	if (state.gameID == 2) {
		LH2Logic logic(static_cast<LH2State &>(state));
		logic.runGo(room, x, y, r);
		return;
	}
	LH1Logic logic(static_cast<LH1State &>(state));
	logic.runGo(room, x, y, r);
}

void Command::runTake(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message.clear();
	//AI voiceFile initialized in every run* block: only the speak submit
	//AI path reads it, but no result field is left uninitialized.
	r.voiceFile = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;
	r.bookPagePrompt = 0;
	//AI headPrompt initialized in every run* block like the other
	//AI scalar fields (callers may reuse the result struct).
	r.headPrompt = 0;

	if (state.gameID == 2) {
		LH2Logic logic(static_cast<LH2State &>(state));
		logic.runTake(room, x, y, r);
		return;
	}

	//AI Shared path (game 1): the game-1 take handler has no game-specific
	//AI global rules, so only the room rules and the shared fallback text
	//AI remain here. The fallback "You can't take that!" is identical in
	//AI both games (game 2: desc@DS:0x2f16) and also appears as an inline
	//AI literal in LH2Logic::runTake.
	if (room && room->take(x, y, r))
		return;

	//AI No rule matched: original fallback, back
	//AI to the main loop (no turn increment).
	r.message = "You can't take that!";
}

void Command::runOpen(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message.clear();
	//AI voiceFile initialized in every run* block: only the speak submit
	//AI path reads it, but no result field is left uninitialized.
	r.voiceFile = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;
	r.bookPagePrompt = 0;
	//AI headPrompt initialized in every run* block like the other
	//AI scalar fields (callers may reuse the result struct).
	r.headPrompt = 0;

	if (state.gameID == 2) {
		LH2Logic logic(static_cast<LH2State &>(state));
		logic.runOpen(room, x, y, r);
		return;
	}
	LH1Logic logic(static_cast<LH1State &>(state));
	logic.runOpen(room, x, y, r);
}

void Command::runClose(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message.clear();
	//AI voiceFile initialized in every run* block: only the speak submit
	//AI path reads it, but no result field is left uninitialized.
	r.voiceFile = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;
	r.bookPagePrompt = 0;
	//AI headPrompt initialized in every run* block like the other
	//AI scalar fields (callers may reuse the result struct).
	r.headPrompt = 0;

	if (state.gameID == 2) {
		LH2Logic logic(static_cast<LH2State &>(state));
		logic.runClose(room, x, y, r);
		return;
	}
	LH1Logic logic(static_cast<LH1State &>(state));
	logic.runClose(room, x, y, r);
}

void Command::runHit(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message.clear();
	//AI voiceFile initialized in every run* block: only the speak submit
	//AI path reads it, but no result field is left uninitialized.
	r.voiceFile = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;
	r.bookPagePrompt = 0;
	//AI headPrompt initialized in every run* block like the other
	//AI scalar fields (callers may reuse the result struct).
	r.headPrompt = 0;

	//AI Shared handler: boundary check, room rules and fallback contain no
	//AI game-specific code (the hit chains' game-specific rules live in the
	//AI room classes), so runHit stays here unsplit.
	if (hitGlobal(x, y, r))
		return;

	//AI Original engine: the message window is cleared before the room rules
	//AI run, even when the matching rule prints nothing. Preserved here for
	//AI completeness (re-indented into the game-1 guard).
	//AI Not in game 2 but we'll accept it
	r.clearMessage = true;

	if (room && room->hit(x, y, r))
		return;

	//AI No rule matched: original fallback, back to the main loop (no turn increment).
	//AI Same text in both games (game 2: desc@DS:0x3fb2, printed at lm 0xd99c),
	//AI so the gameID gate is gone.
	r.message = "Nothing was damaged.";
}

void Command::runSpeak(GameState &state, Room *room, int x, int y, const Common::String &sentence, CommandResult &r) {
	r.message.clear();
	//AI voiceFile initialized in every run* block: only the speak submit
	//AI path reads it, but no result field is left uninitialized.
	r.voiceFile = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;
	r.bookPagePrompt = 0;
	//AI headPrompt initialized in every run* block like the other
	//AI scalar fields (callers may reuse the result struct).
	r.headPrompt = 0;

	//AI Silence check shared by both games (identical texts, see
	//AI speakGlobal), so the gameID gate is gone.
	if (speakGlobal(sentence, r))
		return;

	if (state.gameID == 2) {
		LH2Logic logic(static_cast<LH2State &>(state));
		logic.runSpeak(sentence, r);
		return;
	}
	LH1Logic logic(static_cast<LH1State &>(state));
	logic.runSpeak(room, x, y, sentence, r);
}

void Command::runOperate(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message.clear();
	//AI voiceFile initialized in every run* block: only the speak submit
	//AI path reads it, but no result field is left uninitialized.
	r.voiceFile = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;
	r.bookPagePrompt = 0;
	//AI headPrompt initialized in every run* block like the other
	//AI scalar fields (callers may reuse the result struct).
	r.headPrompt = 0;

	if (state.gameID == 2) {
		LH2Logic logic(static_cast<LH2State &>(state));
		logic.runOperate(room, x, y, r);
		return;
	}
	LH1Logic logic(static_cast<LH1State &>(state));
	logic.runOperate(room, x, y, r);
}

} // End of namespace Lasthalf
