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

#ifndef UNIVERSE_DOSGRAPHICS_H
#define UNIVERSE_DOSGRAPHICS_H

#include "common/file.h"
#include "common/hashmap.h"
#include "common/hash-str.h"
#include "graphics/pixelformat.h"
#include "universe/graphics.h"

namespace Universe {

/** The archive of the DOS version */
class DosArchive {
private:
	struct Entry {
		uint32 offset, packedSize, size;
		bool packed;
	};

	Common::File _file;
	Common::HashMap<Common::String, Entry, Common::IgnoreCase_Hash, Common::IgnoreCase_EqualTo> _entries;

	static bool unpack(const ByteArray &packed, ByteArray &result);

public:
	bool open();
	/** Returns an empty array if the file does not exist or is damaged */
	ByteArray read(const Common::String &name);
	bool contains(const Common::String &name) const { return _entries.contains(name); }
};

/**
 * Shows the 256 colors of the DOS version. The rest of the engine draws into the canvas of the Amiga version,
 * which marks the pixels that are replaced by those here. What is drawn there without a mark, like texts,
 * uses the colors of the Amiga version. They are among the first ones of every palette of the DOS version.
 */
class DosGraphics {
public:
	enum Mark {
		kReplaced = 0x80,
		kOverlay = 0x40,	// Replaced by what is drawn over the scene, like faces
		kDarkened = 0x20	// The same as the half-bright copies of the Amiga
	};
	enum DrawMode {
		kNormal,
		kShadow,
		kInvisible
	};

private:
	enum { kFrameTransparent = 0xffff, kStrips = 4, kColors = 256, kCommonColors = 47 };
	/** Fields of the file of a scene, which has its data in the same order as on the Amiga */
	enum {
		kPalettePos = 0x0c, kAnimationPos = 0x0e, kSpritesPos = 0x10, kPicturePos = 0x12, kWalkMaskPos = 0x14,
		kFarMaskPos = 0x54, kBlockHeaderSize = 0x5e
	};

	struct DosFrame {
		int width, height;
		Common::Array<uint16> pixels;

		DosFrame() : width(0), height(0) {}
	};
	typedef Common::Array<DosFrame> FrameList;
	struct Animation {
		uint32 pos;		// In the list of the engine
		bool mirrored;
		FrameList frames;

		Animation() : pos(0), mirrored(false) {}
	};

	DosArchive _archive;
	bool _active;
	FrameList _hero, _scene;
	int _sceneNum;
	ByteArray _block;		// The file of the scene
	Common::Array<Animation> _animations;
	DosFrame _heroFrame;
	uint32 _palette[kColors], _darkPalette[kColors];
	byte _common[kCommonColors * 3];
	uint32 _blockColors;	// Position of the palette
	byte _canvas[kScreenWidth * kScreenHeight];
	mutable byte _overlay[kScreenWidth * kScreenHeight];

	uint16 blockWord(uint32 pos) const;
	Common::String blockString(uint32 pos) const;
	const DosFrame *frameOf(int num) const;
	bool loadFrames(const Common::String &name, FrameList &frames);
	/** The engine only needs to know the shapes */
	static void getShapes(const FrameList &frames, Common::Array<Frame> &shapes);

public:
	DosGraphics();

	bool open();
	DosArchive &archive() { return _archive; }
	bool isActive() const { return _active; }

	bool loadHero(bool suit, SpriteBank &sprites);
	bool openScene(int num);
	// The parts of a scene have the same positions as on the Amiga. Zero stands for the first ones

	bool loadPalette(uint32 pos, LinePalette &palette, const Graphics::PixelFormat &format);
	/** Load a picture and its masks */
	bool loadBackground(uint32 pos, Background &background);
	/** Load one of the screens of a large scene, by the position of its map */
	bool loadScreen(uint32 map, Background &background);
	bool loadSprites(uint32 pos, uint first, SpriteBank &sprites);
	/** Load the pictures of a list of animations, and correct their number there */
	bool loadAnimations(uint32 pos, ByteArray &list);
	/** Number of pictures of an animation in the list */
	int pictureCount(uint num) const;
	/** A part of the file of the scene */
	ByteArray sceneData(uint32 pos, uint32 size) const;

	/** A picture of the whole screen, and its 256 colors with 8 bits if they are needed */
	bool loadPicture(const Common::String &name, byte *pixels, byte *colors = nullptr);
	/** Use 256 colors with 6 bits */
	void setColors(const byte *colors, const Graphics::PixelFormat &format);
	/** Separate pictures. The last color is transparent in the result, so those with it need another one in its place */
	bool loadPictures(const Common::String &name, Common::Array<Frame> &pictures, byte lastColor = kTransparent);

	/** Show a picture of a moving part of the background */
	void animate(uint32 pos, uint picture, Background &background) const;
	/** Start with the background. All pixels of the other canvas are replaced */
	void startFrame(byte *canvas, const byte *background);
	byte *canvas() { return _canvas; }
	/** Show a frame as the hero in another size, or in its own if the height is 0 */
	void setHero(int num, int height);
	Frame heroShape() const;
	/** A frame with its colors */
	Frame picture(int num) const;
	void mirrorSprite(uint num);
	/** The shape is what the rest of the engine has made of the frame */
	void draw(byte *canvas, int num, const Frame &shape, bool isHero, int left, int top, const byte *farMask, bool opaque, byte *trail, DrawMode mode);

	/** Draw over the scene. If the other canvas is restored, this is gone */
	void plotOver(byte *canvas, int x, int y, byte color) const;
	void drawOver(byte *canvas, const Frame &picture, int left, int top, bool mirrored = false) const;
	/** The same for a frame of the scene */
	void drawFrameOver(byte *canvas, int num, int left, int top) const;

	uint32 color(int pos, byte mark) const {
		const byte num = (mark & kOverlay) ? _overlay[pos] : _canvas[pos];
		return (mark & kDarkened) ? _darkPalette[num] : _palette[num];
	}
	uint32 paletteColor(byte num) const { return _palette[num]; }
	/** The color that is the same as one of the Amiga version: of the panel, or a fixed one of the scenes */
	static byte panelColor(byte color) { return color ? color + 17 : 0; }
	static byte sceneColor(byte color);
	/** Some scenes have none of the usual colors */
	byte nearestColor(byte num) const;
};

} // End of namespace Universe

#endif
