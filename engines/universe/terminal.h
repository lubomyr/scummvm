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

#ifndef UNIVERSE_TERMINAL_H
#define UNIVERSE_TERMINAL_H

#include "common/array.h"
#include "common/rect.h"
#include "universe/graphics.h"
#include "universe/resource.h"
#include "universe/text.h"

namespace Universe {

class UniverseEngine;

/** Screens of computers and signs in the game, which print their texts letter by letter */
class Terminal {
private:
	Common::Array<Frame> _dosPicture;	// Two parts next to each other
	enum { kWidth = 144, kHeight = 128, kLeft = 80, kTop = 32, kTextLeft = 16, kTextTop = 14, kTextWidth = 108, kTextHeight = 96 };

	/** A line of text that the player can click on */
	struct Option {
		int y;
		uint32 page;
		uint32 routine;
		uint32 argument;
	};

	UniverseEngine *_vm;
	byte _pixels[kWidth * kHeight];
	bool _open, _hasOptions;
	Common::Array<Option> _options;
	uint32 _page;		// Position in the list of texts to print, 0 is the end
	uint32 _pos;		// Position in the current text
	int _x, _y;
	byte _color;
	int _delay, _speed;
	int _rows, _firstRow;	// Area to scroll
	int _font;
	bool _oddFrame, _cursorShown;
	uint32 _areas;		// List of areas to click on, with routines
	int _frame;		// Sprite on the screen, or -1
	Common::Point _framePos;

	/** Read from the texts of the scene. Negative positions are in the memory of the scene, which is before them */
	byte byteAt(uint32 pos) const;
	uint32 longAt(uint32 pos) const;
	void scroll(bool clear);
	void newLine();
	void print();
	void printCharacters();
	void control(byte code, const byte *args, uint32 argsPos);
	void click();

public:
	Terminal(UniverseEngine *vm);

	/** Start with the texts of the current action. Returns false for other addresses */
	bool call(uint32 address);
	bool isMode(uint32 address) const;
	/** Start with a list of texts, by position in the texts of the scene */
	void open(uint32 list, bool hasOptions);
	/** Go on with another list of texts and without the sprite */
	void showPage(uint32 list);
	void update();
	void close();
	void reset() { _open = false; }
	void draw(byte *canvas) const;
};

} // End of namespace Universe

#endif
