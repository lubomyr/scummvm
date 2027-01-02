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

#include "common/endian.h"
#include "common/compression/rnc_deco.h"
#include "common/file.h"
#include "common/textconsole.h"
#include "universe/dosgraphics.h"
#include "universe/resource.h"

namespace Universe {

bool isRNC(const ByteArray &data, uint32 offset) {
	return offset + kRncHeaderSize <= data.size() &&
		READ_BE_UINT32(&data[offset]) == Common::RncDecoder::kRnc1Signature;
}

uint32 packedSize(const ByteArray &data, uint32 offset) {
	return kRncHeaderSize + READ_BE_UINT32(&data[offset + 8]);
}

ByteArray unpackRNC(const ByteArray &data, uint32 offset) {
	ByteArray result;
	if (!isRNC(data, offset))
		return result;

	uint32 unpacked = READ_BE_UINT32(&data[offset + 4]);
	uint32 packed = packedSize(data, offset);
	if (unpacked == 0 || unpacked > 0x200000 || packed > data.size() - offset)
		return result;

	result.resize(unpacked);
	Common::RncDecoder decoder;
	if (decoder.unpackM1(&data[offset], packed, &result[0]) != (int32)unpacked) {
		warning("Corrupt RNC block at offset %x", offset);
		result.clear();
	}
	return result;
}

ByteArray loadPackedFile(const Common::String &name) {
	Common::File file;
	// Installed copies may have file names cut to ten characters
	if (!file.open(Common::Path(name)) && !file.open(Common::Path(name.substr(0, 10))))
		return ByteArray();

	ByteArray packed;
	packed.resize(file.size());
	if (packed.empty() || file.read(&packed[0], packed.size()) != packed.size())
		return ByteArray();

	return unpackRNC(packed, 0);
}

bool Executable::load(bool cd32) {
	_cd32 = cd32;
	_data = loadPackedFile("CODE.PRG");
	if (_data.size() < 0x11600)
		return false;
	// Addresses in the program count from after its first long
	_data.erase(_data.begin(), _data.begin() + 4);
	if (_cd32)
		useFloppyLayout(_data, kCD32Program);
	_original = _data;
	return true;
}

bool Executable::loadDos() {
	Common::File file;
	if (!file.open("UNIVERSE.EXE"))
		return false;
	ByteArray data;
	data.resize(file.size());
	if (data.empty() || file.read(&data[0], data.size()) != data.size())
		return false;
	_dos = true;
	_data = _original = translateDosProgram(data);
	return !_data.empty();
}

uint16 Executable::word(uint32 address) const {
	return contains(address, 2) ? READ_BE_UINT16(&_data[address]) : 0;
}

uint32 Executable::dword(uint32 address) const {
	return contains(address, 4) ? READ_BE_UINT32(&_data[address]) : 0;
}

Common::String Executable::string(uint32 address) const {
	Common::String result;
	while (contains(address) && _data[address])
		result += (char)_data[address++];
	return result;
}

/** The floppy version has the number of the disk before the name */
Common::String Executable::fileName(uint32 address) const {
	Common::String result = string(_cd32 ? address : address + 1);
	result.toUppercase();
	return result;
}

bool SceneData::load(const Executable &exe, int sceneNum) {
	const uint32 kSceneTable = 0xf37c, kPartNames = 0x112ae;
	if (sceneNum < 1 || sceneNum > kSceneCount)
		return false;

	int16 part = (int16)exe.word(kSceneTable + (sceneNum - 1) * 6);
	uint32 address = exe.dword(kSceneTable + (sceneNum - 1) * 6 + 2);
	uint32 nameAddress = part >= 0 ? exe.dword(kPartNames + part * 4) : address;
	Common::String name = nameAddress ? exe.fileName(nameAddress) : Common::String();
	if (!name.hasSuffix(".DAT"))
		return false;

	if (name != _fileName) {
		ByteArray file;
		if (part >= 0) {
			file = loadPackedFile(name);
		} else {
			// These are a scene block followed by raw data, not packed as a whole
			Common::File f;
			if (f.open(Common::Path(name)) || f.open(Common::Path(name.substr(0, 10)))) {
				file.resize(f.size());
				if (!file.empty())
					f.read(&file[0], file.size());
			}
		}
		if (file.empty())
			return false;
		_file = file;
		_fileName = name;
	}

	uint32 offset = part >= 0 ? address - (exe.isCD32() ? kCD32PartBase : kPartBase) : 0;
	ByteArray block = unpackRNC(_file, offset);
	if (block.size() < 0x76)
		return false;
	if (exe.isCD32())
		useFloppyLayout(block, kCD32Scene, sceneNum);
	_block = _original = block;
	// The data that follows starts at an even position
	_rawBase = offset + ((packedSize(_file, offset) + 1) & ~1);
	return true;
}

bool SceneData::loadDos(DosArchive &archive, int sceneNum) {
	const ByteArray block = translateDosScene(archive.read(Common::String::format("BACK%02d.COM", sceneNum)), sceneNum);
	if (block.size() < 0x76)
		return false;
	_block = _original = block;
	_file.clear();
	_fileName.clear();
	_rawBase = 0;
	return true;
}

uint16 SceneData::headerWord(uint32 offset) const {
	return offset + 2 <= _block.size() ? READ_BE_UINT16(&_block[offset]) : 0;
}

uint32 SceneData::headerLong(uint32 offset) const {
	return offset + 4 <= _block.size() ? READ_BE_UINT32(&_block[offset]) : 0;
}

} // End of namespace Universe
