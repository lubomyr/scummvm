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

#ifndef UNIVERSE_WALKER_H
#define UNIVERSE_WALKER_H

#include "common/array.h"
#include "common/rect.h"

namespace Universe {

class UniverseEngine;
struct Object;

/**
 * Walks the hero to where the player clicked, around obstacles. Follows the
 * original closely, so that he takes the same ways.
 *
 * Directions are 0-31: 0 is away from the viewer, 8 is right.
 */
class Walker {
private:
	enum { kNoDirection = -1 };

	UniverseEngine *_vm;

	Common::Point _click;
	bool _clicked;
	int _keyDirection;		// From the arrow keys

	Common::Point _target;
	Common::Point _goal;
	Common::Point _lastCell;	// To notice double clicks
	bool _needRoute;
	bool _following;		// Walking along the waypoints
	bool _ignoreMask;		// The waypoint is at the edge of an obstacle
	bool _finalRoute;		// Do not look for another route at the end
	Common::Point _routeStart;	// Where the hero was when the route was made
	Common::Point _waitPos;		// To notice that the hero does not get on
	int _waitCount;
	bool _exactRoute;		// The route is not from the original algorithm
	bool _squeezing;		// Follow an exact route through a narrow place
	bool _exitClicked;
	Common::Rect _clickedExit;
	bool _targetBlocked;
	Common::Array<Common::Point> _route;
	uint _routePos;

	bool _running, _keepRunning;
	bool _blocked;			// The last step was into an obstacle
	bool _walking;
	bool _turnLeft;			// Side to try first at an obstacle
	int _turn, _turnDelay;
	int _stuckCount;
	Common::Point _lastPos;
	uint32 _walkPhase;		// 16.16 fixed point
	uint32 _frames;			// Address of the current walk cycle

	Common::Point heroPos() const;
	Common::Point heroFeet() const;
	bool isBlocked(const Common::Point &pos) const;
	bool heroBlocked() const;
	Common::Point trace(const Common::Point &from, const Common::Point &to, bool stopWhenBlocked) const;
	Common::Point rotate(const Common::Point &vector, int angle) const;

	void setTarget(const Common::Point &target) { setTarget(target, target.y); }
	void setTarget(const Common::Point &target, int clickY);
	bool startWaypoints(int clickY);
	Common::Point freePlace(const Common::Point &pos, const Common::Rect &area) const;
	bool followWaypoints();
	void findRoute();
	int narrowness(const Common::Point &pos) const;
	bool isLineFree(const Common::Point &from, const Common::Point &to, int allowed) const;
	bool findExactRoute();
	bool squeezeThrough();
	void setRoute(const Common::Point &point, bool ignoreMask, bool finalRoute);
	Common::Array<Common::Point> followObstacle(int angle) const;
	void followRoute();
	void stopRoute();
	void steer(int direction);
	bool turn(Object &hero, int direction);
	void step(Object &hero, int direction);
	void move(Object &hero, bool withKeys);
	void updateBehindAreas(Object &hero);

public:
	Walker(UniverseEngine *vm);

	/** Forget everything about the last scene */
	void reset();
	/** Some entrances of the DOS version are a few lines away from where the hero can walk */
	void moveToFloor();
	/** Forget the route, but not the direction */
	void stop();
	void click(const Common::Point &pos) { _click = pos; _clicked = true; }
	void setKeyDirection(int direction) { _keyDirection = direction; }
	/** Go to a place without the control of the player */
	/** Scenes can force clicks to a line where the hero has to stay */
	void walkTo(const Common::Point &pos, bool isClick = false);
	void run() { _running = _keepRunning = true; }
	bool busy() const { return _needRoute || _following; }
	/** The place to go to, before looking for free ground */
	const Common::Point &goal() const { return _goal; }
	bool arrived() const;
	/** Turn a little. Returns true when the hero looks in this direction */
	bool turnTo(Object &hero, int direction);
	void stand(Object &hero);
	/** Start the animation of the waiting hero */
	void idle(Object &hero);
	/** Only follow the route, without exits and clicks */
	void updateRoute(Object &hero);
	/** One of 32 directions */
	int directionTo(const Common::Point &from, const Common::Point &to) const;
	static int distance(const Common::Point &a, const Common::Point &b);
	/** One frame of walking */
	void update(Object &hero);
};

} // End of namespace Universe

#endif
