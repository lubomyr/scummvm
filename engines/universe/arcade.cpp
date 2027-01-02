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

#include "common/util.h"
#include "universe/arcade.h"
#include "universe/universe.h"

namespace Universe {

enum {
	// The machines in the bar
	kBarGameOverPicture = 35994, kBarGameOverPictureCD32 = 36006, kBarDigits = 0x79db4,
	kDigitSize = 8,
	kMaxScore = 100000000
};

void ArcadeGame::Thing::place(int newFrame, int newX, int newY, int newDx, int newDy) {
	frame = newFrame;
	x = newX;
	y = newY;
	dx = newDx;
	dy = newDy;
	timer = 0;
}

void ArcadeGame::Thing::move() {
	if (x >= 656 || x < -352 || y >= 400 || y < -200)
		frame = -1;
	x += dx;
	y += dy;
}

void ArcadeGame::clear() {
	memset(_vm->stage(), 0, kScreenWidth * kScreenHeight);
	if (_vm->isDOS())
		memset(_vm->_canvas, DosGraphics::kReplaced, sizeof(_vm->_canvas));
}

void ArcadeGame::drawSprite(int num, int x, int y) {
	const Frame *frame = num >= kFirstSprite ? _vm->_sprites.get(num) : nullptr;
	if (!frame)
		return;
	Frame dosFrame;
	if (_vm->isDOS()) {
		dosFrame = _vm->_dosGraphics.picture(num);
		frame = &dosFrame;
	}
	const Bitmap canvas(_vm->stage(), kScreenWidth, kScreenHeight);
	for (int row = 0; row < frame->height; ++row) {
		for (int column = 0; column < frame->width; ++column) {
			const byte color = frame->pixels[row * frame->width + column];
			if (color != kTransparent)
				canvas.plot(x + column, y + frame->yOffset + row, _vm->isDOS() ? color : color & 15);
		}
	}
}

/** Bit planes of the whole screen, one after the other */
void ArcadeGame::drawPicture(const ByteArray &data) {
	enum { kPlaneSize = kScreenWidth / 8 * kScreenHeight };
	const uint planes = MIN<uint>(data.size() / kPlaneSize, 4);
	clear();
	if (_vm->isDOS()) {
		if (data.size() >= kScreenWidth * kScreenHeight)
			memcpy(_vm->stage(), &data[0], kScreenWidth * kScreenHeight);
		return;
	}
	for (uint plane = 0; plane < planes; ++plane) {
		for (int i = 0; i < kScreenWidth * kScreenHeight; ++i) {
			if (data[plane * kPlaneSize + (i >> 3)] & (0x80 >> (i & 7)))
				_vm->_canvas[i] |= 1 << plane;
		}
	}
}

/** They only use the first bit plane */
void ArcadeGame::drawDigits(uint32 value, int count, int right) {
	for (int x = right - 8; count > 0; --count, x -= 8, value /= 10) {
		for (int y = 0; y < kDigitSize; ++y) {
			const byte line = _vm->readByte(_digits + value % 10 * kDigitSize + y);
			for (int i = 0; i < 8; ++i) {
				byte &pixel = _vm->stage()[(_digitTop + y) * kScreenWidth + x + i];
				if (_vm->isDOS())
					pixel = ((line >> (7 - i)) & 1) ? DosGraphics::panelColor(1) : pixel;
				else
					pixel = (pixel & ~1) | ((line >> (7 - i)) & 1);
			}
		}
	}
}

bool ArcadeGame::show() {
	drawDigits(_score % kMaxScore, 8, 64);
	drawDigits(MAX(_lives, 0), 4, kScreenWidth);
	return _vm->showGameFrame();
}

bool ArcadeGame::waitForStart(const ByteArray &picture) {
	drawPicture(picture);
	do {
		if (!_vm->showGameFrame())
			return false;
		// The blue button of the CD32 leaves the machine, as the picture says
		if (_vm->isCD32() && _vm->rightClicked())
			return false;
	} while (!_vm->clicked() && !_vm->rightClicked());
	return true;
}

void ArcadeGame::run(uint32 colors, uint32 title) {
	const SceneData &scene = _vm->_scene;
	const bool isDOS = _vm->isDOS();
	const ByteArray titlePicture = isDOS ? _vm->_dosGraphics.archive().read(_dosTitle) : unpackRNC(scene.file(), scene.filePos(title));
	const ByteArray gameOverPicture = isDOS ? _vm->_dosGraphics.archive().read(_dosGameOver) : unpackRNC(scene.file(), scene.filePos(_gameOverPicture));

	uint16 palette[16];
	for (int i = 0; i < ARRAYSIZE(palette); ++i)
		palette[i] = _vm->readWord(colors + i * 2);
	if (!isDOS)
		_vm->_palette.setColors(palette, ARRAYSIZE(palette), _vm->screenFormat());

	while (waitForStart(titlePicture)) {
		_score = 0;
		if (!play())
			break;

		// The last picture stays for a moment
		bool playing = true;
		for (int i = 0; i < 20 && playing; ++i)
			playing = _vm->showGameFrame();
		if (!playing)
			break;

		drawPicture(gameOverPicture);
		drawDigits(_score % kMaxScore, 8, 64);
		do {
			playing = _vm->showGameFrame();
		} while (playing && !_vm->clicked() && !_vm->rightClicked());
		if (!playing)
			break;
	}
}

// Break-In

enum {
	kBrickSprite = 134, kBatSprite = 143, kBallSprite = 144,
	kBatY = 192, kBatWidth = 32, kMaxBatX = 288, kBallStartY = 187, kBallSize = 5, kMaxBallX = 314,
	kMaxBallSpeed = 4, kBricksPerBall = 8,
	kBrickPoints = 100, kBallPoints = 500
};

static const uint32 kLevelList = 0x795f6;	// Positions of the levels after the block of the scene

BreakIn::BreakIn(UniverseEngine *vm) : ArcadeGame(vm, vm->isCD32() ? kBarGameOverPictureCD32 : kBarGameOverPicture, kBarDigits, "SCENE20D.BIN", "SCENE20C.BIN"), _brickCount(0), _ballCount(0), _batX(0), _lastBatX(0),
	_hits(0), _bonus(0), _ballLost(false) {
	memset(_bricks, 0, sizeof(_bricks));
}

void BreakIn::loadLevel(int num) {
	enum { kDosLevels = 989, kDosLevelSize = kColumns * kRows * 2 };
	const ByteArray level = _vm->isDOS() ? _vm->_dosGraphics.sceneData(kDosLevels + num * kDosLevelSize, kDosLevelSize)
		: unpackRNC(_vm->_scene.file(), _vm->_scene.filePos(_vm->readLong(kLevelList + num * 4)));
	_brickCount = 0;
	for (int i = 0; i < kColumns * kRows; ++i) {
		_bricks[i] = (uint)i * 2 + 1 < level.size() ? level[i * 2 + 1] : 0;
		if (_bricks[i])
			++_brickCount;
	}
	for (int i = 0; i < kBallCount; ++i)
		_balls[i] = Ball();
	_batX = _lastBatX = 144;
	updateBat();
	placeBall();
	_ballLost = false;
	_hits = 0;
}

/** A new ball lies on the bat until the player clicks */
void BreakIn::placeBall() {
	_balls[0] = Ball();
	_balls[0].place(kBallSprite, _batX + 14, kBallStartY);
	_ballCount = 1;
	_ballLost = true;
}

void BreakIn::updateBat() {
	_lastBatX = _batX;
	_batX = CLIP<int>(_vm->mouse().x, 0, kMaxBatX);
}

/** Returns the number of the brick at a place after removing it, or 0. There is never one at the first place */
int BreakIn::takeBrick(int x, int y) {
	const int column = x / kBrickWidth, row = y / kBrickHeight;
	if (x < 0 || y < 0 || column >= kColumns || row >= kRows || !_bricks[row * kColumns + column])
		return 0;
	_bricks[row * kColumns + column] = 0;
	++_hits;
	return row * kColumns + column;
}

void BreakIn::hitBat(Ball &ball, int x, int y) {
	const int bottom = y + kBallSize;
	if (ball.dy < 0 || bottom < kBatY || bottom > kBatY + 2 || x + kBallSize < _batX || x > _batX + kBatWidth)
		return;
	ball.dy = -ball.dy;
	ball.y += ball.dy;
	if (!ball.dx)
		ball.dx = 1;

	const int batSpeed = _batX - _lastBatX;
	if (batSpeed)
		ball.dx = CLIP<int>(ball.dx - batSpeed / 2, -kMaxBallSpeed, kMaxBallSpeed);
}

void BreakIn::updateBall(Ball &ball) {
	if (!ball.flying) {
		ball.x = _batX + 14;
		ball.y = kBallStartY;
		if (_vm->clicked()) {
			ball.flying = true;
			ball.dy = -2;
			ball.dx = _vm->getRandomNumber(3);
			if (_vm->getRandomNumber(1))
				ball.dx = -ball.dx;
		}
		return;
	}

	const int x = ball.x;
	int y = ball.y;
	ball.brickV = ball.brickH = 0;
	if (x < 0 || x >= kMaxBallX)
		ball.dx = -ball.dx;
	if (y < 0) {
		ball.dy = -ball.dy;
	} else if (y >= kScreenHeight) {
		ball.frame = -1;
		if (!--_ballCount)
			placeBall();
		return;
	}

	hitBat(ball, x, y);
	if (x >= 0 && y >= 0) {
		const int front = ball.dy < 0 ? y : y + kBallSize;
		// A ball that is partly outside at the right does not hit anything
		if ((x + kBallSize) / kBrickWidth < kColumns) {
			ball.brickV = takeBrick(x, front);
			if (!ball.brickV)
				ball.brickV = takeBrick(x + kBallSize, front);
		}
		if (ball.brickV) {
			ball.dy = -ball.dy;
			y = MAX(y + ball.dy, 0);
		}

		const int side = ball.dx < 0 ? x : x + kBallSize;
		ball.brickH = takeBrick(side, y);
		if (!ball.brickH)
			ball.brickH = takeBrick(side, y + kBallSize);
		if (ball.brickH) {
			ball.dx = -ball.dx;
			if (ball.brickV)
				ball.dy = -ball.dy;
		}
	}

	if (_hits) {
		removeBrick(ball, ball.brickV);
		removeBrick(ball, ball.brickH);
		// Two at once count twice
		_score += _hits == 1 ? kBrickPoints : 2 * kBrickPoints;
	}
	_hits = 0;
}

void BreakIn::removeBrick(Ball &ball, int brick) {
	if (!brick)
		return;
	--_brickCount;
	if (++_bonus == kBricksPerBall) {
		_bonus = 0;
		splitBall(ball);
	}
}

void BreakIn::splitBall(const Ball &ball) {
	for (int i = 0; i < kBallCount; ++i) {
		if (_balls[i].active())
			continue;
		_balls[i] = ball;
		if (ball.brickV)
			_balls[i].dx = -ball.dx;
		if (ball.brickH)
			_balls[i].dy = -ball.dy;
		_balls[i].brickV = _balls[i].brickH = 0;
		++_ballCount;
		_score += kBallPoints;
		return;
	}
}

bool BreakIn::play() {
	_lives = 9;
	_bonus = 0;
	for (int level = 0;; level = (level + 1) % kLevelCount) {
		loadLevel(level);
		// A level that cannot be read must not lead to an endless loop
		if (!_brickCount)
			return false;

		while (_brickCount > 0) {
			clear();
			for (int i = 0; i < kColumns * kRows; ++i) {
				if (_bricks[i])
					drawSprite(kBrickSprite + _bricks[i], i % kColumns * kBrickWidth, i / kColumns * kBrickHeight);
			}
			drawSprite(kBatSprite, _batX, kBatY);
			for (int i = 0; i < kBallCount; ++i) {
				if (_balls[i].active())
					drawSprite(kBallSprite, _balls[i].x, _balls[i].y);
			}
			if (!show())
				return false;

			updateBat();
			for (int i = 0; i < kBallCount; ++i) {
				if (!_balls[i].active())
					continue;
				_balls[i].move();
				updateBall(_balls[i]);
			}

			if (_ballLost) {
				_ballLost = false;
				if (--_lives < 0)
					return true;
				// The original keeps both in the same place, so there are some points for the next ball
				_hits = _lives;
			}
		}
	}
}

// Invaders

enum {
	kAlienSprite = 145, kShipSprite = 157, kShotSprite = 158, kBombSprite = 160, kPointsSprite = 161,
	kExplosionSprite = 168, kSaucerSprite = 169, kSaucerPointsSprite = 171,
	kShipY = 184, kMaxShipX = 304, kExplosionTime = 32, kPointsTime = 15,
	kFraction = 0x10000, kSpeedStep = 0x4000, kFasterStep = 0x2000, kStepDistance = 4 * kFraction, kMaxAlienSpeed = 8
};

Invaders::Invaders(UniverseEngine *vm) : ArcadeGame(vm, vm->isCD32() ? kBarGameOverPictureCD32 : kBarGameOverPicture, kBarDigits, "SCENE20B.BIN", "SCENE20C.BIN"), _alienCount(0), _blockX(0), _speed(0), _firstSpeed(0), _blockY(0),
	_step(0), _stepTime(0), _untilFaster(0), _killsPerSpeed(0), _shipHit(false), _crashed(false) {
	memset(_aliens, 0, sizeof(_aliens));
}

void Invaders::startWave() {
	memset(_aliens, true, sizeof(_aliens));
	_alienCount = kColumns * kRows;
	_firstSpeed += kSpeedStep;
	_speed = _firstSpeed;
	_blockX = 64 * kFraction;
	_blockY = 16;
	_step = 0;
	_stepTime = 0;
	_untilFaster = _killsPerSpeed = 9;
	_shot = _saucer = _points = _bomb = Thing();
	_ship.place(kShipSprite, CLIP<int>(_vm->mouse().x, 0, kMaxShipX), kShipY);
	_shipHit = _crashed = false;
}

void Invaders::drawAliens() {
	for (int row = 0; row < kRows; ++row) {
		for (int column = 0; column < kColumns; ++column) {
			if (_aliens[row][column])
				drawSprite(kAlienSprite + row * 2 + _step, _blockX / kFraction + column * kCellSize, _blockY + row * kCellSize);
		}
	}
}

void Invaders::updateBlock() {
	_blockX += _speed;
	_stepTime -= ABS(_speed);
	if (_stepTime < 0) {
		_stepTime = kStepDistance;
		_step ^= 1;
	}

	// The columns at the sides may be empty
	int first = kColumns, last = -1;
	for (int column = 0; column < kColumns; ++column) {
		for (int row = 0; row < kRows; ++row) {
			if (_aliens[row][column]) {
				first = MIN(first, column);
				last = column;
			}
		}
	}
	const int left = (_blockX >> 16) + first * kCellSize;
	if (left < 0 || left + (last - first + 1) * kCellSize >= kScreenWidth) {
		_speed = -_speed;
		_blockY += 4;
	}

	if (!_bomb.active() && !_vm->getRandomNumber(15))
		dropBomb();
}

/** One of the first eight aliens in the lowest row lets it fall */
void Invaders::dropBomb() {
	int row = kRows - 1;
	for (; row >= 0; --row) {
		int count = 0;
		for (int column = 0; column < kColumns; ++column)
			count += _aliens[row][column];
		if (count)
			break;
	}
	if (row < 0)
		return;

	int left = _vm->getRandomNumber(7), chosen = 0;
	for (int column = 0; column < kColumns && left >= 0; ++column) {
		if (_aliens[row][column]) {
			chosen = column;
			--left;
		}
	}
	_bomb.place(kBombSprite, (_blockX >> 16) + chosen * kCellSize, _blockY + (row + 1) * kCellSize, 0, 2);
}

bool Invaders::hitAlien(int x, int y, int &column, int &row) {
	x += 8 - (_blockX >> 16);
	y += 2 - _blockY;
	if (x < 0 || y < 0)
		return false;
	column = x / kCellSize;
	row = y / kCellSize;
	return column < kColumns && row < kRows && _aliens[row][column];
}

void Invaders::killAlien(int column, int row) {
	_aliens[row][column] = false;
	--_alienCount;
	_score += (kRows - row) * 100;
	// The original always shows the points at the left side of the block
	_points.place(kPointsSprite + kRows - row, _blockX >> 16, _blockY + row - 12);

	if (_alienCount && --_untilFaster < 0) {
		_untilFaster = _killsPerSpeed--;
		speedUp();
	}
	if (_alienCount && !_saucer.active() && !_vm->getRandomNumber(7))
		_saucer.place(kSaucerSprite, 0, 0, 4);
}

void Invaders::speedUp() {
	const int step = _killsPerSpeed < 0 ? -_killsPerSpeed * kFasterStep : (int)kFasterStep;
	if (ABS(_speed) < kMaxAlienSpeed * kFraction)
		_speed += _speed < 0 ? -step : step;
}

void Invaders::updateShip() {
	if (_ship.frame == kExplosionSprite) {
		if (++_ship.timer > kExplosionTime)
			_ship.frame = kShipSprite;
		return;
	}

	int column, row;
	_ship.x = CLIP<int>(_vm->mouse().x, 0, kMaxShipX);
	if (hitAlien(_ship.x, _ship.y, column, row))
		_crashed = true;
	if (_vm->clicked() && !_shot.active())
		_shot.place(kShotSprite, _ship.x, _ship.y, 0, -4);
}

void Invaders::updateShot() {
	int column, row;
	_shot.move();
	_shot.frame = kShotSprite + (++_shot.timer & 1);
	if (_shot.y < 0) {
		_shot.frame = -1;
	} else if (hitAlien(_shot.x, _shot.y, column, row)) {
		_shot.frame = -1;
		killAlien(column, row);
	}
}

void Invaders::updateSaucer() {
	++_saucer.timer;
	if (!_saucer.dx) {
		// It has been hit
		if (_saucer.timer == 12)
			_saucer.frame = kSaucerPointsSprite;
		else if (_saucer.timer == 48)
			_saucer.frame = -1;
		return;
	}

	_saucer.frame = kSaucerSprite + _saucer.timer / 3 % 2;
	_saucer.move();
	const int x = _shot.x + 8 - _saucer.x, y = _shot.y + 2 - _saucer.y;
	if (_saucer.active() && _shot.active() && x >= 0 && x <= 16 && y >= 0 && y <= 16) {
		_saucer.dx = 0;
		_saucer.frame = kExplosionSprite;
		_saucer.timer = 0;
	}
}

void Invaders::updateBomb() {
	_bomb.move();
	_bomb.frame = kBombSprite + (++_bomb.timer & 1);
	const int x = _bomb.x + 8 - _ship.x, y = _bomb.y + 12 - _ship.y;
	if (x >= 0 && x <= 16 && y >= 0 && y <= 12 && _ship.frame != kExplosionSprite) {
		_ship.frame = kExplosionSprite;
		_ship.timer = 0;
		_shipHit = true;
	}
	if (_bomb.y >= kScreenHeight)
		_bomb.frame = -1;
}

void Invaders::step() {
	updateBlock();
	updateShip();
	if (_shot.active())
		updateShot();
	if (_saucer.active())
		updateSaucer();
	if (_points.active() && ++_points.timer == kPointsTime)
		_points.frame = -1;
	if (_bomb.active())
		updateBomb();
}

bool Invaders::play() {
	_lives = 5;
	_firstSpeed = 0;
	startWave();
	for (;;) {
		clear();
		drawAliens();
		const Thing *things[] = { &_ship, &_shot, &_saucer, &_points, &_bomb };
		for (int i = 0; i < ARRAYSIZE(things); ++i) {
			if (things[i]->active())
				drawSprite(things[i]->frame, things[i]->x, things[i]->y);
		}
		if (_crashed || _lives < 0)
			return true;
		if (!show())
			return false;

		step();
		if (_shipHit) {
			_shipHit = false;
			--_lives;
		}
		if (!_alienCount)
			startWave();
	}
}

// The maze

enum {
	// Positions after the block of the scene
	kMazeTiles = 37554, kMazeGameOverPicture = 42840, kMazeGameOverPictureCD32 = 42706,
	// Memory of the scene
	kMazeDigits = 0x790c4, kMazeLevels = 0x79164,

	kCellDot = 11, kCellPower = 12,
	kHeroSprite = 144, kGhostSprite = 160, kHomeSprite = 162, kEatenSprite = 164, kScaredSprite = 165,
	kHomeX = 144, kHomeY = 80, kHeroStartX = 144, kHeroNextX = 128, kHeroStartY = 160,
	kPowerTime = 512, kEatenTime = 16, kMaxGhostsOut = 4, kLastX = 304,
	kDotPoints = 100, kGhostPoints = 1000, kMazeTileBytes = 128
};

GhostMaze::GhostMaze(UniverseEngine *vm) : ArcadeGame(vm, vm->isCD32() ? kMazeGameOverPictureCD32 : kMazeGameOverPicture, kMazeDigits, "TITLE42.BIN", "OVER42.BIN", kRows * kTileSize), _dotCount(0), _heroSteps(0),
	_wishX(0), _wishY(0), _ghostsOut(0), _untilGhost(0), _power(0), _level(0), _frame(0), _caught(false) {
	memset(_cells, 0, sizeof(_cells));
	memset(_maze, 0, sizeof(_maze));
	if (vm->isDOS())
		vm->_dosGraphics.loadPictures("SCENE421.MCV", _dosTiles);
	else
		_tiles = unpackRNC(vm->_scene.file(), vm->_scene.filePos(kMazeTiles));
}

void GhostMaze::loadLevel() {
	enum { kLevelHeader = 8, kPlanes = 4 };
	enum { kDosLevels = 1033, kDosLevelSize = kColumns * kRows };
	const bool isDOS = _vm->isDOS();
	const ByteArray dosLevel = isDOS ? _vm->_dosGraphics.sceneData(kDosLevels + _level * kDosLevelSize, kDosLevelSize) : ByteArray();
	const ByteArray &file = isDOS ? dosLevel : _vm->_scene.file();
	const uint32 pos = isDOS ? 0 : _vm->_scene.filePos(_vm->readLong(kMazeLevels + _level * 4)) + kLevelHeader;

	_dotCount = 0;
	memset(_maze, 0, sizeof(_maze));
	for (int i = 0; i < kColumns * kRows; ++i) {
		_cells[i] = pos + i < file.size() ? file[pos + i] : 0;
		if (_cells[i] == kCellDot || _cells[i] == kCellPower)
			++_dotCount;

		byte *dst = &_maze[(i / kColumns * kColumns * kTileSize + i % kColumns) * kTileSize];
		if (_cells[i] < _dosTiles.size()) {
			const Frame &tile = _dosTiles[_cells[i]];
			for (uint p = 0; p < tile.pixels.size() && tile.width == kTileSize && tile.height == kTileSize; ++p) {
				if (tile.pixels[p] != kTransparent)
					dst[p / kTileSize * kColumns * kTileSize + p % kTileSize] = tile.pixels[p];
			}
		}
		const uint32 tile = _cells[i] * kMazeTileBytes;
		if (tile + kMazeTileBytes > _tiles.size())
			continue;
		for (int plane = 0; plane < kPlanes; ++plane) {
			for (int y = 0; y < kTileSize; ++y) {
				const uint16 line = READ_BE_UINT16(&_tiles[tile + (plane * kTileSize + y) * 2]);
				for (int x = 0; x < kTileSize; ++x)
					dst[y * kColumns * kTileSize + x] |= ((line >> (15 - x)) & 1) << plane;
			}
		}
	}

	_wishX = _wishY = 0;
	for (int i = 0; i < kGhostCount; ++i)
		_ghosts[i].frame = -1;
	_ghostsOut = _untilGhost = 0;
	placeHero(kHeroStartX);
}

void GhostMaze::placeHero(int x) {
	_hero.place(kHeroSprite, x, kHeroStartY, 1, 0);
}

void GhostMaze::draw() {
	clear();
	memcpy(_vm->stage(), _maze, sizeof(_maze));
	drawSprite(_hero.frame, _hero.x, _hero.y);
	drawSprite(kHomeSprite + ((_frame >> 3) & 1), kHomeX, kHomeY);
	for (int i = 0; i < kGhostCount; ++i) {
		const Ghost &ghost = _ghosts[i];
		if (!ghost.active())
			continue;
		if (ghost.state == kEaten)
			drawSprite(kEatenSprite, ghost.x, ghost.y);
		else if (ghost.state == kScared)
			drawSprite(kScaredSprite + ((_frame >> 1) & 1), ghost.x, ghost.y);
		else
			drawSprite(kGhostSprite + ((_frame >> 2) & 1), ghost.x, ghost.y);
	}
}

/** Whether something in the middle of a tile can go to the next one. Tiles with power do not count, as in the original */
bool GhostMaze::isFree(const Thing &thing, int dx, int dy) const {
	const int x = (thing.x >> 4) + dx, y = (thing.y >> 4) + dy;
	if (x < 0 || x >= kColumns || y < 0 || y >= kRows)
		return false;
	const byte cell = _cells[y * kColumns + x];
	return !cell || cell == kCellDot;
}

/** Whatever reaches a wall goes back */
void GhostMaze::turnAtWalls(Thing &thing) const {
	if (thing.x < 0 || thing.x >= kLastX)
		return;
	const int x = (thing.x >> 4) + (thing.dx > 0 ? 1 : 0), y = (thing.y >> 4) + (thing.dy > 0 ? 1 : 0);
	if (x >= kColumns || y < 0 || y >= kRows)
		return;
	const byte cell = _cells[y * kColumns + x];
	if (cell && cell != kCellDot && cell != kCellPower) {
		thing.dx = -thing.dx;
		thing.dy = -thing.dy;
	}
}

/** The tunnels lead to the other side */
void GhostMaze::wrap(Thing &thing) {
	const int kWay = 352;
	if (thing.x <= -16)
		thing.x += kWay;
	else if (thing.x >= 336)
		thing.x -= kWay;
}

bool GhostMaze::isCentered(const Thing &thing) {
	return !((thing.x | thing.y) & (kTileSize - 1));
}

/** Besides the arrow keys of the original, a click shows the way */
void GhostMaze::readKeys() {
	int x = 0, y = 0;
	if (_vm->keyDown(UniverseEngine::kKeyUp)) {
		y = -1;
	} else if (_vm->keyDown(UniverseEngine::kKeyDown)) {
		y = 1;
	} else if (_vm->keyDown(UniverseEngine::kKeyLeft)) {
		x = -1;
	} else if (_vm->keyDown(UniverseEngine::kKeyRight)) {
		x = 1;
	} else if (_vm->clicked()) {
		const int dx = _vm->mouse().x - _hero.x - kTileSize / 2, dy = _vm->mouse().y - _hero.y - kTileSize / 2;
		if (ABS(dx) > ABS(dy))
			x = dx < 0 ? -1 : 1;
		else
			y = dy < 0 ? -1 : 1;
	}
	if (x || y) {
		_wishX = x;
		_wishY = y;
	}
}

void GhostMaze::updateHero() {
	const int direction = _hero.dx ? (_hero.dx > 0 ? 1 : 3) : (_hero.dy < 0 ? 0 : 2);
	readKeys();
	++_heroSteps;
	_hero.frame = kHeroSprite + direction * 4 + ((_heroSteps >> 2) & 3);

	// He can turn back everywhere, but only turn to the side in the middle of a tile
	if (_hero.x >= 0 && _hero.x < kLastX) {
		if (_wishX && (_hero.dx || (!(_hero.y & 15) && isFree(_hero, _wishX, 0)))) {
			_hero.dx = _wishX;
			_hero.dy = 0;
			_wishX = 0;
		}
		if (_wishY && (_hero.dy || (!(_hero.x & 15) && isFree(_hero, 0, _wishY)))) {
			_hero.dy = _wishY;
			_hero.dx = 0;
			_wishY = 0;
		}
	}
	turnAtWalls(_hero);
	eatDot();
	wrap(_hero);
	if (_power > 0)
		--_power;
}

void GhostMaze::eatDot() {
	if (_hero.x < 0 || _hero.x >= kScreenWidth || !isCentered(_hero))
		return;
	byte &cell = _cells[(_hero.y >> 4) * kColumns + (_hero.x >> 4)];
	if (cell != kCellDot && cell != kCellPower)
		return;
	if (cell == kCellPower) {
		_power = kPowerTime;
		for (int i = 0; i < kGhostCount; ++i) {
			if (_ghosts[i].active() && _ghosts[i].state == kHunting)
				_ghosts[i].state = kScared;
		}
	}
	cell = 0;
	for (int y = 0; y < kTileSize; ++y)
		memset(&_maze[(_hero.y + y) * kColumns * kTileSize + _hero.x], 0, kTileSize);
	--_dotCount;
	_score += kDotPoints;
}

/** The ghosts leave their home one after the other */
void GhostMaze::updateHome() {
	if (--_untilGhost >= 0)
		return;
	_untilGhost = 256 - _level * 16;
	if (_ghostsOut == kMaxGhostsOut)
		return;
	++_ghostsOut;
	for (int i = 0; i < kGhostCount; ++i) {
		if (!_ghosts[i].active()) {
			_ghosts[i].place(kGhostSprite, kHomeX, kHomeY, -1, 0);
			_ghosts[i].state = kHunting;
			break;
		}
	}
}

bool GhostMaze::turnGhost(Ghost &ghost, int direction) const {
	static const int8 kDirections[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
	const int dx = kDirections[direction][0], dy = kDirections[direction][1];
	if (!isFree(ghost, dx, dy))
		return false;
	ghost.dx = dx;
	ghost.dy = dy;
	return true;
}

void GhostMaze::updateGhost(Ghost &ghost) {
	if (ghost.state == kEaten) {
		if (++ghost.timer >= kEatenTime) {
			ghost.frame = -1;
			--_ghostsOut;
			_untilGhost = 64 - _level * 4;
		}
		return;
	}

	const int dx = ghost.dx, dy = ghost.dy;
	turnAtWalls(ghost);
	if (ghost.dx != dx || ghost.dy != dy) {
		for (int i = 0; i < 8; ++i)
			turnGhost(ghost, _vm->getRandomNumber(3));
	}
	if (ghost.x >= 0 && ghost.x < kLastX && isCentered(ghost)) {
		// Sometimes it takes a way to the side
		int direction = ghost.dx ? 0 : 2;
		if (!isFree(ghost, ghost.dx ? 0 : -1, ghost.dx ? -1 : 0))
			++direction;
		if (!_vm->getRandomNumber(1))
			turnGhost(ghost, direction);
	}

	if ((_hero.x >> 4) == (ghost.x >> 4) && (_hero.y >> 4) == (ghost.y >> 4)) {
		if (ghost.state == kScared) {
			ghost.state = kEaten;
			ghost.timer = 0;
			ghost.dx = ghost.dy = 0;
			_score += kGhostPoints;
			return;
		}
		_caught = true;
	}
	wrap(ghost);
	if (!_power)
		ghost.state = kHunting;
}

bool GhostMaze::play() {
	enum { kPause = 20 };
	_lives = 3;
	_power = 0;
	for (_level = 0;; _level = (_level + 1) % kLevelCount) {
		loadLevel();
		// A level that cannot be read must not lead to an endless loop
		if (!_dotCount)
			return false;

		while (_dotCount > 0) {
			++_frame;
			draw();
			if (!show())
				return false;

			_hero.move();
			updateHero();
			updateHome();
			for (int i = 0; i < kGhostCount; ++i) {
				if (!_ghosts[i].active())
					continue;
				_ghosts[i].move();
				updateGhost(_ghosts[i]);
			}

			if (_caught && _dotCount > 0) {
				_caught = false;
				draw();
				for (int i = 0; i < kPause; ++i) {
					if (!show())
						return false;
				}
				for (int i = 0; i < kGhostCount; ++i)
					_ghosts[i].frame = -1;
				_ghostsOut = _untilGhost = 0;
				placeHero(kHeroNextX);
				if (--_lives < 0)
					return true;
			}
		}
		_caught = false;
	}
}

} // End of namespace Universe
