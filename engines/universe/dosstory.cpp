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

#include "common/endian.h"
#include "common/textconsole.h"
#include "universe/dosstory.h"
#include "universe/universe.h"

namespace Universe {

enum {
	kFirstSpreads = 12,		// Before the game. The last one shows only a picture
	kMachineSpread = 11,
	kReturnSpread = 12,
	kLastSpread = 15,
	kChangeLeft = 150,
	kChangeTime = 6,
	kLastColor = 224	// The pictures of the book do not use this one, so it can replace the last one
};

DosStory::DosStory(UniverseEngine *vm) : _vm(vm), _starList(0), _time(0), _skipped(false), _closing(false) {
	memset(_colors, 0, sizeof(_colors));
	memset(_shownColors, 0, sizeof(_shownColors));
	memset(_stars, 0, sizeof(_stars));
	_shown.resize(kPixels);
	_back.resize(kPixels);
	_base.resize(kPixels);
	_book.resize(kPixels);
}

bool DosStory::loadPicture(const Common::String &name, ByteArray &pixels, bool useColors) {
	byte colors[kColorBytes];
	pixels.resize(kPixels);
	if (!_vm->_dosGraphics.loadPicture(name, &pixels[0], colors)) {
		warning("The picture %s is missing", name.c_str());
		return false;
	}
	if (useColors) {
		for (int i = 0; i < kColorBytes; ++i)
			_colors[i] = colors[i] >> 2;
		memcpy(&_colors[kLastColor * 3], &_colors[255 * 3], 3);
	}
	return true;
}

bool DosStory::load(Common::Language language) {
	static const char *const kExtensions[] = { "ENG", "FRE", "GER", "ITA" };
	enum { kMinTextSize = 32 };
	DosGraphics &graphics = _vm->_dosGraphics;
	_texts = graphics.archive().read(Common::String("INTR_TXT.") + kExtensions[TextManager::languageNumber(language)]);
	if (_texts.size() < kMinTextSize)
		return false;
	// Texts must stay readable even if the terminator is missing
	for (int i = 0; i < 5; ++i)
		_texts.push_back(0);

	if (!graphics.loadPictures("FONT.MCV", _font))
		return false;
	for (int i = 0; i < kBookFiles; ++i) {
		if (!graphics.loadPictures(Common::String::format("BOOK%d.MCV", i + 1), _turn[i]))
			return false;
	}
	for (int i = 0; i < kPageFiles; ++i) {
		if (!graphics.loadPictures(Common::String::format("PAGE%d.MCV", i + 1), _pages[i], kLastColor))
			return false;
	}
	for (int i = 0; i < kTurnMasks; ++i) {
		if (!loadPicture(Common::String::format("MASK2%d.LBM", i + 1), _masks[i], false))
			return false;
	}
	return true;
}

bool DosStory::wait(int ticks) {
	enum { kTicksPerSecond = 60, kFramesPerSecond = 50 };
	_time += ticks * kFramesPerSecond;
	for (; _time >= kTicksPerSecond && !_skipped; _time -= kTicksPerSecond) {
		const bool goesOn = _vm->showGameFrame();
		_skipped = _closing ? _vm->interrupted() : !goesOn;
	}
	return !_skipped;
}

void DosStory::waitForReader(int ticks) {
	while (ticks-- > 0 && wait(1)) {
		if (_vm->clicked() || _vm->rightClicked())
			break;
	}
}

void DosStory::applyColors() {
	_vm->_dosGraphics.setColors(_shownColors, _vm->screenFormat());
}

void DosStory::fadeIn() {
	memset(_shownColors, 0, sizeof(_shownColors));
	for (bool changed = true; changed && !_skipped;) {
		changed = false;
		for (int i = 0; i < kColorBytes; ++i) {
			if (_shownColors[i] < _colors[i]) {
				_shownColors[i] = MIN<int>(_shownColors[i] + MAX(_colors[i] >> 4, 1), _colors[i]);
				changed = true;
			}
		}
		applyColors();
		wait(1);
	}
}

void DosStory::fadeOut(int count) {
	for (bool changed = true; changed && !_skipped;) {
		changed = false;
		for (int i = 0; i < count; ++i) {
			if (_shownColors[i]) {
				--_shownColors[i];
				changed = true;
			}
		}
		applyColors();
		wait(1);
	}
}

/** Also after the player has left the story */
void DosStory::close() {
	_closing = true;
	_skipped = _vm->interrupted();
	_vm->_music.fadeOut();
	fadeOut();
	_vm->_music.stop();
}

void DosStory::flip() {
	SWAP(_shown, _back);
	_vm->_dosGraphics.startFrame(_vm->_canvas, &_shown[0]);
}

void DosStory::drawPicture(ByteArray &pixels, const Frame &picture, int left, int top) {
	Bitmap bitmap(&pixels[0], kScreenWidth, pixels.size() / kScreenWidth);
	for (int y = 0; y < picture.height; ++y) {
		for (int x = 0; x < picture.width; ++x) {
			const byte color = picture.pixels[y * picture.width + x];
			if (color != kTransparent)
				bitmap.plot(left + x, top + y, color);
		}
	}
}

/** The number of a letter in the fonts */
static uint glyphNumber(byte c) {
	const byte kSharpS = 0xe1, kSharpSGlyph = 0x7f;
	return (c == kSharpS ? kSharpSGlyph : c) - 32;
}

static int glyphWidth(const Common::Array<Frame> &font, byte c) {
	const uint num = glyphNumber(c);
	if (num >= font.size())
		return 0;
	const Frame &glyph = font[num];
	int width = 0;
	for (uint i = 0; i < glyph.pixels.size(); ++i) {
		if (glyph.pixels[i] != kTransparent)
			width = MAX<int>(width, i % glyph.width + 1);
	}
	return width;
}

enum { kLineHeight = 8, kSpaceWidth = 4 };

void DosStory::drawText(ByteArray &pixels, int num) const {
	const uint pos = READ_LE_UINT16(&_texts[num * 2]);
	if (!pos || pos >= _texts.size() - 5)
		return;
	const byte *text = &_texts[pos];
	const int left = text[0] * 8, top = text[1] * 8, width = text[2] * 8, height = text[3];
	text += 4;

	int x = 0, y = 0;
	bool newWord = true;
	while (*text && y <= height) {
		if (newWord) {
			int end = x;
			for (const byte *c = text; *c > ' ' && *c != '-'; ++c)
				end += glyphWidth(_font, *c);
			if (end > width) {
				x = 0;
				y += kLineHeight;
			}
			newWord = false;
			continue;
		}
		const byte c = *text++;
		if (c == '\n') {
			x = 0;
			y += kLineHeight;
		} else if (c == ' ') {
			x += kSpaceWidth;
			newWord = true;
		} else if (c > ' ') {
			if (glyphNumber(c) < _font.size())
				drawPicture(pixels, _font[glyphNumber(c)], left + x, top + y);
			x += glyphWidth(_font, c) + 1;
			newWord = c == '-';
		}
	}
}

void DosStory::makeSpread(int num) {
	static const struct {
		int spread, file, picture, left, top;
	} kPictures[] = {
		{ 0, 0, 0, 92, 16 }, { 2, 0, 1, 92, 16 }, { 6, 1, 0, 92, 16 }, { 9, 1, 1, 92, 16 },
		{ kMachineSpread, 2, 0, 84, 30 }, { kReturnSpread, 2, 1, 84, 30 }, { kLastSpread, 2, 2, 96, 51 }
	};
	_base = _book;
	for (int i = 0; i < ARRAYSIZE(kPictures); ++i) {
		const Pictures &pictures = _pages[kPictures[i].file];
		if (kPictures[i].spread == num && kPictures[i].picture < (int)pictures.size())
			drawPicture(_base, pictures[kPictures[i].picture], kPictures[i].left, kPictures[i].top);
	}
	// The next text has no position, as it is the one of the credits
	if (num > 0 && num < kLastSpread)
		drawText(_base, num - 1);
}

void DosStory::turnPage() {
	// The original wants half the time, but the computers of its time needed more to draw this
	enum { kSteps = 18, kStrips = 4, kStripWidth = kScreenWidth / kStrips, kStepTime = 4 };
	static const int kFirstSteps[kBookFiles + 1] = { 0, 9, 13, kSteps };
	for (int step = 0, file = 0; step < kSteps && !_skipped; ++step) {
		if (step >= kFirstSteps[file + 1])
			++file;
		if (step > 0) {
			const ByteArray &mask = _masks[MIN<int>(step - 1, kTurnMasks - 1)];
			for (int i = 0; i < kPixels; ++i) {
				if (mask[i])
					_back[i] = _base[i];
			}
		}
		for (int strip = 0; strip < kStrips; ++strip) {
			const uint num = (step - kFirstSteps[file]) * kStrips + strip;
			if (num < _turn[file].size())
				drawPicture(_back, _turn[file][num], strip * kStripWidth, 0);
		}
		flip();
		wait(kStepTime);
	}
	_back = _base;
	flip();
	_back = _base;
}

void DosStory::drawChange(const Pictures &pictures, int num) {
	// The buffer contains the picture before the last one
	for (int i = MAX(num - 1, 0); i <= num && i < (int)pictures.size(); ++i)
		drawPicture(_back, pictures[i], kChangeLeft, 0);
	flip();
}

void DosStory::showLogo() {
	enum { kLogoTime = 200 };
	if (!loadPicture("LOGO.LBM", _back, true))
		return;
	flip();
	fadeIn();
	wait(kLogoTime);
	fadeOut();
}

/** The name of the game comes flying. Every picture contains what is different from the last one */
void DosStory::showTitle() {
	enum { kPictures = 47, kPictureTime = 8 };
	memset(&_shown[0], 0, kPixels);
	ByteArray picture;
	for (int num = 0; num < kPictures && !_skipped; ++num) {
		if (!loadPicture(Common::String::format("INTR%02d.LBM", num), picture, !num))
			break;
		_back = _shown;
		for (int i = 0; i < kPixels; ++i) {
			if (picture[i])
				_back[i] = picture[i];
		}
		flip();
		if (!num)
			fadeIn();
		wait(kPictureTime);
	}
	// The original asks for the language here
	fadeOut();
}

/** Boris presses something */
void DosStory::showTravel() {
	enum { kBookColors = 16, kPictures = 29 };
	// Only the picture of the machine is left
	fadeOut(kBookColors * 3);
	if (_skipped)
		return;
	memset(&_back[0], 0, kPixels);
	if (_pages[2].size() > 1)
		drawPicture(_back, _pages[2][1], 84, 30);
	_base = _back;
	flip();
	_back = _base;

	Pictures pictures;
	if (!_vm->_dosGraphics.loadPictures("ZAP_1.MCV", pictures, kLastColor))
		return;
	for (int num = 0; num < kPictures && !_skipped; ++num) {
		drawChange(pictures, num);
		wait(kChangeTime);
	}
	fadeOut();
}

void DosStory::initStars() {
	enum { kMaxSpeed = 15, kUnits = 4 };
	for (int i = 0; i < kStars; ++i) {
		Star &star = _stars[0][i];
		star.x = _vm->getRandomNumber(kScreenWidth - 1);
		star.y = _vm->getRandomNumber(239) * 16;
		star.speed = _vm->getRandomNumber(kMaxSpeed - 1) * kUnits;
		_stars[1][i] = star;
	}
	_starList = 0;
}

void DosStory::plotStar(int x, int y, byte color) {
	enum { kDarkest = 0x30, kLast = 0x40 };
	if (x < 0 || x >= kScreenWidth || y < 0 || y >= kScreenHeight)
		return;
	byte &pixel = _back[y * kScreenWidth + x];
	if (!pixel || (pixel > kDarkest && pixel < kLast))
		pixel = color;
}

/** They fly up. There are two lists, as there are two buffers from which they have to be removed */
void DosStory::moveStars() {
	enum { kFirstColor = 0x30, kHeight = 240 };
	_starList ^= 1;
	Star *const stars = _stars[_starList];
	for (int i = 0; i < kStars; ++i) {
		plotStar(stars[i].x, stars[i].y >> 4, 0);
		stars[i].y -= stars[i].speed;
		if (stars[i].y < 0)
			stars[i].y += kHeight * 16;
	}
	for (int i = 0; i < kStars; ++i)
		plotStar(stars[i].x, stars[i].y >> 4, kFirstColor + (stars[i].speed >> 2));
}

void DosStory::showFall() {
	enum { kPictures = 46, kStepsPerPicture = 8 };
	Pictures pictures;
	if (_skipped || !_vm->_dosGraphics.loadPictures("FALL1.MCV", pictures) || !loadPicture("FALLPAL.LBM", _base, true))
		return;
	memset(&_back[0], 0, kPixels);
	memset(&_shown[0], 0, kPixels);
	initStars();
	moveStars();
	flip();
	fadeIn();
	for (int step = 0; step < kPictures * kStepsPerPicture && !_skipped; ++step) {
		moveStars();
		drawChange(pictures, (step + kStepsPerPicture - 1) / kStepsPerPicture);
		wait(1);
	}
	fadeOut();
}

void DosStory::showIntro(Common::Language language) {
	enum { kReadingTime = 1000, kMachineTime = 200 };
	if (!load(language))
		return;
	_vm->_music.playStory(_vm->executable(), false);
	_vm->_music.fadeIn(true);
	showLogo();
	if (!_skipped)
		showTitle();

	if (!_skipped && loadPicture("BOOK.LBM", _book, true)) {
		_vm->_music.playStory(_vm->executable(), true);
		makeSpread(0);
		_back = _base;
		flip();
		_back = _base;
		fadeIn();
		for (int spread = 0; spread < kFirstSpreads && !_skipped; ++spread) {
			if (spread) {
				makeSpread(spread);
				turnPage();
			}
			waitForReader(spread == kMachineSpread ? kMachineTime : kReadingTime);
		}
		if (!_skipped)
			showTravel();
		showFall();
	}
	close();
}

/** The position in the files is the one of a screen with 240 lines, of which those in the middle are shown */
void DosStory::showCredits() {
	enum { kCredits = 14, kHeight = 240, kHidden = (kHeight - kScreenHeight) / 2, kPauseCode = 1, kPauseUnit = 2 };
	Pictures font;
	const uint pos = READ_LE_UINT16(&_texts[kCredits * 2]);
	if (_skipped || pos >= _texts.size() - 5 || !_vm->_dosGraphics.loadPictures("G_FONT.MCV", font))
		return;

	ByteArray page(kScreenWidth * (kHeight + kLineHeight));
	memset(&page[0], 0, page.size());
	memset(&_back[0], 0, kPixels);
	flip();
	fadeIn();
	const byte *text = &_texts[pos];
	while (*text && !_skipped) {
		// The next line is below the screen
		int x = 0;
		bool pause = false;
		for (; *text && *text != '\n'; ++text) {
			if (*text == kPauseCode) {
				pause = true;
				break;
			} else if (*text == ' ') {
				x += kSpaceWidth;
			} else if (*text > ' ' && glyphNumber(*text) < font.size()) {
				drawPicture(page, font[glyphNumber(*text)], x, kHeight);
				x += glyphWidth(font, *text) + 1;
			}
		}
		if (pause) {
			wait(text[1] * kPauseUnit);
			text += text[1] ? 2 : 1;
			continue;
		}
		if (*text)
			++text;
		for (int row = 0; row < kLineHeight && !_skipped; ++row) {
			memmove(&page[0], &page[kScreenWidth], page.size() - kScreenWidth);
			memset(&page[page.size() - kScreenWidth], 0, kScreenWidth);
			memcpy(&_back[0], &page[kHidden * kScreenWidth], kPixels);
			flip();
			wait(1);
		}
	}
}

void DosStory::showEpilogue(Common::Language language) {
	enum { kReadingTime = 1050, kPictures = 25, kClosingPictures = 14, kClosingTime = 8 };
	Pictures pictures;
	if (!load(language) || !loadPicture("BOOK.LBM", _book, true) || !_vm->_dosGraphics.loadPictures("ZAP_2.MCV", pictures, kLastColor))
		return;

	// Boris is back in the machine of his uncle, and the book goes on
	_vm->_music.playStory(_vm->executable(), true);
	makeSpread(kReturnSpread);
	_back = _base;
	if (pictures.size() > kPictures)
		drawPicture(_back, pictures[kPictures], kChangeLeft, 0);
	_base = _back;
	flip();
	_back = _base;
	for (int num = 0; num < kPictures && !_skipped; ++num) {
		drawChange(pictures, num);
		if (!num)
			fadeIn();
		wait(kChangeTime);
	}
	for (int spread = kReturnSpread + 1; spread <= kLastSpread && !_skipped; ++spread) {
		makeSpread(spread);
		turnPage();
		waitForReader(kReadingTime);
	}

	for (int num = 1; num <= kClosingPictures && !_skipped; ++num) {
		if (!loadPicture(Common::String::format("CLOS%04d.LBM", num), _back, true))
			break;
		memcpy(_shownColors, _colors, sizeof(_shownColors));
		applyColors();
		flip();
		wait(kClosingTime);
	}
	fadeOut();
	showCredits();
	close();
}

} // End of namespace Universe
