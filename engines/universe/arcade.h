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

#ifndef UNIVERSE_ARCADE_H
#define UNIVERSE_ARCADE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "universe/graphics.h"
#include "universe/resource.h"

namespace Universe {

class UniverseEngine;

/** A machine in the bar of the Kaleev Way or in a cabin of the liner. The player leaves them with Q or Escape */
class ArcadeGame {
protected:
	enum { kFirstSprite = 111, kFramesPerSecond = 50 };

	/** A moving thing of a game */
	struct Thing {
		int frame, x, y, dx, dy;	// It does not exist if the frame is negative
		int timer;

		Thing() : frame(-1), x(0), y(0), dx(0), dy(0), timer(0) {}
		bool active() const { return frame >= 0; }
		void place(int newFrame, int newX, int newY, int newDx = 0, int newDy = 0);
		/** Move it, and remove it far outside of the picture */
		void move();
	};

	UniverseEngine *_vm;
	uint32 _score;
	int _lives;

	void clear();
	void drawSprite(int num, int x, int y);
	void drawPicture(const ByteArray &data);
	void drawDigits(uint32 value, int count, int right);
	/** Show the picture with the score and the lives. Returns false if the player leaves */
	bool show();

	/** Play until the lives are gone. Returns false if the player leaves */
	virtual bool play() = 0;

private:
	const uint32 _gameOverPicture;	// Position after the block of the scene
	const uint32 _digits;			// In the memory of the scene
	const char *const _dosTitle, *const _dosGameOver;
	const int _digitTop;

	bool waitForStart(const ByteArray &picture);

public:
	/** The DOS version has files with the title and the last picture */
	ArcadeGame(UniverseEngine *vm, uint32 gameOverPicture, uint32 digits, const char *dosTitle, const char *dosGameOver, int digitTop = 0)
		: _vm(vm), _score(0), _lives(0), _gameOverPicture(gameOverPicture), _digits(digits), _dosTitle(dosTitle), _dosGameOver(dosGameOver), _digitTop(digitTop) {}
	virtual ~ArcadeGame() {}

	/** The colors are in the memory of the scene, the title is a position after its block */
	void run(uint32 colors, uint32 title);
};

/** Bricks, a bat and up to seven balls */
class BreakIn : public ArcadeGame {
private:
	enum { kColumns = 20, kRows = 24, kBrickWidth = 16, kBrickHeight = 8, kBallCount = 7, kLevelCount = 5 };

	struct Ball : Thing {
		bool flying;
		int brickV, brickH;	// Bricks that it has hit in this frame from above or below and from the side, or 0

		Ball() : flying(false), brickV(0), brickH(0) {}
	};

	byte _bricks[kColumns * kRows];
	int _brickCount;
	Ball _balls[kBallCount];
	int _ballCount;
	int _batX, _lastBatX;
	int _hits, _bonus;
	bool _ballLost;

	void loadLevel(int num);
	void placeBall();
	void updateBat();
	void updateBall(Ball &ball);
	void hitBat(Ball &ball, int x, int y);
	int takeBrick(int x, int y);
	void removeBrick(Ball &ball, int brick);
	void splitBall(const Ball &ball);

protected:
	bool play() override;

public:
	BreakIn(UniverseEngine *vm);
};

/** Rows of aliens that come down */
class Invaders : public ArcadeGame {
private:
	enum { kColumns = 12, kRows = 6, kCellSize = 16 };

	bool _aliens[kRows][kColumns];
	int _alienCount;
	int32 _blockX, _speed;	// With a fraction of 16 bits
	int32 _firstSpeed;
	int _blockY, _step;
	int32 _stepTime;
	int _untilFaster, _killsPerSpeed;
	Thing _ship, _shot, _saucer, _points, _bomb;
	bool _shipHit, _crashed;

	void startWave();
	void drawAliens();
	void updateBlock();
	void dropBomb();
	void speedUp();
	bool hitAlien(int x, int y, int &column, int &row);
	void killAlien(int column, int row);
	void updateShip();
	void updateShot();
	void updateSaucer();
	void updateBomb();
	void step();

protected:
	bool play() override;

public:
	Invaders(UniverseEngine *vm);
};

/** A maze with dots, and ghosts that can be eaten for a while */
class GhostMaze : public ArcadeGame {
private:
	enum { kColumns = 20, kRows = 12, kTileSize = 16, kGhostCount = 6, kLevelCount = 8 };
	enum GhostState { kHunting, kScared, kEaten };

	struct Ghost : Thing {
		GhostState state;

		Ghost() : state(kHunting) {}
	};

	ByteArray _tiles;
	Common::Array<Frame> _dosTiles;
	byte _cells[kColumns * kRows];
	byte _maze[kColumns * kTileSize * kRows * kTileSize];	// The picture without anything that moves
	int _dotCount;
	Thing _hero;
	int _heroSteps;
	int _wishX, _wishY;		// Where the player wants to go
	Ghost _ghosts[kGhostCount];
	int _ghostsOut, _untilGhost;
	int _power;				// Time until the ghosts hunt again
	int _level;
	int _frame;
	bool _caught;

	void loadLevel();
	void placeHero(int x);
	void draw();
	bool isFree(const Thing &thing, int dx, int dy) const;
	void turnAtWalls(Thing &thing) const;
	static void wrap(Thing &thing);
	static bool isCentered(const Thing &thing);
	void readKeys();
	void updateHero();
	void eatDot();
	void updateHome();
	bool turnGhost(Ghost &ghost, int direction) const;
	void updateGhost(Ghost &ghost);

protected:
	bool play() override;

public:
	GhostMaze(UniverseEngine *vm);
};

} // End of namespace Universe

#endif
