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

#ifndef UNIVERSE_STARMAP_H
#define UNIVERSE_STARMAP_H

#include "common/rect.h"
#include "universe/resource.h"

namespace Universe {

class UniverseEngine;

/** The map in the car, where the player reads about places and chooses the next one */
class StarMap {
public:
	// Modes of the interface, by address of the original routines
	enum { kModeBrowse = 0x784f4, kModeRead = 0x786ac, kModeChoose = 0x7897a, kButtonCourse = 0x7892c };

private:
	enum {
		kWidth = 256, kHeight = 219, kPlanes = 5, kPlaneSize = kWidth / 8 * kHeight,
		kViewLeft = 40, kViewTop = 24, kViewWidth = 112, kViewHeight = 94,
		kMaxX = 143, kMaxY = 125, kPlaceSize = 20, kFirstText = 0x8000 + 16
	};

	UniverseEngine *_vm;
	ByteArray _map, _pictures;

	void draw();
	void clear();
	void showText(const byte *text);
	bool scroll();
	/** Address of the place below the mouse, or 0 */
	uint32 findPlace() const;
	void browse();
	void choose();

public:
	StarMap(UniverseEngine *vm);

	void open();
	/** Run a mode or button of the map. Returns false for other addresses */
	bool call(uint32 address);
};

} // End of namespace Universe

#endif
