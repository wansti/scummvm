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
#include "common/events.h"
#include "common/file.h"
#include "common/hashmap.h"
#include "common/path.h"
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

// Message texts for timed events (the death-scene texts live with the
// death rooms in rooms.cpp)
static const char kMsgScream[] = "You hear a loud scream in the distance.";
static const char kMsgBarkingDog[] = "You can hear a barking dog in the distance.";
static const char kMsgPlayAgain[] = "Would you like to play again? [Y/N]";

//AI QB PLAY notation of the title melody, extracted from the game
//AI executables (game 2 LASTHALF.EXE DS:0x1dd8; game 1 lasthalf.exe
//AI DS:0x1eaa holds the identical string). Played at the game-2 title
//AI via Sound::playTune; the death melody (game 2 DS:0x401a, game 1
//AI DS:0x3602, also identical) gets wired with the game-2 death flow.
static const char kTitleTune[] = "MB O0 AA FF L1 A L2 F AG L2 F L2 AF L1 A";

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

LasthalfEngine::LasthalfEngine(OSystem *syst, const LasthalfGameDescription *gameDesc)
	: Engine(syst),
	  _gameDescription(gameDesc),
	  //AI Active state pointer, set in the ctor body from the game type.
	  _state(nullptr),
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
	  _deathQuery(false),
	  _mapPrintQuery(false),
	  _endingTimer(0),
	  _nextAnimTick(0) {
	//AI Select the active game state and build the matching room registry
	//AI from the detected game type (detection.cpp sets gameType). Game 2
	//AI uses the GameState2 object and the rooms2.cpp registry.
	if (_gameDescription->gameType == kGameTypeLasthalf2) {
		_state = &_gameState2;
		//AI Registry built through _state like all other state access (the
		//AI downcast is safe: _state was just pointed at _gameState2).
		_rooms = buildRoomRegistry2(static_cast<GameState2 *>(_state), &_sound);
	} else {
		_state = &_gameState1;
		_rooms = buildRoomRegistry(static_cast<GameState1 *>(_state), &_sound);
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
		//AI bookPage moved to GameState1 (game-1 only); the reading check
		//AI applies to game 1 only — game 2 never reads the book.
		if (_currentScreen == kScreenGame && !_deathQuery && !_mapPrintQuery
			&& (gameID() != 1 || static_cast<GameState1 &>(*_state).bookPage < 0)
			&& !_speakInput && !_accessInput && !_bookPageInput && !_endingTimer) {
			
			const uint32 now = _system->getMillis();
			int catchUp = 0;
			while (now >= _nextAnimTick && catchUp++ < 50) {
				_nextAnimTick += kAnimTickMs;
				//AI animCounter is a GameState1 field; game 2's animation
				//AI timing is not yet extracted, so the counter only advances
				//AI for game 1 (the periodic redraw below is kept for both).
				//AI Access routed through _state (downcast safe after the check).
				if (gameID() == 1) {
					GameState1 &gs = static_cast<GameState1 &>(*_state);
					if (++gs.animCounter == 200)
						gs.animCounter = 1;
				}
			}

			if (gameID() == 1) {
				//AI Special animation counter for the matchbox sliding animation
				//AI (GameState1 field, see above).
				//AI Access routed through _state (downcast safe after the check).
				GameState1 &gs = static_cast<GameState1 &>(*_state);
				if (++gs.slideCounter == 100) gs.slideCounter = 1;
			}
			
			_needRedraw = true;
		} else {
			_nextAnimTick = _system->getMillis() + kAnimTickMs;
		}

		// Pause between the last room and the ending screen
		if (_endingTimer && _system->getMillis() >= _endingTimer) {
			_endingTimer = 0;
			setScreen(kScreenEnding);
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
	//AI _bookPage serialization moved into GameState1::saveLoad (var table).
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
	_nextAnimTick = _system->getMillis() + kAnimTickMs;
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
	else if (_endingTimer || _currentScreen == kScreenEnding)
		why = "Cannot save during the ending.";
	//AI bookPage is a GameState1 field (game-1 only).
	else if (gameID() == 1 && static_cast<GameState1 &>(*_state).bookPage >= 0)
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

	//AI Game-2 room-91 entry (original room-entry code lm 0x37ec-0x37fa):
	//AI the ghost position vars are reset to (100,100) on every entry.
	if (gameID() == 2 && roomId == 91) {
		GameState2 &gs2 = static_cast<GameState2 &>(*_state);
		gs2.ghostX = 100;
		gs2.ghostY = 100;
	}

	//AI Game-2 room-entry variant rolls: the original main loop re-rolls
	//AI INT(RND(1)*20)+1 into DS:0x2b7e (room 62, lm 0x56a8-0x56c4) resp.
	//AI DS:0x2b7a (room 72, lm 0x55b8-0x55dc) on every pass while in the
	//AI room (a per-frame flicker); the engine rolls once per room entry
	//AI instead - stable approximation, flicker deferred as animation quirk.
	if (gameID() == 2 && (roomId == 62 || roomId == 72)) {
		GameState2 &gs2 = static_cast<GameState2 &>(*_state);
		if (roomId == 62)
			gs2.roll62 = gs2.drawRoll(20);
		else
			gs2.roll72 = gs2.drawRoll(20);
	}

	//AI Game-2 room-52 CREAT2.PIX speak overlay (engine-side flag, see
	//AI gamestate2.h): cleared when leaving room 52. Deviation from the
	//AI original, whose one-shot PUT disappears on the next full redraw.
	if (gameID() == 2 && roomId != 52)
		static_cast<GameState2 &>(*_state).creaturePointing = 0;

	//AI Game-2 command-handler animation end-state overlays (engine-side
	//AI flags, see gamestate2.h): the original's one-shot draws persist on
	//AI screen until the next full redraw (room change); the engine redraw
	//AI model needs state flags read by the rooms' drawSprites, cleared
	//AI when leaving the room.
	if (gameID() == 2 && roomId != 3)
		static_cast<GameState2 &>(*_state).hole3Visible = 0;
	if (gameID() == 2 && roomId != 22 && roomId != 25)
		static_cast<GameState2 &>(*_state).zombieVisible = 0;
	if (gameID() == 2 && roomId != 62)
		static_cast<GameState2 &>(*_state).woman1Visible = 0;
	//AI Game-2 room-49 open-handler door erase (engine-side flag, see
	//AI gamestate2.h): cleared when leaving room 49 - on re-entry the
	//AI original's composer redraws DOORCLSD.PIX unconditionally (guard is
	//AI room==49 only, lm 0x368b), so the closed door reappears while
	//AI beggarDoor==2 (original quirk, replicated).
	if (gameID() == 2 && roomId != 49)
		static_cast<GameState2 &>(*_state).beggarDoorErased = 0;

	//AI Game-2 room-entry mechanics for the room-3 wall (original room-entry
	//AI function lm 0x0d6b-0x0d96 + description dispatch lm 0x46e1-0x47a5):
	//AI on any room change, a broken wall whose girl was NOT taken yet
	//AI (room3Wall==1 && girlState==0) un-breaks (room3Wall=0) - you must
	//AI grab the girl before leaving. Entering room 3 with the wall intact
	//AI plays the GIRL.V2 voice (SAY by soundDevice 2/3/4, descs@DS:0x2a64/
	//AI 0x2a76/0x2a8e); the original's keypress wait after the inline line-5
	//AI print (CALLSUB lm 0x726) is not replicated.
	if (gameID() == 2) {
		GameState2 &gs2 = static_cast<GameState2 &>(*_state);
		if (gs2.room3Wall == 1 && gs2.girlState == 0)
			gs2.room3Wall = 0;
		if (roomId == 3 && gs2.room3Wall == 0 &&
		    gs2.soundDevice >= 2 && gs2.soundDevice <= 4)
			_sound.say("GIRL.V2");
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
	//AI Game-2 map printout view (lm 0xeef8)
	case kScreenMapPrint:
		renderMapPrintout();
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

	static const char *const kEndingLines[11] = {
		"The girl opens the locked box",
		"and reads the letter inside:",
		"I leave to you my fortune and home",
		"for the life you saved and",
		"your very own. Although it's alot,",
		"alot indeed. If you wish to",
		"spend it, I suggest you leave!",
		"",
		"The girl looks in horror as the plank",
		"vanishes! She quickly grabs your hand",
		"and pulls you through a stone doorway..."
	};
	for (int i = 0; i < 11; i++) _graphics->drawText(0, 142 + 14 * i, kEndingLines[i], 15);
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
	_graphics->drawText(180, y, Command::kMapPrintPrinting, 15);
	y += 11;
	for (int i = 0; i < 29; i++) {
		_graphics->drawText(180, y, Command::kMapPrintLines[i], 15);
		y += 11;
	}
	_graphics->drawText(180, y, Command::kMapPrintTrailer, 15);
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
	const char *pixFile = room->getPixFile();
	if (pixFile) {
		PixImage *pic = getPix(pixFile);
		_graphics->renderRoomPicture(pic);
	}

	// Draw rectangle around the view screen
	//AI Game-1 only: game 1's original draws this white frame (lm 0x1eea-
	//AI 0x1f03); game 2's original has no equivalent rect (its room-draw
	//AI routine lm 0x3202 PUTs the pic plus the LASTHAF5 strip at y=187),
	//AI so the frame is skipped for game 2.
	if (gameID() == 1)
		_graphics->drawRect(kRoomPicX, kRoomPicY, kRoomPicW, kRoomPicH, 15);

	// State-dependent sprites (items, open doors, scenery) of the current room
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
	//AI Game-1 only: scoreCount is a GameState1 field; game 2's score
	//AI display is not yet extracted.
	if (gameID() == 1 && static_cast<GameState1 &>(*_state).scoreCount > 0) {
		PixImage *bill = getPix("dollar.pix");
		if (bill) {
			//AI Access routed through _state (downcast safe after the check).
			const GameState1 &gs = static_cast<GameState1 &>(*_state);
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
			startNewGame();
		} else if (kbd.ascii == 'n' || kbd.ascii == 'N') {
			_running = false;
		}
		_needRedraw = true;
		return;
	}

	//AI Game-2 map print query (lm 0xeef8): Y confirms the printer and
	//AI remembers it (GameState2::mapPrintConfirmed, so the question is
	//AI not asked again); N aborts back to the game. Other keys re-ask
	//AI (original loops on invalid input, lm 0xef76).
	if (_mapPrintQuery) {
		if (kbd.ascii == 'y' || kbd.ascii == 'Y') {
			_mapPrintQuery = false;
			if (gameID() == 2)
				static_cast<GameState2 &>(*_state).mapPrintConfirmed = 1;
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
			_message = Common::String(Command::kAccessCodePrompt) + _accessCode;
		} else if (kbd.ascii >= 32 && kbd.ascii < 127 && _accessCode.size() < 5) {
			_accessCode += (char)kbd.ascii;
			_message = Common::String(Command::kAccessCodePrompt) + _accessCode;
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
		const char *prompt = _bookPagePromptKind == 2 ? Command::kOpen2BookPromptTurn : Command::kOpen2BookPromptOpen;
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

	// Process input when reading the book (t to advance, q to quit)
	//AI Game-1 only; page state is GameState1::bookPage (moved from
	//AI LasthalfEngine::_bookPage).
	if (gameID() == 1 && static_cast<GameState1 &>(*_state).bookPage >= 0 && kbd.keycode != Common::KEYCODE_ESCAPE) {
		//AI Access routed through _state (downcast safe after the check).
		GameState1 &gs = static_cast<GameState1 &>(*_state);
		if (kbd.ascii == 't' || kbd.ascii == 'T') {
			if (gs.bookPage < 3) {
				gs.bookPage++;
				showBookPage();
				if (gs.bookPage == 3)
					// last page: leave reading mode
					gs.bookPage = -1;
			}
		} else if (kbd.ascii == 'q' || kbd.ascii == 'Q') {
			gs.bookPage = -1;
		}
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
	if (_currentScreen == kScreenGame && !_endingTimer) {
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
	//AI bookPage is a GameState1 field (game-1 only).
	if (gameID() == 1 && static_cast<GameState1 &>(*_state).bookPage >= 0) {
		_needRedraw = true;
		return;
	}

	// No clicks registered during spoken command input
	//AI _bookPageInput added with the game-2 open-handler book page prompt.
	if (_speakInput || _accessInput || _bookPageInput) {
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
	//AI selectedItem is a GameState1 field; game 2's operate selection state
	//AI is not yet mapped, so the reset is game-1 only.
	if (gameID() == 1 && cmd != kCmdOperate) static_cast<GameState1 &>(*_state).selectedItem = 0;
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

void LasthalfEngine::showBookPage() {
	//AI Game-1 only: page state is GameState1::bookPage; callers are
	//AI gated on gameID() == 1, guard here as well.
	if (gameID() != 1)
		return;
	//AI Access routed through _state (downcast safe after the check).
	GameState1 &gs = static_cast<GameState1 &>(*_state);
	Common::String msg = Command::kBookReaderPages[gs.bookPage];
	if (gs.bookPage < 3) {
		// Pages 1-3 wait for T/Q with the prompt
		msg += "\n";
		msg += Command::kBookReaderPrompt;
	}
	showMessage(msg);
}

void LasthalfEngine::submitAccessCode() {
	_accessInput = false;
	// Check computer access code and print either secret message or access denied message
	if (_accessCode == Command::kAccessCodeUpper || _accessCode == Command::kAccessCodeLower) {
		showMessage(Common::String(Command::kAccessCodeSuccessLine1) + "\n" + Command::kAccessCodeSuccessLine2);
	} else {
		// Print "Access Denied!" below user input (deviates from original engine
		// which puts it in the same line)
		showMessage(Common::String(Command::kAccessCodePrompt) + _accessCode + "\n" + Command::kAccessCodeDenied);
	}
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
	int page = 0;
	for (uint i = 0; i < _bookPageCode.size(); i++)
		page = page * 10 + (_bookPageCode[i] - '0');

	CommandResult res;
	Command::runOpenBookPage(*_state, page, res);

	if (res.bookPagePrompt != 0) {
		_bookPageCode.clear();
		_bookPagePromptKind = 1;
		showMessage(Command::kOpen2BookPromptOpen);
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

void LasthalfEngine::applyPostAction(const CommandResult &res) {
	//AI Game-2 branch: the original's common post-command tail (lm 0x0afc)
	//AI increments the turn counters (DS:0x18fa at lm 0x0aff, DS:0x1950 at
	//AI lm 0x0b0d) for every successful command. The rest of the tail
	//AI (status line refresh, loader dispatch, timed events) is pending.
	if (gameID() == 2) {
		//AI Game-2 command-handler animation sequences play first (the original
		//AI draws the frames, then applies the state change/room move/message).
		//AI No-op for game 1 and for empty sequences.
		playAnim(res.anim);
		
		if (res.incrementTurn) {
			GameState2 &gs2 = static_cast<GameState2 &>(*_state);
			gs2.turnCounter += 1;
			gs2.turnCounter2 += 1;
		}
		return;
	}

	//AI Game-1 only: the turn counter, plant/ghost/score logic, death checks,
	//AI the ending trigger and the timed events all read GameState1 fields.
	if (gameID() != 1)
		return;

	//AI All GameState1 field access in this function is routed through
	//AI _state (the downcast is safe: the gameID() check above guarantees
	//AI _state points at the GameState1 object).
	GameState1 &gs = static_cast<GameState1 &>(*_state);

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
	//AI Game-1 only (every field read here is a GameState1 field); game 2's
	//AI timed events are not yet extracted.
	if (gameID() != 1)
		return false;

	//AI All GameState1 field access in this function is routed through
	//AI _state (the downcast is safe: the gameID() check above guarantees
	//AI _state points at the GameState1 object).
	GameState1 &gs = static_cast<GameState1 &>(*_state);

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
		showMessage(kMsgScream);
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
		showMessage(kMsgBarkingDog);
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
	//AI Game 2 starts with a pending-lit torch: the original sets the torch
	//AI var (DS:0x197c) to 3.0 during the title sequence (lm 0x0846), so the
	//AI first panel draw shows TORCHLIT.PIX and promotes the var to 4.
	if (gameID() == 2)
		static_cast<GameState2 &>(*_state).torch = 3;
	//AI Magic book page (game 2): the original draws it at new-game init
	//AI after the title keypress (lm 0x09c8-0x09e4); both the fresh start
	//AI and the death restart re-run that init and both reach here. The
	//AI first draw from kRndInitialSeed yields 237 like the original's
	//AI deterministic fresh start; later new games advance the LCG (the
	//AI original re-seeds during gameplay, so its restart pages vary and
	//AI are not deterministically replicable - see gamestate2.h).
	if (gameID() == 2) {
		GameState2 &gs2 = static_cast<GameState2 &>(*_state);
		gs2.bookPageNumber = gs2.drawBookPage();
	}
	_armedCommand = kCmdNone;
	//AI _bookPage reset moved into GameState1::reset() (sentinel -1).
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
		//AI Game-1 only: page state is GameState1::bookPage.
		if (gameID() == 1) {
			//AI Access routed through _state (downcast safe after the check).
			static_cast<GameState1 &>(*_state).bookPage = 0;
			showBookPage();
		}
		break;
	case kExSpecialAccessCode:
		_accessInput = true;
		_accessCode.clear();
		showMessage(Command::kAccessCodePrompt);
		break;
	//AI Game-2 map print (LASTHALF.EXE lm 0xeef8): the original asks
	//AI "The map requires a printer! Is your printer ready? [Y/N]" on
	//AI every map click; per user request the question appears only until
	//AI the first Y (GameState2::mapPrintConfirmed), then yes is assumed.
	//AI "The printer is not ready!" (desc@DS:0x465a) cannot occur here
	//AI (no LPT1).
	case kExSpecialMapPrint:
		if (gameID() == 2) {
			GameState2 &gs2 = static_cast<GameState2 &>(*_state);
			if (gs2.mapPrintConfirmed == 0) {
				_mapPrintQuery = true;
				showMessage(Command::kMapPrintQuery);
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
	//AI applying a message. The prompt kind selects the text (1 = "open the
	//AI book" desc@DS:0x31fc, 2 = "turn to" desc@DS:0x3184).
	if (res.bookPagePrompt != 0) {
		_bookPageInput = true;
		_bookPageCode.clear();
		_bookPagePromptKind = res.bookPagePrompt;
		showMessage(res.bookPagePrompt == 2 ? Command::kOpen2BookPromptTurn : Command::kOpen2BookPromptOpen);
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
	//AI Two-phase command: the selection state (_gameState1.selectedItem,
	//AI a GameState1 field) persists across clicks — see Command::runOperate.
	CommandResult res;
	//AI Active state passed through the GameState base (see processExamine).
	Command::runOperate(*_state, getRoom(_state->currentRoom), _state->cursorX, _state->cursorY, res);

	// Some operate rules clear the message window
	if (res.message) showMessage(res.message);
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
	//AI doorFront/studySelect are GameState1 fields; the sound triggers below
	//AI are game-1 logic (game 2's sound triggers are not yet extracted), so
	//AI the before-values are only read for game 1.
	int32 doorFrontBefore = 0;
	int32 studySelectBefore = 0;
	if (gameID() == 1) {
		//AI Access routed through _state (downcast safe after the check).
		const GameState1 &gs = static_cast<GameState1 &>(*_state);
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
		const GameState1 &gs = static_cast<GameState1 &>(*_state);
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
