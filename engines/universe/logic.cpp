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

#include "common/ptr.h"
#include "common/textconsole.h"
#include "universe/arcade.h"
#include "universe/logic.h"
#include "universe/objects.h"
#include "universe/starmap.h"
#include "universe/universe.h"

namespace Universe {

/** Asteroids around the start */
class Scene1 : public SceneLogic {
private:
	/** Move the center. His way is at other depths in the DOS version, where he has to stay at the same place */
	void changePerspective(int centerY, int offset) {
		const int depth = _vm->getVar(kVarHeroDepth), rest = _vm->getVar(kVarPerspectiveDistance) - depth;
		if (_vm->isDOS() && rest > 0)
			offset = (_vm->getVar(kVarPerspectiveY) - centerY) * depth / rest;
		_vm->setVar(kVarPerspectiveY, centerY);
		_vm->setVar(kVarHeroY, _vm->getVar(kVarHeroY) + offset);
	}

	// Memory of the scene
	enum {
		kRideX = 0x78512,		// Distance to the middle of the asteroid, or kNotRiding
		kRideAngle = 0x78514,
		kArrived = 0x7851a, kLeaving = 0x7851b,
		kRideFrames = 0x7851c, kRideOrders = 0x78527,
		kExitZones = 0x787fc, kJumpX = 0x78d20,
		kNotRiding = -0x8000
	};

	Object *_asteroid;

	void showScreen(int num, uint32 objectList, uint32 hotspots) {
		const uint32 screens = _vm->_scene.headerLong(0x3c);
		_vm->showScreen(num, _vm->readLong(screens + num * 44), objectList, hotspots);
	}

	void setPathY(uint32 list) {
		_vm->setVarLong(kVarHeroPathY + 4, list);
		_vm->setVarLong(kVarHeroPathY, 0);
	}

	void setHeroScript(uint32 script) {
		_vm->_objects.hero().setLong(Object::kScript, script);
		_vm->_objects.hero().setLong(Object::kScriptTimer, 0);
	}

	void setClickable(Object *obj, bool state) {
		if (obj)
			obj->set(Object::kFlags, state ? obj->get(Object::kFlags) | 1 : obj->get(Object::kFlags) & ~1);
	}

	/** The hero circles around the asteroid that he stands on */
	void updateAsteroid(Object &asteroid) {
		const int x = asteroid.get(Object::kX), rideX = (int16)_vm->readWord(kRideX);
		_vm->writeWord(kJumpX, x + 8);
		_asteroid = &asteroid;

		if (rideX != kNotRiding) {
			const uint32 kCosines = 0xfc82;
			int angle = _vm->readWord(kRideAngle) & 511;
			const int offset = (rideX * (int16)_vm->readWord(kCosines + angle * 2)) >> 16;
			_vm->setVar(kVarHeroX, offset + x + 28);

			angle = (angle - 32) & 511;
			_vm->writeWord(kRideAngle, angle);
			const int position = (angle / 64) * 2;
			_vm->_objects.hero().set(Object::kFrame, _vm->readWord(kRideFrames + position));
			_vm->setVarByte(kVarHeroOrder, _vm->readWord(kRideOrders - 1 + position) & 0xff);

			if (!_vm->readByte(kLeaving)) {
				// He can only leave the screen when the asteroid does
				const bool outside = x >= 240;
				_vm->writeByte(kExitZones, outside ? 0 : 0xff);
				_vm->setVarByte(kVarInputBlocked, outside ? 0xff : 0);
			}
		}
		if (_vm->readByte(kLeaving) && rideX != kNotRiding)
			return;
		if (x >= 1280)
			asteroid.set(Object::kX, -80);
	}

	void stopRiding() {
		_vm->writeWord(kRideX, kNotRiding);
		_vm->writeByte(kExitZones, 0);
		_vm->setVarByte(kVarHeroOrder, 0);
		setClickable(_asteroid, true);
	}

	/** He may not have jumped far enough to land on the asteroid */
	void checkJump() {
		const int distance = _vm->getVar(kVarHeroScreenX) - (int16)_vm->readWord(kJumpX) - 96;
		if (distance < 28 && distance >= -28)
			return;
		setPathY(0x78a9e);
		setHeroScript(0x78a42);
	}

	void land() {
		sayAnything();
		_vm->writeWord(kRideX, _vm->getVar(kVarHeroScreenX) - (int16)_vm->readWord(kJumpX) - 32);
		_vm->writeWord(kRideAngle, 0);
		setClickable(_asteroid, false);
	}

	void sayAnything() {
		int num = _vm->getRandomNumber(3);
		if (num == 3)
			num = 0;
		_vm->writeWord(0x78c4c, 22 + num);
		_vm->queueSpeech(-1, 0x78c4c);
	}

	/** Into the hole through the asteroid, if he stands in front of it */
	void enterHole() {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->writeByte(kLeaving, 0xff);
		const int x = _vm->getVar(kVarHeroScreenX);
		if (x > 200) {
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->writeByte(kLeaving, 0);
			_vm->_objects.hero().setLong(Object::kUpdate, 0x5e9e);
		} else if (x >= 184 && x < 192) {
			stopRiding();
			setPathY(0x78b60);
			_vm->_objects.hero().setLong(Object::kUpdate, 0x8a14);
			setHeroScript(0x78b30);
		}
	}

	/** Things can only be taken from the ground */
	void leaveAsteroid() {
		_vm->queueSpeech(4, 0x78c48);
		_vm->setVar(kVarForcedDirection, 16);
		_vm->setVar(kVarDirection, 16);
		for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
			Object *obj = _vm->_objects.get(i);
			if (obj->get(Object::kFrame) >= 134 && obj->get(Object::kFrame) <= 137) {
				obj->setLong(22, obj->getLong(22) ^ 0x01000000);
				return;
			}
		}
	}

	void arriveFalling() {
		showScreen(6, 0x78846, 0x7902c);
		setPathY(0x78bce);
		setHeroScript(0x78ba6);
		_vm->_objects.hero().set(Object::kFrame, 124);
		_vm->writeByte(kArrived, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
	}

	/** Garbage from the hole comes with him the first time */
	void arriveWithGarbage() {
		enum { kFlagGarbage = 2, kGarbageItems = 0xe644, kGarbageFrame = 143, kItemRecordSize = 32 };
		if (_vm->testFlag(kFlagGarbage)) {
			arriveFalling();
			return;
		}
		_vm->setFlag(kFlagGarbage);
		for (int i = 0; i < 4; ++i)
			_vm->writeWord(kGarbageItems + i * kItemRecordSize + 6, 0);
		arriveFalling();
		_vm->writeByte(kArrived, 0);
		for (int i = 0; i < 4; ++i) {
			Object *obj = _vm->_objects.findByFrame(kGarbageFrame + i);
			if (!obj)
				continue;
			obj->set(Object::kSpeedY, 1);
			obj->setLong(Object::kUpdate, 0x78470);
			obj->setLong(Object::kScriptTimer, kGarbageItems + i * kItemRecordSize);
		}
	}

	void updateGarbage(Object &obj) {
		obj.set(Object::kPathXRepeat, (obj.get(Object::kPathXRepeat) + 2) & 7);
		if (!obj.get(Object::kPathXRepeat))
			obj.set(Object::kSpeedY, obj.get(Object::kSpeedY) + 1);
		if (obj.get(Object::kY) < 180)
			return;
		obj.set(Object::kSpeedY, 0);
		obj.setLong(Object::kUpdate, 0);
		obj.setLong(Object::kPathY, 0x78c1c);
		obj.setLong(Object::kPathYRepeat, 0);
		_vm->writeWord(obj.getLong(Object::kScriptTimer) + 4, obj.get(Object::kY) + 200);
	}

public:
	Scene1(UniverseEngine *vm) : SceneLogic(vm), _asteroid(nullptr) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x78134:
			_asteroid = obj;
			return true;
		case 0x7813e:
			updateAsteroid(*obj);
			return true;
		case 0x781ee:
			checkJump();
			return true;
		case 0x78226:
			land();
			return true;
		case 0x78282:
			stopRiding();
			return true;
		case 0x782a2:
			enterHole();
			return true;
		case 0x78304:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarSavedBlocked, 0xff);
			_vm->queueSpeech(6, 0x78c54);
			return true;
		case 0x7831e:	// Boris walks into the cave
			changePerspective(0, 64);
			_vm->setVar(kVarScaleDepth, -1);
			_vm->setVarByte(kVarOnWaypoints, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarLong(kVarWaypoints, 0x78c62);
			return true;
		case 0x78340:
			_vm->changeScene(2, 0);
			return true;
		case 0x7834e:	// He comes out of the cave
			showScreen(10, _vm->getVarLong(kVarObjectList), 0x790fa);
			_vm->setVar(kVarPerspectiveY, 0);
			_vm->setVarByte(kVarOnWaypoints, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarLong(kVarWaypoints, 0x78c84);
			return true;
		case 0x78382:	// He is outside
			_vm->setVarByte(kVarInputBlocked, 0);
			changePerspective(64, -64);
			_vm->_interface.runAction(5);
			return true;
		case 0x783a0:
			arriveWithGarbage();
			return true;
		case 0x7841e:	// He jumped off the asteroid of scene 2
			arriveFalling();
			return true;
		case 0x78470:
			updateGarbage(*obj);
			return true;
		case 0x784ae:
			leaveAsteroid();
			return true;
		case 0x784e6:
			_vm->queueSpeech(4, 0x78c48);
			return true;
		case 0x784f8:
			if (!_vm->readByte(kArrived))
				_vm->queueSpeechDelayed(7, 0x78c5a);
			return true;
		default:
			return false;
		}
	}
};

/** The asteroid where the game starts */
class Scene2 : public SceneLogic {
private:
	enum { kFlagPanelOpen = 8, kFlagRepaired = 9, kFlagBridge = 10 };
	enum { kPanelObject = 136, kConsole = 0x789ce };	// Hotspot of the console

	void updateShip(Object &ship) {
		if ((uint16)(ship.get(Object::kX) + 16) < 352)
			return;

		ship.set(Object::kSpeedX, 0);
		ship.set(Object::kPathXRepeat, ship.get(Object::kPathXRepeat) - 1);
		if (ship.get(Object::kPathXRepeat) >= 0)
			return;

		const bool fromRight = _vm->getRandomNumber(1) != 0;
		ship.set(Object::kX, fromRight ? 336 : -16);
		ship.set(Object::kY, 50);

		const int random = _vm->getRandomNumber(0xffff);
		const int speed = (random & 3) | 1;
		ship.set(Object::kSpeedX, fromRight ? -speed : speed);
		// The small ones fly behind the city
		uint16 flags = ship.get(Object::kFlags) & ~Object::kBehindFar;
		if (!(random & 2))
			flags |= Object::kBehindFar;
		ship.set(Object::kFlags, flags);
		ship.set(Object::kFrame, 138 + (random & 2) + (fromRight ? 1 : 0));
		ship.set(Object::kPathXRepeat, _vm->getRandomNumber(0xffff) & 224);
	}

	/** The metal bar opens the panel in front of the console */
	void openPanel(Object &hero) {
		hero.setLong(Object::kUpdate, 0x8a14);
		hero.setLong(Object::kScript, 0x7873e);
		hero.setLong(Object::kScriptTimer, 0);
		Object *panel = _vm->_objects.findByFrame(kPanelObject);
		if (panel) {
			panel->setLong(Object::kPathY, 0x78768);
			panel->setLong(Object::kPathYRepeat, 0);
			panel->setLong(Object::kScript, 0x78794);
			panel->setLong(12, _vm->readLong(8 + 1006));
			panel->setLong(22, panel->getLong(22) & ~0x00004400);
		}
		_vm->writeWord(kConsole + 14, 3);
		_vm->setFlag(kFlagPanelOpen);
		_vm->writeWord(_vm->readLong(8 + 1078) + 6, 1);
	}

	void enableConsole() {
		_vm->writeWord(kConsole + 16, 2);
		_vm->writeWord(kConsole + 18, 2);
	}

	void restoreChanges() {
		if (_vm->testFlag(kFlagPanelOpen)) {
			Object *panel = _vm->_objects.findByFrame(kPanelObject);
			if (panel)
				panel->reset();
			_vm->writeWord(kConsole + 14, 3);
		}
		if (_vm->testFlag(kFlagRepaired))
			enableConsole();
		if (!_vm->testFlag(kFlagBridge))
			return;

		// The bridge becomes part of the background. The hero must not
		spawnBridge();
		Object *bridge = _vm->_objects.lastSpawned();
		const int heroX = _vm->getVar(kVarHeroX);
		_vm->setVar(kVarHeroX, -128);
		for (int i = 0; i < 40 && bridge && bridge->active(); ++i)
			_vm->skipFrame();
		_vm->setVar(kVarHeroX, heroX);
	}

	void spawnBridge() {
		_vm->_objects.spawn(0x78652, 161, 129);
		// Boris does not jump off any more
		_vm->writeWord(0x788ee, 0xffff);
	}

	void extendBridge(Object &bridge) {
		const uint32 kNextPosition = 0x785e2;
		_vm->setVarByte(kVarInputBlocked, 0xff);
		const int count = bridge.get(Object::kPathXRepeat) + 1;
		bridge.set(Object::kPathXRepeat, count);
		if (count == 28) {
			if (_vm->getVar(kVarEntrance) != 2)
				_vm->setVarByte(kVarInputBlocked, 0);
			bridge.reset();
			_vm->_background.copyFrom(_vm->stage(), Common::Rect(160, 109, 272, 149));
			_vm->queueSpeechDelayed(25, 0x78a4e);
		} else if (!(count & 3)) {
			const uint32 pos = _vm->readLong(kNextPosition);
			bridge.set(Object::kX, _vm->readWord(pos));
			bridge.set(Object::kY, _vm->readWord(pos + 2));
			bridge.set(Object::kFrame, bridge.get(Object::kFrame) + 1);
			_vm->writeLong(kNextPosition, pos + 4);
		}
	}

	/** Copy one of the texts of the terminal into another. The numbers are offsets of table entries */
	void copyText(uint32 from, uint32 to, int spaces, byte end) {
		ByteArray &data = _vm->_text.sceneData();
		uint32 src = _vm->_text.sceneLong(from), dst = _vm->_text.sceneLong(to);
		if (dst + spaces > data.size())
			return;
		memset(&data[dst], ' ', spaces);
		while (src < data.size() && dst < data.size() && data[src] && data[src] != end)
			data[dst++] = data[src++];
	}

	/** The player has chosen a service channel */
	void switchChannel(int num) {
		copyText(156 + num * 4, 116, 25, '\n');
		if (num) {
			copyText(_vm->toggleFlag(kFlagBridge + num) ? 120 : 124, 128, 16, 0);
		} else if (_vm->testFlag(kFlagBridge)) {
			copyText(132, 128, 0, 0);
		} else {
			_vm->setFlag(kFlagBridge);
			_vm->_terminal.close();
			spawnBridge();
		}
	}

	void switchFilter(int num) {
		copyText(156 + num * 4, 136, 25, '\n');
		copyText(_vm->toggleFlag(16 + num) ? 140 : 144, 148, 0, 0);
	}

public:
	Scene2(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x780cc:
			switchChannel(argument);
			return true;
		case 0x780d2:
			switchFilter(argument);
			return true;
		case 0x780d8:
			openPanel(*obj);
			return true;
		case 0x7814a:	// The circuit board repairs the console
			_vm->_interface.removeUsedItem();
			enableConsole();
			_vm->setFlag(kFlagRepaired);
			_vm->queueSpeechDelayed(24, 0x78a46);
			return true;
		case 0x781c0:
			extendBridge(*obj);
			return true;
		case 0x7848c:	// He comes out of the shaft of scene 3
			restoreChanges();
			_vm->_interface.runAction(3);
			return true;
		case 0x78500:	// Arrival on foot
			restoreChanges();
			obj->setLong(Object::kUpdate, 0x5e9e);
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->setVar(kVarDelay, 4);
			_vm->setVarLong(kVarDelayedCall, 0x78542);
			return true;
		case 0x78542:
			_vm->queueSpeech(23, 0x78a3e);
			return true;
		case 0x785ae:	// He looks around after the fall
			_vm->_interface.showText(0x802d);
			_vm->_interface.showText(0x8000);
			_vm->setVar(kVarSceneText, 0x8000);
			_vm->queueSpeechDelayed(3, 0x78a54);
			return true;
		case 0x7824c:
			updateShip(*obj);
			return true;
		case 0x782f0:	// Jump off the edge
			obj->setLong(Object::kScript, 0x7880e);
			obj->setLong(Object::kScriptTimer, 0);
			_vm->setVarLong(kVarHeroPathY + 4, 0x78818);
			_vm->setVarLong(kVarHeroPathY, 0);
			obj->setLong(Object::kUpdate, 0x78320);
			obj->set(Object::kFlags, obj->get(Object::kFlags) | Object::kBehindFar);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x78320:	// Falling
			if (!_vm->getVarLong(kVarHeroPathY + 4))
				_vm->changeScene(1, 3);
			return true;
		case 0x7847c:	// He falls out of the shaft of scene 3
			_vm->changeScene(1, 2);
			return true;
		case 0x784a0:	// Boris drops in from above. The script unblocks the input when he is up
			_vm->setVarLong(kVarHeroPathY + 4, 0x7888c);
			_vm->setVarLong(kVarHeroPathY, 0);
			obj->setLong(Object::kScript, 0x7886a);
			obj->setLong(Object::kScriptTimer, 0);
			obj->set(Object::kFrame, 134);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVar(kVarSceneText, 0xffff);
			return true;
		default:
			return false;
		}
	}
};

/** The street with the ventilation shaft */
class Scene3 : public SceneLogic {
private:
	enum {
		kWait = Object::kPathXRepeat,
		kShaftObject = 134, kDoorObject = 135,
		kFlagFilterOff = 16,		// Set with the terminal of scene 2
		// Memory of the scene
		kShakeTimes = 0x784c4,		// Pairs of pause and duration
		kDoorUsed = 0x784c0, kHatchDisabled = 0x784c1, kHitCount = 0x784c2
	};

	uint32 _shakePos;
	int _shakeTimer;

	/** Ships that cross the sky and come back after a while */
	void updateShip(Object &ship) {
		if ((uint16)(ship.get(Object::kX) + 16) < 352)
			return;

		ship.set(Object::kSpeedX, 0);
		ship.set(kWait, ship.get(kWait) - 1);
		if (ship.get(kWait) >= 0)
			return;

		const bool fromRight = _vm->getRandomNumber(1) != 0;
		ship.set(Object::kX, fromRight ? 336 : -16);
		const int y = (int)_vm->getRandomNumber(63) - 6;
		ship.set(Object::kY, y >= 0 ? y : 1);

		const int random = _vm->getRandomNumber(0xffff);
		const int speed = (random & 3) | 1;
		ship.set(Object::kSpeedX, fromRight ? -speed : speed);
		ship.set(Object::kFrame, 136 + (random & 2) + (fromRight ? 1 : 0));
		ship.set(kWait, _vm->getRandomNumber(0xffff) & 224);
	}

	/** The hooded alien walks past, then waits out of sight */
	void waitAlien(Object &alien) {
		if (alien.get(kWait)) {
			alien.set(kWait, alien.get(kWait) - 1);
			return;
		}

		const bool fromLeft = _vm->getRandomNumber(1) != 0;
		alien.set(Object::kY, (fromLeft ? 140 : 120) + _vm->getRandomNumber(31));
		alien.set(Object::kX, fromLeft ? -32 : 352);
		alien.set(Object::kSpeedX, fromLeft ? 1 : -1);
		alien.setLong(Object::kPathY, fromLeft ? 0x78986 : 0x78998);
		alien.setLong(Object::kPathYRepeat, 0);
		alien.setLong(Object::kScript, fromLeft ? 0x78972 : 0x7897c);
		alien.setLong(Object::kScriptTimer, 0);
		alien.setLong(Object::kUpdate, 0x783c2);
	}

	void walkAlien(Object &alien) {
		if ((uint16)(alien.get(Object::kX) + 32) < 384)
			return;
		alien.set(Object::kSpeedX, 0);
		alien.setLong(Object::kPathY, 0);
		alien.set(kWait, _vm->getRandomNumber(255) | 512);
		alien.setLong(Object::kUpdate, 0x78320);
	}

	/** Boris is in the shaft. The screen shakes when the fan hits him */
	void enterShaft(Object &hero) {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_shakePos = kShakeTimes;
		_shakeTimer = 0;
		hero.setLong(Object::kUpdate, 0x78158);
		hero.set(Object::kFlags, hero.get(Object::kFlags) | Object::kHidden);
	}

	void waitForShake(Object &hero) {
		if (++_shakeTimer != (int16)_vm->readWord(_shakePos))
			return;
		_shakeTimer = _vm->readWord(_shakePos + 2);
		_shakePos += 4;
		hero.setLong(Object::kUpdate, 0x7817a);
	}

	void shake(Object &hero) {
		_vm->setVar(kVarScrollX, _vm->getRandomNumber(7));
		if (--_shakeTimer)
			return;
		_vm->setVar(kVarScrollX, 0);
		if ((int16)_vm->readWord(_shakePos) >= 0) {
			hero.setLong(Object::kUpdate, 0x78158);
			return;
		}

		// A bone is all that comes out again
		hero.setLong(Object::kUpdate, 0);
		Object *cover = _vm->_objects.findByFrame(kShaftObject);
		if (cover)
			cover->set(Object::kX, cover->get(Object::kX) - 128);
		_vm->_objects.spawn(0x78610, 68, 114);
	}

	void openDoor() {
		Object *door = _vm->_objects.findByFrame(kDoorObject);
		if (!door)
			return;
		door->setLong(Object::kPathX, 0x786f8);
		door->setLong(Object::kPathXRepeat, 0);
		door->setLong(Object::kUpdate, 0x7821c);
	}

	/** The alien appears when the door has stopped */
	void updateDoor(Object &door) {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		const uint32 path = _vm->readLong(door.getLong(Object::kPathX));
		if (_vm->readWord(path + door.get(Object::kPathXPos) - 2) != 0x8000)
			return;

		door.setLong(Object::kUpdate, 0);
		const int x = door.get(Object::kX), y = door.get(Object::kY);
		if (!_vm->readByte(kDoorUsed)) {
			// He swears the first time
			_vm->writeByte(kDoorUsed, 0xff);
			_vm->_objects.spawn(0x785cc, x - 22, y);
			_vm->_objects.spawn(0x785ee, x - 26, y);
		} else {
			door.setLong(Object::kPathX, 0x788d4);
			door.setLong(Object::kPathXRepeat, 0);
			_vm->_objects.spawn(0x78632, x - 22, y);
		}
	}

	void hitHero() {
		Object &hero = _vm->_objects.hero();
		hero.setLong(Object::kScript, 0x78938);
		hero.setLong(Object::kScriptTimer, 0);
		// These frames are not scaled
		hero.set(Object::kFlags, hero.get(Object::kFlags) & ~Object::kIsHero);
		hero.set(Object::kFrame, 117);
		_vm->setVar(kVarHeroX, _vm->getVar(kVarHeroX) - 9);
		hero.set(Object::kX, hero.get(Object::kX) - 9);
	}

	void complain() {
		_vm->setVarByte(kVarInputBlocked, 0);
		const int count = _vm->readWord(kHitCount);
		_vm->queueSpeechDelayed(-1, _vm->readLong(0x78c42 + count * 4));
		_vm->writeWord(kHitCount, MIN(count + 1, 2));
	}

public:
	Scene3(UniverseEngine *vm) : SceneLogic(vm), _shakePos(kShakeTimes), _shakeTimer(0) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x78448:	// Arrival. The shaft is safe while the filter is off
			_vm->writeWord(0x78a64, _vm->testFlag(kFlagFilterOff) ? 3 : 0);
			return true;
		case 0x78138:
			enterShaft(*obj);
			return true;
		case 0x78158:
			waitForShake(*obj);
			return true;
		case 0x7817a:
			shake(*obj);
			return true;
		case 0x78434:
			_vm->gameOver(0x800a, 0x78610, 66, 98);
			return true;
		case 0x783f6:	// Through the shaft
			_vm->changeScene(2, 2);
			return true;
		case 0x781ea:
			openDoor();
			return true;
		case 0x7821c:
			updateDoor(*obj);
			return true;
		case 0x78292:	// Somebody looks through the hatch of the other door
			_vm->setVarByte(kVarInputBlocked, 0xff);
			if (!_vm->readByte(kHatchDisabled))
				_vm->_objects.spawn(0x78654, 96, 61);
			return true;
		case 0x782b4:
			hitHero();
			return true;
		case 0x782dc:
			complain();
			return true;
		case 0x78466:	// The monitor
			_vm->queueSpeechDelayed(26, 0x78c1c);
			return true;
		case 0x78478:
			_vm->queueSpeechDelayed(27, 0x78c22);
			return true;
		case 0x7848a:
			_vm->queueSpeechDelayed(-1, 0x78c36);
			_vm->setVarByte(kVarInputBlocked, 0);
			return true;
		case 0x7849e:
			_vm->queueSpeechDelayed(-1, 0x78c3a);
			return true;
		case 0x784ae:
			_vm->queueSpeechDelayed(28, 0x78c3e);
			return true;
		case 0x780aa:
			updateShip(*obj);
			return true;
		case 0x78314:
			obj->set(kWait, 20);
			return true;
		case 0x78320:
			waitAlien(*obj);
			return true;
		case 0x783c2:
			walkAlien(*obj);
			return true;
		default:
			return false;
		}
	}
};

/** The street with the red gate, which a robot guards */
class Scene4 : public SceneLogic {
private:
	enum {
		kWait = Object::kPathXRepeat,
		kRobotObject = 126, kGateObject = 128, kConsoleObject = 139,
		kFlagLasersBroken = 29, kFlagGateOpen = 30,
		// Memory of the scene
		kRobotVisible = 0x780b6, kKnockCount = 0x780b8,
		kLaserZone = 0x78dea, kGateZone = 0x78e0a, kFirstLaserExit = 0x78e22,
		kLaserHotspotAction = 0x78f68, kGateHotspotFlags = 0x7905a, kKnockDialogs = 0x79060
	};

	uint32 _explosions;	// Position in the list, a pause follows each

	/** The robot flies past. It catches Boris if he is too near */
	void updateRobot(Object &robot) {
		const uint16 x = robot.get(Object::kX);
		uint16 flags = robot.get(Object::kFlags);
		_vm->writeByte(kRobotVisible, 0xff);
		if (x < 60)
			flags = (flags & ~1) | Object::kBehindFar;
		else
			flags = (flags & ~Object::kBehindFar) | 1;
		if (x >= 210) {
			robot.set(Object::kSpeedX, 0);
			flags = (flags & ~1) | Object::kHidden;
			robot.set(kWait, (_vm->getRandomNumber(0xffff) & 512) | 512);
			robot.setLong(Object::kUpdate, 0x781ce);
			_vm->writeByte(kRobotVisible, 0);
		}
		robot.set(Object::kFlags, flags);

		const int front = robot.get(Object::kSpeedX) < 0 ? 8 : 40;
		const Common::Point pos((uint16)(x + front) >> 1, robot.get(Object::kY) + 40);
		const Common::Point feet((uint16)_vm->getVar(kVarHeroFeetX) >> 1, _vm->getVar(kVarHeroFeetY));
		if (Walker::distance(pos, feet) < 16)
			captured();
	}

	void waitRobot(Object &robot) {
		robot.set(kWait, robot.get(kWait) - 1);
		if (robot.get(kWait) >= 0)
			return;
		const bool fromLeft = _vm->getRandomNumber(1) != 0;
		int speed = _vm->getRandomNumber(3);
		if (!speed)
			speed = 1;
		uint16 flags = robot.get(Object::kFlags) & ~(Object::kHidden | Object::kBehindFar);
		if (fromLeft)
			flags |= Object::kBehindFar;
		robot.set(Object::kFlags, flags);
		robot.set(Object::kX, fromLeft ? 0 : 209);
		robot.set(Object::kSpeedX, fromLeft ? speed : -speed);
		robot.set(Object::kFrame, fromLeft ? 126 : 125);
		robot.setLong(Object::kUpdate, 0x78106);
	}

	void captured() {
		_vm->gameOver(0x8022, 0x78a40, 58, 94);
	}

	void startWaiting(int frame, int time, uint32 update) {
		Object *obj = _vm->_objects.findByFrame(frame);
		if (!obj)
			return;
		obj->set(kWait, time);
		obj->setLong(Object::kUpdate, update);
	}

	/** Returns true when the time is over */
	bool wait(Object &obj) {
		obj.set(kWait, obj.get(kWait) - 1);
		if (obj.get(kWait) >= 0)
			return false;
		obj.setLong(Object::kUpdate, 0);
		return true;
	}

	/** The way behind the gate replaces the one through the lasers */
	void openWay() {
		for (int i = 0; i < 12; i += 4)
			_vm->writeLong(kLaserZone + i, _vm->readLong(kGateZone + i));
		_vm->writeLong(kFirstLaserExit, 0x78590);
	}

	void openGate() {
		Object *gate = _vm->_objects.findByFrame(kGateObject);
		if (gate) {
			gate->setLong(Object::kScript, 0x78af2);
			gate->setLong(Object::kScriptTimer, 0);
		}
		openWay();
		_vm->setFlag(kFlagGateOpen);
		_vm->writeWord(kGateHotspotFlags, 0);
	}

	void updateLasers(Object &lasers) {
		if (_vm->testFlag(kFlagLasersBroken)) {
			lasers.set(Object::kFrame, -1);
			return;
		}
		const Common::Point hero(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY));
		if (Walker::distance(Common::Point(253, 157), hero) >= 32) {
			lasers.set(kWait, (lasers.get(kWait) + 1) & 15);
			if (lasers.get(kWait))
				return;
		}
		lasers.set(Object::kFlags, lasers.get(Object::kFlags) ^ Object::kHidden);
	}

	/** The thrown item flies into the lasers */
	void throwItem() {
		const uint32 item = _vm->readLong(_vm->getVarLong(kVarUsedItem));
		const int num = (int16)_vm->readWord(item - 16);
		_vm->_objects.spawn(num < 142 ? 0x7890e : num == 143 ? 0x78930 : 0x78952, 178, 115);
		if (_vm->getVarLong(kVarThrownItem)) {
			_vm->setVarLong(kVarThrownItem, 0);
			_vm->_interface.removeUsedItem();
		}
	}

	void breakLasers() {
		_vm->setFlag(kFlagLasersBroken);
		_explosions = 0x786b2;
		_vm->setVarLong(kVarMode, 0x78402);
		_vm->writeByte(kLaserZone, 0xff);
	}

	void updateExplosions() {
		_vm->setVar(kVarPause, _vm->getVar(kVarPause) - 1);
		if (_vm->getVar(kVarPause) >= 0)
			return;
		const int x = (int16)_vm->readWord(_explosions);
		if (x >= 0) {
			_vm->setVar(kVarPause, _vm->readWord(_explosions + 4));
			_vm->_objects.spawn(0x789fc, x, _vm->readWord(_explosions + 2));
			_explosions += 6;
			return;
		}

		_vm->setVarLong(kVarMode, 0);
		_vm->_objects.spawn(0x78996, 216, 24);
		_vm->_objects.spawn(0x789b8, 292, 27);
		_vm->writeByte(kLaserHotspotAction, 0);
		// The guns have another description now
		ByteArray &data = _vm->_text.sceneData();
		if (data.size() >= 53 * 4)
			memcpy(&data[4 * 4], &data[52 * 4], 4);
	}

	/** Somebody behind the gate shouts at Boris */
	void shout(Object &hero) {
		const uint32 pos = hero.getLong(Object::kX);
		hero.set(Object::kX, 276);
		hero.set(Object::kY, 0);
		_vm->_interface.heroSay(0x800e);
		hero.setLong(Object::kX, pos);
		_vm->setVarByte(kVarInputBlocked, 0xff);
	}

	/** Boris does not throw anything while the robot sees him */
	void checkRobot(Object &hero) {
		if (!_vm->readByte(kRobotVisible))
			return;
		_vm->_interface.heroSay(0x8014);
		hero.setLong(Object::kUpdate, kWalkRoutine);
		_vm->setVarByte(kVarInputBlocked, 0);
		_vm->setVarLong(kVarThrownItem, 0);
	}

	void knock() {
		const int count = (int16)_vm->readWord(kKnockCount);
		_vm->writeWord(kKnockCount, MIN(count + 1, 2));
		_vm->_interface.talk(_vm->testFlag(kFlagLasersBroken) ? 6 : _vm->readWord(kKnockDialogs + count * 2));
	}

	void arrive() {
		if (!_vm->testFlag(kFlagGateOpen))
			return;
		_vm->_objects.spawn(0x789da, 216, 49);
		_vm->_objects.spawn(0x789da, 292, 52);
		_vm->writeByte(kLaserHotspotAction, 0);
		openWay();
		Object *gate = _vm->_objects.findByFrame(kGateObject);
		if (gate)
			gate->set(Object::kX, gate->get(Object::kX) + 20);
		_vm->writeWord(kGateHotspotFlags, 0);
	}

	/** The robot has got him already */
	void arriveCaptured(Object &hero) {
		Object *robot = _vm->_objects.findByFrame(kRobotObject);
		if (robot) {
			robot->set(Object::kX, 120);
			robot->set(Object::kY, 65);
			robot->set(Object::kFlags, robot->get(Object::kFlags) & 0xff);
			robot->setLong(Object::kUpdate, 0);
			robot->set(Object::kSpeedX, 0);
			robot->setLong(Object::kPathY, 0);
		}
		hero.setLong(Object::kUpdate, 0);
		_vm->setVar(kVarEntrance, 0);	// Where he goes on if no game is loaded
		_vm->setVar(kVarDelay, 25);
		_vm->setVarLong(kVarDelayedCall, 0x7859e);
	}

	void sayBlocked(int flag, uint32 list) {
		_vm->queueSpeechDelayed(flag, list);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarByte(kVarSavedBlocked, 0xff);
	}

public:
	Scene4(UniverseEngine *vm) : SceneLogic(vm), _explosions(0) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x780fc:	// Remembers the robot for saved games
			return true;
		case 0x78106:
			updateRobot(*obj);
			return true;
		case 0x781ce:
			waitRobot(*obj);
			return true;
		case 0x781a4:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x781ba:
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->setVarByte(kVarSavedBlocked, 0);
			_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
			return true;
		case 0x78240:	// A door opens and somebody looks out
			startWaiting(kConsoleObject, 80, 0x7825c);
			return true;
		case 0x7825c:
			if (wait(*obj)) {
				obj->set(Object::kFrame, obj->get(Object::kFrame) + 1);
				obj->set(Object::kY, obj->get(Object::kY) - 3);
				_vm->_objects.spawn(0x7884a, 275, 22);
			}
			return true;
		case 0x78282:
			startWaiting(kConsoleObject + 1, 16, 0x7829e);
			return true;
		case 0x7829e:
			if (wait(*obj)) {
				obj->set(Object::kFrame, obj->get(Object::kFrame) - 1);
				obj->set(Object::kY, obj->get(Object::kY) + 3);
				_vm->setVar(kVarDelay, 5);
				_vm->setVarLong(kVarDelayedCall, 0x781ba);
			}
			return true;
		case 0x782b4:
			openGate();
			return true;
		case 0x782fa:
			_vm->_objects.spawn(0x788b0, 224, 76);
			return true;
		case 0x7830e:
			_vm->_objects.spawn(0x788ce, 224, 76);
			_vm->_interface.runAction(0);
			return true;
		case 0x7832c:
			updateLasers(*obj);
			return true;
		case 0x78376:
			throwItem();
			return true;
		case 0x783be:
			_vm->_objects.hero().setLong(Object::kScript, 0);
			// fall through
		case 0x783c2:
			_vm->_objects.spawn(0x78974, obj->get(Object::kX) - 18, obj->get(Object::kY) - 16);
			return true;
		case 0x783e0:
			breakLasers();
			return true;
		case 0x78402:
			updateExplosions();
			return true;
		case 0x78466:
			_vm->setVar(kVarDelay, 0);
			_vm->setVarLong(kVarDelayedCall, 0x78474);
			return true;
		case 0x78474:
			shout(_vm->_objects.hero());
			return true;
		case 0x784a4:	// Into the lasers
			_vm->_interface.runAction(2);
			_vm->writeByte(kLaserZone, 0xff);
			return true;
		case 0x784b6:
			checkRobot(_vm->_objects.hero());
			return true;
		case 0x784e6:	// The console next to the gate
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVar(kVarDelay, 0);
			_vm->setVarLong(kVarDelayedCall, 0x784f8);
			return true;
		case 0x784f8:
			knock();
			return true;
		case 0x7859e:
			captured();
			return true;
		case 0x785b2:
			arriveCaptured(*obj);
			return true;
		case 0x785fc:
			arrive();
			return true;
		case 0x7866a:	// The lasers hit him
			_vm->gameOver(0x802a, 0x78a5e, 58, 94);
			return true;
		case 0x7867e:
			sayBlocked(31, 0x78dc0);
			return true;
		case 0x78698:
			sayBlocked(32, 0x78dc6);
			return true;
		default:
			return false;
		}
	}
};

class Scene5 : public SceneLogic {
private:
	enum {
		kWait = Object::kPathXRepeat, kFlightPath = Object::kPathXRepeat,	// The droids use the fields for paths in another way
		kStepsX = Object::kPathYRepeat, kStepsY = Object::kPathYPos,
		kSilphinaaFrame = 133, kSilphinaaTalking = 141, kFrontDoor = 155, kBackDoor = 156, kDroidFrame = 161,
		kFlagDroidComes = 33,
		kIconUse = 0x853a, kKeypad = 0xb40e, kFinishAction = 0x8a14
	};

	/** The way to the door at the back is open or closed */
	void toggleDoorway() {
		byte *mask = _vm->_background._walkMask;
		for (int y = 136; y < 144; ++y) {
			for (int x = 184; x < 216; ++x)
				mask[y * kScreenWidth + x] ^= 1;
		}
	}

	void setList(uint32 list) {
		_vm->setVarLong(kVarObjectList, list);
	}

	void delay(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void arrive() {
		setList(0x785f2);
		_vm->_objects.spawnSceneObjects();
		setList(0x78612);
		toggleDoorway();
	}

	/** Somebody else is in the house, and Boris is not */
	void arriveDroids() {
		setList(0x78626);
		_vm->_objects.spawnSceneObjects();
		_vm->setVarByte(kVarInputBlocked, 0xff);
		remove(kSilphinaaFrame);
		remove(kFrontDoor);
		_vm->_objects.spawn(0x787b4, 176, 109);
		_vm->_objects.spawn(0x78792, 173, 92);
		_vm->_objects.spawn(0x78730, 100, 110);
		_vm->_objects.spawn(0x78752, 178, 110);
		for (int i = 0; i < 16; ++i)
			_vm->skipFrame();
		_vm->_interface.resetCursor();
		delay(100, 0x7856a);
		_vm->setVar(kVarMusicOverride, 3);
	}

	void remove(int frame) {
		Object *obj = _vm->_objects.findByFrame(frame);
		if (obj)
			obj->set(Object::kFrame, -1);
	}

	/** The hero comes in while Silphinaa walks up to him */
	void letIn(Object &silphinaa) {
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarLong(kVarWaypoints, 0x78b88);
		silphinaa.setLong(Object::kUpdate, 0x7814e);
		walkIn(silphinaa);
	}

	void walkIn(Object &silphinaa) {
		silphinaa.set(kWait, silphinaa.get(kWait) + 1);
		if (silphinaa.get(kWait) < 64)
			return;
		silphinaa.setLong(Object::kUpdate, 0);
		silphinaa.setLong(Object::kScript, 0);
		silphinaa.set(Object::kSpeedX, 0);
		silphinaa.set(Object::kFrame, kSilphinaaTalking);
		delay(0, 0x7817e);
	}

	void talk(int num) {
		_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
		_vm->_interface.talk(num);
	}

	/** Silphinaa goes to the door, and the droids come */
	void startAttack() {
		Object *silphinaa = _vm->_objects.findByFrame(kSilphinaaTalking);
		if (silphinaa) {
			silphinaa->setLong(Object::kScript, 0x7881c);
			silphinaa->setLong(Object::kScriptTimer, 0);
			silphinaa->set(Object::kFlags, silphinaa->get(Object::kFlags) & 0xff00);
			silphinaa->setByte(24, 0);
		}
		_vm->_objects.spawn(0x786f0, 56, 124);
		_vm->playMusic(3);
	}

	void sendDroid() {
		Object *droid = _vm->_objects.spawn(0x78770, 70, 146);
		if (droid)
			droid->setLong(kFlightPath, 0x785c6);
		_vm->setFlag(kFlagDroidComes);
	}

	/** Something flies across the room, along a list of steps with their signs */
	void fly(Object &obj) {
		const uint32 path = obj.getLong(kFlightPath);
		obj.set(kStepsX, obj.get(kStepsX) - 1);
		if (obj.get(kStepsX) >= 0)
			obj.set(Object::kX, obj.get(Object::kX) + ((int8)_vm->readByte(path - 2) < 0 ? -1 : 1));
		obj.set(kStepsY, obj.get(kStepsY) - 1);
		if (obj.get(kStepsY) >= 0) {
			obj.set(Object::kY, obj.get(Object::kY) + ((int8)_vm->readByte(path - 1) < 0 ? -1 : 1));
			return;
		}
		if (_vm->readWord(path)) {
			obj.set(kStepsX, ABS<int>((int8)_vm->readByte(path)));
			obj.set(kStepsY, ABS<int>((int8)_vm->readByte(path + 1)));
			obj.setLong(kFlightPath, path + 2);
			return;
		}

		obj.set(Object::kFrame, -1);
		Object *door = _vm->_objects.findByFrame(kFrontDoor);
		if (door) {
			door->set(kWait, 0);
			door->set(Object::kSpeedX, -1);
			door->setLong(Object::kUpdate, 0x7810c);
		}
	}

	void droidEnters(Object &droid) {
		droid.set(kWait, droid.get(kWait) + 1);
		droid.set(Object::kFrame, (droid.get(kWait) & 8) ? kDroidFrame : kDroidFrame + 1);
		if (droid.get(kWait) < 56)
			return;
		droid.set(Object::kFlags, droid.get(Object::kFlags) & ~Object::kBehindFar);
		droid.set(Object::kSpeedX, 0);
		droid.set(kWait, 16);
		droid.setLong(Object::kUpdate, 0x78328);
	}

	/** The droid follows Boris */
	void droidHunts(Object &droid) {
		const uint32 kFrames = 0x78586, kSpeedsX = kFrames + 16, kSpeedsY = kFrames + 32, kOtherFrames = kFrames + 48;
		droid.set(kWait, droid.get(kWait) - 1);
		if (droid.get(kWait) < 0) {
			const Object &hero = _vm->_objects.hero();
			const Common::Point pos(droid.get(Object::kX), droid.get(Object::kY));
			const Common::Point target(hero.get(Object::kX), hero.get(Object::kY));
			const int direction = (_vm->_walker.directionTo(pos, target) >> 2) * 2;
			droid.set(Object::kSpeedX, 0);
			droid.set(Object::kSpeedY, 0);
			if (Walker::distance(pos, target) >= 6) {
				droid.set(Object::kFrame, _vm->readWord(kFrames + direction));
				droid.set(Object::kSpeedX, (int16)_vm->readWord(kSpeedsX + direction));
				droid.set(Object::kSpeedY, (int16)_vm->readWord(kSpeedsY + direction));
				droid.set(Object::kY, MAX<int>(droid.get(Object::kY), 112));
			}
			checkCapture(droid);
			if (!(droid.get(kWait) & 8))
				droid.set(Object::kFrame, _vm->readWord(kOtherFrames + direction));
		}
		if (droid.get(Object::kX) >= 100)
			_vm->setFlag(-kFlagDroidComes);
	}

	void checkCapture(const Object &droid) {
		const int speedX = droid.get(Object::kSpeedX), speedY = droid.get(Object::kSpeedY);
		const Common::Point front(droid.get(Object::kX) + (speedX > 0 ? 32 : speedX < 0 ? 16 : 0),
			droid.get(Object::kY) + (speedY > 0 ? 16 : 0) + 40);
		const Common::Point feet(_vm->getVar(kVarHeroFeetX), _vm->getVar(kVarHeroFeetY));
		if (Walker::distance(front, feet) <= 24 && !_vm->getVarLong(kVarDelayedCall))
			_vm->gameOver(0x804d, 0x787d6, 59, 84);
	}

	/** The panel at the back door. Boris can use it or smash it */
	void operatePanel() {
		const uint32 record = _vm->getVarLong(kVarAction);
		_vm->writeLong(record + 22, 0);
		_vm->writeLong(record + 34, 0);
		if (_vm->getVarLong(kVarIcon) == kIconUse) {
			_vm->setVarByte(kVarOnWaypoints, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarLong(kVarWaypoints, 0x78b92);
			_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
			return;
		}
		_vm->writeLong(record + 22, kFinishAction);
		_vm->writeLong(record + 34, 0x7893c);
	}

	/** Boris goes upstairs when the droid is far enough in the room */
	void leave() {
		if (_vm->testFlag(kFlagDroidComes))
			delay(25, 0x7848e);
		else
			_vm->changeScene(6, 0);
	}

public:
	Scene5(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x780aa:
			arrive();
			return true;
		case 0x780e2:	// Back from upstairs
			toggleDoorway();
			_vm->_objects.spawn(0x786f0, 56, 124);
			return true;
		case 0x784be:
			arriveDroids();
			return true;
		case 0x7856a:
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->_interface.resetCursor();
			_vm->changeScene(6, 1);
			return true;
		case 0x780f6:	// The front door closes
			obj->set(kWait, obj->get(kWait) + 1);
			if (obj->get(kWait) >= 16) {
				obj->setLong(Object::kUpdate, 0);
				obj->setLong(Object::kSpeedX, 0);
			}
			return true;
		case 0x7810c:	// It opens again
			obj->set(kWait, obj->get(kWait) + 1);
			if (obj->get(kWait) >= 20) {
				obj->set(Object::kFrame, -1);
				_vm->_objects.spawn(0x78712, 10, 110);
			}
			return true;
		case 0x78130:
			letIn(*obj);
			return true;
		case 0x7814e:
			walkIn(*obj);
			return true;
		case 0x78178:
			_vm->_objects.hero().setLong(Object::kUpdate, 0);
			return true;
		case 0x7817e:
			talk(0);
			return true;
		case 0x781b8:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			delay(0, 0x781ca);
			return true;
		case 0x781ca:
			talk(12);
			return true;
		case 0x78206:
			startAttack();
			return true;
		case 0x78240:
			sendDroid();
			return true;
		case 0x7826c:
			fly(*obj);
			return true;
		case 0x782f0:
			droidEnters(*obj);
			return true;
		case 0x78328:
			droidHunts(*obj);
			return true;
		case 0x78406: {
			Object *door = _vm->_objects.findByFrame(kBackDoor);
			if (door) {
				door->setLong(Object::kPathX, 0x78ab4);
				door->setLong(Object::kPathXRepeat, 0);
			}
			return true;
		}
		case 0x78420:
			operatePanel();
			return true;
		case 0x78474:
			_vm->callRoutine(kKeypad, obj);
			return true;
		case 0x7847e:
			delay(25, 0x7848e);
			return true;
		case 0x7848e:
			leave();
			return true;
		default:
			return false;
		}
	}
};

class Scene6 : public SceneLogic {
private:
	enum {
		kWait = Object::kPathXRepeat,
		kShutterFrame = 121, kClothesFrame = 124, kSuitFrame = 116,
		kFlagShutterOpen = 34, kFlagWardrobeOpen = 36, kFlagConsoleWorks = 37,
		kFirstItem = 0xe6f0, kItemCount = 3, kItemSize = 32,
		// Memory of the scene
		kConsole = 0x7891a, kShutter = 0x7895c,
		// The picture of the console, switched on by moving it to the start of the list
		kAnimation = BackgroundAnimations::kBase, kHiddenAnimation = kAnimation + 18
	};

	/** The player opens or closes the shutter with the console */
	void operateShutter() {
		enum { kOpenedText = 104, kClosedText = 108, kStateText = 112, kLength = 6 };
		const bool open = _vm->toggleFlag(kFlagShutterOpen);
		const uint32 src = _vm->_text.sceneLong(open ? kOpenedText : kClosedText), dst = _vm->_text.sceneLong(kStateText);
		ByteArray &data = _vm->_text.sceneData();
		if (src + kLength <= data.size() && dst + kLength <= data.size())
			memmove(&data[dst], &data[src], kLength);

		Object *shutter = _vm->_objects.findByFrame(kShutterFrame);
		if (!shutter)
			return;
		const int y = shutter->get(Object::kY);
		_vm->writeByte(kShutter + 18, 0);
		if (open ? y < 80 : y > 80) {
			shutter->setLong(Object::kPathY, 0);
			return;
		}
		shutter->setLong(Object::kPathY, open ? 0x78726 : 0x78736);
		shutter->setLong(Object::kPathYRepeat, 0);
		if (open)
			_vm->writeByte(kShutter + 18, 2);	// He can jump out
		_vm->_terminal.close();
	}

	void hideAnimation() {
		if (!_vm->validAddress(kHiddenAnimation, 4))
			return;
		_vm->writeLong(kHiddenAnimation, _vm->readLong(kAnimation));
		_vm->writeLong(kAnimation, 0);
	}

	/** The card from the suit fits into the console */
	void allowCard() {
		if (_vm->testFlag(kFlagSuit))
			_vm->writeWord(kConsole + 18, 0x4000);
	}

	void switchConsoleOn() {
		if (_vm->validAddress(kHiddenAnimation, 4))
			_vm->writeLong(kAnimation, _vm->readLong(kHiddenAnimation));
		_vm->writeWord(kConsole + 16, 1);
		_vm->setFlag(kFlagConsoleWorks);
	}

	/** Boris comes up the stairs */
	void arrive(Object &hero) {
		_vm->setVarLong(kVarHeroPathY + 4, 0x78684);
		hero.setLong(Object::kScript, 0x7859c);
		hero.set(Object::kFrame, 18);
		hero.set(Object::kFlags, hero.get(Object::kFlags) | Object::kBehindFar);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		allowCard();
		hideAnimation();
	}

	void changeClothes(Object &hero) {
		enum { kDirection = 16, kTextTime = 40 };
		_vm->_interface.showText(0x8014, kTextTime);
		_vm->setFlag(kFlagSuit);
		allowCard();
		_vm->updateClothes();
		hero.set(Object::kFlags, (hero.get(Object::kFlags) & 0xff) | Object::kIsHero);
		hero.set(Object::kFrame, kSuitFrame);
		_vm->setVar(kVarForcedDirection, kDirection);
		_vm->setVar(kVarForcedDirection - 2, kDirection);
		_vm->setVar(kVarDirection, kDirection);
		for (int i = 0; i < kItemCount; ++i) {
			const uint32 item = kFirstItem + i * kItemSize;
			_vm->_interface.addItem(item + 4, _vm->readLong(item));
		}
		_vm->changeScene(5, 1);
	}

	/** Restore what has happened here before */
	void restoreChanges() {
		if (_vm->testFlag(kFlagConsoleWorks)) {
			_vm->writeWord(kConsole + 16, 1);
			_vm->writeWord(kConsole + 18, 2);
		} else {
			hideAnimation();
		}
		if (_vm->testFlag(kFlagWardrobeOpen))
			_vm->_objects.spawn(0x7853e, 144, 112);
		if (_vm->testFlag(kFlagSuit)) {
			Object *clothes = _vm->_objects.findByFrame(kClothesFrame);
			if (clothes) {
				clothes->setByte(23, 0);
				_vm->writeWord(clothes->getLong(12) + 8, 0x8019);
			}
			if (!_vm->testFlag(kFlagConsoleWorks))
				_vm->writeWord(kConsole + 18, 0x4000);
		}
		if (_vm->testFlag(kFlagShutterOpen)) {
			Object *shutter = _vm->_objects.findByFrame(kShutterFrame);
			if (shutter)
				shutter->set(Object::kY, 57);
			_vm->writeByte(kShutter + 18, 2);
		}
	}

	/** A droid comes up the stairs after a while */
	void waitForDroid(Object &droid) {
		droid.set(kWait, droid.get(kWait) + 1);
		if (droid.get(kWait) < 2000)
			return;
		droid.setLong(Object::kPathX, 0x7877c);
		droid.setLong(Object::kPathY, 0x787a2);
		droid.setLong(Object::kScript, 0x7866e);
		droid.setLong(Object::kPathXRepeat, 0);
		droid.setLong(Object::kPathYRepeat, 0);
		droid.setLong(Object::kScriptTimer, 0);
		droid.setLong(Object::kUpdate, 0x78314);
	}

	void droidHunts(Object &droid) {
		const uint32 kFrames = 0x7848a, kSpeedsX = kFrames + 16, kSpeedsY = kFrames + 32;
		if (droid.getLong(Object::kPathX) || droid.getLong(Object::kPathY) || droid.getLong(Object::kScript))
			return;
		const Object &hero = _vm->_objects.hero();
		const Common::Point pos(droid.get(Object::kX), droid.get(Object::kY));
		const Common::Point target(hero.get(Object::kX), hero.get(Object::kY));
		const int direction = (_vm->_walker.directionTo(pos, target) >> 2) * 2;
		droid.set(Object::kFrame, _vm->readWord(kFrames + direction));
		droid.set(Object::kSpeedX, (int16)_vm->readWord(kSpeedsX + direction));
		droid.set(Object::kSpeedY, (int16)_vm->readWord(kSpeedsY + direction));
		if ((pos.x >> 2) == (target.x >> 2) && (pos.y >> 2) == (target.y >> 2))
			_vm->gameOver(0x800c, 0x78560, 59, 88);
	}

public:
	Scene6(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x780aa:
		case 0x780b0:
			operateShutter();
			return true;
		case 0x78110:
			arrive(*obj);
			return true;
		case 0x78144:
			_vm->toggleFlag(kFlagWardrobeOpen);
			return true;
		case 0x78152:	// The next action closes the wardrobe
			if (_vm->testFlag(kFlagWardrobeOpen))
				_vm->setVarLong(kVarAction, _vm->getVarLong(kVarAction) + 42);
			return true;
		case 0x7816a: {
			Object *clothes = _vm->_objects.findByFrame(kClothesFrame);
			if (clothes) {
				clothes->setLong(Object::kScript, 0x7860a);
				clothes->setLong(Object::kScriptTimer, 0);
			}
			return true;
		}
		case 0x78184:
			changeClothes(_vm->_objects.hero());
			return true;
		case 0x7824c:
			switchConsoleOn();
			return true;
		case 0x782da:
			waitForDroid(*obj);
			return true;
		case 0x78314:
			droidHunts(*obj);
			return true;
		case 0x78382:	// Out of the window
			_vm->changeScene(7, 0);
			return true;
		case 0x78390:	// After the look at the ground floor
			obj->setLong(Object::kScript, 0x78630);
			obj->set(Object::kFrame, kSuitFrame);
			restoreChanges();
			return true;
		case 0x783a8:
			restoreChanges();
			return true;
		case 0x7846e:	// The console can be operated now
			_vm->writeWord(kConsole + 18, 2);
			return true;
		case 0x7847a:
			_vm->queueSpeechDelayed(-1, 0x787c0);
			return true;
		default:
			return false;
		}
	}
};

class Scene7 : public SceneLogic {
private:
	enum {
		kWait = Object::kPathXRepeat, kGunSide = Object::kPathXPos,
		kShotX = Object::kPathXRepeat, kShotY = Object::kPathYRepeat,
		kCarFrame = 154, kDroidFrame = 160, kFlagCarOpen = 38,
		kUseItem = 0x855c,	// The player has chosen an item to use
		// Memory of the scene
		kBorisHit = 0x78486, kCarX = 0x78488, kCarY = 0x7848a, kShotDefinition = 0x78544
	};

	void prepareDroid(Object &droid, int time, int gunSide) {
		droid.set(kWait, time);
		droid.set(kGunSide, gunSide);
	}

	/** Boris sits in the car and leaves, past the droids */
	void arriveInCar() {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		Object &hero = _vm->_objects.hero();
		hero.set(Object::kFlags, hero.get(Object::kFlags) | Object::kHidden);
		_vm->setVar(kVarMusicOverride, -1);
		for (int i = 0; i < 3; ++i) {
			Object *droid = _vm->_objects.findByFrame(kDroidFrame);
			if (!droid)
				break;
			droid->set(Object::kFrame, kDroidFrame + 2);
			droid->set(kWait, 0);
			droid->set(Object::kX, droid->get(Object::kX) + 96);
			droid->setLong(Object::kUpdate, 0);
		}
		Object *car = _vm->_objects.findByFrame(kCarFrame);
		if (car) {
			car->setLong(Object::kScript, 0x78658);
			car->setLong(Object::kScriptTimer, 0);
		}
	}

	/** Parts that are drawn on the car */
	void followCar(Object &obj, int dx, int dy) {
		obj.set(Object::kX, (int16)_vm->readWord(kCarX) + dx);
		obj.set(Object::kY, (int16)_vm->readWord(kCarY) + dy);
	}

	void waitForDroid(Object &droid) {
		droid.set(kWait, droid.get(kWait) - 1);
		if (droid.get(kWait) >= 0)
			return;
		droid.setLong(Object::kScript, 0x786d8);
		droid.setLong(Object::kScriptTimer, 0);
		droid.setLong(Object::kUpdate, 0);
		droid.set(Object::kFlags, droid.get(Object::kFlags) & ~Object::kHidden);
	}

	void shoot(Object &droid) {
		enum { kPause = 24, kShotDepth = 74 };
		droid.set(kWait, droid.get(kWait) - 1);
		if (droid.get(kWait) >= 0)
			return;
		droid.set(kWait, kPause);
		Object *shot = _vm->_objects.spawn(kShotDefinition, droid.get(Object::kX) + droid.get(kGunSide), droid.get(Object::kY));
		if (!shot)
			return;
		shot->set(kShotX, shot->get(Object::kX));
		shot->set(kShotY, shot->get(Object::kY) + 60);
		shot->set(Object::kDepth, kShotDepth);
		// This changes the definition, so it is for the next shot
		const int random = _vm->getRandomNumber(0xffff);
		_vm->writeWord(kShotDefinition + 8, (random & 32) ? -(random & 7) : random & 7);
	}

	/** A shot comes nearer until it hits Boris or leaves the picture */
	void updateShot(Object &shot) {
		const int distance = _vm->getVar(kVarPerspectiveDistance), centerX = _vm->getVar(kVarPerspectiveX);
		const int centerY = _vm->getVar(kVarPerspectiveY) - 45, depth = shot.get(Object::kDepth);
		if (!distance)
			return;
		shot.set(Object::kX, (shot.get(kShotX) - centerX) * (distance - depth) / distance + centerX);
		shot.set(Object::kY, (shot.get(kShotY) - centerY) * (distance - depth) / distance + centerY);
		shot.set(kShotX, shot.get(kShotX) + shot.get(Object::kSpeedX));
		shot.set(Object::kDepth, depth - 4);
		if (depth - 4 < 0)
			shot.set(Object::kFrame, -1);

		const Object &hero = _vm->_objects.hero();
		const int nearest = shot.get(Object::kDepth) - 20, heroDepth = hero.get(Object::kDepth);
		const int left = shot.get(Object::kX) + 4, heroX = hero.get(Object::kX);
		if (_vm->readByte(kBorisHit) || nearest >= heroDepth || nearest + 8 < heroDepth || left < heroX || left + 8 >= heroX + 28)
			return;
		_vm->writeByte(kBorisHit, 0xff);
		_vm->setVarLong(kVarHeroEffect, ObjectManager::kEffectFlash);
		_vm->setVarLong(kVarHeroEffectStep, 0);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVar(kVarDelay, 100);
		_vm->setVarLong(kVarDelayedCall, 0x78450);
	}

	/** The computer of the suit opens the car. Then he can get in */
	void touchCar(Object &hero) {
		const uint32 record = _vm->getVarLong(kVarAction);
		const bool open = _vm->testFlag(kFlagCarOpen);
		if (_vm->getVarLong(kVarIcon) == kUseItem) {
			hero.setLong(Object::kUpdate, kWalkRoutine);
			_vm->setVarByte(kVarInputBlocked, 0);
			if (open) {
				_vm->_interface.flashCursor(3);
				return;
			}
			_vm->setFlag(kFlagCarOpen);
			_vm->_objects.spawn(0x78562, 217, 146);
		} else if (open) {
			_vm->writeLong(record + 26, 0x78942);
			_vm->writeLong(record + 30, 0);
			_vm->writeLong(record + 34, 0x7860a);
			_vm->writeLong(record + 18, 0);
		} else if (!_vm->testFlag(kFlagSuit)) {
			_vm->writeLong(record + 34, 0x7878a);
		}
	}

public:
	Scene7(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x780b0:
			prepareDroid(*obj, 750, 16);
			return true;
		case 0x780c8:
			prepareDroid(*obj, 1000, -14);
			return true;
		case 0x780da:
			prepareDroid(*obj, 1250, 45);
			return true;
		case 0x780f8:	// From the street
			if (_vm->testFlag(kFlagSuit))
				_vm->setVar(kVarMusicOverride, 4);
			return true;
		case 0x7810c:	// Out of the window
			_vm->setVar(kVarDelay, 0);
			_vm->setVarLong(kVarDelayedCall, 0x7812c);
			_vm->setVar(kVarMusicOverride, 4);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x7812c:
			_vm->_interface.runAction(0);
			return true;
		case 0x78138:
			arriveInCar();
			return true;
		case 0x78188:
			_vm->playMusic(5);
			return true;
		case 0x78194: {
			Object *car = _vm->_objects.findByFrame(kCarFrame);
			if (car)
				car->set(Object::kY, car->get(Object::kY) + 1);
			return true;
		}
		case 0x781a6:
			_vm->writeWord(kCarX, obj->get(Object::kX));
			_vm->writeWord(kCarY, obj->get(Object::kY));
			obj->set(Object::kDepth, 130);
			return true;
		case 0x781be:
			obj->set(kWait, (obj->get(kWait) + 1) & 3);
			if (obj->get(kWait))
				followCar(*obj, -18, 23);
			else
				obj->set(Object::kFrame, -1);
			return true;
		case 0x781ec:
			followCar(*obj, 8, 28);
			return true;
		case 0x78208:
			waitForDroid(*obj);
			return true;
		case 0x7822c:
			shoot(*obj);
			return true;
		case 0x7828e:
			updateShot(*obj);
			return true;
		case 0x78342:
			touchCar(_vm->_objects.hero());
			return true;
		case 0x783e8: {	// He is in the car. The first droid does not wait any longer
			Object *droid = nullptr;
			for (int i = 1; i < ObjectManager::kObjectCount && !droid; ++i) {
				Object *other = _vm->_objects.get(i);
				if (other->active() && other->getLong(Object::kUpdate) == 0x78208 && other->get(kGunSide) == 16)
					droid = other;
			}
			if (droid)
				droid->set(kWait, 0);
			_vm->_objects.spawn(0x78580, 217, 147);
			return true;
		}
		case 0x78408:	// He flies away
			_vm->changeScene(9, 5);
			return true;
		case 0x78420:	// To the street. A robot waits there if he wears the suit
			_vm->changeScene(4, _vm->testFlag(kFlagSuit) ? 3 : 2);
			return true;
		case 0x78442:	// Look at the controls of the car
			_vm->changeScene(8, 0);
			return true;
		case 0x78450:
			_vm->gameOver(0x8004, 0x7859e, 59, 88);
			return true;
		case 0x78464:
			_vm->queueSpeechDelayed(-1, 0x7848c);
			return true;
		case 0x78474:
			_vm->queueSpeechDelayed(39, 0x78490);
			return true;
		default:
			return false;
		}
	}
};

class Scene8 : public SceneLogic {
private:
	enum {
		kFlagCanDrive = 40, kFlagCardInserted = 41,
		kKeypad = 0x78266,	// Memory of the scene
		kList = BackgroundAnimations::kBase, kEntrySize = 14,
		// Addresses of the hidden animations
		kStart = kList + 88, kFirst = kList + 92, kSecond = kList + 96, kThird = kList + 100, kFourth = kList + 104
	};

	/** Show a hidden animation. The entry after it ends the list */
	void showAnimation(int num, uint32 source, int speed, int counter) {
		const uint32 entry = kList + num * kEntrySize;
		if (!_vm->validAddress(kFourth, 4))
			return;
		_vm->writeLong(entry, _vm->readLong(source));
		_vm->writeWord(entry + 4, speed);
		_vm->writeWord(entry + 6, counter);
		_vm->writeLong(entry + 8, 0);
		_vm->writeWord(entry + 12, 0);
		_vm->writeLong(entry + kEntrySize, 0);
	}

	void callLater(int frames, uint32 routine) {
		_vm->setVarLong(kVarDelayedCall, routine);
		_vm->setVar(kVarDelay, frames);
	}

	/** The displays go on */
	void startDisplays() {
		showAnimation(0, kFirst, 2, 2);
		showAnimation(1, kSecond, 3, 7);
	}

	/** All displays are on, and the keypad works */
	void finishDisplays() {
		showAnimation(1, kThird, 2, 2);
		showAnimation(2, kFourth, 3, 4);
		_vm->setVarByte(kVarInputBlocked, 0);
		_vm->writeWord(kKeypad + 18, 2);
	}

public:
	Scene8(UniverseEngine *vm) : SceneLogic(vm) {}

	/** He cannot walk while he sits in the car */
	bool isIdle(uint32 heroUpdate) const override { return !heroUpdate; }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x780a0:	// He sits down
			callLater(4, 0x780b4);
			// fall through
		case 0x780c4:
			_vm->_objects.hero().setLong(Object::kUpdate, 0);
			if (_vm->testFlag(kFlagCardInserted)) {
				// The original inserts the card again
				startDisplays();
				finishDisplays();
			}
			return true;
		case 0x780b4:
			_vm->_interface.heroSay(0x8007);
			return true;
		case 0x780f0:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x780f6:	// The card is in the slot
			_vm->setFlag(kFlagCardInserted);
			_vm->_interface.removeUsedItem();
			if (_vm->validAddress(kFourth, 4)) {
				_vm->writeLong(kList, _vm->readLong(kStart));
				_vm->writeWord(kList + 4, 2);
				_vm->writeWord(kList + 6, 29);
			}
			callLater(109, 0x78134);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x78134:
			startDisplays();
			callLater(21, 0x7816a);
			return true;
		case 0x7816a:
			finishDisplays();
			return true;
		case 0x7819e:	// The code was right
			_vm->setFlag(kFlagCanDrive);
			_vm->changeScene(7, 2);
			return true;
		default:
			return false;
		}
	}
};

/** The stars that fly past the car */
class Stars {
private:
	enum { kCount = 100, kColor = 24, kTop = 50, kLines = 93 };
	UniverseEngine *_vm;
	int _x[kCount], _y[kCount], _z[kCount];
	const bool _fromSide;	// They come from the left instead of the middle
	const bool _below;	// Only the lower half of the screen

	int randomCoordinate(int mask) {
		const int value = _vm->getRandomNumber(0xffff);
		return value & 0x8000 ? -(value & mask) : value & mask;
	}

public:
	Stars(UniverseEngine *vm, bool fromSide = false, bool below = false) : _vm(vm), _fromSide(fromSide), _below(below) {
		for (int i = 0; i < kCount; ++i) {
			_x[i] = fromSide ? (_vm->getRandomNumber(0xffff) + 64) & 511 : randomCoordinate(255);
			_y[i] = randomCoordinate(fromSide ? 255 : 127);
			_z[i] = _vm->getRandomNumber(255);
			if (below) {
				_x[i] |= 1;
				_y[i] = _vm->getRandomNumber(255) | 1;
			}
		}
	}

	/** Draw all stars and move them. In a jump they come back at other places */
	void draw(int step, bool jump) {
		for (int i = 0; i < kCount; ++i) {
			const int distance = _z[i] + 32;
			const int x = _x[i] * 64 / distance + (_fromSide ? 0 : kScreenWidth / 2);
			const int y = _y[i] * 64 / distance + (_fromSide || _below ? kScreenHeight / 2 : (int)kTop);
			_z[i] -= step;
			if (_z[i] < 0) {
				_z[i] &= 255;
				if (!_z[i])
					_z[i] = 255;
				if (_fromSide)
					continue;
				_x[i] = jump ? randomCoordinate(255) : -_x[i];
				if (!_below)
					_y[i] = jump ? randomCoordinate(127) : -_y[i];
			}
			if (x >= 0 && x < kScreenWidth && y >= 0 && y < (_fromSide || _below ? (int)kScreenHeight : (int)kLines))
				_vm->drawStar(y * kScreenWidth + x, kColor);
		}
	}
};

/** What both cars have in common: the map of the stars, the flight to a place and the way down to a planet */
class CarFlight : public SceneLogic {
protected:
	enum {
		kFlagLanded = 42, kFlagFlying = 43,

		kVarSpeed = 120, kVarPlace = 1648, kVarQuadrants = 1650, kVarPlanet = 1652,
		kVarPlaceText = 1662, kVarPlaceObject = 2134,

		// Memory of the scene
		kPlaceObjects = 0x780e6,
		// Positions in the texts of the scene
		kPageMessage = 48, kPageQuadrants = 52, kPageDangerous = 56,

		kSurfaceFrames = 3, kSurfaceHeight = 100, kSurfacePlane = kScreenWidth / 8 * kSurfaceHeight
	};

	/** Where a scene has its data and routines */
	struct Layout {
		int scene;
		uint32 idle, slowDown, speedUp, jump, travel, watchPlayer;
		uint32 quadrants[4];			// Options of the terminal
		uint32 placeText, quadrantScenes;	// Memory of the scene
		uint32 surfaceData;			// Position after the block of the scene
		int leaveMusic, landedMusic;
	};

	const Layout &_layout;
	Stars _stars;
	StarMap _map;
	ByteArray _surface;
	int _surfaceFrame;

	/** The car is on its way, or stands still */
	virtual void startFlight() {
		_vm->_objects.hero().setLong(Object::kUpdate, _layout.idle);
		_vm->setVar(kVarSpeed, 6);
	}

	virtual void land() {
		_vm->_objects.hero().setLong(Object::kUpdate, _layout.idle);
		_vm->_interface.resetCursor();
		_vm->setVar(kVarMusicOverride, _layout.landedMusic);
	}

	/** Show the place that the car has reached */
	void arrive() {
		startFlight();
		spawnObjects(kPlaceObjects);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->writeWord(_layout.placeText, _vm->getVar(kVarPlaceText));
		_vm->setVar(kVarSpeed, 64);
		_vm->_objects.hero().setLong(Object::kUpdate, _layout.slowDown);
	}

	/** Look up the place. Returns true if a story waits there */
	bool readPlace() {
		_vm->writeLong(kPlaceObjects, _vm->getVarLong(kVarPlaceObject));
		return (int16)_vm->readWord(kPlaceObjects) == -2;
	}

	void spawnObjects(uint32 list) {
		_vm->setVarLong(kVarObjectList, list);
		_vm->_objects.spawnSceneObjects();
		_vm->setVarLong(kVarObjectList, 0);
	}

	void callLater(int frames, uint32 routine) {
		_vm->setVarLong(kVarDelayedCall, routine);
		_vm->setVar(kVarDelay, frames);
	}

	void leave(uint32 place) {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->_objects.hero().setLong(Object::kUpdate, _layout.speedUp);
		_vm->playMusic(_layout.leaveMusic);

		const uint16 object = _vm->readWord(place + 12);
		_vm->setVar(kVarPlaceObject, object);
		_vm->setVar(kVarPlaceObject + 2, object & 1 ? 0 : 256);
		_vm->setVar(kVarPlace, object);
		_vm->setVar(kVarPlaceText, _vm->readWord(place + 14) | 0x8000);
		_vm->setVar(kVarQuadrants, _vm->readWord(place + 16));
		_vm->setVar(kVarPlanet, _vm->readWord(place + 18));

		Object *planet = _vm->_objects.get(1);
		if (planet)
			planet->set(Object::kSpeedX, planet->get(Object::kX) >= 160 ? 1 : -1);
	}

	/** Long traces of the stars, and a flash */
	void jump() {
		enum { kSteps = 4, kTraces = 16, kWhite = 24, kPictureHeight = 200 };
		for (int i = 0; i < kSteps; ++i) {
			for (int j = 0; j < kTraces; ++j)
				_stars.draw(8, true);
			_vm->waitFrames(1);
		}
		memset(_vm->stage(), _vm->isDOS() ? DosGraphics::sceneColor(kWhite) : (byte)kWhite, kScreenWidth * kPictureHeight);
		_vm->waitFrames(1);
		_vm->setVarByte(kVarInputBlocked, 0);
		_vm->changeScene(_layout.scene, 4);
	}

	void descend() {
		if (_vm->testFlag(kFlagLanded) || _vm->getVar(kVarPlace) < 0)
			return;
		_vm->setFlag(kFlagLanded);
		_vm->setFlag(-kFlagFlying);
		_vm->_interface.flashCursor(2);
		_vm->_terminal.close();
		_vm->changeScene(_layout.scene, 3);
	}

	void ascend() {
		if (!_vm->testFlag(kFlagLanded))
			return;
		_vm->setFlag(-kFlagLanded);
		_vm->setFlag(kFlagFlying);
		_vm->_terminal.close();
		_vm->changeScene(_layout.scene, 4);
	}

	void chooseQuadrant(int num) {
		const int planet = _vm->getVar(kVarPlanet);
		if (!((_vm->getVar(kVarQuadrants) >> num) & 1) || planet < 0) {
			_vm->_terminal.showPage(kPageDangerous);
			return;
		}
		const uint32 entry = _layout.quadrantScenes + planet * 16 + num * 4;
		const int entrance = (int16)_vm->readWord(entry), scene = (int16)_vm->readWord(entry + 2);
		if (scene < 0) {
			_vm->_terminal.showPage(kPageDangerous);
			return;
		}
		_vm->_terminal.close();
		_vm->changeScene(scene, entrance);
	}

	void drawSurface() {
		if (_vm->isDOS()) {
			const int kFirstLine = 2, kDosHeight = 110;
			_surfaceFrame = (_surfaceFrame + 1) % kSurfaceFrames;
			const uint size = kScreenWidth * kDosHeight;
			if (_surface.empty()) {
				for (int i = 0; i < kSurfaceFrames; ++i)
					_surface.push_back(_vm->_dosGraphics.archive().read(Common::String::format("SCENE09%c.BIN", 'C' + i)));
			}
			if (_surface.size() >= size * kSurfaceFrames)
				memcpy(_vm->stage() + kFirstLine * kScreenWidth, &_surface[_surfaceFrame * size + kFirstLine * kScreenWidth], size - kFirstLine * kScreenWidth);
			return;
		}
		if (_surface.empty())
			_surface = unpackRNC(_vm->_scene.file(), _vm->_scene.filePos(_layout.surfaceData));
		_surfaceFrame = (_surfaceFrame + 1) % kSurfaceFrames;
		const uint32 start = _surfaceFrame * kSurfacePlane * 6;
		if (_surface.size() < start + kSurfacePlane * 6)
			return;
		for (int i = 0; i < kSurfacePlane * 8; ++i) {
			byte color = 0;
			for (int p = 0; p < 6; ++p)
				color |= ((_surface[start + p * kSurfacePlane + (i >> 3)] >> (7 - (i & 7))) & 1) << p;
			_vm->_canvas[2 * kScreenWidth + i] = color;
		}
	}

public:
	CarFlight(UniverseEngine *vm, const Layout &layout, bool isSecondCar)
		: SceneLogic(vm), _layout(layout), _stars(vm), _map(vm, isSecondCar), _surfaceFrame(0) {}

	bool isIdle(uint32 heroUpdate) const override { return heroUpdate == _layout.idle; }

	void drawBehindObjects() override {
		if (_vm->testFlag(kFlagLanded))
			drawSurface();
		else
			_stars.draw(_vm->getVar(kVarSpeed) >> 2, false);
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (_map.call(address))
			return true;
		if (!obj)
			return false;

		if (address == _layout.idle) {	// The hero is not in the picture
			_vm->callRoutine(kWalkRoutine, obj);
			_vm->setVar(kVarHeroX, -180);
			_vm->setVar(kVarHeroY, 0);
			return true;
		}
		if (address == _layout.slowDown) {
			_vm->setVar(kVarSpeed, _vm->getVar(kVarSpeed) - 2);
			if (_vm->getVar(kVarSpeed) < 8) {
				obj->setLong(Object::kUpdate, _layout.idle);
				_vm->setVarByte(kVarInputBlocked, 0);
			}
			return true;
		}
		if (address == _layout.speedUp) {
			if (_vm->getVar(kVarSpeed) < 128) {
				_vm->setVar(kVarSpeed, _vm->getVar(kVarSpeed) + 1);
			} else {
				obj->setLong(Object::kUpdate, _layout.idle);
				callLater(0, _layout.jump);
			}
			return true;
		}
		if (address == _layout.jump) {
			jump();
			return true;
		}
		if (address == _layout.travel) {
			leave(argument);
			return true;
		}
		if (address == _layout.watchPlayer) {	// The player has clicked on the large monitors
			_vm->_interface.runAction(0);
			_vm->setVarByte(kVarOnWaypoints, 0);
			return true;
		}
		for (int i = 0; i < ARRAYSIZE(_layout.quadrants); ++i) {
			if (address == _layout.quadrants[i]) {
				chooseQuadrant(i);
				return true;
			}
		}

		// Options of the terminal
		switch (address) {
		case 0x78102:	// Navigate course
			if (_vm->testFlag(kFlagFlying)) {
				_vm->_terminal.close();
				_map.open();
			}
			return true;
		case 0x78108:
			descend();
			return true;
		case 0x7810e:
			if (_vm->testFlag(kFlagLanded))
				_vm->_terminal.showPage(kPageQuadrants);
			return true;
		case 0x78114:
			ascend();
			return true;
		default:
			return false;
		}
	}
};

/** The flight in the first car */
class Scene9 : public CarFlight {
private:
	enum {
		kTime = Object::kPathXRepeat,
		kEndOfWatch = 0x78e46, kNextStory = 0x78eb6,

		kFlagSecondQuadrant = 44,

		// Memory of the scene
		kStoryObjects = 0x780ce, kPlanetObjects = 0x780da
	};

	static const Layout kLayout;

	void openQuadrant() {
		if (_vm->testFlag(kFlagSecondQuadrant)) {
			_vm->writeWord(0x79482, 8);
			_vm->setVar(kVarQuadrants, 8);
		}
	}

	void startFlight() override {
		openQuadrant();
		CarFlight::startFlight();
		_vm->playMusic(58);
	}

	void land() override {
		openQuadrant();
		CarFlight::land();
	}

	/** Something is in the way, and a message comes in */
	void startStory() {
		_vm->setVarByte(kVarOnlyWatch, 0xff);
		startFlight();
		spawnObjects(kStoryObjects);
		_vm->setVarByte(kVarInputBlocked, 0xff);
	}

	void waitForMessage(Object &obj) {
		obj.set(kTime, obj.get(kTime) + 1);
		if (obj.get(kTime) < 80)
			return;
		obj.set(Object::kSpeedY, 0);
		obj.setLong(Object::kUpdate, 0);
		callLater(0, kEndOfWatch);
	}

public:
	Scene9(UniverseEngine *vm) : CarFlight(vm, kLayout, false) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (CarFlight::call(address, obj, argument))
			return true;
		if (!obj)
			return false;

		switch (address) {
		// Entrances
		case 0x7814c:
			startStory();
			return true;
		case 0x78196: {
			startFlight();
			spawnObjects(kPlanetObjects);
			Object *planet = _vm->_objects.findByFrame(116);
			if (planet) {
				planet->setLong(Object::kUpdate, 0);
				planet->setLong(Object::kPathY, 0x79188);
			}
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(25, 0x781e4);
			return true;
		}
		case 0x781e4:
			_vm->setVarByte(kVarInputBlocked, 0);
			return true;
		case 0x7825e:
			if (_vm->testFlag(kFlagLanded))
				land();
			else
				startFlight();
			return true;
		case 0x78282:
			land();
			return true;
		case 0x782d0:
			if (readPlace())
				startStory();
			else
				arrive();
			return true;
		case 0x78336:	// Out of the city
			startFlight();
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(25, 0x78358);
			return true;
		case 0x78358:
			_vm->changeScene(15, 0);
			return true;

		case 0x78e30:
			waitForMessage(*obj);
			return true;
		case kEndOfWatch:
			_vm->waitFrames(50);
			_vm->_terminal.open(kPageMessage, true);
			callLater(125, kNextStory);
			return true;
		case kNextStory:
			_vm->_terminal.close();
			_vm->changeScene(12, 0);
			return true;

		default:
			return false;
		}
	}
};

const CarFlight::Layout Scene9::kLayout = {
	9, 0x78368, 0x7837c, 0x78aec, 0x78afa, 0x78a4e, 0x7907a, { 0x78fc6, 0x78fca, 0x78fce, 0x78fd2 },
	0x79150, 0x7953c, 44102, 59, 60
};

/** The car from the liner. It leads to other planets, and later to a ship that waits for Boris */
class Scene45 : public CarFlight {
private:
	enum {
		kTime = Object::kPathXRepeat, kWatchTime = 180,
		kFlagReady1 = 140, kFlagReady2 = 142,
		kVarMapY = 1634, kVarPlaceX = 1636, kVarPlaceY = 1638,
		kStorySprites = 24258, kMessage = 0x8030,
		// Later calls
		kReadMessage = 0x78318, kNextStory = 0x783b0
	};

	static const Layout kLayout;

	/** Something large flies past, when Boris is ready for it */
	void startStory() {
		if (!_vm->testFlag(kFlagReady1) || !_vm->testFlag(kFlagReady2)) {
			arrive();
			return;
		}
		startFlight();
		if (!_vm->loadSprites(kStorySprites, _vm->_sprites.size()))
			warning("The flight has no sprites at %d", kStorySprites);
		_vm->setVarByte(kVarOnlyWatch, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarByte(kVarCursorHidden, 0xff);
		_vm->_objects.spawn(0x7902e, -180, 0);
		_vm->_objects.spawn(0x790d8, -180, 88);
	}

public:
	Scene45(UniverseEngine *vm) : CarFlight(vm, kLayout, true) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (CarFlight::call(address, obj, argument))
			return true;
		if (!obj)
			return false;

		switch (address) {
		// Entrances
		case 0x7814c:
			startStory();
			return true;
		case 0x781be:
			startFlight();
			return true;
		case 0x78236:
			if (_vm->testFlag(kFlagLanded))
				land();
			else
				startFlight();
			return true;
		case 0x7824c:
			land();
			return true;
		case 0x78296:
			if (readPlace())
				startStory();
			else
				arrive();
			return true;
		case 0x782f2:	// Out of the liner
			_vm->setVar(kVarMapY, 0);
			_vm->setVar(kVarPlaceX, 66);
			_vm->setVar(kVarPlaceY, 36);
			startFlight();
			callLater(4, kReadMessage);
			return true;
		case kReadMessage:
			_vm->_interface.heroSay(kMessage);
			return true;

		case 0x78370:	// The ship has passed
			obj->set(kTime, obj->get(kTime) + 1);
			if (obj->get(kTime) < kWatchTime)
				return true;
			obj->setLong(Object::kUpdate, 0);
			_vm->_terminal.open(kPageMessage, true);
			callLater(300, kNextStory);
			return true;
		case kNextStory:
			_vm->_terminal.close();
			_vm->changeScene(55, 0);
			return true;
		default:
			return false;
		}
	}
};

const CarFlight::Layout Scene45::kLayout = {
	45, 0x78342, 0x78356, 0x78b1c, 0x78b2a, 0x78a82, 0x7900a, { 0x78f56, 0x78f5a, 0x78f5e, 0x78f62 },
	0x79102, 0x79498, 46756, 74, 75
};

/** The Baron gets his order. Boris sees it in a vision */
class Scene15 : public SceneLogic {
public:
	Scene15(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x78092:	// Entrance
			_vm->setVarByte(kVarHeroLocked, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarCursorHidden, 0xff);
			return true;
		case 0x780a0:	// End of the animation
			_vm->changeScene(9, 0);
			return true;
		default:
			return false;
		}
	}
};

/** A planet with creatures in holes, and with a hermit who likes to eat what is in them */
class Scene10 : public SceneLogic {
private:
	enum {
		kWait = Object::kPathXRepeat, kNumber = Object::kPathXPos, kStartX = Object::kPathYRepeat, kTarget = 12,

		kFlagCrystal = 44, kFlagBlobs = 45, kFlagRock = 46,

		// Items, in the executable. The flags of an item are before it
		kItemBlobs = 0xe814, kItemCrystal = 0xe914, kInventory = 0x1373c, kInventorySize = 50,

		// Memory of the scene
		kThrownRock = 0x7809e, kCreatureHit = 0x78622, kCreatureHides = 0x78623, kDroidWorks = 0x78624, kAllCollected = 0x78625,
		kCarX = 0x78626, kCarY = 0x78628, kDroidX = 0x7862a, kBlobsLeft = 0x7862c, kEmptyHoles = 0x7863a,
		kHoleTarget = 0x78c6c, kFirstScreens = 0x78c7c
	};

	void setScript(Object &obj, uint32 script) {
		obj.setLong(Object::kScript, script);
		obj.setLong(Object::kScriptTimer, 0);
	}

	void placeHole(Object &hole, int num) {
		hole.set(kNumber, num);
		if (!((_vm->readWord(kEmptyHoles) >> num) & 1))
			return;
		hole.set(Object::kFrame, 136);
		hole.setLong(Object::kScript, 0);
		hole.setLong(Object::kUpdate, 0);
		hole.setByte(22, 0);
		hole.setLong(kTarget, kHoleTarget);
		_vm->_objects.spawn(0x78ae0, hole.get(Object::kX) + 20, hole.get(Object::kY) + 40);
	}

	void updateCreature(Object &creature) {
		if (_vm->testFlag(kFlagCrystal))
			return;
		if (_vm->readByte(kCreatureHit)) {
			setScript(creature, 0x78f22);
			creature.setLong(Object::kUpdate, 0);
			_vm->writeWord(kCreatureHit, 0);
			_vm->writeWord(kEmptyHoles, _vm->readWord(kEmptyHoles) | (1 << creature.get(kNumber)));
			return;
		}
		if (_vm->readByte(kCreatureHides))
			return;
		creature.set(kWait, creature.get(kWait) - 1);
		if (creature.get(kWait) >= 0)
			return;
		creature.set(kWait, _vm->getRandomNumber(511) | 32);
		setScript(creature, 0x78eea);
		creature.setLong(Object::kUpdate, 0);
	}

	/** Small creatures come out of the hole, up to seven */
	void releaseBlob(Object &hole) {
		if (_vm->readByte(kDroidWorks) || hole.get(kNumber) == 7)
			return;
		hole.set(kWait, hole.get(kWait) + 1);
		if (hole.get(kWait) != 4)
			return;
		hole.set(kWait, 0);
		hole.set(kNumber, hole.get(kNumber) + 1);
		Object *blob = _vm->_objects.spawn(0x78b02, hole.get(Object::kX) - _vm->getVar(kVarScrollX), hole.get(Object::kY) - _vm->getVar(kVarScrollY) + 4);
		if (blob)
			blob->set(Object::kDepth, 177);
	}

	/** They hop around until the droid is there */
	void moveBlob(Object &blob) {
		const int x = blob.get(Object::kX);
		if (_vm->readByte(kDroidWorks)) {
			if (x <= -16 || x >= kScreenWidth)
				return;
			blob.setLong(Object::kUpdate, 0x782ca);
			blob.setLong(Object::kPathY, 0);
			blob.setLong(Object::kScript, 0x7901a);
			_vm->writeWord(kBlobsLeft, _vm->readWord(kBlobsLeft) + 1);
			return;
		}
		const bool right = x < 0 || (x < kScreenWidth && _vm->getRandomNumber(3) < 2);
		blob.set(Object::kSpeedX, right ? 1 : -1);
	}

	void collectBlob(Object &blob) {
		const int x = blob.get(Object::kX), droidX = (int16)_vm->readWord(kDroidX);
		int speed = blob.get(Object::kSpeedX);
		if (ABS(droidX - 4 - x) <= 16) {
			if (speed)
				speed += speed < 0 ? 1 : -1;
			blob.set(Object::kSpeedX, speed);
			if (!speed) {
				blob.set(Object::kFrame, -1);
				_vm->writeWord(kBlobsLeft, _vm->readWord(kBlobsLeft) - 1);
				if (!_vm->readWord(kBlobsLeft))
					_vm->writeByte(kAllCollected, 0xff);
				return;
			}
		}
		if (x > droidX)
			blob.set(Object::kSpeedX, MAX(speed - 1, -5));
		else
			blob.set(Object::kSpeedX, MIN(speed + 1, 5));
	}

	void sendDroid() {
		const int x = _vm->getVar(kVarHeroScreenX) - 8, y = _vm->getVar(kVarHeroScreenY) - 16;
		Object *droid = _vm->_objects.spawn(x > 160 ? 0x78b60 : 0x78b7e, x, y);
		if (droid)
			droid->set(kStartX, droid->get(Object::kX) & ~3);
	}

	void moveDroid(Object &droid) {
		droid.set(kWait, droid.get(kWait) + 1);
		const int x = droid.get(Object::kX) & ~3;
		if ((uint16)droid.get(kWait) < 16 && x != 160) {
			droid.set(Object::kX, droid.get(Object::kX) + (x < 160 ? 2 : -2));
			return;
		}
		droid.setLong(Object::kUpdate, 0x784fe);
		_vm->writeWord(kDroidX, droid.get(Object::kX));
		_vm->writeByte(kDroidWorks, 0xff);
	}

	void returnDroid(Object &droid) {
		if (!_vm->readByte(kAllCollected))
			return;
		const int x = droid.get(Object::kX) & ~3, start = droid.get(kStartX);
		if (x != start) {
			droid.set(Object::kX, droid.get(Object::kX) + (x < start ? 2 : -2));
			return;
		}
		setScript(droid, droid.get(Object::kX) > 160 ? 0x791de : 0x7920e);
		droid.setLong(Object::kUpdate, 0);
		_vm->_walker.idle(_vm->_objects.hero());
		_vm->setVarByte(kVarInputBlocked, 0);
		_vm->setVar(kVarDelay, 0);
		_vm->setVarLong(kVarDelayedCall, 0x7856a);
		_vm->writeWord(kDroidWorks, 0);
	}

	void takeBlobs() {
		_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
		if (_vm->testFlag(kFlagBlobs))
			return;
		_vm->_interface.addItem(kItemBlobs, _vm->readLong(kItemBlobs - 4));
		_vm->setFlag(kFlagBlobs);
		_vm->queueSpeech(48, 0x79236);
	}

	/** The hermit gives a crystal for the blobs */
	void swapItems() {
		for (int i = 0; i < kInventorySize; ++i) {
			const uint32 slot = kInventory + i * 8;
			if (_vm->readLong(slot) != kItemBlobs)
				continue;
			_vm->writeLong(slot, kItemCrystal);
			_vm->writeLong(slot + 4, _vm->readLong(kItemCrystal - 4));
			_vm->setFlag(kFlagCrystal);
			_vm->setFlag(-kFlagBlobs);
			return;
		}
	}

	void throwRock() {
		Object *rock = _vm->_objects.spawn(0x78b24, 188, 131);
		for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
			if (rock && _vm->_objects.get(i) == rock)
				_vm->writeWord(kThrownRock, i);
		}
		if (_vm->getVarLong(kVarUsedItem)) {
			_vm->_interface.removeUsedItem();
			_vm->setVarLong(kVarUsedItem, 0);
		}
	}

public:
	Scene10(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x780a8:	// The creatures live at the first landing place
			_vm->setVarLong(kVarScreens, kFirstScreens);
			return true;
		case 0x780b2: {	// The hermit lives at the other one
			static const uint32 kRocks[] = { 0xe754, 0xe774, 0xe794 };
			_vm->setFlag(-kFlagRock);
			for (int i = 0; i < ARRAYSIZE(kRocks); ++i) {
				if (_vm->_interface.hasItem(kRocks[i]))
					_vm->setFlag(kFlagRock);
			}
			return true;
		}
		case 0x780a2:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;

		case 0x7816e:
			placeHole(*obj, 0);
			return true;
		case 0x781bc:
			placeHole(*obj, 1);
			return true;
		case 0x781ca:
			placeHole(*obj, 2);
			return true;
		case 0x78204:
			updateCreature(*obj);
			return true;
		case 0x783a4:
			releaseBlob(*obj);
			return true;
		case 0x78270:
			moveBlob(*obj);
			return true;
		case 0x782ca:
			collectBlob(*obj);
			return true;

		// A rock falls on a creature
		case 0x783ea:
			_vm->writeByte(kCreatureHides, 0xff);
			return true;
		case 0x78340:
			throwRock();
			return true;
		case 0x78374:
			obj->set(kWait, obj->get(kWait) + 1);
			if (obj->get(kWait) == 18) {
				obj->setLong(Object::kUpdate, 0);
				obj->set(Object::kSpeedX, 0);
			}
			return true;
		case 0x7838a:
			_vm->writeByte(kCreatureHit, 0xff);
			return true;
		case 0x78392: {
			obj->setLong(kTarget, kHoleTarget);
			Object *rock = _vm->_objects.get(_vm->readWord(kThrownRock) % ObjectManager::kObjectCount);
			rock->set(Object::kFrame, -1);
			return true;
		}
		case 0x785fe:
			_vm->queueSpeech(47, 0x79232);
			return true;

		// The droid collects the blobs
		case 0x78468:
			obj->setLong(Object::kUpdate, 0);
			_vm->_walker.idle(*obj);
			_vm->setVar(kVarDelay, 12);
			_vm->setVarLong(kVarDelayedCall, 0x78488);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x78488:
			sendDroid();
			return true;
		case 0x784be:
			moveDroid(*obj);
			return true;
		case 0x784fe:
			returnDroid(*obj);
			return true;
		case 0x7856a:
			takeBlobs();
			return true;

		// The hermit
		case 0x781d8: {
			const Common::Point hero(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY));
			if (Walker::distance(hero, Common::Point(obj->get(Object::kX), obj->get(Object::kY))) <= 64) {
				obj->setLong(Object::kScript, 0x78ec2);
				obj->setLong(Object::kUpdate, 0);
			}
			return true;
		}
		case 0x78330:
			obj->set(Object::kDepth, 158);
			return true;
		case 0x78338:
			obj->set(Object::kDepth, 138);
			return true;
		case 0x785ac:
			swapItems();
			return true;

		// The car
		case 0x78450:
			_vm->writeWord(kCarX, obj->get(Object::kX));
			_vm->writeWord(kCarY, obj->get(Object::kY));
			obj->set(Object::kDepth, 118);
			return true;
		case 0x7842e:
			obj->set(Object::kX, (int16)_vm->readWord(kCarX) - 18);
			obj->set(Object::kY, (int16)_vm->readWord(kCarY) + 19);
			return true;
		case 0x783f2: {
			Object *car = _vm->_objects.findByFrame(122);
			if (car) {
				car->set(Object::kY, car->get(Object::kY) + 1);
				setScript(*car, 0x79164);
			}
			_vm->setVar(kVarDelay, 100);
			_vm->setVarLong(kVarDelayedCall, 0x7841e);
			return true;
		}
		case 0x7841e:
			_vm->changeScene(9, 3);
			return true;
		default:
			return false;
		}
	}
};

/** A planet with volcanoes, where aliens steal the car as soon as Boris is away */
class Scene11 : public SceneLogic {
private:
	enum {
		kWait = Object::kPathXRepeat, kCount = Object::kPathXPos, kTimer = Object::kPathYRepeat,

		kFlagNoticed = 51, kFlagCarFound = 53, kFlagCarFree = 54, kFlagCarMoves = 55, kFlagCarStolen = 56,
		kFlagAliens = 57, kFlagArmed = 59, kFlagAliensGone = 60, kFlagDroidUsed = 49, kFlagTremor = 50,

		kFrameCar = 157, kSelectable = 1,
		kDefCar = 0x78bda, kDefDroid = 0x78e44,

		// Memory of the scene
		kSearching = 0x78092, kThiefSeen = 0x78093, kDriverJumps = 0x78094, kAliensDie = 0x78095, kDroidSent = 0x78096, kDroidThere = 0x78097,
		kAlienX = 0x78098, kAlienY = 0x7809a, kDroidX = 0x7809c, kCarX = 0x7809e, kCarY = 0x780a0, kThiefX = 0x780a2, kThiefY = 0x780a4,
		kAlienOnCar = 0x780a6, kAlienInCar = 0x780aa,	// The numbers of these objects
		kColumns = 0x780ae, kRows = 0x780b4
	};

	int screenX() const { return (_vm->getVar(kVarScreen) % 3) * kScreenWidth; }
	int screenY() const { return (_vm->getVar(kVarScreen) / 3) * kScreenHeight; }

	void setScript(Object &obj, uint32 script) {
		obj.setLong(Object::kScript, script);
		obj.setLong(Object::kScriptTimer, 0);
	}

	void remember(uint32 address, const Object *obj) {
		for (int i = 0; obj && i < ObjectManager::kObjectCount; ++i) {
			if (_vm->_objects.get(i) == obj)
				_vm->writeWord(address, i);
		}
	}

	Object &remembered(uint32 address) {
		return *_vm->_objects.get(_vm->readWord(address) % ObjectManager::kObjectCount);
	}

	void select(Object &obj, bool state) {
		obj.set(Object::kFlags, state ? obj.get(Object::kFlags) | kSelectable : obj.get(Object::kFlags) & ~kSelectable);
	}

	void hide(Object &obj, bool state) {
		obj.set(Object::kFlags, state ? obj.get(Object::kFlags) | Object::kHidden : obj.get(Object::kFlags) & ~Object::kHidden);
	}

	void updateCar(Object &car) {
		_vm->writeWord(kCarX, car.get(Object::kX));
		_vm->writeWord(kCarY, car.get(Object::kY));
		car.set(Object::kDepth, 118);
	}

	/** The car disappears when Boris has not seen it for a while */
	void watchCar(Object &car) {
		updateCar(car);
		if (_vm->testFlag(kFlagCarFree) || _vm->_objects.isVisible(car))
			return;
		car.set(kWait, car.get(kWait) + 1);
		if (car.get(kWait) != 100)
			return;
		hide(car, true);
		select(car, false);
		_vm->setFlag(kFlagCarStolen);
		car.set(Object::kX, car.get(Object::kX) - kScreenWidth);
		car.setLong(Object::kUpdate, 0x783cc);
		_vm->writeByte(kSearching, 0xff);
		_vm->_objects.spawn(0x78d78, -64 - screenX(), 300 - screenY());
		_vm->setFlag(kFlagCarMoves);
	}

	/** The aliens drive around until Boris has had a chance to see them */
	void moveThief(Object &thief) {
		_vm->writeWord(kThiefX, thief.get(Object::kX));
		_vm->writeWord(kThiefY, thief.get(Object::kY));
		if (_vm->_objects.isVisible(thief)) {
			_vm->writeByte(kThiefSeen, 0xff);
			thief.set(kWait, (thief.get(kWait) + 1) & 15);
			if (!thief.get(kWait) && _vm->_objects.heroUpdate() == kWalkRoutine)
				_vm->queueSpeechDelayed(kFlagNoticed, 0x796ae);
		}
		thief.set(kTimer, (thief.get(kTimer) + 1) & 7);
		if (!thief.get(kTimer))
			_vm->_objects.spawn(0x78d9a, thief.get(Object::kX) + 8, thief.get(Object::kY) + 16);

		if (thief.get(Object::kX) < 960)
			return;
		thief.set(Object::kX, -64);
		thief.set(kWait, thief.get(kWait) + 1);
		// They stop on the left screen in the middle, but not in front of him
		if ((uint16)thief.get(kWait) < 2 || (!screenX() && screenY() == kScreenHeight))
			return;
		thief.set(Object::kFrame, -1);
		_vm->setFlag(kFlagCarFound);
		_vm->setFlag(-kFlagCarMoves);
		_vm->setFlag(-kFlagCarStolen);
		Object *car = _vm->_objects.findByFrame(kFrameCar);
		if (!car)
			return;
		hide(*car, false);
		const int x = car->get(Object::kX), y = car->get(Object::kY);
		remember(kAlienOnCar, _vm->_objects.spawn(0x78dde, x + 2, y - 26));
		_vm->playMusic(70);
		remember(kAlienInCar, _vm->_objects.spawn(0x78e00, x + 8, y + 14));
		_vm->_objects.spawn(0x78dbc, x + 84, y + 32);
		_vm->setFlag(kFlagAliens);
	}

	/** Aliens look out of the craters, and the ground trembles */
	void updateCrater(Object &crater) {
		if (!_vm->readByte(kSearching) && !_vm->testFlag(kFlagCarFree)) {
			const Common::Point hero(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY));
			const int x = crater.get(Object::kX), y = crater.get(Object::kY);
			if (Walker::distance(hero, Common::Point(x + 40, y + 15)) >= 64) {
				crater.set(kWait, crater.get(kWait) - 1);
				if (crater.get(kWait) < 0) {
					crater.set(kWait, _vm->getRandomNumber(255));
					_vm->_objects.spawn(0x78d34, x + 8 + _vm->getRandomNumber(31), y + 4);
				}
			}
		}

		if (!crater.get(kTimer)) {
			_vm->setVar(kVarScrollX, 0);
			if (!_vm->getRandomNumber(63))
				crater.set(kTimer, _vm->getRandomNumber(15));
			return;
		}
		_vm->setVar(kVarScrollX, _vm->getRandomNumber(7));
		crater.set(kTimer, crater.get(kTimer) - 1);
		if (!crater.get(kTimer)) {
			_vm->setVar(kVarScrollX, 0);
			_vm->queueSpeech(kFlagTremor, 0x796aa);
		}
	}

	int randomStep() {
		return _vm->getRandomNumber(1) ? _vm->getRandomNumber(1) : -(int)_vm->getRandomNumber(1);
	}

	/** The alien beside the car walks to and fro. It would also attack in the original, but never gets to it */
	void updateGuard(Object &guard) {
		if (!_vm->_objects.isVisible(guard)) {
			guard.setLong(Object::kSpeedX, 0);
			return;
		}
		const int x = guard.get(Object::kX) - (int16)_vm->readWord(kColumns + (_vm->getVar(kVarScreen) % 3) * 2);
		_vm->writeWord(kAlienX, x + 8);
		if (x < 48 || x > 256) {
			guard.set(Object::kSpeedX, x < 48 ? 2 : -2);
			guard.set(kWait, 16);
			guard.set(Object::kSpeedY, 0);
			return;
		}
		const int y = guard.get(Object::kY) - (int16)_vm->readWord(kRows + (_vm->getVar(kVarScreen) / 3) * 2);
		_vm->writeWord(kAlienY, y + 18);
		if (_vm->readByte(kDroidSent)) {
			fight(guard);
			return;
		}
		const int speed = guard.get(Object::kSpeedY);
		if ((speed < 0 && y < 152) || (speed >= 0 && y > 176)) {
			guard.set(Object::kSpeedY, -speed);
			guard.set(Object::kY, guard.get(Object::kY) - speed);
		}
		guard.set(kWait, guard.get(kWait) - 1);
		if (guard.get(kWait) >= 0)
			return;
		guard.set(kWait, _vm->getRandomNumber(31) + 16);
		guard.set(Object::kSpeedX, randomStep());
		guard.set(Object::kSpeedY, randomStep());
		guard.set(Object::kFrame, 121);
		setScript(guard, 0x7921a);
	}

	void fight(Object &guard) {
		guard.setLong(Object::kSpeedX, 0);
		if (!_vm->readByte(kDroidThere))
			return;
		const bool left = (int16)_vm->readWord(kAlienX) > (int16)_vm->readWord(kDroidX);
		if (_vm->readByte(kAliensDie)) {
			// The gas of the canister is too much for them
			setScript(guard, left ? 0x7943c : 0x79470);
			Object &onCar = remembered(kAlienOnCar), &inCar = remembered(kAlienInCar);
			onCar.setLong(Object::kUpdate, 0);
			setScript(onCar, 0x794d0);
			inCar.setLong(Object::kUpdate, 0);
			setScript(inCar, 0x7951e);
			Object *car = _vm->_objects.findByFrame(kFrameCar);
			if (car)
				select(*car, true);
			_vm->setFlag(kFlagAliensGone);
		} else {
			setScript(guard, left ? 0x79400 : 0x7941e);
		}
		guard.setLong(Object::kUpdate, 0);
		_vm->writeWord(kDroidSent, 0);
	}

	void sendDroid() {
		Object *droid = _vm->_objects.spawn(kDefDroid, _vm->getVar(kVarHeroScreenX) - 8, _vm->getVar(kVarHeroScreenY) - 16);
		if (!droid)
			return;
		droid->set(kWait, droid->get(Object::kX) & ~3);
		droid->set(kTimer, droid->get(Object::kY) & ~3);
	}

	void moveDroid(Object &droid) {
		const int alienX = (int16)_vm->readWord(kAlienX), alienY = (int16)_vm->readWord(kAlienY);
		if (alienX < 0 || alienX >= kScreenWidth)
			return;
		const int x = droid.get(Object::kX), y = droid.get(Object::kY);
		_vm->writeWord(kDroidX, x);
		if (x != alienX)
			droid.set(Object::kX, x + (x < alienX ? 2 : -2));
		if (y != alienY)
			droid.set(Object::kY, y + (y < alienY ? 1 : -1));
		if (Walker::distance(Common::Point(alienX, alienY), Common::Point(droid.get(Object::kX), droid.get(Object::kY))) > 24)
			return;

		_vm->writeByte(kDroidThere, 0xff);
		if (_vm->testFlag(kFlagArmed)) {
			_vm->setFlag(kFlagCarFree);
			_vm->setFlag(-kFlagAliens);
			_vm->writeByte(kAliensDie, 0xff);
			droid.setLong(Object::kUpdate, 0);
			setScript(droid, alienX > x ? 0x7938c : 0x793c4);
		} else {
			droid.setLong(Object::kUpdate, 0x7889a);
			droid.set(kCount, 8);
			setScript(droid, 0x7937e);
		}
	}

	void returnDroid(Object &droid) {
		droid.set(kCount, droid.get(kCount) - 1);
		if (droid.get(kCount) >= 0)
			return;
		const int x = droid.get(Object::kX), y = droid.get(Object::kY), startX = droid.get(kWait), startY = droid.get(kTimer);
		bool moved = false;
		if ((x & ~3) != startX) {
			droid.set(Object::kX, x + ((x & ~3) < startX ? 4 : -4));
			moved = true;
		}
		if ((y & ~1) != startY) {
			droid.set(Object::kY, y + ((y & ~1) < startY ? 1 : -1));
			moved = true;
		}
		if (moved)
			return;
		setScript(droid, 0x79372);
		droid.setLong(Object::kUpdate, 0);
		_vm->_walker.idle(_vm->_objects.hero());
		_vm->setVar(kVarDelay, 45);
		_vm->setVarLong(kVarDelayedCall, 0x7890a);
	}

public:
	Scene11(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x780ba:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x780c0:
			_vm->_objects.spawn(kDefCar, 440 - screenX(), 334 - screenY());
			_vm->_objects.addObstacles();
			return true;
		case 0x7827e:
			updateCrater(*obj);
			return true;

		// The car and its thieves
		case 0x7834e:
			watchCar(*obj);
			return true;
		case 0x783cc:
			updateCar(*obj);
			return true;
		case 0x783e4:
			moveThief(*obj);
			return true;
		case 0x78532: {	// They bounce
			Object *car = _vm->_objects.findByFrame(kFrameCar);
			Object &alien = remembered(kAlienOnCar);
			if (car) {
				car->setLong(Object::kPathX, 0x791a2);
				car->setLong(Object::kPathXRepeat, 0);
			}
			alien.setLong(Object::kPathX, 0x791a2);
			alien.setLong(Object::kPathXRepeat, 0);
			alien.set(Object::kFrame, 145);
			_vm->writeByte(kDriverJumps, 0xff);
			return true;
		}
		case 0x78568:
			if (_vm->readByte(kDriverJumps)) {
				_vm->writeByte(kDriverJumps, 0);
				setScript(*obj, 0x791cc);
			}
			return true;
		case 0x78584:
			updateGuard(*obj);
			return true;
		case 0x789f8:	// One jumps out of the car
			obj->set(Object::kDepth, 170);
			obj->set(kWait, (obj->get(kWait) + 1) & 3);
			if (obj->get(kWait))
				return true;
			obj->set(Object::kSpeedY, obj->get(Object::kSpeedY) + 1);
			if (obj->get(Object::kSpeedY) == 4) {
				obj->set(Object::kSpeedY, 0);
				obj->setLong(Object::kUpdate, 0);
				obj->set(Object::kSpeedX, -2);
				obj->setLong(Object::kPathY, 0x79602);
				obj->setLong(Object::kPathYRepeat, 0);
			}
			return true;

		// The droid
		case 0x78938:
			_vm->setVar(kVarActionDirection, (int16)_vm->readWord(kAlienX) > _vm->getVar(kVarHeroScreenX) ? 2 : 6);
			return true;
		case 0x78952:
			obj->setLong(Object::kUpdate, 0);
			_vm->writeByte(kDroidSent, 0xff);
			_vm->_walker.idle(*obj);
			_vm->setVar(kVarDelay, 12);
			_vm->setVarLong(kVarDelayedCall, 0x78984);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setFlag(kFlagDroidUsed);
			return true;
		case 0x78984:
			sendDroid();
			return true;
		case 0x787c0:
			moveDroid(*obj);
			return true;
		case 0x7889a:
			returnDroid(*obj);
			return true;
		case 0x7890a:
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
			if (_vm->testFlag(kFlagCarFree))
				_vm->queueSpeech(52, 0x796b2);
			return true;

		// Boris leaves
		case 0x789bc: {
			Object *car = _vm->_objects.findByFrame(kFrameCar);
			if (car) {
				car->set(Object::kY, car->get(Object::kY) + 1);
				setScript(*car, 0x795a6);
			}
			_vm->setVar(kVarDelay, 100);
			_vm->setVarLong(kVarDelayedCall, 0x789e8);
			return true;
		}
		case 0x789e8:
			_vm->changeScene(9, 3);
			return true;
		case 0x78a32:
			obj->set(Object::kX, (int16)_vm->readWord(kCarX) - 18);
			obj->set(Object::kY, (int16)_vm->readWord(kCarY) + 19);
			return true;
		default:
			return false;
		}
	}
};

/** Snorglat calls from his ship. Who makes him angry has to fight */
class Scene12 : public SceneLogic {
private:
	enum {
		kTalking = 0x7819c, kChatter = 0x780fa, kShip = 0x783e8, kEnemy = 0x7848c, kShot = 0x78528,
		kFlagMet = 58, kVarDialogPos = 1596, kVarStarSpeed = 120,

		// Memory of the scene. The enemy follows the ship a few frames late
		kShipY = 0x780aa, kLateY = 0x780b2, kIsHit = 0x780b4, kChatterCount = 0x780b8,
		kFightObjects = 0x7853c, kExplosion = 0x78622, kBullet = 0x78640,

		kPause = Object::kPathYRepeat, kStep = Object::kPathXRepeat, kHitTime = Object::kScriptTimer
	};

	Stars _stars;
	bool _fighting;

	/** A few words in his language come first */
	void chatter() {
		const int left = (int16)_vm->readWord(kChatterCount) - 1;
		_vm->writeWord(kChatterCount, left);
		if (left < 0) {
			_vm->_music.fadeOut();
			_vm->_interface.setSpeaker(Common::Point(200, 150), 40);
			_vm->_interface.talk(_vm->getVar(kVarDialogPos));
			return;
		}
		// The CD32 version has a track that goes on during all of it
		if (!_vm->_music.isFromCD())
			_vm->_music.stop();
		_vm->playMusic(62 + _vm->getRandomNumber(1));
		_vm->setVar(kVarDelay, _vm->getRandomNumber(31) + 8);
		_vm->setVarLong(kVarDelayedCall, kChatter);
	}

	void call(int dialog) {
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVar(kVarDialogPos, dialog);
		_vm->_objects.hero().setLong(Object::kUpdate, kTalking);
		_vm->writeWord(kChatterCount, 5);
		chatter();
	}

	void startFight() {
		_vm->setVarByte(kVarHeroLocked, 0xff);
		_vm->setVarByte(kVarCursorHidden, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVar(kVarStarSpeed, 64);
		_vm->_background.clear();
		_vm->writeLong(BackgroundAnimations::kBase, 0);
		_vm->setVarLong(kVarObjectList, kFightObjects);
		_vm->_objects.spawnSceneObjects();
		_fighting = true;
	}

	void updateShip(Object &ship) {
		_vm->writeLong(kShipY + 6, _vm->readLong(kShipY + 4));
		_vm->writeLong(kShipY + 2, _vm->readLong(kShipY));
		_vm->writeWord(kShipY, ship.get(Object::kY) - 8);
		if (ship.get(Object::kY) <= 76)
			ship.set(Object::kSpeedY, 1);
		if (ship.get(Object::kY) >= 124)
			ship.set(Object::kSpeedY, -1);

		ship.set(kPause, ship.get(kPause) - 1);
		if (ship.get(kPause) < 0) {
			const uint num = _vm->getRandomNumber(0xffff);
			ship.set(Object::kSpeedY, num & 16 ? -(int)(num & 1) : num & 1);
			ship.set(kPause, _vm->getRandomNumber(0xffff) & 32);
		}

		if (!_vm->readByte(kIsHit))
			return;
		ship.set(kHitTime, ship.get(kHitTime) + 1);
		if (ship.get(kHitTime) == 8)
			ship.set(Object::kFrame, -1);
		else if (ship.get(kHitTime) == 1)
			_vm->_objects.spawn(kExplosion, ship.get(Object::kX), ship.get(Object::kY) - 8);
	}

	void updateEnemy(Object &enemy) {
		enemy.set(kPause, enemy.get(kPause) + 1);
		const int time = enemy.get(kPause);
		if (time <= 128) {
			enemy.set(kStep, (enemy.get(kStep) + 1) & 1);
			if (enemy.get(kStep))
				return;
			enemy.set(Object::kX, enemy.get(Object::kX) - 1);
		}

		const int y = enemy.get(Object::kY), lateY = (int16)_vm->readWord(kLateY);
		if (y != lateY)
			enemy.set(Object::kY, y < lateY ? y + 1 : y - 1);
		if ((time & 7) || _vm->readByte(kIsHit))
			return;
		if (time >= 112 && _vm->readWord(kShipY) >> 1 == enemy.get(Object::kY) >> 1) {
			_vm->writeByte(kIsHit, 0xff);
			_vm->setVar(kVarDelay, 100);
			_vm->setVarLong(kVarDelayedCall, kShot);
		}
		_vm->_objects.spawn(kBullet, enemy.get(Object::kX), enemy.get(Object::kY) + 12);
	}

public:
	Scene12(UniverseEngine *vm) : SceneLogic(vm), _stars(vm, true), _fighting(false) {}

	void drawBehindObjects() override {
		if (_fighting)
			_stars.draw(_vm->getVar(kVarStarSpeed) >> 2, false);
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x780ba:
			call(_vm->testFlag(kFlagMet) ? 3 : 0);
			_vm->setFlag(kFlagMet);
			return true;
		case 0x78138:
			call(3);
			return true;
		case 0x78156:
			startFight();
			return true;
		case kTalking:
			return true;
		case kChatter:
			chatter();
			return true;
		case kShip:
			updateShip(*obj);
			return true;
		case kEnemy:
			updateEnemy(*obj);
			return true;
		case kShot:
			// Nobody wins the fight, so go on with the talk
			_vm->setVar(kVarEntrance, 1);
			_vm->gameOver(0x8014, 0x7865e, 59, 88);
			return true;

		// Ends of the dialogs
		case 0x78228:	// He lets Boris go
			_vm->changeScene(9, 1);
			return true;
		case 0x78240:	// He attacks
			_vm->changeScene(12, 2);
			return true;
		case 0x78258:	// To his planet
			_vm->changeScene(14, 0);
			return true;
		default:
			return false;
		}
	}
};

bool SceneLogic::isIdle(uint32 heroUpdate) const {
	return heroUpdate == kWalkRoutine;
}

/** The sky turns around the Wheelworld. The stars are only visible where the background is empty */
class TurningStars {
public:
	enum Place {
		kSpace,
		kDock,		// They turn around a point below the picture
		kStreet,	// Only in a corner of the picture
		kRoof		// Like in the dock, but only above the roofs
	};
	enum { kDockHeight = 120, kRoofHeight = 40 };

private:
	enum { kCount = 100, kColor = 25, kSines = 0xfb82, kCosines = 0xfc82, kSteps = 512 };
	UniverseEngine *_vm;
	const Place _place;
	int _x[kCount], _y[kCount];
	int _angle;

	int randomCoordinate() {
		const int value = _vm->getRandomNumber(0xffff);
		if (_place == kDock || _place == kRoof)
			return value & 0x100 ? -(value & 255) - 100 : (value & 255) + 100;
		if (_place == kStreet)
			return value & 0x100 ? -(value & 255) : value & 255;
		const int distance = (value + 200) & 504;
		return value & 0x200 ? -distance : distance;
	}

public:
	TurningStars(UniverseEngine *vm, Place place = kSpace) : _vm(vm), _place(place), _angle(0) {
		for (int i = 0; i < kCount; ++i) {
			_x[i] = randomCoordinate();
			_y[i] = randomCoordinate();
		}
	}

	void draw() {
		const int sine = (int16)_vm->readWord(kSines + _angle * 2), cosine = (int16)_vm->readWord(kCosines + _angle * 2);
		Common::Rect area(kScreenWidth, kScreenHeight);
		if (_place == kDock)
			area.bottom = kDockHeight;
		else if (_place == kRoof)
			area.bottom = kRoofHeight;
		else if (_place == kStreet)
			area = Common::Rect(1, 2, 136, 128);
		for (int i = 0; i < kCount; ++i) {
			int x = (_x[i] * cosine + _y[i] * sine) >> 16, y = (_y[i] * cosine - _x[i] * sine) >> 16;
			if (_place == kDock || _place == kRoof) {
				x += kScreenWidth / 2;
				y -= 110;
			} else if (_place == kStreet) {
				x += 40;
				y += 100;
			}
			if (!area.contains(x, y))
				continue;
			const int pos = y * kScreenWidth + x;
			if (_place == kStreet) {
				if (!_vm->_background._farMask[pos])
					_vm->drawStar(pos, kColor);
			} else if (!_vm->_background._pixels[pos]) {
				_vm->drawStar(pos, kColor);
			}
		}
		_angle = (_angle + 1) % kSteps;
	}
};

/** Boris steers the car below the ship of Snorglat, which catches it with a claw to tow it */
class Scene14 : public SceneLogic {
private:
	enum {
		kFraction = 0x10000, kSideThrust = 0x4000, kThrust = 0x2000, kMaxX = 256, kMaxY = 70, kShipTop = 90,
		kFrameLeft = 113, kFrameCar = 115, kFrameRight = 117, kFrameClaw = 111,
		kWait = Object::kPathXRepeat, kVarStarSpeed = 120, kJumpFrames = 8,

		// Memory of the scene. The first ones have a fraction of 16 bits
		kX = 0x7854a, kY = 0x7854e, kSpeedX = 0x78552, kSpeedY = 0x78556, kClawClosed = 0x7855a, kFlicker = 0x7855c,
		kClaw = 0x784da, kSpeedUp = 0x784f8, kCaught = 0x7857a
	};

	Stars _stars;
	int _jump;		// Frames since the car left, or -1
	ByteArray _trails;

	void add(uint32 address, int value) {
		_vm->writeLong(address, _vm->readLong(address) + value);
	}

	void steer(Object &car, int x, int y) {
		if (x) {
			add(kSpeedX, x * kSideThrust);
			car.set(Object::kFrame, x < 0 ? kFrameLeft : kFrameRight);
		}
		add(kSpeedY, y * kThrust);
	}

	void updateCar(Object &car) {
		add(kX, _vm->readLong(kSpeedX));
		add(kY, _vm->readLong(kSpeedY));
		const int y = (int16)_vm->readWord(kY);
		_vm->writeWord(kX, CLIP<int>((int16)_vm->readWord(kX), 0, kMaxX));
		_vm->writeWord(kY, CLIP<int>(y, 0, kMaxY));
		if (y < 0)
			_vm->writeLong(kSpeedY, -(int32)_vm->readLong(kSpeedY));
		car.set(Object::kX, _vm->readWord(kX));
		car.set(Object::kY, _vm->readWord(kY) + kShipTop);
		car.set(Object::kFrame, kFrameCar);

		steer(car, _vm->keyDown(UniverseEngine::kKeyRight) - _vm->keyDown(UniverseEngine::kKeyLeft),
			_vm->keyDown(UniverseEngine::kKeyDown) - _vm->keyDown(UniverseEngine::kKeyUp));
		if (_vm->leftButtonDown()) {
			const int dx = (_vm->mouse().x >> 5) - ((car.get(Object::kX) + 32) >> 5);
			const int dy = (_vm->mouse().y >> 5) - ((car.get(Object::kY) + 13) >> 5);
			steer(car, (dx > 0) - (dx < 0), (dy > 0) - (dy < 0));
		}
		if (_vm->rightClicked() && !_vm->readByte(kClawClosed) && closeClaw(car))
			return;

		_vm->writeWord(kFlicker, (_vm->readWord(kFlicker) + 1) & 1);
		car.set(Object::kFrame, car.get(Object::kFrame) + _vm->readWord(kFlicker));
	}

	/** Returns whether it has caught the car */
	bool closeClaw(Object &car) {
		Object *claw = _vm->_objects.findByFrame(kFrameClaw);
		if (!claw)
			return false;
		_vm->writeByte(kClawClosed, 0xff);
		claw->set(Object::kFrame, kFrameClaw + 1);
		claw->setLong(Object::kUpdate, kClaw);
		claw->set(kWait, 16);

		const int x = _vm->readWord(kX), y = _vm->readWord(kY);
		if (y >= 10)
			return false;
		if (y > 6 || x < 122 || x >= 134) {
			// It pushes the car away
			_vm->writeLong(kSpeedY, ABS((int32)_vm->readLong(kSpeedY)) + kFraction);
			return false;
		}

		car.set(Object::kX, 128);
		car.set(Object::kY, kShipTop);
		car.setByte(Object::kFlags, 8);
		car.set(Object::kFrame, kFrameCar);
		Object *both[] = { &car, claw };
		for (int i = 0; i < ARRAYSIZE(both); ++i) {
			both[i]->setLong(Object::kUpdate, 0);
			both[i]->setLong(Object::kScript, kCaught);
			both[i]->setLong(Object::kScriptTimer, 0);
		}
		return true;
	}

public:
	Scene14(UniverseEngine *vm) : SceneLogic(vm), _stars(vm, false, true), _jump(-1) {}

	void drawBehindObjects() override {
		if (_jump < 0) {
			_stars.draw(_vm->getVar(kVarStarSpeed), false);
			return;
		}
		// The stars leave lines behind
		if (!_trails.empty())
			memcpy(_vm->stage(), &_trails[0], _trails.size());
		for (int i = 0; i < 16; ++i)
			_stars.draw(4, false);
		_trails = ByteArray(_vm->stage(), sizeof(_vm->_canvas));
		if (++_jump == kJumpFrames)
			_vm->changeScene(37, 0);
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;
		switch (address) {
		case 0x78120:
			_vm->setVarByte(kVarHeroLocked, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVar(kVarStarSpeed, 16);
			_vm->writeByte(kSpeedX + 2, _vm->getRandomNumber(7) << 5);
			_vm->writeByte(kSpeedY + 2, _vm->getRandomNumber(7) << 5);
			return true;
		case 0x782e4:
			updateCar(*obj);
			return true;
		case kClaw:
			obj->set(kWait, obj->get(kWait) - 1);
			if (obj->get(kWait) < 0) {
				obj->setLong(Object::kUpdate, 0);
				obj->set(Object::kFrame, obj->get(Object::kFrame) - 1);
				_vm->writeByte(kClawClosed, 0);
			}
			return true;
		case 0x784ee:	// The car hangs below the ship
			obj->setLong(Object::kUpdate, kSpeedUp);
			return true;
		case kSpeedUp:
			if (_vm->getVar(kVarStarSpeed) < 32)
				_vm->setVar(kVarStarSpeed, _vm->getVar(kVarStarSpeed) + 1);
			else if (_jump < 0)
				_jump = 0;
			return true;
		default:
			return false;
		}
	}
};

/** The ship arrives at the Wheelworld */
class Scene37 : public SceneLogic {
private:
	TurningStars _stars;

public:
	Scene37(UniverseEngine *vm) : SceneLogic(vm), _stars(vm) {}

	void drawBehindObjects() override { _stars.draw(); }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		enum { kAnimationData = 21060, kListSize = 18, kEnd = 0x78112 };
		switch (address) {
		case 0x7808c:	// Entrance
			_vm->_animations.load(_vm->loadAnimations(kAnimationData));
			if (_vm->validAddress(BackgroundAnimations::kBase, 4))
				_vm->writeLong(BackgroundAnimations::kBase, BackgroundAnimations::kBase + kListSize);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarCursorHidden, 0xff);
			_vm->setVar(kVarDelay, 110);
			_vm->setVarLong(kVarDelayedCall, kEnd);
			return true;
		case kEnd:
			_vm->changeScene(16, 0);
			return true;
		default:
			return false;
		}
	}
};

/** Not in the floppy version: The liner leaves the station. The stars turn like above */
class Scene38 : public SceneLogic {
private:
	TurningStars _stars;

public:
	Scene38(UniverseEngine *vm) : SceneLogic(vm), _stars(vm) {}

	void drawBehindObjects() override { _stars.draw(); }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		enum { kEnd = 0x780f2 };
		switch (address) {
		case 0x7808c:	// Entrance
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarCursorHidden, 0xff);
			_vm->setVar(kVarDelay, 150);
			_vm->setVarLong(kVarDelayedCall, kEnd);
			return true;
		case kEnd:
			_vm->changeScene(40, 0);
			return true;
		case 0x782bc:	// A light that is only there every second frame
			if (!obj)
				return false;
			obj->set(Object::kFlags, obj->get(Object::kFlags) ^ Object::kHidden);
			return true;
		default:
			return false;
		}
	}
};

/** Not in the floppy version: The way from the Colossus down to Koros */
class Scene56 : public SceneLogic {
public:
	Scene56(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		enum { kAnimationData = 32782, kListSize = 18, kFrames = 4 + 192, kEnd = 0x780c2 };
		switch (address) {
		case 0x78082:	// Entrance
			_vm->_animations.load(_vm->loadAnimations(kAnimationData));
			if (_vm->validAddress(BackgroundAnimations::kBase, 4))
				_vm->writeLong(BackgroundAnimations::kBase, BackgroundAnimations::kBase + kListSize);
			_vm->setVarByte(kVarHeroLocked, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarCursorHidden, 0xff);
			_vm->setVar(kVarDelay, kFrames);
			_vm->setVarLong(kVarDelayedCall, kEnd);
			return true;
		case kEnd:
			_vm->changeScene(26, 0);
			return true;
		default:
			return false;
		}
	}
};

/**
 * Landing bays of the Wheelworld. They all use the same picture, and the entrance
 * tells which one it is. The car stays in the bay where Boris has left it.
 */
class Scene16 : public SceneLogic {
private:
	enum {
		kCarFrame = 147, kToolBoxFrame = 187,
		kFlagHasHand = 61, kFlagDroidGone = 62, kFlagSeenShip = 63,
		kHand = 0xe894, kCable = 0xe854, kCrystals = 0xe914,
		kCounter = Object::kPathXRepeat, kItemFlags = 22,

		// Positions after the block of the scene
		kSnorglatShip = 20540, kSnorglatSprites = 44566, kDroidSprites = 56418, kPackerSprites = 59514,
		kFleetPalette = 71078, kFleetPicture = 74004,

		// Memory of the scene
		kWholePicture = 0x78086, kIsMirrored = 0x7817c,
		kExtraSprites = 0x78162,	// The original has the address of the map here
		kHotspots = 0x7a7e4, kHotspotSize = 22, kStarActions1 = 0x7a8fe, kStarActions2 = 0x7a914,

		kFirstTalk = 0x78bc0, kSecondTalk = 0x78c1c, kShoot = 0x78cb4, kGiveControl = 0x78390,
		kPackerTalk = 0x78f36, kWatch = 0x78958, kBoard = 0x7946c
	};

	WheelMap _map;
	TurningStars _stars;
	Object *_snorglat, *_beacon, *_droid;	// They tell where they are in every frame
	bool _watching;

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void setScript(Object *obj, uint32 script) {
		if (!obj)
			return;
		obj->setLong(Object::kScript, script);
		obj->setLong(Object::kScriptTimer, 0);
	}

	void setPaths(Object &obj, uint32 pathX, uint32 pathY) {
		obj.setLong(Object::kPathX, pathX);
		obj.setLong(Object::kPathY, pathY);
		obj.setLong(Object::kPathXRepeat, 0);
		obj.setLong(Object::kPathYRepeat, 0);
	}

	void talk(int dialog) {
		_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
		_vm->setVar(kVarDialog, dialog);
		_vm->_interface.talk(dialog);
	}

	// Pictures

	bool isMirrored() const { return _vm->readByte(kIsMirrored) != 0; }

	void loadSprites(uint32 pos) {
		_vm->writeLong(kExtraSprites, pos);
		if (!_vm->loadSprites(pos, _vm->_sprites.size()))
			warning("The landing bay has no sprites at %d", pos);
	}

	void mirrorSprites() {
		static const byte kFrames[] = { 156, 157, 161, 162, 163, 164 };
		for (int i = 0; i < ARRAYSIZE(kFrames); ++i)
			_vm->mirrorSprite(kFrames[i]);
	}

	/** Only half of the ship is stored */
	void drawSnorglatShip() {
		enum { kHeight = 100, kRowSize = kScreenWidth / 16, kPlaneSize = kRowSize * kHeight, kPlanes = 6 };
		loadSprites(kSnorglatSprites);
		if (_vm->isDOS()) {
			Common::Array<Frame> ship;
			_vm->_dosGraphics.loadPictures("SCENE16C.MCV", ship);
			for (uint i = 0; !ship.empty() && i < ship[0].pixels.size(); ++i) {
				const int x = i % ship[0].width;
				byte *row = _vm->_background._pixels + i / ship[0].width * kScreenWidth;
				if (ship[0].pixels[i] != kTransparent)
					row[x] = row[kScreenWidth - 1 - x] = ship[0].pixels[i];
			}
			return;
		}
		const ByteArray data = unpackRNC(_vm->_scene.file(), _vm->_scene.filePos(kSnorglatShip));
		if (data.size() < kPlaneSize * kPlanes)
			return;
		for (int y = 0; y < kHeight; ++y) {
			byte *row = _vm->_background._pixels + y * kScreenWidth;
			for (int x = 0; x < kScreenWidth / 2; ++x) {
				byte color = 0;
				for (int p = 0; p < kPlanes; ++p)
					color |= ((data[p * kPlaneSize + y * kRowSize + (x >> 3)] >> (7 - (x & 7))) & 1) << p;
				row[x] |= color;
				row[kScreenWidth - 1 - x] |= color;
			}
		}
	}

	/** Snorglat's ship hides the sky */
	bool hasStars() const {
		const int entrance = _vm->getVar(kVarEntrance);
		return entrance != 0 && entrance != 4 && entrance != 8;
	}

	/** Boris cannot walk on what is in front of the sky */
	void blockHorizon() {
		for (int i = 0; i < TurningStars::kDockHeight * kScreenWidth; ++i)
			_vm->_background._walkMask[i] = _vm->_background._pixels[i] != 0;
	}

	/** The foot of the control panel is an obstacle */
	void blockControlPanel() {
		enum { kLeft = 200, kTop = 180, kWidth = 24, kHeight = 8 };
		for (int i = 0; i < 4; ++i) {
			const int left = kLeft + i * 8, top = kTop - i * 3;
			for (int y = top; y < top + kHeight; ++y) {
				for (int x = left; x < left + kWidth; ++x)
					_vm->_background._walkMask[y * kScreenWidth + (isMirrored() ? kScreenWidth - 1 - x : x)] = 1;
			}
		}
	}

	// Entrances

	void setTriggers(uint32 triggers) {
		_vm->writeLong(kSceneBase + 0x66, triggers);
		_vm->setVarLong(kVarTriggers, triggers);
	}

	void setExits(uint32 zones, uint32 routines) {
		_vm->setVarLong(kVarExitZones, zones);
		_vm->setVarLong(kVarScreens, routines);
	}

	void spawnObjects(uint32 list) {
		_vm->setVarLong(kVarObjectList, list);
		_vm->_objects.spawnSceneObjects();
		if (_vm->readWord(WheelMap::kBays + _vm->getVar(kVarEntrance) * 2) != _vm->getVar(WheelMap::kVarCarBay))
			remove(_vm->_objects.findByFrame(kCarFrame));
		_vm->_objects.addObstacles();
	}

	/** Only the bay of the droid has the cable */
	void removeCable() { remove(_vm->_objects.findByFrame(kToolBoxFrame)); }

	void remove(Object *obj) {
		if (obj)
			obj->set(Object::kFrame, -1);
	}

	/** Boris moves by himself first */
	void startWaypoints(uint32 waypoints) {
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarLong(kVarWaypoints, waypoints);
	}

	void arriveWithSnorglat() {
		drawSnorglatShip();
		startWaypoints(0x7a1e2);
		_vm->setVar(kVarEntrance, 4);
		_vm->setVar(WheelMap::kVarCarBay, 4);
		setTriggers(0x7a3ec);
		removeCable();
		spawnObjects(0x7a020);
		_vm->setVarLong(kVarObjectList, 0);
		_vm->_interface.dropItem(kCrystals);
		_vm->setVarLong(kVarHotspots, kHotspots);
	}

	void enterBay1() {
		removeCable();
		spawnObjects(0x7a07c);
		blockHorizon();
		setExits(0x7a91a, 0x7a926);
	}

	/** Everything is the other way round here */
	void enterBay2() {
		_vm->mirrorBackground(kWholePicture);
		for (uint32 spot = kHotspots; (int16)_vm->readWord(spot) >= 0; spot += kHotspotSize)
			_vm->writeWord(spot, kScreenWidth - _vm->readWord(spot) - _vm->readWord(spot + 4));
		_vm->writeByte(kIsMirrored, 0xff);
		mirrorSprites();
		if (_vm->validAddress(BackgroundAnimations::kBase, 4))
			_vm->writeLong(BackgroundAnimations::kBase, 0);
		removeCable();
		spawnObjects(0x7a09c);
		blockHorizon();
		setTriggers(0x7a49c);
		setExits(0x7a93a, 0x7a946);
		_vm->writeLong(kSceneBase + 0x5e, 0x7a1d0);
		_vm->setVarLong(kVarBehindAreas, 0x7a1d0);
	}

	/** A droid repairs something */
	void enterBay3() {
		loadSprites(kDroidSprites);
		spawnObjects(0x7a0c6);
		putCableOnTop();
		blockHorizon();
		setTriggers(0x7a3ec);
		setExits(0x7a92a, 0x7a936);
		if (!_vm->_interface.hasItem(kCable) && _vm->testFlag(kFlagDroidGone))
			allowCable();
	}

	void enterBay4() {
		drawSnorglatShip();
		removeCable();
		spawnObjects(0x7a118);
		setTriggers(0x7a3ec);
	}

	/** Boris runs to his car while he is followed */
	void flee() {
		// The original does not go on if the player has left the car in another bay
		_vm->setVar(WheelMap::kVarCarBay, 1);
		loadSprites(kPackerSprites);
		removeCable();
		spawnObjects(0x7a156);
		blockHorizon();
		startWaypoints(0x7a1f0);
		_vm->_walker.run();
		_vm->setVar(kVarMusicOverride, 8);
	}

	void meetPacker() {
		_vm->setVar(WheelMap::kVarCarBay, 1);
		_vm->setVar(kVarEntrance, 1);
		loadSprites(kPackerSprites);
		removeCable();
		spawnObjects(0x7a18a);
		blockHorizon();
		startWaypoints(0x7a202);
		setExits(0x7a91a, 0x7a926);
		_vm->setVarLong(kVarObjectList, 0x7a07c);
	}

	/** The sky has no surprise any more */
	void forgetShip() {
		_vm->writeLong(kStarActions1, 0);
		_vm->writeLong(kStarActions2, 0);
		_vm->setFlag(kFlagSeenShip);
	}

	// What happens in the bays

	/** The cable lies in the tool box. The first of two objects at one place is the one that is found */
	void putCableOnTop() {
		Object *box = _vm->_objects.findByFrame(kToolBoxFrame);
		if (!box || !box->get(kCounter))
			return;
		for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
			Object *cable = _vm->_objects.get(i);
			if (cable->active() && cable->get(Object::kFrame) == kToolBoxFrame && !cable->get(kCounter)) {
				SWAP(*box, *cable);
				return;
			}
		}
	}

	void allowCable() {
		for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
			Object *obj = _vm->_objects.get(i);
			if (obj->get(Object::kFrame) != kToolBoxFrame || obj->get(kCounter))
				continue;
			obj->setByte(kItemFlags, obj->getByte(kItemFlags) | 1);
			return;
		}
	}

	void updateSnorglat(Object &snorglat) {
		enum { kNear = 40 };
		_snorglat = &snorglat;
		if (!_beacon)
			return;
		const Common::Point pos(snorglat.get(Object::kX) + 8, snorglat.get(Object::kY));
		const Common::Point beacon(_beacon->get(Object::kX), _beacon->get(Object::kY));
		// It would shine through him
		const int flags = _beacon->get(Object::kFlags) & ~Object::kHidden;
		_beacon->set(Object::kFlags, Walker::distance(pos, beacon) <= kNear ? flags | Object::kHidden : flags);
	}

	void snorglatLeaves() {
		if (!_snorglat)
			return;
		setScript(_snorglat, 0x79994);
		setPaths(*_snorglat, 0x799e4, 0x79a06);
	}

	void shootBoris() {
		enum { kFinishAction = 0x8a14 };
		Object &hero = _vm->_objects.hero();
		hero.setLong(Object::kUpdate, kFinishAction);
		setScript(&hero, 0x79956);
		_vm->setVarLong(kVarHeroPathX + 4, 0x798d8);
		_vm->setVarLong(kVarHeroPathX, 0);
		_vm->setVarLong(kVarHeroPathY + 4, 0x79908);
		_vm->setVarLong(kVarHeroPathY, 0);
		snorglatLeaves();
	}

	/** The map was closed, so Boris gets out of the car */
	void leaveCar() {
		enum { kDirection = 24 };
		Object &hero = _vm->_objects.hero();
		hero.setLong(Object::kUpdate, kWalkRoutine);
		setScript(&hero, 0x79d5a);
		_vm->setVarLong(kVarHeroPathX + 4, 0x79c8a);
		_vm->setVarLong(kVarHeroPathX, 0);
		_vm->setVarLong(kVarHeroPathY + 4, 0x79cf2);
		_vm->setVarLong(kVarHeroPathY, 0);
		_vm->setVar(kVarForcedDirection - 2, kDirection);
		_vm->setVar(kVarForcedDirection, kDirection);
		_vm->setVar(kVarDirection, kDirection);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarByte(kVarHeroOrder, 0);
	}

	/** The new ship of the Emperor passes between the stars */
	void watchShip() {
		enum { kShip = 0x797b8, kFrames = 256, kText = 0x8042, kShipTune = 11, kBayTune = 6 };
		const bool animated = _vm->validAddress(BackgroundAnimations::kBase, 4);
		const uint32 animation = animated ? _vm->readLong(BackgroundAnimations::kBase) : 0;
		const Common::ScopedPtr<Background> picture(new Background(_vm->_background));
		Common::Array<Object> objects;
		for (int i = 0; i < ObjectManager::kObjectCount; ++i)
			objects.push_back(*_vm->_objects.get(i));

		_watching = true;
		_vm->_music.fadeOut();
		_vm->setVarByte(kVarCursorHidden, 0xff);
		if (animated)
			_vm->writeLong(BackgroundAnimations::kBase, 0);
		_vm->loadPalette(kFleetPalette);
		_vm->loadPicture(kFleetPicture);
		for (int i = 1; i < ObjectManager::kObjectCount; ++i)
			remove(_vm->_objects.get(i));
		Object &hero = _vm->_objects.hero();
		hero.set(Object::kFlags, hero.get(Object::kFlags) | Object::kHidden);
		hero.setLong(Object::kUpdate, 0);
		_vm->_objects.spawn(kShip, 10, 31);

		_vm->skipFrame();
		_vm->playMusic(kShipTune);
		_vm->fadeIn();
		_vm->_interface.showText(kText);
		_vm->_interface.showText(kText + 1);
		for (int i = 0; i < kFrames && !_vm->interrupted(); ++i) {
			_vm->skipFrame();
			_vm->waitFrames(2);
		}
		_vm->waitFrames(20);
		_vm->_music.fadeOut();

		for (int i = 0; i < ObjectManager::kObjectCount; ++i)
			*_vm->_objects.get(i) = objects[i];
		_vm->_background = *picture;
		_vm->loadPalette(_vm->_scene.headerLong(0));
		if (animated)
			_vm->writeLong(BackgroundAnimations::kBase, animation);
		_watching = false;
		_vm->setVarByte(kVarCursorHidden, 0);
		_vm->setVarByte(kVarInputBlocked, 0);
		_vm->setVarByte(kVarHeroLocked, 0);
		_vm->playMusic(kBayTune);
		_vm->skipFrame();
		_vm->fadeIn();
	}

	bool enter(uint32 address) {
		switch (address) {
		case 0x7820e:
			arriveWithSnorglat();
			break;
		case 0x7863c:
			enterBay1();
			break;
		case 0x78672:
			enterBay2();
			break;
		case 0x78720:
			enterBay3();
			break;
		case 0x787ba:
			enterBay4();
			break;
		case 0x787f2:	// From the city, by the same exits
			enterBay2();
			setTriggers(0x7a454);
			break;
		case 0x7880a:
			enterBay3();
			setTriggers(0x7a40c);
			break;
		case 0x78822:
			enterBay4();
			setTriggers(0x7a40c);
			break;
		case 0x78838:
			flee();
			break;
		case 0x78892:
			meetPacker();
			break;
		default:
			return false;
		}
		if (_vm->testFlag(kFlagSeenShip))
			forgetShip();
		return true;
	}

public:
	Scene16(UniverseEngine *vm) : SceneLogic(vm), _map(vm), _stars(vm, TurningStars::kDock), _snorglat(nullptr), _beacon(nullptr), _droid(nullptr), _watching(false) {}

	void drawBehindObjects() override {
		if (hasStars() && !_watching)
			_stars.draw();
	}

	void restore() override {
		const uint32 sprites = _vm->readLong(kExtraSprites);
		if (sprites)
			loadSprites(sprites);
		if (isMirrored())
			mirrorSprites();
		// Older saved games have them the wrong way round
		putCableOnTop();
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (_map.call(address))
			return true;
		if (!obj)
			return false;
		if (enter(address))
			return true;

		switch (address) {
		// Objects of the entrances
		case 0x78342:
			obj->set(Object::kDepth, obj->get(Object::kY) - 4);
			return true;
		case 0x78b6e:
			blockControlPanel();
			return true;
		case 0x781c0:	// The tool box is not the droid, which has the same frame
			obj->set(kCounter, 1);
			return true;
		case 0x7890a:
			if (_vm->testFlag(kFlagDroidGone))
				remove(obj);
			return true;
		case 0x78d1e:
			_beacon = obj;
			return true;
		case 0x78ec6:
			_droid = obj;
			return true;
		case 0x78ec2:
			remove(obj);
			return true;

		// Snorglat wants to be paid
		case 0x78c58:
			updateSnorglat(*obj);
			return true;
		case 0x78bac:
			_vm->_objects.hero().setLong(Object::kUpdate, 0);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(100, kFirstTalk);
			return true;
		case kFirstTalk:
			talk(0);
			return true;
		case 0x78bfa:	// He draws his gun
			setScript(_snorglat, 0x798cc);
			callLater(25, kSecondTalk);
			return true;
		case kSecondTalk:
			talk(2);
			return true;
		case 0x78c92:
			setScript(_snorglat, 0x798cc);
			callLater(16, kShoot);
			return true;
		case kShoot:
			shootBoris();
			return true;
		case 0x78ce6:
			snorglatLeaves();
			return true;
		case 0x78d12:
			if (_snorglat)
				_snorglat->setByte(Object::kFlags, 0);
			return true;
		case 0x7838a:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x78ea4:
			_vm->_interface.heroSay(0x8011);
			callLater(4, kGiveControl);
			return true;
		case kGiveControl:
			_vm->setVarByte(kVarInputBlocked, 0);
			return true;
		case 0x78d26:	// He does not go near the edge
			_vm->setVarByte(kVarOnWaypoints, 0);
			_vm->_interface.heroSay(0x800e);
			return true;

		// The droid and its tool box
		case 0x78ece:
			setScript(_droid, 0x79e6a);
			_vm->setFlag(kFlagDroidGone);
			return true;
		case 0x78eee:
			allowCable();
			return true;
		case 0x794f2:
			_vm->queueSpeech(64, 0x79504);
			return true;

		// The hurt packer
		case 0x78f16:
			_vm->_objects.hero().setLong(Object::kUpdate, 0);
			callLater(0, kPackerTalk);
			_vm->_interface.heroSay(0x8047);
			return true;
		case kPackerTalk:
			talk(3);
			return true;
		case 0x794ba:
			_vm->_interface.addItem(kHand, _vm->readLong(kHand - 4));
			_vm->setFlag(kFlagHasHand);
			return true;
		case 0x794e0: {
			Object *packer = _vm->_objects.findByFrame(kToolBoxFrame);
			if (packer)
				packer->setByte(kItemFlags + 2, 0);
			return true;
		}

		// The sky
		case 0x78942:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarHeroLocked, 0xff);
			callLater(0, kWatch);
			return true;
		case kWatch:
			watchShip();
			return true;
		case 0x78928:
			forgetShip();
			return true;
		case 0x78b36:	// The ship flies away in a flash
			obj->set(kCounter, obj->get(kCounter) + 1);
			if (obj->get(kCounter) >= 180) {
				remove(obj);
				_vm->_objects.spawn(0x797d6, 186, 48);
				_vm->_objects.spawn(0x797d6, 214, 49);
			}
			return true;

		// The car
		case 0x78f72:
			_map.open();
			return true;
		case WheelMap::kClosed:
			leaveCar();
			return true;
		case 0x7940a:
			_vm->changeScene(16);
			return true;
		case 0x79414: {	// It moves when Boris gets in
			Object *car = _vm->_objects.findByFrame(kCarFrame);
			if (car) {
				car->setLong(Object::kPathY, 0x79c66);
				car->setLong(Object::kPathYRepeat, 0);
			}
			return true;
		}
		case 0x7945e:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(0, kBoard);
			return true;
		case kBoard:
			_vm->_interface.runAction(5);
			return true;
		case 0x79478: {
			Object *car = _vm->_objects.findByFrame(kCarFrame);
			if (car) {
				setPaths(*car, 0x79b52, 0x79ba4);
				setScript(car, 0x79f96);
			}
			return true;
		}
		case 0x794aa:
			_vm->changeScene(22, 0);
			return true;
		default:
			return false;
		}
	}
};

/** The Arcway, a street with two halves. The right one is the picture of the left one as in a mirror */
class Scene17 : public SceneLogic {
private:
	enum {
		kFlagHealerAsked = 66, kFlagHealerWaits = 67, kFlagHasBeenInside = 71, kFlagRobot = 78,
		kCable = 0xe854, kHealerFrame = 124, kFlameFrame = 121,
		kCounter = Object::kPathXRepeat, kOwner = Object::kPathXRepeat,

		// Positions after the block of the scene
		kLeftAnimations = 40936, kRightAnimations = 44718,

		// Memory of the scene
		kWholePicture = 0x780da, kIsRight = 0x780e4, kNoTraffic = 0x780e5,
		kHotspots = 0x78ed0, kHotspotSize = 22,

		kRobotComes = 0x78286, kHealerScene = 0x78228, kRunHealerAction = 0x7833e,
		kHealerTalk = 0x783f0, kStartRunning = 0x78484
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	int indexOf(const Object *obj) const {
		for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
			if (_vm->_objects.get(i) == obj)
				return i;
		}
		return 0;
	}

	const Object &ownerOf(const Object &obj) const {
		return *_vm->_objects.get(CLIP<int>(obj.get(kOwner), 0, ObjectManager::kObjectCount - 1));
	}

	// The two halves

	bool isRight() const { return _vm->readByte(kIsRight) != 0; }

	void mirrorHotspots() {
		for (uint32 spot = kHotspots; (int16)_vm->readWord(spot) >= 0; spot += kHotspotSize)
			_vm->writeWord(spot, kScreenWidth - _vm->readWord(spot) - _vm->readWord(spot + 4));
	}

	void loadAnimations(uint32 pos) {
		if (!_vm->_animations.replace(_vm->loadAnimations(pos)))
			warning("The Arcway has no background animations at %d", pos);
	}

	void setExits() {
		_vm->setVarLong(kVarExitZones, isRight() ? 0x78e7a : 0x78e40);
		_vm->setVarLong(kVarScreens, isRight() ? 0x78e9a : 0x78e6a);
	}

	void spawnObjects(uint32 list) {
		_vm->setVarLong(kVarObjectList, list);
		_vm->_objects.spawnSceneObjects();
	}

	/** Everything is further to the left in the right half */
	void scrollObjects(int sign) { _vm->_objects.scroll(sign * -304, sign * 8); }

	void enterLeft() {
		spawnObjects(0x78dac);
		_vm->_objects.addObstacles();
		_vm->writeByte(kIsRight, 0);
		setExits();
		checkHealer();
	}

	void enterRight() {
		_vm->mirrorBackground(kWholePicture);
		mirrorHotspots();
		loadAnimations(kRightAnimations);
		spawnObjects(0x78dac);
		scrollObjects(1);
		_vm->writeByte(kIsRight, 0xff);
		setExits();
	}

	void changeHalf() {
		enum { kHeroShift = 288 };
		const bool right = !isRight();
		_vm->writeByte(kIsRight, right ? 0xff : 0);
		_vm->loadPicture(_vm->_scene.headerLong(0x0c));
		if (right)
			_vm->mirrorBackground(kWholePicture);
		loadAnimations(right ? kRightAnimations : kLeftAnimations);
		mirrorHotspots();
		scrollObjects(right ? 1 : -1);
		if (!right)
			_vm->_objects.addObstacles();
		_vm->setVar(kVarHeroX, _vm->getVar(kVarHeroX) + (right ? -kHeroShift : kHeroShift));
		_vm->_walker.stop();
		setExits();
		if (!right)
			checkHealer();
	}

	// The healer and the packers

	/** Boris moves by himself */
	void startWaypoints(uint32 waypoints) {
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarLong(kVarWaypoints, waypoints);
	}

	void checkHealer() {
		if (!_vm->_interface.hasItem(kCable) && !_vm->testFlag(kFlagHasBeenInside))
			return;
		if (!_vm->testFlag(kFlagHealerWaits))
			return;
		_vm->setFlag(-kFlagHealerWaits);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		spawnObjects(0x78dc2);
		_vm->_objects.addObstacles();
		_vm->writeByte(kNoTraffic, 0xff);
		_vm->setVar(kVarMusicOverride, 8);
		callLater(10, kHealerScene);
	}

	void spawnFlame(const Object &packer) {
		Object *flame = _vm->_objects.spawn(0x78728, packer.get(Object::kX) - 8, packer.get(Object::kY) + 8);
		if (flame)
			flame->set(kOwner, indexOf(&packer));
	}

	/** The packer has turned around and is far away now */
	void spawnFarPacker(const Object &packer) {
		Object *far = _vm->_objects.spawn(0x78768, packer.get(Object::kX), packer.get(Object::kY));
		if (!far)
			return;
		Object *flame = _vm->_objects.spawn(0x78786, far->get(Object::kX), far->get(Object::kY));
		if (flame)
			flame->set(kOwner, indexOf(far));
	}

	void updateFlame(Object &flame) {
		if (flame.get(Object::kX) > kScreenWidth) {
			flame.set(Object::kFrame, -1);
			return;
		}
		const Object &packer = ownerOf(flame);
		flame.set(Object::kFlags, flame.get(Object::kFlags) ^ Object::kHidden);
		flame.set(Object::kX, packer.get(Object::kX) - (flame.get(Object::kFrame) == kFlameFrame ? 0 : 16));
		flame.set(Object::kY, packer.get(Object::kY) + 8);
	}

	void updateFarFlame(Object &flame) {
		const Object &packer = ownerOf(flame);
		flame.set(Object::kFlags, flame.get(Object::kFlags) ^ Object::kHidden);
		flame.set(Object::kX, packer.get(Object::kX) + 8);
		flame.set(Object::kY, packer.get(Object::kY) + 8);
	}

	/** The packers wait in the air while Boris talks to the healer */
	void updateFarPacker(Object &packer) {
		if (!_vm->testFlag(kFlagHealerAsked))
			return;
		packer.set(kCounter, (packer.get(kCounter) + 1) & 3);
		if (!packer.get(kCounter))
			packer.set(Object::kSpeedX, packer.get(Object::kSpeedX) - 1);
	}

	void talk() {
		_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
		_vm->setVar(kVarDialog, 0);
		_vm->setVarByte(kVarHeroLocked, 0);
		_vm->setFlag(kFlagHealerAsked);
		// The end of the talk starts the next action
		_vm->_interface.talk(0);
	}

	void followPackers() {
		startWaypoints(0x78ea6);
		Object *healer = _vm->_objects.findByFrame(kHealerFrame);
		if (healer) {
			healer->setLong(Object::kScript, 0x78c3a);
			healer->setLong(Object::kScriptTimer, 0);
		}
		_vm->queueSpeech(69, 0x790b4);
		callLater(95, kStartRunning);
	}

	/** A robot blocks the way, so Boris has to run */
	void updateRobot(Object &robot) {
		robot.set(kCounter, robot.get(kCounter) + 1);
		if (robot.get(kCounter) < 45)
			return;
		robot.set(Object::kSpeedX, 0);
		robot.set(Object::kSpeedY, 0);
		robot.setLong(Object::kUpdate, 0);
		_vm->_interface.heroSay(0x8024);
		_vm->_walker.run();
	}

	void updateTraffic(Object &traffic) {
		if (_vm->readByte(kNoTraffic)) {
			traffic.set(Object::kFrame, -1);
			return;
		}
		traffic.set(kCounter, traffic.get(kCounter) - 1);
		if ((int16)traffic.get(kCounter) >= 0)
			return;
		traffic.set(kCounter, (_vm->getRandomNumber(0xffff) & 255) + 128);
		_vm->_objects.spawn(0x787c2, isRight() ? 200 : 488, 108);
	}

public:
	Scene17(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		// Entrances
		case 0x78116:
			enterLeft();
			return true;
		case 0x7814a:
			enterRight();
			return true;
		case 0x781a2:
			if (_vm->testFlag(kFlagRobot)) {
				startWaypoints(0x78ebe);
				_vm->_walker.run();
				_vm->writeByte(kNoTraffic, 0xff);
				callLater(50, kRobotComes);
				_vm->setVar(kVarMusicOverride, 9);
			}
			enterLeft();
			return true;
		case 0x78646:
			obj->set(kCounter, 32);
			return true;

		// Exits
		case 0x7848a:
		case 0x784e4:
			changeHalf();
			return true;
		case 0x78600:
			_vm->changeScene(16, 9);
			return true;

		// Objects
		case 0x78652:
			updateTraffic(*obj);
			return true;
		case 0x782d0:
			updateFlame(*obj);
			return true;
		case 0x7834a:
			updateFarFlame(*obj);
			return true;
		case 0x7836a:
			updateFarPacker(*obj);
			return true;
		case 0x7829a:
			spawnFlame(*obj);
			return true;
		case 0x78304:
			spawnFarPacker(*obj);
			return true;
		case kRobotComes:
			_vm->_objects.spawn(0x787a4, 0, 200);
			return true;
		case 0x7861a:
			updateRobot(*obj);
			return true;

		// The healer has lost a hand
		case kHealerScene:
			_vm->queueSpeech(68, 0x790b0);
			_vm->setVarByte(kVarSavedBlocked, 0xff);
			startWaypoints(0x78eb4);
			return true;
		case 0x78610:
			_vm->setVarByte(kVarHeroLocked, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x782c2:
			callLater(0, kRunHealerAction);
			return true;
		case kRunHealerAction:
			_vm->_interface.runAction(0);
			return true;
		case 0x783de:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(0, kHealerTalk);
			return true;
		case kHealerTalk:
			talk();
			return true;
		case 0x78438:
			followPackers();
			return true;
		case kStartRunning:
			_vm->_walker.run();
			return true;
		default:
			return false;
		}
	}
};

/** The Wheelstreet. Boris arrives on a platform high above it, and the elevator does not work well */
class Scene18 : public SceneLogic {
private:
	enum {
		kFlagHasFlask = 65, kFlagElevatorDown = 70, kFlagCableFixed = 71, kFlagRobot = 78, kFlagRobotArrived = 148,
		kFlask = 0xe874, kIdCard = 0xe8f4, kCable = 0xe854,
		kElevatorFrame = 156, kPlatformDepth = 56, kPlatformY = 4,
		kCounter = Object::kPathXRepeat, kWaitCounter = Object::kPathYRepeat, kTargetFlags = 22, kActionNum = 60,
		kUseItem = 0x855c,

		// Actions
		kClimbUp = 2, kClimbDown = 3, kJumpDown = 5,

		// The hole in the platform where the elevator is
		kGapLeft = 16, kGapTop = 61, kGapWidth = 32, kGapHeight = 4,

		// Memory of the scene
		kFireIsOut = 0x780a4, kSavedMask = 0x780a6, kFloorHotspots = 0x78f46,
		kRobot = 0x7884c, kRobotWaits = 0x786d0, kElevatorFalls = 0x7827c, kDroidLeaves = 0x7860a
	};

	TurningStars _stars;

	void openGap() {
		uint32 mask = 0;
		for (int x = 0; x < kGapWidth; ++x)
			mask = (mask << 1) | _vm->_background._walkMask[kGapTop * kScreenWidth + kGapLeft + x];
		_vm->writeLong(kSavedMask, mask);
		setGap(0);
	}

	void closeGap() { setGap(_vm->readLong(kSavedMask)); }

	void setGap(uint32 mask) {
		for (int y = kGapTop; y < kGapTop + kGapHeight; ++y) {
			for (int x = 0; x < kGapWidth; ++x)
				_vm->_background._walkMask[y * kScreenWidth + kGapLeft + x] = (mask >> (kGapWidth - 1 - x)) & 1;
		}
	}

	/** With the cable Boris can jump down to the street */
	void allowJump() {
		_vm->writeByte(kFloorHotspots + 18, 2);
		_vm->writeByte(kFloorHotspots + 40, 2);
	}

	void arriveAtPlatform() {
		_vm->setVar(kVarScaleDepth, 54);
		_vm->setVar(kVarForcedY, 62);
		openGap();
		if (!_vm->testFlag(kFlagElevatorDown))
			return;

		closeGap();
		Object *elevator = _vm->_objects.findByFrame(kElevatorFrame);
		if (!elevator)
			return;
		elevator->set(Object::kY, 93);
		elevator->setLong(Object::kScript, 0);
		elevator->setLong(Object::kUpdate, 0);
		elevator->setByte(kTargetFlags, elevator->getByte(kTargetFlags) | 2);
		if (_vm->testFlag(kFlagCableFixed)) {
			elevator->set(kActionNum, kJumpDown);
			_vm->_objects.spawn(0x7882a, 55, 95);
			allowJump();
		}
	}

	/** For all entrances */
	void prepare() {
		_vm->setFlag(_vm->_interface.hasItem(kFlask) ? (int)kFlagHasFlask : -(int)kFlagHasFlask);
		if (_vm->testFlag(kFlagRobotArrived)) {
			Object *robot = _vm->_objects.spawn(kRobot, 11, 46);
			if (robot) {
				robot->setLong(Object::kUpdate, kRobotWaits);
				robot->set(Object::kSpeedX, 0);
			}
			_vm->setVar(kVarMusicOverride, 9);
		} else if (_vm->testFlag(kFlagRobot)) {
			_vm->_objects.spawn(kRobot, -8, 46);
			_vm->setVar(kVarMusicOverride, 9);
		}
	}

	void updateElevator(Object &elevator) {
		if (_vm->getVar(kVarHeroY) != kPlatformY)
			return;
		if (_vm->getVar(kVarHeroX) + 8 < elevator.get(Object::kX)) {
			elevator.set(kCounter, 0);
			return;
		}
		elevator.set(kCounter, elevator.get(kCounter) + 1);
		if (elevator.get(kCounter) < 16)
			return;
		_vm->setVarByte(kVarInputBlocked, 0xff);
		elevator.setLong(Object::kUpdate, kElevatorFalls);
		closeGap();
	}

	/** It goes down with Boris and explodes on the way */
	void lowerElevator(Object &elevator) {
		enum { kLowest = 41 };
		elevator.set(kCounter, elevator.get(kCounter) + 1);
		if (elevator.get(kCounter) < 4)
			return;
		_vm->setVar(kVarHeroY, _vm->getVar(kVarHeroY) + 1);
		elevator.set(Object::kY, _vm->getVar(kVarHeroFeetY) - 4);
		if (_vm->getVar(kVarHeroY) < kLowest)
			return;
		elevator.setLong(Object::kUpdate, 0);
		elevator.setLong(Object::kScript, 0);
		elevator.setLong(Object::kPathY, 0x7892a);
		elevator.setLong(Object::kPathYRepeat, 0);
		_vm->setVarLong(kVarHeroPathY + 4, 0x78964);
		_vm->setVarLong(kVarHeroPathY, 0);
		_vm->_objects.spawn(0x787ae, elevator.get(Object::kX) - 6, elevator.get(Object::kY));
		_vm->setFlag(kFlagElevatorDown);
		_vm->setVar(kVarForcedY, 93);
	}

	void setPlatformDepth() {
		_vm->setVar(kVarScaleDepth, kPlatformDepth);
		_vm->setVar(kVarHeroDepth, kPlatformDepth);
	}

	void refuseAction(int text) {
		_vm->restoreHeroUpdate();
		_vm->_interface.flashCursor(3);
		_vm->_interface.showText(text);
		_vm->setVarByte(kVarInputBlocked, 0);
	}

	/** The player uses the cable, or jumps */
	void useElevator() {
		enum { kTextCannotJump = 52, kTextCannotUse = 65 };
		setPlatformDepth();
		if (_vm->getVarLong(kVarIcon) == kUseItem) {
			if ((int16)_vm->getVar(kVarHeroY) <= 40)
				refuseAction(kTextCannotUse);
		} else if (_vm->getVar(kVarHeroY) == kPlatformY && _vm->testFlag(kFlagElevatorDown)) {
			_vm->_interface.runAction(kJumpDown);
		} else {
			refuseAction(kTextCannotJump);
		}
	}

	void updateRobot(Object &robot) {
		robot.set(kWaitCounter, robot.get(kWaitCounter) + 1);
		if (robot.get(kWaitCounter) < 250)
			return;
		robot.set(Object::kSpeedX, 1);
		if ((int16)_vm->_objects.hero().get(Object::kX) + 8 < (int16)robot.get(Object::kX)) {
			catchBoris();
			return;
		}
		robot.set(kCounter, robot.get(kCounter) + 1);
		if (robot.get(kCounter) < 25)
			return;
		robot.set(Object::kSpeedX, 0);
		robot.setLong(Object::kUpdate, kRobotWaits);
		_vm->setFlag(kFlagRobotArrived);
	}

	void catchBoris() {
		// Otherwise it would catch him at once when the player tries again
		_vm->setFlag(-kFlagRobotArrived);
		_vm->gameOver(0x8045, 0x7886a, 59, 92);
	}

public:
	Scene18(UniverseEngine *vm) : SceneLogic(vm), _stars(vm, TurningStars::kStreet) {}

	void drawBehindObjects() override { _stars.draw(); }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780dc:
			arriveAtPlatform();
			prepare();
			return true;
		case 0x780ec:
			prepare();
			return true;
		case 0x7865c:
			if (_vm->testFlag(kFlagRobot))
				catchBoris();
			else
				_vm->changeScene(17, 3);
			return true;

		// The elevator
		case 0x78228:
			updateElevator(*obj);
			return true;
		case kElevatorFalls:
			lowerElevator(*obj);
			return true;
		case 0x786e0:
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->queueSpeechDelayed(72, 0x79292);
			return true;
		case 0x784e0:
			useElevator();
			return true;
		case 0x784d2:
			setPlatformDepth();
			return true;
		case 0x7859a:
			_vm->setFlag(kFlagCableFixed);
			_vm->_interface.dropItem(kCable);
			allowJump();
			_vm->queueSpeech(73, 0x79296);
			return true;
		case 0x784ce:
			_vm->queueSpeech(74, 0x7929a);
			setPlatformDepth();
			return true;
		case 0x78574:
			if (_vm->testFlag(kFlagCableFixed))
				_vm->_interface.runAction(kClimbDown);
			return true;
		case 0x7858e:
			_vm->_interface.runAction(kClimbUp);
			return true;

		// The droid puts out the fire
		case 0x784c8:
			_vm->queueSpeech(75, 0x7929e);
			setPlatformDepth();
			return true;
		case 0x784ac:
			if (_vm->readByte(kFireIsOut))
				obj->set(Object::kFrame, -1);
			obj->set(kCounter, (obj->get(kCounter) + 1) & 7);
			if (!obj->get(kCounter))
				obj->set(Object::kY, obj->get(Object::kY) + 8);
			return true;
		case 0x785cc:
			obj->set(kCounter, (obj->get(kCounter) + 1) & 3);
			if (obj->get(kCounter))
				return true;
			obj->set(Object::kSpeedY, obj->get(Object::kSpeedY) + 1);
			if ((int16)obj->get(Object::kSpeedY) < 5)
				return true;
			obj->set(Object::kSpeedY, 0);
			obj->setLong(Object::kPathX, 0x78d2c);
			obj->setLong(Object::kPathXRepeat, 0);
			obj->setLong(Object::kPathY, 0x78d42);
			obj->setLong(Object::kPathYRepeat, 0);
			obj->setLong(Object::kUpdate, kDroidLeaves);
			return true;
		case kDroidLeaves:
			if (!obj->getLong(Object::kPathX) && !obj->getLong(Object::kPathY))
				obj->set(Object::kFrame, -1);
			return true;

		// The tramp takes the flask and gives his card
		case 0x78618:
			if (_vm->_interface.hasItem(kFlask)) {
				_vm->_interface.dropItem(kFlask);
				_vm->_interface.addItem(kIdCard, _vm->readLong(kIdCard - 4));
				_vm->setFlag(-kFlagHasFlask);
			}
			return true;

		// The robot that has followed Boris
		case 0x7868a:
			updateRobot(*obj);
			return true;
		case kRobotWaits:
			if ((int16)_vm->_objects.hero().get(Object::kX) + 7 <= (int16)obj->get(Object::kX))
				catchBoris();
			return true;
		default:
			return false;
		}
	}
};

/** The Kaleev Way. The street has two halves with a picture each */
class Scene19 : public SceneLogic {
private:
	enum {
		kFlagHealerHere = 61, kFlagTerminalUsed = 76, kFlagHandReturned = 77, kFlagRobot = 78,
		kHand = 0xe894, kHealersGift = 0xea34, kTerminalItem = 0xe994,

		// Positions after the block of the scene
		kLeftPicture = 2350, kLeftAnimations = 39970,
		kRightPalette = 46932, kRightPicture = 49356, kRightAnimations = 86338,
		kGuardSprites = 91924, kHealerSprites = 107492,
		// Their first frames
		kHealerFrames = 117, kGuardFrames = 136,

		// Memory of the scene
		kHealer = 0x780b6, kIsRight = 0x780ba, kHealerPlaced = 0x780bc,

		kLeaveStreet = 0x78616
	};

	bool isRight() const { return _vm->readByte(kIsRight) != 0; }

	// The two halves

	void loadSprites(uint32 pos, uint first) {
		if (!_vm->loadSprites(pos, first))
			warning("The Kaleev Way has no sprites at %d", pos);
	}

	void loadAllSprites() {
		loadSprites(kHealerSprites, kHealerFrames);
		loadSprites(kGuardSprites, kGuardFrames);
	}

	void loadPalette() {
		_vm->loadPalette(isRight() ? (uint32)kRightPalette : _vm->_scene.headerLong(0));
	}

	void loadHalf() {
		loadPalette();
		_vm->loadPicture(isRight() ? kRightPicture : kLeftPicture);
		if (!_vm->_animations.replace(_vm->loadAnimations(isRight() ? kRightAnimations : kLeftAnimations)))
			warning("The Kaleev Way has no background animations");
	}

	void setAreas() {
		const bool right = isRight();
		_vm->setVarLong(kVarBehindAreas, right ? 0x78900 : 0x788de);
		_vm->setVarLong(kVarTriggers, right ? 0x78992 : 0x7894c);
		_vm->setVarLong(kVarHotspots, right ? 0x78dea : 0x78cb4);
		_vm->setVarLong(kVarExitZones, right ? 0x78c96 : 0x78c6a);
		_vm->setVarLong(kVarScreens, right ? 0x78cac : 0x78c8a);
	}

	void enterLeft() {
		_vm->writeByte(kIsRight, 0);
		setAreas();
		if (_vm->testFlag(kFlagHandReturned))
			startAmbush();
	}

	void enterRight() {
		_vm->writeByte(kIsRight, 0xff);
		loadHalf();
		_vm->_objects.scroll(-kScreenWidth, 0);
		placeHealer();
		setAreas();
	}

	void changeHalf() {
		enum { kHeroShift = 296 };
		const bool right = !isRight();
		_vm->writeByte(kIsRight, right ? 0xff : 0);
		loadHalf();
		_vm->_objects.scroll(right ? -kScreenWidth : kScreenWidth, 0);
		_vm->setVar(kVarHeroX, _vm->getVar(kVarHeroX) + (right ? -kHeroShift : kHeroShift));
		_vm->_walker.stop();
		setAreas();
		if (right) {
			placeHealer();
		} else {
			_vm->_objects.addObstacles();
			if (_vm->testFlag(kFlagHandReturned))
				startAmbush();
		}
	}

	// The healer

	void placeHealer() {
		if (!_vm->testFlag(kFlagHealerHere))
			return;
		if (!_vm->readByte(kHealerPlaced)) {
			Object *healer = _vm->_objects.spawn(0x78708, 144, 120);
			for (int i = 0; healer && i < ObjectManager::kObjectCount; ++i) {
				if (_vm->_objects.get(i) == healer)
					_vm->writeLong(kHealer, i);
			}
			_vm->writeByte(kHealerPlaced, 0xff);
		}
		_vm->_objects.addObstacles();
	}

	void updateHealer(Object &healer) {
		enum { kNear = 64, kLookingFrame = 118 };
		const Common::Point hero(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY));
		if (Walker::distance(hero, Common::Point(healer.get(Object::kX), healer.get(Object::kY))) <= kNear) {
			healer.set(Object::kFrame, kLookingFrame);
			healer.setLong(Object::kScript, 0);
			if (!_vm->getVarByte(kVarInputBlocked))
				_vm->queueSpeech(79, 0x7863c);
		} else if (!healer.getLong(Object::kScript)) {
			healer.setLong(Object::kScript, 0x7881e);
			healer.setLong(Object::kScriptTimer, 0);
		}
	}

	void takeHand() {
		_vm->_interface.dropItem(kHand);
		_vm->setFlag(kFlagHandReturned);
		_vm->_interface.addItem(kHealersGift, _vm->readLong(kHealersGift - 4));
	}

	/** Boris follows the healer to the left half */
	void followHealer() {
		const uint32 index = _vm->readLong(kHealer);
		if (index > 0 && index < (uint32)ObjectManager::kObjectCount) {
			Object &healer = *_vm->_objects.get(index);
			healer.setLong(Object::kUpdate, 0);
			healer.setLong(Object::kScript, 0x78836);
			healer.setLong(Object::kScriptTimer, 0);
		}
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVar(kVarDelay, 100);
		_vm->setVarLong(kVarDelayedCall, kLeaveStreet);
	}

	// The guards of the Baron wait in the left half

	void startAmbush() {
		_vm->_objects.spawn(0x78654, 112, 130);
		_vm->setVarByte(kVarOnWaypoints, 0);
		_vm->setVarLong(kVarWaypoints, 0);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->playMusic(15);
	}

	/** The text belongs to the guard and not to Boris */
	void guardSays() {
		Object &hero = _vm->_objects.hero();
		const int x = hero.get(Object::kX), y = hero.get(Object::kY);
		hero.set(Object::kX, 88);
		hero.set(Object::kY, 76);
		_vm->_interface.heroSay(0x803e);
		hero.set(Object::kX, x);
		hero.set(Object::kY, y);
	}

	void flee() {
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarLong(kVarWaypoints, 0x789d0);
		_vm->_walker.run();
		_vm->setFlag(kFlagRobot);
		_vm->_interface.heroSay(0x803f);
	}

public:
	Scene19(UniverseEngine *vm) : SceneLogic(vm) {}

	void restore() override {
		loadAllSprites();
		loadPalette();
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		// Entrances and exits
		case 0x78124:
			loadAllSprites();
			enterLeft();
			return true;
		case 0x78168:
			loadAllSprites();
			enterRight();
			return true;
		case 0x782ee:
		case 0x7839c:
			changeHalf();
			return true;

		// The stairs
		case 0x78298:
			_vm->_interface.runAction(0);
			return true;
		case 0x782a4:
			_vm->_interface.runAction(1);
			return true;
		case 0x782d6:
			_vm->_interface.runAction(2);
			return true;
		case 0x782e2:
			_vm->_interface.runAction(3);
			return true;
		case 0x782b0:	// Only in front of the hero
			if (_vm->getVar(kVarHeroFeetX) + 16 >= obj->get(Object::kX) && _vm->getVar(kVarHeroFeetY) >= obj->get(Object::kY))
				obj->set(Object::kFlags, obj->get(Object::kFlags) & ~Object::kHidden);
			else
				obj->set(Object::kFlags, obj->get(Object::kFlags) | Object::kHidden);
			return true;

		// The terminal of the bank
		case 0x780be:
			if (_vm->testFlag(kFlagTerminalUsed))
				_vm->_terminal.showPage(268);
			return true;
		case 0x780c4:
			_vm->setFlag(kFlagTerminalUsed);
			_vm->_interface.addItem(kTerminalItem, _vm->readLong(kTerminalItem - 4));
			return true;

		// The healer
		case 0x7854c:
			updateHealer(*obj);
			return true;
		case 0x784b2:
			takeHand();
			return true;
		case 0x785e8:
			followHealer();
			return true;
		case kLeaveStreet:
			_vm->setVarLong(kVarWaypoints, 0x789ea);
			return true;

		// The guards
		case 0x7858c:
			_vm->_objects.spawn(0x78748, 70, 100);
			_vm->_objects.spawn(0x78748, 140, 95);
			return true;
		case 0x785b6: {
			enum { kCounter = Object::kPathXRepeat, kBlinkFlag = 0x40 };
			obj->set(Object::kFlags, obj->get(Object::kFlags) ^ kBlinkFlag);
			obj->set(kCounter, obj->get(kCounter) + 1);
			if (obj->get(kCounter) == 7)
				obj->setLong(Object::kUpdate, 0);
			return true;
		}
		case 0x784e8:
			guardSays();
			return true;
		case 0x78514:
			flee();
			return true;
		default:
			return false;
		}
	}
};

/** The bar of the Kaleev Way */
class Scene20 : public SceneLogic {
private:
	enum {
		kFlagSpiked = 81, kFlagGuardAsleep = 82, kFlagHasBadge = 67,
		kBadge = 0xe8b4, kBrandy = 0xe8d4, kSpikedBrandy = 0xea74,
		kGuardFrame = 126, kGuardAsleepFrame = 131,
		kInvadersTitle = 33424, kBreakInTitle = 36970, kBreakInTitleCD32 = 36982,

		// Memory of the scene
		kGuard = 0x7830a, kGuardDialog = 0x799ce, kGuardVerbs = 0x799d0,
		kInvadersColors = 0x798f2, kBreakInColors = 0x798d2,

		kStartDialog = 0x7930c, kOrder = 0x793b8, kGoToBar = 0x79364, kEnterSpeech = 0x78476, kBreakIn = 0x7849a, kInvaders = 0x78b2c
	};

	/** With a bottle in his hands, Boris has another thing to say to the guard */
	void checkBottle() {
		if (_vm->_interface.hasItem(kBrandy) || _vm->_interface.hasItem(kSpikedBrandy))
			_vm->writeWord(kGuardDialog, 5);
	}

	void giveBottle() {
		_vm->_interface.dropItem(_vm->_interface.hasItem(kBrandy) ? kBrandy : kSpikedBrandy);
	}

	void delay(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void talkSoon(int dialog, int frames = 5) {
		_vm->setVar(kVarDialog, dialog);
		delay(frames, kStartDialog);
	}

	void setAnimation(Object &obj, uint32 script) {
		obj.setLong(Object::kScript, script);
		obj.setLong(Object::kScriptTimer, 0);
	}

	/** Returns whether the time has come for something else than sitting still */
	bool waited(Object &obj, int minimum, int range) {
		obj.set(Object::kPathXRepeat, obj.get(Object::kPathXRepeat) - 1);
		if (obj.get(Object::kPathXRepeat) >= 0)
			return false;
		obj.set(Object::kPathXRepeat, minimum + _vm->getRandomNumber(range));
		return true;
	}

	void guardDrinks(Object &hero) {
		if (!_vm->testFlag(kFlagSpiked)) {
			hero.setLong(Object::kUpdate, 0);
			talkSoon(6);
			return;
		}

		talkSoon(7, 76);
		Object *guard = _vm->_objects.get(_vm->readLong(kGuard));
		if (guard) {
			setAnimation(*guard, 0x798c2);
			guard->setLong(Object::kUpdate, 0);
		}
		_vm->writeLong(kGuardVerbs, 0);
		_vm->setFlag(kFlagGuardAsleep);
	}

	void playArcade(ArcadeGame &game, uint32 colors, uint32 title) {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarByte(kVarCursorHidden, 0xff);
		game.run(colors, title);
		if (!_vm->interrupted() && !_vm->isLeaving())
			_vm->changeScene(20, 1);
	}

public:
	Scene20(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		// Entrances and exits
		case 0x7833c:	// From the machines
			delay(4, kEnterSpeech);
			// fall through
		case 0x7834a:
			checkBottle();
			_vm->setVarByte(47, 0xff);
			if (_vm->testFlag(kFlagGuardAsleep)) {
				Object *guard = _vm->_objects.findByFrame(kGuardFrame);
				if (guard) {
					guard->setLong(Object::kUpdate, 0);
					guard->set(Object::kFrame, kGuardAsleepFrame);
				}
				_vm->writeLong(kGuardVerbs, 0);
			}
			return true;
		case 0x7941e:
			_vm->changeScene(19, 2);
			return true;

		// The guests
		case 0x783b8:
			obj->set(Object::kDepth, 72);
			return true;
		case 0x783c0:
			obj->set(Object::kDepth, 100);
			return true;
		case 0x783c8:
			obj->set(Object::kDepth, 101);
			return true;
		case 0x783d0:
			obj->set(Object::kDepth, 118);
			return true;
		case 0x783d8:
			obj->set(Object::kDepth, 144);
			return true;
		case 0x783e0:
			if (waited(*obj, 256, 255))
				setAnimation(*obj, 0x796ea);
			return true;
		case 0x78408:
			for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
				if (_vm->_objects.get(i) == obj)
					_vm->writeLong(kGuard, i);
			}
			if (waited(*obj, 256, 255))
				setAnimation(*obj, 0x796f8);
			return true;
		case 0x78436:
			if (obj->get(Object::kX) >= 170)
				obj->set(Object::kX, obj->get(Object::kX) - 4);
			if (waited(*obj, 0, 127))
				setAnimation(*obj, _vm->getRandomNumber(1) ? 0x79720 : 0x79708);
			return true;

		// Thoughts
		case kEnterSpeech:
			_vm->queueSpeech(83, 0x79e20);
			return true;
		case 0x78488:
			_vm->queueSpeech(84, 0x79e24);
			return true;

		// The guard
		case 0x78336:
		case 0x795f0:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x792b2:
			checkBottle();
			_vm->writeWord(kGuardDialog, 5);
			obj->setLong(Object::kUpdate, 0);
			talkSoon(1);
			return true;
		case 0x792d8:
			obj->setLong(Object::kUpdate, 0);
			talkSoon(2);
			return true;
		case 0x792f2:
			obj->setLong(Object::kUpdate, 0);
			talkSoon(5);
			return true;
		case kStartDialog:
			_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
			_vm->_interface.talk(_vm->getVar(kVarDialog));
			return true;
		case 0x79344:
			// The original has to move Boris after a dialog, as it loses his height there
			_vm->writeWord(0x79976, 5);
			return true;
		case 0x79438:
			guardDrinks(*obj);
			return true;
		case 0x794a4:
			_vm->_interface.addItem(kBadge, _vm->readLong(kBadge - 4));
			_vm->setFlag(kFlagHasBadge);
			return true;
		case 0x7942e:
			_vm->writeWord(kGuardDialog, 0);
			giveBottle();
			return true;

		// At the bar
		case 0x79354:
			delay(2, kGoToBar);
			return true;
		case kGoToBar:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarOnWaypoints, 0);
			_vm->setVarLong(kVarWaypoints, 0x79e28);
			giveBottle();
			return true;
		case 0x793aa:
			delay(0, kOrder);
			return true;
		case kOrder:
			_vm->_interface.runAction(4);
			return true;
		case 0x793c4:
		case 0x793d4:
		case 0x793e4:
		case 0x793f4:
			_vm->_interface.heroSay(0x801c + (address - 0x793c4) / 16);
			return true;
		case 0x79404:
			_vm->_interface.addItem(kBrandy, _vm->readLong(kBrandy - 4));
			return true;

		// The machines
		case 0x794ca:
			delay(25, kInvaders);
			return true;
		case 0x794da:
			delay(25, kBreakIn);
			return true;
		case kInvaders: {
			Invaders game(_vm);
			playArcade(game, kInvadersColors, kInvadersTitle);
			return true;
		}
		case kBreakIn: {
			BreakIn game(_vm);
			playArcade(game, kBreakInColors, _vm->isCD32() ? kBreakInTitleCD32 : kBreakInTitle);
			return true;
		}
		default:
			return false;
		}
	}
};

/** The corridor to the shuttle behind a force field, and the shuttle itself in the right half */
class Scene21 : public SceneLogic {
private:
	enum {
		kFlagFieldOpened = 85, kFieldFrame = 132, kHalfWidth = 296,

		// Positions after the block of the scene
		kLeftPicture = 1406, kLeftAnimations = 16856,
		kRightPalette = 17362, kRightPicture = 18992, kRightAnimations = 42688,

		// Memory of the scene
		kLeftLiftDoor = 0x7809e, kRightLiftDoor = 0x780a2, kLeftShuttleDoor = 0x780a6, kRightShuttleDoor = 0x780aa,
		kIsRight = 0x780ae,
		kConsoleVerbs = 0x78991, kTerminalVerbs = 0x78938,

		// Lists of the scene
		kTriggersInFront = 0x788a0, kTriggersBehind = 0x788c4,

		// Later calls
		kLeaveLift = 0x780cc, kEnterLift = 0x783e8, kGoUp = 0x78440, kFlyAway = 0x78482
	};

	bool isRight() const { return _vm->readByte(kIsRight) != 0; }

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void remember(uint32 address) {
		const Object *last = _vm->_objects.lastSpawned();
		if (last)
			_vm->writeLong(address, (uint32)(last - &_vm->_objects.hero()));
	}

	void startScript(uint32 address, uint32 script) {
		const uint32 index = _vm->readLong(address);
		if (index == 0 || index >= (uint32)ObjectManager::kObjectCount)
			return;
		Object &obj = *_vm->_objects.get(index);
		obj.setLong(Object::kScript, script);
		obj.setLong(Object::kScriptTimer, 0);
	}

	void walk(uint32 list) {
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_vm->setVarLong(kVarWaypoints, list);
	}

	// Where Boris can walk

	void blockLift(bool blocked) {
		// The original opens less than it closes
		for (int y = 132; y < 134; ++y)
			memset(_vm->_background._walkMask + y * kScreenWidth + (blocked ? 48 : 64), blocked ? 1 : 0, blocked ? 80 : 48);
	}

	void invert(int x, int y, int height) {
		for (int line = y; line < y + height; ++line) {
			byte *mask = _vm->_background._walkMask + line * kScreenWidth + x;
			for (int i = 0; i < 8; ++i)
				mask[i] ^= 1;
		}
	}

	/** The force field is an obstacle while it is on */
	void switchField() {
		invert(224, 133, 16);
		invert(184, 137, 12);
	}

	// The two halves

	void loadPalette() {
		_vm->loadPalette(isRight() ? (uint32)kRightPalette : _vm->_scene.headerLong(0));
	}

	void setAreas() {
		const bool right = isRight();
		_vm->setVarLong(kVarHotspots, right ? 0x78996 : 0x788fa);
		_vm->setVarLong(kVarBehindAreas, right ? 0x78a26 : 0x78a1c);
		_vm->setVarLong(kVarScreens, right ? 0x78624 : 0x78614);
		_vm->setVarLong(kVarExitZones, right ? 0x78618 : 0x78608);
		_vm->setVarLong(kVarTriggers, right ? 0 : _vm->testFlag(kFlagFieldOpened) ? kTriggersBehind : kTriggersInFront);
	}

	void changeHalf() {
		const bool right = !isRight();
		_vm->writeByte(kIsRight, right ? 0xff : 0);
		loadPalette();
		_vm->loadPicture(right ? kRightPicture : kLeftPicture);
		if (!_vm->_animations.replace(_vm->loadAnimations(right ? kRightAnimations : kLeftAnimations)))
			warning("The corridor has no background animations");

		// The objects come around the other side of the scene, so they do not move as Boris does
		const int shift = right ? kHalfWidth : -kHalfWidth;
		_vm->_objects.scroll(shift, 0);
		_vm->setVar(kVarHeroX, _vm->getVar(kVarHeroX) - shift);
		_vm->_walker.stop();
		setAreas();
		if (right) {
			_vm->queueSpeech(86, 0x78516);
		} else {
			switchField();
			if (_vm->testFlag(kFlagFieldOpened))
				removeVerbs();
		}
	}

	/** Earlier versions put the objects of the right half too far to the right */
	void repairPositions() {
		enum { kFirstFrame = kFieldFrame, kLastFrame = 137, kWrongX = 81, kDistance = 48 };
		const Object *wall = _vm->_objects.findByFrame(kLastFrame);
		if (!wall || wall->get(Object::kX) != kWrongX)
			return;
		for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
			Object &obj = *_vm->_objects.get(i);
			const int frame = obj.get(Object::kFrame);
			if (obj.active() && frame >= kFirstFrame && frame <= kLastFrame)
				obj.set(Object::kX, obj.get(Object::kX) - kDistance);
		}
	}

	void removeVerbs() {
		_vm->writeByte(kConsoleVerbs, 0);
		_vm->writeByte(kTerminalVerbs, 0);
	}

	void openField() {
		Object *field = _vm->_objects.findByFrame(kFieldFrame);
		if (field)
			field->setLong(Object::kScript, 0x7869a);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setFlag(kFlagFieldOpened);
		removeVerbs();
		_vm->setVarLong(kVarTriggers, 0);
	}

public:
	Scene21(UniverseEngine *vm) : SceneLogic(vm) {}

	void restore() override {
		loadPalette();
		if (isRight())
			repairPositions();
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780b0:
			callLater(25, kLeaveLift);
			_vm->setVarByte(kVarOnWaypoints, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			switchField();
			return true;
		case kLeaveLift:
			_vm->setVarLong(kVarWaypoints, 0x78884);
			return true;
		case 0x780d6:
			_vm->setVarByte(kVarInputBlocked, 0);
			blockLift(true);
			return true;
		case 0x781ba:
		case 0x78238:
			changeHalf();
			return true;

		case 0x7833a:
			remember(kLeftLiftDoor);
			return true;
		case 0x78344:
			remember(kRightLiftDoor);
			return true;
		case 0x7834e:
			remember(kLeftShuttleDoor);
			return true;
		case 0x78358:
			remember(kRightShuttleDoor);
			return true;

		// The force field
		case 0x78362:	// Boris does not go nearer
			_vm->setVarByte(kVarOnWaypoints, 0);
			_vm->_interface.heroSay(0x8001);
			return true;
		case 0x7837a:
			openField();
			return true;
		case 0x783b0:
			switchField();
			walk(0x78892);
			return true;
		case 0x783c2:
			switchField();
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->setVarLong(kVarTriggers, kTriggersBehind);
			return true;

		// The lift
		case 0x783d4:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(25, kEnterLift);
			return true;
		case kEnterLift:
			startScript(kLeftLiftDoor, 0x78628);
			startScript(kRightLiftDoor, 0x78656);
			blockLift(false);
			walk(0x788e8);
			return true;
		case 0x78430:
			callLater(100, kGoUp);
			return true;
		case kGoUp:
			_vm->changeScene(25, 2);
			return true;

		// The shuttle
		case 0x78450:
			startScript(kLeftShuttleDoor, 0x78776);
			startScript(kRightShuttleDoor, 0x787ba);
			return true;
		case 0x78476:
			_vm->_interface.runAction(3);
			return true;
		case 0x784d2:
			_vm->_objects.spawn(0x785ea, -48, 100);
			_vm->playMusic(17);
			return true;
		case 0x784aa:
			_vm->setVarByte(kVarSavedBlocked, 0xff);
			_vm->_objects.hero().setLong(Object::kUpdate, 0);
			_vm->queueSpeech(87, 0x7851a);
			callLater(10, kFlyAway);
			return true;
		case kFlyAway:	// The floppy version does not show the liner first
			_vm->changeScene(_vm->hasFlights() ? 38 : 40, 0);
			return true;
		default:
			return false;
		}
	}
};

/** The chase of the packers with the car. It is an arcade game: they have to be shot or pushed away */
class Scene22 : public SceneLogic {
private:
	enum {
		kSkyLines = 72, kRoadLines = kScreenHeight - kSkyLines, kRoadFrames = 6, kLinePlane = kScreenWidth / 8,
		// Positions after the block of the scene
		kSkyPicture = 488, kRoadPictures = 9736,

		kFraction = 0x10000, kMaxSpeedX = 12 * kFraction, kMaxSpeedY = 6 * kFraction,
		kCenterX = 160, kCenterY = 100, kKeySpeed = 16, kFarthest = 128, kPackers = 20, kMaxDamage = 60,
		kVarShotDelay = 2306,

		// Fields of the packers and shots. The position is in the world, not on the screen
		kNear = Object::kDepth,		// From 0 at the horizon to 128
		kShape = 12, kWorldX = 26, kCounter = 28, kWorldY = 34, kTurn = 36, kWait = 42, kPushes = 44,

		// Memory of the scene. The first ones have a fraction of 16 bits
		kSpeedX = 0x78094, kSpeedY = 0x78098, kX = 0x7809c, kY = 0x780a0, kPackerSlots = 0x780a8, kSlotCount = 8,
		kActive = 0x780c8, kLeft = 0x780ca, kDamage = 0x780cc,
		kShapes = 0x78c6a, kShapeSize = 16,

		// Objects
		kDefPacker = 0x78ba6, kDefShot = 0x78bc8, kDefHit = 0x78bea, kDefPackerShot = 0x78c0c, kDefSmoke = 0x78c2e,
		kCarFrame = 113, kFrameCount = 126, kPackerShotFrame = 206, kHitFrame = 198,

		// Routines
		kShowText = 0x7817a, kSpawnPacker = 0x78570,
		kCarFalls = 0x78376, kCarLeaves = 0x783a8,
		kComes = 0x786c4, kPushed = 0x786f0, kFlies = 0x786fe, kTurnsBack = 0x78750, kAttacks = 0x78782,
		kThrownOff = 0x789a0, kFallsDown = 0x789e0, kHitFades = 0x78b44,

		kRoadTextColor = 17	// The usual one is brown here
	};

	ByteArray _sky, _road;
	int _roadFrame;
	Object *_car;

	int16 word(uint32 address) const { return (int16)_vm->readWord(address); }
	int32 number(uint32 address) const { return (int32)_vm->readLong(address); }
	void addWord(uint32 address, int value) { _vm->writeWord(address, word(address) + value); }
	void addNumber(uint32 address, int value) { _vm->writeLong(address, number(address) + value); }
	static void add(Object &obj, int field, int value) { obj.set(field, obj.get(field) + value); }
	int numberOf(const Object &obj) const { return (int)(&obj - &_vm->_objects.hero()); }

	void unpackLines(const byte *data, int lines, byte *dst) const {
		const int planeSize = lines * kLinePlane;
		for (int i = 0; i < lines * kScreenWidth; ++i) {
			byte color = 0;
			for (int p = 0; p < 6; ++p)
				color |= ((data[p * planeSize + (i >> 3)] >> (7 - (i & 7))) & 1) << p;
			dst[i] = color;
		}
	}

	/** The DOS version has one more picture, and its road is narrower */
	void loadDosPictures() {
		enum { kFirstLine = 83 };
		const int lines = kFirstLine - kSkyLines;
		_sky = ByteArray(_vm->_background._pixels, kSkyLines * kScreenWidth);
		for (int i = 0; i < kRoadFrames; ++i) {
			_road.push_back(ByteArray(_vm->_background._pixels + kSkyLines * kScreenWidth, kRoadLines * kScreenWidth));
			Common::Array<Frame> halves;
			_vm->_dosGraphics.loadPictures(Common::String::format("SC22%d.MCB", i + 1), halves);
			byte *const picture = &_road[i * kRoadLines * kScreenWidth];
			int left = 0;
			for (uint half = 0; half < halves.size(); ++half) {
				for (uint p = 0; p < halves[half].pixels.size(); ++p) {
					const int x = left + p % halves[half].width, y = lines + p / halves[half].width;
					if (x < kScreenWidth && y < kRoadLines)
						picture[y * kScreenWidth + x] = halves[half].pixels[p];
				}
				left += halves[half].width;
			}
		}
	}

	void loadPictures() {
		const ByteArray &file = _vm->_scene.file();
		const ByteArray sky = unpackRNC(file, _vm->_scene.filePos(kSkyPicture));
		const uint32 road = _vm->_scene.filePos(kRoadPictures), roadSize = kRoadLines * kLinePlane * 6;
		if (sky.size() < kSkyLines * kLinePlane * 6 || file.size() < road + roadSize * kRoadFrames) {
			warning("The chase has no pictures");
			return;
		}
		_sky.resize(kSkyLines * kScreenWidth);
		unpackLines(&sky[0], kSkyLines, &_sky[0]);
		_road.resize(kRoadLines * kScreenWidth * kRoadFrames);
		for (int i = 0; i < kRoadFrames; ++i)
			unpackLines(&file[road + i * roadSize], kRoadLines, &_road[i * kRoadLines * kScreenWidth]);
	}

	// The car

	/** Half the speed. The division of the original fails for more than a pixel, and leaves the fraction */
	void brake(uint32 address) {
		const int32 speed = number(address), half = speed / 2;
		_vm->writeLong(address, half >= -0x8000 && half <= 0x7fff ? half : (int32)(int16)(speed & 0xffff));
	}

	void showCar(Object &car) {
		const int height = MIN<int>((uint16)word(kY) >> 5, 2);
		car.set(Object::kFrame, kCarFrame + height * 5 + word(kSpeedX) / 6);
	}

	void spawnSmoke(const Object &car) {
		_vm->_objects.spawn(kDefSmoke, car.get(Object::kX) + 16, car.get(Object::kY) + 4);
	}

	void updateCar(Object &car) {
		_car = &car;
		addNumber(kX, number(kSpeedX));
		addNumber(kY, number(kSpeedY));
		const int x = word(kX), y = word(kY);
		if (x < -16 || x >= 288)
			brake(kSpeedX);
		if (y < 0 || y >= 104)
			brake(kSpeedY);
		_vm->writeWord(kX, CLIP<int>(x, -16, 288));
		_vm->writeWord(kY, CLIP<int>(y, 0, 104));
		car.set(Object::kX, word(kX));
		car.set(Object::kY, word(kY) + kSkyLines);

		Common::Point move = _vm->mouseMovement(Common::Point(kCenterX, kCenterY));
		move.x += kKeySpeed * (_vm->keyDown(UniverseEngine::kKeyRight) - _vm->keyDown(UniverseEngine::kKeyLeft));
		move.y += kKeySpeed * (_vm->keyDown(UniverseEngine::kKeyDown) - _vm->keyDown(UniverseEngine::kKeyUp));
		_vm->writeLong(kSpeedX, CLIP<int>(number(kSpeedX) + move.x * 0x2000, -kMaxSpeedX, kMaxSpeedX));
		_vm->writeLong(kSpeedY, CLIP<int>(number(kSpeedY) + move.y * 0x1000, -kMaxSpeedY, kMaxSpeedY));

		shoot(car);
		showCar(car);

		// More and more packers come at the same time
		const int left = word(kLeft);
		if (!_vm->getVarLong(kVarDelayedCall) && left >= 0 && ((kPackers - left) >> 2) + 1 > word(kActive)) {
			_vm->setVar(kVarDelay, _vm->getRandomNumber(15));
			_vm->setVarLong(kVarDelayedCall, kSpawnPacker);
		}

		pushPackers(car);
		showDamage(car);
		if (!word(kActive) && word(kLeft) <= 0)
			car.setLong(Object::kUpdate, kCarLeaves);
	}

	void shoot(const Object &car) {
		enum { kDelay = 5 };
		const int delay = _vm->getVar(kVarShotDelay);
		if (delay) {
			_vm->setVar(kVarShotDelay, delay - 1);
			return;
		}
		if (!_vm->leftButtonDown())
			return;
		for (int i = 0; i < 2; ++i) {
			Object *shot = _vm->_objects.spawn(kDefShot, car.get(Object::kX) + i * 32, car.get(Object::kY) + 12);
			if (!shot)
				continue;
			shot->set(kWorldX, shot->get(Object::kX));
			shot->set(kWorldY, shot->get(Object::kY));
			shot->set(kNear, kFarthest);
		}
		_vm->setVar(kVarShotDelay, kDelay);
	}

	/** The car touches a packer: the faster one pushes the other */
	void pushPackers(const Object &car) {
		const int x = car.get(Object::kX) + 4, y = car.get(Object::kY);
		for (int i = 0; i < kSlotCount; ++i) {
			const int num = number(kPackerSlots + i * 4);
			Object *packer = num ? _vm->_objects.get(num) : nullptr;
			if (!packer || packer->getLong(Object::kUpdate) != kFlies)
				continue;
			const int packerX = packer->get(Object::kX), packerY = packer->get(Object::kY);
			if (packerX > x + 40 || packerX + 20 < x || packerY > y + 20 || packerY + 28 < y)
				continue;

			_vm->writeLong(kSpeedY, 0);
			const int carSpeed = word(kSpeedX), speed = packer->get(Object::kSpeedX);
			if (ABS(speed) <= ABS(carSpeed)) {
				addNumber(kSpeedX, -(carSpeed / 2) * kFraction);
				packer->set(Object::kSpeedX, speed + carSpeed * 2);
				add(*packer, kPushes, 1);
			} else {
				addWord(kSpeedX, speed);
				packer->set(Object::kSpeedX, -(speed - speed / 2));
				addWord(kDamage, 1);
			}
			add(*packer, kWorldX, packer->get(Object::kSpeedX));
			addWord(kX, word(kSpeedX));
			packer->setLong(Object::kUpdate, kPushed);
			packer->set(kWait, 3);
			return;
		}
	}

	void showDamage(Object &car) {
		const int damage = word(kDamage);
		if (!damage)
			return;
		if (damage >= kMaxDamage) {
			car.setLong(Object::kUpdate, kCarFalls);
			car.set(Object::kSpeedY, 1);
			return;
		}
		if (!(_vm->getRandomNumber(0xffff) & _vm->readWord(0x78d16 + damage / 15 * 2)))
			spawnSmoke(car);
	}

	void dropCar(Object &car) {
		spawnSmoke(car);
		car.set(kWorldX, (car.get(kWorldX) + 1) & 3);
		if (!car.get(kWorldX))
			add(car, Object::kSpeedY, 1);
		if (car.get(Object::kY) > 220)
			_vm->gameOver(0x8001, 0x78c4c, 42, 74);
	}

	/** Back to the middle, then fly away */
	void leave(Object &car) {
		bool moves = false;
		const int x = car.get(Object::kX) & ~3, y = car.get(Object::kY) & ~3;
		if (x != 136) {
			const int step = x < 136 ? 4 : -4;
			add(car, Object::kX, step);
			_vm->writeWord(kSpeedX, step);
			moves = true;
		}
		if (y != 144) {
			const int step = y < 144 ? 4 : -4;
			add(car, Object::kY, step);
			addWord(kY, step);
			moves = true;
		}
		if (!moves) {
			car.setLong(Object::kUpdate, 0);
			car.setLong(Object::kScript, 0x78d4a);
			car.setLong(Object::kScriptTimer, 0);
			car.setLong(Object::kPathX, 0x78d72);
			car.setLong(Object::kPathXRepeat, 0);
			car.setLong(Object::kPathY, 0x78da2);
			car.setLong(Object::kPathYRepeat, 0);
		}
		showCar(car);
	}

	// The packers

	/** The place on the screen */
	void project(Object &obj) {
		const uint32 shape = obj.getLong(kShape);
		const int halfWidth = _vm->readWord(shape + 2) / 2, halfHeight = _vm->readWord(shape + 6) / 2;
		const int distance = (kFarthest - obj.get(kNear)) * 16 + 256;
		if (!distance)
			return;
		obj.set(Object::kX, (obj.get(kWorldX) - 160 + halfWidth) * 256 / distance + 170 - halfWidth);
		obj.set(Object::kY, (obj.get(kWorldY) - 160 + halfHeight) * 256 / distance + 160 - halfHeight);
	}

	void showPacker(Object &packer) {
		packer.setLong(kShape, kShapes + (packer.get(kNear) >> 4) * kShapeSize);
		packer.set(Object::kFrame, (((kFarthest - packer.get(kNear)) >> 1) & ~7) + packer.get(kTurn) + kFrameCount);
		project(packer);
	}

	void spawnPacker() {
		Object *packer = _vm->_objects.spawn(kDefPacker, 0, 0);
		if (!packer)
			return;
		for (int i = 0; i < kSlotCount; ++i) {
			if (!number(kPackerSlots + i * 4)) {
				_vm->writeLong(kPackerSlots + i * 4, numberOf(*packer));
				break;
			}
		}
		packer->set(kWorldX, kCenterX + randomDistance(127));
		packer->set(kWorldY, 112 + randomDistance(31));
		packer->set(kNear, 1);
		packer->set(kTurn, 4);
		come(*packer);
		packer->set(Object::kFlags, packer->get(Object::kFlags) | Object::kHidden);
		addWord(kActive, 1);
	}

	int randomDistance(int mask) const {
		const int value = _vm->getRandomNumber(0xffff);
		return value & 0x100 ? -(value & mask) : value & mask;
	}

	void removePacker(Object &packer, bool beaten) {
		const int num = numberOf(packer);
		packer.set(Object::kFrame, -1);
		addWord(kActive, -1);
		if (beaten)
			addWord(kLeft, -1);
		for (int i = 0; i < kSlotCount; ++i) {
			if (number(kPackerSlots + i * 4) == num) {
				_vm->writeLong(kPackerSlots + i * 4, 0);
				break;
			}
		}
	}

	void come(Object &packer) {
		packer.set(Object::kFlags, packer.get(Object::kFlags) & ~Object::kHidden);
		showPacker(packer);
		// The last ones turn around and shoot
		if (word(kLeft) <= 10 && packer.get(kNear) == 31 && !_vm->getRandomNumber(1))
			packer.setLong(Object::kUpdate, kTurnsBack);
		add(packer, kNear, 2);
		if (packer.get(kNear) >= kFarthest - 1)
			packer.setLong(Object::kUpdate, kFlies);
	}

	/** Next to the car. The packer tries to push it */
	void fly(Object &packer) {
		showPacker(packer);
		if (_car) {
			const int carY = _car->get(Object::kY) >> 2, y = packer.get(Object::kY) >> 2;
			add(packer, kWorldY, y < carY ? 2 : y > carY ? -2 : 0);
		}
		if (packer.get(kPushes) >= 4) {
			packer.set(kPushes, packer.get(Object::kSpeedX) < 0 ? -1 : 1);
			packer.setLong(Object::kUpdate, kThrownOff);
		}
		packer.set(Object::kSpeedX, CLIP<int>(packer.get(Object::kSpeedX), -16, 16));

		packer.set(kCounter, (packer.get(kCounter) + 1) & 3);
		if (!packer.get(kCounter)) {
			const bool isRight = packer.get(Object::kX) >= word(kX);
			add(packer, Object::kSpeedX, isRight ? -1 : 1);
			if (packer.get(kTurn) != (isRight ? 1 : 7))
				packer.set(kTurn, (packer.get(kTurn) + (isRight ? -1 : 1)) & 7);
		}

		const int speed = packer.get(Object::kSpeedX);
		add(packer, kWorldX, speed);
		if (speed < 0 ? packer.get(Object::kX) < 0 : packer.get(Object::kX) + 20 >= kScreenWidth)
			packer.set(Object::kSpeedX, -(speed - speed / 4));
	}

	void turnBack(Object &packer) {
		showPacker(packer);
		add(packer, kNear, 2);
		packer.set(kWait, (packer.get(kWait) + 1) & 1);
		if (packer.get(kWait))
			return;
		packer.set(kTurn, (packer.get(kTurn) - 1) & 7);
		if (!packer.get(kTurn))
			packer.setLong(Object::kUpdate, kAttacks);
	}

	void attack(Object &packer) {
		showPacker(packer);
		add(packer, kNear, 2);
		if (packer.get(kNear) > kFarthest) {
			removePacker(packer, false);
			return;
		}
		packer.set(kPushes, (packer.get(kPushes) + 1) & 3);
		if (packer.get(kPushes))
			return;
		Object *shot = _vm->_objects.spawn(kDefPackerShot, packer.get(Object::kX), packer.get(Object::kY));
		if (!shot)
			return;
		shot->set(kWorldX, packer.get(kWorldX));
		shot->set(kWorldY, packer.get(kWorldY));
		shot->set(kNear, packer.get(kNear));
		updatePackerShot(*shot);
	}

	void updatePackerShot(Object &shot) {
		add(shot, kNear, 8);
		if (shot.get(kNear) > kFarthest) {
			shot.set(Object::kFrame, -1);
			return;
		}
		shot.set(Object::kFrame, ((~shot.get(kNear) & 127) >> 4) + kPackerShotFrame);
		project(shot);

		if (shot.get(kNear) < 112 || !_car)
			return;
		const int x = shot.get(Object::kX), y = shot.get(Object::kY), carX = _car->get(Object::kX), carY = _car->get(Object::kY);
		if (x + 16 < carX + 4 || x > carX + 44 || y + 16 < carY || y > carY + 20)
			return;
		addNumber(kSpeedX, x + 8 < carX + 24 ? 8 * kFraction : -8 * kFraction);
		shot.setLong(Object::kUpdate, kHitFades);
		add(shot, kNear, -8);
		addWord(kDamage, 1);
		fadeHit(shot);
	}

	void throwOff(Object &packer) {
		showPacker(packer);
		add(packer, kWorldX, packer.get(Object::kSpeedX));
		packer.set(kTurn, (packer.get(kTurn) + packer.get(kPushes)) & 7);
		add(packer, kWorldY, 6);
		if (packer.get(Object::kY) > kScreenHeight || packer.get(Object::kX) < -32 || packer.get(Object::kX) > 352)
			removePacker(packer, true);
	}

	void fallDown(Object &packer) {
		showPacker(packer);
		packer.set(kCounter, (packer.get(kCounter) + 1) & 1);
		if (!packer.get(kCounter))
			packer.set(kTurn, (packer.get(kTurn) + 1) & 7);
		add(packer, kWorldY, 8);
		add(packer, kNear, 2);
		if (packer.get(kNear) >= kFarthest)
			removePacker(packer, true);
	}

	// The shots of the car

	void updateShot(Object &shot) {
		add(shot, kNear, -8);
		project(shot);
		const int x = shot.get(kWorldX), y = shot.get(kWorldY);
		for (int i = 0; i < kSlotCount; ++i) {
			const int num = number(kPackerSlots + i * 4);
			Object *packer = num ? _vm->_objects.get(num) : nullptr;
			if (!packer || packer->get(kNear) >= kFarthest - 1 || packer->get(kNear) >> 3 != shot.get(kNear) >> 3)
				continue;
			const int packerX = packer->get(kWorldX), packerY = packer->get(kWorldY);
			if (x + 16 < packerX || x > packerX + 32 || y + 16 < packerY || y > packerY + 32)
				continue;
			hit(*packer);
			shot.set(Object::kFrame, -1);
			return;
		}
	}

	void hit(Object &packer) {
		enum { kHits = 3 };
		Object *flash = _vm->_objects.spawn(kDefHit, packer.get(kWorldX), packer.get(kWorldY));
		if (flash) {
			flash->set(kWorldX, flash->get(Object::kX));
			flash->set(kWorldY, flash->get(Object::kY));
			flash->set(kNear, packer.get(kNear) + 8);
		}
		add(packer, kCounter, 1);
		if (packer.get(kCounter) >= kHits) {
			packer.setLong(Object::kUpdate, kFallsDown);
			packer.set(kCounter, 0);
		}
	}

	void fadeHit(Object &flash) {
		flash.setByte(Object::kFlags, Object::kLeavesTrail >> 8);
		project(flash);
		add(flash, kNear, 8);
		const int distance = kFarthest - flash.get(kNear);
		flash.set(Object::kFrame, distance < 0 ? -1 : MIN(distance >> 4, 7) + kHitFrame);
	}

	void enter() {
		_vm->_objects.hero().setLong(Object::kUpdate, 0);
		_vm->setVarByte(kVarCursorHidden, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarLong(kVarObjectList, 0x78d0a);
		_vm->_objects.spawnSceneObjects();
		_vm->setVar(kVarShotDelay, 0);
		_vm->mouseMovement(Common::Point(kCenterX, kCenterY));
		_vm->writeWord(kLeft, kPackers);
		_vm->setVar(kVarDelay, 3);
		_vm->setVarLong(kVarDelayedCall, kShowText);
	}

public:
	Scene22(UniverseEngine *vm) : SceneLogic(vm), _roadFrame(0), _car(nullptr) {
		if (!_vm->isDOS())
			loadPictures();
	}

	bool isSlow() const override { return true; }

	void drawBehindObjects() override {
		if (_road.empty() && _vm->isDOS())
			loadDosPictures();
		if (_road.empty())
			return;
		_roadFrame = (_roadFrame + 1) % kRoadFrames;
		byte *pixels = _vm->_background._pixels;
		memcpy(pixels, &_sky[0], _sky.size());
		memcpy(pixels + _sky.size(), &_road[_roadFrame * kRoadLines * kScreenWidth], kRoadLines * kScreenWidth);
		memcpy(_vm->stage(), pixels, kScreenWidth * kScreenHeight);
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780ce:
			enter();
			return true;
		case kShowText:
			_vm->_interface.showText(0x8000, -1, kRoadTextColor);
			_vm->mouseMovement(Common::Point(kCenterX, kCenterY));
			return true;

		// The car
		case 0x7823e:
			updateCar(*obj);
			return true;
		case kCarFalls:
			dropCar(*obj);
			return true;
		case kCarLeaves:
			leave(*obj);
			return true;
		case 0x78b74:
			_vm->changeScene(16, 10);
			return true;

		// The packers
		case kSpawnPacker:
			spawnPacker();
			return true;
		case kComes:
			come(*obj);
			return true;
		case kPushed:
			obj->set(kWait, obj->get(kWait) - 1);
			if (obj->get(kWait) < 0)
				obj->setLong(Object::kUpdate, kFlies);
			fly(*obj);
			return true;
		case kFlies:
			fly(*obj);
			return true;
		case kTurnsBack:
			turnBack(*obj);
			return true;
		case kAttacks:
			attack(*obj);
			return true;
		case kThrownOff:
			throwOff(*obj);
			return true;
		case kFallsDown:
			fallDown(*obj);
			return true;

		// Shots
		case 0x78a74:
			updateShot(*obj);
			return true;
		case 0x787ee:
			updatePackerShot(*obj);
			return true;
		case kHitFades:
			fadeHit(*obj);
			return true;
		default:
			return false;
		}
	}
};

/** The bridge over the monorail, where Boris can jump on a train */
class Scene23 : public SceneLogic {
private:
	enum {
		kFlagRobot = 78,
		kVarCarAtBridge = 2306,		// Set by the script of a car for a moment

		// Fields of the object that sends the trains
		kFrames = Object::kPathXRepeat, kCarsLeft = Object::kPathXPos, kPause = Object::kPathYRepeat,

		// Memory of the scene
		kIsJumping = 0x7809e, kTrainSpots = 0x7839a,

		kThought = 0x78100, kWaitForCar = 0x781e2
	};

	/** There are three hotspots for the train, which are only the track when there is none */
	void describeTrain(bool isThere) {
		enum { kSpotCount = 3, kSpotSize = 22, kLook = 8, kName = 10 };
		for (int i = 0; i < kSpotCount; ++i) {
			_vm->writeWord(kTrainSpots + i * kSpotSize + kLook, isThere ? 0x8001 : 0x800a);
			_vm->writeWord(kTrainSpots + i * kSpotSize + kName, isThere ? 0x8002 : 0x800b);
		}
	}

	void enter() {
		enum { kSpotCount = 3, kSpotSize = 22, kVerbs = 18 };
		_vm->setVarByte(47, 0xff);
		_vm->setVar(kVarDelay, 24);
		_vm->setVarLong(kVarDelayedCall, kThought);
		if (_vm->testFlag(kFlagRobot))
			return;
		// Boris has no reason to jump yet
		describeTrain(false);
		for (int i = 0; i < kSpotCount; ++i)
			_vm->writeByte(kTrainSpots + i * kSpotSize + kVerbs, 0);
	}

	/** Trains have at least 16 cars, with a random pause between them */
	void sendTrain(Object &obj) {
		obj.set(kFrames, (obj.get(kFrames) + 1) & 7);
		if (obj.get(kFrames))
			return;

		if (!_vm->readByte(kIsJumping) && obj.get(kCarsLeft) < 0) {
			obj.set(kPause, obj.get(kPause) - 1);
			bool pause = obj.get(kPause) >= 0;
			if (!pause) {
				obj.set(kPause, 0);
				if (!_vm->getRandomNumber(7)) {
					obj.set(kPause, _vm->getRandomNumber(31));
					obj.set(kCarsLeft, 16);
					pause = true;
				}
			}
			if (pause) {
				describeTrain(false);
				return;
			}
		}

		obj.set(kCarsLeft, obj.get(kCarsLeft) - 1);
		// No train comes while Boris is on the bridge without being in a hurry
		if (!_vm->testFlag(kFlagRobot) && _vm->getVar(kVarHeroScreenX) >= 160 && _vm->getVar(kVarHeroScreenY) > 64) {
			describeTrain(false);
			return;
		}
		_vm->_objects.spawn(0x7829a, 96, 135);
		describeTrain(true);
	}

public:
	Scene23(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780ba:
			enter();
			return true;
		case kThought:
			_vm->queueSpeech(88, 0x784a4);
			return true;
		case 0x78112:
			sendTrain(*obj);
			return true;
		case 0x78220: {
			Object *last = _vm->_objects.lastSpawned();
			if (last)
				last->set(Object::kDepth, last->get(Object::kY) - 4);
			return true;
		}
		case 0x781d2:
			_vm->changeScene(18, 1);
			return true;
		case kWaitForCar:
			if (_vm->getVar(kVarCarAtBridge)) {
				_vm->writeByte(kIsJumping, 0xff);
				_vm->_interface.runAction(1);
			} else {
				_vm->setVar(kVarDelay, 0);
				_vm->setVarLong(kVarDelayedCall, kWaitForCar);
			}
			return true;
		case 0x78208:
			_vm->changeScene(24, 0);
			return true;
		default:
			return false;
		}
	}
};

/** The roof of a spaceport, where Boris has to leave the train in time */
class Scene24 : public SceneLogic {
private:
	enum {
		kFlagOnRoof = 89,
		kDroid = 0xe7f4,
		kFrameRiding = 111, kFrameDoor = 160,
		kPreviousCar = Object::kPathXRepeat,	// Number of an object, trains have no paths there

		// Memory of the scene
		kCarCount = 0x780c0, kHeroNextX = 0x780bc, kHeroNextY = 0x780be, kLastCar = 0x780c6,
		kJumpArea = 0x78c96, kCarShapes = 0x78528, kCarLeavesPicture = 0x7855a
	};

	TurningStars _stars;

	int numberOf(const Object &obj) const { return (int)(&obj - &_vm->_objects.hero()); }

	void spawnList(uint32 list) {
		_vm->setVarLong(kVarObjectList, list);
		_vm->_objects.spawnSceneObjects();
		_vm->setVarLong(kVarObjectList, 0);
	}

	/** Boris sits on the train, which moves him */
	void ride() {
		_vm->setVarByte(kVarHeroOrder, 0xff);
		_vm->setVarByte(kVarHeroCarried, 0xff);
		_vm->_objects.hero().setLong(Object::kUpdate, 0);
	}

	/** While the train stands he can jump from everywhere */
	void allowJump(bool isAllowed) {
		_vm->writeLong(kJumpArea, isAllowed ? 0xffffffff : 0);
		_vm->writeLong(kJumpArea + 4, isAllowed ? 0xffffffff : 0x00010001);
	}

	void updateTrain(Object &train) {
		enum { kCars = 4 };
		// The first car pulls the others
		if (!train.getByte(Object::kFlags)) {
			const int count = (int16)_vm->readWord(kCarCount) + 1;
			_vm->writeWord(kCarCount, count);
			if (count <= kCars) {
				Object *car = _vm->_objects.spawn(0x78622, -32, 77);
				if (car) {
					const uint32 last = _vm->readLong(kLastCar);
					car->setLong(kPreviousCar, last ? last : (uint32)numberOf(train));
					_vm->writeLong(kLastCar, numberOf(*car));
				}
			}
		}

		Object &hero = _vm->_objects.hero();
		hero.setByte(Object::kFlags, train.getByte(Object::kFlags));
		hero.set(Object::kX, (int16)_vm->readWord(kHeroNextX));
		hero.set(Object::kY, (int16)_vm->readWord(kHeroNextY));
		_vm->writeWord(kHeroNextX, train.get(Object::kX) + 20);
		_vm->writeWord(kHeroNextY, train.get(Object::kY) - 14);
		hero.set(Object::kFrame, kFrameRiding);
	}

	/** A car follows the one before it. Its picture depends on the place */
	void updateCar(Object &car) {
		enum { kShapeCount = 6, kShapeSize = 10 };
		uint32 shape = kCarLeavesPicture;
		const int x = car.get(Object::kX);
		if (x >= 0) {
			shape = kCarShapes;
			for (int i = 0; x < (int16)_vm->readWord(shape); ++i) {
				if (i == kShapeCount - 1)
					return;
				shape += kShapeSize;
			}
		}
		const Object *previous = _vm->_objects.get(car.getLong(kPreviousCar));
		if (!previous)
			return;
		car.set(Object::kFrame, _vm->readWord(shape + 2));
		car.set(Object::kX, previous->get(Object::kX) - (int16)_vm->readWord(shape + 4));
		car.set(Object::kY, previous->get(Object::kY) + (int16)_vm->readWord(shape + 6));
		car.setByte(Object::kFlags, _vm->readByte(shape + 9));
	}

	Object *findTrain() {
		for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
			Object *obj = _vm->_objects.get(i);
			if (obj->active() && obj->getLong(Object::kUpdate) == 0x78386)
				return obj;
		}
		return nullptr;
	}

public:
	Scene24(UniverseEngine *vm) : SceneLogic(vm), _stars(vm, TurningStars::kRoof) {}

	void drawBehindObjects() override { _stars.draw(); }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x7813a:
			_vm->setVarByte(kVarWalkStraight, 0xff);
			spawnList(0x78b74);
			_vm->setVar(kVarHeroX, 128);
			_vm->setVar(kVarHeroY, 100);
			_vm->setVar(kVarHeroDepth, 32);
			ride();
			_vm->_objects.hero().setByte(Object::kFlags, Object::kHidden >> 8);
			return true;
		case 0x780d8:
		case 0x780e8:
			if (address == 0x780e8 || !_vm->testFlag(kFlagOnRoof)) {
				// The train stands already
				spawnList(0x78bd2);
				_vm->writeWord(kCarCount, 4);
				_vm->setVarByte(kVarWalkStraight, 0xff);
				ride();
				allowJump(true);
				return true;
			}
			// fall through
		case 0x781c0:
			_vm->setVarByte(kVarWalkStraight, 0xff);
			spawnList(0x78ba8);
			return true;

		// The train
		case 0x78386:
			updateTrain(*obj);
			return true;
		case 0x78404:
			updateCar(*obj);
			return true;
		case 0x78478:
			allowJump(true);
			_vm->_interface.heroSay(0x8019);
			return true;
		case 0x78494:
			allowJump(false);
			return true;
		case 0x7850c:
			// It goes through a low arch
			if (obj->getLong(Object::kUpdate))
				_vm->gameOver(0x801c, 0x78640, 36, 72);
			return true;

		// The jump
		case 0x7844c: {
			Object *train = findTrain();
			if (train)
				train->setLong(Object::kUpdate, 0);
			_vm->setFlag(kFlagOnRoof);
			_vm->setVar(kVarHeroX, 168);
			_vm->setVar(kVarHeroY, 49);
			return true;
		}
		case 0x784a4: {
			Object &hero = _vm->_objects.hero();
			hero.set(Object::kX, _vm->getVar(kVarHeroX));
			hero.set(Object::kY, _vm->getVar(kVarHeroY));
			_vm->_interface.heroSay(0x801a);
			return true;
		}

		// The droid opens the door
		case 0x784c4: {
			Object *door = _vm->_objects.findByFrame(kFrameDoor);
			if (door) {
				door->setLong(Object::kScript, 0x78b4e);
				door->setLong(Object::kScriptTimer, 0);
			}
			_vm->_interface.dropItem(kDroid);
			return true;
		}
		case 0x784ee:
			_vm->_interface.heroSay(0x801b);
			_vm->changeScene(25, 0);
			return true;
		default:
			return false;
		}
	}
};

/** The departure lounge of the space port. The droid opens the door for Boris, and breaks */
class Scene25 : public SceneLogic {
private:
	enum {
		kFlagHasTicket = 90, kTicket = 0xe934, kPageSoldOut = 64,
		kEntryDoorFrame = 111, kExitDoorFrame = 112, kDoorFrames = 16,
		kDefDuct = 0x78284, kDefDroid = 0x78262, kDefBrokenDroid = 0x782fc,
		// Later calls
		kOpenDuct = 0x780fa, kDroidComes = 0x7811e, kHeroComes = 0x7815c, kHeroLeaves = 0x781a4
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void openDoor(int frame, uint32 path, uint32 next) {
		Object *door = _vm->_objects.findByFrame(frame);
		if (door) {
			door->setLong(Object::kPathX, path);
			door->setLong(Object::kPathXRepeat, 0);
		}
		callLater(kDoorFrames, next);
	}

public:
	Scene25(UniverseEngine *vm) : SceneLogic(vm) {}

	void restore() override {
		// He could not move here in earlier versions
		_vm->setVarByte(kVarHeroLocked, 0);
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780b0: {
			_vm->_objects.spawn(kDefDuct, 204, 129);
			Object *droid = _vm->_objects.spawn(kDefBrokenDroid, 180, 125);
			if (droid)
				droid->setLong(Object::kScript, 0);
			return true;
		}
		case 0x780e2:
			callLater(25, kOpenDuct);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarOnWaypoints, 0xff);
			return true;
		case kOpenDuct:
			_vm->_objects.spawn(kDefDuct, 204, 129);
			callLater(5, kDroidComes);
			return true;
		case kDroidComes:
			_vm->_objects.spawn(kDefDroid, 208, 125);
			return true;
		case 0x78134:
			openDoor(kEntryDoorFrame, 0x783d2, kHeroComes);
			return true;
		case kHeroComes:
			_vm->_interface.runAction(0);
			return true;

		case 0x78168:
			openDoor(kExitDoorFrame, 0x7845e, kHeroLeaves);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case kHeroLeaves:
			_vm->_interface.runAction(4);
			return true;
		case 0x781b0:
			_vm->changeScene(21, 0);
			return true;

		// The terminals sell one ticket
		case 0x780aa:
		case 0x781be:
			if (_vm->testFlag(kFlagHasTicket)) {
				_vm->_terminal.showPage(kPageSoldOut);
			} else {
				_vm->setFlag(kFlagHasTicket);
				_vm->_interface.addItem(kTicket, _vm->readLong(kTicket - 4));
			}
			return true;
		default:
			return false;
		}
	}
};

/** Stars that come from one side, as they are seen from the liner */
class LinerStars {
public:
	enum Place {
		kWindow,	// They pass the windows
		kPortals,	// The openings of the launch bay
		kOutside,	// The liner itself is seen
		kFleet		// They fall behind the flagship
	};

private:
	enum { kMaxCount = 100, kColor = 24 };
	UniverseEngine *_vm;
	const Place _place;
	int _x[kMaxCount], _y[kMaxCount], _z[kMaxCount];

	int count() const { return _place >= kOutside ? (int)kMaxCount : 50; }

public:
	LinerStars(UniverseEngine *vm, Place place = kWindow) : _vm(vm), _place(place) {
		for (int i = 0; i < count(); ++i) {
			_x[i] = (_vm->getRandomNumber(0xffff) + 64) & 511;
			if (place == kPortals || place == kOutside)
				_x[i] = -_x[i];
			_y[i] = _vm->getRandomNumber(place >= kOutside ? 255 : 63);
			if (!_y[i])
				_y[i] = 16;
			if (_vm->getRandomNumber(1))
				_y[i] = -_y[i];
			_z[i] = _vm->getRandomNumber(255);
		}
	}

	/** The stars go away if the step is negative */
	void draw(int step) {
		static const struct {
			int x, y, top, bottom;
		} kViews[] = { { 80, 80, 0, 120 }, { 288, 140, 60, 180 }, { 336, 100, 0, kScreenHeight }, { -160, 100, 0, 188 } };
		const int originX = kViews[_place].x, originY = kViews[_place].y;
		const int top = kViews[_place].top, bottom = kViews[_place].bottom;
		for (int i = 0; i < count(); ++i) {
			const int distance = _z[i] + 32;
			const int x = originX + _x[i] * 64 / distance, y = originY + _y[i] * 64 / distance;
			_z[i] -= step;
			if (_z[i] < 0 || _z[i] > 255) {
				_z[i] &= 255;
				if (!_z[i])
					_z[i] = step > 0 ? 255 : 1;
			}
			// The original also draws into the margin on the right of the screen
			if (x < 0 || x >= kScreenWidth || y < top || y >= bottom)
				continue;
			const int pos = y * kScreenWidth + x;
			if (!_vm->_background._farMask[pos])
				_vm->drawStar(pos, kColor);
		}
	}
};

/** The lounge of the liner. A lift leads to the other decks */
class Scene40 : public SceneLogic {
private:
	enum {
		kDoorFrame = 112, kStarSpeed = 3,
		kVarFloor = 1722, kThisFloor = 4, kFloorCount = 6,

		// Memory of the scene
		kChosenFloor = 0x780a0,
		kFloors = 0x78342,	// Entrance and scene for each floor

		// Later calls
		kUsePanel = 0x78290, kEnterLift = 0x782ec
	};
	LinerStars _stars;

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	Object *startDoor(uint32 script) {
		Object *door = _vm->_objects.findByFrame(kDoorFrame);
		if (door) {
			door->setLong(Object::kScript, script);
			door->setLong(Object::kScriptTimer, 0);
		}
		return door;
	}

public:
	Scene40(UniverseEngine *vm) : SceneLogic(vm), _stars(vm) {}

	void drawBehindObjects() override { _stars.draw(kStarSpeed); }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780a8: {	// The door closes behind Boris
			Object *door = startDoor(0x78504);
			if (door)
				door->set(Object::kFrame, kDoorFrame + 3);
			_vm->setVar(kVarFloor, kThisFloor);
			return true;
		}
		case 0x780e6:
			_vm->setVar(kVarFloor, kThisFloor);
			return true;
		case 0x7833a:
			obj->set(Object::kDepth, 200);
			return true;

		// The lift
		case 0x7827e:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(0, kUsePanel);
			return true;
		case kUsePanel:
			_vm->_interface.runAction(1);
			return true;
		case 0x780a2:	// A floor was chosen
			if (argument >= kFloorCount)
				return true;
			_vm->writeWord(kChosenFloor, argument);
			_vm->_terminal.close();
			if ((int)argument != _vm->getVar(kVarFloor))
				callLater(0, kEnterLift);
			return true;
		case kEnterLift:
			_vm->_interface.runAction(2);
			return true;
		case 0x782f8:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			startDoor(0x784e4);
			return true;
		case 0x78316: {
			const int floor = _vm->readWord(kChosenFloor);
			if (floor >= kFloorCount)
				return true;
			_vm->setVar(kVarFloor, floor);
			_vm->changeScene((int16)_vm->readWord(kFloors + floor * 4 + 2), (int16)_vm->readWord(kFloors + floor * 4));
			return true;
		}
		default:
			return false;
		}
	}
};

/**
 * The decks of the liner with the cabins. Each of the four decks is a ring of 12 screens,
 * and some of these are turned around as in a mirror.
 */
class Scene41 : public SceneLogic {
private:
	enum {
		kFlagHealerBetrayed = 124,	// The two passengers believe Boris ...
		kFlagPassengersGone = 125,	// ... and have left
		kFlagExplosion = 126, kFlagKnowsCabin = 127, kFlagCabinLeft = 129,

		kScreensOnDeck = 12, kExitSize = 20, kFloorCount = 6, kAlarmMusic = 46,
		kDeckWidth = 960, kDeckMargin = 50,
		kLeftCabinDoor = 125, kRightCabinDoor = 126, kLeftLiftDoor = 127, kRightLiftDoor = 128,
		kAssassinFrame = 129, kGunFrame = 145, kCardFrame = 140,
		kGun = 0xea84, kCard = 0xeb04,	// Records of items
		kMirrored = 240,		// Position in the list of screens

		// Variables that only the scenes on the liner use
		kVarFloor = 1722, kVarLastFloor = 1728, kVarLastScreen = 1730, kVarLastMap = 2198, kVarLastObjects = 2202,
		kVarLastScreens = 2206, kVarLastHotspots = 2210, kVarLastX = 2214,

		// Memory of the scene
		kWholePicture = 0x780e6, kChosenFloor = 0x780f0,
		kFloors = 0x78a80, kCabins = 0x78a98,
		kSpeeds = 0x78a70, kCabinActions = 0x79cf0, kDoorSigns = 0x79d50,
		kLeftConsoleX = 0x79ad6, kRightConsoleX = 0x79b00,

		// Later calls
		kAssassinSpeaks = 0x78420, kUsePanel = 0x78600, kUseLeftPanel = 0x7861a, kEnterLift = 0x7865e,
		kNobody = 0x7878e, kEnterOwnCabin = 0x787c8, kEnterCabin = 0x78838,
		kNoAnswer = 0x788a6, kNoVisit = 0x788b2, kVisit = 0x788be,

		// Updates of objects
		kSlideDoor = 0x785d8, kFly = 0x78a1e, kShake = 0x789d0
	};

	int floor() const { return _vm->getVar(kVarFloor); }

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void startScript(int frame, uint32 script) {
		Object *obj = _vm->_objects.findByFrame(frame);
		if (!obj)
			return;
		obj->setLong(Object::kScript, script);
		obj->setLong(Object::kScriptTimer, 0);
	}

	void remove(int frame) {
		Object *obj = _vm->_objects.findByFrame(frame);
		if (obj)
			obj->reset();
	}

	// The screens

	void showDeck(int deck, int screen, uint32 map, uint32 objects, uint32 screens, uint32 hotspots) {
		_vm->setVar(kVarFloor, deck);
		_vm->setVarLong(kVarScreens, screens);
		_vm->showScreen(screen, map, objects, hotspots);
	}

	/** Only the floor behind the open doors can be seen */
	void maskDoors() {
		enum { kTop = 16, kBottom = 112 };
		_vm->_objects.addShapes(_vm->_background._farMask);
		byte *mask = _vm->_background._farMask;
		for (int i = kTop * kScreenWidth; i < kBottom * kScreenWidth; ++i)
			mask[i] ^= 1;
	}

	void prepareScreen() {
		if (_vm->readByte(_vm->getVarLong(kVarScreens) + kMirrored + _vm->getVar(kVarScreen)))
			_vm->mirrorBackground(kWholePicture);

		// Boris comes out of a side corridor
		const int x = _vm->getVar(kVarHeroX);
		if (x <= -16 || x >= 380) {
			_vm->setVar(kVarHeroX, x < 0 ? 100 : 184);
			_vm->setVar(kVarHeroDepth, 24);
			_vm->setVar(112, 16);
			_vm->setVar(kVarForcedDirection, 16);
			_vm->setVar(kVarDirection, 16);
		}
		maskDoors();
		removeItems();
	}

	/** The things of the assassin are only on her deck */
	void removeItems() {
		if (floor() == 1)
			return;
		if ((int16)_vm->readWord(kCard + 6) >= 0)
			remove(kCardFrame);
		if ((int16)_vm->readWord(kGun + 6) >= 0)
			remove(kGunFrame);
	}

	void chooseMusic() {
		removeItems();
		if (_vm->testFlag(kFlagExplosion))
			_vm->setVar(kVarMusicOverride, kAlarmMusic);
	}

	void rememberPlace() {
		const int screen = _vm->getVar(kVarScreen);
		_vm->setVar(kVarLastFloor, floor());
		_vm->setVar(kVarLastScreen, screen);
		_vm->setVarLong(kVarLastMap, _vm->readLong(_vm->getVarLong(kVarScreens) + screen * kExitSize));
		_vm->setVarLong(kVarLastObjects, _vm->getVarLong(kVarObjectList));
		_vm->setVarLong(kVarLastScreens, _vm->getVarLong(kVarScreens));
		_vm->setVarLong(kVarLastHotspots, _vm->getVarLong(kVarHotspots));
		_vm->setVar(kVarLastX, _vm->getVar(kVarHeroX));
	}

	void enterCabin(int entrance) {
		rememberPlace();
		_vm->changeScene(42, entrance);
	}

	// Doors

	void closeDoor(int frame, int dx) {
		Object *door = _vm->_objects.findByFrame(frame);
		if (!door)
			return;
		door->set(Object::kX, door->get(Object::kX) - dx * 16);
		door->set(Object::kSpeedX, dx);
		door->set(Object::kPathXRepeat, 0);
		door->setLong(Object::kUpdate, kSlideDoor);
	}

	void leaveLift() {
		closeDoor(kLeftLiftDoor, 2);
		closeDoor(kRightLiftDoor, -2);
		spawnRobot(0x78c22, 100);
		spawnRobot(0x78c44, 30);
		chooseMusic();
	}

	void openCabin() {
		startScript(kLeftCabinDoor, 0x78f92);
		startScript(kRightCabinDoor, 0x78f92);
	}

	void spawnRobot(uint32 definition, int y) {
		if (!_vm->getRandomNumber(3))
			return;
		const int x = 200 + _vm->getRandomNumber(127) + _vm->getRandomNumber(3) * kDeckWidth;
		Object *robot = _vm->_objects.spawn(definition, x, y);
		if (!robot)
			return;
		const int speed = (int16)_vm->readWord(kSpeeds + _vm->getRandomNumber(7) * 2);
		robot->set(Object::kSpeedX, speed);
		if (speed)
			robot->setLong(Object::kUpdate, kFly);
	}

	/** The numbers beside a door. The console beside it is reached from the place before them */
	void spawnSigns(const Object &door, uint32 console, int side) {
		const uint32 kDefSign = 0x78b66;
		const int x = door.get(Object::kX), y = door.get(Object::kY) + 4;
		_vm->writeWord(console, x % kScreenWidth + 24);
		const int sign = _vm->readByte(kDoorSigns + floor() * kScreensOnDeck + _vm->getVar(kVarScreen)) + side;
		for (int i = 0; i < 2; ++i) {
			Object *obj = _vm->_objects.spawn(kDefSign, x - 32 + i * 92, y);
			if (obj)
				obj->set(Object::kFrame, obj->get(Object::kFrame) + sign);
		}
	}

	void chooseFloor(int num) {
		if (num < 0 || num >= kFloorCount)
			return;
		_vm->writeWord(kChosenFloor, num);
		_vm->_terminal.close();
		if (num != floor())
			callLater(0, kEnterLift);
	}

	void goToFloor(uint32 table) {
		const int num = _vm->readWord(kChosenFloor);
		if (num >= kFloorCount)
			return;
		_vm->setVar(kVarFloor, num);
		_vm->changeScene((int16)_vm->readWord(table + num * 4 + 2), (int16)_vm->readWord(table + num * 4));
	}

	// The assassin

	void startFight() {
		Object *door = _vm->_objects.findByFrame(kRightCabinDoor);
		if (door) {
			door->set(Object::kPathYRepeat, 64);
			door->setLong(Object::kUpdate, kShake);
		}
		Object *assassin = _vm->_objects.findByFrame(kAssassinFrame);
		if (assassin) {
			assassin->setLong(Object::kPathX, 0x78ce4);
			assassin->setLong(Object::kPathY, 0x78d3a);
			assassin->setLong(Object::kPathXRepeat, 0);
			assassin->setLong(Object::kPathYRepeat, 0);
			assassin->setLong(Object::kScript, 0x78cb6);
			assassin->setLong(Object::kScriptTimer, 0);
		}
		_vm->writeWord(kGun + 6, _vm->getVar(kVarSceneIndex));
		_vm->writeWord(kCard + 6, _vm->getVar(kVarSceneIndex));
	}

	void afterExplosion() {
		_vm->setFlag(kFlagExplosion);
		showDeck(1, 8, 91598, 0x798fa, 0x79380, 0x79796);
		prepareScreen();
		// The place on the screen is still the one of the last scene, but the action depends on it
		_vm->setVar(kVarHeroScreenX, _vm->getVar(kVarHeroX));
		_vm->setVar(kVarHeroScreenY, _vm->getVar(kVarHeroY));
		_vm->_interface.runAction(16);
		chooseMusic();
		Object &hero = _vm->_objects.hero();
		hero.set(Object::kFlags, hero.get(Object::kFlags) & 0xff);
		_vm->setVar(kVarHeroX, _vm->getVar(kVarHeroX) - 44);
		_vm->setVar(kVarHeroY, _vm->getVar(kVarHeroY) + 30);
		hero.set(Object::kFrame, 118);
	}

public:
	Scene41(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		// Entrances from the lift
		case 0x78190:
			showDeck(3, 1, 92086, 0x7998c, 0x79188, 0x79600);
			prepareScreen();
			leaveLift();
			return true;
		case 0x781da:
			showDeck(2, 1, 92086, 0x79910, 0x79284, 0x79600);
			prepareScreen();
			leaveLift();
			return true;
		case 0x78224:
			showDeck(1, 1, 92086, 0x79930, 0x79380, 0x797da);
			prepareScreen();
			leaveLift();
			return true;
		case 0x78262:
			showDeck(0, 1, 92086, 0x79930, 0x7947c, 0x797da);
			prepareScreen();
			leaveLift();
			return true;

		// Entrances from the cabins
		case 0x782a2:	// The assassin waits
			showDeck(1, 8, 91598, 0x798fa, 0x79380, 0x79796);
			_vm->_objects.spawn(0x78c04, 100, 76);
			prepareScreen();
			closeDoor(kLeftCabinDoor, 2);
			closeDoor(kRightCabinDoor, 2);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(25, kAssassinSpeaks);
			_vm->setVar(kVarMusicOverride, kAlarmMusic);
			return true;
		case 0x78316:
			afterExplosion();
			return true;
		case 0x7835e:
			showDeck(_vm->getVar(kVarLastFloor), _vm->getVar(kVarLastScreen), _vm->getVarLong(kVarLastMap),
				_vm->getVarLong(kVarLastObjects), _vm->getVarLong(kVarLastScreens), _vm->getVarLong(kVarLastHotspots));
			_vm->setVar(kVarHeroX, _vm->getVar(kVarLastX));
			prepareScreen();
			leaveLift();
			return true;
		case 0x7846a:	// Another screen
			prepareScreen();
			return true;

		// Objects that are spawned with a screen
		case 0x786c2:
			spawnSigns(*obj, kLeftConsoleX, 0);
			return true;
		case 0x7873a:
			spawnSigns(*obj, kRightConsoleX, 1);
			return true;
		case 0x788f8:
			obj->set(Object::kFrame, 155 - floor());
			return true;
		case 0x78926:
			if (_vm->testFlag(kFlagHealerBetrayed)) {
				obj->setLong(Object::kScript, 0x790e8);
				obj->setLong(Object::kScriptTimer, 0);
			}
			// fall through
		case 0x78944:
			if (_vm->testFlag(kFlagCabinLeft) || _vm->testFlag(kFlagPassengersGone))
				obj->reset();
			return true;
		case 0x789fe:
			obj->set(Object::kDepth, obj->get(Object::kY) - 4);
			if (!_vm->testFlag(kFlagExplosion))
				obj->reset();
			return true;

		// Updates
		case kSlideDoor:
			obj->set(Object::kPathXRepeat, obj->get(Object::kPathXRepeat) + 1);
			if (obj->get(Object::kPathXRepeat) >= 16) {
				obj->set(Object::kSpeedX, 0);
				obj->setLong(Object::kUpdate, 0);
			}
			return true;
		case kFly: {
			const int x = (_vm->getVar(kVarScreen) * kScreenWidth + obj->get(Object::kX)) % kDeckWidth;
			if (x <= kDeckMargin || x >= kDeckWidth - 82)
				obj->set(Object::kSpeedX, -obj->get(Object::kSpeedX));
			return true;
		}
		case kShake:
			_vm->setVar(kVarScrollX, _vm->getRandomNumber(7));
			obj->set(Object::kPathYRepeat, obj->get(Object::kPathYRepeat) - 1);
			if (!obj->get(Object::kPathYRepeat)) {
				obj->setLong(Object::kUpdate, 0);
				_vm->setVar(kVarScrollX, 0);
			}
			return true;

		// The lift
		case 0x785ee:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(0, kUsePanel);
			return true;
		case kUsePanel:
			_vm->_interface.runAction(1);
			return true;
		case 0x7860c:
			callLater(0, kUseLeftPanel);
			return true;
		case kUseLeftPanel:
			_vm->_interface.runAction(4);
			return true;
		case 0x780f2:
		case 0x78626:
			chooseFloor(argument);
			return true;
		case kEnterLift:
			_vm->_interface.runAction(2);
			return true;
		case 0x7890a:
			if (_vm->testFlag(kFlagHealerBetrayed))
				_vm->setFlag(kFlagPassengersGone);
			return true;
		case 0x7866a:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			startScript(kLeftLiftDoor, 0x78f3e);
			startScript(kRightLiftDoor, 0x78f68);
			return true;
		case 0x786a0:
			goToFloor(kFloors);
			return true;
		case 0x788d2:
			rememberPlace();
			goToFloor(kCabins);
			return true;

		// The cabins
		case 0x78758: {
			const int action = (int16)_vm->readWord(kCabinActions + (floor() * kScreensOnDeck + _vm->getVar(kVarScreen)) * 2);
			if (action) {
				_vm->_interface.runAction(action);
				return true;
			}
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(25, kNobody);
			return true;
		}
		case kNobody:
		case kNoAnswer:
			_vm->_interface.runAction(7);
			return true;
		case 0x7879a:
			_vm->setVarByte(kVarOnWaypoints, 0);
			_vm->_interface.heroSay(0x8009);
			return true;
		case 0x787ae:	// Boris' own cabin
			openCabin();
			_vm->writeWord(kChosenFloor, 0);
			callLater(75, kEnterOwnCabin);
			return true;
		case kEnterOwnCabin:
			enterCabin(0);
			return true;
		case 0x7880c:
			startScript(kRightCabinDoor, 0x78f92);
			return true;
		case 0x78826:
			openCabin();
			callLater(75, kEnterCabin);
			return true;
		case kEnterCabin:
			enterCabin(1);
			return true;
		case 0x78852:	// The cabin of the healer
			if (_vm->testFlag(kFlagCabinLeft) || !_vm->testFlag(kFlagKnowsCabin)) {
				_vm->_objects.hero().setLong(Object::kUpdate, 0);
				callLater(10, _vm->testFlag(kFlagCabinLeft) ? kNoVisit : kNoAnswer);
			} else {
				callLater(75, kVisit);
			}
			return true;
		case kNoVisit:
			_vm->_interface.runAction(17);
			return true;
		case kVisit:
			enterCabin(4);
			return true;

		// The assassin
		case kAssassinSpeaks:
			_vm->_interface.heroSay(0x8029);
			_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
			_vm->setVar(kVarDialog, 5);
			_vm->_interface.talk(5);
			return true;
		case 0x78968:
			startFight();
			return true;
		case 0x789f0:
			_vm->changeScene(44, 0);
			return true;
		case 0x78a46:
			_vm->queueSpeech(128, 0x78a6c);
			return true;
		default:
			return false;
		}
	}
};

/** The cabins of the liner: the one of Boris with a game and an intercom, the one of the healer, and others */
class Scene42 : public SceneLogic {
private:
	enum {
		kFlagHasChart = 129, kFlagWarned = 130, kFlagMirrored = 131,
		kChart = 0xe834,
		kHealerFrame = 130, kHealerStandingFrame = 133,
		kVarNextDialog = 2312, kHealerMusic = 45,

		// Memory of the scene
		kWholePicture = 0x780da, kHotspots = 0x7959e, kGameVerbs = 0x79661, kIntercomVerbs = 0x79677,
		kGameColors = 0x79134,
		kEmptyCabin = 0x79472, kMirroredCabin = 0x7947e, kHealerCabin = 0x7948a,
		// Positions after the block of the scene
		kMirroredAnimations = 23276, kGameTitle = 40102,
		// Later calls
		kStartTalk = 0x78632
	};

	void spawnObjects(uint32 list) {
		_vm->setVarLong(kVarObjectList, list);
		_vm->_objects.spawnSceneObjects();
	}

	void setScript(int frame, uint32 script) {
		Object *obj = _vm->_objects.findByFrame(frame);
		if (!obj)
			return;
		obj->setLong(Object::kScript, script);
		obj->setLong(Object::kScriptTimer, 0);
	}

	void loadMirroredAnimations() {
		_vm->_animations.load(_vm->loadAnimations(kMirroredAnimations));
	}

	/** Cabins on the other side of a door are the same, but turned around */
	void mirrorCabin() {
		enum { kHotspotSize = 22 };
		_vm->mirrorBackground(kWholePicture);
		_vm->setVarLong(kVarBehindAreas, 0x79468);
		loadMirroredAnimations();
		spawnObjects(kMirroredCabin);
		for (uint32 spot = kHotspots; (int16)_vm->readWord(spot) >= 0; spot += kHotspotSize)
			_vm->writeWord(spot, kScreenWidth - _vm->readWord(spot) - _vm->readWord(spot + 4));
		_vm->setVarLong(kVarScreens, 0x79698);
		_vm->setVarLong(kVarExitZones, 0x7968c);
		_vm->setFlag(kFlagMirrored);
	}

	void talkSoon(int dialog) {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVar(kVarNextDialog, dialog);
		_vm->setVar(kVarDelay, 0);
		_vm->setVarLong(kVarDelayedCall, kStartTalk);
	}

	void enterHealerCabin() {
		spawnObjects(kHealerCabin);
		_vm->setVarLong(kVarScreens, 0x796a8);
		_vm->setVarLong(kVarExitZones, 0x7969c);
		// The place on the screen is still the one of the last scene, but the action depends on it
		_vm->setVar(kVarHeroScreenX, _vm->getVar(kVarHeroX));
		_vm->setVar(kVarHeroScreenY, _vm->getVar(kVarHeroY));
		_vm->_interface.runAction(0);
		_vm->setFlag(-kFlagMirrored);
		_vm->setVar(kVarMusicOverride, kHealerMusic);
	}

	void startTalk() {
		const int dialog = _vm->getVar(kVarNextDialog);
		const Object *healer = _vm->_objects.findByFrame(kHealerStandingFrame);
		_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
		if (!dialog && healer)
			_vm->_interface.setSpeaker(Common::Point(healer->get(Object::kX) + 16, healer->get(Object::kY)), 32);
		_vm->setVar(kVarDialog, dialog);
		_vm->_interface.talk(dialog);
	}

	/** When Boris has met the healer, nobody answers there any more */
	void updateIntercom() {
		// The addresses of the two options do not start at the beginning of the texts
		enum { kPointers = 62 * 4, kFirstPointer = 8, kTextBase = 0x7980a, kOptionSize = 14, kOptionCode = 0xf9 };
		if (!_vm->testFlag(kFlagHasChart))
			return;
		const uint32 pointers = _vm->_text.sceneLong(kPointers) + kFirstPointer;
		const uint32 src = _vm->_text.sceneLong(pointers) - kTextBase, dst = _vm->_text.sceneLong(pointers + 4) - kTextBase;
		ByteArray &data = _vm->_text.sceneData();
		if (src >= data.size() || dst >= data.size() || data[src] != kOptionCode || data[dst] != kOptionCode)
			return;
		const uint32 from = (src + 2) & ~1, to = (dst + 2) & ~1;
		if (from + kOptionSize <= data.size() && to + kOptionSize <= data.size())
			memmove(&data[to], &data[from], kOptionSize);
	}

	void playGame() {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarByte(kVarCursorHidden, 0xff);
		GhostMaze game(_vm);
		game.run(kGameColors, kGameTitle);
		if (!_vm->interrupted() && !_vm->isLeaving())
			_vm->changeScene(42, 5);
	}

public:
	Scene42(UniverseEngine *vm) : SceneLogic(vm) {}

	void restore() override {
		if (_vm->testFlag(kFlagMirrored))
			loadMirroredAnimations();
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		// Entrances and exits
		case 0x7840a:	// Boris' own cabin
			spawnObjects(kEmptyCabin);
			_vm->writeByte(kGameVerbs, 2);
			_vm->writeByte(kIntercomVerbs, 2);
			if (!_vm->testFlag(kFlagWarned)) {
				_vm->_objects.spawn(0x791ec, 248, 134);
				_vm->setFlag(kFlagWarned);
			}
			_vm->setFlag(-kFlagMirrored);
			return true;
		case 0x78466:
		case 0x784d6:	// Not used by the game. The original has the monitor at the wrong place here
			mirrorCabin();
			return true;
		case 0x784b8:
			spawnObjects(kEmptyCabin);
			_vm->setFlag(-kFlagMirrored);
			return true;
		case 0x78528:
			enterHealerCabin();
			return true;
		case 0x786f0:
			_vm->changeScene(41, 6);
			return true;
		case 0x78700:	// The assassin waits outside
			_vm->changeScene(41, 4);
			return true;

		// Monitor
		case 0x786e4:
			obj->set(Object::kPathXRepeat, 512);
			return true;
		case 0x786ac:
			obj->set(Object::kPathXRepeat, obj->get(Object::kPathXRepeat) - 1);
			if (obj->get(Object::kPathXRepeat) >= 0)
				return true;
			obj->setLong(Object::kScript, _vm->readLong(0x79372 + _vm->getRandomNumber(3) * 4));
			obj->setLong(Object::kScriptTimer, 0);
			obj->set(Object::kPathXRepeat, 256 + _vm->getRandomNumber(1023));
			return true;

		// The healer
		case 0x78710:
			obj->set(Object::kDepth, obj->get(Object::kY) - 8);
			return true;
		case 0x78602:
			setScript(kHealerFrame, 0x79442);
			return true;
		case 0x7861c:
			talkSoon(0);
			return true;
		case kStartTalk:
			startTalk();
			return true;
		case 0x7866e:
			_vm->_interface.addItem(kChart, _vm->readLong(kChart - 4));
			setScript(kHealerStandingFrame, 0x79450);
			_vm->setFlag(kFlagHasChart);
			return true;

		// The intercom
		case 0x78720:
			updateIntercom();
			return true;
		case 0x78308:
			_vm->_terminal.close();
			talkSoon(9);
			return true;
		case 0x7832c:
			_vm->_terminal.close();
			talkSoon(11);
			return true;
		case 0x790ae:
			_vm->queueSpeech(123, 0x790c0);
			return true;

		case 0x78762:
			playGame();
			return true;
		default:
			return false;
		}
	}
};

/** The launch bay of the liner. Boris can leave with a car that looks like his own */
class Scene43 : public SceneLogic {
private:
	enum {
		kDoorFrame = 129, kStarSpeed = 2, kAlarmMusic = 46,
		kFlagExplosion = 126, kFlagHasChart = 129,
		kCarCard = 0xeb14,
		kVarFloor = 1722, kThisFloor = 5, kFloorCount = 6,

		// Memory of the scene
		kChosenFloor = 0x78094,
		kFloors = 0x78388,	// Entrance and scene for each floor

		// Later calls
		kUsePanel = 0x7825c, kEnterLift = 0x782ba
	};
	LinerStars _stars;

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	/** Boris needs to know where to go, and the card of the car */
	void boardCar() {
		if (_vm->testFlag(kFlagHasChart) && _vm->_interface.hasItem(kCarCard)) {
			_vm->_interface.dropItem(kCarCard);
			return;
		}
		_vm->_interface.heroSay(_vm->testFlag(kFlagHasChart) ? 0x8022 : 0x8021);
		_vm->restoreHeroUpdate();
		_vm->setVarByte(kVarInputBlocked, 0);
	}

public:
	Scene43(UniverseEngine *vm) : SceneLogic(vm), _stars(vm, LinerStars::kPortals) {}

	void drawBehindObjects() override { _stars.draw(kStarSpeed); }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x7809c:
			_vm->setVar(kVarFloor, kThisFloor);
			if (_vm->testFlag(kFlagExplosion))
				_vm->setVar(kVarMusicOverride, kAlarmMusic);
			return true;

		// The lift
		case 0x7824a:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(0, kUsePanel);
			return true;
		case kUsePanel:
			_vm->_interface.runAction(1);
			return true;
		case 0x78096:	// A floor was chosen
			if (argument >= kFloorCount)
				return true;
			_vm->writeWord(kChosenFloor, argument);
			_vm->_terminal.close();
			if ((int)argument != _vm->getVar(kVarFloor))
				callLater(0, kEnterLift);
			return true;
		case kEnterLift:
			_vm->_interface.runAction(2);
			return true;
		case 0x782c6: {
			_vm->setVarByte(kVarInputBlocked, 0xff);
			Object *door = _vm->_objects.findByFrame(kDoorFrame);
			if (door) {
				door->setLong(Object::kScript, 0x7851a);
				door->setLong(Object::kScriptTimer, 0);
			}
			return true;
		}
		case 0x782e4: {
			const int floor = _vm->readWord(kChosenFloor);
			if (floor >= kFloorCount)
				return true;
			_vm->setVar(kVarFloor, floor);
			_vm->changeScene((int16)_vm->readWord(kFloors + floor * 4 + 2), (int16)_vm->readWord(kFloors + floor * 4));
			return true;
		}

		// The car
		case 0x7831e:
			boardCar();
			return true;
		case 0x78306:	// It flies away before the liner explodes
			_vm->changeScene(44, 1);
			return true;
		default:
			return false;
		}
	}
};

/** The liner is seen from outside when the bombs of the rebels explode */
class Scene44 : public SceneLogic {
private:
	enum {
		kStarSpeed = 6,
		// The animations end with the liner as it was. The original pauses with the frame before that
		// on the screen, so these are a little shorter
		kFirstDelay = 62, kLastDelay = 101,
		// Positions after the block of the scene
		kFirstExplosion = 16548, kLastExplosion = 30122,
		// Later calls
		kExplode = 0x78168, kEndOfExplosion = 0x781b6, kEndOfLiner = 0x78148
	};
	LinerStars _stars;

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void start() {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarByte(kVarCursorHidden, 0xff);
	}

	void loadAnimation(uint32 pos) {
		_vm->_animations.load(_vm->loadAnimations(pos));
	}

public:
	Scene44(UniverseEngine *vm) : SceneLogic(vm), _stars(vm, LinerStars::kOutside) {}

	void drawBehindObjects() override { _stars.draw(kStarSpeed); }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x780a0:
			start();
			callLater(10, kExplode);
			return true;
		case kExplode:
			loadAnimation(kFirstExplosion);
			// The address of the only animation is missing in the list
			if (_vm->validAddress(BackgroundAnimations::kBase, 18))
				_vm->writeLong(BackgroundAnimations::kBase, BackgroundAnimations::kBase + 18);
			callLater(kFirstDelay, kEndOfExplosion);
			return true;
		case kEndOfExplosion:
			_vm->waitFrames(40);
			_vm->changeScene(41, 5);
			return true;
		case 0x78106:
			start();
			loadAnimation(kLastExplosion);
			callLater(kLastDelay, kEndOfLiner);
			return true;
		case kEndOfLiner:
			_vm->waitFrames(40);
			_vm->changeScene(52, 0);
			return true;
		default:
			return false;
		}
	}
};

/** A vision of Neiamises and his fleet, while Boris flees from the liner */
class Scene52 : public SceneLogic {
private:
	enum {
		kStarSpeed = -1,
		kDescription = 0x8000, kNeiamises = 0x8001,
		// Later calls
		kTellStory = 0x780cc, kLeave = 0x780f6
	};
	LinerStars _stars;

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

public:
	Scene52(UniverseEngine *vm) : SceneLogic(vm), _stars(vm, LinerStars::kFleet) {}

	void drawBehindObjects() override { _stars.draw(kStarSpeed); }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x78094:	// Entrance
			_vm->setVarByte(kVarHeroLocked, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarCursorHidden, 0xff);
			callLater(50, kTellStory);
			return true;
		case kTellStory:
			_vm->_interface.showText(kDescription);
			_vm->_interface.showText(kNeiamises);
			callLater(100, kLeave);
			return true;
		case kLeave:
			_vm->changeScene(45, 5);
			return true;
		case 0x78270:	// The suns stay behind, one pixel every second frame
			if (!obj)
				return false;
			obj->set(Object::kPathXRepeat, (obj->get(Object::kPathXRepeat) + 1) & 1);
			if (!obj->get(Object::kPathXRepeat))
				obj->set(Object::kX, obj->get(Object::kX) - 1);
			return true;
		default:
			return false;
		}
	}
};

/** The burnt planet with the crawler of the Mekalien. A second picture shows the place where the car stands */
class Scene46 : public SceneLogic {
private:
	enum {
		kFlagBarTaken = 132, kFlagCoverOpen = 133, kFlagPowered = 134, kFlagReturned = 138,
		kFlagAtCrawler = 139, kFlagBeamUsed = 146,
		kBar = 0xeab4,
		kFrameJunk = 135, kFrameCar = 137,
		kHalfWidth = 320, kHeroShift = 164,

		// Positions after the block of the scene
		kCrawlerPicture = 2444, kCrawlerAnimations = 33478,
		kCarPalette = 38718, kCarPicture = 41246, kCarAnimations = 75612,

		// Memory of the scene
		kTerminalSpot = 0x78a5c,

		// Later calls
		kSpeakAtCar = 0x78266, kSpeakAfterReturn = 0x7829c, kLeave = 0x78568
	};

	bool isAtCrawler() { return _vm->testFlag(kFlagAtCrawler); }

	void callLater(int frames, uint32 routine) {
		_vm->setVarLong(kVarDelayedCall, routine);
		_vm->setVar(kVarDelay, frames);
	}

	void spawnList(uint32 list) {
		_vm->setVarLong(kVarObjectList, list);
		_vm->_objects.spawnSceneObjects();
		_vm->setVarLong(kVarObjectList, 0);
		_vm->_objects.addObstacles();
	}

	// The two halves

	void loadPalette() {
		_vm->loadPalette(isAtCrawler() ? _vm->_scene.headerLong(0) : (uint32)kCarPalette);
	}

	void loadHalf() {
		loadPalette();
		_vm->loadPicture(isAtCrawler() ? kCrawlerPicture : kCarPicture);
		if (!_vm->_animations.replace(_vm->loadAnimations(isAtCrawler() ? kCrawlerAnimations : kCarAnimations)))
			warning("The crawler has no background animations");
	}

	void setAreas() {
		const bool atCrawler = isAtCrawler();
		_vm->setVarLong(kVarHotspots, atCrawler ? 0x789ee : 0x78af8);
		_vm->setVarLong(kVarBehindAreas, atCrawler ? 0x78888 : 0x78892);
		_vm->setVarLong(kVarScreens, atCrawler ? 0x789da : 0x789ea);
		_vm->setVarLong(kVarExitZones, atCrawler ? 0x789ce : 0x789de);
	}

	void changeHalf() {
		const int sign = isAtCrawler() ? 1 : -1;
		_vm->setFlag(isAtCrawler() ? -kFlagAtCrawler : (int)kFlagAtCrawler);
		loadHalf();
		_vm->_objects.scroll(sign * kHalfWidth, 0);
		_vm->setVar(kVarHeroX, _vm->getVar(kVarHeroX) - sign * kHeroShift);
		_vm->_walker.stop();
		setAreas();
		_vm->_objects.addObstacles();
	}

	// The terminal below the crawler

	void openCover() {
		_vm->writeWord(kTerminalSpot + 8, 0x8009);
		_vm->writeWord(kTerminalSpot + 10, 0x800a);
		_vm->writeByte(kTerminalSpot + 18, 0x44);
		_vm->writeWord(kTerminalSpot + 14, 22);	// The gem
		_vm->writeWord(kTerminalSpot + 16, 3);
		_vm->setFlag(kFlagCoverOpen);
	}

	void connectPower() {
		_vm->writeWord(kTerminalSpot + 8, 0x800b);
		_vm->writeWord(kTerminalSpot + 10, 0x800c);
		_vm->writeWord(kTerminalSpot + 14, 5);
		_vm->writeWord(kTerminalSpot + 16, 4);
		_vm->setFlag(kFlagPowered);
	}

	/** Only junk is left */
	void removeBar() {
		Object *junk = _vm->_objects.findByFrame(kFrameJunk);
		if (!junk)
			return;
		junk->setByte(23, 0);
		junk->set(Object::kFlags, junk->get(Object::kFlags) + 1);
		_vm->writeWord(junk->getLong(12) + 8, 0x8017);
	}

	/** What the player has changed before */
	void prepare() {
		if (_vm->testFlag(kFlagCoverOpen)) {
			openCover();
			if (_vm->testFlag(kFlagPowered))
				connectPower();
		}
		if (_vm->testFlag(kFlagBeamUsed))
			_vm->writeWord(kTerminalSpot + 18, 0);
		setAreas();
		if (_vm->testFlag(kFlagBarTaken))
			removeBar();
	}

	/** It takes Boris away when he steps into it */
	void updateBeam(Object &beam) {
		enum { kBeamX = 150, kBeamY = 184, kNear = 8 };
		const int dx = ABS(_vm->getVar(kVarHeroFeetX) - kBeamX), dy = ABS(_vm->getVar(kVarHeroFeetY) - kBeamY);
		if (MAX(dx, dy) + MIN(dx, dy) / 2 > kNear)
			return;
		_vm->_objects.hero().setLong(Object::kUpdate, 0);
		_vm->setVarLong(kVarHeroEffect, ObjectManager::kEffectFlash);
		_vm->setVarLong(kVarHeroEffectStep, 0);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		callLater(100, kLeave);
		beam.setLong(Object::kUpdate, 0);
		beam.setLong(Object::kScript, 0x78848);
		beam.setLong(Object::kScriptTimer, 0);
	}

public:
	Scene46(UniverseEngine *vm) : SceneLogic(vm) {}

	void restore() override { loadPalette(); }

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		// Entrances
		case 0x7818a:
			_vm->setFlag(-kFlagAtCrawler);
			loadHalf();
			spawnList(0x788c4);
			prepare();
			callLater(4, kSpeakAtCar);
			return true;
		case 0x780ea:
			_vm->setFlag(kFlagAtCrawler);
			spawnList(0x788da);
			prepare();
			if (!_vm->testFlag(kFlagReturned)) {
				callLater(100, kSpeakAfterReturn);
				_vm->setVarByte(kVarInputBlocked, 0xff);
			}
			return true;

		// Exits
		case 0x782c2:
		case 0x78346:
			changeHalf();
			return true;

		case kSpeakAtCar:
			_vm->queueSpeech(135, 0x78588);
			return true;
		case 0x78278:
			_vm->queueSpeech(136, 0x7858c);
			return true;
		case 0x7828a:
			_vm->queueSpeech(137, 0x78590);
			return true;
		case kSpeakAfterReturn:
			_vm->queueSpeech(kFlagReturned, 0x78594);
			return true;

		// The car
		case 0x78582:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x78420: {
			Object *car = _vm->_objects.findByFrame(kFrameCar);
			if (car) {
				car->setLong(Object::kScript, 0x786cc);
				car->setLong(Object::kScriptTimer, 0);
			}
			return true;
		}
		case 0x7843a:
			_vm->changeScene(45, 3);
			return true;

		case 0x7844a:
			_vm->_interface.addItem(kBar, _vm->readLong(kBar - 4));
			_vm->setFlag(kFlagBarTaken);
			removeBar();
			return true;
		case 0x7848c:
			openCover();
			return true;
		case 0x784bc:
			connectPower();
			return true;

		// The beam
		case 0x784e6:
			_vm->_terminal.close();
			_vm->restoreHeroUpdate();
			_vm->_objects.spawn(0x78624, 136, 106);
			return true;
		case 0x78514:
			updateBeam(*obj);
			return true;
		case kLeave:
			_vm->setFlag(kFlagBeamUsed);
			_vm->changeScene(47, 0);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		default:
			return false;
		}
	}
};

/** Inside of the crawler. Its wounded pilot talks to Boris and gives him something */
class Scene47 : public SceneLogic {
private:
	enum { kFlagMetPilot = 140, kPresent = 0xead4, kMeet = 0x780ae };

public:
	Scene47(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x78092:
			_vm->setVar(kVarDelay, 4);
			_vm->setVarLong(kVarDelayedCall, kMeet);
			_vm->setFlag(kFlagMetPilot);
			return true;
		case kMeet: {
			// The picture shows both of them
			const Common::Point pilot(100, 60);
			_vm->_interface.voiceSay(TextManager::kSceneText, pilot);
			_vm->_interface.setSpeaker(pilot, 32);
			_vm->_interface.talk(0, false);
			return true;
		}
		case 0x78142:
			_vm->_interface.closePanel();
			_vm->_interface.addItem(kPresent, _vm->readLong(kPresent - 4));
			_vm->changeScene(46, 1);
			return true;
		default:
			return false;
		}
	}
};

/** The planet with the orange sky. A shrine there takes Boris to another place */
class Scene48 : public SceneLogic {
private:
	enum {
		kFrameCar = 174, kCarDepth = 118,
		kKey = 0xeb34,		// It fits into the shrine
		kShrineScreen = 2,

		// Memory of the scene
		kCarX = 0x780aa, kCarY = 0x780ac,

		kLeave = 0x78206
	};

	/** Boris comes back out of the shrine */
	void returnFromShrine() {
		// The list has positions for this screen only
		_vm->setVarLong(kVarObjectList, 0x78794);
		_vm->_objects.spawnSceneObjects();
		_vm->_objects.addObstacles();
		_vm->setVarLong(kVarObjectList, 0x78756);
		_vm->setVarLong(kVarHotspots, 0x788a6);
		_vm->setVar(kVarScreen, kShrineScreen);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->_objects.spawn(0x7847e, 150, 120);
	}

	void flyAway() {
		Object *car = _vm->_objects.findByFrame(kFrameCar);
		if (car) {
			car->set(Object::kY, car->get(Object::kY) + 1);
			car->setLong(Object::kScript, 0x78688);
			car->setLong(Object::kScriptTimer, 0);
		}
		_vm->setVar(kVarDelay, 100);
		_vm->setVarLong(kVarDelayedCall, kLeave);
	}

public:
	Scene48(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780ec:
			_vm->setVarLong(kVarObjectList, 0x786ee);
			_vm->_objects.spawnSceneObjects();
			_vm->_objects.addObstacles();
			return true;
		case 0x78106:
			returnFromShrine();
			return true;

		// The shrine
		case 0x78156:
			_vm->playMusic(52);
			return true;
		case 0x78162:
			obj->set(Object::kDepth, 100);
			return true;
		case 0x7816e:
			obj->set(Object::kDepth, 88);
			return true;
		case 0x7817a:
			_vm->_music.stop();
			_vm->_interface.dropItem(kKey);
			_vm->changeScene(49, 0);
			return true;

		// The car and its shadow
		case 0x781a0:
			obj->set(Object::kX, (int16)_vm->readWord(kCarX) - 18);
			obj->set(Object::kY, (int16)_vm->readWord(kCarY) + 19);
			return true;
		case 0x781c2:
			_vm->writeWord(kCarX, obj->get(Object::kX));
			_vm->writeWord(kCarY, obj->get(Object::kY));
			obj->set(Object::kDepth, kCarDepth);
			return true;
		case 0x78216:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x781da:
			flyAway();
			return true;
		case kLeave:
			_vm->changeScene(45, 3);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		default:
			return false;
		}
	}
};

/** Addresses and numbers for the spirits, which hunt Boris in two scenes */
struct SpiritLayout {
	uint32 right, left, rock;	// Definitions of objects
	uint32 flyFromLeft, attackLeft, attackRight;	// Scripts
	int leftFrame, rightFrame;	// A spirit can attack while one of these is shown
	int speechFlag;
	uint32 speech;
	int deathText;
	uint32 deathObject;
};

static const SpiritLayout kSpirits49 = {
	0x78512, 0x78534, 0x78574, 0x78730, 0x78708, 0x78740, 159, 165, 141, 0x784ac, 0x8013, 0x78592
};
static const SpiritLayout kSpirits50 = {
	0x786c8, 0x786ea, 0x786aa, 0x78986, 0x7895e, 0x78996, 158, 164, 144, 0x785ee, 0x801b, 0x7872a
};

/** After Boris has got the gem, the ground shakes, rocks fall down and spirits attack him */
class HauntedScene : public SceneLogic {
private:
	enum {
		kVarHits = 1732, kMaxHits = 10,
		kLastSpirit = 6,

		// Fields of the spirits, and of the object that sends them
		kSpiritWait = Object::kPathXRepeat, kTargetX = Object::kPathYRepeat, kTargetY = Object::kPathYRepeat + 2,
		kSpiritCount = Object::kPathYRepeat
	};

	const SpiritLayout &_spirits;

	/** Returns whether the position has changed */
	static bool approach(Object &obj, int field, int target) {
		const int pos = obj.get(field), difference = (target & ~7) - (pos & ~7);
		if (difference)
			obj.set(field, pos + (difference < 0 ? -1 : 1));
		return difference != 0;
	}

protected:
	enum { kFlagHasGem = 142, kMusic = 54 };

	HauntedScene(UniverseEngine *vm, const SpiritLayout &spirits) : SceneLogic(vm), _spirits(spirits) {}

	void hitHero() {
		const int hits = _vm->getVar(kVarHits) + 1;
		_vm->setVar(kVarHits, hits);
		if (hits > kMaxHits) {
			_vm->setVar(kVarHits, 0);
			_vm->setVar(kVarScrollX, 0);
			_vm->gameOver(_spirits.deathText, _spirits.deathObject, 57, 88);
		} else if (!_vm->getVarByte(kVarInputBlocked)) {
			_vm->queueSpeech(_spirits.speechFlag, _spirits.speech);
		}
	}

	/** Spirits fly to a place near Boris and dive at him from there */
	void moveSpirit(Object &spirit) {
		spirit.setLong(Object::kSpeedX, 0);
		if (spirit.get(kSpiritWait)) {
			spirit.set(kSpiritWait, spirit.get(kSpiritWait) - 1);
			return;
		}

		const Object &hero = _vm->_objects.hero();
		const bool fromLeft = spirit.getLong(Object::kScript) == _spirits.flyFromLeft;
		int x = 24 + spirit.get(kTargetX);
		if (fromLeft)
			x = -(x + 16);
		const bool movedX = approach(spirit, Object::kX, hero.get(Object::kX) + x);
		const bool movedY = approach(spirit, Object::kY, hero.get(Object::kY) - 40 + spirit.get(kTargetY));
		const int frame = spirit.get(Object::kFrame);
		if (movedX || movedY || (frame != _spirits.leftFrame && frame != _spirits.rightFrame) || _vm->getRandomNumber(3))
			return;

		spirit.setLong(Object::kUpdate, 0);
		spirit.set(Object::kSpeedX, fromLeft ? 2 : -2);
		spirit.set(Object::kSpeedY, 2);
		spirit.setLong(Object::kScript, fromLeft ? _spirits.attackRight : _spirits.attackLeft);
		spirit.setLong(Object::kScriptTimer, 0);
		spirit.set(kSpiritWait, 64 + _vm->getRandomNumber(31));
	}

	void shake() {
		_vm->setVar(kVarScrollX, _vm->getRandomNumber(7));
	}

	Object *throwRock(int lastShape) {
		Object *rock = _vm->_objects.spawn(_spirits.rock, _vm->getRandomNumber(255), -32);
		if (rock) {
			rock->set(Object::kFrame, rock->get(Object::kFrame) + _vm->getRandomNumber(lastShape));
			rock->set(Object::kSpeedY, 8 + _vm->getRandomNumber(15));
		}
		return rock;
	}

	void dropRock(Object &rock) {
		if (rock.get(Object::kY) >= kScreenHeight)
			rock.set(Object::kFrame, -1);
	}

	void sendSpirit() {
		const bool right = _vm->getRandomNumber(1);
		Object *spirit = _vm->_objects.spawn(right ? _spirits.right : _spirits.left, right ? kScreenWidth : 0, 0);
		if (spirit) {
			spirit->set(kTargetX, _vm->getRandomNumber(15));
			spirit->set(kTargetY, _vm->getRandomNumber(15));
		}
	}

	/** More and more spirits come, up to five */
	void waitForSpirit(Object &obj) {
		obj.set(kSpiritWait, obj.get(kSpiritWait) - 1);
		if (obj.get(kSpiritWait) >= 0 || obj.get(kSpiritCount) >= kLastSpirit)
			return;
		obj.set(kSpiritCount, obj.get(kSpiritCount) + 1);
		if (obj.get(kSpiritCount) == kLastSpirit)
			return;
		obj.set(kSpiritWait, 16 + _vm->getRandomNumber(127));
		sendSpirit();
	}

	/** The same for the temple, up to six */
	void waitRandomly(Object &obj) {
		if (_vm->getRandomNumber(31) || obj.get(kSpiritCount) == kLastSpirit)
			return;
		obj.set(kSpiritCount, obj.get(kSpiritCount) + 1);
		sendSpirit();
	}
};

/** The abandoned city behind the portal. Its bridge falls down when Boris returns with the gem, and spirits hunt him */
class Scene49 : public HauntedScene {
private:
	enum {
		kFrameBridge = 144,

		// Memory of the scene
		kBridgeGoneHotspots = 0x788ac,

		// Later calls
		kBridgeSpeech = 0x781ec, kArrivalSpeech = 0x7822e, kEnterGate = 0x782ba
	};

	void callLater(uint32 routine, int frames) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	/** The portal opens and Boris comes out of it */
	void arrive() {
		Object &hero = _vm->_objects.hero();
		_vm->_objects.spawn(0x784d2, 126, 34);
		hero.set(Object::kFlags, (hero.get(Object::kFlags) & 0xff) | Object::kHidden);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarByte(kVarOnWaypoints, 0xff);
	}

	void stepOut() {
		Object &hero = _vm->_objects.hero();
		_vm->_interface.showText(0x8000);
		hero.set(Object::kFlags, (hero.get(Object::kFlags) & 0xff) | Object::kIsHero);
		_vm->setVarByte(kVarInputBlocked, 0);
		_vm->setVarByte(kVarOnWaypoints, 0);
		callLater(kArrivalSpeech, 12);
	}

	/** Boris comes back over the bridge */
	void returnToCity(bool bridgeFalls) {
		if (!_vm->testFlag(kFlagHasGem))
			return;

		_vm->setVar(kVarMusicOverride, kMusic);
		Object *bridge = _vm->_objects.findByFrame(kFrameBridge);
		if (bridge) {
			// Its place is an obstacle from now on
			bridge->setByte(Object::kFlags + 3, 0x40);
			_vm->_objects.addShapes(_vm->_background._walkMask);
			if (bridgeFalls) {
				bridge->setLong(Object::kScript, 0x785d4);
				bridge->setLong(Object::kScriptTimer, 0);
			} else {
				bridge->set(Object::kFrame, -1);
			}
		}
		_vm->setVarLong(kVarHotspots, kBridgeGoneHotspots);
		_vm->_objects.spawn(0x784f0, 124, 25);
		_vm->_objects.spawn(0x78556, 0, 0);
		if (bridgeFalls)
			callLater(kBridgeSpeech, 50);
	}

	/** Boris leaves as soon as he is close to the portal */
	void checkGate(Object &gate) {
		const Common::Point pos(gate.get(Object::kX) + 12, gate.get(Object::kY) + 36);
		const Common::Point feet(_vm->getVar(kVarHeroFeetX), _vm->getVar(kVarHeroFeetY));
		if (Walker::distance(pos, feet) > 8)
			return;
		gate.setLong(Object::kUpdate, 0);
		callLater(kEnterGate, 0);
	}

public:
	Scene49(UniverseEngine *vm) : HauntedScene(vm, kSpirits49) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780ee:
			arrive();
			return true;
		case 0x78114:
			returnToCity(true);
			return true;
		case 0x7818e:
			returnToCity(false);
			return true;
		case kBridgeSpeech:
			_vm->_interface.heroSay(0x8012);
			return true;
		case 0x781fc:
			stepOut();
			return true;
		case kArrivalSpeech:
			_vm->_interface.heroSay(0x8011);
			return true;
		case 0x7823e:
			hitHero();
			return true;
		case 0x78282:
			checkGate(*obj);
			return true;
		case kEnterGate:
			_vm->_interface.runAction(1);
			return true;
		case 0x782c6:
			_vm->changeScene(48, 1);
			return true;
		case 0x782d6:
			_vm->changeScene(50, 0);
			return true;
		case 0x782e4:
			moveSpirit(*obj);
			return true;
		case 0x783ca:
			shake();
			if (!_vm->getRandomNumber(7))
				throwRock(3);
			else
				waitForSpirit(*obj);
			return true;
		case 0x7849a:
			dropRock(*obj);
			return true;
		case 0x784a6:
			_vm->setVarByte(kVarSavedBlocked, 0xff);
			return true;
		default:
			return false;
		}
	}
};

/** The ruined temple with the gem. Six stones around it glow, and each goes out for a while when Boris steps on it */
class Scene50 : public HauntedScene {
private:
	enum {
		kFlagStoneSpeech = 143,
		kStones = 6, kFrameGem = 141, kFrameThrownRock = 145,
		kGemTakeBits = 0x41,	// It can be taken and used

		// Fields of the stones and the gem
		kNumber = Object::kPathXRepeat, kTimeLeft = Object::kPathYRepeat, kGemWait = Object::kPathXRepeat, kItem = 12,

		// Items, in the executable
		kGem = 0xeaf4, kGemScene = 0xeaea,

		// Memory of the scene
		kSolved = 0x78092, kAnimation = 0x78094, kGemObject = 0x78098,
		kStoneTable = 0x785f2, kStoneSpeech = 0x785ea,

		kUpdateStone = 0x781ac, kUpdateGem = 0x783c2, kTouchGem = 0x78424
	};

	void enter() {
		const bool haunted = _vm->testFlag(kFlagHasGem);
		if (haunted)
			_vm->setVar(kVarMusicOverride, kMusic);
		_vm->setVarLong(kVarObjectList, haunted ? 0x78a10 : 0x789c8);
		_vm->_objects.spawnSceneObjects();
		_vm->_objects.addObstacles();
		_vm->setVarLong(kVarObjectList, 0);
		// The lightning begins later
		if (!haunted && _vm->validAddress(BackgroundAnimations::kBase, 4)) {
			_vm->writeLong(kAnimation, _vm->readLong(BackgroundAnimations::kBase));
			_vm->writeLong(BackgroundAnimations::kBase, 0);
		}
	}

	void prepareStone(Object &stone, int num) {
		stone.set(kNumber, num);
		stone.set(Object::kFrame, stone.get(Object::kFrame) + num);
		// Every other one flickers in the frames between
		if (num & 1)
			stone.set(Object::kFlags, stone.get(Object::kFlags) ^ Object::kHidden);
	}

	void updateStone(Object &stone) {
		if (_vm->readByte(kSolved))
			return;
		const uint32 entry = kStoneTable + stone.get(kNumber) * 8;
		const Common::Point pos((int16)_vm->readWord(entry), (int16)_vm->readWord(entry + 2));
		const Common::Point feet(_vm->getVar(kVarHeroFeetX), _vm->getVar(kVarHeroFeetY));
		if (Walker::distance(pos, feet) <= (int16)_vm->readWord(entry + 4)) {
			stone.set(kTimeLeft, _vm->readWord(entry + 6));
			stone.set(Object::kFlags, stone.get(Object::kFlags) | Object::kHidden);
			_vm->queueSpeech(kFlagStoneSpeech, kStoneSpeech);
		}
		if (stone.get(kTimeLeft))
			stone.set(kTimeLeft, stone.get(kTimeLeft) - 1);
		else
			stone.set(Object::kFlags, stone.get(Object::kFlags) ^ Object::kHidden);
	}

	bool allStonesOut() const {
		for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
			const Object &obj = *_vm->_objects.get(i);
			if (obj.active() && obj.getLong(Object::kUpdate) == kUpdateStone && !obj.hasFlag(Object::kHidden))
				return false;
		}
		return true;
	}

	/** Boris throws a rock at the gem only if nothing protects it */
	void startThrow(Object &hero) {
		if (!allStonesOut()) {
			_vm->_interface.closePanel();
			hero.setLong(Object::kUpdate, kWalkRoutine);
			_vm->setVarByte(kVarActionActive, 0);
			_vm->setVarByte(kVarOnWaypoints, 0);
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->setVarLong(kVarThrownItem, 0);
			_vm->_interface.heroSay(0x8015);
			return;
		}
		for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
			Object &obj = *_vm->_objects.get(i);
			if (obj.active() && obj.getLong(Object::kUpdate) == kUpdateStone)
				obj.set(Object::kFrame, -1);
		}
		_vm->writeByte(kSolved, 0xff);
	}

	/** The rock hits the gem, which falls down */
	void hitGem() {
		_vm->playMusic(kMusic);
		if (_vm->validAddress(BackgroundAnimations::kBase, 4))
			_vm->writeLong(BackgroundAnimations::kBase, _vm->readLong(kAnimation));

		Object *gem = _vm->_objects.get(_vm->readLong(kGemObject));
		if (gem) {
			gem->setLong(Object::kScript, 0);
			gem->set(Object::kFrame, kFrameGem);
			gem->setLong(Object::kPathY, 0x788aa);
			gem->setByte(Object::kFlags + 2, kGemTakeBits);
			gem->setLong(Object::kUpdate, 0);
			gem->setLong(kItem, kGem);
		}
		if (_vm->getVarLong(kVarThrownItem)) {
			_vm->setVarLong(kVarThrownItem, 0);
			_vm->_interface.removeUsedItem();
		}
		_vm->writeWord(kGemScene, _vm->getVar(kVarSceneIndex));

		Object *rock = _vm->_objects.findByFrame(kFrameThrownRock);
		if (rock)
			rock->setLong(Object::kUpdate, 0x782ea);
		_vm->setFlag(kFlagHasGem);
	}

	/** While the stones glow, nobody can touch it */
	void updateGem(Object &gem) {
		if (_vm->readByte(kSolved))
			return;
		if (allStonesOut())
			gem.set(Object::kFrame, kFrameGem);
		if (gem.get(kGemWait)) {
			gem.set(kGemWait, gem.get(kGemWait) - 1);
			return;
		}
		const Common::Point pos(gem.get(Object::kX) + 8, gem.get(Object::kY) + 4);
		if (Walker::distance(pos, Common::Point(_vm->getVar(kVarHeroFeetX), _vm->getVar(kVarHeroFeetY))) > 18)
			return;
		gem.setLong(Object::kUpdate, 0);
		_vm->setVar(kVarDelay, 0);
		_vm->setVarLong(kVarDelayedCall, kTouchGem);
	}

	/** Boris has been thrown back by the gem */
	void resetGem() {
		Object *gem = _vm->_objects.get(_vm->readLong(kGemObject));
		if (gem) {
			gem->setLong(Object::kUpdate, kUpdateGem);
			gem->set(kGemWait, 1);
		}
		_vm->_walker.stop();
	}

	void haunt(Object &obj) {
		enum { kSmallRocks = 4 };
		shake();
		if (_vm->getRandomNumber(7)) {
			waitRandomly(obj);
			return;
		}
		Object *rock = throwRock(7);
		if (rock && rock->get(Object::kFrame) >= (int16)_vm->readWord(0x786aa + 6) + kSmallRocks) {
			rock->set(Object::kSpeedY, rock->get(Object::kSpeedY) >> 1);
			rock->set(Object::kFlags, (rock->get(Object::kFlags) & 0xff) | Object::kBehindFar);
			rock->set(Object::kX, rock->get(Object::kX) & 63);
		}
	}

	void readPlaque() {
		_vm->_objects.spawn(0x7870c, 80, 0);
		_vm->_interface.heroSay(0x8003);
		_vm->_interface.heroSay(0x8016);
	}

	/** The plaque stays on the screen until the player clicks */
	void showPlaque(Object &plaque) {
		plaque.set(kNumber, plaque.get(kNumber) + 1);
		if (plaque.get(kNumber) < 2)
			return;
		plaque.set(Object::kFrame, -1);
		_vm->waitForClick();
	}

public:
	Scene50(UniverseEngine *vm) : HauntedScene(vm, kSpirits50) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780de:
			enter();
			return true;

		// The stones
		case 0x7813e:
			return true;	// The original needs to know the first one
		case 0x78148:
			prepareStone(*obj, 1);
			return true;
		case 0x7815c:
			prepareStone(*obj, 2);
			return true;
		case 0x7816a:
			prepareStone(*obj, 3);
			return true;
		case 0x7817e:
			prepareStone(*obj, 4);
			return true;
		case 0x7818c:
			prepareStone(*obj, 5);
			return true;
		case kUpdateStone:
			updateStone(*obj);
			return true;

		// The gem
		case 0x781a0:
			for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
				if (_vm->_objects.get(i) == obj)
					_vm->writeLong(kGemObject, i);
			}
			return true;
		case kUpdateGem:
			updateGem(*obj);
			return true;
		case kTouchGem:
			_vm->_interface.runAction(1);
			return true;
		case 0x78430:
			resetGem();
			return true;
		case 0x7820e:
			startThrow(*obj);
			return true;
		case 0x78268:
			hitGem();
			return true;

		// The spirits
		case 0x782ea:
			haunt(*obj);
			return true;
		case 0x7844a:
			dropRock(*obj);
			return true;
		case 0x78456:
			moveSpirit(*obj);
			return true;
		case 0x785a6:
			hitHero();
			return true;

		case 0x7853c:
			readPlaque();
			return true;
		case 0x7856c:
			showPlaque(*obj);
			return true;
		case 0x78596:
			_vm->changeScene(49, 1);
			return true;
		default:
			return false;
		}
	}
};

/** The bridge of the Colossus, where Boris meets the leader of the rebels */
class Scene51 : public SceneLogic {
private:
	enum {
		kFlagArrived = 145, kArrivalFrames = 250, kFirstCall = 0x8055, kCallCount = 6,

		// Fields of objects
		kCounter = Object::kPathXRepeat,

		// Memory of the scene
		kStarSpeed = 0x7809e, kManBrute = 0x780a0,
		kPadFlags = 0x7888a, kCanUsePad = 2,

		// Later calls
		kComeOut = 0x780de, kTalk = 0x782be, kArrive = 0x78330
	};

	/** They come through the big window */
	enum { kStarCount = 50, kStarColor = 24, kWindowLines = 98 };
	int _starX[kStarCount], _starY[kStarCount], _starZ[kStarCount];

	int randomCoordinate(int mask) {
		int value = _vm->getRandomNumber(mask);
		if (!value)
			value = 16;
		return _vm->getRandomNumber(1) ? -value : value;
	}

	void callLater(uint32 routine) {
		_vm->setVar(kVarDelay, 0);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	Object *manBrute() { return _vm->_objects.get(_vm->readLong(kManBrute)); }

	/** The ship may pass, and the pad can be used now */
	void arrive() {
		Object &hero = _vm->_objects.hero();
		const uint32 x = hero.getLong(Object::kX);
		hero.set(Object::kX, 40);
		hero.set(Object::kY, 140);
		for (int i = 0; i < kCallCount; ++i)
			_vm->_interface.heroSay(kFirstCall + i);
		hero.setLong(Object::kX, x);
		_vm->writeWord(kPadFlags, kCanUsePad);
	}

	void updateRebel(Object &rebel) {
		enum { kFirstFrame = 152, kFrames = 6 };
		rebel.set(kCounter, rebel.get(kCounter) - 1);
		if (rebel.get(kCounter) >= 0)
			return;
		int frame = 0, wait = 32;
		if (_vm->getRandomNumber(1)) {
			frame = _vm->getRandomNumber(7);
			if (frame >= kFrames)
				frame -= 2;
			wait = _vm->getRandomNumber(15);
		}
		rebel.set(Object::kFrame, kFirstFrame + frame);
		rebel.set(kCounter, wait + 4);
	}

public:
	Scene51(UniverseEngine *vm) : SceneLogic(vm) {
		for (int i = 0; i < kStarCount; ++i) {
			_starX[i] = randomCoordinate(255);
			_starY[i] = randomCoordinate(127);
			_starZ[i] = _vm->getRandomNumber(255);
		}
	}

	void drawBehindObjects() override {
		const int step = (int16)_vm->readWord(kStarSpeed);
		for (int i = 0; i < kStarCount; ++i) {
			const int distance = _starZ[i] + 32;
			const int x = _starX[i] * 64 / distance + kScreenWidth / 2, y = _starY[i] * 64 / distance + 55;
			_starZ[i] -= step;
			if (_starZ[i] < 0) {
				_starZ[i] &= 255;
				if (_vm->getRandomNumber(1))
					_starX[i] = -_starX[i];
				if (_vm->getRandomNumber(1))
					_starY[i] = -_starY[i];
			}
			if (x < 0 || x >= kScreenWidth || y < 0 || y >= kWindowLines)
				continue;
			const int pos = y * kScreenWidth + x;
			if (!_vm->_background._farMask[pos])
				_vm->drawStar(pos, kStarColor);
		}
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780b6: {	// Boris appears on the pad
			Object &hero = _vm->_objects.hero();
			hero.set(Object::kFlags, hero.get(Object::kFlags) | Object::kHidden);
			callLater(kComeOut);
			return true;
		}
		case 0x780ea:
			return true;
		case kComeOut:
			_vm->_interface.runAction(0);
			return true;

		// The leader
		case 0x78284:
			for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
				if (_vm->_objects.get(i) == obj)
					_vm->writeLong(kManBrute, i);
			}
			return true;
		case 0x7828e:
			if (manBrute()) {
				manBrute()->setLong(Object::kScript, 0x785b2);
				manBrute()->setLong(Object::kScriptTimer, 0);
			}
			return true;
		case 0x782a2:
			callLater(kTalk);
			_vm->_interface.heroSay(0x800b);
			return true;
		case kTalk:
			_vm->_interface.talk(0);
			return true;

		// The crew
		case 0x782f8:
			obj->set(kCounter, obj->get(kCounter) + 1);
			if (obj->get(kCounter) < kArrivalFrames)
				return true;
			obj->setLong(Object::kUpdate, 0);
			if (!_vm->testFlag(kFlagArrived)) {
				callLater(kArrive);
				_vm->setFlag(kFlagArrived);
			}
			return true;
		case kArrive:
			arrive();
			return true;
		case 0x783aa:
			updateRebel(*obj);
			return true;

		case 0x783f2:	// Down to the planet. The floppy version does not show the way
			_vm->changeScene(_vm->hasFlights() ? 56 : 26, 0);
			return true;
		default:
			return false;
		}
	}
};

/** The battle in the sky above Coros. The definitions are for ships from the right, ships from the left and explosions */
static void updateBattle(UniverseEngine *vm, Object &battle, uint32 fromRight, uint32 fromLeft, uint32 explosion) {
	const int kCounter = Object::kPathXRepeat;
	battle.set(kCounter, battle.get(kCounter) - 1);
	if (battle.get(kCounter) >= 0)
		return;
	battle.set(kCounter, vm->getRandomNumber(31) + 16);
	const bool ship = !vm->getRandomNumber(7);
	const int y = vm->getRandomNumber(31);
	if (!ship)
		vm->_objects.spawn(explosion, vm->getRandomNumber(255), y);
	else if (y & 1)
		vm->_objects.spawn(fromRight, kScreenWidth + 20, y);
	else
		vm->_objects.spawn(fromLeft, -20, y);
}

/** The landing pod of Coros. Two smugglers want the car */
class Scene26 : public SceneLogic {
private:
	enum {
		kFrameCar = 167, kFrameSmuggler = 141, kFrameDroid = 150,
		kArrivalMusic = 25, kSmugglersGoneMusic = 24, kDeathFrames = 400,

		// Later calls
		kMeet = 0x780f6, kFlee = 0x781ec, kDie = 0x7820c
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void startWaypoints(uint32 waypoints) {
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarLong(kVarWaypoints, waypoints);
	}

	void startScript(Object *obj, uint32 script) {
		if (!obj)
			return;
		obj->setLong(Object::kScript, script);
		obj->setLong(Object::kScriptTimer, 0);
	}

	void startScript(int frame, uint32 script) { startScript(_vm->_objects.findByFrame(frame), script); }

	void arrive() {
		startWaypoints(0x78868);
		_vm->setVarLong(kVarObjectList, 0x785ec);
		_vm->_objects.spawnSceneObjects();
		_vm->setVarLong(kVarObjectList, 0);
		_vm->_objects.addObstacles();
		_vm->setVar(kVarMusicOverride, kArrivalMusic);
	}

public:
	Scene26(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x7809e:
			arrive();
			return true;
		case 0x780d8:	// Boris stands in front of the smugglers
			_vm->_objects.hero().setLong(Object::kUpdate, 0);
			callLater(0, kMeet);
			return true;
		case kMeet:
			_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
			_vm->_interface.setSpeaker(Common::Point(100, 100), 32, 48);
			_vm->_interface.talk(0, true, true);
			return true;

		// They take the car
		case 0x78148:
			startScript(kFrameSmuggler, 0x78486);
			startScript(kFrameDroid, 0x7841c);
			return true;
		case 0x7817a:
			startScript(kFrameCar, 0x78470);
			return true;
		case 0x78194:
			startScript(kFrameCar, 0x7852a);
			return true;
		case 0x780ea:
			_vm->playMusic(kSmugglersGoneMusic);
			return true;

		// Boris runs, but not fast enough
		case 0x781ae:
			startScript(kFrameSmuggler, 0x78578);
			startScript(kFrameDroid, 0x7841c);
			callLater(0, kFlee);
			return true;
		case 0x780d2:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case kFlee:
			startWaypoints(0x78876);
			callLater(kDeathFrames, kDie);
			return true;
		case 0x78220:
			_vm->_objects.hero().setLong(Object::kUpdate, 0);
			startScript(&_vm->_objects.hero(), 0x785b6);
			return true;
		case kDie:
			_vm->gameOver(0x803e, 0x783ca, 59, 88);
			return true;

		case 0x78240:
			if (obj)
				updateBattle(_vm, *obj, 0x78370, 0x7838e, 0x783ac);
			return true;
		case 0x78232:	// Along the pier
			_vm->changeScene(27, 0);
			return true;
		default:
			return false;
		}
	}
};

/** The promenade of Coros, where Doshiv waits. A droid decorates the way to the square */
class Scene27 : public SceneLogic {
private:
	enum {
		kFrameDroid = 121, kFrameDroidLeaves = 120, kFrameDoshivLeaves = 116, kDroidMusic = 27,
		kFlagMetDoshiv = 91, kFlagExplosion = 92, kFlagDroidGone = 93,

		// Memory of the scene
		kDoshiv = 0x780c2, kDroid = 0x780c6,
		kDoorExit = 0x78b9c,

		// Later calls
		kHearExplosion = 0x78132, kDroidIsBack = 0x78236, kAskDroid = 0x782b8
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void leaveTo(int scene, int entrance) { _vm->changeScene(scene, entrance); }

	/** The original keeps addresses of objects here */
	void remember(uint32 address, const Object *obj) {
		for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
			if (_vm->_objects.get(i) == obj)
				_vm->writeLong(address, i);
		}
	}

	Object *recall(uint32 address) {
		const uint32 num = _vm->readLong(address);
		return num > 0 && num < ObjectManager::kObjectCount ? _vm->_objects.get(num) : nullptr;
	}

	/** Nobody can use the door behind Doshiv while he waits */
	void placeDoshiv() {
		if (_vm->testFlag(kFlagMetDoshiv))
			return;
		_vm->_objects.spawn(0x783c0, 134, 142);
		_vm->writeWord(kDoorExit, 0xffff);
	}

	void removeDroid() {
		Object *droid = _vm->_objects.findByFrame(kFrameDroid);
		if (droid)
			droid->set(Object::kFrame, -1);
	}

	void talkToDroid(int dialog) {
		const Object *droid = recall(kDroid);
		if (droid)
			_vm->_interface.setSpeaker(Common::Point(droid->get(Object::kX), droid->get(Object::kY)), 32, 48);
		_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
		_vm->_interface.talk(dialog);
	}

public:
	Scene27(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780ca:	// The droid comes back from the square
			removeDroid();
			_vm->setVarByte(kVarInputBlocked, 0xff);
			remember(kDroid, _vm->_objects.spawn(0x7847c, 90, 200));
			placeDoshiv();
			_vm->setVar(kVarMusicOverride, kDroidMusic);
			return true;
		case 0x78102:	// Something happened on the square
			callLater(4, kHearExplosion);
			// fall through
		case 0x78110:
			if (_vm->testFlag(kFlagDroidGone))
				removeDroid();
			placeDoshiv();
			return true;
		case kHearExplosion:
			_vm->queueSpeech(kFlagExplosion, 0x783a0);
			return true;

		// Doshiv
		case 0x78170:
			remember(kDoshiv, obj);
			return true;
		case 0x78178: {	// He goes home, and Boris follows him
			Object *doshiv = recall(kDoshiv);
			if (doshiv) {
				doshiv->set(Object::kFrame, kFrameDoshivLeaves);
				doshiv->set(Object::kX, doshiv->get(Object::kX) + 4);
				doshiv->setLong(Object::kScript, 0x785ca);
				doshiv->setLong(Object::kScriptTimer, 0);
				doshiv->set(Object::kSpeedX, -1);
			}
			_vm->setVarByte(kVarOnWaypoints, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarLong(kVarWaypoints, 0x78714);
			_vm->setFlag(kFlagMetDoshiv);
			return true;
		}

		// The droid
		case 0x781d4:
			remember(kDroid, obj);
			return true;
		case 0x781dc: {	// It believes what Boris says
			Object *droid = recall(kDroid);
			if (droid) {
				droid->setLong(Object::kScript, 0);
				droid->set(Object::kFrame, kFrameDroidLeaves);
				droid->set(Object::kSpeedX, 0);
				droid->set(Object::kSpeedY, 1);
				droid->setLong(Object::kPathY, 0);
			}
			_vm->playMusic(kDroidMusic);
			return true;
		}
		case 0x78224:
			_vm->_objects.hero().setLong(Object::kUpdate, 0);
			callLater(0, kDroidIsBack);
			return true;
		case kDroidIsBack:
			talkToDroid(11);
			return true;
		case 0x78292:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(0, kAskDroid);
			return true;
		case kAskDroid:
			talkToDroid(8);
			return true;
		case 0x78372: {	// It goes on decorating
			Object *droid = _vm->_objects.findByFrame(kFrameDroid);
			if (droid) {
				droid->setLong(Object::kUpdate, 0x781d4);
				droid->setLong(Object::kPathY, 0x7859c);
				droid->setLong(Object::kPathYRepeat, 0);
				droid->setLong(Object::kScript, 0x78566);
				droid->setLong(Object::kScriptTimer, 0);
			}
			return true;
		}

		case 0x782f4:
			updateBattle(_vm, *obj, 0x784bc, 0x784da, 0x784f8);
			return true;

		// Ways to other scenes
		case 0x78272:
			leaveTo(26, 1);
			return true;
		case 0x78282:
			leaveTo(28, 0);
			return true;
		case 0x78204:
			leaveTo(28, 1);
			return true;
		case 0x78214:
			leaveTo(28, 2);
			return true;
		case 0x781b6:
			leaveTo(30, 0);
			return true;
		case 0x781c4:
			leaveTo(30, 1);
			return true;
		default:
			return false;
		}
	}
};

/** Two sentinels guard the end of the promenade. They shoot at everybody they can see */
class Scene28 : public SceneLogic {
private:
	enum {
		kDroidMusic = 27, kWarningMusic = 28,
		kFlagDroidGone = 93, kFlagWarned = 95, kFlagUnluckyDroid = 96, kFlagUnderFire = 97,
		kNear = 42, kShotFrames = 8, kDeathFrames = 100,
		kBatteries = 0xe9a4, kThisScene = 27,

		// Fields of objects
		kCounter = Object::kPathXRepeat, kDelay = Object::kPathYRepeat,

		// Memory of the scene
		kRightSentinel = 0x780b6,

		// Later calls
		kSeeDroid = 0x78142, kWarn = 0x7838a, kDie = 0x7841e
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void startScript(Object *obj, uint32 script) {
		if (!obj)
			return;
		obj->setLong(Object::kScript, script);
		obj->setLong(Object::kScriptTimer, 0);
	}

	void show(Object *obj) {
		if (obj)
			obj->set(Object::kFlags, obj->get(Object::kFlags) & ~Object::kHidden);
	}

	/** The original keeps the address of the object here */
	Object *rightSentinel() {
		const uint32 num = _vm->readLong(kRightSentinel);
		return num > 0 && num < ObjectManager::kObjectCount ? _vm->_objects.get(num) : nullptr;
	}

	bool heroIsNear() const {
		static const int16 kGuarded[3][2] = { { 100, 144 }, { 130, 144 }, { 164, 140 } };
		const Common::Point hero(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY));
		for (int i = 0; i < ARRAYSIZE(kGuarded); ++i) {
			if (Walker::distance(Common::Point(kGuarded[i][0], kGuarded[i][1]), hero) < kNear)
				return true;
		}
		return false;
	}

	/** They open their eyes when Boris comes near, and once they have started to shoot they do not stop */
	void watch(Object &sentinel) {
		if (_vm->getVar(kVarInvisible))
			return;

		Object *right = rightSentinel();
		if (!_vm->testFlag(kFlagUnderFire) && !heroIsNear()) {
			if (sentinel.get(kCounter)) {
				startScript(&sentinel, 0x7868e);
				startScript(right, 0x786a0);
			}
			sentinel.set(kCounter, 0);
			return;
		}

		if (!sentinel.get(kCounter)) {
			show(&sentinel);
			show(right);
			startScript(&sentinel, 0x7866e);
			startScript(right, 0x7867a);
		}
		sentinel.set(kCounter, sentinel.get(kCounter) + 1);
		if (_vm->getVarLong(kVarHeroEffect)) {
			sentinel.setLong(Object::kUpdate, 0);
			return;
		}
		if (sentinel.get(kCounter) % kShotFrames)
			return;
		Object *shot = sentinel.get(kCounter) & kShotFrames ? _vm->_objects.spawn(0x78510, 81, 94) : _vm->_objects.spawn(0x78510, 173, 61);
		if (shot) {
			const int delay = _vm->getRandomNumber(1);
			shot->set(kCounter, delay);
			shot->set(kDelay, delay);
		}
		_vm->setFlag(kFlagUnderFire);
	}

	/** The shots follow Boris */
	void updateShot(Object &shot) {
		const int heroX = _vm->getVar(kVarHeroScreenX), heroY = _vm->getVar(kVarHeroScreenY);
		shot.set(kCounter, shot.get(kCounter) - 1);
		if (shot.get(kCounter) < 0) {
			shot.set(kCounter, shot.get(kDelay));
			shot.set(Object::kSpeedX, shot.get(Object::kSpeedX) + (heroX < shot.get(Object::kX) ? -1 : 1));
		}
		const int height = ((heroY - 16) >> 1) - (shot.get(Object::kY) >> 1);
		if (height)
			shot.set(Object::kY, shot.get(Object::kY) + (height < 0 ? -2 : 2));

		if (!_vm->getVarLong(kVarHeroEffect)) {
			const int x = shot.get(Object::kX), y = shot.get(Object::kY);
			if (heroX - 8 > x || heroY - 24 > y || heroX + 8 < x || heroY - 8 < y)
				return;
			_vm->setVarLong(kVarHeroEffect, ObjectManager::kEffectFlash);
			_vm->setVarLong(kVarHeroEffectStep, 0);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			callLater(kDeathFrames, kDie);
		}
		shot.set(Object::kFrame, -1);
	}

	void showBrokenDroid() {
		if (!_vm->testFlag(kFlagDroidGone))
			return;
		_vm->_objects.spawn(0x7852e, 185, 150);
		callLater(4, kSeeDroid);
	}

	void startWarning() {
		if (_vm->testFlag(kFlagWarned))
			return;
		callLater(10, kWarn);
		_vm->setVarByte(kVarInputBlocked, 0xff);
	}

public:
	Scene28(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		if (!obj)
			return false;

		switch (address) {
		case 0x780ba:
			showBrokenDroid();
			startWarning();
			return true;
		case kSeeDroid:
			_vm->queueSpeech(kFlagUnluckyDroid, 0x78432);
			return true;
		case kWarn:
			// One of the sentinels speaks first
			_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
			_vm->_interface.setSpeaker(Common::Point(180, 24), 32, 48);
			_vm->_interface.speak(0x801f, true);
			_vm->setFlag(kFlagWarned);
			_vm->_interface.talk(0, true, true);
			return true;

		// The droid asks for its message
		case 0x780c4:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->_objects.spawn(0x78550, 217, 182);
			_vm->setVar(kVarMusicOverride, kDroidMusic);
			return true;
		case 0x780e4:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->_objects.spawn(0x7847a, 217, 182);
			_vm->setFlag(kFlagDroidGone);
			_vm->setVar(kVarMusicOverride, kDroidMusic);
			return true;
		case 0x78154:
			_vm->playMusic(kWarningMusic);
			return true;
		case 0x7833a:
			_vm->changeScene(27, 1);
			return true;
		case 0x7834a:	// Only its batteries are left
			_vm->writeWord(kBatteries + 6, kThisScene);
			_vm->changeScene(27, 4);
			return true;

		// The sentinels
		case 0x78160:
			for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
				if (_vm->_objects.get(i) == obj)
					_vm->writeLong(kRightSentinel, i);
			}
			return true;
		case 0x78168:
			watch(*obj);
			return true;
		case 0x782a4:
			updateShot(*obj);
			return true;
		case kDie:
			// Boris may come back here, unlike in the original
			_vm->setFlag(-kFlagUnderFire);
			_vm->gameOver(0x803c, 0x7856e, 59, 88);
			return true;

		case 0x783fe:
			_vm->changeScene(27, 2);
			return true;
		case 0x7840e:
			_vm->changeScene(29, 0);
			return true;
		default:
			return false;
		}
	}
};

/** The civic square of Coros. The Baron waits there, and Boris sees where he got his orders */
class Scene29 : public SceneLogic {
private:
	enum {
		kBaronMusic = 29, kSquareMusic = 24,
		kFlagBaronMet = 98, kFlagBaronBeaten = 99,
		kFrameBaronDown = 148,
		kBaronsThing = 0xe974,

		// The vision
		kVisionPalette = 51280, kVisionPicture = 52586, kVisionAnimations = 60024,
		kVisionFrames = 112, kTextVision = 0x800b,

		// Later calls
		kMeetBaron = 0x780b4, kThankBaron = 0x78142, kSeeVision = 0x781b2
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void walkTo(uint32 waypoints) {
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarLong(kVarWaypoints, waypoints);
	}

	/** The Baron sees Boris in spite of the cloak, and it stops working */
	void uncover() {
		Object &hero = _vm->_objects.hero();
		if (!_vm->getVar(kVarInvisible))
			return;
		_vm->_interface.setSpeaker(Common::Point(110, 120), 32, 48);
		_vm->_interface.speak(0x800a, true);
		_vm->setVar(kVarInvisible, 0);
		hero.set(Object::kFlags, hero.get(Object::kFlags) & ~Object::kShadow);
	}

	void seeVision() {
		const Common::ScopedPtr<Background> picture(new Background(_vm->_background));
		const Common::ScopedPtr<BackgroundAnimations> animations(new BackgroundAnimations(_vm->_animations));
		const uint32 list = _vm->getVarLong(kVarAnimations);
		Common::Array<Object> objects;
		for (int i = 0; i < ObjectManager::kObjectCount; ++i)
			objects.push_back(*_vm->_objects.get(i));

		_vm->setVarByte(kVarCursorHidden, 0xff);
		_vm->loadPalette(kVisionPalette);
		_vm->loadPicture(kVisionPicture);
		_vm->_animations.load(_vm->loadAnimations(kVisionAnimations));
		_vm->setVarLong(kVarAnimations, 0);
		for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
			_vm->_objects.get(i)->set(Object::kFrame, -1);
			_vm->_objects.get(i)->setLong(Object::kUpdate, 0);
			_vm->_objects.get(i)->setLong(Object::kScript, 0);
		}
		Object &hero = _vm->_objects.hero();
		hero.set(Object::kFlags, hero.get(Object::kFlags) | Object::kHidden);
		hero.setLong(Object::kUpdate, 0);
		hero.setLong(Object::kScript, 0);

		_vm->skipFrame();
		_vm->fadeIn();
		_vm->_interface.showText(kTextVision);
		for (int i = 0; i < kVisionFrames && !_vm->interrupted(); ++i) {
			_vm->skipFrame();
			_vm->waitFrames(2);
		}
		_vm->waitFrames(20);

		for (int i = 0; i < ObjectManager::kObjectCount; ++i)
			*_vm->_objects.get(i) = objects[i];
		_vm->_background = *picture;
		if (_vm->isDOS())
			_vm->loadAnimations(0);
		_vm->_animations = *animations;
		_vm->setVarLong(kVarAnimations, list);
		_vm->loadPalette(_vm->_scene.headerLong(0));
		_vm->setVarByte(kVarCursorHidden, 0);
		_vm->skipFrame();
		_vm->fadeIn();
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->playMusic(kSquareMusic);
	}

public:
	Scene29(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x78092:
			if (!_vm->testFlag(kFlagBaronMet)) {
				_vm->setVarByte(kVarInputBlocked, 0xff);
				callLater(4, kMeetBaron);
			}
			return true;
		case kMeetBaron:
			_vm->setFlag(kFlagBaronMet);
			_vm->_interface.runAction(0);
			return true;
		case 0x780cc:
			_vm->playMusic(kBaronMusic);
			return true;
		case 0x78168:
			uncover();
			return true;
		case 0x781a4:
			callLater(0, kSeeVision);
			return true;
		case kSeeVision:
			seeVision();
			return true;

		// Boris takes what the Baron has lost
		case 0x780d8:
			walkTo(0x787ea);
			return true;
		case 0x780ea:
			_vm->_interface.runAction(1);
			return true;
		case 0x780f6: {
			walkTo(0x787f8);
			Object *baron = _vm->_objects.findByFrame(kFrameBaronDown);
			if (baron) {
				baron->setLong(Object::kScript, 0x78702);
				baron->setLong(Object::kScriptTimer, 0);
			}
			_vm->_interface.addItem(kBaronsThing, _vm->readLong(kBaronsThing - 4));
			_vm->setFlag(kFlagBaronBeaten);
			callLater(0, kThankBaron);	// When everybody is drawn
			return true;
		}
		case kThankBaron:
			_vm->_interface.heroSay(0x800c);
			return true;
		case 0x78152:
			_vm->setVarByte(kVarInputBlocked, 0);
			return true;

		case 0x78158:
			_vm->changeScene(28, 3);
			return true;
		case 0x7832c:
			if (!obj)
				return false;
			updateBattle(_vm, *obj, 0x7842a, 0x78448, 0x78466);
			return true;
		default:
			return false;
		}
	}
};

/** The back street of Coros. Droids guard the wall in front of the old passages below the city */
class Scene30 : public SceneLogic {
private:
	enum {
		kDroidsMusic = 31, kBaronMusic = 32,
		kFlagHasChip = 99, kFlagWallOpen = 100,
		kFrameWall = 116, kFrameDroid = 146, kFrameDroidFollows = 148,
		kDroidCount = 4, kDroidAreas = 0x784e2, kDroidAreaSize = 16, kTextFriendlyDroid = 0x801c,

		// Items, by their addresses in the inventory
		kPoweredGem = 0xe9d4, kEmptyGem = 0xe954,

		// Memory of the scene
		kDroid = 0x7809e,

		// Later calls
		kDoshivExplains = 0x7814c, kFlee = 0x7821c
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void startScript(Object *obj, uint32 script) {
		if (!obj)
			return;
		obj->setLong(Object::kScript, script);
		obj->setLong(Object::kScriptTimer, 0);
	}

	/** There is a hole in the wall now */
	Object *breakWall() {
		Object *wall = _vm->_objects.findByFrame(kFrameWall);
		if (wall)
			wall->set(Object::kFlags, wall->get(Object::kFlags) | 0xff00);
		return _vm->_objects.spawn(0x7840c, 205, 154);
	}

	void enter() {
		if (_vm->testFlag(kFlagWallOpen)) {
			Object *hole = breakWall();
			if (hole) {
				hole->setLong(Object::kScript, 0);
				hole->set(Object::kFlags, hole->get(Object::kFlags) + 2);
			}
			Object *droid = _vm->_objects.findByFrame(kFrameDroid);
			if (droid) {
				droid->setLong(Object::kPathY, 0);
				droid->set(Object::kX, droid->get(Object::kX) - 96);
				droid->set(Object::kFlags, droid->get(Object::kFlags) + 1);
			}
		}
		if (_vm->testFlag(kFlagHasChip)) {
			// The droids think that Boris is the Baron
			for (int i = 0; i < kDroidCount; ++i)
				_vm->writeWord(kDroidAreas + i * kDroidAreaSize + 8, kTextFriendlyDroid);
			Object *droid = _vm->_objects.findByFrame(kFrameDroid);
			if (droid)
				droid->set(60, 0);
		}
	}

	/** The droid shoots at the wall, and the cloaking device has lost its power */
	void obey() {
		const uint32 num = _vm->readLong(kDroid);
		if (num > 0 && num < ObjectManager::kObjectCount)
			startScript(_vm->_objects.get(num), 0x785a8);
		_vm->setFlag(kFlagWallOpen);
		_vm->_interface.replaceItem(kPoweredGem, kEmptyGem);
	}

public:
	Scene30(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x780a2:
			enter();
			return true;
		case 0x780a8:	// Together with Doshiv
			enter();
			_vm->_objects.spawn(0x7830c, 24, 141);
			return true;
		case 0x78142:
			callLater(0, kDoshivExplains);
			return true;
		case kDoshivExplains:
			_vm->_interface.heroSay(0x8001);
			_vm->_interface.heroSay(0x801f);
			return true;

		// The droids
		case 0x780c2:
			_vm->playMusic(kDroidsMusic);
			return true;
		case 0x78160:
			for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
				if (_vm->_objects.get(i) == obj)
					_vm->writeLong(kDroid, i);
			}
			return true;
		case 0x78168:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case 0x7816e:
			obey();
			return true;
		case 0x781c6:
			breakWall();
			return true;
		case 0x7825e:
			_vm->gameOver(0x8020, 0x784c0, 59, 88);
			return true;

		// Boris goes through the wall, and the Baron follows him
		case 0x78204:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarOnWaypoints, 0xff);
			callLater(32, kFlee);
			return true;
		case kFlee:
			_vm->_interface.heroSay(0x801e);
			_vm->_interface.runAction(3);
			return true;
		case 0x780ce:
			_vm->playMusic(kBaronMusic);
			return true;
		case 0x781ea:
			startScript(_vm->_objects.findByFrame(kFrameDroidFollows), 0x786aa);
			return true;
		case 0x78236:
			_vm->changeScene(31, 0);
			return true;

		case 0x7824e:
			_vm->changeScene(27, 3);
			return true;
		case 0x78272:
			if (!obj)
				return false;
			updateBattle(_vm, *obj, 0x78466, 0x78484, 0x784a2);
			return true;
		default:
			return false;
		}
	}
};

/**
 * The old passages below Coros, a row of screens. Three droids follow the chip of the Baron
 * until Boris throws it to the lizard at the end.
 */
class Scene31 : public SceneLogic {
private:
	enum {
		kPassageMusic = 33, kLizardMusic = 35,
		kFlagHasChip = 99, kFlagRockGone = 101, kFlagDroidCrushed = 102, kFlagDoorOpen = 103, kFlagHidden = 104,
		kFlagDoorChecked = 105, kFlagRockFalls = 106, kFlagInRecess = 107, kFlagLizardRoom = 112, kFlagDroidLured = 113,
		kFlagBehindTail = 114, kFlagLizardFights = 115, kFlagChipThrown = 116, kFlagVentUsed = 118,
		kFlagHasBattery = 147, kFlagLizardSeen = 149,

		kFrameDroidLeft = 147, kFrameRock = 184, kFrameDoor = 200, kFrameBattery = 208, kFrameLedge = 214,
		kFrameCaughtInPassage = 215, kFrameCaughtByLizard = 217,

		kWait = 60, kDroidTurnTime = 32, kDroidPauseTime = 1000,
		kSharedFrames = 151,	// Sprites that the room of the lizard does not replace
		kLizardScreen = 15, kPassageFloor = 123, kLizardFloor = 165,

		// Items, by their addresses in the inventory
		kChip = 0xe974, kBatteryHere = 0x7964c, kBattery = 0xe9b4,

		// Positions after the block of the scene
		kLizardPalette = 134900, kLizardPicture = 137092, kLizardAnimations = 162076, kLizardSprites = 166182,

		// Lists of the scene
		kLizardObjects = 0x7939e, kLizardHotspots = 0x7a692, kLizardTriggers = 0x792ea,
		kTriggersDoorOpen = 0x79244, kTriggersDoorShut = 0x7926e, kWaypoints = 0x780d2, kScreenTable = 0x790bc,
		kDroid = 0x7956c, kDeath = 0x7960a, kDeathFrame = 0x79610,

		// Memory of the scene. Objects are stored by their numbers
		kRockObject = 0x780aa, kLizardObject = 0x780ae, kChipObject = 0x780b2,

		// Later calls
		kStart = 0x78272, kDescribeLizard = 0x7835a, kStayInRecess = 0x7856e, kStayBehindTail = 0x787de,
		kDoorOpens = 0x78784, kDoorCloses = 0x7878e,
		kWaitInRecess = 0x78578, kWaitBehindTail = 0x787ec, kFinishAction = 0x8a14,
		kHitByLizard = 0x78fa8, kPieceLands = 0x78e9a
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	void startScript(Object *obj, uint32 script) {
		if (!obj)
			return;
		obj->setLong(Object::kScript, script);
		obj->setLong(Object::kScriptTimer, 0);
	}

	void remember(uint32 address, const Object *obj) {
		uint32 result = 0;
		for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
			if (_vm->_objects.get(i) == obj)
				result = i;
		}
		_vm->writeLong(address, result);
	}

	Object *recall(uint32 address) {
		const uint32 num = _vm->readLong(address);
		return num > 0 && num < ObjectManager::kObjectCount ? _vm->_objects.get(num) : nullptr;
	}

	void removeLastSpawned() {
		Object *obj = _vm->_objects.lastSpawned();
		if (obj)
			obj->set(Object::kFrame, -1);
	}

	// Screens

	/** The droids and the passages do not form a circle although the table of screens does */
	void enterPassage() {
		_vm->setVarByte(kVarNoWrapping, 0xff);
		_vm->setVar(kVarForcedY, kPassageFloor);
		_vm->writeWord(kDeathFrame, kFrameCaughtInPassage);
	}

	/** Boris only comes here once. If the droids have caught him, he starts again */
	void forgetChase() {
		static const byte kFlags[] = {
			kFlagRockGone, kFlagDroidCrushed, kFlagDoorOpen, kFlagHidden, kFlagDoorChecked, kFlagRockFalls, kFlagLizardRoom,
			kFlagDroidLured, kFlagBehindTail, kFlagLizardFights, kFlagChipThrown
		};
		for (int i = 0; i < ARRAYSIZE(kFlags); ++i)
			_vm->setFlag(-kFlags[i]);
		if (_vm->testFlag(kFlagHasChip) && !_vm->_interface.hasItem(kChip))
			_vm->_interface.addItem(kChip, _vm->readLong(kChip - 4));
	}

	bool isLizardRoom() const { return _vm->getVarLong(kVarHotspots) == kLizardHotspots; }

	void loadLizardSprites() {
		if (!_vm->loadSprites(kLizardSprites, kSharedFrames))
			warning("The lizard has no sprites");
		_vm->loadPalette(kLizardPalette);
	}

	void showLizardRoom() {
		loadLizardSprites();
		if (!_vm->loadPicture(kLizardPicture))
			warning("The lizard has no background");
		_vm->_objects.addObstacles();
		_vm->writeWord(kDeathFrame, kFrameCaughtByLizard);
		_vm->setVar(kVarForcedY, kLizardFloor);
		callLater(4, kDescribeLizard);
	}

	/** Boris falls through the ceiling */
	void fallIntoLizardRoom(Object &hero) {
		for (int i = 1; i < ObjectManager::kObjectCount; ++i)
			_vm->_objects.get(i)->reset();
		_vm->setVarLong(kVarObjectList, kLizardObjects);
		_vm->_objects.spawnSceneObjects();
		showLizardRoom();
		_vm->setVar(kVarMusicOverride, kLizardMusic);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setVarLong(kVarHotspots, kLizardHotspots);
		_vm->setVarLong(kVarTriggers, kLizardTriggers);
		_vm->setVarLong(kVarScreens, 0);
		hero.set(Object::kFrame, 139);
		startScript(&hero, 0x7a380);
	}

	void enterLizardRoom() {
		_vm->setVar(kVarHeroY, _vm->getVar(kVarHeroY) + 48);
		showLizardRoom();
		_vm->setFlag(kFlagLizardRoom);
		restoreAnimations();
		_vm->playMusic(kLizardMusic);
	}

	/** The last screen of the passages, which has two entrances */
	void leaveLizardRoom() {
		if (_vm->getVar(kVarHeroX) < 160)
			return;
		const SceneData &scene = _vm->_scene;
		if (!_vm->loadSprites(_vm->isDOS() ? 0 : scene.headerLong(0x08), kHeroFrames))
			warning("The passages have no sprites");
		_vm->loadPalette(scene.headerLong(0));
		_vm->_animations.load(ByteArray());
		_vm->setVar(kVarHeroY, _vm->getVar(kVarHeroY) - 48);
		_vm->setVar(kVarForcedY, kPassageFloor);
		_vm->setFlag(-kFlagLizardRoom);
		_vm->playMusic(kPassageMusic);
		_vm->writeWord(kDeathFrame, kFrameCaughtInPassage);
	}

	/** Some passages lead to another row of screens */
	void takeBranch(int screen, int x, int y) {
		enum { kScreenSize = 20 };
		const uint32 entry = kScreenTable + screen * kScreenSize;
		_vm->setVarLong(kVarTriggers, _vm->readLong(entry + 12));
		_vm->showScreen(screen, _vm->readLong(entry), _vm->readLong(entry + 4), _vm->readLong(entry + 8));
		_vm->setVar(kVarHeroX, x);
		_vm->setVar(kVarHeroY, y);
	}

	void moveToNextScreen(int x, int y) {
		_vm->changeScreen(0);
		_vm->setVar(kVarHeroX, x);
		_vm->setVar(kVarHeroY, y);
	}

	// Places to hide

	/** Boris stays where he is until the player clicks */
	bool isDisturbed() {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		return _vm->clicked() || _vm->rightClicked();
	}

	void leaveHidingPlace(Object &hero, uint32 script, int flag) {
		_vm->_walker.reset();	// The click has no other meaning
		startScript(&hero, script);
		hero.setLong(Object::kUpdate, kFinishAction);
		_vm->setFlag(-flag);
	}

	// Rock and door

	void dropRock() {
		startScript(_vm->_objects.findByFrame(kFrameRock), 0x79afe);
		_vm->setFlag(kFlagRockGone);
		_vm->setFlag(kFlagRockFalls);
	}

	void updateRock(Object &rock) {
		remember(kRockObject, &rock);
		rock.set(Object::kFlags, rock.get(Object::kFlags) | Object::kPersistent);
		if (rock.get(Object::kY) >= 400) {
			_vm->setFlag(-kFlagRockFalls);
			rock.set(Object::kFrame, -1);
			return;
		}
		const int time = rock.get(Object::kPathXRepeat) - 1;
		rock.set(Object::kPathXRepeat, time < 0 ? 2 : time);
		if (time < 0)
			_vm->_objects.spawn(0x7954e, rock.get(Object::kX) + 24, rock.get(Object::kY) + 24);
	}

	void placeDoor() {
		// The wall hides the door when it slides aside
		for (int y = 70; y < 134; ++y)
			memset(_vm->_background._farMask + y * kScreenWidth + 16, 1, 59);
		Object *door = _vm->_objects.lastSpawned();
		if (door && _vm->testFlag(kFlagDoorOpen)) {
			door->set(Object::kX, door->get(Object::kX) - 52);
			_vm->setVarLong(kVarTriggers, kTriggersDoorOpen);
		}
	}

	void moveDoor() {
		const bool wasSet = _vm->testFlag(kFlagDoorOpen);
		_vm->setFlag(wasSet ? -kFlagDoorOpen : (int)kFlagDoorOpen);
		startScript(_vm->_objects.findByFrame(kFrameDoor), wasSet ? 0x79c2e : 0x79c16);
		callLater(25, wasSet ? kDoorCloses : kDoorOpens);
	}

	// Droids

	void sendDroids(Object &source) {
		enum { kInterval = 500 };
		if (source.get(Object::kPathXRepeat) + 1 < kInterval) {
			source.set(Object::kPathXRepeat, source.get(Object::kPathXRepeat) + 1);
			return;
		}
		source.set(Object::kPathXRepeat, 0);
		source.set(Object::kPathYRepeat, source.get(Object::kPathYRepeat) - 1);
		if (source.get(Object::kPathYRepeat) < 0) {
			source.set(Object::kFrame, -1);
			return;
		}
		Object *droid = _vm->_objects.spawn(kDroid, source.get(Object::kX) - 16, 78);
		if (droid)
			droid->set(kWait, kDroidTurnTime);
	}

	/** The falling rock takes the droid with it */
	void checkRock(Object &droid) {
		const Object *rock = _vm->testFlag(kFlagRockFalls) ? recall(kRockObject) : nullptr;
		if (!rock || ABS(rock->get(Object::kX) - droid.get(Object::kX)) > 32 || rock->get(Object::kY) + 40 < droid.get(Object::kY))
			return;
		droid.set(Object::kSpeedX, 0);
		droid.set(Object::kSpeedY, 0);
		droid.setLong(Object::kPathX, 0);
		droid.setLong(Object::kPathY, 0);
		droid.setLong(Object::kUpdate, 0);
		startScript(&droid, 0x79b38);
	}

	void catchHero(const Object &droid) {
		if (_vm->testFlag(kFlagDroidLured) || _vm->testFlag(kFlagBehindTail))
			return;
		const Object &hero = _vm->_objects.hero();
		const int x = hero.get(Object::kX), y = hero.get(Object::kY), left = droid.get(Object::kX) + 8, top = droid.get(Object::kY);
		if (x + 32 >= left && x <= left + 32 && y + 48 >= top && y <= top + 48)
			_vm->gameOver(0x8038, kDeath, 59, 86);
	}

	void updateDroid(Object &droid) {
		checkRock(droid);
		catchHero(droid);
		if (droid.get(kWait) >= 0) {
			droid.set(kWait, droid.get(kWait) - 1);
			return;
		}

		const int position = _vm->getVar(kVarScreen) * kScreenWidth + droid.get(Object::kX);
		if (position < 0 || position / kScreenWidth > kLizardScreen + 1)
			return;
		uint32 list = _vm->readLong(kWaypoints + position / kScreenWidth * 4);
		if (!list)
			return;
		for (; (int16)_vm->readWord(list) >= 0; list += 6) {
			if (_vm->readWord(list) != position % kScreenWidth)
				continue;
			droid.set(kWait, kDroidTurnTime);
			_vm->callRoutine(_vm->readLong(list + 2), &droid);
			return;
		}
	}

	/** The droid only turns when it comes from one side */
	void turnDroid(Object &droid, bool fromLeft) {
		const int speed = droid.get(Object::kSpeedX);
		if (fromLeft ? speed <= 0 : speed >= 0)
			return;
		droid.set(Object::kSpeedX, 0);
		startScript(&droid, fromLeft ? 0x79ca0 : 0x79cb6);
	}

	void raiseDroid(Object &droid, uint32 script) {
		droid.set(Object::kSpeedX, 0);
		droid.set(Object::kSpeedY, -1);
		droid.setLong(Object::kPathX, 0x79c86);
		droid.setLong(Object::kPathXRepeat, 0);
		startScript(&droid, script);
	}

	void lowerDroid(Object &droid) {
		droid.set(Object::kSpeedX, 0);
		droid.set(Object::kSpeedY, 1);
		droid.setLong(Object::kPathX, 0x79cf2);
		droid.setLong(Object::kPathXRepeat, 0);
		startScript(&droid, 0x79ccc);
	}

	/** Scripts for both directions, in which the droid stops and looks around */
	void stopDroid(Object &droid, uint32 fromLeft, uint32 fromRight) {
		const bool goesLeft = droid.get(Object::kSpeedX) < 0;
		droid.set(Object::kSpeedX, 0);
		startScript(&droid, goesLeft ? fromRight : fromLeft);
	}

	/** Go on in the direction of Boris */
	void followHero(Object &droid, uint32 left, uint32 right) {
		startScript(&droid, _vm->_objects.hero().get(Object::kX) < droid.get(Object::kX) ? left : right);
		droid.set(kWait, kDroidTurnTime);
	}

	bool isHeroNear(const Object &droid) {
		return _vm->_objects.hero().get(Object::kX) - droid.get(Object::kX) < kScreenWidth;
	}

	/** Waypoints of the droids. Returns false for other addresses */
	bool guideDroid(uint32 address, Object &droid) {
		switch (address) {
		case 0x78a4a:
			if (droid.get(Object::kSpeedX) > 0)
				raiseDroid(droid, 0x79c60);
			return true;
		case 0x78a76:
			turnDroid(droid, true);
			return true;
		case 0x78a90:
			turnDroid(droid, false);
			return true;
		case 0x78aaa:
			if (droid.get(Object::kSpeedX) < 0)
				lowerDroid(droid);
			return true;
		case 0x78ad6:	// In front of the recess
			if (_vm->testFlag(kFlagDoorOpen) && isHeroNear(droid) && _vm->testFlag(kFlagHidden)) {
				droid.set(Object::kPathXRepeat, 1);
				stopDroid(droid, 0x79d0c, 0x79d54);
			}
			return true;
		case 0x78b64:	// In front of the door
			droid.set(Object::kPathXRepeat, droid.get(Object::kPathXRepeat) - 1);
			if (droid.get(Object::kPathXRepeat) >= 0)
				return true;
			if (_vm->testFlag(kFlagDoorOpen)) {
				droid.set(kWait, kDroidPauseTime);
				stopDroid(droid, 0x79de4, 0x79e04);
			} else {
				_vm->setFlag(kFlagDoorChecked);
			}
			return true;
		case 0x78bdc:	// At a branch
			if (_vm->getVar(kVarScreen) != 7 && !isHeroNear(droid)) {
				droid.set(kWait, kDroidPauseTime);
				stopDroid(droid, 0x79e94, 0x79eb4);
			}
			return true;
		case 0x78d54:	// The floor of the lizard room is lower
			if (_vm->testFlag(kFlagLizardFights))
				turnDroid(droid, true);
			else
				droid.set(Object::kY, droid.get(Object::kY) + (droid.get(Object::kSpeedX) < 0 ? -44 : 44));
			return true;
		case 0x78ddc:	// In front of the lizard
			if (!_vm->testFlag(kFlagBehindTail) || _vm->testFlag(kFlagLizardFights) || !_vm->testFlag(kFlagChipThrown)) {
				turnDroid(droid, true);
				return true;
			}
			raiseDroid(droid, 0x7a084);
			_vm->setFlag(kFlagDroidLured);
			_vm->setVarByte(kVarHeroLocked, 0xff);
			return true;
		default:
			return false;
		}
	}

	// The fight

	void eatChip() {
		const uint32 slot = _vm->getVarLong(kVarThrownItem);
		if (slot) {
			_vm->setVarLong(kVarThrownItem, 0);
			_vm->_interface.dropItem(_vm->readLong(slot));
		}
		Object *chip = recall(kChipObject);
		if (chip)
			chip->set(Object::kFrame, -1);
	}

	void startFight(Object &droid) {
		droid.setLong(Object::kUpdate, kHitByLizard);
		droid.set(Object::kFlags, 0x8002);
		startScript(recall(kLizardObject), 0x79f74);
		_vm->setFlag(kFlagLizardFights);
	}

	/** The animation of the lizard ends when it has bitten */
	void watchLizard(const Object &droid) {
		if (!droid.get(Object::kSpeedX))
			return;
		if (_vm->validAddress(BackgroundAnimations::kBase, 4))
			_vm->writeLong(BackgroundAnimations::kBase, 0);
		_vm->writeLong(kLizardObject, 0);
	}

	void explode(Object &droid) {
		droid.setByte(Object::kFlags + 1, 1);
		droid.setLong(12, 0x7965c);
		Object *smoke = _vm->_objects.spawn(0x795ca, droid.get(Object::kX) + 24, droid.get(Object::kY));
		if (smoke)
			smoke->set(Object::kPathYRepeat, -34);
	}

	/** The ceiling comes down, so nobody can go back */
	void caveIn() {
		enum { kRocks = 8 };
		_vm->setVarLong(kVarScreens, 0);
		Object *ledge = _vm->_objects.findByFrame(kFrameLedge);
		if (ledge) {
			ledge->setLong(Object::kPathY, 0x7a356);
			ledge->setLong(Object::kPathYRepeat, 0);
		}
		for (int i = 0; i < kRocks; ++i) {
			const int speed = 6 + _vm->getRandomNumber(3), y = -128 - (int)_vm->getRandomNumber(127);
			Object *rock = _vm->_objects.spawn(0x795ec, 32 + _vm->getRandomNumber(255), y);
			if (!rock)
				return;
			rock->set(Object::kSpeedY, speed);
			rock->set(Object::kFrame, rock->get(Object::kFrame) + _vm->getRandomNumber(1));
		}
	}

	void shakeScreen(Object &ledge) {
		const int time = ledge.get(Object::kPathYRepeat) + 1;
		ledge.set(Object::kPathYRepeat, time);
		if (time < 8)
			return;
		_vm->setVar(kVarScrollX, _vm->getRandomNumber(7));
		if (time == 24) {
			ledge.setLong(Object::kUpdate, 0);
			_vm->setVar(kVarScrollX, 0);
		}
	}

	void climbOut() {
		if (_vm->_interface.hasItem(kBatteryHere)) {
			_vm->_interface.replaceItem(kBatteryHere, kBattery);
			_vm->setFlag(kFlagHasBattery);
		}
		if (!_vm->_objects.findByFrame(kFrameBattery))
			_vm->setFlag(kFlagHasBattery);
		_vm->changeScene(33, _vm->testFlag(kFlagVentUsed) ? 6 : 0);
	}

public:
	Scene31(UniverseEngine *vm) : SceneLogic(vm) {}

	void restoreAnimations() override {
		if (_vm->testFlag(kFlagLizardRoom))
			_vm->_animations.load(_vm->loadAnimations(kLizardAnimations));
	}

	void restore() override {
		if (!isLizardRoom())
			return;
		loadLizardSprites();
		// The way back is blocked
		if (_vm->testFlag(kFlagLizardFights) || !_vm->testFlag(kFlagLizardRoom))
			_vm->setVarLong(kVarScreens, 0);
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		// Entrances
		case 0x78250:
			forgetChase();
			enterPassage();
			callLater(4, kStart);
			return true;
		case kStart:
			_vm->_interface.heroSay(0x8032);
			return true;
		case 0x78282:
			if (obj)
				fallIntoLizardRoom(*obj);
			return true;
		case 0x78828:
			if (_vm->getVar(kVarHeroX) <= 8)
				_vm->gameOver(0x8038, kDeath, 59, 92);
			return true;

		// Ways between the screens
		case 0x783e4:
			_vm->_interface.runAction(0);
			return true;
		case 0x7842c:
			_vm->_interface.runAction(1);
			return true;
		case 0x784b2:
			_vm->_interface.runAction(2);
			return true;
		case 0x7852c:
			_vm->_interface.runAction(3);
			return true;
		case 0x78538:
			_vm->_interface.runAction(4);
			return true;
		case 0x7863c:
			_vm->_interface.runAction(6);
			return true;
		case 0x78efa:
			_vm->_interface.runAction(10);
			return true;
		case 0x783f0:
			moveToNextScreen(96, 191);
			return true;
		case 0x78648:
			moveToNextScreen(272, -21);
			return true;
		case 0x78406:
			_vm->queueSpeech(108, 0x790ac);
			_vm->setVarLong(kVarWaypoints, 0);
			return true;
		case 0x7841a:
			_vm->queueSpeech(109, 0x790b0);
			return true;
		case 0x78526:
			_vm->setVarLong(kVarWaypoints, 0);
			return true;
		case 0x78438:
			if (obj)
				obj->set(Object::kFrame, 27);
			takeBranch(_vm->getVar(kVarScreen) == 3 ? 9 : 6, 160, 106);
			return true;
		case 0x784be:
			if (obj)
				obj->set(Object::kFrame, 171);
			if (_vm->getVar(kVarScreen) == 9)
				takeBranch(3, 80, 90);
			else
				takeBranch(12, 160, 90);
			return true;
		case 0x78c1a:
			enterLizardRoom();
			return true;
		case 0x78cca:
			leaveLizardRoom();
			return true;
		case kDescribeLizard:
			if (!_vm->testFlag(kFlagLizardSeen)) {
				_vm->_interface.showText(0x8018);
				_vm->setFlag(kFlagLizardSeen);
			}
			return true;

		// The recess
		case 0x78544:
			_vm->queueSpeech(kFlagInRecess, 0x790a8);
			_vm->setFlag(kFlagHidden);
			callLater(0, kStayInRecess);
			return true;
		case kStayInRecess:
			_vm->_objects.hero().setLong(Object::kUpdate, kWaitInRecess);
			return true;
		case kWaitInRecess:
			if (obj && isDisturbed()) {
				leaveHidingPlace(*obj, 0x79a72, kFlagHidden);
				_vm->setVar(kVarForcedDirection, 16);
				_vm->setVar(kVarDirection, 16);
			}
			return true;

		// The rock
		case 0x785b8:
			dropRock();
			return true;
		case 0x785ea:
			if (obj)
				updateRock(*obj);
			return true;
		case 0x7865e:
			remember(kRockObject, _vm->_objects.lastSpawned());
			if (_vm->testFlag(kFlagRockGone))
				removeLastSpawned();
			return true;
		case 0x7867a:
			if (!_vm->testFlag(kFlagRockGone))
				removeLastSpawned();
			else if (_vm->testFlag(kFlagDroidCrushed) && _vm->_objects.lastSpawned())
				_vm->_objects.lastSpawned()->set(Object::kY, 86);
			return true;
		case 0x786ae:
			if (!_vm->testFlag(kFlagDroidCrushed))
				removeLastSpawned();
			return true;
		case 0x789d0:
			_vm->setFlag(kFlagDroidCrushed);
			return true;

		// The door
		case 0x786ca:
			placeDoor();
			return true;
		case 0x78710:
			moveDoor();
			return true;
		case kDoorOpens:
			_vm->setVarLong(kVarTriggers, kTriggersDoorOpen);
			return true;
		case kDoorCloses:
			_vm->setVarLong(kVarTriggers, kTriggersDoorShut);
			return true;

		// The droids
		case 0x7885a: {
			Object *source = _vm->_objects.lastSpawned();
			if (source) {
				source->set(Object::kPathXRepeat, 250);
				source->set(Object::kPathYRepeat, 3);
			}
			return true;
		}
		case 0x7886c:
			if (obj)
				sendDroids(*obj);
			return true;
		case 0x788ba:
			if (obj)
				updateDroid(*obj);
			return true;
		case 0x78b3e:
			if (obj)
				followHero(*obj, 0x79dc0, 0x79dd2);
			return true;
		case 0x78bb6:
			if (obj)
				followHero(*obj, 0x79e70, 0x79e82);
			return true;

		// Behind the tail of the lizard
		case 0x78798: {
			_vm->setVarByte(kVarSavedBlocked, 0xff);
			_vm->queueSpeech(110, 0x790b4);
			_vm->setFlag(kFlagBehindTail);
			callLater(0, kStayBehindTail);
			Object *lizard = recall(kLizardObject);
			if (lizard && !lizard->getLong(Object::kScript))
				startScript(lizard, 0x79f20);
			return true;
		}
		case kStayBehindTail:
			_vm->_objects.hero().setLong(Object::kUpdate, kWaitBehindTail);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;
		case kWaitBehindTail:
			if (obj && isDisturbed()) {
				leaveHidingPlace(*obj, 0x7a04e, kFlagBehindTail);
				_vm->setVarByte(kVarHeroLocked, 0);
				_vm->setVarByte(kVarSavedBlocked, 0);
			}
			return true;

		// The chip
		case 0x78db0:
			_vm->setFlag(kFlagChipThrown);
			return true;
		case 0x78848:
			_vm->queueSpeech(111, 0x790b8);
			return true;
		case 0x78d7a:
			if (obj) {
				remember(kChipObject, obj);
				const int time = (obj->get(Object::kPathXRepeat) + 1) & 3;
				obj->set(Object::kPathXRepeat, time);
				if (!time)
					obj->set(Object::kSpeedY, obj->get(Object::kSpeedY) + 1);
			}
			return true;
		case 0x78dbe:
			eatChip();
			return true;

		// The lizard and the droid
		case 0x78d92:
			remember(kLizardObject, _vm->_objects.lastSpawned());
			return true;
		case 0x78d9c:
			startScript(recall(kLizardObject), 0x79f34);
			return true;
		case 0x78e40:
			if (obj)
				startFight(*obj);
			return true;
		case kHitByLizard:
			if (obj)
				watchLizard(*obj);
			return true;
		case 0x78e74:
			if (obj) {
				const int time = obj->get(Object::kPathYRepeat) + 1;
				obj->set(Object::kPathYRepeat, time);
				if (time == 19) {
					obj->set(Object::kPathYRepeat, 0);
					obj->set(Object::kSpeedX, -1);
					obj->set(Object::kSpeedY, -1);
					obj->setLong(Object::kUpdate, kPieceLands);
				}
			}
			return true;
		case kPieceLands:
			if (obj) {
				const int time = (obj->get(Object::kPathYRepeat) + 1) & 7;
				obj->set(Object::kPathYRepeat, time);
				if (time)
					return true;
				obj->set(Object::kSpeedY, obj->get(Object::kSpeedY) + 1);
				if (obj->get(Object::kSpeedY) == 2) {
					obj->set(Object::kSpeedX, 0);
					obj->set(Object::kSpeedY, 0);
					obj->setLong(Object::kScript, 0);
					obj->setLong(Object::kUpdate, 0);
				}
			}
			return true;
		case 0x78ec4:
			if (obj)
				explode(*obj);
			return true;
		case 0x7900c:
			caveIn();
			return true;
		case 0x78f7a:
			if (obj)
				shakeScreen(*obj);
			return true;
		case 0x78fc2:
			_vm->setVarLong(kVarTriggers, kLizardTriggers);
			_vm->setVarByte(kVarHeroLocked, 0);
			_vm->setVarByte(kVarInputBlocked, 0);
			return true;
		case 0x79092:
			if (_vm->testFlag(kFlagHasBattery))
				removeLastSpawned();
			return true;

		// Up to the vent
		case 0x78fd4:
			if (_vm->testFlag(kFlagLizardFights)) {
				_vm->setVarByte(kVarHeroOrder, 0xff);
			} else {
				_vm->_interface.heroSay(0x802c);
				_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
				_vm->setVarByte(kVarInputBlocked, 0);
				_vm->setVarByte(kVarOnWaypoints, 0);
			}
			return true;
		case 0x78f06:
			climbOut();
			return true;
		default:
			return obj && guideDroid(address, *obj);
		}
	}
};

/** The rebels attack Coros: ships pass, and explosions light up the sky */
static void updateSkyBattle(UniverseEngine *vm, Object &battle, uint32 explosion, uint32 shipToRight, uint32 shipToLeft,
		int shipLeft = -20, int shipRight = 340, int left = 0, int explosionMask = 255) {
	const int kCounter = Object::kPathXRepeat;
	battle.set(kCounter, battle.get(kCounter) - 1);
	if (battle.get(kCounter) >= 0)
		return;
	battle.set(kCounter, 16 + vm->getRandomNumber(31));
	if (vm->getRandomNumber(7)) {
		vm->_objects.spawn(explosion, left + vm->getRandomNumber(explosionMask), vm->getRandomNumber(31));
		return;
	}
	const int y = vm->getRandomNumber(31);
	if (y & 1)
		vm->_objects.spawn(shipToLeft, shipRight, y);
	else
		vm->_objects.spawn(shipToRight, shipLeft, y);
}

/** The roof of the citadel. A guard shoots at the hatch, so Boris needs his cloaking device to climb out */
class Scene33 : public SceneLogic {
private:
	enum {
		kFlagRebelDead = 117, kFlagHatchUsed = 118, kFlagSecondHalf = 119,
		kFrameRebel = 111, kNear = 64, kShotTime = 32,

		// Fields of objects
		kCounter = Object::kPathXRepeat, kShots = Object::kPathYRepeat,

		// Lists of the scene
		kHotspots = 0x7891a, kHotspotSize = 22, kFirstHotspotX = 24, kBehindAreas = 0x78820,
		kWholePicture = 0x780da, kHatchFrames = 0x780f6, kRebelArea = 0x786d0, kRubble = 0x78636,

		// Memory of the scene. Objects are stored by their numbers
		kHatch = 0x780e4, kBoris = 0x780e8, kGuard = 0x780ec, kShotCount = 0x780f0, kRebel = 0x780f2,

		kMirroredAnimations = 40024,	// Position after the block of the scene
		kSurprise = 0x78142	// Later call
	};

	void startScript(Object *obj, uint32 script) {
		if (!obj)
			return;
		obj->setLong(Object::kScript, script);
		obj->setLong(Object::kScriptTimer, 0);
	}

	void remember(uint32 address, const Object *obj) {
		uint32 result = 0;
		for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
			if (_vm->_objects.get(i) == obj)
				result = i;
		}
		_vm->writeLong(address, result);
	}

	Object *recall(uint32 address) {
		const uint32 num = _vm->readLong(address);
		return num > 0 && num < ObjectManager::kObjectCount ? _vm->_objects.get(num) : nullptr;
	}

	bool isInvisible() const { return _vm->getVar(kVarInvisible) != 0; }

	// The two halves of the roof show the same picture

	bool isMirrored() const { return _vm->readWord(kHotspots) != kFirstHotspotX; }

	void mirrorAreas() {
		for (uint32 spot = kHotspots; (int16)_vm->readWord(spot) >= 0; spot += kHotspotSize)
			_vm->writeWord(spot, kScreenWidth - _vm->readWord(spot) - _vm->readWord(spot + 4));
		for (uint32 area = kBehindAreas; (int16)_vm->readWord(area) >= 0; area += 8) {
			const int left = _vm->readWord(area);
			_vm->writeWord(area, kScreenWidth - _vm->readWord(area + 4));
			_vm->writeWord(area + 4, kScreenWidth - left);
		}
	}

	void spawnList(uint32 list) {
		_vm->setVarLong(kVarObjectList, list);
		_vm->_objects.spawnSceneObjects();
		_vm->setVarLong(kVarObjectList, 0);
		_vm->_objects.addObstacles();
	}

	void enterUnderFire() {
		spawnList(0x78852);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->setFlag(-kFlagSecondHalf);
		if (!isInvisible()) {
			_vm->setVar(kVarDelay, 45);
			_vm->setVarLong(kVarDelayedCall, kSurprise);
		}
	}

	void enterFirstHalf() {
		_vm->setFlag(-kFlagSecondHalf);
		_vm->_objects.spawn(kRubble, 114, 128);
	}

	void enterSecondHalf() {
		_vm->setFlag(kFlagSecondHalf);
		_vm->mirrorBackground(kWholePicture);
		mirrorAreas();
		restoreAnimations();
		spawnList(0x78872);
		_vm->setVarLong(kVarExitZones, 0x788a6);
		_vm->setVarLong(kVarScreens, 0x788bc);
		if (_vm->testFlag(kFlagRebelDead)) {
			killRebel();
			Object *rebel = findRebel();
			if (rebel)
				rebel->setLong(Object::kScript, 0);
		}
	}

	// The guard

	void updateGuard(Object &guard) {
		remember(kGuard, &guard);
		guard.set(kCounter, guard.get(kCounter) - 1);
		if (guard.get(kCounter) >= 0)
			return;
		startScript(&guard, 0x78748);
		guard.set(kCounter, kShotTime);
		guard.set(kShots, guard.get(kShots) + 1);
		_vm->writeWord(kShotCount, guard.get(kShots));
	}

	/** The hatch protects Boris from a few shots only */
	void hitHatch() {
		enum { kLastShot = 6 };
		Object *hatch = recall(kHatch);
		if (!hatch)
			return;
		const int state = _vm->readWord(kShotCount) & ~1;
		if (state < kLastShot) {
			hatch->set(Object::kFrame, _vm->readWord(kHatchFrames + state));
			return;
		}

		startScript(hatch, 0x787aa);
		Object *boris = recall(kBoris);
		if (boris) {
			startScript(boris, 0x787c8);
			boris->set(Object::kX, boris->get(Object::kX) + 8);
			boris->set(Object::kSpeedX, 4);
			boris->set(Object::kFrame, 149);
		}
		Object *guard = recall(kGuard);
		if (guard)
			guard->setLong(Object::kUpdate, 0);
		startScript(guard, 0x7877a);
		if (!isInvisible())
			_vm->setVarByte(kVarInputBlocked, 0xff);
	}

	/** Boris hides behind the hatch until nobody can see him */
	void waitBehindHatch(Object &boris) {
		remember(kBoris, &boris);
		if (!isInvisible())
			return;
		boris.set(Object::kFrame, -1);
		_vm->writeLong(kBoris, 0);
		_vm->setVar(kVarHeroX, 131);
		_vm->setVar(kVarHeroY, 162);
		_vm->setVar(kVarHeroDepth, _vm->getVar(kVarHeroDepth) + 16);
		_vm->setFlag(kFlagHatchUsed);
		_vm->setVarByte(kVarInputBlocked, 0);
	}

	// The wounded rebel

	Object *findRebel() {
		Object *rebel = recall(kRebel);
		return rebel ? rebel : _vm->_objects.findByFrame(kFrameRebel);
	}

	/** He raises his head when Boris comes near */
	void watchHero(Object &rebel, bool isUp) {
		const Common::Point hero(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY));
		const int distance = Walker::distance(hero, Common::Point(rebel.get(Object::kX), rebel.get(Object::kY)));
		if (isUp ? distance < kNear : distance > kNear)
			return;
		startScript(&rebel, isUp ? 0x787e6 : 0x787da);
		rebel.setLong(Object::kUpdate, isUp ? 0x78388 : 0x783bc);
	}

	void killRebel() {
		Object *rebel = findRebel();
		if (rebel) {
			rebel->setLong(Object::kUpdate, 0);
			startScript(rebel, 0x787e6);
			rebel->set(Object::kFlags, 1);
			rebel->setLong(Object::kFlags + 2, 0);
		}
		_vm->writeWord(kRebelArea + 8, 0x8011);
		_vm->writeWord(kRebelArea + 10, 0x8012);
		_vm->setFlag(kFlagRebelDead);
	}


public:
	Scene33(UniverseEngine *vm) : SceneLogic(vm) {}

	void restoreAnimations() override {
		if (isMirrored())
			_vm->_animations.load(_vm->loadAnimations(kMirroredAnimations));
	}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		// Entrances
		case 0x780fe:
			enterUnderFire();
			return true;
		case 0x78152:
			enterSecondHalf();
			return true;
		case 0x781de:
			enterFirstHalf();
			return true;
		case 0x78200:
			if (!_vm->testFlag(kFlagHatchUsed)) {
				enterUnderFire();
			} else if (_vm->testFlag(kFlagSecondHalf)) {
				enterSecondHalf();
			} else {
				enterFirstHalf();
				_vm->setFlag(kFlagSecondHalf);
			}
			return true;
		case kSurprise:
			_vm->_interface.heroSay(0x802a);
			return true;

		// The guard and the hatch
		case 0x78282:
			if (obj)
				updateGuard(*obj);
			return true;
		case 0x782ae:
			hitHatch();
			return true;
		case 0x7831e: {
			Object *guard = _vm->_objects.lastSpawned();
			if (guard)
				guard->set(kCounter, kShotTime);
			return true;
		}
		case 0x7832a:
			remember(kHatch, _vm->_objects.lastSpawned());
			return true;
		case 0x78334:
			if (obj)
				waitBehindHatch(*obj);
			return true;
		case 0x78510:
			if (!isInvisible())
				_vm->gameOver(0, 0, 0, 0);
			return true;

		// The rebel
		case 0x7837e:
			remember(kRebel, _vm->_objects.lastSpawned());
			return true;
		case 0x78388:
			if (obj)
				watchHero(*obj, false);
			return true;
		case 0x783bc:
			if (obj)
				watchHero(*obj, true);
			return true;
		case 0x783f0:
			killRebel();
			return true;

		// Back through the hatch
		case 0x78482:
			_vm->changeScene(31, 1);
			return true;

		case 0x78492:
			if (obj)
				updateSkyBattle(_vm, *obj, 0x786b2, 0x78694, 0x78676);
			return true;
		default:
			return false;
		}
	}
};

/** The square in front of the prison. Droids guard the way, but their captain can be made to destroy them */
class Scene34 : public SceneLogic {
private:
	enum {
		kFlagDroidsGone = 120, kMalfunctionMusic = 38,
		kFrameFirst = 115, kFrameSecond = 120, kFrameThird = 129, kFrameCaptain = 139,
		kWarnDistance = 40, kKillDistance = 32,
		kFirstArea = 0x784f2, kAreaSize = 16, kAreaCount = 4,

		// Memory of the scene
		kWarned = 0x780c2,

		// Later calls. The original speaks at once
		kWarn = 0x78260, kAlert = 0x78274
	};
	Common::Point _alertPos;

	void startScript(int frame, uint32 script) {
		Object *obj = _vm->_objects.findByFrame(frame);
		if (!obj)
			return;
		obj->setLong(Object::kScript, script);
		obj->setLong(Object::kScriptTimer, 0);
	}

	void spawnList(uint32 list) {
		_vm->setVarLong(kVarObjectList, list);
		_vm->_objects.spawnSceneObjects();
		_vm->setVarLong(kVarObjectList, 0);
		_vm->_objects.addObstacles();
	}

	void describeWrecks() {
		for (int i = 0; i < kAreaCount; ++i)
			_vm->writeWord(kFirstArea + i * kAreaSize + 8, 0x8019);
	}

	/** They find Boris even if they cannot see him */
	void guard(const Object &droid) {
		const uint32 call = _vm->getVarLong(kVarDelayedCall);
		if (call == kAlert || _vm->testFlag(kFlagDroidsGone))
			return;
		const Common::Point hero(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY));
		const Common::Point pos(droid.get(Object::kX), droid.get(Object::kY));
		const int distance = Walker::distance(hero, pos + Common::Point(16, 32));
		if (distance > kWarnDistance)
			return;

		if (distance < kKillDistance) {
			_alertPos = pos;
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->_walker.stop();
			_vm->setVar(kVarDelay, 0);
			_vm->setVarLong(kVarDelayedCall, kAlert);
		} else if (!_vm->readWord(kWarned) && !call) {
			_vm->writeWord(kWarned, 1);
			_vm->setVar(kVarDelay, 0);
			_vm->setVarLong(kVarDelayedCall, kWarn);
		}
	}

public:
	Scene34(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x780c4:
			if (_vm->testFlag(kFlagDroidsGone)) {
				spawnList(0x78776);
				describeWrecks();
			} else {
				spawnList(0x78742);
			}
			return true;
		case 0x7819c: {
			Object *captain = _vm->_objects.lastSpawned();
			if (captain)
				captain->set(Object::kDepth, captain->get(Object::kY) - 4);
			return true;
		}

		// The droids
		case 0x78226:
			if (obj)
				guard(*obj);
			return true;
		case kWarn:
			_vm->_interface.heroSay(0x8016);
			return true;
		case kAlert:
			_vm->_interface.setSpeaker(_alertPos, 32, 48);
			_vm->_interface.speak(0x8015, true);
			_vm->gameOver(0x8018, 0x784d0, 59, 94);
			return true;

		// Boris plays with the wires of the captain
		case 0x781ac:
			if (!_vm->getVar(kVarInvisible)) {
				_vm->_interface.heroSay(0x8010);
				_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
				_vm->setVarByte(kVarOnWaypoints, 0);
				_vm->setVarByte(kVarInputBlocked, 0);
			}
			return true;
		case 0x78112: {
			_vm->setFlag(kFlagDroidsGone);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			Object *captain = _vm->_objects.findByFrame(kFrameCaptain);
			if (captain)
				captain->setLong(Object::kUpdate, 0);
			startScript(kFrameCaptain, 0x78532);
			_vm->playMusic(kMalfunctionMusic);
			return true;
		}
		case 0x7814a:
			startScript(kFrameFirst, 0x78608);
			return true;
		case 0x78164:
			startScript(kFrameSecond, 0x7861e);
			return true;
		case 0x7817e:
			startScript(kFrameThird, 0x7864a);
			_vm->setVarByte(kVarInputBlocked, 0);
			return true;
		case 0x78332:
			describeWrecks();
			return true;

		case 0x782b4:
			if (obj)
				updateSkyBattle(_vm, *obj, 0x784b2, 0x78494, 0x78476);
			return true;
		default:
			return false;
		}
	}
};

/** The courtyard of the citadel, where the wounded Man-Brute sends Boris against the Emperor */
class Scene35 : public SceneLogic {
private:
	enum {
		kFlagTalked = 121, kFlagNoticed = 122,
		kFrameManBrute = 111,
		kVerbs = 24,	// Of an object, the half that is used here
		kGlove = 0xe9f4,

		// Later call
		kNotice = 0x780c0
	};

	void forbidTalk() {
		Object *man = _vm->_objects.findByFrame(kFrameManBrute);
		if (man)
			man->set(kVerbs, 0);
	}

public:
	Scene35(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		// Entrances
		case 0x7809e:
			if (_vm->testFlag(kFlagTalked))
				forbidTalk();
			if (!_vm->testFlag(kFlagNoticed)) {
				_vm->setVar(kVarDelay, 4);
				_vm->setVarLong(kVarDelayedCall, kNotice);
			}
			return true;
		case 0x780dc:
			if (_vm->testFlag(kFlagTalked))
				forbidTalk();
			return true;
		case kNotice:
			_vm->_interface.heroSay(0x8029);
			_vm->setFlag(kFlagNoticed);
			return true;
		case 0x78126: {
			Object *man = _vm->_objects.lastSpawned();
			if (man)
				man->set(Object::kDepth, man->get(Object::kY) - 8);
			return true;
		}

		// The end of the talk: he gives his glove to Boris
		case 0x780fc: {
			Object *man = _vm->_objects.findByFrame(kFrameManBrute);
			if (man) {
				man->setLong(Object::kScript, 0x782a0);
				man->setLong(Object::kScriptTimer, 0);
				man->set(kVerbs, 0);
			}
			_vm->setFlag(kFlagTalked);
			return true;
		}
		case 0x78136:
			_vm->_interface.addItem(kGlove, _vm->readLong(kGlove - 4));
			return true;

		case 0x78170:
			if (obj)
				updateSkyBattle(_vm, *obj, 0x78272, 0x78254, 0x78236);
			return true;
		default:
			return false;
		}
	}
};

/** The temple of the Emperor, who is defeated here if Boris dares to throw the gem */
class Scene36 : public SceneLogic {
private:
	enum {
		kFlagTalked = 121, kFanfare = 39, kFrameBaron = 152,

		// Later calls
		kBaronComes = 0x7814a, kFirstTalk = 0x78172, kSecondTalk = 0x781c2
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

	/** Everybody is visible in the picture */
	void talk(int num) {
		_vm->_objects.hero().setLong(Object::kUpdate, kWalkRoutine);
		_vm->_interface.talk(num, false);
	}

public:
	Scene36(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		ObjectManager &objects = _vm->_objects;
		switch (address) {
		case 0x78092:	// Entrance
			if (_vm->testFlag(kFlagTalked)) {
				objects.spawn(0x783b2, 185, 117);
				_vm->setVarByte(kVarInputBlocked, 0xff);
				_vm->setVar(kVarMusicOverride, kFanfare);
			}
			return true;
		case 0x780c8:
			_vm->setVarByte(kVarInputBlocked, 0xff);
			return true;

		// The Emperor and his guards
		case 0x780ce:
			objects.spawn(0x78394, 42, 36);
			objects.spawn(0x78376, 0, 12);
			objects.spawn(0x783ee, 8, 107);
			objects.spawn(0x783ee, 36, 107);
			return true;
		case 0x78120: {	// He comes out of the temple
			if (!obj)
				return true;
			const uint16 flags = obj->get(Object::kFlags);
			if ((int16)obj->get(Object::kX) < 88) {
				obj->set(Object::kFlags, flags | Object::kBehindFar);
			} else {
				obj->set(Object::kFlags, flags & ~Object::kBehindFar);
				obj->setLong(Object::kUpdate, 0);
			}
			return true;
		}
		case 0x7813a:
			callLater(50, kBaronComes);
			return true;
		case kBaronComes:
			objects.spawn(0x7833a, 208, 186);
			return true;

		// The talks
		case 0x78160:
			objects.hero().setLong(Object::kUpdate, 0);
			callLater(0, kFirstTalk);
			return true;
		case kFirstTalk:
			talk(0);
			return true;
		case 0x78202: {	// The end of the Baron
			Object *baron = objects.findByFrame(kFrameBaron);
			if (baron) {
				baron->setLong(Object::kScript, 0x785aa);
				baron->setLong(Object::kScriptTimer, 0);
			}
			objects.spawn(0x783d0, 182, 34);
			return true;
		}
		case 0x781b0:
			objects.hero().setLong(Object::kUpdate, 0);
			callLater(0, kSecondTalk);
			return true;
		case kSecondTalk:
			talk(10);
			return true;

		// Boris throws the gem
		case 0x78230:
			if (obj) {
				const int x = obj->get(Object::kX) - 38, y = obj->get(Object::kY) - 41;
				objects.spawn(0x7840c, x, y);
				objects.spawn(0x7842a, x, y + 16);
				objects.spawn(0x78448, x + 16, y + 32);
			}
			return true;
		case 0x78320:
			_vm->winGame();
			return true;
		// Boris surrenders
		case 0x78310:
			if (obj) {
				enum { kCounter = Object::kPathXRepeat, kFrames = 90 };
				obj->set(kCounter, obj->get(kCounter) + 1);
				if (obj->get(kCounter) >= kFrames)
					obj->set(Object::kFrame, -1);
			}
			return true;
		case 0x78328:
			_vm->gameOver(-1, 0, 0, 0);
			return true;

		case 0x7828e:
			if (obj)
				updateSkyBattle(_vm, *obj, 0x784de, 0x784c0, 0x784a2, 190, 350, 200, 127);
			return true;
		default:
			return false;
		}
	}
};

/** The victory. Uncle George takes Boris home */
class Scene57 : public SceneLogic {
private:
	enum { kStory = 0x780cc, kEnd = 0x780f8 };

public:
	Scene57(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x78092:	// Entrance
			_vm->setVarByte(kVarHeroLocked, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarCursorHidden, 0xff);
			_vm->setVar(kVarDelay, 7);
			_vm->setVarLong(kVarDelayedCall, kStory);
			return true;
		case kStory:
			_vm->_interface.showText(0x8000);
			_vm->_interface.showText(0x8001);
			return true;
		case 0x780e8:
			_vm->setVar(kVarDelay, 100);
			_vm->setVarLong(kVarDelayedCall, kEnd);
			return true;
		case kEnd:
			_vm->finishGame();
			return true;
		default:
			return false;
		}
	}
};

/** The huge ship swallows the car of Boris */
class Scene55 : public SceneLogic {
private:
	enum {
		kAnimationData = 31344, kTicksPerPicture = 4, kLength = 124,
		// Later calls
		kShow = 0x780d8, kLeave = 0x78124
	};

	void callLater(int frames, uint32 routine) {
		_vm->setVar(kVarDelay, frames);
		_vm->setVarLong(kVarDelayedCall, routine);
	}

public:
	Scene55(UniverseEngine *vm) : SceneLogic(vm) {}

	bool call(uint32 address, Object *obj, uint32 argument) override {
		switch (address) {
		case 0x78092:	// Entrance
			_vm->setVarByte(kVarHeroLocked, 0xff);
			_vm->setVarByte(kVarInputBlocked, 0xff);
			_vm->setVarByte(kVarCursorHidden, 0xff);
			callLater(4, kShow);
			return true;
		case kShow:
			_vm->_animations.load(_vm->loadAnimations(kAnimationData));
			if (_vm->validAddress(BackgroundAnimations::kBase, 6))
				_vm->writeWord(BackgroundAnimations::kBase + 4, kTicksPerPicture);
			callLater(kLength, kLeave);
			return true;
		case kLeave:
			_vm->waitFrames(20);
			_vm->changeScene(51, 0);
			return true;
		default:
			return false;
		}
	}
};

SceneLogic *SceneLogic::create(UniverseEngine *vm, int sceneNum) {
	switch (sceneNum) {
	case 1:
		return new Scene1(vm);
	case 2:
		return new Scene2(vm);
	case 3:
		return new Scene3(vm);
	case 4:
		return new Scene4(vm);
	case 5:
		return new Scene5(vm);
	case 6:
		return new Scene6(vm);
	case 7:
		return new Scene7(vm);
	case 8:
		return new Scene8(vm);
	case 9:
		return new Scene9(vm);
	case 10:
		return new Scene10(vm);
	case 11:
		return new Scene11(vm);
	case 12:
		return new Scene12(vm);
	case 14:
		return new Scene14(vm);
	case 15:
		return new Scene15(vm);
	case 16:
		return new Scene16(vm);
	case 17:
		return new Scene17(vm);
	case 18:
		return new Scene18(vm);
	case 19:
		return new Scene19(vm);
	case 20:
		return new Scene20(vm);
	case 21:
		return new Scene21(vm);
	case 22:
		return new Scene22(vm);
	case 23:
		return new Scene23(vm);
	case 24:
		return new Scene24(vm);
	case 25:
		return new Scene25(vm);
	case 26:
		return new Scene26(vm);
	case 27:
		return new Scene27(vm);
	case 28:
		return new Scene28(vm);
	case 29:
		return new Scene29(vm);
	case 30:
		return new Scene30(vm);
	case 31:
		return new Scene31(vm);
	case 33:
		return new Scene33(vm);
	case 34:
		return new Scene34(vm);
	case 35:
		return new Scene35(vm);
	case 36:
		return new Scene36(vm);
	case 37:
		return new Scene37(vm);
	case 38:
		return new Scene38(vm);
	case 40:
		return new Scene40(vm);
	case 41:
		return new Scene41(vm);
	case 42:
		return new Scene42(vm);
	case 43:
		return new Scene43(vm);
	case 44:
		return new Scene44(vm);
	case 45:
		return new Scene45(vm);
	case 46:
		return new Scene46(vm);
	case 47:
		return new Scene47(vm);
	case 48:
		return new Scene48(vm);
	case 49:
		return new Scene49(vm);
	case 50:
		return new Scene50(vm);
	case 51:
		return new Scene51(vm);
	case 52:
		return new Scene52(vm);
	case 55:
		return new Scene55(vm);
	case 56:
		return new Scene56(vm);
	case 57:
		return new Scene57(vm);
	default:
		return new SceneLogic(vm);
	}
}

} // End of namespace Universe
