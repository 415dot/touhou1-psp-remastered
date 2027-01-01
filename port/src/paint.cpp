#include "paint.hpp"

#include <cstdio>
#include <cstring>

#include <pspgu.h>
#include <pspkernel.h>

#include "assets.hpp"
#include "layout.hpp"

namespace {

struct ColorVertex {
	unsigned int color;
	short x, y, z;
	short padding;
};

struct TextureVertex {
	short u, v;
	unsigned int color;
	short x, y, z;
	short padding;
};
constexpr int TEXTURE_FORMAT = (
	GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D
);

template <class T> T *vertices(int count) {
	return static_cast<T *>(sceGuGetMemory(count * sizeof(T)));
}

void blend_on() {
	sceGuEnable(GU_BLEND);
	sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
}

void blend_off() {
	sceGuDisable(GU_BLEND);
	sceGuDisable(GU_TEXTURE_2D);
}

int index_of(char c) {
	return (((c < ' ') || (c > '~')) ? ('?' - ' ') : (c - ' '));
}

int to_pixels(int units) {
	return ((units + (FONT_ADVANCE_UNIT / 2)) / FONT_ADVANCE_UNIT);
}

int width_of(const Font &font, const char *text, int length) {
	int width = 0;
	for (int i = 0; (i < length) && text[i]; i++) {
		width += font.advances[index_of(text[i])];
	}
	return to_pixels(width);
}

struct Offset { int8_t x, y; };

// Draws the text once at every offset, in one go.
void letters(
	const Font &font, int x, int y, uint32_t color, const char *text, int length,
	const Offset *offsets, int copies, bool as_number
) {
	int count = 0;
	while ((count < length) && text[count]) {
		count++;
	}
	if (count == 0) {
		return;
	}
	auto *v = vertices<TextureVertex>(count * copies * 2);
	auto *at = v;
	for (int copy = 0; copy < copies; copy++) {
		constexpr int PHASE_UNITS = (FONT_ADVANCE_UNIT / FONT_PHASES);
		const int start = (x + offsets[copy].x);
		int pen = 0; // in units
		const int top = (y + offsets[copy].y);
		for (int i = 0; i < count; i++) {
			const int letter = index_of(text[i]);
			const int advance = font.advances[letter];
			// Digits are all equally wide, and look the same everywhere.
			const int at_units = (as_number
				? (to_pixels(((font.digit_advance * FONT_ADVANCE_UNIT) - advance) / 2) *
					FONT_ADVANCE_UNIT)
				: 0
			) + pen + (as_number ? 0 : (PHASE_UNITS / 2));
			const int phase = ((at_units % FONT_ADVANCE_UNIT) / PHASE_UNITS);
			const Glyph &g = font.glyphs[phase][letter];
			const int left = (start + (at_units / FONT_ADVANCE_UNIT) + g.left);
			at[0] = { short(g.u), short(g.v), color, short(left), short(top + g.top), 0, 0 };
			at[1] = {
				short(g.u + g.w), short(g.v + g.h), color, short(left + g.w),
				short(top + g.top + g.h), 0, 0
			};
			at += 2;
			pen += (as_number ? (font.digit_advance * FONT_ADVANCE_UNIT) : advance);
		}
	}
	blend_on();
	sceGuEnable(GU_TEXTURE_2D);
	assets::use_fonts();
	sceGuDrawArray(
		GU_SPRITES, TEXTURE_FORMAT, (count * copies * 2), nullptr, v
	);
	blend_off();
}

int start(
	const Font &font, int x, const char *text, paint::Align align, int length
) {
	switch (align) {
	case paint::Align::CENTER: return (x - (width_of(font, text, length) / 2));
	case paint::Align::RIGHT: return (x - width_of(font, text, length));
	default: return x;
	}
}

constexpr Offset PLACE[] = { { 0, 0 } };
constexpr Offset AROUND[] = {
	{ -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }, { 1, 1 }, { 1, 2 }
};
constexpr int AROUND_COUNT = (sizeof(AROUND) / sizeof(AROUND[0]));

// As visible as the letters in front of it.
uint32_t edge_of(uint32_t color) {
	return ((((color >> 24) * 7) / 8) << 24);
}

void colors_32bit(
	const uint8_t *data, int texture_w, int texture_h, int u, int t, int w, int h,
	int x, int y, uint32_t color
) {
	auto *v = vertices<TextureVertex>(2);
	v[0] = { short(u), short(t), color, short(x), short(y), 0, 0 };
	v[1] = {
		short(u + w), short(t + h), color, short(x + w), short(y + h), 0, 0
	};
	blend_on();
	sceGuEnable(GU_TEXTURE_2D);
	sceGuTexMode(GU_PSM_8888, 0, 0, GU_TRUE);
	sceGuTexImage(0, texture_w, texture_h, texture_w, data);
	sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
	sceGuDrawArray(GU_SPRITES, TEXTURE_FORMAT, 2, nullptr, v);
	blend_off();
}

}

void paint::rect(int x, int y, int w, int h, uint32_t color) {
	auto *v = vertices<ColorVertex>(2);
	v[0] = { color, short(x), short(y), 0, 0 };
	v[1] = { color, short(x + w), short(y + h), 0, 0 };
	blend_on();
	sceGuDrawArray(
		GU_SPRITES, (GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D), 2,
		nullptr, v
	);
	blend_off();
}

int paint::width(const Font &font, const char *text) {
	return width_of(font, text, 1000);
}

void paint::text(
	const Font &font, int x, int y, uint32_t color, const char *text, Align align,
	int length
) {
	letters(
		font, start(font, x, text, align, length), y, color, text, length, PLACE, 1,
		false
	);
}

void paint::outlined(
	const Font &font, int x, int y, uint32_t color, const char *text, Align align,
	int length
) {
	const int left = start(font, x, text, align, length);
	letters(
		font, left, y, edge_of(color), text, length, AROUND, AROUND_COUNT, false
	);
	letters(font, left, y, color, text, length, PLACE, 1, false);
}

void paint::number(
	const Font &font, int right, int y, uint32_t color, long value
) {
	char buffer[16];
	std::snprintf(buffer, sizeof(buffer), "%ld", value);
	const int length = std::strlen(buffer);
	const int left = (right - (length * font.digit_advance));
	letters(
		font, left, y, edge_of(color), buffer, length, AROUND, AROUND_COUNT, true
	);
	letters(font, left, y, color, buffer, length, PLACE, 1, true);
}

void paint::icon(Icon icon, int x, int y) {
	colors_32bit(
		assets::ICONS, 128, 64, (int(icon) * 16), 0, 16, 16, x, y, 0xFFFFFFFF
	);
}

int paint::hints(int x, int y, const Hint *hints, int count, Align align) {
	struct Cell { uint8_t u, w, v; };
	static constexpr Cell CELLS[] = {
		{ 0, 16, 16 }, { 16, 16, 16 }, { 32, 16, 16 }, { 48, 19, 16 }, { 68, 19, 16 },
		{ 88, 36, 16 }, { 0, 16, 32 }
	};
	constexpr int LABEL_GAP = 3;
	constexpr int HINT_GAP = 12;
	int total = 0;
	for (int i = 0; i < count; i++) {
		total += CELLS[int(hints[i].button)].w;
		if (hints[i].label) {
			total += (LABEL_GAP + width(FONT_SMALL, hints[i].label));
			total += ((i < (count - 1)) ? HINT_GAP : 0);
		}
	}
	x -= ((align == Align::CENTER) ? (total / 2) : (align == Align::RIGHT) ? total : 0);
	for (int i = 0; i < count; i++) {
		const Cell &cell = CELLS[int(hints[i].button)];
		colors_32bit(
			assets::ICONS, 128, 64, cell.u, cell.v, cell.w, 16, x, (y - 4), 0xFFFFFFFF
		);
		x += cell.w;
		if (hints[i].label) {
			x += LABEL_GAP;
			outlined(FONT_SMALL, x, y, WHITE, hints[i].label);
			x += (width(FONT_SMALL, hints[i].label) + HINT_GAP);
		}
	}
	return total;
}

void paint::effect(
	EffectPicture picture, float x, float y, float size, uint32_t color, bool light
) {
	const assets::Rect &r = assets::EFFECT_RECTS[picture];
	const float half = (size / 2);
	auto *v = vertices<TextureVertex>(2);
	v[0] = { r.u, r.v, color, short(x - half), short(y - half), 0, 0 };
	v[1] = {
		short(r.u + r.w), short(r.v + r.h), color, short(x + half), short(y + half),
		0, 0
	};
	blend_on();
	if (light) {
		sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFF);
	}
	sceGuEnable(GU_TEXTURE_2D);
	assets::use_effects();
	sceGuDrawArray(GU_SPRITES, TEXTURE_FORMAT, 2, nullptr, v);
	blend_off();
}

void paint::bar() {
	auto *v = vertices<TextureVertex>(2);
	v[0] = { 0, 0, 0xFFFFFFFF, 0, 0, 0, 0 };
	v[1] = {
		layout::SCREEN_W, layout::BAR_H, 0xFFFFFFFF, layout::SCREEN_W, layout::BAR_H,
		0, 0
	};
	sceGuEnable(GU_TEXTURE_2D);
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((256 / 8), assets::BAR);
	sceGuTexMode(GU_PSM_T8, 0, 0, GU_TRUE);
	sceGuTexImage(0, 512, 32, 512, (assets::BAR + assets::PALETTE_BYTES));
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
	sceGuDrawArray(GU_SPRITES, TEXTURE_FORMAT, 2, nullptr, v);
	sceGuDisable(GU_TEXTURE_2D);
}

void paint::picture(
	const data_file::Picture &picture, float x, float y, float scale,
	const uint32_t *palette
) {
	struct PictureVertex { float u, v; float x, y, z; };
	constexpr float SOURCE_H = 400;
	constexpr float HALF_W = 320;
	sceGuEnable(GU_TEXTURE_2D);
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((16 / 8), (palette ? palette : picture.palette));
	sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
	sceGuTexFilter(GU_LINEAR, GU_LINEAR);
	// Narrow strips suit the texture cache better than one wide rectangle.
	constexpr int STRIPS = 5;
	constexpr float STRIP_W = (HALF_W / STRIPS);
	for (int i = 0; i < 2; i++) {
		const float u = (i ? (data_file::PIECE_W - HALF_W) : 0);
		const float left = (x + (i * HALF_W * scale));
		auto *v = vertices<PictureVertex>(STRIPS * 2);
		for (int strip = 0; strip < STRIPS; strip++) {
			const float from = (strip * STRIP_W);
			v[(strip * 2) + 0] = { (u + from), 0, (left + (from * scale)), y, 0 };
			v[(strip * 2) + 1] = {
				(u + from + STRIP_W), SOURCE_H, (left + ((from + STRIP_W) * scale)),
				(y + (SOURCE_H * scale)), 0
			};
		}
		sceGuTexImage(0, 512, 512, data_file::PIECE_W, picture.pieces[i]);
		sceGuDrawArray(
			GU_SPRITES,
			(GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D), (STRIPS * 2),
			nullptr, v
		);
	}
	sceGuDisable(GU_TEXTURE_2D);
}

void paint::picture_quarter(
	const data_file::Picture &picture, int quarter, float x, float y, float scale
) {
	struct PictureVertex { float u, v; float x, y, z; };
	constexpr float HALF_W = 320;
	constexpr float HALF_H = 200;
	const int piece = (quarter & 1);
	const float u0 = (piece ? (data_file::PIECE_W - HALF_W) : 0);
	const float v0 = ((quarter & 2) ? HALF_H : 0);
	auto *v = vertices<PictureVertex>(2);
	v[0] = { u0, v0, x, y, 0 };
	v[1] = {
		(u0 + HALF_W), (v0 + HALF_H),
		(x + (HALF_W * scale)), (y + (HALF_H * scale)), 0
	};
	sceGuEnable(GU_TEXTURE_2D);
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((16 / 8), picture.palette);
	sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
	sceGuTexFilter(GU_LINEAR, GU_LINEAR);
	sceGuTexImage(0, 512, 512, data_file::PIECE_W, picture.pieces[piece]);
	sceGuDrawArray(
		GU_SPRITES,
		(GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D), 2, nullptr, v
	);
	sceGuDisable(GU_TEXTURE_2D);
}
