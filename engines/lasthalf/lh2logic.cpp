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
	//AI Strict bounds as in the original; the engine Rect is half-open
	//AI (accepted 1px lower-edge deviation, project convention).
	bool inView = Common::Rect(10, 20, 290, 180).contains(x, y);
	bool inExitBox = Common::Rect(300, 120, 440, 220).contains(x, y);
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
	//AI position is irrelevant. Strict bounds as in the original; the
	//AI engine Rect is half-open (accepted 1px lower-edge deviation).
	if (Common::Rect(300, 20, 440, 140).contains(x, y)) {
		r.message = kTakeMsgAlreadyHave2;
		return;
	}

	if (room && room->take(x, y, r))
		return;

	//AI Game-2 boundary (take chain tail lm 0x7eca-0x7ee0), moved from
	//AI Command::runTake: clicks outside the view screen (x 20-290,
	//AI y 20-180; strict bounds as in the original, engine Rect
	//AI half-open = accepted 1px deviation) get a dedicated message
	//AI before the shared fallback.
	if (!Common::Rect(20, 20, 290, 180).contains(x, y)) {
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
	if (_gs.book == 2 && Common::Rect(330, 30, 380, 60).contains(x, y)) {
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
	//AI the coconut, preempting every rule below it in the chain (e.g.
	//AI clicking the rum slot opens the coconut instead of the bottle).
	//AI User request: with Original Behaviour disabled the coconut only
	//AI opens when its own inventory slot is clicked directly (rect
	//AI x(370,400) y(60,90), the same slot as the operate selection
	//AI block), so clicks meant for the rules below reach them.
	if (_gs.coconut == 2 &&
		(_gs.originalBehaviour || Common::Rect(370, 60, 400, 90).contains(x, y))) {
		_gs.coconut = 3;
		r.graphicsReload = true;
		return;
	}

	//AI lm 0xb0bd: open book (book==4 or 6) + same book slot rect -> page
	//AI prompt, "turn to" text (desc@DS:0x3184, action lm 0xb11f).
	if ((_gs.book == 4 || _gs.book == 6) && Common::Rect(330, 30, 380, 60).contains(x, y)) {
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
	if (_gs.rum == 2 && Common::Rect(330, 60, 350, 80).contains(x, y)) {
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
	if ((_gs.book == 4 || _gs.book == 6) && Common::Rect(330, 30, 380, 60).contains(x, y)) {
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
//AI replicate the behavior, so the whole chain lives here. The quirk is
//AI tied to LH2State::originalBehaviour: 1 (DEFAULT) replicates it, 0
//AI applies the room gates to all word variants (the fix).
void LH2Logic::runSpeak(const Common::String &sentence, CommandResult &r) {
	//AI lm 0xd022-0xd11d: "timaz" teleport to room 75 (Ghost Island).
	//AI Variant 1 (LEFT5=="TIMAZ") is gated on room==71; variants 2-8 are
	//AI not (quirk above). Mixed case is not accepted. Only a sentence
	//AI STARTING with uppercase TIMAZ and ending with something else is
	//AI actually room-gated - every other natural form has an ungated
	//AI matching variant. Tied to LH2State::originalBehaviour: 1 (DEFAULT)
	//AI keeps the original quirk (only the uppercase-start variant is
	//AI room-gated, the other seven fire in ANY room); 0 applies the
	//AI room==71 gate to all variants (the author's intent per variant 1).
	const bool timazStartUpper = speak2StartsWith(sentence, "TIMAZ");
	const bool timazOther = speak2StartsWith(sentence, "timaz")
		|| speak2EndsWith(sentence, "timaz")
		|| speak2EndsWith(sentence, "TIMAZ")
		|| speak2EndsWith(sentence, "timaz.")
		|| speak2EndsWith(sentence, "TIMAZ.")
		|| speak2EndsWith(sentence, "timaz!")
		|| speak2EndsWith(sentence, "TIMAZ!");
	const bool timazMatch = _gs.originalBehaviour
		? (timazOther || (_gs.currentRoom == 71 && timazStartUpper))
		: (_gs.currentRoom == 71 && (timazOther || timazStartUpper));
	if (timazMatch) {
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
	//AI Tied to LH2State::originalBehaviour like timaz above: 1 (DEFAULT) =
	//AI the original quirk (variants 2-8 fire in ANY room), 0 = the fix
	//AI (the room==5 gate applies to all variants).
	const bool frankStartUpper = speak2StartsWith(sentence, "FRANK");
	const bool frankOther = speak2StartsWith(sentence, "frank")
		|| speak2EndsWith(sentence, "FRANK")
		|| speak2EndsWith(sentence, "frank")
		|| speak2EndsWith(sentence, "FRANK.")
		|| speak2EndsWith(sentence, "frank.")
		|| speak2EndsWith(sentence, "FRANK!")
		|| speak2EndsWith(sentence, "frank!");
	const bool frank = _gs.originalBehaviour
		? (frankOther || (_gs.currentRoom == 5 && frankStartUpper))
		: (_gs.currentRoom == 5 && (frankOther || frankStartUpper));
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

//AI ----- game-2 operate handler texts (chain lm 0xb84c-0xcf80) -----
//AI Byte-exact from the LASTHALF.EXE DS image (descriptor addresses in
//AI the trailing comments). Verbatim including the original spacing.
const char LH2Logic::kOperate2DoorUnlocked[] = "The door is now unlocked!";	//AI DS:0x33a4
const char LH2Logic::kOperate2NeedItMore[] = "No! You will need it more than I.";	//AI DS:0x33c2
const char LH2Logic::kOperate2HeadLine1[] = "The ring fits perfectly into the head, as it begins to speak, 'Where is the ";	//AI DS:0x3426
const char LH2Logic::kOperate2HeadLine2[] = "forgotten land? Only the room of ghouls know, give them the ring and they will";	//AI DS:0x3476
const char LH2Logic::kOperate2HeadLine3[] = "show...' ";	//AI DS:0x34c8
static const char kOperate2HeadWrong[] = "The stone structure slides closed.";	//AI DS:0x34ee
static const char kOperate2HeadCorrect[] = "A strange force carries you outside as those words are spoken.";	//AI DS:0x3514
const char LH2Logic::kOperate2Trap[] = "You've sprung a trap!";	//AI DS:0x340c
static const char kOperate2BurnFail[] = "You attempt to burn the object, but it doesn't catch on fire.";	//AI DS:0x3562
static const char kOperate2TorchOut[] = "The torch has gone out!";	//AI DS:0x35a4
static const char kOperate2TorchOutDark[] = "The torch has gone out! You can't see anything!";	//AI DS:0x35c0
const char LH2Logic::kOperate2Ghouls1[] = "The ghouls take the ring and examine it closely. They speak, 'The words";	//AI DS:0x35f4
const char LH2Logic::kOperate2Ghouls2[] = "OUTSIDE have been marked on this ring.' They give back the ring.";	//AI DS:0x3640
const char LH2Logic::kOperate2Staked[] = "You staked him! He falls to the ground, revealing a small flute behind him.";	//AI DS:0x36d2
const char LH2Logic::kOperate2Distract[] = "You distract the creature.";	//AI DS:0x3732
static const char kOperate2PourRum[] = "You pour some rum into the coconut to create a small mixed drink.";	//AI DS:0x3750
const char LH2Logic::kOperate2PirateTakes[] = "The pirate takes the mixed drink and then prepares to shove off!";	//AI DS:0x3796
const char LH2Logic::kOperate2PirateReject[] = "'What's this!,' cries the pirate. 'I like my rum prepared the tropical way!'";	//AI DS:0x37de
static const char kOperate2CarryNothing[] = "You aren't carrying anything!";	//AI DS:0x3832
static const char kOperate2PromptPrefix[] = "Click on the object you wish to use the ";	//AI DS:0x41ea
static const char kOperate2PromptSuffix[] = " on.";	//AI DS:0x4216
static const char kOperate2NothingUsed[] = "Nothing happened when you used the ";	//AI DS:0x3998
static const char kOperate2OnThat[] = " on that!";	//AI DS:0x39c0
static const char kOperate2Nothing[] = "Nothing happened!";	//AI DS:0x39ce

//AI Item names of the selection blocks (lm 0xc5e4-0xcec4), indexed by the
//AI LH2State::selectedNameIdx value (descs@DS:0x3858-0x3950). Index = item
//AI ID for 1-17; index 18 = "COCONUT", whose selection block shares item
//AI ID 14 with OPEN BOTTLE (original quirk: both blocks load the same
//AI const 14.0 into selectedItem, but the original name var DS:0x3854
//AI keeps the selected block's own name - modeled by selectedNameIdx).
static const char *const kOperate2ItemNames[19] = {
	nullptr,			//AI 0 = empty name var
	"KEY",			//AI 1  DS:0x3858
	"CLOSED BOOK",		//AI 2  DS:0x3860
	"OPEN BOOK",		//AI 3  DS:0x3870
	"OPEN BOOK WITH DOLLAR",	//AI 4  DS:0x387e
	"RING",			//AI 5  DS:0x3898
	"BOLT CUTTERS",		//AI 6  DS:0x38a4
	"UNLIT TORCH",		//AI 7  DS:0x38b8
	"LIT TORCH",		//AI 8  DS:0x38c8
	"MAP",			//AI 9  DS:0x38d6
	"LITTLE GIRL",		//AI 10 DS:0x3950
	"STAKE",			//AI 11 DS:0x38de
	"FLUTE",			//AI 12 DS:0x38e8
	"CLOSED BOTTLE",	//AI 13 DS:0x38f2
	"OPEN BOTTLE",		//AI 14 DS:0x3904
	"OPEN COCONUT",		//AI 15 DS:0x3920
	"MIXED DRINK",		//AI 16 DS:0x3930
	"VOLCANO GIRL",		//AI 17 DS:0x3940
	"COCONUT",			//AI 18 DS:0x3914 (shared ID 14)
};

//AI Rect tests in this chain use Common::Rect::contains (half-open) like
//AI the rest of the engine. The original's compares are strict on both
//AI sides (RT3F_159 capture trios); the 1px left/top-edge deviation is
//AI user-accepted, also where rects abut (MAP y(50,60) vs FLUTE y(60,80)
//AI share the y=60 edge over x 305-320: at y=60 half-open fires FLUTE,
//AI the original's strict bounds matched neither rule).

//AI One selection block of the operate chain (lm 0xc5e4-0xcec4): item var
//AI state + slot rect (half-open contains) + selectedItem==0 (the latter
//AI checked once for the whole section - every block in the original
//AI carries it).
struct Operate2SelectRule {
	int32 LH2State::*var;	//AI guard var
	int32 state;		//AI required var value
	int x1, y1, x2, y2;	//AI slot rect (half-open contains)
	int id;			//AI selectedItem ID assigned
	int nameIdx;		//AI kOperate2ItemNames index assigned
};

//AI Selection blocks 2-16 of the chain (block 1 KEY, 17 VOLCANO GIRL and
//AI 18 LITTLE GIRL have compound guards and are emitted inline at their
//AI chain positions). Chain order = table order, first match wins.
static const Operate2SelectRule kOperate2SelectRules[] = {
	{ &LH2State::book,		2, 340, 30, 380, 60, 2, 2 },	//AI CLOSED BOOK lm 0xc5fe
	{ &LH2State::book,		4, 340, 30, 380, 60, 3, 3 },	//AI OPEN BOOK lm 0xc67f
	{ &LH2State::book,		6, 340, 30, 380, 60, 4, 4 },	//AI OPEN BOOK WITH DOLLAR lm 0xc700
	{ &LH2State::ring,		2, 400, 25, 420, 55, 5, 5 },	//AI RING lm 0xc781
	{ &LH2State::boltCutters,	2, 320, 80, 330, 100, 6, 6 },	//AI BOLT CUTTERS lm 0xc802
	{ &LH2State::torch,		2, 340, 80, 365, 100, 7, 7 },	//AI UNLIT TORCH lm 0xc883
	{ &LH2State::torch,		4, 340, 80, 365, 100, 8, 8 },	//AI LIT TORCH lm 0xc904
	{ &LH2State::map,		2, 305, 50, 320, 60, 9, 9 },	//AI MAP lm 0xc985
	{ &LH2State::stake,		2, 400, 21, 440, 39, 11, 11 },	//AI STAKE lm 0xca06
	{ &LH2State::flute,		2, 305, 60, 320, 80, 12, 12 },	//AI FLUTE lm 0xca87
	{ &LH2State::rum,		2, 330, 60, 350, 80, 13, 13 },	//AI CLOSED BOTTLE lm 0xcb08
	{ &LH2State::rum,		4, 330, 60, 350, 80, 14, 14 },	//AI OPEN BOTTLE lm 0xcb89
	{ &LH2State::coconut,	2, 370, 60, 400, 90, 14, 18 },	//AI COCONUT lm 0xcc0a (shared ID 14)
	{ &LH2State::coconut,	4, 370, 60, 400, 90, 15, 15 },	//AI OPEN COCONUT lm 0xcc8b
	{ &LH2State::coconut,	6, 370, 60, 400, 90, 16, 16 },	//AI MIXED DRINK lm 0xcd0c
};

void LH2Logic::runOperate(Room *room, int x, int y, CommandResult &r) {
	//AI Game-2 operate handler chain (LASTHALF.EXE lm 0xb84c-0xcf80,
	//AI command var DS:0x1906 == 8.0, dispatcher lm 0x6dfe). The original
	//AI chain is fully inline (no per-room dispatch - verified: the only
	//AI CALLSUB targets in the chain are the print helpers lm 0xdd44/
	//AI 0xdea4, and the only exits are the hub jumps), but the room-gated
	//AI rules live in the Room2_* operate() overrides (lh2rooms.cpp) like
	//AI game 1, called once here after O2; the global rules stay in this
	//AI function. Remaining order: O2 flute pre-rule -> room rules ->
	//AI T1 light torch -> T2/T3/T4 lit-torch rules -> bolt cutters ->
	//AI rum+coconut -> panel boundary -> carry check -> selection blocks
	//AI -> tail dispatcher. Exit jumps: 0x4f05 = main loop (message
	//AI only), 0xafc = post-command hub (turn++), 0x2aa7/0x2aaa = loader
	//AI reload (redraw, no turn), 0x3155 = dark-room redraw dispatcher
	//AI (no turn).
	//AI DEAD RULES not emitted (documented only):
	//AI - O1 (lm 0xb84c): room==16 && DS:0x33a0==1 -> room 79. DS:0x33a0
	//AI   is a gap var between string descriptors that no code in any game
	//AI   binary ever writes (raw byte search across all 8 binaries,
	//AI   prior session) - the guard is never true.
	//AI - Third head (lm 0xbc3a, room 50): rect fully contained in O6's
	//AI   trap rect and later in the chain - always preempted. Documented
	//AI   at Room2_50::operate (lh2rooms.cpp).
	//AI - "Reposition the cursor on the object you wish to use."
	//AI   (lm 0xcef4, desc@DS:0x3960): reachable only via lm 0xcee6, which
	//AI   requires selectedItem==0 at lm 0xcede - a point reachable only
	//AI   with selectedItem!=0. Unreachable in the original.
	LH2State &gs = _gs;

	//AI O2 (lm 0xb880): flute used outside rooms 22/25 -> sound effect +
	//AI deselect, then FALLS THROUGH to the room rules (non-terminal pre-rule - the
	//AI original has no jump after the action, lm 0xb8c6-0xb8cc). The
	//AI sound (RT3E_94 bx=1000 / dx=&5.0 + RT3E_95 0xffff/0xffff, a
	//AI PC-speaker SOUND statement) is NOT wired - the engine has no raw
	//AI tone API; logic only. Because the rule falls through, the same
	//AI click can still select an item below (selectedItem is now 0).
	if (gs.currentRoom != 22 && gs.currentRoom != 25 && gs.selectedItem == 12) {
		gs.selectedItem = 0;
		//AI fall through to the room rules (no return)
	}

	//AI Room rules (O3 beggar door, O4 room-5 refusal, O5/O6 ring heads,
	//AI G ghouls, S sacrifice, K stake, F flute distract, P1/P2 pirate) -
	//AI moved into the Room2_* operate() overrides in lh2rooms.cpp like
	//AI game 1 (lh1rooms.cpp). Their original chain positions are 3-6 and
	//AI 11-18; this single call sits after O2 and before T1-T4. Verified
	//AI behavior-identical: every room/global rule pair that could both
	//AI match differs by selectedItem ID, room, or disjoint rects - the
	//AI only real overlap, O4 (room 5, ANY selected item) vs T4 (LIT
	//AI TORCH), keeps its original preemption because the room call
	//AI precedes T1-T4. O2 must stay BEFORE the room call: in room 5
	//AI with the flute selected the original deselects via O2 before
	//AI O4's selectedItem!=0 guard is evaluated.
	if (room && room->operate(x, y, r))
		return;

	//AI T1 (lm 0xbcc3): UNLIT TORCH on the fireplace rect while the room
	//AI loader state vars say backgroundGroup==6 && group6Flag==5 ->
	//AI torch=3 (pending draw; the inventory slot promotion settles it to
	//AI 4 = lit) + loader reload. NO message, NO turn, NO deselect in the
	//AI original (jmp 0x2aa7 directly).
	if (gs.selectedItem == 7 && gs.backgroundGroup == 6 && gs.group6Flag == 5 &&
		Common::Rect(50, 60, 100, 140).contains(x, y)) {
		gs.torch = 3;
		r.graphicsReload = true;
		return;
	}

	//AI T2 (lm 0xbd45): LIT TORCH in room 0 or rooms >48 -> burn-attempt
	//AI message + deselect + main loop (no turn; the torch is NOT
	//AI extinguished here).
	if (gs.selectedItem == 8 && (gs.currentRoom == 0 || gs.currentRoom > 48)) {
		gs.selectedItem = 0;
		r.message = kOperate2BurnFail;
		return;
	}

	//AI T3 (lm 0xbd94): LIT TORCH in rooms 22/25 (the room>49 clause is
	//AI dead - T2 preempts room>48) -> torch=1 (pending draw of the
	//AI unlit sprite, settles to 2) + message + deselect +
	//AI dogEventStage=3 (DS:0x18e6) + turn++.
	if (gs.selectedItem == 8 && (gs.currentRoom == 22 || gs.currentRoom == 25 || gs.currentRoom > 49)) {
		gs.torch = 1;
		gs.selectedItem = 0;
		gs.dogEventStage = 3;
		r.message = kOperate2TorchOut;
		r.incrementTurn = true;
		return;
	}

	//AI T4 (lm 0xbe06): LIT TORCH in any remaining room (1-48 except
	//AI 22/25) -> torch=1 + "can't see anything" message + deselect +
	//AI dogEventStage=3 + dark-room redraw dispatcher (lm 0x3155, NO
	//AI turn increment - unlike T3).
	if (gs.selectedItem == 8) {
		gs.torch = 1;
		gs.selectedItem = 0;
		gs.dogEventStage = 3;
		r.message = kOperate2TorchOutDark;
		r.graphicsReload = true;
		return;
	}

	//AI B (lm 0xbe8a): BOLT CUTTERS on the girl inventory slot with
	//AI girlState==1 -> girlState=2 + one-shot BAGGIRL2.PIX @(405,52)
	//AI (covered by the inventory slot redraw - no anim frame needed) +
	//AI deselect + loader reload (no turn). Also writes the write-only
	//AI var DS:0x192e - not modeled.
	if (Common::Rect(400, 50, 430, 100).contains(x, y) && gs.selectedItem == 6 &&
		gs.girlState == 1) {
		gs.girlState = 2;
		gs.selectedItem = 0;
		r.graphicsReload = true;
		return;
	}

	//AI RC (lm 0xc2e2): item ID 14 (OPEN BOTTLE or COCONUT - shared ID
	//AI quirk) on the OPEN COCONUT slot (coconut==4) -> coconut=5
	//AI (pending draw; the slot promotion settles it to 6 = mixed drink)
	//AI + message + deselect + loader reload (no turn).
	if (gs.selectedItem == 14 && gs.coconut == 4 &&
		Common::Rect(370, 60, 400, 90).contains(x, y)) {
		gs.coconut = 5;
		gs.selectedItem = 0;
		r.message = kOperate2PourRum;
		r.graphicsReload = true;
		return;
	}

	//AI RC-reverse (user request, Original Behaviour disabled only): mirror
	//AI of RC - OPEN COCONUT (selectedItem==15) on the OPEN BOTTLE slot
	//AI (rum==4, rect x(330,350) y(60,80) strict, the rum selection block's
	//AI slot) -> the same pour effect as RC, so operating coconut on bottle
	//AI and operating bottle on coconut have the same effect. The original
	//AI chain has no such rule (RC only accepts selectedItem==14 on the
	//AI coconut slot, and the shared ID-14 quirk cannot fire in this
	//AI direction), so with Original Behaviour enabled this rule is not
	//AI emitted and the click falls through to the tail dispatcher.
	if (!gs.originalBehaviour && gs.selectedItem == 15 && gs.coconut == 4 &&
		gs.rum == 4 && Common::Rect(330, 60, 350, 80).contains(x, y)) {
		gs.coconut = 5;
		gs.selectedItem = 0;
		r.message = kOperate2PourRum;
		r.graphicsReload = true;
		return;
	}

	//AI Panel boundary (lm 0xc4a0): clicks OUTSIDE the inventory panel
	//AI (300<x<450, 20<y<110 strict in the original; engine half-open
	//AI contains = accepted 1px deviation) skip the carry check and
	//AI selection blocks and go straight to the tail dispatcher (lm 0xcec7).
	if (!Common::Rect(300, 20, 450, 110).contains(x, y)) {
		operate2Tail(gs, r);
		return;
	}

	//AI Carry check (lm 0xc4e6): QUIRK - only 8 vars are tested
	//AI (keyColor, book, torch, girlState, boltCutters, stake, map,
	//AI flute); ring, rum, coconut and girlPresent are NOT tested, so
	//AI carrying only those yields "You aren't carrying anything!" and
	//AI the ring can never be selected unless another tested item is
	//AI also carried. No deselect on this path (jmp 0xcf05).
	if (gs.keyColor == 0 && gs.book == 0 && gs.torch == 0 &&
	    gs.girlState == 0 && gs.boltCutters == 0 && gs.stake == 0 &&
	    gs.map == 0 && gs.flute == 0) {
		r.message = kOperate2CarryNothing;
		return;
	}

	//AI Selection blocks (lm 0xc5e4-0xcec4): every block also requires
	//AI selectedItem==0, so with an item already selected the whole
	//AI section is skipped and the tail dispatcher runs.
	if (gs.selectedItem == 0) {
		//AI Block 1 (lm 0xc56f): KEY - compound guard keyColor==1||==2
		//AI (ORed capture trios, lm 0xc56f-0xc58a).
		if ((gs.keyColor == 1 || gs.keyColor == 2) &&
			Common::Rect(300, 20, 350, 35).contains(x, y)) {
			operate2Select(gs, r, 1, 1);
			return;
		}
		//AI Blocks 2-16 (table order = chain order).
		for (int i = 0; i < ARRAYSIZE(kOperate2SelectRules); i++) {
			const Operate2SelectRule &rule = kOperate2SelectRules[i];
			if (gs.*(rule.var) == rule.state &&
				Common::Rect(rule.x1, rule.y1, rule.x2, rule.y2).contains(x, y)) {
				operate2Select(gs, r, rule.id, rule.nameIdx);
				return;
			}
		}
		//AI Block 17 (lm 0xcd8d): VOLCANO GIRL - compound guard
		//AI girlPresent!=0 (je-capture, lm 0xcd90-0xcd98) && girlState==5.
		if (gs.girlPresent != 0 && gs.girlState == 5 &&
			Common::Rect(400, 50, 430, 100).contains(x, y)) {
			operate2Select(gs, r, 17, 17);
			return;
		}
		//AI Block 18 (lm 0xce1c): LITTLE GIRL - compound guard
		//AI girlState==1||2||3||4 (ORed, lm 0xce1c-0xce53).
		if (gs.girlState >= 1 && gs.girlState <= 4 &&
			Common::Rect(400, 50, 430, 100).contains(x, y)) {
			operate2Select(gs, r, 10, 10);
			return;
		}
	}

	//AI Tail dispatcher (lm 0xcec7), reached from the panel boundary or
	//AI after all selection blocks failed.
	operate2Tail(gs, r);
}

//AI Selection block action (lm 0xc5df-0xc5fb pattern): name var := item
//AI name (RT3F_97), prompt printer (CALLSUB lm 0xde94 -> lm 0xdea4:
//AI "Click on the object you wish to use the " + name + " on.",
//AI descs@DS:0x41ea/0x4216), selectedItem := ID, main-loop jump
//AI (lm 0x4f05, no turn). The engine builds the prompt from the name
//AI table instead of modeling the name var string itself.
void LH2Logic::operate2Select(LH2State &gs, CommandResult &r, int id, int nameIdx) {
	gs.selectedItem = id;
	gs.selectedNameIdx = nameIdx;
	r.messageStr = Common::String(kOperate2PromptPrefix) + kOperate2ItemNames[nameIdx] + kOperate2PromptSuffix;
}

//AI Tail dispatcher (lm 0xcec7-0xcf7e). selectedItem==0: the name var is
//AI cleared first (lm 0xced2) and the name check (lm 0xcf1b) therefore
//AI always takes the "Nothing happened!" branch (lm 0xcf5b).
//AI selectedItem!=0: deselect (lm 0xcee9) and the name check takes the
//AI "Nothing happened when you used the X on that!" branch (lm 0xcf29)
//AI with the PERSISTING name var (it is not cleared on this path).
//AI Both branches jump to the main loop (lm 0x4f05, no turn).
void LH2Logic::operate2Tail(LH2State &gs, CommandResult &r) {
	if (gs.selectedItem == 0) {
		gs.selectedNameIdx = 0;
		r.message = kOperate2Nothing;
		return;
	}
	const char *name = (gs.selectedNameIdx >= 1 && gs.selectedNameIdx <= 18)
		? kOperate2ItemNames[gs.selectedNameIdx] : "";
	r.messageStr = Common::String(kOperate2NothingUsed) + name + kOperate2OnThat;
	gs.selectedItem = 0;
	//AI selectedNameIdx deliberately left set (the original does not
	//AI clear the name var on this path; it is unobservable because the
	//AI selItem==0 path clears it before any later read).
}

//AI Ring-head riddle submit (inline dialogue lm 0xbb66-0xbc37, entered
//AI from the O5 rule). The original reads a line into DS:0x1a40
//AI (RT3F_181/183/184) and compares it case-sensitively against exactly
//AI "OUTSIDE" (desc@DS:0x34d6) or "outside" (desc@DS:0x34e2) with
//AI RT3F_98 - any other casing or wording fails. Wrong: "The stone
//AI structure slides closed." + busy-wait + post-command hub (turn++,
//AI no room change). Correct: "A strange force carries you outside..." +
//AI busy-wait + room 76 + hub (turn++). NEITHER path clears selectedItem
//AI or the name var (original quirk - the dialogue jumps straight to
//AI lm 0xafc). The busy-waits (10000 iterations) are skipped.
void LH2Logic::submitHeadAnswer(const Common::String &answer, CommandResult &r) {
	r.message = nullptr;
	r.voiceFile = nullptr;
	r.targetRoom = -1;
	r.incrementTurn = false;
	r.graphicsReload = false;
	r.graphicsCounter = false;
	r.clearMessage = false;
	r.chainExamine = false;
	r.bookPagePrompt = 0;
	r.headPrompt = 0;

	if (answer == "OUTSIDE" || answer == "outside") {
		r.message = kOperate2HeadCorrect;
		r.targetRoom = 76;
		r.incrementTurn = true;
	} else {
		r.message = kOperate2HeadWrong;
		r.incrementTurn = true;
	}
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
	if (_gs.map == 2 && Common::Rect(300, 50, 330, 60).contains(x, y)) {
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

	//AI Game-2 room loader backgroundGroup wiring (original room loader
	//AI chain lm 0x219d-0x2900): the original stores a background group
	//AI number per room when loading the room picture; ~52 engine rules
	//AI (maze-key take, Room2_16 exits, torch operate, composer draws)
	//AI guard on it. Confirmed room->group map for rooms 0-49 below.
	//AI Rooms 50+ use group consts that decode as non-canonical zeros in
	//AI the reconstructed DS image (possibly stale) and are NOT wired
	//AI yet - those rooms keep their previous group (inherit), like the
	//AI original's rooms without loader blocks (0, 1, 16, 50, 79).
	//AI The passageFlag maze remaps (lm 0x2003-0x219a) are already
	//AI resolved statically in the rooms' go() exits, so roomId here is
	//AI always the post-remap room, matching the original's rewritten
	//AI room var.
	static const struct { int room; int group; } kRoomGroups[] = {
		{ 2, 2 }, { 22, 2 }, { 25, 2 }, { 6, 2 }, { 11, 2 }, { 14, 2 },
		{ 18, 2 }, { 29, 2 }, { 36, 2 }, { 43, 2 }, { 48, 2 },
		{ 4, 3 }, { 10, 3 }, { 5, 3 }, { 21, 3 }, { 35, 3 }, { 39, 3 },
		{ 44, 3 }, { 46, 3 },
		{ 3, 4 }, { 8, 4 }, { 12, 4 }, { 19, 4 }, { 27, 4 }, { 30, 4 },
		{ 37, 4 }, { 40, 4 }, { 45, 4 },
		{ 9, 5 }, { 13, 5 }, { 15, 5 }, { 24, 5 }, { 31, 5 }, { 33, 5 },
		{ 41, 5 }, { 42, 5 }, { 47, 5 },
		{ 7, 6 }, { 20, 6 }, { 23, 6 }, { 26, 6 }, { 28, 6 }, { 32, 6 },
		{ 34, 6 }, { 38, 6 },
		{ 49, 7 },
	};
	for (int i = 0; i < ARRAYSIZE(kRoomGroups); i++) {
		if (kRoomGroups[i].room == roomId) {
			_gs.backgroundGroup = kRoomGroups[i].group;
			//AI Dog event appearance roll (original room loader lm
			//AI 0x240e-0x2452): on entry to a group-4 room the loader
			//AI rolls dogHead := INT(RND(1) * 2) + 1 (RND at lm 0x2411,
			//AI the x2 via runtime fn 0xad operand 0x01 = MBF exponent
			//AI +1 at lm 0x2414, INT at lm 0x241d, +1 at lm 0x2421,
			//AI store DS:0x18e2 at lm 0x2429) - a 50% coin flip per
			//AI entry. Room 3 is excluded by the loader's room!=3 gate
			//AI (lm 0x2402-0x240b). On dogHead==1 with dogEventStage!=3
			//AI the loader BLOADs DOG.PIX as the room picture (lm
			//AI 0x244f); the rooms' getPixFile() overrides mirror that.
			//AI drawRoll(2) is exactly INT(RND(1)*2)+1 on the gameplay
			//AI LCG stream (same stream as the book page draw).
			if (kRoomGroups[i].group == 4 && roomId != 3)
				_gs.dogHead = _gs.drawRoll(2);
			break;
		}
	}
	//AI Group-6 rooms set group6Flag to 1 on entry (original loader lm
	//AI 0x2517-0x2529 / 0x2591-0x25a3); the region-B torch counter then
	//AI advances it to 5 on the first animation tick.
	if (_gs.backgroundGroup == 6 && (roomId == 7 || roomId == 20 || roomId == 23
		|| roomId == 26 || roomId == 28 || roomId == 32 || roomId == 34
		|| roomId == 38))
		_gs.group6Flag = 1;

	//AI Game-2 room-91 entry (original room-entry code lm 0x37ec-0x37fa +
	//AI loader lm 0x37c9-0x3822): the ghost position vars are reset to
	//AI (100,100) and ghostDir to 1 on every entry; the loader also
	//AI XOR-draws GHST3.PIX at (100,100) once - mimicked by starting the
	//AI frame cycle at 3 (deviation: the original's frame counter
	//AI DS:0x276a is not reset on re-entry, the engine restarts the
	//AI cycle).
	if (roomId == 91) {
		_gs.ghostX = 100;
		_gs.ghostY = 100;
		_gs.anim.ghostDir = 1;
		_gs.anim.ghostFrame = 3;
	}

	//AI Game-2 per-frame animation overlays (region B): cleared via
	//AI LH2Animation::onRoomEnter (moved there with the animation
	//AI extraction). The overlay frames persist across ticks like the
	//AI original's direct screen draws and are cleared when leaving
	//AI their room (deviation: the original's post-command composer
	//AI redraw also clears them until the next roll hit). Called here,
	//AI after the loader above updated _gs.backgroundGroup (the group-6
	//AI torch condition reads it).
	_gs.anim.onRoomEnter(roomId);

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
	//AI User request: with Original Behaviour disabled the axe-fellow's
	//AI last frame (blocked or distracted pose) also persists when coming
	//AI back to rooms 22/25 - the flag survives room changes, so the pose
	//AI is still shown on re-entry. Consistent with axeFellow, which the
	//AI engine likewise never resets. Default (originalBehaviour=1) keeps
	//AI the original's clear-on-room-change.
	if (_gs.originalBehaviour && roomId != 22 && roomId != 25)
		_gs.zombieVisible = 0;
	if (roomId != 62)
		_gs.woman1Visible = 0;

	//AI Game-2 room-49 open-handler door erase (engine-side flag, see
	//AI lh2state.h): cleared when leaving room 49 - on re-entry the
	//AI original's composer redraws DOORCLSD.PIX unconditionally (guard is
	//AI room==49 only, lm 0x368b), so the closed door reappears while
	//AI beggarDoor==2 (original quirk, replicated). User request: with
	//AI Original Behaviour disabled the flag survives room changes, so the
	//AI opened door stays visually open when backtracking (the go-rule
	//AI re-lock is gated off too, so beggarDoor==2 persists).
	if (_gs.originalBehaviour && roomId != 49)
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
	//AI Room-65 entry voice GIRL2.V2 (original description dispatch lm
	//AI 0x4a1a-0x4a59: room == [DS:0x21dc] = 65.0 prints TEXT2.DAT line
	//AI 23 inline at LOCATE row 18 col 1 with a keypress wait (RT3E_121
	//AI + CALLSUB lm 0x726, not replicated - same deviation as the
	//AI room-3 GIRL.V2) and then SAY GIRL2.V2 by soundDevice (lm
	//AI 0x4a2e/0x4a42/0x4a56). Every entry, no first-time flag.
	if (roomId == 65 && _gs.soundDevice >= 2 && _gs.soundDevice <= 4)
		voice = "GIRL2.V2";
	//AI Group-5 scream roll on the room-entry loader pass (see
	//AI screamRoll): the original's loader flow reaches the scream
	//AI block lm 0x38a3 BEFORE the description dispatch, so the roll is
	//AI consumed even when a room voice takes priority. The engine can
	//AI return only one voice file, so in the rare overlap (room 65
	//AI entered with an inherited group 5) the scream voice is dropped
	//AI while the RNG draw still happens (deviation).
	const char *scream = screamRoll();
	if (!voice)
		voice = scream;
	return voice;
}

bool LH2Logic::isViewDark() const {
	//AI Unlit-torch dark view (original room-draw routine lm
	//AI 0x31a1-0x31f1): with the torch var (DS:0x197c) at 1 or 2 the
	//AI routine fills the view area (2,21)-(288,185) black and skips
	//AI the picture draw, EXCEPT in the lit rooms — backgroundGroup==6
	//AI (the wall-torch passages), room 0, 22 or 25 (guard lm
	//AI 0x3155-0x319e reads the group/room vars at runtime, so
	//AI inherited groups count). The engine's per-frame clear already
	//AI blacks the area, so renderGameScreen just skips the picture.
	if (_gs.torch != 1 && _gs.torch != 2)
		return false;
	return !(_gs.backgroundGroup == 6 || _gs.currentRoom == 0 ||
	         _gs.currentRoom == 22 || _gs.currentRoom == 25);
}

//AI Game-2 unlit-torch exit-marker hover rules (original main-loop
//AI chain lm 0x5d84-0x6364, gated on torch==1||2 at lm 0x5b02-0x5b23).
//AI Each rule XOR-draws one exit-map marker when its room/group
//AI condition holds (terms ORed) and the cursor is inside the rule's
//AI hover box. Box bounds are the original's strict compares
//AI (consts DS:0x2bce/0x2bca/0x2bb6/0x2bb2/0x2bd6/0x2bd2/0x2bda columns,
//AI DS:0x2bc6/0x2bc2/0x2bbe/0x2bba rows); the engine tests them
//AI half-open, keeping the established 1px deviation. -1 terminates
//AI the term lists (room/group values are always >= 0).
static const struct HoverRule {
	int markerX, markerY;   // marker draw position on the exit map
	int roomTerms[3];       // room== terms (ORed)
	int groupTerms[3];      // backgroundGroup== terms (ORed)
	int boxL, boxT, boxR, boxB;
} kHoverRules[] = {
	//AI r1 lm 0x5d84: room==0 || group==5
	{ 350, 195, { 0, -1, -1 }, { 5, -1, -1 }, 340, 185, 370, 220 },
	//AI r2 lm 0x5e05: room==1 || group==6 || group==7
	{ 350, 140, { 1, -1, -1 }, { 6, 7, -1 }, 340, 130, 370, 160 },
	//AI r3 lm 0x5e99: room==1 || group==6 || group==7
	{ 350, 195, { 1, -1, -1 }, { 6, 7, -1 }, 340, 185, 370, 220 },
	//AI r4 lm 0x5f2d: group==2 || room==51 || room==0
	{ 315, 140, { 51, 0, -1 }, { 2, -1, -1 }, 310, 130, 335, 160 },
	//AI r5 lm 0x5fbf: group==2 || room==51 || room==0
	{ 350, 195, { 51, 0, -1 }, { 2, -1, -1 }, 340, 185, 370, 220 },
	//AI r6: group==3
	{ 410, 140, { -1, -1, -1 }, { 3, -1, -1 }, 400, 130, 430, 160 },
	//AI r7: group==3
	{ 350, 195, { -1, -1, -1 }, { 3, -1, -1 }, 340, 185, 370, 220 },
	//AI r8: group==4 (box x-lo 305 = DS:0x2bda, unlike r4's 310)
	{ 315, 140, { -1, -1, -1 }, { 4, -1, -1 }, 305, 130, 335, 160 },
	//AI r9: group==4
	{ 410, 140, { -1, -1, -1 }, { 4, -1, -1 }, 400, 130, 430, 160 },
	//AI r10: group==4
	{ 350, 195, { -1, -1, -1 }, { 4, -1, -1 }, 340, 185, 370, 220 },
	//AI r11: room==50
	{ 410, 140, { 50, -1, -1 }, { -1, -1, -1 }, 400, 130, 430, 160 },
	//AI r12: room==50
	{ 350, 195, { 50, -1, -1 }, { -1, -1, -1 }, 340, 185, 370, 220 },
};

bool LH2Logic::exitGlyphHovered(const LH2State &gs, const Common::Rect &glyph) {
	//AI A glyph matches a rule when the rule's marker draw position
	//AI lies inside the glyph rect — this absorbs the room-data
	//AI extraction's 1px rect variants (e.g. Rect(314,139,...) for the
	//AI (315,140) marker). Glyphs containing no rule position have no
	//AI hover rule in the original and never reveal.
	for (int i = 0; i < ARRAYSIZE(kHoverRules); i++) {
		const HoverRule &rule = kHoverRules[i];
		if (!glyph.contains(rule.markerX, rule.markerY))
			continue;
		bool cond = false;
		for (int t = 0; t < 3 && rule.roomTerms[t] >= 0; t++)
			cond = cond || gs.currentRoom == rule.roomTerms[t];
		for (int t = 0; t < 3 && rule.groupTerms[t] >= 0; t++)
			cond = cond || gs.backgroundGroup == rule.groupTerms[t];
		if (cond && gs.cursorX >= rule.boxL && gs.cursorX < rule.boxR &&
		    gs.cursorY >= rule.boxT && gs.cursorY < rule.boxB)
			return true;
	}
	return false;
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

const char *LH2Logic::screamRoll() {
	//AI Group-5 composer scream roll (original room-draw flow block lm
	//AI 0x38a3-0x3999). The block is reached on every loader/composer
	//AI pass of the room-draw flow: room entries (loader tail lm
	//AI 0x3081-0x31c4), the loader redraw jumps lm 0x2aa7 (19 command
	//AI rules) and the composer jumps lm 0x31f4 of the room-90/92 door
	//AI rules (lm 0xaf35/0xafa7/0xb019) - all converge on lm 0x38a3.
	//AI Gate: backgroundGroup == 5.0 (DS:0x1998 vs const DS:0x1ed0) AND
	//AI keyColor == 0 (DS:0x1902 zero test) - the same gate as the
	//AI red-key composer overlay (the block draws RED.PIX @(180,170)
	//AI via arg block 0x1870 before rolling). On a gate pass the
	//AI original rolls INT(RND(1.0)*50.0) (lm 0x38dd-0x391e, result
	//AI stored DS:0x279a) BEFORE the soundDevice select, so the engine
	//AI consumes the drawRoll whenever the gate passes. Hits: roll 1 ->
	//AI SCREAM.V2 (SAY sites lm 0x392f/0x3943/0x3957), roll 2 ->
	//AI SOUNDS.V2 (lm 0x396e/0x3982/0x3996). drawRoll(n) is
	//AI INT(RND(1)*n)+1 on the gameplay LCG stream, so the engine hits
	//AI on 2/3 - the same stream positions with the same 1/50
	//AI probability each. The soundDevice 2/3/4 gate mirrors the
	//AI original's SAY-device select (the three sites per file are the
	//AI /Q, /PISP and /PLPT1 SAY.EXE routings; the engine plays the
	//AI file once). Taking the red key (keyColor 1/2) stops the
	//AI screams, like the original.
	if (_gs.backgroundGroup != 5 || _gs.keyColor != 0)
		return nullptr;
	int32 roll = _gs.drawRoll(50);
	if (_gs.soundDevice < 2 || _gs.soundDevice > 4)
		return nullptr;
	if (roll == 2)
		return "SCREAM.V2";
	if (roll == 3)
		return "SOUNDS.V2";
	return nullptr;
}

const char *LH2Logic::postAction(const CommandResult &r) {
	//AI Game-2 post-command tail, moved from
	//AI LasthalfEngine::applyPostAction's game-2 branch: the original's
	//AI common post-command tail (lm 0x0afc) increments the turn counter
	//AI (DS:0x18fa at lm 0x0aff) for every successful command. The
	//AI original also increments a second counter DS:0x1950 at lm 0x0b0d
	//AI with identical code - write-only in every EXE (no readers found),
	//AI removed from the engine per user request. The rest of the tail
	//AI (status line refresh, loader dispatch, timed events) is pending.
	//AI The command-handler animation playback (playAnim) stays in the
	//AI engine (graphics access) and runs before this call, like the
	//AI original's draw-then-act handler order.
	if (r.incrementTurn) {
		_gs.turnCounter += 1;
	}

	//AI Group-5 scream roll, post-command pass (see screamRoll): the
	//AI original re-runs the room-draw flow (reaching the scream block
	//AI lm 0x38a3) from the loader/composer redraw jumps (lm 0x2aa7 /
	//AI 0x31f4) that the engine's graphicsReload flag marks. Room-
	//AI changing commands already rolled in enterRoom (the original
	//AI runs the loader once per room change), hence the targetRoom
	//AI guard. Known approximation: a few graphicsReload rules cite
	//AI original jumps that do NOT reach the scream block (e.g. the
	//AI main-loop jump lm 0x4f05), giving those rules an extra 2/50
	//AI roll chance versus the original.
	if (!r.graphicsReload || r.targetRoom >= 0)
		return nullptr;
	return screamRoll();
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

//AI ----- blackjack minigame (BJ.EXE, wire-in) -----

void LH2Logic::enterBlackjack() {
	//AI Room-52 GO chain sites (lm 0x90e6/0x914e): the original sets
	//AI the DS:0x1954 return code (const DS:0x19a6 = 1.0; not modeled —
	//AI v1954 removal) and CHAINs 'BJ.EXE' with an EMPTY chain string (DS:0x1980 len=0 in
	//AI the live DS dump; no writes to it exist anywhere in LASTHALF),
	//AI so BJ's house-code compares (lm 0x4e-0xcf) never match and the
	//AI bankroll var stays untouched. enterSession(0) mirrors that.
	//AI The call may chain back immediately (no money / house broke /
	//AI session already won) — the engine checks active() after.
	_blackjack.enterSession(0);
}

void LH2Logic::submitBlackjackBet(const Common::String &code) {
	//AI Bet parsing (the engine keeps the modal state, same split as
	//AI submitBookPage): manual digit parse — Common::String has no
	//AI toInt. Empty input submits 0, which submitBet rejects
	//AI (bet < 1 -> re-prompt, lm 0x796).
	int dollars = 0;
	for (uint i = 0; i < code.size(); i++)
		if (code[i] >= '0' && code[i] <= '9')
			dollars = dollars * 10 + (code[i] - '0');
	_blackjack.submitBet(dollars);
}

} // End of namespace Lasthalf
