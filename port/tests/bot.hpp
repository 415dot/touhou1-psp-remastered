#pragma once

#include <cstdlib>

#include "../src/game/world.hpp"

// Plays for the tests: aims at the orb and dodges a little.
inline uint8_t bot(const World &world) {
	const Orb &orb = world.orb;
	const Player &player = world.player;
	const bool press = ((world.progress.frame % 4) == 0);
	// On crowded card stages, spend a spare bomb once the timer runs low.
	if (
		!world.is_boss_stage() && (world.progress.bombs > 0) && (world.timer < 600) &&
		((world.progress.frame % 120) == 0)
	) {
		return KEY_BOMB;
	}
	// On the last life against a boss, a bomb clears bullets and deals damage.
	if (
		world.is_boss_stage() && (world.progress.lives == 0) && (world.progress.bombs > 0) &&
		!world.boss.invincible && ((world.progress.frame % 60) == 0)
	) {
		return KEY_BOMB;
	}
	uint8_t keys = 0;
	int target = orb.left;
	if (world.is_boss_stage()) {
		// From below, but to the side that sends the orb towards the boss.
		int boss_center = (world.boss.center_x() - (Orb::W / 2));
		if (world.scene_id() == 1) {
			int best_dist = 10000;
			for (const auto &e : world.yuugenmagan.eyes) {
				if (e.hitbox_active && (e.cel != YuugenMagan::HIDDEN)) {
					const int ex = (e.center_x() - (Orb::W / 2));
					const int d = std::abs(ex - orb.left);
					if (d < best_dist) {
						best_dist = d;
						boss_center = ex;
					}
				}
			}
		}
		target += ((orb.left < boss_center) ? -10 : 10);
	} else if (orb.velocity_x == 0) {
		// Nudge a vertically bouncing orb towards remaining cards.
		target += ((world.progress.frame & 1) ? 10 : -10);
	}
	// Step clear of nearby active laser endpoints, Kikuri ripples, or Konngara snakes.
	if (!player.invincible && world.is_boss_stage()) {
		const int px = player.center_x();
		const auto step_away = [&](int hx) {
			if (px < 48) return KEY_RIGHT;
			if (px > 592) return KEY_LEFT;
			return ((px < hx) ? KEY_LEFT : KEY_RIGHT);
		};
		for (const auto &l : world.lasers) {
			if (!l.alive) {
				continue;
			}
			const int ey = (l.end_y >> 8);
			const int ex = (l.end_x >> 8);
			if ((ey > (Player::TOP - 120)) && (std::abs(ex - px) < 32)) {
				return uint8_t(step_away(ex));
			}
		}
		if (world.scene_id() == 1) {
			for (const auto &l : world.yuugenmagan.lines) {
				if (l.active && (l.y2 > (Player::TOP - 100)) && (std::abs(l.x2 - px) < 28)) {
					return uint8_t(step_away(l.x2));
				}
			}
		}
		if ((world.scene_id() == 3) && world.elis.safety_active && (world.elis.safety_frame > 0)) {
			const int cx = (world.elis.safety_target_left + (Player::W / 2));
			if ((px - cx) > 48) return KEY_LEFT;
			if ((cx - px) > 48) return KEY_RIGHT;
		}
		if (world.scene_id() == 4) {
			for (const auto &t : world.kikuri.tears) {
				if ((t.frame > 0) && (t.frame < 60) && (t.top > (Player::TOP - 40))) {
					const int tx = (t.left + (Kikuri::TEAR_W / 2));
					if (std::abs(tx - px) < 38) {
						return uint8_t(step_away(tx));
					}
				}
			}
		}
		if (world.scene_id() == 5) {
			const Sariel &s = world.sariel;
			if (s.flake_phase >= 3) {
				const int fx = (s.flake_x / 16);
				if (std::abs(px - fx) < 42) {
					return uint8_t(step_away(fx));
				}
			}
			for (const auto &b : s.birds) {
				if (b.active && (b.hatch_time == 0) && (b.top > (Player::TOP - 80))) {
					const int bx = int(b.left + 16);
					if (std::abs(bx - px) < 34) {
						return uint8_t(step_away(bx));
					}
				}
			}
			for (const auto &lf : s.leaves) {
				const int ly = (lf.y / 10);
				if ((lf.state == 5) && (ly > (Player::TOP - 80))) {
					const int lx = (lf.x / 10);
					if (std::abs(lx - px) < 28) {
						return uint8_t(step_away(lx));
					}
				}
			}
		}
		if (world.scene_id() == 6) {
			for (const auto &s : world.konngara.snakes) {
				if (s.active && (s.top[0] > (Player::TOP - 110))) {
					const int sx = (s.left[0] + 4);
					if (std::abs(sx - px) < 38) {
						return uint8_t(step_away(sx));
					}
				}
			}
		}
	}
	const int distance = (target - player.left);
	if (distance > 6) {
		keys = KEY_RIGHT;
	} else if (distance < -6) {
		keys = KEY_LEFT;
	}
	const int x = std::abs(orb.left - player.left);
	const bool near = ((orb.top > (Player::TOP - 90)) && (x < 60));
	if (near) {
		return (press ? KEY_STRIKE : 0);
	}
	for (const auto &pellet : world.pellets) {
		const int px = (to_pixel(pellet.left) - player.left - 12);
		const int py = (Player::TOP - to_pixel(pellet.top));
		if (
			(pellet.state == Pellet::State::MOVING) && (std::abs(px) < 20) &&
			(py > -10) && (py < 60)
		) {
			return (press ? KEY_STRIKE : 0);
		}
	}
	return (keys | (press ? KEY_SHOT : 0));
}
