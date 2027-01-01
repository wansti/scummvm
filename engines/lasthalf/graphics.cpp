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

#include "lasthalf/graphics.h"
#include "lasthalf/lasthalf.h"

#include "common/system.h"
#include "graphics/pixelformat.h"

namespace Lasthalf {

const char *kCommandNames[] = {
	"Examine", "Go", "Open", "Close", "Hit", "Take", "Speak", "Operate",
	// Save and Load open ScummVM's dialogs instead of the original engine's save/load feature.
	"Save", "Load",
	// Quit opens ScummVM's main menu dialog instead of the original engine's query.
	"Quit"
};
const int kNumCommands = 11;

// Rows 0..kNumHotkeyCommands-1 carry the F1..F10 labels; the Quit row
// has no hotkey (the original's menu entry 11 has no F-key either).
static const int kNumHotkeyCommands = 10;

GraphicsManager::GraphicsManager(LasthalfEngine *engine)
	: _engine(engine),
	  _framebuffer(nullptr),
	  _pitch(0),
	  _drawBuf(nullptr),
	  _drawPitch(0),
	  _drawW(0),
	  _drawH(0),
	  _scratch(nullptr),
	  _scratchW(0),
	  _scratchH(0) {
	// RoomGraphics animation helpers read the engine's frame counters
	setGameState(&engine->gameState());
}

GraphicsManager::~GraphicsManager() {
	if (_framebuffer) {
		free(_framebuffer);
		_framebuffer = nullptr;
	}
	//AI Offscreen scratch buffer (ending cutscene mode-7 emulation).
	if (_scratch) {
		free(_scratch);
		_scratch = nullptr;
	}
}

bool GraphicsManager::init() {
	_pitch = kScreenWidth;
	_framebuffer = (byte *)calloc(_pitch * kScreenHeight, 1);
	//AI Draw primitives target the main framebuffer until an offscreen
	//AI frame is opened (beginOffscreen).
	_drawBuf = _framebuffer;
	_drawPitch = _pitch;
	_drawW = kScreenWidth;
	_drawH = kScreenHeight;
	return _framebuffer != nullptr;
}

void GraphicsManager::clear(byte color) {
	memset(_drawBuf, color, _drawPitch * _drawH);
}

void GraphicsManager::blitPix(const PixImage *pix, int x, int y, bool transparent) {
	blitPixInternal(pix, x, y, transparent);
}

void GraphicsManager::blitPixInternal(const PixImage *pix, int x, int y, bool transparent) {
	if (!pix || !pix->getPixels())
		return;

	int w = pix->getWidth();
	int h = pix->getHeight();
	const byte *src = pix->getPixels();

	for (int row = 0; row < h; row++) {
		int dy = y + row;
		if (dy < 0 || dy >= _drawH)
			continue;

		byte *dst = _drawBuf + dy * _drawPitch;

		for (int col = 0; col < w; col++) {
			int dx = x + col;
			if (dx < 0 || dx >= _drawW)
				continue;

			byte c = src[row * w + col];
			if (transparent && c == 0)
				continue;
			dst[dx] = c;
		}
	}
}

void GraphicsManager::drawChar(int x, int y, byte ch, byte color) {
	// Use the LasthalfFont's drawChar via a temporary Surface wrapper
	Graphics::Surface surf;
	surf.w = _drawW;
	surf.h = _drawH;
	surf.pitch = _drawPitch;
	surf.format = Graphics::PixelFormat::createFormatCLUT8();
	surf.setPixels(_drawBuf);

	_font.drawChar(&surf, ch, x, y, color);
}

void GraphicsManager::drawText(int x, int y, const Common::String &text, byte color) {
	int cx = x;
	for (uint32 i = 0; i < text.size(); i++) {
		drawChar(cx, y, text[i], color);
		cx += kFontWidth;
	}
}

void GraphicsManager::drawTextWrap(int x, int y, int w, const Common::String &text, byte color) {
	int cx = x;
	int cy = y;
	int maxX = x + w;
	int wordStart = 0;

	for (uint32 i = 0; i <= text.size(); i++) {
		char c = (i < text.size()) ? text[i] : ' ';

		if (c == ' ' || c == '\n' || i == text.size()) {
			// Draw the word
			int wordLen = i - wordStart;
			if (wordLen > 0) {
				int wordW = wordLen * kFontWidth;
				if (cx + wordW > maxX && cx > x) {
					cx = x;
					cy += kLineHeight;
				}
				for (int j = wordStart; j < (int)i; j++) {
					drawChar(cx, cy, text[j], color);
					cx += kFontWidth;
				}
			}
			if (c == '\n') {
				cx = x;
				cy += kLineHeight;
			} else if (i < text.size()) {
				drawChar(cx, cy, ' ', color);
				cx += kFontWidth;
			}
			wordStart = i + 1;
		}
	}
}

void GraphicsManager::fillRect(int x, int y, int w, int h, byte color) {
	for (int row = 0; row < h; row++) {
		int dy = y + row;
		if (dy < 0 || dy >= _drawH)
			continue;
		byte *dst = _drawBuf + dy * _drawPitch;
		for (int col = 0; col < w; col++) {
			int dx = x + col;
			if (dx < 0 || dx >= _drawW)
				continue;
			dst[dx] = color;
		}
	}
}

void GraphicsManager::drawRect(int x, int y, int w, int h, byte color) {
	// Top and bottom
	for (int col = 0; col < w; col++) {
		if (x + col >= 0 && x + col < _drawW) {
			if (y >= 0 && y < _drawH)
				_drawBuf[y * _drawPitch + x + col] = color;
			if (y + h - 1 >= 0 && y + h - 1 < _drawH)
				_drawBuf[(y + h - 1) * _drawPitch + x + col] = color;
		}
	}
	// Left and right
	for (int row = 0; row < h; row++) {
		if (y + row >= 0 && y + row < _drawH) {
			if (x >= 0 && x < _drawW)
				_drawBuf[(y + row) * _drawPitch + x] = color;
			if (x + w - 1 >= 0 && x + w - 1 < _drawW)
				_drawBuf[(y + row) * _drawPitch + x + w - 1] = color;
		}
	}
}

void GraphicsManager::renderTitle() {
	clear(0);

	// Load and center title.pix
	PixImage *title = _engine->getPix("title.pix");
	if (title) {
		int x = (kScreenWidth - title->getWidth()) / 2;
		int y = (kScreenHeight - title->getHeight()) / 2 - 20;
		blitPix(title, x, y, false);
	}

	// "Press any key" prompt and original copyright string
	drawText(220, 300, "Press Any Key To Begin.", 15);
	drawText(32, 320, "SoftLab Software Laboratories. Copyrighted 1990. All Rights Reserved.", 15);
}

void GraphicsManager::renderTitle2() {
	clear(0);

	//AI Game 2 title screen, extracted from LASTHALF.EXE (lm 0x083e-0x0996).
	//AI The original PUTs TITLE.PIX at (180,50) — not centered like game 1's
	//AI renderTitle() — then prints four text lines at LOCATE row 20, col 1
	//AI (lm 0x089c-0x08a5), one per row (rows 20-23), each followed by a
	//AI newline. After the text the original plays a melody/intro sound and
	//AI waits silently for a key (no "press any key" prompt in game 2).
	PixImage *title = _engine->getPix("title.pix");
	if (title)
		blitPix(title, 180, 50, false);

	//AI LOCATE row R col C maps to drawText((C-1)*kFontWidth,
	//AI (R-1)*kLineHeight + kFontCellTop) — calibrated against the panel
	//AI labels ("Inventory" row 1/col 38 -> (296,2), "Exits" row 9/col 38 ->
	//AI (296,114)). Row 20 col 1 -> (0,268); rows advance by kLineHeight.
	//AI Line 3 of the original prints the never-written empty string var
	//AI DS:0x1ada (a blank row 22) — spacing preserved, nothing drawn there.
	//AI Source strings: DS:0x1ce0 (77 chars), DS:0x1d32 (77), DS:0x1d84 (80).
	drawText(0, 268, "  For a Hint Booklet to ALL of SoftLab's Adventures, Send Check for $9.95 to:", 15);
	drawText(0, 282, "  SoftLab Laboratories P.O. BOX 4886 San Diego, CA 92164 (C) Copyrighted 1992", 15);
	drawText(0, 310, "Please report any Copyright Violation to SoftLab Laboratories at 1-619-2-TERROR.", 15);

	//AI Animated "II" below the logo (LASTHALF.EXE lm 0xe0b9 sub): the
	//AI engine advances one frame per timer tick in the main loop
	//AI (LH2Animation::advanceTitleAnim, driven via pollTitleAnim) and
	//AI re-renders the accumulated pixels here - two noisy vertical bars
	//AI (left x 280-289, right x 300-309, y 200-229) in palette colors
	//AI 1 (blue) and 9 (light blue). Unlike the original, input is not
	//AI blocked until the animation finishes.
	if (_gs && _gs->gameID == 2) {
		const LH2State &gs2 = static_cast<const LH2State &>(*_gs);
		for (int row = 0; row < LH2Animation::kTitleAnimRows; row++) {
			for (int col = 0; col < LH2Animation::kTitleAnimCols; col++) {
				byte c = gs2.anim.titleAnimPixels[row * LH2Animation::kTitleAnimCols + col];
				if (c)
					fillRect(LH2Animation::kTitleAnimX0 + col, LH2Animation::kTitleAnimY0 + row, 1, 1, c);
			}
		}
	}
}

void GraphicsManager::renderGameFrame() {
	clear(0);

	// Draw game screen background if present (EGA version does not contain these files)
	for (int i = 0; i < kNumBorders; i++) {
		PixImage *border = _engine->getPix(kBorders[i].file);
		if (border)
			blitPix(border, kBorders[i].x, kBorders[i].y, false);
	}

	// Draw panel window frames and labels
	drawRect(kInvFrameX, kInvFrameY, kInvFrameW, kInvFrameH, 15);
	drawRect(kExitsFrameX, kExitsFrameY, kExitsFrameW, kExitsFrameH, 15);
	drawText(kInventoryLabelX, kInventoryLabelY, "Inventory", 15);
	// Black background behind "Exits" label
	fillRect(kExitsLabelX, kExitsLabelY - kFontCellTop, 5 * kFontWidth, kFontHeight, 0);
	drawText(kExitsLabelX, kExitsLabelY, "Exits", 15);
	drawText(kCommandsLabelX, kCommandsLabelY, "Commands", 15);
}

void GraphicsManager::renderRoomName(const Common::String &name) {
	drawText(0, 2, name, 15);
}

void GraphicsManager::renderRoomPicture(const PixImage *pix) {
	if (pix) blitPix(pix, kRoomPicX, kRoomPicY, false);
}

void GraphicsManager::drawExitMarker(const Common::Rect &r) {
	// Draw room's exit markers (white Rects) onto the Exits map
	drawRect(r.left, r.top, r.width(), r.height(), 15);
}

void GraphicsManager::drawSprite(const char *file, int x, int y) {
	PixImage *pix = _engine->getPix(file);
	if (pix)
		blitPix(pix, x, y, false);
}

//AI Opaque sub-rect blit (see graphics.h): the source rectangle
//AI (sx, sy, w, h) is clamped to the pix bounds and drawn at (x, y).
//AI No transparency - color-0 source pixels overwrite the destination
//AI like the original's PSET, which the dealer overlay relies on to
//AI cover the baked-in hooded figure in HOOD.PIX completely.
void GraphicsManager::drawSpritePart(const char *file, int x, int y, int sx, int sy, int w, int h) {
	PixImage *pix = _engine->getPix(file);
	if (!pix || !pix->getPixels())
		return;
	const int pw = pix->getWidth();
	const int ph = pix->getHeight();
	const byte *src = pix->getPixels();
	for (int row = 0; row < h; row++) {
		const int syr = sy + row;
		if (syr < 0 || syr >= ph)
			continue;
		const int dy = y + row;
		if (dy < 0 || dy >= _drawH)
			continue;
		byte *dst = _drawBuf + dy * _drawPitch;
		for (int col = 0; col < w; col++) {
			const int sxc = sx + col;
			if (sxc < 0 || sxc >= pw)
				continue;
			const int dx = x + col;
			if (dx < 0 || dx >= _drawW)
				continue;
			dst[dx] = src[syr * pw + sxc];
		}
	}
}

//AI XOR blit (original BLIT mode 4): palette-index XOR, color-0 pixels
//AI are no-ops - used for the game-2 ghost (GHST1-3, white-on-black
//AI pix) and the room-64 eyes flash, which the original draws with
//AI mode-4 XOR blits (region B, lm 0x51d6-0x53b1 / 0x583b-0x5909).
void GraphicsManager::drawSpriteXor(const char *file, int x, int y) {
	PixImage *pix = _engine->getPix(file);
	if (!pix || !pix->getPixels())
		return;
	int w = pix->getWidth();
	int h = pix->getHeight();
	const byte *src = pix->getPixels();
	for (int row = 0; row < h; row++) {
		int dy = y + row;
		if (dy < 0 || dy >= _drawH)
			continue;
		byte *dst = _drawBuf + dy * _drawPitch;
		for (int col = 0; col < w; col++) {
			int dx = x + col;
			if (dx < 0 || dx >= _drawW)
				continue;
			dst[dx] ^= src[row * w + col];
		}
	}
}

void GraphicsManager::renderCommands(int armedCmd) {
	for (int i = 0; i < kNumCommands; i++) {
		int y = kCommandY + i * kCommandRowH;
		byte color = (i == armedCmd) ? 9 : 15;  // highlight armed in light blue

		// Command names
		drawText(kCommandX, y, kCommandNames[i], color);

		// F-key label (right-aligned at kCommandFKeyRightX); the Quit
		// row has no hotkey.
		if (i < kNumHotkeyCommands) {
			Common::String fkey = Common::String::format("F%d", i + 1);
			int fx = kCommandFKeyRightX - (int)fkey.size() * kFontWidth;
			drawText(fx, y, fkey, color);
		}
	}
}

void GraphicsManager::renderDescription(const Common::String &text) {
	drawTextWrap(kDescX, kDescY, kDescW, text, 15);
}

void GraphicsManager::renderCursor(const PixImage *cursorPix, int x, int y) {
	if (cursorPix && cursorPix->getPixels()) {
		// Draw cursor image with hotspot at top-left
		blitPix(cursorPix, x, y, true);
	} else {
		// Fallback: simple crosshair cursor
		for (int i = -3; i <= 3; i++) {
			if (x + i >= 0 && x + i < _drawW && y >= 0 && y < _drawH)
				_drawBuf[y * _drawPitch + x + i] = 15;
			if (y + i >= 0 && y + i < _drawH && x >= 0 && x < _drawW)
				_drawBuf[(y + i) * _drawPitch + x] = 15;
		}
	}
}

//AI Opens an offscreen frame: all draw primitives render into a w x h
//AI scratch buffer (cleared to 0) until endOffscreen() is called.
void GraphicsManager::beginOffscreen(int w, int h) {
	if (!_scratch || _scratchW != w || _scratchH != h) {
		free(_scratch);
		_scratch = (byte *)calloc(w * h, 1);
		_scratchW = w;
		_scratchH = h;
	} else {
		memset(_scratch, 0, w * h);
	}
	_drawBuf = _scratch;
	_drawPitch = w;
	_drawW = w;
	_drawH = h;
}

//AI Closes the offscreen frame: restores the main framebuffer as the
//AI draw target and nearest-neighbor scale-blits the scratch buffer to
//AI (dstX, dstY) with scale scaleNum/scaleDen (integer ratio, e.g. 7/4).
void GraphicsManager::endOffscreen(int dstX, int dstY, int scaleNum, int scaleDen) {
	_drawBuf = _framebuffer;
	_drawPitch = _pitch;
	_drawW = kScreenWidth;
	_drawH = kScreenHeight;
	if (!_scratch)
		return;
	const int dstW = _scratchW * scaleNum / scaleDen;
	const int dstH = _scratchH * scaleNum / scaleDen;
	for (int dy = 0; dy < dstH; dy++) {
		const int sy = dy * scaleDen / scaleNum;
		if (dstY + dy < 0 || dstY + dy >= kScreenHeight)
			continue;
		byte *dst = _framebuffer + (dstY + dy) * _pitch;
		const byte *src = _scratch + sy * _scratchW;
		for (int dx = 0; dx < dstW; dx++) {
			const int sx = dx * scaleDen / scaleNum;
			if (dstX + dx < 0 || dstX + dx >= kScreenWidth)
				continue;
			dst[dstX + dx] = src[sx];
		}
	}
}

//AI 8x8 BIOS font glyph (font.h kFontData8), drawn into the current
//AI render target. No cell-top offset: mode-7 text rows are exactly
//AI 8px apart and the glyphs fill their 8-row cell.
void GraphicsManager::drawChar8(int x, int y, byte ch, byte color) {
	const byte *rows = nullptr;
	for (int i = 0; i < kNumFont8Chars; i++) {
		if (kFontData8[i].code == ch) {
			rows = kFontData8[i].rows;
			break;
		}
	}
	if (!rows)
		return;
	for (int row = 0; row < kFont8Height; row++) {
		const int dy = y + row;
		if (dy < 0 || dy >= _drawH)
			continue;
		byte bits = rows[row];
		byte *ptr = _drawBuf + dy * _drawPitch;
		for (int col = 0; col < kFont8Width; col++) {
			const int dx = x + col;
			if (dx < 0 || dx >= _drawW)
				continue;
			if (bits & (0x80 >> col))
				ptr[dx] = color;
		}
	}
}

void GraphicsManager::drawText8(int x, int y, const Common::String &text, byte color) {
	//AI Right-margin wrap like the original's console print: a char that
	//AI would cross the render target's right edge continues at column 0
	//AI of the next row. The mode-7 cutscene strings rely on this - the
	//AI proud text pads to exactly one 40-column row so "Thank you!'"
	//AI lands on the next row, and the aunt text spans rows 20-21.
	int cx = x;
	for (uint32 i = 0; i < text.size(); i++) {
		if (cx + kFont8Width > _drawW) {
			cx = 0;
			y += kFont8Height;
		}
		drawChar8(cx, y, text[i], color);
		cx += kFont8Width;
	}
}

void GraphicsManager::flushToScreen() {
	Graphics::Surface *screen = _engine->getSystem()->lockScreen();
	if (screen) {
		byte *dst = (byte *)screen->getPixels();
		int dstPitch = screen->pitch;

		for (int y = 0; y < kScreenHeight; y++) {
			memcpy(dst + y * dstPitch, _framebuffer + y * _pitch, kScreenWidth);
		}

		_engine->getSystem()->unlockScreen();
	}
	_engine->getSystem()->updateScreen();
}

} // End of namespace Lasthalf
