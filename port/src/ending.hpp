#pragma once

#include <cstdint>

#include "data_file.hpp"
#include "game/ending_text.hpp"
#include "game/world.hpp"

// Plays Touhou 1's Jigoku or Makai ending, boss slideshow, and assessment
// verdict screen. All images/text come from the loaded ending group.
class Ending {
public:
	enum class Action : uint8_t { NONE, PLAY_CLEAR_MUSIC, DONE };

	// Expects GROUP_ENDING_JIGOKU or GROUP_ENDING_MAKAI to already be loaded.
	bool init(Route route);
	void start(const Progress &progress, uint32_t seed);
	// Returns an action when music should change or the ending finishes.
	// [frames] of the original have passed, which can be none.
	Action update(uint32_t buttons, uint32_t pressed, int frames);
	void draw(bool paused, int pause_selection) const;

	bool is_verdict() const { return (phase_ == Phase::VERDICT); }

private:
	enum class Phase : uint8_t { CUTSCENE, SLIDESHOW, VERDICT };
	enum class StepKind : uint8_t {
		PIC,        // arg0 = picture slot, arg1 = quarter (0..3)
		FLIP,       // arg0 = quarter that takes turns with the last, arg1 = frames for each
		CLEAR_TEXT,
		CAPTION,    // arg0 = line1 id, arg1 = line2 id
		FADE_IN,    // arg0 = frames, arg1 = 1 white / 0 black
		FADE_OUT,   // arg0 = frames, arg1 = 1 white / 0 black
		HOLD,       // arg0 = frames
		SPARKLE,    // arg0 = frames: quarters 1 and 2 take turns while all turns white
		PULSE,      // arg0 = frames, arg1 = 1 boom (quarter 2) / 0 shake
	};
	struct Step {
		StepKind kind;
		int16_t arg0;
		int16_t arg1;
	};

	static constexpr int PIC_COUNT = 14;
	static constexpr int MAX_STEPS = 320;

	void push(StepKind kind, int a0 = 0, int a1 = 0);
	void build_common_opening();
	void build_good_opening();
	void build_slideshow(const int (&captions)[4][2]);
	void build_jigoku(bool good);
	void build_makai(bool good);
	void begin_step();
	const char *caption_line(int id) const;
	void draw_cutscene() const;
	void draw_verdict() const;
	void draw_fade() const;

	const data_file::Picture *pics[PIC_COUNT] = {};
	const EndingText *text = nullptr;
	Route route_ = Route::JIGOKU;
	Progress progress_;
	bool good_ = false;
	int verdict_group_ = 0;
	int verdict_level_ = 0;

	Phase phase_ = Phase::CUTSCENE;
	Step steps[MAX_STEPS] = {};
	int step_count = 0;
	int step_at = 0;
	int step_frame = 0;

	int cur_pic = 0;
	int cur_quarter = 0;
	int flip_from = 0;
	int flip_to = 0;
	int flip_frames = 0; // 0 while nothing takes turns
	int flip_frame = 0;
	int cap1 = -1;
	int cap2 = -1;
	int cap_chars = 0;
	int shake_y = 0;

	int fade_alpha = 255;
	bool fade_white = false;
	int fade_start = 255;
	int fade_target = 0;
	int fade_len = 1;

	bool clear_music_sent = false;
	int verdict_frame = 0;
};
