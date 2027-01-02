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
#include "common/ptr.h"
#include "common/system.h"

#include "universe/dosstory.h"
#include "universe/story.h"
#include "universe/universe.h"

namespace Universe {

/** The Emperor falls apart */
void UniverseEngine::showEnding() {
	enum { kPlanes = 5, kColors = 32, kFrameTime = 6, kMusic = 71, kLastScene = 57 };
	_won = false;
	_nextScene = 0;
	fadeOut();
	_brightness = kFullBrightness;
	setVar(kVarInvisible, 0);
	setVar(kVarScrollX, 0);
	setVarByte(kVarCursorHidden, 0xff);

	if (isDOS()) {
		enum { kDosScene = 54, kParts = 6 };
		if (_dosGraphics.openScene(kDosScene) && _dosGraphics.loadPalette(0, _palette, _screen.format) && _dosGraphics.loadBackground(0, _background))
			playMusic(kMusic);
		for (int part = 1; part <= kParts && !interrupted(); ++part) {
			ByteArray list;
			if (!_dosGraphics.loadAnimations(part, list))
				break;
			for (int num = 0; num < _dosGraphics.pictureCount(0) && !interrupted(); ++num) {
				_dosGraphics.animate(0, num, _background);
				_dosGraphics.startFrame(_canvas, _background._pixels);
				waitFrames(kFrameTime);
			}
		}
		if (!interrupted())
			changeScene(kLastScene, 0);
		return;
	}

	const ByteArray picture = loadPackedFile("KING.PAK"), changes = loadPackedFile("KING.DAT");
	if (picture.size() >= PlaneAnimation::kPictureSize + kColors * 2) {
		uint16 colors[kColors];
		for (int i = 0; i < kColors; ++i)
			colors[i] = READ_BE_UINT16(&picture[PlaneAnimation::kPictureSize + i * 2]);
		_palette.setColors(colors, kColors, _screen.format);
		playMusic(kMusic);

		ByteArray buffers[2] = { picture, picture };
		PlaneAnimation animation(changes);
		for (int frame = 0; frame < animation.frameCount() && !interrupted(); ++frame) {
			animation.drawFrame(buffers[frame & 1]);
			PlaneAnimation::convert(buffers[frame & 1], kPlanes, _canvas);
			waitFrames(kFrameTime);
		}
	} else {
		warning("The last animation is missing");
	}
	if (!interrupted())
		changeScene(kLastScene, 0);
}

void UniverseEngine::showEpilogue() {
	_finished = false;
	_nextScene = 0;
	fadeOut();
	_music.stop();
	_brightness = kFullBrightness;
	setVarByte(kVarCursorHidden, 0xff);
	if (isDOS()) {
		Common::ScopedPtr<DosStory> story(new DosStory(this));
		story->showEpilogue(_gameDescription->language);
	} else {
		Common::ScopedPtr<Story> story(new Story(this));
		story->showEpilogue(_gameDescription->language);
	}
	if (interrupted())
		return;
	Common::Event event;
	event.type = Common::EVENT_RETURN_TO_LAUNCHER;
	g_system->getEventManager()->pushEvent(event);
}

} // End of namespace Universe
