#include "world.hpp"

namespace {

constexpr int BLOCK_FRAMES = 8; // before the orb can touch the same thing again
constexpr int SLOW_TURRET_FRAMES = 200;
constexpr int QUICK_TURRET_FRAMES = 100;
constexpr int COOLDOWN_FRAMES = 7;
constexpr int TOUCH_DISTANCE = 24;

constexpr int PORTAL_ENTERED_FRAME = 20;
constexpr int PORTAL_LEFT_FRAME = 40;
constexpr int PORTAL_OPEN_FRAME = 60;

int absolute(int v) {
	return ((v < 0) ? -v : v);
}

bool is_obstacle(int type) {
	return (
		(type == int(ObstacleType::BUMPER)) ||
		((type >= int(ObstacleType::TURRET_SLOW)) &&
			(type < (int(ObstacleType::TURRET_QUICK) + TURRET_GROUPS))) ||
		((type >= int(ObstacleType::PORTAL)) &&
			(type <= int(ObstacleType::BAR_RIGHT)))
	);
}

}

bool World::orb_touches_tile(int left, int top) const {
	return (
		(absolute(left - orb.left) < TOUCH_DISTANCE) &&
		(absolute(top - orb.top) < TOUCH_DISTANCE)
	);
}

void World::obstacles_init() {
	const StageTiles &tiles = scene.stages[stage_in_scene()];
	obstacle_count = 0;
	if (!is_boss_stage()) {
		for (int i = 0; i < TILES; i++) {
			if (is_obstacle(tiles.obstacles[i])) {
				Obstacle &obstacle = obstacles[obstacle_count++];
				obstacle = {};
				obstacle.type = ObstacleType(tiles.obstacles[i]);
				obstacle.left = ((i % TILES_X) * TILE);
				obstacle.top = (PLAYFIELD_TOP + ((i / TILES_X) * TILE));
			}
		}
	}
	obstacles_reset();
}

void World::obstacles_reset() {
	for (int i = 0; i < obstacle_count; i++) {
		obstacles[i].frame = 0;
		obstacles[i].turret = Obstacle::Turret::READY;
		obstacles[i].cooldown = 0;
	}
	side_bars_blocked = false;
	portals = {};
	orb.in_portal = false;
}

void World::obstacles_update() {
	for (int i = 0; i < obstacle_count; i++) {
		Obstacle &obstacle = obstacles[i];
		if (obstacle.is_turret()) {
			turret_update(obstacle);
		} else if (obstacle.type == ObstacleType::PORTAL) {
			portal_update(i);
		} else if (obstacle.type == ObstacleType::BUMPER) {
			bumper_update(obstacle);
		} else {
			bar_update(obstacle);
		}
	}
}

void World::bumper_update(Obstacle &bumper) {
	if (!bumper.frame && orb_touches_tile(bumper.left, bumper.top)) {
		bumper.frame = 1;
		// Quirk: the orb always leaves through the top or bottom. Between two
		// bumpers, it can be caught.
		const int x = (orb.left - bumper.left);
		const bool above = (orb.top <= bumper.top);
		orb.top = (bumper.top + (above ? -TOUCH_DISTANCE : TOUCH_DISTANCE));
		if (((orb.velocity_x == 4) && (x < 0)) || ((orb.velocity_x == -4) && (x > 0))) {
			orb.velocity_x = -orb.velocity_x;
		}
		orb_new_force(Orb::Force::BOUNCE);
	}
	if (bumper.frame && (++bumper.frame >= BLOCK_FRAMES)) {
		bumper.frame = 0;
	}
}

void World::bar_update(Obstacle &bar) {
	const int x = (orb.left - bar.left);
	const int y = (orb.top - bar.top);
	const bool in_column = (absolute(x) < TILE);
	const bool in_row = (absolute(y) < TILE);
	if (!bar.frame) {
		switch (bar.type) {
		case ObstacleType::BAR_TOP:
		case ObstacleType::BAR_BOTTOM: {
			const bool touches = ((bar.type == ObstacleType::BAR_TOP)
				? ((y < 0) && (y >= -TILE))
				: ((y > 0) && (y <= TILE))
			);
			if (in_column && touches) {
				bar.frame = 1;
				orb_reflect_y();
			}
			break;
		}
		default: {
			const bool touches = ((bar.type == ObstacleType::BAR_LEFT)
				? ((x <= 0) && (x >= -TILE))
				: ((x >= 0) && (x <= TILE))
			);
			// Two bars in a column would turn the orb around twice.
			if (in_row && touches && !side_bars_blocked) {
				bar.frame = 1;
				side_bars_blocked = true;
				if (orb.velocity_x) {
					orb.velocity_x = -orb.velocity_x;
				} else {
					orb_reflect_y();
				}
			}
			break;
		}
		}
	}
	if (bar.frame && (++bar.frame >= BLOCK_FRAMES)) {
		bar.frame = 0;
		side_bars_blocked = false;
	}
}

void World::turret_update(Obstacle &turret) {
	static constexpr PelletGroup GROUPS[TURRET_GROUPS] = {
		PelletGroup::AIMED_1, PelletGroup::RANDOM_AIMED_1, PelletGroup::AIMED_WIDE_2,
		PelletGroup::AIMED_WIDE_3, PelletGroup::AIMED_WIDE_4, PelletGroup::AIMED_WIDE_5,
	};
	if (progress.rank == Rank::EASY) {
		return;
	}
	const bool quick = (turret.type >= ObstacleType::TURRET_QUICK);
	turret.frame++;
	if (turret.frame < (quick ? QUICK_TURRET_FRAMES : SLOW_TURRET_FRAMES)) {
		return;
	}
	switch (turret.turret) {
	case Obstacle::Turret::READY:
		turret.turret = Obstacle::Turret::WARM_UP;
		break;
	case Obstacle::Turret::WARM_UP:
		if ((turret.frame % 10) == 9) {
			turret.turret = Obstacle::Turret::FIRE;
		}
		break;
	case Obstacle::Turret::FIRE: {
		constexpr int CENTER = ((TILE - Pellet::SIZE) / 2);
		const int first = int(quick ? ObstacleType::TURRET_QUICK : ObstacleType::TURRET_SLOW);
		pellets_add_group(
			(turret.left + CENTER), (turret.top + CENTER),
			GROUPS[int(turret.type) - first], 56
		);
		turret.turret = Obstacle::Turret::COOLDOWN;
		turret.cooldown = 0;
		break;
	}
	case Obstacle::Turret::COOLDOWN:
		if (++turret.cooldown >= COOLDOWN_FRAMES) {
			turret.turret = Obstacle::Turret::READY;
			turret.frame = 0;
		}
		break;
	}
}

void World::portal_update(int i) {
	Obstacle &portal = obstacles[i];
	if (portals.entered < 0) {
		if (orb_touches_tile(portal.left, portal.top)) {
			portals.entered = i;
			portals.exit = i;
			portal.frame = 1;
			orb.in_portal = true;
		}
		return;
	}
	if (portals.entered != i) {
		return;
	}
	portal.frame++;
	if (portal.frame == PORTAL_ENTERED_FRAME) {
		// Quirk: with few portals, the orb sometimes comes out of the same one.
		constexpr int TRIES = 16;
		for (int n = 0; n < (TRIES * obstacle_count); n++) {
			const int other = (n % obstacle_count);
			if (
				(obstacles[other].type == ObstacleType::PORTAL) &&
				((random.next15() % 4) == 0) && (other != i)
			) {
				portals.exit = other;
				break;
			}
		}
	} else if (portal.frame == PORTAL_LEFT_FRAME) {
		static constexpr int8_t VELOCITIES[5] = { 0, -4, 4, -8, 8 };
		orb.velocity_x = VELOCITIES[random.next15() % 5];
		orb_new_force(float((random.next15() % 19) - 9));
		orb.left = orb.left_before = obstacles[portals.exit].left;
		orb.top = orb.top_before = obstacles[portals.exit].top;
		orb.in_portal = false;
	} else if (portal.frame >= PORTAL_OPEN_FRAME) {
		portal.frame = 0;
		portals = {};
	}
}
