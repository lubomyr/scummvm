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

#ifndef UNIVERSE_STORY_H
#define UNIVERSE_STORY_H

#include "common/language.h"
#include "universe/graphics.h"

namespace Universe {

class UniverseEngine;

/** The program that shows what happens before and after the game, with the book in which Boris tells about it */
class Story {
private:
	enum {
		kColors = 32, kSpreads = 2, kBookPlanes = 5, kPixels = kScreenWidth * kScreenHeight,
		kPageLeft = 64, kPageWidth = 240, kMaskSize = kPageWidth / 8 * kScreenHeight, kMasksPerSide = 6,
		kStars = 100
	};
	struct Star {
		int x, y, speed;
	};

	UniverseEngine *_vm;
	ByteArray _program;	// Contains the texts and some tables
	ByteArray _data;	// Animations and pictures of the book
	ByteArray _texts;
	ByteArray _planes[2];	// Drawn in turn
	ByteArray _book[2];
	int _last;		// Number of the buffer that was drawn last
	int _lastBook;
	uint16 _colors[kColors];
	uint16 _bookColors[kColors];
	byte _spreads[kSpreads][kPixels];	// Texts and pictures before and after a page is turned
	Star _stars[kStars];
	Common::Array<uint32> _starPixels[2];
	int _starList;
	int _volume, _targetVolume;
	bool _skipped;
	bool _closing;

	bool load(Common::Language language);
	uint16 word(uint32 address) const;
	uint32 dword(uint32 address) const { return ((uint32)word(address) << 16) | word(address + 2); }
	const byte *text(int num) const;

	void applyColors();
	void getColors(const ByteArray &data, uint32 pos, uint16 *colors) const;
	/** Change the colors step by step */
	void fade(const uint16 *colors, int stepTime, int count = kColors);
	void fadeOut(int count = kColors);
	/** Returns false if the player does not want to see more. The time is in 1/50 seconds */
	bool wait(int frames);
	/** The player may click to go on earlier */
	void waitForReader();
	void startMusic(int volume);
	void close();

	bool setPicture(const ByteArray &picture, int planeCount);
	void play(const ByteArray &data, uint32 pos, int planeCount, bool hasStars = false);
	void initStars();
	void moveStars(ByteArray &planes);

	void drawBlock(byte *spread, uint32 pos, int left, int top, int width, int height) const;
	void makeSpread(int num, uint32 address);
	void addTitle();
	void drawBook(int step);
	void turnPage();
	void scrollText(int num, bool isCentered);

	void showTravel();

public:
	Story(UniverseEngine *vm);

	/** How Boris gets to the other world */
	void showIntro(Common::Language language);
	/** How he returns, and who made the game */
	void showEpilogue(Common::Language language);
};

} // End of namespace Universe

#endif
