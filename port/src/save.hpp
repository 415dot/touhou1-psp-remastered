#pragma once

#include <cstdint>

#include "game/world.hpp"

// High scores, settings and the stage to resume, kept in one small file on the
// Memory Stick.
namespace save {

constexpr int RANKS = 4; // Easy, Normal, Hard, Lunatic
constexpr int SCORES = 5;
constexpr int VOLUME_MAX = 10;

struct Score {
	int32_t score; // 0 is an empty line
	uint16_t year;
	uint8_t month, day;
	uint8_t continues;
	uint8_t cleared; // the stage below
	uint8_t stage; // the last one, from 0
	uint8_t route; // Route cast to uint8_t
};

enum class EffectLevel : uint8_t { AUTOMATIC, FULL, REDUCED };

struct Settings {
	uint8_t music_volume = VOLUME_MAX;
	uint8_t sound_volume = VOLUME_MAX;
	EffectLevel effects = EffectLevel::AUTOMATIC;
	uint8_t shake = 1;
	uint8_t speed_shown = 0;
	uint8_t rank = 1;
	uint8_t resumable = 0; // whether there is a stage to resume
	uint8_t padding = 0;
};

struct Data {
	Settings settings;
	Score scores[RANKS][SCORES] = {}; // best first
	Progress resume; // at the beginning of the stage
};

// Returns false and leaves the defaults if there is no good file.
bool load(Data &data, const char *path);

// The old file stays until the new one is complete.
bool store(const Data &data, const char *path);

// Returns the new score's place from 0, or -1 if it is too low.
int add(Data &data, int rank, const Score &score);

}
