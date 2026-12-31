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
	data.resume.lives = 2;
	data.resume.rank = Rank::HARD;

	data.settings.music_volume = 3;
	check(save::store(data, path), "stored");
	save::Data loaded;
	check(save::load(loaded, path), "loaded");
	check(!std::memcmp(&loaded, &data, sizeof(data)), "same as before");
	check(loaded.settings.resumable, "still something to resume");
	check(loaded.resume.stage == 3, "the stage to resume");
	check(loaded.resume.score == 123456, "its score");
	check(loaded.resume.rank == Rank::HARD, "its difficulty");
	data.settings.music_volume = 7;
	check(save::store(data, path), "stored again");
	check(save::load(loaded, path), "loaded again");
	check(loaded.settings.music_volume == 7, "new value");

	// A stage that nobody could be in.
	save::Data impossible = data;
	impossible.resume.lives = 100;
	check(save::store(impossible, path), "stored an impossible one");
	check(!save::load(loaded, path), "impossible file");
	check(save::store(data, path), "stored the good one");

	// Power lost between removing the old file and renaming the new one.
	std::rename(path, unfinished);
	loaded = {};
	check(save::load(loaded, path), "found the finished new file");
	check(loaded.scores[1][0].score == 1000, "with its scores");
	std::rename(unfinished, path);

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
