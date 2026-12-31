#include "world.hpp"

namespace {

constexpr float BOUNCINESS = 0.78f;
constexpr float VELOCITY_MAX = 16;
constexpr int FRAMES_PER_GRAVITY_STEP = 5;
constexpr int REPEL_FORCE = -13;
constexpr int ROTATION_END = 10; // Quirk: the fourth cel is shown for one frame
constexpr int ROTATION_LAST = 9;

int absolute(int v) {
	return ((v < 0) ? -v : v);
}

}

void World::orb_new_force(float force) {
	orb.force = force;
	orb.force_frame = 0;
}

void World::orb_new_force(Orb::Force type) {
	const float v = orb.velocity_y;
	switch (type) {
	case Orb::Force::BOUNCE:
		// An orb that keeps bouncing on the spot drifts away sooner or later.
		if ((orb.velocity_x == 0) && (orb.force_frame < 17)) {
			if ((random.next15() % 50) == 0) {
				orb.velocity_x = -4;
			}
			if ((random.next15() % 50) == 1) {
				orb.velocity_x = 4;
			}
		}
		orb_new_force(-v * BOUNCINESS);
		break;
	case Orb::Force::BOUNCE_TOP:
		orb_new_force(-v - float(orb.force_frame / 4));
		break;
	case Orb::Force::SHOT:
		orb_new_force(-10 + (v / 2));
		break;
	}
}

void World::orb_move_x() {
	orb.left += orb.velocity_x;
	if ((orb.left <= PLAYFIELD_LEFT) && (orb.velocity_x < 0)) {
		orb.velocity_x = -orb.velocity_x;
	}
	if ((orb.left >= Orb::LEFT_MAX) && (orb.velocity_x > 0)) {
		orb.velocity_x = -orb.velocity_x;
	}
}

void World::orb_move_y() {
	// Quirk: gravity only grows every 5 frames, and the limit is not applied to
	// how far the orb really moves.
	const float v = (float(orb.force_frame / FRAMES_PER_GRAVITY_STEP) + orb.force);
	orb.velocity_y = (
		(v > VELOCITY_MAX) ? VELOCITY_MAX : ((v < -VELOCITY_MAX) ? -VELOCITY_MAX : v)
	);
	orb.top += int(v);
}

void World::orb_update() {
	if (orb.in_portal) {
		return;
	}
	orb_move_x();
	orb_move_y();
	orb.rotation += ((orb.velocity_x < 0) - (orb.velocity_x > 0));
	if (orb.rotation >= ROTATION_END) {
		orb.rotation = 0;
	} else if (orb.rotation < 0) {
		orb.rotation = ROTATION_LAST;
	}
	if (orb.top > Orb::TOP_MAX) {
		orb_new_force(Orb::Force::BOUNCE);
		orb.top = Orb::TOP_MAX;
		combo = 0;
	}
	if (orb.top < Orb::TOP_MIN) {
		orb_new_force(Orb::Force::BOUNCE_TOP);
		orb.top = Orb::TOP_MIN;
	}
}

bool World::orb_near_player(int w, int h) const {
	return (
		(absolute(orb.left - player.left) < w) &&
		(absolute(orb.top - Player::TOP) < h)
	);
}

void World::orb_hit_player() {
	if (
		!orb.in_portal && !player.invincible && !player.invincible_to_orb &&
		orb_near_player(24, 16)
	) {
		hit = true;
	}
}

// The later a swing or kick hits the orb, the weaker it is. [swing] grows from 1.
void World::orb_repel(int swing) {
	if (!orb_near_player(40, 32)) {
		return;
	}
	const int distance = (player.left - orb.left);
	if (distance > 0) {
		orb.velocity_x = -4;
	} else if (distance < 0) {
		orb.velocity_x = 4;
	} else {
		// Quirk: never to the right.
		orb.velocity_x = 0;
		const bool first = ((random.next15() % 8) == 0);
		const bool second = ((random.next15() % 8) == 4);
		if (first || second) {
			orb.velocity_x = -4;
		}
	}
	orb_new_force(float((swing / 2) + REPEL_FORCE));
}

void World::orb_push(int velocity_x) {
	if (orb_near_player(40, 32)) {
		orb.velocity_x = velocity_x;
		orb_new_force(-10.0f);
	}
}
