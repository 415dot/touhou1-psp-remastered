#include <cmath>
#include <cstdlib>

#include "world.hpp"

// Makai Stage 20 boss: Sariel. Form 1 cycles four backgrounds (A1..A4) with
// purple lasers, vortices, ellipse-arc birds, detonating snowflake, A2 orb
// rings, aimed sling clusters, aimed lasers, shake, radial stacks, bottom
// birds, semicircle spreads and vertical stacks. Form 1 defeat transitions to
// Form 2 (A5/A6, SYUGEN.MDT, 6 HP) with curved sprays, seal rain, swaying
// leaves and a pulsing background before the +50,000 Makai clear bonus.

namespace {

constexpr int INVINCIBLE_FRAMES = 40;
constexpr int BIRD_W = 32;
constexpr int BIRD_H = 32;
constexpr int VORTEX_W = 32;
constexpr int VORTEX_H = 32;
constexpr int LEAF_W = 8;
constexpr int LEAF_H = 8;
constexpr int FLAKE_W = 8;
constexpr int FLAKE_H = 8;
constexpr int VORTEX_PELLET_SPEED = (7 * 16);

// Modern change: lethal hazard hit areas are about two thirds of the original.
// Birds: 10x26 of 15x39 (same center).
constexpr int BIRD_HIT_X1 = -4;
constexpr int BIRD_HIT_X2 = 5;
constexpr int BIRD_HIT_Y1 = -17;
constexpr int BIRD_HIT_Y2 = 8;
// Detonating snowflake: 63px wide of 95px (radius 31 of 47).
constexpr int FLAKE_HIT_HALF_W = 31;
// Swaying leaves: 15x15 of 23x23 inside the player box.
constexpr int LEAF_HIT_MIN = 5;
constexpr int LEAF_HIT_MAX = 19;

constexpr int to_dsp(float v) {
	return int(v * 10.0f);
}

int to_dpx(int32_t v) {
	return (v / 10);
}

int clamp_i(int v, int lo, int hi) {
	return ((v < lo) ? lo : ((v > hi) ? hi : v));
}

int rank_pick(Rank rank, int easy, int normal, int hard, int lunatic) {
	switch (rank) {
	case Rank::EASY: return easy;
	case Rank::NORMAL: return normal;
	case Rank::HARD: return hard;
	default: return lunatic;
	}
}

void vec_between(int x1, int y1, int x2, int y2, int &vx, int &vy, int speed) {
	const uint8_t a = angle_towards(x1, y1, x2, y2);
	const Vector v = polar(a, speed);
	vx = v.x;
	vy = v.y;
}

}

void World::sariel_start() {
	sariel = {};
	boss.hp = boss.max_hp = Sariel::HP_FORM1;
	boss.left = boss.left_before = Sariel::FACE_LEFT;
	boss.top = boss.top_before = Sariel::FACE_TOP;
	boss.width = Sariel::FACE_W;
	boss.height = Sariel::FACE_H;
	boss.entrance_frames = Sariel::ENTRANCE_FRAMES;
	boss.defeat_frames = Sariel::DEFEAT_FRAMES;
	sariel.phase = 1;
	sariel.bg_picture = 0;
	sariel.wand_cel = -1;
	sariel.patterns_until_next = ((random.next15() % 6) + 1);
	sariel_birds_clear();
	sariel_sparks_clear();
	sariel_leaves_clear();
}

void World::sariel_enter_step() {
	if ((phase_frame >= 40) && (phase_frame < 72) && ((phase_frame % 8) == 0)) {
		play_sound(SOUND_BOMB);
	}
}

void World::sariel_defeat_step() {
	sariel.bg_picture = 5;
	sariel.pulse_level = 0;
	if (phase_frame < 120) {
		if ((phase_frame % 4) == 0) {
			play_sound(SOUND_BOMB);
		}
		sariel.shake_frames = 4;
	} else {
		sariel.shake_frames = 0;
	}
}

void World::sariel_check_hits() {
	const bool face_hit = (
		(orb.left >= Sariel::FACE_LEFT) &&
		(orb.left <= (Sariel::FACE_LEFT + Sariel::FACE_W - Orb::W)) &&
		(orb.top >= Sariel::FACE_TOP) &&
		(orb.top <= (Sariel::FACE_TOP + Sariel::FACE_H - Orb::H))
	);
	const bool shield_hit = boss_orb_hits(
		Sariel::SHIELD_LEFT, Sariel::SHIELD_TOP, -16, -16, 64, 64
	);
	boss_hit_check(
		(face_hit || shield_hit),
		Sariel::FACE_LEFT, Sariel::FACE_TOP,
		((Sariel::FACE_W * 5) / 4), ((Sariel::FACE_H * 3) / 4),
		Sariel::HIT_POINTS, INVINCIBLE_FRAMES
	);
}

bool World::sariel_wand_raise() {
	Sariel &s = sariel;
	s.wand_frame++;
	if (s.wand_frame == 2) {
		s.wand_cel = 0;
	} else if (s.wand_frame >= 16) {
		s.wand_cel = 1;
		s.wand_frame = 0;
		return true;
	}
	return false;
}

void World::sariel_wand_lower() {
	sariel.wand_cel = -1;
	sariel.wand_frame = 0;
}

void World::sariel_birds_clear() {
	for (auto &b : sariel.birds) {
		b = {};
	}
}

void World::sariel_birds_spawn(float left, float top, float vx, float vy) {
	for (auto &b : sariel.birds) {
		if (!b.active) {
			b.active = true;
			b.left = left;
			b.top = top;
			b.vx = vx;
			b.vy = vy;
			b.hatch_time = 25;
			b.hatch_frames = 25;
			return;
		}
	}
}

void World::sariel_birds_fire(int group) {
	for (const auto &b : sariel.birds) {
		if (!b.active || (b.hatch_time > 0)) {
			continue;
		}
		const int px = int(b.left + ((BIRD_W / 2) - (Pellet::SIZE / 2)));
		const int py = int(b.top + ((BIRD_H / 2) - (Pellet::SIZE / 2)));
		if (group == 0) {
			pellets_add_group(px, py, PelletGroup::AIMED_1, (3 * 16));
		} else if (group == 1) {
			for (int j = 0; j < 6; j++) {
				pellets_add(px, py, uint8_t(j * (0x100 / 6)), (4 * 16));
			}
		} else {
			pellets_add(
				px, py, uint8_t((random.next15() & 0x7F) + 0x80), (4 * 16),
				PelletMotion::GRAVITY, 1
			);
		}
	}
}

void World::sariel_birds_update() {
	for (auto &b : sariel.birds) {
		if (!b.active) {
			continue;
		}
		if (b.hatch_time > 0) {
			b.hatch_time--;
			continue;
		}
		b.left += b.vx;
		b.top += b.vy;
		if (
			(b.left < 0) || (b.top < 0) ||
			(b.left >= PLAYFIELD_W) || (b.top >= PLAYFIELD_BOTTOM)
		) {
			b.active = false;
			continue;
		}
		if (!player.invincible) {
			const int dx = int(b.left - player.left);
			const int dy = int(b.top - Player::TOP);
			if (
				(dx >= BIRD_HIT_X1) && (dx <= BIRD_HIT_X2) &&
				(dy >= BIRD_HIT_Y1) && (dy <= BIRD_HIT_Y2)
			) {
				hit = true;
			}
		}
	}
}

void World::sariel_sparks_clear() {
	for (auto &sp : sariel.sparks) {
		sp = {};
	}
}

void World::sariel_sparks_vertical(bool from_bottom) {
	Sariel &s = sariel;
	if ((s.frame % 7) == 0) {
		for (auto &sp : s.sparks) {
			if (!sp.active) {
				sp.active = true;
				sp.x = float(random.next15() % PLAYFIELD_W);
				sp.y = (from_bottom ? float(PLAYFIELD_BOTTOM - 3) : float(PLAYFIELD_TOP));
				sp.vx = 0;
				sp.vy = (from_bottom
					? float(-(random.next15() % 15) - 8)
					: float((random.next15() % 15) + 2)
				);
				sp.age = 0;
				break;
			}
		}
	}
	if ((s.frame % 2) != 0) {
		return;
	}
	for (auto &sp : s.sparks) {
		if (!sp.active) {
			continue;
		}
		sp.y += sp.vy;
		if ((sp.y < PLAYFIELD_TOP) || (sp.y >= PLAYFIELD_BOTTOM)) {
			sp.active = false;
		}
	}
}

void World::sariel_sparks_wavy() {
	Sariel &s = sariel;
	if ((s.frame % 7) == 0) {
		for (auto &sp : s.sparks) {
			if (!sp.active) {
				sp.active = true;
				sp.x = float(random.next15() % PLAYFIELD_W);
				sp.y = float(PLAYFIELD_BOTTOM);
				sp.vx = sp.x;
				sp.vy = -1;
				sp.age = 0;
				break;
			}
		}
	}
	if ((s.frame % 2) != 0) {
		return;
	}
	for (auto &sp : s.sparks) {
		if (!sp.active) {
			continue;
		}
		sp.y += sp.vy;
		sp.age++;
		sp.x = (sp.vx + (float(sin256(uint8_t(sp.age)) * 16) / 256.0f));
		if (sp.age >= 100) {
			sp.active = false;
		}
	}
}

void World::sariel_sparks_horizontal() {
	Sariel &s = sariel;
	if ((s.frame % 7) == 0) {
		for (auto &sp : s.sparks) {
			if (!sp.active) {
				sp.active = true;
				sp.x = float(random.next15() % PLAYFIELD_W);
				sp.y = float(PLAYFIELD_TOP + (random.next15() % PLAYFIELD_H));
				sp.vx = ((random.next15() & 1) ? 6.0f : -6.0f);
				sp.vy = 0;
				sp.age = 0;
				break;
			}
		}
	}
	if ((s.frame % 2) != 0) {
		return;
	}
	for (auto &sp : s.sparks) {
		if (!sp.active) {
			continue;
		}
		sp.x += sp.vx;
		sp.vx += ((sp.vx < 0) ? 0.1f : -0.1f);
		if ((sp.x < 0) || (sp.x >= PLAYFIELD_W) || (std::fabs(sp.vx) < 0.5f)) {
			sp.active = false;
		}
	}
}

void World::sariel_leaves_clear() {
	for (auto &lf : sariel.leaves) {
		lf = {};
	}
}

void World::sariel_leaves_update(int interval) {
	Sariel &s = sariel;
	if ((interval > 0) && ((s.frame % interval) == 0)) {
		for (auto &lf : s.leaves) {
			if (lf.state != 0) {
				continue;
			}
			lf.x = (to_dsp(PLAYFIELD_LEFT) + (random.next15() % to_dsp(PLAYFIELD_W)));
			lf.y = (
				to_dsp(Sariel::FACE_CENTER_Y) +
				(random.next15() % to_dsp((PLAYFIELD_H * 25.0f) / 84.0f))
			);
			int vx = 0, vy = 0;
			vec_between(
				to_dpx(lf.x), to_dpx(lf.y),
				(PLAYFIELD_LEFT + (random.next15() % PLAYFIELD_W)),
				PLAYFIELD_TOP, vx, vy, to_dsp(4.0f)
			);
			lf.vx = vx;
			lf.vy = vy;
			lf.state = 1;
			lf.splash_timer = 0;
			break;
		}
	}
	if ((s.frame % 2) != 0) {
		return;
	}
	for (auto &lf : s.leaves) {
		if (lf.state == 0) {
			continue;
		}
		if (lf.state == 1) {
			lf.x += lf.vx;
			lf.y += lf.vy;
			if (lf.y < to_dsp(PLAYFIELD_TOP)) {
				lf.state = 2;
				lf.splash_timer = 0;
			}
		} else if (lf.state <= 4) {
			if ((s.frame % 4) == 0) {
				lf.state++;
				if (lf.state == 5) {
					lf.vy = (to_dsp(0.3f) + (random.next15() % to_dsp(0.2f)));
					lf.vx = to_dsp(0.2f);
				}
			}
		} else {
			lf.x += lf.vx;
			lf.y += lf.vy;
			lf.vy--;
			if (lf.vy < to_dsp(-0.1f)) {
				lf.vy = (to_dsp(3.0f) + (random.next15() % to_dsp(2.0f)));
				lf.vx = ((lf.vx < 0) ? to_dsp(2.0f) : to_dsp(-2.0f));
			}
			if (to_dpx(lf.y) > PLAYFIELD_BOTTOM) {
				lf.state = 0;
				continue;
			}
			if (!player.invincible) {
				const int dx = (to_dpx(lf.x) - player.left);
				const int dy = (to_dpx(lf.y) - Player::TOP);
				if (
					(dx >= LEAF_HIT_MIN) && (dx <= LEAF_HIT_MAX) &&
					(dy >= LEAF_HIT_MIN) && (dy <= LEAF_HIT_MAX)
				) {
					hit = true;
				}
			}
		}
	}
	(void)LEAF_W;
	(void)LEAF_H;
}

void World::sariel_pattern_purple_lasers() {
	constexpr int COUNT = Sariel::LASER_SPAWNERS;
	constexpr int INTERVAL = 10;
	constexpr int K0 = 50;
	constexpr int K1 = (K0 + (COUNT * INTERVAL));
	constexpr int K2 = (K1 + 50);
	Sariel &s = sariel;
	if (s.frame < K0) {
		return;
	}
	if (s.frame == K0) {
		s.param = rank_pick(progress.rank, 68, 72, 76, 80);
		for (int i = 0; i < COUNT; i++) {
			s.spawner_x[i] = (PLAYFIELD_LEFT + (PLAYFIELD_W * 3 / 16) + (random.next15() % (PLAYFIELD_W * 10 / 16)));
			s.spawner_y[i] = (PLAYFIELD_TOP + (PLAYFIELD_H * 9 / 84) + (random.next15() % (PLAYFIELD_H * 25 / 84)));
			s.spawner_active[i] = false;
		}
	}
	if (s.frame < K1) {
		const int i = ((s.frame - K0) / INTERVAL);
		const int step = (s.frame % INTERVAL);
		if (step != (INTERVAL - 1)) {
			s.spawner_active[i] = (step != (INTERVAL - 2));
			s.spawner_r[i] = (64 - (step * 8));
		} else {
			s.spawner_active[i] = false;
			play_sound(SOUND_BOSS_CHARGE);
			lasers_spawn(
				i, s.spawner_x[i], s.spawner_y[i],
				(PLAYFIELD_LEFT + (random.next15() % PLAYFIELD_W)), PLAYFIELD_BOTTOM,
				s.param, 4, 25, 5
			);
		}
	} else if (s.frame > K2) {
		for (auto &a : s.spawner_active) {
			a = false;
		}
		s.frame = 0;
	}
}

void World::sariel_pattern_vortices() {
	Sariel &s = sariel;
	const auto fire_down = [&](int i) {
		pellets_add_group(
			(s.vortices[i].left + ((VORTEX_W / 2) - (Pellet::SIZE / 2))),
			(s.vortices[i].top + ((VORTEX_H / 2) - (Pellet::SIZE / 2))),
			PelletGroup::DOWN_1, VORTEX_PELLET_SPEED
		);
	};
	const auto fire_3 = [&](int i) {
		const int px = (s.vortices[i].left + ((VORTEX_W / 2) - (Pellet::SIZE / 2)));
		const int py = (s.vortices[i].top + ((VORTEX_H / 2) - (Pellet::SIZE / 2)));
		pellets_add(px, py, 0x40, VORTEX_PELLET_SPEED);
		const int by = (PLAYFIELD_BOTTOM - ((VORTEX_H / 2) - (Pellet::SIZE / 2)));
		const uint8_t a = angle_towards(
			s.vortices[i].left, s.vortices[i].top, s.vortices[1 - i].left, by
		);
		pellets_add(px, py, a, VORTEX_PELLET_SPEED);
		pellets_add(px, py, uint8_t(0x80 - a), VORTEX_PELLET_SPEED);
	};

	if (!s.wand_raise_done) {
		s.wand_raise_done = sariel_wand_raise();
	}
	if (s.frame < 50) {
		return;
	}
	if (s.frame == 50) {
		s.param = rank_pick(progress.rank, 140, 145, 150, 155);
	}
	if (s.frame < 100) {
		for (int i = 0; i < 2; i++) {
			s.vortices[i].active = true;
			s.vortices[i].left = (i * (PLAYFIELD_RIGHT - VORTEX_W));
			s.vortices[i].top = (PLAYFIELD_TOP + ((PLAYFIELD_H * 17) / 42));
			if ((s.frame % 4) == 0) {
				fire_down(i);
			}
		}
	} else if (s.frame < s.param) {
		for (int i = 0; i < 2; i++) {
			s.vortices[i].left += ((i == 0) ? 5 : -5);
			s.vortices[i].top -= 2;
			if ((s.frame % 4) == 0) {
				fire_down(i);
				const int px = (s.vortices[i].left + ((VORTEX_W / 2) - (Pellet::SIZE / 2)));
				const int py = (s.vortices[i].top + ((VORTEX_H / 2) - (Pellet::SIZE / 2)));
				const int dx = ((i * (PLAYFIELD_W / 4)) - (PLAYFIELD_W / 8) + 12);
				const uint8_t a = angle_towards(
					0, 0, dx, (PLAYFIELD_BOTTOM - s.vortices[i].top + 12)
				);
				pellets_add(px, py, a, VORTEX_PELLET_SPEED);
			}
		}
	} else if (s.frame < 200) {
		if ((s.frame % 4) == 0) {
			fire_3(0);
			fire_3(1);
		}
	} else if (s.frame < 240) {
		if (s.frame == 200) {
			s.vortex_dir1 = (random.next15() % 2);
			if (s.vortex_dir1 == 0) {
				sariel_wand_lower();
			}
		}
		for (int i = 0; i < 2; i++) {
			s.vortices[i].left += (2 - (s.vortex_dir1 * 4));
			if ((s.frame % 4) == 0) {
				fire_3(i);
			}
		}
	} else if (s.frame < 320) {
		if (s.frame == 240) {
			s.vortex_dir2 = (random.next15() % 2);
			if ((s.vortex_dir2 == 1) && (s.vortex_dir2 == s.vortex_dir1)) {
				sariel_wand_lower();
			} else if ((s.vortex_dir2 == 0) && (s.vortex_dir2 == s.vortex_dir1)) {
				s.wand_raise_done = false;
			}
		}
		for (int i = 0; i < 2; i++) {
			s.vortices[i].left -= ((s.vortex_dir2 != s.vortex_dir1)
				? (2 - (s.vortex_dir2 * 4))
				: (4 - (s.vortex_dir2 * 8))
			);
			if ((s.frame % 4) == 0) {
				fire_3(i);
			}
		}
	} else {
		for (auto &v : s.vortices) {
			v.active = false;
		}
		sariel_wand_lower();
		s.frame = 0;
		s.wand_raise_done = false;
	}
}

void World::sariel_pattern_ellipse_birds() {
	Sariel &s = sariel;
	if (s.frame < 40) {
		return;
	}
	if (!s.wand_raise_done) {
		s.wand_raise_done = sariel_wand_raise();
	}
	if (s.frame < 50) {
		return;
	}
	if (s.frame == 50) {
		s.egg_count = 0;
		s.cross_active = true;
		s.cross_x = (Sariel::WAND_EMIT_LEFT * 16);
		s.cross_y = (Sariel::WAND_EMIT_TOP * 16);
		s.cross_vx = ((4 - ((random.next15() % 2) * 8)) * 16);
		s.cross_vy = ((2 - ((random.next15() % 2) * 4)) * 16);
		s.param = rank_pick(progress.rank, 20, 15, 10, 8);
		play_sound(SOUND_BOMB_SIGNS);
	} else if (s.frame < 200) {
		s.cross_vx += ((s.cross_x < (Sariel::SHIELD_CENTER_X * 16)) ? 1 : -1);
		s.cross_vy += ((s.cross_y < (Sariel::SHIELD_CENTER_Y * 16)) ? 1 : -1);
		s.cross_x += s.cross_vx;
		s.cross_y += s.cross_vy;
		s.cross_cel = (s.frame % 2);
		const int px = (s.cross_x / 16);
		const int py = (s.cross_y / 16);
		if (
			s.param && ((s.frame % s.param) == 0) &&
			(s.egg_count < Sariel::BIRDS_MAX) &&
			(px >= 0) && (py >= 0) && (px <= (PLAYFIELD_W - 32)) && (py <= (PLAYFIELD_BOTTOM - 32))
		) {
			s.eggs[s.egg_count++] = { px, py };
		}
	} else if (s.frame < 400) {
		if (s.frame == 200) {
			if (std::abs(s.cross_vy) < 4) {
				s.cross_vy = ((s.cross_vy < 0) ? -4 : 4);
			}
			if (std::abs(s.cross_vx) < 4) {
				s.cross_vx = ((s.cross_vx < 0) ? -4 : 4);
			}
			for (int i = (s.egg_count - 1); i >= 0; i--) {
				const uint8_t a = uint8_t((random.next15() & 0x7F) + 0x80);
				const Vector v = polar(a, 3); // whole pixels
				sariel_birds_spawn(
					float(s.eggs[i].left), float(s.eggs[i].top), float(v.x), float(v.y)
				);
			}
			s.egg_count = 0;
			sariel_wand_lower();
			s.bird_group = (random.next15() % 2);
			s.cross_active = false;
		}
		if (((s.frame % 16) == 0) || ((s.frame % 16) == 2)) {
			sariel_birds_fire(s.bird_group);
		}
	} else {
		s.cross_active = false;
		s.egg_count = 0;
		s.frame = 0;
		s.wand_raise_done = false;
	}
}

void World::sariel_pattern_snowflake() {
	constexpr int RADIUS_MAX = 48;
	Sariel &s = sariel;
	if (s.frame < 10) {
		s.flake_phase = -1;
		s.param = 160;
	}
	if (s.param && ((s.frame % s.param) == 0)) {
		s.flake_phase = 0;
	}
	if (s.flake_phase == 0) {
		s.flake_phase = (sariel_wand_raise() ? 1 : 0);
	}
	if (s.flake_phase == 1) {
		play_sound(SOUND_BOSS_CHARGE);
		s.flake_x = (Sariel::WAND_EMIT_LEFT * 16);
		s.flake_y = (Sariel::WAND_EMIT_TOP * 16);
		vec_between(
			Sariel::WAND_EMIT_LEFT, Sariel::WAND_EMIT_TOP,
			(player.left + (Player::W / 2) - (FLAKE_W / 2)),
			(Player::TOP + (Player::H / 2) - (FLAKE_H / 2)),
			s.flake_vx, s.flake_vy, (7 * 16)
		);
		s.flake_phase = 2;
	}
	if (s.flake_phase == 2) {
		s.flake_y += s.flake_vy;
		if (s.flake_y >= ((PLAYFIELD_BOTTOM - (FLAKE_H / 2)) * 16)) {
			s.flake_phase = 3;
			sariel_wand_lower();
			return;
		}
		s.flake_x += s.flake_vx;
	}
	if (s.flake_phase == 3) {
		s.flake_r1 = RADIUS_MAX;
		s.flake_r2 = 16;
		s.flake_ri = 24;
		s.flake_star_x = (s.flake_x / 16);
		s.flake_star_y = (PLAYFIELD_BOTTOM - (random.next15() % RADIUS_MAX));
		play_sound(SOUND_BOSS_ACTION);
	}
	if (s.flake_phase >= 3) {
		s.flake_phase++;
	}
	if ((s.flake_phase >= 5) && ((s.flake_phase % 8) == 0)) {
		s.flake_r1 -= 6;
		s.flake_r2 += 6;
		s.flake_ri += 4;
		s.flake_star_x = (
			(random.next15() % 64) + (s.flake_x / 16) - (32 - (FLAKE_W / 2))
		);
		s.flake_star_y = (PLAYFIELD_BOTTOM - (random.next15() % RADIUS_MAX));
		if (s.flake_r1 <= 8) {
			s.flake_phase = -1;
			return;
		}
	}
	if (
		!player.invincible && (s.flake_phase >= 3) &&
		(std::abs(player.center_x() - (s.flake_x / 16)) <= FLAKE_HIT_HALF_W)
	) {
		hit = true;
	}
}

void World::sariel_pattern_a2_rings() {
	Sariel &s = sariel;
	if (s.frame < 5) {
		s.angle = 0;
		s.a2_interval = rank_pick(progress.rank, 18, 12, 10, 8);
	}
	if (s.a2_interval && ((s.frame % s.a2_interval) == 0)) {
		pellets_with_cloud = true;
		pellets_add(Sariel::A2_ORBS_R_CENTER_X, Sariel::A2_ORBS_CENTER_Y, uint8_t(0x00 - s.angle), 56);
		pellets_add(Sariel::A2_ORBS_R_CENTER_X, Sariel::A2_ORBS_CENTER_Y, uint8_t(0x80 - s.angle), 56);
		pellets_add(Sariel::A2_ORBS_L_CENTER_X, Sariel::A2_ORBS_CENTER_Y, uint8_t(0x00 + s.angle), 56);
		pellets_add(Sariel::A2_ORBS_L_CENTER_X, Sariel::A2_ORBS_CENTER_Y, uint8_t(0x80 + s.angle), 56);
		pellets_with_cloud = false;
		s.angle = uint8_t(s.angle + s.a2_interval);
	}
	if (s.frame > 479) {
		s.frame = 0;
	}
}

void World::sariel_pattern_sling_clusters() {
	Sariel &s = sariel;
	if (s.frame == 10) {
		s.param = rank_pick(progress.rank, 4, 3, 2, 2);
	}
	if (((s.frame % 200) >= 150) && s.param && ((s.frame % s.param) == 0)) {
		const uint8_t a = uint8_t(random.next15() & 0xFF);
		const int lx = (PLAYFIELD_CENTER_X + ((sin256(a) * (PLAYFIELD_W / 16)) >> 8));
		const int ty = (
			(Sariel::SEAL_CENTER_Y - (Pellet::SIZE / 2) - 1) +
			((cos256(a) * ((PLAYFIELD_H * 5) / 42)) >> 8)
		);
		pellets_add(lx, ty, 0, 0, PelletMotion::SLING_AIMED, 72);
	}
	if (s.frame >= 299) {
		s.frame = 0;
	}
}

void World::sariel_pattern_four_lasers() {
	constexpr int DIST_X1 = (Sariel::SEAL_CENTER_X - Sariel::SEAL_RADIUS);
	Sariel &s = sariel;
	const auto init_ray = [&](int ox, int oy, int tx) {
		s.ray_active = true;
		s.ray_sym = false;
		s.ray_ox = PLAYFIELD_CENTER_X;
		s.ray_oy = Sariel::FACE_CENTER_Y;
		s.ray_tx = ox;
		s.ray_ty = oy;
		vec_between(ox, oy, tx, PLAYFIELD_BOTTOM, s.ray_vx, s.ray_vy, 16);
	};
	const auto fire = [&](int slot, int ox, int oy, int tx) {
		lasers_spawn(slot, ox, oy, tx, PLAYFIELD_BOTTOM, s.param, 7, 50, 8);
		play_sound(SOUND_BOSS_CHARGE);
	};
	if (s.frame < 5) {
		s.ray_active = false;
	}
	if (s.frame < 50) {
		return;
	}
	if (s.frame == 50) {
		s.ray_target_first = player.left;
		s.param = rank_pick(progress.rank, 60, 64, 68, 72);
		init_ray((PLAYFIELD_RIGHT - DIST_X1), Sariel::FACE_CENTER_Y, player.left);
		fire(0, (PLAYFIELD_RIGHT - DIST_X1), Sariel::FACE_CENTER_Y, player.left);
	} else if (s.frame < 100) {
		s.ray_tx += s.ray_vx;
		s.ray_ty += s.ray_vy;
	} else if (s.frame == 100) {
		init_ray(
			(PLAYFIELD_LEFT + DIST_X1), Sariel::FACE_CENTER_Y,
			((PLAYFIELD_RIGHT - 1) - s.ray_target_first)
		);
		fire(1, s.ray_tx, s.ray_ty, ((PLAYFIELD_RIGHT - 1) - s.ray_target_first));
	} else if (s.frame < 150) {
		s.ray_tx += s.ray_vx;
		s.ray_ty += s.ray_vy;
	} else if (s.frame == 150) {
		init_ray(
			(PLAYFIELD_RIGHT - ((PLAYFIELD_W * 4) / 80)), Sariel::SHIELD_CENTER_Y,
			player.left
		);
		fire(2, s.ray_tx, s.ray_ty, player.left);
	} else if (s.frame < 200) {
		s.ray_tx += s.ray_vx;
		s.ray_ty += s.ray_vy;
	} else if (s.frame == 200) {
		init_ray(
			(PLAYFIELD_LEFT + ((PLAYFIELD_W * 3) / 80)), Sariel::SHIELD_CENTER_Y,
			player.left
		);
		fire(3, s.ray_tx, s.ray_ty, player.left);
	} else if (s.frame < 250) {
		s.ray_tx += s.ray_vx;
		s.ray_ty += s.ray_vy;
	} else if (s.frame > 300) {
		s.ray_active = false;
		s.frame = 0;
	}
}

void World::sariel_pattern_shake() {
	Sariel &s = sariel;
	if (s.frame < 50) {
		s.shake_frames = 4;
		if ((s.frame % 4) == 0) {
			play_sound(SOUND_LASER);
		}
	} else {
		s.shake_frames = 0;
		s.frame = 0;
	}
}

void World::sariel_pattern_rain_top() {
	if ((sariel.frame % 8) != 0) {
		return;
	}
	const int lx = (PLAYFIELD_LEFT + (random.next15() % PLAYFIELD_W));
	const PelletGroup group = ((progress.rank == Rank::LUNATIC)
		? PelletGroup::RANDOM_WIDE_1
		: PelletGroup::DOWN_1
	);
	pellets_add_group(lx, PLAYFIELD_TOP, group, 44);
}

void World::sariel_pattern_radial_stacks() {
	constexpr int CX = PLAYFIELD_CENTER_X;
	constexpr int CY = (Sariel::SHIELD_CENTER_Y - (Pellet::SIZE / 2));
	Sariel &s = sariel;
	if (s.frame < 5) {
		s.ray_active = false;
	}
	if (s.frame < 150) {
		return;
	}
	if (s.frame == 150) {
		s.angle = 0;
		s.angle_vel = 1;
		s.param = rank_pick(progress.rank, 60, 65, 70, 75);
		play_sound(SOUND_BOSS_CHARGE);
	} else if (s.frame < 200) {
		const Vector v = polar(s.angle, (Sariel::SEAL_RADIUS * 16));
		s.ray_active = true;
		s.ray_sym = false;
		s.ray_ox = CX;
		s.ray_oy = CY;
		s.ray_tx = (CX + to_pixel(v.x));
		s.ray_ty = (CY + to_pixel(v.y));
		s.angle = uint8_t(s.angle + s.angle_vel);
		s.angle_vel++;
		if ((s.frame % 10) == 0) {
			play_sound(SOUND_BOSS_CHARGE);
		}
	} else if (s.frame == 200) {
		s.ray_active = false;
		s.angle = 0;
	} else if (s.frame <= 400) {
		if ((s.frame % 5) == 0) {
			const Vector v = polar(s.angle, (600 * 16));
			const int tx = (CX + to_pixel(v.x));
			const int ty = (CY + to_pixel(v.y));
			play_sound(SOUND_LASER);
			if ((s.frame % 15) == 0) {
				const int slot = (((s.frame - 215) / 15) % LASERS);
				lasers_spawn(
					((slot < 0) ? 0 : slot), CX, CY, tx, ty, s.param, 7, 20, 4
				);
			} else {
				pellets_add(CX, CY, s.angle, 100);
			}
			pellets_add(CX, CY, uint8_t(s.angle - 0x04), 96);
			pellets_add(CX, CY, uint8_t(s.angle + 0x04), 96);
			if (progress.rank >= Rank::HARD) {
				pellets_add(CX, CY, uint8_t(s.angle - 0x04), 64);
				pellets_add(CX, CY, uint8_t(s.angle + 0x04), 64);
				if (progress.rank == Rank::LUNATIC) {
					pellets_add(CX, CY, s.angle, 64);
					pellets_add(CX, CY, s.angle, 48);
				}
			}
			s.angle = uint8_t(s.angle + 0x0C);
		}
	} else if (s.frame >= 450) {
		s.frame = 0;
	}
}

void World::sariel_pattern_bottom_birds() {
	constexpr int VX = 2;
	Sariel &s = sariel;
	if (s.frame < 50) {
		return;
	}
	if (s.frame == 50) {
		s.param = rank_pick(progress.rank, 6, 7, 8, 9);
		s.ray_active = true;
		s.ray_sym = true;
		s.debris_active = true;
		s.ray_ox = PLAYFIELD_CENTER_X;
		s.ray_oy = Sariel::FACE_CENTER_Y;
		s.ray_tx = VX;
		s.ray_ty = (PLAYFIELD_BOTTOM - 1);
		s.ray_debris_cel = 3;
		return;
	}
	if (s.frame < 100) {
		if ((s.frame % 2) == 1) {
			s.ray_debris_cel = ((s.ray_debris_cel < 5) ? (s.ray_debris_cel + 1) : 3);
		}
		s.ray_tx += VX;
		if ((s.frame % 10) == 0) {
			play_sound(SOUND_BOSS_CHARGE);
			const int target_x = (((s.frame - 60) * 10) + s.ray_tx);
			int vx = 0, vy = 0;
			vec_between(s.ray_tx, (s.ray_ty - BIRD_H), target_x, 0, vx, vy, 4); // whole pixels
			sariel_birds_spawn(
				float(s.ray_tx), float(s.ray_ty - BIRD_H),
				float(vx), float(vy)
			);
			sariel_birds_spawn(
				float((PLAYFIELD_RIGHT - 1) - s.ray_tx), float(s.ray_ty - BIRD_H),
				float(-vx), float(vy)
			);
		}
		if ((s.frame % 6) == 0) {
			sariel_birds_fire(2);
		}
		return;
	}
	if (s.frame == 100) {
		s.ray_active = false;
		s.debris_active = false;
		return;
	}
	if ((s.frame % 10) == 0) {
		sariel_birds_fire(2);
	}
	if (s.frame >= 300) {
		s.frame = 0;
	}
}

void World::sariel_pattern_semicircles() {
	constexpr int OX = Sariel::SHIELD_CENTER_X;
	constexpr int OY = (Sariel::SHIELD_CENTER_Y - (Pellet::SIZE / 2));
	Sariel &s = sariel;
	if (s.frame < 50) {
		return;
	}
	if (s.frame == 50) {
		uint8_t a = 0x00;
		for (int i = 0; i < 20; i++, a = uint8_t(a + 0x07)) {
			pellets_add(OX, OY, a, 32);
		}
	} else if (s.frame == 60) {
		uint8_t a = 0x04;
		for (int i = 0; i < 10; i++, a = uint8_t(a + 0x0C)) {
			pellets_add(OX, OY, a, 48);
		}
	} else if (s.frame == 70) {
		uint8_t a = 0x04;
		for (int i = 0; i < 8; i++, a = uint8_t(a + 0x0E)) {
			pellets_add(OX, OY, a, 64);
		}
	} else if (s.frame == 80) {
		uint8_t a = 0x0E;
		for (int i = 0; i < 10; i++, a = uint8_t(a + 0x0A)) {
			pellets_add(OX, OY, a, 48);
		}
	} else if (s.frame > 150) {
		s.frame = 0;
	}
}

void World::sariel_pattern_vertical_stacks() {
	constexpr int COL_INTERVAL = 10;
	constexpr int COL_COUNT = 20;
	constexpr int RAY_VX = (PLAYFIELD_W / 80);
	constexpr int COL_DX = (PLAYFIELD_W / COL_COUNT);
	constexpr int K0 = 50;
	constexpr int K1 = (K0 + (PLAYFIELD_W / RAY_VX));
	constexpr int K2 = (K1 + 20);
	constexpr int K3 = (K2 + (COL_COUNT * COL_INTERVAL));
	constexpr int K4 = (K3 + (COL_COUNT * COL_INTERVAL));
	constexpr int K5 = (K4 + 50);
	Sariel &s = sariel;
	if (s.frame < K0) {
		return;
	}
	if (s.frame == K0) {
		s.param = rank_pick(progress.rank, 16, 13, 10, 8);
		s.ray_active = true;
		s.ray_sym = true;
		s.debris_active = true;
		s.ray_ox = PLAYFIELD_CENTER_X;
		s.ray_oy = Sariel::FACE_CENTER_Y;
		s.ray_tx = 2;
		s.ray_ty = (PLAYFIELD_BOTTOM - 1);
		s.ray_debris_cel = 3;
	} else if (s.frame < K1) {
		if ((s.frame % 2) == 1) {
			s.ray_debris_cel = ((s.ray_debris_cel < 5) ? (s.ray_debris_cel + 1) : 3);
		}
		s.ray_tx += RAY_VX;
	} else if (s.frame == K1) {
		s.ray_active = false;
		s.debris_active = false;
		s.ray_tx = PLAYFIELD_LEFT;
	} else if ((s.frame > K2) && (s.frame < K3)) {
		if ((s.frame % COL_INTERVAL) == 0) {
			const int lx = s.ray_tx;
			const int rx = ((PLAYFIELD_RIGHT - 1) - s.ray_tx);
			for (int i = 0; i < 4; i++) {
				if (std::abs(player.center_x() - lx) > Player::W) {
					pellets_add(lx, (s.ray_ty - Pellet::SIZE), 0xC0, ((i + 3) * 16));
				}
				if (std::abs(player.center_x() - rx) > Player::W) {
					pellets_add(rx, (s.ray_ty - Pellet::SIZE), 0xC0, ((i + 3) * 16));
				}
			}
			s.ray_tx += COL_DX;
			play_sound(SOUND_LASER);
		}
	} else if (s.frame == K3) {
		s.ray_tx = PLAYFIELD_LEFT;
		s.ray_ty = PLAYFIELD_TOP;
	} else if (s.frame < K4) {
		if (s.param && ((s.frame % s.param) == 0)) {
			const int rx = ((PLAYFIELD_RIGHT - 1) - s.ray_tx);
			for (int i = 0; i < 2; i++) {
				const uint8_t al = angle_towards(
					s.ray_tx, s.ray_ty,
					(PLAYFIELD_LEFT + (random.next15() % PLAYFIELD_W)), PLAYFIELD_BOTTOM
				);
				const uint8_t ar = angle_towards(
					s.ray_tx, s.ray_ty,
					(PLAYFIELD_LEFT + (random.next15() % PLAYFIELD_W)), PLAYFIELD_BOTTOM
				);
				pellets_add(s.ray_tx, s.ray_ty, al, 48);
				pellets_add(rx, s.ray_ty, ar, 48);
			}
			s.ray_tx += COL_DX;
		}
	} else if (s.frame > K5) {
		s.frame = 0;
	}
}

void World::sariel_pattern_curved_spray_once() {
	Sariel &s = sariel;
	const auto init_spray = [&] {
		s.spray_target_x = PLAYFIELD_LEFT;
		s.spray_speed = 7.0f;
		s.spray_sub = 0;
		s.param = rank_pick(progress.rank, 32, 24, 18, 16);
	};
	if (s.frame < 50) {
		return;
	}
	if (s.frame == 50) {
		s.dotted_active = true;
		s.dotted_r = 32;
	}
	const int df = ((s.frame - 50) + 1);
	if (df >= 90) {
		s.dotted_active = false;
	} else if ((df % 4) == 0) {
		s.dotted_r = (((df / 4) * 16) + 32);
	}
	if (s.frame < 100) {
		return;
	}
	if (s.frame == 100) {
		init_spray();
	}
	const uint8_t a = angle_towards(
		Sariel::SEAL_CENTER_X, Sariel::SEAL_CENTER_Y,
		s.spray_target_x, PLAYFIELD_BOTTOM
	);
	pellets_add(
		Sariel::SEAL_CENTER_X, Sariel::SEAL_CENTER_Y, a,
		int(s.spray_speed * 16.0f)
	);
	s.spray_speed -= 0.25f;
	if (s.spray_sub == 0) {
		s.spray_target_x += s.param;
		if (s.spray_target_x >= PLAYFIELD_RIGHT) {
			s.spray_sub = 1;
			s.spray_speed = 7.0f;
			s.spray_target_x = PLAYFIELD_RIGHT;
		}
	} else {
		s.spray_target_x -= s.param;
		if (s.spray_target_x < PLAYFIELD_LEFT) {
			s.dotted_active = false;
			s.frame = 0;
		}
	}
}

void World::sariel_pattern_curved_spray_twice() {
	Sariel &s = sariel;
	if (s.frame < 80) {
		return;
	}
	if (s.frame == 80) {
		s.spray_target_x = PLAYFIELD_LEFT;
		s.spray_speed = 7.0f;
		s.spray_sub = 0;
		s.param = rank_pick(progress.rank, 32, 24, 18, 16);
	}
	const uint8_t a = angle_towards(
		Sariel::SEAL_CENTER_X, Sariel::SEAL_CENTER_Y,
		s.spray_target_x, PLAYFIELD_BOTTOM
	);
	pellets_add(
		Sariel::SEAL_CENTER_X, Sariel::SEAL_CENTER_Y, a,
		int(s.spray_speed * 16.0f)
	);
	s.spray_speed -= 0.25f;
	if ((s.spray_sub % 2) == 0) {
		s.spray_target_x += s.param;
		if (s.spray_target_x >= PLAYFIELD_RIGHT) {
			s.spray_sub++;
			s.spray_speed = 7.0f;
			s.spray_target_x = PLAYFIELD_RIGHT;
		}
	} else {
		s.spray_target_x -= s.param;
		if (s.spray_target_x < PLAYFIELD_LEFT) {
			s.spray_sub++;
			s.spray_speed = 7.0f;
			s.spray_target_x = PLAYFIELD_LEFT;
			if (s.spray_sub == 4) {
				s.frame = 0;
			}
		}
	}
}

void World::sariel_pattern_seal_rain() {
	Sariel &s = sariel;
	if (s.frame < 50) {
		return;
	}
	if (s.frame == 50) {
		s.ray_active = true;
		s.ray_sym = true;
		s.debris_active = true;
		s.ray_ox = Sariel::SEAL_CENTER_X;
		s.ray_oy = Sariel::SEAL_CENTER_Y;
		s.ray_tx = PLAYFIELD_LEFT;
		s.ray_ty = (PLAYFIELD_BOTTOM - 1);
		s.ray_debris_cel = 3;
		s.param = rank_pick(progress.rank, 30, 35, 40, 45);
	}
	if (s.ray_ty > Sariel::SEAL_CENTER_Y) {
		if ((s.frame % 2) == 1) {
			s.ray_debris_cel = ((s.ray_debris_cel < 5) ? (s.ray_debris_cel + 1) : 3);
			s.ray_ty -= 8;
		}
		if ((s.frame % 10) == 0) {
			play_sound(SOUND_BOSS_CHARGE);
		}
		return;
	}
	s.ray_active = false;
	s.debris_active = false;
	play_sound(SOUND_BOSS_HIT);
	const int count = (s.param ? s.param : 30);
	for (int i = 0; i < count; i++) {
		pellets_add(
			(PLAYFIELD_LEFT + ((PLAYFIELD_W / count) * i)),
			Sariel::SEAL_CENTER_Y, uint8_t(random.next15() & 0xFF), 16,
			PelletMotion::GRAVITY, 1
		);
	}
	s.frame = 0;
}

void World::sariel_update() {
	Sariel &s = sariel;
	const auto animate_common = [&](bool form2) {
		s.frame++;
		if (!form2) {
			if ((s.frame % 10) == 0) {
				s.shield_cel = ((s.frame % 40) / 10);
			}
			if ((s.frame % 15) == 0) {
				s.dress_cel = ((s.frame % 60) / 15);
			}
		}
	};
	const auto bg_transition = [&](int next_bg_id, int next_phase, int next_until) {
		s.frame++;
		if ((s.frame % 15) == 0) {
			s.dress_cel = ((s.frame % 60) / 15);
		}
		if (s.frame == 50) {
			play_sound(SOUND_BOSS_ACTION);
		}
		if (s.frame >= 50) {
			s.bg_trans_progress = clamp_i(((s.frame - 50) * 100) / 60, 0, 100);
		}
		if (s.frame >= 110) {
			s.bg_picture = next_bg_id;
			s.bg_trans_progress = 0;
			s.phase = next_phase;
			s.pattern = 0;
			s.frame = 0;
			s.patterns_until_next = next_until;
			s.ray_active = false;
			s.debris_active = false;
			s.cross_active = false;
			s.egg_count = 0;
			s.flake_phase = -1;
			s.shake_frames = 0;
			s.wand_raise_done = false;
			sariel_wand_lower();
			for (auto &v : s.vortices) {
				v.active = false;
			}
			for (auto &a : s.spawner_active) {
				a = false;
			}
			sariel_sparks_clear();
		}
	};
	const auto form1_next_if_done = [&](int next_phase) {
		if (boss.hp <= 0) {
			s.phase = Sariel::PHASE_FORM1_DEFEATED;
			s.frame = 0;
			shots_clear();
			pellets_clear();
			lasers_clear();
			sariel_birds_clear();
			sariel_sparks_clear();
			s.ray_active = false;
			s.debris_active = false;
			s.cross_active = false;
			s.egg_count = 0;
			s.flake_phase = -1;
			for (auto &v : s.vortices) {
				v.active = false;
			}
			for (auto &a : s.spawner_active) {
				a = false;
			}
			orb = {};
			player.left = Player::LEFT_START;
			player.deflecting = false;
			bomb.damaging = false;
			player_reset();
			boss.invincible = false;
			boss.hit_frame = 0;
			s.bg_picture = 4; // BOSS6_A5
			return;
		}
		if ((s.patterns_done >= s.patterns_until_next) && !boss.invincible) {
			s.patterns_done = 0;
			s.phase = next_phase;
			s.pattern = 0;
			s.frame = 0;
		}
	};

	if (s.phase == 1) {
		animate_common(false);
		sariel_birds_update();
		if (s.pattern == 0) {
			sariel_pattern_purple_lasers();
		} else if (s.pattern == 1) {
			sariel_pattern_vortices();
		} else {
			sariel_pattern_ellipse_birds();
		}
		if (s.frame == 0) {
			s.pattern = ((s.pattern == 2) ? 0 : (s.pattern + 1));
			s.patterns_done++;
		}
		sariel_check_hits();
		form1_next_if_done(2);
	} else if (s.phase == 2) {
		bg_transition(1, 3, ((random.next15() % 5) + 1));
	} else if (s.phase == 3) {
		animate_common(false);
		sariel_sparks_vertical(false);
		if (s.pattern == 0) {
			sariel_pattern_snowflake();
			sariel_pattern_a2_rings();
		} else if (s.pattern == 1) {
			sariel_pattern_sling_clusters();
			sariel_pattern_a2_rings();
		} else if (s.frame < 60) {
			s.frame = 0;
		}
		if (s.frame == 0) {
			s.pattern = (1 - s.pattern);
			s.patterns_done++;
		}
		sariel_check_hits();
		form1_next_if_done(4);
	} else if (s.phase == 4) {
		bg_transition(2, 5, ((random.next15() % 4) + 3));
	} else if (s.phase == 5) {
		animate_common(false);
		sariel_sparks_wavy();
		if ((s.pattern == 0)) {
			sariel_pattern_four_lasers();
		} else if ((s.pattern == 1) || (s.pattern == 4)) {
			sariel_pattern_shake();
		} else if ((s.pattern == 2) || (s.pattern == 5)) {
			sariel_pattern_four_lasers();
			sariel_pattern_rain_top();
		} else if (s.pattern == 3) {
			sariel_pattern_radial_stacks();
		}
		if (s.frame == 0) {
			s.pattern = ((s.pattern >= 5) ? 0 : (s.pattern + 1));
			s.patterns_done++;
		}
		sariel_check_hits();
		form1_next_if_done(6);
	} else if (s.phase == 6) {
		bg_transition(3, 7, ((random.next15() % 5) + 2));
	} else if (s.phase == 7) {
		animate_common(false);
		sariel_sparks_vertical(true);
		sariel_birds_update();
		if (s.pattern == 0) {
			sariel_pattern_bottom_birds();
		} else if (s.pattern == 1) {
			sariel_pattern_semicircles();
		} else {
			sariel_pattern_vertical_stacks();
		}
		if (s.frame == 0) {
			s.pattern = ((s.pattern == 2) ? 0 : (s.pattern + 1));
			s.patterns_done++;
		}
		sariel_check_hits();
		form1_next_if_done(8);
	} else if (s.phase == 8) {
		bg_transition(0, 1, ((random.next15() % 6) + 1));
	} else if (s.phase == Sariel::PHASE_FORM1_DEFEATED) {
		s.frame++;
		if (s.frame < Sariel::FORM1_SHAKE_FRAMES) {
			s.shake_frames = 4;
			s.flash_frames = ((s.frame < 40) ? (40 - s.frame) : 0);
			if ((s.frame % 4) == 0) {
				play_sound(SOUND_BOMB);
			}
		} else if (s.frame < Sariel::FORM1_DEFEAT_FRAMES) {
			s.shake_frames = 0;
			s.flash_frames = 0;
			s.bg_trans_progress = clamp_i(
				(((s.frame - Sariel::FORM1_SHAKE_FRAMES) * 100) /
				(Sariel::FORM1_DEFEAT_FRAMES - Sariel::FORM1_SHAKE_FRAMES)), 0, 100
			);
		} else {
			s.bg_picture = 5; // BOSS6_A6
			s.bg_trans_progress = 0;
			s.form2_song = true;
			s.shake_frames = 0;
			s.flash_frames = 0;
			s.phase = Sariel::PHASE_FORM2;
			s.pattern = 0;
			s.frame = 0;
			s.pulse_level = 0;
			s.pulse_dir = 0;
			player.invincible_frames = 0;
			player.invincible = false;
			boss.hp = boss.max_hp = Sariel::HP_FORM2;
			sariel_leaves_clear();
		}
	} else if (s.phase == Sariel::PHASE_FORM2) {
		animate_common(true);
		sariel_sparks_horizontal();
		if (s.pattern == 0) {
			if (s.frame > 100) {
				s.frame = 0;
			}
		} else if (s.pattern == 1) {
			sariel_pattern_curved_spray_once();
		} else if (s.pattern == 2) {
			sariel_pattern_seal_rain();
		} else if (s.pattern == 3) {
			sariel_pattern_curved_spray_twice();
		} else if (s.pattern == 4) {
			// Quirk: the sprays before this share the variable with the leaves, so
			// their value counts and not the one that was meant for this.
			sariel_leaves_update(s.param);
			if (s.frame > 300) {
				s.frame = 0;
			}
		} else if (s.pattern == 5) {
			sariel_leaves_update(500);
			if (s.frame > 200) {
				s.frame = 0;
			}
		} else if (s.pattern == 6) {
			sariel_leaves_update(500);
			sariel_pattern_curved_spray_once();
		} else if (s.pattern == 7) {
			sariel_leaves_update(500);
			sariel_pattern_seal_rain();
		} else {
			sariel_leaves_update(32);
			sariel_pattern_curved_spray_twice();
		}
		if (s.frame == 0) {
			s.pattern = ((s.pattern >= 8) ? 4 : (s.pattern + 1));
			s.pulse_dir = 1; // Quirk: every new pattern makes it fade out.
		}
		if ((s.frame % 10) == 0) {
			if (s.pulse_dir == 0) {
				if (s.pulse_level < 10) {
					s.pulse_level++;
				} else {
					s.pulse_dir = 1;
				}
			} else {
				if (s.pulse_level > 0) {
					s.pulse_level--;
				} else {
					s.pulse_dir = 0;
				}
			}
		}
		sariel_check_hits();
	}
}
