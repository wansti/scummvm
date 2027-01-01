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

#include "lasthalf/lh2animation.h"

#include "lasthalf/lh2state.h"

//AI Timing constants moved from lasthalf.cpp with the LH2Animation
//AI extraction.
//AI Game-2 title "II" animation frame interval (LASTHALF.EXE lm 0xe0b9
//AI sub): the original busy-waits 1000 delay-loop iterations per frame
//AI at the shipped setup speed "5" (~50 ms per frame by the
//AI kAnimMsPer1000Iter calibration in lasthalf.cpp, ~20 s for all 400
//AI frames). Unlike the original, input is NOT blocked while the
//AI animation runs (user-requested deviation).
static const uint32 kTitle2AnimFrameMs = 50;
//AI Game-2 emulated original main-loop pass interval (region B, lm
//AI 0x513c-0x6491, runs every pass when idle). Calibrated estimate:
//AI ~135 BRUN20 runtime calls execute per idle pass and one runtime
//AI call costs ~15 us in DOSBox (derived from the title animation's
//AI 1000-iteration delay loop = 50 ms at setup speed 5, 3 runtime
//AI calls per iteration), giving ~2 ms per pass. The engine advances
//AI the animation state once per kLH2PassMs of elapsed wall time with
//AI catch-up, so rolls and counters run at the original's rate.
static const uint32 kLH2PassMs = 2;
//AI Hitch cap: maximum emulated passes caught up in one presented frame.
static const uint32 kMaxCatchUpPasses = 50;

namespace Lasthalf {

//AI Ctor: binds the owning LH2State, seeds the dedicated animation RNG
//AI stream like the gameplay generator (LH2State::kRndInitialSeed) and
//AI zeroes the title-anim pixel field (transient presentation state,
//AI not a game variable).
LH2Animation::LH2Animation(LH2State &gs)
	: animSeed(LH2State::kRndInitialSeed), _gs(gs) {
	memset(titleAnimPixels, 0, sizeof(titleAnimPixels));
}

//AI Dedicated animation roll - same LCG as LH2State::drawRoll but on the
//AI separate animSeed stream (see lh2animation.h): INT(rnd * n) + 1.
//AI Used by advanceFrames() for the per-frame animation rolls so the
//AI gameplay RNG (book page) stays deterministic.
int32 LH2Animation::drawAnimRoll(int32 n) {
	animSeed = (animSeed * LH2State::kRndMultiplier + LH2State::kRndIncrement) & 0xFFFFFF;
	return (int32)(((uint64)animSeed * (uint32)n) >> 24) + 1;
}

//AI Title "II" animation, one frame per call (LASTHALF.EXE lm 0xe0b9-
//AI 0xe27c). Each frame draws 4 consecutive values from the BASCOM
//AI 5.60 24-bit LCG (step-then-use, result = seed/2^24 exactly - the
//AI same generator as LH2State::drawRoll, but on the DEDICATED
//AI titleAnimSeed so the gameplay RNG stays untouched) and plots two
//AI single pixels:
//AI   roll1 -> x1 = INT(rnd*10)+300, roll2 -> y1 = INT(rnd*30)+200,
//AI   roll3 -> x2 = INT(rnd*10)+280, roll4 -> y2 = INT(rnd*30)+200;
//AI   pixel (x1,y1): color 9 when x1>308 or y1<201, else 1;
//AI   pixel (x2,y2): color 9 when x2>288 or y2<201, else 1.
//AI The original re-rolls while a value lands outside its bounds, but
//AI the INT(...)+offset formulas always land in bounds, so exactly 4
//AI draws happen per frame (live-verified). The finished pattern was
//AI validated pixel-exact against a DOSBox capture of the original.
bool LH2Animation::advanceTitleAnim() {
	if (titleAnimFrame >= kTitleAnimFrames)
		return false;

	uint32 s = titleAnimSeed;
	s = (s * LH2State::kRndMultiplier + LH2State::kRndIncrement) & 0xFFFFFF;
	int x1 = (int)(((uint64)s * 10) >> 24) + 300;
	s = (s * LH2State::kRndMultiplier + LH2State::kRndIncrement) & 0xFFFFFF;
	int y1 = (int)(((uint64)s * 30) >> 24) + 200;
	s = (s * LH2State::kRndMultiplier + LH2State::kRndIncrement) & 0xFFFFFF;
	int x2 = (int)(((uint64)s * 10) >> 24) + 280;
	s = (s * LH2State::kRndMultiplier + LH2State::kRndIncrement) & 0xFFFFFF;
	int y2 = (int)(((uint64)s * 30) >> 24) + 200;
	titleAnimSeed = s;

	byte c1 = (x1 > 308 || y1 < 201) ? 9 : 1;
	byte c2 = (x2 > 288 || y2 < 201) ? 9 : 1;
	titleAnimPixels[(y1 - kTitleAnimY0) * kTitleAnimCols
		+ (x1 - kTitleAnimX0)] = c1;
	titleAnimPixels[(y2 - kTitleAnimY0) * kTitleAnimCols
		+ (x2 - kTitleAnimX0)] = c2;

	titleAnimFrame++;
	return true;
}

//AI Game-2 per-pass main-loop animation state advance (original "region
//AI B", LASTHALF.EXE lm 0x513c-0x6491): the original runs these blocks
//AI on every main-loop pass when no input is pending (~2 ms per pass);
//AI the engine calls this once per emulated pass (wall-time catch-up in
//AI LasthalfEngine::run via passesDue). Each block mirrors its original
//AI gate; rolls use the dedicated animation RNG stream (drawAnimRoll)
//AI so gameplay RNG stays deterministic. Overlay "frames" persist across
//AI passes like the original's direct screen draws; they are cleared on
//AI room change (onRoomEnter, called from LH2Logic::enterRoom) -
//AI deviation: the original's composer redraw after each command also
//AI clears them until the next roll hit. presentationTick marks the
//AI first advance of each presented frame; multi-frame sequences advance
//AI only on those.
void LH2Animation::advanceFrames(bool presentationTick) {
	const int room = _gs.currentRoom;

	//AI Room 0 lightning (gate lm 0x51c0 -> 0x53b4-0x554e): roll
	//AI INT(RND*300)+1 -> DS:0x2b6e every pass; on roll==1 a 4-frame
	//AI burst alternates LIGHTING.PIX/LIGHTN2.PIX at (121,77) with
	//AI busy-wait delays between frames. The engine spreads the burst
	//AI over 4 ticks (lightningFrame).
	if (room == 0) {
		animVar2b6e = drawAnimRoll(300);
		if (lightningFrame == 0) {
			if (animVar2b6e == 1)
				lightningFrame = 1;
		} else if (presentationTick) {
			//AI Burst frames advance only on presented frames so each of
			//AI the 4 frames is actually shown (the original shows each
			//AI ~5 ms via its inline delay loop).
			if (++lightningFrame > 4)
				lightningFrame = 0;
		}
	}

	//AI Room 91 ghost (gate lm 0x51ce -> 0x51d6-0x53b1): frame counter
	//AI DS:0x276a cycles 1,2,3 (==3 resets to 0); direction roll
	//AI INT(RND*100)+1 -> DS:0x2b62, <5 picks a new direction DS:0x2766
	//AI (1=+x 2=-x 3=+y 4=-y, 5px steps); bounce bounds x 10..200,
	//AI y 30..120 (consts DS:0x1ed0=5, DS:0x2b66=-5, DS:0x1fd6=10,
	//AI DS:0x2392=200, DS:0x201e=30, DS:0x2b6a=120).
	if (room == 91) {
		ghostFrame = ghostFrame % 3 + 1;
		int roll = drawAnimRoll(100);
		if (roll < 5)
			ghostDir = roll;
		switch (ghostDir) {
		case 1: _gs.ghostX += 5; break;
		case 2: _gs.ghostX -= 5; break;
		case 3: _gs.ghostY += 5; break;
		case 4: _gs.ghostY -= 5; break;
		default: break;
		}
		if (_gs.ghostX < 10) _gs.ghostX += 5;
		if (_gs.ghostX > 200) _gs.ghostX -= 5;
		if (_gs.ghostY < 30) _gs.ghostY += 5;
		if (_gs.ghostY > 120) _gs.ghostY -= 5;
	}

	//AI Group-6 torch (lm 0x554e-0x55b2 entry, 0x5a9d-0x5b02 counter):
	//AI on the first pass with group6Flag==1 the original resets
	//AI DS:0x2b6e to 0 and advances group6Flag to 5; afterwards the
	//AI counter increments every pass, drawing TORCH1.PIX at (67,91)
	//AI when it hits 10, TORCH2.PIX at 20, and resetting to 9 at 30.
	if (_gs.backgroundGroup == 6 && _gs.group6Flag == 1) {
		animVar2b6e = 0;
		_gs.group6Flag = 5;
	} else if (_gs.backgroundGroup == 6 && _gs.group6Flag == 5) {
		if (++animVar2b6e == 10)
			torchFrame = 1;
		else if (animVar2b6e == 20)
			torchFrame = 2;
		else if (animVar2b6e == 30)
			animVar2b6e = 9;
	}

	//AI Room 72 sword flicker (lm 0x55b8-0x5697): roll INT(RND*20)+1 ->
	//AI DS:0x2b7a every pass; roll==1 draws SWORD1.PIX, roll==2
	//AI SWORD2.PIX at (137,71) (direct draws persist between hits).
	if (room == 72) {
		roll72 = drawAnimRoll(20);
		if (roll72 == 1)
			swordFrame = 1;
		else if (roll72 == 2)
			swordFrame = 2;
	}

	//AI Room 62 woman flicker (lm 0x56a0-0x57a6): roll INT(RND*20)+1 ->
	//AI DS:0x2b7e every pass; roll==1 draws WOMAN2.PIX at (173,76),
	//AI roll==2 WOMAN3.PIX at (235,93), both gated on womanEvent==0.
	if (room == 62) {
		roll62 = drawAnimRoll(20);
		if (_gs.womanEvent == 0) {
			//AI The original's draws accumulate on screen (opaque PSET,
			//AI no erase) until the next full redraw: roll==1 stamps the
			//AI complete woman (WOMAN2.PIX), roll==2 stamps the facial
			//AI variant (WOMAN3.PIX) on top of her head.
			if (roll62 == 1)
				womanBodyVisible = 1;
			else if (roll62 == 2)
				womanFaceVariant = 1;
		}
	}

	//AI Room 64 jail counter + eyes flash (lm 0x57ac-0x5909): counter
	//AI DS:0x2b86 += 1 per pass; ==50 draws JAIL1.PIX at (55,77), ==100
	//AI draws JAIL2.PIX and resets to 0. Eyes roll INT(RND*50)+1 ->
	//AI DS:0x2b8a; roll==1 XOR-flashes EYES.PIX at (200,100), waits,
	//AI then PSET-draws it (persists until the next full redraw).
	if (room == 64) {
		if (++room64Counter == 50)
			jailFrame = 1;
		else if (room64Counter == 100) {
			room64Counter = 0;
			jailFrame = 2;
		}
		if (drawAnimRoll(50) == 1) {
			eyesFlash = 2;
			eyesVisible = 1;
		} else if (presentationTick && eyesFlash > 0) {
			//AI Countdown only on presented frames (and only when no new
			//AI flash fired this pass), so the XOR phase (eyesFlash == 2)
			//AI renders for one presented frame before the PSET phase
			//AI (eyesFlash == 1).
			eyesFlash--;
		}
	}

	//AI Room 52 ghoul cycle (lm 0x590c-0x5a91): while room==52 && ring!=0
	//AI the original sets room52RingEvent (DS:0x2b96) to 1 every pass and
	//AI increments DS:0x2b9a; ==1 draws GHOUL1.PIX at (56,70), ==2
	//AI GHOUL2.PIX at (57,70), ==3 GHOUL3.PIX at (57,70) and resets.
	if (room == 52 && _gs.ring != 0) {
		_gs.room52RingEvent = 1;
		if (++ghoulCounter == 1)
			ghoulFrame = 1;
		else if (ghoulCounter == 2)
			ghoulFrame = 2;
		else if (ghoulCounter == 3) {
			ghoulFrame = 3;
			ghoulCounter = 0;
		}
	}

	//AI Rooms 69/101/74 flickers (torch gate lm 0x5b02-0x5b26 -> blocks
	//AI 0x5b2c-0x5d81): all three are skipped while torch==1 or torch==2
	//AI (the original jumps to lm 0x5d84); otherwise each rolls
	//AI INT(RND*10)+1 per pass and draws its overlay frames on rolls
	//AI 1/2 (room 101 also draws HAND3.PIX on roll 3 via arg block
	//AI 0x1852, lm 0x5c89-0x5ccf).
	if (_gs.torch != 1 && _gs.torch != 2) {
		if (room == 69 && _gs.sacrificeStand == 0) {
			int roll = drawAnimRoll(10);
			if (roll == 1)
				blondFrame = 1;
			else if (roll == 2)
				blondFrame = 2;
		}
		if (room == 101 && room101Flag == 0) {
			int roll = drawAnimRoll(10);
			if (roll >= 1 && roll <= 3)
				handFrame = roll;
		}
		if (room == 74 && room74Flag == 0) {
			int roll = drawAnimRoll(10);
			if (roll == 1)
				shovelFrame = 1;
			else if (roll == 2)
				shovelFrame = 2;
		}
	}
}

//AI Room-change overlay clears (moved from LH2Logic::enterRoom): the
//AI region-B overlay frames persist across passes like the original's
//AI direct screen draws and are cleared when leaving their room
//AI (deviation: the original's post-command composer redraw also clears
//AI them until the next roll hit). Called from LH2Logic::enterRoom after
//AI the room loader has updated _gs.backgroundGroup (the group-6 torch
//AI condition reads it).
void LH2Animation::onRoomEnter(int roomId) {
	if (roomId != 0)
		lightningFrame = 0;
	if (roomId != 62) {
		womanBodyVisible = 0;
		womanFaceVariant = 0;
	}
	if (roomId != 72)
		swordFrame = 0;
	if (roomId != 64) {
		jailFrame = 0;
		eyesFlash = 0;
		eyesVisible = 0;
	}
	if (roomId != 52)
		ghoulFrame = 0;
	if (roomId != 69)
		blondFrame = 1;
	if (roomId != 101)
		handFrame = 2;
	if (roomId != 74)
		shovelFrame = 0;
	if (_gs.backgroundGroup != 6)
		torchFrame = 1;
}

//AI Pass-clock catch-up (moved from the LasthalfEngine::run main loop):
//AI returns how many emulated original passes are due since the last
//AI call and advances lastPassMs accordingly, capped at
//AI kMaxCatchUpPasses per call (hitch cap).
uint32 LH2Animation::passesDue(uint32 now) {
	uint32 due = (now - lastPassMs) / kLH2PassMs;
	if (due > kMaxCatchUpPasses)
		due = kMaxCatchUpPasses;
	if (due > 0)
		lastPassMs += due * kLH2PassMs;
	return due;
}

//AI Rebase the pass clock to now (called while the main loop is blocked
//AI by a modal/input and on savegame load, so no catch-up burst fires on
//AI return).
void LH2Animation::rebasePassClock(uint32 now) {
	lastPassMs = now;
}

//AI Title frame timer poll (moved from the LasthalfEngine::run main
//AI loop): when now >= nextTitleAnimTick, schedules the next frame and
//AI advances the title animation one frame. Returns true when a frame
//AI was drawn (the engine sets _needRedraw then).
bool LH2Animation::pollTitleAnim(uint32 now) {
	if (now < nextTitleAnimTick)
		return false;
	nextTitleAnimTick = now + kTitle2AnimFrameMs;
	return advanceTitleAnim();
}

} // End of namespace Lasthalf
