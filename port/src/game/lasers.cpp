#include "world.hpp"

// Shootout lasers grow from an origin toward a target, then detach and travel
// along the same ray until their tail exits the playfield.

namespace {

// Modern change: about two thirds of the original's 20x23 hit area around Reimu.
constexpr int HIT_LEFT = 7;
constexpr int HIT_RIGHT = 21;
constexpr int HIT_TOP = 12;
constexpr int HIT_BOTTOM = 28;

}

void World::lasers_clear() {
	for (auto &laser : lasers) {
		laser = {};
	}
}

void World::lasers_spawn(
	int slot, int ox, int oy, int tx, int ty, int speed_x8,
	uint8_t color, int moveout_at_age, int width
) {
	if ((slot < 0) || (slot >= LASERS) || lasers[slot].alive) {
		return;
	}
	const uint8_t angle = angle_towards(ox, oy, tx, ty);
	Laser &l = lasers[slot];
	l.alive = true;
	l.damaging = true;
	l.width = uint8_t(width);
	l.color = color;
	l.origin_x = l.start_x = l.end_x = (ox * 256);
	l.origin_y = l.start_y = l.end_y = (oy * 256);
	l.step_x = cos256(angle);
	l.step_y = sin256(angle);
	l.extend_speed = (speed_x8 / 8);
	l.moveout_speed = l.extend_speed;
	l.length = 0;
	l.age = 0;
	l.moveout_at_age = moveout_at_age;
}

void World::lasers_update() {
	for (auto &l : lasers) {
		if (!l.alive) {
			continue;
		}
		if (l.age >= l.moveout_at_age) {
			l.start_x += (l.step_x * l.moveout_speed);
			l.start_y += (l.step_y * l.moveout_speed);
			const int sx = (l.start_x >> 8);
			const int sy = (l.start_y >> 8);
			if (
				(sx < PLAYFIELD_LEFT) || (sx >= PLAYFIELD_RIGHT) ||
				(sy < PLAYFIELD_TOP) || (sy >= PLAYFIELD_BOTTOM)
			) {
				l.alive = false;
				continue;
			}
		} else {
			l.length += l.extend_speed;
		}
		l.age++;
		int32_t px = l.start_x;
		int32_t py = l.start_y;
		l.end_x = px;
		l.end_y = py;
		for (int i = 0; i < l.length; i++) {
			const int lx = (px >> 8);
			const int ly = (py >> 8);
			if (
				(lx < PLAYFIELD_LEFT) || (lx > (PLAYFIELD_RIGHT - 2)) ||
				(ly < PLAYFIELD_TOP) || (ly > (PLAYFIELD_BOTTOM - 1))
			) {
				break;
			}
			l.end_x = px;
			l.end_y = py;
			if (!player.invincible && l.damaging) {
				if (
					(lx >= (player.left + HIT_LEFT)) &&
					(lx < (player.left + HIT_RIGHT)) &&
					(ly >= (Player::TOP + HIT_TOP)) &&
					(ly < (Player::TOP + HIT_BOTTOM))
				) {
					hit = true;
				}
			}
			px += l.step_x;
			py += l.step_y;
		}
	}
}
