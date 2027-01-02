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

#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/events.h"
#include "common/file.h"
#include "common/system.h"
#include "engines/util.h"
#include "graphics/framelimiter.h"
#include "image/bmp.h"
#include "universe/console.h"
#include "universe/detection.h"
#include "universe/dosstory.h"
#include "universe/story.h"
#include "universe/universe.h"

namespace Universe {

// How the screens of a scene are connected
enum { kExitsFourWays = 0xb4, kExitsRing = 0x210 };

enum {
	kRefreshRate = 50,		// Of the original screen
	kFrameRate = 25,
	kDisplayHeight = Interface::kPanelHeight,	// The panel is partly below the scene
	kSpeechRoutine = 0x5ee6,
	kSayRoutine = 0x5f38,
	kStartSpeechRoutine = 0x5fb0,
	kCloakRoutine = 0x206a
};

static const Common::KeyCode kKeyCodes[] = {
	Common::KEYCODE_UP, Common::KEYCODE_DOWN, Common::KEYCODE_LEFT, Common::KEYCODE_RIGHT,
	Common::KEYCODE_q, Common::KEYCODE_ESCAPE
};

UniverseEngine::UniverseEngine(OSystem *syst, const ADGameDescription *gameDesc) : Engine(syst),
	_gameDescription(gameDesc), _randomSource("Universe"), _logic(nullptr), _sceneNum(0), _nextScene(0), _animationsPos(0), _waiting(0),
	_loadStream(nullptr), _loadScene(0), _loadVersion(0), _wearsSuit(false), _gameFrameEnd(0), _gameOver(), _won(false), _finished(false),
	_brightness(kFullBrightness), _isVanishing(false),
	_leftClick(false), _rightClick(false), _escapePressed(false),
	_objects(this), _music(_mixer), _walker(this), _text(_exe), _interface(this), _terminal(this) {
	memset(_vars, 0, sizeof(_vars));
	memset(_canvas, 0, sizeof(_canvas));
	memset(_keys, 0, sizeof(_keys));
}

UniverseEngine::~UniverseEngine() {
	delete _logic;
	delete _loadStream;
}

bool UniverseEngine::validAddress(uint32 address, uint32 size) const {
	if (address >= kSceneBase)
		return address - kSceneBase + size <= _scene._block.size();
	if (address >= BackgroundAnimations::kBase)
		return address - BackgroundAnimations::kBase + size <= _animations._data.size();
	return _exe.contains(address, size);
}

uint16 UniverseEngine::readWord(uint32 address) const {
	if (address >= kSceneBase)
		return _scene.headerWord(address - kSceneBase);
	if (address >= BackgroundAnimations::kBase) {
		const uint32 pos = address - BackgroundAnimations::kBase;
		return pos + 2 <= _animations._data.size() ? READ_BE_UINT16(&_animations._data[pos]) : 0;
	}
	return _exe.word(address);
}

void UniverseEngine::writeWord(uint32 address, uint16 value) {
	writeByte(address, value >> 8);
	writeByte(address + 1, value & 0xff);
}

void UniverseEngine::writeByte(uint32 address, byte value) {
	if (address >= kSceneBase && validAddress(address, 1))
		_scene._block[address - kSceneBase] = value;
	else if (address >= BackgroundAnimations::kBase && address < kSceneBase && validAddress(address, 1))
		_animations._data[address - BackgroundAnimations::kBase] = value;
	else if (address < kSceneBase && _exe.contains(address))
		_exe.writeByte(address, value);
	else
		warning("Write to unknown address %x", address);
}

Object *UniverseEngine::objectAt(int var, int &field) {
	if (var < kVarObjects)
		return nullptr;
	field = (var - kVarObjects) % Object::kSize;
	return _objects.get((var - kVarObjects) / Object::kSize);
}

byte UniverseEngine::getVarByte(int var) {
	if (var >= 0 && var < kVarCount)
		return _vars[var];
	int field = 0;
	const Object *obj = objectAt(var, field);
	return obj ? obj->getByte(field) : 0;
}

void UniverseEngine::setVarByte(int var, byte value) {
	int field = 0;
	Object *obj = objectAt(var, field);
	if (obj)
		obj->setByte(field, value);
	else if (var >= 0 && var < kVarCount)
		_vars[var] = value;
}

/** Routines that are not part of a scene */
bool UniverseEngine::callEngineRoutine(uint32 address, Object *obj) {
	Object &hero = _objects.hero();
	switch (address) {
	case kWalkRoutine:
		_walker.update(hero);
		return true;
	case kSpeechRoutine:
		nextSpeech(hero);
		return true;
	case kCloakRoutine:
		if (!getVar(kVarInvisible)) {
			hero.set(Object::kFlags, hero.get(Object::kFlags) | Object::kShadow);
			setVar(kVarInvisible, 0x99);
		}
		return true;
	case kSayRoutine:
		if (hero.active()) {
			// The bubble can be for something else than the hero
			const uint32 pos = hero.getLong(Object::kX);
			hero.set(Object::kX, getVar(kVarSpeechX));
			hero.set(Object::kY, getVar(kVarSpeechY));
			_interface.heroSay(getVar(kVarText));
			hero.setLong(Object::kX, pos);
		}
		setVar(kVarDelay, getVar(kVarSavedDelay));
		setVarLong(kVarDelayedCall, getVarLong(kVarSavedCall));
		return true;
	case kStartSpeechRoutine:
		setVarByte(kVarInputBlocked, getVarByte(kVarSavedBlocked));
		if (hero.getLong(Object::kUpdate) != kSpeechRoutine) {
			setVarLong(kVarSavedUpdate, hero.getLong(Object::kUpdate));
			hero.setLong(Object::kUpdate, kSpeechRoutine);
		}
		return true;
	default:
		return _interface.call(address) || _terminal.call(address);
	}
}

void UniverseEngine::callRoutine(uint32 address, Object *obj, uint32 argument) {
	if (!address || callEngineRoutine(address, obj))
		return;
	if (_logic->call(address, obj, argument))
		return;

	// The player must not lose control because of an action that is not rewritten yet
	Object &hero = _objects.hero();
	if (obj == &hero && hero.getLong(Object::kUpdate) == address) {
		restoreHeroUpdate();
		if (hero.getLong(Object::kUpdate) == address)
			hero.setLong(Object::kUpdate, kWalkRoutine);
		setVarByte(kVarInputBlocked, 0);
	}

	for (uint i = 0; i < _missingRoutines.size(); ++i) {
		if (_missingRoutines[i] == address)
			return;
	}
	_missingRoutines.push_back(address);
	debugC(1, kDebugScript, "Scene %d: routine %x is not rewritten yet", _sceneNum, address);
}

/** The cloaking device works for a while only. Then Boris can be seen again */
void UniverseEngine::updateInvisibility() {
	const int time = getVar(kVarInvisible);
	if (!time)
		return;
	const int frames = ((time >> 8) - 1) & 7;
	int left = time & 0xff;
	if (!frames)
		left -= (left & 15) ? 1 : 7;
	if (left <= 0) {
		setVar(kVarInvisible, 0);
		_objects.hero().set(Object::kFlags, _objects.hero().get(Object::kFlags) & ~Object::kShadow);
		return;
	}
	setVar(kVarInvisible, (frames << 8) | left);
}

void UniverseEngine::updateDelayedCall() {
	const uint32 address = getVarLong(kVarDelayedCall);
	if (!address)
		return;
	setVar(kVarDelay, getVar(kVarDelay) - 1);
	if (getVar(kVarDelay) >= 0)
		return;
	setVarLong(kVarDelayedCall, 0);
	callRoutine(address, &_objects.hero());
}

void UniverseEngine::restoreHeroUpdate() {
	const uint32 update = getVarLong(kVarSavedUpdate);
	_objects.hero().setLong(Object::kUpdate, update ? update : (uint32)kWalkRoutine);
	setVarByte(kVarActionActive, 0);
}

bool UniverseEngine::testFlag(int num) {
	const int flag = ABS(num);
	const bool state = (getVarByte(kVarFlags + (flag >> 3)) >> (flag & 7)) & 1;
	return num < 0 ? !state : state;
}

void UniverseEngine::setFlag(int num) {
	const int flag = ABS(num);
	const byte bit = 1 << (flag & 7), value = getVarByte(kVarFlags + (flag >> 3));
	if (flag)
		setVarByte(kVarFlags + (flag >> 3), num < 0 ? value & ~bit : value | bit);
}

bool UniverseEngine::toggleFlag(int num) {
	const bool state = !testFlag(num);
	setFlag(state ? num : -num);
	return state;
}

void UniverseEngine::queueSpeech(int flag, uint32 list) {
	if (flag >= 0) {
		if (testFlag(flag))
			return;
		setFlag(flag);
	}
	setVarLong(kVarSpeechList, list);
	callEngineRoutine(kStartSpeechRoutine, nullptr);
}

void UniverseEngine::queueSpeechDelayed(int flag, uint32 list) {
	if (flag >= 0) {
		if (testFlag(flag))
			return;
		setFlag(flag);
	}
	setVarLong(kVarSpeechList, list);
	setVar(kVarDelay, 0);
	setVarLong(kVarDelayedCall, kStartSpeechRoutine);
	setVarByte(kVarSavedBlocked, getVarByte(kVarInputBlocked));
	setVarByte(kVarInputBlocked, 0xff);
}

void UniverseEngine::delaySpeech() {
	setVar(kVarSavedDelay, getVar(kVarDelay));
	setVarLong(kVarSavedCall, getVarLong(kVarDelayedCall));
	setVar(kVarDelay, 0);
	setVarLong(kVarDelayedCall, kSayRoutine);
}

/** Replaces the update of the hero while he speaks */
void UniverseEngine::nextSpeech(Object &hero) {
	const uint32 list = getVarLong(kVarSpeechList);
	const int16 text = readWord(list);
	if (text < 0) {
		const uint32 update = getVarLong(kVarSavedUpdate);
		hero.setLong(Object::kUpdate, update == kSpeechRoutine ? (uint32)kWalkRoutine : update);
		return;
	}
	setVarLong(kVarSpeechList, list + 2);
	setVar(kVarText, text | TextManager::kSceneText);
	setVar(kVarSpeechX, hero.get(Object::kX));
	setVar(kVarSpeechY, hero.get(Object::kY));
	delaySpeech();
}

void UniverseEngine::placeHero() {
	const uint32 kStandingFrames = 0xf736;
	const uint32 entrance = _scene.headerLong(0x5a) + getVar(kVarEntrance) * 12;
	if (!_scene.headerLong(0x5a) || !validAddress(entrance, 12))
		return;

	setVar(kVarHeroX, readWord(entrance));
	setVar(kVarHeroY, readWord(entrance + 2));
	setVar(kVarHeroDepth, readWord(entrance + 4));

	Object &hero = _objects.hero();
	hero.reset();
	hero.set(Object::kFlags, Object::kIsHero);
	hero.setLong(Object::kUpdate, kWalkRoutine);
	const int direction = (readWord(entrance + 6) & 7) * 4;
	setVar(kVarDirection, direction);
	setVar(kVarForcedDirection, direction);
	hero.set(Object::kFrame, readWord(kStandingFrames + (readWord(entrance + 6) & 7) * 2));
}

/** Load everything that does not depend on what has happened in the game */
bool UniverseEngine::loadSceneFiles(int num) {
	if (!(isDOS() ? _scene.loadDos(_dosGraphics.archive(), num) : _scene.load(_exe, num)))
		return false;

	_sceneNum = num;
	_missingRoutines.clear();
	delete _logic;
	_logic = SceneLogic::create(this, num);
	if (isDOS()) {
		_text.loadDosScene(_dosGraphics.archive(), num);
		if (!_dosGraphics.openScene(num))
			return false;
	} else {
		_text.loadScene(_scene);
	}

	if (!loadPalette(_scene.headerLong(0)))
		warning("Scene %d has no valid palette", num);
	const bool hasPicture = _scene.headerLong(0x0c) || _scene.headerLong(0x14);
	if (!loadBackground(_scene.headerLong(0x14)) && hasPicture)
		warning("Scene %d has no valid background", num);
	if (_scene.headerLong(0x36))
		mirrorBackground(_scene.headerLong(0x36));

	_animations.load(_scene.headerLong(0x04) || isDOS() ? loadAnimations(0) : ByteArray());

	if (isDOS()) {
		if (!_dosGraphics.loadSprites(0, kHeroFrames, _sprites))
			warning("Scene %d has no valid sprites", num);
		return true;
	}
	ByteArray sprites;
	const uint32 spritePos = _scene.filePos(_scene.headerLong(0x08));
	if (_scene.headerLong(0x08)) {
		sprites = unpackRNC(_scene.file(), spritePos);
		if (sprites.empty() && spritePos < _scene.file().size())
			sprites = ByteArray(&_scene.file()[spritePos], _scene.file().size() - spritePos);
	}
	if (!_sprites.append(sprites, kHeroFrames) && !sprites.empty())
		warning("Scene %d has no valid sprites", num);

	return true;
}

/** The position is the one after the block of the scene, also for the DOS version */
bool UniverseEngine::loadPalette(uint32 pos) {
	if (isDOS())
		return _dosGraphics.loadPalette(pos, _palette, _screen.format);
	return _palette.load(_scene.file(), _scene.filePos(pos), _screen.format) != 0;
}

/** Load one of the pictures of the scene */
bool UniverseEngine::loadPicture(uint32 pos) {
	return isDOS() ? _dosGraphics.loadBackground(pos, _background) : _background.loadPicture(_scene, pos);
}

/** Load a screen of a large scene by its map, or the usual picture if there is none */
bool UniverseEngine::loadBackground(uint32 map) {
	if (isDOS())
		return map ? _dosGraphics.loadScreen(map, _background) : _dosGraphics.loadBackground(0, _background);
	return _background.load(_scene, map);
}

/** Load sprites that replace those after the first ones */
bool UniverseEngine::loadSprites(uint32 pos, uint first) {
	if (isDOS())
		return _dosGraphics.loadSprites(pos, first, _sprites);
	return _sprites.append(unpackRNC(_scene.file(), _scene.filePos(pos)), first);
}

/** Load a list of background animations, or the first one of the scene */
ByteArray UniverseEngine::loadAnimations(uint32 pos) {
	if (!isDOS())
		return unpackRNC(_scene.file(), _scene.filePos(pos ? pos : _scene.headerLong(0x04)));
	_animationsPos = pos;
	ByteArray list = makeDosAnimations(_sceneNum, pos, BackgroundAnimations::kBase);
	if (!_dosGraphics.loadAnimations(pos, list))
		warning("Scene %d has no valid animations at %d", _sceneNum, pos);
	return list;
}

void UniverseEngine::mirrorSprite(uint num) {
	_sprites.mirror(num);
	if (isDOS())
		_dosGraphics.mirrorSprite(num);
}

/** Draw something behind the objects. In the DOS version, black shows where the sky is */
void UniverseEngine::drawStar(int pos, byte color) {
	if (!isDOS()) {
		_canvas[pos] |= color;
		return;
	}
	byte &pixel = _dosGraphics.canvas()[pos];
	if (!pixel || pixel == DosGraphics::sceneColor(0))
		pixel = _dosGraphics.nearestColor(DosGraphics::sceneColor(color));
}

bool UniverseEngine::loadScene(int num) {
	if (!loadSceneFiles(num))
		return false;

	setFlag(kFlagAlways);
	updateClothes();
	setVar(kVarSceneIndex, num - 1);
	setVar(kVarMusicOverride, 0);
	setVarByte(kVarOnlyWatch, 0);
	setVarByte(kVarHeroLocked, 0);
	setVarByte(kVarHeroCarried, 0);
	setVarByte(kVarWalkStraight, 0);
	setVarByte(kVarCursorHidden, 0);
	setVarLong(kVarHeroEffect, 0);
	setVar(kVarScreen, _scene.headerWord(0x20));
	setVar(kVarScrollX, _scene.headerWord(0x2a));
	setVar(kVarScrollY, _scene.headerWord(0x2c));
	setVar(kVarPerspectiveX, _scene.headerWord(0x44));
	setVar(kVarPerspectiveY, _scene.headerWord(0x46));
	setVar(kVarPerspectiveDistance, _scene.headerWord(0x48));
	setVar(kVarPerspectiveBias, _scene.headerWord(0x4a));
	setVarByte(kVarInputBlocked, 0);
	setVarByte(kVarSavedBlocked, 0);
	setVarByte(kVarOnWaypoints, 0);
	setVarByte(kVarHeroOrder, 0);
	setVarByte(kVarPanelOpen, 0);
	setVarByte(kVarActionActive, 0);
	setVarByte(kVarNoWrapping, 0);
	setVarLong(kVarMode, 0);
	setVarLong(kVarDelayedCall, 0);
	setVarLong(kVarSavedUpdate, 0);
	setVarLong(kVarScreens, _scene.headerLong(0x3c));
	setVarLong(kVarExitZones, _scene.headerLong(0x40));
	setVarLong(kVarPanelClosed, 0);
	setVarLong(kVarHotspots, _scene.headerLong(0x4c));
	setVarLong(kVarActions, _scene.headerLong(0x56));
	setVar(kVarSceneText, _scene.headerWord(0x54));
	setVarLong(kVarWaypoints, 0);
	setVar(kVarTargetDepth, -1);
	setVar(kVarScaleDepth, -1);
	setVar(kVarForcedX, 0);
	setVar(kVarForcedY, 0);
	setVarLong(kVarObjectList, _scene.headerLong(0x18));
	setVarLong(kVarBehindAreas, _scene.headerLong(0x5e));
	setVarLong(kVarTriggers, _scene.headerLong(0x66));
	_walker.reset();
	setVarLong(kVarHeroPathX + 4, 0);
	setVarLong(kVarHeroPathY + 4, 0);

	_objects.clear();
	placeHero();
	_objects.spawnSceneObjects();
	scrollObjects(getVar(kVarScreen), -1);
	spawnItems();
	_objects.addObstacles();

	if (isDOS())
		_walker.moveToFloor();

	// Entrances may start a small scene of their own
	const uint32 entranceRoutine = readLong(_scene.headerLong(0x5a) + getVar(kVarEntrance) * 12 + 8);
	if (_objects.hero().active() && entranceRoutine)
		callRoutine(entranceRoutine, &_objects.hero());
	// His feet are still where they were in the last scene
	if (!getVarByte(kVarHeroCarried))
		_objects.updateHero();
	if (getVar(kVarInvisible))
		_objects.hero().set(Object::kFlags, _objects.hero().get(Object::kFlags) | Object::kShadow);

	_interface.setCursor(1);

	debugC(1, kDebugScript, "Loaded scene %d", num);
	return true;
}

int UniverseEngine::heroScaleLevel() {
	const int depth = getVar(kVarScaleDepth) >= 0 ? getVar(kVarScaleDepth) : getVar(kVarHeroDepth);
	return CLIP(depth + getVar(kVarPerspectiveBias), 0, 127) >> 2;
}

int UniverseEngine::projectY(int y, int depth) {
	const int distance = getVar(kVarPerspectiveDistance), centerY = getVar(kVarPerspectiveY);
	return distance ? (y - centerY) * (distance - depth) / distance + centerY : y;
}

int UniverseEngine::screenColumns() const {
	return MAX<int>(_scene.headerWord(0x26) / kScreenWidth, 1);
}

void UniverseEngine::scrollObjects(int screenNum, int sign) {
	_objects.scroll(sign * (screenNum % screenColumns()) * kScreenWidth, sign * (screenNum / screenColumns()) * kScreenHeight);
}

/** Large scenes with square screens have items lying around. Some of them only show a screen when the entrance is known */
void UniverseEngine::spawnItems(bool isShown) {
	const int screenNum = getVar(kVarScreen);
	// Scenes can have different ways to draw their background, and all but one of them place the items
	const uint16 style = _scene.headerWord(0x30);
	if (style == 0xa2 || style == 0xa8 || style == 0x20a || (!style && isShown))
		_objects.spawnItems((screenNum % screenColumns()) * kScreenWidth, (screenNum / screenColumns()) * kScreenHeight);
}

void UniverseEngine::gameOver(int text, uint32 definition, int x, int y) {
	_gameOver.active = true;
	_gameOver.text = text;
	_gameOver.definition = definition;
	_gameOver.x = x;
	_gameOver.y = y;
}

/**
 * The original goes back to the title now. Here the player can load a game. Otherwise
 * Boris returns to where he entered the scene.
 */
void UniverseEngine::showGameOver() {
	const uint32 kPictureScenes = 0xf1bc;
	const int scene = _sceneNum, entrance = getVar(kVarEntrance), text = _gameOver.text;
	_nextScene = 0;

	fadeOut();
	_music.stop();
	_brightness = kFullBrightness;
	setVar(kVarInvisible, 0);
	setVar(kVarScrollX, 0);
	setVarLong(kVarMode, 0);
	setVarLong(kVarDelayedCall, 0);
	setVarLong(kVarAnimations, 0);
	_animations.load(ByteArray());
	_background.clear();
	_objects.clear();
	if (_gameOver.definition)
		_objects.spawn(_gameOver.definition, _gameOver.x, _gameOver.y);
	drawObjects();
	if (text > 0)
		_interface.showText(text);
	else if (!text)
		waitForClick(250);

	int picture = 39;
	for (uint32 pos = kPictureScenes; (int16)_exe.word(pos) >= 0; pos += 2) {
		if (_exe.word(pos) == scene)
			picture = 58;
	}
	setVar(kVarEntrance, 0);
	if (!shouldQuit() && loadScene(picture)) {
		playSceneMusic();
		drawObjects();
		waitForClick(250);
	}

	if (!shouldQuit() && !_loadStream && !getMetaEngine()->listSaves(_targetName.c_str()).empty())
		loadGameDialog();
	_gameOver.active = false;
	if (_loadStream)
		return;
	setVar(kVarEntrance, entrance);
	loadScene(scene);
	playSceneMusic();
}

void UniverseEngine::showScreen(int num, uint32 map, uint32 objectList, uint32 hotspots) {
	_objects.clearScreen();
	scrollObjects(getVar(kVarScreen), 1);
	setVar(kVarScreen, num);
	setVarLong(kVarObjectList, objectList);
	setVarLong(kVarHotspots, hotspots);
	if (!loadBackground(map))
		warning("Screen %d of scene %d has no valid background", num, _sceneNum);
	_objects.spawnSceneObjects();
	scrollObjects(num, -1);
	spawnItems(true);
	_objects.addObstacles();
	_walker.stop();
	setVar(kVarScaleDepth, -1);
}

/** Large scenes have a table of screens instead of routines for the exits */
void UniverseEngine::changeScreen(int direction) {
	enum { kRow = 0x276 };
	const uint32 table = getVarLong(kVarScreens);
	const int style = _scene.headerWord(0x3a), screenNum = getVar(kVarScreen), columns = screenColumns();
	const int heroX = getVar(kVarHeroX);
	if (!table)
		return;

	if (style == kExitsFourWays) {
		const uint32 exit = table + screenNum * 44 + 12 + (direction & 3) * 8;
		const int16 next = readWord(exit);
		if (next < 0)
			return;
		setVar(kVarHeroX, heroX + (int16)readWord(exit + 2));
		setVar(kVarHeroY, getVar(kVarHeroY) + (int16)readWord(exit + 4));
		setVar(kVarHeroDepth, CLIP(getVar(kVarHeroDepth) + (int16)readWord(exit + 6), 0, 127));
		showScreen(next, readLong(table + next * 44), readLong(table + next * 44 + 4), readLong(table + next * 44 + 8));
		return;
	}

	if (style != kExitsRing && style != kRow) {
		warning("Unknown kind of exits %x in scene %d", style, _sceneNum);
		return;
	}
	const bool left = heroX <= (style == kExitsRing ? 144 : 128);
	int next = screenNum + (left ? -1 : 1);
	if (style == kRow && (next < 0 || next >= columns))
		return;
	next = (next + columns) % columns;
	setVar(kVarHeroX, heroX + (left ? 300 : -300));

	uint32 routine;
	if (style == kExitsRing) {
		const uint32 entry = table + next * 20;
		setVarLong(kVarTriggers, readLong(entry + 12));
		showScreen(next, readLong(entry), readLong(entry + 4), readLong(entry + 8));
		routine = readLong(entry + 16);
	} else {
		const uint32 entry = table + next * 12;
		showScreen(next, 0, readLong(entry), readLong(entry + 4));
		routine = readLong(entry + 8);
	}
	if (routine)
		callRoutine(routine, &_objects.hero());
}

/**
 * Most exits only set the entrance and go to another scene. The numbers are
 * read from the code of the scene.
 */
bool UniverseEngine::plainExit(uint32 address) {
	int entrance = getVar(kVarEntrance), scene;

	if (readLong(address) == 0x426d065a) {			// clr.w entrance
		entrance = 0;
		address += 4;
	} else if (readWord(address) == 0x3b7c && readWord(address + 4) == kVarEntrance) {	// move.w #n,entrance
		entrance = readWord(address + 2);
		address += 6;
	}

	if ((readWord(address) & 0xff00) == 0x7000) {		// moveq #n,d0
		scene = readWord(address) & 0xff;
		address += 2;
	} else if (readWord(address) == 0x303c) {		// move.w #n,d0
		scene = readWord(address + 2);
		address += 4;
	} else {
		return false;
	}

	// Call changeScene
	if (readLong(address) != 0x2c6d055a || readLong(address + 4) != 0x4eae00ba)
		return false;
	changeScene(scene, entrance);
	return true;
}

bool UniverseEngine::findExit(const Common::Point &pos, Common::Rect &area) {
	const uint32 zones = getVarLong(kVarExitZones);
	const uint16 style = _scene.headerWord(0x3a);
	if (!zones || (style && style != kExitsFourWays && style != kExitsRing))
		return false;
	for (uint32 zone = zones; (int16)readWord(zone) >= 0; zone += 10) {
		const int left = (int16)readWord(zone), top = (int16)readWord(zone + 2), right = (int16)readWord(zone + 4), bottom = (int16)readWord(zone + 6);
		// Some areas in the middle of the decks of the liner belong to side corridors
		const int kMaxMargin = 16;
		if (style == kExitsRing && right - left > kMaxMargin)
			continue;
		if (pos.x >= left && pos.x <= right && pos.y >= top && pos.y <= bottom) {
			area = Common::Rect(left, top, right, bottom);
			return true;
		}
	}
	return false;
}

void UniverseEngine::checkExits(const Common::Point &feet) {
	const uint32 zones = getVarLong(kVarExitZones);
	if (!zones || _nextScene)
		return;

	for (int i = 0; (int16)readWord(zones + i * 10) >= 0; ++i) {
		const uint32 zone = zones + i * 10;
		if (feet.x < (int16)readWord(zone) || feet.y < (int16)readWord(zone + 2)
				|| feet.x > (int16)readWord(zone + 4) || feet.y > (int16)readWord(zone + 6))
			continue;

		if (_scene.headerWord(0x3a)) {
			changeScreen((int16)readWord(zone + 8));
		} else if (getVarLong(kVarScreens)) {
			const uint32 routine = readLong(getVarLong(kVarScreens) + i * 4);
			if (!plainExit(routine))
				callRoutine(routine, &_objects.hero());
		}
		return;
	}
}

/** Walk while arrow keys are held */
void UniverseEngine::updateKeys() {
	static const int8 kDirections[3][3] = {
		{ 28, 0, 4 },
		{ 24, -1, 8 },
		{ 20, 16, 12 }
	};
	const int x = _keys[kKeyRight] - _keys[kKeyLeft], y = _keys[kKeyDown] - _keys[kKeyUp];
	_walker.setKeyDirection(kDirections[y + 1][x + 1]);
}

int UniverseEngine::neighbourScene(int step) const {
	SceneData scene;
	int num = _sceneNum;
	do {
		num += step;
	} while (num >= 1 && num <= kSceneCount && !scene.load(_exe, num));
	return num;
}

void UniverseEngine::handleKey(const Common::KeyState &key) {
	// These browse the scenes, as many ways between them do not work yet
	if (key.keycode == Common::KEYCODE_PAGEDOWN)
		changeScene(neighbourScene(1), 0);
	else if (key.keycode == Common::KEYCODE_PAGEUP)
		changeScene(neighbourScene(-1), 0);
	else if (key.keycode == Common::KEYCODE_SPACE || key.keycode == Common::KEYCODE_RETURN)
		_rightClick = true;
}

/** Every animation has a list of frames, and these only contain what is different from the last one */
void UniverseEngine::mirrorBackground(uint32 list) {
	enum { kEntrySize = 8 };
	for (; validAddress(list, kEntrySize) && (int16)readWord(list) >= 0; list += kEntrySize) {
		const int left = readWord(list) * 8, top = readWord(list + 2);
		_background.mirror(Common::Rect(left, top, left + readWord(list + 4) * 8, top + readWord(list + 6)));
	}
}

void UniverseEngine::animateBackground() {
	enum { kEntrySize = 14, kMaxEntries = 32 };
	uint32 entry = getVarLong(kVarAnimations) ? getVarLong(kVarAnimations) : (uint32)BackgroundAnimations::kBase;
	for (int i = 0; i < kMaxEntries && validAddress(entry, kEntrySize) && readLong(entry); ++i, entry += kEntrySize) {
		const uint32 animation = readLong(entry), counter = entry + 6, wait = entry + 8, frameCounter = animation + 2;
		if (!validAddress(animation, 4))
			continue;
		if (readWord(wait)) {
			writeWord(wait, readWord(wait) - 1);
			continue;
		}
		writeWord(counter, readWord(counter) - 1);
		if ((int16)readWord(counter) < 0) {
			writeWord(counter, readWord(entry + 4));
			writeWord(frameCounter, readWord(frameCounter) + 1);
		}
		const int count = readWord(animation);
		if (readWord(frameCounter) >= count) {
			writeWord(frameCounter, 0);
			const uint16 mask = readWord(entry + 10);
			if (mask)
				writeWord(wait, (getRandomNumber(0xffff) & mask) + readWord(entry + 12));
		}

		if (isDOS()) {
			_dosGraphics.animate(animation - BackgroundAnimations::kBase, readWord(frameCounter), _background);
			continue;
		}
		const uint32 frames = animation + 4;
		uint32 strip = frames + count * 4 + readLong(frames + readWord(frameCounter) * 4);
		while (validAddress(strip, 8) && (int16)readWord(strip) >= 0) {
			const int height = readWord(strip + 4);
			const byte planes = readWord(strip + 6) & 0x3f;
			int planeCount = 0;
			for (int p = 0; p < 6; ++p)
				planeCount += (planes >> p) & 1;
			const uint32 size = planeCount * height * 2;
			if (!validAddress(strip + 8, size))
				break;
			ByteArray data(size);
			for (uint32 pos = 0; pos < size; ++pos)
				data[pos] = readByte(strip + 8 + pos);
			_background.drawStrip((int16)readWord(strip) * 8, (int16)readWord(strip + 2), height, planes, data.empty() ? nullptr : &data[0]);
			strip += 8 + size;
		}
	}
}

void UniverseEngine::updateClothes() {
	const bool suit = testFlag(kFlagSuit);
	if (suit == _wearsSuit)
		return;
	if (isDOS() ? _dosGraphics.loadHero(suit, _sprites) : _sprites.replaceHero(loadPackedFile(suit ? "BORIS2.SPR" : "BORIS.SPR")))
		_wearsSuit = suit;
	else
		warning("The clothes of the hero cannot be loaded");
}

void UniverseEngine::drawObjects() {
	animateBackground();
	if (isDOS())
		_dosGraphics.startFrame(_canvas, _background._pixels);
	else
		memcpy(_canvas, _background._pixels, sizeof(_canvas));
	_logic->drawBehindObjects();
	_objects.drawAndUpdate();
}

/** The original counts every part of the colors up or down, so dark ones are reached first */
void UniverseEngine::darkenScreen() {
	for (int y = 0; y < _screen.h; ++y) {
		for (int x = 0; x < _screen.w; ++x) {
			byte rgb[3];
			_screen.format.colorToRGB(_screen.getPixel(x, y), rgb[0], rgb[1], rgb[2]);
			for (int i = 0; i < 3; ++i) {
				const int part = rgb[i] >> 4;
				rgb[i] = (_isVanishing ? MAX(part + _brightness - kFullBrightness, 0) : MIN<int>(part, _brightness)) * 17;
			}
			_screen.setPixel(x, y, _screen.format.RGBToColor(rgb[0], rgb[1], rgb[2]));
		}
	}
}

void UniverseEngine::fade(int from, int to) {
	enum { kStepTime = 3 };
	const int step = from < to ? 1 : -1;
	_isVanishing = step < 0;
	_brightness = from;
	while (_brightness != to && !interrupted()) {
		_brightness += step;
		waitFrames(kStepTime);
	}
	_brightness = to;
}

void UniverseEngine::fadeOut() {
	_music.fadeOut();
	fade(kFullBrightness, 0);
}

void UniverseEngine::fadeIn() {
	fade(0, kFullBrightness);
}

/** Show a scene after it was loaded */
void UniverseEngine::openScene() {
	drawObjects();
	fadeIn();
	playSceneMusic();
	describeScene();
}

void UniverseEngine::playSceneMusic() {
	_music.playScene(_exe, _sceneNum, getVar(kVarMusicOverride));
}

/** Show the canvas with the panel over it */
void UniverseEngine::present() {
	const int shift = getVar(kVarScrollX) & 15;
	byte line[kScreenWidth * kScreenHeight];
	memcpy(line, _canvas, sizeof(line));
	_terminal.draw(line);
	for (int y = 0; y < kDisplayHeight; ++y) {
		for (int x = 0; x < kScreenWidth; ++x) {
			const int src = x + shift;
			uint32 color = 0;
			if (y < kScreenHeight && src < kScreenWidth) {
				const int pos = y * kScreenWidth + src;
				if (isDOS() && (line[pos] & (DosGraphics::kReplaced | DosGraphics::kOverlay)))
					color = _dosGraphics.color(pos, line[pos]);
				else
					color = _palette.get(y, line[pos]);
			}
			_screen.setPixel(x, y, color);
		}
	}
	_interface.drawCounter(_screen);
	_interface.drawPanel(_screen);
	_interface.refreshCursor(false);
	if (isDark())
		darkenScreen();
	g_system->copyRectToScreen(_screen.getPixels(), _screen.pitch, 0, 0, _screen.w, _screen.h);
	g_system->updateScreen();
}

/** One step of the game */
/** The place of the car on the map, which can go everywhere from the start */
void UniverseEngine::initCar() {
	enum { kVarMapY = 1634, kVarPlaceX = 1636, kVarPlaceY = 1638, kVarFuel = 1640, kVarPlace = 1648, kFlagLanded = 42, kFlagFlying = 43 };
	if (!getVar(kVarFuel)) {
		setVar(kVarMapY, 125);
		setVar(kVarPlaceX, 70);
		setVar(kVarPlaceY, 184);
		setVar(kVarFuel, 40);
		setVar(kVarPlace, -1);
	}
	if (!testFlag(kFlagLanded))
		setFlag(kFlagFlying);
}

/** The first visit to a scene starts with its description */
void UniverseEngine::describeScene() {
	const int index = getVar(kVarSceneIndex), pos = kVarSeenScenes + (index >> 3);
	const byte bit = 1 << (index & 7);
	if ((getVar(kVarSceneText) & 0xffff) == 0xffff || (getVarByte(pos) & bit))
		return;
	setVarByte(pos, getVarByte(pos) | bit);
	_interface.showText(getVar(kVarSceneText));
}

void UniverseEngine::drawFrame() {
	if (!getVarByte(kVarPanelOpen)) {
		if (_leftClick)
			_walker.click(_mouse);
		drawObjects();
		updateInvisibility();
	}
	_interface.update();
	updateDelayedCall();
	clearInput();
	present();
}

Common::Point UniverseEngine::mouseMovement(const Common::Point &center) {
	const Common::Point movement = _mouse - center;
	if (movement.x || movement.y)
		g_system->warpMouse(center.x, center.y);
	_mouse = center;
	return movement;
}

bool UniverseEngine::leftButtonDown() const {
	return g_system->getEventManager()->getButtonState() & Common::EventManager::LBUTTON;
}

void UniverseEngine::waitFrames(int frames) {
	const uint32 end = g_system->getMillis() + frames * 20;
	++_waiting;
	while (!shouldQuit() && !_loadStream && g_system->getMillis() < end) {
		pollEvents();
		present();
		const uint32 now = g_system->getMillis();
		g_system->delayMillis(now < end ? MIN<uint32>(end - now, 20) : 0);
	}
	--_waiting;
	clearInput();
}

bool UniverseEngine::showGameFrame() {
	++_waiting;
	clearInput();
	present();
	_gameFrameEnd = MAX(MIN(_gameFrameEnd, g_system->getMillis()) + 20, g_system->getMillis());
	do {
		pollEvents();
		g_system->delayMillis(2);
	} while (!interrupted() && g_system->getMillis() < _gameFrameEnd);
	--_waiting;
	return !interrupted() && !_nextScene && !keyDown(kKeyQuit) && !keyDown(kKeyEscape) && !_escapePressed;
}

bool UniverseEngine::waitForClick(int frames) {
	clearInput();
	const uint32 end = g_system->getMillis() + MAX(frames, 0) * 20;
	bool result = false;
	++_waiting;
	while (!shouldQuit() && !_loadStream && !result && (frames < 0 || g_system->getMillis() < end)) {
		pollEvents();
		present();
		g_system->delayMillis(20);
		result = _leftClick || _rightClick;
	}
	--_waiting;
	clearInput();
	return result;
}

bool UniverseEngine::saveScreenshot(const Common::Path &path) {
	Common::DumpFile file;
	return file.open(path) && Image::writeBMP(file, _screen.rawSurface());
}

/** Save a picture of every scene after four seconds of play, to check the graphics */
void UniverseEngine::dumpScenes() {
	for (int num = 1; num <= kSceneCount && !shouldQuit(); ++num) {
		if (!loadScene(num))
			continue;
		for (int i = 0; i < 4 * kFrameRate; ++i)
			drawFrame();
		saveScreenshot(Common::Path(Common::String::format("universe-scene%02d.bmp", num)));
	}
}

void UniverseEngine::pollEvents() {
	Common::Event event;
	while (g_system->getEventManager()->pollEvent(event)) {
		switch (event.type) {
		case Common::EVENT_KEYDOWN:
			if (event.kbd.keycode == Common::KEYCODE_F5) {
				// Some desktops keep the usual Ctrl+F5 for themselves
				if (!event.kbdRepeat && !isPaused())
					openMainMenuDialog();
				memset(_keys, 0, sizeof(_keys));
				clearInput();
				break;
			}
			// Phones release a key at once, so that keyDown() misses it
			if (event.kbd.keycode == Common::KEYCODE_ESCAPE)
				_escapePressed = true;
			handleKey(event.kbd);
			// fall through
		case Common::EVENT_KEYUP:
			for (int i = 0; i < kKeyCount; ++i) {
				if (event.kbd.keycode == kKeyCodes[i])
					_keys[i] = event.type == Common::EVENT_KEYDOWN;
			}
			break;
		case Common::EVENT_MOUSEMOVE:
			_mouse = event.mouse;
			break;
		case Common::EVENT_LBUTTONDOWN:
			_mouse = event.mouse;
			_leftClick = true;
			break;
		case Common::EVENT_RBUTTONDOWN:
			_mouse = event.mouse;
			_rightClick = true;
			break;
		default:
			break;
		}
	}
}

Common::Error UniverseEngine::run() {
	Graphics::PixelFormat format(2, 5, 6, 5, 0, 11, 5, 0, 0);
	initGraphics(kScreenWidth, kDisplayHeight, &format);
	_screen.create(kScreenWidth, kDisplayHeight, format);
	setDebugger(new Console(this));

	if (isDOS()) {
		if (!_dosGraphics.open() || !_exe.loadDos() || !_dosGraphics.loadHero(false, _sprites)
				|| !_text.loadDos(_dosGraphics.archive(), _dosGraphics, _gameDescription->language) || !_interface.loadDos(_dosGraphics))
			return Common::kReadingFailed;
	} else if (!_exe.load(isCD32()) || !_sprites.append(loadPackedFile("BORIS.SPR"), 0) || _sprites.size() != kHeroFrames
			|| !_text.load(_gameDescription->language) || !_interface.load()) {
		return Common::kReadingFailed;
	}

	// The CD32 version has no other music. For the others, the extra path may lead to the tracks. The DOS version
	// has its own music in a program, which is not supported. It uses the files of the floppy version if there are any
	const uint kFirstAudioTrack = 2, kLastAudioTrack = 24;
	const bool hasTracks = existExtractedCDAudioFiles(kFirstAudioTrack) && existExtractedCDAudioFiles(kLastAudioTrack);
	_music.setFromCD(hasTracks || isCD32());
	if (!hasTracks && isCD32())
		warnMissingExtractedCDAudio();

	int first = kFirstScene;
	if (ConfMan.hasKey("boot_param"))
		first = ConfMan.getInt("boot_param");
	else
		setVar(kVarEntrance, kFirstEntrance);
	if (first == 9)	// For testing: without the ship that stops the car
		setVar(kVarEntrance, 1);
	initCar();
	if (first == 0) {
		dumpScenes();
		return Common::kNoError;
	}
	const int slot = ConfMan.hasKey("save_slot") ? ConfMan.getInt("save_slot") : -1;
	if (slot < 0 && !ConfMan.hasKey("boot_param")) {
		setVarByte(kVarCursorHidden, 0xff);
		if (isDOS()) {
			Common::ScopedPtr<DosStory> story(new DosStory(this));
			story->showIntro(_gameDescription->language);
		} else {
			Common::ScopedPtr<Story> story(new Story(this));
			story->showIntro(_gameDescription->language);
		}
		setVarByte(kVarCursorHidden, 0);
	}
	if ((slot < 0 || loadGameState(slot).getCode() != Common::kNoError) && !loadScene(first) && !loadScene(kFirstScene))
		return Common::kReadingFailed;
	if (!_loadStream)
		openScene();

	// Always at the speed of the original, not at the refresh rate of the monitor
	Graphics::FrameLimiter limiter(g_system, kRefreshRate, false);
	while (!shouldQuit()) {
		pollEvents();
		updateKeys();

		if (_gameOver.active)
			showGameOver();
		if (_won)
			showEnding();
		if (_finished)
			showEpilogue();
		if (_loadStream)
			applyLoadedGame();

		if (_nextScene) {
			const int previous = _sceneNum;
			fadeOut();
			if (!loadScene(_nextScene)) {
				warning("Scene %d is not available", _nextScene);
				loadScene(previous);
			}
			_nextScene = 0;
			openScene();
		}

		const int refreshes = kRefreshRate / kFrameRate + (_logic->isSlow() ? 1 : 0);
		for (int i = 0; i < refreshes; ++i)
			limiter.delayBeforeSwap();
		drawFrame();
		limiter.startFrame();
	}
	return Common::kNoError;
}

} // End of namespace Universe
