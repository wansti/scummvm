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

#ifndef LASTHALF_LASTHALF_H
#define LASTHALF_LASTHALF_H

#include "engines/engine.h"
#include "common/hashmap.h"
#include "common/str.h"
#include "common/keyboard.h"

namespace Common { class Serializer; }

#include "lasthalf/detection.h"
#include "lasthalf/pix.h"
#include "lasthalf/graphics.h"
#include "lasthalf/room.h"
#include "lasthalf/lh1state.h"
//AI LH2State is included here because the engine owns both concrete
//AI state objects as members (see below).
#include "lasthalf/lh2state.h"
//AI Per-game logic helpers (LH1Logic/LH2Logic cleanup): the engine holds
//AI one member of each, bound to the respective state, so lasthalf.cpp
//AI can delegate game-specific logic without downcasts at every call site.
#include "lasthalf/lh1logic.h"
#include "lasthalf/lh2logic.h"
//AI Game-2 ending sequence as a self-contained class (lh2ending.h): the
//AI engine only triggers it, pumps update()/handleKey() and applies the
//AI returned actions; all ending state and timers live in the class.
#include "lasthalf/lh2ending.h"
#include "lasthalf/command.h"
#include "lasthalf/sound.h"

/**
 * This is the namespace of the Lasthalf engine.
 *
 * Status of this engine: Work in progress
 *
 * Games using this engine:
 * - Last Half of Darkness (1990, SoftLab Laboratories)
 */
namespace Lasthalf {

// Screen dimensions: EGA mode 0x10
static const int kScreenWidth  = 640;
static const int kScreenHeight = 350;

// Screen states
enum GameScreen {
	kScreenTitle,
	kScreenGame,
	kScreenEnding,
	//AI Game-2 map printout view (lm 0xeef8; ScummVM shows the LPT1
	//AI printout full-screen since there is no printer)
	kScreenMapPrint,
	//AI Game-2 ending cutscene (LASTHALF.EXE lm 0xebaf step machine plus
	//AI the ENDP2.EXE chain at lm 0xf10e). Appended last so existing save
	//AI files' serialized screen values keep their meaning.
	kScreenEnding2,
	//AI Game-2 blackjack minigame (BJ.EXE, chained from room 52;
	//AI blackjack wire-in). Appended LAST so existing save files'
	//AI serialized screen values keep their meaning.
	kScreenBlackjack
};

class LasthalfEngine : public Engine {
public:
	LasthalfEngine(OSystem *syst, const LasthalfGameDescription *gameDesc);
	~LasthalfEngine() override;

	// Engine API
	Common::Error run() override;
	bool hasFeature(EngineFeature f) const override;

	// Savegame support (replaces original engine's save/load feature)
	Common::Error saveGameStream(Common::WriteStream *stream, bool isAutosave = false) override;
	Common::Error loadGameStream(Common::SeekableReadStream *stream) override;
	bool canSaveGameStateCurrently(Common::U32String *msg = nullptr) override;
	bool canLoadGameStateCurrently(Common::U32String *msg = nullptr) override;

	// Public accessors for subsystems
	OSystem *getSystem() const { return _system; }
	PixImage *getPix(const Common::String &filename);
	// Game state access for subsystems
	//AI Returns the active game's state through the GameState base so
	//AI subsystems (RoomGraphics::setGameState, Command::run*) see only the
	//AI shared interface. _state points at _lh1State or _lh2State
	//AI depending on the detected game type (set in the ctor).
	GameState &gameState() { return *_state; }
	//AI Active game identity (1 = LHoD I, 2 = LHoD II), read off the active
	//AI state; used for all game-specific branching in the engine.
	int gameID() const { return _state->gameID; }

	// Screen management
	void setScreen(GameScreen screen);
	GameScreen getScreen() const { return _currentScreen; }

	// Room management (basic, expanded later)
	void enterRoom(int roomId);

private:
	const LasthalfGameDescription *_gameDescription;

	//AI Both games' concrete states are owned here; exactly one is active.
	//AI _state (set in the ctor from the detected game type) points at the
	//AI active one and is what gameState()/gameID() expose.
	LH1State _lh1State;
	LH2State _lh2State;
	GameState *_state;
	//AI Per-game logic helpers (lh1logic.h/lh2logic.h): stateless wrappers
	//AI holding a reference to the respective state, carrying all
	//AI game-specific logic so lasthalf.cpp stays generic. Declared after
	//AI the states so the ctor init list can bind them (declaration order
	//AI = init order).
	LH1Logic _lh1Logic;
	LH2Logic _lh2Logic;
	//AI Game-2 ending sequence (lh2ending.h), self-contained: the girl
	//AI state is passed at trigger/start, all ending logic, texts and
	//AI timers live in the class. The engine applies its EndingActions.
	LH2Ending _lh2Ending;
	Sound _sound;

	// Room registry: owned by the engine, built at construction.
	// Rooms receive their context pointers (game state, sound) here.
	Common::HashMap<int, Room *> _rooms;
	Room *getRoom(int id);

	GraphicsManager *_graphics;

	// PIX image cache
	Common::HashMap<Common::String, PixImage *> _pixCache;
	void freePixCache();

	// Screen state
	GameScreen _currentScreen;

	// Event loop state
	bool _running;
	bool _needRedraw;

	// Input handling
	void handleKeyDown(const Common::KeyState &kbd);
	void handleMouseClick(int x, int y);
	void handleMouseMove(int x, int y);

	// Command system
	void armCommand(CommandId cmd);
	void executeArmedCommand();
	void processCommand(CommandId cmd);
	void processExamine();
	void processGo();
	void processTake();
	void processOpen();
	void processClose();
	void processHit();
	void processSpeak();
	void processOperate();
	void showMessage(const Common::String &msg);

	// Collects game state for saving/loading
	void saveLoadState(Common::Serializer &ser);

	// Execute events that happen after certain actions
	void applyPostAction(const CommandResult &res);

	//AI Blocking playback of a transient command-handler animation
	//AI sequence (game-2 one-shot draws; see AnimSeq in command.h).
	//AI No-op when the sequence is empty.
	void playAnim(const AnimSeq &anim);

	// Show death text plus "play again" query (the death check itself
	// lives in the room classes, Room::death())
	void showDeathQuery(const char *text);
	bool _deathQuery;

	//AI Game-2 map print (lm 0xeef8): Y/N query state and printout view
	bool _mapPrintQuery;
	void startMapPrint();
	//AI Map print Y branch (user-chosen flow): renders the paper-style map
	//AI page and offers it through ScummVM's print dialog (real printer
	//AI where the backend supports it, save-as-image otherwise).
	void printMapPage();

	//AI Game-2 blackjack minigame (BJ.EXE, wire-in): the session lives
	//AI in the engine's persistent _lh2Logic member (LH2Logic owns the
	//AI BlackjackGame); the engine routes screen/input and applies the
	//AI chain-back. _bjBetCode is the typed bet echo while BJ's phase
	//AI is kPhaseBet (the modal is derived from the phase, no separate
	//AI bool needed).
	Common::String _bjBetCode;
	void submitBlackjackBet();
	void applyBlackjackChainBack();

	// Timer for the ending sequence
	uint32 _endingTimer;

	// Animation tick timer
	uint32 _nextAnimTick;

	//AI The game-2 animation timers (title "II" frame timer, in-game pass
	//AI clock) moved into LH2Animation (lh2animation.h) with the animation
	//AI extraction; the main loop drives them via _lh2State.anim.

	// Reset and start game at the beginning
	void startNewGame();

	// Handle user input for the Speak command
	bool _speakInput;
	Common::String _speakSentence;
	int _speakX, _speakY;

	// Handle user input for computer access code
	void submitAccessCode();
	bool _accessInput;
	Common::String _accessCode;

	//AI Game-2 book page prompt (open chain lm 0xae72/0xb0bd -> out-of-line
	//AI block lm 0xb290-0xb34d): numeric input modal analogous to the access
	//AI code dialog. _bookPagePromptKind remembers the active prompt text
	//AI (1 = "open the book" desc@DS:0x31fc, 2 = "turn to" desc@DS:0x3184);
	//AI invalid input re-prompts with kind 1 (original quirk, lm 0xb2c6
	//AI jne 0xb290). Entered from processOpen on CommandResult::bookPagePrompt,
	//AI submitted via LH2Logic::submitBookPage (parsing + page logic moved
	//AI there; the engine keeps the modal state and message display).
	void submitBookPage();
	bool _bookPageInput;
	Common::String _bookPageCode;
	int _bookPagePromptKind;

	//AI Game-2 ring-head riddle input (operate chain O5 rule lm 0xb9f5 ->
	//AI inline dialogue lm 0xbb66-0xbc37): text line modal analogous to
	//AI the speak input. Entered from processOperate on
	//AI CommandResult::headPrompt (the dialogue lines are shown as the
	//AI prompt); ENTER submits via LH2Logic::submitHeadAnswer (the answer
	//AI is compared case-sensitively against "OUTSIDE"/"outside"),
	//AI ESCAPE cancels. _headPromptText remembers the dialogue lines for
	//AI the input echo.
	void submitHeadAnswer();
	//AI Game-2 ring-head input hint (user request): with Original Behaviour
	//AI disabled the input echo shows "(type to complete sentence)" on the
	//AI line below the typed answer; the original shows no hint. Returns ""
	//AI when Original Behaviour is enabled (or outside game 2).
	const char *headInputHint() const;
	bool _headInput;
	Common::String _headAnswer;
	Common::String _headPromptText;

	// Screen rendering
	void updateDisplay();
	void renderTitleScreen();
	void renderGameScreen();
	void renderEndingScreen();
	//AI Game-2 map printout view (lm 0xeef8-0xf10b)
	void renderMapPrintout();
	//AI Applies an action returned by LH2Ending::update/handleKey (screen
	//AI switch, death query, quit) - the ending class decides, the engine
	//AI owns the machinery.
	void applyEnding2Action(EndingAction a);
	//AI Takes the base GameState& so the same function serves both games;
	//AI each state's virtual inventorySlots() supplies its own slot table.
	void drawInventory(GameState &state);

	// Cursor position in screen space
	// (Cursor position in GameState represents the game's coordinate space)
	int _cursorX;
	int _cursorY;

	// Currently armed command (0 = none)
	CommandId _armedCommand;

	// Current message to display in the message window
	Common::String _message;
};

} // End of namespace Lasthalf

#endif // LASTHALF_LASTHALF_H
