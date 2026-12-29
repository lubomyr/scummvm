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

#ifndef UNIVERSE_OBJECTS_H
#define UNIVERSE_OBJECTS_H

#include "common/array.h"
#include "common/rect.h"
#include "universe/graphics.h"

namespace Universe {

class UniverseEngine;

/**
 * A moving thing on screen. Scripts of the original address its fields by
 * offset, so they are kept in the original order.
 */
struct Object {
	enum Field {
		kFrame = 0, kX = 2, kY = 4, kDepth = 6, kSpeedX = 8, kSpeedY = 10,
		kUpdate = 16, kFlags = 20,
		kPathXRepeat = 26, kPathXPos = 28, kPathX = 30,
		kPathYRepeat = 34, kPathYPos = 36, kPathY = 38,
		kScriptTimer = 42, kScriptPos = 44, kScript = 46,
		kListPos = 50, kSize = 62
	};

	enum Flag {
		kHidden = 0x0100, kDrawn = 0x0400, kBehindFar = 0x0800, kIsHero = 0x1000, kPersistent = 0x2000,
		kLeavesTrail = 0x4000, kOnTop = 0x8000,
		kFirst = 0x0002, kObstacle = 0x0004, kObstacleHalf = 0x0008, kObstacleQuarter = 0x0010, kOpaque = 0x0020, kSilhouette = 0x0040, kShadow = 0x0080
	};

	uint16 _words[kSize / 2];

	Object() { reset(); }
	void reset();

	int16 get(int field) const { return (int16)_words[field / 2]; }
	void set(int field, int value) { _words[field / 2] = (uint16)value; }
	uint32 getLong(int field) const { return ((uint32)_words[field / 2] << 16) | _words[field / 2 + 1]; }
	void setLong(int field, uint32 value) { set(field, value >> 16); set(field + 2, value & 0xffff); }
	byte getByte(int field) const { return (field & 1) ? _words[field / 2] & 0xff : _words[field / 2] >> 8; }
	void setByte(int field, byte value);

	bool active() const { return get(kFrame) >= 0; }
	bool hasFlag(uint16 flag) const { return (_words[kFlags / 2] & flag) != 0; }
};

class ObjectManager {
public:
	enum { kObjectCount = 32 };

private:
	UniverseEngine *_vm;
	Object _objects[kObjectCount];
	Object *_lastSpawned;
	uint32 _heroUpdate;
	Frame _heroFrame;	// Current frame of the hero, scaled for its depth
	int _heroHeight;
	bool _updating;

	void updateHeroDepth();
	void updateHeroEffect();
	void scaleHero(int level);
	Common::Array<int> drawOrder(bool onTop) const;
	Common::Array<int> wholeDrawOrder() const;
	const Frame *frameOf(const Object &obj) const;
	void draw(const Object &obj);
	void update(Object &obj);
	struct PathState {
		uint32 list;
		int position, repeat;
	};
	int nextPathStep(PathState &state);
	void updateHeroPath(int position, int repeat);
	void updatePath(Object &obj, int position, int speed, int repeat);
	void updateScript(Object &obj);
	bool runCommand(Object &obj, int command, uint32 args);

public:
	enum { kEffectFlash = 0x5256, kEffectDissolve = 0x529a };	// Boris is hit

	ObjectManager(UniverseEngine *vm) : _vm(vm), _lastSpawned(nullptr), _heroUpdate(0), _heroHeight(0), _updating(false) {}

	Object &hero() { return _objects[0]; }
	Object *get(int num) { return num >= 0 && num < kObjectCount ? &_objects[num] : nullptr; }
	Object *findByFrame(int frame);

	void clear();
	void sync(Common::Serializer &s);
	Object *spawn(uint32 definition, int x, int y);
	/** Create the objects of the current list */
	void spawnSceneObjects();
	void spawnItems(int left, int top);
	Object *lastSpawned() const { return _lastSpawned; }
	/** Remove what belongs to the last screen */
	void clearScreen();
	void addObstacles();
	/** Put the hero where the variables say. His feet are used to look for exits */
	void updateHero();
	/** Some objects hide what is far away or are obstacles, depending on the mask */
	void addShapes(byte *mask);
	/** What the hero does while the other objects are updated */
	uint32 heroUpdate() const { return _heroUpdate; }
	/** Whether some part of the object is on the screen */
	bool isVisible(const Object &obj) const;
	void scroll(int dx, int dy);
	void drawAndUpdate();
	/** Draw the objects as they are now */
	void drawAll();
	/** Is a frame only drawn in part? */
	bool isUpdating() const { return _updating; }
};

} // End of namespace Universe

#endif
