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

#include "lasthalf/lh2state.h"

#include "common/util.h"
#include "common/serializer.h"

namespace Lasthalf {

//AI Pointer-to-member table over all game-2 variables, used by reset() and
//AI saveLoad() - same mechanism as game 1's gamestate.cpp. Entries for the
//AI fields hoisted to the GameState base (currentRoom/cursorX/cursorY)
//AI downcast the member pointer explicitly.
static int32 LH2State::*const kGame2VarPtrs[] = {
	static_cast<int32 LH2State::*>(&GameState::currentRoom),	//AI hoisted to the GameState base
	static_cast<int32 LH2State::*>(&GameState::cursorX),	//AI hoisted to the GameState base
	static_cast<int32 LH2State::*>(&GameState::cursorY),	//AI hoisted to the GameState base
	&LH2State::backgroundGroup,
	&LH2State::door90,
	&LH2State::door90b,
	&LH2State::door92Left,
	&LH2State::door92Right,
	&LH2State::door94Fridge,
	&LH2State::beggarDoor,
	&LH2State::girlState,
	&LH2State::girlPresent,
	&LH2State::room3Wall,
	&LH2State::ring,
	&LH2State::dogHead,
	&LH2State::dogEventStage,
	&LH2State::axeFellow,
	&LH2State::book,
	&LH2State::keyColor,
	&LH2State::boltCutters,
	&LH2State::torch,
	&LH2State::stake,
	&LH2State::flute,
	&LH2State::rum,
	&LH2State::coconut,
	&LH2State::map,
	//AI &LH2State::v1954 (DS:0x1954 CHAIN-return code) removed with the
	//AI v1954 removal (user decision: BJ.EXE/EXAM2.EXE implemented inline,
	//AI nothing read the variable). The save stream shrinks by 4 bytes;
	//AI kSaveVersion bump still pending per user instruction.
	&LH2State::coffin,
	&LH2State::sacrificeStand,
	&LH2State::turnCounter,	//AI DS:0x18fa (renamed from room0Effect with the speak extraction)
	&LH2State::passageFlag,
	&LH2State::group6Flag,
	&LH2State::room54DescSkip,
	&LH2State::trapEvent,
	&LH2State::money,	//AI added with the blackjack wire-in (DS:0x18de)
	&LH2State::bjVisited,	//AI added with the blackjack wire-in (DS:0x18da)
	&LH2State::womanEvent,	//AI added with the take-command extraction (DS:0x2b82)
	&LH2State::kitchenSwitch,	//AI added with the hit-command extraction (DS:0x2662)
	&LH2State::ghostX,	//AI added with the hit-command extraction (DS:0x2756)
	&LH2State::ghostY,	//AI added with the hit-command extraction (DS:0x275a)
	&LH2State::madamTimazSpoken,	//AI added with the speak extraction (DS:0x3aa2)
	&LH2State::room52RingEvent,	//AI added with the speak extraction (DS:0x2b96)
	&LH2State::bookPageNumber,	//AI added with the speak extraction (DS:0x18ce)
	//AI roll62/roll72 (DS:0x2b7e/0x2b7a) removed from the table with the
	//AI LH2Animation extraction: they moved into LH2Animation (written and
	//AI read inline within advanceFrames every pass, so serializing them
	//AI was pointless). The save stream shrinks by 8 bytes; kSaveVersion
	//AI bump still pending per user instruction.
	&LH2State::creaturePointing,	//AI engine-side addition (room-52 CREAT2.PIX overlay, no DS var)
	&LH2State::hole3Visible,	//AI engine-side addition (room-3 HOLE3.PIX overlay, no DS var)
	&LH2State::zombieVisible,	//AI engine-side addition (rooms 22/25 ZOMBIE3.PIX overlay, no DS var)
	&LH2State::woman1Visible,	//AI engine-side addition (room-62 WOMAN1.PIX overlay, no DS var)
	&LH2State::beggarDoorErased,	//AI engine-side addition (room-49 open-handler door erase, no DS var)
	&LH2State::selectedItem,	//AI added with the operate extraction (DS:0x26ac)
	&LH2State::selectedNameIdx,	//AI added with the operate extraction (model of name var DS:0x3854)
};

void LH2State::reset() {
	for (int i = 0; i < ARRAYSIZE(kGame2VarPtrs); i++)
		this->*kGame2VarPtrs[i] = 0;

	//AI mapPrintResponse is deliberately NOT in kGame2VarPtrs (user request:
	//AI it must not be serialized), so reset() zeroes it explicitly -
	//AI "remember the answer until reset" without savefile preservation.
	mapPrintResponse = 0;

	//AI Magic book page stays 0 here (zeroed by the loop above): the
	//AI original draws it only at new-game init after the title keypress
	//AI (lm 0x09c8-0x09e4), not at program load - measured live: the page
	//AI var reads 0.0 at the title screen. LasthalfEngine::startNewGame()
	//AI calls drawBookPage() for game 2; both the fresh start and the
	//AI death restart go through it, like the original's init.
	//AI rndSeed is deliberately NOT reset here: the original's RND seed is
	//AI runtime state that persists across death restarts within one
	//AI program run, so each new game draws the NEXT LCG value.
}

//AI Magic book page draw - mirrors the original new-game init
//AI (LASTHALF.EXE lm 0x09c8-0x09e4): bx=&1.0; RND; FAC *= 500.0 (DS:0x1e80);
//AI INT(); FAC += 1.0; store to DS:0x18ce. RND itself is the BASCOM 5.60
//AI runtime's 24-bit LCG (BRUN20.EXE int 3d fn 51 handler, file 0xb0df):
//AI seed = (seed * 0x000343FD + 0x001A9EC3) mod 2^24, result = seed/2^24
//AI (the handler's MBF result builder at file 0xb255 is exact for 24-bit
//AI inputs - verified by hand-decoding the normalization).
int32 LH2State::drawBookPage() {
	return drawRoll(500);
}

//AI Generalized RND roll - mirrors the original's INT(RND(1) * n) + 1
//AI sequences (book page n=500 lm 0x09c8-0x09e4; room-62/72 variant rolls
//AI n=20 lm 0x56a8-0x56c4 / 0x55b8-0x55dc): one LCG step, then
//AI INT(rnd * n) with rnd = rndSeed / 2^24 exactly, i.e.
//AI floor(rndSeed * n / 2^24); 64-bit math avoids overflow.
int32 LH2State::drawRoll(int32 n) {
	rndSeed = (rndSeed * kRndMultiplier + kRndIncrement) & 0xFFFFFF;
	return (int32)(((uint64)rndSeed * (uint32)n) >> 24) + 1;
}

//AI The dedicated animation roll (drawAnimRoll) moved to LH2Animation
//AI (lh2animation.cpp) with the animation extraction.

//AI Savegame serialization
void LH2State::saveLoad(Common::Serializer &ser) {
	for (int i = 0; i < ARRAYSIZE(kGame2VarPtrs); i++)
		ser.syncAsSint32LE(this->*kGame2VarPtrs[i]);
}

//AI Death-restart preservation: fields the original's "play again" Y branch
//AI (lm 0xdba6-0xdd01) does not reset, saved/restored around
//AI LasthalfEngine::startNewGame() so they persist across deaths like the
//AI original. backgroundGroup (DS:0x1998) is also absent from the original's
//AI list but is re-set by the room loader on entry, so it is not preserved.
void LH2State::saveDeathPreserved(LH2DeathPreserved &p) const {
	p.door90 = door90;
	p.sacrificeStand = sacrificeStand;
	p.passageFlag = passageFlag;
	p.room54DescSkip = room54DescSkip;
	p.kitchenSwitch = kitchenSwitch;
	p.ghostX = ghostX;
	p.ghostY = ghostY;
	p.madamTimazSpoken = madamTimazSpoken;
	p.roll62 = anim.roll62;
	p.roll72 = anim.roll72;
	p.selectedItem = selectedItem;
	p.selectedNameIdx = selectedNameIdx;
}

void LH2State::restoreDeathPreserved(const LH2DeathPreserved &p) {
	door90 = p.door90;
	sacrificeStand = p.sacrificeStand;
	passageFlag = p.passageFlag;
	room54DescSkip = p.room54DescSkip;
	kitchenSwitch = p.kitchenSwitch;
	ghostX = p.ghostX;
	ghostY = p.ghostY;
	madamTimazSpoken = p.madamTimazSpoken;
	anim.roll62 = p.roll62;
	anim.roll72 = p.roll72;
	selectedItem = p.selectedItem;
	selectedNameIdx = p.selectedNameIdx;
}

//AI ----- inventory slot table -----
//AI Machine-extracted from LASTHALF.EXE (addresses in lh2state.h). The
//AI original vars are MBF floats; they are stored here as int32 with the
//AI same odd=pending / even=settled state machine as game 1. Draw positions
//AI are screen pixels, top-left corner. Slot order follows the original
//AI savegame-load redraw order (lm 0xe67b-0xeb21).

//AI Red key — keyColor (DS:0x1902): 1=pending draw, 2=shown
//AI Examine (EXAM2.EXE lm 0x27e4): guard is keyColor == 1 || == 2, so both
//AI states carry the reply. The state-1 entry is draw-neutral (the pending
//AI quirk draws the state-2 sprite for cur==1 either way, and the promotion
//AI best->state == cur+1 still fires).
static const GameState::InventorySlotState kKeyColorStates[] = {
	{ 1, "RED.PIX", 310, 25, Common::Rect(300, 20, 350, 35), "This key is red." },
	{ 2, "RED.PIX", 310, 25, Common::Rect(300, 20, 350, 35), "This key is red." },
};

//AI Book — book (DS:0x18aa): 1/3/5 = pending draws of the 2/4/6 sprites
//AI Examine: EXAM2.EXE lm 0x2847/0x28aa/0x290d (states 2/4/6)
static const GameState::InventorySlotState kBook2States[] = {
	{ 2, "BOOK.PIX", 343, 50, Common::Rect(340, 30, 380, 60), "The outside of this book looks real old." },
	{ 4, "BOOKOPN.PIX", 343, 50, Common::Rect(340, 30, 380, 60), "This page reveals nothing very special." },
	{ 6, "BOOKDOL.PIX", 343, 50, Common::Rect(340, 30, 380, 60), "This page reveals some money." },
};

//AI Ring — ring (DS:0x18d6): 1=pending draw, 2=shown
//AI Examine: EXAM2.EXE lm 0x2970
static const GameState::InventorySlotState kRingStates[] = {
	{ 2, "RING.PIX", 400, 30, Common::Rect(400, 25, 420, 55), "This ring looks like it may be worth a fortune." },
};

//AI Map — map (DS:0x18ee): 1=pending draw, 2=shown
//AI no examine entry in EXAM2.EXE: clicking the shown map (map==2) with
//AI EXAMINE opens the printer dialog instead (LASTHALF.EXE lm 0x710a-0x715b
//AI -> lm 0xeef8, wired in runExamine as kExSpecialMapPrint)
static const GameState::InventorySlotState kMapStates[] = {
	{ 2, "MAP.PIX", 305, 50 },
};

//AI Bag girl — girlState (DS:0x18f2). NO pending quirk: states 1/2 are set
//AI explicitly by game events with one-shot draws (take handler lm 0x73fc,
//AI cmd8 handler lm 0xbef1); states 3/4 are examine-only and state 5 draws
//AI nothing in the original, hence pendingQuirk=false and maxState=2.
//AI Examine: EXAM2.EXE lm 0x2e4c fires for states 1-4 ("little girl"),
//AI lm 0x2dbf for state 5 with the secondary guard girlPresent != 0
//AI ("It's a girl."). The state 3/4/5 entries are draw-inert: maxState=2
//AI makes drawInventory skip those states entirely, so their pix/pos values
//AI (copied from state 2) are never used.
static const GameState::InventorySlotState kBagGirlStates[] = {
	{ 1, "BAGGIRL.PIX", 405, 55, Common::Rect(400, 50, 430, 100), "It is a little girl. She looks about 8 years old." },
	{ 2, "BAGGIRL2.PIX", 405, 52, Common::Rect(400, 50, 430, 100), "It is a little girl. She looks about 8 years old." },
	{ 3, "BAGGIRL2.PIX", 405, 52, Common::Rect(400, 50, 430, 100), "It is a little girl. She looks about 8 years old." },
	{ 4, "BAGGIRL2.PIX", 405, 52, Common::Rect(400, 50, 430, 100), "It is a little girl. She looks about 8 years old." },
	{ 5, "BAGGIRL2.PIX", 405, 52, Common::Rect(400, 50, 430, 100), "It's a girl.", static_cast<int32 GameState::*>(&LH2State::girlPresent) },
};

//AI Bolt cutters — boltCutters (DS:0x18ea): 1=pending draw, 2=shown
//AI Examine: EXAM2.EXE lm 0x29d3
static const GameState::InventorySlotState kBoltCuttersStates[] = {
	{ 2, "CUTTERS.PIX", 320, 90, Common::Rect(320, 80, 330, 100), "These bolt cutters look very strong." },
};

//AI Torch — torch (DS:0x197c): 1/3 = pending draws of the 2/4 sprites
//AI Examine: EXAM2.EXE lm 0x2a36/0x2a99 (states 2/4)
static const GameState::InventorySlotState kTorchStates[] = {
	{ 2, "TORCH.PIX", 350, 85, Common::Rect(340, 80, 365, 100), "This torch is not lit." },
	{ 4, "TORCHLIT.PIX", 350, 85, Common::Rect(340, 80, 365, 100), "This torch is lit." },
};

//AI Coconut — coconut (DS:0x1970): 1/3/5 = pending draws of the 2/4/6 sprites
//AI Examine: EXAM2.EXE lm 0x2c88/0x2ceb/0x2d4e (states 2/4/6)
static const GameState::InventorySlotState kCoconutStates[] = {
	{ 2, "COCO1.PIX", 370, 65, Common::Rect(370, 60, 400, 90), "Just an average coconut." },
	{ 4, "COCO2.PIX", 370, 65, Common::Rect(370, 60, 400, 90), "The coconut has been broken in half." },
	{ 6, "COCO3.PIX", 370, 65, Common::Rect(370, 60, 400, 90), "It's a tropical rum drink." },
};

//AI Stake — stake (DS:0x1960): 1=pending draw, 2=shown
//AI Examine: EXAM2.EXE lm 0x2afc
static const GameState::InventorySlotState kStakeStates[] = {
	{ 2, "STAKE.PIX", 400, 25, Common::Rect(400, 21, 440, 39), "This wooden stake looks very sharp." },
};

//AI Rum bottle — rum (DS:0x1974): 1/3 = pending draws of the 2/4 sprites
//AI Examine: EXAM2.EXE lm 0x2bc2/0x2c25 (states 2/4)
static const GameState::InventorySlotState kRumStates[] = {
	{ 2, "BOTTLE2.PIX", 330, 62, Common::Rect(330, 60, 350, 80), "The bottle of rum is closed." },
	{ 4, "BOTTLE2O.PIX", 330, 62, Common::Rect(330, 60, 350, 80), "The bottle of rum is open." },
};

//AI Flute — flute (DS:0x195c): 1=pending draw, 2=shown
//AI Examine: EXAM2.EXE lm 0x2b5f
static const GameState::InventorySlotState kFluteStates[] = {
	{ 2, "FLUTE.PIX", 310, 62, Common::Rect(305, 60, 320, 80), "This purple flute looks quite old." },
};

//AI Girl — girlPresent (DS:0x1978): 1=pending draw, 2=shown
//AI no examine entry of its own; it is the secondary guard var of the bag
//AI girl state-5 examine (EXAM2.EXE lm 0x2dbf)
static const GameState::InventorySlotState kGirlPresentStates[] = {
	{ 2, "GIRLSIT.PIX", 400, 50 },
};

//AI Slot ctor args default examineOrder to -1 (slot table position): verified
//AI to reproduce the EXAM2.EXE chain order for every overlapping examine
//AI rect pair — keyColor(0) before book(1), ring(2) before stake(8) and
//AI before bag girl(4) — so no explicit examineOrder values are needed here.
const GameState::InventorySlot LH2State::kInventorySlots[] = {
	{ static_cast<int32 GameState::*>(&LH2State::keyColor), ARRAYSIZE(kKeyColorStates), kKeyColorStates },
	{ static_cast<int32 GameState::*>(&LH2State::book), ARRAYSIZE(kBook2States), kBook2States },
	{ static_cast<int32 GameState::*>(&LH2State::ring), ARRAYSIZE(kRingStates), kRingStates },
	{ static_cast<int32 GameState::*>(&LH2State::map), ARRAYSIZE(kMapStates), kMapStates },
	{ static_cast<int32 GameState::*>(&LH2State::girlState), ARRAYSIZE(kBagGirlStates), kBagGirlStates, false, 2 },
	{ static_cast<int32 GameState::*>(&LH2State::boltCutters), ARRAYSIZE(kBoltCuttersStates), kBoltCuttersStates },
	{ static_cast<int32 GameState::*>(&LH2State::torch), ARRAYSIZE(kTorchStates), kTorchStates },
	{ static_cast<int32 GameState::*>(&LH2State::coconut), ARRAYSIZE(kCoconutStates), kCoconutStates },
	//AI maxState=2 (like the bag girl): the original panel routine
	//AI (lm 0x3d25-0x3d65) handles ONLY stake==1 (pending draw, promotes
	//AI to 2) and ==2 (shown); any other value draws nothing. The operate
	//AI stake rule (lm 0xc17a) sets stake=3 when the vampire is staked -
	//AI without this guard the generalized drawInventory model would
	//AI wrongly redraw STAKE.PIX for var=3 (visual=cur+1=4 falls back to
	//AI the state-2 entry).
	{ static_cast<int32 GameState::*>(&LH2State::stake), ARRAYSIZE(kStakeStates), kStakeStates, true, 2 },
	{ static_cast<int32 GameState::*>(&LH2State::rum), ARRAYSIZE(kRumStates), kRumStates },
	{ static_cast<int32 GameState::*>(&LH2State::flute), ARRAYSIZE(kFluteStates), kFluteStates },
	{ static_cast<int32 GameState::*>(&LH2State::girlPresent), ARRAYSIZE(kGirlPresentStates), kGirlPresentStates },
};

//AI Virtual accessors for the shared LasthalfEngine::drawInventory().
const GameState::InventorySlot *LH2State::inventorySlots() const {
	return kInventorySlots;
}

int LH2State::numInventorySlots() const {
	return ARRAYSIZE(kInventorySlots);
}

} // End of namespace Lasthalf
