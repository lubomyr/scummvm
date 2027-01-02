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
#include "common/memstream.h"
#include "common/textconsole.h"
#include "graphics/surface.h"
#include "image/iff.h"
#include "universe/dosgraphics.h"

namespace Universe {

bool DosArchive::open() {
	enum { kHeaderSize = 11, kEntrySize = 22, kNameSize = 13 };
	if (!_file.open("UNIVERSE.EPF") || _file.readUint32BE() != MKTAG('E', 'P', 'F', 'S'))
		return false;
	const uint32 directory = _file.readUint32LE();
	_file.readByte();
	const uint count = _file.readUint16LE();
	if ((uint64)directory + count * kEntrySize > (uint64)_file.size() || !_file.seek(directory))
		return false;

	uint32 offset = kHeaderSize;
	for (uint i = 0; i < count; ++i) {
		char name[kNameSize + 1] = { 0 };
		Entry entry;
		_file.read(name, kNameSize);
		entry.packed = _file.readByte() != 0;
		entry.packedSize = _file.readUint32LE();
		entry.size = _file.readUint32LE();
		entry.offset = offset;
		if (entry.packedSize > directory - offset)
			return false;
		offset += entry.packedSize;
		_entries[name] = entry;
	}
	return !_file.err();
}

/** LZW with codes of 9 to 14 bits, the highest bit first */
bool DosArchive::unpack(const ByteArray &packed, ByteArray &result) {
	enum { kMinBits = 9, kMaxBits = 14, kFirstCode = 256, kTableSize = 1 << kMaxBits, kReset = kTableSize - 2 };
	Common::Array<uint16> prefixes(kTableSize), lengths(kTableSize);
	ByteArray suffixes(kTableSize), firsts(kTableSize);
	for (uint i = 0; i < kFirstCode; ++i) {
		suffixes[i] = firsts[i] = i;
		lengths[i] = 1;
	}

	uint codeCount = kFirstCode, bits = kMinBits, bitCount = 0, src = 0, dst = 0;
	uint32 buffer = 0;
	int last = -1;
	while (dst < result.size()) {
		while (bitCount < bits) {
			if (src >= packed.size())
				return false;
			buffer = (buffer << 8) | packed[src++];
			bitCount += 8;
		}
		bitCount -= bits;
		const uint code = (buffer >> bitCount) & ((1 << bits) - 1);

		if (code == kReset) {
			codeCount = kFirstCode;
			last = -1;
			continue;
		}
		if (code > codeCount || (code == codeCount && last < 0))
			return false;

		if (last >= 0 && codeCount < kTableSize) {
			prefixes[codeCount] = last;
			firsts[codeCount] = firsts[last];
			suffixes[codeCount] = code == codeCount ? firsts[last] : firsts[code];
			lengths[codeCount] = lengths[last] + 1;
			++codeCount;
		}
		if (code >= codeCount || lengths[code] > result.size() - dst)
			return false;
		uint pos = dst + lengths[code];
		for (uint c = code; pos > dst; c = prefixes[c])
			result[--pos] = suffixes[c];
		dst += lengths[code];
		last = code;
		if (codeCount + 2 >= (1U << bits) && bits < kMaxBits)
			++bits;
	}
	return true;
}

ByteArray DosArchive::read(const Common::String &name) {
	ByteArray result;
	if (!_entries.contains(name)) {
		warning("%s is missing in the DOS archive", name.c_str());
		return result;
	}
	const Entry &entry = _entries[name];
	const uint32 kMaxSize = 0x100000;
	if (!entry.packedSize || !entry.size || entry.size > kMaxSize)
		return result;

	ByteArray packed(entry.packedSize);
	if (!_file.seek(entry.offset) || _file.read(&packed[0], packed.size()) != packed.size())
		return result;
	if (!entry.packed)
		return packed;
	result.resize(entry.size);
	if (!unpack(packed, result)) {
		warning("%s is damaged in the DOS archive", name.c_str());
		result.clear();
	}
	return result;
}

DosGraphics::DosGraphics() : _active(false), _sceneNum(0), _blockColors(0) {
	memset(_common, 0, sizeof(_common));
	memset(_palette, 0, sizeof(_palette));
	memset(_darkPalette, 0, sizeof(_darkPalette));
	memset(_canvas, 0, sizeof(_canvas));
	memset(_overlay, 0, sizeof(_overlay));
}

bool DosGraphics::open() {
	if (!_archive.open())
		return false;
	// Nearly all scenes begin their palettes with the same colors
	const ByteArray block = _archive.read("BACK02.COM");
	const uint32 colors = block.size() < kBlockHeaderSize ? 0 : READ_LE_UINT16(&block[kPalettePos]);
	if (!colors || colors + sizeof(_common) > block.size())
		return false;
	memcpy(_common, &block[colors], sizeof(_common));
	return true;
}

byte DosGraphics::nearestColor(byte num) const {
	if (num >= kCommonColors || _blockColors + kColors * 3 > _block.size())
		return num;
	int best = 0x7fffffff;
	byte result = num;
	for (int i = 1; i < kColors; ++i) {
		int distance = 0;
		for (int c = 0; c < 3; ++c) {
			const int difference = _block[_blockColors + i * 3 + c] - _common[num * 3 + c];
			distance += difference * difference;
		}
		if (distance < best || (distance == best && i == num)) {
			best = distance;
			result = i;
		}
	}
	return result;
}

byte DosGraphics::sceneColor(byte color) {
	// Those before belong to the pictures, which are not shown
	const int kFirstFixed = 24, kDosFirstFixed = 9, kBlack = 19;
	if (!color)
		return kBlack;
	return color >= kFirstFixed ? color - kFirstFixed + kDosFirstFixed : panelColor(color);
}

/** Sprites are a list of columns: position, length and colors */
bool DosGraphics::loadFrames(const Common::String &name, FrameList &frames) {
	enum { kEntrySize = 6, kLastColumn = 0xff, kMaxSize = 1024 };
	const ByteArray data = _archive.read(name);
	frames.clear();
	if (data.size() < 2)
		return false;
	const uint count = READ_LE_UINT16(&data[0]);
	if (2 + count * kEntrySize > data.size())
		return false;

	frames.resize(count);
	for (uint i = 0; i < count; ++i) {
		const byte *entry = &data[2 + i * kEntrySize];
		DosFrame &frame = frames[i];
		frame.width = READ_LE_UINT16(entry);
		frame.height = READ_LE_UINT16(entry + 2);
		if (frame.width > kMaxSize || frame.height > kMaxSize)
			return false;
		frame.pixels.resize(frame.width * frame.height);
		for (uint p = 0; p < frame.pixels.size(); ++p)
			frame.pixels[p] = kFrameTransparent;

		uint pos = READ_LE_UINT16(entry + 4);
		while (pos < data.size() && data[pos] != kLastColumn) {
			if (pos + 3 > data.size())
				return false;
			const int x = data[pos], y = data[pos + 1], length = data[pos + 2];
			pos += 3;
			if (pos + length > data.size() || x >= frame.width || y + length > frame.height)
				return false;
			for (int line = 0; line < length; ++line)
				frame.pixels[(y + line) * frame.width + x] = data[pos + line];
			pos += length;
		}
	}
	return true;
}

/** Some pictures of the hero are mirrored copies of others, which are not in the files */
static int mirroredFrame(int num) {
	static const struct {
		int first, last, distance;
	} kMirrored[] = {
		{ 9, 17, 9 }, { 51, 66, 16 }, { 75, 82, 8 }, { 102, 104, 3 }
	};
	for (int i = 0; i < ARRAYSIZE(kMirrored); ++i) {
		if (num >= kMirrored[i].first && num <= kMirrored[i].last)
			return num - kMirrored[i].distance;
	}
	return -1;
}

void DosGraphics::getShapes(const FrameList &frames, Common::Array<Frame> &shapes) {
	shapes.resize(frames.size());
	for (uint i = 0; i < frames.size(); ++i) {
		shapes[i].width = frames[i].width;
		shapes[i].height = frames[i].height;
		shapes[i].pixels.resize(frames[i].pixels.size());
		for (uint p = 0; p < frames[i].pixels.size(); ++p)
			shapes[i].pixels[p] = frames[i].pixels[p] == kFrameTransparent ? (byte)kTransparent : 1;
	}
}

bool DosGraphics::loadHero(bool suit, SpriteBank &sprites) {
	FrameList frames;
	if (!loadFrames(suit ? "BORIS2.MCV" : "BORIS.MCV", frames))
		return false;

	FrameList hero(kHeroFrames);
	uint next = 0;
	for (int i = 0; i < kHeroFrames; ++i) {
		const int source = mirroredFrame(i);
		if (source >= 0) {
			hero[i] = hero[source];
			DosFrame &frame = hero[i];
			for (int y = 0; y < frame.height; ++y) {
				for (int x = 0; x < frame.width / 2; ++x)
					SWAP(frame.pixels[y * frame.width + x], frame.pixels[(y + 1) * frame.width - 1 - x]);
			}
		} else if (next < frames.size()) {
			hero[i] = frames[next++];
			// Files may lack the one in which he stands. The last step looks almost the same
			bool empty = true;
			for (uint p = 0; p < hero[i].pixels.size() && empty; ++p)
				empty = hero[i].pixels[p] == kFrameTransparent;
			if (empty && i)
				hero[i] = hero[i - 1];
		} else {
			return false;
		}
	}
	_hero = hero;
	Common::Array<Frame> shapes;
	getShapes(_hero, shapes);
	sprites.setFrames(shapes, 0);
	return true;
}

bool DosGraphics::loadPictures(const Common::String &name, Common::Array<Frame> &pictures, byte lastColor) {
	enum { kEntrySize = 6 };
	pictures.clear();
	if (name.hasSuffixIgnoreCase(".MCV")) {
		FrameList frames;
		if (!loadFrames(name, frames))
			return false;
		getShapes(frames, pictures);
		for (uint i = 0; i < frames.size(); ++i) {
			for (uint p = 0; p < frames[i].pixels.size(); ++p)
				pictures[i].pixels[p] = frames[i].pixels[p] == kTransparent ? lastColor : frames[i].pixels[p];
		}
		return true;
	}

	// These have all pixels, line by line
	const ByteArray data = _archive.read(name);
	const uint count = data.size() < 2 ? 0 : READ_LE_UINT16(&data[0]);
	if (!count || 2 + count * kEntrySize > data.size())
		return false;
	pictures.resize(count);
	for (uint i = 0; i < count; ++i) {
		const byte *entry = &data[2 + i * kEntrySize];
		Frame &picture = pictures[i];
		picture.width = READ_LE_UINT16(entry);
		picture.height = READ_LE_UINT16(entry + 2);
		const uint pos = READ_LE_UINT16(entry + 4), size = picture.width * picture.height;
		if (!size || pos + size > data.size())
			return false;
		picture.pixels = Common::Array<byte>(&data[pos], size);
	}
	return true;
}

void DosGraphics::setColors(const byte *colors, const Graphics::PixelFormat &format) {
	for (int i = 0; i < kColors; ++i) {
		const byte *const rgb = colors + i * 3;
		_palette[i] = format.RGBToColor(rgb[0] * 255 / 63, rgb[1] * 255 / 63, rgb[2] * 255 / 63);
		_darkPalette[i] = format.RGBToColor(rgb[0] * 127 / 63, rgb[1] * 127 / 63, rgb[2] * 127 / 63);
	}
}

bool DosGraphics::loadPicture(const Common::String &name, byte *pixels, byte *colors) {
	const ByteArray data = _archive.read(name);
	if (data.empty())
		return false;
	Common::MemoryReadStream stream(&data[0], data.size());
	Image::IFFDecoder decoder;
	if (!decoder.loadStream(stream))
		return false;
	const Graphics::Surface *surface = decoder.getSurface();
	if (!surface || surface->format.bytesPerPixel != 1 || surface->w != kScreenWidth || surface->h < kScreenHeight)
		return false;
	for (int y = 0; y < kScreenHeight; ++y)
		memcpy(pixels + y * kScreenWidth, surface->getBasePtr(0, y), kScreenWidth);
	if (colors) {
		const Graphics::Palette &palette = decoder.getPalette();
		memset(colors, 0, kColors * 3);
		memcpy(colors, palette.data(), MIN<int>(palette.size(), kColors) * 3);
	}
	return true;
}

// Where the parts are that the Amiga version has in the file of a scene

/** Pictures with masks of the same name */
static const struct {
	int scene;
	uint32 pos;
	const char *name;
} kPictures[] = {
	{ 16, 74004, "SCENE53" },
	{ 19, 2350, "SCENE19A" }, { 19, 49356, "SCENE19B" },
	{ 21, 1406, "SCENE21A" }, { 21, 18992, "SCENE21B" },
	{ 29, 52586, "" },	// The first animation draws everything
	{ 31, 137092, "SCENE32" },
	{ 46, 2444, "SCENE46L" }, { 46, 41246, "SCENE46R" }
};

/** Sprites which are in another order. Some are only a part of a larger one */
static const struct {
	int scene;
	uint32 pos;
	const char *name;
	int first, count, top, height;
} kSprites[] = {
	{ 16, 0, "SCENE16.MCV", 0, 66, 0, 0 },
	{ 16, 44566, "SCENE16.MCV", 78, 20, 0, 0 }, { 16, 44566, "SCENE16B.MCV", 0, 4, 0, 0 },
	{ 16, 56418, "SCENE16.MCV", 66, 12, 0, 0 },
	{ 16, 59514, "SCENE16.MCV", 98, 12, 0, 0 }, { 16, 59514, "SCENE16.MCV", 109, 1, 0, 0 },
	{ 16, 59514, "SCENE16.MCV", 109, 1, 0, 0 }, { 16, 59514, "SCENE16.MCV", 109, 1, 0, 0 },
	{ 16, 59514, "SCENE16.MCV", 109, 1, 0, 0 }, { 16, 59514, "SCENE16B.MCV", 4, 1, 0, 0 },
	{ 19, 0, "SCENE19.MCV", 35, 6, 0, 0 },
	{ 19, 91924, "SCENE19.MCV", 0, 35, 0, 0 },
	{ 19, 107492, "SCENE19.MCV", 41, 19, 0, 0 },
	{ 31, 0, "SCENE31.MCV", 0, 73, 0, 0 }, { 31, 0, "SCENE31B.MCV", 0, 32, 0, 0 },
	{ 31, 166182, "SCENE31.MCV", 73, 24, 0, 0 }, { 31, 166182, "SCENE31B.MCV", 32, 43, 0, 0 },
	{ 45, 0, "SCENE09.MCV", 0, 2, 0, 0 }, { 45, 0, "SCENE09.MCV", 4, 1, 0, 0 }, { 45, 0, "SCENE09.MCV", 6, 1, 0, 0 },
	{ 45, 24258, "SCENE09.MCV", 24, 1, 0, 88 }, { 45, 24258, "SCENE09.MCV", 24, 1, 88, 16 }
};

/** Other animations than the first ones. All parts with the same list number are one animation */
static const struct {
	int scene;
	uint32 pos;
	int num;
	const char *name;
	bool mirrored;
} kAnimations[] = {
	{ 54, 1, 0, "KING1.MCV", false }, { 54, 2, 0, "KING2.MCV", false }, { 54, 3, 0, "KING3.MCV", false },
	{ 54, 4, 0, "KING4.MCV", false }, { 54, 5, 0, "KING5.MCV", false }, { 54, 6, 0, "KING6.MCV", false },
	{ 8, 0, 0, "DASH3A.MCV", false }, { 8, 0, 1, "DASH1A.MCV", false }, { 8, 0, 2, "DASH1.MCV", false },
	{ 8, 0, 3, "DASH2.MCV", false }, { 8, 0, 4, "DASH2A.MCV", false }, { 8, 0, 5, "DASH3.MCV", false },
	{ 17, 44718, 0, "FREE1.MCV", true },
	{ 19, 86338, 0, "HSTE2.MCV", false },
	{ 21, 42688, 0, "DEPR1.MCV", false },
	{ 29, 60024, 0, "BALD1.MCV", false },
	{ 31, 162076, 0, "LIZA1.MCV", false },
	{ 33, 40024, 0, "FORT1.MCV", true }, { 33, 40024, 1, "FORT2.MCV", true }, { 33, 40024, 2, "FORT3.MCV", true },
	{ 37, 21060, 0, "SC37B.MCV", false },
	{ 42, 23276, 0, "CABIN.MCV", true },
	{ 44, 16548, 0, "SHIP.MCV", false }, { 44, 30122, 0, "SHIP2.MCV", false },
	{ 46, 75612, 0, "CRAWLERR.MCV", false }, { 46, 75612, 1, "CRAWR.MCV", false },
	{ 55, 31344, 0, "TRACT1.MCV", false }, { 55, 31344, 0, "TRACT2.MCV", false },
	{ 56, 32782, 0, "SHIP56.MCV", false }
};

ByteArray DosGraphics::sceneData(uint32 pos, uint32 size) const {
	return pos <= _block.size() && size && size <= _block.size() - pos ? ByteArray(&_block[pos], size) : ByteArray();
}

uint16 DosGraphics::blockWord(uint32 pos) const {
	return pos + 2 <= _block.size() ? READ_LE_UINT16(&_block[pos]) : 0;
}

Common::String DosGraphics::blockString(uint32 pos) const {
	Common::String result;
	while (pos < _block.size() && _block[pos])
		result += (char)_block[pos++];
	return result;
}

bool DosGraphics::openScene(int num) {
	_active = false;
	_sceneNum = num;
	_animations.clear();
	_scene.clear();
	_block = _archive.read(Common::String::format("BACK%02d.COM", num));
	return _block.size() >= kBlockHeaderSize;
}

bool DosGraphics::loadPalette(uint32 pos, LinePalette &palette, const Graphics::PixelFormat &format) {
	// Only one scene has two of them
	const uint32 kFleetPalette = 71078, kFleetColors = 0x40c;
	const uint32 colors = _sceneNum == 16 && pos == kFleetPalette ? kFleetColors : blockWord(kPalettePos);
	if (colors + kColors * 3 > _block.size())
		return false;
	_blockColors = colors;
	for (uint i = 0; i < kColors; ++i) {
		byte rgb[3];
		for (int c = 0; c < 3; ++c)
			rgb[c] = i ? (_block[colors + i * 3 + c] & 63) * 255 / 63 : 0;	// The first color is never shown
		_palette[i] = format.RGBToColor(rgb[0], rgb[1], rgb[2]);
		_darkPalette[i] = format.RGBToColor(rgb[0] / 2, rgb[1] / 2, rgb[2] / 2);
	}
	for (int i = 0; i < 32; ++i) {
		const byte *rgb = &_common[sceneColor(i) * 3];
		palette.setColor(i, format.RGBToColor(rgb[0] * 255 / 63, rgb[1] * 255 / 63, rgb[2] * 255 / 63));
		palette.setColor(32 + i, format.RGBToColor(rgb[0] * 127 / 63, rgb[1] * 127 / 63, rgb[2] * 127 / 63));
	}
	_active = true;
	return true;
}

/** Some scenes lack one of the masks, or the picture itself */
bool DosGraphics::loadBackground(uint32 pos, Background &background) {
	Common::String picture = blockString(blockWord(kPicturePos));
	Common::String walkMask = blockString(blockWord(kWalkMaskPos)), farMask = blockString(blockWord(kFarMaskPos));
	for (int i = 0; i < ARRAYSIZE(kPictures); ++i) {
		if (pos && kPictures[i].scene == _sceneNum && kPictures[i].pos == pos) {
			const Common::String name = kPictures[i].name;
			picture = name.empty() ? name : name + ".LBM";
			walkMask = name + ".COL";
			farMask = name + ".MSK";
			break;
		}
	}
	background.loadMasks(_archive.contains(walkMask) ? _archive.read(walkMask) : ByteArray(),
		_archive.contains(farMask) ? _archive.read(farMask) : ByteArray());
	return picture.empty() || loadPicture(picture, background._pixels);
}

bool DosGraphics::loadScreen(uint32 map, Background &background) {
	enum { kTilesX = 20, kTilesY = 12, kTileSize = 16, kTileMaskSize = 32 };
	background.clear();
	if (_sceneNum == 41) {
		const uint32 kFirstMap = 91598, kMapSize = 488;
		const uint32 num = (map - kFirstMap) / kMapSize + 1;
		background.loadMasks(_archive.read(Common::String::format("SCENE41%u.COL", num)), _archive.read(Common::String::format("SCENE41%u.MSK", num)));
		return loadPicture(Common::String::format("M%u.LBM", num), background._pixels);
	}

	Common::Array<Frame> tiles;
	ByteArray masks;
	uint32 pos;
	const bool wide = _sceneNum == 31;
	if (wide) {
		const uint32 kFirstMap = 91948, kFirstDosMap = 1041;
		pos = map - kFirstMap + kFirstDosMap;
		for (char part = 'A'; part <= 'C'; ++part) {
			Common::Array<Frame> more;
			if (!loadPictures(Common::String::format("BLOCK31%c.MCB", part), more))
				return false;
			tiles.push_back(more);
		}
		masks = _archive.read("MASKS31.BIN");
	} else if (_sceneNum == 1) {
		const uint32 kFirstMap = 24892, kFirstDosMap = 985;
		pos = map - kFirstMap + kFirstDosMap;
		if (!loadPicture("SCENE01.LBM", background._pixels) || !loadPictures("BLOCKS01.MCV", tiles))
			return false;
		masks = _archive.read("MASKS01.BIN");
	} else {
		return false;
	}

	const uint blockedLines = wide ? (uint)kScreenHeight : 168;
	for (uint i = 0; i < kScreenWidth * kScreenHeight; ++i)
		background._walkMask[i] = i < blockedLines * kScreenWidth;
	const uint entrySize = wide ? 2 : 1;
	if (pos > _block.size() || kTilesX * kTilesY * entrySize > _block.size() - pos)
		return false;
	for (int ty = 0; ty < kTilesY; ++ty) {
		for (int tx = 0; tx < kTilesX; ++tx, pos += entrySize) {
			// These numbers are the only ones in the byte order of the Amiga
			const uint num = wide ? READ_BE_UINT16(&_block[pos]) : _block[pos];
			if (!num || num >= tiles.size() || (num + 1) * kTileMaskSize > masks.size() || tiles[num].pixels.size() < kTileSize * kTileSize)
				continue;
			for (int y = 0; y < kTileSize && ty * kTileSize + y < kScreenHeight; ++y) {
				for (int x = 0; x < kTileSize; ++x) {
					const int dst = (ty * kTileSize + y) * kScreenWidth + tx * kTileSize + x;
					const byte color = tiles[num].pixels[y * kTileSize + x];
					if (color != kTransparent)
						background._pixels[dst] = color;
					background._walkMask[dst] = (masks[num * kTileMaskSize + y * 2 + (x >> 3)] >> (7 - (x & 7))) & 1;
				}
			}
		}
	}
	return true;
}

bool DosGraphics::loadSprites(uint32 pos, uint first, SpriteBank &sprites) {
	FrameList frames;
	bool found = false;
	for (int i = 0; i < ARRAYSIZE(kSprites); ++i) {
		if (kSprites[i].scene != _sceneNum || kSprites[i].pos != pos)
			continue;
		found = true;
		FrameList file;
		if (!loadFrames(kSprites[i].name, file) || kSprites[i].first + kSprites[i].count > (int)file.size())
			return false;
		for (int num = 0; num < kSprites[i].count; ++num) {
			DosFrame frame = file[kSprites[i].first + num];
			if (kSprites[i].height && kSprites[i].top + kSprites[i].height <= frame.height) {
				frame.height = kSprites[i].height;
				frame.pixels = Common::Array<uint16>(&frame.pixels[kSprites[i].top * frame.width], frame.height * frame.width);
			}
			frames.push_back(frame);
		}
	}
	if (!found) {
		if (pos)
			return false;
		// Some scenes have none
		const Common::String name = blockString(blockWord(kSpritesPos));
		if (!name.empty() && !loadFrames(name, frames))
			return false;
	}

	if (first < (uint)kHeroFrames || first - kHeroFrames > _scene.size())
		return false;
	_scene.resize(first - kHeroFrames);
	_scene.push_back(frames);
	Common::Array<Frame> shapes;
	getShapes(frames, shapes);
	sprites.setFrames(shapes, first);
	return true;
}

/** The pictures of an animation consist of four sprites next to each other, with what has changed */
int DosGraphics::pictureCount(uint num) const {
	return num < _animations.size() ? _animations[num].frames.size() / kStrips : 0;
}

bool DosGraphics::loadAnimations(uint32 pos, ByteArray &list) {
	enum { kNamePos = 6, kEntrySize = 14 };
	_animations.clear();
	Common::StringArray names;
	for (int i = 0; i < ARRAYSIZE(kAnimations); ++i) {
		if (kAnimations[i].scene != _sceneNum || kAnimations[i].pos != pos)
			continue;
		if (kAnimations[i].num == (int)_animations.size())
			_animations.push_back(Animation());
		Animation &animation = _animations.back();
		animation.mirrored = kAnimations[i].mirrored;
		FrameList frames;
		if (!loadFrames(kAnimations[i].name, frames))
			return false;
		animation.frames.push_back(frames);
	}
	if (_animations.empty()) {
		for (uint32 entry = blockWord(kAnimationPos); entry && blockWord(entry); entry += 2) {
			const Common::String name = blockString(blockWord(entry) + kNamePos);
			_animations.push_back(Animation());
			if (!loadFrames(name, _animations.back().frames))
				return false;
		}
	}

	if (_sceneNum == 8 && !pos) {
		// The dashboard has its hidden animations in a list of addresses
		enum { kAddresses = 88, kFirstHidden = 124 };
		if (list.size() < kFirstHidden + _animations.size() * 4)
			return false;
		memset(&list[kEntrySize], 0, list.size() - kEntrySize);
		for (uint i = 0; i < _animations.size(); ++i) {
			const uint32 address = kFirstHidden + i * 4;
			WRITE_BE_UINT32(&list[i ? kAddresses + (i - 1) * 4 : 0], BackgroundAnimations::kBase + address);
			WRITE_BE_UINT16(&list[address], _animations[i].frames.size() / kStrips);
			_animations[i].pos = address;
		}
		return true;
	}

	for (uint i = 0; i < _animations.size() && (i + 1) * kEntrySize <= list.size(); ++i) {
		const uint32 address = READ_BE_UINT32(&list[i * kEntrySize]) - BackgroundAnimations::kBase;
		if (address >= list.size() || list.size() - address < 2)
			break;
		_animations[i].pos = address;
		WRITE_BE_UINT16(&list[address], _animations[i].frames.size() / kStrips);
	}
	return true;
}

void DosGraphics::animate(uint32 pos, uint picture, Background &background) const {
	const Animation *animation = nullptr;
	for (uint i = 0; i < _animations.size() && !animation; ++i) {
		if (_animations[i].pos == pos)
			animation = &_animations[i];
	}
	if (!animation || (picture + 1) * kStrips > animation->frames.size())
		return;
	const int kStripWidth = kScreenWidth / kStrips;
	for (int strip = 0; strip < kStrips; ++strip) {
		const DosFrame &frame = animation->frames[picture * kStrips + strip];
		for (int y = 0; y < MIN<int>(frame.height, kScreenHeight); ++y) {
			for (int x = 0; x < MIN(frame.width, kStripWidth); ++x) {
				const uint16 pixel = frame.pixels[y * frame.width + x];
				const int column = strip * kStripWidth + x;
				if (pixel != kFrameTransparent)
					background._pixels[y * kScreenWidth + (animation->mirrored ? kScreenWidth - 1 - column : column)] = pixel;
			}
		}
	}
}

void DosGraphics::startFrame(byte *canvas, const byte *background) {
	memcpy(_canvas, background, sizeof(_canvas));
	memset(canvas, kReplaced, sizeof(_canvas));
}

const DosGraphics::DosFrame *DosGraphics::frameOf(int num) const {
	if (num < 0)
		return nullptr;
	if (num < kHeroFrames)
		return num < (int)_hero.size() ? &_hero[num] : nullptr;
	return num - kHeroFrames < (int)_scene.size() ? &_scene[num - kHeroFrames] : nullptr;
}

void DosGraphics::setHero(int num, int height) {
	enum { kWidth = 32, kHeight = 48 };
	const DosFrame *src = frameOf(num);
	_heroFrame = src ? *src : DosFrame();
	if (!src || !height || src->width != kWidth)
		return;

	const int width = (kWidth * height + kHeight / 2) / kHeight, left = (kWidth - width + 1) / 2;
	_heroFrame.height = height;
	_heroFrame.pixels.clear();
	_heroFrame.pixels.resize(kWidth * height);
	for (int y = 0; y < height; ++y) {
		const int line = (y * 2 + 1) * kHeight / (height * 2);
		for (int x = 0; x < kWidth; ++x) {
			const int column = x >= left && x < left + width ? ((x - left) * 2 + 1) * kWidth / (width * 2) : -1;
			_heroFrame.pixels[y * kWidth + x] = column >= 0 && line < src->height ? src->pixels[line * kWidth + column] : (uint16)kFrameTransparent;
		}
	}
}

void DosGraphics::plotOver(byte *canvas, int x, int y, byte color) const {
	if (x < 0 || x >= kScreenWidth || y < 0 || y >= kScreenHeight)
		return;
	const int pos = y * kScreenWidth + x;
	_overlay[pos] = color;
	canvas[pos] = kOverlay;
}

void DosGraphics::drawOver(byte *canvas, const Frame &picture, int left, int top, bool mirrored) const {
	for (int y = 0; y < picture.height; ++y) {
		for (int x = 0; x < picture.width; ++x) {
			const byte color = picture.pixels[y * picture.width + x];
			if (color != kTransparent)
				plotOver(canvas, left + (mirrored ? picture.width - 1 - x : x), top + y, color);
		}
	}
}

void DosGraphics::drawFrameOver(byte *canvas, int num, int left, int top) const {
	const DosFrame *frame = frameOf(num);
	for (int y = 0; frame && y < frame->height; ++y) {
		for (int x = 0; x < frame->width; ++x) {
			const uint16 color = frame->pixels[y * frame->width + x];
			if (color != kFrameTransparent)
				plotOver(canvas, left + x, top + y, color);
		}
	}
}

Frame DosGraphics::heroShape() const {
	Common::Array<Frame> shapes;
	getShapes(FrameList(1, _heroFrame), shapes);
	return shapes[0];
}

Frame DosGraphics::picture(int num) const {
	Frame result;
	const DosFrame *frame = frameOf(num);
	if (!frame)
		return result;
	result.width = frame->width;
	result.height = frame->height;
	result.pixels.resize(frame->pixels.size());
	for (uint p = 0; p < frame->pixels.size(); ++p)
		result.pixels[p] = frame->pixels[p] == kFrameTransparent ? (byte)kTransparent : frame->pixels[p];
	return result;
}

void DosGraphics::mirrorSprite(uint num) {
	if (num < (uint)kHeroFrames || num - kHeroFrames >= _scene.size())
		return;
	DosFrame &frame = _scene[num - kHeroFrames];
	for (int y = 0; y < frame.height; ++y) {
		for (int x = 0; x < frame.width / 2; ++x)
			SWAP(frame.pixels[y * frame.width + x], frame.pixels[(y + 1) * frame.width - 1 - x]);
	}
}

void DosGraphics::draw(byte *canvas, int num, const Frame &shape, bool isHero, int left, int top, const byte *farMask, bool opaque, byte *trail, DrawMode mode) {
	const DosFrame *frame = isHero ? &_heroFrame : frameOf(num);
	if (!_active || !frame || frame->pixels.size() != shape.pixels.size())
		return;

	// From right to left, as the invisible hero moves the picture behind him to the right
	for (int y = MAX(0, -top); y < frame->height && top + y < kScreenHeight; ++y) {
		for (int x = MIN<int>(frame->width, kScreenWidth - left) - 1; x >= MAX(0, -left); --x) {
			const uint src = y * frame->width + x;
			const int dst = (top + y) * kScreenWidth + left + x;
			const bool visible = shape.pixels[src] != kTransparent && frame->pixels[src] != kFrameTransparent;
			if ((!visible && !opaque) || (farMask && farMask[dst]))
				continue;
			canvas[dst] |= kReplaced;
			if (mode == kShadow) {
				canvas[dst] |= kDarkened;
				continue;
			}
			canvas[dst] &= ~(kDarkened | kOverlay);
			if (mode == kInvisible)
				_canvas[dst] = _canvas[left + x > 0 ? dst - 1 : dst];
			else if (!visible)
				_canvas[dst] = 0;
			else	// Any other color is an effect, like a flash
				_canvas[dst] = shape.pixels[src] == 1 ? frame->pixels[src] : sceneColor(shape.pixels[src]);
			if (trail)
				trail[dst] = _canvas[dst];
		}
	}
}

} // End of namespace Universe
