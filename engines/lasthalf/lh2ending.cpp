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

#include "lasthalf/lh2ending.h"
#include "lasthalf/graphics.h"
#include "lasthalf/lasthalf.h"
#include "lasthalf/font.h"

namespace Lasthalf {

//AI Wall-clock replacements for the original's busy-wait loops
//AI (user-approved deviation, retune here if the pacing feels off vs
//AI the original). kPreDelayMs replaces the trigger busy-wait (50000
//AI iterations after the pirate message, lm 0xc3ab); kStepMs replaces
//AI the per-step cutscene delay (CPU-speed-calibrated 20000-90000
//AI iterations plus 500-iteration loops); kEndp2FrameMs paces the
//AI ENDP2 frames (the original advances them on keypresses; the engine
//AI auto-advances and lets a keypress skip ahead - documented deviation
//AI so the sequence can be watched hands-free).
static const uint32 kPreDelayMs = 3000;
static const uint32 kStepMs = 2500;
static const uint32 kEndp2FrameMs = 1800;

//AI Mode-7 cutscene emulation (see the class comment in lh2ending.h):
//AI the original renders the FIRST cutscene in 320x200 SCREEN 7 with
//AI page flipping; the engine renders into a 320x200 offscreen buffer
//AI and presents it with a uniform x1.75 scale (7/4 -> 560x350 at
//AI x=40, 40px side bars - user-chosen "uniform scale, bars").
static const int kCutW = 320;
static const int kCutH = 200;
static const int kCutDstX = 40;
static const int kCutScaleNum = 7;
static const int kCutScaleDen = 4;
//AI Mode-7 text rows are 8px apart (25 rows x 8px = 200px); the 8x8
//AI BIOS font (graphics drawText8) fills its 8-row cell exactly.
static const int kCutRowH = 8;
//AI Step-pass phase timing, modeled on the original's delay loops
//AI (lm 0xecac-0xed7c): each pass shows page 1 for the long calibrated
//AI delay loop, then two brief page-2 head flashes separated by a brief
//AI page-1 phase (the original's 500-iteration loops at lm 0xecd7/
//AI 0xed0e/0xed45, limit DS:0x1e80 = 500.0, vs loop1's CPU-calibrated
//AI 20000-90000 - the head is on screen only a small fraction of each
//AI pass, user-confirmed against the original). kStepMs stays the total
//AI pass pacing (user-approved); the three brief phases share
//AI kHeadFlashMs. Tunable like the other wall-clock replacements above.
static const uint32 kHeadFlashMs = 50;
static const uint32 kStepBgMs = kStepMs - 3 * kHeadFlashMs;

//AI ----- game-2 ending sequence -----
//AI Trigger: operate chain P1 rule (cond lm 0xc36e, action lm 0xc3d3,
//AI room 102): MIXED DRINK (selectedItem 16) on the pirate rect ->
//AI kOperate2PirateTakes + busy-wait (50000 iterations) + jmp 0xebaf.
//AI The cutscene (lm 0xebaf-0xf111) is a step machine driven by the
//AI DS:0x4094 counter (incremented +1.0 per pass at lm 0xed8e): the
//AI entry draws ROM010.PIX @(1,1), prints "You have escaped!" (row 20)
//AI and draws HEAD2.PIX @(100,30); each pass then delays (CPU-speed-
//AI calibrated 20000-90000 iterations, selected by the setup speed
//AI digit) and dispatches on the counter: step 1 "or have you?" (row
//AI 20, same LOCATE - replaces the previous line), step 2 the aunt
//AI text (row 20), step 3 the girl branches (row 21), step 4 the
//AI ENDP2 chain check (lm 0xeea9). The engine replaces the busy-waits
//AI with wall-clock timers (user-approved deviation) and auto-advances
//AI the steps; the original also reads input each pass (lm 0xeed0):
//AI empty input continues the loop, a non-empty line exits to DOS once
//AI the step is >= 4.

const char LH2Ending::kEnding2Escaped[] = "      You have escaped!";	//AI DS:0x44ec
const char LH2Ending::kEnding2OrHaveYou[] = "          or have you?  ";	//AI DS:0x451a
const char LH2Ending::kEnding2Aunt[] = "It's seems your mind is haunting you     with thoughts of your aunt...";	//AI DS:0x4536
const char LH2Ending::kEnding2WrongGirl[] = "She speaks, 'You've taken the wrong girl'";	//AI DS:0x4580
const char LH2Ending::kEnding2Proud[] = "She speaks, 'You have made me proud!    Thank you!'";	//AI DS:0x45d6

LH2Ending::GirlBranch LH2Ending::girlBranch() const {
	//AI Step-3 girl branches (lm 0xede8/0xee4a), in the original's
	//AI evaluation order: the wrong-girl chain is tested first.
	//AI girlState 1/2 = the little girl carried (BAGGIRL/BAGGIRL2
	//AI inventory sprites); girlPresent 1/2 = the volcano girl present
	//AI (GIRLSIT.PIX sprite state, 1 = pending draw, 2 = shown).
	if (_girlState == 1 || _girlState == 2)
		return kGirlBranchWrongGirl;
	if (_girlPresent == 1 || _girlPresent == 2)
		return kGirlBranchProud;
	return kGirlBranchNone;
}

void LH2Ending::trigger(uint32 now, int girlState, int girlPresent) {
	//AI Pirate trigger (operate chain P1 rule lm 0xc3d3): the original
	//AI busy-waits 50000 iterations after the message, then jumps to the
	//AI cutscene (lm 0xebaf). The engine keeps showing the game screen
	//AI with the message during the pre-delay; update() returns
	//AI kEndingActionEnterCutscene on expiry.
	_phase = kPhasePredelay;
	_step = 0;
	_endp2Frame = 0;
	_girlState = girlState;
	_girlPresent = girlPresent;
	_deadline = now + kPreDelayMs;
	//AI Page-flip state starts on page 1 when the cutscene opens.
	_page2 = false;
	_flipPhase = 0;
	_flipDeadline = now + kPreDelayMs + kStepBgMs;
}

void LH2Ending::start(uint32 now, int girlState, int girlPresent) {
	//AI Immediate cutscene entry (lm 0xebaf): ROM010.PIX @(1,1),
	//AI "You have escaped!" (row 20), HEAD2.PIX @(100,30), then the
	//AI step machine. Used by the engine's temporary F12 test hook;
	//AI the engine switches to kScreenEnding2 itself.
	_phase = kPhaseSteps;
	_step = 0;
	_endp2Frame = 0;
	_girlState = girlState;
	_girlPresent = girlPresent;
	_page2 = false;
	_flipPhase = 0;
	_flipDeadline = now + kStepBgMs;
}

void LH2Ending::reset() {
	_phase = kPhaseIdle;
	_step = 0;
	_endp2Frame = 0;
	_deadline = 0;
	_page2 = false;
	_flipPhase = 0;
	_flipDeadline = 0;
}

EndingAction LH2Ending::advanceStep(uint32 now) {
	//AI Step dispatch at the end of a pass (lm 0xed7c SCREEN 7,,1,1 +
	//AI lm 0xed8e step++ + the dispatch cases): the DS:0x4094 counter is
	//AI incremented and dispatched. Step 3 runs the girl branches
	//AI (lm 0xede8/0xee4a); step 4+ runs the ENDP2 chain check
	//AI (lm 0xeea9). The next pass begins with the long page-1 phase.
	_step++;
	_flipPhase = 0;
	_page2 = false;	//AI lm 0xed7c SCREEN 7,,1,1 (apage=1, vpage=1)
	_flipDeadline = now + kStepBgMs;
	if (_step == 3) {
		//AI Wrong girl (little girl, girlState 1/2): the original prints
		//AI the text at row 21 and jumps into the death query (lm 0xda5b:
		//AI END.V2 voice, death melody, play-again line at row 22). The
		//AI engine runs that query (kEndingActionDeathQuery) on the
		//AI cutscene screen; the step machine stops here.
		if (girlBranch() == kGirlBranchWrongGirl) {
			_phase = kPhaseDeathQuery;
			//AI The wrong-girl print went through the lm 0xee1d
			//AI SCREEN 7,,2,2 block: the death query shows page 2
			//AI statically (HEAD2 + row-21/22 lines).
			_page2 = true;
			return kEndingActionDeathQuery;
		}
		//AI Proud branch (volcano girl): lm 0xee7f SCREEN 7,,2,2 prints
		//AI the proud text to page 2 and leaves vpage=2 - the visible
		//AI page is sticky, so the next pass's LONG phase shows page 2
		//AI (head + proud text) exactly like the original.
		if (girlBranch() == kGirlBranchProud)
			_page2 = true;
	} else if (_step >= 4) {
		//AI Step-4 check (lm 0xeea9): ([0x4094]==4) AND (girlPresent==2)
		//AI -> jmp 0xf10e CHAIN ENDP2.EXE. girlPresent==2 is the SETTLED
		//AI GIRLSIT.PIX state (the pending quirk promotes 1->2 on an
		//AI inventory redraw), so the chain fires once the volcano girl
		//AI has been in the inventory long enough for a redraw; otherwise
		//AI the original enters its input loop (lm 0xeed0).
		if (chainsEndp2()) {
			_phase = kPhaseEndp2;
			_endp2Frame = 0;
			_deadline = now + kEndp2FrameMs;
			return kEndingActionNone;
		}
		_phase = kPhaseInputLoop;
		return kEndingActionNone;
	}
	return kEndingActionNone;
}

EndingAction LH2Ending::update(uint32 now) {
	//AI Mode-7 page-flip emulation: one step pass cycles the phases
	//AI long page 1 -> brief page 2 (head flash) -> brief page 1 ->
	//AI brief page 2 (head flash) -> step dispatch (lm 0xecac-0xed7c,
	//AI the original's delay loops and SCREEN blocks). The visible page
	//AI is sticky between the SCREEN statements. The wrong-girl death
	//AI query shows page 2 statically (lm 0xee1d SCREEN 7,,2,2).
	if (_phase == kPhaseSteps || _phase == kPhaseInputLoop) {
		if (now >= _flipDeadline) {
			_flipPhase++;
			if (_flipPhase > 3) {
				_flipPhase = 0;
				if (_phase == kPhaseSteps)
					return advanceStep(now);	//AI pass end: step dispatch
				_page2 = false;	//AI input loop pass end: lm 0xed7c SCREEN 7,,1,1
				_flipDeadline = now + kStepBgMs;
			} else if (_flipPhase == 1) {
				_page2 = true;	//AI lm 0xecd7 SCREEN 7,,1,2 (head flash)
				_flipDeadline = now + kHeadFlashMs;
			} else if (_flipPhase == 2) {
				_page2 = false;	//AI lm 0xed0e SCREEN 7,,2,1
				_flipDeadline = now + kHeadFlashMs;
			} else {
				_page2 = true;	//AI lm 0xed45 SCREEN 7,,1,2 (head flash)
				_flipDeadline = now + kHeadFlashMs;
			}
		}
	} else if (_phase == kPhaseDeathQuery) {
		_page2 = true;
	}
	switch (_phase) {
	case kPhasePredelay:
		if (now >= _deadline) {
			//AI Pre-delay expired: enter the cutscene (step 0 visuals)
			//AI and tell the engine to switch screens.
			_phase = kPhaseSteps;
			_step = 0;
			_page2 = false;
			_flipPhase = 0;
			_flipDeadline = now + kStepBgMs;
			return kEndingActionEnterCutscene;
		}
		break;
	case kPhaseEndp2:
		//AI ENDP2 frames (keypress-driven in the original; the engine
		//AI auto-advances and lets a keypress skip - see handleKey).
		//AI The last frame waits for a key to exit.
		if (now >= _deadline && _endp2Frame < kNumEndp2Steps - 1) {
			_endp2Frame++;
			_deadline = now + kEndp2FrameMs;
		}
		break;
	default:
		break;
	}
	return kEndingActionNone;
}

EndingAction LH2Ending::handleKey(const Common::KeyState &kbd, uint32 now) {
	switch (_phase) {
	case kPhasePredelay:
		//AI Input stays blocked during the pre-delay (the original's
		//AI busy-wait freezes input too).
		break;
	case kPhaseSteps:
		//AI A keypress skips the current delay (the original's per-pass
		//AI input read at lm 0xeed0 also just continues the loop).
		return advanceStep(now);
	case kPhaseInputLoop:
		//AI No-girl input loop (lm 0xeed0): ENTER continues the loop like
		//AI the original's empty input; any other key exits (the original
		//AI exits on a non-empty line once the step is >= 4 - engine
		//AI deviation: any non-ENTER key, no line input).
		if (kbd.keycode != Common::KEYCODE_RETURN && kbd.keycode != Common::KEYCODE_KP_ENTER)
			return kEndingActionQuit;
		break;
	case kPhaseEndp2:
		//AI A keypress advances one frame; on the last frame it exits
		//AI like ENDP2.EXE's RT3E_1.
		if (_endp2Frame >= kNumEndp2Steps - 1)
			return kEndingActionQuit;
		_endp2Frame++;
		_deadline = now + kEndp2FrameMs;
		break;
	default:
		break;
	}
	return kEndingActionNone;
}

EndingAction LH2Ending::handleClick(uint32 now) {
	//AI Mouse-click advance (user request: "a mouse click should advance
	//AI text just like a keypress"). Mirrors handleKey's advance paths
	//AI without the keycode distinctions: step delay skip, input loop
	//AI continue (click = ENTER), ENDP2 frame advance with quit on the
	//AI last frame. Pre-delay and death query ignore clicks.
	switch (_phase) {
	case kPhaseSteps:
		return advanceStep(now);
	case kPhaseInputLoop:
		break;	//AI click = ENTER: continue the loop
	case kPhaseEndp2:
		if (_endp2Frame >= kNumEndp2Steps - 1)
			return kEndingActionQuit;
		_endp2Frame++;
		_deadline = now + kEndp2FrameMs;
		break;
	default:
		break;
	}
	return kEndingActionNone;
}

void LH2Ending::render(GraphicsManager &g, const Common::String &message) const {
	//AI LOCATE row R col C maps to ((C-1)*kFontWidth, (R-1)*kLineHeight +
	//AI kFontCellTop) - the renderTitle2 calibration; print color is the
	//AI default white like the title texts.
	g.clear(0);
	if (_phase == kPhaseEndp2) {
		renderEndp2(g);
		return;
	}
	if (_phase == kPhaseSteps || _phase == kPhaseInputLoop || _phase == kPhaseDeathQuery)
		renderCutscene(g, message);
}

const char *LH2Ending::row20Line() const {
	//AI Row-20 step line selection (shared by both cutscene pages): the
	//AI original prints each step's line at the same LOCATE (row 20
	//AI col 1), so the newest replaces the previous (space-padded
	//AI equal-length strings overwrite in place; the engine redraws
	//AI from state, same visual result).
	if (_step == 1)
		return kEnding2OrHaveYou;
	if (_step >= 2)
		return kEnding2Aunt;
	return kEnding2Escaped;	//AI step 0 (entry)
}

void LH2Ending::renderCutscene(GraphicsManager &g, const Common::String &message) const {
	//AI LASTHALF.EXE cutscene (lm 0xebaf entry + step texts), rendered
	//AI as the original's SCREEN 7 (320x200) page-flip: each frame is
	//AI drawn into a 320x200 offscreen buffer and presented with a
	//AI uniform x1.75 scale (560x350 at x=40, 40px side bars).
	//AI Page 1 (lm 0xebaf SCREEN 7,,1,2 etc.): ROM010.PIX @(1,1) plus
	//AI the row-20 line - every row-20 print went to page 1 (entry at
	//AI lm 0xec4f with apage=1, step prints after the lm 0xed7c
	//AI SCREEN 7,,1,1 block). Page 2: HEAD2.PIX @(100,30) plus the
	//AI row-21/22 prints - the girl texts and death-query lines went
	//AI through the lm 0xee1d/0xee7f SCREEN 7,,2,2 blocks (apage=2).
	//AI The alternation is the original's HEAD2 flicker; the death
	//AI query shows page 2 statically (update() forces _page2).
	g.beginOffscreen(kCutW, kCutH);
	if (!_page2) {
		g.drawSprite("ROM010.PIX", 1, 1);
		g.drawText8(0, (20 - 1) * kCutRowH, row20Line(), 15);
	} else {
		g.drawSprite("HEAD2.PIX", 100, 30);

		//AI User-requested deviation ("the text should not be affected
		//AI by the flicker"): mirror the row-20 step line onto page 2 so
		//AI the text stays visible during the brief head flashes. The
		//AI original's page 2 carries no row-20 text (its text hides for
		//AI those few frames). Skipped when page 2 carries its own girl
		//AI text (proud print / death-query message) - the row-21 lines
		//AI would overlap the mirrored row-20 wrap tail.
		if (_phase != kPhaseDeathQuery && !(_step >= 3 && girlBranch() == kGirlBranchProud))
			g.drawText8(0, (20 - 1) * kCutRowH, row20Line(), 15);

		//AI Row-21 girl text (step 3+): the proud text, printed to page
		//AI 2 via the lm 0xee7f SCREEN 7,,2,2 block. The wrong-girl text
		//AI is drawn via the message below (the death query owns it).
		if (_step >= 3 && _phase != kPhaseDeathQuery && girlBranch() == kGirlBranchProud)
			g.drawText8(0, (21 - 1) * kCutRowH, kEnding2Proud, 15);

		//AI Wrong-girl death query: the engine's message holds the
		//AI wrong-girl text plus the play-again line; the original
		//AI prints them at rows 21/22 on page 2 (lm 0xee41 print +
		//AI lm 0xda5b query). Drawn ONLY in the death-query phase: on
		//AI cutscene entry the engine clears the pirate trigger message
		//AI (kEndingActionEnterCutscene), which otherwise lingered in
		//AI _message and was drawn over the row-21 proud text
		//AI (user-reported "text is drawn over other text").
		if (_phase == kPhaseDeathQuery && !message.empty()) {
			char buf[256];
			uint32 start = 0;
			int row = 21;
			for (uint32 i = 0; i <= message.size(); i++) {
				if (i == message.size() || message[i] == '\n') {
					const uint32 len = i - start;
					if (len > 0 && len < sizeof(buf)) {
						memcpy(buf, message.c_str() + start, len);
						buf[len] = '\0';
						g.drawText8(0, (row - 1) * kCutRowH, buf, 15);
					}
					start = i + 1;
					row++;
				}
			}
		}
	}
	g.endOffscreen(kCutDstX, 0, kCutScaleNum, kCutScaleDen);
}

void LH2Ending::renderEndp2(GraphicsManager &g) const {
	//AI ENDP2 cutscene (ENDP2.EXE lm 0x40-0x5d4). The original never
	//AI clears the screen between scenes: END.PIX @(10,30) stays as the
	//AI background for the whole sequence, every printed text line
	//AI persists (a new print at the same LOCATE overwrites the old one
	//AI in place - the sink text replaces "A battle begins!" at row 18
	//AI col 37), and the ship/sink/rowboat sprites draw on top (the
	//AI original erases the ship frames again via its GET/PUT-back
	//AI region restore lm 0x1aa-0x2f5, so only the current frame's
	//AI sprite is modeled here). The engine redraws this cumulative
	//AI state each frame after its per-frame clear (user-reported bug:
	//AI the background disappeared as soon as boat sprites were drawn).
	g.drawSprite("END.PIX", 10, 30);

	//AI Active text lines: every print up to the current frame, keyed
	//AI by its LOCATE (row, col) - a later print at the same LOCATE
	//AI replaces the earlier one like the original's in-place overwrite.
	struct ActiveLine {
		int row, col;
		const char *text;
		bool wrap;
	};
	ActiveLine lines[20];
	int numLines = 0;
	const Endp2Step *steps = kEndp2Steps;
	const int frame = _endp2Frame;
	for (int i = 0; i <= frame; i++) {
		if (!steps[i].text)
			continue;
		int slot = -1;
		for (int j = 0; j < numLines; j++) {
			if (lines[j].row == steps[i].textRow && lines[j].col == steps[i].textCol) {
				slot = j;
				break;
			}
		}
		if (slot < 0) {
			if (numLines >= (int)ARRAYSIZE(lines))
				continue;
			slot = numLines++;
		}
		lines[slot].row = steps[i].textRow;
		lines[slot].col = steps[i].textCol;
		lines[slot].text = steps[i].text;
		lines[slot].wrap = steps[i].wrap;
	}
	for (int j = 0; j < numLines; j++) {
		const int tx = (lines[j].col - 1) * kFontWidth;
		const int ty = (lines[j].row - 1) * kLineHeight + kFontCellTop;
		if (lines[j].wrap)
			g.drawTextWrap(tx, ty, kScreenWidth - tx, lines[j].text, 15);
		else
			g.drawText(tx, ty, lines[j].text, 15);
		//AI Mode-9 right-margin wrap: the original's console print wraps
		//AI chars past column 80 to column 1 of the next row (the row-15
		//AI line ends at column 81, so its trailing "t" appears at row 16
		//AI col 1). drawText clips at the screen edge, so the overflow
		//AI tail is drawn explicitly; every ENDP2 tail fits in 80 cols.
		if (!lines[j].wrap) {
			const int endCol = lines[j].col - 1 + (int)strlen(lines[j].text);
			if (endCol > 80) {
				const char *tail = lines[j].text + (80 - (lines[j].col - 1));
				g.drawText(0, lines[j].row * kLineHeight + kFontCellTop, tail, 15);
			}
		}
	}

	//AI Current sprite frame (last pix up to the current frame within
	//AI the current scene) drawn on top of the persistent background
	//AI and text. END.PIX itself is skipped: it is the background drawn
	//AI above, and re-drawing it here would paint its opaque pixels
	//AI (including the black corners of the round vignette) over the
	//AI paragraph text (user-reported "round background image partly
	//AI occludes the text drawn next to it").
	const int scene = steps[frame].scene;
	int first = frame;
	while (first > 0 && steps[first - 1].scene == scene)
		first--;
	const char *pixFile = nullptr;
	int pixX = 0, pixY = 0;
	for (int i = first; i <= frame; i++) {
		if (steps[i].pix) {
			pixFile = steps[i].pix;
			pixX = steps[i].x;
			pixY = steps[i].y;
		}
	}
	if (pixFile && Common::String(pixFile) != "END.PIX")
		g.drawSprite(pixFile, pixX, pixY);
}

//AI ENDP2.EXE cutscene step table (the good ending). All strings are
//AI byte-exact from the EXE's string records (descriptor addresses in
//AI the trailing comments; the record format [u16 total][u16 ds_ptr]
//AI [bytes+NUL] with descriptor = ds_ptr-4 was verified against every
//AI operand address in the disassembly). Rows/cols are the original
//AI LOCATE values; image positions are the original draw coordinates
//AI where the disassembly shows them, approximate only for the rowboat
//AI frames (the original animates them at a runtime cursor whose init
//AI consts are not yet extracted - the engine steps x to show the
//AI boat moving away).
const LH2Ending::Endp2Step LH2Ending::kEndp2Steps[] = {
	//AI Scene 1: END.PIX @(10,30) + the 12 paragraph lines at their
	//AI original rows/cols (lm 0x8d-0x1a7).
	{ 1, "END.PIX", 10, 30, "Congratulations!", 2, 30, false },	//AI DS:0x19aa / DS:0x19b6
	{ 1, nullptr, 0, 0, "It looks as though you've made it out of this", 4, 35, false },	//AI DS:0x19ca
	{ 1, nullptr, 0, 0, "horrifying nightmare as you sail away  intoi", 5, 37, false },	//AI DS:0x19fc (sic)
	{ 1, nullptr, 0, 0, "the darkness on a creepy old Ghost Ship.", 6, 38, false },	//AI DS:0x1a2c
	{ 1, nullptr, 0, 0, "Looking back, you have an eerie feeling.", 8, 41, false },	//AI DS:0x1a58
	{ 1, nullptr, 0, 0, "you are being watched?", 9, 42, false },	//AI DS:0x1a84
	{ 1, nullptr, 0, 0, "A faint shadow-like figure can  barely", 11, 42, false },	//AI DS:0x1a9e
	{ 1, nullptr, 0, 0, "be seen back on shore which appears to", 12, 42, false },	//AI DS:0x1ac8
	{ 1, nullptr, 0, 0, "be  standing  next  to  a cannon while", 13, 42, false },	//AI DS:0x1af2
	{ 1, nullptr, 0, 0, "looking  through a eye glass and shout-.", 14, 41, false },	//AI DS:0x1b1c
	{ 1, nullptr, 0, 0, "ing  'Ye pirates never leave me  Island.'t", 15, 40, false },	//AI DS:0x1b48 (sic)
	{ 1, nullptr, 0, 0, "A loud cannon is heard from the shore...", 17, 39, false },	//AI DS:0x1b76
	//AI Scene 2: the ghost ship battle (lm 0x252 loop). The original
	//AI cycles SHIP1-3 at their draw positions; the engine cycles the
	//AI three frames twice so the battle is visible.
	{ 2, "SHIP1.PIX", 171, 189, "A battle begins!", 18, 37, false },	//AI DS:0x1bce / DS:0x1c00
	{ 2, "SHIP2.PIX", 172, 187, nullptr, 0, 0, false },	//AI DS:0x1bdc
	{ 2, "SHIP3.PIX", 170, 179, nullptr, 0, 0, false },	//AI DS:0x1bea
	{ 2, "SHIP1.PIX", 171, 189, nullptr, 0, 0, false },
	{ 2, "SHIP2.PIX", 172, 187, nullptr, 0, 0, false },
	{ 2, "SHIP3.PIX", 170, 179, nullptr, 0, 0, false },
	//AI Scene 3: the sinking (lm 0x32e loop), SINK1-4 at their draw
	//AI positions.
	{ 3, "SINK1.PIX", 139, 170, "You and the ghost ship begin to sink..", 18, 37, false },	//AI DS:0x1c14 / DS:0x1c4c
	{ 3, "SINK2.PIX", 139, 170, nullptr, 0, 0, false },	//AI DS:0x1c22
	{ 3, "SINK3.PIX", 139, 170, nullptr, 0, 0, false },	//AI DS:0x1c30
	{ 3, "SINK4.PIX", 145, 194, nullptr, 0, 0, false },	//AI DS:0x1c3e
	//AI Scene 4: the rowboat (lm 0x406+). The original animates ROW1-3
	//AI at a moving cursor (y=195); the engine steps the x position
	//AI (approximate, see the table comment above).
	{ 4, "ROW1.PIX", 170, 195, "Fortunately you and the girl find a row boat.", 19, 36, false },	//AI DS:0x1c76 / DS:0x1caa
	{ 4, "ROW2.PIX", 190, 195, nullptr, 0, 0, false },	//AI DS:0x1c86
	{ 4, "ROW3.PIX", 210, 195, nullptr, 0, 0, false },	//AI DS:0x1c96
	//AI Scene 5: the final lines (lm 0x576-0x5d4). The original prints
	//AI at row 22 col 1 with newlines between; the LH3 teaser overflows
	//AI 80 columns in the original too, so it wraps here as well.
	{ 5, "ROW3.PIX", 210, 195, "You huff and puff, but are able to row to the base of a large rocky mountain", 22, 1, false },	//AI DS:0x1cf0
	{ 5, nullptr, 0, 0, "which contains a creepy looking castle high above. Will you ever ESCAPE?", 23, 1, false },	//AI DS:0x1d40
	{ 5, nullptr, 0, 0, "Find out in The Last Half of Darkness III (256 High Resolution VGA) Coming Soon!", 24, 1, true },	//AI DS:0x1d8c
};
const int LH2Ending::kNumEndp2Steps = ARRAYSIZE(kEndp2Steps);

} // End of namespace Lasthalf
