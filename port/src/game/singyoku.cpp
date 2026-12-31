#include <initializer_list>

#include "world.hpp"

// The boss of Stage 5. A sphere that turns into a woman or a man to attack.

namespace {

constexpr int SPIN_SOUND_FRAME = 50;
constexpr int ATTACK_FRAME = 100;
constexpr int SPRAY_FRAMES = 60;
constexpr int HIT_POINTS = 3000;
constexpr int SPHERE_CELS = 8;

// How long the other forms are shown, and when they attack.
constexpr int FRAME_FLASH_1 = 100;
constexpr int FRAME_FLASH_2 = 105;
constexpr int FRAME_PERSON = 115;
constexpr int FRAME_ATTACK_1 = 135;
constexpr int FRAME_FIRE_START = 140;
constexpr int FRAME_ATTACK_2 = 160;
constexpr int FRAME_STILL = 185;
constexpr int FRAME_CHASING_END = 220;
constexpr int FRAME_FLASH_3 = 240;
constexpr int FRAME_FLASH_4 = 250;
constexpr int FRAME_SPHERE = 260;

constexpr int HAND = 16; // from the edge of the sprite

}

void World::singyoku_start() {
	singyoku = {};
	boss.hp = boss.max_hp = SinGyoku::HP;
	boss.left = boss.left_before = SinGyoku::LEFT_START;
	boss.top = boss.top_before = SinGyoku::TOP_START;
	boss.width = boss.height = SinGyoku::SIZE;
	boss.entrance_frames = BOSS_ENTRANCE_FRAMES;
	boss.defeat_frames = DEFEAT_FRAMES;
}

void World::singyoku_update() {
	SinGyoku &s = singyoku;
	s.frame++;
	switch (s.pattern) {
	case SinGyoku::Pattern::SPRAY:
		singyoku_spray();
		break;
	case SinGyoku::Pattern::SLAM:
		singyoku_slam();
		break;
	case SinGyoku::Pattern::CHASING:
		singyoku_transform(false);
		if (
			(s.frame > FRAME_FIRE_START) && (s.frame <= FRAME_CHASING_END) &&
			((s.frame % 8) == 0)
		) {
			singyoku_fire_chasing();
		}
		break;
	case SinGyoku::Pattern::CROSSING:
		singyoku_transform(false);
		if ((s.frame > FRAME_FIRE_START) && ((s.frame % 8) == 0)) {
			singyoku_fire_crossing();
		}
		break;
	case SinGyoku::Pattern::DOWNWARDS:
	case SinGyoku::Pattern::SLINGS:
		singyoku_transform(true);
		if (
			(s.frame == FRAME_ATTACK_1) || (s.frame == FRAME_ATTACK_2) ||
			(s.frame == FRAME_STILL)
		) {
			if (s.pattern == SinGyoku::Pattern::DOWNWARDS) {
				singyoku_fire_downwards();
			} else {
				singyoku_fire_slings();
			}
		}
		break;
	}
	if (s.frame == 0) {
		singyoku_next_pattern();
	}
	singyoku_check_hits();
	// Quirk: a slam is always finished first.
	if (
		(s.phase == 1) && (boss.hp <= SinGyoku::HP_PHASE_2) && !boss.invincible &&
		(s.pattern != SinGyoku::Pattern::SLAM)
	) {
		s.phase = 2;
		s.pattern = SinGyoku::Pattern::CHASING;
		s.frame = 0;
		boss.hit_frame = 0;
	}
}

void World::singyoku_next_pattern() {
	static constexpr SinGyoku::Pattern TRANSFORMED[] = {
		SinGyoku::Pattern::CHASING, SinGyoku::Pattern::DOWNWARDS,
		SinGyoku::Pattern::CROSSING, SinGyoku::Pattern::SLINGS,
	};
	if (singyoku.pattern != SinGyoku::Pattern::SLAM) {
		singyoku.pattern = SinGyoku::Pattern::SLAM;
	} else if (singyoku.phase == 1) {
		singyoku.pattern = SinGyoku::Pattern::SPRAY;
	} else {
		singyoku.pattern = TRANSFORMED[random.next15() % 4];
	}
}

void World::singyoku_check_hits() {
	const int x = (orb.left - boss.left);
	const int y = (orb.top - boss.top);
	// Quirk: an orb inside a portal can't happen here, so nobody checks for it.
	const bool touched = ((x >= -16) && (x <= 80) && (y >= -16) && (y <= 80));
	// Quirk: the shot hit area lies 16 pixels too far to the right.
	boss_hit_check(
		touched, (boss.left + 16), (boss.top + 32), 112, 64,
		HIT_POINTS, SinGyoku::INVINCIBLE_FRAMES
	);
}

void World::singyoku_rotate(int delta) {
	singyoku.form = SinGyoku::Form::SPHERE;
	singyoku.cel = ((singyoku.cel + delta + SPHERE_CELS) % SPHERE_CELS);
}

void World::singyoku_spin_up(int delta) {
	const int frame = singyoku.frame;
	if (frame < SPIN_SOUND_FRAME) {
		singyoku.form = SinGyoku::Form::SPHERE;
		singyoku.cel = 0;
	} else if (frame == SPIN_SOUND_FRAME) {
		play_sound(SOUND_BOMB_SIGNS);
	} else if ((frame == 60) || (frame == 68) || ((frame > 82) && !(frame % 4))) {
		singyoku_rotate(delta);
	}
}

void World::singyoku_move(int x, int y) {
	constexpr int LEFT_MAX = (PLAYFIELD_RIGHT - SinGyoku::SIZE);
	const int left = (boss.left + x);
	boss.left = ((left < 0) ? 0 : ((left > LEFT_MAX) ? LEFT_MAX : left));
	boss.top += y;
	if ((singyoku.frame % 2) == 0) {
		singyoku_rotate(1);
	}
}

// Half a turn of pellets, from one side over the bottom to the other.
void World::singyoku_spray() {
	static constexpr uint8_t COUNTS[] = { 10, 15, 20, 30 };
	const int count = COUNTS[int(progress.rank)];
	SinGyoku &s = singyoku;
	if (s.frame == 10) {
		s.direction = ((random.next15() % 2) ? 1 : -1);
	}
	if (s.frame < ATTACK_FRAME) {
		singyoku_spin_up(s.direction);
		return;
	}
	if (s.frame == ATTACK_FRAME) {
		s.angle = ((s.direction < 0) ? 0x00 : 0x80);
	}
	if (s.frame >= (ATTACK_FRAME + SPRAY_FRAMES)) {
		s.frame = 0;
		return;
	}
	singyoku_rotate(1);
	if ((s.frame % (SPRAY_FRAMES / count)) == 0) {
		pellets_add((boss.center_x() - 4), (boss.center_y() - 4), s.angle, 50);
		s.angle -= ((s.direction * 0x80) / count);
	}
}

void World::singyoku_slam() {
	static constexpr uint8_t SPEEDS[] = { 4, 4, 5, 6 };
	SinGyoku &s = singyoku;
	if (s.frame < ATTACK_FRAME) {
		singyoku_spin_up(1);
		return;
	}
	if (s.frame == ATTACK_FRAME) {
		const uint8_t angle = angle_towards(
			(boss.center_x() - (Player::W / 2)), (boss.center_y() - (Player::H / 2)),
			player.left, Player::TOP
		);
		s.velocity = polar(angle, SPEEDS[int(progress.rank)]);
		s.rising = false;
	}
	if (!s.rising) {
		singyoku_move(s.velocity.x, s.velocity.y);
		if (boss.top > (PLAYFIELD_BOTTOM - SinGyoku::SIZE)) {
			s.rising = true;
			boss.slam_landed = true;
			s.velocity = { 0, -4 };
		}
	} else if (s.velocity.y) {
		singyoku_move(0, s.velocity.y);
		// Quirk: rises a little further than where it started. It also stays at
		// the side where it came down.
		if (boss.top < SinGyoku::TOP_START) {
			s.velocity.y = 0;
		}
	} else {
		s.frame = 0;
	}
	// Deadly where it covers all of her.
	if (
		!player.invincible && (boss.left <= player.left) &&
		((boss.left + SinGyoku::SIZE - Player::W) >= player.left) &&
		(boss.top >= (Player::TOP - SinGyoku::SIZE))
	) {
		hit = true;
	}
}

void World::singyoku_transform(bool man) {
	SinGyoku &s = singyoku;
	const auto show = [&](SinGyoku::Form form, int cel) {
		s.form = form;
		s.cel = cel;
	};
	const int flash = (man ? 2 : 1);
	const int person = (man ? 3 : 0);
	switch (s.frame) {
	case FRAME_FLASH_1:  show(SinGyoku::Form::FLASH, 0); break;
	case FRAME_FLASH_2:  show(SinGyoku::Form::FLASH, flash); break;
	case FRAME_PERSON:   show(SinGyoku::Form::PERSON, person); break;
	case FRAME_ATTACK_1: show(SinGyoku::Form::PERSON, (person + 1)); break;
	case FRAME_ATTACK_2: show(SinGyoku::Form::PERSON, (man ? 4 : 2)); break;
	case FRAME_STILL:    show(SinGyoku::Form::PERSON, person); break;
	case FRAME_FLASH_3:  show(SinGyoku::Form::FLASH, flash); break;
	case FRAME_FLASH_4:  show(SinGyoku::Form::FLASH, 0); break;
	case FRAME_SPHERE:
		show(SinGyoku::Form::SPHERE, 0);
		s.frame = 0;
		break;
	default:
		if (s.frame < FRAME_FLASH_1) {
			singyoku_spin_up(1);
		}
		break;
	}
}

void World::singyoku_fire_chasing() {
	static constexpr uint8_t SPEEDS[] = { 55, 58, 62, 65 };
	for (const int angle : { 0xF0, 0x90 }) {
		pellets_add(
			(boss.center_x() - 4), (boss.center_y() - 4), angle, 16,
			PelletMotion::CHASE, SPEEDS[int(progress.rank)]
		);
	}
}

void World::singyoku_fire_crossing() {
	static constexpr uint8_t SPEEDS[] = { 60, 70, 75, 80 };
	const int speed = SPEEDS[int(progress.rank)];
	const int top = (boss.center_y() - 4);
	const int right = (boss.left + SinGyoku::SIZE);
	pellets_add((boss.left + HAND - 4), top, 0x30, speed);
	pellets_add((right - HAND + 4), top, 0x50, speed);
}

void World::singyoku_fire_downwards() {
	static constexpr uint8_t SPEEDS[] = { 48, 54, 60, 66 };
	for (int i = 0; i < 10; i++) {
		pellets_add(
			(boss.center_x() - 4), (boss.center_y() - 4), (random.next15() % 0x80),
			SPEEDS[int(progress.rank)]
		);
	}
}

void World::singyoku_fire_slings() {
	static constexpr uint8_t SPEEDS[] = { 48, 64, 80, 96 };
	for (int i = 0; i < 10; i++) {
		const int x = (random.next15() % SinGyoku::SIZE);
		const int y = (random.next15() % SinGyoku::SIZE);
		pellets_add(
			(boss.left + x), (boss.top + y), 0, 0, PelletMotion::SLING_AIMED,
			SPEEDS[int(progress.rank)]
		);
	}
}
