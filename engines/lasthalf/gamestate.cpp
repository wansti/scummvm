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

#include "lasthalf/gamestate.h"

#include "common/util.h"
#include "common/serializer.h"

namespace Lasthalf {

	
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
	&GameState1::examineInvFlag,	
};

static const int kNumGameVars = 73;

void GameState1::reset() {
	for (int i = 0; i < kNumGameVars; i++)
		this->*kGameVarPtrs[i] = 0;
}

// Savegame serialization
void GameState1::saveLoad(Common::Serializer &ser) {
	for (int i = 0; i < kNumGameVars; i++)
		ser.syncAsSint32LE(this->*kGameVarPtrs[i]);
}

// ----- inventory slot table -----

// AXE (id 1) — GameState1::axe
static const GameState1::InventorySlotState kAxeStates[] = {
	{ 2, "AXE.PIX", 343, 50 },
};

// KEY (id 3) — GameState1::key
static const GameState1::InventorySlotState kKeyStates[] = {
	{ 2, "KEY.PIX", 320, 70 },
};

// BOX (id 2) — GameState1::box
static const GameState1::InventorySlotState kBoxStates[] = {
	{ 2, "BOX.PIX", 330, 30 },
};

// MBOX (id 4) — GameState1::matches
static const GameState1::InventorySlotState kMatchesStates[] = {
	{ 2, "MBOX.PIX", 385, 30 },
	{ 4, "MBOXOPEN.PIX", 385, 31 },
};

// CAN (id 10) — GameState1::wateringCan
static const GameState1::InventorySlotState kWateringCanStates[] = {
	{ 2, "CAN.PIX", 359, 85 },
	{ 4, "FILLCAN.PIX", 359, 85 },
};

// CANDLE (id 5) — GameState1::candle
static const GameState1::InventorySlotState kCandleStates[] = {
	{ 2, "CANDLE.PIX", 340, 80 },
	{ 4, "LITCAN.PIX", 340, 80 },
};

// TOWEL (id 6) — GameState1::towel
static const GameState1::InventorySlotState kTowelStates[] = {
	{ 2, "TOWEL2.PIX", 394, 71 },
};

// DROPPER (id 7) — GameState1::dropper
static const GameState1::InventorySlotState kDropperStates[] = {
	{ 2, "DROP.PIX", 420, 100 },
	{ 4, "DROPRED.PIX", 420, 100 },
	{ 6, "DROPGRN.PIX", 420, 100 },
};

// POD (id 13) — GameState1::blossom
static const GameState1::InventorySlotState kBlossomStates[] = {
	{ 2, "POD.PIX", 310, 30 },
};

// SHOVEL (id 12) — GameState1::shovel
static const GameState1::InventorySlotState kShovelStates[] = {
	{ 2, "SHOVEL.PIX", 411, 30 },
};

// BOOK (id 15) — GameState1::book
static const GameState1::InventorySlotState kBookStates[] = {
	{ 2, "BKCLOSE.PIX", 305, 96 },
	{ 4, "BKOPEN.PIX", 305, 96 },
};

// BONE (id 14) — GameState1::bone
static const GameState1::InventorySlotState kBoneStates[] = {
	{ 2, "BONE.PIX", 435, 25 },
};

// FIXME: Kinda ugly
const GameState1::InventorySlot GameState1::kInventorySlots[] = {
	{ &GameState1::axe, ARRAYSIZE(kAxeStates), kAxeStates },  // AXE
	{ &GameState1::key, ARRAYSIZE(kKeyStates), kKeyStates },  // KEY
	{ &GameState1::box, ARRAYSIZE(kBoxStates), kBoxStates },  // BOX
	{ &GameState1::matches, ARRAYSIZE(kMatchesStates), kMatchesStates },  // MBOX
	{ &GameState1::wateringCan, ARRAYSIZE(kWateringCanStates), kWateringCanStates },  // CAN
	{ &GameState1::candle, ARRAYSIZE(kCandleStates), kCandleStates },  // CANDLE
	{ &GameState1::towel, ARRAYSIZE(kTowelStates), kTowelStates },  // TOWEL
	{ &GameState1::dropper, ARRAYSIZE(kDropperStates), kDropperStates },  // DROPPER
	{ &GameState1::blossom, ARRAYSIZE(kBlossomStates), kBlossomStates },  // POD
	{ &GameState1::shovel, ARRAYSIZE(kShovelStates), kShovelStates },  // SHOVEL
	{ &GameState1::book, ARRAYSIZE(kBookStates), kBookStates },  // BOOK
	{ &GameState1::bone, ARRAYSIZE(kBoneStates), kBoneStates },  // BONE
};
const int GameState1::kNumInventorySlots = ARRAYSIZE(GameState1::kInventorySlots);

} // End of namespace Lasthalf
