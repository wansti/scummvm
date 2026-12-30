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
	_deadline = now + kStepMs;
}

void LH2Ending::reset() {
	_phase = kPhaseIdle;
	_step = 0;
	_endp2Frame = 0;
	_deadline = 0;
}

EndingAction LH2Ending::advanceStep(uint32 now) {
	//AI One pass of the original's step machine (lm 0xed8e-0xeea9): the
	//AI DS:0x4094 counter is incremented and dispatched. Step 3 runs the
	//AI girl branches (lm 0xede8/0xee4a); step 4+ runs the ENDP2 chain
	//AI check (lm 0xeea9). Sets the next deadline itself.
	_step++;
	if (_step == 3) {
		//AI Wrong girl (little girl, girlState 1/2): the original prints
		//AI the text at row 21 and jumps into the death query (lm 0xda5b:
		//AI END.V2 voice, death melody, play-again line at row 22). The
		//AI engine runs that query (kEndingActionDeathQuery) on the
		//AI cutscene screen; the step machine stops here.
		if (girlBranch() == kGirlBranchWrongGirl) {
			_phase = kPhaseDeathQuery;
			return kEndingActionDeathQuery;
		}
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
	_deadline = now + kStepMs;
	return kEndingActionNone;
}

EndingAction LH2Ending::update(uint32 now) {
	switch (_phase) {
	case kPhasePredelay:
		if (now >= _deadline) {
			//AI Pre-delay expired: enter the cutscene (step 0 visuals)
			//AI and tell the engine to switch screens.
			_phase = kPhaseSteps;
			_step = 0;
			_deadline = now + kStepMs;
			return kEndingActionEnterCutscene;
		}
		break;
	case kPhaseSteps:
		if (now >= _deadline)
			return advanceStep(now);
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

void LH2Ending::renderCutscene(GraphicsManager &g, const Common::String &message) const {
	//AI LASTHALF.EXE cutscene (lm 0xebaf entry + step texts). Redrawn
	//AI from the step state each frame (the engine redraw model).
	g.drawSprite("ROM010.PIX", 1, 1);
	g.drawSprite("HEAD2.PIX", 100, 30);

	//AI Row-20 line: the original prints each step's line at the same
	//AI LOCATE (row 20 col 1), so the newest replaces the previous.
	const char *line20 = kEnding2Escaped;	//AI step 0 (entry)
	if (_step == 1)
		line20 = kEnding2OrHaveYou;
	else if (_step >= 2)
		line20 = kEnding2Aunt;
	g.drawText(0, (20 - 1) * kLineHeight + kFontCellTop, line20, 15);

	//AI Row-21 girl text (step 3+): the proud text. The wrong-girl text
	//AI is drawn via the message overlay below (the death query owns it).
	if (_step >= 3 && _phase != kPhaseDeathQuery && girlBranch() == kGirlBranchProud)
		g.drawText(0, (21 - 1) * kLineHeight + kFontCellTop, kEnding2Proud, 15);

	//AI Wrong-girl death query: the engine's message holds the
	//AI wrong-girl text plus the play-again line; the original prints
	//AI them at rows 21/22 on this screen.
	if (!message.empty())
		g.drawTextWrap(0, (21 - 1) * kLineHeight + kFontCellTop, kScreenWidth, message, 15);
}

void LH2Ending::renderEndp2(GraphicsManager &g) const {
	//AI ENDP2 cutscene: draw the current scene of the step table. Within
	//AI a scene the last pix up to the current frame wins and all text
	//AI lines up to the current frame accumulate (the original prints
	//AI line-by-line with newlines).
	const Endp2Step *steps = kEndp2Steps;
	const int frame = _endp2Frame;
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
	if (pixFile)
		g.drawSprite(pixFile, pixX, pixY);
	for (int i = first; i <= frame; i++) {
		if (!steps[i].text)
			continue;
		const int tx = (steps[i].textCol - 1) * kFontWidth;
		const int ty = (steps[i].textRow - 1) * kLineHeight + kFontCellTop;
		if (steps[i].wrap)
			g.drawTextWrap(tx, ty, kScreenWidth - tx, steps[i].text, 15);
		else
			g.drawText(tx, ty, steps[i].text, 15);
	}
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
