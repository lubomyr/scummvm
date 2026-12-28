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

#ifndef UNIVERSE_LOGIC_H
#define UNIVERSE_LOGIC_H

#include "common/scummsys.h"

namespace Universe {

class UniverseEngine;
struct Object;

/** The machine code of a scene, rewritten. Routines keep their original addresses as names */
class SceneLogic {
protected:
	UniverseEngine *_vm;

public:
	SceneLogic(UniverseEngine *vm) : _vm(vm) {}
	virtual ~SceneLogic() {}

	/** Draw what is behind the objects. Called every frame */
	virtual void drawBehindObjects() {}
	/** Load what the scene has changed and saved games do not contain */
	virtual void restore() {}
	/** Load the background animations again if they are not those that the scene starts with */
	virtual void restoreAnimations() {}
	/** The hero has nothing to do, so the game can be saved */
	virtual bool isIdle(uint32 heroUpdate) const;

	/** The original needs three screen refreshes for a frame here instead of two */
	virtual bool isSlow() const { return false; }

	/** Returns false if the routine is not rewritten yet */
	virtual bool call(uint32 address, Object *obj, uint32 argument) { return false; }

	static SceneLogic *create(UniverseEngine *vm, int sceneNum);
};

} // End of namespace Universe

#endif
