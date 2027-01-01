#pragma once

#include <cstdint>

#include "../assets/fonts.hpp"
#include "data_file.hpp"
#include "game/draw_list.hpp"

// Drawing for the HUD and the menus, in the PSP's own 480x272 pixels. Colours
// are 0xAABBGGRR. Call between sceGuStart() and sceGuFinish().
namespace paint {

constexpr uint32_t WHITE = 0xFFF4FAFF;
constexpr uint32_t YELLOW = 0xFF50F0FF;
constexpr uint32_t DIM = 0xFFDCB4CC;
constexpr uint32_t FADED = 0xFFAC80A8; // lines that are not chosen
constexpr uint32_t VEIL = 0xB4180410; // over the game, behind text

enum class Align { LEFT, CENTER, RIGHT };
enum class Icon { LIFE, LIFE_GONE, BOMB, BOMB_GONE };

void rect(int x, int y, int w, int h, uint32_t color);

int width(const Font &font, const char *text);

// [y] is the top of the capital letters.
void text(
	const Font &font, int x, int y, uint32_t color, const char *text,
	Align align = Align::LEFT, int length = 1000
);
// With a dark edge, for busy backgrounds.
void outlined(
	const Font &font, int x, int y, uint32_t color, const char *text,
	Align align = Align::LEFT, int length = 1000
);
// All digits are equally wide, so that changing numbers don't tremble. [right]
// is where the number ends.
void number(
	const Font &font, int right, int y, uint32_t color, long value
);

void icon(Icon icon, int x, int y);

// The console's buttons. As in Japanese games, Circle confirms and Cross goes
// back.
enum class Button { CROSS, CIRCLE, DPAD, L, R, START, TRIANGLE };
struct Hint {
	Button button;
	const char *label; // nullptr if the next button belongs to the same label
};
// Returns the width. [y] is the top of the capital letters.
int hints(int x, int y, const Hint *hints, int count, Align align = Align::LEFT);

void effect(
	EffectPicture picture, float x, float y, float size, uint32_t color, bool light
);

// The patterned cloth at the top of the screen.
void bar();

// One of the game's full-screen pictures, at [scale] times its size.
// [palette] replaces the picture's 16 colours. It has to be aligned to 16 bytes, and
// written back from the data cache.
void picture(
	const data_file::Picture &picture, float x, float y, float scale,
	const uint32_t *palette = nullptr
);

// One 320x200 quarter (0..3) of a 640x400 ending picture, scaled.
void picture_quarter(
	const data_file::Picture &picture, int quarter, float x, float y, float scale
);

}
