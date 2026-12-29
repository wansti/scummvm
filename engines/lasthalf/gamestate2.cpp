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

#include "lasthalf/gamestate2.h"

#include "common/util.h"
#include "common/serializer.h"

namespace Lasthalf {

//AI Pointer-to-member table over all game-2 variables, used by reset() and
//AI saveLoad() - same mechanism as game 1's gamestate.cpp. Entries for the
//AI fields hoisted to the GameState base (currentRoom/cursorX/cursorY)
//AI downcast the member pointer explicitly.
static int32 GameState2::*const kGame2VarPtrs[] = {
	static_cast<int32 GameState2::*>(&GameState::currentRoom),	//AI hoisted to the GameState base
	static_cast<int32 GameState2::*>(&GameState::cursorX),	//AI hoisted to the GameState base
	static_cast<int32 GameState2::*>(&GameState::cursorY),	//AI hoisted to the GameState base
	&GameState2::backgroundGroup,
	&GameState2::door90,
	&GameState2::door90b,
	&GameState2::door92Left,
	&GameState2::door92Right,
	&GameState2::door94Fridge,
	&GameState2::beggarDoor,
	&GameState2::girlState,
	&GameState2::girlPresent,
	&GameState2::room3Wall,
	&GameState2::ring,
	&GameState2::dogHead,
	&GameState2::dogEventStage,
	&GameState2::axeFellow,
	&GameState2::book,
	&GameState2::keyColor,
	&GameState2::boltCutters,
	&GameState2::torch,
	&GameState2::stake,
	&GameState2::flute,
	&GameState2::rum,
	&GameState2::coconut,
	&GameState2::map,
	&GameState2::v1954,
	&GameState2::coffin,
	&GameState2::sacrificeStand,
	&GameState2::room0Effect,
	&GameState2::passageFlag,
	&GameState2::group6Flag,
	&GameState2::room54DescSkip,
	&GameState2::trapEvent,
};

void GameState2::reset() {
	for (int i = 0; i < ARRAYSIZE(kGame2VarPtrs); i++)
		this->*kGame2VarPtrs[i] = 0;
}

//AI Savegame serialization
void GameState2::saveLoad(Common::Serializer &ser) {
	for (int i = 0; i < ARRAYSIZE(kGame2VarPtrs); i++)
		ser.syncAsSint32LE(this->*kGame2VarPtrs[i]);
}

//AI ----- inventory slot table -----
//AI Machine-extracted from LASTHALF.EXE (addresses in gamestate2.h). The
//AI original vars are MBF floats; they are stored here as int32 with the
//AI same odd=pending / even=settled state machine as game 1. Draw positions
//AI are screen pixels, top-left corner. Slot order follows the original
//AI savegame-load redraw order (lm 0xe67b-0xeb21).

//AI Red key — keyColor (DS:0x1902): 1=pending draw, 2=shown
static const GameState::InventorySlotState kKeyColorStates[] = {
	{ 2, "RED.PIX", 310, 25 },
};

//AI Book — book (DS:0x18aa): 1/3/5 = pending draws of the 2/4/6 sprites
static const GameState::InventorySlotState kBook2States[] = {
	{ 2, "BOOK.PIX", 343, 50 },
	{ 4, "BOOKOPN.PIX", 343, 50 },
	{ 6, "BOOKDOL.PIX", 343, 50 },
};

//AI Ring — ring (DS:0x18d6): 1=pending draw, 2=shown
static const GameState::InventorySlotState kRingStates[] = {
	{ 2, "RING.PIX", 400, 30 },
};

//AI Map — map (DS:0x18ee): 1=pending draw, 2=shown
static const GameState::InventorySlotState kMapStates[] = {
	{ 2, "MAP.PIX", 305, 50 },
};

//AI Bag girl — girlState (DS:0x18f2). NO pending quirk: states 1/2 are set
//AI explicitly by game events with one-shot draws (take handler lm 0x73fc,
//AI cmd8 handler lm 0xbef1); states 3/4 are examine-only and state 5 draws
//AI nothing in the original, hence pendingQuirk=false and maxState=2.
static const GameState::InventorySlotState kBagGirlStates[] = {
	{ 1, "BAGGIRL.PIX", 405, 55 },
	{ 2, "BAGGIRL2.PIX", 405, 52 },
};

//AI Bolt cutters — boltCutters (DS:0x18ea): 1=pending draw, 2=shown
static const GameState::InventorySlotState kBoltCuttersStates[] = {
	{ 2, "CUTTERS.PIX", 320, 90 },
};

//AI Torch — torch (DS:0x197c): 1/3 = pending draws of the 2/4 sprites
static const GameState::InventorySlotState kTorchStates[] = {
	{ 2, "TORCH.PIX", 350, 85 },
	{ 4, "TORCHLIT.PIX", 350, 85 },
};

//AI Coconut — coconut (DS:0x1970): 1/3/5 = pending draws of the 2/4/6 sprites
static const GameState::InventorySlotState kCoconutStates[] = {
	{ 2, "COCO1.PIX", 370, 65 },
	{ 4, "COCO2.PIX", 370, 65 },
	{ 6, "COCO3.PIX", 370, 65 },
};

//AI Stake — stake (DS:0x1960): 1=pending draw, 2=shown
static const GameState::InventorySlotState kStakeStates[] = {
	{ 2, "STAKE.PIX", 400, 25 },
};

//AI Rum bottle — rum (DS:0x1974): 1/3 = pending draws of the 2/4 sprites
static const GameState::InventorySlotState kRumStates[] = {
	{ 2, "BOTTLE2.PIX", 330, 62 },
	{ 4, "BOTTLE2O.PIX", 330, 62 },
};

//AI Flute — flute (DS:0x195c): 1=pending draw, 2=shown
static const GameState::InventorySlotState kFluteStates[] = {
	{ 2, "FLUTE.PIX", 310, 62 },
};

//AI Girl — girlPresent (DS:0x1978): 1=pending draw, 2=shown
static const GameState::InventorySlotState kGirlPresentStates[] = {
	{ 2, "GIRLSIT.PIX", 400, 50 },
};

const GameState::InventorySlot GameState2::kInventorySlots[] = {
	{ static_cast<int32 GameState::*>(&GameState2::keyColor), ARRAYSIZE(kKeyColorStates), kKeyColorStates },
	{ static_cast<int32 GameState::*>(&GameState2::book), ARRAYSIZE(kBook2States), kBook2States },
	{ static_cast<int32 GameState::*>(&GameState2::ring), ARRAYSIZE(kRingStates), kRingStates },
	{ static_cast<int32 GameState::*>(&GameState2::map), ARRAYSIZE(kMapStates), kMapStates },
	{ static_cast<int32 GameState::*>(&GameState2::girlState), ARRAYSIZE(kBagGirlStates), kBagGirlStates, false, 2 },
	{ static_cast<int32 GameState::*>(&GameState2::boltCutters), ARRAYSIZE(kBoltCuttersStates), kBoltCuttersStates },
	{ static_cast<int32 GameState::*>(&GameState2::torch), ARRAYSIZE(kTorchStates), kTorchStates },
	{ static_cast<int32 GameState::*>(&GameState2::coconut), ARRAYSIZE(kCoconutStates), kCoconutStates },
	{ static_cast<int32 GameState::*>(&GameState2::stake), ARRAYSIZE(kStakeStates), kStakeStates },
	{ static_cast<int32 GameState::*>(&GameState2::rum), ARRAYSIZE(kRumStates), kRumStates },
	{ static_cast<int32 GameState::*>(&GameState2::flute), ARRAYSIZE(kFluteStates), kFluteStates },
	{ static_cast<int32 GameState::*>(&GameState2::girlPresent), ARRAYSIZE(kGirlPresentStates), kGirlPresentStates },
};

//AI Virtual accessors for the shared LasthalfEngine::drawInventory().
const GameState::InventorySlot *GameState2::inventorySlots() const {
	return kInventorySlots;
}

int GameState2::numInventorySlots() const {
	return ARRAYSIZE(kInventorySlots);
}

} // End of namespace Lasthalf
