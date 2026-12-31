#pragma once

#include "data_file.hpp"
#include "game/stage_art.hpp"
#include "game/world.hpp"

// The bar at the top, and messages on top of the game.
namespace hud {

// These have to be called between sceGuStart() and sceGuFinish().
void draw_bar(const World &world);
void draw_messages(const World &world, const StageArt &art);
void draw_pause(const World &world, int32_t hiscore, int selection);
void draw_game_over(
	const data_file::Picture &picture, int frames, bool asking, int selection
);
void draw_route_select(int selection);
void draw_speed(float fps, float work_ms);

constexpr int PAUSE_ITEMS = 3;

const char *rank_name(Rank rank);
uint32_t rank_color(Rank rank);
const char *route_name(Route route);
const char *boss_name(int scene);

}
