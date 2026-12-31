#include "save.hpp"

#include <cstdio>
#include <cstring>

namespace {

constexpr uint32_t VERSION = 2;
constexpr uint32_t VERSION_V1 = 1;
constexpr char MAGIC[] = "TH01SAVE";
constexpr int MAGIC_BYTES = 8;

struct ProgressV1 {
	int32_t stage;
	int32_t score;
	int32_t extends;
	int32_t lives;
	int32_t bombs;
	int32_t continue_bombs;
	int32_t pellet_speed;
	int32_t point_value;
	int32_t continues;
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
	char magic[MAGIC_BYTES];
	uint32_t version;
	uint32_t checksum;
	DataV1 data;
};

struct File {
	char magic[MAGIC_BYTES];
	uint32_t version;
	uint32_t checksum;
	save::Data data;
};
static_assert(sizeof(save::Score) == 12);
static_assert(sizeof(ProgressV1) == 44);
static_assert(sizeof(FileV1) == (16 + 8 + (4 * 5 * 12) + 44));
static_assert(sizeof(Progress) == 64);
static_assert(sizeof(File) == (16 + 8 + (4 * 5 * 12) + 64));

template <class T> uint32_t checksum_of(const T &data) {
	const auto *bytes = reinterpret_cast<const uint8_t *>(&data);
	uint32_t sum = 2166136261u;
	for (size_t i = 0; i < sizeof(data); i++) {
		sum = ((sum ^ bytes[i]) * 16777619u);
	}
	return sum;
}

bool valid(const save::Data &data) {
	const save::Settings &s = data.settings;
	const Progress &p = data.resume;
	if (
		(s.music_volume > save::VOLUME_MAX) || (s.sound_volume > save::VOLUME_MAX) ||
		(s.effects > save::EffectLevel::REDUCED) || (s.shake > 1) ||
		(s.speed_shown > 1) || (s.rank >= save::RANKS) || (s.resumable > 1) ||
		(p.stage < 0) || (p.stage > 20) || (p.lives < 0) ||
		(p.lives > Progress::LIVES_MAX) || (p.bombs < 0) ||
		(p.bombs > Progress::BOMBS_MAX) || (int(p.rank) >= save::RANKS) ||
		(p.route > Route::JIGOKU)
	) {
		return false;
	}
	for (int r = 0; r < save::RANKS; r++) {
		for (int i = 0; i < save::SCORES; i++) {
			if (data.scores[r][i].route > uint8_t(Route::JIGOKU)) {
				return false;
			}
		}
	}
	return true;
}

save::Data migrate_v1(const DataV1 &old) {
	save::Data out;
	out.settings = old.settings;
	std::memcpy(out.scores, old.scores, sizeof(out.scores));
	for (int r = 0; r < save::RANKS; r++) {
		for (int i = 0; i < save::SCORES; i++) {
			out.scores[r][i].route = uint8_t(Route::NONE);
		}
	}
	out.resume = {};
	out.resume.stage = old.resume.stage;
	out.resume.score = old.resume.score;
	out.resume.score_highest = old.resume.score;
	out.resume.extends = old.resume.extends;
	out.resume.lives = old.resume.lives;
	out.resume.bombs = old.resume.bombs;
	out.resume.continue_bombs = old.resume.continue_bombs;
	out.resume.pellet_speed = old.resume.pellet_speed;
	out.resume.point_value = old.resume.point_value;
	out.resume.continues = old.resume.continues;
	out.resume.frame = old.resume.frame;
	out.resume.rank = old.resume.rank;
	out.resume.route = Route::NONE;
	return out;
}

bool read(save::Data &data, const char *path) {
	FILE *file = std::fopen(path, "rb");
	if (!file) {
		return false;
	}
	std::fseek(file, 0, SEEK_END);
	const long size = std::ftell(file);
	std::fseek(file, 0, SEEK_SET);
	if (size == long(sizeof(File))) {
		File content;
		const bool complete = (std::fread(&content, 1, sizeof(content), file) == sizeof(content));
		std::fclose(file);
		if (
			!complete || std::memcmp(content.magic, MAGIC, MAGIC_BYTES) ||
			(content.version != VERSION) ||
			(content.checksum != checksum_of(content.data)) || !valid(content.data)
		) {
			return false;
		}
		data = content.data;
		return true;
	}
	if (size == long(sizeof(FileV1))) {
		FileV1 old;
		const bool complete = (std::fread(&old, 1, sizeof(old), file) == sizeof(old));
		std::fclose(file);
		if (
			!complete || std::memcmp(old.magic, MAGIC, MAGIC_BYTES) ||
			(old.version != VERSION_V1) || (old.checksum != checksum_of(old.data))
		) {
			return false;
		}
		const save::Data migrated = migrate_v1(old.data);
		if (!valid(migrated)) {
			return false;
		}
		data = migrated;
		return true;
	}
	std::fclose(file);
	return false;
}

// Where a new file is written before it takes the old one's place.
bool new_path(char (&buffer)[256], const char *path) {
	const int length = std::snprintf(buffer, sizeof(buffer), "%s.NEW", path);
	return ((length > 0) && (length < int(sizeof(buffer))));
}

}

bool save::load(Data &data, const char *path) {
	char unfinished[256];
	// Power may have been lost between removing the old file and renaming.
	return (
		read(data, path) || (new_path(unfinished, path) && read(data, unfinished))
	);
}

bool save::store(const Data &data, const char *path) {
	char unfinished[256];
	if (!new_path(unfinished, path)) {
		return false;
	}
	File content;
	std::memcpy(content.magic, MAGIC, MAGIC_BYTES);
	content.version = VERSION;
	content.data = data;
	content.checksum = checksum_of(content.data);
	FILE *file = std::fopen(unfinished, "wb");
	if (!file) {
		return false;
	}
	const bool written = (std::fwrite(&content, 1, sizeof(content), file) == sizeof(content));
	if ((std::fclose(file) != 0) || !written) {
		return false;
	}
	std::remove(path);
	return (std::rename(unfinished, path) == 0);
}

int save::add(Data &data, int rank, const Score &score) {
	if (score.score <= 0) {
		return -1;
	}
	Score (&list)[SCORES] = data.scores[rank];
	int place = 0;
	while ((place < SCORES) && (list[place].score >= score.score)) {
		place++;
	}
	if (place == SCORES) {
		return -1;
	}
	for (int i = (SCORES - 1); i > place; i--) {
		list[i] = list[i - 1];
	}
	list[place] = score;
	return place;
}
