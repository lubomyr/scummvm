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

#include "universe/logic.h"
#include "universe/objects.h"
#include "universe/starmap.h"
#include "universe/universe.h"

namespace Universe {

/** Asteroids around the start */
class Scene1 : public SceneLogic {
private:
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
			_vm->setVar(kVarPerspectiveY, 0);
			_vm->setVar(kVarHeroY, _vm->getVar(kVarHeroY) + 64);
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
			_vm->setVar(kVarPerspectiveY, 64);
			_vm->setVar(kVarHeroY, _vm->getVar(kVarHeroY) - 64);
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
			_vm->_background.copyFrom(_vm->_canvas, Common::Rect(160, 109, 272, 149));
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

	int randomCoordinate(int mask) {
		const int value = _vm->getRandomNumber(0xffff);
		return value & 0x8000 ? -(value & mask) : value & mask;
	}

public:
	Stars(UniverseEngine *vm) : _vm(vm) {
		for (int i = 0; i < kCount; ++i) {
			_x[i] = randomCoordinate(255);
			_y[i] = randomCoordinate(127);
			_z[i] = _vm->getRandomNumber(255);
		}
	}

	/** Draw all stars and move them. In a jump they come back at other places */
	void draw(int step, bool jump) {
		for (int i = 0; i < kCount; ++i) {
			const int distance = _z[i] + 32;
			const int x = _x[i] * 64 / distance + kScreenWidth / 2, y = _y[i] * 64 / distance + kTop;
			_z[i] -= step;
			if (_z[i] < 0) {
				_z[i] &= 255;
				if (!_z[i])
					_z[i] = 255;
				_x[i] = jump ? randomCoordinate(255) : -_x[i];
				_y[i] = jump ? randomCoordinate(127) : -_y[i];
			}
			if (x >= 0 && x < kScreenWidth && y >= 0 && y < kLines)
				_vm->_canvas[y * kScreenWidth + x] |= kColor;
		}
	}
};

/** The flight in the car, with the map of the stars */
class Scene9 : public SceneLogic {
private:
	enum {
		kTime = Object::kPathXRepeat, kIdle = 0x78368, kSlowDown = 0x7837c, kSpeedUp = 0x78aec, kJump = 0x78afa,
		kEndOfWatch = 0x78e46, kNextStory = 0x78eb6,

		kFlagSecondQuadrant = 44, kFlagLanded = 42, kFlagFlying = 43,

		kVarSpeed = 120, kVarFuel = 1640, kVarPlace = 1648, kVarQuadrants = 1650, kVarPlanet = 1652,
		kVarPlaceText = 1662, kVarPlaceObject = 2134,

		// Memory of the scene
		kStoryObjects = 0x780ce, kPlanetObjects = 0x780da, kPlaceObjects = 0x780e6, kPlaceTextId = 0x79150,
		kQuadrantScenes = 0x7953c,
		// Positions in the texts of the scene
		kPageMessage = 48, kPageQuadrants = 52, kPageDangerous = 56,

		kSurfaceData = 44102, kSurfaceFrames = 3, kSurfaceHeight = 100, kSurfacePlane = kScreenWidth / 8 * kSurfaceHeight
	};

	Stars _stars;
	StarMap _map;
	ByteArray _surface;
	int _surfaceFrame;

	void openQuadrant() {
		if (_vm->testFlag(kFlagSecondQuadrant)) {
			_vm->writeWord(0x79482, 8);
			_vm->setVar(kVarQuadrants, 8);
		}
	}

	void startFlight() {
		// The original sets this when the game starts
		if (!_vm->getVar(kVarFuel)) {
			_vm->setVar(kVarFuel, 40);
			_vm->setVar(1634, 125);
			_vm->setVar(1636, 70);
			_vm->setVar(1638, 184);
			_vm->setVar(kVarPlace, -1);
		}
		openQuadrant();
		_vm->_objects.hero().setLong(Object::kUpdate, kIdle);
		_vm->setVar(kVarSpeed, 6);
		_vm->playMusic(58);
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

	void land() {
		openQuadrant();
		_vm->_objects.hero().setLong(Object::kUpdate, kIdle);
		_vm->_interface.resetCursor();
		_vm->setVar(kVarMusicOverride, 60);
	}

	void arrive() {
		_vm->writeLong(kPlaceObjects, _vm->getVarLong(kVarPlaceObject));
		if ((int16)_vm->readWord(kPlaceObjects) == -2) {
			startStory();
			return;
		}
		startFlight();
		spawnObjects(kPlaceObjects);
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->writeWord(kPlaceTextId, _vm->getVar(kVarPlaceText));
		_vm->setVar(kVarSpeed, 64);
		_vm->_objects.hero().setLong(Object::kUpdate, kSlowDown);
	}

	void leave(uint32 place) {
		_vm->setVarByte(kVarInputBlocked, 0xff);
		_vm->_objects.hero().setLong(Object::kUpdate, kSpeedUp);
		_vm->playMusic(59);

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
		memset(_vm->_canvas, kWhite, kScreenWidth * kPictureHeight);
		_vm->waitFrames(1);
		_vm->setVarByte(kVarInputBlocked, 0);
		_vm->changeScene(9, 4);
	}

	void descend() {
		if (_vm->testFlag(kFlagLanded) || _vm->getVar(kVarPlace) < 0)
			return;
		_vm->setFlag(kFlagLanded);
		_vm->setFlag(-kFlagFlying);
		_vm->_interface.flashCursor(2);
		_vm->_terminal.close();
		_vm->changeScene(9, 3);
	}

	void ascend() {
		if (!_vm->testFlag(kFlagLanded))
			return;
		_vm->setFlag(-kFlagLanded);
		_vm->setFlag(kFlagFlying);
		_vm->_terminal.close();
		_vm->changeScene(9, 4);
	}

	void chooseQuadrant(int num) {
		const int planet = _vm->getVar(kVarPlanet);
		if (!((_vm->getVar(kVarQuadrants) >> num) & 1) || planet < 0) {
			_vm->_terminal.showPage(kPageDangerous);
			return;
		}
		const uint32 entry = kQuadrantScenes + planet * 16 + num * 4;
		const int entrance = (int16)_vm->readWord(entry), scene = (int16)_vm->readWord(entry + 2);
		if (scene < 0) {
			_vm->_terminal.showPage(kPageDangerous);
			return;
		}
		_vm->_terminal.close();
		_vm->changeScene(scene, entrance);
	}

	void drawSurface() {
		if (_surface.empty())
			_surface = unpackRNC(_vm->_scene.file(), _vm->_scene.filePos(kSurfaceData));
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
	Scene9(UniverseEngine *vm) : SceneLogic(vm), _stars(vm), _map(vm), _surfaceFrame(0) {}

	bool isIdle(uint32 heroUpdate) const override { return heroUpdate == kIdle; }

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

		// The hero is not in the picture
		case kIdle:
			_vm->callRoutine(kWalkRoutine, obj);
			_vm->setVar(kVarHeroX, -180);
			_vm->setVar(kVarHeroY, 0);
			return true;
		case kSlowDown:
			_vm->setVar(kVarSpeed, _vm->getVar(kVarSpeed) - 2);
			if (_vm->getVar(kVarSpeed) < 8) {
				obj->setLong(Object::kUpdate, kIdle);
				_vm->setVarByte(kVarInputBlocked, 0);
			}
			return true;
		case kSpeedUp:
			if (_vm->getVar(kVarSpeed) < 128) {
				_vm->setVar(kVarSpeed, _vm->getVar(kVarSpeed) + 1);
			} else {
				obj->setLong(Object::kUpdate, kIdle);
				callLater(0, kJump);
			}
			return true;
		case kJump:
			jump();
			return true;
		case 0x78a4e:
			leave(argument);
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

		// Options of the terminal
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
		case 0x78fc6:
			chooseQuadrant(0);
			return true;
		case 0x78fca:
			chooseQuadrant(1);
			return true;
		case 0x78fce:
			chooseQuadrant(2);
			return true;
		case 0x78fd2:
			chooseQuadrant(3);
			return true;
		case 0x7907a:	// The player has clicked on the large monitors
			_vm->_interface.runAction(0);
			_vm->setVarByte(kVarOnWaypoints, 0);
			return true;
		default:
			return false;
		}
	}
};

bool SceneLogic::isIdle(uint32 heroUpdate) const {
	return heroUpdate == kWalkRoutine;
}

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
	default:
		return new SceneLogic(vm);
	}
}

} // End of namespace Universe
