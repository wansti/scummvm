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

#ifndef LASTHALF_LH2ANIMATION_H
#define LASTHALF_LH2ANIMATION_H

#include "common/scummsys.h"

namespace Lasthalf {

class LH2State;

//AI LH2Animation - the game-2 animation system of "The Last Half of
//AI Darkness II", extracted from LH2State/LH2Logic so the transient
//AI presentation state lives in one self-contained class instead of
//AI being scattered through the gamestate and the logic helper.
//AI
//AI Owned as a member of LH2State (lh2state.h, access via
//AI _gs2->anim.<field> in the rooms and _lh2State.anim.<method>() in
//AI the engine); holds a class-wide reference back to that state for
//AI the handful of gameplay vars the animation blocks read/write
//AI (currentRoom, backgroundGroup, group6Flag, torch, ring, womanEvent,
//AI sacrificeStand, ghostX/ghostY, room52RingEvent) - same design rule
//AI as LH2Logic: pure apart from the class-wide state reference.
//AI
//AI Contents:
//AI - the title screen "II" animation state (LASTHALF.EXE lm 0xe0b9)
//AI - the per-frame main-loop animation state (original "region B",
//AI   LASTHALF.EXE lm 0x513c-0x6491) with its dedicated RNG stream
//AI - the variant rolls roll62/roll72 (DS:0x2b7e/0x2b7a)
//AI - the animation timers (pass clock, title frame timer) moved out
//AI   of LasthalfEngine
//AI
//AI Serialization policy (unchanged by the extraction): NONE of this
//AI state is in the reset()/saveLoad() tables - it is transient
//AI presentation state that re-establishes itself within a few
//AI animation passes. roll62/roll72 were removed from the save table
//AI with this extraction (they are written and read inline within
//AI advanceFrames every pass, so serialization was pointless). The
//AI original's death restart does not reset DS:0x2b7e/0x2b7a either,
//AI but they are deliberately not in LH2DeathPreserved either (user
//AI request: re-rolled every pass, so preserving them across deaths
//AI has no visible effect). kSaveVersion bump still pending
//AI per user instruction.
class LH2Animation {
public:
	//AI Bound to the owning LH2State at construction (LH2State's ctor
	//AI init list passes *this).
	explicit LH2Animation(LH2State &gs);

	//AI ----- Title screen "II" animation (transient presentation state,
	//AI not a game variable) -----
	//AI Machine-decoded from LASTHALF.EXE lm 0xe0b9 (sub called once at
	//AI lm 0x8ec, after the title text and sound, before the input
	//AI loop): 400 frames, each drawing 4 consecutive values from the
	//AI BASCOM 5.60 24-bit LCG (same constants as LH2State::drawRoll)
	//AI and plotting two single pixels below the title logo - the
	//AI animated "II":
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
	//AI the frozen 0x00810045 the book page draws from
	//AI (LH2State::kRndInitialSeed). The engine runs the animation on
	//AI this SEPARATE seed so the gameplay RNG (book page 237) stays
	//AI deterministic no matter when the user leaves the title screen.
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
	//AI original's direct screen plots. Zeroed in the ctor.
	byte titleAnimPixels[kTitleAnimCols * kTitleAnimRows];

	//AI ----- Per-frame main-loop animation state (original "region B",
	//AI LASTHALF.EXE lm 0x513c-0x6491) -----
	//AI Transient presentation state advanced once per animation pass by
	//AI advanceFrames() while in game and idle; deliberately NOT in the
	//AI reset()/saveLoad() tables (same policy as the title anim above).
	//AI Fields modeling original DS vars note their addresses;
	//AI engine-side helpers are marked.
	//AI Dedicated animation RNG stream: the original's per-frame rolls
	//AI share the gameplay RND generator, which would make the book page
	//AI depend on idle time; the engine rolls animations from this
	//AI separate stream (seeded like the gameplay generator at game
	//AI start) to keep gameplay RNG deterministic. Initialized in the
	//AI ctor from LH2State::kRndInitialSeed.
	uint32 animSeed;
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

	//AI ----- Variant rolls (moved out of LH2State with the extraction;
	//AI no longer serialized - see the class comment) -----
	//AI DS:0x2b7e - room-62 variant roll. The original main loop rolls
	//AI INT(RND(1)*20)+1 into this var on every pass while room==62 (lm
	//AI 0x56a8-0x56c4) and draws WOMAN2.PIX @(173,76) on roll==1 resp.
	//AI WOMAN3.PIX @(235,93) on roll==2 (both also requiring womanEvent==0,
	//AI lm 0x56cb-0x572a / 0x5733-0x57a3) - a per-frame flicker apparition.
	//AI Rolled every emulated pass via drawAnimRoll(20) in
	//AI advanceFrames(); the drawn overlays (womanBodyVisible/
	//AI womanFaceVariant above) persist between hits like the original's
	//AI direct draws. Written and read inline within advanceFrames only.
	int32 roll62 = 0;
	//AI DS:0x2b7a - room-72 variant roll, same mechanism (roll lm
	//AI 0x55b8-0x55dc): roll==1 draws buffer-A SWORD1.PIX @(137,71),
	//AI roll==2 draws buffer-B SWORD2.PIX @(137,71) (lm 0x55f6-0x5615 /
	//AI 0x5635-0x5697). Rolled every animation pass via drawAnimRoll(20)
	//AI in advanceFrames(); swordFrame (above) persists. Written and read
	//AI inline within advanceFrames only.
	int32 roll72 = 0;

	//AI ----- Animation timers (moved out of LasthalfEngine) -----
	//AI Title "II" frame timer: ms timestamp of the next title frame.
	uint32 nextTitleAnimTick = 0;
	//AI In-game animation pass baseline: ms timestamp of the last
	//AI emulated original pass; passesDue() advances advanceFrames()
	//AI once per kLH2PassMs of elapsed wall time (with catch-up),
	//AI following the original's ~2 ms main-loop pass.
	uint32 lastPassMs = 0;

	//AI Dedicated animation roll - same LCG as LH2State::drawRoll but on
	//AI the separate animSeed stream: INT(rnd * n) + 1. Used by
	//AI advanceFrames() for the per-frame animation rolls so the
	//AI gameplay RNG (book page) stays deterministic.
	int32 drawAnimRoll(int32 n);
	//AI Title "II" animation frame (LASTHALF.EXE lm 0xe0b9 sub):
	//AI advances the animation by one frame (4 LCG draws, 2 pixel
	//AI writes into titleAnimPixels). Returns true when a frame was
	//AI drawn, false once all 400 frames are done.
	bool advanceTitleAnim();
	//AI Game-2 per-frame main-loop animation state advance (original
	//AI "region B", LASTHALF.EXE lm 0x513c-0x6491): room-0 lightning,
	//AI room-91 ghost, group-6 torch flicker, room-72 sword, room-62
	//AI woman, room-64 jail+eyes, room-52 ghoul, rooms 69/101/74
	//AI flickers. Called from the engine main loop while in game and
	//AI idle, once per emulated original pass; rolls use the dedicated
	//AI animation RNG stream (drawAnimRoll) so gameplay RNG stays
	//AI deterministic. presentationTick is true for the first advance
	//AI of each presented frame - the multi-frame sequences (lightning
	//AI burst, eyes flash) advance only on those so every frame is
	//AI shown.
	void advanceFrames(bool presentationTick);
	//AI Room-change overlay clears (moved from LH2Logic::enterRoom): the
	//AI region-B overlay frames persist across passes like the original's
	//AI direct screen draws and are cleared when leaving their room
	//AI (deviation: the original's post-command composer redraw also
	//AI clears them until the next roll hit). Reads _gs.backgroundGroup
	//AI for the group-6 torch condition, so it must be called after the
	//AI room loader has updated that var.
	void onRoomEnter(int roomId);
	//AI Pass-clock catch-up (moved from the LasthalfEngine::run main
	//AI loop): returns how many emulated original passes are due since
	//AI the last call and advances lastPassMs accordingly, capped at
	//AI kMaxCatchUpPasses per call (hitch cap).
	uint32 passesDue(uint32 now);
	//AI Rebase the pass clock to now (called while the main loop is
	//AI blocked by a modal/input and on savegame load, so no catch-up
	//AI burst fires on return).
	void rebasePassClock(uint32 now);
	//AI Title frame timer poll (moved from the LasthalfEngine::run main
	//AI loop): when now >= nextTitleAnimTick, schedules the next frame
	//AI and advances the title animation one frame. Returns true when a
	//AI frame was drawn (the engine sets _needRedraw then).
	bool pollTitleAnim(uint32 now);

private:
	//AI The class-wide reference to the owning game-2 state (see the
	//AI class comment).
	LH2State &_gs;
};

} // End of namespace Lasthalf

#endif // LASTHALF_LH2ANIMATION_H
