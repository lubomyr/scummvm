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

#ifndef UNIVERSE_INTERFACE_H
#define UNIVERSE_INTERFACE_H

#include "common/array.h"
#include "common/rect.h"
#include "common/str.h"
#include "universe/graphics.h"
#include "universe/text.h"

namespace Universe {

class UniverseEngine;
struct Object;

/** What the player points at: an object or an area of the scene */
struct Target {
	int x, y, width, height;
	int look, name;		// Text numbers
	int key;		// Items with the same number can be used on it
	int operate;
	int action;		// Number of an action record of the scene
	uint32 flags;
	Object *obj;

	Target() { clear(); }
	void clear();
	bool can(int bit) const { return (flags >> bit) & 1; }
};

/** The icons at the bottom of the screen, the cursor, the inventory and texts on screen */
class Interface {
public:
	void drawPicture(const Common::Array<Frame> &pictures, uint num, int left, int top);
	enum { kTextColor = 24, kPulsingColor = 31 };

	enum {
		kPanelWidth = 320, kPanelHeight = 224, kPanelTop = 176,
		kIconsTop = 188	// Things behind the line of text can still be clicked
	};

	// Bits of targets and items that tell what can be done with them
	enum ActionBit {
		kCanTalk = 12, kCanTalkFar = 13,
		kCanPush = 16, kCanOperate = 17, kCanOpen = 18, kCanEat = 19, kCanWear = 20, kCanLook = 21,
		kCanTake = 24, kCanJump = 25, kCanInsert = 26, kCanThrow = 27, kCanUse = 30, kCanAttack = 31
	};

private:
	struct Button {
		Common::Rect area;
		uint32 routine;
		int text;
	};

	struct TextBox {
		int x, y;		// In characters
		int width, height;	// In characters and in pixels
		const byte *text;
	};

	UniverseEngine *_vm;
	ByteArray _menu;	// Border around descriptions of items
	ByteArray _graphics;
	ByteArray _icons;
	ByteArray _cursors, _hand;
	ByteArray _panel;	// Color numbers of the picture with the panel
	uint16 _panelColors[32];
	// The same of the DOS version
	Common::Array<Frame> _dosPanels, _dosButtons, _dosItems, _dosCursors;
	Common::Array<Frame> _dosWindow;	// Parts of speech bubbles and faces of Boris
	Common::Array<Frame> _dosStatic;	// Has the keypad
	ByteArray _dosFaceFrame;
	Common::Array<Button> _buttons;
	int _hover, _highlighted;
	bool _panelVisible, _fullPanel;
	bool _cursorHidden;
	bool _screenOpen;	// The panel belongs to the scene
	int _brightness, _brightnessStep;
	int _cursor;
	bool _cursorOnPanel;
	Common::String _sentence;
	Common::String _lastLine;
	Target _target;
	bool _itemFar;			// An attack does not reach
	uint32 _chooseRoutine;
	bool _quietWhenEmpty;
	bool _buttonsLocked;	// Items are targets now
	bool _facesHidden;	// In a dialog, while the picture shows who talks
	bool _heroOnRight;	// In a dialog, he looks to the left
	byte _savedCanvas[kScreenWidth * kScreenHeight];
	ByteArray _faces;	// Boris while he talks, and the frame around him

	// Graphics
	/** Color 1 is white and the last one pulses */
	byte panelColorNum(byte color) const;
	void drawButtons(uint32 icons);
	void clearPanel();
	void outline(int num, byte color);
	void showLine(const Common::String &line);
	void updateHover();
	void updateCursorShape(bool onPanel);
	uint32 panelColor(byte color) const;
	void drawShape(int num, int left, int top);
	static const byte *skipPrefix(const byte *text);

	// Panels
	void loadButtons(uint32 icons, uint32 actions, uint32 areas);
	void openPanel();
	bool chooseItem(uint32 routine);
	void scrollItems();
	void showItem();
	void run(uint32 address);

	// Items, by position in the inventory
	int nthItem(int num) const;
	int chosenItem() const;
	uint32 itemAddress(int slot) const;
	int itemName(int slot) const;
	int itemIcon(int slot) const;
	bool fits(int bit) const;
	bool targetItem();
	void combine(int first, int second);

	// Actions
	void startMode(int cursor, uint32 routine);
	void fail(int text);
	void startSentence(int verb, int preposition, uint32 routine);
	void showSentence();
	void finishSentence();
	void walkToTarget(uint32 routine);
	void takeTarget();
	void refuse(int text);
	uint32 actionRoutine(uint32 address) const;
	void setActionDepth(int flags);

	// Text on screen
	TextBox placeText(int num, bool speech) const;
	const byte *drawSpeech(int num, bool tail = true);

	// Dialogs
	void startTalking();
	uint32 dialogEntry(int num) const;
	void drawFaceFrame(int left);
	void drawFace(int shape);
	void drawSpeaker(uint32 frames, int shape);
	bool moveMouth(const byte *text, uint32 speaker, int &words);
	uint32 chooseLine(uint32 list);

	void enterCode(uint32 code, int action);

public:
	Interface(UniverseEngine *vm);

	bool load();
	bool loadDos(DosGraphics &graphics);
	/** Close everything after loading a game */
	void reset();
	/** One step of the mode the player has chosen and of the panel */
	void update();
	/** Run code of the original that belongs to the interface. Returns false if it does not */
	bool call(uint32 address);

	bool findTarget(const Common::Point &pos);
	const Target &target() const { return _target; }
	/** Answers of a dialog come from this place */
	void setSpeaker(const Common::Point &pos, int width, int height = -1);
	bool runAction(int num);
	void resetCursor();
	void flashCursor(int num);
	void setCursor(int num);

	bool panelVisible() const { return _panelVisible; }
	void closePanel();
	/** Open a panel of a scene, which uses the whole picture */
	void openScreen(uint32 icons, uint32 actions, uint32 areas);
	/** Make both monitors of the panel black */
	void clearScreen();
	Bitmap panel() { return Bitmap(&_panel[0], kPanelWidth, kPanelHeight); }
	void unpackPlanes(const ByteArray &data, uint32 pos, int width, int height, int left, int top);
	/** Show what the player does until the panel changes */
	void lockSentence(int verb, int preposition, int cursor);
	void drawPanel(Graphics::ManagedSurface &screen) const;
	void drawCounter(Graphics::ManagedSurface &screen) const;
	void refreshCursor(bool force);

	void addItem(uint32 item, uint32 flags);
	void removeItem(int slot);
	/** Put another item into the place of the first one, if Boris has it */
	void replaceItem(uint32 item, uint32 newItem);
	void dropItem(uint32 item);
	/** The item that the player is using */
	void removeUsedItem();
	bool hasItem(uint32 item) const;

	/** Show a text for a time in 1/50 seconds, or until the player clicks */
	void showText(int num, int frames = -1, byte color = kTextColor);
	void heroSay(int num);
	void speak(int num, bool tail);
	/** Somebody who is not an object speaks from this place */
	void voiceSay(int num, const Common::Point &pos);
	/**
	 * Talk until the end of a dialog of the scene. The picture stands still meanwhile.
	 * Without faces, Boris is at the right of the picture, and the answers are voices.
	 * His face can be at the right, too, if nobody else has a face.
	 */
	void talk(int num, bool faces = true, bool heroOnRight = false);
};

} // End of namespace Universe

#endif
