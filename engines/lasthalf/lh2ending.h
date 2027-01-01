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

#ifndef LASTHALF_LH2ENDING_H
#define LASTHALF_LH2ENDING_H

#include "common/scummsys.h"
#include "common/keyboard.h"
#include "common/str.h"

namespace Lasthalf {

class GraphicsManager;

//AI Actions the ending returns to the engine. Screen switches, the
//AI death query (message + Y/N + restart machinery) and quitting stay
//AI engine-owned; the ending class only decides WHEN they happen.
enum EndingAction {
	kEndingActionNone = 0,
	kEndingActionEnterCutscene,	//AI predelay expired -> show kScreenEnding2
	kEndingActionDeathQuery,	//AI wrong girl -> engine runs the death query
	kEndingActionQuit		//AI input loop / ENDP2 end -> leave the game
};

//AI LH2Ending — the game-2 ending sequence as a self-contained class
//AI (LASTHALF.EXE lm 0xc3ab trigger, lm 0xebaf-0xf111 cutscene step
//AI machine, lm 0xf10e ENDP2.EXE chain). The engine only triggers it,
//AI pumps update()/handleKey() and applies the returned actions; all
//AI ending state, timers, logic, texts and the ENDP2 step table live
//AI here (moved out of LH2Logic so the logic class stays untangled
//AI from the ending).
//AI
//AI The class owns the wall-clock timers replacing the original's
//AI busy-wait loops (user-approved deviation) and models the original's
//AI DS:0x4094 step counter. The girl state is passed in at trigger()/
//AI start() and snapshotted: the original reads girlState/girlPresent
//AI during the cutscene, but no gameplay (and no inventory redraw that
//AI could promote the pending girlPresent 1->2) happens while the
//AI cutscene runs, so the values cannot change in between.
//AI
//AI Mode-7 emulation (BRUN20.EXE runtime decoded: RT3E fn 89/90/91 are
//AI SCREEN-statement arg appends + execute, not sounds): the original
//AI cutscene runs in 320x200 mode 7 with EGA page flipping. Each step
//AI pass (lm 0xecac-0xeed0) shows page 1 (ROM010.PIX @(1,1) - 318 of
//AI 320px wide, the "background across the whole screen" - plus the
//AI row-20 text) for the long calibrated delay loop, then two brief
//AI HEAD2.PIX @(100,30) flashes on page 2 (black) separated by a brief
//AI page-1 phase (the 500-iteration loops at lm 0xecd7/0xed0e/0xed45;
//AI loop1 uses the big CPU-calibrated constant, so the head is on
//AI screen only a small fraction of each pass - user-confirmed against
//AI the original). The visible page is sticky between the SCREEN
//AI statements, so the step-3 proud branch (SCREEN 7,,2,2, lm 0xee7f)
//AI leaves page 2 shown into the next pass's long phase. Page 2 also
//AI carries the row-21/22 prints (girl texts, death-query lines). The
//AI engine renders each frame into a 320x200 offscreen buffer (8x8 BIOS
//AI font for the 8px text rows) and presents it with a uniform x1.75
//AI scale (560x350 at x=40, 40px side bars - user-chosen). The
//AI wrong-girl death query shows page 2 statically (the original's
//AI query runs with vpage=2). ENDP2.EXE runs in mode 9 (640x350,
//AI proven by sprite y-coords up to 209) and renders natively.
//AI
//AI Phases: predelay (pirate message still on the game screen) ->
//AI steps (cutscene auto-advances, keypress skips) -> input loop
//AI (no girl: ENTER continues, other key quits) or ENDP2 frames
//AI (volcano girl with settled girlPresent==2) or death query
//AI (little girl: engine-owned Y/N query on the cutscene screen).
class LH2Ending {
public:
	//AI True while any ending phase runs (predelay included) - the
	//AI engine uses this to block game input, clicks and saving.
	bool active() const { return _phase != kPhaseIdle; }

	//AI Pirate trigger (operate P1 rule): start the pre-delay; update()
	//AI returns kEndingActionEnterCutscene when it expires. girlState/
	//AI girlPresent are the LH2State values snapshotted for the whole
	//AI sequence (see the class comment).
	void trigger(uint32 now, int girlState, int girlPresent);
	//AI Immediate cutscene start (the engine's temporary F12 test hook),
	//AI with the same girl-state snapshot.
	void start(uint32 now, int girlState, int girlPresent);

	//AI Per-frame timer advance; returns an action for the engine.
	EndingAction update(uint32 now);
	//AI Keypress while active; returns an action for the engine.
	EndingAction handleKey(const Common::KeyState &kbd, uint32 now);
	//AI Mouse click while active (user request: a click advances the
	//AI text like a keypress). Maps per phase: step delay skip, input
	//AI loop continue (like ENTER), ENDP2 frame advance (quit on the
	//AI last frame). The pre-delay and the wrong-girl death query
	//AI ignore clicks (the Y/N query stays keyboard-only).
	EndingAction handleClick(uint32 now);

	//AI Render the current frame. message is the engine's death-query
	//AI message (wrong-girl text + play-again line); empty = none.
	void render(GraphicsManager &g, const Common::String &message) const;

	//AI Back to idle (new game, savegame load).
	void reset();

	//AI Cutscene texts, byte-exact from the original DS images (descriptor
	//AI addresses in the definitions in lh2ending.cpp). The row-20 lines
	//AI share one LOCATE and replace each other; the girl texts print at
	//AI row 21. kEnding2WrongGirl is also used by the engine's
	//AI applyEnding2Action for the death query.
	static const char kEnding2Escaped[];
	static const char kEnding2OrHaveYou[];
	static const char kEnding2Aunt[];
	static const char kEnding2WrongGirl[];
	static const char kEnding2Proud[];

	//AI One step of the ENDP2.EXE cutscene (the good ending, chained at
	//AI lm 0xf10e). scene: a new scene id clears the screen; within a
	//AI scene the last pix up to the current frame wins and text lines
	//AI accumulate. textRow/textCol are the original LOCATE row/col
	//AI (0 = no text); wrap prints the line with drawTextWrap across the
	//AI screen width (the original's 80-column wrap).
	struct Endp2Step {
		int scene;
		const char *pix;
		int x, y;
		const char *text;
		int textRow, textCol;
		bool wrap;
	};
	static const Endp2Step kEndp2Steps[];
	static const int kNumEndp2Steps;

private:
	//AI Phase ids (engine-visible only through active()/actions).
	enum Phase {
		kPhaseIdle = 0,
		kPhasePredelay,
		kPhaseSteps,
		kPhaseInputLoop,
		kPhaseEndp2,
		kPhaseDeathQuery
	};
	//AI Step-3 girl branch (lm 0xede8/0xee4a), in the original's
	//AI evaluation order: the wrong-girl chain is tested first.
	enum GirlBranch {
		kGirlBranchNone = 0,	//AI no girl -> step-4 input loop (bad ending)
		kGirlBranchWrongGirl,	//AI girlState 1/2 (little girl) -> death query
		kGirlBranchProud	//AI girlPresent 1/2 (volcano girl) -> proud text
	};
	GirlBranch girlBranch() const;
	//AI Step-4 chain condition (lm 0xeea9): girlPresent == 2 (the settled
	//AI GIRLSIT.PIX state) -> CHAIN ENDP2.EXE (the good ending cutscene).
	bool chainsEndp2() const { return _girlPresent == 2; }

	//AI Advance the cutscene step machine by one step (shared by the
	//AI timer path and the keypress-skip path); sets the next deadline.
	//AI Returns kEndingActionDeathQuery when the wrong-girl branch fired,
	//AI kEndingActionNone otherwise.
	EndingAction advanceStep(uint32 now);
	//AI The current row-20 step line (entry/escaped, step 1 or-have-you,
	//AI step 2+ aunt) - shared by both cutscene pages.
	const char *row20Line() const;
	//AI Draw the LASTHALF.EXE cutscene (phases steps/input loop/death query).
	void renderCutscene(GraphicsManager &g, const Common::String &message) const;
	//AI Draw the ENDP2 frame scene (phase endp2).
	void renderEndp2(GraphicsManager &g) const;

	Phase _phase = kPhaseIdle;
	int _step = 0;		//AI model of the DS:0x4094 step counter
	int _endp2Frame = 0;	//AI index into kEndp2Steps
	uint32 _deadline = 0;	//AI wall-clock deadline of the current phase/frame
	int _girlState = 0;	//AI snapshotted at trigger()/start()
	int _girlPresent = 0;	//AI snapshotted at trigger()/start()
	//AI Mode-7 page-flip emulation (see the class comment): one step pass
	//AI cycles _flipPhase 0..3 - long page-1 phase (the calibrated delay
	//AI loop), brief page-2 head flash, brief page-1 phase, brief page-2
	//AI head flash - then the step dispatch (lm 0xed7c) resets to phase 0.
	//AI The visible page is sticky between the SCREEN statements, so
	//AI _page2 only changes at the phase boundaries and the step-3 branch
	//AI SCREEN 7,,2,2 blocks. _flipDeadline = deadline of the current phase.
	bool _page2 = false;
	int _flipPhase = 0;
	uint32 _flipDeadline = 0;
};

} // End of namespace Lasthalf

#endif // LASTHALF_LH2ENDING_H
