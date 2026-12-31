#include "world.hpp"

namespace {

constexpr int SPEED_MIN = 16;
constexpr int VELOCITY_MAX = (8 * SUBPIXELS);
constexpr int DEFLECTED_SPEED = (8 * SUBPIXELS);
constexpr int DESTROY_SCORE = 10;
constexpr int CLOUD_FRAMES = 9;
constexpr int PELLET_SPEED_UNIT = 40; // [Progress::pellet_speed] for 100%

constexpr int LEFT_MIN = to_subpixels(PLAYFIELD_LEFT);
constexpr int LEFT_MAX = to_subpixels(PLAYFIELD_RIGHT - Pellet::SIZE);
constexpr int TOP_MIN = to_subpixels(PLAYFIELD_TOP);
constexpr int TOP_MAX = to_subpixels(PLAYFIELD_BOTTOM);

constexpr int CHASE_TOP_MAX = to_subpixels(PLAYFIELD_BOTTOM - 80);
constexpr int SLING_STEP = 8;
constexpr int SPIN_STEP = 4;
constexpr int SPIN_RADIUS = to_subpixels(16);

// Modern change: the part of Reimu that a pellet must touch, about two thirds
// of the original's 17x24 pixels, or 17x16 during a slide.
constexpr int HIT_LEFT = 7;
constexpr int HIT_W = 11;
constexpr int HIT_TOP = 4;
constexpr int HIT_H = 16;
constexpr int HIT_TOP_SLIDING = 11;
constexpr int HIT_H_SLIDING = 11;

int sign(int v) {
	return ((v > 0) - (v < 0));
}

}

int World::pellet_final_speed(int speed) const {
	speed += (int(progress.rank) * 6);
	speed += ((progress.pellet_speed * speed) / PELLET_SPEED_UNIT);
	return ((speed < SPEED_MIN) ? SPEED_MIN : speed);
}

Pellet *World::pellet_new(int left, int top) {
	for (auto &pellet : pellets) {
		if (pellet.state == Pellet::State::FREE) {
			pellet = {};
			pellet.state = (
				pellets_with_cloud ? Pellet::State::CLOUD : Pellet::State::MOVING
			);
			pellet.left = to_subpixels(left);
			pellet.top = to_subpixels(top);
			return &pellet;
		}
	}
	return nullptr;
}

void World::pellets_add_group(int left, int top, PelletGroup group, int speed) {
	if (
		(left >= PLAYFIELD_RIGHT) || (left < (PLAYFIELD_LEFT - Pellet::SIZE)) ||
		(top > PLAYFIELD_BOTTOM) || (top < (PLAYFIELD_TOP - Pellet::SIZE))
	) {
		return;
	}
	speed = pellet_final_speed(speed);
	const auto add = [&](int angle) {
		if (Pellet *pellet = pellet_new(left, top)) {
			const Vector v = polar(uint8_t(angle), speed);
			pellet->vx = v.x;
			pellet->vy = v.y;
		}
	};
	const int aim = angle_towards(
		left, top, (player.center_x() - (Pellet::SIZE / 2)), Player::CENTER_Y
	);
	switch (group) {
	case PelletGroup::DOWN_1:
		add(0x40);
		return;
	case PelletGroup::AIMED_1:
		// Quirk: aims 4 pixels further to the left than all others.
		add(angle_towards(
			left, top, (player.center_x() - Pellet::SIZE), Player::CENTER_Y
		));
		return;
	case PelletGroup::RANDOM_AIMED_1:
		add(aim + (random.next15() & 0x0F) - 7);
		return;
	case PelletGroup::RANDOM_WIDE_1:
		add((random.next15() & 0x3F) + 0x20);
		return;
	default:
		break;
	}
	const bool aimed = (group >= PelletGroup::AIMED_WIDE_2);
	const int kind = (
		int(group) - int(aimed ? PelletGroup::AIMED_WIDE_2 : PelletGroup::WIDE_2)
	);
	const int count = (2 + (kind / 2));
	const bool wide = ((kind & 1) == 0);
	static constexpr uint8_t WIDE_STEPS[] = { 12, 9, 8, 8 };
	const int step = (wide ? WIDE_STEPS[count - 2] : 4);
	const int center = (aimed ? aim : 0x40);
	// Two spread to 1 step on either side, four to 1 and 3, others to 0, 1 and 2.
	for (int i = 0; i < count; i++) {
		if (count & 1) {
			const int distance = (((i + 1) / 2) * step);
			add(center + ((i & 1) ? distance : -distance));
		} else {
			const int distance = (((i & ~1) + 1) * step);
			add(center + ((i & 1) ? -distance : distance));
		}
	}
}

void World::pellets_add(
	int left, int top, uint8_t angle, int speed, PelletMotion motion,
	int motion_speed, int spin_x, int spin_y
) {
	Pellet *pellet = pellet_new(left, top);
	if (!pellet) {
		return;
	}
	const Vector v = polar(angle, pellet_final_speed(speed));
	pellet->vx = v.x;
	pellet->vy = v.y;
	pellet->motion = motion;
	pellet->speed = motion_speed;
	if (motion == PelletMotion::SPIN) {
		const Vector center = polar(angle, motion_speed);
		pellet->spin_x = to_subpixels(spin_x);
		pellet->spin_y = to_subpixels(spin_y);
		pellet->spin_vx = center.x;
		pellet->spin_vy = center.y;
		pellet->angle = angle_towards(spin_x, spin_y, left, top);
	}
}

void World::pellet_apply_motion(Pellet &pellet) {
	const auto towards_player = [&] {
		const uint8_t angle = angle_towards(
			to_pixel(pellet.left), to_pixel(pellet.top),
			(player.center_x() - Pellet::SIZE), Player::CENTER_Y
		);
		return polar(angle, pellet.speed);
	};
	switch (pellet.motion) {
	case PelletMotion::REGULAR:
		break;
	case PelletMotion::GRAVITY:
		pellet.vy += pellet.speed;
		break;
	case PelletMotion::SLING_AIMED: {
		if (!pellet.sling) {
			pellet.sling = ((random.next15() & 1) ? -1 : 1);
		}
		const Vector v = polar(uint8_t(pellet.angle), pellet.speed);
		pellet.vx = ((pellet.sling > 0) ? v.x : v.y);
		pellet.vy = ((pellet.sling > 0) ? v.y : v.x);
		pellet.angle += SLING_STEP;
		if (pellet.angle > 0x100) {
			const Vector aimed = towards_player();
			pellet.vx = aimed.x;
			pellet.vy = aimed.y;
			pellet.motion = PelletMotion::REGULAR;
		}
		break;
	}
	case PelletMotion::FALL_FROM_TOP:
		if (to_pixel(pellet.top) <= (PLAYFIELD_TOP + 6)) {
			pellet.vx = 0;
			pellet.vy = pellet.speed;
			pellet.motion = PelletMotion::REGULAR;
			if (to_pixel(pellet.top) <= PLAYFIELD_TOP) {
				pellet.top = to_subpixels(PLAYFIELD_TOP + 1);
			}
		}
		break;
	case PelletMotion::SPIN: {
		const Vector v = polar(uint8_t(pellet.angle), SPIN_RADIUS);
		pellet.left = (pellet.spin_x + v.x);
		pellet.top = (pellet.spin_y + v.y);
		pellet.spin_x += pellet.spin_vx;
		pellet.spin_y += pellet.spin_vy;
		pellet.vx = pellet.vy = 0;
		pellet.angle += SPIN_STEP;
		break;
	}
	case PelletMotion::CHASE:
		if (pellet.top < CHASE_TOP_MAX) {
			const Vector v = towards_player();
			pellet.vx += sign(v.x - pellet.vx);
			pellet.vy += sign(v.y - pellet.vy);
		}
		break;
	}
}

void World::pellets_update() {
	for (auto &pellet : pellets) {
		if (pellet.state == Pellet::State::CLOUD) {
			if (++pellet.cloud_frame >= (CLOUD_FRAMES - 1)) {
				pellet.state = Pellet::State::MOVING;
			}
			if (pellet.state == Pellet::State::CLOUD) {
				continue;
			}
		}
		if (pellet.state != Pellet::State::MOVING) {
			continue;
		}
		pellet_apply_motion(pellet);
		// Quirk: only limited to the right and down.
		pellet.vx = ((pellet.vx > VELOCITY_MAX) ? VELOCITY_MAX : pellet.vx);
		pellet.vy = ((pellet.vy > VELOCITY_MAX) ? VELOCITY_MAX : pellet.vy);
		pellet.left += pellet.vx;
		pellet.top += pellet.vy;
		const bool shot_away = (
			!pellet.decay_frame &&
			shots_hit_pellet(to_pixel(pellet.left), to_pixel(pellet.top))
		);
		if (
			shot_away || (pellet.top >= TOP_MAX) || (pellet.top < TOP_MIN) ||
			(pellet.left >= LEFT_MAX) || (pellet.left <= LEFT_MIN)
		) {
			pellet.state = Pellet::State::FREE;
		}
	}
	shots_update();
	for (auto &pellet : pellets) {
		if (pellet.state != Pellet::State::MOVING) {
			continue;
		}
		if (!pellet.decay_frame) {
			pellet_touch(pellet);
		}
		if (pellet.decay_frame) {
			if (++pellet.decay_frame > Pellet::DECAY_FRAMES) {
				pellet.state = Pellet::State::FREE;
			}
		} else if (pellet_hits_player(pellet)) {
			hit = true;
			pellet.state = Pellet::State::FREE;
		}
	}
}

// The orb destroys pellets, and Reimu's rod pushes them aside.
void World::pellet_touch(Pellet &pellet) {
	const int left = to_pixel(pellet.left);
	const int top = to_pixel(pellet.top);
	const int y = (top - orb.top);
	const int x = (left - orb.left);
	// Quirk: reaches 8 pixels further to the left.
	if (
		(x < Orb::W) && (x > -(2 * Pellet::SIZE)) && (y < Orb::H) &&
		(y > -Pellet::SIZE)
	) {
		pellet.vx >>= 1;
		pellet.vy >>= 1;
		pellet.decay_frame = 1;
		progress.score += DESTROY_SCORE;
		return;
	}
	const int reach_x = (left - (player.left - Pellet::SIZE));
	const int reach_y = (top - (Player::TOP - (2 * Pellet::SIZE)));
	constexpr int REACH = (Player::W + (2 * Pellet::SIZE));
	if (
		player.deflecting && (reach_x < REACH) && (reach_x > -Pellet::SIZE) &&
		(reach_y < REACH) && (reach_y > -Pellet::SIZE)
	) {
		const bool to_left = (left <= (player.left + 12));
		pellet.vx = (to_left ? -DEFLECTED_SPEED : DEFLECTED_SPEED);
		pellet.vy = 0;
		pellet.motion = PelletMotion::REGULAR;
	}
}

bool World::pellet_hits_player(const Pellet &pellet) const {
	const int x = (to_pixel(pellet.left) - player.left - HIT_LEFT);
	const int y = (
		to_pixel(pellet.top) - Player::TOP -
		(player.sliding ? HIT_TOP_SLIDING : HIT_TOP)
	);
	return (
		!player.invincible && (x >= 0) && (x < HIT_W) && (y >= 0) &&
		(y < (player.sliding ? HIT_H_SLIDING : HIT_H))
	);
}

void World::pellets_decay() {
	for (auto &pellet : pellets) {
		if ((pellet.state == Pellet::State::MOVING) && !pellet.decay_frame) {
			pellet.vx = ((pellet.vx * 2) / 3);
			pellet.vy = ((pellet.vy * 2) / 3);
			pellet.decay_frame = 1;
			progress.score += DESTROY_SCORE;
		}
	}
}

void World::pellets_clear() {
	for (auto &pellet : pellets) {
		pellet = {};
	}
}
