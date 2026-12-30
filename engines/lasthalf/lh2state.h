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
//AI Snapshot of the LH2State fields the original's death restart does NOT
//AI reset: the "play again" Y branch (lm 0xdba6-0xdd01) resets ~40 vars and
//AI jumps to the new-game init (lm 0x998), but these mapped vars are absent
//AI from its list and therefore persist across deaths. Saved/restored around
//AI LasthalfEngine::startNewGame() in the death-query Y handler (game 2 only).
struct LH2DeathPreserved {
	int32 door90;		//AI DS:0x2822
	int32 v1954;		//AI DS:0x1954 (BJ.EXE return code)
	int32 sacrificeStand;	//AI DS:0x1984
	int32 passageFlag;	//AI DS:0x199c
	int32 room54DescSkip;	//AI DS:0x23d4
	int32 kitchenSwitch;	//AI DS:0x2662
	int32 ghostX;		//AI DS:0x2756
	int32 ghostY;		//AI DS:0x275a
	int32 madamTimazSpoken;	//AI DS:0x3aa2
	int32 roll62;		//AI DS:0x2b7e
	int32 roll72;		//AI DS:0x2b7a
	int32 selectedItem;	//AI DS:0x26ac
	int32 selectedNameIdx;	//AI model of name var DS:0x3854
};

class LH2State : public GameState {
public:
	//AI identity fixed via the base ctor: gameID = 2. The title-anim
	//AI pixel field (see below) is zeroed here - it is transient
	//AI presentation state, not a game variable.
	LH2State() : GameState(2) { memset(titleAnimPixels, 0, sizeof(titleAnimPixels)); }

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
	//AI (128,90). Set by the open handler (lm 0xafaa, extracted) and the
	//AI close handler (lm 0xb494+, not yet extracted).
	int32 door92Left = 0;	//AI DS:0x198c - room 92 (hall) left door
	int32 door92Right = 0;	//AI DS:0x1988 - room 92 (hall) right door
	int32 door94Fridge = 0;	//AI DS:0x1994 - room 94 (kitchen) refrigerator door
	int32 beggarDoor = 0;	//AI DS:0x189e - room 49 (beggar) door: go rules
	//AI block passage while <2 ("You can't walk through the door!"); ==2
	//AI allows the move to room 50 and resets the var to 0. The open handler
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
	//AI DS:0x2b7e - room-62 variant roll. The original main loop rolls
	//AI INT(RND(1)*20)+1 into this var on every pass while room==62 (lm
	//AI 0x56a8-0x56c4) and draws WOMAN2.PIX @(173,76) on roll==1 resp.
	//AI WOMAN3.PIX @(235,93) on roll==2 (both also requiring womanEvent==0,
	//AI lm 0x56cb-0x572a / 0x5733-0x57a3) - a per-frame flicker apparition.
	//AI Rolled every emulated pass via drawAnimRoll(20) in
	//AI LH2Logic::advanceFrames(); the drawn overlays
	//AI (womanBodyVisible/womanFaceVariant below) persist between hits
	//AI like the original's direct draws.
	int32 roll62 = 0;
	//AI DS:0x2b7a - room-72 variant roll, same mechanism (roll lm
	//AI 0x55b8-0x55dc): roll==1 draws buffer-A SWORD1.PIX @(137,71),
	//AI roll==2 draws buffer-B SWORD2.PIX @(137,71) (lm 0x55f6-0x5615 /
	//AI 0x5635-0x5697). Rolled every animation tick via drawAnimRoll(20)
	//AI in LH2Logic::advanceFrames(); swordFrame (below) persists.
	int32 roll72 = 0;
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
	//AI the question is shown only until the first Y, then yes is assumed.
	int32 mapPrintConfirmed = 0;

	//AI Engine-side addition (no original DS var): the room-3 hit rule plays
	//AI a 3-frame HOLE1/2/3.PIX animation (LASTHALF.EXE lm 0xd9b0-0xda58)
	//AI whose last frame (HOLE3.PIX @(106,92)) persists on screen until the
	//AI next full redraw in the original; the engine redraw model needs this
	//AI flag, read by Room2_3::drawSprites and cleared on room change
	//AI (LasthalfEngine::enterRoom). Visit-scoped, NOT room3Wall-guarded:
	//AI the original composer draws no hole on room re-entry (room3Wall only
	//AI gates rules), so the hole vanishes on re-entry there too.
	int32 hole3Visible = 0;

	//AI Engine-side addition (no original DS var): same pattern for the
	//AI rooms 22/25 axe-fellow go rule's ZOMBIE1/2/3.PIX animation (lm
	//AI 0x8098-0x8183); the last frame (ZOMBIE3.PIX @(86,59)) persists until
	//AI room change. Read by Room2_22/Room2_25::drawSprites.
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
	//AI it restarts from this value.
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
	//AI Animation rolls use a DEDICATED RNG stream (animSeed below)
	//AI so gameplay RNG stays deterministic; same LCG as drawRoll.
	int32 drawAnimRoll(int32 n);

	//AI ----- Title screen "II" animation (transient presentation state,
	//AI not a game variable: deliberately NOT in the reset()/saveLoad()
	//AI tables) -----
	//AI Machine-decoded from LASTHALF.EXE lm 0xe0b9 (sub called once at
	//AI lm 0x8ec, after the title text and sound, before the input
	//AI loop): 400 frames, each drawing 4 consecutive values from the
	//AI BASCOM 5.60 24-bit LCG (same constants as drawRoll) and plotting
	//AI two single pixels below the title logo - the animated "II":
	//AI   roll 1 -> x = INT(rnd*10)+300 (right bar, x 300-309)
	//AI   roll 2 -> y = INT(rnd*30)+200 (both bars, y 200-229)
	//AI   roll 3 -> x = INT(rnd*10)+280 (left bar, x 280-289)
	//AI   roll 4 -> y = INT(rnd*30)+200
	//AI   pixel 1 at (roll1, roll2): color 9 when x>308 or y<201, else 1
	//AI   pixel 2 at (roll3, roll4): color 9 when x>288 or y<201, else 1
	//AI (palette indexes: 1 = blue, 9 = light blue). The runtime starts
	//AI the LCG at seed 5, so the pattern is identical on every fresh
	//AI run - verified pixel-exact (451 lit cells, colors included)
	//AI against a DOSBox capture of the original. After the 1600 draws
	//AI the seed reads 0x00F10145; the original's title input loop then
	//AI mixes its counter into the seed (BRUN20 int 3e fn 9), yielding
	//AI the frozen 0x00810045 the book page draws from (kRndInitialSeed
	//AI above). The engine runs the animation on this SEPARATE seed so
	//AI the gameplay RNG (book page 237) stays deterministic no matter
	//AI when the user leaves the title screen.
	static const uint32 kTitleAnimInitialSeed = 0x00000005;
	static const int kTitleAnimFrames = 400;
	static const int kTitleAnimX0 = 280;	//AI pixel field left edge
	static const int kTitleAnimY0 = 200;	//AI pixel field top edge
	static const int kTitleAnimCols = 30;	//AI x 280-309 covers both bars
	static const int kTitleAnimRows = 30;	//AI y 200-229
	uint32 titleAnimSeed = kTitleAnimInitialSeed;
	int32 titleAnimFrame = 0;
	//AI Palette index per cell (0 = unlit, 1/9 = drawn colors), row-major
	//AI from (kTitleAnimX0, kTitleAnimY0); last write wins, like the
	//AI original's direct screen plots.
	byte titleAnimPixels[kTitleAnimCols * kTitleAnimRows];

	//AI ----- Per-frame main-loop animation state (original "region B",
	//AI LASTHALF.EXE lm 0x513c-0x6491) -----
	//AI Transient presentation state advanced once per animation tick by
	//AI LH2Logic::advanceFrames() while in game and idle; deliberately NOT
	//AI in the reset()/saveLoad() tables (same policy as the title anim
	//AI above; kSaveVersion bump still pending). Fields modeling original
	//AI DS vars note their addresses; engine-side helpers are marked.
	//AI Dedicated animation RNG stream: the original's per-frame rolls
	//AI share the gameplay RND generator, which would make the book page
	//AI depend on idle time; the engine rolls animations from this
	//AI separate stream (seeded like the gameplay generator at game
	//AI start) to keep gameplay RNG deterministic.
	uint32 animSeed = kRndInitialSeed;
	//AI DS:0x2b6e - shared counter var: room-0 lightning roll result and
	//AI the group-6 torch flicker counter (the original reuses the var;
	//AI the two uses are mutually exclusive by room/group).
	int32 animVar2b6e = 0;
	//AI Engine-side: room-0 lightning burst frame (0 = idle, 1-4 = burst;
	//AI the original plays the whole 4-frame burst inline within one pass
	//AI using busy-wait delays, lm 0x53b4-0x554e).
	int32 lightningFrame = 0;
	//AI DS:0x276a - room-91 ghost frame counter (cycles 1,2,3; the ==3
	//AI block resets it to 0, lm 0x51dc-0x5294).
	int32 ghostFrame = 0;
	//AI DS:0x2766 - room-91 ghost direction (1=+x, 2=-x, 3=+y, 4=-y).
	int32 ghostDir = 0;
	//AI DS:0x2b86 - room-64 counter (+= 1 per pass in room 64; ==50 draws
	//AI JAIL1, ==100 draws JAIL2 and resets to 0, lm 0x57ac-0x582a).
	int32 room64Counter = 0;
	//AI Engine-side: room-64 jail overlay frame (0 = none yet, 1 = JAIL1,
	//AI 2 = JAIL2) - persists like the original's direct screen draws.
	int32 jailFrame = 0;
	//AI Engine-side: room-64 eyes flash countdown (2 = XOR invert phase,
	//AI 1 = PSET phase; the original does both inline with a 2000-iteration
	//AI delay, lm 0x583b-0x5909).
	int32 eyesFlash = 0;
	//AI Engine-side: room-64 eyes visible flag (set by the first flash,
	//AI cleared on room change; the original's PSET draw persists on
	//AI screen until the next full redraw).
	int32 eyesVisible = 0;
	//AI DS:0x2b9a - room-52 ghoul counter (+= 1 per pass while room==52
	//AI && ring!=0; ==1/2/3 draw GHOUL1/2/3, ==3 resets to 0,
	//AI lm 0x5930-0x5a91).
	int32 ghoulCounter = 0;
	//AI Engine-side: room-52 ghoul frame drawn this tick (1-3).
	int32 ghoulFrame = 0;
	//AI Engine-side: room-69 blond overlay frame (1 = BLOND1 persistent
	//AI composer draw, 2 = BLOND2 flash; lm 0x5b2c-0x5bd6).
	int32 blondFrame = 1;
	//AI Engine-side: room-101 hand overlay frame (1 = HAND1, 2 = HAND2
	//AI persistent composer draw, 3 = background erase; lm 0x5bdc-0x5cd1).
	int32 handFrame = 2;
	//AI Engine-side: room-74 shovel overlay frame (0 = none yet,
	//AI 1 = SHOVEL1, 2 = SHOVEL2; lm 0x5cd7-0x5d81).
	int32 shovelFrame = 0;
	//AI Engine-side: room-72 sword overlay frame (0 = none yet,
	//AI 1 = SWORD1, 2 = SWORD2; lm 0x55b8-0x5697).
	int32 swordFrame = 0;
	//AI Engine-side: room-62 woman overlays (lm 0x56a0-0x57a6). The
	//AI original's roll==1/roll==2 draws are opaque PSET blits that
	//AI ACCUMULATE on screen until the next full redraw - WOMAN2.PIX
	//AI @(173,76) is the complete woman, WOMAN3.PIX @(235,93) a 22x21
	//AI facial-detail variant stamped on top of her head. Two
	//AI independent flags model the accumulation (an alternating
	//AI single frame made the body vanish whenever the face variant
	//AI was drawn - user-reported bug).
	int32 womanBodyVisible = 0;
	int32 womanFaceVariant = 0;
	//AI Engine-side: group-6 torch overlay frame (1 = TORCH1, 2 = TORCH2;
	//AI lm 0x5a9d-0x5b02).
	int32 torchFrame = 1;
	//AI DS:0x26e2 - room-101 flicker gate var (tested ==0, lm 0x5bdc);
	//AI no writers found in the listing - defaults to 0 like the
	//AI original's init.
	int32 room101Flag = 0;
	//AI DS:0x2ba6 - room-74 flicker gate var (tested ==0, lm 0x5cd7);
	//AI no writers found - defaults to 0.
	int32 room74Flag = 0;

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
