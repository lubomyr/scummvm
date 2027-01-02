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

#ifndef UNIVERSE_RESOURCE_H
#define UNIVERSE_RESOURCE_H

#include "common/array.h"
#include "common/path.h"

namespace Common {
class Serializer;
}

namespace Universe {

typedef Common::Array<byte> ByteArray;

enum {
	kRncHeaderSize = 18,
	kSceneCount = 58,
	kSceneBase = 0x78000,	// Address the original unpacks scene blocks to
	kPartBase = 0x31758,	// Address the original unpacks PART files to
	kCD32PartBase = 0x32b58
};

/** Whether an RNC block starts at the given position */
bool isRNC(const ByteArray &data, uint32 offset);

/** Size of an RNC block including its header */
uint32 packedSize(const ByteArray &data, uint32 offset);

/** Unpack the RNC block at the given position. Returns an empty array if it is not valid */
ByteArray unpackRNC(const ByteArray &data, uint32 offset);

/** Open and unpack a game file. Returns an empty array if it does not exist */
ByteArray loadPackedFile(const Common::String &name);

/** Data in the order of the CD32 version, by the address the original loads it to */
enum CD32Data {
	kCD32Program,
	kCD32Intro,
	kCD32Scene
};

/**
 * Most data of the CD32 version are the same as in the floppy version, but at other addresses.
 * Put them where the floppy version has them, so that the rest of the engine need not care.
 */
void useFloppyLayout(ByteArray &data, CD32Data type, int sceneNum = 0);

/**
 * The DOS version has the data of the scenes and of the program in another order and with shorter addresses.
 * These return them like the floppy version has them, or an empty array if the data do not fit.
 */
ByteArray translateDosProgram(const ByteArray &data);
/** The height of the hero at a depth, for the position of his feet */
int dosHeroHeight(int depth);
ByteArray translateDosScene(const ByteArray &data, int num);
/** The list of background animations, for the given address. It has no pictures */
ByteArray makeDosAnimations(int num, uint32 pos, uint32 base);

class DosArchive;

/** The original main program: holds tables for scenes, music and hero scaling */
class Executable {
private:
	ByteArray _data;
	ByteArray _original;	// Without what the game has changed
	bool _cd32, _dos;

public:
	Executable() : _cd32(false), _dos(false) {}
	bool load(bool cd32);
	bool loadDos();
	bool isCD32() const { return _cd32; }
	bool isDOS() const { return _dos; }
	void restore() { _data = _original; }
	bool sync(Common::Serializer &s);

	bool contains(uint32 address, uint32 size = 1) const { return address + size <= _data.size(); }
	uint16 word(uint32 address) const;
	uint32 dword(uint32 address) const;
	void writeByte(uint32 address, byte value) { _data[address] = value; }
	Common::String string(uint32 address) const;
	Common::String fileName(uint32 address) const;
};

/** One unpacked scene block and the raw data that follows it */
class SceneData {
private:
	ByteArray _file;
	Common::String _fileName;
	uint32 _rawBase;
	ByteArray _original;

public:
	ByteArray _block;

	SceneData() : _rawBase(0) {}

	bool load(const Executable &exe, int sceneNum);
	bool loadDos(DosArchive &archive, int sceneNum);
	bool sync(Common::Serializer &s);

	// Fields of the scene block, by offset
	uint16 headerWord(uint32 offset) const;
	uint32 headerLong(uint32 offset) const;

	// Data after the scene block; header values are relative to it
	const ByteArray &file() const { return _file; }
	uint32 filePos(uint32 rawOffset) const { return _rawBase + rawOffset; }
};

} // End of namespace Universe

#endif
