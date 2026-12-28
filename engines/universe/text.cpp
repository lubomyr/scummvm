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
#include "common/str.h"
#include "common/textconsole.h"
#include "universe/text.h"

namespace Universe {

static const uint32 kFonts[] = { 0x1013a, 0x1058a, 0x109f4, 0x10e44 };
static const byte kNoText[] = { 0, 0, 0, 0, 0 };

void Bitmap::fill(const Common::Rect &area, byte color) const {
	for (int y = area.top; y < area.bottom; ++y) {
		for (int x = area.left; x < area.right; ++x)
			plot(x, y, color);
	}
}

void Bitmap::darken(const Common::Rect &area) const {
	for (int y = MAX<int>(area.top, 0); y < MIN<int>(area.bottom, height); ++y) {
		for (int x = MAX<int>(area.left, 0); x < MIN<int>(area.right, width); ++x)
			pixels[y * width + x] |= 32;
	}
}

/** Texts must stay readable even if the terminator is missing */
static void terminate(ByteArray &data) {
	for (uint i = 0; i < sizeof(kNoText); ++i)
		data.push_back(0);
}

static const byte *textAt(const ByteArray &data, uint num) {
	if ((num + 1) * 4 > data.size())
		return kNoText;
	const uint32 pos = READ_BE_UINT32(&data[num * 4]);
	return pos + sizeof(kNoText) <= data.size() ? &data[pos] : kNoText;
}

int TextManager::languageNumber(Common::Language language) {
	// In the order of the files
	static const Common::Language kOrder[kLanguages] = { Common::EN_ANY, Common::FR_FRA, Common::DE_DEU, Common::IT_ITA };
	for (int i = 0; i < kLanguages; ++i) {
		if (kOrder[i] == language)
			return i;
	}
	return 0;
}

bool TextManager::load(Common::Language language) {
	_language = languageNumber(language);
	const uint32 kGeneralLanguages = 0xf19c, kItemLanguages = 0xf1ac;
	_general = loadPackedFile("ALL.ALL");
	_items = loadPackedFile("ICONS.ALL");

	const uint32 general = _exe.dword(kGeneralLanguages + _language * 4), items = _exe.dword(kItemLanguages + _language * 4);
	if (general >= _general.size() || items >= _items.size())
		return false;
	_general.erase(_general.begin(), _general.begin() + general);
	_items.erase(_items.begin(), _items.begin() + items);
	terminate(_general);
	terminate(_items);
	return true;
}

void TextManager::loadScene(const SceneData &scene) {
	_scene.clear();
	_originalScene.clear();
	const uint32 address = scene.headerLong(0x50), sizes = scene.headerLong(0x6a);
	if (address < kSceneBase || sizes < kSceneBase)
		return;

	const ByteArray all = unpackRNC(scene._block, address - kSceneBase);
	uint32 start = 0;
	for (int i = 0; i < _language; ++i)
		start += scene.headerLong(sizes - kSceneBase + i * 4);
	const uint32 size = scene.headerLong(sizes - kSceneBase + _language * 4);
	if (!size || start > all.size() || size > all.size() - start) {
		warning("Scene has no valid texts");
		return;
	}
	_scene = ByteArray(&all[start], size);
	terminate(_scene);
	_originalScene = _scene;
}

const byte *TextManager::get(int num) const {
	return textAt((num & kSceneText) ? _scene : _general, num & 0x7fff);
}

const byte *TextManager::itemDescription(int item) const {
	return textAt(_items, item);
}

uint32 TextManager::sceneLong(uint32 offset) const {
	return offset + 4 <= _scene.size() ? READ_BE_UINT32(&_scene[offset]) : 0;
}

Common::String TextManager::capitals(int num) const {
	const uint32 kAccents = 0x115f4;
	const byte *text = get(num);
	if (*text == 0xff || (*text && *text < 32))
		text += 4;

	Common::String result;
	for (; *text; ++text) {
		byte c = *text;
		if (c >= 126)
			c = _exe.word((kAccents + c - 126) & ~1) >> (((kAccents + c - 126) & 1) ? 0 : 8);
		else if (c >= 97)
			c &= 95;
		result += (char)c;
	}
	return result + ' ';
}

/** The width follows from the lowest column used by the shape */
int TextManager::glyphWidth(int font, byte c) const {
	// Both bold fonts use the widths of the normal ones
	const uint32 glyph = kFonts[font & 2] + (c - 33) * 8;
	uint columns = 0;
	for (int y = 0; y < 8; y += 2) {
		const uint16 rows = _exe.word(glyph + y);
		columns |= (rows >> 8) | (rows & 0xff);
	}
	int empty = 0;
	while (empty < 8 && !(columns & (1 << empty)))
		++empty;
	return 9 - empty;
}

int TextManager::drawChar(const Bitmap &bitmap, int font, byte c, int x, int y, byte color) const {
	if (c < 33 || c - 33 >= kGlyphCount)
		return 0;
	const uint32 glyph = kFonts[font] + (c - 33) * 8;
	for (int row = 0; row < 8; ++row) {
		const uint16 rows = _exe.word(glyph + (row & ~1));
		const byte bits = (row & 1) ? rows & 0xff : rows >> 8;
		for (int i = 0; i < 8; ++i) {
			if (bits & (0x80 >> i))
				bitmap.plot(x + 1 + i, y + row, color);
		}
	}
	return glyphWidth(font, c);
}

static byte translate(byte c) {
	return c == 0xe1 ? 127 : c;
}

int TextManager::wordWidth(const byte *text) const {
	int width = 0;
	for (; ; ++text) {
		const byte c = translate(*text);
		if (c <= 32 || c >= 0xaa)
			return width;
		width += glyphWidth(kFontNormal, c);
	}
}

int TextManager::lineWidth(const byte *text) const {
	int width = 0;
	for (; *text; ++text) {
		const byte c = translate(*text);
		width += c > 32 ? glyphWidth(kFontNormal, c) : 5;
	}
	return width;
}

const byte *TextManager::print(const Bitmap &bitmap, const byte *text, const Common::Rect &area, int lineWidth, byte color, int linesPerPage) const {
	int font = kFontNormal, x = 0, y = 0;
	if (hasPrefix(text))
		text += 4;

	bool checkWord = true;
	for (;;) {
		bool newLine = checkWord && x + wordWidth(text) > lineWidth;
		checkWord = true;
		if (!newLine) {
			const byte c = translate(*text);
			if (!c)
				return nullptr;
			++text;
			if (c >= 0xaa) {
				font = c == 0xfe ? kFontBold : kFontNormal;
			} else if (c == 32) {
				x += 5;
			} else if (c == 9) {
				x = 56;
			} else if (c == 10) {
				newLine = true;
			} else {
				x += drawChar(bitmap, font, c, area.left + x, area.top + y, color);
				newLine = x > lineWidth;
				checkWord = false;
			}
		}

		if (newLine) {
			if (linesPerPage >= 0 && linesPerPage-- == 0)
				return *text ? text : nullptr;
			x = 0;
			y += 9;
			if (*text == ' ')
				++text;
			if (y > area.height())
				return nullptr;
			checkWord = false;
		}
	}
}

} // End of namespace Universe
