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

#ifndef LASTHALF_GAMESTATE2_H
#define LASTHALF_GAMESTATE2_H

#include "common/scummsys.h"

#include "lasthalf/gamestate.h"

namespace Common { class Serializer; }

namespace Lasthalf {

//AI GameState2 - all mutable game state of "The Last Half of Darkness II"
//AI (gameID 2), held as instance members. Derives from the common GameState
//AI base (gamestate.h), which holds the shared fields (gameID, currentRoom,
//AI cursorX, cursorY) and the reset/saveLoad interface; this class adds the
//AI game-2-specific variables. GameState1 (game 1) is a sibling subclass, so
//AI same-named fields in the two games (book, girlState) never hide each
//AI other - the base declares neither.
//AI
//AI All variables were machine-extracted from the original LASTHALF.EXE and
//AI EXAM2.EXE (compiled from PART2.BAS); each field notes its fixed DS address
//AI in the original. The original initializes all of them to 0. Semantics
//AI marked "unknown" are observed uses only, not yet fully reverse engineered.
class GameState2 : public GameState {
public:
	//AI identity fixed via the base ctor: gameID = 2.
	GameState2() : GameState(2) {}

	//AI ----- Flow / identity -----
	//AI (gameID, currentRoom, cursorX, cursorY are inherited from GameState)
	int32 backgroundGroup = 0;	//AI DS:0x1998 - background group: drives description
	//AI variants and group-conditional sprite overlays. Observed values 0-8;
	//AI 8 is set only via the EXAM2.EXE beggar puzzle.

	//AI ----- Doors (0=closed, 1=open) -----
	int32 door90 = 0;	//AI DS:0x2822 - room 90 (beach house) door
	int32 door90b = 0;	//AI DS:0x1990 - room 90 second door var (distinct from
	//AI door90): go rules guard on ==0 ("You can't walk through the door!")
	//AI and ==1 (move to room 91); ==1 also draws the room-90 overlay at
	//AI (128,90). Set by the open/close handlers (not yet extracted).
	int32 door92Left = 0;	//AI DS:0x198c - room 92 (hall) left door
	int32 door92Right = 0;	//AI DS:0x1988 - room 92 (hall) right door
	int32 door94Fridge = 0;	//AI DS:0x1994 - room 94 (kitchen) refrigerator door
	int32 beggarDoor = 0;	//AI DS:0x189e - room 49 (beggar) door: go rules
	//AI block passage while <2 ("You can't walk through the door!"); ==2
	//AI allows the move to room 50 and resets the var to 0. The open handler
	//AI (lm 0xac50 chain) sets it 1->2; the EXAM2.EXE beggar puzzle also
	//AI writes it (full value map not yet extracted).

	//AI ----- Characters and events -----
	int32 girlState = 0;	//AI DS:0x18f2 - girl state 1-5 (inventory examines:
	//AI 1-4 = little girl, 5 = girl; room-3 wall guard requires ==0).
	//AI Also drives the bag-girl inventory sprites: 1 = BAGGIRL.PIX @(405,55),
	//AI 2 = BAGGIRL2.PIX @(405,52) - direct mapping, NO pending quirk (set
	//AI explicitly by game events with one-shot draws, lm 0x73fc / 0xbef1);
	//AI 3/4 are examine-only and 5 draws nothing (hence maxState=2 in the
	//AI slot table).
	int32 girlPresent = 0;	//AI DS:0x1978 - !=0 girl present (inventory examine guard);
	//AI drives the GIRLSIT.PIX inventory sprite @(400,50): 1 = pending draw,
	//AI 2 = shown (pending quirk, lm 0x3ce2-0x3d22 / 0xeaf5-0xeb1e)
	int32 room3Wall = 0;	//AI DS:0x18f6 - room 3 wall: 1 = chained girl visible,
	//AI 0 = strange sound only
	int32 ring = 0;	//AI DS:0x18d6 - ==2 ring in inventory; also guards the
	//AI room-52 ghoul/creature overlays (value semantics there not yet mapped)
	int32 dogHead = 0;	//AI DS:0x18e2 - ==1 caretaker's dog with the head
	//AI (random event in group-4 rooms)
	int32 dogEventStage = 0;	//AI DS:0x18e6 - dog-event stage: !=3 required for the
	//AI dog-with-head variant (which sets it to 2); ==3 suppresses that variant
	int32 axeFellow = 0;	//AI DS:0x1968 - rooms 22/25 axe fellow: ==0 blocking
	//AI (initial), !=0 passed; the go prelude resets it to 0 on entry to
	//AI rooms 23/26

	//AI ----- Inventory items (slot state machine, analogous to game 1:
	//AI 0 = not picked up / at original location, odd = pending draw,
	//AI 2/4/6 = settled in inventory / variants) -----
	//AI The pending quirk (odd state draws the next even state's sprite, then
	//AI promotes to it) is verified for all items below EXCEPT girlState (bag
	//AI girl), which maps states 1/2 directly to sprites with no promotion.
	//AI Sprite files + draw positions live in the kInventorySlots table
	//AI (gamestate2.cpp), machine-extracted from LASTHALF.EXE.
	int32 book = 0;	//AI DS:0x18aa - 0 = in the bookcase (room 0),
	//AI 2 = closed in inventory, 4 = open at page 1,
	//AI 6 = open at page 2 (reveals money)
	int32 keyColor = 0;	//AI DS:0x1902 - key color 1/2 (the "This key is red."
	//AI examine fires for both 1 and 2)
	int32 boltCutters = 0;	//AI DS:0x18ea - 0 = on the shelf (room 51),
	//AI 2 = in inventory
	int32 torch = 0;	//AI DS:0x197c - 2 = unlit in inventory, 4 = lit;
	//AI rooms 22/25 print an extra light-source message when the value is
	//AI 1 or 2 (full value map not yet extracted)
	int32 stake = 0;	//AI DS:0x1960 - 0 = present (room 4), 2 = in inventory
	int32 flute = 0;	//AI DS:0x195c - 2 = in inventory (purple flute)
	int32 rum = 0;	//AI DS:0x1974 - 0 = present (room 100), 2 = closed in
	//AI inventory, 4 = open
	int32 coconut = 0;	//AI DS:0x1970 - 2 = whole, 4 = broken in half,
	//AI 6 = tropical rum drink
	int32 map = 0;	//AI DS:0x18ee - !=0 map in inventory (room 18 shows the
	//AI MAP.PIX overlay)

	//AI ----- Room features and puzzle state -----
	int32 v1954 = 0;	//AI DS:0x1954 - BJ.EXE (blackjack minigame) return code:
	//AI the room-52 go rules set it to 1 before chaining to BJ.EXE; on return
	//AI to LASTHALF.EXE (entry lm ~0x80) value 1 resets to 0 and continues via
	//AI the room hub, value 2 resets and returns to the main loop. Also written
	//AI by the command-10 button site (lm 0x6bf6) and the take handler
	//AI (lm 0x715e); full semantics not yet mapped.
	int32 coffin = 0;	//AI DS:0x1964 - room 200 coffin: 0 = closed,
	//AI 1 = opened (creature), 2 = dead vampire
	int32 sacrificeStand = 0;	//AI DS:0x1984 - room 69 sacrifice stand
	//AI (semantics not yet mapped)
	int32 room0Effect = 0;	//AI DS:0x18fa - ==1 triggers an extra effect in
	//AI room 0 (RT3E_74)
	int32 passageFlag = 0;	//AI DS:0x199c - ==1 enables the room 15<->16 and
	//AI room 17->7 maze transitions (value 2 also observed, effect unknown);
	//AI the go prelude also reads it for room 2
	int32 group6Flag = 0;	//AI DS:0x20ee - set to 1 by the group-6 loader
	//AI blocks (DUNGEON.PIX / ROM006.PIX rooms); use unknown
	int32 room54DescSkip = 0;	//AI DS:0x23d4 - ==1 skips the room-54 description
	int32 trapEvent = 0;	//AI DS:0x214e - ==1 shows the room-59 trap
	//AI description (random trap event can trigger in any group-5 room)

	//AI ----- Take-command event state -----
	//AI DS:0x2b82 - room 62 shelf/woman event stage: 0 = not triggered,
	//AI 1 = the woman got up (set by the take rule lm 0x759d; the stage-2
	//AI rule lm 0x7652 then moves to room 103). Read by the room-62 draw
	//AI code (lm 0x56d4/0x574d) for the WOMAN1.PIX overlay.
	int32 womanEvent = 0;

	//AI ----- Hit-command state -----
	//AI DS:0x2662 - room 94 (kitchen) switch: 0 = KITCHEN1.PIX background,
	//AI 1 = KITCHEN2.PIX. Flipped 0->1 by the hit rule (lm 0xd897) and the
	//AI examine rule (lm 0x6efc); ==1 enables the hit/examine move to room 95
	//AI (lm 0xd91f / 0x6f84). Read by the room-94 draw code (lm 0x2fc3/0x3002
	//AI background BLOADs, lm 0x3369/0x33a6 switch overlay) - draw wiring not
	//AI yet done, so the flip currently changes no visuals.
	int32 kitchenSwitch = 0;

	//AI DS:0x2756 / DS:0x275a - room 91 ghost position (GHST3.PIX sprite).
	//AI Reset to (100,100) on every room-91 entry (lm 0x37ec-0x37fa, wired in
	//AI LasthalfEngine::enterRoom); the hit and examine guards (lm 0xd7c0 /
	//AI 0x6f8f) require the cursor inside the ghost 40x50 box (ghostX < x <
	//AI ghostX+40, ghostY < y < ghostY+50, strict). The original moves the
	//AI ghost every frame from the main loop (lm 0x51bd+, +/-5 steps by
	//AI direction var DS:0x2766 with bounce bounds) - not yet wired, so the
	//AI engine ghost stays at its entry position.
	int32 ghostX = 0;
	int32 ghostY = 0;

	//AI Engine-side addition (no original DS var): the original asks the
	//AI map printer question on every map click (lm 0xeef8); per user request
	//AI the question is shown only until the first Y, then yes is assumed.
	int32 mapPrintConfirmed = 0;

	//AI ----- Not yet mapped (future work) -----
	//AI - turn/score counters and timed events (game 1: turnCounter, scoreCount)
	//AI - selectedItem for the operate command
	//AI - further vars observed in the go prelude (DS:0x18bc, DS:0x18c0)

	//AI ----- inventory slot table -----
	//AI Machine-extracted from LASTHALF.EXE: per-frame panel routine
	//AI lm 0x39b8-0x3dab (9 mutable items, pending states only), one-shot
	//AI acquire draws in the command handlers (red key lm 0x7f0e, bag girl
	//AI lm 0x7424 / 0xbf22) and the savegame-load full redraw lm 0xe67b-0xeb21
	//AI (all 12 items). Slot order follows the load-path draw order.
	static const InventorySlot kInventorySlots[];

	const InventorySlot *inventorySlots() const override;
	int numInventorySlots() const override;

	//AI New game: zero all variables (the original initializes all of them to 0)
	void reset() override;

	//AI Savegame serialization for the ScummVM framework
	void saveLoad(Common::Serializer &ser) override;

};

} // End of namespace Lasthalf

#endif // LASTHALF_GAMESTATE2_H
