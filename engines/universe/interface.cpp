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

#include "common/debug.h"
#include "common/endian.h"
#include "common/textconsole.h"
#include "graphics/cursorman.h"
#include "universe/detection.h"
#include "universe/interface.h"
#include "universe/universe.h"

namespace Universe {

// Tables of the original program
enum {
	kApi = 0x8,			// Addresses that scenes use, by offset
	kPickUpScripts = 0xf746,	// By direction
	kMainIcons = 0xf880, kMainActions = 0xf854, kMainAreas = 0xf8ac,
	kOptionIcons = 0xf91e, kOptionActions = 0xf8e6, kOptionAreas = 0xf956,
	kInfoIcons = 0xfaaa, kInfoActions = 0xfa96, kInfoAreas = 0xfabe,
	kCombinations = 0xf16a,
	kTailShapes = 0x100ca,
	kGeneralActions = 0x100e6,
	kCursorCenters = 0x10082,
	kItemRecords = 0xe584,		// The part of a record that objects use starts at 16
	kInventory = 0x1373c,		// Address of an item and its flags
	kInventorySize = 50, kActionSize = 42, kItemRecordSize = 32
};

// Graphics in FMEM.PAK, by position
enum {
	kGraphicsBase = 0x293f0,
	kLargeIcons = 0x2bbce - kGraphicsBase,
	kSmallIcons = 0x2c7b4 - kGraphicsBase,
	kBubbleShapes = 0x2d420 - kGraphicsBase,
	kCursorShapes = 0x2d960 - kGraphicsBase,
	kDialogPanel = 0x2b970 - kGraphicsBase,
	kKeypadPicture = 0x2ea50 - kGraphicsBase,
	kFaces = 0x2e58a - kGraphicsBase,
	kDigits = 0x2ed58 - kGraphicsBase
};

// Fields of an action record
enum {
	kActionDirection = 8, kActionX = 10, kActionY = 12, kActionStart = 14, kActionEnd = 18, kActionUpdate = 22,
	kActionPathX = 26, kActionPathY = 30, kActionScript = 34, kActionDepth = 38, kActionEndDepth = 40
};

// Numbers of general texts
enum {
	kTextInsert = 11, kTextEat = 13, kTextThrow = 15, kTextCombine = 17, kTextUse = 18, kTextTalk = 22,
	kTextCopyright = 30, kTextCannotTake = 42, kTextCannotTakeHero = 43, kTextEmpty = 44, kTextSentence = 45,
	kTextInto = 46, kTextCannotDo = 48, kTextAt = 49, kTextTo = 50, kTextCannotJump = 52, kTextTooFar = 53,
	kTextCannotInsert = 54, kTextNoUse = 55, kTextNoReply = 59, kTextAttack = 61, kTextAttackWhat = 62,
	kTextWith = 63, kTextCannotUse = 65, kTextNothingToTake = 73, kTextScroll = 74, kTextCannotEat = 82, kTextInvisible = 90, kTextEaten = 93
};

// Routines of the original, by address. Some run every frame while a mode is active
enum {
	kIconTake = 0x7d32, kModeTake = 0x7d46, kModeTakeWalk = 0x7dca, kTakeDone = 0x7e12,
	kIconOptions = 0x7f0e,
	kIconInsert = 0x7f50, kInsertItem = 0x7f66, kModeInsert = 0x8058,
	kIconPush = 0x814a, kModePush = 0x815e,
	kIconEat = 0x8192, kEatItem = 0x819e,
	kIconWear = 0x8214, kModeWear = 0x8228,
	kIconThrow = 0x8252, kThrowItem = 0x8268, kModeThrow = 0x82bc,
	kIconCombine = 0x833e, kCombineItem = 0x8354, kModeCombine = 0x83b6,
	kIconLook = 0x84f2, kModeLook = 0x8506,
	kIconUse = 0x853a, kUseItem = 0x855c, kModeUse = 0x85ac, kModeOperate = 0x8680, kModeOperateWalk = 0x86f8,
	kIconOpen = 0x871a, kModeOpen = 0x872e, kModeOpenWalk = 0x8776,
	kIconJump = 0x8798, kModeJump = 0x87ac,
	kIconAttack = 0x8b3c, kModeAttack = 0x8b74, kAttackItem = 0x8bda,
	kIconTalk = 0x9486, kModeTalk = 0x94a4, kTalkWalk = 0x95a6, kTalkTurn = 0x95e8,
	kIconInventory = 0x9baa, kInventoryItem = 0x9d6c, kScrollItems = 0x9d00,
	kIconInfo = 0x9e96, kIconDisk = 0x9ed8, kIconCopyright = 0xa7c2, kIconSceneInfo = 0xa7ce,
	// Updates of the hero during actions
	kKeypad = 0xb40e,
	kActionTurn = 0x88de, kActionBegin = 0x88f2, kActionWalk = 0x89a8, kActionFinish = 0x8a14
};

enum { kCursorNormal = 1, kCursorYes = 2, kCursorNo = 3, kLineLocked = 32767, kRunDistance = 80 };

// The faces of a dialog
enum {
	kFaceSize = 48, kFaceBytes = kFaceSize / 8 * kFaceSize * 5, kMouthShapes = 6,
	kFaceFrameSize = 80, kFaceFrameTop = 8, kFaceTop = 24,
	kHeroFrameLeft = 16, kSpeakerFrameLeft = 224
};

void Target::clear() {
	x = y = width = height = 0;
	look = name = -1;
	key = operate = action = 0;
	flags = 0;
	obj = nullptr;
}

Interface::Interface(UniverseEngine *vm) : _vm(vm), _hover(-1), _highlighted(-1), _panelVisible(false), _fullPanel(false), _cursorHidden(false), _screenOpen(false),
	_brightness(2), _brightnessStep(2), _cursor(kCursorNormal), _cursorOnPanel(false), _itemFar(false), _chooseRoutine(0), _quietWhenEmpty(false), _buttonsLocked(false), _facesHidden(false), _heroOnRight(false) {
	memset(_panelColors, 0, sizeof(_panelColors));
	memset(_savedCanvas, 0, sizeof(_savedCanvas));
}

bool Interface::load() {
	enum { kCopperBase = 0x400, kPanelColors = 0x3816 - kCopperBase, kPictureSize = kPanelWidth / 8 * kPanelHeight * 5 };
	_menu = loadPackedFile("MENU.DAT");
	_graphics = loadPackedFile("FMEM.PAK");
	_icons = loadPackedFile("ICONS1.PAK");
	_hand = loadPackedFile("HAND.SPR");
	const ByteArray copper = loadPackedFile("COPPER.PRG");
	if (_menu.size() < kPictureSize || _graphics.size() < kCursorShapes || _icons.empty() || copper.size() < kPanelColors + 32 * 4)
		return false;
	_cursors = unpackRNC(_graphics, kCursorShapes);
	_faces = unpackRNC(_graphics, kFaces);
	if (_faces.size() < kMouthShapes * kFaceBytes + kFaceFrameSize / 8 * kFaceFrameSize)
		return false;

	for (int i = 0; i < 32; ++i)
		_panelColors[i] = READ_BE_UINT16(&copper[kPanelColors + i * 4]);

	_panel.resize(kPanelWidth * kPanelHeight);
	unpackPlanes(_menu, 0, kPanelWidth, kPanelHeight, 0, 0);
	for (int i = 0; i < kInventorySize; ++i)
		removeItem(i);
	return true;
}

bool Interface::loadDos(DosGraphics &graphics) {
	if (!graphics.loadPictures("MENU_BD.MCB", _dosPanels) || !graphics.loadPictures("ICONS.MCB", _dosButtons)
			|| !graphics.loadPictures("ICONS1.MCB", _dosItems) || !graphics.loadPictures("MOUSE.MCV", _dosCursors)
			|| !graphics.loadPictures("WINDOW.MCV", _dosWindow) || !graphics.loadPictures("STATIC.MCV", _dosStatic))
		return false;
	_dosFaceFrame = graphics.archive().read("TALKMSK.BIN");
	_panel.resize(kPanelWidth * kPanelHeight);
	memset(&_panel[0], 0, _panel.size());
	if (_dosFaceFrame.size() < kFaceFrameSize * kFaceFrameSize || !graphics.loadPicture("MONY.LBM", &_panel[0]))
		return false;
	for (int i = 0; i < kInventorySize; ++i)
		removeItem(i);
	return true;
}

// Graphics

void Interface::drawPicture(const Common::Array<Frame> &pictures, uint num, int left, int top) {
	if (num >= pictures.size())
		return;
	const Bitmap panel(&_panel[0], kPanelWidth, kPanelHeight);
	const Frame &picture = pictures[num];
	for (int y = 0; y < picture.height; ++y) {
		for (int x = 0; x < picture.width; ++x)
			panel.plot(left + x, top + y, picture.pixels[y * picture.width + x]);
	}
}

byte Interface::panelColorNum(byte color) const {
	if (!_vm->isDOS())
		return color;
	return color == kPulsingColor ? (byte)kTransparent : DosGraphics::panelColor(color);
}

/** Draw a picture of five bit planes on the panel */
void Interface::unpackPlanes(const ByteArray &data, uint32 pos, int width, int height, int left, int top) {
	const Bitmap panel(&_panel[0], kPanelWidth, kPanelHeight);
	const uint planeSize = width / 8 * height;
	if (pos + planeSize * 5 > data.size())
		return;
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			byte color = 0;
			for (int p = 0; p < 5; ++p)
				color |= ((data[pos + p * planeSize + y * (width / 8) + (x >> 3)] >> (7 - (x & 7))) & 1) << p;
			panel.plot(left + x, top + y, color);
		}
	}
}

void Interface::drawButtons(uint32 icons) {
	enum { kFirstSmall = 11, kLargeSize = 40 * 32 / 8 * 5, kSmallSize = 24 * 24 / 8 * 5 };
	if (_vm->isDOS()) {
		const int kFirstDosSmall = 7;
		for (; (int16)_vm->readWord(icons) >= 0; icons += 6) {
			const int num = _vm->readWord(icons + 4);
			drawPicture(_dosButtons, num < kFirstSmall ? num : num - kFirstSmall + kFirstDosSmall, _vm->readWord(icons), _vm->readWord(icons + 2));
		}
		return;
	}

	const ByteArray large = unpackRNC(_graphics, kLargeIcons), small = unpackRNC(_graphics, kSmallIcons);
	for (; (int16)_vm->readWord(icons) >= 0; icons += 6) {
		const int x = _vm->readWord(icons), y = _vm->readWord(icons + 2), num = _vm->readWord(icons + 4);
		if (num < kFirstSmall)
			unpackPlanes(large, num * kLargeSize, 40, 32, x, y);
		else
			unpackPlanes(small, (num - kFirstSmall) * kSmallSize, 24, 24, x, y);
	}
}

void Interface::clearPanel() {
	_buttonsLocked = false;
	_highlighted = -1;
	_vm->setVarLong(kVarMode, 0);
	if (_vm->isDOS())
		drawPicture(_dosPanels, 0, 0, kPanelTop);
	else
		unpackPlanes(_graphics, 0, kPanelWidth, 48, 0, kPanelTop);
	setCursor(kCursorNormal);
}

void Interface::outline(int num, byte color) {
	if (num < 0 || num >= (int)_buttons.size())
		return;
	const Bitmap panel(&_panel[0], kPanelWidth, kPanelHeight);
	const Common::Rect &r = _buttons[num].area;
	color = panelColorNum(color);
	for (int x = r.left; x <= r.right; ++x) {
		panel.plot(x, r.top, color);
		panel.plot(x, r.bottom, color);
	}
	for (int y = r.top; y <= r.bottom; ++y) {
		panel.plot(r.left, y, color);
		panel.plot(r.right, y, color);
	}
}

void Interface::showLine(const Common::String &line) {
	const int delay = _vm->getVar(kVarLineDelay) - 1;
	_vm->setVar(kVarLineDelay, delay);
	if (delay >= 0)
		return;
	_vm->setVar(kVarLineDelay, 0);
	if (line == _lastLine)
		return;
	_lastLine = line;

	const Bitmap panel(&_panel[0], kPanelWidth, kPanelHeight);
	const Common::Rect area(8, 180, 312, 188);
	panel.fill(area, 0);
	_vm->_text.print(panel, (const byte *)line.c_str(), area, 36 * 8, panelColorNum(1));
}

void Interface::updateHover() {
	// The frame around the icon pulses
	_brightness += _brightnessStep;
	if (_brightness >= 14 || _brightness <= 2) {
		_brightness = CLIP(_brightness, 2, 14);
		_brightnessStep = -_brightnessStep;
	}
	_panelColors[kPulsingColor] = _brightness * 0x111;

	_hover = -1;
	const Common::Point mouse = _vm->mouse();
	for (uint i = 0; i < _buttons.size() && _hover < 0; ++i) {
		if (_buttons[i].area.contains(mouse))
			_hover = i;
	}
	if (_hover != _highlighted)
		outline(_highlighted, 1);
	_highlighted = _hover;
	outline(_hover, kPulsingColor);
}

void Interface::setCursor(int num) {
	_cursor = num;
	_vm->setVar(kVarCursorTimer, 0);
	refreshCursor(true);
}

void Interface::resetCursor() {
	_vm->setVarLong(kVarMode, 0);
	setCursor(kCursorNormal);
}

/** Show for a moment whether an action worked */
void Interface::flashCursor(int num) {
	_vm->setVarByte(kVarPanelMode, 0);
	_vm->setVarLong(kVarMode, 0);
	setCursor(num);
	_vm->setVar(kVarCursorTimer, 30);
}

/** The colors of the cursor depend on the part of the screen it is on */
void Interface::refreshCursor(bool force) {
	const bool hidden = _vm->getVarByte(kVarCursorHidden) != 0 || _vm->isDark();
	if (hidden != _cursorHidden) {
		_cursorHidden = hidden;
		CursorMan.showMouse(!hidden);
	}
	const bool onPanel = _panelVisible && (_fullPanel || _vm->mouse().y >= kPanelTop);
	if (force || onPanel != _cursorOnPanel)
		updateCursorShape(onPanel);
}

/** Large sprites are two hardware sprites, whose colors are combined */
static int spriteColor(const byte *line, int x) {
	int color = 0;
	for (int plane = 0; plane < 4; ++plane)
		color |= ((READ_BE_UINT16(line + (plane >> 1) * 64 + (plane & 1) * 2) >> (15 - x)) & 1) << plane;
	return color;
}

void Interface::updateCursorShape(bool onPanel) {
	enum { kSize = 16, kHandData = 14, kHandCursors = 4, kSpriteSize = 64 };
	_cursorOnPanel = onPanel;
	if (_vm->isDOS()) {
		if (_cursor < 0 || _cursor >= (int)_dosCursors.size())
			return;
		const Frame &frame = _dosCursors[_cursor];
		const Graphics::PixelFormat &dosFormat = _vm->screenFormat();
		const uint32 key = dosFormat.RGBToColor(255, 0, 255);
		Common::Array<uint16> cursor(frame.pixels.size());
		for (uint i = 0; i < cursor.size(); ++i)
			cursor[i] = frame.pixels[i] == kTransparent ? key : _vm->_dosGraphics.paletteColor(frame.pixels[i]);
		CursorMan.replaceCursor(cursor.begin(), frame.width, frame.height, _vm->readWord(kCursorCenters + _cursor * 4), _vm->readWord(kCursorCenters + _cursor * 4 + 2), key, &dosFormat);
		CursorMan.showMouse(!_cursorHidden);
		return;
	}

	const ByteArray &data = _cursor < kHandCursors ? _hand : _cursors;
	const uint first = _cursor < kHandCursors ? kHandData + _cursor * 2 * kSpriteSize : (_cursor - kHandCursors) * 2 * kSpriteSize;
	if (data.size() < first + 2 * kSpriteSize)
		return;

	const Graphics::PixelFormat &format = _vm->screenFormat();
	uint16 pixels[kSize * kSize];
	const uint16 transparent = format.RGBToColor(255, 0, 255);
	for (int y = 0; y < kSize; ++y) {
		for (int x = 0; x < kSize; ++x) {
			const int color = spriteColor(&data[first + y * 4], x);
			if (!color)
				pixels[y * kSize + x] = transparent;
			else if (onPanel)
				pixels[y * kSize + x] = panelColor(16 + color);
			else
				pixels[y * kSize + x] = _vm->_palette.get(0, 16 + color);
		}
	}

	const uint32 center = kCursorCenters + _cursor * 4;
	CursorMan.replaceCursor(pixels, kSize, kSize, _vm->readWord(center), _vm->readWord(center + 2), transparent, &format);
	CursorMan.showMouse(!_cursorHidden);
}

uint32 Interface::panelColor(byte color) const {
	if (_vm->isDOS() && color != kTransparent)
		return _vm->_dosGraphics.paletteColor(color);
	const uint16 value = _panelColors[color & 31];	// The pulsing color is the last one
	return _vm->screenFormat().RGBToColor(((value >> 8) & 15) * 17, ((value >> 4) & 15) * 17, (value & 15) * 17);
}

/** Shows how long Boris stays invisible */
void Interface::drawCounter(Graphics::ManagedSurface &screen) const {
	enum { kSize = 16, kSpriteSize = 64, kLeft = 284, kTop = 32 };
	const int time = _vm->getVar(kVarInvisible) & 0xff;
	if (time && _vm->isDOS()) {
		const uint kFirstDigit = 53;
		for (int digit = 0; digit < 2 && kFirstDigit + 10 <= _dosCursors.size(); ++digit) {
			const Frame &frame = _dosCursors[kFirstDigit + MIN((time >> (digit ? 0 : 4)) & 15, 9)];
			for (uint i = 0; i < frame.pixels.size(); ++i) {
				if (frame.pixels[i] != kTransparent)
					screen.setPixel(kLeft + digit * kSize + i % frame.width, kTop + i / frame.width, _vm->_dosGraphics.paletteColor(frame.pixels[i]));
			}
		}
		return;
	}
	if (!time || _graphics.size() < kDigits + 10 * 2 * kSpriteSize)
		return;
	for (int digit = 0; digit < 2; ++digit) {
		const uint first = kDigits + MIN((time >> (digit ? 0 : 4)) & 15, 9) * 2 * kSpriteSize;
		for (int y = 0; y < kSize; ++y) {
			for (int x = 0; x < kSize; ++x) {
				const int color = spriteColor(&_graphics[first + y * 4], x);
				if (color)
					screen.setPixel(kLeft + digit * kSize + x, kTop + y, _vm->_palette.get(kTop + y, 16 + color));
			}
		}
	}
}

void Interface::drawPanel(Graphics::ManagedSurface &screen) const {
	if (!_panelVisible)
		return;
	for (int y = _fullPanel ? 0 : kPanelTop; y < kPanelHeight; ++y) {
		for (int x = 0; x < kPanelWidth; ++x)
			screen.setPixel(x, y, panelColor(_panel[y * kPanelWidth + x]));
	}
}

// Panels

void Interface::loadButtons(uint32 icons, uint32 actions, uint32 areas) {
	clearPanel();
	drawButtons(icons);
	_buttons.clear();
	const int count = _vm->readWord(actions);
	for (int i = 0; i < count; ++i) {
		const uint32 action = actions + 2 + i * 6, area = areas + i * 8;
		Button button;
		button.area = Common::Rect(_vm->readWord(area), _vm->readWord(area + 2),
			_vm->readWord(area) + _vm->readWord(area + 4), _vm->readWord(area + 2) + _vm->readWord(area + 6));
		button.routine = _vm->readLong(action);
		button.text = _vm->readWord(action + 4);
		_buttons.push_back(button);
	}
}

void Interface::openPanel() {
	_vm->_walker.stop();
	loadButtons(kMainIcons, kMainActions, kMainAreas);
	_vm->setVarByte(kVarPanelOpen, 0xff);
	_panelVisible = true;
	_fullPanel = false;
	_lastLine = "\n";
	_vm->clearInput();
	refreshCursor(true);
}

void Interface::openScreen(uint32 icons, uint32 actions, uint32 areas) {
	openPanel();
	loadButtons(icons, actions, areas);
	_vm->setVar(kVarLineDelay, 0);
	_vm->setVarByte(kVarInputBlocked, 0);
	_fullPanel = _screenOpen = true;
	refreshCursor(true);
}

void Interface::clearScreen() {
	panel().fill(Common::Rect(32, 16, 160, 128), 0);
	panel().fill(Common::Rect(200, 24, 288, 88), 0);
}

void Interface::lockSentence(int verb, int preposition, int cursor) {
	_sentence = _vm->_text.capitals(verb) + _vm->_text.capitals(preposition);
	showSentence();
	setCursor(cursor);
	_buttonsLocked = true;
	_vm->clearInput();
}

void Interface::closePanel() {
	if (_screenOpen) {
		_vm->setVarLong(kVarMode, 0);
		clearScreen();
		resetCursor();
		_screenOpen = false;
	}
	if (_vm->getVarByte(kVarPanelMode))
		resetCursor();
	_vm->setVarByte(kVarPanelMode, 0);
	_vm->_walker.stand(_vm->_objects.hero());

	outline(_highlighted, 1);
	_highlighted = -1;
	_vm->setVarByte(kVarPanelOpen, 0);
	_panelVisible = _fullPanel = false;
	_vm->setVar(kVarLineDelay, 0);
	_vm->setVar(kVarFirstItem, 0);
	if (_vm->getVarByte(kVarPanelTalk)) {
		_vm->setVarByte(kVarPanelTalk, 0);
		resetCursor();
	}
	_lastLine = "\n";
	refreshCursor(false);

	const uint32 routine = _vm->getVarLong(kVarPanelClosed);
	_vm->setVarLong(kVarPanelClosed, 0);
	if (routine)
		_vm->callRoutine(routine, &_vm->_objects.hero());
}

/** Show the inventory. The routine runs when the player clicks on an item */
bool Interface::chooseItem(uint32 routine) {
	enum { kPerPage = 11, kIconSize = 24 * 24 / 8 * 5, kSpacing = 26, kLeft = 4, kTop = 192, kSize = 23 };
	int count = 0;
	for (int i = 0; i < kInventorySize; ++i) {
		if (nthItem(i) >= 0)
			++count;
	}
	int first = _vm->getVar(kVarFirstItem);
	if (count <= first)
		first = MAX(first - kPerPage, 0);
	_vm->setVar(kVarFirstItem, first);

	if (!count) {
		if (!_quietWhenEmpty) {
			_vm->setVarByte(kVarPanelMode, 0xff);
			showLine(Common::String((const char *)skipPrefix(_vm->_text.get(kTextEmpty))));
			_vm->setVar(kVarLineDelay, 50);
		}
		_quietWhenEmpty = false;
		return false;
	}
	_quietWhenEmpty = false;
	_chooseRoutine = routine;

	clearPanel();
	_buttons.clear();
	const bool scrolls = count > kPerPage;
	for (int i = 0; i <= kPerPage; ++i) {
		const int slot = nthItem(first + i);
		const bool isScroll = scrolls && (i == kPerPage || slot < 0);
		if (slot < 0 && !isScroll)
			break;

		const int x = kLeft + i * kSpacing;
		Button button;
		button.area = Common::Rect(x, kTop, x + kSize, kTop + kSize);
		button.routine = isScroll ? (uint32)kScrollItems : routine;
		button.text = isScroll ? (int)kTextScroll : itemName(slot);
		_buttons.push_back(button);
		if (_vm->isDOS())
			drawPicture(_dosItems, isScroll ? 0 : itemIcon(slot), x, kTop);
		else
			unpackPlanes(_icons, (isScroll ? 0 : itemIcon(slot)) * kIconSize, 24, 24, x, kTop);
		if (isScroll)
			break;
	}
	_vm->clearInput();
	return true;
}

void Interface::scrollItems() {
	enum { kPerPage = 11, kMiddle = 202 };
	int count = 0;
	while (nthItem(count) >= 0)
		++count;
	const int first = _vm->getVar(kVarFirstItem);
	int next = first + (_vm->mouse().y > kMiddle ? kPerPage : -kPerPage);
	if (next >= count)
		return;
	next = MAX(next, 0);
	if (next == first)
		return;

	const int cursor = _cursor;
	const uint32 mode = _vm->getVarLong(kVarMode);
	_vm->setVar(kVarFirstItem, next);
	const bool locked = _buttonsLocked;
	chooseItem(_chooseRoutine);
	_buttonsLocked = locked;
	_vm->setVarLong(kVarMode, mode);
	setCursor(cursor);
}

/** A picture and a description of an item, above the inventory */
void Interface::showItem() {
	enum { kIconSize = 24 * 24 / 8 * 5, kPictureX = 216, kPictureY = 36, kLinesPerPage = 10 };
	const int slot = chosenItem();
	if (slot < 0)
		return;
	const int icon = itemIcon(slot);
	const Bitmap panel(&_panel[0], kPanelWidth, kPanelHeight);
	const Common::Rect area(40, 24, 160, 128);
	_fullPanel = true;
	refreshCursor(false);

	panel.fill(Common::Rect(200, 24, 288, 88), 0);
	const uint pos = icon * kIconSize;
	for (int y = 1; y < 23 && pos + kIconSize <= _icons.size(); ++y) {
		for (int x = 1; x < 23; ++x) {
			byte color = 0;
			for (int p = 0; p < 5; ++p)
				color |= ((_icons[pos + p * 72 + y * 3 + (x >> 3)] >> (7 - (x & 7))) & 1) << p;
			const int left = kPictureX + x * 2, top = kPictureY + (y - 1) * 2;
			panel.fill(Common::Rect(left, top, left + 2, top + 2), color);
		}
	}

	if (_vm->isDOS() && icon < (int)_dosItems.size()) {
		const Frame &frame = _dosItems[icon];
		for (int y = 1; y < frame.height - 1; ++y) {
			for (int x = 1; x < frame.width - 1; ++x) {
				const int left = kPictureX + x * 2, top = kPictureY + (y - 1) * 2;
				panel.fill(Common::Rect(left, top, left + 2, top + 2), frame.pixels[y * frame.width + x]);
			}
		}
	}

	const byte *text = _vm->_text.itemDescription(icon);
	while (text) {
		panel.fill(area, 0);
		text = _vm->_text.print(panel, text, area, 13 * 8, panelColorNum(1), kLinesPerPage);
		if (text && !_vm->waitForClick())
			break;
	}
	_vm->setVar(kVarLineDelay, 0);
}

void Interface::reset() {
	_target.clear();
	_highlighted = _hover = -1;
	_itemFar = _buttonsLocked = false;
	_panelVisible = _fullPanel = false;
	_sentence.clear();
	_lastLine = "\n";
	_vm->setVarByte(kVarPanelMode, 0);
	_vm->setVarByte(kVarPanelTalk, 0);
	_vm->setVarByte(kVarPanelOpen, 0);
	_vm->setVar(kVarLineDelay, 0);
	_vm->setVar(kVarFirstItem, 0);
	setCursor(kCursorNormal);
}

void Interface::update() {
	const int timer = _vm->getVar(kVarCursorTimer);
	if (timer > 0) {
		_vm->setVar(kVarCursorTimer, timer - 1);
		if (timer == 1)
			setCursor(kCursorNormal);
	}

	if (_vm->getVarLong(kVarMode)) {
		if (_vm->_terminal.isMode(_vm->getVarLong(kVarMode))) {
			_vm->_terminal.update();
			return;
		}
		// The mouse may have moved since the last frame
		if (_vm->getVarByte(kVarPanelOpen))
			updateHover();
		run(_vm->getVarLong(kVarMode));
	}

	if (_vm->getVarByte(kVarPanelOpen)) {
		updateHover();
		if (_hover >= 0) {
			const Button button = _buttons[_hover];
			showLine(button.text == kTextScroll ? Common::String() : Common::String((const char *)skipPrefix(_vm->_text.get(button.text))));
			if (_vm->clicked() && !_buttonsLocked) {
				_vm->setVarLong(kVarIcon, button.routine);
				run(button.routine);
			}
		}
		if (_vm->getVarByte(kVarPanelOpen) && !_vm->getVarByte(kVarInputBlocked) && _vm->rightClicked())
			closePanel();
	} else if (!_vm->getVarByte(kVarInputBlocked) && _vm->rightClicked()) {
		// Scenes also have modes. These cannot be stopped
		if (_vm->getVarLong(kVarMode) >= kSceneBase)
			return;
		if (_vm->getVarLong(kVarMode))
			resetCursor();
		else
			openPanel();
	}
}

const byte *Interface::skipPrefix(const byte *text) {
	return TextManager::hasPrefix(text) ? text + 4 : text;
}

// Items

int Interface::nthItem(int num) const {
	for (int i = 0; i < kInventorySize; ++i) {
		if (!(_vm->readWord(kInventory + i * 8) & 0x8000) && num-- == 0)
			return i;
	}
	return -1;
}

int Interface::chosenItem() const {
	return _hover < 0 ? -1 : nthItem(_hover + _vm->getVar(kVarFirstItem));
}

uint32 Interface::itemAddress(int slot) const {
	return _vm->readLong(kInventory + slot * 8);
}

int Interface::itemName(int slot) const {
	return _vm->readWord(itemAddress(slot) + 10);
}

int Interface::itemIcon(int slot) const {
	return _vm->readWord(itemAddress(slot) + 12);
}

void Interface::addItem(uint32 item, uint32 flags) {
	for (int i = 0; i < kInventorySize; ++i) {
		const uint32 slot = kInventory + i * 8;
		if (_vm->readWord(slot) & 0x8000) {
			_vm->writeLong(slot, item);
			_vm->writeLong(slot + 4, flags);
			return;
		}
	}
	warning("The inventory is full");
}

void Interface::removeItem(int slot) {
	_vm->writeLong(kInventory + slot * 8, 0xffff0000);
}

void Interface::dropItem(uint32 item) {
	for (int i = 0; i < kInventorySize; ++i) {
		if (itemAddress(i) == item) {
			removeItem(i);
			return;
		}
	}
}

void Interface::removeUsedItem() {
	const uint32 slot = _vm->getVarLong(kVarUsedItem);
	if (slot >= kInventory && slot < kInventory + kInventorySize * 8)
		removeItem((slot - kInventory) / 8);
}

void Interface::replaceItem(uint32 item, uint32 newItem) {
	for (int i = 0; i < kInventorySize; ++i) {
		if (itemAddress(i) != item)
			continue;
		_vm->writeLong(kInventory + i * 8, newItem);
		_vm->writeLong(kInventory + i * 8 + 4, _vm->readLong(newItem - 4));
		return;
	}
}

bool Interface::hasItem(uint32 item) const {
	for (int i = 0; i < kInventorySize; ++i) {
		if (itemAddress(i) == item)
			return true;
	}
	return false;
}

/** Whether the used item belongs to the target */
bool Interface::fits(int bit) const {
	const uint32 slot = _vm->getVarLong(kVarUsedItem);
	return ((_vm->readLong(slot + 4) >> bit) & 1) && _target.can(bit)
		&& (int16)_vm->readWord(_vm->readLong(slot) + 14) == _target.key;
}

/** Use the item under the cursor as the target. Returns false if there is none */
bool Interface::targetItem() {
	const int slot = chosenItem();
	if (slot < 0 || (_hover < (int)_buttons.size() && _buttons[_hover].routine == kScrollItems)
			|| (uint32)(kInventory + slot * 8) == _vm->getVarLong(kVarUsedItem))
		return false;
	_target.clear();
	_target.name = itemName(slot);
	_target.key = (int16)_vm->readWord(itemAddress(slot) + 14);
	_target.action = (int16)_vm->readWord(itemAddress(slot) + 8);
	_target.flags = _vm->readLong(kInventory + slot * 8 + 4);
	return true;
}

void Interface::combine(int first, int second) {
	const int icons[2] = { itemIcon(first), itemIcon(second) };
	for (uint32 entry = kCombinations; (int16)_vm->readWord(entry) >= 0; entry += 8) {
		const int a = _vm->readWord(entry), b = _vm->readWord(entry + 2);
		if (!((a == icons[0] && b == icons[1]) || (a == icons[1] && b == icons[0])))
			continue;

		const uint32 record = kItemRecords + _vm->readWord(entry + 4) * kItemRecordSize;
		removeItem(first);
		_vm->writeLong(kInventory + second * 8, record + 16);
		_vm->writeLong(kInventory + second * 8 + 4, _vm->readLong(record + 12));
		_vm->setFlag((int16)_vm->readWord(entry + 6));
		flashCursor(kCursorYes);
		_vm->setVar(kVarLineDelay, 0);
		chooseItem(kInventoryItem);
		return;
	}
	refuse(kTextCannotDo);
}

// Actions

void Interface::startMode(int cursor, uint32 routine) {
	closePanel();
	setCursor(cursor);
	_vm->setVarLong(kVarMode, routine);
}

void Interface::refuse(int text) {
	flashCursor(kCursorNo);
	showText(text);
}

/** An item cannot be used on the target */
void Interface::fail(int text) {
	_vm->waitFrames(20);
	_vm->setVarByte(kVarInputBlocked, 0);
	closePanel();
	refuse(text);
}

/** The player has chosen an item and now needs a target */
void Interface::startSentence(int verb, int preposition, uint32 routine) {
	const int slot = chosenItem();
	if (slot < 0)
		return;
	_vm->setVarLong(kVarUsedItem, kInventory + slot * 8);
	_sentence = _vm->_text.capitals(verb) + _vm->_text.capitals(itemName(slot)) + _vm->_text.capitals(preposition);
	showSentence();
	_vm->setVarLong(kVarMode, routine);
	_buttonsLocked = true;
	_vm->clearInput();
}

void Interface::showSentence() {
	_vm->setVar(kVarLineDelay, 0);
	showLine(_sentence);
	_vm->setVar(kVarLineDelay, kLineLocked);
}

void Interface::finishSentence() {
	_sentence += _vm->_text.capitals(_target.name);
	showSentence();
	_vm->setVarLong(kVarMode, 0);
}

/** Walk to the mouse, and run if it is far */
void Interface::walkToTarget(uint32 routine) {
	_vm->_walker.walkTo(_vm->mouse(), true);
	const int distance = Walker::distance(Common::Point(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY)), _vm->_walker.goal());
	if (distance >= kRunDistance)
		_vm->_walker.run();
	_vm->setVarLong(kVarMode, routine);
	_vm->setVarByte(kVarOnWaypoints, 0xff);
}

void Interface::takeTarget() {
	Object *obj = _target.obj;
	if (obj) {
		const uint32 item = obj->getLong(12);
		if (item >= kItemRecords + 16 && item < kSceneBase)
			_vm->writeWord(item - 16 + 6, 0xffff);	// It is not in any scene now
		addItem(item, obj->getLong(22));
		obj->reset();
	}

	// Go on while there is more to take
	for (int i = 1; i < ObjectManager::kObjectCount; ++i) {
		const Object *other = _vm->_objects.get(i);
		if (other->active() && (other->getLong(22) >> kCanTake) & 1) {
			startMode(4, kModeTake);
			return;
		}
	}
	resetCursor();
}

void Interface::run(uint32 address) {
	const bool clicked = _vm->clicked();

	switch (address) {
	// Icons
	case kIconTake:
		startMode(4, kModeTake);
		break;
	case kIconOptions:
		loadButtons(kOptionIcons, kOptionActions, kOptionAreas);
		break;
	case kIconInfo:
		loadButtons(kInfoIcons, kInfoActions, kInfoAreas);
		break;
	case kIconPush:
		startMode(6, kModePush);
		break;
	case kIconWear:
		startMode(11, kModeWear);
		break;
	case kIconLook:
		startMode(13, kModeLook);
		break;
	case kIconOpen:
		startMode(10, kModeOpen);
		break;
	case kIconJump:
		startMode(15, kModeJump);
		break;
	case kIconTalk:
		setCursor(14);
		_vm->setVarLong(kVarMode, kModeTalk);
		_vm->setVarByte(kVarPanelTalk, 0xff);
		_vm->clearInput();
		break;
	case kIconInventory:
		chooseItem(kInventoryItem);
		break;
	case kIconEat:
		chooseItem(kEatItem);
		break;
	case kIconInsert:
	case kIconThrow:
	case kIconCombine:
		_vm->setVarByte(kVarPanelMode, 0xff);
		if (chooseItem(address == kIconInsert ? kInsertItem : address == kIconThrow ? kThrowItem : kCombineItem))
			setCursor(address == kIconInsert ? 5 : address == kIconThrow ? 7 : 9);
		break;
	case kIconUse:
		_quietWhenEmpty = true;
		_vm->setVarByte(kVarPanelMode, 0xff);
		chooseItem(kUseItem);
		setCursor(11);
		_vm->setVarLong(kVarMode, kModeOperate);
		_vm->clearInput();
		break;
	case kIconAttack:
		clearPanel();
		_buttons.clear();
		_vm->setVarLong(kVarMode, kModeAttack);
		setCursor(16);
		_vm->setVarByte(kVarPanelMode, 0xff);
		_sentence = _vm->_text.capitals(kTextAttackWhat);
		showLine(_sentence);
		_itemFar = false;
		_vm->clearInput();
		break;
	case kIconDisk:
		_vm->openMainMenuDialog();
		_vm->clearInput();
		break;
	case kIconCopyright:
		showText(kTextCopyright);
		break;
	case kIconSceneInfo:
		showText(_vm->getVar(kVarSceneText));
		break;

	// Items
	case kScrollItems:
		scrollItems();
		break;
	case kInventoryItem:
		showItem();
		break;
	case kInsertItem:
		startSentence(kTextInsert, kTextInto, kModeInsert);
		break;
	case kThrowItem:
		startSentence(kTextThrow, kTextAt, kModeThrow);
		break;
	case kCombineItem:
		startSentence(kTextCombine, kTextWith, kModeCombine);
		break;
	case kUseItem:
		startSentence(kTextUse, kTextWith, kModeUse);
		break;
	case kEatItem: {
		const int slot = chosenItem();
		if (slot < 0)
			break;
		_sentence = _vm->_text.capitals(kTextEat) + _vm->_text.capitals(itemName(slot));
		showSentence();
		_vm->waitFrames(20);
		const bool edible = (_vm->readLong(kInventory + slot * 8 + 4) >> kCanEat) & 1;
		if (edible)
			removeItem(slot);
		flashCursor(edible ? kCursorYes : kCursorNo);
		closePanel();
		showText(edible ? kTextEaten : kTextCannotEat);
		break;
	}
	case kAttackItem: {
		const int slot = chosenItem();
		if (slot < 0)
			break;
		_vm->setVarLong(kVarUsedItem, kInventory + slot * 8);
		_sentence += _vm->_text.capitals(itemName(slot));
		showSentence();
		_vm->waitFrames(20);
		if (_itemFar || !fits(kCanAttack)) {
			fail(kTextNoUse);
			break;
		}
		_vm->setVarLong(kVarMode, 0);
		flashCursor(kCursorYes);
		_vm->waitFrames(20);
		runAction(_target.action);
		closePanel();
		break;
	}

	// Modes
	case kModeTake:
		if (!clicked)
			break;
		if (!findTarget(_vm->mouse()) || !_target.obj) {
			refuse(kTextNothingToTake);
			startMode(4, kModeTake);
		} else if (!_target.can(kCanTake)) {
			refuse(_target.obj == &_vm->_objects.hero() ? kTextCannotTakeHero : kTextCannotTake);
			startMode(4, kModeTake);
		} else {
			walkToTarget(kModeTakeWalk);
		}
		break;
	case kModeTakeWalk:
		if (_vm->_walker.busy())
			break;
		if (!_vm->_walker.arrived()) {
			_vm->setVarByte(kVarOnWaypoints, 0);
			resetCursor();
			break;
		}
		_vm->setVarByte(kVarOnWaypoints, 0);
		_vm->_objects.hero().setLong(Object::kScript, _vm->readLong(kPickUpScripts + ((_vm->getVar(kVarDirection) >> 1) & 12)));
		_vm->_objects.hero().setLong(Object::kScriptTimer, 0);
		flashCursor(kCursorYes);
		_vm->setVarLong(kVarDelayedCall, kTakeDone);
		_vm->setVar(kVarDelay, 13);
		break;
	case kModeInsert:
	case kModeThrow:
	case kModeUse:
		if (!clicked)
			break;
		if (_hover >= 0 && _buttons[_hover].routine == kScrollItems) {
			scrollItems();
			break;
		}
		if (_vm->mouse().y >= kIconsTop ? (address == kModeThrow || !targetItem()) : !findTarget(_vm->mouse()))
			break;
		finishSentence();
		if (address == kModeInsert && fits(kCanInsert)) {
			flashCursor(kCursorYes);
			_vm->waitFrames(20);
			runAction(_target.action);
			closePanel();
		} else if (address == kModeThrow && !fits(kCanTake) && fits(kCanThrow)) {
			flashCursor(kCursorYes);
			_vm->waitFrames(20);
			runAction(_target.action);
			_vm->setVarLong(kVarThrownItem, _vm->getVarLong(kVarUsedItem));
			closePanel();
		} else if (address == kModeUse && fits(kCanUse)) {
			flashCursor(kCursorYes);
			closePanel();
			runAction(_target.action);
		} else {
			fail(address == kModeInsert ? kTextCannotInsert : address == kModeThrow ? kTextNoUse : kTextCannotUse);
		}
		break;
	case kModeCombine: {
		if (!clicked || _hover < 0)
			break;
		if (_buttons[_hover].routine == kScrollItems) {
			scrollItems();
			break;
		}
		const int second = chosenItem();
		if (!targetItem())
			break;
		finishSentence();
		combine((_vm->getVarLong(kVarUsedItem) - kInventory) / 8, second);
		break;
	}
	case kModePush:
	case kModeWear:
		if (!clicked || !findTarget(_vm->mouse()))
			break;
		if (!_target.can(address == kModePush ? kCanPush : kCanWear)) {
			refuse(kTextCannotDo);
			break;
		}
		flashCursor(kCursorYes);
		runAction(_target.action);
		break;
	case kModeLook:
		if (!clicked || !findTarget(_vm->mouse()))
			break;
		if (_target.can(kCanLook)) {
			_vm->waitFrames(20);
			flashCursor(kCursorYes);
			runAction(_target.action);
		} else {
			showText(_target.look);
		}
		break;
	case kModeOperate: {
		if (!clicked || _vm->mouse().y >= kIconsTop || !findTarget(_vm->mouse()))
			break;
		if (!_target.can(kCanOperate) && _target.operate < 0) {
			fail(kTextCannotUse);
			break;
		}
		const uint32 record = _vm->getVarLong(kVarActions) + _target.action * kActionSize;
		const bool walks = _target.action >= 0 && _vm->readLong(record + kActionX) != 0xffffffff;
		// Actions that lead the hero to a place do not need this
		closePanel();
		if (walks)
			_vm->setVarLong(kVarMode, kModeOperateWalk);
		else
			walkToTarget(kModeOperateWalk);
		break;
	}
	case kModeOperateWalk:
		if (_vm->_walker.busy())
			break;
		_vm->setVarByte(kVarOnWaypoints, 0);
		if (!_target.can(kCanOperate)) {
			fail(kTextCannotUse);
			break;
		}
		flashCursor(kCursorYes);
		runAction(_target.action);
		break;
	case kModeOpen:
		if (!clicked || !findTarget(_vm->mouse()))
			break;
		if (_target.can(kCanOpen))
			walkToTarget(kModeOpenWalk);
		else
			refuse(kTextCannotDo);
		break;
	case kModeOpenWalk:
		if (_vm->_walker.busy())
			break;
		_vm->setVarByte(kVarOnWaypoints, 0);
		flashCursor(kCursorYes);
		runAction(_target.action);
		break;
	case kModeJump:
		if (_vm->getVarByte(kVarInputBlocked) || !clicked || !findTarget(_vm->mouse()))
			break;
		if (!_target.can(kCanJump)) {
			refuse(kTextCannotJump);
			break;
		}
		flashCursor(kCursorYes);
		if (!runAction(_target.action)) {
			refuse(kTextTooFar);
			resetCursor();
		}
		break;
	case kModeTalk:
		if (!clicked || _vm->mouse().y >= kIconsTop || !findTarget(_vm->mouse()))
			break;
		if (_target.can(kCanTalk) && _vm->getVar(kVarInvisible)) {
			closePanel();
			refuse(kTextInvisible);
			break;
		}
		if (_target.can(kCanTalk)) {
			startTalking();
			break;
		}
		closePanel();
		refuse(kTextNoReply);
		break;
	case kModeAttack:
		if (!clicked || _vm->mouse().y >= kIconsTop || !findTarget(_vm->mouse()))
			break;
		_itemFar = !_target.can(kCanAttack);
		_sentence = _vm->_text.capitals(kTextAttack) + _vm->_text.capitals(_target.name) + _vm->_text.capitals(kTextWith);
		showSentence();
		_vm->waitFrames(20);
		_vm->setVarByte(kVarPanelMode, 0xff);
		_vm->setVar(kVarLineDelay, 0);
		if (chooseItem(kAttackItem))
			showSentence();
		setCursor(16);
		break;
	default:
		if (address)
			_vm->callRoutine(address, &_vm->_objects.hero());
		break;
	}
}

/** Find out what is at a position. The nearest object is preferred */
bool Interface::findTarget(const Common::Point &pos) {
	Object *found[ObjectManager::kObjectCount];
	int depths[ObjectManager::kObjectCount], count = 0;
	for (int i = 0; i < ObjectManager::kObjectCount; ++i) {
		Object *obj = _vm->_objects.get(i);
		const uint32 area = obj->getLong(12);
		if (!obj->active() || !(obj->get(Object::kFlags) & 1) || !area || !_vm->validAddress(area, 16))
			continue;
		const int left = obj->get(Object::kX) + (int16)_vm->readWord(area), top = obj->get(Object::kY) + (int16)_vm->readWord(area + 4);
		const int width = (int16)_vm->readWord(area + 2), height = (int16)_vm->readWord(area + 6);
		if (pos.x < left || pos.x >= left + width || pos.y < top || pos.y >= top + height)
			continue;
		found[count] = obj;
		depths[count++] = obj->get(Object::kDepth) ? obj->get(Object::kDepth) : top + height;
	}

	// Objects can be at the same depth. The way of sorting decides which one is taken then,
	// so this is the one of the original
	for (int pass = 0; pass < count; ++pass) {
		for (int i = 0; i + 1 < count; ++i) {
			if (depths[i] <= depths[i + 1]) {
				SWAP(depths[i], depths[i + 1]);
				SWAP(found[i], found[i + 1]);
			}
		}
	}
	if (count) {
		Object *obj = found[0];
		const uint32 area = obj->getLong(12);
		_target.x = obj->get(Object::kX) + (int16)_vm->readWord(area);
		_target.y = obj->get(Object::kY) + (int16)_vm->readWord(area + 4);
		_target.width = (int16)_vm->readWord(area + 2);
		_target.height = (int16)_vm->readWord(area + 6);
		_target.look = _vm->readWord(area + 8);
		_target.name = _vm->readWord(area + 10);
		_target.operate = (int16)_vm->readWord(area + 12);
		_target.key = (int16)_vm->readWord(area + 14);
		_target.action = obj->get(60);
		_target.flags = obj->getLong(22);
		_target.obj = obj;
		return true;
	}

	for (uint32 area = _vm->getVarLong(kVarHotspots); area && (int16)_vm->readWord(area) >= 0; area += 22) {
		const int left = _vm->readWord(area), top = (int16)_vm->readWord(area + 2);
		const int width = (int16)_vm->readWord(area + 4), height = (int16)_vm->readWord(area + 6);
		if (pos.x < left || pos.x >= left + width || pos.y < top || pos.y >= top + height)
			continue;
		_target.x = left;
		_target.y = top;
		_target.width = width;
		_target.height = height;
		_target.look = _vm->readWord(area + 8);
		_target.name = _vm->readWord(area + 10);
		_target.operate = (int16)_vm->readWord(area + 12);
		_target.key = (int16)_vm->readWord(area + 14);
		_target.action = (int16)_vm->readWord(area + 16);
		_target.flags = _vm->readLong(area + 18);
		_target.obj = nullptr;
		return true;
	}
	return false;
}

/** Negative addresses in action records are offsets into the table for scenes */
uint32 Interface::actionRoutine(uint32 address) const {
	if (!(address & 0x80000000))
		return address;
	const int offset = -(int16)(address & 0xffff);
	return offset <= 1 ? 0 : _vm->readLong(kApi + offset);
}

/** Start an action of the scene. Returns false if the hero is at the wrong place */
bool Interface::runAction(int num) {
	uint32 record;
	if (num == -1)
		return true;
	if (num < 0)
		record = kGeneralActions + (-num - 1) * kActionSize;
	else
		record = _vm->getVarLong(kVarActions) + num * kActionSize;
	if ((num >= 0 && !_vm->getVarLong(kVarActions)) || !_vm->validAddress(record, kActionSize)) {
		warning("Scene %d has no action %d", _vm->sceneNum(), num);
		return true;
	}

	const int areaX = (int16)_vm->readWord(record), areaY = (int16)_vm->readWord(record + 2);
	const int x = _vm->getVar(kVarHeroScreenX) - areaX, y = _vm->getVar(kVarHeroScreenY) - areaY;
	if (areaX >= 0 && (x < 0 || x >= (int16)_vm->readWord(record + 4) || y < 0 || y >= (int16)_vm->readWord(record + 6))) {
		_vm->setVarByte(kVarInputBlocked, 0);
		return false;
	}

	Object &hero = _vm->_objects.hero();
	_vm->setVarByte(kVarInputBlocked, 0xff);
	_vm->setVarLong(kVarAction, record);
	_vm->setVar(kVarActionDirection, (int16)_vm->readWord(record + kActionDirection));
	if (_vm->getVarByte(kVarActionActive))
		_vm->restoreHeroUpdate();
	_vm->setVarByte(kVarActionActive, 0xff);
	_vm->setVarLong(kVarSavedUpdate, hero.getLong(Object::kUpdate));
	hero.setLong(Object::kUpdate, kActionTurn);

	const uint32 start = actionRoutine(_vm->readLong(record + kActionStart));
	if (start)
		_vm->callRoutine(start, &hero);
	return true;
}

/** Actions decide if the size of the hero depends on his position */
void Interface::setActionDepth(int flags) {
	_vm->setVar(kVarScaleDepth, (flags & 1) ? _vm->getVar(kVarHeroDepth) : -1);
}

bool Interface::call(uint32 address) {
	Object &hero = _vm->_objects.hero();
	const uint32 record = _vm->getVarLong(kVarAction);

	switch (address) {
	case kTakeDone:
		takeTarget();
		return true;

	case kKeypad:	// Actions with a code use other fields for it
		enterCode(_vm->readLong(record + kActionEnd), (int16)_vm->readWord(record + kActionY));
		return true;

	case kActionTurn: {
		if (_vm->readLong(record + kActionX) != 0xffffffff) {
			int x = (int16)_vm->readWord(record + kActionX), y = (int16)_vm->readWord(record + kActionY);
			if (x < 0)
				x = _vm->getVar(kVarHeroScreenX);
			if (y < 0)
				y = _vm->getVar(kVarHeroScreenY);
			_vm->_walker.walkTo(Common::Point(x, y));
			hero.setLong(Object::kUpdate, kActionWalk);
			return true;
		}
	}
	// fall through
	case kActionBegin: {
		const int direction = _vm->getVar(kVarActionDirection);
		if (direction >= 0 && !_vm->_walker.turnTo(hero, direction * 4))
			return true;
		const uint32 update = actionRoutine(_vm->readLong(record + kActionUpdate));
		if (update)
			hero.setLong(Object::kUpdate, update);
		_vm->setVarLong(kVarHeroPathX + 4, _vm->readLong(record + kActionPathX));
		_vm->setVarLong(kVarHeroPathX, 0);
		_vm->setVarLong(kVarHeroPathY + 4, _vm->readLong(record + kActionPathY));
		_vm->setVarLong(kVarHeroPathY, 0);
		hero.setLong(Object::kScript, _vm->readLong(record + kActionScript));
		hero.setLong(Object::kScriptTimer, 0);
		setActionDepth(_vm->readWord(record + kActionDepth));
		return true;
	}

	case kActionWalk:
		_vm->_walker.updateRoute(hero);
		if (_vm->_walker.busy())
			return true;
		if (_vm->_walker.arrived()) {
			hero.setLong(Object::kUpdate, kActionBegin);
		} else {
			debugC(1, kDebugScript, "The hero cannot reach the place of the action");
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->restoreHeroUpdate();
		}
		return true;

	case kTalkWalk:
		_vm->_walker.updateRoute(hero);
		if (_vm->_walker.busy())
			return true;
		if (_vm->_walker.arrived()) {
			hero.setLong(Object::kUpdate, kTalkTurn);
		} else {
			_vm->setVarByte(kVarInputBlocked, 0);
			_vm->restoreHeroUpdate();
		}
		return true;

	case kTalkTurn: {
		const uint32 entry = dialogEntry(_vm->getVar(kVarDialog));
		if (entry && !_vm->_walker.turnTo(hero, _vm->readWord(entry + 6)))
			return true;
		_vm->restoreHeroUpdate();
		talk(_vm->getVar(kVarDialog));
		return true;
	}

	case kActionFinish: {
		if (_vm->getVarLong(kVarHeroPathX + 4) || _vm->getVarLong(kVarHeroPathY + 4) || hero.getLong(Object::kScript))
			return true;
		_vm->restoreHeroUpdate();
		_vm->setVarByte(kVarInputBlocked, 0);
		// The place of the action may have started waypoints, which would keep the next ones from starting
		_vm->setVarByte(kVarOnWaypoints, 0);
		setActionDepth(_vm->readWord(record + kActionEndDepth));
		const uint32 end = actionRoutine(_vm->readLong(record + kActionEnd));
		if (end)
			_vm->callRoutine(end, &hero);
		return true;
	}

	default:
		return false;
	}
}

// Text on screen

/**
 * The hero is updated before the objects are drawn. What he starts then waits for the player,
 * so the rest of the picture has to be there. The original shows its last frame again.
 */
class WholePicture {
private:
	UniverseEngine *_vm;
	ByteArray _canvas;

public:
	WholePicture(UniverseEngine *vm) : _vm(vm) {
		if (!_vm->_objects.isUpdating())
			return;
		_canvas = ByteArray(_vm->_canvas, sizeof(_vm->_canvas));
		_vm->_objects.drawAll();
	}

	~WholePicture() {
		if (!_canvas.empty())
			memcpy(_vm->_canvas, &_canvas[0], _canvas.size());
	}
};

/** Texts either have a fixed position or go above the target */
Interface::TextBox Interface::placeText(int num, bool speech) const {
	TextBox box;
	box.text = _vm->_text.get(num);
	box.x = box.text[0];
	box.y = box.text[1];
	box.width = MAX<int>(box.text[2], 1);
	box.height = box.text[3];
	if (box.height >= 0x80) {
		const int length = strlen((const char *)box.text + 4) + 1;
		box.height = (length + box.width - 1) / box.width * 8;
	}
	if (!speech) {
		box.width += 2;
		box.height += 16;
	}

	if (box.y >= 0x80) {
		box.x = 1;
		if (_target.x >= 0)
			box.x = MAX((_target.x >> 3) - MAX(box.width - (_target.width >> 3), 0) / 2, 1);
		if (box.x + box.width >= 39)
			box.x = 39 - box.width;
		const int y = _target.y - box.height;
		box.y = y < 0 ? 1 : MAX((y >> 3) - 1, 1);
	}
	return box;
}

/** Show a text on a darker part of the screen until the player clicks */
void Interface::showText(int num, int frames, byte color) {
	if ((num & 0xffff) == 0xffff)
		return;
	const WholePicture whole(_vm);
	const TextBox box = placeText(num, false);
	const Bitmap canvas(_vm->_canvas, kScreenWidth, kScreenHeight);
	const Common::Rect area(box.x * 8, box.y * 8, (box.x + box.width) * 8, box.y * 8 + box.height);

	memcpy(_savedCanvas, _vm->_canvas, sizeof(_savedCanvas));
	canvas.darken(area);
	_vm->_text.print(canvas, box.text, Common::Rect(area.left + 8, area.top + 8, area.right + 8, area.bottom + 8), (box.width - 2) * 8, color);
	if (frames < 0)
		_vm->waitForClick();
	else
		_vm->waitFrames(frames);
	memcpy(_vm->_canvas, _savedCanvas, sizeof(_savedCanvas));
}

/** Show a speech bubble above the hero */
void Interface::heroSay(int num) {
	if ((num & 0xffff) == 0xffff)
		return;
	const Object &hero = _vm->_objects.hero();
	_target.x = hero.get(Object::kX);
	_target.y = hero.get(Object::kY);
	_target.width = 32;
	_target.height = 48;
	speak(num, true);
}

void Interface::voiceSay(int num, const Common::Point &pos) {
	_target.x = pos.x;
	_target.y = pos.y;
	_target.width = 32;
	_target.height = 48;
	speak(num, false);
}

void Interface::speak(int num, bool tail) {
	enum { kFramesPerChar = 10 };
	const WholePicture whole(_vm);
	memcpy(_savedCanvas, _vm->_canvas, sizeof(_savedCanvas));
	const byte *text = drawSpeech(num, tail);
	_vm->waitForClick(strlen((const char *)text) * kFramesPerChar);
	memcpy(_vm->_canvas, _savedCanvas, sizeof(_savedCanvas));
}

/** Draw a speech bubble for the target. Returns the text */
const byte *Interface::drawSpeech(int num, bool tail) {
	const byte kBubbleColor = _vm->isDOS() ? 6 : 25;	// Both versions have the same one in the shapes
	const TextBox box = placeText(num, true);
	const Bitmap canvas(_vm->_canvas, kScreenWidth, kScreenHeight);
	const Common::Rect area(box.x * 8, box.y * 8, (box.x + box.width) * 8, box.y * 8 + box.height);
	canvas.fill(area, kBubbleColor);

	// Corners and sides, clockwise from the top left
	drawShape(0, area.left - 8, area.top - 8);
	drawShape(2, area.right, area.top - 8);
	drawShape(4, area.right, area.bottom);
	drawShape(6, area.left - 8, area.bottom);
	for (int x = area.left; x < area.right; x += 8) {
		drawShape(1, x, area.top - 8);
		drawShape(5, x, area.bottom);
	}
	for (int y = area.top; y < area.bottom; y += 8) {
		drawShape(3, area.right, y);
		drawShape(7, area.left - 8, y);
	}

	// The tail points to the hero
	if (tail) {
		const int heroX = (_target.x + _target.width / 2) >> 5, center = (box.x + box.width / 2) >> 2;
		int shape = 0, tailX = 0;
		if (center == heroX) {
			shape = 2;
			tailX = (box.width - 2) / 2;
		} else if (center < heroX) {
			shape = 4;
			tailX = box.width - 2;
		}
		int tailY = area.top - 15;
		if (_target.height >= 0 && box.y < _target.y) {
			shape += 6;
			tailY = area.bottom + 7;
		}
		const uint16 shapes = _vm->readWord(kTailShapes + shape);
		drawShape(shapes >> 8, area.left + tailX * 8, tailY);
		drawShape(shapes & 0xff, area.left + tailX * 8 + 8, tailY);
	}

	_vm->_text.print(canvas, box.text, area, box.width * 8, 0);
	return box.text;
}

/** Draw a part of a speech bubble: five bit planes and a mask */
void Interface::drawShape(int num, int left, int top) {
	if (_vm->isDOS()) {
		if (num < (int)_dosWindow.size())
			_vm->_dosGraphics.drawOver(_vm->_canvas, _dosWindow[num], left, top);
		return;
	}
	const uint pos = kBubbleShapes + num * 48;
	if (pos + 48 > _graphics.size())
		return;
	const Bitmap canvas(_vm->_canvas, kScreenWidth, kScreenHeight);
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 8; ++x) {
			if (!(_graphics[pos + 40 + y] & (0x80 >> x)))
				continue;
			byte color = 0;
			for (int p = 0; p < 5; ++p)
				color |= ((_graphics[pos + p * 8 + y] >> (7 - x)) & 1) << p;
			canvas.plot(left + x, top + y, color);
		}
	}
}

// Dialogs. Each is a list of lines that Boris can say, with the answers and the number of the next dialog

/** Scenes may have a place where Boris has to stand for a dialog */
uint32 Interface::dialogEntry(int num) const {
	const uint32 dialogs = _vm->_scene.headerLong(0x62);
	if (!dialogs || !_vm->validAddress(dialogs - 4, 4))
		return 0;
	for (uint32 entry = _vm->readLong(dialogs - 4); _vm->validAddress(entry, 10) && (int16)_vm->readWord(entry) >= 0; entry += 10) {
		if (_vm->readWord(entry) == num)
			return entry;
	}
	return 0;
}

/** The player wants to talk to the target */
void Interface::startTalking() {
	enum { kTalkDistance = 64 };
	const Common::Point hero(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY));
	const Common::Point feet(_target.x + _target.width / 2, _target.y + _target.height - 2);
	if (!_target.can(kCanTalkFar) && Walker::distance(hero, feet) > kTalkDistance)
		return;

	resetCursor();
	_sentence = _vm->_text.capitals(kTextTalk) + _vm->_text.capitals(kTextTo) + _vm->_text.capitals(_target.name);
	showSentence();
	_vm->waitFrames(20);

	const int num = _target.action < 0 ? 1 : _target.action;
	const uint32 entry = dialogEntry(num);
	if (!entry) {
		talk(num);
		return;
	}
	closePanel();
	const int action = (int16)_vm->readWord(entry + 8);
	if (action >= 0) {
		runAction(action);
		return;
	}
	_vm->setVar(kVarDialog, num);
	_vm->setVarByte(kVarInputBlocked, 0xff);
	_vm->_walker.walkTo(Common::Point(_vm->readWord(entry + 2), _vm->readWord(entry + 4)));
	_vm->setVarLong(kVarSavedUpdate, _vm->_objects.hero().getLong(Object::kUpdate));
	_vm->_objects.hero().setLong(Object::kUpdate, kTalkWalk);
}

/** Darken the round area behind a face */
void Interface::drawFaceFrame(int left) {
	if (_facesHidden)
		return;
	if (_vm->isDOS()) {
		for (int y = 0; y < kFaceFrameSize; ++y) {
			for (int x = 0; x < kFaceFrameSize; ++x) {
				if (_dosFaceFrame[y * kFaceFrameSize + x] == 1)
					_vm->_canvas[(kFaceFrameTop + y) * kScreenWidth + left + x] |= 32;
			}
		}
		return;
	}
	const byte *mask = &_faces[kMouthShapes * kFaceBytes];
	for (int y = 0; y < kFaceFrameSize; ++y) {
		for (int x = 0; x < kFaceFrameSize; ++x) {
			if (mask[y * (kFaceFrameSize / 8) + (x >> 3)] & (0x80 >> (x & 7)))
				_vm->_canvas[(kFaceFrameTop + y) * kScreenWidth + left + x] |= 32;
		}
	}
}

void Interface::drawFace(int shape) {
	if (_facesHidden)
		return;
	const int left = (_heroOnRight ? kSpeakerFrameLeft : kHeroFrameLeft) + 16;
	if (_vm->isDOS()) {
		const uint kFirstFace = 28;
		if (kFirstFace + shape < _dosWindow.size())
			_vm->_dosGraphics.drawOver(_vm->_canvas, _dosWindow[kFirstFace + shape], left, kFaceTop, _heroOnRight);
		return;
	}
	const byte *data = &_faces[shape * kFaceBytes];
	const Bitmap canvas(_vm->_canvas, kScreenWidth, kScreenHeight);
	for (int y = 0; y < kFaceSize; ++y) {
		for (int x = 0; x < kFaceSize; ++x) {
			byte color = 0;
			for (int p = 0; p < 5; ++p)
				color |= ((data[p * (kFaceBytes / 5) + y * (kFaceSize / 8) + (x >> 3)] >> (7 - (x & 7))) & 1) << p;
			// The fifth plane selects the half-bright copies here
			if (color)
				canvas.plot(left + (_heroOnRight ? kFaceSize - 1 - x : x), kFaceTop + y, (color & 15) | 16 | ((color & 16) << 1));
		}
	}
}

/** The others are normal sprites */
void Interface::drawSpeaker(uint32 frames, int shape) {
	if (_vm->isDOS()) {
		_vm->_dosGraphics.drawFrameOver(_vm->_canvas, _vm->readWord(frames + shape * 2), kSpeakerFrameLeft + 16, kFaceTop);
		return;
	}
	const Frame *frame = _vm->_sprites.get(_vm->readWord(frames + shape * 2));
	if (!frame)
		return;
	const Bitmap canvas(_vm->_canvas, kScreenWidth, kScreenHeight);
	for (int y = 0; y < frame->height; ++y) {
		for (int x = 0; x < frame->width; ++x) {
			const byte color = frame->pixels[y * frame->width + x];
			if (color != kTransparent)
				canvas.plot(kSpeakerFrameLeft + 16 + x, kFaceTop + y, color);
		}
	}
}

/** Move the mouth of Boris, or of the speaker if there is one, to a text. Returns true if the player clicked */
bool Interface::moveMouth(const byte *text, uint32 speaker, int &words) {
	const int letterFrames = speaker ? 8 : 6, left = (speaker || _heroOnRight ? kSpeakerFrameLeft : kHeroFrameLeft) + 16;
	enum { kSpaceFrames = 4 };
	const Bitmap canvas(_vm->_canvas, kScreenWidth, kScreenHeight);
	byte behind[kFaceSize * kFaceSize];
	for (int y = 0; y < kFaceSize; ++y)
		memcpy(behind + y * kFaceSize, _vm->_canvas + (kFaceTop + y) * kScreenWidth + left, kFaceSize);

	bool clicked = false;
	words = 0;
	int last = -1;
	for (text = skipPrefix(text); !clicked; ++text) {
		int shape = 0;
		switch (*text & 0x5f) {
		case 'A':
			shape = 1;
			break;
		case 'E':
			shape = 2;
			break;
		case 'I':
			shape = 3;
			break;
		case 'O':
		case 'U':
			shape = 4;
			break;
		case '.' & 0x5f:
		case '?' & 0x5f:
		case '!' & 0x5f:
			shape = 5;
			break;
		default:
			break;
		}
		if (shape != last) {
			for (int y = 0; y < kFaceSize; ++y)
				memcpy(_vm->_canvas + (kFaceTop + y) * kScreenWidth + left, behind + y * kFaceSize, kFaceSize);
			if (speaker)
				drawSpeaker(speaker, shape);
			else
				drawFace(shape);
			last = shape;
		}
		if (!*text)
			break;
		if (*text == ' ')
			++words;
		clicked = _vm->waitForClick(letterFrames + (*text == ' ' ? (int)kSpaceFrames : 0));
	}
	return clicked;
}

/** Let the player choose one of up to four lines. Returns its address, or 0 */
uint32 Interface::chooseLine(uint32 list) {
	enum { kLines = 4, kLineHeight = 11, kLineWidth = 37 * 8, kChoiceColor = 19, kLineSize = 12 };
	uint32 lines[kLines];
	int count = 0;
	if (_vm->isDOS())
		drawPicture(_dosPanels, 1, 0, kPanelTop);
	else
		unpackPlanes(unpackRNC(_graphics, kDialogPanel), 0, kPanelWidth, 48, 0, kPanelTop);
	const Bitmap panel(&_panel[0], kPanelWidth, kPanelHeight);
	_buttons.clear();
	_highlighted = -1;

	for (int i = 0; i < kLines && (int16)_vm->readWord(list + i * kLineSize) >= 0; ++i) {
		const uint32 line = list + i * kLineSize;
		if (!_vm->testFlag((int16)_vm->readWord(line + 8)))
			continue;
		const int top = kPanelTop + (_vm->isDOS() ? 6 : 4) + count * kLineHeight;	// The frames are lower there
		const Common::Rect area(8, top, 8 + kLineWidth, top + 8);
		const byte *text = skipPrefix(_vm->_text.get(_vm->readWord(line) | TextManager::kSceneText));
		if (_vm->_text.print(panel, text, area, kLineWidth, panelColorNum(kChoiceColor), 0))
			_vm->_text.print(panel, (const byte *)"...", Common::Rect(area.right - 2, top, area.right + 14, top + 8), 16, panelColorNum(kChoiceColor));

		Button button;
		button.area = Common::Rect(6, top - 1, 6 + 309, top + 8);
		button.routine = 0;
		button.text = -1;
		_buttons.push_back(button);
		lines[count++] = line;
	}
	if (count < 2)
		return count ? lines[0] : 0;

	while (!_vm->interrupted()) {
		const bool clicked = _vm->waitForClick(1);
		const int previous = _highlighted;
		updateHover();
		if (previous >= 0 && previous != _hover)
			outline(previous, 0);
		if (clicked && _hover >= 0)
			return lines[_hover];
	}
	return 0;
}

void Interface::setSpeaker(const Common::Point &pos, int width, int height) {
	_target.clear();
	_target.x = pos.x;
	_target.y = pos.y;
	_target.width = width;
	_target.height = height;
}

void Interface::talk(int num, bool faces, bool heroOnRight) {
	const uint32 dialogs = _vm->_scene.headerLong(0x62);
	enum { kDialogSize = 8, kEnd = 0xffff, kFramesPerWord = 10, kExtraFrames = 100, kFramesPerChar = 4 };
	const Target target = _target;
	const WholePicture whole(_vm);
	const ByteArray picture(_vm->_canvas, sizeof(_vm->_canvas));
	int action = -1;

	_facesHidden = !faces;
	_heroOnRight = heroOnRight;
	resetCursor();
	_vm->setVarByte(kVarInputBlocked, 0xff);
	_vm->setVarByte(kVarPanelOpen, 0xff);
	_panelVisible = true;
	_fullPanel = false;
	refreshCursor(true);

	drawFaceFrame(heroOnRight ? kSpeakerFrameLeft : kHeroFrameLeft);
	ByteArray stage;	// The picture without speech
	bool hasSpeaker = false;
	while (!_vm->interrupted() && dialogs && _vm->validAddress(dialogs + num * kDialogSize, kDialogSize)) {
		const uint32 list = _vm->readLong(dialogs + num * kDialogSize), speaker = _vm->readLong(dialogs + num * kDialogSize + 4);
		if (stage.empty() || (speaker && !hasSpeaker)) {
			if (speaker)
				drawFaceFrame(kSpeakerFrameLeft);
			hasSpeaker = speaker != 0;
			stage = ByteArray(_vm->_canvas, sizeof(_vm->_canvas));
		}
		drawFace(0);
		if (speaker)
			drawSpeaker(speaker, 0);

		if (!list || !_vm->validAddress(list, 2))
			break;
		const uint32 line = chooseLine(list);
		if (!line)
			break;

		// Boris is at one side, the bubble below him
		_target.clear();
		_target.x = faces && !heroOnRight ? 16 : 200;
		_target.y = 128;
		_target.width = 80;
		_target.height = -1;
		int words = 0;
		memcpy(_vm->_canvas, &stage[0], stage.size());
		if (speaker)
			drawSpeaker(speaker, 0);
		const byte *text = drawSpeech(_vm->readWord(line) | TextManager::kSceneText);
		if (!moveMouth(text, 0, words))
			_vm->waitForClick(words * kFramesPerWord + kExtraFrames);
		_vm->setFlag((int16)_vm->readWord(line + 10));

		uint32 answer = _vm->readLong(line + 4);
		for (; !(answer & 0x80000000) && _vm->validAddress(answer, 2) && (int16)_vm->readWord(answer) >= 0 && !_vm->interrupted(); answer += 2) {
			if (speaker)
				_target.x = 200;
			else
				_target = target;
			memcpy(_vm->_canvas, &stage[0], stage.size());
			drawFace(0);
			text = drawSpeech(_vm->readWord(answer) | TextManager::kSceneText, faces);
			if (speaker)
				moveMouth(text, speaker, words);
			else
				_vm->waitForClick((strlen((const char *)text) + 1) * kFramesPerChar);
		}
		memcpy(_vm->_canvas, &stage[0], stage.size());

		const uint16 next = _vm->readWord(line + 2);
		if (next & 0x8000) {
			action = next == kEnd ? -1 : next & 0x7fff;
			break;
		}
		num = next;
	}

	memcpy(_vm->_canvas, &picture[0], picture.size());
	_buttons.clear();
	_facesHidden = _heroOnRight = false;
	_target = target;
	closePanel();
	_vm->setVarByte(kVarInputBlocked, 0);
	if (action >= 0 && !_vm->interrupted())
		runAction(action);
}

/** Let the player enter a number at a door. The right one starts an action. The picture stands still meanwhile */
void Interface::enterCode(uint32 code, int action) {
	enum {
		kWidth = 48, kHeight = 80, kPlanes = 6, kKeySize = 16, kKeyRows = 4, kKeyColumns = 3,
		kDigits = 5, kTextWidth = 32, kPauseFrames = 40
	};
	static const char keys[] = "123456789\nx0";	// Enter and cancel are next to the 0
	static const byte errorText[] = "Error", okayText[] = "Okay";

	const ByteArray data = unpackRNC(_graphics, kKeypadPicture);
	const ByteArray picture(_vm->_canvas, sizeof(_vm->_canvas));
	const Bitmap canvas(_vm->_canvas, kScreenWidth, kScreenHeight);
	const uint planeSize = kWidth / 8 * kHeight;
	const int left = (_target.x >= 160 ? _target.x - kWidth : _target.x + _target.width) & ~15;
	const int top = CLIP(_target.y - 40, 0, 112);

	resetCursor();
	_vm->setVarByte(kVarPanelOpen, 0xff);
	const uint kDosKeypad = 18;
	if (_vm->isDOS() && kDosKeypad < _dosStatic.size())
		_vm->_dosGraphics.drawOver(_vm->_canvas, _dosStatic[kDosKeypad], left, top);
	for (int y = 0; y < kHeight && data.size() >= planeSize * kPlanes; ++y) {
		for (int x = 0; x < kWidth; ++x) {
			byte color = 0;
			for (int p = 0; p < kPlanes; ++p)
				color |= ((data[p * planeSize + y * (kWidth / 8) + (x >> 3)] >> (7 - (x & 7))) & 1) << p;
			canvas.plot(left + x, top + y, color);
		}
	}

	byte number[kDigits + 1] = "00000";
	const Common::Rect display(left + 8, top + 4, left + 8 + kTextWidth, top + 12);
	const byte *text = number;
	bool found = false;
	while (!_vm->interrupted()) {
		canvas.fill(display, 0);
		_vm->_text.print(canvas, text, display, kTextWidth, kTextColor);
		if (found) {
			_vm->waitFrames(kPauseFrames);
			break;
		}
		if (!_vm->waitForClick())
			break;

		const int x = _vm->mouse().x - left, y = _vm->mouse().y - top - kKeySize;
		if (x < 0 || y < 0 || x >= kKeyColumns * kKeySize || y >= kKeyRows * kKeySize)
			continue;
		const char key = keys[y / kKeySize * kKeyColumns + x / kKeySize];
		if (key == 'x')
			break;
		if (key != '\n') {
			memmove(number, number + 1, kDigits - 1);
			number[kDigits - 1] = key;
			text = number;
			continue;
		}

		uint32 entered = 0;
		for (int i = 0; i < kDigits; ++i)
			entered = (entered << 4) | (number[i] - '0');
		found = entered == code;
		text = found ? okayText : errorText;
		memset(number, '0', kDigits);
	}

	memcpy(_vm->_canvas, &picture[0], picture.size());
	_vm->setVarByte(kVarPanelOpen, 0);
	_vm->setVarByte(kVarInputBlocked, 0);
	_vm->restoreHeroUpdate();
	if (found && !_vm->interrupted())
		runAction(action);
}

} // End of namespace Universe
