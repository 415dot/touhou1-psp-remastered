#pragma once

#include "game/playfield.hpp"

// Gameplay layout: the original's 640x336 playfield fills the PSP's screen
// width, and the bar uses the space above it.
namespace layout {
constexpr int SCREEN_W = 480;
constexpr int SCREEN_H = 272;
constexpr float SCALE = float(SCREEN_W) / PLAYFIELD_W;
constexpr float VIEW_H = PLAYFIELD_H * SCALE;
constexpr int BAR_H = 20;
}
