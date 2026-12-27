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
#include "common/events.h"
#include "common/system.h"

#include "universe/universe.h"

namespace Universe {

/**
 * The Emperor falls apart. The animation contains what changes in every picture. The original
 * draws the next picture while it shows the last one, so the changes are for the one before that.
 */
void UniverseEngine::showEnding() {
	enum {
		kPlaneSize = kScreenWidth / 8 * kScreenHeight, kPlanes = 5, kStoredPlanes = 6, kColumns = kScreenWidth / 8,
		kColors = 32, kMagic = MKTAG('S', 'T', 'R', 'P'), kFrameTime = 6, kMusic = 71, kLastScene = 57,
		kEmptyFrame = 32
	};
	_won = false;
	_nextScene = 0;
	setVar(kVarInvisible, 0);
	setVar(kVarScrollX, 0);
	setVarByte(kVarCursorHidden, 0xff);

	const ByteArray picture = loadPackedFile("KING.PAK"), changes = loadPackedFile("KING.DAT");
	if (picture.size() >= kPlaneSize * kStoredPlanes + kColors * 2 && changes.size() >= 6 && READ_BE_UINT32(&changes[0]) == kMagic) {
		uint16 colors[kColors];
		for (int i = 0; i < kColors; ++i)
			colors[i] = READ_BE_UINT16(&picture[kPlaneSize * kStoredPlanes + i * 2]);
		_palette.setColors(colors, kColors, _screen.format);
		playMusic(kMusic);

		ByteArray buffers[2] = { picture, picture };
		uint32 pos = 6;
		const int count = READ_BE_UINT16(&changes[4]) + 2;
		for (int frame = 0; frame < count && !interrupted(); ++frame) {
			ByteArray &buffer = buffers[frame & 1];
			pos = (pos + 1) & ~1;
			if (pos + kStoredPlanes * 4 > changes.size())
				break;

			const uint32 start = pos;
			bool changed = false;
			for (int plane = 0; plane < kStoredPlanes; ++plane) {
				const uint32 offset = READ_BE_UINT32(&changes[start + plane * 4]);
				if (!offset)
					continue;
				changed = true;
				uint32 src = start + offset;
				for (int column = 0; column < kColumns; ++column) {
					int y = 0;
					// Reading after the end gives nothing
					#define NEXT_BYTE() (src < changes.size() ? changes[src++] : 0)
					for (int left = NEXT_BYTE(); left > 0; --left) {
						const byte code = NEXT_BYTE();
						if (code && !(code & 0x80)) {
							y += code;
							continue;
						}
						const int length = code ? code & 0x7f : NEXT_BYTE();
						byte value = code ? 0 : NEXT_BYTE();
						for (int i = 0; i < length; ++i, ++y) {
							if (code)
								value = NEXT_BYTE();
							if (y < kScreenHeight)
								buffer[plane * kPlaneSize + y * kColumns + column] = value;
						}
					}
					#undef NEXT_BYTE
				}
				pos = src;
			}
			if (!changed)
				pos = start + kEmptyFrame;

			for (int i = 0; i < kScreenWidth * kScreenHeight; ++i) {
				_canvas[i] = 0;
				for (int plane = 0; plane < kPlanes; ++plane) {
					if (buffer[plane * kPlaneSize + (i >> 3)] & (0x80 >> (i & 7)))
						_canvas[i] |= 1 << plane;
				}
			}
			waitFrames(kFrameTime);
		}
	} else {
		warning("The last animation is missing");
	}
	if (!interrupted())
		changeScene(kLastScene, 0);
}

/** The original starts its intro again */
void UniverseEngine::finishGame() {
	_music.stop();
	Common::Event event;
	event.type = Common::EVENT_RETURN_TO_LAUNCHER;
	g_system->getEventManager()->pushEvent(event);
}

} // End of namespace Universe
