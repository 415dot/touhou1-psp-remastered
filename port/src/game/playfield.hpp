#pragma once

// Position of the playfield on the original's 640x400 screen. Game logic uses
// the original's screen coordinates, so its numbers can be compared directly.
constexpr int PLAYFIELD_LEFT = 0;
constexpr int PLAYFIELD_TOP = 64;
constexpr int PLAYFIELD_W = 640;
constexpr int PLAYFIELD_H = 336;
constexpr int PLAYFIELD_RIGHT = (PLAYFIELD_LEFT + PLAYFIELD_W);
constexpr int PLAYFIELD_BOTTOM = (PLAYFIELD_TOP + PLAYFIELD_H);
constexpr int PLAYFIELD_CENTER_X = (PLAYFIELD_LEFT + (PLAYFIELD_W / 2));
