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

#include "lasthalf/lasthalf.h"
#include "lasthalf/command.h"
#include "lasthalf/font.h"
#include "lasthalf/graphics.h"
#include "lasthalf/room.h"
#include "lasthalf/sound.h"

#include "common/system.h"
#include "common/config-manager.h"
#include "common/events.h"
#include "common/file.h"
#include "common/hashmap.h"
#include "common/path.h"
#include "common/random.h"
#include "common/serializer.h"
#include "common/util.h"
#include "engines/util.h"
#include "graphics/palette.h"
#include "graphics/paletteman.h"
#include "graphics/pixelformat.h"
#include "graphics/fontman.h"
#include "graphics/surface.h"

namespace Lasthalf {

// Standard EGA 16-color palette (RGB triplets)
static const byte kEGAPalette[16 * 3] = {
	0x00, 0x00, 0x00,  // 0: black
	0x00, 0x00, 0xAA,  // 1: blue
	0x00, 0xAA, 0x00,  // 2: green
	0x00, 0xAA, 0xAA,  // 3: cyan
	0xAA, 0x00, 0x00,  // 4: red
	0xAA, 0x00, 0xAA,  // 5: magenta
	0xAA, 0x55, 0x00,  // 6: brown
	0xAA, 0xAA, 0xAA,  // 7: light gray
	0x55, 0x55, 0x55,  // 8: dark gray
	0x55, 0x55, 0xFF,  // 9: light blue
	0x55, 0xFF, 0x55,  // 10: light green
	0x55, 0xFF, 0xFF,  // 11: light cyan
	0xFF, 0x55, 0x55,  // 12: light red
	0xFF, 0x55, 0xFF,  // 13: light magenta
	0xFF, 0xFF, 0x55,  // 14: yellow
	0xFF, 0xFF, 0xFF,  // 15: white
};

//AI Message text for the death query (the timed-event texts moved to
//AI LH1Logic in the LH1Logic/LH2Logic cleanup; the death-scene texts live
//AI with the death rooms in lh1rooms.cpp)
static const char kMsgPlayAgain[] = "Would you like to play again? [Y/N]";

//AI QB PLAY notation of the title melody, extracted from the game
//AI executables (game 2 LASTHALF.EXE DS:0x1dd8; game 1 lasthalf.exe
//AI DS:0x1eaa holds the identical string). Played at the game-2 title
//AI via Sound::playTune; the death melody (kDeathTune below) is wired
//AI with the game-2 death flow (LasthalfEngine::enterRoom).
static const char kTitleTune[] = "MB O0 AA FF L1 A L2 F AG L2 F L2 AF L1 A";

//AI QB PLAY notation of the death melody (game 2 LASTHALF.EXE DS:0x401a;
//AI game 1 DS:0x3602 holds the identical string). The original plays it
//AI on death only when the setup-menu music flag (DS:0x192a) is 1; the
//AI engine has no setup menu, so it plays unconditionally like the title
//AI tune. Wired in LasthalfEngine::enterRoom's game-2 death-room check.
static const char kDeathTune[] = "L4 O0 G P16 G P16 L8 G P32 L2 G L2 A+ P64 A P64 L4 G P32 G P32 L2 G- L1 G";

// Savegame payload version. Bump when the serialized layout changes.
// Backwards compatibility is not supported at this stage.
static const uint32 kSaveVersion = 0;

// Animation ticks in milliseconds. The original engine's animation
// speed was tied to CPU cycles and varied between machines.
// This value is chosen more or less arbitrarily.
static const uint32 kAnimTickMs = 2;

// Speed of the ghost animation
static const uint32 kGhostFrameMs = 100;

//AI Game-2 command-handler animation busy-wait calibration: one original
//AI delay-loop iteration (int3f-dispatched MBF add/store/compare) takes
//AI roughly 50 us on period hardware, so 1000 iterations ≈ 50 ms (the
//AI game-1 ghost above uses a flat 100 ms per frame). The engine
//AI approximates the original busy-waits with delayMillis; retune this
//AI constant if the sequences feel too fast/slow vs the original.
static const int kAnimMsPer1000Iter = 50;

//AI The game-2 title "II" frame interval (kTitle2AnimFrameMs) and the
//AI emulated main-loop pass interval (kLH2PassMs) moved into
//AI lh2animation.cpp with the LH2Animation extraction.

LasthalfEngine::LasthalfEngine(OSystem *syst, const LasthalfGameDescription *gameDesc)
	: Engine(syst),
	  _gameDescription(gameDesc),
	  //AI Active state pointer, set in the ctor body from the game type.
	  _state(nullptr),
	  //AI Per-game logic helpers (LH1Logic/LH2Logic cleanup), bound to the
	  //AI respective state objects (declaration order = init order).
	  _lh1Logic(_lh1State),
	  _lh2Logic(_lh2State),
	  _graphics(nullptr),
	  _currentScreen(kScreenTitle),
	  _running(false),
	  _needRedraw(true),
	  _cursorX(320),
	  _cursorY(175),
	  _armedCommand(kCmdNone),
	  _speakInput(false),
	  _speakX(0),
	  _speakY(0),
	  _accessInput(false),
	  //AI Game-2 book page prompt modal (open chain lm 0xb290-0xb34d).
	  _bookPageInput(false),
	  _bookPagePromptKind(0),
	  //AI Game-2 ring-head riddle modal (operate chain lm 0xbb66-0xbc37).
	  _headInput(false),
	  _deathQuery(false),
	  _mapPrintQuery(false),
	  _endingTimer(0),
	  _nextAnimTick(0) {
	//AI Select the active game state and build the matching room registry
	//AI from the detected game type (detection.cpp sets gameType). Game 2
	//AI uses the LH2State object and the lh2rooms.cpp registry.
	if (_gameDescription->gameType == kGameTypeLasthalf2) {
		_state = &_lh2State;
		//AI Registry built through _state like all other state access (the
		//AI downcast is safe: _state was just pointed at _lh2State).
		_rooms = buildRoomRegistry2(static_cast<LH2State *>(_state), &_sound);
		//AI Read the "original behaviour" game option into the game-2
		//AI state (config-driven, not savegame state; see lh2state.h).
		//AI The active config domain is the target during engine
		//AI construction. Game 1 has no such variable yet (its detection
		//AI entries carry no GUIO flag). Changes to the option apply on
		//AI the next engine start, like most ScummVM game options.
		_lh2State.originalBehaviour = ConfMan.getBool("original_behaviour") ? 1 : 0;
		//AI Read the "alternate dealer" game option into the game-2 state
		//AI (config-driven, not savegame state; see lh2state.h). Default
		//AI off; applies on the next engine start like original_behaviour.
		_lh2State.alternateDealer = ConfMan.getBool("alternate_dealer") ? 1 : 0;
		//AI Book-page seed gate (user decision on "the book page always
		//AI being 237 the first time"): originalBehaviour=1 (DEFAULT) keeps
		//AI the authentic measured boot seed kRndInitialSeed (first page
		//AI always 237, deterministic restart orbit); 0 reseeds the
		//AI gameplay LCG from the wall clock at engine start so the first
		//AI page varies like a proper random draw. Consequence: all rndSeed
		//AI consumers vary in fixed mode (book page, room-62/72 variant
		//AI rolls, dog event roll); the animation stream (animSeed) is a
		//AI separate stream and stays untouched. Death restarts continue
		//AI the orbit in both modes (no reseed per startNewGame).
		if (!_lh2State.originalBehaviour)
			_lh2State.rndSeed = Common::RandomSource::generateNewSeed() & 0xFFFFFF;
	} else {
		_state = &_lh1State;
		_rooms = buildRoomRegistry(static_cast<LH1State *>(_state), &_sound);
	}
}

LasthalfEngine::~LasthalfEngine() {
	freePixCache();
	delete _graphics;
	for (auto &entry : _rooms)
		delete entry._value;
}

Room *LasthalfEngine::getRoom(int id) {
	return _rooms.contains(id) ? _rooms.getVal(id) : nullptr;
}

Common::Error LasthalfEngine::run() {
	// Load the optional voice lines (lh1sounds.ogg) into memory once;
	// silent when the file is absent or Vorbis support is disabled.
	_sound.init();

	// Initialize graphics: 640x350, 8bpp CLUT (EGA palette indexes)
	Graphics::PixelFormat format = Graphics::PixelFormat::createFormatCLUT8();
	initGraphics(kScreenWidth, kScreenHeight, &format);

	// Set EGA palette via PaletteManager
	_system->getPaletteManager()->setPalette(kEGAPalette, 0, 16);

	// Register our bitmap font with FontMan
	LasthalfFont *font = new LasthalfFont();
	FontMan.assignFontToName("lasthalf_font", font);

	// Create graphics manager
	_graphics = new GraphicsManager(this);
	if (!_graphics->init()) {
		warning("Failed to initialize graphics manager");
		return Common::kUnknownError;
	}
	//AI Blackjack wire-in: the minigame renders itself through the
	//AI graphics pointer (user-approved deviation from the pure-logic
	//AI rule). Harmless for game 1 — its session is never entered.
	_lh2Logic.blackjack().setGraphics(_graphics);

	// Reset game state
	//AI Resets whichever game's state is active (_state).
	_state->reset();

	// Start at title screen
	_currentScreen = kScreenTitle;
	_needRedraw = true;

	// Play title voice (if present)
	if (gameID() == 2) {
		//AI Game 2 title: PC speaker melody via QB PLAY, then the SAY.EXE
		//AI voice INTRO.V2. Melody and voice use separate mixer handles so
		//AI they overlap, like the original (PLAY MB runs on the timer ISR
		//AI while SAY.EXE plays).
		_sound.playTune(kTitleTune);
		_sound.say("INTRO.V2");
	} else {
		//AI Game-1 voice file (lh1sounds.ogg).
		_sound.playLH1Sound(Sound::kVoiceWelcome);
	}

	_running = true;

	// Main game loop
	while (_running && !shouldQuit()) {

		// check inputs
		Common::Event event;
		while (_eventMan->pollEvent(event)) {
			switch (event.type) {
			case Common::EVENT_KEYDOWN:
				handleKeyDown(event.kbd);
				break;
			case Common::EVENT_MOUSEMOVE:
				handleMouseMove(event.mouse.x, event.mouse.y);
				break;
			case Common::EVENT_LBUTTONDOWN:
				handleMouseClick(event.mouse.x, event.mouse.y);
				break;
			default:
				break;
			}
		}

		// Advance animation ticker while in game and not waiting for input
		//AI Book-reader gate and animation counters moved to LH1Logic
		//AI (LH1Logic/LH2Logic cleanup); game 2 never reads the book and its
		//AI animation timing is not yet extracted, so both stay game-1-gated.
		if (_currentScreen == kScreenGame && !_deathQuery && !_mapPrintQuery
			&& (gameID() != 1 || !_lh1Logic.isReadingBook())
			&& !_speakInput && !_accessInput && !_bookPageInput && !_headInput && !_endingTimer
			//AI Game-2 ending pre-delay blocks the animation passes too
			//AI (the cutscene phases run on kScreenEnding2, not here).
			&& !_lh2Ending.active()) {
			
			const uint32 now = _system->getMillis();
			int catchUp = 0;
			while (now >= _nextAnimTick && catchUp++ < 50) {
				_nextAnimTick += kAnimTickMs;
				//AI animCounter advances per tick (LH1Logic::advanceAnimCounter);
				//AI the periodic redraw below is kept for both games.
				if (gameID() == 1)
					_lh1Logic.advanceAnimCounter();
			}

			//AI slideCounter (room-60 matchbox slide) advances once per frame
			//AI (LH1Logic::advanceSlideCounter), unlike animCounter above.
			if (gameID() == 1)
				_lh1Logic.advanceSlideCounter();

			//AI Game-2 per-pass animation state (original region B, lm
			//AI 0x513c-0x6491): the original runs these blocks once per
			//AI main-loop pass (~2 ms); the engine emulates that pass
			//AI rate with wall-time catch-up via LH2Animation::passesDue
			//AI (moved out of this loop with the animation extraction) -
			//AI several advances per presented frame when the frame takes
			//AI longer than one pass. The first advance of each batch is
			//AI flagged as the presentation tick so multi-frame sequences
			//AI (lightning burst, eyes flash) show every frame.
			if (gameID() == 2) {
				const uint32 due = _lh2State.anim.passesDue(_system->getMillis());
				for (uint32 i = 0; i < due; i++)
					_lh2State.anim.advanceFrames(i == 0);
			}
			
			_needRedraw = true;
		} else {
			_nextAnimTick = _system->getMillis() + kAnimTickMs;
			//AI No animation passes while a modal/input blocks the main
			//AI loop (the original's loop is blocked too) - rebase the
			//AI pass clock so no catch-up burst fires on return.
			_lh2State.anim.rebasePassClock(_system->getMillis());
		}

		//AI Game-2 title "II" animation (LASTHALF.EXE lm 0xe0b9 sub,
		//AI called at lm 0x8ec): one frame per timer tick while the
		//AI title screen shows, via LH2Animation::pollTitleAnim (moved
		//AI out of this loop with the animation extraction). The
		//AI original runs the sub to completion before its input loop;
		//AI per user request keypresses and clicks stay live the whole
		//AI time - leaving the title screen simply stops the advance.
		if (_currentScreen == kScreenTitle && gameID() == 2) {
			if (_lh2State.anim.pollTitleAnim(_system->getMillis()))
				_needRedraw = true;
		}

		// Pause between the last room and the ending screen
		//AI Game 1 only now: the game-2 ending runs through the LH2Ending
		//AI class (trigger/update below) and never sets _endingTimer.
		if (_endingTimer && _system->getMillis() >= _endingTimer) {
			_endingTimer = 0;
			setScreen(kScreenEnding);
		}

		//AI Game-2 ending (pre-delay, cutscene steps, ENDP2 frames): the
		//AI LH2Ending class owns all timers and state; the engine only
		//AI applies its actions. Redraw every frame while active (the step
		//AI machine changes the scene on timer expiry).
		if (gameID() == 2 && _lh2Ending.active()) {
			applyEnding2Action(_lh2Ending.update(_system->getMillis()));
			_needRedraw = true;
		}

		//AI Game-2 blackjack slide animation (user-approved: 15ms/step
		//AI constant, input blocked except mouse movement, outcomes
		//AI deferred to the queue drain like the original).
		//AI advanceAnim steps the presentation queue; a chain-back
		//AI firing at drain is applied here (the input handler
		//AI applies input-time chain-backs). Safe because the
		//AI blackjack screen implies an active session (entry flow
		//AI below) and applyBlackjackChainBack switches the screen
		//AI back to kScreenGame, so the hook stops firing.
		if (_currentScreen == kScreenBlackjack && gameID() == 2) {
			BlackjackGame &bj = _lh2Logic.blackjack();
			if (bj.advanceAnim(_system->getMillis()))
				_needRedraw = true;
			if (!bj.active())
				applyBlackjackChainBack();
		}

		if (_needRedraw) {
			updateDisplay();
			_needRedraw = false;
		}

		_system->delayMillis(10);
	}

	return Common::kNoError;
}

bool LasthalfEngine::hasFeature(EngineFeature f) const {
	switch (f) {
	case kSupportsReturnToLauncher:
	case kSupportsSavingDuringRuntime:
	case kSupportsLoadingDuringRuntime:
		return true;
	default:
		return false;
	}
}


// Using ScummVM for saving/loading instead of the original system.
// ScummVM handles slots, filenames (lasthalf1.NNN) and the extended
// header; the engine serializes the payload. 
void LasthalfEngine::saveLoadState(Common::Serializer &ser) {
	// Collect GameState variables
	//AI Serializes whichever game's state is active (polymorphic saveLoad).
	_state->saveLoad(ser);

	// Engine-level state. Enum members go through int32 temps so the same
	// code path works in both directions: on save the temp carries the
	// current value out; on load the sync overwrites it and the assign
	// applies the loaded value.
	int32 screen = (int32)_currentScreen;
	ser.syncAsSint32LE(screen);
	_currentScreen = (GameScreen)screen;
	int32 armed = (int32)_armedCommand;
	ser.syncAsSint32LE(armed);
	_armedCommand = (CommandId)armed;
	ser.syncAsSint32LE(_cursorX);
	ser.syncAsSint32LE(_cursorY);
	//AI _bookPage serialization moved into LH1State::saveLoad (var table).
	ser.syncAsByte(_speakInput);
	ser.syncAsSint32LE(_speakX);
	ser.syncAsSint32LE(_speakY);
	ser.syncString(_speakSentence);
	ser.syncAsByte(_accessInput);
	ser.syncString(_accessCode);
	//AI Game-2 book page prompt modal (open chain lm 0xb290-0xb34d).
	ser.syncAsByte(_bookPageInput);
	ser.syncString(_bookPageCode);
	ser.syncAsSint32LE(_bookPagePromptKind);
	//AI Game-2 ring-head riddle modal (operate chain lm 0xbb66-0xbc37).
	ser.syncAsByte(_headInput);
	ser.syncString(_headAnswer);
	ser.syncString(_headPromptText);
	ser.syncAsByte(_deathQuery);
	ser.syncString(_message);
}

Common::Error LasthalfEngine::saveGameStream(Common::WriteStream *stream, bool isAutosave) {
	Common::Serializer ser(nullptr, stream);
	ser.syncVersion(kSaveVersion);
	saveLoadState(ser);
	return ser.err() ? Common::kWritingFailed : Common::kNoError;
}

Common::Error LasthalfEngine::loadGameStream(Common::SeekableReadStream *stream) {
	Common::Serializer ser(stream, nullptr);
	if (!ser.syncVersion(kSaveVersion) || ser.getVersion() != kSaveVersion)
		return Common::kReadingFailed;
	saveLoadState(ser);
	if (ser.err())
		return Common::kReadingFailed;
	
	// Reset ending and animation timers which aren't saved.
	_endingTimer = 0;
	//AI Game-2 ending state lives in the LH2Ending class (transient).
	_lh2Ending.reset();
	//AI Blackjack wire-in: abandon any running minigame session on load
	//AI (mid-session progress is not saved — saving on the blackjack
	//AI screen is blocked; the class re-syncs from _gs at the next
	//AI enterSession).
	_lh2Logic.blackjack().reset();
	_bjBetCode.clear();
	_nextAnimTick = _system->getMillis() + kAnimTickMs;
	//AI Rebase the game-2 animation pass clock too (it lives in
	//AI LH2Animation since the extraction): without this a long load
	//AI dialog would fire up to 50 catch-up passes in one frame on
	//AI return, skipping animation frames.
	_lh2State.anim.rebasePassClock(_system->getMillis());
	_needRedraw = true;
	return Common::kNoError;
}

bool LasthalfEngine::canSaveGameStateCurrently(Common::U32String *msg) {
	// Do not save on a death screen, the ending screen,
	// or while querying keyboard input
	const char *why = nullptr;
	if (_deathQuery)
		why = "Cannot save during the death dialog.";
	//AI Game-2 map print query/printout (lm 0xeef8) block saving like
	//AI the death dialog does.
	else if (_mapPrintQuery)
		why = "Cannot save during the map print dialog.";
	else if (_currentScreen == kScreenMapPrint)
		why = "Cannot save during the map printout.";
	//AI Blackjack wire-in: mid-session progress is only synced to the
	//AI shared state at the chain-back, so saving on the blackjack
	//AI screen would lose it.
	else if (_currentScreen == kScreenBlackjack)
		why = "Cannot save during the blackjack game.";
	//AI kScreenEnding2 and the LH2Ending pre-delay added: the game-2
	//AI ending blocks saving like the game-1 ending screen does.
	else if (_endingTimer || _currentScreen == kScreenEnding || _currentScreen == kScreenEnding2
		|| _lh2Ending.active())
		why = "Cannot save during the ending.";
	//AI Book-reader state check moved to LH1Logic (LH1Logic/LH2Logic cleanup).
	else if (gameID() == 1 && _lh1Logic.isReadingBook())
		why = "Cannot save while reading the book.";
	else if (_speakInput || _accessInput || _bookPageInput)
		why = "Cannot save during text input.";
	if (why) {
		if (msg)
			*msg = Common::U32String(why);
		return false;
	}
	return true;
}

bool LasthalfEngine::canLoadGameStateCurrently(Common::U32String *msg) {
	// Loading is always allowed.
	return true;
}

void LasthalfEngine::setScreen(GameScreen screen) {
	// Stop title sound when leaving title screen
	if (_currentScreen == kScreenTitle && screen != kScreenTitle)
		_sound.stop();

	_currentScreen = screen;
	_needRedraw = true;

	if (screen == kScreenGame) {
		startNewGame();
	}
}

void LasthalfEngine::enterRoom(int roomId) {
	//AI currentRoom lives on the GameState base (shared by both games).
	_state->currentRoom = roomId;
	_message.clear();
	_needRedraw = true;

	//AI All game-2 room-entry state logic moved to LH2Logic::enterRoom
	//AI (LH1Logic/LH2Logic cleanup): ghost position reset, variant rolls,
	//AI overlay flag clears, room-3 wall mechanics and the GIRL.V2/
	//AI GIRL2.V2/scream-roll voice selection. The engine plays the
	//AI returned voice file (sound access stays here per the logic-class
	//AI purity rule).
	if (gameID() == 2) {
		const char *voice = _lh2Logic.enterRoom(roomId);
		if (voice)
			_sound.say(voice);

		//AI Game-2 death rooms: the original's description dispatch
		//AI (lm 0x45ff-0x4e49) prints the room's TEXT2.DAT line on entry
		//AI and jumps straight into the death flow (lm 0xda5b: END.V2
		//AI voice, death melody, "Would you like to play again? [Y/N]"
		//AI line input) for the rooms whose dispatch block ends in
		//AI JMP 0xda5b - marked via Room::death() in lh2rooms.cpp. Hooked
		//AI here (not in applyPostAction) because processExamine moves
		//AI rooms (94->95, 91->104, 59->66) without calling it.
		Room *room = getRoom(roomId);
		if (room && room->death()) {
			_sound.say("END.V2");
			_sound.playTune(kDeathTune);
			const char *text = room->deathText();
			showDeathQuery(text ? text : room->getDescription());
		}
	}
}

void LasthalfEngine::updateDisplay() {
	if (!_graphics)
		return;

	switch (_currentScreen) {
	case kScreenTitle:
		renderTitleScreen();
		break;
	case kScreenGame:
		renderGameScreen();
		break;
	case kScreenEnding:
		renderEndingScreen();
		break;
	//AI Game-2 ending cutscene (lm 0xebaf step machine + ENDP2 chain);
	//AI the LH2Ending class renders, the engine passes its death-query
	//AI message overlay (wrong-girl text + play-again line).
	case kScreenEnding2:
		_lh2Ending.render(*_graphics, _message);
		break;
	//AI Game-2 map printout view (lm 0xeef8)
	case kScreenMapPrint:
		renderMapPrintout();
		break;
	//AI Game-2 blackjack minigame (BJ.EXE, wire-in): the original draws
	//AI over the still-visible game screen (VRAM persists across the
	//AI CHAIN — user-verified), so the game screen is rendered first and
	//AI the minigame overlays its viewport (1,20)-(288,250) on top; the
	//AI right-hand panels stay visible. The BlackjackGame renders itself
	//AI through its graphics pointer; the engine passes the typed bet
	//AI echo (empty outside the bet phase).
	case kScreenBlackjack:
		renderGameScreen();
		//AI User request: no game text underneath the blackjack overlay.
		//AI The game screen's description/message band (kDescY=240 down
		//AI to the bottom border) is blanked after the game screen
		//AI render — the BJ viewport blank (1,20)-(289,250) alone left
		//AI description lines visible below y=250 and right of x=289.
		//AI The band stops at y=320 so the lasthaf4.pix bottom border
		//AI and the right-hand panels stay intact.
		_graphics->fillRect(0, 240, 640, 80, 0);
		_lh2Logic.blackjack().render(*_graphics, _bjBetCode);
		//AI User request: keep the cursor visible on the blackjack screen.
		//AI renderGameScreen drew it before the minigame render, whose
		//AI viewport and text-band blanks would erase it — re-draw on top
		//AI so it tracks the mouse (handleMouseMove now updates it here).
		_graphics->renderCursor(getPix("cursor.pix"), _cursorX, _cursorY);
		break;
	}

	_graphics->flushToScreen();
}

void LasthalfEngine::renderTitleScreen() {
	//AI Game 2 has its own extracted title screen (graphics.cpp
	//AI renderTitle2, from LASTHALF.EXE lm 0x083e-0x0996).
	if (gameID() == 2)
		_graphics->renderTitle2();
	else
		_graphics->renderTitle();
}

void LasthalfEngine::renderEndingScreen() {
	// A single ending screen showing an image and text
	//AI Game-1 ending only (ROSE.PIX + letter text). Game 2's original ending
	//AI lives in ENDP2.EXE ("You have escaped!") and is not yet implemented;
	//AI the game-2 ending trigger is not wired either.
	_graphics->clear(0);

	PixImage *rose = getPix("ROSE.PIX");
	if (rose)
		_graphics->blitPix(rose, 10, 1, false);

	//AI Ending letter text moved to LH1Logic::kEndingLines (LH1Logic/LH2Logic
	//AI cleanup); the rendering stays here.
	for (int i = 0; i < 11; i++) _graphics->drawText(0, 142 + 14 * i, LH1Logic::kEndingLines[i], 15);
}

void LasthalfEngine::startMapPrint() {
	//AI Game-2 map printout (lm 0xeef8): "Printing..." heads the printout
	//AI screen, followed by the ASCII map and the "You may resume
	//AI playing..." trailer (all original texts, command.cpp).
	_message.clear();
	_currentScreen = kScreenMapPrint;
	_needRedraw = true;
}

void LasthalfEngine::renderMapPrintout() {
	//AI Game-2 map printout (LASTHALF.EXE lm 0xeef8-0xf10b): the original
	//AI prints the ASCII map to LPT1; ScummVM has no printer, so the
	//AI printout is shown full-screen. 31 lines ("Printing..." + 29 map
	//AI lines + trailer) at 11px leading = 341px fit the 350px screen;
	//AI the standard 14px leading would need 434px. The X glyph occupies
	//AI cell rows 2-10 (font.h), so 11px leading causes no pixel overlap.
	//AI Map width: 35 chars x 8px = 280px, centered at x=180.
	_graphics->clear(0);
	int y = 4;
	//AI Map printout texts moved to LH2Logic (LH1Logic/LH2Logic cleanup).
	_graphics->drawText(180, y, LH2Logic::kMapPrintPrinting, 15);
	y += 11;
	for (int i = 0; i < 29; i++) {
		_graphics->drawText(180, y, LH2Logic::kMapPrintLines[i], 15);
		y += 11;
	}
	_graphics->drawText(180, y, LH2Logic::kMapPrintTrailer, 15);
}

//AI Applies an action returned by LH2Ending::update/handleKey. The
//AI ending class (lh2ending.h) owns all ending state, timers and
//AI rendering; the screen switch, death query and quit machinery stay
//AI here in the engine.
void LasthalfEngine::applyEnding2Action(EndingAction a) {
	switch (a) {
	case kEndingActionEnterCutscene:
		//AI Pre-delay expired: show the cutscene screen. Direct set like
		//AI startMapPrint - setScreen(kScreenGame) would reset the game.
		//AI The pirate trigger message is cleared here: the original's
		//AI mode switch (SCREEN 7, lm 0xebaf) wipes the game screen, and
		//AI the stale message would otherwise keep being drawn over the
		//AI cutscene's row-21 text (user-reported text-over-text bug).
		_message.clear();
		_currentScreen = kScreenEnding2;
		_needRedraw = true;
		break;
	case kEndingActionDeathQuery:
		//AI Wrong-girl ending (lm 0xda5b): same sequence as the death
		//AI rooms - END.V2 voice, death melody, play-again query. The
		//AI query runs on the cutscene screen; its Y branch returns to
		//AI kScreenGame (handleKeyDown).
		_sound.say("END.V2");
		_sound.playTune(kDeathTune);
		showDeathQuery(LH2Ending::kEnding2WrongGirl);
		_needRedraw = true;
		break;
	case kEndingActionQuit:
		_running = false;
		break;
	default:
		break;
	}
}

void LasthalfEngine::renderGameScreen() {
	//AI The frame (borders, panel frames, labels) is shared between the games:
	//AI game 2's original uses the same border files at the same positions
	//AI (verified lm 0x0a5f-0x0af6: LASTHAF1-4 PUT at (0,0)/(249,0)/(451,0)/
	//AI (0,320); LASTHAF5 PUT at y=187 in the room-draw routine lm 0x3238)
	//AI and the same panel frame rects (lm 0x4e8a-0x4edd). Only the LASTHAF4
	//AI artwork differs ("PART II" instead of "PART I") — loaded per game dir.
	_graphics->renderGameFrame();

	// Get pointer to current room
	//AI currentRoom is a GameState base field.
	const Room *room = getRoom(_state->currentRoom);
	if (!room) {
		warning("Room %d not found", _state->currentRoom);
		return;
	}

	// Room name
	//AI Game 2 prints its room name at LOCATE row 1 col 1 = pixel (0,2),
	//AI the same position game 1 uses (lm 0x0b4b-0x0b67).
	_graphics->renderRoomName(room->getName() ? room->getName() : "Unknown");

	// Room picture
	//AI Game-2 unlit-torch dark view (LH2Logic::isViewDark; original
	//AI room-draw routine lm 0x31a1-0x31f1): with the torch out the view
	//AI stays black outside the lit rooms (group-6 wall torch, rooms
	//AI 0/22/25). User-verified in the original: the view is fully dark —
	//AI no picture AND no sprite overlays — so both draws are skipped
	//AI (the per-frame clear already blacks the area). The exit-map
	//AI panel, description and inventory are outside the view and keep
	//AI drawing (the hover-reveal mechanic needs the panel).
	const bool dark2 = gameID() == 2 && _lh2Logic.isViewDark();
	const char *pixFile = room->getPixFile();
	if (pixFile && !dark2) {
		PixImage *pic = getPix(pixFile);
		_graphics->renderRoomPicture(pic);
	}

	//AI Draw rectangle around the view screen — both games, always (user request:
	//AI simplified to one unconditional outline like game 1). Game 1's original
	//AI draws this frame in code (lm 0x1eea-0x1f03). Game 2's original has no
	//AI code-drawn rect: its frame is pic data (white row 0, white side
	//AI columns) plus a stale-buffer bottom line — standard pics' BSAVE
	//AI payloads end 46 bytes into row 166 and the original's BLOAD leaves the
	//AI rest as white stale bytes from ROM000's load at game start — and in
	//AI the dark view the frame persists in VRAM because the dark fill only
	//AI covers (2,21)-(288,185) (all user-verified). The engine clears the
	//AI framebuffer every frame, so one outline reproduces all of it.
	//AI Known deviations: room 68's pic has one real light-green pixel on the
	//AI right frame edge (pic row 124) that the original shows and we
	//AI overpaint; death room 105's bottom line has 3 px the original renders
	//AI yellow via stale bytes; null-pic rooms (16/17/53/79) and room 54
	//AI (CAVE3.PIX missing) get a frame around the black view — the original
	//AI persists the previous background there, frame included.
	_graphics->drawRect(kRoomPicX, kRoomPicY, kRoomPicW, kRoomPicH, 15);

	// State-dependent sprites (items, open doors, scenery) of the current room
	//AI Skipped in the game-2 dark view (user-verified: no sprites in the dark).
	if (!dark2)
		room->drawSprites(*_graphics);

	// Draw the room's exits on the exit map
	room->drawExitGlyphs(*_graphics);

	// Inventory items held in the panel box
	//AI Polymorphic: each game's state supplies its own slot table.
	drawInventory(*_state);

	// Command list
	//AI Shared: game 2's command list has identical geometry (col 60 ->
	//AI x=472, rows 3-13 -> y=30+14k) and its padded strings place the F-key
	//AI labels at the same pixels as game 1's right-aligned labels (verified
	//AI against DS:0x291e-0x2a04, prints at lm 0x4481-0x45bc).
	_graphics->renderCommands((int)_armedCommand - 1);

	// Render message or room description
	const char *desc = !_message.empty() ? _message.c_str() : room->getDescription();
	if (desc) {
		//AI Both games render texts with game 1's renderDescription() for now
		//AI (user decision, pending test). Game 2's original prints at LOCATE
		//AI row 18 col 1 -> pixel (0,240) (lm 0x4736-0x4755) and must wrap its
		//AI 130-253-char TEXT2.DAT lines at the 80-column screen edge; the
		//AI exact wrap behavior is not yet verified.
		_graphics->renderDescription(desc);
	}

	// Render score counter (dollar bills) below the view screen
	//AI Game-1 only: scoreCount is a LH1State field; game 2's score
	//AI display is not yet extracted.
	if (gameID() == 1 && static_cast<LH1State &>(*_state).scoreCount > 0) {
		PixImage *bill = getPix("dollar.pix");
		if (bill) {
			//AI Access routed through _state (downcast safe after the check).
			const LH1State &gs = static_cast<LH1State &>(*_state);
			for (int i = 0; i < gs.scoreCount; i++)
				_graphics->blitPix(bill, 2 + 10 * i, 200, false);
		}
	}

	// Render cursor
	PixImage *cursorPix = getPix("cursor.pix");
	_graphics->renderCursor(cursorPix, _cursorX, _cursorY);
}

void LasthalfEngine::drawInventory(GameState &state) {
	// Draw held items into the inventory
	// The original engine has a quirk where item states distinguish between
	// 0 (not held), 1 (picked up) and 2 (drawn) and the draw function increments
	// from 1 to 2 after pickup. It's not required here but retained for correctness
	// in case it has any side effects.
	//AI Rewritten to walk the polymorphic GameState interface: each game's
	//AI state supplies its own slot table via inventorySlots(). Verified
	//AI against game 2's LASTHALF.EXE panel routine (lm 0x39b8-0x3dab) and
	//AI load-path redraw (lm 0xe67b-0xeb21): same pending quirk, plus two
	//AI slot extensions needed by game 2's bag girl (pendingQuirk=false,
	//AI maxState=2). Game 1 behaviour is unchanged (all its slots keep
	//AI pendingQuirk=true, maxState=0).
	const GameState::InventorySlot *slots = state.inventorySlots();
	const int numSlots = state.numInventorySlots();
	for (int i = 0; i < numSlots; i++) {
		const GameState::InventorySlot &slot = slots[i];
		int32 cur = state.*slot.var;
		if (cur <= 0)
			// item not held
			continue;
		//AI Game 2 bag girl: states above maxState draw nothing in the original
		if (slot.maxState > 0 && cur > slot.maxState)
			continue;

		int visual = (slot.pendingQuirk && (cur & 1)) ? cur + 1 : cur;
		const GameState::InventorySlotState *best = nullptr;
		for (int j = 0; j < slot.numStates; j++) {
			if (slot.states[j].state > visual)
				break;
			best = &slot.states[j];
		}
		if (best) {
			PixImage *pix = getPix(best->pix);
			if (pix) _graphics->blitPix(pix, best->x, best->y, false);
		}
		// Promote pending states only where the original has a pending draw
		// for the transition (i.e. a sprite entry for the next even state).
		if (slot.pendingQuirk && (cur & 1) && best && best->state == cur + 1)
			state.*slot.var = cur + 1;
	}
}

void LasthalfEngine::handleKeyDown(const Common::KeyState &kbd) {
	
	// No input captured during the ending transition
	if (_endingTimer) return;

	// On the title screen, any key will advance to the game
	//AI Game 2's original waits for a non-empty key press (lm 0x0984-0x0996);
	//AI any-key is close enough meanwhile. Game-2-specific input mapping
	//AI (11 command buttons, exit-box clicks) is phase 2, not wired yet.
	if (_currentScreen == kScreenTitle) {
		setScreen(kScreenGame);
		return;
	}

	// On the ending screen, key will end the game
	if (_currentScreen == kScreenEnding) {
		_running = false;
		return;
	}

	//AI Game-2 map printout view: any key returns to the game. Set
	//AI _currentScreen directly - setScreen(kScreenGame) would call
	//AI startNewGame() and reset the whole game.
	if (_currentScreen == kScreenMapPrint) {
		_currentScreen = kScreenGame;
		_needRedraw = true;
		return;
	}

	// Process death query ("would you like to play again?")
	if (_deathQuery) {
		if (kbd.ascii == 'y' || kbd.ascii == 'Y') {
			_sound.stop();  // interrupt the death melody on restart
			//AI Game-2 death restart: the original's Y branch (lm
			//AI 0xdba6-0xdd01) resets only ~40 vars before the new-game
			//AI init (lm 0x998); the LH2DeathPreserved vars persist across
			//AI deaths there, so save/restore them around startNewGame's
			//AI full reset. Game 1 keeps its existing full-reset behavior.
			if (gameID() == 2) {
				LH2DeathPreserved p;
				static_cast<LH2State &>(*_state).saveDeathPreserved(p);
				startNewGame();
				static_cast<LH2State &>(*_state).restoreDeathPreserved(p);
			} else {
				startNewGame();
			}
			//AI Wrong-girl ending: the query ran on the cutscene screen
			//AI (kScreenEnding2); Y returns to the game screen. Direct
			//AI set - setScreen(kScreenGame) would re-run startNewGame.
			if (_currentScreen == kScreenEnding2) {
				_currentScreen = kScreenGame;
				_lh2Ending.reset();
			}
		} else if (kbd.ascii == 'n' || kbd.ascii == 'N') {
			_running = false;
		}
		_needRedraw = true;
		return;
	}

	//AI Game-2 ending input: while the LH2Ending class is active it owns
	//AI the keys (pre-delay swallow, step skip, input loop, ENDP2 frames).
	//AI The death-query check above runs first, so the wrong-girl Y/N
	//AI works on the cutscene screen too.
	if (gameID() == 2 && _lh2Ending.active()) {
		applyEnding2Action(_lh2Ending.handleKey(kbd, _system->getMillis()));
		_needRedraw = true;
		return;
	}

	//AI Game-2 blackjack minigame (BJ.EXE, wire-in): while on the
	//AI blackjack screen the minigame owns all input. Bet phase: digit
	//AI line input with echo (lm 0x761 "ENTER YOUR BET:"), ENTER
	//AI submits, BACKSPACE deletes. Insurance/quit queries: Y/N.
	//AI Player prompt: H/S/P/D/Q (case-insensitive, lm 0x2211-0x2260;
	//AI other printable keys are ignored by the class like the
	//AI original's re-prompt loop). ESCAPE requests the quit query
	//AI from any phase (engine convenience — the original only has
	//AI the hidden 'Q' key at the player prompt; documented
	//AI deviation). F9/F10 pass through to the save/load dialogs
	//AI (saving is blocked on this screen, loading resets the session).
	if (_currentScreen == kScreenBlackjack) {
		BlackjackGame &bj = _lh2Logic.blackjack();
		if (bj.animating()) {
			//AI User request B: during card slides all keyboard input
			//AI is blocked (the original reads no input during draw
			//AI passes, lm 0x885-0x1a43); mouse movement stays live
			//AI via handleMouseMove and clicks are already ignored on
			//AI this screen. This also blocks F9/F10 while sliding.
			_needRedraw = true;
			return;
		}
		if (kbd.keycode == Common::KEYCODE_F9 || kbd.keycode == Common::KEYCODE_F10) {
			if (kbd.keycode == Common::KEYCODE_F9)
				saveGameDialog();
			else
				loadGameDialog();
			return;
		}
		if (bj.phase() == BlackjackGame::kPhaseBet) {
			if (kbd.keycode == Common::KEYCODE_RETURN || kbd.keycode == Common::KEYCODE_KP_ENTER) {
				submitBlackjackBet();
			} else if (kbd.keycode == Common::KEYCODE_BACKSPACE) {
				if (!_bjBetCode.empty())
					_bjBetCode.erase(_bjBetCode.size() - 1);
			} else if (kbd.keycode == Common::KEYCODE_ESCAPE) {
				bj.requestQuit();
			} else if (kbd.ascii >= '0' && kbd.ascii <= '9' && _bjBetCode.size() < 5) {
				_bjBetCode += (char)kbd.ascii;
			}
		} else if (bj.phase() == BlackjackGame::kPhaseInsurance) {
			if (kbd.ascii == 'y' || kbd.ascii == 'Y')
				bj.answerInsurance(true);
			else if (kbd.ascii == 'n' || kbd.ascii == 'N')
				bj.answerInsurance(false);
			else if (kbd.keycode == Common::KEYCODE_ESCAPE)
				bj.requestQuit();
		} else if (bj.phase() == BlackjackGame::kPhaseQuitQuery) {
			if (kbd.ascii == 'y' || kbd.ascii == 'Y')
				bj.confirmQuit(true);
			else if (kbd.ascii == 'n' || kbd.ascii == 'N' || kbd.keycode == Common::KEYCODE_ESCAPE)
				bj.confirmQuit(false);
		} else if (bj.phase() == BlackjackGame::kPhasePlayer || bj.phase() == BlackjackGame::kPhasePlayerSplit) {
			if (kbd.keycode == Common::KEYCODE_ESCAPE)
				bj.requestQuit();
			else if (kbd.ascii >= 32 && kbd.ascii < 127)
				bj.playerAction((char)kbd.ascii);
		}
		//AI After every input the session may have chained back (quit
		//AI confirmed, out of money, session won) — apply LASTHALF's
		//AI chain-return path.
		if (!bj.active())
			applyBlackjackChainBack();
		_needRedraw = true;
		return;
	}

	//AI Game-2 map print query (lm 0xeef8): Y confirms the printer and
	//AI remembers it (LH2State::mapPrintConfirmed, so the question is
	//AI not asked again); N aborts back to the game. Other keys re-ask
	//AI (original loops on invalid input, lm 0xef76).
	if (_mapPrintQuery) {
		if (kbd.ascii == 'y' || kbd.ascii == 'Y') {
			_mapPrintQuery = false;
			//AI Map print confirm moved to LH2Logic (LH1Logic/LH2Logic cleanup).
			if (gameID() == 2)
				_lh2Logic.confirmMapPrint();
			startMapPrint();
		} else if (kbd.ascii == 'n' || kbd.ascii == 'N') {
			_mapPrintQuery = false;
			_message.clear();
			_needRedraw = true;
		}
		return;
	}

	// Process input for the Speak command
	if (_speakInput) {
		if (kbd.keycode == Common::KEYCODE_RETURN || kbd.keycode == Common::KEYCODE_KP_ENTER) {
			_speakInput = false;
			CommandResult res;
			//AI Active state passed through the GameState base.
			Command::runSpeak(*_state, getRoom(_state->currentRoom), _speakX, _speakY, _speakSentence, res);

			if (res.message) showMessage(res.message);
			//AI Dynamic message (game-2 beggar page hint / room-65 prophecy).
			else if (!res.messageStr.empty()) showMessage(res.messageStr);

			//AI Game-2 SAY rules: the voice sample plays after the message
			//AI (original: SAY before/after print depending on the rule).
			if (res.voiceFile)
				_sound.say(res.voiceFile);

			if (res.targetRoom >= 0) enterRoom(res.targetRoom);

			applyPostAction(res);
		} else if (kbd.keycode == Common::KEYCODE_ESCAPE) {
			_speakInput = false;
			_message.clear();
		} else if (kbd.keycode == Common::KEYCODE_BACKSPACE) {
			if (!_speakSentence.empty())
				_speakSentence.erase(_speakSentence.size() - 1);
			_message = Common::String(Command::kSpeakPrompt) + _speakSentence;
		} else if (kbd.ascii >= 32 && kbd.ascii < 127 && _speakSentence.size() < 80) {
			_speakSentence += (char)kbd.ascii;
			_message = Common::String(Command::kSpeakPrompt) + _speakSentence;
		}
		_needRedraw = true;
		return;
	}

	// Process computer access code input
	//AI Prompt text moved to LH1Logic (LH1Logic/LH2Logic cleanup); the modal
	//AI mechanics stay in the engine.
	if (_accessInput) {
		if (kbd.keycode == Common::KEYCODE_RETURN || kbd.keycode == Common::KEYCODE_KP_ENTER) {
			submitAccessCode();
		} else if (kbd.keycode == Common::KEYCODE_ESCAPE) {
			_accessInput = false;
			_accessCode.clear();
			_message.clear();
		} else if (kbd.keycode == Common::KEYCODE_BACKSPACE) {
			if (!_accessCode.empty())
				_accessCode.erase(_accessCode.size() - 1);
			_message = Common::String(LH1Logic::kAccessCodePrompt) + _accessCode;
		} else if (kbd.ascii >= 32 && kbd.ascii < 127 && _accessCode.size() < 5) {
			_accessCode += (char)kbd.ascii;
			_message = Common::String(LH1Logic::kAccessCodePrompt) + _accessCode;
			if (_accessCode.size() == 5)
				submitAccessCode();
		}
		_needRedraw = true;
		return;
	}

	//AI Game-2 book page prompt input (open chain lm 0xb290-0xb34d): digits
	//AI only (the original parses a QB numeric input; non-numeric input
	//AI yields an invalid page and re-prompts - accepted deviation: other
	//AI keys are ignored here), ENTER submits, ESCAPE cancels. The echo uses
	//AI the active prompt text (_bookPagePromptKind); invalid submits
	//AI re-prompt with the kind-1 text (original quirk, see submitBookPage).
	if (_bookPageInput) {
		//AI Prompt text selector moved to LH2Logic (LH1Logic/LH2Logic cleanup).
		const char *prompt = _lh2Logic.bookPagePromptText(_bookPagePromptKind);
		if (kbd.keycode == Common::KEYCODE_RETURN || kbd.keycode == Common::KEYCODE_KP_ENTER) {
			submitBookPage();
		} else if (kbd.keycode == Common::KEYCODE_ESCAPE) {
			_bookPageInput = false;
			_bookPageCode.clear();
			_message.clear();
		} else if (kbd.keycode == Common::KEYCODE_BACKSPACE) {
			if (!_bookPageCode.empty())
				_bookPageCode.erase(_bookPageCode.size() - 1);
			_message = Common::String(prompt) + _bookPageCode;
		} else if (kbd.ascii >= '0' && kbd.ascii <= '9' && _bookPageCode.size() < 5) {
			_bookPageCode += (char)kbd.ascii;
			_message = Common::String(prompt) + _bookPageCode;
		}
		_needRedraw = true;
		return;
	}

	//AI Game-2 ring-head riddle input (operate chain dialogue lm
	//AI 0xbb66-0xbc37): free-text line modal analogous to the speak
	//AI input. ENTER submits (LH2Logic::submitHeadAnswer compares
	//AI case-sensitively against "OUTSIDE"/"outside"), ESCAPE cancels
	//AI (engine convention - the original's LINE INPUT has no cancel),
	//AI BACKSPACE deletes, printable chars append (80-char limit like
	//AI the speak input). The echo re-shows the dialogue lines plus the
	//AI typed answer (_headPromptText ends with the "show...' " line, so
	//AI the answer appends right after it like the original's cursor).
	if (_headInput) {
		if (kbd.keycode == Common::KEYCODE_RETURN || kbd.keycode == Common::KEYCODE_KP_ENTER) {
			submitHeadAnswer();
		} else if (kbd.keycode == Common::KEYCODE_ESCAPE) {
			_headInput = false;
			_headAnswer.clear();
			_headPromptText.clear();
			_message.clear();
		} else if (kbd.keycode == Common::KEYCODE_BACKSPACE) {
			if (!_headAnswer.empty())
				_headAnswer.erase(_headAnswer.size() - 1);
			_message = _headPromptText + _headAnswer;
		} else if (kbd.ascii >= 32 && kbd.ascii < 127 && _headAnswer.size() < 80) {
			_headAnswer += (char)kbd.ascii;
			_message = _headPromptText + _headAnswer;
		}
		_needRedraw = true;
		return;
	}

	// Process input when reading the book (t to advance, q to quit)
	//AI Book reader logic moved to LH1Logic (LH1Logic/LH2Logic cleanup):
	//AI key handling, page state and message text all live there now; the
	//AI engine only displays the returned message.
	if (gameID() == 1 && _lh1Logic.isReadingBook() && kbd.keycode != Common::KEYCODE_ESCAPE) {
		Common::String msg = _lh1Logic.bookReaderKey(kbd.ascii);
		if (!msg.empty())
			showMessage(msg);
		_needRedraw = true;
		return;
	}

	switch (kbd.keycode) {
	case Common::KEYCODE_ESCAPE:
		_running = false;
		break;
	case Common::KEYCODE_F1:  armCommand(kCmdExamine); break;
	case Common::KEYCODE_F2:  armCommand(kCmdGo);      break;
	case Common::KEYCODE_F3:  armCommand(kCmdOpen);    break;
	case Common::KEYCODE_F4:  armCommand(kCmdClose);   break;
	case Common::KEYCODE_F5:  armCommand(kCmdHit);     break;
	case Common::KEYCODE_F6:  armCommand(kCmdTake);    break;
	case Common::KEYCODE_F7:  armCommand(kCmdSpeak);   break;
	case Common::KEYCODE_F8:  armCommand(kCmdOperate); break;
	case Common::KEYCODE_F9:  saveGameDialog(); break;
	case Common::KEYCODE_F10: loadGameDialog(); break;
	case Common::KEYCODE_SPACE:
	case Common::KEYCODE_d:
		// execute armed command at current cursor position
		if (_armedCommand != kCmdNone)
			executeArmedCommand();
		break;
	default:
		break;
	}
}

void LasthalfEngine::handleMouseMove(int x, int y) {
	//AI User request: the cursor stays live on the blackjack screen too —
	//AI only clicks are ignored there (handleMouseClick); BJ.EXE takes
	//AI keyboard input only, but the mouse cursor remains visible and
	//AI movable like on every other screen.
	if ((_currentScreen == kScreenGame || _currentScreen == kScreenBlackjack)
		&& !_endingTimer && !_lh2Ending.active()) {
		_cursorX = x;
		_cursorY = y;
		// confine the in-game cursor to the screen borders
		//AI cursorX/cursorY are GameState base fields. The [2,600]x[2,330]
		//AI clamp is game 1's; game 2's original clamp is not yet verified,
		//AI so the same clamp is applied for now.
		_state->cursorX = x < 2 ? 2 : (x > 600 ? 600 : x);
		_state->cursorY = y < 2 ? 2 : (y > 330 ? 330 : y);
		_needRedraw = true;
	}
}

void LasthalfEngine::handleMouseClick(int x, int y) {
	// No clicks registered while transitioning to the ending screen
	if (_endingTimer)
		return;
	//AI Game-2 ending (pre-delay + cutscene, LH2Ending class): clicks
	//AI advance the sequence like keypresses (user request) - the ending
	//AI class maps them per phase (step skip, input-loop continue, ENDP2
	//AI frame advance); pre-delay and death query ignore them.
	if (_lh2Ending.active()) {
		applyEnding2Action(_lh2Ending.handleClick(_system->getMillis()));
		_needRedraw = true;
		return;
	}

	if (_currentScreen == kScreenTitle) {
		// Any click advances from title to game
		setScreen(kScreenGame);
		return;
	}

	// FIXME: Should we deviate from the original engine here and end the game on click?
	// No clicks registered on ending screen (any key will end)
	if (_currentScreen == kScreenEnding) {
		_needRedraw = true;
		return;
	}

	//AI Game-2 map printout view: any click returns to the game (direct
	//AI _currentScreen set - setScreen(kScreenGame) would reset the game).
	if (_currentScreen == kScreenMapPrint) {
		_currentScreen = kScreenGame;
		_needRedraw = true;
		return;
	}

	//AI Game-2 blackjack screen (wire-in): clicks are ignored — BJ.EXE
	//AI takes keyboard input only (its CURSOR.PIX is cosmetic).
	if (_currentScreen == kScreenBlackjack) {
		_needRedraw = true;
		return;
	}

	// No clicks registered while waiting for "play again?" input
	if (_deathQuery) {
		_needRedraw = true;
		return;
	}
	//AI No clicks registered while waiting for the map print query (lm 0xeef8)
	if (_mapPrintQuery) {
		_needRedraw = true;
		return;
	}
	// No clicks registered while reading the book
	//AI Book-reader state check moved to LH1Logic (LH1Logic/LH2Logic cleanup).
	if (gameID() == 1 && _lh1Logic.isReadingBook()) {
		_needRedraw = true;
		return;
	}

	// No clicks registered during spoken command input
	//AI _bookPageInput added with the game-2 open-handler book page prompt.
	if (_speakInput || _accessInput || _bookPageInput || _headInput) {
		_needRedraw = true;
		return;
	}

	// Clicks on the command list arm the clicked command / open the clicked dialog
	//AI The click zone matches both games' command list geometry (verified
	//AI for game 2 at lm 0x4481-0x45bc); game 2's original also arms via its
	//AI own button hitboxes and exit-box clicks (phase 2, not wired yet).
	if (x >= 460 && x < 640 && y >= 25 && y < 184) {
		int cmdIndex = (y - 30) / 14;
		if (cmdIndex >= 0 && cmdIndex < 8) {
			armCommand((CommandId)(cmdIndex + 1));
			return;
		}
		if (cmdIndex == 8) { saveGameDialog(); return; }
		if (cmdIndex == 9) { loadGameDialog(); return; }
		if (cmdIndex == 10) { openMainMenuDialog(); return; }
	}

	// If a command is armed, execute it at this position
	if (_armedCommand != kCmdNone) {
		executeArmedCommand();
	}

	_needRedraw = true;
}

void LasthalfEngine::armCommand(CommandId cmd) {
	// When switching away from Operate, reset the selected item
	//AI Mirrors the original command dispatcher (game 2 lm 0x6cb1-0x6cce:
	//AI any command with cmd != 8.0 clears selectedItem DS:0x26ac; game 1
	//AI behaves the same). The game-2 name var (modeled as
	//AI LH2State::selectedNameIdx) is deliberately NOT cleared - the
	//AI original dispatcher clears only selectedItem and the write-only
	//AI var DS:0x2d3a, not the name var DS:0x3854.
	if (cmd != kCmdOperate) {
		if (gameID() == 1)
			static_cast<LH1State &>(*_state).selectedItem = 0;
		else if (gameID() == 2)
			static_cast<LH2State &>(*_state).selectedItem = 0;
	}
	// set the given command as armed
	_armedCommand = cmd;
	// redraw for highlighting
	_needRedraw = true;
}

void LasthalfEngine::executeArmedCommand() {
	if (_armedCommand == kCmdNone)
		return;

	processCommand(_armedCommand);

	_needRedraw = true;
}

void LasthalfEngine::showMessage(const Common::String &msg) {
	_message = msg;
	_needRedraw = true;
}

//AI showBookPage removed in the LH1Logic/LH2Logic cleanup: page text
//AI construction lives in LH1Logic::bookPageMessage, called at the call
//AI sites (processExamine book reader case, handleKeyDown via
//AI LH1Logic::bookReaderKey).

void LasthalfEngine::submitAccessCode() {
	_accessInput = false;
	//AI Code check + message construction moved to LH1Logic::accessCodeResult
	//AI (LH1Logic/LH2Logic cleanup); the engine only displays the result.
	showMessage(_lh1Logic.accessCodeResult(_accessCode));
	_accessCode.clear();
}

//AI Game-2 book page prompt submit (open chain out-of-line block lm
//AI 0xb290-0xb34d). Parses the entered digits (manual parse - Common::String
//AI has no toInt), runs the page logic via Command::runOpenBookPage and
//AI applies the result like the speak submit path. Invalid pages (outside
//AI 1-500, signalled via res.bookPagePrompt) re-prompt with the "open the
//AI book" text and stay in the modal - the original loops at lm 0xb290 with
//AI desc@DS:0x31fc regardless of the entry prompt (quirk).
void LasthalfEngine::submitBookPage() {
	//AI Parsing + page logic moved to LH2Logic::submitBookPage (LH1Logic/
	//AI LH2Logic cleanup); the engine keeps the modal state management and
	//AI message display.
	CommandResult res;
	_lh2Logic.submitBookPage(_bookPageCode, res);

	if (res.bookPagePrompt != 0) {
		//AI Invalid page: re-prompt with the kind signalled by the logic
		//AI (always 1 = the "open the book" text, matching the original's
		//AI re-prompt quirk at lm 0xb290).
		_bookPageCode.clear();
		_bookPagePromptKind = res.bookPagePrompt;
		showMessage(_lh2Logic.bookPagePromptText(res.bookPagePrompt));
		_needRedraw = true;
		return;
	}

	_bookPageInput = false;
	_bookPageCode.clear();
	if (res.message) showMessage(res.message);
	//AI Dynamic message (game-2 book scribbles page text with the number).
	else if (!res.messageStr.empty()) showMessage(res.messageStr);

	applyPostAction(res);
	_needRedraw = true;
}

//AI Game-2 ring-head riddle submit (operate chain dialogue lm
//AI 0xbb66-0xbc37, entered from processOperate's headPrompt branch). The
//AI answer judgment moved to LH2Logic::submitHeadAnswer (LH1Logic/LH2Logic
//AI cleanup); the engine keeps the modal state management and message
//AI display, mirroring submitBookPage. Game-2 only: the modal is only
//AI entered when LH2Logic::runOperate set res.headPrompt.
void LasthalfEngine::submitHeadAnswer() {
	CommandResult res;
	_lh2Logic.submitHeadAnswer(_headAnswer, res);

	_headInput = false;
	_headAnswer.clear();
	_headPromptText.clear();
	if (res.message) showMessage(res.message);
	else if (!res.messageStr.empty()) showMessage(res.messageStr);

	if (res.targetRoom >= 0) enterRoom(res.targetRoom);

	applyPostAction(res);
	_needRedraw = true;
}

//AI Blocking playback of a game-2 command-handler animation sequence,
//AI mirroring the original's structure (LASTHALF.EXE command chains):
//AI each frame is a POS + BLIT mode 3 followed by a busy-wait loop (MBF
//AI counter incremented by 1.0 until it passes a limit). The original
//AI busy-waits (freezing all input); the engine approximates the wait
//AI with delayMillis. Called before the result's state effects are
//AI applied, so the frames draw over the pre-command screen like the
//AI original (showMessage/enterRoom only set state, they do not render).
void LasthalfEngine::playAnim(const AnimSeq &anim) {
	for (int rep = 0; rep < anim.repeat; rep++) {
		for (int i = 0; i < anim.numFrames; i++) {
			const AnimFrame &f = anim.frames[i];
			_graphics->drawSprite(f.file, f.x, f.y);
			_graphics->flushToScreen();
			if (f.waitIter > 0)
				_system->delayMillis(f.waitIter * kAnimMsPer1000Iter / 1000);
		}
	}
}

//AI ----- game-2 blackjack minigame (BJ.EXE, wire-in) -----

void LasthalfEngine::submitBlackjackBet() {
	//AI Bet submit: parsing + submission live in LH2Logic (same split
	//AI as submitBookPage); the engine keeps the modal echo state. The
	//AI deal may chain back immediately (e.g. betting everything and
	//AI busting -> out of money) — the caller's active() check applies
	//AI the return path.
	_lh2Logic.submitBlackjackBet(_bjBetCode);
	_bjBetCode.clear();
	_needRedraw = true;
}

void LasthalfEngine::applyBlackjackChainBack() {
	//AI Replicates LASTHALF's chain-return entry path (lm 0x40-0xb5)
	//AI after BJ.EXE chains back. BlackjackGame::chainBack already
	//AI handed money/ring/bjVisited/RND seed back to _gs (BJ side).
	LH2State &gs2 = static_cast<LH2State &>(*_state);
	BlackjackGame &bj = _lh2Logic.blackjack();

	//AI 1. Ring promotion (lm 0x4b-0x5e): ring == 1.0 -> ring := 2.0
	//AI (const DS:0x19aa) — the session-win reward.
	if (gs2.ring == 1)
		gs2.ring = 2;
	//AI 2. Chain-return dispatch (original lm 0x9f-0xd1 on the shared
	//AI DS:0x1954 code): == 1.0 -> clear + jump to the turn hub
	//AI (lm 0xafc); == 2.0 -> main loop directly. BJ never writes the
	//AI code, so the return always takes the == 1 path (LASTHALF set it
	//AI before chaining): one turn increment per session. The engine
	//AI hardcodes that path here (step 5 below); the DS:0x1954 variable
	//AI itself is no longer modeled (v1954 removal, see lh2state.h) —
	//AI nothing read it and both chained EXEs are implemented inline.
	//AI 3. Chain-back message: the original prints it before
	//AI CHAINing; the engine shows it in the game message area after
	//AI the return. The "Room" print (win/quit paths) is skipped as
	//AI a leftover debug print (documented deviation).
	if (!bj.message().empty() && bj.message() != "Room")
		showMessage(bj.message());
	//AI 4. Back to the game screen. Direct _currentScreen set —
	//AI setScreen(kScreenGame) would re-run startNewGame(). The room
	//AI is still 52 (BJ sets room := 52 before every chain-back; the
	//AI engine never left), and the original's room-pic reload
	//AI (lm 0x6f-0x9c) is covered by the full redraw. enterRoom() is
	//AI deliberately NOT called: the original's chain-return reloads
	//AI the picture directly, without the room-entry logic (which
	//AI would e.g. un-break the room-3 wall).
	_currentScreen = kScreenGame;
	_bjBetCode.clear();
	//AI 5. Turn hub (lm 0xafc): the post-command tail runs once per
	//AI session — one turn increment (the go command that chained was
	//AI abandoned mid-handler in the original).
	CommandResult res;
	res.message = nullptr;
	res.voiceFile = nullptr;
	res.targetRoom = -1;
	res.incrementTurn = true;
	res.graphicsReload = false;
	res.graphicsCounter = false;
	res.clearMessage = false;
	res.chainExamine = false;
	applyPostAction(res);
	_needRedraw = true;
}

void LasthalfEngine::applyPostAction(const CommandResult &res) {
	//AI Game-2 branch: the original's common post-command tail (lm 0x0afc)
	//AI increments the turn counters (DS:0x18fa at lm 0x0aff, DS:0x1950 at
	//AI lm 0x0b0d) for every successful command. The rest of the tail
	//AI (status line refresh, loader dispatch, timed events) is pending.
	if (gameID() == 2) {
		//AI Game-2 command-handler animation sequences play first (the original
		//AI draws the frames, then applies the state change/room move/message).
		//AI No-op for game 1 and for empty sequences. Playback stays here
		//AI (graphics access); the turn-counter increments moved to
		//AI LH2Logic::postAction (LH1Logic/LH2Logic cleanup).
		playAnim(res.anim);
		//AI Game-2 post-command voice (the group-5 scream roll on
		//AI graphicsReload passes, see LH2Logic::postAction): the logic
		//AI class returns the file, the engine plays it (sound access
		//AI stays here per the purity rule).
		const char *voice = _lh2Logic.postAction(res);
		if (voice)
			_sound.say(voice);
		//AI Game-2 ending trigger (operate chain P1 rule lm 0xc3d3, room
		//AI 102): the pirate message is already shown by processOperate;
		//AI the original then busy-waits (50000 iterations) and jumps to
		//AI the cutscene (lm 0xebaf). The LH2Ending class owns the
		//AI wall-clock pre-delay and the whole sequence from here; the
		//AI girl state is snapshotted at trigger time (downcast safe:
		//AI the gameID()==2 branch guarantees _state is the LH2State).
		if (res.startEnding) {
			const LH2State &gs2 = static_cast<const LH2State &>(*_state);
			_lh2Ending.trigger(_system->getMillis(), gs2.girlState, gs2.girlPresent);
		}
		//AI Game-2 blackjack trigger (room-52 GO chain sites lm
		//AI 0x90e6/0x914e, blackjack wire-in): the original sets the
		//AI CHAIN-return code DS:0x1954 := 1.0 and CHAINs BJ.EXE
		//AI mid-command (the go handler is abandoned — no post-command
		//AI tail runs at entry; the turn hub runs on the chain RETURN,
		//AI see applyBlackjackChainBack). The DS:0x1954 write is not
		//AI modeled (v1954 removal). Enter the session and switch
		//AI screens directly (setScreen(kScreenGame) would re-run
		//AI startNewGame; kScreenBlackjack has no such hook, but
		//AI direct assignment matches the map-print/ending paths).
		//AI enterSession may chain back immediately (no money /
		//AI house broke / session already won) — apply the return
		//AI path right away in that case.
		if (res.startBlackjack) {
			_lh2Logic.enterBlackjack();
			_bjBetCode.clear();
			if (_lh2Logic.blackjack().active()) {
				_currentScreen = kScreenBlackjack;
			} else {
				applyBlackjackChainBack();
			}
			_needRedraw = true;
		}
		return;
	}

	//AI Game-1 only: the turn counter, plant/ghost/score logic, death checks,
	//AI the ending trigger and the timed events all read LH1State fields.
	if (gameID() != 1)
		return;

	//AI All LH1State field access in this function is routed through
	//AI _state (the downcast is safe: the gameID() check above guarantees
	//AI _state points at the LH1State object).
	LH1State &gs = static_cast<LH1State &>(*_state);

	// Run through some post-action cases, increment turn counter
	bool hubPass = res.incrementTurn;
	bool composerPass = res.incrementTurn || res.graphicsReload || res.graphicsCounter;
	bool reenterHub;
	do {
		reenterHub = false;
		if (hubPass) {
			gs.incrementTurn();
			// increase counter for watered plant in room 52
			if (gs.room52PlantWatered == 1)
				gs.plantGrowCounter += 1;
			if (gs.plantGrowCounter == 5)
				gs.room52Plant = 1;
		}
		if (composerPass) {
			// draw ghost animation when platter is opened in room 39
			if (gs.currentRoom == 39 && gs.room39PlatterCover == 1) {
				static const struct {
					const char *file;
					int x, y;
				} kGhostFrames[4] = {
					{ "GHOST1.PIX", 156, 99 },
					{ "GHOST2.PIX", 153, 66 },
					{ "GHOST3.PIX", 155, 23 },
					{ "GHOST4.PIX", 155, 24 },
				};
				renderGameScreen();
				for (int i = 0; i < 4; i++) {
					_graphics->drawSprite(kGhostFrames[i].file, kGhostFrames[i].x, kGhostFrames[i].y);
					_graphics->flushToScreen();
					if (i < 3)
						_system->delayMillis(kGhostFrameMs);
				}
				gs.room39PlatterCover = 2;
				_needRedraw = true;
			}

			// post-ghost state
			if (gs.currentRoom == 39 && gs.room39PlatterCover == 3)
				gs.room39PlatterCover = 2;

			// Some inventory actions increase the score counter
			if (gs.inventoryChanged == 1) {
				gs.inventoryChanged = 0;
				gs.scoreCount += 1;
			}

			// check if actions in the current room resulted in death
			Room *deathRoom = getRoom(gs.currentRoom);
			if (deathRoom && deathRoom->death()) {
				const char *text = deathRoom->deathText();
				showDeathQuery(text ? text : deathRoom->getDescription());
				return;
			}

			// check if the ending sequence was triggered and set timer
			// (two seconds until ending screen displays)
			if (gs.currentRoom == 74 && gs.girlState == 4) {
				showMessage("'Thank You!'");
				_endingTimer = _system->getMillis() + 2000;
				return;
			}
			reenterHub = runTimedEvents();
		}
		
		// some events require another pass (mostly original engine quirks)
		hubPass = reenterHub;
		composerPass = reenterHub;
	} while (hubPass || composerPass);
}

bool LasthalfEngine::runTimedEvents() {
	//AI Game-1 only (every field read here is a LH1State field); game 2's
	//AI timed events are not yet extracted.
	if (gameID() != 1)
		return false;

	//AI All LH1State field access in this function is routed through
	//AI _state (the downcast is safe: the gameID() check above guarantees
	//AI _state points at the LH1State object).
	LH1State &gs = static_cast<LH1State &>(*_state);

	bool reenterHub = false;

	// Girl disappears from closet after discovery
	if (gs.girlClosetFlag == 1) {
		gs.girlClosetFlag = 0;
		gs.girlState = 2;
	}
	if (gs.currentRoom == 43 && gs.girlState == 1)
		gs.girlClosetFlag = 1;

	// Turn 40 - Scream, girl disappears from bathroom
	if (gs.turnCounter == 40 && gs.currentRoom != 63) {
		//AI Timed-event texts moved to LH1Logic (LH1Logic/LH2Logic cleanup).
		showMessage(LH1Logic::kMsgScream);
		_sound.playLH1Sound(Sound::kVoiceScream);
		gs.girlState = 1;
		gs.bedroomSelect = 0;
	}
	// Turn 100 - girl appears on the slab
	if (gs.turnCounter == 100)
		gs.girlState = 2;
	// Turn 1000 — entering room 72 now results in death.
	if (gs.turnCounter == 1000)
		gs.girlState = 3;
	// Turn 150 - the dog appears; room 4's exit branches on dog.
	if (gs.turnCounter == 150) {
		showMessage(LH1Logic::kMsgBarkingDog);
		gs.dog = 1;
	}
	// twins occupy their bedroom up to turn 100
	gs.twins = (gs.turnCounter <= 100) ? 1 : 0;
	// increment studySelect (opening the secret lab, quirk of the original engine)
	if (gs.studySelect == 1) {
		gs.studySelect = 2;
		reenterHub = true;
	}
	// the fed dog disappears after 5 turns
	if (gs.dog == 2)
		gs.dogFedCounter += 1;
	if (gs.dogFedCounter == 5)
		gs.dog = 0;

	return reenterHub;
}

void LasthalfEngine::showDeathQuery(const char *text) {
	showMessage(Common::String(text) + "\n" + kMsgPlayAgain);
	_deathQuery = true;
}

void LasthalfEngine::startNewGame() {
	// reset GameState and local state vars
	//AI Resets whichever game's state is active.
	_state->reset();
	//AI Game-2 new-game init (pending-lit torch + magic book page draw)
	//AI moved to LH2Logic::newGame (LH1Logic/LH2Logic cleanup); the LCG
	//AI seeding rationale lives in lh2logic.cpp.
	if (gameID() == 2)
		_lh2Logic.newGame();
	_armedCommand = kCmdNone;
	//AI _bookPage reset moved into LH1State::reset() (sentinel -1).
	_speakInput = false;
	_speakSentence.clear();
	_accessInput = false;
	_accessCode.clear();
	//AI Game-2 book page prompt modal reset (open chain lm 0xb290-0xb34d).
	_bookPageInput = false;
	_bookPageCode.clear();
	_bookPagePromptKind = 0;
	_deathQuery = false;
	_endingTimer = 0;
	//AI Game-2 ending sequence reset (state lives in the LH2Ending class).
	_lh2Ending.reset();
	_cursorX = 50;
	_cursorY = 50;
	//AI cursorX/cursorY are GameState base fields.
	_state->cursorX = 50;
	_state->cursorY = 50;
	enterRoom(0);

	CommandResult res;
	res.message = nullptr;
	res.targetRoom = -1;
	res.incrementTurn = true;
	res.graphicsReload = false;
	res.graphicsCounter = false;
	res.clearMessage = false;
	res.chainExamine = false;
	applyPostAction(res);
}

void LasthalfEngine::processExamine() {
	ExamineResult res;
	//AI Active state passed through the GameState base; cursorX/cursorY and
	//AI currentRoom are base fields shared by both games.
	Command::runExamine(*_state, getRoom(_state->currentRoom), _state->cursorX, _state->cursorY, res);

	//AI Game-2 in-game examine pre-rule animations (room-59 pile flicker,
	//AI LASTHALF.EXE lm 0x7056-0x7107) play before the reply/room move,
	//AI like the original's draw-then-act handler order.
	playAnim(res.anim);

	// process special cases: reading the book and using the computer
	//AI Game-1 specials only; game 2's runExamine never sets res.special
	//AI (its book/computer equivalents are not yet extracted).
	switch (res.special) {
	case kExSpecialBookReader:
		//AI Book reader state + message moved to LH1Logic (LH1Logic/LH2Logic
		//AI cleanup); game-1 only.
		if (gameID() == 1) {
			_lh1Logic.startBookReader();
			showMessage(_lh1Logic.bookPageMessage());
		}
		break;
	case kExSpecialAccessCode:
		_accessInput = true;
		_accessCode.clear();
		//AI Prompt text moved to LH1Logic (LH1Logic/LH2Logic cleanup).
		showMessage(LH1Logic::kAccessCodePrompt);
		break;
	//AI Game-2 map print (LASTHALF.EXE lm 0xeef8): the original asks
	//AI "The map requires a printer! Is your printer ready? [Y/N]" on
	//AI every map click; per user request the question appears only until
	//AI the first Y (LH2State::mapPrintConfirmed), then yes is assumed.
	//AI "The printer is not ready!" (desc@DS:0x465a) cannot occur here
	//AI (no LPT1). Query state check + texts moved to LH2Logic.
	case kExSpecialMapPrint:
		if (gameID() == 2) {
			if (_lh2Logic.mapPrintQueryNeeded()) {
				_mapPrintQuery = true;
				showMessage(LH2Logic::kMapPrintQuery);
			} else {
				startMapPrint();
			}
		}
		break;
	default:
		if (res.reply) showMessage(res.reply);
		break;
	}
	//AI Game-2 in-game examine pre-rules can move rooms (LASTHALF.EXE
	//AI button-1 chain lm 0x6e98: rooms 94/91/59 -> 95/104/66); game 1
	//AI never sets targetRoom (-1).
	if (res.targetRoom >= 0)
		enterRoom(res.targetRoom);
	_needRedraw = true;
}

// FIXME: Avoid duplicate code
void LasthalfEngine::processGo() {
	CommandResult res;
	//AI Active state passed through the GameState base (see processExamine).
	Command::runGo(*_state, getRoom(_state->currentRoom), _state->cursorX, _state->cursorY, res);

	if (res.message) showMessage(res.message);
	if (res.targetRoom >= 0) enterRoom(res.targetRoom);

	applyPostAction(res);
	_needRedraw = true;
}

void LasthalfEngine::processTake() {
	CommandResult res;
	//AI Active state passed through the GameState base (see processExamine).
	Command::runTake(*_state, getRoom(_state->currentRoom), _state->cursorX, _state->cursorY, res);

	if (res.message) showMessage(res.message);
	if (res.targetRoom >= 0) enterRoom(res.targetRoom);

	applyPostAction(res);
	_needRedraw = true;
}

void LasthalfEngine::processOpen() {
	CommandResult res;
	//AI Active state passed through the GameState base (see processExamine).
	Command::runOpen(*_state, getRoom(_state->currentRoom), _state->cursorX, _state->cursorY, res);

	//AI Game-2 book page prompt (open chain lm 0xae72/0xb0bd -> out-of-line
	//AI block lm 0xb290-0xb34d): enter the numeric input modal instead of
	//AI applying a message. The prompt text selector moved to LH2Logic
	//AI (LH1Logic/LH2Logic cleanup).
	if (res.bookPagePrompt != 0) {
		_bookPageInput = true;
		_bookPageCode.clear();
		_bookPagePromptKind = res.bookPagePrompt;
		showMessage(_lh2Logic.bookPagePromptText(res.bookPagePrompt));
		_needRedraw = true;
		return;
	}

	if (res.message) showMessage(res.message);
	if (res.targetRoom >= 0) enterRoom(res.targetRoom);

	applyPostAction(res);
	_needRedraw = true;
}

void LasthalfEngine::processClose() {
	CommandResult res;
	//AI Active state passed through the GameState base (see processExamine).
	Command::runClose(*_state, getRoom(_state->currentRoom), _state->cursorX, _state->cursorY, res);

	if (res.message) showMessage(res.message);
	if (res.targetRoom >= 0) enterRoom(res.targetRoom);

	applyPostAction(res);
	_needRedraw = true;
}

void LasthalfEngine::processHit() {
	CommandResult res;
	//AI Active state passed through the GameState base (see processExamine).
	Command::runHit(*_state, getRoom(_state->currentRoom), _state->cursorX, _state->cursorY, res);

	if (res.message) showMessage(res.message);
	else if (res.clearMessage) _message.clear();
	if (res.targetRoom >= 0) enterRoom(res.targetRoom);

	applyPostAction(res);
	_needRedraw = true;
}

void LasthalfEngine::processSpeak() {
	CommandResult res;
	// Command is not executed if the cursor is outside the view screen
	//AI speakBoundary is shared by both games now: game 2's boundary check
	//AI (lm 0xcf81-0xcfc1) uses the same rect and message text, so the
	//AI gameID gate is gone.
	if (Command::speakBoundary(_state->cursorX, _state->cursorY, res)) {
		showMessage(res.message);
		_needRedraw = true;
		return;
	}

	// Prompt for a sentence - the cursor position is stored for the speak command
	// (FIXME: not sure if it's actually relevant anywhere)
	_speakInput = true;
	_speakSentence.clear();
	//AI cursorX/cursorY are GameState base fields.
	_speakX = _state->cursorX;
	_speakY = _state->cursorY;
	showMessage(Command::kSpeakPrompt);
}

void LasthalfEngine::processOperate() {
	//AI Two-phase command: the selection state (_lh1State.selectedItem,
	//AI a LH1State field) persists across clicks — see Command::runOperate.
	CommandResult res;
	//AI Active state passed through the GameState base (see processExamine).
	Command::runOperate(*_state, getRoom(_state->currentRoom), _state->cursorX, _state->cursorY, res);

	//AI Game-2 ring-head riddle (operate O5 rule lm 0xb9f5 -> dialogue
	//AI lm 0xbb66-0xbc37): enter the text input modal instead of applying
	//AI a message. The HEAD.PIX one-shot plays first (applyPostAction,
	//AI which normally plays anims, is skipped on the modal path - same
	//AI pattern as the book page prompt in processOpen). No turn counter
	//AI runs yet; the submit path applies the result.
	if (res.headPrompt != 0) {
		playAnim(res.anim);
		_headInput = true;
		_headAnswer.clear();
		_headPromptText = res.messageStr;
		showMessage(res.messageStr);
		_needRedraw = true;
		return;
	}

	// Some operate rules clear the message window
	if (res.message) showMessage(res.message);
	//AI Dynamic message (game-2 operate selection prompts, ghouls hint,
	//AI tail texts - built at runtime from the item name table).
	else if (!res.messageStr.empty()) showMessage(res.messageStr);
	else if (res.clearMessage) _message.clear();
	if (res.targetRoom >= 0) enterRoom(res.targetRoom);

	applyPostAction(res);

	// Original engine: Operating the computer chains an Examine command
	// at the same cursor position
	if (res.chainExamine) processExamine();

	_needRedraw = true;
}

void LasthalfEngine::processCommand(CommandId cmd) {
	// Watch for state changes where a sound is played on the first change
	//AI doorFront/studySelect are LH1State fields; the sound triggers below
	//AI are game-1 logic (game 2's sound triggers are not yet extracted), so
	//AI the before-values are only read for game 1.
	int32 doorFrontBefore = 0;
	int32 studySelectBefore = 0;
	if (gameID() == 1) {
		//AI Access routed through _state (downcast safe after the check).
		const LH1State &gs = static_cast<LH1State &>(*_state);
		doorFrontBefore = gs.doorFront;
		studySelectBefore = gs.studySelect;
	}

	if (cmd == kCmdExamine)
		processExamine();
	else if (cmd == kCmdGo)
		processGo();
	else if (cmd == kCmdTake)
		processTake();
	else if (cmd == kCmdOpen)
		processOpen();
	else if (cmd == kCmdClose)
		processClose();
	else if (cmd == kCmdHit)
		processHit();
	else if (cmd == kCmdSpeak)
		processSpeak();
	else if (cmd == kCmdOperate)
		processOperate();
	else
		return;

	// Play sound when front door and secret lab are first opened
	//AI Game-1 only, see the before-value reads above.
	if (gameID() == 1) {
		//AI Access routed through _state (downcast safe after the check).
		const LH1State &gs = static_cast<LH1State &>(*_state);
		if (doorFrontBefore == 0 && gs.doorFront == 1)
			_sound.playLH1Sound(Sound::kVoiceGoodEvening);
		if (studySelectBefore == 0 && gs.studySelect != 0)
			_sound.playLH1Sound(Sound::kVoiceOnlyFools);
	}
}

PixImage *LasthalfEngine::getPix(const Common::String &filename) {
	
	// Return cached pic if it exists
	if (_pixCache.contains(filename))
		return _pixCache[filename];

	
	PixImage *pix = new PixImage();
	Common::String path = filename;
	if (!path.contains('.'))
		path += ".pix";

	if (!pix->loadFromFile(path)) {
		// Try all uppercase and all lowercase filenames
		Common::String lower = path;
		lower.toLowercase();
		Common::String upper = path;
		upper.toUppercase();
		bool loaded = (lower != path && pix->loadFromFile(lower)) ||
		              (upper != path && upper != lower && pix->loadFromFile(upper));
		if (!loaded) {
			warning("Failed to load PIX: %s", path.c_str());
			delete pix;
			// Cache the failure so a re-request doesn't trigger another file system search
			// (border graphics may not be present and are silently skipped )
			_pixCache[filename] = nullptr;
			return nullptr;
		}
	}

	_pixCache[filename] = pix;
	return pix;
}

void LasthalfEngine::freePixCache() {
	for (auto &entry : _pixCache)
		delete entry._value;
	_pixCache.clear();
}

} // End of namespace Lasthalf
