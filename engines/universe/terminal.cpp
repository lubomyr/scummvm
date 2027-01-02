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
#include "common/textconsole.h"
#include "universe/terminal.h"
#include "universe/universe.h"

namespace Universe {

enum {
	kOpenWithOptions = 0xa7da,
	kOpenPlain = 0xa7e8,
	kTerminalMode = 0xa84a,
	kTerminalPicture = 0x2df6e - 0x293f0	// In FMEM.PAK
};

Terminal::Terminal(UniverseEngine *vm) : _vm(vm), _open(false), _hasOptions(false), _page(0), _pos(0), _x(0), _y(0),
	_color(24), _delay(0), _speed(0), _rows(12), _firstRow(0), _font(TextManager::kFontNormal), _oddFrame(false), _cursorShown(false),
	_areas(0), _frame(-1) {
	memset(_pixels, 0, sizeof(_pixels));
}

bool Terminal::isMode(uint32 address) const {
	return address == kTerminalMode;
}

bool Terminal::call(uint32 address) {
	if (address != kOpenWithOptions && address != kOpenPlain)
		return false;
	open(_vm->readLong(_vm->getVarLong(kVarAction) + 18), address == kOpenWithOptions);
	_vm->_objects.hero().setLong(Object::kUpdate, _vm->getVarLong(kVarSavedUpdate));
	return true;
}

void Terminal::open(uint32 list, bool hasOptions) {
	if (_vm->isDOS() && _dosPicture.empty())
		_vm->_dosGraphics.loadPictures("SMALLMON.MCV", _dosPicture);
	const ByteArray picture = _vm->isDOS() ? ByteArray() : unpackRNC(loadPackedFile("FMEM.PAK"), kTerminalPicture);
	for (uint i = 0; i < sizeof(_pixels) && picture.size() >= sizeof(_pixels) / 8 * 6; ++i) {
		_pixels[i] = 0;
		for (int p = 0; p < 6; ++p)
			_pixels[i] |= ((picture[p * (sizeof(_pixels) / 8) + (i >> 3)] >> (7 - (i & 7))) & 1) << p;
	}

	_open = true;
	_hasOptions = hasOptions;
	_options.clear();
	_areas = 0;
	_frame = -1;
	_page = list ? longAt(list) : 0;
	_pos = 0;
	_x = _y = 0;
	_color = 24;
	_delay = _speed = 0;
	_rows = 12;
	_firstRow = 0;
	_font = TextManager::kFontNormal;
	_vm->setVarByte(kVarPanelOpen, 0xff);
	_vm->setVarLong(kVarMode, kTerminalMode);
}

void Terminal::showPage(uint32 list) {
	_page = longAt(list);
	_pos = 0;
	_frame = -1;
}

void Terminal::close() {
	_open = false;
	_vm->setVarLong(kVarMode, 0);
	_vm->setVarByte(kVarPanelOpen, 0);
	_vm->restoreHeroUpdate();
}

byte Terminal::byteAt(uint32 pos) const {
	if (pos & 0x80000000)
		return _vm->readByte(_vm->_scene.headerLong(0x50) + pos);
	const ByteArray &data = _vm->_text.sceneData();
	return pos < data.size() ? data[pos] : 0;
}

uint32 Terminal::longAt(uint32 pos) const {
	uint32 value = 0;
	for (int i = 0; i < 4; ++i)
		value = (value << 8) | byteAt(pos + i);
	return value;
}

/** Move the text up by one line, or remove it */
void Terminal::scroll(bool clear) {
	enum { kScrollWidth = 112, kLine = 8 };
	const int top = kTextTop + _firstRow * kLine;
	for (int y = top; y < top + _rows * kLine && y < kHeight; ++y) {
		byte *row = &_pixels[y * kWidth + kTextLeft];
		if (clear || y + kLine >= kHeight)
			memset(row, 0, kScrollWidth);
		else
			memcpy(row, row + kLine * kWidth, kScrollWidth);
	}
}

void Terminal::newLine() {
	_x = 0;
	_y += 8;
	if (_y < kTextHeight)
		return;
	_y -= 8;
	scroll(false);
	for (uint i = 0; i < _options.size(); ++i)
		_options[i].y -= 8;
}

/** Special characters are commands with binary arguments */
void Terminal::control(byte code, const byte *args, uint32 argsPos) {
	switch (code) {
	case 0xff:
		_color = args[0];
		++_pos;
		break;
	case 0xfe:
		_delay = READ_BE_UINT16(args);
		_pos += 2;
		break;
	case 0xfd:
		_speed = args[0];
		++_pos;
		break;
	case 0xfc:
		_y = args[0] * 8;
		++_pos;
		break;
	case 0xfb:
		_rows = args[0];
		_firstRow = args[1];
		_pos += 2;
		break;
	case 0xfa:
		scroll(true);
		_x = _y = 0;
		break;
	case 0xf9: {
		// The numbers are at an even position
		const int pad = argsPos & 1;
		Option option;
		option.y = _y + kTop + kTextTop;
		option.page = READ_BE_UINT32(args + pad);
		option.routine = READ_BE_UINT32(args + pad + 4);
		option.argument = READ_BE_UINT32(args + pad + 8);
		_options.push_back(option);
		_pos += pad + 12;
		break;
	}
	case 0xf8:
		_font = TextManager::kFontNormal;
		break;
	case 0xf7:
		_font = TextManager::kFontAlternative;
		break;
	case 0xf6:
		_font = TextManager::kFontBold;
		break;
	case 0xf5:
		_font = TextManager::kFontAlternativeBold;
		break;
	case 0xf4:	// Areas to click on
		_areas = READ_BE_UINT32(args + (argsPos & 1));
		_pos += (argsPos & 1) + 4;
		break;
	case 0xf3:	// Sprite
		_framePos = Common::Point(args[0], args[1]);
		_frame = args[2];
		_pos += 3;
		break;
	case 0xf2:
		_vm->setVarLong(kVarDelayedCall, READ_BE_UINT32(args + (argsPos & 1)));
		_vm->setVar(kVarDelay, 0);
		_pos += (argsPos & 1) + 4;
		break;
	case 0xf1:
		_vm->setFlag((int16)READ_BE_UINT16(args));
		_pos += 2;
		break;
	case 0xf0:
		_vm->setFlag(-(int16)READ_BE_UINT16(args));
		_pos += 2;
		break;
	default:
		break;
	}
}

void Terminal::printCharacters() {
	enum { kMaxArguments = 16 };
	const Bitmap bitmap(_pixels, kWidth, kHeight);
	for (int i = 0; i <= _speed; ++i) {
		const uint32 pos = longAt(_page) + _pos;
		const byte value = byteAt(pos);
		if (!value)
			return;
		const byte c = value == 0xe1 ? 127 : value;
		// One list ends with an unknown character, where the original stops
		if (c < ' ' && c != '\n')
			return;

		if (_x >= kTextWidth) {
			if (c == ' ' || c == '\n')
				++_pos;
			newLine();
			return;
		}
		++_pos;
		if (c >= 0xaa) {
			byte args[kMaxArguments];
			for (int j = 0; j < kMaxArguments; ++j)
				args[j] = byteAt(pos + 1 + j);
			control(c, args, pos + 1);
			return;
		}
		if (c == '\n') {
			newLine();
			return;
		}
		if (c == ' ') {
			_x += 5;
			return;
		}
		_x += _vm->_text.drawChar(bitmap, _font, c, kTextLeft + _x, kTextTop + _y, _color);
	}
}

void Terminal::print() {
	if (_delay) {
		--_delay;
		return;
	}
	if (!_page)
		return;
	printCharacters();

	if (byteAt(longAt(_page) + _pos))
		return;

	// Go on with the next text. A negative number is followed by a jump
	_pos = 0;
	const uint32 next = longAt(_page + 4);
	if (!next)
		_page = 0;
	else if (next & 0x80000000)
		_page = longAt(_page + 6);
	else
		_page += 4;
}

void Terminal::click() {
	const Common::Point mouse = _vm->mouse();
	if (_hasOptions && mouse.x > kLeft + 8 && mouse.x <= kLeft + 120) {
		for (uint i = 0; i < _options.size(); ++i) {
			const Option option = _options[i];
			if (mouse.y <= option.y || mouse.y > option.y + 8)
				continue;
			_page = option.page;
			_pos = 0;
			_options.clear();
			if (option.routine)
				_vm->callRoutine(option.routine, &_vm->_objects.hero(), option.argument);
			return;
		}
	}
	const uint32 kAreaSize = 12;
	for (uint32 area = _areas; area && _vm->validAddress(area, kAreaSize) && (int16)_vm->readWord(area) >= 0; area += kAreaSize) {
		const int left = _vm->readWord(area), top = _vm->readWord(area + 2);
		if (mouse.x < left || mouse.y < top || mouse.x > left + _vm->readWord(area + 4) || mouse.y > top + _vm->readWord(area + 6))
			continue;
		_vm->callRoutine(_vm->readLong(area + 8), &_vm->_objects.hero());
		break;
	}
	_delay = 0;
}

void Terminal::update() {
	_cursorShown = !_cursorShown;
	_oddFrame = !_oddFrame;
	if (!_oddFrame)
		print();

	// Sometimes the player can only watch
	if (_vm->getVarByte(kVarOnlyWatch))
		return;
	if (_vm->rightClicked())
		close();
	else if (_vm->clicked())
		click();
	_vm->setVarByte(kVarInputBlocked, 0);
}

void Terminal::draw(byte *canvas) const {
	if (!_open)
		return;
	for (uint i = 0, left = kLeft; i < _dosPicture.size(); left += _dosPicture[i++].width)
		_vm->_dosGraphics.drawOver(canvas, _dosPicture[i], left, kTop);
	for (int y = 0; y < kHeight; ++y)
		for (int x = 0; x < kWidth; ++x) {
			if (_dosPicture.empty() || _pixels[y * kWidth + x])
				canvas[(kTop + y) * kScreenWidth + kLeft + x] = _pixels[y * kWidth + x];
		}
	if (_vm->isDOS() && _frame >= 0)
		_vm->_dosGraphics.drawFrameOver(canvas, _frame, _framePos.x, _framePos.y);
	const Frame *frame = _vm->isDOS() ? nullptr : _vm->_sprites.get(_frame);
	for (int y = 0; frame && y < frame->height; ++y) {
		for (int x = 0; x < frame->width; ++x) {
			const byte color = frame->pixels[y * frame->width + x];
			if (color != kTransparent)
				Bitmap(canvas, kScreenWidth, kScreenHeight).plot(_framePos.x + x, _framePos.y + frame->yOffset + y, color);
		}
	}
	if (_cursorShown) {
		const Bitmap screen(canvas, kScreenWidth, kScreenHeight);
		const int x = kLeft + kTextLeft + _x, y = kTop + kTextTop + _y;
		screen.fill(Common::Rect(x + 1, y, x + 6, y + 6), _color);
	}
}

} // End of namespace Universe
