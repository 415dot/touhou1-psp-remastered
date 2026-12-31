#include "world.hpp"

// Shared boss lifecycle and hit handling. Each boss keeps its own state struct
// and pattern logic, while [boss] holds position, HP, and invincibility.

void World::boss_start() {
	boss = {};
	switch (scene_id()) {
	case 0:
		singyoku_start();
		break;
	case 1:
		yuugenmagan_start();
		break;
	case 2:
		mima_start();
		break;
	case 3:
		elis_start();
		break;
	case 4:
		kikuri_start();
		break;
	case 5:
		sariel_start();
		break;
	case 6:
		konngara_start();
		break;
	default:
		break;
	}
}

void World::boss_enter_step() {
	switch (scene_id()) {
	case 0:
		if ((phase_frame % 18) == 0) {
			singyoku_rotate(1);
		}
		break;
	case 1:
		yuugenmagan_enter_step();
		break;
	case 2:
		mima_enter_step();
		break;
	case 3:
		elis_enter_step();
		break;
	case 4:
		kikuri_enter_step();
		break;
	case 5:
		sariel_enter_step();
		break;
	case 6:
		konngara_enter_step();
		break;
	default:
		break;
	}
}

void World::boss_update() {
	boss.left_before = boss.left;
	boss.top_before = boss.top;
	boss.slam_landed = false;
	boss.hit_frame++;
	switch (scene_id()) {
	case 0:
		singyoku_update();
		break;
	case 1:
		yuugenmagan_update();
		break;
	case 2:
		mima_update();
		break;
	case 3:
		elis_update();
		break;
	case 4:
		kikuri_update();
		break;
	case 5:
		sariel_update();
		break;
	case 6:
		konngara_update();
		break;
	default:
		break;
	}
	if (boss.hp <= 0) {
		if ((scene_id() != 5) || (sariel.phase == Sariel::PHASE_FORM2)) {
			boss.defeated = true;
		}
	}
}

void World::boss_defeat_step() {
	switch (scene_id()) {
	case 5:
		sariel_defeat_step();
		break;
	case 6:
		konngara_defeat_step();
		break;
	default:
		break;
	}
}

// Mirrors the shared hit check in the original: checks shots against the given
// box, then checks orb or bomb damage, bounces the orb, awards hit points, and
// manages invincibility. Returns true when a hit was dealt this frame.
bool World::boss_hit_check(
	bool orb_touched, int shot_left, int shot_top, int shot_w, int shot_h,
	int hit_points, int invincible_frames
) {
	shots_hit_boss(
		shot_left, shot_top, (shot_left + shot_w), (shot_top + shot_h)
	);
	bool dealt = false;
	if ((orb_touched && !boss.invincible) || bomb_hurts_boss()) {
		boss.hit_frame = 0;
		boss.hp--;
		boss.invincible = true;
		dealt = true;
		if (orb.velocity_x) {
			orb.velocity_x = ((orb.velocity_x < 0) ? 4 : -4);
		} else {
			constexpr int CENTER = (PLAYFIELD_CENTER_X - (Orb::W / 2));
			orb.velocity_x = ((orb.left < CENTER) ? 4 : -4);
		}
		progress.score += hit_points;
		play_sound(SOUND_BOSS_HIT);
	}
	if (boss.hit_frame > invincible_frames) {
		boss.hit_frame = 0;
		boss.invincible = false;
	}
	return dealt;
}

// Mirrors the orb-to-boss hitbox test in entity_a.cpp (uses the orb's previous
// position against the inner area shrunk by half the orb's hitbox on each side).
bool World::boss_orb_hits(
	int entity_left, int entity_top, int hb_left, int hb_top,
	int hb_right, int hb_bottom
) const {
	return (
		((entity_left + hb_left - 8) <= orb.left_before) &&
		((entity_left + hb_right - 24) >= orb.left_before) &&
		((entity_top + hb_top - 8) <= orb.top_before) &&
		((entity_top + hb_bottom - 24) >= orb.top_before)
	);
}
