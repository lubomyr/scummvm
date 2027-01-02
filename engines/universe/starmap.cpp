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
	kVarWheelMapX = 1682, kVarWheelMapY = 1684,

	kTextLayCourse = 68, kTextOn = 50	// General texts
};

const SceneMap::Layout StarMap::kLayouts[2] = {
	{
		256, 219, 143, 125, 29112, 38006, 0x791ae, 0x791de, 20, 0x7955c, 0x79564, 0x7956c,
		0x784f4, 0x786ac, 0x7897a, 0x7892c, 0x8000 + 16, 0x800b, 115, kVarMapX, kVarMapY, 0x78a4e
	}, {
		256, 219, 143, 125, 31766, 40660, 0x7910a, 0x7913a, 20, 0x794b8, 0x794c0, 0x794c8,
		0x7851c, 0x786d4, 0x7899e, 0x78954, 0x8000 + 16, 0x800b, 113, kVarMapX, kVarMapY, 0x78a82
	}
};

const SceneMap::Layout WheelMap::kLayout = {
	208, 168, 88, 74, 63022, 0, 0x7a60c, 0x7a63c, 12, 0x7a7ca, 0x7a7d2, 0x7a7da,
	0x79058, 0x791a4, 0x78d88, 0x78d3e, 0x8000 + 73, 0x8000 + 72, 170, kVarWheelMapX, kVarWheelMapY, 0
};

SceneMap::SceneMap(UniverseEngine *vm, const Layout &layout) : _vm(vm), _layout(layout) {
	if (_vm->isDOS()) {
		_map = _vm->_dosGraphics.archive().read(_layout.pictureData ? "SCENE09B.BIN" : "SCENE16B.BIN");
		_vm->_dosGraphics.loadPictures(_layout.pictureData ? "SCENE09.MCV" : "SCENE16C.MCV", _dosPictures);
		for (uint i = 0; i < _dosPictures.size(); ++i) {
			for (uint p = 0; p < _dosPictures[i].pixels.size(); ++p) {
				if (_dosPictures[i].pixels[p] == kTransparent)
					_dosPictures[i].pixels[p] = 0;
			}
		}
		return;
	}
	const SceneData &scene = _vm->_scene;
	_map = unpackRNC(scene.file(), scene.filePos(_layout.mapData));
	if (_layout.pictureData)
		_pictures = unpackRNC(scene.file(), scene.filePos(_layout.pictureData));
}

void SceneMap::open() {
	_vm->_interface.openScreen(_layout.buttonIcons, _layout.buttons, _layout.buttonAreas);
	draw();
	_vm->setVarLong(kVarMode, _layout.modeBrowse);
}

void SceneMap::clear() {
	_vm->_interface.clearScreen();
}

void SceneMap::draw() {
	enum { kArrowSize = 80 };
	const uint planeSize = _layout.width / 8 * _layout.height, arrows = planeSize * kPlanes;
	clear();
	const bool isDOS = _vm->isDOS();
	if (_map.size() < (isDOS ? (uint)(_layout.width * _layout.height) : arrows + 4 * kArrowSize))
		return;

	const Bitmap panel = _vm->_interface.panel();
	const Frame dosMarker = isDOS ? _vm->_dosGraphics.picture(_layout.markerFrame) : Frame();
	const Frame *marker = isDOS ? &dosMarker : _vm->_sprites.get(_layout.markerFrame);
	const int left = _vm->getVar(_layout.varX) + 1, top = _vm->getVar(_layout.varY);
	const int markerX = position().x - 16, markerY = position().y;
	for (int y = 0; y < kViewHeight; ++y) {
		for (int x = 0; x < kViewWidth; ++x) {
			const int mapX = left + x, mapY = top + y;
			byte color = 0;
			if (mapX >= 0 && mapX < _layout.width && mapY >= 0 && mapY < _layout.height) {
				if (isDOS)
					color = _map[mapY * _layout.width + mapX];
				for (int p = 0; p < kPlanes && !isDOS; ++p)
					color |= ((_map[p * planeSize + mapY * (_layout.width / 8) + (mapX >> 3)] >> (7 - (mapX & 7))) & 1) << p;
			}
			if (marker && mapX >= markerX && mapX < markerX + marker->width && mapY >= markerY && mapY < markerY + marker->height) {
				const byte pixel = marker->pixels[(mapY - markerY) * marker->width + mapX - markerX];
				if (pixel != kTransparent)
					color = isDOS ? pixel : pixel & 31;
			}
			panel.plot(kViewLeft + x, kViewTop + y, color);
		}
	}
	if (isDOS) {
		const int first = _layout.pictureData ? 7 : 1;
		_vm->_interface.drawPicture(_dosPictures, first, 88, 16);
		_vm->_interface.drawPicture(_dosPictures, first + 1, 88, 118);
		_vm->_interface.drawPicture(_dosPictures, first + 2, 32, 62);
		_vm->_interface.drawPicture(_dosPictures, first + 3, 152, 62);
		return;
	}
	_vm->_interface.unpackPlanes(_map, arrows, 16, 8, 88, 16);
	_vm->_interface.unpackPlanes(_map, arrows + kArrowSize, 16, 8, 88, 118);
	_vm->_interface.unpackPlanes(_map, arrows + 2 * kArrowSize, 8, 16, 32, 62);
	_vm->_interface.unpackPlanes(_map, arrows + 3 * kArrowSize, 8, 16, 152, 62);
}

void SceneMap::showText(const byte *text) {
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
	_vm->setVarLong(kVarMode, _layout.modeRead);
}

bool SceneMap::scroll() {
	enum { kAreaCount = 4, kAreaSize = 12 };
	const Common::Point mouse = _vm->mouse();
	for (int i = 0; i < kAreaCount; ++i) {
		int16 area[kAreaSize / 2];
		for (int j = 0; j < kAreaSize / 2; ++j)
			area[j] = _vm->readWord(_layout.scrollAreas + i * kAreaSize + j * 2);
		if (mouse.x < area[0] || mouse.y < area[1] || mouse.x > area[2] || mouse.y > area[3])
			continue;
		_vm->setVar(_layout.varX, CLIP<int>(_vm->getVar(_layout.varX) + area[4], 0, _layout.maxX));
		_vm->setVar(_layout.varY, CLIP<int>(_vm->getVar(_layout.varY) + area[5], 0, _layout.maxY));
		draw();
		return true;
	}
	return false;
}

uint32 SceneMap::findPlace() const {
	const Common::Point mouse = _vm->mouse();
	if (!Common::Rect(kViewLeft, kViewTop, kViewLeft + kViewWidth, kViewTop + kViewHeight).contains(mouse))
		return 0;
	const int x = mouse.x - kViewLeft + _vm->getVar(_layout.varX), y = mouse.y - kViewTop + _vm->getVar(_layout.varY);
	for (uint32 place = _layout.places; _vm->validAddress(place, _layout.placeSize) && (int16)_vm->readWord(place) >= 0; place += _layout.placeSize) {
		const int left = _vm->readWord(place), top = _vm->readWord(place + 2);
		if (x >= left && y >= top && x <= left + _vm->readWord(place + 4) && y <= top + _vm->readWord(place + 6))
			return place;
	}
	return 0;
}

/** The player scrolls the map or clicks on a place to read about it */
void SceneMap::browse() {
	enum { kPictureWidth = 32, kPictureHeight = 32, kPictureSize = kPictureWidth / 8 * kPictureHeight * kPlanes };
	if ((_vm->clicked() || _vm->leftButtonDown()) && scroll())
		return;
	const uint32 place = _vm->clicked() ? findPlace() : 0;
	if (!place)
		return;
	clear();
	const int kFirstDosPicture = 11;
	if (_vm->isDOS() && _layout.pictureData)
		_vm->_interface.drawPicture(_dosPictures, kFirstDosPicture + _vm->readWord(place + 10), 224, 38);
	else if (!_pictures.empty())
		_vm->_interface.unpackPlanes(_pictures, _vm->readWord(place + 10) * kPictureSize, kPictureWidth, kPictureHeight, 224, 38);
	showText(_vm->_text.get(_layout.firstText + _vm->readWord(place + 8)));
}

/** The player clicks on the place to fly to */
void SceneMap::choose() {
	const uint32 place = _vm->clicked() ? findPlace() : 0;
	if (!place)
		return;

	_vm->_interface.resetCursor();
	clear();
	Common::String text;
	const byte *parts[] = { _vm->_text.get(_layout.courseText), _vm->_text.get(_layout.firstText + _vm->readWord(place + 8)) };
	for (int i = 0; i < 2; ++i) {
		for (const byte *c = parts[i]; *c && *c != '\n'; ++c)
			text += (char)*c;
		text += '\n';
		if (!i)
			text += '\n';
	}
	showText((const byte *)text.c_str());
	_vm->waitFrames(40);

	const int refusal = travel(place);
	if (refusal)
		showText(_vm->_text.get(refusal));
}

bool SceneMap::call(uint32 address) {
	if (address == _layout.modeBrowse) {
		browse();
	} else if (address == _layout.modeRead) {
		if (_vm->clicked())
			open();
	} else if (address == _layout.modeChoose) {
		choose();
	} else if (address == _layout.buttonCourse) {
		draw();
		_vm->_interface.lockSentence(kTextLayCourse, kTextOn, 6);
		_vm->setVarLong(kVarMode, _layout.modeChoose);
	} else {
		return false;
	}
	return true;
}

Common::Point StarMap::position() const {
	return Common::Point(_vm->getVar(kVarPlaceX), _vm->getVar(kVarPlaceY));
}

int StarMap::travel(uint32 place) {
	enum { kTextTooFar = 0x8029, kTextAlreadyThere = 0x802e };
	const int x = _vm->readWord(place) + _vm->readWord(place + 4) / 2, y = _vm->readWord(place + 2) + _vm->readWord(place + 6) / 2;
	const int dx = ABS(_vm->getVar(kVarPlaceX) - x), dy = ABS(_vm->getVar(kVarPlaceY) - y);
	const int distance = MAX(dx, dy) + MIN(dx, dy) / 2;
	if (!distance || distance > _vm->getVar(kVarFuel))
		return distance ? kTextTooFar : kTextAlreadyThere;

	_vm->_interface.closePanel();
	_vm->setVar(kVarPlaceX, x);
	_vm->setVar(kVarPlaceY, y);
	_vm->callRoutine(_layout.routineTravel, &_vm->_objects.hero(), place);
	return 0;
}

/** Boris gets out of the car when the map is closed */
void WheelMap::open() {
	SceneMap::open();
	_vm->setVarLong(kVarPanelClosed, kClosed);
}

/** The original always shows the same place, so look for the bay */
Common::Point WheelMap::position() const {
	for (uint32 place = _layout.places; _vm->validAddress(place, _layout.placeSize) && (int16)_vm->readWord(place) >= 0; place += _layout.placeSize) {
		const int entrance = (int16)_vm->readWord(place + 10);
		if (entrance >= 0 && _vm->readWord(kBays + entrance * 2) == _vm->getVar(kVarCarBay))
			return Common::Point(_vm->readWord(place) + _vm->readWord(place + 4) / 2, _vm->readWord(place + 2) + _vm->readWord(place + 6) / 2);
	}
	return Common::Point(-100, -100);
}

int WheelMap::travel(uint32 place) {
	enum { kTextDenied = 0x8000 + 107, kTextAlreadyThere = 0x8000 + 108, kCarFrame = 147, kSeatedFrame = 128 };
	const int entrance = (int16)_vm->readWord(place + 10);
	if (entrance < 0)
		return kTextDenied;
	const int bay = _vm->readWord(kBays + entrance * 2);
	if (bay == _vm->getVar(kVarCarBay))
		return kTextAlreadyThere;

	_vm->_interface.closePanel();
	_vm->setVar(kVarEntrance, entrance);
	_vm->setVar(kVarCarBay, bay);
	_vm->setVarByte(kVarInputBlocked, 0xff);

	Object &hero = _vm->_objects.hero();
	hero.setLong(Object::kUpdate, 0);
	hero.setLong(Object::kScript, 0);
	hero.set(Object::kFrame, kSeatedFrame);
	_vm->setVarByte(kVarHeroOrder, 0xff);
	_vm->setVarLong(kVarHeroPathX + 4, 0);
	_vm->setVarLong(kVarHeroPathY + 4, 0);

	Object *car = _vm->_objects.findByFrame(kCarFrame);
	if (car) {
		car->setLong(Object::kPathX, 0x79b52);
		car->setLong(Object::kPathY, 0x79ba4);
		car->setLong(Object::kScript, 0x79c2c);
		car->setLong(Object::kPathXRepeat, 0);
		car->setLong(Object::kPathYRepeat, 0);
		car->setLong(Object::kScriptTimer, 0);
	} else {
		_vm->changeScene(16, entrance);
	}
	return 0;
}

} // End of namespace Universe
