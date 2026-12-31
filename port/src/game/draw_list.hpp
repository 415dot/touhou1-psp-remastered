#pragma once

#include <cstdint>

// The sheets of sprites in TH01.DAT that a stage is drawn with. The first six
// stay in memory; SCENE_0..SCENE_7 belong to whichever scene is loaded.
enum class SpriteSheet : uint8_t {
	STAGE, PLAYER, PLAYER_48X48, PLAYER_48X32, BOMB_SIGNS, MISSILES,
	SCENE_0, SCENE_1, SCENE_2, SCENE_3, SCENE_4, SCENE_5, SCENE_6, SCENE_7,
	COUNT
};

// What to draw on top of the background, in order. Coordinates are the
// original's screen coordinates.
struct DrawCommand {
	enum Kind : uint8_t {
		SPRITE,     // sheet, value: number in the sheet, rgba is multiplied with it
		SILHOUETTE, // the same, but everything has the colour of rgba
		VEIL,       // rgba, covers the whole playfield
		LIGHT,      // value: EffectPicture, rgba, angle; adds to what is below
		TINT,       // the same, but covers what is below
	};
	Kind kind;
	SpriteSheet sheet;
	uint8_t value;
	uint8_t quarter; // of the sprite: 1 to 4, or 0 for all of it
	// In subpixels. Sprites: of the top left corner, the others: of the center.
	int16_t x, y;
	// LIGHT and TINT, in subpixels. A sprite only uses the width: FULL_WIDTH or
	// less, around its middle.
	int16_t w, h;
	// Subpixels that this moved since the previous frame. Lets the screen show
	// the places in between.
	int16_t dx = 0, dy = 0;
	uint32_t rgba = 0; // 0xAABBGGRR
	uint16_t angle = 0; // 65536 is a full turn
};

// The port's own pictures for effects, see tools/art/make_assets.py.
enum EffectPicture : uint8_t {
	EFFECT_GLOW, EFFECT_RING, EFFECT_DISC, EFFECT_STAR, EFFECT_STREAK,
	EFFECT_CIRCLE, EFFECT_YINYANG,
	EFFECT_BAND, EFFECT_BAND_EDGES, // the lower right quarter of a ring
	EFFECT_COGWHEEL, EFFECT_BLADES, EFFECT_CRYSTALS, EFFECT_STARS, // behind bosses
	EFFECT_MOON, EFFECT_EYE,
	EFFECT_LINE, // pieces of it join without a gap
	EFFECT_PICTURES
};

constexpr uint32_t rgba(uint32_t rgb, int alpha) {
	return (
		(uint32_t((alpha < 0) ? 0 : ((alpha > 255) ? 255 : alpha)) << 24) |
		((rgb & 0xFF) << 16) | (rgb & 0xFF00) | (rgb >> 16)
	);
}

class DrawList {
public:
	static constexpr int CAPACITY = 2048;
	static constexpr int FULL_WIDTH = 256;

	const DrawCommand *begin() const { return commands; }
	const DrawCommand *end() const { return (commands + count_); }
	int count() const { return count_; }
	void clear() {
		count_ = 0;
		still();
	}

	// How far the things that are added next moved, in subpixels. Jumps are
	// not shown as movement.
	void moving(int dx, int dy) {
		constexpr int JUMP = (24 * 16);
		const bool jumps = (
			(dx < -JUMP) || (dx > JUMP) || (dy < -JUMP) || (dy > JUMP)
		);
		dx_ = (jumps ? 0 : dx);
		dy_ = (jumps ? 0 : dy);
	}
	void still() { dx_ = dy_ = 0; }

	void sprite(
		SpriteSheet sheet, int x, int y, int number, int alpha = 255, int quarter = 0,
		int width = FULL_WIDTH
	) {
		add_sprite(
			DrawCommand::SPRITE, sheet, x, y, number, rgba(0xFFFFFF, alpha), quarter,
			width
		);
	}
	void silhouette(SpriteSheet sheet, int x, int y, int number, uint32_t rgba) {
		add_sprite(DrawCommand::SILHOUETTE, sheet, x, y, number, rgba, 0, FULL_WIDTH);
	}
	void veil(uint32_t rgba) {
		if (rgba >> 24) {
			add({ DrawCommand::VEIL, {}, 0, 0, 0, 0, 0, 0, 0, 0, rgba, 0 });
		}
	}
	// These take the center and the size in pixels.
	void light(
		EffectPicture picture, float x, float y, float w, float h, uint32_t rgba,
		int angle = 0
	) {
		add_effect(DrawCommand::LIGHT, picture, x, y, w, h, rgba, angle);
	}
	void tint(
		EffectPicture picture, float x, float y, float w, float h, uint32_t rgba,
		int angle = 0
	) {
		add_effect(DrawCommand::TINT, picture, x, y, w, h, rgba, angle);
	}

private:
	void add(DrawCommand command) {
		if (count_ < CAPACITY) {
			command.dx = dx_;
			command.dy = dy_;
			commands[count_++] = command;
		}
	}
	void add_sprite(
		DrawCommand::Kind kind, SpriteSheet sheet, int x, int y, int number,
		uint32_t rgba, int quarter, int width
	) {
		if (rgba >> 24) {
			add({
				kind, sheet, uint8_t(number), uint8_t(quarter), int16_t(x * 16),
				int16_t(y * 16), int16_t(width), 0, 0, 0, rgba, 0
			});
		}
	}
	void add_effect(
		DrawCommand::Kind kind, EffectPicture picture, float x, float y, float w,
		float h, uint32_t rgba, int angle
	) {
		constexpr float LIMIT = 2000;
		if (
			!(rgba >> 24) || (w < 1) || (h < 1) || (w > LIMIT) || (h > LIMIT) ||
			(x < -LIMIT) || (x > LIMIT) || (y < -LIMIT) || (y > LIMIT)
		) {
			return;
		}
		add({
			kind, {}, picture, 0, int16_t(x * 16), int16_t(y * 16), int16_t(w * 16),
			int16_t(h * 16), 0, 0, rgba, uint16_t(angle)
		});
	}

	DrawCommand commands[CAPACITY];
	int count_ = 0;
	int16_t dx_ = 0;
	int16_t dy_ = 0;
};
