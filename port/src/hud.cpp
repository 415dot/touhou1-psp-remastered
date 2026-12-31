#include "hud.hpp"

#include <cstdio>

#include <pspgu.h>

#include "layout.hpp"
#include "paint.hpp"

using paint::Align;
using paint::Button;
using paint::Icon;

namespace {

constexpr int CENTER = (layout::SCREEN_W / 2);
constexpr uint32_t LABEL_COLOR = 0xFF80DCFF;
constexpr uint32_t ALARM_COLOR = 0xFF5060FF;
constexpr uint32_t CREAM = 0xFFE0F4FF;

int screen_x(int x) {
	return int(x * layout::SCALE);
}
int screen_y(int y) {
	return (int((y - PLAYFIELD_TOP) * layout::SCALE) + layout::BAR_H);
}

uint32_t faded(uint32_t color, int alpha) {
	const int limited = ((alpha < 0) ? 0 : ((alpha > 255) ? 255 : alpha));
	return ((color & 0xFFFFFF) | (uint32_t(limited) << 24));
}

void menu(int y, const char *const *items, int count, int selection) {
	for (int i = 0; i < count; i++) {
		paint::outlined(
			FONT_MEDIUM, CENTER, (y + (i * 24)),
			((i == selection) ? paint::WHITE : paint::FADED), items[i],
			Align::CENTER
		);
	}
}

void veil() {
	paint::rect(
		0, layout::BAR_H, layout::SCREEN_W, int(layout::VIEW_H), paint::VEIL
	);
}

void icons(int x, int step, int count, int max, Icon full, Icon empty) {
	for (int i = 0; i < max; i++) {
		paint::icon(((i < count) ? full : empty), (x + (i * step)), 1);
	}
}

// A number above the place where the points were made.
void points(int x, int y, uint32_t color, const char *text) {
	const int half = (paint::width(FONT_SMALL, text) / 2);
	const int left = (half + 2);
	const int right = (layout::SCREEN_W - half - 2);
	x = ((x < left) ? left : ((x > right) ? right : x));
	y = ((y < (layout::BAR_H + 4)) ? (layout::BAR_H + 4) : y);
	paint::outlined(FONT_SMALL, x, y, color, text, Align::CENTER);
}

void draw_points(const World &world, const StageArt &art) {
	char text[24];
	for (int i = 0; i < world.card_count; i++) {
		const Card &card = world.cards[i];
		if (
			(card.state != Card::State::FLIPPING) || !card.score ||
			(card.frame < Card::SCORE_FIRST_FRAME)
		) {
			continue;
		}
		const int rises = (card.frame - Card::SCORE_RISES_FRAME);
		std::snprintf(text, sizeof(text), "%d", card.score);
		points(
			screen_x(card.left + (TILE / 2)),
			(screen_y(card.top + 10) - ((rises > 0) ? rises : 0)), paint::WHITE, text
		);
	}
	if (art.combo_frames && (art.combo >= 2) && (art.combo_card < world.card_count)) {
		const Card &card = world.cards[art.combo_card];
		const int age = (StageArt::COMBO_FRAMES - art.combo_frames);
		std::snprintf(text, sizeof(text), "%d combo", art.combo);
		points(
			screen_x(card.left + (TILE / 2)), (screen_y(card.top) - 9 - (age / 6)),
			faded(paint::YELLOW, (art.combo_frames * 18)), text
		);
	}
	for (const auto &item : world.items) {
		if (item.state != Item::State::COLLECTED) {
			continue;
		}
		const char *words = "Bomb";
		if (item.points) {
			std::snprintf(text, sizeof(text), "%d", int(item.points));
			words = text;
		}
		points(
			screen_x(item.left + (Item::SIZE / 2)), screen_y(item.top - 4),
			faded(paint::YELLOW, (item.frames * 32)), words
		);
	}
}

void draw_stage_name(const World &world, int alpha) {
	if (alpha <= 0) {
		return;
	}
	char stage[24];
	std::snprintf(stage, sizeof(stage), "Stage %d", int(world.progress.stage + 1));
	paint::outlined(
		FONT_LARGE, CENTER, 116, faded(paint::YELLOW, alpha), stage, Align::CENTER
	);
	if (world.is_boss_stage()) {
		const char *name = hud::boss_name(world.scene_id());
		if (name) {
			paint::outlined(
				FONT_MEDIUM, CENTER, 152, faded(paint::WHITE, alpha), name,
				Align::CENTER
			);
		}
	}
}

void draw_bonus(const World &world) {
	constexpr int LEFT = 140;
	constexpr int RIGHT = (layout::SCREEN_W - LEFT);
	constexpr int ROW = 22;
	const Bonus &bonus = world.bonus;
	const struct { const char *label; int value; } rows[] = {
		{ "Time", bonus.time }, { "Combo", bonus.combo },
		{ "Lives and bombs", bonus.resources }, { "Stage", bonus.stage },
	};
	veil();
	paint::outlined(
		FONT_LARGE, CENTER, 44, paint::YELLOW, "Stage Clear", Align::CENTER
	);
	int y = 92;
	for (const auto &row : rows) {
		paint::outlined(FONT_SMALL, LEFT, (y + 2), paint::DIM, row.label);
		paint::number(FONT_MEDIUM, RIGHT, y, paint::WHITE, row.value);
		y += ROW;
	}
	y += 8;
	paint::outlined(FONT_MEDIUM, LEFT, y, paint::YELLOW, "Bonus");
	paint::number(FONT_MEDIUM, RIGHT, y, paint::YELLOW, bonus.total);
	static constexpr paint::Hint NEXT[] = { { Button::CIRCLE, "Next" } };
	paint::hints(CENTER, 236, NEXT, 1, Align::CENTER);
}

// The same thin line for every boss, directly under the bar.
void draw_health(const World &world) {
	constexpr int H = 3;
	const int entrance = (world.boss.entrance_frames ? world.boss.entrance_frames : 1);
	const bool entering = (world.phase == Phase::ENTERING);
	const int full = (entering
		? ((layout::SCREEN_W * world.phase_frame) / entrance)
		: layout::SCREEN_W
	);
	const int hp = ((world.boss.hp > 0) ? world.boss.hp : 0);
	const int max_hp = (world.boss.max_hp ? world.boss.max_hp : 1);
	const int w = ((full * hp) / max_hp);
	paint::rect(0, layout::BAR_H, layout::SCREEN_W, H, 0xB0100418);
	paint::rect(0, layout::BAR_H, w, (H - 1), 0xFF6048FF);
	paint::rect(0, layout::BAR_H, w, 1, 0xFFC8C0FF);
}

}

const char *hud::rank_name(Rank rank) {
	static constexpr const char *NAMES[] = { "Easy", "Normal", "Hard", "Lunatic" };
	return NAMES[int(rank)];
}

uint32_t hud::rank_color(Rank rank) {
	static constexpr uint32_t COLORS[] = {
		0xFF90E8A0, 0xFFF0D890, 0xFF80A8FF, 0xFFE890F0
	};
	return COLORS[int(rank)];
}

const char *hud::route_name(Route route) {
	switch (route) {
	case Route::MAKAI: return "Makai";
	case Route::JIGOKU: return "Jigoku";
	default: return "";
	}
}

const char *hud::boss_name(int scene) {
	static constexpr const char *NAMES[] = {
		"SinGyoku", "YuugenMagan", "Mima", "Elis", "Kikuri", "Sariel", "Konngara"
	};
	return (((scene >= 0) && (scene < 7)) ? NAMES[scene] : nullptr);
}

void hud::draw_bar(const World &world) {
	constexpr int TEXT_Y = 4;
	constexpr int LABEL_Y = 6;
	constexpr int TIME_ALARM = 200;
	const Progress &p = world.progress;
	paint::bar();
	paint::outlined(FONT_SMALL, 8, LABEL_Y, LABEL_COLOR, "Score");
	paint::number(FONT_MEDIUM, 118, TEXT_Y, paint::WHITE, p.score);
	icons(142, 16, p.lives, Progress::LIVES_MAX, Icon::LIFE, Icon::LIFE_GONE);
	icons(248, 13, p.bombs, Progress::BOMBS_MAX, Icon::BOMB, Icon::BOMB_GONE);
	paint::outlined(FONT_SMALL, 330, LABEL_Y, LABEL_COLOR, "Time");
	paint::number(
		FONT_MEDIUM, 406, TEXT_Y,
		((world.timer < TIME_ALARM) ? ALARM_COLOR : CREAM), world.timer
	);
	paint::outlined(FONT_SMALL, 424, LABEL_Y, LABEL_COLOR, "Stage");
	// Already counts the next one after the scene.
	const int stage = (p.stage + (world.phase != Phase::FINISHED));
	paint::number(FONT_MEDIUM, 474, TEXT_Y, paint::WHITE, stage);
	if (world.is_boss_stage() && (world.phase < Phase::BONUS)) {
		draw_health(world);
	}
}

void hud::draw_messages(const World &world, const StageArt &art) {
	sceGuScissor(0, layout::BAR_H, layout::SCREEN_W, layout::SCREEN_H);
	switch (world.phase) {
	case Phase::ENTERING: {
		// Appears and disappears softly.
		const int n = world.phase_frame;
		const int left = (world.dealing_frames() - n);
		if (!world.first_stage || world.is_boss_stage()) {
			draw_stage_name(world, (((n < left) ? n : left) * 14));
		}
		break;
	}
	case Phase::WAITING: {
		static constexpr paint::Hint BEGIN[] = { { Button::CIRCLE, "Begin" } };
		// Darker, or the cards would hide the words.
		paint::rect(
			0, layout::BAR_H, layout::SCREEN_W, int(layout::VIEW_H), 0x80180410
		);
		draw_stage_name(world, (art.frame * 8));
		paint::hints(CENTER, 160, BEGIN, 1, Align::CENTER);
		break;
	}
	case Phase::HARRY_UP: {
		// The original's own spelling.
		const int n = world.phase_frame;
		const int left = (World::HARRY_UP_FRAMES - n);
		paint::outlined(
			FONT_LARGE, CENTER, 122,
			faded(ALARM_COLOR, (((n < left) ? n : left) * 24)), "Harry Up", Align::CENTER
		);
		break;
	}
	case Phase::BONUS:
		draw_bonus(world);
		break;
	default:
		draw_points(world, art);
		break;
	}
	sceGuScissor(0, 0, layout::SCREEN_W, layout::SCREEN_H);
}

void hud::draw_pause(const World &world, int32_t hiscore, int selection) {
	static constexpr const char *ITEMS[PAUSE_ITEMS] = {
		"Continue", "Start again", "Quit to title"
	};
	const Progress &p = world.progress;
	veil();
	paint::outlined(FONT_LARGE, CENTER, 36, paint::YELLOW, "Pause", Align::CENTER);
	paint::outlined(
		FONT_SMALL, CENTER, 72, rank_color(p.rank), rank_name(p.rank), Align::CENTER
	);
	char line[32];
	std::snprintf(line, sizeof(line), "Hi-Score  %d", int(hiscore));
	paint::outlined(FONT_SMALL, CENTER, 90, paint::DIM, line, Align::CENTER);
	menu(118, ITEMS, PAUSE_ITEMS, selection);
	static constexpr paint::Hint MENU[] = {
		{ Button::CIRCLE, "Choose" }, { Button::CROSS, "Continue" }
	};
	static constexpr paint::Hint PLAY[] = {
		{ Button::CIRCLE, "Shoot" }, { Button::CROSS, "Swing" },
		{ Button::DPAD, nullptr }, { Button::CROSS, "Slide" },
		{ Button::TRIANGLE, "Bomb" }
	};
	paint::hints(CENTER, 210, MENU, 2, Align::CENTER);
	paint::hints(CENTER, 240, PLAY, 5, Align::CENTER);
}

void hud::draw_game_over(
	const data_file::Picture &picture, int frames, bool asking,
	int selection
) {
	static constexpr const char *ITEMS[2] = { "Yes", "No" };
	constexpr int FADE_FRAMES = 30;
	// The upper part of the picture is empty, so that is what gets cut off.
	paint::picture(
		picture, 0, (layout::SCREEN_H - (400 * layout::SCALE)), layout::SCALE
	);
	paint::rect(
		0, 0, layout::SCREEN_W, layout::SCREEN_H,
		faded(0, (((FADE_FRAMES - frames) * 255) / FADE_FRAMES))
	);
	paint::outlined(
		FONT_LARGE, CENTER, 26, paint::YELLOW, (asking ? "Continue?" : "Game Over"),
		Align::CENTER
	);
	if (asking) {
		static constexpr paint::Hint MENU[] = { { Button::CIRCLE, "Choose" } };
		menu(66, ITEMS, 2, selection);
		paint::hints(CENTER, 120, MENU, 1, Align::CENTER);
	}
}

void hud::draw_route_select(int selection) {
	static constexpr const char *ITEMS[2] = { "Makai", "Jigoku" };
	static constexpr paint::Hint CHOOSE[] = { { Button::CIRCLE, "Choose" } };
	veil();
	paint::outlined(
		FONT_LARGE, CENTER, 64, paint::YELLOW, "Choose a Route", Align::CENTER
	);
	menu(120, ITEMS, 2, selection);
	paint::hints(CENTER, 236, CHOOSE, 1, Align::CENTER);
}

void hud::draw_speed(float fps, float work_ms) {
	char line[32];
	std::snprintf(
		line, sizeof(line), "%.1f fps  %.1f ms", double(fps), double(work_ms)
	);
	paint::text(FONT_SMALL, (layout::SCREEN_W - 8), 259, paint::DIM, line, Align::RIGHT);
}
