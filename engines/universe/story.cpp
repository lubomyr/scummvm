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

#include "audio/mixer.h"
#include "common/endian.h"
#include "common/textconsole.h"
#include "universe/story.h"
#include "universe/universe.h"

namespace Universe {

enum {
	kProgramBase = 0x70000,	// Address the original loads the program to
	kTextFiles = 0x71b60,
	kSpreadList = 0x718f2,	// Ends with 0
	kTitleSpread = 0x71926,
	kLastSpread = 0x719c0,
	kReturnSpread = 0x719ca,
	kSuitSpread = 0x719d6,
	kPageSteps = 0x719e2,	// Which part of the pages can be seen at every step
	kPageStepCount = 43,
	kStarColors = 0x71b10,

	// Positions in BOOK.DAT
	kPageTurn = 0,
	kPageMasks = 25748,
	kMachineAnimation = 97748,
	kTravelAnimation = 107850,
	kCreditsAnimation = 119542,
	kTitlePicture = 180922,
	kSpacePicture = 258682,
	kMachinePicture = 270930,
	kCreditsPicture = 283072,
	kTravelStarsAnimation = 285738,

	kMusicTune = 71,
	kFrameTime = 6,
	kFullVolume = 63
};

static const char *const kMusicFile = "TITLE.NP";

Story::Story(UniverseEngine *vm) : _vm(vm), _last(0), _lastBook(1), _starList(0), _volume(0), _targetVolume(0),
	_skipped(false), _closing(false) {
	memset(_colors, 0, sizeof(_colors));
	memset(_bookColors, 0, sizeof(_bookColors));
	memset(_spreads, 0, sizeof(_spreads));
	memset(_stars, 0, sizeof(_stars));
}

uint16 Story::word(uint32 address) const {
	const uint32 pos = address - kProgramBase;
	return address >= kProgramBase && pos + 2 <= _program.size() ? READ_BE_UINT16(&_program[pos]) : 0;
}

bool Story::load(Common::Language language) {
	_program = loadPackedFile("INTRO.PRG");
	enum { kMinDataSize = kTravelStarsAnimation + 6 };
	const uint32 pos = dword(kTextFiles + TextManager::languageNumber(language) * 4) - kProgramBase;
	if (pos < _program.size())
		_texts = unpackRNC(_program, pos);
	// Texts must stay readable even if the terminator is missing
	for (int i = 0; i < 5; ++i)
		_texts.push_back(0);

	_data = loadPackedFile("BOOK.DAT");
	_book[0] = loadPackedFile("BOOK.PAK");
	if (_texts.size() < 100 || _data.size() < kMinDataSize || _book[0].size() < kBookPlanes * PlaneAnimation::kPlaneSize + kColors * 2) {
		warning("The files of the story are missing");
		return false;
	}
	getColors(_book[0], kBookPlanes * PlaneAnimation::kPlaneSize, _bookColors);
	_book[0].resize(PlaneAnimation::kPictureSize);
	_book[1] = _book[0];
	return true;
}

const byte *Story::text(int num) const {
	const uint32 pos = READ_BE_UINT32(&_texts[num * 4]);
	return &_texts[pos < _texts.size() - 5 ? pos : _texts.size() - 5];
}

void Story::applyColors() {
	// The other colors are half as bright, as the Amiga makes them
	uint16 colors[kColors * 2];
	for (int i = 0; i < kColors; ++i) {
		colors[i] = _colors[i];
		colors[i + kColors] = (_colors[i] >> 1) & 0x777;
	}
	_vm->_palette.setColors(colors, kColors * 2, _vm->screenFormat());
}

void Story::getColors(const ByteArray &data, uint32 pos, uint16 *colors) const {
	for (int i = 0; i < kColors; ++i)
		colors[i] = pos + i * 2 + 2 <= data.size() ? READ_BE_UINT16(&data[pos + i * 2]) : 0;
}

bool Story::wait(int frames) {
	enum { kVolumeStep = 2 };
	while (frames-- > 0 && !_skipped) {
		if (_volume != _targetVolume) {
			_volume += CLIP<int>(_targetVolume - _volume, -kVolumeStep, kVolumeStep);
			_vm->_music.setVolume(_volume * Audio::Mixer::kMaxChannelVolume / kFullVolume);
		}
		const bool goesOn = _vm->showGameFrame();
		_skipped = _closing ? _vm->interrupted() : !goesOn;
	}
	return !_skipped;
}

void Story::startMusic(int volume) {
	_vm->_music.playFile(_vm->executable(), kMusicFile, kMusicTune);
	_volume = volume;
	_targetVolume = kFullVolume;
	_vm->_music.setVolume(_volume * Audio::Mixer::kMaxChannelVolume / kFullVolume);
}

/** Also after the player has left the story */
void Story::close() {
	_closing = true;
	_skipped = _vm->interrupted();
	_targetVolume = 0;
	fadeOut();
	_vm->_music.stop();
}

void Story::waitForReader() {
	enum { kReadingTime = 750 };
	for (int i = 0; i < kReadingTime && wait(1); ++i) {
		if (_vm->clicked() || _vm->rightClicked())
			break;
	}
}

void Story::fade(const uint16 *colors, int stepTime, int count) {
	for (int step = 0; step < 16 && wait(stepTime); ++step) {
		for (int i = 0; i < count; ++i) {
			for (int unit = 1; unit < 0x1000; unit <<= 4) {
				const int from = _colors[i] & (15 * unit), to = colors[i] & (15 * unit);
				if (from != to)
					_colors[i] += from < to ? unit : -unit;
			}
		}
		applyColors();
	}
}

void Story::fadeOut(int count) {
	uint16 black[kColors] = { 0 };
	fade(black, 2, count);
}

bool Story::setPicture(const ByteArray &picture, int planeCount) {
	if (picture.size() < (uint)planeCount * PlaneAnimation::kPlaneSize)
		return false;
	for (int i = 0; i < 2; ++i) {
		_planes[i] = picture;
		_planes[i].resize(PlaneAnimation::kPictureSize);
	}
	_last = 1;
	PlaneAnimation::convert(picture, planeCount, _vm->_canvas);
	return true;
}

void Story::play(const ByteArray &data, uint32 pos, int planeCount, bool hasStars) {
	PlaneAnimation animation(data, pos);
	for (int frame = 0; frame < animation.frameCount() && !_skipped; ++frame) {
		_last ^= 1;
		animation.drawFrame(_planes[_last]);
		if (hasStars)
			moveStars(_planes[_last]);
		PlaneAnimation::convert(_planes[_last], planeCount, _vm->_canvas);
		wait(kFrameTime);
	}
}

void Story::initStars() {
	for (int i = 0; i < kStars; ++i) {
		_stars[i].x = _vm->getRandomNumber(255) | 1;
		if (_vm->getRandomNumber(1))
			_stars[i].x = -_stars[i].x;
		_stars[i].y = _vm->getRandomNumber(255) | 1;
		_stars[i].speed = _vm->getRandomNumber(15);
	}
	_starPixels[0].clear();
	_starPixels[1].clear();
	_starList = 0;
}

/** They fly up. The ones from the last but one picture are in the same buffer, and are removed first */
void Story::moveStars(ByteArray &planes) {
	enum { kPlane = 1, kSize = PlaneAnimation::kPlaneSize };
	_starList ^= 1;
	Common::Array<uint32> &pixels = _starPixels[_starList];
	for (uint i = 0; i < pixels.size(); ++i) {
		const byte mask = ~(0x80 >> (pixels[i] & 7));
		planes[kPlane * kSize + (pixels[i] >> 3)] &= mask;
		planes[(kPlane + 1) * kSize + (pixels[i] >> 3)] &= mask;
	}
	pixels.clear();
	for (int i = 0; i < kStars; ++i) {
		Star &star = _stars[i];
		star.y -= star.speed;
		if (star.y < 0)
			star.y += kScreenHeight;
		const int x = star.x + kScreenWidth / 2;
		if (x < 0 || x >= kScreenWidth || star.y >= kScreenHeight)
			continue;
		const uint32 pixel = star.y * kScreenWidth + x;
		pixels.push_back(pixel);
		planes[kPlane * kSize + (pixel >> 3)] |= 0x80 >> (pixel & 7);
	}
}

void Story::drawBlock(byte *spread, uint32 pos, int left, int top, int width, int height) const {
	const uint32 planeSize = width / 8 * height;
	if (pos + kBookPlanes * planeSize > _data.size())
		return;
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			byte color = 0;
			for (int plane = 0; plane < kBookPlanes; ++plane) {
				if (_data[pos + plane * planeSize + y * width / 8 + x / 8] & (0x80 >> (x & 7)))
					color |= 1 << plane;
			}
			if (left + x < kScreenWidth && top + y < kScreenHeight)
				spread[(top + y) * kScreenWidth + left + x] = color;
		}
	}
}

/** Two pages of the book, with texts and maybe a picture */
void Story::makeSpread(int num, uint32 address) {
	enum { kPictureWidth = 192, kPictureHeight = 120, kEnd = 0xffff, kTextColor = 10 };
	byte *spread = _spreads[num];
	memset(spread, 0, kPixels);
	const uint32 picture = dword(address);
	if (picture)
		drawBlock(spread, picture, word(address + 4), word(address + 6), kPictureWidth, kPictureHeight);

	Bitmap bitmap(spread, kScreenWidth, kScreenHeight);
	for (address += 8; word(address) != kEnd && address < kProgramBase + _program.size(); address += 2) {
		const byte *t = text(word(address));
		if (!TextManager::hasPrefix(t))
			continue;
		const int x = t[0] * 8, y = t[1] * 8, width = (t[2] - 2) * 8;
		_vm->_text.print(bitmap, t, Common::Rect(x, y, x + width, y + t[3]), width, kTextColor);
	}
}

/** The masks tell what can be seen of the old and of the new pages */
void Story::drawBook(int step) {
	PlaneAnimation::convert(_book[_lastBook], kBookPlanes, _vm->_canvas);
	for (int side = 0; side < kSpreads; ++side) {
		const int num = word(kPageSteps + (side * kPageStepCount + step) * 2);
		if (!num || num > kMasksPerSide)
			continue;
		const uint32 mask = kPageMasks + (side * kMasksPerSide + num - 1) * kMaskSize;
		for (int y = 0; y < kScreenHeight; ++y) {
			for (int x = 0; x < kPageWidth; ++x) {
				const int pos = y * kScreenWidth + kPageLeft + x;
				if (_spreads[side][pos] && (_data[mask + y * kPageWidth / 8 + x / 8] & (0x80 >> (x & 7))))
					_vm->_canvas[pos] = _spreads[side][pos];
			}
		}
	}
}

void Story::turnPage() {
	PlaneAnimation animation(_data, kPageTurn);
	for (int step = 0; step < animation.frameCount() && !_skipped; ++step) {
		_lastBook ^= 1;
		animation.drawFrame(_book[_lastBook]);
		drawBook(MIN<int>(step, kPageStepCount - 1));
		wait(kFrameTime);
	}
	_book[1] = _book[0];
	_lastBook = 1;
}

/** The text is above the picture in a bit plane of its own */
void Story::scrollText(int num, bool isCentered) {
	enum { kPlane = 16, kLineHeight = 8, kColumns = kScreenWidth / 8, kLeft = 2, kStepTime = 2, kPauseCode = 1 };
	byte line[kScreenWidth * kLineHeight];
	memset(line, 0, sizeof(line));
	const byte *t = text(num);
	int row = 0, pause = 0;
	byte *canvas = _vm->_canvas;
	while (wait(kStepTime)) {
		if (pause) {
			--pause;
			continue;
		}
		for (int i = 0; i < kPixels; ++i) {
			const byte next = i < kPixels - kScreenWidth ? canvas[i + kScreenWidth] & kPlane
				: line[row * kScreenWidth + i % kScreenWidth];
			canvas[i] = (canvas[i] & ~kPlane) | next;
		}
		if (++row < kLineHeight)
			continue;

		row = 0;
		memset(line, 0, sizeof(line));
		Common::String s;
		while (*t && *t != '\n') {
			if (*t == kPauseCode && t[1]) {
				pause = t[1];
				t += 2;
			} else {
				s += (char)*t++;
			}
		}
		if (*t)
			++t;
		const byte *chars = (const byte *)s.c_str();
		const int column = isCentered ? MAX(kColumns - _vm->_text.lineWidth(chars) / 8, 0) / 2 : kLeft;
		_vm->_text.print(Bitmap(line, kScreenWidth, kLineHeight), chars, Common::Rect(column * 8, 0, kScreenWidth, kLineHeight),
			kScreenWidth - 16, kPlane);
		if (!*t)
			break;
	}
}

void Story::addTitle() {
	enum { kLeft = 80, kTop = 16, kWidth = 192, kHeight = 48 };
	drawBlock(_spreads[0], kTitlePicture, kLeft, kTop, kWidth, kHeight);
}

/** Boris presses something, and flies to another world */
void Story::showTravel() {
	enum { kGrey = 0x111 };
	fadeOut(16);

	const ByteArray picture = unpackRNC(_data, kSpacePicture);
	uint16 colors[kColors];
	getColors(picture, PlaneAnimation::kPictureSize, colors);
	if (!wait(2) || !setPicture(picture, kBookPlanes))
		return;
	for (int i = 0; i < kColors; ++i)
		_colors[i] = i / 2 * kGrey;
	applyColors();
	fade(colors, 8);
	play(_data, kTravelAnimation, kBookPlanes);
	fadeOut();
	if (_skipped)
		return;

	setPicture(ByteArray(PlaneAnimation::kPictureSize), kBookPlanes);
	initStars();
	moveStars(_planes[0]);
	for (int i = 0; i < kColors; ++i)
		colors[i] = word(kStarColors + i * 2);
	fade(colors, 2);
	play(_data, kTravelStarsAnimation, kBookPlanes, true);
}

void Story::showIntro(Common::Language language) {
	enum { kPause = 50 };
	const ByteArray picture = loadPackedFile("INTRO.PAK"), changes = loadPackedFile("INTRO.DAT");
	if (!load(language) || !setPicture(picture, PlaneAnimation::kPlanes))
		return;

	getColors(picture, PlaneAnimation::kPictureSize, _colors);
	applyColors();
	startMusic(kFullVolume);
	wait(kPause);
	play(changes, 0, PlaneAnimation::kPlanes);
	// The original asks for the language here
	wait(kPause);
	fadeOut();

	makeSpread(0, kTitleSpread);
	addTitle();
	makeSpread(1, dword(kSpreadList));
	drawBook(0);
	fade(_bookColors, 2);
	for (uint32 list = kSpreadList; !_skipped; list += 4) {
		waitForReader();
		turnPage();
		if (!dword(list + 4))
			break;
		makeSpread(0, dword(list));
		makeSpread(1, dword(list + 4));
	}
	if (!_skipped)
		showTravel();
	close();
}

void Story::showEpilogue(Common::Language language) {
	enum { kPause = 50, kGrey = 0x111, kCreditColor = 0xffc, kCredits = 13, kMoreCredits = 14 };
	if (!load(language))
		return;
	const ByteArray machine = unpackRNC(_data, kMachinePicture);
	if (!setPicture(machine, kBookPlanes))
		return;

	// Boris is back in the machine of his uncle
	getColors(machine, kBookPlanes * PlaneAnimation::kPlaneSize, _colors);
	applyColors();
	startMusic(0);
	play(_data, kMachineAnimation, kBookPlanes);
	wait(kPause);
	uint16 colors[kColors];
	for (int i = 0; i < kColors; ++i)
		colors[i] = i / 2 * kGrey;
	fade(colors, 8);

	// It turns into the last picture of the book
	makeSpread(0, kLastSpread);
	makeSpread(1, kReturnSpread);
	if (!_skipped) {
		for (int i = 0; i < kColors; ++i)
			_colors[i] = i < 16 ? 0 : (i - 16) * kGrey;
		applyColors();
		drawBook(0);
		fade(_bookColors, 8);
	}
	turnPage();
	waitForReader();
	makeSpread(0, kReturnSpread);
	makeSpread(1, kSuitSpread);
	turnPage();
	waitForReader();
	fadeOut();

	if (!_skipped) {
		memset(_vm->_canvas, 0, kPixels);
		_colors[16] = kCreditColor;
		applyColors();
		scrollText(kCredits, true);
		_colors[16] = 0;
	}
	const ByteArray picture = unpackRNC(_data, kCreditsPicture);
	if (!_skipped && setPicture(picture, kBookPlanes)) {
		getColors(picture, PlaneAnimation::kPictureSize, colors);
		applyColors();
		fade(colors, 2);
		play(_data, kCreditsAnimation, kBookPlanes);
		scrollText(kMoreCredits, false);
		// The original stops here
		_targetVolume = 0;
		while (wait(1) && !_vm->clicked() && !_vm->rightClicked()) {
		}
	}
	close();
}

} // End of namespace Universe
