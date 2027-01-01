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

#ifndef LASTHALF_GRAPHICS_H
#define LASTHALF_GRAPHICS_H

#include "common/scummsys.h"
#include "common/rect.h"
#include "common/str.h"
#include "graphics/surface.h"

#include "lasthalf/pix.h"
#include "lasthalf/font.h"
#include "lasthalf/room.h"

namespace Lasthalf {

class LasthalfEngine;

// Screen layout constants
static const int kRoomPicX      = 1;
static const int kRoomPicY      = 20;
static const int kRoomPicW      = 289;
static const int kRoomPicH      = 167;

static const int kCommandX      = 472;
static const int kCommandY      = 30;
static const int kCommandRowH   = 14;

// F-key labels right alignment
static const int kCommandFKeyRightX = 616;

// Description text coordinates
static const int kDescX         = 10;
static const int kDescY         = 240;
static const int kDescW         = 620;

// Panel frames, drawn as Rects around the inventory and exits panels
static const int kInvFrameX     = 300;
static const int kInvFrameY     = 21;
static const int kInvFrameW     = 151;
static const int kInvFrameH     = 90;
static const int kExitsFrameX   = 300;
static const int kExitsFrameY   = 130;
static const int kExitsFrameW   = 151;
static const int kExitsFrameH   = 91;

// Text label coordinates for Inventory, Exits and Commands
static const int kInventoryLabelX = 296;
static const int kInventoryLabelY = 2;
static const int kExitsLabelX     = 296;
static const int kExitsLabelY     = 114;
static const int kCommandsLabelX  = 472;
static const int kCommandsLabelY  = 2;

// Border image positions (optional, VGA version only)
static const struct { const char *file; int x; int y; } kBorders[] = {
	{ "lasthaf1.pix",   0,   0 },
	{ "lasthaf2.pix", 249,   0 },
	{ "lasthaf3.pix", 451,   0 },
	{ "lasthaf4.pix",   0, 320 },
	{ "lasthaf5.pix",   0, 187 },
};
static const int kNumBorders = 5;

// Command list entries (defined in graphics.cpp)
extern const char *kCommandNames[];
extern const int kNumCommands;

/**
 * GraphicsManager — owns the screen framebuffer and renders all screens.
 *
 * The framebuffer is a 640x350 8bpp indexed surface using the EGA palette.
 * All drawing happens here; flushToScreen() copies to the system surface.
 */
class GraphicsManager : public RoomGraphics {
public:
	GraphicsManager(LasthalfEngine *engine);
	~GraphicsManager();

	bool init();
	void clear(byte color = 0);

	// Low-level drawing
	void blitPix(const PixImage *pix, int x, int y, bool transparent = false);
	void drawChar(int x, int y, byte ch, byte color);
	void drawText(int x, int y, const Common::String &text, byte color);
	void drawTextWrap(int x, int y, int w, const Common::String &text, byte color);
	void fillRect(int x, int y, int w, int h, byte color) override;
	void drawRect(int x, int y, int w, int h, byte color);

	// Screen rendering
	void renderTitle();
	//AI Game 2 title screen (extracted from LASTHALF.EXE); not wired in yet.
	void renderTitle2();
	void renderGameFrame(); // borders + empty panels
	void renderRoomName(const Common::String &name);
	void renderRoomPicture(const PixImage *pix);
	void renderCommands(int armedCmd = -1);
	void renderDescription(const Common::String &text);
	
	// Draw a room's exits onto the Exits map (Rect also serves as click hotspot)
	void drawExitMarker(const Common::Rect &r) override;
	// Draw state-dependent sprites of the current room
	void drawSprite(const char *file, int x, int y) override;
	void drawSpriteXor(const char *file, int x, int y) override;
	//AI Opaque sub-rect sprite blit (GraphicsManager-only, not a
	//AI RoomGraphics override): the source rectangle (sx, sy, w, h) of
	//AI the pix file is drawn at (x, y). Used by the "alternate dealer"
	//AI game option to crop DEALER.PIX (76x101) into the exact 76x93
	//AI dealer overlay rect without editing the image file.
	void drawSpritePart(const char *file, int x, int y, int sx, int sy, int w, int h);
	void renderCursor(const PixImage *cursorPix, int x, int y);

	//AI Offscreen render target (game-2 ending cutscene, mode-7
	//AI emulation): beginOffscreen() redirects all draw primitives into
	//AI a w x h scratch buffer cleared to 0; endOffscreen() restores the
	//AI main framebuffer and nearest-neighbor scale-blits the scratch
	//AI buffer to (dstX, dstY) with scale scaleNum/scaleDen (7/4 = x1.75:
	//AI 320x200 -> 560x350, centered with 40px side bars - user-chosen
	//AI uniform scale). flushToScreen() always presents the main
	//AI framebuffer, never the scratch buffer.
	void beginOffscreen(int w, int h);
	void endOffscreen(int dstX, int dstY, int scaleNum, int scaleDen);

	//AI 8x8 BIOS font text (font.h kFontData8): the mode-7 cutscene text
	//AI rows are 8px apart, so the main 8x14 font would overlap. Drawn
	//AI into the current render target like the other primitives.
	void drawText8(int x, int y, const Common::String &text, byte color);

	// Present framebuffer to screen
	void flushToScreen();

	// Accessors
	byte *getPixels() { return _framebuffer; }
	int   getPitch()  { return _pitch; }

private:
	LasthalfEngine *_engine;
	byte *_framebuffer;
	int   _pitch;
	LasthalfFont _font;

	//AI Current render target (main framebuffer unless an offscreen
	//AI frame is open, see beginOffscreen/endOffscreen).
	byte *_drawBuf;
	int   _drawPitch;
	int   _drawW;
	int   _drawH;
	byte *_scratch;
	int   _scratchW;
	int   _scratchH;

	void blitPixInternal(const PixImage *pix, int x, int y, bool transparent);
	void drawChar8(int x, int y, byte ch, byte color);
};

} // End of namespace Lasthalf

#endif // LASTHALF_GRAPHICS_H
