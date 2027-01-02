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
#include "universe/resource.h"

namespace Universe {

struct DosSceneData {
	int num;
	const byte *code;
	uint32 codeSize, size;
	// Seven words for each: position after the list, five words of the list, number of pictures
	const uint16 *animations;
	int animationCount;
};

} // End of namespace Universe

#include "universe/dos_tables.h"

namespace Universe {

// A command is in the upper three bits. The others are the number of words or addresses, minus one
enum DosCommand {
	kDosCopy,		// The same words, in the other byte order
	kDosScript,		// Commands and frames of scripts
	kDosAddresses,		// Followed by the addresses. The highest bit stays the highest one
	kDosWords,		// Followed by the words
	kDosZeros,
	kDosSource,		// Followed by the next position in the DOS file
	kDosTarget		// Followed by the next position in the result, three bytes
};

/** Make the data that the engine knows from a file of the DOS version */
static ByteArray translate(const byte *code, uint32 codeSize, const ByteArray &data, uint32 size, uint32 base) {
	ByteArray result;
	result.resize(size);
	memset(&result[0], 0, size);

	const byte *const end = code + codeSize;
	uint32 source = 0, target = 0;
	while (code < end) {
		const int command = *code >> 5, count = (*code & 31) + 1;
		++code;
		if (command == kDosSource) {
			source = READ_BE_UINT16(code);
			code += 2;
			continue;
		} else if (command == kDosTarget) {
			target = READ_BE_UINT24(code);
			code += 3;
			continue;
		}

		for (int i = 0; i < count; ++i) {
			const uint32 length = command == kDosAddresses ? 4 : 2;
			if (target + length > size)
				return ByteArray();
			byte *const to = &result[target];
			target += length;
			if (command == kDosAddresses) {
				const uint16 value = READ_BE_UINT16(code);
				code += 2;
				WRITE_BE_UINT32(to, (base + (value & 0x7fff)) | ((value & 0x8000) ? 0x80000000 : 0));
			} else if (command == kDosWords) {
				memcpy(to, code, 2);
				code += 2;
			} else if (command != kDosZeros) {
				if (source + 2 > data.size())
					return ByteArray();
				uint16 value = READ_LE_UINT16(&data[source]);
				source += 2;
				// Commands are negative on the Amiga, and the frames of a scene follow those of the hero
				if (command == kDosScript)
					value = (value >> 8) == 0x40 ? -(value & 0xff) : (value & 0x1fff) + 111;
				WRITE_BE_UINT16(to, value);
			}
		}
	}
	return result;
}

ByteArray translateDosProgram(const ByteArray &data) {
	return translate(kDosProgram, sizeof(kDosProgram), data, 0x13a00, 0);
}

static const DosSceneData *findDosScene(int num) {
	for (int i = 0; i < ARRAYSIZE(kDosScenes); ++i) {
		if (kDosScenes[i].num == num)
			return &kDosScenes[i];
	}
	return nullptr;
}

ByteArray translateDosScene(const ByteArray &data, int num) {
	const DosSceneData *scene = findDosScene(num);
	return scene && !data.empty() ? translate(scene->code, scene->codeSize, data, scene->size, kSceneBase) : ByteArray();
}

// Lists of animations besides the first ones of the scenes, by their positions on the Amiga. The words are the same

static const uint16 kDosFourPictures3[] = { 18, 3, 4, 0, 0, 0, 4 };
static const uint16 kDosFourPictures4[] = { 18, 4, 4, 0, 0, 0, 4 };
static const uint16 kDosVision[] = { 18, 3, 25, 0, 0, 0, 25 };
static const uint16 kDosLizard[] = { 18, 2, 9, 20, 63, 64, 9 };
static const uint16 kDosFortress[] = { 46, 2, 5, 32, 63, 0, 5, 2712, 2, 4, 0, 63, 0, 4, 3912, 3, 4, 0, 0, 0, 4 };
static const uint16 kDosFlight[] = { 18, 3, 4, 0, 0, 0, 27 };
static const uint16 kDosExplosion[] = { 18, 3, 3, 0, 0, 0, 29 };
static const uint16 kDosCrawler[] = { 32, 4, 4, 0, 0, 0, 4, 1764, 4, 4, 0, 0, 0, 6 };
static const uint16 kDosLanding[] = { 18, 4, 4, 0, 0, 0, 54 };	// As fast as in the CD32 version
static const uint16 kDosTractorBeam[] = { 18, 2, 4, 0, 0, 0, 43 };

static const struct {
	int num;
	uint32 pos;
	const uint16 *animations;
	int animationCount;
} kDosOtherAnimations[] = {
	{ 17, 44718, kDosFourPictures3, 1 }, { 19, 86338, kDosFourPictures4, 1 }, { 21, 42688, kDosFourPictures4, 1 },
	{ 29, 60024, kDosVision, 1 }, { 31, 162076, kDosLizard, 1 }, { 33, 40024, kDosFortress, 3 },
	{ 37, 21060, kDosFlight, 1 }, { 42, 23276, kDosFourPictures3, 1 }, { 44, 16548, kDosExplosion, 1 },
	{ 44, 30122, kDosExplosion, 1 }, { 46, 75612, kDosCrawler, 2 }, { 55, 31344, kDosTractorBeam, 1 }, { 56, 32782, kDosLanding, 1 }
};

ByteArray makeDosAnimations(int num, uint32 pos, uint32 base) {
	enum { kWords = 7, kEntrySize = 14, kMinSize = 4096 };
	const DosSceneData *scene = findDosScene(num);
	const uint16 *animations = scene ? scene->animations : nullptr;
	int count = scene ? scene->animationCount : 0;
	for (int i = 0; i < ARRAYSIZE(kDosOtherAnimations); ++i) {
		if (kDosOtherAnimations[i].num == num && kDosOtherAnimations[i].pos == pos) {
			animations = kDosOtherAnimations[i].animations;
			count = kDosOtherAnimations[i].animationCount;
		}
	}
	ByteArray result;
	if (!count)
		return result;

	// One size for all lists of a scene, as it can put another one in the place of its first
	uint32 size = kMinSize;
	for (int i = 0; scene && i < scene->animationCount; ++i)
		size = MAX<uint32>(size, scene->animations[i * kWords] + 2);
	result.resize(size);
	memset(&result[0], 0, size);
	for (int i = 0; i < count; ++i) {
		const uint16 *const from = animations + i * kWords;
		byte *const entry = &result[i * kEntrySize];
		WRITE_BE_UINT32(entry, base + from[0]);
		for (int word = 0; word < 5; ++word)
			WRITE_BE_UINT16(entry + 4 + word * 2, from[1 + word]);
		WRITE_BE_UINT16(&result[from[0]], from[6]);
	}
	return result;
}

} // End of namespace Universe
