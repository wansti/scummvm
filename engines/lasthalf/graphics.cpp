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
#include "common/textconsole.h"
#include "graphics/blit.h"
#include "graphics/managed_surface.h"
#include "graphics/paletteman.h"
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
	  _drawH(0) {
	// RoomGraphics animation helpers read the engine's frame counters
	setGameState(&engine->gameState());
}

GraphicsManager::~GraphicsManager() {
	if (_framebuffer) {
		free(_framebuffer);
		_framebuffer = nullptr;
	}
	//AI Offscreen scratch buffer (required only for LH2 ending animation);
	//AI this tree's Surface has no destructor, so free it explicitly
	//AI (Surface::free() is null-safe).
	_scratch.free();
}

bool GraphicsManager::init() {
	_pitch = kScreenWidth;
	_framebuffer = (byte *)calloc(_pitch * kScreenHeight, 1);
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

// Wraps the current render target in a Graphics::Surface for ScummVM to draw
void GraphicsManager::drawTargetSurface(Graphics::Surface &surf) const {
	surf.w = _drawW;
	surf.h = _drawH;
	surf.pitch = _drawPitch;
	surf.format = Graphics::PixelFormat::createFormatCLUT8();
	surf.setPixels(_drawBuf);
}

void GraphicsManager::fillRect(int x, int y, int w, int h, byte color) {
	Graphics::Surface surf;
	drawTargetSurface(surf);
	surf.fillRect(Common::Rect(x, y, x + w, y + h), color);
}

void GraphicsManager::drawRect(int x, int y, int w, int h, byte color) {
	Graphics::Surface surf;
	drawTargetSurface(surf);
	surf.frameRect(Common::Rect(x, y, x + w, y + h), color);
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

	// title logo
	PixImage *title = _engine->getPix("title.pix");
	if (title)
		blitPix(title, 180, 50, false);

	// copyright text at the bottom
	drawText(0, 268, "  For a Hint Booklet to ALL of SoftLab's Adventures, Send Check for $9.95 to:", 15);
	drawText(0, 282, "  SoftLab Laboratories P.O. BOX 4886 San Diego, CA 92164 (C) Copyrighted 1992", 15);
	drawText(0, 310, "Please report any Copyright Violation to SoftLab Laboratories at 1-619-2-TERROR.", 15);

	// animated "II" below logo
	// Original engine blocks until animation is finished
	// here, it can be skipped with mouse button or key press
	if (_gs && _gs->gameID == 2) {
		const LH2State &gs2 = static_cast<const LH2State &>(*_gs);
		for (int row = 0; row < gs2.anim.kTitleAnimRows; row++) {
			for (int col = 0; col < gs2.anim.kTitleAnimCols; col++) {
				byte c = gs2.anim.titleAnimPixels[row * gs2.anim.kTitleAnimCols + col];
				if (c)
					fillRect(gs2.anim.kTitleAnimX0 + col, gs2.anim.kTitleAnimY0 + row, 1, 1, c);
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

// Opaque sub-rect blit
// the source rectangle (sx, sy, w, h) is clamped to the pix bounds and drawn at (x, y).
// Used to draw alternate sprite for blackjack dealer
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

// XOR blit, used for some LH2 animations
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

// Opens an offscreen frame: all draw primitives render into a w x h
// scratch buffer (cleared to 0) until endOffscreen() is called.
void GraphicsManager::beginOffscreen(int w, int h) {
	//AI Scratch is a CLUT8 Graphics::Surface now; create() callocs (zeroed),
	//AI the reuse path memsets like before.
	if (!_scratch.getPixels() || _scratch.w != w || _scratch.h != h) {
		_scratch.free();
		_scratch.create(w, h, Graphics::PixelFormat::createFormatCLUT8());
	} else {
		memset(_scratch.getPixels(), 0, _scratch.pitch * h);
	}
	_drawBuf = (byte *)_scratch.getPixels();
	_drawPitch = _scratch.pitch;
	_drawW = w;
	_drawH = h;
}

//AI restores the main framebuffer as draw target and scale-blits the
//AI scratch buffer to (dstX,dstY) scaleNum/scaleDen via Graphics::scaleBlit
//AI (LH2 ending cutscene). scaleBlit does not clip: the destination rect
//AI must lie fully on screen (the only caller, (40,0) 7/4, always does).
//AI Its 16.16 fixed-point mapping differs from the old integer-division
//AI loop by one source pixel at exact ratio boundaries (every 7th column
//AI at 7/4) - visually indistinguishable.
void GraphicsManager::endOffscreen(int dstX, int dstY, int scaleNum, int scaleDen) {
	_drawBuf = _framebuffer;
	_drawPitch = _pitch;
	_drawW = kScreenWidth;
	_drawH = kScreenHeight;
	if (!_scratch.getPixels())
		return;
	const int dstW = _scratch.w * scaleNum / scaleDen;
	const int dstH = _scratch.h * scaleNum / scaleDen;
	if (dstX < 0 || dstY < 0 || dstX + dstW > kScreenWidth || dstY + dstH > kScreenHeight) {
		warning("endOffscreen: destination rect (%d,%d %dx%d) outside the screen",
			dstX, dstY, dstW, dstH);
		return;
	}
	Graphics::scaleBlit(_framebuffer + dstY * _pitch + dstX,
		(const byte *)_scratch.getPixels(), _pitch, _scratch.pitch,
		dstW, dstH, _scratch.w, _scratch.h,
		Graphics::PixelFormat::createFormatCLUT8());
}

//AI Renders the paper-style LH2 map print page into surf (user-chosen
//AI flow): light background, dark glyphs, content-sized page with a
//AI margin. Same layout as the full-screen view (lasthalf.cpp
//AI renderMapPrintout): 31 lines at 11px leading with the 8x14 font.
//AI The EGA palette is attached so the print dialog's save-as-image
//AI export writes correct colors.
void GraphicsManager::renderMapPrintPage(Graphics::ManagedSurface &surf) {
	const int margin = 16;
	const int leading = 11;
	const int lineCount = 31;  // header + 29 map lines + trailer
	const int maxChars = 35;   // longest ASCII map line
	const int w = maxChars * kFontWidth + 2 * margin;
	const int h = margin + (lineCount - 1) * leading + kFontHeight + margin;
	surf.create(w, h, Graphics::PixelFormat::createFormatCLUT8());
	byte pal[256 * 3];
	_engine->getSystem()->getPaletteManager()->grabPalette(pal, 0, 256);
	surf.setPalette(pal, 0, 256);
	//AI Paper-style page: EGA 15 (white) background, EGA 0 (black) glyphs.
	memset(surf.getPixels(), 15, surf.pitch * surf.h);
	//AI Wrap the page pixels in a plain Surface for the font renderer
	//AI (same ad-hoc wrapper pattern as drawChar).
	Graphics::Surface page;
	page.w = surf.w;
	page.h = surf.h;
	page.pitch = surf.pitch;
	page.format = Graphics::PixelFormat::createFormatCLUT8();
	page.setPixels(surf.getPixels());
	int y = margin;
	drawTextToSurface(page, margin, y, LH2Logic::kMapPrintPrinting, 0);
	y += leading;
	for (int i = 0; i < 29; i++) {
		drawTextToSurface(page, margin, y, LH2Logic::kMapPrintLines[i], 0);
		y += leading;
	}
	drawTextToSurface(page, margin, y, LH2Logic::kMapPrintTrailer, 0);
}

void GraphicsManager::drawTextToSurface(Graphics::Surface &dst, int x, int y, const char *text, byte color) {
	int cx = x;
	for (const char *p = text; *p; p++) {
		_font.drawChar(&dst, (byte)*p, cx, y, color);
		cx += kFontWidth;
	}
}

// Draw the 8x8 font used in the LH2 good ending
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
	// draw right-aligned text with the 8x8 font (LH2 good ending)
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
	_engine->getSystem()->copyRectToScreen(_framebuffer, _pitch, 0, 0, kScreenWidth, kScreenHeight);
	_engine->getSystem()->updateScreen();
}

} // End of namespace Lasthalf
