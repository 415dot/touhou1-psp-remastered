#include <cstdlib>

#include "world.hpp"

// Makai Stage 15 boss: Elis. Five phases alternating between girl and bat
// forms, with wave teleports, Star of David summon flashes, shootout lasers,
// downward rift missiles, sphere clusters, and a safety-circle rain attack.

namespace {

constexpr int GIRL_W = Elis::GIRL_W;
constexpr int GIRL_H = Elis::GIRL_H;
constexpr int BAT_W = Elis::BAT_W;
constexpr int BAT_H = Elis::BAT_H;
constexpr int INVINCIBLE_FRAMES = 40;
constexpr int BIG_R = Elis::BIG_CIRCLE_R;
constexpr int SURROUND_W = ((PLAYFIELD_W * 3) / 10);
constexpr int SURROUND_H = ((PLAYFIELD_H * 8) / 21);

constexpr int C_STILL = 0;
constexpr int C_HAND = 1;
constexpr int C_WAVE_1 = 2;
constexpr int C_WAVE_2 = 3;
constexpr int C_WAVE_3 = 4;
constexpr int C_PREPARE = 0;
constexpr int C_ATTACK_1 = 1;
constexpr int C_ATTACK_2 = 2;

int rank_pick(Rank rank, int e, int n, int h, int l) {
	switch (rank) {
	case Rank::EASY: return e;
	case Rank::NORMAL: return n;
	case Rank::HARD: return h;
	case Rank::LUNATIC: return l;
	}
	return n;
}

int clamp_i(int v, int lo, int hi) {
	return ((v < lo) ? lo : ((v > hi) ? hi : v));
}

}

void World::elis_start() {
	elis = {};
	boss.hp = boss.max_hp = Elis::HP;
	boss.left = boss.left_before = Elis::BASE_LEFT;
	boss.top = boss.top_before = Elis::BASE_TOP;
	boss.width = GIRL_W;
	boss.height = GIRL_H;
	boss.entrance_frames = Elis::ENTRANCE_FRAMES;
	boss.defeat_frames = Elis::DEFEAT_FRAMES;
	elis.phase = 1;
	elis.pattern = 1;
	elis.visible = true;
	elis.hitbox_active = true;
	elis.girl_left = Elis::BASE_LEFT;
	elis.girl_top = Elis::BASE_TOP;
	elis.bat_left = (Elis::BASE_LEFT + ((GIRL_W - BAT_W) / 2));
	elis.bat_top = (Elis::BASE_TOP + ((GIRL_H - BAT_H) / 2));
}

void World::elis_enter_step() {
	if ((phase_frame % 24) == 0) {
		play_sound(SOUND_BOSS_CHARGE);
	}
}

void World::elis_rifts_clear() {
	for (auto &r : elis.rifts) {
		r = {};
	}
}

void World::elis_spheres_clear() {
	for (auto &s : elis.spheres) {
		s = {};
	}
}

void World::elis_rifts_update(int start_f, int end_f, bool bat_rel) {
	Elis &e = elis;
	if ((e.frame < start_f) || (e.frame > end_f) || ((e.frame % 4) != 0)) {
		return;
	}
	const int rl = (bat_rel ? e.bat_left : e.girl_left);
	const int rt = (bat_rel ? e.bat_top : e.girl_top);
	const int rw = (bat_rel ? BAT_W : GIRL_W);
	const int rh = (bat_rel ? BAT_H : GIRL_H);
	for (int i = 0; i < Elis::RIFTS_MAX; i++) {
		if (((e.frame % 16) == ((i * 4) % 16)) || (e.frame == start_f)) {
			e.rifts[i].left = (rl + (random.next15() % SURROUND_W) - ((SURROUND_W - rw) / 2));
			e.rifts[i].top = (rt + (random.next15() % SURROUND_H) - (bat_rel ? ((SURROUND_H - rh) / 2) : (SURROUND_H - rh)));
		}
		if (e.frame < end_f) {
			e.rifts[i].active = true;
			e.rifts[i].cel = uint8_t(4 + (random.next15() % 2));
		} else {
			e.rifts[i].active = false;
		}
	}
	play_sound(SOUND_LASER);
}

void World::elis_check_hits() {
	Elis &e = elis;
	bool touched = false;
	int sx = 0, sy = 0, sw = 0, sh = 0;
	if (e.form == Elis::GIRL) {
		if (e.hitbox_active) {
			touched = boss_orb_hits(e.girl_left, e.girl_top, (GIRL_W / 8), -4, ((GIRL_W / 8) * 7), ((GIRL_H / 6) * 5));
		}
		sx = (e.girl_left + (GIRL_W / 4));
		sy = (e.girl_top + (GIRL_H / 3));
		sw = ((GIRL_W / 8) * 5);
		sh = ((GIRL_H / 3) * 2);
		boss.left = e.girl_left;
		boss.top = e.girl_top;
		boss.width = GIRL_W;
		boss.height = GIRL_H;
	} else {
		touched = boss_orb_hits(e.bat_left, e.bat_top, -8, -8, (BAT_W + 8), (BAT_H + 8));
		sx = e.bat_left;
		sy = e.bat_top;
		sw = BAT_W;
		sh = ((BAT_H * 3) / 2);
		boss.left = e.bat_left;
		boss.top = e.bat_top;
		boss.width = BAT_W;
		boss.height = BAT_H;
	}
	boss_hit_check(touched, sx, sy, sw, sh, Elis::HIT_POINTS, INVINCIBLE_FRAMES);
}

bool World::elis_wave_teleport(int tx, int ty) {
	Elis &e = elis;
	e.sheet = Elis::SHEET_STILL;
	e.star_active = false;
	e.circle_active = false;
	e.safety_active = false;
	elis_rifts_clear();
	elis_spheres_clear();
	if (e.frame == 20) { e.cel = C_WAVE_1; e.hitbox_active = false; }
	else if (e.frame == 28) { e.cel = C_WAVE_2; e.hitbox_active = false; }
	else if (e.frame == 36) { e.cel = C_WAVE_3; e.hitbox_active = false; }
	else if (e.frame == 44) { e.visible = false; e.hitbox_active = false; }
	else if (e.frame == 52) {
		e.girl_left = tx;
		e.girl_top = ty;
		e.visible = true;
		e.cel = C_WAVE_3;
		e.hitbox_active = false;
	} else if (e.frame == 60) { e.cel = C_WAVE_2; e.hitbox_active = false; }
	else if (e.frame == 68) { e.cel = C_WAVE_1; e.hitbox_active = false; }
	else if (e.frame == 76) { e.cel = C_STILL; e.hitbox_active = true; }
	else if (e.frame > 80) {
		e.frame = 0;
		for (auto &s : e.stars) s.active = false;
		return true;
	}
	if ((e.frame % 4) == 0) {
		for (auto &s : e.stars) {
			const int rx = (e.girl_left + (random.next15() % SURROUND_W) - ((SURROUND_W - GIRL_W) / 2));
			const int ry = (e.girl_top + (random.next15() % SURROUND_H) - (SURROUND_H - GIRL_H));
			if ((e.frame < 40) || (e.frame > 52)) {
				s.left = rx;
				s.top = ry;
			} else {
				s.left += ((rx - s.left) / 3);
				s.top += ((ry - s.top) / 3);
			}
			s.active = (e.frame < 68);
		}
	}
	return false;
}

bool World::elis_star_of_david() {
	Elis &e = elis;
	if (e.frame < 5) {
		e.star_frame = 0;
		e.star_angle = 0;
		e.star_active = false;
		e.circle_active = false;
	}
	if (e.frame < 10) {
		return false;
	}
	if (e.frame == 10) {
		e.sheet = Elis::SHEET_ATTACK;
		e.cel = C_PREPARE;
		e.star_angle = 0;
		e.star_frame = 0;
		play_sound(SOUND_BOMB_SIGNS);
	}
	if ((e.frame >= 10) && ((e.frame % 2) == 0) && (e.star_frame == 0)) {
		e.circle_active = true;
		e.circle_cx = e.girl_center_x();
		e.circle_cy = e.girl_center_y();
		e.circle_r = BIG_R;
		e.star_angle += 2;
		if (e.star_angle >= 64) {
			e.star_frame = 1;
		}
	} else if (e.star_angle >= 64) {
		e.star_frame++;
		if (e.star_frame >= 10) {
			e.star_active = true;
		}
		if (e.star_frame > 60) {
			e.star_active = false;
			e.circle_active = false;
			e.star_frame = 0;
			e.star_angle = 0;
			e.frame = 0;
			return true;
		}
	}
	return false;
}

int World::elis_phase1(int id) {
	Elis &e = elis;
	if (id == 0) {
		return (random.next15() % 4);
	}
	if (id == 1) {
		// 11 shootout lasers sweeping across the playfield.
		if (e.frame == 50) {
			e.laser_dir_right = ((random.next15() % 2) == 0);
			e.sheet = Elis::SHEET_STILL;
			e.cel = C_HAND;
			e.laser_speed = rank_pick(progress.rank, 50, 55, 60, 65);
		} else if (e.frame == 60) {
			e.circle_active = true;
			e.circle_cx = e.girl_center_x();
			e.circle_cy = (e.girl_top + (GIRL_H / 3));
			e.circle_r = (GIRL_W / 4);
		} else if ((e.frame > 60) && (e.frame < 120) && ((e.frame % 2) == 0)) {
			e.circle_r += 8;
		} else if (e.frame == 120) {
			e.circle_active = false;
		} else if (e.frame == 150) {
			e.sheet = Elis::SHEET_STILL;
			e.cel = C_STILL;
		}
		if ((e.frame >= 70) && ((e.frame % 10) == 0)) {
			const int step = ((e.frame - 70) / 10);
			const int tx = (e.laser_dir_right
				? (PLAYFIELD_LEFT + (step * (PLAYFIELD_W / 10)))
				: (PLAYFIELD_RIGHT - (step * (PLAYFIELD_W / 10)))
			);
			lasers_spawn((e.frame / 10) % LASERS, e.girl_lefteye_x(), e.girl_lefteye_y(), tx, PLAYFIELD_BOTTOM, e.laser_speed, 7, 25, 4);
			play_sound(SOUND_BOSS_CHARGE);
			if ((e.laser_dir_right && (tx >= PLAYFIELD_RIGHT)) || (!e.laser_dir_right && (tx <= PLAYFIELD_LEFT))) {
				e.circle_active = false;
				e.frame = 0;
				return 0;
			}
		}
		return 1;
	}
	if (id == 2) {
		// Random downward missiles from rifts.
		if (e.frame == 50) {
			e.sheet = Elis::SHEET_STILL;
			e.cel = C_HAND;
			e.param = rank_pick(progress.rank, 0x0F, 0x15, 0x19, 0x1D);
		}
		if ((e.frame > 60) && ((e.frame % 3) == 0)) {
			const int ri = (random.next15() % Elis::RIFTS_MAX);
			const uint8_t a = uint8_t((random.next15() % e.param) - ((e.param - 1) / 2) + 0x40);
			const Vector v = polar_pixels(a, 7);
			missiles_add(e.rifts[ri].left, e.rifts[ri].top, v.x, v.y);
		}
		elis_rifts_update(60, 160, false);
		if (e.frame > 170) {
			elis_rifts_clear();
			e.frame = 0;
			return 0;
		}
		return 2;
	}
	// id == 3: pellets along circle.
	if (e.frame < 10) e.star_frame = 0;
	if (e.frame == 50) {
		e.sheet = Elis::SHEET_STILL;
		e.cel = C_HAND;
		e.star_angle = 0;
		e.param = rank_pick(
			progress.rank,
			int(PelletGroup::AIMED_1), int(PelletGroup::RANDOM_AIMED_1),
			int(PelletGroup::AIMED_WIDE_3), int(PelletGroup::AIMED_NARROW_5)
		);
	}
	if ((e.frame >= 60) && ((e.frame % 2) == 0) && (e.star_frame == 0)) {
		if (e.frame == 60) play_sound(SOUND_BOMB_SIGNS);
		e.circle_active = true;
		e.circle_cx = e.girl_center_x();
		e.circle_cy = e.girl_center_y();
		e.circle_r = BIG_R;
		e.star_angle += 2;
		if (e.star_angle >= 64) {
			e.star_frame = 1;
			e.cel = C_STILL;
		}
	} else if (e.star_frame > 0) {
		e.star_frame++;
		if (e.star_frame >= 40) {
			e.circle_active = false;
			for (int i = 0; i < 32; i++) {
				const uint8_t a = uint8_t(i * (256 / 32));
				const Vector v = polar(a, to_subpixels(BIG_R));
				pellets_add_group((e.girl_lefteye_x() + to_pixel(v.x)), (e.girl_center_y() + to_pixel(v.y)), PelletGroup(e.param), 4);
			}
			e.star_frame = 0;
			e.frame = 0;
			return 0;
		}
	}
	return 3;
}

int World::elis_phase3(int id) {
	Elis &e = elis;
	if (id == 0) {
		return (random.next15() % 4);
	}
	if (e.subpattern == 0) {
		if (elis_star_of_david()) {
			e.subpattern = 1;
		}
		return id;
	}
	e.sheet = Elis::SHEET_ATTACK;
	e.cel = (((e.frame % 8) < 4) ? C_ATTACK_1 : C_ATTACK_2);
	if (id == 1) {
		// Curved 5-stack rings.
		const auto ring = [&](uint8_t off, int speed) {
			for (int i = 0; i < e.param; i++) {
				pellets_add(
					(e.girl_center_x() - (Pellet::SIZE / 2)), (e.girl_center_y() - (Pellet::SIZE / 2)),
					uint8_t(((256 / e.param) * i) + off), speed
				);
			}
		};
		if (e.frame == 10) { e.param = rank_pick(progress.rank, 14, 16, 18, 20); ring(0, 48); }
		else if (e.frame == 16) ring(2, 54);
		else if (e.frame == 24) ring(4, 64);
		else if (e.frame == 32) ring(6, 72);
		else if (e.frame == 40) ring(8, 80);
		else if (e.frame > 60) {
			e.frame = 0;
			e.subpattern = 0;
			return 0;
		}
		return 1;
	}
	if (id == 2) {
		// Clusters from 10 spawned spheres.
		if ((e.frame <= 100) && ((e.frame % 10) == 0)) {
			const int idx = ((e.frame / 10) - 1);
			const int edge_x = ((e.girl_left < Elis::BASE_LEFT) ? (PLAYFIELD_RIGHT - 32) : PLAYFIELD_LEFT);
			const int edge_y = ((PLAYFIELD_H * 25) / 42);
			e.spheres[idx].active = true;
			e.spheres[idx].cel = 3;
			e.spheres[idx].left = ((e.girl_center_x() - 16) + ((idx + 1) * ((edge_x - e.girl_left) / 10)));
			e.spheres[idx].top = ((e.girl_center_y() - 16) + ((idx + 1) * ((((random.next15() % edge_y) + edge_y) - e.girl_top) / 10)));
		} else if ((e.frame > 100) && (e.frame <= 230) && ((e.frame % 10) == 0)) {
			if (e.frame <= 200) {
				const int idx = (((e.frame - 100) / 10) - 1);
				e.spheres[idx].cel = 4;
				play_sound(SOUND_LASER);
				const int cnt = rank_pick(progress.rank, 5, 7, 9, 13);
				for (int i = 0; i < cnt; i++) {
					const uint8_t a = uint8_t(random.next15() & 0x7F);
					const int spd = ((random.next15() + 24) & 63);
					pellets_add(e.spheres[idx].left, e.spheres[idx].top, a, spd);
				}
			}
			if (e.frame > 130) {
				e.spheres[((e.frame - 130) / 10) - 1].active = false;
			}
		} else if (e.frame > 250) {
			elis_spheres_clear();
			e.frame = 0;
			e.subpattern = 0;
			return 0;
		}
		return 2;
	}
	// id == 3: random from rifts.
	if (e.frame == 30) e.param = rank_pick(progress.rank, 6, 3, 2, 2);
	if ((e.frame > 60) && (e.frame < 120) && e.param && ((e.frame % e.param) == 0)) {
		const int ri = (random.next15() % Elis::RIFTS_MAX);
		pellets_add(e.rifts[ri].left, e.rifts[ri].top, uint8_t((random.next15() % 0x15) + 0x36), 96);
	} else if ((e.frame >= 120) && (e.frame < 200)) {
		const int ri = (random.next15() % Elis::RIFTS_MAX);
		uint8_t a = uint8_t((random.next15() % 0x15) + 0x36);
		// Quirk: stored as an unsigned byte before it's halved.
		const uint8_t off = uint8_t((random.next15() & 1) ? (e.frame - 120) : -(e.frame - 120));
		a = uint8_t(a * (off / 2));
		pellets_add(e.rifts[ri].left, e.rifts[ri].top, a, 96);
	}
	elis_rifts_update(60, 200, false);
	if (e.frame > 220) {
		elis_rifts_clear();
		e.frame = 0;
		e.subpattern = 0;
		return 0;
	}
	return 3;
}

bool World::elis_safety_circle() {
	Elis &e = elis;
	if (e.frame < 10) {
		e.safety_frame = 0;
		e.safety_active = false;
	}
	e.sheet = Elis::SHEET_ATTACK;
	e.cel = (((e.frame % 8) < 4) ? C_ATTACK_1 : C_ATTACK_2);
	if (e.frame < 60) {
		return false;
	}
	if (e.frame == 60) {
		e.param = rank_pick(progress.rank, 4, 2, 2, 2);
		e.star_angle = 0;
		e.safety_target_left = player.left;
		play_sound(SOUND_BOMB_SIGNS);
	}
	if ((e.frame >= 60) && ((e.frame % 2) == 0) && (e.safety_frame == 0)) {
		e.safety_active = true;
		e.star_angle += 2;
		if (e.star_angle >= 64) {
			e.safety_frame = 1;
		}
	} else if ((e.safety_frame > 0) && (e.safety_frame < 200)) {
		e.safety_frame++;
		// Modern change: the safe zone is exactly the drawn circle. The original's
		// ends 24 pixels earlier on the right.
		if (!player.invincible) {
			if (std::abs(player.center_x() - (e.safety_target_left + (Player::W / 2))) > BIG_R) {
				hit = true;
			}
		}
		if (hit) {
			e.safety_frame = 200;
		}
		if (e.param && ((e.frame % e.param) == 0)) {
			pellets_add_group(
				(PLAYFIELD_LEFT + (random.next15() % (PLAYFIELD_W - Pellet::SIZE))), PLAYFIELD_TOP,
				((progress.rank == Rank::LUNATIC) ? PelletGroup::RANDOM_WIDE_1 : PelletGroup::DOWN_1), 72
			);
		}
		if ((e.safety_frame > 180) && ((e.safety_frame % 4) == 0)) {
			pellets_add_group((e.girl_center_x() - (Pellet::SIZE / 2)), (e.girl_center_y() - (Pellet::SIZE / 2)), PelletGroup::AIMED_1, 72);
		}
	} else if (e.safety_frame >= 200) {
		e.safety_active = false;
		e.safety_frame++;
		if ((e.safety_frame % 8) == 0) {
			pellets_add_group((e.bat_left + (GIRL_W / 2) - (Pellet::SIZE / 2)), (e.bat_top + (GIRL_H / 2) - (Pellet::SIZE / 2)), PelletGroup::AIMED_1, 72);
		}
		if (e.safety_frame > 260) {
			e.frame = 0;
			e.safety_frame = 0;
			return true;
		}
	}
	return false;
}

void World::elis_phase5() {
	Elis &e = elis;
	if (e.form == Elis::BAT) {
		if (!e.transforming) {
			if (e.frame == 3) {
				int tries = 0;
				do {
					e.bat_target_left = (PLAYFIELD_LEFT + (random.next15() % (PLAYFIELD_W - GIRL_W)));
					e.bat_target_top = (PLAYFIELD_TOP + (random.next15() % ((PLAYFIELD_H * 17) / 42)) + ((GIRL_H - BAT_H) / 2));
					tries++;
				} while ((tries < 16) && (std::abs(e.bat_left - e.bat_target_left) < (PLAYFIELD_W / 5)) && (std::abs(e.bat_top - e.bat_target_top) < ((PLAYFIELD_H * 4) / 21)));
				const uint8_t a = angle_towards(e.bat_left, e.bat_top, e.bat_target_left, e.bat_target_top);
				const Vector v = polar(a, 2);
				e.bat_vx = v.x;
				e.bat_vy = v.y;
				e.bat_frames_left = (std::abs(e.bat_target_left - e.bat_left) / 2);
			}
			if ((e.frame >= 3) && ((e.frame % 3) == 0)) {
				e.bat_left = clamp_i((e.bat_left + e.bat_vx), PLAYFIELD_LEFT, (PLAYFIELD_RIGHT - BAT_W));
				e.bat_top = clamp_i((e.bat_top + e.bat_vy), PLAYFIELD_TOP, (PLAYFIELD_TOP + 220));
			}
			e.sheet = Elis::SHEET_BAT;
			e.cel = uint8_t((e.frame / 3) % 3);
			if (e.bat_pattern == 0) e.bat_pattern = ((random.next15() % 4) + 1);
			const int bx = (e.bat_center_x() - (Pellet::SIZE / 2));
			const int by = (e.bat_center_y() - (Pellet::SIZE / 2));
			switch (e.bat_pattern) {
			case 1:
				if ((e.frame % 16) == 0) {
					const PelletGroup g = ((progress.rank == Rank::EASY) ? PelletGroup::AIMED_WIDE_3 : ((progress.rank == Rank::NORMAL) ? PelletGroup::AIMED_WIDE_5 : ((progress.rank == Rank::HARD) ? PelletGroup::AIMED_NARROW_5 : PelletGroup::NARROW_5)));
					pellets_add_group(bx, by, g, 56);
				}
				break;
			case 2:
				if ((e.frame % 4) == 0) {
					pellets_add_group(bx, by, ((random.next15() & 1) ? PelletGroup::AIMED_NARROW_2 : PelletGroup::AIMED_WIDE_2), 88);
				}
				break;
			case 3:
				if ((e.frame % 4) == 0) {
					pellets_add(bx, by, uint8_t(random.next15()), 2, PelletMotion::GRAVITY, 1);
				}
				break;
			case 4:
				if (((e.frame % 50) < 10) && ((e.frame % 4) == 0)) pellets_add_group(bx, by, PelletGroup::AIMED_NARROW_2, 85);
				if (((e.frame % 50) >= 25) && ((e.frame % 50) < 35) && ((e.frame % 4) == 0)) pellets_add_group(bx, by, PelletGroup::AIMED_NARROW_3, 85);
				break;
			}
			if ((e.frame >= 3) && ((e.frame / 3) >= e.bat_frames_left)) {
				e.frame = 0;
				e.transforming = true;
			}
		} else {
			elis_rifts_update(20, 100, true);
			if (e.frame > 100) {
				elis_rifts_clear();
				e.girl_left = clamp_i((e.bat_center_x() - (GIRL_W / 2)), PLAYFIELD_LEFT, (PLAYFIELD_RIGHT - GIRL_W));
				e.girl_top = clamp_i((e.bat_center_y() - (GIRL_H / 2)), PLAYFIELD_TOP, (PLAYFIELD_BOTTOM - GIRL_H));
				e.form = Elis::GIRL;
				e.sheet = Elis::SHEET_ATTACK;
				e.cel = C_ATTACK_1;
				e.bat_pattern = 0;
				e.pattern = 0;
				e.subpattern = 0;
				e.transforming = false;
				e.frame = 0;
			}
		}
		return;
	}
	// GIRL form in phase 5.
	if (e.transforming) {
		if (e.frame == 20) { e.sheet = Elis::SHEET_ATTACK; e.cel = C_PREPARE; }
		elis_rifts_update(20, 100, false);
		if (e.frame > 100) {
			elis_rifts_clear();
			e.bat_left = (e.girl_left + ((GIRL_W - BAT_W) / 2));
			e.bat_top = (e.girl_top + ((GIRL_H - BAT_H) / 2));
			e.form = Elis::BAT;
			e.sheet = Elis::SHEET_BAT;
			e.cel = 0;
			e.transforming = false;
			e.frame = 0;
		}
		return;
	}
	if (e.pattern == 0) {
		e.pattern = ((random.next15() % 3) + 1);
	}
	if (e.subpattern == 0) {
		if (elis_star_of_david()) e.subpattern = 1;
		return;
	}
	bool done = false;
	if (e.pattern == 1) {
		e.sheet = Elis::SHEET_ATTACK;
		e.cel = (((e.frame % 8) < 4) ? C_ATTACK_1 : C_ATTACK_2);
		const auto sym = [&](uint8_t a, int speed) {
			pellets_add((e.girl_center_x() - 8), (e.girl_center_y() - 8), uint8_t(0x80 - a), speed);
			pellets_add(e.girl_center_x(), (e.girl_center_y() - 8), a, speed);
		};
		if (e.frame == 50) {
			e.param = rank_pick(progress.rank, 32, 48, 48, 64);
			for (int i = 0; i < 4; i++) sym(0x40, ((i * 16) + e.param));
		} else if (e.frame == 60) {
			for (int i = 0; i < 4; i++) sym(0x30, ((i * 16) + e.param));
			play_sound(SOUND_LASER);
		} else if (e.frame == 70) {
			for (int i = 0; i < 4; i++) sym(0x18, ((i * 16) + e.param));
			play_sound(SOUND_LASER);
		} else if (e.frame == 80) {
			for (int i = 0; i < 10; i++) sym(uint8_t(i * 6), (32 + e.param));
			play_sound(SOUND_LASER);
		} else if (e.frame >= 120) {
			done = true;
		}
	} else if (e.pattern == 2) {
		done = elis_safety_circle();
	} else {
		e.sheet = Elis::SHEET_ATTACK;
		e.cel = (((e.frame % 8) < 4) ? C_ATTACK_1 : C_ATTACK_2);
		if (e.frame == 50) {
			e.sheet = Elis::SHEET_STILL;
			e.cel = C_HAND;
			e.star_angle = 0;
			e.star_frame = 0;
			e.param = rank_pick(progress.rank, 40, 30, 20, 15);
		}
		if (e.frame >= 50) {
			if (e.param && ((e.frame % e.param) == 0)) {
				pellets_add_group((e.girl_center_x() - 42), (e.girl_center_y() - 8), PelletGroup::AIMED_WIDE_5, 64);
				pellets_add_group((e.girl_center_x() + 36), (e.girl_center_y() - 8), PelletGroup::AIMED_WIDE_5, 64);
			}
			if (e.param && ((e.frame % (e.param * 2)) == 0)) {
				lasers_spawn((e.frame / 10) % LASERS, (e.girl_center_x() - 4), e.girl_lefteye_y(), player.left, PLAYFIELD_BOTTOM, 50, 7, 20, 8);
				play_sound(SOUND_BOSS_CHARGE);
			}
			if ((e.frame >= 60) && ((e.frame % 2) == 0) && (e.star_frame == 0)) {
				e.circle_active = true;
				e.circle_cx = e.girl_center_x();
				e.circle_cy = e.girl_center_y();
				e.circle_r = BIG_R;
				e.star_angle += 2;
				if (e.star_angle >= 64) e.star_frame = 1;
			} else if (e.star_frame > 0) {
				e.star_frame++;
				if (e.star_frame >= 40) {
					e.circle_active = false;
					for (int i = 0; i < 32; i++) {
						const Vector v = polar(uint8_t(i * 8), to_subpixels(BIG_R));
						pellets_add_group((e.girl_center_x() + to_pixel(v.x)), (e.girl_lefteye_y() + to_pixel(v.y)), PelletGroup::DOWN_1, 64);
					}
					done = true;
				}
			}
		}
	}
	if (done) {
		e.frame = 0;
		e.pattern = 0;
		e.subpattern = 0;
		e.star_frame = 0;
		e.circle_active = false;
		e.transforming = true;
	}
}

void World::elis_update() {
	Elis &e = elis;
	missiles_update();
	e.frame++;
	if (e.phase == 1) {
		if (e.pattern != 0) {
			e.pattern = elis_phase1(e.pattern);
		} else if (!e.teleport_done) {
			// Drawn in every frame, and used in the one where she moves.
			const int left = (PLAYFIELD_LEFT + (random.next15() % (PLAYFIELD_W - GIRL_W)));
			const int top = (PLAYFIELD_TOP + (random.next15() % ((PLAYFIELD_H * 17) / 42)));
			e.teleport_done = elis_wave_teleport(left, top);
		} else {
			e.pattern = elis_phase1(0);
			e.teleport_done = false;
		}
		elis_check_hits();
		if (!boss.invincible && (boss.hp <= 10) && e.teleport_done) {
			e.phase = 2; e.frame = 0; boss.hit_frame = 0; e.pattern = 0; e.teleport_done = false;
		}
	} else if (e.phase == 2) {
		if (elis_wave_teleport(Elis::BASE_LEFT, Elis::BASE_TOP)) {
			e.phase = 3; e.frame = 0; boss.hit_frame = 0; e.pattern = 1; e.subpattern = 0; e.teleport_done = false;
		}
	} else if (e.phase == 3) {
		if (e.pattern != 0) {
			e.pattern = elis_phase3(e.pattern);
		} else if (!e.teleport_done) {
			// Drawn in every frame, and used in the one where she moves.
			const int left = (PLAYFIELD_LEFT + (random.next15() % (PLAYFIELD_W - GIRL_W)));
			const int top = (PLAYFIELD_TOP + (random.next15() % ((PLAYFIELD_H * 17) / 42)));
			e.teleport_done = elis_wave_teleport(left, top);
		} else {
			e.pattern = elis_phase3(0);
			e.teleport_done = false;
		}
		elis_check_hits();
		if (!boss.invincible && (boss.hp <= 6) && e.teleport_done) {
			e.phase = 4; e.frame = 0; boss.hit_frame = 0; e.pattern = 0; e.teleport_done = false; e.transforming = false; e.form = Elis::GIRL;
		}
	} else if (e.phase == 4) {
		if (!e.teleport_done) {
			e.teleport_done = elis_wave_teleport(Elis::BASE_LEFT, Elis::BASE_TOP);
			e.frame = (e.teleport_done ? 0 : e.frame);
		} else {
			if (e.frame == 20) { e.sheet = Elis::SHEET_ATTACK; e.cel = C_PREPARE; }
			elis_rifts_update(20, 100, false);
			if (e.frame > 100) {
				elis_rifts_clear();
				e.bat_left = (e.girl_left + ((GIRL_W - BAT_W) / 2));
				e.bat_top = (e.girl_top + ((GIRL_H - BAT_H) / 2));
				e.form = Elis::BAT;
				e.sheet = Elis::SHEET_BAT;
				e.cel = 0;
				e.phase = 5;
				e.frame = 0;
				boss.hit_frame = 0;
				e.transforming = false;
				e.pattern = 0;
				e.subpattern = 0;
				e.bat_pattern = 0;
			}
		}
	} else {
		elis_phase5();
		elis_check_hits();
		if (boss.hp <= 0) {
			missiles_clear();
			lasers_clear();
			elis_rifts_clear();
			elis_spheres_clear();
			e.circle_active = false;
			e.star_active = false;
			e.safety_active = false;
			boss.defeated = true;
		}
	}
}
