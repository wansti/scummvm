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

#ifndef LASTHALF_LH2STATE_H
#define LASTHALF_LH2STATE_H

#include "common/scummsys.h"

#include "lasthalf/gamestate.h"
#include "lasthalf/lh2animation.h"

namespace Common { class Serializer; }

namespace Lasthalf {

//AI LH2State - all mutable game state of "The Last Half of Darkness II"
//AI (gameID 2), held as instance members. Derives from the common GameState
//AI base (gamestate.h), which holds the shared fields (gameID, currentRoom,
//AI cursorX, cursorY) and the reset/saveLoad interface; this class adds the
//AI game-2-specific variables. LH1State (game 1) is a sibling subclass, so
//AI same-named fields in the two games (book, girlState) never hide each
//AI other - the base declares neither.
//AI
//AI All variables were machine-extracted from the original LASTHALF.EXE and
//AI EXAM2.EXE (compiled from PART2.BAS); each field notes its fixed DS address
//AI in the original. The original initializes all of them to 0. Semantics
//AI marked "unknown" are observed uses only, not yet fully reverse engineered.
//AI Snapshot of the fields the original's death restart does NOT
//AI reset: the "play again" Y branch (lm 0xdba6-0xdd01) resets ~40 vars and
//AI jumps to the new-game init (lm 0x998), but these mapped vars are absent
//AI from its list and therefore persist across deaths. Saved/restored around
//AI LasthalfEngine::startNewGame() in the death-query Y handler (game 2 only,
//AI and only while Original Behaviour is enabled - with it disabled the
//AI partial reset is treated as unintentional and everything full-resets,
//AI user request).
//AI Also absent from the original's list but deliberately NOT preserved
//AI (user request: negligible, purely visual): ghostX/ghostY (DS:0x2756/
//AI 0x275a - re-set to (100,100) on every room-91 entry, lh2logic.cpp
//AI enterRoom) and the roll62/roll72 variant rolls (DS:0x2b7e/0x2b7a -
//AI re-rolled every animation pass in LH2Animation::advanceFrames).
//AI The old examine-only door90 (DS:0x2822, never written by anything)
//AI was removed altogether (user request).
struct LH2DeathPreserved {
	int32 sacrificeStand;	//AI DS:0x1984
	int32 passageFlag;	//AI DS:0x199c
	int32 room54DescSkip;	//AI DS:0x23d4
	int32 kitchenSwitch;	//AI DS:0x2662
	int32 madamTimazSpoken;	//AI DS:0x3aa2
	int32 selectedItem;	//AI DS:0x26ac
	int32 selectedNameIdx;	//AI model of name var DS:0x3854
};

class LH2State : public GameState {
public:
	//AI identity fixed via the base ctor: gameID = 2. The animation
	//AI system (title "II" anim, region-B per-frame state, variant rolls,
	//AI animation timers) lives in the LH2Animation member below since
	//AI the LH2Animation extraction; its ctor zeroes the title-anim pixel
	//AI field and seeds the dedicated animation RNG stream.
	LH2State() : GameState(2), anim(*this) {}

	//AI The game-2 animation system (lh2animation.h): transient
	//AI presentation state, deliberately NOT in the reset()/saveLoad()
	//AI tables. Rooms read it via _gs2->anim.<field>, the engine drives
	//AI it via _lh2State.anim.<method>(). Holds a reference back to this
	//AI state (bound above) for the gameplay vars its blocks use.
	LH2Animation anim;

	//AI ----- Flow / identity -----
	//AI (gameID, currentRoom, cursorX, cursorY are inherited from GameState)
	int32 backgroundGroup = 0;	//AI DS:0x1998 - background group: drives description
	//AI variants and group-conditional sprite overlays. Observed values 0-8;
	//AI 8 is set only via the EXAM2.EXE beggar puzzle.

	//AI ----- Doors (0=closed, 1=open) -----
	int32 door90Open = 0;	//AI DS:0x1990 - room 90 (beach house) door state:
	//AI go rules guard on ==0 ("You can't walk through the door!") and ==1
	//AI (move to room 91); ==1 also draws the room-90 overlay at (128,90).
	//AI Set by the open handler (lm 0xafaa, extracted) and the close handler
	//AI (lm 0xb494+, not yet extracted). The original's separate examine var
	//AI (old door90, DS:0x2822) was never written by anything, so the original
	//AI always examines the door as closed; that dead var was removed (user
	//AI request) and Room2_90::examine now reads this var when Original
	//AI Behaviour is disabled.
	int32 door92Left = 0;	//AI DS:0x198c - room 92 (hall) left door
	int32 door92Right = 0;	//AI DS:0x1988 - room 92 (hall) right door
	int32 door94Fridge = 0;	//AI DS:0x1994 - room 94 (kitchen) refrigerator door
	int32 beggarDoor = 0;	//AI DS:0x189e - room 49 (beggar) door: go rules
	//AI block passage while <2 ("You can't walk through the door!"); ==2
	//AI allows the move to room 50 and resets the var to 0 (lm 0x8ba3/
	//AI 0x8c95 - confirmed original behaviour; the reset is skipped when
	//AI Original Behaviour is disabled, user request: the door stays
	//AI unlocked when backtracking). The open handler
	//AI (lm 0xac50 chain) sets it 1->2; the EXAM2.EXE beggar puzzle also
	//AI writes it (full value map not yet extracted).
	//AI Engine-side addition (no original DS var): the room-49 open rules
	//AI (lm 0xac50/0xace6) erase the closed door with a filled black rect
	//AI (121,79)-(186,160) inclusive because the original's post-command
	//AI reload (jmp 0x2aa7) does not repaint the view area; the engine
	//AI redraw model needs this visit-scoped flag, read by
	//AI Room2_49::drawSprites and cleared on room change
	//AI (LasthalfEngine::enterRoom). On room re-entry the original's
	//AI composer redraws DOORCLSD.PIX unconditionally (its guard is
	//AI room==49 only, lm 0x368b), so the closed door reappears while
	//AI beggarDoor==2 - replicated by clearing this flag on room change.
	//AI With Original Behaviour disabled the clear is skipped (user
	//AI request), so the opened door stays visually open on re-entry.
	int32 beggarDoorErased = 0;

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
	int32 dogHead = 0;	//AI DS:0x18e2 - dog-event roll result: rolled on entry
	//AI to group-4 rooms (except room 3) as INT(RND(1)*2)+1, i.e. a 50%
	//AI coin flip in {1,2} (loader lm 0x240e-0x2429; the x2 is runtime fn
	//AI 0xad operand 1 = MBF exponent+1). ==1 = caretaker's dog with the
	//AI head present (DOG.PIX picture + description line 7, gated on
	//AI dogEventStage!=3); ==2 = failed roll (no dog). Cleared to 0 by
	//AI the dog attack go-rule and on death.
	int32 dogEventStage = 0;	//AI DS:0x18e6 - dog-event stage: !=3 required for the
	//AI dog-with-head variant (which sets it to 2, arming the attack:
	//AI any GO with torch==4 in a group-4 context then moves to room 56);
	//AI ==3 (set by dousing the lit torch) suppresses the variant and the
	//AI attack until death resets it to 0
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
	//AI (lh2state.cpp), machine-extracted from LASTHALF.EXE.
	int32 book = 0;	//AI DS:0x18aa - 0 = in the bookcase (room 0),
	//AI 2 = closed in inventory, 4 = open at a normal page (BOOKOPN.PIX),
	//AI 6 = open at the magic page with the dollar (BOOKDOL.PIX).
	//AI 3/5 = pending draws set by the open handler page prompt (lm
	//AI 0xb31b/0xb344 resp. 0xb2e7), settling to 4/6 via the slot quirk.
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
	//AI inventory, 4 = open; 3 = pending open set by the open handler
	//AI (lm 0xb21a), settling to 4 via the slot quirk
	int32 coconut = 0;	//AI DS:0x1970 - 2 = whole, 4 = broken in half,
	//AI 6 = tropical rum drink; 3 = pending open set by the open handler
	//AI (lm 0xb0b2, NO room/rect guard in the original), settling to 4
	int32 map = 0;	//AI DS:0x18ee - !=0 map in inventory (room 18 shows the
	//AI MAP.PIX overlay)

	//AI ----- Room features and puzzle state -----
	//AI DS:0x1954 (the original's CHAIN-return dispatch code, set before
	//AI chaining BJ.EXE/EXAM2.EXE and read on return, entry lm 0x9f-0xd1)
	//AI is deliberately NOT modeled: both chained executables are
	//AI implemented inline (blackjack minigame, examine database), no
	//AI engine code ever read the variable, and the return paths are
	//AI hardcoded at the call sites. Removed per user decision.
	int32 coffin = 0;	//AI DS:0x1964 - room 200 coffin: 0 = closed,
	//AI 1 = opened (creature), 2 = dead vampire
	int32 sacrificeStand = 0;	//AI DS:0x1984 - room 69 sacrifice stand
	//AI (semantics not yet mapped)
	//AI DS:0x18fa - turn counter (MBF float in the original): +1.0 per
	//AI successful command in the common post-command tail (lm 0x0aff,
	//AI reached via jmp 0xafc from 133 command-rule sites; failed commands
	//AI jump to lm 0x4f05 directly, no increment). Readers: program entry
	//AI lm 0x40 (==0 = fresh game), lm 0x4664 (room==0 AND turn==1 ->
	//AI one-time RT3E_74 effect), lm 0x4e35 (turn==1000.0 -> timed event
	//AI DS:0x2b28=3.0); also read by EXAM2.EXE (chained EXEs share the DS
	//AI layout). Previously mapped only as "room0Effect" for the room-0 use.
	int32 turnCounter = 0;
	//AI DS:0x1950 (second counter incremented alongside turnCounter in the
	//AI same post-command tail, lm 0x0b0d) was removed per user request:
	//AI write-only in every EXE (no readers in LASTHALF/ENDP2/BJ/EXAM2/
	//AI SAY/SHOWFILE/USERLIB), and not reset by the death restart unlike
	//AI turnCounter. See lh2logic.cpp postAction.
	int32 passageFlag = 0;	//AI DS:0x199c - ==1 enables the room 15<->16 and
	//AI room 17->7 maze transitions (value 2 also observed, effect unknown);
	//AI the go prelude also reads it for room 2
	int32 group6Flag = 0;	//AI DS:0x20ee - set to 1 by the group-6 loader
	//AI blocks (DUNGEON.PIX / ROM006.PIX rooms); use unknown
	int32 room54DescSkip = 0;	//AI DS:0x23d4 - ==1 skips the room-54 description
	int32 trapEvent = 0;	//AI DS:0x214e - ==1 shows the room-59 trap
	//AI description (random trap event can trigger in any group-5 room)

	//AI ----- Blackjack minigame economy (BJ.EXE shared vars) -----
	//AI Both live in the DGROUP COMMON block (DS:0x1896-0x18fa) that
	//AI LASTHALF.EXE and BJ.EXE share across the CHAIN — same offsets
	//AI in both programs (verified: BJ's entry gate reads turnCounter
	//AI DS:0x18fa, its money/ring/room writes land on LASTHALF's vars).
	//AI DS:0x18de - blackjack player money. BJ initializes it to 30 on
	//AI the first visit (entry lm 0x13b-0x177, gated on book==6 &&
	//AI bjVisited==0) and settles bets against it; LASTHALF's death
	//AI restart resets it (lm 0xdc57, you lose your winnings on death).
	//AI Synced with BlackjackGame at the session boundaries (enterSession
	//AI loads, chainBack stores) — saving during the minigame is blocked.
	int32 money = 0;
	//AI DS:0x18da - blackjack first-visit flag: BJ sets it to 1 when the
	//AI first-visit money init fires (lm 0x168) and gates the init on
	//AI ==0; LASTHALF's death restart resets it (lm 0xdc5d), so the $30
	//AI stake re-arms after a death (original quirk, replicated).
	int32 bjVisited = 0;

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

	//AI ----- Speak-command state (handler chain lm 0xcf81-0xd641) -----
	//AI DS:0x3aa2 - room-65 fortune teller prophecy flag: 0 = not yet
	//AI spoken, 1 = prophecy given (the second visit prints
	//AI "'I can see no more...'"); other values fall through to the later
	//AI rules. Set to 1 by the speak rule (lm 0xd19f-0xd1a5).
	int32 madamTimazSpoken = 0;
	//AI DS:0x2b96 - room-52 creature event flag: the speak rule requires
	//AI ==0 (lm 0xd219); written by the main loop (lm 0x5930) when
	//AI room==52 AND ring!=0 - writer not yet wired in the engine.
	int32 room52RingEvent = 0;
	//AI DS:0x18ce - magic book page number. Original new-game init
	//AI (lm 0x09c8-0x09e4, run after the title keypress and again on every
	//AI death restart): INT(RND(1) * 500) + 1 with RND = the BASCOM 5.60
	//AI runtime's 24-bit LCG (see drawBookPage()). Fresh program runs
	//AI always yield 237 (user-verified; the seed is frozen at a fixed
	//AI value while the title waits for a keypress). Within one run the
	//AI original RE-SEEDS the generator during gameplay (RND with a
	//AI negative argument = RANDOMIZE; call site lm 0x8288 passes a
	//AI variable argument), so restart pages vary (observed 22/179/35/
	//AI 218) and are not deterministically replicable - the engine
	//AI advances the plain LCG once per new game instead.
	//AI Set to the 501.0 sentinel when the page is found
	//AI (open handler lm 0xb2f0-0xb2f6). Guards the room-5 beggar's page
	//AI hint (speak lm 0xd537: hint prints only when book!=6 AND page!=501).
	int32 bookPageNumber = 0;
	//AI roll62/roll72 (DS:0x2b7e/0x2b7a, the room-62/72 variant rolls)
	//AI moved to LH2Animation with the animation extraction - they are
	//AI written and read inline within LH2Animation::advanceFrames() only
	//AI and are no longer serialized (see lh2animation.h).
	//AI DS:0x196c - sound output device setting (2 = SoundMaster II,
	//AI 3 = Covox Speech Thing, 4 = PC Speaker; 0 = not configured).
	//AI Persisted by the original in SETUP2.LST and chosen in the setup
	//AI menu (lm 0x01ef-0x031e) - a setting, NOT a savegame var, so it is
	//AI not in the reset/save table. Default 3 matches the shipped
	//AI SETUP2.LST. The speak handler's SAY rules fire only for 2/3/4.
	int32 soundDevice = 3;
	//AI Engine-side addition (no original DS var): the room-52 speak rule
	//AI draws CREAT2.PIX as a one-shot screen PUT (lm 0xd23a-0xd267); the
	//AI engine redraw model needs a state flag read by
	//AI Room2_52::drawSprites. Cleared on room change
	//AI (LasthalfEngine::enterRoom) - the original overlay disappears on
	//AI the next full redraw instead.
	int32 creaturePointing = 0;

	//AI Engine-side addition (no original DS var): the original asks the
	//AI map printer question on every map click (lm 0xeef8); per user request
	//AI the question is shown only until the first answer, then the remembered
	//AI response dispatches map clicks (user-chosen flow). NOT serialized and
	//AI NOT in kGame2VarPtrs (user request: must not be preserved on save) -
	//AI reset() zeroes it explicitly. 0 = unanswered (ask), 1 = Y (print the
	//AI map page), 2 = N (show the map on screen); values mirror
	//AI LH2Logic::MapPrintChoice.
	int32 mapPrintResponse = 0;

	//AI Engine-side addition (no original DS var): 1 = replicate the
	//AI original interpreters' behavior including known bugs and quirks
	//AI (DEFAULT - the option is enabled by default per user request);
	//AI 0 = the engine's fixed/convenience behavior. Tied to the ScummVM
	//AI game option "original_behaviour" (metaengine.cpp optionsList,
	//AI flag GAMEOPTION_ORIGINAL_BEHAVIOUR), read once at engine
	//AI construction (lasthalf.cpp). Config state, NOT savegame state: deliberately absent from kGame2VarPtrs so
	//AI reset() and saveLoad() never touch it. Deviation sites (bug fixes,
	//AI convenience features) branch on this so users can switch between
	//AI original and fixed behavior. The NSDMI matches the option default
	//AI (enabled); the engine constructor overwrites it from ConfMan.
	int32 originalBehaviour = 1;

	//AI Engine-side addition (no original DS var): 1 = draw the blackjack
	//AI dealer from the unused female-dealer graphics DEALER.PIX (cropped
	//AI in engine code to the exact 76x93 dealer overlay rect) instead of
	//AI the hooded figure; 0 (DEFAULT) = the original hooded dealer.
	//AI Tied to the ScummVM game option "alternate_dealer"
	//AI (metaengine.cpp optionsList, flag GAMEOPTION_ALTERNATE_DEALER),
	//AI read once at engine construction (lasthalf.cpp). Config state,
	//AI NOT savegame state: deliberately absent from kGame2VarPtrs like
	//AI originalBehaviour, so reset() and saveLoad() never touch it. The
	//AI NSDMI matches the option default (off); the engine constructor
	//AI overwrites it from ConfMan.
	int32 alternateDealer = 0;

	//AI Engine-side addition (no original DS var): the room-3 hit rule plays
	//AI a 3-frame HOLE1/2/3.PIX animation (LASTHALF.EXE lm 0xd9b0-0xda58)
	//AI whose last frame (HOLE3.PIX @(106,92)) persists on screen until the
	//AI next full redraw in the original; the engine redraw model needs this
	//AI flag, read by Room2_3::drawSprites and cleared on room change
	//AI (LH2Logic::enterRoom). Visit-scoped, NOT room3Wall-guarded:
	//AI the original composer draws no hole on room re-entry (room3Wall only
	//AI gates rules), so the hole vanishes on re-entry there too. With
	//AI Original Behaviour disabled the enterRoom clear is skipped, so
	//AI the hole and the girl's eyes persist on re-entry until she is
	//AI taken (user-requested convenience).
	int32 hole3Visible = 0;

	//AI Engine-side addition (no original DS var): same pattern for the
	//AI rooms 22/25 axe-fellow overlays — the original PUTs each rule's
	//AI frame and the main-loop return does not redraw, so it persists on
	//AI screen until the room change (with Original Behaviour disabled the
	//AI enterRoom clear is skipped entirely, so the pose also survives
	//AI re-entry - user-requested convenience). 1 = go rule's last frame
	//AI (ZOMBIE3.PIX @(86,59), lm 0x8098-0x8183), 2 = distract rule's frame
	//AI (ZOMBIE4.PIX @(86,59), lm 0xc27d, arms over ears). Read by
	//AI Room2_22/25::drawSprites.
	int32 zombieVisible = 0;

	//AI Engine-side addition (no original DS var): same pattern for the
	//AI room-62 take rule's WOMAN1.PIX one-shot @(170,79) (lm 0x75a2-0x75ec);
	//AI persists until room change. Read by Room2_62::drawSprites.
	//AI Visit-scoped (not womanEvent-guarded): the original composer draws
	//AI no woman on re-entry once womanEvent==1.
	int32 woman1Visible = 0;

	//AI ----- Random generator (engine-side mirror of the original RND) -----
	//AI BASCOM 5.60 RND is a 24-bit LCG: seed = (seed * kRndMultiplier +
	//AI kRndIncrement) mod 2^24, result = seed / 2^24. Constants
	//AI machine-extracted from the live runtime interface block
	//AI (DS:0x21c-0x227) via DOSBox-X debugger dumps and verified against
	//AI the BRUN20.EXE handler disassembly (int 3d fn 51, file 0xb0df).
	static const uint32 kRndMultiplier = 0x000343FD;
	static const uint32 kRndIncrement = 0x001A9EC3;
	//AI Seed measured live in the original at the title screen after the
	//AI title animation (frozen while waiting for a keypress): the first
	//AI new-game draw from it yields page 237, matching the original's
	//AI deterministic fresh start. Persists across reset() calls like the
	//AI original's runtime seed persists across death restarts; NOT in the
	//AI save table yet (kSaveVersion bump pending) - after a savegame load
	//AI it restarts from this value. Used as-is when originalBehaviour=1
	//AI (the default); the engine constructor reseeds rndSeed from the wall
	//AI clock in fixed mode (originalBehaviour=0) so the first page varies
	//AI (user decision, see lasthalf.cpp).
	static const uint32 kRndInitialSeed = 0x00810045;
	uint32 rndSeed = kRndInitialSeed;

	//AI Draw the next RND value and convert it to the magic book page like
	//AI the original new-game init (lm 0x09c8-0x09e4): INT(rnd * 500) + 1.
	//AI Advances rndSeed by one LCG step.
	int32 drawBookPage();
	//AI Generalized roll: INT(rnd * n) + 1 like the original's RND rolls
	//AI (book page n=500 lm 0x09c8-0x09e4; room-62/72 variant rolls n=20,
	//AI lm 0x56a8-0x56c4 / 0x55b8-0x55dc). Advances rndSeed by one LCG step.
	int32 drawRoll(int32 n);
	//AI The dedicated animation roll (drawAnimRoll) moved to LH2Animation
	//AI with the animation extraction - it runs on that class's own
	//AI animSeed stream.

	//AI ----- Animation system (moved to LH2Animation, lh2animation.h) -----
	//AI The title screen "II" animation state, the per-frame main-loop
	//AI animation state (original "region B", LASTHALF.EXE lm 0x513c-0x6491)
	//AI and the variant rolls roll62/roll72 now live in the LH2Animation
	//AI member above (access via anim.<field>); none of it is in the
	//AI reset()/saveLoad() tables (transient presentation state, see the
	//AI LH2Animation class comment for the serialization policy).

	//AI ----- Operate-command state (handler chain lm 0xb84c-0xcf80) -----
	//AI DS:0x26ac - the selected inventory item for the OPERATE command
	//AI (MBF float in the original). 0 = nothing selected; otherwise the item
	//AI ID from the selection blocks (lm 0xc5e4-0xcec4): 1=KEY, 2=CLOSED BOOK,
	//AI 3=OPEN BOOK, 4=OPEN BOOK WITH DOLLAR, 5=RING, 6=BOLT CUTTERS,
	//AI 7=UNLIT TORCH, 8=LIT TORCH, 9=MAP, 10=LITTLE GIRL, 11=STAKE, 12=FLUTE,
	//AI 13=CLOSED BOTTLE, 14=OPEN BOTTLE and COCONUT (SHARED ID - original
	//AI quirk, both selection blocks load the same const 14.0), 15=OPEN
	//AI COCONUT, 16=MIXED DRINK, 17=VOLCANO GIRL. Persists across OPERATE
	//AI presses; the original's command dispatcher (lm 0x6cb1-0x6cce) clears
	//AI it whenever a NON-operate command is dispatched - mirrored in
	//AI LasthalfEngine::armCommand. Some operate rules deliberately leave it
	//AI set (ring-head dialogue, trap, third head, ghouls, sacrifice).
	int32 selectedItem = 0;
	//AI Model of the original operate name var (string descriptor
	//AI DS:0x3854) as an index into LH2Logic's item-name table
	//AI (lh2logic.cpp kOperate2ItemNames): 0 = empty string, 1-17 = the
	//AI item ID's name, 18 = "COCONUT". Needed because item ID 14 is
	//AI SHARED by the OPEN BOTTLE and COCONUT selection blocks (original
	//AI quirk) while their names differ - the original stores the name
	//AI string itself, so the tail message "Nothing happened when you
	//AI used the X on that!" (lm 0xcf31) can name either. Set by the
	//AI selection blocks together with selectedItem; cleared only on the
	//AI selItem==0 tail path (lm 0xced2), never by the command
	//AI dispatcher (lm 0x6cbf clears selectedItem but not the name var).
	int32 selectedNameIdx = 0;

	//AI ----- Not yet mapped (future work) -----
	//AI - score counter and the timed events (turnCounter itself is mapped
	//AI above; the turn==1000 event DS:0x2b28 has no known reader)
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

	//AI Death-restart preservation (see LH2DeathPreserved above).
	void saveDeathPreserved(LH2DeathPreserved &p) const;
	void restoreDeathPreserved(const LH2DeathPreserved &p);
};

} // End of namespace Lasthalf

#endif // LASTHALF_LH2STATE_H
