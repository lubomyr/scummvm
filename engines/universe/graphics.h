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

#ifndef UNIVERSE_GRAPHICS_H
#define UNIVERSE_GRAPHICS_H

#include "common/rect.h"
#include "graphics/managed_surface.h"
#include "universe/resource.h"

namespace Universe {

enum {
	kScreenWidth = 320,
	kScreenHeight = 200,
	kColorCount = 64,
	kHeroFrames = 111,
	kTransparent = 0xff
};

struct Frame {
	int width, height, yOffset;
	int mirrorOf;	// Number of the frame that this one is a mirrored copy of, or -1
	Common::Array<byte> pixels;	// Color numbers, or kTransparent

	Frame() : width(0), height(0), yOffset(0), mirrorOf(-1) {}
};

/** Sprites of the hero followed by those of the scene, numbered as in the original */
class SpriteBank {
private:
	Common::Array<Frame> _frames;

public:
	/** Append an "SP" sprite file. Frames after 'keep' are dropped first */
	bool append(const ByteArray &data, uint keep);
	/** Use other frames, for the hero or after him */
	void setFrames(const Common::Array<Frame> &frames, uint first);
	/** Give the hero other clothes */
	bool replaceHero(const ByteArray &data);
	/** Mirror a frame of the scene */
	void mirror(uint num);

	uint size() const { return _frames.size(); }
	const Frame *get(int num) const { return num >= 0 && num < (int)_frames.size() ? &_frames[num] : nullptr; }
};

/** Palette that changes on every line: 32 colors and their half-bright copies */
class LinePalette {
private:
	uint32 _colors[kScreenHeight][kColorCount];

public:
	LinePalette();
	/** Returns the position after the palette data, or 0 if it is not valid */
	uint32 load(const ByteArray &data, uint32 offset, const Graphics::PixelFormat &format);
	/** Use the same few colors on every line */
	void setColors(const uint16 *colors, int count, const Graphics::PixelFormat &format);
	/** Use the same color on every line */
	void setColor(byte num, uint32 color);
	uint32 get(int line, byte color) const { return _colors[line][color & (kColorCount - 1)]; }
};

/** An animation of a whole picture. It contains what changes in the bit planes, column by column */
class PlaneAnimation {
private:
	const ByteArray &_data;
	uint32 _pos;
	int _frameCount;

public:
	enum { kPlanes = 6, kPlaneSize = kScreenWidth / 8 * kScreenHeight, kPictureSize = kPlanes * kPlaneSize };

	PlaneAnimation(const ByteArray &data, uint32 pos = 0);
	int frameCount() const { return _frameCount; }
	/** The original draws into two pictures in turn, so the changes are for the one before the last */
	void drawFrame(ByteArray &planes);
	/** Combine the bit planes to color numbers */
	static void convert(const ByteArray &planes, int planeCount, byte *pixels);
};

/** Small moving parts of a background, like monitors. Scenes change the list, so it stays as the original has it in memory */
class BackgroundAnimations {
private:
	ByteArray _original;

public:
	enum { kBase = 0x58a80 };	// Address in the original

	ByteArray _data;

	void load(const ByteArray &data) { _data = _original = data; }
	/** Use another list in the same memory. It must not be larger, as saved games contain the changes */
	bool replace(const ByteArray &data);
	bool sync(Common::Serializer &s);
};

class Background {
public:
	byte _pixels[kScreenWidth * kScreenHeight];
	byte _farMask[kScreenWidth * kScreenHeight];	// Non-zero hides objects in the distance
	byte _walkMask[kScreenWidth * kScreenHeight];

	Background() { clear(); }
	void clear();
	void sync(Common::Serializer &s);
	/** The map is the position of the tile numbers of a screen, or 0 for a normal picture */
	bool load(const SceneData &scene, uint32 map);
	/** Use masks with one bit per pixel, which may be missing. The picture stays empty */
	void loadMasks(const ByteArray &walkMask, const ByteArray &farMask);
	/** Load a picture of a scene, by its position after the block of the scene */
	bool loadPicture(const SceneData &scene, uint32 pos);
	/** Copy an area to the opposite side as in a mirror. The whole width is turned around */
	void mirror(const Common::Rect &area);
	/** Change some bit planes of an area that is 16 pixels wide */
	void drawStrip(int x, int y, int height, byte planes, const byte *data);
	/** Make a part of the drawn picture permanent */
	void copyFrom(const byte *canvas, const Common::Rect &area);
	/** Make the lower part of a sprite an obstacle */
	void addObstacle(const Frame &frame, int x, int y, int firstRow);
	/** Mark the shape of a sprite in one of the masks above */
	static void addShape(byte *mask, const Frame &frame, int x, int y);

private:
	void loadPlanes(const byte *data, uint size);
	bool loadTiles(const SceneData &scene, uint32 map);
};

} // End of namespace Universe

#endif
