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

#include "common/hashmap.h"

#include "lasthalf/room.h"

#include "lasthalf/lh2state.h"
#include "lasthalf/command.h"
//AI LH2Logic include for the game-2 message constants moved out of Command
//AI (LH1Logic/LH2Logic cleanup), e.g. kOpen2DoorLocked below.
#include "lasthalf/lh2logic.h"
#include "lasthalf/sound.h"

namespace Lasthalf {

//AI Rooms of "The Last Half of Darkness II" (gameID 2), analogous to the
//AI game-1 rooms in lh1rooms.cpp.
//AI 
//AI All static room data below (background PIX file, name, description) was
//AI machine-extracted from the original LASTHALF.EXE (compiled from PART2.BAS)
//AI by static analysis of the room loader chain (lm 0x219d), the room-name
//AI chain (lm 0x0b73) and the description dispatch inside the screen-redraw
//AI routine (lm 0x45ff-0x4e49). Descriptions are the original TEXT2.DAT lines
//AI (1-based line numbers noted per room), verbatim including the original
//AI spacing. Background assignments were cross-checked by rendering the PIX
//AI files against the description texts.
//AI 
//AI examine() room hotspots are machine-extracted from EXAM2.EXE (the original
//AI chains to it for the examine command): 99 entries across 36 rooms, emitted
//AI below in original code order (the original is a linear IF chain, so the
//AI first matching POI wins). Rects use the original's exclusive bounds as
//AI POI(low, low, high, high) - same accepted 1px lower-edge deviation as
//AI game 1 (ScummVM Rect::contains is half-open). Entries guarded by game-state
//AI variables are active and read LH2State (lh2state.h) through _gs2.
//AI One entry (room 100, the picture) has an empty rect in the original and
//AI never fires; it is commented out. The 17 inventory-item examine entries
//AI (no room guard, cursor x > 300) are extracted but not emitted here - they
//AI belong to the command.cpp-side global examine dispatcher (game 1:
//AI examineGlobal()).
//AI 
//AI Game-2 rooms derive directly from Room (the intermediate Room2Base was
//AI folded into Room in the GameState interface refactor); the LH2State
//AI context lives in Room::_gs2, set via setContext2(). LH2State derives
//AI from the common GameState base (gamestate.h), a sibling of LH1State.
//AI 
//AI Exit markers (exitGlyphs ctor arg) are machine-extracted from the
//AI panel-drawing code in LASTHALF.EXE (lm 0x3ddd-0x4401): 49 marker draws,
//AI each an 11x11 box with top-left at the draw point - the blit signature
//AI (RT3E_137 + RT3E_88 bx=0x1884 dx=0xff04) is identical to game 1's
//AI VRAM-verified exit glyphs, so rects are emitted as Rect(x, y, x+11, y+11)
//AI like lh1rooms.cpp. Markers guarded by the background-group var are emitted
//AI in every room whose loader sets that group (per-room notes mark them
//AI "group guard"). Caveats for engine wiring:
//AI - Global skip guard (lm 0x3dd8): ALL markers are hidden while the torch
//AI   var (DS:0x197c) == 2 (unlit torch carried) in rooms 1-48. Room's
//AI   drawExitGlyphs is unconditional, so this needs a game-2 override.
//AI - State-conditional marker (lm 0x43f2): trapEvent (DS:0x214e) == 1 adds
//AI   a marker at (315,140) in any room (set by the group-5 trap event).
//AI   Not emitted in room classes (needs conditional drawing).
//AI - Rooms 16/17 have no loader block; their group (and thus group-guarded
//AI   markers) is inherited from the previous room - no static rects emitted.
//AI - Rooms without any marker draw: 53, 54, 56, 59, 66, 73, 95, 103-105,
//AI   201-203 (death/event rooms; room 59's only go rule is the death move
//AI   to room 66, see its class).
//AI 
//AI go() rules are machine-extracted from the go-handler IF chain in
//AI LASTHALF.EXE (lm 0x7f75-0xac4d). The command dispatcher (lm 0x6d25) enters
//AI the chain for command code 2 (Go) and also for ANY command when the click
//AI lands in the exit-box rect x300-450/y120-210. Rules are tried in address
//AI order (first match wins) and are emitted per room in that order; each rule
//AI carries its lm address in a comment. Movement model of the original:
//AI rules either write the target room directly and jump to the room hub
//AI (lm 0xafc), or set the passageFlag var (DS:0x199c) and jump to the hub,
//AI where a maze table (lm 0x0e57-0x2197) maps (room, passageFlag) to the
//AI final target room. passageFlag is read ONLY by that maze table, so all
//AI passageFlag writes are resolved statically at generation time and are not
//AI emitted (LH2State.passageFlag remains for savegame compatibility);
//AI maze-redirected moves (rooms 60/63) are noted per rule. Rects use the
//AI original's exclusive bounds as Rect(low, low, high, high) - same accepted
//AI 1px lower-edge deviation as examine()/game 1.
//AI 
//AI go-handler caveats for engine wiring:
//AI - Handler entry rule (lm 0x7f75, emitted first in group-4 rooms): the dog
//AI   event has NO cursor rect - it fires on any GO command while
//AI   dogEventStage==2 && torch==4, before the original's cursor-bounds check.
//AI - Handler-level fallbacks (not per-room; belong to the future command.cpp
//AI   game-2 dispatcher): click outside the view screen (x10-290/y20-180) and
//AI   exit box (x300-440/y120-220) -> "You cannot use the GO command outside
//AI   of the view screen or exit box!" (lm 0xabeb); torch==1 or 2 -> "You must
//AI   feel around for the exits in the EXIT BOX!" (lm 0xac23); otherwise ->
//AI   "Refer to the exit map for all possible exits!" (lm 0xac47).
//AI - Trap rule (lm 0x81e4, not emitted): guard is trapEvent==1 && (view rect
//AI   x10-150/y20-100 || marker rect x310-350/y139-151); it branches on the
//AI   v2fac var (DS:0x2fac), which is only ever written 0 (game reset), so
//AI   both branches are dead - the rule plays an effect and falls through.
//AI - Room 52's two click rules chain to BJ.EXE (blackjack minigame);
//AI   implemented inline via startBlackjack (the original's v1954:=1
//AI   chain-return code write is not modeled, see lh2state.h).
//AI - Rooms 22/25 zombie rule: the original plays a 3-frame ZOMBIE1/2/3.PIX
//AI   animation at (86,59) before the message; only the message is emitted.
//AI - Rooms 16/17 inherit their background group (no loader block), so their
//AI   group-guarded rules are emitted with runtime backgroundGroup checks.
//AI - Hub (lm 0xafc) side effects on every pass, for the room-enter wiring:
//AI   arriving at rooms 23/26 resets axeFellow=0; a stale group==5 clears
//AI   DS:0x18bc/DS:0x18c0; targets 0/1/>49 set group=0 and skip the maze table.
//AI - Open question: the maze table has (15,2)->16, but no go rule sets
//AI   passageFlag=2 in room 15 (group 5 only sets 1) - room 16's entry is
//AI   likely a mid-region (open/operate) rule that jumps to the hub with a
//AI   stale passageFlag=2 (arriving from room 14). Mid-region handlers are
//AI   not yet extracted.
//AI 
//AI take() rules are machine-extracted from the take-handler IF chain in
//AI LASTHALF.EXE (lm 0x7204-0x7f75), same idiom as the go chain (capture-trio
//AI conditions, jcc action / jmp next per rule, first match wins). Each rule
//AI carries its lm address in a comment. Handler-level rules that are not
//AI per-room live in Command::runTake (command.cpp): the inventory-strip
//AI rule (lm 0x7379, "If it's in your inventory, you already have it!"), the
//AI view-screen boundary (tail lm 0x7eca, "You can't use the TAKE command
//AI outside of the view screen!") and the no-match fallback (lm 0x7f61,
//AI "You can't take that!" - identical text to game 1). Rects use the
//AI original's exclusive bounds as Rect(low, low, high, high) - same accepted
//AI 1px lower-edge deviation as examine()/go().
//AI
//AI take-handler caveats:
//AI - One-shot draws in the original actions (BLOAD via RT3E_26, PUT via
//AI   RT3E_137, blit via RT3E_88, e.g. BAGGIRL.PIX @(405,55) lm 0x7424) are
//AI   subsumed by the engine redraw plus the inventory slot pending-quirk
//AI   promotion; they are not emitted.
//AI - Sound/animation calls in some actions (RT3E_132/133/134 in the room-3
//AI   girl and room-200 flute takes) are not yet wired.
//AI - The book (lm 0x732a) and map (lm 0x751e) takes jump to a shared
//AI   continuation (lm 0x2aa7) that writes DS:0x23d4 (=1.0) and
//AI   DS:0x193a=[DS:0x19c6] plus conditional BLOADs; these vars are not yet
//AI   mapped, so only the item-var write is emitted (open question).
//AI - The red-key rule (lm 0x72c6, action lm 0x7ee3) covers the seven
//AI   ROM005.PIX maze rooms (9/15/24/31/41/42/47) with backgroundGroup==5;
//AI   it is emitted once as takeMazeKey() below and called from each maze
//AI   room's take(). The original also sets the write-only flag DS:0x192e
//AI   (no readers anywhere in the listing) - not emitted.
//AI - Room 62's woman event uses the LH2State field womanEvent
//AI   (DS:0x2b82); the WOMAN1.PIX @(170,79) take one-shot (lm 0x75a2-0x75ec)
//AI   is emitted as an AnimSeq plus the visit-scoped woman1Visible overlay
//AI   in Room2_62::drawSprites (see the command-handler animation note below).
//AI
//AI open() rules are machine-extracted from the open-handler IF chain in
//AI LASTHALF.EXE (lm 0xac50-0xb494), same idiom as the go/take chains
//AI (capture-trio conditions, first match wins; a few direct-branch rules
//AI without trios). Rules whose original chain position precedes the
//AI unguarded coconut rule (lm 0xb0a4) live in the room classes below
//AI (rooms 49/92/90/94); all other rules - the global ones (book page
//AI prompts lm 0xae72/0xb0bd, coconut lm 0xb0a4, rum lm 0xb1c4) and the
//AI room-200/100/67 rules (lm 0xb139/0xb225/0xb350), whose original
//AI positions are AFTER the coconut - live in Command::runOpen2
//AI (command.cpp) in exact original order, with explicit room compares
//AI for the room-gated ones (same pattern as runSpeak2). The fallback
//AI (lm 0xb3a4, "You can't open that!" - identical text to game 1) is
//AI there too. The book page prompt is a numeric input modal
//AI (LasthalfEngine::_bookPageInput) whose submit logic is
//AI Command::runOpenBookPage. Rects use the original's exclusive bounds
//AI as Rect(low, low, high, high) - same accepted 1px lower-edge
//AI deviation as examine()/go()/take().
//AI
//AI open-handler caveats:
//AI - Coconut rule (lm 0xb0a4) has NO room/rect guard in the original
//AI   (direct je/jmp, user-confirmed): any OPEN click anywhere opens a
//AI   whole coconut (coconut 2->3, pending draw settling to 4 = broken in
//AI   half), preempting every rule below it in the chain (book==4/6
//AI   prompt, room-200 coffin, rum, room-100 snooping, room-67 chest).
//AI   Replicated exactly, including the chain position.
//AI - Room-49 door rules (lm 0xac50/0xace6) erase the closed door with a
//AI   filled black rect (121,79)-(186,160) because the original's
//AI   post-command reload (jmp 0x2aa7) does not repaint the view area;
//AI   replicated via the visit-scoped LH2State::beggarDoorErased flag
//AI   (fillRect in Room2_49::drawSprites, cleared on room change). The
//AI   composer draws DOORCLSD.PIX unconditionally in room 49 (guard is
//AI   room==49 only, lm 0x368b), so on room re-entry the closed door
//AI   reappears while beggarDoor==2 - original quirk, replicated.
//AI - Room-67 chest rule (lm 0xb350) plays the 3-frame CHEST1/2/3.PIX
//AI   animation @(44,92) (2000-iteration waits, sequence repeated 3x) and
//AI   moves to room 66 (death) with turn increment - emitted as AnimSeq +
//AI   targetRoom. The game-2 death query itself is a pre-existing gap.
//AI - One-shot PUTs in the room-94 fridge (lm 0xb086) and room-200 coffin
//AI   (lm 0xb19d) rules are subsumed by the engine's unconditional
//AI   post-command redraw via the existing drawSprites state guards.
//AI
//AI NOT yet extracted (future work, see per-room notes):
//AI - close()/operate() handlers and the death flow
//AI   (the original implements these as large IF chains in LASTHALF.EXE:
//AI   close lm 0xb494+, operate lm 0xb84c+, death flow lm 0xda5b+; open lm
//AI   0xac50-0xb494, hit lm 0xd644+ and speak lm 0xcf81-0xd641 are extracted,
//AI   see the sections above and command.cpp)
//AI - door hotspots
//AI - drawSprites(): batches 1+2 emitted (static composer overlays plus the
//AI   room-62/72 variant rolls and the room-94 fridge one-shot, each paired
//AI   with its loader-chain guard or handler; see the per-room //AI comments
//AI   with lm references). The overlay model was machine-extracted from
//AI   LASTHALF.EXE: loader chain lm 0x2aa7-0x30a8 loads guarded PIX files
//AI   into shared buffers (background 0x19be, overlay A 0x23d8, overlay B
//AI   0x255e, inventory 0x2832, cursor 0x2b30), the redraw composer (lm
//AI   0x320c-0x444a) and main loop (lm 0x513c-0x6491) draw them via
//AI   RT3E_137 (position) + RT3E_88 (blit, mode 3 = PSET, mode 4 = XOR).
//AI   Still NOT emitted:
//AI   - per-frame flicker/counter systems (deferred animation quirks):
//AI     room 64 counter DS:0x2b86 (JAIL1/JAIL2 @(55,77) at ==50/==100) +
//AI     EYES.PIX scare roll DS:0x2b8a, room 52 ghoul counter DS:0x2b9a
//AI     (GHOUL1/2/3 @(56/57,70), writes room52RingEvent lm 0x5936), room 69
//AI     roll DS:0x2b9e (BLOND1/2 @(44,56)), room 74 roll DS:0x2baa
//AI     (SHOVEL1/2 @(125,69), guard DS:0x2ba6), room 101 roll DS:0x2ba2
//AI     (HAND1/2/3 @(158,136)), torch flicker counter DS:0x2b6e
//AI     (TORCH1/2 @(67,91) at ==10/==20), global random event DS:0x2b6e
//AI   - DS:0x26de (room 94 composer FRIDG block @(183,59)) and DS:0x26e2
//AI     (room 101 HAND guards) are never written in LASTHALF.EXE or
//AI     EXAM2.EXE - dead vars; the fridge's real draw is the open-handler
//AI     one-shot now replicated via door94Fridge, room 101's static HAND2
//AI     draw fires unconditionally in the original (guard var always 0)
//AI   - command-handler one-shot draws in the NOT-yet-extracted chains
//AI     (close lm 0xb494+, operate lm 0xb84c+, death flow lm 0xda5b+):
//AI     TRAPDOOR, HEAD, FLUTE, BAGGIRL2, ZOMBIE4, VOLCANO1/2+VOLCANO, VAMP2,
//AI     LIGHTING/LIGHTN2, GHST1/2, TORCH2 etc. The open chain's one-shots
//AI     (lm 0xac50-0xb494) are emitted: CHEST1/2/3 @(44,92) as the room-67
//AI     open AnimSeq, the room-49 black-rect erase as beggarDoorErased
//AI     fillRect, the fridge/coffin PUTs subsumed by the redraw.
//AI     Emitted already (AnimSeq player, LasthalfEngine::playAnim - transient
//AI     frame sequences with busy-wait delays, played blocking before the
//AI     result's state effects): room-59 examine/go PILE1/2/3 @(194,98),
//AI     room-63 take PHAN1/2/3 @(181,73), room-3 hit HOLE1/2/3, rooms 22/25
//AI     go ZOMBIE1/2/3 @(86,59), room-62 take WOMAN1 @(170,79), room-65
//AI     speak BALL1/2 sparkle @(146,107)/(148,111). Their last frames that
//AI     persist until room change in the original are replicated via the
//AI     visit-scoped hole3Visible/zombieVisible/woman1Visible overlays.
//AI   - mode-4 XOR flicker/cursor hide-restore pairs, background-restore
//AI     erases, and the room-91 ghost per-frame animation
//AI - death() triggers (rooms whose description is a death text are noted)
//AI 
//AI Rooms 16, 17 and 53 have a nullptr pix: the original has no background
//AI loader block for them, so they inherit the previous room's background
//AI (and description group). The engine must replicate that inheritance when
//AI this file is wired in.
//AI 
//AI Room 54 references CAVE3.PIX, which is the one data file of the 152
//AI referenced by LASTHALF.EXE that is missing from the current game
//AI directory - the original load fails silently and the previous background
//AI remains. Worth checking the original disk.
//AI 
//AI The original also uses a sentinel "room 500" (never a real room): it
//AI loads HAND2.PIX into a sprite buffer for the inventory/hand view.
//AI 
//AI State variables referenced in the per-room notes live at fixed DS addresses
//AI in the original; they are mapped to LH2State fields in lh2state.h
//AI (DS address noted per field).

//AI "You already have a coconut!" - the original has five separate copies of
//AI this string (desc@DS:0x2e34/0x2e54/0x2e74/0x2e94/0x2eb8), one per coconut
//AI take rule; one constant here.
static const char kTakeMsgCoconut[] = "You already have a coconut!";

//AI Shared take rule for the ROM005.PIX maze rooms (red key): take chain
//AI lm 0x72c6, action lm 0x7ee3. The key sits at the same spot in the shared
//AI maze background, so every maze room accepts the take; the original
//AI condition is backgroundGroup==5 && keyColor==0 && room in
//AI {9,15,24,31,41,42,47} && cursor x 170-220 / y 150-200. Also sets the
//AI write-only flag DS:0x192e (no readers in the listing) and one-shot draws
//AI (subsumed by the engine redraw) - neither emitted.
static bool takeMazeKey(LH2State &gs, int x, int y, CommandResult &r) {
	const int room = gs.currentRoom;
	if (gs.backgroundGroup == 5 && gs.keyColor == 0 &&
		(room == 9 || room == 15 || room == 24 || room == 31 || room == 41 ||
		 room == 42 || room == 47) &&
		Common::Rect(170, 150, 220, 200).contains(x, y)) {
		gs.keyColor = 1;
		r.incrementTurn = true;
		return true;
	}
	return false;
}

//AI Dog event room-picture swap: the group-4 loader BLOADs DOG.PIX (a full
//AI 289x167 room picture, same geometry as ROM004.PIX - a replacement, not
//AI an overlay) when dogHead==1 && dogEventStage!=3 (gate lm 0x2430-0x2452,
//AI BLOAD lm 0x244f). Room 3 never gets the DOG.PIX BLOAD (loader room!=3
//AI gate lm 0x2402-0x240b skips the whole roll block). Deviation: the
//AI original's picture buffer persists once loaded, so dousing and
//AI relighting the torch inside a dog room keeps DOG.PIX on screen there;
//AI the engine re-evaluates the gate on every redraw.
static const char *dogEventPix(const LH2State &gs, const char *base) {
	return (gs.dogHead == 1 && gs.dogEventStage != 3) ? "DOG.PIX" : base;
}

//AI Dog event description variant (description dispatch blocks lm
//AI 0x47ab-0x4831): block 2 (dogHead==1 && stage!=3) prints line 7 and
//AI sets dogEventStage:=2 (the encounter-arming side effect); block 1
//AI (dogHead==0 || stage==3) prints the normal line 6. On a failed roll
//AI (dogHead==2, stage 0/2) the original prints NO description (the
//AI dispatch resets its line var to 0.0 at lm 0x4645 and no block fires);
//AI user-approved deviation: the engine keeps the normal line 6 text
//AI there. The stage:=2 write happens here (not in enterRoom) because the
//AI original sets it in the description dispatch, which also runs on
//AI later re-prints; it is idempotent.
static const char *dogEventDescription(LH2State &gs, const char *base) {
	if (gs.dogHead == 1 && gs.dogEventStage != 3) {
		gs.dogEventStage = 2;
		return "It's the caretaker's dog... Holding the caretaker's HEAD! The head speaks; 'I ambut just a "
			"head; but the other three know; a taste of a  ring will let you go!'";
		//AI was kDogEventLine (TEXT2.DAT line 7, verbatim incl. original spacing)
	}
	return base;
}


//AI ----- room 0 — Strange Room  -----
//AI Overlays: LIGHTING.PIX, LIGHTN2.PIX (room-0 guards). Opening room; state var DS:0x18fa==1
//AI triggers an extra effect (RT3E_74).
//AI Exit markers: lm 0x3dfc (11x11 boxes, see header)
class Room2_0 : public Room {
public:
	Room2_0() : Room(
		2, 0,
		"Strange Room ",
		"ROM000.PIX",
		"The surroundings around you are unfamiliar as the last thing you remember is a  beautiful girl "
		"taking you through a stone doorway into darkness. You must of    blacked out; because somehow "
		"you ended up here.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		if (_gs2->book == 0) POI(200, 120, 250, 160, "There is a book inside the bookcase.")
		POI(100, 20, 220, 120, "Lightning illuminates the sky.")
		POI(20, 20, 100, 120, "A strange painting decors this room.")
		POI(200, 50, 250, 120, "A plant rests on the cabinet.")
		POI(150, 160, 200, 180, "A ladder leads downward through an open hole.")
		POI(246, 56, 280, 180, "This doorway seems to be boarded up for some unknown reason.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8018
		if (Common::Rect(100, 120, 200, 180).contains(x, y)) {
			r.targetRoom = 1;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x81d4
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 1;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Book take (chain lm 0x7325, action lm 0x732a): the room-0 bookcase.
		//AI Original also sets the write-only flag DS:0x192e and jumps to the
		//AI shared continuation lm 0x2aa7 (writes DS:0x23d4/DS:0x193a,
		//AI conditional BLOADs) - not yet mapped, only the item write emitted.
		if (Common::Rect(180, 100, 250, 140).contains(x, y) && _gs2->book == 0) {
			_gs2->book = 1;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A redraw lm 0x321b-0x3250): room 0 loads
	//AI LASTHAF5.PIX into the 0x19be area (lm 0x323b) and draws it via arg
	//AI block 0x1852 at (0,187), mode 3 (PSET). Unconditional in room 0.
	//AI Region-B lightning (lm 0x53b4-0x554e): on a 1/300 roll the
	//AI original plays a 4-frame burst alternating LIGHTING.PIX/
	//AI LIGHTN2.PIX at (121,77); the engine spreads it over 4 animation
	//AI ticks (lightningFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		g.drawSprite("LASTHAF5.PIX", 0, 187);
		if (_gs2->anim.lightningFrame == 1 || _gs2->anim.lightningFrame == 3)
			g.drawSprite("LIGHTING.PIX", 121, 77);
		else if (_gs2->anim.lightningFrame == 2 || _gs2->anim.lightningFrame == 4)
			g.drawSprite("LIGHTN2.PIX", 121, 77);
	}

};

//AI ----- room 1 — Passage -----
//AI Corridor with wooden ladder (ROM001.PIX).
//AI Exit markers: lm 0x3e47 (11x11 boxes, see header)
class Room2_1 : public Room {
public:
	Room2_1() : Room(
		2, 1,
		"Passage",
		"ROM001.PIX",
		"You are located below the house in a dungeon-like corridor where there is a woodladder here "
		"leading up into darkness. It is made from oak; but doesn't look     too sturdy.",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(150, 20, 200, 160, "Nothing special about the wood ladder.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x83dc
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 0;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8443
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 2;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 2 — Passage -----
//AI Background group 2. ROM202.PIX shows the red-lit passage to the left.
//AI Exit markers: lm 0x3eb7, lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_2 : public Room {
public:
	Room2_2() : Room(
		2, 2,
		"Passage",
		"ROM202.PIX",
		"This dungeon passage travels left.",
		{
			Common::Rect(315, 160, 326, 171),
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(1, 46, 55, 180, "There is a strange red illumination coming from this doorway.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x84ad
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(310, 155, 330, 180).contains(x, y)) {
			r.targetRoom = 200;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8517
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(1, 30, 120, 180).contains(x, y)) {
			r.targetRoom = 200;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (2,1) -> 1;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 1;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (2,2) -> 3;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 3;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 3 — Passage -----
//AI Group 4. Primary: line 5, printed inline with a GIRL.V2 scream when state var DS:0x18f6==0
//AI (initial). Variants via the group-4 dog blocks (lm 0x47ab-0x4831): line 6
//AI when var 0x18e2==0 or 0x18e6==3, line 7 (caretaker's dog with the HEAD,
//AI see kDogEventLine) when var 0x18e2==1 and var 0x18e6!=3 - which also sets
//AI 0x18e6:=2. Room 3 itself never rolls 0x18e2 (loader room!=3 gate lm
//AI 0x2402), so the line-7 variant here only fires on a dogHead==1 carried
//AI over from another passage room; room 3 also never gets the DOG.PIX
//AI background. Overlays: HOLE1.PIX always; HOLE2.PIX only when group!=5.
//AI Exit markers: lm 0x3f84 (group guard) (11x11 boxes, see header)
class Room2_3 : public Room {
public:
	Room2_3() : Room(
		2, 3,
		"Passage",
		"ROM004.PIX",
		"This passage ends directly in front of you and splits into two directions       leading both "
		"left and right. You can notice a faint sound behind the wall. It   sounds  as if someone is "
		"calling out for help...",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		if (_gs2->girlState == 0 && _gs2->room3Wall == 1) POI(118, 88, 207, 171, "There is a chained little girl in there!")
		if (_gs2->girlState == 0 && _gs2->room3Wall == 0) POI(50, 20, 250, 180, "There is a strange sound coming from within the wall.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75), no cursor rect: fires on any GO
		//AI command in a group-4 room; original also checks group==4 at
		//AI runtime (statically true here via the loader)
		if (_gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8700
		//AI original: click sets passageFlag=1 (lm 0x8700, group 4
		//AI guard), then the maze table (3,1) -> 2;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 2;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8760
		//AI original: click sets passageFlag=2 (lm 0x8760, group 4
		//AI guard), then the maze table (3,2) -> 4;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 4;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x87c0
		//AI original: click sets passageFlag=3 (lm 0x87c0, group 4
		//AI guard), then the maze table (3,3) -> 5;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 5;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Bag girl take (chain lm 0x73f2, action lm 0x73f7): the chained girl
		//AI in the room-3 wall (room3Wall==1). Original also BLOADs BAGGIRL.PIX,
		//AI PUTs it @(405,55) (lm 0x7424) and plays RT3E_132/133/134 calls -
		//AI draw subsumed by the redraw, sounds not yet wired.
		if (Common::Rect(127, 81, 200, 152).contains(x, y) && _gs2->room3Wall == 1) {
			_gs2->girlState = 1;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	bool hit(int x, int y, CommandResult &r) override {
		//AI Hit chain rule 1 (cond lm 0xd69b, action lm 0xd9b0-0xda58): hitting
		//AI the wall before the girl is freed (room3Wall==0). Animation:
		//AI HOLE1.PIX @(128,105) via buffer A, HOLE2.PIX @(125,105) via buffer
		//AI B, HOLE3.PIX @(106,92) via the 0x19be buffer (BLOAD lm 0xd9c6,
		//AI desc@DS:0x3fca), busy-waits of 100/100 iterations after the first
		//AI two frames (counter DS:0x2f4a vs limit DS:0x1f0a=100.0), no wait
		//AI after the last frame; then room3Wall=1.0 (lm 0xda4f). NOT a death
		//AI (the SAY/death-tune code at lm 0xda5b+ is a separate region, not
		//AI part of this action). The last frame persists on screen until room
		//AI change in the original - replicated via the hole3Visible flag.
		if (Common::Rect(20, 20, 270, 160).contains(x, y) && _gs2->room3Wall == 0) {
			setAnimSeq(r.anim, {
				{ "HOLE1.PIX", 128, 105, 100 },
				{ "HOLE2.PIX", 125, 105, 100 },
				{ "HOLE3.PIX", 106, 92, 0 },
			});
			_gs2->room3Wall = 1;
			_gs2->hole3Visible = 1;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI State-dependent description (original description dispatch lm
	//AI 0x46e1-0x4766 + dog blocks lm 0x47ab-0x4831): TEXT2.DAT line 5
	//AI (the constructor text) prints only while the wall is intact
	//AI (group==4 && room==3 && room3Wall==0, as an inline print with a
	//AI wait and the GIRL.V2 voice); once the wall is broken
	//AI (room3Wall==1) the room falls through to the group-4 dog blocks,
	//AI same as the other passage rooms (dogEventDescription, line 6
	//AI base text). Room 3 never rolls dogHead itself (loader gate lm
	//AI 0x2402), so the dog variant fires only on a carried dogHead==1.
	const char *getDescription() const override {
		if (_gs2->room3Wall == 0)
			return baseDescription();
		return dogEventDescription(*_gs2, "This passage travels either left or right.");
	}

	//AI Room-3 wall hole overlay: the hit rule's last animation frame
	//AI (HOLE3.PIX @(106,92)) persists until room change in the original
	//AI (the composer draws no hole on re-entry - room3Wall only gates
	//AI rules); visit-scoped flag cleared in LH2Logic::enterRoom, except
	//AI with Original Behaviour disabled, where the hole and the girl's
	//AI eyes persist on re-entry until she is taken (user request).
	//AI After the girl is taken (girlState!=0) the original erases her eyes
	//AI with a filled black rect (149,108)-(172,115) inclusive (take action
	//AI lm 0x742f-0x7449: fn132/133/134 rect draw, color 0, filled); the
	//AI eyes sit at abs x153-167/y112-113 inside HOLE3.PIX @(106,92).
	void drawSprites(RoomGraphics &g) const override {
		if (!_gs2->hole3Visible)
			return;
		g.drawSprite("HOLE3.PIX", 106, 92);
		if (_gs2->girlState != 0)
			g.fillRect(149, 108, 24, 8, 0);
	}
};

//AI ----- room 4 — Passage -----
//AI Group 3. Overlay: STAKE.PIX.
//AI Exit markers: lm 0x3f4e (group guard) (11x11 boxes, see header)
class Room2_4 : public Room {
public:
	Room2_4() : Room(
		2, 4,
		"Passage",
		"ROM003.PIX",
		"This dungeon passage travels right.",
		{
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		if (_gs2->stake == 0) POI(30, 100, 200, 160, "It looks like a wooden stake.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8640
		//AI original: click sets passageFlag=1 (lm 0x8640, group 3
		//AI guard), then the maze table (4,1) -> 3;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 3;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x86a0
		//AI original: click sets passageFlag=2 (lm 0x86a0, group 3
		//AI guard), then the maze table (4,2) -> 6;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 6;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Stake take (chain lm 0x7e65, action lm 0x7e6a). Original also does
		//AI one-shot draws and jumps to continuation lm 0x3202 (not mapped).
		if (Common::Rect(100, 140, 150, 160).contains(x, y) && _gs2->stake == 0) {
			_gs2->stake = 1;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x35b0-0x35e1): room 4 && stake == 0
	//AI draws buffer-B STAKE.PIX (loader lm 0x2e55-0x2e63) at (100,150), mode 3.
	//AI stake == 0 = stake still lying in the room.
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->stake == 0)
			g.drawSprite("STAKE.PIX", 100, 150);
	}

};

//AI ----- room 5 — Passage -----
//AI Group 3. Overlay: BEGGAR.PIX.
//AI Exit markers: lm 0x3f4e (group guard) (11x11 boxes, see header)
class Room2_5 : public Room {
public:
	Room2_5() : Room(
		2, 5,
		"Passage",
		"ROM003.PIX",
		"This dungeon passage travels right.",
		{
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(170, 70, 290, 180, "The beggar sits, holding out a tin can.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8640
		//AI original: click sets passageFlag=1 (lm 0x8640, group 3
		//AI guard), then the maze table (5,1) -> 3;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 3;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x86a0
		//AI original: click sets passageFlag=2 (lm 0x86a0, group 3
		//AI guard), then the maze table (5,2) -> 7;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 7;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x35ea-0x3605): room 5 draws buffer-A
	//AI BEGGAR.PIX (loader lm 0x2d74-0x2d82) at (180,114), mode 3.
	//AI Unconditional in room 5 (no state guard in the original).
	void drawSprites(RoomGraphics &g) const override {
		g.drawSprite("BEGGAR.PIX", 180, 114);
	}

	bool operate(int x, int y, CommandResult &r) override {
		//AI Operate chain rule O4 (cond lm 0xb976, action lm 0xb9d8): ANY
		//AI selected item on the beggar rect x(200,250) y(50,170) strict
		//AI -> "No! You will need it more than I." (desc@DS:0x33c2) +
		//AI deselect (via the never-written gap var DS:0x33e8, value 0.0)
		//AI + loader jump lm 0x2aa7 (no turn).
		if (Common::Rect(200, 50, 250, 170).contains(x, y) && _gs2->selectedItem != 0) {
			_gs2->selectedItem = 0;
			r.message = "No! You will need it more than I.";  //AI was kOperate2NeedItMore (DS:0x33c2)
			r.graphicsReload = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 6 — Passage -----
//AI Group 2.
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_6 : public Room {
public:
	Room2_6() : Room(
		2, 6,
		"Passage",
		"ROM002.PIX",
		"This dungeon passage travels left.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (6,1) -> 4;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 4;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (6,2) -> 8;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 8;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 7 — Passage -----
//AI Group 6 (DUNGEON.PIX: dark archway + torch overlay). Overlays: PILE1.PIX/PILE2.PIX (state-
//AI conditional). Loader also sets DS:0x20ee=1.0.
//AI Exit markers: lm 0x3e47 (group guard), lm 0x3e93 (11x11 boxes, see header)
class Room2_7 : public Room {
public:
	Room2_7() : Room(
		2, 7,
		"Passage",
		"DUNGEON.PIX",
		"This passage reveals a large dark doorway up ahead. It appears to be leading    into darkness "
		"with a lit torch at it's entry way.",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
			Common::Rect(340, 150, 351, 161),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8893
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(339, 149, 351, 161).contains(x, y)) {
			r.targetRoom = 60;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x890e
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(20, 50, 140, 181).contains(x, y)) {
			r.targetRoom = 60;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8a6d
		//AI original: click sets passageFlag=1 (lm 0x8a6d, group 6
		//AI guard), then the maze table (7,1) -> 5;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 5;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8acd
		//AI original: click sets passageFlag=2 (lm 0x8acd, group 6
		//AI guard), then the maze table (7,2) -> 18;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 18;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x32ac-0x32e0): backgroundGroup == 6
	//AI && group6Flag == 1 draws buffer-A TORCH1.PIX (loader lm 0x2b18-0x2b3f)
	//AI at (67,91), mode 3 - the torch overlay in the DUNGEON.PIX/ROM006.PIX
	//AI rooms while group6Flag == 1. Runtime group guard like the original.
	//AI Region-B flicker (lm 0x5a9d-0x5b02): once group6Flag advances to 5
	//AI the per-frame counter alternates TORCH1.PIX/TORCH2.PIX at (67,91)
	//AI (torchFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 1)
			g.drawSprite("TORCH1.PIX", 67, 91);
		else if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 5)
			g.drawSprite(_gs2->anim.torchFrame == 2 ? "TORCH2.PIX" : "TORCH1.PIX", 67, 91);
	}

};

//AI ----- room 8 — Passage -----
//AI Group 4. Variant: line 7 + DOG.PIX background in the random dog event (var 0x18e2==1, var
//AI 0x18e6!=3).
//AI Exit markers: lm 0x3f84 (group guard) (11x11 boxes, see header)
class Room2_8 : public Room {
public:
	Room2_8() : Room(
		2, 8,
		"Passage",
		"ROM004.PIX",
		"This passage travels either left or right.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Dog event variants (helpers above): DOG.PIX picture and the
	//AI line-7 description with its dogEventStage:=2 side effect while
	//AI dogHead==1 && dogEventStage!=3.
	const char *getPixFile() const override { return dogEventPix(*_gs2, basePixFile()); }
	const char *getDescription() const override { return dogEventDescription(*_gs2, baseDescription()); }

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75), no cursor rect: fires on any GO
		//AI command in a group-4 room; original also checks group==4 at
		//AI runtime (statically true here via the loader)
		if (_gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8700
		//AI original: click sets passageFlag=1 (lm 0x8700, group 4
		//AI guard), then the maze table (8,1) -> 6;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 6;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8760
		//AI original: click sets passageFlag=2 (lm 0x8760, group 4
		//AI guard), then the maze table (8,2) -> 9;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 9;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x87c0
		//AI original: click sets passageFlag=3 (lm 0x87c0, group 4
		//AI guard), then the maze table (8,3) -> 10;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 10;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 9 — Passage -----
//AI Group 5 (dead-end wall).
//AI Exit markers: lm 0x3dfc (group guard) (11x11 boxes, see header)
class Room2_9 : public Room {
public:
	Room2_9() : Room(
		2, 9,
		"Passage",
		"ROM005.PIX",
		"This dungeon passage ends; giving you only one option... Going Back!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8820
		//AI original: click sets passageFlag=1 (lm 0x8820, group 5
		//AI guard), then the maze table (9,1) -> 8;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 8;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Red key rule, shared by all ROM005.PIX maze rooms (see takeMazeKey
		//AI above; take chain lm 0x72c6, action lm 0x7ee3).
		return takeMazeKey(*_gs2, x, y, r);
	}

	//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
	//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
	//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
	//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
	//AI like the original composer (rooms 16/17 inherit their group).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

};

//AI ----- room 10 — Passage -----
//AI Group 3.
//AI Exit markers: lm 0x3f4e (group guard) (11x11 boxes, see header)
class Room2_10 : public Room {
public:
	Room2_10() : Room(
		2, 10,
		"Passage",
		"ROM003.PIX",
		"This dungeon passage travels right.",
		{
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8640
		//AI original: click sets passageFlag=1 (lm 0x8640, group 3
		//AI guard), then the maze table (10,1) -> 8;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 8;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x86a0
		//AI original: click sets passageFlag=2 (lm 0x86a0, group 3
		//AI guard), then the maze table (10,2) -> 11;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 11;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 11 — Passage -----
//AI Group 2.
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_11 : public Room {
public:
	Room2_11() : Room(
		2, 11,
		"Passage",
		"ROM002.PIX",
		"This dungeon passage travels left.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (11,1) -> 10;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 10;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (11,2) -> 12;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 12;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 12 — Passage -----
//AI Group 4. Variant: line 7 + DOG.PIX background in the random dog event.
//AI Exit markers: lm 0x3f84 (group guard) (11x11 boxes, see header)
class Room2_12 : public Room {
public:
	Room2_12() : Room(
		2, 12,
		"Passage",
		"ROM004.PIX",
		"This passage travels either left or right.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Dog event variants (helpers above): DOG.PIX picture and the
	//AI line-7 description with its dogEventStage:=2 side effect while
	//AI dogHead==1 && dogEventStage!=3.
	const char *getPixFile() const override { return dogEventPix(*_gs2, basePixFile()); }
	const char *getDescription() const override { return dogEventDescription(*_gs2, baseDescription()); }

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75), no cursor rect: fires on any GO
		//AI command in a group-4 room; original also checks group==4 at
		//AI runtime (statically true here via the loader)
		if (_gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8700
		//AI original: click sets passageFlag=1 (lm 0x8700, group 4
		//AI guard), then the maze table (12,1) -> 11;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 11;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8760
		//AI original: click sets passageFlag=2 (lm 0x8760, group 4
		//AI guard), then the maze table (12,2) -> 13;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 13;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x87c0
		//AI original: click sets passageFlag=3 (lm 0x87c0, group 4
		//AI guard), then the maze table (12,3) -> 14;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 14;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 13 — Passage -----
//AI Group 5.
//AI Exit markers: lm 0x3dfc (group guard) (11x11 boxes, see header)
class Room2_13 : public Room {
public:
	Room2_13() : Room(
		2, 13,
		"Passage",
		"ROM005.PIX",
		"This dungeon passage ends; giving you only one option... Going Back!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8820
		//AI original: click sets passageFlag=1 (lm 0x8820, group 5
		//AI guard), then the maze table (13,1) -> 12;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 12;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
	//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
	//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
	//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
	//AI like the original composer (rooms 16/17 inherit their group).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

};

//AI ----- room 14 — Passage -----
//AI Group 2.
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_14 : public Room {
public:
	Room2_14() : Room(
		2, 14,
		"Passage",
		"ROM002.PIX",
		"This dungeon passage travels left.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (14,1) -> 12;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 12;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (14,2) -> 15;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 15;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 15 — Passage -----
//AI Group 5. Go: marker (350,195) -> room 14 (maze (15,1)); the maze table also has (15,2)->16
//AI but no go rule sets passageFlag=2 here - room 16's entry is an open question (see header).
//AI Exit markers: lm 0x3dfc (group guard) (11x11 boxes, see header)
class Room2_15 : public Room {
public:
	Room2_15() : Room(
		2, 15,
		"Passage",
		"ROM005.PIX",
		"This dungeon passage ends; giving you only one option... Going Back!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8820
		//AI original: click sets passageFlag=1 (lm 0x8820, group 5
		//AI guard), then the maze table (15,1) -> 14;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 14;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Red key rule, shared by all ROM005.PIX maze rooms (see takeMazeKey
		//AI above; take chain lm 0x72c6, action lm 0x7ee3).
		return takeMazeKey(*_gs2, x, y, r);
	}

	//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
	//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
	//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
	//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
	//AI like the original composer (rooms 16/17 inherit their group).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

};

//AI ----- room 16 — Passage -----
//AI No background loader block in the original: the previous room's background and group are
//AI inherited (go handler jumps to the loader at lm 0x219d which has no match for room 16).
//AI Connects to room 15. Description comes from the inherited group. Engine wiring must keep
//AI the previous room's pix.
class Room2_16 : public Room {
public:
	Room2_16() : Room(
		2, 16,
		"Passage",
		nullptr,
		nullptr
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75); room 16 inherits its background group,
		//AI so the original group==4 check is emitted as a runtime check
		if (_gs2->backgroundGroup == 4 && _gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x857f
		//AI all groups 2-7 set passageFlag=1 on this rect (lm 0x857f-0x8b2d);
		//AI maze table (16,1) -> 15. Room 16 inherits its group (no loader
		//AI block), so the group guard is a runtime check. Other marker rects
		//AI set passageFlag values with no maze entry for room 16 - the
		//AI original reloads the same room there (no move emitted)
		if (Common::Rect(349, 194, 361, 211).contains(x, y) && _gs2->backgroundGroup >= 2 && _gs2->backgroundGroup <= 7) {
			r.targetRoom = 15;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	bool hit(int x, int y, CommandResult &r) override {
		//AI Hit chain rule 2 (cond lm 0xd6fe, action lm 0xd754): any hit inside
		//AI the view moves to room 79. Room 79 has no content in the original
		//AI either - no loader block (chain lm 0x219d), no room-name entry
		//AI (chain lm 0xb73) and no description-dispatch entry (lm 0x4640-0x4f05);
		//AI verified via the deduplicated const pool (79.0 exists only at
		//AI DS:0x2c78, referenced only at lm 0x6893/0xb877/0xd756). The original
		//AI keeps the previous background there; the engine stub Room2_79
		//AI mirrors that with an inherited background (nullptr pix). Also
		//AI reachable via an OPERATE rule (lm 0xb84c, guard var DS:0x33a0 never
		//AI written = dead in the original).
		if (Common::Rect(2, 20, 290, 186).contains(x, y)) {
			r.targetRoom = 79;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 17 — Passage -----
//AI No background loader block: background/group inherited. Go handler: room 17 -> room 7 when
//AI var DS:0x199c==1. Engine wiring must keep the previous room's pix.
class Room2_17 : public Room {
public:
	Room2_17() : Room(
		2, 17,
		"Passage",
		nullptr,
		nullptr
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75); room 17 inherits its background group,
		//AI so the original group==4 check is emitted as a runtime check
		if (_gs2->backgroundGroup == 4 && _gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x857f
		//AI all groups 2-7 set passageFlag=1 on this rect; maze (17,1) -> 7;
		//AI room 17 inherits its group, so the guard is a runtime check
		if (Common::Rect(349, 194, 361, 211).contains(x, y) && _gs2->backgroundGroup >= 2 && _gs2->backgroundGroup <= 7) {
			r.targetRoom = 7;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI groups 2 and 4 set passageFlag=2 on this rect (lm 0x85e1/0x8760);
		//AI maze (17,2) -> 18
		if (Common::Rect(314, 139, 325, 151).contains(x, y) && (_gs2->backgroundGroup == 2 || _gs2->backgroundGroup == 4)) {
			r.targetRoom = 18;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x86a0
		//AI group 3 sets passageFlag=2 on this rect (lm 0x86a0); maze (17,2) -> 18.
		//AI Group 4 sets passageFlag=3 here (lm 0x87c0) but the maze has no
		//AI (17,3) entry - the original reloads the same room in that case
		if (Common::Rect(400, 139, 420, 151).contains(x, y) && _gs2->backgroundGroup == 3) {
			r.targetRoom = 18;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8acd
		//AI group 6 sets passageFlag=2 on this rect (lm 0x8acd); maze (17,2) -> 18
		if (Common::Rect(349, 139, 361, 151).contains(x, y) && _gs2->backgroundGroup == 6) {
			r.targetRoom = 18;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 18 — Passage -----
//AI Group 2. Overlays: PILE1.PIX/PILE2.PIX (state-cond); MAP.PIX when inventory var
//AI DS:0x18ee!=0.
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_18 : public Room {
public:
	Room2_18() : Room(
		2, 18,
		"Passage",
		"ROM002.PIX",
		"This dungeon passage travels left.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(100, 145, 130, 165, "The piece of paper seems to be a map.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (18,1) -> 7;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 7;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (18,2) -> 19;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 19;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Map take (chain lm 0x7519, action lm 0x751e). Original also does
		//AI one-shot draws and jumps to the shared continuation lm 0x2aa7
		//AI (not yet mapped, see Room2_0 note).
		if (Common::Rect(100, 150, 120, 170).contains(x, y) && _gs2->map == 0) {
			_gs2->map = 1;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x3502-0x3533): room 18 && map == 0
	//AI draws buffer-A MAP.PIX (loader lm 0x2b48-0x2b6c) at (100,150), mode 3.
	//AI map == 0 = map still lying in the room (not yet taken).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->map == 0)
			g.drawSprite("MAP.PIX", 100, 150);
	}

};

//AI ----- room 19 — Passage -----
//AI Group 4. Variant: line 7 + DOG.PIX background in the random dog event.
//AI Exit markers: lm 0x3f84 (group guard) (11x11 boxes, see header)
class Room2_19 : public Room {
public:
	Room2_19() : Room(
		2, 19,
		"Passage",
		"ROM004.PIX",
		"This passage travels either left or right.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Dog event variants (helpers above): DOG.PIX picture and the
	//AI line-7 description with its dogEventStage:=2 side effect while
	//AI dogHead==1 && dogEventStage!=3.
	const char *getPixFile() const override { return dogEventPix(*_gs2, basePixFile()); }
	const char *getDescription() const override { return dogEventDescription(*_gs2, baseDescription()); }

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75), no cursor rect: fires on any GO
		//AI command in a group-4 room; original also checks group==4 at
		//AI runtime (statically true here via the loader)
		if (_gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8700
		//AI original: click sets passageFlag=1 (lm 0x8700, group 4
		//AI guard), then the maze table (19,1) -> 18;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 18;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8760
		//AI original: click sets passageFlag=2 (lm 0x8760, group 4
		//AI guard), then the maze table (19,2) -> 20;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 20;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x87c0
		//AI original: click sets passageFlag=3 (lm 0x87c0, group 4
		//AI guard), then the maze table (19,3) -> 25;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 25;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 20 — Passage -----
//AI Group 6.
//AI Exit markers: lm 0x3e47 (group guard), lm 0x3e93 (11x11 boxes, see header)
class Room2_20 : public Room {
public:
	Room2_20() : Room(
		2, 20,
		"Passage",
		"DUNGEON.PIX",
		"This passage reveals a large dark doorway up ahead. It appears to be leading    into darkness "
		"with a lit torch at it's entry way.",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
			Common::Rect(340, 150, 351, 161),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8989
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(339, 149, 351, 161).contains(x, y)) {
			r.targetRoom = 63;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8a05
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(20, 50, 140, 181).contains(x, y)) {
			r.targetRoom = 63;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8a6d
		//AI original: click sets passageFlag=1 (lm 0x8a6d, group 6
		//AI guard), then the maze table (20,1) -> 19;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 19;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8acd
		//AI original: click sets passageFlag=2 (lm 0x8acd, group 6
		//AI guard), then the maze table (20,2) -> 21;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 21;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x32ac-0x32e0): backgroundGroup == 6
	//AI && group6Flag == 1 draws buffer-A TORCH1.PIX (loader lm 0x2b18-0x2b3f)
	//AI at (67,91), mode 3 - the torch overlay in the DUNGEON.PIX/ROM006.PIX
	//AI rooms while group6Flag == 1. Runtime group guard like the original.
	//AI Region-B flicker (lm 0x5a9d-0x5b02): once group6Flag advances to 5
	//AI the per-frame counter alternates TORCH1.PIX/TORCH2.PIX at (67,91)
	//AI (torchFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 1)
			g.drawSprite("TORCH1.PIX", 67, 91);
		else if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 5)
			g.drawSprite(_gs2->anim.torchFrame == 2 ? "TORCH2.PIX" : "TORCH1.PIX", 67, 91);
	}

};

//AI ----- room 21 — Passage -----
//AI Group 3.
//AI Exit markers: lm 0x3f4e (group guard) (11x11 boxes, see header)
class Room2_21 : public Room {
public:
	Room2_21() : Room(
		2, 21,
		"Passage",
		"ROM003.PIX",
		"This dungeon passage travels right.",
		{
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8640
		//AI original: click sets passageFlag=1 (lm 0x8640, group 3
		//AI guard), then the maze table (21,1) -> 20;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 20;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x86a0
		//AI original: click sets passageFlag=2 (lm 0x86a0, group 3
		//AI guard), then the maze table (21,2) -> 22;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 22;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 22 — Passage -----
//AI Group 2. ROM203.PIX shows the axe-wielding fellow blocking the corridor. Primary: line 46
//AI while state var DS:0x1968==0 (initial); line 3 once var 0x1968!=0. With the torch (var
//AI DS:0x197c==1 or 2) an extra message prints after the description: 'An unknown light source
//AI illuminates this corridor...'
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)

//AI Rooms 22/25 axe-fellow go rule animation (cond lm 0x8093, action lm
//AI 0x8098-0x8183): ZOMBIE1/2/3.PIX @(86,59), each frame BLOADed on the fly
//AI into the 0x19be buffer (descs@DS:0x2f32/0x2f4e/0x2f5e), busy-waits of
//AI 1000/1000 iterations after the first two frames (counter DS:0x2f4a vs
//AI limit DS:0x2b2c=1000.0), no wait after the last frame, then the message.
static void setZombieAnim(AnimSeq &a) {
	setAnimSeq(a, {
		{ "ZOMBIE1.PIX", 86, 59, 1000 },
		{ "ZOMBIE2.PIX", 86, 59, 1000 },
		{ "ZOMBIE3.PIX", 86, 59, 0 },
	});
}

class Room2_22 : public Room {
public:
	Room2_22() : Room(
		2, 22,
		"Passage",
		"ROM203.PIX",
		"There is strange fellow here carrying a large axe. He looks as though he is     blocking your "
		"path.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(100, 145, 130, 165, "This guy looks very strange.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8093, action lm 0x8098-0x8183: the zombie flicker
		//AI (setZombieAnim above) plays before the message, then returns to
		//AI the main loop without a room move. The last frame persists until
		//AI room change in the original - replicated via zombieVisible.
		if (Common::Rect(314, 139, 330, 151).contains(x, y) && _gs2->axeFellow == 0) {
			setZombieAnim(r.anim);
			_gs2->zombieVisible = 1;
			r.message = "It appears he's not going to let you pass.";
			return true;
		}
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (22,1) -> 21;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 21;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (22,2) -> 23;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 23;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Axe-fellow overlays: the go rule's last animation frame (ZOMBIE3.PIX
	//AI @(86,59)) and the distract rule's frame (ZOMBIE4.PIX @(86,59), arms
	//AI over ears) both persist until room change in the original (each rule
	//AI PUTs its frame and the main-loop return does not redraw); visit-scoped
	//AI flag cleared in LasthalfEngine::enterRoom. zombieVisible 1 = blocked
	//AI pose, 2 = distracted pose (last PUT wins in the original; ZOMBIE4 is
	//AI 103x125 and fully covers ZOMBIE3's 89x125 rect at the same origin).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->zombieVisible == 1)
			g.drawSprite("ZOMBIE3.PIX", 86, 59);
		else if (_gs2->zombieVisible == 2)
			g.drawSprite("ZOMBIE4.PIX", 86, 59);
	}

	bool operate(int x, int y, CommandResult &r) override {
		//AI Operate chain rule F (cond lm 0xc1fc, action lm 0xc27d): FLUTE
		//AI on the creature rect x(50,200) y(20,180) strict with
		//AI axeFellow==0 -> axeFellow=1 + BLOAD desc@DS:0x3722 (ZOMBIE4.PIX)
		//AI + sound effect (RT3E_94/95 QB SOUND 1000 Hz/5 ticks, wired via
		//AI r.fluteSound -> processOperate Sound::playTone) +
		//AI PUT @(86,59) + "You distract the creature." (desc@DS:0x3732) +
		//AI deselect + main-loop jump lm 0x4f05 (no turn, NO redraw - the
		//AI PUT frame persists on screen until the next room change;
		//AI user-verified). Replicated via zombieVisible=2 (see drawSprites)
		//AI plus the one-shot anim for the initial draw. Same rule in rooms
		//AI 22 and 25 (duplicated like the go rules above).
		if (Common::Rect(50, 20, 200, 180).contains(x, y) && _gs2->selectedItem == 12 &&
			_gs2->axeFellow == 0) {
			_gs2->axeFellow = 1;
			_gs2->selectedItem = 0;
			_gs2->zombieVisible = 2;
			r.fluteSound = true;
			setAnimSeq(r.anim, { { "ZOMBIE4.PIX", 86, 59, 0 } });
			r.message = LH2Logic::kOperate2Distract;
			return true;
		}
		return false;
	}

};

//AI ----- room 23 — Passage -----
//AI Group 6 (ROM006.PIX: dark archway). Overlays: PILE1.PIX/PILE2.PIX (state-cond). Go prelude
//AI resets var DS:0x1968=0 when entering rooms 23/26.
//AI Exit markers: lm 0x3e47 (group guard) (11x11 boxes, see header)
class Room2_23 : public Room {
public:
	Room2_23() : Room(
		2, 23,
		"Passage",
		"ROM006.PIX",
		"This passage reveals a large dark doorway up ahead. It appears to be leading    into darkness "
		"with a lit torch at it's entry way.",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8a6d
		//AI original: click sets passageFlag=1 (lm 0x8a6d, group 6
		//AI guard), then the maze table (23,1) -> 22;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 22;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8acd
		//AI original: click sets passageFlag=2 (lm 0x8acd, group 6
		//AI guard), then the maze table (23,2) -> 24;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 24;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x32ac-0x32e0): backgroundGroup == 6
	//AI && group6Flag == 1 draws buffer-A TORCH1.PIX (loader lm 0x2b18-0x2b3f)
	//AI at (67,91), mode 3 - the torch overlay in the DUNGEON.PIX/ROM006.PIX
	//AI rooms while group6Flag == 1. Runtime group guard like the original.
	//AI Region-B flicker (lm 0x5a9d-0x5b02): once group6Flag advances to 5
	//AI the per-frame counter alternates TORCH1.PIX/TORCH2.PIX at (67,91)
	//AI (torchFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 1)
			g.drawSprite("TORCH1.PIX", 67, 91);
		else if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 5)
			g.drawSprite(_gs2->anim.torchFrame == 2 ? "TORCH2.PIX" : "TORCH1.PIX", 67, 91);
	}

};

//AI ----- room 24 — Passage -----
//AI Group 5.
//AI Exit markers: lm 0x3dfc (group guard) (11x11 boxes, see header)
class Room2_24 : public Room {
public:
	Room2_24() : Room(
		2, 24,
		"Passage",
		"ROM005.PIX",
		"This dungeon passage ends; giving you only one option... Going Back!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8820
		//AI original: click sets passageFlag=1 (lm 0x8820, group 5
		//AI guard), then the maze table (24,1) -> 23;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 23;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Red key rule, shared by all ROM005.PIX maze rooms (see takeMazeKey
		//AI above; take chain lm 0x72c6, action lm 0x7ee3).
		return takeMazeKey(*_gs2, x, y, r);
	}

	//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
	//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
	//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
	//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
	//AI like the original composer (rooms 16/17 inherit their group).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

};

//AI ----- room 25 — Passage -----
//AI Group 2. Same axe-fellow room as 22 (ROM203.PIX). Primary line 46 while var DS:0x1968==0;
//AI line 3 after. Torch extra message as in room 22.
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_25 : public Room {
public:
	Room2_25() : Room(
		2, 25,
		"Passage",
		"ROM203.PIX",
		"There is strange fellow here carrying a large axe. He looks as though he is     blocking your "
		"path.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(100, 145, 130, 165, "This guy looks very strange.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8093, action lm 0x8098-0x8183: the zombie flicker
		//AI (setZombieAnim above) plays before the message, then returns to
		//AI the main loop without a room move. The last frame persists until
		//AI room change in the original - replicated via zombieVisible.
		if (Common::Rect(314, 139, 330, 151).contains(x, y) && _gs2->axeFellow == 0) {
			setZombieAnim(r.anim);
			_gs2->zombieVisible = 1;
			r.message = "It appears he's not going to let you pass.";
			return true;
		}
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (25,1) -> 19;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 19;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (25,2) -> 26;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 26;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Axe-fellow overlays: the go rule's last animation frame (ZOMBIE3.PIX
	//AI @(86,59)) and the distract rule's frame (ZOMBIE4.PIX @(86,59), arms
	//AI over ears) both persist until room change in the original (each rule
	//AI PUTs its frame and the main-loop return does not redraw); visit-scoped
	//AI flag cleared in LasthalfEngine::enterRoom. zombieVisible 1 = blocked
	//AI pose, 2 = distracted pose (last PUT wins in the original; ZOMBIE4 is
	//AI 103x125 and fully covers ZOMBIE3's 89x125 rect at the same origin).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->zombieVisible == 1)
			g.drawSprite("ZOMBIE3.PIX", 86, 59);
		else if (_gs2->zombieVisible == 2)
			g.drawSprite("ZOMBIE4.PIX", 86, 59);
	}

	bool operate(int x, int y, CommandResult &r) override {
		//AI Operate chain rule F (cond lm 0xc1fc, action lm 0xc27d): FLUTE
		//AI on the creature rect x(50,200) y(20,180) strict with
		//AI axeFellow==0 -> axeFellow=1 + BLOAD desc@DS:0x3722 (ZOMBIE4.PIX)
		//AI + sound effect (RT3E_94/95 QB SOUND 1000 Hz/5 ticks, wired via
		//AI r.fluteSound -> processOperate Sound::playTone) +
		//AI PUT @(86,59) + "You distract the creature." (desc@DS:0x3732) +
		//AI deselect + main-loop jump lm 0x4f05 (no turn, NO redraw - the
		//AI PUT frame persists on screen until the next room change;
		//AI user-verified). Replicated via zombieVisible=2 (see drawSprites)
		//AI plus the one-shot anim for the initial draw. Same rule in rooms
		//AI 22 and 25 (duplicated like the go rules above).
		if (Common::Rect(50, 20, 200, 180).contains(x, y) && _gs2->selectedItem == 12 &&
			_gs2->axeFellow == 0) {
			_gs2->axeFellow = 1;
			_gs2->selectedItem = 0;
			_gs2->zombieVisible = 2;
			r.fluteSound = true;
			setAnimSeq(r.anim, { { "ZOMBIE4.PIX", 86, 59, 0 } });
			r.message = LH2Logic::kOperate2Distract;
			return true;
		}
		return false;
	}

};

//AI ----- room 26 — Passage -----
//AI Group 6. Go prelude resets var DS:0x1968=0 on entry.
//AI Exit markers: lm 0x3e47 (group guard) (11x11 boxes, see header)
class Room2_26 : public Room {
public:
	Room2_26() : Room(
		2, 26,
		"Passage",
		"ROM006.PIX",
		"This passage reveals a large dark doorway up ahead. It appears to be leading    into darkness "
		"with a lit torch at it's entry way.",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8a6d
		//AI original: click sets passageFlag=1 (lm 0x8a6d, group 6
		//AI guard), then the maze table (26,1) -> 25;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 25;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8acd
		//AI original: click sets passageFlag=2 (lm 0x8acd, group 6
		//AI guard), then the maze table (26,2) -> 27;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 27;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x32ac-0x32e0): backgroundGroup == 6
	//AI && group6Flag == 1 draws buffer-A TORCH1.PIX (loader lm 0x2b18-0x2b3f)
	//AI at (67,91), mode 3 - the torch overlay in the DUNGEON.PIX/ROM006.PIX
	//AI rooms while group6Flag == 1. Runtime group guard like the original.
	//AI Region-B flicker (lm 0x5a9d-0x5b02): once group6Flag advances to 5
	//AI the per-frame counter alternates TORCH1.PIX/TORCH2.PIX at (67,91)
	//AI (torchFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 1)
			g.drawSprite("TORCH1.PIX", 67, 91);
		else if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 5)
			g.drawSprite(_gs2->anim.torchFrame == 2 ? "TORCH2.PIX" : "TORCH1.PIX", 67, 91);
	}

};

//AI ----- room 27 — Passage -----
//AI Group 4. Variant: line 7 + DOG.PIX background in the random dog event.
//AI Exit markers: lm 0x3f84 (group guard) (11x11 boxes, see header)
class Room2_27 : public Room {
public:
	Room2_27() : Room(
		2, 27,
		"Passage",
		"ROM004.PIX",
		"This passage travels either left or right.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Dog event variants (helpers above): DOG.PIX picture and the
	//AI line-7 description with its dogEventStage:=2 side effect while
	//AI dogHead==1 && dogEventStage!=3.
	const char *getPixFile() const override { return dogEventPix(*_gs2, basePixFile()); }
	const char *getDescription() const override { return dogEventDescription(*_gs2, baseDescription()); }

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75), no cursor rect: fires on any GO
		//AI command in a group-4 room; original also checks group==4 at
		//AI runtime (statically true here via the loader)
		if (_gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8700
		//AI original: click sets passageFlag=1 (lm 0x8700, group 4
		//AI guard), then the maze table (27,1) -> 26;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 26;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8760
		//AI original: click sets passageFlag=2 (lm 0x8760, group 4
		//AI guard), then the maze table (27,2) -> 28;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 28;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x87c0
		//AI original: click sets passageFlag=3 (lm 0x87c0, group 4
		//AI guard), then the maze table (27,3) -> 34;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 34;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 28 — Passage -----
//AI Group 6.
//AI Exit markers: lm 0x3e47 (group guard) (11x11 boxes, see header)
class Room2_28 : public Room {
public:
	Room2_28() : Room(
		2, 28,
		"Passage",
		"ROM006.PIX",
		"This passage reveals a large dark doorway up ahead. It appears to be leading    into darkness "
		"with a lit torch at it's entry way.",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8a6d
		//AI original: click sets passageFlag=1 (lm 0x8a6d, group 6
		//AI guard), then the maze table (28,1) -> 27;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 27;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8acd
		//AI original: click sets passageFlag=2 (lm 0x8acd, group 6
		//AI guard), then the maze table (28,2) -> 29;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 29;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x32ac-0x32e0): backgroundGroup == 6
	//AI && group6Flag == 1 draws buffer-A TORCH1.PIX (loader lm 0x2b18-0x2b3f)
	//AI at (67,91), mode 3 - the torch overlay in the DUNGEON.PIX/ROM006.PIX
	//AI rooms while group6Flag == 1. Runtime group guard like the original.
	//AI Region-B flicker (lm 0x5a9d-0x5b02): once group6Flag advances to 5
	//AI the per-frame counter alternates TORCH1.PIX/TORCH2.PIX at (67,91)
	//AI (torchFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 1)
			g.drawSprite("TORCH1.PIX", 67, 91);
		else if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 5)
			g.drawSprite(_gs2->anim.torchFrame == 2 ? "TORCH2.PIX" : "TORCH1.PIX", 67, 91);
	}

};

//AI ----- room 29 — Passage -----
//AI Group 2.
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_29 : public Room {
public:
	Room2_29() : Room(
		2, 29,
		"Passage",
		"ROM002.PIX",
		"This dungeon passage travels left.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (29,1) -> 28;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 28;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (29,2) -> 30;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 30;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 30 — Passage -----
//AI Group 4. Variant: line 7 + DOG.PIX background in the random dog event.
//AI Exit markers: lm 0x3f84 (group guard) (11x11 boxes, see header)
class Room2_30 : public Room {
public:
	Room2_30() : Room(
		2, 30,
		"Passage",
		"ROM004.PIX",
		"This passage travels either left or right.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Dog event variants (helpers above): DOG.PIX picture and the
	//AI line-7 description with its dogEventStage:=2 side effect while
	//AI dogHead==1 && dogEventStage!=3.
	const char *getPixFile() const override { return dogEventPix(*_gs2, basePixFile()); }
	const char *getDescription() const override { return dogEventDescription(*_gs2, baseDescription()); }

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75), no cursor rect: fires on any GO
		//AI command in a group-4 room; original also checks group==4 at
		//AI runtime (statically true here via the loader)
		if (_gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8700
		//AI original: click sets passageFlag=1 (lm 0x8700, group 4
		//AI guard), then the maze table (30,1) -> 29;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 29;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8760
		//AI original: click sets passageFlag=2 (lm 0x8760, group 4
		//AI guard), then the maze table (30,2) -> 31;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 31;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x87c0
		//AI original: click sets passageFlag=3 (lm 0x87c0, group 4
		//AI guard), then the maze table (30,3) -> 32;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 32;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 31 — Passage -----
//AI Group 5.
//AI Exit markers: lm 0x3dfc (group guard) (11x11 boxes, see header)
class Room2_31 : public Room {
public:
	Room2_31() : Room(
		2, 31,
		"Passage",
		"ROM005.PIX",
		"This dungeon passage ends; giving you only one option... Going Back!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8820
		//AI original: click sets passageFlag=1 (lm 0x8820, group 5
		//AI guard), then the maze table (31,1) -> 30;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 30;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Red key rule, shared by all ROM005.PIX maze rooms (see takeMazeKey
		//AI above; take chain lm 0x72c6, action lm 0x7ee3).
		return takeMazeKey(*_gs2, x, y, r);
	}

	//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
	//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
	//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
	//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
	//AI like the original composer (rooms 16/17 inherit their group).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

};

//AI ----- room 32 — Passage -----
//AI Group 6.
//AI Exit markers: lm 0x3e47 (group guard) (11x11 boxes, see header)
class Room2_32 : public Room {
public:
	Room2_32() : Room(
		2, 32,
		"Passage",
		"ROM006.PIX",
		"This passage reveals a large dark doorway up ahead. It appears to be leading    into darkness "
		"with a lit torch at it's entry way.",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8a6d
		//AI original: click sets passageFlag=1 (lm 0x8a6d, group 6
		//AI guard), then the maze table (32,1) -> 30;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 30;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8acd
		//AI original: click sets passageFlag=2 (lm 0x8acd, group 6
		//AI guard), then the maze table (32,2) -> 33;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 33;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x32ac-0x32e0): backgroundGroup == 6
	//AI && group6Flag == 1 draws buffer-A TORCH1.PIX (loader lm 0x2b18-0x2b3f)
	//AI at (67,91), mode 3 - the torch overlay in the DUNGEON.PIX/ROM006.PIX
	//AI rooms while group6Flag == 1. Runtime group guard like the original.
	//AI Region-B flicker (lm 0x5a9d-0x5b02): once group6Flag advances to 5
	//AI the per-frame counter alternates TORCH1.PIX/TORCH2.PIX at (67,91)
	//AI (torchFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 1)
			g.drawSprite("TORCH1.PIX", 67, 91);
		else if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 5)
			g.drawSprite(_gs2->anim.torchFrame == 2 ? "TORCH2.PIX" : "TORCH1.PIX", 67, 91);
	}

};

//AI ----- room 33 — Passage -----
//AI Group 5.
//AI Exit markers: lm 0x3dfc (group guard) (11x11 boxes, see header)
class Room2_33 : public Room {
public:
	Room2_33() : Room(
		2, 33,
		"Passage",
		"ROM005.PIX",
		"This dungeon passage ends; giving you only one option... Going Back!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8820
		//AI original: click sets passageFlag=1 (lm 0x8820, group 5
		//AI guard), then the maze table (33,1) -> 32;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 32;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
	//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
	//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
	//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
	//AI like the original composer (rooms 16/17 inherit their group).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

};

//AI ----- room 34 — Passage -----
//AI Group 6.
//AI Exit markers: lm 0x3e47 (group guard) (11x11 boxes, see header)
class Room2_34 : public Room {
public:
	Room2_34() : Room(
		2, 34,
		"Passage",
		"ROM006.PIX",
		"This passage reveals a large dark doorway up ahead. It appears to be leading    into darkness "
		"with a lit torch at it's entry way.",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8a6d
		//AI original: click sets passageFlag=1 (lm 0x8a6d, group 6
		//AI guard), then the maze table (34,1) -> 27;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 27;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8acd
		//AI original: click sets passageFlag=2 (lm 0x8acd, group 6
		//AI guard), then the maze table (34,2) -> 35;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 35;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x32ac-0x32e0): backgroundGroup == 6
	//AI && group6Flag == 1 draws buffer-A TORCH1.PIX (loader lm 0x2b18-0x2b3f)
	//AI at (67,91), mode 3 - the torch overlay in the DUNGEON.PIX/ROM006.PIX
	//AI rooms while group6Flag == 1. Runtime group guard like the original.
	//AI Region-B flicker (lm 0x5a9d-0x5b02): once group6Flag advances to 5
	//AI the per-frame counter alternates TORCH1.PIX/TORCH2.PIX at (67,91)
	//AI (torchFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 1)
			g.drawSprite("TORCH1.PIX", 67, 91);
		else if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 5)
			g.drawSprite(_gs2->anim.torchFrame == 2 ? "TORCH2.PIX" : "TORCH1.PIX", 67, 91);
	}

};

//AI ----- room 35 — Passage -----
//AI Group 3.
//AI Exit markers: lm 0x3f4e (group guard) (11x11 boxes, see header)
class Room2_35 : public Room {
public:
	Room2_35() : Room(
		2, 35,
		"Passage",
		"ROM003.PIX",
		"This dungeon passage travels right.",
		{
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8640
		//AI original: click sets passageFlag=1 (lm 0x8640, group 3
		//AI guard), then the maze table (35,1) -> 34;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 34;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x86a0
		//AI original: click sets passageFlag=2 (lm 0x86a0, group 3
		//AI guard), then the maze table (35,2) -> 36;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 36;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 36 — Passage -----
//AI Group 2.
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_36 : public Room {
public:
	Room2_36() : Room(
		2, 36,
		"Passage",
		"ROM002.PIX",
		"This dungeon passage travels left.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (36,1) -> 35;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 35;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (36,2) -> 37;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 37;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 37 — Passage -----
//AI Group 4. Variant: line 7 + DOG.PIX background in the random dog event.
//AI Exit markers: lm 0x3f84 (group guard) (11x11 boxes, see header)
class Room2_37 : public Room {
public:
	Room2_37() : Room(
		2, 37,
		"Passage",
		"ROM004.PIX",
		"This passage travels either left or right.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Dog event variants (helpers above): DOG.PIX picture and the
	//AI line-7 description with its dogEventStage:=2 side effect while
	//AI dogHead==1 && dogEventStage!=3.
	const char *getPixFile() const override { return dogEventPix(*_gs2, basePixFile()); }
	const char *getDescription() const override { return dogEventDescription(*_gs2, baseDescription()); }

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75), no cursor rect: fires on any GO
		//AI command in a group-4 room; original also checks group==4 at
		//AI runtime (statically true here via the loader)
		if (_gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8700
		//AI original: click sets passageFlag=1 (lm 0x8700, group 4
		//AI guard), then the maze table (37,1) -> 36;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 36;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8760
		//AI original: click sets passageFlag=2 (lm 0x8760, group 4
		//AI guard), then the maze table (37,2) -> 38;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 38;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x87c0
		//AI original: click sets passageFlag=3 (lm 0x87c0, group 4
		//AI guard), then the maze table (37,3) -> 43;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 43;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 38 — Passage -----
//AI Group 6.
//AI Exit markers: lm 0x3e47 (group guard) (11x11 boxes, see header)
class Room2_38 : public Room {
public:
	Room2_38() : Room(
		2, 38,
		"Passage",
		"ROM006.PIX",
		"This passage reveals a large dark doorway up ahead. It appears to be leading    into darkness "
		"with a lit torch at it's entry way.",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8a6d
		//AI original: click sets passageFlag=1 (lm 0x8a6d, group 6
		//AI guard), then the maze table (38,1) -> 37;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 37;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8acd
		//AI original: click sets passageFlag=2 (lm 0x8acd, group 6
		//AI guard), then the maze table (38,2) -> 39;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 39;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x32ac-0x32e0): backgroundGroup == 6
	//AI && group6Flag == 1 draws buffer-A TORCH1.PIX (loader lm 0x2b18-0x2b3f)
	//AI at (67,91), mode 3 - the torch overlay in the DUNGEON.PIX/ROM006.PIX
	//AI rooms while group6Flag == 1. Runtime group guard like the original.
	//AI Region-B flicker (lm 0x5a9d-0x5b02): once group6Flag advances to 5
	//AI the per-frame counter alternates TORCH1.PIX/TORCH2.PIX at (67,91)
	//AI (torchFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 1)
			g.drawSprite("TORCH1.PIX", 67, 91);
		else if (_gs2->backgroundGroup == 6 && _gs2->group6Flag == 5)
			g.drawSprite(_gs2->anim.torchFrame == 2 ? "TORCH2.PIX" : "TORCH1.PIX", 67, 91);
	}

};

//AI ----- room 39 — Passage -----
//AI Group 3.
//AI Exit markers: lm 0x3f4e (group guard) (11x11 boxes, see header)
class Room2_39 : public Room {
public:
	Room2_39() : Room(
		2, 39,
		"Passage",
		"ROM003.PIX",
		"This dungeon passage travels right.",
		{
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8640
		//AI original: click sets passageFlag=1 (lm 0x8640, group 3
		//AI guard), then the maze table (39,1) -> 38;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 38;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x86a0
		//AI original: click sets passageFlag=2 (lm 0x86a0, group 3
		//AI guard), then the maze table (39,2) -> 40;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 40;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 40 — Passage -----
//AI Group 4. Variant: line 7 + DOG.PIX background in the random dog event.
//AI Exit markers: lm 0x3f84 (group guard) (11x11 boxes, see header)
class Room2_40 : public Room {
public:
	Room2_40() : Room(
		2, 40,
		"Passage",
		"ROM004.PIX",
		"This passage travels either left or right.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Dog event variants (helpers above): DOG.PIX picture and the
	//AI line-7 description with its dogEventStage:=2 side effect while
	//AI dogHead==1 && dogEventStage!=3.
	const char *getPixFile() const override { return dogEventPix(*_gs2, basePixFile()); }
	const char *getDescription() const override { return dogEventDescription(*_gs2, baseDescription()); }

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75), no cursor rect: fires on any GO
		//AI command in a group-4 room; original also checks group==4 at
		//AI runtime (statically true here via the loader)
		if (_gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8700
		//AI original: click sets passageFlag=1 (lm 0x8700, group 4
		//AI guard), then the maze table (40,1) -> 39;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 39;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8760
		//AI original: click sets passageFlag=2 (lm 0x8760, group 4
		//AI guard), then the maze table (40,2) -> 41;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 41;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x87c0
		//AI original: click sets passageFlag=3 (lm 0x87c0, group 4
		//AI guard), then the maze table (40,3) -> 42;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 42;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 41 — Passage -----
//AI Group 5.
//AI Exit markers: lm 0x3dfc (group guard) (11x11 boxes, see header)
class Room2_41 : public Room {
public:
	Room2_41() : Room(
		2, 41,
		"Passage",
		"ROM005.PIX",
		"This dungeon passage ends; giving you only one option... Going Back!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8820
		//AI original: click sets passageFlag=1 (lm 0x8820, group 5
		//AI guard), then the maze table (41,1) -> 40;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 40;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Red key rule, shared by all ROM005.PIX maze rooms (see takeMazeKey
		//AI above; take chain lm 0x72c6, action lm 0x7ee3).
		return takeMazeKey(*_gs2, x, y, r);
	}

	//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
	//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
	//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
	//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
	//AI like the original composer (rooms 16/17 inherit their group).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

};

//AI ----- room 42 — Passage -----
//AI Group 5.
//AI Exit markers: lm 0x3dfc (group guard) (11x11 boxes, see header)
class Room2_42 : public Room {
public:
	Room2_42() : Room(
		2, 42,
		"Passage",
		"ROM005.PIX",
		"This dungeon passage ends; giving you only one option... Going Back!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8820
		//AI original: click sets passageFlag=1 (lm 0x8820, group 5
		//AI guard), then the maze table (42,1) -> 40;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 40;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Red key rule, shared by all ROM005.PIX maze rooms (see takeMazeKey
		//AI above; take chain lm 0x72c6, action lm 0x7ee3).
		return takeMazeKey(*_gs2, x, y, r);
	}

	//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
	//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
	//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
	//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
	//AI like the original composer (rooms 16/17 inherit their group).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

};

//AI ----- room 43 — Passage -----
//AI Group 2.
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_43 : public Room {
public:
	Room2_43() : Room(
		2, 43,
		"Passage",
		"ROM002.PIX",
		"This dungeon passage travels left.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (43,1) -> 37;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 37;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (43,2) -> 44;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 44;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 44 — Passage -----
//AI Group 3.
//AI Exit markers: lm 0x3f4e (group guard) (11x11 boxes, see header)
class Room2_44 : public Room {
public:
	Room2_44() : Room(
		2, 44,
		"Passage",
		"ROM003.PIX",
		"This dungeon passage travels right.",
		{
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8640
		//AI original: click sets passageFlag=1 (lm 0x8640, group 3
		//AI guard), then the maze table (44,1) -> 43;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 43;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x86a0
		//AI original: click sets passageFlag=2 (lm 0x86a0, group 3
		//AI guard), then the maze table (44,2) -> 45;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 45;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 45 — Passage -----
//AI Group 4. Variant: line 7 + DOG.PIX background in the random dog event.
//AI Exit markers: lm 0x3f84 (group guard) (11x11 boxes, see header)
class Room2_45 : public Room {
public:
	Room2_45() : Room(
		2, 45,
		"Passage",
		"ROM004.PIX",
		"This passage travels either left or right.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Dog event variants (helpers above): DOG.PIX picture and the
	//AI line-7 description with its dogEventStage:=2 side effect while
	//AI dogHead==1 && dogEventStage!=3.
	const char *getPixFile() const override { return dogEventPix(*_gs2, basePixFile()); }
	const char *getDescription() const override { return dogEventDescription(*_gs2, baseDescription()); }

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x7f75
		//AI handler entry rule (lm 0x7f75), no cursor rect: fires on any GO
		//AI command in a group-4 room; original also checks group==4 at
		//AI runtime (statically true here via the loader)
		if (_gs2->dogEventStage == 2 && _gs2->torch == 4) {
			_gs2->dogHead = 0;
			_gs2->dogEventStage = 0;
			r.targetRoom = 56;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8700
		//AI original: click sets passageFlag=1 (lm 0x8700, group 4
		//AI guard), then the maze table (45,1) -> 44;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 44;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8760
		//AI original: click sets passageFlag=2 (lm 0x8760, group 4
		//AI guard), then the maze table (45,2) -> 46;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 46;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x87c0
		//AI original: click sets passageFlag=3 (lm 0x87c0, group 4
		//AI guard), then the maze table (45,3) -> 48;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 48;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 46 — Passage -----
//AI Group 3.
//AI Exit markers: lm 0x3f4e (group guard) (11x11 boxes, see header)
class Room2_46 : public Room {
public:
	Room2_46() : Room(
		2, 46,
		"Passage",
		"ROM003.PIX",
		"This dungeon passage travels right.",
		{
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8640
		//AI original: click sets passageFlag=1 (lm 0x8640, group 3
		//AI guard), then the maze table (46,1) -> 45;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 45;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x86a0
		//AI original: click sets passageFlag=2 (lm 0x86a0, group 3
		//AI guard), then the maze table (46,2) -> 47;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 47;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Close chain rule R1 (cond lm 0xb494) is NOT emitted: it guards on
	//AI DS:0x3360==1.0, a never-written var (8-byte zero gap between string
	//AI descriptors; no loader record and no code in any game binary writes
	//AI it), so the rule is dead in the original. Had it been live it would
	//AI have cleared the var and jumped into the maze table (lm 0x17a9),
	//AI transitioning per the STALE passageFlag. A CLOSE click at this
	//AI room's left-edge rect x(1,50) y(80,180) falls through to the
	//AI fallback "You can't close that!".

};

//AI ----- room 47 — Passage -----
//AI Group 5.
//AI Exit markers: lm 0x3dfc (group guard) (11x11 boxes, see header)
class Room2_47 : public Room {
public:
	Room2_47() : Room(
		2, 47,
		"Passage",
		"ROM005.PIX",
		"This dungeon passage ends; giving you only one option... Going Back!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8820
		//AI original: click sets passageFlag=1 (lm 0x8820, group 5
		//AI guard), then the maze table (47,1) -> 46;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 46;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Red key rule, shared by all ROM005.PIX maze rooms (see takeMazeKey
		//AI above; take chain lm 0x72c6, action lm 0x7ee3).
		return takeMazeKey(*_gs2, x, y, r);
	}

	//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
	//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
	//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
	//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
	//AI like the original composer (rooms 16/17 inherit their group).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

};

//AI ----- room 48 — Passage -----
//AI Group 2.
//AI Exit markers: lm 0x3f18 (group guard) (11x11 boxes, see header)
class Room2_48 : public Room {
public:
	Room2_48() : Room(
		2, 48,
		"Passage",
		"ROM002.PIX",
		"This dungeon passage travels left.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x857f
		//AI original: click sets passageFlag=1 (lm 0x857f, group 2
		//AI guard), then the maze table (48,1) -> 45;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 45;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x85e1
		//AI original: click sets passageFlag=2 (lm 0x85e1, group 2
		//AI guard), then the maze table (48,2) -> 49;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 49;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 49 — Passage -----
//AI Group 7 (same ROM005.PIX dead-end wall as group 5). Line 10: a door 'mysteriously appears'
//AI (drawn as an overlay in the original).
//AI Exit markers: lm 0x3e47 (group guard) (11x11 boxes, see header)
class Room2_49 : public Room {
public:
	Room2_49() : Room(
		2, 49,
		"Passage",
		"ROM005.PIX",
		"This passage ends except for a door which mysteriously appears here!",
		{
			Common::Rect(350, 140, 361, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8b2d
		//AI original: click sets passageFlag=1 (lm 0x8b2d, group 7
		//AI guard), then the maze table (49,1) -> 48;
		//AI resolved statically (passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 48;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8b9e, action lm 0x8ba3: the original writes beggarDoor:=0
		//AI (const DS:0x19c6) + currentRoom:=50 (const DS:0x1e74) + hub jump
		//AI - walking through RE-LOCKS the door (confirmed original
		//AI behaviour). User request: with Original Behaviour disabled the
		//AI reset is skipped, so the door stays unlocked when backtracking.
		if (Common::Rect(349, 139, 361, 151).contains(x, y) && _gs2->beggarDoor == 2) {
			if (_gs2->originalBehaviour)
				_gs2->beggarDoor = 0;
			r.targetRoom = 50;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8c17
		if (Common::Rect(349, 139, 361, 151).contains(x, y) && _gs2->beggarDoor < 2) {
			r.message = Command::kGoMsgCantWalk;
			return true;
		}
		//AI lm 0x8c90, action lm 0x8c95: same re-lock write as lm 0x8ba3
		//AI (beggarDoor:=0 + currentRoom:=50 + hub jump) - confirmed original
		//AI behaviour; skipped with Original Behaviour disabled (user request:
		//AI the door stays unlocked when backtracking).
		if (Common::Rect(100, 80, 280, 200).contains(x, y) && _gs2->beggarDoor == 2) {
			if (_gs2->originalBehaviour)
				_gs2->beggarDoor = 0;
			r.targetRoom = 50;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8d09
		if (Common::Rect(100, 80, 280, 200).contains(x, y) && _gs2->beggarDoor < 2) {
			r.message = Command::kGoMsgCantWalk;
			return true;
		}
		return false;
	}

	bool open(int x, int y, CommandResult &r) override {
		//AI Open chain rules R1/R2 (cond lm 0xac50/0xace6, actions lm
		//AI 0xacb5/0xad4b): the beggar door while unlocked (beggarDoor==1).
		//AI Big rect x(100,250) y(50,170) strict resp. keyhole rect
		//AI x(349,361) y(139,151) strict. Action: beggarDoor=2 + filled
		//AI black rect (121,79)-(186,160) inclusive (fn132/133/134, lm
		//AI 0xacbd-0xacdb/0xad53-0xad71) + delay + loader jump lm 0x2aa7.
		//AI The erase is replicated in drawSprites via the visit-scoped
		//AI beggarDoorErased flag (the original's post-command reload does
		//AI not repaint the view area).
		if (Common::Rect(100, 50, 250, 170).contains(x, y) && _gs2->beggarDoor == 1) {
			_gs2->beggarDoor = 2;
			_gs2->beggarDoorErased = 1;
			r.graphicsReload = true;
			return true;
		}
		if (Common::Rect(349, 139, 361, 151).contains(x, y) && _gs2->beggarDoor == 1) {
			_gs2->beggarDoor = 2;
			_gs2->beggarDoorErased = 1;
			r.graphicsReload = true;
			return true;
		}
		//AI Rules R3/R4 (cond lm 0xad7c/0xadf7, actions lm 0xadde/0xae59):
		//AI same rects with beggarDoor==0 (locked) -> "The door is locked!"
		//AI (desc@DS:0x3150/0x3168, two copies in the original) + wait +
		//AI delay + loader jump lm 0x2aa7.
		if (Common::Rect(100, 50, 250, 170).contains(x, y) && _gs2->beggarDoor == 0) {
			r.message = LH2Logic::kOpen2DoorLocked;
			r.graphicsReload = true;
			return true;
		}
		if (Common::Rect(349, 139, 361, 151).contains(x, y) && _gs2->beggarDoor == 0) {
			r.message = LH2Logic::kOpen2DoorLocked;
			r.graphicsReload = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x3682-0x36bd): the guard is room==49
	//AI ONLY (direct je at lm 0x368b, no beggarDoor check), so the original
	//AI draws DOORCLSD.PIX @(111,66) on every full compose - including room
	//AI re-entry while beggarDoor==2 (the closed door reappears although the
	//AI go rules still treat it as open; original quirk, replicated via the
	//AI visit-scoped beggarDoorErased flag cleared on room change).
	//AI Open-handler erase (rules lm 0xac50/0xace6): filled black rect
	//AI (121,79)-(186,160) inclusive = 66x82 px from (121,79), drawn over
	//AI the door while beggarDoorErased is set.
	void drawSprites(RoomGraphics &g) const override {
		g.drawSprite("DOORCLSD.PIX", 111, 66);
		if (_gs2->beggarDoor == 2 && _gs2->beggarDoorErased)
			g.fillRect(121, 79, 66, 82, 0);
		//AI Composer overlay (region A lm 0x38a9-0x38da): backgroundGroup == 5
		//AI && keyColor == 0 draws buffer-B RED.PIX (loader lm 0x3084-0x30a8) at
		//AI (180,170), mode 3 - the red key lying in the ROM005.PIX maze rooms
		//AI while not yet taken (keyColor 1/2 = carried). Runtime group guard
		//AI like the original composer (rooms 16/17 inherit their group).
		if (_gs2->backgroundGroup == 5 && _gs2->keyColor == 0)
			g.drawSprite("RED.PIX", 180, 170);
	}

	bool operate(int x, int y, CommandResult &r) override {
		//AI Operate chain rule O3 (cond lm 0xb8cf, action lm 0xb942): KEY
		//AI on the beggar door rect x(50,250) y(30,170) strict with
		//AI beggarDoor==0 -> beggarDoor=1 + "The door is now unlocked!"
		//AI (desc@DS:0x33a4) + deselect + loader jump lm 0x2aa7 (no turn).
		//AI Also sets the write-only var DS:0x192e=1.0 (shared with
		//AI BJ.EXE, never read in LASTHALF.EXE) - not modeled.
		if (Common::Rect(50, 30, 250, 170).contains(x, y) && _gs2->selectedItem == 1 &&
			_gs2->beggarDoor == 0) {
			_gs2->beggarDoor = 1;
			_gs2->selectedItem = 0;
			r.message = "The door is now unlocked!";  //AI was kOperate2DoorUnlocked (DS:0x33a4)
			r.graphicsReload = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 50 — (unnamed) -----
//AI The three-heads room (wooden structure with three heads). No room name in the original.
//AI Exit markers: lm 0x3fcc (11x11 boxes, see header)
class Room2_50 : public Room {
public:
	Room2_50() : Room(
		2, 50,
		nullptr,
		"ROM050.PIX",
		"This dark room contains a large wooden structure with three heads on it. Each   head looks "
		"distinctively like the other without any particular characteristics  about it. You can notice "
		"that the structure is slightly revealing an outside    view.",
		{
			Common::Rect(410, 140, 421, 151),
			Common::Rect(350, 195, 361, 206),
			Common::Rect(315, 140, 326, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(260, 57, 288, 168, "This doorway leads into darkness.")
		POI(84, 61, 202, 152, "This wall is known as the Wall of Heads. A closer look reveals a small ring-    shaped compartment in each head.")
		POI(4, 62, 50, 165, "This doorway leads into darkness.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8d73
		if (Common::Rect(400, 139, 420, 151).contains(x, y)) {
			r.targetRoom = 51;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8dd4
		if (Common::Rect(200, 20, 280, 180).contains(x, y)) {
			r.targetRoom = 51;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8e35
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 49;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8e9f
		if (Common::Rect(314, 139, 329, 151).contains(x, y)) {
			r.targetRoom = 65;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8efd
		if (Common::Rect(1, 20, 50, 180).contains(x, y)) {
			r.targetRoom = 65;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	bool operate(int x, int y, CommandResult &r) override {
		//AI Operate chain rule O5 (cond lm 0xb9f5, action lm 0xba5b): RING
		//AI on the left head rect x(80,120) y(50,100) strict -> one-shot
		//AI HEAD.PIX @(66,61) + the riddle dialogue (inline lm
		//AI 0xbb66-0xbc37, descs@DS:0x3426/0x3476/0x34c8) with a line
		//AI input. The engine enters the text modal via r.headPrompt; the
		//AI answer is judged in LH2Logic::submitHeadAnswer. selectedItem
		//AI is NOT cleared (original quirk).
		if (Common::Rect(80, 50, 120, 100).contains(x, y) && _gs2->selectedItem == 5) {
			setAnimSeq(r.anim, { { "HEAD.PIX", 66, 61, 0 } });
			r.message = Common::String("The ring fits perfectly into the head, as it begins to speak, "
				"'Where is the forgotten land? Only the room of ghouls know, give them the ring and they will "
				"show...' ");
			//AI was kOperate2HeadLine1 (DS:0x3426); kOperate2HeadLine2 (DS:0x3476); kOperate2HeadLine3 (DS:0x34c8)
			r.headPrompt = 1;
			return true;
		}
		//AI Operate chain rule O6 (cond lm 0xba8e, action lm 0xbaf4): RING
		//AI on the trap rect x(119,200) y(50,100) strict -> one-shot
		//AI TRAPDOOR.PIX @(55,160) + "You've sprung a trap!"
		//AI (desc@DS:0x340c) + busy-wait (10000 iterations, approximated
		//AI by the anim frame wait) + room 59 + post-command hub lm 0xafc
		//AI (turn++). selectedItem NOT cleared (quirk). Original bounds
		//AI are strict (O5 x=81-119, O6 x=120-199 - no integer overlap);
		//AI Common::Rect is half-open (accepted 1px convention) and O5 is
		//AI evaluated first, so the winner matches the original at every
		//AI integer position.
		if (Common::Rect(119, 50, 200, 100).contains(x, y) && _gs2->selectedItem == 5) {
			setAnimSeq(r.anim, { { "TRAPDOOR.PIX", 55, 160, 10000 } });
			r.message = "You've sprung a trap!";  //AI was kOperate2Trap (DS:0x340c)
			r.targetRoom = 59;
			r.incrementTurn = true;
			return true;
		}
		//AI DEAD RULE (lm 0xbc3a), documented not emitted: third head,
		//AI room==50 && 132<x<173 && 56<y<83 && selectedItem==5 -> room 54
		//AI + turn++. Its rect is fully contained in O6's trap rect above
		//AI and O6 sits earlier in the original chain and is terminal -
		//AI the trap always fires first, so the third head can never
		//AI trigger in the original.
		return false;
	}

};

//AI ----- room 51 — Room -----
//AI Crate with skull and unlit candle. Overlays: PILE1.PIX/PILE2.PIX (state-cond); CUTRS.PIX
//AI (bolt cutters) when inventory var DS:0x18ea!=0.
//AI Exit markers: lm 0x3f18 (11x11 boxes, see header)
class Room2_51 : public Room {
public:
	Room2_51() : Room(
		2, 51,
		"Room",
		"ROM051.PIX",
		"This dungeon room contains a wooden crate with a skull and unlit candle sitting on it's "
		"surface. There is also a shelf and a ladder leading up into a darkness  filled with a musty "
		"odor.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(197, 101, 228, 135, "This is a very strange looking candle.")
		POI(166, 131, 279, 175, "There is a skull with a candle sitting on top of this crate.")
		POI(69, 21, 162, 160, "This ladder leads up into the darkness of the attic.")
		if (_gs2->boltCutters == 0) POI(3, 89, 48, 106, "There is a pair of bolt cutters here.")
		if (_gs2->boltCutters != 0) POI(3, 89, 48, 106, "The shelf is bare.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x8f5e
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 50;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x8fbf
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 52;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9021
		if (Common::Rect(20, 20, 125, 100).contains(x, y)) {
			r.targetRoom = 52;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Bolt cutters take (chain lm 0x74ac, action lm 0x74b1): the shelf in
		//AI room 51. No message, no one-shot draws in the original action.
		if (Common::Rect(5, 80, 60, 120).contains(x, y) && _gs2->boltCutters == 0) {
			_gs2->boltCutters = 1;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x353c-0x356d): room 51 &&
	//AI boltCutters == 0 draws buffer-A CUTRS.PIX (loader lm 0x2b75-0x2b99) at
	//AI (13,75), mode 3. boltCutters == 0 = cutters still on the shelf.
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->boltCutters == 0)
			g.drawSprite("CUTRS.PIX", 13, 75);
	}

};

//AI ----- room 52 — Room -----
//AI Attic. Overlays: GHOUL2.PIX (room guard), CREAT1.PIX/GHOUL1.PIX (state var DS:0x18d6).
//AI Chains to BJ.EXE (blackjack minigame).
//AI Exit markers: lm 0x4014 (11x11 boxes, see header)
class Room2_52 : public Room {
public:
	Room2_52() : Room(
		2, 52,
		"Room",
		"ROM052.PIX",
		"The attic is filled with an odor unfamiliar to your senses. There doorway to theright with a "
		"small sign beside it's entrance which warns minors to stay out!",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(270, 55, 285, 180, "There is a very must odor coming from this doorway.")
		POI(222, 69, 260, 126, "It looks like a sign.")
		POI(144, 53, 212, 124, "This window gives a great view of a small bridge below.")
		if (_gs2->ring == 0) POI(50, 80, 144, 155, "This creature looks friendly.")
		if (_gs2->ring != 0) POI(50, 80, 144, 155, "These ghouls look friendly. They speak, 'Give us the ring!'")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9082
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 51;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x90e1 chain site 1 (strict rect x 410-430, y 139-151;
		//AI consts DS:0x3030=410, DS:0x2bd2=430, DS:0x2f46=139,
		//AI DS:0x2ce8=151; gated on room==[DS:0x19c2] marker):
		//AI original sets the CHAIN-return code DS:0x1954 := 1.0 (const
		//AI DS:0x19a6) and CHAINs BJ.EXE (RT3E_14) — engine: start the
		//AI blackjack minigame inline; the DS:0x1954 write is not modeled
		//AI (v1954 removal, see lh2state.h).
		//AI Engine Rect is half-open (accepted 1px deviation).
		if (Common::Rect(410, 139, 430, 151).contains(x, y)) {
			r.startBlackjack = true;
			return true;
		}
		// Entrance to the blackjack room
		// hotspot rectangle is off in the original engine, fixed here
		if ((_gs2->originalBehaviour && Common::Rect(200, 20, 280, 180).contains(x, y))
		   || (!_gs2->originalBehaviour && Common::Rect(275, 64, 289, 172).contains(x, y)))
		{
			r.startBlackjack = true;
			return true;
		}
		return false;
	}

	//AI Operate chain rule G (cond lm 0xbe43, action lm 0xbe6a): RING on the
	//AI attic ghouls. The original gate is room [DS:0x1896] == [DS:0x19c2]
	//AI (byte-verified lm 0xbe43-0xbe49) - a VAR compare, not a constant:
	//AI DS:0x19c2 is the room-52 marker var (52.0), the same gate as the
	//AI ROM052.PIX loader block (lm 0x2609), the region-B ghoul cycle
	//AI (lm 0x590c), the creature speak rule (lm 0xd1f7) and the room-52
	//AI exit/go rules. An earlier decode read the reconstructed DS image's
	//AI initial 0.0 at 0x19c2 literally and placed this rule in room 0.
	//AI NO cursor rect guard in the original. -> the two-line hint
	//AI (descs@DS:0x35f4/0x3640) + loader jump lm 0x2aa7 (redraw, no turn).
	//AI QUIRK: no state change and selectedItem stays 5 - pure narrative
	//AI (the ghouls "mark" the ring without any var write).
	bool operate(int x, int y, CommandResult &r) override {
		if (_gs2->selectedItem == 5) {
			r.message = Common::String("The ghouls take the ring and examine it closely. They speak, 'The words")
				+ "\n" + "OUTSIDE have been marked on this ring.' They give back the ring.";
			//AI was kOperate2Ghouls1 (DS:0x35f4); kOperate2Ghouls2 (DS:0x3640)
			r.graphicsReload = true;
			return true;
		}
		return false;
	}

	//AI lm 0xd23a-0xd267: the room-52 speak rule BLOADs CREAT2.PIX as a
	//AI one-shot screen PUT at (52,116); the engine redraw model draws it
	//AI from this flag instead (set by the speak chain in command.cpp,
	//AI cleared by LasthalfEngine::enterRoom when leaving room 52).
	void drawSprites(RoomGraphics &g) const override {
		//AI Composer overlay (region A lm 0x34c8-0x34f9): room 52 (the
		//AI original compares room against var0x19c2, the room-52 marker
		//AI var; the room loader loads ROM052.PIX under the same compare,
		//AI lm 0x2609-0x261d) && ring == 0 draws buffer-A CREAT1.PIX
		//AI (loader lm 0x2ba2-0x2bc6) at (52,116), mode 3.
		if (_gs2->ring == 0)
			g.drawSprite("CREAT1.PIX", 52, 116);
		if (_gs2->creaturePointing)
			g.drawSprite("CREAT2.PIX", 52, 116);
		//AI Region-B ghoul cycle (lm 0x590c-0x5a91): while ring != 0 the
		//AI per-frame counter cycles GHOUL1.PIX @(56,70), GHOUL2.PIX
		//AI @(57,70), GHOUL3.PIX @(57,70) (ghoulFrame, advanced by
		//AI LH2Animation::advanceFrames).
		if (_gs2->ring != 0) {
			if (_gs2->anim.ghoulFrame == 1)
				g.drawSprite("GHOUL1.PIX", 56, 70);
			else if (_gs2->anim.ghoulFrame == 2)
				g.drawSprite("GHOUL2.PIX", 57, 70);
			else if (_gs2->anim.ghoulFrame == 3)
				g.drawSprite("GHOUL3.PIX", 57, 70);
		}
	}

};

//AI ----- room 53 — Room -----
//AI Named 'Room' by the name chain (range room>50 && room<54) but has no background loader
//AI block, no description case and no room compares anywhere else in the original - likely an
//AI unused room ID. Background would be inherited.
class Room2_53 : public Room {
public:
	Room2_53() : Room(
		2, 53,
		"Room",
		nullptr,
		nullptr
	) {}

};

//AI ----- room 54 — (unnamed) -----
//AI Event room (ring-into-head puzzle). The original loader has a room==54 block that loads
//AI CAVE3.PIX into the background buffer - but CAVE3.PIX is the ONE data file of 152
//AI referenced by LASTHALF.EXE that is missing from the current game directory, so the load
//AI fails silently and the previous background remains. Description line 17 is printed inline
//AI with a wait and a sound effect, then the original exits to its sound-fx section.
//AI Description skipped entirely when var DS:0x23d4==1.
class Room2_54 : public Room {
public:
	Room2_54() : Room(
		2, 54,
		nullptr,
		"CAVE3.PIX",
		"That particular head didn't seem like it wanted a ring shoved into it's mouth!"
	) {}

	//AI Death room: the description dispatch block (lm 0x4922-0x495a, room==54 ->
	//AI TEXT2.DAT line 17) prints the line on entry and jumps to the
	//AI death flow lm 0xda5b (END.V2 voice + death melody + play-again
	//AI query). Only reachable via the dead third-head operate rule
	//AI (lm 0xbc3a, always preempted by O6) - marked per the dispatch
	//AI table anyway.
	//AI Checked via Room::death() in LasthalfEngine::enterRoom (game-2 branch).
	bool death() override { return true; }
};

//AI ----- room 56 — (unnamed) -----
//AI Event room (caretaker's dog attack): the loader has a room==56 block that loads DOG2.PIX
//AI as the background. Description line 15 is the dog attack text. (DOG.PIX is a separate
//AI random-event background for group-4 rooms, see room 3.)
//AI ORIGINAL BUG, fixed in default mode per user request: the dispatch maps room 56 -> line 15 via a
//AI copy-only block (common print lm 0x4dcc, no JMP 0xda5b) and the attack action (lm
//AI 0x7fb0) jumps to the turn hub lm 0xafc, so the original shows the dog death text
//AI WITHOUT the play-again query and leaves the player stuck in the attack room (no
//AI exits) - a softlock. Tied to LH2State::originalBehaviour (see death() below):
//AI default mode treats room 56 as a death room like the others, original mode
//AI replicates the softlock.
class Room2_56 : public Room {
public:
	Room2_56() : Room(
		2, 56,
		nullptr,
		"DOG2.PIX",
		"The dog quickly drops the head and starts towards you with a strange look of    revenge in it's "
		"eyes. He begins to tear you leg off as you try to escape; but   it's no use..."
	) {}

	//AI Tied to LH2State::originalBehaviour (replaces the old "Should we keep
	//AI this here or not?" note): 1 (DEFAULT) = the original bug - no death
	//AI trigger, the attack text shows without the query and the player is
	//AI stuck in the exit-less room, escapable only by speaking "timaz"
	//AI (which in original mode also works in every room, see
	//AI LH2Logic::runSpeak); 0 = the fix - this death trigger fires, the
	//AI play-again query shows on entry.
	bool death() override { return _gs2->originalBehaviour == 0; }
};

//AI ----- room 59 — (unnamed) -----
//AI The trap room. Description line 16 also shown when var DS:0x214e==1 (random trap event can
//AI trigger in any group-5 room: group==5 rolls a random check and may load ROM059.PIX + set
//AI var 0x214e). Overlay: TRAPDOOR.PIX when group==5. Loader sets group=0.

//AI Room-59 pile flicker, shared by the in-game examine pre-rule D (cond lm
//AI 0x7002, action lm 0x7056-0x7107) and the go rule (cond lm 0x91b1, action
//AI lm 0x91b6-0x9264): PILE1/2/3.PIX @(194,98) drawn via buffers A/B/0x19be,
//AI busy-waits of 2000/2000/10000 iterations (counter DS:0x2b8e vs limits
//AI DS:0x2b92=2000.0 / DS:0x2d4e=10000.0), then room=66.0 (DS:0x21f2).
static void setPileAnim(AnimSeq &a) {
	setAnimSeq(a, {
		{ "PILE1.PIX", 194, 98, 2000 },
		{ "PILE2.PIX", 194, 98, 2000 },
		{ "PILE3.PIX", 194, 98, 10000 },
	});
}

class Room2_59 : public Room {
public:
	Room2_59() : Room(
		2, 59,
		nullptr,
		"ROM059.PIX",
		"This room appears to be somesort of trap; revealing no doors or windows except  for a small "
		"hole in the ceiling; it obviously challenges you to find a way out!"
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		//AI In-game examine pre-rule D (LASTHALF.EXE button-1 chain cond lm
		//AI 0x7002, action lm 0x7056): examining this rect plays the same
		//AI 3-frame animation at (194,98) as the go rule (lm 0x91b6+) and moves
		//AI to room 66 (creature death scene, TEXT2.DAT line 24). Emitted
		//AI before the EXAM2.EXE hotspot below - original order: the
		//AI LASTHALF.EXE pre-rules run before the chain to EXAM2.EXE.
		if (Common::Rect(190, 50, 250, 160).contains(x, y)) {
			setPileAnim(r.anim);
			r.targetRoom = 66;
			return true;
		}
		POI(180, 50, 280, 180, "I wouldn't recommend snooping around that pile.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x91b1, action lm 0x91b6-0x9264: the same pile flicker as the
		//AI examine pre-rule (setPileAnim above), then room=66.0 (DS:0x21f2).
		if (Common::Rect(10, 20, 200, 100).contains(x, y)) {
			setPileAnim(r.anim);
			r.targetRoom = 66;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 60 — Dungeon -----
//AI Exit markers: lm 0x404a (11x11 boxes, see header)
class Room2_60 : public Room {
public:
	Room2_60() : Room(
		2, 60,
		"Dungeon",
		"ROM060.PIX",
		"This creepy dungeon places you even farther down into darkness; as the light    from above "
		"faintly shines your path into the unknown.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(175, 64, 256, 148, "This doorway looks very scary.")
		POI(69, 21, 162, 42, "It's looks like an exit.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x92bb
		//AI original: MOVE 5 + passageFlag=2 (lm 0x92bb);
		//AI the maze table redirects (5,2) -> 7
		if (Common::Rect(50, 20, 150, 100).contains(x, y)) {
			r.targetRoom = 7;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9325
		//AI original: MOVE 5 + passageFlag=2 (lm 0x9325);
		//AI the maze table redirects (5,2) -> 7
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 7;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x938c
		if (Common::Rect(150, 20, 280, 150).contains(x, y)) {
			r.targetRoom = 61;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x93ed
		if (Common::Rect(410, 139, 430, 151).contains(x, y)) {
			r.targetRoom = 61;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 61 — Dungeon -----
//AI Three doorways, bones, glass skull.
//AI Exit markers: lm 0x4080 (11x11 boxes, see header)
class Room2_61 : public Room {
public:
	Room2_61() : Room(
		2, 61,
		"Dungeon",
		"ROM061.PIX",
		"There are three doorways here along with a small set of bones. One doorway      clearly shows a "
		"view of a large glass skull which sits on an oak display box.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(350, 140, 361, 151),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(202, 84, 238, 131, "It's part of a hand chained to the wall.")
		POI(200, 137, 260, 180, "This guy didn't get very far!")
		POI(83, 63, 164, 140, "This doorway reveals a blue glass skull in the next room.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x944e
		if (Common::Rect(1, 20, 80, 150).contains(x, y)) {
			r.targetRoom = 60;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x94af
		if (Common::Rect(314, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 60;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9510
		if (Common::Rect(80, 20, 200, 150).contains(x, y)) {
			r.targetRoom = 63;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9571
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 63;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x95d2
		if (Common::Rect(200, 20, 300, 150).contains(x, y)) {
			r.targetRoom = 72;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9633
		if (Common::Rect(410, 139, 430, 151).contains(x, y)) {
			r.targetRoom = 72;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 62 — Dungeon -----
//AI Overlays: WOMAN3.PIX (room guard), WOMAN2.PIX.
//AI Exit markers: lm 0x40c8 (11x11 boxes, see header)
class Room2_62 : public Room {
public:
	Room2_62() : Room(
		2, 62,
		"Dungeon",
		"ROM062.PIX",
		"This particular dungeon room reveals both an old-time rocking chair and a shelf on the far "
		"wall. The shelf seems to contain a few odd and old-looking rare      books.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(172, 85, 271, 181, "There is a very scary woman sitting in your aunt's old rocking chair. I hope     it's not your aunt!!!")
		POI(54, 61, 155, 93, "This shelf reveals the presence of old books.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9694
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 64;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Woman/shelf event stage 1 (chain lm 0x759d, action lm 0x75a2-
		//AI 0x75ec): reaching towards the shelf makes the woman get up.
		//AI Animation: WOMAN1.PIX @(170,79) one-shot via the 0x19be buffer
		//AI (BLOAD lm 0x75ba, desc@DS:0x2de6), no busy-wait; then the message
		//AI and womanEvent=1.0 (DS:0x2b82, lm 0x75e3). The draw persists until
		//AI room change in the original - replicated via woman1Visible.
		if (Common::Rect(10, 20, 150, 150).contains(x, y) && _gs2->womanEvent == 0) {
			setAnimSeq(r.anim, { { "WOMAN1.PIX", 170, 79, 0 } });
			_gs2->woman1Visible = 1;
			r.message = "As you reach towards the shelf, the woman gets up...";
			_gs2->womanEvent = 1;
			r.incrementTurn = true;
			return true;
		}
		//AI Stage 2 (chain lm 0x7652, action lm 0x7657): taking again moves to
		//AI room 103 (original writes room var DS:0x1896 = 103.0, jmp hub).
		if (Common::Rect(10, 20, 150, 150).contains(x, y) && _gs2->womanEvent == 1) {
			r.targetRoom = 103;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Room-62 woman (region B lm 0x56a0-0x57a6): the per-pass roll
	//AI (roll62, DS:0x2b7e, advanced by LH2Animation::advanceFrames) hits
	//AI 1/20 each. The original's draws are opaque PSET blits that
	//AI ACCUMULATE on screen until the next full redraw: roll==1 stamps
	//AI the complete woman WOMAN2.PIX @(173,76) (via the 0x19be area,
	//AI loaded lm 0x3706-0x3724), roll==2 stamps the 22x21 facial-detail
	//AI variant WOMAN3.PIX @(235,93) on top of her head (buffer B,
	//AI loader lm 0x2ecc-0x2eda). Both require womanEvent == 0 (the
	//AI take event not yet triggered). The two independent flags model
	//AI the accumulation - an alternating single frame made the body
	//AI vanish whenever the face variant was drawn.
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->womanEvent == 0 && _gs2->anim.womanBodyVisible)
			g.drawSprite("WOMAN2.PIX", 173, 76);
		if (_gs2->womanEvent == 0 && _gs2->anim.womanFaceVariant)
			g.drawSprite("WOMAN3.PIX", 235, 93);
		//AI Take-event overlay: the WOMAN1.PIX @(170,79) one-shot (lm 0x75c7)
		//AI persists until room change in the original; visit-scoped flag
		//AI cleared in LasthalfEngine::enterRoom.
		if (_gs2->woman1Visible)
			g.drawSprite("WOMAN1.PIX", 170, 79);
	}

};

//AI ----- room 63 — Dungeon -----
//AI Overlays: PHAN1.PIX, PHAN2.PIX (room guards), PHAN3.PIX.
//AI Exit markers: lm 0x40ec (11x11 boxes, see header)
class Room2_63 : public Room {
public:
	Room2_63() : Room(
		2, 63,
		"Dungeon",
		"ROM063.PIX",
		"This room is filled with dust and odors from centuries ago. The far wall is     decored by a "
		"strange painting of ghouls and ghosts. A light from above shines   through a small hole onto a "
		"large blue glass skull located in the center of thisroom.",
		{
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(194, 20, 280, 46, "The hole in the ceiling reveals a way out of this room of horror.")
		POI(247, 59, 287, 164, "This strange shelf-like cabinet reveals nothing but dust.")
		POI(188, 109, 246, 178, "This magnificant glass skull looks as though it may be worth millions. But I    wouldn't suggest taking it...")
		POI(80, 62, 172, 152, "This somewhat damaged picture gives a haunting effect to this room.")
		POI(11, 61, 48, 170, "This doorway leads into the unknown.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x96f5
		//AI original: MOVE 21 + passageFlag=1 (lm 0x96f5);
		//AI the maze table redirects (21,1) -> 20
		if (Common::Rect(190, 20, 300, 100).contains(x, y)) {
			r.targetRoom = 20;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x975f
		//AI original: MOVE 21 + passageFlag=1 (lm 0x975f);
		//AI the maze table redirects (21,1) -> 20
		if (Common::Rect(410, 139, 430, 151).contains(x, y)) {
			r.targetRoom = 20;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x97c9
		if (Common::Rect(1, 20, 130, 151).contains(x, y)) {
			r.targetRoom = 61;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x982a
		if (Common::Rect(314, 139, 330, 151).contains(x, y)) {
			r.targetRoom = 61;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Chain lm 0x771e, action lm 0x7723-0x77d4: no item guard in the
		//AI original (condition is room==63 plus the cursor rect only) - any
		//AI click in the rect runs the 3-frame animation and moves to room 104
		//AI (original writes room var = 104.0 (DS:0x236a) at lm 0x77cb, jmp
		//AI hub). Animation: PHAN1/2/3.PIX @(181,73) via buffers A/B/0x19be,
		//AI busy-wait of 2000 iterations after every frame (counter DS:0x2b8e
		//AI vs limit DS:0x2b92=2000.0).
		if (Common::Rect(180, 80, 230, 150).contains(x, y)) {
			setAnimSeq(r.anim, {
				{ "PHAN1.PIX", 181, 73, 2000 },
				{ "PHAN2.PIX", 181, 73, 2000 },
				{ "PHAN3.PIX", 181, 73, 2000 },
			});
			r.targetRoom = 104;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}
};

//AI ----- room 64 — Dungeon -----
//AI Jail-like wall. Overlays: JAIL1.PIX, JAIL2.PIX (two load sites).
//AI Exit markers: lm 0x41b8, lm 0x41e8 (11x11 boxes, see header)
class Room2_64 : public Room {
public:
	Room2_64() : Room(
		2, 64,
		"Dungeon",
		"ROM064.PIX",
		"There is a jail-like wall here with a few of the bars bent from unknown         circumstances. "
		"As look closer at the jail; you can notice a pair of eyes lookingin your direction.",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(350, 140, 361, 151),
			Common::Rect(410, 195, 421, 206),
		}
	) {}

	//AI Region-B overlays (lm 0x57ac-0x5909): the per-frame counter
	//AI alternates JAIL1.PIX/JAIL2.PIX at (55,77) every 50 ticks
	//AI (jailFrame); a 1/50 roll XOR-flashes EYES.PIX at (200,100)
	//AI (eyesFlash == 2, original mode-4 XOR blit) which then persists
	//AI as a plain draw (eyesVisible) - advanced by
	//AI LH2Animation::advanceFrames, cleared on room change.
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->anim.jailFrame == 1)
			g.drawSprite("JAIL1.PIX", 55, 77);
		else if (_gs2->anim.jailFrame == 2)
			g.drawSprite("JAIL2.PIX", 55, 77);
		if (_gs2->anim.eyesFlash == 2)
			g.drawSpriteXor("EYES.PIX", 200, 100);
		else if (_gs2->anim.eyesFlash == 1 || _gs2->anim.eyesVisible)
			g.drawSprite("EYES.PIX", 200, 100);
	}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(50, 67, 70, 95, "This torch illuminates the room.")
		POI(80, 59, 243, 146, "Do you have the feeling you are being watched...")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x988b
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 72;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x98ec
		if (Common::Rect(100, 20, 250, 151).contains(x, y)) {
			r.targetRoom = 67;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x994d
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 67;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x99ae
		if (Common::Rect(410, 194, 430, 211).contains(x, y)) {
			r.targetRoom = 62;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 65 — Dungeon -----
//AI Crystal-ball woman. Description printed inline followed by a GIRL2.V2 scream.
//AI Overlays: BALL1.PIX, BALL2.PIX.
//AI Exit markers: lm 0x417e (11x11 boxes, see header)
class Room2_65 : public Room {
public:
	Room2_65() : Room(
		2, 65,
		"Dungeon",
		"ROM065.PIX",
		"The gypsy in this room sits looking into her crystal ball. She quickly notices  you and speaks "
		"'Madam Timaz tells all!' The room around her is filled with      strange web curtains and "
		"sheets; obviously used to simulate a eerie atmosphere.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(90, 90, 234, 184, "An odd woman is sitting here, in front of a crystal ball.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9dd9
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 50;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 66 — Dungeon -----
//AI Description line 24 (creature attack) printed inline with wait + sound effect, then exit -
//AI death scene.
class Room2_66 : public Room {
public:
	Room2_66() : Room(
		2, 66,
		"Dungeon",
		"ROM066.PIX",
		"This creature is quite nasty when it's not sleeping as it begins to rip the meatfrom your head "
		"with each strike."
	) {}

	//AI Death room: the description dispatch block (lm 0x4a59-0x4a97, room==66 ->
	//AI TEXT2.DAT line 24) prints the line on entry and jumps to the
	//AI death flow lm 0xda5b (END.V2 voice + death melody + play-again query).
	//AI Checked via Room::death() in LasthalfEngine::enterRoom (game-2 branch).
	bool death() override { return true; }
};

//AI ----- room 67 — Dungeon -----
//AI Large chest. Overlays: CHEST1.PIX, CHEST2.PIX, CHEST3.PIX.
//AI Exit markers: lm 0x417e (11x11 boxes, see header)
class Room2_67 : public Room {
public:
	Room2_67() : Room(
		2, 67,
		"Dungeon",
		"ROM067.PIX",
		"There is a large chest located in the back of this dark and musty room. This    room gives an "
		"eerie decor as old bones are piled in the corner as shadows are   cast everywhere.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(224, 106, 281, 164, "This pile of skulls and bones may be trying to tell you something...")
		POI(39, 106, 147, 159, "It looks like an old pirate chest.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9a0f
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 64;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Open chain rule R16 (chest open = death, cond lm 0xb350) is NOT
	//AI emitted here: its original chain position is after the unguarded
	//AI coconut rule (lm 0xb0a4), so it lives in Command::runOpen2
	//AI (command.cpp) with an explicit room compare - see the note there.

};

//AI ----- room 68 — Island -----
//AI Ghost Island paradise.
//AI Exit markers: lm 0x4362 (11x11 boxes, see header)
class Room2_68 : public Room {
public:
	Room2_68() : Room(
		2, 68,
		"Island",
		"ROM068.PIX",
		"If this paradise wasn't called Ghost Island it could pass as great vacation spotwith beautiful "
		"palm trees; white sandy beaches and even an extremely large ghostship.",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(151, 20, 285, 180, "Looking between the cocount filled palm trees, a small path is revealed leading up to a volcano.")
		POI(1, 20, 156, 180, "This ship looks extremely old!")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9a70
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 75;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9ad1
		if (Common::Rect(315, 139, 325, 151).contains(x, y)) {
			r.targetRoom = 102;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9b32
		if (Common::Rect(410, 139, 430, 151).contains(x, y)) {
			r.targetRoom = 69;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9b93
		if (Common::Rect(10, 20, 100, 200).contains(x, y)) {
			r.targetRoom = 102;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9bf4
		if (Common::Rect(100, 20, 290, 200).contains(x, y)) {
			r.targetRoom = 69;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Coconut take (chain lm 0x792d, action lm 0x7932), shared with
		//AI room 69; already-have reply lm 0x79a8.
		if (Common::Rect(200, 30, 290, 150).contains(x, y)) {
			if (_gs2->coconut == 0) {
				_gs2->coconut = 1;
				r.incrementTurn = true;
			} else {
				r.message = kTakeMsgCoconut;
			}
			return true;
		}
		return false;
	}
};

//AI ----- room 69 — Island -----
//AI Volcano path. Overlays: BLOND1.PIX, BLOND2.PIX.
//AI Exit markers: lm 0x417e (11x11 boxes, see header)
class Room2_69 : public Room {
public:
	Room2_69() : Room(
		2, 69,
		"Island",
		"ROM069.PIX",
		"This path leads up into a very large and hot volcano where there is a small     sacrifice area. "
		"It seems the natives on this island still use virgins to satisfythe volcano; to avoid it's "
		"eruption.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(218, 89, 285, 180, "These palm trees offer the finest in coconuts.")
		if (_gs2->sacrificeStand == 0) POI(43, 39, 139, 119, "This sacrifice stand reveals a woman. She is apparently trying to get free.")
		POI(127, 56, 234, 90, "This volcano looks like it could erupt at any time.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9c55
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 68;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Chain lm 0x783a, action lm 0x783f: girl not yet taken
		//AI (girlState != 5) - clicking her moves to room 105 (original
		//AI writes room var = 105.0, jmp hub).
		if (Common::Rect(50, 50, 200, 150).contains(x, y) && _gs2->girlState != 5) {
			r.targetRoom = 105;
			r.incrementTurn = true;
			return true;
		}
		//AI Chain lm 0x78ab, action lm 0x78b0: girl taken (girlState == 5) -
		//AI she appears on the sacrifice stand (girlPresent + sacrificeStand).
		if (Common::Rect(50, 50, 200, 150).contains(x, y) && _gs2->girlState == 5) {
			_gs2->girlPresent = 1;
			_gs2->sacrificeStand = 1;
			r.incrementTurn = true;
			return true;
		}
		//AI Coconut take (chain lm 0x792d/0x79a8), shared with room 68.
		if (Common::Rect(200, 30, 290, 150).contains(x, y)) {
			if (_gs2->coconut == 0) {
				_gs2->coconut = 1;
				r.incrementTurn = true;
			} else {
				r.message = kTakeMsgCoconut;
			}
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x348e-0x34bf): room 69 &&
	//AI sacrificeStand == 0 draws buffer-A BLOND1.PIX (loader lm 0x2c88-0x2c96)
	//AI at (44,56), mode 3. Region-B flicker (lm 0x5b2c-0x5bd6): 1/10
	//AI rolls per frame flash BLOND2.PIX over the persistent BLOND1.PIX
	//AI draw (blondFrame, advanced by LH2Animation::advanceFrames).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->sacrificeStand == 0)
			g.drawSprite(_gs2->anim.blondFrame == 2 ? "BLOND2.PIX" : "BLOND1.PIX", 44, 56);
	}

	bool operate(int x, int y, CommandResult &r) override {
		//AI Operate chain rule S (cond lm 0xbf44, action lm 0xbfa9): LITTLE
		//AI GIRL on the sacrifice stand rect x(20,290) y(50,150) strict ->
		//AI girlState=5 (she becomes the volcano girl) + slot-area erase +
		//AI VOLCANO1/VOLCANO2.PIX @(86,57) flicker (2 frames x 5 repeats,
		//AI 2000-iteration waits) + final VOLCANO.PIX @(44,40) one-shot
		//AI (not replicated - AnimSeq cannot express a trailing once-only
		//AI frame) + room54DescSkip=1 (DS:0x23d4) + loader jump lm 0x2aaa
		//AI (no turn). selectedItem NOT cleared (original quirk).
		if (Common::Rect(20, 50, 290, 150).contains(x, y) && _gs2->selectedItem == 10) {
			_gs2->girlState = 5;
			_gs2->room54DescSkip = 1;
			setAnimSeq(r.anim, {
				{ "VOLCANO1.PIX", 86, 57, 2000 },
				{ "VOLCANO2.PIX", 86, 57, 2000 },
			}, 5);
			r.graphicsReload = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 70 — Outside -----
//AI Hooded ferryman in a boat.
//AI Exit markers: lm 0x41b8 (11x11 boxes, see header)
class Room2_70 : public Room {
public:
	Room2_70() : Room(
		2, 70,
		"Outside",
		"ROM070.PIX",
		"A large hooded figure stands in a small boat up ahead. He appears to be waiting for a customer "
		"to take to Ghost Island; located in the distance.",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(350, 140, 361, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(179, 99, 234, 149, "Seems like a pretty fair price.")
		POI(44, 89, 160, 140, "The boat keeper is docked and seems to be waiting for a customer.")
		POI(119, 53, 175, 185, "There is a small island in the distance.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9e3a
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 76;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9e9b
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 71;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 71 — Outside -----
//AI Ferryman holds out his hand (toll).
//AI Exit markers: lm 0x4208 (11x11 boxes, see header)
class Room2_71 : public Room {
public:
	Room2_71() : Room(
		2, 71,
		"Outside",
		"ROM071.PIX",
		"The hooded figure holds out his hand; not saying a word! He appears to be wait- ing for a toll "
		"for his services. I would suggest not trying to stiff him!",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(1, 20, 285, 180, "This guy looks disgusting.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9efc
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 70;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 72 — (unnamed) -----
//AI Angry swamp creature with a large sword. Overlays: SWORD1.PIX, SWORD2.PIX. No room name in
//AI the original.
//AI Exit markers: lm 0x422c (11x11 boxes, see header)
class Room2_72 : public Room {
public:
	Room2_72() : Room(
		2, 72,
		nullptr,
		"ROM072.PIX",
		"There is very angry-looking swamp creature here standing in front of you with a large sword. He "
		"occasionally swings it about; as if he was trying to show is    fencing skills.",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(124, 62, 219, 180, "This guy looks like he just stepped out of the swamp.")
		POI(260, 60, 285, 180, "This doorway leads into the unknown.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9cb6
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 61;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9d17
		if (Common::Rect(180, 20, 300, 181).contains(x, y)) {
			r.targetRoom = 64;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9d78
		if (Common::Rect(410, 139, 430, 151).contains(x, y)) {
			r.targetRoom = 64;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	bool hit(int x, int y, CommandResult &r) override {
		//AI Hit chain rule 3 (cond lm 0xd75f, action lm 0xd7b5): hitting the
		//AI swamp creature moves to room 73 (its death scene, TEXT2.DAT line 30).
		if (Common::Rect(150, 20, 290, 186).contains(x, y)) {
			r.targetRoom = 73;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Room-72 sword flicker (region B lm 0x55b8-0x5697): the per-frame
	//AI roll (roll72, DS:0x2b7a, advanced every animation tick by
	//AI LH2Animation::advanceFrames) hits 1/20 each; the drawn frame
	//AI (swordFrame) persists between hits like the original's direct
	//AI draws: frame 1 draws buffer-A SWORD1.PIX (loader lm 0x2c9f-0x2cad)
	//AI at (137,71), frame 2 buffer-B SWORD2.PIX (loader lm 0x2f6d-0x2f7b).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->anim.swordFrame == 1)
			g.drawSprite("SWORD1.PIX", 137, 71);
		else if (_gs2->anim.swordFrame == 2)
			g.drawSprite("SWORD2.PIX", 137, 71);
	}

};

//AI ----- room 73 — (unnamed) -----
//AI Old forest bridge. Description line 30 (swamp creature kills you) printed inline with wait
//AI + sound effect, then exit - death scene.
class Room2_73 : public Room {
public:
	Room2_73() : Room(
		2, 73,
		nullptr,
		"ROM073.PIX",
		"Needless to say; the swamp-like creature was not amused by your efforts of      destruction "
		"against him. He quickly slices your heart with one blow to the      chest."
	) {}

	//AI Death room: the description dispatch block (lm 0x4b52-0x4b90, room==73 ->
	//AI TEXT2.DAT line 30) prints the line on entry and jumps to the
	//AI death flow lm 0xda5b (END.V2 voice + death melody + play-again query).
	//AI Checked via Room::death() in LasthalfEngine::enterRoom (game-2 branch).
	bool death() override { return true; }
};

//AI ----- room 74 — Island -----
//AI Ghost pirate digging. Overlays: SHOVEL1.PIX, SHOVEL2.PIX.
//AI Exit markers: lm 0x42aa (11x11 boxes, see header)
class Room2_74 : public Room {
public:
	Room2_74() : Room(
		2, 74,
		"Island",
		"ROM074.PIX",
		"There is some sort of ghost pirate here. He appears to be digging something     up. I wouldn't "
		"bother him; these guys don't take kindly to claim jumpers.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Region-B shovel flicker (lm 0x5cd7-0x5d81): 1/10 rolls per frame
	//AI draw SHOVEL1.PIX/SHOVEL2.PIX at (125,69) (shovelFrame, advanced
	//AI by LH2Animation::advanceFrames); gated on torch not in {1,2} and
	//AI DS:0x2ba6 == 0 (room74Flag) like the original.
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->torch != 1 && _gs2->torch != 2 && _gs2->anim.room74Flag == 0) {
			if (_gs2->anim.shovelFrame == 1)
				g.drawSprite("SHOVEL1.PIX", 125, 69);
			else if (_gs2->anim.shovelFrame == 2)
				g.drawSprite("SHOVEL2.PIX", 125, 69);
		}
	}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(119, 61, 209, 175, "This guy looks very busy... and very dangerous.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xa142
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 90;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Coconut takes (chain lm 0x7b04/0x7b70 left rect, lm 0x7be3/0x7c4d
		//AI right rect) - two candidate spots in room 74, same item var.
		if (Common::Rect(1, 20, 150, 180).contains(x, y) ||
		    Common::Rect(180, 20, 250, 180).contains(x, y)) {
			if (_gs2->coconut == 0) {
				_gs2->coconut = 1;
				r.incrementTurn = true;
			} else {
				r.message = kTakeMsgCoconut;
			}
			return true;
		}
		return false;
	}
};

//AI ----- room 75 — Island -----
//AI Ghost Island paradise description.
//AI Exit markers: lm 0x4262 (11x11 boxes, see header)
class Room2_75 : public Room {
public:
	Room2_75() : Room(
		2, 75,
		"Island",
		"ROM075.PIX",
		"This paradise is known as Ghost Island. Filled with tropical plants; and        beautiful palm "
		"trees; the beaches are a perfect vacation spot for ghosts; ghoulsand pirates.",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(34, 111, 92, 171, "This sign looks as though its been here a very long time.")
		POI(91, 21, 285, 152, "These palm trees offer the finest in coconuts.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0x9f5d
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 70;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0x9fbe
		if (Common::Rect(315, 139, 330, 151).contains(x, y)) {
			r.targetRoom = 68;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa01f
		if (Common::Rect(10, 20, 200, 211).contains(x, y)) {
			r.targetRoom = 68;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa080
		if (Common::Rect(410, 139, 430, 151).contains(x, y)) {
			r.targetRoom = 90;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa0e1
		if (Common::Rect(200, 20, 290, 211).contains(x, y)) {
			r.targetRoom = 90;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Coconut take (chain lm 0x7cc5/0x7d31).
		if (Common::Rect(1, 20, 280, 180).contains(x, y)) {
			if (_gs2->coconut == 0) {
				_gs2->coconut = 1;
				r.incrementTurn = true;
			} else {
				r.message = kTakeMsgCoconut;
			}
			return true;
		}
		return false;
	}
};

//AI ----- room 76 — Outside -----
//AI Forest bridge description.
//AI Exit markers: lm 0x42ce (11x11 boxes, see header)
class Room2_76 : public Room {
public:
	Room2_76() : Room(
		2, 76,
		"Outside",
		"ROM076.PIX",
		"Located in the darkness of the forest; you come upon a very old bridge which    provides a "
		"passage over the dangerous jagged rocks below.",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(350, 140, 361, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(79, 98, 220, 181, "This bridge looks very old.")
		POI(168, 45, 191, 70, "The lantern illuminates this bridge.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xa1a3
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 50;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa204
		if (Common::Rect(349, 139, 361, 151).contains(x, y)) {
			r.targetRoom = 70;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa265
		if (Common::Rect(100, 20, 250, 180).contains(x, y)) {
			r.targetRoom = 70;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 79 — (unnamed) -----
//AI Stub for the hit-chain rule-2 target (action lm 0xd754) and the dead
//AI OPERATE rule (lm 0xb84c). Room 79 has no content in the original
//AI either: no loader block (chain lm 0x219d), no room-name entry (chain
//AI lm 0xb73) and no description-dispatch entry (lm 0x4640-0x4f05) -
//AI verified via the deduplicated const pool (79.0 exists only at
//AI DS:0x2c78, referenced only at lm 0x6893/0xb877/0xd756). Like rooms
//AI 16/17 it inherits the previous room's background (nullptr pix); with
//AI no name entry the name renders as "Unknown". No command rules
//AI reference room 79 in the original.
class Room2_79 : public Room {
public:
	Room2_79() : Room(
		2, 79,
		nullptr,
		nullptr,
		nullptr
	) {}

};

//AI ----- room 90 — Island -----
//AI Old beach house. Overlay: DOORISLN.PIX.
//AI Exit markers: lm 0x4304 (11x11 boxes, see header)
class Room2_90 : public Room {
public:
	Room2_90() : Room(
		2, 90,
		"Island",
		"ROM090.PIX",
		"There is an old beach house here which looks as though it may be haunted as you notice the "
		"strange shadows and sounds from inside.",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(350, 140, 361, 151),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		//AI Original behaviour: the original's examine var for this door
		//AI (old door90, DS:0x2822) is never written by anything, so the
		//AI original always reports "The door is closed." With Original
		//AI Behaviour disabled, report the real state via door90Open
		//AI (user request). The two guards are mutually exclusive.
		if (!_gs2->originalBehaviour && _gs2->door90Open == 1) POI(125, 89, 158, 119, "The door is open.")
		if (_gs2->originalBehaviour || _gs2->door90Open == 0) POI(125, 89, 158, 119, "The door is closed.")
		POI(86, 73, 236, 132, "This house looks haunted.")
		POI(1, 20, 99, 180, "These palm trees offer the finest in coconuts.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xa2c6
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 75;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa333
		if (Common::Rect(349, 139, 361, 151).contains(x, y) && _gs2->door90Open == 0) {
			r.message = Command::kGoMsgCantWalk;
			return true;
		}
		//AI lm 0xa3a9
		if (Common::Rect(100, 50, 220, 180).contains(x, y) && _gs2->door90Open == 0) {
			r.message = Command::kGoMsgCantWalk;
			return true;
		}
		//AI lm 0xa424
		if (Common::Rect(349, 139, 361, 151).contains(x, y) && _gs2->door90Open == 1) {
			r.targetRoom = 91;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa496
		if (Common::Rect(150, 50, 220, 151).contains(x, y) && _gs2->door90Open == 1) {
			r.targetRoom = 91;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa4f7
		if (Common::Rect(410, 139, 430, 151).contains(x, y)) {
			r.targetRoom = 74;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa558
		if (Common::Rect(200, 20, 290, 180).contains(x, y)) {
			r.targetRoom = 74;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Coconut take (chain lm 0x7a20/0x7a8c).
		if (Common::Rect(1, 20, 150, 180).contains(x, y)) {
			if (_gs2->coconut == 0) {
				_gs2->coconut = 1;
				r.incrementTurn = true;
			} else {
				r.message = kTakeMsgCoconut;
			}
			return true;
		}
		return false;
	}

	bool open(int x, int y, CommandResult &r) override {
		//AI Open chain rule R8 (cond lm 0xafaa, action lm 0xb00c): house
		//AI door rect x(50,200) y(20,151) strict, door90Open==0 -> door90Open=1 +
		//AI delay + composer redraw jump lm 0x31f4 (no turn increment).
		//AI The redraw draws DOORISLN.PIX @(128,90) via the door90Open==1
		//AI overlay below.
		if (Common::Rect(50, 20, 200, 151).contains(x, y) && _gs2->door90Open == 0) {
			_gs2->door90Open = 1;
			r.graphicsReload = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A lm 0x3451-0x3485): room 90 && door90Open == 1
	//AI draws buffer-A DOORISLN.PIX (loader lm 0x2ccd-0x2cdb) at (128,90),
	//AI mode 3. Matches the door90Open note in lh2state.h.
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->door90Open == 1)
			g.drawSprite("DOORISLN.PIX", 128, 90);
	}

};

//AI ----- room 91 — Entrance Hall -----
//AI Grand staircase + floating ghost. Overlays: GHST1.PIX, GHST2.PIX.
//AI Exit markers: lm 0x4362 (11x11 boxes, see header)
class Room2_91 : public Room {
public:
	Room2_91() : Room(
		2, 91,
		"Entrance Hall",
		"ROM091.PIX",
		"Located in the entrance hall; a grand staircase winds up into the unknown and a ghost-like "
		"creature is floating throughout the room.",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	//AI Region-B ghost (lm 0x51d6-0x53b1): the per-frame counter cycles
	//AI GHST1.PIX/GHST2.PIX/GHST3.PIX at the moving ghost position
	//AI (ghostFrame/ghostX/ghostY, advanced by LH2Animation::advanceFrames).
	//AI The original draws them with mode-4 XOR blits (the pix are
	//AI white-on-black), so the engine uses drawSpriteXor.
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->anim.ghostFrame == 1)
			g.drawSpriteXor("GHST1.PIX", _gs2->ghostX, _gs2->ghostY);
		else if (_gs2->anim.ghostFrame == 2)
			g.drawSpriteXor("GHST2.PIX", _gs2->ghostX, _gs2->ghostY);
		else if (_gs2->anim.ghostFrame == 3)
			g.drawSpriteXor("GHST3.PIX", _gs2->ghostX, _gs2->ghostY);
	}

	bool examine(int x, int y, ExamineResult &r) override {
		//AI In-game examine pre-rule C (LASTHALF.EXE button-1 chain cond lm
		//AI 0x6f8f, action lm 0x6ff7) - identical to hit rule 4: examining the
		//AI floating ghost (cursor inside its 40x50 box, strict bounds) moves
		//AI to room 104 (ghost death scene, TEXT2.DAT line 41). Emitted before
		//AI the EXAM2.EXE hotspots (original pre-rule order); the box
		//AI tracks the moving ghost position (region-B animation,
		//AI LH2Animation::advanceFrames).
		if (x > _gs2->ghostX && x < _gs2->ghostX + 40 &&
			    y > _gs2->ghostY && y < _gs2->ghostY + 50) {
			r.targetRoom = 104;
			return true;
		}
		POI(247, 29, 285, 103, "This picture is completely covered with swamp weed and webs.")
		POI(183, 103, 287, 168, "These stairs twist up into darkness.")
		POI(27, 21, 100, 59, "This upstairs door leads into the unknown.")
		POI(1, 64, 50, 180, "This doorway leads into the kitchen.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xa5b9
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 90;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa61a
		if (Common::Rect(315, 139, 330, 151).contains(x, y)) {
			r.targetRoom = 94;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa67b
		if (Common::Rect(10, 40, 100, 160).contains(x, y)) {
			r.targetRoom = 94;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa6dc
		if (Common::Rect(410, 139, 430, 151).contains(x, y)) {
			r.targetRoom = 92;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	bool hit(int x, int y, CommandResult &r) override {
		//AI Hit chain rule 4 (cond lm 0xd7c0, action lm 0xd828): hitting the
		//AI floating ghost - cursor inside its 40x50 box (original computes
		//AI ghost+40/ghost+50 via RT3F_127 float adds and compares with
		//AI RT3F_161/RT3F_159; strict bounds) - moves to room 104 (ghost death
		//AI scene, TEXT2.DAT line 41). The box tracks the moving ghost
		//AI position (region-B animation lm 0x51d6-0x53b1, wired in
		//AI LH2Animation::advanceFrames).
		if (x > _gs2->ghostX && x < _gs2->ghostX + 40 &&
			    y > _gs2->ghostY && y < _gs2->ghostY + 50) {
			r.targetRoom = 104;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Close chain rule R6 (cond lm 0xb66d) is NOT emitted: it guards on
	//AI DS:0x3364==1.0, a never-written var (second half of the same 8-byte
	//AI zero gap as Room2_46's R1; no loader record and no code in any game
	//AI binary writes it), so the rule is dead in the original. It was
	//AI presumably meant to close the beach-house door (mirror of open rule
	//AI R8, same rect x(50,200) y(20,151)) but guards on the wrong var -
	//AI in the original this door opens but never closes, and a CLOSE click
	//AI on it falls through to the fallback "You can't close that!".

};

//AI ----- room 92 — Hall -----
//AI Hall with two doors and a window. Overlays: D92A.PIX, D92B.PIX.
//AI Exit markers: lm 0x43aa (11x11 boxes, see header)
class Room2_92 : public Room {
public:
	Room2_92() : Room(
		2, 92,
		"Hall",
		"ROM092.PIX",
		"This hall contains two doors and a window up ahead providing a view of the back of the house. "
		"The floorboards and walls are covered with dust and there is a    strange musty smell coming "
		"from one of the rooms.",
		{
			Common::Rect(350, 195, 361, 206),
			Common::Rect(315, 140, 326, 151),
			Common::Rect(410, 140, 421, 151),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		if (_gs2->door92Right == 0) POI(227, 54, 285, 180, "This door is closed.")
		if (_gs2->door92Right == 1) POI(227, 54, 285, 180, "This doorway leads into a room.")
		POI(116, 60, 200, 131, "This window gives a view of the backyard.")
		if (_gs2->door92Left == 0) POI(1, 40, 70, 180, "This door is closed.")
		if (_gs2->door92Left == 1) POI(1, 40, 70, 180, "This doorway leads into a room.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xa74e
		if (Common::Rect(315, 139, 330, 151).contains(x, y) && _gs2->door92Right == 1) {
			r.targetRoom = 100;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa7c2
		if (Common::Rect(10, 20, 100, 151).contains(x, y) && _gs2->door92Right == 1) {
			r.targetRoom = 100;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa833
		if (Common::Rect(410, 139, 430, 151).contains(x, y) && _gs2->door92Left == 1) {
			r.targetRoom = 101;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa8a5
		if (Common::Rect(200, 20, 300, 151).contains(x, y) && _gs2->door92Left == 1) {
			r.targetRoom = 101;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xa906
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 91;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	bool open(int x, int y, CommandResult &r) override {
		//AI Open chain rule R6 (cond lm 0xaec6, action lm 0xaf28): LEFT
		//AI door rect x(10,100) y(20,151) strict, door92Right==0 ->
		//AI door92Right=1 + delay + composer redraw jump lm 0x31f4 (no
		//AI turn increment). Note the original's var/screen-side crossing:
		//AI the LEFT rect sets door92Right (draws D92A.PIX @(19,53)).
		if (Common::Rect(10, 20, 100, 151).contains(x, y) && _gs2->door92Right == 0) {
			_gs2->door92Right = 1;
			r.graphicsReload = true;
			return true;
		}
		//AI Rule R7 (cond lm 0xaf38, action lm 0xaf9a): RIGHT door rect
		//AI x(200,290) y(20,151) strict, door92Left==0 -> door92Left=1
		//AI (draws D92B.PIX @(243,55)).
		if (Common::Rect(200, 20, 290, 151).contains(x, y) && _gs2->door92Left == 0) {
			_gs2->door92Left = 1;
			r.graphicsReload = true;
			return true;
		}
		return false;
	}

	bool close(int x, int y, CommandResult &r) override {
		//AI Close chain rule R4 (cond lm 0xb58d, action lm 0xb5f2): LEFT
		//AI door rect x(10,100) y(20,151) strict, door92Right==1 ->
		//AI door92Right=0 + post-command hub jump lm 0xafc (turn
		//AI increment). Same var/screen-side crossing as the open rule:
		//AI the LEFT rect guards door92Right.
		if (Common::Rect(10, 20, 100, 151).contains(x, y) && _gs2->door92Right == 1) {
			_gs2->door92Right = 0;
			r.incrementTurn = true;
			return true;
		}
		//AI Rule R5 (cond lm 0xb5fd, action lm 0xb662): RIGHT door rect
		//AI x(200,290) y(20,151) strict, door92Left==1 -> door92Left=0 +
		//AI post-command hub jump lm 0xafc (turn increment).
		if (Common::Rect(200, 20, 290, 151).contains(x, y) && _gs2->door92Left == 1) {
			_gs2->door92Left = 0;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlays (region A lm 0x33d7-0x3448): room 92 door overlays.
	//AI door92Right == 1 draws buffer-A D92A.PIX (loader lm 0x2cfb-0x2d09) at
	//AI (19,53); door92Left == 1 draws buffer-B D92B.PIX (loader lm 0x2fb2-0x2fc0)
	//AI at (243,55). Both mode 3.
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->door92Right == 1)
			g.drawSprite("D92A.PIX", 19, 53);
		if (_gs2->door92Left == 1)
			g.drawSprite("D92B.PIX", 243, 55);
	}

};

//AI ----- room 94 — Kitchen -----
//AI Kitchen with refrigerator. Overlays: FRIDG.PIX (room guard), KITCHEN1.PIX/KITCHEN2.PIX
//AI (state-cond).
//AI Exit markers: lm 0x417e (11x11 boxes, see header)
class Room2_94 : public Room {
public:
	Room2_94() : Room(
		2, 94,
		"Kitchen",
		"ROM094.PIX",
		"This must be the kitchen; with it's old-fashioned decor and appliances. Such as the "
		"refrigerator; probably not plugged and still containing food. There is also an unusual smell "
		"coming from a lady standing in front of the sink with her back towards you.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		//AI In-game examine pre-rule A (LASTHALF.EXE button-1 chain cond lm
		//AI 0x6e98, action lm 0x6efc) - identical to hit rule 5: examining the
		//AI kitchen switch flips it 0->1 (original also PUTs/blits the switch
		//AI overlay at (74,46), lm 0x6f04-0x6f17 - one-shot draws, not wired;
		//AI no reply text, the original jumps straight to the main loop).
		if (Common::Rect(100, 30, 250, 150).contains(x, y) && _gs2->kitchenSwitch == 0) {
			_gs2->kitchenSwitch = 1;
			return true;
		}
		//AI In-game examine pre-rule B (cond lm 0x6f1d, action lm 0x6f84) -
		//AI identical to hit rule 6: with the switch flipped, examining the
		//AI same rect moves to room 95 (lady death scene, TEXT2.DAT line 36).
		if (Common::Rect(100, 30, 250, 150).contains(x, y) && _gs2->kitchenSwitch == 1) {
			r.targetRoom = 95;
			return true;
		}
		//AI EXAM2.EXE hotspots below (chain target of the button-1 handler).
		POI(251, 117, 285, 180, "It's a small table.")
		if (_gs2->door94Fridge == 0) POI(231, 59, 285, 148, "The refrigerator door is closed.")
		if (_gs2->door94Fridge == 1) POI(231, 59, 285, 148, "The refrigerator door is open.")
		POI(70, 40, 148, 125, "There is a lady here standing in front of a sink.")
		POI(10, 120, 166, 170, "It's just an average table.")
		POI(1, 48, 37, 101, "It's a picture of a sea horse.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xa967
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 91;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	bool hit(int x, int y, CommandResult &r) override {
		//AI Hit chain rule 5 (cond lm 0xd833, action lm 0xd897): hitting the
		//AI kitchen switch flips it 0->1. Original also PUTs/blits the switch
		//AI overlay at (74,46) (lm 0xd89f-0xd8b2) - one-shot draws; the
		//AI state-conditional KITCHEN1/KITCHEN2 backgrounds (lm 0x2fc3/0x3002)
		//AI are not yet wired into the room draw.
		if (Common::Rect(100, 30, 250, 150).contains(x, y) && _gs2->kitchenSwitch == 0) {
			_gs2->kitchenSwitch = 1;
			r.incrementTurn = true;
			return true;
		}
		//AI Hit chain rule 6 (cond lm 0xd8b8, action lm 0xd91f): with the switch
		//AI flipped, hitting the same rect moves to room 95 (lady death scene,
		//AI TEXT2.DAT line 36).
		if (Common::Rect(100, 30, 250, 150).contains(x, y) && _gs2->kitchenSwitch == 1) {
			r.targetRoom = 95;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	bool open(int x, int y, CommandResult &r) override {
		//AI Open chain rule R9 (cond lm 0xb01c, action lm 0xb07e): fridge
		//AI rect x(200,290) y(20,151) strict, door94Fridge==0 ->
		//AI door94Fridge=1 + one-shot PUT of buffer-A FRIDG.PIX @(192,59)
		//AI (lm 0xb086-0xb099) + delay + main-loop jump lm 0x4f05 (NO
		//AI redraw, no turn increment). The engine's unconditional
		//AI post-command redraw covers the one-shot PUT via the
		//AI door94Fridge==1 overlay in drawSprites.
		if (Common::Rect(200, 20, 290, 151).contains(x, y) && _gs2->door94Fridge == 0) {
			_gs2->door94Fridge = 1;
			r.graphicsReload = true;
			return true;
		}
		return false;
	}

	bool close(int x, int y, CommandResult &r) override {
		//AI Close chain rule R9 (cond lm 0xb7c8, action lm 0xb82d): fridge
		//AI rect x(200,290) y(20,151) strict, door94Fridge==1 ->
		//AI door94Fridge=2 (NOT 0: after open+close the fridge can never be
		//AI re-opened, the open rule requires ==0) + post-command hub jump
		//AI lm 0xafc (turn increment). The composer never reads
		//AI door94Fridge (the open-fridge visual is the open rule's one-shot
		//AI PUT, replicated as the ==1 drawSprites overlay), so value 2
		//AI simply stops the overlay and matches no examine POI text.
		if (Common::Rect(200, 20, 290, 151).contains(x, y) && _gs2->door94Fridge == 1) {
			_gs2->door94Fridge = 2;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlays (region A lm 0x3360-0x33ce): room 94 draws the
	//AI buffer-B kitchen file at (74,46) by kitchenSwitch: == 0 KITCHEN1.PIX
	//AI (loader lm 0x2fc9-0x2fed), == 1 KITCHEN2.PIX (loader lm 0x2ff6-0x301d).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->kitchenSwitch == 0)
			g.drawSprite("KITCHEN1.PIX", 74, 46);
		if (_gs2->kitchenSwitch == 1)
			g.drawSprite("KITCHEN2.PIX", 74, 46);
		//AI Open-handler one-shot (lm 0xb069-0xb099): the fridge rule requires
		//AI door94Fridge == 0, sets it to 1 and PUTs buffer-A FRIDG.PIX
		//AI (loader lm 0x2d12-0x2d20) at (192,59); replicated here as a
		//AI persistent state draw. The composer's own fridge block (lm
		//AI 0x3323-0x3357, @(183,59)) guards on DS:0x26de == 1, a var never
		//AI written in LASTHALF.EXE or EXAM2.EXE - dead code, not emitted.
		if (_gs2->door94Fridge == 1)
			g.drawSprite("FRIDG.PIX", 192, 59);
	}

};

//AI ----- room 95 — (unnamed) -----
//AI Description line 36 (lady stabs you) printed inline with wait + sound effect, then exit -
//AI death scene.
class Room2_95 : public Room {
public:
	Room2_95() : Room(
		2, 95,
		nullptr,
		"ROM095.PIX",
		"This lady seems unamused by uninvited dinner guests. You try to run; but your   efforts are "
		"useless as she begins to stab your chest."
	) {}

	//AI Death room: the description dispatch block (lm 0x4c0c-0x4c44, room==95 ->
	//AI TEXT2.DAT line 36) prints the line on entry and jumps to the
	//AI death flow lm 0xda5b (END.V2 voice + death melody + play-again query).
	//AI Checked via Room::death() in LasthalfEngine::enterRoom (game-2 branch).
	bool death() override { return true; }
};

//AI ----- room 100 — Room -----
//AI Spiderwebs, bed and dresser. Overlay: BOTTLE1.PIX.
//AI Exit markers: lm 0x417e (11x11 boxes, see header)
class Room2_100 : public Room {
public:
	Room2_100() : Room(
		2, 100,
		"Room",
		"ROM100.PIX",
		"This room is quite scary-looking with it's walls covered with spiderwebs and    dust. There is "
		"both a bed and dresser here with odd-looking paintings on the    walls.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		if (_gs2->rum == 0) POI(191, 54, 204, 80, "There is a bottle of rum here.")
		POI(165, 72, 254, 145, "This dresser contains nothing but dust.")
		//AI original rect is empty - never fires in the original:
		//AI POI(95, 147, 153, 100, "Who knows who this is a picture of.")
		POI(12, 49, 62, 116, "This open window reveals a large pirate ship in the distance.")
		POI(103, 103, 142, 174, "This bed looks very dusty.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xa9c8
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 92;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Rum bottle take (chain lm 0x76bf, action lm 0x76c4). No message,
		//AI no one-shot draws in the original action.
		if (Common::Rect(190, 50, 230, 70).contains(x, y) && _gs2->rum == 0) {
			_gs2->rum = 1;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Open chain rule R14 (snooping message, cond lm 0xb225) is NOT
	//AI emitted here: its original chain position is after the unguarded
	//AI coconut rule (lm 0xb0a4), so it lives in Command::runOpen2
	//AI (command.cpp) with an explicit room compare - see the note there.

	//AI Composer overlay (region A lm 0x32e9-0x331a): room 100 && rum == 0
	//AI draws buffer-A file BOTTLE1.PIX (loader lm 0x2d29-0x2d37) at
	//AI (192,56), mode 3. rum == 0 = bottle still lying in the room.
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->rum == 0)
			g.drawSprite("BOTTLE1.PIX", 192, 56);
	}

};

//AI ----- room 101 — Room -----
//AI Old king-size bed. Overlays: HAND1.PIX, HAND2.PIX, HAND3.PIX.
//AI Exit markers: lm 0x417e (11x11 boxes, see header)
class Room2_101 : public Room {
public:
	Room2_101() : Room(
		2, 101,
		"Room",
		"ROM101.PIX",
		"This place looks as though it's at least a few hundred years old. There is a    king size bed "
		"(with who knows what underneath) and a large shelf-like dresser   beside it.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	//AI Region-B hand flicker (lm 0x5bdc-0x5cd1) + composer overlay
	//AI (region A lm 0x3570-0x35a7): while DS:0x26e2 == 0 (room101Flag)
	//AI the persistent composer draw is arg block 0x1870 (buffer-B =
	//AI HAND2.PIX) at (158,136); per frame INT(RND*10) rolls 1/2/3 draw
	//AI arg blocks 0x1866 (buffer-A = HAND1.PIX), 0x1870 (HAND2.PIX)
	//AI and 0x1852 (its own buffer, loaded with HAND3.PIX for room 101
	//AI at lm 0x3863-0x3879) at the same position - advanced by
	//AI LH2Animation::advanceFrames. The arg block -> buffer mapping is
	//AI confirmed by room 92's composer (D92A/buffer-A via 0x1866,
	//AI D92B/buffer-B via 0x1870, lm 0x33d4-0x3448).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->anim.room101Flag == 0) {
			if (_gs2->anim.handFrame == 1)
				g.drawSprite("HAND1.PIX", 158, 136);
			else if (_gs2->anim.handFrame == 3)
				g.drawSprite("HAND3.PIX", 158, 136);
			else
				g.drawSprite("HAND2.PIX", 158, 136);
		}
	}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(227, 52, 272, 124, "This open window allows a slight breeze to blow in.")
		POI(136, 48, 196, 103, "This picture is quite dusty.")
		POI(105, 105, 285, 180, "This bed seems to habited by a strange ghost located beneath the bed. Nothing   too different...")
		POI(33, 43, 106, 144, "This shelf-like cabinet contains nothing.")
		POI(1, 53, 33, 94, "Some sort of strange picture.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xaa29
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 92;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

};

//AI ----- room 102 — Island -----
//AI Wooden plank guarded by the ghost pirate first mate.
//AI Exit markers: lm 0x417e (11x11 boxes, see header)
class Room2_102 : public Room {
public:
	Room2_102() : Room(
		2, 102,
		"Island",
		"ROM102.PIX",
		"The wooden plank is heavily guarded by a strange fellow. He looks as if he wouldbe best "
		"described as a ghost pirate; first mate perhaps. There is a large pirateship revealed behind "
		"him with sounds of the ocean in the distance.",
		{
			Common::Rect(350, 195, 361, 206),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(1, 20, 285, 180, "The ghost is guarding the front of this very large pirate ship.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xaa8a
		if (Common::Rect(349, 194, 361, 211).contains(x, y)) {
			r.targetRoom = 68;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Composer overlay (region A redraw lm 0x326e-0x32a3): room 102 loads
	//AI LASTHAF5.PIX into the 0x19be area (lm 0x328e) and draws it via arg
	//AI block 0x1852 at (0,187), mode 3. Unconditional in room 102.
	void drawSprites(RoomGraphics &g) const override {
		g.drawSprite("LASTHAF5.PIX", 0, 187);
	}

	bool operate(int x, int y, CommandResult &r) override {
		//AI Operate chain rule P1 (cond lm 0xc36e, action lm 0xc3d3):
		//AI MIXED DRINK on the pirate rect x(1,290) y(20,180) strict ->
		//AI deselect + "The pirate takes the mixed drink..."
		//AI (desc@DS:0x3796) + busy-wait (50000 iterations, replaced by
		//AI the engine's wall-clock pre-delay) + jump to the ENDING
		//AI cutscene (lm 0xebaf) - signalled via r.startEnding, wired in
		//AI LasthalfEngine::applyPostAction. No turn increment (not via
		//AI lm 0xafc).
		if (Common::Rect(1, 20, 290, 180).contains(x, y) && _gs2->selectedItem == 16) {
			_gs2->selectedItem = 0;
			r.message = "The pirate takes the mixed drink and then prepares to shove off!";  //AI was kOperate2PirateTakes (DS:0x3796)
			r.startEnding = true;
			return true;
		}
		//AI Operate chain rule P2 (cond lm 0xc411, action lm 0xc484): same
		//AI rect with selectedItem==13 (CLOSED BOTTLE) or ==14 (OPEN
		//AI BOTTLE or COCONUT - shared ID quirk) -> pirate rejection
		//AI (desc@DS:0x37de) + deselect + main-loop jump lm 0x4f05 (no
		//AI turn).
		if (Common::Rect(1, 20, 290, 180).contains(x, y) &&
			(_gs2->selectedItem == 13 || _gs2->selectedItem == 14)) {
			_gs2->selectedItem = 0;
			r.message = "'What's this!,' cries the pirate. 'I like my rum prepared the tropical way!'";
			//AI was kOperate2PirateReject (DS:0x37de)
			return true;
		}
		return false;
	}

};

//AI ----- room 103 — (unnamed) -----
//AI Description line 40 (ghost woman catches thief) printed inline with wait + sound effect -
//AI death scene.
class Room2_103 : public Room {
public:
	Room2_103() : Room(
		2, 103,
		nullptr,
		"ROM103.PIX",
		"'You are fool to steal from me!!!' Cries the mysterious ghost woman. She appearsnot to take "
		"kindly to thieves as she slowly begins to dismember you body limb   from limb."
	) {}

	//AI Death room: the description dispatch block (lm 0x4c92-0x4cca, room==103 ->
	//AI TEXT2.DAT line 40) prints the line on entry and jumps to the
	//AI death flow lm 0xda5b (END.V2 voice + death melody + play-again query).
	//AI Checked via Room::death() in LasthalfEngine::enterRoom (game-2 branch).
	bool death() override { return true; }
};

//AI ----- room 104 — (unnamed) -----
//AI Description line 41 ('FOOL!' ghost tears your heart out) printed inline with wait + sound
//AI effect - death scene.
class Room2_104 : public Room {
public:
	Room2_104() : Room(
		2, 104,
		nullptr,
		"ROM104.PIX",
		"'FOOL!' Cries the ghost. 'I've got you now!!! And that he does... As the phantomtears your "
		"heart from your body the sounds of horror echo throughout the sky."
	) {}

	//AI Death room: the description dispatch block (lm 0x4cd3-0x4d0b, room==104 ->
	//AI TEXT2.DAT line 41) prints the line on entry and jumps to the
	//AI death flow lm 0xda5b (END.V2 voice + death melody + play-again query).
	//AI Checked via Room::death() in LasthalfEngine::enterRoom (game-2 branch).
	bool death() override { return true; }
};

//AI ----- room 105 — (unnamed) -----
//AI Description line 43 (volcano punishes you) printed inline with wait + sound effect - death
//AI scene.
class Room2_105 : public Room {
public:
	Room2_105() : Room(
		2, 105,
		nullptr,
		"ROM105.PIX",
		"It would appear the volcano is not pleased with your efforts to take it's virginaway from this "
		"area. Fire and lava begin to shoot into the sky as well as large boulders. One of which seems "
		"to fly towards your head; killing you instantly."
	) {}

	//AI Death room: the description dispatch block (lm 0x4d14-0x4d4c, room==105 ->
	//AI TEXT2.DAT line 43) prints the line on entry and jumps to the
	//AI death flow lm 0xda5b (END.V2 voice + death melody + play-again query).
	//AI Checked via Room::death() in LasthalfEngine::enterRoom (game-2 branch).
	bool death() override { return true; }
};

//AI ----- room 200 — (unnamed) -----
//AI Coffin room with lit candles. Overlays: VAMP1.PIX, VAMP2.PIX (room guards), VAMP3.PIX
//AI (state-cond).
//AI Exit markers: lm 0x3edb (11x11 boxes, see header)
class Room2_200 : public Room {
public:
	Room2_200() : Room(
		2, 200,
		nullptr,
		"ROM200.PIX",
		"This room is filled with lit candles which illuminate the walls with a glow     of red. Large "
		"coffins decor this room of horror as cobwebs hang from the        ceiling. Something tells your "
		"senses this might not be the best place to go     snooping.",
		{
			Common::Rect(410, 160, 421, 171),
		}
	) {}

	bool examine(int x, int y, ExamineResult &r) override {
		POI(232, 73, 285, 180, "The doorway leads back into the corridor.")
		POI(118, 150, 247, 180, "There is a coffin lid sitting on an opened coffin.")
		if (_gs2->coffin == 0) POI(65, 69, 116, 163, "This coffin is closed.")
		if (_gs2->coffin == 1) POI(65, 69, 116, 163, "This coffin has been opened, revealing a strange creature inside.")
		if (_gs2->coffin == 2) POI(65, 69, 116, 163, "This opened coffin reveals a dead vampire.")
		POI(2, 101, 84, 127, "There are many lit candles sitting on this box.")
		POI(5, 66, 40, 89, "There are a couple of lit candles here.")
		return false;
	}

	bool go(int x, int y, CommandResult &r) override {
		//AI lm 0xaaeb
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(405, 155, 430, 180).contains(x, y)) {
			r.targetRoom = 2;
			r.incrementTurn = true;
			return true;
		}
		//AI lm 0xab56
		//AI original also sets passageFlag=0 (subsumed by the
		//AI static maze resolution; passageFlag is only read by the maze table)
		if (Common::Rect(200, 55, 290, 180).contains(x, y)) {
			r.targetRoom = 2;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}


	bool take(int x, int y, CommandResult &r) override {
		//AI Flute take (chain lm 0x7db8, action lm 0x7dbd): the dead vampire's
		//AI coffin (coffin==2) reveals the flute; flute:=1 (pending, const
		//AI @DS:0x19a6). Original also plays two RT3E_132/133/134 erase
		//AI triples (lm 0x7dcf-0x7e03): the flute rect (88,91)-(98,115) and
		//AI the panel rect (301,131)-(449,219) - both subsumed by the engine's
		//AI every-frame redraw (the flute==0 drawSprites overlay stops
		//AI drawing; drawInventory promotes flute 1->2). Jumps to continuation
		//AI lm 0x3999, which branches on the book state and BLOADs book pixs
		//AI (not yet mapped).
		if (Common::Rect(50, 80, 150, 120).contains(x, y) &&
		    _gs2->coffin == 2 && _gs2->flute == 0) {
			_gs2->flute = 1;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	bool hit(int x, int y, CommandResult &r) override {
		//AI Hit chain rule 7 (cond lm 0xd92a, action lm 0xd991): hitting the
		//AI opened coffin (coffin==1, creature inside) moves to room 201
		//AI (vampire death scene, TEXT2.DAT line 45).
		if (Common::Rect(50, 30, 180, 150).contains(x, y) && _gs2->coffin == 1) {
			r.targetRoom = 201;
			r.incrementTurn = true;
			return true;
		}
		return false;
	}

	//AI Open chain rule R12 (coffin open, cond lm 0xb139) is NOT emitted
	//AI here: its original chain position is after the unguarded coconut
	//AI rule (lm 0xb0a4), so it lives in LH2Logic::runOpen (lh2logic.cpp)
	//AI with an explicit room compare - see the note there.

	bool close(int x, int y, CommandResult &r) override {
		//AI Close chain rule R7 (cond lm 0xb6dd, action lm 0xb744): coffin
		//AI rect x(50,180) y(30,150) strict, coffin==1 (opened, creature
		//AI inside) -> coffin=0 (closed again) + post-command hub jump
		//AI lm 0xafc (turn increment). Same rect as open rule R12.
		if (Common::Rect(50, 30, 180, 150).contains(x, y) && _gs2->coffin == 1) {
			_gs2->coffin = 0;
			r.incrementTurn = true;
			return true;
		}
		//AI Rule R8 (cond lm 0xb74f, action lm 0xb7b4): same rect,
		//AI coffin>1 (==2, dead vampire inside) -> "The lid won't fit back
		//AI on!" (desc@DS:0x3368) + main-loop jump lm 0x4f05 (no turn
		//AI increment, no reload). The coffin cannot be closed with the dead
		//AI vampire inside.
		if (Common::Rect(50, 30, 180, 150).contains(x, y) && _gs2->coffin > 1) {
			r.message = "The lid won't fit back on!";  //AI was kClose2LidWontFit (DS:0x3368)
			return true;
		}
		return false;
	}

	//AI Composer overlays (region A lm 0x360e-0x367f): room 200 coffin states.
	//AI coffin == 2 draws buffer-B VAMP3.PIX (loader lm 0x3054-0x307b) at
	//AI (56,70); coffin == 1 draws buffer-A VAMP1.PIX (loader lm 0x2d57-0x2d65)
	//AI at (56,70). Both mode 3. coffin == 0 (VAMP2.PIX) draw not yet found.
	//AI Staked coffin with the flute not yet taken (coffin==2 && flute==0)
	//AI also draws FLUTE.PIX @(88,91): the K rule's one-shot reveal blit
	//AI (lm 0xc1c9-0xc1dc). The original has no composer block for the
	//AI flute, so a full redraw loses it there as well; the engine redraws
	//AI every frame, so the flute is a state-driven overlay until taken
	//AI (the take action's erase triple lm 0x7dcf-0x7e03 covers exactly
	//AI this rect, (88,91)-(98,115)).
	void drawSprites(RoomGraphics &g) const override {
		if (_gs2->coffin == 2)
			g.drawSprite("VAMP3.PIX", 56, 70);
		if (_gs2->coffin == 1)
			g.drawSprite("VAMP1.PIX", 56, 70);
		if (_gs2->coffin == 2 && _gs2->flute == 0)
			g.drawSprite("FLUTE.PIX", 88, 91);
	}

	bool operate(int x, int y, CommandResult &r) override {
		//AI Operate chain rule K (cond lm 0xc0db, action lm 0xc151): STAKE
		//AI on the coffin rect x(50,180) y(30,150) strict with coffin==1
		//AI -> coffin=2 (dead vampire) + stake-slot erase (RT3E_132/133/134
		//AI lm 0xc159-0xc177; the slot maxState=2 guard makes the panel draw
		//AI nothing, matching the original panel routine lm 0x3d25-0x3d65) +
		//AI stake=3 (consumed) + three back-to-back one-shot blits:
		//AI 1. lm 0xc18b-0xc194 POS(56,70) + BLIT buffer B = VAMP2.PIX
		//AI    (buffer B holds VAMP2: loader lm 0x304b loads it for room==200
		//AI    unconditionally; the VAMP3 load at lm 0x307b needs coffin==2,
		//AI    false at the last loader pass) - the staked flash frame.
		//AI 2. lm 0xc1b1-0xc1c0 POS(56,70) + BLIT arg 0x1852 (background
		//AI    array) = VAMP3.PIX - region A's room==200 block
		//AI    (lm 0x3882-0x38a0) loads VAMP3.PIX (desc DS:0x278c) into the
		//AI    background array on every redraw - the dead vampire.
		//AI 3. lm 0xc1c9-0xc1dc POS(88,91) + BLIT buffer A = FLUTE.PIX
		//AI    (loaded into buffer A at lm 0xc1ac, desc DS:0x36c4) - the
		//AI    flute reveal behind the dead vampire.
		//AI + deselect (COPY var0x2b5e=0 -> selectedItem, lm 0xc1df-0xc1e5;
		//AI name var NOT cleared) + "You staked him!..." (desc@DS:0x36d2) +
		//AI main-loop jump lm 0x4f05 (NO turn, NO redraw). The engine plays
		//AI the three blits as an AnimSeq over the pre-command screen; the
		//AI state-driven drawSprites overlays then repaint the same image
		//AI (verified pixel-identical composite). The flute stays visible
		//AI until taken via the coffin==2 && flute==0 overlay (the original
		//AI loses it on any full redraw - no composer block exists).
		if (Common::Rect(50, 30, 180, 150).contains(x, y) && _gs2->selectedItem == 11 &&
			_gs2->coffin == 1) {
			_gs2->coffin = 2;
			_gs2->stake = 3;
			_gs2->selectedItem = 0;
			setAnimSeq(r.anim, {
				{ "VAMP2.PIX", 56, 70, 0 },
				{ "VAMP3.PIX", 56, 70, 0 },
				{ "FLUTE.PIX", 88, 91, 0 },
			});
			r.message = "You staked him! He falls to the ground, revealing a small flute behind him.";  //AI was kOperate2Staked (DS:0x36d2)
			return true;
		}
		return false;
	}

};

//AI ----- room 201 — (unnamed) -----
//AI Description line 45 (axe fellow grabs you) printed inline with wait + sound effect - death
//AI scene.
class Room2_201 : public Room {
public:
	Room2_201() : Room(
		2, 201,
		nullptr,
		"ROM201.PIX",
		"Obviously this guy doesn't like being waken during a good nightmare. As you movequickly towards "
		"the door; he grabs you and begins to bite your neck..."
	) {}

	//AI Death room: the description dispatch block (lm 0x4d6c-0x4da4, room==201 ->
	//AI TEXT2.DAT line 45) prints the line on entry and jumps to the
	//AI death flow lm 0xda5b (END.V2 voice + death melody + play-again query).
	//AI Checked via Room::death() in LasthalfEngine::enterRoom (game-2 branch).
	bool death() override { return true; }
};

//AI ----- room 202 — (unnamed) -----
//AI Shares ROM202.PIX with room 2. No name and no description case in the original (late-game
//AI room).
class Room2_202 : public Room {
public:
	Room2_202() : Room(
		2, 202,
		nullptr,
		"ROM202.PIX",
		nullptr
	) {}

};

//AI ----- room 203 — (unnamed) -----
//AI Shares ROM203.PIX with rooms 22/25. No name and no description case in the original (late-
//AI game room).
class Room2_203 : public Room {
public:
	Room2_203() : Room(
		2, 203,
		nullptr,
		"ROM203.PIX",
		nullptr
	) {}

};

//AI One heap-allocated instance per room class, created by the engine and
//AI registered under its room ID. Mirrors buildRoomRegistry() for game 1.
template <typename T>
static Room *makeRoom2(LH2State *gs, Sound *sound) {
	Room *r = new T();
	r->setContext2(gs, sound);
	return r;
}

Common::HashMap<int, Room *> buildRoomRegistry2(LH2State *gs, Sound *sound) {
	Common::HashMap<int, Room *> m;
	m.setVal(0, makeRoom2<Room2_0>(gs, sound));
	m.setVal(1, makeRoom2<Room2_1>(gs, sound));
	m.setVal(2, makeRoom2<Room2_2>(gs, sound));
	m.setVal(3, makeRoom2<Room2_3>(gs, sound));
	m.setVal(4, makeRoom2<Room2_4>(gs, sound));
	m.setVal(5, makeRoom2<Room2_5>(gs, sound));
	m.setVal(6, makeRoom2<Room2_6>(gs, sound));
	m.setVal(7, makeRoom2<Room2_7>(gs, sound));
	m.setVal(8, makeRoom2<Room2_8>(gs, sound));
	m.setVal(9, makeRoom2<Room2_9>(gs, sound));
	m.setVal(10, makeRoom2<Room2_10>(gs, sound));
	m.setVal(11, makeRoom2<Room2_11>(gs, sound));
	m.setVal(12, makeRoom2<Room2_12>(gs, sound));
	m.setVal(13, makeRoom2<Room2_13>(gs, sound));
	m.setVal(14, makeRoom2<Room2_14>(gs, sound));
	m.setVal(15, makeRoom2<Room2_15>(gs, sound));
	m.setVal(16, makeRoom2<Room2_16>(gs, sound));
	m.setVal(17, makeRoom2<Room2_17>(gs, sound));
	m.setVal(18, makeRoom2<Room2_18>(gs, sound));
	m.setVal(19, makeRoom2<Room2_19>(gs, sound));
	m.setVal(20, makeRoom2<Room2_20>(gs, sound));
	m.setVal(21, makeRoom2<Room2_21>(gs, sound));
	m.setVal(22, makeRoom2<Room2_22>(gs, sound));
	m.setVal(23, makeRoom2<Room2_23>(gs, sound));
	m.setVal(24, makeRoom2<Room2_24>(gs, sound));
	m.setVal(25, makeRoom2<Room2_25>(gs, sound));
	m.setVal(26, makeRoom2<Room2_26>(gs, sound));
	m.setVal(27, makeRoom2<Room2_27>(gs, sound));
	m.setVal(28, makeRoom2<Room2_28>(gs, sound));
	m.setVal(29, makeRoom2<Room2_29>(gs, sound));
	m.setVal(30, makeRoom2<Room2_30>(gs, sound));
	m.setVal(31, makeRoom2<Room2_31>(gs, sound));
	m.setVal(32, makeRoom2<Room2_32>(gs, sound));
	m.setVal(33, makeRoom2<Room2_33>(gs, sound));
	m.setVal(34, makeRoom2<Room2_34>(gs, sound));
	m.setVal(35, makeRoom2<Room2_35>(gs, sound));
	m.setVal(36, makeRoom2<Room2_36>(gs, sound));
	m.setVal(37, makeRoom2<Room2_37>(gs, sound));
	m.setVal(38, makeRoom2<Room2_38>(gs, sound));
	m.setVal(39, makeRoom2<Room2_39>(gs, sound));
	m.setVal(40, makeRoom2<Room2_40>(gs, sound));
	m.setVal(41, makeRoom2<Room2_41>(gs, sound));
	m.setVal(42, makeRoom2<Room2_42>(gs, sound));
	m.setVal(43, makeRoom2<Room2_43>(gs, sound));
	m.setVal(44, makeRoom2<Room2_44>(gs, sound));
	m.setVal(45, makeRoom2<Room2_45>(gs, sound));
	m.setVal(46, makeRoom2<Room2_46>(gs, sound));
	m.setVal(47, makeRoom2<Room2_47>(gs, sound));
	m.setVal(48, makeRoom2<Room2_48>(gs, sound));
	m.setVal(49, makeRoom2<Room2_49>(gs, sound));
	m.setVal(50, makeRoom2<Room2_50>(gs, sound));
	m.setVal(51, makeRoom2<Room2_51>(gs, sound));
	m.setVal(52, makeRoom2<Room2_52>(gs, sound));
	m.setVal(53, makeRoom2<Room2_53>(gs, sound));
	m.setVal(54, makeRoom2<Room2_54>(gs, sound));
	m.setVal(56, makeRoom2<Room2_56>(gs, sound));
	m.setVal(59, makeRoom2<Room2_59>(gs, sound));
	m.setVal(60, makeRoom2<Room2_60>(gs, sound));
	m.setVal(61, makeRoom2<Room2_61>(gs, sound));
	m.setVal(62, makeRoom2<Room2_62>(gs, sound));
	m.setVal(63, makeRoom2<Room2_63>(gs, sound));
	m.setVal(64, makeRoom2<Room2_64>(gs, sound));
	m.setVal(65, makeRoom2<Room2_65>(gs, sound));
	m.setVal(66, makeRoom2<Room2_66>(gs, sound));
	m.setVal(67, makeRoom2<Room2_67>(gs, sound));
	m.setVal(68, makeRoom2<Room2_68>(gs, sound));
	m.setVal(69, makeRoom2<Room2_69>(gs, sound));
	m.setVal(70, makeRoom2<Room2_70>(gs, sound));
	m.setVal(71, makeRoom2<Room2_71>(gs, sound));
	m.setVal(72, makeRoom2<Room2_72>(gs, sound));
	m.setVal(73, makeRoom2<Room2_73>(gs, sound));
	m.setVal(74, makeRoom2<Room2_74>(gs, sound));
	m.setVal(75, makeRoom2<Room2_75>(gs, sound));
	m.setVal(76, makeRoom2<Room2_76>(gs, sound));
	m.setVal(79, makeRoom2<Room2_79>(gs, sound));
	m.setVal(90, makeRoom2<Room2_90>(gs, sound));
	m.setVal(91, makeRoom2<Room2_91>(gs, sound));
	m.setVal(92, makeRoom2<Room2_92>(gs, sound));
	m.setVal(94, makeRoom2<Room2_94>(gs, sound));
	m.setVal(95, makeRoom2<Room2_95>(gs, sound));
	m.setVal(100, makeRoom2<Room2_100>(gs, sound));
	m.setVal(101, makeRoom2<Room2_101>(gs, sound));
	m.setVal(102, makeRoom2<Room2_102>(gs, sound));
	m.setVal(103, makeRoom2<Room2_103>(gs, sound));
	m.setVal(104, makeRoom2<Room2_104>(gs, sound));
	m.setVal(105, makeRoom2<Room2_105>(gs, sound));
	m.setVal(200, makeRoom2<Room2_200>(gs, sound));
	m.setVal(201, makeRoom2<Room2_201>(gs, sound));
	m.setVal(202, makeRoom2<Room2_202>(gs, sound));
	m.setVal(203, makeRoom2<Room2_203>(gs, sound));
	return m;
}


} // End of namespace Lasthalf

