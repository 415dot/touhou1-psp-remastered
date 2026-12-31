#include <cstdlib>

#include "world.hpp"

// Jigoku Stage 20 boss: Konngara. Four combat phases separated by Siddham
// flashes, tracking Reimu's side with head/expression sprites, homing diamond
// snakes, slash animations over pre-decoded GRZ backgrounds, and Kuji defeat
// frames with +50,000 clear bonus and no stage-clear bonus screen.

namespace {

constexpr int HITBOX_LEFT = 288;
constexpr int HITBOX_TOP = 120;
constexpr int HITBOX_ORB_W = 96;
constexpr int HITBOX_ORB_H = 72;
constexpr int HITBOX_SHOT_W = 112;
constexpr int HITBOX_SHOT_H = 56;
constexpr int INVINCIBLE_FRAMES = 40;

constexpr int SLASH_4_X = 432;
constexpr int SLASH_4_Y = 232;
constexpr int SLASH_5_X = 198;
constexpr int SLASH_5_Y = 198;

constexpr int SNAKE_HOMING_Y = (PLAYFIELD_TOP + ((PLAYFIELD_H * 5) / 7) - 4);

// Modern change: snake head hit area is about two thirds of the original
// 23x23 standing (15x15) and 23x13 sliding (15x9).
constexpr int SNAKE_HIT_X1 = 5;
constexpr int SNAKE_HIT_X2 = 20;
constexpr int SNAKE_HIT_Y1 = 5;
constexpr int SNAKE_HIT_Y2 = 20;
constexpr int SNAKE_HIT_SLIDE_Y1 = 13;
constexpr int SNAKE_HIT_SLIDE_Y2 = 22;

int clamp_i(int v, int lo, int hi) {
	return ((v < lo) ? lo : ((v > hi) ? hi : v));
}

}

void World::konngara_start() {
	konngara = {};
	boss.hp = boss.max_hp = Konngara::HP;
	boss.left = boss.left_before = HITBOX_LEFT;
	boss.top = boss.top_before = HITBOX_TOP;
	boss.width = HITBOX_ORB_W;
	boss.height = HITBOX_ORB_H;
	boss.entrance_frames = Konngara::ENTRANCE_FRAMES;
	boss.defeat_frames = Konngara::DEFEAT_FRAMES;
	konngara.phase = 1;
	konngara.pattern = Konngara::CHOOSE_NEW;
	konngara.pattern_prev = Konngara::CHOOSE_NEW;
	konngara.bg_picture = -1;
}

void World::konngara_enter_step() {
	if ((phase_frame >= 40) && (phase_frame < 72) && ((phase_frame % 8) == 0)) {
		play_sound(SOUND_BOMB);
	}
	if (phase_frame >= 90) {
		const int left = (15 - ((phase_frame - 90) / 3));
		konngara.siddham_flash = ((left > 0) ? left : 0);
	}
}

void World::konngara_defeat_step() {
	if (phase_frame < 90) {
		konngara.bg_picture = (7 + (phase_frame / 10));
		konngara.siddham_flash = (10 - (phase_frame % 10));
	} else {
		konngara.bg_picture = 15;
		konngara.siddham_flash = 0;
		if ((phase_frame % 8) == 0) {
			play_sound(SOUND_LASER);
		}
	}
}

void World::konngara_check_hits() {
	const bool orb_touched = (
		(orb.left >= HITBOX_LEFT) && (orb.left <= (HITBOX_LEFT + HITBOX_ORB_W - Orb::W)) &&
		(orb.top >= HITBOX_TOP) && (orb.top <= (HITBOX_TOP + HITBOX_ORB_H - Orb::H))
	);
	boss_hit_check(
		orb_touched, HITBOX_LEFT, HITBOX_TOP, HITBOX_SHOT_W, HITBOX_SHOT_H,
		Konngara::HIT_POINTS, INVINCIBLE_FRAMES
	);
}

void World::konngara_choose_pattern(int frame_min, int count_first, int count_second) {
	Konngara &k = konngara;
	if (k.frame <= frame_min) {
		return;
	}
	k.frame = 1;
	k.pattern = (random.next15() % count_first);
	if (k.pattern == k.pattern_prev) {
		k.pattern = (random.next15() % count_second);
	}
	k.pattern_prev = k.pattern;
	k.patterns_done++;
}

void World::konngara_snakes_clear() {
	for (auto &s : konngara.snakes) {
		s = {};
	}
}

void World::konngara_snakes_spawn(int slot, int ox, int oy) {
	if ((slot < 0) || (slot >= Konngara::SNAKES_MAX)) {
		return;
	}
	Konngara::Snake &s = konngara.snakes[slot];
	s.active = true;
	s.locked = false;
	s.target_left = player.left;
	for (int i = 0; i < Konngara::SNAKE_TRAIL; i++) {
		s.left[i] = ox;
		s.top[i] = oy;
	}
	uint8_t angle = angle_towards(ox, oy, (player.left + 12), Player::CENTER_Y);
	angle += ((random.next15() % 2) ? -0x28 : 0x28);
	const Vector v = polar(angle, to_subpixels(6));
	s.vx = to_pixel(v.x);
	s.vy = to_pixel(v.y);
}

void World::konngara_snakes_update(int count) {
	for (int i = 0; i < count; i++) {
		Konngara::Snake &s = konngara.snakes[i];
		if (!s.active) {
			continue;
		}
		if (!s.locked) {
			s.target_left = player.left;
		}
		uint8_t angle = angle_towards(
			s.left[0], s.top[0], (s.target_left + 12), Player::CENTER_Y
		);
		angle += ((random.next15() % 2) ? -0x28 : 0x28);
		const Vector v = polar(angle, to_subpixels(7));
		s.vx = to_pixel(v.x);
		s.vy = to_pixel(v.y);
		if (s.top[0] > SNAKE_HOMING_Y) {
			s.locked = true;
		}
		for (int j = (Konngara::SNAKE_TRAIL - 1); j >= 1; j--) {
			s.left[j] = s.left[j - 1];
			s.top[j] = s.top[j - 1];
		}
		s.left[0] += s.vx;
		s.top[0] += s.vy;
		if (!player.invincible) {
			const int dx = (s.left[0] - player.left);
			const int dy = (s.top[0] - Player::TOP);
			const int y1 = (player.sliding ? SNAKE_HIT_SLIDE_Y1 : SNAKE_HIT_Y1);
			const int y2 = (player.sliding ? SNAKE_HIT_SLIDE_Y2 : SNAKE_HIT_Y2);
			if ((dx >= SNAKE_HIT_X1) && (dx < SNAKE_HIT_X2) && (dy >= y1) && (dy < y2)) {
				hit = true;
			}
		}
	}
}

void World::konngara_slash_animate() {
	Konngara &k = konngara;
	switch (k.frame) {
	case 50:  k.bg_picture = 0; play_sound(SOUND_BOMB_SIGNS); break;
	case 60:  k.bg_picture = 1; break;
	case 100: k.bg_picture = 2; break;
	case 120: k.bg_picture = 3; break;
	case 140: k.bg_picture = 4; break;
	case 160: k.bg_picture = 5; break;
	case 170: k.bg_picture = 6; break;
	default: break;
	}
	if (k.frame > 200) {
		k.bg_picture = -1;
		k.face_can_change = true;
		k.frame = 0;
	}
}

void World::konngara_update() {
	Konngara &k = konngara;
	k.frame++;
	if (k.face_can_change) {
		k.face_dir = ((player.left < 198)
			? Konngara::FaceDir::LEFT
			: ((player.left > 396) ? Konngara::FaceDir::RIGHT : Konngara::FaceDir::CENTER)
		);
	}
	const auto next_phase = [&](int phase_new) {
		k.phase = phase_new;
		k.frame = 0;
		boss.hit_frame = 0;
		k.pattern = Konngara::CHOOSE_NEW;
		k.patterns_done = 0;
		k.bg_picture = -1;
		k.diamond_active = false;
		k.swordray_active = false;
		konngara_snakes_clear();
		if (phase_new & 1) {
			k.face_expr = Konngara::FaceExpr::NEUTRAL;
			k.face_can_change = true;
		}
	};
	const auto siddham_flash_step = [&](int next) {
		if (k.frame == 50) {
			k.siddham_flash = 15;
		}
		if ((k.frame > 50) && ((k.frame % 4) == 0) && (k.siddham_flash > 0)) {
			k.siddham_flash--;
		}
		konngara_check_hits();
		if (!boss.invincible && (k.frame > 120)) {
			k.siddham_flash = 0;
			next_phase(next);
		}
	};

	if (k.phase == 1) {
		switch (k.pattern) {
		case 0: konngara_pattern_diamond_cross(); break;
		case 1: konngara_pattern_cup_symmetrical(); break;
		case 2: konngara_pattern_two_snakes(); break;
		default: konngara_choose_pattern(120, 3, 3); break;
		}
		if (k.frame == 0) {
			k.face_expr = Konngara::FaceExpr::NEUTRAL;
			k.pattern = Konngara::CHOOSE_NEW;
		}
		konngara_check_hits();
		if (!boss.invincible && (k.pattern == Konngara::CHOOSE_NEW) && ((k.patterns_done >= 7) || (boss.hp < 16))) {
			next_phase(2);
		}
	} else if (k.phase == 2) {
		siddham_flash_step(3);
	} else if (k.phase == 3) {
		switch (k.pattern) {
		case 0: konngara_pattern_aimed_rows(); break;
		case 1: konngara_pattern_cup_spray(); break;
		case 2: konngara_pattern_four_snakes(); break;
		case 3: konngara_pattern_rain_edges(); break;
		default: konngara_choose_pattern(120, 4, 4); break;
		}
		if (k.frame == 0) {
			k.face_expr = Konngara::FaceExpr::NEUTRAL;
			k.pattern = Konngara::CHOOSE_NEW;
		}
		konngara_check_hits();
		if (!boss.invincible && (k.pattern == Konngara::CHOOSE_NEW) && ((k.patterns_done >= 9) || (boss.hp < 13))) {
			next_phase(4);
		}
	} else if (k.phase == 4) {
		siddham_flash_step(5);
	} else if (k.phase == 5) {
		switch (k.pattern) {
		case 0: konngara_pattern_slash_rain(); break;
		case 1: konngara_pattern_lasers_spread(); break;
		case 2: konngara_pattern_slash_triangular(); break;
		default: konngara_choose_pattern(120, 3, 2); break;
		}
		if (k.frame == 0) {
			k.face_expr = Konngara::FaceExpr::NEUTRAL;
			k.pattern = Konngara::CHOOSE_NEW;
		}
		konngara_check_hits();
		if (!boss.invincible && (k.pattern == Konngara::CHOOSE_NEW) && ((k.patterns_done >= 6) || (boss.hp < 10))) {
			next_phase(6);
		}
	} else if (k.phase == 6) {
		siddham_flash_step(7);
	} else {
		switch (k.pattern) {
		case 0:  konngara_pattern_diamond_cross(); break;
		case 1:  konngara_pattern_cup_symmetrical(); break;
		case 2:  konngara_pattern_two_snakes(); break;
		case 3:  konngara_pattern_aimed_rows(); break;
		case 4:  konngara_pattern_cup_spray(); break;
		case 5:  konngara_pattern_four_snakes(); break;
		case 6:  konngara_pattern_rain_edges(); break;
		case 7:  konngara_pattern_slash_rain(); break;
		case 8:  konngara_pattern_lasers_spread(); break;
		case 9:  konngara_pattern_slash_triangular(); break;
		case 10: konngara_pattern_sleeve_rain(); break;
		case 11: konngara_pattern_slash_aimed(); break;
		default: konngara_choose_pattern(5, 12, 2); break;
		}
		if (k.frame == 0) {
			k.face_expr = Konngara::FaceExpr::NEUTRAL;
			k.pattern = Konngara::CHOOSE_NEW;
		}
		konngara_check_hits();
	}
}

void World::konngara_pattern_diamond_cross() {
	static constexpr PelletGroup GROUPS[] = {
		PelletGroup::AIMED_NARROW_2, PelletGroup::AIMED_NARROW_3,
		PelletGroup::AIMED_WIDE_5, PelletGroup::AIMED_NARROW_5,
	};
	static constexpr uint8_t INTERVALS[] = { 18, 16, 14, 12 };
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_expr = Konngara::FaceExpr::NEUTRAL;
	}
	if (k.frame < 100) {
		return;
	}
	if (k.frame == 100) {
		const int ox = (PLAYFIELD_CENTER_X - 4);
		const int oy = (PLAYFIELD_TOP + (PLAYFIELD_H / 2) + 4);
		const uint8_t a0 = angle_towards(ox, oy, 0, Player::CENTER_Y);
		const uint8_t a1 = angle_towards(ox, oy, 0, PLAYFIELD_TOP);
		const Vector v0 = polar(a0, to_subpixels(7));
		const Vector v1 = polar(a1, to_subpixels(7));
		k.diamond_vx[0] = to_pixel(v0.x);
		k.diamond_vy[0] = to_pixel(v0.y);
		k.diamond_vx[1] = to_pixel(v1.x);
		k.diamond_vy[1] = to_pixel(v1.y);
		for (int i = 0; i < 4; i++) {
			k.diamond_x[i] = ox;
			k.diamond_y[i] = oy;
		}
		k.diamond_active = true;
		k.diamond_count = 4;
		k.diamond_edges_frame = 0;
		k.pattern_param = INTERVALS[int(progress.rank)];
		pellets_add_group(
			(PLAYFIELD_CENTER_X - 8), (PLAYFIELD_TOP + 124), GROUPS[int(progress.rank)], 48
		);
		play_sound(SOUND_MISSILE);
	} else if (k.diamond_x[0] > PLAYFIELD_LEFT) {
		k.diamond_x[0] += k.diamond_vx[0];
		k.diamond_y[0] += k.diamond_vy[0];
		k.diamond_x[1] -= k.diamond_vx[0];
		k.diamond_y[1] += k.diamond_vy[0];
		k.diamond_x[2] += k.diamond_vx[1];
		k.diamond_y[2] += k.diamond_vy[1];
		k.diamond_x[3] -= k.diamond_vx[1];
		k.diamond_y[3] += k.diamond_vy[1];
		if (k.diamond_x[0] <= PLAYFIELD_LEFT) {
			k.diamond_x[0] = k.diamond_x[2] = PLAYFIELD_LEFT;
			k.diamond_x[1] = k.diamond_x[3] = (PLAYFIELD_RIGHT - 8);
		}
	} else if (k.diamond_y[0] > PLAYFIELD_TOP) {
		k.diamond_y[0] -= 3;
		k.diamond_y[1] -= 3;
		k.diamond_x[2] += 6;
		k.diamond_x[3] -= 6;
		if (k.diamond_y[0] <= PLAYFIELD_TOP) {
			k.diamond_y[0] = PLAYFIELD_TOP;
			k.diamond_active = false;
		}
	} else if (k.diamond_edges_frame < 200) {
		k.diamond_edges_frame++;
		if (k.pattern_param && ((k.diamond_edges_frame % k.pattern_param) == 0)) {
			constexpr int SPEED = 40;
			int fy = (PLAYFIELD_TOP + (random.next15() % 200));
			int tx = (240 + (random.next15() % 400));
			pellets_add(PLAYFIELD_LEFT, fy, angle_towards(PLAYFIELD_LEFT, fy, tx, PLAYFIELD_BOTTOM), SPEED);
			fy = (PLAYFIELD_TOP + (random.next15() % 200));
			tx = (random.next15() % 400);
			pellets_add((PLAYFIELD_RIGHT - 8), fy, angle_towards((PLAYFIELD_RIGHT - 8), fy, tx, PLAYFIELD_BOTTOM), SPEED);
			for (int i = 0; i < 2; i++) {
				const int fx = (random.next15() % PLAYFIELD_W);
				const int tx2 = (random.next15() % PLAYFIELD_W);
				pellets_add(fx, PLAYFIELD_TOP, angle_towards(fx, PLAYFIELD_TOP, tx2, PLAYFIELD_BOTTOM), SPEED);
			}
			pellets_add_group((random.next15() % PLAYFIELD_W), PLAYFIELD_TOP, PelletGroup::AIMED_1, SPEED);
		}
	} else {
		k.diamond_active = false;
		k.diamond_edges_frame = 0;
		k.frame = 0;
	}
}

void World::konngara_pattern_cup_symmetrical() {
	static constexpr uint8_t SPEEDS[] = { 80, 80, 96, 112 };
	Konngara &k = konngara;
	const auto fire = [&](uint8_t angle) {
		pellets_add((Konngara::CUP_LEFT + 32), Konngara::CUP_TOP, angle, k.pattern_param);
		pellets_add(Konngara::CUP_LEFT, Konngara::CUP_TOP, angle, k.pattern_param);
	};
	if (k.frame == 10) {
		k.face_expr = Konngara::FaceExpr::CLOSED;
	}
	if (k.frame < 100) {
		return;
	}
	if (k.frame == 100) {
		k.cup_angle = 0x40;
		k.pattern_param = SPEEDS[int(progress.rank)];
	}
	if ((k.frame < 140) && ((k.frame % 8) == 0)) {
		fire(0x40);
	} else if ((k.frame < 220) && ((k.frame % 8) == 0)) {
		k.cup_angle += 5;
		fire(k.cup_angle);
		fire(uint8_t(0x80 - k.cup_angle));
	} else if ((k.frame < 300) && ((k.frame % 8) == 0)) {
		k.cup_angle -= 12;
		fire(k.cup_angle);
		fire(uint8_t(0x80 - k.cup_angle));
	}
	if (k.frame >= 300) {
		k.frame = 0;
	}
}

void World::konngara_pattern_two_snakes() {
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_expr = Konngara::FaceExpr::GLARE;
	}
	if (k.frame < 100) {
		return;
	}
	if (k.frame == 100) {
		konngara_snakes_clear();
		konngara_snakes_spawn(0, Konngara::CUP_CENTER_X, Konngara::CUP_TOP);
		play_sound(SOUND_MISSILE);
		return;
	}
	if (k.frame < 500) {
		konngara_snakes_update(2);
		if (k.frame == 150) {
			konngara_snakes_spawn(1, Konngara::CUP_CENTER_X, Konngara::CUP_TOP);
			play_sound(SOUND_MISSILE);
		}
		if ((k.frame > (240 - (int(progress.rank) * 40))) && ((k.frame % 40) == 0)) {
			constexpr int SPREAD = 10;
			const int m = (k.frame % 120);
			const int ox = ((m == 0) ? Konngara::SWORD_X : ((m == 40) ? Konngara::EYE_X : Konngara::CUP_CENTER_X));
			const int oy = ((m == 0) ? Konngara::SWORD_Y : ((m == 40) ? Konngara::EYE_Y : Konngara::CUP_TOP));
			uint8_t angle = uint8_t(random.next15() % (0x80 / SPREAD));
			for (int i = 0; i < SPREAD; i++) {
				const int speed = (40 + (((i % 4) == 1) ? 16 : (((i % 4) == 3) ? 32 : 0)));
				pellets_add(ox, oy, uint8_t(0x80 - angle), speed);
				pellets_add(ox, oy, angle, speed);
				angle += (0x80 / SPREAD);
			}
			play_sound(SOUND_LASER);
		}
	} else {
		konngara_snakes_clear();
		k.frame = 0;
	}
}

void World::konngara_pattern_aimed_rows() {
	static constexpr uint8_t INTERVALS[] = { 12, 10, 8, 6 };
	constexpr int SPEED = 8;
	constexpr int MARGIN = (PLAYFIELD_W / 10);
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_expr = Konngara::FaceExpr::NEUTRAL;
	}
	if (k.frame < 100) {
		return;
	}
	if (k.frame == 100) {
		const uint8_t a = angle_towards(
			Konngara::SLEEVE_LEFT, Konngara::SLEEVE_TOP, MARGIN, PLAYFIELD_TOP
		);
		const Vector v = polar(a, to_subpixels(SPEED * 2));
		k.diamond_vx[0] = to_pixel(v.x);
		k.diamond_vy[0] = to_pixel(v.y);
		k.diamond_x[0] = Konngara::SLEEVE_LEFT;
		k.diamond_y[0] = Konngara::SLEEVE_TOP;
		k.diamond_pellet_speed = 48;
		k.diamond_dir = 99;
		k.diamond_active = true;
		k.diamond_count = 1;
		k.pattern_param = INTERVALS[int(progress.rank)];
		play_sound(SOUND_MISSILE);
		return;
	}
	if (k.diamond_dir == 99) {
		k.diamond_x[0] += k.diamond_vx[0];
		k.diamond_y[0] += k.diamond_vy[0];
		if (k.diamond_y[0] <= PLAYFIELD_TOP) {
			k.diamond_x[0] = MARGIN;
			k.diamond_y[0] = PLAYFIELD_TOP;
			k.diamond_dir = 0;
		}
		return;
	}
	k.diamond_x[0] += ((k.diamond_dir == 0) ? SPEED : ((k.diamond_dir == 1) ? -SPEED : 0));
	if (k.diamond_dir >= 2) {
		k.diamond_y[0] += SPEED;
		k.diamond_dir++;
		if (k.diamond_dir >= (2 + (MARGIN / SPEED))) {
			k.diamond_dir = ((k.diamond_x[0] > PLAYFIELD_CENTER_X) ? 1 : 0);
		}
	}
	if (k.diamond_x[0] > (PLAYFIELD_RIGHT - MARGIN)) {
		k.diamond_dir = 2;
		k.diamond_x[0] = (PLAYFIELD_RIGHT - MARGIN);
	} else if (k.diamond_x[0] < MARGIN) {
		k.diamond_dir = 2;
		k.diamond_x[0] = MARGIN;
	}
	if (k.diamond_y[0] >= (PLAYFIELD_TOP + (MARGIN * 3))) {
		k.diamond_active = false;
		k.frame = 0;
		return;
	}
	if ((k.diamond_dir < 2) && k.pattern_param && ((k.frame % k.pattern_param) == 0)) {
		pellets_add_group(k.diamond_x[0], k.diamond_y[0], PelletGroup::AIMED_1, k.diamond_pellet_speed);
		k.diamond_pellet_speed += 2;
	}
}

void World::konngara_pattern_cup_spray() {
	static constexpr uint8_t INTERVALS[] = { 5, 4, 3, 2 };
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_expr = Konngara::FaceExpr::CLOSED;
	}
	if (k.frame < 100) {
		return;
	}
	if (k.frame == 100) {
		k.spray_offset = 0x20;
		k.spray_delta = -8;
		k.spray_count = 0;
		k.pattern_param = INTERVALS[int(progress.rank)];
	}
	if (k.pattern_param && ((k.frame % k.pattern_param) == 0)) {
		uint8_t angle = angle_towards(
			(Konngara::CUP_CENTER_X - 34), (Konngara::CUP_TOP - 4),
			player.left, Player::TOP
		);
		angle = uint8_t(angle + k.spray_offset);
		k.spray_offset = uint8_t(k.spray_offset + k.spray_delta);
		if (++k.spray_count > 8) {
			k.spray_delta *= -1;
			k.spray_count = 0;
		}
		pellets_add(Konngara::CUP_CENTER_X, Konngara::CUP_TOP, angle, 48);
	}
	if (k.frame >= 700) {
		k.frame = 0;
	}
}

void World::konngara_pattern_four_snakes() {
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_expr = Konngara::FaceExpr::GLARE;
	}
	if (k.frame < 100) {
		return;
	}
	if (k.frame == 100) {
		konngara_snakes_clear();
		konngara_snakes_spawn(0, Konngara::CUP_CENTER_X, Konngara::CUP_TOP);
		play_sound(SOUND_MISSILE);
		return;
	}
	if (k.frame < 400) {
		konngara_snakes_update(4);
		if (k.frame == 150) {
			konngara_snakes_spawn(1, Konngara::CUP_CENTER_X, Konngara::CUP_TOP);
			play_sound(SOUND_MISSILE);
		} else if (k.frame == 200) {
			konngara_snakes_spawn(2, Konngara::SLEEVE_LEFT, Konngara::SLEEVE_TOP);
			play_sound(SOUND_MISSILE);
		} else if (k.frame == 250) {
			konngara_snakes_spawn(3, Konngara::SLEEVE_LEFT, Konngara::SLEEVE_TOP);
			play_sound(SOUND_MISSILE);
		}
	} else {
		konngara_snakes_clear();
		k.frame = 0;
	}
}

void World::konngara_pattern_rain_edges() {
	static constexpr uint8_t INTERVALS[] = { 5, 3, 2, 2 };
	constexpr int S = 8;
	constexpr int F_V = 25;
	constexpr int F_H = (PLAYFIELD_W / S);
	constexpr int K0 = 100;
	constexpr int K1 = (K0 + F_V);
	constexpr int K2 = (K1 + F_H);
	constexpr int K3 = (K2 + F_V);
	constexpr int K4 = (K3 + F_V);
	constexpr int K5 = (K4 + F_H);
	constexpr int K6 = (K5 + F_V);
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_expr = Konngara::FaceExpr::AIM;
	}
	if (k.frame < K0) {
		return;
	}
	if (k.frame == K0) {
		k.swordray_active = true;
		k.swordray_x = PLAYFIELD_LEFT;
		k.swordray_y = (PLAYFIELD_TOP + (S * F_V));
		k.pattern_param = INTERVALS[int(progress.rank)];
	}
	if (k.frame < K1) {
		k.swordray_y -= S;
	} else if (k.frame == K1) {
		k.swordray_x = PLAYFIELD_LEFT;
		k.swordray_y = PLAYFIELD_TOP;
	} else if (k.frame < K2) {
		k.swordray_x += S;
	} else if (k.frame == K2) {
		k.swordray_x = (PLAYFIELD_RIGHT - 1);
		k.swordray_y = PLAYFIELD_TOP;
	} else if (k.frame < K3) {
		k.swordray_y += S;
	} else if (k.frame == K3) {
		k.swordray_x = (PLAYFIELD_RIGHT - 1);
		k.swordray_y = (PLAYFIELD_TOP + (S * F_V));
	} else if (k.frame < K4) {
		k.swordray_y -= S;
	} else if (k.frame == K4) {
		k.swordray_x = (PLAYFIELD_RIGHT - 1);
		k.swordray_y = PLAYFIELD_TOP;
	} else if (k.frame < K5) {
		k.swordray_x -= S;
	} else if (k.frame == K5) {
		k.swordray_x = PLAYFIELD_LEFT;
		k.swordray_y = PLAYFIELD_TOP;
	} else if (k.frame < K6) {
		k.swordray_y += S;
	} else {
		k.swordray_active = false;
		k.frame = 0;
		return;
	}
	if ((k.frame % 10) == 0) {
		play_sound(SOUND_BOSS_CHARGE);
	}
	if (k.pattern_param && ((k.frame % k.pattern_param) == 0)) {
		pellets_add(k.swordray_x, k.swordray_y, uint8_t(random.next15() & 0x7F), 32, PelletMotion::GRAVITY, 1);
		pellets_add(k.swordray_x, k.swordray_y, uint8_t(random.next15() & 0x7F), 32, PelletMotion::GRAVITY, 1);
	}
}

void World::konngara_pattern_slash_rain() {
	static constexpr uint8_t INT1[] = { 5, 3, 2, 1 };
	static constexpr uint8_t INT2[] = { 3, 2, 1, 1 };
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_dir = Konngara::FaceDir::CENTER;
		k.face_expr = Konngara::FaceExpr::CLOSED;
		k.face_can_change = false;
		k.spawner_x = Konngara::SWORD_X;
		k.spawner_y = Konngara::SWORD_Y;
		k.pattern_param = INT1[int(progress.rank)];
	}
	konngara_slash_animate();
	if (k.frame < 100) {
		return;
	}
	if ((k.frame < 140) && k.pattern_param && ((k.frame % k.pattern_param) == 0)) {
		pellets_add(k.spawner_x, k.spawner_y, uint8_t(random.next15() % 0x7F), 0, PelletMotion::GRAVITY, 1);
		pellets_add(k.spawner_x, k.spawner_y, uint8_t(random.next15() % 0x7F), 0, PelletMotion::GRAVITY, 1);
		k.spawner_x += ((SLASH_4_X - Konngara::SWORD_X) / (40 / k.pattern_param));
		k.spawner_y += ((SLASH_4_Y - Konngara::SWORD_Y) / (40 / k.pattern_param));
	}
	if (k.frame == 140) {
		k.spawner_x = SLASH_4_X;
		k.spawner_y = SLASH_4_Y;
	}
	if ((k.frame >= 140) && (k.frame < 150)) {
		pellets_add(k.spawner_x, k.spawner_y, uint8_t(random.next15() % 0x7F), 0, PelletMotion::GRAVITY, 1);
		pellets_add(k.spawner_x, k.spawner_y, uint8_t(random.next15() % 0x7F), 0, PelletMotion::GRAVITY, 1);
		k.spawner_x += ((SLASH_5_X - SLASH_4_X) / 10);
		k.spawner_y += ((SLASH_5_Y - SLASH_4_Y) / 10);
	}
	if (k.frame == 150) {
		k.spawner_x = SLASH_5_X;
		k.spawner_y = SLASH_5_Y;
		k.pattern_param = INT2[int(progress.rank)];
	}
	if ((k.frame >= 150) && (k.frame < 170) && k.pattern_param && ((k.frame % k.pattern_param) == 0)) {
		pellets_add(k.spawner_x, k.spawner_y, uint8_t(random.next15() % 0x7F), 0, PelletMotion::GRAVITY, 1);
		pellets_add(k.spawner_x, k.spawner_y, uint8_t(random.next15() % 0x7F), 0, PelletMotion::GRAVITY, 1);
		k.spawner_x -= ((SLASH_5_X - Konngara::SWORD_X) / (20 / k.pattern_param));
		k.spawner_y -= ((SLASH_5_Y - Konngara::SWORD_Y) / (20 / k.pattern_param));
	}
}

void World::konngara_pattern_lasers_spread() {
	static constexpr uint8_t DELTAS[] = { 128, 96, 80, 64 };
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_expr = Konngara::FaceExpr::AIM;
	}
	if (k.frame < 100) {
		return;
	}
	if (k.frame == 100) {
		k.laser_right_to_left = (random.next15() % 2);
		k.pattern_param = DELTAS[int(progress.rank)];
	}
	if ((k.frame % 10) == 0) {
		const int step = ((k.frame - 100) / 10);
		const int tx = (k.laser_right_to_left
			? (PLAYFIELD_RIGHT - (step * k.pattern_param))
			: (PLAYFIELD_LEFT + (step * k.pattern_param))
		);
		lasers_spawn(
			((k.frame / 10) % LASERS), Konngara::SWORD_X, Konngara::SWORD_Y,
			clamp_i(tx, PLAYFIELD_LEFT, PLAYFIELD_RIGHT), PLAYFIELD_BOTTOM,
			68, 7, 30, 5
		);
		play_sound(SOUND_BOSS_CHARGE);
		if (
			(!k.laser_right_to_left && (tx >= PLAYFIELD_RIGHT)) ||
			(k.laser_right_to_left && (tx <= PLAYFIELD_LEFT))
		) {
			k.frame = 0;
		}
		pellets_add_group(
			Konngara::SWORD_X, Konngara::SWORD_Y, PelletGroup::AIMED_WIDE_3, 72
		);
	}
}

void World::konngara_pattern_slash_triangular() {
	static constexpr uint8_t SPEEDS[] = { 32, 48, 64, 72 };
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_dir = Konngara::FaceDir::CENTER;
		k.face_expr = Konngara::FaceExpr::AIM;
		k.face_can_change = false;
		k.spawner_x = Konngara::SWORD_X;
		k.spawner_y = Konngara::SWORD_Y;
		k.pattern_param = SPEEDS[int(progress.rank)];
	}
	konngara_slash_animate();
	if (k.frame < 100) {
		return;
	}
	if ((k.frame < 140) && ((k.frame % 3) == 0)) {
		pellets_add(k.spawner_x, k.spawner_y, 0x20, k.pattern_param);
		pellets_add(k.spawner_x, k.spawner_y, 0x60, k.pattern_param);
		k.spawner_x += ((SLASH_4_X - Konngara::SWORD_X) / 13);
		k.spawner_y += ((SLASH_4_Y - Konngara::SWORD_Y) / 13);
	}
	if (k.frame == 140) {
		k.spawner_x = SLASH_4_X;
		k.spawner_y = SLASH_4_Y;
	}
	if ((k.frame >= 140) && (k.frame < 150)) {
		pellets_add(k.spawner_x, k.spawner_y, 0x20, k.pattern_param);
		pellets_add(k.spawner_x, k.spawner_y, 0x60, k.pattern_param);
		k.spawner_x += ((SLASH_5_X - SLASH_4_X) / 10);
		k.spawner_y += ((SLASH_5_Y - SLASH_4_Y) / 10);
	}
	if (k.frame == 150) {
		k.spawner_x = SLASH_5_X;
		k.spawner_y = SLASH_5_Y;
	}
	if ((k.frame >= 150) && (k.frame < 170) && ((k.frame % 2) == 0)) {
		pellets_add(k.spawner_x, k.spawner_y, 0x20, k.pattern_param);
		pellets_add(k.spawner_x, k.spawner_y, 0x60, k.pattern_param);
		k.spawner_x -= ((SLASH_5_X - Konngara::SWORD_X) / 10);
		k.spawner_y -= ((SLASH_5_Y - Konngara::SWORD_Y) / 10);
	}
}

void World::konngara_pattern_sleeve_rain() {
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_expr = Konngara::FaceExpr::AIM;
	}
	if (k.frame < 100) {
		return;
	}
	if ((k.frame % 20) == 0) {
		uint8_t angle = 0;
		for (int i = 0; i < 10; i++) {
			pellets_add(Konngara::SLEEVE_LEFT, Konngara::SLEEVE_TOP, angle, 32, PelletMotion::GRAVITY, 1);
			angle -= (0x80 / 10);
		}
		play_sound(SOUND_LASER);
	} else if ((k.frame % 20) == 10) {
		uint8_t angle = 0;
		for (int i = 0; i < 10; i++) {
			pellets_add(Konngara::SLEEVE_LEFT, Konngara::SLEEVE_TOP, angle, 32, PelletMotion::FALL_FROM_TOP, 48);
			angle -= (0x80 / 10);
		}
		play_sound(SOUND_LASER);
	}
	if (k.frame >= 300) {
		k.frame = 0;
	}
}

void World::konngara_pattern_slash_aimed() {
	static constexpr uint8_t SPEEDS[] = { 64, 80, 88, 96 };
	Konngara &k = konngara;
	if (k.frame == 10) {
		k.face_dir = Konngara::FaceDir::CENTER;
		k.face_expr = Konngara::FaceExpr::AIM;
		k.face_can_change = false;
		k.spawner_x = Konngara::SWORD_X;
		k.spawner_y = Konngara::SWORD_Y;
		k.pattern_param = SPEEDS[int(progress.rank)];
	}
	konngara_slash_animate();
	if (k.frame < 100) {
		return;
	}
	if ((k.frame < 140) && ((k.frame % 3) == 0)) {
		pellets_add_group(k.spawner_x, k.spawner_y, PelletGroup::AIMED_1, k.pattern_param);
		k.spawner_x += ((SLASH_4_X - Konngara::SWORD_X) / 13);
		k.spawner_y += ((SLASH_4_Y - Konngara::SWORD_Y) / 13);
	}
	if (k.frame == 140) {
		k.spawner_x = SLASH_4_X;
		k.spawner_y = SLASH_4_Y;
	}
	if ((k.frame >= 140) && (k.frame < 150)) {
		pellets_add_group(k.spawner_x, k.spawner_y, PelletGroup::AIMED_1, k.pattern_param);
		k.spawner_x += ((SLASH_5_X - SLASH_4_X) / 10);
		k.spawner_y += ((SLASH_5_Y - SLASH_4_Y) / 10);
	}
	if (k.frame == 150) {
		k.spawner_x = SLASH_5_X;
		k.spawner_y = SLASH_5_Y;
	}
	if ((k.frame >= 150) && (k.frame < 170) && ((k.frame % 2) == 0)) {
		pellets_add_group(k.spawner_x, k.spawner_y, PelletGroup::AIMED_1, k.pattern_param);
		k.spawner_x -= ((SLASH_5_X - Konngara::SWORD_X) / 10);
		k.spawner_y -= ((SLASH_5_Y - Konngara::SWORD_Y) / 10);
	}
}
