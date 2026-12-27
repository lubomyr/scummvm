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

#include "universe/console.h"
#include "universe/universe.h"

namespace Universe {

Console::Console(UniverseEngine *vm) : GUI::Debugger(), _vm(vm) {
	registerCmd("scene", WRAP_METHOD(Console, cmdScene));
	registerCmd("music", WRAP_METHOD(Console, cmdMusic));
	registerCmd("objects", WRAP_METHOD(Console, cmdObjects));
}

bool Console::cmdScene(int argc, const char **argv) {
	if (argc != 2 && argc != 3) {
		debugPrintf("Current scene: %d\nUsage: %s <1-%d> [entrance]\n", _vm->sceneNum(), argv[0], kSceneCount);
		return true;
	}
	_vm->changeScene(atoi(argv[1]), argc == 3 ? atoi(argv[2]) : 0);
	return false;
}

bool Console::cmdMusic(int argc, const char **argv) {
	if (argc != 2)
		debugPrintf("Current tune: %d\nUsage: %s <0-75>\n", _vm->_music.current(), argv[0]);
	else if (!_vm->playMusic(atoi(argv[1])))
		debugPrintf("No such tune\n");
	return true;
}

bool Console::cmdObjects(int argc, const char **argv) {
	for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
		const Object &obj = *_vm->_objects.get(i);
		if (obj.active())
			debugPrintf("%2d: frame %3d at %4d, %4d depth %3d flags %04x script %x update %x\n", i, obj.get(Object::kFrame),
				obj.get(Object::kX), obj.get(Object::kY), obj.get(Object::kDepth), (uint16)obj.get(Object::kFlags),
				obj.getLong(Object::kScript), obj.getLong(Object::kUpdate));
	}
	return true;
}

} // End of namespace Universe
