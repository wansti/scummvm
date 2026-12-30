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

#include "lasthalf/lh2logic.h"

#include "common/rect.h"

#include "lasthalf/room.h"

namespace Lasthalf {

//AI ----- game-2 string constants (moved from command.cpp) -----
//AI Byte-exact from the original DS images; descriptor addresses in the
//AI trailing comments. Verbatim including the original spacing.

//AI Game-2 no-match examine default, extracted from EXAM2.EXE (string
//AI descriptor @DS:0x3154, printed when the entry chain finds no match).
const char LH2Logic::kExamineFallback2[] =
	"Try repositioning the arrow on an 'Interesting Object!'";

//AI Game-2 go fallback texts (LASTHALF.EXE lm 0xabf8/0xac30/0xac44). The
//AI exit-map text differs from game 1's kGoMsgExitMap only in punctuation.
const char LH2Logic::kGoMsgBounds2[] = "You cannot use the GO command outside of the view screen or exit box!";
const char LH2Logic::kGoMsgFeelExits2[] = "You must feel around for the exits in the EXIT BOX!";
const char LH2Logic::kGoMsgExitMap2[] = "Refer to the exit map for all possible exits!";

//AI Game-2 take messages (LASTHALF.EXE take chain lm 0x7379 and tail lm 0x7ecf).
const char LH2Logic::kTakeMsgAlreadyHave2[] = "If it's in your inventory, you already have it!";
const char LH2Logic::kTakeMsgBounds2[] = "You can't use the TAKE command outside of the view screen!";

//AI Game-2 open-command texts (open handler chain lm 0xac50-0xb494;
//AI descriptors @DS:0x3150/0x31bc/0x31fc/0x3184/0x3238/0x32d2/0x3306/
//AI 0x3310). The no-match fallback "You can't open that!" (desc@DS:0x3348)
//AI is identical to game 1 and stays an inline literal in runOpen.
const char LH2Logic::kOpen2DoorLocked[] = "The door is locked!";	//AI DS:0x3150/0x3168 (two copies)
const char LH2Logic::kOpen2Snooping[] = "It's not polite to go snooping around someone elses things!";	//AI DS:0x31bc
const char LH2Logic::kOpen2BookPromptOpen[] = "To which page would you like to open the book? (1-500): ";	//AI DS:0x31fc
const char LH2Logic::kOpen2BookPromptTurn[] = "To which page would you like turn to? (1-500): ";	//AI DS:0x3184
const char LH2Logic::kOpen2BookDollar[] = "There is a dollar on this page and a riddle which reads: This page once found   should long be forgotten, when opened again the dollar is rotten.";	//AI DS:0x3238
const char LH2Logic::kOpen2BookPageOne[] = "The words FRANK'S BOOK are written on page one.";	//AI DS:0x32d2
const char LH2Logic::kOpen2BookPagePrefix[] = "Page ";	//AI DS:0x3306
const char LH2Logic::kOpen2BookPageSuffix[] = " of this book contains scribbles unfamiliar to you.";	//AI DS:0x3310
const char LH2Logic::kClose2LidWontFit[] = "The lid won't fit back on!";	//AI DS:0x3368
const char LH2Logic::kClose2Fallback[] = "You can't close that!";	//AI DS:0x3386

//AI Game-2 map print (LASTHALF.EXE lm 0xeef8-0xf10b): the printer
//AI dialog and the ASCII-art map printout, machine-extracted from
//AI descs@DS:0x460e/0x464a/0x4678-0x4a00. ScummVM has no LPT1, so
//AI the printout is shown as a full-screen view (lasthalf.cpp
//AI renderMapPrintout).
const char LH2Logic::kMapPrintQuery[] = "The map requires a printer! Is your printer ready? [Y/N]";	//AI DS:0x460e
const char LH2Logic::kMapPrintPrinting[] = "Printing...";	//AI DS:0x464a

//AI Map printout lines, machine-extracted verbatim from LASTHALF.EXE
//AI descs@DS:0x4678-0x49ea (printed at lm 0xef9b-0xf0f1). Leading spaces
//AI are significant (ASCII-art floor plan).
const char *const LH2Logic::kMapPrintLines[29] = {
	"       XXXXX",
	"       X   X",
	"XXXXXXXX   X",
	"X          X",
	"XXXXXX  XXXX       XXXXX",
	"X       X          X   X",
	"X   XXXXX          X   X",
	"X       X          X   X   XXXXX",
	"X   XX  XXXXXXXXXXXX   X   X   X",
	"X   X          X       X   X   X",
	"XXXXXXXXXX  X  X  XXXXXXXXXX   X",
	"X ROOM      X  X  X    X       X",
	"XXXXXXXXXXXXX  X  X    X   X   X",
	"            X     X    X   X   X",
	"            XXXX  X    X   X   X",
	"               X  XXXXXX   X   X",
	"               X           X   X",
	"               XXXXXXXXX   XXXXX",
	"                       X   X",
	"                       X   X",
	"                   XXXXX   X",
	"                   X       X",
	"      XXXXXXXXXXXXXX   XXXXXXX",
	"      X         X            X",
	"      XXXXXXX   X   XXXXXX   XXXXXX",
	"            X       X    X        X",
	"      XXXXXXX   XXXXX    XXXXXXXXXX",
	"      X         X",
	"      XXXXXXXXXXX",
};

//AI desc@DS:0x4a00 (printed at lm 0xf0fc), the printout trailer.
const char LH2Logic::kMapPrintTrailer[] = "You may resume playing...";

//AI ----- game-2 speak handler texts (moved from command.cpp) -----
//AI Byte-exact from the LASTHALF.EXE DS image (string descriptor addresses
//AI in the trailing comments). Verbatim including the original double
//AI spaces.
static const char kSpeak2Prophecy1[] = "'I see an island...Yes, a place called Ghost Island... You must go there...";	//AI DS:0x3aa6
static const char kSpeak2Prophecy2[] = "A boat will take you, money he asks, but give him none, tell him Timaz...";	//AI DS:0x3af6
static const char kSpeak2Prophecy3[] = "He will run...";	//AI DS:0x3b44
static const char kSpeak2Prophecy4[] = "But first you must present the ring to the Wall of Heads.'";	//AI DS:0x3b56
static const char kSpeak2ProphecyAgain[] = "'I can see no more...'";	//AI DS:0x3b94
static const char kSpeak2Creature[] = "The creature speaks as he points to a doorway, 'A game of 21 is played in that  room, bring back the RING!'";	//AI DS:0x3bae
static const char kSpeak2BeggarFool[] = "'Fool! Go away!' Mutters the old man. 'I talk to only those who know my name!'";	//AI DS:0x3d02
static const char kSpeak2PageHint[] = "Hello my friend! Open my book to page ";	//AI DS:0x3e06
static const char kSpeak2Pirate[] = "Ahoy Mate! Where's me Bottle of Rum?";	//AI DS:0x3cda
static const char kSpeak2Room74[] = "'Go away! I have no time to kill you now. We ship off soon!' Cries the ghost    pirate.";	//AI DS:0x3ef4
static const char kSpeak2Fallback[] = "Your words go on un-noticed.";	//AI DS:0x3f50, same text as game 1's fallback

//AI QB LEFT$(s,n) / RIGHT$(s,n) word matches (RT3D_11/RT3D_12 feeding the
//AI length-exact string compare RT3F_98): a sentence shorter than n never
//AI matches, and the compare is case-sensitive. (Moved from command.cpp.)
static bool speak2StartsWith(const Common::String &s, const char *word) {
	return s.hasPrefix(word);
}

static bool speak2EndsWith(const Common::String &s, const char *word) {
	return s.hasSuffix(word);
}

//AI ----- command handlers -----

void LH2Logic::runGo(Room *room, int x, int y, CommandResult &r) {
	//AI Room-specific exits first (shared position in the original
	//AI dispatcher, lm 0x6d25: room rules run before the handler fallbacks).
	if (room && room->go(x, y, r))
		return;

	//AI Game-2 fallback, moved from Command::runGo (LASTHALF.EXE go handler
	//AI tail lm 0xab6f-0xac4d): a click outside both the view screen
	//AI (x 10-290, y 20-180) and the exit box (x 300-440, y 120-220) gets
	//AI the boundary message; inside, the reply depends on the torch state -
	//AI an unlit torch (1=pending draw, 2=shown) means darkness, so the
	//AI player must feel around in the exit box; otherwise the exit-map hint.
	//AI Strict bounds as in the original.
	bool inView = x > 10 && x < 290 && y > 20 && y < 180;
	bool inExitBox = x > 300 && x < 440 && y > 120 && y < 220;
	if (!inView && !inExitBox) {
		r.message = kGoMsgBounds2;
		return;
	}
	r.message = (_gs.torch == 1 || _gs.torch == 2) ? kGoMsgFeelExits2 : kGoMsgExitMap2;
}

void LH2Logic::runTake(Room *room, int x, int y, CommandResult &r) {
	//AI Game-2 global inventory-strip rule (take chain lm 0x7379), moved
	//AI from Command::runTake: clicking the inventory box with TAKE.
	//AI Evaluated before the room rules; inventory (x > 300) and room
	//AI hotspots (x < 300) never overlap, so the original's mid-chain
	//AI position is irrelevant. Strict bounds as in the original.
	if (x > 300 && x < 440 && y > 20 && y < 140) {
		r.message = kTakeMsgAlreadyHave2;
		return;
	}

	if (room && room->take(x, y, r))
		return;

	//AI Game-2 boundary (take chain tail lm 0x7eca-0x7ee0), moved from
	//AI Command::runTake: clicks outside the view screen (x 20-290,
	//AI y 20-180; strict bounds as in the original) get a dedicated message
	//AI before the shared fallback.
	if (!(x > 20 && x < 290 && y > 20 && y < 180)) {
		r.message = kTakeMsgBounds2;
		return;
	}

	//AI No rule matched: original fallback (lm 0x7f61), back to the main
	//AI loop (no turn increment). Same text in both games (game 2:
	//AI desc@DS:0x2f16), so it stays an inline literal here and in
	//AI Command::runTake's shared path.
	r.message = "You can't take that!";
}

//AI Game-2 open handler chain (LASTHALF.EXE lm 0xac50-0xb494), moved from
//AI command.cpp's runOpen2, mirrored in the EXACT original order: book==2
//AI page prompt (lm 0xae72) -> room rules of rooms 49/92/90/94 (lm
//AI 0xac50-0xb07e, in their class open() overrides) -> coconut (lm 0xb0a4)
//AI -> book==4/6 page prompt (lm 0xb0bd) -> room-200 coffin (lm 0xb139) ->
//AI rum (lm 0xb1c4) -> room-100 snooping (lm 0xb225) -> room-67 chest (lm
//AI 0xb350) -> fallback (lm 0xb3a4). The room-200/100/67 rules live HERE
//AI (not in their room classes) because their original chain position is
//AI AFTER the coconut rule (lm 0xb0a4), which has NO room/rect guard at all
//AI in the original (direct je/jmp, verified; user-confirmed): any OPEN
//AI click anywhere opens a whole coconut, preempting the rules below it. A
//AI single room->open() call cannot sit at two chain positions, so the
//AI rules after the coconut are emitted here with explicit room compares
//AI (same pattern as runSpeak). The rules before the coconut never overlap
//AI the global rules' inventory-slot rects, so their class-override
//AI evaluation at this position is behavior-identical to the original.
void LH2Logic::runOpen(Room *room, int x, int y, CommandResult &r) {
	//AI lm 0xae72: closed book (book==2) + book inventory slot rect
	//AI x(330,380) y(30,60) strict -> page prompt, "open the book" text
	//AI (desc@DS:0x31fc, out-of-line block lm 0xb290). Original chain
	//AI position 5, before the room-92/90/94 door rules; the book slot rect
	//AI (x>330) overlaps no room-rule rect, so evaluating it first here is
	//AI behavior-identical.
	if (_gs.book == 2 && x > 330 && x < 380 && y > 30 && y < 60) {
		r.bookPagePrompt = 1;
		return;
	}

	//AI Room rules preceding the coconut in the original chain (rooms
	//AI 49/92/90/94, lm 0xac50-0xb07e) - evaluated via the room classes.
	if (room && room->open(x, y, r))
		return;

	//AI lm 0xb0a4: coconut==2 (whole, in inventory) -> coconut=3 (pending
	//AI draw; the inventory slot promotion settles it to 4 = broken in half)
	//AI + loader jump lm 0x2aa7. QUIRK (user-confirmed): the original rule
	//AI has NO room or cursor-rect guard - any OPEN click anywhere opens
	//AI the coconut, preempting every rule below it in the chain.
	if (_gs.coconut == 2) {
		_gs.coconut = 3;
		r.graphicsReload = true;
		return;
	}

	//AI lm 0xb0bd: open book (book==4 or 6) + same book slot rect -> page
	//AI prompt, "turn to" text (desc@DS:0x3184, action lm 0xb11f).
	if ((_gs.book == 4 || _gs.book == 6) && x > 330 && x < 380 && y > 30 && y < 60) {
		r.bookPagePrompt = 2;
		return;
	}

	//AI lm 0xb139 (rule R12, action lm 0xb19d): room-200 coffin rect
	//AI x(50,180) y(30,150) strict, coffin==0 -> coffin=1 + one-shot PUT of
	//AI buffer-A VAMP1.PIX @(56,70) (lm 0xb19d-0xb1b0) + delay + main-loop
	//AI jump lm 0x4f05 (no redraw, no turn increment). Emitted here because
	//AI the original chain position is after the coconut rule; the engine's
	//AI unconditional post-command redraw covers the PUT via Room2_200's
	//AI coffin==1 drawSprites overlay.
	if (_gs.currentRoom == 200 && _gs.coffin == 0 &&
		Common::Rect(50, 30, 180, 150).contains(x, y)) {
		_gs.coffin = 1;
		r.graphicsReload = true;
		return;
	}

	//AI lm 0xb1c4: closed rum bottle (rum==2) + rum slot rect x(330,350)
	//AI y(60,80) strict -> rum=3 (pending; settles to 4 = open) + loader
	//AI jump lm 0x2aa7.
	if (_gs.rum == 2 && x > 330 && x < 350 && y > 60 && y < 80) {
		_gs.rum = 3;
		r.graphicsReload = true;
		return;
	}

	//AI lm 0xb225 (rule R14, action lm 0xb279): room-100 dresser rect
	//AI x(180,290) y(50,150) strict, NO state guard -> snooping message
	//AI (desc@DS:0x31bc) + print-setup CALLSUB lm 0xdd44 + wait + main-loop
	//AI jump lm 0x4f05 (no turn increment, no reload). Emitted here (chain
	//AI position after the coconut rule).
	if (_gs.currentRoom == 100 && Common::Rect(180, 50, 290, 150).contains(x, y)) {
		r.message = kOpen2Snooping;
		return;
	}

	//AI lm 0xb350 (rule R16, action lm 0xb3b8): room-67 chest rect
	//AI x(10,200) y(50,150) strict, NO state guard -> 3-frame CHEST1/2/3.PIX
	//AI animation @(44,92), each frame followed by a 2000-iteration
	//AI busy-wait (counter DS:0x2b8e vs limit DS:0x2b92), the whole 3-frame
	//AI sequence repeated 3x (outer counter DS:0x2f4a vs 3.0, lm
	//AI 0xb472-0xb482), then room=66 (death scene, lm 0xb485-0xb48b) +
	//AI post-command hub jump lm 0xafc (turn increment). The frames come
	//AI from the loader buffers: A = CHEST1.PIX (room==67 load lm 0x2c6b,
	//AI desc@DS:0x2486), B = CHEST2.PIX (lm 0x2f0b, desc@DS:0x25e2), 0x19be
	//AI area = CHEST3.PIX (region A lm 0x3775-0x3799, desc@DS:0x272c, loaded
	//AI but not drawn by the composer). Opening the chest is death; the
	//AI game-2 death query itself is a pre-existing engine gap
	//AI (applyPostAction's death check is game-1 only). Emitted here (chain
	//AI position after the coconut rule).
	if (_gs.currentRoom == 67 && Common::Rect(10, 50, 200, 150).contains(x, y)) {
		setAnimSeq(r.anim, {
			{ "CHEST1.PIX", 44, 92, 2000 },
			{ "CHEST2.PIX", 44, 92, 2000 },
			{ "CHEST3.PIX", 44, 92, 2000 },
		}, 3);
		r.targetRoom = 66;
		r.incrementTurn = true;
		return;
	}

	//AI lm 0xb3a4 fallback: desc@DS:0x3348, printed with wait + main-loop
	//AI jump lm 0x4f05 (no turn increment). Same text as game 1's fallback,
	//AI so it stays an inline literal here and in LH1Logic::runOpen.
	r.message = "You can't open that!";
}

void LH2Logic::runClose(Room *room, int x, int y, CommandResult &r) {
	//AI Game-2 close handler chain (LASTHALF.EXE lm 0xb494-0xb849, command
	//AI var DS:0x1906 == 4.0, dispatcher lm 0x6ddb). Chain order = address
	//AI order, first match wins. Two rules in the chain are DEAD in the
	//AI original and are not emitted:
	//AI - R1 (lm 0xb494): room==46 && x(1,50) y(80,180) && DS:0x3360==1.0
	//AI   -> clear + jump into the maze table (lm 0x17a9). DS:0x3360 is an
	//AI   8-byte zero gap between string descriptors that no loader record
	//AI   and no code in any game binary ever writes (raw byte search across
	//AI   LASTHALF/EXAM2/SAY/BJ/SHOWFILE/ENDP2/USERLIB/BRUN20), so the guard
	//AI   is never true. Same dead-guard pattern as the composer fridge
	//AI   block's DS:0x26de (see Room2_94::drawSprites).
	//AI - R6 (lm 0xb66d): room==90 && x(50,200) y(20,151) && DS:0x3364==1.0
	//AI   -> clear + post-command hub. Same never-written var (second half
	//AI   of the same gap). Presumably meant to close the beach-house door
	//AI   (mirror of open rule R8) but guards on the wrong var, so in the
	//AI   original that door opens but never closes; a CLOSE click there
	//AI   falls through to the fallback message.

	//AI R2 (cond lm 0xb505, action lm 0xb513): open rum bottle (rum==4) ->
	//AI rum=1 (odd PENDING state; the inventory slot promotion settles it
	//AI to 2 = closed, same idiom as game 1's closeGlobal1) + loader jump
	//AI lm 0x2aa7. QUIRK: direct je with NO room or cursor-rect guard -
	//AI any CLOSE click anywhere closes an open rum, preempting every rule
	//AI below it in the chain (like the coconut open rule).
	if (_gs.rum == 4) {
		_gs.rum = 1;
		r.graphicsReload = true;
		return;
	}

	//AI R3 (cond lm 0xb51e, action lm 0xb582): open book (book==4 or 6) +
	//AI book inventory slot rect x(330,380) y(30,60) strict -> book=1
	//AI (pending; settles to 2 = closed, BOOK.PIX) + loader jump lm 0x2aa7.
	if ((_gs.book == 4 || _gs.book == 6) && x > 330 && x < 380 && y > 30 && y < 60) {
		_gs.book = 1;
		r.graphicsReload = true;
		return;
	}

	//AI Room rules R4-R9 (lm 0xb58d-0xb835) - contiguous in the original
	//AI chain after the two global rules above, so a single room-class call
	//AI here preserves the exact evaluation order: R4/R5 room-92 doors,
	//AI R7/R8 room-200 coffin, R9 room-94 fridge (room class close()
	//AI overrides in lh2rooms.cpp).
	if (room && room->close(x, y, r))
		return;

	//AI Fallback (lm 0xb838): desc@DS:0x3386 printed with print-setup
	//AI CALLSUB lm 0xdd44 + main-loop jump lm 0x4f05 (no turn increment,
	//AI no reload).
	r.message = kClose2Fallback;
}

//AI Game-2 speak rule chain (LASTHALF.EXE lm 0xcf81-0xd641), moved from
//AI command.cpp's runSpeak2, mirrored in the original order: timaz ->
//AI room 65 -> room 52 -> FRANK -> FRANK? -> room 102 -> room 5 fool ->
//AI fallbacks. Every rule returns to the main loop (lm 0x4f05, NO turn
//AI increment) EXCEPT the timaz teleport, which jumps to the post-command
//AI tail (lm 0xafc = turn increment).
//AI The chain is global in the original: the room gates AND only into the
//AI FIRST word variant of the timaz/FRANK blocks (QB precedence quirk -
//AI the gate result sits in cx, which the compare RT3F_98 preserves, so
//AI variants 2-8 are ORed unconditionally and fire in ANY room; verified
//AI at byte level). Room-class speak() overrides therefore cannot
//AI replicate the behavior, so the whole chain lives here.
void LH2Logic::runSpeak(const Common::String &sentence, CommandResult &r) {
	//AI lm 0xd022-0xd11d: "timaz" teleport to room 75 (Ghost Island).
	//AI Variant 1 (LEFT5=="TIMAZ") is gated on room==71; variants 2-8 are
	//AI not (quirk above). Mixed case is not accepted. Only a sentence
	//AI STARTING with uppercase TIMAZ and ending with something else is
	//AI actually room-gated - every other natural form has an ungated
	//AI matching variant.
	if ((_gs.currentRoom == 71 && speak2StartsWith(sentence, "TIMAZ"))
		|| speak2StartsWith(sentence, "timaz")
		|| speak2EndsWith(sentence, "timaz")
		|| speak2EndsWith(sentence, "TIMAZ")
		|| speak2EndsWith(sentence, "timaz.")
		|| speak2EndsWith(sentence, "TIMAZ.")
		|| speak2EndsWith(sentence, "timaz!")
		|| speak2EndsWith(sentence, "TIMAZ!")) {
		//AI lm 0xd115-0xd11d: room = 75.0, then jmp 0xafc (turn++).
		r.targetRoom = 75;
		r.incrementTurn = true;
		return;
	}

	//AI lm 0xd120-0xd1f4: room-65 fortune teller. First visit (flag==0):
	//AI the 4 prophecy lines with a sparkle animation before each line and
	//AI flag=1. Second visit (flag==1): one sparkle + the short reply. Other
	//AI flag values fall through to the later rules. The original also
	//AI ANDs sentence!="" into both rules - redundant here because
	//AI speakGlobal already returned for ""/" ".
	//AI Sparkle subroutine (lm 0xd436-0xd4ce): BALL1.PIX @(146,107) via
	//AI buffer A + BALL2.PIX @(148,111) via buffer B, busy-wait of 2000
	//AI iterations (counter DS:0x2b8e vs limit DS:0x2b92) after each frame,
	//AI the 2-frame pair repeated 5x (outer counter DS:0x2f4a vs
	//AI DS:0x1ed0=5.0). DEVIATION (first visit): the original interleaves
	//AI one sparkle before EACH of the 4 lines (calls at lm 0xd155/0xd166/
	//AI 0xd177/0xd18e); the engine plays one sparkle before the joined
	//AI message. The second visit matches the original exactly.
	if (_gs.currentRoom == 65) {
		if (_gs.madamTimazSpoken == 0) {
			setAnimSeq(r.anim, {
				{ "BALL1.PIX", 146, 107, 2000 },
				{ "BALL2.PIX", 148, 111, 2000 },
			}, 5);
			r.messageStr = Common::String(kSpeak2Prophecy1) + "\n" + kSpeak2Prophecy2 + "\n" + kSpeak2Prophecy3 + "\n" + kSpeak2Prophecy4;
			_gs.madamTimazSpoken = 1;
			return;
		}
		if (_gs.madamTimazSpoken == 1) {
			setAnimSeq(r.anim, {
				{ "BALL1.PIX", 146, 107, 2000 },
				{ "BALL2.PIX", 148, 111, 2000 },
			}, 5);
			r.message = kSpeak2ProphecyAgain;
			return;
		}
	}

	//AI lm 0xd1f7-0xd26a: room-52 creature (requires room52RingEvent==0;
	//AI its main-loop writer lm 0x5930 for room==52 AND ring!=0 is not
	//AI yet wired). Prints the hint and BLOADs CREAT2.PIX as a one-shot
	//AI PUT at (52,116); the engine sets the overlay flag read by
	//AI Room2_52::drawSprites instead (cleared on room change - the
	//AI original overlay vanishes on the next full redraw). The original
	//AI handler sets NO flag.
	if (_gs.currentRoom == 52 && _gs.room52RingEvent == 0) {
		r.message = kSpeak2Creature;
		_gs.creaturePointing = 1;
		r.graphicsReload = true;
		return;
	}

	//AI lm 0xd26d-0xd35b: room-5 beggar name block, same quirk as timaz:
	//AI the room==5 gate ANDs only into variant 1 (LEFT5=="FRANK").
	bool frank = (_gs.currentRoom == 5 && speak2StartsWith(sentence, "FRANK"))
		|| speak2StartsWith(sentence, "frank")
		|| speak2EndsWith(sentence, "FRANK")
		|| speak2EndsWith(sentence, "frank")
		|| speak2EndsWith(sentence, "FRANK.")
		|| speak2EndsWith(sentence, "frank.")
		|| speak2EndsWith(sentence, "FRANK!")
		|| speak2EndsWith(sentence, "frank!");
	//AI lm 0xd360-0xd3ab: "FRANK?" block. Variant 1 (RIGHT6=="FRANK?")
	//AI is room==5-gated; variant 2 (RIGHT5 vs the 6-character "frank?")
	//AI is DEAD CODE in the original (RT3F_98 is length-exact, 5 != 6) -
	//AI omitted here.
	bool frankQuery = _gs.currentRoom == 5 && speak2EndsWith(sentence, "FRANK?");
	if (frank || frankQuery) {
		//AI lm 0xd537-0xd5ab: the page hint prints only when book!=6 AND
		//AI page!=501; the voice plays regardless of the hint. QB number
		//AI format (RT3F_107): leading space for non-negative values plus
		//AI a trailing space, hence the double space after "page".
		if (_gs.book != 6 && _gs.bookPageNumber != 501)
			r.messageStr = Common::String(kSpeak2PageHint) + Common::String::format(" %d ", _gs.bookPageNumber);
		//AI SAY BEGGER2.V2 by sound device (lm 0xd56f-0xd5a8): devices
		//AI 2/3/4 select the hardware routing variant of the SAME file;
		//AI any other value plays nothing.
		if (_gs.soundDevice >= 2 && _gs.soundDevice <= 4)
			r.voiceFile = "BEGGER2.V2";
		return;
	}

	//AI lm 0xd3ae-0xd407: room-102 pirate (a real branch, no quirk; no
	//AI sentence condition). SAY PIRATE.V2 by device, then the message.
	if (_gs.currentRoom == 102) {
		if (_gs.soundDevice >= 2 && _gs.soundDevice <= 4)
			r.voiceFile = "PIRATE.V2";
		r.message = kSpeak2Pirate;
		return;
	}

	//AI lm 0xd40a-0xd519: room-5 fool (reached when room!=102 and no
	//AI FRANK variant matched): any sentence gets the rebuff plus
	//AI SAY BEGGER.V2 by device.
	if (_gs.currentRoom == 5) {
		r.message = kSpeak2BeggarFool;
		if (_gs.soundDevice >= 2 && _gs.soundDevice <= 4)
			r.voiceFile = "BEGGER.V2";
		return;
	}

	//AI lm 0xd615-0xd641: fallbacks - room 74 ghost pirate, else the
	//AI generic text (identical to game 1's fallback).
	if (_gs.currentRoom == 74)
		r.message = kSpeak2Room74;
	else
		r.message = kSpeak2Fallback;
}

void LH2Logic::runOperate(Room *room, int x, int y, CommandResult &r) {
	//AI Game 2's operate handler chain (lm 0xb84c+) is not yet extracted;
	//AI currently only the room rules run - matching the previous
	//AI Command::runOperate game-2 behavior. The chain needs the game-2
	//AI selectedItem var (DS:0x26ac) mapped in LH2State first.
	if (room && room->operate(x, y, r))
		return;
}

//AI Book page prompt submit (open chain out-of-line block lm
//AI 0xb290-0xb34d), moved from Command::runOpenBookPage. Validates the
//AI entered page (1-500, lm 0xb2a7; invalid re-prompts via lm 0xb290 with
//AI the "open the book" text - original quirk: the re-prompt text differs
//AI from the "turn to" entry text), then compares against the magic page
//AI number (lm 0xb2c8): hit -> dollar+riddle print (desc@DS:0x3238),
//AI book=5 (pending, settles to 6 = dollar revealed), bookPageNumber=501
//AI sentinel (lm 0xb2e7-0xb2f6); page 1 -> FRANK'S BOOK print
//AI (desc@DS:0x32d2), book=3 (pending, settles to 4); any other page ->
//AI "Page <n> of this book contains scribbles..." (desc@DS:0x3306/0x3310,
//AI QB number format " %d "), book=3. All paths jump to the loader
//AI (lm 0x2aa7). Sets r.bookPagePrompt=1 when the page is invalid (the
//AI engine re-prompts; value 1 = the kind-1 re-prompt text, matching the
//AI original quirk). The gameID guard of the old Command wrapper is gone:
//AI callers (Command dispatchers, the engine modal) guarantee game 2.
void LH2Logic::runOpenBookPage(int page, CommandResult &r) {
	r.message = nullptr;
	r.voiceFile = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;
	r.bookPagePrompt = 0;

	if (page < 1 || page > 500) {
		r.bookPagePrompt = 1;
		return;
	}

	if (page == _gs.bookPageNumber) {
		r.message = kOpen2BookDollar;
		_gs.book = 5;
		_gs.bookPageNumber = 501;
	} else if (page == 1) {
		r.message = kOpen2BookPageOne;
		_gs.book = 3;
	} else {
		//AI QB number format (cf. the speak page hint): leading space for
		//AI non-negative values plus a trailing space.
		r.messageStr = Common::String(kOpen2BookPagePrefix) + Common::String::format(" %d ", page) + kOpen2BookPageSuffix;
		_gs.book = 3;
	}
	r.graphicsReload = true;
}

bool LH2Logic::examineSpecial(int x, int y, ExamineResult &r) {
	//AI Game-2 map print (LASTHALF.EXE button-1 chain lm 0x710a-0x715b ->
	//AI lm 0xeef8), moved from Command::runExamine: with the map in
	//AI inventory and shown (map==2), clicking the map sprite rect
	//AI x(300,330) y(50,60) strict opens the printer dialog instead of
	//AI chaining to EXAM2.EXE.
	if (_gs.map == 2 && x > 300 && x < 330 && y > 50 && y < 60) {
		r.special = kExSpecialMapPrint;
		return true;
	}
	return false;
}

//AI ----- engine helpers -----

const char *LH2Logic::enterRoom(int roomId) {
	//AI All game-2 room-entry state logic, moved from
	//AI LasthalfEngine::enterRoom (lasthalf.cpp). Returns the voice file
	//AI to play or nullptr; the engine does the sound playback (sound
	//AI access stays in the engine per the purity rule).

	//AI Game-2 room-91 entry (original room-entry code lm 0x37ec-0x37fa):
	//AI the ghost position vars are reset to (100,100) on every entry.
	if (roomId == 91) {
		_gs.ghostX = 100;
		_gs.ghostY = 100;
	}

	//AI Game-2 room-entry variant rolls: the original main loop re-rolls
	//AI INT(RND(1)*20)+1 into DS:0x2b7e (room 62, lm 0x56a8-0x56c4) resp.
	//AI DS:0x2b7a (room 72, lm 0x55b8-0x55dc) on every pass while in the
	//AI room (a per-frame flicker); the engine rolls once per room entry
	//AI instead - stable approximation, flicker deferred as animation quirk.
	if (roomId == 62 || roomId == 72) {
		if (roomId == 62)
			_gs.roll62 = _gs.drawRoll(20);
		else
			_gs.roll72 = _gs.drawRoll(20);
	}

	//AI Game-2 room-52 CREAT2.PIX speak overlay (engine-side flag, see
	//AI lh2state.h): cleared when leaving room 52. Deviation from the
	//AI original, whose one-shot PUT disappears on the next full redraw.
	if (roomId != 52)
		_gs.creaturePointing = 0;

	//AI Game-2 command-handler animation end-state overlays (engine-side
	//AI flags, see lh2state.h): the original's one-shot draws persist on
	//AI screen until the next full redraw (room change); the engine redraw
	//AI model needs state flags read by the rooms' drawSprites, cleared
	//AI when leaving the room.
	if (roomId != 3)
		_gs.hole3Visible = 0;
	if (roomId != 22 && roomId != 25)
		_gs.zombieVisible = 0;
	if (roomId != 62)
		_gs.woman1Visible = 0;

	//AI Game-2 room-49 open-handler door erase (engine-side flag, see
	//AI lh2state.h): cleared when leaving room 49 - on re-entry the
	//AI original's composer redraws DOORCLSD.PIX unconditionally (guard is
	//AI room==49 only, lm 0x368b), so the closed door reappears while
	//AI beggarDoor==2 (original quirk, replicated).
	if (roomId != 49)
		_gs.beggarDoorErased = 0;

	//AI Game-2 room-entry mechanics for the room-3 wall (original
	//AI room-entry function lm 0x0d6b-0x0d96 + description dispatch lm
	//AI 0x46e1-0x47a5): on any room change, a broken wall whose girl was
	//AI NOT taken yet (room3Wall==1 && girlState==0) un-breaks
	//AI (room3Wall=0) - you must grab the girl before leaving. Entering
	//AI room 3 with the wall intact plays the GIRL.V2 voice (SAY by
	//AI soundDevice 2/3/4, descs@DS:0x2a64/0x2a76/0x2a8e); the original's
	//AI keypress wait after the inline line-5 print (CALLSUB lm 0x726) is
	//AI not replicated. The voice file is returned for the engine to play.
	const char *voice = nullptr;
	if (_gs.room3Wall == 1 && _gs.girlState == 0)
		_gs.room3Wall = 0;
	if (roomId == 3 && _gs.room3Wall == 0 &&
	    _gs.soundDevice >= 2 && _gs.soundDevice <= 4)
		voice = "GIRL.V2";
	return voice;
}

void LH2Logic::newGame() {
	//AI Game-2 new-game init, moved from LasthalfEngine::startNewGame.
	//AI Pending-lit torch: the original sets the torch var (DS:0x197c) to
	//AI 3.0 during the title sequence (lm 0x0846), so the first panel draw
	//AI shows TORCHLIT.PIX and promotes the var to 4 via the slot quirk.
	_gs.torch = 3;
	//AI Magic book page draw. Original new-game init (lm 0x09c8-0x09e4, run
	//AI after the title keypress and again on every death restart):
	//AI INT(RND(1) * 500) + 1 with RND = the BASCOM 5.60 runtime's 24-bit
	//AI LCG (see LH2State::drawBookPage). Fresh program runs always yield
	//AI 237 (user-verified; the seed is frozen at a fixed value while the
	//AI title waits for a keypress). Within one run the original RE-SEEDS
	//AI the generator during gameplay (RND with a negative argument =
	//AI RANDOMIZE; call site lm 0x8288 passes a variable argument), so
	//AI restart pages vary (observed 22/179/35/218) and are not
	//AI deterministically replicable - the engine advances the plain LCG
	//AI once per new game instead. rndSeed deliberately persists across
	//AI reset() calls like the original's runtime seed persists across
	//AI death restarts.
	_gs.bookPageNumber = _gs.drawBookPage();
}

void LH2Logic::postAction(const CommandResult &r) {
	//AI Game-2 post-command tail, moved from
	//AI LasthalfEngine::applyPostAction's game-2 branch: the original's
	//AI common post-command tail (lm 0x0afc) increments the turn counters
	//AI (DS:0x18fa at lm 0x0aff, DS:0x1950 at lm 0x0b0d) for every
	//AI successful command. The rest of the tail (status line refresh,
	//AI loader dispatch, timed events) is pending. The command-handler
	//AI animation playback (playAnim) stays in the engine (graphics
	//AI access) and runs before this call, like the original's
	//AI draw-then-act handler order.
	if (r.incrementTurn) {
		_gs.turnCounter += 1;
		_gs.turnCounter2 += 1;
	}
}

void LH2Logic::submitBookPage(const Common::String &code, CommandResult &r) {
	//AI Book page prompt submit, moved from LasthalfEngine::
	//AI submitBookPage: digit parsing (manual - Common::String has no
	//AI toInt) plus the page logic. The engine keeps the modal state
	//AI management and message display; invalid pages signal via
	//AI r.bookPagePrompt (the original loops at lm 0xb290 with
	//AI desc@DS:0x31fc regardless of the entry prompt - quirk).
	int page = 0;
	for (uint i = 0; i < code.size(); i++)
		page = page * 10 + (code[i] - '0');
	runOpenBookPage(page, r);
}

const char *LH2Logic::bookPagePromptText(int kind) const {
	//AI Prompt text selector for the book page modal, moved from
	//AI LasthalfEngine (processOpen/submitBookPage/handleKeyDown): kind 2
	//AI = "turn to" (desc@DS:0x3184), everything else = "open the book"
	//AI (desc@DS:0x31fc) - matching the original's re-prompt quirk (lm
	//AI 0xb2c6 jne 0xb290 always re-prompts with the kind-1 text).
	return kind == 2 ? kOpen2BookPromptTurn : kOpen2BookPromptOpen;
}

bool LH2Logic::mapPrintQueryNeeded() const {
	//AI Map print query state, moved from LasthalfEngine::processExamine:
	//AI the original asks "The map requires a printer! Is your printer
	//AI ready? [Y/N]" on every map click (lm 0xeef8); per user request the
	//AI question appears only until the first Y (mapPrintConfirmed).
	return _gs.mapPrintConfirmed == 0;
}

void LH2Logic::confirmMapPrint() {
	//AI Moved from LasthalfEngine::handleKeyDown's map print Y branch.
	_gs.mapPrintConfirmed = 1;
}

} // End of namespace Lasthalf
