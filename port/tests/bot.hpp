#pragma once

#include <cstdlib>

#include "../src/game/world.hpp"

// Plays for the tests: aims at the orb and dodges a little.
inline uint8_t bot(const World &world) {
	const Orb &orb = world.orb;
	const Player &player = world.player;
	const bool press = ((world.progress.frame % 4) == 0);
	uint8_t keys = 0;
	int target = orb.left;
	if (world.is_boss_stage()) {
		// From below, but to the side that sends the orb towards the boss.
		target += ((orb.left < world.boss.left) ? -10 : 10);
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
