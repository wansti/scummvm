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

#include "lasthalf/gamestate1.h"

#include "common/util.h"
#include "common/serializer.h"

namespace Lasthalf {
//AI Implementation moved verbatim from gamestate.cpp, which held only
//AI GameState1 code (the GameState base has no out-of-line members),
//AI so gamestate.cpp was removed and module.mk now builds gamestate1.o.


	
//AI Pointer-to-member table over all game-1 variables, used by reset() and
//AI saveLoad(). Entries for the fields hoisted to the GameState base
//AI (currentRoom/cursorX/cursorY) downcast the member pointer explicitly.
static int32 GameState1::*const kGameVarPtrs[] = {
	static_cast<int32 GameState1::*>(&GameState::currentRoom),	//AI hoisted to the GameState base
	static_cast<int32 GameState1::*>(&GameState::cursorX),	//AI hoisted to the GameState base
	static_cast<int32 GameState1::*>(&GameState::cursorY),	//AI hoisted to the GameState base
	&GameState1::turnCounter,	
	&GameState1::scoreCount,	
	&GameState1::commandMode,	
	&GameState1::doorFront,	
	&GameState1::doorEntranceHall,	
	&GameState1::door40FrontL,	
	&GameState1::door40BackL,	
	&GameState1::door40BackR,	
	&GameState1::door40FrontR,	
	&GameState1::door14Right,	
	&GameState1::door14Back,	
	&GameState1::doorGarden,	
	&GameState1::doorGuestHouse,	
	&GameState1::doorAttic,	
	&GameState1::coffinLid,	
	&GameState1::bedroomSelect,	
	&GameState1::bathroomSelect,	
	&GameState1::studySelect,	
	&GameState1::girlState,	
	&GameState1::magicWordsSpoken,	
	&GameState1::girlSaved,	
	&GameState1::dog,	
	&GameState1::caretaker,	
	&GameState1::caretakerBeheaded,	
	&GameState1::caretakerSpeakCounter,	
	&GameState1::twins,	
	&GameState1::axe,	
	&GameState1::box,	
	&GameState1::key,	
	&GameState1::matches,	
	&GameState1::candle,	
	&GameState1::towel,	
	&GameState1::dropper,	
	&GameState1::wateringCan,	
	&GameState1::book,	
	&GameState1::bone,	
	&GameState1::shovel,	
	&GameState1::blossom,	
	&GameState1::inventoryChanged,	
	&GameState1::room39PlatterCover,	
	&GameState1::room35KeyVisible,	
	&GameState1::room46DrawerA,	
	&GameState1::room46DrawerB,	
	&GameState1::room35WaterValve,	
	&GameState1::room44Valve,	
	&GameState1::room63Valve,	
	&GameState1::room35Cabinets,	
	&GameState1::room52Drawer1,	
	&GameState1::room52Drawer2,	
	&GameState1::room52Drawer3,	
	&GameState1::room71Panel,	
	&GameState1::room49Candle,	
	&GameState1::room52PlantWatered,	
	&GameState1::room52Plant,	
	&GameState1::room52Painting,	
	&GameState1::room49Ttube,	
	&GameState1::room34Fire,	
	&GameState1::room55Grave,	
	&GameState1::room46Mirror,	
	&GameState1::room49Trap,	
	&GameState1::selectedItem,	
	&GameState1::animCounter,	
	&GameState1::slideCounter,	
	&GameState1::plantGrowCounter,	
	&GameState1::dogFedCounter,	
	&GameState1::delayCounter,	
	&GameState1::hitLoopCounter,	
	&GameState1::girlClosetFlag,	
	&GameState1::fileCabinetExamine,	
	static_cast<int32 GameState1::*>(&GameState::examineInvFlag),	//AI hoisted to the GameState base
	//AI bookPage moved here from LasthalfEngine::_bookPage; serialized
	//AI with the table like every other GameState1 variable.
	&GameState1::bookPage,	
};

//AI 74 entries: bookPage joined the table (moved from LasthalfEngine).
static const int kNumGameVars = 74;

void GameState1::reset() {
	for (int i = 0; i < kNumGameVars; i++)
		this->*kGameVarPtrs[i] = 0;
	//AI bookPage's sentinel is -1 (not reading), not 0 — restore it after
	//AI the table zeroing (field moved from LasthalfEngine::_bookPage).
	bookPage = -1;
}

// Savegame serialization
void GameState1::saveLoad(Common::Serializer &ser) {
	for (int i = 0; i < kNumGameVars; i++)
		ser.syncAsSint32LE(this->*kGameVarPtrs[i]);
}

// ----- inventory slot table -----
//AI Examine rects/replies below are the hardcoded if-chain of the original
//AI examine.exe (previously in command.cpp's examineGlobal), moved into the
//AI slot data so one shared walk serves both games. Rect convention matches
//AI the old hardcoded Common::Rect(l, t, r, b) calls exactly.

// AXE (id 1) — GameState1::axe
static const GameState::InventorySlotState kAxeStates[] = {
	//AI examine.exe chain entry 1: sits OUTSIDE the examineInvFlag guard in
	//AI the original, hence the slot's examineAlways flag (see kInventorySlots).
	{ 2, "AXE.PIX", 343, 50, Common::Rect(345, 45, 400, 70), "This axe is made from the finest steel." },
};

// KEY (id 3) — GameState1::key
static const GameState::InventorySlotState kKeyStates[] = {
	{ 2, "KEY.PIX", 320, 70, Common::Rect(315, 65, 325, 75), "The key is made of solid gold." },
	//AI Original guard is key > 1, so the used state 3 fires too. Reachable
	//AI domain is closed at 3 (engine only assigns 1 on take and 3 on use;
	//AI 2 comes from the draw promotion), so exact-match entries for 2 and 3
	//AI reproduce key > 1 exactly. Draw-neutral: same sprite/pos as the
	//AI best-fit state-2 entry, and the pending-quirk promotion
	//AI (best->state == cur+1) behaves identically for cur 1/2/3.
	{ 3, "KEY.PIX", 320, 70, Common::Rect(315, 65, 325, 75), "The key is made of solid gold." },
};

// BOX (id 2) — GameState1::box
static const GameState::InventorySlotState kBoxStates[] = {
	{ 2, "BOX.PIX", 330, 30, Common::Rect(325, 25, 350, 50), "The box is locked." },
};

// MBOX (id 4) — GameState1::matches
static const GameState::InventorySlotState kMatchesStates[] = {
	{ 2, "MBOX.PIX", 385, 30, Common::Rect(380, 25, 420, 55), "The box of matches is closed." },
	{ 4, "MBOXOPEN.PIX", 385, 31, Common::Rect(380, 25, 420, 55), "The box of matches is open." },
};

// CAN (id 10) — GameState1::wateringCan
//AI no examine entry in the original
static const GameState::InventorySlotState kWateringCanStates[] = {
	{ 2, "CAN.PIX", 359, 85 },
	{ 4, "FILLCAN.PIX", 359, 85 },
};

// CANDLE (id 5) — GameState1::candle
//AI no examine entry in the original
static const GameState::InventorySlotState kCandleStates[] = {
	{ 2, "CANDLE.PIX", 340, 80 },
	{ 4, "LITCAN.PIX", 340, 80 },
};

// TOWEL (id 6) — GameState1::towel
static const GameState::InventorySlotState kTowelStates[] = {
	{ 2, "TOWEL2.PIX", 394, 71, Common::Rect(390, 70, 420, 100), "This is a fluffy white towel." },
};

// DROPPER (id 7) — GameState1::dropper
static const GameState::InventorySlotState kDropperStates[] = {
	{ 2, "DROP.PIX", 420, 100, Common::Rect(405, 100, 430, 110), "The dropper is empty." },
	{ 4, "DROPRED.PIX", 420, 100, Common::Rect(405, 100, 430, 110), "The dropper is filled with a red liquid." },
	{ 6, "DROPGRN.PIX", 420, 100, Common::Rect(405, 100, 430, 110), "The dropper is filled with a green liquid." },
};

// POD (id 13) — GameState1::blossom
static const GameState::InventorySlotState kBlossomStates[] = {
	{ 2, "POD.PIX", 310, 30, Common::Rect(300, 20, 600, 40), "This is the rare Gi-Gi blossom." },
};

// SHOVEL (id 12) — GameState1::shovel
static const GameState::InventorySlotState kShovelStates[] = {
	{ 2, "SHOVEL.PIX", 411, 30, Common::Rect(405, 25, 450, 100), "The shovel is covered with fresh dirt." },
};

// BOOK (id 15) — GameState1::book
static const GameState::InventorySlotState kBookStates[] = {
	{ 2, "BKCLOSE.PIX", 305, 96, Common::Rect(300, 80, 330, 110), "The outside of this book looks real old." },
	{ 4, "BKOPEN.PIX", 305, 96, Common::Rect(300, 80, 600, 110), "The book contains many spells, and hocas pocas nonsense. The second paragraph   from the bottom contains some sort of riddle.\n\nCode for girl you must save, mirror image of the GRAVE." },
};

// BONE (id 14) — GameState1::bone
static const GameState::InventorySlotState kBoneStates[] = {
	{ 2, "BONE.PIX", 435, 25, Common::Rect(425, 20, 450, 35), "It's a bone!" },
};

// FIXME: Kinda ugly
//AI Slot var pointers are static_cast up to the GameState base member-pointer
//AI type (same pattern as kGameVarPtrs); all game-1 slots keep the default
//AI pendingQuirk=true / maxState=0, so drawInventory() behaviour is unchanged.
//AI Table order is the original DRAW order and is unchanged; the examine
//AI walk uses the explicit examineOrder values instead, which reproduce the
//AI original examine.exe chain order (axe, box, key, matches, towel, dropper,
//AI bone, shovel, book, blossom — verified pair-by-pair against every
//AI overlapping examine rect; wateringCan/candle have no examine entries).
//AI Slot ctor args: (var, numStates, states, pendingQuirk, maxState,
//AI examineAlways, examineOrder).
const GameState::InventorySlot GameState1::kInventorySlots[] = {
	{ static_cast<int32 GameState::*>(&GameState1::axe), ARRAYSIZE(kAxeStates), kAxeStates, true, 0, true, 0 },  //AI AXE - examineAlways: outside the examineInvFlag guard in the original
	{ static_cast<int32 GameState::*>(&GameState1::key), ARRAYSIZE(kKeyStates), kKeyStates, true, 0, false, 2 },  //AI KEY
	{ static_cast<int32 GameState::*>(&GameState1::box), ARRAYSIZE(kBoxStates), kBoxStates, true, 0, false, 1 },  //AI BOX
	{ static_cast<int32 GameState::*>(&GameState1::matches), ARRAYSIZE(kMatchesStates), kMatchesStates, true, 0, false, 3 },  //AI MBOX
	{ static_cast<int32 GameState::*>(&GameState1::wateringCan), ARRAYSIZE(kWateringCanStates), kWateringCanStates, true, 0, false, 10 },  //AI CAN
	{ static_cast<int32 GameState::*>(&GameState1::candle), ARRAYSIZE(kCandleStates), kCandleStates, true, 0, false, 11 },  //AI CANDLE
	{ static_cast<int32 GameState::*>(&GameState1::towel), ARRAYSIZE(kTowelStates), kTowelStates, true, 0, false, 4 },  //AI TOWEL
	{ static_cast<int32 GameState::*>(&GameState1::dropper), ARRAYSIZE(kDropperStates), kDropperStates, true, 0, false, 5 },  //AI DROPPER
	{ static_cast<int32 GameState::*>(&GameState1::blossom), ARRAYSIZE(kBlossomStates), kBlossomStates, true, 0, false, 9 },  //AI POD
	{ static_cast<int32 GameState::*>(&GameState1::shovel), ARRAYSIZE(kShovelStates), kShovelStates, true, 0, false, 7 },  //AI SHOVEL
	{ static_cast<int32 GameState::*>(&GameState1::book), ARRAYSIZE(kBookStates), kBookStates, true, 0, false, 8 },  //AI BOOK
	{ static_cast<int32 GameState::*>(&GameState1::bone), ARRAYSIZE(kBoneStates), kBoneStates, true, 0, false, 6 },  //AI BONE
};

//AI Virtual accessors for the shared LasthalfEngine::drawInventory().
const GameState::InventorySlot *GameState1::inventorySlots() const {
	return kInventorySlots;
}

int GameState1::numInventorySlots() const {
	return ARRAYSIZE(kInventorySlots);
}

} // End of namespace Lasthalf
