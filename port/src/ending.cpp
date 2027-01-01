#include "ending.hpp"

#include <cstdio>
#include <cstring>
#include <initializer_list>

#include <pspctrl.h>
#include <pspgu.h>

#include "hud.hpp"
#include "layout.hpp"
#include "paint.hpp"

using paint::Align;
using paint::Button;

namespace {

constexpr float SCALE = 0.75f;
constexpr int PIC_W = 240; // 320 * 0.75
constexpr int PIC_H = 150; // 200 * 0.75
constexpr int PIC_X = ((layout::SCREEN_W - PIC_W) / 2); // 120
constexpr int PIC_Y = 34;
constexpr int CAP1_Y = 200;
constexpr int CAP2_Y = 222;
constexpr int FINAL_FRAMES = 300; // with the finished text
constexpr int TYPE_FRAMES = 3; // for each letter
// The verdict: a line every 30 frames after the picture, then the title.
constexpr int VERDICT_FADE = 160;
constexpr int VERDICT_LINE = 30;
constexpr int VERDICT_TITLE = (VERDICT_FADE + (10 * VERDICT_LINE));
constexpr int VERDICT_DONE = (VERDICT_TITLE + 50 + 100);

enum PicSlot {
	PIC_ED1A = 0,
	PIC_ED1B,
	PIC_ED1C,
	PIC_ED1D,
	PIC_ED1E,
	PIC_ED2A,
	PIC_ED3A,
	PIC_ED3B,
	PIC_ENDB,
	PIC_ENDM_A,
	PIC_ED4A,
	PIC_ED5A,
	PIC_ED5B,
	PIC_ED5C,
};

enum CapId {
	CAP_NONE = -1,
	CAP_BAD_1 = 0,
	CAP_BAD_2_JIGOKU,
	CAP_BAD_2_MAKAI,
	CAP_GOOD_1,
	CAP_GOOD_2_JIGOKU,
	CAP_GOOD_2_MAKAI,
	CAP_SLIDE_T5,
	CAP_SLIDE_T10,
	CAP_SLIDE_T15,
	CAP_SLIDE_T20,
	CAP_SLIDE_B5,
	CAP_SLIDE_B10_JIGOKU,
	CAP_SLIDE_B15_JIGOKU,
	CAP_SLIDE_B20_JIGOKU,
	CAP_SLIDE_B10_MAKAI,
	CAP_SLIDE_B15_MAKAI,
	CAP_SLIDE_B20_MAKAI,
};

uint32_t with_alpha(uint32_t rgb, int alpha) {
	const int a = ((alpha < 0) ? 0 : ((alpha > 255) ? 255 : alpha));
	return ((rgb & 0x00FFFFFF) | (uint32_t(a) << 24));
}

}

bool Ending::init(Route route) {
	route_ = route;
	for (auto &p : pics) {
		p = nullptr;
	}
	bool ok = true;
	const auto load = [&](int slot, const char *name) {
		pics[slot] = data_file::picture(name);
		ok = (ok && (pics[slot] != nullptr));
	};
	load(PIC_ED1A, "ed1a");
	load(PIC_ED1B, "ed1b");
	load(PIC_ED1C, "ed1c");
	load(PIC_ED1D, "ed1d");
	load(PIC_ED1E, "ed1e");
	load(PIC_ED2A, "ed2a");
	load(PIC_ED3A, "ed3a");
	load(PIC_ENDM_A, "endm_a");
	if (route == Route::MAKAI) {
		load(PIC_ED4A, "ed4a");
		load(PIC_ED5A, "ed5a");
		load(PIC_ED5B, "ed5b");
		load(PIC_ED5C, "ed5c");
		load(PIC_ENDB, "endb_a");
	} else {
		load(PIC_ED3B, "ed3b");
		load(PIC_ENDB, "endb_b");
	}
	text = data_file::ending_text();
	return (ok && (text != nullptr));
}

void Ending::push(StepKind kind, int a0, int a1) {
	if (step_count < MAX_STEPS) {
		steps[step_count++] = { kind, int16_t(a0), int16_t(a1) };
	}
}

// All durations are the original's, in frames of its 56.4 per second. Its fades have
// 20 steps, so a fade with the speed 6 takes 120 frames. Flicker became one soft flash.
void Ending::build_common_opening() {
	step_count = 0;

	push(StepKind::PIC, PIC_ED1A, 0);
	push(StepKind::FADE_IN, 120, 0);
	push(StepKind::HOLD, 100);
	push(StepKind::FADE_OUT, 100, 1);
	push(StepKind::HOLD, 100);

	// Closing barn door. The soft start is part of the first picture's 13 frames.
	push(StepKind::PIC, PIC_ED1A, 1);
	push(StepKind::FADE_IN, 10, 1);
	push(StepKind::HOLD, 3);
	push(StepKind::PIC, PIC_ED1A, 2);
	push(StepKind::HOLD, 13);
	push(StepKind::PIC, PIC_ED1A, 3);
	push(StepKind::HOLD, 50);

	// Seal.
	push(StepKind::PIC, PIC_ED1B, 0);
	push(StepKind::HOLD, 10);
	push(StepKind::PIC, PIC_ED1B, 1);
	push(StepKind::HOLD, 10);
	push(StepKind::PIC, PIC_ED1B, 2);
	push(StepKind::HOLD, 100);
	push(StepKind::FADE_OUT, 120, 0);

	// Reimu sweeping.
	push(StepKind::PIC, PIC_ED1C, 0);
	push(StepKind::FLIP, 1, 20);
	push(StepKind::FADE_IN, 12, 0);
	push(StepKind::HOLD, ((6 * 40) - 12));
	push(StepKind::PIC, PIC_ED1C, 0);
	push(StepKind::HOLD, 40);
	push(StepKind::PIC, PIC_ED1C, 2);
	push(StepKind::HOLD, 40);

	// Reimu looking at the orb and blinking.
	push(StepKind::PIC, PIC_ED1D, 3);
	push(StepKind::HOLD, 70);
	push(StepKind::PIC, PIC_ED1D, 0);
	push(StepKind::HOLD, 40);
	for (const int open_frames : { 44, 64, 4 }) {
		push(StepKind::PIC, PIC_ED1D, 1);
		push(StepKind::HOLD, 8);
		push(StepKind::PIC, PIC_ED1D, 2);
		push(StepKind::HOLD, 8);
		push(StepKind::PIC, PIC_ED1D, 0);
		push(StepKind::HOLD, open_frames);
	}
	push(StepKind::PIC, PIC_ED1D, 3);
	push(StepKind::HOLD, 60);
	push(StepKind::PIC, PIC_ED1D, 0);
	push(StepKind::HOLD, 20);

	// Orb hovering and sparkling into white.
	push(StepKind::PIC, PIC_ED1E, 0);
	push(StepKind::HOLD, 64);
	push(StepKind::SPARKLE, 240);
}

// For both routes: Reimu and the orb, out of white and into white again.
void Ending::build_good_opening() {
	push(StepKind::PIC, PIC_ED3A, 0);
	push(StepKind::FLIP, 1, 8);
	push(StepKind::FADE_IN, 320, 1);
	push(StepKind::HOLD, 160);
	push(StepKind::FADE_OUT, 80, 1);
}

void Ending::build_jigoku(bool good) {
	build_common_opening();

	if (!good) {
		// Bad ending 2 (Jigoku): the orb crashes twice. Shaking, then one soft
		// flash for each.
		push(StepKind::PIC, PIC_ED2A, 0);
		push(StepKind::FADE_IN, 100, 1);
		push(StepKind::HOLD, 120);
		push(StepKind::PIC, PIC_ED2A, 1);
		push(StepKind::PULSE, 65, 0);
		push(StepKind::PULSE, 34, 1);
		push(StepKind::PIC, PIC_ED2A, 1);
		push(StepKind::PULSE, 33, 0);
		push(StepKind::PULSE, 66, 1);
		push(StepKind::PIC, PIC_ED2A, 1);
		push(StepKind::HOLD, 50);
		push(StepKind::PIC, PIC_ED2A, 3);
		push(StepKind::HOLD, 100);
		push(StepKind::CAPTION, CAP_BAD_1, CAP_BAD_2_JIGOKU);
		push(StepKind::HOLD, FINAL_FRAMES);
		push(StepKind::FADE_OUT, 200, 0);
		return;
	}

	// Good ending 2 (Jigoku).
	build_good_opening();
	push(StepKind::PIC, PIC_ED3B, 0);
	push(StepKind::FADE_IN, 80, 1);
	push(StepKind::HOLD, 250);
	push(StepKind::PIC, PIC_ED3B, 1);
	push(StepKind::HOLD, 200);
	push(StepKind::PIC, PIC_ED3B, 2);
	push(StepKind::HOLD, 150);
	push(StepKind::PIC, PIC_ED3B, 3);
	push(StepKind::HOLD, 150);
	push(StepKind::CAPTION, CAP_GOOD_1, CAP_GOOD_2_JIGOKU);
	push(StepKind::HOLD, FINAL_FRAMES);
	push(StepKind::FADE_OUT, 200, 0);

	static constexpr int SLIDE_CAPS[4][2] = {
		{ CAP_SLIDE_T5, CAP_SLIDE_B5 },
		{ CAP_SLIDE_T10, CAP_SLIDE_B10_JIGOKU },
		{ CAP_SLIDE_T15, CAP_SLIDE_B15_JIGOKU },
		{ CAP_SLIDE_T20, CAP_SLIDE_B20_JIGOKU },
	};
	build_slideshow(SLIDE_CAPS);
}

void Ending::build_makai(bool good) {
	build_common_opening();

	if (!good) {
		// Bad ending 1 (Makai): orb drop into ED4A.
		push(StepKind::PIC, PIC_ED2A, 0);
		push(StepKind::FADE_IN, 100, 1);
		push(StepKind::HOLD, 120);
		push(StepKind::PIC, PIC_ED4A, 0);
		push(StepKind::FLIP, 1, 4);
		push(StepKind::HOLD, 120);
		push(StepKind::FADE_OUT, 120, 1);
		push(StepKind::PIC, PIC_ED4A, 2);
		push(StepKind::FADE_IN, 100, 1);
		push(StepKind::HOLD, 200);
		push(StepKind::PIC, PIC_ED4A, 3);
		push(StepKind::HOLD, 100);
		push(StepKind::CAPTION, CAP_BAD_1, CAP_BAD_2_MAKAI);
		push(StepKind::HOLD, FINAL_FRAMES);
		push(StepKind::FADE_OUT, 200, 0);
		return;
	}

	// Good ending 1 (Makai).
	build_good_opening();
	push(StepKind::PIC, PIC_ED5A, 0);
	push(StepKind::FADE_IN, 80, 1);
	push(StepKind::HOLD, 300);
	push(StepKind::PIC, PIC_ED5A, 1);
	push(StepKind::FLIP, 2, 8);
	push(StepKind::HOLD, 240);

	push(StepKind::PIC, PIC_ED5B, 0);
	push(StepKind::HOLD, 150);
	for (int i = 1; i < 4; i++) {
		push(StepKind::PIC, PIC_ED5B, i);
		push(StepKind::HOLD, 100);
	}

	push(StepKind::PIC, PIC_ED5C, 0);
	push(StepKind::HOLD, 100);
	push(StepKind::PIC, PIC_ED5C, 1);
	push(StepKind::HOLD, 150);
	push(StepKind::PIC, PIC_ED5C, 2);
	push(StepKind::HOLD, 150);
	push(StepKind::CAPTION, CAP_GOOD_1, CAP_GOOD_2_MAKAI);
	push(StepKind::HOLD, FINAL_FRAMES);
	push(StepKind::FADE_OUT, 200, 0);

	static constexpr int SLIDE_CAPS[4][2] = {
		{ CAP_SLIDE_T5, CAP_SLIDE_B5 },
		{ CAP_SLIDE_T10, CAP_SLIDE_B10_MAKAI },
		{ CAP_SLIDE_T15, CAP_SLIDE_B15_MAKAI },
		{ CAP_SLIDE_T20, CAP_SLIDE_B20_MAKAI },
	};
	build_slideshow(SLIDE_CAPS);
}

// The bosses, after a good ending only. Switches the music to ST1.
void Ending::build_slideshow(const int (&captions)[4][2]) {
	for (int i = 0; i < 4; i++) {
		push(StepKind::CLEAR_TEXT);
		push(StepKind::PIC, PIC_ENDB, i);
		// The first one appears at once in the original. Its soft start is part of
		// the 50 frames before the text.
		push(StepKind::FADE_IN, (i ? 100 : 24), 0);
		push(StepKind::HOLD, (i ? 50 : 26));
		push(StepKind::CAPTION, captions[i][0], captions[i][1]);
		push(StepKind::HOLD, 150);
		push(StepKind::FADE_OUT, ((i < 3) ? 100 : 200), 0);
	}
}

void Ending::start(const Progress &progress, uint32_t seed) {
	progress_ = progress;
	good_ = (progress.continues == 0);
	const int skill = verdict_skill(progress);
	verdict_level_ = verdict_level(skill);
	verdict_group_ = int(seed % EndingText::GROUPS);

	phase_ = Phase::CUTSCENE;
	step_at = 0;
	step_frame = 0;
	cur_pic = PIC_ED1A;
	cur_quarter = 0;
	cap1 = cap2 = CAP_NONE;
	cap_chars = 0;
	flip_frames = 0;
	shake_y = 0;
	fade_alpha = 255;
	fade_white = false;
	fade_start = 255;
	fade_target = 0;
	fade_len = 1;
	clear_music_sent = false;
	verdict_frame = 0;

	if (route_ == Route::MAKAI) {
		build_makai(good_);
	} else {
		build_jigoku(good_);
	}
	begin_step();
}

const char *Ending::caption_line(int id) const {
	if (!text) {
		return "";
	}
	switch (id) {
	case CAP_BAD_1:            return text->bad_line1;
	case CAP_BAD_2_JIGOKU:     return text->bad_line2_jigoku;
	case CAP_BAD_2_MAKAI:      return text->bad_line2_makai;
	case CAP_GOOD_1:           return text->good_line1;
	case CAP_GOOD_2_JIGOKU:    return text->good_line2_jigoku;
	case CAP_GOOD_2_MAKAI:     return text->good_line2_makai;
	case CAP_SLIDE_T5:         return text->slide_titles[0];
	case CAP_SLIDE_T10:        return text->slide_titles[1];
	case CAP_SLIDE_T15:        return text->slide_titles[2];
	case CAP_SLIDE_T20:        return text->slide_titles[3];
	case CAP_SLIDE_B5:         return text->slide_boss_5;
	case CAP_SLIDE_B10_JIGOKU: return text->slide_boss_10_jigoku;
	case CAP_SLIDE_B15_JIGOKU: return text->slide_boss_15_jigoku;
	case CAP_SLIDE_B20_JIGOKU: return text->slide_boss_20_jigoku;
	case CAP_SLIDE_B10_MAKAI:  return text->slide_boss_10_makai;
	case CAP_SLIDE_B15_MAKAI:  return text->slide_boss_15_makai;
	case CAP_SLIDE_B20_MAKAI:  return text->slide_boss_20_makai;
	default:                   return "";
	}
}

void Ending::begin_step() {
	step_frame = 0;
	shake_y = 0;
	while (step_at < step_count) {
		const Step &s = steps[step_at];
		switch (s.kind) {
		case StepKind::PIC:
			cur_pic = s.arg0;
			cur_quarter = s.arg1;
			flip_frames = 0;
			if ((cur_pic == PIC_ENDB) && (phase_ == Phase::CUTSCENE)) {
				phase_ = Phase::SLIDESHOW;
			}
			step_at++;
			continue;
		case StepKind::FLIP:
			flip_from = cur_quarter;
			flip_to = s.arg0;
			flip_frames = s.arg1;
			flip_frame = 0;
			step_at++;
			continue;
		case StepKind::CLEAR_TEXT:
			cap1 = cap2 = CAP_NONE;
			cap_chars = 0;
			step_at++;
			continue;
		case StepKind::CAPTION:
			cap1 = s.arg0;
			cap2 = s.arg1;
			cap_chars = 0;
			return;
		case StepKind::FADE_IN:
			fade_white = (s.arg1 != 0);
			fade_start = 255;
			fade_target = 0;
			fade_len = ((s.arg0 > 0) ? s.arg0 : 1);
			fade_alpha = 255;
			return;
		case StepKind::FADE_OUT:
			fade_white = (s.arg1 != 0);
			fade_start = 0;
			fade_target = 255;
			fade_len = ((s.arg0 > 0) ? s.arg0 : 1);
			fade_alpha = 0;
			return;
		case StepKind::SPARKLE:
			fade_white = true;
			fade_alpha = 0;
			cur_quarter = 1;
			return;
		case StepKind::HOLD:
		case StepKind::PULSE:
			return;
		}
	}
}

Ending::Action Ending::update(uint32_t buttons, uint32_t pressed, int frames) {
	const bool fast = ((buttons & PSP_CTRL_CIRCLE) != 0);
	const int ticks = (frames * (fast ? 4 : 1));

	if (phase_ != Phase::VERDICT) {
		Action action = Action::NONE;
		for (int t = 0; t < ticks; t++) {
			if (step_at >= step_count) {
				phase_ = Phase::VERDICT;
				verdict_frame = 0;
				fade_white = false;
				fade_alpha = 255;
				cap1 = cap2 = CAP_NONE;
				shake_y = 0;
				if (!clear_music_sent) {
					clear_music_sent = true;
					action = Action::PLAY_CLEAR_MUSIC;
				}
				break;
			}
			const Step &s = steps[step_at];
			step_frame++;
			if (flip_frames) {
				flip_frame++;
				cur_quarter = (((flip_frame / flip_frames) & 1) ? flip_to : flip_from);
			}
			switch (s.kind) {
			case StepKind::FADE_IN:
			case StepKind::FADE_OUT:
				if (step_frame >= fade_len) {
					fade_alpha = fade_target;
					step_at++;
					begin_step();
				} else {
					fade_alpha = (
						fade_start + (((fade_target - fade_start) * step_frame) / fade_len)
					);
				}
				break;
			case StepKind::HOLD:
				if (step_frame >= s.arg0) {
					step_at++;
					begin_step();
				}
				break;
			case StepKind::SPARKLE:
				cur_quarter = (1 + ((step_frame / 8) & 1));
				fade_alpha = ((255 * step_frame) / s.arg0);
				if (step_frame >= s.arg0) {
					step_at++;
					begin_step();
				}
				break;
			case StepKind::PULSE: {
				shake_y = ((step_frame & 4) ? -5 : 0);
				if (s.arg1) {
					cur_quarter = ((step_frame > (s.arg0 / 2)) ? 2 : 1);
				}
				const int peak = ((step_frame < 12) ? (step_frame * 15) : (180 - ((step_frame - 12) * 8)));
				fade_white = true;
				fade_alpha = ((peak > 0) ? ((peak > 180) ? 180 : peak) : 0);
				if (step_frame >= s.arg0) {
					shake_y = 0;
					fade_alpha = 0;
					step_at++;
					begin_step();
				}
				break;
			}
			case StepKind::CAPTION: {
				const int len1 = int(std::strlen(caption_line(cap1)));
				const int len2 = int(std::strlen(caption_line(cap2)));
				const int total = (len1 + len2);
				cap_chars = (step_frame / TYPE_FRAMES);
				if (cap_chars >= total) {
					cap_chars = total;
					step_at++;
					begin_step();
				}
				break;
			}
			default:
				step_at++;
				begin_step();
				break;
			}
			if ((phase_ == Phase::SLIDESHOW) && !clear_music_sent) {
				clear_music_sent = true;
				action = Action::PLAY_CLEAR_MUSIC;
			}
		}
		return action;
	}

	verdict_frame += ticks;
	if (verdict_frame <= VERDICT_FADE) {
		fade_white = false;
		fade_alpha = (((VERDICT_FADE - verdict_frame) * 255) / VERDICT_FADE);
	} else {
		fade_alpha = 0;
	}
	if ((verdict_frame >= VERDICT_DONE) && (pressed & PSP_CTRL_CIRCLE)) {
		return Action::DONE;
	}
	return Action::NONE;
}

void Ending::draw_cutscene() const {
	paint::picture_quarter(*pics[cur_pic], cur_quarter, PIC_X, (PIC_Y + shake_y), SCALE);
	if (cap1 >= 0) {
		const char *l1 = caption_line(cap1);
		const int len1 = int(std::strlen(l1));
		const int n1 = ((cap_chars < len1) ? cap_chars : len1);
		if (n1 > 0) {
			paint::outlined(
				FONT_MEDIUM, (layout::SCREEN_W / 2), CAP1_Y, paint::YELLOW, l1,
				Align::CENTER, n1
			);
		}
		const int n2 = (cap_chars - len1);
		if ((cap2 >= 0) && (n2 > 0)) {
			paint::outlined(
				FONT_SMALL, (layout::SCREEN_W / 2), CAP2_Y, paint::WHITE,
				caption_line(cap2), Align::CENTER, n2
			);
		}
	}
}

void Ending::draw_verdict() const {
	// ENDM_A.GRP is 640x400 -> 480x300; trim 14 lines top and bottom.
	paint::picture(*pics[PIC_ENDM_A], 0, -14, SCALE);
	paint::rect(0, 0, layout::SCREEN_W, layout::SCREEN_H, 0x9A100414);

	const auto shown = [&](int start) {
		if (verdict_frame <= start) {
			return 0;
		}
		const int a = ((verdict_frame - start) * 16);
		return ((a > 255) ? 255 : a);
	};

	// Reimu stands on the left of ENDM_A.GRP, so keep all verdict text in the right column.
	constexpr int LEFT = 206;
	constexpr int RIGHT = 448;
	constexpr int MID = ((LEFT + RIGHT) / 2);
	if (const int a = shown(VERDICT_FADE)) {
		paint::outlined(
			FONT_LARGE, MID, 14, with_alpha(paint::YELLOW, a),
			(route_ == Route::JIGOKU) ? "Hell Route Clear" : "Makai Route Clear",
			Align::CENTER
		);
	}
	if (const int a = shown(VERDICT_FADE + (1 * VERDICT_LINE))) {
		paint::outlined(FONT_SMALL, LEFT, 54, with_alpha(paint::DIM, a), "Rank");
		paint::outlined(
			FONT_SMALL, RIGHT, 54, with_alpha(hud::rank_color(progress_.rank), a),
			hud::rank_name(progress_.rank), Align::RIGHT
		);
	}
	if (const int a = shown(VERDICT_FADE + (2 * VERDICT_LINE))) {
		paint::outlined(FONT_SMALL, LEFT, 72, with_alpha(paint::DIM, a), "Hi Score");
		paint::number(
			FONT_SMALL, RIGHT, 72, with_alpha(paint::WHITE, a), progress_.score_highest
		);
	}
	if (const int a = shown(VERDICT_FADE + (3 * VERDICT_LINE))) {
		paint::outlined(FONT_SMALL, LEFT, 90, with_alpha(paint::DIM, a), "Score");
		paint::number(
			FONT_SMALL, RIGHT, 90, with_alpha(paint::WHITE, a), progress_.score
		);
	}
	if (const int a = shown(VERDICT_FADE + (4 * VERDICT_LINE))) {
		paint::outlined(
			FONT_SMALL, MID, 112, with_alpha(paint::YELLOW, a),
			"Continues Used", Align::CENTER
		);
	}
	static constexpr int JIGOKU_NAMES[4] = { 0, 2, 4, 6 };
	static constexpr int MAKAI_NAMES[4] = { 0, 1, 3, 5 };
	const int *names = ((route_ == Route::MAKAI) ? MAKAI_NAMES : JIGOKU_NAMES);
	static constexpr const char *RANGES[4] = { " (1-5)", " (6-10)", " (11-15)", " (16-20)" };
	for (int i = 0; i < 4; i++) {
		if (const int a = shown(VERDICT_FADE + ((5 + i) * VERDICT_LINE))) {
			char label[48];
			std::snprintf(label, sizeof(label), "%s%s", text->scene_names[names[i]], RANGES[i]);
			const int y = (130 + (i * 16));
			paint::outlined(FONT_SMALL, LEFT, y, with_alpha(paint::WHITE, a), label);
			paint::number(
				FONT_SMALL, RIGHT, y, with_alpha(paint::WHITE, a),
				scene_continues_delta(progress_, i)
			);
		}
	}
	if (const int a = shown(VERDICT_FADE + (9 * VERDICT_LINE))) {
		const char *total_label = ((route_ == Route::MAKAI) ? text->total_makai : text->total_jigoku);
		paint::outlined(FONT_SMALL, LEFT, 198, with_alpha(paint::DIM, a), total_label);
		paint::number(
			FONT_SMALL, RIGHT, 198, with_alpha(paint::YELLOW, a), progress_.continues
		);
	}
	if (const int a = shown(VERDICT_TITLE)) {
		paint::outlined(
			FONT_SMALL, MID, 218, with_alpha(paint::DIM, a),
			text->thankyou, Align::CENTER
		);
	}
	if (const int a = shown(VERDICT_TITLE + 50)) {
		paint::outlined(
			FONT_MEDIUM, MID, 234, with_alpha(paint::YELLOW, a),
			text->verdict_titles[verdict_group_][verdict_level_], Align::CENTER
		);
	}
	if (verdict_frame >= VERDICT_DONE) {
		static constexpr paint::Hint DONE[] = { { Button::CIRCLE, "High scores" } };
		paint::hints(LEFT, 252, DONE, 1, Align::LEFT);
	}
}

void Ending::draw_fade() const {
	if (fade_alpha <= 0) {
		return;
	}
	const uint32_t rgb = (fade_white ? 0x00FFFFFF : 0x00000000);
	paint::rect(0, 0, layout::SCREEN_W, layout::SCREEN_H, with_alpha(rgb, fade_alpha));
}

void Ending::draw(bool paused, int pause_selection) const {
	sceGuClearColor(0xFF000000);
	sceGuClear(GU_COLOR_BUFFER_BIT);
	if (phase_ == Phase::VERDICT) {
		draw_verdict();
	} else {
		draw_cutscene();
	}
	draw_fade();
	if (paused) {
		paint::rect(0, 0, layout::SCREEN_W, layout::SCREEN_H, paint::VEIL);
		static constexpr const char *ITEMS[2] = { "Resume", "Skip ending" };
		for (int i = 0; i < 2; i++) {
			paint::outlined(
				FONT_MEDIUM, (layout::SCREEN_W / 2), (118 + (i * 26)),
				((i == pause_selection) ? paint::WHITE : paint::FADED),
				ITEMS[i], Align::CENTER
			);
		}
		static constexpr paint::Hint PAUSE_HINTS[] = {
			{ Button::CIRCLE, "Select" }, { Button::CROSS, "Resume" }
		};
		paint::hints((layout::SCREEN_W / 2), 240, PAUSE_HINTS, 2, Align::CENTER);
	}
}
