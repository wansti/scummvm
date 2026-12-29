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

#include "lasthalf/gamestate1.h"
#include "lasthalf/gamestate2.h"
#include "lasthalf/room.h"

namespace Lasthalf {

// ----- message texts -----

const char Command::kExamineFallback[] =
	"Try repositioning the cursor on an 'interesting' object.";

//AI Game-2 no-match default, extracted from EXAM2.EXE (string descriptor
//AI @DS:0x3154, printed when the entry chain finds no match).
const char Command::kExamineFallback2[] =
	"Try repositioning the arrow on an 'Interesting Object!'";

//AI Map printout lines, machine-extracted verbatim from LASTHALF.EXE
//AI descs@DS:0x4678-0x49ea (printed at lm 0xef9b-0xf0f1). Leading spaces
//AI are significant (ASCII-art floor plan).
const char *const Command::kMapPrintLines[29] = {
	"       XXXXX",
	"       X   X",
	"XXXXXXXX   X",
	"X          X",
	"XXXXXX  XXXX       XXXXX",
	"X       X          X   X",
	"X   XXXXX          X   X",
	"X       X          X   X   XXXXX",
	"X   XX  XXXXXXXXXXXX   X   X   X",
	"X   X          X       X   X   X",
	"XXXXXXXXXX  X  X  XXXXXXXXXX   X",
	"X ROOM      X  X  X    X       X",
	"XXXXXXXXXXXXX  X  X    X   X   X",
	"            X     X    X   X   X",
	"            XXXX  X    X   X   X",
	"               X  XXXXXX   X   X",
	"               X           X   X",
	"               XXXXXXXXX   XXXXX",
	"                       X   X",
	"                       X   X",
	"                   XXXXX   X",
	"                   X       X",
	"      XXXXXXXXXXXXXX   XXXXXXX",
	"      X         X            X",
	"      XXXXXXX   X   XXXXXX   XXXXXX",
	"            X       X    X        X",
	"      XXXXXXX   XXXXX    XXXXXXXXXX",
	"      X         X",
	"      XXXXXXXXXXX",
};

//AI desc@DS:0x4a00 (printed at lm 0xf0fc), the printout trailer.
const char Command::kMapPrintTrailer[] = "You may resume playing...";

//AI desc@DS:0x460e (printed at lm 0xef00), the printer question.
const char Command::kMapPrintQuery[] = "The map requires a printer! Is your printer ready? [Y/N]";

//AI desc@DS:0x464a (printed at lm 0xef3e).
const char Command::kMapPrintPrinting[] = "Printing...";

const char *const Command::kBookReaderPages[4] = {
	"BOOKMARK 1 (pg. 78): Red of liquid, heat of flame. Give a drop to become quite  tame.",
	"BOOKMARK 2 (pg. 121): Blossom green of sweet Gi-Gi. Add to red and heat up      thee.",
	"BOOKMARK 3 (pg. 158): Give a drop to girl soon dead. Blossom drop will raise herhead.",
	"BOOKMARK 4 (pg. 249): Secret lab just over there. Right behind the case of bare."
};
const char Command::kBookReaderPrompt[] = "Press T to turn to the next bookmark or Q to stop reading the book.";

// ----- access-code dialog texts -----

const char Command::kAccessCodePrompt[] = "Enter Access Code: ";
const char Command::kAccessCodeDenied[] = "Access Denied!";
const char Command::kAccessCodeSuccessLine1[] = "Potions spoil, mixtures leak. Save the girl or futures bleak. Girl so far and";
const char Command::kAccessCodeSuccessLine2[] = "yet so near, say these words to go over there: HABACAS OJECA MISTO.";
const char Command::kAccessCodeUpper[] = "EVARG";
const char Command::kAccessCodeLower[] = "evarg";

// ----- go-command messages -----

const char Command::kGoMsgCantWalk[] = "You can't walk through the door!";
const char Command::kGoMsgAlreadyOpen[] = "The door is already open!";
const char Command::kGoMsgReposition[] = "Reposition the cursor inside the exit box.";
const char Command::kGoMsgBounds[] = "That command can only be used within the view screen or exit box.";
const char Command::kGoMsgExitMap[] = "Refer to the exit map for all possible exits.";

//AI Game-2 go fallback texts (LASTHALF.EXE lm 0xabf8/0xac30/0xac44). The
//AI exit-map text differs from game 1's kGoMsgExitMap only in punctuation.
const char Command::kGoMsgBounds2[] = "You cannot use the GO command outside of the view screen or exit box!";
const char Command::kGoMsgFeelExits2[] = "You must feel around for the exits in the EXIT BOX!";
const char Command::kGoMsgExitMap2[] = "Refer to the exit map for all possible exits!";

//AI Game-2 take messages (LASTHALF.EXE take chain lm 0x7379 and tail lm 0x7ecf).
const char Command::kTakeMsgAlreadyHave2[] = "If it's in your inventory, you already have it!";
const char Command::kTakeMsgBounds2[] = "You can't use the TAKE command outside of the view screen!";
const char Command::kSpeakPrompt[] = "Enter your sentence:";


static bool examineGlobal(GameState &state, int x, int y, ExamineResult &r) {
	//AI Boundary check: game 1's examine.exe rejects clicks outside the view
	//AI screen / inventory box. The rects come from the state (GameState1's
	//AI ctor fills them); game 2's EXAM2.EXE has no boundary check, so its
	//AI empty rects disable the check here. Message text kept with the other
	//AI command texts in this file.
	if (!state.examineViewRect.isEmpty() &&
		!state.examineInvRect.contains(x, y) && !state.examineViewRect.contains(x, y)) {
		r.reply = "That command can only be used within the view screen or inventory box.";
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
		r.reply = best->examineText;
		return true;
	}
	return false;
}

void Command::runExamine(GameState &state, Room *room, int x, int y, ExamineResult &r) {
	//AI Shared for both games now: examineGlobal walks whichever game's slot
	//AI table the passed state supplies (no more GameState1 downcast), and
	//AI the boundary check is enabled by the state's rects (game 1 only).
	//AI Global entries still run before the room entries - equivalent to the
	//AI original chain order because room hotspots (x < 300) and inventory
	//AI hotspots (x > 300) never overlap in either game.
	r.reply = nullptr;
	r.special = kExSpecialNone;
	//AI targetRoom init for the game-2 in-game examine pre-rules (see
	//AI ExamineResult in command.h); game 1 never sets it.
	r.targetRoom = -1;

	if (examineGlobal(state, x, y, r))
		return;

	// Room-specific entries: implemented by the current room's class
	//AI examine() method (rooms.cpp for game 1, rooms2.cpp for game 2).
	if (room && room->examine(x, y, r))
		return;

	//AI Game-2 map print (LASTHALF.EXE button-1 chain lm 0x710a-0x715b -> lm
	//AI 0xeef8): with the map in inventory and shown (map==2), clicking the
	//AI map sprite rect x(300,330) y(50,60) strict opens the printer dialog
	//AI instead of chaining to EXAM2.EXE. Original position: after the room
	//AI pre-rules, before the EXAM2.EXE walk; emitted here after
	//AI room->examine() because the rect overlaps no inventory-examine or
	//AI room-POI rect (verified), so the reordering is behavior-identical.
	if (state.gameID == 2) {
		GameState2 &gs2 = static_cast<GameState2 &>(state);
		if (gs2.map == 2 && x > 300 && x < 330 && y > 50 && y < 60) {
			r.special = kExSpecialMapPrint;
			return;
		}
	}

	//AI No entry matched: per-game fallback reply (game 1 examine.exe default;
	//AI game 2 EXAM2.EXE default, extracted this session).
	if (state.gameID == 1)
		r.reply = kExamineFallback;
	else
		r.reply = kExamineFallback2;
}

void Command::runGo(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;

	//AI Room-specific exits first. Implemented by the current room's class go()
	//AI method (rooms.cpp for game 1, rooms2.cpp for game 2).
	if (room && room->go(x, y, r))
		return;

	//AI Game-2 fallback, extracted from the LASTHALF.EXE go handler tail
	//AI (lm 0xab6f-0xac4d): a click outside both the view screen
	//AI (x 10-290, y 20-180) and the exit box (x 300-440, y 120-220) gets the
	//AI boundary message; inside, the reply depends on the torch state - an
	//AI unlit torch (1=pending draw, 2=shown) means darkness, so the player
	//AI must feel around in the exit box; otherwise the exit-map hint.
	//AI Strict bounds as in the original, same comparison style as the
	//AI game-1 tail below.
	if (state.gameID == 2) {
		GameState2 &gs2 = static_cast<GameState2 &>(state);
		bool inView = x > 10 && x < 290 && y > 20 && y < 180;
		bool inExitBox = x > 300 && x < 440 && y > 120 && y < 220;
		if (!inView && !inExitBox) {
			r.message = kGoMsgBounds2;
			return;
		}
		r.message = (gs2.torch == 1 || gs2.torch == 2) ? kGoMsgFeelExits2 : kGoMsgExitMap2;
		return;
	}
	// LH1 Fallback
	else {
		if (y > 120 && y < 210 && x < 450 && x > 300) {
			r.message = kGoMsgReposition;
			return;
		}
		if ((y > 1 && x > 280) || (y > 180 && x < 280 && x > 1)) {
			r.message = kGoMsgBounds;
			return;
		}
		r.message = kGoMsgExitMap;
	}
}

void Command::runTake(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;

	//AI Game-2 global inventory-strip rule (take chain lm 0x7379): clicking
	//AI the inventory box with TAKE. Evaluated before the room rules;
	//AI inventory (x > 300) and room hotspots (x < 300) never overlap, so
	//AI the original's mid-chain position is irrelevant. Strict bounds as
	//AI in the original.
	if (state.gameID == 2 && x > 300 && x < 440 && y > 20 && y < 140) {
		r.message = kTakeMsgAlreadyHave2;
		return;
	}

	if (room && room->take(x, y, r))
		return;

	//AI Game-2 boundary (take chain tail lm 0x7eca-0x7ee0): clicks outside
	//AI the view screen (x 20-290, y 20-180; strict bounds as in the
	//AI original) get a dedicated message before the shared fallback.
	if (state.gameID == 2 && !(x > 20 && x < 290 && y > 20 && y < 180)) {
		r.message = kTakeMsgBounds2;
		return;
	}

	// No rule matched: original fallback, back
	// to the main loop (no turn increment).
	//AI Same text in both games (game 2: desc@DS:0x2f16, printed at lm 0x7f61),
	//AI so the gameID gate is gone.
	r.message = "You can't take that!";
}

// Global open rules: inventory
// panel hotspots — the box, the matchbox and the book. Evaluated before
// the room rules.
static bool openGlobal(GameState &state, int x, int y, CommandResult &r) {
	//AI Signature takes the GameState base; the game-1 field accesses below
	//AI downcast once here. Callers guard with state.gameID == 1 (runOpen),
	//AI so a GameState2 never reaches this.
	GameState1 &gs = static_cast<GameState1 &>(state);
	if (Common::Rect(325, 25, 355, 55).contains(x, y) && gs.box == 2) {
		r.message = "The box is locked!";
		return true;
	}
	if (Common::Rect(380, 25, 410, 55).contains(x, y) && gs.matches == 2) {
		gs.matches = 3;
		r.graphicsReload = true;
		return true;
	}
	if (Common::Rect(300, 80, 330, 110).contains(x, y) && gs.book == 2) {
		gs.book = 3;
		r.graphicsReload = true;
		return true;
	}
	return false;
}

void Command::runOpen(GameState &state, Room *room, int x, int y, CommandResult &r) {
	//AI Game-2 dispatch: openGlobal (game-1 field access) and the game-1
	//AI fallback text are skipped for game 2; game 2's open handler chain
	//AI (lm 0xac50+) is not yet extracted and no game-2 room overrides
	//AI open() yet.
	r.message = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;

	//AI Game-1 only: openGlobal downcasts to GameState1.
	if (state.gameID == 1 && openGlobal(state, x, y, r))
		return;

	if (room && room->open(x, y, r))
		return;

	// No rule matched: original fallback, back
	// to the main loop (no turn increment).
	//AI Game-1 fallback text only (see above).
	if (state.gameID == 1)
		r.message = "You can't open that!";
}

// Global close rules:
// inventory panel hotspots — the matchbox and the book. Evaluated
// before the room rules
static bool closeGlobal(GameState &state, int x, int y, CommandResult &r) {
	//AI Signature takes the GameState base; the game-1 field accesses below
	//AI downcast once here. Callers guard with state.gameID == 1 (runClose),
	//AI so a GameState2 never reaches this.
	GameState1 &gs = static_cast<GameState1 &>(state);
	// lm0xc83e
	if (Common::Rect(380, 25, 410, 55).contains(x, y) && gs.matches == 4) {
		gs.matches = 1;
		r.graphicsReload = true;
		return true;
	}
	// lm0xc89d
	if (Common::Rect(300, 80, 330, 110).contains(x, y) && gs.book == 4) {
		gs.book = 1;
		r.graphicsReload = true;
		return true;
	}
	return false;
}

void Command::runClose(GameState &state, Room *room, int x, int y, CommandResult &r) {
	//AI Game-2 dispatch: closeGlobal (game-1 field access) and the game-1
	//AI fallback text are skipped for game 2; game 2's close handler chain
	//AI (lm 0xb494+) is not yet extracted and no game-2 room overrides
	//AI close() yet.
	r.message = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;

	//AI Game-1 only: closeGlobal downcasts to GameState1.
	if (state.gameID == 1 && closeGlobal(state, x, y, r))
		return;

	if (room && room->close(x, y, r))
		return;

	// No rule matched: original fallback, back
	// to the main loop (no turn increment).
	//AI Game-1 fallback text only (see above).
	if (state.gameID == 1)
		r.message = "You can't close that!";
}

// Global hit rule: boundary check (the cursor is outside the view screen).
static bool hitGlobal(int x, int y, CommandResult &r) {
	// LH2 is 1,20,300,190 - everything else is the same so this deviation
	// is acceptable.
	if (!Common::Rect(1, 20, 300, 180).contains(x, y)) {
		r.message = "That command can only be used within the view screen.";
		return true;
	}
	return false;
}

void Command::runHit(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;

	if (hitGlobal(x, y, r))
		return;

	//AI Original engine: the message window is cleared before the room rules
	//AI run, even when the matching rule prints nothing. Preserved here for
	//AI completeness (re-indented into the game-1 guard).
	// Not in game 2 but we'll accept it
	r.clearMessage = true;

	if (room && room->hit(x, y, r))
		return;

	// No rule matched: original fallback, back
	// to the main loop (no turn increment).
	//AI Same text in both games (game 2: desc@DS:0x3fb2, printed at lm 0xd99c),
	//AI so the gameID gate is gone.
	r.message = "Nothing was damaged.";
}

// Original speak handler entry: the cursor must be inside
// the view screen — outside, the boundary message is shown and no
// sentence prompt follows. Returns true when the message was set.
bool Command::speakBoundary(int x, int y, CommandResult &r) {
	// lm0xe866
	if (!Common::Rect(1, 20, 300, 180).contains(x, y)) {
		r.message = "That command can only be used within the view screen.";
		return true;
	}
	return false;
}

// Silence check: an empty or single-space sentence is
// "(Silence is spoken.)" — evaluated before the room rules.
static bool speakGlobal(const Common::String &sentence, CommandResult &r) {
	if ((sentence.empty() || sentence == " ")) {
		r.message = "(Silence is spoken.)";
		return true;
	}
	return false;
}

void Command::runSpeak(GameState &state, Room *room, int x, int y, const Common::String &sentence, CommandResult &r) {
	r.message = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;

	//AI Game-1 only: the silence check and the fallback are game-1 texts;
	//AI game 2's speak handler (lm 0xcf81+) is not yet extracted and no
	//AI game-2 room overrides speak() yet.
	if (state.gameID == 1 && speakGlobal(sentence, r))
		return;

	if (room && room->speak(x, y, sentence, r))
		return;

	// No rule matched: original fallback, back
	// to the main loop (no turn increment).
	if (state.gameID == 1)
		r.message = "Your words go on un-noticed.";
}

// ----- operate command -----
// Two-phase command: phase 1 selects an inventory item by clicking its
// panel slot (selectedItem = item ID, prompt printed); phase 2 uses the
// selected item on a scene hotspot, another panel slot, or nothing. The
// selection persists across clicks while Operate stays armed.
// Scan order preserved from the original engine

// Item names by selectedItem ID 
static const char *const kOperateItemNames[19] = {
	nullptr,	// 0 = no item selected
	"AXE",
	"BOX",
	"KEY",
	"BOX OF MATCHES",
	"MATCH",
	"TOWEL",
	"DROPPER",
	"DROPPER WITH RED LIQUID",
	"DROPPER WITH GREEN LIQUID",
	"EMPTY WATER CAN",
	"FILLED WATER CAN",
	"SHOVEL",
	"GI-GI BLOSSOM",
	"BONE",
	"BOOK",
	"OPEN BOOK",
	"UNLIT CANDLE",
	"LIT CANDLE",
};

// Selection prompt per item
static const char *const kOperateSelectPrompt[19] = {
	nullptr,	// 0 = no item selected
	"Click on the object you wish to use the AXE on.",
	"Click on the object you wish to use the BOX on.",
	"Click on the object you wish to use the KEY on.",
	"Click on the object you wish to use the BOX OF MATCHES on.",
	"Click on the object you wish to use the MATCH on.",
	"Click on the object you wish to use the TOWEL on.",
	"Click on the object you wish to use the DROPPER on.",
	"Click on the object you wish to use the DROPPER WITH RED LIQUID on.",
	"Click on the object you wish to use the DROPPER WITH GREEN LIQUID on.",
	"Click on the object you wish to use the EMPTY WATER CAN on.",
	"Click on the object you wish to use the FILLED WATER CAN on.",
	"Click on the object you wish to use the SHOVEL on.",
	"Click on the object you wish to use the GI-GI BLOSSOM on.",
	"Click on the object you wish to use the BONE on.",
	"Click on the object you wish to use the BOOK on.",
	"Click on the object you wish to use the OPEN BOOK on.",
	"Click on the object you wish to use the UNLIT CANDLE on.",
	"Click on the object you wish to use the LIT CANDLE on.",
};

// Tail message per item 
static const char *const kOperateNothingHappened[19] = {
	nullptr,	// 0 = no item selected
	"Nothing happened when you used the AXE on that!",
	"Nothing happened when you used the BOX on that!",
	"Nothing happened when you used the KEY on that!",
	"Nothing happened when you used the BOX OF MATCHES on that!",
	"Nothing happened when you used the MATCH on that!",
	"Nothing happened when you used the TOWEL on that!",
	"Nothing happened when you used the DROPPER on that!",
	"Nothing happened when you used the DROPPER WITH RED LIQUID on that!",
	"Nothing happened when you used the DROPPER WITH GREEN LIQUID on that!",
	"Nothing happened when you used the EMPTY WATER CAN on that!",
	"Nothing happened when you used the FILLED WATER CAN on that!",
	"Nothing happened when you used the SHOVEL on that!",
	"Nothing happened when you used the GI-GI BLOSSOM on that!",
	"Nothing happened when you used the BONE on that!",
	"Nothing happened when you used the BOOK on that!",
	"Nothing happened when you used the OPEN BOOK on that!",
	"Nothing happened when you used the UNLIT CANDLE on that!",
	"Nothing happened when you used the LIT CANDLE on that!",
};

// Operate handler tail, reached when no rule matched.
// Prints the appropriate message.
static void operateTail(GameState &state, CommandResult &r) {
	//AI Signature takes the GameState base; the game-1 field accesses below
	//AI downcast once here. Reached only from runOperate's game-1 path
	//AI (guarded by state.gameID), so a GameState2 never reaches this.
	GameState1 &gs = static_cast<GameState1 &>(state);
	if (gs.selectedItem == 0) {
		r.message = "Nothing happened!";
		return;
	}
	const int id = gs.selectedItem;
	r.message = (id >= 1 && id <= 18) ? kOperateNothingHappened[id] : "Nothing happened!";
	gs.selectedItem = 0;
}

void Command::runOperate(GameState &state, Room *room, int x, int y, CommandResult &r) {
	r.message = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;

	//AI Game-2 dispatch: everything below the room-rules call accesses
	//AI GameState1 fields directly (selectedItem, dropper, wateringCan, the
	//AI carry check), so game 2 must not reach it. Game 2's operate handler
	//AI chain (lm 0xb84c+) is not yet extracted and no game-2 room overrides
	//AI operate() yet, so only the room rules run for game 2.
	if (state.gameID != 1) {
		if (room && room->operate(x, y, r))
			return;
		return;
	}

	//AI Game-1 path: this function accesses game-1 fields directly, so it
	//AI downcasts once here; its callees take the GameState base.
	GameState1 &gs = static_cast<GameState1 &>(state);

	// with a liquid dropper selected the original engine
	// clears the message window and prints "The dropper is empty."
	// then proceeds to the room rules
	if (gs.selectedItem == 8 || gs.selectedItem == 9)
		r.message = "The dropper is empty.";

	// Room rules: the current room's class operate() method
	if (room && room->operate(x, y, r))
		return;

	// spill rule: liquid dropper selected, no room rule matched —
	// the liquid is spent
	if (gs.selectedItem == 8 || gs.selectedItem == 9) {
		gs.dropper = 1;
		gs.selectedItem = 0;
		r.graphicsReload = true;
		return;
	}

	// spill rule: filled water can selected, no room rule
	// matched — the water is poured out
	if (gs.selectedItem == 11) {
		gs.wateringCan = 1;
		gs.selectedItem = 0;
		r.message = "The water can is empty.";
		r.graphicsReload = true;
		return;
	}

	// panel boundary: clicking outside the inventory panel jumps to the end
	if (!Common::Rect(300, 20, 450, 110).contains(x, y)) {
		operateTail(gs, r);
		return;
	}

	// carry check
	if (gs.axe == 0 && gs.key == 0 && gs.box == 0 &&
	    gs.matches == 0 && gs.wateringCan == 0 && gs.candle == 0 &&
	    gs.towel == 0 && gs.dropper == 0 && gs.shovel == 0 &&
	    gs.blossom == 0 && gs.bone == 0) {
		r.message = "You aren't carrying anything!";
		return;
	}

	// inventory item selection rules
	if (gs.selectedItem == 0) {
		if (Common::Rect(345, 45, 400, 70).contains(x, y) && gs.axe == 2) {
			gs.selectedItem = 1;
			r.message = kOperateSelectPrompt[1];
			return;
		}
		if (Common::Rect(325, 25, 350, 50).contains(x, y) && gs.box == 2) {
			gs.selectedItem = 2;
			r.message = kOperateSelectPrompt[2];
			return;
		}
		if (Common::Rect(315, 65, 325, 81).contains(x, y) && gs.key > 1) {
			gs.selectedItem = 3;
			r.message = kOperateSelectPrompt[3];
			return;
		}
		if (Common::Rect(380, 25, 410, 55).contains(x, y) && gs.matches == 2) {
			gs.selectedItem = 4;
			r.message = kOperateSelectPrompt[4];
			return;
		}
		if (Common::Rect(380, 25, 410, 55).contains(x, y) && gs.matches == 4) {
			gs.selectedItem = 5;
			r.message = kOperateSelectPrompt[5];
			return;
		}
		if (Common::Rect(325, 75, 350, 100).contains(x, y) && gs.candle == 2) {
			gs.selectedItem = 17;
			r.message = kOperateSelectPrompt[17];
			return;
		}
		if (Common::Rect(325, 75, 350, 100).contains(x, y) && gs.candle == 4) {
			gs.selectedItem = 18;
			r.message = kOperateSelectPrompt[18];
			return;
		}
		if (Common::Rect(390, 65, 425, 92).contains(x, y) && gs.towel == 2) {
			gs.selectedItem = 6;
			r.message = kOperateSelectPrompt[6];
			return;
		}
		if (Common::Rect(400, 91, 430, 110).contains(x, y) && gs.dropper == 2) {
			gs.selectedItem = 7;
			r.message = kOperateSelectPrompt[7];
			return;
		}
		if (Common::Rect(400, 91, 430, 110).contains(x, y) && gs.dropper == 4) {
			gs.selectedItem = 8;
			r.message = kOperateSelectPrompt[8];
			return;
		}
		if (Common::Rect(400, 91, 430, 110).contains(x, y) && gs.dropper == 6) {
			gs.selectedItem = 9;
			r.message = kOperateSelectPrompt[9];
			return;
		}
		if (Common::Rect(360, 80, 400, 100).contains(x, y) && gs.wateringCan == 2) {
			gs.selectedItem = 10;
			r.message = kOperateSelectPrompt[10];
			return;
		}
		if (Common::Rect(360, 80, 400, 100).contains(x, y) && gs.wateringCan == 4) {
			gs.selectedItem = 11;
			r.message = kOperateSelectPrompt[11];
			return;
		}
		if (Common::Rect(300, 88, 340, 110).contains(x, y) && gs.book == 2) {
			gs.selectedItem = 15;
			r.message = kOperateSelectPrompt[15];
			return;
		}
		if (Common::Rect(300, 88, 340, 110).contains(x, y) && gs.book == 4) {
			gs.selectedItem = 16;
			r.message = kOperateSelectPrompt[16];
			return;
		}
		if (Common::Rect(430, 20, 450, 40).contains(x, y) && gs.bone == 2) {
			gs.selectedItem = 14;
			r.message = kOperateSelectPrompt[14];
			return;
		}
		if (Common::Rect(420, 25, 450, 100).contains(x, y) && gs.shovel == 2) {
			gs.selectedItem = 12;
			r.message = kOperateSelectPrompt[12];
			return;
		}
		if (Common::Rect(300, 20, 320, 40).contains(x, y) && gs.blossom == 2) {
			gs.selectedItem = 13;
			r.message = kOperateSelectPrompt[13];
			return;
		}
	}

	// item-on-item rules
	if (gs.selectedItem == 1 && Common::Rect(330, 25, 350, 50).contains(x, y)) {
		r.message = "The axe didn't damage the box.";
		gs.selectedItem = 0;
		return;
	}
	if (gs.selectedItem == 3 && Common::Rect(325, 25, 350, 50).contains(x, y)) {
		r.message = "The key doesn't unlock the box.";
		gs.selectedItem = 0;
		return;
	}
	if (gs.selectedItem == 4 && Common::Rect(325, 75, 350, 90).contains(x, y)) {
		r.message = "The box does nothing to the candle.";
		gs.selectedItem = 0;
		return;
	}
	if (gs.selectedItem == 5 && Common::Rect(325, 75, 350, 100).contains(x, y)) {
		r.message = "The match lights the candle.";
		gs.selectedItem = 0;
		gs.candle = 3;
		r.incrementTurn = true;
		return;
	}

	// no rule matched
	operateTail(gs, r);
}

} // End of namespace Lasthalf
