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

#ifndef LASTHALF_LH2LOGIC_H
#define LASTHALF_LH2LOGIC_H

#include "common/str.h"
#include "common/rect.h"

#include "lasthalf/command.h"
#include "lasthalf/lh2state.h"
//AI BlackjackGame is owned as a member (blackjack wire-in): the
//AI engine's persistent _lh2Logic instance drives the minigame
//AI session; the stack-constructed copies in Command::run* also
//AI construct one (trivial cost, never used — see the member
//AI comment below).
#include "lasthalf/blackjack.h"

namespace Lasthalf {

class Room;

//AI LH2Logic — all game-2-specific game logic of "The Last Half of
//AI Darkness II" (gameID 2), collected in one place so command.cpp and
//AI lasthalf.cpp stay generic. Introduced in the LH1Logic/LH2Logic
//AI architectural cleanup: the game-2 handler chains (speak lm
//AI 0xcf81-0xd641, open lm 0xac50-0xb494, go/take fallbacks), the game-2
//AI room-entry/new-game/post-action state logic and all game-2 string
//AI constants live here instead of being scattered through command.cpp
//AI and lasthalf.cpp.
//AI
//AI Design rule: member functions are pure apart from the class-wide
//AI LH2State reference below — they read/write _gs and their result
//AI structs, and take everything else (cursor position, room, sentence)
//AI as parameters. No engine, graphics or sound access: where the
//AI original couples logic to presentation (e.g. the room-3 GIRL.V2
//AI voice on room entry), the function returns the voice file name and
//AI the engine plays it.
class LH2Logic {
public:
	//AI The class-wide reference to the game-2 state (see the class
	//AI comment). Bound at construction; Command::run* stack-construct
	//AI the class after their gameID check, LasthalfEngine holds a
	//AI member bound to its _lh2State.
	explicit LH2Logic(LH2State &gs) : _gs(gs), _blackjack(gs) {}

	//AI ----- command handlers (dispatched from Command::run*) -----
	//AI Each mirrors the corresponding original handler chain; the
	//AI Command::run* dispatchers stay generic and delegate here after
	//AI their gameID check.
	void runGo(Room *room, int x, int y, CommandResult &r);
	void runTake(Room *room, int x, int y, CommandResult &r);
	void runOpen(Room *room, int x, int y, CommandResult &r);
	void runClose(Room *room, int x, int y, CommandResult &r);
	void runSpeak(const Common::String &sentence, CommandResult &r);
	void runOperate(Room *room, int x, int y, CommandResult &r);
	//AI Ring-head riddle submit (operate chain O5 rule lm 0xb9f5 -> inline
	//AI dialogue lm 0xbb66-0xbc37): compares the entered line
	//AI case-sensitively against exactly "OUTSIDE"/"outside" (RT3F_98
	//AI compares lm 0xbba1-0xbbbc; any other casing fails). Correct ->
	//AI message + room 76 + turn increment (jmp 0xafc); wrong -> message +
	//AI turn increment, no room change. NEITHER path clears selectedItem
	//AI (original quirk - the dialogue jumps straight to the post-command
	//AI hub). Sets r.headPrompt = 0 (modal exit signal).
	void submitHeadAnswer(const Common::String &answer, CommandResult &r);
	//AI Book page prompt submit (open chain out-of-line block lm
	//AI 0xb290-0xb34d). Sets r.bookPagePrompt = 1 when the page is
	//AI outside 1-500 (the engine re-prompts).
	void runOpenBookPage(int page, CommandResult &r);
	//AI Game-2 examine specials (map print dialog check, moved from
	//AI Command::runExamine). Returns true when a special was set.
	bool examineSpecial(int x, int y, ExamineResult &r);

	//AI ----- engine helpers (dispatched from LasthalfEngine) -----
	//AI Game-2 unlit-torch dark view (original room-draw routine lm
	//AI 0x31a1-0x31f1): true while the torch var (DS:0x197c) is 1 or 2
	//AI outside the lit rooms (backgroundGroup==6 wall-torch passages,
	//AI rooms 0/22/25). The engine skips the room picture draw then.
	bool isViewDark() const;
	//AI Game-2 auto-relight (original room-draw routine lm 0x3118-0x3152,
	//AI immediately before the dark guard lm 0x3155): in rooms above 49
	//AI (50+ — island, passages, room 200s) an unlit torch (DS:0x197c at
	//AI 1 or 2) is relit to 3 (pending lit) on every room draw, so the
	//AI unlit-torch dark mechanic only exists in rooms 0-49. Called from
	//AI renderGameScreen before the isViewDark() query.
	void autoTorchRelight();
	//AI Game-2 unlit-torch exit-marker hover test (original main-loop
	//AI hover chain: torch gate lm 0x5b02-0x5b23, 12 rules lm
	//AI 0x5d84-0x6364). Static — takes the state explicitly so
	//AI Room::drawExitGlyphs (which holds only the state pointer) can
	//AI call it. True when the glyph rect contains a rule's marker
	//AI position, the rule's room/group condition holds and the state
	//AI cursor is inside the rule's hover box.
	static bool exitGlyphHovered(const LH2State &gs, const Common::Rect &glyph);
	//AI Game-2 room-entry state logic (moved from
	//AI LasthalfEngine::enterRoom). Returns the voice file to play
	//AI ("GIRL.V2", "GIRL2.V2" or the group-5 scream roll result) or
	//AI nullptr; the engine does the sound playback.
	const char *enterRoom(int roomId);
	//AI New-game init (moved from LasthalfEngine::startNewGame): draws
	//AI the magic book page number.
	void newGame();
	//AI The title "II" animation (advanceTitleAnim) and the per-frame
	//AI main-loop animation advance (advanceFrames) moved to LH2Animation
	//AI (lh2animation.h) with the animation extraction; the engine main
	//AI loop drives them via _lh2State.anim. enterRoom() delegates the
	//AI region-B overlay clears to LH2Animation::onRoomEnter().
	//AI Post-command tail (moved from LasthalfEngine::applyPostAction's
	//AI game-2 branch): turn-counter increments plus the group-5 scream
	//AI roll on graphicsReload passes. Returns the voice file to play
	//AI or nullptr; the animation playback (playAnim) and the sound
	//AI playback stay in the engine (graphics/sound access).
	const char *postAction(const CommandResult &r);
	//AI Book page prompt submit (moved from LasthalfEngine::
	//AI submitBookPage): parses the entered digits and runs the page
	//AI logic. Invalid pages signal via r.bookPagePrompt.
	void submitBookPage(const Common::String &code, CommandResult &r);
	//AI Prompt text for the book page modal (1 = "open the book"
	//AI desc@DS:0x31fc, 2 = "turn to" desc@DS:0x3184; any other value
	//AI yields the kind-1 text, matching the original's re-prompt quirk).
	const char *bookPagePromptText(int kind) const;
	//AI Map print query state (moved from LasthalfEngine): the original
	//AI asks the printer question on every map click; per user request
	//AI the question appears only until the first Y.
	bool mapPrintQueryNeeded() const;
	void confirmMapPrint();

	//AI ----- blackjack minigame (BJ.EXE, wire-in) -----
	//AI The minigame object. ONLY the engine's persistent _lh2Logic
	//AI member's copy is ever driven — Command::run* stack-construct
	//AI LH2Logic per dispatch (after their gameID check), and those
	//AI copies carry their own unused _blackjack (trivial construction
	//AI cost; all session state lives in the engine member's copy).
	BlackjackGame &blackjack() { return _blackjack; }
	//AI Enter the minigame from the room-52 GO chain sites (lm
	//AI 0x90e6/0x914e): the original sets the DS:0x1954 return code
	//AI (not modeled — v1954 removal) and CHAINs 'BJ.EXE' with an EMPTY
	//AI chain string
	//AI (DS:0x1980 len=0 in the live DS; no writes to it exist in
	//AI LASTHALF), so BJ's house-code compares never match and the
	//AI bankroll stays untouched — enterSession(0) mirrors that.
	//AI May chain back immediately (no money / house broke / session
	//AI already won): the engine checks active() after the call.
	void enterBlackjack();
	//AI Bet submit (engine keeps the modal state, like
	//AI submitBookPage): parses the typed digits and submits the bet.
	void submitBlackjackBet(const Common::String &code);

	//AI ----- game-2 string constants (moved from Command) -----
	//AI Byte-exact from the original DS images; descriptor addresses in
	//AI the trailing comments of the definitions in lh2logic.cpp.
	static const char kExamineFallback2[];
	static const char kGoMsgBounds2[];
	static const char kGoMsgFeelExits2[];
	static const char kGoMsgExitMap2[];
	static const char kTakeMsgAlreadyHave2[];
	static const char kTakeMsgBounds2[];
	static const char kOpen2DoorLocked[];
	static const char kOpen2Snooping[];
	static const char kOpen2BookPromptOpen[];
	static const char kOpen2BookPromptTurn[];
	static const char kOpen2BookDollar[];
	static const char kOpen2BookPageOne[];
	static const char kOpen2BookPagePrefix[];
	static const char kOpen2BookPageSuffix[];
	static const char kClose2LidWontFit[];
	static const char kClose2Fallback[];
	//AI Operate-chain texts used by the Room2_* operate() overrides in
	//AI lh2rooms.cpp (the room-gated rules moved out of runOperate into
	//AI the room classes, like game 1). Defined in lh2logic.cpp with the
	//AI other operate texts; descriptor addresses in the trailing comments
	//AI there.
	static const char kOperate2DoorUnlocked[];
	static const char kOperate2NeedItMore[];
	static const char kOperate2HeadLine1[];
	static const char kOperate2HeadLine2[];
	static const char kOperate2HeadLine3[];
	static const char kOperate2Trap[];
	static const char kOperate2Ghouls1[];
	static const char kOperate2Ghouls2[];
	static const char kOperate2Staked[];
	static const char kOperate2Distract[];
	static const char kOperate2PirateTakes[];
	static const char kOperate2PirateReject[];
	static const char kMapPrintQuery[];
	static const char kMapPrintPrinting[];
	static const char *const kMapPrintLines[29];
	static const char kMapPrintTrailer[];

private:
	//AI Operate-chain helpers, factored out of runOperate (see
	//AI lh2logic.cpp): selection block action and tail dispatcher.
	void operate2Select(LH2State &gs, CommandResult &r, int id, int nameIdx);
	void operate2Tail(LH2State &gs, CommandResult &r);
	//AI Group-5 composer scream roll (SCREAM.V2/SOUNDS.V2), shared by
	//AI enterRoom (room-entry loader pass) and postAction (redraw
	//AI passes). See lh2logic.cpp.
	const char *screamRoll();

	LH2State &_gs;
	//AI Declared after _gs so the ctor init list order (_gs, then
	//AI _blackjack) matches the declaration order. See the accessor
	//AI comment above for the ownership model.
	BlackjackGame _blackjack;
};

} // End of namespace Lasthalf

#endif // LASTHALF_LH2LOGIC_H
