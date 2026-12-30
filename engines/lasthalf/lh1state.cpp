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

#include "lasthalf/lh1state.h"

#include "common/util.h"
#include "common/serializer.h"

namespace Lasthalf {
//AI Implementation moved verbatim from gamestate.cpp, which held only
//AI LH1State code (the GameState base has no out-of-line members),
//AI so gamestate.cpp was removed and module.mk now builds lh1state.o.


	
//AI Pointer-to-member table over all game-1 variables, used by reset() and
//AI saveLoad(). Entries for the fields hoisted to the GameState base
//AI (currentRoom/cursorX/cursorY) downcast the member pointer explicitly.
static int32 LH1State::*const kGameVarPtrs[] = {
	static_cast<int32 LH1State::*>(&GameState::currentRoom),	//AI hoisted to the GameState base
	static_cast<int32 LH1State::*>(&GameState::cursorX),	//AI hoisted to the GameState base
	static_cast<int32 LH1State::*>(&GameState::cursorY),	//AI hoisted to the GameState base
	&LH1State::turnCounter,	
	&LH1State::scoreCount,	
	&LH1State::commandMode,	
	&LH1State::doorFront,	
	&LH1State::doorEntranceHall,	
	&LH1State::door40FrontL,	
	&LH1State::door40BackL,	
	&LH1State::door40BackR,	
	&LH1State::door40FrontR,	
	&LH1State::door14Right,	
	&LH1State::door14Back,	
	&LH1State::doorGarden,	
	&LH1State::doorGuestHouse,	
	&LH1State::doorAttic,	
	&LH1State::coffinLid,	
	&LH1State::bedroomSelect,	
	&LH1State::bathroomSelect,	
	&LH1State::studySelect,	
	&LH1State::girlState,	
	&LH1State::magicWordsSpoken,	
	&LH1State::girlSaved,	
	&LH1State::dog,	
	&LH1State::caretaker,	
	&LH1State::caretakerBeheaded,	
	&LH1State::caretakerSpeakCounter,	
	&LH1State::twins,	
	&LH1State::axe,	
	&LH1State::box,	
	&LH1State::key,	
	&LH1State::matches,	
	&LH1State::candle,	
	&LH1State::towel,	
	&LH1State::dropper,	
	&LH1State::wateringCan,	
	&LH1State::book,	
	&LH1State::bone,	
	&LH1State::shovel,	
	&LH1State::blossom,	
	&LH1State::inventoryChanged,	
	&LH1State::room39PlatterCover,	
	&LH1State::room35KeyVisible,	
	&LH1State::room46DrawerA,	
	&LH1State::room46DrawerB,	
	&LH1State::room35WaterValve,	
	&LH1State::room44Valve,	
	&LH1State::room63Valve,	
	&LH1State::room35Cabinets,	
	&LH1State::room52Drawer1,	
	&LH1State::room52Drawer2,	
	&LH1State::room52Drawer3,	
	&LH1State::room71Panel,	
	&LH1State::room49Candle,	
	&LH1State::room52PlantWatered,	
	&LH1State::room52Plant,	
	&LH1State::room52Painting,	
	&LH1State::room49Ttube,	
	&LH1State::room34Fire,	
	&LH1State::room55Grave,	
	&LH1State::room46Mirror,	
	&LH1State::room49Trap,	
	&LH1State::selectedItem,	
	&LH1State::animCounter,	
	&LH1State::slideCounter,	
	&LH1State::plantGrowCounter,	
	&LH1State::dogFedCounter,	
	&LH1State::delayCounter,	
	&LH1State::hitLoopCounter,	
	&LH1State::girlClosetFlag,	
	&LH1State::fileCabinetExamine,	
	static_cast<int32 LH1State::*>(&GameState::examineInvFlag),	//AI hoisted to the GameState base
	//AI bookPage moved here from LasthalfEngine::_bookPage; serialized
	//AI with the table like every other LH1State variable.
	&LH1State::bookPage,	
};

//AI 74 entries: bookPage joined the table (moved from LasthalfEngine).
static const int kNumGameVars = 74;

void LH1State::reset() {
	for (int i = 0; i < kNumGameVars; i++)
		this->*kGameVarPtrs[i] = 0;
	//AI bookPage's sentinel is -1 (not reading), not 0 — restore it after
	//AI the table zeroing (field moved from LasthalfEngine::_bookPage).
	bookPage = -1;
}

// Savegame serialization
void LH1State::saveLoad(Common::Serializer &ser) {
	for (int i = 0; i < kNumGameVars; i++)
		ser.syncAsSint32LE(this->*kGameVarPtrs[i]);
}

// ----- inventory slot table -----
//AI Examine rects/replies below are the hardcoded if-chain of the original
//AI examine.exe (previously in command.cpp's examineGlobal), moved into the
//AI slot data so one shared walk serves both games. Rect convention matches
//AI the old hardcoded Common::Rect(l, t, r, b) calls exactly.

//AI AXE (id 1) — LH1State::axe
static const GameState::InventorySlotState kAxeStates[] = {
	//AI examine.exe chain entry 1: sits OUTSIDE the examineInvFlag guard in
	//AI the original, hence the slot's examineAlways flag (see kInventorySlots).
	{ 2, "AXE.PIX", 343, 50, Common::Rect(345, 45, 400, 70), "This axe is made from the finest steel." },
};

//AI KEY (id 3) — LH1State::key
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

//AI BOX (id 2) — LH1State::box
static const GameState::InventorySlotState kBoxStates[] = {
	{ 2, "BOX.PIX", 330, 30, Common::Rect(325, 25, 350, 50), "The box is locked." },
};

//AI MBOX (id 4) — LH1State::matches
static const GameState::InventorySlotState kMatchesStates[] = {
	{ 2, "MBOX.PIX", 385, 30, Common::Rect(380, 25, 420, 55), "The box of matches is closed." },
	{ 4, "MBOXOPEN.PIX", 385, 31, Common::Rect(380, 25, 420, 55), "The box of matches is open." },
};

//AI CAN (id 10) — LH1State::wateringCan
//AI no examine entry in the original
static const GameState::InventorySlotState kWateringCanStates[] = {
	{ 2, "CAN.PIX", 359, 85 },
	{ 4, "FILLCAN.PIX", 359, 85 },
};

//AI CANDLE (id 5) — LH1State::candle
//AI no examine entry in the original
static const GameState::InventorySlotState kCandleStates[] = {
	{ 2, "CANDLE.PIX", 340, 80 },
	{ 4, "LITCAN.PIX", 340, 80 },
};

//AI TOWEL (id 6) — LH1State::towel
static const GameState::InventorySlotState kTowelStates[] = {
	{ 2, "TOWEL2.PIX", 394, 71, Common::Rect(390, 70, 420, 100), "This is a fluffy white towel." },
};

//AI DROPPER (id 7) — LH1State::dropper
static const GameState::InventorySlotState kDropperStates[] = {
	{ 2, "DROP.PIX", 420, 100, Common::Rect(405, 100, 430, 110), "The dropper is empty." },
	{ 4, "DROPRED.PIX", 420, 100, Common::Rect(405, 100, 430, 110), "The dropper is filled with a red liquid." },
	{ 6, "DROPGRN.PIX", 420, 100, Common::Rect(405, 100, 430, 110), "The dropper is filled with a green liquid." },
};

//AI POD (id 13) — LH1State::blossom
static const GameState::InventorySlotState kBlossomStates[] = {
	{ 2, "POD.PIX", 310, 30, Common::Rect(300, 20, 600, 40), "This is the rare Gi-Gi blossom." },
};

//AI SHOVEL (id 12) — LH1State::shovel
static const GameState::InventorySlotState kShovelStates[] = {
	{ 2, "SHOVEL.PIX", 411, 30, Common::Rect(405, 25, 450, 100), "The shovel is covered with fresh dirt." },
};

//AI BOOK (id 15) — LH1State::book
static const GameState::InventorySlotState kBookStates[] = {
	{ 2, "BKCLOSE.PIX", 305, 96, Common::Rect(300, 80, 330, 110), "The outside of this book looks real old." },
	{ 4, "BKOPEN.PIX", 305, 96, Common::Rect(300, 80, 600, 110), "The book contains many spells, and hocas pocas nonsense. The second paragraph   from the bottom contains some sort of riddle.\n\nCode for girl you must save, mirror image of the GRAVE." },
};

//AI BONE (id 14) — LH1State::bone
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
const GameState::InventorySlot LH1State::kInventorySlots[] = {
	{ static_cast<int32 GameState::*>(&LH1State::axe), ARRAYSIZE(kAxeStates), kAxeStates, true, 0, true, 0 },  //AI AXE - examineAlways: outside the examineInvFlag guard in the original
	{ static_cast<int32 GameState::*>(&LH1State::key), ARRAYSIZE(kKeyStates), kKeyStates, true, 0, false, 2 },  //AI KEY
	{ static_cast<int32 GameState::*>(&LH1State::box), ARRAYSIZE(kBoxStates), kBoxStates, true, 0, false, 1 },  //AI BOX
	{ static_cast<int32 GameState::*>(&LH1State::matches), ARRAYSIZE(kMatchesStates), kMatchesStates, true, 0, false, 3 },  //AI MBOX
	{ static_cast<int32 GameState::*>(&LH1State::wateringCan), ARRAYSIZE(kWateringCanStates), kWateringCanStates, true, 0, false, 10 },  //AI CAN
	{ static_cast<int32 GameState::*>(&LH1State::candle), ARRAYSIZE(kCandleStates), kCandleStates, true, 0, false, 11 },  //AI CANDLE
	{ static_cast<int32 GameState::*>(&LH1State::towel), ARRAYSIZE(kTowelStates), kTowelStates, true, 0, false, 4 },  //AI TOWEL
	{ static_cast<int32 GameState::*>(&LH1State::dropper), ARRAYSIZE(kDropperStates), kDropperStates, true, 0, false, 5 },  //AI DROPPER
	{ static_cast<int32 GameState::*>(&LH1State::blossom), ARRAYSIZE(kBlossomStates), kBlossomStates, true, 0, false, 9 },  //AI POD
	{ static_cast<int32 GameState::*>(&LH1State::shovel), ARRAYSIZE(kShovelStates), kShovelStates, true, 0, false, 7 },  //AI SHOVEL
	{ static_cast<int32 GameState::*>(&LH1State::book), ARRAYSIZE(kBookStates), kBookStates, true, 0, false, 8 },  //AI BOOK
	{ static_cast<int32 GameState::*>(&LH1State::bone), ARRAYSIZE(kBoneStates), kBoneStates, true, 0, false, 6 },  //AI BONE
};

//AI Virtual accessors for the shared LasthalfEngine::drawInventory().
const GameState::InventorySlot *LH1State::inventorySlots() const {
	return kInventorySlots;
}

int LH1State::numInventorySlots() const {
	return ARRAYSIZE(kInventorySlots);
}

} // End of namespace Lasthalf
