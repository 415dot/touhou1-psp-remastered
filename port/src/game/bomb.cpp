#include "world.hpp"

void World::bomb_start() {
	bomb.active = true;
	bomb.requested = false;
	bomb.frame = 0;
	player.deflecting = true;
	progress.bombs--;
}

void World::bomb_update() {
	const int frame = bomb.frame++;
	player.invincible = true;
	if (frame < Bomb::FRAMES_SIGNS) {
		if ((frame % 10) == 0) {
			pellets_decay();
		}
		if (frame && ((frame % 30) == 0)) {
			play_sound(SOUND_BOMB_SIGNS);
		}
	} else if (frame == Bomb::FRAMES_SIGNS) {
		bomb.damaging = true;
	} else if (frame < Bomb::FRAMES) {
		if ((frame % 10) == 0) {
			play_sound(SOUND_BOMB);
		}
	} else {
		bomb = {};
		player.deflecting = false;
		player.invincible_frames = 100;
	}
}

bool World::bomb_hurts_boss() const {
	return (!progress.lives && bomb.damaging && ((progress.frame % 50) == 0));
}
