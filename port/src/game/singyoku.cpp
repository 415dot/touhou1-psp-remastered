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

void World::boss_update() {
	SinGyoku &b = boss;
	b.left_before = b.left;
	b.top_before = b.top;
	b.frame++;
	b.hit_frame++;
	switch (b.pattern) {
	case SinGyoku::Pattern::SPRAY:
		boss_spray();
		break;
	case SinGyoku::Pattern::SLAM:
		boss_slam();
		break;
	case SinGyoku::Pattern::CHASING:
		boss_transform(false);
		if (
			(b.frame > FRAME_FIRE_START) && (b.frame <= FRAME_CHASING_END) &&
			((b.frame % 8) == 0)
		) {
			boss_fire_chasing();
		}
		break;
	case SinGyoku::Pattern::CROSSING:
		boss_transform(false);
		if ((b.frame > FRAME_FIRE_START) && ((b.frame % 8) == 0)) {
			boss_fire_crossing();
		}
		break;
	case SinGyoku::Pattern::DOWNWARDS:
	case SinGyoku::Pattern::SLINGS:
		boss_transform(true);
		if (
			(b.frame == FRAME_ATTACK_1) || (b.frame == FRAME_ATTACK_2) ||
			(b.frame == FRAME_STILL)
		) {
			if (b.pattern == SinGyoku::Pattern::DOWNWARDS) {
				boss_fire_downwards();
			} else {
				boss_fire_slings();
			}
		}
		break;
	}
	if (b.frame == 0) {
		boss_next_pattern();
	}
	boss_check_hits();
	// Quirk: a slam is always finished first.
	if (
		(b.phase == 1) && (b.hp <= SinGyoku::HP_PHASE_2) && !b.invincible &&
		(b.pattern != SinGyoku::Pattern::SLAM)
	) {
		b.phase = 2;
		b.pattern = SinGyoku::Pattern::CHASING;
		b.frame = 0;
		b.hit_frame = 0;
	}
}

void World::boss_next_pattern() {
	static constexpr SinGyoku::Pattern TRANSFORMED[] = {
		SinGyoku::Pattern::CHASING, SinGyoku::Pattern::DOWNWARDS,
		SinGyoku::Pattern::CROSSING, SinGyoku::Pattern::SLINGS,
	};
	if (boss.pattern != SinGyoku::Pattern::SLAM) {
		boss.pattern = SinGyoku::Pattern::SLAM;
	} else if (boss.phase == 1) {
		boss.pattern = SinGyoku::Pattern::SPRAY;
	} else {
		boss.pattern = TRANSFORMED[random.next15() % 4];
	}
}

void World::boss_check_hits() {
	SinGyoku &b = boss;
	// Quirk: this area lies 16 pixels too far to the right.
	shots_hit_boss(
		(b.left + 16), (b.top + 32), (b.left + 16 + 112), (b.top + 32 + 64)
	);
	const int x = (orb.left - b.left);
	const int y = (orb.top - b.top);
	// Quirk: an orb inside a portal can't happen here, so nobody checks for it.
	const bool touched = ((x >= -16) && (x <= 80) && (y >= -16) && (y <= 80));
	if ((touched && !b.invincible) || bomb_hurts_boss()) {
		b.hit_frame = 0;
		b.hp--;
		b.invincible = true;
		if (orb.velocity_x) {
			orb.velocity_x = ((orb.velocity_x < 0) ? 4 : -4);
		} else {
			constexpr int CENTER = (PLAYFIELD_CENTER_X - (Orb::W / 2));
			orb.velocity_x = ((orb.left < CENTER) ? 4 : -4);
		}
		progress.score += HIT_POINTS;
		play_sound(SOUND_BOSS_HIT);
	}
	if (b.hit_frame > SinGyoku::INVINCIBLE_FRAMES) {
		b.hit_frame = 0;
		b.invincible = false;
	}
}

void World::boss_rotate(int delta) {
	boss.form = SinGyoku::Form::SPHERE;
	boss.cel = ((boss.cel + delta + SPHERE_CELS) % SPHERE_CELS);
}

void World::boss_spin_up(int delta) {
	const int frame = boss.frame;
	if (frame < SPIN_SOUND_FRAME) {
		boss.form = SinGyoku::Form::SPHERE;
		boss.cel = 0;
	} else if (frame == SPIN_SOUND_FRAME) {
		play_sound(SOUND_BOMB_SIGNS);
	} else if ((frame == 60) || (frame == 68) || ((frame > 82) && !(frame % 4))) {
		boss_rotate(delta);
	}
}

void World::boss_move(int x, int y) {
	constexpr int LEFT_MAX = (PLAYFIELD_RIGHT - SinGyoku::SIZE);
	const int left = (boss.left + x);
	boss.left = ((left < 0) ? 0 : ((left > LEFT_MAX) ? LEFT_MAX : left));
	boss.top += y;
	if ((boss.frame % 2) == 0) {
		boss_rotate(1);
	}
}

// Half a turn of pellets, from one side over the bottom to the other.
void World::boss_spray() {
	static constexpr uint8_t COUNTS[] = { 10, 15, 20, 30 };
	const int count = COUNTS[int(progress.rank)];
	SinGyoku &b = boss;
	if (b.frame == 10) {
		b.direction = ((random.next15() % 2) ? 1 : -1);
	}
	if (b.frame < ATTACK_FRAME) {
		boss_spin_up(b.direction);
		return;
	}
	if (b.frame == ATTACK_FRAME) {
		b.angle = ((b.direction < 0) ? 0x00 : 0x80);
	}
	if (b.frame >= (ATTACK_FRAME + SPRAY_FRAMES)) {
		b.frame = 0;
		return;
	}
	boss_rotate(1);
	if ((b.frame % (SPRAY_FRAMES / count)) == 0) {
		pellets_add((b.center_x() - 4), (b.center_y() - 4), b.angle, 50);
		b.angle -= ((b.direction * 0x80) / count);
	}
}

void World::boss_slam() {
	static constexpr uint8_t SPEEDS[] = { 4, 4, 5, 6 };
	SinGyoku &b = boss;
	if (b.frame < ATTACK_FRAME) {
		boss_spin_up(1);
		return;
	}
	if (b.frame == ATTACK_FRAME) {
		const uint8_t angle = angle_towards(
			(b.center_x() - (Player::W / 2)), (b.center_y() - (Player::H / 2)),
			player.left, Player::TOP
		);
		b.velocity = polar(angle, SPEEDS[int(progress.rank)]);
		b.rising = false;
	}
	if (!b.rising) {
		boss_move(b.velocity.x, b.velocity.y);
		if (b.top > (PLAYFIELD_BOTTOM - SinGyoku::SIZE)) {
			b.rising = true;
			b.velocity = { 0, -4 };
		}
	} else if (b.velocity.y) {
		boss_move(0, b.velocity.y);
		// Quirk: rises a little further than where it started. It also stays at
		// the side where it came down.
		if (b.top < SinGyoku::TOP_START) {
			b.velocity.y = 0;
		}
	} else {
		b.frame = 0;
	}
	// Deadly where it covers all of her.
	if (
		!player.invincible && (b.left <= player.left) &&
		((b.left + SinGyoku::SIZE - Player::W) >= player.left) &&
		(b.top >= (Player::TOP - SinGyoku::SIZE))
	) {
		hit = true;
	}
}

void World::boss_transform(bool man) {
	SinGyoku &b = boss;
	const auto show = [&](SinGyoku::Form form, int cel) {
		b.form = form;
		b.cel = cel;
	};
	const int flash = (man ? 2 : 1);
	const int person = (man ? 3 : 0);
	switch (b.frame) {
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
		b.frame = 0;
		break;
	default:
		if (b.frame < FRAME_FLASH_1) {
			boss_spin_up(1);
		}
		break;
	}
}

void World::boss_fire_chasing() {
	static constexpr uint8_t SPEEDS[] = { 55, 58, 62, 65 };
	for (const int angle : { 0xF0, 0x90 }) {
		pellets_add(
			(boss.center_x() - 4), (boss.center_y() - 4), angle, 16,
			PelletMotion::CHASE, SPEEDS[int(progress.rank)]
		);
	}
}

void World::boss_fire_crossing() {
	static constexpr uint8_t SPEEDS[] = { 60, 70, 75, 80 };
	const int speed = SPEEDS[int(progress.rank)];
	const int top = (boss.center_y() - 4);
	const int right = (boss.left + SinGyoku::SIZE);
	pellets_add((boss.left + HAND - 4), top, 0x30, speed);
	pellets_add((right - HAND + 4), top, 0x50, speed);
}

void World::boss_fire_downwards() {
	static constexpr uint8_t SPEEDS[] = { 48, 54, 60, 66 };
	for (int i = 0; i < 10; i++) {
		pellets_add(
			(boss.center_x() - 4), (boss.center_y() - 4), (random.next15() % 0x80),
			SPEEDS[int(progress.rank)]
		);
	}
}

void World::boss_fire_slings() {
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
