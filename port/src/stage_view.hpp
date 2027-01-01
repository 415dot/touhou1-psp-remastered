#pragma once

#include "data_file.hpp"
#include "game/draw_list.hpp"

// Draws a stage below the bar, at 75% of the original's size.
class StageView {
public:
	// Loads the resident sheets that stay in memory.
	bool init();

	// Uses the background, colours and sprite sheets of the stages or of the boss
	// for [scene], which must already be loaded. Returns false if any are missing.
	bool set_scene(int scene, bool boss);

	// Switches only the background picture and palette within the loaded scene group.
	bool set_picture(const char *name);

	// Changes the background's last colour, which no sprite uses, until the next
	// set_scene() or set_picture().
	void set_last_color(uint32_t color);

	// Drops pointers to the current scene's background and sprite sheets before
	// another group is loaded into the shared buffer.
	void clear_scene();

	// Call between sceGuStart() and sceGuFinish(). [passed] is how much of the
	// time until the next frame of the game has passed, from 0 to 1. Things are
	// shown between their previous and their current place. The picture is moved by
	// [shake_x] and [shake_y] pixels.
	void draw(const DrawList &list, float passed, float shake_x, float shake_y) const;

private:
	const data_file::Sheet *sheets[int(SpriteSheet::COUNT)] = {};
	const data_file::Picture *background = nullptr;
};
