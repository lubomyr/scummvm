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

struct Layout {
	const uint16 *moves;
	int moveCount;
	const uint16 *words;
	int wordCount;
	uint32 size;
};

} // End of namespace Universe

#include "universe/cd32_tables.h"

namespace Universe {

static const Layout *findLayout(CD32Data type, int sceneNum) {
	if (type != kCD32Scene)
		return type == kCD32Program ? &kProgramLayout : &kIntroLayout;
	const int num = sceneNum >= 1 && sceneNum <= kSceneCount ? kLayoutOfScene[sceneNum - 1] : -1;
	return num >= 0 ? &kSceneLayouts[num] : nullptr;
}

/** The new position of something, or -1 */
static int32 moveAddress(const Layout &layout, uint32 pos) {
	for (int i = 0; i < layout.moveCount; ++i) {
		const uint32 to = layout.moves[i * 3] * 2, from = layout.moves[i * 3 + 1] * 2, size = layout.moves[i * 3 + 2] * 2;
		if (pos >= from && pos < from + size)
			return pos - from + to;
	}
	return -1;
}

void useFloppyLayout(ByteArray &data, CD32Data type, int sceneNum) {
	const uint32 kIntroBase = 0x70000, kFirstProgramAddress = 0x1000;
	const Layout *const layout = findLayout(type, sceneNum);
	if (!layout)
		return;

	const uint32 base = type == kCD32Scene ? (uint32)kSceneBase : type == kCD32Intro ? kIntroBase : 0;
	const uint32 firstAddress = type == kCD32Program ? kFirstProgramAddress : base;
	ByteArray result;
	result.resize(layout->size);
	for (int i = 0; i < layout->moveCount; ++i) {
		const uint32 to = layout->moves[i * 3] * 2, from = layout->moves[i * 3 + 1] * 2;
		uint32 size = layout->moves[i * 3 + 2] * 2;
		if (from >= data.size() || to >= result.size())
			continue;
		size = MIN<uint32>(size, MIN<uint32>(data.size() - from, result.size() - to));
		memcpy(&result[to], &data[from], size);

		// Whatever looks like an address is changed. The list of words repairs what was none
		for (uint32 pos = to; pos + 4 <= to + size; pos += 2) {
			const uint32 address = READ_BE_UINT32(&result[pos]);
			const int32 moved = address >= firstAddress ? moveAddress(*layout, address - base) : -1;
			if (moved >= 0) {
				WRITE_BE_UINT32(&result[pos], moved + base);
				pos += 2;
			}
		}
	}
	for (int i = 0; i < layout->wordCount; ++i)
		WRITE_BE_UINT16(&result[layout->words[i * 2] * 2], layout->words[i * 2 + 1]);
	data = result;
}

} // End of namespace Universe
