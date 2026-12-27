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

#include "universe/graphics.h"
#include "universe/starmap.h"
#include "universe/universe.h"

namespace Universe {

enum {
	kVarMapX = 1632, kVarMapY = 1634, kVarPlaceX = 1636, kVarPlaceY = 1638, kVarFuel = 1640,

	// Positions after the block of the scene
	kMapData = 29112, kPictureData = 38006,
	// Memory of the scene
	kScrollAreas = 0x791ae, kPlaces = 0x791de, kButtons = 0x7955c, kButtonIcons = 0x79564, kButtonAreas = 0x7956c,

	kTextLayCourse = 68, kTextOn = 50,	// General texts
	kTextCourse = 0x800b, kTextTooFar = 0x8029, kTextAlreadyThere = 0x802e
};

StarMap::StarMap(UniverseEngine *vm) : _vm(vm) {
	const SceneData &scene = _vm->_scene;
	_map = unpackRNC(scene.file(), scene.filePos(kMapData));
	_pictures = unpackRNC(scene.file(), scene.filePos(kPictureData));
}

void StarMap::open() {
	_vm->_interface.openScreen(kButtonIcons, kButtons, kButtonAreas);
	draw();
	_vm->setVarLong(kVarMode, kModeBrowse);
}

void StarMap::clear() {
	_vm->_interface.clearScreen();
}

void StarMap::draw() {
	enum { kMarkerFrame = 115, kArrows = kPlaneSize * kPlanes, kArrowSize = 80 };
	clear();
	if (_map.size() < kArrows + 4 * kArrowSize)
		return;

	const Bitmap panel = _vm->_interface.panel();
	const Frame *marker = _vm->_sprites.get(kMarkerFrame);
	const int left = _vm->getVar(kVarMapX) + 1, top = _vm->getVar(kVarMapY);
	const int markerX = _vm->getVar(kVarPlaceX) - 16, markerY = _vm->getVar(kVarPlaceY);
	for (int y = 0; y < kViewHeight; ++y) {
		for (int x = 0; x < kViewWidth; ++x) {
			const int mapX = left + x, mapY = top + y;
			byte color = 0;
			if (mapX >= 0 && mapX < kWidth && mapY >= 0 && mapY < kHeight) {
				for (int p = 0; p < kPlanes; ++p)
					color |= ((_map[p * kPlaneSize + mapY * (kWidth / 8) + (mapX >> 3)] >> (7 - (mapX & 7))) & 1) << p;
			}
			if (marker && mapX >= markerX && mapX < markerX + marker->width && mapY >= markerY && mapY < markerY + marker->height) {
				const byte pixel = marker->pixels[(mapY - markerY) * marker->width + mapX - markerX];
				if (pixel != kTransparent)
					color = pixel & 31;
			}
			panel.plot(kViewLeft + x, kViewTop + y, color);
		}
	}
	_vm->_interface.unpackPlanes(_map, kArrows, 16, 8, 88, 16);
	_vm->_interface.unpackPlanes(_map, kArrows + kArrowSize, 16, 8, 88, 118);
	_vm->_interface.unpackPlanes(_map, kArrows + 2 * kArrowSize, 8, 16, 32, 62);
	_vm->_interface.unpackPlanes(_map, kArrows + 3 * kArrowSize, 8, 16, 152, 62);
}

void StarMap::showText(const byte *text) {
	enum { kLinesPerPage = 10 };
	const Common::Rect area(40, 24, 160, 128);
	const Bitmap panel = _vm->_interface.panel();
	while (text) {
		panel.fill(area, 0);
		text = _vm->_text.print(panel, text, area, 13 * 8, 1, kLinesPerPage);
		if (text && !_vm->waitForClick())
			break;
	}
	_vm->clearInput();
	_vm->setVarLong(kVarMode, kModeRead);
}

bool StarMap::scroll() {
	enum { kAreaCount = 4, kAreaSize = 12 };
	const Common::Point mouse = _vm->mouse();
	for (int i = 0; i < kAreaCount; ++i) {
		int16 area[kAreaSize / 2];
		for (int j = 0; j < kAreaSize / 2; ++j)
			area[j] = _vm->readWord(kScrollAreas + i * kAreaSize + j * 2);
		if (mouse.x < area[0] || mouse.y < area[1] || mouse.x > area[2] || mouse.y > area[3])
			continue;
		_vm->setVar(kVarMapX, CLIP<int>(_vm->getVar(kVarMapX) + area[4], 0, kMaxX));
		_vm->setVar(kVarMapY, CLIP<int>(_vm->getVar(kVarMapY) + area[5], 0, kMaxY));
		draw();
		return true;
	}
	return false;
}

uint32 StarMap::findPlace() const {
	const Common::Point mouse = _vm->mouse();
	if (!Common::Rect(kViewLeft, kViewTop, kViewLeft + kViewWidth, kViewTop + kViewHeight).contains(mouse))
		return 0;
	const int x = mouse.x - kViewLeft + _vm->getVar(kVarMapX), y = mouse.y - kViewTop + _vm->getVar(kVarMapY);
	for (uint32 place = kPlaces; _vm->validAddress(place, kPlaceSize) && (int16)_vm->readWord(place) >= 0; place += kPlaceSize) {
		const int left = _vm->readWord(place), top = _vm->readWord(place + 2);
		if (x >= left && y >= top && x <= left + _vm->readWord(place + 4) && y <= top + _vm->readWord(place + 6))
			return place;
	}
	return 0;
}

/** The player scrolls the map or clicks on a place to read about it */
void StarMap::browse() {
	enum { kPictureWidth = 32, kPictureHeight = 32, kPictureSize = kPictureWidth / 8 * kPictureHeight * kPlanes };
	if ((_vm->clicked() || _vm->leftButtonDown()) && scroll())
		return;
	const uint32 place = _vm->clicked() ? findPlace() : 0;
	if (!place)
		return;
	clear();
	_vm->_interface.unpackPlanes(_pictures, _vm->readWord(place + 10) * kPictureSize, kPictureWidth, kPictureHeight, 224, 38);
	showText(_vm->_text.get(kFirstText + _vm->readWord(place + 8)));
}

/** The player clicks on the place to fly to */
void StarMap::choose() {
	const uint32 place = _vm->clicked() ? findPlace() : 0;
	if (!place)
		return;

	_vm->_interface.resetCursor();
	clear();
	Common::String text;
	const byte *parts[] = { _vm->_text.get(kTextCourse), _vm->_text.get(kFirstText + _vm->readWord(place + 8)) };
	for (int i = 0; i < 2; ++i) {
		for (const byte *c = parts[i]; *c && *c != '\n'; ++c)
			text += (char)*c;
		text += '\n';
		if (!i)
			text += '\n';
	}
	showText((const byte *)text.c_str());
	_vm->waitFrames(40);

	const int x = _vm->readWord(place) + _vm->readWord(place + 4) / 2, y = _vm->readWord(place + 2) + _vm->readWord(place + 6) / 2;
	const int dx = ABS(_vm->getVar(kVarPlaceX) - x), dy = ABS(_vm->getVar(kVarPlaceY) - y);
	const int distance = MAX(dx, dy) + MIN(dx, dy) / 2;
	if (!distance || distance > _vm->getVar(kVarFuel)) {
		showText(_vm->_text.get(distance ? kTextTooFar : kTextAlreadyThere));
		return;
	}

	_vm->_interface.closePanel();
	_vm->setVar(kVarPlaceX, x);
	_vm->setVar(kVarPlaceY, y);
	_vm->callRoutine(0x78a4e, &_vm->_objects.hero(), place);
}

bool StarMap::call(uint32 address) {
	switch (address) {
	case kModeBrowse:
		browse();
		return true;
	case kModeRead:
		if (_vm->clicked())
			open();
		return true;
	case kButtonCourse:
		draw();
		_vm->_interface.lockSentence(kTextLayCourse, kTextOn, 6);
		_vm->setVarLong(kVarMode, kModeChoose);
		return true;
	case kModeChoose:
		choose();
		return true;
	default:
		return false;
	}
}

} // End of namespace Universe
