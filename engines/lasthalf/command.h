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
#include "common/array.h"
#include "common/str.h"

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

//AI Fills an AnimSeq from a Common::Array of frames (at most 4 frames;
//AI extras dropped). Call sites pass brace lists, which convert through
//AI Common::Array's list constructor in common/array.h.
inline void setAnimSeq(AnimSeq &a, const Common::Array<AnimFrame> &frames, int repeat = 1) {
	a.numFrames = 0;
	for (const AnimFrame &f : frames) {
		if (a.numFrames >= 4)
			break;
		a.frames[a.numFrames++] = f;
	}
	a.repeat = repeat;
}

// Outcome of a command evaluation (the Room command methods and the
//AI Command dispatchers). ExamineResult was consolidated into this struct
//AI (user request): the examine path uses the same CommandResult as all
//AI other commands, with `special` carrying the examine special cases.
struct CommandResult {
	//AI Message to display, empty = none. Single Common::String field
	//AI (consolidated from the former const char *message + messageStr
	//AI pair, user-approved): literal assignments and runtime-built text
	//AI (concatenation, String::format - e.g. the game-2 beggar's page
	//AI hint with the magic page number, the multi-line room-65 prophecy)
	//AI both work. Cost vs the old pair: one heap alloc per message
	//AI instead of an allocation-free literal pointer.
	Common::String message;
	//AI Voice sample to play after the message (game-2 SAY rules, V2 file
	//AI name); nullptr = none. Set only by runSpeak; initialized to
	//AI nullptr in every run* init block (NSDMI default as well, so a bare
	//AI CommandResult is safe to construct).
	const char *voiceFile = nullptr;
	//AI Examine special case (moved from the deleted ExamineResult struct,
	//AI user-approved consolidation): kExSpecialNone = none. Set only by the
	//AI runExamine paths (room examine overrides, LH2Logic::examineSpecial);
	//AI read by LasthalfEngine::processExamine. NSDMI default; runExamine
	//AI still initializes it explicitly like the other scalar fields.
	ExamineSpecial special = kExSpecialNone;
	int targetRoom = -1;   // room to move to, -1 = no move. Also set by the
	//AI game-2 in-game examine pre-rules (LASTHALF.EXE button-1 chain
	//AI lm 0x6e98: rooms 94/91/59 move to 95/104/66), handled in
	//AI processExamine; game 1 never sets it from examine.
	bool incrementTurn = false;    // whether the executed command increments the turn counter
	bool graphicsReload = false;   // whether the executed command requires a redraw (also increase graphics counter)
	bool graphicsCounter = false;  // whether the executed command increments the turn counter
	bool clearMessage = false;     // clear message window
	bool chainExamine = false;     // special case where the operate command chains an examine at the same cursor position
	//AI Transient animation sequence (game-2 command-handler one-shot
	//AI draws, e.g. the room-63 take phantom flicker); played at the top
	//AI of LasthalfEngine::applyPostAction, before the result's state
	//AI effects and the wrapper's redraw, and in processExamine for the
	//AI game-2 examine pre-rule one-shots (e.g. the room-59 pile flicker
	//AI lm 0x7056-0x7107). Empty by default (NSDMI), so no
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
	//AI Game-2 ring-head riddle input (operate chain lm 0xb9f5 O5 rule ->
	//AI inline dialogue lm 0xbb66-0xbc37): 0 = none, 1 = the Wall of Heads
	//AI riddle line input (the head asks "Where is the forgotten land?";
	//AI the answer is compared case-sensitively against "OUTSIDE"/"outside"
	//AI in LH2Logic::submitHeadAnswer). Set by LH2Logic::runOperate;
	//AI LasthalfEngine::processOperate enters the text input modal and the
	//AI submit path calls LH2Logic::submitHeadAnswer. Zero by default
	//AI (NSDMI) and explicitly initialized in the run* init blocks like
	//AI the other scalar fields.
	int headPrompt = 0;
	//AI Game-2 ending trigger (operate chain P1 rule, cond lm 0xc36e /
	//AI action lm 0xc3d3, room 102): MIXED DRINK on the pirate -> pirate
	//AI message + busy-wait + jump to the ending cutscene (lm 0xebaf).
	//AI Set by Room2_102::operate; LasthalfEngine::applyPostAction starts
	//AI the pre-cutscene delay (_endingTimer) when set. False by default
	//AI (NSDMI), so no run* init block needs to touch it.
	bool startEnding = false;
	//AI Game-2 blackjack trigger (room-52 GO chain sites lm 0x90e6 /
	//AI 0x914e): clicking the casino hotspots CHAINs BJ.EXE in the
	//AI original (after setting the DS:0x1954 return code, not modeled
	//AI — v1954 removal). Set by Room2_52::go;
	//AI LasthalfEngine::applyPostAction enters the minigame
	//AI (kScreenBlackjack) when set. False by default (NSDMI), so no
	//AI run* init block needs to touch it.
	bool startBlackjack = false;
	//AI Game-2 flute sound (operate chain O2 pre-rule lm 0xb8b5 and F
	//AI distract rule lm 0xc29e): the QB SOUND statement RT3E_94
	//AI bx=1000/dx=&5.0 + RT3E_95 0xffff/0xffff - a 1000 Hz PC-speaker
	//AI square wave for 5 clock ticks (~275 ms; BRUN20 handlers
	//AI disassembled, sound.cpp Sound::playTone). Set by LH2Logic::runOperate
	//AI (O2) and the room 22/25 operate overrides (F);
	//AI LasthalfEngine::processOperate plays it. False by default
	//AI (NSDMI), so no run* init block needs to touch it.
	bool fluteSound = false;
};

// Command — static class consolidating all command dispatchers of the original game
//AI and their shared message texts. Each run* method evaluates one command at the cursor
//AI position for the current room (GameState::currentRoom).
//AI Since the LH1Logic/LH2Logic cleanup (lh1logic.h/lh2logic.h) the run*
//AI methods are thin dispatchers: they initialize the result struct, run the
//AI shared global rules (examine walk, silence/boundary checks) and delegate
//AI the game-specific handler paths (global rules, room rules, fallbacks) to
//AI LH1Logic/LH2Logic after a gameID check. The room-specific rules live in
//AI the Room subclass methods (lh1rooms.cpp/lh2rooms.cpp); this class holds the
//AI shared rules, the dispatchers and the shared texts.
class Command {
public:
	// Run commands at the given cursor position. All dispatchers use the
	//AI generic CommandResult (ExamineResult consolidated into it, user
	//AI request).
	// gs is the engine's game state, room the current room (may be nullptr).
	static void runExamine(GameState &gs, Room *room, int x, int y, CommandResult &r);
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

	// ----- message texts -----
	//AI Shared texts only. Game-specific constants moved to LH1Logic
	//AI (lh1logic.h) and LH2Logic (lh2logic.h) in the LH1Logic/LH2Logic
	//AI cleanup. kGoMsgCantWalk is used by both games' room classes
	//AI (lh1rooms.cpp and lh2rooms.cpp); kSpeakPrompt is the shared speak
	//AI sentence prompt. The per-game fallbacks ("You can't take/open
	//AI that!" etc.) are identical in both games and stay inline literals
	//AI at their use sites.
	static const char kGoMsgCantWalk[];
	static const char kSpeakPrompt[];
};

} // End of namespace Lasthalf

#endif // LASTHALF_COMMAND_H
