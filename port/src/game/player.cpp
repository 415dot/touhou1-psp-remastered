#include "world.hpp"

namespace {

constexpr int DASH_SPEED = 4;
constexpr int SLIDE_SPEED = 6;
constexpr int FLIP_KICK_SPEED = 2;

constexpr int SWING_FRAMES = 23;
constexpr int SWING_REPEL_END = 21;
constexpr int SLIDE_FRAMES = 12;
constexpr int SLIDE_COMBO_FRAME = 5;
constexpr int FLIP_KICK_FRAMES = 28;
constexpr int FLIP_KICK_COMBO_FRAME = 20;
constexpr int SLIDE_KICK_FRAMES = 13;
constexpr int SHOT_COMBO_FRAMES = 19;
constexpr int SPECIALS_MAX = 3;

// How long a swing pushes pellets away.
constexpr int DEFLECT_FRAMES[] = { 15, 12, 10, 8 };

// First cels of what faces left. The same for the right follows after:
constexpr int CEL_DASH = 1;
constexpr int CEL_CAST = 3;
constexpr int CEL_DASH_SHOOT = 4;
constexpr int CELS_REGULAR = 10;
constexpr int CEL_FLIP_KICK = 8;
constexpr int CELS_FLIP_KICK = 6;
constexpr int CEL_SHOT_COMBO = 20;
constexpr int CELS_SHOT_COMBO = 4;
constexpr int CEL_SLIDE_KICK = 4;

}

// The original tells a key press from a held key, so that every shot needs one.
void World::keys_update(uint8_t keys) {
	held_before = held;
	held = keys;
	const uint8_t pressed = (held & ~held_before);
	shot_pressed = ((pressed & KEY_SHOT) || (shot_pressed && (held & KEY_SHOT)));
	strike_pressed = (
		(pressed & KEY_STRIKE) || (strike_pressed && (held & KEY_STRIKE))
	);
	if (pressed & KEY_BOMB) {
		bomb.requested = true;
	}
}

void World::player_reset() {
	const int left = player.left;
	const int invincible_frames = player.invincible_frames;
	const bool invincible = player.invincible;
	player = {};
	player.left = player.left_before = left;
	player.invincible_frames = invincible_frames;
	player.invincible = invincible;
	bomb = {};
	shot_pressed = strike_pressed = false;
	player_stand(0);
}

void World::player_move(int distance) {
	player.left += distance;
	if (player.left < PLAYFIELD_LEFT) {
		player.left = PLAYFIELD_LEFT;
	} else if (player.left > Player::LEFT_MAX) {
		player.left = Player::LEFT_MAX;
	}
}

void World::player_show(Player::Sheet sheet, int cel) {
	player.sheet = sheet;
	player.cel = cel;
}

void World::player_stand(int cel) {
	player_show(
		Player::Sheet::REGULAR_32X32,
		(cel + ((player.facing > 0) ? CELS_REGULAR : 0))
	);
}

void World::player_stop() {
	player.mode = Player::Mode::REGULAR;
	player.mode_frame = 0;
	player.sliding = false;
	player.invincible_to_orb = false;
	player_stand(0);
}

void World::player_update() {
	player.left_before = player.left;
	player.dash_cycle = ((player.dash_cycle + 1) & 7);
	if (bomb.active) {
		orb_repel(1);
		bomb_update();
		shot_pressed = strike_pressed = false;
		player_stop();
		player_stand((bomb.active && (bomb.frame > 1)) ? CEL_CAST : 0);
		return;
	}
	const bool first_special = (
		(player.mode == Player::Mode::SPECIAL) && (player.specials == 1)
	);
	if (bomb.requested && !first_special) {
		bomb.requested = false;
		if (progress.bombs) {
			// Quirk: a bomb makes later pellets faster.
			pellet_speed_raise(1);
			bomb_start();
			return;
		}
	}
	switch (player.mode) {
	case Player::Mode::REGULAR: player_regular(); break;
	case Player::Mode::SHOOT:   player_shoot(); break;
	case Player::Mode::SWING:   player_swing(); break;
	case Player::Mode::SLIDE:   player_slide(); break;
	case Player::Mode::SPECIAL: player_special(); break;
	}
}

void World::player_regular() {
	// Both directions at once cancel each other.
	const int direction = (((held & KEY_RIGHT) != 0) - ((held & KEY_LEFT) != 0));
	if (direction) {
		player.facing = direction;
		player_move(direction * DASH_SPEED);
		player_stand(CEL_DASH + (player.dash_cycle >> 2));
	} else {
		player_stand(0);
	}
	player.direction = direction;
	if (strike_pressed) {
		player.mode_frame = 0;
		player.invincible_to_orb = true;
		if (direction) {
			player.mode = Player::Mode::SLIDE;
			player.sliding = true;
			player.combo_enabled = false;
			play_sound(SOUND_SLIDE);
			player_show(Player::Sheet::SLIDE_48X32, ((direction > 0) ? 3 : 1));
		} else {
			player.mode = Player::Mode::SWING;
			player.deflecting = true;
			player_show(Player::Sheet::ACTION_48X48, 0);
		}
	} else if (shot_pressed) {
		player.mode = Player::Mode::SHOOT;
		player.mode_frame = 0;
		player_stand(direction ? CEL_DASH_SHOOT : CEL_CAST);
	}
}

void World::player_shoot() {
	const int frame = player.mode_frame++;
	constexpr int CENTER = ((Player::W - Shot::SIZE) / 2);
	if (player.direction) {
		player_move(player.direction * DASH_SPEED);
		player_stand(CEL_DASH_SHOOT + (frame & 1));
		if (frame < 1) {
			return;
		}
		shots_add(player.left + CENTER);
	} else {
		player_stand(CEL_CAST);
		if (frame == 0) {
			shots_add(player.left + CENTER);
		}
		if (frame < 2) {
			return;
		}
	}
	player.mode = Player::Mode::REGULAR;
	shot_pressed = false;
}

void World::player_swing() {
	const int direction = (((held & KEY_RIGHT) != 0) - ((held & KEY_LEFT) != 0));
	if ((player.mode_frame == 0) && direction) {
		// The direction came one frame after the button.
		player.mode = Player::Mode::SLIDE;
		player.mode_frame = 1;
		player.direction = direction;
		player.facing = direction;
		player.deflecting = false;
		player.sliding = true;
		player.combo_enabled = false;
		play_sound(SOUND_SLIDE);
		player_show(Player::Sheet::SLIDE_48X32, ((direction > 0) ? 3 : 1));
		orb_push(direction * 4);
		return;
	}
	if (player.mode_frame == DEFLECT_FRAMES[int(progress.rank)]) {
		player.deflecting = false;
	}
	if (player.mode_frame >= SWING_FRAMES) {
		player_stop();
		strike_pressed = false;
		return;
	}
	player_show(Player::Sheet::ACTION_48X48, (player.mode_frame / 3));
	player.mode_frame++;
	if (player.mode_frame < SWING_REPEL_END) {
		orb_repel(player.mode_frame);
	}
}

void World::player_slide() {
	player_move(player.direction * SLIDE_SPEED);
	const int cel = ((player.direction > 0) ? 2 : 0);
	player_show(Player::Sheet::SLIDE_48X32, (cel + (player.mode_frame & 1)));
	if ((player.mode_frame >= SLIDE_COMBO_FRAME) && !strike_pressed && !shot_pressed) {
		player.combo_enabled = true;
	}
	if (player.mode_frame >= SLIDE_FRAMES) {
		player.sliding = false;
		player.specials = 0;
		if (!player_combo()) {
			player_stop();
			strike_pressed = false;
		}
		return;
	}
	player.mode_frame++;
	orb_push(player.direction * 4);
}

Player::Special World::player_special_for_direction() const {
	const int direction = (((held & KEY_RIGHT) != 0) - ((held & KEY_LEFT) != 0));
	return ((direction == 0)
		? Player::Special::MOVING_FLIP_KICK
		: ((direction == player.facing)
			? Player::Special::SLIDE_KICK
			: Player::Special::STANDING_FLIP_KICK
		)
	);
}

// Goes on with another combo move if a button was released and pressed again in
// time.
bool World::player_combo() {
	if (!player.combo_enabled || (!strike_pressed && !shot_pressed)) {
		return false;
	}
	player_special_start(
		strike_pressed ? player_special_for_direction() : Player::Special::SHOT_COMBO
	);
	return true;
}

void World::player_special_start(Player::Special special) {
	player.mode = Player::Mode::SPECIAL;
	player.special = special;
	player.specials++;
	player.mode_frame = 0;
	player.combo_enabled = false;
	player.deflecting = (special != Player::Special::SLIDE_KICK);
	play_sound(SOUND_SLIDE);
}

void World::player_special() {
	const int frame = player.mode_frame++;
	const bool right = (player.facing > 0);
	int frames = 0;
	switch (player.special) {
	case Player::Special::MOVING_FLIP_KICK:
	case Player::Special::STANDING_FLIP_KICK: {
		if (player.special == Player::Special::MOVING_FLIP_KICK) {
			player_move(player.facing * FLIP_KICK_SPEED);
		}
		const int cel = ((frame < 7) ? 0 : ((frame - 7) / 4));
		player_show(
			Player::Sheet::ACTION_48X48,
			(CEL_FLIP_KICK + (right ? CELS_FLIP_KICK : 0) + cel)
		);
		if (frame == FLIP_KICK_COMBO_FRAME) {
			player.deflecting = false;
		}
		if ((frame >= FLIP_KICK_COMBO_FRAME) && !strike_pressed && !shot_pressed) {
			player.combo_enabled = true;
		}
		frames = FLIP_KICK_FRAMES;
		break;
	}
	case Player::Special::SLIDE_KICK:
		player_move(player.facing * SLIDE_SPEED);
		player_show(Player::Sheet::SLIDE_48X32, (CEL_SLIDE_KICK + right));
		frames = SLIDE_KICK_FRAMES;
		break;
	case Player::Special::SHOT_COMBO: {
		static constexpr int8_t OFFSETS[] = { -8, 8, 0, -16, 0, 16, 0 };
		player_show(
			Player::Sheet::ACTION_48X48,
			(CEL_SHOT_COMBO + (right ? CELS_SHOT_COMBO : 0) + (frame / 6))
		);
		if ((frame % 3) == 1) {
			constexpr int CENTER = ((Player::W - Shot::SIZE) / 2);
			shots_add(player.left + CENTER + OFFSETS[frame / 3]);
		}
		if (frame == 4) {
			player.deflecting = false;
		}
		frames = SHOT_COMBO_FRAMES;
		break;
	}
	}
	if (player.mode_frame > frames) {
		player.deflecting = false;
		if ((player.specials >= SPECIALS_MAX) || !player_combo()) {
			player_stop();
		}
		return;
	}
	switch (player.special) {
	case Player::Special::MOVING_FLIP_KICK:
	case Player::Special::STANDING_FLIP_KICK:
		if (player.mode_frame >= 2) {
			orb_repel(player.mode_frame / 2);
		}
		break;
	case Player::Special::SLIDE_KICK:
		orb_push(player.facing * 8);
		break;
	case Player::Special::SHOT_COMBO:
		if (player.mode_frame < 16) {
			orb_repel(player.mode_frame);
		}
		break;
	}
}
