#pragma once

#include "draw_list.hpp"
#include "effects.hpp"
#include "world.hpp"

// Decides how a stage looks: turns the world into a list of things to draw, and
// adds the effects that the original doesn't have. Never changes the game.
class StageArt {
public:
	DrawList draw;
	Effects effects;
	float shake = 0; // of the screen, in the original's pixels

	// The last card in a row of flipped ones, for the number next to it.
	static constexpr int COMBO_FRAMES = 45;
	int combo_card = -1;
	int combo = 0;
	int combo_frames = 0; // left

	int frame = 0; // since the scene began

	// Call this for a new world, then after every frame of the game.
	void start(const World &world);
	void update(const World &world);

private:
	void remember(const World &world);
	void add_events(const World &world);
	void draw_cards(const World &world);
	void draw_obstacles(const World &world);
	void draw_boss(const World &world);
	void draw_items(const World &world);
	void draw_shots(const World &world);
	void draw_player(const World &world);
	void draw_orb(const World &world);
	void draw_pellets(const World &world);
	void draw_bomb_signs(const World &world);

	// Of the previous frame.
	Phase phase = Phase::ENTERING;
	Card::State cards[TILES] = {};
	Item::State items[14] = {};
	int item_tops[14] = {};
	struct { bool shown; int32_t left, top; } pellets[World::PELLETS] = {};
	int pellets_moved[World::PELLETS][2] = {};
	int stage = 0;
	int boss_hp = 0;
	bool boss_rising = false;
	bool bomb_active = false;
};
