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

#include "common/debug.h"
#include "common/textconsole.h"
#include "universe/detection.h"
#include "universe/objects.h"
#include "universe/universe.h"

namespace Universe {

void Object::reset() {
	memset(_words, 0, sizeof(_words));
	set(kFrame, -1);
}

void Object::setByte(int field, byte value) {
	uint16 &word = _words[field / 2];
	word = (field & 1) ? (word & 0xff00) | value : (word & 0x00ff) | (value << 8);
}

void ObjectManager::clear() {
	for (int i = 0; i < kObjectCount; ++i)
		_objects[i].reset();
}

Object *ObjectManager::findByFrame(int frame) {
	for (int i = 1; i < kObjectCount; ++i) {
		if (_objects[i].get(Object::kFrame) == frame)
			return &_objects[i];
	}
	return nullptr;
}

Object *ObjectManager::spawn(uint32 definition, int x, int y) {
	if (!_vm->validAddress(definition, 38)) {
		warning("Object definition at invalid address %x", definition);
		return nullptr;
	}

	// The last slot is reused when all are taken
	int slot = 0;
	while (slot < kObjectCount - 1 && _objects[slot].active())
		++slot;
	Object &obj = _objects[slot];

	obj.set(Object::kFlags, _vm->readWord(definition));
	obj.setLong(22, _vm->readLong(definition + 2));
	obj.set(Object::kFrame, _vm->readWord(definition + 6));
	obj.set(Object::kX, x + _vm->getVar(kVarScrollX));
	obj.set(Object::kY, y + _vm->getVar(kVarScrollY));
	obj.set(Object::kSpeedX, _vm->readWord(definition + 8));
	obj.set(Object::kSpeedY, _vm->readWord(definition + 10));
	obj.set(60, _vm->readWord(definition + 12));
	obj.setLong(Object::kUpdate, _vm->readLong(definition + 14));
	obj.setLong(Object::kScriptTimer, 0);
	obj.setLong(Object::kPathXRepeat, 0);
	obj.setLong(Object::kPathX, _vm->readLong(definition + 18));
	obj.setLong(Object::kPathYRepeat, 0);
	obj.setLong(Object::kPathY, _vm->readLong(definition + 22));
	obj.setLong(Object::kScript, _vm->readLong(definition + 26));
	obj.set(Object::kListPos, -1);
	obj.setLong(52, 0);
	obj.setLong(56, 0);
	obj.setLong(12, _vm->readLong(definition + 30));
	_lastSpawned = &obj;
	return &obj;
}

void ObjectManager::clearScreen() {
	for (int i = 1; i < kObjectCount; ++i) {
		if (!_objects[i].hasFlag(Object::kPersistent))
			_objects[i].reset();
	}
}

bool ObjectManager::isVisible(const Object &obj) const {
	const Frame *frame = obj.active() ? frameOf(obj) : nullptr;
	if (!frame || obj.hasFlag(Object::kHidden))
		return false;
	const int x = obj.get(Object::kX), y = obj.get(Object::kY) + frame->yOffset;
	return x > -frame->width && x < kScreenWidth && y > -frame->height && y < kScreenHeight;
}

void ObjectManager::addObstacles() {
	for (int i = 1; i < kObjectCount; ++i) {
		const Object &obj = _objects[i];
		const Frame *frame = obj.active() ? frameOf(obj) : nullptr;
		if (!frame || obj.hasFlag(Object::kHidden) || !obj.hasFlag(Object::kObstacle))
			continue;
		int firstRow = 0;
		if (obj.hasFlag(Object::kObstacleHalf))
			firstRow = obj.hasFlag(Object::kObstacleQuarter) ? frame->height * 3 / 4 : frame->height / 2;
		_vm->_background.addObstacle(*frame, obj.get(Object::kX), obj.get(Object::kY) + frame->yOffset, firstRow);
	}
}

void ObjectManager::spawnSceneObjects() {
	const uint32 list = _vm->getVarLong(kVarObjectList), definitions = _vm->_scene.headerLong(0x1c);
	if (!list)
		return;

	for (uint32 entry = list; _vm->validAddress(entry, 10); entry += 10) {
		const int16 num = _vm->readWord(entry);
		if (num == -1)
			break;
		if (num < 0)
			continue;

		Object *obj = spawn(_vm->readLong(definitions + num * 4),
			(int16)_vm->readWord(entry + 2) - _vm->getVar(kVarScrollX), (int16)_vm->readWord(entry + 4) - _vm->getVar(kVarScrollY));
		if (!obj)
			continue;
		obj->set(Object::kListPos, entry - list);
		// It is still there when the player comes back to this screen
		if (obj->hasFlag(Object::kPersistent))
			_vm->writeWord(entry, num | 0x8000);
		if (_vm->readLong(entry + 6))
			_vm->callRoutine(_vm->readLong(entry + 6), obj);
	}
}

/** Create the items that are on the current screen, unless the player has taken them */
void ObjectManager::addShapes(byte *mask) {
	const uint32 kHasShape = 0x400000;
	for (int i = 1; i < kObjectCount; ++i) {
		const Object &obj = _objects[i];
		const Frame *frame = obj.active() ? frameOf(obj) : nullptr;
		if (frame && !obj.hasFlag(Object::kHidden) && (obj.getLong(22) & kHasShape))
			_vm->_background.addShape(mask, *frame, obj.get(Object::kX), obj.get(Object::kY) + frame->yOffset);
	}
}

void ObjectManager::spawnItems(int left, int top) {
	enum { kItemRecords = 0xe584, kItemRecordSize = 32, kItemDefinition = 0xeb66 };
	for (uint32 item = kItemRecords; (int16)_vm->readWord(item) >= 0; item += kItemRecordSize) {
		const int x = (int16)_vm->readWord(item + 2) - left, y = (int16)_vm->readWord(item + 4) - top;
		if ((int16)_vm->readWord(item + 6) != _vm->getVar(kVarSceneIndex) || x < 0 || x >= kScreenWidth || y < 0 || y >= kScreenHeight)
			continue;
		for (int i = 0; i < 34; i += 2)
			_vm->writeWord(kItemDefinition + i, 0);
		_vm->writeWord(kItemDefinition, 1);
		_vm->writeLong(kItemDefinition + 2, _vm->readLong(item + 12));
		_vm->writeWord(kItemDefinition + 6, _vm->readWord(item));
		_vm->writeWord(kItemDefinition + 12, 0xffff);
		_vm->writeLong(kItemDefinition + 26, _vm->readLong(item + 8));
		_vm->writeLong(kItemDefinition + 30, item + 16);
		spawn(kItemDefinition, x, y);
	}
}

void ObjectManager::scroll(int dx, int dy) {
	const int width = _vm->_scene.headerWord(0x26), height = _vm->_scene.headerWord(0x28);
	if (width == kScreenWidth)
		return;
	const bool wraps = !_vm->getVarByte(kVarNoWrapping);

	for (int i = 1; i < kObjectCount; ++i) {
		Object &obj = _objects[i];
		int x = obj.get(Object::kX) + dx, y = obj.get(Object::kY) + dy;
		if (wraps && !obj.hasFlag(Object::kPersistent)) {
			if (x < 0)
				x += width;
			if (x > width)
				x -= width;
		}
		if (wraps && y < 0)
			y += height;
		if (wraps && y > height)
			y -= height;
		obj.set(Object::kX, x);
		obj.set(Object::kY, y);
	}
}

const Frame *ObjectManager::frameOf(const Object &obj) const {
	if (obj.hasFlag(Object::kIsHero))
		return &_heroFrame;
	return _vm->_sprites.get(obj.get(Object::kFrame));
}

/**
 * Leave out rows and columns of the hero as the tables of the original do.
 * Level 0 is full size.
 */
void ObjectManager::scaleHero(int level) {
	const uint32 kScaleTable = 0x58a8;
	if (_vm->isDOS()) {
		_vm->_dosGraphics.setHero(hero().get(Object::kFrame), level ? 49 - (level * 3 + 1) / 2 : 0);
		_heroFrame = _vm->_dosGraphics.heroShape();
		return;
	}

	const Frame *src = _vm->_sprites.get(hero().get(Object::kFrame));
	const uint32 entry = _vm->readLong(kScaleTable + level * 4);
	_heroFrame = src ? *src : Frame();
	if (!src || !entry || src->width != 32)
		return;

	// Columns are moved in strips: a source mask and a shift for each half of the sprite
	int columns[32];
	for (int i = 0; i < 32; ++i)
		columns[i] = -1;
	const int strips = _vm->readWord(entry + 8) + 1;
	for (int i = 0; i < strips * 2; ++i) {
		const uint16 mask = _vm->readWord(entry + 10 + i * 4), control = _vm->readWord(entry + 12 + i * 4);
		const int shift = (control >> 12) + ((control & 1) ? 16 : 0);
		for (int bit = 0; bit < 16; ++bit) {
			if ((mask & (0x8000 >> bit)) && bit + shift < 32)
				columns[bit + shift] = (i & 1) * 16 + bit;
		}
	}

	_heroFrame.height = _vm->readWord(entry);
	_heroFrame.yOffset = 0;
	_heroFrame.pixels.clear();
	_heroFrame.pixels.resize(32 * _heroFrame.height);
	memset(_heroFrame.pixels.begin(), kTransparent, _heroFrame.pixels.size());
	int dstY = 0;
	for (int y = 0; y < src->height && dstY < _heroFrame.height; ++y) {
		if (!(_vm->readWord(entry + 2 + (y >> 4) * 2) & (0x8000 >> (y & 15))))
			continue;
		for (int x = 0; x < 32; ++x) {
			if (columns[x] >= 0)
				_heroFrame.pixels[dstY * 32 + x] = src->pixels[y * src->width + columns[x]];
		}
		++dstY;
	}
}

/** Boris flashes after a hit and vanishes, line by line from the top and the bottom */
void ObjectManager::updateHeroEffect() {
	enum { kFlashFrames = 8, kFlashColor = 24, kDissolveLines = 48 };
	const uint32 effect = _vm->getVarLong(kVarHeroEffect);
	Common::Array<byte> &pixels = _heroFrame.pixels;
	if (!effect)
		return;

	if (effect == kEffectFlash) {
		const int step = _vm->getVar(kVarHeroEffectStep) + 1;
		_vm->setVar(kVarHeroEffectStep, step);
		for (uint i = 0; i < pixels.size() && (step & 1); ++i) {
			if (pixels[i] != kTransparent)
				pixels[i] = kFlashColor;
		}
		if (step >= kFlashFrames) {
			_vm->setVarLong(kVarHeroEffect, kEffectDissolve);
			_vm->setVar(kVarHeroEffectStep, 0);
		}
		hero().setLong(Object::kUpdate, 0);
	} else if (effect == kEffectDissolve) {
		const int lines = _vm->getVar(kVarHeroEffectStep);
		for (int y = 0; y < _heroFrame.height; ++y) {
			const int fromBottom = _heroFrame.height - 1 - y;
			for (int x = 0; x < _heroFrame.width; ++x) {
				if ((y <= lines && ((x ^ y) & 1)) || (fromBottom <= lines && ((x ^ fromBottom) & 1)))
					pixels[y * _heroFrame.width + x] = kTransparent;
			}
		}
		_vm->setVar(kVarHeroEffectStep, lines + 2);
		if (lines + 2 >= kDissolveLines) {
			_vm->setVarLong(kVarHeroEffect, 0);
			hero().set(Object::kFlags, hero().get(Object::kFlags) | Object::kHidden);
		}
	}
	_vm->setVarByte(kVarInputBlocked, 0xff);
}

void ObjectManager::updateHero() {
	Object &obj = hero();
	if (!obj.active())
		return;

	const int depth = _vm->getVar(kVarHeroDepth);
	const int level = _vm->heroScaleLevel();
	scaleHero(level);
	// Like in the original, the hero keeps his last height for poses that are not scaled
	if (obj.hasFlag(Object::kIsHero) || !_heroHeight)
		_heroHeight = _heroFrame.height;
	updateHeroEffect();

	if (_vm->getVarByte(kVarHeroCarried)) {
		const int bottom = _vm->projectY(obj.get(Object::kY) + _heroHeight, obj.get(Object::kDepth));
		obj.set(Object::kY, bottom - _heroHeight);
		_vm->setVar(kVarHeroScreenX, obj.get(Object::kX) + 16);
		_vm->setVar(kVarHeroScreenY, bottom - 2);
		return;
	}

	obj.set(Object::kX, _vm->getVar(kVarHeroX));
	obj.set(Object::kDepth, depth);

	// Move the feet towards the vanishing point
	const bool isScaled = _vm->isDOS() ? level > 0 : _vm->readLong(0x58a8 + level * 4) != 0;
	const int feet = _vm->projectY(_vm->getVar(kVarHeroY) + (isScaled ? 48 : _heroHeight), depth);
	obj.set(Object::kY, feet - _heroHeight);

	_vm->setVar(kVarHeroFeetX, obj.get(Object::kX) + 20);
	_vm->setVar(kVarHeroFeetY, feet);
	_vm->setVar(kVarHeroScreenX, obj.get(Object::kX) + 16);
	_vm->setVar(kVarHeroScreenY, feet - 2);
}

/** Scripts can move the hero away from the player or towards him */
void ObjectManager::updateHeroDepth() {
	const int target = _vm->getVar(kVarTargetDepth);
	if (target < 0)
		return;

	const int depth = _vm->getVar(kVarHeroDepth);
	const int32 speed = _vm->getVarLong(kVarDepthSpeed);
	if (depth != target) {
		_vm->setVarLong(kVarHeroDepth, _vm->getVarLong(kVarHeroDepth) + (depth < target ? speed : -speed));
		const int next = _vm->getVar(kVarHeroDepth);
		if (depth < target ? next <= target : next > target)
			return;
	}
	_vm->setVar(kVarTargetDepth, -1);
}

/** Objects from back to front, using the same buckets as the original */
Common::Array<int> ObjectManager::drawOrder(bool onTop) const {
	enum { kBuckets = 101, kPerBucket = 4, kExtra = 32 };
	int buckets[kBuckets * kPerBucket + kExtra];
	for (int i = 0; i < ARRAYSIZE(buckets); ++i)
		buckets[i] = -1;

	Common::Array<int> result;
	for (int i = 0; i < kObjectCount; ++i) {
		const Object &obj = _objects[i];
		const Frame *frame = obj.active() ? frameOf(obj) : nullptr;
		if (!obj.active() || obj.hasFlag(Object::kOnTop) != onTop)
			continue;
		if (onTop) {
			result.push_back(i);
			continue;
		}

		int bottom = i ? obj.get(Object::kDepth) : 0;
		if (!bottom)
			bottom = obj.get(Object::kY) + (frame ? frame->yOffset : 0);
		bottom += frame ? frame->height : 0;
		// The hero may fly around something
		if (!i && _vm->getVarByte(kVarHeroOrder))
			bottom = (_vm->getVarByte(kVarHeroOrder) & 0x80) ? 200 : 0;
		int bucket = ((uint16)bottom >> 1) > 100 ? 100 : (uint16)bottom >> 1;
		bucket *= kPerBucket;
		while (buckets[bucket] >= 0)
			++bucket;
		buckets[bucket] = i;
	}

	for (int i = 0; i < ARRAYSIZE(buckets); ++i) {
		if (buckets[i] >= 0)
			result.push_back(buckets[i]);
	}
	return result;
}

void ObjectManager::draw(const Object &obj) {
	const Frame *frame = frameOf(obj);
	if (!frame || obj.hasFlag(Object::kHidden))
		return;

	const int left = obj.get(Object::kX);
	const int top = obj.get(Object::kY) + frame->yOffset;
	// One can see through the invisible hero, but what is behind him trembles
	const bool invisible = &obj == &hero() && obj.hasFlag(Object::kShadow);
	if (invisible && !(_vm->getVar(kVarInvisible) & 0x200))
		return;
	if (_vm->isDOS() && !obj.hasFlag(Object::kSilhouette)) {
		_vm->_dosGraphics.draw(_vm->_canvas, obj.get(Object::kFrame), *frame, obj.hasFlag(Object::kIsHero), left, top,
			obj.hasFlag(Object::kBehindFar) ? _vm->_background._farMask : nullptr, obj.hasFlag(Object::kOpaque),
			obj.hasFlag(Object::kLeavesTrail) ? _vm->_background._pixels : nullptr,
			invisible ? DosGraphics::kInvisible : obj.hasFlag(Object::kShadow) ? DosGraphics::kShadow : DosGraphics::kNormal);
		return;
	}
	for (int y = MAX(0, -top); y < frame->height && top + y < kScreenHeight; ++y) {
		// From right to left, as the invisible hero moves the picture behind him to the right
		for (int x = MIN<int>(frame->width, kScreenWidth - left) - 1; x >= MAX(0, -left); --x) {
			byte color = frame->pixels[y * frame->width + x];
			const int dst = (top + y) * kScreenWidth + left + x;
			if (color == kTransparent) {
				if (!obj.hasFlag(Object::kOpaque))
					continue;
				color = 0;
			}
			if (obj.hasFlag(Object::kBehindFar) && _vm->_background._farMask[dst])
				continue;

			if (invisible)
				_vm->_canvas[dst] = _vm->_canvas[left + x > 0 ? dst - 1 : dst];
			else if (obj.hasFlag(Object::kShadow))
				_vm->_canvas[dst] |= 32;
			else if (obj.hasFlag(Object::kSilhouette))
				_vm->_canvas[dst] = 24;
			else
				_vm->_canvas[dst] = color;
			if (obj.hasFlag(Object::kLeavesTrail))
				_vm->_background._pixels[dst] = _vm->_canvas[dst];
		}
	}
}

/**
 * Advance along a list of paths, each holding steps for successive frames.
 * Returns the step for this frame.
 */
int ObjectManager::nextPathStep(PathState &state) {
	if (!state.list)
		return 0;

	uint32 path = _vm->readLong(state.list);
	int offset = state.position + 2;
	if (offset > (int16)_vm->readWord(path)) {
		offset = 2;
		state.list += 4;
		// The high bit marks a jump to another place in the list
		const uint32 next = _vm->readLong(state.list);
		if (next & 0x80000000)
			state.list = next & 0x7fffffff;
		if (!next)
			state.list = 0;
		if (!state.list)
			return 0;
		path = _vm->readLong(state.list);
	}

	int16 step = _vm->readWord(path + offset);
	if (step == -0x8000) {
		state.repeat = _vm->readWord(path + offset + 2);
		step = _vm->readWord(path + offset + 4);
		offset += 4;
	}
	if (state.repeat) {
		offset -= 2;
		--state.repeat;
	}
	state.position = offset;
	return step;
}

void ObjectManager::updatePath(Object &obj, int position, int speed, int repeat) {
	// The state follows the counter in the same order for both axes
	PathState state = { obj.getLong(repeat + 4), obj.get(repeat + 2), obj.get(repeat) };
	const int step = nextPathStep(state);
	obj.set(position, obj.get(position) + obj.get(speed) + step);
	obj.setLong(repeat + 4, state.list);
	obj.set(repeat + 2, state.position);
	obj.set(repeat, state.repeat);
}

void ObjectManager::updateHeroPath(int position, int repeat) {
	PathState state = { _vm->getVarLong(repeat + 4), _vm->getVar(repeat + 2), _vm->getVar(repeat) };
	const int step = nextPathStep(state);
	_vm->setVar(position, _vm->getVar(position) + step);
	_vm->setVarLong(repeat + 4, state.list);
	_vm->setVar(repeat + 2, state.position);
	_vm->setVar(repeat, state.repeat);
}

void ObjectManager::updateScript(Object &obj) {
	uint32 script = obj.getLong(Object::kScript);
	if (!script)
		return;

	obj.set(Object::kScriptTimer, obj.get(Object::kScriptTimer) + 1);
	if (obj.get(Object::kScriptTimer) != (int16)_vm->readWord(script))
		return;
	obj.set(Object::kScriptTimer, 0);

	// Guards against scripts that never reach a frame
	for (int count = 0; script && count < 1000; ++count) {
		const int pos = obj.get(Object::kScriptPos);
		const int next = pos + 2;
		obj.set(Object::kScriptPos, next < _vm->readWord(script + 2) ? next : 0);

		const int16 value = _vm->readWord(script + 4 + pos);
		if (value >= 0) {
			obj.set(Object::kFrame, value);
			return;
		}
		if (!runCommand(obj, -value, script + 6 + pos))
			return;
		script = obj.getLong(Object::kScript);
	}
}

/** Returns false when the script has to wait for a later frame */
bool ObjectManager::runCommand(Object &obj, int command, uint32 args) {
	const int16 word0 = _vm->readWord(args), word1 = _vm->readWord(args + 2);
	const uint32 long0 = _vm->readLong(args), long1 = _vm->readLong(args + 2);
	int argSize = 0;

	switch (command) {
	case 4:		// Remove object
		obj.set(Object::kFrame, -1);
		return false;
	case 8:		// Change script
		obj.setLong(Object::kScript, long0);
		obj.set(Object::kScriptPos, 0);
		return false;
	case 12:	// Wait
		obj.set(Object::kScriptTimer, obj.get(Object::kScriptTimer) - word0);
		obj.set(Object::kScriptPos, obj.get(Object::kScriptPos) + 2);
		return false;
	case 16:	// Wait for a random time
		obj.set(Object::kScriptTimer, obj.get(Object::kScriptTimer) - ((_vm->getRandomNumber(0xffff) & word0) + word1));
		obj.set(Object::kScriptPos, obj.get(Object::kScriptPos) + 4);
		return false;
	case 20:	// Move the hero in depth
		_vm->setVar(kVarTargetDepth, word0);
		_vm->setVarLong(kVarDepthSpeed, long1);
		argSize = 6;
		break;
	case 24:
		_vm->setVarLong(word0, long1);
		argSize = 6;
		break;
	case 28:
		_vm->setVar(word0, word1);
		argSize = 4;
		break;
	case 32:
		_vm->setVarByte(word0, word1 & 0xff);
		argSize = 4;
		break;
	case 36:
	case 40:
	case 44:
	case 52:
	case 56:
	case 60:
		argSize = (command == 36 || command == 52) ? 6 : 4;
		if (word0 < 0 || word0 + (argSize == 6 ? 4 : 1) > Object::kSize) {
			warning("Script changes object field %d", word0);
			break;
		}
		if (command == 36)
			obj.setLong(word0, long1);
		else if (command == 40)
			obj.set(word0, word1);
		else if (command == 44)
			obj.setByte(word0, word1 & 0xff);
		else if (command == 52)
			obj.setLong(word0, obj.getLong(word0) + long1);
		else if (command == 56)
			obj.set(word0, obj.get(word0) + word1);
		else
			obj.setByte(word0, obj.getByte(word0) + (word1 & 0xff));
		break;
	case 48:
		_vm->callRoutine(long0, &obj);
		argSize = 4;
		break;
	case 64:
		_vm->setVarLong(word0, _vm->getVarLong(word0) + long1);
		argSize = 6;
		break;
	case 68:
		_vm->setVar(word0, _vm->getVar(word0) + word1);
		argSize = 4;
		break;
	case 72:
		_vm->setVarByte(word0, _vm->getVarByte(word0) + (word1 & 0xff));
		argSize = 4;
		break;
	case 76:
		spawn(_vm->readLong(args + 4), word0, word1);
		argSize = 8;
		break;
	case 80:
		spawn(_vm->readLong(args + 4), obj.get(Object::kX) + word0, obj.get(Object::kY) + word1);
		argSize = 8;
		break;
	case 84:
		obj.setLong(Object::kPathX, long0);
		obj.setLong(Object::kPathXRepeat, 0);
		argSize = 4;
		break;
	case 88:
		obj.setLong(Object::kPathY, long0);
		obj.setLong(Object::kPathYRepeat, 0);
		argSize = 4;
		break;
	case 92:
		_vm->setVarLong(186, long0);
		_vm->setVarLong(182, 0);
		argSize = 4;
		break;
	case 96:
		_vm->setVarLong(194, long0);
		_vm->setVarLong(190, 0);
		argSize = 4;
		break;
	case 100:	// Stop, keeping the frame
		obj.setLong(Object::kScript, 0);
		return false;
	case 104:
	case 108:
		break;
	case 112:
		_vm->writeWord(long0, _vm->readWord(args + 4));
		_vm->writeWord(long0 + 2, _vm->readWord(args + 6));
		argSize = 8;
		break;
	case 116:
		_vm->writeWord(long0, _vm->readWord(args + 4));
		argSize = 6;
		break;
	case 120:
		_vm->writeByte(long0, _vm->readWord(args + 4) & 0xff);
		argSize = 6;
		break;
	case 124:
		obj.set(Object::kX, word0);
		obj.set(Object::kY, word1);
		argSize = 4;
		break;
	case 128:	// Start a loop counter
		_vm->writeWord(args + 2, word0);
		argSize = 4;
		break;
	case 132: {	// Go back until the counter runs out
		const uint32 counter = args - word0 - 4;
		const int16 left = (int16)_vm->readWord(counter) - 1;
		_vm->writeWord(counter, left);
		if (left >= 0) {
			obj.set(Object::kScriptPos, (int)(args - 6 - obj.getLong(Object::kScript)) - word0);
			return true;
		}
		argSize = 2;
		break;
	}
	case 136:
		obj.set(Object::kX, obj.get(Object::kX) + word0);
		obj.set(Object::kY, obj.get(Object::kY) + word1);
		argSize = 4;
		break;
	case 140:
		_vm->setVar(kVarHeroX, word0);
		_vm->setVar(kVarHeroY, word1);
		argSize = 4;
		break;
	case 144:
		_vm->setVar(kVarHeroX, _vm->getVar(kVarHeroX) + word0);
		_vm->setVar(kVarHeroY, _vm->getVar(kVarHeroY) + word1);
		argSize = 4;
		break;
	case 148:
		_vm->setVar(kVarHeroX, word0);
		_vm->setVar(kVarHeroDepth, word1);
		argSize = 4;
		break;
	case 152:
		_vm->setVar(kVarHeroX, word0);
		_vm->setVar(kVarHeroY, word1);
		_vm->setVar(kVarHeroDepth, _vm->readWord(args + 4));
		argSize = 6;
		break;
	case 156:
		_vm->setVar(kVarHeroDepth, word0);
		argSize = 2;
		break;
	case 160:
		_vm->setVar(kVarHeroDepth, _vm->getVar(kVarHeroDepth) + word0);
		argSize = 2;
		break;
	case 164:	// Speech: x, y, text number
		_vm->setVar(kVarSpeechX, word0);
		_vm->setVar(kVarSpeechY, word1);
		_vm->setVar(kVarText, _vm->readWord(args + 4));
		_vm->delaySpeech();
		obj.set(Object::kScriptTimer, obj.get(Object::kScriptTimer) - 4);
		obj.set(Object::kScriptPos, obj.get(Object::kScriptPos) + 6);
		return false;
	default:
		warning("Unknown script command %d", command);
		obj.setLong(Object::kScript, 0);
		return false;
	}

	obj.set(Object::kScriptPos, obj.get(Object::kScriptPos) + argSize);
	return true;
}

void ObjectManager::update(Object &obj) {
	updatePath(obj, Object::kX, Object::kSpeedX, Object::kPathXRepeat);
	updatePath(obj, Object::kY, Object::kSpeedY, Object::kPathYRepeat);
	updateScript(obj);
	if (obj.getLong(Object::kUpdate))
		_vm->callRoutine(obj.getLong(Object::kUpdate), &obj);
}

/** The objects from the back to the front */
Common::Array<int> ObjectManager::wholeDrawOrder() const {
	const Common::Array<int> normal = drawOrder(false), onTop = drawOrder(true);
	Common::Array<int> order;
	for (uint i = 0; i < onTop.size(); ++i) {
		if (_objects[onTop[i]].hasFlag(Object::kFirst))
			order.push_back(onTop[i]);
	}
	order.push_back(normal);
	for (uint i = 0; i < onTop.size(); ++i) {
		if (!_objects[onTop[i]].hasFlag(Object::kFirst))
			order.push_back(onTop[i]);
	}
	return order;
}

void ObjectManager::drawAll() {
	const Common::Array<int> order = wholeDrawOrder();
	for (uint i = 0; i < order.size(); ++i)
		draw(_objects[order[i]]);
}

void ObjectManager::drawAndUpdate() {
	const bool wasUpdating = _updating;
	_updating = true;
	updateHero();
	updateHeroDepth();
	if (hero().active() && hero().getLong(Object::kUpdate))
		_vm->callRoutine(hero().getLong(Object::kUpdate), &hero());
	updateHeroPath(kVarHeroX, kVarHeroPathX);
	updateHeroPath(kVarHeroY, kVarHeroPathY);

	// Like in the original, scripts cannot change what the hero does, although some try
	_heroUpdate = hero().getLong(Object::kUpdate);
	hero().setLong(Object::kUpdate, 0);

	const Common::Array<int> order = wholeDrawOrder();
	for (uint i = 0; i < order.size(); ++i) {
		Object &obj = _objects[order[i]];
		// An earlier object may have removed this one
		if (!obj.active())
			continue;
		draw(obj);
		// Only set for the routine of the object, the train in scene 24 checks it
		if (isVisible(obj))
			obj.set(Object::kFlags, obj.get(Object::kFlags) | Object::kDrawn);
		update(obj);
		obj.set(Object::kFlags, obj.get(Object::kFlags) & ~Object::kDrawn);
	}
	hero().setLong(Object::kUpdate, _heroUpdate);
	_updating = wasUpdating;
}

} // End of namespace Universe
