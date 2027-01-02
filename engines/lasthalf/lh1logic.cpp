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

#include "lasthalf/lh1logic.h"

#include "common/rect.h"

#include "lasthalf/room.h"

namespace Lasthalf {

//AI ----- game-1 string constants (moved from command.cpp/lasthalf.cpp) -----

//AI messages for reading the book (moved from Command)
const char *const LH1Logic::kBookReaderPages[4] = {
	"BOOKMARK 1 (pg. 78): Red of liquid, heat of flame. Give a drop to become quite  tame.",
	"BOOKMARK 2 (pg. 121): Blossom green of sweet Gi-Gi. Add to red and heat up      thee.",
	"BOOKMARK 3 (pg. 158): Give a drop to girl soon dead. Blossom drop will raise herhead.",
	"BOOKMARK 4 (pg. 249): Secret lab just over there. Right behind the case of bare."
};

//AI Access-code dialog texts (moved from Command)
const char LH1Logic::kAccessCodePrompt[] = "Enter Access Code: ";

//AI Game-1 ending letter text (moved from LasthalfEngine::
//AI renderEndingScreen; game 2's ending lives in ENDP2.EXE and is not
//AI yet implemented).
const char *const LH1Logic::kEndingLines[11] = {
	"The girl opens the locked box",
	"and reads the letter inside:",
	"I leave to you my fortune and home",
	"for the life you saved and",
	"your very own. Although it's alot,",
	"alot indeed. If you wish to",
	"spend it, I suggest you leave!",
	"",
	"The girl looks in horror as the plank",
	"vanishes! She quickly grabs your hand",
	"and pulls you through a stone doorway..."
};

//AI ----- game-1 global command rules (moved from command.cpp) -----

//AI Game-1 global open rules: inventory panel hotspots — the box, the
//AI matchbox and the book. Evaluated before the room rules. (Moved from
//AI Command::openGlobal; takes the state explicitly like the other
//AI file-local helpers.)
static bool openGlobal1(LH1State &gs, int x, int y, CommandResult &r) {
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

//AI Game-1 global close rules: inventory panel hotspots — the matchbox
//AI and the book. Evaluated before the room rules. (Moved from
//AI Command::closeGlobal.)
static bool closeGlobal1(LH1State &gs, int x, int y, CommandResult &r) {
	//AI lm0xc83e
	if (Common::Rect(380, 25, 410, 55).contains(x, y) && gs.matches == 4) {
		gs.matches = 1;
		r.graphicsReload = true;
		return true;
	}
	//AI lm0xc89d
	if (Common::Rect(300, 80, 330, 110).contains(x, y) && gs.book == 4) {
		gs.book = 1;
		r.graphicsReload = true;
		return true;
	}
	return false;
}

//AI ----- command handlers -----

void LH1Logic::runGo(Room *room, int x, int y, CommandResult &r) {
	//AI Room-specific exits first (shared position in the original
	//AI dispatcher: room rules run before the handler fallbacks).
	if (room && room->go(x, y, r))
		return;

	//AI LH1 fallback (moved from Command::runGo's else branch).
	if (y > 120 && y < 210 && x < 450 && x > 300) {
		r.message = "Reposition the cursor inside the exit box.";  //AI was kGoMsgReposition
		return;
	}
	if ((y > 1 && x > 280) || (y > 180 && x < 280 && x > 1)) {
		r.message = "That command can only be used within the view screen or exit box.";  //AI was kGoMsgBounds
		return;
	}
	r.message = "Refer to the exit map for all possible exits.";  //AI was kGoMsgExitMap
}

void LH1Logic::runOpen(Room *room, int x, int y, CommandResult &r) {
	//AI Game-1 path (moved from Command::runOpen): global rules, room
	//AI rules, fallback. The fallback text is identical in both games
	//AI (game 2: desc@DS:0x3348) and stays an inline literal here and in
	//AI LH2Logic::runOpen.
	if (openGlobal1(_gs, x, y, r))
		return;

	if (room && room->open(x, y, r))
		return;

	//AI No rule matched: original fallback, back to the main loop (no turn
	//AI increment).
	r.message = "You can't open that!";
}

void LH1Logic::runClose(Room *room, int x, int y, CommandResult &r) {
	//AI Game-1 path (moved from Command::runClose): global rules, room
	//AI rules, fallback.
	if (closeGlobal1(_gs, x, y, r))
		return;

	if (room && room->close(x, y, r))
		return;

	//AI No rule matched: original fallback, back to the main loop (no turn
	//AI increment). Game-1 only: game 2's close chain (lm 0xb494+) is not
	//AI yet extracted and has no fallback yet (see LH2Logic::runClose).
	r.message = "You can't close that!";
}

void LH1Logic::runSpeak(Room *room, int x, int y, const Common::String &sentence, CommandResult &r) {
	//AI Game-1 path (moved from Command::runSpeak): room rules, fallback.
	//AI The silence check (speakGlobal) stays in Command::runSpeak as it
	//AI is shared by both games.
	if (room && room->speak(x, y, sentence, r))
		return;

	//AI No rule matched: original fallback, back to the main loop (no turn
	//AI increment). Game-1 path only: game 2's generic fallback (same text)
	//AI is emitted inside LH2Logic::runSpeak's chain.
	r.message = "Your words go on un-noticed.";
}

//AI ----- operate command (game-1 path, moved from command.cpp) -----
//AI Two-phase command: phase 1 selects an inventory item by clicking its
//AI panel slot (selectedItem = item ID, prompt printed); phase 2 uses the
//AI selected item on a scene hotspot, another panel slot, or nothing. The
//AI selection persists across clicks while Operate stays armed.

//AI Item names by selectedItem ID (moved from command.cpp)
static const char *const kOperateItemNames[19] = {
	nullptr,	//AI 0 = no item selected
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

//AI Selection prompt per item (moved from command.cpp)
static const char *const kOperateSelectPrompt[19] = {
	nullptr,	//AI 0 = no item selected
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

//AI Tail message per item (moved from command.cpp)
static const char *const kOperateNothingHappened[19] = {
	nullptr,	//AI 0 = no item selected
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

//AI Operate handler tail, reached when no rule matched (moved from
//AI Command::operateTail). Prints the appropriate message.
static void operateTail1(LH1State &gs, CommandResult &r) {
	if (gs.selectedItem == 0) {
		r.message = "Nothing happened!";
		return;
	}
	const int id = gs.selectedItem;
	r.message = (id >= 1 && id <= 18) ? kOperateNothingHappened[id] : "Nothing happened!";
	gs.selectedItem = 0;
}

void LH1Logic::runOperate(Room *room, int x, int y, CommandResult &r) {
	//AI Game-1 operate path, moved verbatim from Command::runOperate (the
	//AI gameID dispatch and downcast now live in the Command dispatcher;
	//AI _gs is the class-wide state reference).
	LH1State &gs = _gs;

	//AI with a liquid dropper selected the original engine
	//AI clears the message window and prints "The dropper is empty."
	//AI then proceeds to the room rules
	if (gs.selectedItem == 8 || gs.selectedItem == 9)
		r.message = "The dropper is empty.";

	// Room rules: the current room's class operate() method
	if (room && room->operate(x, y, r))
		return;

	// spill rule: liquid dropper selected, no room rule matched — the liquid is spent
	if (gs.selectedItem == 8 || gs.selectedItem == 9) {
		gs.dropper = 1;
		gs.selectedItem = 0;
		r.graphicsReload = true;
		return;
	}

	// spill rule: filled water can selected, no room rule matched — the water is poured out
	if (gs.selectedItem == 11) {
		gs.wateringCan = 1;
		gs.selectedItem = 0;
		r.message = "The water can is empty.";
		r.graphicsReload = true;
		return;
	}

	// panel boundary: clicking outside the inventory panel jumps to the end
	if (!Common::Rect(300, 20, 450, 110).contains(x, y)) {
		operateTail1(gs, r);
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
	operateTail1(gs, r);
}

// ----- engine helpers -----

void LH1Logic::advanceAnimCounter() {
	// advance the animation ticker
	if (++_gs.animCounter == 200)
		_gs.animCounter = 1;
}

void LH1Logic::advanceSlideCounter() {
	// advance the matchbox slide animation
	if (++_gs.slideCounter == 100)
		_gs.slideCounter = 1;
}

bool LH1Logic::isReadingBook() const {
	return _gs.bookPage >= 0;
}

void LH1Logic::startBookReader() {
	_gs.bookPage = 0;
}

Common::String LH1Logic::bookReaderKey(char ascii) {
	// handle key input when reading the book
	// t for turn, q for quit
	if (ascii == 't' || ascii == 'T') {
		if (_gs.bookPage < 3) {
			_gs.bookPage++;
			Common::String msg = bookPageMessage();
			if (_gs.bookPage == 3)
				//last page: leave reading mode (after building the message)
				_gs.bookPage = -1;
			return msg;
		}
	} else if (ascii == 'q' || ascii == 'Q') {
		_gs.bookPage = -1;
	}
	return Common::String();
}

Common::String LH1Logic::bookPageMessage() const {
	// create current book page message
	Common::String msg = kBookReaderPages[_gs.bookPage];
	if (_gs.bookPage < 3) {
		msg += "\n";
		msg += "Press T to turn to the next bookmark or Q to stop reading the book.";  //AI was kBookReaderPrompt
	}
	return msg;
}

Common::String LH1Logic::accessCodeResult(const Common::String &code) const {
	//Deviation from original engine: "Access Denied" printed in new line
	if (code == "EVARG" || code == "evarg")  //AI was kAccessCodeUpper; kAccessCodeLower
		return Common::String("Potions spoil, mixtures leak. Save the girl or futures bleak. "
			"Girl so far and")
			+ "\n" + "yet so near, say these words to go over there: HABACAS OJECA MISTO.";
		//AI was kAccessCodeSuccessLine1; kAccessCodeSuccessLine2
	return Common::String(kAccessCodePrompt) + code + "\n" + "Access Denied!";  //AI was kAccessCodeDenied
}

//AI Moved from LasthalfEngine::runTimedEvents (LH1Logic/LH2Logic cleanup).
//AI Game-1 only by construction: LH1Logic is bound to the LH1State and the
//AI engine call site sits in applyPostAction's game-1 path (which returns
//AI early for gameID() != 1).
LH1Logic::TimedEventsResult LH1Logic::runTimedEvents() {
	TimedEventsResult res;

	// Girl disappears from closet after discovery
	if (_gs.girlClosetFlag == 1) {
		_gs.girlClosetFlag = 0;
		_gs.girlState = 2;
	}
	if (_gs.currentRoom == 43 && _gs.girlState == 1)
		_gs.girlClosetFlag = 1;

	// Turn 40 - Scream, girl disappears from bathroom
	if (_gs.turnCounter == 40 && _gs.currentRoom != 63) {
		//AI Message and voice request go to the engine (purity rule); it
		//AI shows/plays them after this call returns. The order change vs
		//AI the old inline showMessage/playLH1Sound is unobservable:
		//AI showMessage only sets _message/_needRedraw and no state read
		//AI here depends on them.
		res.message = "You hear a loud scream in the distance.";  //AI was kMsgScream
		res.screamVoice = true;
		_gs.girlState = 1;
		_gs.bedroomSelect = 0;
	}
	// Turn 100 - girl appears on the slab
	if (_gs.turnCounter == 100)
		_gs.girlState = 2;
	// Turn 1000 — entering room 72 now results in death.
	if (_gs.turnCounter == 1000)
		_gs.girlState = 3;
	// Turn 150 - the dog appears; room 4's exit branches on dog.
	if (_gs.turnCounter == 150) {
		res.message = "You can hear a barking dog in the distance.";  //AI was kMsgBarkingDog
		_gs.dog = 1;
	}
	// twins occupy their bedroom up to turn 100
	_gs.twins = (_gs.turnCounter <= 100) ? 1 : 0;
	// increment studySelect (opening the secret lab, quirk of the original engine)
	if (_gs.studySelect == 1) {
		_gs.studySelect = 2;
		res.reenterHub = true;
	}
	// the fed dog disappears after 5 turns
	if (_gs.dog == 2)
		_gs.dogFedCounter += 1;
	if (_gs.dogFedCounter == 5)
		_gs.dog = 0;

	return res;
}

} // End of namespace Lasthalf
