#pragma once

#include <cstdint>

#include "world.hpp"

// Extracted verbatim from the player's FUUIN.EXE by tools/converter/th01convert/ending.py.
struct EndingText {
	static constexpr int FIELD = 32;
	static constexpr int GROUPS = 3;
	static constexpr int LEVELS = 6;

	char verdict_titles[GROUPS][LEVELS][FIELD];
	char bad_line1[FIELD];
	char bad_line2_jigoku[FIELD];
	char bad_line2_makai[FIELD];
	char good_line1[FIELD];
	char good_line2_jigoku[FIELD];
	char good_line2_makai[FIELD];
	char slide_titles[4][FIELD];
	char slide_boss_5[FIELD];
	char slide_boss_10_makai[FIELD];
	char slide_boss_10_jigoku[FIELD];
	char slide_boss_15_makai[FIELD];
	char slide_boss_15_jigoku[FIELD];
	char slide_boss_20_makai[FIELD];
	char slide_boss_20_jigoku[FIELD];
	char thankyou[FIELD];
	char scene_names[7][FIELD]; // Shrine, Gate, Wayside Shrine, Vina Ruins, Cesspool, Fallen Temple, Quiet Temple
	char total_makai[FIELD];
	char total_jigoku[FIELD];
};
static_assert(sizeof(EndingText) == (45 * 32));

// Exact verdict scoring from FUUIN.EXE (end/end.cpp).
inline int verdict_skill(const Progress &progress, int starting_extra_lives = Progress::LIVES_START) {
	int skill = 0;

	if (progress.score >= 2500000) skill += 10;
	else if (progress.score >= 2000000) skill += 8;
	else if (progress.score >= 1500000) skill += 6;
	else if (progress.score >= 1000000) skill += 4;
	else if (progress.score >= 500000) skill += 2;

	if (progress.score_highest >= 3000000) skill += 10;
	else if (progress.score_highest >= 2600000) skill += 8;
	else if (progress.score_highest >= 2200000) skill += 6;
	else if (progress.score_highest >= 1800000) skill += 4;
	else if (progress.score_highest >= 1400000) skill += 2;

	const int cont = progress.continues;
	if (cont <= 0) skill += 30;
	else if (cont <= 2) skill += 10;
	else if (cont <= 4) skill += 8;
	else if (cont <= 6) skill += 6;
	else if (cont <= 8) skill += 4;
	else if (cont <= 10) skill += 2;
	else if (cont <= 12) {}
	else if (cont <= 14) skill -= 2;
	else if (cont <= 16) skill -= 4;
	else if (cont <= 18) skill -= 6;
	else if (cont <= 20) skill -= 8;
	else skill -= 10;

	switch (progress.rank) {
	case Rank::LUNATIC: skill += 50; break;
	case Rank::HARD:    skill += 30; break;
	case Rank::NORMAL:  skill += 10; break;
	case Rank::EASY:    skill -= 10; break;
	}

	if (progress.route == Route::JIGOKU) {
		skill += 5;
	}

	if (starting_extra_lives == 4) skill -= 10;
	else if (starting_extra_lives == 3) skill -= 5;
	else if (starting_extra_lives == 1) skill += 5;
	else if (starting_extra_lives == 0) skill += 10;

	return skill;
}

inline int verdict_level(int skill) {
	if (skill >= 80) return 5;
	if (skill >= 60) return 4;
	if (skill >= 40) return 3;
	if (skill >= 20) return 2;
	if (skill >= 0) return 1;
	return 0;
}

// Progress stores cumulative continues at the end of each scene; returns the
// per-scene count for slot 0..3.
inline int scene_continues_delta(const Progress &progress, int slot) {
	if ((slot < 0) || (slot >= Progress::SCENES_IN_RUN)) {
		return 0;
	}
	const int cur = progress.scene_continues[slot];
	const int prev = ((slot > 0) ? progress.scene_continues[slot - 1] : 0);
	return ((cur >= prev) ? (cur - prev) : 0);
}
