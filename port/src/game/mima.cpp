#include <cstdlib>

#include "world.hpp"

// Jigoku Stage 10 boss: Mima. Two fighting phases separated by a re-entrance
// transition, using rotating squares, missiles, pillars, chasing pellets and
// shootout lasers.

namespace {

constexpr int HIT_POINTS = 5000;
constexpr int INVINCIBLE_FRAMES = 40;
constexpr int SQUARE_INTERVAL = 8;
constexpr int SQUARE_RADIUS_START = 32;
constexpr int SQUARE_RADIUS_FULL = 112; // 80 * sqrt(2) rounded down
constexpr int SQUARE_RADIUS_COMPACT = 80;
constexpr int SPREADIN_START_FRAME = 10;

// Modern change: pillar kills when Reimu's center is within 15px of the pillar
// center (31px wide, about two thirds of the original's 47px).
constexpr int PILLAR_HALF_HIT = 15;

void set_square_corners(
	int (&cx)[4], int (&cy)[4], int center_x, int center_y, int radius, uint8_t angle
) {
	for (int i = 0; i < 4; i++) {
		const Vector offset = polar(angle, to_subpixels(radius));
		cx[i] = (center_x + to_pixel(offset.x));
		cy[i] = (center_y + to_pixel(offset.y));
		angle += 0x40;
	}
}

void fire_outward(World &world, int x, int y, int cx, int cy, int speed) {
	const uint8_t angle = angle_towards(cx, cy, x, y);
	world.pellets_add(x, y, angle, speed);
}

}

void World::mima_start() {
	mima = {};
	boss.hp = boss.max_hp = Mima::HP;
	boss.left = boss.left_before = Mima::BASE_LEFT;
	boss.top = boss.top_before = Mima::BASE_TOP;
	boss.width = Mima::W;
	boss.height = Mima::H;
	boss.entrance_frames = Mima::ENTRANCE_FRAMES;
	boss.defeat_frames = DEFEAT_FRAMES;
	mima.phase = 1;
	mima.visible = false;
	mima.meteor_active = true;
	mima.orb_hitbox_active = true;
	mima.hop = -1;
	mima.hop_dir = (random.next15() % 2);
	particles_clear();
}

void World::mima_enter_step() {
	particles_update(ParticleOrigin::TOP_RIGHT);
	if (phase_frame < 20) {
		mima.reveal_h = 0;
		return;
	}
	const int span = (Mima::ENTRANCE_FRAMES - 20);
	const int grown = (((phase_frame - 20) * (Mima::H / 2)) / span);
	mima.reveal_h = ((grown > (Mima::H / 2)) ? (Mima::H / 2) : grown);
	if (phase_frame >= (Mima::ENTRANCE_FRAMES - 2)) {
		mima.visible = true;
		mima.reveal_h = (Mima::H / 2);
	}
}

void World::mima_spreadin(int final_left, int final_top) {
	if (mima.frame < SPREADIN_START_FRAME) {
		return;
	}
	if (mima.frame == SPREADIN_START_FRAME) {
		boss.left = final_left;
		boss.top = final_top;
		mima.reveal_h = 0;
		mima.visible = false;
		return;
	}
	if ((mima.frame % mima.spreadin_interval) != 0) {
		return;
	}
	const int step = (mima.spreadin_speed / mima.spreadin_interval);
	mima.reveal_h = (step * (mima.frame - SPREADIN_START_FRAME));
	if (mima.reveal_h > (Mima::H / 2)) {
		mima.reveal_h = (Mima::H / 2);
		mima.visible = true;
		mima.frame = 0;
	}
}

void World::mima_check_hits() {
	const bool orb_touched = (
		mima.orb_hitbox_active &&
		boss_orb_hits(boss.left, boss.top, 16, 16, 112, 144)
	);
	boss_hit_check(
		orb_touched, (boss.left + 16), (boss.top + 48), 112, 64,
		HIT_POINTS, INVINCIBLE_FRAMES
	);
}

void World::mima_update() {
	missiles_update();
	particles_update(ParticleOrigin::TOP_RIGHT);
	mima.frame++;

	if (mima.phase == 1) {
		switch (mima.pattern) {
		case 0: mima_pattern_square_pellets(); break;
		case 1: mima_pattern_aimed_missiles(); break;
		case 2: mima_pattern_two_squares(); break;
		case 3: mima_pattern_hop(); break;
		}
		if (mima.frame == 0) {
			mima.pattern = ((mima.pattern + 1) % 4);
			if (boss.hp <= Mima::HP_PHASE_1_END) {
				mima.pending_phase_2 = true;
			}
		}
		mima_check_hits();
		if (mima.pending_phase_2 && !boss.invincible) {
			mima.phase = 2;
			mima.frame = 0;
			boss.hit_frame = 0;
			mima.pattern = 0;
			mima.pending_phase_2 = false;
			mima.visible = false;
			mima.reveal_h = 0;
			mima.square_count = 0;
			mima.darken = 0;
			mima.spreadin_interval = 4;
			mima.spreadin_speed = 8;
			boss.left = Mima::BASE_LEFT;
			boss.top = Mima::BASE_TOP;
		}
	} else if (mima.phase == 2) {
		mima_spreadin(Mima::BASE_LEFT, Mima::BASE_TOP);
		if (mima.frame == 0) {
			mima.phase = 3;
			mima.pattern = 0;
			mima.visible = true;
			mima.meteor_active = true;
			mima.casting = false;
			boss.hit_frame = 0;
			mima.orb_hitbox_active = true;
		}
	} else {
		switch (mima.pattern) {
		case 0: mima_pattern_pillars(); break;
		case 1: mima_pattern_halfcircle_missiles(); break;
		case 2: mima_pattern_spray(); break;
		case 3: mima_pattern_lasers(); break;
		}
		if (mima.frame == 0) {
			mima.pattern = ((mima.pattern + 1) % 4);
		}
		mima_check_hits();
	}
}

void World::mima_pattern_square_pellets() {
	static constexpr uint8_t SPEEDS[] = { 64, 72, 80, 88 };
	if (mima.frame < 100) {
		return;
	}
	if (mima.frame == 100) {
		mima.square_count = 1;
		mima.square_radius = SQUARE_RADIUS_START;
		mima.square_angle = 0;
		mima.attack_speed = SPEEDS[int(progress.rank)];
		play_sound(SOUND_BOMB_SIGNS);
	}
	if ((mima.frame % SQUARE_INTERVAL) == 0) {
		const int cx = boss.center_x();
		const int cy = boss.center_y();
		int prev_x[4];
		int prev_y[4];
		set_square_corners(prev_x, prev_y, cx, cy, mima.square_radius, mima.square_angle);
		mima.square_angle += ((mima.frame < 260) ? 12 : -12);
		if (mima.square_radius < SQUARE_RADIUS_FULL) {
			mima.square_radius += SQUARE_INTERVAL;
		} else if (mima.frame > 280) {
			// Quirk: bullets spawn from the previous corner positions before rotation.
			for (int i = 0; i < 4; i++) {
				fire_outward(*this, prev_x[i], prev_y[i], cx, cy, mima.attack_speed);
			}
			play_sound(SOUND_LASER);
		} else {
			for (int i = 0; i < 4; i++) {
				const uint8_t angle = angle_towards(
					prev_x[i], prev_y[i], (player.center_x() - 4), Player::CENTER_Y
				);
				pellets_add(prev_x[i], prev_y[i], angle, (mima.attack_speed / 2));
			}
			play_sound(SOUND_LASER);
		}
		set_square_corners(
			mima.square_corners_x, mima.square_corners_y, cx, cy,
			mima.square_radius, mima.square_angle
		);
	}
	if (mima.frame > 360) {
		mima.square_count = 0;
		mima.frame = 0;
	}
}

void World::mima_pattern_aimed_missiles() {
	static constexpr uint8_t SPEEDS[] = { 96, 104, 112, 118 };
	if (mima.frame < 100) {
		return;
	}
	if (mima.frame == 100) {
		mima.square_count = 1;
		mima.square_radius = SQUARE_RADIUS_START;
		mima.square_angle = 0;
		mima.attack_speed = SPEEDS[int(progress.rank)];
		play_sound(SOUND_BOMB_SIGNS);
	}
	if ((mima.frame % SQUARE_INTERVAL) == 0) {
		const int cx = boss.center_x();
		const int cy = boss.center_y();
		int prev_x[4];
		int prev_y[4];
		set_square_corners(prev_x, prev_y, cx, cy, mima.square_radius, mima.square_angle);
		mima.square_angle -= 12;
		if (mima.square_radius < SQUARE_RADIUS_COMPACT) {
			mima.square_radius += SQUARE_INTERVAL;
		} else if (mima.frame == 224) {
			mima.target_left = player.left;
		} else if (mima.frame > 240) {
			const uint8_t angle = angle_towards(
				cx, cy, (mima.target_left + (Player::W / 2) - (Missile::SIZE / 2)),
				Player::CENTER_Y
			);
			const Vector v = polar(angle, mima.attack_speed);
			const int vx = to_subpixels(to_pixel(v.x));
			const int vy = to_subpixels(to_pixel(v.y));
			for (int i = 0; i < 4; i++) {
				missiles_add(prev_x[i], prev_y[i], vx, vy);
			}
			play_sound(SOUND_BOSS_CHARGE);
		}
		set_square_corners(
			mima.square_corners_x, mima.square_corners_y, cx, cy,
			mima.square_radius, mima.square_angle
		);
	}
	if (mima.frame > 320) {
		mima.square_count = 0;
		mima.frame = 0;
	}
}

void World::mima_pattern_two_squares() {
	static constexpr uint8_t SPEEDS[] = { 64, 72, 80, 88 };
	if (mima.frame == 50) {
		mima.casting = true;
		mima.meteor_active = false;
	}
	if (mima.frame < 100) {
		return;
	}
	if (mima.frame == 100) {
		mima.square_count = 2;
		mima.square_radius = SQUARE_RADIUS_START;
		mima.square_angle = 0;
		mima.attack_speed = SPEEDS[int(progress.rank)];
		play_sound(SOUND_BOMB_SIGNS);
	}
	if ((mima.frame % SQUARE_INTERVAL) == 0) {
		const int cx = boss.center_x();
		const int cy = boss.center_y();
		int ccw_x[4];
		int ccw_y[4];
		int cw_x[4];
		int cw_y[4];
		set_square_corners(ccw_x, ccw_y, cx, cy, mima.square_radius, mima.square_angle);
		set_square_corners(
			cw_x, cw_y, cx, cy, mima.square_radius, uint8_t(0 - mima.square_angle)
		);
		mima.square_angle -= 6;
		if (mima.square_radius < SQUARE_RADIUS_FULL) {
			mima.square_radius += SQUARE_INTERVAL;
		} else {
			pellets_with_cloud = true;
			for (int i = 0; i < 4; i++) {
				fire_outward(*this, ccw_x[i], ccw_y[i], cx, cy, mima.attack_speed);
				fire_outward(*this, cw_x[i], cw_y[i], cx, cy, mima.attack_speed);
			}
			pellets_with_cloud = false;
			play_sound(SOUND_LASER);
		}
	}
	if (mima.frame > 320) {
		mima.square_count = 0;
		mima.casting = false;
		mima.meteor_active = true;
		mima.frame = 0;
	}
}

void World::mima_pattern_hop() {
	static constexpr uint8_t SPEEDS[] = { 30, 35, 40, 45 };
	static constexpr uint8_t COUNTS[] = { 5, 8, 10, 12 };
	if (mima.hop == -1) {
		mima.visible = false;
		mima.meteor_active = false;
		mima.reveal_h = 0;
		mima.hop = 0;
		mima.spreadin_interval = 4;
		mima.spreadin_speed = 16;
		mima.frame = 1;
	}
	if (mima.hop == 0) {
		mima.orb_hitbox_active = false;
		if ((mima.frame >= 10) && ((mima.frame % 4) == 0) && (((mima.frame - 10) * 2) >= (Mima::H / 2))) {
			mima.frame = 0;
		}
	} else {
		if (mima.frame == 4) {
			constexpr int HOP_DISTANCE = (PLAYFIELD_W / 5);
			boss.left = ((mima.hop_dir == 0)
				? ((mima.hop - 1) * HOP_DISTANCE)
				: (PLAYFIELD_RIGHT - (mima.hop * HOP_DISTANCE))
			);
			boss.top = (Mima::BASE_TOP - (PLAYFIELD_H / 14));
		}
		mima.orb_hitbox_active = (mima.frame >= 12);
		mima_spreadin(boss.left, boss.top);
	}
	if (mima.frame != 0) {
		return;
	}
	if (mima.hop != 0) {
		const int count = COUNTS[int(progress.rank)];
		const int speed = SPEEDS[int(progress.rank)];
		uint8_t angle = 0;
		for (int i = 0; i < count; i++) {
			pellets_add(
				boss.center_x(), boss.center_y(), angle, speed,
				PelletMotion::CHASE, speed
			);
			angle += (0x100 / count);
		}
	}
	if (mima.hop >= 4) {
		mima.visible = true;
		mima.darken = 0;
		mima.hop = -1;
		mima.hop_dir ^= 1;
		mima.meteor_active = true;
		mima.orb_hitbox_active = true;
		mima.frame = 0;
	} else {
		mima.hop++;
		mima.darken = mima.hop;
		mima.frame = 1;
		mima.visible = false;
		mima.reveal_h = 0;
	}
}

void World::mima_pattern_pillars() {
	constexpr int START = 100;
	constexpr int DELAY = 20;
	constexpr int CIRCLE_LAST = (START + ((Mima::PILLARS - 1) * DELAY));
	if (mima.frame == 50) {
		mima.casting = true;
		mima.meteor_active = false;
	}
	if (mima.frame < START) {
		return;
	}
	if (mima.frame == START) {
		for (int i = 0; i < Mima::PILLARS; i++) {
			mima.pillar_time[i] = 128;
		}
		mima.pillar_x[0] = (16 + (random.next15() % 48));
		mima.pillar_x[1] = (624 - (random.next15() % 48));
		mima.pillar_x[2] = (64 + (random.next15() % 224));
		mima.pillar_x[3] = (336 + (random.next15() % 224));
		mima.pillar_x[4] = (128 + (random.next15() % 160));
		mima.pillar_x[5] = (336 + (random.next15() % 160));
		mima.pillar_x[6] = (64 + (random.next15() % 224));
		mima.pillar_x[7] = (336 + (random.next15() % 224));
		play_sound(SOUND_BOMB_SIGNS);
	}
	if ((mima.frame <= CIRCLE_LAST) && (((mima.frame - START) % DELAY) == 0)) {
		play_sound(SOUND_MISSILE);
	}
	if (mima.frame == CIRCLE_LAST) {
		mima.casting = false;
		mima.meteor_active = true;
	}
	bool all_done = true;
	for (int i = 0; i < Mima::PILLARS; i++) {
		const bool turn = (
			((mima.frame % Mima::PILLARS) == i) && (mima.frame > (START + (i * DELAY)))
		);
		if (turn) {
			if (mima.pillar_time[i] > 32) {
				mima.pillar_time[i] -= Mima::PILLARS;
			}
			if (mima.pillar_time[i] > 32) {
				// Warning circle and spawn ray drawn in StageArt.
			} else if (mima.pillar_time[i] > 16) {
				if (mima.pillar_time[i] == 32) {
					play_sound(SOUND_LASER);
				}
				if (!player.invincible && (std::abs(player.center_x() - mima.pillar_x[i]) <= PILLAR_HALF_HIT)) {
					hit = true;
				}
				mima.pillar_time[i] -= Mima::PILLARS;
			} else if (mima.pillar_time[i] != -1) {
				pellets_add_group(
					boss.center_x(), boss.center_y(), PelletGroup::AIMED_WIDE_3, 36
				);
				mima.pillar_time[i] = -1;
			}
		}
		if (mima.pillar_time[i] != -1) {
			all_done = false;
		}
	}
	if (all_done) {
		mima.frame = 0;
	}
}

void World::mima_pattern_halfcircle_missiles() {
	// Quirk: the original chops the .5 fraction, so actual speeds are 4, 4, 5, 5.
	static constexpr uint8_t SPEEDS_PX[] = { 4, 4, 5, 5 };
	if (mima.frame < 100) {
		return;
	}
	if (mima.frame == 100) {
		mima.square_count = 1;
		mima.square_radius = SQUARE_RADIUS_START;
		mima.square_angle = 0;
		mima.attack_angle = 0;
		mima.attack_speed = SPEEDS_PX[int(progress.rank)];
		play_sound(SOUND_BOMB_SIGNS);
	}
	if ((mima.frame % SQUARE_INTERVAL) == 0) {
		const int cx = boss.center_x();
		const int cy = boss.center_y();
		int prev_x[4];
		int prev_y[4];
		set_square_corners(prev_x, prev_y, cx, cy, mima.square_radius, mima.square_angle);
		mima.square_angle -= 12;
		if (mima.square_radius < SQUARE_RADIUS_COMPACT) {
			mima.square_radius += SQUARE_INTERVAL;
		} else if ((mima.frame > 180) && ((mima.frame % 16) == 8)) {
			const Vector v = polar_pixels(mima.attack_angle, mima.attack_speed);
			for (int i = 0; i < 4; i++) {
				missiles_add(prev_x[i], prev_y[i], v.x, v.y);
			}
			play_sound(SOUND_BOSS_CHARGE);
			mima.attack_angle += 0x0D;
		}
		set_square_corners(
			mima.square_corners_x, mima.square_corners_y, cx, cy,
			mima.square_radius, mima.square_angle
		);
	}
	if (mima.frame > 340) {
		mima.square_count = 0;
		mima.frame = 0;
	}
}

void World::mima_pattern_spray() {
	static constexpr uint8_t SPEEDS[] = { 32, 40, 48, 56 };
	if (mima.frame < 100) {
		return;
	}
	if (mima.frame == 100) {
		mima.square_count = 1;
		mima.square_radius = SQUARE_RADIUS_START;
		mima.square_angle = 0;
		mima.attack_angle = 0x80;
		mima.attack_speed = SPEEDS[int(progress.rank)];
		play_sound(SOUND_BOMB_SIGNS);
	}
	if ((mima.frame % SQUARE_INTERVAL) == 0) {
		const int cx = boss.center_x();
		const int cy = boss.center_y();
		int prev_x[4];
		int prev_y[4];
		set_square_corners(prev_x, prev_y, cx, cy, mima.square_radius, mima.square_angle);
		mima.square_angle += ((mima.frame > 270) ? 12 : -12);
		if (mima.square_radius < SQUARE_RADIUS_COMPACT) {
			mima.square_radius += SQUARE_INTERVAL;
		} else if (mima.frame > 180) {
			mima.attack_angle += ((mima.frame > 270) ? 12 : -12);
			for (int i = 0; i < 4; i++) {
				pellets_add(prev_x[i], prev_y[i], mima.attack_angle, mima.attack_speed);
			}
			play_sound(SOUND_BOSS_CHARGE);
		}
		set_square_corners(
			mima.square_corners_x, mima.square_corners_y, cx, cy,
			mima.square_radius, mima.square_angle
		);
	}
	if (mima.frame > 370) {
		mima.square_count = 0;
		mima.frame = 0;
	}
}

void World::mima_pattern_lasers() {
	static constexpr uint8_t SPEEDS_X8[] = { 50, 54, 58, 62 };
	if (mima.frame == 50) {
		mima.casting = true;
		mima.meteor_active = false;
	}
	if (mima.frame < 100) {
		return;
	}
	if (mima.frame == 100) {
		mima.square_count = 1;
		mima.square_radius = SQUARE_RADIUS_START;
		mima.square_angle = 0;
		mima.attack_speed = SPEEDS_X8[int(progress.rank)];
		play_sound(SOUND_BOMB_SIGNS);
	}
	if ((mima.frame % SQUARE_INTERVAL) == 0) {
		mima.square_angle += 3;
		if (mima.square_radius < SQUARE_RADIUS_COMPACT) {
			mima.square_radius += SQUARE_INTERVAL;
		}
		set_square_corners(
			mima.square_corners_x, mima.square_corners_y, boss.center_x(),
			boss.center_y(), mima.square_radius, mima.square_angle
		);
	}
	if ((mima.frame > 180) && (mima.frame < 300)) {
		const int i = (mima.frame % 4);
		lasers_spawn(
			i, mima.square_corners_x[i], mima.square_corners_y[i],
			(player.center_x() - 2), PLAYFIELD_BOTTOM, mima.attack_speed, 7, 20, 4
		);
	}
	if (mima.frame > 300) {
		mima.square_count = 0;
		mima.casting = false;
		mima.meteor_active = true;
		mima.frame = 0;
	}
}
