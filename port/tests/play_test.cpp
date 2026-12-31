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
	// orb_move_x() flips velocity without clamping, so an edge +/-8 push can step past 0.
	if ((w.orb.left < -16) || (w.orb.left > (Orb::LEFT_MAX + 16))) return "orb";
	const auto cels = ((w.player.sheet == Player::Sheet::REGULAR_32X32)
		? 24
		: ((w.player.sheet == Player::Sheet::ACTION_48X48) ? 28 : 6)
	);
	if (w.player.cel >= cels) return "player's cel";
	if ((w.scene_id() == 0) && ((w.singyoku.cel < 0) || (w.singyoku.cel > 7))) {
		return "boss's cel";
	}
	return nullptr;
}

// Every sprite must exist, and nothing may be left out.
static const char *problem(const DrawList &list, const int (&counts)[int(SpriteSheet::COUNT)]) {
	for (const DrawCommand &c : list) {
		const bool sprite = (
			(c.kind == DrawCommand::SPRITE) || (c.kind == DrawCommand::SILHOUETTE)
		);
		if (sprite && (c.value >= counts[int(c.sheet)])) return "sprite";
		if (sprite && (c.quarter > 4)) return "quarter of a sprite";
	}
	return ((list.count() >= DrawList::CAPACITY) ? "number of things to draw" : nullptr);
}

int main(int argc, char **argv) {
	if ((argc < 2) || (data_file::load(argv[1]) != data_file::Status::OK)) {
		std::printf("play: skipped, no converted game\n");
		return 0;
	}
	const int rank = ((argc > 2) ? std::atoi(argv[2]) : 1);
	const int scene_id = ((argc > 3) ? std::atoi(argv[3]) : 0);
	if (!data_file::load_group(data_file::scene_group(scene_id))) {
		std::printf("play: FAILED, no group for scene %d\n", scene_id);
		return 1;
	}
	const SceneData *scene = data_file::scene(scene_id);
	if (!scene) {
		std::printf("play: FAILED, no scene %d\n", scene_id);
		return 1;
	}
	int counts[int(SpriteSheet::COUNT)] = {};
	static constexpr const char *RESIDENT_SHEETS[] = {
		"stage", "player", "player.48x48", "player.48x32", "bomb.signs", "missiles"
	};
	for (int i = 0; i < int(SpriteSheet::SCENE_0); i++) {
		const auto *s = data_file::sheet(RESIDENT_SHEETS[i]);
		if (!s) {
			std::printf("play: FAILED, missing sheet %s\n", RESIDENT_SHEETS[i]);
			return 1;
		}
		counts[i] = s->count;
	}
	for (int slot = 0; slot < (int(SpriteSheet::COUNT) - int(SpriteSheet::SCENE_0)); slot++) {
		const char *name = scene_sheet_name(scene_id, slot);
		if (name) {
			const auto *s = data_file::sheet(name);
			if (!s) {
				std::printf("play: FAILED, missing sheet %s\n", name);
				return 1;
			}
			counts[int(SpriteSheet::SCENE_0) + slot] = s->count;
		}
	}
	const int start_stage = ((scene_id == 0) ? 0 : (((scene_id + 1) / 2) * STAGES_PER_SCENE));
	const Route start_route = (
		(scene_id == 0) ? Route::NONE : ((scene_id % 2) ? Route::MAKAI : Route::JIGOKU)
	);
	int failures = 0;
	int most_drawn = 0;
	for (uint32_t seed = 1; seed <= 6; seed++) {
		Progress progress;
		progress.rank = Rank(rank);
		progress.stage = start_stage;
		progress.route = start_route;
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
		// Sariel starts over after every continue, which takes the bot long on
		// Lunatic. The seeds from 5 on only press random buttons.
		const long frames_max = ((seed < 5) ? 1200000 : 400000);
		while ((world.phase != Phase::FINISHED) && (frames < frames_max)) {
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
			stage_frames[world.progress.stage - start_stage]++;
			frames++;
			const char *what = problem(world);
			what = (what ? what : problem(art->draw, counts));
			if (what) {
				std::printf("play: FAILED, impossible %s (orb=%d,%d vx=%d stage=%d seed=%u)\n",
					what, world.orb.left, world.orb.top, world.orb.velocity_x,
					world.progress.stage, seed);
				return 1;
			}
		}
		const bool finished = (world.phase == Phase::FINISHED);
		// Nobody can expect random buttons to defeat the boss.
		failures += (!finished && !random_keys);
		std::printf(
			"scene %d, rank %d, seed %u: %s, score %d, %d hits, %d continues, seconds:",
			scene_id, rank, seed, (finished ? "done" : "not finished"), world.progress.score,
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
