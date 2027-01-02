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

#ifndef LASTHALF_LH1STATE_H
#define LASTHALF_LH1STATE_H

#include "lasthalf/gamestate.h"

namespace Lasthalf {

//AI LH1State moved out of gamestate.h into this header (implementation
//AI in lh1state.cpp) so gamestate.h holds only the shared GameState
//AI base, mirroring the lh2state.h/cpp layout. Class content unchanged
//AI apart from the file-reference comments.

/**
 * LH1State — all mutable game state of "The Last Half of Darkness"
 * (gameID 1), held as instance members. Also manages the inventory.
 * Derives from the common GameState base, which holds the shared fields
 * (gameID, currentRoom, cursorX, cursorY).
 */
class LH1State : public GameState {
public:
	//AI The ctor also fills the examine boundary-check rects (game 1's
	//AI examine.exe has one; game 2's EXAM2.EXE has none, so LH2State
	//AI leaves them empty). The message text lives in command.cpp.
	LH1State() : GameState(1) {
		examineViewRect = Common::Rect(1, 20, 300, 180);
		examineInvRect = Common::Rect(300, 2, 450, 110);
	}

	// ----- Flow / identity -----
	//AI turnCounter (and its incrementTurn helper) hoisted to the GameState
	//AI base (gamestate.h) - both games have one (user request). Game 1's
	//AI timed events at turns 40/100/150/1000 read it in lh1logic.cpp.
	int32 scoreCount = 0;	// score counter = number of dollar bills drawn
	int32 commandMode = 0;	// command mode: 0=examine, 1=load game, 2=computer access-code dialog (set by the room-49 operate rule)

	//AI ----- Book reader (room 32 laboratory book) -----
	//AI Moved from LasthalfEngine::_bookPage. -1 = not reading (sentinel),
	//AI 0..3 = current page. Initial value is -1, so reset() restores -1
	//AI after zeroing the variable table.
	int32 bookPage = -1;

	// ----- Doors and passages -----
	// For doors: 0=closed, Opening sets 1, drawing function increments to 2.
	// Sprite drawing checks for >1 - this is a quirk of the original engine,
	// does not really make sense here but it's kept to mirror original behaviour.
	int32 doorFront = 0;	        // room 1 (Porch) front door
	int32 doorEntranceHall = 0;	// room 2 (Entrance Hall) door
	int32 door40FrontL = 0;	// room 40 animal-head door
	int32 door40BackL = 0;	// room 40 bedroom door
	int32 door40BackR = 0;	// room 40 third door
	int32 door40FrontR = 0;	// room 40 padlocked door
	int32 door14Right = 0;	// room 14 termite-infested door
	int32 door14Back = 0;	// room 14 tarnished-hinges door
	int32 doorGarden = 0;	// garden door
	int32 doorGuestHouse = 0; // room 19 (Guest House) door
	int32 doorAttic = 0;	// room 8 (Attic) door
	int32 coffinLid = 0;	// room 69 (nice!) coffin lid (not nice)
	int32 bedroomSelect = 0;	// switches bedroom 42 (0) vs 43 (1) behind room40 door
	int32 bathroomSelect = 0;	// selects bathroom 44 (0) vs 45 (1)
	int32 studySelect = 0;	// selects study 32 (0/1) vs 33 (2) behind the room14 door

	// ----- Characters -----
	int32 girlState = 0;	        // girl state:
	   								// 0=alive in room 63
	  								// 1=screamed (turn 40; appears in the room 43 closet)
									// 2=dead on the slab (turn 100; room 72)
									// 3=tardy (turn 1000; entering room 72 -> death)
									// 4=saved (green liquid)
	int32 magicWordsSpoken = 0;	// magic words spoken in room 72: 1=spoken
	int32 girlSaved = 0;			// green liquid administered: 1=saved
	int32 dog = 0;				// dog state: 0=none, 1=barking, 2=fed
	int32 caretaker = 0;			// caretaker state: 0=digging, else gone
	int32 caretakerBeheaded = 0;	// room 21 caretaker: 0=alive, 1=beheaded
	int32 caretakerSpeakCounter = 0;	// speak-attempt counter caretaker (1="Huh? Speak up!", 2="What? I can't hear a word you said.")
	int32 twins = 0;				// room 16 twins: 1=present, 0=gone

	// ----- Inventory items (slot state machine: 0=not picked up, 1=taken, 2=in inventory; 3/5=pending, 4/6=variant) -----
	int32 axe = 0;
	int32 box = 0;
	int32 key = 0;	// 3=used
	int32 matches = 0;	// 3=open-pending, 4=open
	int32 candle = 0;	// 2=in inventory unlit, 3=lit-pending, 4=lit
	int32 towel = 0;
	int32 dropper = 0;	// 2=empty, 3=red-pending, 4=red liquid, 5=green-pending, 6=green liquid
	int32 wateringCan = 0;	// 2=in inventory empty, 3=filled-pending, 4=full
	int32 book = 0;	// 2=in inventory closed, 3=open-pending, 4=open
	int32 bone = 0;
	int32 shovel = 0;
	int32 blossom = 0;
	int32 inventoryChanged = 0;	// score trigger flag, set by scoring actions

	// ----- Room features and puzzle state -----
	int32 room39PlatterCover = 0;	// room 39 serving platter cover: 0=on, 1=off (ghost event), 2=ghost event stage 2
	int32 room35KeyVisible = 0;	// room 35: 1=key visible in the open cabinet (take requires ==1; taking clears it and sets kitchenCabinets=2, key=1)
	int32 room46DrawerA = 0;	// room 46 drawer A (box drawer): 0=closed, !=0=open
	int32 room46DrawerB = 0;	// room 46 drawer B: 0=closed, !=0=open (empty)
	int32 room35WaterValve = 0;	// room 35 water valve: 0=off, 1=on
	int32 room44Valve = 0;	// rooms 44/45 water valve: 0=off, 1=on
	int32 room63Valve = 0;	// rooms 63/76 water valve: 0=off, 1=on
	int32 room35Cabinets = 0;	// room 35 cabinet state: 1=key visible, 2=cab1 open, 3=cab2 open, 4=cab1 closed, 5=cab2 closed
	int32 room52Drawer1 = 0;	// room 52 dresser drawer 1: 0=closed, 1=open, 3=closed (after an open/close cycle)
	int32 room52Drawer2 = 0;	// room 52 dresser drawer 2: 0=closed, 1=open, 3=closed; opening requires room52Drawer3==0
	int32 room52Drawer3 = 0;	// room 52 dresser drawer 3: 0=closed, 1=open, 3=closed; opening requires room52Drawer2==0
	int32 room71Panel = 0;	// room 71 wall panel: 0=hidden, 1=secret passage revealed
	int32 room49Candle = 0;	// room 49 candle: 0=unlit, 1=lit
	int32 room52PlantWatered = 0;	// room 52 plant (1=watered)
	int32 room52Plant = 0;	// room 52 plant: 0=almost dead, 1=blooming
	int32 room52Painting = 0;	// room 52 painting: 0=unmoved, 1=moved
	int32 room49Ttube = 0;	// room 49 testtube: 0=red liquid, 1=green liquid
	int32 room34Fire = 0;	// room 34 fireplace: 0=unlit, 1=lit
	int32 room55Grave = 0;	// room 55 grave: 0=closed, 1=open grave, 2=box opened
	int32 room46Mirror = 0;	// room 46 mirror: 0=intact, 1=cracked
	int32 room49Trap = 0;	// room 49 file cabinet trap: 1=sprung
	int32 selectedItem = 0;	// inventory item selected for Operate (item ID, 0=none):
								// 1=axe, 2=box, 3=key, 5=matches, 6=towel, 7/8/9=dropper empty/red/green,
								// 10/11=water can empty/full, 12=shovel, 14=bone, 15/16=book closed/open,
								// 17/18=candle unlit/lit

	// ----- Counters and loop variables -----
	int32 animCounter = 0;	// main-loop animation frame counter, incremented once per main-loop iteration
	int32 slideCounter = 0;	// room-60 matchbox slide counter
	int32 plantGrowCounter = 0;	// watered plant growth counter
	int32 dogFedCounter = 0;	// dog eating counter
	int32 delayCounter = 0;	// loop/delay counter
	int32 hitLoopCounter = 0;	// hit-handler loop counter

	int32 girlClosetFlag = 0;	// state of body in the closet

	// ----- examine-specific variables -----
	int32 fileCabinetExamine = 0;	// file cabinet state
	//AI examineInvFlag moved up to the GameState base (gamestate.h) so the
	//AI shared examine walk can read it; the kGameVarPtrs entry in
	//AI lh1state.cpp follows via a casted member pointer.

	//AI ----- inventory slot table -----
	//AI The slot structs live in the GameState base (gamestate.h) so one
	//AI drawInventory() serves both games; this class only supplies its
	//AI table through the virtual accessors.
	static const InventorySlot kInventorySlots[];

	const InventorySlot *inventorySlots() const override;
	int numInventorySlots() const override;

	//AI New game: zero all variables (kGameVarPtrs table in lh1state.cpp;
	//AI the shared base-class fields are included via casted entries)
	void reset() override;

	//AI Savegame serialization for ScummVM framework
	void saveLoad(Common::Serializer &ser) override;

};

} // End of namespace Lasthalf

#endif // LASTHALF_LH1STATE_H
