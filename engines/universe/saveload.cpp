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

#include "common/memstream.h"
#include "common/serializer.h"
#include "common/translation.h"
#include "universe/universe.h"

namespace Universe {

enum {
	kSaveMagic = MKTAG('U', 'N', 'I', 'V'),
	kSaveVersion = 4,
	kFirstSaveVersion = 1,
	kNoMoreChanges = 0xffffffff
};

/**
 * Synchronize only what differs from the original data. Saved games stay small
 * and do not contain files of the game.
 */
static bool syncChanges(Common::Serializer &s, ByteArray &data, const ByteArray &original) {
	const uint32 size = original.size();
	if (s.isLoading()) {
		data = original;
		while (!s.err()) {
			uint32 start = 0, length = 0;
			s.syncAsUint32LE(start);
			if (start == kNoMoreChanges)
				return !s.err();
			s.syncAsUint32LE(length);
			if (start >= size || !length || length > size - start)
				return false;
			s.syncBytes(&data[start], length);
		}
		return false;
	}

	if (data.size() != size)
		return false;
	for (uint32 pos = 0; pos < size; ++pos) {
		if (data[pos] == original[pos])
			continue;
		uint32 start = pos, length = 0;
		while (pos < size && data[pos] != original[pos])
			++pos;
		length = pos - start;
		s.syncAsUint32LE(start);
		s.syncAsUint32LE(length);
		s.syncBytes(&data[start], length);
	}
	uint32 end = kNoMoreChanges;
	s.syncAsUint32LE(end);
	return !s.err();
}

static bool skipChanges(Common::Serializer &s) {
	while (!s.err()) {
		uint32 start = 0, length = 0;
		s.syncAsUint32LE(start);
		if (start == kNoMoreChanges)
			return !s.err();
		s.syncAsUint32LE(length);
		byte unused = 0;
		while (length-- && !s.err())
			s.syncAsByte(unused);
	}
	return false;
}

bool Executable::sync(Common::Serializer &s) {
	return syncChanges(s, _data, _original);
}

bool SceneData::sync(Common::Serializer &s) {
	return syncChanges(s, _block, _original);
}

bool BackgroundAnimations::sync(Common::Serializer &s) {
	return syncChanges(s, _data, _original);
}

bool TextManager::sync(Common::Serializer &s) {
	// Older saved games are all English
	byte language = s.isSaving() ? _language : 0;
	s.syncAsByte(language, 3);
	if (language == _language)
		return syncChanges(s, _scene, _originalScene);

	// The changes belong to the texts of another language
	_scene = _originalScene;
	return skipChanges(s);
}

void ObjectManager::sync(Common::Serializer &s) {
	for (int i = 0; i < kObjectCount; ++i) {
		for (int j = 0; j < ARRAYSIZE(_objects[i]._words); ++j)
			s.syncAsUint16LE(_objects[i]._words[j]);
	}
	if (s.isLoading())
		_lastSpawned = nullptr;
}

void Background::sync(Common::Serializer &s) {
	s.syncBytes(_pixels, sizeof(_pixels));
	s.syncBytes(_farMask, sizeof(_farMask));
	s.syncBytes(_walkMask, sizeof(_walkMask));
}

bool UniverseEngine::syncState(Common::Serializer &s) {
	if (!_exe.sync(s) || !_scene.sync(s) || !_text.sync(s))
		return false;
	s.syncBytes(_vars, sizeof(_vars));
	_objects.sync(s);
	_background.sync(s);

	// Saved games only contain what has changed in them
	if (s.isLoading())
		_logic->restoreAnimations();
	if (isDOS()) {
		s.syncAsUint32LE(_animationsPos);
		// Only the pictures. The list is restored below like that of the other versions
		if (s.isLoading())
			loadAnimations(_animationsPos);
	}
	if (s.getVersion() >= 2 && !_animations.sync(s))
		return false;

	_music.sync(s, _exe, getVar(kVarSceneIndex) + 1);
	return !s.err();
}

/** Only while the player has the control, as nothing else would go on after loading */
bool UniverseEngine::canSaveGameStateCurrently(Common::U32String *msg) {
	const Object &hero = _objects.hero();
	const bool result = !_waiting && !_nextScene && !_gameOver.active && !_won && !_loadStream && hero.active()
		&& _logic && _logic->isIdle(hero.getLong(Object::kUpdate)) && !hero.getLong(Object::kScript)
		&& !getVarByte(kVarInputBlocked) && !getVarByte(kVarOnWaypoints) && !getVarLong(kVarWaypoints)
		&& !getVarLong(kVarDelayedCall) && !_terminal.isMode(getVarLong(kVarMode)) && getVarLong(kVarMode) < kSceneBase;
	if (!result && msg)
		*msg = _("The game cannot be saved while something is happening");
	return result;
}

Common::Error UniverseEngine::saveGameStream(Common::WriteStream *stream, bool isAutosave) {
	Common::MemoryWriteStreamDynamic state(DisposeAfterUse::YES);
	Common::Serializer s(nullptr, &state);
	s.setVersion(kSaveVersion);
	if (!syncState(s))
		return Common::kWritingFailed;

	stream->writeUint32BE(kSaveMagic);
	stream->writeByte(kSaveVersion);
	stream->writeByte(_sceneNum);
	stream->writeUint32LE(state.size());
	stream->write(state.getData(), state.size());
	return stream->err() ? Common::kWritingFailed : Common::kNoError;
}

/** The menu may be open in the middle of a frame, so the state is only applied before the next one */
Common::Error UniverseEngine::loadGameStream(Common::SeekableReadStream *stream) {
	const uint32 magic = stream->readUint32BE();
	const byte version = stream->readByte();
	if (magic != kSaveMagic || version < kFirstSaveVersion || version > kSaveVersion)
		return Common::Error(Common::kReadingFailed, _("The saved game is from another version"));
	const int scene = stream->readByte();
	const uint32 size = stream->readUint32LE();
	if (stream->err() || stream->eos() || (int64)size > stream->size() - stream->pos())
		return Common::kReadingFailed;

	// The size of a compressed file that was cut off is not reliable
	Common::SeekableReadStream *state = stream->readStream(size);
	if (stream->err() || state->size() != (int64)size) {
		delete state;
		return Common::kReadingFailed;
	}
	delete _loadStream;
	_loadStream = state;
	_loadScene = scene;
	_loadVersion = version;
	return Common::kNoError;
}

void UniverseEngine::applyLoadedGame() {
	Common::ScopedPtr<Common::SeekableReadStream> stream(_loadStream);
	_loadStream = nullptr;
	_nextScene = 0;
	_gameOver.active = false;
	_brightness = kFullBrightness;
	_won = false;
	clearInput();

	Common::Serializer s(stream.get(), nullptr);
	s.setVersion(_loadVersion);
	if (!loadSceneFiles(_loadScene) || !syncState(s)) {
		warning("The saved game is damaged");
		_exe.restore();
		memset(_vars, 0, sizeof(_vars));
		setVar(kVarEntrance, kFirstEntrance);
		initCar();
		loadScene(kFirstScene);
		return;
	}

	setFlag(kFlagAlways);
	// Early versions did not do this when the game started
	initCar();
	if (!getVarLong(kVarScreens))
		setVarLong(kVarScreens, _scene.headerLong(0x3c));
	if (!getVarLong(kVarExitZones))
		setVarLong(kVarExitZones, _scene.headerLong(0x40));
	_logic->restore();
	updateClothes();
	// What the player was about to do is forgotten
	setVarLong(kVarMode, 0);
	_walker.reset();
	_terminal.reset();
	_interface.reset();
	if (_objects.hero().active())
		_walker.stand(_objects.hero());
}

} // End of namespace Universe
