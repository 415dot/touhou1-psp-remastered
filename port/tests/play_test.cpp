// Plays Stages 1 to 5 from start to end with the player's own data, if it was
// converted already. A simple bot plays, see bot.hpp.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "../src/data_file.hpp"
#include "../src/game/stage_art.hpp"
#include "../src/game/world.hpp"
#include "bot.hpp"

static uint8_t late_bomb(const World &world) {
	return ((world.phase_frame == 3) ? KEY_BOMB : 0);
}

// Things that must be true in every frame.
static const char *problem(const World &w) {
	const Progress &p = w.progress;
	if ((p.lives < 0) || (p.lives > Progress::LIVES_MAX)) return "lives";
	if ((p.bombs < 0) || (p.bombs > Progress::BOMBS_MAX)) return "bombs";
	if ((p.pellet_speed < -15) || (p.pellet_speed > 20)) return "pellet speed";
	if ((w.player.left < 0) || (w.player.left > Player::LEFT_MAX)) return "player";
	if ((w.orb.left < -8) || (w.orb.left > (Orb::LEFT_MAX + 8))) return "orb";
	const auto cels = ((w.player.sheet == Player::Sheet::REGULAR_32X32)
		? 24
		: ((w.player.sheet == Player::Sheet::ACTION_48X48) ? 28 : 6)
	);
	if (w.player.cel >= cels) return "player's cel";
	if ((w.boss.cel < 0) || (w.boss.cel > 7)) return "boss's cel";
	return nullptr;
}

// Every sprite must exist, and nothing may be left out.
static const char *problem(const DrawList &list) {
	static constexpr int COUNTS[int(SpriteSheet::COUNT)] = {
		34, 28, 28, 6, 8, 3, 5, 9
	};
	for (const DrawCommand &c : list) {
		const bool sprite = (
			(c.kind == DrawCommand::SPRITE) || (c.kind == DrawCommand::SILHOUETTE)
		);
		if (sprite && (c.value >= COUNTS[int(c.sheet)])) return "sprite";
		if (sprite && (c.quarter > 4)) return "quarter of a sprite";
	}
	return ((list.count() >= DrawList::CAPACITY) ? "number of things to draw" : nullptr);
}

int main(int argc, char **argv) {
	if ((argc < 2) || (data_file::load(argv[1]) != data_file::Status::OK)) {
		std::printf("play: skipped, no converted game\n");
		return 0;
	}
	const SceneData *scene = data_file::scene(0);
	if (!scene) {
		std::printf("play: FAILED, no scene\n");
		return 1;
	}
	const int rank = ((argc > 2) ? std::atoi(argv[2]) : 1);
	int failures = 0;
	int most_drawn = 0;
	for (uint32_t seed = 1; seed <= 6; seed++) {
		Progress progress;
		progress.rank = Rank(rank);
		World world(*scene, progress, seed);
		auto art = std::make_unique<StageArt>();
		art->start(world);
		// The last two press buttons at random.
		const bool random_keys = (seed > 4);
		uint32_t noise = seed;
		uint8_t noise_keys = 0;
		long frames = 0;
		int misses = 0;
		long stage_frames[STAGES_PER_SCENE + 1] = {};
		while ((world.phase != Phase::FINISHED) && (frames < 400000)) {
			uint8_t keys = 0;
			const Phase before = world.phase;
			if (world.phase == Phase::GAME_OVER) {
				world.continue_game();
			} else if (random_keys) {
				noise = ((noise * 1103515245) + 12345);
				if ((frames % 3) == 0) {
					noise_keys = ((noise >> 16) & 0x1F);
					// Bombs are few, so most of them wait for a better moment.
					noise_keys &= (((noise >> 24) & 7) ? 0x0F : 0x1F);
				}
				keys = noise_keys;
			} else if (world.phase == Phase::PLAYING) {
				keys = bot(world);
			} else if (world.phase == Phase::HIT) {
				keys = ((seed & 1) ? late_bomb(world) : 0);
			} else {
				keys = (((frames % 8) == 0) ? KEY_SHOT : 0);
			}
			world.step(keys);
			art->update(world);
			most_drawn = std::max(most_drawn, art->draw.count());
			misses += ((world.phase == Phase::HIT) && (before != Phase::HIT));
			stage_frames[world.progress.stage]++;
			frames++;
			const char *what = problem(world);
			what = (what ? what : problem(art->draw));
			if (what) {
				std::printf("play: FAILED, impossible %s\n", what);
				return 1;
			}
		}
		const bool finished = (world.phase == Phase::FINISHED);
		// Nobody can expect random buttons to defeat the boss.
		failures += (!finished && !random_keys);
		std::printf(
			"rank %d, seed %u: %s, score %d, %d hits, %d continues, seconds:",
			rank, seed, (finished ? "done" : "not finished"), world.progress.score,
			misses, world.progress.continues
		);
		for (int i = 0; i < STAGES_PER_SCENE; i++) {
			std::printf(" %ld", (stage_frames[i] / 56));
		}
		std::printf("\n");
	}
	std::printf("at most %d things to draw\n", most_drawn);
	std::printf("play: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
