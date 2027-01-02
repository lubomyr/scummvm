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

#ifndef UNIVERSE_H
#define UNIVERSE_H

#include "common/keyboard.h"
#include "common/random.h"
#include "engines/advancedDetector.h"
#include "engines/engine.h"
#include "graphics/managed_surface.h"
#include "universe/dosgraphics.h"
#include "universe/graphics.h"
#include "universe/interface.h"
#include "universe/logic.h"
#include "universe/music.h"
#include "universe/objects.h"
#include "universe/resource.h"
#include "universe/terminal.h"
#include "universe/text.h"
#include "universe/walker.h"

namespace Universe {

/** Global variables of the original that are known, by offset */
enum Variable {
	kVarPanelOpen = 15,		// The game stands still while this is set
	kVarOnWaypoints = 26,
	kVarHeroOrder = 27,		// Draws the hero first if positive and last if negative
	kVarInputBlocked = 34,
	kVarHeroCarried = 43,		// Something else moves the hero
	kVarPanelTalk = 45,
	kVarNoWrapping = 50,		// Objects can be far away from the screens
	kVarActionActive = 51,
	kVarSavedBlocked = 52,
	kVarWalkStraight = 58,	// The hero stops at obstacles instead of walking around them
	kVarPanelMode = 64,		// Closing the panel ends the current mode
	kVarHeroFeetX = 80,
	kVarHeroFeetY = 82,
	kVarHeroScreenX = 106,
	kVarHeroScreenY = 108,
	kVarForcedDirection = 114,
	kVarForcedX = 122,		// Clicks lead the hero to this column if not 0
	kVarForcedY = 124,		// The same for the line
	kVarDirection = 116,
	kVarCursorTimer = 118,
	kVarMusicOverride = 132,	// Tune for this scene if not 0, set by entrances
	kVarSpeechX = 150,
	kVarSpeechY = 152,
	kVarHeroPathX = 182,
	kVarHeroPathY = 190,
	kVarWaypoints = 1234,
	kVarAnimations = 1238,		// Another list of background animations, if not 0
	kVarFlags = 1374,		// Bits
	kVarSceneIndex = 1440,
	kVarScrollX = 1452,
	kVarScrollY = 1454,
	kVarActionDirection = 1568,
	kVarScreen = 1458,
	kVarPerspectiveX = 1536,
	kVarPerspectiveY = 1538,
	kVarPerspectiveDistance = 1540,
	kVarPerspectiveBias = 1542,
	kVarText = 1556,
	kVarSeenScenes = 1398,		// One bit for every scene that has been described
	kVarSceneText = 1558,
	kVarDelay = 1564,		// Frames until the delayed call
	kVarLineDelay = 1566,
	kVarScaleDepth = 1570,		// Used instead of the depth of the hero if not negative
	kVarTargetDepth = 1572,		// Scripts move the hero there
	kVarPause = 1594,
	kVarDialog = 1596,
	kVarHeroLocked = 36,		// The hero does not walk
	kVarCursorHidden = 42,
	kVarOnlyWatch = 21,		// Terminals ignore the player
	kVarHeroEffectStep = 1620,
	kVarEntrance = 1626,
	kVarFirstItem = 1668,
	kVarInvisible = 1714,		// Time for which nobody sees Boris: frames and a decimal number
	kVarSavedDelay = 1740,
	kVarSavedCall = 1742,
	kVarHeroX = 1866,
	kVarHeroY = 1870,
	kVarHeroDepth = 1874,
	kVarObjectList = 1902,
	kVarScreens = 1930,		// Screens of the scene, or routines of its exits
	kVarExitZones = 1938,
	kVarBehindAreas = 1942,
	kVarMode = 1954,		// Routine for what the player is doing, for every frame
	kVarIcon = 1958,		// Routine of the last icon that was clicked
	kVarHotspots = 1974,
	kVarDelayedCall = 1994,
	kVarActions = 2006,
	kVarAction = 2010,
	kVarDepthSpeed = 2014,
	kVarUsedItem = 2018,
	kVarPanelClosed = 2082,		// Routine for when the panel closes, if not 0
	kVarHeroEffect = 2102,		// Routine that changes the picture of the hero, if not 0
	kVarTriggers = 2130,
	kVarSavedUpdate = 2154,
	kVarSpeechList = 2166,
	kVarThrownItem = 2170,
	kVarObjects = 5242,		// The objects follow the variables
	kVarCount = kVarObjects
};

enum {
	kWalkRoutine = 0x5e9e,
	kFirstScene = 2,
	kFirstEntrance = 3,
	kFlagAlways = 1,	// For lines of dialogs without a condition
	kFlagSuit = 35		// Boris wears the suit from the wardrobe
};

class UniverseEngine : public Engine {
public:
	enum Key { kKeyUp, kKeyDown, kKeyLeft, kKeyRight, kKeyQuit, kKeyEscape, kKeyCount };

private:
	const ADGameDescription *_gameDescription;
	Common::RandomSource _randomSource;
	Executable _exe;
	Graphics::ManagedSurface _screen;
	byte _vars[kVarCount];
	SceneLogic *_logic;
	Common::Array<uint32> _missingRoutines;
	int _sceneNum;
	int _nextScene;
	uint32 _animationsPos;	// Of the last list, only for the DOS version
	int _waiting;		// The picture stands still in the middle of a frame
	Common::SeekableReadStream *_loadStream;	// State of a saved game to go on with
	int _loadScene;
	int _loadVersion;
	bool _wearsSuit;
	uint32 _gameFrameEnd;
	struct GameOver {
		bool active;
		int text;	// 0 if there is none, -1 to show the last picture at once
		uint32 definition;
		int x, y;
	} _gameOver;
	bool _won;
	bool _finished;
	enum { kFullBrightness = 16 };
	int _brightness;
	bool _isVanishing;
	Common::Point _mouse;
	bool _leftClick, _rightClick, _escapePressed;

	bool _keys[kKeyCount];

	Object *objectAt(int var, int &field);
	void placeHero();
	void spawnItems(bool isShown = false);
	void updateKeys();
	bool plainExit(uint32 address);
	int screenColumns() const;
	void scrollObjects(int screenNum, int sign);
	void drawFrame();
	void drawObjects();
	void animateBackground();
	void present();
	void pollEvents();
	void updateDelayedCall();
	void updateInvisibility();
	bool callEngineRoutine(uint32 address, Object *obj);
	void nextSpeech(Object &hero);
	void dumpScenes();
	void handleKey(const Common::KeyState &key);
	int neighbourScene(int step) const;
	void showGameOver();
	void showEnding();
	void fade(int from, int to);
	void darkenScreen();
	void openScene();
	void playSceneMusic();
	void showEpilogue();
	void initCar();
	void describeScene();
	bool loadSceneFiles(int num);
	bool loadBackground(uint32 map);
	bool syncState(Common::Serializer &s);
	void applyLoadedGame();

protected:
	Common::Error run() override;

public:
	SceneData _scene;
	SpriteBank _sprites;
	LinePalette _palette;
	Background _background;
	BackgroundAnimations _animations;
	DosGraphics _dosGraphics;
	byte _canvas[kScreenWidth * kScreenHeight];	// Color numbers of the picture being drawn
	ObjectManager _objects;
	Music _music;
	Walker _walker;
	TextManager _text;
	Interface _interface;
	Terminal _terminal;

	UniverseEngine(OSystem *syst, const ADGameDescription *gameDesc);
	~UniverseEngine() override;

	bool hasFeature(EngineFeature f) const override {
		return f == kSupportsReturnToLauncher || f == kSupportsLoadingDuringRuntime || f == kSupportsSavingDuringRuntime;
	}
	bool canLoadGameStateCurrently(Common::U32String *msg = nullptr) override { return true; }
	bool canSaveGameStateCurrently(Common::U32String *msg = nullptr) override;
	Common::Error loadGameStream(Common::SeekableReadStream *stream) override;
	Common::Error saveGameStream(Common::WriteStream *stream, bool isAutosave = false) override;
	uint32 getRandomNumber(uint maxNum) { return _randomSource.getRandomNumber(maxNum); }

	const Executable &executable() const { return _exe; }
	bool isDOS() const { return _gameDescription->platform == Common::kPlatformDOS; }
	bool isCD32() const { return _gameDescription->platform == Common::kPlatformAmiga && _gameDescription->extra; }
	/** Two flights that the floppy version does not show. The DOS version has their files, but its program never uses them */
	bool hasFlights() const { return isCD32() || isDOS(); }
	int sceneNum() const { return _sceneNum; }
	bool loadScene(int num);

	// Other parts of the file of the scene
	bool loadPalette(uint32 pos);
	bool loadPicture(uint32 pos);
	bool loadSprites(uint32 pos, uint first);
	ByteArray loadAnimations(uint32 pos);
	void mirrorSprite(uint num);
	/** What is drawn so far, without texts */
	byte *stage() { return isDOS() ? _dosGraphics.canvas() : _canvas; }
	void drawStar(int pos, byte color);
	void changeScene(int num) { _nextScene = num; }
	void changeScene(int num, int entrance) { setVar(kVarEntrance, entrance); _nextScene = num; }
	/** Boris is dead. Shows an object and a text after this frame */
	void gameOver(int text, uint32 definition, int x, int y);
	/** The Emperor is defeated. Shows the ending after this frame */
	void winGame() { _won = true; }
	/** The last scene is over. Shows the epilogue after this frame */
	/** The picture and the music vanish slowly, or the picture comes back */
	void fadeOut();
	void fadeIn();
	bool isDark() const { return _brightness != kFullBrightness; }
	void finishGame() { _finished = true; }
	/** Show another part of a large scene. The map is 0 for a normal picture */
	void showScreen(int num, uint32 map, uint32 objectList, uint32 hotspots);
	/** Go to a neighbour of the current screen */
	void changeScreen(int direction);
	void checkExits(const Common::Point &feet);
	/** Whether there is an exit to another scene at a position */
	bool findExit(const Common::Point &pos, Common::Rect &area);
	bool playMusic(int tune) { return _music.play(_exe, _sceneNum, tune); }
	bool saveScreenshot(const Common::Path &path);

	/** Size of the hero, 0 is the largest and 31 the smallest */
	int heroScaleLevel();
	int projectY(int y, int depth);

	/** Run a routine of the original program, if it has been rewritten */
	void callRoutine(uint32 address, Object *obj, uint32 argument = 0);
	/** Let the scene go on without showing it */
	void skipFrame() { drawObjects(); }
	/** Mirror parts of the background. The list has their positions, with x and the width in bytes */
	void mirrorBackground(uint32 list);

	const Graphics::PixelFormat &screenFormat() const { return _screen.format; }
	const Common::Point &mouse() const { return _mouse; }
	bool clicked() const { return _leftClick; }
	bool leftButtonDown() const;
	/** How far the mouse has moved from this place, where it is put back */
	Common::Point mouseMovement(const Common::Point &center);
	bool keyDown(Key key) const { return _keys[key]; }
	bool rightClicked() const { return _rightClick; }
	/** Whether another scene follows after this frame */
	bool isLeaving() const { return _nextScene != 0; }
	/** Stop waiting, as the program ends or a game was loaded */
	bool interrupted() const { return shouldQuit() || _loadStream; }
	void clearInput() { _leftClick = _rightClick = _escapePressed = false; }
	/** Wait while the picture stands still. The time is in 1/50 seconds */
	void waitFrames(int frames);
	/** Show the picture of a game in the game for 1/50 seconds. Returns false if the player leaves the game */
	bool showGameFrame();
	/** Returns false if the player did not click in time. There is no limit for negative times */
	bool waitForClick(int frames = -1);

	// Events of the game. Negative numbers clear a flag or test that it is not set
	bool testFlag(int num);
	void setFlag(int num);
	/** Returns the new state */
	bool toggleFlag(int num);

	/** Load the sprites of the hero again if he has changed */
	void updateClothes();
	/** Give the control of the hero back after an action */
	void restoreHeroUpdate();
	/** Boris says the texts of a list, only once if the flag is not negative */
	void queueSpeech(int flag, uint32 list);
	/** The same, but the player cannot do anything meanwhile */
	void queueSpeechDelayed(int flag, uint32 list);
	/** Say the current text before other delayed things happen */
	void delaySpeech();

	// Memory of the original, by address
	bool validAddress(uint32 address, uint32 size) const;
	uint16 readWord(uint32 address) const;
	byte readByte(uint32 address) const { return (address & 1) ? readWord(address & ~1) & 0xff : readWord(address) >> 8; }
	uint32 readLong(uint32 address) const { return ((uint32)readWord(address) << 16) | readWord(address + 2); }
	void writeWord(uint32 address, uint16 value);
	void writeByte(uint32 address, byte value);
	void writeLong(uint32 address, uint32 value) { writeWord(address, value >> 16); writeWord(address + 2, value & 0xffff); }

	// Global variables, by offset
	byte getVarByte(int var);
	void setVarByte(int var, byte value);
	int16 getVar(int var) { return (int16)((getVarByte(var) << 8) | getVarByte(var + 1)); }
	void setVar(int var, int value) { setVarByte(var, (value >> 8) & 0xff); setVarByte(var + 1, value & 0xff); }
	uint32 getVarLong(int var) { return ((uint32)(uint16)getVar(var) << 16) | (uint16)getVar(var + 2); }
	void setVarLong(int var, uint32 value) { setVar(var, value >> 16); setVar(var + 2, value & 0xffff); }
};

} // End of namespace Universe

#endif
