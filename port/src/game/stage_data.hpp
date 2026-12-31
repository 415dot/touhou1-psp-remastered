#pragma once

#include <cstdint>

constexpr int TILE = 32; // width and height in pixels
constexpr int TILES_X = 20;
constexpr int TILES_Y = 10;
constexpr int TILES = (TILES_X * TILES_Y);
constexpr int STAGES_PER_SCENE = 5; // the last one belongs to the boss

enum class ObstacleType : uint8_t {
	NONE = 0,
	BUMPER = 1,
	TURRET_SLOW = 2, // one for each of the TURRET_GROUPS
	TURRET_QUICK = 8,
	PORTAL = 17,
	BAR_TOP = 18,
	BAR_BOTTOM = 19,
	BAR_LEFT = 20,
	BAR_RIGHT = 21,
};
constexpr int TURRET_GROUPS = 6;

struct StageTiles {
	uint8_t flips[TILES]; // how often the card must be flipped, 0: no card
	uint8_t obstacles[TILES]; // ObstacleType
};

struct SceneData {
	StageTiles stages[STAGES_PER_SCENE];
};
static_assert(sizeof(SceneData) == 2000);
