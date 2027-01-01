#include <cstdlib>

#include "world.hpp"

// Makai Stage 10 boss: YuugenMagan. Five floating eyes arranged over the
// shrine's kimono figure; only open, visible eyes take orb hits (shots never
// hit). Features downward lasers, missile pairs, circular pellet sprays,
// sweeping lasers, and a spinning/growing/slamming pentagram.

namespace {

constexpr int PLAYFIELD_CENTER_Y = (PLAYFIELD_TOP + (PLAYFIELD_H / 2));
constexpr int EYE_W = YuugenMagan::EYE_W;
constexpr int EYE_H = YuugenMagan::EYE_H;
constexpr int LAT_DIST_X = 224;
constexpr int SOUTH_DIST_X = 96;
constexpr int NORTH_TOP = PLAYFIELD_TOP;
constexpr int LAT_TOP = (NORTH_TOP + 64);
constexpr int SOUTH_TOP = (LAT_TOP + 48);

constexpr int WEST_LEFT = (PLAYFIELD_CENTER_X - LAT_DIST_X - (EYE_W / 2));
constexpr int EAST_LEFT = (PLAYFIELD_CENTER_X + LAT_DIST_X - (EYE_W / 2));
constexpr int SW_LEFT = (PLAYFIELD_CENTER_X - SOUTH_DIST_X - (EYE_W / 2));
constexpr int SE_LEFT = (PLAYFIELD_CENTER_X + SOUTH_DIST_X - (EYE_W / 2));
constexpr int NORTH_LEFT = (PLAYFIELD_CENTER_X - (EYE_W / 2));

constexpr uint8_t BIT_W = (1u << YuugenMagan::WEST);
constexpr uint8_t BIT_E = (1u << YuugenMagan::EAST);
constexpr uint8_t BIT_SW = (1u << YuugenMagan::SOUTHWEST);
constexpr uint8_t BIT_SE = (1u << YuugenMagan::SOUTHEAST);
constexpr uint8_t BIT_N = (1u << YuugenMagan::NORTH);
constexpr uint8_t BIT_LAT = (BIT_W | BIT_E);
constexpr uint8_t BIT_SOUTH = (BIT_SW | BIT_SE);
constexpr uint8_t BIT_ALL = (BIT_LAT | BIT_SOUTH | BIT_N);

// Parts of the colour of the sign in the background.
enum { RED, GREEN, BLUE, UNCHANGED };

constexpr int EYE_OPEN_FRAMES = 60;
constexpr int EYE_TOGGLE_FRAMES = 70;
constexpr int PREP_FRAMES = 100;
constexpr int SUB_TIMEOUT = 200;
constexpr int INVINCIBLE_FRAMES = 40;

constexpr int PENT_FINAL_R = 64;
constexpr int PENT_TARGET_Y = 189;
constexpr uint8_t PENT_ANGLE_INIT = 0xC0;
constexpr int PENT_SHRINK_DIST = (LAT_DIST_X - PENT_FINAL_R);

// Modern change: line bullets use a 20px lethal width around [x2] (of 30px).
constexpr int LINE_HIT_HALF = 10;
// Modern change: downward lasers use 10px width around offcenter_x (of 16px);
// East eye retains its wider quirk scaled to 26px (of 40px).
constexpr int DOWN_LASER_HALF = 5;
constexpr int DOWN_LASER_EAST_LEFT = -17;
constexpr int DOWN_LASER_EAST_RIGHT = 9;

constexpr int MISSILE_OFF_X = ((EYE_W / 2) + 4 - (Missile::SIZE / 2));
constexpr int MISSILE_OFF_Y = ((EYE_H / 2) + 12 - (Missile::SIZE / 2));

int rank_pick(Rank rank, int e, int n, int h, int l) {
	switch (rank) {
	case Rank::EASY: return e;
	case Rank::NORMAL: return n;
	case Rank::HARD: return h;
	case Rank::LUNATIC: return l;
	}
	return n;
}

int shrink_x(const YuugenMagan::Eye *eyes, int id, int d) {
	constexpr int DIST_SOUTH = int(SOUTH_DIST_X - (PENT_FINAL_R * 0.587f));
	constexpr int DIV_SOUTH = ((PENT_SHRINK_DIST / DIST_SOUTH) + 1);
	switch (id) {
	case YuugenMagan::WEST: return (eyes[id].offcenter_x() + d);
	case YuugenMagan::EAST: return (eyes[id].offcenter_x() - d);
	case YuugenMagan::SOUTHWEST: return (eyes[id].offcenter_x() + (d / DIV_SOUTH));
	case YuugenMagan::SOUTHEAST: return (eyes[id].offcenter_x() - (d / DIV_SOUTH));
	default: return eyes[id].offcenter_x();
	}
}

int shrink_y(const YuugenMagan::Eye *eyes, int id, int d) {
	constexpr int TN = int(PLAYFIELD_CENTER_Y - PENT_FINAL_R);
	constexpr int TL = int(PLAYFIELD_CENTER_Y - (PENT_FINAL_R * 0.309f));
	constexpr int TS = int(PLAYFIELD_CENTER_Y + (PENT_FINAL_R * 0.809f));
	constexpr int DN = (TN - (NORTH_TOP + (EYE_H / 2)));
	constexpr int DL = (TL - (LAT_TOP + (EYE_H / 2)));
	constexpr int DS = (TS - (LAT_TOP + (EYE_H / 2)));
	constexpr int DIV_N = (PENT_SHRINK_DIST / DN);
	constexpr int DIV_L = ((PENT_SHRINK_DIST / DL) + 1);
	constexpr int DIV_S = ((PENT_SHRINK_DIST / DS) + 1);
	switch (id) {
	case YuugenMagan::WEST:
	case YuugenMagan::EAST: return (eyes[id].iris_top() + (d / DIV_L));
	case YuugenMagan::SOUTHWEST:
	case YuugenMagan::SOUTHEAST: return (eyes[id].iris_top() + (d / DIV_S));
	default: return (eyes[id].iris_top() + (d / DIV_N));
	}
}

}

void World::yuugenmagan_start() {
	yuugenmagan = {};
	YuugenMagan &y = yuugenmagan;
	boss.hp = boss.max_hp = YuugenMagan::HP;
	boss.left = boss.left_before = NORTH_LEFT;
	boss.top = boss.top_before = NORTH_TOP;
	boss.width = EYE_W;
	boss.height = EYE_H;
	boss.entrance_frames = YuugenMagan::ENTRANCE_FRAMES;
	boss.defeat_frames = YuugenMagan::DEFEAT_FRAMES;
	y.eyes[YuugenMagan::WEST] = { WEST_LEFT, LAT_TOP, YuugenMagan::HIDDEN, false };
	y.eyes[YuugenMagan::EAST] = { EAST_LEFT, LAT_TOP, YuugenMagan::HIDDEN, false };
	y.eyes[YuugenMagan::SOUTHWEST] = { SW_LEFT, SOUTH_TOP, YuugenMagan::HIDDEN, false };
	y.eyes[YuugenMagan::SOUTHEAST] = { SE_LEFT, SOUTH_TOP, YuugenMagan::HIDDEN, false };
	y.eyes[YuugenMagan::NORTH] = { NORTH_LEFT, NORTH_TOP, YuugenMagan::HIDDEN, false };
}

void World::yuugenmagan_enter_step() {
	if ((phase_frame % 25) == 0) {
		play_sound(SOUND_BOSS_CHARGE);
	}
}

void World::yuugenmagan_lines_clear() {
	yuugenmagan.line_count = 0;
	for (auto &l : yuugenmagan.lines) {
		l = {};
	}
}

void World::yuugenmagan_line_add(int x1, int y1, int x2, int y2, bool vertical) {
	YuugenMagan &y = yuugenmagan;
	if (y.line_count >= YuugenMagan::LINES_MAX) {
		return;
	}
	y.lines[y.line_count++] = { true, vertical, x1, y1, x2, y2 };
	if (!player.invincible && !vertical) {
		if ((std::abs(x2 - player.center_x()) < LINE_HIT_HALF) && (y2 > Player::CENTER_Y)) {
			hit = true;
		}
	}
}

// Call it in each frame in which eyes open and close.
void World::yuugenmagan_recolor_sign(int darker, int brighter, int counter) {
	int8_t *color = yuugenmagan.sign_color;
	if ((counter % 10) == 0) {
		return;
	}
	if ((darker != UNCHANGED) && (color[darker] > 0)) {
		color[darker]--;
	}
	if (brighter != UNCHANGED) {
		color[brighter] = int8_t(uint8_t(color[brighter]) + 1);
	}
}

void World::yuugenmagan_track_eyes(uint8_t mask) {
	for (int i = 0; i < YuugenMagan::EYES; i++) {
		if (!(mask & (1u << i))) {
			continue;
		}
		auto &e = yuugenmagan.eyes[i];
		const int dx = (e.center_x() - player.left);
		if (dx > (EYE_W / 2)) {
			e.cel = YuugenMagan::LEFT;
		} else if (dx < -(EYE_W / 2)) {
			e.cel = YuugenMagan::RIGHT;
		} else {
			e.cel = YuugenMagan::DOWN;
		}
	}
}

void World::yuugenmagan_toggle_eyes(uint8_t close_mask, uint8_t open_mask, int counter) {
	const auto set_cel = [&](uint8_t mask, uint8_t cel) {
		for (int i = 0; i < YuugenMagan::EYES; i++) {
			if (mask & (1u << i)) {
				yuugenmagan.eyes[i].cel = cel;
			}
		}
	};
	const auto set_hb = [&](uint8_t mask, bool active) {
		for (int i = 0; i < YuugenMagan::EYES; i++) {
			if (mask & (1u << i)) {
				yuugenmagan.eyes[i].hitbox_active = active;
			}
		}
	};
	if (counter == (EYE_OPEN_FRAMES / 3)) {
		set_cel(close_mask, YuugenMagan::HALFOPEN);
		set_cel(open_mask, YuugenMagan::CLOSED);
		set_hb(open_mask, true);
	} else if (counter == ((EYE_OPEN_FRAMES / 3) * 2)) {
		set_cel(close_mask, YuugenMagan::CLOSED);
		set_cel(open_mask, YuugenMagan::HALFOPEN);
		set_hb(close_mask, false);
	} else if (counter == EYE_OPEN_FRAMES) {
		set_cel(close_mask, YuugenMagan::HIDDEN);
		set_cel(open_mask, YuugenMagan::AHEAD);
	}
}

void World::yuugenmagan_check_hits() {
	bool touched = false;
	for (const auto &e : yuugenmagan.eyes) {
		if (e.hitbox_active && (e.cel != YuugenMagan::HIDDEN)) {
			if (boss_orb_hits(e.left, e.top, -4, -4, (EYE_W + 4), EYE_H)) {
				touched = true;
				boss.left = e.left;
				boss.top = e.top;
				break;
			}
		}
	}
	// Shots never damage YuugenMagan.
	boss_hit_check(touched, 0, 0, 0, 0, YuugenMagan::HIT_POINTS, INVINCIBLE_FRAMES);
}

void World::yuugenmagan_pentagram_corners(int angle_offset) {
	YuugenMagan &y = yuugenmagan;
	for (int i = 0; i < 5; i++) {
		const uint8_t a = uint8_t(angle_offset + (i * (256 / 5)));
		const Vector v = polar(a, to_subpixels(y.pent_radius));
		y.pent_x[i] = (y.pent_cx + to_pixel(v.x));
		y.pent_y[i] = (y.pent_cy + to_pixel(v.y));
	}
}

void World::yuugenmagan_pentagram_draw() {
	YuugenMagan &y = yuugenmagan;
	static constexpr int ORDER[5][2] = { { 0, 2 }, { 2, 4 }, { 4, 1 }, { 1, 3 }, { 3, 0 } };
	for (const auto &seg : ORDER) {
		yuugenmagan_line_add(y.pent_x[seg[0]], y.pent_y[seg[0]], y.pent_x[seg[1]], y.pent_y[seg[1]]);
	}
}

void World::yuugenmagan_pentagram_aim() {
	YuugenMagan &y = yuugenmagan;
	const uint8_t a = angle_towards(y.pent_cx, y.pent_cy, player.left, PLAYFIELD_BOTTOM);
	const Vector v = polar(a, to_subpixels(4));
	y.pent_vx = to_pixel(v.x);
	y.pent_vy = to_pixel(v.y);
}

void World::yuugenmagan_update() {
	YuugenMagan &y = yuugenmagan;
	yuugenmagan_lines_clear();
	missiles_update();

	const auto fire_eye_iris = [&](int id, PelletGroup group, int speed) {
		const auto &e = y.eyes[id];
		pellets_add_group((e.center_x() - (Pellet::SIZE / 2)), (e.iris_center_y() - (Pellet::SIZE / 2)), group, speed);
	};
	const auto fire_eye_bottom = [&](int id, PelletGroup group, int speed) {
		const auto &e = y.eyes[id];
		pellets_add_group((e.center_x() - (Pellet::SIZE / 2)), (e.pupil_bottom() - (Pellet::SIZE / 2)), group, speed);
	};
	const auto fire_eye_angle = [&](int id, bool mirror, uint8_t angle, int speed, PelletMotion m = PelletMotion::REGULAR, int ms = 0) {
		const auto &e = y.eyes[id];
		pellets_add(
			(e.center_x() - (Pellet::SIZE / 2)), (e.pupil_bottom() - (Pellet::SIZE / 2)),
			(mirror ? uint8_t(0x80 - angle) : angle), speed, m, ms
		);
	};
	const auto fire_missile_pair = [&](uint8_t a_sw, uint8_t a_se) {
		const Vector v1 = polar_pixels(a_sw, 8);
		missiles_add((y.eyes[YuugenMagan::SOUTHWEST].left + MISSILE_OFF_X), (y.eyes[YuugenMagan::SOUTHWEST].top + MISSILE_OFF_Y), v1.x, v1.y);
		const Vector v2 = polar_pixels(a_se, 8);
		missiles_add((y.eyes[YuugenMagan::SOUTHEAST].left + MISSILE_OFF_X), (y.eyes[YuugenMagan::SOUTHEAST].top + MISSILE_OFF_Y), v2.x, v2.y);
	};
	const auto missile_angle = [&](int id, int tx) {
		const auto &e = y.eyes[id];
		// Quirk: adds the offsets of the missile instead of subtracting them, so
		// the missiles aim to the right of the player.
		return angle_towards(
			0, 0, (tx - e.left + MISSILE_OFF_X), (PLAYFIELD_BOTTOM - e.top + MISSILE_OFF_Y)
		);
	};
	const auto next_phase = [&](int p) {
		y.phase = p;
		y.frame = 0;
		boss.hit_frame = 0;
		y.subphase = 0;
		y.iterations = 0;
		y.missile_count = 0;
		y.sub_frame = 0;
		y.x_edge_offset = 0;
	};
	const auto open_anim = [&](int id, int f0) {
		const int d = (y.frame - f0);
		y.eyes[id].cel = ((d < 20) ? YuugenMagan::CLOSED : ((d < 40) ? YuugenMagan::HALFOPEN : ((d < 60) ? YuugenMagan::AHEAD : YuugenMagan::DOWN)));
	};

	const auto missile_pattern = [&](int variations, bool clock_mode) {
		yuugenmagan_track_eyes(BIT_SOUTH);
		const int step = (y.subphase % 4);
		const int var = (y.subphase / 4);
		if ((y.frame >= (PREP_FRAMES - 10)) && (y.subphase == 0)) {
			y.eyes[YuugenMagan::SOUTHWEST].cel = YuugenMagan::CLOSED;
			y.eyes[YuugenMagan::SOUTHEAST].cel = YuugenMagan::CLOSED;
		}
		if ((y.frame == PREP_FRAMES) || (step == 1)) {
			if (y.subphase == 0) {
				y.subphase = (((random.next15() % variations) * 4) + 1);
				y.target_left = (player.left - (Missile::SIZE / 2));
				y.angle_sw = uint8_t(missile_angle(YuugenMagan::SOUTHWEST, y.target_left) - 0x10);
				y.angle_se = uint8_t(missile_angle(YuugenMagan::SOUTHEAST, y.target_left) + 0x10);
			}
			if ((y.frame % 8) == 0) {
				fire_missile_pair(y.angle_sw, y.angle_se);
			}
			if (y.frame == SUB_TIMEOUT) {
				y.subphase++;
				y.missile_count = 0;
			}
		}
		if ((step == 2) && ((y.frame % 8) == 1)) {
			y.missile_count++;
			if (!clock_mode) {
				y.angle_sw -= 0x02;
				y.angle_se += 0x02;
			} else if (var == 0) {
				y.angle_sw -= 0x02;
				y.angle_se -= 0x02;
			} else {
				y.angle_sw += 0x02;
				y.angle_se += 0x02;
			}
			fire_missile_pair(y.angle_sw, y.angle_se);
			if (y.missile_count > 10) {
				y.subphase++;
				y.missile_count = 0;
			}
		} else if ((step == 3) && ((y.frame % 8) == 1)) {
			y.missile_count++;
			if (!clock_mode) {
				if (var == 0) y.angle_sw += 0x04;
				else if (var == 1) y.angle_se -= 0x04;
				else { y.angle_sw += 0x02; y.angle_se -= 0x02; }
			} else {
				if (var == 0) { y.angle_sw += 0x03; y.angle_se += 0x03; }
				else { y.angle_sw -= 0x03; y.angle_se -= 0x03; }
			}
			fire_missile_pair(y.angle_sw, y.angle_se);
			if (y.missile_count > 10) {
				y.subphase = 0;
				y.missile_count = 0;
				y.frame = 0;
				y.iterations++;
			}
		}
	};

	y.frame++;
	switch (y.phase) {
	case 0: {
		if ((y.frame % 40) == 0) {
			y.sign_color[RED]++;
			y.sign_color[GREEN]++;
		}
		if ((y.frame >= 100) && (y.frame <= 160)) {
			open_anim(YuugenMagan::WEST, 100);
			open_anim(YuugenMagan::EAST, 100);
		}
		if ((y.frame >= 120) && (y.frame <= 180)) {
			open_anim(YuugenMagan::SOUTHWEST, 120);
			open_anim(YuugenMagan::SOUTHEAST, 120);
		}
		if ((y.frame >= 140) && (y.frame <= 200)) {
			open_anim(YuugenMagan::NORTH, 140);
		}
		if (y.frame > 160) {
			const auto down_laser = [&](int id, bool east_quirk) {
				const auto &e = y.eyes[id];
				const int lx = e.offcenter_x();
				yuugenmagan_line_add(lx, e.iris_top(), lx, (PLAYFIELD_BOTTOM - 2), true);
				if (!player.invincible) {
					if (east_quirk) {
						const int d = (player.left - lx);
						if ((d > DOWN_LASER_EAST_LEFT) && (d < DOWN_LASER_EAST_RIGHT)) hit = true;
					} else if (std::abs(player.center_x() - lx) < DOWN_LASER_HALF) {
						hit = true;
					}
				}
			};
			if (y.frame < 300) {
				down_laser(YuugenMagan::WEST, false);
				down_laser(YuugenMagan::EAST, true);
			}
			if ((y.frame > 180) && (y.frame < 320)) {
				down_laser(YuugenMagan::SOUTHWEST, false);
				down_laser(YuugenMagan::SOUTHEAST, false);
			}
			if (y.frame > 200) {
				down_laser(YuugenMagan::NORTH, false);
			}
		}
		if (y.frame == 240) {
			for (auto &e : y.eyes) { e.cel = YuugenMagan::HALFOPEN; e.hitbox_active = false; }
			// Quirk: Hard fires 3 eyes here; Lunatic fires all 5 at frame 260.
			if (progress.rank == Rank::HARD) {
				fire_eye_iris(YuugenMagan::NORTH, PelletGroup::AIMED_WIDE_5, 54);
				fire_eye_iris(YuugenMagan::SOUTHEAST, PelletGroup::AIMED_WIDE_5, 54);
				fire_eye_iris(YuugenMagan::SOUTHWEST, PelletGroup::AIMED_WIDE_5, 54);
			}
		} else if (y.frame == 260) {
			for (auto &e : y.eyes) e.cel = YuugenMagan::CLOSED;
			if (progress.rank == Rank::LUNATIC) {
				for (int i = 0; i < 5; i++) fire_eye_iris(i, PelletGroup::AIMED_WIDE_5, 54);
			}
		} else if (y.frame == 280) {
			for (auto &e : y.eyes) e.cel = YuugenMagan::HIDDEN;
		} else if (y.frame == 300) {
			y.eyes[YuugenMagan::WEST].cel = y.eyes[YuugenMagan::EAST].cel = YuugenMagan::CLOSED;
		} else if (y.frame == 320) {
			y.eyes[YuugenMagan::WEST].cel = y.eyes[YuugenMagan::EAST].cel = YuugenMagan::HALFOPEN;
			y.eyes[YuugenMagan::WEST].hitbox_active = y.eyes[YuugenMagan::EAST].hitbox_active = true;
		} else if (y.frame > 330) {
			y.phase = 1;
			y.frame = 0;
			boss.invincible = false;
			y.interval = rank_pick(progress.rank, 350, 300, 200, 130);
		}
		break;
	}
	case 1: {
		yuugenmagan_track_eyes(BIT_LAT);
		const int m = (y.frame % y.interval);
		if (m == 10) { fire_eye_bottom(YuugenMagan::WEST, PelletGroup::AIMED_WIDE_2, 24); fire_eye_bottom(YuugenMagan::EAST, PelletGroup::AIMED_WIDE_2, 24); }
		else if (m == 25) { fire_eye_bottom(YuugenMagan::WEST, PelletGroup::AIMED_WIDE_2, 28); fire_eye_bottom(YuugenMagan::EAST, PelletGroup::AIMED_WIDE_2, 28); }
		else if (m == 40) { fire_eye_bottom(YuugenMagan::WEST, PelletGroup::AIMED_WIDE_2, 32); fire_eye_bottom(YuugenMagan::EAST, PelletGroup::AIMED_WIDE_2, 32); }
		else if (m == 60) { fire_eye_bottom(YuugenMagan::WEST, PelletGroup::AIMED_WIDE_2, 44); fire_eye_bottom(YuugenMagan::EAST, PelletGroup::AIMED_WIDE_2, 44); }
		else if (m == 80) { fire_eye_bottom(YuugenMagan::WEST, PelletGroup::AIMED_WIDE_2, 50); fire_eye_bottom(YuugenMagan::EAST, PelletGroup::AIMED_WIDE_2, 50); }
		else if (m == 110) { fire_eye_bottom(YuugenMagan::WEST, PelletGroup::AIMED_1, 68); fire_eye_bottom(YuugenMagan::EAST, PelletGroup::AIMED_1, 68); }
		yuugenmagan_check_hits();
		if ((boss.hp <= 15) || (y.frame > 1100)) next_phase(2);
		break;
	}
	case 2:
		yuugenmagan_toggle_eyes(BIT_LAT, BIT_SOUTH, y.frame);
		yuugenmagan_recolor_sign(RED, BLUE, y.frame);
		if (y.frame >= EYE_TOGGLE_FRAMES) next_phase(3);
		break;
	case 3:
		missile_pattern(3, false);
		yuugenmagan_check_hits();
		if ((boss.hp <= 12) || (y.iterations >= 5)) next_phase(4);
		break;
	case 4:
		yuugenmagan_toggle_eyes(BIT_SOUTH, BIT_LAT, y.frame);
		yuugenmagan_recolor_sign(GREEN, RED, y.frame);
		if (y.frame >= EYE_TOGGLE_FRAMES) {
			next_phase(5);
			y.interval = rank_pick(progress.rank, 12, 8, 4, 2);
			y.pellet_angle = 0;
		}
		break;
	case 5: {
		y.sub_frame++;
		y.pellet_angle--;
		yuugenmagan_track_eyes(BIT_LAT);
		if ((y.frame == PREP_FRAMES) && (y.subphase == 0)) {
			y.sub_frame = 0;
			y.subphase = 1;
		}
		if (y.subphase == 1) {
			if ((y.sub_frame % y.interval) == 0) {
				fire_eye_angle(YuugenMagan::WEST, true, y.pellet_angle, 64);
				fire_eye_angle(YuugenMagan::EAST, false, y.pellet_angle, 64);
			}
			if ((y.sub_frame / 5) >= 36) {
				y.subphase = 2;
				y.frame = 0;
			}
		}
		if ((y.subphase == 2) && (y.frame > (PREP_FRAMES / 2))) {
			y.sub_frame = -15;
			y.subphase = 3;
			y.pellet_angle = 0x80;
		}
		if (y.subphase == 3) {
			if ((y.sub_frame % y.interval) == 0) {
				fire_eye_angle(YuugenMagan::WEST, true, y.pellet_angle, 64, PelletMotion::FALL_FROM_TOP, 64);
				fire_eye_angle(YuugenMagan::EAST, false, y.pellet_angle, 64, PelletMotion::FALL_FROM_TOP, 64);
			}
			if ((y.sub_frame / 5) >= 20) {
				y.subphase = 0;
				y.frame = 0;
				y.iterations++;
				y.pellet_angle = 0;
			}
		}
		yuugenmagan_check_hits();
		if ((boss.hp <= 10) || (y.iterations > 4)) next_phase(6);
		break;
	}
	case 6:
		yuugenmagan_toggle_eyes(BIT_LAT, BIT_SOUTH, y.frame);
		yuugenmagan_recolor_sign(RED, UNCHANGED, y.frame);
		if (y.frame >= EYE_TOGGLE_FRAMES) next_phase(7);
		break;
	case 7:
		missile_pattern(2, true);
		yuugenmagan_check_hits();
		if ((boss.hp <= 8) || (y.iterations > 4)) next_phase(8);
		break;
	case 8:
		yuugenmagan_toggle_eyes(BIT_SOUTH, BIT_N, y.frame);
		yuugenmagan_recolor_sign(BLUE, GREEN, y.frame);
		if (y.frame >= EYE_TOGGLE_FRAMES) next_phase(9);
		break;
	case 9: {
		auto &ne = y.eyes[YuugenMagan::NORTH];
		if ((y.frame >= 30) && ((y.subphase == 0) || (y.subphase == 2) || (y.subphase == 4))) {
			ne.cel = YuugenMagan::CLOSED;
		}
		const auto single_sweep = [&](int iter, bool right_to_left) {
			if (y.subphase == (iter * 2)) {
				y.subphase = (iter * 2) + 1;
				if (right_to_left) y.x_edge_offset = 0;
			}
			if (y.x_edge_offset <= (PLAYFIELD_CENTER_X - EYE_W)) ne.cel = (right_to_left ? YuugenMagan::RIGHT : YuugenMagan::LEFT);
			else if (y.x_edge_offset >= (PLAYFIELD_CENTER_X + EYE_W)) ne.cel = (right_to_left ? YuugenMagan::LEFT : YuugenMagan::RIGHT);
			else ne.cel = YuugenMagan::DOWN;
			const int rx = (right_to_left ? (PLAYFIELD_RIGHT - y.x_edge_offset) : (PLAYFIELD_LEFT + y.x_edge_offset));
			yuugenmagan_line_add(ne.offcenter_x(), ne.iris_top(), rx, PLAYFIELD_BOTTOM);
			if ((y.frame % 4) == 1) {
				if (y.x_edge_offset >= (PLAYFIELD_W - 48)) {
					y.subphase = ((iter + 1) * 2);
					y.frame = 0;
					y.x_edge_offset = 0;
					if (progress.rank > Rank::NORMAL) {
						fire_eye_iris(YuugenMagan::NORTH, PelletGroup::AIMED_NARROW_3, 3);
					}
				}
				y.x_edge_offset += 16;
			}
		};
		if (((y.frame == 40) && (y.subphase == 0)) || (y.subphase == 1)) {
			single_sweep(0, false);
		} else if (((y.frame == 40) && (y.subphase == 2)) || (y.subphase == 3)) {
			single_sweep(1, true);
		} else if (((y.frame == 40) && (y.subphase == 4)) || (y.subphase == 5)) {
			if (y.subphase == 4) { y.subphase = 5; y.x_edge_offset = 0; }
			ne.cel = YuugenMagan::AHEAD;
			yuugenmagan_line_add(ne.offcenter_x(), ne.iris_top(), (PLAYFIELD_LEFT + y.x_edge_offset), PLAYFIELD_BOTTOM);
			yuugenmagan_line_add(ne.offcenter_x(), ne.iris_top(), (PLAYFIELD_RIGHT - y.x_edge_offset), PLAYFIELD_BOTTOM);
			if ((y.frame % 4) == 1) {
				if (y.x_edge_offset >= (PLAYFIELD_CENTER_X - Player::W)) {
					y.subphase = 6;
					y.frame = 0;
					y.x_edge_offset = 0;
					if (progress.rank == Rank::HARD) fire_eye_iris(YuugenMagan::NORTH, PelletGroup::AIMED_NARROW_3, 3);
					else if (progress.rank == Rank::LUNATIC) fire_eye_iris(YuugenMagan::NORTH, PelletGroup::AIMED_NARROW_5, 4);
				}
				y.x_edge_offset += 16;
			}
		}
		yuugenmagan_check_hits();
		if ((boss.hp <= 2) || (y.subphase == 6)) {
			y.sign_reddens = true;
			y.pent_phase = YuugenMagan::P_PREPARE_1;
			next_phase(10);
		}
		break;
	}
	case 10:
		yuugenmagan_toggle_eyes(0, BIT_ALL, y.frame);
		if (y.sign_reddens) {
			yuugenmagan_recolor_sign(GREEN, RED, y.frame);
		}
		if (y.frame >= EYE_TOGGLE_FRAMES) {
			next_phase(11);
			y.shrink_dist = 0;
			y.pent_angle = 0;
		}
		break;
	case 11: {
		yuugenmagan_track_eyes(BIT_ALL);
		if ((y.frame == PREP_FRAMES) || (y.subphase == 1)) {
			y.subphase = 1;
			static constexpr int ORDER[5][2] = { { 4, 2 }, { 2, 1 }, { 1, 0 }, { 0, 3 }, { 3, 4 } };
			for (const auto &seg : ORDER) {
				yuugenmagan_line_add(
					y.eyes[seg[0]].offcenter_x(), y.eyes[seg[0]].iris_top(),
					y.eyes[seg[1]].offcenter_x(), y.eyes[seg[1]].iris_top()
				);
			}
			if (y.frame == 140) {
				y.subphase = 2;
				y.shrink_dist = 0;
			}
		}
		if (y.subphase == 2) {
			if ((y.frame % 4) == 1) {
				y.shrink_dist += (PENT_SHRINK_DIST / 20);
			}
			static constexpr int ORDER[5][2] = { { 4, 2 }, { 2, 1 }, { 1, 0 }, { 0, 3 }, { 3, 4 } };
			for (const auto &seg : ORDER) {
				yuugenmagan_line_add(
					shrink_x(y.eyes, seg[0], y.shrink_dist), shrink_y(y.eyes, seg[0], y.shrink_dist),
					shrink_x(y.eyes, seg[1], y.shrink_dist), shrink_y(y.eyes, seg[1], y.shrink_dist)
				);
			}
			if (y.shrink_dist > PENT_SHRINK_DIST) {
				y.pent_x[0] = shrink_x(y.eyes, YuugenMagan::NORTH, y.shrink_dist);
				y.pent_y[0] = shrink_y(y.eyes, YuugenMagan::NORTH, y.shrink_dist);
				y.subphase = 3;
			}
		}
		yuugenmagan_check_hits();
		if (boss.hp <= 0) {
			missiles_clear();
			boss.defeated = true;
			break;
		}
		if ((y.subphase == 3) && !boss.invincible) {
			next_phase(12);
			y.open_mask = BIT_W;
			y.pent_cx = y.pent_x[0];
			y.pent_cy = (y.pent_y[0] + PENT_FINAL_R);
			y.pent_radius = PENT_FINAL_R;
			y.interval = rank_pick(progress.rank, 24, 14, 10, 8);
		}
		break;
	}
	case 12: {
		constexpr int DIST_Y = ((PLAYFIELD_CENTER_Y - PENT_TARGET_Y) + 8);
		constexpr int STEPS = (EYE_TOGGLE_FRAMES / 4);
		constexpr int Y_STEP = (DIST_Y / STEPS);
		yuugenmagan_toggle_eyes((BIT_E | BIT_SW | BIT_SE | BIT_N), BIT_W, y.frame);
		yuugenmagan_recolor_sign(GREEN, RED, y.frame);
		if ((y.frame % 4) == 0) {
			y.pent_cy -= Y_STEP;
		}
		yuugenmagan_pentagram_corners(PENT_ANGLE_INIT);
		yuugenmagan_pentagram_draw();
		if (y.frame >= EYE_TOGGLE_FRAMES) {
			next_phase(13);
			y.open_mask = BIT_W;
			y.pent_angle = 0;
			y.after_hit_frame = 0;
		}
		break;
	}
	case 13: {
		constexpr int GROWN_R = (PENT_FINAL_R + (SUB_TIMEOUT / 4));
		if (boss.invincible && (y.after_hit_frame == 0)) {
			const uint8_t prev = y.open_mask;
			y.open_mask = uint8_t(y.open_mask << 1);
			if (y.open_mask == (1u << 5)) y.open_mask = BIT_W;
			y.param = prev;
			y.after_hit_frame = 1;
		} else if (y.after_hit_frame > 0) {
			y.after_hit_frame++;
			yuugenmagan_toggle_eyes(uint8_t(y.param), y.open_mask, y.after_hit_frame);
			if (y.after_hit_frame >= EYE_TOGGLE_FRAMES) y.after_hit_frame = 0;
		} else {
			yuugenmagan_track_eyes(y.open_mask);
		}
		const bool slam = ((y.pent_phase == YuugenMagan::P_SLAM_1) || (y.pent_phase == YuugenMagan::P_SLAM_2));
		if (!slam && ((y.frame % y.interval) == 0)) {
			for (int i = 0; i < 5; i++) {
				const uint8_t a = angle_towards(y.pent_cx, y.pent_cy, y.pent_x[i], y.pent_y[i]);
				pellets_add(y.pent_x[i], y.pent_y[i], a, 48);
			}
		}
		if (((y.pent_phase == YuugenMagan::P_PREPARE_1) || (y.pent_phase == YuugenMagan::P_PREPARE_2)) && (y.frame >= PREP_FRAMES)) {
			y.pent_phase++;
			y.frame = 0;
		}
		const bool cw = ((y.pent_phase == YuugenMagan::P_SPIN_CW_1) || (y.pent_phase == YuugenMagan::P_SPIN_CW_2) || (y.pent_phase == YuugenMagan::P_SPIN_CW_3));
		const bool ccw = ((y.pent_phase == YuugenMagan::P_SPIN_CCW_1) || (y.pent_phase == YuugenMagan::P_SPIN_CCW_2));
		if (cw || ccw) {
			if ((y.frame % 4) == 0) {
				const int delta = ((y.frame / 64) + 2);
				y.pent_angle = uint8_t(y.pent_angle + (cw ? delta : -delta));
			}
			if (y.frame >= SUB_TIMEOUT) {
				y.pent_phase++;
				y.frame = 0;
				if (y.pent_phase == YuugenMagan::P_SLAM_1) yuugenmagan_pentagram_aim();
			}
		} else if (y.pent_phase == YuugenMagan::P_GROW) {
			if ((y.frame % 4) == 0) {
				y.pent_radius++;
				y.pent_angle = uint8_t(y.pent_angle + ((y.frame / 64) + 2));
			}
			if (y.frame >= SUB_TIMEOUT) {
				y.pent_phase = YuugenMagan::P_SLAM_2;
				y.frame = 0;
				yuugenmagan_pentagram_aim();
			}
		} else if (slam) {
			const int thresh = ((y.pent_phase == YuugenMagan::P_SLAM_1) ? (Player::H + 4 + PENT_FINAL_R) : (GROWN_R + Player::H - 6));
			if ((y.frame % 4) == 0) {
				if (y.pent_cy < (PLAYFIELD_BOTTOM - thresh)) yuugenmagan_pentagram_aim();
				y.pent_cx += y.pent_vx;
				y.pent_cy += y.pent_vy;
				y.pent_angle = uint8_t(y.pent_angle + ((y.frame / 64) + 2));
			}
			if (y.pent_cy >= (PLAYFIELD_BOTTOM + 20)) {
				y.sign_reddens = false;
				y.pent_phase = ((y.pent_phase == YuugenMagan::P_SLAM_1) ? YuugenMagan::P_PREPARE_2 : YuugenMagan::P_PREPARE_1);
				next_phase(10);
			}
		}
		yuugenmagan_pentagram_corners(y.pent_angle);
		yuugenmagan_pentagram_draw();
		yuugenmagan_check_hits();
		if (boss.hp <= 0) {
			missiles_clear();
			boss.defeated = true;
		}
		break;
	}
	}
}
