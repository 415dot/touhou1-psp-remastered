#include "input.hpp"

#include <pspctrl.h>

#include "game/world.hpp"

#ifdef SCRIPTED_INPUT
// Test build: plays fixed button presses instead of reading the console.
uint32_t input_read() {
	struct Step {
		unsigned int until_call;
		uint32_t buttons;
	};
	static constexpr Step STEPS[] = {
#if SCRIPTED_INPUT == 2
		// Looks at every page first, then plays on Hard.
		{ 180, 0 }, { 185, PSP_CTRL_DOWN }, { 200, 0 }, { 205, PSP_CTRL_CIRCLE },
		{ 380, 0 }, { 385, PSP_CTRL_CROSS }, { 400, 0 }, { 405, PSP_CTRL_DOWN },
		{ 420, 0 }, { 425, PSP_CTRL_CIRCLE }, { 600, 0 }, { 605, PSP_CTRL_CROSS },
		{ 620, 0 }, { 625, PSP_CTRL_UP }, { 640, 0 }, { 645, PSP_CTRL_UP },
		{ 660, 0 }, { 665, PSP_CTRL_CIRCLE }, { 680, 0 }, { 685, PSP_CTRL_DOWN },
		{ 860, 0 }, { 865, PSP_CTRL_CIRCLE }, // starts
		{ 1160, 0 }, { 1165, PSP_CTRL_CIRCLE }, // begins
		{ 1240, 0 }, { 1245, PSP_CTRL_START }, // pauses
		{ 1420, 0 }, { 1425, PSP_CTRL_CIRCLE }, // goes on
		{ 2100, 0 }, { 2105, PSP_CTRL_CIRCLE }, // asks to continue
		{ 2220, 0 }, { 2225, PSP_CTRL_CIRCLE }, // continues, and falls again
		{ 2880, 0 }, { 2885, PSP_CTRL_CIRCLE }, // asks to continue
		{ 2940, 0 }, { 2945, PSP_CTRL_DOWN }, { 2960, 0 }, { 2965, PSP_CTRL_CIRCLE },
		{ 3140, 0 }, { 3145, PSP_CTRL_CROSS }, // from the high scores to the title
#elif defined(START_STAGE)
		// Start, then Normal, then advance from boss-defeated screen to High scores.
		{ 120, 0 }, { 125, PSP_CTRL_CIRCLE }, { 180, 0 }, { 185, PSP_CTRL_CIRCLE },
		{ 7000, 0 }, { 7005, PSP_CTRL_CIRCLE },
		{ 8500, 0 }, { 8505, PSP_CTRL_CIRCLE },
#else
		// Start, then the difficulty.
		{ 120, 0 }, { 125, PSP_CTRL_CIRCLE }, { 180, 0 }, { 185, PSP_CTRL_CIRCLE },
		// Choose route on Route Select, then continue from placeholder to High scores.
		{ 9600, 0 }, { 9605, PSP_CTRL_CIRCLE },
		{ 9720, 0 }, { 9725, PSP_CTRL_CIRCLE },
#endif
		{ 0xFFFFFFFF, 0 }, // the test build plays on its own from here
	};
	static unsigned int calls = 0;
	calls++;
	for (const auto &step : STEPS) {
		if (calls <= step.until_call) {
			return step.buttons;
		}
	}
	return 0;
}
#else
uint32_t input_read() {
	constexpr int DEADZONE = 48;
	SceCtrlData pad = {};
	sceCtrlPeekBufferPositive(&pad, 1);
	uint32_t buttons = pad.Buttons;
	const int x = (pad.Lx - 128);
	const int y = (pad.Ly - 128);
	if (x < -DEADZONE) buttons |= PSP_CTRL_LEFT;
	if (x > +DEADZONE) buttons |= PSP_CTRL_RIGHT;
	if (y < -DEADZONE) buttons |= PSP_CTRL_UP;
	if (y > +DEADZONE) buttons |= PSP_CTRL_DOWN;
	return buttons;
}
#endif

uint8_t input_keys(uint32_t buttons) {
	return (
		((buttons & PSP_CTRL_LEFT) ? KEY_LEFT : 0) |
		((buttons & PSP_CTRL_RIGHT) ? KEY_RIGHT : 0) |
		((buttons & PSP_CTRL_CIRCLE) ? KEY_SHOT : 0) |
		((buttons & PSP_CTRL_CROSS) ? KEY_STRIKE : 0) |
		((buttons & PSP_CTRL_TRIANGLE) ? KEY_BOMB : 0)
	);
}
