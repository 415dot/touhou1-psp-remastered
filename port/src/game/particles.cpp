#include "world.hpp"

// Decorative drifting dust particles used behind several bosses.

namespace {

constexpr int SCREEN_W = PLAYFIELD_RIGHT;
constexpr int SCREEN_H = PLAYFIELD_BOTTOM;
constexpr int SPAWN_INTERVAL = 2;
constexpr int MAX_SPEED = 10;

}

void World::particles_clear() {
	for (auto &p : particles) {
		p = {};
	}
	particle_cycle = 0;
}

void World::particles_update(ParticleOrigin origin) {
	if (origin == ParticleOrigin::NONE) {
		return;
	}
	// Fixed off-by-one from the original so slot PARTICLES is never touched.
	particle_cycle++;
	if (particle_cycle >= (SPAWN_INTERVAL * PARTICLES)) {
		particle_cycle = 0;
	}
	if ((particle_cycle % SPAWN_INTERVAL) == 0) {
		const int i = (particle_cycle / SPAWN_INTERVAL);
		Particle &p = particles[i];
		if (!p.alive) {
			p.alive = true;
			const int speed = ((random.next15() % MAX_SPEED) + 1);
			if ((i % 2) == 0) {
				switch (origin) {
				case ParticleOrigin::TOP:
				case ParticleOrigin::TOP_RIGHT:
				case ParticleOrigin::TOP_LEFT:
					p.x = to_subpixels(random.next15() % SCREEN_W);
					p.y = 0;
					break;
				case ParticleOrigin::BOTTOM_RIGHT:
				case ParticleOrigin::BOTTOM:
				case ParticleOrigin::BOTTOM_LEFT:
					p.x = to_subpixels(random.next15() % SCREEN_W);
					p.y = to_subpixels(SCREEN_H - 1);
					break;
				case ParticleOrigin::RIGHT:
				case ParticleOrigin::LEFT:
					p.x = ((origin == ParticleOrigin::RIGHT) ? to_subpixels(SCREEN_W - 1) : 0);
					p.y = to_subpixels(random.next15() % SCREEN_H);
					break;
				default:
					break;
				}
			} else {
				switch (origin) {
				case ParticleOrigin::TOP_RIGHT:
				case ParticleOrigin::RIGHT:
				case ParticleOrigin::BOTTOM_RIGHT:
					p.x = to_subpixels(SCREEN_W - 1);
					p.y = to_subpixels(random.next15() % SCREEN_H);
					break;
				case ParticleOrigin::BOTTOM_LEFT:
				case ParticleOrigin::LEFT:
				case ParticleOrigin::TOP_LEFT:
					p.x = 0;
					p.y = to_subpixels(random.next15() % SCREEN_H);
					break;
				case ParticleOrigin::TOP:
				case ParticleOrigin::BOTTOM:
					p.x = to_subpixels(random.next15() % SCREEN_W);
					p.y = ((origin == ParticleOrigin::TOP) ? 0 : to_subpixels(SCREEN_H - 1));
					break;
				default:
					break;
				}
			}
			const int diag_x = (speed * 13); // 0.8125 in subpixels
			const int diag_y = (speed * 8);  // 0.5 in subpixels
			switch (origin) {
			case ParticleOrigin::TOP:
				p.vx = 0;
				p.vy = to_subpixels(speed);
				break;
			case ParticleOrigin::TOP_RIGHT:
				p.vx = -diag_x;
				p.vy = diag_y;
				break;
			case ParticleOrigin::RIGHT:
				p.vx = to_subpixels(-speed);
				p.vy = 0;
				break;
			case ParticleOrigin::BOTTOM_RIGHT:
				p.vx = -diag_x;
				p.vy = -diag_y;
				break;
			case ParticleOrigin::BOTTOM:
				p.vx = 0;
				p.vy = to_subpixels(-speed);
				break;
			case ParticleOrigin::BOTTOM_LEFT:
				p.vx = diag_x;
				p.vy = -diag_y;
				break;
			case ParticleOrigin::LEFT:
				p.vx = to_subpixels(speed);
				p.vy = 0;
				break;
			case ParticleOrigin::TOP_LEFT:
				p.vx = diag_x;
				p.vy = diag_y;
				break;
			default:
				break;
			}
		}
	}
	for (auto &p : particles) {
		if (!p.alive) {
			continue;
		}
		p.x += p.vx;
		p.y += p.vy;
		if (
			(p.x < 0) || (p.x > to_subpixels(SCREEN_W - 1)) ||
			(p.y < 0) || (p.y > to_subpixels(SCREEN_H - 1))
		) {
			p.alive = false;
		}
	}
}
