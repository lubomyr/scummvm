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

#ifndef UNIVERSE_DOSSTORY_H
#define UNIVERSE_DOSSTORY_H

#include "common/language.h"
#include "universe/graphics.h"

namespace Universe {

class UniverseEngine;

/** What happens before and after the game in the DOS version, which has pictures of its own for it */
class DosStory {
private:
	enum {
		kColorBytes = 256 * 3, kPixels = kScreenWidth * kScreenHeight, kBookFiles = 3, kPageFiles = 3, kTurnMasks = 6,
		kStars = 100
	};
	typedef Common::Array<Frame> Pictures;
	struct Star {
		int x, y, speed;	// In 1/16 pixels downwards
	};

	UniverseEngine *_vm;
	ByteArray _texts;
	Pictures _font;
	Pictures _turn[kBookFiles], _pages[kPageFiles];
	ByteArray _masks[kTurnMasks];
	ByteArray _book;	// Without anything on its pages
	// The original draws into two buffers in turn, and has another one for what is under the moving pictures
	ByteArray _shown, _back, _base;
	byte _colors[kColorBytes];	// With 6 bits, as the files have more than the hardware shows
	byte _shownColors[kColorBytes];
	Star _stars[2][kStars];
	int _starList;
	int _time;
	bool _skipped;
	bool _closing;

	bool load(Common::Language language);
	bool loadPicture(const Common::String &name, ByteArray &pixels, bool useColors);

	/** Returns false if the player does not want to see more. The time is in 1/60 seconds */
	bool wait(int ticks);
	/** The player may click to go on earlier */
	void waitForReader(int ticks);
	void applyColors();
	void fadeIn();
	void fadeOut(int count = kColorBytes);
	void close();
	/** Show what was drawn. The next picture is drawn into the one before */
	void flip();

	static void drawPicture(ByteArray &pixels, const Frame &picture, int left, int top);
	/** Draw a text with its position and size in front of it */
	void drawText(ByteArray &pixels, int num) const;
	/** Prepare two pages of the book */
	void makeSpread(int num);
	void turnPage();
	/** Pictures on the right half of the screen that contain only what changes */
	void drawChange(const Pictures &pictures, int num);
	void initStars();
	void moveStars();
	void plotStar(int x, int y, byte color);

	void showLogo();
	void showTitle();
	void showTravel();
	void showFall();
	void showCredits();

public:
	DosStory(UniverseEngine *vm);

	/** How Boris gets to the other world */
	void showIntro(Common::Language language);
	/** How he returns, and who made the game */
	void showEpilogue(Common::Language language);
};

} // End of namespace Universe

#endif
