#include "world.hpp"

namespace {

constexpr int DECAY_FRAMES = 7;

void vanish(Shot &shot) {
	shot.moving = false;
	shot.decay_frame = 1;
}

}

void World::shots_add(int left) {
	if ((left < PLAYFIELD_LEFT) || (left >= PLAYFIELD_RIGHT)) {
		return;
	}
	for (auto &shot : shots) {
		if (!shot.moving && !shot.decay_frame) {
			shot = { true, 0, int16_t(left), int16_t(Player::TOP) };
			play_sound(SOUND_SHOT);
			return;
		}
	}
}

void World::shots_update() {
	for (auto &shot : shots) {
		if (shot.moving) {
			shot.top -= Shot::SPEED;
			const int x = (shot.left - orb.left);
			const int y = (shot.top - orb.top);
			if (
				!orb.in_portal && (x < Orb::W) && (x > -Shot::SIZE) &&
				(y < Orb::H) && (y > -Shot::SIZE)
			) {
				orb.velocity_x = ((x > 8) ? -4 : ((x == 8) ? 0 : 4));
				orb_new_force(Orb::Force::SHOT);
				shot.moving = false;
				// Quirk: every hit moves the orb one more time.
				orb_move_x();
				orb_move_y();
			} else if (shot.top < PLAYFIELD_TOP) {
				shot.moving = false;
			}
		} else if (shot.decay_frame && (++shot.decay_frame > DECAY_FRAMES)) {
			shot.decay_frame = 0;
		}
	}
}

void World::shots_clear() {
	for (auto &shot : shots) {
		shot = {};
	}
}

bool World::shots_hit_pellet(int left, int top) {
	constexpr int SHOT = (Shot::SIZE - 2);
	constexpr int PELLET = (Pellet::SIZE - 2);
	for (auto &shot : shots) {
		const int x = (shot.left - left);
		const int y = (shot.top - top);
		if (
			shot.moving && (x <= PELLET) && (x >= -SHOT) && (y <= PELLET) &&
			(y >= -SHOT)
		) {
			vanish(shot);
			play_sound(SOUND_PELLET_SHOT);
			return true;
		}
	}
	return false;
}

// Shots don't hurt any boss, they only vanish. One does per frame.
void World::shots_hit_boss(int left, int top, int right, int bottom) {
	for (auto &shot : shots) {
		if (
			shot.moving && (shot.left >= left) && (shot.left <= right) &&
			(shot.top >= top) && (shot.top <= bottom)
		) {
			vanish(shot);
			play_sound(SOUND_PELLET_SHOT);
			return;
		}
	}
}
