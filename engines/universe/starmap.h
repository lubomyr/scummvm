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

/** A map on the monitors of the car. It shows texts about places, and the player can choose where to go */
class SceneMap {
protected:
	/** Where a scene has its map */
	struct Layout {
		int width, height;
		int maxX, maxY;		// Limits for scrolling
		uint32 mapData, pictureData;	// Positions after the block of the scene. There may be no pictures
		uint32 scrollAreas, places;	// Memory of the scene
		int placeSize;
		uint32 buttons, buttonIcons, buttonAreas;
		// Modes of the interface, by address of the original routines
		uint32 modeBrowse, modeRead, modeChoose, buttonCourse;
		int firstText, courseText;
		int markerFrame;
		int varX, varY;
		uint32 routineTravel;	// Called with the place. Not used by all maps
	};

	enum { kPlanes = 5, kViewLeft = 40, kViewTop = 24, kViewWidth = 112, kViewHeight = 94 };

	UniverseEngine *_vm;
	const Layout &_layout;
	ByteArray _map, _pictures;
	Common::Array<Frame> _dosPictures;

	void draw();
	void clear();
	void showText(const byte *text);
	bool scroll();
	/** Address of the place below the mouse, or 0 */
	uint32 findPlace() const;
	void browse();
	void choose();

	/** Where the car is on the map */
	virtual Common::Point position() const = 0;
	/** Returns the number of a text that tells why the car cannot go there, or 0 */
	virtual int travel(uint32 place) = 0;

public:
	SceneMap(UniverseEngine *vm, const Layout &layout);
	virtual ~SceneMap() {}

	virtual void open();
	/** Run a mode or button of the map. Returns false for other addresses */
	bool call(uint32 address);
};

/** The stars around the car */
class StarMap : public SceneMap {
private:
	static const Layout kLayouts[2];

protected:
	Common::Point position() const override;
	int travel(uint32 place) override;

public:
	/** Both cars have the same stars, but not the same places to go to */
	StarMap(UniverseEngine *vm, bool isSecondCar) : SceneMap(vm, kLayouts[isSecondCar ? 1 : 0]) {}
};

/** The Wheelworld with its landing bays */
class WheelMap : public SceneMap {
private:
	static const Layout kLayout;

protected:
	Common::Point position() const override;
	int travel(uint32 place) override;

public:
	enum { kClosed = 0x78fe6, kBays = 0x78120, kVarCarBay = 1690 };

	WheelMap(UniverseEngine *vm) : SceneMap(vm, kLayout) {}

	void open() override;
};

} // End of namespace Universe

#endif
