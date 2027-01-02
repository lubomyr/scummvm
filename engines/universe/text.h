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

#ifndef UNIVERSE_TEXT_H
#define UNIVERSE_TEXT_H

#include "common/language.h"
#include "common/rect.h"
#include "universe/resource.h"

namespace Universe {

class DosGraphics;

/** A picture of color numbers to draw on */
struct Bitmap {
	byte *pixels;
	int width, height;

	Bitmap(byte *data, int w, int h) : pixels(data), width(w), height(h) {}
	void plot(int x, int y, byte color) const {
		if (x >= 0 && x < width && y >= 0 && y < height)
			pixels[y * width + x] = color;
	}
	void fill(const Common::Rect &area, byte color) const;
	/** Turn the colors into their half-bright copies */
	void darken(const Common::Rect &area) const;
};

/** Texts of the game and the fonts to print them */
class TextManager {
public:
	enum Font { kFontNormal, kFontBold, kFontAlternative, kFontAlternativeBold };
	enum { kSceneText = 0x8000 };	// Set in the numbers of texts of the scene

private:
	enum { kLanguages = 4, kGlyphCount = 170, kGlyphSize = 8 };

	const Executable &_exe;
	ByteArray _general;
	ByteArray _items;
	ByteArray _scene;	// Scenes change some of these
	ByteArray _originalScene;
	ByteArray _dosGlyphs;	// All fonts, if they are not in the program
	int _language;

	byte glyphRow(int font, byte c, int row) const;
	int glyphWidth(int font, byte c) const;
	int wordWidth(const byte *text) const;

public:
	TextManager(const Executable &exe) : _exe(exe), _language(0) {}

	/** Number of a language in the files */
	static int languageNumber(Common::Language language);
	bool load(Common::Language language);
	void loadScene(const SceneData &scene);
	/** The DOS version has a file for every language, and fonts that are sprites */
	bool loadDos(DosArchive &archive, DosGraphics &graphics, Common::Language language);
	void loadDosScene(DosArchive &archive, int num);
	bool sync(Common::Serializer &s);

	/** Width of a line in pixels */
	int lineWidth(const byte *text) const;
	/** Text with its terminator, or an empty text if the number is not valid */
	const byte *get(int num) const;
	const byte *itemDescription(int item) const;
	/** Position and size of the box for a text. They precede the text itself */
	static bool hasPrefix(const byte *text) { return text[0] >= 0x80 || (text[0] && text[0] < 32); }
	/** The text in capitals and followed by a space, to build sentences */
	Common::String capitals(int num) const;

	// Access to the memory of the scene texts, by offset
	ByteArray &sceneData() { return _scene; }
	uint32 sceneLong(uint32 offset) const;

	/** Draw one character. Returns the distance to the next one */
	int drawChar(const Bitmap &bitmap, int font, byte c, int x, int y, byte color) const;
	/**
	 * Print a text into an area, wrapping lines. Returns the rest of the text
	 * if there are more lines than fit on a page, or nullptr.
	 */
	const byte *print(const Bitmap &bitmap, const byte *text, const Common::Rect &area, int lineWidth, byte color, int linesPerPage = -1) const;
};

} // End of namespace Universe

#endif
