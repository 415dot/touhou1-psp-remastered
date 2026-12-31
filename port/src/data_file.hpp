#pragma once

#include <cstdint>

#include "clip.hpp"
#include "game/ending_text.hpp"
#include "game/stage_data.hpp"

// Reads TH01.DAT, which tools/converter makes from the player's own game.
// The file layout is described in tools/converter/th01convert/pack.py.
namespace data_file {

constexpr int PIECE_W = 352;

struct Picture {
	uint16_t width;
	uint16_t height;
	uint8_t padding[60];
	uint32_t palette[16];
	uint8_t pieces[2][(PIECE_W / 2) * 400];
};
static_assert(sizeof(Picture) == (128 + (2 * 70400)));

constexpr int SHEET_W = 256;

// Equally sized sprites or tiles in rows. 4-bit pixels follow the header.
struct Sheet {
	uint16_t cell_w;
	uint16_t cell_h;
	uint16_t count;
	uint16_t columns;
	uint8_t padding[56];

	const uint8_t *pixels() const {
		return reinterpret_cast<const uint8_t *>(this + 1);
	}
};
static_assert(sizeof(Sheet) == 64);

enum class Status { OK, MISSING, DAMAGED };

// Which part of TH01.DAT stays in memory at once: RESIDENT always stays;
// one other group shares the group buffer (title, one scene, or one ending).
enum class Group : uint32_t {
	RESIDENT = 0,
	TITLE = 1,
	SCENE_0 = 10,
	ENDING_JIGOKU = 20,
	ENDING_MAKAI = 21,
};

constexpr Group scene_group(int scene) {
	return static_cast<Group>(static_cast<uint32_t>(Group::SCENE_0) + scene);
}

// Loads the resident group into memory and allocates the buffer for the largest
// other group. Call load_group() before reading non-resident entries.
Status load(const char *path);

// Loads [group] into the shared group buffer and forgets the previous group.
// Nothing may be playing or drawing from the previous group.
bool load_group(Group group);

// Resident bytes kept in memory, and resident + largest group buffer.
uint32_t resident_size();
uint32_t peak_size();

// These return nullptr if the loaded file has no such entry.
const Picture *picture(const char *name);
const Sheet *sheet(const char *name);
const clip::Clip *clip(const char *name);

// The five stages of a scene, counted from 0.
const SceneData *scene(int number);

// Captions and verdict titles read from FUUIN.EXE (loaded with ending groups).
const EndingText *ending_text();

}
