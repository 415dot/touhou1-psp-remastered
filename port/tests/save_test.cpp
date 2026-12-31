// Checks that high scores and settings survive, also after an interruption.
#include <cstdio>
#include <cstring>

#include "../src/save.hpp"

static int failures = 0;

static void check(bool ok, const char *what) {
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		failures++;
	}
}

static save::Score score(int32_t value) {
	save::Score result = {};
	result.score = value;
	return result;
}

int main() {
	const char *path = "build/save_test.sav";
	const char *unfinished = "build/save_test.sav.NEW";
	std::remove(path);
	std::remove(unfinished);

	save::Data data;
	check(!save::load(data, path), "no file yet");
	check(save::add(data, 1, score(0)) == -1, "nothing scored");
	check(save::add(data, 1, score(500)) == 0, "first score");
	check(save::add(data, 1, score(900)) == 0, "better score");
	check(save::add(data, 1, score(700)) == 1, "score in between");
	check(save::add(data, 1, score(700)) == 2, "the older one stays in front");
	check(save::add(data, 1, score(100)) == 4, "last place");
	check(save::add(data, 1, score(50)) == -1, "too low");
	check(save::add(data, 1, score(1000)) == 0, "best score");
	check(data.scores[1][4].score == 500, "the last one falls out");
	check(data.scores[0][0].score == 0, "other difficulties are separate");
	check(!data.settings.resumable, "nothing to resume yet");
	data.settings.resumable = 1;
	data.resume.stage = 3;
	data.resume.score = 123456;
	data.resume.score_highest = 234567;
	data.resume.scene_continues[0] = 1;
	data.resume.scene_continues[1] = 2;
	data.resume.lives = 2;
	data.resume.rank = Rank::HARD;
	data.resume.route = Route::JIGOKU;
	data.scores[1][0].route = uint8_t(Route::MAKAI);

	data.settings.music_volume = 3;
	check(save::store(data, path), "stored");
	save::Data loaded;
	check(save::load(loaded, path), "loaded");
	check(!std::memcmp(&loaded, &data, sizeof(data)), "same as before");
	check(loaded.settings.resumable, "still something to resume");
	check(loaded.resume.stage == 3, "the stage to resume");
	check(loaded.resume.score == 123456, "its score");
	check(loaded.resume.score_highest == 234567, "its highest score");
	check(loaded.resume.scene_continues[0] == 1 && loaded.resume.scene_continues[1] == 2, "scene continues");
	check(loaded.resume.rank == Rank::HARD, "its difficulty");
	check(loaded.resume.route == Route::JIGOKU, "its route");
	check(loaded.scores[1][0].route == uint8_t(Route::MAKAI), "score route");
	data.settings.music_volume = 7;
	check(save::store(data, path), "stored again");
	check(save::load(loaded, path), "loaded again");
	check(loaded.settings.music_volume == 7, "new value");

	// A stage that nobody could be in.
	save::Data impossible = data;
	impossible.resume.lives = 100;
	check(save::store(impossible, path), "stored an impossible one");
	check(!save::load(loaded, path), "impossible file");
	impossible = data;
	impossible.resume.route = Route(3);
	check(save::store(impossible, path), "stored invalid route");
	check(!save::load(loaded, path), "invalid route rejected");
	impossible = data;
	impossible.scores[0][0].route = 3;
	check(save::store(impossible, path), "stored invalid score route");
	check(!save::load(loaded, path), "invalid score route rejected");
	check(save::store(data, path), "stored the good one");

	// Power lost between removing the old file and renaming the new one.
	std::rename(path, unfinished);
	loaded = {};
	check(save::load(loaded, path), "found the finished new file");
	check(loaded.scores[1][0].score == 1000, "with its scores");
	std::rename(unfinished, path);

	// Version 1 saves migrate cleanly to Version 2.
	struct ProgressV1 {
		int32_t stage, score, extends, lives, bombs, continue_bombs;
		int32_t pellet_speed, point_value, continues;
		uint32_t frame;
		Rank rank;
		uint8_t padding[3];
	};
	struct DataV1 {
		save::Settings settings;
		save::Score scores[save::RANKS][save::SCORES];
		ProgressV1 resume;
	};
	struct FileV1 {
		char magic[8];
		uint32_t version;
		uint32_t checksum;
		DataV1 data;
	};
	FileV1 v1 = {};
	std::memcpy(v1.magic, "TH01SAVE", 8);
	v1.version = 1;
	v1.data.settings.music_volume = 4;
	v1.data.settings.resumable = 1;
	v1.data.scores[2][0] = score(88000);
	v1.data.resume.stage = 2;
	v1.data.resume.score = 54321;
	v1.data.resume.lives = 3;
	v1.data.resume.bombs = 2;
	v1.data.resume.rank = Rank::HARD;
	const auto *v1_bytes = reinterpret_cast<const uint8_t *>(&v1.data);
	uint32_t sum = 2166136261u;
	for (size_t i = 0; i < sizeof(v1.data); i++) {
		sum = ((sum ^ v1_bytes[i]) * 16777619u);
	}
	v1.checksum = sum;
	FILE *f1 = std::fopen(path, "wb");
	std::fwrite(&v1, 1, sizeof(v1), f1);
	std::fclose(f1);
	loaded = {};
	check(save::load(loaded, path), "v1 save migrates");
	check(loaded.settings.music_volume == 4, "v1 settings kept");
	check(loaded.scores[2][0].score == 88000 && loaded.scores[2][0].route == 0, "v1 score kept");
	check(loaded.resume.stage == 2 && loaded.resume.score == 54321, "v1 resume kept");
	check(loaded.resume.score_highest == 54321, "v1 score_highest initialized");
	check(loaded.resume.route == Route::NONE, "v1 route defaults to none");
	check(loaded.resume.scene_continues[0] == 0, "v1 scene continues zeroed");

	check(save::store(data, path), "re-store v2 before damage test");
	FILE *file = std::fopen(path, "r+b");
	std::fseek(file, 40, SEEK_SET);
	std::fputc(0x55, file);
	std::fclose(file);
	loaded = {};
	check(!save::load(loaded, path), "damaged file");
	check(loaded.settings.music_volume == 10, "defaults after damage");

	std::remove(path);
	std::printf("save: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
