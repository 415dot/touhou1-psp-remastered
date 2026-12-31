#include <cstdlib>

#include "world.hpp"

// Jigoku Stage 15 boss: Kikuri. Shots never reach her; only the orb hits the
// top part of the disc. Uses spirits (souls), falling tears that erupt into
// wide floor ripples, spinning rings, and eye/vertical shootout lasers.

namespace {

constexpr int HIT_POINTS = 7000;
constexpr int INVINCIBLE_FRAMES = 40;
constexpr int HITBOX_LEFT = (Kikuri::DISC_X - 64);
constexpr int HITBOX_RIGHT = (Kikuri::DISC_X + 64 - Orb::W);
constexpr int HITBOX_TOP = ((Kikuri::DISC_Y - 8) - 40); // 132

constexpr int SOUL_AREA_LEFT = (PLAYFIELD_LEFT + (PLAYFIELD_W / 20));
constexpr int SOUL_AREA_RIGHT = (PLAYFIELD_RIGHT - (PLAYFIELD_W / 20) - Kikuri::SOUL_W);
constexpr int SOUL_AREA_TOP = PLAYFIELD_TOP;
constexpr int SOUL_AREA_BOTTOM = PLAYFIELD_BOTTOM;

constexpr uint8_t LASER_COLOR = 10;

// Modern change: ripple half-widths are about two thirds of the original
// 17/49/81 pixel spans (11/33/55 pixels total).
constexpr int RIPPLE_HALF_CENTER = 5;
constexpr int RIPPLE_HALF_INNER = 16;
constexpr int RIPPLE_HALF_OUTER = 27;

int clamp_int(int value, int min_v, int max_v) {
	return ((value < min_v) ? min_v : ((value > max_v) ? max_v : value));
}

}

void World::kikuri_start() {
	kikuri = {};
	boss.hp = boss.max_hp = Kikuri::HP;
	boss.left = boss.left_before = (Kikuri::DISC_X - 64);
	boss.top = boss.top_before = (Kikuri::DISC_Y - 64);
	boss.width = 128;
	boss.height = 128;
	boss.entrance_frames = Kikuri::ENTRANCE_FRAMES;
	boss.defeat_frames = DEFEAT_FRAMES;
	kikuri.phase = 2;
}

void World::kikuri_enter_step() {
	// Visual entrance (barn-door veil + rings) is driven by phase_frame in StageArt.
}

void World::kikuri_check_hits() {
	// Quirk: the original compares orb_top < HITBOX_TOP instead of >, so only
	// the upper edge of the disc takes hits.
	const bool orb_touched = (
		(orb.left > HITBOX_LEFT) && (orb.left < HITBOX_RIGHT) && (orb.top < HITBOX_TOP)
	);
	// Shots never reach Kikuri.
	boss_hit_check(orb_touched, 0, 0, 0, 0, HIT_POINTS, INVINCIBLE_FRAMES);
}

void World::kikuri_soul_move(int i, int dx, int dy) {
	Kikuri::Soul &s = kikuri.souls[i];
	s.left_before = s.left;
	s.top_before = s.top;
	if (s.lock == 0) {
		s.left = clamp_int((s.left + dx), SOUL_AREA_LEFT, SOUL_AREA_RIGHT);
		s.top = clamp_int((s.top + dy), SOUL_AREA_TOP, SOUL_AREA_BOTTOM);
		s.lock = 1;
	} else {
		s.lock = 0;
	}
	if ((kikuri.frame % 12) == 0) {
		s.cel = ((s.cel >= 2) ? 0 : (s.cel + 1));
	}
}

void World::kikuri_tears_add(int left, int top) {
	for (auto &t : kikuri.tears) {
		if (t.frame == 0) {
			t.left = t.left_before = clamp_int(left, SOUL_AREA_LEFT, SOUL_AREA_RIGHT);
			t.top = t.top_before = clamp_int(top, SOUL_AREA_TOP, SOUL_AREA_BOTTOM);
			t.lock = 0;
			t.frame = 1;
			return;
		}
	}
}

void World::kikuri_tears_update() {
	for (auto &t : kikuri.tears) {
		if (t.frame == 0) {
			continue;
		}
		t.left_before = t.left;
		t.top_before = t.top;
		if (t.top <= Kikuri::TEAR_TOP_MAX) {
			if (t.lock == 0) {
				t.top += 8;
				t.lock = 1;
			} else {
				t.lock = 0;
			}
			continue;
		}
		t.frame++;
		if (t.frame < 5) {
			play_sound(SOUND_LASER);
		}
		if (!player.invincible && (t.frame < 60)) {
			const int half = ((t.frame < 10)
				? RIPPLE_HALF_CENTER
				: ((t.frame < 20) ? RIPPLE_HALF_INNER : RIPPLE_HALF_OUTER)
			);
			const int center = (t.left + (Kikuri::TEAR_W / 2));
			if (std::abs(player.center_x() - center) <= half) {
				hit = true;
			}
		}
		if (t.frame >= 75) {
			t = {};
		}
	}
}

void World::kikuri_souls_diagonal(int bx, int by) {
	// Quirk: both axes use cos so the souls drift diagonally instead of elliptically.
	const int c = cos256(uint8_t(kikuri.frame));
	const int vx = ((c * bx) >> 8);
	const int vy = ((c * by) >> 8);
	kikuri_tears_update();
	kikuri_soul_move(0, vx, vy);
	kikuri_soul_move(1, -vx, vy);
}

void World::kikuri_update() {
	Kikuri &k = kikuri;
	k.frame++;

	if (k.phase == 2) {
		kikuri_pattern_spiral();
		kikuri_check_hits();
		if (k.frame == 0) {
			k.patterns_done++;
		}
		if (!boss.invincible && ((boss.hp <= Kikuri::HP_PHASE_2_END) || (k.patterns_done >= 6))) {
			k.phase = 3;
			k.frame = 0;
			boss.hit_frame = 0;
			k.patterns_done = 0;
		}
	} else if (k.phase == 3) {
		if ((k.frame % 20) == 19) {
			if (k.lightball_warmth < 5) {
				k.lightball_warmth++;
			}
		}
		if (k.frame >= 100) {
			k.phase = 4;
			k.frame = 0;
			k.subphase_4 = 0;
		}
	} else if (k.phase == 4) {
		kikuri_pattern_spin_rings();
		if (k.subphase_4 == 0) {
			kikuri_phase4_souls();
		} else {
			kikuri_pattern_souls_spreads();
		}
		kikuri_check_hits();
		if (!boss.invincible && (k.subphase_4 == 2)) {
			k.phase = 5;
			k.phase_6_pattern = 0;
			k.frame = 0;
		}
	} else if (k.phase == 5) {
		kikuri_pattern_drop_tears();
		kikuri_pattern_crossed_lasers();
		kikuri_check_hits();
		if (!boss.invincible && ((boss.hp <= Kikuri::HP_PHASE_5_END) || (k.frame > 1600))) {
			k.phase = 6;
			k.frame = 0;
			boss.hit_frame = 0;
			k.patterns_done = 0;
		}
	} else {
		kikuri_pattern_souls_aimed();
		switch (k.phase_6_pattern) {
		case 0: kikuri_pattern_4_spiral(); break;
		case 1: kikuri_pattern_left_eye_lasers(); break;
		case 2: kikuri_pattern_rain_lines(); break;
		case 3: kikuri_pattern_vertical_lasers(); break;
		}
		if (k.frame == 0) {
			k.patterns_done++;
		}
		// Hidden timeout in the original: after 30 patterns, one more hit ends the fight.
		if (k.patterns_done > 29) {
			boss.hp = 1;
		}
		kikuri_check_hits();
	}
}

void World::kikuri_pattern_spiral() {
	static constexpr uint8_t INTERVALS[] = { 4, 3, 2, 1 };
	static constexpr uint8_t DISTANCES[] = { 90, 90, 90, 50 };
	Kikuri &k = kikuri;
	if (k.frame < 100) {
		return;
	}
	if (k.frame == 100) {
		k.spiral_angle = 0;
		k.spiral_drift = 0;
		k.spiral_interval = INTERVALS[int(progress.rank)];
		k.spiral_dist = DISTANCES[int(progress.rank)];
	}
	if ((k.frame % k.spiral_interval) == 0) {
		const Vector off0 = polar(k.spiral_angle, to_subpixels(k.spiral_dist));
		pellets_add(
			(Kikuri::DISC_X + to_pixel(off0.x)), (Kikuri::DISC_Y + to_pixel(off0.y)),
			uint8_t(k.spiral_angle + k.spiral_drift), 50
		);
		const uint8_t opp = uint8_t(k.spiral_angle + 0x80);
		const Vector off1 = polar(opp, to_subpixels(k.spiral_dist));
		pellets_add(
			(Kikuri::DISC_X + to_pixel(off1.x)), (Kikuri::DISC_Y + to_pixel(off1.y)),
			uint8_t(opp + k.spiral_drift), 50
		);
		if (k.frame >= 900) {
			k.frame = 0;
		}
		k.spiral_angle -= 8;
		k.spiral_drift++;
	}
}

void World::kikuri_pattern_spin_rings() {
	static constexpr uint8_t INTERVALS[] = { 80, 60, 55, 50 };
	if ((kikuri.frame % INTERVALS[int(progress.rank)]) != 0) {
		return;
	}
	const uint8_t aim = angle_towards(
		Kikuri::LIGHTBALL_X, Kikuri::LIGHTBALL_Y,
		(player.center_x() + 4), (Player::CENTER_Y + 4)
	);
	for (int i = 0; i < 8; i++) {
		const Vector off = polar(uint8_t(i * 32), to_subpixels(16));
		pellets_add(
			(Kikuri::LIGHTBALL_X - 4 + to_pixel(off.x)),
			(Kikuri::LIGHTBALL_Y + to_pixel(off.y)),
			aim, 48, PelletMotion::SPIN, 32,
			(Kikuri::LIGHTBALL_X - Pellet::SIZE), Kikuri::LIGHTBALL_Y
		);
	}
}

void World::kikuri_phase4_souls() {
	Kikuri &k = kikuri;
	if (k.frame == 200) {
		for (int i = 0; i < Kikuri::SOULS; i++) {
			k.souls[i] = {};
			k.souls[i].active = true;
			k.souls[i].left = k.souls[i].left_before = (Kikuri::LIGHTBALL_X - (Kikuri::SOUL_W / 2));
			k.souls[i].top = k.souls[i].top_before = (Kikuri::LIGHTBALL_Y - (Kikuri::SOUL_H / 2));
		}
	} else if ((k.frame > 200) && ((k.frame % 2) == 0)) {
		kikuri_soul_move(0, -4, -3);
		kikuri_soul_move(1, 4, -3);
		if (k.souls[0].top < (SOUL_AREA_TOP + 32)) {
			k.subphase_4 = 1;
		}
	}
}

void World::kikuri_pattern_souls_spreads() {
	static constexpr PelletGroup GROUPS[] = {
		PelletGroup::AIMED_WIDE_2, PelletGroup::AIMED_WIDE_3,
		PelletGroup::AIMED_WIDE_5, PelletGroup::WIDE_5, // Quirk: Lunatic not aimed.
	};
	kikuri_soul_move(0, 0, 0);
	kikuri_soul_move(1, 0, 0);
	if ((kikuri.frame % 80) == 0) {
		for (int i = 0; i < Kikuri::SOULS; i++) {
			pellets_add_group(
				(kikuri.souls[i].center_x() - 4), (kikuri.souls[i].center_y() - 8),
				GROUPS[int(progress.rank)], 55
			);
		}
	}
	if (kikuri.frame > 600) {
		kikuri.subphase_4 = 2;
	}
}

void World::kikuri_pattern_drop_tears() {
	static constexpr uint8_t INTERVALS[] = { 200, 160, 140, 120 };
	if ((kikuri.frame < 10) || (kikuri.pattern_param == 0)) {
		kikuri.pattern_param = INTERVALS[int(progress.rank)];
	}
	if ((kikuri.frame % kikuri.pattern_param) == 0) {
		for (int i = 0; i < Kikuri::SOULS; i++) {
			// Quirk: shifted 4px left instead of half the tear width.
			kikuri_tears_add(
				(kikuri.souls[i].center_x() - (Kikuri::TEAR_W / 4)),
				(kikuri.souls[i].center_y() - (Kikuri::TEAR_H / 2))
			);
		}
	}
	kikuri_souls_diagonal(6, 2);
}

void World::kikuri_pattern_crossed_lasers() {
	if ((kikuri.frame > 200) && ((kikuri.frame % 200) == 0)) {
		constexpr int OFFSET_X = ((PLAYFIELD_W / 10) - 4);
		lasers_spawn(
			0, Kikuri::EYE_LEFT_X, Kikuri::EYE_Y,
			(player.left + OFFSET_X), PLAYFIELD_BOTTOM, 50, LASER_COLOR, 20, 8
		);
		lasers_spawn(
			1, Kikuri::EYE_RIGHT_X, Kikuri::EYE_Y,
			(player.left - OFFSET_X), PLAYFIELD_BOTTOM, 50, LASER_COLOR, 20, 8
		);
		play_sound(SOUND_BOSS_CHARGE);
	}
}

void World::kikuri_pattern_souls_aimed() {
	if ((kikuri.frame % 200) == 0) {
		for (int i = 0; i < Kikuri::SOULS; i++) {
			pellets_add_group(
				(kikuri.souls[i].center_x() - 4), (kikuri.souls[i].center_y() - 4),
				PelletGroup::AIMED_1, 40
			);
		}
	}
	kikuri_souls_diagonal(4, 2);
}

void World::kikuri_pattern_4_spiral() {
	static constexpr uint8_t INTERVALS[] = { 14, 8, 6, 4 };
	Kikuri &k = kikuri;
	if (k.frame < 100) {
		return;
	}
	if (k.frame == 100) {
		k.spiral_angle = 0x20;
		k.spiral_interval = INTERVALS[int(progress.rank)];
	}
	if ((k.frame % k.spiral_interval) == 0) {
		for (int side = 0; side < 2; side++) {
			const uint8_t ring_angle = uint8_t((k.frame * 4) + (side * 0x80));
			const Vector off = polar(ring_angle, to_subpixels(Kikuri::DISC_RADIUS));
			const int lx = (Kikuri::DISC_X + to_pixel(off.x));
			const int ly = (Kikuri::DISC_Y + to_pixel(off.y));
			for (int d = 0; d < 4; d++) {
				pellets_add(lx, ly, uint8_t(k.spiral_angle + (d * 0x40)), 36);
			}
		}
		if (k.frame <= 600) {
			k.spiral_angle -= 5;
		} else {
			k.frame = 0;
			k.phase_6_pattern = 1;
		}
	}
}

void World::kikuri_pattern_left_eye_lasers() {
	static constexpr uint8_t SPEEDS_X8[] = { 52, 56, 60, 64 };
	constexpr int RANGE_X = ((PLAYFIELD_W / 10) - 4);
	Kikuri &k = kikuri;
	if (k.frame <= 200) {
		return;
	}
	if (k.frame == 250) {
		k.pattern_param = SPEEDS_X8[int(progress.rank)];
	}
	if ((k.frame >= 250) && (k.frame <= 400) && (((k.frame - 250) % 30) == 0)) {
		const int slot = ((k.frame - 250) / 30);
		const int offset = ((random.next15() % (RANGE_X * 2)) - RANGE_X);
		lasers_spawn(
			slot, Kikuri::EYE_LEFT_X, Kikuri::EYE_Y,
			(player.left + offset), PLAYFIELD_BOTTOM, k.pattern_param, LASER_COLOR, 20, 4
		);
		play_sound(SOUND_BOSS_CHARGE);
	}
	if (k.frame > 500) {
		k.frame = 0;
		k.phase_6_pattern = 2;
	}
}

void World::kikuri_pattern_rain_lines() {
	// Quirk: reuses pattern_param from left_eye_lasers (52, 56, 60, 64) as the interval.
	if ((kikuri.frame > 100) && kikuri.pattern_param && ((kikuri.frame % kikuri.pattern_param) == 0)) {
		for (int i = 0; i < Kikuri::SOULS; i++) {
			const int lx = (kikuri.souls[i].center_x() - 4);
			const int ly = (kikuri.souls[i].center_y() - 4);
			pellets_add(lx, ly, 0x00, 48, PelletMotion::GRAVITY, 1);
			pellets_add(lx, ly, 0x00, 32, PelletMotion::GRAVITY, 1);
			pellets_add(lx, ly, 0x00, 16, PelletMotion::GRAVITY, 1);
			pellets_add(lx, ly, 0x80, 16, PelletMotion::GRAVITY, 1);
			pellets_add(lx, ly, 0x80, 32, PelletMotion::GRAVITY, 1);
			pellets_add(lx, ly, 0x80, 48, PelletMotion::GRAVITY, 1);
			play_sound(SOUND_LASER);
		}
	}
	if (kikuri.frame > 250) {
		kikuri.frame = 0;
		kikuri.phase_6_pattern = 3;
	}
}

void World::kikuri_pattern_vertical_lasers() {
	static constexpr uint8_t SPEEDS_X8[] = { 60, 64, 68, 72 };
	static constexpr uint8_t HALF_RANGES[] = { 0, 10, 16, 20 };
	constexpr int START = 100;
	constexpr int INTERVAL = 10;
	constexpr int END = (START + ((LASERS - 1) * INTERVAL));
	Kikuri &k = kikuri;
	if (k.frame < START) {
		return;
	}
	if (k.frame == START) {
		k.pattern_param = SPEEDS_X8[int(progress.rank)];
		k.laser_half_range = HALF_RANGES[int(progress.rank)];
	}
	if (((k.frame - START) % INTERVAL) == 0) {
		const int i = ((k.frame - START) / INTERVAL);
		const int range = ((k.laser_half_range * 2) + 1);
		const int offset = ((random.next15() % range) - k.laser_half_range);
		const int x = (PLAYFIELD_LEFT + (i * (PLAYFIELD_W / LASERS)) + offset);
		lasers_spawn(
			i, x, PLAYFIELD_TOP, x, PLAYFIELD_BOTTOM, k.pattern_param, LASER_COLOR, 20, 8
		);
		play_sound(SOUND_BOSS_CHARGE);
	}
	if (k.frame >= END) {
		k.frame = 0;
		k.phase_6_pattern = 0;
	}
}
