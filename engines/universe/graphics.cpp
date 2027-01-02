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
#include "universe/graphics.h"

namespace Universe {

enum {
	kPlaneSize = kScreenWidth / 8 * kScreenHeight,
	kColorPlanes = 6
};

void SpriteBank::mirror(uint num) {
	if (num >= _frames.size())
		return;
	Frame &frame = _frames[num];
	for (int y = 0; y < frame.height; ++y) {
		byte *row = &frame.pixels[y * frame.width];
		for (int x = 0; x < frame.width / 2; ++x)
			SWAP(row[x], row[frame.width - 1 - x]);
	}
}

bool SpriteBank::append(const ByteArray &data, uint keep) {
	if (keep < _frames.size())
		_frames.resize(keep);
	if (data.size() < 4)
		return false;

	// The signature is optional
	const uint listStart = (data[0] == 'S' && data[1] == 'P') ? 4 : 2;
	const uint listEnd = listStart + READ_BE_UINT16(&data[listStart - 2]);
	if (listEnd > data.size())
		return false;

	uint pos = listEnd;
	int widthBytes = 0, height = 0, yOffset = 0, hwSprites = 0;
	byte planeMask = 0, forcedPlanes = 0;

	for (uint p = listStart; p + 2 <= listEnd; p += 2) {
		const uint16 command = READ_BE_UINT16(&data[p]);
		const int arg = command >> 4;

		switch (command & 15) {
		case 0:
			height = arg;
			break;
		case 1:
			widthBytes = arg;
			break;
		case 2:
		case 6: {
			Common::Array<int> planes;
			for (int i = 0; i < 8; ++i) {
				if (planeMask & (1 << i))
					planes.push_back(i);
			}
			const uint planeSize = widthBytes * height;
			const uint frameSize = hwSprites ? hwSprites * height * 4 : planeSize * planes.size();

			for (int n = 0; n < MAX(arg, 1); ++n) {
				if (pos + frameSize > data.size())
					return false;
				Frame frame;
				frame.width = hwSprites ? hwSprites * 16 : widthBytes * 8;
				frame.height = height;
				frame.yOffset = yOffset;
				frame.pixels.resize(frame.width * height);

				for (int y = 0; y < height; ++y) {
					for (int x = 0; x < frame.width; ++x) {
						byte color = 0;
						if (hwSprites) {
							const byte *src = &data[pos + ((x >> 4) * height + y) * 4 + ((x & 15) >> 3)];
							const int bit = 7 - (x & 7);
							color = ((src[0] >> bit) & 1) | (((src[2] >> bit) & 1) << 1);
							if (color)
								color |= 16;
						} else {
							for (uint i = 0; i < planes.size(); ++i)
								color |= ((data[pos + i * planeSize + y * widthBytes + (x >> 3)] >> (7 - (x & 7))) & 1) << planes[i];
							if (color)
								color |= forcedPlanes & ~planeMask;
						}
						frame.pixels[y * frame.width + x] = color ? color : (byte)kTransparent;
					}
				}
				pos += frameSize;
				_frames.push_back(frame);
			}
			break;
		}
		case 3:
			return true;
		case 4:
			hwSprites = arg;
			break;
		case 7:
			planeMask = arg;
			break;
		case 8:
			forcedPlanes = arg;
			break;
		case 9:
			yOffset = arg;
			break;
		case 11: {
			// Mirrored copies of an earlier range of frames
			p += 2;
			if (p + 2 > listEnd)
				return false;
			for (int n = READ_BE_UINT16(&data[p]); n <= arg && n < (int)_frames.size(); ++n) {
				const Frame frame = _frames[n];
				_frames.push_back(frame);
				mirror(_frames.size() - 1);
				_frames.back().mirrorOf = n;
			}
			break;
		}
		default:
			break;
		}
	}
	return true;
}

void SpriteBank::setFrames(const Common::Array<Frame> &frames, uint first) {
	if (first)
		_frames.resize(first);
	for (uint i = 0; i < frames.size(); ++i) {
		if (first + i < _frames.size())
			_frames[first + i] = frames[i];
		else
			_frames.push_back(frames[i]);
	}
}

bool SpriteBank::replaceHero(const ByteArray &data) {
	SpriteBank bank;
	if (!bank.append(data, 0) || bank.size() != kHeroFrames || size() < kHeroFrames)
		return false;
	for (uint i = 0; i < kHeroFrames; ++i)
		_frames[i] = bank._frames[i];
	return true;
}

LinePalette::LinePalette() {
	memset(_colors, 0, sizeof(_colors));
}

void LinePalette::setColors(const uint16 *colors, int count, const Graphics::PixelFormat &format) {
	for (int y = 0; y < kScreenHeight; ++y) {
		for (int i = 0; i < count && i < kColorCount; ++i)
			_colors[y][i] = format.RGBToColor(((colors[i] >> 8) & 15) * 17, ((colors[i] >> 4) & 15) * 17, (colors[i] & 15) * 17);
	}
}

void LinePalette::setColor(byte num, uint32 color) {
	for (int y = 0; y < kScreenHeight; ++y)
		_colors[y][num & (kColorCount - 1)] = color;
}

uint32 LinePalette::load(const ByteArray &data, uint32 offset, const Graphics::PixelFormat &format) {
	uint16 colors[32] = { 0 };

	if (offset + 32 > data.size())
		return 0;
	for (int i = 0; i < 16; ++i, offset += 2)
		colors[16 + i] = READ_BE_UINT16(&data[offset]);

	for (int y = 0; y < kScreenHeight; ++y) {
		if (offset + 32 > data.size())
			return 0;
		const uint16 changed = READ_BE_UINT16(&data[offset]);
		offset += 2;
		for (int i = 0; i < 15; ++i) {
			if (changed & (0x8000 >> i)) {
				colors[1 + i] = READ_BE_UINT16(&data[offset]);
				offset += 2;
			}
		}

		for (int i = 0; i < 32; ++i) {
			const byte r = (colors[i] >> 8) & 15, g = (colors[i] >> 4) & 15, b = colors[i] & 15;
			_colors[y][i] = format.RGBToColor(r * 17, g * 17, b * 17);
			_colors[y][32 + i] = format.RGBToColor((r >> 1) * 17, (g >> 1) * 17, (b >> 1) * 17);
		}
	}
	return offset;
}

void Background::clear() {
	memset(_pixels, 0, sizeof(_pixels));
	memset(_farMask, 0, sizeof(_farMask));
	memset(_walkMask, 0, sizeof(_walkMask));
}

void Background::loadMasks(const ByteArray &walkMask, const ByteArray &farMask) {
	clear();
	for (uint i = 0; i < kScreenWidth * kScreenHeight; ++i) {
		if (walkMask.size() >= kPlaneSize)
			_walkMask[i] = (walkMask[i >> 3] >> (7 - (i & 7))) & 1;
		if (farMask.size() >= kPlaneSize)
			_farMask[i] = (farMask[i >> 3] >> (7 - (i & 7))) & 1;
	}
}

void Background::loadPlanes(const byte *data, uint size) {
	const uint planes = MIN<uint>(size / kPlaneSize, 8);
	for (uint i = 0; i < kScreenWidth * kScreenHeight; ++i) {
		const byte bit = 0x80 >> (i & 7);
		byte color = 0;
		for (uint p = 0; p < MIN<uint>(planes, kColorPlanes); ++p) {
			if (data[p * kPlaneSize + (i >> 3)] & bit)
				color |= 1 << p;
		}
		_pixels[i] = color;
		_farMask[i] = planes > 6 && (data[6 * kPlaneSize + (i >> 3)] & bit) ? 1 : 0;
		_walkMask[i] = planes > 7 && (data[7 * kPlaneSize + (i >> 3)] & bit) ? 1 : 0;
	}
}

bool Background::loadTiles(const SceneData &scene, uint32 map) {
	enum { kTilesX = 20, kTilesY = 12, kTileSize = 192, kTileMaskSize = 32, kMapHeader = 8 };
	const ByteArray &file = scene.file();
	// Wide scenes use this function number and 16-bit tile numbers
	const bool wide = scene.headerWord(0x30) != 0xa2;
	const uint entrySize = wide ? 2 : 1;
	const uint32 mapPos = scene.filePos(map) + kMapHeader;
	const uint32 tilePos = scene.filePos(scene.headerLong(0x0c));
	uint32 maskPos = scene.filePos(scene.headerLong(0x10));

	if (mapPos + kTilesX * kTilesY * entrySize > file.size())
		return false;

	ByteArray unpackedMasks;
	if (isRNC(file, maskPos)) {
		unpackedMasks = unpackRNC(file, maskPos);
		maskPos = 0;
	}
	const ByteArray &masks = unpackedMasks.empty() ? file : unpackedMasks;

	if (!wide) {
		// All screens of the scene share this backdrop
		const uint32 kBackdrop = 0x70bc;
		if (scene.filePos(kBackdrop) + kPlaneSize * kColorPlanes > file.size())
			return false;
		loadPlanes(&file[scene.filePos(kBackdrop)], kPlaneSize * kColorPlanes);
	}
	// The lines below the last tiles are free
	const uint blockedLines = wide ? (uint)kScreenHeight : 168;
	for (uint i = 0; i < ARRAYSIZE(_walkMask); ++i)
		_walkMask[i] = i < blockedLines * kScreenWidth;

	for (int ty = 0; ty < kTilesY; ++ty) {
		for (int tx = 0; tx < kTilesX; ++tx) {
			const uint32 entry = mapPos + (ty * kTilesX + tx) * entrySize;
			const uint tile = wide ? READ_BE_UINT16(&file[entry]) : file[entry];
			const uint32 src = tilePos + tile * kTileSize, mask = maskPos + tile * kTileMaskSize;
			if (!tile || src + kTileSize > file.size() || mask + kTileMaskSize > masks.size())
				continue;

			for (int y = 0; y < 16 && ty * 16 + y < kScreenHeight; ++y) {
				for (int x = 0; x < 16; ++x) {
					const int bytePos = y * 2 + (x >> 3), bit = 7 - (x & 7);
					const int dst = (ty * 16 + y) * kScreenWidth + tx * 16 + x;
					byte color = 0;
					for (int p = 0; p < kColorPlanes; ++p)
						color |= ((file[src + p * 32 + bytePos] >> bit) & 1) << p;
					if (color)
						_pixels[dst] = color;
					_walkMask[dst] = ((masks[mask + bytePos] >> bit) & 1) ^ 1;
				}
			}
		}
	}
	return true;
}

void Background::mirror(const Common::Rect &area) {
	byte *const layers[] = { _pixels, _farMask, _walkMask };
	Common::Rect r(area);
	r.clip(Common::Rect(kScreenWidth, kScreenHeight));
	const bool whole = r.width() == kScreenWidth;
	for (int i = 0; i < ARRAYSIZE(layers); ++i) {
		for (int y = r.top; y < r.bottom; ++y) {
			byte *row = layers[i] + y * kScreenWidth;
			for (int x = r.left; x < (whole ? kScreenWidth / 2 : (int)r.right); ++x) {
				byte &other = row[kScreenWidth - 1 - x];
				if (whole)
					SWAP(row[x], other);
				else
					other = row[x];
			}
		}
	}
}

void Background::drawStrip(int left, int top, int height, byte planes, const byte *data) {
	for (int p = 0; p < kColorPlanes; ++p) {
		if (!(planes & (1 << p)))
			continue;
		for (int y = top; y < top + height; ++y, data += 2) {
			const uint16 line = READ_BE_UINT16(data);
			for (int x = 0; x < 16; ++x) {
				if (left + x < 0 || left + x >= kScreenWidth || y < 0 || y >= kScreenHeight)
					continue;
				byte &pixel = _pixels[y * kScreenWidth + left + x];
				pixel = (pixel & ~(1 << p)) | (((line >> (15 - x)) & 1) << p);
			}
		}
	}
}

void Background::copyFrom(const byte *canvas, const Common::Rect &area) {
	for (int y = area.top; y < area.bottom; ++y)
		memcpy(&_pixels[y * kScreenWidth + area.left], &canvas[y * kScreenWidth + area.left], area.width());
}

void Background::addObstacle(const Frame &frame, int left, int top, int firstRow) {
	// The original draws the shape twice, two lines apart
	for (int copy = 0; copy <= 2; copy += 2) {
		for (int y = firstRow; y < frame.height; ++y) {
			for (int x = 0; x < frame.width; ++x) {
				const int dstX = left + x, dstY = top + y + copy;
				if (frame.pixels[y * frame.width + x] != kTransparent && dstX >= 0 && dstX < kScreenWidth && dstY >= 0 && dstY < kScreenHeight)
					_walkMask[dstY * kScreenWidth + dstX] = 1;
			}
		}
	}
}

void Background::addShape(byte *mask, const Frame &frame, int left, int top) {
	for (int y = 0; y < frame.height; ++y) {
		for (int x = 0; x < frame.width; ++x) {
			const int dstX = left + x, dstY = top + y;
			if (frame.pixels[y * frame.width + x] != kTransparent && dstX >= 0 && dstX < kScreenWidth && dstY >= 0 && dstY < kScreenHeight)
				mask[dstY * kScreenWidth + dstX] = 1;
		}
	}
}

bool BackgroundAnimations::replace(const ByteArray &data) {
	if (data.empty() || data.size() > _data.size())
		return false;
	memset(&_data[0], 0, _data.size());
	memcpy(&_data[0], &data[0], data.size());
	return true;
}

bool Background::load(const SceneData &scene, uint32 map) {
	clear();
	if (map)
		return loadTiles(scene, map);

	return loadPicture(scene, scene.headerLong(0x0c));
}

bool Background::loadPicture(const SceneData &scene, uint32 pos) {
	const ByteArray image = unpackRNC(scene.file(), scene.filePos(pos));
	if (image.size() < kPlaneSize * kColorPlanes)
		return false;
	loadPlanes(&image[0], image.size());
	return true;
}

PlaneAnimation::PlaneAnimation(const ByteArray &data, uint32 pos) : _data(data), _pos(pos + 6), _frameCount(0) {
	if (_pos <= data.size() && READ_BE_UINT32(&data[pos]) == MKTAG('S', 'T', 'R', 'P'))
		_frameCount = READ_BE_UINT16(&data[pos + 4]) + 2;
	else
		warning("An animation is missing");
}

void PlaneAnimation::drawFrame(ByteArray &planes) {
	enum { kColumns = kScreenWidth / 8, kEmptyFrame = 32 };
	const uint32 start = (_pos + 1) & ~1;
	if (start + kPlanes * 4 > _data.size())
		return;

	bool changed = false;
	for (int plane = 0; plane < kPlanes; ++plane) {
		const uint32 offset = READ_BE_UINT32(&_data[start + plane * 4]);
		if (!offset)
			continue;
		changed = true;
		uint32 src = start + offset;
		for (int column = 0; column < kColumns; ++column) {
			int y = 0;
			// Reading after the end gives nothing
			#define NEXT_BYTE() (src < _data.size() ? _data[src++] : 0)
			for (int left = NEXT_BYTE(); left > 0; --left) {
				const byte code = NEXT_BYTE();
				if (code && !(code & 0x80)) {
					y += code;
					continue;
				}
				const int length = code ? code & 0x7f : NEXT_BYTE();
				byte value = code ? 0 : NEXT_BYTE();
				for (int i = 0; i < length; ++i, ++y) {
					if (code)
						value = NEXT_BYTE();
					if (y < kScreenHeight)
						planes[plane * kPlaneSize + y * kColumns + column] = value;
				}
			}
			#undef NEXT_BYTE
		}
		_pos = src;
	}
	if (!changed)
		_pos = start + kEmptyFrame;
}

void PlaneAnimation::convert(const ByteArray &planes, int planeCount, byte *pixels) {
	for (int i = 0; i < kScreenWidth * kScreenHeight; ++i) {
		pixels[i] = 0;
		for (int plane = 0; plane < planeCount; ++plane) {
			if (planes[plane * kPlaneSize + (i >> 3)] & (0x80 >> (i & 7)))
				pixels[i] |= 1 << plane;
		}
	}
}

} // End of namespace Universe
