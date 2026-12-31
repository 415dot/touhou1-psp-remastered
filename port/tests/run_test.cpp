// Plays one route from Stage 1 to the ending with the player's own data, if it
// was converted already. Everything is carried from scene to scene.
#include <cstdio>
#include <cstdlib>

#include "../src/data_file.hpp"
#include "../src/game/world.hpp"
#include "bot.hpp"

int main(int argc, char **argv) {
	if ((argc < 3) || (data_file::load(argv[1]) != data_file::Status::OK)) {
		std::printf("run: skipped, no converted game\n");
		return 0;
	}
	const Route route = Route(std::atoi(argv[2]));
	Progress progress;
	int scenes = 0;
	for (;;) {
		const int number = scene_of(progress);
		const SceneData *scene = (data_file::load_group(data_file::scene_group(number))
			? data_file::scene(number)
			: nullptr
		);
		if (!scene) {
			std::printf("run: FAILED, no scene %d\n", number);
			return 1;
		}
		World world(*scene, progress, (7 + scenes));
		long frames = 0;
		while ((world.phase != Phase::FINISHED) && (frames < 400000)) {
			uint8_t keys = 0;
			if (world.phase == Phase::GAME_OVER) {
				world.continue_game();
			} else if (world.phase == Phase::PLAYING) {
				keys = bot(world);
			} else if (world.phase != Phase::HIT) {
				keys = (((frames % 8) == 0) ? KEY_SHOT : 0);
			}
			world.step(keys);
			frames++;
		}
		scenes++;
		if (
			(world.phase != Phase::FINISHED) ||
			(world.progress.stage != (scenes * STAGES_PER_SCENE)) ||
			(world.progress.continues < progress.continues)
		) {
			std::printf("run: FAILED in scene %d, stage %d\n", number, world.progress.stage);
			return 1;
		}
		progress = world.progress;
		const AfterScene next = after_scene(progress);
		if (next == AfterScene::ENDING) {
			break;
		} else if (next == AfterScene::ROUTE_CHOICE) {
			progress.route = route;
		}
	}
	const bool ok = (scenes == Progress::SCENES_IN_RUN);
	std::printf(
		"run: %s, route %d, %d scenes, score %d, %d continues\n",
		(ok ? "ok" : "FAILED"), int(route), scenes, progress.score, progress.continues
	);
	return !ok;
}
