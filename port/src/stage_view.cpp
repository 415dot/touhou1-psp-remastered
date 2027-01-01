#include "stage_view.hpp"

#include <cstdio>

#include <pspgu.h>
#include <pspkernel.h>

#include "assets.hpp"
#include "game/maths.hpp"
#include "game/stage_art.hpp"
#include "layout.hpp"
#include "paint.hpp"

namespace {

constexpr int TRANSPARENT = 15;

struct Vertex {
	float u, v;
	unsigned int color;
	float x, y, z;
};
constexpr int VERTEX_FORMAT = (
	GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D
);

// Sprites share the 16 colours of the background. The see-through one has to be
// black: it is mixed with its neighbours when a sprite is scaled, and colours are
// added to what is below in proportion to how solid they are.
struct __attribute__((aligned(64))) HardwarePalette {
	uint32_t colors[16];
};
HardwarePalette sprite_palette;
HardwarePalette solid_palette; // for silhouettes
HardwarePalette background_palette;

// Where things are on the screen, and how far they are from their next place.
struct Place {
	float rest, shake_x, shake_y;

	float x(int subpixels, int moved) const {
		return (
			(((subpixels - (moved * rest)) / SUBPIXELS) * layout::SCALE) + shake_x
		);
	}
	float y(int subpixels, int moved) const {
		const float line = (((subpixels - (moved * rest)) / SUBPIXELS) - PLAYFIELD_TOP);
		return ((line * layout::SCALE) + layout::BAR_H + shake_y);
	}
};

Vertex *vertices(int count) {
	return static_cast<Vertex *>(sceGuGetMemory(count * sizeof(Vertex)));
}

// The colour's parts, as strong as it is solid.
unsigned int in_proportion(uint32_t color) {
	const unsigned int alpha = (color >> 24);
	const auto part = [&](int shift) {
		return ((((color >> shift) & 0xFF) * alpha / 255) << shift);
	};
	return ((alpha << 24) | part(16) | part(8) | part(0));
}

void draw_sprites(
	const data_file::Sheet &sheet, const DrawCommand *command, int count,
	const Place &place
) {
	// The sprites touch each other in their sheet. Staying half a pixel away from
	// the edge keeps the neighbour out when scaling.
	constexpr float INSET = 0.5f;
	constexpr float SCREEN_INSET = (INSET * layout::SCALE);
	auto *v = vertices(count * 2);
	for (int i = 0; i < count; i++) {
		const DrawCommand &c = command[i];
		float w = sheet.cell_w;
		float h = sheet.cell_h;
		float u = ((c.value % sheet.columns) * w);
		float t = ((c.value / sheet.columns) * h);
		if (c.quarter) {
			w /= 2;
			h /= 2;
			u += (((c.quarter - 1) & 1) * w);
			t += (((c.quarter - 1) >> 1) * h);
		}
		const float width = (w * layout::SCALE * (float(c.w) / DrawList::FULL_WIDTH));
		const float x = (place.x(c.x, c.dx) + (((w * layout::SCALE) - width) / 2));
		const float y = place.y(c.y, c.dy);
		const unsigned int color = in_proportion(c.rgba);
		v[(i * 2) + 0] = {
			(u + INSET), (t + INSET), color, (x + SCREEN_INSET), (y + SCREEN_INSET), 0
		};
		v[(i * 2) + 1] = {
			(u + w - INSET), (t + h - INSET), color,
			(x + width - SCREEN_INSET),
			(y + (h * layout::SCALE) - SCREEN_INSET), 0
		};
	}
	const bool solid = (command->kind == DrawCommand::SILHOUETTE);
	sceGuBlendFunc(GU_ADD, GU_FIX, GU_ONE_MINUS_SRC_ALPHA, 0xFFFFFF, 0);
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((16 / 8), (solid ? solid_palette : sprite_palette).colors);
	sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
	const int rows = ((sheet.count + sheet.columns - 1) / sheet.columns);
	const int texture_h = (((rows * sheet.cell_h) > 256) ? 512 : 256);
	sceGuTexImage(
		0, data_file::SHEET_W, texture_h, data_file::SHEET_W, sheet.pixels()
	);
	sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
	sceGuTexFilter(GU_LINEAR, GU_LINEAR);
	sceGuDrawArray(GU_SPRITES, VERTEX_FORMAT, (count * 2), nullptr, v);
}

void draw_effects(const DrawCommand *command, int count, const Place &place) {
	auto *v = vertices(count * 6);
	auto *at = v;
	for (int i = 0; i < count; i++) {
		const DrawCommand &c = command[i];
		const assets::Rect &r = assets::EFFECT_RECTS[c.value];
		const float x = place.x(c.x, c.dx);
		const float y = place.y(c.y, c.dy);
		const float half_w = (c.w * (layout::SCALE / (2 * SUBPIXELS)));
		const float half_h = (c.h * (layout::SCALE / (2 * SUBPIXELS)));
		float cos = 1;
		float sin = 0;
		if (c.angle) {
			const float angle = (c.angle * (6.2831853f / 65536));
			cos = __builtin_cosf(angle);
			sin = __builtin_sinf(angle);
		}
		Vertex corners[4];
		for (int corner = 0; corner < 4; corner++) {
			const bool right = (corner & 1);
			const bool bottom = (corner & 2);
			const float dx = (right ? half_w : -half_w);
			const float dy = (bottom ? half_h : -half_h);
			corners[corner] = {
				float(r.u + (right ? r.w : 0)), float(r.v + (bottom ? r.h : 0)), c.rgba,
				(x + (dx * cos) - (dy * sin)), (y + (dx * sin) + (dy * cos)), 0
			};
		}
		at[0] = corners[0];
		at[1] = corners[1];
		at[2] = corners[2];
		at[3] = corners[2];
		at[4] = corners[1];
		at[5] = corners[3];
		at += 6;
	}
	if (command->kind == DrawCommand::LIGHT) {
		sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFF);
	} else {
		sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
	}
	assets::use_effects();
	sceGuDrawArray(GU_TRIANGLES, VERTEX_FORMAT, (count * 6), nullptr, v);
}

}

bool StageView::init() {
	static constexpr const char *NAMES[] = {
		"stage", "player", "player.48x48", "player.48x32", "bomb.signs", "missiles"
	};
	constexpr int RESIDENT = int(sizeof(NAMES) / sizeof(NAMES[0]));
	static_assert(RESIDENT == int(SpriteSheet::SCENE_0));
	for (int i = 0; i < RESIDENT; i++) {
		sheets[i] = data_file::sheet(NAMES[i]);
		if (!sheets[i]) {
			return false;
		}
	}
	clear_scene();
	return true;
}

void StageView::clear_scene() {
	background = nullptr;
	for (int i = int(SpriteSheet::SCENE_0); i < int(SpriteSheet::COUNT); i++) {
		sheets[i] = nullptr;
	}
}

bool StageView::set_scene(int scene, bool boss) {
	char name[24];
	std::snprintf(name, sizeof(name), (boss ? "scene%d.boss" : "scene%d"), scene);
	const auto *found = data_file::picture(name);
	if (!found) {
		return false;
	}
	for (int slot = 0; slot < (int(SpriteSheet::COUNT) - int(SpriteSheet::SCENE_0)); slot++) {
		const char *sheet_name = scene_sheet_name(scene, slot);
		const int index = (int(SpriteSheet::SCENE_0) + slot);
		if (sheet_name) {
			sheets[index] = data_file::sheet(sheet_name);
			if (!sheets[index]) {
				return false;
			}
		} else {
			sheets[index] = nullptr;
		}
	}
	return set_picture(name);
}

bool StageView::set_picture(const char *name) {
	const auto *found = data_file::picture(name);
	if (!found) {
		return false;
	}
	background = found;
	for (int i = 0; i < 16; i++) {
		const bool seen = (i != TRANSPARENT);
		background_palette.colors[i] = found->palette[i];
		sprite_palette.colors[i] = (seen ? found->palette[i] : 0);
		solid_palette.colors[i] = (seen ? 0xFFFFFFFF : 0);
	}
	sceKernelDcacheWritebackRange(&sprite_palette, sizeof(sprite_palette));
	sceKernelDcacheWritebackRange(&solid_palette, sizeof(solid_palette));
	sceKernelDcacheWritebackRange(&background_palette, sizeof(background_palette));
	return true;
}

void StageView::set_last_color(uint32_t color) {
	background_palette.colors[TRANSPARENT] = color;
	sceKernelDcacheWritebackRange(&background_palette, sizeof(background_palette));
}

void StageView::draw(
	const DrawList &list, float passed, float shake_x, float shake_y
) const {
	const Place place = { (1 - passed), shake_x, shake_y };
	sceGuScissor(0, layout::BAR_H, layout::SCREEN_W, layout::SCREEN_H);

	// A little larger while it shakes, so that no edge shows.
	const float margin = __builtin_fmaxf(
		__builtin_fabsf(shake_x), __builtin_fabsf(shake_y)
	);
	const float scale = (layout::SCALE + ((2 * margin) / PLAYFIELD_W));
	paint::picture(
		*background, (shake_x - margin),
		(layout::BAR_H + shake_y - margin - (PLAYFIELD_TOP * scale)), scale,
		background_palette.colors
	);

	sceGuEnable(GU_TEXTURE_2D);
	sceGuEnable(GU_BLEND);
	const DrawCommand *const end = list.end();
	const DrawCommand *command = list.begin();
	while (command < end) {
		// Draw neighbouring commands of the same sort in one go.
		const DrawCommand *group_end = (command + 1);
		while (
			(group_end < end) && (group_end->kind == command->kind) &&
			(group_end->sheet == command->sheet)
		) {
			group_end++;
		}
		const int count = (group_end - command);
		switch (command->kind) {
		case DrawCommand::SPRITE:
		case DrawCommand::SILHOUETTE:
			if (sheets[int(command->sheet)]) {
				draw_sprites(*sheets[int(command->sheet)], command, count, place);
			}
			break;
		case DrawCommand::VEIL:
			for (int i = 0; i < count; i++) {
				paint::rect(
					0, layout::BAR_H, layout::SCREEN_W, int(layout::VIEW_H), command[i].rgba
				);
			}
			sceGuEnable(GU_TEXTURE_2D);
			sceGuEnable(GU_BLEND);
			break;
		case DrawCommand::LIGHT:
		case DrawCommand::TINT:
			draw_effects(command, count, place);
			break;
		}
		command = group_end;
	}
	sceGuDisable(GU_BLEND);
	sceGuDisable(GU_TEXTURE_2D);
	sceGuScissor(0, 0, layout::SCREEN_W, layout::SCREEN_H);
}
