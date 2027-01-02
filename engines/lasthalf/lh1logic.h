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

#ifndef LASTHALF_LH1LOGIC_H
#define LASTHALF_LH1LOGIC_H

#include "common/str.h"

#include "lasthalf/command.h"
#include "lasthalf/lh1state.h"

namespace Lasthalf {

class Room;

//AI LH1Logic — all game-1-specific game logic of "The Last Half of
//AI Darkness" (gameID 1), collected in one place so command.cpp and
//AI lasthalf.cpp stay generic. Introduced in the LH1Logic/LH2Logic
//AI architectural cleanup (sibling of LH2Logic, lh2logic.h): the game-1
//AI command handler paths (open/close/go/speak/operate globals and
//AI fallbacks), the book reader and access-code dialog logic, the
//AI animation counters, the timed events and all game-1 string constants
//AI live here instead of being scattered through command.cpp and lasthalf.cpp.
//AI
//AI Design rule: member functions are pure apart from the class-wide
//AI LH1State reference below — they read/write _gs and their result
//AI structs, and take everything else (cursor position, room, sentence,
//AI key) as parameters. No engine, graphics or sound access; message
//AI texts are returned for the engine to display.
class LH1Logic {
public:
	//AI The class-wide reference to the game-1 state (see the class
	//AI comment). Bound at construction; Command::run* stack-construct
	//AI the class after their gameID check, LasthalfEngine holds a
	//AI member bound to its _lh1State.
	explicit LH1Logic(LH1State &gs) : _gs(gs) {}

	//AI ----- command handlers (dispatched from Command::run*) -----
	//AI Game-1 paths of the command handlers: global rules, room rules
	//AI and the game-1 fallbacks. (runTake/runHit/runExamine have no
	//AI game-1-specific code - their game-1 paths are the shared ones
	//AI and stay in command.cpp.)
	void runGo(Room *room, int x, int y, CommandResult &r);
	void runOpen(Room *room, int x, int y, CommandResult &r);
	void runClose(Room *room, int x, int y, CommandResult &r);
	void runSpeak(Room *room, int x, int y, const Common::String &sentence, CommandResult &r);
	void runOperate(Room *room, int x, int y, CommandResult &r);

	//AI ----- engine helpers (dispatched from LasthalfEngine) -----
	//AI Main-loop animation counters (moved from LasthalfEngine::run's
	//AI ticker): animCounter advances per animation tick, slideCounter
	//AI once per frame - kept as two methods to preserve that ratio.
	void advanceAnimCounter();
	void advanceSlideCounter();
	//AI Book reader (room 32 laboratory book, game-1 only; page state is
	//AI LH1State::bookPage, -1 = not reading).
	bool isReadingBook() const;
	void startBookReader();
	//AI Book reader key handling (moved from LasthalfEngine::
	//AI handleKeyDown): 't' advances a page, 'q' quits. Returns the
	//AI message to show (empty = none) - built before the state reset so
	//AI the last page still displays.
	Common::String bookReaderKey(char ascii);
	//AI Current book page text (moved from LasthalfEngine::showBookPage).
	Common::String bookPageMessage() const;
	//AI Access-code dialog result (moved from LasthalfEngine::
	//AI submitAccessCode): the success or denied message for the entered
	//AI code.
	Common::String accessCodeResult(const Common::String &code) const;

	//AI Timed events (moved from LasthalfEngine::runTimedEvents): the
	//AI game-1 turn-counter events (girl closet/slab, turn-40 scream,
	//AI turn-100/1000 girl state, turn-150 dog, twins occupancy,
	//AI studySelect quirk, fed-dog counter). Pure _gs mutation; the
	//AI message text and the scream-voice request are returned for the
	//AI engine to perform (purity rule: no engine/sound access here).
	struct TimedEventsResult {
		bool reenterHub = false;        //AI hub loop must run another pass
		const char *message = nullptr;  //AI message for the engine to show
		bool screamVoice = false;       //AI engine plays Sound::kVoiceScream
	};
	TimedEventsResult runTimedEvents();

	//AI ----- game-1 string constants (moved from Command/lasthalf.cpp) -----
	static const char *const kBookReaderPages[4];
	static const char kAccessCodePrompt[];
	static const char *const kEndingLines[11];

private:
	LH1State &_gs;
};

} // End of namespace Lasthalf

#endif // LASTHALF_LH1LOGIC_H
