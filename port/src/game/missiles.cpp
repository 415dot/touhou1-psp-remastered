#include "world.hpp"

// Missiles fly in straight lines until they reach the playfield edges, where
// they burst over two frames and play the laser sound effect.

namespace {

constexpr int LEFT_MIN = PLAYFIELD_LEFT;
constexpr int TOP_MIN = PLAYFIELD_TOP;
constexpr int LEFT_MAX = (PLAYFIELD_RIGHT - Missile::SIZE);
constexpr int TOP_MAX = (PLAYFIELD_BOTTOM - 1);

// Modern change: about two thirds of the original's 31x39 hit area.
constexpr int HIT_LEFT = -2;
constexpr int HIT_RIGHT = 19;
constexpr int HIT_TOP = 0;
constexpr int HIT_BOTTOM = 26;

}

void World::missiles_add(int left, int top, int vx, int vy) {
	for (auto &m : missiles) {
		if (m.state != Missile::State::FREE) {
			continue;
		}
		m.state = Missile::State::MOVING;
		m.hit_frame = 0;
		m.left = m.left_before = to_subpixels(left);
		m.top = m.top_before = to_subpixels(top);
		m.vx = vx;
		m.vy = vy;
		return;
	}
}

void World::missiles_clear() {
	for (auto &m : missiles) {
		m = {};
	}
}

void World::missiles_update() {
	for (int i = 0; i < MISSILES; i++) {
		Missile &m = missiles[i];
		if (m.state == Missile::State::FREE) {
			continue;
		}
		m.left_before = m.left;
		m.top_before = m.top;
		if (m.state == Missile::State::MOVING) {
			m.left += m.vx;
			m.top += m.vy;
			const int px = to_pixel(m.left);
			const int py = to_pixel(m.top);
			if ((px < LEFT_MIN) || (px > LEFT_MAX) || (py < TOP_MIN) || (py > TOP_MAX)) {
				m.state = Missile::State::HIT;
				m.hit_frame = 0;
				if (px < LEFT_MIN) {
					m.left = to_subpixels(LEFT_MIN);
				} else if (px > LEFT_MAX) {
					m.left = to_subpixels(LEFT_MAX);
				}
				if (py < TOP_MIN) {
					m.top = to_subpixels(TOP_MIN);
				} else if (py > TOP_MAX) {
					m.top = to_subpixels(PLAYFIELD_BOTTOM - (Missile::SIZE / 2));
				}
			}
		} else if ((i % 2) == int(progress.frame & 1)) {
			if (++m.hit_frame >= 2) {
				m.state = Missile::State::FREE;
				play_sound(SOUND_LASER);
			}
		}
	}
	if (player.invincible) {
		return;
	}
	for (const auto &m : missiles) {
		if (m.state == Missile::State::FREE) {
			continue;
		}
		const int dx = (to_pixel(m.left) - player.left);
		const int dy = (to_pixel(m.top) - Player::TOP);
		if ((dx >= HIT_LEFT) && (dx < HIT_RIGHT) && (dy >= HIT_TOP) && (dy < HIT_BOTTOM)) {
			hit = true;
			return;
		}
	}
}
