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

#ifndef LASTHALF_COMMAND_H
#define LASTHALF_COMMAND_H

#include "common/scummsys.h"
#include "common/str.h"

#include <initializer_list>

namespace Lasthalf {

class GameState;
class Room;

// Command IDs (F1-F8)
enum CommandId {
	kCmdNone    = 0,
	kCmdExamine = 1,
	kCmdGo      = 2,
	kCmdOpen    = 3,
	kCmdClose   = 4,
	kCmdHit     = 5,
	kCmdTake    = 6,
	kCmdSpeak   = 7,
	kCmdOperate = 8
};

// Enum for special cases of the examine command
enum ExamineSpecial {
	kExSpecialNone = 0,
	kExSpecialBookReader,  // rooms 32/33 book reader
	kExSpecialAccessCode,  // room 49 computer ("Enter Access Code:" dialog)
	//AI Game-2 map print dialog (LASTHALF.EXE lm 0xeef8, set in runExamine)
	kExSpecialMapPrint,
};

//AI One frame of a transient command-handler animation sequence (game-2
//AI one-shot draws in the LASTHALF.EXE command chains, e.g. the room-63
//AI take phantom flicker lm 0x7723-0x77d4). waitIter is the original
//AI busy-wait after the frame, in delay-loop iterations (MBF counter
//AI incremented by 1.0 until it passes a limit; 0 = no wait). The engine
//AI approximates the wait with delayMillis (LasthalfEngine::playAnim).
struct AnimFrame {
	const char *file;
	int x;
	int y;
	int waitIter;
};

//AI Transient animation sequence played blocking before the rest of a
//AI command result is applied (the original draws each frame, busy-waits,
//AI then applies the state change/room move/message). numFrames = 0 means
//AI no animation; repeat plays the whole frame list that many times (the
//AI room-65 sparkle subroutine lm 0xd436 loops its 2-frame pair 5x).
struct AnimSeq {
	int numFrames = 0;
	int repeat = 1;
	AnimFrame frames[4];
};

//AI Fills an AnimSeq from a brace list (at most 4 frames; extras dropped).
inline void setAnimSeq(AnimSeq &a, std::initializer_list<AnimFrame> frames, int repeat = 1) {
	a.numFrames = 0;
	for (const AnimFrame &f : frames) {
		if (a.numFrames >= 4)
			break;
		a.frames[a.numFrames++] = f;
	}
	a.repeat = repeat;
}

struct ExamineResult {
	const char *reply;       // message text (nullptr = no message)
	ExamineSpecial special;  // special case to execute, if any
	//AI Room to move to after the examine, -1 = no move. Set by the
	//AI game-2 in-game examine pre-rules (LASTHALF.EXE button-1 chain
	//AI lm 0x6e98: rooms 94/91/59 move to 95/104/66); handled in
	//AI processExamine. Game 1 never sets it.
	int targetRoom;
	//AI Transient animation sequence (game-2 in-game examine pre-rule
	//AI one-shot draws, e.g. the room-59 pile flicker lm 0x7056-0x7107);
	//AI played in processExamine before the reply/room move. Empty by
	//AI default (NSDMI), so no run*/room method needs to init it.
	AnimSeq anim;
};

// Outcome of a go/take/open/close/hit/speak/operate command evaluation (the
// Room command methods and the Command dispatchers).
struct CommandResult {
	const char *message;   // message to display, nullptr = none
	//AI Dynamic message text built at runtime (e.g. the game-2 beggar's
	//AI page hint containing the magic page number, or the multi-line
	//AI room-65 prophecy); empty = none. The speak submit path checks it
	//AI after message.
	Common::String messageStr;
	//AI Voice sample to play after the message (game-2 SAY rules, V2 file
	//AI name); nullptr = none. Set only by runSpeak; initialized to
	//AI nullptr in every run* init block.
	const char *voiceFile;
	int targetRoom;        // room to move to, -1 = no move
	bool incrementTurn;    // whether the executed command increments the turn counter
	bool graphicsReload;   // whether the executed command requires a redraw (also increase graphics counter)
	bool graphicsCounter;  // whether the executed command increments the turn counter
	bool clearMessage;     // clear message window
	bool chainExamine;     // special case where the operate command chains an examine at the same cursor position
	//AI Transient animation sequence (game-2 command-handler one-shot
	//AI draws, e.g. the room-63 take phantom flicker); played at the top
	//AI of LasthalfEngine::applyPostAction, before the result's state
	//AI effects and the wrapper's redraw. Empty by default (NSDMI), so no
	//AI run* init block needs to touch it.
	AnimSeq anim;
	//AI Game-2 book page prompt (open chain lm 0xae72/0xb0bd -> out-of-line
	//AI block lm 0xb290-0xb34d): 0 = none, 1 = "open the book" prompt
	//AI (desc@DS:0x31fc), 2 = "turn to" prompt (desc@DS:0x3184). Set by
	//AI runOpen; LasthalfEngine::processOpen enters the numeric input modal
	//AI and the submit path calls Command::runOpenBookPage. runOpenBookPage
	//AI reuses value 1 as the invalid-page re-prompt signal (the original
	//AI re-prompts at lm 0xb290 with the kind-1 text regardless of the
	//AI entry prompt). Zero by default (NSDMI) and explicitly initialized
	//AI in the run* init blocks like the other scalar fields.
	int bookPagePrompt = 0;
};

// Command — static class consolidating all command dispatchers of the original game
// and their message texts. Each run* method evaluates one command at the cursor
// position for the current room (GameState::currentRoom): the global rules
// first where the original handler has them, then the current room's class
// method , then the handler's fallback.
// The room-specific rules live in the Room subclass methods (rooms.cpp);
// this class holds the global rules and the dispatchers.
class Command {
public:
	// Run commands at the given cursor position. Examine has its own
	// result struct, all others use the generic CommandResult.
	// gs is the engine's game state, room the current room (may be nullptr).
	static void runExamine(GameState &gs, Room *room, int x, int y, ExamineResult &r);
	static void runGo(GameState &gs, Room *room, int x, int y, CommandResult &r);
	static void runTake(GameState &gs, Room *room, int x, int y, CommandResult &r);
	static void runOpen(GameState &gs, Room *room, int x, int y, CommandResult &r);
	static void runClose(GameState &gs, Room *room, int x, int y, CommandResult &r);
	static void runHit(GameState &gs, Room *room, int x, int y, CommandResult &r);
	static void runOperate(GameState &gs, Room *room, int x, int y, CommandResult &r);

	// Speak command, phase 1: Click and wait for user input
	static bool speakBoundary(int x, int y, CommandResult &r);

	// Speak command, phase 2: Evaluate user input
	static void runSpeak(GameState &gs, Room *room, int x, int y, const Common::String &sentence, CommandResult &r);

	//AI Game-2 book page prompt submit (open chain out-of-line block lm
	//AI 0xb290-0xb34d): validates the entered page and applies the page
	//AI logic (dollar+riddle / page one / scribbles). Sets r.bookPagePrompt
	//AI = 1 when the page is outside 1-500 (engine re-prompts).
	static void runOpenBookPage(GameState &gs, int page, CommandResult &r);

	// ----- message texts -----
	// Fallback message when no examine entry matches ("Try repositioning the
	// cursor...").
	static const char kExamineFallback[];
	//AI Game-2 fallback (EXAM2.EXE default, desc@DS:0x3154): "Try repositioning
	//AI the arrow..." — distinct text from game 1's kExamineFallback.
	static const char kExamineFallback2[];

	//AI Game-2 map print (LASTHALF.EXE lm 0xeef8-0xf10b): the printer
	//AI dialog and the ASCII-art map printout, machine-extracted from
	//AI descs@DS:0x460e/0x464a/0x4678-0x4a00. ScummVM has no LPT1, so
	//AI the printout is shown as a full-screen view (lasthalf.cpp
	//AI renderMapPrintout).
	static const char kMapPrintQuery[];
	static const char kMapPrintPrinting[];
	static const char *const kMapPrintLines[29];
	static const char kMapPrintTrailer[];

	// messages for reading the book
	static const char *const kBookReaderPages[4];
	static const char kBookReaderPrompt[];

	// Access-code dialog for computer in room 49
	static const char kAccessCodePrompt[];
	static const char kAccessCodeDenied[];
	static const char kAccessCodeSuccessLine1[];
	static const char kAccessCodeSuccessLine2[];
	static const char kAccessCodeUpper[];
	static const char kAccessCodeLower[];

	// Go-command messages 
	static const char kGoMsgCantWalk[];
	static const char kGoMsgAlreadyOpen[];
	static const char kGoMsgReposition[];
	static const char kGoMsgBounds[];
	static const char kGoMsgExitMap[];
	//AI Game-2 go fallback messages (extracted from the LASTHALF.EXE go
	//AI handler tail lm 0xab6f-0xac4d; string descriptors @DS:0x309c/0x30e6/
	//AI 0x311e). kGoMsgExitMap2 differs from game 1's kGoMsgExitMap only in
	//AI punctuation ('!' instead of '.').
	static const char kGoMsgBounds2[];
	static const char kGoMsgFeelExits2[];
	static const char kGoMsgExitMap2[];
	//AI Game-2 take-command messages (take handler chain lm 0x7204-0x7f75;
	//AI descriptors @DS:0x2d9a/0x2ed8). The no-match fallback "You can't take
	//AI that!" is identical to game 1 (game 2 desc@DS:0x2f16) and stays an
	//AI inline literal in runTake.
	static const char kTakeMsgAlreadyHave2[];
	static const char kTakeMsgBounds2[];

	//AI Game-2 open-command texts (open handler chain lm 0xac50-0xb494;
	//AI descriptors @DS:0x3150/0x31bc/0x31fc/0x3184/0x3238/0x32d2/0x3306/
	//AI 0x3310). The no-match fallback "You can't open that!" (desc@DS:0x3348)
	//AI is identical to game 1 and stays an inline literal in runOpen.
	static const char kOpen2DoorLocked[];
	static const char kOpen2Snooping[];
	static const char kOpen2BookPromptOpen[];
	static const char kOpen2BookPromptTurn[];
	static const char kOpen2BookDollar[];
	static const char kOpen2BookPageOne[];
	static const char kOpen2BookPagePrefix[];
	static const char kOpen2BookPageSuffix[];

	// Speak sentence prompt
	static const char kSpeakPrompt[];
};

} // End of namespace Lasthalf

#endif // LASTHALF_COMMAND_H
