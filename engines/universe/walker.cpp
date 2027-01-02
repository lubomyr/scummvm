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

#include "universe/objects.h"
#include "universe/universe.h"
#include "universe/walker.h"

namespace Universe {

// Tables of the original program
enum {
	kWalkSpeeds = 0xf4f4,		// By depth, 16.16 fixed point
	kWalkCycles = 0xf574,		// By direction
	kRunSpeeds = 0xf624,
	kRunCycles = 0xf6a4,
	kStandingFrames = 0xf736,
	kDirections = 0xf7d0,
	kCosines = 0xfc82,
	kSines = 0xfb82,
	kOctantFlips = 0x6950,
	kOctantOffsets = 0x6958,
	kExitReach = 12,
	kWaitLimit = 40,
	kIdleFrame = 16			// Position in a walk cycle
};

Walker::Walker(UniverseEngine *vm) : _vm(vm) {
	reset();
}

void Walker::reset() {
	stop();
	_clicked = false;
	_keyDirection = kNoDirection;
	_lastCell = Common::Point(-1, -1);
	_running = _keepRunning = false;
	_blocked = _walking = _turnLeft = false;
	_targetBlocked = false;
	_exitClicked = _exactRoute = _squeezing = false;
	_waitCount = 0;
	_turn = _stuckCount = 0;
	_turnDelay = 0;
	_walkPhase = 0;
	_frames = 0;
}

void Walker::moveToFloor() {
	enum { kReach = 6 };
	_vm->_objects.updateHero();
	const Common::Point pos = heroPos();
	const int distance = _vm->getVar(kVarPerspectiveDistance), rest = distance - _vm->getVar(kVarHeroDepth);
	if (!_vm->_objects.hero().active() || pos.x < 0 || pos.x >= kScreenWidth || rest <= 0)
		return;
	for (int i = 0; i <= kReach * 2; ++i) {
		const int offset = (i & 1) ? (i + 1) / 2 : -i / 2, y = pos.y + offset;
		if (y < 0 || y >= kScreenHeight || isBlocked(Common::Point(pos.x, y)))
			continue;
		const int exact = offset * distance;
		_vm->setVar(kVarHeroY, _vm->getVar(kVarHeroY) + (exact + (exact > 0 ? rest - 1 : exact < 0 ? 1 - rest : 0)) / rest);
		return;
	}
}

void Walker::stop() {
	_needRoute = _following = _ignoreMask = _finalRoute = false;
	_route.clear();
	_routePos = 0;
}

Common::Point Walker::heroPos() const {
	return Common::Point(_vm->getVar(kVarHeroScreenX), _vm->getVar(kVarHeroScreenY));
}

Common::Point Walker::heroFeet() const {
	return Common::Point(_vm->getVar(kVarHeroFeetX), _vm->getVar(kVarHeroFeetY));
}

bool Walker::isBlocked(const Common::Point &pos) const {
	if (pos.x < 0 || pos.x >= kScreenWidth || pos.y < 0)
		return false;
	// Waypoints may lead through places without a mask in the DOS version
	if (_vm->isDOS() && _vm->getVarLong(kVarWaypoints))
		return false;
	return _vm->_background._walkMask[MIN<int>(pos.y, kScreenHeight - 1) * kScreenWidth + pos.x] != 0;
}

bool Walker::heroBlocked() const {
	if (!(_vm->_scene.headerWord(0x2e) & 0xff00))
		return false;
	const int y = _vm->projectY(_vm->getVar(kVarHeroY) + 48, _vm->getVar(kVarHeroDepth)) - 2;
	return y >= 0 && y < kScreenHeight && isBlocked(Common::Point(_vm->getVar(kVarHeroX) + 16, y));
}

int Walker::distance(const Common::Point &a, const Common::Point &b) {
	const int dx = ABS(a.x - b.x), dy = ABS(a.y - b.y);
	return MAX(dx, dy) + MIN(dx, dy) / 2;
}

int Walker::directionTo(const Common::Point &from, const Common::Point &to) const {
	int dx = to.x - from.x, dy = to.y - from.y, octant = 0;
	if (dy < 0) {
		octant += 2;
		dy = -dy;
	}
	if (dx < 0) {
		octant += 4;
		dx = -dx;
	}

	int angle;
	if (dx <= dy)
		angle = (dx << 8) / MAX(dy, 1);
	else
		angle = ((dy << 8) / dx ^ 0xff) + 256;
	angle += _vm->readWord(kOctantOffsets + octant);
	return (((angle ^ _vm->readWord(kOctantFlips + octant)) & 0xffff) >> 6) & 31;
}

/** Go along a line until the mask changes. Returns where that is, or the end of the line */
Common::Point Walker::trace(const Common::Point &from, const Common::Point &to, bool stopWhenBlocked) const {
	const int dx = ABS(to.x - from.x), dy = ABS(to.y - from.y);
	const int stepX = to.x >= from.x ? 1 : -1, stepY = to.y >= from.y ? 1 : -1;
	Common::Point pos = from;
	int error = 0;

	for (int i = MAX(dx, dy); i > 0; --i) {
		if (pos.y < kScreenHeight && isBlocked(pos) == stopWhenBlocked)
			break;
		if (dy >= dx) {
			pos.y += stepY;
			error += dx;
			if (error >= dy) {
				pos.x += stepX;
				error -= dy;
			}
		} else {
			pos.x += stepX;
			error += dy;
			if (error >= dx) {
				pos.y += stepY;
				error -= dx;
			}
		}
	}
	return pos;
}

/** Turn a vector by an angle of 0-511. This also halves it */
Common::Point Walker::rotate(const Common::Point &vector, int angle) const {
	const int cosine = (int16)_vm->readWord(kCosines + angle * 2), sine = (int16)_vm->readWord(kSines + angle * 2);
	return Common::Point((vector.x * cosine + vector.y * sine) >> 16, (vector.y * cosine - vector.x * sine) >> 16);
}

void Walker::setTarget(const Common::Point &target, int clickY) {
	_target = _goal = target;
	_targetBlocked = isBlocked(target);

	const Common::Point cell(target.x >> 3, target.y >> 3);
	_running = _keepRunning = cell == _lastCell;
	_lastCell = cell;
	_needRoute = true;
	_exactRoute = _squeezing = false;
	startWaypoints(clickY);
}

/** Scenes define waypoints between areas that are hard to find a route for */
bool Walker::startWaypoints(int clickY) {
	uint32 entry = _vm->getVarLong(kVarTriggers);
	if (_vm->getVarByte(kVarOnWaypoints) || !entry)
		return false;

	const Common::Point feet = heroFeet();
	for (; _vm->validAddress(entry, 20); entry += 20) {
		int16 area[8];
		for (int i = 0; i < 8; ++i)
			area[i] = _vm->readWord(entry + i * 2);
		// An entry that starts with -2, 0 is for any position of the hero
		const bool anywhere = area[0] == -2 && area[1] == 0;
		if (area[0] < 0 && !anywhere)
			return false;
		if (!anywhere && (feet.x < area[0] || feet.y < area[1] || feet.x > area[2] || feet.y > area[3]))
			continue;
		if (_target.x < area[4] || clickY < area[5] || _target.x > area[6] || clickY > area[7])
			continue;

		_vm->setVarByte(kVarOnWaypoints, 0xff);
		_needRoute = _following = _running = false;

		// Leave out the waypoints before the nearest one
		uint32 waypoint = _vm->readLong(entry + 16);
		int best = 1000;
		while ((int16)_vm->readWord(waypoint) >= 0) {
			const Common::Point pos((int16)_vm->readWord(waypoint), (int16)_vm->readWord(waypoint + 2));
			const int current = distance(feet, pos);
			if (current > best) {
				break;
			}
			best = current;
			waypoint += 4;
		}
		if (best < 1000)
			waypoint -= 4;
		_vm->setVarLong(kVarWaypoints, waypoint);
		return true;
	}
	return false;
}

/** Returns true while the hero is led by waypoints and clicks are ignored */
bool Walker::followWaypoints() {
	const uint32 waypoint = _vm->getVarLong(kVarWaypoints);
	if (!waypoint)
		return false;
	if (_needRoute || _following)
		return true;

	const int16 x = _vm->readWord(waypoint);
	if (x >= 0) {
		const bool keepRunning = _keepRunning;
		// A waypoint must not start the same way again
		_vm->setVarByte(kVarOnWaypoints, 0xff);
		setTarget(Common::Point(x, (int16)_vm->readWord(waypoint + 2)));
		_vm->setVarLong(kVarWaypoints, waypoint + 4);
		_keepRunning = keepRunning;
		return true;
	}

	_vm->setVarLong(kVarWaypoints, 0);
	_vm->setVarByte(kVarOnWaypoints, 0);
	_keepRunning = false;
	if (x != -1) {
		const uint32 routine = _vm->readLong(waypoint + 2);
		if (!routine)
			return false;
		_vm->callRoutine(routine, &_vm->_objects.hero());
	}
	return true;
}

void Walker::setRoute(const Common::Point &point, bool ignoreMask, bool finalRoute) {
	_route.clear();
	_route.push_back(point);
	_routePos = 0;
	_needRoute = false;
	_following = true;
	_ignoreMask = ignoreMask;
	_finalRoute = finalRoute;
}

/** Feel the way along an obstacle, turning away from it by an angle each time */
Common::Array<Common::Point> Walker::followObstacle(int angle) const {
	Common::Array<Common::Point> points;
	Common::Point pos = heroPos();
	for (int i = 0; i < 31; ++i) {
		const Common::Point hit = trace(pos, _target, true);

		// Six steps back towards the start, even if it is nearer
		Common::Point back = hit;
		const int dx = ABS(pos.x - hit.x), dy = ABS(pos.y - hit.y);
		const int stepX = pos.x >= hit.x ? 1 : -1, stepY = pos.y >= hit.y ? 1 : -1;
		int error = 0;
		for (int n = 0; n < 6; ++n) {
			if (dy >= dx) {
				back.y += stepY;
				error += dx;
				if (error >= dy) {
					back.x += stepX;
					error -= dy;
				}
			} else {
				back.x += stepX;
				error += dy;
				if (error >= dx) {
					back.y += stepY;
					error -= dx;
				}
			}
		}
		points.push_back(back);

		pos = back + rotate(back - hit, angle);
		if (pos.x < 0 || pos.x >= kScreenWidth || pos.y < 0 || pos.y >= kScreenHeight || isBlocked(pos) || hit == _target)
			break;
	}
	return points;
}

/** How much a place next to obstacles should be avoided */
int Walker::narrowness(const Common::Point &pos) const {
	static const struct {
		int distance, value;
	} kMargins[] = { { 2, 12 }, { 4, 4 } };
	for (int i = 0; i < ARRAYSIZE(kMargins); ++i) {
		const Common::Point x(kMargins[i].distance, 0), y(0, kMargins[i].distance);
		if (isBlocked(pos + x) || isBlocked(pos - x) || isBlocked(pos + y) || isBlocked(pos - y))
			return kMargins[i].value;
	}
	return 0;
}

/** Whether a line is free and does not come nearer to obstacles than allowed */
bool Walker::isLineFree(const Common::Point &from, const Common::Point &to, int allowed) const {
	const int steps = MAX(ABS(to.x - from.x), ABS(to.y - from.y));
	for (int i = 1; i < steps; ++i) {
		const Common::Point pos(from.x + (to.x - from.x) * i / steps, from.y + (to.y - from.y) * i / steps);
		if (isBlocked(pos) || narrowness(pos) > allowed)
			return false;
	}
	return true;
}

/**
 * The original gives up if both ways around an obstacle lead away from the
 * target, or if the hero is stuck at its edge. This finds the way then, at some distance from obstacles where possible.
 */
bool Walker::findExactRoute() {
	const Common::Point hero = heroPos();
	const Common::Rect screen(kScreenWidth, kScreenHeight);
	if (!screen.contains(hero) || !screen.contains(_target))
		return false;
	const int start = _target.y * kScreenWidth + _target.x, end = hero.y * kScreenWidth + hero.x;
	const byte *mask = _vm->_background._walkMask;

	// Search from the target, so that every place knows the next one on the way there.
	// The places to look at are sorted by the length of the way
	enum { kMaxCost = 16 };
	Common::Array<int> next(kScreenWidth * kScreenHeight, -1), costs(kScreenWidth * kScreenHeight, INT_MAX);
	Common::Array<int> queues[kMaxCost];
	queues[0].push_back(start);
	next[start] = start;
	costs[start] = 0;
	for (int cost = 0, empty = 0; empty < kMaxCost; ++cost) {
		Common::Array<int> &queue = queues[cost % kMaxCost];
		empty = queue.empty() ? empty + 1 : 0;
		for (uint i = 0; i < queue.size(); ++i) {
			const int current = queue[i];
			if (costs[current] != cost)
				continue;
			const int x = current % kScreenWidth, y = current / kScreenWidth;
			static const int8 kSteps[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
			for (int n = 0; n < 8; ++n) {
				const Common::Point pos(x + kSteps[n][0], y + kSteps[n][1]);
				if (!screen.contains(pos))
					continue;
				const int cell = pos.y * kScreenWidth + pos.x;
				if (costs[cell] <= cost + 1 || (mask[cell] && cell != end))
					continue;
				const int newCost = cost + 1 + narrowness(pos);
				if (newCost >= costs[cell])
					continue;
				costs[cell] = newCost;
				next[cell] = current;
				queues[newCost % kMaxCost].push_back(cell);
			}
		}
		queue.clear();
	}
	if (next[end] < 0)
		return false;

	// Only keep the places where he has to turn
	_route.clear();
	Common::Point corner = hero, last = hero;
	int allowed = 0;
	for (int cell = end; cell != start;) {
		cell = next[cell];
		const Common::Point pos(cell % kScreenWidth, cell / kScreenWidth);
		const int narrow = narrowness(pos);
		if (last != corner && !isLineFree(corner, pos, MAX(allowed, narrow))) {
			_route.push_back(last);
			corner = last;
			allowed = 0;
		}
		allowed = MAX(allowed, narrow);
		last = pos;
	}
	_route.push_back(_target);
	_routePos = 0;
	_needRoute = _ignoreMask = _squeezing = false;
	_following = _finalRoute = _exactRoute = true;
	return true;
}

/**
 * The hero cannot go in every direction, and may touch the edge of a narrow
 * place because of that. An exact route is free, so that he can just follow it.
 */
bool Walker::squeezeThrough() {
	if (!_exactRoute || _squeezing)
		return false;
	_squeezing = true;
	return true;
}

void Walker::findRoute() {
	const Common::Point hero = heroPos();
	_routeStart = hero;

	if (_targetBlocked) {
		// Use the nearest free place in the direction of the hero
		_targetBlocked = false;
		_target = trace(_target, heroFeet(), false);
		if (_target == hero || isBlocked(_target)) {
			_needRoute = false;
			return;
		}
	}
	_ignoreMask = false;

	if (_vm->getVarByte(kVarWalkStraight)) {
		setRoute(trace(hero, _target, true), true, true);
		return;
	}

	if (distance(trace(_target, hero, true), hero) <= 2) {
		setRoute(_target, false, _finalRoute);
		return;
	}

	Common::Array<Common::Point> left = followObstacle(448), right = followObstacle(64);
	const int direct = distance(hero, _target);
	const int leftEnd = distance(left.back(), _target), rightEnd = distance(right.back(), _target);
	if (rightEnd >= direct && leftEnd > direct) {
		// Neither side leads nearer
		if (findExactRoute())
			return;
		setRoute(trace(hero, _target, false), _ignoreMask, true);
		return;
	}

	_turnLeft = ABS(leftEnd - rightEnd) < 8 ? left.size() >= right.size() : leftEnd >= rightEnd;
	_route = _turnLeft ? right : left;
	_routePos = 0;
	_needRoute = false;
	_following = true;

	// Stop at the point nearest to the target
	const Common::Point edge = trace(hero, _target, true);
	uint count = _route.size() + 1;
	int best = 1000;
	while (count > 1) {
		const int current = distance(_target, _route[count - 2]);
		if (current > best)
			break;
		best = current;
		--count;
	}
	if (best > distance(edge, _target)) {
		if (!findExactRoute())
			setRoute(edge, isBlocked(edge), true);
	} else {
		_route.resize(MIN(count, _route.size()));
	}
}

void Walker::stopRoute() {
	_vm->setVarByte(kVarOnWaypoints, 0);
	_following = _blocked = _finalRoute = false;
	_stuckCount = 0;
}

void Walker::steer(int direction) {
	_vm->setVar(kVarForcedDirection, direction);
	_vm->setVar(kVarDirection, direction);
}

void Walker::followRoute() {
	if (_needRoute) {
		findRoute();
		return;
	}
	if (!_following)
		return;

	const Common::Point hero = heroPos();
	if (hero.x < -32) {
		stopRoute();
		return;
	}

	if (distance(hero, _waitPos) > 2) {
		_waitPos = hero;
		_waitCount = 0;
	} else if (++_waitCount > kWaitLimit) {
		_waitCount = 0;
		_blocked = false;
		if (!squeezeThrough() && (_exactRoute || !findExactRoute()))
			stopRoute();
		return;
	}

	int remaining = 0;
	for (; _routePos < _route.size(); ++_routePos) {
		if (!_ignoreMask && isBlocked(_route[_routePos])) {
			_routePos = _route.size();
			break;
		}
		remaining = distance(hero, _route[_routePos]);
		if (remaining > 2)
			break;
	}

	if (_routePos >= _route.size()) {
		// The route may only have led around an obstacle
		const bool again = !_finalRoute && distance(hero, _target) > 2;
		if (!again) {
			// Do not give up in a corner if there is a way
			if (_exactRoute || _vm->getVarByte(kVarWalkStraight) || isBlocked(_target) || distance(hero, _target) <= 8 || !findExactRoute())
				stopRoute();
			return;
		}
		_vm->setVarByte(kVarOnWaypoints, 0);
		_following = _blocked = false;
		if (hero == _routeStart) {
			// The same route would be found forever
			if (!findExactRoute())
				stopRoute();
			return;
		}
		const bool keepRunning = _keepRunning;
		setTarget(_target);
		_running = _keepRunning = keepRunning;
		return;
	}

	int direction = _vm->getVar(kVarDirection) & 31;
	const bool near = remaining <= 6;
	if (!near)
		direction = directionTo(hero, _route[_routePos]);

	if (_blocked && (!near || _turnDelay < 0)) {
		// Try directions further and further to the side
		for (int tries = 0; tries < 4; ++tries) {
			_turn += _turnLeft ? 1 : -1;
			direction = (direction + _turn) & 31;
			_vm->setVar(kVarDirection, direction);
			step(_vm->_objects.hero(), direction);
			if (!_blocked) {
				_turn = 0;
				_turnDelay = 4;
				return;
			}

			if (distance(hero, _lastPos) > 4) {
				_stuckCount = 0;
			} else if (++_stuckCount >= 8) {
				_stuckCount = 0;
				if (squeezeThrough() || (!_exactRoute && findExactRoute())) {
					_blocked = false;
					_turn = 0;
					return;
				}
				_vm->setVarByte(kVarOnWaypoints, 0);
				_following = _blocked = false;
				return;
			}
			_lastPos = hero;
		}
		steer(direction);
		_turn = 0;
		_turnLeft = !_turnLeft;
		return;
	}

	--_turnDelay;
	steer(direction);
	if (remaining <= 12)
		_running = false;
}

/** Turn a little. Returns true if the hero has to finish turning before he walks */
bool Walker::turn(Object &hero, int direction) {
	const int current = _vm->getVar(kVarDirection) & 31;
	if (direction == kNoDirection || direction == current)
		return false;

	const int difference = direction - current;
	const bool clockwise = difference > 0 ? difference < 16 : difference <= -16;
	const int next = (current + (clockwise ? 1 : -1)) & 31;
	_vm->setVar(kVarDirection, next);
	if (ABS(difference) >= 3)
		hero.set(Object::kFrame, _vm->readWord(kStandingFrames + ((next >> 1) & 14)));
	return !_walking;
}

void Walker::step(Object &hero, int direction) {
	if (direction == kNoDirection) {
		_walking = false;
		if (_frames) {
			const uint16 idle = _vm->readWord(_frames + kIdleFrame);
			hero.set(Object::kFrame, idle ? idle : _vm->readWord(_frames));
		}
		return;
	}

	_walking = true;
	const int level = _vm->heroScaleLevel() * 4;
	const uint32 speedX = _vm->readLong((_running ? kRunSpeeds : kWalkSpeeds) + level);
	const uint32 speedZ = _running ? 0x20000 : 0x10000;
	const int dirX = (int16)_vm->readWord(kDirections + direction * 4), dirZ = -(int16)_vm->readWord(kDirections + direction * 4 + 2);

	const int32 oldX = _vm->getVarLong(kVarHeroX), oldDepth = _vm->getVarLong(kVarHeroDepth);
	const int32 stepX = (int32)((speedX * ABS(dirX)) >> 2), stepZ = (int32)((speedZ * ABS(dirZ)) >> 2);
	int32 x = oldX + (dirX < 0 ? -stepX : stepX), depth = oldDepth + (dirZ < 0 ? -stepZ : stepZ);
	int moves = 0;

	if (depth != oldDepth) {
		++moves;
		if (depth < 0 || depth >= (127 << 16)) {
			depth = (depth < 0 ? 0 : 127 << 16) | (depth & 0xffff);
			--moves;
		}
	}
	if (x != oldX) {
		++moves;
		// Only the edge ahead of him counts. Some scenes begin with the hero outside of the picture
		if (dirX < 0 ? x < -(12 << 16) : x >= (300 << 16)) {
			x = (x < 0 ? -12 : 300) * 0x10000 + (x & 0xffff);
			--moves;
		}
	}
	_vm->setVarLong(kVarHeroX, x);
	_vm->setVarLong(kVarHeroDepth, depth);

	_blocked = heroBlocked() && !(_squeezing && _following);
	if (_blocked) {
		_vm->setVarLong(kVarHeroX, oldX);
		_vm->setVarLong(kVarHeroDepth, oldDepth);
		moves = 0;
	} else if (moves) {
		_walkPhase += 0x1a000;
	}

	_frames = _vm->readLong((_running ? kRunCycles : kWalkCycles) + (_vm->getVar(kVarDirection) & 28));
	hero.set(Object::kFrame, _vm->readWord(_frames + ((_walkPhase >> 17) & 14)));
	_walkPhase &= 0x1fffff;
	if (!moves) {
		const uint16 idle = _vm->readWord(_frames + kIdleFrame);
		if (idle)
			hero.set(Object::kFrame, idle);
	}
}

/** Exits may be behind an obstacle for the most part. The original then stops the hero far away from them */
Common::Point Walker::freePlace(const Common::Point &pos, const Common::Rect &area) const {
	Common::Point best = pos;
	int bestDistance = isBlocked(pos) ? 1000 : 0;
	for (int y = MAX<int>(area.top, 0); y <= MIN<int>(area.bottom, kScreenHeight - 1); ++y) {
		for (int x = MAX<int>(area.left, 0); x <= MIN<int>(area.right, kScreenWidth - 1); ++x) {
			const Common::Point place(x, y);
			const int current = distance(place, pos);
			if (current < bestDistance && !isBlocked(place)) {
				best = place;
				bestDistance = current;
			}
		}
	}
	return best;
}

void Walker::walkTo(const Common::Point &pos, bool isClick) {
	_finalRoute = false;
	Common::Point target(pos.x + (_vm->getVar(kVarScrollX) & 15), pos.y + (_vm->getVar(kVarScrollY) & 15));
	// Only scenes with more screens below have exits there
	if (_vm->_scene.headerWord(0x28) <= kScreenHeight)
		target.y = MIN<int>(target.y, kScreenHeight - 1);
	// The hero stops up to two lines early, which must not keep him from an exit at the edge
	if (target.y == kScreenHeight - 1)
		target.y += 2;
	const int clickY = target.y;
	if (isClick && _vm->getVar(kVarForcedX))
		target.x = _vm->getVar(kVarForcedX) + (_vm->getVar(kVarScrollX) & 15);
	if (isClick && _vm->getVar(kVarForcedY))
		target.y = _vm->getVar(kVarForcedY) + (_vm->getVar(kVarScrollY) & 15);
	setTarget(target, clickY);
}

bool Walker::arrived() const {
	const Common::Point hero = heroPos();
	return ABS(_goal.x - hero.x) <= 4 && ABS(_goal.y - hero.y) <= 4;
}

bool Walker::turnTo(Object &hero, int direction) {
	if (_vm->getVar(kVarDirection) == direction)
		return true;
	_walking = false;
	turn(hero, direction);
	return false;
}

void Walker::idle(Object &hero) {
	const uint32 kIdleScripts = 0xf746;
	_vm->setVarByte(kVarOnWaypoints, 0);
	hero.setLong(Object::kScript, _vm->readLong(kIdleScripts + ((_vm->getVar(kVarDirection) >> 1) & 12)));
	hero.setLong(Object::kScriptTimer, 0);
}

void Walker::stand(Object &hero) {
	if (!hero.getLong(Object::kScript))
		hero.set(Object::kFrame, _vm->readWord(kStandingFrames + ((_vm->getVar(kVarDirection) >> 1) & 14)));
}

void Walker::move(Object &hero, bool withKeys) {
	int direction = _vm->getVar(kVarForcedDirection);
	_vm->setVar(kVarForcedDirection, kNoDirection);
	if (direction < 0 && withKeys)
		direction = _keyDirection;
	if (!turn(hero, direction))
		step(hero, direction);
}

/** Things in the distance may hide the hero in some areas */
void Walker::updateBehindAreas(Object &hero) {
	const Common::Point feet = heroFeet();
	uint16 flags = hero.get(Object::kFlags) & ~Object::kBehindFar;
	for (uint32 area = _vm->getVarLong(kVarBehindAreas); area && (int16)_vm->readWord(area) >= 0; area += 8) {
		if (feet.x >= (int16)_vm->readWord(area) && feet.y >= (int16)_vm->readWord(area + 2)
				&& feet.x <= (int16)_vm->readWord(area + 4) && feet.y <= (int16)_vm->readWord(area + 6)) {
			flags |= Object::kBehindFar;
			break;
		}
	}
	hero.set(Object::kFlags, flags);
}

void Walker::updateRoute(Object &hero) {
	followRoute();
	updateBehindAreas(hero);
	move(hero, false);
}

void Walker::update(Object &hero) {
	// Clicks belong to the action that the player has chosen
	const bool acting = _vm->getVarLong(kVarMode) != 0, blocked = _vm->getVarByte(kVarInputBlocked) != 0;
	const bool clicked = _clicked && !blocked && !acting;
	_clicked = false;
	// Animations of the hero come first
	if (_vm->getVarByte(kVarHeroLocked) || hero.getLong(Object::kScript))
		return;

	if (!followWaypoints() && clicked) {
		// Exits below the picture belong to its last lines, too
		_exitClicked = _vm->findExit(_click, _clickedExit) || (_click.y >= kScreenHeight - 8 && _click.y < kScreenHeight
			&& _vm->findExit(Common::Point(_click.x, kScreenHeight + 8), _clickedExit));
		walkTo(_exitClicked ? freePlace(_click, _clickedExit) : _click, true);
	}
	followRoute();
	if (!acting || busy() || _vm->getVarByte(kVarOnWaypoints))
		move(hero, !blocked && !acting);
	updateBehindAreas(hero);

	const Common::Point feet = heroFeet();
	const int screenNum = _vm->getVar(kVarScreen);
	const uint32 zones = _vm->getVarLong(kVarExitZones);
	_vm->checkExits(feet);
	// The exits of another screen are not what the player has chosen
	if (_vm->getVar(kVarScreen) != screenNum || _vm->getVarLong(kVarExitZones) != zones)
		_exitClicked = false;
	if (_exitClicked && !busy()) {
		// He may stop a few pixels before the exit that the player has chosen
		_exitClicked = false;
		const Common::Point pos(CLIP(feet.x, _clickedExit.left, _clickedExit.right), CLIP(feet.y, _clickedExit.top, _clickedExit.bottom));
		if (distance(pos, feet) <= kExitReach) {
			// The place on the next screen depends on it. Too far from the edge he would come straight back
			const int x = _vm->getVar(kVarHeroX);
			_vm->setVar(kVarHeroX, x + pos.x - feet.x);
			_vm->checkExits(pos);
			if (_vm->getVar(kVarScreen) == screenNum && !_vm->isLeaving() && _vm->getVar(kVarHeroX) == x + pos.x - feet.x)
				_vm->setVar(kVarHeroX, x);
		}
	}

	if (_keepRunning)
		_running = true;
	else if (!_vm->getVarByte(kVarOnWaypoints))
		_running = false;
}

} // End of namespace Universe
